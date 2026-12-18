#!/usr/bin/env python3
"""Offline contract for a future TES::GetLandTexture observation.

This module defines and validates a bounded, project-authored LAND fixture
matrix and a privacy-safe normalized observation envelope.  It deliberately
does not generate a plugin, call GetLandTexture, launch a process, read a
runtime installation, or implement a LAND sampler.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import stat
import sys
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC_PATH = pathlib.Path(__file__).with_name(
    "land_texture_selection_experiment_spec.json"
)
SCHEMA = 1
EVENT = "land-texture-selection-experiment"
OBSERVATION_SCHEMA = 1
OBSERVATION_EVENT = "land-texture-observation"
ANALYSIS_EVENT = "land-texture-selection-analysis"
CONTRACT = "ogc-land-texture-selection-fixture-v1"
RUNTIME_TARGET = "future-authorized-skyrim-runtime"
MAX_SPEC_BYTES = 64 * 1024
MAX_OBSERVATION_BYTES = 128 * 1024
MAX_CASES = 32
MAX_POINTS_PER_CASE = 5
MAX_LINES = 512
MAX_STRING = 160
MAX_PROVENANCE_STRING = 512
LABELS = ("K0", "K1", "K2", None)
RUN_ID_PATTERN = re.compile(r"run-[0-9]{2}\Z")
_DESCRIPTOR_PARENT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+$")
POSITION_KEYS = ("x", "y", "z")


class ContractError(ValueError):
    """The held public experiment contract is not satisfied."""


def _read_exact(fd: int, size: int) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, min(1024 * 1024, remaining))
        if not chunk:
            raise ContractError("short-read")
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise ContractError("file-grew")
    return b"".join(chunks)


def _read_held_file(path: pathlib.Path, maximum: int) -> bytes:
    """Read one bounded regular file without following its final symlink."""

    parent_fd = fd = -1
    try:
        descriptor_parent = _DESCRIPTOR_PARENT.fullmatch(str(path.parent))
        if descriptor_parent:
            parent = path.parent
            parent_info = os.stat(parent)
            parent_flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC
        else:
            parent = path.parent.resolve(strict=True)
            parent_info = None
            parent_flags = (os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC |
                            getattr(os, "O_NOFOLLOW", 0))
        parent_fd = os.open(parent, parent_flags)
        parent_info = os.fstat(parent_fd)
        if (
            not stat.S_ISDIR(parent_info.st_mode)
            or parent_info.st_uid != os.getuid()
            or stat.S_IMODE(parent_info.st_mode) & 0o022
        ):
            raise ContractError("file-parent-refused")
        fd = os.open(
            path.name,
            os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=parent_fd,
        )
        before = os.fstat(fd)
        if (
            not stat.S_ISREG(before.st_mode)
            or before.st_uid != os.getuid()
            or stat.S_IMODE(before.st_mode) & 0o022
            or not 1 <= before.st_size <= maximum
        ):
            raise ContractError("file-identity-refused")
        payload = _read_exact(fd, before.st_size)
        after = os.fstat(fd)
        identity = ("st_dev", "st_ino", "st_size", "st_mtime_ns", "st_ctime_ns")
        if any(getattr(before, field) != getattr(after, field) for field in identity):
            raise ContractError("held-file-replaced")
        entry = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
        if (
            stat.S_ISLNK(entry.st_mode)
            or (entry.st_dev, entry.st_ino, entry.st_size)
            != (before.st_dev, before.st_ino, before.st_size)
        ):
            raise ContractError("file-entry-changed")
        return payload
    except OSError as error:
        raise ContractError("file-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def _unique_json(payload: bytes, error_prefix: str) -> dict[str, Any]:
    def hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        value: dict[str, Any] = {}
        for key, item in pairs:
            if key in value:
                raise ContractError(f"{error_prefix}-duplicate-key")
            value[key] = item
        return value

    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=hook)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ContractError(f"{error_prefix}-json-refused") from error
    if not isinstance(value, dict):
        raise ContractError(f"{error_prefix}-object-refused")
    return value


def _bounded_string(value: Any, label: str, maximum: int = MAX_STRING) -> str:
    if not isinstance(value, str) or not value or len(value) > maximum:
        raise ContractError(f"{label}-string-refused")
    try:
        value.encode("ascii")
    except UnicodeEncodeError as error:
        raise ContractError(f"{label}-encoding-refused") from error
    return value


def _position(value: Any, label: str) -> dict[str, str]:
    if not isinstance(value, dict) or set(value) != set(POSITION_KEYS):
        raise ContractError(f"{label}-position-refused")
    result: dict[str, str] = {}
    for axis in POSITION_KEYS:
        coordinate = value[axis]
        if (
            not isinstance(coordinate, str)
            or not re.fullmatch(r"-?[0-9]{1,6}(?:\.[0-9]{1,6})?", coordinate)
        ):
            raise ContractError(f"{label}-coordinate-refused")
        result[axis] = coordinate
    return result


def _canonical_without_hash(spec: dict[str, Any]) -> bytes:
    payload = dict(spec)
    payload.pop("fixture_sha256", None)
    return json.dumps(payload, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def _validate_spec(spec: dict[str, Any]) -> dict[str, Any]:
    expected = {
        "schema",
        "event",
        "contract",
        "fixture_sha256",
        "provenance",
        "synthetic_records",
        "layout",
        "cases",
        "repetition_count",
        "runtime_target_label",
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
    if not isinstance(spec["fixture_sha256"], str) or not re.fullmatch(
        r"[0-9a-f]{64}", spec["fixture_sha256"]
    ):
        raise ContractError("spec-hash-format-refused")
    if spec["fixture_sha256"] != hashlib.sha256(_canonical_without_hash(spec)).hexdigest():
        raise ContractError("spec-hash-refused")
    provenance = spec["provenance"]
    if not isinstance(provenance, dict) or set(provenance) != {
        "owner", "assets", "native_execution", "source_evidence"
    } or provenance["owner"] != "project-authored" or provenance["assets"] != "none" or provenance["native_execution"] is not False:
        raise ContractError("spec-provenance-refused")
    _bounded_string(
        provenance["source_evidence"],
        "spec-source-evidence",
        MAX_PROVENANCE_STRING,
    )
    records = spec["synthetic_records"]
    if not isinstance(records, list) or len(records) != 3:
        raise ContractError("spec-record-count-refused")
    labels: list[str] = []
    for index, record in enumerate(records):
        if not isinstance(record, dict) or set(record) != {
            "label", "kind", "role", "project_local_id"
        }:
            raise ContractError(f"spec-record-{index}-fields-refused")
        label = _bounded_string(record["label"], f"spec-record-{index}-label")
        if label not in ("K0", "K1", "K2") or label in labels:
            raise ContractError("spec-record-label-refused")
        labels.append(label)
        if record["kind"] != "LTEX":
            raise ContractError("spec-record-kind-refused")
        _bounded_string(record["role"], f"spec-record-{index}-role")
        if not re.fullmatch(r"0x[0-9A-F]{6}", record["project_local_id"]):
            raise ContractError("spec-record-id-refused")
    layout = spec["layout"]
    if not isinstance(layout, dict) or set(layout) != {
        "coordinate_units", "alpha_grid_boundary", "quadrant_boundary",
        "cell_boundary", "point_order"
    } or layout["coordinate_units"] != "project-normalized-world-units" or layout["alpha_grid_boundary"] != 128 or layout["quadrant_boundary"] != 2048 or layout["cell_boundary"] != 4096 or layout["point_order"] != ["center", "+x", "-x", "+y", "-y"]:
        raise ContractError("spec-layout-refused")
    cases = spec["cases"]
    if not isinstance(cases, list) or not 1 <= len(cases) <= MAX_CASES:
        raise ContractError("spec-case-count-refused")
    case_ids: set[str] = set()
    for index, case in enumerate(cases):
        if not isinstance(case, dict) or set(case) != {
            "case_id", "group", "fixture", "request", "purpose"
        }:
            raise ContractError(f"spec-case-{index}-fields-refused")
        case_id = _bounded_string(case["case_id"], f"spec-case-{index}-id")
        if case_id in case_ids:
            raise ContractError("spec-case-duplicate")
        case_ids.add(case_id)
        _bounded_string(case["group"], f"spec-case-{index}-group")
        _bounded_string(case["purpose"], f"spec-case-{index}-purpose")
        fixture = case["fixture"]
        if not isinstance(fixture, dict) or set(fixture) != {
            "land", "alpha_profile", "serialized_order", "duplicate_records",
            "duplicate_vertices", "texture_reference", "base_reference"
        }:
            raise ContractError(f"spec-case-{index}-fixture-refused")
        if fixture["land"] not in ("present", "missing") or fixture["alpha_profile"] not in (
            "zero", "full", "single-vertex", "equal-layer", "boundary"
        ):
            raise ContractError(f"spec-case-{index}-fixture-values-refused")
        order = fixture["serialized_order"]
        if not isinstance(order, list) or not 1 <= len(order) <= 3 or any(label not in labels for label in order) or len(set(order)) != len(order):
            raise ContractError(f"spec-case-{index}-serialized-order-refused")
        if not isinstance(fixture["duplicate_records"], bool) or not isinstance(fixture["duplicate_vertices"], bool):
            raise ContractError(f"spec-case-{index}-duplicate-flags-refused")
        if fixture["texture_reference"] not in ("present", "null") or fixture["base_reference"] not in ("present", "null"):
            raise ContractError(f"spec-case-{index}-reference-refused")
        request = case["request"]
        if not isinstance(request, dict) or set(request) != {
            "mode", "point_order", "points"
        } or request["mode"] not in ("center-only", "cross-five"):
            raise ContractError(f"spec-case-{index}-request-refused")
        point_order = request["point_order"]
        points = request["points"]
        expected_order = ["center"] if request["mode"] == "center-only" else list(layout["point_order"])
        if point_order != expected_order or not isinstance(points, list) or len(points) != len(expected_order) or len(points) > MAX_POINTS_PER_CASE:
            raise ContractError(f"spec-case-{index}-point-order-refused")
        for point_index, point in enumerate(points):
            _position(point, f"spec-case-{index}-point-{point_index}")
    if spec["repetition_count"] != 3 or spec["runtime_target_label"] != RUNTIME_TARGET or spec["production_sampler_changed"] is not False:
        raise ContractError("spec-runtime-boundary-refused")
    return spec


def load_spec() -> tuple[dict[str, Any], str]:
    payload = _read_held_file(SPEC_PATH, MAX_SPEC_BYTES)
    spec = _validate_spec(_unique_json(payload, "spec"))
    return spec, spec["fixture_sha256"]


def _expected_observation_fields() -> set[str]:
    return {
        "schema",
        "event",
        "runtime_target",
        "fixture_sha256",
        "run_id",
        "repetition",
        "case_id",
        "point_ordinal",
        "point_order",
        "query_position",
        "returned_label",
    }


def _case_map(spec: dict[str, Any]) -> dict[str, dict[str, Any]]:
    return {case["case_id"]: case for case in spec["cases"]}


def _validate_observation(record: dict[str, Any], spec: dict[str, Any]) -> tuple[str, int, str, int]:
    if set(record) != _expected_observation_fields():
        raise ContractError("observation-fields-refused")
    if (
        not isinstance(record["schema"], int)
        or isinstance(record["schema"], bool)
        or record["schema"] != OBSERVATION_SCHEMA
        or record["event"] != OBSERVATION_EVENT
    ):
        raise ContractError("observation-version-refused")
    if record["runtime_target"] != spec["runtime_target_label"] or record["fixture_sha256"] != spec["fixture_sha256"]:
        raise ContractError("observation-identity-refused")
    run_id = record["run_id"]
    if not isinstance(run_id, str) or not RUN_ID_PATTERN.fullmatch(run_id):
        raise ContractError("observation-run-refused")
    repetition = record["repetition"]
    if isinstance(repetition, bool) or not isinstance(repetition, int) or not 1 <= repetition <= spec["repetition_count"]:
        raise ContractError("observation-repetition-refused")
    if run_id != f"run-{repetition:02d}":
        raise ContractError("observation-run-identity-refused")
    case_id = record["case_id"]
    cases = _case_map(spec)
    if not isinstance(case_id, str) or case_id not in cases:
        raise ContractError("observation-case-refused")
    case = cases[case_id]
    point_ordinal = record["point_ordinal"]
    if isinstance(point_ordinal, bool) or not isinstance(point_ordinal, int) or not 0 <= point_ordinal < len(case["request"]["points"]):
        raise ContractError("observation-point-refused")
    expected_order = case["request"]["point_order"][point_ordinal]
    if record["point_order"] != expected_order or record["query_position"] != case["request"]["points"][point_ordinal]:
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
    for line in lines:
        record = _unique_json(line.encode("ascii"), "observation")
        identity = _validate_observation(record, spec)
        if identity in seen:
            raise ContractError("observation-duplicate")
        seen.add(identity)
        records.append(record)
    cases = _case_map(spec)
    expected_order = [
        (f"run-{repetition:02d}", repetition, case_id, point)
        for repetition in range(1, spec["repetition_count"] + 1)
        for case_id, case in cases.items()
        for point in range(len(case["request"]["points"]))
    ]
    expected = set(expected_order)
    observed_order = [
        (record["run_id"], record["repetition"], record["case_id"], record["point_ordinal"])
        for record in records
    ]
    if observed_order != expected_order:
        raise ContractError("observation-order-refused")
    if set(observed_order) != expected:
        raise ContractError("observation-coverage-refused")
    observed = seen
    if observed != expected:
        raise ContractError("observation-coverage-refused")
    if len({record["run_id"] for record in records}) != spec["repetition_count"]:
        raise ContractError("observation-run-identity-refused")
    by_point: dict[tuple[str, int], Any] = {}
    for record in records:
        key = (record["case_id"], record["point_ordinal"])
        value = record["returned_label"]
        previous = by_point.setdefault(key, value)
        if previous != value:
            raise ContractError("observation-nonstable")
    return records


def _labels(records: list[dict[str, Any]], case_id: str) -> list[Any]:
    selected = [record for record in records if record["case_id"] == case_id]
    by_point: dict[int, Any] = {}
    for record in selected:
        by_point[record["point_ordinal"]] = record["returned_label"]
    return [by_point[index] for index in sorted(by_point)]


def _decision(case_group: str, classification: str, **values: Any) -> dict[str, Any]:
    result: dict[str, Any] = {
        "group": case_group,
        "classification": classification,
    }
    result.update(values)
    return result


def analyze_observations(payload: bytes | str) -> dict[str, Any]:
    spec, digest = load_spec()
    if isinstance(payload, str):
        payload = payload.encode("ascii")
    records = _read_observations(payload, spec)
    runs = sorted({record["run_id"] for record in records})
    labels = lambda case_id: _labels(records, case_id)

    base = labels("base-only-zero-alpha")[0]
    null_texture = labels("null-texture-reference")[0]
    zero = labels("base-only-zero-alpha")[0]
    full = labels("full-alpha")[0]
    tie_forward = labels("equal-layer-tie-forward")[0]
    tie_reverse = labels("equal-layer-tie-reversed-serialized-order")[0]
    quadrant = labels("quadrant-boundary-cross-five")
    boundary = labels("alpha-grid-boundary")
    cell = labels("adjacent-cell-boundary")
    duplicate_btxt = labels("duplicate-btxt-atxt")[0]
    duplicate_vtxt = labels("duplicate-vtxt")[0]
    missing_land = labels("missing-land")[0]
    no_base = labels("no-base-reference")[0]
    cross_case = "quadrant-boundary-cross-five"
    vector = labels(cross_case)
    decisions = [
        _decision(
            "base-vs-null-zero-alpha",
            "distinguishable" if base != null_texture else "ambiguous",
            base_label=base,
            null_label=null_texture,
        ),
        _decision(
            "alpha-consideration",
            "label-changes" if zero != full else "ambiguous",
            zero_alpha_label=zero,
            full_alpha_label=full,
        ),
        _decision(
            "equal-layer-tie-order",
            "serialized-order-sensitive" if tie_forward != tie_reverse else "same-label-under-reversal",
            forward_label=tie_forward,
            reversed_label=tie_reverse,
        ),
        _decision(
            "alpha-grid-boundary-ownership",
            "three-point-vector-observed" if len({boundary[0], boundary[1], boundary[2]}) == 3 else "ambiguous",
            at=boundary[0],
            above=boundary[1],
            below=boundary[2],
        ),
        _decision(
            "quadrant-boundary-ownership",
            "ordered-vector-observed",
            labels=quadrant,
            null_positions=[index for index, label in enumerate(quadrant) if label is None],
        ),
        _decision(
            "cell-boundary-ownership",
            "ordered-vector-observed",
            labels=cell,
            null_positions=[index for index, label in enumerate(cell) if label is None],
        ),
        _decision(
            "duplicate-record-response",
            "btxt-atxt-differs-from-baseline" if duplicate_btxt != full else "same-label-as-baseline",
            duplicate_btxt_atxt=duplicate_btxt,
            baseline=full,
        ),
        _decision(
            "duplicate-vtxt-response",
            "vtxt-differs-from-baseline" if duplicate_vtxt != full else "same-label-as-baseline",
            duplicate_vtxt=duplicate_vtxt,
            baseline=full,
        ),
        _decision(
            "missing-or-null-input",
            "null-label-observed"
            if missing_land is None and no_base is None
            else "non-null-label-observed",
            missing_land=missing_land,
            no_base_reference=no_base,
        ),
        _decision(
            "ordered-five-point-vector",
            "ordered-vector-observed",
            case_id=cross_case,
            labels=vector,
            null_positions=[index for index, label in enumerate(vector) if label is None],
        ),
    ]
    return {
        "schema": OBSERVATION_SCHEMA,
        "event": ANALYSIS_EVENT,
        "status": "ready",
        "fixture_sha256": digest,
        "runtime_target": spec["runtime_target_label"],
        "repetitions": spec["repetition_count"],
        "runs": runs,
        "case_count": len(spec["cases"]),
        "observation_count": len(records),
        "decisions": decisions,
        "native_execution": False,
        "production_sampler_changed": False,
    }


def preflight() -> dict[str, Any]:
    spec, digest = load_spec()
    return {
        "schema": SCHEMA,
        "event": EVENT,
        "status": "fixture-defined-native-observation-pending",
        "contract": CONTRACT,
        "fixture_sha256": digest,
        "case_count": len(spec["cases"]),
        "repetition_count": spec["repetition_count"],
        "synthetic_labels": [record["label"] for record in spec["synthetic_records"]],
        "native_execution": False,
        "production_sampler_changed": False,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preflight", action="store_true")
    parser.add_argument("--analyze", type=pathlib.Path)
    args = parser.parse_args(argv)
    try:
        if args.analyze is not None:
            result = analyze_observations(_read_held_file(args.analyze, MAX_OBSERVATION_BYTES))
        else:
            result = preflight()
        print(json.dumps(result, sort_keys=True, separators=(",", ":")))
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError):
        print("land texture experiment refused: bounded-contract-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
