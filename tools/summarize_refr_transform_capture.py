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
from dataclasses import dataclass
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
NATIVE_COMPARATOR_ID = "native-refr-transform-f32-v1"
NUMERIC_DIAGNOSTIC_ID = "bounded-host-float64-diagnostic-v1"
F32_TINY_THRESHOLD_BITS = 0x39000000
F32_PI_OVER_2_BITS = 0x3FC90FDB
F32_INV_PI_BITS = 0x3EA2F983
F32_PI_SPLIT_BITS = (
    0x40490000,
    0x3A7DA000,
    0x34222000,
    0x2CB4611A,
)
F32_SIN_POLY_BITS = (
    0x362F0519,
    0xB94FBAF1,
    0x3C088773,
    0xBE2AAAA5,
)
F32_ONE_BITS = 0x3F800000
F32_ZERO_BITS = 0x00000000
F32_SIGN_MASK = 0x80000000
NATIVE_MAX_ABS_ARGUMENT = 10000.0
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


@dataclass(frozen=True)
class NativeTrigResult:
    supported: bool
    sin_bits: int | None = None
    cos_bits: int | None = None
    reason: str | None = None


@dataclass(frozen=True)
class NativeMatrixResult:
    supported: bool
    matrix_bits: tuple[int, ...] = ()
    reason: str | None = None


def _f32(value: float) -> float:
    """Round one Python value to IEEE binary32 without using libm."""
    try:
        return float_from_bits(float_bits(value))
    except OverflowError:
        return math.copysign(math.inf, value)


def round_nearest_even(value: float) -> int:
    """Round a finite binary32 value using the required ties-to-even rule."""
    if not math.isfinite(value):
        raise ValueError("round_nearest_even requires a finite value")
    return int(round(value))


_F32_TINY_THRESHOLD = float_from_bits(F32_TINY_THRESHOLD_BITS)
_F32_PI_OVER_2 = float_from_bits(F32_PI_OVER_2_BITS)
_F32_INV_PI = float_from_bits(F32_INV_PI_BITS)
_F32_PI_SPLITS = tuple(float_from_bits(bits) for bits in F32_PI_SPLIT_BITS)
_F32_SIN_POLY = tuple(float_from_bits(bits) for bits in F32_SIN_POLY_BITS)
_F32_ONE = float_from_bits(F32_ONE_BITS)
_F32_ZERO = float_from_bits(F32_ZERO_BITS)


def _native_reduce_sin_bits(value: float) -> int:
    t = _f32(value * _F32_INV_PI)
    n = round_nearest_even(t)
    nf = _f32(float(n))
    p0 = _f32(nf * _F32_PI_SPLITS[0])
    p1 = _f32(nf * _F32_PI_SPLITS[1])
    p2 = _f32(nf * _F32_PI_SPLITS[2])
    p3 = _f32(nf * _F32_PI_SPLITS[3])
    r0 = _f32(_f32(_f32(value - p0) - p1) - p2)
    r1 = _f32(r0 - p3)
    z = _f32(r0 * r0)
    p = _F32_SIN_POLY[0]
    p = _f32(p * z)
    p = _f32(p + _F32_SIN_POLY[1])
    p = _f32(p * z)
    p = _f32(p + _F32_SIN_POLY[2])
    p = _f32(p * z)
    p = _f32(p + _F32_SIN_POLY[3])
    p = _f32(p * z)
    p = _f32(p * r1)
    out = _f32(p + r1)
    return float_bits(out) ^ ((n << 31) & F32_SIGN_MASK)


def native_sin_cos_bits(angle_bits: int) -> NativeTrigResult:
    """Evaluate the bounded clean-room binary32 native helper contract."""
    try:
        bits = _u32(angle_bits, "angle_bits")
    except CaptureError as error:
        return NativeTrigResult(False, reason=str(error))
    value = float_from_bits(bits)
    if not math.isfinite(value):
        return NativeTrigResult(False, reason="nonfinite_input")
    if abs(value) < _F32_TINY_THRESHOLD:
        x_squared = _f32(value * value)
        half_x_squared = _f32(0.5 * x_squared)
        cosine = _f32(1.0 - half_x_squared)
        return NativeTrigResult(
            True,
            sin_bits=float_bits(value),
            cos_bits=float_bits(cosine),
        )
    cosine_lane = _f32(abs(value) + _F32_PI_OVER_2)
    for lane in (value, cosine_lane):
        if not math.isfinite(lane) or abs(lane) >= NATIVE_MAX_ABS_ARGUMENT:
            return NativeTrigResult(False, reason="argument_out_of_supported_domain")
    return NativeTrigResult(
        True,
        sin_bits=_native_reduce_sin_bits(value),
        cos_bits=_native_reduce_sin_bits(cosine_lane),
    )


def _native_matrix_multiply(
    left: tuple[tuple[float, ...], ...],
    right: tuple[tuple[float, ...], ...],
) -> tuple[tuple[float, ...], ...]:
    rows: list[tuple[float, ...]] = []
    for row in range(3):
        values: list[float] = []
        for column in range(3):
            first = _f32(left[row][0] * right[0][column])
            second = _f32(left[row][1] * right[1][column])
            third = _f32(left[row][2] * right[2][column])
            partial = _f32(first + second)
            values.append(_f32(partial + third))
        rows.append(tuple(values))
    return tuple(rows)


def _native_axis_matrix(
    axis: str, sin_bits: int, cos_bits: int
) -> tuple[tuple[float, ...], ...]:
    sine = float_from_bits(sin_bits)
    cosine = float_from_bits(cos_bits)
    negative_sine = _f32(-sine)
    if axis == "X":
        return (
            (_F32_ONE, _F32_ZERO, _F32_ZERO),
            (_F32_ZERO, cosine, negative_sine),
            (_F32_ZERO, sine, cosine),
        )
    if axis == "Y":
        return (
            (cosine, _F32_ZERO, sine),
            (_F32_ZERO, _F32_ONE, _F32_ZERO),
            (negative_sine, _F32_ZERO, cosine),
        )
    if axis == "Z":
        return (
            (cosine, negative_sine, _F32_ZERO),
            (sine, cosine, _F32_ZERO),
            (_F32_ZERO, _F32_ZERO, _F32_ONE),
        )
    raise ValueError("unknown matrix axis")


def native_matrix_bits(
    angle_bits: list[int] | tuple[int, int, int],
    order: str = "XYZ",
    signs: tuple[int, int, int] = (-1, -1, -1),
    transpose: bool = False,
) -> NativeMatrixResult:
    """Build one exact bounded native matrix candidate from three f32 angles."""
    if not isinstance(angle_bits, (list, tuple)) or len(angle_bits) != 3 or any(
        not isinstance(value, int) or isinstance(value, bool)
        or not 0 <= value <= 0xFFFFFFFF
        for value in angle_bits
    ):
        return NativeMatrixResult(False, reason="invalid_angle_bits")
    if sorted(order) != ["X", "Y", "Z"]:
        return NativeMatrixResult(False, reason="invalid_matrix_order")
    if any(sign not in (-1, 1) for sign in signs):
        return NativeMatrixResult(False, reason="invalid_matrix_signs")
    axes: dict[str, tuple[tuple[float, ...], ...]] = {}
    for index, axis in enumerate("XYZ"):
        signed_bits = angle_bits[index]
        if signs[index] == -1:
            signed_bits ^= F32_SIGN_MASK
        trig = native_sin_cos_bits(signed_bits)
        if not trig.supported:
            return NativeMatrixResult(False, reason=trig.reason)
        if trig.sin_bits is None or trig.cos_bits is None:
            return NativeMatrixResult(False, reason="missing_trig_output")
        axes[axis] = _native_axis_matrix(axis, trig.sin_bits, trig.cos_bits)
    # The captured native sequencing is right-associated.  This distinction
    # is observable in binary32 even though matrix multiplication is
    # algebraically associative over exact real values.
    tail = _native_matrix_multiply(axes[order[1]], axes[order[2]])
    matrix = _native_matrix_multiply(axes[order[0]], tail)
    if transpose:
        matrix = tuple(
            tuple(matrix[column][row] for column in range(3))
            for row in range(3)
        )
    return NativeMatrixResult(
        True,
        matrix_bits=tuple(float_bits(value) for row in matrix for value in row),
    )


def _axis(axis: str, angle: float) -> list[list[float]]:
    # This host-libm path is retained only for the bounded numeric diagnostic
    # and shape discriminator. It is never used by the promotion comparator.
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
    # Preserve the historical epsilon comparator as explicitly non-promotable
    # diagnostic output. Exact promotion uses _native_candidate_results below.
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


def _native_candidate_results(
    samples: list[dict[str, Any]],
) -> tuple[list[dict[str, Any]], bool, str | None]:
    """Compare all native-f32 variants, without a numeric approximation path."""
    if not samples:
        return [], False, "no_samples"
    for sample_index, sample in enumerate(samples):
        for angle_bits in sample["angle_bits"]:
            trig = native_sin_cos_bits(angle_bits)
            if not trig.supported:
                return [], False, f"sample_{sample_index}:{trig.reason}"

    results: dict[tuple[str, tuple[int, int, int], bool], dict[str, Any]] = {}
    orders = ("XYZ", "XZY", "YXZ", "YZX", "ZXY", "ZYX")
    for order in orders:
        for signs in ((x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)):
            for transpose in (False, True):
                exact = 0
                compared = 0
                for sample in samples:
                    expected = native_matrix_bits(
                        tuple(sample["angle_bits"]), order, signs, transpose
                    )
                    if not expected.supported:
                        return [], False, expected.reason
                    observed = sample["rotation_bits"]
                    exact += sum(
                        int(expected_bits == observed_bits)
                        for expected_bits, observed_bits in zip(
                            expected.matrix_bits, observed
                        )
                    )
                    compared += len(expected.matrix_bits)
                variant = (order, signs, transpose)
                alias = (order[::-1], tuple(-sign for sign in signs), not transpose)
                class_key = min(variant, alias)
                descriptor = {
                    "order": order,
                    "signs": list(signs),
                    "transpose": transpose,
                    "exact_matrix_bits": exact,
                    "compared_matrix_bits": compared,
                    "exact": exact == compared,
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
            (item["descriptor"] for item in alias_metrics),
            key=lambda item: (
                -item["exact_matrix_bits"],
                item["order"],
                item["signs"],
                item["transpose"],
            ),
        )
        exact_aliases = [item for item in result["aliases"] if item["exact"]]
        result["best_alias"] = best_alias
        result["exact_alias_count"] = len(exact_aliases)
        result["exact_aliases"] = exact_aliases
        result["exact_matrix_bits"] = best_alias["exact_matrix_bits"]
        result["compared_matrix_bits"] = alias_metrics[0]["compared_matrix_bits"]
        result["supported"] = True
    ordered.sort(key=lambda item: (
        -item["exact_matrix_bits"], item["class_id"]
    ))
    return ordered, True, None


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
    native_candidates, native_supported, native_reason = _native_candidate_results(
        semantic["samples"]
    )
    native_exact_admissible = [
        item for item in native_candidates
        if item["exact_matrix_bits"] == item["compared_matrix_bits"]
    ]
    native_unique = len(native_exact_admissible) == 1
    native_has_exact = bool(native_exact_admissible) and native_supported
    numeric_candidates = _candidate_results(semantic["samples"])
    numeric_admissible = [
        item for item in numeric_candidates if item["max_abs_error"] <= 2e-5
    ]
    native_gate = (
        agreement
        and status == "ready"
        and all(shape.values())
        and native_supported
        and native_unique
        and native_has_exact
        and all(
            record["direct_callee_complete"] is True
            and record["control_flow_complete"] is True
            and record["sample_selection_complete"] is True
            for record in validated
        )
    )
    native_best = native_candidates[0] if native_candidates else None
    numeric_best = numeric_admissible[0] if numeric_admissible else (
        numeric_candidates[0] if numeric_candidates else None
    )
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
            "comparator": NATIVE_COMPARATOR_ID,
            "supported": native_supported,
            "domain_reason": native_reason,
            "unique": native_unique,
            "exact": native_has_exact,
            "gate_satisfied": native_gate,
            "best": native_best,
            "admissible_count": len(native_exact_admissible),
            "admissible": native_exact_admissible[:16],
        },
        "comparator": {
            "id": NATIVE_COMPARATOR_ID,
            "supported": native_supported,
            "reason": native_reason,
            "sample_count": len(semantic["samples"]),
            "compared_matrix_bits": (
                len(semantic["samples"]) * 9 if native_supported else 0
            ),
            "exact_matrix_bits": (
                native_best["exact_matrix_bits"] if native_best else 0
            ),
            "all_matrix_bits_exact": bool(
                native_best
                and native_best["exact_matrix_bits"]
                == native_best["compared_matrix_bits"]
            ),
            "max_abs_error": (
                0.0
                if native_best
                and native_best["exact_matrix_bits"]
                == native_best["compared_matrix_bits"]
                else None
            ),
        },
        "numeric_diagnostic": {
            "id": NUMERIC_DIAGNOSTIC_ID,
            "promotion_eligible": False,
            "best": numeric_best,
            "admissible_count": len(numeric_admissible),
            "admissible": numeric_admissible[:16],
        },
        "promotion": {
            "gate_satisfied": native_gate,
            "comparator": NATIVE_COMPARATOR_ID,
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
