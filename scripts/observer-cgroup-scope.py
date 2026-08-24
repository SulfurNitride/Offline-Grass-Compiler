#!/usr/bin/env python3
"""Validate the transient cgroup used by the isolated observer runner.

The runner uses a transient per-invocation systemd *service* as the safe
equivalent of a scope.  ``systemd-run --user --scope --wait`` is rejected by
the systemd version shipped by the test host (``--wait`` cannot be combined
with ``--scope``), while a ``--service-type=exec --wait --collect`` unit has
the same bounded lifetime and KillMode=control-group semantics.  This helper
is intentionally strict: it accepts only the current user's unified cgroup,
under app.slice, with the exact generated unit as its final component.
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import stat
import sys


MAX_CGROUP_PROCS_BYTES = 64 * 1024
MAX_CGROUP_PROCS = 4096
UNIT_RE = re.compile(r"^ogc-large-ref-merge-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$")


class ScopeError(ValueError):
    """The transient unit/cgroup cannot be proven to be isolated."""


def cgroup_relative_path() -> str:
    try:
        lines = pathlib.Path("/proc/self/cgroup").read_text(
            encoding="ascii", errors="strict"
        ).splitlines()
    except (OSError, UnicodeError) as error:
        raise ScopeError("cannot read unified self cgroup") from error
    unified = [line[3:] for line in lines if line.startswith("0::")]
    if len(unified) != 1 or not unified[0].startswith("/"):
        raise ScopeError("self cgroup is not a single unified hierarchy")
    if "\x00" in unified[0] or ".." in pathlib.PurePosixPath(unified[0]).parts:
        raise ScopeError("self cgroup path is malformed")
    return unified[0]


def expected_path(unit: str, uid: int | None = None) -> str:
    if not UNIT_RE.fullmatch(unit):
        raise ScopeError("unit name is not an allowlisted unique observer unit")
    actual_uid = os.getuid() if uid is None else uid
    if actual_uid < 0:
        raise ScopeError("uid is outside its bounded range")
    return f"/user.slice/user-{actual_uid}.slice/user@{actual_uid}.service/app.slice/{unit}"


def _open_component_tree(relative: str) -> int:
    root_fd = os.open(
        "/sys/fs/cgroup", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW
    )
    current = root_fd
    opened: list[int] = []
    try:
        for component in relative.strip("/").split("/"):
            if not component or component in {".", ".."}:
                raise ScopeError("cgroup path has an unsafe component")
            child = os.open(
                component,
                os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
                dir_fd=current,
            )
            opened.append(child)
            current = child
        for fd in opened[:-1]:
            os.close(fd)
        os.close(root_fd)
        return opened[-1]
    except Exception:
        for fd in reversed(opened):
            try:
                os.close(fd)
            except OSError:
                pass
        try:
            os.close(root_fd)
        except OSError:
            pass
        raise


def read_members(fd: int) -> list[int]:
    try:
        procs_fd = os.open(
            "cgroup.procs", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=fd
        )
        try:
            info = os.fstat(procs_fd)
            if not stat.S_ISREG(info.st_mode) and not stat.S_ISFIFO(info.st_mode):
                raise ScopeError("cgroup.procs is not a readable control file")
            chunks: list[bytes] = []
            total = 0
            while True:
                chunk = os.read(procs_fd, min(8192, MAX_CGROUP_PROCS_BYTES + 1 - total))
                if not chunk:
                    break
                chunks.append(chunk)
                total += len(chunk)
                if total > MAX_CGROUP_PROCS_BYTES:
                    raise ScopeError("cgroup.procs exceeds its bounded size")
            data = b"".join(chunks)
        finally:
            os.close(procs_fd)
    except OSError as error:
        raise ScopeError(f"cannot read exact cgroup.procs: {error}") from error
    values: list[int] = []
    seen: set[int] = set()
    for line in data.decode("ascii", errors="strict").splitlines():
        if not re.fullmatch(r"[1-9][0-9]*", line):
            raise ScopeError("cgroup.procs contains a malformed PID")
        pid = int(line, 10)
        if pid in seen:
            raise ScopeError("cgroup.procs contains a duplicate PID")
        seen.add(pid)
        values.append(pid)
        if len(values) > MAX_CGROUP_PROCS:
            raise ScopeError("cgroup.procs exceeds its PID cap")
    return values


def validate_self(unit: str) -> tuple[str, int, int, int]:
    relative = cgroup_relative_path()
    wanted = expected_path(unit)
    if relative != wanted:
        raise ScopeError("self is not inside the declared unique observer unit")
    if "/steam" in relative.lower() or "/faugus" in relative.lower() or "terminal" in relative.lower():
        raise ScopeError("observer unit is under a prohibited application scope")
    fd = _open_component_tree(relative)
    try:
        info = os.fstat(fd)
        if not stat.S_ISDIR(info.st_mode):
            raise ScopeError("validated cgroup is not a directory")
        members = read_members(fd)
        if os.getpid() not in members:
            raise ScopeError("current process is absent from the held cgroup")
        return relative, fd, info.st_dev, info.st_ino
    except Exception:
        os.close(fd)
        raise


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unit")
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv)
    relative, fd, device, inode = validate_self(args.unit)
    try:
        print(f"{relative} {device} {inode}")
    finally:
        os.close(fd)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except (OSError, ScopeError, UnicodeError) as error:
        print(f"observer cgroup scope refused: {error}", file=sys.stderr)
        raise SystemExit(3)
