from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import pathlib
import random
import tempfile
import unittest
from fractions import Fraction


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOL_PATH = ROOT / "tools" / "set_rotation_numeric_domain.py"
SPEC_PATH = ROOT / "tools" / "set_rotation_numeric_domain_spec.json"
STATIC_PATH = ROOT / "tools" / "set_rotation_static_ir_spec.json"
ADMISSION_PATH = ROOT / "tools" / "admit_set_rotation_semantics.py"


def load_module(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


NUMERIC = load_module(TOOL_PATH, "set_rotation_numeric_domain_tests")


CLASSES = (
    "sign-mask-vector-low-zero-high-sign",
    "scalar-one-vector",
    "sign-mask-vector-middle-zero",
)
CONSTANTS = {
    CLASSES[0]: [0, 0x80000000, 0x80000000, 0x80000000],
    CLASSES[1]: [0x3F800000, 0, 0, 0],
    CLASSES[2]: [0x80000000, 0, 0x80000000, 0x80000000],
}


class IndependentFractionOracle:
    """A Fraction midpoint oracle independent of the integer production model."""

    @staticmethod
    def bits_to_fraction(bits: int) -> Fraction:
        sign = -1 if bits & 0x80000000 else 1
        exponent = (bits >> 23) & 0xFF
        fraction = bits & 0x7FFFFF
        if exponent == 0:
            if fraction:
                raise ValueError("subnormal reference input")
            return Fraction(0)
        mantissa = (1 << 23) | fraction
        power = exponent - 150
        magnitude = Fraction(mantissa, 1)
        return sign * (magnitude * (1 << power) if power >= 0 else magnitude / (1 << -power))

    @staticmethod
    def _floor_power(value: Fraction) -> int:
        if value <= 0:
            raise ValueError("positive value required")
        def power_of_two(exponent: int) -> Fraction:
            return Fraction(1 << exponent, 1) if exponent >= 0 else Fraction(1, 1 << -exponent)

        exponent = value.numerator.bit_length() - value.denominator.bit_length()
        while power_of_two(exponent) > value:
            exponent -= 1
        while power_of_two(exponent + 1) <= value:
            exponent += 1
        return exponent

    @classmethod
    def round_fraction(cls, value: Fraction, zero_sign: int = 0) -> int:
        if value == 0:
            return zero_sign
        sign = 0x80000000 if value < 0 else 0
        magnitude = -value if value < 0 else value
        exponent = cls._floor_power(magnitude)
        if exponent > 127:
            raise ValueError("reference non-normal result")
        if exponent < -126:
            target = magnitude * (1 << 149)
            lower = target.numerator // target.denominator
            remainder = target - lower
            if remainder > Fraction(1, 2) or (remainder == Fraction(1, 2) and lower & 1):
                lower += 1
            if lower == 0:
                return sign
            if lower == 1 << 23:
                # The least normal is the even endpoint of the boundary
                # between the largest subnormal and the least normal.
                return sign | (1 << 23)
            raise ValueError("reference nonzero subnormal result")
        scale = 23 - exponent
        target = magnitude * (1 << scale) if scale >= 0 else magnitude / (1 << -scale)
        lower = target.numerator // target.denominator
        remainder = target - lower
        if remainder > Fraction(1, 2) or (remainder == Fraction(1, 2) and lower & 1):
            lower += 1
        if lower == 1 << 24:
            lower >>= 1
            exponent += 1
        if exponent < -126 or exponent > 127:
            raise ValueError("reference overflow")
        return sign | ((exponent + 127) << 23) | (lower - (1 << 23))

    @classmethod
    def add(cls, left: int, right: int, subtract: bool = False) -> int:
        left_value = cls.bits_to_fraction(left)
        right_value = cls.bits_to_fraction(right)
        if subtract:
            right_value = -right_value
        result = left_value + right_value
        if result == 0:
            left_negative = bool(left & 0x80000000)
            right_negative = bool(right & 0x80000000) ^ subtract
            return 0x80000000 if left_negative and right_negative else 0
        return cls.round_fraction(result)

    @classmethod
    def mul(cls, left: int, right: int) -> int:
        result = cls.bits_to_fraction(left) * cls.bits_to_fraction(right)
        zero_sign = (left ^ right) & 0x80000000
        return cls.round_fraction(result, zero_sign=zero_sign)

    @staticmethod
    def xor(left: list[int], right: list[int]) -> list[int]:
        return [a ^ b for a, b in zip(left, right)]

    @staticmethod
    def shuffle(destination: list[int], source: list[int], immediate: int) -> list[int]:
        return [
            destination[immediate & 3],
            destination[(immediate >> 2) & 3],
            source[(immediate >> 4) & 3],
            source[(immediate >> 6) & 3],
        ]

    @classmethod
    def graph(cls, quaternion: list[int]) -> list[int]:
        slot0, slot1, slot2 = (CONSTANTS[name] for name in CLASSES)
        x2 = list(slot0)
        x0 = list(slot1)
        x7 = list(quaternion)
        x1 = list(x7)
        x0a = list(x7)
        x1 = [cls.add(a, b) for a, b in zip(x1, x7)]
        x0a = cls.shuffle(x0a, x7, 0x41)
        x4 = list(x7)
        x7 = cls.shuffle(x7, x7, 0xFE)
        x4[0] = cls.mul(x4[0], x1[0])
        x6 = cls.shuffle(x1, x1, 0xA5)
        x1 = cls.shuffle(x1, x1, 0x1A)
        x7 = [cls.mul(a, b) for a, b in zip(x1, x7)]
        x6 = [cls.mul(a, b) for a, b in zip(x0a, x6)]
        x7 = cls.xor(x7, slot2)
        x7[0] = cls.add(x7[0], x0[0])
        x3 = list(x6)
        x5 = list(x0)
        x5[0] = cls.add(x5[0], x4[0], subtract=True)
        x3 = cls.xor(x3, x2)
        x1 = list(x7)
        x7 = cls.xor(x7, x2)
        x1 = [cls.add(a, b, subtract=True) for a, b in zip(x1, x3)]
        x3[0] = x4[0]
        x7 = [cls.add(a, b, subtract=True) for a, b in zip(x7, x3)]
        x5[0] = cls.add(x5[0], x6[0], subtract=True)
        first = list(x1)
        x7 = cls.shuffle(x7, x7, 0xB1)
        x1 = [x7[2], x7[3], x1[2], x1[3]]
        x1 = cls.shuffle(x1, x5, 0x8D)
        return first + x7 + x1


class SetRotationNumericDomainTests(unittest.TestCase):
    @staticmethod
    def _copy_artifacts(tools: pathlib.Path) -> None:
        for source in (SPEC_PATH, STATIC_PATH, ADMISSION_PATH):
            destination = tools / source.name
            destination.write_bytes(source.read_bytes())
            destination.chmod(0o600)

    def test_certificate_is_deterministic_and_machine_bounded(self) -> None:
        first = NUMERIC.build_certificate()
        second = NUMERIC.build_certificate()
        self.assertEqual(first, second)
        self.assertEqual(first["status"], "numeric-domain-proven")
        self.assertEqual(first["max_abs_envelope"], 17)
        self.assertEqual(first["envelope_ceiling"], 32)
        self.assertEqual(first["helper_instruction_count"], 40)
        self.assertFalse(first["production_integration"])
        self.assertNotIn("captures/private", json.dumps(first))
        self.assertNotIn("address", json.dumps(first).lower())

    def test_certificate_pin_matches_numeric_spec(self) -> None:
        expected = hashlib.sha256(SPEC_PATH.read_bytes()).hexdigest()
        self.assertEqual(NUMERIC.NUMERIC_SPEC_SHA256, expected)

    def test_static_graph_mutation_and_symlink_refuse(self) -> None:
        original_root = NUMERIC.ROOT
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            self._copy_artifacts(tools)
            static = tools / STATIC_PATH.name
            static.write_bytes(STATIC_PATH.read_bytes() + b"\n")
            NUMERIC.ROOT = root
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "static-spec-hash-mismatch"):
                    NUMERIC.build_certificate()
            finally:
                NUMERIC.ROOT = original_root

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            numeric = tools / SPEC_PATH.name
            numeric.symlink_to(SPEC_PATH)
            static = tools / STATIC_PATH.name
            static.write_bytes(STATIC_PATH.read_bytes())
            admission = tools / ADMISSION_PATH.name
            admission.write_bytes(ADMISSION_PATH.read_bytes())
            static.chmod(0o600)
            admission.chmod(0o600)
            NUMERIC.ROOT = root
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "numeric-spec-open-refused"):
                    NUMERIC.build_certificate()
            finally:
                NUMERIC.ROOT = original_root

    def test_changed_order_unknown_instruction_and_bound_role_refuse(self) -> None:
        static_spec = json.loads(STATIC_PATH.read_text())
        numeric_spec = json.loads(SPEC_PATH.read_text())
        static_spec["helper"]["instructions"][8][3] = "$0xfe,%xmm7,%xmm0"
        with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "numeric-helper-order-refused"):
            NUMERIC._validate_graph(static_spec, numeric_spec)
        static_spec = json.loads(STATIC_PATH.read_text())
        static_spec["helper"]["instructions"][8][2] = "unknown"
        with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "numeric-helper-order-refused"):
            NUMERIC._validate_graph(static_spec, numeric_spec)
        numeric_spec["bound_nodes"][0]["bound"] = 3
        with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "numeric-bound-table-refused"):
            NUMERIC._derive_bounds(json.loads(STATIC_PATH.read_text()), numeric_spec)

    def test_input_boundaries_and_bounded_iterable(self) -> None:
        accepted = [0x40000000, 0xC0000000, 0x3F800000, 0xBF800000]
        result = NUMERIC.evaluate_numeric_domain(accepted)
        self.assertEqual(result["status"], "evaluated-diagnostic-numeric-domain")
        for invalid in (
            [0x40000001, 0, 0, 0],
            [0x7F800000, 0, 0, 0],
            [0x7FC00000, 0, 0, 0],
            [1, 0, 0, 0],
            [0x3F800000, 0, 0],
            [0x3F800000, 0, 0, 0, 0],
        ):
            with self.subTest(invalid=invalid):
                with self.assertRaises(NUMERIC.NumericDomainRefusal):
                    NUMERIC.evaluate_numeric_domain(invalid)

        positive_two = NUMERIC.evaluate_numeric_domain([0x40000000, 0, 0, 0])
        negative_two = NUMERIC.evaluate_numeric_domain([0xC0000000, 0, 0, 0])
        self.assertEqual(positive_two["output_words"], tuple(
            IndependentFractionOracle.graph([0x40000000, 0, 0, 0])
        ))
        self.assertEqual(negative_two["output_words"], tuple(
            IndependentFractionOracle.graph([0xC0000000, 0, 0, 0])
        ))

        def endless():
            while True:
                yield 0

        with self.assertRaises(NUMERIC.NumericDomainRefusal):
            NUMERIC.validate_numeric_input(endless())

    def test_zero_and_intermediate_policy(self) -> None:
        for words in (
            [0, 0, 0, 0],
            [0x80000000, 0, 0, 0],
            [0x00800000, 0x00800000, 0x00800000, 0x00800000],
        ):
            with self.subTest(words=words):
                result = NUMERIC.evaluate_numeric_domain(words)
                self.assertEqual(result["status"], "evaluated-diagnostic-numeric-domain")
        with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "arithmetic-intermediate-refused"):
            NUMERIC.evaluate_numeric_domain([0x00800000, 0x1A000000, 0x3F000000, 0x3F000000])

    def test_midpoint_parity_and_carry_are_exact_in_independent_oracle(self) -> None:
        self.assertEqual(IndependentFractionOracle.add(0x3F800000, 0xBF800000), 0)
        one = IndependentFractionOracle.bits_to_fraction(0x3F800000)
        next_word = 0x3F800001
        next_value = IndependentFractionOracle.bits_to_fraction(next_word)
        midpoint = (one + next_value) / 2
        self.assertEqual(IndependentFractionOracle.round_fraction(midpoint), 0x3F800000)
        next_next = 0x3F800002
        midpoint_odd = (next_value + IndependentFractionOracle.bits_to_fraction(next_next)) / 2
        self.assertEqual(IndependentFractionOracle.round_fraction(midpoint_odd), next_next)

    def test_largest_subnormal_to_least_normal_boundary_both_signs(self) -> None:
        least_normal = Fraction(1, 1 << 126)
        largest_subnormal = Fraction((1 << 23) - 1, 1 << 149)
        midpoint = (largest_subnormal + least_normal) / 2
        below = midpoint - Fraction(1, 1 << 151)
        above = midpoint + Fraction(1, 1 << 151)
        for sign, sign_bits in ((1, 0), (-1, 0x80000000)):
            with self.subTest(sign=sign):
                with self.assertRaises(ValueError):
                    IndependentFractionOracle.round_fraction(sign * below)
                self.assertEqual(
                    IndependentFractionOracle.round_fraction(sign * midpoint),
                    sign_bits | 0x00800000,
                )
                self.assertEqual(
                    IndependentFractionOracle.round_fraction(sign * above),
                    sign_bits | 0x00800000,
                )
                self.assertEqual(
                    IndependentFractionOracle.round_fraction(sign * Fraction(1, 1 << 151)),
                    sign_bits,
                )

    def test_signed_zero_output_words_match_fraction_oracle(self) -> None:
        cases = (
            [0, 0, 0, 0],
            [0x80000000, 0, 0, 0],
            [0, 0x80000000, 0, 0],
            [0x80000000, 0x80000000, 0, 0],
        )
        for words in cases:
            with self.subTest(words=words):
                expected = tuple(IndependentFractionOracle.graph(words))
                actual = NUMERIC.evaluate_numeric_domain(words)["output_words"]
                self.assertEqual(actual, expected)

    def test_seeded_normal_inputs_are_deterministic_or_refuse_stably(self) -> None:
        rng = random.Random(0x5E7D0A)
        for index in range(32):
            words = [
                (rng.randrange(2) << 31) | (rng.randrange(1, 127) << 23) | rng.randrange(1 << 23)
                for _ in range(4)
            ]
            with self.subTest(index=index):
                try:
                    first = NUMERIC.evaluate_numeric_domain(words)
                    second = NUMERIC.evaluate_numeric_domain(words)
                    self.assertEqual(first, second)
                    try:
                        expected = IndependentFractionOracle.graph(words)
                    except ValueError:
                        self.fail("numeric seam accepted an oracle-refused intermediate")
                    self.assertEqual(first["output_words"], tuple(expected))
                except NUMERIC.NumericDomainRefusal as first_error:
                    with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, str(first_error)):
                        NUMERIC.evaluate_numeric_domain(words)

    def test_fraction_oracle_matches_public_numeric_seam(self) -> None:
        corpus = [
            [0x3F000000, 0x3E800000, 0x3E000000, 0x3D800000],
            [0xBF000000, 0x3E800000, 0xBE000000, 0x3D800000],
            [0x3F7FFFFF, 0xBF7FFFFF, 0x3F000000, 0xBE800000],
        ]
        for words in corpus:
            with self.subTest(words=words):
                expected = IndependentFractionOracle.graph(words)
                actual = NUMERIC.evaluate_numeric_domain(words)["output_words"]
                self.assertEqual(tuple(expected), actual)

    def test_source_mode_and_duplicate_artifact_refuse(self) -> None:
        original_root = NUMERIC.ROOT
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            self._copy_artifacts(tools)
            numeric = tools / SPEC_PATH.name
            static = tools / STATIC_PATH.name
            numeric.chmod(0o666)
            static.chmod(0o600)
            NUMERIC.ROOT = root
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "numeric-spec-file-refused"):
                    NUMERIC.build_certificate()
            finally:
                NUMERIC.ROOT = original_root

        duplicate = b'{"schema":1,"schema":1}'
        with self.assertRaises(NUMERIC.DuplicateKeyError):
            json.loads(duplicate, object_pairs_hook=NUMERIC._pairs_without_duplicates)

    def test_admission_source_loader_symlink_mode_oversize_and_replacement_refuse(self) -> None:
        original_root = NUMERIC.ROOT
        original_read = NUMERIC.os.read

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            self._copy_artifacts(tools)
            source = tools / ADMISSION_PATH.name
            source.unlink()
            source.symlink_to(ADMISSION_PATH)
            NUMERIC.ROOT = root
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "admission-source-open-refused"):
                    NUMERIC._read_authenticated_file(
                        ADMISSION_PATH.name, NUMERIC.ADMISSION_SOURCE_SHA256, "admission-source"
                    )
            finally:
                NUMERIC.ROOT = original_root

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            self._copy_artifacts(tools)
            source = tools / ADMISSION_PATH.name
            source.chmod(0o666)
            NUMERIC.ROOT = root
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "admission-source-file-refused"):
                    NUMERIC._read_authenticated_file(
                        ADMISSION_PATH.name, NUMERIC.ADMISSION_SOURCE_SHA256, "admission-source"
                    )
            finally:
                NUMERIC.ROOT = original_root

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            self._copy_artifacts(tools)
            source = tools / ADMISSION_PATH.name
            source.write_bytes(b"x" * (NUMERIC.MAX_ARTIFACT_BYTES + 1))
            source.chmod(0o600)
            NUMERIC.ROOT = root
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "admission-source-size-refused"):
                    NUMERIC._read_authenticated_file(
                        ADMISSION_PATH.name, NUMERIC.ADMISSION_SOURCE_SHA256, "admission-source"
                    )
            finally:
                NUMERIC.ROOT = original_root

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            tools = root / "tools"
            tools.mkdir()
            self._copy_artifacts(tools)
            source = tools / ADMISSION_PATH.name
            replacement = tools / "admission-replacement.py"
            replacement.write_bytes(source.read_bytes())
            replacement.chmod(0o600)
            NUMERIC.ROOT = root
            replaced = False

            def replacing_read(fd: int, size: int) -> bytes:
                nonlocal replaced
                payload = original_read(fd, size)
                if payload and not replaced:
                    os.replace(replacement, source)
                    replaced = True
                return payload

            NUMERIC.os.read = replacing_read
            try:
                with self.assertRaisesRegex(NUMERIC.NumericDomainRefusal, "admission-source-entry-changed"):
                    NUMERIC._read_authenticated_file(
                        ADMISSION_PATH.name, NUMERIC.ADMISSION_SOURCE_SHA256, "admission-source"
                    )
            finally:
                NUMERIC.os.read = original_read
                NUMERIC.ROOT = original_root


if __name__ == "__main__":
    unittest.main()
