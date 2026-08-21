#!/usr/bin/env python3
"""Validate and compare private Skyrim TESObjectREFR transform captures.

The runner keeps executable bytes and logs under ``captures/private``.  This
tool emits only normalized range digests, float bit patterns, and observations;
it never copies raw code or private paths into its output.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import struct
import sys
from pathlib import Path
from typing import Any


SCHEMA = 2
EVENT = "refr-transform-capture"
RUNTIME = "1.6.1170.0"
ADDRESS_LIBRARY_ID = 19753
TARGET_RVA = 0x2E8890
EXPECTED_EXE_SHA256 = "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
EXPECTED_ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
FIXTURE_ID = "tamriel-cell-0000392c-transform-set-v1"
FIXTURE_CELL = 0x0000392C
LEGACY_FIXTURE_ID = "riverwood-loaded-reference-set-v1"
EXPECTED_SAMPLE_ANGLES: dict[int, tuple[int, int, int]] = {
    0x000FF3E0: (0x4039999A, 0x80000000, 0x00000000),
    0x000FF3E1: (0x00000000, 0x00000000, 0x00000000),
    0x000FF3F7: (0x80000000, 0x3F581A7A, 0x80000000),
    0x000FF3F8: (0x3D8E1200, 0xBBF1F041, 0x4096CBE4),
    0x000FF402: (0x00000000, 0x80000000, 0x3FC22734),
    0x00100591: (0x00000000, 0x80000000, 0x40AF7646),
}
MAX_SAMPLES = 512
MAX_CODE_RANGES = 65
MAX_CODE_RANGE_BYTES = 256 * 1024
MAX_CAPTURE_BYTES = 64 * 1024 * 1024
STATUSES = {"ready", "partial-code", "partial-samples", "unsupported"}
CAPTURE_KEYS = frozenset({
    "schema", "event", "status", "runtime", "executable_sha256",
    "address_library_sha256", "address_library_id", "target_rva",
    "process_token", "function_begin_rva", "function_end_rva",
    "direct_callee_complete", "control_flow_complete",
    "sample_selection_complete", "fixture_id", "fixture_cell",
    "code_ranges", "samples",
})
LEGACY_CAPTURE_KEYS = CAPTURE_KEYS - frozenset({"control_flow_complete"})
CODE_RANGE_KEYS = frozenset({
    "target_rva", "begin_rva", "end_rva", "size", "sha256", "module",
    "complete",
})
SAMPLE_KEYS = frozenset({
    "form_id", "form_type", "parent_cell", "angle_bits", "location_bits",
    "scale_bits", "translation_bits", "rotation_bits", "output_scale_bits",
})


class CaptureError(ValueError):
    """The private record cannot support a bounded transform conclusion."""


def _reject_unknown_keys(value: dict[str, Any], allowed: frozenset[str], field: str) -> None:
    unknown = sorted(set(value) - allowed)
    if unknown:
        raise CaptureError(f"{field} contains unknown keys: {', '.join(unknown)}")


def _require_keys(value: dict[str, Any], required: frozenset[str], field: str) -> None:
    missing = sorted(required - set(value))
    if missing:
        raise CaptureError(f"{field} is missing required keys: {', '.join(missing)}")


def _u32(value: Any, field: str) -> int:
    if not isinstance(value, int) or isinstance(value, bool) or not 0 <= value <= 0xFFFFFFFF:
        raise CaptureError(f"{field} is not a uint32 bit pattern")
    return value


def _array(value: Any, count: int, field: str) -> list[int]:
    if not isinstance(value, list) or len(value) != count:
        raise CaptureError(f"{field} must contain exactly {count} values")
    return [_u32(item, field) for item in value]


def float_from_bits(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits))[0]


def float_bits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


def _finite_bits(values: list[int], field: str) -> None:
    if any(not math.isfinite(float_from_bits(item)) for item in values):
        raise CaptureError(f"{field} contains a non-finite float")


def _digest(value: Any, field: str, required: bool = True) -> str:
    if not isinstance(value, str) or (required and len(value) != 64):
        raise CaptureError(f"{field} is not a SHA-256 digest")
    if value and (len(value) != 64 or any(c not in "0123456789abcdefABCDEF" for c in value)):
        raise CaptureError(f"{field} is not a SHA-256 digest")
    return value.lower()


def read_record(path: Path) -> dict[str, Any]:
    if not path.is_file() or path.is_symlink():
        raise CaptureError("capture path is not a regular file")
    try:
        if path.stat().st_size > MAX_CAPTURE_BYTES:
            raise CaptureError("capture exceeds the bounded input size")
        text = path.read_text(encoding="utf-8")
    except (OSError, UnicodeError) as error:
        raise CaptureError(f"capture cannot be read: {error}") from error
    records: list[dict[str, Any]] = []
    for line in text.splitlines():
        marker = '{"schema":'
        start = line.find(marker)
        if start < 0:
            continue
        try:
            value = json.loads(line[start:])
        except json.JSONDecodeError as error:
            raise CaptureError(f"malformed transform capture JSON: {error.msg}") from error
        if isinstance(value, dict) and value.get("event") == EVENT:
            records.append(value)
    if len(records) != 1:
        raise CaptureError("expected exactly one refr-transform-capture record")
    return records[0]


def _validate_code_ranges(record: dict[str, Any]) -> None:
    ranges = record.get("code_ranges")
    if not isinstance(ranges, list) or not ranges or len(ranges) > MAX_CODE_RANGES:
        raise CaptureError("code_ranges cardinality is outside the bounded contract")
    targets: set[int] = set()
    for item in ranges:
        if not isinstance(item, dict):
            raise CaptureError("code range is not an object")
        _reject_unknown_keys(item, CODE_RANGE_KEYS, "code range")
        target = item.get("target_rva")
        begin = item.get("begin_rva")
        end = item.get("end_rva")
        size = item.get("size")
        if not all(isinstance(v, int) and not isinstance(v, bool) for v in (target, begin, end, size)):
            raise CaptureError("code range bounds are not integers")
        if any(v < 0 for v in (target, begin, end, size)):
            raise CaptureError("code range bounds are negative")
        if target in targets:
            raise CaptureError("duplicate code-range target")
        targets.add(target)
        if not 0 < begin < end or end - begin != size or not 0 < size <= MAX_CODE_RANGE_BYTES:
            raise CaptureError("code range bounds are inconsistent")
        if not isinstance(item.get("module"), str) or not item["module"]:
            raise CaptureError("code range module is missing")
        if item["module"] != "SkyrimSE.exe":
            raise CaptureError("code range has the wrong module")
        _digest(item.get("sha256"), "code range sha256")
        if item.get("complete") not in (True, False):
            raise CaptureError("code range completeness is missing")
    target_range = next((item for item in ranges if item["target_rva"] == TARGET_RVA), None)
    if target_range is None or not target_range["begin_rva"] <= TARGET_RVA < target_range["end_rva"]:
        raise CaptureError("exact GetTransform range is missing or does not cover target")
    if target_range["module"] != "SkyrimSE.exe":
        raise CaptureError("exact GetTransform range has the wrong module")
    if record["function_begin_rva"] != target_range["begin_rva"] or record["function_end_rva"] != target_range["end_rva"]:
        raise CaptureError("function bounds disagree with exact code range")
    if record["status"] == "ready" and any(item["complete"] is not True for item in ranges):
        raise CaptureError("ready capture contains incomplete code range")
    if record["control_flow_complete"] is True and any(
        item["complete"] is not True for item in ranges
    ):
        raise CaptureError("control-flow completeness disagrees with code ranges")


def _validate_samples(
    record: dict[str, Any], *, legacy_fixture: bool = False
) -> list[dict[str, Any]]:
    values = record.get("samples")
    if not isinstance(values, list) or len(values) > MAX_SAMPLES:
        raise CaptureError("samples cardinality is outside the bounded contract")
    ids: set[int] = set()
    for sample in values:
        if not isinstance(sample, dict):
            raise CaptureError("sample is not an object")
        _reject_unknown_keys(sample, SAMPLE_KEYS, "sample")
        form_id = sample.get("form_id")
        if not isinstance(form_id, int) or not 0 < form_id <= 0xFFFFFFFF or form_id in ids:
            raise CaptureError("sample form identity is missing or duplicated")
        if not legacy_fixture and form_id not in EXPECTED_SAMPLE_ANGLES:
            raise CaptureError("sample form identity is not in the exact fixture set")
        ids.add(form_id)
        if sample.get("form_type") != 0x3D:
            raise CaptureError("sample form type is not a static REFR")
        if not isinstance(sample.get("parent_cell"), int) or not 0 < sample["parent_cell"] <= 0xFFFFFFFF:
            raise CaptureError("sample parent cell is missing")
        if sample["parent_cell"] != record["fixture_cell"]:
            raise CaptureError("sample parent cell disagrees with fixture")
        angle_bits = _array(sample.get("angle_bits"), 3, "angle_bits")
        if not legacy_fixture and tuple(angle_bits) != EXPECTED_SAMPLE_ANGLES[form_id]:
            raise CaptureError("sample angle bits disagree with exact fixture input")
        _finite_bits(angle_bits, "angle_bits")
        for field, count in (
            ("location_bits", 3),
            ("translation_bits", 3),
            ("rotation_bits", 9),
        ):
            bits = _array(sample.get(field), count, field)
            _finite_bits(bits, field)
        for field in ("scale_bits", "output_scale_bits"):
            bits = _u32(sample.get(field), field)
            _finite_bits([bits], field)
    if not legacy_fixture and record["sample_selection_complete"] and \
        ids != set(EXPECTED_SAMPLE_ANGLES):
        raise CaptureError("sample set disagrees with exact fixture set")
    return values


def validate_record(
    record: dict[str, Any], *, legacy_fixture: bool = False
) -> dict[str, Any]:
    if not isinstance(record, dict):
        raise CaptureError("capture record is not an object")
    _reject_unknown_keys(record, CAPTURE_KEYS, "capture")
    if record.get("schema") != SCHEMA or record.get("event") != EVENT:
        raise CaptureError("unsupported refr-transform capture schema")
    if record.get("status") not in STATUSES:
        raise CaptureError("capture status is not allowed")
    if record.get("runtime") != RUNTIME:
        raise CaptureError("wrong Skyrim runtime")
    if record.get("executable_sha256") != EXPECTED_EXE_SHA256:
        raise CaptureError("wrong Skyrim executable hash")
    if record.get("address_library_sha256") != EXPECTED_ADDRESS_LIBRARY_SHA256:
        raise CaptureError("wrong Address Library hash")
    if record.get("address_library_id") != ADDRESS_LIBRARY_ID or record.get("target_rva") != TARGET_RVA:
        raise CaptureError("wrong GetTransform Address Library identity")
    if not isinstance(record.get("process_token"), int) or record["process_token"] <= 0:
        raise CaptureError("missing process token")
    for field in ("function_begin_rva", "function_end_rva"):
        if not isinstance(record.get(field), int) or record[field] <= 0:
            raise CaptureError("function bounds are missing")
    if record["function_begin_rva"] >= record["function_end_rva"]:
        raise CaptureError("function bounds are reversed")
    if record.get("direct_callee_complete") not in (True, False):
        raise CaptureError("direct-callee completeness is missing")
    if record.get("control_flow_complete") not in (True, False):
        raise CaptureError("control-flow completeness is missing")
    if record.get("sample_selection_complete") not in (True, False):
        raise CaptureError("sample-selection completeness is missing")
    expected_fixture_id = LEGACY_FIXTURE_ID if legacy_fixture else FIXTURE_ID
    if record.get("fixture_id") != expected_fixture_id:
        raise CaptureError("unknown fixture identity")
    if not isinstance(record.get("fixture_cell"), int) or not 0 < record["fixture_cell"] <= 0xFFFFFFFF:
        raise CaptureError("fixture cell identity is missing")
    if not legacy_fixture and record["fixture_cell"] != FIXTURE_CELL:
        raise CaptureError("wrong transform fixture cell")
    _validate_code_ranges(record)
    samples = _validate_samples(record, legacy_fixture=legacy_fixture)
    if record["sample_selection_complete"] and record["status"] == "partial-samples":
        raise CaptureError("partial-samples status disagrees with sample selection")
    if not record["sample_selection_complete"] and record["status"] not in {
        "partial-samples", "unsupported"
    }:
        raise CaptureError("sample-selection failure has the wrong status")
    if record["status"] == "ready" and (
        not samples
        or record["direct_callee_complete"] is not True
        or record["control_flow_complete"] is not True
        or record["sample_selection_complete"] is not True
    ):
        raise CaptureError("ready capture lacks samples or complete direct callees")
    if "raw_bytes" in record or "code_bytes" in record:
        raise CaptureError("raw code is not an allowed public record field")
    return record


def migrate_legacy_schema_1_partial(record: dict[str, Any]) -> dict[str, Any]:
    """Convert one archived schema-1 record to explicitly partial schema 2.

    This is an opt-in compatibility boundary for the archived runs 7--9.  It
    accepts only the exact old top-level/nested field set and the known ready
    provenance.  The returned object is freshly projected, so private or
    diagnostic fields from a caller-owned record cannot enter the public
    summary.  No file is rewritten and the missing control-flow evidence is
    represented as false.
    """
    if not isinstance(record, dict):
        raise CaptureError("legacy capture record is not an object")
    _reject_unknown_keys(record, LEGACY_CAPTURE_KEYS, "legacy capture")
    _require_keys(record, LEGACY_CAPTURE_KEYS, "legacy capture")
    if record.get("schema") != 1:
        raise CaptureError("legacy import requires schema 1 records")
    if record.get("status") != "ready":
        raise CaptureError("legacy import requires the archived ready status")
    if record.get("direct_callee_complete") is not True:
        raise CaptureError("legacy import requires complete direct-callee evidence")
    if record.get("sample_selection_complete") is not True:
        raise CaptureError("legacy import requires complete sample-selection evidence")

    # Validate the old nested shape before projecting it.  In particular this
    # rejects raw_bytes/private_path/arbitrary objects rather than silently
    # carrying them into the migrated record.
    ranges = record.get("code_ranges")
    samples = record.get("samples")
    if not isinstance(ranges, list) or not ranges:
        raise CaptureError("legacy code_ranges are missing")
    if not isinstance(samples, list):
        raise CaptureError("legacy samples are missing")
    for item in ranges:
        if not isinstance(item, dict):
            raise CaptureError("legacy code range is not an object")
        _reject_unknown_keys(item, CODE_RANGE_KEYS, "legacy code range")
        _require_keys(item, CODE_RANGE_KEYS, "legacy code range")
        if item.get("complete") is not True:
            raise CaptureError("legacy import requires complete archived code ranges")
    for item in samples:
        if not isinstance(item, dict):
            raise CaptureError("legacy sample is not an object")
        _reject_unknown_keys(item, SAMPLE_KEYS, "legacy sample")
        _require_keys(item, SAMPLE_KEYS, "legacy sample")

    migrated = {
        key: record[key]
        for key in sorted(LEGACY_CAPTURE_KEYS)
    }
    migrated["schema"] = SCHEMA
    migrated["status"] = "partial-code"
    migrated["control_flow_complete"] = False
    migrated["code_ranges"] = [
        {key: item[key] for key in sorted(CODE_RANGE_KEYS)}
        for item in ranges
    ]
    migrated["samples"] = [
        {key: item[key] for key in sorted(SAMPLE_KEYS)}
        for item in samples
    ]
    return migrated


def _matrix_multiply(left: list[list[float]], right: list[list[float]]) -> list[list[float]]:
    return [
        [sum(left[row][k] * right[k][column] for k in range(3)) for column in range(3)]
        for row in range(3)
    ]


def _axis(axis: str, angle: float) -> list[list[float]]:
    s = math.sin(angle)
    c = math.cos(angle)
    if axis == "X":
        return [[1.0, 0.0, 0.0], [0.0, c, -s], [0.0, s, c]]
    if axis == "Y":
        return [[c, 0.0, s], [0.0, 1.0, 0.0], [-s, 0.0, c]]
    return [[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]]


def candidate_matrix(angles: list[float], order: str, signs: tuple[int, int, int], transpose: bool) -> list[list[float]]:
    factors = {
        "X": _axis("X", angles[0] * signs[0]),
        "Y": _axis("Y", angles[1] * signs[1]),
        "Z": _axis("Z", angles[2] * signs[2]),
    }
    matrix = factors[order[0]]
    for axis in order[1:]:
        matrix = _matrix_multiply(matrix, factors[axis])
    if transpose:
        matrix = [[matrix[column][row] for column in range(3)] for row in range(3)]
    return matrix


def _sample_shape(samples: list[dict[str, Any]]) -> dict[str, Any]:
    axes = {"x": False, "y": False, "z": False}
    identity = False
    noncommuting = False
    for sample in samples:
        angles = [float_from_bits(item) for item in sample["angle_bits"]]
        nonzero = [abs(value) > 1e-5 for value in angles]
        identity = identity or not any(nonzero)
        if sum(nonzero) == 1:
            axes["xyz"[nonzero.index(True)]] = True
        if all(abs(value) > 1e-3 for value in angles):
            first = candidate_matrix(angles, "ZYX", (1, 1, 1), False)
            other = candidate_matrix(angles, "XYZ", (1, 1, 1), False)
            difference = max(abs(first[row][column] - other[row][column]) for row in range(3) for column in range(3))
            noncommuting = noncommuting or difference > 1e-3
    return {
        "identity": identity,
        "axis_x": axes["x"],
        "axis_y": axes["y"],
        "axis_z": axes["z"],
        "noncommuting_xyz": noncommuting,
    }


def _candidate_results(samples: list[dict[str, Any]]) -> list[dict[str, Any]]:
    results: dict[tuple[str, tuple[int, int, int], bool], dict[str, Any]] = {}
    orders = ("XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX")
    for order in orders:
        for signs in ((x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)):
            for transpose in (False, True):
                worst = 0.0
                exact = 0
                compared = 0
                for sample in samples:
                    angles = [float_from_bits(item) for item in sample["angle_bits"]]
                    expected = candidate_matrix(angles, order, signs, transpose)
                    observed = [float_from_bits(item) for item in sample["rotation_bits"]]
                    for index, value in enumerate(value for row in expected for value in row):
                        delta = abs(float(value) - observed[index])
                        worst = max(worst, delta)
                        exact += int(float_bits(value) == sample["rotation_bits"][index])
                        compared += 1
                variant = (order, signs, transpose)
                alias = (order[::-1], tuple(-sign for sign in signs), not transpose)
                class_key = min(variant, alias)
                descriptor = {
                    "order": order,
                    "signs": list(signs),
                    "transpose": transpose,
                }
                result = results.get(class_key)
                if result is None:
                    result = {
                        "class_id": "{}:{}:{}".format(
                            class_key[0],
                            ",".join(str(sign) for sign in class_key[1]),
                            int(class_key[2]),
                        ),
                        "order": class_key[0],
                        "signs": list(class_key[1]),
                        "transpose": class_key[2],
                        "aliases": [],
                        "_alias_metrics": [],
                    }
                    results[class_key] = result
                result["aliases"].append(descriptor)
                result["_alias_metrics"].append({
                    "max_abs_error": worst,
                    "exact_matrix_bits": exact,
                    "compared_matrix_bits": compared,
                    "descriptor": descriptor,
                })
    ordered = list(results.values())
    for result in ordered:
        result["aliases"].sort(
            key=lambda item: (item["order"], item["signs"], item["transpose"])
        )
        alias_metrics = result.pop("_alias_metrics")
        best_alias = min(
            alias_metrics,
            key=lambda item: (
                item["max_abs_error"],
                -item["exact_matrix_bits"],
                item["descriptor"]["order"],
                item["descriptor"]["signs"],
                item["descriptor"]["transpose"],
            ),
        )
        result["max_abs_error"] = best_alias["max_abs_error"]
        result["exact_matrix_bits"] = max(
            item["exact_matrix_bits"] for item in alias_metrics
        )
        result["compared_matrix_bits"] = best_alias["compared_matrix_bits"]
    ordered.sort(key=lambda item: (
        item["max_abs_error"], -item["exact_matrix_bits"], item["class_id"]
    ))
    return ordered


def _semantic(record: dict[str, Any]) -> dict[str, Any]:
    ranges = [
        {key: item[key] for key in ("target_rva", "begin_rva", "end_rva", "size", "sha256", "module", "complete")}
        for item in sorted(record["code_ranges"], key=lambda item: item["target_rva"])
    ]
    return {
        "runtime": record["runtime"],
        "executable_sha256": record["executable_sha256"],
        "address_library_sha256": record["address_library_sha256"],
        "address_library_id": record["address_library_id"],
        "target_rva": record["target_rva"],
        "function_begin_rva": record["function_begin_rva"],
        "function_end_rva": record["function_end_rva"],
        "direct_callee_complete": record["direct_callee_complete"],
        "control_flow_complete": record["control_flow_complete"],
        "sample_selection_complete": record["sample_selection_complete"],
        "fixture_id": record["fixture_id"],
        "fixture_cell": record["fixture_cell"],
        "code_ranges": ranges,
        # Project the public sample schema instead of retaining caller-owned
        # dictionaries.  Validation rejects unknown keys today, while this
        # projection remains the containment boundary if the private capture
        # schema ever grows diagnostic fields such as raw_bytes/private_path.
        "samples": [
            {
                key: item[key]
                for key in sorted(SAMPLE_KEYS)
            }
            for item in sorted(record["samples"], key=lambda item: item["form_id"])
        ],
    }


def summarize_records(
    records: list[dict[str, Any]], *, legacy_schema_1_partial: bool = False
) -> dict[str, Any]:
    if len(records) != 3:
        raise CaptureError("exactly 3 fresh runs are required")
    if legacy_schema_1_partial:
        records = [migrate_legacy_schema_1_partial(record) for record in records]
    validated = [
        validate_record(record, legacy_fixture=legacy_schema_1_partial)
        for record in records
    ]
    tokens = [record["process_token"] for record in validated]
    if len(set(tokens)) != len(tokens):
        raise CaptureError("duplicate process/run token")
    semantic = _semantic(validated[0])
    agreement = all(_semantic(record) == semantic for record in validated[1:])
    if not agreement:
        raise CaptureError("normalized fields disagree across fresh runs")
    status = "ready" if agreement and all(record["status"] == "ready" for record in validated) else "inconclusive"
    shape = _sample_shape(semantic["samples"])
    candidates = _candidate_results(semantic["samples"]) if semantic["samples"] else []
    admissible = [item for item in candidates if item["max_abs_error"] <= 2e-5]
    unique = len(admissible) == 1
    exact_admissible = [
        item for item in admissible
        if item["exact_matrix_bits"] == item["compared_matrix_bits"]
    ]
    # A small numeric residual can identify a useful diagnostic candidate, but
    # it cannot promote a native convention. Promotion requires every
    # observed matrix bit to agree with the candidate formula exactly.
    exact = len(exact_admissible) == 1
    return {
        "schema": 2,
        "event": "refr-transform-summary",
        "agreement": agreement,
        "status": status,
        "run_count": 3,
        "fixture_id": semantic["fixture_id"],
        "runtime": semantic["runtime"],
        "address_library_id": semantic["address_library_id"],
        "target_rva": semantic["target_rva"],
        "function": {
            "begin_rva": semantic["function_begin_rva"],
            "end_rva": semantic["function_end_rva"],
            "code_ranges": semantic["code_ranges"],
        },
        "observation_shape": shape,
        "candidate": {
            "unique": unique,
            "exact": exact,
            "gate_satisfied": agreement and status == "ready" and all(shape.values()) and unique and exact,
            "best": admissible[0] if admissible else (candidates[0] if candidates else None),
            "admissible_count": len(admissible),
            "admissible": admissible[:16],
        },
        "sample_count": len(semantic["samples"]),
        "samples": semantic["samples"],
        "semantic_sha256": hashlib.sha256(json.dumps(semantic, sort_keys=True, separators=(",", ":")).encode("utf-8")).hexdigest(),
    }


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--legacy-schema-1-partial",
        action="store_true",
        help=(
            "explicitly migrate the archived bounded schema-1 shape in memory "
            "as partial-code evidence; never use for promotion"
        ),
    )
    parser.add_argument("captures", nargs=3, type=Path, metavar="CAPTURE.log")
    args = parser.parse_args(argv)
    try:
        result = summarize_records(
            [read_record(path) for path in args.captures],
            legacy_schema_1_partial=args.legacy_schema_1_partial,
        )
    except CaptureError as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
