#!/usr/bin/env python3
"""Public and fail-closed tests for the controlled trace discriminator."""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "controlled_owner_rotation_trace",
    ROOT / "tools" / "analyze_controlled_owner_rotation_trace.py",
)
assert SPEC and SPEC.loader
TOOL = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = TOOL
SPEC.loader.exec_module(TOOL)


class ControlledOwnerRotationTraceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.candidate, cls.arithmetic = TOOL._load_candidate()

    def test_public_trace_matrix_distinguishes_reciprocal_and_divide(self) -> None:
        matrix = list(TOOL.TRACE_MATRIX)
        reciprocal, reciprocal_motion = self.candidate._evaluate_candidate(
            self.arithmetic,
            ("reciprocal-trace-positive", "row-major", "reciprocal-trace", "as-computed", "none"),
            matrix,
        )
        divide, divide_motion = self.candidate._evaluate_candidate(
            self.arithmetic,
            ("divide-by-rounded-scale-trace", "row-major", "trace", "as-computed", "none"),
            matrix,
        )
        self.assertNotEqual(reciprocal, divide)
        # The public discriminator vector differs in one quaternion word;
        # retaining only a bounded inequality here avoids publishing values.
        self.assertNotEqual(reciprocal_motion, divide_motion)
        records = [
            {
                "collision_owner_world_rotation_bits": matrix,
                "native_rigid_motion_quaternion0_bits": reciprocal,
                "native_rigid_motion_rotation_bits": reciprocal_motion,
            }
            for _ in range(3)
        ]
        results = TOOL.compare_candidates(self.candidate, self.arithmetic, records)
        status, reason, unique = TOOL.classify_candidate_results(results)
        self.assertEqual(status, "trace-positive-owner-rotation-candidate-unique")
        self.assertEqual(reason, "none")
        self.assertTrue(unique)
        self.assertEqual([item["exact"] for item in results], [True, False])

    def test_candidate_taxonomy_refuses_zero_and_multiple(self) -> None:
        zero = [{"candidate": "a", "exact": False}, {"candidate": "b", "exact": False}]
        self.assertEqual(
            TOOL.classify_candidate_results(zero),
            ("trace-positive-owner-rotation-candidate-refused", "no-exact-candidate", False),
        )
        multiple = [{"candidate": "a", "exact": True}, {"candidate": "b", "exact": True}]
        self.assertEqual(
            TOOL.classify_candidate_results(multiple),
            ("trace-positive-owner-rotation-candidate-refused", "multiple-exact-candidates", False),
        )

    def test_root_roles_reject_duplicate_or_wrong_order(self) -> None:
        with self.assertRaisesRegex(TOOL.TraceAdmissionError, "exactly-three"):
            TOOL.analyze([], TOOL.ROOT / "captures" / "private" / TOOL.CONTROL_ROOT_NAME)
        with self.assertRaisesRegex(TOOL.TraceAdmissionError, "exactly-three|role-order"):
            TOOL.analyze(
                [
                    str(TOOL.CAPTURE_BASE / TOOL.TRACE_ROOT_NAMES[0]),
                    str(TOOL.CAPTURE_BASE / TOOL.TRACE_ROOT_NAMES[0]),
                    str(TOOL.CAPTURE_BASE / TOOL.TRACE_ROOT_NAMES[2]),
                ],
                str(TOOL.CAPTURE_BASE / TOOL.CONTROL_ROOT_NAME),
            )

    def test_post_staging_role_contract_does_not_reuse_failed_series(self) -> None:
        self.assertEqual(
            TOOL.TRACE_ROOT_NAMES,
            (
                "20260826-owner-rotation-trace-typed-phase-01",
                "20260826-owner-rotation-trace-typed-phase-02",
                "20260826-owner-rotation-trace-typed-phase-03",
            ),
        )
        self.assertEqual(
            TOOL.CONTROL_ROOT_NAME,
            "20260826-owner-rotation-trace-typed-phase-pine05-control-01",
        )
        for stale_name in (
            "20260826-owner-rotation-trace-01",
            "20260826-owner-rotation-trace-retry-01",
            "20260826-owner-rotation-trace-retry-02",
            "20260826-owner-rotation-trace-retry-03",
            "20260826-owner-rotation-trace-retry-pine05-control-01",
            "20260826-owner-rotation-trace-post-staging-01",
            "20260826-owner-rotation-trace-post-staging-02",
            "20260826-owner-rotation-trace-post-staging-03",
            "20260826-owner-rotation-trace-post-staging-pine05-control-01",
        ):
            self.assertIsNone(TOOL.ROOT_NAME.fullmatch(stale_name))
        with self.assertRaisesRegex(TOOL.TraceAdmissionError, "role-order"):
            TOOL.analyze(
                [
                    str(TOOL.CAPTURE_BASE / "20260826-owner-rotation-trace-retry-01"),
                    str(TOOL.CAPTURE_BASE / "20260826-owner-rotation-trace-retry-02"),
                    str(TOOL.CAPTURE_BASE / "20260826-owner-rotation-trace-retry-03"),
                ],
                str(TOOL.CAPTURE_BASE / "20260826-owner-rotation-trace-retry-pine05-control-01"),
            )

    def test_controlled_marker_contract_rejects_nontrace_matrix(self) -> None:
        record = {
            "schema": 23,
            "event": "collision-loader-capture",
            "status": "ready",
            "model_path": TOOL.TRACE_FIXTURE,
            "native_rigid_motion_set_rotation_trace_discriminator_present": True,
            "native_rigid_motion_set_rotation_trace_discriminator_observation_kind": TOOL.TRACE_KIND,
            "collision_owner_world_rotation_bits": [0] * 9,
        }
        class FakeSummarizer:
            @staticmethod
            def normalized_fields(value):
                return value

        with self.assertRaisesRegex(TOOL.TraceAdmissionError, "record-refused|contract-refused"):
            TOOL._controlled_record(record, FakeSummarizer())


if __name__ == "__main__":
    unittest.main()
