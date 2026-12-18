#!/usr/bin/env python3
"""Authenticate and summarize the bounded TES::GetLandTexture code window.

This is an offline, static-only boundary.  It reads one explicitly supplied
Skyrim image and one explicitly supplied Address Library file, but emits no
source path, executable bytes, Address Library records, pointer, or raw
disassembly.  The current reviewed image contains an undecodable target
window; therefore the canonical result is structural-only and refuses any
selector/evaluator claim.
"""

from __future__ import annotations

import argparse
import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import re
import selectors
import stat
import struct
import subprocess
import sys
import time
from typing import Any

try:
    import addresslib_lookup
    import analyze_loaded_window
    import check_pe_runtime_functions
except ModuleNotFoundError:  # pragma: no cover - used by direct path execution
    import importlib.util

    def _load(name: str) -> Any:
        path = Path(__file__).with_name(f"{name}.py")
        spec = importlib.util.spec_from_file_location(name, path)
        if spec is None or spec.loader is None:
            raise RuntimeError(f"{name} source unavailable")
        module = importlib.util.module_from_spec(spec)
        sys.modules[name] = module
        try:
            spec.loader.exec_module(module)
        except BaseException:
            sys.modules.pop(name, None)
            raise
        return module

    addresslib_lookup = _load("addresslib_lookup")
    analyze_loaded_window = _load("analyze_loaded_window")
    check_pe_runtime_functions = _load("check_pe_runtime_functions")


ROOT = Path(__file__).resolve().parents[1]
SCHEMA = 1
EVENT = "tes-get-land-texture-static-ir"
RUNTIME = "1.6.1170.0"
MAX_IMAGE_BYTES = 64 * 1024 * 1024
MAX_ADDRESS_LIBRARY_BYTES = 8 * 1024 * 1024
MAX_RESULT_BYTES = 32 * 1024
MAX_DISASSEMBLY_BYTES = 1 * 1024 * 1024
MAX_DECODER_STDERR_BYTES = 1 * 1024 * 1024
DECODER_TIMEOUT_SECONDS = 10.0
DECODER_PATH = Path("/usr/bin/objdump")
DECODER_SIZE = 469_808
DECODER_SHA256 = "b947cc7fae5e951ca6009bbc72889a35d2af7a832416de0489c607c7598472b2"
DECODER_UID = 0
TARGET_RVA = 0x1A0450
ADJACENT_RVA = 0x1A05C0
TARGET_END_RVA = 0x1A05AD
TARGET_SIZE = TARGET_END_RVA - TARGET_RVA
TARGET_FORM_ID = 13348
ADJACENT_FORM_ID = 13349
IMAGE_SIZE = 37_157_144
IMAGE_SHA256 = "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
ADDRESS_LIBRARY_SIZE = 795_129
ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
TARGET_SHA256 = "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e"
COMMONLIB_COMMIT = "b93280e832f263dbef44e44cbe2936622a02f91a"
TES_HEADER_SHA256 = "3891c79d8b8dbdb96c965c00aa92449306072e5fa759a3387bfffa49f34b1015"
TES_CPP_SHA256 = "47ed326b19a6faa5863157a6b1f8424389f06e1a49bf59f0e3dc2c116536fd7f"
ADDRESSLIB_DECODER_SHA256 = "bbaa34027e5f6e3d2579776edc5abd2c00ed74ffd2bdbd7289031c02bca89ff9"
PE_CHECKER_SHA256 = "390300a6befa98a87574acdcb9993cc133165325a70c1e8e4967aa1bc6a899b8"
LOCAL_DECODER_SHA256 = "a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25"

SAFE_NAME = re.compile(r"^[A-Za-z0-9._/-]+$")
HEX_DIGEST = re.compile(r"^[0-9a-f]{64}$")
REGISTER = re.compile(r"%{0,2}([A-Za-z][A-Za-z0-9]*)")
MEMORY = re.compile(
    r"(?P<disp>[+-]?(?:0x[0-9a-f]+|[0-9]+))?"
    r"\((?P<base>%?[A-Za-z][A-Za-z0-9]*)(?:,(?P<index>%?[A-Za-z][A-Za-z0-9]*)(?:,(?P<scale>[1248]))?)?\)"
)
IMMEDIATE = re.compile(r"(?:^|[ ,])\$[^ ,]+")


class StaticIrError(ValueError):
    """A supplied static input or normalized IR failed closed."""


class DecoderFailure(StaticIrError):
    """A decoder phase failed with a bounded, privacy-safe reason."""

    def __init__(self, reason: str):
        self.reason = reason
        super().__init__(reason)


OPAQUE_DECODER_REASONS = {
    "decoder-invocation-refused",
    "decoder-output-overflow",
    "decoder-timeout-refused",
    "decoder-undecodable-instruction",
    "decoder-listing-malformed",
    "decoder-control-flow-unsupported",
}


def _digest(value: Any, label: str) -> str:
    if not isinstance(value, str) or HEX_DIGEST.fullmatch(value) is None:
        raise StaticIrError(f"{label} digest refused")
    return value


def _uint(value: Any, label: str, maximum: int) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= maximum:
        raise StaticIrError(f"{label} integer refused")
    return value


def _owner_readable(info: os.stat_result, label: str) -> None:
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) & 0o022):
        raise StaticIrError(f"{label} identity refused")


def _clean_absolute_path(path: Path, label: str) -> None:
    if (not path.is_absolute() or "\x00" in str(path) or
            any(part in {".", ".."} for part in path.parts)):
        raise StaticIrError(f"{label} path refused")


def _verify_held_identity(
    path: Path,
    fd: int,
    listed: os.stat_result,
    *,
    expected_size: int,
    expected_sha256: str,
    expected_uid: int,
    label: str,
    expected_mode: int = 0o755,
) -> None:
    """Verify both the held descriptor and its public leaf still identify A."""
    try:
        held = os.fstat(fd)
        current = os.lstat(path)
    except OSError as error:
        raise StaticIrError(f"{label} identity unavailable") from error
    for info in (held, current):
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != expected_uid or
                stat.S_IMODE(info.st_mode) != expected_mode or
                info.st_size != expected_size):
            raise StaticIrError(f"{label} identity refused")
    if (held.st_dev, held.st_ino, held.st_size) != (
            listed.st_dev, listed.st_ino, listed.st_size):
        raise StaticIrError(f"{label} descriptor replacement refused")
    if (current.st_dev, current.st_ino, current.st_size) != (
            listed.st_dev, listed.st_ino, listed.st_size):
        raise StaticIrError(f"{label} path replacement refused")
    # A hash is checked on open and the descriptor remains held.  Rechecking
    # the path identity here is the important race boundary; hashing a second
    # time would not make pathname use safe and needlessly reads the input.


def _open_authenticated_decoder(
    path: Path = DECODER_PATH,
    *,
    expected_size: int = DECODER_SIZE,
    expected_sha256: str = DECODER_SHA256,
    expected_uid: int = DECODER_UID,
    expected_mode: int = 0o755,
) -> tuple[int, os.stat_result]:
    """Hold one authenticated objdump inode for the complete child lifetime."""
    _clean_absolute_path(path, "decoder")
    nofollow = getattr(os, "O_NOFOLLOW", None)
    if nofollow is None:
        raise DecoderFailure("decoder-invocation-refused")
    try:
        listed = os.lstat(path)
    except OSError as error:
        raise DecoderFailure("decoder-invocation-refused") from error
    if (not stat.S_ISREG(listed.st_mode) or listed.st_uid != expected_uid or
            stat.S_IMODE(listed.st_mode) != expected_mode or listed.st_size != expected_size):
        raise DecoderFailure("decoder-invocation-refused")
    fd = -1
    try:
        fd = os.open(path, os.O_RDONLY | os.O_CLOEXEC | nofollow)
        before = os.fstat(fd)
        if (not stat.S_ISREG(before.st_mode) or before.st_uid != expected_uid or
                stat.S_IMODE(before.st_mode) != expected_mode or
                (before.st_dev, before.st_ino, before.st_size) !=
                (listed.st_dev, listed.st_ino, listed.st_size)):
            raise DecoderFailure("decoder-invocation-refused")
        digest = hashlib.sha256()
        remaining = before.st_size
        while remaining:
            chunk = os.read(fd, min(64 * 1024, remaining))
            if not chunk:
                raise DecoderFailure("decoder-invocation-refused")
            digest.update(chunk)
            remaining -= len(chunk)
        if os.read(fd, 1) or digest.hexdigest() != expected_sha256:
            raise DecoderFailure("decoder-invocation-refused")
        _verify_held_identity(
            path, fd, listed, expected_size=expected_size,
            expected_sha256=expected_sha256, expected_uid=expected_uid,
            expected_mode=expected_mode,
            label="decoder",
        )
        return fd, listed
    except OSError as error:
        raise DecoderFailure("decoder-invocation-refused") from error
    except BaseException:
        if fd >= 0:
            os.close(fd)
        raise


def _create_sealed_memfd(payload: bytes, label: str) -> tuple[int, os.stat_result]:
    """Create an immutable descriptor containing exactly the authenticated bytes."""
    if not hasattr(os, "memfd_create"):
        raise DecoderFailure("decoder-invocation-refused")
    try:
        import fcntl
        flags = getattr(os, "MFD_CLOEXEC", 0) | getattr(os, "MFD_ALLOW_SEALING", 0)
        fd = os.memfd_create("ogc-static-input", flags)
        try:
            offset = 0
            while offset < len(payload):
                written = os.write(fd, payload[offset:offset + 64 * 1024])
                if written <= 0:
                    raise DecoderFailure("decoder-invocation-refused")
                offset += written
            before = os.fstat(fd)
            if (not stat.S_ISREG(before.st_mode) or before.st_size != len(payload) or
                    hashlib.sha256(payload).hexdigest() !=
                    hashlib.sha256(os.pread(fd, len(payload), 0)).hexdigest()):
                raise DecoderFailure("decoder-invocation-refused")
            seals = (fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                     fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL)
            fcntl.fcntl(fd, fcntl.F_ADD_SEALS, seals)
            if fcntl.fcntl(fd, fcntl.F_GET_SEALS) & seals != seals:
                raise DecoderFailure("decoder-invocation-refused")
            after = os.fstat(fd)
            if (after.st_dev, after.st_ino, after.st_size) != (
                    before.st_dev, before.st_ino, before.st_size):
                raise DecoderFailure("decoder-invocation-refused")
            return fd, before
        except BaseException:
            os.close(fd)
            raise
    except (OSError, ValueError):
        raise DecoderFailure("decoder-invocation-refused")


def read_authenticated_file(
    path: Path, expected_size: int, expected_sha256: str | None, label: str,
) -> bytes:
    """Read one fixed input through an O_NOFOLLOW descriptor and recheck it."""
    input_limit = MAX_ADDRESS_LIBRARY_BYTES if label == "Address Library" else MAX_IMAGE_BYTES
    if (isinstance(expected_size, bool) or not isinstance(expected_size, int) or
            expected_size < 0 or expected_size > input_limit):
        raise StaticIrError(f"{label} bound refused")
    if (not path.is_absolute() or "\x00" in str(path) or
            any(part in {".", ".."} for part in path.parts)):
        raise StaticIrError(f"{label} path refused")
    try:
        listed = os.lstat(path)
    except OSError as error:
        raise StaticIrError(f"{label} unavailable") from error
    _owner_readable(listed, label)
    if listed.st_size != expected_size:
        raise StaticIrError(f"{label} size refused")
    nofollow = getattr(os, "O_NOFOLLOW", None)
    if nofollow is None:
        raise StaticIrError(f"{label} no-follow unavailable")
    flags = os.O_RDONLY | os.O_CLOEXEC | nofollow
    fd = -1
    result: bytes | None = None
    try:
        fd = os.open(path, flags)
        before = os.fstat(fd)
        _owner_readable(before, label)
        if (before.st_dev, before.st_ino, before.st_size) != (
                listed.st_dev, listed.st_ino, listed.st_size):
            raise StaticIrError(f"{label} replacement refused")
        if before.st_size > input_limit:
            raise StaticIrError(f"{label} bound refused")
        payload = bytearray()
        while len(payload) < before.st_size:
            block = os.read(fd, min(64 * 1024, before.st_size - len(payload)))
            if not block:
                raise StaticIrError(f"{label} short read refused")
            payload.extend(block)
        if os.read(fd, 1):
            raise StaticIrError(f"{label} growth refused")
        after = os.fstat(fd)
        if (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode)) != (
                after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode)):
            raise StaticIrError(f"{label} mutation refused")
        actual = hashlib.sha256(payload).hexdigest()
        if expected_sha256 is not None and actual != expected_sha256:
            raise StaticIrError(f"{label} digest refused")
        result = bytes(payload)
    except OSError as error:
        raise StaticIrError(f"{label} read refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
    try:
        after_path = os.lstat(path)
    except OSError as error:
        raise StaticIrError(f"{label} disappeared") from error
    _owner_readable(after_path, label)
    if (after_path.st_dev, after_path.st_ino, after_path.st_size) != (
            listed.st_dev, listed.st_ino, listed.st_size):
        raise StaticIrError(f"{label} replacement refused")
    assert result is not None
    return result


def _verify_sealed_memfd(
    fd: int, listed: os.stat_result, expected_sha256: str, expected_size: int,
) -> None:
    """Revalidate the immutable decoder input after the child boundary."""
    try:
        import fcntl
        current = os.fstat(fd)
        seals = (fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                 fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL)
        if (not stat.S_ISREG(current.st_mode) or current.st_size != expected_size or
                (current.st_dev, current.st_ino) != (listed.st_dev, listed.st_ino) or
                fcntl.fcntl(fd, fcntl.F_GET_SEALS) & seals != seals):
            raise DecoderFailure("decoder-invocation-refused")
        digest = hashlib.sha256()
        offset = 0
        while offset < expected_size:
            block = os.pread(fd, min(64 * 1024, expected_size - offset), offset)
            if not block:
                raise DecoderFailure("decoder-invocation-refused")
            digest.update(block)
            offset += len(block)
        if digest.hexdigest() != expected_sha256:
            raise DecoderFailure("decoder-invocation-refused")
    except (OSError, ValueError) as error:
        raise DecoderFailure("decoder-invocation-refused") from error


def _u16(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise StaticIrError("PE header refused")
    return struct.unpack_from("<H", data, offset)[0]


def _u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise StaticIrError("PE header refused")
    return struct.unpack_from("<I", data, offset)[0]


def _u64(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 8 > len(data):
        raise StaticIrError("PE header refused")
    return struct.unpack_from("<Q", data, offset)[0]


def _pe_target_file_offset(data: bytes) -> tuple[int, int, dict[str, int]]:
    """Return target file offset and image-base, with one exact executable section."""
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise StaticIrError("PE signature refused")
    pe = _u32(data, 0x3C)
    if pe + 24 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        raise StaticIrError("PE header refused")
    sections = _u16(data, pe + 6)
    optional_size = _u16(data, pe + 20)
    if _u16(data, pe + 4) != 0x8664 or not 1 <= sections <= 96:
        raise StaticIrError("PE machine refused")
    optional = pe + 24
    if optional_size < 144 or optional + optional_size > len(data) or _u16(data, optional) != 0x20B:
        raise StaticIrError("PE32+ optional header refused")
    image_base = _u64(data, optional + 24)
    image_size = _u32(data, optional + 56)
    directory_count = _u32(data, optional + 108)
    if image_size == 0 or directory_count < 4 or directory_count > 16:
        raise StaticIrError("PE image bounds refused")
    table = optional + optional_size
    if table + sections * 40 > len(data):
        raise StaticIrError("PE section table refused")
    target_offset = -1
    matches = 0
    virtual_ranges: list[tuple[int, int]] = []
    raw_ranges: list[tuple[int, int]] = []
    for index in range(sections):
        entry = table + index * 40
        virtual_size = _u32(data, entry + 8)
        virtual_address = _u32(data, entry + 12)
        raw_size = _u32(data, entry + 16)
        raw_pointer = _u32(data, entry + 20)
        characteristics = _u32(data, entry + 36)
        span = max(virtual_size, raw_size)
        if span == 0 or virtual_address + span > image_size:
            raise StaticIrError("PE section range refused")
        if raw_pointer + raw_size > len(data):
            raise StaticIrError("PE raw section range refused")
        for begin, end in virtual_ranges:
            if virtual_address < end and begin < virtual_address + span:
                raise StaticIrError("PE virtual overlap refused")
        virtual_ranges.append((virtual_address, virtual_address + span))
        if raw_size:
            for begin, end in raw_ranges:
                if raw_pointer < end and begin < raw_pointer + raw_size:
                    raise StaticIrError("PE raw overlap refused")
            raw_ranges.append((raw_pointer, raw_pointer + raw_size))
        if (virtual_address <= TARGET_RVA and TARGET_END_RVA <= virtual_address + span):
            if not (characteristics & 0x20000000) or TARGET_RVA - virtual_address + TARGET_SIZE > raw_size:
                raise StaticIrError("target is not backed by executable bytes")
            target_offset = raw_pointer + TARGET_RVA - virtual_address
            matches += 1
    if matches != 1 or target_offset < 0 or target_offset + TARGET_SIZE > len(data):
        raise StaticIrError("target section mapping refused")
    return target_offset, image_base, {
        "section_count": sections,
        "image_size": image_size,
    }


def _operand_kinds(operands: str, target_va: int, window_size: int) -> list[str]:
    kinds: list[str] = []
    memory = MEMORY.search(operands)
    if memory is not None:
        kinds.append("memory")
    if IMMEDIATE.search(operands):
        kinds.append("immediate")
    registers = REGISTER.findall(operands)
    if registers:
        kinds.append("register")
    if operands.lstrip().startswith("*"):
        kinds.append("indirect")
    if re.search(r"(?:^|\s)(?:0x)?[0-9a-fA-F]+(?:,|$)", operands):
        kinds.append("target")
    if not kinds:
        kinds.append("none")
    return sorted(set(kinds))


def _memory_facts(instruction: dict[str, object]) -> list[dict[str, object]]:
    operands = str(instruction.get("operands", ""))
    match = MEMORY.search(operands)
    if match is None:
        return []
    displacement = match.group("disp")
    if displacement is None:
        displacement_class = "zero"
    elif displacement.startswith("-"):
        displacement_class = "negative"
    elif displacement in {"0", "+0", "0x0", "+0x0"}:
        displacement_class = "zero"
    else:
        displacement_class = "positive"
    return [{
        "instruction_rva_delta": int(instruction["rva"]) - int(instruction["target_rva"]),
        "access": "unknown-read-write",
        "base_register": match.group("base").lstrip("%").upper(),
        "index_register": (match.group("index") or "").lstrip("%").upper() or None,
        "scale": int(match.group("scale") or 1),
        "displacement": displacement_class,
        "ownership": "unknown",
    }]


def _semanticize(
    parsed: list[dict[str, object]], target_va: int, window_size: int,
) -> dict[str, object]:
    """Convert decoder facts into bounded categories with no operand text."""
    by_rva = {int(item["rva"]): item for item in parsed}
    edges: list[list[object]] = []
    direct_calls: list[dict[str, object]] = []
    predicates: list[dict[str, object]] = []
    returns: list[dict[str, object]] = []
    memory: list[dict[str, object]] = []
    for item in parsed:
        item = dict(item)
        item["target_rva"] = target_va
        rva = int(item["rva"])
        delta = rva - target_va
        size = int(item["size"])
        mnemonic = str(item["mnemonic"])
        control = analyze_loaded_window._control_kind(mnemonic, str(item.get("operands", "")))
        next_rva = rva + size
        if control == "near-return":
            returns.append({"instruction_rva_delta": delta, "kind": "near-return", "value": "unknown"})
        elif control in {"unconditional-branch", "conditional-branch"}:
            destination = analyze_loaded_window._branch_target(str(item.get("operands", "")), target_va)
            destination_delta = destination - target_va
            kind = "conditional" if control == "conditional-branch" else "unconditional"
            edges.append([delta, destination_delta, kind])
            if control == "conditional-branch":
                edges.append([delta, next_rva - target_va, "fallthrough"])
                predicates.append({"instruction_rva_delta": delta, "condition": mnemonic})
        elif control == "fallthrough" and next_rva in by_rva:
            edges.append([delta, next_rva - target_va, "fallthrough"])
        if mnemonic in {"call", "callq"}:
            operands = str(item.get("operands", ""))
            direct_calls.append({
                "instruction_rva_delta": delta,
                "target_relation": "indirect" if operands.lstrip().startswith("*") else "unknown-direct",
                "role": "unknown",
            })
        memory.extend(_memory_facts(item))
    instructions = []
    for item in parsed:
        instructions.append({
            "rva_delta": int(item["rva"]) - target_va,
            "size": int(item["size"]),
            "mnemonic": str(item["mnemonic"]),
            "operand_kinds": _operand_kinds(str(item.get("operands", "")), target_va, window_size),
        })
    return {
        "decode_status": "decoded",
        "decoder_refusal": None,
        "instruction_count": len(instructions),
        "instructions": instructions,
        "cfg_edges": edges,
        "direct_calls": direct_calls,
        "memory_accesses": memory,
        "predicates": predicates,
        "terminal_rva_deltas": sorted(item["instruction_rva_delta"] for item in returns),
        "return_states": returns,
    }


def _stop_decoder(process: subprocess.Popen[bytes]) -> None:
    """Terminate only the exact owned decoder process after a bounded fault."""
    try:
        process.terminate()
        process.wait(timeout=0.5)
    except (OSError, subprocess.TimeoutExpired):
        try:
            process.kill()
            process.wait(timeout=0.5)
        except (OSError, subprocess.TimeoutExpired):
            pass


def _run_bounded_decoder(
    command: list[str], *, pass_fds: tuple[int, ...],
    timeout_seconds: float = DECODER_TIMEOUT_SECONDS,
) -> tuple[bytes, bytes]:
    """Run one authenticated decoder with bounded, deadlock-free output pipes."""
    try:
        process = subprocess.Popen(
            command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            close_fds=True, pass_fds=pass_fds,
        )
    except (OSError, ValueError) as error:
        raise DecoderFailure("decoder-invocation-refused") from error
    assert process.stdout is not None and process.stderr is not None
    selector = selectors.DefaultSelector()
    streams = (process.stdout, process.stderr)
    try:
        for stream in streams:
            os.set_blocking(stream.fileno(), False)
            selector.register(stream, selectors.EVENT_READ)
        output: dict[int, bytearray] = {
            process.stdout.fileno(): bytearray(), process.stderr.fileno(): bytearray(),
        }
        deadline = time.monotonic() + timeout_seconds
        while selector.get_map():
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                _stop_decoder(process)
                raise DecoderFailure("decoder-timeout-refused")
            events = selector.select(min(remaining, 0.25))
            if not events and process.poll() is not None:
                # Drainable EOF is reported by the selector; an empty event
                # here merely gives the child a bounded chance to close pipes.
                continue
            for key, _ in events:
                fd = key.fileobj.fileno()
                try:
                    chunk = os.read(fd, 64 * 1024)
                except BlockingIOError:
                    continue
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                output[fd].extend(chunk)
                limit = (MAX_DISASSEMBLY_BYTES if fd == process.stdout.fileno()
                         else MAX_DECODER_STDERR_BYTES)
                if len(output[fd]) > limit:
                    _stop_decoder(process)
                    raise DecoderFailure("decoder-output-overflow")
        remaining = max(0.0, deadline - time.monotonic())
        try:
            returncode = process.wait(timeout=remaining)
        except subprocess.TimeoutExpired as error:
            _stop_decoder(process)
            raise DecoderFailure("decoder-timeout-refused") from error
        if returncode != 0:
            raise DecoderFailure("decoder-invocation-refused")
        return bytes(output[process.stdout.fileno()]), bytes(output[process.stderr.fileno()])
    finally:
        selector.close()
        for stream in streams:
            with contextlib.suppress(OSError):
                stream.close()


def _opaque_decoder(reason: str) -> dict[str, object]:
    if reason not in OPAQUE_DECODER_REASONS:
        reason = "decoder-invocation-refused"
    return {
        "decode_status": "opaque-refused",
        "decoder_refusal": reason,
        "instruction_count": 0,
        "instructions": [],
        "cfg_edges": [],
        "direct_calls": [],
        "memory_accesses": [],
        "predicates": [],
        "terminal_rva_deltas": [],
        "return_states": [],
    }


def _decode_target(image_data: bytes, image_base: int) -> dict[str, object]:
    """Decode only held immutable image bytes with a held authenticated objdump."""
    target_va = image_base + TARGET_RVA
    decoder_fd = -1
    image_fd = -1
    decoder_identity: os.stat_result | None = None
    image_identity: os.stat_result | None = None
    try:
        decoder_fd, decoder_identity = _open_authenticated_decoder()
        image_fd, image_identity = _create_sealed_memfd(image_data, "Skyrim image")
        decoder_proc_path = f"/proc/self/fd/{decoder_fd}"
        image_proc_path = f"/proc/self/fd/{image_fd}"
        stdout, _ = _run_bounded_decoder(
            [decoder_proc_path, "-d", "-Mintel",
             f"--start-address={target_va:#x}",
             f"--stop-address={image_base + TARGET_END_RVA:#x}", image_proc_path],
            pass_fds=(decoder_fd, image_fd),
        )
        if decoder_identity is None:
            raise DecoderFailure("decoder-invocation-refused")
        _verify_held_identity(
            DECODER_PATH, decoder_fd, decoder_identity,
            expected_size=DECODER_SIZE, expected_sha256=DECODER_SHA256,
            expected_uid=DECODER_UID, expected_mode=0o755, label="decoder",
        )
        if image_identity is None:
            raise DecoderFailure("decoder-invocation-refused")
        _verify_sealed_memfd(
            image_fd, image_identity, hashlib.sha256(image_data).hexdigest(),
            len(image_data),
        )
        try:
            listing = stdout.decode("utf-8")
        except UnicodeDecodeError as error:
            raise DecoderFailure("decoder-listing-malformed") from error
        try:
            parsed = analyze_loaded_window.parse_objdump_listing(
                listing, target_va, TARGET_SIZE,
            )
        except analyze_loaded_window.DecodeError as error:
            if "undecodable instruction" in str(error):
                raise DecoderFailure("decoder-undecodable-instruction") from error
            raise DecoderFailure("decoder-listing-malformed") from error
        try:
            analyzed = analyze_loaded_window.analyze_instructions(parsed, target_va, TARGET_SIZE)
            semantic = _semanticize(parsed, target_va, TARGET_SIZE)
        except analyze_loaded_window.DecodeError as error:
            raise DecoderFailure("decoder-control-flow-unsupported") from error
        return semantic | {"semantic_sha256": analyzed["semantic_sha256"]}
    except DecoderFailure as error:
        return _opaque_decoder(error.reason)
    except (OSError, ValueError, TypeError, subprocess.SubprocessError):
        return _opaque_decoder("decoder-invocation-refused")
    finally:
        if image_fd >= 0:
            with contextlib.suppress(OSError):
                os.close(image_fd)
        if decoder_fd >= 0:
            with contextlib.suppress(OSError):
                os.close(decoder_fd)


def _source_pin(relative: str, sha256: str, lines: str, role: str) -> dict[str, str]:
    return {"path": relative, "sha256": sha256, "lines": lines, "role": role}


def source_pins() -> dict[str, object]:
    return {
        "commonlib_commit": COMMONLIB_COMMIT,
        "commonlib_tes_header": _source_pin(
            "research/upstream/commonlibsse-ng/include/RE/T/TES.h",
            TES_HEADER_SHA256, "67-76", "ABI declaration",
        ),
        "commonlib_tes_cpp": _source_pin(
            "research/upstream/commonlibsse-ng/src/RE/T/TES.cpp",
            TES_CPP_SHA256, "118-123", "relocation implementation",
        ),
        "addresslib_decoder": _source_pin(
            "tools/addresslib_lookup.py", ADDRESSLIB_DECODER_SHA256,
            "18-75", "local Address Library decoder",
        ),
        "pe_runtime_checker": _source_pin(
            "tools/check_pe_runtime_functions.py", PE_CHECKER_SHA256,
            "75-225", "bounded PE/.pdata checker",
        ),
        "local_decoder": _source_pin(
            "tools/analyze_loaded_window.py", LOCAL_DECODER_SHA256,
            "167-352", "bounded x86-64 semantic decoder",
        ),
        "objdump_decoder": {
            "path": str(DECODER_PATH),
            "size": DECODER_SIZE,
            "sha256": DECODER_SHA256,
            "owner_uid": DECODER_UID,
            "mode": 0o755,
            "role": "authenticated GNU objdump decoder executable",
        },
    }


def _target_record(
    image_data: bytes, address_data: bytes, image_base: int,
    pe_metadata: dict[str, int], decoder: dict[str, object],
) -> dict[str, object]:
    target_offset, _, _ = _pe_target_file_offset(image_data)
    version, mappings = addresslib_lookup.decode(io.BytesIO(address_data))
    if version != (1, 6, 1170, 0) or mappings.get(TARGET_FORM_ID) != TARGET_RVA or mappings.get(ADJACENT_FORM_ID) != ADJACENT_RVA:
        raise StaticIrError("Address Library target mapping refused")
    try:
        pdata = check_pe_runtime_functions.parse_pe_runtime_functions(
            image_data, TARGET_RVA, TARGET_RVA, TARGET_END_RVA,
        )
    except (ValueError, check_pe_runtime_functions.PeFormatError) as error:
        raise StaticIrError("PE runtime-function interval refused") from error
    interval = image_data[target_offset:target_offset + TARGET_SIZE]
    if len(interval) != TARGET_SIZE or hashlib.sha256(interval).hexdigest() != TARGET_SHA256:
        raise StaticIrError("target interval digest refused")
    return {
        "abi_symbol": "TES::GetLandTexture",
        "address_library_id": TARGET_FORM_ID,
        "adjacent_address_library_id": ADJACENT_FORM_ID,
        "target_rva": TARGET_RVA,
        "end_rva": TARGET_END_RVA,
        "adjacent_rva": ADJACENT_RVA,
        "window_size": TARGET_SIZE,
        "image_size": pe_metadata["image_size"],
        "image_sha256": hashlib.sha256(image_data).hexdigest(),
        "address_library_size": len(address_data),
        "address_library_sha256": hashlib.sha256(address_data).hexdigest(),
        "pdata_exception_directory_rva": pdata["exception_directory_rva"],
        "pdata_exception_directory_size": pdata["exception_directory_size"],
        "pdata_entries": pdata["pdata_entries"],
        "pdata_covering_entries": pdata["covering_entries"],
        "interval_sha256": TARGET_SHA256,
        "decoder_status": decoder["decoder_refusal"] if decoder["decode_status"] != "decoded" else "decoded",
    }


def analyze_inputs(image: Path, address_library: Path) -> dict[str, object]:
    image_data = read_authenticated_file(image, IMAGE_SIZE, IMAGE_SHA256, "Skyrim image")
    address_data = read_authenticated_file(
        address_library, ADDRESS_LIBRARY_SIZE, ADDRESS_LIBRARY_SHA256,
        "Address Library",
    )
    _, image_base, pe_metadata = _pe_target_file_offset(image_data)
    decoder = _decode_target(image_data, image_base)
    target = _target_record(image_data, address_data, image_base, pe_metadata, decoder)
    ir = dict(decoder)
    ir.pop("semantic_sha256", None)
    result = {
        "schema": SCHEMA,
        "event": EVENT,
        "runtime": RUNTIME,
        "target": target,
        "source_pins": source_pins(),
        "ir": ir,
        "semantic_boundary": {
            "status": "structural-only-refused",
            "evaluator_admissible": False,
            "production_integration": False,
            "selector_proof": "not-admitted",
            "refusal_reason": ir["decoder_refusal"] if ir["decode_status"] != "decoded" else "selector-semantics-unproven",
            "next_decisive_helper": "function-local decoder/control-flow recovery",
            "next_target_rva": None,
            "v7_content_bridge": "provenance-only-gate-not-selection",
        },
    }
    return result


def _reject_unknown(value: dict[str, object], allowed: set[str], label: str) -> None:
    if set(value) - allowed:
        raise StaticIrError(f"{label} unknown field refused")


def _require(value: dict[str, object], required: set[str], label: str) -> None:
    if required - set(value):
        raise StaticIrError(f"{label} missing field refused")


def _validate_pin(pin: object, expected: dict[str, str], label: str, source_root: Path) -> None:
    if not isinstance(pin, dict):
        raise StaticIrError(f"{label} pin refused")
    _require(pin, {"path", "sha256", "lines", "role"}, label)
    _reject_unknown(pin, {"path", "sha256", "lines", "role"}, label)
    if pin != expected:
        raise StaticIrError(f"{label} pin changed")
    relative = expected["path"]
    if not relative.startswith("research/") and not relative.startswith("tools/"):
        raise StaticIrError(f"{label} path namespace refused")
    path = (source_root / relative).absolute()
    if not path.is_file() or path.is_symlink():
        raise StaticIrError(f"{label} source unavailable")
    payload = read_authenticated_file(path, path.stat().st_size, expected["sha256"], label)
    del payload


def _validate_ir(value: object) -> None:
    if not isinstance(value, dict):
        raise StaticIrError("IR object refused")
    fields = {"decode_status", "decoder_refusal", "instruction_count", "instructions", "cfg_edges", "direct_calls", "memory_accesses", "predicates", "terminal_rva_deltas", "return_states"}
    _require(value, fields, "IR")
    _reject_unknown(value, fields | {"semantic_sha256"}, "IR")
    status = value["decode_status"]
    if status not in {"opaque-refused", "decoded"}:
        raise StaticIrError("IR decoder status refused")
    _uint(value["instruction_count"], "IR instruction count", 349)
    for key in ("instructions", "cfg_edges", "direct_calls", "memory_accesses", "predicates", "terminal_rva_deltas", "return_states"):
        if not isinstance(value[key], list) or len(value[key]) > 512:
            raise StaticIrError(f"IR {key} bound refused")
    if status == "opaque-refused":
        if value["decoder_refusal"] not in OPAQUE_DECODER_REASONS or value["instruction_count"] != 0:
            raise StaticIrError("opaque IR refusal inconsistent")
        if any(value[key] for key in ("instructions", "cfg_edges", "direct_calls", "memory_accesses", "predicates", "terminal_rva_deltas", "return_states")):
            raise StaticIrError("opaque IR contains semantic facts")
        return
    if value["decoder_refusal"] is not None:
        raise StaticIrError("decoded IR refusal inconsistent")
    previous_end = -1
    instruction_deltas: set[int] = set()
    for item in value["instructions"]:
        if not isinstance(item, dict):
            raise StaticIrError("instruction record refused")
        _require(item, {"rva_delta", "size", "mnemonic", "operand_kinds"}, "instruction")
        _reject_unknown(item, {"rva_delta", "size", "mnemonic", "operand_kinds"}, "instruction")
        delta = _uint(item["rva_delta"], "instruction RVA", 348)
        size = _uint(item["size"], "instruction size", 15)
        if size == 0 or delta <= previous_end or delta + size > TARGET_SIZE:
            raise StaticIrError("instruction overlap/order refused")
        if delta in instruction_deltas or not isinstance(item["mnemonic"], str) or not re.fullmatch(r"[a-z][a-z0-9]{0,15}", item["mnemonic"]):
            raise StaticIrError("instruction identity refused")
        if (not isinstance(item["operand_kinds"], list) or
                any(kind not in {"immediate", "indirect", "memory", "none", "register", "target"}
                    for kind in item["operand_kinds"]) or
                "indirect" in item["operand_kinds"]):
            raise StaticIrError("operand category refused")
        instruction_deltas.add(delta)
        previous_end = delta + size - 1
    if len(instruction_deltas) != value["instruction_count"]:
        raise StaticIrError("instruction count mismatch")
    if not value["instructions"] or value["instructions"][0]["rva_delta"] != 0:
        raise StaticIrError("instruction entry point refused")
    if value["instructions"][-1]["rva_delta"] + value["instructions"][-1]["size"] != TARGET_SIZE:
        raise StaticIrError("instruction coverage gap refused")
    for edge in value["cfg_edges"]:
        if (not isinstance(edge, list) or len(edge) != 3 or
                not all(isinstance(part, (int, str)) for part in edge) or
                not isinstance(edge[0], int) or not isinstance(edge[1], int) or
                not 0 <= edge[0] <= 348 or not 0 <= edge[1] <= 348 or
                edge[2] not in {"conditional", "fallthrough", "unconditional"} or
                edge[0] not in instruction_deltas or edge[1] not in instruction_deltas):
            raise StaticIrError("CFG edge refused")
    if len(instruction_deltas) > 1:
        adjacency: dict[int, set[int]] = {delta: set() for delta in instruction_deltas}
        for edge in value["cfg_edges"]:
            adjacency[edge[0]].add(edge[1])
        reachable = {0}
        pending = [0]
        while pending:
            current = pending.pop()
            for destination in adjacency[current]:
                if destination not in reachable:
                    reachable.add(destination)
                    pending.append(destination)
        if reachable != instruction_deltas:
            raise StaticIrError("unreachable instruction refused")
    for call in value["direct_calls"]:
        if not isinstance(call, dict):
            raise StaticIrError("direct call record refused")
        _require(call, {"instruction_rva_delta", "target_relation", "role"}, "direct call")
        _reject_unknown(call, {"instruction_rva_delta", "target_relation", "role"}, "direct call")
        if (not isinstance(call["instruction_rva_delta"], int) or
                call["instruction_rva_delta"] not in instruction_deltas or
                call["target_relation"] != "unknown-direct" or
                call["role"] != "unknown"):
            raise StaticIrError("unsupported call effect refused")
    for access in value["memory_accesses"]:
        if not isinstance(access, dict):
            raise StaticIrError("memory record refused")
        _require(access, {"instruction_rva_delta", "access", "base_register", "index_register", "scale", "displacement", "ownership"}, "memory access")
        _reject_unknown(access, {"instruction_rva_delta", "access", "base_register", "index_register", "scale", "displacement", "ownership"}, "memory access")
        if (not isinstance(access["instruction_rva_delta"], int) or
                access["instruction_rva_delta"] not in instruction_deltas or
                access["access"] != "unknown-read-write" or
                not isinstance(access["base_register"], str) or
                not re.fullmatch(r"[A-Z][A-Z0-9]{0,4}", access["base_register"]) or
                (access["index_register"] is not None and
                 (not isinstance(access["index_register"], str) or
                  not re.fullmatch(r"[A-Z][A-Z0-9]{0,4}", access["index_register"]))) or
                access["scale"] not in {1, 2, 4, 8} or
                access["displacement"] not in {"zero", "negative", "positive"} or
                access["ownership"] != "unknown"):
            raise StaticIrError("unexpected memory effect refused")
    for predicate in value["predicates"]:
        if not isinstance(predicate, dict):
            raise StaticIrError("predicate record refused")
        _require(predicate, {"instruction_rva_delta", "condition"}, "predicate")
        _reject_unknown(predicate, {"instruction_rva_delta", "condition"}, "predicate")
        if (not isinstance(predicate["instruction_rva_delta"], int) or
                predicate["instruction_rva_delta"] not in instruction_deltas or
                not isinstance(predicate["condition"], str) or
                not re.fullmatch(r"j[a-z0-9]{1,7}", predicate["condition"])):
            raise StaticIrError("predicate record refused")
    for terminal in value["terminal_rva_deltas"]:
        if not isinstance(terminal, int) or terminal not in instruction_deltas:
            raise StaticIrError("terminal refused")
    if value["terminal_rva_deltas"] != sorted(set(value["terminal_rva_deltas"])):
        raise StaticIrError("terminal order refused")
    for state in value["return_states"]:
        if not isinstance(state, dict):
            raise StaticIrError("return state refused")
        _require(state, {"instruction_rva_delta", "kind", "value"}, "return state")
        _reject_unknown(state, {"instruction_rva_delta", "kind", "value"}, "return state")
        if (not isinstance(state["instruction_rva_delta"], int) or
                state["instruction_rva_delta"] not in instruction_deltas or
                state["kind"] != "near-return" or state["value"] != "unknown"):
            raise StaticIrError("return state refused")


def validate_spec(spec: dict[str, object], *, source_root: Path = ROOT) -> dict[str, object]:
    fields = {"schema", "event", "runtime", "target", "source_pins", "ir", "semantic_boundary"}
    if not isinstance(spec, dict):
        raise StaticIrError("spec root refused")
    _require(spec, fields, "spec")
    _reject_unknown(spec, fields, "spec")
    if spec["schema"] != SCHEMA or spec["event"] != EVENT or spec["runtime"] != RUNTIME:
        raise StaticIrError("spec identity refused")
    expected_target = {
        "abi_symbol": "TES::GetLandTexture", "address_library_id": TARGET_FORM_ID,
        "adjacent_address_library_id": ADJACENT_FORM_ID, "target_rva": TARGET_RVA,
        "end_rva": TARGET_END_RVA, "adjacent_rva": ADJACENT_RVA,
        "window_size": TARGET_SIZE, "image_size": 59_179_008,
        "image_sha256": IMAGE_SHA256, "address_library_size": ADDRESS_LIBRARY_SIZE,
        "address_library_sha256": ADDRESS_LIBRARY_SHA256,
        "pdata_exception_directory_rva": 56_565_760,
        "pdata_exception_directory_size": 1_440_960, "pdata_entries": 120_080,
        "pdata_covering_entries": 1, "interval_sha256": TARGET_SHA256,
        "decoder_status": "decoder-undecodable-instruction",
    }
    if spec["target"] != expected_target:
        raise StaticIrError("target evidence changed")
    pins = spec["source_pins"]
    if not isinstance(pins, dict):
        raise StaticIrError("source pins refused")
    expected_pins = source_pins()
    _require(pins, set(expected_pins), "source pins")
    _reject_unknown(pins, set(expected_pins), "source pins")
    if pins["commonlib_commit"] != COMMONLIB_COMMIT:
        raise StaticIrError("CommonLib commit changed")
    for name in ("commonlib_tes_header", "commonlib_tes_cpp", "addresslib_decoder", "pe_runtime_checker", "local_decoder"):
        _validate_pin(pins[name], expected_pins[name], name, source_root)
    decoder_pin = pins.get("objdump_decoder")
    if not isinstance(decoder_pin, dict):
        raise StaticIrError("objdump decoder pin refused")
    _require(decoder_pin, {"path", "size", "sha256", "owner_uid", "mode", "role"}, "objdump decoder")
    _reject_unknown(decoder_pin, {"path", "size", "sha256", "owner_uid", "mode", "role"}, "objdump decoder")
    if decoder_pin != expected_pins["objdump_decoder"]:
        raise StaticIrError("objdump decoder pin changed")
    decoder_fd = -1
    try:
        decoder_fd, _ = _open_authenticated_decoder()
    finally:
        if decoder_fd >= 0:
            os.close(decoder_fd)
    _validate_ir(spec["ir"])
    boundary = spec["semantic_boundary"]
    if not isinstance(boundary, dict):
        raise StaticIrError("semantic boundary refused")
    boundary_fields = {"status", "evaluator_admissible", "production_integration", "selector_proof", "refusal_reason", "next_decisive_helper", "next_target_rva", "v7_content_bridge"}
    _require(boundary, boundary_fields, "semantic boundary")
    _reject_unknown(boundary, boundary_fields, "semantic boundary")
    if (boundary["status"] != "structural-only-refused" or
            boundary["evaluator_admissible"] is not False or
            boundary["production_integration"] is not False or
            boundary["selector_proof"] != "not-admitted" or
            boundary["refusal_reason"] not in OPAQUE_DECODER_REASONS | {"selector-semantics-unproven"} or
            boundary["next_decisive_helper"] != "function-local decoder/control-flow recovery" or
            boundary["next_target_rva"] is not None or
            boundary["v7_content_bridge"] != "provenance-only-gate-not-selection"):
        raise StaticIrError("semantic proof boundary changed")
    return {
        "schema": SCHEMA,
        "event": "tes-get-land-texture-static-proof",
        "runtime": RUNTIME,
        "target_rva": TARGET_RVA,
        "target_end_rva": TARGET_END_RVA,
        "interval_sha256": TARGET_SHA256,
        "pdata_covering_entries": 1,
        "decoder_status": spec["target"]["decoder_status"],
        "instruction_count": spec["ir"]["instruction_count"],
        "evaluator_admissible": False,
        "production_integration": False,
        "status": boundary["status"],
        "refusal_reason": boundary["refusal_reason"],
        "next_decisive_helper": boundary["next_decisive_helper"],
    }


def read_json(path: Path) -> tuple[dict[str, object], bytes]:
    if (not path.is_absolute() or "\x00" in str(path) or
            any(part in {".", ".."} for part in path.parts)):
        raise StaticIrError("spec path refused")
    try:
        listed = os.lstat(path)
    except OSError as error:
        raise StaticIrError("spec unavailable") from error
    if listed.st_size > MAX_RESULT_BYTES:
        raise StaticIrError("spec size refused")
    payload = read_authenticated_file(path, listed.st_size, None, "spec")
    if len(payload) > MAX_RESULT_BYTES:
        raise StaticIrError("spec size refused")
    try:
        value = json.loads(
            payload.decode("ascii"), object_pairs_hook=_reject_duplicate_json_keys,
        )
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise StaticIrError("spec JSON refused") from error
    if not isinstance(value, dict):
        raise StaticIrError("spec root refused")
    return value, payload


def _reject_duplicate_json_keys(pairs: list[tuple[str, object]]) -> dict[str, object]:
    value: dict[str, object] = {}
    for key, item in pairs:
        if key in value:
            raise StaticIrError("duplicate JSON field refused")
        value[key] = item
    return value


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--address-library", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        result = analyze_inputs(args.image, args.address_library)
        encoded = (json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
        if len(encoded) > MAX_RESULT_BYTES:
            raise StaticIrError("result size refused")
    except (OSError, StaticIrError, ValueError, TypeError, KeyError, subprocess.SubprocessError):
        print("TES::GetLandTexture static IR refused: bounded-evidence-failure", file=sys.stderr)
        return 2
    print(encoded.decode("ascii"), end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
