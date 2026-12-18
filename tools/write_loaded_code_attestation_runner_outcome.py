#!/usr/bin/env python3
"""Publish a typed schema-8 runner failure without native evidence."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import stat

FAILURES = {
    "none", "native-helper-timeout", "native-helper-output-overflow",
    "child-exit-before-native-terminal", "child-timeout", "native-log-missing",
    "native-log-invalid", "publication-failed", "cleanup-failed", "survivors-present",
    "root-replaced", "setup-refused",
}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--role", required=True)
    parser.add_argument("--child-status", choices=("complete", "refused", "failed", "not-started"), required=True)
    parser.add_argument("--child-exit-status", required=True)
    parser.add_argument("--failure", choices=sorted(FAILURES), required=True)
    parser.add_argument("--cleanup-status", choices=("clean", "failed", "not-needed"), required=True)
    parser.add_argument("--survivor-count", type=int, required=True)
    # Fake/process-free callers intentionally omit this field and therefore
    # remain marked malformed; the shell-owned native path supplies the
    # validated complete/refused status explicitly.
    parser.add_argument("--terminal-status", choices=("complete", "refused", "malformed"), default="malformed")
    parser.add_argument("--directory-fd", type=int)
    args = parser.parse_args(argv)
    if args.role != "loaded-code-01" or args.survivor_count < 0 or args.child_exit_status != "null" and not args.child_exit_status.isdigit():
        raise SystemExit("runner outcome value refused")
    descriptor = str(args.output).startswith("/proc/") and "/fd/" in str(args.output)
    if not args.output.is_absolute() or (not descriptor and args.output.resolve(strict=False) != args.output):
        raise SystemExit("runner output path refused")
    parent = args.output.parent
    close_parent = args.directory_fd is None
    parent_fd = args.directory_fd
    if parent_fd is None:
        info = os.lstat(parent)
        if stat.S_ISLNK(info.st_mode) or not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
            raise SystemExit("runner output parent refused")
        parent_fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    info = os.fstat(parent_fd)
    if info.st_uid != os.getuid() or not stat.S_ISDIR(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o700:
        if close_parent:
            os.close(parent_fd)
        raise SystemExit("runner output parent refused")
    value = {
        "schema": 8,
        "event": "loaded-code-attestation-runner-terminal-v8",
        "contract": "ogc-loaded-code-attestation-runner-v1",
        "role": args.role,
        "status": "complete" if args.failure == "none" else "malformed",
        "failure": args.failure,
        "native_terminal_status": args.terminal_status,
        "child_status": args.child_status,
        "child_exit_status": None if args.child_exit_status == "null" else int(args.child_exit_status),
        "cleanup_status": args.cleanup_status,
        "survivor_count": args.survivor_count,
        "retry_performed": False,
        "observation_count": 0,
        "native_execution": False,
    }
    fd = os.open(args.output.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=parent_fd)
    try:
        payload = (json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        if os.write(fd, payload) != len(payload):
            raise SystemExit("runner outcome write refused")
        os.fsync(fd)
    finally:
        os.close(fd)
        if close_parent:
            os.close(parent_fd)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
