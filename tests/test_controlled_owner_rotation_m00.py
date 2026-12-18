"""Offline contract tests for the schema-24 m00 discriminator.

The tests use only public synthetic records and the public matrix declared by
the m00 tool.  Retained capture roots are deliberately not created or
modified here; their analyzer remains a separate read-only evidence command.
"""

from __future__ import annotations

import hashlib
import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]


def load_module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


M00 = load_module(
    ROOT / "tools" / "analyze_controlled_owner_rotation_m00.py",
    "controlled_owner_rotation_m00",
)
CANDIDATE = load_module(
    ROOT / "tools" / "admit_owner_rotation_candidates_schema24.py",
    "owner_rotation_candidate_schema24_m00",
)
ARITHMETIC = CANDIDATE._load_admission()
SCHEMA24 = load_module(
    ROOT / "tools" / "summarize_collision_capture_schema24.py",
    "collision_summarizer_schema24_m00",
)
EVIDENCE = load_module(
    ROOT / "tests" / "test_collision_evidence_set.py",
    "collision_evidence_m00_fixtures",
)
BASE_FIXTURE = load_module(
    ROOT / "tests" / "test_summarize_collision_capture.py",
    "collision_base_m00_fixtures",
)
PATCHER = load_module(
    ROOT / "tools" / "patch_controlled_m00_rotation.py",
    "patch_controlled_owner_rotation_m00",
)


class ControlledOwnerRotationM00Tests(unittest.TestCase):
    @staticmethod
    def _synthetic_m00_record() -> dict[str, object]:
        # Start with the public ready/experiment fixture so all ordinary
        # capsule/link/reset fields continue through the actual schema-24
        # summarizer checks.  Only the public discriminator identity changes.
        record = EVIDENCE.experiment_record(pine04=True)
        record["schema"] = 24
        record["model_path"] = SCHEMA24.CAPSULE_PINE05_FIXTURE_PATH
        record["native_capsule_ray_extra_info_bits"] = list(
            BASE_FIXTURE.ready_capsule_capture_record()[
                "native_capsule_ray_extra_info_bits"
            ]
        )
        record["native_rigid_motion_set_rotation_m00_discriminator_present"] = True
        record[
            "native_rigid_motion_set_rotation_m00_discriminator_observation_kind"
        ] = M00.M00_KIND
        record["collision_owner_world_rotation_bits"] = list(M00.M00_MATRIX)
        return record

    def test_public_matrix_is_finite_strict_m00_largest_and_trace_nonpositive(self) -> None:
        matrix = list(M00.M00_MATRIX)
        self.assertTrue(CANDIDATE._matrix_valid(ARITHMETIC, matrix))
        trace = ARITHMETIC._add32(
            ARITHMETIC._add32(matrix[0], matrix[4]), matrix[8]
        )
        self.assertLessEqual(CANDIDATE._compare_f32(ARITHMETIC, trace, 0), 0)
        self.assertGreater(CANDIDATE._compare_f32(ARITHMETIC, matrix[0], matrix[4]), 0)
        self.assertGreater(CANDIDATE._compare_f32(ARITHMETIC, matrix[0], matrix[8]), 0)

    def test_schema24_marker_requires_exact_public_m00_identity(self) -> None:
        record = self._synthetic_m00_record()
        normalized = SCHEMA24.normalized_fields(record)
        SCHEMA24._validate_ready_record(normalized)
        M00._m00_record(record, SCHEMA24)

        wrong = dict(record)
        wrong["native_rigid_motion_set_rotation_m00_discriminator_observation_kind"] = (
            "other"
        )
        with self.assertRaises(M00.M00AdmissionError):
            M00._m00_record(wrong, SCHEMA24)

    def test_schema24_control_rejects_discriminator_presence(self) -> None:
        record = self._synthetic_m00_record()
        with self.assertRaises(M00.M00AdmissionError):
            M00._control_record(record, SCHEMA24)

    def test_schema23_stock_control_accepts_strict_m00_absence(self) -> None:
        record = BASE_FIXTURE.ready_capsule_capture_record()
        record["schema"] = 23
        record["model_path"] = SCHEMA24.CAPSULE_PINE05_FIXTURE_PATH
        M00._control_record(record, SCHEMA24)

    def test_m00_single_bit_and_signed_zero_matrix_changes_refuse(self) -> None:
        record = self._synthetic_m00_record()
        for index in range(9):
            mutated = dict(record)
            matrix = list(M00.M00_MATRIX)
            matrix[index] ^= 1
            mutated["collision_owner_world_rotation_bits"] = matrix
            with self.subTest(index=index):
                with self.assertRaises(M00.M00AdmissionError):
                    M00._m00_record(mutated, SCHEMA24)

        for index, value in enumerate(M00.M00_MATRIX):
            if value != 0:
                continue
            mutated = dict(record)
            matrix = list(M00.M00_MATRIX)
            matrix[index] = 0x80000000
            mutated["collision_owner_world_rotation_bits"] = matrix
            with self.subTest(negative_zero=index):
                with self.assertRaises(M00.M00AdmissionError):
                    M00._m00_record(mutated, SCHEMA24)

    def test_closed_candidate_family_and_public_partition_are_bounded(self) -> None:
        candidates = CANDIDATE._candidate_names()
        self.assertEqual(len(candidates), 36)
        matrix = list(M00.M00_MATRIX)
        expected_q, expected_motion = CANDIDATE._evaluate_candidate(
            ARITHMETIC,
            ("m00-public-target", "row-major", "automatic", "as-computed", "none"),
            matrix,
        )
        target = {
            "collision_owner_world_rotation_bits": matrix,
            "native_rigid_motion_quaternion0_bits": expected_q,
            "native_rigid_motion_rotation_bits": expected_motion,
        }
        result = M00._candidate_result(CANDIDATE, ARITHMETIC, [target] * 3)
        self.assertEqual(len(result), 36)
        self.assertGreaterEqual(sum(item["role_exact_matches"] == 3 for item in result), 1)
        # The matrix selection is intentionally reviewed as a partition, not
        # as a fabricated native answer.  A candidate ambiguity must remain a
        # refusal in the end-to-end analyzer.
        exact = [
            item
            for item in result
            if item["role_exact_matches"] == 3 and item["refused_records"] == 0
        ]
        self.assertGreater(len(exact), 1)
        bounded = json.dumps(result, sort_keys=True, separators=(",", ":")).encode("ascii")
        self.assertEqual(
            hashlib.sha256(bounded).hexdigest(),
            "b22b03a1f33b8fd6a67a6972186cc360f24c5a4296dc0489227a9bf3d4e3fb8a",
        )

    def test_schema24_m00_reciprocal_candidate_is_closed_and_layout_bound(self) -> None:
        spec = next(
            item for item in CANDIDATE._candidate_names()
            if item[2] == "m00-reciprocal"
        )
        q, motion = CANDIDATE._evaluate_candidate(
            ARITHMETIC, spec, list(M00.M00_MATRIX)
        )
        self.assertEqual(len(q), 4)
        self.assertEqual(len(motion), 9)
        self.assertTrue(all(isinstance(word, int) for word in (*q, *motion)))
        with self.assertRaises(CANDIDATE.ModelRefusal):
            CANDIDATE._evaluate_candidate(
                ARITHMETIC, spec, list(reversed(M00.M00_MATRIX))
            )

    def test_schema24_m00_radicand_keeps_reviewed_binary32_association(self) -> None:
        matrix = list(M00.M00_MATRIX)
        expected = ARITHMETIC._add32(
            0x3F800000,
            ARITHMETIC._add32(
                ARITHMETIC._add32(matrix[0], matrix[4], subtract=True),
                matrix[8],
                subtract=True,
            ),
        )
        alternate = ARITHMETIC._add32(
            ARITHMETIC._add32(0x3F800000, matrix[0]),
            ARITHMETIC._add32(matrix[4], matrix[8]),
            subtract=True,
        )
        self.assertEqual(CANDIDATE._m00_terms(ARITHMETIC, matrix, "row-major")[-1], expected)
        self.assertNotEqual(expected, alternate)

    def test_schema24_m00_candidates_expose_their_same_corpus_alias(self) -> None:
        matrix = list(M00.M00_MATRIX)
        results = []
        for spec in (CANDIDATE.M00_SPEC, CANDIDATE.M00_INVERSE_SCALE_SPEC):
            q, motion = CANDIDATE._evaluate_candidate(ARITHMETIC, spec, matrix)
            target = {
                "collision_owner_world_rotation_bits": matrix,
                "native_rigid_motion_quaternion0_bits": q,
                "native_rigid_motion_rotation_bits": motion,
            }
            results.extend(
                item for item in M00._candidate_result(
                    CANDIDATE, ARITHMETIC, [target] * 3
                ) if item["name"] == spec[0]
            )
        self.assertEqual(len(results), 2)
        self.assertTrue(all(item["role_exact_matches"] == 3 for item in results))
        self.assertEqual(M00._classify_exact_sequences(["same", "same"])[0:3], (2, 1, True))
        self.assertEqual(M00._classify_exact_sequences(["left", "right"])[0:3], (2, 2, False))

    def test_role_names_are_closed_and_old_series_refuses(self) -> None:
        self.assertEqual(
            M00.M00_ROOT_NAMES,
            (
                "20260826-owner-rotation-m00-rebuild-typed-phase-01",
                "20260826-owner-rotation-m00-rebuild-typed-phase-02",
                "20260826-owner-rotation-m00-rebuild-typed-phase-03",
            ),
        )
        for stale in (
            "20260826-owner-rotation-m00-01",
            "20260826-owner-rotation-m00-typed-phase-00",
            "20260826-owner-rotation-m00-typed-phase-04",
            "20260826-owner-rotation-m00-typed-phase-01",
            "20260826-owner-rotation-trace-typed-phase-01",
        ):
            self.assertIsNone(M00.ROOT_NAME.fullmatch(stale))
        with self.assertRaises(M00.M00AdmissionError):
            M00.analyze(
                [str(M00.CAPTURE_BASE / name) for name in (
                    "20260826-owner-rotation-m00-typed-phase-01",
                    "20260826-owner-rotation-m00-typed-phase-02",
                    "20260826-owner-rotation-m00-typed-phase-03",
                )],
                str(M00.CAPTURE_BASE / M00.CONTROL_ROOT_NAME),
            )

    def test_private_derivative_patcher_is_descriptor_bound_and_closed(self) -> None:
        matrix_offset = 1281
        source_size = matrix_offset + 36 + 32
        expected_words = tuple(range(9))
        replacement_words = tuple(0x100 + index for index in range(9))
        source_bytes = bytearray(source_size)
        for index, word in enumerate(expected_words):
            start = matrix_offset + index * 4
            source_bytes[start:start + 4] = word.to_bytes(4, "little")
        changed_offsets = tuple(
            matrix_offset + index * 4 + byte
            for index, (left, right) in enumerate(
                zip(expected_words, replacement_words)
            )
            for byte in range(4)
            if ((left >> (byte * 8)) & 0xFF) != ((right >> (byte * 8)) & 0xFF)
        )
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            private = root / "private"
            parent = private / "derivatives"
            parent.mkdir(mode=0o700, parents=True)
            source = root / "source.nif"
            source.write_bytes(source_bytes)
            source.chmod(0o600)
            destination = parent / "m00.nif"
            patch_values = {
                "PRIVATE_BASE": private,
                "SOURCE_SIZE": source_size,
                "SOURCE_SHA256": hashlib.sha256(source_bytes).hexdigest(),
                "MATRIX_OFFSET": matrix_offset,
                "EXPECTED_WORDS": expected_words,
                "M00_WORDS": replacement_words,
                "EXPECTED_CHANGED_OFFSETS": changed_offsets,
            }
            with mock.patch.multiple(PATCHER, **patch_values):
                digest = PATCHER.create_derivative(source, destination)
            result = destination.read_bytes()
            self.assertEqual(len(result), source_size)
            self.assertEqual(PATCHER._words(result), replacement_words)
            self.assertEqual(digest, hashlib.sha256(result).hexdigest())
            self.assertEqual(destination.stat().st_mode & 0o777, 0o600)

            with self.assertRaises(ValueError):
                PATCHER.create_derivative(source, destination)

            outside = root / "outside"
            outside.write_bytes(b"sentinel")
            symlink_parent = private / "symlink-parent"
            symlink_parent.symlink_to(outside, target_is_directory=True)
            with self.assertRaises(ValueError):
                PATCHER.create_derivative(source, symlink_parent / "other.nif")
            self.assertEqual(outside.read_bytes(), b"sentinel")

            source.chmod(0o644)
            with self.assertRaises(ValueError):
                PATCHER.create_derivative(source, parent / "writable-source.nif")

            source.chmod(0o600)
            with mock.patch.object(PATCHER, "SOURCE_SHA256", "0" * 64):
                with self.assertRaises(ValueError):
                    PATCHER.create_derivative(source, parent / "wrong-hash.nif")


if __name__ == "__main__":
    unittest.main()
