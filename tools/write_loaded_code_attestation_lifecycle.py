#!/usr/bin/env python3
"""Publish privacy-safe schema-8 lifecycle evidence."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import stat


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--role", required=True)
    parser.add_argument("--child-status", choices=("complete", "refused", "failed", "not-started"), required=True)
    parser.add_argument("--child-exit-status", required=True)
    parser.add_argument("--cleanup-status", choices=("clean", "failed", "not-needed"), required=True)
    parser.add_argument("--survivor-count", type=int, required=True)
    parser.add_argument("--retention-status", choices=("retained-verified", "failed"), required=True)
    parser.add_argument("--terminal-status", choices=("complete", "refused", "malformed"), required=True)
    parser.add_argument("--directory-fd", type=int)
    args = parser.parse_args(argv)
    if args.role != "loaded-code-01" or args.survivor_count < 0 or args.child_exit_status != "null" and not args.child_exit_status.isdigit():
        raise SystemExit("lifecycle value refused")
    descriptor = str(args.output).startswith("/proc/") and "/fd/" in str(args.output)
    if not args.output.is_absolute() or (not descriptor and args.output.resolve(strict=False) != args.output):
        raise SystemExit("lifecycle path refused")
    value = {
        "schema": 8,
        "event": "loaded-code-attestation-lifecycle-v8",
        "contract": "ogc-loaded-code-attestation-lifecycle-v1",
        "role": args.role,
        "terminal_status": args.terminal_status,
        "child_status": args.child_status,
        "child_exit_status": None if args.child_exit_status == "null" else int(args.child_exit_status),
        "cleanup_status": args.cleanup_status,
        "retention_status": args.retention_status,
        "survivor_count": args.survivor_count,
        "retry_performed": False,
        "native_execution": False,
    }
    close_parent = args.directory_fd is None
    parent_fd = args.directory_fd
    if parent_fd is None:
        info = os.lstat(args.output.parent)
        if stat.S_ISLNK(info.st_mode) or not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
            raise SystemExit("lifecycle parent refused")
        parent_fd = os.open(args.output.parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    info = os.fstat(parent_fd)
    if stat.S_IMODE(info.st_mode) != 0o700 or info.st_uid != os.getuid() or not stat.S_ISDIR(info.st_mode):
        if close_parent:
            os.close(parent_fd)
        raise SystemExit("lifecycle parent refused")
    try:
        fd = os.open(args.output.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=parent_fd)
        try:
            payload = (json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
            view = memoryview(payload)
            while view:
                count = os.write(fd, view)
                if count <= 0:
                    raise SystemExit("lifecycle write refused")
                view = view[count:]
            os.fsync(fd)
        finally:
            os.close(fd)
    finally:
        if close_parent:
            os.close(parent_fd)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
