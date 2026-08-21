#!/usr/bin/env python3
"""Check bounded PE32+ exception-directory/runtime-function metadata.

The checker intentionally reports only aggregate metadata and whether a target
RVA is covered. It never emits section bytes, discovered function bounds, or
file paths. An optional expected interval contract reports only a match flag.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import dataclass
from pathlib import Path


MAX_IMAGE_BYTES = 512 * 1024 * 1024
MAX_SECTIONS = 96
MAX_DATA_DIRECTORIES = 16
MAX_EXCEPTION_DIRECTORY_BYTES = 64 * 1024 * 1024
MAX_RUNTIME_FUNCTIONS = 1 << 20
IMAGE_SCN_MEM_EXECUTE = 0x20000000


class PeFormatError(ValueError):
    """The input is not a bounded, structurally valid PE32+ image."""


@dataclass(frozen=True)
class _Section:
    virtual_address: int
    virtual_end: int
    raw_pointer: int
    raw_size: int
    executable: bool


def _checked_end(begin: int, size: int, limit: int, label: str) -> int:
    if begin < 0 or size < 0 or begin > limit or size > limit - begin:
        raise PeFormatError(f"{label} is out of bounds")
    return begin + size


def _u16(data: bytes, offset: int) -> int:
    end = _checked_end(offset, 2, len(data), "u16")
    return struct.unpack_from("<H", data, offset)[0] if end else 0


def _u32(data: bytes, offset: int) -> int:
    end = _checked_end(offset, 4, len(data), "u32")
    return struct.unpack_from("<I", data, offset)[0] if end else 0


def _section_for_range(
    sections: list[_Section], rva: int, size: int
) -> _Section:
    matches = [
        section
        for section in sections
        if rva >= section.virtual_address
        and rva <= section.virtual_end
        and size <= section.virtual_end - rva
    ]
    if len(matches) != 1:
        raise PeFormatError("RVA range does not map to one PE section")
    section = matches[0]
    delta = rva - section.virtual_address
    if delta > section.raw_size or size > section.raw_size - delta:
        raise PeFormatError("RVA range is not backed by section file bytes")
    return section


def parse_pe_runtime_functions(
    data: bytes,
    target_rva: int,
    expected_begin_rva: int | None = None,
    expected_end_rva: int | None = None,
) -> dict[str, int | bool]:
    """Validate PE32+ metadata and optionally require one exact target interval."""

    if len(data) == 0 or len(data) > MAX_IMAGE_BYTES:
        raise PeFormatError("PE image is empty or exceeds the input cap")
    if target_rva < 0 or target_rva > 0xFFFFFFFF:
        raise PeFormatError("target RVA is outside uint32")
    if (expected_begin_rva is None) != (expected_end_rva is None):
        raise PeFormatError("expected interval requires both bounds")
    if expected_begin_rva is not None and expected_end_rva is not None:
        if not 0 <= expected_begin_rva <= 0xFFFFFFFF:
            raise PeFormatError("expected begin RVA is outside uint32")
        if not 0 <= expected_end_rva <= 0xFFFFFFFF:
            raise PeFormatError("expected end RVA is outside uint32")
        if expected_begin_rva >= expected_end_rva:
            raise PeFormatError("expected interval is empty or reversed")
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise PeFormatError("DOS header is malformed")
    pe_offset = _u32(data, 0x3C)
    pe_end = _checked_end(pe_offset, 24, len(data), "PE header")
    if data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise PeFormatError("PE signature is malformed")
    machine = _u16(data, pe_offset + 4)
    section_count = _u16(data, pe_offset + 6)
    optional_size = _u16(data, pe_offset + 20)
    if machine != 0x8664 or section_count == 0 or section_count > MAX_SECTIONS:
        raise PeFormatError("COFF header is not bounded x64 PE")
    optional = pe_offset + 24
    optional_end = _checked_end(optional, optional_size, len(data), "optional header")
    if optional_size < 144 or _u16(data, optional) != 0x20B:
        raise PeFormatError("optional header is not bounded PE32+")
    size_of_image = _u32(data, optional + 56)
    if size_of_image == 0:
        raise PeFormatError("PE image size is zero")
    directory_count = _u32(data, optional + 108)
    if directory_count < 4 or directory_count > MAX_DATA_DIRECTORIES:
        raise PeFormatError("PE data-directory count is unsupported")
    directory_end = _checked_end(
        optional + 112, directory_count * 8, optional_end, "data directories"
    )
    exception_directory = optional + 112 + 3 * 8
    exception_rva = _u32(data, exception_directory)
    exception_size = _u32(data, exception_directory + 4)
    if exception_rva == 0 or exception_size == 0:
        raise PeFormatError("exception directory is missing")
    if exception_size > MAX_EXCEPTION_DIRECTORY_BYTES:
        raise PeFormatError("exception directory exceeds the input cap")
    if exception_size % 12 != 0:
        raise PeFormatError("exception directory is truncated")
    function_count = exception_size // 12
    if function_count == 0 or function_count > MAX_RUNTIME_FUNCTIONS:
        raise PeFormatError("runtime-function count is unbounded")

    section_table = optional_end
    section_table_end = _checked_end(
        section_table, section_count * 40, len(data), "section table"
    )
    del pe_end, directory_end
    sections: list[_Section] = []
    raw_ranges: list[tuple[int, int]] = []
    virtual_ranges: list[tuple[int, int]] = []
    for index in range(section_count):
        offset = section_table + index * 40
        virtual_size = _u32(data, offset + 8)
        virtual_address = _u32(data, offset + 12)
        raw_size = _u32(data, offset + 16)
        raw_pointer = _u32(data, offset + 20)
        characteristics = _u32(data, offset + 36)
        span = max(virtual_size, raw_size)
        if span == 0:
            raise PeFormatError("section has no bounded virtual span")
        virtual_end = _checked_end(
            virtual_address, span, size_of_image, "section virtual range"
        )
        if raw_size:
            _checked_end(raw_pointer, raw_size, len(data), "section raw range")
        for prior_begin, prior_end in virtual_ranges:
            if virtual_address < prior_end and prior_begin < virtual_end:
                raise PeFormatError("section virtual ranges overlap")
        if raw_size:
            raw_end = raw_pointer + raw_size
            for prior_begin, prior_end in raw_ranges:
                if raw_pointer < prior_end and prior_begin < raw_end:
                    raise PeFormatError("section raw ranges overlap")
            raw_ranges.append((raw_pointer, raw_end))
        virtual_ranges.append((virtual_address, virtual_end))
        sections.append(
            _Section(
                virtual_address,
                virtual_end,
                raw_pointer,
                raw_size,
                bool(characteristics & IMAGE_SCN_MEM_EXECUTE),
            )
        )
    del section_table_end

    exception_section = _section_for_range(sections, exception_rva, exception_size)
    exception_offset = exception_section.raw_pointer + (
        exception_rva - exception_section.virtual_address
    )
    _checked_end(exception_offset, exception_size, len(data), "exception bytes")

    previous_begin = -1
    previous_end = -1
    covering = 0
    covering_begin = -1
    covering_end = -1
    for index in range(function_count):
        entry = exception_offset + index * 12
        begin = _u32(data, entry)
        end = _u32(data, entry + 4)
        unwind = _u32(data, entry + 8)
        if begin >= end or begin < previous_begin or begin < previous_end:
            raise PeFormatError("runtime-function entries overlap or are unsorted")
        if end > size_of_image or unwind == 0 or unwind >= size_of_image:
            raise PeFormatError("runtime-function entry is outside PE image")
        code_section = _section_for_range(sections, begin, end - begin)
        if not code_section.executable:
            raise PeFormatError("runtime-function range is not executable")
        if begin <= target_rva < end:
            covering += 1
            covering_begin = begin
            covering_end = end
        previous_begin = begin
        previous_end = end
    result: dict[str, int | bool] = {
        "exception_directory_rva": exception_rva,
        "exception_directory_size": exception_size,
        "pdata_entries": function_count,
        "target_rva": target_rva,
        "covering_entries": covering,
    }
    if expected_begin_rva is not None and expected_end_rva is not None:
        if covering != 1:
            raise PeFormatError(
                "expected interval does not have one covering entry"
            )
        if covering_begin != expected_begin_rva or covering_end != expected_end_rva:
            raise PeFormatError("expected interval does not match covering entry")
        result.update(
            {
                "expected_interval_match": True,
            }
        )
    return result


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--target-rva", required=True, type=lambda value: int(value, 0))
    parser.add_argument("--expected-begin-rva", type=lambda value: int(value, 0))
    parser.add_argument("--expected-end-rva", type=lambda value: int(value, 0))
    args = parser.parse_args(argv)
    try:
        with args.image.open("rb") as stream:
            image = stream.read(MAX_IMAGE_BYTES + 1)
        result = parse_pe_runtime_functions(
            image,
            args.target_rva,
            args.expected_begin_rva,
            args.expected_end_rva,
        )
    except OSError:
        print(
            "PE runtime-function check failed: input unavailable",
            file=sys.stderr,
        )
        return 1
    except (PeFormatError, ValueError) as error:
        print(f"PE runtime-function check failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
