#!/usr/bin/env python3
"""Held v3 contract for the offline LAND staging-candidate fixture.

The v3 contract is intentionally separate from the accepted F-263/v1
analyzer.  It binds observations to translated query positions and to the
synthetic plugin artifact, while retaining only K0/K1/K2/null labels.  It
does not call GetLandTexture, launch a runtime, or assert an engine result.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import re
import stat
import sys
from typing import Any


try:
    from land_texture_selection_experiment import (
        ContractError,
        _bounded_string,
        _position,
        _read_held_file,
        _unique_json,
    )
except ModuleNotFoundError:  # Loaded by importlib-based test harnesses.
    _v1_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment",
        Path(__file__).with_name("land_texture_selection_experiment.py"),
    )
    if _v1_spec is None or _v1_spec.loader is None:
        raise RuntimeError("land texture v1 contract is unavailable")
    _v1_module = importlib.util.module_from_spec(_v1_spec)
    _v1_spec.loader.exec_module(_v1_module)
    ContractError = _v1_module.ContractError
    _bounded_string = _v1_module._bounded_string
    _position = _v1_module._position
    _read_held_file = _v1_module._read_held_file
    _unique_json = _v1_module._unique_json


ROOT = Path(__file__).resolve().parents[1]
SPEC_PATH = Path(__file__).with_name("land_texture_selection_experiment_v3_spec.json")
SCHEMA = 3
EVENT = "land-texture-selection-experiment-v3"
CONTRACT = "ogc-land-texture-selection-staging-v3"
OBSERVATION_SCHEMA = 3
OBSERVATION_EVENT = "land-texture-observation-v3"
ANALYSIS_EVENT = "land-texture-selection-analysis-v3"
RUNTIME_TARGET = "future-authorized-skyrim-runtime"
GENERATOR_ID = "ogc-land-texture-selection-plugin-fixture-v3"
ARTIFACT_ID = "ogc-land-texture-selection-plugin-v3"
PLUGIN_NAME = "OgcLandTextureSelectionFixtureV3.esp"
SEMANTIC_FIXTURE_SHA256 = "975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890"
ARTIFACT_SHA256 = "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2"
ARTIFACT_SIZE = 120978
MAX_SPEC_BYTES = 128 * 1024
MAX_OBSERVATION_BYTES = 256 * 1024
MAX_CASES = 32
MAX_POINTS_PER_CASE = 5
MAX_LINES = 1024
MAX_STRING = 256
MAX_PROVENANCE_STRING = 2048
POSITION_KEYS = ("x", "y", "z")
LABELS = ("K0", "K1", "K2", None)
COORDINATE_PATTERN = re.compile(r"-?(?:0|[1-9][0-9]*)(?:\.[0-9]{1,6})?\Z")
FORM_ID_PATTERN = re.compile(r"0x[0-9A-F]{6}\Z")
ALPHA_POSITION_MAX = 288
CELL_SIZE = 4096
MIN_GUARD_CELL_SPACING = 4
WORLDSPACE_ID = 0x000800
EXPECTED_TEXTURE_IDS = {"K0": 0x000801, "K1": 0x000802, "K2": 0x000803}
REQUIRED_CASE_IDS = (
    "base-only-zero-alpha", "null-base-reference", "full-alpha",
    "single-vertex-alpha", "equal-layer-tie-forward",
    "equal-layer-tie-reversed-serialized-order", "quadrant-boundary-cross-five",
    "alpha-grid-boundary", "adjacent-cell-boundary", "duplicate-btxt-atxt",
    "duplicate-vtxt", "missing-land", "null-alpha-reference",
)


def _canonical_without_hash(spec: dict[str, Any]) -> bytes:
    payload = dict(spec)
    payload.pop("fixture_sha256", None)
    return json.dumps(
        payload, sort_keys=True, separators=(",", ":"), ensure_ascii=True
    ).encode("ascii")


def _coordinate_string(value: Any, label: str) -> str:
    if not isinstance(value, str) or not COORDINATE_PATTERN.fullmatch(value):
        raise ContractError(f"{label}-coordinate-refused")
    if len(value) > MAX_STRING:
        raise ContractError(f"{label}-coordinate-size-refused")
    return value


def _integer(value: Any, label: str, minimum: int, maximum: int) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise ContractError(f"{label}-integer-refused")
    if not minimum <= value <= maximum:
        raise ContractError(f"{label}-range-refused")
    return value


def _form_id(value: Any, label: str) -> int:
    if not isinstance(value, str) or not FORM_ID_PATTERN.fullmatch(value):
        raise ContractError(f"{label}-form-id-refused")
    return int(value[2:], 16)


def _reference(value: Any, labels: set[str], label: str) -> str | None:
    if value is not None and (not isinstance(value, str) or value not in labels):
        raise ContractError(f"{label}-reference-refused")
    return value


def _position_v3(value: Any, label: str) -> dict[str, str]:
    if not isinstance(value, dict) or set(value) != set(POSITION_KEYS):
        raise ContractError(f"{label}-position-refused")
    return {
        axis: _coordinate_string(value[axis], f"{label}-{axis}")
        for axis in POSITION_KEYS
    }


def _parse_decimal(value: str, label: str) -> float:
    try:
        parsed = float(value)
    except (TypeError, ValueError) as error:
        raise ContractError(f"{label}-number-refused") from error
    if not math.isfinite(parsed):
        raise ContractError(f"{label}-number-refused")
    return parsed


def _canonical_decimal(value: str, label: str) -> str:
    parsed = _parse_decimal(value, label)
    if parsed == 0.0:
        return "0"
    if parsed.is_integer():
        return str(int(parsed))
    return format(parsed, ".6f").rstrip("0").rstrip(".")


def _parse_coordinate_integer(value: str, label: str) -> int:
    canonical = _canonical_decimal(value, label)
    if "." in canonical:
        raise ContractError(f"{label}-integral-refused")
    return int(canonical)


def _translate_coordinate(cell: int, local: str, label: str) -> str:
    return str(cell * CELL_SIZE + _parse_coordinate_integer(local, label))


def _validate_alpha_entries(
    entries: Any,
    label: str,
    allow_duplicate_positions: bool,
) -> list[dict[str, Any]]:
    if not isinstance(entries, list) or len(entries) > 289:
        raise ContractError(f"{label}-entries-refused")
    seen: set[int] = set()
    result: list[dict[str, Any]] = []
    for index, entry in enumerate(entries):
        if not isinstance(entry, dict) or set(entry) != {"position", "opacity"}:
            raise ContractError(f"{label}-{index}-fields-refused")
        position = _integer(entry["position"], f"{label}-{index}-position", 0, ALPHA_POSITION_MAX)
        opacity = _coordinate_string(entry["opacity"], f"{label}-{index}-opacity")
        opacity_value = _parse_decimal(opacity, f"{label}-{index}-opacity")
        if not 0.0 <= opacity_value <= 1.0:
            raise ContractError(f"{label}-{index}-opacity-range-refused")
        if position in seen and not allow_duplicate_positions:
            raise ContractError(f"{label}-duplicate-position-refused")
        seen.add(position)
        result.append({"position": position, "opacity": opacity})
    return result


def _validate_declarations(
    declarations: Any,
    labels: set[str],
    label: str,
    allow_duplicate_positions: bool,
) -> list[dict[str, Any]]:
    if not isinstance(declarations, list) or not declarations or len(declarations) > 64:
        raise ContractError(f"{label}-declarations-refused")
    result: list[dict[str, Any]] = []
    previous_kind: str | None = None
    for index, declaration in enumerate(declarations):
        item_label = f"{label}-{index}"
        if not isinstance(declaration, dict):
            raise ContractError(f"{item_label}-object-refused")
        kind = declaration.get("kind")
        if kind in ("BTXT", "ATXT"):
            if set(declaration) != {"kind", "texture", "quadrant", "layer"}:
                raise ContractError(f"{item_label}-fields-refused")
            texture = _reference(declaration["texture"], labels, f"{item_label}-texture")
            quadrant = _integer(declaration["quadrant"], f"{item_label}-quadrant", 0, 3)
            layer = _integer(declaration["layer"], f"{item_label}-layer", 0, 0xFFFF)
            result.append({
                "kind": kind,
                "texture": texture,
                "quadrant": quadrant,
                "layer": layer,
            })
            previous_kind = kind
        elif kind == "VTXT":
            if set(declaration) != {"kind", "entries"}:
                raise ContractError(f"{item_label}-fields-refused")
            if previous_kind not in ("ATXT", "VTXT"):
                raise ContractError(f"{item_label}-without-atxt-refused")
            entries = _validate_alpha_entries(
                declaration["entries"], item_label, allow_duplicate_positions
            )
            result.append({"kind": kind, "entries": entries})
            previous_kind = kind
        else:
            raise ContractError(f"{item_label}-kind-refused")
    if result[0]["kind"] != "BTXT":
        raise ContractError(f"{label}-base-first-refused")
    if any(
        item["kind"] == "ATXT"
        and (index + 1 >= len(result) or result[index + 1]["kind"] != "VTXT")
        for index, item in enumerate(result)
    ):
        raise ContractError(f"{label}-atxt-vtxt-order-refused")
    return result


def _validate_land(
    land: Any,
    labels: set[str],
    label: str,
    expected_form_id: int,
) -> dict[str, Any]:
    if not isinstance(land, dict) or set(land) != {
        "presence", "form_id", "allow_duplicate_positions", "declarations"
    }:
        raise ContractError(f"{label}-fields-refused")
    presence = land["presence"]
    if presence not in ("present", "missing"):
        raise ContractError(f"{label}-presence-refused")
    form_id = land["form_id"]
    if presence == "missing":
        if form_id is not None or land["declarations"] != []:
            raise ContractError(f"{label}-missing-shape-refused")
        if land["allow_duplicate_positions"] is not False:
            raise ContractError(f"{label}-missing-duplicate-flag-refused")
        return {
            "presence": presence,
            "form_id": None,
            "allow_duplicate_positions": False,
            "declarations": [],
        }
    if _form_id(form_id, f"{label}-form-id") != expected_form_id:
        raise ContractError(f"{label}-form-id-mismatch")
    if not isinstance(land["allow_duplicate_positions"], bool):
        raise ContractError(f"{label}-duplicate-flag-refused")
    declarations = _validate_declarations(
        land["declarations"],
        labels,
        f"{label}-declarations",
        land["allow_duplicate_positions"],
    )
    return {
        "presence": presence,
        "form_id": form_id,
        "allow_duplicate_positions": land["allow_duplicate_positions"],
        "declarations": declarations,
    }


def _validate_coordinates(value: Any, label: str) -> dict[str, int]:
    if not isinstance(value, dict) or set(value) != {"x", "y"}:
        raise ContractError(f"{label}-coordinates-refused")
    return {
        axis: _integer(value[axis], f"{label}-{axis}", -0x7FFFFFFF, 0x7FFFFFFF)
        for axis in ("x", "y")
    }


def _validate_neighbor(
    neighbor: Any,
    labels: set[str],
    label: str,
    expected_land_id: int,
) -> dict[str, Any]:
    if not isinstance(neighbor, dict) or set(neighbor) != {
        "cell_form_id", "coordinates", "land"
    }:
        raise ContractError(f"{label}-fields-refused")
    cell_form_id = _form_id(neighbor["cell_form_id"], f"{label}-cell")
    coordinates = _validate_coordinates(neighbor["coordinates"], f"{label}-coordinates")
    land = _validate_land(neighbor["land"], labels, f"{label}-land", expected_land_id)
    if land["presence"] != "present":
        raise ContractError(f"{label}-land-missing-refused")
    return {
        "cell_form_id": neighbor["cell_form_id"],
        "coordinates": coordinates,
        "land": land,
    }


def _validate_request(
    request: Any,
    label: str,
    cell_coordinates: dict[str, int],
    layout: dict[str, Any],
) -> dict[str, Any]:
    if not isinstance(request, dict) or set(request) != {
        "mode", "point_order", "local_points", "points"
    }:
        raise ContractError(f"{label}-fields-refused")
    mode = request["mode"]
    if mode not in ("center-only", "cross-five"):
        raise ContractError(f"{label}-mode-refused")
    expected_order = ["center"] if mode == "center-only" else list(layout["point_order"])
    if request["point_order"] != expected_order:
        raise ContractError(f"{label}-order-refused")
    local_points = request["local_points"]
    points = request["points"]
    if (
        not isinstance(local_points, list)
        or not isinstance(points, list)
        or len(local_points) != len(expected_order)
        or len(points) != len(expected_order)
        or len(points) > MAX_POINTS_PER_CASE
    ):
        raise ContractError(f"{label}-points-refused")
    validated_local = [
        _position_v3(point, f"{label}-local-{index}")
        for index, point in enumerate(local_points)
    ]
    validated_points = [
        _position_v3(point, f"{label}-translated-{index}")
        for index, point in enumerate(points)
    ]
    for index, (local, translated) in enumerate(zip(validated_local, validated_points)):
        expected = {
            "x": _translate_coordinate(cell_coordinates["x"], local["x"], f"{label}-{index}-x"),
            "y": _translate_coordinate(cell_coordinates["y"], local["y"], f"{label}-{index}-y"),
            "z": _canonical_decimal(local["z"], f"{label}-{index}-z"),
        }
        if translated != expected:
            raise ContractError(f"{label}-translation-mismatch")
    return {
        "mode": mode,
        "point_order": list(request["point_order"]),
        "local_points": validated_local,
        "points": validated_points,
    }


def _integer_point(point: dict[str, str]) -> tuple[int, int, int]:
    return tuple(
        _parse_coordinate_integer(point[axis], f"case-point-{axis}")
        for axis in POSITION_KEYS
    )  # type: ignore[return-value]


def _full_alpha_entries(entries: Any, opacity: str) -> bool:
    if not isinstance(entries, list) or len(entries) != ALPHA_POSITION_MAX + 1:
        return False
    return all(
        isinstance(entry, dict)
        and entry.get("position") == index
        and entry.get("opacity") == opacity
        for index, entry in enumerate(entries)
    )


def _validate_case_quality(cases: list[dict[str, Any]]) -> None:
    by_id = {case["case_id"]: case for case in cases}

    # Every non-boundary query is kept strictly inside its owning CELL.  The
    # two boundary cases deliberately leave only the named x boundary in play.
    boundary_cases = {"quadrant-boundary-cross-five", "adjacent-cell-boundary"}
    for case in cases:
        for point in case["request"]["local_points"]:
            x, y, _ = _integer_point(point)
            if case["case_id"] not in boundary_cases:
                if not (0 < x < CELL_SIZE and 0 < y < CELL_SIZE):
                    raise ContractError("spec-case-interior-isolation-refused")
            elif not (0 < y < CELL_SIZE):
                raise ContractError("spec-case-boundary-cross-axis-refused")

    expected_quadrant = [(2048, 1024, 0), (2049, 1024, 0),
                         (2047, 1024, 0), (2048, 1025, 0),
                         (2048, 1023, 0)]
    if [_integer_point(p) for p in by_id["quadrant-boundary-cross-five"]["request"]["local_points"]] != expected_quadrant:
        raise ContractError("spec-quadrant-boundary-isolation-refused")
    expected_cell = [(4096, 1024, 0), (4097, 1024, 0),
                     (4095, 1024, 0), (4096, 1025, 0),
                     (4096, 1023, 0)]
    if [_integer_point(p) for p in by_id["adjacent-cell-boundary"]["request"]["local_points"]] != expected_cell:
        raise ContractError("spec-cell-boundary-isolation-refused")

    full = by_id["full-alpha"]["land"]["declarations"]
    if len(full) != 3 or full[1]["kind"] != "ATXT" or full[1]["texture"] != "K1" or \
            full[1]["quadrant"] != 0 or not _full_alpha_entries(full[2]["entries"], "1"):
        raise ContractError("spec-full-alpha-coverage-refused")

    for case_id, forward_texture, reverse_texture in (
        ("equal-layer-tie-forward", "K1", "K2"),
        ("equal-layer-tie-reversed-serialized-order", "K2", "K1"),
    ):
        declarations = by_id[case_id]["land"]["declarations"]
        if (
            len(declarations) != 5
            or declarations[0]["kind"] != "BTXT"
            or declarations[1]["kind"] != "ATXT"
            or declarations[3]["kind"] != "ATXT"
            or declarations[1]["texture"] != forward_texture
            or declarations[3]["texture"] != reverse_texture
            or declarations[1]["quadrant"] != 0
            or declarations[3]["quadrant"] != 0
            or not _full_alpha_entries(declarations[2]["entries"], "0.5")
            or not _full_alpha_entries(declarations[4]["entries"], "0.5")
        ):
            raise ContractError("spec-equal-layer-coverage-refused")

    duplicate = by_id["duplicate-btxt-atxt"]["land"]["declarations"]
    if (
        len(duplicate) != 6
        or duplicate[0:3] != by_id["full-alpha"]["land"]["declarations"]
        or duplicate[3:6] != by_id["full-alpha"]["land"]["declarations"]
    ):
        raise ContractError("spec-duplicate-btxt-atxt-baseline-refused")
    duplicate_vtxt = by_id["duplicate-vtxt"]["land"]["declarations"]
    if (
        len(duplicate_vtxt) != 4
        or not _full_alpha_entries(duplicate_vtxt[2]["entries"], "1")
        or duplicate_vtxt[3] != {
            "kind": "VTXT",
            "entries": [{"position": 0, "opacity": "0.5"}],
        }
    ):
        raise ContractError("spec-duplicate-vtxt-baseline-refused")


def _validate_spec(spec: dict[str, Any]) -> dict[str, Any]:
    expected = {
        "schema", "event", "contract", "fixture_sha256", "provenance",
        "synthetic_records", "worldspace", "layout", "cases",
        "artifact_binding", "repetition_count", "runtime_target_label",
        "production_sampler_changed",
    }
    if set(spec) != expected:
        raise ContractError("spec-fields-refused")
    if (
        not isinstance(spec["schema"], int)
        or isinstance(spec["schema"], bool)
        or spec["schema"] != SCHEMA
        or spec["event"] != EVENT
        or spec["contract"] != CONTRACT
    ):
        raise ContractError("spec-contract-refused")
    fixture_hash = spec["fixture_sha256"]
    if not isinstance(fixture_hash, str) or not re.fullmatch(r"[0-9a-f]{64}", fixture_hash):
        raise ContractError("spec-hash-format-refused")
    if fixture_hash != SEMANTIC_FIXTURE_SHA256:
        raise ContractError("spec-hash-identity-refused")
    if fixture_hash != hashlib.sha256(_canonical_without_hash(spec)).hexdigest():
        raise ContractError("spec-hash-refused")
    provenance = spec["provenance"]
    if not isinstance(provenance, dict) or set(provenance) != {
        "owner", "assets", "native_execution", "source_evidence", "format_evidence"
    }:
        raise ContractError("spec-provenance-refused")
    if provenance["owner"] != "project-authored" or provenance["assets"] != "none" or provenance["native_execution"] is not False:
        raise ContractError("spec-provenance-refused")
    _bounded_string(provenance["source_evidence"], "spec-source-evidence", MAX_PROVENANCE_STRING)
    _bounded_string(provenance["format_evidence"], "spec-format-evidence", MAX_PROVENANCE_STRING)

    binding = spec["artifact_binding"]
    if not isinstance(binding, dict) or set(binding) != {
        "generator_id", "artifact_id", "plugin_name", "artifact_sha256",
        "artifact_size",
    }:
        raise ContractError("spec-artifact-binding-refused")
    if binding["generator_id"] != GENERATOR_ID or binding["artifact_id"] != ARTIFACT_ID or binding["plugin_name"] != PLUGIN_NAME:
        raise ContractError("spec-artifact-binding-refused")
    if not isinstance(binding["artifact_sha256"], str) or not re.fullmatch(r"[0-9a-f]{64}", binding["artifact_sha256"]):
        raise ContractError("spec-artifact-hash-refused")
    if binding["artifact_sha256"] != ARTIFACT_SHA256:
        raise ContractError("spec-artifact-hash-identity-refused")
    if _integer(binding["artifact_size"], "spec-artifact-size", 1, 1024 * 1024) != ARTIFACT_SIZE:
        raise ContractError("spec-artifact-size-identity-refused")

    records = spec["synthetic_records"]
    if not isinstance(records, list) or len(records) != 3:
        raise ContractError("spec-record-count-refused")
    labels: set[str] = set()
    for index, record in enumerate(records):
        if not isinstance(record, dict) or set(record) != {"label", "kind", "role", "project_local_id"}:
            raise ContractError(f"spec-record-{index}-fields-refused")
        label = _bounded_string(record["label"], f"spec-record-{index}-label")
        if label not in ("K0", "K1", "K2") or label in labels:
            raise ContractError("spec-record-label-refused")
        labels.add(label)
        if record["kind"] != "LTEX" or not FORM_ID_PATTERN.fullmatch(record["project_local_id"]):
            raise ContractError("spec-record-refused")
        if int(record["project_local_id"][2:], 16) != EXPECTED_TEXTURE_IDS[label]:
            raise ContractError("spec-record-id-identity-refused")
        _bounded_string(record["role"], f"spec-record-{index}-role")

    worldspace = spec["worldspace"]
    if not isinstance(worldspace, dict) or set(worldspace) != {"form_id", "edid"}:
        raise ContractError("spec-worldspace-fields-refused")
    worldspace_id = _form_id(worldspace["form_id"], "spec-worldspace")
    if worldspace_id != WORLDSPACE_ID:
        raise ContractError("spec-worldspace-identity-refused")
    _bounded_string(worldspace["edid"], "spec-worldspace-edid")

    layout = spec["layout"]
    if not isinstance(layout, dict) or set(layout) != {
        "coordinate_units", "alpha_grid_boundary", "quadrant_boundary",
        "cell_boundary", "guard_cell_spacing", "point_order",
        "translation",
    }:
        raise ContractError("spec-layout-fields-refused")
    guard_cell_spacing = _integer(
        layout["guard_cell_spacing"],
        "spec-layout-guard-cell-spacing",
        MIN_GUARD_CELL_SPACING,
        0x7FFFFFFF,
    )
    if (
        layout["coordinate_units"] != "world-units"
        or layout["alpha_grid_boundary"] != 128
        or layout["quadrant_boundary"] != 2048
        or layout["cell_boundary"] != 4096
        or layout["point_order"] != ["center", "+x", "-x", "+y", "-y"]
        or layout["translation"] != "cell-origin-plus-local-world-units"
    ):
        raise ContractError("spec-layout-refused")

    cases = spec["cases"]
    if not isinstance(cases, list) or len(cases) != 13 or len(cases) > MAX_CASES:
        raise ContractError("spec-case-count-refused")
    case_ids: set[str] = set()
    cell_ids: set[int] = set()
    land_ids: set[int] = set()
    coordinates_seen: set[tuple[int, int]] = set()
    normalized_cases: list[dict[str, Any]] = []
    for index, case in enumerate(cases):
        case_label = f"spec-case-{index}"
        if not isinstance(case, dict) or set(case) != {
            "case_id", "group", "cell", "land", "neighbors", "request",
            "baseline_case_id", "difference", "purpose",
        }:
            raise ContractError(f"{case_label}-fields-refused")
        case_id = _bounded_string(case["case_id"], f"{case_label}-id")
        if case_id in case_ids:
            raise ContractError("spec-case-duplicate")
        case_ids.add(case_id)
        _bounded_string(case["group"], f"{case_label}-group")
        _bounded_string(case["purpose"], f"{case_label}-purpose")
        baseline = case["baseline_case_id"]
        if baseline is not None:
            _bounded_string(baseline, f"{case_label}-baseline")
        if not isinstance(case["difference"], str):
            raise ContractError(f"{case_label}-difference-refused")
        cell = case["cell"]
        if not isinstance(cell, dict) or set(cell) != {"form_id", "coordinates"}:
            raise ContractError(f"{case_label}-cell-fields-refused")
        cell_id = _form_id(cell["form_id"], f"{case_label}-cell-id")
        if cell_id in cell_ids:
            raise ContractError("spec-cell-id-duplicate")
        cell_ids.add(cell_id)
        coordinates = _validate_coordinates(cell["coordinates"], f"{case_label}-cell")
        coordinate_key = (coordinates["x"], coordinates["y"])
        if coordinate_key in coordinates_seen:
            raise ContractError("spec-cell-coordinate-duplicate")
        coordinates_seen.add(coordinate_key)
        land_id = 0x500000 + index
        land = _validate_land(case["land"], labels, f"{case_label}-land", land_id)
        if land["presence"] == "present":
            parsed_land_id = _form_id(land["form_id"], f"{case_label}-land-id")
            if parsed_land_id in land_ids:
                raise ContractError("spec-land-id-duplicate")
            land_ids.add(parsed_land_id)
        neighbors = case["neighbors"]
        if not isinstance(neighbors, list) or len(neighbors) > 4:
            raise ContractError(f"{case_label}-neighbors-refused")
        normalized_neighbors: list[dict[str, Any]] = []
        for neighbor_index, neighbor in enumerate(neighbors):
            neighbor_cell_id = _form_id(neighbor.get("cell_form_id"), f"{case_label}-neighbor-{neighbor_index}-cell") if isinstance(neighbor, dict) else -1
            if neighbor_cell_id in cell_ids:
                raise ContractError("spec-cell-id-duplicate")
            cell_ids.add(neighbor_cell_id)
            normalized_neighbor = _validate_neighbor(
                neighbor,
                labels,
                f"{case_label}-neighbor-{neighbor_index}",
                0x510000 + index * 4 + neighbor_index,
            )
            neighbor_coord = normalized_neighbor["coordinates"]
            neighbor_key = (neighbor_coord["x"], neighbor_coord["y"])
            if neighbor_key in coordinates_seen:
                raise ContractError("spec-cell-coordinate-duplicate")
            coordinates_seen.add(neighbor_key)
            neighbor_land_id = _form_id(normalized_neighbor["land"]["form_id"], f"{case_label}-neighbor-land-id")
            if neighbor_land_id in land_ids:
                raise ContractError("spec-land-id-duplicate")
            land_ids.add(neighbor_land_id)
            normalized_neighbors.append(normalized_neighbor)
        request = _validate_request(case["request"], f"{case_label}-request", coordinates, layout)
        normalized_cases.append({
            "case_id": case_id,
            "group": case["group"],
            "cell": {"form_id": cell["form_id"], "coordinates": coordinates},
            "land": land,
            "neighbors": normalized_neighbors,
            "request": request,
            "baseline_case_id": baseline,
            "difference": case["difference"],
            "purpose": case["purpose"],
        })

    if tuple(case["case_id"] for case in normalized_cases) != REQUIRED_CASE_IDS:
        raise ContractError("spec-case-identity-refused")
    _validate_case_quality(normalized_cases)

    # Main logical cases get a guard-cell separation; the explicitly declared
    # adjacent support cell is exempt because it is part of that case.
    main_coordinates = [
        (case["cell"]["coordinates"]["x"], case["cell"]["coordinates"]["y"])
        for case in normalized_cases
    ]
    for index, left in enumerate(main_coordinates):
        for right in main_coordinates[index + 1:]:
            if max(abs(left[0] - right[0]), abs(left[1] - right[1])) < guard_cell_spacing:
                raise ContractError("spec-case-guard-separation-refused")

    if spec["repetition_count"] != 3 or spec["runtime_target_label"] != RUNTIME_TARGET or spec["production_sampler_changed"] is not False:
        raise ContractError("spec-runtime-boundary-refused")
    return spec


def load_spec() -> tuple[dict[str, Any], str]:
    payload = _read_held_file(SPEC_PATH, MAX_SPEC_BYTES)
    spec = _validate_spec(_unique_json(payload, "spec"))
    return spec, spec["fixture_sha256"]


def _expected_observation_fields() -> set[str]:
    return {
        "schema", "event", "contract", "runtime_target", "fixture_sha256",
        "artifact_id", "artifact_sha256", "run_id", "repetition", "case_id",
        "point_ordinal", "point_order", "query_position", "returned_label",
    }


def _validate_observation(record: dict[str, Any], spec: dict[str, Any]) -> tuple[str, int, str, int]:
    if set(record) != _expected_observation_fields():
        raise ContractError("observation-fields-refused")
    if record["schema"] != OBSERVATION_SCHEMA or record["event"] != OBSERVATION_EVENT or record["contract"] != CONTRACT:
        raise ContractError("observation-version-refused")
    binding = spec["artifact_binding"]
    if (
        record["runtime_target"] != spec["runtime_target_label"]
        or record["fixture_sha256"] != spec["fixture_sha256"]
        or record["artifact_id"] != binding["artifact_id"]
        or record["artifact_sha256"] != binding["artifact_sha256"]
    ):
        raise ContractError("observation-identity-refused")
    run_id = record["run_id"]
    if not isinstance(run_id, str) or not re.fullmatch(r"run-[0-9]{2}\Z", run_id):
        raise ContractError("observation-run-refused")
    repetition = _integer(record["repetition"], "observation-repetition", 1, spec["repetition_count"])
    if run_id != f"run-{repetition:02d}":
        raise ContractError("observation-run-identity-refused")
    cases = {case["case_id"]: case for case in spec["cases"]}
    case_id = record["case_id"]
    if not isinstance(case_id, str) or case_id not in cases:
        raise ContractError("observation-case-refused")
    case = cases[case_id]
    point_ordinal = _integer(record["point_ordinal"], "observation-point", 0, len(case["request"]["points"]) - 1)
    if record["point_order"] != case["request"]["point_order"] [point_ordinal] or record["query_position"] != case["request"]["points"][point_ordinal]:
        raise ContractError("observation-order-or-position-refused")
    if record["returned_label"] not in LABELS:
        raise ContractError("observation-label-refused")
    return run_id, repetition, case_id, point_ordinal


def _read_observations(payload: bytes, spec: dict[str, Any]) -> list[dict[str, Any]]:
    if len(payload) > MAX_OBSERVATION_BYTES:
        raise ContractError("observation-size-refused")
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise ContractError("observation-encoding-refused") from error
    lines = text.splitlines()
    if not lines or len(lines) > MAX_LINES or any(not line for line in lines):
        raise ContractError("observation-lines-refused")
    records: list[dict[str, Any]] = []
    seen: set[tuple[str, int, str, int]] = set()
    cases = {case["case_id"]: case for case in spec["cases"]}
    for line in lines:
        record = _unique_json(line.encode("ascii"), "observation")
        identity = _validate_observation(record, spec)
        if identity in seen:
            raise ContractError("observation-duplicate")
        seen.add(identity)
        records.append(record)
    expected_order = [
        (f"run-{repetition:02d}", repetition, case_id, point)
        for repetition in range(1, spec["repetition_count"] + 1)
        for case_id, case in cases.items()
        for point in range(len(case["request"]["points"]))
    ]
    observed_order = [
        (record["run_id"], record["repetition"], record["case_id"], record["point_ordinal"])
        for record in records
    ]
    if observed_order != expected_order or seen != set(expected_order):
        raise ContractError("observation-coverage-or-order-refused")
    by_point: dict[tuple[str, int], Any] = {}
    for record in records:
        key = (record["case_id"], record["point_ordinal"])
        previous = by_point.setdefault(key, record["returned_label"])
        if previous != record["returned_label"]:
            raise ContractError("observation-nonstable")
    return records


def _native_combined(payload: bytes) -> tuple[list[dict[str, Any]], dict[str, Any]]:
    """Validate a normalizer-produced native three-run envelope."""
    try:
        import normalize_land_texture_selection_v3 as normalizer
    except ModuleNotFoundError:
        normalizer_spec = importlib.util.spec_from_file_location(
            "normalize_land_texture_selection_v3",
            Path(__file__).with_name("normalize_land_texture_selection_v3.py"),
        )
        if normalizer_spec is None or normalizer_spec.loader is None:
            raise ContractError("native-normalizer-unavailable")
        normalizer = importlib.util.module_from_spec(normalizer_spec)
        normalizer_spec.loader.exec_module(normalizer)
    envelope = _unique_json(payload, "native-envelope")
    expected_fields = {
        "schema", "event", "contract", "evidence_origin", "native_execution",
        "runtime_target", "fixture_sha256", "artifact_id", "artifact_sha256",
        "run_count", "observation_count", "runs",
    }
    if set(envelope) != expected_fields:
        raise ContractError("native-envelope-fields-refused")
    if envelope.get("event") != normalizer.COMBINED_EVENT:
        raise ContractError("native-envelope-version-refused")
    combined = normalizer.combine_runs(envelope["runs"])
    if envelope != combined:
        raise ContractError("native-envelope-canonical-refused")
    records = [
        record
        for run in combined["runs"]
        for record in run["observations"]
    ]
    return records, envelope


def _classify_observations(
    records: list[dict[str, Any]],
    spec: dict[str, Any],
) -> tuple[list[dict[str, Any]], list[dict[str, Any]], bool, bool]:
    cases = {case["case_id"]: case for case in spec["cases"]}
    by_case_point: dict[tuple[str, int], list[Any]] = {}
    for record in records:
        key = (record["case_id"], record["point_ordinal"])
        by_case_point.setdefault(key, []).append(record["returned_label"])
    case_results: list[dict[str, Any]] = []
    all_stable = True
    all_null = True
    for case in spec["cases"]:
        point_results: list[dict[str, Any]] = []
        labels: list[Any] = []
        for ordinal in range(len(case["request"]["points"])):
            values = by_case_point[(case["case_id"], ordinal)]
            stable = len(values) == spec["repetition_count"] and len(set(values)) == 1
            label = values[0] if stable else None
            if not stable:
                all_stable = False
            if label is not None:
                all_null = False
            labels.append(label)
            point_results.append({
                "point_ordinal": ordinal,
                "classification": "stable-observed-label" if stable else "ambiguous",
                "observed_label": label,
            })
        case_stable = all(item["classification"] != "ambiguous" for item in point_results)
        distinct = {label for label in labels}
        if not case_stable:
            classification = "ambiguous"
        elif len(distinct) > 1:
            classification = "ordered-vector-observed"
        else:
            classification = "stable-observed-label"
        case_results.append({
            "case_id": case["case_id"],
            "group": case["group"],
            "classification": classification,
            "points": point_results,
        })
    groups: list[dict[str, Any]] = []
    for group in dict.fromkeys(case["group"] for case in spec["cases"]):
        members = [item for item in case_results if item["group"] == group]
        if all(item["classification"] != "ambiguous" for item in members):
            classification = "stable-observed-labels"
        else:
            classification = "ambiguous"
        groups.append({"group": group, "classification": classification})
    return case_results, groups, all_stable, all_null


def analyze_observations(payload: bytes | str) -> dict[str, Any]:
    spec, digest = load_spec()
    if isinstance(payload, str):
        try:
            payload = payload.encode("ascii")
        except UnicodeEncodeError as error:
            raise ContractError("observation-encoding-refused") from error
    native = False
    envelope: dict[str, Any] | None = None
    first_line = payload.lstrip().splitlines()[0] if payload.strip() else b""
    try:
        first_event = _unique_json(first_line, "observation").get("event")
    except ContractError:
        first_event = None
    if first_event == "land-texture-observation-combined-v3":
        records, envelope = _native_combined(payload)
        native = True
        # The normalizer has already checked exact coverage and order.  Keep
        # one final contract-level check here so analyzer callers cannot
        # bypass the ordinary v3 identity rules by supplying an envelope.
        records = _read_observations(
            b"\n".join(
                json.dumps(record, sort_keys=True, separators=(",", ":")).encode("ascii")
                for record in records
            ) + b"\n",
            spec,
        )
    else:
        records = _read_observations(payload, spec)
    case_results, groups, all_stable, all_null = _classify_observations(records, spec)
    if native:
        evidence_origin = "native-held-observation"
        status = "validated-native-observation-selection-unknown"
        native_execution: bool | None = True
    else:
        evidence_origin = "offline-held-observation"
        status = "validated-native-selection-unknown"
        native_execution = False
    decision_classification = (
        "ambiguous" if not all_stable or all_null else "stable-observed-labels"
    )
    return {
        "schema": OBSERVATION_SCHEMA,
        "event": ANALYSIS_EVENT,
        "status": status,
        "contract": CONTRACT,
        "fixture_sha256": digest,
        "artifact_id": spec["artifact_binding"]["artifact_id"],
        "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
        "runtime_target": spec["runtime_target_label"],
        "repetitions": spec["repetition_count"],
        "case_count": len(spec["cases"]),
        "observation_count": len(records),
        "evidence_origin": evidence_origin,
        "case_decisions": case_results,
        "group_decisions": groups,
        "decision": {
            "classification": decision_classification,
            "reason": "observed-labels-do-not-establish-selection-rule",
            "engine_rule_inferred": False,
        },
        "native_execution": native_execution,
        "production_sampler_changed": False,
    }


def preflight() -> dict[str, Any]:
    spec, digest = load_spec()
    return {
        "schema": SCHEMA,
        "event": EVENT,
        "status": "staging-candidate-native-observation-pending",
        "contract": CONTRACT,
        "fixture_sha256": digest,
        "artifact_id": spec["artifact_binding"]["artifact_id"],
        "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
        "artifact_size": spec["artifact_binding"]["artifact_size"],
        "case_count": len(spec["cases"]),
        "repetition_count": spec["repetition_count"],
        "synthetic_labels": [record["label"] for record in spec["synthetic_records"]],
        "native_execution": False,
        "production_sampler_changed": False,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preflight", action="store_true")
    parser.add_argument("--analyze", type=Path)
    args = parser.parse_args(argv)
    try:
        if args.analyze is not None:
            result = analyze_observations(_read_held_file(args.analyze, MAX_OBSERVATION_BYTES))
        else:
            result = preflight()
        print(json.dumps(result, sort_keys=True, separators=(",", ":")))
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, MemoryError, OverflowError):
        print("land texture v3 experiment refused: bounded-contract-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
