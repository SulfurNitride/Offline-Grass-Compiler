#!/usr/bin/env python3
"""Preserve one bounded dedicated-prefix initialization outcome.

The runner keeps the output descriptors in the fresh runtime root while the
Proton helper runs.  This writer reopens those objects through held directory
descriptors, verifies their identities, and creates one exclusive private
diagnostic in the held capture directory.  It intentionally records no
environment, command line, or game data.
"""

from __future__ import annotations

import argparse
import errno
import json
import os
import re
import stat
from typing import Any


MAX_STATUS = 255
MAX_OUTPUT_BYTES = 8192
MAX_DIAGNOSTIC_BYTES = 32768
ARTIFACT_NAME = "PrefixInitialization.json"
LABEL = "prefix-initialization"
OUTPUT_NAMES = frozenset({
    "prefix-initialization.stdout",
    "prefix-initialization.stderr",
})
OUTCOME_VALUES = frozenset({
    "success", "nonzero-exit", "timeout", "identity-failure", "output-invalid",
})
IDENTITY_VALUES = frozenset({
    "verified", "exited-before-identity", "identity-error", "not-observed",
})


def bounded_decimal(value: str, name: str, *, allow_null: bool = False) -> int | None:
    if allow_null and value == "null":
        return None
    if not re.fullmatch(r"(?:0|[1-9][0-9]*)", value):
        raise ValueError(f"{name} is not a bounded decimal integer")
    result = int(value, 10)
    if result < 0 or result > MAX_STATUS:
        raise ValueError(f"{name} is outside its bounded range")
    return result


def bounded_fd(value: str, name: str) -> int:
    if not re.fullmatch(r"[1-9][0-9]*", value):
        raise ValueError(f"{name} is not a held descriptor")
    result = int(value, 10)
    if result < 3 or result > 1_048_575:
        raise ValueError(f"{name} is outside its bounded range")
    return result


def bounded_identity(value: str, name: str, *, inode: bool = False) -> int:
    if not re.fullmatch(r"[1-9][0-9]*" if inode else r"[0-9]+", value):
        raise ValueError(f"{name} is not a bounded identity")
    return int(value, 10)


def held_directory(fd: int, device: int, inode: int, label: str) -> None:
    info = os.fstat(fd)
    if not stat.S_ISDIR(info.st_mode) or info.st_dev != device or info.st_ino != inode:
        raise ValueError(f"{label} directory identity changed")


def read_output(
    runtime_fd: int,
    runtime_device: int,
    runtime_inode: int,
    name: str,
) -> dict[str, Any]:
    if name not in OUTPUT_NAMES:
        raise ValueError("prefix output name is not allowlisted")
    held_directory(runtime_fd, runtime_device, runtime_inode, "runtime")
    before = os.stat(name, dir_fd=runtime_fd, follow_symlinks=False)
    if not stat.S_ISREG(before.st_mode):
        raise ValueError("prefix output is not a regular file")
    output_fd = os.open(
        name,
        os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
        dir_fd=runtime_fd,
    )
    try:
        held = os.fstat(output_fd)
        if (
            not stat.S_ISREG(held.st_mode)
            or held.st_dev != before.st_dev
            or held.st_ino != before.st_ino
        ):
            raise ValueError("prefix output identity changed while opening")
        size = held.st_size
        if size > MAX_OUTPUT_BYTES:
            current = os.stat(name, dir_fd=runtime_fd, follow_symlinks=False)
            if (
                current.st_dev != held.st_dev
                or current.st_ino != held.st_ino
                or current.st_size != size
            ):
                raise ValueError("oversized prefix output changed during attestation")
            held_directory(runtime_fd, runtime_device, runtime_inode, "runtime")
            return {"status": "oversized", "size": size}
        chunks: list[bytes] = []
        total = 0
        while True:
            chunk = os.read(output_fd, MAX_OUTPUT_BYTES - total + 1)
            if not chunk:
                break
            chunks.append(chunk)
            total += len(chunk)
            if total > MAX_OUTPUT_BYTES:
                after = os.fstat(output_fd)
                current = os.stat(name, dir_fd=runtime_fd, follow_symlinks=False)
                if (
                    after.st_dev != held.st_dev
                    or after.st_ino != held.st_ino
                    or after.st_size != total
                    or current.st_dev != held.st_dev
                    or current.st_ino != held.st_ino
                    or current.st_size != total
                ):
                    raise ValueError("oversized prefix output changed during read")
                held_directory(runtime_fd, runtime_device, runtime_inode, "runtime")
                return {"status": "oversized", "size": total}
        after = os.fstat(output_fd)
        current = os.stat(name, dir_fd=runtime_fd, follow_symlinks=False)
        if (
            after.st_dev != held.st_dev
            or after.st_ino != held.st_ino
            or after.st_size != total
            or current.st_dev != held.st_dev
            or current.st_ino != held.st_ino
            or current.st_size != total
        ):
            raise ValueError("prefix output changed during bounded read")
        payload = b"".join(chunks)
        return {"status": "captured", "size": len(payload), "hex": payload.hex()}
    finally:
        os.close(output_fd)


def validate_record(record: object) -> bytes:
    if not isinstance(record, dict):
        raise ValueError("prefix initialization diagnostic is not an object")
    expected = {
        "schema", "event", "label", "outcome", "helper_status", "timed_out",
        "identity", "stdout", "stderr",
    }
    if set(record) != expected:
        raise ValueError("prefix initialization diagnostic keys changed")
    if type(record["schema"]) is not int or record["schema"] != 1:
        raise ValueError("prefix initialization diagnostic schema changed")
    if record["event"] != "large-ref-prefix-initialization":
        raise ValueError("prefix initialization diagnostic event changed")
    if record["label"] != LABEL:
        raise ValueError("prefix initialization diagnostic label changed")
    outcome = record["outcome"]
    if outcome not in OUTCOME_VALUES:
        raise ValueError("prefix initialization diagnostic outcome changed")
    helper_status = record["helper_status"]
    if helper_status is not None and (
        type(helper_status) is not int or helper_status < 0 or helper_status > MAX_STATUS
    ):
        raise ValueError("prefix initialization helper status changed")
    if type(record["timed_out"]) is not bool:
        raise ValueError("prefix initialization timeout flag changed")
    identity = record["identity"]
    if identity not in IDENTITY_VALUES:
        raise ValueError("prefix initialization identity outcome changed")
    for stream in ("stdout", "stderr"):
        value = record[stream]
        if not isinstance(value, dict) or set(value) - {"status", "size", "hex"}:
            raise ValueError("prefix initialization output shape changed")
        if value.get("status") not in {"captured", "oversized"}:
            raise ValueError("prefix initialization output status changed")
        size = value.get("size")
        if type(size) is not int or size < 0:
            raise ValueError("prefix initialization output size changed")
        if value["status"] == "captured":
            encoded = value.get("hex")
            if not isinstance(encoded, str) or not re.fullmatch(r"(?:[0-9a-f]{2})*", encoded):
                raise ValueError("prefix initialization output encoding changed")
            if len(encoded) // 2 != size or size > MAX_OUTPUT_BYTES:
                raise ValueError("prefix initialization output bound changed")
        elif "hex" in value:
            raise ValueError("oversized prefix output unexpectedly retained")
    if record["outcome"] == "success" and (
        helper_status != 0
        or record["timed_out"]
        or identity != "verified"
        or record["stdout"]["status"] != "captured"
        or record["stderr"]["status"] != "captured"
    ):
        raise ValueError("successful prefix initialization diagnostic is inconsistent")
    if record["timed_out"] and record["outcome"] != "timeout":
        raise ValueError("timed-out prefix initialization outcome is inconsistent")
    payload = (json.dumps(record, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if len(payload) > MAX_DIAGNOSTIC_BYTES:
        raise ValueError("prefix initialization diagnostic exceeds its bound")
    return payload


def write_diagnostic(
    capture_fd: int,
    capture_device: int,
    capture_inode: int,
    runtime_fd: int,
    runtime_device: int,
    runtime_inode: int,
    helper_status: int | None,
    timed_out: bool,
    identity: str,
) -> bytes:
    if identity not in IDENTITY_VALUES:
        raise ValueError("prefix initialization identity outcome is not allowlisted")
    stdout = read_output(runtime_fd, runtime_device, runtime_inode, "prefix-initialization.stdout")
    stderr = read_output(runtime_fd, runtime_device, runtime_inode, "prefix-initialization.stderr")
    # Status 125 is reserved by run_bounded_helper.py for a stream overflow or
    # bounded capture refusal.  A full stream at that status is therefore a
    # structured output-invalid result even though its retained bytes remain
    # within the capture bound.
    output_invalid = (
        stdout["status"] == "oversized"
        or stderr["status"] == "oversized"
        or (
            helper_status == 125
            and (stdout["size"] == MAX_OUTPUT_BYTES or stderr["size"] == MAX_OUTPUT_BYTES)
        )
    )
    if timed_out:
        outcome = "timeout"
    elif identity != "verified":
        outcome = "identity-failure"
    elif output_invalid:
        outcome = "output-invalid"
    elif helper_status == 0:
        outcome = "success"
    else:
        outcome = "nonzero-exit"
    record: dict[str, Any] = {
        "schema": 1,
        "event": "large-ref-prefix-initialization",
        "label": LABEL,
        "outcome": outcome,
        "helper_status": helper_status,
        "timed_out": timed_out,
        "identity": identity,
        "stdout": stdout,
        "stderr": stderr,
    }
    payload = validate_record(record)
    held_directory(capture_fd, capture_device, capture_inode, "capture")
    try:
        artifact_fd = os.open(
            ARTIFACT_NAME,
            os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
            0o600,
            dir_fd=capture_fd,
        )
    except OSError as error:
        if error.errno == errno.EEXIST:
            raise ValueError("prefix initialization diagnostic already exists") from error
        raise
    try:
        offset = 0
        while offset < len(payload):
            count = os.write(artifact_fd, payload[offset:])
            if count <= 0:
                raise ValueError("prefix initialization diagnostic write made no progress")
            offset += count
        os.fsync(artifact_fd)
        info = os.fstat(artifact_fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size != len(payload):
            raise ValueError("prefix initialization diagnostic identity changed")
        os.lseek(artifact_fd, 0, os.SEEK_SET)
        readback = b""
        while len(readback) < len(payload):
            chunk = os.read(artifact_fd, len(payload) - len(readback))
            if not chunk:
                raise ValueError("prefix initialization diagnostic readback was short")
            readback += chunk
        if readback != payload:
            raise ValueError("prefix initialization diagnostic readback mismatch")
        artifact_device = info.st_dev
        artifact_inode = info.st_ino
    finally:
        os.close(artifact_fd)
    entry = os.stat(ARTIFACT_NAME, dir_fd=capture_fd, follow_symlinks=False)
    if (
        not stat.S_ISREG(entry.st_mode)
        or entry.st_dev != artifact_device
        or entry.st_ino != artifact_inode
        or entry.st_size != len(payload)
    ):
        raise ValueError("prefix initialization diagnostic directory entry changed")
    held_directory(capture_fd, capture_device, capture_inode, "capture")
    return payload


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    parser.add_argument("capture_fd")
    parser.add_argument("capture_device")
    parser.add_argument("capture_inode")
    parser.add_argument("runtime_fd")
    parser.add_argument("runtime_device")
    parser.add_argument("runtime_inode")
    parser.add_argument("helper_status")
    parser.add_argument("timed_out", choices=("0", "1"))
    parser.add_argument("identity", choices=tuple(sorted(IDENTITY_VALUES)))
    return parser


def main() -> int:
    args = build_parser().parse_args()
    capture_fd = bounded_fd(args.capture_fd, "capture FD")
    runtime_fd = bounded_fd(args.runtime_fd, "runtime FD")
    capture_device = bounded_identity(args.capture_device, "capture device")
    capture_inode = bounded_identity(args.capture_inode, "capture inode", inode=True)
    runtime_device = bounded_identity(args.runtime_device, "runtime device")
    runtime_inode = bounded_identity(args.runtime_inode, "runtime inode", inode=True)
    helper_status = bounded_decimal(args.helper_status, "helper status", allow_null=True)
    payload = write_diagnostic(
        capture_fd,
        capture_device,
        capture_inode,
        runtime_fd,
        runtime_device,
        runtime_inode,
        helper_status,
        args.timed_out == "1",
        args.identity,
    )
    if len(payload) > MAX_DIAGNOSTIC_BYTES:
        raise ValueError("prefix initialization diagnostic exceeds its bound")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"prefix initialization diagnostic refused: {error}", file=os.sys.stderr)
        raise SystemExit(2)
