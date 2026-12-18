#!/usr/bin/env python3
"""Publish the privacy-bounded v7 lifecycle status record."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import stat


ALLOWED = {
    "schema", "event", "contract", "role", "mode", "terminal_status",
    "child_status", "cleanup_status", "retention_status", "finalizer_status",
    "assets_generation_verified", "assets_staged_verified",
    "assets_prelaunch_verified", "assets_after_child_verified",
    "assets_after_cleanup_verified", "roots_fresh", "survivor_count", "status",
    "launch_stage", "child_exit_status", "retry_performed",
}
BOOL_FIELDS = {
    "assets_generation_verified", "assets_staged_verified", "assets_prelaunch_verified",
    "assets_after_child_verified", "assets_after_cleanup_verified", "roots_fresh",
}
ENUMS = {
    "mode": {"fake", "real"},
    "terminal_status": {"complete", "refused", "invalid"},
    "child_status": {"complete", "refused", "failed", "not-started"},
    "cleanup_status": {"clean", "failed", "not-needed"},
    "retention_status": {"retained-verified", "failed"},
    "finalizer_status": {"complete", "refused", "malformed"},
    "status": {"success", "failed"},
    "launch_stage": {"child-wait", "post-child", "post-cleanup", "finalization"},
}


def _parent(output: Path, directory_fd: int | None, directory_device: int | None,
            directory_inode: int | None, *, path_only_test: bool) -> tuple[int, bool]:
    if not output.is_absolute() or output.resolve(strict=False) != output:
        raise SystemExit("output path refused")
    parent = output.parent
    if directory_fd is None:
        if not path_only_test:
            raise SystemExit("descriptor-bound output required")
        info = os.lstat(parent)
        if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o700 or stat.S_ISLNK(info.st_mode)):
            raise SystemExit("output parent refused")
        fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        close_fd = True
    else:
        if directory_device is None or directory_inode is None or directory_fd < 3:
            raise SystemExit("output directory identity refused")
        fd = directory_fd
        close_fd = False
    try:
        held = os.fstat(fd)
        if (not stat.S_ISDIR(held.st_mode) or held.st_uid != os.getuid() or
                stat.S_IMODE(held.st_mode) != 0o700):
            raise SystemExit("output directory identity refused")
        if directory_fd is not None and (held.st_dev, held.st_ino) != (directory_device, directory_inode):
            raise SystemExit("output directory identity refused")
        if directory_fd is not None:
            held_path = Path(os.path.realpath(f"/proc/self/fd/{fd}"))
            current = os.lstat(parent)
            if (parent != held_path or stat.S_ISLNK(current.st_mode) or
                    not stat.S_ISDIR(current.st_mode) or current.st_uid != os.getuid() or
                    stat.S_IMODE(current.st_mode) != 0o700 or
                    (current.st_dev, current.st_ino) != (directory_device, directory_inode)):
                raise SystemExit("output directory replaced")
        return fd, close_fd
    except BaseException:
        if close_fd:
            os.close(fd)
        raise


def _write(output: Path, payload: bytes, directory_fd: int | None,
           directory_device: int | None, directory_inode: int | None,
           *, path_only_test: bool) -> None:
    parent_fd, close_parent = _parent(
        output, directory_fd, directory_device, directory_inode,
        path_only_test=path_only_test)
    fd = -1
    try:
        fd = os.open(output.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL |
                     os.O_CLOEXEC | os.O_NOFOLLOW, 0o600, dir_fd=parent_fd)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise SystemExit("lifecycle write refused")
            view = view[count:]
        os.fsync(fd)
        final = os.fstat(fd)
        held = os.fstat(parent_fd)
        current = os.lstat(output.parent)
        held_path = Path(os.path.realpath(f"/proc/self/fd/{parent_fd}"))
        if (not stat.S_ISREG(final.st_mode) or final.st_uid != os.getuid() or
                stat.S_IMODE(final.st_mode) != 0o600 or final.st_size != len(payload) or
                (directory_fd is not None and (
                    output.parent != held_path or os.path.realpath(output.parent) != str(output.parent) or
                    stat.S_ISLNK(current.st_mode) or
                    (held.st_dev, held.st_ino) != (directory_device, directory_inode) or
                    not stat.S_ISDIR(current.st_mode) or current.st_uid != os.getuid() or
                    stat.S_IMODE(current.st_mode) != 0o700 or
                    (current.st_dev, current.st_ino) != (held.st_dev, held.st_ino)))):
            raise SystemExit("lifecycle identity refused")
    except FileExistsError as error:
        raise SystemExit("lifecycle collision") from error
    except OSError as error:
        raise SystemExit("lifecycle write refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if close_parent:
            os.close(parent_fd)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--role", required=True)
    parser.add_argument("--mode", required=True)
    parser.add_argument("--terminal-status", required=True)
    parser.add_argument("--child-status", required=True)
    parser.add_argument("--cleanup-status", required=True)
    parser.add_argument("--retention-status", required=True)
    parser.add_argument("--finalizer-status", required=True)
    parser.add_argument("--assets-generation-verified", action="store_true")
    parser.add_argument("--assets-staged-verified", action="store_true")
    parser.add_argument("--assets-prelaunch-verified", action="store_true")
    parser.add_argument("--assets-after-child-verified", action="store_true")
    parser.add_argument("--assets-after-cleanup-verified", action="store_true")
    parser.add_argument("--roots-fresh", action="store_true")
    parser.add_argument("--survivor-count", type=int, required=True)
    parser.add_argument("--status", required=True)
    parser.add_argument("--launch-stage", required=True)
    parser.add_argument("--child-exit-status", required=True)
    parser.add_argument("--no-retry", action="store_true")
    parser.add_argument("--directory-fd", type=int)
    parser.add_argument("--directory-device", type=int)
    parser.add_argument("--directory-inode", type=int)
    parser.add_argument("--path-only-test", action="store_true")
    args = parser.parse_args()
    if not args.role in {"run-01", "run-02", "run-03"}:
        raise SystemExit("role refused")
    values = vars(args)
    for name, choices in ENUMS.items():
        if values[name.replace("-", "_")] not in choices:
            raise SystemExit(f"{name} refused")
    if args.survivor_count < 0 or not args.no_retry:
        raise SystemExit("survivor count refused")
    if args.child_exit_status != "null" and (
            not args.child_exit_status.isdigit() or not 0 <= int(args.child_exit_status) <= 255):
        raise SystemExit("child exit status refused")
    output = args.output
    record = {
        "schema": 1,
        "event": "land-texture-selection-v7-lifecycle",
        "contract": "ogc-land-texture-selection-lifecycle-v7",
        "role": args.role,
        "mode": args.mode,
        "terminal_status": args.terminal_status,
        "child_status": args.child_status,
        "cleanup_status": args.cleanup_status,
        "retention_status": args.retention_status,
        "finalizer_status": args.finalizer_status,
        "assets_generation_verified": args.assets_generation_verified,
        "assets_staged_verified": args.assets_staged_verified,
        "assets_prelaunch_verified": args.assets_prelaunch_verified,
        "assets_after_child_verified": args.assets_after_child_verified,
        "assets_after_cleanup_verified": args.assets_after_cleanup_verified,
        "roots_fresh": args.roots_fresh,
        "survivor_count": args.survivor_count,
        "status": args.status,
        "launch_stage": args.launch_stage,
        "child_exit_status": None if args.child_exit_status == "null" else int(args.child_exit_status),
        "retry_performed": False,
    }
    if set(record) != ALLOWED or any(type(record[key]) is not bool for key in BOOL_FIELDS):
        raise SystemExit("lifecycle fields refused")
    payload = (json.dumps(record, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    _write(output, payload, args.directory_fd, args.directory_device,
           args.directory_inode, path_only_test=args.path_only_test)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
