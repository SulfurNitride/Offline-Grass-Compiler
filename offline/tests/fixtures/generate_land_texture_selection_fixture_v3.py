#!/usr/bin/env python3
"""Generate the bounded project-authored v3 LAND staging candidate.

The output is an uncompressed synthetic TES4 plugin.  It is shaped according
to the held xEdit/Mutagen format evidence and the repository parser, but it is
not asserted to be accepted by Skyrim and contains no expected engine result.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import stat
import struct
import sys
from typing import Any


try:
    import land_texture_selection_experiment_v3 as contract
except ModuleNotFoundError:  # Loaded by importlib-based test harnesses.
    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v3",
        Path(__file__).with_name("land_texture_selection_experiment_v3.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("v3 land texture contract is unavailable")
    contract = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(contract)


ContractError = contract.ContractError
GENERATOR_ID = contract.GENERATOR_ID
ARTIFACT_ID = contract.ARTIFACT_ID
PLUGIN_NAME = contract.PLUGIN_NAME
MAX_ARTIFACT_BYTES = 1024 * 1024
MAX_OUTPUT_METADATA_BYTES = 64 * 1024
WORLDSPACE_ID = 0x000800
CASE_LAND_BASE = 0x500000
NEIGHBOR_LAND_BASE = 0x510000
CELL_SIZE = 4096
LAND_VERTEX_COUNT = 33 * 33


def _fourcc(value: str) -> bytes:
    if len(value) != 4 or not value.isascii():
        raise ContractError("fixture-fourcc-refused")
    return value.encode("ascii")


def _record(record_type: str, form_id: int, payload: bytes, flags: int = 0) -> bytes:
    if not 0 <= form_id <= 0xFFFFFF or len(payload) > 0xFFFFFFFF:
        raise ContractError("fixture-record-bounds-refused")
    return struct.pack(
        "<4sIIIII", _fourcc(record_type), len(payload), flags, form_id, 0, 0
    ) + payload


def _group(label: int, group_type: int, children: bytes) -> bytes:
    if not 0 <= label <= 0xFFFFFFFF or len(children) > 0xFFFFFFFF - 24:
        raise ContractError("fixture-group-bounds-refused")
    return struct.pack(
        "<4sI4sIII", _fourcc("GRUP"), 24 + len(children), struct.pack("<I", label), group_type, 0, 0
    ) + children


def _subrecord(record_type: str, payload: bytes) -> bytes:
    if len(payload) > 0xFFFF:
        raise ContractError("fixture-subrecord-bounds-refused")
    return struct.pack("<4sH", _fourcc(record_type), len(payload)) + payload


def _text(value: str) -> bytes:
    if not value.isascii() or "\x00" in value:
        raise ContractError("fixture-text-refused")
    return value.encode("ascii") + b"\x00"


def _grid_group_label(x: int, y: int) -> int:
    if not -0x8000 <= x <= 0x7FFF or not -0x8000 <= y <= 0x7FFF:
        raise ContractError("fixture-grid-coordinate-refused")
    return ((y & 0xFFFF) << 16) | (x & 0xFFFF)


def _texture_form_ids(spec: dict[str, Any]) -> dict[str, int]:
    return {
        record["label"]: int(record["project_local_id"][2:], 16)
        for record in spec["synthetic_records"]
    }


def _ltex(form_id: int, label: str) -> bytes:
    return _record("LTEX", form_id, _subrecord("EDID", _text(f"OGC_V3_{label}")))


def _cell(form_id: int, label: str, coordinates: dict[str, int]) -> bytes:
    payload = b"".join(
        (
            _subrecord("EDID", _text(f"OGC_V3_{label}")),
            _subrecord("DATA", struct.pack("<H", 0)),
            _subrecord("XCLC", struct.pack("<iiI", coordinates["x"], coordinates["y"], 0)),
        )
    )
    return _record("CELL", form_id, payload)


def _texture_header(form_id: int | None, quadrant: int, layer: int) -> bytes:
    if form_id is not None and not 0 <= form_id <= 0xFFFFFF:
        raise ContractError("fixture-texture-reference-refused")
    if not 0 <= quadrant <= 3 or not 0 <= layer <= 0xFFFF:
        raise ContractError("fixture-layer-domain-refused")
    return struct.pack("<IBxH", form_id or 0, quadrant, layer)


def _vtxt(entries: list[dict[str, Any]]) -> bytes:
    payload = bytearray()
    for entry in entries:
        position = int(entry["position"])
        opacity = float(entry["opacity"])
        if not 0 <= position <= 288 or not 0.0 <= opacity <= 1.0:
            raise ContractError("fixture-alpha-domain-refused")
        payload += struct.pack("<Hxxf", position, opacity)
    return bytes(payload)


def _flat_geometry() -> bytes:
    # Mutagen's pinned Landscape schema gives VNML/VCLR fixed 33x33 triples
    # and VHGT as float offset + 33x33 signed deltas + three unknown bytes.
    # VNML stores signed int8 components. Project findings F-043/F-044 and
    # the parser test use the flat up normal [0, 0, 127], not the
    # unsigned-looking [128, 128, 255].
    normals = bytes((0x00, 0x00, 0x7F)) * LAND_VERTEX_COUNT
    heights = struct.pack("<f", 0.0) + bytes(LAND_VERTEX_COUNT) + bytes(3)
    colors = bytes((0xFF, 0xFF, 0xFF)) * LAND_VERTEX_COUNT
    return (
        _subrecord("VNML", normals)
        + _subrecord("VHGT", heights)
        + _subrecord("VCLR", colors)
    )


def _land(
    land: dict[str, Any],
    texture_ids: dict[str, int],
    land_id: int,
) -> bytes:
    if land["presence"] != "present":
        raise ContractError("fixture-missing-land-serialization-refused")
    declarations: list[bytes] = [_subrecord("DATA", struct.pack("<I", 0x1C)), _flat_geometry()]
    for declaration in land["declarations"]:
        kind = declaration["kind"]
        if kind in ("BTXT", "ATXT"):
            texture = declaration["texture"]
            declarations.append(
                _subrecord(
                    kind,
                    _texture_header(
                        None if texture is None else texture_ids[texture],
                        declaration["quadrant"],
                        declaration["layer"],
                    ),
                )
            )
        else:
            declarations.append(_subrecord("VTXT", _vtxt(declaration["entries"])))
    return _record("LAND", land_id, b"".join(declarations))


def _worldspace(spec: dict[str, Any]) -> bytes:
    return _record(
        "WRLD",
        WORLDSPACE_ID,
        b"".join(
            (
                _subrecord("EDID", _text(spec["worldspace"]["edid"])),
                _subrecord("DNAM", struct.pack("<ff", 0.0, 0.0)),
                _subrecord("DATA", b"\x00"),
            )
        ),
    )


def _cell_node(
    cell_form_id: int,
    label: str,
    coordinates: dict[str, int],
    land: dict[str, Any],
    texture_ids: dict[str, int],
    land_id: int,
) -> bytes:
    cell = _cell(cell_form_id, label, coordinates)
    child = b""
    if land["presence"] == "present":
        child = _land(land, texture_ids, land_id)
    return cell + _group(cell_form_id, 6, child)


def _world_children(
    spec: dict[str, Any],
    texture_ids: dict[str, int],
) -> tuple[bytes, dict[str, Any]]:
    cells: list[tuple[int, str, dict[str, int], dict[str, Any], int]] = []
    mappings: list[dict[str, Any]] = []
    for index, case in enumerate(spec["cases"]):
        cell_id = int(case["cell"]["form_id"][2:], 16)
        land_id = CASE_LAND_BASE + index
        coordinates = case["cell"]["coordinates"]
        cells.append((cell_id, case["case_id"], coordinates, case["land"], land_id))
        mappings.append(
            {
                "case_id": case["case_id"],
                "cell_form_id": case["cell"]["form_id"],
                "land_form_id": case["land"]["form_id"],
                "coordinates": coordinates,
                "translation_world_units": {
                    "x": coordinates["x"] * CELL_SIZE,
                    "y": coordinates["y"] * CELL_SIZE,
                },
                "local_points": case["request"]["local_points"],
                "query_points": case["request"]["points"],
                "land": case["land"]["presence"],
            }
        )
        for neighbor in case["neighbors"]:
            neighbor_cell_id = int(neighbor["cell_form_id"][2:], 16)
            neighbor_land_id = int(neighbor["land"]["form_id"][2:], 16)
            cells.append(
                (
                    neighbor_cell_id,
                    f"Neighbor_{case['case_id']}",
                    neighbor["coordinates"],
                    neighbor["land"],
                    neighbor_land_id,
                )
            )
    blocks: dict[tuple[int, int], dict[tuple[int, int], list[bytes]]] = {}
    for cell_id, label, coordinates, land, land_id in cells:
        x, y = coordinates["x"], coordinates["y"]
        block_key = (x // 32, y // 32)
        sub_block_key = (x // 8, y // 8)
        blocks.setdefault(block_key, {}).setdefault(sub_block_key, []).append(
            _cell_node(cell_id, label, coordinates, land, texture_ids, land_id)
        )
    block_bytes: list[bytes] = []
    block_count = sub_block_count = 0
    for (block_x, block_y), sub_blocks in sorted(blocks.items()):
        sub_bytes: list[bytes] = []
        block_count += 1
        for (sub_x, sub_y), nodes in sorted(sub_blocks.items()):
            sub_block_count += 1
            sub_bytes.append(
                _group(_grid_group_label(sub_x, sub_y), 5, b"".join(nodes))
            )
        block_bytes.append(_group(_grid_group_label(block_x, block_y), 4, b"".join(sub_bytes)))
    return (
        _group(WORLDSPACE_ID, 1, b"".join(block_bytes)),
        {
            "block_group_count": block_count,
            "subblock_group_count": sub_block_count,
            "cell_group_count": len(cells),
            "mapping": mappings,
        },
    )


def build_payload(spec: dict[str, Any] | None = None) -> tuple[bytes, dict[str, Any]]:
    if spec is None:
        spec, _ = contract.load_spec()
    else:
        spec = contract._validate_spec(spec)
    texture_ids = _texture_form_ids(spec)
    case_count = len(spec["cases"])
    support_count = sum(len(case["neighbors"]) for case in spec["cases"])
    present_cases = sum(case["land"]["presence"] == "present" for case in spec["cases"])
    world_children, world_counts = _world_children(spec, texture_ids)
    # HEDR counts every non-TES4 record, including both CELL and LAND for
    # each explicitly declared support neighbor.
    record_count = 3 + 1 + case_count + present_cases + 2 * support_count
    tes4 = _record(
        "TES4",
        0,
        _subrecord("HEDR", struct.pack("<fII", 1.71, record_count, 0x600001))
        + _subrecord("CNAM", _text("Offline Grass Compiler v3")),
    )
    ltex_group = _group(
        int.from_bytes(_fourcc("LTEX"), "little"),
        0,
        b"".join(
            _ltex(int(record["project_local_id"][2:], 16), record["label"])
            for record in spec["synthetic_records"]
        ),
    )
    world_group = _group(
        int.from_bytes(_fourcc("WRLD"), "little"),
        0,
        _worldspace(spec) + world_children,
    )
    artifact = tes4 + ltex_group + world_group
    if len(artifact) > MAX_ARTIFACT_BYTES:
        raise ContractError("fixture-artifact-size-refused")
    metadata = {
        "schema": contract.SCHEMA,
        "event": "land-texture-selection-plugin-fixture-v3",
        "generator_id": GENERATOR_ID,
        "artifact_id": ARTIFACT_ID,
        "plugin_name": PLUGIN_NAME,
        "semantic_fixture_sha256": spec["fixture_sha256"],
        "artifact_sha256": hashlib.sha256(artifact).hexdigest(),
        "artifact_size": len(artifact),
        "record_count": record_count,
        "case_count": case_count,
        "worldspace_count": 1,
        "texture_record_count": 3,
        "case_cell_count": case_count,
        "neighbor_cell_count": support_count,
        "land_record_count": present_cases + support_count,
        "missing_land_case_count": case_count - present_cases,
        "top_level_record_group_count": 2,
        **world_counts,
        "mapping": world_counts["mapping"],
        "native_validity": "unknown",
        "native_execution": False,
        "staging_candidate": True,
        "expected_engine_selection_embedded": False,
        "selection_semantics_claimed": False,
    }
    encoded = json.dumps(metadata, sort_keys=True, separators=(",", ":")).encode("ascii")
    if len(encoded) > MAX_OUTPUT_METADATA_BYTES:
        raise ContractError("fixture-metadata-size-refused")
    return artifact, metadata


class FixtureArtifact:
    def __init__(self, payload: bytes, metadata: dict[str, Any]) -> None:
        self.bytes = payload
        self.metadata = metadata


def build_fixture(spec: dict[str, Any] | None = None) -> FixtureArtifact:
    if spec is None:
        spec, _ = contract.load_spec()
    else:
        spec = contract._validate_spec(spec)
    artifact, metadata = build_payload(spec)
    binding = spec["artifact_binding"]
    if len(artifact) != binding["artifact_size"] or metadata["artifact_sha256"] != binding["artifact_sha256"]:
        raise ContractError("fixture-artifact-identity-refused")
    return FixtureArtifact(artifact, metadata)


def _write_output(path: Path, payload: bytes) -> None:
    fd = parent_fd = -1
    created = False
    complete = False
    identity: tuple[int, int] | None = None
    try:
        if not path.is_absolute() or len(payload) > MAX_ARTIFACT_BYTES:
            raise ContractError("fixture-output-path-or-size-refused")
        parent = path.parent.resolve(strict=True)
        if stat.S_ISLNK(path.parent.lstat().st_mode):
            raise ContractError("fixture-output-parent-refused")
        info = parent.stat()
        if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
            raise ContractError("fixture-output-parent-refused")
        parent_fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        fd = os.open(path.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), 0o600, dir_fd=parent_fd)
        created = True
        item = os.fstat(fd)
        identity = (item.st_dev, item.st_ino)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise ContractError("fixture-output-write-refused")
            view = view[count:]
        os.fsync(fd)
        complete = True
    except OSError as error:
        raise ContractError("fixture-output-write-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if created and not complete and parent_fd >= 0 and identity is not None:
            try:
                item = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
                if stat.S_ISREG(item.st_mode) and (item.st_dev, item.st_ino) == identity:
                    os.unlink(path.name, dir_fd=parent_fd)
            except OSError:
                pass
        if parent_fd >= 0:
            os.close(parent_fd)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args(argv)
    try:
        artifact = build_fixture()
        if args.output is not None:
            _write_output(args.output, artifact.bytes)
        print(json.dumps(artifact.metadata, sort_keys=True, separators=(",", ":")))
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, MemoryError, OverflowError):
        print("land texture v3 fixture refused: bounded-generation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())


