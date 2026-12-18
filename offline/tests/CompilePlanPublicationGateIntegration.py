#!/usr/bin/env python3
"""Exercise generation preflight gates with a project-authored TES4 fixture."""

from __future__ import annotations

import argparse
from collections import Counter
import json
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import zlib


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def record_payload_bounds(data: bytes, tag: bytes, form_id: int) -> tuple[int, int]:
    matches: list[tuple[int, int]] = []
    for offset in range(len(data) - 24):
        if data[offset : offset + 4] != tag:
            continue
        if struct.unpack_from("<I", data, offset + 12)[0] != form_id:
            continue
        size = struct.unpack_from("<I", data, offset + 4)[0]
        end = offset + 24 + size
        if 0 < size <= 1024 * 1024 and end <= len(data):
            matches.append((offset + 24, end))
    require(len(matches) == 1, f"expected one {tag!r} record {form_id:06X}")
    return matches[0]


def subrecord_offset(data: bytes, bounds: tuple[int, int], tag: bytes) -> int:
    position, end = bounds
    matches: list[int] = []
    while position < end:
        require(position + 6 <= end, "truncated fixture subrecord header")
        length = struct.unpack_from("<H", data, position + 4)[0]
        next_position = position + 6 + length
        require(next_position <= end, "truncated fixture subrecord payload")
        if data[position : position + 4] == tag:
            matches.append(position)
        position = next_position
    require(position == end, "fixture subrecords do not fill record")
    require(len(matches) == 1, f"expected one {tag!r} subrecord")
    return matches[0]


def missing_ltex_plugin(baseline: bytes) -> bytes:
    data = bytearray(baseline)
    land = record_payload_bounds(data, b"LAND", 0x500000)
    btxt = subrecord_offset(data, land, b"BTXT")
    require(struct.unpack_from("<H", data, btxt + 4)[0] == 8, "BTXT size")
    require(struct.unpack_from("<I", data, btxt + 6)[0] == 0x801, "BTXT source")
    struct.pack_into("<I", data, btxt + 6, 0x00FF00)
    return bytes(data)


def missing_worldspace_data_plugin(baseline: bytes) -> bytes:
    data = bytearray(baseline)
    worldspace = record_payload_bounds(data, b"WRLD", 0x800)
    flags = subrecord_offset(data, worldspace, b"DATA")
    require(struct.unpack_from("<H", data, flags + 4)[0] == 1, "WRLD DATA size")
    require(data[flags + 6] == 0, "WRLD DATA baseline")
    data[flags : flags + 4] = b"XATA"
    return bytes(data)


def grass_model_nif() -> bytes:
    """Mirror the bounded NiNode/BSTriShape geometry fixture used by core tests."""
    no_reference = 0xFFFFFFFF
    root = (
        struct.pack("<II", 0, 0)
        + struct.pack("<I", no_reference)
        + bytes(56)
        + struct.pack("<III", no_reference, 1, 1)
        + struct.pack("<I", 0)
    )
    triangles, vertices = 54, 47
    geometry_bytes = vertices * 16 + triangles * 6
    shape = (
        struct.pack("<II", no_reference, 0)
        + struct.pack("<I", no_reference)
        + bytes(56)
        + struct.pack("<I", no_reference)
        + bytes(16)
        + struct.pack("<III", no_reference, no_reference, no_reference)
        + struct.pack("<QHHI", (1 << 44) | 4, triangles, vertices, geometry_bytes)
        + bytes(geometry_bytes)
        + struct.pack("<I", 0)
    )

    def sized_text(value: bytes) -> bytes:
        return struct.pack("<I", len(value)) + value

    return (
        b"Gamebryo File Format, Version 20.2.0.7\n"
        + struct.pack("<IBIII", 0x14020007, 1, 12, 2, 100)
        + bytes((1, 0, 1, 0, 1, 0))
        + struct.pack("<H", 2)
        + sized_text(b"NiNode")
        + sized_text(b"BSTriShape")
        + struct.pack("<HHII", 0, 1, len(root), len(shape))
        + struct.pack("<II", 1, 10)
        + sized_text(b"Scene Root")
        + struct.pack("<I", 0)
        + root
        + shape
        + struct.pack("<II", 1, 0)
    )


def nonempty_worldspace_plugin(
    fixture: object,
    flags: int,
    editor_id: bytes = b"OGCPolicyWorld",
    coordinates: tuple[int, int] = (0, 0),
) -> bytes:
    """Build one GRAS/LTEX/WRLD/CELL/LAND path with explicit WRLD DATA."""
    subrecord = fixture._subrecord
    record = fixture._record
    group = fixture._group

    header = record(
        "TES4",
        0,
        subrecord("HEDR", struct.pack("<fII", 1.71, 5, 0x600001))
        + subrecord("CNAM", b"OGC synthetic policy\x00"),
    )
    grass_data = bytearray(32)
    grass_data[:3] = bytes((100, 0, 90))
    struct.pack_into("<Iffff", grass_data, 8, 0, 32.0, 0.25, 0.1, 60.0)
    grass_data[28] = 6
    grass = record(
        "GRAS",
        0x900,
        subrecord("EDID", b"OGCPolicyGrass\x00")
        + subrecord("MODL", b"Grass\\Policy.nif\x00")
        + subrecord("OBND", struct.pack("<hhhhhh", -20, -30, -4, 20, 30, 96))
        + subrecord("DATA", grass_data),
    )
    texture = record(
        "LTEX",
        0x801,
        subrecord("EDID", b"OGCPolicyTexture\x00")
        + subrecord("GNAM", struct.pack("<I", 0x900)),
    )
    worldspace = record(
        "WRLD",
        0x800,
        subrecord("EDID", editor_id + b"\x00")
        + subrecord("DNAM", struct.pack("<ff", 0.0, 0.0))
        + subrecord("DATA", bytes((flags,))),
    )
    cell = fixture._cell(
        0xA00, "Policy", {"x": coordinates[0], "y": coordinates[1]}
    )
    land = record(
        "LAND",
        0xB00,
        subrecord("DATA", struct.pack("<I", 0x1C))
        + fixture._flat_geometry()
        + subrecord("BTXT", fixture._texture_header(0x801, 0, 0)),
    )
    world_children = group(0x800, 1, group(0, 4, group(0, 5, cell + group(0xA00, 6, land))))
    return (
        header
        + group(int.from_bytes(b"GRAS", "little"), 0, grass)
        + group(int.from_bytes(b"LTEX", "little"), 0, texture)
        + group(int.from_bytes(b"WRLD", "little"), 0, worldspace + world_children)
    )


def land_supplier_plugins(
    fixture: object, *, same_form_key: bool = False, override_both: bool = False
) -> tuple[tuple[str, bytes], ...]:
    """Retain two LAND identities under one CELL without selecting a supplier."""
    subrecord, record, group = fixture._subrecord, fixture._record, fixture._group

    def header(master: bool, record_count: int) -> bytes:
        payload = subrecord("HEDR", struct.pack("<fII", 1.71, record_count, 0xD00))
        if not master:
            payload += subrecord("MAST", b"SupplierBase.esm\x00")
            payload += subrecord("DATA", bytes(8))
        return record("TES4", 0, payload, flags=1 if master else 0)

    def cell(x: int, flags: int) -> bytes:
        return record(
            "CELL",
            0xA00,
            subrecord("EDID", b"SupplierCell\x00")
            + subrecord("DATA", struct.pack("<H", 0))
            + subrecord("XCLC", struct.pack("<iiI", x, 5, 0)),
            flags=flags,
        )

    def land(form_id: int, flags: int) -> bytes:
        payload = subrecord("DATA", struct.pack("<I", 0x1C)) + fixture._flat_geometry()
        if flags & 0x40000:
            payload = struct.pack("<I", len(payload)) + zlib.compress(payload)
        return record(
            "LAND",
            form_id,
            payload,
            flags=flags,
        )

    def world_group(worldspace: bytes, cell_record: bytes, lands: bytes) -> bytes:
        children = cell_record + group(0xA00, 6, group(0xA00, 9, lands))
        return group(
            int.from_bytes(b"WRLD", "little"),
            0,
            worldspace + group(0x800, 1, group(0, 4, group(0, 5, children))),
        )

    worldspace = record(
        "WRLD",
        0x800,
        subrecord("EDID", b"SupplierWorld\x00")
        + subrecord("DNAM", struct.pack("<ff", 0.0, 0.0))
        + subrecord("DATA", b"\x00"),
    )
    baseline = header(True, 3) + world_group(
        worldspace, cell(0, 0x400), land(0xC00, 0)
    )
    # Both raw LAND IDs resolve to SupplierBase.esm, even when first supplied
    # by the override. FormKey order is intentionally opposite plugin order.
    lands = land(0xC00 if same_form_key else 0xB00, 0x40000)
    if override_both:
        # The first-seen C00 job now comes from record 3, after the new B00
        # record 2. Diagnostic serialization must not copy that job order.
        lands += land(0xC00, 0)
    override = header(False, 3 if override_both else 2) + world_group(
        b"", cell(4, 0x800), lands
    )
    return (("SupplierBase.esm", baseline), ("SupplierOverride.esp", override))


def run_case(
    compiler: Path,
    root: Path,
    name: str,
    plugin_bytes: bytes | tuple[tuple[str, bytes], ...],
    options: tuple[str, ...],
    model_nif: bytes | None = None,
    *,
    generate_grass: bool = True,
) -> tuple[int, list[dict[str, object]], Path]:
    case = root / name
    case.mkdir()
    plugin_inputs = (
        (("PolicyFixture.esp", plugin_bytes),)
        if isinstance(plugin_bytes, bytes)
        else plugin_bytes
    )
    plugins = []
    for plugin_name, data in plugin_inputs:
        plugin = case / plugin_name
        plugin.write_bytes(data)
        plugins.append(str(plugin))
    assets = case / "assets"
    assets.mkdir()
    if model_nif is not None:
        model_path = assets / "meshes" / "grass" / "policy.nif"
        model_path.parent.mkdir(parents=True)
        model_path.write_bytes(model_nif)
    grass = case / "Grass"
    command = [
        str(compiler),
        *(["--generate-grass", str(grass)] if generate_grass else []),
        *options,
        *(["--asset-source", f"loose={assets}"] if generate_grass else []),
        *plugins,
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    require(not result.stderr, f"{name}: unexpected stderr: {result.stderr}")
    rows = [json.loads(line) for line in result.stdout.splitlines()]
    require(rows and all(isinstance(row, dict) for row in rows), f"{name}: NDJSON")
    return result.returncode, rows, grass


def events(rows: list[dict[str, object]], event: str) -> list[dict[str, object]]:
    return [row for row in rows if row.get("event") == event]


def check_land_supplier_conflicts(compiler: Path, root: Path, fixture: object) -> None:
    plugins = land_supplier_plugins(fixture)

    def provenance(
        plugin_inputs: tuple[tuple[str, bytes], ...],
        plugin_index: int,
        record_index: int,
        tag: bytes,
        form_id: int,
    ) -> dict[str, object]:
        name, data = plugin_inputs[plugin_index]
        start, end = record_payload_bounds(data, tag, form_id)
        return {
            "raw_form_id": form_id,
            "source_plugin": name.lower(),
            "source_plugin_index": plugin_index,
            "record_index": record_index,
            "record_header_offset": start - 24,
            "payload_offset": start,
            "payload_size": end - start,
            "header_flags": struct.unpack_from("<I", data, start - 16)[0],
        }

    def candidate(
        plugin_inputs: tuple[tuple[str, bytes], ...],
        plugin_index: int,
        record_index: int,
        form_id: int,
    ) -> dict[str, object]:
        return {
            "landscape": f"supplierbase.esm:{form_id:06X}",
            **provenance(plugin_inputs, plugin_index, record_index, b"LAND", form_id),
            "raw_worldspace_form_id": 0x800,
            "raw_cell_form_id": 0xA00,
            "child_group_type": 9,
            "is_form_key_winner": True,
        }

    expected = {
        "schema_version": 1,
        "event": "land-supplier-conflict",
        "worldspace": "supplierbase.esm:000800",
        "cell": "supplierbase.esm:000A00",
        "candidate_scope": "current-form-key-winners-only",
        "order_semantics": "serialized-input-provenance-only",
        "native_supplier_status": "unresolved",
        "winning_cell_source": provenance(plugins, 1, 1, b"CELL", 0xA00),
        "candidates": [candidate(plugins, 0, 3, 0xC00), candidate(plugins, 1, 2, 0xB00)],
    }
    code, rows, grass = run_case(
        compiler, root, "supplier-conflict-plan", plugins, (), generate_grass=False
    )
    require(code == 0, "supplier conflict remains diagnostic during planning")
    require(events(rows, "land-supplier-conflict") == [expected], "exact supplier provenance")
    require(len(events(rows, "cell")) == 2, "both LAND jobs retained")
    require(
        all((row["x"], row["y"]) == (4, 5) for row in events(rows, "cell")),
        "winning CELL coordinates govern both jobs",
    )
    require(not grass.exists(), "planning creates no Grass directory")

    code, rows, grass = run_case(
        compiler,
        root,
        "supplier-conflict-generation",
        plugins,
        (
            "--allow-unverified-empty-cgid",
            "--allow-unverified-no-grass-worldspace",
            "--allow-unverified-missing-ltex",
        ),
    )
    require(code == 1, "duplicate destination still refuses every opt-in")
    require(events(rows, "land-supplier-conflict") == [expected], "generation reports same conflict")
    preflights = events(rows, "generation-preflight")
    require(len(preflights) == 1, "one duplicate-destination preflight")
    require(preflights[0]["cells"] == 2, "duplicate destination retains two jobs")
    require(preflights[0]["unique_destinations"] == 1, "one shared destination")
    require(preflights[0]["failed_cells"] == 1, "one duplicate fails preflight")
    require(preflights[0]["blocked_cells"] == 1, "remaining job is blocked")
    require(
        Counter(row["publication_status"] for row in events(rows, "cell"))
        == {"duplicate-destination": 1, "blocked-preflight": 1},
        "supplier diagnostic preserves publication refusal",
    )
    complete = events(rows, "complete")
    require(len(complete) == 1, "generation reaches complete event")
    for field in ("files_attempted", "files_published", "published_bytes"):
        require(complete[0][field] == 0, f"duplicate destination has zero {field}")
    require(not grass.exists(), "duplicate destination creates no Grass directory")

    code, rows, grass = run_case(
        compiler,
        root,
        "supplier-same-form-key-control",
        land_supplier_plugins(fixture, same_form_key=True),
        ("--allow-unverified-empty-cgid",),
    )
    require(code == 0, "same-FormKey override publishes one ordinary job")
    require(not events(rows, "land-supplier-conflict"), "same-FormKey override is not a conflict")
    check_preflight(rows, failed=0, blocked=0, cells=1)
    leaves = list(grass.iterdir())
    require(len(leaves) == 1 and leaves[0].read_bytes() == bytes(4), "one control leaf")

    reverse_jobs = land_supplier_plugins(fixture, override_both=True)
    code, rows, grass = run_case(
        compiler, root, "supplier-record-order", reverse_jobs, (), generate_grass=False
    )
    expected_reverse = {
        **expected,
        "winning_cell_source": provenance(reverse_jobs, 1, 1, b"CELL", 0xA00),
        "candidates": [candidate(reverse_jobs, 1, 2, 0xB00), candidate(reverse_jobs, 1, 3, 0xC00)],
    }
    require(code == 0, "reversed record order remains diagnostic")
    require(events(rows, "land-supplier-conflict") == [expected_reverse], "record order beats job order")
    require(not grass.exists(), "record-order planning creates no Grass directory")

    ignored_override = bytearray(plugins[1][1])
    for tag, form_id, added_flags in (
        (b"CELL", 0xA00, 0x1020),
        (b"LAND", 0xB00, 0x1000),
    ):
        start, _ = record_payload_bounds(ignored_override, tag, form_id)
        flags = struct.unpack_from("<I", ignored_override, start - 16)[0]
        struct.pack_into("<I", ignored_override, start - 16, flags | added_flags)
    ignored_plugins = (plugins[0], (plugins[1][0], bytes(ignored_override)))
    code, rows, grass = run_case(
        compiler,
        root,
        "supplier-ignored-cell-and-land",
        ignored_plugins,
        ("--allow-unverified-empty-cgid",),
    )
    require(code == 0, "ignored CELL deletion and ignored-only LAND are not admitted")
    require(not events(rows, "land-supplier-conflict"), "ignored LAND creates no conflict")
    check_preflight(rows, failed=0, blocked=0, cells=1)
    remaining = events(rows, "cell")[0]
    require(
        remaining["landscape"] == "supplierbase.esm:000C00"
        and (remaining["x"], remaining["y"]) == (0, 5),
        "earlier CELL coordinates and LAND remain effective",
    )
    leaves = list(grass.iterdir())
    require(len(leaves) == 1 and leaves[0].read_bytes() == bytes(4), "one ignored control leaf")


def check_preflight(
    rows: list[dict[str, object]],
    failed: int,
    blocked: int,
    cells: int = 13,
) -> None:
    preflights = events(rows, "generation-preflight")
    require(len(preflights) == 1, "one generation preflight")
    preflight = preflights[0]
    require(preflight["cells"] == cells, "LAND job count")
    require(preflight["unique_destinations"] == cells, "unique CGID names")
    require(preflight["failed_cells"] == failed, "failed-cell count")
    require(preflight["blocked_cells"] == blocked, "blocked-cell count")
    require(len(events(rows, "cell")) == cells, "cell event count")
    require(len(events(rows, "complete")) == 1, "one complete event")
    require(len(events(rows, "start")) == 1, "one start event")
    for event in (events(rows, "start")[0], preflight, events(rows, "complete")[0]):
        require(
            event["worldspace_scope"] == "all-winning-primary-land-jobs",
            "all-LAND project scope is explicit",
        )
        require(
            event["ngio_worldspace_filter_status"] == "not-applied",
            "NGIO worldspace filter is explicitly unapplied",
        )
        require(
            event["ngio_direct_task_grid_status"] == "not-applied",
            "NGIO direct task grid is explicitly unapplied",
        )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--repository", type=Path, required=True)
    arguments = parser.parse_args()

    repository = arguments.repository.resolve(strict=True)
    compiler = arguments.compiler.resolve(strict=True)
    sys.path.insert(0, str(repository / "tools"))
    import generate_land_texture_selection_fixture_v3 as fixture  # noqa: E402

    baseline = fixture.build_fixture().bytes
    with TemporaryDirectory(prefix="ogc-publication-gates-") as temporary:
        root = Path(temporary)
        check_land_supplier_conflicts(compiler, root, fixture)
        missing_ltex = missing_ltex_plugin(baseline)
        code, rows, grass = run_case(
            compiler,
            root,
            "missing-ltex-refusal",
            missing_ltex,
            ("--allow-unverified-empty-cgid",),
        )
        require(code == 1, "missing LTEX refuses generation")
        check_preflight(rows, failed=1, blocked=12)
        cells = events(rows, "cell")
        require(
            Counter(row["publication_status"] for row in cells)
            == {"unverified-missing-ltex-policy": 1, "blocked-preflight": 12},
            "missing LTEX blocks all publication",
        )
        affected = [row for row in cells if row["unresolved_texture_layers"]]
        require(len(affected) == 1, "one affected LAND")
        require(affected[0]["unresolved_texture_layers"] == 1, "one missing slot")
        require(
            affected[0]["unresolved_texture_form_keys"] == ["policyfixture.esp:00FF00"],
            "missing FormKey is explicit",
        )
        require(not grass.exists(), "refusal leaves Grass directory absent")

        code, rows, grass = run_case(
            compiler,
            root,
            "missing-ltex-opt-in",
            missing_ltex,
            ("--allow-unverified-empty-cgid", "--allow-unverified-missing-ltex"),
        )
        require(code == 0, "missing-LTEX opt-in permits project interpretation")
        check_preflight(rows, failed=0, blocked=0)
        require(
            Counter(row["publication_status"] for row in events(rows, "cell"))
            == {"published": 13},
            "all leaves published under explicit policies",
        )
        leaves = list(grass.iterdir())
        require(len(leaves) == 13, "13 leaves in opt-in output")
        require(all(leaf.read_bytes() == b"\x00" * 4 for leaf in leaves), "empty codec")
        require(events(rows, "complete")[0]["published_bytes"] == 52, "exact bytes")

        code, rows, grass = run_case(
            compiler,
            root,
            "missing-worldspace-data",
            missing_worldspace_data_plugin(baseline),
            (
                "--allow-unverified-empty-cgid",
                "--allow-unverified-no-grass-worldspace",
                "--allow-unverified-missing-ltex",
            ),
        )
        require(code == 1, "missing WRLD DATA refuses even with every opt-in")
        check_preflight(rows, failed=13, blocked=0)
        require(
            Counter(row["publication_status"] for row in events(rows, "cell"))
            == {"missing-worldspace-data-flags": 13},
            "missing WRLD DATA is independently enforced",
        )
        require(
            all(row["raw_worldspace_flags"] is None for row in events(rows, "cell")),
            "missing raw flags remain visible",
        )
        require(not grass.exists(), "missing WRLD DATA leaves Grass directory absent")

        code, rows, grass = run_case(
            compiler, root, "empty-native-omission", baseline, ()
        )
        # The stock-engine reference sweep writes no leaf for empty cells.
        require(code == 0, "empty cells are omitted by default")
        preflight = events(rows, "generation-preflight")[0]
        require(preflight["failed_cells"] == 0, "empty omission is not a failure")
        require(preflight["omitted_empty_cells"] == 13, "13 empty omissions")
        require(
            Counter(row["publication_status"] for row in events(rows, "cell"))
            == {"omitted-native-empty": 13},
            "every empty cell is reported as omitted",
        )
        require(
            not grass.exists() or not any(grass.iterdir()),
            "empty omission writes no leaf",
        )

        model = grass_model_nif()
        clear_world = nonempty_worldspace_plugin(fixture, 0)
        flagged_world = nonempty_worldspace_plugin(fixture, 0x80)
        code, rows, grass = run_case(
            compiler, root, "nonempty-control", clear_world, (), model
        )
        require(code == 0, "unflagged nonempty control publishes")
        check_preflight(rows, failed=0, blocked=0, cells=1)
        control_cell = events(rows, "cell")[0]
        require(control_cell["raw_worldspace_flags"] == 0, "control flags")
        require(control_cell["placement_instances"] > 0, "nonempty placement")
        require(control_cell["publication_status"] == "published", "control status")
        control_leaves = list(grass.iterdir())
        require(len(control_leaves) == 1, "one nonempty control leaf")
        control_bytes = control_leaves[0].read_bytes()
        require(len(control_bytes) > 4, "control leaf is nonempty")

        # NGIO-NG cae68b6 Config.h:44 defaults this worldspace to skipped.
        # The project intentionally retains its winning LAND job.
        skipped_name_world = nonempty_worldspace_plugin(
            fixture, 0, b"WindhelmPitWorldspace"
        )
        code, rows, grass = run_case(
            compiler, root, "ngio-default-skipped-world", skipped_name_world, (), model
        )
        require(code == 0, "NGIO default-skipped name remains a project job")
        check_preflight(rows, failed=0, blocked=0, cells=1)
        require(
            events(rows, "worldspace")[0]["editor_id"] == "WindhelmPitWorldspace",
            "synthetic worldspace exercises NGIO's pinned default skip name",
        )
        require(
            events(rows, "cell")[0]["publication_status"] == "published",
            "project job is not silently filtered",
        )
        skipped_name_leaves = list(grass.iterdir())
        require(len(skipped_name_leaves) == 1, "one project leaf in skipped-name world")
        require(
            skipped_name_leaves[0].read_bytes() == control_bytes,
            "worldspace name alone does not change the project assembly",
        )

        beyond_grid_world = nonempty_worldspace_plugin(
            fixture, 0, coordinates=(65, 0)
        )
        code, rows, grass = run_case(
            compiler, root, "beyond-ngio-direct-grid", beyond_grid_world, (), model
        )
        require(code == 0, "out-of-grid LAND remains a project job")
        check_preflight(rows, failed=0, blocked=0, cells=1)
        beyond_grid_cell = events(rows, "cell")[0]
        require(
            (beyond_grid_cell["x"], beyond_grid_cell["y"]) == (65, 0),
            "fixture probes just outside the pinned NGIO direct task grid",
        )
        require(
            beyond_grid_cell["publication_status"] == "published",
            "project job is not silently clipped to NGIO's grid",
        )
        require(len(list(grass.iterdir())) == 1, "one out-of-grid project leaf")

        code, rows, grass = run_case(
            compiler, root, "no-grass-native-omission", flagged_world, (), model
        )
        # The stock-engine reference sweep writes no leaf in NoGrass worlds.
        require(code == 0, "NoGrass flags omit the leaf by default")
        preflight = events(rows, "generation-preflight")[0]
        require(preflight["failed_cells"] == 0, "omission is not a failure")
        require(preflight["omitted_no_grass_cells"] == 1, "one NoGrass omission")
        require(preflight["unique_destinations"] == 0, "omitted leaf has no destination")
        flagged_cell = events(rows, "cell")[0]
        require(flagged_cell["raw_worldspace_flags"] == 0x80, "NoGrass raw bit")
        require(
            flagged_cell["publication_status"] == "omitted-native-no-grass",
            "NoGrass omission status",
        )
        require(
            flagged_cell["assembly_sha256"] == control_cell["assembly_sha256"],
            "NoGrass alone leaves the project assembly unchanged",
        )
        require(
            not grass.exists() or not any(grass.iterdir()),
            "NoGrass omission writes no leaf",
        )

        code, rows, grass = run_case(
            compiler,
            root,
            "no-grass-opt-in",
            flagged_world,
            ("--allow-unverified-no-grass-worldspace",),
            model,
        )
        require(code == 0, "NoGrass opt-in permits project bytes")
        check_preflight(rows, failed=0, blocked=0, cells=1)
        require(events(rows, "cell")[0]["publication_status"] == "published", "opt-in status")
        opt_in_leaves = list(grass.iterdir())
        require(len(opt_in_leaves) == 1, "one NoGrass opt-in leaf")
        require(opt_in_leaves[0].read_bytes() == control_bytes, "NoGrass opt-in bytes")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
