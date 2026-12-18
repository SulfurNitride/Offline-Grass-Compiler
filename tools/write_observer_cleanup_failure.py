#!/usr/bin/env python3
"""Write the bounded cleanup-failure marker through a held capture FD."""

from __future__ import annotations

import argparse
import errno
import json
import os
import stat


MAX_STATUS = 255
MAX_MARKER_BYTES = 1024
ALLOWED_EVENTS = frozenset({
    "large-ref-merge-cleanup-failure",
    "collision-loader-cleanup-failure",
})
ALLOWED_REASONS_BY_STAGE = {
    "cleanup-prefix-scan": frozenset({"scope-invalid", "scan-failed"}),
    "cleanup-wineserver-helper": frozenset({"helper-timeout", "helper-identity"}),
    # ``signal-failed`` remains accepted for historical collision artifacts;
    # new scanner status-2 failures use only bounded path/PID-free tokens.
    "cleanup-signal": frozenset({
        "signal-failed",
        "signal-cgroup-refused",
        "signal-pidfd-open-refused",
        "signal-pidfd-send-refused",
        "signal-pidfd-close-refused",
        "signal-identity-refused",
        "signal-protocol-refused",
    }),
    "cleanup-final-zero-proof": frozenset({"processes-remain"}),
    "cleanup-tracked-finalization": frozenset({"tracked-process-finalization"}),
    "cleanup-reentrant": frozenset({"cleanup-reentrant"}),
    "cleanup-unknown": frozenset({"unknown"}),
    "runtime-retain-precondition": frozenset({
        "retain-precondition", "zero-proof-failed", "identity-failed",
    }),
}


def bounded_status(value: str) -> int:
    try:
        result = int(value, 10)
    except ValueError as error:
        raise ValueError("status is not a decimal integer") from error
    if result < 0 or result > MAX_STATUS:
        raise ValueError("status is outside its bounded range")
    return result


def held_directory(fd: int, device: int, inode: int) -> None:
    info = os.fstat(fd)
    if not stat.S_ISDIR(info.st_mode) or info.st_dev != device or info.st_ino != inode:
        raise ValueError("capture directory identity changed")


def read_exact(fd: int, size: int) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, remaining)
        if not chunk:
            raise ValueError("cleanup marker short read")
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise ValueError("cleanup marker grew during readback")
    return b"".join(chunks)


def validate_record(record: object) -> bytes:
    if not isinstance(record, dict):
        raise ValueError("cleanup marker is not an object")
    expected_keys = {
        "schema", "event", "status", "stage", "reason",
        "cleanup_status", "retain_status", "scoped",
    }
    if set(record) != expected_keys:
        raise ValueError("cleanup marker keys changed")
    if type(record["schema"]) is not int or record["schema"] != 1:
        raise ValueError("cleanup marker schema changed")
    if record["event"] not in ALLOWED_EVENTS or record["status"] != "failed":
        raise ValueError("cleanup marker event/status changed")
    stage = record["stage"]
    reason = record["reason"]
    if not isinstance(stage, str) or not isinstance(reason, str):
        raise ValueError("cleanup marker stage/reason types changed")
    if reason not in ALLOWED_REASONS_BY_STAGE.get(stage, ()):
        raise ValueError("cleanup failure code is not allowlisted")
    for name in ("cleanup_status", "retain_status"):
        value = record[name]
        if type(value) is not int or value < 0 or value > MAX_STATUS:
            raise ValueError("cleanup marker status is outside its bounded range")
    if type(record["scoped"]) is not bool:
        raise ValueError("cleanup marker scoped type changed")
    payload = (json.dumps(record, separators=(",", ":")) + "\n").encode("ascii")
    if len(payload) > MAX_MARKER_BYTES:
        raise ValueError("cleanup marker exceeds its bounded size")
    return payload


def write_marker(
    capture_fd: int,
    device: int,
    inode: int,
    stage: str,
    reason: str,
    cleanup_status: int,
    retain_status: int,
    scoped: bool,
    event: str = "large-ref-merge-cleanup-failure",
) -> bytes:
    if not isinstance(stage, str) or not isinstance(reason, str):
        raise ValueError("cleanup marker stage/reason types changed")
    if type(cleanup_status) is not int or type(retain_status) is not int:
        raise ValueError("cleanup marker status type changed")
    if type(scoped) is not bool:
        raise ValueError("cleanup marker scoped type changed")
    if event not in ALLOWED_EVENTS:
        raise ValueError("cleanup marker event is not allowlisted")
    record = {
        "schema": 1,
        "event": event,
        "status": "failed",
        "stage": stage,
        "reason": reason,
        "cleanup_status": cleanup_status,
        "retain_status": retain_status,
        "scoped": scoped,
    }
    payload = validate_record(record)
    held_directory(capture_fd, device, inode)
    try:
        marker_fd = os.open(
            "CleanupFailure.json",
            os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
            0o600,
            dir_fd=capture_fd,
        )
    except OSError as error:
        if error.errno == errno.EEXIST:
            raise ValueError("cleanup marker already exists") from error
        raise
    try:
        offset = 0
        while offset < len(payload):
            count = os.write(marker_fd, payload[offset:])
            if count <= 0:
                raise ValueError("cleanup marker write made no progress")
            offset += count
        os.fsync(marker_fd)
        info = os.fstat(marker_fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size != len(payload):
            raise ValueError("cleanup marker size/type changed")
        marker_device = info.st_dev
        marker_inode = info.st_ino
        os.lseek(marker_fd, 0, os.SEEK_SET)
        readback = read_exact(marker_fd, len(payload))
        if readback != payload:
            raise ValueError("cleanup marker readback mismatch")
    finally:
        os.close(marker_fd)
    entry = os.stat("CleanupFailure.json", dir_fd=capture_fd, follow_symlinks=False)
    if (
        not stat.S_ISREG(entry.st_mode)
        or entry.st_dev != marker_device
        or entry.st_ino != marker_inode
        or entry.st_size != len(payload)
    ):
        raise ValueError("cleanup marker directory entry changed")
    held_directory(capture_fd, device, inode)
    return payload


def attest_marker(capture_fd: int, device: int, inode: int) -> bytes:
    """Re-open and attest the exact marker object without following links."""
    held_directory(capture_fd, device, inode)
    marker_fd = os.open(
        "CleanupFailure.json", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=capture_fd
    )
    try:
        info = os.fstat(marker_fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > MAX_MARKER_BYTES:
            raise ValueError("cleanup marker is not bounded regular data")
        payload = read_exact(marker_fd, info.st_size)
        value = json.loads(payload.decode("ascii"))
        if validate_record(value) != payload:
            raise ValueError("cleanup marker is not canonical")
    finally:
        os.close(marker_fd)
    entry = os.stat("CleanupFailure.json", dir_fd=capture_fd, follow_symlinks=False)
    if (
        not stat.S_ISREG(entry.st_mode)
        or entry.st_dev != info.st_dev
        or entry.st_ino != info.st_ino
        or entry.st_size != info.st_size
    ):
        raise ValueError("cleanup marker entry changed during attestation")
    held_directory(capture_fd, device, inode)
    return payload


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    parser.add_argument("capture_fd", type=int)
    parser.add_argument("device", type=int)
    parser.add_argument("inode", type=int)
    parser.add_argument("stage")
    parser.add_argument("reason")
    parser.add_argument("cleanup_status")
    parser.add_argument("retain_status")
    parser.add_argument("scoped", choices=("0", "1"))
    parser.add_argument("--event", choices=sorted(ALLOWED_EVENTS),
                        default="large-ref-merge-cleanup-failure")
    return parser


def main() -> int:
    args = build_parser().parse_args()
    if args.capture_fd < 0 or args.device < 0 or args.inode <= 0:
        raise ValueError("capture identity is outside its bounded range")
    payload = write_marker(
        args.capture_fd,
        args.device,
        args.inode,
        args.stage,
        args.reason,
        bounded_status(args.cleanup_status),
        bounded_status(args.retain_status),
        args.scoped == "1",
        args.event,
    )
    if len(payload) > 1024:
        raise ValueError("cleanup marker exceeds its bounded size")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"cleanup failure marker refused: {error}", file=os.sys.stderr)
        raise SystemExit(2)
