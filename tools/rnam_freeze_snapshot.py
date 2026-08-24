#!/usr/bin/env python3
"""Fixture-only cgroup-v2 freezer/process_vm_readv transport.

The target is a project-owned Python sentinel. The reader is a sibling
transient user-systemd service. After systemd is consulted for identity, all
cgroup state changes are descriptor-relative writes to the authenticated
cgroup directory; this module never asks systemd to freeze or thaw a unit.
"""

from __future__ import annotations

import argparse
import ctypes
import hashlib
import json
import os
import pathlib
import re
import secrets
import signal
import stat
import subprocess
import sys
import time
from typing import Any

SCRIPT = pathlib.Path(__file__).resolve()
ROOT = SCRIPT.parents[1]
RECOVERY = ROOT / "scripts" / "rnam-freeze-thaw-recovery.py"
MAX_JSON = 16 * 1024
MAX_READ = 64 * 1024
MAX_UNIT = 160
TARGET_RE = re.compile(r"^ogc-rnam-freeze-target-[0-9]{8}T[0-9]{6}Z-[0-9]{6}\.service$")
READER_RE = re.compile(r"^ogc-rnam-freeze-reader-[0-9]{8}T[0-9]{6}Z-[0-9]{6}\.service$")
SENTINEL = b"OGC-RNAM-FREEZE-SENTINEL-v1::immutable::20260824\x00"
SENTINEL_SHA256 = hashlib.sha256(SENTINEL).hexdigest()
UINT64_MAX = (1 << 64) - 1
LEASE_NAME = "freeze.lease"
RESULT_NAME = "result.json"
RECOVERY_NAME = "recovery.json"
SNAPSHOT_NAME = "snapshot.bin"
HARNESS_NAME = "harness.json"
CONTROL_NAMES = frozenset({"fixture.json", LEASE_NAME, RESULT_NAME, RECOVERY_NAME, SNAPSHOT_NAME, HARNESS_NAME, "heartbeat", "resume", "resumed"})


class TransportError(RuntimeError):
    def __init__(self, code: str, detail: str):
        super().__init__(detail)
        self.code = code
        self.detail = detail


def fail(code: str, detail: str) -> TransportError:
    return TransportError(code, detail)


def bounded_decimal(value: Any, *, minimum: int = 0, maximum: int = UINT64_MAX) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < minimum or value > maximum:
        raise fail("invalid-number", "numeric field is outside its bound")
    return value


def unit_ok(unit: str, pattern: re.Pattern[str]) -> bool:
    return isinstance(unit, str) and len(unit) <= MAX_UNIT and pattern.fullmatch(unit) is not None


def user_service_prefix(uid: int | None = None) -> str:
    value = os.getuid() if uid is None else uid
    if value < 0 or value > 2**31 - 1:
        raise fail("invalid-uid", "uid is outside its bound")
    return f"/user.slice/user-{value}.slice/user@{value}.service/app.slice/"


def expected_cgroup_path(unit: str, *, uid: int | None = None) -> str:
    if not (unit_ok(unit, TARGET_RE) or unit_ok(unit, READER_RE)):
        raise fail("invalid-unit", "unit is not an allowlisted RNAM fixture unit")
    return user_service_prefix(uid) + unit


def _absolute_components(path: pathlib.Path) -> list[str]:
    if not path.is_absolute() or "\x00" in str(path):
        raise fail("path", "path must be absolute and NUL-free")
    parts = list(path.parts)
    if not parts or parts[0] != "/" or any(part in {"", ".", ".."} for part in parts[1:]):
        raise fail("path", "path contains an unsafe component")
    return parts[1:]


def validate_work_root(path: pathlib.Path) -> None:
    """Allow only strict descendants of the project private capture root or /tmp."""
    components = tuple(_absolute_components(path))
    project = tuple(ROOT.joinpath("captures", "private").parts[1:])
    temporary = ("tmp",)
    if (len(components) <= len(project) or components[:len(project)] != project) and (len(components) <= len(temporary) or components[:len(temporary)] != temporary):
        raise fail("work-policy", "work directory is outside the private capture/test roots")


def open_absolute_dir(path: pathlib.Path) -> int:
    """Open the original absolute path component-by-component, no symlinks."""
    validate_work_root(path)
    components = _absolute_components(path)
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0)
    root = os.open("/", flags)
    current = root
    try:
        for component in components:
            try:
                child = os.open(component, flags, dir_fd=current)
            except OSError as error:
                raise fail("directory-identity", "work path component is missing, foreign, or symlinked") from error
            if current != root:
                os.close(current)
            current = child
        info = os.fstat(current)
        if current == root or not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o077:
            raise fail("directory-identity", "work directory is not private and current-user-owned")
        os.close(root)
        return current
    except Exception:
        try:
            os.close(current)
        except OSError:
            pass
        if current != root:
            try:
                os.close(root)
            except OSError:
                pass
        raise


def open_attested_dir(path: pathlib.Path, device: int, inode: int) -> int:
    fd = open_absolute_dir(path)
    try:
        info = os.fstat(fd)
        if (info.st_dev, info.st_ino) != (device, inode):
            raise fail("directory-identity", "directory device/inode mismatch")
        return fd
    except Exception:
        os.close(fd)
        raise


def read_fd_bounded(fd: int, maximum: int) -> bytes:
    chunks: list[bytes] = []
    total = 0
    while True:
        chunk = os.read(fd, min(8192, maximum - total + 1))
        if not chunk:
            break
        total += len(chunk)
        if total > maximum:
            raise fail("protocol-bound", "record exceeds bounded size")
        chunks.append(chunk)
    return b"".join(chunks)


def _name(name: str) -> str:
    if not re.fullmatch(r"[A-Za-z0-9_.-]{1,96}", name):
        raise fail("protocol-path", "file name is not a bounded simple name")
    return name


def entry_exists(directory_fd: int, name: str) -> bool:
    try:
        os.stat(_name(name), dir_fd=directory_fd, follow_symlinks=False)
        return True
    except FileNotFoundError:
        return False
    except OSError as error:
        raise fail("entry-query", f"cannot query entry {name!r}") from error


def entry_stat(directory_fd: int, name: str) -> os.stat_result:
    try:
        return os.stat(_name(name), dir_fd=directory_fd, follow_symlinks=False)
    except OSError as error:
        raise fail("entry-missing", f"entry {name!r} is unavailable") from error


def read_private_bytes(directory_fd: int, name: str, maximum: int = MAX_JSON) -> tuple[bytes, os.stat_result]:
    name = _name(name)
    try:
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0), dir_fd=directory_fd)
    except OSError as error:
        raise fail("protocol-open", f"cannot open {name!r} without following links") from error
    try:
        before = os.fstat(fd)
        if not stat.S_ISREG(before.st_mode) or before.st_uid != os.getuid() or stat.S_IMODE(before.st_mode) & 0o077 or before.st_size > maximum:
            raise fail("protocol-identity", "record is not a bounded private regular file")
        payload = read_fd_bounded(fd, maximum)
        after = os.fstat(fd)
        current = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
        if stat.S_IMODE(after.st_mode) & 0o077 or stat.S_IMODE(current.st_mode) & 0o077 or not stat.S_ISREG(current.st_mode) or current.st_uid != os.getuid() or (after.st_dev, after.st_ino, after.st_size) != (before.st_dev, before.st_ino, len(payload)) or (current.st_dev, current.st_ino, current.st_size) != (before.st_dev, before.st_ino, len(payload)):
            raise fail("protocol-identity", "record changed during read")
        return payload, before
    finally:
        os.close(fd)


def parse_private_json(payload: bytes) -> dict[str, Any]:
    if not payload.endswith(b"\n") or b"\n" in payload[:-1]:
        raise fail("protocol-framing", "record is not exactly one newline-terminated frame")
    try:
        def no_duplicates(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
            record: dict[str, Any] = {}
            for key, value in pairs:
                if key in record:
                    raise fail("protocol-duplicate", "record contains a duplicate key")
                record[key] = value
            return record
        value = json.loads(payload[:-1].decode("ascii"), object_pairs_hook=no_duplicates)
    except TransportError:
        raise
    except (UnicodeError, json.JSONDecodeError) as error:
        raise fail("protocol-json", "record is not ASCII JSON") from error
    if not isinstance(value, dict):
        raise fail("protocol-json", "record is not an object")
    return value


def read_private_json_attested(directory_fd: int, name: str, maximum: int = MAX_JSON) -> tuple[dict[str, Any], os.stat_result, bytes]:
    payload, info = read_private_bytes(directory_fd, name, maximum)
    return parse_private_json(payload), info, payload


def read_private_json(directory_fd: int, name: str, maximum: int = MAX_JSON) -> dict[str, Any]:
    value, _, _ = read_private_json_attested(directory_fd, name, maximum)
    return value


def write_exclusive(directory_fd: int, name: str, payload: bytes, maximum: int | None = None) -> tuple[int, int, int]:
    name = _name(name)
    byte_cap = MAX_READ + MAX_JSON if maximum is None else maximum
    if isinstance(byte_cap, bool) or not isinstance(byte_cap, int) or byte_cap < 0 or len(payload) > byte_cap:
        raise fail("output-bound", "output exceeds its byte cap")
    try:
        fd = os.open(name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0), 0o600, dir_fd=directory_fd)
    except OSError as error:
        raise fail("output-create", f"exclusive output creation failed: {error.strerror}") from error
    owned: os.stat_result | None = None
    try:
        written = 0
        while written < len(payload):
            count = os.write(fd, payload[written:])
            if count <= 0:
                raise fail("output-write", "output write made no progress")
            written += count
        os.fsync(fd)
        owned = os.fstat(fd)
        if not stat.S_ISREG(owned.st_mode) or stat.S_IMODE(owned.st_mode) & 0o077 or owned.st_size != len(payload) or owned.st_uid != os.getuid():
            raise fail("output-identity", "output identity is not regular/private")
        current = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
        if stat.S_IMODE(current.st_mode) & 0o077 or (current.st_dev, current.st_ino, current.st_size) != (owned.st_dev, owned.st_ino, len(payload)):
            raise fail("output-identity", "output was replaced after write")
        os.fsync(directory_fd)
        return owned.st_dev, owned.st_ino, owned.st_size
    except Exception:
        # Never unlink after a failed attestation: preserve immutable partial
        # evidence and any foreign replacement for the parent to inspect.
        raise
    finally:
        os.close(fd)


def read_marker(directory_fd: int, name: str, expected: bytes) -> bool:
    if not entry_exists(directory_fd, name):
        return False
    payload, info = read_private_bytes(directory_fd, name, max(len(expected) + 1, 64))
    if payload != expected:
        raise fail("marker-content", f"marker {name!r} has unexpected content")
    return True


def systemctl(*args: str, timeout: float = 5.0, check: bool = True) -> subprocess.CompletedProcess[str]:
    try:
        result = subprocess.run(["systemctl", "--user", *args], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout, check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise fail("systemd", f"systemctl operation failed: {error}") from error
    if check and result.returncode != 0:
        raise fail("systemd", result.stderr.strip() or "systemctl operation failed")
    return result


def show(unit: str, prop: str) -> str:
    result = systemctl("show", unit, "--property=" + prop, "--value")
    value = result.stdout.strip()
    if not value:
        raise fail("systemd-property", f"unit lacks {prop}")
    return value


def cgroup_open(path: str) -> int:
    if not path.startswith("/") or "\x00" in path or ".." in pathlib.PurePosixPath(path).parts:
        raise fail("cgroup-path", "cgroup path is malformed")
    root = os.open("/sys/fs/cgroup", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0))
    current = root
    try:
        for component in path.strip("/").split("/"):
            if not component or component in {".", ".."}:
                raise fail("cgroup-path", "cgroup component is unsafe")
            child = os.open(component, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0), dir_fd=current)
            if current != root:
                os.close(current)
            current = child
        info = os.fstat(current)
        if not stat.S_ISDIR(info.st_mode):
            raise fail("cgroup-path", "cgroup is not a directory")
        os.close(root)
        return current
    except Exception:
        try:
            os.close(current)
        except OSError:
            pass
        if current != root:
            try:
                os.close(root)
            except OSError:
                pass
        raise


def cgroup_identity(fd: int) -> tuple[int, int]:
    info = os.fstat(fd)
    if not stat.S_ISDIR(info.st_mode):
        raise fail("cgroup-identity", "held cgroup object is not a directory")
    return info.st_dev, info.st_ino


def cgroup_read(fd: int, name: str) -> str:
    try:
        control = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0), dir_fd=fd)
        try:
            return read_fd_bounded(control, 64 * 1024).decode("ascii")
        finally:
            os.close(control)
    except (OSError, UnicodeError) as error:
        raise fail("cgroup-control", f"cannot read {name}") from error


def cgroup_write(fd: int, name: str, payload: bytes) -> None:
    try:
        control = os.open(name, os.O_WRONLY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0), dir_fd=fd)
        try:
            if os.write(control, payload) != len(payload):
                raise fail("cgroup-write", f"short write to {name}")
        finally:
            os.close(control)
    except OSError as error:
        raise fail("cgroup-write", f"cannot write {name}: {error}") from error


def cgroup_members(fd: int) -> list[int]:
    values = []
    for line in cgroup_read(fd, "cgroup.procs").splitlines():
        if not re.fullmatch(r"[1-9][0-9]*", line):
            raise fail("cgroup-members", "cgroup.procs contains malformed PID")
        values.append(int(line, 10))
    if len(values) > 4096 or len(set(values)) != len(values):
        raise fail("cgroup-members", "cgroup.procs is duplicated or oversized")
    return values


def cgroup_state(fd: int) -> dict[str, int]:
    values: dict[str, int] = {}
    for line in cgroup_read(fd, "cgroup.events").splitlines():
        fields = line.split()
        if len(fields) == 2 and fields[0] in {"populated", "frozen"} and fields[1] in {"0", "1"}:
            values[fields[0]] = int(fields[1])
    freeze = cgroup_read(fd, "cgroup.freeze").strip()
    if freeze not in {"0", "1"} or "frozen" not in values or "populated" not in values:
        raise fail("freeze-state", "freezer evidence is incomplete")
    values["freeze"] = int(freeze)
    return values


def validate_unit_cgroup(unit: str, expected_path: str, expected_device: int, expected_inode: int) -> tuple[int, int, int]:
    if not unit_ok(unit, TARGET_RE) and not unit_ok(unit, READER_RE):
        raise fail("invalid-unit", "unit name is not allowlisted")
    path = show(unit, "ControlGroup")
    if path != expected_path or path != expected_cgroup_path(unit):
        raise fail("cgroup-substitution", "unit cgroup path is not exact")
    fd = cgroup_open(path)
    device, inode = cgroup_identity(fd)
    if (device, inode) != (expected_device, expected_inode):
        os.close(fd)
        raise fail("cgroup-substitution", "unit cgroup device/inode changed")
    return fd, device, inode


def proc_starttime(pid: int) -> int:
    try:
        text = pathlib.Path(f"/proc/{pid}/stat").read_text(encoding="ascii")
        close = text.rfind(")")
        return int(text[close + 2 :].split()[19], 10)
    except (OSError, UnicodeError, ValueError, IndexError) as error:
        raise fail("pid-missing", "cannot read process starttime") from error


def proc_uid(pid: int) -> int:
    try:
        for line in pathlib.Path(f"/proc/{pid}/status").read_text(encoding="ascii").splitlines():
            if line.startswith("Uid:"):
                return int(line.split()[1], 10)
    except (OSError, UnicodeError, ValueError, IndexError) as error:
        raise fail("pid-uid", "cannot read process UID") from error
    raise fail("pid-uid", "process status has no Uid")


def proc_exe(pid: int) -> pathlib.Path:
    try:
        return pathlib.Path(os.path.realpath(f"/proc/{pid}/exe"))
    except OSError as error:
        raise fail("pid-exe", "cannot resolve process executable") from error


def sha256_file(path: pathlib.Path, maximum: int = 128 * 1024 * 1024) -> str:
    before = os.lstat(path)
    if not stat.S_ISREG(before.st_mode) or stat.S_ISLNK(before.st_mode):
        raise fail("file-identity", "file is not a regular non-symlink")
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0))
    try:
        held = os.fstat(fd)
        if (held.st_dev, held.st_ino) != (before.st_dev, before.st_ino) or held.st_size > maximum:
            raise fail("file-identity", "file changed or exceeds bound")
        digest = hashlib.sha256()
        total = 0
        while True:
            chunk = os.read(fd, min(1024 * 1024, maximum - total + 1))
            if not chunk:
                break
            total += len(chunk)
            if total > maximum:
                raise fail("file-size", "file exceeds bound")
            digest.update(chunk)
        after = os.fstat(fd)
        current = os.lstat(path)
        if (after.st_dev, after.st_ino, after.st_size) != (held.st_dev, held.st_ino, total) or (current.st_dev, current.st_ino) != (held.st_dev, held.st_ino):
            raise fail("file-identity", "file changed after hash")
        return digest.hexdigest()
    finally:
        os.close(fd)


class IOVec(ctypes.Structure):
    _fields_ = [("iov_base", ctypes.c_void_p), ("iov_len", ctypes.c_size_t)]


def process_vm_read(pid: int, address: int, length: int) -> bytes:
    bounded_decimal(pid, minimum=1, maximum=2**31 - 1)
    bounded_decimal(address, minimum=1, maximum=UINT64_MAX)
    bounded_decimal(length, minimum=1, maximum=MAX_READ)
    if address + length > UINT64_MAX + 1:
        raise fail("address-overflow", "remote address range overflows uint64")
    try:
        function = ctypes.CDLL(None, use_errno=True).process_vm_readv
    except AttributeError as error:
        raise fail("read-primitive", "process_vm_readv is unavailable") from error
    function.argtypes = [ctypes.c_int, ctypes.POINTER(IOVec), ctypes.c_ulong, ctypes.POINTER(IOVec), ctypes.c_ulong, ctypes.c_ulong]
    function.restype = ctypes.c_ssize_t
    local = ctypes.create_string_buffer(length)
    local_iov = IOVec(ctypes.cast(local, ctypes.c_void_p), length)
    remote_iov = IOVec(ctypes.c_void_p(address), length)
    result = function(pid, ctypes.byref(local_iov), 1, ctypes.byref(remote_iov), 1, 0)
    if result < 0:
        raise fail("read-failed", os.strerror(ctypes.get_errno()))
    if result != length:
        raise fail("read-partial", "process_vm_readv returned a partial record")
    return bytes(local.raw)


def read_proc_cgroup() -> str:
    try:
        rows = [line[3:] for line in pathlib.Path("/proc/self/cgroup").read_text(encoding="ascii").splitlines() if line.startswith("0::")]
    except (OSError, UnicodeError) as error:
        raise fail("reader-cgroup", "cannot read reader cgroup") from error
    if len(rows) != 1:
        raise fail("reader-cgroup", "reader is not in one unified cgroup")
    return rows[0]


def strict_fixture(metadata: dict[str, Any], *, nonce: str, expected_executable: str, expected_script: str, expected_executable_sha256: str, expected_script_sha256: str, pid: int, starttime: int) -> tuple[int, int]:
    required = {"schema", "kind", "nonce", "pid", "starttime", "uid", "executable", "executable_sha256", "fixture", "fixture_sha256", "address", "length", "sentinel_sha256"}
    if set(metadata) != required or metadata.get("schema") != 1 or metadata.get("kind") != "ogc-rnam-freeze-fixture":
        raise fail("fixture-protocol", "fixture metadata schema or keys changed")
    if metadata["nonce"] != nonce or metadata["pid"] != pid or metadata["starttime"] != starttime:
        raise fail("fixture-identity", "fixture PID/starttime/nonce mismatch")
    if bounded_decimal(metadata["uid"], minimum=0, maximum=2**31 - 1) != os.getuid() or proc_uid(pid) != os.getuid():
        raise fail("fixture-uid", "fixture UID mismatch")
    executable = pathlib.Path(metadata["executable"])
    if executable != pathlib.Path(expected_executable) or proc_exe(pid) != executable:
        raise fail("fixture-executable", "fixture executable path mismatch")
    if metadata["executable_sha256"] != expected_executable_sha256 or sha256_file(executable) != expected_executable_sha256:
        raise fail("fixture-executable", "fixture executable hash mismatch")
    fixture = pathlib.Path(metadata["fixture"])
    if fixture != pathlib.Path(expected_script) or metadata["fixture_sha256"] != expected_script_sha256 or sha256_file(fixture) != expected_script_sha256:
        raise fail("fixture-script", "fixture script identity mismatch")
    address = bounded_decimal(metadata["address"], minimum=1, maximum=UINT64_MAX)
    length = bounded_decimal(metadata["length"], minimum=1, maximum=MAX_READ)
    if length != len(SENTINEL) or metadata["sentinel_sha256"] != SENTINEL_SHA256:
        raise fail("fixture-sentinel", "sentinel identity or length mismatch")
    if address + length > UINT64_MAX + 1:
        raise fail("address-overflow", "fixture address range overflows uint64")
    return address, length


def lease_keys() -> set[str]:
    return {"schema", "kind", "nonce", "target_unit", "reader_unit", "target_cgroup", "target_device", "target_inode", "target_pid", "target_starttime", "target_uid", "target_executable", "target_executable_sha256", "fixture_script", "fixture_sha256", "reader_cgroup", "reader_device", "reader_inode", "work_device", "work_inode", "address", "length", "sentinel_sha256", "output_name", "result_name", "recovery_name", "baseline_freeze"}


def validate_lease(lease: dict[str, Any], expected: dict[str, Any]) -> None:
    if set(lease) != lease_keys() or lease.get("schema") != 1 or lease.get("kind") != "ogc-rnam-freeze-lease" or lease.get("baseline_freeze") != 0:
        raise fail("lease-protocol", "lease schema/keys/baseline changed")
    for key, value in expected.items():
        if lease.get(key) != value:
            raise fail("lease-identity", f"lease field {key} does not match operation")
    for key in ("target_device", "target_inode", "target_pid", "target_starttime", "target_uid", "reader_device", "reader_inode", "work_device", "work_inode", "address", "length"):
        bounded_decimal(lease[key], minimum=0, maximum=UINT64_MAX)
    if lease["length"] < 1 or lease["length"] > MAX_READ or lease["sentinel_sha256"] != SENTINEL_SHA256:
        raise fail("lease-protocol", "lease range/sentinel is outside the operation cap")
    if lease["address"] + lease["length"] > UINT64_MAX + 1:
        raise fail("address-overflow", "lease address range overflows uint64")


def target_revalidate(fd: int, lease: dict[str, Any], frozen: bool) -> dict[str, int]:
    if cgroup_identity(fd) != (lease["target_device"], lease["target_inode"]):
        raise fail("cgroup-substitution", "held target cgroup identity changed")
    pid = lease["target_pid"]
    if proc_starttime(pid) != lease["target_starttime"] or proc_uid(pid) != lease["target_uid"]:
        raise fail("target-identity", "target PID/starttime/UID changed")
    executable = proc_exe(pid)
    if executable != pathlib.Path(lease["target_executable"]) or sha256_file(executable) != lease["target_executable_sha256"]:
        raise fail("target-executable", "target executable changed")
    if sha256_file(pathlib.Path(lease["fixture_script"])) != lease["fixture_sha256"]:
        raise fail("target-fixture", "fixture script changed")
    state = cgroup_state(fd)
    wanted = 1 if frozen else 0
    if cgroup_members(fd) != [pid] or state["freeze"] != wanted or state["frozen"] != wanted or state["populated"] != 1:
        raise fail("target-state", "target cgroup state or membership changed")
    return state


def lease_payload(values: dict[str, Any]) -> bytes:
    return (json.dumps(values, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")


def write_result(fd: int, result: dict[str, Any]) -> None:
    write_exclusive(fd, RESULT_NAME, (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii"))


def helper_failure(args: argparse.Namespace, base: dict[str, Any], code: str, detail: str) -> int:
    result = dict(base)
    result.update({"error": code, "detail": detail})
    try:
        fd = open_attested_dir(pathlib.Path(args.work_dir), args.work_device, args.work_inode)
        try:
            write_result(fd, result)
        finally:
            os.close(fd)
    except Exception:
        pass
    return 1


def helper_main(args: argparse.Namespace) -> int:
    target, reader = args.target_unit, args.reader_unit
    base = {"schema": 1, "event": "ogc-rnam-freeze-snapshot", "scenario": args.scenario, "status": 1}
    if not unit_ok(target, TARGET_RE) or not unit_ok(reader, READER_RE) or target == reader:
        return helper_failure(args, base, "invalid-unit", "target/reader unit is not allowlisted")
    work_fd = target_fd = -1
    armed = False
    def interrupt(signum: int, _frame: Any) -> None:
        raise fail("helper-interrupted", f"helper received signal {signum}")
    signal.signal(signal.SIGTERM, interrupt)
    signal.signal(signal.SIGINT, interrupt)
    try:
        work_fd = open_attested_dir(pathlib.Path(args.work_dir), args.work_device, args.work_inode)
        expected_target = expected_cgroup_path(target)
        if args.target_cgroup != expected_target:
            raise fail("cgroup-substitution", "supplied target cgroup path is not exact")
        target_fd, target_device, target_inode = validate_unit_cgroup(target, args.target_cgroup, args.target_device, args.target_inode)
        reader_path = read_proc_cgroup()
        if reader_path != expected_cgroup_path(reader) or reader_path == expected_target:
            raise fail("reader-membership", "reader is not the exact sibling transient unit")
        reader_fd = cgroup_open(reader_path)
        try:
            reader_device, reader_inode = cgroup_identity(reader_fd)
        finally:
            os.close(reader_fd)
        metadata = read_private_json(work_fd, args.rendezvous_name)
        pid = bounded_decimal(metadata.get("pid"), minimum=1, maximum=2**31 - 1)
        starttime = bounded_decimal(metadata.get("starttime"), minimum=0, maximum=UINT64_MAX)
        if proc_starttime(pid) != starttime:
            raise fail("pid-reuse", "fixture PID/starttime changed before lease")
        base.update({"target_unit": target, "reader_unit": reader, "target_pid": pid, "target_starttime": starttime, "target_cgroup": {"path": expected_target, "device": target_device, "inode": target_inode, "members": [pid]}})
        address, length = strict_fixture(metadata, nonce=args.nonce, expected_executable=args.executable, expected_script=args.fixture_script, expected_executable_sha256=args.executable_sha256, expected_script_sha256=args.fixture_sha256, pid=pid, starttime=starttime)
        if int(show(target, "MainPID"), 10) != pid:
            raise fail("target-pid", "systemd MainPID is not authenticated fixture PID")
        baseline = cgroup_state(target_fd)
        if cgroup_members(target_fd) != [pid] or baseline["freeze"] != 0 or baseline["frozen"] != 0 or baseline["populated"] != 1:
            raise fail("pre-frozen", "target baseline is not exactly thawed and singly populated")
        lease = {"schema": 1, "kind": "ogc-rnam-freeze-lease", "nonce": args.nonce, "target_unit": target, "reader_unit": reader, "target_cgroup": expected_target, "target_device": target_device, "target_inode": target_inode, "target_pid": pid, "target_starttime": starttime, "target_uid": os.getuid(), "target_executable": args.executable, "target_executable_sha256": args.executable_sha256, "fixture_script": args.fixture_script, "fixture_sha256": args.fixture_sha256, "reader_cgroup": reader_path, "reader_device": reader_device, "reader_inode": reader_inode, "work_device": args.work_device, "work_inode": args.work_inode, "address": address, "length": length, "sentinel_sha256": SENTINEL_SHA256, "output_name": args.output_name, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME, "baseline_freeze": 0}
        validate_lease(lease, {"nonce": args.nonce, "target_unit": target, "reader_unit": reader, "target_cgroup": expected_target, "target_device": target_device, "target_inode": target_inode, "target_pid": pid, "target_starttime": starttime, "target_uid": os.getuid(), "target_executable": args.executable, "target_executable_sha256": args.executable_sha256, "fixture_script": args.fixture_script, "fixture_sha256": args.fixture_sha256, "reader_cgroup": reader_path, "reader_device": reader_device, "reader_inode": reader_inode, "work_device": args.work_device, "work_inode": args.work_inode, "output_name": args.output_name, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME})
        write_exclusive(work_fd, LEASE_NAME, lease_payload(lease))
        # Re-read and validate the durable lease before the first freezer write.
        persisted = read_private_json(work_fd, LEASE_NAME)
        validate_lease(persisted, {"nonce": args.nonce, "target_unit": target, "reader_unit": reader, "target_cgroup": expected_target, "target_device": target_device, "target_inode": target_inode, "target_pid": pid, "target_starttime": starttime, "target_uid": os.getuid(), "target_executable": args.executable, "target_executable_sha256": args.executable_sha256, "fixture_script": args.fixture_script, "fixture_sha256": args.fixture_sha256, "reader_cgroup": reader_path, "reader_device": reader_device, "reader_inode": reader_inode, "work_device": args.work_device, "work_inode": args.work_inode, "output_name": args.output_name, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME})
        cgroup_write(target_fd, "cgroup.freeze", b"1")
        armed = True
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            state = cgroup_state(target_fd)
            if state["freeze"] == 1 and state["frozen"] == 1 and state["populated"] == 1 and cgroup_members(target_fd) == [pid]:
                break
            time.sleep(0.01)
        else:
            raise fail("freeze-unproven", "kernel freezer did not report exact frozen state")
        time.sleep(0.01)
        target_revalidate(target_fd, lease, True)
        if args.scenario == "forced-termination":
            while True:
                time.sleep(1)
        if args.scenario == "fail-after-freeze":
            raise fail("declared-failure", "forced helper failure after proven freeze")
        payload = process_vm_read(pid, address, length)
        digest = hashlib.sha256(payload).hexdigest()
        if digest != SENTINEL_SHA256:
            raise fail("sentinel-mismatch", "remote bytes do not match immutable sentinel")
        snapshot_device, snapshot_inode, snapshot_size = write_exclusive(work_fd, args.output_name, payload)
        result: dict[str, Any] = {"schema": 1, "event": "ogc-rnam-freeze-snapshot", "scenario": "success", "status": 0, "target_unit": target, "reader_unit": reader, "target_pid": pid, "target_starttime": starttime, "target_cgroup": {"path": expected_target, "device": target_device, "inode": target_inode, "members": [pid], "state_frozen": {"freeze": 1, "frozen": 1, "populated": 1}}, "read_length": length, "read_sha256": digest, "snapshot": {"name": args.output_name, "device": snapshot_device, "inode": snapshot_inode, "size": snapshot_size}}
    except (TransportError, OSError, ValueError, TypeError, KeyError, IndexError) as error:
        if not isinstance(error, TransportError):
            error = fail("identity-validation", str(error))
        result = dict(base)
        result.update({"error": error.code, "detail": error.detail})
    finally:
        if armed and target_fd >= 0:
            try:
                lease_now = read_private_json(work_fd, LEASE_NAME)
                if lease_now.get("nonce") != args.nonce:
                    raise fail("lease-identity", "lease nonce changed before thaw")
                cgroup_write(target_fd, "cgroup.freeze", b"0")
                after = cgroup_state(target_fd)
                if after["freeze"] != 0 or after["frozen"] != 0:
                    raise fail("thaw-failed", "target remains frozen after descriptor thaw")
                result["thaw"] = after
            except (TransportError, OSError) as error:
                result = dict(base)
                result.update({"error": error.code if isinstance(error, TransportError) else "thaw-failed", "detail": error.detail if isinstance(error, TransportError) else str(error)})
        if work_fd >= 0:
            try:
                write_result(work_fd, result)
            except Exception:
                pass
        if target_fd >= 0:
            os.close(target_fd)
        if work_fd >= 0:
            os.close(work_fd)
    return 0 if result.get("status") == 0 else 1


def validate_recovery_artifact(fd: int, expected_status: int, expected: dict[str, Any] | None = None) -> dict[str, Any]:
    record = read_private_json(fd, RECOVERY_NAME)
    base = {"schema", "event", "scenario", "status", "action", "nonce", "target_unit", "reader_unit", "target_pid", "target_starttime", "target_cgroup", "work_device", "work_inode", "lease_device", "lease_inode", "lease_size", "lease_sha256", "lease_retained", "after"}
    if not base.issubset(record) or record.get("schema") != 1 or record.get("event") != "ogc-rnam-freeze-recovery" or record.get("status") != expected_status:
        raise fail("recovery-protocol", "recovery artifact schema/status changed")
    expected_keys = base if expected_status == 0 else base | {"error", "detail"}
    if set(record) != expected_keys:
        raise fail("recovery-protocol", "recovery artifact has unexpected keys")
    if not isinstance(record["scenario"], str) or record["scenario"] not in {"success", "fail-after-freeze", "forced-termination", "pre-frozen"} or not unit_ok(record["target_unit"], TARGET_RE) or not unit_ok(record["reader_unit"], READER_RE):
        raise fail("recovery-protocol", "recovery artifact contains an invalid unit")
    target_cgroup = record["target_cgroup"]
    if not isinstance(target_cgroup, dict) or set(target_cgroup) != {"path", "device", "inode", "members"} or not isinstance(target_cgroup["path"], str) or not isinstance(target_cgroup["members"], list):
        raise fail("recovery-protocol", "recovery cgroup evidence is malformed")
    bounded_decimal(record["target_pid"], minimum=0, maximum=2**31 - 1)
    bounded_decimal(record["target_starttime"], minimum=0, maximum=UINT64_MAX)
    bounded_decimal(record["work_device"], minimum=0, maximum=UINT64_MAX)
    bounded_decimal(record["work_inode"], minimum=0, maximum=UINT64_MAX)
    bounded_decimal(record["lease_device"], minimum=0, maximum=UINT64_MAX)
    bounded_decimal(record["lease_inode"], minimum=0, maximum=UINT64_MAX)
    bounded_decimal(record["lease_size"], minimum=0, maximum=MAX_JSON)
    if not isinstance(record["nonce"], str) or len(record["nonce"]) > 96 or not isinstance(record["lease_sha256"], str) or (record["lease_sha256"] and not re.fullmatch(r"[0-9a-f]{64}", record["lease_sha256"])):
        raise fail("recovery-protocol", "recovery lease evidence is malformed")
    if not isinstance(record["after"], dict) or set(record["after"]) != {"freeze", "frozen", "populated"} or any(record["after"][field] not in {-1, 0, 1} for field in ("freeze", "frozen", "populated")):
        raise fail("recovery-protocol", "recovery freezer evidence is malformed")
    if expected_status == 0:
        if record["action"] not in {"thawed", "already-thawed"} or record["lease_retained"] is not True or record["lease_size"] < 1 or not record["lease_sha256"] or record["after"] != {"freeze": 0, "frozen": 0, "populated": 1}:
            raise fail("recovery-protocol", "successful recovery artifact lacks exact thaw evidence")
    elif record["action"] != "refused" or record["lease_retained"] is not False or not isinstance(record["error"], str) or not isinstance(record["detail"], str) or len(record["error"]) > 96 or len(record["detail"]) > MAX_JSON:
        raise fail("recovery-protocol", "recovery refusal is malformed")
    if expected:
        for key in ("scenario", "nonce", "target_unit", "reader_unit", "target_pid", "target_starttime", "work_device", "work_inode"):
            if record.get(key) != expected.get(key):
                raise fail("recovery-identity", f"recovery field {key} does not match operation")
        if record["target_cgroup"] != expected["target_cgroup"]:
            raise fail("recovery-identity", "recovery target cgroup does not match operation")
        if expected_status == 0 and (record["lease_device"], record["lease_inode"]) != (expected["lease_device"], expected["lease_inode"]):
            raise fail("recovery-identity", "recovery lease identity does not match operation")
        if expected_status != 0 and (record["lease_device"], record["lease_inode"], record["lease_size"], record["lease_sha256"]) != (0, 0, 0, ""):
            raise fail("recovery-identity", "refusal unexpectedly claims a lease")
    return record


def attest_retained_lease(fd: int, expected: dict[str, Any]) -> tuple[dict[str, Any], os.stat_result, bytes]:
    lease, info, payload = read_private_json_attested(fd, LEASE_NAME)
    validate_lease(lease, expected)
    if hashlib.sha256(payload).hexdigest() != expected.get("lease_sha256", hashlib.sha256(payload).hexdigest()):
        raise fail("lease-identity", "retained lease hash does not match operation")
    if expected.get("lease_device") is not None and (info.st_dev, info.st_ino) != (expected["lease_device"], expected["lease_inode"]):
        raise fail("lease-identity", "retained lease device/inode does not match operation")
    return lease, info, payload


def recovery_main_from_env() -> int:
    try:
        target, reader = os.environ["OGC_RNAM_TARGET_UNIT"], os.environ["OGC_RNAM_READER_UNIT"]
        scenario, nonce = os.environ.get("OGC_RNAM_SCENARIO", "pre-frozen"), os.environ.get("OGC_RNAM_NONCE", "")
        work_path = pathlib.Path(os.environ["OGC_RNAM_WORK_DIR"])
        work_device, work_inode = int(os.environ["OGC_RNAM_WORK_DEVICE"]), int(os.environ["OGC_RNAM_WORK_INODE"])
        target_path = os.environ["OGC_RNAM_TARGET_CGROUP"]
        target_device, target_inode = int(os.environ["OGC_RNAM_TARGET_DEVICE"]), int(os.environ["OGC_RNAM_TARGET_INODE"])
        operation_pid, operation_starttime = int(os.environ.get("OGC_RNAM_TARGET_PID", "0")), int(os.environ.get("OGC_RNAM_TARGET_STARTTIME", "0"))
    except (KeyError, ValueError):
        return 2
    work_fd = target_fd = -1
    try:
        if not unit_ok(target, TARGET_RE) or not unit_ok(reader, READER_RE):
            raise fail("invalid-unit", "recovery unit is not allowlisted")
        work_fd = open_attested_dir(work_path, work_device, work_inode)
        if entry_exists(work_fd, RECOVERY_NAME):
            raise fail("recovery-existing", "recovery artifact already exists")
        if not entry_exists(work_fd, LEASE_NAME):
            raise fail("lease-missing", "recovery has no exact freeze lease")
        lease, lease_info, lease_bytes = read_private_json_attested(work_fd, LEASE_NAME)
        if lease.get("target_unit") != target or lease.get("reader_unit") != reader or lease.get("target_cgroup") != target_path or lease.get("nonce") != nonce or lease.get("target_pid") != operation_pid or lease.get("target_starttime") != operation_starttime:
            raise fail("lease-identity", "lease does not bind exact recovery operation")
        if target_path != expected_cgroup_path(target) or lease.get("reader_cgroup") != expected_cgroup_path(reader):
            raise fail("cgroup-substitution", "recovery cgroup path is not the exact allowlisted unit path")
        if show(target, "ControlGroup") != target_path:
            raise fail("cgroup-substitution", "target unit ControlGroup changed before recovery")
        target_fd = cgroup_open(target_path)
        actual_device, actual_inode = cgroup_identity(target_fd)
        if (actual_device, actual_inode) != (target_device, target_inode) or (actual_device, actual_inode) != (lease.get("target_device"), lease.get("target_inode")):
            raise fail("cgroup-substitution", "recovery cgroup identity changed")
        validate_lease(lease, {"target_unit": target, "reader_unit": reader, "target_cgroup": target_path, "target_device": target_device, "target_inode": target_inode, "work_device": work_device, "work_inode": work_inode, "output_name": SNAPSHOT_NAME, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME})
        pid = lease["target_pid"]
        if proc_starttime(pid) != lease["target_starttime"] or proc_uid(pid) != lease["target_uid"] or cgroup_members(target_fd) != [pid]:
            raise fail("target-identity", "recovery target PID/starttime/UID/membership changed")
        executable = proc_exe(pid)
        if executable != pathlib.Path(lease["target_executable"]) or sha256_file(executable) != lease["target_executable_sha256"] or sha256_file(pathlib.Path(lease["fixture_script"])) != lease["fixture_sha256"]:
            raise fail("target-executable", "recovery executable/fixture identity changed")
        if show(reader, "ControlGroup") != lease["reader_cgroup"]:
            raise fail("reader-identity", "reader unit ControlGroup changed before recovery")
        reader_fd = cgroup_open(lease["reader_cgroup"])
        try:
            if cgroup_identity(reader_fd) != (lease["reader_device"], lease["reader_inode"]):
                raise fail("reader-identity", "reader cgroup identity changed before recovery")
        finally:
            os.close(reader_fd)
        before = cgroup_state(target_fd)
        if before["freeze"] == 1:
            cgroup_write(target_fd, "cgroup.freeze", b"0")
            action = "thawed"
        elif before["freeze"] == 0:
            action = "already-thawed"
        else:
            raise fail("freeze-state", "recovery freezer state malformed")
        after = cgroup_state(target_fd)
        if after["freeze"] != 0 or after["frozen"] != 0:
            raise fail("thaw-failed", "recovery target remains frozen")
        # Re-open and fully re-attest the retained lease after thaw, before
        # publishing the status-0 receipt.  This closes the in-place mutation
        # case that an inode/size-only check would miss.  All file descriptors
        # used by read_private_json_attested are closed before publication.
        current_lease, current_lease_info, current_lease_bytes = read_private_json_attested(work_fd, LEASE_NAME)
        validate_lease(current_lease, {"nonce": nonce, "target_unit": target, "reader_unit": reader, "target_cgroup": target_path, "target_device": target_device, "target_inode": target_inode, "target_pid": pid, "target_starttime": lease["target_starttime"], "target_uid": lease["target_uid"], "target_executable": lease["target_executable"], "target_executable_sha256": lease["target_executable_sha256"], "fixture_script": lease["fixture_script"], "fixture_sha256": lease["fixture_sha256"], "reader_cgroup": lease["reader_cgroup"], "reader_device": lease["reader_device"], "reader_inode": lease["reader_inode"], "work_device": work_device, "work_inode": work_inode, "output_name": SNAPSHOT_NAME, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME})
        if (current_lease_info.st_dev, current_lease_info.st_ino, current_lease_info.st_size) != (lease_info.st_dev, lease_info.st_ino, len(lease_bytes)) or current_lease_bytes != lease_bytes:
            raise fail("lease-replaced", "lease changed after authenticated thaw")
        result = {"schema": 1, "event": "ogc-rnam-freeze-recovery", "scenario": scenario, "status": 0, "action": action, "nonce": nonce, "target_unit": target, "reader_unit": reader, "target_pid": pid, "target_starttime": lease["target_starttime"], "target_cgroup": {"path": target_path, "device": actual_device, "inode": actual_inode, "members": [pid]}, "work_device": work_device, "work_inode": work_inode, "lease_device": current_lease_info.st_dev, "lease_inode": current_lease_info.st_ino, "lease_size": len(current_lease_bytes), "lease_sha256": hashlib.sha256(current_lease_bytes).hexdigest(), "lease_retained": True, "after": after}
        write_exclusive(work_fd, RECOVERY_NAME, (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii"))
        validate_recovery_artifact(work_fd, 0, {"scenario": scenario, "nonce": nonce, "target_unit": target, "reader_unit": reader, "target_pid": pid, "target_starttime": lease["target_starttime"], "target_cgroup": {"path": target_path, "device": actual_device, "inode": actual_inode, "members": [pid]}, "work_device": work_device, "work_inode": work_inode, "lease_device": current_lease_info.st_dev, "lease_inode": current_lease_info.st_ino})
        retained = read_private_json_attested(work_fd, LEASE_NAME)
        if (retained[1].st_dev, retained[1].st_ino, retained[1].st_size) != (current_lease_info.st_dev, current_lease_info.st_ino, len(current_lease_bytes)) or retained[2] != current_lease_bytes:
            raise fail("lease-replaced", "retained lease failed final reattestation")
        return 0
    except (TransportError, OSError, ValueError, TypeError, KeyError, IndexError) as error:
        if not isinstance(error, TransportError):
            error = fail("recovery-failure", str(error))
        refusal = {"schema": 1, "event": "ogc-rnam-freeze-recovery", "scenario": scenario, "status": 1, "action": "refused", "nonce": nonce, "target_unit": target, "reader_unit": reader, "target_pid": operation_pid, "target_starttime": operation_starttime, "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode, "members": [operation_pid] if operation_pid else []}, "work_device": work_device, "work_inode": work_inode, "lease_device": 0, "lease_inode": 0, "lease_size": 0, "lease_sha256": "", "lease_retained": False, "after": {"freeze": -1, "frozen": -1, "populated": -1}, "error": error.code, "detail": error.detail}
        try:
            if work_fd >= 0 and not entry_exists(work_fd, RECOVERY_NAME):
                write_exclusive(work_fd, RECOVERY_NAME, (json.dumps(refusal, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii"))
        except Exception:
            pass
        return 1
    finally:
        if target_fd >= 0:
            os.close(target_fd)
        if work_fd >= 0:
            os.close(work_fd)


def wait_entry(fd: int, name: str, timeout: float) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if entry_exists(fd, name):
            return
        time.sleep(0.02)
    raise fail("timeout", f"timed out waiting for {name}")


def systemd_run(unit: str, command: list[str], *, wait: bool, env: dict[str, str], stop_post: bool = False, recovery_script: pathlib.Path | None = None) -> subprocess.CompletedProcess[str]:
    argv = ["systemd-run", "--user", f"--unit={unit}", "--service-type=exec", "--collect", "--quiet", "--property=KillMode=control-group", "--property=TimeoutStopSec=5s", "--property=TimeoutStartSec=10s"]
    if wait:
        argv.append("--wait")
    if stop_post:
        recovery = RECOVERY if recovery_script is None else recovery_script
        if not recovery.is_absolute() or "\x00" in str(recovery):
            raise fail("recovery-path", "recovery script path is not absolute and NUL-free")
        escaped = str(recovery).replace("\\", "\\\\").replace('"', '\\"')
        argv.append(f'--property=ExecStopPost=/usr/bin/python3 "{escaped}"')
    for key, value in env.items():
        argv.append(f"--setenv={key}={value}")
    argv.extend(command)
    try:
        return subprocess.run(argv, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=20, check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise fail("systemd-run", f"transient service operation failed: {error}") from error


def unit_state(unit: str) -> dict[str, str]:
    result = systemctl("show", unit, "--property=LoadState", "--property=ActiveState", "--property=SubState", "--value", check=False)
    if result.returncode != 0:
        if "not loaded" in result.stderr.lower() or "not found" in result.stderr.lower():
            return {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"}
        raise fail("unit-query", result.stderr.strip() or "unit query failed")
    values = result.stdout.splitlines()
    if len(values) < 3:
        raise fail("unit-query", "unit query returned incomplete state")
    return {"LoadState": values[0].strip(), "ActiveState": values[1].strip(), "SubState": values[2].strip()}


def stop_unit_checked(unit: str, pid: int, starttime: int, cgroup_fd: int | None) -> dict[str, Any]:
    stopped = systemctl("stop", unit, timeout=8, check=False)
    if stopped.returncode != 0 and "not loaded" not in stopped.stderr.lower() and "not found" not in stopped.stderr.lower():
        raise fail("cleanup-stop", stopped.stderr.strip() or "unit stop failed")
    expected = {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"}
    final: dict[str, str] | None = None
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        final = unit_state(unit)
        if final == expected:
            break
        time.sleep(0.05)
    if final != expected:
        raise fail("cleanup-timeout", f"unit {unit} did not reach not-found/inactive/dead")
    if pid:
        try:
            if proc_starttime(pid) == starttime:
                raise fail("cleanup-survivor", f"authenticated target PID {pid} survived cleanup")
        except TransportError as error:
            if error.code != "pid-missing":
                raise
    try:
        members = cgroup_members(cgroup_fd) if cgroup_fd is not None else []
    except TransportError as error:
        # Collection can remove cgroup control files while a held directory FD
        # remains. Unit not-found/inactive/dead plus PID absence proves empty.
        if cgroup_fd is not None and error.code == "cgroup-control":
            members = []
        else:
            raise
    if members:
        raise fail("cleanup-survivor", f"target cgroup retains members {members}")
    return {"unit": unit, "state": final, "pid": pid, "starttime": starttime, "pid_absent": True, "members": members}


def read_snapshot(fd: int, result: dict[str, Any]) -> dict[str, Any]:
    snapshot = result.get("snapshot")
    if not isinstance(snapshot, dict) or set(snapshot) != {"name", "device", "inode", "size"} or snapshot["name"] != SNAPSHOT_NAME:
        raise fail("snapshot-protocol", "snapshot identity schema changed")
    size = bounded_decimal(snapshot["size"], minimum=1, maximum=MAX_READ)
    bounded_decimal(snapshot["device"], minimum=0, maximum=UINT64_MAX)
    bounded_decimal(snapshot["inode"], minimum=0, maximum=UINT64_MAX)
    file_fd = os.open(_name(snapshot["name"]), os.O_RDONLY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0), dir_fd=fd)
    try:
        before = os.fstat(file_fd)
        if not stat.S_ISREG(before.st_mode) or stat.S_IMODE(before.st_mode) & 0o077 or before.st_uid != os.getuid() or (before.st_dev, before.st_ino, before.st_size) != (snapshot["device"], snapshot["inode"], size):
            raise fail("snapshot-identity", "snapshot pre-read identity mismatch")
        payload = read_fd_bounded(file_fd, MAX_READ)
        after = os.fstat(file_fd)
        current = os.stat(snapshot["name"], dir_fd=fd, follow_symlinks=False)
        if stat.S_IMODE(after.st_mode) & 0o077 or stat.S_IMODE(current.st_mode) & 0o077 or (after.st_dev, after.st_ino, after.st_size) != (before.st_dev, before.st_ino, len(payload)) or (current.st_dev, current.st_ino, current.st_size) != (before.st_dev, before.st_ino, len(payload)) or len(payload) != size:
            raise fail("snapshot-mutated", "snapshot changed during acceptance")
        digest = hashlib.sha256(payload).hexdigest()
        if digest != result.get("read_sha256") or digest != SENTINEL_SHA256:
            raise fail("snapshot-hash", "snapshot hash does not match result/sentinel")
        return {"device": before.st_dev, "inode": before.st_ino, "size": len(payload), "sha256": digest}
    finally:
        os.close(file_fd)


def strict_result(fd: int, expected: dict[str, Any]) -> dict[str, Any]:
    result = read_private_json(fd, RESULT_NAME)
    scenario = expected["scenario"]
    identity = {"target_unit": expected["target_unit"], "reader_unit": expected["reader_unit"], "target_pid": expected["target_pid"], "target_starttime": expected["target_starttime"], "target_cgroup": expected["target_cgroup"]}
    if result.get("schema") != 1 or result.get("event") != "ogc-rnam-freeze-snapshot" or result.get("scenario") != scenario:
        raise fail("result-protocol", "result schema/event/scenario changed")
    status = result.get("status")
    if isinstance(status, bool) or status not in {0, 1}:
        raise fail("result-protocol", "result status is outside its bounded schema")
    if status == 0:
        required = {"schema", "event", "scenario", "status", "target_unit", "reader_unit", "target_pid", "target_starttime", "target_cgroup", "read_length", "read_sha256", "snapshot", "thaw"}
        thaw = result.get("thaw")
        target_cgroup = result.get("target_cgroup")
        snapshot = result.get("snapshot")
        if set(result) != required or any(result.get(key) != value for key, value in identity.items() if key != "target_cgroup") or bounded_decimal(result["read_length"], minimum=1, maximum=MAX_READ) != len(SENTINEL) or not isinstance(result["read_sha256"], str) or not re.fullmatch(r"[0-9a-f]{64}", result["read_sha256"]) or not isinstance(snapshot, dict) or set(snapshot) != {"name", "device", "inode", "size"} or snapshot.get("name") != SNAPSHOT_NAME or bounded_decimal(snapshot.get("size"), minimum=1, maximum=MAX_READ) != len(SENTINEL) or not isinstance(thaw, dict) or set(thaw) != {"freeze", "frozen", "populated"} or thaw != {"freeze": 0, "frozen": 0, "populated": 1} or not isinstance(target_cgroup, dict) or set(target_cgroup) != {"path", "device", "inode", "members", "state_frozen"} or target_cgroup.get("path") != expected["target_cgroup"]["path"] or target_cgroup.get("device") != expected["target_cgroup"]["device"] or target_cgroup.get("inode") != expected["target_cgroup"]["inode"] or target_cgroup.get("members") != expected["target_cgroup"]["members"] or target_cgroup["state_frozen"] != {"freeze": 1, "frozen": 1, "populated": 1}:
            raise fail("result-protocol", "success result schema/thaw evidence changed")
    else:
        required = {"schema", "event", "scenario", "status", "error", "detail", "target_unit", "reader_unit", "target_pid", "target_starttime", "target_cgroup"}
        if scenario == "fail-after-freeze":
            required = required | {"thaw"}
        if set(result) != required or any(result.get(key) != value for key, value in identity.items() if key != "target_cgroup") or result.get("target_cgroup") != expected["target_cgroup"] or result["status"] != 1 or not isinstance(result["error"], str) or not isinstance(result["detail"], str) or len(result["error"]) > 96 or len(result["detail"]) > MAX_JSON:
            raise fail("result-protocol", "failure result schema changed")
        if scenario == "fail-after-freeze" and (not isinstance(result["thaw"], dict) or set(result["thaw"]) != {"freeze", "frozen", "populated"} or result["thaw"] != {"freeze": 0, "frozen": 0, "populated": 1}):
            raise fail("result-protocol", "failure thaw evidence changed")
    return result


def harness_report(result: dict[str, Any], *, scenario: str, target_unit: str, reader_unit: str, target_pid: int, target_starttime: int, target_cgroup: dict[str, Any], work_device: int, work_inode: int, cleanup_errors: list[dict[str, str]]) -> dict[str, Any]:
    report = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": scenario, "status": result.get("status", 1), "target_unit": target_unit, "reader_unit": reader_unit, "target_pid": target_pid, "target_starttime": target_starttime, "target_cgroup": target_cgroup, "work_device": work_device, "work_inode": work_inode, "result": result.get("helper"), "helper": result.get("helper"), "recovery": result.get("recovery"), "snapshot": result.get("snapshot"), "manager_recovery": result.get("manager_recovery"), "prefrozen_preserved": result.get("prefrozen_preserved"), "cleanup": result.get("cleanup", []), "cleanup_errors": cleanup_errors}
    return report


def validate_harness_report(record: dict[str, Any], expected: dict[str, Any]) -> dict[str, Any]:
    keys = {"schema", "event", "scenario", "status", "target_unit", "reader_unit", "target_pid", "target_starttime", "target_cgroup", "work_device", "work_inode", "result", "helper", "recovery", "snapshot", "manager_recovery", "prefrozen_preserved", "cleanup", "cleanup_errors"}
    if set(record) != keys or record.get("schema") != 1 or record.get("event") != "ogc-rnam-freeze-harness" or record.get("scenario") != expected["scenario"] or record.get("status") not in {0, 1}:
        raise fail("harness-protocol", "harness report schema or operation changed")
    for key in ("target_unit", "reader_unit", "target_pid", "target_starttime", "work_device", "work_inode"):
        if record.get(key) != expected.get(key):
            raise fail("harness-identity", f"harness field {key} does not match operation")
    if record["target_cgroup"] != expected["target_cgroup"] or record["result"] != record["helper"]:
        raise fail("harness-identity", "harness nested operation identity changed")
    if not isinstance(record["cleanup"], list) or not isinstance(record["cleanup_errors"], list):
        raise fail("harness-protocol", "harness cleanup evidence is malformed")
    if record["status"] == 0:
        if len(record["cleanup"] ) != 2 or record["cleanup_errors"]:
            raise fail("harness-cleanup", "successful harness report lacks exact cleanup proof")
        cleanup_units = {cleanup.get("unit") for cleanup in record["cleanup"]}
        if cleanup_units != {expected["target_unit"], expected["reader_unit"]}:
            raise fail("harness-cleanup", "successful harness report has unexpected units")
        for cleanup in record["cleanup"]:
            if cleanup.get("state") != {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"} or cleanup.get("members") != [] or cleanup.get("pid_absent") is not True:
                raise fail("harness-cleanup", "successful harness report lacks survivor proof")
            if cleanup.get("unit") == expected["target_unit"] and (cleanup.get("pid"), cleanup.get("starttime")) != (expected["target_pid"], expected["target_starttime"]):
                raise fail("harness-cleanup", "target cleanup identity changed")
            if cleanup.get("unit") == expected["reader_unit"] and (cleanup.get("pid"), cleanup.get("starttime")) != (0, 0):
                raise fail("harness-cleanup", "reader cleanup identity changed")
        target_cgroup = expected["target_cgroup"]
        def common_operation_identity(value: Any) -> bool:
            cgroup = value.get("target_cgroup") if isinstance(value, dict) else None
            return isinstance(value, dict) and isinstance(cgroup, dict) and value.get("target_unit") == expected["target_unit"] and value.get("reader_unit") == expected["reader_unit"] and value.get("target_pid") == expected["target_pid"] and value.get("target_starttime") == expected["target_starttime"] and cgroup.get("path") == target_cgroup["path"] and cgroup.get("device") == target_cgroup["device"] and cgroup.get("inode") == target_cgroup["inode"] and cgroup.get("members") == target_cgroup["members"]
        helper = record["helper"]
        recovery = record["recovery"]
        scenario = expected["scenario"]
        if scenario == "forced-termination":
            if helper is not None or record["manager_recovery"] != "confirmed":
                raise fail("harness-result", "forced report lacks manager-owned recovery identity")
        else:
            if record["manager_recovery"] is not None:
                raise fail("harness-result", "non-forced report claims manager recovery")
            if not common_operation_identity(helper) or helper.get("scenario") != ("success" if scenario == "success" else scenario):
                raise fail("harness-result", "harness helper evidence is not operation-bound")
            if record["result"] != helper:
                raise fail("harness-result", "harness result alias changed")
            if scenario == "success":
                if helper.get("status") != 0 or helper.get("read_length") != len(SENTINEL) or helper.get("read_sha256") != SENTINEL_SHA256 or helper.get("thaw") != {"freeze": 0, "frozen": 0, "populated": 1}:
                    raise fail("harness-result", "success helper evidence changed")
            elif helper.get("status") != 1 or helper.get("error") != "declared-failure" or helper.get("thaw") != {"freeze": 0, "frozen": 0, "populated": 1}:
                if scenario == "pre-frozen":
                    if helper.get("status") != 1 or helper.get("error") != "pre-frozen" or "thaw" in helper:
                        raise fail("harness-result", "pre-frozen refusal evidence changed")
                else:
                    raise fail("harness-result", "declared-failure evidence changed")
        if not common_operation_identity(recovery):
            raise fail("harness-recovery", "harness recovery evidence is not operation-bound")
        if recovery.get("scenario") != scenario or expected.get("nonce") is not None and recovery.get("nonce") != expected["nonce"]:
            raise fail("harness-recovery", "harness recovery nonce/scenario is not operation-bound")
        if scenario == "pre-frozen":
            if recovery.get("status") != 1 or recovery.get("error") != "lease-missing" or recovery.get("lease_retained") is not False or any(recovery.get(key) != value for key, value in (("lease_device", 0), ("lease_inode", 0), ("lease_size", 0), ("lease_sha256", ""))):
                raise fail("harness-recovery", "pre-frozen recovery evidence changed")
        else:
            if recovery.get("status") != 0 or recovery.get("lease_retained") is not True or recovery.get("after") != {"freeze": 0, "frozen": 0, "populated": 1} or not isinstance(recovery.get("lease_sha256"), str) or not re.fullmatch(r"[0-9a-f]{64}", recovery["lease_sha256"]) or bounded_decimal(recovery.get("lease_device"), minimum=0, maximum=UINT64_MAX) == 0 or bounded_decimal(recovery.get("lease_inode"), minimum=0, maximum=UINT64_MAX) == 0:
                raise fail("harness-recovery", "armed recovery evidence changed")
        snapshot = record["snapshot"]
        if scenario == "success":
            if not isinstance(snapshot, dict) or set(snapshot) != {"device", "inode", "size", "sha256"} or snapshot.get("sha256") != SENTINEL_SHA256 or bounded_decimal(snapshot.get("device"), minimum=0, maximum=UINT64_MAX) == 0 or bounded_decimal(snapshot.get("inode"), minimum=0, maximum=UINT64_MAX) == 0 or bounded_decimal(snapshot.get("size"), minimum=1, maximum=MAX_READ) != len(SENTINEL):
                raise fail("harness-snapshot", "harness snapshot evidence changed")
            helper_snapshot = helper.get("snapshot")
            if not isinstance(helper_snapshot, dict) or (helper_snapshot.get("device"), helper_snapshot.get("inode"), helper_snapshot.get("size")) != (snapshot["device"], snapshot["inode"], snapshot["size"]):
                raise fail("harness-snapshot", "harness snapshot identity is not bound to helper result")
        elif snapshot is not None:
            raise fail("harness-snapshot", "non-success report unexpectedly contains a snapshot")
    return record


def harness_main(args: argparse.Namespace) -> int:
    work_fd = target_fd = -1
    target_unit = reader_unit = ""
    target_pid = target_starttime = 0
    target_path = ""
    target_device = target_inode = 0
    work_device = work_inode = 0
    cleanup_errors: list[dict[str, str]] = []
    result: dict[str, Any] = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": args.scenario, "status": 1}
    try:
        work_path = pathlib.Path(args.work_dir)
        work_fd = open_absolute_dir(work_path)
        work_info = os.fstat(work_fd)
        work_device, work_inode = work_info.st_dev, work_info.st_ino
        for name in CONTROL_NAMES:
            if entry_exists(work_fd, name):
                raise fail("work-existing", f"control entry {name!r} already exists")
        now = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
        suffix = f"{os.getpid() % 1000000:06d}"
        target_unit = f"ogc-rnam-freeze-target-{now}-{suffix}.service"
        reader_unit = f"ogc-rnam-freeze-reader-{now}-{(os.getpid() + 1) % 1000000:06d}.service"
        nonce = secrets.token_hex(12)
        start = systemd_run(target_unit, [sys.executable, str(SCRIPT), "fixture", "--work-dir", str(work_path), "--nonce", nonce], wait=False, env={"OGC_RNAM_FIXTURE": "1"})
        if start.returncode != 0:
            raise fail("target-start", start.stderr.strip() or "target failed to start")
        wait_entry(work_fd, "fixture.json", 8)
        metadata = read_private_json(work_fd, "fixture.json")
        if metadata.get("nonce") != nonce:
            raise fail("fixture-identity", "fixture nonce changed")
        target_path = show(target_unit, "ControlGroup")
        if target_path != expected_cgroup_path(target_unit):
            raise fail("cgroup-path", "target path is not exact app.slice unit path")
        target_fd = cgroup_open(target_path)
        target_device, target_inode = cgroup_identity(target_fd)
        target_pid = bounded_decimal(metadata["pid"], minimum=1, maximum=2**31 - 1)
        target_starttime = bounded_decimal(metadata["starttime"], minimum=0, maximum=UINT64_MAX)
        if proc_starttime(target_pid) != target_starttime:
            raise fail("pid-reuse", "fixture PID changed during setup")
        executable = proc_exe(os.getpid())
        executable_hash = sha256_file(executable)
        fixture_hash = sha256_file(SCRIPT)
        common = {"OGC_RNAM_TARGET_UNIT": target_unit, "OGC_RNAM_READER_UNIT": reader_unit, "OGC_RNAM_SCENARIO": args.scenario, "OGC_RNAM_NONCE": nonce, "OGC_RNAM_TARGET_CGROUP": target_path, "OGC_RNAM_TARGET_DEVICE": str(target_device), "OGC_RNAM_TARGET_INODE": str(target_inode), "OGC_RNAM_TARGET_PID": str(target_pid), "OGC_RNAM_TARGET_STARTTIME": str(target_starttime), "OGC_RNAM_WORK_DIR": str(work_path), "OGC_RNAM_WORK_DEVICE": str(work_device), "OGC_RNAM_WORK_INODE": str(work_inode), "OGC_RNAM_LEASE_NAME": LEASE_NAME, "OGC_RNAM_RECOVERY_NAME": RECOVERY_NAME}
        if args.scenario == "pre-frozen":
            cgroup_write(target_fd, "cgroup.freeze", b"1")
            frozen = cgroup_state(target_fd)
            if frozen["freeze"] != 1 or frozen["frozen"] != 1:
                raise fail("prefreeze", "harness could not establish pre-frozen fixture")
        helper_scenario = args.scenario
        command = [sys.executable, str(SCRIPT), "helper", "--target-unit", target_unit, "--reader-unit", reader_unit, "--target-cgroup", target_path, "--target-device", str(target_device), "--target-inode", str(target_inode), "--work-dir", str(work_path), "--work-device", str(work_device), "--work-inode", str(work_inode), "--rendezvous-name", "fixture.json", "--output-name", SNAPSHOT_NAME, "--nonce", nonce, "--executable", str(executable), "--executable-sha256", executable_hash, "--fixture-script", str(SCRIPT), "--fixture-sha256", fixture_hash, "--scenario", helper_scenario]
        env = dict(common)
        expected_identity = {"scenario": "success" if args.scenario == "success" else args.scenario, "target_unit": target_unit, "reader_unit": reader_unit, "target_pid": target_pid, "target_starttime": target_starttime, "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode, "members": [target_pid]}, "nonce": nonce, "work_device": work_device, "work_inode": work_inode}
        if args.scenario == "forced-termination":
            started = systemd_run(reader_unit, command, wait=False, env=env, stop_post=True)
            if started.returncode != 0:
                raise fail("reader-start", started.stderr.strip() or "reader failed to start")
            deadline = time.monotonic() + 8
            while time.monotonic() < deadline and cgroup_state(target_fd).get("freeze") != 1:
                time.sleep(0.02)
            if cgroup_state(target_fd).get("freeze") != 1:
                raise fail("freeze-unproven", "forced scenario did not freeze")
            systemctl("kill", "--kill-who=main", "--signal=KILL", reader_unit)
            wait_entry(work_fd, RECOVERY_NAME, 8)
            lease, lease_info, lease_bytes = attest_retained_lease(work_fd, {"nonce": nonce, "target_unit": target_unit, "reader_unit": reader_unit, "target_cgroup": target_path, "target_device": target_device, "target_inode": target_inode, "target_pid": target_pid, "target_starttime": target_starttime, "work_device": work_device, "work_inode": work_inode, "output_name": SNAPSHOT_NAME, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME})
            expected_identity.update({"lease_device": lease_info.st_dev, "lease_inode": lease_info.st_ino})
            recovery = validate_recovery_artifact(work_fd, 0, expected_identity)
            result = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": args.scenario, "status": 0, "manager_recovery": "confirmed", "recovery": recovery}
        else:
            completed = systemd_run(reader_unit, command, wait=True, env=env, stop_post=True)
            expected_reader_status = 0 if args.scenario == "success" else 1
            if completed.returncode != expected_reader_status:
                raise fail("reader-status", f"reader returned {completed.returncode}, expected {expected_reader_status}")
            helper_result = strict_result(work_fd, expected_identity)
            if args.scenario == "pre-frozen":
                expected_identity.update({"lease_device": 0, "lease_inode": 0})
            else:
                lease, lease_info, lease_bytes = attest_retained_lease(work_fd, {"nonce": nonce, "target_unit": target_unit, "reader_unit": reader_unit, "target_cgroup": target_path, "target_device": target_device, "target_inode": target_inode, "target_pid": target_pid, "target_starttime": target_starttime, "work_device": work_device, "work_inode": work_inode, "output_name": SNAPSHOT_NAME, "result_name": RESULT_NAME, "recovery_name": RECOVERY_NAME})
                expected_identity.update({"lease_device": lease_info.st_dev, "lease_inode": lease_info.st_ino})
            recovery = validate_recovery_artifact(work_fd, 1 if args.scenario == "pre-frozen" else 0, expected_identity)
            if args.scenario == "success":
                snapshot = read_snapshot(work_fd, helper_result)
                write_exclusive(work_fd, "resume", b"resume\n")
                wait_entry(work_fd, "resumed", 5)
                result = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": args.scenario, "status": 0, "helper": helper_result, "snapshot": snapshot, "recovery": recovery}
            elif args.scenario == "pre-frozen":
                if helper_result["error"] != "pre-frozen" or cgroup_state(target_fd)["freeze"] != 1:
                    raise fail("prefrozen-proof", "pre-frozen refusal did not preserve state")
                result = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": args.scenario, "status": 0, "helper": helper_result, "recovery": recovery, "prefrozen_preserved": True}
            else:
                if helper_result["error"] != "declared-failure":
                    raise fail("failure-proof", "declared failure result mismatch")
                result = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": args.scenario, "status": 0, "helper": helper_result, "recovery": recovery}
    except (TransportError, OSError, ValueError, TypeError, KeyError, IndexError) as error:
        if not isinstance(error, TransportError):
            error = fail("harness", str(error))
        result.update({"error": error.code, "detail": error.detail})
    finally:
        # This is harness-owned cleanup, outside the transport claim.
        if target_fd >= 0:
            try:
                if cgroup_state(target_fd).get("freeze") == 1:
                    cgroup_write(target_fd, "cgroup.freeze", b"0")
            except Exception as error:
                cleanup_errors.append({"stage": "cleanup-thaw", "detail": str(error)})
        for unit, pid, starttime in ((reader_unit, 0, 0), (target_unit, target_pid, target_starttime)):
            if unit:
                try:
                    cleanup = stop_unit_checked(unit, pid, starttime, target_fd if unit == target_unit and target_fd >= 0 else None)
                    result.setdefault("cleanup", []).append(cleanup)
                except Exception as error:
                    cleanup_errors.append({"stage": f"cleanup-{unit}", "detail": str(error)})
        if cleanup_errors:
            result["status"] = 1
            result["cleanup_errors"] = cleanup_errors
        try:
            report = harness_report(result, scenario=args.scenario, target_unit=target_unit, reader_unit=reader_unit, target_pid=target_pid, target_starttime=target_starttime, target_cgroup={"path": target_path, "device": target_device, "inode": target_inode, "members": [target_pid] if target_pid else []}, work_device=work_device, work_inode=work_inode, cleanup_errors=cleanup_errors)
            write_exclusive(work_fd, HARNESS_NAME, (json.dumps(report, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii"))
            persisted_report = read_private_json(work_fd, HARNESS_NAME)
            expected_report = {"scenario": args.scenario, "target_unit": target_unit, "reader_unit": reader_unit, "target_pid": target_pid, "target_starttime": target_starttime, "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode, "members": [target_pid] if target_pid else []}, "work_device": work_device, "work_inode": work_inode, "nonce": nonce}
            result = validate_harness_report(persisted_report, expected_report)
        except Exception as error:
            result["status"] = 1
            result["harness_error"] = str(error)
        if target_fd >= 0:
            os.close(target_fd)
        if work_fd >= 0:
            os.close(work_fd)
    print(json.dumps(result, sort_keys=True))
    return 0 if result.get("status") == 0 else 1


def fixture_main(args: argparse.Namespace) -> int:
    work_fd = -1
    buffer = ctypes.create_string_buffer(SENTINEL, len(SENTINEL))
    try:
        work_fd = open_absolute_dir(pathlib.Path(args.work_dir))
        metadata = {"schema": 1, "kind": "ogc-rnam-freeze-fixture", "nonce": args.nonce, "pid": os.getpid(), "starttime": proc_starttime(os.getpid()), "uid": os.getuid(), "executable": str(proc_exe(os.getpid())), "executable_sha256": sha256_file(proc_exe(os.getpid())), "fixture": str(SCRIPT), "fixture_sha256": sha256_file(SCRIPT), "address": ctypes.addressof(buffer), "length": len(SENTINEL), "sentinel_sha256": SENTINEL_SHA256}
        write_exclusive(work_fd, "heartbeat", b"alive\n")
        write_exclusive(work_fd, "fixture.json", (json.dumps(metadata, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii"))
        stopping = False
        resumed_once = False
        def stop(_signum: int, _frame: Any) -> None:
            nonlocal stopping
            stopping = True
        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGINT, stop)
        while not stopping:
            if not resumed_once and read_marker(work_fd, "resume", b"resume\n"):
                resumed_once = True
                write_exclusive(work_fd, "resumed", b"resumed\n")
            time.sleep(0.02)
        return 0
    except (TransportError, OSError):
        return 1
    finally:
        if work_fd >= 0:
            os.close(work_fd)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    fixture = sub.add_parser("fixture")
    fixture.add_argument("--work-dir", required=True)
    fixture.add_argument("--nonce", required=True)
    helper = sub.add_parser("helper")
    for name in ("target-unit", "reader-unit", "target-cgroup", "work-dir", "rendezvous-name", "output-name", "nonce", "executable", "executable-sha256", "fixture-script", "fixture-sha256"):
        helper.add_argument("--" + name, required=True)
    for name in ("target-device", "target-inode", "work-device", "work-inode"):
        helper.add_argument("--" + name, type=int, required=True)
    helper.add_argument("--scenario", choices=("success", "fail-after-freeze", "forced-termination", "pre-frozen"), required=True)
    harness = sub.add_parser("harness")
    harness.add_argument("--work-dir", required=True)
    harness.add_argument("--scenario", choices=("success", "fail-after-freeze", "forced-termination", "pre-frozen"), required=True)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.command == "fixture":
        return fixture_main(args)
    if args.command == "helper":
        return helper_main(args)
    return harness_main(args)


if __name__ == "__main__":
    raise SystemExit(main())
