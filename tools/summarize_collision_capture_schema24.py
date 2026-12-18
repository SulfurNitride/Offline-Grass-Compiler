#!/usr/bin/env python3
"""Validate and compare private direct-loader collision captures.

Only the normalized semantic digest and bounded aggregate fields are emitted.
The input logs remain private because they contain the explicit model path.
"""

from __future__ import annotations

import argparse
import hashlib
import itertools
import json
import math
import struct
from pathlib import Path


MARKER = '{"schema":'
LEGACY_CAPTURE_SCHEMA = 22
CAPTURE_SCHEMA = 23
M00_CAPTURE_SCHEMA = 24
SUPPORTED_CAPTURE_SCHEMAS = (LEGACY_CAPTURE_SCHEMA, CAPTURE_SCHEMA, M00_CAPTURE_SCHEMA)
SET_ROTATION_EXPERIMENT_SAMPLE_COUNT = 13
SET_ROTATION_SOURCE_RANGE_BYTES = 16
SET_ROTATION_DESTINATION_RANGE_BYTES = 48
SET_ROTATION_RANGE_NONALIAS_OBSERVATION_KIND = (
    "verified-caller-source-destination-range-nonalias"
)
SET_ROTATION_CONSTANT_OPERAND_RVAS = (0x193B300, 0x193AF40, 0x193B310)
SET_ROTATION_CONSTANT_OPERAND_COUNT = 3
SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT = 4
SET_ROTATION_MXCSR_BOUNDARY_COUNT = 3
SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT = SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
SET_ROTATION_ABI_OBSERVER_XMM_VALUE_COUNT = (
    SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT * 16 * 4
)
SET_ROTATION_ABI_OBSERVER_GPR_ROLE_COUNT = (
    SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT * 16
)
SET_ROTATION_EXPERIMENT_INPUT_QUATERNION_BITS = (
    0x00000000, 0x00000000, 0x00000000, 0x3F800000,
    0x3F3504F3, 0x00000000, 0x00000000, 0x3F3504F3,
    0x00000000, 0x3F3504F3, 0x00000000, 0x3F3504F3,
    0x00000000, 0x00000000, 0x3F3504F3, 0x3F3504F3,
    0x3EFFEE83, 0xBEFFDDB4, 0x3F001030, 0x3F0009B1,
    0x3E99999A, 0xBECCCCCD, 0x3F000000, 0x3F333333,
    0x00000000, 0x00000000, 0x3F3504F3, 0xBF3504F3,
    0x3E99999A, 0xBECCCCCD, 0x3F000000, 0xBF333333,
    0xBE99999A, 0x3ECCCCCD, 0xBF000000, 0x3F333333,
    0x3E4CCCCD, 0x3ECCCCCD, 0x3F0CCCCD, 0x3F333333,
    0x3ECCCCCD, 0x3F4CCCCD, 0x3E4CCCCD, 0x3ECCCCCD,
    0x3F4CCCCD, 0xBF19999A, 0x00000000, 0x00000000,
    0x3F99999A, 0xBECCCCCD, 0x3E99999A, 0x3F333333,
)
CAPSULE_PINE05_FIXTURE_PATH = "meshes/landscape/trees/treepineforest05.nif"
CAPSULE_PINE04_FIXTURE_PATH = "meshes/landscape/trees/treepineforest04.nif"
CONTROLLED_TRACE_FIXTURE_PATH = CAPSULE_PINE05_FIXTURE_PATH
CONTROLLED_TRACE_OWNER_WORLD_ROTATION_BITS = (
    0x3DCCF3BF, 0xBF7EB702, 0x00000000,
    0x3F7EB702, 0x3DCCF3BF, 0x00000000,
    0x00000000, 0x00000000, 0x3F800000,
)
CONTROLLED_M00_OWNER_WORLD_ROTATION_BITS = (
    0x3E860DCA, 0x3F1197EE, 0xBF479D4D,
    0xBE8F3FF6, 0xBF3A7F5D, 0xBF2013A2,
    0xBF6C75B9, 0x3EC385A4, 0xBD0183C6,
)
CONTROLLED_M00_OBSERVATION_KIND = (
    "verified-largest-diagonal-m00-owner-rotation"
)
CAPSULE_TRANSLATED_FIXTURE_PATH = (
    "meshes/dlc01/landscape/plants/dlc1treepinefallenbranch01.nif"
)
CAPSULE_FISH04_FIXTURE_PATH = "meshes/critters/fish/pond fish/pondfish04.nif"
CAPSULE_KAGRUMEZ_FIXTURE_PATH = (
    "meshes/dlc02/clutter/quest/kagrumezcontrolgeminv01.nif"
)
CAPSULE_DISTINGUISHING_ROTATION_BITS = (
    0x3EB851EC, 0x3EF5C28F, 0xBF4CCCCD,
    0xBF4CCCCD, 0x3F19999A, 0x00000000,
    0x3EF5C28F, 0x3F23D70A, 0x3F19999A,
)
CAPSULE_DISTINGUISHING_TRANSLATION_BITS = (
    0x42F68000, 0xC25E0000, 0x3D000000,
)
CAPSULE_RAY_FROM_BITS = (
    0x00000000, 0x40800000, 0x00000000,
    0x00000000, 0x40800000, 0x40800000,
    0xC0800000, 0x00000000, 0x00000000,
    0x41F00000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000,
    0x40800000, 0x40800000, 0x3E4CCCCD,
    0x41F00000, 0x3E800000, 0x00000000,
    0x00000000, 0x40800000, 0x00000000,
    0x00000000, 0x40800000, 0x00000000,
)
CAPSULE_RAY_TO_BITS = (
    0x00000000, 0xC0800000, 0x00000000,
    0x00000000, 0xC0800000, 0x40800000,
    0x41F00000, 0x00000000, 0x00000000,
    0xC0800000, 0x00000000, 0x00000000,
    0x00000000, 0x40800000, 0x00000000,
    0x40800000, 0xC0800000, 0xBE4CCCCD,
    0xC0800000, 0x3E800000, 0x00000000,
    0x00000000, 0xC0800000, 0x00000000,
    0x00000000, 0x3F333333, 0x00000000,
)
CAPSULE_RAY_INITIAL_FRACTION_BITS = (
    0x3F800000, 0x3F800000, 0x3F800000,
    0x3F800000, 0x3F800000, 0x3F800000,
    0x3F800000, 0x3E800000, 0x3F800000,
)
CAPSULE_RAY_COUNT = 9
UINT32_MAX = (1 << 32) - 1
UINT64_MAX = (1 << 64) - 1
CAPSULE_FIXTURE_RESULTS = {
    CAPSULE_PINE05_FIXTURE_PATH: (
        [1, 0, 1, 1, 0, 1, 1, 0, 0],
        [2, UINT32_MAX, 1, 0, UINT32_MAX, 2, 2, UINT32_MAX, UINT32_MAX],
    ),
    CAPSULE_PINE04_FIXTURE_PATH: (
        [1, 0, 1, 1, 0, 1, 1, 0, 0],
        [2, UINT32_MAX, 1, 0, UINT32_MAX, 2, 0, UINT32_MAX, UINT32_MAX],
    ),
    CAPSULE_TRANSLATED_FIXTURE_PATH: (
        [1, 0, 1, 1, 0, 0, 1, 1, 1],
        [0, UINT32_MAX, 2, 2, UINT32_MAX, UINT32_MAX, 2, 0, 0],
    ),
    CAPSULE_FISH04_FIXTURE_PATH: (
        [1, 0, 1, 1, 0, 0, 0, 0, 0],
        [2, UINT32_MAX, 1, 0, UINT32_MAX, UINT32_MAX, UINT32_MAX,
         UINT32_MAX, UINT32_MAX],
    ),
    CAPSULE_KAGRUMEZ_FIXTURE_PATH: (
        [1, 0, 1, 1, 0, 0, 0, 0, 0],
        [2, UINT32_MAX, 2, 2, UINT32_MAX, UINT32_MAX, UINT32_MAX,
         UINT32_MAX, UINT32_MAX],
    ),
}
MAX_LOG_BYTES = 8 * 1024 * 1024
MAX_ARRAY_ELEMENTS = 1 << 20
MAX_DETAIL_ELEMENTS = 8192
MAX_SCENE_OBJECTS = 4096
MAX_SCENE_DEPTH = 128
MAX_MOPP_BYTES = 16 * 1024 * 1024
MAX_VTABLE_TARGETS = 32
MAX_RTTI_BASES = 16
MAX_CODE_RANGES = 64
MAX_CODE_RANGE_BYTES = 256 * 1024
MAX_CODE_AGGREGATE_BYTES = 4 * 1024 * 1024
MAX_DIRECT_JUMP_HOPS = 8
MAX_STRING_BYTES = 256
EXPECTED_RUNS = 3
INT32_MIN = -(1 << 31)
INT32_MAX = (1 << 31) - 1
EXPERIMENT_STATUSES = {
    "ready",
    "unsupported-type",
    "unreadable",
    "truncated",
    "mutation",
}
ARRAY_NAMES = (
    "materials32",
    "materials16",
    "materials8",
    "transforms",
    "big_vertices",
    "big_triangles",
    "chunks",
    "convex_pieces",
)
INT_FIELDS = (
    "demand_error",
    "scene_object_count",
    "maximum_depth",
    "collision_owner_count",
    "native_root_shape_runtime_type",
    "native_capsule_radius_bits",
    "native_capsule_aabb_tolerance_bits",
    "collision_owner_local_scale_bits",
    "collision_owner_world_scale_bits",
    "native_world_scale_bits",
    "native_world_scale_inverse_bits",
    "collision_flags",
    "mopp_data_bytes",
    "native_root_shape_vtable_rva",
    "native_root_shape_vtable_address_library_id",
    "native_root_shape_container_vtable_rva",
    "native_root_shape_container_child_offset",
    "native_root_shape_child_runtime_type",
    "native_root_shape_child_vtable_rva",
    "native_root_shape_child_user_data_vtable_rva",
    "native_rigid_motion_set_rotation_slot_rva",
    "native_rigid_motion_set_rotation_resolved_rva",
    "native_rigid_motion_set_rotation_quaternion_helper_rva",
    "native_rigid_motion_set_rotation_quaternion_helper_call_rva",
    "native_rigid_motion_set_rotation_direct_jump_count",
    "native_rigid_motion_set_rotation_quaternion_helper_closure_count",
    "native_rigid_motion_set_rotation_experiment_sample_count",
    "native_rigid_motion_set_rotation_range_nonalias_sample_count",
    "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes",
    "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes",
    "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count",
    "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count",
    "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count",
    "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count",
    "native_rigid_motion_set_rotation_range_nonalias_refusal_count",
    "native_rigid_motion_set_rotation_abi_observer_sample_count",
    "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count",
    "native_rigid_motion_set_rotation_abi_observer_post_accepted_count",
    "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count",
    "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count",
    "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count",
    "native_rigid_motion_set_rotation_abi_observer_thread_reject_count",
    "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count",
    "native_rigid_motion_set_rotation_abi_observer_entry_site_rva",
    "native_rigid_motion_set_rotation_abi_observer_post_site_rva",
    "native_rigid_motion_set_rotation_abi_observer_expected_return_rva",
)
SIGNED_INT_FIELDS = ("native_root_shape_container_offset",)
BOOL_FIELDS = (
    "root_present",
    "root_parent_null",
    "root_user_data_null",
    "collision_scene_object_matches",
    "collision_owner_transforms_present",
    "body_world_null",
    "body_user_data_null",
    "native_rigid_vtable_matched",
    "native_rigid_motion_transform_present",
    "native_rigid_motion_quaternions_present",
    "native_rigid_motion_rotation_reset_present",
    "native_rigid_motion_set_rotation_target_present",
    "native_rigid_motion_set_rotation_quaternion_helper_present",
    "native_rigid_motion_set_rotation_experiment_present",
    "native_rigid_motion_set_rotation_trace_discriminator_present",
    "native_rigid_motion_set_rotation_m00_discriminator_present",
    "native_rigid_motion_set_rotation_range_nonalias_present",
    "native_rigid_motion_set_rotation_constant_operands_present",
    "native_rigid_motion_set_rotation_mxcsr_present",
    "native_rigid_motion_set_rotation_abi_observer_present",
    "native_root_shape_present",
    "native_capsule_fields_present",
    "native_capsule_aabbs_present",
    "native_capsule_distinguishing_aabb_present",
    "native_capsule_rays_present",
    "mopp_child_present",
    "compressed_wrapper_present",
    "compressed_data_present",
    "native_root_shape_vtable_targets_complete",
    "native_root_shape_container_present",
    "native_root_shape_container_vtable_targets_complete",
    "native_root_shape_child_present",
    "native_root_shape_child_user_data_present",
)
STRING_FIELDS = (
    "collision_object_type",
    "body_type",
    "native_rigid_type",
    "native_root_shape_type",
    "mopp_type",
    "compressed_shape_type",
    "mopp_digest",
    "native_root_shape_vtable_module",
    "native_root_shape_vtable_match",
    "native_root_shape_vtable_digest",
    "native_root_shape_rtti_type",
    "native_rigid_motion_set_rotation_experiment_observation_kind",
    "native_rigid_motion_set_rotation_trace_discriminator_observation_kind",
    "native_rigid_motion_set_rotation_m00_discriminator_observation_kind",
    "native_rigid_motion_set_rotation_range_nonalias_observation_kind",
    "native_rigid_motion_set_rotation_constant_operands_observation_kind",
    "native_rigid_motion_set_rotation_constant_operands_section_kind",
    "native_rigid_motion_set_rotation_mxcsr_observation_kind",
    "native_rigid_motion_set_rotation_abi_observer_observation_kind",
    "native_root_shape_container_type",
    "native_root_shape_container_vtable_match",
    "native_root_shape_container_vtable_digest",
    "native_root_shape_child_vtable_match",
    "native_root_shape_child_user_data_vtable_match",
)


def _is_digest(value: object) -> bool:
    return isinstance(value, str) and len(value) == 64 and all(
        character in "0123456789abcdef" for character in value
    )


def vtable_target_digest(
    targets: list[dict[str, object]], complete: bool
) -> str:
    """Match CollisionProbe's little-endian bounded-prefix digest encoding."""

    canonical = bytearray(struct.pack("<I", 1 if complete else 0))
    for target in targets:
        rva = target["rva"]
        classification = target["classification"]
        if not isinstance(rva, int) or not isinstance(classification, str):
            raise ValueError("native vtable target is not canonicalizable")
        encoded = classification.encode("utf-8", errors="strict")
        canonical.extend(struct.pack("<Q", rva))
        canonical.extend(struct.pack("<Q", len(encoded)))
        canonical.extend(encoded)
    return hashlib.sha256(canonical).hexdigest()


def _require_int(record: dict[str, object], name: str) -> int:
    value = record.get(name)
    if (
        isinstance(value, bool)
        or not isinstance(value, int)
        or value < 0
        or value > UINT32_MAX
    ):
        raise ValueError(f"capture field {name!r} is not a bounded integer")
    return value


def _require_u64(record: dict[str, object], name: str) -> int:
    value = record.get(name)
    if (
        isinstance(value, bool)
        or not isinstance(value, int)
        or value < 0
        or value > UINT64_MAX
    ):
        raise ValueError(f"capture field {name!r} is not a bounded integer")
    return value


def _require_i64(record: dict[str, object], name: str) -> int:
    value = record.get(name)
    if (
        isinstance(value, bool)
        or not isinstance(value, int)
        or value < -(1 << 63)
        or value > (1 << 63) - 1
    ):
        raise ValueError(f"capture field {name!r} is not a bounded signed integer")
    return value


def _require_bool(record: dict[str, object], name: str) -> bool:
    value = record.get(name)
    if not isinstance(value, bool):
        raise ValueError(f"capture field {name!r} is not a boolean")
    return value


def _require_string(record: dict[str, object], name: str) -> str:
    value = record.get(name)
    if not isinstance(value, str) or len(value) > MAX_STRING_BYTES:
        raise ValueError(f"capture field {name!r} is not a string")
    return value


def read_record_bytes(payload: bytes, label: str = "<held-capture-log>") -> dict[str, object]:
    if len(payload) > MAX_LOG_BYTES:
        raise ValueError(f"{label}: capture log exceeds the bounded input size")
    try:
        text = payload.decode("utf-8", errors="strict")
    except UnicodeDecodeError as error:
        raise ValueError(f"{label}: capture log is not valid UTF-8") from error
    records: list[dict[str, object]] = []
    decoder = json.JSONDecoder()
    for line in text.splitlines():
        start = line.find(MARKER)
        if start < 0:
            continue
        try:
            record, end = decoder.raw_decode(line[start:])
        except json.JSONDecodeError as error:
            raise ValueError(f"{label}: malformed collision capture JSON") from error
        if line[start + end :].strip():
            raise ValueError(f"{label}: trailing data after collision capture JSON")
        if isinstance(record, dict):
            records.append(record)
    if len(records) != 1:
        raise ValueError(f"{label}: expected exactly one collision capture record")
    record = records[0]
    if record.get("schema") not in SUPPORTED_CAPTURE_SCHEMAS or record.get("event") != "collision-loader-capture":
        raise ValueError(f"{label}: unsupported collision capture schema/event")
    status = record.get("status")
    if status not in {
        "ready",
        "invalid-input",
        "demand-error",
        "unsupported-type",
        "unreadable",
        "truncated",
        "mutation",
    }:
        raise ValueError(f"{label}: unsupported capture status {status!r}")
    digest_name = "semantic_digest" if status == "ready" else "diagnostic_digest"
    digest = record.get(digest_name)
    if not _is_digest(digest):
        raise ValueError(f"{label}: missing {digest_name}")
    return record


def read_record(path: Path) -> dict[str, object]:
    try:
        if path.stat().st_size > MAX_LOG_BYTES:
            raise ValueError(f"{path}: capture log exceeds the bounded input size")
        payload = path.read_bytes()
    except OSError as error:
        raise ValueError(f"{path}: cannot read capture log: {error}") from error
    return read_record_bytes(payload, str(path))


def normalized_fields(record: dict[str, object]) -> dict[str, object]:
    """Return all bounded semantic fields, excluding paths and plugin digests."""

    schema = record.get("schema")
    if schema not in SUPPORTED_CAPTURE_SCHEMAS:
        raise ValueError("unsupported collision capture schema")
    # The trace marker was introduced in schema 23 and the m00 marker in
    # schema 24. Preserve older records by supplying only absent marker
    # defaults; schema 24 requires its new marker fields below.
    if schema in (LEGACY_CAPTURE_SCHEMA, CAPTURE_SCHEMA):
        if (
            schema == LEGACY_CAPTURE_SCHEMA and (
                "native_rigid_motion_set_rotation_trace_discriminator_present" in record
                or "native_rigid_motion_set_rotation_trace_discriminator_observation_kind" in record
            )
            or "native_rigid_motion_set_rotation_m00_discriminator_present" in record
            or "native_rigid_motion_set_rotation_m00_discriminator_observation_kind" in record
        ):
            raise ValueError("schema-22 trace discriminator field is not allowed")
        record = dict(record)
        if schema == LEGACY_CAPTURE_SCHEMA:
            record.setdefault("native_rigid_motion_set_rotation_trace_discriminator_present", False)
            record.setdefault("native_rigid_motion_set_rotation_trace_discriminator_observation_kind", "")
        record.setdefault("native_rigid_motion_set_rotation_m00_discriminator_present", False)
        record.setdefault("native_rigid_motion_set_rotation_m00_discriminator_observation_kind", "")
    elif schema == M00_CAPTURE_SCHEMA:
        if (
            "native_rigid_motion_set_rotation_m00_discriminator_present" not in record
            or "native_rigid_motion_set_rotation_m00_discriminator_observation_kind" not in record
        ):
            raise ValueError("schema-24 m00 discriminator fields are missing")

    normalized: dict[str, object] = {"status": record["status"]}
    for name in INT_FIELDS:
        normalized[name] = (
            _require_u64(record, name)
            if name in {
                "native_root_shape_vtable_rva",
                "native_rigid_motion_set_rotation_slot_rva",
                "native_rigid_motion_set_rotation_resolved_rva",
                "native_rigid_motion_set_rotation_quaternion_helper_rva",
                "native_rigid_motion_set_rotation_quaternion_helper_call_rva",
                "native_rigid_motion_set_rotation_abi_observer_entry_site_rva",
                "native_rigid_motion_set_rotation_abi_observer_post_site_rva",
                "native_rigid_motion_set_rotation_abi_observer_expected_return_rva",
            }
            else _require_int(record, name)
        )
    for name in SIGNED_INT_FIELDS:
        normalized[name] = _require_i64(record, name)
    for name in BOOL_FIELDS:
        normalized[name] = _require_bool(record, name)
    for name in STRING_FIELDS:
        value = _require_string(record, name)
        if name == "mopp_digest" and value and not _is_digest(value):
            raise ValueError("capture field 'mopp_digest' is not a digest")
        if (
            name == "native_root_shape_vtable_digest"
            and value
            and not _is_digest(value)
        ):
            raise ValueError(
                "capture field 'native_root_shape_vtable_digest' is not a digest"
            )
        normalized[name] = value

    if (
        normalized["scene_object_count"] > MAX_SCENE_OBJECTS
        or normalized["maximum_depth"] > MAX_SCENE_DEPTH
        or normalized["collision_owner_count"] > MAX_SCENE_OBJECTS
        or normalized["collision_owner_count"] > normalized["scene_object_count"]
        or normalized["mopp_data_bytes"] > MAX_MOPP_BYTES
    ):
        raise ValueError("capture scalar field exceeds its bound")

    normalized["mopp_code_info"] = _bounded_int_list(
        record, "mopp_code_info", 4
    )
    transform_bit_fields = (
        ("collision_owner_local_rotation_bits", 9),
        ("collision_owner_local_translation_bits", 3),
        ("collision_owner_world_rotation_bits", 9),
        ("collision_owner_world_translation_bits", 3),
        ("native_rigid_motion_rotation_bits", 9),
        ("native_rigid_motion_translation_bits", 3),
        ("native_rigid_motion_quaternion0_bits", 4),
        ("native_rigid_motion_quaternion1_bits", 4),
    )
    for name, length in transform_bit_fields:
        normalized[name] = _bounded_int_list(record, name, length)
    normalized[
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
    ] = _bounded_int_list(
        record,
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits",
        SET_ROTATION_EXPERIMENT_SAMPLE_COUNT * 4,
    )
    normalized[
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
    ] = _bounded_int_list(
        record,
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits",
        SET_ROTATION_EXPERIMENT_SAMPLE_COUNT * 12,
    )
    normalized[
        "native_rigid_motion_set_rotation_experiment_output_translation_bits"
    ] = _bounded_int_list(
        record,
        "native_rigid_motion_set_rotation_experiment_output_translation_bits",
        SET_ROTATION_EXPERIMENT_SAMPLE_COUNT * 3,
    )
    for name in (
        "native_rigid_motion_set_rotation_experiment_original_matrix_bits",
        "native_rigid_motion_set_rotation_experiment_restored_matrix_bits",
    ):
        normalized[name] = _bounded_int_list(record, name, 12)
    normalized[
        "native_rigid_motion_set_rotation_constant_operand_rvas"
    ] = _bounded_u64_list(
        record,
        "native_rigid_motion_set_rotation_constant_operand_rvas",
        SET_ROTATION_CONSTANT_OPERAND_COUNT,
    )
    constant_digests = record.get(
        "native_rigid_motion_set_rotation_constant_operand_digests"
    )
    if (
        not isinstance(constant_digests, list)
        or len(constant_digests) != SET_ROTATION_CONSTANT_OPERAND_COUNT
    ):
        raise ValueError("SetRotation constant operand digests are malformed")
    if normalized["native_rigid_motion_set_rotation_constant_operands_present"]:
        if not all(_is_digest(value) for value in constant_digests):
            raise ValueError("SetRotation constant operand digests are malformed")
    elif any(constant_digests):
        raise ValueError("unpopulated SetRotation constant digests are nonzero")
    normalized[
        "native_rigid_motion_set_rotation_constant_operand_digests"
    ] = list(constant_digests)
    normalized[
        "native_rigid_motion_set_rotation_constant_operand_bits"
    ] = _bounded_int_list(
        record,
        "native_rigid_motion_set_rotation_constant_operand_bits",
        SET_ROTATION_CONSTANT_OPERAND_COUNT * SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT,
    )
    for name in (
        "native_rigid_motion_set_rotation_mxcsr_boundary_pre",
        "native_rigid_motion_set_rotation_mxcsr_boundary_post",
    ):
        normalized[name] = _bounded_int_list(
            record, name, SET_ROTATION_MXCSR_BOUNDARY_COUNT
        )
    for name in (
        "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre",
        "native_rigid_motion_set_rotation_mxcsr_identity_reset_post",
        "native_rigid_motion_set_rotation_mxcsr_sample_pre",
        "native_rigid_motion_set_rotation_mxcsr_sample_post",
    ):
        normalized[name] = _bounded_int_list(
            record, name, SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
        )
    for name in (
        "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas",
        "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas",
        "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas",
    ):
        normalized[name] = _bounded_u64_list(
            record, name, SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        )
    for name in (
        "native_rigid_motion_set_rotation_abi_observer_entry_mxcsr",
        "native_rigid_motion_set_rotation_abi_observer_post_mxcsr",
    ):
        normalized[name] = _bounded_int_list(
            record, name, SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        )
    for name in (
        "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles",
        "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles",
    ):
        normalized[name] = _bounded_int_list(
            record, name, SET_ROTATION_ABI_OBSERVER_GPR_ROLE_COUNT
        )
    for name in (
        "native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits",
        "native_rigid_motion_set_rotation_abi_observer_post_xmm_bits",
    ):
        normalized[name] = _bounded_int_list(
            record, name, SET_ROTATION_ABI_OBSERVER_XMM_VALUE_COUNT
        )
    if normalized["collision_owner_transforms_present"]:
        owner_bits = (
            normalized["collision_owner_local_rotation_bits"]
            + normalized["collision_owner_local_translation_bits"]
            + [normalized["collision_owner_local_scale_bits"]]
            + normalized["collision_owner_world_rotation_bits"]
            + normalized["collision_owner_world_translation_bits"]
            + [normalized["collision_owner_world_scale_bits"]]
        )
        owner_values = [
            struct.unpack("<f", struct.pack("<I", value))[0]
            for value in owner_bits
        ]
        if (
            not all(math.isfinite(value) for value in owner_values)
            or owner_values[12] == 0.0
            or owner_values[-1] == 0.0
        ):
            raise ValueError("collision owner transforms are malformed")
    elif (
        normalized["collision_owner_local_scale_bits"]
        or normalized["collision_owner_world_scale_bits"]
        or any(
            any(normalized[name])
            for name, _ in transform_bit_fields[:4]
        )
    ):
        raise ValueError("unpopulated collision owner transforms are nonzero")
    if normalized["native_rigid_motion_transform_present"]:
        rigid_bits = (
            normalized["native_rigid_motion_rotation_bits"]
            + normalized["native_rigid_motion_translation_bits"]
        )
        if not all(
            math.isfinite(struct.unpack("<f", struct.pack("<I", value))[0])
            for value in rigid_bits
        ):
            raise ValueError("native rigid motion transform is malformed")
    elif any(any(normalized[name]) for name, _ in transform_bit_fields[4:6]):
        raise ValueError("unpopulated native rigid motion transform is nonzero")
    quaternion_fields = transform_bit_fields[6:]
    if normalized["native_rigid_motion_quaternions_present"]:
        for name, _ in quaternion_fields:
            quaternion_bits = normalized[name]
            quaternion = [
                struct.unpack("<f", struct.pack("<I", value))[0]
                for value in quaternion_bits
            ]
            if not all(math.isfinite(value) for value in quaternion) or all(
                (value & 0x7FFFFFFF) == 0 for value in quaternion_bits
            ):
                raise ValueError("native rigid motion quaternion is malformed")
    elif any(any(normalized[name]) for name, _ in quaternion_fields):
        raise ValueError("unpopulated native rigid motion quaternion is nonzero")
    rotation_reset_fields = (
        ("native_rigid_motion_identity_reset_rotation_bits", 9),
        ("native_rigid_motion_identity_reset_quaternion0_bits", 4),
        ("native_rigid_motion_identity_reset_quaternion1_bits", 4),
        ("native_rigid_motion_restored_rotation_bits", 9),
        ("native_rigid_motion_restored_quaternion0_bits", 4),
        ("native_rigid_motion_restored_quaternion1_bits", 4),
    )
    for name, length in rotation_reset_fields:
        normalized[name] = _bounded_int_list(record, name, length)
    trace_discriminator = normalized[
        "native_rigid_motion_set_rotation_trace_discriminator_present"
    ]
    m00_discriminator = normalized[
        "native_rigid_motion_set_rotation_m00_discriminator_present"
    ]
    if trace_discriminator and m00_discriminator:
        raise ValueError("multiple SetRotation discriminator modes are present")
    if trace_discriminator and (
        record.get("model_path") != CONTROLLED_TRACE_FIXTURE_PATH
        or normalized[
            "native_rigid_motion_set_rotation_trace_discriminator_observation_kind"
        ] != "verified-trace-positive-owner-rotation"
        or tuple(normalized["collision_owner_world_rotation_bits"])
        != CONTROLLED_TRACE_OWNER_WORLD_ROTATION_BITS
    ):
        raise ValueError("controlled trace discriminator evidence is malformed")
    if m00_discriminator and (
        schema != M00_CAPTURE_SCHEMA
        or record.get("model_path") != CAPSULE_PINE05_FIXTURE_PATH
        or normalized[
            "native_rigid_motion_set_rotation_m00_discriminator_observation_kind"
        ] != CONTROLLED_M00_OBSERVATION_KIND
        or tuple(normalized["collision_owner_world_rotation_bits"])
        != CONTROLLED_M00_OWNER_WORLD_ROTATION_BITS
    ):
        raise ValueError("controlled m00 discriminator evidence is malformed")
    if not trace_discriminator and normalized[
        "native_rigid_motion_set_rotation_trace_discriminator_observation_kind"
    ]:
        raise ValueError("unpopulated trace discriminator fields are nonzero")
    if not m00_discriminator and normalized[
        "native_rigid_motion_set_rotation_m00_discriminator_observation_kind"
    ]:
        raise ValueError("unpopulated m00 discriminator fields are nonzero")
    rotation_reset_required = (
        record.get("model_path") == CAPSULE_PINE04_FIXTURE_PATH
        or trace_discriminator
        or m00_discriminator
    ) and record.get("status") == "ready"
    if normalized["native_rigid_motion_rotation_reset_present"]:
        reset_values = [
            _float32_from_bits(value)
            for name, _ in rotation_reset_fields
            for value in normalized[name]
        ]
        if (
            normalized["status"] != "ready"
            or not rotation_reset_required
            or not all(math.isfinite(value) for value in reset_values)
            or normalized["native_rigid_motion_identity_reset_rotation_bits"]
            != [0x3F800000, 0, 0, 0, 0x3F800000, 0, 0, 0, 0x3F800000]
            or normalized["native_rigid_motion_identity_reset_quaternion0_bits"]
            != [0, 0, 0, 0x3F800000]
            or normalized["native_rigid_motion_identity_reset_quaternion1_bits"]
            != [0, 0, 0, 0x3F800000]
            or normalized["native_rigid_motion_restored_quaternion0_bits"]
            != normalized["native_rigid_motion_quaternion0_bits"]
            or normalized["native_rigid_motion_restored_quaternion1_bits"]
            != normalized["native_rigid_motion_quaternion0_bits"]
        ):
            raise ValueError("native rigid motion rotation reset is malformed")
    elif rotation_reset_required or any(
        any(normalized[name]) for name, _ in rotation_reset_fields
    ):
        raise ValueError("native rigid motion rotation reset is missing or nonzero")
    experiment_present = normalized[
        "native_rigid_motion_set_rotation_experiment_present"
    ]
    experiment_input = normalized[
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
    ]
    experiment_output = normalized[
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
    ]
    range_present = normalized[
        "native_rigid_motion_set_rotation_range_nonalias_present"
    ]
    range_fields = (
        "native_rigid_motion_set_rotation_range_nonalias_sample_count",
        "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes",
        "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes",
        "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count",
        "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count",
        "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count",
        "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count",
        "native_rigid_motion_set_rotation_range_nonalias_refusal_count",
    )
    if not experiment_present:
        if (
            trace_discriminator
            or m00_discriminator
            or normalized[
                "native_rigid_motion_set_rotation_trace_discriminator_observation_kind"
            ]
            or
            normalized[
                "native_rigid_motion_set_rotation_experiment_observation_kind"
            ]
            or normalized["native_rigid_motion_set_rotation_experiment_sample_count"]
            or any(experiment_input)
            or any(experiment_output)
            or any(
                normalized[
                    "native_rigid_motion_set_rotation_experiment_output_translation_bits"
                ]
            )
            or any(
                normalized[
                    "native_rigid_motion_set_rotation_experiment_original_matrix_bits"
                ]
            )
            or any(
                normalized[
                    "native_rigid_motion_set_rotation_experiment_restored_matrix_bits"
                ]
            )
            or range_present
            or normalized[
                "native_rigid_motion_set_rotation_range_nonalias_observation_kind"
            ]
            or any(normalized[name] for name in range_fields)
        ):
            raise ValueError("unpopulated SetRotation experiment fields are nonzero")
    else:
        output_values = [_float32_from_bits(value) for value in experiment_output]
        output_translation = normalized[
            "native_rigid_motion_set_rotation_experiment_output_translation_bits"
        ]
        original_matrix = normalized[
            "native_rigid_motion_set_rotation_experiment_original_matrix_bits"
        ]
        restored_matrix = normalized[
            "native_rigid_motion_set_rotation_experiment_restored_matrix_bits"
        ]
        original_rotation_matches = all(
            original_matrix[column * 4 + lane]
            == normalized["native_rigid_motion_rotation_bits"][column * 3 + lane]
            for column in range(3)
            for lane in range(3)
        )
        translation_stable = all(
            output_translation[sample * 3 + lane]
            == normalized["native_rigid_motion_translation_bits"][lane]
            for sample in range(SET_ROTATION_EXPERIMENT_SAMPLE_COUNT)
            for lane in range(3)
        )
        if (
            not rotation_reset_required
            or normalized[
                "native_rigid_motion_set_rotation_experiment_observation_kind"
            ]
            != "verified-set-rotation-output"
            or normalized["native_rigid_motion_set_rotation_experiment_sample_count"]
            != SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
            or tuple(experiment_input)
            != SET_ROTATION_EXPERIMENT_INPUT_QUATERNION_BITS
            or not all(math.isfinite(value) for value in output_values)
            or not all(math.isfinite(_float32_from_bits(value)) for value in output_translation)
            or not translation_stable
            or not original_rotation_matches
            or restored_matrix != original_matrix
            or not all(math.isfinite(_float32_from_bits(value)) for value in original_matrix)
            or not all(math.isfinite(_float32_from_bits(value)) for value in restored_matrix)
            or normalized["native_rigid_motion_restored_rotation_bits"]
            != normalized["native_rigid_motion_rotation_bits"]
        ):
            raise ValueError("SetRotation experiment corpus or restoration is malformed")
        if (
            not range_present
            or normalized[
                "native_rigid_motion_set_rotation_range_nonalias_observation_kind"
            ]
            != SET_ROTATION_RANGE_NONALIAS_OBSERVATION_KIND
            or normalized[range_fields[0]] != SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
            or normalized[range_fields[1]] != SET_ROTATION_SOURCE_RANGE_BYTES
            or normalized[range_fields[2]] != SET_ROTATION_DESTINATION_RANGE_BYTES
            or normalized[range_fields[3]] != SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
            or normalized[range_fields[4]] != SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
            or any(normalized[name] for name in range_fields[5:])
        ):
            raise ValueError("SetRotation source/destination range evidence is malformed")
    constants_present = normalized[
        "native_rigid_motion_set_rotation_constant_operands_present"
    ]
    mxcsr_present = normalized["native_rigid_motion_set_rotation_mxcsr_present"]
    constant_bits = normalized[
        "native_rigid_motion_set_rotation_constant_operand_bits"
    ]
    constant_rvas = normalized[
        "native_rigid_motion_set_rotation_constant_operand_rvas"
    ]
    constant_digests = normalized[
        "native_rigid_motion_set_rotation_constant_operand_digests"
    ]
    if not constants_present:
        if (
            normalized[
                "native_rigid_motion_set_rotation_constant_operands_observation_kind"
            ]
            or normalized[
                "native_rigid_motion_set_rotation_constant_operands_section_kind"
            ]
            or any(constant_rvas)
            or any(constant_bits)
        ):
            raise ValueError("unpopulated SetRotation constant fields are nonzero")
    if not mxcsr_present:
        mxcsr_fields = (
            "native_rigid_motion_set_rotation_mxcsr_observation_kind",
            "native_rigid_motion_set_rotation_mxcsr_boundary_pre",
            "native_rigid_motion_set_rotation_mxcsr_boundary_post",
            "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre",
            "native_rigid_motion_set_rotation_mxcsr_identity_reset_post",
            "native_rigid_motion_set_rotation_mxcsr_sample_pre",
            "native_rigid_motion_set_rotation_mxcsr_sample_post",
        )
        if normalized[mxcsr_fields[0]] or any(
            any(normalized[name]) for name in mxcsr_fields[1:]
        ):
            raise ValueError("unpopulated SetRotation MXCSR fields are nonzero")
    if constants_present or mxcsr_present:
        if (
            normalized["status"] != "ready"
            or not rotation_reset_required
            or not experiment_present
            or not constants_present
            or not mxcsr_present
            or normalized[
                "native_rigid_motion_set_rotation_constant_operands_observation_kind"
            ]
            != "verified-set-rotation-constant-operands"
            or normalized[
                "native_rigid_motion_set_rotation_constant_operands_section_kind"
            ]
            != "rdata-readonly-image"
            or normalized["native_rigid_motion_set_rotation_mxcsr_observation_kind"]
            != "verified-set-rotation-mxcsr-owner-thread"
            or tuple(constant_rvas) != SET_ROTATION_CONSTANT_OPERAND_RVAS
        ):
            raise ValueError("SetRotation constant/MXCSR evidence is malformed")
        for operand in range(SET_ROTATION_CONSTANT_OPERAND_COUNT):
            words = constant_bits[
                operand * SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT :
                (operand + 1) * SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT
            ]
            raw = b"".join(struct.pack("<I", value) for value in words)
            if hashlib.sha256(raw).hexdigest() != constant_digests[operand]:
                raise ValueError("SetRotation constant digest does not bind words")
        mxcsr_names = (
            "native_rigid_motion_set_rotation_mxcsr_boundary_pre",
            "native_rigid_motion_set_rotation_mxcsr_boundary_post",
            "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre",
            "native_rigid_motion_set_rotation_mxcsr_identity_reset_post",
            "native_rigid_motion_set_rotation_mxcsr_sample_pre",
            "native_rigid_motion_set_rotation_mxcsr_sample_post",
        )
        mxcsr_values = [
            value for name in mxcsr_names for value in normalized[name]
        ]
        if (
            not mxcsr_values
            or any(value & 0xFFFF0000 for value in mxcsr_values)
            or normalized[
                "native_rigid_motion_set_rotation_mxcsr_boundary_pre"
            ]
            != normalized[
                "native_rigid_motion_set_rotation_mxcsr_boundary_post"
            ]
            or normalized[
                "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre"
            ]
            != normalized[
                "native_rigid_motion_set_rotation_mxcsr_identity_reset_post"
            ]
            or normalized[
                "native_rigid_motion_set_rotation_mxcsr_sample_pre"
            ]
            != normalized[
                "native_rigid_motion_set_rotation_mxcsr_sample_post"
            ]
        ):
            raise ValueError("SetRotation MXCSR state is malformed")
        # Every before/after pair and every call boundary must agree. This is
        # intentionally stricter than merely recording an allowed mask.
        expected_mxcsr = mxcsr_values[0]
        if any(value != expected_mxcsr for value in mxcsr_values):
            raise ValueError("SetRotation MXCSR state is not stable across calls")
    abi_observer_present = normalized[
        "native_rigid_motion_set_rotation_abi_observer_present"
    ]
    abi_observer_array_names = (
        "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas",
        "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas",
        "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas",
        "native_rigid_motion_set_rotation_abi_observer_entry_mxcsr",
        "native_rigid_motion_set_rotation_abi_observer_post_mxcsr",
        "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles",
        "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles",
        "native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits",
        "native_rigid_motion_set_rotation_abi_observer_post_xmm_bits",
    )
    if not abi_observer_present:
        if (
            normalized[
                "native_rigid_motion_set_rotation_abi_observer_observation_kind"
            ]
            or any(
                normalized[name]
                for name in (
                    "native_rigid_motion_set_rotation_abi_observer_sample_count",
                    "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count",
                    "native_rigid_motion_set_rotation_abi_observer_post_accepted_count",
                    "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count",
                    "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count",
                    "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count",
                    "native_rigid_motion_set_rotation_abi_observer_thread_reject_count",
                    "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count",
                    "native_rigid_motion_set_rotation_abi_observer_entry_site_rva",
                    "native_rigid_motion_set_rotation_abi_observer_post_site_rva",
                    "native_rigid_motion_set_rotation_abi_observer_expected_return_rva",
                )
            )
            or any(any(normalized[name]) for name in abi_observer_array_names)
        ):
            raise ValueError("unpopulated SetRotation ABI observer fields are nonzero")
    else:
        entry_rip = normalized[
            "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas"
        ]
        post_rip = normalized[
            "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas"
        ]
        entry_return = normalized[
            "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas"
        ]
        if (
            normalized["status"] != "ready"
            or not rotation_reset_required
            or not experiment_present
            or normalized[
                "native_rigid_motion_set_rotation_abi_observer_observation_kind"
            ]
            != "verified-set-rotation-helper-entry-exit"
            or normalized["native_rigid_motion_set_rotation_abi_observer_sample_count"]
            != SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
            or normalized[
                "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count"
            ]
            != SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
            or normalized[
                "native_rigid_motion_set_rotation_abi_observer_post_accepted_count"
            ]
            != SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
            or any(
                normalized[name]
                for name in (
                    "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count",
                    "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count",
                    "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count",
                    "native_rigid_motion_set_rotation_abi_observer_thread_reject_count",
                    "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count",
                )
            )
            or normalized[
                "native_rigid_motion_set_rotation_abi_observer_entry_site_rva"
            ]
            != 0x0A89B70
            or normalized[
                "native_rigid_motion_set_rotation_abi_observer_post_site_rva"
            ]
            != 0x0BE6603
            or normalized[
                "native_rigid_motion_set_rotation_abi_observer_expected_return_rva"
            ]
            != 0x0BE6603
            or entry_rip != [0x0A89B70] * SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
            or post_rip != [0x0BE6603] * SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
            or entry_return != [0x0BE6603] * SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
            or any(
                role & ~0x07
                for role in normalized[
                    "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles"
                ]
                + normalized[
                    "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles"
                ]
            )
        ):
            raise ValueError("SetRotation ABI observer evidence is malformed")
    normalized["native_rigid_motion_set_rotation_direct_jump_rvas"] = (
        _bounded_u64_list(
            record,
            "native_rigid_motion_set_rotation_direct_jump_rvas",
            MAX_DIRECT_JUMP_HOPS,
        )
    )
    jump_count = normalized[
        "native_rigid_motion_set_rotation_direct_jump_count"
    ]
    jump_rvas = normalized[
        "native_rigid_motion_set_rotation_direct_jump_rvas"
    ]
    populated_jump_rvas = sum(value != 0 for value in jump_rvas)
    target_present = normalized[
        "native_rigid_motion_set_rotation_target_present"
    ]
    slot_rva = normalized["native_rigid_motion_set_rotation_slot_rva"]
    resolved_rva = normalized[
        "native_rigid_motion_set_rotation_resolved_rva"
    ]
    valid_target_shape = (
        target_present
        and slot_rva != 0
        and resolved_rva != 0
        and jump_count <= MAX_DIRECT_JUMP_HOPS
        and populated_jump_rvas == jump_count
        and (jump_count == 0 or jump_rvas[0] == slot_rva)
    )
    empty_target_shape = (
        not target_present
        and slot_rva == 0
        and resolved_rva == 0
        and jump_count == 0
        and populated_jump_rvas == 0
    )
    partial_target_shape = (
        not target_present
        and resolved_rva == 0
        and jump_count <= MAX_DIRECT_JUMP_HOPS
        and populated_jump_rvas == jump_count
        and (jump_count == 0 or (slot_rva != 0 and jump_rvas[0] == slot_rva))
    )
    if (rotation_reset_required and not valid_target_shape) or (
        normalized["status"] == "ready"
        and not rotation_reset_required
        and not empty_target_shape
    ) or (
        normalized["status"] != "ready" and not partial_target_shape
    ):
        raise ValueError("native rigid motion SetRotation target is malformed")
    normalized["code_ranges"] = _bounded_code_ranges(record)
    helper_closure_rvas = _bounded_u64_list(
        record,
        "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas",
        MAX_DIRECT_JUMP_HOPS,
    )
    helper_closure_count = normalized[
        "native_rigid_motion_set_rotation_quaternion_helper_closure_count"
    ]
    populated_helper_closure_rvas = sum(value != 0 for value in helper_closure_rvas)
    helper_present = normalized[
        "native_rigid_motion_set_rotation_quaternion_helper_present"
    ]
    helper_rva = normalized[
        "native_rigid_motion_set_rotation_quaternion_helper_rva"
    ]
    helper_call_rva = normalized[
        "native_rigid_motion_set_rotation_quaternion_helper_call_rva"
    ]
    helper_ranges = [
        item
        for item in normalized.get("code_ranges", [])
        if item["role"] == "motion-set-rotation-quaternion-helper"
        and item["target_rva"] == helper_rva
    ]
    helper_closure_ranges = [
        item
        for item in normalized.get("code_ranges", [])
        if item["role"] == "motion-set-rotation-quaternion-helper-closure"
    ]
    set_rotation_ranges = [
        item
        for item in normalized.get("code_ranges", [])
        if item["role"] == "motion-set-rotation"
        and item["target_rva"] == 0x0BE65D0
    ]
    helper_call_in_set_rotation = bool(
        set_rotation_ranges
        and set_rotation_ranges[0]["begin_rva"] <= helper_call_rva
        < set_rotation_ranges[0]["end_rva"]
    )
    exact_set_rotation_range = bool(
        set_rotation_ranges
        and resolved_rva == 0x0BE65D0
        and set_rotation_ranges[0]["begin_rva"] == 0x0BE65D0
        and set_rotation_ranges[0]["end_rva"] == 0x0BE665B
        and set_rotation_ranges[0]["size"] == 139
    )
    exact_helper_range = bool(
        helper_ranges
        and helper_ranges[0]["begin_rva"] == 0x0A89B70
        and helper_ranges[0]["end_rva"] == 0x0A89C07
        and helper_ranges[0]["size"] == 151
    )
    unique_ordered_helper_closure = (
        0 < helper_closure_count <= MAX_DIRECT_JUMP_HOPS
        and helper_closure_rvas[0] == 0x0A89B70
        and all(value != 0 for value in helper_closure_rvas[:helper_closure_count])
        and all(value == 0 for value in helper_closure_rvas[helper_closure_count:])
        and len(set(helper_closure_rvas[:helper_closure_count]))
        == helper_closure_count
        and len(helper_closure_ranges) == helper_closure_count - 1
        and all(
            any(
                item["target_rva"] == value
                and item["role"] == (
                    "motion-set-rotation-quaternion-helper"
                    if index == 0
                    else "motion-set-rotation-quaternion-helper-closure"
                )
                for item in normalized["code_ranges"]
            )
            for index, value in enumerate(
                helper_closure_rvas[:helper_closure_count]
            )
        )
    )
    valid_helper_shape = (
        helper_present
        and helper_rva == 0x0A89B70
        and helper_call_rva == 0x0BE65FE
        and 0 < helper_closure_count <= MAX_DIRECT_JUMP_HOPS
        and populated_helper_closure_rvas == helper_closure_count
        and helper_closure_rvas[0] == helper_rva
        and len(helper_ranges) == 1
        and helper_call_in_set_rotation
        and exact_set_rotation_range
        and exact_helper_range
        and unique_ordered_helper_closure
    )
    empty_helper_shape = (
        not helper_present
        and helper_rva == 0
        and helper_call_rva == 0
        and helper_closure_count == 0
        and populated_helper_closure_rvas == 0
    )
    partial_helper_shape = (
        not helper_present
        and helper_rva == 0
        and helper_closure_count <= MAX_DIRECT_JUMP_HOPS
        and populated_helper_closure_rvas == helper_closure_count
        and (
            helper_closure_count == 0
            or (helper_call_rva != 0 and helper_closure_rvas[0] == 0)
        )
    )
    if (rotation_reset_required and not valid_helper_shape) or (
        normalized["status"] == "ready"
        and not rotation_reset_required
        and not empty_helper_shape
    ) or (
        normalized["status"] != "ready"
        and not valid_helper_shape
        and not empty_helper_shape
        and not partial_helper_shape
    ):
        raise ValueError("native SetRotation quaternion helper is malformed")
    normalized["native_capsule_vertex_a_bits"] = _bounded_int_list(
        record, "native_capsule_vertex_a_bits", 4
    )
    normalized["native_capsule_vertex_b_bits"] = _bounded_int_list(
        record, "native_capsule_vertex_b_bits", 4
    )
    capsule_aabb_fields = (
        "native_capsule_identity_aabb_min_bits",
        "native_capsule_identity_aabb_max_bits",
        "native_capsule_motion_aabb_min_bits",
        "native_capsule_motion_aabb_max_bits",
    )
    for name in capsule_aabb_fields:
        normalized[name] = _bounded_int_list(record, name, 3)
    normalized["native_capsule_distinguishing_rotation_bits"] = (
        _bounded_int_list(
            record, "native_capsule_distinguishing_rotation_bits", 9
        )
    )
    normalized["native_capsule_distinguishing_translation_bits"] = (
        _bounded_int_list(
            record, "native_capsule_distinguishing_translation_bits", 3
        )
    )
    normalized["native_capsule_distinguishing_aabb_min_bits"] = (
        _bounded_int_list(
            record, "native_capsule_distinguishing_aabb_min_bits", 3
        )
    )
    normalized["native_capsule_distinguishing_aabb_max_bits"] = (
        _bounded_int_list(
            record, "native_capsule_distinguishing_aabb_max_bits", 3
        )
    )
    if normalized["native_capsule_aabbs_present"]:
        if normalized["native_capsule_aabb_tolerance_bits"] != 0:
            raise ValueError("native capsule AABB tolerance is not exact zero")
        for minimum_name, maximum_name in (
            capsule_aabb_fields[:2], capsule_aabb_fields[2:]
        ):
            minimum = [
                struct.unpack("<f", struct.pack("<I", value))[0]
                for value in normalized[minimum_name]
            ]
            maximum = [
                struct.unpack("<f", struct.pack("<I", value))[0]
                for value in normalized[maximum_name]
            ]
            if (
                not all(math.isfinite(value) for value in minimum + maximum)
                or any(left > right for left, right in zip(minimum, maximum))
            ):
                raise ValueError("native capsule AABB is malformed")
    elif normalized["native_capsule_aabb_tolerance_bits"] or any(
        any(normalized[name]) for name in capsule_aabb_fields
    ):
        raise ValueError("unpopulated native capsule AABBs are nonzero")
    if normalized["native_capsule_distinguishing_aabb_present"]:
        if (
            tuple(normalized["native_capsule_distinguishing_rotation_bits"])
            != CAPSULE_DISTINGUISHING_ROTATION_BITS
            or tuple(
                normalized["native_capsule_distinguishing_translation_bits"]
            ) != CAPSULE_DISTINGUISHING_TRANSLATION_BITS
        ):
            raise ValueError("native capsule distinguishing transform changed")
        minimum = [
            struct.unpack("<f", struct.pack("<I", value))[0]
            for value in normalized[
                "native_capsule_distinguishing_aabb_min_bits"
            ]
        ]
        maximum = [
            struct.unpack("<f", struct.pack("<I", value))[0]
            for value in normalized[
                "native_capsule_distinguishing_aabb_max_bits"
            ]
        ]
        if (
            not all(math.isfinite(value) for value in minimum + maximum)
            or any(left > right for left, right in zip(minimum, maximum))
        ):
            raise ValueError("native capsule distinguishing AABB is malformed")
    elif any(any(normalized[name]) for name in (
        "native_capsule_distinguishing_rotation_bits",
        "native_capsule_distinguishing_translation_bits",
        "native_capsule_distinguishing_aabb_min_bits",
        "native_capsule_distinguishing_aabb_max_bits",
    )):
        raise ValueError("unpopulated distinguishing capsule AABB is nonzero")
    capsule_ray_fields = (
        ("native_capsule_ray_from_bits", CAPSULE_RAY_COUNT * 3),
        ("native_capsule_ray_to_bits", CAPSULE_RAY_COUNT * 3),
        ("native_capsule_ray_initial_fraction_bits", CAPSULE_RAY_COUNT),
        ("native_capsule_ray_hit_bits", CAPSULE_RAY_COUNT),
        ("native_capsule_ray_normal_bits", CAPSULE_RAY_COUNT * 3),
        ("native_capsule_ray_fraction_bits", CAPSULE_RAY_COUNT),
        ("native_capsule_ray_extra_info_bits", CAPSULE_RAY_COUNT),
        ("native_capsule_ray_shape_key_bits", CAPSULE_RAY_COUNT),
        ("native_capsule_ray_hierarchy_key_bits", CAPSULE_RAY_COUNT * 8),
        ("native_capsule_ray_hierarchy_index_bits", CAPSULE_RAY_COUNT),
    )
    for name, length in capsule_ray_fields:
        normalized[name] = _bounded_int_list(record, name, length)
    if normalized["native_capsule_rays_present"]:
        fixture = CAPSULE_FIXTURE_RESULTS.get(record.get("model_path"))
        if fixture is None:
            raise ValueError("native capsule model is not an exact schema-17 fixture")
        expected_hits, expected_extra_info = fixture
        if (
            tuple(normalized["native_capsule_ray_from_bits"])
            != CAPSULE_RAY_FROM_BITS
            or tuple(normalized["native_capsule_ray_to_bits"])
            != CAPSULE_RAY_TO_BITS
            or tuple(normalized["native_capsule_ray_initial_fraction_bits"])
            != CAPSULE_RAY_INITIAL_FRACTION_BITS
            or normalized["native_capsule_ray_hit_bits"] != expected_hits
            or normalized["native_capsule_ray_shape_key_bits"]
            != [UINT32_MAX] * CAPSULE_RAY_COUNT
            or normalized["native_capsule_ray_hierarchy_key_bits"]
            != [UINT32_MAX] * (CAPSULE_RAY_COUNT * 8)
            or normalized["native_capsule_ray_hierarchy_index_bits"]
            != [0] * CAPSULE_RAY_COUNT
        ):
            raise ValueError("native capsule ray inputs/results changed")
        for ray, hit in enumerate(normalized["native_capsule_ray_hit_bits"]):
            extra_info = normalized["native_capsule_ray_extra_info_bits"][ray]
            if extra_info != expected_extra_info[ray]:
                raise ValueError("native capsule ray inputs/results changed")
            initial_fraction = _float32_from_bits(
                normalized["native_capsule_ray_initial_fraction_bits"][ray]
            )
            fraction = _float32_from_bits(
                normalized["native_capsule_ray_fraction_bits"][ray]
            )
            hierarchy_index = struct.unpack(
                "<i",
                struct.pack(
                    "<I",
                    normalized["native_capsule_ray_hierarchy_index_bits"][ray],
                ),
            )[0]
            normals = [
                _float32_from_bits(value)
                for value in normalized["native_capsule_ray_normal_bits"][
                    ray * 3 : ray * 3 + 3
                ]
            ]
            if (
                not math.isfinite(initial_fraction)
                or not 0.0 < initial_fraction <= 1.0
                or not math.isfinite(fraction)
                or fraction < 0.0
                or fraction > initial_fraction
                or hierarchy_index < 0
                or hierarchy_index >= 8
            ):
                raise ValueError("native capsule ray output is malformed")
            if hit:
                if fraction >= initial_fraction or not all(
                    math.isfinite(value) for value in normals
                ):
                    raise ValueError("native capsule ray hit is malformed")
            elif (
                normalized["native_capsule_ray_fraction_bits"][ray]
                != normalized["native_capsule_ray_initial_fraction_bits"][ray]
                or not all(math.isnan(value) for value in normals)
            ):
                raise ValueError("native capsule ray miss is malformed")
    elif any(
        any(normalized[name]) for name, _ in capsule_ray_fields
    ):
        raise ValueError("unpopulated native capsule ray fields are nonzero")
    capsule_scalar_names = (
        "native_capsule_radius_bits",
        "native_world_scale_bits",
        "native_world_scale_inverse_bits",
    )
    if normalized["native_capsule_fields_present"]:
        values = [
            normalized[name] for name in capsule_scalar_names
        ] + normalized["native_capsule_vertex_a_bits"] + normalized[
            "native_capsule_vertex_b_bits"
        ]
        float_values = [
            struct.unpack("<f", struct.pack("<I", value))[0]
            for value in values
        ]
        if (
            normalized["native_root_shape_vtable_match"] != "hkpCapsuleShape"
            or normalized["native_root_shape_type"] != "hkpCapsuleShape"
            or not all(math.isfinite(value) for value in float_values)
            or float_values[0] < 0.0
            or float_values[1] <= 0.0
            or float_values[2] <= 0.0
        ):
            raise ValueError("native capsule fields are malformed")
    elif any(normalized[name] for name in capsule_scalar_names) or any(
        normalized["native_capsule_vertex_a_bits"]
    ) or any(normalized["native_capsule_vertex_b_bits"]):
        raise ValueError("unpopulated native capsule fields are nonzero")
    normalized["vtable_targets"] = _bounded_vtable_targets(
        record, "native_root_shape_vtable_targets"
    )
    if normalized["native_root_shape_vtable_digest"]:
        expected_vtable_digest = vtable_target_digest(
            normalized["vtable_targets"],
            normalized["native_root_shape_vtable_targets_complete"],
        )
        if normalized["native_root_shape_vtable_digest"] != expected_vtable_digest:
            raise ValueError("native vtable target digest disagrees with prefix")
    elif (
        normalized["vtable_targets"]
        or normalized["native_root_shape_vtable_targets_complete"]
    ):
        raise ValueError("native vtable prefix lacks its digest")
    normalized["rtti_bases"] = _bounded_rtti_bases(record)
    normalized["container_vtable_targets"] = _bounded_vtable_targets(
        record, "native_root_shape_container_vtable_targets"
    )
    if normalized["native_root_shape_container_present"]:
        expected_container_digest = vtable_target_digest(
            normalized["container_vtable_targets"],
            normalized["native_root_shape_container_vtable_targets_complete"],
        )
        if (
            not _is_digest(normalized["native_root_shape_container_vtable_digest"])
            or normalized["native_root_shape_container_vtable_digest"]
            != expected_container_digest
        ):
            raise ValueError(
                "native container vtable target digest disagrees with prefix"
            )
    elif (
        normalized["container_vtable_targets"]
        or normalized["native_root_shape_container_vtable_targets_complete"]
        or normalized["native_root_shape_container_vtable_digest"]
    ):
        raise ValueError("malformed unpopulated native container vtable evidence")
    if normalized["native_root_shape_container_present"]:
        if normalized["native_root_shape_container_type"] == "unmatched":
            if (
                normalized["status"] == "ready"
                or normalized["native_root_shape_container_vtable_match"]
                != "unmatched"
                or normalized["native_root_shape_container_vtable_rva"] == 0
            ):
                raise ValueError("malformed scaled MOPP container identity")
        elif normalized["native_root_shape_container_type"] == "hkpShapeContainer":
            if (
                normalized["native_root_shape_container_vtable_match"]
                != "hkpShapeContainer"
                or normalized["native_root_shape_container_vtable_rva"] == 0
            ):
                raise ValueError("malformed scaled MOPP container identity")
        elif normalized["native_root_shape_container_type"] == (
            "hkpSingleShapeContainer"
        ):
            if (
                normalized["native_root_shape_container_vtable_match"]
                != "hkpSingleShapeContainer"
                or normalized["native_root_shape_container_vtable_rva"] == 0
            ):
                raise ValueError("malformed scaled MOPP container identity")
            if normalized["native_root_shape_child_present"] and (
                not 0 <= normalized["native_root_shape_container_offset"] <= 0x1000
                or normalized["native_root_shape_container_child_offset"] != 8
            ):
                raise ValueError("malformed scaled MOPP child boundary")
        else:
            raise ValueError("malformed scaled MOPP container identity")
        if normalized["native_root_shape_child_present"] and (
            normalized["native_root_shape_child_vtable_rva"] == 0
            or not normalized["native_root_shape_child_vtable_match"]
            or normalized["native_root_shape_child_vtable_match"] == "unmatched"
        ):
            raise ValueError("malformed scaled MOPP child boundary")
        if normalized["native_root_shape_child_user_data_present"] and (
            normalized["native_root_shape_child_user_data_vtable_rva"] == 0
            or normalized["native_root_shape_child_user_data_vtable_match"]
            != "bhkCompressedMeshShape"
        ):
            raise ValueError("malformed scaled MOPP child wrapper boundary")
    else:
        if (
            normalized["native_root_shape_container_type"]
            or normalized["native_root_shape_container_vtable_rva"]
            or normalized["native_root_shape_container_vtable_match"]
            or normalized["native_root_shape_container_offset"]
            or normalized["native_root_shape_container_child_offset"]
            or normalized["native_root_shape_child_present"]
            or normalized["native_root_shape_child_runtime_type"]
            or normalized["native_root_shape_child_vtable_rva"]
            or normalized["native_root_shape_child_vtable_match"]
            or normalized["native_root_shape_child_user_data_present"]
            or normalized["native_root_shape_child_user_data_vtable_rva"]
            or normalized["native_root_shape_child_user_data_vtable_match"]
        ):
            raise ValueError("malformed unpopulated scaled MOPP boundary")
    if normalized["status"] != "ready" and (
        normalized["native_root_shape_container_offset"]
        or normalized["native_root_shape_container_child_offset"]
        or normalized["native_root_shape_child_present"]
        or normalized["native_root_shape_child_runtime_type"]
        or normalized["native_root_shape_child_vtable_rva"]
        or normalized["native_root_shape_child_vtable_match"]
        or normalized["native_root_shape_child_user_data_present"]
        or normalized["native_root_shape_child_user_data_vtable_rva"]
        or normalized["native_root_shape_child_user_data_vtable_match"]
    ):
        raise ValueError("partial scaled MOPP boundary contains child data")
    set_rotation_ranges = [
        item
        for item in normalized["code_ranges"]
        if item["role"] == "motion-set-rotation"
        and item["target_rva"] == resolved_rva
    ]
    adapter_ranges = [
        item
        for item in normalized["code_ranges"]
        if item["role"] == "motion-set-rotation-adapter"
        and item["target_rva"] in jump_rvas
    ]
    if (
        rotation_reset_required
        and (
            len(set_rotation_ranges) != 1
            or len(adapter_ranges) != jump_count
        )
    ) or (
        not rotation_reset_required and set_rotation_ranges
    ):
        raise ValueError("native rigid motion SetRotation code range is malformed")
    arrays: dict[str, object] = {}
    for name in ARRAY_NAMES:
        value = record.get(name)
        if not isinstance(value, dict):
            raise ValueError(f"capture array {name!r} is missing or malformed")
        count = value.get("count")
        capacity = value.get("capacity")
        digest = value.get("digest")
        if (
            isinstance(count, bool)
            or not isinstance(count, int)
            or count < 0
            or count > MAX_ARRAY_ELEMENTS
            or isinstance(capacity, bool)
            or not isinstance(capacity, int)
            or capacity < count
            or capacity > MAX_ARRAY_ELEMENTS
            or not (
                _is_digest(digest)
                or (digest == "" and count == 0 and capacity == 0)
            )
        ):
            raise ValueError(f"capture array {name!r} is unbounded or malformed")
        arrays[name] = {
            "count": count,
            "capacity": capacity,
            "digest": digest,
        }
    normalized["arrays"] = arrays
    normalized["transform_values"] = _bounded_detail_values(
        record, "transform_values", ("translation", "rotation", "scale")
    )
    normalized["chunk_values"] = _bounded_detail_values(
        record, "chunk_values", ("transform_index", "material_info")
    )
    return normalized


def _bounded_int_list(
    record: dict[str, object], name: str, expected_length: int
) -> list[int]:
    value = record.get(name)
    if not isinstance(value, list) or len(value) != expected_length:
        raise ValueError(f"capture field {name!r} is missing or malformed")
    result: list[int] = []
    for item in value:
        if (
            isinstance(item, bool)
            or not isinstance(item, int)
            or item < 0
            or item > UINT32_MAX
        ):
            raise ValueError(f"capture field {name!r} contains an invalid integer")
        result.append(item)
    return result


def _bounded_u64_list(
    record: dict[str, object], name: str, expected_length: int
) -> list[int]:
    value = record.get(name)
    if not isinstance(value, list) or len(value) != expected_length:
        raise ValueError(f"capture field {name!r} is missing or malformed")
    result: list[int] = []
    for item in value:
        if (
            isinstance(item, bool)
            or not isinstance(item, int)
            or item < 0
            or item > UINT64_MAX
        ):
            raise ValueError(f"capture field {name!r} contains an invalid integer")
        result.append(item)
    return result


def _bounded_vtable_targets(
    record: dict[str, object], field_name: str
) -> list[dict[str, object]]:
    value = record.get(field_name)
    if not isinstance(value, list) or len(value) > MAX_VTABLE_TARGETS:
        raise ValueError(f"{field_name} list is missing or unbounded")
    result: list[dict[str, object]] = []
    for item in value:
        if not isinstance(item, dict):
            raise ValueError(f"{field_name} item is malformed")
        rva = item.get("rva")
        classification = item.get("classification")
        if (
            isinstance(rva, bool)
            or not isinstance(rva, int)
            or rva < 0
            or rva > UINT64_MAX
            or not isinstance(classification, str)
            or not classification
            or len(classification) > MAX_STRING_BYTES
        ):
            raise ValueError(f"{field_name} item is malformed")
        if classification != "null" and rva == 0:
            raise ValueError(f"{field_name} has an invalid RVA")
        result.append({"rva": rva, "classification": classification})
    return result


def _bounded_code_ranges(record: dict[str, object]) -> list[dict[str, object]]:
    value = record.get("native_root_shape_code_ranges")
    if not isinstance(value, list) or len(value) > MAX_CODE_RANGES:
        raise ValueError("loaded code range list is missing or unbounded")
    result: list[dict[str, object]] = []
    seen_targets: set[int] = set()
    aggregate = 0
    for item in value:
        if not isinstance(item, dict):
            raise ValueError("loaded code range item is malformed")
        role = item.get("role")
        target_rva = item.get("target_rva")
        begin_rva = item.get("begin_rva")
        end_rva = item.get("end_rva")
        size = item.get("size")
        digest = item.get("digest")
        raw_dump_written = item.get("raw_dump_written")
        if (
            not isinstance(role, str)
            or not role
            or len(role) > MAX_STRING_BYTES
            or isinstance(target_rva, bool)
            or not isinstance(target_rva, int)
            or target_rva == 0
            or target_rva > UINT64_MAX
            or isinstance(begin_rva, bool)
            or not isinstance(begin_rva, int)
            or begin_rva >= UINT64_MAX
            or isinstance(end_rva, bool)
            or not isinstance(end_rva, int)
            or end_rva <= begin_rva
            or end_rva > UINT64_MAX
            or target_rva < begin_rva
            or target_rva >= end_rva
            or isinstance(size, bool)
            or not isinstance(size, int)
            or size <= 0
            or size > MAX_CODE_RANGE_BYTES
            or end_rva - begin_rva != size
            or not _is_digest(digest)
            or not isinstance(raw_dump_written, bool)
            or raw_dump_written
        ):
            raise ValueError("loaded code range item is malformed or retains raw bytes")
        if target_rva in seen_targets:
            raise ValueError("loaded code range has duplicate target")
        seen_targets.add(target_rva)
        if aggregate > MAX_CODE_AGGREGATE_BYTES - size:
            raise ValueError("loaded code range aggregate exceeds bound")
        aggregate += size
        result.append(
            {
                "role": role,
                "target_rva": target_rva,
                "begin_rva": begin_rva,
                "end_rva": end_rva,
                "size": size,
                "digest": digest,
                "raw_dump_written": raw_dump_written,
            }
        )
    return result


def _bounded_rtti_bases(record: dict[str, object]) -> list[dict[str, object]]:
    value = record.get("native_root_shape_rtti_bases")
    if not isinstance(value, list) or len(value) > MAX_RTTI_BASES:
        raise ValueError("native RTTI base list is missing or unbounded")
    result: list[dict[str, object]] = []
    for item in value:
        if not isinstance(item, dict):
            raise ValueError("native RTTI base item is malformed")
        name = item.get("type_name")
        if not isinstance(name, str) or not name or len(name) > MAX_STRING_BYTES:
            raise ValueError("native RTTI base name is malformed")
        offsets: dict[str, int] = {}
        for field in ("mdisp", "pdisp", "vdisp"):
            offset = item.get(field)
            if (
                isinstance(offset, bool)
                or not isinstance(offset, int)
                or offset < INT32_MIN
                or offset > INT32_MAX
            ):
                raise ValueError("native RTTI base offset is malformed")
            offsets[field] = offset
        attributes = item.get("attributes")
        if (
            isinstance(attributes, bool)
            or not isinstance(attributes, int)
            or attributes < 0
            or attributes > UINT32_MAX
        ):
            raise ValueError("native RTTI base attributes are malformed")
        result.append({"type_name": name, **offsets, "attributes": attributes})
    return result


def _bounded_detail_values(
    record: dict[str, object], name: str, fields: tuple[str, ...]
) -> list[dict[str, object]]:
    value = record.get(name)
    if not isinstance(value, list) or len(value) > MAX_DETAIL_ELEMENTS:
        raise ValueError(f"capture field {name!r} is missing or unbounded")
    result: list[dict[str, object]] = []
    for item in value:
        if not isinstance(item, dict):
            raise ValueError(f"capture field {name!r} contains a malformed item")
        normalized: dict[str, object] = {}
        for field in fields:
            field_value = item.get(field)
            if isinstance(field_value, list):
                if len(field_value) != 4 or any(
                    isinstance(element, bool)
                    or not isinstance(element, int)
                    or element < 0
                    or element > UINT32_MAX
                    for element in field_value
                ):
                    raise ValueError(f"capture field {name!r} contains malformed bits")
                normalized[field] = list(field_value)
            elif (
                isinstance(field_value, bool)
                or not isinstance(field_value, int)
                or field_value < 0
                or field_value > UINT32_MAX
            ):
                raise ValueError(f"capture field {name!r} contains malformed values")
            else:
                normalized[field] = field_value
        result.append(normalized)
    return result


def _float32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def _float32_from_bits(value: int) -> float:
    return struct.unpack("<f", struct.pack("<I", value))[0]


def _float32_bits(value: float) -> int:
    return struct.unpack("<I", struct.pack("<f", value))[0]


_CAPSULE_TERM_NAMES = ("translation", "product0", "product1", "product2")


def _addition_trees(terms: tuple[int, ...]) -> list[object]:
    if len(terms) == 1:
        return [terms[0]]
    result: list[object] = []
    for split in range(1, len(terms)):
        for left in _addition_trees(terms[:split]):
            for right in _addition_trees(terms[split:]):
                result.append((left, right))
    return result


def _canonical_addition_tree(expression: object) -> str:
    if isinstance(expression, int):
        return _CAPSULE_TERM_NAMES[expression]
    left, right = expression  # type: ignore[misc]
    operands = sorted(
        (_canonical_addition_tree(left), _canonical_addition_tree(right))
    )
    return f"({operands[0]}+{operands[1]})"


def _separate_mul_add_trees() -> dict[str, object]:
    """Return the 15 commutative addition trees over four labeled terms."""

    result: dict[str, object] = {}
    for permutation in itertools.permutations(range(4)):
        for expression in _addition_trees(permutation):
            result[_canonical_addition_tree(expression)] = expression
    return dict(sorted(result.items()))


CAPSULE_SEPARATE_MUL_ADD_TREES = _separate_mul_add_trees()


def _evaluate_f32_addition_tree(
    expression: object, values: list[float]
) -> float:
    if isinstance(expression, int):
        return values[expression]
    left, right = expression  # type: ignore[misc]
    return _float32(
        _evaluate_f32_addition_tree(left, values) +
        _evaluate_f32_addition_tree(right, values)
    )


def _capsule_distinguishing_candidate(
    record: dict[str, object], expression: object
) -> tuple[list[int], list[int]]:
    """Evaluate one separate-rounded-multiply/add association candidate."""

    radius = _float32_from_bits(record["native_capsule_radius_bits"])
    rotation = [
        _float32_from_bits(value)
        for value in record["native_capsule_distinguishing_rotation_bits"]
    ]
    translation = [
        _float32_from_bits(value)
        for value in record["native_capsule_distinguishing_translation_bits"]
    ]
    endpoints = [
        [_float32_from_bits(value) for value in record[name][:3]]
        for name in (
            "native_capsule_vertex_a_bits",
            "native_capsule_vertex_b_bits",
        )
    ]
    transformed: list[list[float]] = []
    for endpoint in endpoints:
        point: list[float] = []
        for axis in range(3):
            terms = [translation[axis]] + [
                _float32(rotation[column * 3 + axis] * endpoint[column])
                for column in range(3)
            ]
            point.append(_evaluate_f32_addition_tree(expression, terms))
        transformed.append(point)
    minimum = [
        _float32_bits(
            _float32(min(point[axis] for point in transformed) - radius)
        )
        for axis in range(3)
    ]
    maximum = [
        _float32_bits(
            _float32(max(point[axis] for point in transformed) + radius)
        )
        for axis in range(3)
    ]
    return minimum, maximum


def _matching_capsule_distinguishing_candidates(
    record: dict[str, object]
) -> list[str]:
    if not record["native_capsule_distinguishing_aabb_present"]:
        return []
    actual = (
        record["native_capsule_distinguishing_aabb_min_bits"],
        record["native_capsule_distinguishing_aabb_max_bits"],
    )
    return [
        name
        for name, expression in CAPSULE_SEPARATE_MUL_ADD_TREES.items()
        if _capsule_distinguishing_candidate(record, expression) == actual
    ]


def _f32_add(left: float, right: float) -> float:
    return _float32(left + right)


def _f32_sub(left: float, right: float) -> float:
    return _float32(left - right)


def _f32_mul(left: float, right: float) -> float:
    return _float32(left * right)


def _f32_vec_sub(left: list[float], right: list[float]) -> list[float]:
    return [_f32_sub(a, b) for a, b in zip(left, right)]


def _f32_dot(left: list[float], right: list[float]) -> float:
    products = [_f32_mul(a, b) for a, b in zip(left, right)]
    return _f32_add(_f32_add(products[0], products[1]), products[2])


def _project_capsule_ray_v1(
    vertex_a: list[float],
    vertex_b: list[float],
    radius: float,
    ray_from: list[float],
    ray_to: list[float],
    maximum_fraction: float = 1.0,
) -> tuple[int, int, int]:
    """Conventional analytic binary32 capsule ray; explicitly non-native."""

    axis = _f32_vec_sub(vertex_b, vertex_a)
    origin = _f32_vec_sub(ray_from, vertex_a)
    direction = _f32_vec_sub(ray_to, ray_from)
    axis_squared = _f32_dot(axis, axis)
    axis_direction = _f32_dot(axis, direction)
    axis_origin = _f32_dot(axis, origin)
    direction_squared = _f32_dot(direction, direction)
    direction_origin = _f32_dot(direction, origin)
    origin_squared = _f32_dot(origin, origin)
    radius_squared = _f32_mul(radius, radius)
    quadratic_a = _f32_sub(
        _f32_mul(axis_squared, direction_squared),
        _f32_mul(axis_direction, axis_direction),
    )
    quadratic_b = _f32_sub(
        _f32_mul(axis_squared, direction_origin),
        _f32_mul(axis_origin, axis_direction),
    )
    quadratic_c = _f32_sub(
        _f32_sub(
            _f32_mul(axis_squared, origin_squared),
            _f32_mul(axis_origin, axis_origin),
        ),
        _f32_mul(radius_squared, axis_squared),
    )
    discriminant = _f32_sub(
        _f32_mul(quadratic_b, quadratic_b),
        _f32_mul(quadratic_a, quadratic_c),
    )
    if discriminant < 0.0 or quadratic_a == 0.0:
        return 0, _float32_bits(maximum_fraction), UINT32_MAX
    root = _float32(math.sqrt(discriminant))
    fraction = _float32(
        _f32_sub(-quadratic_b, root) / quadratic_a
    )
    projection = _f32_add(
        axis_origin, _f32_mul(fraction, axis_direction)
    )
    if (
        0.0 < projection < axis_squared
        and 0.0 <= fraction < maximum_fraction
    ):
        return 1, _float32_bits(fraction), 2

    cap_origin = origin if projection <= 0.0 else _f32_vec_sub(
        ray_from, vertex_b
    )
    cap_b = _f32_dot(direction, cap_origin)
    cap_c = _f32_sub(_f32_dot(cap_origin, cap_origin), radius_squared)
    cap_discriminant = _f32_sub(
        _f32_mul(cap_b, cap_b),
        _f32_mul(direction_squared, cap_c),
    )
    if cap_discriminant < 0.0 or direction_squared == 0.0:
        return 0, _float32_bits(maximum_fraction), UINT32_MAX
    fraction = _float32(
        _f32_sub(-cap_b, _float32(math.sqrt(cap_discriminant))) /
        direction_squared
    )
    if not 0.0 <= fraction < maximum_fraction:
        return 0, _float32_bits(maximum_fraction), UINT32_MAX
    return 1, _float32_bits(fraction), 0 if projection <= 0.0 else 1


def _project_capsule_rays_v1(
    record: dict[str, object]
) -> tuple[list[int], list[int], list[int]]:
    if not record["native_capsule_rays_present"]:
        return [], [], []
    vertex_a = [
        _float32_from_bits(value)
        for value in record["native_capsule_vertex_a_bits"][:3]
    ]
    vertex_b = [
        _float32_from_bits(value)
        for value in record["native_capsule_vertex_b_bits"][:3]
    ]
    radius = _float32_from_bits(record["native_capsule_radius_bits"])
    hits: list[int] = []
    fractions: list[int] = []
    hit_types: list[int] = []
    for ray in range(CAPSULE_RAY_COUNT):
        offset = ray * 3
        ray_from = [
            _float32_from_bits(value)
            for value in record["native_capsule_ray_from_bits"][
                offset : offset + 3
            ]
        ]
        ray_to = [
            _float32_from_bits(value)
            for value in record["native_capsule_ray_to_bits"][
                offset : offset + 3
            ]
        ]
        maximum_fraction = _float32_from_bits(
            record["native_capsule_ray_initial_fraction_bits"][ray]
        )
        hit, fraction, hit_type = _project_capsule_ray_v1(
            vertex_a,
            vertex_b,
            radius,
            ray_from,
            ray_to,
            maximum_fraction,
        )
        hits.append(hit)
        fractions.append(fraction)
        hit_types.append(hit_type)
    return hits, fractions, hit_types


def _capsule_aabb_candidate(
    record: dict[str, object], transform: bool
) -> tuple[list[int], list[int]]:
    """Project comparator: binary32 column transform, then radius expansion."""

    radius = _float32_from_bits(record["native_capsule_radius_bits"])
    endpoints = [
        [_float32_from_bits(value) for value in record[name][:3]]
        for name in (
            "native_capsule_vertex_a_bits",
            "native_capsule_vertex_b_bits",
        )
    ]
    if transform:
        rotation = [
            _float32_from_bits(value)
            for value in record["native_rigid_motion_rotation_bits"]
        ]
        translation = [
            _float32_from_bits(value)
            for value in record["native_rigid_motion_translation_bits"]
        ]
        transformed: list[list[float]] = []
        for endpoint in endpoints:
            point: list[float] = []
            for axis in range(3):
                value = translation[axis]
                for column in range(3):
                    product = _float32(
                        rotation[column * 3 + axis] * endpoint[column]
                    )
                    value = _float32(value + product)
                point.append(value)
            transformed.append(point)
        endpoints = transformed
    minimum = [
        _float32_bits(_float32(min(point[axis] for point in endpoints) - radius))
        for axis in range(3)
    ]
    maximum = [
        _float32_bits(_float32(max(point[axis] for point in endpoints) + radius))
        for axis in range(3)
    ]
    return minimum, maximum


def bounded_summary(record: dict[str, object]) -> dict[str, object]:
    if record.get("schema") == LEGACY_CAPTURE_SCHEMA:
        record = dict(record)
        record.setdefault("native_rigid_motion_set_rotation_trace_discriminator_present", False)
        record.setdefault("native_rigid_motion_set_rotation_trace_discriminator_observation_kind", "")
    arrays = {
        name: record[name]["count"]  # type: ignore[index]
        for name in ARRAY_NAMES
    }
    digest_name = "semantic_digest" if record["status"] == "ready" else "diagnostic_digest"
    identity_candidate = _capsule_aabb_candidate(record, False)
    motion_candidate = _capsule_aabb_candidate(record, True)
    distinguishing_candidates = _matching_capsule_distinguishing_candidates(
        record
    )
    project_ray_hits, project_ray_fractions, project_ray_types = (
        _project_capsule_rays_v1(record)
    )
    ray_fraction_ulp_deltas = [
        project - native
        for project, native, hit in zip(
            project_ray_fractions,
            record["native_capsule_ray_fraction_bits"],
            record["native_capsule_ray_hit_bits"],
        )
        if hit
    ]
    summary = {
        "status": record["status"],
        "digest": record[digest_name],
        "scene_object_count": record["scene_object_count"],
        "maximum_depth": record["maximum_depth"],
        "collision_owner_count": record["collision_owner_count"],
        "collision_object_type": record["collision_object_type"],
        "body_type": record["body_type"],
        "native_rigid_type": record["native_rigid_type"],
        "native_root_shape_type": record["native_root_shape_type"],
        "mopp_type": record["mopp_type"],
        "compressed_shape_type": record["compressed_shape_type"],
        "mopp_data_bytes": record["mopp_data_bytes"],
        "mopp_digest": record["mopp_digest"],
        "native_root_shape_runtime_type": record["native_root_shape_runtime_type"],
        "collision_owner_transforms_present": record[
            "collision_owner_transforms_present"
        ],
        "collision_owner_local_rotation_bits": record[
            "collision_owner_local_rotation_bits"
        ],
        "collision_owner_local_translation_bits": record[
            "collision_owner_local_translation_bits"
        ],
        "collision_owner_local_scale_bits": record[
            "collision_owner_local_scale_bits"
        ],
        "collision_owner_world_rotation_bits": record[
            "collision_owner_world_rotation_bits"
        ],
        "collision_owner_world_translation_bits": record[
            "collision_owner_world_translation_bits"
        ],
        "collision_owner_world_scale_bits": record[
            "collision_owner_world_scale_bits"
        ],
        "native_rigid_motion_transform_present": record[
            "native_rigid_motion_transform_present"
        ],
        "native_rigid_motion_rotation_bits": record[
            "native_rigid_motion_rotation_bits"
        ],
        "native_rigid_motion_translation_bits": record[
            "native_rigid_motion_translation_bits"
        ],
        "native_rigid_motion_quaternions_present": record[
            "native_rigid_motion_quaternions_present"
        ],
        "native_rigid_motion_quaternion0_bits": record[
            "native_rigid_motion_quaternion0_bits"
        ],
        "native_rigid_motion_quaternion1_bits": record[
            "native_rigid_motion_quaternion1_bits"
        ],
        "native_rigid_motion_rotation_reset_present": record[
            "native_rigid_motion_rotation_reset_present"
        ],
        "native_rigid_motion_identity_reset_rotation_bits": record[
            "native_rigid_motion_identity_reset_rotation_bits"
        ],
        "native_rigid_motion_identity_reset_quaternion0_bits": record[
            "native_rigid_motion_identity_reset_quaternion0_bits"
        ],
        "native_rigid_motion_identity_reset_quaternion1_bits": record[
            "native_rigid_motion_identity_reset_quaternion1_bits"
        ],
        "native_rigid_motion_restored_rotation_bits": record[
            "native_rigid_motion_restored_rotation_bits"
        ],
        "native_rigid_motion_restored_quaternion0_bits": record[
            "native_rigid_motion_restored_quaternion0_bits"
        ],
        "native_rigid_motion_restored_quaternion1_bits": record[
            "native_rigid_motion_restored_quaternion1_bits"
        ],
        "native_rigid_motion_set_rotation_experiment_present": record[
            "native_rigid_motion_set_rotation_experiment_present"
        ],
        "native_rigid_motion_set_rotation_trace_discriminator_present": record[
            "native_rigid_motion_set_rotation_trace_discriminator_present"
        ],
        "native_rigid_motion_set_rotation_trace_discriminator_observation_kind": record[
            "native_rigid_motion_set_rotation_trace_discriminator_observation_kind"
        ],
        "native_rigid_motion_set_rotation_experiment_observation_kind": record[
            "native_rigid_motion_set_rotation_experiment_observation_kind"
        ],
        "native_rigid_motion_set_rotation_experiment_sample_count": record[
            "native_rigid_motion_set_rotation_experiment_sample_count"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_present": record[
            "native_rigid_motion_set_rotation_range_nonalias_present"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_observation_kind": record[
            "native_rigid_motion_set_rotation_range_nonalias_observation_kind"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_sample_count": record[
            "native_rigid_motion_set_rotation_range_nonalias_sample_count"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes": record[
            "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes": record[
            "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count": record[
            "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count": record[
            "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count": record[
            "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count": record[
            "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count"
        ],
        "native_rigid_motion_set_rotation_range_nonalias_refusal_count": record[
            "native_rigid_motion_set_rotation_range_nonalias_refusal_count"
        ],
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": record[
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
        ],
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits": record[
            "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
        ],
        "native_rigid_motion_set_rotation_experiment_output_translation_bits": record[
            "native_rigid_motion_set_rotation_experiment_output_translation_bits"
        ],
        "native_rigid_motion_set_rotation_experiment_original_matrix_bits": record[
            "native_rigid_motion_set_rotation_experiment_original_matrix_bits"
        ],
        "native_rigid_motion_set_rotation_constant_operands_present": record[
            "native_rigid_motion_set_rotation_constant_operands_present"
        ],
        "native_rigid_motion_set_rotation_constant_operand_rvas": record[
            "native_rigid_motion_set_rotation_constant_operand_rvas"
        ],
        "native_rigid_motion_set_rotation_constant_operand_digests": record[
            "native_rigid_motion_set_rotation_constant_operand_digests"
        ],
        "native_rigid_motion_set_rotation_mxcsr_present": record[
            "native_rigid_motion_set_rotation_mxcsr_present"
        ],
        "native_rigid_motion_set_rotation_experiment_restored_matrix_bits": record[
            "native_rigid_motion_set_rotation_experiment_restored_matrix_bits"
        ],
        "native_rigid_motion_set_rotation_abi_observer_present": record[
            "native_rigid_motion_set_rotation_abi_observer_present"
        ],
        "native_rigid_motion_set_rotation_abi_observer_observation_kind": record[
            "native_rigid_motion_set_rotation_abi_observer_observation_kind"
        ],
        "native_rigid_motion_set_rotation_abi_observer_sample_count": record[
            "native_rigid_motion_set_rotation_abi_observer_sample_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_post_accepted_count": record[
            "native_rigid_motion_set_rotation_abi_observer_post_accepted_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count": record[
            "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count": record[
            "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count": record[
            "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_thread_reject_count": record[
            "native_rigid_motion_set_rotation_abi_observer_thread_reject_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count": record[
            "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_site_rva": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_site_rva"
        ],
        "native_rigid_motion_set_rotation_abi_observer_post_site_rva": record[
            "native_rigid_motion_set_rotation_abi_observer_post_site_rva"
        ],
        "native_rigid_motion_set_rotation_abi_observer_expected_return_rva": record[
            "native_rigid_motion_set_rotation_abi_observer_expected_return_rva"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas"
        ],
        "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas": record[
            "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_mxcsr": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_mxcsr"
        ],
        "native_rigid_motion_set_rotation_abi_observer_post_mxcsr": record[
            "native_rigid_motion_set_rotation_abi_observer_post_mxcsr"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles"
        ],
        "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles": record[
            "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles"
        ],
        "native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits": record[
            "native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits"
        ],
        "native_rigid_motion_set_rotation_abi_observer_post_xmm_bits": record[
            "native_rigid_motion_set_rotation_abi_observer_post_xmm_bits"
        ],
        "native_rigid_motion_set_rotation_target_present": record[
            "native_rigid_motion_set_rotation_target_present"
        ],
        "native_rigid_motion_set_rotation_slot_rva": record[
            "native_rigid_motion_set_rotation_slot_rva"
        ],
        "native_rigid_motion_set_rotation_resolved_rva": record[
            "native_rigid_motion_set_rotation_resolved_rva"
        ],
        "native_rigid_motion_set_rotation_direct_jump_count": record[
            "native_rigid_motion_set_rotation_direct_jump_count"
        ],
        "native_rigid_motion_set_rotation_direct_jump_rvas": record[
            "native_rigid_motion_set_rotation_direct_jump_rvas"
        ],
        "native_rigid_motion_set_rotation_quaternion_helper_present": record[
            "native_rigid_motion_set_rotation_quaternion_helper_present"
        ],
        "native_rigid_motion_set_rotation_quaternion_helper_rva": record[
            "native_rigid_motion_set_rotation_quaternion_helper_rva"
        ],
        "native_rigid_motion_set_rotation_quaternion_helper_call_rva": record[
            "native_rigid_motion_set_rotation_quaternion_helper_call_rva"
        ],
        "native_rigid_motion_set_rotation_quaternion_helper_closure_count": record[
            "native_rigid_motion_set_rotation_quaternion_helper_closure_count"
        ],
        "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas": record[
            "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas"
        ],
        "native_capsule_fields_present": record[
            "native_capsule_fields_present"
        ],
        "native_capsule_radius_bits": record["native_capsule_radius_bits"],
        "native_capsule_vertex_a_bits": record[
            "native_capsule_vertex_a_bits"
        ],
        "native_capsule_vertex_b_bits": record[
            "native_capsule_vertex_b_bits"
        ],
        "native_capsule_aabbs_present": record[
            "native_capsule_aabbs_present"
        ],
        "native_capsule_aabb_tolerance_bits": record[
            "native_capsule_aabb_tolerance_bits"
        ],
        "native_capsule_identity_aabb_min_bits": record[
            "native_capsule_identity_aabb_min_bits"
        ],
        "native_capsule_identity_aabb_max_bits": record[
            "native_capsule_identity_aabb_max_bits"
        ],
        "native_capsule_motion_aabb_min_bits": record[
            "native_capsule_motion_aabb_min_bits"
        ],
        "native_capsule_motion_aabb_max_bits": record[
            "native_capsule_motion_aabb_max_bits"
        ],
        "native_capsule_identity_aabb_matches_project_f32": (
            record["native_capsule_aabbs_present"]
            and identity_candidate[0]
            == record["native_capsule_identity_aabb_min_bits"]
            and identity_candidate[1]
            == record["native_capsule_identity_aabb_max_bits"]
        ),
        "native_capsule_motion_aabb_matches_project_f32_v1": (
            record["native_capsule_aabbs_present"]
            and motion_candidate[0]
            == record["native_capsule_motion_aabb_min_bits"]
            and motion_candidate[1] == record["native_capsule_motion_aabb_max_bits"]
        ),
        "native_capsule_distinguishing_aabb_present": record[
            "native_capsule_distinguishing_aabb_present"
        ],
        "native_capsule_distinguishing_rotation_bits": record[
            "native_capsule_distinguishing_rotation_bits"
        ],
        "native_capsule_distinguishing_translation_bits": record[
            "native_capsule_distinguishing_translation_bits"
        ],
        "native_capsule_distinguishing_aabb_min_bits": record[
            "native_capsule_distinguishing_aabb_min_bits"
        ],
        "native_capsule_distinguishing_aabb_max_bits": record[
            "native_capsule_distinguishing_aabb_max_bits"
        ],
        "native_capsule_distinguishing_separate_mul_add_candidates": (
            distinguishing_candidates
        ),
        "native_capsule_rays_present": record[
            "native_capsule_rays_present"
        ],
        "native_capsule_ray_from_bits": record[
            "native_capsule_ray_from_bits"
        ],
        "native_capsule_ray_to_bits": record[
            "native_capsule_ray_to_bits"
        ],
        "native_capsule_ray_initial_fraction_bits": record[
            "native_capsule_ray_initial_fraction_bits"
        ],
        "native_capsule_ray_hit_bits": record[
            "native_capsule_ray_hit_bits"
        ],
        "native_capsule_ray_normal_bits": record[
            "native_capsule_ray_normal_bits"
        ],
        "native_capsule_ray_fraction_bits": record[
            "native_capsule_ray_fraction_bits"
        ],
        "native_capsule_ray_extra_info_bits": record[
            "native_capsule_ray_extra_info_bits"
        ],
        "native_capsule_ray_shape_key_bits": record[
            "native_capsule_ray_shape_key_bits"
        ],
        "native_capsule_ray_hierarchy_key_bits": record[
            "native_capsule_ray_hierarchy_key_bits"
        ],
        "native_capsule_ray_hierarchy_index_bits": record[
            "native_capsule_ray_hierarchy_index_bits"
        ],
        "native_capsule_ray_project_analytic_v1_hit_class_matches": (
            project_ray_hits == record["native_capsule_ray_hit_bits"]
            and project_ray_types == record["native_capsule_ray_extra_info_bits"]
        ),
        "native_capsule_ray_project_analytic_v1_fraction_ulp_deltas": (
            ray_fraction_ulp_deltas
        ),
        "native_capsule_ray_project_analytic_v1_max_fraction_ulp_delta": (
            max(map(abs, ray_fraction_ulp_deltas), default=0)
        ),
        "native_world_scale_bits": record["native_world_scale_bits"],
        "native_world_scale_inverse_bits": record[
            "native_world_scale_inverse_bits"
        ],
        "arrays": arrays,
        "native_root_shape_vtable_rva": record[
            "native_root_shape_vtable_rva"
        ],
        "native_root_shape_vtable_match": record[
            "native_root_shape_vtable_match"
        ],
        "native_root_shape_vtable_address_library_id": record[
            "native_root_shape_vtable_address_library_id"
        ],
        "native_root_shape_vtable_digest": record[
            "native_root_shape_vtable_digest"
        ],
        "native_root_shape_vtable_target_count": len(
            record["native_root_shape_vtable_targets"]
        ),
        "native_root_shape_rtti_type": record["native_root_shape_rtti_type"],
        "native_root_shape_rtti_base_count": len(
            record["native_root_shape_rtti_bases"]
        ),
        "native_root_shape_container_present": record[
            "native_root_shape_container_present"
        ],
        "native_root_shape_container_type": record[
            "native_root_shape_container_type"
        ],
        "native_root_shape_container_vtable_rva": record[
            "native_root_shape_container_vtable_rva"
        ],
        "native_root_shape_container_vtable_match": record[
            "native_root_shape_container_vtable_match"
        ],
        "native_root_shape_container_vtable_targets_complete": record[
            "native_root_shape_container_vtable_targets_complete"
        ],
        "native_root_shape_container_vtable_target_count": len(
            record["native_root_shape_container_vtable_targets"]
        ),
        "native_root_shape_container_vtable_digest": record[
            "native_root_shape_container_vtable_digest"
        ],
        "native_root_shape_container_offset": record[
            "native_root_shape_container_offset"
        ],
        "native_root_shape_container_child_offset": record[
            "native_root_shape_container_child_offset"
        ],
        "native_root_shape_child_present": record[
            "native_root_shape_child_present"
        ],
        "native_root_shape_child_runtime_type": record[
            "native_root_shape_child_runtime_type"
        ],
        "native_root_shape_child_vtable_rva": record[
            "native_root_shape_child_vtable_rva"
        ],
        "native_root_shape_child_vtable_match": record[
            "native_root_shape_child_vtable_match"
        ],
        "native_root_shape_child_user_data_present": record[
            "native_root_shape_child_user_data_present"
        ],
        "native_root_shape_child_user_data_vtable_rva": record[
            "native_root_shape_child_user_data_vtable_rva"
        ],
        "native_root_shape_child_user_data_vtable_match": record[
            "native_root_shape_child_user_data_vtable_match"
        ],
        "loaded_code_range_count": len(record["native_root_shape_code_ranges"]),
        "loaded_code_ranges": record["native_root_shape_code_ranges"],
    }
    if record.get("schema") == M00_CAPTURE_SCHEMA:
        summary["native_rigid_motion_set_rotation_m00_discriminator_present"] = record[
            "native_rigid_motion_set_rotation_m00_discriminator_present"
        ]
        summary["native_rigid_motion_set_rotation_m00_discriminator_observation_kind"] = record[
            "native_rigid_motion_set_rotation_m00_discriminator_observation_kind"
        ]
    if record.get("schema") == LEGACY_CAPTURE_SCHEMA:
        # Keep the historical schema-22 normalized summary byte-for-byte
        # compatible: the trace discriminator was not part of that grammar.
        summary.pop("native_rigid_motion_set_rotation_trace_discriminator_present", None)
        summary.pop("native_rigid_motion_set_rotation_trace_discriminator_observation_kind", None)
    return summary


def summarize_records(records: list[dict[str, object]]) -> dict[str, object]:
    if len(records) != EXPECTED_RUNS:
        raise ValueError(f"exactly {EXPECTED_RUNS} collision captures are required")
    schemas = {record.get("schema") for record in records}
    if len(schemas) != 1 or not schemas <= set(SUPPORTED_CAPTURE_SCHEMAS):
        raise ValueError("collision capture schemas disagree or are unsupported")
    statuses = {record["status"] for record in records}
    if not statuses <= EXPERIMENT_STATUSES:
        raise ValueError("collision capture status is not allowed for this experiment")
    digest_values = {
        record["semantic_digest"]
        if record["status"] == "ready"
        else record["diagnostic_digest"]
        for record in records
    }
    if len(statuses) != 1 or len(digest_values) != 1:
        raise ValueError("collision capture semantic digests disagree")
    normalized = [normalized_fields(record) for record in records]
    normalized_json = {
        json.dumps(value, sort_keys=True, separators=(",", ":"))
        for value in normalized
    }
    if len(normalized_json) != 1:
        raise ValueError("collision capture normalized fields disagree")
    _validate_ready_record(normalized[0])
    summaries = [bounded_summary(record) for record in records]
    canonical = json.dumps(summaries[0], sort_keys=True, separators=(",", ":"))
    return {
        "runs": len(records),
        "agreement": True,
        "normalized_summary_sha256": hashlib.sha256(
            canonical.encode("utf-8")
        ).hexdigest(),
        "summary": summaries[0],
    }


def validate_absence_record(record: dict[str, object]) -> dict[str, object]:
    """Validate the single pine05 control has no SetRotation experiment evidence."""

    if record.get("model_path") != CAPSULE_PINE05_FIXTURE_PATH:
        raise ValueError("absence control is not the exact pine05 fixture")
    normalized = normalized_fields(record)
    _validate_ready_record(normalized)
    if any(
        normalized[name]
        for name in (
            "native_rigid_motion_set_rotation_experiment_present",
            "native_rigid_motion_set_rotation_range_nonalias_present",
            "native_rigid_motion_set_rotation_constant_operands_present",
            "native_rigid_motion_set_rotation_mxcsr_present",
            "native_rigid_motion_set_rotation_target_present",
            "native_rigid_motion_set_rotation_quaternion_helper_present",
            "native_rigid_motion_set_rotation_abi_observer_present",
        )
    ):
        raise ValueError("pine05 absence control contains SetRotation evidence")
    return {
        "status": normalized["status"],
        "model_path": CAPSULE_PINE05_FIXTURE_PATH,
        "absence_verified": True,
    }


def summarize_set_rotation_records(
    records: list[dict[str, object]],
) -> dict[str, object]:
    """Require the exact three current-schema pine04 experiment records."""

    if len(records) != EXPECTED_RUNS or any(
        record.get("model_path") != CAPSULE_PINE04_FIXTURE_PATH
        for record in records
    ):
        raise ValueError("SetRotation comparator requires exactly three pine04 records")
    result = summarize_records(records)
    summary = result["summary"]
    if not isinstance(summary, dict) or not summary.get(
        "native_rigid_motion_set_rotation_constant_operands_present"
    ) or not summary.get("native_rigid_motion_set_rotation_mxcsr_present"):
        raise ValueError("SetRotation comparator lacks schema-22 constant/MXCSR/range evidence")
    return result


def _validate_ready_record(record: dict[str, object]) -> None:
    if record["status"] != "ready":
        return
    required_true = (
        "root_present",
        "root_parent_null",
        "root_user_data_null",
        "collision_scene_object_matches",
        "collision_owner_transforms_present",
        "body_world_null",
        "native_rigid_vtable_matched",
        "native_rigid_motion_transform_present",
        "native_rigid_motion_quaternions_present",
        "native_root_shape_present",
    )
    if not all(record[name] is True for name in required_true):
        raise ValueError("ready capture lacks required link/attachment evidence")
    if (
        record["scene_object_count"] == 0
        or record["scene_object_count"] > MAX_SCENE_OBJECTS
        or record["maximum_depth"] > MAX_SCENE_DEPTH
        or record["collision_owner_count"] == 0
        or record["collision_owner_count"] > record["scene_object_count"]
    ):
        raise ValueError("ready capture has invalid bounded counts")
    for name in ("collision_object_type", "body_type", "native_rigid_type",
                 "native_root_shape_type"):
        if not record[name]:
            raise ValueError(f"ready capture has empty type field {name!r}")
    if (
        not record["native_root_shape_vtable_module"]
        or record["native_root_shape_vtable_rva"] == 0
        or not record["native_root_shape_vtable_match"]
        or record["native_root_shape_vtable_match"] == "unmatched"
        or record["native_root_shape_vtable_address_library_id"] == 0
        or not record["native_root_shape_vtable_digest"]
        or not record["native_root_shape_rtti_type"]
        or not record["vtable_targets"]
        or not record["rtti_bases"]
    ):
        raise ValueError("ready capture lacks native shape identity evidence")
    capsule = record["native_root_shape_vtable_match"] == "hkpCapsuleShape"
    if capsule:
        code_ranges = record["code_ranges"]
        vtable_targets = record["vtable_targets"]
        ray_ranges = [
            item
            for item in code_ranges
            if item["role"] == "capsule-cast-ray"
            and len(vtable_targets) > 8
            and item["target_rva"] == vtable_targets[8]["rva"]
        ]
        set_rotation_ranges = [
            item
            for item in code_ranges
            if item["role"] == "motion-set-rotation"
            and item["target_rva"]
            == record["native_rigid_motion_set_rotation_resolved_rva"]
        ]
        pine04 = record["native_rigid_motion_rotation_reset_present"]
        if (
            not record["native_capsule_fields_present"]
            or not record["native_capsule_aabbs_present"]
            or not record["native_capsule_distinguishing_aabb_present"]
            or not record["native_capsule_rays_present"]
            or record["mopp_type"]
            or record["compressed_shape_type"]
            or record["mopp_child_present"]
            or record["compressed_wrapper_present"]
            or record["compressed_data_present"]
            or record["mopp_data_bytes"]
            or record["mopp_digest"]
            or len(vtable_targets) <= 8
            or len(ray_ranges) != 1
            or len(set_rotation_ranges) != (1 if pine04 else 0)
            or len(code_ranges)
            != (
                2
                + record[
                    "native_rigid_motion_set_rotation_direct_jump_count"
                ]
                + record[
                    "native_rigid_motion_set_rotation_quaternion_helper_closure_count"
                ]
                if pine04
                else 1
            )
        ):
            raise ValueError("ready capsule capture mixes incompatible evidence")
    elif (
        record["native_capsule_fields_present"]
        or record["native_capsule_aabbs_present"]
        or record["native_capsule_distinguishing_aabb_present"]
        or record["native_capsule_rays_present"]
        or not record["mopp_type"]
        or not record["compressed_shape_type"]
        or not record["mopp_child_present"]
        or not record["compressed_wrapper_present"]
        or not record["compressed_data_present"]
        or record["mopp_data_bytes"] == 0
        or record["mopp_data_bytes"] > MAX_MOPP_BYTES
        or not record["mopp_digest"]
    ):
        raise ValueError("ready capture lacks complete MOPP data")
    if record["native_root_shape_vtable_match"] == "hkScaledMoppBvTreeShape" and (
        not record["native_root_shape_container_present"]
        or record["native_root_shape_container_type"]
        != "hkpSingleShapeContainer"
        or record["native_root_shape_container_vtable_rva"] == 0
        or record["native_root_shape_container_vtable_match"]
        != "hkpSingleShapeContainer"
        or not 0 <= record["native_root_shape_container_offset"] <= 0x1000
        or record["native_root_shape_container_child_offset"] != 8
        or not record["native_root_shape_child_present"]
        or record["native_root_shape_child_vtable_rva"] == 0
        or not record["native_root_shape_child_vtable_match"]
        or record["native_root_shape_child_vtable_match"] == "unmatched"
        or not record["native_root_shape_child_user_data_present"]
        or record["native_root_shape_child_user_data_vtable_rva"] == 0
        or record["native_root_shape_child_user_data_vtable_match"]
        != "bhkCompressedMeshShape"
    ):
        raise ValueError("ready capture lacks scaled MOPP child boundary evidence")
    arrays = record["arrays"]
    assert isinstance(arrays, dict)
    if capsule:
        if any(
            arrays[name]["count"] or arrays[name]["capacity"] or
            arrays[name]["digest"]
            for name in ARRAY_NAMES
        ) or record["transform_values"] or record["chunk_values"]:
            raise ValueError("ready capsule capture contains MOPP array data")
        return
    for name in ("materials32", "materials16", "materials8", "transforms",
                 "big_vertices", "big_triangles", "chunks", "convex_pieces"):
        value = arrays[name]
        assert isinstance(value, dict)
        if not value["digest"]:
            raise ValueError(f"ready capture has empty array digest {name!r}")
    if len(record["transform_values"]) != arrays["transforms"]["count"]:
        raise ValueError("ready capture transform details are truncated")
    if len(record["chunk_values"]) != arrays["chunks"]["count"]:
        raise ValueError("ready capture chunk details are truncated")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("logs", type=Path, nargs="+")
    args = parser.parse_args()
    try:
        records = [read_record(path) for path in args.logs]
        output = summarize_records(records)
    except (OSError, UnicodeError, ValueError) as error:
        raise SystemExit(str(error)) from error
    print(json.dumps(output, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
