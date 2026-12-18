#!/usr/bin/env python3
"""Resolve Address Library IDs from a local version*.bin file.

This is a research helper based on CommonLibSSE-NG's documented ID database
decoder. It does not contain or redistribute Address Library data.
"""

from __future__ import annotations

import argparse
import io
import struct
from pathlib import Path


def read_value(stream: io.BytesIO, fmt: str) -> int:
    size = struct.calcsize(fmt)
    value = stream.read(size)
    if len(value) != size:
        raise ValueError("unexpected end of Address Library file")
    return int(struct.unpack(fmt, value)[0])


def decode(path: Path | io.BytesIO) -> tuple[tuple[int, int, int, int], dict[int, int]]:
    """Decode a path or an already authenticated bounded byte stream."""
    stream = path if isinstance(path, io.BytesIO) else io.BytesIO(path.read_bytes())
    format_version = read_value(stream, "<i")
    if format_version not in (1, 2):
        raise ValueError(f"unsupported Address Library format {format_version}")

    version = tuple(read_value(stream, "<i") for _ in range(4))
    name_length = read_value(stream, "<i")
    stream.seek(name_length, io.SEEK_CUR)
    pointer_size = read_value(stream, "<i")
    address_count = read_value(stream, "<i")

    result: dict[int, int] = {}
    previous_id = 0
    previous_offset = 0

    def delta(code: int, previous: int) -> int:
        if code == 0:
            return read_value(stream, "<Q")
        if code == 1:
            return previous + 1
        if code == 2:
            return previous + read_value(stream, "<B")
        if code == 3:
            return previous - read_value(stream, "<B")
        if code == 4:
            return previous + read_value(stream, "<H")
        if code == 5:
            return previous - read_value(stream, "<H")
        if code == 6:
            return read_value(stream, "<H")
        if code == 7:
            return read_value(stream, "<I")
        raise ValueError(f"unsupported delta encoding {code}")

    for _ in range(address_count):
        type_byte = read_value(stream, "<B")
        low = type_byte & 0xF
        high = type_byte >> 4

        current_id = delta(low, previous_id)
        scaled_previous = previous_offset // pointer_size if high & 8 else previous_offset
        current_offset = delta(high & 7, scaled_previous)
        if high & 8:
            current_offset *= pointer_size

        result[current_id] = current_offset
        previous_id = current_id
        previous_offset = current_offset

    return version, result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("database", type=Path)
    parser.add_argument("ids", nargs="+", type=int)
    args = parser.parse_args()

    version, mappings = decode(args.database)
    print("runtime=" + ".".join(str(part) for part in version))
    for address_id in args.ids:
        if address_id not in mappings:
            print(f"{address_id}=NOT_FOUND")
            continue
        print(f"{address_id}=0x{mappings[address_id]:X}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
