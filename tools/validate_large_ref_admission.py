#!/usr/bin/env python3
"""Validate one blocked large-reference admission event.

This schema is deliberately separate from the map-capture summarizer.  A valid
record proves only that the exact target/load-order admission reached
kDataLoaded; it must contain no live map content.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import stat
import sys
from pathlib import Path
from typing import Any


SCHEMA = 3
EVENT = "large-ref-merge-admission"
RUNTIME = "1.6.1170.0"
PHASE = "kDataLoaded-read-only-before-cell-attachment"
HASH_RE = re.compile(r"^[0-9a-f]{64}$")
MAX_MODULE_SIZE = 512 * 1024 * 1024
NATIVE_MODULE_RELATION = "main-module-selected-proton-mapped-image-attested"
SELECTED_PROTON_PROFILE_ID = "ogc.selected-proton-10.0-5-input-v1"
SELECTED_PROTON_PROFILE_SHA256 = "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
NATIVE_MAPPED_IMAGE_STATUS = "0x00000000"
WORLDSPACE_RE = re.compile(r"^[0-9A-F]{8}$")
CASES = {"stock-solitude", "fixture-order-a", "fixture-order-b"}
BASE_MASTERS = [
    "Skyrim.esm",
    "Update.esm",
    "Dawnguard.esm",
    "HearthFires.esm",
    "Dragonborn.esm",
]
LOGGER_PREFIX_RE = re.compile(
    r"^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}\] \[[A-Za-z]+\] (.*)$"
)


class AdmissionError(ValueError):
    pass


def _pairs_without_duplicates(pairs: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in pairs:
        if key in result:
            raise AdmissionError("duplicate JSON key")
        result[key] = value
    return result


def _logger_json(line: str) -> Any | None:
    match = LOGGER_PREFIX_RE.fullmatch(line)
    if match is None:
        return None
    payload = match.group(1)
    if not payload.startswith("{"):
        return None
    try:
        value = json.loads(payload, object_pairs_hook=_pairs_without_duplicates)
    except json.JSONDecodeError:
        return None
    return value if isinstance(value, dict) else None


def _records_from_bytes(content: bytes, *, allow_normalized: bool = False) -> list[dict[str, Any]]:
    records: list[dict[str, Any]] = []
    for line in content.decode("utf-8", errors="strict").splitlines():
        value = _logger_json(line)
        if value is None and allow_normalized and line.startswith("{"):
            try:
                normalized = json.loads(line, object_pairs_hook=_pairs_without_duplicates)
            except json.JSONDecodeError:
                normalized = None
            value = normalized if isinstance(normalized, dict) else None
        if value is not None and value.get("event") == EVENT:
            records.append(value)
    return records


def _read_regular_at(directory_fd: int, name: str, expected_device: int | None, expected_inode: int | None) -> bytes:
    if not hasattr(os, "O_NOFOLLOW") or not hasattr(os, "O_DIRECTORY"):
        raise AdmissionError("safe descriptor APIs are unavailable")
    try:
        directory_info = os.fstat(directory_fd)
    except OSError as error:
        raise AdmissionError("admission directory descriptor is unreadable") from error
    if not stat.S_ISDIR(directory_info.st_mode):
        raise AdmissionError("admission descriptor is not a directory")
    if (expected_device is not None and directory_info.st_dev != expected_device) or (
        expected_inode is not None and directory_info.st_ino != expected_inode
    ):
        raise AdmissionError("admission directory identity changed")
    try:
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW, dir_fd=directory_fd)
    except OSError as error:
        raise AdmissionError("admission log cannot be opened safely") from error
    try:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > 16 * 1024 * 1024:
            raise AdmissionError("admission log is not a bounded regular file")
        chunks: list[bytes] = []
        remaining = info.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise AdmissionError("admission log ended during bounded read")
            chunks.append(chunk)
            remaining -= len(chunk)
        if os.fstat(fd).st_size != info.st_size:
            raise AdmissionError("admission log changed during bounded read")
        return b"".join(chunks)
    finally:
        os.close(fd)


def expected_plugins(case_id: str) -> list[str]:
    if case_id == "stock-solitude":
        return list(BASE_MASTERS)
    if case_id == "fixture-order-a":
        return [*BASE_MASTERS, "MergeMaster.esm", "MergeSiblingA.esp", "MergeSiblingB.esp"]
    return [*BASE_MASTERS, "MergeMaster.esm", "MergeSiblingB.esp", "MergeSiblingA.esp"]


def _require_keys(value: dict[str, Any], expected: set[str], label: str) -> None:
    if set(value) != expected:
        raise AdmissionError(f"{label} keys do not match admission schema")


def _form_id(value: Any, label: str) -> int:
    if not isinstance(value, str) or not re.fullmatch(r"[0-9A-F]{8}", value):
        raise AdmissionError(f"{label} is not uppercase eight-digit FormID")
    return int(value, 16)


def _signed_int16(value: Any, label: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not -32768 <= value <= 32767:
        raise AdmissionError(f"{label} is not a signed 16-bit coordinate")
    return value


def validate_record(
    record: dict[str, Any],
    *,
    expected_exe: str | None = None,
    expected_address_library: str | None = None,
    expected_target_input: str | None = None,
    expected_case: str | None = None,
    expected_worldspace: str | None = None,
    expected_module_size: int | None = None,
    expected_profile_id: str | None = None,
    expected_profile_sha256: str | None = None,
) -> dict[str, Any]:
    required = {
        "schema", "event", "status", "reason", "runtime", "phase",
        "executable_sha256", "address_library_sha256", "target_input_sha256",
        "case_id", "worldspace_form_id", "native_module_relation",
        "main_module_size", "selected_proton_profile_id",
        "selected_proton_profile_sha256", "native_mapped_image_status",
        "plugins", "cells",
    }
    _require_keys(record, required, "admission")
    if (isinstance(record["schema"], bool) or
        not isinstance(record["schema"], int) or
        record["schema"] != SCHEMA or record["event"] != EVENT):
        raise AdmissionError("admission schema/event mismatch")
    if record["status"] != "blocked" or record["reason"] != "map-stability-unproven":
        raise AdmissionError("admission is not the exact map-stability block")
    if record["runtime"] != RUNTIME or record["phase"] != PHASE:
        raise AdmissionError("admission runtime/phase mismatch")
    if record["native_module_relation"] != NATIVE_MODULE_RELATION:
        raise AdmissionError("native module attestation relation is not exact")
    if record["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID or \
            (expected_profile_id is not None and record["selected_proton_profile_id"] != expected_profile_id):
        raise AdmissionError("selected Proton profile identifier is not exact")
    profile_sha256 = record["selected_proton_profile_sha256"]
    if (not isinstance(profile_sha256, str) or
            not HASH_RE.fullmatch(profile_sha256) or
            profile_sha256 != SELECTED_PROTON_PROFILE_SHA256 or
            (expected_profile_sha256 is not None and profile_sha256 != expected_profile_sha256)):
        raise AdmissionError("selected Proton profile digest is not exact")
    if record["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS:
        raise AdmissionError("mapped-image comparison status is not exact success")
    module_size = record["main_module_size"]
    if (isinstance(module_size, bool) or not isinstance(module_size, int) or
            not 1 <= module_size <= MAX_MODULE_SIZE or
            (expected_module_size is not None and module_size != expected_module_size)):
        raise AdmissionError("main module size is outside the attestation contract")
    for key, expected in (
        ("executable_sha256", expected_exe),
        ("address_library_sha256", expected_address_library),
        ("target_input_sha256", expected_target_input),
    ):
        value = record[key]
        if not isinstance(value, str) or not HASH_RE.fullmatch(value):
            raise AdmissionError(f"{key} is not lowercase SHA-256")
        if expected is not None and value != expected:
            raise AdmissionError(f"{key} does not match expected identity")
    case_id = record["case_id"]
    if case_id not in CASES or (expected_case is not None and case_id != expected_case):
        raise AdmissionError("case_id is not the expected allowlisted case")
    worldspace = record["worldspace_form_id"]
    _form_id(worldspace, "worldspace_form_id")
    default_worldspace = "00037EDF" if case_id == "stock-solitude" else "05000800"
    if worldspace != default_worldspace:
        raise AdmissionError("worldspace_form_id is not the case target")
    if expected_worldspace is not None and worldspace != expected_worldspace:
        raise AdmissionError("worldspace_form_id does not match expected target")
    expected_names = expected_plugins(case_id)
    plugins = record["plugins"]
    if not isinstance(plugins, list) or len(plugins) != len(expected_names):
        raise AdmissionError("loaded plugin list length mismatch")
    for index, (entry, expected_name) in enumerate(zip(plugins, expected_names)):
        if not isinstance(entry, dict):
            raise AdmissionError("plugin admission entry is not an object")
        _require_keys(entry, {"index", "name"}, "plugin admission entry")
        plugin_index = entry["index"]
        if isinstance(plugin_index, bool) or not isinstance(plugin_index, int):
            raise AdmissionError("loaded plugin index is not an integer")
        if plugin_index != index or entry["name"] != expected_name:
            raise AdmissionError("loaded plugin order/index mismatch")
    cells = record["cells"]
    if not isinstance(cells, list):
        raise AdmissionError("cell admission list is not an array")
    if case_id == "stock-solitude":
        if cells:
            raise AdmissionError("stock admission unexpectedly contains fixture cells")
    else:
        if len(cells) != 3:
            raise AdmissionError("fixture admission does not contain three cells")
        sibling_a = 6 if case_id == "fixture-order-a" else 7
        sibling_b = 7 if case_id == "fixture-order-a" else 6
        expected_cells = [
            ((sibling_a << 24) | 0xA08, 5, 0),
            ((sibling_b << 24) | 0xA09, 7, 0),
            ((sibling_b << 24) | 0xA0A, 8, 0),
        ]
        for entry, (form_id, x, y) in zip(cells, expected_cells):
            if not isinstance(entry, dict):
                raise AdmissionError("fixture cell admission entry is not an object")
            _require_keys(entry, {"form_id", "x", "y", "worldspace_form_id"}, "cell admission entry")
            cell_x = _signed_int16(entry["x"], "cell x")
            cell_y = _signed_int16(entry["y"], "cell y")
            if (_form_id(entry["form_id"], "cell form_id"), cell_x, cell_y, entry["worldspace_form_id"]) != (form_id, x, y, worldspace):
                raise AdmissionError("fixture cell identity/coordinate mismatch")
    return record


def discover(path: Path, **kwargs: str | None) -> dict[str, Any]:
    if not path.is_file() or path.is_symlink():
        raise AdmissionError("admission log is not a regular file")
    if path.stat().st_size > 16 * 1024 * 1024:
        raise AdmissionError("admission log exceeds byte cap")
    records = _records_from_bytes(path.read_bytes())
    if len(records) != 1:
        raise AdmissionError(f"expected exactly one admission event, found {len(records)}")
    return validate_record(records[0], **kwargs)


def discover_fd(
    directory_fd: int,
    *,
    expected_device: int | None = None,
    expected_inode: int | None = None,
    **kwargs: str | None,
) -> dict[str, Any]:
    records = _records_from_bytes(
        _read_regular_at(directory_fd, "admission.jsonl", expected_device, expected_inode),
        allow_normalized=True,
    )
    if len(records) != 1:
        raise AdmissionError(f"expected exactly one admission event, found {len(records)}")
    return validate_record(records[0], **kwargs)


def validate_open_fd(file_fd: int, **kwargs: str | None) -> dict[str, Any]:
    """Validate the exact already-open admission file object.

    Callers that create the admission file must keep this descriptor open and
    pass it here; reopening ``admission.jsonl`` by name would reintroduce a
    same-UID unlink/replace window.
    """
    try:
        info = os.fstat(file_fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > 16 * 1024 * 1024:
            raise AdmissionError("admission descriptor is not a bounded regular file")
        os.lseek(file_fd, 0, os.SEEK_SET)
        chunks: list[bytes] = []
        remaining = info.st_size
        while remaining:
            chunk = os.read(file_fd, min(1024 * 1024, remaining))
            if not chunk:
                raise AdmissionError("admission descriptor ended during bounded read")
            chunks.append(chunk)
            remaining -= len(chunk)
        if os.fstat(file_fd).st_size != info.st_size:
            raise AdmissionError("admission descriptor changed during bounded read")
    except OSError as error:
        raise AdmissionError("admission descriptor is unreadable") from error
    records = _records_from_bytes(b"".join(chunks), allow_normalized=True)
    if len(records) != 1:
        raise AdmissionError(f"expected exactly one admission event, found {len(records)}")
    return validate_record(records[0], **kwargs)


def _write_summary_at(directory_fd: int, expected_device: int | None, expected_inode: int | None) -> None:
    if not hasattr(os, "O_NOFOLLOW"):
        raise AdmissionError("safe descriptor APIs are unavailable")
    directory_info = os.fstat(directory_fd)
    if not stat.S_ISDIR(directory_info.st_mode) or (
        expected_device is not None and directory_info.st_dev != expected_device
    ) or (expected_inode is not None and directory_info.st_ino != expected_inode):
        raise AdmissionError("summary directory identity changed")
    try:
        fd = os.open(
            "Summary.json",
            os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
            0o600,
            dir_fd=directory_fd,
        )
    except OSError as error:
        raise AdmissionError("summary output cannot be opened safely") from error
    try:
        payload = b"large-ref admission validated\n"
        offset = 0
        while offset < len(payload):
            offset += os.write(fd, payload[offset:])
        output_info = os.fstat(fd)
        if not stat.S_ISREG(output_info.st_mode) or output_info.st_size != len(payload):
            raise AdmissionError("summary output is incomplete")
    finally:
        os.close(fd)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("log", type=Path, nargs="?")
    parser.add_argument("--log-fd", type=int)
    parser.add_argument("--admission-fd", type=int)
    parser.add_argument("--summary-fd", type=int)
    parser.add_argument("--capture-device", type=int)
    parser.add_argument("--capture-inode", type=int)
    parser.add_argument("--expected-exe-sha256")
    parser.add_argument("--expected-address-library-sha256")
    parser.add_argument("--expected-target-input-sha256")
    parser.add_argument("--expected-case")
    parser.add_argument("--expected-worldspace")
    parser.add_argument("--expected-module-size", type=int)
    parser.add_argument("--expected-profile-id")
    parser.add_argument("--expected-profile-sha256")
    args = parser.parse_args(argv)
    try:
        kwargs = {
            "expected_exe": args.expected_exe_sha256,
            "expected_address_library": args.expected_address_library_sha256,
            "expected_target_input": args.expected_target_input_sha256,
            "expected_case": args.expected_case,
            "expected_worldspace": args.expected_worldspace,
            "expected_module_size": args.expected_module_size,
            "expected_profile_id": args.expected_profile_id,
            "expected_profile_sha256": args.expected_profile_sha256,
        }
        if args.admission_fd is not None:
            validate_open_fd(args.admission_fd, **kwargs)
        elif args.log_fd is not None:
            discover_fd(
                args.log_fd,
                expected_device=args.capture_device,
                expected_inode=args.capture_inode,
                **kwargs,
            )
        elif args.log is not None:
            discover(args.log, **kwargs)
        else:
            raise AdmissionError("an admission log path or held descriptor is required")
        if args.summary_fd is not None:
            _write_summary_at(args.summary_fd, args.capture_device, args.capture_inode)
    except (AdmissionError, OSError, UnicodeError) as error:
        print(f"admission validation failed: {error}", file=sys.stderr)
        return 1
    print("large-ref admission validated")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
