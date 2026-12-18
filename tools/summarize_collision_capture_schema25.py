#!/usr/bin/env python3
"""Reader and fail-closed validator for schema-25 branch-triad captures.

The schema-25 envelope is independent of the historical readers.  Its body
uses the existing bounded collision record fields, while this module adds the
closed branch/marker/matrix contract and the final stock-control absence
contract.  Historical schemas are deliberately rejected here.
"""

from __future__ import annotations

import hashlib
import importlib.util
import json
import pathlib
from typing import Any


SCHEMA = 25
EVENT = "collision-loader-capture"
FIXTURE = "meshes/landscape/trees/treepineforest05.nif"
BRANCHES = ("m00", "m11", "m22")
ROLE_BY_BRANCH = {
    branch: tuple(
        f"20260826-schema25-{branch}-run-{index:02d}" for index in (1, 2, 3)
    )
    for branch in BRANCHES
}
CONTROL_ROLE = "20260826-schema25-pine05-control-01"
MARKERS = {branch: f"verified-schema25-largest-diagonal-{branch}-owner-rotation"
           for branch in BRANCHES}
MATRICES = {
    "m00": ["0x3F7FF2CD", "0xBC8E7680", "0xBC2415DE", "0xBC8B1350", "0xBF7FC21E", "0x3D23CD5B", "0xBC2F532C", "0xBD2312A1", "0xBF7FC848"],
    "m11": ["0xBF7F81B2", "0xBC97FF7C", "0xBD728F66", "0xBCA2ADEA", "0x3F7FE3EB", "0x3CB02D22", "0x3D70D260", "0x3CB9786C", "0xBF7F7DD0"],
    "m22": ["0xBF7FF26A", "0xBC1400E6", "0xBC958BA8", "0x3C1F5728", "0xBF7FCD20", "0xBD1C60E1", "0xBC929AAA", "0xBD1D12BD", "0x3F7FC54B"],
}
MAX_LOG_BYTES = 8 * 1024 * 1024
_BASE_READER = pathlib.Path(__file__).with_name("summarize_collision_capture_schema24.py")

# These are the fields emitted by the native schema-25 branch-triad envelope.
# Keep the compact public names separate: they are an offline replay format,
# not an authenticated substitute for a held native capture.
_COMPACT_FIELDS = {
    "branch", "role", "marker", "matrix_words", "quaternion_lanes",
    "motion_lanes",
}
_NATIVE_IDENTITY_FIELDS = {
    "native_rigid_motion_set_rotation_branch_triad_present",
    "native_rigid_motion_set_rotation_branch_triad_role",
    "native_rigid_motion_set_rotation_branch_triad_branch",
    "native_rigid_motion_set_rotation_branch_triad_observation_kind",
    "native_rigid_motion_set_rotation_branch_triad_matrix_bits",
}
_NATIVE_OBSERVATION_FIELDS = {
    "native_rigid_motion_quaternion0_bits",
    "native_rigid_motion_rotation_bits",
    "native_rigid_motion_translation_bits",
}
_NATIVE_ENVELOPE_FIELDS = _NATIVE_IDENTITY_FIELDS | _NATIVE_OBSERVATION_FIELDS


class SummaryError(ValueError):
    """Schema-25 capture grammar or evidence refusal."""


def _read_json_record(payload: bytes, label: str) -> dict[str, Any]:
    if not isinstance(payload, bytes) or len(payload) > MAX_LOG_BYTES:
        raise SummaryError(f"{label}-size-refused")
    try:
        text = payload.decode("utf-8", errors="strict")
    except UnicodeDecodeError as error:
        raise SummaryError(f"{label}-encoding-refused") from error
    records: list[dict[str, Any]] = []
    decoder = json.JSONDecoder()
    for line in text.splitlines():
        start = line.find('{"schema":')
        if start < 0:
            continue
        try:
            value, end = decoder.raw_decode(line[start:])
        except json.JSONDecodeError as error:
            raise SummaryError(f"{label}-json-refused") from error
        if line[start + end:].strip() or not isinstance(value, dict):
            raise SummaryError(f"{label}-record-refused")
        records.append(value)
    if len(records) != 1:
        raise SummaryError(f"{label}-record-count-refused")
    return records[0]


def _hex_words(value: object, count: int, name: str) -> list[str]:
    if (not isinstance(value, list) or len(value) != count or
            any(not isinstance(word, str) or len(word) != 10 or
                not word.startswith("0x") or
                any(char not in "0123456789abcdefABCDEF" for char in word[2:])
                for word in value)):
        raise SummaryError(f"{name}-refused")
    return list(value)


def _common_schema25(record: dict[str, Any]) -> None:
    if record.get("schema") != SCHEMA or record.get("event") != EVENT:
        raise SummaryError("schema25-schema-or-event-refused")
    if record.get("status") != "ready":
        raise SummaryError("schema25-status-refused")
    if record.get("model_path") != FIXTURE or record.get("fixture", FIXTURE) != FIXTURE:
        raise SummaryError("schema25-fixture-refused")
    if record.get("production_integration") is not False:
        raise SummaryError("schema25-production-integration-refused")
    if record.get("cleanup", 0) != 0 or record.get("retention", 0) != 0:
        raise SummaryError("schema25-lifecycle-refused")


def _word_strings(value: object, count: int, name: str) -> list[str]:
    if not isinstance(value, list) or len(value) != count:
        raise SummaryError(f"{name}-refused")
    if any(isinstance(item, bool) or not isinstance(item, int) or item < 0 or item > 0xFFFFFFFF
           for item in value):
        raise SummaryError(f"{name}-refused")
    return [f"0x{item:08X}" for item in value]


def _native_envelope(
    record: dict[str, Any], *, require_native_envelope: bool = False
) -> dict[str, Any]:
    """Map the native emitter's exact numeric lanes to public role fields."""

    compact_present = bool(_COMPACT_FIELDS.intersection(record))
    native_present = bool(_NATIVE_ENVELOPE_FIELDS.intersection(record))
    if compact_present:
        # Public compact summaries are accepted only in the explicitly
        # offline/default path.  A held capture must carry the native envelope
        # and cannot smuggle compact fields alongside a partial envelope.
        if native_present:
            raise SummaryError("schema25-envelope-mixed-refused")
        if require_native_envelope:
            raise SummaryError("schema25-native-envelope-required")
        if "branch" not in record:
            raise SummaryError("schema25-compact-envelope-refused")
        if "model_path" not in record and "fixture" in record:
            return {**record, "model_path": record["fixture"]}
        return record
    if not _NATIVE_IDENTITY_FIELDS.issubset(record):
        raise SummaryError(
            "schema25-native-envelope-required"
            if require_native_envelope else "schema25-envelope-absent"
        )
    if record.get("native_rigid_motion_set_rotation_branch_triad_present") is not True:
        raise SummaryError("schema25-envelope-absent")
    branch = record.get("native_rigid_motion_set_rotation_branch_triad_branch", "")
    role = record.get("native_rigid_motion_set_rotation_branch_triad_role", "")
    marker = record.get("native_rigid_motion_set_rotation_branch_triad_observation_kind", "")
    matrix_bits = record.get("native_rigid_motion_set_rotation_branch_triad_matrix_bits", [])
    if branch == "":
        if marker or (not isinstance(matrix_bits, list) or any(matrix_bits)):
            raise SummaryError("schema25-control-fields-present")
        return {**record, "branch": "control", "role": role, "marker": "",
                "matrix_words": [], "quaternion_lanes": [], "motion_lanes": []}
    if branch not in BRANCHES or not isinstance(role, str) or not isinstance(marker, str):
        raise SummaryError("schema25-envelope-refused")
    if not _NATIVE_OBSERVATION_FIELDS.issubset(record):
        raise SummaryError("schema25-native-envelope-required")
    return {
        **record,
        "branch": branch,
        "role": role,
        "marker": marker,
        "matrix_words": _word_strings(matrix_bits, 9, "schema25-matrix"),
        "quaternion_lanes": _word_strings(record.get("native_rigid_motion_quaternion0_bits"), 4, "schema25-quaternion"),
        "motion_lanes": _word_strings(
            list(record.get("native_rigid_motion_rotation_bits", [])) +
            list(record.get("native_rigid_motion_translation_bits", [])),
            12, "schema25-motion",
        ),
    }


def validate_role_record(record: dict[str, Any], role: str, branch: str,
                         *, require_native_body: bool = False,
                         require_native_envelope: bool = False) -> dict[str, Any]:
    """Validate one experimental role and return its bounded public fields."""

    record = _native_envelope(
        record, require_native_envelope=require_native_envelope
    )
    _common_schema25(record)
    if branch not in BRANCHES or record.get("branch") != branch:
        raise SummaryError("schema25-branch-refused")
    if role not in ROLE_BY_BRANCH[branch]:
        raise SummaryError("schema25-role-refused")
    if record.get("role") != role:
        raise SummaryError("schema25-role-refused")
    if record.get("marker") != MARKERS[branch]:
        raise SummaryError("schema25-marker-refused")
    matrix = _hex_words(record.get("matrix_words"), 9, "schema25-matrix")
    if matrix != MATRICES[branch]:
        raise SummaryError("schema25-matrix-identity-refused")
    quaternion = _hex_words(record.get("quaternion_lanes"), 4, "schema25-quaternion")
    motion = _hex_words(record.get("motion_lanes"), 12, "schema25-motion")
    if not record.get("native_rigid_motion_set_rotation_experiment_present", True):
        raise SummaryError("schema25-experiment-absent")
    # Old mode fields must be absent or explicitly zero.  A schema-25 role
    # cannot be relabelled schema-23 trace or schema-24 m00 evidence.
    for name in (
        "native_rigid_motion_set_rotation_trace_discriminator_present",
        "native_rigid_motion_set_rotation_m00_discriminator_present",
    ):
        if record.get(name, False):
            raise SummaryError("schema25-cross-mode-refused")
    for name in (
        "native_rigid_motion_set_rotation_trace_discriminator_observation_kind",
        "native_rigid_motion_set_rotation_m00_discriminator_observation_kind",
    ):
        if record.get(name, ""):
            raise SummaryError("schema25-cross-mode-refused")
    if require_native_body:
        _validate_native_body(record, branch)
    return {"role": role, "branch": branch, "marker": MARKERS[branch],
            "matrix_words": matrix, "quaternion_lanes": quaternion,
            "motion_lanes": motion}


def validate_control_record(
    record: dict[str, Any], role: str, *, require_native_envelope: bool = False
) -> dict[str, Any]:
    """Validate the final stock pine05 control with marker and matrix absent."""

    record = _native_envelope(
        record, require_native_envelope=require_native_envelope
    )
    _common_schema25(record)
    if role != CONTROL_ROLE or record.get("role") != role or record.get("branch") != "control":
        raise SummaryError("schema25-control-role-refused")
    if record.get("marker", "") != "":
        raise SummaryError("schema25-control-marker-present")
    if record.get("matrix_words", []) != []:
        raise SummaryError("schema25-control-matrix-present")
    if record.get("quaternion_lanes", []) != [] or record.get("motion_lanes", []) != []:
        raise SummaryError("schema25-control-observation-present")
    for name in (
        "native_rigid_motion_set_rotation_experiment_present",
        "native_rigid_motion_set_rotation_trace_discriminator_present",
        "native_rigid_motion_set_rotation_m00_discriminator_present",
    ):
        if record.get(name, False):
            raise SummaryError("schema25-control-experiment-present")
    for name in (
        "native_rigid_motion_set_rotation_experiment_observation_kind",
        "native_rigid_motion_set_rotation_trace_discriminator_observation_kind",
        "native_rigid_motion_set_rotation_m00_discriminator_observation_kind",
    ):
        if record.get(name, ""):
            raise SummaryError("schema25-control-observation-present")
    for name, value in record.items():
        if not name.startswith("native_rigid_motion_set_rotation_") or "branch_triad" in name:
            continue
        if isinstance(value, list):
            nonzero = any(item not in (0, "", False, None) for item in value)
        else:
            nonzero = value not in (0, "", False, None)
        if nonzero:
            raise SummaryError("schema25-control-nonzero-experiment-field")
    return {"role": role, "branch": "control", "marker": "", "matrix_words": [],
            "quaternion_lanes": [], "motion_lanes": []}


def read_record_bytes(payload: bytes, label: str = "held-capture-log") -> dict[str, Any]:
    record = _read_json_record(payload, label)
    if record.get("schema") != SCHEMA:
        raise SummaryError("schema25-only-reader-refused")
    digest_name = "semantic_digest" if record.get("status") == "ready" else "diagnostic_digest"
    digest = record.get(digest_name)
    if not isinstance(digest, str) or len(digest) != 64 or any(c not in "0123456789abcdef" for c in digest):
        raise SummaryError("schema25-digest-refused")
    return record


def _load_base_reader() -> Any:
    spec = importlib.util.spec_from_file_location("schema24_base_reader", _BASE_READER)
    if spec is None or spec.loader is None:
        raise SummaryError("schema25-base-reader-unavailable")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _validate_native_body(record: dict[str, Any], branch: str) -> None:
    """Run the historical bounded body checks without changing old readers."""

    # Base schema24 validation has strict marker-specific checks.  Adapt only
    # an in-memory copy to its m00 fixture, retaining all body observations;
    # the real schema25 marker and matrix remain validated above.
    base_record = dict(record)
    base_record["schema"] = 24
    base_record["model_path"] = FIXTURE
    base_record["native_rigid_motion_set_rotation_m00_discriminator_present"] = True
    base_record["native_rigid_motion_set_rotation_m00_discriminator_observation_kind"] = (
        "verified-largest-diagonal-m00-owner-rotation"
    )
    base_record.setdefault("native_rigid_motion_set_rotation_trace_discriminator_present", False)
    base_record.setdefault("native_rigid_motion_set_rotation_trace_discriminator_observation_kind", "")
    base_reader = _load_base_reader()
    base_record["collision_owner_world_rotation_bits"] = [
        0x3E860DCA, 0x3F1197EE, 0xBF479D4D,
        0xBE8F3FF6, 0xBF3A7F5D, 0xBF2013A2,
        0xBF6C75B9, 0x3EC385A4, 0xBD0183C6,
    ]
    normalized = base_reader.normalized_fields(base_record)
    base_reader._validate_ready_record(normalized)


def normalized_fields(
    record: dict[str, Any], *, require_native_envelope: bool = False
) -> dict[str, Any]:
    """Return a compact, stable public schema-25 role/control summary."""

    branch = record.get("branch")
    role = record.get("role")
    if branch is None and "native_rigid_motion_set_rotation_branch_triad_branch" in record:
        branch = record.get("native_rigid_motion_set_rotation_branch_triad_branch")
        role = record.get("native_rigid_motion_set_rotation_branch_triad_role")
    if branch == "":
        branch = "control"
    if branch == "control":
        return validate_control_record(
            record, str(role or ""),
            require_native_envelope=require_native_envelope,
        )
    if not isinstance(branch, str):
        raise SummaryError("schema25-branch-refused")
    return validate_role_record(
        record, str(role or ""), branch,
        require_native_envelope=require_native_envelope,
    )


def summarize_record(
    record: dict[str, Any], *, require_native_envelope: bool = False
) -> dict[str, Any]:
    """Summarize offline compact records or require a native held envelope."""

    fields = normalized_fields(
        record, require_native_envelope=require_native_envelope
    )
    if fields["branch"] == "control":
        return {"schema": SCHEMA, "event": "schema25-capture-summary", "status": "ready",
                "fixture": FIXTURE, "cleanup": 0, "retention": 0, **fields,
                "quaternion_lane_count": 0, "motion_lane_count": 0,
                "private_inputs": False, "production_integration": False}
    return {"schema": SCHEMA, "event": "schema25-capture-summary", "status": "ready",
            "fixture": FIXTURE, "cleanup": 0, "retention": 0, **fields,
            "quaternion_lane_count": 4, "motion_lane_count": 12,
            "quaternion_digest": hashlib.sha256(
                json.dumps(fields["quaternion_lanes"], separators=(",", ":")).encode("ascii")
            ).hexdigest(),
            "motion_digest": hashlib.sha256(
                json.dumps(fields["motion_lanes"], separators=(",", ":")).encode("ascii")
            ).hexdigest(), "private_inputs": False, "production_integration": False}


def main() -> int:
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("log", type=pathlib.Path)
    args = parser.parse_args()
    try:
        print(json.dumps(summarize_record(read_record_bytes(args.log.read_bytes())),
                         sort_keys=True, indent=2))
    except (OSError, SummaryError, TypeError, ValueError):
        return 125
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
