#!/usr/bin/env python3
"""Capture one bounded loaded-image window from a runner-owned process.

This helper is intentionally external to GrassOracle. It reads only a verified
descendant process through Linux's read-only ``/proc/<pid>/mem`` interface and
publishes one fixed private artifact through held directory descriptors.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import re
import stat
import struct
import sys
import time
from collections import deque
from dataclasses import dataclass
from pathlib import Path


MAX_PROCESS_NODES = 4096
MAX_THREAD_NODES = 8192
MAX_PROCESS_DEPTH = 64
MAX_MAP_BYTES = 8 * 1024 * 1024
MAX_ENVIRON_BYTES = 128 * 1024
MAX_WINDOW_BYTES = 4096
MAX_IMAGE_BYTES = 512 * 1024 * 1024
MAX_IO_CHUNK = 1024 * 1024
MAX_WAIT_SECONDS = 120.0
UINT32_MAX = (1 << 32) - 1
UINT64_MAX = (1 << 64) - 1
MAP_PATTERN = re.compile(
    r"^(?P<begin>[0-9a-f]+)-(?P<end>[0-9a-f]+) "
    r"(?P<perms>[^ ]{4}) (?P<offset>[0-9a-f]+) "
    r"(?P<device>[^ ]+) (?P<inode>\d+)(?: (?P<path>.*))?$"
)


class ObservationError(ValueError):
    """The process, image mapping, or private artifact was not safe to use."""


@dataclass(frozen=True)
class MapEntry:
    begin: int
    end: int
    perms: str
    offset: int
    path: str
    device_major: int = 0
    device_minor: int = 0
    inode: int = 0

    @property
    def readable(self) -> bool:
        return self.perms[0] == "r"

    @property
    def executable(self) -> bool:
        return self.perms[2] == "x"


@dataclass(frozen=True)
class PeImage:
    preferred_base: int
    image_size: int


@dataclass(frozen=True)
class FileIdentity:
    device_major: int
    device_minor: int
    inode: int
    size: int
    uid: int
    mode: int


@dataclass(frozen=True)
class ProcessIdentity:
    pid: int
    uid: int
    starttime: int


@dataclass
class ProcessCandidate:
    identity: ProcessIdentity
    pidfd: int | None
    mapping: MapEntry
    base: int


@dataclass
class CaptureDirectories:
    private_fd: int
    capture_fd: int
    capture_name: str
    private_identity: FileIdentity
    capture_identity: FileIdentity

    def validate(self) -> None:
        private_stat = os.fstat(self.private_fd)
        capture_stat = os.fstat(self.capture_fd)
        _validate_directory_stat(private_stat, "private root")
        _validate_directory_stat(capture_stat, "capture directory")
        if not _same_directory_identity(private_stat, self.private_identity):
            raise ObservationError("private root changed during capture")
        if not _same_directory_identity(capture_stat, self.capture_identity):
            raise ObservationError("capture directory changed during capture")
        try:
            linked = os.stat(
                self.capture_name,
                dir_fd=self.private_fd,
                follow_symlinks=False,
            )
        except OSError as error:
            raise ObservationError("capture directory linkage cannot be verified") from error
        _validate_directory_stat(linked, "linked capture directory")
        if not _same_directory_identity(linked, self.capture_identity):
            raise ObservationError("capture directory linkage changed during capture")

    def fsync(self) -> None:
        try:
            os.fsync(self.capture_fd)
            os.fsync(self.private_fd)
        except OSError as error:
            raise ObservationError("capture directory cannot be synchronized") from error

    def close(self) -> None:
        for fd in (self.capture_fd, self.private_fd):
            try:
                os.close(fd)
            except OSError:
                pass


def _identity_from_stat(value: os.stat_result) -> FileIdentity:
    return FileIdentity(
        os.major(value.st_dev),
        os.minor(value.st_dev),
        value.st_ino,
        value.st_size,
        value.st_uid,
        stat.S_IMODE(value.st_mode),
    )


def _same_directory_identity(value: os.stat_result, expected: FileIdentity) -> bool:
    identity = _identity_from_stat(value)
    return (
        identity.device_major == expected.device_major
        and identity.device_minor == expected.device_minor
        and identity.inode == expected.inode
        and identity.uid == expected.uid
        and identity.mode == expected.mode
    )


def _validate_directory_stat(value: os.stat_result, label: str) -> None:
    if not stat.S_ISDIR(value.st_mode):
        raise ObservationError(f"{label} is not a directory")
    if value.st_uid != os.getuid() or stat.S_IMODE(value.st_mode) & 0o022:
        raise ObservationError(f"{label} ownership or mode is unsafe")


def _validate_regular_stat(
    value: os.stat_result,
    label: str,
    expected_size: int | None = None,
    private: bool = True,
) -> None:
    if not stat.S_ISREG(value.st_mode):
        raise ObservationError(f"{label} is not a regular file")
    unsafe_mode = stat.S_IMODE(value.st_mode) & (0o077 if private else 0o022)
    if value.st_uid != os.getuid() or unsafe_mode:
        raise ObservationError(f"{label} ownership or mode is unsafe")
    if expected_size is not None and value.st_size != expected_size:
        raise ObservationError(f"{label} has an unexpected size")


def parse_maps(text: str, reject_deleted: bool = True) -> list[MapEntry]:
    if not isinstance(text, str) or len(text) > MAX_MAP_BYTES:
        raise ObservationError("process maps exceed the bounded input")
    entries: list[MapEntry] = []
    for line in text.splitlines():
        match = MAP_PATTERN.match(line)
        if match is None:
            raise ObservationError("process maps contain a malformed line")
        begin = int(match.group("begin"), 16)
        end = int(match.group("end"), 16)
        offset = int(match.group("offset"), 16)
        device = match.group("device")
        if ":" not in device:
            raise ObservationError("process maps contain an invalid device")
        major_text, minor_text = device.split(":", 1)
        try:
            device_major = int(major_text, 16)
            device_minor = int(minor_text, 16)
        except ValueError as error:
            raise ObservationError("process maps contain an invalid device") from error
        inode = int(match.group("inode"), 10)
        path = match.group("path") or ""
        if reject_deleted and path.endswith(" (deleted)"):
            raise ObservationError("process maps contain a deleted image")
        if (
            begin >= end
            or begin > UINT64_MAX
            or end > UINT64_MAX
            or offset > UINT32_MAX
            or device_major > UINT32_MAX
            or device_minor > UINT32_MAX
            or inode > UINT64_MAX
            or (entries and begin < entries[-1].end)
        ):
            raise ObservationError("process maps contain an invalid interval")
        entries.append(
            MapEntry(
                begin,
                end,
                match.group("perms"),
                offset,
                path,
                device_major,
                device_minor,
                inode,
            )
        )
    if not entries:
        raise ObservationError("process maps are empty")
    return entries


def parse_pe_image(data: bytes) -> PeImage:
    def checked(offset: int, size: int) -> int:
        if offset < 0 or size < 0 or offset > len(data) or size > len(data) - offset:
            raise ObservationError("PE image header is truncated")
        return offset + size

    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ObservationError("PE image has no DOS header")
    pe_offset = struct.unpack_from("<I", data, 0x3C)[0]
    checked(pe_offset, 24)
    if data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise ObservationError("PE image signature is invalid")
    optional_size = struct.unpack_from("<H", data, pe_offset + 20)[0]
    optional = pe_offset + 24
    checked(optional, optional_size)
    if optional_size < 64 or struct.unpack_from("<H", data, optional)[0] != 0x20B:
        raise ObservationError("PE image is not bounded PE32+")
    preferred_base = struct.unpack_from("<Q", data, optional + 24)[0]
    image_size = struct.unpack_from("<I", data, optional + 56)[0]
    if preferred_base == 0 or image_size == 0:
        raise ObservationError("PE image base or size is invalid")
    return PeImage(preferred_base, image_size)


def parse_children(text: str) -> list[int]:
    if not isinstance(text, str) or len(text) > MAX_MAP_BYTES:
        raise ObservationError("process children list exceeds the bounded input")
    children: list[int] = []
    for token in text.split():
        if not token.isdigit() or int(token) <= 0:
            raise ObservationError("process children list is malformed")
        children.append(int(token))
    return children


def collect_thread_children(thread_children: list[tuple[int, str]]) -> list[int]:
    if len(thread_children) > MAX_THREAD_NODES:
        raise ObservationError("process thread count exceeds the bounded cap")
    result: set[int] = set()
    for tid, text in thread_children:
        if tid <= 0:
            raise ObservationError("process thread ID is invalid")
        result.update(parse_children(text))
        if len(result) > MAX_PROCESS_NODES:
            raise ObservationError("process child count exceeds the bounded cap")
    return sorted(result)


def _read_task_ids(pid: int) -> list[int]:
    result: list[int] = []
    try:
        entries = os.scandir(f"/proc/{pid}/task")
        with entries:
            for entry in entries:
                if not entry.name.isdigit() or int(entry.name) <= 0:
                    raise ObservationError("process task list is malformed")
                tid = int(entry.name)
                try:
                    thread_stat = entry.stat(follow_symlinks=False)
                except OSError as error:
                    raise ObservationError("process thread cannot be inspected") from error
                if thread_stat.st_uid != os.getuid():
                    raise ObservationError("process thread belongs to another user")
                result.append(tid)
                if len(result) > MAX_THREAD_NODES:
                    raise ObservationError("process thread count exceeds the bounded cap")
    except OSError as error:
        raise ObservationError("process task list cannot be read") from error
    if not result:
        raise ObservationError("process task list is empty")
    return sorted(result)


def _read_thread_children(pid: int, tid: int) -> str:
    try:
        return Path(f"/proc/{pid}/task/{tid}/children").read_text(encoding="ascii")
    except OSError as error:
        raise ObservationError("process thread children cannot be read") from error


def descendants(
    root_pid: int, expected_root: ProcessIdentity | None = None
) -> list[int]:
    if root_pid <= 0:
        raise ObservationError("launcher PID is invalid")
    if expected_root is None:
        expected_root = _read_process_identity(root_pid)
    if expected_root.pid != root_pid:
        raise ObservationError("launcher identity is bound to another PID")
    _assert_bound_identity(expected_root, "launcher")
    queue: deque[tuple[int, int]] = deque([(root_pid, 0)])
    seen: set[int] = set()
    result: list[int] = []
    total_threads = 0
    while queue:
        _assert_bound_identity(expected_root, "launcher")
        pid, depth = queue.popleft()
        if pid in seen:
            continue
        if len(seen) >= MAX_PROCESS_NODES:
            raise ObservationError("process tree exceeds the bounded node cap")
        seen.add(pid)
        try:
            process_stat = os.stat(f"/proc/{pid}")
        except OSError as error:
            if pid == root_pid:
                raise ObservationError("launcher process disappeared") from error
            continue
        if process_stat.st_uid != os.getuid():
            raise ObservationError("process tree contains another user")
        thread_ids = _read_task_ids(pid)
        total_threads += len(thread_ids)
        if total_threads > MAX_THREAD_NODES:
            raise ObservationError("process thread count exceeds the bounded cap")
        thread_children = [(tid, _read_thread_children(pid, tid)) for tid in thread_ids]
        child_pids = collect_thread_children(thread_children)
        if depth >= MAX_PROCESS_DEPTH and child_pids:
            raise ObservationError("process tree exceeds the bounded depth cap")
        result.append(pid)
        for child in child_pids:
            if child not in seen:
                queue.append((child, depth + 1))
    if root_pid not in result:
        raise ObservationError("launcher process disappeared")
    _assert_bound_identity(expected_root, "launcher")
    return result


def canonical_path(path: str | Path) -> Path:
    try:
        return Path(path).resolve(strict=True)
    except OSError as error:
        raise ObservationError("path is not a canonical existing file") from error


def _map_path(path: str) -> Path | None:
    if not path or path.startswith("["):
        return None
    try:
        return Path(path).resolve(strict=True)
    except OSError:
        return None


def verify_capture_root(
    private_root: str | Path,
    capture_directory: str | Path,
    metadata_file: str | Path,
    metadata_name: str = "LoadedCodeWindow.json",
) -> tuple[Path, Path, Path]:
    private_input = Path(private_root)
    capture_input = Path(capture_directory)
    if private_input.is_symlink() or capture_input.is_symlink():
        raise ObservationError("private roots must not be symlinks")
    private = canonical_path(private_root)
    capture = canonical_path(capture_directory)
    metadata = Path(metadata_file)
    if (
        not private.is_dir()
        or capture.parent != private
        or capture == private
        or metadata_name != Path(metadata_name).name
        or metadata.name != metadata_name
    ):
        raise ObservationError("capture directory is not one canonical private child")
    if not capture.is_dir() or capture.is_symlink():
        raise ObservationError("capture directory is not a real directory")
    try:
        metadata_parent = metadata.parent.resolve(strict=True)
    except OSError as error:
        raise ObservationError("metadata parent is not canonical") from error
    if metadata_parent != capture:
        raise ObservationError("metadata output escaped the capture directory")
    if metadata.exists() or metadata.is_symlink():
        raise ObservationError("metadata output already exists")
    return private, capture, metadata


def open_capture_directories(
    private_root: str | Path,
    capture_directory: str | Path,
    metadata_file: str | Path,
    metadata_name: str = "LoadedCodeWindow.json",
) -> CaptureDirectories:
    private, capture, metadata = verify_capture_root(
        private_root, capture_directory, metadata_file, metadata_name
    )
    del metadata
    private_fd = -1
    capture_fd = -1
    try:
        flags = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0)
        private_fd = os.open(private, flags)
        capture_fd = os.open(capture.name, flags, dir_fd=private_fd)
        private_stat = os.fstat(private_fd)
        capture_stat = os.fstat(capture_fd)
        _validate_directory_stat(private_stat, "private root")
        _validate_directory_stat(capture_stat, "capture directory")
        handles = CaptureDirectories(
            private_fd,
            capture_fd,
            capture.name,
            _identity_from_stat(private_stat),
            _identity_from_stat(capture_stat),
        )
        handles.validate()
        return handles
    except OSError as error:
        if capture_fd >= 0:
            os.close(capture_fd)
        if private_fd >= 0:
            os.close(private_fd)
        raise ObservationError("private directories cannot be held safely") from error
    except BaseException:
        if capture_fd >= 0:
            os.close(capture_fd)
        if private_fd >= 0:
            os.close(private_fd)
        raise


def _read_maps(pid: int) -> list[MapEntry]:
    try:
        text = Path(f"/proc/{pid}/maps").read_text(encoding="ascii")
    except OSError as error:
        raise ObservationError("process maps cannot be read") from error
    return parse_maps(text)


def _read_environment(pid: int) -> dict[str, str]:
    try:
        payload = Path(f"/proc/{pid}/environ").read_bytes()
    except OSError as error:
        raise ObservationError("process environment cannot be read") from error
    if len(payload) > MAX_ENVIRON_BYTES:
        raise ObservationError("process environment exceeds the bounded input")
    values: dict[str, str] = {}
    for field in payload.split(b"\0"):
        if not field:
            continue
        if b"=" not in field:
            raise ObservationError("process environment contains a malformed field")
        key, value = field.split(b"=", 1)
        try:
            key_text = key.decode("ascii")
            value_text = value.decode("utf-8")
        except UnicodeDecodeError as error:
            raise ObservationError("process environment contains non-text data") from error
        if not key_text or key_text in values:
            raise ObservationError("process environment contains duplicate keys")
        values[key_text] = value_text
    return values


def _environment_matches(pid: int, prefix: Path | None) -> bool:
    if prefix is None:
        return True
    values = _read_environment(pid)
    expected = {
        "STEAM_COMPAT_DATA_PATH": prefix,
        "WINEPREFIX": prefix / "pfx",
    }
    for key, expected_path in expected.items():
        value = values.get(key)
        if value is None:
            raise ObservationError(f"process environment lacks {key}")
        try:
            actual = Path(value).resolve(strict=True)
        except OSError as error:
            raise ObservationError(f"process environment {key} is not canonical") from error
        if actual != expected_path:
            return False
    return True


def _read_process_identity(pid: int) -> ProcessIdentity:
    if pid <= 0:
        raise ObservationError("process PID is invalid")
    try:
        process_stat = os.stat(f"/proc/{pid}")
        text = Path(f"/proc/{pid}/stat").read_text(encoding="ascii")
    except OSError as error:
        raise ObservationError("process identity cannot be read") from error
    close = text.rfind(")")
    if close < 0:
        raise ObservationError("process stat is malformed")
    fields = text[close + 2:].split()
    if len(fields) <= 19:
        raise ObservationError("process stat is truncated")
    try:
        starttime = int(fields[19], 10)
    except ValueError as error:
        raise ObservationError("process starttime is malformed") from error
    if starttime < 0:
        raise ObservationError("process starttime is invalid")
    return ProcessIdentity(pid, process_stat.st_uid, starttime)


def _assert_bound_identity(identity: ProcessIdentity, label: str) -> None:
    current = _read_process_identity(identity.pid)
    if current != identity or current.uid != os.getuid():
        raise ObservationError(f"{label} identity changed during capture")


def _assert_process_identity(candidate: ProcessCandidate) -> None:
    _assert_bound_identity(candidate.identity, "process")


def _open_pidfd(pid: int) -> int | None:
    opener = getattr(os, "pidfd_open", None)
    if opener is None:
        return None
    try:
        return opener(pid, 0)
    except OSError as error:
        raise ObservationError("pidfd cannot be held for the candidate process") from error


def _close_pidfd_fd(pidfd: int | None) -> None:
    if pidfd is not None and pidfd >= 0:
        try:
            os.close(pidfd)
        except OSError:
            pass


def _bind_launcher_identity(
    pid: int, expected_uid: int, expected_starttime: int
) -> tuple[ProcessIdentity, int | None]:
    if (
        not isinstance(expected_uid, int)
        or not isinstance(expected_starttime, int)
        or expected_uid < 0
        or expected_starttime < 0
    ):
        raise ObservationError("launcher identity expectation is malformed")
    identity = _read_process_identity(pid)
    if identity.uid != expected_uid or identity.starttime != expected_starttime:
        raise ObservationError("launcher identity does not match the runner binding")
    pidfd = _open_pidfd(pid)
    try:
        _assert_bound_identity(identity, "launcher")
    except BaseException:
        _close_pidfd_fd(pidfd)
        raise
    return identity, pidfd


def _close_pidfd(candidate: ProcessCandidate | None) -> None:
    if candidate is not None and candidate.pidfd is not None:
        _close_pidfd_fd(candidate.pidfd)
        candidate.pidfd = None


def _find_process_and_mapping(
    pids: list[int],
    image: Path,
    target_rva: int,
    window_size: int,
    prefix: Path | None = None,
    image_identity: FileIdentity | None = None,
) -> ProcessCandidate:
    candidates: list[ProcessCandidate] = []
    image_real = image.resolve(strict=True)
    try:
        for pid in pids:
            try:
                identity = _read_process_identity(pid)
                if identity.uid != os.getuid() or not _environment_matches(pid, prefix):
                    continue
                maps = _read_maps(pid)
            except ObservationError:
                continue
            image_maps = []
            for entry in maps:
                if entry.path.endswith(" (deleted)") or _map_path(entry.path) != image_real:
                    continue
                if image_identity is not None and (
                    entry.device_major != image_identity.device_major
                    or entry.device_minor != image_identity.device_minor
                    or entry.inode != image_identity.inode
                ):
                    continue
                image_maps.append(entry)
            base_maps = [entry for entry in image_maps if entry.offset == 0]
            if len(base_maps) != 1:
                continue
            base = base_maps[0].begin
            if base > UINT64_MAX - target_rva:
                continue
            target = base + target_rva
            if target < base or target > UINT64_MAX - window_size:
                continue
            windows = [
                entry
                for entry in image_maps
                if entry.readable
                and entry.executable
                and target >= entry.begin
                and target < entry.end
                and window_size <= entry.end - target
            ]
            if len(windows) != 1:
                continue
            candidates.append(
                ProcessCandidate(identity, _open_pidfd(pid), windows[0], base)
            )
    except BaseException:
        for candidate in candidates:
            _close_pidfd(candidate)
        raise
    if len(candidates) != 1:
        for candidate in candidates:
            _close_pidfd(candidate)
        raise ObservationError(
            f"expected one descendant image process, found {len(candidates)}"
        )
    return candidates[0]


def _open_verified_image(
    image_input: Path,
    overlay: Path,
    expected_image_sha256: str,
) -> tuple[int, Path, FileIdentity, bytes]:
    if image_input.name != "SkyrimSE.exe" or image_input.parent.resolve(strict=True) != overlay:
        raise ObservationError("image is not the exact overlay executable child")
    image = canonical_path(image_input)
    flags = os.O_RDONLY | os.O_NOFOLLOW | getattr(os, "O_CLOEXEC", 0)
    try:
        image_fd = os.open(image, flags)
    except OSError as error:
        raise ObservationError("overlay executable cannot be opened safely") from error
    try:
        image_stat = os.fstat(image_fd)
        _validate_regular_stat(image_stat, "overlay executable", private=False)
        if image_stat.st_size <= 0 or image_stat.st_size > MAX_IMAGE_BYTES:
            raise ObservationError("overlay executable exceeds the input cap")
        image_bytes = _read_fd(image_fd, image_stat.st_size)
        digest = hashlib.sha256(image_bytes).hexdigest()
        if digest != expected_image_sha256:
            raise ObservationError("overlay executable digest does not match the runner gate")
        return image_fd, image, _identity_from_stat(image_stat), image_bytes
    except BaseException:
        os.close(image_fd)
        raise


def _read_fd(fd: int, size: int) -> bytes:
    result = bytearray()
    offset = 0
    while offset < size:
        chunk_size = min(MAX_IO_CHUNK, size - offset)
        try:
            chunk = os.pread(fd, chunk_size, offset)
        except OSError as error:
            raise ObservationError("bounded file read failed") from error
        if not chunk:
            raise ObservationError("bounded file read was short")
        result.extend(chunk)
        offset += len(chunk)
    return bytes(result)


def _hash_fd(fd: int, size: int) -> str:
    digest = hashlib.sha256()
    offset = 0
    while offset < size:
        chunk_size = min(MAX_IO_CHUNK, size - offset)
        try:
            chunk = os.pread(fd, chunk_size, offset)
        except OSError as error:
            raise ObservationError("bounded file hash read failed") from error
        if not chunk:
            raise ObservationError("bounded file hash read was short")
        digest.update(chunk)
        offset += len(chunk)
    return digest.hexdigest()


def _revalidate_image(
    image_fd: int,
    image: Path,
    identity: FileIdentity,
    expected_digest: str,
) -> None:
    try:
        path_stat = os.stat(image, follow_symlinks=False)
        fd_stat = os.fstat(image_fd)
    except OSError as error:
        raise ObservationError("overlay executable identity cannot be revalidated") from error
    _validate_regular_stat(path_stat, "overlay executable", private=False)
    _validate_regular_stat(fd_stat, "overlay executable", private=False)
    if _identity_from_stat(path_stat) != identity or _identity_from_stat(fd_stat) != identity:
        raise ObservationError("overlay executable was replaced during capture")
    if _hash_fd(image_fd, identity.size) != expected_digest:
        raise ObservationError("overlay executable bytes changed during capture")


def _secure_open_new(directory_fd: int, name: str) -> int:
    if not name or Path(name).name != name or name in {".", ".."}:
        raise ObservationError("private artifact basename is invalid")
    flags = os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
    flags |= getattr(os, "O_CLOEXEC", 0)
    try:
        return os.open(name, flags, 0o600, dir_fd=directory_fd)
    except OSError as error:
        raise ObservationError("private artifact refused by safe create-new open") from error


def _write_fd(fd: int, payload: bytes) -> None:
    view = memoryview(payload)
    while view:
        try:
            written = os.write(fd, view)
        except OSError as error:
            raise ObservationError("private artifact write failed") from error
        if written <= 0 or written > len(view):
            raise ObservationError("private artifact short write")
        view = view[written:]


def _validate_output_fd(fd: int, payload: bytes, label: str) -> None:
    try:
        value = os.fstat(fd)
        actual = os.pread(fd, len(payload) + 1, 0)
    except OSError as error:
        raise ObservationError(f"{label} cannot be inspected") from error
    _validate_regular_stat(value, label, len(payload))
    if actual != payload:
        raise ObservationError(f"{label} changed after write")


def _rollback_outputs(handles: CaptureDirectories, names: list[str]) -> None:
    for name in reversed(names):
        try:
            os.unlink(name, dir_fd=handles.capture_fd)
        except FileNotFoundError:
            continue
        except OSError:
            continue
    try:
        handles.fsync()
    except ObservationError:
        pass


def _publish_transaction(
    handles: CaptureDirectories,
    artifact_name: str,
    artifact_payload: bytes,
    metadata_payload: bytes,
) -> dict[str, object]:
    created: list[str] = []
    artifact_fd = -1
    metadata_fd = -1
    try:
        handles.validate()
        artifact_fd = _secure_open_new(handles.capture_fd, artifact_name)
        created.append(artifact_name)
        _write_fd(artifact_fd, artifact_payload)
        os.fsync(artifact_fd)
        _validate_output_fd(artifact_fd, artifact_payload, "loaded-window artifact")
        handles.validate()
        os.close(artifact_fd)
        artifact_fd = -1

        metadata_fd = _secure_open_new(handles.capture_fd, "LoadedCodeWindow.json")
        created.append("LoadedCodeWindow.json")
        _write_fd(metadata_fd, metadata_payload)
        os.fsync(metadata_fd)
        _validate_output_fd(metadata_fd, metadata_payload, "loaded-window metadata")
        handles.validate()
        handles.fsync()
        os.close(metadata_fd)
        metadata_fd = -1
        return json.loads(metadata_payload.decode("utf-8"))
    except BaseException:
        if artifact_fd >= 0:
            try:
                os.close(artifact_fd)
            except OSError:
                pass
        if metadata_fd >= 0:
            try:
                os.close(metadata_fd)
            except OSError:
                pass
        _rollback_outputs(handles, created)
        raise


def capture_window(
    launcher_pid: int,
    overlay_root: str | Path,
    image_path: str | Path,
    expected_image_sha256: str,
    target_rva: int,
    window_size: int,
    private_root: str | Path,
    capture_directory: str | Path,
    metadata_file: str | Path,
    wait_seconds: float = 0.0,
    prefix_root: str | Path | None = None,
    launcher_uid: int | None = None,
    launcher_starttime: int | None = None,
) -> dict[str, object]:
    if target_rva <= 0 or target_rva > UINT32_MAX:
        raise ObservationError("target RVA is outside uint32")
    if window_size <= 0 or window_size > MAX_WINDOW_BYTES:
        raise ObservationError("window size exceeds the fixed capture cap")
    if (
        not isinstance(wait_seconds, (int, float))
        or not math.isfinite(wait_seconds)
        or wait_seconds < 0
        or wait_seconds > MAX_WAIT_SECONDS
    ):
        raise ObservationError("wait time exceeds the fixed capture bound")
    if (
        not isinstance(expected_image_sha256, str)
        or len(expected_image_sha256) != 64
        or any(character not in "0123456789abcdef" for character in expected_image_sha256)
    ):
        raise ObservationError("expected image digest is malformed")
    root_pidfd: int | None = None
    try:
        if launcher_uid is None or launcher_starttime is None:
            raise ObservationError("launcher identity expectation is required")
        root_identity, root_pidfd = _bind_launcher_identity(
            launcher_pid, launcher_uid, launcher_starttime
        )
        private, capture, metadata = verify_capture_root(
            private_root, capture_directory, metadata_file
        )
        overlay = canonical_path(overlay_root)
        if not overlay.is_dir():
            raise ObservationError("overlay root is not canonical")
        prefix = None if prefix_root is None else canonical_path(prefix_root)
        if prefix is not None and not prefix.is_dir():
            raise ObservationError("prefix root is not canonical")
        image_fd, image, image_identity, image_bytes = _open_verified_image(
            Path(image_path), overlay, expected_image_sha256
        )
    except BaseException:
        _close_pidfd_fd(root_pidfd)
        raise
    try:
        pe = parse_pe_image(image_bytes)
        if target_rva >= pe.image_size or window_size > pe.image_size - target_rva:
            raise ObservationError("target window is outside the PE image size")
        deadline = time.monotonic() + wait_seconds
        payload: bytes | None = None
        mapping: MapEntry | None = None
        while payload is None:
            candidate: ProcessCandidate | None = None
            try:
                candidate = _find_process_and_mapping(
                    descendants(launcher_pid, root_identity),
                    image,
                    target_rva,
                    window_size,
                    prefix,
                    image_identity,
                )
                _assert_process_identity(candidate)
                try:
                    mem_fd = os.open(
                        f"/proc/{candidate.identity.pid}/mem",
                        os.O_RDONLY | getattr(os, "O_CLOEXEC", 0),
                    )
                except OSError as error:
                    raise ObservationError(
                        "read-only process memory access is unavailable"
                    ) from error
                try:
                    _assert_process_identity(candidate)
                    target = candidate.base + target_rva
                    data = os.pread(mem_fd, window_size, target)
                    _assert_process_identity(candidate)
                except OSError as error:
                    raise ObservationError(
                        "read-only process memory read is unavailable"
                    ) from error
                finally:
                    os.close(mem_fd)
                if len(data) != window_size:
                    raise ObservationError("process memory returned a short window")
                _revalidate_image(image_fd, image, image_identity, expected_image_sha256)
                post_candidate = _find_process_and_mapping(
                    descendants(launcher_pid, root_identity),
                    image,
                    target_rva,
                    window_size,
                    prefix,
                    image_identity,
                )
                try:
                    _assert_process_identity(post_candidate)
                    if (
                        post_candidate.identity != candidate.identity
                        or post_candidate.base != candidate.base
                        or post_candidate.mapping != candidate.mapping
                    ):
                        raise ObservationError("process image mapping changed during capture")
                finally:
                    _close_pidfd(post_candidate)
                payload = data
                mapping = candidate.mapping
            except ObservationError:
                if time.monotonic() >= deadline:
                    raise
                time.sleep(0.1)
            finally:
                _close_pidfd(candidate)
        assert payload is not None and mapping is not None
        artifact_name = f"loaded-window-{target_rva:08X}.bin"
        metadata_value: dict[str, object] = {
            "target_rva": target_rva,
            "window_size": window_size,
            "window_sha256": hashlib.sha256(payload).hexdigest(),
            "mapping_classification": "verified-overlay-image-readable-executable",
            "mapping_permissions": mapping.perms,
            "process_candidates": 1,
            "artifact_name": artifact_name,
        }
        metadata_payload = json.dumps(
            metadata_value, sort_keys=True, separators=(",", ":")
        ).encode("utf-8")
        handles = open_capture_directories(private, capture, metadata)
        try:
            return _publish_transaction(
                handles, artifact_name, payload, metadata_payload
            )
        finally:
            handles.close()
    finally:
        try:
            os.close(image_fd)
        finally:
            _close_pidfd_fd(root_pidfd)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--launcher-pid", type=int, required=True)
    parser.add_argument("--overlay-root", type=Path, required=True)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--expected-image-sha256", required=True)
    parser.add_argument("--target-rva", type=lambda value: int(value, 0), required=True)
    parser.add_argument("--window-size", type=int, default=4096)
    parser.add_argument("--private-root", type=Path, required=True)
    parser.add_argument("--capture-directory", type=Path, required=True)
    parser.add_argument("--metadata-file", type=Path, required=True)
    parser.add_argument("--prefix-root", type=Path)
    parser.add_argument("--launcher-uid", type=int, required=True)
    parser.add_argument("--launcher-starttime", type=int, required=True)
    parser.add_argument("--wait-seconds", type=float, default=0.0)
    args = parser.parse_args(argv)
    try:
        result = capture_window(
            args.launcher_pid,
            args.overlay_root,
            args.image,
            args.expected_image_sha256,
            args.target_rva,
            args.window_size,
            args.private_root,
            args.capture_directory,
            args.metadata_file,
            args.wait_seconds,
            args.prefix_root,
            args.launcher_uid,
            args.launcher_starttime,
        )
    except (OSError, ObservationError, ValueError) as error:
        print(f"external loaded-window capture failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
