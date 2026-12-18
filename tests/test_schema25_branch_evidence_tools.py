"""Offline tests for schema-25 candidate, summary, analyzer, and patch gates."""

from __future__ import annotations

import importlib.util
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]


def load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = load("schema25_contract_evidence", ROOT / "tools/schema25_owner_rotation_branch_contract.py")
CANDIDATE = load("schema25_candidate_evidence", ROOT / "tools/admit_owner_rotation_candidates_schema25.py")
SUMMARY = load("schema25_summary_evidence", ROOT / "tools/summarize_collision_capture_schema25.py")
ANALYZER = load("schema25_analyzer_evidence", ROOT / "tools/analyze_controlled_owner_rotation_branch_triad.py")
PATCHER = load("schema25_patcher_evidence", ROOT / "tools/patch_controlled_branch_triad_rotation.py")


class Schema25EvidenceToolsTests(unittest.TestCase):
    def setUp(self) -> None:
        self.spec, _ = CONTRACT.load_spec()

    def _matrix(self, branch: str) -> list[int]:
        return [int(word, 16) for word in self.spec["matrix_by_branch"][branch]]

    def test_candidate_partition_is_complete_and_alias_is_one_class(self) -> None:
        for branch in CONTRACT.BRANCHES:
            partition = CANDIDATE.aggregate_candidate_partition(self._matrix(branch), branch)
            self.assertEqual(partition["candidate_count"], 7)
            self.assertEqual(partition["semantic_class_count"], 6)
            self.assertEqual(partition["desired_class"], 0)
            outputs = CANDIDATE.candidate_outputs(self._matrix(branch), branch)
            self.assertEqual(outputs["reciprocal-largest-diagonal"], outputs["inverse-scale-largest-diagonal"])

    def test_candidate_selector_source_tamper_refuses(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            tools_dir = Path(temporary) / "tools"
            tools_dir.mkdir()
            replacement = tools_dir / "owner_rotation_branch_triad_search.py"
            replacement.write_bytes(CANDIDATE.SELECTOR.read_bytes() + b"\n")
            with mock.patch.object(CANDIDATE, "ROOT", Path(temporary)), mock.patch.object(CANDIDATE, "SELECTOR", replacement):
                with self.assertRaisesRegex(CANDIDATE.AdmissionError, "selector-source-hash-refused"):
                    CANDIDATE.candidate_outputs(self._matrix("m00"), "m00")

    def test_summary_accepts_public_ready_record_and_rejects_mutations(self) -> None:
        record = {"schema": 25, "event": "collision-loader-capture", "status": "ready", "role": "20260826-schema25-m00-run-01", "branch": "m00", "marker": "verified-schema25-largest-diagonal-m00-owner-rotation", "fixture": SUMMARY.FIXTURE, "matrix_words": self.spec["matrix_by_branch"]["m00"], "quaternion_lanes": ["0x3F800000"] * 4, "motion_lanes": ["0x3F800000"] * 12, "cleanup": 0, "retention": 0, "production_integration": False}
        summary = SUMMARY.summarize_record(record)
        self.assertEqual(summary["status"], "ready")
        self.assertEqual(summary["quaternion_lane_count"], 4)
        self.assertEqual(summary["motion_lane_count"], 12)
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.summarize_record({**record, "marker": "wrong"})
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.summarize_record({**record, "cleanup": 1})
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.summarize_record({**record, "matrix_words": record["matrix_words"][:-1]})

    def test_summary_enforces_closed_roles_and_native_envelope(self) -> None:
        for branch in CONTRACT.BRANCHES:
            role = f"20260826-schema25-{branch}-run-01"
            words = self._matrix(branch)
            native = {
                "schema": 25,
                "event": "collision-loader-capture",
                "status": "ready",
                "model_path": SUMMARY.FIXTURE,
                "production_integration": False,
                "cleanup": 0,
                "retention": 0,
                "native_rigid_motion_set_rotation_branch_triad_present": True,
                "native_rigid_motion_set_rotation_branch_triad_role": role,
                "native_rigid_motion_set_rotation_branch_triad_branch": branch,
                "native_rigid_motion_set_rotation_branch_triad_observation_kind": SUMMARY.MARKERS[branch],
                "native_rigid_motion_set_rotation_branch_triad_matrix_bits": words,
                "native_rigid_motion_quaternion0_bits": [0x3F800000] * 4,
                "native_rigid_motion_rotation_bits": [0x3F800000] * 9,
                "native_rigid_motion_translation_bits": [0] * 3,
                "native_rigid_motion_set_rotation_experiment_present": True,
                "native_rigid_motion_set_rotation_trace_discriminator_present": False,
                "native_rigid_motion_set_rotation_m00_discriminator_present": False,
            }
            fields = SUMMARY.validate_role_record(native, role, branch)
            self.assertEqual(fields["matrix_words"], CONTRACT.load_spec()[0]["matrix_by_branch"][branch])
            with self.assertRaises(SUMMARY.SummaryError):
                SUMMARY.validate_role_record(native, f"{role}-alias", branch)
            with self.assertRaises(SUMMARY.SummaryError):
                SUMMARY.validate_role_record(
                    {**native, "native_rigid_motion_set_rotation_branch_triad_matrix_bits": list(reversed(words))},
                    role, branch,
                )

        control = {
            "schema": 25,
            "event": "collision-loader-capture",
            "status": "ready",
            "model_path": SUMMARY.FIXTURE,
            "production_integration": False,
            "cleanup": 0,
            "retention": 0,
            "native_rigid_motion_set_rotation_branch_triad_present": True,
            "native_rigid_motion_set_rotation_branch_triad_role": SUMMARY.CONTROL_ROLE,
            "native_rigid_motion_set_rotation_branch_triad_branch": "",
            "native_rigid_motion_set_rotation_branch_triad_observation_kind": "",
            "native_rigid_motion_set_rotation_branch_triad_matrix_bits": [0] * 9,
        }
        self.assertEqual(
            SUMMARY.validate_control_record(control, SUMMARY.CONTROL_ROLE)["branch"],
            "control",
        )
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.validate_control_record(control, "20260826-schema25-pine05-control-02")
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.validate_role_record(
                {**control, "branch": "control"}, SUMMARY.CONTROL_ROLE, "m00"
            )

    def test_summary_rejects_mixed_or_missing_fixture_envelopes(self) -> None:
        record = {
            "schema": 25,
            "event": "collision-loader-capture",
            "status": "ready",
            "model_path": SUMMARY.FIXTURE,
            "production_integration": False,
            "cleanup": 0,
            "retention": 0,
            "branch": "m00",
            "role": "20260826-schema25-m00-run-01",
            "marker": SUMMARY.MARKERS["m00"],
            "matrix_words": SUMMARY.MATRICES["m00"],
            "quaternion_lanes": ["0x3F800000"] * 4,
            "motion_lanes": ["0x3F800000"] * 12,
        }
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.summarize_record({
                **record,
                "native_rigid_motion_set_rotation_branch_triad_present": False,
            })
        with self.assertRaises(SUMMARY.SummaryError):
            SUMMARY.summarize_record({**record, "model_path": ""})

    def test_summary_compact_replay_is_not_a_native_envelope(self) -> None:
        compact = {
            "schema": 25,
            "event": "collision-loader-capture",
            "status": "ready",
            "fixture": SUMMARY.FIXTURE,
            "production_integration": False,
            "cleanup": 0,
            "retention": 0,
            "branch": "m00",
            "role": "20260826-schema25-m00-run-01",
            "marker": SUMMARY.MARKERS["m00"],
            "matrix_words": SUMMARY.MATRICES["m00"],
            "quaternion_lanes": ["0x3F800000"] * 4,
            "motion_lanes": ["0x3F800000"] * 12,
        }
        self.assertEqual(SUMMARY.summarize_record(compact)["branch"], "m00")
        with self.assertRaisesRegex(
            SUMMARY.SummaryError, "schema25-native-envelope-required"
        ):
            SUMMARY.validate_role_record(
                compact, compact["role"], "m00", require_native_envelope=True
            )
        control = {
            **compact,
            "branch": "control",
            "role": SUMMARY.CONTROL_ROLE,
            "marker": "",
            "matrix_words": [],
            "quaternion_lanes": [],
            "motion_lanes": [],
        }
        with self.assertRaisesRegex(
            SUMMARY.SummaryError, "schema25-native-envelope-required"
        ):
            SUMMARY.validate_control_record(
                control, SUMMARY.CONTROL_ROLE, require_native_envelope=True
            )

    def test_analyzer_requires_exact_three_per_branch_and_final_control(self) -> None:
        records = []
        for branch in CONTRACT.BRANCHES:
            matrix = self._matrix(branch)
            desired = CANDIDATE.candidate_outputs(matrix, branch)["reciprocal-largest-diagonal"]
            for repetition in (1, 2, 3):
                records.append({"schema": 25, "event": "collision-loader-capture", "status": "ready", "role": f"20260826-schema25-{branch}-run-{repetition:02d}", "branch": branch, "marker": f"verified-schema25-largest-diagonal-{branch}-owner-rotation", "fixture": SUMMARY.FIXTURE, "matrix_words": self.spec["matrix_by_branch"][branch], "quaternion_lanes": [f"0x{word:08X}" for word in desired], "motion_lanes": ["0x3F800000"] * 12, "cleanup": 0, "retention": 0, "production_integration": False})
        records.append({"schema": 25, "event": "collision-loader-capture", "status": "ready", "role": CONTRACT.ROLE_ORDER[-1], "branch": "control", "marker": "", "fixture": SUMMARY.FIXTURE, "matrix_words": [], "quaternion_lanes": [], "motion_lanes": [], "cleanup": 0, "retention": 0, "production_integration": False})
        summarized = [SUMMARY.summarize_record(row) for row in records]
        summarized_result = ANALYZER.analyze(summarized)
        self.assertEqual(summarized_result["status"], "schema25-branch-triad-candidate-unique")
        result = ANALYZER.analyze(records)
        self.assertEqual(result["status"], "schema25-branch-triad-candidate-unique")
        for branch in CONTRACT.BRANCHES:
            self.assertEqual(result["branches"][branch]["exact_sequence_count"], 2)
            self.assertEqual(result["branches"][branch]["exact_semantic_class_count"], 1)
            self.assertTrue(result["branches"][branch]["motion_repetition_agreement"])
        zero_observation = [dict(row) for row in records]
        zero_observation[0]["quaternion_lanes"] = ["0x3F800000"] * 4
        zero_observation[0]["quaternion_lanes"][0] = "0x00000000"
        refused = ANALYZER.analyze(zero_observation)
        self.assertEqual(refused["status"], "schema25-branch-triad-candidate-refused")
        self.assertEqual(refused["branches"]["m00"]["exact_sequence_count"], 0)
        quaternion_drift = [dict(row) for row in records]
        quaternion_drift[1] = {
            **quaternion_drift[1],
            "quaternion_lanes": ["0x00000000"] * 4,
        }
        refused = ANALYZER.analyze(quaternion_drift)
        self.assertEqual(refused["status"], "schema25-branch-triad-candidate-refused")
        self.assertFalse(refused["branches"]["m00"]["quaternion_repetition_agreement"])
        self.assertEqual(
            refused["branches"]["m00"]["refusal_reason"],
            "repetition-quaternion-disagreement",
        )
        self.assertEqual(
            refused["refusal_reason"], "repetition-quaternion-disagreement"
        )
        self.assertEqual(refused["branches"]["m00"]["status"], "candidate-refused")
        motion_drift = [dict(row) for row in records]
        motion_drift[2] = {
            **motion_drift[2],
            "motion_lanes": ["0x00000000"] * 12,
        }
        refused = ANALYZER.analyze(motion_drift)
        self.assertEqual(refused["status"], "schema25-branch-triad-candidate-refused")
        self.assertTrue(refused["branches"]["m00"]["quaternion_repetition_agreement"])
        self.assertFalse(refused["branches"]["m00"]["motion_repetition_agreement"])
        self.assertEqual(
            refused["branches"]["m00"]["refusal_reason"],
            "repetition-motion-disagreement",
        )
        with self.assertRaises(ANALYZER.AnalysisError):
            ANALYZER.analyze(records[:-1])
        records[0] = {**records[0], "matrix_words": list(reversed(records[0]["matrix_words"]))}
        with self.assertRaises(ANALYZER.AnalysisError):
            ANALYZER.analyze(records)
        records[0] = {**records[0], "quaternion_lanes": records[0]["quaternion_lanes"][:-1]}
        with self.assertRaises(ANALYZER.AnalysisError):
            ANALYZER.analyze(records)

    def test_patcher_accepts_only_exact_words_and_closed_requests(self) -> None:
        source = bytearray(PATCHER.SOURCE_SIZE)
        for index, word in enumerate(PATCHER.EXPECTED_WORDS):
            start = PATCHER.MATRIX_OFFSET + index * PATCHER.WORD_BYTES
            source[start:start + 4] = word.to_bytes(4, "little")
        for branch in CONTRACT.BRANCHES:
            PATCHER.validate_request(branch, f"20260826-schema25-{branch}-run-03", "schema25-branch-triad", "ready")
            patched = PATCHER.patch_derivative_bytes(bytes(source), branch)
            words = tuple(int.from_bytes(patched[PATCHER.MATRIX_OFFSET + index * 4:PATCHER.MATRIX_OFFSET + (index + 1) * 4], "little") for index in range(9))
            self.assertEqual(words, PATCHER.MATRICES[branch])
        with self.assertRaises(PATCHER.PatcherError):
            PATCHER.validate_request("m00", "20260826-schema25-m00-run-04", "schema25-branch-triad", "ready")
        with self.assertRaises(PATCHER.PatcherError):
            PATCHER.validate_request("m11", "20260826-schema25-m11-run-01", "schema24-m00", "ready")
        with self.assertRaises(PATCHER.PatcherError):
            PATCHER.patch_derivative_bytes(bytes(source[:-1]), "m00")
        source[PATCHER.MATRIX_OFFSET] ^= 1
        with self.assertRaises(PATCHER.PatcherError):
            PATCHER.patch_derivative_bytes(bytes(source), "m00")

    def test_patcher_creates_each_branch_once_and_refuses_alias_clobber(self) -> None:
        source_bytes = bytearray(PATCHER.SOURCE_SIZE)
        for index, word in enumerate(PATCHER.EXPECTED_WORDS):
            start = PATCHER.MATRIX_OFFSET + index * PATCHER.WORD_BYTES
            source_bytes[start:start + PATCHER.WORD_BYTES] = word.to_bytes(
                PATCHER.WORD_BYTES, "little"
            )
        source_bytes = bytes(source_bytes)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            private = root / "private"
            private.mkdir(mode=0o700)
            source = root / "original.nif"
            source.write_bytes(source_bytes)
            source.chmod(0o600)
            values = {
                "PRIVATE_BASE": private,
                "SOURCE_SHA256": hashlib.sha256(source_bytes).hexdigest(),
            }
            with mock.patch.multiple(PATCHER, **values):
                for branch in CONTRACT.BRANCHES:
                    destination = private / f"{branch}.nif"
                    role = f"20260826-schema25-{branch}-run-02"
                    digest = PATCHER.create_derivative(source, destination, branch, role)
                    result = destination.read_bytes()
                    self.assertEqual(digest, hashlib.sha256(result).hexdigest())
                    self.assertEqual(PATCHER._words(result), PATCHER.MATRICES[branch])
                    self.assertEqual(destination.stat().st_mode & 0o777, 0o600)
                sentinel = private / "sentinel.nif"
                sentinel.write_bytes(b"unchanged")
                with self.assertRaises(PATCHER.PatcherError):
                    PATCHER.create_derivative(source, sentinel, "m00", "20260826-schema25-m00-run-01")
                self.assertEqual(sentinel.read_bytes(), b"unchanged")
                outside = root / "outside.nif"
                outside.write_bytes(b"outside")
                alias = private / "hardlink.nif"
                alias.hardlink_to(outside)
                with self.assertRaises(PATCHER.PatcherError):
                    PATCHER.create_derivative(source, alias, "m00", "20260826-schema25-m00-run-01")
                self.assertEqual(outside.read_bytes(), b"outside")

    def test_patcher_file_creation_remains_disabled_until_native_source(self) -> None:
        with self.assertRaisesRegex(PATCHER.PatcherError, "prerequisite-pending"):
            PATCHER.create_derivative(Path("/no-follow/source"), Path("/no-follow/destination"), "m00")


if __name__ == "__main__":
    unittest.main()
