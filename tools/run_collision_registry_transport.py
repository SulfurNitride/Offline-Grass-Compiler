#!/usr/bin/env python3
"""Run the collision registry query through an ephemeral fixed command file.

The caller holds the dedicated Proton prefix directory descriptor and keeps it
open across this process boundary.  This helper creates one fixed command and
one fixed output file below ``drive_c`` using descriptor-relative operations,
invokes only that command, validates the bounded output through the existing
privacy-preserving validator, and removes every transport file before
publishing a numeric-only result line.  Query bytes are never written to a
diagnostic artifact or emitted on stdout/stderr.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import stat
import subprocess
import sys


MAX_TRANSPORT_BYTES = 65_536
MAX_TIMEOUT_SECONDS = 60.0
MAX_IDENTITY = 2**63 - 1
MAX_TOOL_BYTES = 4 * 1024 * 1024
MAX_PROTOCOL_BYTES = 512
REGISTRY_DIRECTORY = "ogc-registry"
QUERY_SCRIPT = "query-installed-path.cmd"
QUERY_OUTPUT = "installed-path-query.txt"
REGISTRY_KEY = (
    r"HKLM\Software\Wow6432Node\Bethesda Softworks\Skyrim Special Edition"
)
STATUS_OVERSIZE = 9
QUERY_SCRIPT_BYTES = (
    b"@echo off\r\n"
    b"reg.exe query \"HKLM\\Software\\Wow6432Node\\Bethesda Softworks\\Skyrim Special Edition\" "
    b"/v \"installed path\" >\"C:\\ogc-registry\\installed-path-query.txt\" 2>&1\r\n"
    b"exit /b %errorlevel%\r\n"
)
PROFILE_DIAGNOSTIC_CATEGORIES = frozenset({
    "source-path-refused", "source-open-refused", "source-identity-refused",
    "source-hash-refused", "selected-profile-refused", "loader-compile-refused",
    "command-status-unavailable",
})

# Load the profile-attestor from a freshly O_NOFOLLOW-opened source.  This
# fixed loader hashes and closes the source FD before the attestor can invoke
# Proton, so the child cannot execute a replaced pathname or inherit the
# transport/validator descriptors.
ATTESTED_PROFILE_LOADER = r'''
import hashlib
import os
import stat
import sys

MAX_BYTES = 4 * 1024 * 1024
MAX_ARGC = 64
MAX_ARG_BYTES = 4096
MAX_TOTAL_ARG_BYTES = 65536
DIAGNOSTIC_MAX_BYTES = 512
DIAGNOSTIC_CATEGORIES = {
    "source-path-refused", "source-open-refused", "source-identity-refused",
    "source-hash-refused", "selected-profile-refused", "loader-compile-refused",
    "command-status-unavailable",
}
def diagnostic(category):
    if category not in DIAGNOSTIC_CATEGORIES:
        return
    value = os.environ.pop("OGC_PROFILE_DIAGNOSTIC_FD", "")
    if not value.isdigit() or not (3 <= int(value) <= 1048575):
        return
    fd = int(value)
    payload = ("profile-status=" + category + "\n").encode("ascii")
    if len(payload) > DIAGNOSTIC_MAX_BYTES:
        return
    try:
        os.set_inheritable(fd, True)
        os.write(fd, payload)
    except OSError:
        pass
    finally:
        try:
            os.close(fd)
        except OSError:
            pass
path = sys.argv[1]
expected = sys.argv[2]
arguments = sys.argv[3:]
if (not os.path.isabs(path) or os.path.realpath(path) != path or
        len(arguments) > MAX_ARGC or
        any(len(item.encode("utf-8")) > MAX_ARG_BYTES for item in arguments) or
        sum(len(item.encode("utf-8")) for item in arguments) > MAX_TOTAL_ARG_BYTES):
    diagnostic("source-path-refused")
    raise SystemExit(125)
if (len(expected) != 64 or
        any(character not in "0123456789abcdef" for character in expected)):
    diagnostic("source-hash-refused")
    raise SystemExit(125)
try:
    path_before = os.lstat(path)
except OSError:
    diagnostic("source-path-refused")
    raise SystemExit(125)
if (stat.S_ISLNK(path_before.st_mode) or not os.path.isfile(path) or
        path_before.st_size < 1 or path_before.st_size > MAX_BYTES):
    diagnostic("source-identity-refused")
    raise SystemExit(125)
fd = -1
chunks = []
try:
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError:
        diagnostic("source-open-refused")
        raise SystemExit(125)
    before = os.fstat(fd)
    if (before.st_dev, before.st_ino, before.st_mode, before.st_size) != (
            path_before.st_dev, path_before.st_ino, path_before.st_mode,
            path_before.st_size):
        diagnostic("source-identity-refused")
        raise SystemExit(125)
    os.lseek(fd, 0, os.SEEK_SET)
    digest = hashlib.sha256()
    remaining = before.st_size
    while remaining:
        chunk = os.read(fd, min(65536, remaining))
        if not chunk:
            diagnostic("source-hash-refused")
            raise SystemExit(125)
        digest.update(chunk)
        chunks.append(chunk)
        remaining -= len(chunk)
    after = os.fstat(fd)
    path_after = os.lstat(path)
    if ((after.st_dev, after.st_ino, after.st_mode, after.st_size) != (
                before.st_dev, before.st_ino, before.st_mode, before.st_size) or
            stat.S_ISLNK(path_after.st_mode) or
            (path_after.st_dev, path_after.st_ino, path_after.st_mode,
             path_after.st_size) != (before.st_dev, before.st_ino,
                                     before.st_mode, before.st_size)):
        diagnostic("source-identity-refused")
        raise SystemExit(125)
    if digest.hexdigest() != expected:
        diagnostic("source-hash-refused")
        raise SystemExit(125)
finally:
    if fd >= 0:
        os.close(fd)
namespace = {"__name__": "__main__", "__file__": path}
sys.argv = [path, *arguments]
# Keep the diagnostic descriptor CLOEXEC while trusted profile code runs.  A
# profile source must explicitly make it inheritable for one fixed status
# write; an unexpected source therefore cannot leak the pipe into Proton.
diagnostic_fd_value = os.environ.get("OGC_PROFILE_DIAGNOSTIC_FD", "")
if diagnostic_fd_value.isdigit():
    diagnostic_fd = int(diagnostic_fd_value)
    if 3 <= diagnostic_fd <= 1048575:
        try:
            os.set_inheritable(diagnostic_fd, False)
        except OSError:
            pass
try:
    code = compile(b"".join(chunks), path, "exec")
except (SyntaxError, ValueError, TypeError):
    diagnostic("loader-compile-refused")
    raise SystemExit(125)
exec(code, namespace)
'''


def _source_identity(path: str, label: str) -> os.stat_result:
    if (
        not isinstance(path, str)
        or not os.path.isabs(path)
        or os.path.realpath(path) != path
        or os.path.islink(path)
    ):
        raise ValueError(f"{label} is not canonical")
    info = os.lstat(path)
    if not stat.S_ISREG(info.st_mode) or info.st_size < 1 or info.st_size > MAX_TOOL_BYTES:
        raise ValueError(f"{label} is not a bounded regular file")
    return info


def load_verified_source(path: str, expected_digest: str, label: str) -> bytes:
    """Open, verify, and close one source before any source code executes."""
    expected = bounded_digest(expected_digest, f"{label} hash")
    path_before = _source_identity(path, label)
    fd = -1
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
        before = os.fstat(fd)
        if (before.st_dev, before.st_ino, before.st_mode, before.st_size) != (
            path_before.st_dev,
            path_before.st_ino,
            path_before.st_mode,
            path_before.st_size,
        ):
            raise ValueError(f"{label} namespace changed before read")
        os.lseek(fd, 0, os.SEEK_SET)
        digest = hashlib.sha256()
        chunks: list[bytes] = []
        remaining = before.st_size
        while remaining:
            chunk = os.read(fd, min(64 * 1024, remaining))
            if not chunk:
                raise ValueError(f"{label} ended during bounded read")
            digest.update(chunk)
            chunks.append(chunk)
            remaining -= len(chunk)
        after = os.fstat(fd)
        path_after = os.lstat(path)
        if (
            digest.hexdigest() != expected
            or (after.st_dev, after.st_ino, after.st_mode, after.st_size)
            != (before.st_dev, before.st_ino, before.st_mode, before.st_size)
            or stat.S_ISLNK(path_after.st_mode)
            or (path_after.st_dev, path_after.st_ino, path_after.st_mode, path_after.st_size)
            != (before.st_dev, before.st_ino, before.st_mode, before.st_size)
        ):
            raise ValueError(f"{label} hash or namespace changed after read")
        return b"".join(chunks)
    finally:
        if fd >= 0:
            os.close(fd)


def bounded_int(value: str, name: str, *, minimum: int = 0) -> int:
    if not re.fullmatch(r"[0-9]+", value):
        raise ValueError(f"{name} is not bounded")
    result = int(value, 10)
    if result < minimum or result > MAX_IDENTITY:
        raise ValueError(f"{name} is outside its bound")
    return result


def bounded_prefix_fd(value: str) -> int:
    result = bounded_int(value, "prefix FD", minimum=3)
    if result > 1_048_575:
        raise ValueError("prefix FD is outside its bound")
    return result


def bounded_digest(value: str, name: str) -> str:
    if not re.fullmatch(r"[0-9a-f]{64}", value):
        raise ValueError(f"{name} is not lowercase SHA-256")
    return value


def require_directory(fd: int, device: int, inode: int) -> os.stat_result:
    info = os.fstat(fd)
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_dev != device
        or info.st_ino != inode
    ):
        raise ValueError("prefix directory identity changed")
    return info


def require_directory_identity(
    fd: int, expected: os.stat_result, label: str
) -> os.stat_result:
    info = os.fstat(fd)
    if (
        not stat.S_ISDIR(info.st_mode)
        or stat.S_IMODE(info.st_mode) != stat.S_IMODE(expected.st_mode)
        or info.st_dev != expected.st_dev
        or info.st_ino != expected.st_ino
    ):
        raise ValueError(f"{label} identity changed")
    return info


def require_regular_input(path: str, label: str) -> os.stat_result:
    if (
        not os.path.isabs(path)
        or os.path.realpath(path) != path
        or os.path.islink(path)
    ):
        raise ValueError(f"{label} is not canonical")
    info = os.stat(path, follow_symlinks=False)
    if not stat.S_ISREG(info.st_mode):
        raise ValueError(f"{label} is not a regular file")
    if info.st_size < 1 or info.st_size > MAX_TOOL_BYTES:
        raise ValueError(f"{label} is not a bounded regular file")
    return info


def require_path_unchanged(path: str, expected: os.stat_result, label: str) -> None:
    info = require_regular_input(path, label)
    if (
        info.st_dev != expected.st_dev
        or info.st_ino != expected.st_ino
        or info.st_mode != expected.st_mode
        or info.st_size != expected.st_size
    ):
        raise ValueError(f"{label} identity changed")


def write_exact(fd: int, payload: bytes) -> os.stat_result:
    if len(payload) > MAX_TRANSPORT_BYTES:
        raise ValueError("transport payload exceeds bound")
    offset = 0
    while offset < len(payload):
        count = os.write(fd, payload[offset:])
        if count <= 0:
            raise ValueError("transport write made no progress")
        offset += count
    os.fsync(fd)
    info = os.fstat(fd)
    if (
        not stat.S_ISREG(info.st_mode)
        or stat.S_IMODE(info.st_mode) != 0o600
        or info.st_size != len(payload)
    ):
        raise ValueError("transport file identity changed after write")
    return info


def read_exact(fd: int, expected_size: int) -> bytes:
    if expected_size < 0 or expected_size > MAX_TRANSPORT_BYTES:
        raise ValueError("transport output exceeds bound")
    os.lseek(fd, 0, os.SEEK_SET)
    chunks: list[bytes] = []
    remaining = expected_size
    while remaining:
        chunk = os.read(fd, remaining)
        if not chunk:
            raise ValueError("transport output was short")
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


def check_same_file(
    fd: int, expected: os.stat_result, *, expected_size: int | None = None
) -> os.stat_result:
    info = os.fstat(fd)
    if (
        not stat.S_ISREG(info.st_mode)
        or stat.S_IMODE(info.st_mode) != 0o600
        or info.st_dev != expected.st_dev
        or info.st_ino != expected.st_ino
        or (expected_size is not None and info.st_size != expected_size)
    ):
        raise ValueError("transport file namespace or size changed")
    return info


def open_fixed_file(directory_fd: int, name: str, flags: int) -> int:
    return os.open(
        name,
        flags | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
        0o600,
        dir_fd=directory_fd,
    )


def require_owned_entry(
    directory_fd: int, name: str, expected: os.stat_result
) -> os.stat_result:
    try:
        entry = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
    except FileNotFoundError as error:
        raise ValueError(f"transport entry {name} disappeared before cleanup") from error
    if (
        not stat.S_ISREG(entry.st_mode)
        or stat.S_IMODE(entry.st_mode) != 0o600
        or entry.st_dev != expected.st_dev
        or entry.st_ino != expected.st_ino
        or entry.st_size != expected.st_size
    ):
        raise ValueError(f"transport entry {name} was replaced before cleanup")
    return entry


def unlink_owned(
    directory_fd: int, name: str, expected: os.stat_result
) -> None:
    require_owned_entry(directory_fd, name, expected)
    os.unlink(name, dir_fd=directory_fd)
    require_absent(directory_fd, name)


def require_owned_directory_entry(
    parent_fd: int, name: str, expected: os.stat_result
) -> os.stat_result:
    try:
        entry = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
    except FileNotFoundError as error:
        raise ValueError(f"transport directory {name} disappeared before cleanup") from error
    if (
        not stat.S_ISDIR(entry.st_mode)
        or stat.S_IMODE(entry.st_mode) != stat.S_IMODE(expected.st_mode)
        or entry.st_dev != expected.st_dev
        or entry.st_ino != expected.st_ino
    ):
        raise ValueError(f"transport directory {name} was replaced before cleanup")
    return entry


def cleanup_transport_directory(
    drive_fd: int,
    registry_fd: int,
    drive_info: os.stat_result,
    registry_info: os.stat_result,
    script_info: os.stat_result,
    output_info: os.stat_result,
) -> bool:
    """Remove only this invocation's files and directory, proving ownership."""
    files_owned = True
    for name, expected in (
        (QUERY_SCRIPT, script_info),
        (QUERY_OUTPUT, output_info),
    ):
        try:
            unlink_owned(registry_fd, name, expected)
        except (OSError, ValueError):
            files_owned = False
    if not files_owned:
        return False
    try:
        require_directory_identity(drive_fd, drive_info, "prefix drive directory")
        require_directory_identity(
            registry_fd, registry_info, "registry transport directory"
        )
        require_owned_directory_entry(drive_fd, REGISTRY_DIRECTORY, registry_info)
        os.fsync(registry_fd)
        os.fsync(drive_fd)
        os.rmdir(REGISTRY_DIRECTORY, dir_fd=drive_fd)
        os.fsync(drive_fd)
        require_absent(drive_fd, REGISTRY_DIRECTORY)
    except (OSError, ValueError):
        return False
    return True


def require_absent(directory_fd: int, name: str) -> None:
    try:
        os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
    except FileNotFoundError:
        return
    raise ValueError("transport file remains after cleanup")


def run_producer(
    proton: str,
    timeout_seconds: float = MAX_TIMEOUT_SECONDS,
    profile_digest: str | None = None,
) -> tuple[str, int | None]:
    if profile_digest is None:
        return "transport", None
    diagnostic_read = -1
    diagnostic_write = -1
    query: subprocess.CompletedProcess[bytes] | None = None
    timed_out = False
    try:
        diagnostic_read, diagnostic_write = os.pipe2(os.O_CLOEXEC)
        os.set_inheritable(diagnostic_write, True)
        proton_arguments = [
            "run",
            "cmd.exe",
            "/d",
            "/s",
            "/c",
            r"call C:\ogc-registry\query-installed-path.cmd",
        ]
        command = [
            sys.executable,
            "-c",
            ATTESTED_PROFILE_LOADER,
            proton,
            profile_digest,
            *proton_arguments,
        ]
        query = subprocess.run(
            command,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            env={**os.environ, "OGC_PROFILE_DIAGNOSTIC_FD": str(diagnostic_write)},
            check=False,
            close_fds=True,
            pass_fds=(diagnostic_write,),
            timeout=timeout_seconds,
        )
    except subprocess.TimeoutExpired:
        timed_out = True
    except (OSError, ValueError):
        return "transport", None
    finally:
        if diagnostic_write >= 0:
            os.close(diagnostic_write)
            diagnostic_write = -1
    diagnostic_data = bytearray()
    if diagnostic_read >= 0:
        try:
            while len(diagnostic_data) <= MAX_PROTOCOL_BYTES:
                chunk = os.read(diagnostic_read, MAX_PROTOCOL_BYTES + 1 - len(diagnostic_data))
                if not chunk:
                    break
                diagnostic_data.extend(chunk)
        except OSError:
            return "transport", None
        finally:
            os.close(diagnostic_read)
            diagnostic_read = -1
    # The transport always configures the diagnostic pipe.  Exactly one
    # executable-wrapper marker is therefore required before any child status
    # can be attributed to Proton or before registry bytes reach validation.
    try:
        diagnostic_line = diagnostic_data.decode("ascii")
    except UnicodeDecodeError:
        return "profile-status-unavailable", None
    if (
        len(diagnostic_data) > MAX_PROTOCOL_BYTES
        or diagnostic_line != "profile-status=profile-attested\n"
    ):
        if diagnostic_line.startswith("profile-status=") and diagnostic_line.endswith("\n"):
            profile_reason = diagnostic_line[:-1].removeprefix("profile-status=")
            if profile_reason in PROFILE_DIAGNOSTIC_CATEGORIES:
                return f"profile-{profile_reason}", None
        return "profile-status-unavailable", None
    if timed_out:
        return "child-timeout", None
    if query is None:
        return "profile-status-unavailable", None
    if query.returncode == 125 or query.returncode < 0:
        return "child-status-unavailable", None
    if query.returncode != 0:
        return "child-nonzero", query.returncode
    return "success", 0


def run_validator_source(
    validator_path: str,
    validator_digest: str,
    expected_path: str,
    output_data: bytes,
) -> tuple[str, int | None]:
    try:
        source = load_verified_source(
            validator_path, validator_digest, "registry validator"
        )
        namespace: dict[str, object] = {
            "__name__": "ogc_attested_collision_validator",
            "__file__": validator_path,
        }
        exec(compile(source, validator_path, "exec"), namespace)
        validate = namespace.get("validate_query_bytes")
        if not callable(validate):
            return "transport", None
        try:
            validate(output_data, expected_path)
        except BaseException as error:
            status = getattr(error, "status", None)
            if type(status) is int and 1 <= status <= 124:
                result = ("validator", status)
            else:
                result = ("transport", None)
        else:
            result = ("success", 0)
        # Reopen/reverify the exact source after validation without executing
        # it again. This catches an in-place or namespace mutation during the
        # operation while preserving the one-time top-level execution.
        if load_verified_source(
            validator_path, validator_digest, "registry validator"
        ) != source:
            return "transport", None
        return result
    except (OSError, ValueError, SyntaxError, TypeError):
        return "transport", None


def protocol(result: str, child_status: int | None, validator_status: int | None) -> None:
    def value(item: int | None) -> str:
        return "null" if item is None else str(item)

    if result not in {
        "success", "validator", "child-nonzero", "child-timeout",
        "child-status-unavailable", "profile-status-unavailable",
        "cleanup-failed", "transport",
        *tuple(f"profile-{item}" for item in PROFILE_DIAGNOSTIC_CATEGORIES),
    }:
        raise ValueError("transport result is not allowlisted")
    payload = (
        f"result={result};child_status={value(child_status)};"
        f"validator_status={value(validator_status)}\n"
    )
    if len(payload.encode("ascii")) > MAX_PROTOCOL_BYTES:
        raise ValueError("transport protocol exceeds its bound")
    sys.stdout.write(payload)


def run(args: argparse.Namespace) -> int:
    timeout_seconds = float(getattr(args, "timeout_seconds", MAX_TIMEOUT_SECONDS))
    if not (0.001 <= timeout_seconds <= MAX_TIMEOUT_SECONDS):
        raise ValueError("transport timeout is outside its bound")
    proton_info = require_regular_input(args.proton, "profile attestor")
    profile_digest = bounded_digest(
        args.profile_attestor_sha256, "profile attestor hash"
    )
    validator_info = require_regular_input(args.validator_path, "registry validator")
    validator_digest = bounded_digest(
        args.validator_sha256, "registry validator hash"
    )
    prefix_fd = bounded_prefix_fd(args.prefix_fd)
    prefix_device = bounded_int(args.prefix_device, "prefix device")
    prefix_inode = bounded_int(args.prefix_inode, "prefix inode", minimum=1)
    require_directory(prefix_fd, prefix_device, prefix_inode)

    drive_fd = -1
    registry_fd = -1
    script_fd = -1
    output_fd = -1
    script_info: os.stat_result | None = None
    output_info: os.stat_result | None = None
    output_cleanup_info: os.stat_result | None = None
    result = "transport"
    child_status: int | None = None
    validator_status: int | None = None
    cleanup_ok = False
    output_oversize = False
    try:
        drive_fd = os.open(
            "drive_c", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=prefix_fd,
        )
        drive_info = os.fstat(drive_fd)
        if not stat.S_ISDIR(drive_info.st_mode) or drive_info.st_dev != prefix_device:
            raise ValueError("prefix drive directory identity changed")
        registry_fd = os.mkdir(REGISTRY_DIRECTORY, 0o700, dir_fd=drive_fd) or os.open(
            REGISTRY_DIRECTORY,
            os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=drive_fd,
        )
        # os.mkdir returns None; the expression above deliberately opens the
        # just-created directory and raises on any pre-existing namespace.
        registry_info = os.fstat(registry_fd)
        if not stat.S_ISDIR(registry_info.st_mode) or stat.S_IMODE(registry_info.st_mode) != 0o700:
            raise ValueError("registry transport directory mode changed")
        script_fd = open_fixed_file(registry_fd, QUERY_SCRIPT, os.O_WRONLY)
        script_info = write_exact(script_fd, QUERY_SCRIPT_BYTES)
        os.close(script_fd)
        script_fd = -1
        output_fd = open_fixed_file(registry_fd, QUERY_OUTPUT, os.O_RDWR)
        output_info = os.fstat(output_fd)
        if not stat.S_ISREG(output_info.st_mode) or stat.S_IMODE(output_info.st_mode) != 0o600:
            raise ValueError("registry output seed identity changed")
        require_directory_identity(drive_fd, drive_info, "prefix drive directory")
        require_directory_identity(
            registry_fd, registry_info, "registry transport directory"
        )
        require_path_unchanged(args.proton, proton_info, "Proton executable")
        result, child_status = run_producer(
            args.proton,
            timeout_seconds,
            profile_digest,
        )
        load_verified_source(args.proton, profile_digest, "profile attestor")
        # Re-attest the fixed script through the held directory before
        # accepting any producer result.  This proves descriptor-created
        # bytes and pre/post namespace identity, but a same-UID writer can
        # still mutate the pathname between this check and Wine's pathname
        # lookup.  The residual is deliberately not described as proof of
        # the exact bytes executed.
        script_check_fd = os.open(
            QUERY_SCRIPT,
            os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=registry_fd,
        )
        try:
            check_same_file(script_check_fd, script_info, expected_size=len(QUERY_SCRIPT_BYTES))
            if read_exact(script_check_fd, len(QUERY_SCRIPT_BYTES)) != QUERY_SCRIPT_BYTES:
                raise ValueError("fixed registry script changed")
        finally:
            os.close(script_check_fd)
        require_directory_identity(drive_fd, drive_info, "prefix drive directory")
        require_directory_identity(
            registry_fd, registry_info, "registry transport directory"
        )
        # The producer wrote the output file.  Re-open it through the same
        # descriptor-relative namespace and bind it to the seed inode.
        os.fsync(output_fd)
        check_same_file(output_fd, output_info)
        output_size = os.fstat(output_fd).st_size
        producer_result = result
        producer_child_status = child_status
        if output_size > MAX_TRANSPORT_BYTES:
            output_oversize = True
            # Preserve the validator's established over-bound status without
            # reading or retaining bytes beyond the transport cap.
            if producer_result == "success":
                result = "validator"
                child_status = 0
                validator_status = STATUS_OVERSIZE
            elif producer_result == "child-nonzero" and producer_child_status == 141:
                result = "validator"
                child_status = 141
                validator_status = STATUS_OVERSIZE
            else:
                result = producer_result
                child_status = producer_child_status
                validator_status = None
            output_data = b""
        else:
            # A registry result is private query data.  Do not consume it
            # unless the profile wrapper proved itself with the exact
            # executable-mode marker and returned an outcome eligible for
            # validation.  Failure, malformed, empty, or mismatched
            # diagnostic protocols remain status-only.
            if producer_result == "success" or (
                producer_result == "child-nonzero" and producer_child_status == 141
            ):
                output_data = read_exact(output_fd, output_size)
                check_same_file(output_fd, output_info, expected_size=output_size)
            else:
                output_data = b""
        entry = os.stat(QUERY_OUTPUT, dir_fd=registry_fd, follow_symlinks=False)
        if entry.st_dev != output_info.st_dev or entry.st_ino != output_info.st_ino:
            raise ValueError("registry output directory entry changed")
        check_same_file(output_fd, output_info, expected_size=output_size)
        output_cleanup_info = os.fstat(output_fd)
        require_directory_identity(drive_fd, drive_info, "prefix drive directory")
        require_directory_identity(
            registry_fd, registry_info, "registry transport directory"
        )
        producer_result = result
        producer_child_status = child_status
        if not output_oversize and (producer_result == "success" or (
            producer_result == "child-nonzero" and producer_child_status == 141
        )):
            validator_result, validator_status = run_validator_source(
                args.validator_path,
                validator_digest,
                args.expected_path,
                output_data,
            )
            if producer_result == "child-nonzero":
                # Status 141 is an ambiguous producer boundary.  Only the
                # established empty/oversize precedence may override it;
                # every other validator outcome keeps the producer refusal.
                if validator_result == "validator" and validator_status in {
                    3, STATUS_OVERSIZE
                }:
                    result = "validator"
                    child_status = producer_child_status
                elif validator_result in {"validator", "success"}:
                    result = "child-nonzero"
                    child_status = producer_child_status
                elif validator_result == "child-status-unavailable":
                    result = "child-status-unavailable"
                    child_status = None
                    validator_status = None
                elif validator_result == "child-timeout":
                    result = "child-status-unavailable"
                    child_status = None
                    validator_status = None
                else:
                    result = "transport"
                    child_status = None
                    validator_status = None
            else:
                result = validator_result
                child_status = producer_child_status
    except Exception:
        result = "transport"
        child_status = None
        validator_status = None
    finally:
        # Keep the held transport-directory descriptor through cleanup.  This
        # prevents a namespace replacement from redirecting cleanup and lets
        # us remove transient query bytes even when the pathname has changed.
        for fd in (script_fd, output_fd):
            if fd >= 0:
                try:
                    os.close(fd)
                except OSError:
                    result = "transport"
        if drive_fd >= 0 and registry_fd >= 0:
            try:
                require_directory_identity(drive_fd, drive_info, "prefix drive directory")
                require_directory_identity(
                    registry_fd,
                    registry_info,
                    "registry transport directory",
                )
                owned_output_info = output_cleanup_info
                if script_info is None or owned_output_info is None:
                    raise ValueError("transport cleanup identities are incomplete")
                cleanup_ok = cleanup_transport_directory(
                    drive_fd,
                    registry_fd,
                    drive_info,
                    registry_info,
                    script_info,
                    owned_output_info,
                )
            except Exception:
                cleanup_ok = False
            try:
                require_directory(prefix_fd, prefix_device, prefix_inode)
            except Exception:
                cleanup_ok = False
        if registry_fd >= 0:
            try:
                os.close(registry_fd)
            except OSError:
                cleanup_ok = False
        if drive_fd >= 0:
            try:
                os.close(drive_fd)
            except OSError:
                cleanup_ok = False
    if not cleanup_ok:
        protocol("cleanup-failed", None, None)
        return 0
    protocol(result, child_status, validator_status)
    return 0


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser()
    result.add_argument("prefix_fd")
    result.add_argument("prefix_device")
    result.add_argument("prefix_inode")
    result.add_argument("proton")
    result.add_argument("validator_path")
    result.add_argument("expected_path")
    result.add_argument("--validator-sha256")
    result.add_argument("--profile-attestor-sha256")
    result.add_argument("--timeout-seconds", type=float, default=MAX_TIMEOUT_SECONDS)
    return result


if __name__ == "__main__":
    try:
        raise SystemExit(run(parser().parse_args()))
    except (OSError, ValueError, ImportError):
        raise SystemExit(2)
