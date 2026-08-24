#!/usr/bin/env python3
"""Bounded synthetic BGSLargeRefData/BSTHashMap snapshot fixture.

This module is deliberately separate from ``rnam_freeze_snapshot.py``.  The
schema-1 sentinel transport remains the approved compatibility path; schema 2
here exercises the exact CommonLib container shape with a project-owned
non-contiguous fixture only.  It does not inspect a Skyrim/Wine process.
"""

from __future__ import annotations

import argparse
import ctypes
import hashlib
import importlib.util
import json
import os
import pathlib
import re
import signal
import struct
import sys
import time
from typing import Any, Iterable

ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT = pathlib.Path(__file__).resolve()
GRAPH_RECOVERY_SCRIPT = ROOT / "scripts" / "rnam-graph-thaw-recovery.py"
TRANSPORT_SPEC = importlib.util.spec_from_file_location(
    "ogc_rnam_transport_graph", ROOT / "tools" / "rnam_freeze_snapshot.py"
)
assert TRANSPORT_SPEC is not None and TRANSPORT_SPEC.loader is not None
TRANSPORT = importlib.util.module_from_spec(TRANSPORT_SPEC)
TRANSPORT_SPEC.loader.exec_module(TRANSPORT)

GRAPH_SCHEMA = 2
GRAPH_EVENT = "ogc-rnam-graph-snapshot"
GRAPH_FIXTURE_KIND = "ogc-rnam-graph-fixture"
GRAPH_LEASE_KIND = "ogc-rnam-graph-lease"
GRAPH_RESULT_NAME = "graph-result.json"
GRAPH_RECOVERY_NAME = "graph-recovery.json"
GRAPH_ARTIFACT_NAME = "graph-artifact.json"
GRAPH_SEMANTIC_NAME = "graph-semantic.jsonl"
GRAPH_RAW_NAME = "graph-snapshot.bin"
GRAPH_FIXTURE_NAME = "graph-fixture.json"
GRAPH_HARNESS_NAME = "graph-harness.json"
GRAPH_SENTINEL_NAME = "graph-sentinel"
MAX_GRAPH_READ = TRANSPORT.MAX_READ
MAX_GRAPH_SECTIONS = 64
MAX_GRAPH_SECTION = 256 * 1024
MAX_GRAPH_AGGREGATE = 1024 * 1024
MAX_GRAPH_CAPACITY = 4096
MAX_GRAPH_OCCUPIED = 4096
MAX_GRAPH_ARRAY_COUNT = 4096
MAX_GRAPH_FORM_IDS = 65536
MAX_GRAPH_JSON = 1024 * 1024
MAX_GRAPH_POINTER = (1 << 64) - 1
MAX_CANONICAL_LOW = 1 << 47
MIN_CANONICAL_HIGH = (1 << 64) - (1 << 47)
COMMONLIB_COMMIT = "b93280e832f263dbef44e44cbe2936622a02f91a"
COMMONLIB_LAYOUT = {
    "commit": COMMONLIB_COMMIT,
    "cell_id_size": 4,
    "large_ref_root_size": 0x90,
    "map_header_size": 0x30,
    "map_offsets": {"full": 0x00, "reverse": 0x30, "filtered": 0x60},
    "map_header_fields": {
        "capacity": 0x0C,
        "free": 0x10,
        "good": 0x14,
        "sentinel": 0x18,
        "entries": 0x28,
    },
    "entry_sizes": {"cell_form_ids": 0x18, "form_id_cell": 0x10},
    "entry_fields": {"cell_form_ids_next": 0x10, "form_id_cell_next": 0x08},
    "array_prefix_size": 4,
    "sentinel_bytes": "deadbeef",
}


class GraphError(TRANSPORT.TransportError):
    pass


def graph_fail(code: str, detail: str) -> GraphError:
    return GraphError(code, detail)


def _number(value: Any, *, minimum: int = 0, maximum: int = MAX_GRAPH_POINTER) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not minimum <= value <= maximum:
        raise graph_fail("graph-number", "numeric graph field is outside its bound")
    return value


def _hash(value: Any, label: str) -> str:
    if not isinstance(value, str) or re.fullmatch(r"[0-9a-f]{64}", value) is None:
        raise graph_fail("graph-hash", f"{label} is not a lowercase SHA-256")
    return value


def _canonical(address: int, *, alignment: int = 1) -> int:
    _number(address, minimum=1)
    if address < MAX_CANONICAL_LOW:
        pass
    elif address >= MIN_CANONICAL_HIGH:
        pass
    else:
        raise graph_fail("graph-pointer", "pointer is not canonical x86-64")
    if alignment > 1 and address % alignment:
        raise graph_fail("graph-pointer", "pointer is misaligned for its field")
    return address


def _range_end(address: int, size: int) -> int:
    _canonical(address)
    _number(size, minimum=1, maximum=MAX_GRAPH_SECTION)
    end = address + size
    if end > (1 << 64):
        raise graph_fail("graph-pointer-overflow", "pointer range overflows uint64")
    if address < MAX_CANONICAL_LOW and end > MAX_CANONICAL_LOW:
        raise graph_fail("graph-pointer", "pointer range crosses canonical address boundary")
    if address >= MIN_CANONICAL_HIGH and end > (1 << 64):
        raise graph_fail("graph-pointer", "high canonical pointer range overflows")
    return end


class GraphSection:
    def __init__(self, name: str, remote_address: int, data: bytes):
        self.name = name
        self.remote_address = remote_address
        self.data = data

    @property
    def size(self) -> int:
        return len(self.data)

    @property
    def sha256(self) -> str:
        return hashlib.sha256(self.data).hexdigest()

    def descriptor(self, local_offset: int) -> dict[str, Any]:
        return {
            "name": self.name,
            "remote_address": self.remote_address,
            "size": self.size,
            "local_offset": local_offset,
            "sha256": self.sha256,
        }


class GraphLimits:
    def __init__(
        self,
        maximum_sections: int = MAX_GRAPH_SECTIONS,
        maximum_section_bytes: int = MAX_GRAPH_SECTION,
        maximum_aggregate_bytes: int = MAX_GRAPH_AGGREGATE,
        maximum_capacity: int = MAX_GRAPH_CAPACITY,
        maximum_occupied: int = MAX_GRAPH_OCCUPIED,
        maximum_array_count: int = MAX_GRAPH_ARRAY_COUNT,
        maximum_form_ids: int = MAX_GRAPH_FORM_IDS,
        maximum_json_bytes: int = MAX_GRAPH_JSON,
    ):
        self.maximum_sections = maximum_sections
        self.maximum_section_bytes = maximum_section_bytes
        self.maximum_aggregate_bytes = maximum_aggregate_bytes
        self.maximum_capacity = maximum_capacity
        self.maximum_occupied = maximum_occupied
        self.maximum_array_count = maximum_array_count
        self.maximum_form_ids = maximum_form_ids
        self.maximum_json_bytes = maximum_json_bytes


def _crc32_commonlib(data: bytes) -> int:
    # CommonLib's GenerateCRC32 starts at zero and does not apply a final xor.
    table: list[int] = []
    for value in range(256):
        current = value
        for _ in range(8):
            current = (current >> 1) ^ (0xEDB88320 if current & 1 else 0)
        table.append(current)
    result = 0
    for value in data:
        result = (result >> 8) ^ table[(result ^ value) & 0xFF]
    return result


def _cell_bytes(cell: tuple[int, int]) -> bytes:
    x, y = cell
    if any(not isinstance(value, int) or isinstance(value, bool) or not -32768 <= value <= 32767 for value in (x, y)):
        raise graph_fail("graph-cell", "CellID coordinate is outside int16")
    # CommonLib CellID's declaration is (y, x), while semantic JSON is [x,y].
    return struct.pack("<hh", y, x)


def _cell_from_u32(value: int) -> tuple[int, int]:
    y, x = struct.unpack("<hh", struct.pack("<I", value))
    return x, y


def _cell_u32(cell: tuple[int, int]) -> int:
    return struct.unpack("<I", _cell_bytes(cell))[0]


def _check_sections(sections: Iterable[GraphSection], limits: GraphLimits) -> list[GraphSection]:
    values = list(sections)
    if not values or len(values) > limits.maximum_sections:
        raise graph_fail("graph-section-cap", "graph section count exceeds cap")
    total = 0
    ranges: list[tuple[int, int, str]] = []
    names: set[str] = set()
    for section in values:
        if not isinstance(section.name, str) or re.fullmatch(r"[A-Za-z0-9_.-]{1,96}", section.name) is None or section.name in names:
            raise graph_fail("graph-section", "section name is invalid or duplicated")
        names.add(section.name)
        if not isinstance(section.data, bytes) or not 0 < len(section.data) <= limits.maximum_section_bytes:
            raise graph_fail("graph-section-cap", "section size exceeds cap")
        _range_end(section.remote_address, len(section.data))
        if section.remote_address % 4:
            raise graph_fail("graph-pointer", "section address is not naturally aligned")
        total += len(section.data)
        if total > limits.maximum_aggregate_bytes:
            raise graph_fail("graph-aggregate-cap", "aggregate graph bytes exceed cap")
        ranges.append((section.remote_address, section.remote_address + len(section.data), section.name))
    for index, (start, end, name) in enumerate(ranges):
        for other_start, other_end, other_name in ranges[index + 1 :]:
            if start < other_end and other_start < end:
                raise graph_fail("graph-overlap", f"sections {name!r} and {other_name!r} overlap")
    return values


def _find_section(sections: list[GraphSection], address: int, size: int, alignment: int = 1) -> tuple[GraphSection, int]:
    _canonical(address, alignment=alignment)
    _range_end(address, size)
    for section in sections:
        end = section.remote_address + len(section.data)
        if section.remote_address <= address and address + size <= end:
            return section, address - section.remote_address
    raise graph_fail("graph-unreadable", "requested pointer range is outside captured sections")


def _read_image(sections: list[GraphSection], address: int, size: int, alignment: int = 1) -> bytes:
    section, offset = _find_section(sections, address, size, alignment)
    return section.data[offset : offset + size]


def _read_remote(
    pid: int,
    address: int,
    size: int,
    *,
    limits: GraphLimits,
    alignment: int = 1,
    before_chunk: Any = None,
    after_chunk: Any = None,
) -> bytes:
    _canonical(address, alignment=alignment)
    _range_end(address, size)
    if size <= 0 or size > limits.maximum_section_bytes:
        raise graph_fail("graph-read-cap", "individual graph read exceeds cap")
    result = bytearray()
    remaining = size
    cursor = address
    while remaining:
        chunk = min(remaining, MAX_GRAPH_READ)
        if before_chunk is not None:
            before_chunk()
        try:
            payload = TRANSPORT.process_vm_read(pid, cursor, chunk)
        except TRANSPORT.TransportError as error:
            if after_chunk is not None:
                after_chunk()
            raise graph_fail("graph-unreadable", error.detail) from error
        if after_chunk is not None:
            after_chunk()
        if not isinstance(payload, bytes) or len(payload) != chunk:
            raise graph_fail("graph-read-short", "process_vm_read returned a short or malformed graph chunk")
        result.extend(payload)
        cursor += chunk
        remaining -= chunk
    return bytes(result)


def _validate_header(raw: bytes, *, map_name: str, expected_sentinel: int | None = None, limits: GraphLimits) -> dict[str, int]:
    if len(raw) != 0x30:
        raise graph_fail("graph-header", "map header is truncated")
    pad00, pad08, capacity, free, good, sentinel, allocator_pad, entries = struct.unpack_from("<QIIIIQQQ", raw)
    if pad00 or pad08 or allocator_pad:
        raise graph_fail("graph-header", f"{map_name} header padding is nonzero")
    if expected_sentinel is not None and sentinel != expected_sentinel:
        raise graph_fail("graph-sentinel", f"{map_name} sentinel pointer is not the authenticated fixture sentinel")
    _canonical(sentinel, alignment=4)
    if capacity == 0:
        if free != 0 or good != 0 or entries != 0:
            raise graph_fail("graph-header", f"{map_name} empty map form is inconsistent")
    else:
        if capacity > limits.maximum_capacity or capacity & (capacity - 1):
            raise graph_fail("graph-capacity", f"{map_name} capacity is not a bounded power of two")
        if capacity > limits.maximum_occupied:
            raise graph_fail("graph-occupied-cap", f"{map_name} capacity exceeds the occupied-entry budget")
        if free > capacity or good >= capacity:
            raise graph_fail("graph-header", f"{map_name} free/good is outside capacity")
        if entries == 0:
            raise graph_fail("graph-pointer", f"{map_name} nonempty map has a null entries pointer")
        _canonical(entries, alignment=8)
        _range_end(entries, capacity * (0x10 if map_name == "reverse" else 0x18))
    return {"capacity": capacity, "free": free, "good": good, "sentinel": sentinel, "entries": entries}


def _validate_chain(
    raw: bytes,
    header: dict[str, int],
    *,
    map_name: str,
    sentinel: int,
    limits: GraphLimits,
) -> list[tuple[int, Any, int]]:
    capacity = header["capacity"]
    if capacity == 0:
        return []
    stride = 0x10 if map_name == "reverse" else 0x18
    if len(raw) != capacity * stride:
        raise graph_fail("graph-entries", f"{map_name} entry array size is inconsistent")
    occupied: list[tuple[int, Any, int]] = []
    for index in range(capacity):
        offset = index * stride
        if map_name == "reverse":
            key, value, next_ptr = struct.unpack_from("<IIQ", raw, offset)
            semantic: Any = (key, _cell_from_u32(value))
        else:
            key_u32 = struct.unpack_from("<I", raw, offset)[0]
            value = struct.unpack_from("<Q", raw, offset + 8)[0]
            next_ptr = struct.unpack_from("<Q", raw, offset + 16)[0]
            semantic = (_cell_from_u32(key_u32), value)
        if next_ptr == 0:
            continue
        if next_ptr == sentinel:
            pass
        else:
            _canonical(next_ptr, alignment=8)
            start = header["entries"]
            if next_ptr < start or next_ptr >= start + capacity * stride or (next_ptr - start) % stride:
                raise graph_fail("graph-next", f"{map_name} chain pointer is outside the exact entry array")
        if map_name != "reverse":
            _canonical(value, alignment=4)
        occupied.append((index, semantic, next_ptr))
    expected_occupied = capacity - header["free"]
    if expected_occupied != len(occupied) or len(occupied) > limits.maximum_occupied:
        raise graph_fail("graph-occupied", f"{map_name} occupied count disagrees with free/capacity")
    # CommonLib's iterator is physical array order; chains additionally need
    # to be complete, finite, and rooted at the CRC bucket used by find().
    by_slot = {index: (semantic, next_ptr) for index, semantic, next_ptr in occupied}
    visited: set[int] = set()
    for index, semantic, _next_ptr in occupied:
        key = semantic[0] if map_name == "reverse" else _cell_u32(semantic[0])
        home = _crc32_commonlib(struct.pack("<I", key)) & (capacity - 1)
        if home != index and home not in by_slot:
            raise graph_fail("graph-chain", f"{map_name} entry is not rooted in a live home bucket")
    roots = {
        index
        for index, (semantic, _next_ptr) in by_slot.items()
        if (_crc32_commonlib(struct.pack("<I", semantic[0] if map_name == "reverse" else _cell_u32(semantic[0]))) & (capacity - 1)) == index
    }
    for home in sorted(roots):
        current = home
        chain_seen: set[int] = set()
        while True:
            if current in chain_seen:
                raise graph_fail("graph-cycle", f"{map_name} chain contains a cycle")
            chain_seen.add(current)
            visited.add(current)
            semantic, next_ptr = by_slot[current]
            key = semantic[0] if map_name == "reverse" else _cell_u32(semantic[0])
            expected_home = _crc32_commonlib(struct.pack("<I", key)) & (capacity - 1)
            if expected_home != home:
                raise graph_fail("graph-chain", f"{map_name} chain key hashes to another bucket")
            if next_ptr == sentinel:
                break
            current = (next_ptr - header["entries"]) // stride
            if current not in by_slot:
                raise graph_fail("graph-next", f"{map_name} chain points at a free entry")
    if visited != set(by_slot):
        raise graph_fail("graph-chain", f"{map_name} has an unreachable occupied entry")
    return occupied


def _capture_dynamic_graph(
    root_address: int,
    *,
    read: Any,
    revalidate: Any,
    limits: GraphLimits = GraphLimits(),
) -> tuple[list[GraphSection], int, list[dict[str, int]], dict[str, list[tuple[int, Any, int]]]]:
    """Capture a graph by following pointers from the frozen root image.

    ``read`` receives only an address and exact byte count.  In particular,
    this function has no child-range allowlist or section manifest input.  A
    caller supplies the identity/freeze revalidator; it is called immediately
    before and after every remote read.  The returned sections are evidence
    discovered from the image and are not inputs to traversal.
    """
    sections: list[GraphSection] = []
    aggregate = 0

    def stage(name: str, address: int, size: int, *, alignment: int = 1) -> bytes:
        nonlocal aggregate
        _canonical(address, alignment=alignment)
        _range_end(address, size)
        if size <= 0 or size > limits.maximum_section_bytes:
            raise graph_fail("graph-read-cap", "individual graph read exceeds cap")
        if len(sections) + 1 > limits.maximum_sections:
            raise graph_fail("graph-section-cap", "graph section count exceeds cap before remote read")
        aggregate += size
        if aggregate > limits.maximum_aggregate_bytes:
            raise graph_fail("graph-aggregate-cap", "aggregate remote read exceeds cap")
        revalidate()
        payload = read(address, size)
        if not isinstance(payload, bytes) or len(payload) != size:
            raise graph_fail("graph-read-short", f"remote read for {name} was short or malformed")
        revalidate()
        section = GraphSection(name, address, payload)
        _check_sections([*sections, section], limits)
        sections.append(section)
        return payload

    root_payload = stage("root", root_address, 0x90, alignment=16)
    headers: dict[str, dict[str, int]] = {}
    map_specs = (("full", 0x00), ("reverse", 0x30), ("filtered", 0x60))
    sentinel_address: int | None = None
    for map_name, offset in map_specs:
        header = _validate_header(root_payload[offset : offset + 0x30], map_name=map_name, limits=limits)
        headers[map_name] = header
        if sentinel_address is None:
            sentinel_address = header["sentinel"]
        elif sentinel_address != header["sentinel"]:
            raise graph_fail("graph-sentinel", "map headers do not share one sentinel pointer")
    assert sentinel_address is not None
    sentinel_payload = stage(GRAPH_SENTINEL_NAME, sentinel_address, 4, alignment=4)
    if sentinel_payload != bytes.fromhex(COMMONLIB_LAYOUT["sentinel_bytes"]):
        raise graph_fail("graph-sentinel", "fixture sentinel bytes are not DE AD BE EF")

    entry_payloads: dict[str, bytes] = {}
    for map_name, _offset in map_specs:
        header = headers[map_name]
        if header["capacity"] == 0:
            entry_payloads[map_name] = b""
            continue
        stride = 0x10 if map_name == "reverse" else 0x18
        size = header["capacity"] * stride
        entry_payloads[map_name] = stage(f"{map_name}-entries", header["entries"], size, alignment=8)

    occupied: dict[str, list[tuple[int, Any, int]]] = {}
    occupied_total = 0
    for map_name, _offset in map_specs:
        header = headers[map_name]
        entries = _validate_chain(entry_payloads[map_name], header, map_name=map_name, sentinel=sentinel_address, limits=limits)
        occupied[map_name] = entries
        occupied_total += len(entries)
        if occupied_total > limits.maximum_occupied:
            raise graph_fail("graph-occupied-cap", "aggregate occupied entries exceed cap")
    seen_arrays: set[int] = set()
    total_form_ids = len(occupied["reverse"])
    if total_form_ids > limits.maximum_form_ids:
        raise graph_fail("graph-form-id-cap", "aggregate FormID count exceeds cap")
    for map_name, _offset in map_specs:
        entries = occupied[map_name]
        if map_name == "reverse":
            continue
        for slot, semantic, _next_ptr in entries:
            _cell, array_pointer = semantic
            _canonical(array_pointer, alignment=4)
            if array_pointer in seen_arrays:
                raise graph_fail("graph-alias", "count-prefixed FormID arrays alias")
            seen_arrays.add(array_pointer)
            prefix = stage(f"{map_name}-array-{slot}-prefix", array_pointer, 4, alignment=4)
            count = struct.unpack("<I", prefix)[0]
            if count > limits.maximum_array_count:
                raise graph_fail("graph-array-cap", "count-prefixed FormID array exceeds cap")
            total_form_ids += count
            if total_form_ids > limits.maximum_form_ids:
                raise graph_fail("graph-form-id-cap", "aggregate FormID count exceeds cap")
            required = 4 + count * 4
            if required > limits.maximum_section_bytes:
                raise graph_fail("graph-array-cap", "count-prefixed FormID array exceeds section cap")
            payload = b""
            if count:
                payload = stage(f"{map_name}-array-{slot}-payload", array_pointer + 4, count * 4, alignment=4)
            values = prefix + payload
            # Prefix and payload are read separately for bounded pointer
            # chasing, but replay retains one exact count-prefixed section.
            sections[-(2 if count else 1) :] = []
            section = GraphSection(f"{map_name}-array-{slot}", array_pointer, values)
            _check_sections([*sections, section], limits)
            sections.append(section)
            if any(value == 0 for value in struct.unpack_from(f"<{count}I", values, 4)):
                raise graph_fail("graph-form-id", "count-prefixed array contains a null FormID")
    _check_sections(sections, limits)
    return sections, aggregate, [headers[name] for name, _ in map_specs], occupied


def _decode_array(
    sections: list[GraphSection],
    pointer: int,
    *,
    limits: GraphLimits,
    seen_arrays: set[int],
) -> list[int]:
    _canonical(pointer, alignment=4)
    if pointer in seen_arrays:
        raise graph_fail("graph-alias", "count-prefixed FormID arrays alias")
    seen_arrays.add(pointer)
    prefix = _read_image(sections, pointer, 4, alignment=4)
    count = struct.unpack("<I", prefix)[0]
    if count > limits.maximum_array_count:
        raise graph_fail("graph-array-cap", "count-prefixed FormID array exceeds cap")
    required = 4 + count * 4
    try:
        section, offset = _find_section(sections, pointer, required, alignment=4)
    except GraphError as error:
        if error.code == "graph-unreadable":
            raise graph_fail("graph-array-size", "count-prefixed FormID array is truncated") from error
        raise
    if offset != 0 or len(section.data) != required:
        raise graph_fail("graph-array-size", "count-prefixed FormID array is truncated or oversized")
    # A payload must be its own captured range.  Accepting a count-prefixed
    # view into the root, an entry array, or the sentinel would turn a
    # malformed pointer into an implicit alias of structural bytes.
    if section.name == "root" or section.name == GRAPH_SENTINEL_NAME or section.name.endswith("-entries"):
        raise graph_fail("graph-alias", "count-prefixed FormID array aliases graph structure")
    values = list(struct.unpack_from(f"<{count}I", section.data, 4)) if count else []
    if any(value == 0 for value in values):
        raise graph_fail("graph-form-id", "count-prefixed array contains a null FormID")
    return values


def _bucket_record(cell: tuple[int, int], values: list[int], iteration: int) -> dict[str, Any]:
    return {"cell": [cell[0], cell[1]], "form_ids": values, "iteration": iteration}


def _reverse_record(form_id: int, cell: tuple[int, int], iteration: int) -> dict[str, Any]:
    return {"form_id": form_id, "containing_cell": [cell[0], cell[1]], "iteration": iteration}


def decode_graph_image(
    root_address: int,
    sections: Iterable[GraphSection],
    *,
    sentinel_address: int,
    limits: GraphLimits = GraphLimits(),
    validate_semantic: bool = True,
) -> dict[str, Any]:
    """Decode one authenticated graph image without following unlisted memory."""
    checked = _check_sections(sections, limits)
    root_section, root_offset = _find_section(checked, root_address, 0x90, alignment=16)
    if root_section.name != "root" or root_offset != 0 or len(root_section.data) != 0x90:
        raise graph_fail("graph-root", "root pointer does not identify the exact root section")
    root = root_section.data
    _canonical(sentinel_address, alignment=4)
    sentinel_section, sentinel_offset = _find_section(checked, sentinel_address, 4, alignment=4)
    if sentinel_section.name != GRAPH_SENTINEL_NAME or sentinel_offset != 0 or len(sentinel_section.data) != 4:
        raise graph_fail("graph-sentinel", "sentinel pointer does not identify the exact sentinel section")
    sentinel = sentinel_section.data
    if sentinel != bytes.fromhex(COMMONLIB_LAYOUT["sentinel_bytes"]):
        raise graph_fail("graph-sentinel", "fixture sentinel bytes are not DE AD BE EF")
    map_specs = (("full", 0x00, "cell_form_ids"), ("reverse", 0x30, "form_id_cell"), ("filtered", 0x60, "cell_form_ids"))
    maps: dict[str, Any] = {}
    seen_arrays: set[int] = set()
    seen_entries: set[int] = set()
    total_form_ids = 0
    occupied_total = 0
    section_descriptors: list[dict[str, Any]] = []
    local_offset = 0
    for map_name, offset, _shape in map_specs:
        header_raw = root[offset : offset + 0x30]
        header = _validate_header(header_raw, map_name=map_name, expected_sentinel=sentinel_address, limits=limits)
        if header["capacity"] == 0:
            occupied: list[tuple[int, Any, int]] = []
        else:
            stride = 0x10 if map_name == "reverse" else 0x18
            if header["entries"] in seen_entries:
                raise graph_fail("graph-alias", f"{map_name} entry array aliases another map")
            seen_entries.add(header["entries"])
            entries_raw = _read_image(checked, header["entries"], header["capacity"] * stride, alignment=8)
            occupied = _validate_chain(entries_raw, header, map_name=map_name, sentinel=sentinel_address, limits=limits)
        occupied_total += len(occupied)
        if occupied_total > limits.maximum_occupied:
            raise graph_fail("graph-occupied-cap", "aggregate occupied entries exceed cap")
        if map_name == "reverse":
            raw_entries = []
            for iteration, (_slot, semantic, _next_ptr) in enumerate(occupied):
                form_id, cell = semantic
                if form_id == 0:
                    raise graph_fail("graph-form-id", "reverse map contains null FormID")
                raw_entries.append(_reverse_record(form_id, cell, iteration))
            maps[map_name] = {"iteration": raw_entries, "canonical": sorted(raw_entries, key=lambda item: item["form_id"])}
            total_form_ids += len(raw_entries)
        else:
            raw_buckets = []
            for iteration, (_slot, semantic, _next_ptr) in enumerate(occupied):
                cell, array_pointer = semantic
                values = _decode_array(checked, array_pointer, limits=limits, seen_arrays=seen_arrays)
                total_form_ids += len(values)
                if total_form_ids > limits.maximum_form_ids:
                    raise graph_fail("graph-form-id-cap", "aggregate FormID count exceeds cap")
                raw_buckets.append(_bucket_record(cell, values, iteration))
            maps[map_name] = {"iteration": raw_buckets, "canonical": sorted(raw_buckets, key=lambda item: (tuple(item["cell"]), item["form_ids"]))}
        if total_form_ids > limits.maximum_form_ids:
            raise graph_fail("graph-form-id-cap", "aggregate FormID count exceeds cap")
    if total_form_ids > limits.maximum_form_ids:
        raise graph_fail("graph-form-id-cap", "aggregate FormID count exceeds cap")
    # Preserve the exact captured section order and local offsets for attestation.
    for section in checked:
        section_descriptors.append(section.descriptor(local_offset))
        local_offset += section.size
    aggregate = b"".join(section.data for section in checked)
    artifact = {
        "schema": GRAPH_SCHEMA,
        "decode_schema": 1,
        "layout": COMMONLIB_LAYOUT,
        "root_address": root_address,
        "sections": section_descriptors,
        "aggregate_size": len(aggregate),
        "aggregate_sha256": hashlib.sha256(aggregate).hexdigest(),
        "maps": maps,
    }
    if validate_semantic:
        # Reuse the existing runtime-map contract.  This is deliberately a
        # validator call, not a second semantic model: duplicate keys,
        # malformed raw iteration, and canonical-order mismatches fail here.
        semantic_summary = summarize_semantic(maps, case_id="fixture-order-a")
        artifact["semantic"] = semantic_summary["record"]
        artifact["canonical_content_sha256"] = semantic_summary["canonical_content_sha256"]
    return artifact


def _semantic_record(maps: dict[str, Any], *, case_id: str = "fixture-order-a") -> dict[str, Any]:
    # Hashes are synthetic identity placeholders; the existing semantic
    # validator intentionally validates format and map meaning only.
    record = {
        "schema": 1,
        "event": "large-ref-merge-capture",
        "status": "ready",
        "runtime": "1.6.1170.0",
        "phase": "kDataLoaded-read-only-before-cell-attachment",
        "executable_sha256": "0" * 64,
        "address_library_sha256": "0" * 64,
        "plugin_sha256": "0" * 64,
        "case_id": case_id,
        "worldspace_form_id": "00037EDF",
        "maps": maps,
    }
    return record


def summarize_semantic(maps: dict[str, Any], *, case_id: str) -> dict[str, Any]:
    spec = importlib.util.spec_from_file_location("ogc_large_ref_summarizer", ROOT / "tools" / "summarize_large_ref_runtime_capture.py")
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    record = _semantic_record(maps, case_id=case_id)
    normalized = module.validate_record(record)
    digest = lambda value: hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":")).encode("utf-8")).hexdigest()
    # The existing validator intentionally retains each raw item's iteration
    # marker in its canonical view.  That is useful provenance, but it makes
    # the validator digest order-sensitive.  Also expose a content-only
    # canonical digest, with those raw-order markers removed, so equivalent
    # ASLR/order fixtures have a stable semantic identity without changing the
    # established schema-1 contract.
    canonical_content = {
        "full": [{key: value for key, value in item.items() if key != "iteration"} for item in normalized["canonical"]["full"]],
        "reverse": [{key: value for key, value in item.items() if key != "iteration"} for item in normalized["canonical"]["reverse"]],
        "filtered": [{key: value for key, value in item.items() if key != "iteration"} for item in normalized["canonical"]["filtered"]],
    }
    return {"record": record, "canonical_sha256": digest(normalized["canonical"]), "canonical_content_sha256": digest(canonical_content), "iteration_sha256": digest(normalized["iteration"]), "canonical": normalized["canonical"], "canonical_content": canonical_content, "iteration": normalized["iteration"]}


def _alloc(payload: bytes) -> tuple[ctypes.Array[ctypes.c_char], int]:
    buffer = ctypes.create_string_buffer(payload, len(payload))
    address = ctypes.addressof(buffer)
    return buffer, address


def _build_map(
    map_name: str,
    entries: list[tuple[Any, Any]],
    *,
    sentinel_address: int,
    order_reverse: bool,
) -> tuple[ctypes.Array[ctypes.c_char], int, list[tuple[str, ctypes.Array[ctypes.c_char], int]]]:
    capacity = 8
    stride = 0x10 if map_name == "reverse" else 0x18
    insertion = list(reversed(entries)) if order_reverse else list(entries)
    slots: list[tuple[Any, Any] | None] = [None] * capacity
    chains: dict[int, list[int]] = {}
    good = 0
    for key, value in insertion:
        key_bytes = struct.pack("<I", key if map_name == "reverse" else _cell_u32(key))
        home = _crc32_commonlib(key_bytes) & (capacity - 1)
        if slots[home] is None:
            slot = home
            chains.setdefault(home, []).append(slot)
        else:
            while slots[good] is not None:
                good = (good + 1) & (capacity - 1)
            slot = good
            chains.setdefault(home, []).append(slot)
        slots[slot] = (key, value)
    arrays: list[tuple[str, ctypes.Array[ctypes.c_char], int]] = []
    raw = bytearray(capacity * stride)
    for slot, item in enumerate(slots):
        offset = slot * stride
        if item is None:
            continue
        key, value = item
        if map_name == "reverse":
            struct.pack_into("<II", raw, offset, key, _cell_u32(value))
        else:
            values = bytes(struct.pack(f"<{len(value)}I", *value)) if value else b""
            payload = struct.pack("<I", len(value)) + values
            array_buffer, array_address = _alloc(payload)
            array_name = f"{map_name}-array-{slot}"
            arrays.append((array_name, array_buffer, array_address))
            struct.pack_into("<I", raw, offset, _cell_u32(key))
            struct.pack_into("<Q", raw, offset + 8, array_address)
        chain = next((chain for chain in chains.values() if slot in chain), None)
        assert chain is not None
        chain_index = chain.index(slot)
        next_address = sentinel_address if chain_index + 1 == len(chain) else 0
        if next_address == 0:
            next_slot = chain[chain_index + 1]
            next_address = 0  # patched after entries address is known
        struct.pack_into("<Q", raw, offset + (8 if map_name == "reverse" else 16), next_address)
    # Allocate once, then patch in place.  Replacing a ctypes buffer after
    # writing pointers would invalidate those pointers when its address moves.
    entry_buffer, entry_address = _alloc(bytes(raw))
    patched = bytearray(raw)
    for chain in chains.values():
        for index, slot in enumerate(chain):
            next_address = sentinel_address if index + 1 == len(chain) else entry_address + chain[index + 1] * stride
            struct.pack_into("<Q", patched, slot * stride + (8 if map_name == "reverse" else 16), next_address)
    ctypes.memmove(entry_address, bytes(patched), len(patched))
    return entry_buffer, entry_address, arrays


class GraphFixture:
    """Owns all independent buffers until the fixture process exits."""

    def __init__(self, order: str):
        if order not in {"order-a", "order-b"}:
            raise graph_fail("graph-order", "fixture order is not allowlisted")
        self.order = order
        self._buffers: list[ctypes.Array[ctypes.c_char]] = []
        self._sections: list[GraphSection] = []
        sentinel_buffer, sentinel_address = _alloc(bytes.fromhex("deadbeef"))
        self._buffers.append(sentinel_buffer)
        self.sentinel_address = sentinel_address
        cells = [(-20, -20), (-11, -20), (5, -20)]
        forms = [1, 13, 21, 34]
        full = [(cells[0], [forms[0], forms[1]]), (cells[1], [forms[2]]), (cells[2], [forms[3]])]
        reverse = [(forms[0], cells[0]), (forms[1], cells[0]), (forms[2], cells[1]), (forms[3], cells[2])]
        filtered = list(full)
        reverse_order = order == "order-b"
        map_buffers: dict[str, tuple[ctypes.Array[ctypes.c_char], int, list[tuple[str, ctypes.Array[ctypes.c_char], int]]]] = {}
        for name, values in (("full", full), ("reverse", reverse), ("filtered", filtered)):
            map_buffers[name] = _build_map(name, values, sentinel_address=sentinel_address, order_reverse=reverse_order)
            self._buffers.append(map_buffers[name][0])
            self._buffers.extend(item[1] for item in map_buffers[name][2])
        root = bytearray(0x90)
        for index, name in enumerate(("full", "reverse", "filtered")):
            entry_buffer, entry_address, arrays = map_buffers[name]
            capacity = 8
            free = capacity - len(full if name != "reverse" else reverse)
            good = 2
            struct.pack_into("<QIIIIQQQ", root, index * 0x30, 0, 0, capacity, free, good, sentinel_address, 0, entry_address)
        root_buffer, root_address = _alloc(bytes(root))
        self._buffers.append(root_buffer)
        self.root_address = root_address
        self._sections.append(GraphSection("root", root_address, bytes(root_buffer.raw)))
        self._sections.append(GraphSection(GRAPH_SENTINEL_NAME, sentinel_address, bytes(sentinel_buffer.raw)))
        for name in ("full", "reverse", "filtered"):
            entry_buffer, entry_address, arrays = map_buffers[name]
            self._sections.append(GraphSection(f"{name}-entries", entry_address, bytes(entry_buffer.raw)))
            for array_name, array_buffer, array_address in arrays:
                self._sections.append(GraphSection(array_name, array_address, bytes(array_buffer.raw)))
        _check_sections(self._sections, GraphLimits())

    @property
    def sections(self) -> list[GraphSection]:
        return list(self._sections)

    def semantic(self) -> dict[str, Any]:
        decoded = decode_graph_image(self.root_address, self.sections, sentinel_address=self.sentinel_address)
        return decoded["semantic"]

    def metadata(self, nonce: str, pid: int) -> dict[str, Any]:
        starttime = TRANSPORT.proc_starttime(pid)
        executable = TRANSPORT.proc_exe(pid)
        return {
            "schema": GRAPH_SCHEMA,
            "kind": GRAPH_FIXTURE_KIND,
            "nonce": nonce,
            "pid": pid,
            "starttime": starttime,
            "uid": os.getuid(),
            "executable": str(executable),
            "executable_sha256": TRANSPORT.sha256_file(executable),
            "fixture": str(SCRIPT),
            "fixture_sha256": TRANSPORT.sha256_file(SCRIPT),
            "case_id": f"fixture-{self.order}",
            "worldspace_form_id": "00037EDF",
            "root_address": self.root_address,
            "root_size": 0x90,
            "layout": COMMONLIB_LAYOUT,
        }


def _strict_graph_metadata(metadata: dict[str, Any], *, nonce: str, pid: int, expected_executable: str, expected_script: str, expected_exe_hash: str, expected_script_hash: str) -> tuple[int, str]:
    required = {"schema", "kind", "nonce", "pid", "starttime", "uid", "executable", "executable_sha256", "fixture", "fixture_sha256", "case_id", "worldspace_form_id", "root_address", "root_size", "layout"}
    if set(metadata) != required or metadata.get("schema") != GRAPH_SCHEMA or metadata.get("kind") != GRAPH_FIXTURE_KIND:
        raise graph_fail("graph-fixture-protocol", "graph fixture metadata schema/keys changed")
    if metadata["nonce"] != nonce or metadata["pid"] != pid or TRANSPORT.proc_starttime(pid) != metadata["starttime"]:
        raise graph_fail("graph-fixture-identity", "graph fixture PID/starttime/nonce mismatch")
    if _number(metadata["uid"], maximum=2**31 - 1) != os.getuid() or TRANSPORT.proc_uid(pid) != os.getuid():
        raise graph_fail("graph-fixture-uid", "graph fixture UID mismatch")
    executable = pathlib.Path(metadata["executable"])
    if executable != pathlib.Path(expected_executable) or TRANSPORT.proc_exe(pid) != executable or metadata["executable_sha256"] != expected_exe_hash or TRANSPORT.sha256_file(executable) != expected_exe_hash:
        raise graph_fail("graph-fixture-executable", "graph fixture executable identity mismatch")
    fixture = pathlib.Path(metadata["fixture"])
    if fixture != pathlib.Path(expected_script) or metadata["fixture_sha256"] != expected_script_hash or TRANSPORT.sha256_file(fixture) != expected_script_hash:
        raise graph_fail("graph-fixture-script", "graph fixture script identity mismatch")
    if metadata["case_id"] not in {"fixture-order-a", "fixture-order-b"} or metadata["worldspace_form_id"] != "00037EDF" or metadata["layout"] != COMMONLIB_LAYOUT:
        raise graph_fail("graph-fixture-layout", "graph fixture layout identity changed")
    root = _number(metadata["root_address"], minimum=1)
    if metadata["root_size"] != 0x90:
        raise graph_fail("graph-root", "graph root size changed")
    return root, metadata["case_id"]


def _json_frame(value: dict[str, Any]) -> bytes:
    payload = (json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    if len(payload) > MAX_GRAPH_JSON:
        raise graph_fail("graph-json-cap", "graph JSON artifact exceeds cap")
    return payload


def _write_graph_result(fd: int, result: dict[str, Any]) -> None:
    TRANSPORT.write_exclusive(fd, GRAPH_RESULT_NAME, _json_frame(result))


def read_graph_artifact(fd: int, result: dict[str, Any]) -> dict[str, Any]:
    """Reopen, attest, replay, and decode the immutable raw graph snapshot."""
    artifact, info, artifact_payload = TRANSPORT.read_private_json_attested(fd, GRAPH_ARTIFACT_NAME)
    required = {"schema", "event", "status", "nonce", "target_pid", "target_starttime", "target_uid", "target_unit", "reader_unit", "target_cgroup", "root_address", "sentinel_address", "decode_schema", "sections", "aggregate_size", "aggregate_sha256", "canonical_sha256", "canonical_content_sha256", "iteration_sha256", "semantic", "raw_snapshot", "remote_read_bytes"}
    if set(artifact) != required or artifact.get("schema") != GRAPH_SCHEMA or artifact.get("event") != GRAPH_EVENT or artifact.get("status") != "captured" or artifact.get("decode_schema") != 1:
        raise graph_fail("graph-artifact-protocol", "graph artifact schema changed")
    if not isinstance(artifact["nonce"], str) or re.fullmatch(r"[A-Za-z0-9_-]{1,64}", artifact["nonce"]) is None:
        raise graph_fail("graph-artifact-identity", "graph operation nonce is malformed")
    _number(artifact["target_pid"], minimum=1, maximum=2**31 - 1)
    _number(artifact["target_starttime"], minimum=1, maximum=MAX_GRAPH_POINTER)
    _number(artifact["target_uid"], minimum=0, maximum=2**31 - 1)
    if artifact["target_uid"] != os.getuid() or not TRANSPORT.unit_ok(artifact["target_unit"], TRANSPORT.TARGET_RE) or not TRANSPORT.unit_ok(artifact["reader_unit"], TRANSPORT.READER_RE):
        raise graph_fail("graph-artifact-identity", "graph target identity is not allowlisted")
    target_cgroup = artifact["target_cgroup"]
    if not isinstance(target_cgroup, dict) or set(target_cgroup) != {"path", "device", "inode"} or target_cgroup["path"] != TRANSPORT.expected_cgroup_path(artifact["target_unit"]):
        raise graph_fail("graph-artifact-identity", "graph target cgroup path is not allowlisted")
    _number(target_cgroup["device"], minimum=0, maximum=2**63 - 1)
    _number(target_cgroup["inode"], minimum=0, maximum=2**63 - 1)
    artifact_identity = result.get("artifact")
    if not isinstance(artifact_identity, dict) or set(artifact_identity) != {"name", "device", "inode", "size", "sha256"} or artifact_identity.get("name") != GRAPH_ARTIFACT_NAME or (info.st_dev, info.st_ino, info.st_size) != (artifact_identity.get("device"), artifact_identity.get("inode"), artifact_identity.get("size")) or hashlib.sha256(artifact_payload).hexdigest() != artifact_identity.get("sha256"):
        raise graph_fail("graph-artifact-identity", "graph artifact file identity changed")
    semantic_identity = result.get("semantic_artifact")
    if not isinstance(semantic_identity, dict) or set(semantic_identity) != {"name", "device", "inode", "size", "sha256"} or semantic_identity.get("name") != GRAPH_SEMANTIC_NAME:
        raise graph_fail("graph-artifact-identity", "semantic artifact identity is missing")
    semantic_record, semantic_info, semantic_payload = TRANSPORT.read_private_json_attested(fd, GRAPH_SEMANTIC_NAME)
    if (semantic_info.st_dev, semantic_info.st_ino, semantic_info.st_size) != (semantic_identity.get("device"), semantic_identity.get("inode"), semantic_identity.get("size")) or hashlib.sha256(semantic_payload).hexdigest() != semantic_identity.get("sha256") or semantic_record != artifact["semantic"]:
        raise graph_fail("graph-artifact-identity", "semantic artifact changed during acceptance")
    raw_identity = artifact.get("raw_snapshot")
    if not isinstance(raw_identity, dict) or set(raw_identity) != {"name", "device", "inode", "size", "sha256"} or raw_identity.get("name") != GRAPH_RAW_NAME:
        raise graph_fail("graph-raw-identity", "raw snapshot identity is missing")
    for key in ("device", "inode"):
        _number(raw_identity[key], minimum=0, maximum=2**63 - 1)
    _number(raw_identity["size"], minimum=1, maximum=MAX_GRAPH_AGGREGATE)
    _hash(raw_identity["sha256"], "raw snapshot sha256")
    if result.get("raw_snapshot") != raw_identity:
        raise graph_fail("graph-raw-identity", "raw snapshot identity changed in result")
    try:
        raw_payload, raw_info = TRANSPORT.read_private_bytes(fd, GRAPH_RAW_NAME, MAX_GRAPH_AGGREGATE)
    except TRANSPORT.TransportError as error:
        raise graph_fail("graph-raw-identity", error.detail) from error
    if (raw_info.st_dev, raw_info.st_ino, raw_info.st_size) != (raw_identity.get("device"), raw_identity.get("inode"), raw_identity.get("size")) or hashlib.sha256(raw_payload).hexdigest() != raw_identity.get("sha256"):
        raise graph_fail("graph-raw-identity", "raw snapshot changed during acceptance")
    for key in ("nonce", "target_pid", "target_starttime", "target_uid", "target_unit", "reader_unit", "root_address", "sentinel_address", "aggregate_size", "aggregate_sha256", "canonical_sha256", "canonical_content_sha256", "iteration_sha256", "remote_read_bytes"):
        if artifact.get(key) != result.get(key):
            raise graph_fail("graph-artifact-identity", f"graph artifact {key} does not match result")
    if artifact.get("target_cgroup") != result.get("target_cgroup"):
        raise graph_fail("graph-artifact-identity", "graph target cgroup binding changed")
    for key in ("aggregate_sha256", "canonical_sha256", "canonical_content_sha256", "iteration_sha256"):
        _hash(artifact[key], key)
    _number(artifact["aggregate_size"], minimum=1, maximum=MAX_GRAPH_AGGREGATE)
    _number(artifact["remote_read_bytes"], minimum=1, maximum=MAX_GRAPH_AGGREGATE)
    if artifact["remote_read_bytes"] < artifact["aggregate_size"]:
        raise graph_fail("graph-read-cap", "remote read accounting is below retained bytes")
    if artifact["aggregate_size"] != len(raw_payload) or artifact["aggregate_sha256"] != hashlib.sha256(raw_payload).hexdigest() or raw_identity["size"] != len(raw_payload) or raw_identity["sha256"] != artifact["aggregate_sha256"]:
        raise graph_fail("graph-raw-integrity", "raw snapshot aggregate does not match artifact")
    sections = artifact["sections"]
    if not isinstance(sections, list) or not sections or len(sections) > MAX_GRAPH_SECTIONS:
        raise graph_fail("graph-artifact-sections", "graph artifact section list is outside its cap")
    replay: list[GraphSection] = []
    expected_offset = 0
    for descriptor in sections:
        if not isinstance(descriptor, dict) or set(descriptor) != {"name", "remote_address", "size", "local_offset", "sha256"}:
            raise graph_fail("graph-artifact-sections", "graph artifact section descriptor changed")
        name = descriptor["name"]
        if not isinstance(name, str) or re.fullmatch(r"[A-Za-z0-9_.-]{1,96}", name) is None:
            raise graph_fail("graph-artifact-sections", "graph artifact section name is malformed")
        address = _canonical(_number(descriptor["remote_address"], minimum=1), alignment=4)
        size = _number(descriptor["size"], minimum=1, maximum=MAX_GRAPH_SECTION)
        local_offset = _number(descriptor["local_offset"], minimum=0, maximum=MAX_GRAPH_AGGREGATE)
        if local_offset != expected_offset or local_offset + size > len(raw_payload):
            raise graph_fail("graph-artifact-sections", "graph artifact local offsets are not contiguous")
        digest = _hash(descriptor["sha256"], "section sha256")
        data = raw_payload[local_offset : local_offset + size]
        if hashlib.sha256(data).hexdigest() != digest:
            raise graph_fail("graph-raw-integrity", f"raw section {name!r} hash changed")
        replay.append(GraphSection(name, address, data))
        expected_offset += size
    if expected_offset != len(raw_payload) or expected_offset != artifact["aggregate_size"]:
        raise graph_fail("graph-artifact-sections", "graph artifact descriptors do not cover the raw snapshot")
    _check_sections(replay, GraphLimits())
    semantic = artifact["semantic"]
    if not isinstance(semantic, dict) or not isinstance(semantic.get("maps"), dict) or not isinstance(semantic.get("case_id"), str):
        raise graph_fail("graph-artifact-semantic", "graph artifact semantic record is malformed")
    decoded = decode_graph_image(artifact["root_address"], replay, sentinel_address=artifact["sentinel_address"], limits=GraphLimits(), validate_semantic=False)
    summary = summarize_semantic(decoded["maps"], case_id=semantic["case_id"])
    if summary["record"] != semantic or summary["canonical_sha256"] != artifact["canonical_sha256"] or summary["canonical_content_sha256"] != artifact["canonical_content_sha256"] or summary["iteration_sha256"] != artifact["iteration_sha256"]:
        raise graph_fail("graph-artifact-semantic", "raw replay semantic result or digest changed")
    return artifact


def _graph_target_revalidate(fd: int, lease: dict[str, Any], frozen: bool) -> dict[str, int]:
    if TRANSPORT.cgroup_identity(fd) != (lease["target_device"], lease["target_inode"]):
        raise graph_fail("cgroup-substitution", "held graph target cgroup identity changed")
    pid = lease["target_pid"]
    if TRANSPORT.proc_starttime(pid) != lease["target_starttime"] or TRANSPORT.proc_uid(pid) != lease["target_uid"]:
        raise graph_fail("target-identity", "graph target PID/starttime/UID changed")
    executable = TRANSPORT.proc_exe(pid)
    if executable != pathlib.Path(lease["target_executable"]) or TRANSPORT.sha256_file(executable) != lease["target_executable_sha256"] or TRANSPORT.sha256_file(pathlib.Path(lease["fixture_script"])) != lease["fixture_sha256"]:
        raise graph_fail("target-executable", "graph target executable/fixture changed")
    state = TRANSPORT.cgroup_state(fd)
    wanted = 1 if frozen else 0
    if TRANSPORT.cgroup_members(fd) != [pid] or state["freeze"] != wanted or state["frozen"] != wanted or state["populated"] != 1:
        raise graph_fail("target-state", "graph target membership or frozen state changed")
    return state


def _graph_lease(metadata: dict[str, Any], args: argparse.Namespace, target: str, reader: str, target_path: str, target_device: int, target_inode: int, reader_path: str, reader_device: int, reader_inode: int) -> dict[str, Any]:
    return {
        "schema": GRAPH_SCHEMA,
        "kind": GRAPH_LEASE_KIND,
        "nonce": args.nonce,
        "target_unit": target,
        "reader_unit": reader,
        "target_cgroup": target_path,
        "target_device": target_device,
        "target_inode": target_inode,
        "target_pid": metadata["pid"],
        "target_starttime": metadata["starttime"],
        "target_uid": os.getuid(),
        "target_executable": args.executable,
        "target_executable_sha256": args.executable_sha256,
        "fixture_script": args.fixture_script,
        "fixture_sha256": args.fixture_sha256,
        "reader_cgroup": reader_path,
        "reader_device": reader_device,
        "reader_inode": reader_inode,
        "work_device": args.work_device,
        "work_inode": args.work_inode,
        "root_address": metadata["root_address"],
        "case_id": metadata["case_id"],
        "worldspace_form_id": metadata["worldspace_form_id"],
        "output_name": GRAPH_ARTIFACT_NAME,
        "raw_name": GRAPH_RAW_NAME,
        "result_name": GRAPH_RESULT_NAME,
        "recovery_name": GRAPH_RECOVERY_NAME,
        "baseline_freeze": 0,
    }


def _validate_graph_lease(lease: dict[str, Any], expected: dict[str, Any] | None = None) -> None:
    required = {"schema", "kind", "nonce", "target_unit", "reader_unit", "target_cgroup", "target_device", "target_inode", "target_pid", "target_starttime", "target_uid", "target_executable", "target_executable_sha256", "fixture_script", "fixture_sha256", "reader_cgroup", "reader_device", "reader_inode", "work_device", "work_inode", "root_address", "case_id", "worldspace_form_id", "output_name", "raw_name", "result_name", "recovery_name", "baseline_freeze"}
    if set(lease) != required or lease.get("schema") != GRAPH_SCHEMA or lease.get("kind") != GRAPH_LEASE_KIND or lease.get("baseline_freeze") != 0:
        raise graph_fail("graph-lease-protocol", "graph lease schema changed")
    if expected:
        for key, value in expected.items():
            if lease.get(key) != value:
                raise graph_fail("graph-lease-identity", f"graph lease field {key} changed")
    for key in ("target_device", "target_inode", "target_pid", "target_starttime", "target_uid", "reader_device", "reader_inode", "work_device", "work_inode", "root_address"):
        _number(lease[key], maximum=2**63 - 1)
    _canonical(lease["root_address"], alignment=16)
    if not TRANSPORT.unit_ok(lease["target_unit"], TRANSPORT.TARGET_RE) or not TRANSPORT.unit_ok(lease["reader_unit"], TRANSPORT.READER_RE):
        raise graph_fail("graph-lease-protocol", "graph lease unit is not allowlisted")
    if lease["case_id"] not in {"fixture-order-a", "fixture-order-b"} or lease["worldspace_form_id"] != "00037EDF":
        raise graph_fail("graph-lease-protocol", "graph fixture semantic identity is not allowlisted")
    if lease["output_name"] != GRAPH_ARTIFACT_NAME or lease["raw_name"] != GRAPH_RAW_NAME or lease["result_name"] != GRAPH_RESULT_NAME or lease["recovery_name"] != GRAPH_RECOVERY_NAME:
        raise graph_fail("graph-lease-protocol", "graph lease output names changed")


def graph_helper_main(args: argparse.Namespace) -> int:
    work_fd = target_fd = -1
    armed = False
    result: dict[str, Any] = {"schema": GRAPH_SCHEMA, "event": GRAPH_EVENT, "scenario": args.scenario, "status": 1}
    try:
        work_fd = TRANSPORT.open_attested_dir(pathlib.Path(args.work_dir), args.work_device, args.work_inode)
        target_path = TRANSPORT.expected_cgroup_path(args.target_unit)
        if args.target_cgroup != target_path:
            raise graph_fail("cgroup-substitution", "graph target cgroup path is not exact")
        target_fd, target_device, target_inode = TRANSPORT.validate_unit_cgroup(args.target_unit, target_path, args.target_device, args.target_inode)
        if TRANSPORT.read_proc_cgroup() != TRANSPORT.expected_cgroup_path(args.reader_unit):
            raise graph_fail("reader-membership", "graph reader is not in its exact sibling cgroup")
        reader_fd = TRANSPORT.cgroup_open(TRANSPORT.expected_cgroup_path(args.reader_unit))
        try:
            reader_device, reader_inode = TRANSPORT.cgroup_identity(reader_fd)
        finally:
            os.close(reader_fd)
        metadata, _, _ = TRANSPORT.read_private_json_attested(work_fd, args.rendezvous_name)
        pid = _number(metadata.get("pid"), minimum=1, maximum=2**31 - 1)
        if pid != args.target_pid or TRANSPORT.proc_starttime(pid) != metadata.get("starttime"):
            raise graph_fail("graph-fixture-identity", "graph fixture PID/starttime changed")
        root, case_id = _strict_graph_metadata(metadata, nonce=args.nonce, pid=pid, expected_executable=args.executable, expected_script=args.fixture_script, expected_exe_hash=args.executable_sha256, expected_script_hash=args.fixture_sha256)
        if int(TRANSPORT.show(args.target_unit, "MainPID")) != pid or TRANSPORT.cgroup_members(target_fd) != [pid]:
            raise graph_fail("target-pid", "graph target MainPID or membership mismatch")
        baseline = TRANSPORT.cgroup_state(target_fd)
        if baseline != {"freeze": 0, "frozen": 0, "populated": 1}:
            raise graph_fail("pre-frozen", "graph target baseline is not thawed")
        lease = _graph_lease(metadata, args, args.target_unit, args.reader_unit, target_path, target_device, target_inode, TRANSPORT.expected_cgroup_path(args.reader_unit), reader_device, reader_inode)
        _validate_graph_lease(lease)
        TRANSPORT.write_exclusive(work_fd, TRANSPORT.LEASE_NAME, _json_frame(lease))
        persisted, _, _ = TRANSPORT.read_private_json_attested(work_fd, TRANSPORT.LEASE_NAME)
        _validate_graph_lease(persisted, {"nonce": args.nonce, "target_unit": args.target_unit, "reader_unit": args.reader_unit, "target_pid": pid, "target_starttime": metadata["starttime"], "root_address": root})
        TRANSPORT.cgroup_write(target_fd, "cgroup.freeze", b"1")
        armed = True
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            state = TRANSPORT.cgroup_state(target_fd)
            if state == {"freeze": 1, "frozen": 1, "populated": 1} and TRANSPORT.cgroup_members(target_fd) == [pid]:
                break
            time.sleep(0.01)
        else:
            raise graph_fail("freeze-unproven", "graph target did not report exact frozen state")
        _graph_target_revalidate(target_fd, lease, True)
        if args.scenario == "forced-termination":
            while True:
                time.sleep(1)
        if args.scenario == "fail-after-freeze":
            raise graph_fail("declared-failure", "forced graph helper failure after proven freeze")
        limits = GraphLimits()
        sections_bytes, remote_reads, headers, _occupied = _capture_dynamic_graph(
            root,
            read=lambda address, size: _read_remote(pid, address, size, limits=limits, alignment=1, before_chunk=lambda: _graph_target_revalidate(target_fd, lease, True), after_chunk=lambda: _graph_target_revalidate(target_fd, lease, True)),
            revalidate=lambda: _graph_target_revalidate(target_fd, lease, True),
            limits=limits,
        )
        sentinel = headers[0]["sentinel"]
        decoded = decode_graph_image(root, sections_bytes, sentinel_address=sentinel, limits=limits)
        semantic = summarize_semantic(decoded["maps"], case_id=case_id)
        decoded["semantic"] = semantic["record"]
        decoded["canonical_sha256"] = semantic["canonical_sha256"]
        decoded["canonical_content_sha256"] = semantic["canonical_content_sha256"]
        decoded["iteration_sha256"] = semantic["iteration_sha256"]
        _graph_target_revalidate(target_fd, lease, True)
        raw_payload = b"".join(section.data for section in sections_bytes)
        raw_sha256 = hashlib.sha256(raw_payload).hexdigest()
        raw_device, raw_inode, raw_size = TRANSPORT.write_exclusive(work_fd, GRAPH_RAW_NAME, raw_payload, maximum=MAX_GRAPH_AGGREGATE)
        raw_identity = {"name": GRAPH_RAW_NAME, "device": raw_device, "inode": raw_inode, "size": raw_size, "sha256": raw_sha256}
        artifact_identity = {"nonce": args.nonce, "target_pid": pid, "target_starttime": metadata["starttime"], "target_uid": os.getuid(), "target_unit": args.target_unit, "reader_unit": args.reader_unit, "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode}}
        artifact = {"schema": GRAPH_SCHEMA, "event": GRAPH_EVENT, "status": "captured", **artifact_identity, "root_address": root, "sentinel_address": sentinel, "decode_schema": 1, "sections": decoded["sections"], "aggregate_size": decoded["aggregate_size"], "aggregate_sha256": decoded["aggregate_sha256"], "canonical_sha256": semantic["canonical_sha256"], "canonical_content_sha256": semantic["canonical_content_sha256"], "iteration_sha256": semantic["iteration_sha256"], "semantic": semantic["record"], "raw_snapshot": raw_identity, "remote_read_bytes": remote_reads}
        artifact_payload = _json_frame(artifact)
        semantic_payload = _json_frame(semantic["record"])
        _graph_target_revalidate(target_fd, lease, True)
        artifact_device, artifact_inode, artifact_size = TRANSPORT.write_exclusive(work_fd, GRAPH_ARTIFACT_NAME, artifact_payload)
        semantic_device, semantic_inode, semantic_size = TRANSPORT.write_exclusive(work_fd, GRAPH_SEMANTIC_NAME, semantic_payload)
        _graph_target_revalidate(target_fd, lease, True)
        result = {"schema": GRAPH_SCHEMA, "event": GRAPH_EVENT, "scenario": "success", "status": 0, **artifact_identity, "root_address": root, "sentinel_address": sentinel, "section_count": len(sections_bytes), "aggregate_size": decoded["aggregate_size"], "aggregate_sha256": decoded["aggregate_sha256"], "canonical_sha256": semantic["canonical_sha256"], "canonical_content_sha256": semantic["canonical_content_sha256"], "iteration_sha256": semantic["iteration_sha256"], "artifact": {"name": GRAPH_ARTIFACT_NAME, "device": artifact_device, "inode": artifact_inode, "size": artifact_size, "sha256": hashlib.sha256(artifact_payload).hexdigest()}, "raw_snapshot": raw_identity, "semantic_artifact": {"name": GRAPH_SEMANTIC_NAME, "device": semantic_device, "inode": semantic_inode, "size": semantic_size, "sha256": hashlib.sha256(semantic_payload).hexdigest()}, "semantic": semantic["record"], "remote_read_bytes": remote_reads}
    except (TRANSPORT.TransportError, GraphError, OSError, ValueError, TypeError, KeyError, IndexError, struct.error) as error:
        if not isinstance(error, (TRANSPORT.TransportError, GraphError)):
            error = graph_fail("graph-validation", str(error))
        result = {"schema": GRAPH_SCHEMA, "event": GRAPH_EVENT, "scenario": args.scenario, "status": 1, "error": error.code, "detail": error.detail}
    finally:
        if armed and target_fd >= 0:
            try:
                lease_now, _, _ = TRANSPORT.read_private_json_attested(work_fd, TRANSPORT.LEASE_NAME)
                _validate_graph_lease(lease_now, {"nonce": args.nonce, "target_unit": args.target_unit, "reader_unit": args.reader_unit})
                _graph_target_revalidate(target_fd, lease_now, True)
                TRANSPORT.cgroup_write(target_fd, "cgroup.freeze", b"0")
                result["thaw"] = TRANSPORT.cgroup_state(target_fd)
                if result["thaw"] != {"freeze": 0, "frozen": 0, "populated": 1}:
                    raise graph_fail("thaw-failed", "graph target remains frozen")
                _graph_target_revalidate(target_fd, lease_now, False)
            except (TRANSPORT.TransportError, GraphError, OSError) as error:
                result = {"schema": GRAPH_SCHEMA, "event": GRAPH_EVENT, "scenario": args.scenario, "status": 1, "error": error.code if isinstance(error, (TRANSPORT.TransportError, GraphError)) else "thaw-failed", "detail": error.detail if isinstance(error, (TRANSPORT.TransportError, GraphError)) else str(error)}
        if work_fd >= 0:
            try:
                _write_graph_result(work_fd, result)
            except Exception:
                pass
        if target_fd >= 0:
            os.close(target_fd)
        if work_fd >= 0:
            os.close(work_fd)
    return 0 if result.get("status") == 0 else 1


def _graph_recovery_record(
    *,
    scenario: str,
    status: int,
    action: str,
    nonce: str,
    target: str,
    reader: str,
    pid: int,
    starttime: int,
    target_path: str,
    target_device: int,
    target_inode: int,
    work_device: int,
    work_inode: int,
    lease_device: int,
    lease_inode: int,
    lease_size: int,
    lease_sha256: str,
    lease_retained: bool,
    after: dict[str, int],
    error: str | None = None,
    detail: str | None = None,
) -> dict[str, Any]:
    value: dict[str, Any] = {
        "schema": GRAPH_SCHEMA,
        "event": "ogc-rnam-graph-recovery",
        "scenario": scenario,
        "status": status,
        "action": action,
        "nonce": nonce,
        "target_unit": target,
        "reader_unit": reader,
        "target_pid": pid,
        "target_starttime": starttime,
        "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode, "members": [pid] if pid else []},
        "work_device": work_device,
        "work_inode": work_inode,
        "lease_device": lease_device,
        "lease_inode": lease_inode,
        "lease_size": lease_size,
        "lease_sha256": lease_sha256,
        "lease_retained": lease_retained,
        "after": after,
    }
    if status:
        value["error"] = error or "recovery-failure"
        value["detail"] = detail or "graph recovery refused"
    return value


def _validate_graph_recovery(record: dict[str, Any], expected_status: int, expected: dict[str, Any] | None = None) -> dict[str, Any]:
    base = {"schema", "event", "scenario", "status", "action", "nonce", "target_unit", "reader_unit", "target_pid", "target_starttime", "target_cgroup", "work_device", "work_inode", "lease_device", "lease_inode", "lease_size", "lease_sha256", "lease_retained", "after"}
    required = base if expected_status == 0 else base | {"error", "detail"}
    if set(record) != required or record.get("schema") != GRAPH_SCHEMA or record.get("event") != "ogc-rnam-graph-recovery" or record.get("status") != expected_status:
        raise graph_fail("graph-recovery-protocol", "graph recovery schema/status changed")
    if not TRANSPORT.unit_ok(record.get("target_unit"), TRANSPORT.TARGET_RE) or not TRANSPORT.unit_ok(record.get("reader_unit"), TRANSPORT.READER_RE):
        raise graph_fail("graph-recovery-protocol", "graph recovery unit identity is malformed")
    _number(record["target_pid"], maximum=2**31 - 1)
    _number(record["target_starttime"], maximum=MAX_GRAPH_POINTER)
    for key in ("work_device", "work_inode", "lease_device", "lease_inode"):
        _number(record[key], maximum=MAX_GRAPH_POINTER)
    _number(record["lease_size"], maximum=MAX_GRAPH_JSON)
    if not isinstance(record["target_cgroup"], dict) or set(record["target_cgroup"]) != {"path", "device", "inode", "members"} or not isinstance(record["target_cgroup"]["members"], list):
        raise graph_fail("graph-recovery-protocol", "graph recovery cgroup evidence is malformed")
    if not isinstance(record["after"], dict) or record["after"] not in ({"freeze": 0, "frozen": 0, "populated": 1}, {"freeze": -1, "frozen": -1, "populated": -1}):
        raise graph_fail("graph-recovery-protocol", "graph recovery freezer evidence is malformed")
    if expected_status == 0:
        if record["action"] not in {"thawed", "already-thawed"} or record["lease_retained"] is not True or record["lease_size"] <= 0 or re.fullmatch(r"[0-9a-f]{64}", record["lease_sha256"]) is None or record["after"] != {"freeze": 0, "frozen": 0, "populated": 1}:
            raise graph_fail("graph-recovery-protocol", "successful graph recovery lacks exact thaw evidence")
    else:
        if record["action"] != "refused" or record["lease_retained"] is not False or not isinstance(record["error"], str) or not isinstance(record["detail"], str):
            raise graph_fail("graph-recovery-protocol", "graph recovery refusal is malformed")
    if expected:
        for key in ("scenario", "nonce", "target_unit", "reader_unit", "target_pid", "target_starttime", "work_device", "work_inode"):
            if record.get(key) != expected.get(key):
                raise graph_fail("graph-recovery-identity", f"graph recovery {key} changed")
        if record["target_cgroup"] != expected["target_cgroup"]:
            raise graph_fail("graph-recovery-identity", "graph recovery cgroup changed")
    return record


def graph_recovery_main_from_env() -> int:
    try:
        target = os.environ["OGC_RNAM_TARGET_UNIT"]
        reader = os.environ["OGC_RNAM_READER_UNIT"]
        scenario = os.environ.get("OGC_RNAM_SCENARIO", "pre-frozen")
        nonce = os.environ.get("OGC_RNAM_NONCE", "")
        work_path = pathlib.Path(os.environ["OGC_RNAM_WORK_DIR"])
        work_device = int(os.environ["OGC_RNAM_WORK_DEVICE"])
        work_inode = int(os.environ["OGC_RNAM_WORK_INODE"])
        target_path = os.environ["OGC_RNAM_TARGET_CGROUP"]
        target_device = int(os.environ["OGC_RNAM_TARGET_DEVICE"])
        target_inode = int(os.environ["OGC_RNAM_TARGET_INODE"])
        operation_pid = int(os.environ.get("OGC_RNAM_TARGET_PID", "0"))
        operation_starttime = int(os.environ.get("OGC_RNAM_TARGET_STARTTIME", "0"))
    except (KeyError, ValueError):
        return 2
    work_fd = target_fd = -1
    try:
        if not TRANSPORT.unit_ok(target, TRANSPORT.TARGET_RE) or not TRANSPORT.unit_ok(reader, TRANSPORT.READER_RE):
            raise graph_fail("invalid-unit", "graph recovery unit is not allowlisted")
        work_fd = TRANSPORT.open_attested_dir(work_path, work_device, work_inode)
        if TRANSPORT.entry_exists(work_fd, GRAPH_RECOVERY_NAME):
            raise graph_fail("recovery-existing", "graph recovery receipt already exists")
        if not TRANSPORT.entry_exists(work_fd, TRANSPORT.LEASE_NAME):
            raise graph_fail("lease-missing", "graph recovery has no exact graph lease")
        lease, lease_info, lease_bytes = TRANSPORT.read_private_json_attested(work_fd, TRANSPORT.LEASE_NAME)
        _validate_graph_lease(lease, {"nonce": nonce, "target_unit": target, "reader_unit": reader, "target_pid": operation_pid, "target_starttime": operation_starttime, "work_device": work_device, "work_inode": work_inode})
        if lease["target_cgroup"] != target_path or target_path != TRANSPORT.expected_cgroup_path(target) or lease["reader_cgroup"] != TRANSPORT.expected_cgroup_path(reader) or TRANSPORT.show(target, "ControlGroup") != target_path:
            raise graph_fail("cgroup-substitution", "graph recovery cgroup path changed")
        target_fd = TRANSPORT.cgroup_open(target_path)
        actual_device, actual_inode = TRANSPORT.cgroup_identity(target_fd)
        if (actual_device, actual_inode) != (target_device, target_inode) or (actual_device, actual_inode) != (lease["target_device"], lease["target_inode"]):
            raise graph_fail("cgroup-substitution", "graph recovery cgroup device/inode changed")
        pid = lease["target_pid"]
        if TRANSPORT.proc_starttime(pid) != lease["target_starttime"] or TRANSPORT.proc_uid(pid) != lease["target_uid"] or TRANSPORT.cgroup_members(target_fd) != [pid]:
            raise graph_fail("target-identity", "graph recovery target identity changed")
        executable = TRANSPORT.proc_exe(pid)
        if executable != pathlib.Path(lease["target_executable"]) or TRANSPORT.sha256_file(executable) != lease["target_executable_sha256"] or TRANSPORT.sha256_file(pathlib.Path(lease["fixture_script"])) != lease["fixture_sha256"]:
            raise graph_fail("target-executable", "graph recovery executable/fixture changed")
        reader_fd = TRANSPORT.cgroup_open(lease["reader_cgroup"])
        try:
            if TRANSPORT.cgroup_identity(reader_fd) != (lease["reader_device"], lease["reader_inode"]):
                raise graph_fail("reader-identity", "graph reader cgroup identity changed")
        finally:
            os.close(reader_fd)
        before = TRANSPORT.cgroup_state(target_fd)
        if before["freeze"] == 1:
            TRANSPORT.cgroup_write(target_fd, "cgroup.freeze", b"0")
            action = "thawed"
        elif before["freeze"] == 0:
            action = "already-thawed"
        else:
            raise graph_fail("freeze-state", "graph recovery freezer state malformed")
        after = TRANSPORT.cgroup_state(target_fd)
        if after != {"freeze": 0, "frozen": 0, "populated": 1}:
            raise graph_fail("thaw-failed", "graph recovery target remains frozen")
        current_lease, current_info, current_bytes = TRANSPORT.read_private_json_attested(work_fd, TRANSPORT.LEASE_NAME)
        _validate_graph_lease(current_lease, {"nonce": nonce, "target_unit": target, "reader_unit": reader, "target_pid": pid, "target_starttime": lease["target_starttime"], "work_device": work_device, "work_inode": work_inode})
        if (current_info.st_dev, current_info.st_ino, current_info.st_size) != (lease_info.st_dev, lease_info.st_ino, len(lease_bytes)) or current_bytes != lease_bytes:
            raise graph_fail("lease-replaced", "graph lease changed after thaw")
        receipt = _graph_recovery_record(scenario=scenario, status=0, action=action, nonce=nonce, target=target, reader=reader, pid=pid, starttime=lease["target_starttime"], target_path=target_path, target_device=actual_device, target_inode=actual_inode, work_device=work_device, work_inode=work_inode, lease_device=current_info.st_dev, lease_inode=current_info.st_ino, lease_size=len(current_bytes), lease_sha256=hashlib.sha256(current_bytes).hexdigest(), lease_retained=True, after=after)
        TRANSPORT.write_exclusive(work_fd, GRAPH_RECOVERY_NAME, _json_frame(receipt))
        recovered, _, _ = TRANSPORT.read_private_json_attested(work_fd, GRAPH_RECOVERY_NAME)
        _validate_graph_recovery(recovered, 0)
        return 0
    except (TRANSPORT.TransportError, GraphError, OSError, ValueError, TypeError, KeyError, IndexError) as error:
        if not isinstance(error, (TRANSPORT.TransportError, GraphError)):
            error = graph_fail("recovery-failure", str(error))
        refusal = _graph_recovery_record(scenario=scenario, status=1, action="refused", nonce=nonce, target=target, reader=reader, pid=operation_pid, starttime=operation_starttime, target_path=target_path, target_device=target_device, target_inode=target_inode, work_device=work_device, work_inode=work_inode, lease_device=0, lease_inode=0, lease_size=0, lease_sha256="", lease_retained=False, after={"freeze": -1, "frozen": -1, "populated": -1}, error=error.code, detail=error.detail)
        try:
            if work_fd >= 0 and not TRANSPORT.entry_exists(work_fd, GRAPH_RECOVERY_NAME):
                TRANSPORT.write_exclusive(work_fd, GRAPH_RECOVERY_NAME, _json_frame(refusal))
        except Exception:
            pass
        return 1
    finally:
        if target_fd >= 0:
            os.close(target_fd)
        if work_fd >= 0:
            os.close(work_fd)


def _graph_fixture_main(args: argparse.Namespace) -> int:
    work_fd = -1
    fixture: GraphFixture | None = None
    stopping = False
    try:
        work_fd = TRANSPORT.open_absolute_dir(pathlib.Path(args.work_dir))
        fixture = GraphFixture(args.order)
        metadata = fixture.metadata(args.nonce, os.getpid())
        TRANSPORT.write_exclusive(work_fd, "heartbeat", b"alive\n")
        TRANSPORT.write_exclusive(work_fd, GRAPH_FIXTURE_NAME, _json_frame(metadata))
        def stop(_signum: int, _frame: Any) -> None:
            nonlocal stopping
            stopping = True
        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGINT, stop)
        resumed = False
        while not stopping:
            if not resumed and TRANSPORT.read_marker(work_fd, "resume", b"resume\n"):
                resumed = True
                TRANSPORT.write_exclusive(work_fd, "resumed", b"resumed\n")
            time.sleep(0.02)
        return 0
    except (TRANSPORT.TransportError, GraphError, OSError):
        return 1
    finally:
        if work_fd >= 0:
            os.close(work_fd)
        del fixture


def _graph_harness_report(
    result: dict[str, Any],
    *,
    expected: dict[str, Any],
    cleanup: list[dict[str, Any]],
    cleanup_errors: list[str],
    accepted: dict[str, Any] | None,
) -> dict[str, Any]:
    """Build the immutable harness receipt.

    The report deliberately contains the accepted payload as well as the
    nested process/recovery result.  This makes the one report a complete
    attestation boundary: a later reader need not infer whether an accepted
    file existed from a mutable directory listing.
    """
    return {
        "schema": GRAPH_SCHEMA,
        "event": "ogc-rnam-graph-harness",
        "scenario": expected["scenario"],
        "status": result.get("status", 1),
        "nonce": expected["nonce"],
        "target_unit": expected["target_unit"],
        "reader_unit": expected["reader_unit"],
        "target_pid": expected["target_pid"],
        "target_starttime": expected["target_starttime"],
        "target_uid": expected["target_uid"],
        "target_cgroup": expected["target_cgroup"],
        "result": result,
        "accepted": accepted,
        "cleanup": cleanup,
        "cleanup_errors": cleanup_errors,
    }


def _validate_graph_harness_report(
    report: dict[str, Any],
    *,
    expected: dict[str, Any],
    expected_result: dict[str, Any],
    expected_accepted: dict[str, Any] | None,
) -> None:
    """Validate a report after both publication and re-open.

    This is intentionally stricter than the stdout result.  In particular,
    every normal run must attest the two final unit states and empty cgroup
    membership, and the report's nested values must be byte-for-byte equal to
    the values produced by this invocation.
    """
    required = {
        "schema", "event", "scenario", "status", "nonce", "target_unit",
        "reader_unit", "target_pid", "target_starttime", "target_uid", "target_cgroup",
        "result", "accepted", "cleanup", "cleanup_errors",
    }
    if set(report) != required:
        raise graph_fail("graph-harness-report", "graph harness report keys changed")
    if report["schema"] != GRAPH_SCHEMA or report["event"] != "ogc-rnam-graph-harness":
        raise graph_fail("graph-harness-report", "graph harness report schema changed")
    if report["scenario"] != expected["scenario"] or report["nonce"] != expected["nonce"]:
        raise graph_fail("graph-harness-identity", "graph harness operation identity changed")
    for key in ("target_unit", "reader_unit", "target_pid", "target_starttime", "target_uid", "target_cgroup"):
        if report[key] != expected[key]:
            raise graph_fail("graph-harness-identity", f"graph harness {key} changed")
    if report["status"] not in (0, 1) or report["status"] != expected_result.get("status"):
        raise graph_fail("graph-harness-report", "graph harness status changed")
    if report["result"] != expected_result:
        raise graph_fail("graph-harness-report", "nested graph harness result changed")
    if report["accepted"] != expected_accepted:
        raise graph_fail("graph-harness-report", "nested accepted evidence changed")
    if not isinstance(report["cleanup_errors"], list) or any(not isinstance(value, str) for value in report["cleanup_errors"]):
        raise graph_fail("graph-harness-report", "cleanup errors are not canonical strings")
    cleanup = report["cleanup"]
    if not isinstance(cleanup, list):
        raise graph_fail("graph-harness-report", "cleanup evidence is not an array")
    if not expected["target_unit"]:
        if cleanup:
            raise graph_fail("graph-harness-report", "pre-launch refusal has cleanup evidence")
        return
    if len(cleanup) != 2:
        raise graph_fail("graph-harness-report", "graph harness did not attest both final units")
    expected_state = {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"}
    for item, unit, pid, starttime in (
        (cleanup[0], expected["reader_unit"], 0, 0),
        (cleanup[1], expected["target_unit"], expected["target_pid"], expected["target_starttime"]),
    ):
        if not isinstance(item, dict) or set(item) != {"unit", "state", "pid", "starttime", "pid_absent", "members"}:
            raise graph_fail("graph-harness-report", "cleanup item schema changed")
        if item["unit"] != unit or item["pid"] != pid or item["starttime"] != starttime or item["state"] != expected_state or item["pid_absent"] is not True or item["members"] != []:
            raise graph_fail("graph-harness-report", "final unit cleanup evidence is not exact")
    if report["status"] == 0 and report["cleanup_errors"]:
        raise graph_fail("graph-harness-report", "successful graph harness has cleanup errors")
    if expected_accepted is not None:
        if not isinstance(expected_accepted, dict) or expected_accepted.get("status") != "accepted":
            raise graph_fail("graph-harness-report", "accepted evidence is malformed")
        accepted_identity = expected_result.get("accepted")
        if not isinstance(accepted_identity, dict) or accepted_identity.get("name") != "graph-accepted.json":
            raise graph_fail("graph-harness-report", "accepted file identity is missing")


def graph_harness_main(args: argparse.Namespace) -> int:
    work_fd = target_fd = -1
    target_unit = reader_unit = ""
    target_pid = target_starttime = target_device = target_inode = work_device = work_inode = 0
    target_path = ""
    cleanup: list[dict[str, Any]] = []
    cleanup_errors: list[str] = []
    accepted_payload: dict[str, Any] | None = None
    result: dict[str, Any] = {"schema": GRAPH_SCHEMA, "event": "ogc-rnam-graph-harness", "scenario": args.scenario, "status": 1}
    nonce = ""
    try:
        work_fd = TRANSPORT.open_absolute_dir(pathlib.Path(args.work_dir))
        work_info = os.fstat(work_fd)
        work_device, work_inode = work_info.st_dev, work_info.st_ino
        forbidden = {"fixture.json", GRAPH_FIXTURE_NAME, TRANSPORT.LEASE_NAME, GRAPH_RESULT_NAME, GRAPH_RECOVERY_NAME, GRAPH_ARTIFACT_NAME, GRAPH_SEMANTIC_NAME, GRAPH_RAW_NAME, "graph-accepted.json", GRAPH_HARNESS_NAME, "harness.json", "heartbeat", "resume", "resumed"}
        if any(TRANSPORT.entry_exists(work_fd, name) for name in forbidden):
            raise graph_fail("work-existing", "graph harness control entry already exists")
        now = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
        suffix = f"{os.getpid() % 1000000:06d}"
        target_unit = f"ogc-rnam-freeze-target-{now}-{suffix}.service"
        reader_unit = f"ogc-rnam-freeze-reader-{now}-{(os.getpid() + 1) % 1000000:06d}.service"
        nonce = hashlib.sha256(f"{time.time_ns()}:{os.getpid()}".encode()).hexdigest()[:24]
        start = TRANSPORT.systemd_run(target_unit, [sys.executable, str(SCRIPT), "fixture", "--work-dir", str(pathlib.Path(args.work_dir)), "--nonce", nonce, "--order", args.order], wait=False, env={"OGC_RNAM_GRAPH": "1"})
        if start.returncode:
            raise graph_fail("target-start", start.stderr.strip() or "graph fixture failed to start")
        TRANSPORT.wait_entry(work_fd, GRAPH_FIXTURE_NAME, 8)
        metadata, _, _ = TRANSPORT.read_private_json_attested(work_fd, GRAPH_FIXTURE_NAME)
        target_path = TRANSPORT.show(target_unit, "ControlGroup")
        if target_path != TRANSPORT.expected_cgroup_path(target_unit):
            raise graph_fail("cgroup-path", "graph target path is not exact")
        target_fd = TRANSPORT.cgroup_open(target_path)
        target_device, target_inode = TRANSPORT.cgroup_identity(target_fd)
        target_pid = _number(metadata["pid"], minimum=1, maximum=2**31 - 1)
        target_starttime = _number(metadata["starttime"], maximum=MAX_GRAPH_POINTER)
        if TRANSPORT.proc_starttime(target_pid) != target_starttime:
            raise graph_fail("pid-reuse", "graph fixture PID changed during setup")
        executable = TRANSPORT.proc_exe(os.getpid())
        executable_hash = TRANSPORT.sha256_file(executable)
        fixture_hash = TRANSPORT.sha256_file(SCRIPT)
        common_env = {"OGC_RNAM_GRAPH": "1", "OGC_RNAM_TARGET_UNIT": target_unit, "OGC_RNAM_READER_UNIT": reader_unit, "OGC_RNAM_SCENARIO": args.scenario, "OGC_RNAM_NONCE": nonce, "OGC_RNAM_TARGET_CGROUP": target_path, "OGC_RNAM_TARGET_DEVICE": str(target_device), "OGC_RNAM_TARGET_INODE": str(target_inode), "OGC_RNAM_TARGET_PID": str(target_pid), "OGC_RNAM_TARGET_STARTTIME": str(target_starttime), "OGC_RNAM_WORK_DIR": str(pathlib.Path(args.work_dir)), "OGC_RNAM_WORK_DEVICE": str(work_device), "OGC_RNAM_WORK_INODE": str(work_inode)}
        if args.scenario == "pre-frozen":
            TRANSPORT.cgroup_write(target_fd, "cgroup.freeze", b"1")
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                if TRANSPORT.cgroup_state(target_fd) == {"freeze": 1, "frozen": 1, "populated": 1}:
                    break
                time.sleep(0.02)
            else:
                raise graph_fail("prefreeze", "graph harness could not establish pre-frozen fixture")
        command = [sys.executable, str(SCRIPT), "helper", "--target-unit", target_unit, "--reader-unit", reader_unit, "--target-cgroup", target_path, "--target-device", str(target_device), "--target-inode", str(target_inode), "--work-dir", str(pathlib.Path(args.work_dir)), "--work-device", str(work_device), "--work-inode", str(work_inode), "--rendezvous-name", GRAPH_FIXTURE_NAME, "--nonce", nonce, "--executable", str(executable), "--executable-sha256", executable_hash, "--fixture-script", str(SCRIPT), "--fixture-sha256", fixture_hash, "--scenario", args.scenario, "--target-pid", str(target_pid)]
        expected = {"scenario": args.scenario, "target_unit": target_unit, "reader_unit": reader_unit, "target_pid": target_pid, "target_starttime": target_starttime, "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode, "members": [target_pid]}, "work_device": work_device, "work_inode": work_inode, "nonce": nonce}
        if args.scenario == "forced-termination":
            started = TRANSPORT.systemd_run(reader_unit, command, wait=False, env=common_env, stop_post=True, recovery_script=GRAPH_RECOVERY_SCRIPT)
            if started.returncode:
                raise graph_fail("reader-start", started.stderr.strip() or "graph reader failed to start")
            deadline = time.monotonic() + 8
            while time.monotonic() < deadline and TRANSPORT.cgroup_state(target_fd).get("freeze") != 1:
                time.sleep(0.02)
            if TRANSPORT.cgroup_state(target_fd).get("freeze") != 1:
                raise graph_fail("freeze-unproven", "graph forced scenario did not freeze")
            TRANSPORT.systemctl("kill", "--kill-who=main", "--signal=KILL", reader_unit)
            TRANSPORT.wait_entry(work_fd, GRAPH_RECOVERY_NAME, 8)
            recovery_record, _, _ = TRANSPORT.read_private_json_attested(work_fd, GRAPH_RECOVERY_NAME)
            recovery = _validate_graph_recovery(recovery_record, 0, expected)
            result = {"schema": GRAPH_SCHEMA, "event": "ogc-rnam-graph-harness", "scenario": args.scenario, "status": 0, "manager_recovery": "confirmed", "recovery": recovery}
        else:
            completed = TRANSPORT.systemd_run(reader_unit, command, wait=True, env=common_env, stop_post=True, recovery_script=GRAPH_RECOVERY_SCRIPT)
            expected_status = 0 if args.scenario == "success" else 1
            if completed.returncode != expected_status:
                raise graph_fail("reader-status", f"graph reader returned {completed.returncode}, expected {expected_status}")
            helper_result, _, _ = TRANSPORT.read_private_json_attested(work_fd, GRAPH_RESULT_NAME)
            recovery_record, _, _ = TRANSPORT.read_private_json_attested(work_fd, GRAPH_RECOVERY_NAME)
            recovery = _validate_graph_recovery(recovery_record, 1 if args.scenario == "pre-frozen" else 0, expected)
            if args.scenario == "success":
                artifact = read_graph_artifact(work_fd, helper_result)
                if helper_result.get("status") != 0 or artifact.get("aggregate_sha256") != helper_result.get("aggregate_sha256") or artifact.get("semantic", {}).get("event") != "large-ref-merge-capture":
                    raise graph_fail("graph-artifact", "graph artifact/result binding changed")
                accepted = {"schema": GRAPH_SCHEMA, "event": "ogc-rnam-graph-accepted", "status": "accepted", "operation": {"nonce": nonce, "target_unit": target_unit, "reader_unit": reader_unit, "target_pid": target_pid, "target_starttime": target_starttime, "target_uid": os.getuid(), "target_cgroup": expected["target_cgroup"], "root_address": helper_result["root_address"]}, "artifact": artifact, "result": helper_result, "thaw": helper_result.get("thaw"), "recovery": recovery}
                accepted_payload = accepted
                result = {"schema": GRAPH_SCHEMA, "event": "ogc-rnam-graph-harness", "scenario": args.scenario, "status": 0, "result": helper_result, "recovery": recovery}
            elif args.scenario == "pre-frozen":
                if helper_result.get("error") != "pre-frozen" or TRANSPORT.cgroup_state(target_fd).get("freeze") != 1:
                    raise graph_fail("prefrozen-proof", "graph pre-frozen refusal did not preserve state")
                result = {"schema": GRAPH_SCHEMA, "event": "ogc-rnam-graph-harness", "scenario": args.scenario, "status": 0, "result": helper_result, "recovery": recovery, "prefrozen_preserved": True}
            else:
                if helper_result.get("error") != "declared-failure":
                    raise graph_fail("failure-proof", "graph declared failure result mismatch")
                result = {"schema": GRAPH_SCHEMA, "event": "ogc-rnam-graph-harness", "scenario": args.scenario, "status": 0, "result": helper_result, "recovery": recovery}
    except (TRANSPORT.TransportError, GraphError, OSError, ValueError, TypeError, KeyError, IndexError) as error:
        if not isinstance(error, (TRANSPORT.TransportError, GraphError)):
            error = graph_fail("graph-harness", str(error))
        result.update({"error": error.code, "detail": error.detail})
    finally:
        if target_fd >= 0:
            try:
                if TRANSPORT.cgroup_state(target_fd).get("freeze") == 1:
                    TRANSPORT.cgroup_write(target_fd, "cgroup.freeze", b"0")
            except Exception as error:
                cleanup_errors.append(str(error))
        for unit, pid, starttime in ((reader_unit, 0, 0), (target_unit, target_pid, target_starttime)):
            if unit:
                try:
                    cleanup.append(TRANSPORT.stop_unit_checked(unit, pid, starttime, target_fd if unit == target_unit and target_fd >= 0 else None))
                except Exception as error:
                    cleanup_errors.append(str(error))
        if cleanup_errors:
            result["status"] = 1
        if accepted_payload is not None and result.get("status") == 0:
            try:
                accepted_bytes = _json_frame(accepted_payload)
                accepted_identity = TRANSPORT.write_exclusive(work_fd, "graph-accepted.json", accepted_bytes)
                accepted_read, accepted_info, accepted_payload_read = TRANSPORT.read_private_json_attested(work_fd, "graph-accepted.json")
                if accepted_read != accepted_payload or (accepted_info.st_dev, accepted_info.st_ino, accepted_info.st_size) != accepted_identity or hashlib.sha256(accepted_payload_read).hexdigest() != hashlib.sha256(accepted_bytes).hexdigest():
                    raise graph_fail("graph-artifact", "accepted graph artifact changed after publication")
                result["accepted"] = {"name": "graph-accepted.json", "device": accepted_identity[0], "inode": accepted_identity[1], "size": accepted_identity[2], "sha256": hashlib.sha256(accepted_bytes).hexdigest()}
            except Exception as error:
                result["status"] = 1
                result["harness_error"] = str(error)
                cleanup_errors.append(f"accepted-publication:{error}")
        if target_fd >= 0:
            os.close(target_fd)
        if work_fd >= 0:
            try:
                report_expected = {"scenario": args.scenario, "nonce": nonce, "target_unit": target_unit, "reader_unit": reader_unit, "target_pid": target_pid, "target_starttime": target_starttime, "target_uid": os.getuid() if target_pid else 0, "target_cgroup": {"path": target_path, "device": target_device, "inode": target_inode, "members": [target_pid] if target_pid else []}}
                report = _graph_harness_report(result, expected=report_expected, cleanup=cleanup, cleanup_errors=cleanup_errors, accepted=accepted_payload)
                _validate_graph_harness_report(report, expected=report_expected, expected_result=result, expected_accepted=accepted_payload)
                report_bytes = _json_frame(report)
                report_identity = TRANSPORT.write_exclusive(work_fd, GRAPH_HARNESS_NAME, report_bytes)
                report_read, report_info, report_payload = TRANSPORT.read_private_json_attested(work_fd, GRAPH_HARNESS_NAME)
                if report_read != report or (report_info.st_dev, report_info.st_ino, report_info.st_size) != report_identity or hashlib.sha256(report_payload).hexdigest() != hashlib.sha256(report_bytes).hexdigest():
                    raise graph_fail("graph-harness-report", "graph harness report changed after publication")
                _validate_graph_harness_report(report_read, expected=report_expected, expected_result=result, expected_accepted=accepted_payload)
            except Exception as error:
                result["status"] = 1
                result["harness_error"] = str(error)
                cleanup_errors.append(f"harness-publication:{error}")
            os.close(work_fd)
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0 if result.get("status") == 0 and not cleanup_errors else 1


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    fixture = sub.add_parser("fixture")
    fixture.add_argument("--work-dir", required=True)
    fixture.add_argument("--nonce", required=True)
    fixture.add_argument("--order", choices=("order-a", "order-b"), default="order-a")
    helper = sub.add_parser("helper")
    for name in ("target-unit", "reader-unit", "target-cgroup", "work-dir", "rendezvous-name", "nonce", "executable", "executable-sha256", "fixture-script", "fixture-sha256"):
        helper.add_argument("--" + name, required=True)
    for name in ("target-device", "target-inode", "work-device", "work-inode", "target-pid"):
        helper.add_argument("--" + name, type=int, required=True)
    helper.add_argument("--scenario", choices=("success", "fail-after-freeze", "forced-termination", "pre-frozen"), required=True)
    harness = sub.add_parser("harness")
    harness.add_argument("--work-dir", required=True)
    harness.add_argument("--scenario", choices=("success", "fail-after-freeze", "forced-termination", "pre-frozen"), required=True)
    harness.add_argument("--order", choices=("order-a", "order-b"), default="order-a")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.command == "fixture":
        return _graph_fixture_main(args)
    if args.command == "helper":
        return graph_helper_main(args)
    return graph_harness_main(args)


if __name__ == "__main__":
    raise SystemExit(main())
