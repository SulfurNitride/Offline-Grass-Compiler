#!/usr/bin/env python3
"""Publish the v6 native-run lifecycle outcome.

This v6-specific writer preserves the shared collision outcome schema while
adding one terminal reason for a valid, typed diagnostic refusal.  A valid
diagnostic is still a failed native run (body status is nonzero and no
observation is promoted); ``native-log-refused`` remains reserved for a log
that could not be normalized or authenticated.

The writer is intentionally standalone and authenticated by the v6 runner.
Keeping this vocabulary separate avoids changing the frozen v2-v5 runners or
their pinned writer identity.
"""

from __future__ import annotations

import argparse
import errno
import json
import os
import stat


ARTIFACT_NAME = "NativeRunOutcome.json"
MAX_STATUS = 255
MAX_ARTIFACT_BYTES = 1024

STAGES = frozenset({
    "launch", "admission", "native-log", "publication", "cleanup",
    "retention", "terminal",
})
REASONS = frozenset({
    "launch-failed", "telemetry-publication-failed",
    "telemetry-sensitive-fd-boundary-failed",
    "telemetry-source-authentication-failed",
    "telemetry-publisher-execution-failed", "admission-failed", "staging-failed",
    "staged-surface-failed", "native-log-missing", "native-log-unreadable",
    "native-log-refused", "publication-failed", "cleanup-failed",
    "retention-failed", "body-failed", "runner-not-success", "signal-terminated",
    "valid-terminal-refused", "complete",
})


def bounded_status(value: object, name: str = "status") -> int:
    if type(value) is not int or value < 0 or value > MAX_STATUS:
        raise ValueError(f"{name} is outside its bounded range")
    return value


def _validate_fields(
    stage: object,
    status: object,
    body_status: object,
    cleanup_status: object,
    retention_status: object,
    reason: object,
) -> None:
    if not isinstance(stage, str) or stage not in STAGES:
        raise ValueError("native outcome stage is not allowlisted")
    if status not in ("success", "failed"):
        raise ValueError("native outcome status is not allowlisted")
    if not isinstance(reason, str) or reason not in REASONS:
        raise ValueError("native outcome reason is not allowlisted")
    body = bounded_status(body_status, "body_status")
    cleanup = bounded_status(cleanup_status, "cleanup_status")
    retention = bounded_status(retention_status, "retention_status")
    if status == "success":
        if (stage, reason, body, cleanup, retention) != (
            "terminal", "complete", 0, 0, 0
        ):
            raise ValueError("native outcome success combination is impossible")
        return
    if stage == "cleanup":
        if reason != "cleanup-failed" or cleanup == 0:
            raise ValueError("native outcome cleanup combination is impossible")
        return
    if stage == "retention":
        if reason != "retention-failed" or cleanup != 0 or retention == 0:
            raise ValueError("native outcome retention combination is impossible")
        return
    if stage == "terminal":
        if reason in {"body-failed", "signal-terminated", "valid-terminal-refused"}:
            if body == 0:
                raise ValueError("native outcome terminal failure needs a nonzero body status")
        elif reason == "runner-not-success":
            if body != 0:
                raise ValueError("native outcome runner-not-success needs body zero")
        else:
            raise ValueError("native outcome terminal reason is impossible")
        if cleanup != 0 or retention != 0:
            raise ValueError("native outcome terminal statuses are not clean")
        return
    if stage not in {"launch", "admission", "native-log", "publication"}:
        raise ValueError("native outcome stage/status combination is impossible")
    if body == 0 or cleanup != 0 or retention != 0:
        raise ValueError("native outcome body failure combination is impossible")
    allowed_reason = {
        "launch": {
            "launch-failed", "telemetry-publication-failed",
            "telemetry-sensitive-fd-boundary-failed",
            "telemetry-source-authentication-failed",
            "telemetry-publisher-execution-failed",
        },
        "admission": {"admission-failed", "staging-failed", "staged-surface-failed"},
        "native-log": {"native-log-missing", "native-log-unreadable", "native-log-refused"},
        "publication": {"publication-failed"},
    }[stage]
    if reason not in allowed_reason:
        raise ValueError("native outcome reason does not match stage")


def validate_record(record: object) -> bytes:
    if not isinstance(record, dict):
        raise ValueError("native outcome is not an object")
    expected = {
        "schema", "event", "stage", "status", "body_status",
        "cleanup_status", "retention_status", "reason",
    }
    if set(record) != expected:
        raise ValueError("native outcome keys changed")
    if type(record["schema"]) is not int or record["schema"] != 1:
        raise ValueError("native outcome schema changed")
    if record["event"] != "collision-loader-native-outcome":
        raise ValueError("native outcome event changed")
    _validate_fields(
        record["stage"], record["status"], record["body_status"],
        record["cleanup_status"], record["retention_status"], record["reason"],
    )
    payload = (json.dumps(record, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if len(payload) > MAX_ARTIFACT_BYTES:
        raise ValueError("native outcome exceeds its bounded size")
    return payload


def _held_directory(fd: int, device: int, inode: int) -> os.stat_result:
    info = os.fstat(fd)
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_dev != device
        or info.st_ino != inode
        or info.st_uid != os.getuid()
    ):
        raise ValueError("capture directory identity changed")
    return info


def _read_exact(fd: int, size: int) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, remaining)
        if not chunk:
            raise ValueError("native outcome short read")
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise ValueError("native outcome grew during readback")
    return b"".join(chunks)


def write_record(
    capture_fd: int,
    device: int,
    inode: int,
    stage: str,
    status: str,
    body_status: int,
    cleanup_status: int,
    retention_status: int,
    reason: str,
) -> bytes:
    record = {
        "schema": 1,
        "event": "collision-loader-native-outcome",
        "stage": stage,
        "status": status,
        "body_status": body_status,
        "cleanup_status": cleanup_status,
        "retention_status": retention_status,
        "reason": reason,
    }
    payload = validate_record(record)
    _held_directory(capture_fd, device, inode)
    try:
        artifact_fd = os.open(
            ARTIFACT_NAME,
            os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
            0o600,
            dir_fd=capture_fd,
        )
    except OSError as error:
        if error.errno == errno.EEXIST:
            raise ValueError("native outcome already exists") from error
        raise
    try:
        os.fchmod(artifact_fd, 0o600)
        offset = 0
        while offset < len(payload):
            count = os.write(artifact_fd, payload[offset:])
            if count <= 0:
                raise ValueError("native outcome write made no progress")
            offset += count
        os.fsync(artifact_fd)
        info = os.fstat(artifact_fd)
        if (
            not stat.S_ISREG(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) != 0o600
            or info.st_size != len(payload)
        ):
            raise ValueError("native outcome type/owner/mode/size changed")
        artifact_device, artifact_inode = info.st_dev, info.st_ino
        os.lseek(artifact_fd, 0, os.SEEK_SET)
        if _read_exact(artifact_fd, len(payload)) != payload:
            raise ValueError("native outcome readback mismatch")
    finally:
        os.close(artifact_fd)
    entry = os.stat(ARTIFACT_NAME, dir_fd=capture_fd, follow_symlinks=False)
    if (
        not stat.S_ISREG(entry.st_mode)
        or entry.st_uid != os.getuid()
        or stat.S_IMODE(entry.st_mode) != 0o600
        or entry.st_dev != artifact_device
        or entry.st_ino != artifact_inode
        or entry.st_size != len(payload)
    ):
        raise ValueError("native outcome directory entry changed")
    _held_directory(capture_fd, device, inode)
    os.fsync(capture_fd)
    return payload


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    parser.add_argument("capture_fd", type=int)
    parser.add_argument("device", type=int)
    parser.add_argument("inode", type=int)
    parser.add_argument("stage")
    parser.add_argument("status", choices=("success", "failed"))
    parser.add_argument("body_status", type=int)
    parser.add_argument("cleanup_status", type=int)
    parser.add_argument("retention_status", type=int)
    parser.add_argument("reason")
    return parser


def main() -> int:
    args = build_parser().parse_args()
    if args.capture_fd < 0 or args.device < 0 or args.inode <= 0:
        raise ValueError("capture identity is outside its bounded range")
    write_record(
        args.capture_fd, args.device, args.inode, args.stage, args.status,
        bounded_status(args.body_status, "body_status"),
        bounded_status(args.cleanup_status, "cleanup_status"),
        bounded_status(args.retention_status, "retention_status"), args.reason,
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"native outcome refused: {error}", file=os.sys.stderr)
        raise SystemExit(2)
