#!/usr/bin/env python3
"""Project-authored tests for the private collision-capture summarizer."""

from __future__ import annotations

import copy
import json
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import summarize_collision_capture as summarizer  # noqa: E402


def digest(character: str) -> str:
    return character * 64


def capture_record() -> dict[str, object]:
    arrays = {
        name: {"count": 0, "capacity": 0, "digest": digest("0")}
        for name in summarizer.ARRAY_NAMES
    }
    record = {
        "schema": summarizer.CAPTURE_SCHEMA,
        "event": "collision-loader-capture",
        "status": "unsupported-type",
        "model_path": "meshes/private/selected.nif",
        "demand_error": 0,
        "root_present": True,
        "root_parent_null": True,
        "root_user_data_null": True,
        "scene_object_count": 1,
        "maximum_depth": 0,
        "collision_owner_count": 1,
        "collision_object_type": "bhkCollisionObject",
        "body_type": "bhkRigidBody",
        "native_rigid_type": "hkpRigidBody",
        "native_root_shape_type": "unsupported-native-shape",
        "mopp_type": "",
        "compressed_shape_type": "",
        "native_root_shape_vtable_module": "SkyrimSE.exe",
        "native_root_shape_vtable_rva": 0x17ABF60,
        "native_root_shape_vtable_match": "hkpMoppBvTreeShape",
        "native_root_shape_vtable_address_library_id": 227767,
        "native_root_shape_vtable_targets_complete": False,
        "native_root_shape_vtable_targets": [
            {"rva": 0x1000, "classification": "module-executable"},
            {"rva": 0x2000, "classification": "module-non-executable"},
        ],
        "native_root_shape_vtable_digest": "",
        "native_root_shape_rtti_type": ".?AVhkpMoppBvTreeShape@@",
        "native_root_shape_rtti_bases": [
            {
                "type_name": ".?AVhkpMoppBvTreeShape@@",
                "mdisp": 0,
                "pdisp": -1,
                "vdisp": 0,
                "attributes": 0,
            }
        ],
        "native_root_shape_container_present": True,
        "native_root_shape_container_type": "unmatched",
        "native_root_shape_container_vtable_rva": 0xEE6360,
        "native_root_shape_container_vtable_match": "unmatched",
        "native_root_shape_container_offset": 0,
        "native_root_shape_container_child_offset": 0,
        "native_root_shape_child_present": False,
        "native_root_shape_child_runtime_type": 0,
        "native_root_shape_child_vtable_rva": 0,
        "native_root_shape_child_vtable_match": "",
        "native_root_shape_child_user_data_present": False,
        "native_root_shape_child_user_data_vtable_rva": 0,
        "native_root_shape_child_user_data_vtable_match": "",
        "native_root_shape_container_vtable_targets_complete": True,
        "native_root_shape_container_vtable_targets": [
            {"rva": 0x3000, "classification": "module-executable"},
            {"rva": 0, "classification": "null"},
        ],
        "native_root_shape_container_vtable_digest": "",
        "native_root_shape_code_ranges": [
            {
                "role": "container-vtable-target",
                "target_rva": 0x3000,
                "begin_rva": 0x3000,
                "end_rva": 0x3010,
                "size": 16,
                "digest": digest("c"),
                "raw_dump_written": False,
            }
        ],
        "collision_scene_object_matches": True,
        "collision_owner_transforms_present": True,
        "collision_owner_local_rotation_bits": [
            0x3F800000, 0, 0, 0, 0x3F800000, 0, 0, 0, 0x3F800000
        ],
        "collision_owner_local_translation_bits": [0, 0, 0],
        "collision_owner_local_scale_bits": 0x3F800000,
        "collision_owner_world_rotation_bits": [
            0x3F800000, 0, 0, 0, 0x3F800000, 0, 0, 0, 0x3F800000
        ],
        "collision_owner_world_translation_bits": [0, 0, 0],
        "collision_owner_world_scale_bits": 0x3F800000,
        "body_world_null": True,
        "body_user_data_null": False,
        "native_rigid_vtable_matched": True,
        "native_rigid_motion_transform_present": True,
        "native_rigid_motion_rotation_bits": [
            0x3F800000, 0, 0,
            0, 0x3F800000, 0,
            0, 0, 0x3F800000,
        ],
        "native_rigid_motion_translation_bits": [0, 0, 0],
        "native_rigid_motion_quaternions_present": True,
        "native_rigid_motion_quaternion0_bits": [0, 0, 0, 0x3F800000],
        "native_rigid_motion_quaternion1_bits": [0, 0, 0, 0x3F800000],
        "native_rigid_motion_rotation_reset_present": False,
        "native_rigid_motion_identity_reset_rotation_bits": [0] * 9,
        "native_rigid_motion_identity_reset_quaternion0_bits": [0] * 4,
        "native_rigid_motion_identity_reset_quaternion1_bits": [0] * 4,
        "native_rigid_motion_restored_rotation_bits": [0] * 9,
        "native_rigid_motion_restored_quaternion0_bits": [0] * 4,
        "native_rigid_motion_restored_quaternion1_bits": [0] * 4,
        "native_rigid_motion_set_rotation_experiment_present": False,
        "native_rigid_motion_set_rotation_experiment_observation_kind": "",
        "native_rigid_motion_set_rotation_experiment_sample_count": 0,
        "native_rigid_motion_set_rotation_trace_discriminator_present": False,
        "native_rigid_motion_set_rotation_trace_discriminator_observation_kind": "",
        "native_rigid_motion_set_rotation_range_nonalias_present": False,
        "native_rigid_motion_set_rotation_range_nonalias_observation_kind": "",
        "native_rigid_motion_set_rotation_range_nonalias_sample_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes": 0,
        "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes": 0,
        "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_refusal_count": 0,
        "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": [0]
        * (summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT * 4),
        "native_rigid_motion_set_rotation_experiment_output_matrix_bits": [0]
        * (summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT * 12),
        "native_rigid_motion_set_rotation_experiment_output_translation_bits": [0]
        * (summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT * 3),
        "native_rigid_motion_set_rotation_experiment_original_matrix_bits": [0] * 12,
        "native_rigid_motion_set_rotation_experiment_restored_matrix_bits": [0] * 12,
        "native_rigid_motion_set_rotation_constant_operands_present": False,
        "native_rigid_motion_set_rotation_constant_operands_observation_kind": "",
        "native_rigid_motion_set_rotation_constant_operands_section_kind": "",
        "native_rigid_motion_set_rotation_constant_operand_rvas": [0] * summarizer.SET_ROTATION_CONSTANT_OPERAND_COUNT,
        "native_rigid_motion_set_rotation_constant_operand_digests": [""] * summarizer.SET_ROTATION_CONSTANT_OPERAND_COUNT,
        "native_rigid_motion_set_rotation_constant_operand_bits": [0] * (
            summarizer.SET_ROTATION_CONSTANT_OPERAND_COUNT
            * summarizer.SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT
        ),
        "native_rigid_motion_set_rotation_mxcsr_present": False,
        "native_rigid_motion_set_rotation_mxcsr_observation_kind": "",
        "native_rigid_motion_set_rotation_mxcsr_boundary_pre": [0] * summarizer.SET_ROTATION_MXCSR_BOUNDARY_COUNT,
        "native_rigid_motion_set_rotation_mxcsr_boundary_post": [0] * summarizer.SET_ROTATION_MXCSR_BOUNDARY_COUNT,
        "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre": [0] * summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_mxcsr_identity_reset_post": [0] * summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_mxcsr_sample_pre": [0] * summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_mxcsr_sample_post": [0] * summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_present": False,
        "native_rigid_motion_set_rotation_abi_observer_observation_kind": "",
        "native_rigid_motion_set_rotation_abi_observer_sample_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_post_accepted_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_thread_reject_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count": 0,
        "native_rigid_motion_set_rotation_abi_observer_entry_site_rva": 0,
        "native_rigid_motion_set_rotation_abi_observer_post_site_rva": 0,
        "native_rigid_motion_set_rotation_abi_observer_expected_return_rva": 0,
        "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_entry_mxcsr": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_post_mxcsr": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_GPR_ROLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_GPR_ROLE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_XMM_VALUE_COUNT,
        "native_rigid_motion_set_rotation_abi_observer_post_xmm_bits": [0]
        * summarizer.SET_ROTATION_ABI_OBSERVER_XMM_VALUE_COUNT,
        "native_rigid_motion_set_rotation_target_present": False,
        "native_rigid_motion_set_rotation_slot_rva": 0,
        "native_rigid_motion_set_rotation_resolved_rva": 0,
        "native_rigid_motion_set_rotation_direct_jump_count": 0,
        "native_rigid_motion_set_rotation_direct_jump_rvas": [0] * 8,
        "native_rigid_motion_set_rotation_quaternion_helper_present": False,
        "native_rigid_motion_set_rotation_quaternion_helper_rva": 0,
        "native_rigid_motion_set_rotation_quaternion_helper_call_rva": 0,
        "native_rigid_motion_set_rotation_quaternion_helper_closure_count": 0,
        "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas": [0] * 8,
        "native_root_shape_present": True,
        "native_root_shape_runtime_type": 10,
        "native_capsule_fields_present": False,
        "native_capsule_radius_bits": 0,
        "native_capsule_vertex_a_bits": [0, 0, 0, 0],
        "native_capsule_vertex_b_bits": [0, 0, 0, 0],
        "native_capsule_aabbs_present": False,
        "native_capsule_aabb_tolerance_bits": 0,
        "native_capsule_identity_aabb_min_bits": [0, 0, 0],
        "native_capsule_identity_aabb_max_bits": [0, 0, 0],
        "native_capsule_motion_aabb_min_bits": [0, 0, 0],
        "native_capsule_motion_aabb_max_bits": [0, 0, 0],
        "native_capsule_distinguishing_aabb_present": False,
        "native_capsule_distinguishing_rotation_bits": [0] * 9,
        "native_capsule_distinguishing_translation_bits": [0] * 3,
        "native_capsule_distinguishing_aabb_min_bits": [0] * 3,
        "native_capsule_distinguishing_aabb_max_bits": [0] * 3,
        "native_capsule_rays_present": False,
        "native_capsule_ray_from_bits": [0] * 27,
        "native_capsule_ray_to_bits": [0] * 27,
        "native_capsule_ray_initial_fraction_bits": [0] * 9,
        "native_capsule_ray_hit_bits": [0] * 9,
        "native_capsule_ray_normal_bits": [0] * 27,
        "native_capsule_ray_fraction_bits": [0] * 9,
        "native_capsule_ray_extra_info_bits": [0] * 9,
        "native_capsule_ray_shape_key_bits": [0] * 9,
        "native_capsule_ray_hierarchy_key_bits": [0] * 72,
        "native_capsule_ray_hierarchy_index_bits": [0] * 9,
        "native_world_scale_bits": 0,
        "native_world_scale_inverse_bits": 0,
        "mopp_child_present": False,
        "compressed_wrapper_present": False,
        "compressed_data_present": False,
        "collision_flags": 1,
        "mopp_data_bytes": 0,
        "mopp_digest": "",
        "mopp_code_info": [0, 0, 0, 0],
        **arrays,
        "transform_values": [],
        "chunk_values": [],
        "semantic_digest": "",
        "diagnostic_digest": digest("a"),
        "error": "native rigid body shape is not exact MOPP shape",
    }
    record["native_root_shape_vtable_digest"] = summarizer.vtable_target_digest(
        record["native_root_shape_vtable_targets"],
        record["native_root_shape_vtable_targets_complete"],
    )
    record["native_root_shape_container_vtable_digest"] = (
        summarizer.vtable_target_digest(
            record["native_root_shape_container_vtable_targets"],
            record["native_root_shape_container_vtable_targets_complete"],
        )
    )
    return record


def ready_capture_record() -> dict[str, object]:
    record = capture_record()
    record.update(
        {
            "status": "ready",
            "semantic_digest": digest("b"),
            "mopp_type": "hkpMoppBvTreeShape",
            "compressed_shape_type": "hkpCompressedMeshShape",
            "mopp_data_bytes": 1,
            "mopp_digest": digest("a"),
            "mopp_child_present": True,
            "compressed_wrapper_present": True,
            "compressed_data_present": True,
            "native_root_shape_vtable_match": "hkScaledMoppBvTreeShape",
            "native_root_shape_container_type": "hkpSingleShapeContainer",
            "native_root_shape_container_vtable_rva": 0x17A9028,
            "native_root_shape_container_vtable_match": "hkpSingleShapeContainer",
            "native_root_shape_container_offset": 0x50,
            "native_root_shape_container_child_offset": 8,
            "native_root_shape_child_present": True,
            "native_root_shape_child_runtime_type": 15,
            "native_root_shape_child_vtable_rva": 0x1862750,
            "native_root_shape_child_vtable_match": "hkpCompressedMeshShape",
            "native_root_shape_child_user_data_present": True,
            "native_root_shape_child_user_data_vtable_rva": 0x1832250,
            "native_root_shape_child_user_data_vtable_match": "bhkCompressedMeshShape",
        }
    )
    return record


def ready_capsule_capture_record() -> dict[str, object]:
    record = capture_record()
    record.update(
        {
            "model_path": summarizer.CAPSULE_PINE05_FIXTURE_PATH,
            "status": "ready",
            "semantic_digest": digest("d"),
            "native_root_shape_type": "hkpCapsuleShape",
            "native_root_shape_vtable_match": "hkpCapsuleShape",
            "native_root_shape_vtable_address_library_id": 227306,
            "native_root_shape_vtable_targets": [
                {
                    "rva": 0xB1E000 + index * 0x100,
                    "classification": "module-executable",
                }
                for index in range(18)
            ],
            "native_root_shape_code_ranges": [
                {
                    "role": "capsule-cast-ray",
                    "target_rva": 0xB1E800,
                    "begin_rva": 0xB1E800,
                    "end_rva": 0xB1E900,
                    "size": 0x100,
                    "digest": digest("c"),
                    "raw_dump_written": False,
                }
            ],
            "native_root_shape_runtime_type": 5,
            "native_capsule_fields_present": True,
            "native_capsule_radius_bits": 0x3DA75CE1,
            "native_capsule_vertex_a_bits": [0, 0x3B9905B1, 0xB1EA161D, 0x3DA75CE1],
            "native_capsule_vertex_b_bits": [0, 0xBD057295, 0xB1EA161D, 0x3DA75CE1],
            "native_capsule_aabbs_present": True,
            "native_capsule_identity_aabb_min_bits": [
                0xBDA75CE1, 0xBDEA162C, 0xBDA75CE2
            ],
            "native_capsule_identity_aabb_max_bits": [
                0x3DA75CE1, 0x3DB0ED3C, 0x3DA75CE0
            ],
            "native_capsule_motion_aabb_min_bits": [
                0xBDA75CE1, 0xBDEA162C, 0xBDA75CE2
            ],
            "native_capsule_motion_aabb_max_bits": [
                0x3DA75CE1, 0x3DB0ED3C, 0x3DA75CE0
            ],
            "native_capsule_distinguishing_aabb_present": True,
            "native_capsule_distinguishing_rotation_bits": list(
                summarizer.CAPSULE_DISTINGUISHING_ROTATION_BITS
            ),
            "native_capsule_distinguishing_translation_bits": list(
                summarizer.CAPSULE_DISTINGUISHING_TRANSLATION_BITS
            ),
            "native_capsule_distinguishing_aabb_min_bits": [
                0x42F00000, 0xC2700000, 0xBF800000
            ],
            "native_capsule_distinguishing_aabb_max_bits": [
                0x43000000, 0xC2500000, 0x3F800000
            ],
            "native_capsule_rays_present": True,
            "native_capsule_ray_from_bits": list(
                summarizer.CAPSULE_RAY_FROM_BITS
            ),
            "native_capsule_ray_to_bits": list(
                summarizer.CAPSULE_RAY_TO_BITS
            ),
            "native_capsule_ray_initial_fraction_bits": list(
                summarizer.CAPSULE_RAY_INITIAL_FRACTION_BITS
            ),
            "native_capsule_ray_hit_bits": [1, 0, 1, 1, 0, 1, 1, 0, 0],
            "native_capsule_ray_normal_bits": [0x7FC00000] * 27,
            "native_capsule_ray_fraction_bits": [
                0x3F000000, 0x3F800000, 0x3E800000,
                0x3DCCCCCD, 0x3F800000, 0x3F000000,
                0x3F000000, 0x3E800000, 0x3F800000,
            ],
            "native_capsule_ray_extra_info_bits": [
                2, 0xFFFFFFFF, 1, 0, 0xFFFFFFFF,
                2, 2, 0xFFFFFFFF, 0xFFFFFFFF,
            ],
            "native_capsule_ray_shape_key_bits": [0xFFFFFFFF] * 9,
            "native_capsule_ray_hierarchy_key_bits": [0xFFFFFFFF] * 72,
            "native_capsule_ray_hierarchy_index_bits": [0] * 9,
            "native_world_scale_bits": 0x3C6A161E,
            "native_world_scale_inverse_bits": 0x428BFB85,
            "native_root_shape_container_present": False,
            "native_root_shape_container_type": "",
            "native_root_shape_container_vtable_rva": 0,
            "native_root_shape_container_vtable_match": "",
            "native_root_shape_container_vtable_targets_complete": False,
            "native_root_shape_container_vtable_targets": [],
            "native_root_shape_container_vtable_digest": "",
            "body_user_data_null": True,
            "error": "",
        }
    )
    for ray in (0, 2, 3, 5, 6):
        record["native_capsule_ray_normal_bits"][ray * 3 : ray * 3 + 3] = [
            0x3F800000, 0, 0
        ]
    record["native_root_shape_vtable_digest"] = (
        summarizer.vtable_target_digest(
            record["native_root_shape_vtable_targets"], False
        )
    )
    for name in summarizer.ARRAY_NAMES:
        record[name] = {"count": 0, "capacity": 0, "digest": ""}
    return record


def write_log(directory: Path, record: dict[str, object], suffix: str = "") -> Path:
    path = directory / f"capture{suffix}.log"
    path.write_text(
        "[GrassOracle] " + json.dumps(record, separators=(",", ":")) + "\n",
        encoding="utf-8",
    )
    return path


class SummarizeCollisionCaptureTests(unittest.TestCase):
    def test_three_ready_capsule_runs_validate(self) -> None:
        records = [ready_capsule_capture_record() for _ in range(3)]
        result = summarizer.summarize_records(records)
        self.assertTrue(result["agreement"])
        self.assertTrue(result["summary"]["native_capsule_fields_present"])
        self.assertTrue(result["summary"]["collision_owner_transforms_present"])
        self.assertTrue(
            result["summary"]["native_capsule_identity_aabb_matches_project_f32"]
        )
        self.assertTrue(
            result["summary"]["native_capsule_motion_aabb_matches_project_f32_v1"]
        )
        self.assertEqual(
            result["summary"][
                "native_capsule_distinguishing_separate_mul_add_candidates"
            ],
            [],
        )

        differing_candidate = ready_capsule_capture_record()
        differing_candidate["native_capsule_motion_aabb_max_bits"][0] += 1
        differing = [copy.deepcopy(differing_candidate) for _ in range(3)]
        result = summarizer.summarize_records(differing)
        self.assertFalse(
            result["summary"]["native_capsule_motion_aabb_matches_project_f32_v1"]
        )

    def test_pine05_absence_control_rejects_set_rotation_evidence(self) -> None:
        control = ready_capsule_capture_record()
        result = summarizer.validate_absence_record(control)
        self.assertTrue(result["absence_verified"])
        forged = copy.deepcopy(control)
        forged["native_rigid_motion_set_rotation_constant_operands_present"] = True
        with self.assertRaisesRegex(ValueError, "constant operand digests"):
            summarizer.validate_absence_record(forged)
        forged_range = copy.deepcopy(control)
        forged_range["native_rigid_motion_set_rotation_range_nonalias_present"] = True
        with self.assertRaisesRegex(ValueError, "SetRotation experiment"):
            summarizer.validate_absence_record(forged_range)

    def test_capsule_fixture_path_selects_exact_result_contract(self) -> None:
        pine04 = ready_capsule_capture_record()
        pine04["model_path"] = summarizer.CAPSULE_PINE04_FIXTURE_PATH
        pine04["native_capsule_ray_extra_info_bits"][6] = 0
        pine04["native_rigid_motion_rotation_reset_present"] = True
        pine04["native_rigid_motion_identity_reset_rotation_bits"] = [
            0x3F800000, 0, 0,
            0, 0x3F800000, 0,
            0, 0, 0x3F800000,
        ]
        pine04["native_rigid_motion_identity_reset_quaternion0_bits"] = [
            0, 0, 0, 0x3F800000,
        ]
        pine04["native_rigid_motion_identity_reset_quaternion1_bits"] = [
            0, 0, 0, 0x3F800000,
        ]
        pine04["native_rigid_motion_restored_rotation_bits"] = list(
            pine04["native_rigid_motion_rotation_bits"]
        )
        pine04["native_rigid_motion_restored_quaternion0_bits"] = list(
            pine04["native_rigid_motion_quaternion0_bits"]
        )
        pine04["native_rigid_motion_restored_quaternion1_bits"] = list(
            pine04["native_rigid_motion_quaternion1_bits"]
        )
        pine04["native_rigid_motion_set_rotation_target_present"] = True
        pine04["native_rigid_motion_set_rotation_slot_rva"] = 0x4000
        pine04["native_rigid_motion_set_rotation_resolved_rva"] = 0xBE65D0
        pine04["native_rigid_motion_set_rotation_direct_jump_count"] = 1
        pine04["native_rigid_motion_set_rotation_direct_jump_rvas"] = [
            0x4000, 0, 0, 0, 0, 0, 0, 0,
        ]
        pine04["native_rigid_motion_set_rotation_quaternion_helper_present"] = True
        pine04["native_rigid_motion_set_rotation_quaternion_helper_rva"] = 0xA89B70
        pine04["native_rigid_motion_set_rotation_quaternion_helper_call_rva"] = 0xBE65FE
        pine04["native_rigid_motion_set_rotation_quaternion_helper_closure_count"] = 1
        pine04["native_rigid_motion_set_rotation_quaternion_helper_closure_rvas"] = [
            0xA89B70, 0, 0, 0, 0, 0, 0, 0,
        ]
        pine04["native_root_shape_code_ranges"].append(
            {
                "role": "motion-set-rotation-adapter",
                "target_rva": 0x4000,
                "begin_rva": 0x4000,
                "end_rva": 0x4005,
                "size": 5,
                "digest": digest("f"),
                "raw_dump_written": False,
            }
        )
        pine04["native_root_shape_code_ranges"].append(
            {
                "role": "motion-set-rotation",
                "target_rva": 0xBE65D0,
                "begin_rva": 0xBE65D0,
                "end_rva": 0xBE665B,
                "size": 0x8B,
                "digest": digest("e"),
                "raw_dump_written": False,
            }
        )
        pine04["native_root_shape_code_ranges"].append(
            {
                "role": "motion-set-rotation-quaternion-helper",
                "target_rva": 0xA89B70,
                "begin_rva": 0xA89B70,
                "end_rva": 0xA89C07,
                "size": 151,
                "digest": digest("a"),
                "raw_dump_written": False,
            }
        )
        result = summarizer.summarize_records(
            [pine04, copy.deepcopy(pine04), copy.deepcopy(pine04)]
        )
        experiment = copy.deepcopy(pine04)
        experiment["native_rigid_motion_set_rotation_experiment_present"] = True
        experiment[
            "native_rigid_motion_set_rotation_experiment_observation_kind"
        ] = "verified-set-rotation-output"
        experiment["native_rigid_motion_set_rotation_experiment_sample_count"] = (
            summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
        )
        experiment["native_rigid_motion_set_rotation_range_nonalias_present"] = True
        experiment[
            "native_rigid_motion_set_rotation_range_nonalias_observation_kind"
        ] = summarizer.SET_ROTATION_RANGE_NONALIAS_OBSERVATION_KIND
        experiment[
            "native_rigid_motion_set_rotation_range_nonalias_sample_count"
        ] = summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes"
        ] = summarizer.SET_ROTATION_SOURCE_RANGE_BYTES
        experiment[
            "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes"
        ] = summarizer.SET_ROTATION_DESTINATION_RANGE_BYTES
        experiment[
            "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count"
        ] = summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count"
        ] = summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
        ] = list(summarizer.SET_ROTATION_EXPERIMENT_INPUT_QUATERNION_BITS)
        experiment[
            "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
        ] = [
            value
            for _ in range(summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT)
            for value in (
                0x3F800000, 0, 0, 0,
                0, 0x3F800000, 0, 0,
                0, 0, 0x3F800000, 0,
            )
        ]
        experiment[
            "native_rigid_motion_set_rotation_experiment_output_translation_bits"
        ] = [0, 0, 0] * summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_experiment_original_matrix_bits"
        ] = [
            0x3F800000, 0, 0, 0,
            0, 0x3F800000, 0, 0,
            0, 0, 0x3F800000, 0,
        ]
        experiment[
            "native_rigid_motion_set_rotation_experiment_restored_matrix_bits"
        ] = list(
            experiment[
                "native_rigid_motion_set_rotation_experiment_original_matrix_bits"
            ]
        )
        experiment[
            "native_rigid_motion_set_rotation_constant_operands_present"
        ] = True
        experiment[
            "native_rigid_motion_set_rotation_constant_operands_observation_kind"
        ] = "verified-set-rotation-constant-operands"
        experiment[
            "native_rigid_motion_set_rotation_constant_operands_section_kind"
        ] = "rdata-readonly-image"
        experiment[
            "native_rigid_motion_set_rotation_constant_operand_rvas"
        ] = list(summarizer.SET_ROTATION_CONSTANT_OPERAND_RVAS)
        experiment[
            "native_rigid_motion_set_rotation_constant_operand_bits"
        ] = [
            0x3F800000 + operand * 0x10 + word
            for operand in range(summarizer.SET_ROTATION_CONSTANT_OPERAND_COUNT)
            for word in range(summarizer.SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT)
        ]
        experiment[
            "native_rigid_motion_set_rotation_constant_operand_digests"
        ] = [
            summarizer.hashlib.sha256(
                b"".join(
                    summarizer.struct.pack("<I", value)
                    for value in experiment[
                        "native_rigid_motion_set_rotation_constant_operand_bits"
                    ][
                        operand * summarizer.SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT :
                        (operand + 1) * summarizer.SET_ROTATION_CONSTANT_OPERAND_WORD_COUNT
                    ]
                )
            ).hexdigest()
            for operand in range(summarizer.SET_ROTATION_CONSTANT_OPERAND_COUNT)
        ]
        experiment["native_rigid_motion_set_rotation_mxcsr_present"] = True
        experiment["native_rigid_motion_set_rotation_mxcsr_observation_kind"] = (
            "verified-set-rotation-mxcsr-owner-thread"
        )
        for name, length in (
            ("native_rigid_motion_set_rotation_mxcsr_boundary_pre", 3),
            ("native_rigid_motion_set_rotation_mxcsr_boundary_post", 3),
            (
                "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre",
                summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
            ),
            (
                "native_rigid_motion_set_rotation_mxcsr_identity_reset_post",
                summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
            ),
            (
                "native_rigid_motion_set_rotation_mxcsr_sample_pre",
                summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
            ),
            (
                "native_rigid_motion_set_rotation_mxcsr_sample_post",
                summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
            ),
        ):
            experiment[name] = [0x1F80] * length
        experiment_result = summarizer.summarize_records(
            [experiment, copy.deepcopy(experiment), copy.deepcopy(experiment)]
        )
        self.assertTrue(experiment_result["agreement"])
        self.assertEqual(
            experiment_result["summary"][
                "native_rigid_motion_set_rotation_experiment_sample_count"
            ],
            summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT,
        )
        strict_experiment_result = summarizer.summarize_set_rotation_records(
            [experiment, copy.deepcopy(experiment), copy.deepcopy(experiment)]
        )
        self.assertTrue(strict_experiment_result["agreement"])
        experiment["native_rigid_motion_set_rotation_abi_observer_present"] = True
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_observation_kind"
        ] = "verified-set-rotation-helper-entry-exit"
        experiment["native_rigid_motion_set_rotation_abi_observer_sample_count"] = (
            summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        )
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count"
        ] = summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_post_accepted_count"
        ] = summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_entry_site_rva"
        ] = 0x0A89B70
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_post_site_rva"
        ] = 0x0BE6603
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_expected_return_rva"
        ] = 0x0BE6603
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas"
        ] = [0x0A89B70] * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas"
        ] = [0x0BE6603] * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        experiment[
            "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas"
        ] = [0x0BE6603] * summarizer.SET_ROTATION_ABI_OBSERVER_SAMPLE_COUNT
        abi_result = summarizer.summarize_records(
            [experiment, copy.deepcopy(experiment), copy.deepcopy(experiment)]
        )
        self.assertTrue(abi_result["agreement"])
        wrong_abi_return = copy.deepcopy(experiment)
        wrong_abi_return[
            "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas"
        ][0] ^= 1
        with self.assertRaisesRegex(ValueError, "ABI observer"):
            summarizer.summarize_records(
                [
                    wrong_abi_return,
                    copy.deepcopy(wrong_abi_return),
                    copy.deepcopy(wrong_abi_return),
                ]
            )
        wrong_abi_role = copy.deepcopy(experiment)
        wrong_abi_role[
            "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles"
        ][0] = 0x80
        with self.assertRaisesRegex(ValueError, "ABI observer"):
            summarizer.summarize_records(
                [
                    wrong_abi_role,
                    copy.deepcopy(wrong_abi_role),
                    copy.deepcopy(wrong_abi_role),
                ]
            )
        rejected_abi = copy.deepcopy(experiment)
        rejected_abi[
            "native_rigid_motion_set_rotation_abi_observer_thread_reject_count"
        ] = 1
        with self.assertRaisesRegex(ValueError, "ABI observer"):
            summarizer.summarize_records(
                [
                    rejected_abi,
                    copy.deepcopy(rejected_abi),
                    copy.deepcopy(rejected_abi),
                ]
            )
        non_ready_abi = copy.deepcopy(experiment)
        non_ready_abi["status"] = "mutation"
        with self.assertRaisesRegex(ValueError, "ABI observer|rotation reset"):
            summarizer.summarize_records(
                [
                    non_ready_abi,
                    copy.deepcopy(non_ready_abi),
                    copy.deepcopy(non_ready_abi),
                ]
            )
        absent_abi_nonzero = copy.deepcopy(pine04)
        absent_abi_nonzero[
            "native_rigid_motion_set_rotation_abi_observer_entry_site_rva"
        ] = 0x0A89B70
        with self.assertRaisesRegex(ValueError, "unpopulated SetRotation ABI"):
            summarizer.summarize_records(
                [
                    absent_abi_nonzero,
                    copy.deepcopy(absent_abi_nonzero),
                    copy.deepcopy(absent_abi_nonzero),
                ]
            )
        malformed_experiment = copy.deepcopy(experiment)
        malformed_experiment[
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
        ][0] ^= 1
        with self.assertRaisesRegex(ValueError, "experiment corpus"):
            summarizer.summarize_records(
                [
                    malformed_experiment,
                    copy.deepcopy(malformed_experiment),
                    copy.deepcopy(malformed_experiment),
                ]
            )
        for lane in range(
            6 * 4,
            len(summarizer.SET_ROTATION_EXPERIMENT_INPUT_QUATERNION_BITS),
        ):
            changed_added_input = copy.deepcopy(experiment)
            changed_added_input[
                "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
            ][lane] ^= 1
            with self.assertRaisesRegex(ValueError, "experiment corpus"):
                summarizer.summarize_records(
                    [
                        changed_added_input,
                        copy.deepcopy(changed_added_input),
                        copy.deepcopy(changed_added_input),
                    ]
                )
        absent_nonzero = copy.deepcopy(pine04)
        absent_nonzero[
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits"
        ][0] = 1
        with self.assertRaisesRegex(ValueError, "unpopulated SetRotation"):
            summarizer.summarize_records(
                [absent_nonzero, copy.deepcopy(absent_nonzero), copy.deepcopy(absent_nonzero)]
            )
        absent_partial = copy.deepcopy(pine04)
        absent_partial[
            "native_rigid_motion_set_rotation_experiment_observation_kind"
        ] = "verified-set-rotation-output"
        with self.assertRaisesRegex(ValueError, "unpopulated SetRotation"):
            summarizer.summarize_records(
                [absent_partial, copy.deepcopy(absent_partial), copy.deepcopy(absent_partial)]
            )
        other_fixture_experiment = copy.deepcopy(experiment)
        other_fixture_experiment["model_path"] = summarizer.CAPSULE_PINE05_FIXTURE_PATH
        with self.assertRaisesRegex(ValueError, "rotation reset|experiment corpus"):
            summarizer.summarize_records(
                [
                    other_fixture_experiment,
                    copy.deepcopy(other_fixture_experiment),
                    copy.deepcopy(other_fixture_experiment),
                ]
            )
        wrong_kind = copy.deepcopy(experiment)
        wrong_kind[
            "native_rigid_motion_set_rotation_experiment_observation_kind"
        ] = "guessed-helper-abi"
        with self.assertRaisesRegex(ValueError, "experiment corpus"):
            summarizer.summarize_records(
                [wrong_kind, copy.deepcopy(wrong_kind), copy.deepcopy(wrong_kind)]
            )
        wrong_count = copy.deepcopy(experiment)
        wrong_count[
            "native_rigid_motion_set_rotation_experiment_sample_count"
        ] += 1
        with self.assertRaisesRegex(ValueError, "experiment corpus"):
            summarizer.summarize_records(
                [wrong_count, copy.deepcopy(wrong_count), copy.deepcopy(wrong_count)]
            )
        unstable_translation = copy.deepcopy(experiment)
        unstable_translation[
            "native_rigid_motion_set_rotation_experiment_output_translation_bits"
        ][0] = 0x3F800000
        with self.assertRaisesRegex(ValueError, "experiment corpus"):
            summarizer.summarize_records(
                [
                    unstable_translation,
                    copy.deepcopy(unstable_translation),
                    copy.deepcopy(unstable_translation),
                ]
            )
        unrecovered = copy.deepcopy(experiment)
        unrecovered[
            "native_rigid_motion_set_rotation_experiment_restored_matrix_bits"
        ][0] ^= 1
        with self.assertRaisesRegex(ValueError, "experiment corpus"):
            summarizer.summarize_records(
                [unrecovered, copy.deepcopy(unrecovered), copy.deepcopy(unrecovered)]
            )
        nonfinite = copy.deepcopy(experiment)
        nonfinite[
            "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
        ][0] = 0x7FC00000
        with self.assertRaisesRegex(ValueError, "experiment corpus"):
            summarizer.summarize_records(
                [nonfinite, copy.deepcopy(nonfinite), copy.deepcopy(nonfinite)]
            )
        for lane in range(
            6 * 12,
            len(
                experiment[
                    "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
                ]
            ),
        ):
            changed_added_output = copy.deepcopy(experiment)
            changed_added_output[
                "native_rigid_motion_set_rotation_experiment_output_matrix_bits"
            ][lane] = 0x7FC00000
            with self.assertRaisesRegex(ValueError, "experiment corpus"):
                summarizer.summarize_records(
                    [
                        changed_added_output,
                        copy.deepcopy(changed_added_output),
                        copy.deepcopy(changed_added_output),
                    ]
                )
        for lane in range(
            6 * 3,
            len(
                experiment[
                    "native_rigid_motion_set_rotation_experiment_output_translation_bits"
                ]
            ),
        ):
            changed_added_translation = copy.deepcopy(experiment)
            changed_added_translation[
                "native_rigid_motion_set_rotation_experiment_output_translation_bits"
            ][lane] ^= 1
            with self.assertRaisesRegex(ValueError, "experiment corpus"):
                summarizer.summarize_records(
                    [
                        changed_added_translation,
                        copy.deepcopy(changed_added_translation),
                        copy.deepcopy(changed_added_translation),
                    ]
                )
        for name in (
            "native_rigid_motion_set_rotation_experiment_original_matrix_bits",
            "native_rigid_motion_set_rotation_experiment_restored_matrix_bits",
        ):
            for lane in range(len(experiment[name])):
                changed_snapshot = copy.deepcopy(experiment)
                changed_snapshot[name][lane] = 0x7FC00000
                with self.assertRaisesRegex(ValueError, "experiment corpus"):
                    summarizer.summarize_records(
                        [
                            changed_snapshot,
                            copy.deepcopy(changed_snapshot),
                            copy.deepcopy(changed_snapshot),
                        ]
                    )
        changed_final = copy.deepcopy(pine04)
        changed_final["native_rigid_motion_set_rotation_resolved_rva"] += 1
        with self.assertRaisesRegex(ValueError, "quaternion helper"):
            summarizer.summarize_records(
                [changed_final, copy.deepcopy(changed_final), copy.deepcopy(changed_final)]
            )
        changed_helper_range = copy.deepcopy(pine04)
        changed_helper_range["native_root_shape_code_ranges"][-1]["end_rva"] += 1
        changed_helper_range["native_root_shape_code_ranges"][-1]["size"] += 1
        with self.assertRaisesRegex(ValueError, "quaternion helper"):
            summarizer.summarize_records(
                [
                    changed_helper_range,
                    copy.deepcopy(changed_helper_range),
                    copy.deepcopy(changed_helper_range),
                ]
            )
        duplicate_closure = copy.deepcopy(pine04)
        duplicate_closure["native_rigid_motion_set_rotation_quaternion_helper_closure_count"] = 2
        duplicate_closure["native_rigid_motion_set_rotation_quaternion_helper_closure_rvas"][1] = 0xA89B70
        with self.assertRaisesRegex(ValueError, "quaternion helper"):
            summarizer.summarize_records(
                [
                    duplicate_closure,
                    copy.deepcopy(duplicate_closure),
                    copy.deepcopy(duplicate_closure),
                ]
            )
        missing_secondary = copy.deepcopy(pine04)
        missing_secondary[
            "native_rigid_motion_set_rotation_quaternion_helper_closure_count"
        ] = 2
        missing_secondary[
            "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas"
        ][1] = 0xA89C10
        with self.assertRaisesRegex(ValueError, "capsule|quaternion helper"):
            summarizer.summarize_records(
                [
                    missing_secondary,
                    copy.deepcopy(missing_secondary),
                    copy.deepcopy(missing_secondary),
                ]
            )
        wrong_secondary_role = copy.deepcopy(missing_secondary)
        wrong_secondary_role["native_root_shape_code_ranges"].append(
            {
                "role": "unexpected-helper-closure-role",
                "target_rva": 0xA89C10,
                "begin_rva": 0xA89C10,
                "end_rva": 0xA89C20,
                "size": 16,
                "digest": digest("b"),
                "raw_dump_written": False,
            }
        )
        with self.assertRaisesRegex(ValueError, "quaternion helper"):
            summarizer.summarize_records(
                [
                    wrong_secondary_role,
                    copy.deepcopy(wrong_secondary_role),
                    copy.deepcopy(wrong_secondary_role),
                ]
            )
        nonzero_suffix = copy.deepcopy(pine04)
        nonzero_suffix[
            "native_rigid_motion_set_rotation_quaternion_helper_closure_rvas"
        ][1] = 0xA89C10
        with self.assertRaisesRegex(ValueError, "quaternion helper"):
            summarizer.summarize_records(
                [
                    nonzero_suffix,
                    copy.deepcopy(nonzero_suffix),
                    copy.deepcopy(nonzero_suffix),
                ]
            )
        self.assertTrue(result["agreement"])
        self.assertTrue(
            result["summary"]["native_rigid_motion_rotation_reset_present"]
        )
        self.assertEqual(
            result["summary"]["native_rigid_motion_restored_rotation_bits"],
            pine04["native_rigid_motion_rotation_bits"],
        )

        fish04 = ready_capsule_capture_record()
        fish04["model_path"] = summarizer.CAPSULE_FISH04_FIXTURE_PATH
        fish04["native_capsule_ray_hit_bits"] = [1, 0, 1, 1, 0, 0, 0, 0, 0]
        fish04["native_capsule_ray_extra_info_bits"] = [
            2, summarizer.UINT32_MAX, 1, 0,
            summarizer.UINT32_MAX, summarizer.UINT32_MAX,
            summarizer.UINT32_MAX, summarizer.UINT32_MAX,
            summarizer.UINT32_MAX,
        ]
        fish04["native_capsule_ray_normal_bits"] = [0x7FC00000] * 27
        fish04["native_capsule_ray_fraction_bits"] = list(
            summarizer.CAPSULE_RAY_INITIAL_FRACTION_BITS
        )
        for ray in (0, 2, 3):
            fish04["native_capsule_ray_normal_bits"][ray * 3:ray * 3 + 3] = [
                0x3F800000, 0, 0,
            ]
            fish04["native_capsule_ray_fraction_bits"][ray] = 0
        result = summarizer.summarize_records(
            [fish04, copy.deepcopy(fish04), copy.deepcopy(fish04)]
        )
        self.assertTrue(result["agreement"])

        kagrumez = copy.deepcopy(fish04)
        kagrumez["model_path"] = summarizer.CAPSULE_KAGRUMEZ_FIXTURE_PATH
        kagrumez["native_capsule_ray_extra_info_bits"] = [
            2, summarizer.UINT32_MAX, 2, 2,
            summarizer.UINT32_MAX, summarizer.UINT32_MAX,
            summarizer.UINT32_MAX, summarizer.UINT32_MAX,
            summarizer.UINT32_MAX,
        ]
        result = summarizer.summarize_records(
            [kagrumez, copy.deepcopy(kagrumez), copy.deepcopy(kagrumez)]
        )
        self.assertTrue(result["agreement"])

        mismatched = copy.deepcopy(pine04)
        mismatched["model_path"] = summarizer.CAPSULE_PINE05_FIXTURE_PATH
        mismatched["native_rigid_motion_rotation_reset_present"] = False
        for name in (
            "native_rigid_motion_identity_reset_rotation_bits",
            "native_rigid_motion_identity_reset_quaternion0_bits",
            "native_rigid_motion_identity_reset_quaternion1_bits",
            "native_rigid_motion_restored_rotation_bits",
            "native_rigid_motion_restored_quaternion0_bits",
            "native_rigid_motion_restored_quaternion1_bits",
        ):
            mismatched[name] = [0] * len(mismatched[name])
        mismatched["native_rigid_motion_set_rotation_target_present"] = False
        mismatched["native_rigid_motion_set_rotation_slot_rva"] = 0
        mismatched["native_rigid_motion_set_rotation_resolved_rva"] = 0
        mismatched["native_rigid_motion_set_rotation_direct_jump_count"] = 0
        mismatched["native_rigid_motion_set_rotation_direct_jump_rvas"] = [0] * 8
        mismatched["native_rigid_motion_set_rotation_quaternion_helper_present"] = False
        mismatched["native_rigid_motion_set_rotation_quaternion_helper_rva"] = 0
        mismatched["native_rigid_motion_set_rotation_quaternion_helper_call_rva"] = 0
        mismatched["native_rigid_motion_set_rotation_quaternion_helper_closure_count"] = 0
        mismatched["native_rigid_motion_set_rotation_quaternion_helper_closure_rvas"] = [0] * 8
        mismatched["native_root_shape_code_ranges"] = [
            mismatched["native_root_shape_code_ranges"][0]
        ]
        with self.assertRaisesRegex(ValueError, "capsule ray inputs/results"):
            summarizer.summarize_records(
                [mismatched, copy.deepcopy(mismatched), copy.deepcopy(mismatched)]
            )

        unknown = ready_capsule_capture_record()
        unknown["model_path"] = "meshes/private/unknown-capsule.nif"
        with self.assertRaisesRegex(ValueError, "not an exact schema-17 fixture"):
            summarizer.summarize_records(
                [unknown, copy.deepcopy(unknown), copy.deepcopy(unknown)]
            )

    def test_distinguishing_capsule_classifies_separate_mul_add_tree(self) -> None:
        record = ready_capsule_capture_record()
        name = "((product0+product1)+(product2+translation))"
        expression = summarizer.CAPSULE_SEPARATE_MUL_ADD_TREES[name]
        minimum, maximum = summarizer._capsule_distinguishing_candidate(
            record, expression
        )
        record["native_capsule_distinguishing_aabb_min_bits"] = minimum
        record["native_capsule_distinguishing_aabb_max_bits"] = maximum
        result = summarizer.summarize_records(
            [record, copy.deepcopy(record), copy.deepcopy(record)]
        )
        self.assertIn(
            name,
            result["summary"][
                "native_capsule_distinguishing_separate_mul_add_candidates"
            ],
        )
        self.assertEqual(len(summarizer.CAPSULE_SEPARATE_MUL_ADD_TREES), 15)

    def test_project_capsule_ray_candidate_is_explicit_and_bounded(self) -> None:
        bits = summarizer._float32_bits
        capsule_a = [1.0, 0.0, 0.0]
        capsule_b = [-1.0, 0.0, 0.0]
        hit, fraction, hit_type = summarizer._project_capsule_ray_v1(
            capsule_a,
            capsule_b,
            0.5,
            [0.0, 4.0, 0.0],
            [0.0, -4.0, 0.0],
        )
        self.assertEqual((hit, fraction, hit_type), (1, bits(0.4375), 2))
        self.assertEqual(
            summarizer._project_capsule_ray_v1(
                capsule_a,
                capsule_b,
                0.5,
                [0.0, 4.0, 4.0],
                [0.0, -4.0, 4.0],
            ),
            (0, 0x3F800000, summarizer.UINT32_MAX),
        )
        self.assertEqual(
            summarizer._project_capsule_ray_v1(
                capsule_a,
                capsule_b,
                0.5,
                [0.0, 4.0, 0.0],
                [0.0, -4.0, 0.0],
                0.25,
            ),
            (0, bits(0.25), summarizer.UINT32_MAX),
        )

    def test_malformed_transform_fields_fail_closed(self) -> None:
        malformed = ready_capsule_capture_record()
        malformed["collision_owner_local_scale_bits"] = 0
        with self.assertRaisesRegex(ValueError, "owner transforms are malformed"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_rigid_motion_rotation_bits"][0] = 0x7FC00000
        with self.assertRaisesRegex(ValueError, "rigid motion transform is malformed"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_rigid_motion_quaternion1_bits"][3] = 0x7FC00000
        with self.assertRaisesRegex(
            ValueError, "rigid motion quaternion is malformed"
        ):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_rigid_motion_quaternion0_bits"] = [0] * 4
        with self.assertRaisesRegex(
            ValueError, "rigid motion quaternion is malformed"
        ):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_capsule_motion_aabb_min_bits"][0] = 0x7FC00000
        with self.assertRaisesRegex(ValueError, "capsule AABB is malformed"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_capsule_ray_from_bits"][0] ^= 1
        with self.assertRaisesRegex(ValueError, "capsule ray inputs/results"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_capsule_ray_initial_fraction_bits"][7] = 0
        with self.assertRaisesRegex(ValueError, "capsule ray inputs/results"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capsule_capture_record()
        malformed["native_capsule_ray_normal_bits"][0] = 0x7FC00000
        with self.assertRaisesRegex(ValueError, "capsule ray hit is malformed"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

    def test_three_run_agreement_excludes_model_path(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            records = [capture_record() for _ in range(3)]
            for record in records:
                for name in summarizer.ARRAY_NAMES:
                    record[name]["digest"] = ""
            records[1]["model_path"] = "meshes/private/another.nif"
            records[2]["model_path"] = "meshes/private/third.nif"
            result = summarizer.summarize_records(
                [summarizer.read_record(write_log(root, record, str(index)))
                 for index, record in enumerate(records)]
            )
            self.assertTrue(result["agreement"])
            self.assertNotIn("model_path", json.dumps(result))

    def test_pre_identity_truncation_retains_bounded_diagnostic(self) -> None:
        record = capture_record()
        record.update(
            {
                "status": "truncated",
                "native_root_shape_type": "",
                "native_root_shape_vtable_module": "",
                "native_root_shape_vtable_rva": 0,
                "native_root_shape_vtable_match": "",
                "native_root_shape_vtable_address_library_id": 0,
                "native_root_shape_vtable_targets_complete": False,
                "native_root_shape_vtable_targets": [],
                "native_root_shape_vtable_digest": "",
                "native_root_shape_rtti_type": "",
                "native_root_shape_rtti_bases": [],
                "native_root_shape_container_present": False,
                "native_root_shape_container_type": "",
                "native_root_shape_container_vtable_rva": 0,
                "native_root_shape_container_vtable_match": "",
                "native_root_shape_container_offset": 0,
                "native_root_shape_container_child_offset": 0,
                "native_root_shape_child_present": False,
                "native_root_shape_child_runtime_type": 0,
                "native_root_shape_child_vtable_rva": 0,
                "native_root_shape_child_vtable_match": "",
                "native_root_shape_child_user_data_present": False,
                "native_root_shape_child_user_data_vtable_rva": 0,
                "native_root_shape_child_user_data_vtable_match": "",
                "native_root_shape_container_vtable_targets_complete": False,
                "native_root_shape_container_vtable_targets": [],
                "native_root_shape_container_vtable_digest": "",
                "native_root_shape_code_ranges": [],
                "collision_owner_count": 0,
                "collision_object_type": "",
                "body_type": "",
                "native_rigid_type": "",
                "collision_owner_transforms_present": False,
                "collision_owner_local_rotation_bits": [0] * 9,
                "collision_owner_local_translation_bits": [0] * 3,
                "collision_owner_local_scale_bits": 0,
                "collision_owner_world_rotation_bits": [0] * 9,
                "collision_owner_world_translation_bits": [0] * 3,
                "collision_owner_world_scale_bits": 0,
                "native_rigid_vtable_matched": False,
                "native_rigid_motion_transform_present": False,
                "native_rigid_motion_rotation_bits": [0] * 9,
                "native_rigid_motion_translation_bits": [0] * 3,
                "native_rigid_motion_quaternions_present": False,
                "native_rigid_motion_quaternion0_bits": [0] * 4,
                "native_rigid_motion_quaternion1_bits": [0] * 4,
                "native_root_shape_present": False,
                "error": "scene traversal encountered null or too many objects",
            }
        )
        records = [copy.deepcopy(record) for _ in range(3)]
        result = summarizer.summarize_records(records)
        self.assertTrue(result["agreement"])
        self.assertEqual(result["summary"]["status"], "truncated")

    def test_unmatched_container_is_retained_as_partial_evidence(self) -> None:
        records = [capture_record() for _ in range(3)]
        for record in records:
            record["native_root_shape_container_type"] = "unmatched"
            record["native_root_shape_container_vtable_match"] = "unmatched"
            record["native_root_shape_container_vtable_rva"] = 0xEE6360
            record["native_root_shape_container_offset"] = 0
            record["native_root_shape_container_child_offset"] = 0
            record["native_root_shape_child_present"] = False
            record["native_root_shape_child_vtable_rva"] = 0
            record["native_root_shape_child_vtable_match"] = ""
            record["native_root_shape_child_user_data_present"] = False
            record["native_root_shape_child_user_data_vtable_rva"] = 0
            record["native_root_shape_child_user_data_vtable_match"] = ""
        result = summarizer.summarize_records(records)
        self.assertTrue(result["agreement"])
        self.assertEqual(
            result["summary"]["native_root_shape_container_type"],
            "unmatched",
        )

    def test_forged_identical_digest_does_not_hide_field_difference(self) -> None:
        first = capture_record()
        second = copy.deepcopy(first)
        second["collision_flags"] = 99
        third = copy.deepcopy(first)
        with self.assertRaisesRegex(ValueError, "normalized fields disagree"):
            summarizer.summarize_records([first, second, third])

        forged = [copy.deepcopy(first) for _ in range(3)]
        for record in forged:
            record["native_root_shape_vtable_digest"] = digest("0")
        with self.assertRaisesRegex(ValueError, "vtable target digest disagrees"):
            summarizer.summarize_records(forged)

        malformed = copy.deepcopy(first)
        malformed["native_root_shape_vtable_digest"] = "A" * 64
        with self.assertRaisesRegex(ValueError, "not a digest"):
            summarizer.summarize_records([malformed, first, first])

        second = copy.deepcopy(first)
        second["native_root_shape_vtable_rva"] += 1
        with self.assertRaisesRegex(ValueError, "normalized fields disagree"):
            summarizer.summarize_records([first, second, third])

        malformed = ready_capture_record()
        malformed["native_root_shape_container_offset"] = 0x1001
        with self.assertRaisesRegex(ValueError, "malformed scaled MOPP"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = capture_record()
        malformed["native_root_shape_container_vtable_digest"] = digest("f")
        with self.assertRaisesRegex(ValueError, "container vtable target digest"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = capture_record()
        malformed["native_root_shape_code_ranges"][0]["end_rva"] = 0x3011
        with self.assertRaisesRegex(ValueError, "loaded code range"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = capture_record()
        malformed["native_root_shape_code_ranges"].append(
            copy.deepcopy(malformed["native_root_shape_code_ranges"][0])
        )
        with self.assertRaisesRegex(ValueError, "duplicate target"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = capture_record()
        malformed["native_root_shape_code_ranges"][0]["raw_dump_written"] = True
        with self.assertRaisesRegex(ValueError, "raw bytes"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capture_record()
        malformed["native_root_shape_container_type"] = "hkpShapeContainer"
        malformed["native_root_shape_container_vtable_match"] = "unmatched"
        with self.assertRaisesRegex(ValueError, "malformed scaled MOPP"):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

        malformed = ready_capture_record()
        malformed["native_root_shape_child_user_data_vtable_match"] = "unmatched"
        with self.assertRaisesRegex(
            ValueError, "malformed scaled MOPP child wrapper"
        ):
            summarizer.summarize_records(
                [malformed, copy.deepcopy(malformed), copy.deepcopy(malformed)]
            )

    def test_different_status_or_digest_fails(self) -> None:
        first = capture_record()
        different_status = copy.deepcopy(first)
        different_status["status"] = "truncated"
        third = copy.deepcopy(first)
        with self.assertRaisesRegex(ValueError, "semantic digests disagree"):
            summarizer.summarize_records([first, different_status, third])

        different_digest = copy.deepcopy(first)
        different_digest["diagnostic_digest"] = digest("b")
        with self.assertRaisesRegex(ValueError, "semantic digests disagree"):
            summarizer.summarize_records([first, different_digest, third])

        invalid_status = copy.deepcopy(first)
        invalid_status["status"] = "demand-error"
        with self.assertRaisesRegex(ValueError, "status is not allowed"):
            summarizer.summarize_records([first, invalid_status, third])

    def test_missing_malformed_and_truncated_records_fail(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            empty = root / "empty.log"
            empty.write_text("no capture\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "expected exactly one"):
                summarizer.read_record(empty)

            malformed = root / "malformed.log"
            malformed.write_text(
                '[log] {"schema":1,"event":"collision-loader-capture"\n',
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "malformed"):
                summarizer.read_record(malformed)

            truncated = capture_record()
            del truncated["chunks"]
            with self.assertRaisesRegex(ValueError, "array 'chunks'"):
                summarizer.summarize_records(
                    [truncated, capture_record(), capture_record()]
                )

            with self.assertRaisesRegex(ValueError, "exactly 3"):
                summarizer.summarize_records([capture_record()])

            trailing = root / "trailing.log"
            write_log(root, capture_record(), "-trailing")
            trailing.write_text(
                "[log] "
                + json.dumps(capture_record(), separators=(",", ":"))
                + " trailing\n",
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "trailing data"):
                summarizer.read_record(trailing)

            old_schema = root / "old-schema.log"
            old_record = capture_record()
            old_record["schema"] = summarizer.LEGACY_CAPTURE_SCHEMA - 1
            old_schema.write_text(
                "[log] " + json.dumps(old_record, separators=(",", ":")) + "\n",
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "unsupported collision capture"):
                summarizer.read_record(old_schema)

    def test_schema22_range_contract_rejects_missing_wrong_and_failed_observation(self) -> None:
        base = capture_record()
        for field, value in (
            ("native_rigid_motion_set_rotation_range_nonalias_present", False),
            (
                "native_rigid_motion_set_rotation_range_nonalias_observation_kind",
                "wrong-kind",
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_sample_count",
                summarizer.SET_ROTATION_EXPERIMENT_SAMPLE_COUNT - 1,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes",
                15,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes",
                47,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count",
                12,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count",
                12,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count",
                1,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count",
                1,
            ),
            (
                "native_rigid_motion_set_rotation_range_nonalias_refusal_count",
                1,
            ),
        ):
            altered = copy.deepcopy(base)
            altered[field] = value
            if field == "native_rigid_motion_set_rotation_range_nonalias_present":
                altered["native_rigid_motion_set_rotation_experiment_present"] = True
            with self.subTest(field=field):
                with self.assertRaisesRegex(ValueError, "SetRotation"):
                    summarizer.summarize_records([altered] * 3)

    def test_schema22_legacy_and_schema23_trace_grammar_are_separate(self) -> None:
        legacy = capture_record()
        legacy["schema"] = summarizer.LEGACY_CAPTURE_SCHEMA
        legacy.pop("native_rigid_motion_set_rotation_trace_discriminator_present")
        legacy.pop("native_rigid_motion_set_rotation_trace_discriminator_observation_kind")
        payload = ("[log] " + json.dumps(legacy, separators=(",", ":")) + "\n").encode()
        normalized = summarizer.normalized_fields(summarizer.read_record_bytes(payload))
        self.assertFalse(normalized["native_rigid_motion_set_rotation_trace_discriminator_present"])
        with self.assertRaisesRegex(ValueError, "schema-22 trace discriminator"):
            summarizer.normalized_fields({
                **legacy,
                "native_rigid_motion_set_rotation_trace_discriminator_present": False,
                "native_rigid_motion_set_rotation_trace_discriminator_observation_kind": "",
            })
        current = capture_record()
        current.pop("native_rigid_motion_set_rotation_trace_discriminator_present")
        current.pop("native_rigid_motion_set_rotation_trace_discriminator_observation_kind")
        with self.assertRaisesRegex(ValueError, "capture field"):
            summarizer.normalized_fields(current)


if __name__ == "__main__":
    unittest.main()
