#!/usr/bin/env python3
"""Strict validator for the private mapped-image identity experiment artifact.

The artifact is diagnostic-only.  It deliberately has no path, argv, process
ID, environment, or product field.  A confirmed status is accepted only when
all three exact Wine controls and their status codes are present.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import stat
import sys
from pathlib import Path
from typing import Any


SCHEMA = "ogc.mapped-image-identity"
VERSION = 1
HASH_RE = re.compile(r"^[0-9a-f]{64}$")
NONCE_RE = re.compile(r"^[0-9a-fA-F]{16,64}$")
STATUS_RE = re.compile(r"^0x[0-9a-fA-F]{8}$")
SAME_STATUS = "0x00000000"
DIFFERENT_STATUS = "0xc00000d4"
CLASSIFICATIONS = {"same", "different", "not-established"}
PAIR_NAMES = ("module_vs_retained_a", "module_vs_replacement_b", "retained_a_vs_replacement_b")
SIDECAR_SUFFIX = ".sha256"
MAX_SIDECAR_BYTES = 4096


class ValidationError(ValueError):
    """The artifact is malformed, forged, or outside the bounded contract."""


class _DuplicateKey(ValueError):
    pass


def _pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise _DuplicateKey(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def parse_bytes(payload: bytes) -> dict[str, Any]:
    if not payload or len(payload) > 64 * 1024:
        raise ValidationError("artifact size is outside its bound")
    try:
        value = json.loads(payload.decode("utf-8"), object_pairs_hook=_pairs)
    except (UnicodeDecodeError, json.JSONDecodeError, _DuplicateKey) as error:
        raise ValidationError(f"malformed or duplicate-key JSON: {error}") from error
    if not isinstance(value, dict):
        raise ValidationError("artifact root must be an object")
    return value


def _exact(value: dict[str, Any], expected: set[str], label: str) -> None:
    if set(value) != expected:
        raise ValidationError(f"{label} has missing or extra fields")


def _string(value: Any, label: str) -> str:
    if type(value) is not str or not value:
        raise ValidationError(f"{label} must be a non-empty string")
    return value


def _bool(value: Any, label: str) -> bool:
    if type(value) is not bool:
        raise ValidationError(f"{label} must be a boolean")
    return value


def _integer(value: Any, label: str, low: int = 0, high: int = 2**63 - 1) -> int:
    if type(value) is not int or not low <= value <= high:
        raise ValidationError(f"{label} must be a bounded integer")
    return value


def _hash(value: Any, label: str) -> str:
    result = _string(value, label)
    if not HASH_RE.fullmatch(result):
        raise ValidationError(f"{label} is not a lowercase SHA-256")
    return result


def _reject_paths(value: Any, location: str = "artifact") -> None:
    """Reject path/argv/environment namespaces recursively.

    Known semantic names such as ``current_file`` are intentionally allowed;
    they contain only bounded identity/hash/marker fields and are checked by
    their exact shape below.
    """
    if isinstance(value, dict):
        for key, child in value.items():
            lowered = key.lower()
            if lowered in {"path", "host_path", "windows_path", "argv", "environment",
                           "env", "command", "cwd", "raw_output", "raw_stderr"}:
                raise ValidationError(f"{location}.{key} is not permitted")
            _reject_paths(child, f"{location}.{key}")
    elif isinstance(value, list):
        for index, child in enumerate(value):
            _reject_paths(child, f"{location}[{index}]")
    elif type(value) is str and ("/" in value or "\\" in value or value.startswith("Z:")):
        raise ValidationError(f"{location} contains a raw path")


def _fixture(value: Any, label: str, marker: str) -> None:
    if not isinstance(value, dict):
        raise ValidationError(f"{label} must be an object")
    _exact(value, {"sha256", "size", "marker"}, label)
    _hash(value["sha256"], f"{label}.sha256")
    _integer(value["size"], f"{label}.size", 1, 64 * 1024 * 1024)
    if _string(value["marker"], f"{label}.marker") != marker:
        raise ValidationError(f"{label}.marker is not the expected fixture marker")


def _pair(value: Any, label: str) -> None:
    if not isinstance(value, dict):
        raise ValidationError(f"{label} must be an object")
    _exact(value, {"return_code", "classification"}, label)
    code = _string(value["return_code"], f"{label}.return_code")
    if code != "not-called" and not STATUS_RE.fullmatch(code):
        raise ValidationError(f"{label}.return_code is malformed")
    classification = _string(value["classification"], f"{label}.classification")
    if classification not in CLASSIFICATIONS:
        raise ValidationError(f"{label}.classification is unknown")


def validate_artifact(
    artifact: dict[str, Any],
    *,
    expected_nonce: str | None = None,
    expected_runtime: dict[str, str] | None = None,
    expected_fixture_a_sha256: str | None = None,
    expected_fixture_b_sha256: str | None = None,
) -> None:
    _reject_paths(artifact)
    _exact(artifact, {
        "artifact_schema", "artifact_version", "operation_nonce", "status", "reason",
        "runtime", "fixtures", "replacement", "observations",
        "nt_are_mapped_files_the_same", "controls", "cleanup",
    }, "artifact")
    if _string(artifact["artifact_schema"], "artifact_schema") != SCHEMA:
        raise ValidationError("unsupported artifact schema")
    if artifact["artifact_version"] != VERSION or type(artifact["artifact_version"]) is not int:
        raise ValidationError("unsupported artifact version")
    nonce = _string(artifact["operation_nonce"], "operation_nonce")
    if not NONCE_RE.fullmatch(nonce):
        raise ValidationError("operation nonce is malformed")
    if expected_nonce is not None and nonce.lower() != expected_nonce.lower():
        raise ValidationError("operation nonce does not match the invocation")
    status = _string(artifact["status"], "status")
    if status not in {"confirmed-selected-proton", "unsupported-selected-proton"}:
        raise ValidationError("status is not an allowed capability result")
    reason = _string(artifact["reason"], "reason")
    if reason not in {"confirmed-controls", "export-absent", "semantics-different"}:
        raise ValidationError("reason is not an allowed completed result")

    runtime = artifact["runtime"]
    if not isinstance(runtime, dict):
        raise ValidationError("runtime must be an object")
    runtime_keys = {"proton_script_sha256", "wineserver_sha256", "wine64_sha256",
                    "ntdll_unix_sha256", "ntdll_windows_sha256"}
    _exact(runtime, runtime_keys, "runtime")
    for key in runtime_keys:
        _hash(runtime[key], f"runtime.{key}")
    if expected_runtime is not None:
        for key in runtime_keys:
            if runtime[key] != expected_runtime.get(key):
                raise ValidationError(f"runtime.{key} does not match the selected runtime")

    fixtures = artifact["fixtures"]
    if not isinstance(fixtures, dict):
        raise ValidationError("fixtures must be an object")
    _exact(fixtures, {"a", "b"}, "fixtures")
    _fixture(fixtures["a"], "fixtures.a", "A")
    _fixture(fixtures["b"], "fixtures.b", "B")
    if expected_fixture_a_sha256 is not None and fixtures["a"]["sha256"] != expected_fixture_a_sha256:
        raise ValidationError("fixture A hash does not match the input")
    if expected_fixture_b_sha256 is not None and fixtures["b"]["sha256"] != expected_fixture_b_sha256:
        raise ValidationError("fixture B hash does not match the input")
    if fixtures["a"]["sha256"] == fixtures["b"]["sha256"]:
        raise ValidationError("fixtures A and B are not byte-distinct")

    replacement = artifact["replacement"]
    if not isinstance(replacement, dict):
        raise ValidationError("replacement must be an object")
    _exact(replacement, {
        "same_directory", "source_before_sha256", "source_before_inode", "source_after_absent",
        "destination_before_sha256", "destination_before_inode", "destination_after_sha256",
        "destination_after_inode", "inode_distinct",
    }, "replacement")
    _bool(replacement["same_directory"], "replacement.same_directory")
    _hash(replacement["source_before_sha256"], "replacement.source_before_sha256")
    _integer(replacement["source_before_inode"], "replacement.source_before_inode", 1)
    _bool(replacement["source_after_absent"], "replacement.source_after_absent")
    _hash(replacement["destination_before_sha256"], "replacement.destination_before_sha256")
    _integer(replacement["destination_before_inode"], "replacement.destination_before_inode", 1)
    _hash(replacement["destination_after_sha256"], "replacement.destination_after_sha256")
    _integer(replacement["destination_after_inode"], "replacement.destination_after_inode", 1)
    _bool(replacement["inode_distinct"], "replacement.inode_distinct")
    if (replacement["source_before_sha256"] != fixtures["b"]["sha256"] or
            replacement["destination_before_sha256"] != fixtures["a"]["sha256"] or
            replacement["destination_after_sha256"] != fixtures["b"]["sha256"] or
            not replacement["same_directory"] or not replacement["source_after_absent"] or
            not replacement["inode_distinct"] or
            replacement["source_before_inode"] != replacement["destination_after_inode"] or
            replacement["destination_before_inode"] == replacement["destination_after_inode"]):
        raise ValidationError("replacement transaction is not the expected A-to-B operation")

    observations = artifact["observations"]
    if not isinstance(observations, dict):
        raise ValidationError("observations must be an object")
    _exact(observations, {"module", "current_file", "retained_a", "replacement_b"}, "observations")
    module = observations["module"]
    if not isinstance(module, dict):
        raise ValidationError("observations.module must be an object")
    _exact(module, {"mem_image", "mapped_filename_available"}, "observations.module")
    _bool(module["mem_image"], "observations.module.mem_image")
    _bool(module["mapped_filename_available"], "observations.module.mapped_filename_available")
    for key, marker in (("current_file", "B"), ("retained_a", "A"), ("replacement_b", "B")):
        _fixture(observations[key], f"observations.{key}", marker)
    if observations["current_file"]["sha256"] != fixtures["b"]["sha256"]:
        raise ValidationError("current path does not attest fixture B")
    if observations["retained_a"]["sha256"] != fixtures["a"]["sha256"]:
        raise ValidationError("retained mapping does not attest fixture A")
    if observations["replacement_b"]["sha256"] != fixtures["b"]["sha256"]:
        raise ValidationError("replacement mapping does not attest fixture B")
    if (observations["current_file"]["size"] != fixtures["b"]["size"] or
            observations["replacement_b"]["size"] != fixtures["b"]["size"] or
            observations["retained_a"]["size"] != fixtures["a"]["size"]):
        raise ValidationError("mapping observations do not attest fixture sizes")

    nt = artifact["nt_are_mapped_files_the_same"]
    if not isinstance(nt, dict):
        raise ValidationError("nt_are_mapped_files_the_same must be an object")
    _exact(nt, {"export", *PAIR_NAMES}, "nt_are_mapped_files_the_same")
    export = _string(nt["export"], "nt_are_mapped_files_the_same.export")
    if export not in {"resolved", "absent"}:
        raise ValidationError("NtAreMappedFilesTheSame export state is unknown")
    for name in PAIR_NAMES:
        _pair(nt[name], f"nt_are_mapped_files_the_same.{name}")

    controls = artifact["controls"]
    if not isinstance(controls, dict):
        raise ValidationError("controls must be an object")
    _exact(controls, set(PAIR_NAMES), "controls")
    for name in PAIR_NAMES:
        classification = _string(controls[name], f"controls.{name}")
        if classification not in CLASSIFICATIONS:
            raise ValidationError(f"controls.{name} is unknown")
        if classification != nt[name]["classification"]:
            raise ValidationError(f"controls.{name} disagrees with the exact return status")

    cleanup = artifact["cleanup"]
    if not isinstance(cleanup, dict):
        raise ValidationError("cleanup must be an object")
    _exact(cleanup, {"unit", "unit_state", "tagged_survivors", "runtime_root_state"}, "cleanup")
    unit = _string(cleanup["unit"], "cleanup.unit")
    if not re.fullmatch(r"ogc-mapped-image-identity-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service", unit):
        raise ValidationError("cleanup.unit is not an allowlisted tagged unit")
    if _string(cleanup["unit_state"], "cleanup.unit_state") not in {"collected", "not-observed"}:
        raise ValidationError("cleanup.unit_state is unknown")
    _integer(cleanup["tagged_survivors"], "cleanup.tagged_survivors", 0, 0)
    if _string(cleanup["runtime_root_state"], "cleanup.runtime_root_state") not in {"removed", "retained"}:
        raise ValidationError("cleanup.runtime_root_state is unknown")

    confirmed_controls = (
        nt["export"] == "resolved" and
        module["mem_image"] and module["mapped_filename_available"] and
        all(nt[name]["classification"] == expected for name, expected in (
            ("module_vs_retained_a", "same"),
            ("module_vs_replacement_b", "different"),
            ("retained_a_vs_replacement_b", "different"),
        )) and
        nt["module_vs_retained_a"]["return_code"].lower() == SAME_STATUS.lower() and
        nt["module_vs_replacement_b"]["return_code"].lower() == DIFFERENT_STATUS and
        nt["retained_a_vs_replacement_b"]["return_code"].lower() == DIFFERENT_STATUS
    )
    if status == "confirmed-selected-proton":
        if reason != "confirmed-controls" or not confirmed_controls:
            raise ValidationError("confirmed status lacks all exact positive and negative controls")
    elif reason == "confirmed-controls" or confirmed_controls:
        raise ValidationError("unsupported status cannot claim confirmed controls")
    if export == "absent" and any(nt[name]["return_code"] != "not-called" for name in PAIR_NAMES):
        raise ValidationError("absent export must have not-called control statuses")


def _canonical_path(path: Path, label: str) -> Path:
    if path.is_symlink():
        raise ValidationError(f"{label} must be non-symlink")
    path = path.absolute()
    try:
        if path.resolve(strict=True) != path:
            raise ValidationError(f"{label} is not canonical")
    except OSError as error:
        raise ValidationError(f"{label} cannot be canonicalized") from error
    return path


def _identity(info: os.stat_result) -> tuple[int, int, int, int]:
    return info.st_dev, info.st_ino, info.st_size, stat.S_IMODE(info.st_mode)


def _open_held(path: Path, label: str, limit: int) -> tuple[int, os.stat_result, bytes]:
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        raise ValidationError(f"{label} cannot be opened safely: {error}") from error
    try:
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o600 or
                info.st_size <= 0 or info.st_size > limit):
            raise ValidationError(f"{label} must be a bounded 0600 regular file")
        payload = bytearray()
        while len(payload) <= info.st_size:
            block = os.read(fd, min(64 * 1024, info.st_size + 1 - len(payload)))
            if not block:
                break
            payload.extend(block)
        payload = bytes(payload)
        after = os.fstat(fd)
        namespace = os.stat(path, follow_symlinks=False)
        if (len(payload) != info.st_size or
                _identity(after) != _identity(info) or
                _identity(namespace) != _identity(info)):
            raise ValidationError(f"{label} changed during held validation")
        return fd, info, payload
    except Exception:
        os.close(fd)
        raise


def _final_restat(path: Path, fd: int, expected: os.stat_result, label: str) -> None:
    held = os.fstat(fd)
    namespace = os.stat(path, follow_symlinks=False)
    if _identity(held) != _identity(expected) or _identity(namespace) != _identity(expected):
        raise ValidationError(f"{label} changed during final pair validation")


def validate_pair_file(path: Path, **kwargs: Any) -> dict[str, Any]:
    """Hold and validate the primary artifact and its exact digest sidecar."""
    primary_path = _canonical_path(path, "artifact")
    if primary_path.name != "MappedImageIdentity.json":
        raise ValidationError("artifact must be named MappedImageIdentity.json")
    sidecar_path = _canonical_path(
        primary_path.with_name(primary_path.name + SIDECAR_SUFFIX), "artifact sidecar"
    )
    primary_fd = sidecar_fd = -1
    try:
        primary_fd, primary_info, payload = _open_held(primary_path, "artifact", 64 * 1024)
        sidecar_fd, sidecar_info, sidecar_payload = _open_held(
            sidecar_path, "artifact sidecar", MAX_SIDECAR_BYTES
        )
        expected_sidecar = (
            hashlib.sha256(payload).hexdigest() + "  " + primary_path.name + "\n"
        ).encode("ascii")
        if sidecar_payload != expected_sidecar:
            raise ValidationError("artifact sidecar digest/framing mismatch")
        # A final descriptor and namespace restat closes the replacement window
        # across both held files; neither pathname may be swapped while parsing.
        _final_restat(primary_path, primary_fd, primary_info, "artifact")
        _final_restat(sidecar_path, sidecar_fd, sidecar_info, "artifact sidecar")
        artifact = parse_bytes(payload)
        validate_artifact(artifact, **kwargs)
        # Re-stat both held descriptors and both namespace entries after all
        # parsing and semantic checks, so either member's replacement during
        # validation invalidates the complete pair.
        _final_restat(primary_path, primary_fd, primary_info, "artifact")
        _final_restat(sidecar_path, sidecar_fd, sidecar_info, "artifact sidecar")
        return artifact
    finally:
        if sidecar_fd >= 0:
            os.close(sidecar_fd)
        if primary_fd >= 0:
            os.close(primary_fd)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("artifact", type=Path)
    parser.add_argument("--expected-nonce")
    parser.add_argument("--expected-fixture-a-sha256")
    parser.add_argument("--expected-fixture-b-sha256")
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        validate_pair_file(args.artifact, expected_nonce=args.expected_nonce,
                           expected_fixture_a_sha256=args.expected_fixture_a_sha256,
                           expected_fixture_b_sha256=args.expected_fixture_b_sha256)
    except (ValidationError, OSError, ValueError) as error:
        print(f"mapped-image-identity artifact validation failed: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
