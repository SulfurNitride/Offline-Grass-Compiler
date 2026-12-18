from __future__ import annotations

import importlib.util
import json
import os
import pathlib
import random
import struct
import sys
import tempfile
import unittest
from fractions import Fraction


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOL_PATH = ROOT / "tools" / "admit_set_rotation_semantics.py"
SPEC_PATH = ROOT / "tools" / "set_rotation_static_ir_spec.json"
PRIVATE_ADAPTER_WINDOW = ROOT / "captures" / "private" / "20260823-motion-target-private-window2" / "GrassOracle.log"
CURRENT_PLUGIN_SHA256 = "8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0"
CURRENT_SCHEMA22_ROOTS = tuple(
    ROOT / "captures" / "private" / f"20260826-collision-pine04-schema22-phaseb-0{index}"
    for index in (1, 2, 3)
)
CURRENT_SCHEMA22_CONTROL = ROOT / "captures" / "private" / "20260826-collision-pine05-schema22-control-01"


def _current_schema22_set_is_available() -> bool:
    roots = (*CURRENT_SCHEMA22_ROOTS, CURRENT_SCHEMA22_CONTROL)
    expected_lines = {
        f"{CURRENT_PLUGIN_SHA256}  GrassOracle.dll.source",
        f"{CURRENT_PLUGIN_SHA256}  GrassOracle.dll.overlay",
    }
    try:
        return all(
            root.joinpath("SHA256SUMS").is_file()
            and expected_lines.issubset(root.joinpath("SHA256SUMS").read_text(encoding="ascii").splitlines())
            for root in roots
        )
    except (OSError, UnicodeError):
        return False


CURRENT_SCHEMA22_SET_AVAILABLE = _current_schema22_set_is_available()


def load_module(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


ADMISSION = load_module(TOOL_PATH, "set_rotation_semantic_admission")
EVALUATOR = load_module(ROOT / "tools" / "set_rotation_internal_evaluator.py", "set_rotation_internal_evaluator_admission_test")


CLASSES = (
    "sign-mask-vector-low-zero-high-sign",
    "scalar-one-vector",
    "sign-mask-vector-middle-zero",
)


class SetRotationSemanticAdmissionTests(unittest.TestCase):
    @staticmethod
    def _ref_bits_fraction(bits: int) -> Fraction:
        sign = -1 if bits >> 31 else 1
        exponent = (bits >> 23) & 0xFF
        fraction = bits & 0x7FFFFF
        if exponent == 0:
            mantissa = fraction
            power = -149
        else:
            mantissa = (1 << 23) | fraction
            power = exponent - 150
        value = Fraction(sign * mantissa, 1)
        return value * (2 ** power if power >= 0 else Fraction(1, 2 ** -power))

    @staticmethod
    def _ref_power_of_two(exponent: int) -> Fraction:
        return Fraction(1 << exponent, 1) if exponent >= 0 else Fraction(1, 1 << -exponent)

    @classmethod
    def _ref_floor_power(cls, value: Fraction) -> int:
        """Bracket a positive rational between adjacent powers of two."""

        if value <= 0:
            raise ValueError("positive finite reference required")
        exponent = value.numerator.bit_length() - value.denominator.bit_length()
        while cls._ref_power_of_two(exponent) > value:
            exponent -= 1
        while cls._ref_power_of_two(exponent + 1) <= value:
            exponent += 1
        return exponent

    @classmethod
    def _ref_normal_word_fraction(cls, bits: int) -> tuple[int, Fraction]:
        if not isinstance(bits, int) or not 0 <= bits <= 0xFFFFFFFF:
            raise ValueError("binary32 word refused")
        sign = -1 if bits & 0x80000000 else 1
        exponent = (bits >> 23) & 0xFF
        fraction = bits & 0x7FFFFF
        if exponent == 0xFF or exponent == 0 and fraction:
            raise ValueError("non-normal binary32 word refused")
        if exponent == 0:
            return sign, Fraction(0)
        mantissa = (1 << 23) | fraction
        return sign, Fraction(mantissa) * cls._ref_power_of_two(exponent - 150)

    @classmethod
    def _ref_pack_positive(cls, value: Fraction) -> int:
        """Select a normal binary32 by exact adjacent-midpoint comparison."""

        exponent = cls._ref_floor_power(value)
        if exponent < -126 or exponent > 127:
            raise OverflowError
        target = value * cls._ref_power_of_two(23 - exponent)
        lower = 1 << 23
        upper = 1 << 24
        while upper - lower > 1:
            candidate = (lower + upper) // 2
            if Fraction(candidate) <= target:
                lower = candidate
            else:
                upper = candidate
        midpoint = Fraction(2 * lower + 1, 2)
        if target > midpoint or (target == midpoint and lower & 1):
            lower += 1
        if lower == 1 << 24:
            lower >>= 1
            exponent += 1
        if exponent < -126 or exponent > 127:
            raise OverflowError
        return ((exponent + 127) << 23) | (lower - (1 << 23))

    @classmethod
    def _ref_sqrt_fraction(cls, value: Fraction) -> int:
        """Round sqrt(value) using an exact squared-midpoint predicate."""

        if value < 0:
            raise ValueError("sqrt-negative")
        if value == 0:
            return 0
        value_exponent = cls._ref_floor_power(value)
        exponent = value_exponent // 2
        while cls._ref_power_of_two(2 * exponent) > value:
            exponent -= 1
        while cls._ref_power_of_two(2 * (exponent + 1)) <= value:
            exponent += 1
        if exponent < -126 or exponent > 127:
            raise OverflowError
        # target is (sqrt(value) / 2**exponent)^2 * 2**46.
        target = value * cls._ref_power_of_two(46 - 2 * exponent)
        lower = 1 << 23
        upper = 1 << 24
        while upper - lower > 1:
            candidate = (lower + upper) // 2
            if Fraction(candidate * candidate) <= target:
                lower = candidate
            else:
                upper = candidate
        # Compare target to (lower + 1/2)^2 without taking a floating sqrt.
        four_target = target * 4
        midpoint_square = (2 * lower + 1) ** 2
        if four_target > midpoint_square or (
            four_target == midpoint_square and lower & 1
        ):
            lower += 1
        if lower == 1 << 24:
            lower >>= 1
            exponent += 1
        if exponent < -126 or exponent > 127:
            raise OverflowError
        return ((exponent + 127) << 23) | (lower - (1 << 23))

    @classmethod
    def _ref_div32(cls, numerator: int, denominator: int) -> int:
        sign_numerator, numerator_value = cls._ref_normal_word_fraction(numerator)
        sign_denominator, denominator_value = cls._ref_normal_word_fraction(denominator)
        if denominator_value == 0:
            raise ZeroDivisionError
        if numerator_value == 0:
            return 0x80000000 if sign_numerator != sign_denominator else 0
        result = cls._ref_pack_positive(numerator_value / denominator_value)
        return result | (0x80000000 if sign_numerator != sign_denominator else 0)

    @classmethod
    def _ref_sqrt32(cls, bits: int) -> int:
        sign, value = cls._ref_normal_word_fraction(bits)
        if sign < 0 and value:
            raise ValueError
        return cls._ref_sqrt_fraction(value)

    @staticmethod
    def _normal_word(rng: random.Random) -> int:
        exponent = rng.randrange(1, 255)
        fraction = rng.randrange(0, 1 << 23)
        sign = rng.randrange(2) << 31
        return sign | (exponent << 23) | fraction

    @staticmethod
    def _constant_words() -> list[int]:
        return [
            0,
            0x80000000,
            0x80000000,
            0x80000000,
            0x3F800000,
            0,
            0,
            0,
            0x80000000,
            0,
            0x80000000,
            0x80000000,
        ]

    def test_public_constant_patterns_are_closed_and_deterministic(self) -> None:
        words = self._constant_words()
        records = [{"native_rigid_motion_set_rotation_constant_operand_bits": words} for _ in range(3)]
        first = ADMISSION.classify_constants(records)
        second = ADMISSION.classify_constants(records)
        self.assertEqual(first, second)
        self.assertEqual(first[0], CLASSES)
        altered = list(words)
        altered[-1] = 0x3F800000
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.classify_constants(
                [
                    {"native_rigid_motion_set_rotation_constant_operand_bits": altered},
                    *records[1:],
                ]
            )

    def test_every_nominal_zero_lane_requires_exact_positive_zero(self) -> None:
        words = self._constant_words()
        records = [{"native_rigid_motion_set_rotation_constant_operand_bits": words} for _ in range(3)]
        for index in (0, 5, 6, 7, 9):
            altered = list(words)
            altered[index] = 0x80000000
            with self.subTest(index=index):
                with self.assertRaises(ADMISSION.AdmissionError):
                    ADMISSION.classify_constants(
                        [{"native_rigid_motion_set_rotation_constant_operand_bits": altered}, *records[1:]]
                    )
        canonical = ADMISSION._xor_vector([0, 0, 0, 0], [0, 0, 0, 0])
        signed_zero = ADMISSION._xor_vector([0x80000000, 0, 0, 0], [0, 0, 0, 0])
        self.assertNotEqual(canonical, signed_zero)

    def test_structured_operation_trace_binds_lane_and_store_contract(self) -> None:
        spec = json.loads(SPEC_PATH.read_text(encoding="ascii"))
        trace = ADMISSION.validate_operation_trace(spec)
        self.assertEqual(trace["shufps_immediates"], [0x41, 0xFE, 0xA5, 0x1A, 0xB1, 0x8D])
        self.assertEqual(trace["movhlps"], "source-xmm7-high-to-destination-xmm1-low")
        self.assertEqual(trace["scalar_lane_preservation"], "upper-lanes-preserved")
        self.assertEqual(trace["output_stores"], ["xmm1@0", "xmm7@16", "xmm1@32"])
        altered = json.loads(json.dumps(spec))
        for item in altered["helper"]["instructions"]:
            if item[0] == 127:
                item[3] = "%xmm1,%xmm7"
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.validate_operation_trace(altered)

    def test_synthetic_one_bit_model_mismatch_is_reported(self) -> None:
        inputs = [0x3F800000, 0, 0, 0] * 13
        expected = ADMISSION.evaluate_candidate(inputs[:4], CLASSES) * 13
        record = {
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": inputs,
            "native_rigid_motion_set_rotation_experiment_output_matrix_bits": expected,
        }
        self.assertEqual(ADMISSION.compare_model_records([record], CLASSES)["model_lane_matches"], 156)
        altered = dict(record)
        altered_output = list(expected)
        altered_output[0] ^= 1
        altered["native_rigid_motion_set_rotation_experiment_output_matrix_bits"] = altered_output
        result = ADMISSION.compare_model_records([altered], CLASSES)
        self.assertEqual(result["model_lane_matches"], 155)
        self.assertFalse(result["model_agreement"])

    def test_mxcsr_requires_stable_supported_rounding_classification(self) -> None:
        record = {
            name: [0x1FBF, 0x1FBF]
            for name in (
                "native_rigid_motion_set_rotation_mxcsr_boundary_pre",
                "native_rigid_motion_set_rotation_mxcsr_boundary_post",
                "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre",
                "native_rigid_motion_set_rotation_mxcsr_identity_reset_post",
                "native_rigid_motion_set_rotation_mxcsr_sample_pre",
                "native_rigid_motion_set_rotation_mxcsr_sample_post",
            )
        }
        classification, digest = ADMISSION.classify_mxcsr([record, record.copy(), record.copy()])
        self.assertEqual(classification[:3], ("nearest", "ftz-off", "daz-off"))
        self.assertEqual(len(digest), 64)
        changed = dict(record)
        changed["native_rigid_motion_set_rotation_mxcsr_sample_post"] = [0x3FBF, 0x3FBF]
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.classify_mxcsr([record, changed, record])
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION._mxcsr_classification(0x10000)

    def test_mxcsr_bit_layout_treats_bit7_as_exception_mask(self) -> None:
        self.assertEqual(ADMISSION._mxcsr_classification(0x80)[4], "exception-mask-partial")
        self.assertEqual(ADMISSION._mxcsr_classification(0x1F80)[4], "exception-mask-all")
        self.assertEqual(ADMISSION._mxcsr_classification(0x8000)[1], "ftz-on")
        self.assertEqual(ADMISSION._mxcsr_classification(0x40)[2], "daz-on")
        self.assertEqual(ADMISSION._mxcsr_classification(0x3F)[3], "exception-status-sticky")
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION._mxcsr_classification(0x10000)

    def test_exact_binary32_sqrt_and_division_reference_boundaries(self) -> None:
        midpoint_even = (self._ref_bits_fraction(0x3F800000) + self._ref_bits_fraction(0x3F800001)) / 2
        midpoint_odd = (self._ref_bits_fraction(0x3F800001) + self._ref_bits_fraction(0x3F800002)) / 2
        self.assertEqual(self._ref_pack_positive(midpoint_even), 0x3F800000)
        self.assertEqual(self._ref_pack_positive(midpoint_odd), 0x3F800002)
        carry_boundary = Fraction(2) - self._ref_power_of_two(-24)
        self.assertEqual(self._ref_pack_positive(carry_boundary), 0x40000000)
        sqrt_even_root = Fraction(1) + self._ref_power_of_two(-24)
        sqrt_odd_root = Fraction(1) + Fraction(3, 1 << 24)
        self.assertEqual(self._ref_sqrt_fraction(sqrt_even_root * sqrt_even_root), 0x3F800000)
        self.assertEqual(self._ref_sqrt_fraction(sqrt_odd_root * sqrt_odd_root), 0x3F800002)
        self.assertEqual(
            ADMISSION._round_fraction_binary32(midpoint_even.numerator, midpoint_even.denominator, 1),
            0x3F800000,
        )
        self.assertEqual(
            ADMISSION._round_fraction_binary32(midpoint_odd.numerator, midpoint_odd.denominator, 1),
            0x3F800002,
        )
        for bits in (0x3F800000, 0x3F800001, 0x3F800002, 0x00800000, 0x7F7FFFFF):
            with self.subTest(operation="sqrt", bits=hex(bits)):
                try:
                    expected = self._ref_sqrt32(bits)
                except OverflowError:
                    with self.assertRaises(ADMISSION.ModelRefusal):
                        ADMISSION._sqrt32(bits)
                else:
                    self.assertEqual(ADMISSION._sqrt32(bits), expected)
        for numerator, denominator in ((0x3F800001, 0x3F800000), (0x3F800002, 0x3F800001),
                                       (0x00800000, 0x3F800000), (0x7F7FFFFF, 0x3F800000)):
            with self.subTest(operation="div", numerator=hex(numerator), denominator=hex(denominator)):
                self.assertEqual(ADMISSION._div32(numerator, denominator), self._ref_div32(numerator, denominator))
        self.assertEqual(ADMISSION._sqrt32(0x80000000), 0)
        self.assertEqual(ADMISSION._div32(0x80000000, 0x3F800000), 0x80000000)
        with self.assertRaises(ADMISSION.ModelRefusal):
            ADMISSION._sqrt32(0x00000001)
        with self.assertRaises(ADMISSION.ModelRefusal):
            ADMISSION._div32(0x00000001, 0x3F800000)
        with self.assertRaises(ADMISSION.ModelRefusal):
            ADMISSION._div32(0x3F800000, 0)

    def test_random_normal_finite_sqrt_division_differential(self) -> None:
        rng = random.Random(0x5E7A2A11)
        for index in range(256):
            numerator = self._normal_word(rng)
            denominator = self._normal_word(rng)
            with self.subTest(index=index, operation="sqrt"):
                try:
                    expected_sqrt = self._ref_sqrt32(numerator)
                except ValueError:
                    with self.assertRaises(ADMISSION.ModelRefusal):
                        ADMISSION._sqrt32(numerator)
                except OverflowError:
                    with self.assertRaises(ADMISSION.ModelRefusal):
                        ADMISSION._sqrt32(numerator)
                else:
                    self.assertEqual(ADMISSION._sqrt32(numerator), expected_sqrt)
            with self.subTest(index=index, operation="div"):
                try:
                    expected_div = self._ref_div32(numerator, denominator)
                except (OverflowError, ZeroDivisionError):
                    with self.assertRaises(ADMISSION.ModelRefusal):
                        ADMISSION._div32(numerator, denominator)
                else:
                    self.assertEqual(ADMISSION._div32(numerator, denominator), expected_div)

    def test_clean_room_candidate_is_bit_oriented_and_bounded(self) -> None:
        result = ADMISSION.evaluate_candidate([0x3F800000, 0, 0, 0], CLASSES)
        self.assertEqual(len(result), 12)
        self.assertTrue(all(isinstance(item, int) and 0 <= item <= 0xFFFFFFFF for item in result))
        with self.assertRaises(ADMISSION.ModelRefusal):
            ADMISSION.evaluate_candidate([0x00000001, 0, 0, 0], CLASSES)
        with self.assertRaises(ADMISSION.ModelRefusal):
            ADMISSION.evaluate_candidate([0x7F800000, 0, 0, 0], CLASSES)
        normalized = ADMISSION._normalize_first_quaternion(
            [0x3F123456, 0x3E9ABCDE, 0xBE765432, 0x3DABCDEF]
        )
        self.assertEqual(len(normalized), 4)
        self.assertTrue(all(isinstance(item, int) for item in normalized))
        with self.assertRaises(ADMISSION.ModelRefusal):
            ADMISSION._normalize_first_quaternion([0, 0, 0, 0])

    def test_source_boundary_rejects_noncanonical_path(self) -> None:
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION._read_source(ROOT / "tools" / "../tools" / "validate_collision_evidence_set.py", ADMISSION.CORPUS_SHA256, "test")
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION._read_source(ROOT / "tools" / "validate_collision_evidence_set.py", "0" * 64, "test")

    def test_entrypoint_rejects_symlinked_capture_root(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            target = root / "target"
            target.mkdir()
            link = root / "link"
            link.symlink_to(target, target_is_directory=True)
            with self.assertRaises(ADMISSION.AdmissionError):
                ADMISSION.admit_set([str(link), str(target), str(target)], str(target))

    def test_cli_rejects_wrong_role_count_without_private_access(self) -> None:
        command = [
            sys.executable,
            str(TOOL_PATH),
            "--pine04",
            str(ROOT / "does-not-exist"),
            "--pine05",
            str(ROOT / "also-does-not-exist"),
        ]
        import subprocess

        completed = subprocess.run(command, capture_output=True, text=True, check=False)
        self.assertNotEqual(completed.returncode, 0)
        self.assertNotIn("captures/private", completed.stderr)

    def test_diagnostic_tool_has_no_production_linkage(self) -> None:
        source = TOOL_PATH.read_text(encoding="utf-8")
        for forbidden in ("NativeCapsulePlacement", "CollisionProvider", "subprocess", "ctypes"):
            self.assertNotIn(forbidden, source)

    def test_local_caller_provenance_is_structured_and_external_boundary_refused(self) -> None:
        spec = json.loads(SPEC_PATH.read_text(encoding="ascii"))
        proof = ADMISSION.validate_caller_provenance(spec)
        self.assertEqual(proof["status"], "path-local-closed")
        self.assertEqual(proof["entry_input_register"], "RDX")
        self.assertEqual(proof["entry_input_provenance"], "caller-supplied-rdx-adapter-origin-unproven")
        self.assertNotIn("controlled", json.dumps(proof, sort_keys=True).lower())
        self.assertEqual(proof["workspace_alias_bindings"], ["RCX=R8", "RDI=R8"])
        self.assertEqual(proof["helper_destination"], "RCX=R8=caller-local-workspace")
        self.assertEqual(proof["helper_store_offsets"], [0, 16, 32])
        self.assertFalse(proof["post_call_helper_store_overwrite"])
        self.assertEqual(proof["external_capture_output_attribution"], "unproven")
        altered = json.loads(json.dumps(spec))
        for item in altered["caller"]["instructions"]:
            if item[0] == 24:
                item[3] = "%r9,%rcx"
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.validate_caller_provenance(altered)
        altered = json.loads(json.dumps(spec))
        for item in altered["caller"]["instructions"]:
            if item[0] == 30:
                item[3] = "%r9,%rdi"
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.validate_caller_provenance(altered)
        altered = json.loads(json.dumps(spec))
        for item in altered["caller"]["instructions"]:
            if item[0] == 113:
                item[3] = "%xmm2,(%rdi)"
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.validate_caller_provenance(altered)

    def test_unproven_adapter_entry_cannot_open_external_ownership_gate(self) -> None:
        spec = json.loads(SPEC_PATH.read_text(encoding="ascii"))
        proof = ADMISSION.validate_caller_provenance(spec)
        self.assertEqual(proof["adapter_entry_provenance"], "unproven-by-authenticated-ir")
        self.assertIn("adapter-entry-provenance-unproven", proof["refusal_reasons"])
        self.assertEqual(proof["external_capture_output_attribution"], "unproven")
        altered = json.loads(json.dumps(spec))
        altered["data_flow"]["caller"]["input_role"] = "controlled-experiment-quaternion"
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.validate_caller_provenance(altered)

    @staticmethod
    def _candidate_records() -> list[dict[str, object]]:
        quaternions = [
            [0x3F123456, 0x3E9ABCDE, 0xBE765432, 0x3DABCDEF],
            [0x3F4ABCDE, 0x3E812345, 0xBF012345, 0x3E654321],
            [0xBF345678, 0x3F234567, 0x3E923456, 0xBE123456],
            [0x3E876543, 0xBF112233, 0x3F0ABCDE, 0xBE89ABCD],
        ]
        inputs = (quaternions * 4) + quaternions[:1]
        records = []
        for rotation in range(3):
            ordered = inputs[rotation:] + inputs[:rotation]
            flat_inputs = [word for quaternion in ordered[:13] for word in quaternion]
            flat_outputs = [
                word
                for quaternion in ordered[:13]
                for word in ADMISSION.evaluate_candidate(quaternion, CLASSES)
            ]
            records.append({
                "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": flat_inputs,
                "native_rigid_motion_set_rotation_experiment_output_matrix_bits": flat_outputs,
            })
        return records

    def test_competing_candidates_are_closed_and_corpus_discriminating(self) -> None:
        records = self._candidate_records()
        report = ADMISSION.compare_competing_candidates(records, CLASSES)
        self.assertEqual(report["required_candidate_count"], len(ADMISSION.REQUIRED_CANDIDATES))
        self.assertTrue(report["unique"])
        self.assertEqual(report["unsupported_candidates"], [])
        entries = {entry["name"]: entry for entry in report["candidates"]}
        self.assertEqual(entries["canonical-helper-graph"]["status"], "canonical-match")
        for name in (
            "transpose-layout",
            "normalize-first",
            "normalize-first-transposed",
            "alternate-lane-association",
            "alternate-constant-slot-association",
            "alternate-arithmetic-tree",
            "movhlps-destination-high",
            "shufps-source-destination-reversed",
            "canonical-sign-mask-variant",
        ):
            self.assertEqual(entries[name]["status"], "stable-mismatch")
            self.assertTrue(all(item > 0 for item in entries[name]["per_run_mismatch_lanes"]))
        self.assertEqual(report, ADMISSION.compare_competing_candidates(records, CLASSES))
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.compare_competing_candidates(records[:2], CLASSES)
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.compare_competing_candidates(
                records, CLASSES, candidate_names=ADMISSION.REQUIRED_CANDIDATES[:-1]
            )

    def test_candidate_ambiguity_on_undiscriminating_public_corpus_refuses(self) -> None:
        quaternion = [0x3F800000, 0, 0, 0]
        inputs = quaternion * 13
        outputs = ADMISSION.evaluate_candidate(quaternion, CLASSES) * 13
        record = {
            "native_rigid_motion_set_rotation_experiment_input_quaternion_bits": inputs,
            "native_rigid_motion_set_rotation_experiment_output_matrix_bits": outputs,
        }
        report = ADMISSION.compare_competing_candidates([record, record, record], CLASSES)
        entries = {entry["name"]: entry for entry in report["candidates"]}
        self.assertFalse(report["unique"])
        self.assertIn(entries["transpose-layout"]["status"], {"ambiguous", "stable-mismatch"})
        self.assertIn(entries["movhlps-destination-high"]["status"], {"ambiguous", "stable-mismatch"})

    def test_evaluator_cannot_be_forged_by_admissible_flag(self) -> None:
        words = [0x3F800000, 0, 0, 0]
        with self.assertRaises(EVALUATOR.EvaluationRefusal):
            EVALUATOR.evaluate_internal({"evaluator_admissible": True}, words)

    def test_admission_cli_help_requires_authenticated_adapter_evidence(self) -> None:
        import subprocess

        completed = subprocess.run(
            [sys.executable, str(TOOL_PATH), "--help"],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(completed.returncode, 0)
        self.assertIn("authenticated historical adapter evidence required", completed.stdout)
        self.assertNotIn("optional ignored", completed.stdout)

    @staticmethod
    def _authenticated_admission_fixture(directory: pathlib.Path) -> pathlib.Path:
        tools = directory / "tools"
        tools.mkdir()
        source = ROOT / "tools" / "admit_set_rotation_semantics.py"
        destination = tools / source.name
        destination.write_bytes(source.read_bytes())
        destination.chmod(0o600)
        return destination

    def test_evaluator_admission_source_hash_mutation_and_mode_refuse(self) -> None:
        original_root = EVALUATOR.ROOT
        original_hash = EVALUATOR.ADMISSION_SOURCE_SHA256
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = self._authenticated_admission_fixture(root)
            source.write_bytes(source.read_bytes() + b"\n# controlled mutation\n")
            EVALUATOR.ROOT = root
            try:
                with self.assertRaisesRegex(EVALUATOR.EvaluationRefusal, "admission-source-hash-mismatch"):
                    EVALUATOR._read_authenticated_admission()
            finally:
                EVALUATOR.ROOT = original_root
                EVALUATOR.ADMISSION_SOURCE_SHA256 = original_hash

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = self._authenticated_admission_fixture(root)
            source.chmod(0o666)
            EVALUATOR.ROOT = root
            try:
                with self.assertRaisesRegex(EVALUATOR.EvaluationRefusal, "admission-source-file-refused"):
                    EVALUATOR._read_authenticated_admission()
            finally:
                EVALUATOR.ROOT = original_root
                EVALUATOR.ADMISSION_SOURCE_SHA256 = original_hash

    def test_evaluator_admission_source_symlink_and_entry_replacement_refuse(self) -> None:
        original_root = EVALUATOR.ROOT
        original_read = EVALUATOR.os.read
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = self._authenticated_admission_fixture(root)
            source.unlink()
            source.symlink_to(ROOT / "tools" / "admit_set_rotation_semantics.py")
            EVALUATOR.ROOT = root
            try:
                with self.assertRaisesRegex(EVALUATOR.EvaluationRefusal, "admission-source-open-refused"):
                    EVALUATOR._read_authenticated_admission()
            finally:
                EVALUATOR.ROOT = original_root

        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = self._authenticated_admission_fixture(root)
            replacement = root / "tools" / "replacement.py"
            replacement.write_bytes(source.read_bytes())
            replacement.chmod(0o600)
            EVALUATOR.ROOT = root
            replaced = False

            def replacing_read(fd: int, size: int) -> bytes:
                nonlocal replaced
                payload = original_read(fd, size)
                if payload and not replaced:
                    os.replace(replacement, source)
                    replaced = True
                return payload

            EVALUATOR.os.read = replacing_read
            try:
                with self.assertRaisesRegex(EVALUATOR.EvaluationRefusal, "admission-source-entry-changed"):
                    EVALUATOR._read_authenticated_admission()
            finally:
                EVALUATOR.os.read = original_read
                EVALUATOR.ROOT = original_root

    def test_schema22_range_proof_is_exact_and_address_free(self) -> None:
        normalized = dict(ADMISSION.RANGE_EXPECTED)
        digest = ADMISSION._range_evidence([normalized, dict(normalized), dict(normalized)])
        self.assertEqual(len(digest), 64)
        for field, value in ADMISSION.RANGE_EXPECTED.items():
            altered = dict(normalized)
            altered[field] = value + 1 if isinstance(value, int) else "wrong"
            with self.subTest(field=field):
                with self.assertRaises(ADMISSION.AdmissionError):
                    ADMISSION._range_evidence([altered, dict(normalized), dict(normalized)])
        self.assertNotIn("address", json.dumps(normalized, sort_keys=True).lower())

    @unittest.skipUnless(
        PRIVATE_ADAPTER_WINDOW.is_file() and CURRENT_SCHEMA22_SET_AVAILABLE,
        "accepted current-plugin schema-22 evidence is unavailable (historical set is stale after rebuild)",
    )
    def test_schema22_exact_four_admission_is_corpus_bounded(self) -> None:
        roots = [
            str(ROOT / "captures" / "private" / f"20260826-collision-pine04-schema22-phaseb-0{index}")
            for index in (1, 2, 3)
        ]
        control = str(ROOT / "captures" / "private" / "20260826-collision-pine05-schema22-control-01")
        result = ADMISSION.admit_set(roots, control, str(PRIVATE_ADAPTER_WINDOW))
        self.assertEqual(result["status"], "semantic-admission-corpus-bounded")
        self.assertTrue(result["evaluator_admissible"])
        self.assertEqual(result["scope"], "schema22-exact-13-corpus-only")
        self.assertEqual(result["capture_schema"], 22)
        self.assertEqual((result["model_lane_matches"], result["model_lane_total"]), (468, 468))
        self.assertEqual(result["range_evidence"], "schema22-exact-13-source16-destination48-pre13-post13-zero-rejects")
        self.assertEqual(result["source_destination_nonalias"], "observed-schema22-range-proof-joined-to-adapter-layout")
        self.assertEqual(result["refusal_reason"], "none")
        self.assertTrue(result["pine05_absence_verified"])

    @unittest.skipUnless(
        PRIVATE_ADAPTER_WINDOW.is_file() and CURRENT_SCHEMA22_SET_AVAILABLE,
        "accepted current-plugin schema-22 evidence is unavailable (historical set is stale after rebuild)",
    )
    def test_authenticated_evaluator_accepts_only_all_thirteen_samples(self) -> None:
        roots = [
            str(ROOT / "captures" / "private" / f"20260826-collision-pine04-schema22-phaseb-0{index}")
            for index in (1, 2, 3)
        ]
        control = str(ROOT / "captures" / "private" / "20260826-collision-pine05-schema22-control-01")
        admission_result, context = ADMISSION.admit_set(
            roots, control, str(PRIVATE_ADAPTER_WINDOW), _return_context=True
        )
        self.assertTrue(admission_result["evaluator_admissible"])
        record = context["records"][0]
        inputs = record["native_rigid_motion_set_rotation_experiment_input_quaternion_bits"]
        for sample in range(13):
            words = inputs[sample * 4:sample * 4 + 4]
            result = EVALUATOR.evaluate_authenticated_corpus(
                roots, control, str(PRIVATE_ADAPTER_WINDOW), words
            )
            self.assertEqual(result["status"], "evaluated-exact-corpus-sample")
            self.assertEqual(result["scope"], "schema22-exact-13-corpus-only")
            self.assertEqual(result["sample_index"], sample)
            self.assertEqual(len(result["output_words"]), 12)
            self.assertEqual(len(result["output_digest"]), 64)
            expected_output = tuple(
                record["native_rigid_motion_set_rotation_experiment_output_matrix_bits"][
                    sample * 12:sample * 12 + 12
                ]
            )
            self.assertEqual(result["output_words"], expected_output)
        mutated = list(inputs[:4])
        mutated[0] ^= 1
        with self.assertRaises(EVALUATOR.EvaluationRefusal):
            EVALUATOR.evaluate_authenticated_corpus(
                roots, control, str(PRIVATE_ADAPTER_WINDOW), mutated
            )

    def test_provenance_and_candidate_results_are_path_free(self) -> None:
        source = TOOL_PATH.read_text(encoding="utf-8")
        for forbidden in ("captures/private", "Skyrim Special Edition", "hkpMotion"):
            self.assertNotIn(forbidden, source)

    @unittest.skipUnless(PRIVATE_ADAPTER_WINDOW.is_file(), "retained private adapter window is unavailable")
    def test_historical_schema21_set_is_rejected_by_current_schema22_admission(self) -> None:
        roots = [
            str(ROOT / "captures" / "private" / f"20260826-collision-pine04-schema21-preflight-0{index}")
            for index in (6, 7, 8)
        ]
        with self.assertRaises(ADMISSION.AdmissionError):
            ADMISSION.admit_set(
                roots,
                str(ROOT / "captures" / "private" / "20260826-collision-pine05-schema21-control-01"),
                str(PRIVATE_ADAPTER_WINDOW),
            )


if __name__ == "__main__":
    unittest.main()
