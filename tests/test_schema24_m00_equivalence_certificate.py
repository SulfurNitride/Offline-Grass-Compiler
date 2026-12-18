"""Focused tests for the standalone schema-24 m00 equivalence certificate."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import sys
import tempfile
import unittest
from fractions import Fraction
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]
CERTIFICATE_PATH = ROOT / "tools" / "schema24_m00_equivalence_certificate.py"
SPEC_PATH = ROOT / "tools" / "schema24_m00_equivalence_certificate_spec.json"
MATH_PATH = ROOT / "tools" / "schema24_m00_equivalence_math.py"


def load_module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


CERTIFICATE = load_module(CERTIFICATE_PATH, "schema24_m00_equivalence_certificate_tests")
MATH = load_module(MATH_PATH, "schema24_m00_equivalence_math_tests")


class IndependentFractionOracle:
    """Exact Fraction oracle kept independent of the certificate dependency."""

    @staticmethod
    def value(bits: int) -> Fraction:
        sign = -1 if bits & 0x80000000 else 1
        exponent_field = (bits >> 23) & 0xFF
        fraction = bits & 0x7FFFFF
        if exponent_field in (0, 0xFF):
            raise ValueError("normal finite word required")
        significand = (1 << 23) | fraction
        power = exponent_field - 150
        if power >= 0:
            return Fraction(significand << power, 1) * sign
        return Fraction(significand, 1 << -power) * sign


class Schema24M00EquivalenceCertificateTests(unittest.TestCase):
    def test_canonical_certificate_is_deterministic_and_digestable(self) -> None:
        first = CERTIFICATE.build_certificate()
        second = CERTIFICATE.build_certificate()
        self.assertEqual(first, second)
        self.assertEqual(first["status"], "confirmed-in-domain-equivalence")
        self.assertEqual(first["result_sha256"], "9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff")
        body = dict(first)
        digest = body.pop("result_sha256")
        self.assertEqual(
            hashlib.sha256(
                json.dumps(body, sort_keys=True, separators=(",", ":")).encode("ascii")
            ).hexdigest(),
            digest,
        )
        self.assertEqual(first["domain"]["root_words_admitted"], 2_097_152_001)
        self.assertEqual(first["checks"]["boundary_case_count"], 1_251)
        self.assertEqual(first["checks"]["reciprocal_significand_scan_count"], 1 << 23)
        self.assertEqual(
            first["checks"]["reciprocal_rounding_relation_counts"],
            {"exact": 1, "lower": 4_194_554, "tie-even": 0, "tie-odd": 0, "upper": 4_194_053},
        )
        self.assertTrue(first["proof"]["all_significands_symbolically_checked"])
        self.assertTrue(first["proof"]["symbolic_domain_reduction"])
        self.assertEqual(first["proof"]["symbolic_significands_covered"], 1 << 23)
        self.assertTrue(first["proof"]["identical_numerator_mul32_lanes"])
        self.assertEqual(first["native_internal_order"], "unknown-output-irrelevant-in-domain")

    def test_fraction_identities_cover_exponent_and_significand_boundaries(self) -> None:
        for exponent_field in (2, 3, 126, 251, 252):
            for significand in (MATH.SIGNIFICAND_MIN, MATH.SIGNIFICAND_MIN + 1, MATH.SIGNIFICAND_MAX - 1, MATH.SIGNIFICAND_MAX):
                with self.subTest(exponent_field=exponent_field, significand=significand):
                    root_bits = MATH.make_word(exponent_field, significand)
                    root = IndependentFractionOracle.value(root_bits)
                    scalar_a = root / 2
                    scalar_b = (root * 2) / 4
                    reciprocal_a = Fraction(1, 2) / root
                    reciprocal_b = Fraction(1, 2 * root)
                    self.assertEqual(scalar_a, scalar_b)
                    self.assertEqual(reciprocal_a, reciprocal_b)
                    value = MATH.decode_word(root_bits)
                    self.assertEqual(MATH.scale_word(value, -1), MATH.make_word(exponent_field - 1, significand))
                    self.assertEqual(MATH.scale_word(value, 1), MATH.make_word(exponent_field + 1, significand))
        # RN-even midpoint handling itself is checked independently of the
        # no-tie reciprocal scan.
        self.assertEqual(MATH.round_nearest_even(8, 1, 2), (8, "tie-even"))
        self.assertEqual(MATH.round_nearest_even(9, 1, 2), (10, "tie-odd"))

    def test_admitted_domain_and_relaxed_domain_refuse_closed_edges(self) -> None:
        for exponent_field, significand in (
            (2, MATH.SIGNIFICAND_MIN),
            (251, MATH.SIGNIFICAND_MAX),
            (252, MATH.SIGNIFICAND_MIN),
        ):
            bits = MATH.make_word(exponent_field, significand)
            value, reciprocal, _ = CERTIFICATE._admit_root(MATH, bits)
            self.assertEqual(value.bits, bits)
            self.assertEqual(MATH.decode_word(reciprocal).exponent_field >= 1, True)
        invalid = (
            0x00000000,  # zero
            0x80000000,  # signed zero
            0x00000001,  # subnormal
            0x7F800000,  # infinity
            0x7FC00000,  # NaN
            0x00800000,  # root/2 subnormal
            0x7E800000,  # reciprocal subnormal
            0x7E800001,  # upper reciprocal boundary, still subnormal
            0x7F000000,  # 2*root overflow
            0x80000001,  # negative subnormal
        )
        for bits in invalid:
            with self.subTest(bits=hex(bits)), self.assertRaises((CERTIFICATE.CertificateError, MATH.MathRefusal)):
                CERTIFICATE._admit_root(MATH, bits)
        with self.assertRaisesRegex(CERTIFICATE.CertificateError, "override-refused"):
            CERTIFICATE.build_certificate({})

    def test_spec_and_rounding_contract_tamper_refuse_before_use(self) -> None:
        spec, digest = CERTIFICATE.load_spec()
        self.assertEqual(digest, CERTIFICATE.CANONICAL_SPEC_SHA256)
        self.assertEqual(spec["rounding"]["mode"], "RN-ties-even")
        for field, value in (("mode", "toward-zero"), ("mxcsr_ftz", True), ("mxcsr_daz", True)):
            altered = json.loads(SPEC_PATH.read_text())
            altered["rounding"][field] = value
            with self.subTest(field=field), self.assertRaises(CERTIFICATE.CertificateError):
                CERTIFICATE._validate_spec(altered)
        altered = json.loads(SPEC_PATH.read_text())
        altered["proof_contract"]["term_association_is_native_claim"] = True
        with self.assertRaises(CERTIFICATE.CertificateError):
            CERTIFICATE._validate_spec(altered)
        with self.assertRaises(CERTIFICATE.CertificateError):
            CERTIFICATE._unique_json(b'{"a":1,"a":2}', "spec")

    @staticmethod
    def _copy_artifacts(destination: Path) -> None:
        for source in (SPEC_PATH, MATH_PATH):
            target = destination / source.name
            target.write_bytes(source.read_bytes())
            target.chmod(0o600)

    def test_authenticated_spec_math_fixture_and_tamper_race(self) -> None:
        original_tools = CERTIFICATE.TOOLS
        original_spec = CERTIFICATE.SPEC_PATH
        original_math = CERTIFICATE.MATH_PATH
        with tempfile.TemporaryDirectory() as temporary:
            tools = Path(temporary) / "tools"
            tools.mkdir(mode=0o700)
            self._copy_artifacts(tools)
            CERTIFICATE.TOOLS = tools
            CERTIFICATE.SPEC_PATH = tools / SPEC_PATH.name
            CERTIFICATE.MATH_PATH = tools / MATH_PATH.name
            try:
                loaded, digest = CERTIFICATE.load_spec()
                self.assertEqual(loaded["version"], "1.0.0")
                self.assertEqual(digest, CERTIFICATE.CANONICAL_SPEC_SHA256)
                module, digest = CERTIFICATE._load_math()
                self.assertEqual(module.SIGNIFICAND_MIN, 1 << 23)
                self.assertEqual(digest, CERTIFICATE.CANONICAL_MATH_SHA256)
                CERTIFICATE.MATH_PATH.write_bytes(MATH_PATH.read_bytes() + b"\n")
                CERTIFICATE.MATH_PATH.chmod(0o600)
                with self.assertRaisesRegex(CERTIFICATE.CertificateError, "math-hash-refused"):
                    CERTIFICATE._load_math()
            finally:
                CERTIFICATE.TOOLS = original_tools
                CERTIFICATE.SPEC_PATH = original_spec
                CERTIFICATE.MATH_PATH = original_math

        with tempfile.TemporaryDirectory() as temporary:
            tools = Path(temporary) / "tools"
            tools.mkdir(mode=0o700)
            self._copy_artifacts(tools)
            held_replacement = tools / "replacement.json"
            replacement = json.loads(SPEC_PATH.read_text())
            replacement["version"] = "1.0.1"
            held_replacement.write_text(json.dumps(replacement, sort_keys=True))
            held_replacement.chmod(0o600)
            path = tools / SPEC_PATH.name
            original_read = CERTIFICATE._read_exact

            def replace_after_read(fd: int, size: int, label: str) -> bytes:
                payload = original_read(fd, size, label)
                os.replace(held_replacement, path)
                return payload

            CERTIFICATE.TOOLS = tools
            CERTIFICATE.SPEC_PATH = path
            try:
                with mock.patch.object(CERTIFICATE, "_read_exact", side_effect=replace_after_read):
                    with self.assertRaisesRegex(CERTIFICATE.CertificateError, "(identity-refused|entry-changed)"):
                        CERTIFICATE.load_spec()
            finally:
                CERTIFICATE.TOOLS = original_tools
                CERTIFICATE.SPEC_PATH = original_spec

    def test_no_private_runtime_or_frozen_search_dependency(self) -> None:
        source = CERTIFICATE_PATH.read_text()
        math_source = MATH_PATH.read_text()
        for text in (source, math_source):
            self.assertNotIn("captures/private", text)
            self.assertNotIn("owner_rotation_m00_sequence_search", text)
            self.assertNotIn("admit_set_rotation_semantics", text)
            self.assertNotIn("float(", text)
        self.assertEqual(
            hashlib.sha256((ROOT / "tools/owner_rotation_m00_sequence_search.py").read_bytes()).hexdigest(),
            "195debcb7f01b8ac45598984d21463ecbed2d00f70563e74dfe69e4921b70797",
        )
        self.assertEqual(
            hashlib.sha256((ROOT / "tools/owner_rotation_m00_sequence_search_spec.json").read_bytes()).hexdigest(),
            "b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4",
        )
        result = CERTIFICATE.build_certificate()
        encoded = json.dumps(result, sort_keys=True, separators=(",", ":"))
        self.assertNotIn("/var/", encoded)
        self.assertNotIn("captures", encoded)
        self.assertFalse(result["runtime_access"])
        self.assertFalse(result["production_integration"])


if __name__ == "__main__":
    unittest.main()
