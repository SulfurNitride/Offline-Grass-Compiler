from __future__ import annotations

import copy
import importlib.util
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
IR_PATH = ROOT / "tools" / "set_rotation_static_ir.py"
EVALUATOR_PATH = ROOT / "tools" / "set_rotation_internal_evaluator.py"
SPEC_PATH = ROOT / "tools" / "set_rotation_static_ir_spec.json"


def load_module(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"could not load {name}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


IR = load_module(IR_PATH, "set_rotation_static_ir")
EVALUATOR = load_module(EVALUATOR_PATH, "set_rotation_internal_evaluator")


class SetRotationStaticIrTests(unittest.TestCase):
    def setUp(self) -> None:
        self.spec = json.loads(SPEC_PATH.read_text(encoding="ascii"))

    def assert_refused(self, altered: dict[str, object]) -> None:
        with self.assertRaises(IR.StaticProofError):
            IR.validate_spec(altered)

    def test_approved_structural_record_is_deterministic_but_refused(self) -> None:
        first = IR.validate_spec(copy.deepcopy(self.spec))
        second = IR.validate_spec(copy.deepcopy(self.spec))
        self.assertEqual(first, second)
        self.assertEqual(first["status"], "structural-only-refused")
        self.assertFalse(first["evaluator_admissible"])
        self.assertFalse(first["production_integration"])
        self.assertEqual(first["helper_instruction_count"], 40)
        self.assertEqual(first["caller_instruction_count"], 37)
        self.assertEqual(first["constant_operand_rvas"], [0x193B300, 0x193AF40, 0x193B310])

    def test_cli_result_is_bounded_and_repeatable(self) -> None:
        command = [sys.executable, str(IR_PATH)]
        first = subprocess.run(command, check=True, capture_output=True, text=True)
        second = subprocess.run(command + ["--spec", str(SPEC_PATH)], check=True, capture_output=True, text=True)
        self.assertEqual(first.stdout, second.stdout)
        self.assertEqual(first.stderr, "")
        self.assertLessEqual(len(first.stdout.encode("ascii")), IR.MAX_RESULT_BYTES)
        result = json.loads(first.stdout)
        self.assertEqual(result["event"], "set-rotation-static-helper-proof")
        self.assertEqual(result["refusal_reason"], "constant-semantic-association-and-mxcsr-domain-unproven")
        self.assertEqual(result["decoder_source_sha256"], self.spec["evidence"]["decoder_sha256"])
        self.assertEqual(result["corpus_validator_source_sha256"], self.spec["evidence"]["corpus_validator_sha256"])

    def _copy_referenced_sources(self, root: pathlib.Path) -> pathlib.Path:
        tools = root / "tools"
        tools.mkdir()
        for relative in ("tools/analyze_loaded_window.py", "tools/validate_collision_evidence_set.py"):
            destination = root / relative
            shutil.copyfile(ROOT / relative, destination)
            destination.chmod(0o600)
        return root

    def test_referenced_sources_are_authenticated_from_held_root(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            source_root = self._copy_referenced_sources(pathlib.Path(directory))
            result = IR.validate_spec(copy.deepcopy(self.spec), source_root=source_root)
            self.assertEqual(result["decoder_source_sha256"], self.spec["evidence"]["decoder_sha256"])
            self.assertEqual(result["corpus_validator_source_sha256"], self.spec["evidence"]["corpus_validator_sha256"])

    def test_referenced_source_mutation_symlink_oversize_and_escape_refuse(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            source_root = self._copy_referenced_sources(pathlib.Path(directory))
            decoder = source_root / "tools/analyze_loaded_window.py"
            decoder.write_bytes(decoder.read_bytes() + b"\n# mutation")
            with self.assertRaises(IR.StaticProofError):
                IR.validate_spec(copy.deepcopy(self.spec), source_root=source_root)

        with tempfile.TemporaryDirectory() as directory:
            source_root = self._copy_referenced_sources(pathlib.Path(directory))
            decoder = source_root / "tools/analyze_loaded_window.py"
            decoder.unlink()
            decoder.symlink_to(ROOT / "tools/analyze_loaded_window.py")
            with self.assertRaises(IR.StaticProofError):
                IR.validate_spec(copy.deepcopy(self.spec), source_root=source_root)

        with tempfile.TemporaryDirectory() as directory:
            source_root = self._copy_referenced_sources(pathlib.Path(directory))
            decoder = source_root / "tools/analyze_loaded_window.py"
            decoder.write_bytes(b"x" * (IR.MAX_SOURCE_BYTES + 1))
            with self.assertRaises(IR.StaticProofError):
                IR.validate_spec(copy.deepcopy(self.spec), source_root=source_root)

        altered = copy.deepcopy(self.spec)
        altered["evidence"]["decoder"] = "../tools/analyze_loaded_window.py"
        with self.assertRaises(IR.StaticProofError):
            IR.validate_spec(altered)

    def test_duplicate_root_and_nested_json_members_refuse(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            root_duplicate = root / "root-duplicate.json"
            root_duplicate.write_text('{"schema":1,"schema":1}', encoding="ascii")
            with self.assertRaises(IR.StaticProofError):
                IR._read_spec(root_duplicate)
            nested_duplicate = root / "nested-duplicate.json"
            nested_duplicate.write_text('{"schema":1,"nested":{"event":1,"event":2}}', encoding="ascii")
            with self.assertRaises(IR.StaticProofError):
                IR._read_spec(nested_duplicate)

    def test_wrong_hash_count_and_rva_refuse(self) -> None:
        for field, value in (
            (("helper", "window_sha256"), "0" * 64),
            (("helper", "instruction_count"), 39),
            (("caller", "rva"), 1),
            (("boundary", "post_call_rva"), 0),
        ):
            altered = copy.deepcopy(self.spec)
            altered[field[0]][field[1]] = value
            self.assert_refused(altered)
        for field in ("decoder_sha256", "corpus_validator_sha256"):
            altered = copy.deepcopy(self.spec)
            altered["evidence"][field] = "0" * 64
            self.assert_refused(altered)

    def test_unknown_instruction_or_reordered_operand_refuses(self) -> None:
        altered = copy.deepcopy(self.spec)
        altered["helper"]["instructions"][7][2] = "fma"
        self.assert_refused(altered)

        altered = copy.deepcopy(self.spec)
        altered["helper"]["instructions"][8], altered["helper"]["instructions"][9] = (
            altered["helper"]["instructions"][9], altered["helper"]["instructions"][8]
        )
        self.assert_refused(altered)

    def test_constant_association_and_candidate_ambiguity_refuse(self) -> None:
        altered = copy.deepcopy(self.spec)
        altered["constant_association"]["authenticated_target_bytes"] = False
        self.assert_refused(altered)

        altered = copy.deepcopy(self.spec)
        altered["constant_association"]["tracked_target_words"] = True
        self.assert_refused(altered)

        altered = copy.deepcopy(self.spec)
        altered["proof"]["candidate_comparison"] = "normalize-first-rejected"
        self.assert_refused(altered)

        altered = copy.deepcopy(self.spec)
        altered["proof"]["evaluator_admissible"] = True
        self.assert_refused(altered)

        altered = copy.deepcopy(self.spec)
        altered["data_flow"]["caller"]["original_object_alias"] = "RDI"
        self.assert_refused(altered)

    def test_spec_namespace_and_oversize_refuse(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            path = root / "spec.json"
            path.write_text(json.dumps(self.spec), encoding="ascii")
            self.assertEqual(IR.validate_spec(IR._read_spec(path)[0])["status"], "structural-only-refused")
            path.write_bytes(b"{" + b" " * IR.MAX_SPEC_BYTES + b"}")
            with self.assertRaises(IR.StaticProofError):
                IR._read_spec(path)
            path.unlink()
            path.symlink_to(SPEC_PATH)
            with self.assertRaises(IR.StaticProofError):
                IR._read_spec(path)

    def test_input_domain_is_bit_oriented_and_evaluation_stays_refused(self) -> None:
        signed_zero = [0x80000000, 0x00000000, 0x3F800000, 0xBF800000]
        self.assertEqual(EVALUATOR.validate_binary32_quaternion(signed_zero), tuple(signed_zero))
        with self.assertRaisesRegex(EVALUATOR.EvaluationRefusal, "helper-semantics-unproven"):
            EVALUATOR.evaluate_internal({"evaluator_admissible": False}, signed_zero)
        with self.assertRaisesRegex(EVALUATOR.EvaluationRefusal, "evaluator-implementation-not-admitted"):
            EVALUATOR.evaluate_internal({"evaluator_admissible": True}, signed_zero)
        class Endless:
            def __init__(self) -> None:
                self.consumed = 0

            def __iter__(self):
                return self

            def __next__(self):
                self.consumed += 1
                return 0

        endless = Endless()
        with self.assertRaises(EVALUATOR.EvaluationRefusal):
            EVALUATOR.validate_binary32_quaternion(endless)
        self.assertLessEqual(endless.consumed, 5)
        for bad in (
            [0x7F800000, 0, 0, 0],
            [0x7FC00001, 0, 0, 0],
            [0x00000001, 0, 0, 0],
            [0, 0, 0],
            [0, 0, 0, "0"],
        ):
            with self.assertRaises(EVALUATOR.EvaluationRefusal):
                EVALUATOR.validate_binary32_quaternion(bad)

    def test_diagnostic_modules_have_no_production_linkage(self) -> None:
        ir_source = IR_PATH.read_text(encoding="utf-8")
        evaluator_source = EVALUATOR_PATH.read_text(encoding="utf-8")
        self.assertNotIn("import ctypes", ir_source)
        self.assertNotIn("import subprocess", ir_source)
        self.assertNotIn("from src", ir_source)
        self.assertNotIn("import ctypes", evaluator_source)
        self.assertNotIn("NativeCapsulePlacement", evaluator_source)


if __name__ == "__main__":
    unittest.main()
