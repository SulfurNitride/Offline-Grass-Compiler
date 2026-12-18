"""Offline contract tests for the bounded schema-24 m00 sequence search."""

from __future__ import annotations

import importlib.util
import hashlib
import json
import os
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
    spec.loader.exec_module(module)
    return module


SEARCH = load_module(
    ROOT / "tools" / "owner_rotation_m00_sequence_search.py",
    "owner_rotation_m00_sequence_search_tests",
)


class OwnerRotationM00SequenceSearchTests(unittest.TestCase):
    def setUp(self) -> None:
        self.spec, self.spec_digest = SEARCH.load_spec()
        self.arithmetic = SEARCH._load_arithmetic()

    def test_spec_is_closed_pinned_and_rejects_malformed_variants(self) -> None:
        self.assertEqual(self.spec_digest, "b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4")
        self.assertEqual(self.spec["operation_association"], "1+((m00-m11)-m22)")
        self.assertFalse(self.spec["private_inputs"])
        self.assertFalse(self.spec["production_integration"])
        malformed = dict(self.spec)
        malformed.pop("operation_association")
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec(malformed)
        malformed = dict(self.spec)
        malformed["operation_association"] = "(1+m00)-(m11+m22)"
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec(malformed)
        malformed = dict(self.spec)
        malformed["attempt_bound"] = True
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec(malformed)
        malformed = dict(self.spec)
        malformed["accepted_bound"] = malformed["attempt_bound"] + 1
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec(malformed)
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._unique_json(b'{"x":1,"x":2}', "spec")

    def test_direct_spec_loader_authenticates_canonical_temp_fixture(self) -> None:
        canonical = SEARCH.SPEC_PATH.read_bytes()
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            path = directory / SEARCH.SPEC_PATH.name
            path.write_bytes(canonical)
            path.chmod(0o600)
            with mock.patch.object(SEARCH, "TOOLS", directory), mock.patch.object(SEARCH, "SPEC_PATH", path):
                loaded, digest = SEARCH.load_spec()
            self.assertEqual(loaded, self.spec)
            self.assertEqual(digest, SEARCH.CANONICAL_SPEC_SHA256)

    def test_direct_spec_loader_rejects_same_owner_bound_replacements(self) -> None:
        for field, value in (
            ("attempt_bound", 8191),
            ("accepted_bound", 511),
            ("separator_output_bound", 15),
        ):
            with self.subTest(field=field):
                replacement = dict(self.spec)
                replacement[field] = value
                payload = json.dumps(replacement, sort_keys=True, indent=2).encode("ascii")
                with tempfile.TemporaryDirectory() as temporary:
                    directory = Path(temporary)
                    path = directory / SEARCH.SPEC_PATH.name
                    path.write_bytes(payload)
                    path.chmod(0o600)
                    with mock.patch.object(SEARCH, "TOOLS", directory), mock.patch.object(SEARCH, "SPEC_PATH", path):
                        with self.assertRaisesRegex(SEARCH.SearchError, "search-spec-hash-refused"):
                            SEARCH.load_spec()

    def test_direct_spec_loader_rejects_held_replacement_and_tamper(self) -> None:
        canonical = SEARCH.SPEC_PATH.read_bytes()
        replacement = dict(self.spec)
        replacement["attempt_bound"] = 8191
        variant = json.dumps(replacement, sort_keys=True, indent=2).encode("ascii")
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            path = directory / SEARCH.SPEC_PATH.name
            held_replacement = directory / "replacement.json"
            path.write_bytes(canonical)
            held_replacement.write_bytes(variant)
            path.chmod(0o600)
            held_replacement.chmod(0o600)
            original_read = SEARCH._read_exact

            def replace_after_read(fd: int, size: int, label: str) -> bytes:
                payload = original_read(fd, size, label)
                os.replace(held_replacement, path)
                return payload

            with mock.patch.object(SEARCH, "TOOLS", directory), mock.patch.object(SEARCH, "SPEC_PATH", path), mock.patch.object(SEARCH, "_read_exact", side_effect=replace_after_read):
                with self.assertRaisesRegex(SEARCH.SearchError, "search-spec-(identity-refused|entry-changed)"):
                    SEARCH.load_spec()

            path.write_bytes(canonical)
            path.chmod(0o600)

            def tamper_after_read(fd: int, size: int, label: str) -> bytes:
                payload = original_read(fd, size, label)
                path.write_bytes(variant)
                path.chmod(0o600)
                return payload

            with mock.patch.object(SEARCH, "TOOLS", directory), mock.patch.object(SEARCH, "SPEC_PATH", path), mock.patch.object(SEARCH, "_read_exact", side_effect=tamper_after_read):
                with self.assertRaisesRegex(SEARCH.SearchError, "search-spec-identity-refused"):
                    SEARCH.load_spec()

    def test_normal_search_rejects_spec_overrides(self) -> None:
        with self.assertRaisesRegex(SEARCH.SearchError, "search-spec-override-refused"):
            SEARCH.search(self.spec)

    def test_association_is_exact_and_reassociation_is_rejected(self) -> None:
        matrix = [
            0x3E860DCA, 0x3F1197EE, 0xBF479D4D,
            0xBE8F3FF6, 0xBF3A7F5D, 0xBF2013A2,
            0xBF6C75B9, 0x3EC385A4, 0xBD0183C6,
        ]
        expected = self.arithmetic._add32(
            SEARCH.ONE,
            self.arithmetic._add32(
                self.arithmetic._add32(matrix[0], matrix[4], subtract=True),
                matrix[8],
                subtract=True,
            ),
        )
        reassociated = self.arithmetic._add32(
            self.arithmetic._add32(SEARCH.ONE, matrix[0]),
            self.arithmetic._add32(matrix[4], matrix[8]),
            subtract=True,
        )
        self.assertNotEqual(expected, reassociated)
        self.assertEqual(SEARCH._branch_matrix(self.arithmetic, matrix)[-1], expected)
        malformed = dict(self.spec)
        malformed["operation_association"] = "(1+m00)-(m11+m22)"
        with self.assertRaises(SEARCH.SearchError):
            SEARCH._validate_spec(malformed)

    def test_generated_rotation_corpus_is_bounded_and_deterministic(self) -> None:
        first = SEARCH.search()
        second = SEARCH.search()
        self.assertEqual(first, second)
        self.assertEqual(first["status"], "no-bounded-separator")
        self.assertEqual(first["attempts"], 3513)
        self.assertEqual(first["quaternion_constructed"], 3513)
        self.assertEqual(first["rotation_valid"], 2657)
        self.assertEqual(first["branch_valid"], 512)
        self.assertEqual(first["safe_pairs"], 512)
        self.assertEqual(first["equivalent_pairs"], 512)
        self.assertEqual(first["separated_pairs"], 0)
        self.assertEqual(first["domain_refused_pairs"], 0)
        self.assertEqual(first["corpus_digest"], "dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f")
        self.assertEqual(
            hashlib.sha256(
                json.dumps(first, sort_keys=True, separators=(",", ":")).encode("ascii")
            ).hexdigest(),
            "4385daa3b32ddcc2a10d1808c39ff0479f11c8d1ddbc51c7e187007b0560e4ae",
        )
        self.assertEqual(first["separators"], [])
        self.assertLessEqual(first["attempts"], first["attempt_bound"])
        self.assertLessEqual(first["safe_pairs"], first["accepted_bound"])
        self.assertEqual(first["spec_sha256"], self.spec_digest)

    def test_public_rotation_construction_and_strict_m00_gate(self) -> None:
        rng = SEARCH._SplitMix64(self.spec["seed"])
        seen = 0
        for _ in range(64):
            raw = [SEARCH._quaternion_word(rng) for _ in range(4)]
            quaternion = self.arithmetic._normalize_first_quaternion(raw)
            matrix = SEARCH._matrix_from_quaternion(self.arithmetic, quaternion)
            if not SEARCH.matrix_valid(self.arithmetic, matrix):
                continue
            try:
                SEARCH._branch_matrix(self.arithmetic, matrix)
            except SEARCH.SearchError:
                continue
            seen += 1
            self.assertTrue(all(SEARCH._bits_ok(word) for word in matrix))
            trace = self.arithmetic._add32(
                self.arithmetic._add32(matrix[0], matrix[4]), matrix[8]
            )
            self.assertLessEqual(SEARCH.compare_f32(self.arithmetic, trace, 0), 0)
            branch = SEARCH._branch_matrix(self.arithmetic, matrix)
            self.assertGreater(SEARCH.compare_f32(self.arithmetic, branch[0], branch[4]), 0)
            self.assertGreater(SEARCH.compare_f32(self.arithmetic, branch[0], branch[8]), 0)
        self.assertGreater(seen, 0)

    def test_signed_zero_subnormal_nonfinite_and_domain_edges_fail_closed(self) -> None:
        self.assertTrue(SEARCH._bits_ok(0x00000000))
        self.assertTrue(SEARCH._bits_ok(0x80000000))
        self.assertFalse(SEARCH._bits_ok(0x00000001))
        self.assertFalse(SEARCH._bits_ok(0x7F800000))
        self.assertFalse(SEARCH._bits_ok(0x7FC00000))

        half_turn = [SEARCH.ONE, 0, 0, 0, 0xBF800000, 0, 0, 0, 0xBF800000]
        relation = SEARCH.compare_sequences(self.arithmetic, half_turn)
        self.assertEqual(relation["status"], "equivalent")
        signed_zero = list(half_turn)
        signed_zero[1] = 0x80000000
        self.assertEqual(
            SEARCH.compare_sequences(self.arithmetic, signed_zero)["status"],
            "equivalent",
        )
        for index, word in ((1, 0x00000001), (1, 0x7F800000), (1, 0x7FC00000)):
            malformed = list(half_turn)
            malformed[index] = word
            self.assertEqual(
                SEARCH.compare_sequences(self.arithmetic, malformed)["status"],
                "domain-refused",
            )
        negative_radicand = [0xBF800000, 0, 0, 0, SEARCH.ONE, 0, 0, 0, SEARCH.ONE]
        self.assertEqual(
            SEARCH.compare_sequences(self.arithmetic, negative_radicand)["status"],
            "domain-refused",
        )

    def test_relation_reports_equivalence_and_separation_without_native_claim(self) -> None:
        equivalent = SEARCH._relation((1, 2, 3, 4), (1, 2, 3, 4))
        separated = SEARCH._relation((1, 2, 3, 4), (1, 2, 3, 5))
        self.assertEqual(equivalent["status"], "equivalent")
        self.assertEqual(equivalent["different_word_count"], 0)
        self.assertEqual(separated["status"], "separated")
        self.assertEqual(separated["different_word_count"], 1)
        self.assertGreaterEqual(separated["maximum_ulp_distance"], 1)
        self.assertFalse(SEARCH.search()["production_integration"])

    def test_search_source_and_output_have_no_private_capture_access(self) -> None:
        source = (ROOT / "tools" / "owner_rotation_m00_sequence_search.py").read_text()
        self.assertNotIn("captures/private", source)
        self.assertNotIn("CAPTURE_BASE", source)
        result = SEARCH.search()
        serialized = json.dumps(result, sort_keys=True, separators=(",", ":"))
        self.assertNotIn("0x", serialized)
        self.assertNotIn("native_output", serialized)


if __name__ == "__main__":
    unittest.main()
