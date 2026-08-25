#!/usr/bin/env python3
"""Validate the private, diagnostic-only root-trigger identity artifact."""

from __future__ import annotations

import argparse
import hashlib
import os
import stat
import sys

import large_ref_root_census as census


MAX_ARTIFACT_BYTES = census.MAX_EVENT_BYTES * 4
SHAPE_FILENAME = census.CMDLINE_SHAPE_FILENAME


class _HeldFile:
    __slots__ = ("name", "fd", "info", "payload")

    def __init__(self, name: str, fd: int, info: os.stat_result, payload: bytes) -> None:
        self.name = name
        self.fd = fd
        self.info = info
        self.payload = payload


def _open_held(directory_fd: int, name: str, limit: int) -> _HeldFile | None:
    try:
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=directory_fd)
    except OSError as error:
        if error.errno == 2:
            return None
        raise census.CensusError(f"{name} cannot be opened safely") from error
    try:
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o600 or
                info.st_size <= 0 or info.st_size > limit):
            raise census.CensusError(f"{name} is not bounded private data")
        payload = census._safe_read_fd(fd, limit)
        after = os.fstat(fd)
        if (after.st_dev, after.st_ino, after.st_size) != (info.st_dev, info.st_ino, info.st_size):
            raise census.CensusError(f"{name} changed during read")
        return _HeldFile(name, fd, info, payload)
    except Exception:
        os.close(fd)
        raise


def _open_pair(directory_fd: int, expected_device: int, expected_inode: int) -> tuple[_HeldFile, ...] | None:
    directory_info = os.fstat(directory_fd)
    if (not stat.S_ISDIR(directory_info.st_mode) or directory_info.st_dev != expected_device or
            directory_info.st_ino != expected_inode):
        raise census.CensusError("root-trigger capture descriptor identity changed")
    held: list[_HeldFile] = []
    try:
        for name, limit in (
            (census.ROOT_TRIGGER_FILENAME, MAX_ARTIFACT_BYTES),
            (census.ROOT_TRIGGER_FILENAME + ".sha256", 4096),
            (SHAPE_FILENAME, MAX_ARTIFACT_BYTES),
            (SHAPE_FILENAME + ".sha256", 4096),
        ):
            item = _open_held(directory_fd, name, limit)
            if item is None:
                if not held:
                    return None
                raise census.CensusError(f"paired diagnostic file is missing: {name}")
            held.append(item)
        return tuple(held)
    except Exception:
        for item in held:
            os.close(item.fd)
        raise


def _validate_sidecars(held: tuple[_HeldFile, ...]) -> None:
    by_name = {item.name: item for item in held}
    for primary_name in (census.ROOT_TRIGGER_FILENAME, SHAPE_FILENAME):
        primary = by_name[primary_name]
        sidecar = by_name[primary_name + ".sha256"]
        expected = (hashlib.sha256(primary.payload).hexdigest() + "  " + primary_name + "\n").encode("ascii")
        if sidecar.payload != expected:
            raise census.CensusError(f"{primary_name} sidecar mismatch")


def _cross_validate_pair(trigger: dict[str, object], shape: dict[str, object]) -> None:
    shared = (
        "operation_nonce", "case_id", "worldspace_form_id", "executable_sha256",
        "address_library_sha256", "target_input_sha256", "cgroup_device", "cgroup_inode",
        "member_count",
    )
    for key in shared:
        if trigger[key] != shape[key]:
            raise census.CensusError(f"paired diagnostic {key} mismatch")
    trigger_members = trigger["members"]
    shape_members = shape["members"]
    if not isinstance(trigger_members, list) or not isinstance(shape_members, list):
        raise census.CensusError("paired diagnostic member inventories are malformed")
    if len(trigger_members) != len(shape_members):
        raise census.CensusError("paired diagnostic member inventories differ")
    for ordinal, (trigger_member, shape_member) in enumerate(zip(trigger_members, shape_members)):
        if (not isinstance(trigger_member, dict) or not isinstance(shape_member, dict) or
                shape_member.get("ordinal") != ordinal):
            raise census.CensusError("paired diagnostic member ordinal mismatch")
        for key in ("pid", "starttime", "uid"):
            if trigger_member.get(key) != shape_member.get(key):
                raise census.CensusError("paired diagnostic member identity mismatch")
    trigger_record = trigger["trigger"]
    if not isinstance(trigger_record, dict):
        raise census.CensusError("paired diagnostic trigger is malformed")
    ordinal = trigger_record["ordinal"]
    if (not isinstance(ordinal, int) or ordinal < 0 or ordinal >= len(shape_members) or
            trigger_record["pid"] != shape_members[ordinal]["pid"] or
            trigger_record["starttime"] != shape_members[ordinal]["starttime"] or
            trigger_record["uid"] != shape_members[ordinal]["uid"]):
        raise census.CensusError("paired diagnostic trigger identity mismatch")
    shape_member = shape_members[ordinal]
    trigger_shape = trigger_record["cmdline_shape"]
    if not isinstance(trigger_shape, dict):
        raise census.CensusError("paired diagnostic trigger cmdline shape is malformed")
    for key in ("cmdline_byte_length", "argument_count", "empty_argument_indices", "argv0_relation"):
        if trigger_shape[key] != shape_member[key]:
            raise census.CensusError(f"paired diagnostic trigger {key} mismatch")


def _final_restat(directory_fd: int, expected_device: int, expected_inode: int,
                  held: tuple[_HeldFile, ...]) -> None:
    directory_info = os.fstat(directory_fd)
    if (not stat.S_ISDIR(directory_info.st_mode) or directory_info.st_dev != expected_device or
            directory_info.st_ino != expected_inode):
        raise census.CensusError("root-trigger capture descriptor changed during validation")
    for item in held:
        current_fd = os.fstat(item.fd)
        if (not stat.S_ISREG(current_fd.st_mode) or stat.S_IMODE(current_fd.st_mode) != 0o600 or
                (current_fd.st_dev, current_fd.st_ino, current_fd.st_size) !=
                (item.info.st_dev, item.info.st_ino, item.info.st_size)):
            raise census.CensusError(f"{item.name} descriptor changed during validation")
        current_path = os.stat(item.name, dir_fd=directory_fd, follow_symlinks=False)
        if (not stat.S_ISREG(current_path.st_mode) or stat.S_IMODE(current_path.st_mode) != 0o600 or
                (current_path.st_dev, current_path.st_ino, current_path.st_size) !=
                (item.info.st_dev, item.info.st_ino, item.info.st_size)):
            raise census.CensusError(f"{item.name} namespace changed during validation")


def _read_artifact(directory_fd: int, expected_device: int, expected_inode: int) -> tuple[_HeldFile, ...] | None:
    """Compatibility name: hold the complete trigger/shape pair."""
    return _open_pair(directory_fd, expected_device, expected_inode)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture-dir-fd", type=int, required=True)
    parser.add_argument("--capture-device", type=int, required=True)
    parser.add_argument("--capture-inode", type=int, required=True)
    parser.add_argument("--expected-nonce", required=True)
    parser.add_argument("--expected-case", required=True)
    parser.add_argument("--expected-worldspace", required=True)
    parser.add_argument("--expected-root")
    parser.add_argument("--expected-module-size", type=int)
    parser.add_argument("--expected-profile-id", default=census.SELECTED_PROTON_PROFILE_ID)
    parser.add_argument("--expected-profile-sha256", default=census.SELECTED_PROTON_PROFILE_SHA256)
    parser.add_argument("--prefix-fd", type=int)
    parser.add_argument("--prefix-device", type=int)
    parser.add_argument("--prefix-inode", type=int)
    parser.add_argument("--expected-exe", "--expected-exe-sha256", dest="expected_exe", required=True)
    parser.add_argument(
        "--expected-address-library", "--expected-address-library-sha256",
        dest="expected_address_library", required=True,
    )
    parser.add_argument(
        "--expected-target-input", "--expected-target-input-sha256",
        dest="expected_target_input", required=True,
    )
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv)
    try:
        held = _read_artifact(args.capture_dir_fd, args.capture_device, args.capture_inode)
        if held is None:
            return 1
        try:
            by_name = {item.name: item for item in held}
            _validate_sidecars(held)
            trigger_payload = by_name[census.ROOT_TRIGGER_FILENAME].payload
            shape_payload = by_name[SHAPE_FILENAME].payload
            trigger = census.parse_root_trigger_identity_bytes(
                trigger_payload,
                expected_nonce=args.expected_nonce,
                expected_case=args.expected_case,
                expected_worldspace=args.expected_worldspace,
                expected_exe=args.expected_exe,
                expected_address_library=args.expected_address_library,
                expected_target_input=args.expected_target_input,
                expected_module_size=args.expected_module_size,
                expected_profile_id=args.expected_profile_id,
                expected_profile_sha256=args.expected_profile_sha256,
            )
            shape = census.parse_cmdline_shape_refusal_bytes(
                shape_payload,
                expected_nonce=args.expected_nonce,
                expected_case=args.expected_case,
                expected_worldspace=args.expected_worldspace,
                expected_exe=args.expected_exe,
                expected_address_library=args.expected_address_library,
                expected_target_input=args.expected_target_input,
            )
            _cross_validate_pair(trigger, shape)
            prefix_values = (args.prefix_fd, args.prefix_device, args.prefix_inode)
            if any(value is not None for value in prefix_values):
                if any(value is None for value in prefix_values):
                    raise census.CensusError("prefix descriptor attestation is incomplete")
                event = census._extract_rendezvous(
                    args.prefix_fd, args.prefix_device, args.prefix_inode,
                )
                census.validate_event(
                    event,
                    expected_nonce=args.expected_nonce,
                    expected_case=args.expected_case,
                    expected_exe=args.expected_exe,
                    expected_address_library=args.expected_address_library,
                    expected_target_input=args.expected_target_input,
                    expected_module_size=args.expected_module_size,
                    expected_profile_id=args.expected_profile_id,
                    expected_profile_sha256=args.expected_profile_sha256,
                )
                expected_root = str(event["root_address"])
            elif args.expected_root is not None:
                expected_root = args.expected_root
            else:
                raise census.CensusError("expected root or held prefix descriptor is required")
            expected_root = census._string(expected_root, "expected root", census.ADDRESS_RE)
            census.validate_root_trigger_identity(
                trigger, expected_root=int(expected_root[2:], 16),
                expected_module_size=args.expected_module_size,
                expected_profile_id=args.expected_profile_id,
                expected_profile_sha256=args.expected_profile_sha256,
            )
            _final_restat(args.capture_dir_fd, args.capture_device, args.capture_inode, held)
        finally:
            for item in held:
                os.close(item.fd)
        return 0
    except (census.CensusError, OSError, ValueError) as error:
        print(f"root-trigger identity validation failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
