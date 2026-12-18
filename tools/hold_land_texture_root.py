#!/usr/bin/env python3
"""Create/verify one v7 root relative to an authenticated parent FD.

This short-lived helper deliberately returns an identity token, not a
descriptor: the shell runner owns the long-lived descriptor and the helper
does not create a socket, daemon, or privilege boundary.  ``--create`` uses
mkdirat/openat with O_NOFOLLOW immediately; ``--verify`` repeats the same
no-follow open against a retained token.  The caller must still revalidate
the token immediately before staging because a short-lived process cannot
transfer its descriptor to Bash.
"""

from __future__ import annotations

import argparse
import os
import stat


def _identity(info: os.stat_result) -> str:
    return f"{info.st_dev}:{info.st_ino}:{info.st_uid}:{stat.S_IMODE(info.st_mode):o}"


def _check_parent(fd: int, device: int, inode: int) -> None:
    info = os.fstat(fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != 0o700 or
            (info.st_dev, info.st_ino) != (device, inode)):
        raise SystemExit("parent identity refused")


def _open_checked(fd: int, leaf: str, expected: str | None) -> str:
    if (not leaf or leaf in {".", ".."} or "/" in leaf or "\\" in leaf or
            "\x00" in leaf):
        raise SystemExit("root leaf refused")
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW
    try:
        child_fd = os.open(leaf, flags, dir_fd=fd)
    except OSError as error:
        raise SystemExit("root open refused") from error
    try:
        opened = os.fstat(child_fd)
        if (not stat.S_ISDIR(opened.st_mode) or opened.st_uid != os.getuid() or
                stat.S_IMODE(opened.st_mode) != 0o700):
            raise SystemExit("root identity refused")
        token = _identity(opened)
        try:
            by_parent = os.stat(leaf, dir_fd=fd, follow_symlinks=False)
        except OSError as error:
            raise SystemExit("root path disappeared") from error
        if (stat.S_ISLNK(by_parent.st_mode) or _identity(by_parent) != token or
                (expected is not None and token != expected)):
            raise SystemExit("root replaced")
        return token
    finally:
        os.close(child_fd)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--parent-fd", type=int, required=True)
    parser.add_argument("--parent-device", type=int, required=True)
    parser.add_argument("--parent-inode", type=int, required=True)
    parser.add_argument("--leaf", required=True)
    parser.add_argument("--create", action="store_true")
    parser.add_argument("--verify")
    args = parser.parse_args()
    if (args.parent_fd < 3 or bool(args.create) == bool(args.verify)):
        raise SystemExit("root operation refused")
    _check_parent(args.parent_fd, args.parent_device, args.parent_inode)
    if args.create:
        try:
            os.mkdir(args.leaf, mode=0o700, dir_fd=args.parent_fd)
        except FileExistsError as error:
            raise SystemExit("root pre-existing") from error
        except OSError as error:
            raise SystemExit("root mkdir refused") from error
        token = _open_checked(args.parent_fd, args.leaf, None)
    else:
        token = _open_checked(args.parent_fd, args.leaf, args.verify)
    print(token)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
