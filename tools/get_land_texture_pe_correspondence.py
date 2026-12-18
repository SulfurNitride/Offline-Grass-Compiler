#!/usr/bin/env python3
"""Audit ordinary PE mapping and base relocations for TES::GetLandTexture.

This is a static-only, fail-closed correspondence boundary.  The production
entry point authenticates the explicitly supplied image and Address Library
through the F-281 descriptor reader, then examines only PE metadata and the
one authenticated 349-byte interval.  It never allocates a full image,
reopens a caller pathname after authentication, or emits bytes, operands,
paths, section names, or relocation addresses.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import stat
import struct
import sys
from typing import Any

try:
    import get_land_texture_static_ir as static_ir
except ModuleNotFoundError:  # python3 -I direct-script support
    _PATH = Path(__file__).with_name("get_land_texture_static_ir.py")
    _SPEC = importlib.util.spec_from_file_location("get_land_texture_static_ir", _PATH)
    if _SPEC is None or _SPEC.loader is None:
        raise RuntimeError("static PE boundary unavailable")
    static_ir = importlib.util.module_from_spec(_SPEC)
    sys.modules["get_land_texture_static_ir"] = static_ir
    _SPEC.loader.exec_module(static_ir)


ROOT = Path(__file__).resolve().parents[1]
SCHEMA = 1
EVENT = "tes-get-land-texture-pe-correspondence"
RUNTIME = static_ir.RUNTIME
MAX_RESULT_BYTES = 32 * 1024
MAX_SECTION_COUNT = 96
MAX_DIRECTORY_COUNT = 16
MAX_DIRECTORY_BYTES = 64 * 1024 * 1024
MAX_RELOCATION_BLOCKS = 1 << 20
MAX_RELOCATION_ENTRIES = 1 << 22
TARGET_RVA = static_ir.TARGET_RVA
TARGET_END_RVA = static_ir.TARGET_END_RVA
TARGET_SIZE = static_ir.TARGET_SIZE
TARGET_FORM_ID = static_ir.TARGET_FORM_ID
ADJACENT_FORM_ID = static_ir.ADJACENT_FORM_ID
TARGET_SHA256 = static_ir.TARGET_SHA256
IMAGE_SHA256 = static_ir.IMAGE_SHA256
IMAGE_SIZE = static_ir.IMAGE_SIZE
ADDRESS_LIBRARY_SHA256 = static_ir.ADDRESS_LIBRARY_SHA256
ADDRESS_LIBRARY_SIZE = static_ir.ADDRESS_LIBRARY_SIZE

MACHINE_X64 = 0x8664
OPTIONAL_MAGIC_PE32_PLUS = 0x20B
IMAGE_SCN_MEM_EXECUTE = 0x20000000
IMAGE_REL_BASED_ABSOLUTE = 0
IMAGE_REL_BASED_DIR64 = 10
DIRECTORY_NAMES = {
    1: "import",
    5: "base-relocations",
    10: "load-config",
    12: "iat",
    13: "delay-import",
}
RELOCATION_TYPE_NAMES = {
    IMAGE_REL_BASED_ABSOLUTE: "absolute",
    IMAGE_REL_BASED_DIR64: "dir64",
}


class CorrespondenceError(ValueError):
    """A PE correspondence input or structural claim failed closed."""


class _Section:
    __slots__ = (
        "index", "virtual_size", "virtual_address", "raw_size", "raw_pointer",
        "characteristics", "mapped_end",
    )

    def __init__(self, index: int, virtual_size: int, virtual_address: int,
                 raw_size: int, raw_pointer: int, characteristics: int,
                 mapped_end: int) -> None:
        self.index = index
        self.virtual_size = virtual_size
        self.virtual_address = virtual_address
        self.raw_size = raw_size
        self.raw_pointer = raw_pointer
        self.characteristics = characteristics
        self.mapped_end = mapped_end


class _Layout:
    __slots__ = (
        "image_base", "section_alignment", "file_alignment", "size_of_headers",
        "size_of_image", "machine", "optional_magic", "sections", "directories",
    )

    def __init__(self, image_base: int, section_alignment: int,
                 file_alignment: int, size_of_headers: int, size_of_image: int,
                 machine: int, optional_magic: int, sections: list[_Section],
                 directories: list[tuple[int, int]]) -> None:
        self.image_base = image_base
        self.section_alignment = section_alignment
        self.file_alignment = file_alignment
        self.size_of_headers = size_of_headers
        self.size_of_image = size_of_image
        self.machine = machine
        self.optional_magic = optional_magic
        self.sections = sections
        self.directories = directories


def _checked_end(begin: int, size: int, limit: int, label: str) -> int:
    if begin < 0 or size < 0 or begin > limit or size > limit - begin:
        raise CorrespondenceError(f"{label} out of bounds")
    return begin + size


def _u16(data: bytes, offset: int, label: str = "u16") -> int:
    _checked_end(offset, 2, len(data), label)
    return struct.unpack_from("<H", data, offset)[0]


def _u32(data: bytes, offset: int, label: str = "u32") -> int:
    _checked_end(offset, 4, len(data), label)
    return struct.unpack_from("<I", data, offset)[0]


def _u64(data: bytes, offset: int, label: str = "u64") -> int:
    _checked_end(offset, 8, len(data), label)
    return struct.unpack_from("<Q", data, offset)[0]


def _is_power_of_two(value: int) -> bool:
    return value > 0 and (value & (value - 1)) == 0


def _align_up(value: int, alignment: int) -> int:
    return (value + alignment - 1) & -alignment


def _parse_layout(data: bytes) -> _Layout:
    if not 1 <= len(data) <= static_ir.MAX_IMAGE_BYTES:
        raise CorrespondenceError("image bound refused")
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise CorrespondenceError("DOS signature refused")
    pe_offset = _u32(data, 0x3C, "PE offset")
    _checked_end(pe_offset, 24, len(data), "PE/COFF header")
    if data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise CorrespondenceError("PE signature refused")
    machine = _u16(data, pe_offset + 4, "machine")
    section_count = _u16(data, pe_offset + 6, "section count")
    optional_size = _u16(data, pe_offset + 20, "optional size")
    if machine != MACHINE_X64 or not 1 <= section_count <= MAX_SECTION_COUNT:
        raise CorrespondenceError("x64 PE identity refused")
    optional = pe_offset + 24
    optional_end = _checked_end(optional, optional_size, len(data), "optional header")
    if optional_size < 112 or _u16(data, optional, "optional magic") != OPTIONAL_MAGIC_PE32_PLUS:
        raise CorrespondenceError("PE32+ optional header refused")
    image_base = _u64(data, optional + 24, "image base")
    section_alignment = _u32(data, optional + 32, "section alignment")
    file_alignment = _u32(data, optional + 36, "file alignment")
    size_of_image = _u32(data, optional + 56, "SizeOfImage")
    size_of_headers = _u32(data, optional + 60, "SizeOfHeaders")
    directory_count = _u32(data, optional + 108, "directory count")
    if (not _is_power_of_two(section_alignment) or section_alignment < 0x1000 or
            not _is_power_of_two(file_alignment) or not 0x200 <= file_alignment <= 0x10000 or
            file_alignment > section_alignment or size_of_image == 0 or
            size_of_image % section_alignment != 0 or size_of_headers == 0 or
            size_of_headers > size_of_image or size_of_headers > len(data) or
            directory_count > MAX_DIRECTORY_COUNT or
            optional_size < 112 + directory_count * 8):
        raise CorrespondenceError("PE alignment or bounds refused")
    if size_of_headers % file_alignment != 0:
        raise CorrespondenceError("header alignment refused")
    directories: list[tuple[int, int]] = []
    for index in range(directory_count):
        entry = optional + 112 + index * 8
        directories.append((_u32(data, entry, "directory RVA"),
                            _u32(data, entry + 4, "directory size")))
    while len(directories) < MAX_DIRECTORY_COUNT:
        directories.append((0, 0))
    table = optional_end
    section_table_end = _checked_end(table, section_count * 40, len(data), "section table")
    if section_table_end > size_of_headers:
        raise CorrespondenceError("section table exceeds headers")
    sections: list[_Section] = []
    virtual_ranges: list[tuple[int, int]] = []
    raw_ranges: list[tuple[int, int]] = []
    for index in range(section_count):
        entry = table + index * 40
        virtual_size = _u32(data, entry + 8, "section virtual size")
        virtual_address = _u32(data, entry + 12, "section RVA")
        raw_size = _u32(data, entry + 16, "section raw size")
        raw_pointer = _u32(data, entry + 20, "section raw pointer")
        characteristics = _u32(data, entry + 36, "section characteristics")
        span = max(virtual_size, raw_size)
        if (span == 0 or virtual_address % section_alignment != 0 or
                virtual_address < size_of_headers):
            raise CorrespondenceError("section virtual alignment refused")
        mapped_size = _align_up(span, section_alignment)
        mapped_end = _checked_end(virtual_address, mapped_size, size_of_image,
                                  "section virtual range")
        if raw_size:
            if (raw_pointer % file_alignment != 0 or
                    raw_pointer < size_of_headers or
                    raw_pointer % file_alignment != 0):
                raise CorrespondenceError("section raw alignment refused")
            raw_end = _checked_end(raw_pointer, raw_size, len(data),
                                   "section raw range")
            for previous_begin, previous_end in raw_ranges:
                if raw_pointer < previous_end and previous_begin < raw_end:
                    raise CorrespondenceError("section raw ranges overlap")
            raw_ranges.append((raw_pointer, raw_end))
        for previous_begin, previous_end in virtual_ranges:
            if virtual_address < previous_end and previous_begin < mapped_end:
                raise CorrespondenceError("section virtual ranges overlap")
        virtual_ranges.append((virtual_address, mapped_end))
        sections.append(_Section(index, virtual_size, virtual_address, raw_size,
                                 raw_pointer, characteristics, mapped_end))
    return _Layout(image_base, section_alignment, file_alignment, size_of_headers,
                   size_of_image, machine, OPTIONAL_MAGIC_PE32_PLUS, sections,
                   directories)


def _section_for_rva(layout: _Layout, rva: int, size: int) -> _Section | None:
    if rva < 0 or size < 0 or rva > layout.size_of_image or size > layout.size_of_image - rva:
        raise CorrespondenceError("RVA range refused")
    matches = [section for section in layout.sections
               if rva >= section.virtual_address and
               rva < section.mapped_end and
               size <= section.mapped_end - rva]
    if len(matches) > 1:
        raise CorrespondenceError("RVA maps to overlapping sections")
    return matches[0] if matches else None


def _map_rva(data: bytes, layout: _Layout, rva: int, size: int,
             *, require_raw: bool = False) -> tuple[bytes, bool, str, int | None]:
    if size < 0 or size > MAX_DIRECTORY_BYTES:
        raise CorrespondenceError("mapped range bound refused")
    _checked_end(rva, size, layout.size_of_image, "mapped RVA")
    if rva < layout.size_of_headers:
        if rva + size > layout.size_of_headers or rva + size > len(data):
            raise CorrespondenceError("header mapping refused")
        return data[rva:rva + size], True, "headers-raw-backed", None
    section = _section_for_rva(layout, rva, size)
    if section is None:
        raise CorrespondenceError("RVA has no mapped section")
    delta = rva - section.virtual_address
    raw_available = max(0, section.raw_size - delta)
    raw_count = min(size, raw_available)
    if raw_count:
        raw_offset = section.raw_pointer + delta
        _checked_end(raw_offset, raw_count, len(data), "mapped raw range")
        payload = data[raw_offset:raw_offset + raw_count]
    else:
        raw_offset = None
        payload = b""
    if raw_count < size:
        payload += b"\0" * (size - raw_count)
    raw_backed = raw_count == size
    if require_raw and not raw_backed:
        raise CorrespondenceError("target-zero-fill")
    return payload, raw_backed, "section-raw-backed" if raw_backed else "section-zero-fill", section.index


def _directory_inventory(data: bytes, layout: _Layout) -> list[dict[str, object]]:
    inventory: list[dict[str, object]] = []
    target_end = TARGET_END_RVA
    for index in sorted(DIRECTORY_NAMES):
        rva, size = layout.directories[index]
        if (rva == 0) != (size == 0):
            raise CorrespondenceError("directory null pairing refused")
        if size > MAX_DIRECTORY_BYTES:
            raise CorrespondenceError("directory size bound refused")
        mapped_section: int | None = None
        raw_backed = True
        if size:
            _, raw_backed, _, mapped_section = _map_rva(
                data, layout, rva, size, require_raw=True)
        overlaps = bool(size and rva < target_end and TARGET_RVA < rva + size)
        if overlaps:
            raise CorrespondenceError("loader patch directory overlaps target")
        inventory.append({
            "index": index,
            "name": DIRECTORY_NAMES[index],
            "rva": rva,
            "size": size,
            "mapped_section_index": mapped_section,
            "raw_backed": raw_backed,
            "overlaps_target": overlaps,
        })
    return inventory


def _relocation_summary(data: bytes, layout: _Layout) -> dict[str, object]:
    directory_rva, directory_size = layout.directories[5]
    summary: dict[str, object] = {
        "directory_rva": directory_rva,
        "directory_size": directory_size,
        "block_count": 0,
        "entry_count": 0,
        "absolute_count": 0,
        "dir64_count": 0,
        "overlap_count": 0,
        "overlap_types": [],
        "base_relocations_overlap_target": False,
    }
    if not directory_size:
        return summary
    directory, raw_backed, _, _ = _map_rva(
        data, layout, directory_rva, directory_size, require_raw=True)
    del raw_backed
    offset = 0
    types: set[str] = set()
    while offset < directory_size:
        if directory_size - offset < 8:
            raise CorrespondenceError("relocation block truncated")
        page_rva = struct.unpack_from("<I", directory, offset)[0]
        block_size = struct.unpack_from("<I", directory, offset + 4)[0]
        if (block_size < 8 or block_size > directory_size - offset or
                (block_size - 8) % 2 != 0 or page_rva % 0x1000 != 0):
            raise CorrespondenceError("relocation block malformed")
        summary["block_count"] = int(summary["block_count"]) + 1
        if int(summary["block_count"]) > MAX_RELOCATION_BLOCKS:
            raise CorrespondenceError("relocation block cap")
        entry_offset = offset + 8
        entry_end = offset + block_size
        while entry_offset < entry_end:
            raw_entry = struct.unpack_from("<H", directory, entry_offset)[0]
            relocation_type = raw_entry >> 12
            displacement = raw_entry & 0x0FFF
            summary["entry_count"] = int(summary["entry_count"]) + 1
            if int(summary["entry_count"]) > MAX_RELOCATION_ENTRIES:
                raise CorrespondenceError("relocation entry cap")
            type_name = RELOCATION_TYPE_NAMES.get(relocation_type)
            if type_name is None:
                raise CorrespondenceError("unknown relocation type")
            types.add(type_name)
            if relocation_type == IMAGE_REL_BASED_ABSOLUTE:
                summary["absolute_count"] = int(summary["absolute_count"]) + 1
            else:
                summary["dir64_count"] = int(summary["dir64_count"]) + 1
                patch_rva = page_rva + displacement
                _checked_end(patch_rva, 8, layout.size_of_image, "relocation patch")
                if patch_rva < TARGET_END_RVA and TARGET_RVA < patch_rva + 8:
                    summary["overlap_count"] = int(summary["overlap_count"]) + 1
                    summary["base_relocations_overlap_target"] = True
            entry_offset += 2
        offset += block_size
    summary["overlap_types"] = sorted(types.intersection({"dir64"})) if summary["base_relocations_overlap_target"] else []
    return summary


def analyze_pe_bytes(data: bytes, *, expected_interval_sha256: str | None = None) -> dict[str, object]:
    """Analyze one complete PE byte string; production auth is done by caller."""
    layout = _parse_layout(data)
    mapped_interval, raw_backed, mapping, section_index = _map_rva(
        data, layout, TARGET_RVA, TARGET_SIZE, require_raw=True)
    if section_index is None:
        raise CorrespondenceError("target mapping section refused")
    section = layout.sections[section_index]
    target_raw_offset = section.raw_pointer + TARGET_RVA - section.virtual_address
    target_raw_end = _checked_end(target_raw_offset, TARGET_SIZE, len(data),
                                  "target raw interval")
    raw_interval = data[target_raw_offset:target_raw_end]
    raw_digest = hashlib.sha256(raw_interval).hexdigest()
    mapped_digest = hashlib.sha256(mapped_interval).hexdigest()
    if expected_interval_sha256 is not None and raw_digest != expected_interval_sha256:
        raise CorrespondenceError("target interval digest refused")
    if mapped_interval != raw_interval or mapped_digest != raw_digest:
        raise CorrespondenceError("mapped interval differs")
    if not section.characteristics & IMAGE_SCN_MEM_EXECUTE:
        raise CorrespondenceError("target section is not executable")
    directories = _directory_inventory(data, layout)
    relocations = _relocation_summary(data, layout)
    base_overlap = bool(relocations["base_relocations_overlap_target"])
    conclusion = "base-relocations-overlap-target" if base_overlap else "standard-section-mapping-preserves-interval"
    return {
        "pe": {
            "machine": "x64",
            "optional_header": "pe32-plus",
            "image_base": layout.image_base,
            "section_alignment": layout.section_alignment,
            "file_alignment": layout.file_alignment,
            "size_of_headers": layout.size_of_headers,
            "size_of_image": layout.size_of_image,
            "section_count": len(layout.sections),
            "target_mapping": mapping,
            "target_section_index": section.index,
            "target_section_rva": section.virtual_address,
            "target_section_virtual_size": section.virtual_size,
            "target_section_raw_size": section.raw_size,
            "target_section_raw_pointer": section.raw_pointer,
            "target_raw_offset": target_raw_offset,
            "target_raw_backed": raw_backed,
            "target_raw_interval_sha256": raw_digest,
            "target_mapped_interval_sha256": mapped_digest,
            "mapped_equals_raw": mapped_digest == raw_digest,
        },
        "loader": {
            "preferred_base_mapping": "preserves-raw-interval",
            "zero_fill_bytes": 0,
            "standard_loader_scope": "section-mapping-and-base-relocations-only",
            "directories": directories,
        },
        "relocations": relocations,
        "semantic_boundary": {
            "status": "static-correspondence-complete",
            "conclusion": conclusion,
            "preferred_base_preserves_interval": True,
            "base_relocations_do_not_overlap": not base_overlap,
            "nonpreferred_base_relocation_changes_target": base_overlap,
            "selection": "not-admitted",
            "production_integration": False,
            "next_decisive_step": "new-reviewed-loaded-code-byte-attestation",
        },
    }


def _pin(relative: str, lines: str, role: str) -> dict[str, str]:
    path = ROOT / relative
    if not path.is_file() or path.is_symlink():
        raise CorrespondenceError("source pin unavailable")
    payload = static_ir.read_authenticated_file(
        path.absolute(), path.stat().st_size, None, "F-283 source",
    )
    return {
        "path": relative,
        "sha256": hashlib.sha256(payload).hexdigest(),
        "lines": lines,
        "role": role,
    }


def source_pins() -> dict[str, object]:
    return {
        "analyzer": _pin(
            "tools/get_land_texture_pe_correspondence.py", "1-542",
            "authenticated PE section/relocation correspondence analyzer",
        ),
        "f281_authenticator": _pin(
            "tools/get_land_texture_static_ir.py", "1-1087",
            "authenticated image and Address Library descriptor boundary",
        ),
        "pe_runtime_checker": _pin(
            "tools/check_pe_runtime_functions.py", "75-225",
            "authenticated .pdata interval checker",
        ),
        "address_library_decoder": _pin(
            "tools/addresslib_lookup.py", "1-220",
            "bounded Address Library mapping decoder",
        ),
        "pe_format": {
            "authority": "MicrosoftDocs/win32",
            "commit": "47e64c189dcb1c1a42c221380ccf0ec81cc82d4b",
            "file": "desktop-src/Debug/pe-format.md",
            "lines": "9-11,38-48,91-101",
        },
    }


def analyze_inputs(image: Path, address_library: Path) -> dict[str, object]:
    image_data = static_ir.read_authenticated_file(
        image, IMAGE_SIZE, IMAGE_SHA256, "Skyrim image",
    )
    address_data = static_ir.read_authenticated_file(
        address_library, ADDRESS_LIBRARY_SIZE, ADDRESS_LIBRARY_SHA256,
        "Address Library",
    )
    version, mappings = static_ir.addresslib_lookup.decode(io.BytesIO(address_data))
    if (version != (1, 6, 1170, 0) or
            mappings.get(TARGET_FORM_ID) != TARGET_RVA or
            mappings.get(ADJACENT_FORM_ID) != static_ir.ADJACENT_RVA):
        raise CorrespondenceError("Address Library mapping refused")
    try:
        pdata = static_ir.check_pe_runtime_functions.parse_pe_runtime_functions(
            image_data, TARGET_RVA, TARGET_RVA, TARGET_END_RVA,
        )
    except (ValueError, static_ir.check_pe_runtime_functions.PeFormatError) as error:
        raise CorrespondenceError("PE runtime-function interval refused") from error
    result = analyze_pe_bytes(image_data, expected_interval_sha256=TARGET_SHA256)
    return {
        "schema": SCHEMA,
        "event": EVENT,
        "runtime": RUNTIME,
        "target": {
            "abi_symbol": "TES::GetLandTexture",
            "address_library_id": TARGET_FORM_ID,
            "adjacent_address_library_id": ADJACENT_FORM_ID,
            "target_rva": TARGET_RVA,
            "end_rva": TARGET_END_RVA,
            "adjacent_rva": static_ir.ADJACENT_RVA,
            "window_size": TARGET_SIZE,
            "image_size": len(image_data),
            "image_sha256": hashlib.sha256(image_data).hexdigest(),
            "address_library_size": len(address_data),
            "address_library_sha256": hashlib.sha256(address_data).hexdigest(),
            "interval_sha256": TARGET_SHA256,
            "pdata_exception_directory_rva": pdata["exception_directory_rva"],
            "pdata_exception_directory_size": pdata["exception_directory_size"],
            "pdata_entries": pdata["pdata_entries"],
            "pdata_covering_entries": pdata["covering_entries"],
        },
        "pe": result["pe"],
        "loader": result["loader"],
        "relocations": result["relocations"],
        "source_pins": source_pins(),
        "semantic_boundary": result["semantic_boundary"],
    }


def _json(value: object) -> bytes:
    encoded = (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if len(encoded) > MAX_RESULT_BYTES:
        raise CorrespondenceError("result bound refused")
    return encoded


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--address-library", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        output = _json(analyze_inputs(args.image.absolute(), args.address_library.absolute()))
    except (OSError, CorrespondenceError, static_ir.StaticIrError, ValueError, TypeError, KeyError):
        print("GetLandTexture PE correspondence refused: bounded-evidence-failure", file=sys.stderr)
        return 2
    sys.stdout.buffer.write(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
