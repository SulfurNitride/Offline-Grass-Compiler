#!/usr/bin/env python3
"""Write one owner-only bounded collision prelaunch setup result.

Only a held capture-directory descriptor is accepted.  The artifact contains
stage/status/exit/reason enums and no command, path, registry, or stream data.
"""

from __future__ import annotations

import argparse
import errno
import json
import os
import re
import stat


ARTIFACT_NAME = "PrelaunchSetup.json"
MAX_DIAGNOSTIC_BYTES = 4096
MAX_STATUS = 255
STAGES = frozenset({
    "profile-attestation",
    "prefix-initialization",
    "registry-add",
    "registry-readback",
    "staging-preconditions",
})
STATUSES = frozenset({"success", "failed"})
REASONS = frozenset({
    "setup-complete",
    "setup-only-complete",
    "child-nonzero",
    "child-timeout",
    "child-status-unavailable",
    # Fixed profile-loader protocol categories.  These contain no path,
    # argv, exception, or child-stream data and are valid only at the
    # profile-attestation stage.
    "source-path-refused",
    "source-open-refused",
    "source-identity-refused",
    "source-hash-refused",
    "selected-profile-refused",
    "loader-compile-refused",
    "command-status-unavailable",
    "prefix-missing",
    "registry-add-failed",
    "registry-readback-failed",
    # Retained schema-1 artifacts may carry this pre-split reason. New
    # publications use the separate empty/oversize reasons below.
    "registry-query-empty-or-oversize",
    "registry-query-empty",
    "registry-query-oversize",
    "registry-query-decode-format",
    "registry-query-row-count",
    "registry-query-name-type",
    "registry-query-value-mismatch",
    "registry-query-traversal",
    "registry-query-transport-cleanup-failed",
    "staging-preconditions-failed",
    # Bounded full-mode staging substage results. These are intentionally
    # category-only: paths, command lines, and child streams never enter the
    # setup artifact.
    "staging-root-link-enumeration-failed",
    "staging-root-link-failed",
    "staging-data-link-enumeration-failed",
    "staging-data-link-failed",
    "staging-plugin-copy-failed",
    "staging-address-library-copy-failed",
    "staging-staged-identity-hash-mismatch",
    "staging-sanitization-failed",
    "staging-config-directory-failed",
    "staging-log-reset-failed",
    "telemetry-failure",
})
SUCCESS_COMBINATIONS = frozenset({
    ("registry-readback", "success", 0, "setup-only-complete"),
    ("staging-preconditions", "success", 0, "setup-complete"),
})


def _failure_combination_is_valid(
    stage: str, child_status: int | None, reason: str
) -> bool:
    if stage == "profile-attestation":
        return (
            (reason in {
                "source-path-refused",
                "source-open-refused",
                "source-identity-refused",
                "source-hash-refused",
                "selected-profile-refused",
                "loader-compile-refused",
                "command-status-unavailable",
            } and child_status is None)
            or (reason == "child-nonzero" and child_status not in (None, 0, 125))
            or (reason in {"child-timeout", "child-status-unavailable"} and child_status is None)
        )
    if stage == "prefix-initialization":
        return (
            (reason == "prefix-missing" and child_status == 0)
            or (reason == "child-nonzero" and child_status not in (None, 0, 125))
            or (reason in {"child-timeout", "child-status-unavailable"} and child_status is None)
        )
    if stage == "registry-add":
        return (
            (reason == "child-nonzero" and child_status not in (None, 0, 125))
            or (reason in {"child-timeout", "child-status-unavailable", "registry-add-failed"}
                and child_status is None)
        )
    if stage == "registry-readback":
        return (
            (reason == "child-nonzero" and child_status not in (None, 0, 125))
            or (reason in {
                    "child-timeout", "child-status-unavailable",
                    "registry-readback-failed",
                    "registry-query-empty-or-oversize",
                    "registry-query-empty",
                    "registry-query-oversize",
                    "registry-query-decode-format",
                    "registry-query-row-count",
                    "registry-query-name-type",
                    "registry-query-value-mismatch",
                    "registry-query-traversal",
                    "registry-query-transport-cleanup-failed",
                }
                and child_status is None)
        )
    if stage == "staging-preconditions":
        return (
            (reason in {
                "staging-preconditions-failed",
                "staging-root-link-enumeration-failed",
                "staging-root-link-failed",
                "staging-data-link-enumeration-failed",
                "staging-data-link-failed",
                "staging-plugin-copy-failed",
                "staging-address-library-copy-failed",
                "staging-staged-identity-hash-mismatch",
                "staging-sanitization-failed",
                "staging-config-directory-failed",
                "staging-log-reset-failed",
            } and (
                (reason == "staging-preconditions-failed" and child_status not in (None, 0, 125))
                or (reason != "staging-preconditions-failed" and child_status is None)
            ))
            or (reason == "child-status-unavailable" and child_status is None)
        )
    return False


def bounded_fd(value: str, name: str) -> int:
    if not re.fullmatch(r"[1-9][0-9]*", value):
        raise ValueError(f"{name} is not a held descriptor")
    result = int(value, 10)
    if result < 3 or result > 1_048_575:
        raise ValueError(f"{name} is outside its bounded range")
    return result


def bounded_identity(value: str, name: str, *, inode: bool = False) -> int:
    pattern = r"[1-9][0-9]*" if inode else r"[0-9]+"
    if not re.fullmatch(pattern, value):
        raise ValueError(f"{name} is not a bounded identity")
    return int(value, 10)


def bounded_status(value: str) -> int | None:
    if value == "null":
        return None
    if not re.fullmatch(r"(?:0|[1-9][0-9]*)", value):
        raise ValueError("child status is not bounded")
    result = int(value, 10)
    if result > MAX_STATUS:
        raise ValueError("child status is outside its bound")
    return result


def held_directory(fd: int, device: int, inode: int) -> None:
    info = os.fstat(fd)
    if not stat.S_ISDIR(info.st_mode) or info.st_dev != device or info.st_ino != inode:
        raise ValueError("capture directory identity changed")


def _validate_record(record: object, *, allow_legacy_combined: bool) -> bytes:
    if not isinstance(record, dict):
        raise ValueError("prelaunch setup record is not an object")
    expected = {"schema", "event", "stage", "status", "child_status", "reason"}
    if set(record) != expected:
        raise ValueError("prelaunch setup keys changed")
    if type(record["schema"]) is not int or record["schema"] != 1:
        raise ValueError("prelaunch setup schema changed")
    if record["event"] != "collision-loader-prelaunch-setup":
        raise ValueError("prelaunch setup event changed")
    if record["stage"] not in STAGES:
        raise ValueError("prelaunch setup stage changed")
    if record["status"] not in STATUSES:
        raise ValueError("prelaunch setup status changed")
    child_status = record["child_status"]
    if child_status is not None and (
        type(child_status) is not int or child_status < 0 or child_status > MAX_STATUS
    ):
        raise ValueError("prelaunch setup child status changed")
    if record["reason"] not in REASONS:
        raise ValueError("prelaunch setup reason changed")
    if (
        record["reason"] == "registry-query-empty-or-oversize"
        and not allow_legacy_combined
    ):
        raise ValueError("pre-split combined registry refusal is legacy-only")
    combination = (
        record["stage"], record["status"], child_status, record["reason"]
    )
    if record["status"] == "success":
        if combination not in SUCCESS_COMBINATIONS:
            raise ValueError("successful prelaunch setup combination changed")
    elif not _failure_combination_is_valid(
        record["stage"], child_status, record["reason"]
    ):
        raise ValueError("failed prelaunch setup combination changed")
    payload = (json.dumps(record, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if len(payload) > MAX_DIAGNOSTIC_BYTES:
        raise ValueError("prelaunch setup record exceeds its bound")
    return payload


def validate_record(record: object) -> bytes:
    """Validate a descriptor-bound record eligible for new publication.

    The pre-split combined registry refusal is intentionally excluded.  This
    strict entry point is used by ``write_record`` and the command-line
    publisher, so a historical ambiguity cannot be emitted as new evidence.
    """

    return _validate_record(record, allow_legacy_combined=False)


def validate_legacy_record(record: object) -> bytes:
    """Validate a retained schema-1 artifact from before the split.

    This compatibility-only entry point allows the historical combined
    refusal to remain independently readable without allowing it to be
    published again by the descriptor-bound writer.
    """

    return _validate_record(record, allow_legacy_combined=True)


def write_record(
    capture_fd: int,
    capture_device: int,
    capture_inode: int,
    stage: str,
    status: str,
    child_status: int | None,
    reason: str,
) -> bytes:
    if stage not in STAGES or status not in STATUSES or reason not in REASONS:
        raise ValueError("prelaunch setup enum is not allowlisted")
    record = {
        "schema": 1,
        "event": "collision-loader-prelaunch-setup",
        "stage": stage,
        "status": status,
        "child_status": child_status,
        "reason": reason,
    }
    payload = validate_record(record)
    held_directory(capture_fd, capture_device, capture_inode)
    try:
        artifact_fd = os.open(
            ARTIFACT_NAME,
            os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
            0o600,
            dir_fd=capture_fd,
        )
    except OSError as error:
        if error.errno == errno.EEXIST:
            raise ValueError("prelaunch setup record already exists") from error
        raise
    try:
        offset = 0
        while offset < len(payload):
            count = os.write(artifact_fd, payload[offset:])
            if count <= 0:
                raise ValueError("prelaunch setup write made no progress")
            offset += count
        os.fsync(artifact_fd)
        info = os.fstat(artifact_fd)
        if (
            not stat.S_ISREG(info.st_mode)
            or stat.S_IMODE(info.st_mode) != 0o600
            or info.st_size != len(payload)
        ):
            raise ValueError("prelaunch setup artifact identity changed")
        artifact_device, artifact_inode = info.st_dev, info.st_ino
    finally:
        os.close(artifact_fd)
    try:
        os.fsync(capture_fd)
    except OSError as error:
        raise ValueError("prelaunch setup directory sync failed") from error

    def readback_once() -> tuple[os.stat_result, bytes]:
        read_fd = os.open(
            ARTIFACT_NAME, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=capture_fd,
        )
        try:
            before = os.fstat(read_fd)
            if (
                not stat.S_ISREG(before.st_mode)
                or stat.S_IMODE(before.st_mode) != 0o600
                or before.st_dev != artifact_device
                or before.st_ino != artifact_inode
                or before.st_size != len(payload)
            ):
                raise ValueError("prelaunch setup readback identity changed")
            data = bytearray()
            while len(data) < len(payload):
                chunk = os.read(read_fd, len(payload) - len(data))
                if not chunk:
                    raise ValueError("prelaunch setup readback was short")
                data.extend(chunk)
            after = os.fstat(read_fd)
            if (
                before.st_dev != after.st_dev
                or before.st_ino != after.st_ino
                or before.st_size != after.st_size
                or stat.S_IMODE(before.st_mode) != stat.S_IMODE(after.st_mode)
                or bytes(data) != payload
            ):
                raise ValueError("prelaunch setup readback changed")
            return after, bytes(data)
        finally:
            os.close(read_fd)

    first_info, first_data = readback_once()
    entry = os.stat(ARTIFACT_NAME, dir_fd=capture_fd, follow_symlinks=False)
    if (
        not stat.S_ISREG(entry.st_mode)
        or stat.S_IMODE(entry.st_mode) != 0o600
        or entry.st_dev != first_info.st_dev
        or entry.st_ino != first_info.st_ino
        or entry.st_size != len(payload)
        or first_data != payload
    ):
        raise ValueError("prelaunch setup directory entry changed")
    second_info, second_data = readback_once()
    if (
        second_info.st_dev != first_info.st_dev
        or second_info.st_ino != first_info.st_ino
        or second_info.st_size != first_info.st_size
        or second_data != first_data
    ):
        raise ValueError("prelaunch setup final readback changed")
    final_entry = os.stat(ARTIFACT_NAME, dir_fd=capture_fd, follow_symlinks=False)
    if (
        not stat.S_ISREG(final_entry.st_mode)
        or stat.S_IMODE(final_entry.st_mode) != 0o600
        or final_entry.st_dev != second_info.st_dev
        or final_entry.st_ino != second_info.st_ino
        or final_entry.st_size != second_info.st_size
    ):
        raise ValueError("prelaunch setup final directory identity changed")
    held_directory(capture_fd, capture_device, capture_inode)
    return payload


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    parser.add_argument("capture_fd")
    parser.add_argument("capture_device")
    parser.add_argument("capture_inode")
    parser.add_argument("stage", choices=tuple(sorted(STAGES)))
    parser.add_argument("status", choices=tuple(sorted(STATUSES)))
    parser.add_argument("child_status")
    parser.add_argument("reason", choices=tuple(sorted(REASONS)))
    return parser


def main() -> int:
    args = build_parser().parse_args()
    write_record(
        bounded_fd(args.capture_fd, "capture FD"),
        bounded_identity(args.capture_device, "capture device"),
        bounded_identity(args.capture_inode, "capture inode", inode=True),
        args.stage,
        args.status,
        bounded_status(args.child_status),
        args.reason,
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"prelaunch setup diagnostic refused: {error}", file=os.sys.stderr)
        raise SystemExit(2)
