"""Focused offline tests for the schema-25 branch-triad selector."""

from __future__ import annotations

from fractions import Fraction
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]


def load_module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


SEARCH = load_module(ROOT / "tools" / "owner_rotation_branch_triad_search.py", "branch_triad_search_tests")


class BranchTriadSearchTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.result = SEARCH.search()

    def setUp(self) -> None:
        self.spec, self.spec_digest = SEARCH.load_spec()
        self.math = SEARCH._load_math()

    def test_closed_authenticated_spec_and_dependency(self) -> None:
        self.assertEqual(self.spec_digest, "99b25d859bd83048e98974ec5c90bab50d1d012d3e6fc783912fea3859867e9a")
        self.assertEqual(SEARCH.MATH_SHA256, "9eccef39836ba533c7ac0c5e237ecce7784324a4dd62ed0f04aa305ae53ee20e")
        self.assertEqual(self.spec["candidate_family"], ["reciprocal-largest-diagonal", "inverse-scale-largest-diagonal", "standard-divide", "standard-final-only", "transposed-reciprocal", "global-negation", "reassociated-term"])
        self.assertFalse(self.spec["private_inputs"])
        self.assertFalse(self.spec["production_integration"])
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec({**self.spec, "operation_association": "(1+largest)-(other_a+other_b)"})
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec({**self.spec, "candidate_bound": True})
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._unique_json(b'{"x":1,"x":2}', "spec")

    def test_spec_and_math_tamper_fail_closed(self) -> None:
        spec_bytes = SEARCH.SPEC_PATH.read_bytes()
        math_bytes = (ROOT / "tools" / SEARCH.MATH_NAME).read_bytes()
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            spec_path = directory / SEARCH.SPEC_PATH.name
            math_path = directory / SEARCH.MATH_NAME
            spec_path.write_bytes(spec_bytes)
            math_path.write_bytes(math_bytes)
            spec_path.chmod(0o600)
            math_path.chmod(0o600)
            with mock.patch.object(SEARCH, "TOOLS", directory), mock.patch.object(SEARCH, "SPEC_PATH", spec_path):
                self.assertEqual(SEARCH.load_spec()[1], self.spec_digest)
                self.assertEqual(SEARCH._load_math().__name__, "authenticated_branch_triad_math")
                spec_path.write_bytes(spec_bytes.replace(b'"candidate_bound": 2048', b'"candidate_bound": 2047'))
                spec_path.chmod(0o600)
                with self.assertRaisesRegex(SEARCH.SearchError, "triad-spec-hash-refused"):
                    SEARCH.load_spec()
                spec_path.write_bytes(spec_bytes)
                spec_path.chmod(0o600)
                math_path.write_bytes(math_bytes + b"\n")
                math_path.chmod(0o600)
                with self.assertRaisesRegex(SEARCH.SearchError, "triad-math-hash-refused"):
                    SEARCH._load_math()

    def test_selection_is_deterministic_and_exactly_one_public_matrix_per_branch(self) -> None:
        first = self.result
        second = SEARCH.search()
        self.assertEqual(first, second)
        self.assertEqual(first["status"], "triad-selected")
        self.assertEqual(first["attempts"], 12636)
        self.assertEqual(first["quaternion_constructed"], 12636)
        self.assertEqual(first["rotation_valid"], 10402)
        self.assertEqual(first["branch_valid"], {"m00": 2204, "m11": 2048, "m22": 2160})
        self.assertEqual(first["domain_refused"], {"m00": 8198, "m11": 8354, "m22": 8242})
        self.assertEqual(first["result_sha256"], "a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b")
        for branch in SEARCH.BRANCHES:
            selected = first["selected"][branch]
            self.assertEqual(len(selected["matrix_words"]), 9)
            self.assertEqual(selected["semantic_class_count"], 6)
            self.assertEqual(selected["desired_class"], 0)
            self.assertGreaterEqual(selected["minimum_competitor_ulp_distance"], 1)
            matrix = [int(word, 16) for word in selected["matrix_words"]]
            self.assertTrue(self.math.matrix_valid(matrix))
            self.assertEqual(len(set(matrix)), 9)
            self.assertTrue(all(word not in (0, self.math.SIGN) for word in matrix))

    def test_each_strict_branch_and_exact_term_association(self) -> None:
        result = self.result
        for branch in SEARCH.BRANCHES:
            matrix = [int(word, 16) for word in result["selected"][branch]["matrix_words"]]
            term = self.math.branch_term(matrix, branch)
            m00, _, _, _, m11, _, _, _, m22 = matrix
            trace = self.math.add32(self.math.add32(m00, m11), m22)
            self.assertLessEqual(self.math.compare(trace, 0), 0)
            diagonal = {"m00": (m00, m11, m22), "m11": (m11, m00, m22), "m22": (m22, m00, m11)}[branch]
            self.assertGreater(self.math.compare(diagonal[0], diagonal[1]), 0)
            self.assertGreater(self.math.compare(diagonal[0], diagonal[2]), 0)
            reassociated = self.math.sub32(self.math.add32(SEARCH.ONE, diagonal[0]), self.math.add32(diagonal[1], diagonal[2]))
            self.assertNotEqual(term, reassociated)

    def test_fraction_identity_and_alias_output_bits(self) -> None:
        result = self.result
        for branch in SEARCH.BRANCHES:
            matrix = [int(word, 16) for word in result["selected"][branch]["matrix_words"]]
            term = self.math.branch_term(matrix, branch)
            root = self.math.sqrt32(term)
            root_fraction = self.math.word_fraction(root)
            self.assertEqual(Fraction(1, 2) / root_fraction, Fraction(1, 2 * root_fraction))
            self.assertEqual(self.math.sequence(matrix, branch, False), self.math.sequence(matrix, branch, True))

    def test_binary32_boundaries_and_rejections(self) -> None:
        minimum = 0x00800000
        maximum = 0x7F7FFFFF
        self.assertTrue(self.math.normal_word(minimum))
        self.assertTrue(self.math.normal_word(maximum))
        self.assertEqual(self.math.round_fraction(Fraction(1, 1 << 126)), minimum)
        self.assertEqual(self.math.round_fraction(self.math.word_fraction(maximum)), maximum)
        self.assertEqual(self.math.sqrt32(SEARCH.ONE), SEARCH.ONE)
        for word in (0, self.math.SIGN, 0x00000001, 0x80000001, 0x7F800000, 0xFF800000):
            self.assertFalse(self.math.normal_word(word))
        with self.assertRaises(self.math.MathRefusal):
            self.math.word_fraction(0x00000001)
        with self.assertRaises(self.math.MathRefusal):
            self.math.round_fraction(Fraction(1, 1 << 149))
        with self.assertRaises(self.math.MathRefusal):
            self.math.round_fraction(Fraction(1 << 200))

    def test_candidate_family_covers_layout_sign_and_reassociation(self) -> None:
        result = self.result
        for branch in SEARCH.BRANCHES:
            matrix = [int(word, 16) for word in result["selected"][branch]["matrix_words"]]
            outputs = SEARCH._candidate_outputs(self.math, matrix, branch)
            self.assertEqual(outputs["reciprocal-largest-diagonal"], outputs["inverse-scale-largest-diagonal"])
            self.assertNotEqual(outputs["reciprocal-largest-diagonal"], outputs["transposed-reciprocal"])
            self.assertNotEqual(outputs["reciprocal-largest-diagonal"], outputs["global-negation"])
            self.assertNotEqual(outputs["reciprocal-largest-diagonal"], outputs["reassociated-term"])

    def test_source_and_output_are_public_offline_only(self) -> None:
        source = (ROOT / "tools" / "owner_rotation_branch_triad_search.py").read_text()
        self.assertNotIn("captures/private", source)
        self.assertNotIn("CAPTURE_BASE", source)
        result = self.result
        encoded = json.dumps(result, sort_keys=True, separators=(",", ":"))
        self.assertNotIn("native_output", encoded)
        self.assertNotIn("captures", encoded.lower())
        self.assertFalse(result["production_integration"])


if __name__ == "__main__":
    unittest.main()
