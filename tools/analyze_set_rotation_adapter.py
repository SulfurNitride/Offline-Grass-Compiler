#!/usr/bin/env python3
"""Authenticate and normalize the retained SetRotation leaf adapters.

The input is an ignored private log containing fixed 256-byte code windows.
Only bounded instruction semantics, hashes, and pointer-role classifications
are returned.  Raw bytes, private paths, and addresses are never printed.
This is an offline diagnostic boundary; it does not invoke a game or a native
runner and it does not authorize the rejected ABI hook.
"""

from __future__ import annotations

import argparse
import fcntl
import hashlib
import importlib.util
import json
import os
import pathlib
import re
import stat
import subprocess
import sys
import types
import selectors
import time
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
PRIVATE_ROOT = ROOT / "captures" / "private"
MAX_LOG_BYTES = 512 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_DECODER_OUTPUT = 1 * 1024 * 1024
ANALYZER_SHA256 = "a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25"
COLLISION_PROBE_SHA256 = "b6cc1bd2e0ae2eb6ff093f34f45bbb67d92d204850617015c5286fc51b35be35"
HISTORICAL_LOG_SHA256 = "cf772b3f140ce0ae7b45f0593ea5895c162b5972c8b96a239913599ac9101cea"
HISTORICAL_MANIFEST_SHA256 = "772b4db1ccbf7248a9ddf746cc7915af60dd5db8fbb233811ecc9a955a25fd01"
HISTORICAL_MANIFEST_NAMES = frozenset(
    {
        "GrassOracle.log",
        "Skyrim.ini",
        "SkyrimPrefs.ini",
        "GrassOracle.dll.source",
        "GrassOracle.dll.overlay",
        "versionlib-1-6-1170-0.bin.source-overlay",
    }
)
COMMONLIB_ROOT = ROOT / "research" / "upstream" / "commonlibsse-ng"
COMMONLIB_HEADER_SHA256 = {
    "hkpMotion.h": "af0e21f226d789e74972a957b513687203aad5350d065aeb86a985040c8c4132",
    "hkMotionState.h": "1745535fe76e240eea12ae7c42e43d367dae16718c2ad8a794ce307228934fe6",
    "hkTransform.h": "17b28407bdbdf9b9efef6816619f2d5563892d311a264829332370a96c7b99eb",
    "hkRotation.h": "a4c689d6a6d795af4a36f5939c5a8b4e8c082fcb982e77971b5815fba2e0b4ce",
    "hkMatrix3.h": "8b0c5e242622a7d84ffde4aa515440e144aca7291d53a546c2bfdcca6b915096",
}
COMMONLIB_HEADER_MAX_BYTES = 128 * 1024
STATIC_SPEC_SHA256 = "68247b2184b5456552536f0d9165554946123a88c6342360509cdfb811400954"
ADAPTERS = {
    "motion-set-rotation-entry": {
        "rva": 0x0B32870,
        "size": 15,
        "sha256": "bb1e504d0bb3013b4dbc5493786c3acae4e309c63ea08fc771f0c838bb441435",
        "boundary_offset": 15,
        "instructions": (
            (0, 3, "mov", "%rdx,%rax"),
            (3, 4, "lea", "0x20(%rcx),%rdx"),
            (7, 3, "mov", "%rax,%rcx"),
            (10, 5, "jmp", "tail-rva-0xbe65b0"),
        ),
        "tail_rva": 0x0BE65B0,
    },
    "motion-set-rotation-target": {
        "rva": 0x0BE65B0,
        "size": 18,
        "sha256": "6c84bed1cf8f62cf7005ee667e0c08cbec36c688c71bc4766e1ee47d13401b78",
        "boundary_offset": 18,
        "instructions": (
            (0, 3, "mov", "%rcx,%rax"),
            (3, 3, "mov", "%rdx,%r8"),
            (6, 4, "lea", "0x30(%rdx),%rcx"),
            (10, 3, "mov", "%rax,%rdx"),
            (13, 5, "jmp", "tail-rva-0xbe65d0"),
        ),
        "tail_rva": 0x0BE65D0,
    },
}
WINDOW_LABELS = {
    "motion-set-rotation-entry": "SetRotation",
    "motion-set-rotation-target": "SetRotation target",
}
WINDOW_LINE = re.compile(
    rb"Private motion (SetRotation|SetRotation target) \+0x([0-9A-F]{3}): ([0-9A-F]{32})$"
)


class AdapterRefusal(ValueError):
    """The private adapter evidence cannot support attribution."""


def _identity(info: os.stat_result) -> tuple[int, int, int, int]:
    return (info.st_dev, info.st_ino, info.st_size, stat.S_IMODE(info.st_mode))


def _directory_identity(info: os.stat_result) -> tuple[int, int, int]:
    return (info.st_dev, info.st_ino, stat.S_IMODE(info.st_mode))


def _check_owner_regular(info: os.stat_result, maximum: int, label: str) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
        or info.st_size < 1
        or info.st_size > maximum
    ):
        raise AdapterRefusal(f"{label}-file-refused")


def _check_owner_directory(info: os.stat_result, label: str) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise AdapterRefusal(f"{label}-directory-refused")


def _open_root_directory_chain(components: tuple[str, ...], label: str) -> list[tuple[int, os.stat_result]]:
    """Open a repository-relative directory chain without following links."""

    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    held: list[tuple[int, os.stat_result]] = []
    try:
        parent = os.open(ROOT, flags)
        root_info = os.fstat(parent)
        held.append((parent, root_info))
        _check_owner_directory(root_info, f"{label}-root")
        for component in components:
            if not re.fullmatch(r"[A-Za-z0-9_.-]+", component):
                raise AdapterRefusal(f"{label}-component-refused")
            child = os.open(component, flags, dir_fd=parent)
            child_info = os.fstat(child)
            held.append((child, child_info))
            _check_owner_directory(child_info, f"{label}-directory")
            parent = child
        return held
    except Exception:
        for held_fd, _ in reversed(held):
            try:
                os.close(held_fd)
            except OSError:
                pass
        raise


def _revalidate_directories(held: list[tuple[int, os.stat_result]], label: str) -> None:
    for held_fd, held_info in held:
        current = os.fstat(held_fd)
        _check_owner_directory(current, label)
        if _directory_identity(held_info) != _directory_identity(current):
            raise AdapterRefusal(f"{label}-changed")


def _read_held_file(fd: int, info: os.stat_result, maximum: int, label: str) -> bytes:
    _check_owner_regular(info, maximum, label)
    payload = bytearray()
    while len(payload) < info.st_size:
        chunk = os.read(fd, min(64 * 1024, info.st_size - len(payload)))
        if not chunk:
            raise AdapterRefusal(f"{label}-short")
        payload.extend(chunk)
    if os.read(fd, 1):
        raise AdapterRefusal(f"{label}-grew")
    return bytes(payload)


def _verify_historical_manifest(parent: int) -> None:
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    fd = -1
    try:
        parent_before = os.fstat(parent)
        _check_owner_directory(parent_before, "historical-manifest-parent")
        fd = os.open("SHA256SUMS", flags, dir_fd=parent)
        before = os.fstat(fd)
        payload = _read_held_file(fd, before, 16 * 1024, "historical-manifest")
        after = os.fstat(fd)
        if _identity(before) != _identity(after):
            raise AdapterRefusal("historical-manifest-identity-changed")
        entry = os.stat("SHA256SUMS", dir_fd=parent, follow_symlinks=False)
        if _identity(entry) != _identity(before):
            raise AdapterRefusal("historical-manifest-entry-changed")
        if hashlib.sha256(payload).hexdigest() != HISTORICAL_MANIFEST_SHA256:
            raise AdapterRefusal("historical-manifest-hash-mismatch")
        try:
            lines = payload.decode("ascii").splitlines()
        except UnicodeDecodeError as error:
            raise AdapterRefusal("historical-manifest-encoding-refused") from error
        entries: dict[str, str] = {}
        for line in lines:
            parts = line.split("  ", 1)
            if len(parts) != 2 or not re.fullmatch(r"[0-9a-f]{64}", parts[0]):
                raise AdapterRefusal("historical-manifest-grammar-refused")
            name = pathlib.PurePosixPath(parts[1]).name
            if name in entries:
                raise AdapterRefusal("historical-manifest-duplicate")
            entries[name] = parts[0]
        if set(entries) != HISTORICAL_MANIFEST_NAMES:
            raise AdapterRefusal("historical-manifest-entry-set-refused")
        if entries.get("GrassOracle.log") != HISTORICAL_LOG_SHA256:
            raise AdapterRefusal("historical-log-manifest-binding-refused")
        parent_after = os.fstat(parent)
        _check_owner_directory(parent_after, "historical-manifest-parent")
        if _directory_identity(parent_before) != _directory_identity(parent_after):
            raise AdapterRefusal("historical-manifest-parent-changed")
    except OSError as error:
        raise AdapterRefusal("historical-manifest-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)


def _read_commonlib_header(name: str) -> bytes:
    expected = COMMONLIB_HEADER_SHA256.get(name)
    if expected is None or not re.fullmatch(r"[A-Za-z0-9]+\.h", name):
        raise AdapterRefusal("commonlib-header-name-refused")
    file_flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    held_dirs: list[tuple[int, os.stat_result]] = []
    fd = -1
    try:
        commonlib_relative = tuple(COMMONLIB_ROOT.relative_to(ROOT).parts) + ("include", "RE", "H")
        held_dirs = _open_root_directory_chain(commonlib_relative, "commonlib")
        parent = held_dirs[-1][0]
        fd = os.open(name, file_flags, dir_fd=parent)
        before = os.fstat(fd)
        payload = _read_held_file(fd, before, COMMONLIB_HEADER_MAX_BYTES, "commonlib-header")
        after = os.fstat(fd)
        if _identity(before) != _identity(after):
            raise AdapterRefusal("commonlib-header-identity-changed")
        entry = os.stat(name, dir_fd=parent, follow_symlinks=False)
        if _identity(entry) != _identity(before):
            raise AdapterRefusal("commonlib-header-entry-changed")
        _revalidate_directories(held_dirs, "commonlib-directory")
        if hashlib.sha256(payload).hexdigest() != expected:
            raise AdapterRefusal("commonlib-header-hash-mismatch")
        return payload
    except OSError as error:
        raise AdapterRefusal("commonlib-header-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        for held_fd, _ in reversed(held_dirs):
            try:
                os.close(held_fd)
            except OSError:
                pass


def _read_tool_file(name: str, expected: str) -> bytes:
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", name):
        raise AdapterRefusal("tool-file-name-refused")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    held_dirs: list[tuple[int, os.stat_result]] = []
    fd = -1
    try:
        held_dirs = _open_root_directory_chain(("tools",), "tool")
        parent = held_dirs[-1][0]
        parent_info = held_dirs[-1][1]
        fd = os.open(name, flags, dir_fd=parent)
        before = os.fstat(fd)
        payload = _read_held_file(fd, before, MAX_SOURCE_BYTES, "tool-source")
        after = os.fstat(fd)
        if _identity(before) != _identity(after):
            raise AdapterRefusal("tool-source-identity-changed")
        _revalidate_directories(held_dirs, "tool-parent")
        entry = os.stat(name, dir_fd=parent, follow_symlinks=False)
        if _identity(entry) != _identity(before):
            raise AdapterRefusal("tool-source-entry-changed")
        _revalidate_directories(held_dirs, "tool-parent")
        if hashlib.sha256(payload).hexdigest() != expected:
            raise AdapterRefusal("tool-source-hash-mismatch")
        return payload
    except OSError as error:
        raise AdapterRefusal("tool-source-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        for held_fd, _ in reversed(held_dirs):
            try:
                os.close(held_fd)
            except OSError:
                pass


def _load_static_spec() -> dict[str, object]:
    payload = _read_tool_file("set_rotation_static_ir_spec.json", STATIC_SPEC_SHA256)
    try:
        spec = json.loads(payload.decode("ascii"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise AdapterRefusal("static-spec-parse-refused") from error
    if not isinstance(spec, dict):
        raise AdapterRefusal("static-spec-shape-refused")
    return spec


def _commonlib_layout() -> dict[str, object]:
    headers = {name: _read_commonlib_header(name) for name in COMMONLIB_HEADER_SHA256}
    text = {name: payload.decode("ascii") for name, payload in headers.items()}
    field_patterns = {
        "motion_state": ("hkpMotion.h", r"hkMotionState\s+motionState;\s*//\s*([0-9A-F]+)", 0x20),
        "transform": ("hkMotionState.h", r"hkTransform\s+transform;\s*//\s*([0-9A-F]+)", 0),
        "rotation": ("hkTransform.h", r"hkRotation\s+rotation;\s*//\s*([0-9A-F]+)", 0),
        "col0": ("hkMatrix3.h", r"hkVector4\s+col0;\s*//\s*([0-9A-F]+)", 0),
        "col1": ("hkMatrix3.h", r"hkVector4\s+col1;\s*//\s*([0-9A-F]+)", 0x10),
        "col2": ("hkMatrix3.h", r"hkVector4\s+col2;\s*//\s*([0-9A-F]+)", 0x20),
    }
    fields: dict[str, int] = {}
    for field, (header, pattern, expected) in field_patterns.items():
        matches = re.findall(pattern, text[header])
        if len(matches) != 1 or int(matches[0], 16) != expected:
            raise AdapterRefusal("commonlib-layout-field-refused")
        fields[field] = int(matches[0], 16)
    for header, pattern, expected in (
        ("hkpMotion.h", r"static_assert\(sizeof\(hkpMotion\) == 0x([0-9A-F]+)\)", 0x140),
        ("hkMotionState.h", r"static_assert\(sizeof\(hkMotionState\) == 0x([0-9A-F]+)\)", 0xB0),
        ("hkTransform.h", r"static_assert\(sizeof\(hkTransform\) == 0x([0-9A-F]+)\)", 0x40),
        ("hkRotation.h", r"static_assert\(sizeof\(hkRotation\) == 0x([0-9A-F]+)\)", 0x30),
        ("hkMatrix3.h", r"static_assert\(sizeof\(hkMatrix3\) == 0x([0-9A-F]+)\)", 0x30),
    ):
        matches = re.findall(pattern, text[header])
        if len(matches) != 1 or int(matches[0], 16) != expected:
            raise AdapterRefusal("commonlib-layout-size-refused")
    return {
        "headers": {
            name: {"sha256": COMMONLIB_HEADER_SHA256[name], "size": len(headers[name])}
            for name in sorted(headers)
        },
        "field_offsets": fields,
        "motion_transform_chain": [fields["motion_state"], fields["transform"], fields["rotation"]],
        "rotation_column_offsets": [fields["col0"], fields["col1"], fields["col2"]],
    }


def _open_private_log(path: pathlib.Path) -> bytes:
    if not path.is_absolute():
        path = ROOT / path
    candidate = pathlib.Path(os.path.abspath(os.fspath(path)))
    base = pathlib.Path(os.path.abspath(os.fspath(PRIVATE_ROOT)))
    try:
        relative = candidate.relative_to(base)
    except ValueError as error:
        raise AdapterRefusal("private-log-path-refused") from error
    if any(part in {"", ".", ".."} for part in relative.parts):
        raise AdapterRefusal("private-log-path-refused")
    file_flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    fd = -1
    parent = -1
    held_dirs: list[tuple[int, os.stat_result]] = []
    try:
        private_relative = tuple(PRIVATE_ROOT.relative_to(ROOT).parts)
        held_dirs = _open_root_directory_chain(private_relative, "private-log")
        parent = held_dirs[-1][0]
        for component in relative.parts[:-1]:
            directory_flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
            next_fd = os.open(component, directory_flags, dir_fd=parent)
            parent = next_fd
            component_info = os.fstat(parent)
            held_dirs.append((parent, component_info))
            _check_owner_directory(component_info, "private-log-directory")
        if relative.parts[-1] != "GrassOracle.log":
            raise AdapterRefusal("private-log-name-refused")
        fd = os.open(relative.parts[-1], file_flags, dir_fd=parent)
        before = os.fstat(fd)
        payload = _read_held_file(fd, before, MAX_LOG_BYTES, "private-log")
        after = os.fstat(fd)
        if _identity(before) != _identity(after):
            raise AdapterRefusal("private-log-identity-changed")
        entry = os.stat(relative.parts[-1], dir_fd=parent, follow_symlinks=False)
        if _identity(entry) != _identity(before):
            raise AdapterRefusal("private-log-entry-changed")
        _check_owner_directory(os.fstat(parent), "private-log-directory")
        for held_fd, held_info in held_dirs:
            current = os.fstat(held_fd)
            _check_owner_directory(current, "private-log-directory")
            if _directory_identity(held_info) != _directory_identity(current):
                raise AdapterRefusal("private-log-directory-changed")
        if hashlib.sha256(payload).hexdigest() != HISTORICAL_LOG_SHA256:
            raise AdapterRefusal("historical-log-hash-mismatch")
        _verify_historical_manifest(parent)
        return payload
    except OSError as error:
        raise AdapterRefusal("private-log-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent >= 0:
            for held_fd, _ in reversed(held_dirs):
                try:
                    os.close(held_fd)
                except OSError:
                    pass


def _read_project_source(path: pathlib.Path, expected: str, label: str) -> bytes:
    if not path.is_absolute() or path.parent != ROOT / "src":
        raise AdapterRefusal(f"{label}-source-path-refused")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    held_dirs: list[tuple[int, os.stat_result]] = []
    fd = -1
    try:
        held_dirs = _open_root_directory_chain(("src",), f"{label}-source")
        parent = held_dirs[-1][0]
        fd = os.open(path.name, flags, dir_fd=parent)
        before = os.fstat(fd)
        _check_owner_regular(before, MAX_SOURCE_BYTES, label)
        payload = bytearray()
        while len(payload) < before.st_size:
            chunk = os.read(fd, min(64 * 1024, before.st_size - len(payload)))
            if not chunk:
                raise AdapterRefusal(f"{label}-source-short")
            payload.extend(chunk)
        after = os.fstat(fd)
        if _identity(before) != _identity(after):
            raise AdapterRefusal(f"{label}-source-identity-changed")
        _revalidate_directories(held_dirs, f"{label}-source-parent")
        entry = os.stat(path.name, dir_fd=parent, follow_symlinks=False)
        if _identity(entry) != _identity(before):
            raise AdapterRefusal(f"{label}-source-entry-changed")
        _revalidate_directories(held_dirs, f"{label}-source-parent")
        if hashlib.sha256(payload).hexdigest() != expected:
            raise AdapterRefusal(f"{label}-source-hash-mismatch")
        return bytes(payload)
    except OSError as error:
        raise AdapterRefusal(f"{label}-source-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        for held_fd, _ in reversed(held_dirs):
            try:
                os.close(held_fd)
            except OSError:
                pass


def _load_decoder() -> types.ModuleType:
    path = ROOT / "tools" / "analyze_loaded_window.py"
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    held_dirs: list[tuple[int, os.stat_result]] = []
    fd = -1
    try:
        held_dirs = _open_root_directory_chain(("tools",), "decoder-source")
        parent = held_dirs[-1][0]
        fd = os.open(path.name, flags, dir_fd=parent)
        info = os.fstat(fd)
        _check_owner_regular(info, MAX_SOURCE_BYTES, "decoder")
        source = bytearray()
        while len(source) < info.st_size:
            chunk = os.read(fd, min(64 * 1024, info.st_size - len(source)))
            if not chunk:
                raise AdapterRefusal("decoder-source-short")
            source.extend(chunk)
        if os.read(fd, 1):
            raise AdapterRefusal("decoder-source-grew")
        source = bytes(source)
        after = os.fstat(fd)
        if _identity(after) != _identity(info):
            raise AdapterRefusal("decoder-source-identity-changed")
        _revalidate_directories(held_dirs, "decoder-source-parent")
        entry = os.stat(path.name, dir_fd=parent, follow_symlinks=False)
        if _identity(entry) != _identity(info):
            raise AdapterRefusal("decoder-source-entry-changed")
        _revalidate_directories(held_dirs, "decoder-source-parent")
        if len(source) != info.st_size or hashlib.sha256(source).hexdigest() != ANALYZER_SHA256:
            raise AdapterRefusal("decoder-source-hash-mismatch")
    except OSError as error:
        raise AdapterRefusal("decoder-source-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        for held_fd, _ in reversed(held_dirs):
            try:
                os.close(held_fd)
            except OSError:
                pass
    module = types.ModuleType("authenticated_adapter_decoder")
    try:
        exec(compile(source, str(path), "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        raise AdapterRefusal("decoder-source-compile-refused") from error
    return module


def _parse_window_lines(payload: bytes) -> dict[str, bytes]:
    if len(payload) > MAX_LOG_BYTES:
        raise AdapterRefusal("private-log-oversize")
    try:
        lines = payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        raise AdapterRefusal("private-log-encoding-refused") from error
    found: dict[str, dict[int, bytes]] = {key: {} for key in WINDOW_LABELS}
    for line in lines:
        if "Private motion " not in line:
            continue
        match = WINDOW_LINE.search(line.encode("ascii"))
        if match is None:
            raise AdapterRefusal("private-window-line-refused")
        label = match.group(1).decode("ascii")
        role = next(role for role, value in WINDOW_LABELS.items() if value == label)
        offset = int(match.group(2), 16)
        if offset in found[role]:
            raise AdapterRefusal("private-window-duplicate-offset")
        found[role][offset] = bytes.fromhex(match.group(3).decode("ascii"))
    windows: dict[str, bytes] = {}
    expected_offsets = set(range(0, 256, 16))
    for role, parts in found.items():
        if set(parts) != expected_offsets:
            raise AdapterRefusal("private-window-incomplete")
        windows[role] = b"".join(parts[offset] for offset in sorted(parts))
    return windows


def _decode_adapter(decoder: types.ModuleType, data: bytes, role: str) -> dict[str, object]:
    spec = ADAPTERS[role]
    size = int(spec["size"])
    if hashlib.sha256(data[:size]).hexdigest() != spec["sha256"]:
        raise AdapterRefusal(f"{role}-hash-mismatch")
    if data[int(spec["boundary_offset"])] != 0xCC:
        raise AdapterRefusal(f"{role}-int3-boundary-refused")
    if not hasattr(os, "memfd_create"):
        raise AdapterRefusal("adapter-decoder-sealed-fd-unavailable")
    fd = -1
    process = None
    output_pipe = None
    error_pipe = None
    selector = None
    try:
        flags = getattr(os, "MFD_CLOEXEC", 0) | getattr(os, "MFD_ALLOW_SEALING", 0)
        fd = os.memfd_create("ogc-adapter-window", flags)
        written = 0
        while written < len(data):
            count = os.write(fd, data[written:])
            if count <= 0:
                raise AdapterRefusal("adapter-decoder-write-refused")
            written += count
        os.fsync(fd)
        os.lseek(fd, 0, os.SEEK_SET)
        seals = (
            getattr(fcntl, "F_SEAL_WRITE", 0x0008)
            | getattr(fcntl, "F_SEAL_SHRINK", 0x0002)
            | getattr(fcntl, "F_SEAL_GROW", 0x0004)
            | getattr(fcntl, "F_SEAL_SEAL", 0x0001)
        )
        fcntl.fcntl(fd, fcntl.F_ADD_SEALS, seals)
        before = os.fstat(fd)
        if before.st_size != len(data) or not stat.S_ISREG(before.st_mode):
            raise AdapterRefusal("adapter-decoder-fd-identity-refused")
        process = subprocess.Popen(
            [
                "objdump", "-D", "-b", "binary", "-m", "i386:x86-64",
                f"--adjust-vma={int(spec['rva']):#x}", f"/proc/self/fd/{fd}",
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            close_fds=True,
            pass_fds=(fd,),
        )
        selector = selectors.DefaultSelector()
        assert process.stdout is not None and process.stderr is not None
        output_pipe = process.stdout
        error_pipe = process.stderr
        selector.register(process.stdout, selectors.EVENT_READ, "stdout")
        selector.register(process.stderr, selectors.EVENT_READ, "stderr")
        streams: dict[str, bytearray] = {"stdout": bytearray(), "stderr": bytearray()}
        deadline = time.monotonic() + 10.0
        while selector.get_map():
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                process.kill()
                process.wait()
                raise AdapterRefusal("adapter-decoder-timeout")
            events = selector.select(remaining)
            if not events:
                continue
            for key, _ in events:
                chunk = os.read(key.fileobj.fileno(), 64 * 1024)
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                streams[key.data].extend(chunk)
                if sum(len(item) for item in streams.values()) > MAX_DECODER_OUTPUT:
                    process.kill()
                    process.wait()
                    raise AdapterRefusal("adapter-decoder-output-oversize")
        returncode = process.wait()
        after = os.fstat(fd)
        if (before.st_dev, before.st_ino, before.st_size) != (after.st_dev, after.st_ino, after.st_size):
            raise AdapterRefusal("adapter-decoder-fd-mutated")
        if returncode != 0:
            raise AdapterRefusal("adapter-decoder-refused")
        try:
            listing = bytes(streams["stdout"]).decode("ascii")
        except UnicodeDecodeError as error:
            raise AdapterRefusal("adapter-decoder-output-encoding-refused") from error
        instructions = decoder.parse_objdump_listing(listing, int(spec["rva"]), size)
    except AdapterRefusal:
        raise
    except (OSError, subprocess.SubprocessError, ValueError) as error:
        raise AdapterRefusal(f"{role}-decode-refused") from error
    finally:
        if process is not None and process.poll() is None:
            process.kill()
            process.wait()
        if output_pipe is not None:
            output_pipe.close()
        if error_pipe is not None:
            error_pipe.close()
        if selector is not None:
            selector.close()
        if fd >= 0:
            os.close(fd)
    normalized: list[list[object]] = []
    total = 0
    for item in instructions:
        rva = int(item["rva"])
        mnemonic = str(item["mnemonic"])
        operands = str(item["operands"])
        if mnemonic in {"jmp", "jmpq"}:
            try:
                destination = int(operands.split()[0], 0)
            except (IndexError, ValueError) as error:
                raise AdapterRefusal(f"{role}-tail-target-refused") from error
            operands = f"tail-rva-0x{destination:x}"
        size_item = int(item["size"])
        normalized.append([rva - int(spec["rva"]), size_item, mnemonic, operands])
        total += size_item
    if total != size or tuple(tuple(item) for item in normalized) != tuple(spec["instructions"]):
        raise AdapterRefusal(f"{role}-instruction-contract-refused")
    return {
        "rva": int(spec["rva"]),
        "size": size,
        "sha256": spec["sha256"],
        "instructions": normalized,
        "tail_rva": int(spec["tail_rva"]),
        "semantic_sha256": hashlib.sha256(
            json.dumps(normalized, separators=(",", ":")).encode("ascii")
        ).hexdigest(),
    }


def _register_name(token: str) -> str:
    if not re.fullmatch(r"%r(?:a|b|c|d|s|8|9|1[0-5])(?:x|i|p|l)?", token):
        raise AdapterRefusal("adapter-register-refused")
    return token[1:]


def _format_expression(expression: tuple[object, ...]) -> str:
    if expression[0] == "argument":
        return {"motion": "hkpMotion*", "quaternion": "caller-quaternion-address"}[str(expression[1])]
    if expression[0] == "unknown":
        return "unknown"
    if expression[0] == "add":
        return f"{_format_expression(expression[1])}+0x{int(expression[2]):x}"
    raise AdapterRefusal("adapter-expression-refused")


def _execute_adapter(
    instructions: list[list[object]],
    initial: dict[str, tuple[object, ...]],
    expected_tail: int,
) -> dict[str, object]:
    registers = dict(initial)
    tail: int | None = None
    for item in instructions:
        if len(item) != 4:
            raise AdapterRefusal("adapter-instruction-shape-refused")
        mnemonic = str(item[2])
        operands = str(item[3])
        if mnemonic == "mov":
            parts = operands.split(",")
            if len(parts) != 2:
                raise AdapterRefusal("adapter-mov-shape-refused")
            source = _register_name(parts[0])
            destination = _register_name(parts[1])
            if source not in registers:
                raise AdapterRefusal("adapter-register-source-unbound")
            registers[destination] = registers[source]
        elif mnemonic == "lea":
            match = re.fullmatch(r"0x([0-9a-f]+)\(%([a-z0-9]+)\),%([a-z0-9]+)", operands)
            if match is None:
                raise AdapterRefusal("adapter-lea-shape-refused")
            offset = int(match.group(1), 16)
            source = _register_name("%" + match.group(2))
            destination = _register_name("%" + match.group(3))
            if source not in registers:
                raise AdapterRefusal("adapter-register-source-unbound")
            registers[destination] = ("add", registers[source], offset)
        elif mnemonic in {"jmp", "jmpq"} and operands.startswith("tail-rva-0x"):
            tail = int(operands.removeprefix("tail-rva-0x"), 16)
        else:
            raise AdapterRefusal("adapter-symbolic-instruction-refused")
    if tail != expected_tail:
        raise AdapterRefusal("adapter-tail-target-refused")
    return {
        "registers": {
            key.upper(): _format_expression(value)
            for key, value in sorted(registers.items())
            if key in {"rcx", "rdx", "rax", "r8", "rbx"}
        },
        "tail_rva": tail,
        "expressions": registers,
    }


def _caller_helper_contract(spec: dict[str, object]) -> tuple[list[list[object]], list[int]]:
    caller = spec.get("caller")
    helper = spec.get("helper")
    if not isinstance(caller, dict) or not isinstance(helper, dict):
        raise AdapterRefusal("static-spec-caller-helper-refused")
    instructions = caller.get("instructions")
    helper_instructions = helper.get("instructions")
    if not isinstance(instructions, list) or not isinstance(helper_instructions, list):
        raise AdapterRefusal("static-spec-instruction-refused")
    prefix = []
    for item in instructions:
        if not isinstance(item, list) or len(item) != 4 or item[0] not in {13, 24, 46}:
            continue
        prefix.append(item)
    if prefix != [
        [13, 3, "mov", "%rcx,%rbx"],
        [24, 3, "mov", "%r8,%rcx"],
        [46, 5, "call", "helper-rva-0xa89b70"],
    ]:
        raise AdapterRefusal("static-spec-call-prefix-refused")
    stores: list[int] = []
    for item in helper_instructions:
        if not isinstance(item, list) or len(item) != 4:
            continue
        if item[2] != "movaps" or not isinstance(item[3], str):
            continue
        match = re.fullmatch(r"%xmm[17],(?:\(\%rcx\)|0x([0-9a-f]+)\(%rcx\))", item[3])
        if match is None:
            continue
        stores.append(int(match.group(1), 16) if match.group(1) else 0)
    if stores != [0, 16, 32]:
        raise AdapterRefusal("static-spec-helper-store-refused")
    return prefix, stores


def _source_contract() -> dict[str, object]:
    source = _read_project_source(ROOT / "src" / "CollisionProbe.cpp", COLLISION_PROBE_SHA256, "collision-probe")
    required = (
        b"using NativeSetRotation = void (*)",
        b"setRotation(mutableMotion, rotation);",
        b"const auto& motionTransform =",
        b"nativeRigid->motion.motionState.transform",
        b"std::addressof(experimentInput)",
        b"motionTransform.rotation.col0",
        b"motionTransform.rotation.col1",
        b"motionTransform.rotation.col2",
    )
    if any(pattern not in source for pattern in required):
        raise AdapterRefusal("collision-probe-call-contract-refused")
    return {
        "source_sha256": COLLISION_PROBE_SHA256,
        "call_signature": "hkpMotion-pointer-plus-hkQuaternion-reference",
        "input_role": "caller-local-experiment-quaternion-address",
        "motion_role": "validated-hkpMotion-from-rigid-body",
        "capture_role": "motion-state-transform-rotation-columns",
    }


def _symbolic_attribution(
    entry: dict[str, object],
    target: dict[str, object],
    layout: dict[str, object],
    caller_prefix: list[list[object]],
    helper_store_offsets: list[int],
) -> dict[str, object]:
    if entry["tail_rva"] != target["rva"]:
        raise AdapterRefusal("adapter-tail-join-refused")
    initial = {
        "rcx": ("argument", "motion"),
        "rdx": ("argument", "quaternion"),
        "rax": ("unknown", "rax"),
        "r8": ("unknown", "r8"),
    }
    entry_flow = _execute_adapter(entry["instructions"], initial, int(target["rva"]))
    target_flow = _execute_adapter(
        target["instructions"], entry_flow["expressions"], int(target["tail_rva"])
    )
    registers = dict(target_flow["expressions"])
    for item in caller_prefix:
        mnemonic = str(item[2])
        operands = str(item[3])
        if mnemonic == "mov":
            source, destination = operands.split(",")
            source_name = _register_name(source)
            destination_name = _register_name(destination)
            if source_name not in registers:
                raise AdapterRefusal("caller-register-source-unbound")
            registers[destination_name] = registers[source_name]
        elif mnemonic == "call" and operands == "helper-rva-0xa89b70":
            break
        else:
            raise AdapterRefusal("caller-symbolic-prefix-refused")
    helper_destination = registers.get("rcx")
    helper_source = registers.get("rdx")
    if helper_destination is None or helper_source is None:
        raise AdapterRefusal("helper-call-registers-unbound")
    fields = layout.get("field_offsets")
    if not isinstance(fields, dict):
        raise AdapterRefusal("commonlib-layout-result-refused")
    motion_state_offset = int(fields["motion_state"])
    transform_offset = int(fields["transform"])
    rotation_offset = int(fields["rotation"])
    chain_offset = motion_state_offset + transform_offset + rotation_offset
    if helper_destination != ("add", ("argument", "motion"), motion_state_offset):
        raise AdapterRefusal("helper-destination-layout-join-refused")
    if chain_offset != motion_state_offset or helper_store_offsets != [0, 16, 32]:
        raise AdapterRefusal("helper-store-layout-join-refused")
    return {
        "external_entry": {
            "RCX": "hkpMotion*",
            "RDX": "caller-quaternion-address",
        },
        "adapter_entry_register_flow": entry_flow["registers"],
        "target_adapter_register_flow": target_flow["registers"],
        "implementation_entry": {
            key.upper(): _format_expression(value)
            for key, value in sorted(target_flow["expressions"].items())
            if key in {"rcx", "rdx", "r8"}
        },
        "helper_call_register_flow": {
            "RCX": _format_expression(helper_destination),
            "RDX": _format_expression(helper_source),
        },
        "layout_binding": {
            "motion_state_offset": motion_state_offset,
            "transform_offset": transform_offset,
            "rotation_offset": rotation_offset,
            "rotation_column_offsets": list(layout["rotation_column_offsets"]),
            "helper_store_offsets": helper_store_offsets,
            "chain_offset": chain_offset,
        },
        "helper_store_attribution": "motion-state-transform-rotation-columns",
        "external_output_attribution": "layout-and-source-bound-controlled-path",
        "source_destination_nonalias": "source-local-stack-vs-motion-object-role-distinct-inference",
        "general_engine_semantics": "unknown",
    }


def analyze_adapter_bytes(payload: bytes) -> dict[str, object]:
    windows = _parse_window_lines(payload)
    decoder = _load_decoder()
    entry = _decode_adapter(decoder, windows["motion-set-rotation-entry"], "motion-set-rotation-entry")
    target = _decode_adapter(decoder, windows["motion-set-rotation-target"], "motion-set-rotation-target")
    layout = _commonlib_layout()
    static_spec = _load_static_spec()
    caller_prefix, helper_store_offsets = _caller_helper_contract(static_spec)
    source = _source_contract()
    attribution = _symbolic_attribution(
        entry, target, layout, caller_prefix, helper_store_offsets
    )
    result: dict[str, object] = {
        "schema": 1,
        "event": "set-rotation-adapter-attribution",
        "status": "adapter-attribution-closed-controlled-path",
        "decoder_sha256": ANALYZER_SHA256,
        "commonlib_layout": layout,
        "static_spec_sha256": STATIC_SPEC_SHA256,
        "entry_adapter": entry,
        "target_adapter": target,
        "source_contract": source,
        "attribution": attribution,
        "evaluator_admissible": False,
    }
    encoded = json.dumps(result, sort_keys=True, separators=(",", ":")).encode("ascii")
    if len(encoded) > 16 * 1024:
        raise AdapterRefusal("adapter-result-too-large")
    return result


def analyze_adapter_log(path: pathlib.Path) -> dict[str, object]:
    payload = _open_private_log(path)
    result = analyze_adapter_bytes(payload)
    result["log_sha256"] = hashlib.sha256(payload).hexdigest()
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("window_log", type=pathlib.Path)
    args = parser.parse_args(argv)
    try:
        result = analyze_adapter_log(args.window_log)
    except (AdapterRefusal, OSError, ValueError, KeyError, TypeError):
        print("adapter analysis refused: bounded-validation-failure", file=sys.stderr)
        return 2
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
