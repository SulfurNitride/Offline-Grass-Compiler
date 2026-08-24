#!/usr/bin/env python3
"""Generate and validate a tiny deterministic WRLD/RNAM fixture load order.

The output contains numeric TES records only and is intended for ignored
``runtime/private`` or ``captures/private`` directories.  It is not a stock
asset and is never copied into the repository.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path
from typing import Iterable


SCHEMA = 1
WORLDSPACE = 0x800
BASE_MASTERS = [
    "Skyrim.esm",
    "Update.esm",
    "Dawnguard.esm",
    "HearthFires.esm",
    "Dragonborn.esm",
]
MASTER = "MergeMaster.esm"
SIBLING_A = "MergeSiblingA.esp"
SIBLING_B = "MergeSiblingB.esp"
# FormIDs in a plugin are encoded against that plugin's local master list.
# MergeMaster is the first (slot zero) master of each sibling.  Runtime
# encoding is derived separately from the complete load order below.
MASTER_SLOT = 0


def fourcc(value: str) -> bytes:
    if len(value) != 4 or not value.isascii():
        raise ValueError(f"invalid FourCC: {value!r}")
    return value.encode("ascii")


def record(kind: str, form_id: int, payload: bytes = b"", flags: int = 0) -> bytes:
    return struct.pack("<4sIIIII", fourcc(kind), len(payload), flags, form_id, 0, 0) + payload


def subrecord(kind: str, payload: bytes) -> bytes:
    if len(payload) > 0xFFFF:
        raise ValueError("fixture subrecord exceeds classic size")
    return fourcc(kind) + struct.pack("<H", len(payload)) + payload


def group(label: int, group_type: int, children: bytes) -> bytes:
    return struct.pack("<4sIIIII", b"GRUP", 24 + len(children), label, group_type, 0, 0) + children


def grid_group_label(x: int, y: int) -> int:
    """Pack signed int16 Y,X group coordinates into the TES u32 label."""
    if not -0x8000 <= x <= 0x7FFF or not -0x8000 <= y <= 0x7FFF:
        raise ValueError("exterior group coordinate is outside signed int16")
    return ((y & 0xFFFF) << 16) | (x & 0xFFFF)


def rnam_block(x: int, y: int, entries: Iterable[tuple[int, int, int]]) -> bytes:
    values = list(entries)
    payload = struct.pack("<hhI", y, x, len(values))
    for form_id, containing_x, containing_y in values:
        payload += struct.pack("<Ihh", form_id, containing_y, containing_x)
    return subrecord("RNAM", payload)


def refr_payload(base: int = 0x900, *, initially_disabled: bool = False) -> bytes:
    del initially_disabled
    transform = struct.pack("<6f", 0.0, 0.0, 0.0, 0.0, 0.0, 0.0)
    return subrecord("NAME", struct.pack("<I", base)) + subrecord("DATA", transform)


def cell_group(
    cell_id: int,
    x: int,
    y: int,
    refs: Iterable[tuple[int, int]],
    *,
    child_group_type: int = 8,
) -> bytes:
    if not -0x80000000 <= x <= 0x7FFFFFFF or not -0x80000000 <= y <= 0x7FFFFFFF:
        raise ValueError("fixture cell coordinate is outside int32")
    if child_group_type not in {8, 9}:
        raise ValueError("fixture reference group must be persistent (8) or temporary (9)")
    # Exterior cells carry XCLC; the production scanner/resolver must not infer
    # coordinates from a group label alone.
    cell_payload = subrecord("DATA", b"\x00\x00") + subrecord(
        "XCLC", struct.pack("<iiI", x, y, 0)
    )
    cell = record("CELL", cell_id, cell_payload)
    children = b"".join(
        group(cell_id, child_group_type, record("REFR", ref_id, refr_payload(), flags=flags))
        for ref_id, flags in refs
    )
    # Exterior type-5 sub-blocks contain the CELL record followed by its
    # type-6 Cell Children group. Type-6 then contains type-8/9 reference
    # groups; it does not wrap the CELL record.
    return cell + group(cell_id, 6, children)


def exterior_cell_groups(
    cells: Iterable[tuple[int, int, int, Iterable[tuple[int, int]], int]],
) -> bytes:
    """Build world-children -> block(4) -> sub-block(5) -> CELL + children(6).

    Mutagen's pinned Skyrim writer derives exterior blocks from floor(x/32,
    y/32) and sub-blocks from floor(x/8, y/8).  Group labels store signed
    Y,X int16 coordinates.  Grouping cells before serialization ensures one
    type-4/type-5 node per coordinate rather than duplicate sibling groups.
    """
    blocks: dict[tuple[int, int], dict[tuple[int, int], list[bytes]]] = {}
    for cell_id, x, y, refs, child_group_type in cells:
        block_key = (x // 32, y // 32)
        sub_block_key = (x // 8, y // 8)
        sub_blocks = blocks.setdefault(block_key, {})
        sub_blocks.setdefault(sub_block_key, []).append(
            cell_group(
                cell_id,
                x,
                y,
                refs,
                child_group_type=child_group_type,
            )
        )
    return b"".join(
        group(
            grid_group_label(block_x, block_y),
            4,
            b"".join(
                group(
                    grid_group_label(sub_block_x, sub_block_y),
                    5,
                    b"".join(cell_nodes),
                )
                for (sub_block_x, sub_block_y), cell_nodes in sub_blocks.items()
            ),
        )
        for (block_x, block_y), sub_blocks in blocks.items()
    )


def worldspace_record(
    rnam: bytes,
    *,
    form_id: int = WORLDSPACE,
    flags: int = 0,
) -> bytes:
    # Mutagen's Skyrim schema marks WRLD DATA Flags as a non-nullable one-byte
    # field. Other optional WRLD fields are intentionally not invented here;
    # engine acceptance of this minimal diagnostic WRLD remains Unknown.
    return record(
        "WRLD",
        form_id,
        rnam + subrecord("DATA", b"\x00"),
        flags=flags,
    )


def tes4(
    masters: Iterable[str],
    *,
    num_records: int,
    next_form_id: int,
    is_master: bool = False,
) -> bytes:
    if num_records < 0 or num_records > 0xFFFFFFFF:
        raise ValueError("TES4 record count is outside uint32")
    if next_form_id < 0 or next_form_id > 0x00FFFFFF:
        raise ValueError("TES4 next FormID is outside local range")
    payload = subrecord("HEDR", struct.pack("<fII", 1.71, num_records, next_form_id))
    for name in masters:
        payload += subrecord("MAST", name.encode("ascii") + b"\x00")
        payload += subrecord("DATA", struct.pack("<Q", 0))
    return record("TES4", 0, payload, flags=0x1 if is_master else 0)


def wrld_group(
    rnam: bytes,
    cells: bytes,
    *,
    worldspace_form_id: int = WORLDSPACE,
    flags: int = 0,
) -> bytes:
    # TES4 group hierarchy: top-level type 0 WRLD group, WRLD record first,
    # then one type 1 world-children group containing exterior type-4 blocks,
    # type-5 sub-blocks, type-6 CELL blocks, and type 8/9 reference children.
    children = group(worldspace_form_id, 1, cells)
    # The top-level WRLD group label is the WRLD FourCC. Only its type-1
    # world-children group carries the parent WRLD FormID label.
    return group(
        int.from_bytes(fourcc("WRLD"), "little"),
        0,
        worldspace_record(rnam, form_id=worldspace_form_id, flags=flags) + children,
    )


def master_bytes() -> bytes:
    master_rnam = b"".join(
        (
            rnam_block(0, 0, [(0x801, 0, 0)]),
            rnam_block(1, 0, [(0x802, 1, 0), (0x802, 1, 0)]),
            rnam_block(2, 0, [(0x803, 2, 0)]),
            rnam_block(4, 0, [(0x804, 4, 1)]),
            rnam_block(5, 0, [(0x805, 5, 0)]),
            rnam_block(7, 0, [(0x806, 7, 0)]),
            rnam_block(8, 0, [(0x807, 8, 0)]),
        )
    )
    cells = exterior_cell_groups(
        (
            cell_id,
            x,
            y,
            [(ref_id, 0) for ref_id in ref_ids],
            8,
        )
        for cell_id, x, y, ref_ids in (
            (0xA01, 0, 0, [0x801]),
            (0xA02, 1, 0, [0x802]),
            (0xA03, 2, 0, [0x803]),
            (0xA04, 4, 1, [0x804]),
            (0xA05, 5, 0, [0x805]),
            (0xA06, 7, 0, [0x806]),
            (0xA07, 8, 0, [0x807]),
        )
    )
    stat_group = group(
        int.from_bytes(fourcc("STAT"), "little"),
        0,
        record("STAT", 0x900, subrecord("EDID", b"OGC_MergeFixture\x00")),
    )
    return tes4(
        (),
        num_records=16,
        next_form_id=0xA08,
        is_master=True,
    ) + stat_group + wrld_group(master_rnam, cells)


def sibling_a_bytes() -> bytes:
    master_ref = lambda local_id: (MASTER_SLOT << 24) | local_id
    rnam = b"".join(
        (
            rnam_block(1, 0, [(master_ref(0x802), 1, 0)]),
            # Same FormID as the master, deliberately authored under a
            # different outer grid for the cross-definition case.
            rnam_block(3, 0, [(master_ref(0x803), 3, 0)]),
            rnam_block(5, 0, [(master_ref(0x805), 5, 0)]),
        )
    )
    # WRLD is an override of MergeMaster, so its raw FormID is encoded in the
    # first master slot. Only newly-created CELL records below use the sibling
    # current-plugin slot.
    current_worldspace = (MASTER_SLOT << 24) | WORLDSPACE
    current_cell = ((MASTER_SLOT + 1) << 24) | 0xA08
    moved = exterior_cell_groups(
        ((current_cell, 5, 0, [(master_ref(0x805), 0)], 8),)
    )
    return tes4(
        (MASTER,),
        num_records=3,
        next_form_id=0xA09,
    ) + wrld_group(
        rnam,
        moved,
        worldspace_form_id=current_worldspace,
    )


def sibling_b_bytes() -> bytes:
    master_ref = lambda local_id: (MASTER_SLOT << 24) | local_id
    rnam = b"".join(
        (
            rnam_block(1, 0, [(master_ref(0x802), 1, 0)]),
            rnam_block(7, 0, [(master_ref(0x806), 7, 0)]),
            rnam_block(8, 0, [(master_ref(0x807), 8, 0)]),
        )
    )
    current_cell = lambda local_id: ((MASTER_SLOT + 1) << 24) | local_id
    deleted = (
        current_cell(0xA09),
        7,
        0,
        [(master_ref(0x806), 0x20)],
        8,
    )
    disabled = (
        current_cell(0xA0A),
        8,
        0,
        [(master_ref(0x807), 0x800)],
        9,
    )
    current_worldspace = (MASTER_SLOT << 24) | WORLDSPACE
    return tes4(
        (MASTER,),
        num_records=5,
        next_form_id=0xA0B,
    ) + wrld_group(
        rnam,
        exterior_cell_groups((deleted, disabled)),
        worldspace_form_id=current_worldspace,
    )


def parse_records(data: bytes) -> list[tuple[str, int, int, int]]:
    if not data.startswith(b"TES4"):
        raise ValueError("fixture does not begin with TES4")
    records: list[tuple[str, int, int, int]] = []

    def walk(begin: int, end: int) -> None:
        cursor = begin
        while cursor < end:
            if cursor + 24 > end:
                raise ValueError("fixture has truncated header")
            kind = data[cursor:cursor + 4].decode("ascii", errors="strict")
            size, flags, form_id = struct.unpack_from("<III", data, cursor + 4)
            item_end = cursor + size if kind == "GRUP" else cursor + 24 + size
            if item_end > end:
                raise ValueError("fixture record/group exceeds parent")
            if kind == "GRUP":
                if size < 24:
                    raise ValueError("fixture group is too short")
                walk(cursor + 24, item_end)
            else:
                records.append((kind, form_id, flags, cursor + 24))
            cursor = item_end
        if cursor != end:
            raise ValueError("fixture range did not end exactly")

    walk(0, len(data))
    if [item[0] for item in records].count("TES4") != 1:
        raise ValueError("fixture must contain exactly one TES4")
    if not any(
        item[0] == "WRLD" and (item[1] & 0x00FFFFFF) == WORLDSPACE
        for item in records
    ):
        raise ValueError("fixture has no allowlisted WRLD")
    return records


def parse_masters(data: bytes) -> list[str]:
    """Decode only TES4 MAST names to prove sibling relationships."""
    if not data.startswith(b"TES4"):
        raise ValueError("fixture does not begin with TES4")
    payload_size = struct.unpack_from("<I", data, 4)[0]
    payload = data[24 : 24 + payload_size]
    if len(payload) != payload_size:
        raise ValueError("fixture TES4 payload is truncated")
    masters: list[str] = []
    cursor = 0
    while cursor < len(payload):
        if cursor + 6 > len(payload):
            raise ValueError("fixture TES4 subrecord is truncated")
        kind = payload[cursor : cursor + 4]
        size = struct.unpack_from("<H", payload, cursor + 4)[0]
        end = cursor + 6 + size
        if end > len(payload):
            raise ValueError("fixture TES4 subrecord exceeds payload")
        if kind == b"MAST":
            value = payload[cursor + 6 : end]
            if not value or value[-1] != 0:
                raise ValueError("fixture MAST is not NUL terminated")
            masters.append(value[:-1].decode("ascii"))
        cursor = end
    return masters


def manifest(order: str) -> dict[str, object]:
    sibling_order = [SIBLING_A, SIBLING_B] if order == "a" else [SIBLING_B, SIBLING_A]
    # Skyrim AE 1.6.1170 keeps all five canonical full masters loaded before
    # the synthetic merge fixture.  Runtime FormIDs must therefore use
    # MergeMaster slot 5, not the old two-master diagnostic slot 2.
    runtime_order = [*BASE_MASTERS, MASTER, *sibling_order]
    runtime_indices = {
        name: index for index, name in enumerate(runtime_order)
    }
    return {
        "schema": SCHEMA,
        "case_id": f"fixture-order-{order}",
        # This is the raw override ID in MergeMaster's master slot zero.
        # Runtime encoding is derived separately from the complete load order.
        "worldspace_local_form_id": f"{WORLDSPACE:08X}",
        "load_order": [MASTER, *sibling_order],
        "runtime_load_order": runtime_order,
        "runtime_plugin_indices": runtime_indices,
        "runtime_worldspace_form_id": f"{(runtime_indices[MASTER] << 24) | WORLDSPACE:08X}",
        "reversed_sibling_order": order == "b",
        "cases": [
            "master-only-unique",
            "duplicate-within-and-across-definitions",
            "same-form-id-different-outer-grids",
            "outer-containing-mismatch",
            "moved-winning-refr",
            "deleted-winning-refr",
            "initially-disabled-winning-refr",
        ],
        "masters": {},
        "plugins": [],
        "resolved_reference_keys": {
            "master": [
                f"{MASTER.lower()}:000801",
                f"{MASTER.lower()}:000802",
                f"{MASTER.lower()}:000802",
                f"{MASTER.lower()}:000803",
                f"{MASTER.lower()}:000804",
                f"{MASTER.lower()}:000805",
                f"{MASTER.lower()}:000806",
                f"{MASTER.lower()}:000807",
            ],
            SIBLING_A: [f"{MASTER.lower()}:000802", f"{MASTER.lower()}:000803", f"{MASTER.lower()}:000805"],
            SIBLING_B: [f"{MASTER.lower()}:000802", f"{MASTER.lower()}:000806", f"{MASTER.lower()}:000807"],
        },
    }


def generate(output: Path, order: str, test_output: bool) -> None:
    if not test_output and "/runtime/private/" not in f"{output}/" and "/captures/private/" not in f"{output}/":
        raise ValueError("fixture output must be under runtime/private or captures/private")
    if order not in {"a", "b"}:
        raise ValueError("order must be a or b")
    output.mkdir(mode=0o700, parents=True, exist_ok=False)
    contents = {
        MASTER: master_bytes(),
        SIBLING_A: sibling_a_bytes(),
        SIBLING_B: sibling_b_bytes(),
    }
    if order == "b":
        contents = {MASTER: contents[MASTER], SIBLING_B: contents[SIBLING_B], SIBLING_A: contents[SIBLING_A]}
    manifest_value = manifest(order)
    for name, data in contents.items():
        parse_records(data)
        manifest_value["masters"][name] = parse_masters(data)
        path = output / name
        path.write_bytes(data)
        manifest_value["plugins"].append({
            "name": name,
            "sha256": hashlib.sha256(data).hexdigest(),
            "bytes": len(data),
            "records": len(parse_records(data)),
        })
    (output / "FixtureManifest.json").write_text(
        json.dumps(manifest_value, indent=2, sort_keys=True) + "\n",
        encoding="ascii",
    )


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--order", choices=("a", "b"), required=True)
    parser.add_argument("--test-output", action="store_true")
    args = parser.parse_args(argv)
    try:
        generate(args.output_dir, args.order, args.test_output)
    except (OSError, ValueError, struct.error) as error:
        print(f"fixture generation failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
