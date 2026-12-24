#!/usr/bin/env python3
"""Which cells a build publishes, omits or refuses, on project-authored plugins."""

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
) -> tuple[int, list[dict[str, object]], Path]:
    case = root / name
    case.mkdir(exist_ok=True)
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
    assets.mkdir(exist_ok=True)
    if model_nif is not None:
        model_path = assets / "meshes" / "grass" / "policy.nif"
        model_path.parent.mkdir(parents=True, exist_ok=True)
        model_path.write_bytes(model_nif)
    grass = case / "Grass"
    command = [
        str(compiler),
        "--mode", "engine-matching",
        "--generate-grass", str(grass),
        "--asset-source", f"loose={assets}",
        *options,
        *plugins,
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    require(not result.stderr, f"{name}: unexpected stderr: {result.stderr}")
    rows = [json.loads(line) for line in result.stdout.splitlines()]
    require(rows and all(isinstance(row, dict) for row in rows), f"{name}: NDJSON")
    return result.returncode, rows, grass


def events(rows: list[dict[str, object]], event: str) -> list[dict[str, object]]:
    return [row for row in rows if row.get("event") == event]


def statuses(rows: list[dict[str, object]]) -> Counter:
    return Counter(row["publication_status"] for row in events(rows, "cell"))


def check_preflight(rows: list[dict[str, object]], cells: int, **expected: int) -> None:
    """Counts not named in `expected` must be zero."""
    for event in ("start", "generation-preflight", "complete"):
        require(len(events(rows, event)) == 1, f"one {event} event")
        row = events(rows, event)[0]
        require(row["ngio_worldspace_filter_status"] == "not-applied", f"{event}: no filter")
        require(row["ngio_direct_task_grid_status"] == "applied", f"{event}: NGIO schedule")
    preflight = events(rows, "generation-preflight")[0]
    require(preflight["cells"] == cells, "scheduled LAND job count")
    require(len(events(rows, "cell")) == cells, "cell event count")
    for field in ("unique_destinations", "failed_cells", "blocked_cells", "omitted_empty_cells",
                  "omitted_no_grass_cells", "superseded_land_cells"):
        require(preflight[field] == expected.get(field, 0), f"{field}: {preflight[field]}")


def leaves(grass: Path) -> list[Path]:
    return sorted(grass.iterdir()) if grass.exists() else []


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
    code, rows, grass = run_case(compiler, root, "supplier-conflict", plugins, ())
    require(code == 0, "a supplier conflict is reported, not refused")
    require(events(rows, "land-supplier-conflict") == [expected], "exact supplier provenance")
    require(
        all((row["x"], row["y"]) == (4, 5) for row in events(rows, "cell")),
        "winning CELL coordinates govern both jobs",
    )
    check_preflight(rows, 2, superseded_land_cells=1, omitted_empty_cells=1)
    kept = [row for row in events(rows, "cell")
            if row["publication_status"] != "omitted-native-superseded-land"]
    require(
        [row["landscape"] for row in kept] == ["supplierbase.esm:000B00"],
        "the LAND from the later plugin is kept",
    )
    require(not leaves(grass), "no leaf for an empty cell")

    code, rows, grass = run_case(
        compiler, root, "supplier-same-form-key",
        land_supplier_plugins(fixture, same_form_key=True), (),
    )
    require(code == 0, "a same-FormKey override is one ordinary job")
    require(not events(rows, "land-supplier-conflict"), "and no conflict")
    check_preflight(rows, 1, omitted_empty_cells=1)

    reverse_jobs = land_supplier_plugins(fixture, override_both=True)
    code, rows, grass = run_case(compiler, root, "supplier-record-order", reverse_jobs, ())
    expected_reverse = {
        **expected,
        "winning_cell_source": provenance(reverse_jobs, 1, 1, b"CELL", 0xA00),
        "candidates": [candidate(reverse_jobs, 1, 2, 0xB00), candidate(reverse_jobs, 1, 3, 0xC00)],
    }
    require(code == 0, "reversed record order is reported, not refused")
    require(events(rows, "land-supplier-conflict") == [expected_reverse], "record order beats job order")

    ignored_override = bytearray(plugins[1][1])
    for tag, form_id, added_flags in (
        (b"CELL", 0xA00, 0x1020),
        (b"LAND", 0xB00, 0x1000),
    ):
        start, _ = record_payload_bounds(ignored_override, tag, form_id)
        flags = struct.unpack_from("<I", ignored_override, start - 16)[0]
        struct.pack_into("<I", ignored_override, start - 16, flags | added_flags)
    # The base CELL is flagged persistent (0x400), which NGIO's schedule never
    # loads; clear the flag so this build shows which CELL and LAND are used.
    base = bytearray(plugins[0][1])
    start, _ = record_payload_bounds(base, b"CELL", 0xA00)
    flags = struct.unpack_from("<I", base, start - 16)[0]
    struct.pack_into("<I", base, start - 16, flags & ~0x400)
    ignored_plugins = ((plugins[0][0], bytes(base)), (plugins[1][0], bytes(ignored_override)))
    code, rows, grass = run_case(
        compiler, root, "supplier-ignored-cell-and-land", ignored_plugins, ()
    )
    require(code == 0, "ignored CELL deletion and ignored-only LAND are not admitted")
    require(not events(rows, "land-supplier-conflict"), "ignored LAND creates no conflict")
    check_preflight(rows, 1, omitted_empty_cells=1)
    remaining = events(rows, "cell")[0]
    require(
        remaining["landscape"] == "supplierbase.esm:000C00"
        and (remaining["x"], remaining["y"]) == (0, 5),
        "earlier CELL coordinates and LAND remain effective",
    )


def check_omissions(compiler: Path, root: Path, baseline: bytes) -> None:
    # The stock-engine reference sweep writes no leaf for empty cells.
    code, rows, grass = run_case(compiler, root, "empty", baseline, ())
    require(code == 0, "empty cells are omitted")
    check_preflight(rows, 13, omitted_empty_cells=13)
    require(statuses(rows) == {"omitted-native-empty": 13}, "each is reported")
    require(not leaves(grass), "empty cells write no leaf")
    require(not events(rows, "failed-cells"), "and are not failures")

    # A LAND naming an LTEX that does not exist: reported, the cell goes on.
    code, rows, grass = run_case(
        compiler, root, "missing-ltex", missing_ltex_plugin(baseline), ()
    )
    require(code == 0, "a missing LTEX does not stop the build")
    check_preflight(rows, 13, omitted_empty_cells=13)
    affected = [row for row in events(rows, "cell") if row["unresolved_texture_layers"]]
    require(len(affected) == 1, "one affected LAND")
    require(affected[0]["unresolved_texture_layers"] == 1, "one missing slot")
    require(
        affected[0]["unresolved_texture_form_keys"] == ["policyfixture.esp:00FF00"],
        "missing FormKey is explicit",
    )

    code, rows, grass = run_case(
        compiler, root, "missing-worldspace-data", missing_worldspace_data_plugin(baseline), ()
    )
    require(code == 0, "missing WRLD DATA does not matter to cells without grass")
    check_preflight(rows, 13, omitted_empty_cells=13)
    require(
        all(row["raw_worldspace_flags"] is None for row in events(rows, "cell")),
        "missing raw flags remain visible",
    )
    require(not events(rows, "failed-cells"), "and nothing is reported as failed")


def renamed(data: bytes, tag: bytes, form_id: int, subrecord: bytes) -> bytes:
    """The plugin with one subrecord made unknown, as if it were missing."""
    result = bytearray(data)
    offset = subrecord_offset(result, record_payload_bounds(result, tag, form_id), subrecord)
    result[offset : offset + 4] = b"XXXQ"
    return bytes(result)


def check_failed_cells_are_skipped(compiler: Path, root: Path, fixture: object) -> None:
    """A cell that cannot be built costs only itself, and its plugin is named."""
    model = grass_model_nif()
    good = nonempty_worldspace_plugin(fixture, 0, b"GoodWorld")
    code, rows, grass = run_case(compiler, root, "good", good, (), model)
    require(code == 0 and len(leaves(grass)) == 1, "the good world alone")
    expected = leaves(grass)[0].read_bytes()

    world = nonempty_worldspace_plugin(fixture, 0, b"BadWorld")
    dry = bytearray(renamed(world, b"WRLD", 0x800, b"DNAM"))
    cell = record_payload_bounds(dry, b"CELL", 0xA00)
    dry[subrecord_offset(dry, cell, b"DATA") + 6] |= 0x02  # has water
    for name, bad, status, cause in (
        ("no-default-water", bytes(dry), "unsupported-water", "WRLD"),
        ("no-flags", renamed(world, b"WRLD", 0x800, b"DATA"),
         "missing-worldspace-data-flags", "WRLD"),
        ("no-normals", renamed(world, b"LAND", 0xB00, b"VNML"), "missing-normal-data", "LAND"),
    ):
        plugins = (("Good.esp", good), ("Bad.esp", bad))
        code, rows, grass = run_case(compiler, root, name, plugins, (), model)
        require(code == 0, f"{name}: the build goes on")
        require(
            [leaf.read_bytes() for leaf in leaves(grass)] == [expected]
            and leaves(grass)[0].name.startswith("GoodWorld"),
            f"{name}: the good cell is written, unchanged",
        )
        check_preflight(rows, 2, unique_destinations=1)
        failed = events(rows, "failed-cells")
        require(len(failed) == 1, f"{name}: one event: {failed}")
        require(
            failed[0]["status"] == status and failed[0]["cells"] == 1
            and failed[0]["examples"] == [[0, 0]] and failed[0]["error"]
            and failed[0]["worldspace_editor_id"] == "BadWorld",
            f"{name}: says why: {failed}",
        )
        records = failed[0]["records"]
        require(records[0]["type"] == cause, f"{name}: likely cause first: {records}")
        require(
            {record["type"] for record in records} >= {"LAND", "CELL", "WRLD"}
            and all(record["plugin"] == "Bad.esp" and record["path"].endswith("Bad.esp")
                    for record in records),
            f"{name}: names the plugin: {records}",
        )

        # Alone, nothing can be built: a failed run, with the same report.
        code, rows, grass = run_case(compiler, root, name + "-alone", bad, (), model)
        require(code == 1 and not leaves(grass), f"{name}: alone it fails")
        require(len(events(rows, "failed-cells")) == 1, f"{name}: and says why")

    # A LAND record that cannot be read at all.
    broken = bytearray(world)
    land = record_payload_bounds(broken, b"LAND", 0xB00)
    heights = subrecord_offset(broken, land, b"VHGT")
    struct.pack_into("<H", broken, heights + 4, 0xFFFF)
    code, rows, grass = run_case(
        compiler, root, "broken-land", (("Good.esp", good), ("Bad.esp", bytes(broken))), (), model
    )
    require(code == 0, "a broken LAND costs only its cell")
    require([leaf.read_bytes() for leaf in leaves(grass)] == [expected], "the rest is written")
    failures = events(rows, "landscape-failure")
    require(
        len(failures) == 1 and failures[0]["plugin"] == "Bad.esp" and failures[0]["error"],
        f"and is named: {failures}",
    )


def check_published_grass(compiler: Path, root: Path, fixture: object) -> None:
    model = grass_model_nif()
    clear_world = nonempty_worldspace_plugin(fixture, 0)
    code, rows, grass = run_case(compiler, root, "nonempty", clear_world, (), model)
    require(code == 0, "a cell with grass publishes")
    check_preflight(rows, 1, unique_destinations=1)
    control_cell = events(rows, "cell")[0]
    require(control_cell["raw_worldspace_flags"] == 0, "control flags")
    require(control_cell["placement_instances"] > 0, "nonempty placement")
    require(control_cell["publication_status"] == "published", "control status")
    require(len(leaves(grass)) == 1, "one leaf")
    control_bytes = leaves(grass)[0].read_bytes()
    require(len(control_bytes) > 4, "the leaf is nonempty")

    # The same build again: refused, then allowed to replace.
    leaves(grass)[0].write_bytes(b"old")
    code, rows, grass = run_case(compiler, root, "nonempty", clear_world, (), model)
    require(code == 1, "an existing leaf refuses")
    require(statuses(rows) == {"destination-exists": 1}, "existing leaf status")
    require(leaves(grass)[0].read_bytes() == b"old", "and is left alone")
    code, rows, grass = run_case(
        compiler, root, "nonempty", clear_world, ("--replace-existing",), model
    )
    require(code == 0, "--replace-existing publishes")
    require([leaf.read_bytes() for leaf in leaves(grass)] == [control_bytes], "the same bytes")

    # NGIO-NG cae68b6 Config.h:44 skips this worldspace by default; the
    # compiler does so only when told to.
    code, rows, grass = run_case(
        compiler, root, "ngio-default-skipped-world",
        nonempty_worldspace_plugin(fixture, 0, b"WindhelmPitWorldspace"), (), model,
    )
    require(code == 0, "NGIO's default-skipped name is built")
    check_preflight(rows, 1, unique_destinations=1)
    require([leaf.read_bytes() for leaf in leaves(grass)] == [control_bytes], "with equal bytes")

    pit = nonempty_worldspace_plugin(fixture, 0, b"WindhelmPitWorldspace")
    for options, selected, unknown in (
        (("--skip-worldspaces", "Other;;windhelmpitWORLDSPACE"), 0, ["Other"]),
        (("--skip-worldspaces", " WindhelmPitWorldspace"), 1, [" WindhelmPitWorldspace"]),
        (("--only-worldspaces", "Other"), 0, ["Other"]),
        (("--only-worldspaces", "windhelmpitworldspace",
          "--skip-worldspaces", "WindhelmPitWorldspace"), 1, []),
        (("--only-worldspaces", ";", "--skip-worldspaces", "WindhelmPitWorldspace"), 0, []),
    ):
        code, rows, grass = run_case(
            compiler, root, "worldspace-filter", pit, ("--replace-existing", *options), model)
        chosen = events(rows, "worldspace-filter")[0]
        require(chosen["selected"] == selected and chosen["unknown"] == unknown,
                f"{options}: {chosen}")
        # An empty choice is an error, not an empty cache.
        require(code == (0 if selected else 1), f"{options}: exit code {code}")
        require(len(events(rows, "error")) == 1 - selected, f"{options}: errors")
        if selected:
            require([leaf.read_bytes() for leaf in leaves(grass)] == [control_bytes],
                    f"{options}: with equal bytes")
        _, rows, _ = run_case(
            compiler, root, "worldspace-list", pit, ("--list-worldspaces", *options), model)
        require([(row["editor_id"], row["selected"], row["grass_cells"], row["cells"])
                 for row in events(rows, "worldspace-choice")] ==
                [("WindhelmPitWorldspace", bool(selected), 1, 1)], f"{options}: list")

    # NGIO's schedule never loads this cell.
    code, rows, grass = run_case(
        compiler, root, "beyond-ngio-grid",
        nonempty_worldspace_plugin(fixture, 0, coordinates=(65, 0)), (), model,
    )
    require(code == 0, "a cell outside NGIO's grid is left out")
    check_preflight(rows, 0)
    require(not leaves(grass), "and writes no leaf")

    # The stock-engine reference sweep writes no leaf in NoGrass worlds.
    code, rows, grass = run_case(
        compiler, root, "no-grass", nonempty_worldspace_plugin(fixture, 0x80), (), model
    )
    require(code == 0, "NoGrass worlds are omitted")
    check_preflight(rows, 1, omitted_no_grass_cells=1)
    flagged_cell = events(rows, "cell")[0]
    require(flagged_cell["raw_worldspace_flags"] == 0x80, "NoGrass raw bit")
    require(flagged_cell["publication_status"] == "omitted-native-no-grass", "NoGrass status")
    require(
        flagged_cell["assembly_sha256"] == control_cell["assembly_sha256"],
        "NoGrass alone leaves the assembly unchanged",
    )
    require(not leaves(grass), "NoGrass writes no leaf")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    arguments = parser.parse_args()

    compiler = arguments.compiler.resolve(strict=True)
    sys.path.insert(0, str(Path(__file__).resolve().parent / "fixtures"))
    import generate_land_texture_selection_fixture_v3 as fixture  # noqa: E402

    with TemporaryDirectory(prefix="ogc-publication-gates-") as temporary:
        root = Path(temporary)
        check_land_supplier_conflicts(compiler, root, fixture)
        check_omissions(compiler, root, fixture.build_fixture().bytes)
        check_published_grass(compiler, root, fixture)
        check_failed_cells_are_skipped(compiler, root, fixture)


if __name__ == "__main__":
    try:
        main()
    except AssertionError as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
