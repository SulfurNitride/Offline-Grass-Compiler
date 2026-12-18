"""Offline tests for the bounded owner-rotation candidate discriminator."""

from __future__ import annotations

import importlib.util
import json
import fractions
import random
import sys
import tempfile
import unittest
from pathlib import Path

from tests.test_set_rotation_numeric_domain import IndependentFractionOracle


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("owner_rotation_candidates", ROOT / "tools" / "admit_owner_rotation_candidates.py")
assert SPEC and SPEC.loader
owner = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = owner
SPEC.loader.exec_module(owner)


class OwnerRotationCandidateTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.arithmetic = owner._load_admission()

    def test_matrix_validator_and_diagonal_branch_outputs(self) -> None:
        one = 0x3F800000
        neg_one = 0xBF800000
        zero = 0
        self.assertTrue(owner._matrix_valid(self.arithmetic, [one, zero, zero, zero, one, zero, zero, zero, one]))
        self.assertFalse(owner._matrix_valid(self.arithmetic, [one, zero, zero, zero, one, zero, zero, zero, neg_one]))
        self.assertFalse(owner._matrix_valid(self.arithmetic, [one, zero, zero]))
        cases = {
            "m00": [one, zero, zero, zero, neg_one, zero, zero, zero, neg_one],
            "m11": [neg_one, zero, zero, zero, one, zero, zero, zero, neg_one],
            "m22": [neg_one, zero, zero, zero, neg_one, zero, zero, zero, one],
        }
        expected = {"m00": [one, zero, zero, zero], "m11": [zero, one, zero, zero], "m22": [zero, zero, one, zero]}
        for branch, matrix in cases.items():
            self.assertEqual(owner._convert_f32(self.arithmetic, matrix, "row-major", branch), expected[branch])

    def test_numeric_branch_order_handles_negative_diagonals_and_signed_zero(self) -> None:
        neg_one = 0xBF800000
        zero = 0
        self.assertGreater(owner._compare_f32(self.arithmetic, 0x3F800000, neg_one), 0)
        self.assertEqual(owner._compare_f32(self.arithmetic, zero, 0x80000000), 0)
        matrix = [neg_one, zero, zero, zero, neg_one, zero, zero, zero, 0x3F800000]
        self.assertEqual(owner._convert_f32(self.arithmetic, matrix, "row-major", "automatic"), [0, 0, 0x3F800000, 0])

    def test_exact_final_only_and_direct_candidates_cover_public_rotations(self) -> None:
        one = 0x3F800000
        neg_one = 0xBF800000
        cases = {
            "identity": ([one, 0, 0, 0, one, 0, 0, 0, one], [0, 0, 0, one]),
            "x180": ([one, 0, 0, 0, neg_one, 0, 0, 0, neg_one], [one, 0, 0, 0]),
            "y180": ([neg_one, 0, 0, 0, one, 0, 0, 0, neg_one], [0, one, 0, 0]),
            "z180": ([neg_one, 0, 0, 0, neg_one, 0, 0, 0, one], [0, 0, one, 0]),
        }
        for matrix, expected in cases.values():
            for branch in ("final-only", "direct"):
                actual, _ = owner._evaluate_candidate(
                    self.arithmetic,
                    (branch, "row-major", branch, "as-computed", "none"),
                    matrix,
                )
                self.assertEqual(actual, expected)

    def test_reciprocal_trace_public_vector_has_distinct_rounding_order(self) -> None:
        # Public finite rotation vector.  The reciprocal expression differs by
        # one final bit from divide-by-scale at z; these expected words are
        # fixed from the independently stated F-133 operation order.
        matrix = [
            0x3DCCF3BF, 0xBF7EB702, 0,
            0x3F7EB702, 0x3DCCF3BF, 0,
            0, 0, 0x3F800000,
        ]
        self.assertTrue(owner._matrix_valid(self.arithmetic, matrix))
        divide_q = owner._convert_f32(self.arithmetic, matrix, "row-major", "trace")
        reciprocal_q = owner._reciprocal_trace(self.arithmetic, matrix, "row-major")
        self.assertEqual(divide_q, [0, 0, 0x3F2BB912, 0x3F3DDC71])
        self.assertEqual(reciprocal_q, [0, 0, 0x3F2BB911, 0x3F3DDC71])
        self.assertNotEqual(divide_q, reciprocal_q)
        with self.assertRaises(owner.ModelRefusal):
            owner._reciprocal_trace(self.arithmetic, [0x3F800000, 0, 0, 0, 0xBF800000, 0, 0, 0, 0], "row-major")

    def test_reciprocal_trace_covers_public_signed_quarter_turns(self) -> None:
        one = 0x3F800000
        neg_one = 0xBF800000
        half_sqrt = 0x3F3504F3
        neg_half_sqrt = half_sqrt | 0x80000000
        cases = {
            "x+": ([one, 0, 0, 0, 0, neg_one, 0, one, 0], [half_sqrt, 0, 0, half_sqrt]),
            "x-": ([one, 0, 0, 0, 0, one, 0, neg_one, 0], [neg_half_sqrt, 0, 0, half_sqrt]),
            "y+": ([0, 0, one, 0, one, 0, neg_one, 0, 0], [0, half_sqrt, 0, half_sqrt]),
            "y-": ([0, 0, neg_one, 0, one, 0, one, 0, 0], [0, neg_half_sqrt, 0, half_sqrt]),
            "z+": ([0, neg_one, 0, one, 0, 0, 0, 0, one], [0, 0, half_sqrt, half_sqrt]),
            "z-": ([0, one, 0, neg_one, 0, 0, 0, 0, one], [0, 0, neg_half_sqrt, half_sqrt]),
        }
        for label, (matrix, expected) in cases.items():
            with self.subTest(label=label):
                self.assertEqual(owner._reciprocal_trace(self.arithmetic, matrix, "row-major"), expected)

    def test_exact_candidates_cover_positive_and_negative_quarter_turns(self) -> None:
        one = 0x3F800000
        neg_one = 0xBF800000
        half_sqrt = 0x3F3504F3
        neg_half_sqrt = half_sqrt | 0x80000000
        cases = {
            "x+": ([one, 0, 0, 0, 0, neg_one, 0, one, 0], [half_sqrt, 0, 0, half_sqrt]),
            "x-": ([one, 0, 0, 0, 0, one, 0, neg_one, 0], [neg_half_sqrt, 0, 0, half_sqrt]),
            "y+": ([0, 0, one, 0, one, 0, neg_one, 0, 0], [0, half_sqrt, 0, half_sqrt]),
            "y-": ([0, 0, neg_one, 0, one, 0, one, 0, 0], [0, neg_half_sqrt, 0, half_sqrt]),
            "z+": ([0, neg_one, 0, one, 0, 0, 0, 0, one], [0, 0, half_sqrt, half_sqrt]),
            "z-": ([0, one, 0, neg_one, 0, 0, 0, 0, one], [0, 0, neg_half_sqrt, half_sqrt]),
        }
        for label, (matrix, expected) in cases.items():
            for evaluator in (owner._standard_final_only, owner._direct_component_sqrt):
                with self.subTest(label=label, evaluator=evaluator.__name__):
                    self.assertEqual(evaluator(self.arithmetic, matrix, "row-major"), expected)

    def test_direct_copysign_preserves_all_three_negative_zero_skew_sources(self) -> None:
        one = 0x3F800000
        negative_zero = 0x80000000
        direct_spec = ("direct", "row-major", "direct", "as-computed", "none")
        final_only_spec = ("final-only", "row-major", "final-only", "as-computed", "none")
        cases = {
            # qx sign source is binary32 m21-m12.
            "x": ([one, 0, 0, 0, one, 0, 0, negative_zero, one], [negative_zero, 0, 0, one]),
            # qy sign source is binary32 m02-m20.
            "y": ([one, 0, negative_zero, 0, one, 0, 0, 0, one], [0, negative_zero, 0, one]),
            # qz sign source is binary32 m10-m01.
            "z": ([one, 0, 0, negative_zero, one, 0, 0, 0, one], [0, 0, negative_zero, one]),
        }
        for label, (matrix, expected_direct) in cases.items():
            with self.subTest(label=label):
                self.assertTrue(owner._matrix_valid(self.arithmetic, matrix))
                direct_q, direct_motion = owner._evaluate_candidate(self.arithmetic, direct_spec, matrix)
                final_q, final_motion = owner._evaluate_candidate(self.arithmetic, final_only_spec, matrix)
                self.assertEqual(direct_q, expected_direct)
                self.assertEqual(final_q, [0, 0, 0, one])
                self.assertNotEqual(direct_q, final_q)
                expected_motion12 = self.arithmetic.evaluate_candidate(
                    direct_q,
                    ("sign-mask-vector-low-zero-high-sign", "scalar-one-vector", "sign-mask-vector-middle-zero"),
                )
                self.assertEqual(direct_motion, [expected_motion12[index] for index in (0, 1, 2, 4, 5, 6, 8, 9, 10)])
                self.assertNotEqual(direct_motion, final_motion)

    def test_final_only_branch_ties_use_strict_m11_then_m22_order(self) -> None:
        one = 0x3F800000
        neg_one = 0xBF800000
        half_sqrt = 0x3F3504F3
        cases = {
            # m00 == m11 > m22: strict m00 comparisons fail, then m11 wins.
            "m00=m11": ([0, one, 0, one, 0, 0, 0, 0, neg_one], [half_sqrt, half_sqrt, 0, 0]),
            # m11 == m22 > m00: strict m11 > m22 fails, so m22 wins.
            "m11=m22": ([neg_one, 0, 0, 0, 0, one, 0, one, 0], [0, half_sqrt, half_sqrt, 0]),
            # m00 == m22 > m11: strict m00 > m22 fails, so m22 wins.
            "m00=m22": ([0, 0, one, 0, neg_one, 0, one, 0, 0], [half_sqrt, 0, half_sqrt, 0]),
        }
        for label, (matrix, expected) in cases.items():
            with self.subTest(label=label):
                self.assertEqual(owner._standard_final_only(self.arithmetic, matrix, "row-major"), expected)
                self.assertEqual(owner._direct_component_sqrt(self.arithmetic, matrix, "row-major"), expected)

    def test_exact_midpoint_ties_and_subnormal_boundary(self) -> None:
        # Midpoint between 1.0 and its next representable value chooses the
        # even lower significand; the following midpoint chooses the even
        # upper significand.  The expected choice is independently expressed
        # as an exact Fraction, not through the production helper.
        lower = fractions.Fraction(1)
        midpoint = lower + fractions.Fraction(1, 1 << 24)
        self.assertEqual(owner._round_sqrt_ratio(midpoint.numerator, midpoint.denominator, 1), 0x3F800000)
        odd_midpoint = fractions.Fraction((1 << 24) + 3, 1 << 24)
        self.assertEqual(owner._round_sqrt_ratio(odd_midpoint.numerator, odd_midpoint.denominator, 1), 0x3F800002)
        # Around largest-subnormal/least-normal, below the tie refuses as a
        # nonzero subnormal while the tie and above round to least normal.
        below = fractions.Fraction((1 << 25) - 3, 1 << 151)
        tie = fractions.Fraction((1 << 25) - 2, 1 << 151)
        above = fractions.Fraction((1 << 25) - 1, 1 << 151)
        with self.assertRaises(owner.ModelRefusal):
            owner._round_sqrt_ratio(below.numerator, below.denominator, 1)
        self.assertEqual(owner._round_sqrt_ratio(tie.numerator, tie.denominator, 1), 0x00800000)
        self.assertEqual(owner._round_sqrt_ratio(above.numerator, above.denominator, 1), 0x00800000)
        self.assertEqual(owner._sqrt_fraction_component(fractions.Fraction(0), -1), 0x80000000)
        self.assertEqual(owner._sqrt_fraction_component(fractions.Fraction(1, 2)), 0x3EB504F3)

    def test_randomized_sqrt_ratio_matches_independent_fraction_oracle(self) -> None:
        # Use odd perfect-square radicands so the expected value is an exact
        # rational, then span nearly the whole normal exponent range.  The
        # Fraction oracle has a separate significand/exponent implementation;
        # no production sqrt or rounding helper is called here.
        rng = random.Random(0x7A11CE)
        checked = 0
        attempts = 0
        while checked < 256 and attempts < 512:
            attempts += 1
            numerator = ((1 << 24) + rng.randrange(1, 1 << 20)) | 1
            denominator = 1 << rng.randrange(0, 12)
            square_root = (rng.randrange(1, 16) | 1)
            scale = rng.randrange(-110, 101)
            if scale >= 0:
                numerator <<= scale
            else:
                denominator <<= -scale
            value = fractions.Fraction(numerator, denominator * square_root)
            expected = IndependentFractionOracle.round_fraction(value)
            # Exclude the exact adjacent midpoint cases so this differential
            # corpus exercises ordinary carry/exponent paths, while dedicated
            # tests above own the tie policy.
            for left, right in ((expected - 1, expected), (expected, expected + 1)):
                if left < 0 or right > 0x7F7FFFFF:
                    continue
                if value == (IndependentFractionOracle.bits_to_fraction(left) + IndependentFractionOracle.bits_to_fraction(right)) / 2:
                    break
            else:
                actual = owner._round_sqrt_ratio(numerator, denominator, square_root * square_root)
                self.assertEqual(actual, expected)
                checked += 1
        self.assertEqual(checked, 256)
        self.assertLessEqual(attempts, 512)

    def test_direct_negative_radicand_refuses(self) -> None:
        one = 0x3F800000
        neg_one = 0xBF800000
        with self.assertRaises(owner.ModelRefusal):
            owner._direct_component_sqrt(self.arithmetic, [neg_one, 0, 0, 0, one, 0, 0, 0, one], "row-major")

    def test_candidate_result_taxonomy_distinguishes_zero_one_multiple(self) -> None:
        self.assertEqual(
            owner._classify_candidate_exact_count(0),
            ("owner-rotation-conversion-refused", "no-exact-candidate", False),
        )
        self.assertEqual(
            owner._classify_candidate_exact_count(1),
            ("owner-rotation-conversion-corpus-bounded", "none", True),
        )
        self.assertEqual(
            owner._classify_candidate_exact_count(2),
            ("owner-rotation-conversion-refused", "multiple-exact-candidates", False),
        )

    def test_candidate_output_bit_mismatch_is_not_tolerated(self) -> None:
        identity = [0x3F800000, 0, 0, 0, 0x3F800000, 0, 0, 0, 0x3F800000]
        actual = owner._evaluate_candidate(
            self.arithmetic,
            ("row-major:trace:per-operation-binary32:as-computed:none", "row-major", "trace", "as-computed", "none"),
            identity,
        )
        expected = ([0, 0, 0, 0x3F800000], [0x3F800000, 0, 0, 0, 0x3F800000, 0, 0, 0, 0x3F800000])
        self.assertEqual(actual, expected)
        mutated = list(expected[0])
        mutated[0] ^= 1
        self.assertNotEqual(actual[0], mutated)

    def test_closed_candidate_family_and_duplicate_key_refusal(self) -> None:
        candidates = owner._candidate_names()
        self.assertEqual(len(candidates), 34)
        names = {item[0] for item in candidates}
        self.assertTrue(any("transposed" in item for item in names))
        self.assertTrue(any("final-only-rounding" in item for item in names))
        self.assertTrue(any("direct-component-sqrt-copysign" in item for item in names))
        self.assertTrue(any("reciprocal-trace-positive" in item for item in names))
        self.assertEqual(
            owner.HISTORICAL_RECIPROCAL_REFERENCE_SHA256,
            "745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189",
        )
        with self.assertRaises(owner.AdmissionError):
            owner._json_no_duplicates(b'{"outer":{"x":1,"x":2}}')
        with self.assertRaises(owner.AdmissionError):
            owner._json_no_duplicates(b'{"x":1,"x":2}')

    def test_noncanonical_root_argument_refuses_without_opening(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            value = str(Path(temporary) / "20260823-rigid-quaternion-schema12-pine05-01")
            with self.assertRaises(owner.AdmissionError):
                owner._open_root(value, "pine05-schema12")

    def _canonical_roots(self):
        return {
            role: [f"captures/private/20260823-{stem}-{index:02d}" for index in (1, 2, 3)]
            for role, (_, stem) in owner.ROLE_ROOTS.items()
        }

    def test_duplicate_and_missing_suffixes_refuse_before_evaluation(self) -> None:
        roots = self._canonical_roots()
        roots["pine05-schema12"] = [roots["pine05-schema12"][0]] * 3
        with self.assertRaises(owner.AdmissionError):
            owner.admit(roots)
        roots = self._canonical_roots()
        roots["pine05-schema12"] = [roots["pine05-schema12"][0], roots["pine05-schema12"][2], roots["pine05-schema12"][2]]
        with self.assertRaises(owner.AdmissionError):
            owner.admit(roots)

    def test_global_duplicate_held_inode_refuses(self) -> None:
        if not Path("captures/private/20260823-rigid-quaternion-schema12-pine05-01").is_dir():
            self.skipTest("retained private role set unavailable")
        held = owner._open_root("captures/private/20260823-rigid-quaternion-schema12-pine05-01", "pine05-schema12")
        try:
            held_by_role = {role: [held] * 3 for role in owner.ROLE_ORDER}
            with self.assertRaises(owner.AdmissionError):
                owner._require_global_held_identity_uniqueness(held_by_role)
        finally:
            owner.os.close(held.fd)

    def test_retained_groups_are_exact_three_or_refuse(self) -> None:
        roots = self._canonical_roots()
        if not all(Path(value).is_dir() for values in roots.values() for value in values):
            self.skipTest("retained private role set unavailable")
        result = owner.admit(roots)
        self.assertEqual(result["groups"], 7)
        self.assertEqual(result["runs_per_group"], 3)
        self.assertEqual(result["candidate_family_count"], 34)
        self.assertEqual(result["status"], "owner-rotation-conversion-refused")
        self.assertEqual(result["refusal_reason"], "no-exact-candidate")
        self.assertFalse(result["production_integration"])
        self.assertEqual(len(result["source_identity_sha256"]), 64)


if __name__ == "__main__":
    unittest.main()
