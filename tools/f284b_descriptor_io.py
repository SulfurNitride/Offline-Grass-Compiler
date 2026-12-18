#!/usr/bin/env python3
"""Small descriptor-relative F-284B lock/staging boundary.

The production commands accept only inherited descriptors and bounded scalar
arguments.  They never resolve a destination through a mutable pathname after
the caller's parent descriptor has been authenticated.  ``lock-exec`` is the
FD-transfer boundary used when a shell continuation must retain a flock; the
child command inherits only the lock and explicitly requested descriptors.
"""

from __future__ import annotations

import argparse
import fcntl
import hashlib
import os
from pathlib import Path
import stat
import sys


# Inputs are individually authenticated by the caller, but the descriptor
# broker still needs to admit the largest pinned PE/Steam component.  Keep a
# finite bound substantially below an unbounded ``read`` while covering the
# reviewed 37--49 MiB inputs.
MAX_COMPONENT = 128 * 1024 * 1024
MAX_PATH_PARTS = 32


def _fd(value: str) -> int:
    try:
        result = int(value, 10)
    except ValueError as exc:
        raise SystemExit("descriptor refused") from exc
    if result < 3 or result > 1048575:
        raise SystemExit("descriptor refused")
    return result


def _mode(value: str) -> int:
    if not value.isdigit() or len(value) > 4:
        raise SystemExit("mode refused")
    result = int(value, 8)
    if result not in (0o555, 0o600, 0o644, 0o700, 0o755):
        raise SystemExit("mode refused")
    return result


def _sha_fd(fd: int, limit: int = MAX_COMPONENT) -> tuple[int, str]:
    try:
        os.lseek(fd, 0, os.SEEK_SET)
    except OSError as exc:
        raise SystemExit("source seek refused") from exc
    digest = hashlib.sha256()
    total = 0
    while True:
        chunk = os.read(fd, min(65536, limit + 1 - total))
        if not chunk:
            break
        total += len(chunk)
        if total > limit:
            raise SystemExit("source size refused")
        digest.update(chunk)
    return total, digest.hexdigest()


def _regular(info: os.stat_result, *, uid: int, mode: int, size: int | None = None) -> None:
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != uid or
            stat.S_IMODE(info.st_mode) != mode or
            size is not None and info.st_size != size):
        raise SystemExit("file identity refused")


def _directory(fd: int, uid: int, mode: int = 0o700) -> os.stat_result:
    info = os.fstat(fd)
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != uid or stat.S_IMODE(info.st_mode) != mode:
        raise SystemExit("directory identity refused")
    return info


def _parts(name: str) -> list[str]:
    if (not name or "\x00" in name or "\\" in name or name.startswith("/") or
            any(part in {"", ".", ".."} for part in name.split("/"))):
        raise SystemExit("destination path refused")
    parts = name.split("/")
    if len(parts) > MAX_PATH_PARTS or any(
            len(part) > 128 or not all(ch.isascii() and (ch.isalnum() or ch in "._- ") for ch in part)
            for part in parts):
        raise SystemExit("destination path refused")
    return parts


def copy_descriptor(args: argparse.Namespace) -> int:
    source_fd = _fd(args.source_fd)
    destination_fd = _fd(args.destination_fd)
    expected_uid = int(args.uid, 10)
    expected_size = int(args.size, 10)
    source_mode = _mode(args.source_mode)
    destination_mode = _mode(args.destination_mode)
    expected_sha = args.sha256
    if expected_uid < 0 or expected_size < 1 or len(expected_sha) != 64 or any(
            ch not in "0123456789abcdef" for ch in expected_sha):
        raise SystemExit("copy contract refused")
    source_info = os.fstat(source_fd)
    _regular(source_info, uid=expected_uid, mode=source_mode, size=expected_size)
    source_size, source_sha = _sha_fd(source_fd)
    if (source_size, source_sha) != (expected_size, expected_sha):
        raise SystemExit("source digest refused")
    _directory(destination_fd, os.getuid())
    current_fd = destination_fd
    opened_dirs: list[int] = []
    output_fd = -1
    created_identity: tuple[int, int] | None = None
    try:
        parts = _parts(args.name)
        for part in parts[:-1]:
            next_fd = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
                              dir_fd=current_fd)
            try:
                _directory(next_fd, os.getuid())
            except BaseException:
                os.close(next_fd)
                raise
            opened_dirs.append(next_fd)
            current_fd = next_fd
        leaf = parts[-1]
        output_fd = os.open(leaf, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
                            destination_mode, dir_fd=current_fd)
        # The caller's restrictive umask must not silently change the
        # manifest-declared destination mode.  Apply the fixed mode before
        # the first identity check; the descriptor remains O_NOFOLLOW and
        # O_EXCL-created relative to the held parent.
        os.fchmod(output_fd, destination_mode)
        created = os.fstat(output_fd)
        if not stat.S_ISREG(created.st_mode) or created.st_uid != os.getuid() or stat.S_IMODE(created.st_mode) != destination_mode:
            raise SystemExit("destination identity refused")
        created_identity = (created.st_dev, created.st_ino)
        os.lseek(source_fd, 0, os.SEEK_SET)
        digest = hashlib.sha256()
        total = 0
        while total < expected_size:
            chunk = os.read(source_fd, min(65536, expected_size - total))
            if not chunk:
                raise SystemExit("source truncated")
            view = memoryview(chunk)
            while view:
                count = os.write(output_fd, view)
                if count <= 0:
                    raise SystemExit("destination write refused")
                view = view[count:]
            digest.update(chunk)
            total += len(chunk)
        if total != expected_size or digest.hexdigest() != expected_sha:
            raise SystemExit("copy digest refused")
        os.fsync(output_fd)
        after = os.fstat(output_fd)
        _regular(after, uid=os.getuid(), mode=destination_mode, size=expected_size)
        check_fd = os.open(leaf, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=current_fd)
        try:
            check = os.fstat(check_fd)
            if created_identity != (check.st_dev, check.st_ino):
                raise SystemExit("destination replaced")
            check_size, check_sha = _sha_fd(check_fd)
            if (check_size, check_sha) != (expected_size, expected_sha):
                raise SystemExit("destination digest refused")
        finally:
            os.close(check_fd)
        os.fsync(current_fd)
        os.fsync(destination_fd)
    finally:
        if output_fd >= 0:
            os.close(output_fd)
        for directory_fd in reversed(opened_dirs):
            os.close(directory_fd)
    return 0


def mkdir_descriptor(args: argparse.Namespace) -> int:
    """Create an owner-only directory tree relative to an inherited FD.

    Every component is opened with ``O_NOFOLLOW`` before the next component
    is considered.  Existing components are accepted only when they are
    regular owner-only directories; the final component must be new.
    """
    destination_fd = _fd(args.destination_fd)
    _directory(destination_fd, os.getuid())
    mode = _mode(args.mode)
    parts = _parts(args.name)
    current_fd = destination_fd
    opened_dirs: list[int] = []
    try:
        for index, part in enumerate(parts):
            final = index == len(parts) - 1
            try:
                if final:
                    os.mkdir(part, mode=mode, dir_fd=current_fd)
                else:
                    try:
                        os.mkdir(part, mode=mode, dir_fd=current_fd)
                    except FileExistsError:
                        pass
            except FileExistsError as exc:
                raise SystemExit("directory collision") from exc
            next_fd = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
                              dir_fd=current_fd)
            try:
                _directory(next_fd, os.getuid(), mode)
            except BaseException:
                os.close(next_fd)
                raise
            opened_dirs.append(next_fd)
            current_fd = next_fd
    finally:
        for directory_fd in reversed(opened_dirs):
            os.close(directory_fd)
    return 0


def verify_descriptor(args: argparse.Namespace) -> int:
    """Verify one staged file or directory relative to an inherited root FD."""
    root_fd = _fd(args.root_fd)
    expected_uid = int(args.uid, 10)
    expected_mode = _mode(args.mode)
    parts = _parts(args.name)
    current_fd = root_fd
    opened_dirs: list[int] = []
    leaf_fd = -1
    try:
        for part in parts[:-1]:
            next_fd = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
                              dir_fd=current_fd)
            _directory(next_fd, expected_uid, 0o700)
            opened_dirs.append(next_fd)
            current_fd = next_fd
        leaf = parts[-1]
        if args.kind == "directory":
            leaf_fd = os.open(leaf, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
                              dir_fd=current_fd)
            _directory(leaf_fd, expected_uid, expected_mode)
        else:
            leaf_fd = os.open(leaf, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
                              dir_fd=current_fd)
            info = os.fstat(leaf_fd)
            _regular(info, uid=expected_uid, mode=expected_mode, size=int(args.size, 10))
            total, digest = _sha_fd(leaf_fd)
            if total != int(args.size, 10) or digest != args.sha256:
                raise SystemExit("staged digest refused")
    except (ValueError, OSError) as exc:
        raise SystemExit("staged identity refused") from exc
    finally:
        if leaf_fd >= 0:
            os.close(leaf_fd)
        for directory_fd in reversed(opened_dirs):
            os.close(directory_fd)
    return 0


def _open_parent(path: str, *, uid: int | None = None, mode: int | None = None) -> int:
    if not path.startswith("/") or "\x00" in path:
        raise SystemExit("parent path refused")
    canonical = os.path.realpath(path)
    if canonical != path:
        raise SystemExit("parent path refused")
    # Final-component O_NOFOLLOW alone leaves an intermediate-directory
    # replacement window. Walk from an opened root and reject symlinks at
    # every component while retaining the final descriptor.
    fd = os.open("/", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        for component in [part for part in path.split("/") if part]:
            next_fd = os.open(component, os.O_RDONLY | os.O_DIRECTORY |
                              os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=fd)
            os.close(fd)
            fd = next_fd
        required_uid = os.getuid() if uid is None else uid
        required_mode = 0o700 if mode is None else mode
        _directory(fd, required_uid, required_mode)
    except BaseException:
        os.close(fd)
        raise
    return fd


def directory_identity(args: argparse.Namespace) -> int:
    try:
        uid = int(args.uid, 10)
    except ValueError as exc:
        raise SystemExit("directory identity refused") from exc
    mode = _mode(args.mode)
    fd = _open_parent(args.path, uid=uid, mode=mode)
    try:
        info = os.fstat(fd)
        # The shell contract uses the same octal permission spelling as
        # `stat -c %a` (for example, 700), not Python's decimal mode value
        # (448). Keeping this representation canonical avoids a false
        # parent-identity refusal at the authenticated scope boundary.
        print(f"{info.st_dev}:{info.st_ino}:{info.st_uid}:{stat.S_IMODE(info.st_mode):o}")
    finally:
        os.close(fd)
    return 0


def lock_exec(args: argparse.Namespace) -> int:
    if args.parent_fd is not None:
        parent_fd = _fd(args.parent_fd)
        try:
            parent_info = _directory(parent_fd, os.getuid())
            if (args.parent_device is None or args.parent_inode is None or
                    (parent_info.st_dev, parent_info.st_ino) !=
                    (int(args.parent_device, 10), int(args.parent_inode, 10))):
                raise SystemExit("parent identity refused")
        except (ValueError, OSError) as exc:
            raise SystemExit("parent identity refused") from exc
    else:
        parent_fd = _open_parent(args.parent)
    parent_info = os.fstat(parent_fd)
    if args.parent_device is not None or args.parent_inode is not None:
        try:
            if (args.parent_device is None or args.parent_inode is None or
                    (parent_info.st_dev, parent_info.st_ino) !=
                    (int(args.parent_device, 10), int(args.parent_inode, 10))):
                raise SystemExit("parent identity refused")
        except ValueError as exc:
            raise SystemExit("parent identity refused") from exc
    capture_parent_fd = -1
    capture_parent_info = None
    if args.capture_parent is not None:
        try:
            capture_parent_fd = _open_parent(args.capture_parent, uid=os.getuid(), mode=0o700)
            capture_parent_info = os.fstat(capture_parent_fd)
            if (args.capture_device is None or args.capture_inode is None or
                    (capture_parent_info.st_dev, capture_parent_info.st_ino) !=
                    (int(args.capture_device, 10), int(args.capture_inode, 10))):
                raise SystemExit("capture parent identity refused")
        except (ValueError, OSError) as exc:
            raise SystemExit("capture parent identity refused") from exc
    lock_fd = -1
    try:
        if args.leaf != ".land-v2-native.lock":
            raise SystemExit("lock leaf refused")
        lock_fd = os.open(args.leaf, os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW | os.O_CLOEXEC,
                          0o644, dir_fd=parent_fd)
        lock_info = os.fstat(lock_fd)
        if (not stat.S_ISREG(lock_info.st_mode) or lock_info.st_uid != os.getuid() or
                stat.S_IMODE(lock_info.st_mode) not in (0o600, 0o644, 0o640, 0o400)):
            raise SystemExit("lock identity refused")
        by_parent = os.stat(args.leaf, dir_fd=parent_fd, follow_symlinks=False)
        if ((by_parent.st_dev, by_parent.st_ino) != (lock_info.st_dev, lock_info.st_ino) or
                stat.S_ISLNK(by_parent.st_mode)):
            raise SystemExit("lock replaced")
        fcntl.flock(lock_fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        os.set_inheritable(parent_fd, True)
        os.set_inheritable(lock_fd, True)
        # The inner continuation receives only the small authenticated
        # descriptor contract.  In particular, no caller-supplied token,
        # PATH, loader variables, or arbitrary environment is copied across
        # this re-exec boundary.
        allowed_keys = {
            "F284B_REVIEW_TOKEN", "OBSERVER_SCOPE_INNER", "OBSERVER_SCOPE_UNIT",
            "F284B_FIXTURE_MODE", "F284B_FIXTURE_FAILURE", "OBSERVER_CGROUP_DIR_FD",
            "OBSERVER_CGROUP_DEVICE", "OBSERVER_CGROUP_INODE", "OBSERVER_CGROUP_PATH",
            "OBSERVER_CGROUP_SCOPE_UNIT", "OBSERVER_CGROUP_SCOPE_ENABLED",
            "OBSERVER_CGROUP_TRUSTED_PID", "OBSERVER_CGROUP_TRUSTED_STARTTIME",
            "HOME", "USER", "LOGNAME", "PATH", "LC_ALL", "LANG", "TERM", "SHELL",
            "XDG_RUNTIME_DIR", "DBUS_SESSION_BUS_ADDRESS",
        }
        # These are the descriptor contract needed by the authenticated
        # F-284B continuation.  Keep the set explicit: copying arbitrary
        # F284B_/OBSERVER_ environment entries would make the re-exec an
        # ambient authority boundary.
        allowed_keys.update({
            "F284B_DESCRIPTOR_MODE", "F284B_HELD_FDS", "F284B_HELD_FD_META",
            "F284B_RUNTIME_PARENT_FD", "F284B_RUNTIME_PARENT_DEVICE",
            "F284B_RUNTIME_PARENT_INODE", "F284B_RUNTIME_PARENT_UID",
            "F284B_RUNTIME_PARENT_MODE", "F284B_RUNTIME_PARENT_IDENTITY",
            "F284B_CAPTURE_PARENT_FD", "F284B_CAPTURE_PARENT_DEVICE",
            "F284B_CAPTURE_PARENT_INODE", "F284B_CAPTURE_PARENT_UID",
            "F284B_CAPTURE_PARENT_MODE", "F284B_CAPTURE_PARENT_IDENTITY",
            "F284B_RUNNER_PATH", "F284B_RUNNER_SIZE", "F284B_RUNNER_SHA256",
            "F284B_CGROUP_SCOPE_FD", "F284B_CGROUP_SCOPE_IDENTITY",
            "F284B_CGROUP_SCOPE_SIZE", "F284B_CGROUP_SCOPE_SHA256",
            "F284B_CGROUP_SCOPE_PY_FD", "F284B_CGROUP_SCOPE_PY_IDENTITY",
            "F284B_CGROUP_SCOPE_PY_SIZE", "F284B_CGROUP_SCOPE_PY_SHA256",
            "F284B_OBSERVER_LIFECYCLE_FD", "F284B_OBSERVER_LIFECYCLE_IDENTITY",
            "F284B_OBSERVER_LIFECYCLE_SIZE", "F284B_OBSERVER_LIFECYCLE_SHA256",
            "F284B_PREFIX_SCANNER_FD", "F284B_PREFIX_SCANNER_IDENTITY",
            "F284B_PREFIX_SCANNER_SIZE", "F284B_PREFIX_SCANNER_SHA256",
            "F284B_PREFIX_SCAN_CAPTURE_FD", "F284B_PREFIX_SCAN_CAPTURE_IDENTITY",
            "F284B_PREFIX_SCAN_CAPTURE_SIZE", "F284B_PREFIX_SCAN_CAPTURE_SHA256",
            "F284B_ROOT_HELPER_FD", "F284B_ROOT_HELPER_IDENTITY",
            "F284B_ROOT_HELPER_SIZE", "F284B_ROOT_HELPER_SHA256",
            "F284B_DESCRIPTOR_IO_FD", "F284B_DESCRIPTOR_IO_IDENTITY",
            "F284B_DESCRIPTOR_IO_SIZE", "F284B_DESCRIPTOR_IO_SHA256",
            "F284B_LAND_PRIVATE_ROOT_FD", "F284B_LAND_PRIVATE_ROOT_IDENTITY",
            "F284B_LAND_PRIVATE_ROOT_SIZE", "F284B_LAND_PRIVATE_ROOT_SHA256",
        })
        allowed_environment = {
            key: value for key, value in os.environ.items() if key in allowed_keys
        }
        environment = allowed_environment
        environment["F284B_PARENT_FD"] = str(parent_fd)
        environment["F284B_PARENT_DEVICE"] = str(parent_info.st_dev)
        environment["F284B_PARENT_INODE"] = str(parent_info.st_ino)
        environment["F284B_RUNTIME_PARENT_FD"] = str(parent_fd)
        environment["F284B_RUNTIME_PARENT_DEVICE"] = str(parent_info.st_dev)
        environment["F284B_RUNTIME_PARENT_INODE"] = str(parent_info.st_ino)
        environment["F284B_RUNTIME_PARENT_UID"] = str(parent_info.st_uid)
        environment["F284B_RUNTIME_PARENT_MODE"] = format(stat.S_IMODE(parent_info.st_mode), "o")
        environment["F284B_LOCK_FD"] = str(lock_fd)
        environment["F284B_LOCK_DEVICE"] = str(lock_info.st_dev)
        environment["F284B_LOCK_INODE"] = str(lock_info.st_ino)
        if capture_parent_info is not None:
            environment["F284B_CAPTURE_PARENT_FD"] = str(capture_parent_fd)
            environment["F284B_CAPTURE_PARENT_DEVICE"] = str(capture_parent_info.st_dev)
            environment["F284B_CAPTURE_PARENT_INODE"] = str(capture_parent_info.st_ino)
            environment["F284B_CAPTURE_PARENT_UID"] = str(capture_parent_info.st_uid)
            environment["F284B_CAPTURE_PARENT_MODE"] = format(stat.S_IMODE(capture_parent_info.st_mode), "o")
        # The shell continuation depends on these held descriptors. Mark
        # only the explicitly registered set inheritable; all other opened
        # descriptors remain close-on-exec and are not exposed to it.
        inherited_fds: set[int] = {parent_fd, lock_fd}
        for key in ("F284B_HELD_FDS", "F284B_RUNTIME_PARENT_FD",
                    "F284B_CAPTURE_PARENT_FD", "OBSERVER_CGROUP_DIR_FD"):
            raw = environment.get(key, "")
            values = raw.split() if key == "F284B_HELD_FDS" else [raw]
            for value in values:
                if value:
                    inherited_fds.add(_fd(value))
        for inherited_fd in inherited_fds:
            os.set_inheritable(inherited_fd, True)
        # Close every other descriptor before exec, rather than assuming the
        # caller opened it CLOEXEC. This makes the allowlist effective even
        # for Bash-created descriptors whose inheritability is ambient.
        try:
            open_fds = [int(entry) for entry in os.listdir("/proc/self/fd")
                        if entry.isdigit()]
        except OSError as exc:
            raise SystemExit("inherited descriptor census refused") from exc
        for candidate in open_fds:
            if candidate >= 3 and candidate not in inherited_fds:
                try:
                    os.close(candidate)
                except OSError:
                    pass
        if not args.command:
            raise SystemExit("lock command refused")
        os.execvpe(args.command[0], args.command, environment)
    finally:
        if lock_fd >= 0:
            os.close(lock_fd)
        if capture_parent_fd >= 0:
            os.close(capture_parent_fd)
        os.close(parent_fd)
    return 125


def hold_exec(args: argparse.Namespace) -> int:
    """Authenticate one script, retain its FD, and exec Bash from that FD."""
    path = args.path
    if (not path.startswith("/") or "\x00" in path or os.path.realpath(path) != path or
            os.path.islink(path) or args.mode != "644" or args.uid != str(os.getuid())):
        raise SystemExit("script identity refused")
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as exc:
        raise SystemExit("script open refused") from exc
    try:
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o644 or info.st_size != int(args.size)):
            raise SystemExit("script identity refused")
        total, digest = _sha_fd(fd)
        if total != int(args.size) or digest != args.sha256:
            raise SystemExit("script digest refused")
        if not args.command or args.command[0] != "--":
            raise SystemExit("script command refused")
        command_args = args.command[1:]
        os.set_inheritable(fd, True)
        environment = {
            key: value for key, value in os.environ.items()
            if key.startswith("F284B_") or key.startswith("OBSERVER_") or
            key in {"HOME", "USER", "LOGNAME", "PATH", "LC_ALL", "LANG", "TERM", "SHELL",
                   "XDG_RUNTIME_DIR", "DBUS_SESSION_BUS_ADDRESS"}
        }
        # A held source is also used by the public, launch-closed entrypoint.
        # Only the lock continuation may opt into the real gate; keeping the
        # default at zero prevents a descriptor-authenticated source helper
        # from accidentally turning a preflight into a launch.
        environment["F284B_LOCK_HELD"] = "1" if args.real_gate else "0"
        environment["F284B_REAL_LAUNCH_GATE"] = "1" if args.real_gate else "0"
        # The held lifecycle source is itself an inherited descriptor.  Make
        # its number explicit so the locked shell can close it after Bash has
        # parsed the continuation, rather than accidentally carrying this
        # transient source into the child boundary.
        environment["F284B_CONTINUATION_SOURCE_FD"] = str(fd)
        script = f"/proc/self/fd/{fd}"
        os.execve("/usr/bin/bash", ["/usr/bin/bash", script, *command_args], environment)
    finally:
        os.close(fd)
    return 125


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command_name", required=True)
    copy_parser = subparsers.add_parser("copy")
    copy_parser.add_argument("--source-fd", required=True)
    copy_parser.add_argument("--destination-fd", required=True)
    copy_parser.add_argument("--name", required=True)
    copy_parser.add_argument("--sha256", required=True)
    copy_parser.add_argument("--size", required=True)
    copy_parser.add_argument("--source-mode", required=True)
    copy_parser.add_argument("--destination-mode", required=True)
    copy_parser.add_argument("--uid", required=True)
    mkdir_parser = subparsers.add_parser("mkdir")
    mkdir_parser.add_argument("--destination-fd", required=True)
    mkdir_parser.add_argument("--name", required=True)
    mkdir_parser.add_argument("--mode", required=True)
    directory_parser = subparsers.add_parser("directory-identity")
    directory_parser.add_argument("--path", required=True)
    directory_parser.add_argument("--uid", required=True)
    directory_parser.add_argument("--mode", default="700")
    verify_parser = subparsers.add_parser("verify")
    verify_parser.add_argument("--root-fd", required=True)
    verify_parser.add_argument("--name", required=True)
    verify_parser.add_argument("--kind", choices=("file", "directory"), required=True)
    verify_parser.add_argument("--uid", required=True)
    verify_parser.add_argument("--mode", required=True)
    verify_parser.add_argument("--size", default="0")
    verify_parser.add_argument("--sha256", default="")
    lock_parser = subparsers.add_parser("lock-exec")
    lock_parser.add_argument("--parent")
    lock_parser.add_argument("--parent-fd")
    lock_parser.add_argument("--parent-device")
    lock_parser.add_argument("--parent-inode")
    lock_parser.add_argument("--capture-parent")
    lock_parser.add_argument("--capture-device")
    lock_parser.add_argument("--capture-inode")
    lock_parser.add_argument("--leaf", default=".land-v2-native.lock")
    lock_parser.add_argument("command", nargs=argparse.REMAINDER)
    hold_parser = subparsers.add_parser("hold-exec")
    hold_parser.add_argument("--path", required=True)
    hold_parser.add_argument("--sha256", required=True)
    hold_parser.add_argument("--size", required=True)
    hold_parser.add_argument("--mode", required=True)
    hold_parser.add_argument("--uid", required=True)
    hold_parser.add_argument("--real-gate", action="store_true")
    hold_parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args(argv)
    if args.command_name == "copy":
        return copy_descriptor(args)
    if args.command_name == "mkdir":
        return mkdir_descriptor(args)
    if args.command_name == "directory-identity":
        return directory_identity(args)
    if args.command_name == "verify":
        if args.kind == "file" and (not args.sha256 or not args.size.isdigit() or int(args.size) < 1):
            raise SystemExit("staged contract refused")
        return verify_descriptor(args)
    if args.command_name == "lock-exec":
        if not args.command or args.command[0] != "--":
            raise SystemExit("lock command refused")
        if ((args.parent is None) == (args.parent_fd is None) or
                args.parent_fd is not None and
                (args.parent_device is None or args.parent_inode is None)):
            raise SystemExit("parent contract refused")
        if ((args.capture_parent is None) !=
                (args.capture_device is None or args.capture_inode is None)):
            raise SystemExit("capture parent contract refused")
        args.command = args.command[1:]
        return lock_exec(args)
    if args.command_name == "hold-exec":
        return hold_exec(args)
    raise SystemExit("operation refused")


if __name__ == "__main__":
    raise SystemExit(main())
