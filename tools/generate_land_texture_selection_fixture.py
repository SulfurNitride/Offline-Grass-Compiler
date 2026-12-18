#!/usr/bin/env python3
"""Generate the project-authored LAND texture-selection parser fixture.

This module is a prerequisite artifact generator for the public F-263
experiment contract.  It materializes the semantic manifest as one bounded,
uncompressed TES4 plugin, but it deliberately contains no expected engine
selection result and never launches a runtime.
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
    from land_texture_selection_experiment import ContractError, _validate_spec, load_spec
except ModuleNotFoundError:  # Loaded by an importlib-based test harness.
    _contract_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment",
        Path(__file__).with_name("land_texture_selection_experiment.py"),
    )
    if _contract_spec is None or _contract_spec.loader is None:
        raise RuntimeError("land texture experiment contract is unavailable")
    _contract_module = importlib.util.module_from_spec(_contract_spec)
    _contract_spec.loader.exec_module(_contract_module)
    ContractError = _contract_module.ContractError
    _validate_spec = _contract_module._validate_spec
    load_spec = _contract_module.load_spec


GENERATOR_SCHEMA = 1
GENERATOR_ID = "ogc-land-texture-selection-plugin-fixture-v1"
ARTIFACT_ID = "ogc-land-texture-selection-plugin-v1"
GENERATOR_EVENT = "land-texture-selection-plugin-fixture"
PLUGIN_NAME = "OgcLandTextureSelectionFixture.esp"
SEMANTIC_FIXTURE_SHA256 = "c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180"
ARTIFACT_SHA256 = "76e9b1ae63ec038c36a946349e434c2c679491d247ddb0386b32e67727852f97"
ARTIFACT_SIZE = 3432
MAX_ARTIFACT_BYTES = 1024 * 1024
MAX_OUTPUT_METADATA_BYTES = 32 * 1024

# F-263 names a semantic ``texture_reference`` discriminator, but does not
# establish which LAND field a native GetLandTexture implementation consults.
# The parser fixture therefore uses VTEX as a deliberately parser-only carrier
# for that field.  In particular, VTEX=0 alongside BTXT=K0 is not a native
# null-selection assertion; a future manifest revision must name any native
# field mapping explicitly after evidence exists.
NULL_REFERENCE_ENCODING = "parser-only-vtex-zero-with-present-btxt"
NULL_REFERENCE_NATIVE_STATUS = "unknown-manifest-field-mapping"

WORLDSPACE_ID = 0x000001
K0_ID = 0x000101
K1_ID = 0x000102
K2_ID = 0x000103
CASE_CELL_BASE = 0x200001
CASE_LAND_BASE = 0x100001
SUPPORT_CELL_BASE = 0x300001
SUPPORT_LAND_BASE = 0x310001


def _fourcc(value: str) -> bytes:
    if len(value) != 4 or not value.isascii():
        raise ContractError("fixture-fourcc-refused")
    return value.encode("ascii")


def _record(record_type: str, form_id: int, payload: bytes, flags: int = 0) -> bytes:
    if not 0 <= form_id <= 0xFFFFFF or len(payload) > 0xFFFFFFFF:
        raise ContractError("fixture-record-bounds-refused")
    # TES record headers are 24 bytes.  The final two words are the version
    # control fields and are deliberately zero in this project-owned fixture.
    return struct.pack(
        "<4sIIIII",
        _fourcc(record_type),
        len(payload),
        flags,
        form_id,
        0,
        0,
    ) + payload


def _group(label: int, group_type: int, children: bytes) -> bytes:
    if len(children) > 0xFFFFFFFF - 24:
        raise ContractError("fixture-group-bounds-refused")
    return struct.pack(
        "<4sI4sIII",
        _fourcc("GRUP"),
        24 + len(children),
        struct.pack("<I", label),
        group_type,
        0,
        0,
    ) + children


def _subrecord(record_type: str, payload: bytes) -> bytes:
    if len(payload) > 0xFFFF:
        raise ContractError("fixture-subrecord-bounds-refused")
    return struct.pack("<4sH", _fourcc(record_type), len(payload)) + payload


def _text(value: str) -> bytes:
    if not value.isascii() or "\x00" in value:
        raise ContractError("fixture-text-refused")
    return value.encode("ascii") + b"\x00"


def _ltex(form_id: int, label: str) -> bytes:
    payload = _subrecord("EDID", _text(f"OGC_{label}"))
    return _record("LTEX", form_id, payload)


def _cell(form_id: int, label: str, coordinates: tuple[int, int]) -> bytes:
    payload = b"".join(
        (
            _subrecord("EDID", _text(f"OGC_{label}")),
            _subrecord("DATA", struct.pack("<H", 0)),
            _subrecord("XCLC", struct.pack("<ii", *coordinates)),
        )
    )
    return _record("CELL", form_id, payload)


def _texture_payload(form_id: int, quadrant: int, layer: int) -> bytes:
    if not 0 <= quadrant <= 3 or not 0 <= layer <= 0xFFFF:
        raise ContractError("fixture-layer-domain-refused")
    # LAND BTXT/ATXT has a FormID, one quadrant byte, one reserved byte, and
    # one uint16 layer number.
    return struct.pack("<IBxH", form_id, quadrant, layer)


def _alpha_payload(entries: list[tuple[int, float]]) -> bytes:
    output = bytearray()
    for position, opacity in entries:
        if not 0 <= position < 289 or not 0.0 <= opacity <= 1.0:
            raise ContractError("fixture-alpha-domain-refused")
        output += struct.pack("<Hxxf", position, opacity)
    return bytes(output)


def _alpha_entries(profile: str, label: str) -> list[tuple[int, float]]:
    if profile == "zero":
        return []
    if profile == "full":
        return [(0, 1.0)]
    if profile == "single-vertex":
        return {
            "K1": [(0, 1.0)],
            "K2": [(288, 0.5)],
        }.get(label, [])
    if profile == "equal-layer":
        return [(144, 0.5)]
    if profile == "boundary":
        return {
            "K1": [(0, 0.25), (1, 0.5), (16, 0.75)],
            "K2": [(17, 0.25), (18, 0.5), (288, 0.75)],
        }.get(label, [])
    raise ContractError("fixture-alpha-profile-refused")


def _land(case: dict[str, Any], land_id: int) -> bytes:
    fixture = case["fixture"]
    order = fixture["serialized_order"]
    base_form_id = K0_ID if fixture["base_reference"] == "present" else 0
    texture_form_ids = [
        {"K0": K0_ID, "K1": K1_ID, "K2": K2_ID}[label]
        for label in order
    ]

    declarations: list[bytes] = []
    for label in order:
        if label == "K0":
            declarations.append(_subrecord("BTXT", _texture_payload(base_form_id, 0, 0)))
            continue
        form_id = {"K1": K1_ID, "K2": K2_ID}[label]
        quadrant = 0 if fixture["alpha_profile"] == "equal-layer" else (1 if label == "K2" else 0)
        layer = 0 if fixture["alpha_profile"] == "equal-layer" else (1 if label == "K2" else 0)
        declarations.append(_subrecord("ATXT", _texture_payload(form_id, quadrant, layer)))
        entries = _alpha_entries(fixture["alpha_profile"], label)
        declarations.append(_subrecord("VTXT", _alpha_payload(entries)))
        if fixture["duplicate_vertices"] and label == "K1":
            declarations.append(_subrecord("VTXT", _alpha_payload([(0, 0.5)])))

    if fixture["duplicate_records"]:
        declarations = declarations + list(declarations)

    payload = _subrecord("DATA", struct.pack("<I", 0x1C)) + b"".join(declarations)
    if fixture["texture_reference"] == "present":
        texture_payload = b"".join(struct.pack("<I", value) for value in texture_form_ids)
    else:
        # A null FormID is represented as a literal zero, not by dropping the
        # subrecord.  This keeps null and absent/missing LAND distinguishable
        # to both raw and decoded parser views.
        texture_payload = struct.pack("<I", 0)
    payload += _subrecord("VTEX", texture_payload)
    return _record("LAND", land_id, payload)


def _worldspace() -> bytes:
    payload = b"".join(
        (
            _subrecord("EDID", _text("OGC_LandTextureFixtureWorld")),
            _subrecord("DNAM", struct.pack("<ff", 0.0, 0.0)),
        )
    )
    return _record("WRLD", WORLDSPACE_ID, payload)


class FixtureArtifact:
    def __init__(self, payload: bytes, metadata: dict[str, Any]) -> None:
        self.bytes = payload
        self.metadata = metadata


def _case_coordinates(case: dict[str, Any]) -> tuple[int, int]:
    # Coordinates are the manifest's world-space cell owner for the center
    # request point.  Duplicate coordinates are intentional: each case is a
    # separate synthetic definition, and no native merge/override conclusion
    # is claimed by this parser fixture.
    point = case["request"]["points"][0]
    return int(float(point["x"]) // 4096), int(float(point["y"]) // 4096)


def build_fixture(spec: dict[str, Any] | None = None) -> FixtureArtifact:
    if spec is None:
        spec, semantic_digest = load_spec()
    else:
        spec = _validate_spec(spec)
        semantic_digest = spec.get("fixture_sha256")
        if not isinstance(semantic_digest, str):
            raise ContractError("fixture-spec-digest-refused")

    if semantic_digest != SEMANTIC_FIXTURE_SHA256:
        raise ContractError("fixture-spec-digest-refused")
    if len(spec.get("cases", [])) != 13 or len(spec.get("synthetic_records", [])) != 3:
        raise ContractError("fixture-spec-shape-refused")

    tes4 = _record(
        "TES4",
        0,
        b"".join(
            (
                _subrecord("HEDR", struct.pack("<fII", 1.7, 0, 0)),
                _subrecord("CNAM", _text("Offline Grass Compiler")),
            )
        ),
    )
    ltex = b"".join(
        _ltex(int(record["project_local_id"], 16), record["label"])
        for record in spec["synthetic_records"]
    )

    case_cells: list[bytes] = []
    case_lands = 0
    mapping: list[dict[str, Any]] = []
    for index, case in enumerate(spec["cases"]):
        cell_id = CASE_CELL_BASE + index
        land_id = CASE_LAND_BASE + index
        coordinates = _case_coordinates(case)
        children = _cell(cell_id, f"Case_{case['case_id']}", coordinates)
        land_id_value: int | None = None
        if case["fixture"]["land"] == "present":
            children += _land(case, land_id)
            land_id_value = land_id
            case_lands += 1
        case_cells.append(_group(cell_id, 6, children))
        mapping.append(
            {
                "case_id": case["case_id"],
                "cell_form_id": f"0x{cell_id:06X}",
                "land_form_id": None if land_id_value is None else f"0x{land_id_value:06X}",
                "coordinates": {"x": coordinates[0], "y": coordinates[1]},
                "land": case["fixture"]["land"],
            }
        )

        if case["case_id"] == "adjacent-cell-boundary":
            for support_index, support_coord in enumerate(((0, 0), (1, -1))):
                support_cell_id = SUPPORT_CELL_BASE + support_index
                support_land_id = SUPPORT_LAND_BASE + support_index
                case_cells.append(
                    _group(
                        support_cell_id,
                        6,
                        _cell(
                            support_cell_id,
                            f"Support_adjacent_{support_index}",
                            support_coord,
                        )
                        + _land(case, support_land_id),
                    )
                )

    world_group = _group(
        WORLDSPACE_ID,
        1,
        _worldspace() + b"".join(case_cells),
    )
    artifact = tes4 + ltex + world_group
    if len(artifact) > MAX_ARTIFACT_BYTES:
        raise ContractError("fixture-artifact-size-refused")

    digest = hashlib.sha256(artifact).hexdigest()
    if len(artifact) != ARTIFACT_SIZE or digest != ARTIFACT_SHA256:
        raise ContractError("fixture-artifact-identity-refused")
    metadata: dict[str, Any] = {
        "schema": GENERATOR_SCHEMA,
        "event": GENERATOR_EVENT,
        "generator_id": GENERATOR_ID,
        "artifact_id": ARTIFACT_ID,
        "plugin_name": PLUGIN_NAME,
        "semantic_fixture_sha256": semantic_digest,
        "artifact_sha256": digest,
        "artifact_size": len(artifact),
        "case_count": len(spec["cases"]),
        "worldspace_count": 1,
        "texture_record_count": 3,
        "case_cell_count": len(spec["cases"]),
        "support_cell_count": 2,
        "support_cells": [
            {
                "cell_form_id": f"0x{SUPPORT_CELL_BASE:06X}",
                "land_form_id": f"0x{SUPPORT_LAND_BASE:06X}",
                "coordinates": {"x": 0, "y": 0},
            },
            {
                "cell_form_id": f"0x{SUPPORT_CELL_BASE + 1:06X}",
                "land_form_id": f"0x{SUPPORT_LAND_BASE + 1:06X}",
                "coordinates": {"x": 1, "y": -1},
            },
        ],
        "land_record_count": case_lands + 2,
        "missing_land_case_count": sum(
            case["fixture"]["land"] == "missing" for case in spec["cases"]
        ),
        "mapping": mapping,
        "semantic_boundaries": {
            "texture_reference_encoding": NULL_REFERENCE_ENCODING,
            "texture_reference_native_status": NULL_REFERENCE_NATIVE_STATUS,
            "texture_reference_get_land_texture_claim": False,
            "manifest_revision_required_for_native_mapping": True,
        },
        "native_execution": False,
        "expected_engine_selection_embedded": False,
    }
    encoded = json.dumps(metadata, sort_keys=True, separators=(",", ":")).encode("ascii")
    if len(encoded) > MAX_OUTPUT_METADATA_BYTES:
        raise ContractError("fixture-metadata-size-refused")
    return FixtureArtifact(artifact, metadata)


def _write_output(path: Path, payload: bytes) -> None:
    fd = parent_fd = -1
    created = False
    complete = False
    created_identity: tuple[int, int] | None = None
    try:
        if not path.is_absolute():
            raise ContractError("fixture-output-path-refused")
        if len(payload) > MAX_ARTIFACT_BYTES:
            raise ContractError("fixture-output-size-refused")
        parent = path.parent.resolve(strict=True)
        parent_entry = path.parent.lstat()
        if stat.S_ISLNK(parent_entry.st_mode):
            raise ContractError("fixture-output-parent-refused")
        info = parent.stat()
        if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
            raise ContractError("fixture-output-parent-refused")
        parent_fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        fd = os.open(
            path.name,
            os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            0o600,
            dir_fd=parent_fd,
        )
        created = True
        created_stat = os.fstat(fd)
        created_identity = (created_stat.st_dev, created_stat.st_ino)
        view = memoryview(payload)
        while view:
            written = os.write(fd, view)
            if written <= 0:
                raise ContractError("fixture-output-write-refused")
            view = view[written:]
        os.fsync(fd)
        complete = True
    except OSError as error:
        raise ContractError("fixture-output-write-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if created and not complete and parent_fd >= 0 and created_identity is not None:
            try:
                entry = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
                if stat.S_ISREG(entry.st_mode) and (
                    entry.st_dev, entry.st_ino
                ) == created_identity:
                    # A failed write can only remove the regular file created
                    # by this invocation; an external replacement is left.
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
        print("land texture fixture refused: bounded-generation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
