#!/usr/bin/env python3
"""Publish a bounded v7 runner failure envelope.

This record is deliberately distinct from the native v7 terminal: it proves
only that the authenticated runner reached a typed failure boundary.  It
never carries a native observation, path, command line, environment value, or
raw log content.  The terminal is written before the envelope, and both are
owner-exclusive files.
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import stat



ROLES = {"run-01", "run-02", "run-03"}
MODES = {"fake", "real"}
STATUSES = {"malformed"}
FAILURES = {
    "child-exit-before-native-log",
    "child-timeout-before-native-log",
    "native-log-missing",
    "native-log-invalid",
    "cleanup-failed",
    "survivors-present",
    "retention-failed",
}
STAGES = {"child-wait", "post-child", "post-cleanup", "finalization"}
CHILD = {"complete", "refused", "failed", "not-started"}
CLEANUP = {"clean", "failed", "not-needed"}
RETENTION = {"retained-verified", "failed"}
FINALIZER = {"complete", "refused", "malformed"}
TERMINAL_FIELDS = {
    "schema", "event", "contract", "role", "mode", "status", "failure",
    "launch_stage", "child_status", "child_exit_status", "cleanup_status",
    "retention_status", "finalizer_status", "survivor_count",
    "retry_performed", "observation_count", "native_execution",
}
ENVELOPE_FIELDS = TERMINAL_FIELDS | {"evidence_origin"}


def _status(value: str) -> str:
    if value != "null" and (not value.isdigit() or not 0 <= int(value) <= 255):
        raise SystemExit("child exit status refused")
    return value


def _parent(path: Path, directory_fd: int | None = None,
            directory_device: int | None = None,
            directory_inode: int | None = None,
            *, path_only_test: bool = False) -> tuple[Path, int, bool]:
    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise SystemExit("output path refused")
    parent = path.parent
    if directory_fd is not None:
        if directory_device is None or directory_inode is None or directory_fd < 3:
            raise SystemExit("output directory identity refused")
        try:
            held = os.fstat(directory_fd)
            if (not stat.S_ISDIR(held.st_mode) or held.st_uid != os.getuid() or
                    stat.S_IMODE(held.st_mode) != 0o700 or
                    (held.st_dev, held.st_ino) != (directory_device, directory_inode)):
                raise SystemExit("output directory identity refused")
            held_path = Path(os.path.realpath(f"/proc/self/fd/{directory_fd}"))
            if (parent != held_path or os.path.islink(parent) or
                    os.path.realpath(parent) != str(parent)):
                raise SystemExit("output directory path refused")
            current = os.lstat(parent)
            if (not stat.S_ISDIR(current.st_mode) or current.st_uid != os.getuid() or
                    stat.S_IMODE(current.st_mode) != 0o700 or
                    (current.st_dev, current.st_ino) != (directory_device, directory_inode)):
                raise SystemExit("output directory replaced")
        except OSError as error:
            raise SystemExit("output directory refused") from error
        return parent, directory_fd, False
    if not path_only_test:
        raise SystemExit("descriptor-bound output required")
    try:
        info = os.lstat(parent)
        if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o700 or stat.S_ISLNK(info.st_mode)):
            raise SystemExit("output parent refused")
        fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        opened = os.fstat(fd)
        if ((opened.st_dev, opened.st_ino) != (info.st_dev, info.st_ino) or
                opened.st_uid != os.getuid() or stat.S_IMODE(opened.st_mode) != 0o700):
            os.close(fd)
            raise SystemExit("output parent changed")
        return parent, fd, True
    except OSError as error:
        raise SystemExit("output parent refused") from error


def _write(path: Path, payload: bytes, directory_fd: int | None = None,
           directory_device: int | None = None,
           directory_inode: int | None = None, *, path_only_test: bool = False) -> None:
    _, parent_fd, close_parent = _parent(
        path, directory_fd, directory_device, directory_inode,
        path_only_test=path_only_test)
    fd = -1
    try:
        fd = os.open(path.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL |
                     os.O_CLOEXEC | os.O_NOFOLLOW, 0o600, dir_fd=parent_fd)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise SystemExit("output write refused")
            view = view[count:]
        os.fsync(fd)
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != len(payload)):
            raise SystemExit("output identity refused")
        held = os.fstat(parent_fd)
        current = os.lstat(path.parent)
        if directory_fd is not None:
            held_path = Path(os.path.realpath(f"/proc/self/fd/{parent_fd}"))
            if (path.parent != held_path or os.path.realpath(path.parent) != str(path.parent) or
                    stat.S_ISLNK(current.st_mode) or not stat.S_ISDIR(current.st_mode) or
                    current.st_uid != os.getuid() or
                    stat.S_IMODE(current.st_mode) != 0o700 or
                    (current.st_dev, current.st_ino) != (held.st_dev, held.st_ino) or
                    (held.st_dev, held.st_ino) != (directory_device, directory_inode)):
                raise SystemExit("output directory changed")
    except FileExistsError as error:
        raise SystemExit("output collision") from error
    except OSError as error:
        raise SystemExit("output write refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if close_parent:
            os.close(parent_fd)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--terminal-output", type=Path, required=True)
    parser.add_argument("--envelope-output", type=Path, required=True)
    parser.add_argument("--role", required=True)
    parser.add_argument("--mode", required=True)
    parser.add_argument("--status", required=True)
    parser.add_argument("--failure", required=True)
    parser.add_argument("--launch-stage", required=True)
    parser.add_argument("--child-status", required=True)
    parser.add_argument("--child-exit-status", required=True)
    parser.add_argument("--cleanup-status", required=True)
    parser.add_argument("--retention-status", required=True)
    parser.add_argument("--finalizer-status", required=True)
    parser.add_argument("--survivor-count", type=int, required=True)
    parser.add_argument("--no-retry", action="store_true")
    parser.add_argument("--directory-fd", type=int)
    parser.add_argument("--directory-device", type=int)
    parser.add_argument("--directory-inode", type=int)
    parser.add_argument("--path-only-test", action="store_true")
    args = parser.parse_args()
    if (args.role not in ROLES or args.mode not in MODES or args.status not in STATUSES or
            args.failure not in FAILURES or args.launch_stage not in STAGES or
            args.child_status not in CHILD or args.cleanup_status not in CLEANUP or
            args.retention_status not in RETENTION or args.finalizer_status not in FINALIZER or
            args.survivor_count < 0 or not args.no_retry):
        raise SystemExit("runner outcome value refused")
    if (args.terminal_output == args.envelope_output or
            args.terminal_output.parent != args.envelope_output.parent):
        raise SystemExit("runner output boundary refused")
    child_exit = _status(args.child_exit_status)
    terminal = {
        "schema": 7,
        "event": "land-texture-selection-runner-terminal-v7",
        "contract": "ogc-land-texture-selection-runner-v7",
        "role": args.role,
        "mode": args.mode,
        "status": args.status,
        "failure": args.failure,
        "launch_stage": args.launch_stage,
        "child_status": args.child_status,
        "child_exit_status": None if child_exit == "null" else int(child_exit),
        "cleanup_status": args.cleanup_status,
        "retention_status": args.retention_status,
        "finalizer_status": args.finalizer_status,
        "survivor_count": args.survivor_count,
        "retry_performed": False,
        "observation_count": 0,
        "native_execution": False,
    }
    if set(terminal) != TERMINAL_FIELDS:
        raise SystemExit("runner terminal fields refused")
    envelope = dict(terminal)
    envelope.update({
        "event": "land-texture-selection-runner-envelope-v7",
        "evidence_origin": "authenticated-runner-failure",
    })
    if set(envelope) != ENVELOPE_FIELDS:
        raise SystemExit("runner envelope fields refused")
    terminal_payload = (json.dumps(terminal, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    envelope_payload = (json.dumps(envelope, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    _write(args.terminal_output, terminal_payload, args.directory_fd,
           args.directory_device, args.directory_inode,
           path_only_test=args.path_only_test)
    try:
        _write(args.envelope_output, envelope_payload, args.directory_fd,
               args.directory_device, args.directory_inode,
               path_only_test=args.path_only_test)
    except BaseException:
        # The terminal is intentionally retained as the first durable failure
        # record; callers must report envelope publication failure separately.
        raise
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
