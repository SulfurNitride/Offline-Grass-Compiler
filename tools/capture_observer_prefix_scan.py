#!/usr/bin/env python3
"""Descriptor-bound, bounded capture for the lifecycle prefix scanner.

The caller supplies a held runtime-directory descriptor.  This helper creates
the short-lived capture as an anonymous ``O_TMPFILE`` against that descriptor,
runs the trusted scanner with only its authenticated cgroup descriptor when
scoped, and reads the result back from the held file descriptor.  Its stdout
is a fixed single-line protocol so the Bash caller never has to reopen a
pathname or invoke an FD-inheriting decoder.
"""

from __future__ import annotations

import argparse
import errno
import hashlib
import os
import re
import stat
import subprocess
import sys
from typing import NoReturn


MAX_OUTPUT_BYTES = 65536
MAX_HELPER_FDS = 64
MAX_PROC_METADATA_BYTES = 16 * 1024
MAX_CGROUP_PROCS_BYTES = 64 * 1024
SCANNER_CLEANUP_TIMEOUT_SECONDS = 0.25
MAX_ERROR_BYTES = 512
ERROR_FALLBACK = b"descriptor-bound scanner capture failure detail exceeded bound"


class CaptureError(RuntimeError):
    """The descriptor-bound capture contract could not be proven."""


def fail(message: str) -> NoReturn:
    raise CaptureError(message)


def error_protocol(error: Exception) -> str:
    """Return the bounded ASCII/backslash-escaped refusal protocol."""
    try:
        # The protocol itself is ASCII.  Backslash escaping makes non-ASCII
        # diagnostics deterministic without asking the Bash consumer to
        # interpret locale-dependent UTF-8.  Tab/newline/CR remain literal
        # bytes in the payload and are carried safely as hex.
        payload = str(error).encode("ascii", errors="backslashreplace")
    except Exception:
        payload = ERROR_FALLBACK
    if not payload:
        payload = b"descriptor-bound scanner capture refused"
    if len(payload) > MAX_ERROR_BYTES:
        payload = ERROR_FALLBACK
    return f"error_size={len(payload)} error_payload={payload.hex()}"


def is_directory(mode: int) -> bool:
    return stat.S_ISDIR(mode)


def is_regular(mode: int) -> bool:
    return stat.S_ISREG(mode)


def digest_fd(fd: int, size: int) -> str:
    """Hash a held file without changing its shared open-file offset."""
    digest = hashlib.sha256()
    offset = 0
    try:
        while offset < size:
            chunk = os.pread(fd, min(65536, size - offset), offset)
            if not chunk:
                fail("held scanner descriptor ended before its bound")
            digest.update(chunk)
            offset += len(chunk)
    except OSError as error:
        fail(f"held scanner descriptor cannot be hashed: {error}")
    if offset != size:
        fail("held scanner descriptor hash size is incomplete")
    return digest.hexdigest()


def held_script_fd(path: str) -> int | None:
    """Return a current-process retained script FD, never another /proc PID."""
    match = re.fullmatch(r"/proc/self/fd/([0-9]+)", path)
    if match is None:
        return None
    fd = int(match.group(1), 10)
    if fd < 3 or fd > 1048575:
        fail("held scanner descriptor is outside its bounded range")
    try:
        info = os.fstat(fd)
        shown = os.stat(path, follow_symlinks=True)
    except OSError as error:
        fail(f"held scanner descriptor is unavailable: {error}")
    expected_size = os.environ.get("F284B_PREFIX_SCANNER_SIZE", "")
    expected_sha = os.environ.get("F284B_PREFIX_SCANNER_SHA256", "")
    if (not is_regular(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != 0o644 or
            (info.st_dev, info.st_ino) != (shown.st_dev, shown.st_ino)):
        fail("held scanner descriptor identity is invalid")
    if os.environ.get("F284B_DESCRIPTOR_MODE", "0") == "1":
        if (not re.fullmatch(r"[1-9][0-9]{0,7}", expected_size) or
                not re.fullmatch(r"[0-9a-f]{64}", expected_sha) or
                info.st_size != int(expected_size, 10)):
            fail("held scanner descriptor binding is incomplete")
        if digest_fd(fd, info.st_size) != expected_sha:
            fail("held scanner descriptor digest changed")
    return fd


def close_inherited_fds(keep_fds: tuple[int, ...]) -> None:
    if not keep_fds or any(fd < 3 for fd in keep_fds) or len(set(keep_fds)) != len(keep_fds):
        fail("authenticated inherited-FD set is outside the bounded boundary")
    try:
        entries = os.listdir("/proc/self/fd")
    except OSError as error:
        fail(f"cannot enumerate inherited descriptors: {error}")
    numeric = sorted(int(entry) for entry in entries if entry.isdigit())
    if len(numeric) > MAX_HELPER_FDS:
        fail("inherited descriptor list exceeds its bounded size")
    for fd in numeric:
        if fd >= 3 and fd not in keep_fds:
            try:
                os.close(fd)
            except OSError as error:
                if error.errno != errno.EBADF:
                    fail(f"cannot close inherited descriptor {fd}: {error}")


def verify_runtime_directory(fd: int, device: int, inode: int) -> None:
    try:
        info = os.fstat(fd)
    except OSError as error:
        fail(f"cannot stat held runtime directory: {error}")
    if not is_directory(info.st_mode) or info.st_dev != device or info.st_ino != inode:
        fail("held runtime directory identity changed")


def verify_cgroup_directory(fd: int, device: int, inode: int) -> None:
    try:
        info = os.fstat(fd)
    except OSError as error:
        fail(f"cannot stat held cgroup directory: {error}")
    if not is_directory(info.st_mode) or info.st_dev != device or info.st_ino != inode:
        fail("held cgroup directory identity changed")


def read_proc_metadata(pid: int, name: str) -> bytes:
    if pid <= 0 or name not in {"status", "stat"}:
        fail("trusted process metadata request is outside its bounds")
    try:
        with open(f"/proc/{pid}/{name}", "rb", buffering=0) as stream:
            payload = stream.read(MAX_PROC_METADATA_BYTES + 1)
    except OSError as error:
        fail(f"cannot read trusted process metadata: {error}")
    if len(payload) > MAX_PROC_METADATA_BYTES:
        fail("trusted process metadata exceeds its bounded size")
    return payload


def process_uid(payload: bytes, pid: int) -> int:
    try:
        lines = payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        fail(f"trusted process status is not ASCII: {error}")
    values = [line.split() for line in lines if line.startswith("Uid:")]
    if len(values) != 1 or len(values[0]) != 5:
        fail(f"trusted process {pid} status has an ambiguous UID")
    try:
        uid = int(values[0][1], 10)
    except ValueError as error:
        fail(f"trusted process {pid} status has a malformed UID: {error}")
    if uid < 0:
        fail(f"trusted process {pid} UID is outside its bounds")
    return uid


def process_stat(payload: bytes, pid: int) -> tuple[int, int]:
    close = payload.rfind(b")")
    if close < 0:
        fail(f"trusted process {pid} stat has no complete comm field")
    fields = payload[close + 2 :].split()
    if len(fields) <= 19:
        fail(f"trusted process {pid} stat is truncated")
    try:
        parent_pid = int(fields[1], 10)
        starttime = int(fields[19], 10)
    except ValueError as error:
        fail(f"trusted process {pid} stat is malformed: {error}")
    if parent_pid <= 0 or starttime < 0:
        fail(f"trusted process {pid} stat identity is outside its bounds")
    return parent_pid, starttime


def cgroup_contains(fd: int, pid: int) -> bool:
    try:
        members_fd = os.open("cgroup.procs", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=fd)
        try:
            chunks: list[bytes] = []
            total = 0
            while True:
                chunk = os.read(members_fd, min(8192, MAX_CGROUP_PROCS_BYTES + 1 - total))
                if not chunk:
                    break
                chunks.append(chunk)
                total += len(chunk)
                if total > MAX_CGROUP_PROCS_BYTES:
                    fail("held cgroup.procs exceeds its bounded size")
            payload = b"".join(chunks).decode("ascii")
        finally:
            os.close(members_fd)
    except OSError as error:
        fail(f"cannot read held cgroup membership: {error}")
    except UnicodeDecodeError as error:
        fail(f"held cgroup membership is not ASCII: {error}")
    values: set[int] = set()
    for line in payload.splitlines():
        if not re.fullmatch(r"[1-9][0-9]*", line):
            fail("held cgroup membership contains a malformed PID")
        member = int(line, 10)
        if member in values:
            fail("held cgroup membership contains a duplicate PID")
        values.add(member)
    return pid in values


def verify_capture_helper_identity(args: argparse.Namespace) -> tuple[int, int]:
    """Authenticate this helper before it creates the scanner child."""
    if args.cgroup_fd is None or args.trusted_pid is None or args.trusted_starttime is None:
        fail("scoped capture helper identity is incomplete")
    helper_pid = os.getpid()
    parent_pid = os.getppid()
    if helper_pid == args.trusted_pid or parent_pid != args.trusted_pid:
        fail("capture helper is not directly parented by the trusted runner")
    helper_uid = process_uid(read_proc_metadata(helper_pid, "status"), helper_pid)
    runner_uid = process_uid(read_proc_metadata(args.trusted_pid, "status"), args.trusted_pid)
    if helper_uid != args.uid or runner_uid != args.uid:
        fail("capture helper/runner UID does not match the expected UID")
    helper_parent, helper_starttime = process_stat(
        read_proc_metadata(helper_pid, "stat"), helper_pid
    )
    if helper_parent != args.trusted_pid:
        fail("capture helper parent identity changed")
    _, runner_starttime = process_stat(
        read_proc_metadata(args.trusted_pid, "stat"), args.trusted_pid
    )
    if runner_starttime != args.trusted_starttime:
        fail("trusted runner starttime changed")
    if not cgroup_contains(args.cgroup_fd, helper_pid) or not cgroup_contains(
        args.cgroup_fd, args.trusted_pid
    ):
        fail("capture helper/runner is outside the held cgroup")
    return helper_pid, helper_starttime


def open_anonymous_capture(runtime_fd: int) -> tuple[int, os.stat_result]:
    if not hasattr(os, "O_TMPFILE"):
        fail("anonymous scanner capture is unavailable")
    try:
        fd = os.open(
            ".",
            os.O_RDWR | os.O_TMPFILE | os.O_CLOEXEC,
            0o600,
            dir_fd=runtime_fd,
        )
    except OSError as error:
        fail(f"anonymous scanner capture is unavailable: {error}")
    try:
        info = os.fstat(fd)
    except OSError as error:
        os.close(fd)
        fail(f"cannot stat anonymous scanner capture: {error}")
    if not is_regular(info.st_mode) or info.st_nlink != 0:
        os.close(fd)
        fail("anonymous scanner capture is not an unlinked regular file")
    try:
        runtime_info = os.fstat(runtime_fd)
    except OSError as error:
        os.close(fd)
        fail(f"cannot re-stat runtime directory for anonymous capture: {error}")
    if not is_directory(runtime_info.st_mode) or info.st_dev != runtime_info.st_dev:
        os.close(fd)
        fail("anonymous scanner capture is not on the held runtime filesystem")
    return fd, info


def write_all(fd: int, payload: bytes) -> None:
    offset = 0
    while offset < len(payload):
        try:
            written = os.write(fd, payload[offset:])
        except OSError as error:
            fail(f"scanner capture write failed: {error}")
        if written <= 0:
            fail("scanner capture write made no progress")
        offset += written


def read_exact(fd: int, size: int) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        try:
            chunk = os.read(fd, min(8192, remaining))
        except OSError as error:
            fail(f"scanner capture read failed: {error}")
        if not chunk:
            fail("scanner capture ended before its attested size")
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


def reap_scanner_after_failure(process: subprocess.Popen[bytes]) -> None:
    """Boundedly stop and reap the one scanner child after a capture error."""
    if process.stdout is not None:
        try:
            process.stdout.close()
        except (OSError, ValueError):
            pass
    try:
        process.wait(timeout=0)
        return
    except subprocess.TimeoutExpired:
        pass
    process.terminate()
    try:
        process.wait(timeout=SCANNER_CLEANUP_TIMEOUT_SECONDS)
        return
    except subprocess.TimeoutExpired:
        pass
    process.kill()
    process.wait(timeout=SCANNER_CLEANUP_TIMEOUT_SECONDS)


def run_capture(args: argparse.Namespace) -> tuple[int, int, bytes]:
    if args.limit < 1 or args.limit > MAX_OUTPUT_BYTES:
        fail("scanner output limit is outside its finite bound")
    if args.runtime_fd < 3 or args.runtime_device < 0 or args.runtime_inode < 0:
        fail("runtime directory descriptor identity is outside its bounds")
    verify_runtime_directory(args.runtime_fd, args.runtime_device, args.runtime_inode)
    if args.cgroup_fd is not None:
        if (
            args.cgroup_device is None
            or args.cgroup_inode is None
            or args.trusted_pid is None
            or args.trusted_starttime is None
        ):
            fail("scoped scanner descriptor identity is incomplete")
        verify_cgroup_directory(
            args.cgroup_fd, args.cgroup_device, args.cgroup_inode
        )
        helper_pid, helper_starttime = verify_capture_helper_identity(args)
    else:
        helper_pid = helper_starttime = None
    scanner_fd = held_script_fd(args.scanner)
    if scanner_fd is None and (not os.path.isabs(args.scanner) or
                               os.path.islink(args.scanner) or
                               not os.path.isfile(args.scanner)):
        fail("scanner path is not a real regular file")

    capture_fd, original = open_anonymous_capture(args.runtime_fd)
    payload = bytearray()
    overflow = False
    process: subprocess.Popen[bytes] | None = None
    try:
        scanner_args = [
            sys.executable,
            args.scanner,
            "scan",
            args.proc_root,
            str(args.uid),
            args.runtime_root,
            args.data_path,
            args.prefix_path,
        ]
        if args.cgroup_fd is not None:
            scanner_args.extend(
                [
                    "--cgroup-fd",
                    str(args.cgroup_fd),
                    "--cgroup-device",
                    str(args.cgroup_device),
                    "--cgroup-inode",
                    str(args.cgroup_inode),
                    "--trusted-pid",
                    str(args.trusted_pid),
                    "--trusted-starttime",
                    str(args.trusted_starttime),
                    "--trusted-helper-pid",
                    str(helper_pid),
                    "--trusted-helper-starttime",
                    str(helper_starttime),
                ]
            )
        scanner_pass_fds = [] if args.cgroup_fd is None else [args.cgroup_fd]
        if scanner_fd is not None:
            scanner_pass_fds.append(scanner_fd)
        process = subprocess.Popen(
            scanner_args,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            close_fds=True,
            pass_fds=scanner_pass_fds,
        )
        assert process.stdout is not None
        while len(payload) <= args.limit:
            # ``read`` on a buffered pipe may wait for the requested size;
            # read1 returns currently available bytes so a bounded failure can
            # still terminate a scanner that has not closed stdout.
            chunk = process.stdout.read1(min(8192, args.limit + 1 - len(payload)))
            if not chunk:
                break
            write_all(capture_fd, chunk)
            payload.extend(chunk)
            if len(payload) > args.limit:
                overflow = True
                break
        if overflow:
            process.stdout.close()
            try:
                process.wait(timeout=SCANNER_CLEANUP_TIMEOUT_SECONDS)
            except subprocess.TimeoutExpired:
                reap_scanner_after_failure(process)
                fail("scanner exceeded its bounded output and did not exit")
        scanner_status = process.wait()
        if scanner_status < 0:
            scanner_status = 128 + (-scanner_status)
        try:
            os.lseek(capture_fd, 0, os.SEEK_SET)
        except OSError as error:
            fail(f"scanner capture seek failed: {error}")
        info = os.fstat(capture_fd)
        expected_size = len(payload)
        if (
            not is_regular(info.st_mode)
            or info.st_dev != original.st_dev
            or info.st_ino != original.st_ino
            or info.st_nlink != 0
            or info.st_size != expected_size
        ):
            fail("scanner capture descriptor size or identity changed")
        reread = read_exact(capture_fd, expected_size)
        if reread != bytes(payload) or b"\0" in reread:
            fail("scanner capture readback was not exact text-safe data")
        return scanner_status, int(overflow), reread
    except Exception as original_error:
        # The anonymous file has no namespace entry to clean up. Its held
        # descriptor is closed below on every success or failure path. If a
        # scanner was started, its direct-child handle is boundedly reaped;
        # a failed reap is itself fail-closed and retains the original error
        # as the exception cause.
        if process is not None:
            try:
                reap_scanner_after_failure(process)
            except Exception as cleanup_error:
                raise CaptureError(
                    "scanner child could not be reaped after capture failure"
                ) from original_error
        raise
    finally:
        try:
            os.close(capture_fd)
        except OSError:
            pass


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--runtime-fd", type=int, required=True)
    parser.add_argument("--runtime-device", type=int, required=True)
    parser.add_argument("--runtime-inode", type=int, required=True)
    parser.add_argument("--limit", type=int, required=True)
    parser.add_argument("--scanner", required=True)
    parser.add_argument("--proc-root", required=True)
    parser.add_argument("--uid", type=int, required=True)
    parser.add_argument("--runtime-root", required=True)
    parser.add_argument("--data-path", required=True)
    parser.add_argument("--prefix-path", required=True)
    parser.add_argument("--cgroup-fd", type=int)
    parser.add_argument("--cgroup-device", type=int)
    parser.add_argument("--cgroup-inode", type=int)
    parser.add_argument("--trusted-pid", type=int)
    parser.add_argument("--trusted-starttime", type=int)
    return parser.parse_args(argv)


def main(argv: list[str]) -> int:
    args = parse_args(argv)
    cgroup_values = (
        args.cgroup_fd,
        args.cgroup_device,
        args.cgroup_inode,
        args.trusted_pid,
        args.trusted_starttime,
    )
    if any(value is not None for value in cgroup_values) and not all(
        value is not None for value in cgroup_values
    ):
        fail("cgroup descriptor identity is incomplete")
    if args.runtime_fd < 3:
        fail("runtime directory descriptor is outside the inherited-FD boundary")
    verify_runtime_directory(args.runtime_fd, args.runtime_device, args.runtime_inode)
    keep_fds = [args.runtime_fd]
    scanner_fd = held_script_fd(args.scanner)
    if scanner_fd is not None:
        keep_fds.append(scanner_fd)
    if args.cgroup_fd is not None:
        if args.cgroup_fd < 3 or args.trusted_pid is None or args.trusted_pid <= 0:
            fail("scoped scanner descriptor identity is outside its bounds")
        if args.trusted_starttime is None or args.trusted_starttime < 0:
            fail("trusted runner identity is outside its bounds")
        verify_cgroup_directory(args.cgroup_fd, args.cgroup_device, args.cgroup_inode)
        keep_fds.append(args.cgroup_fd)
    close_inherited_fds(tuple(keep_fds))
    status, overflow, payload = run_capture(args)
    escaped = "".join(f"\\x{value:02x}" for value in payload)
    print(f"status={status} overflow={overflow} size={len(payload)} payload={escaped}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except (CaptureError, OSError, ValueError) as error:
        # Keep helper failures bounded and machine-readable.  The lifecycle
        # caller deliberately ignores stderr and accepts only this protocol.
        print(error_protocol(error))
        raise SystemExit(2)
