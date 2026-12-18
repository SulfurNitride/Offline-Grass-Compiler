#!/usr/bin/env python3
"""Process-free F-282 sealed-input Zydis boundary regressions."""

from __future__ import annotations

import copy
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
import evaluate_get_land_texture_zydis as evaluator  # noqa: E402
import get_land_texture_zydis_ir as analyzer  # noqa: E402
import validate_get_land_texture_zydis_ir as validator  # noqa: E402

IMAGE = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_IMAGE"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_IMAGE") else None
ADDRESS = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_ADDRESS_LIBRARY"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_ADDRESS_LIBRARY") else None
HELPER = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_ZYDIS_HELPER"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_ZYDIS_HELPER") else None
REAL = IMAGE is not None and ADDRESS is not None and HELPER is not None


class GetLandTextureZydisTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.spec, cls.spec_bytes = analyzer.static_ir.read_json(  # type: ignore[attr-defined]
            (TOOLS / "get_land_texture_zydis_ir_spec.json").resolve())

    @unittest.skipUnless(REAL, "explicit image, Address Library, and helper not configured")
    def test_real_authenticated_result_is_exact_and_repeatable(self) -> None:
        assert IMAGE is not None and ADDRESS is not None and HELPER is not None
        first = analyzer.analyze_inputs(IMAGE, ADDRESS, HELPER)
        second = analyzer.analyze_inputs(IMAGE, ADDRESS, HELPER)
        self.assertEqual(first, second)
        self.assertEqual(first, self.spec)
        self.assertEqual(first["zydis"]["failure"], {"reason": "decode-failed", "offset": 4})
        self.assertEqual(first["zydis"]["reachable"]["instruction_count"], 0)
        self.assertEqual(
            first["semantic_boundary"]["next_decisive_helper"],
            "on-disk-to-loaded-code-correspondence-audit",
        )
        encoded = json.dumps(first, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
        self.assertNotIn(str(IMAGE), encoded)
        self.assertNotIn(str(ADDRESS), encoded)
        self.assertNotIn(str(HELPER), encoded)
        self.assertNotIn("MZ", encoded)

    @unittest.skipUnless(REAL, "explicit static inputs not configured")
    def test_authenticated_validator_and_helper_cli(self) -> None:
        assert IMAGE is not None and ADDRESS is not None and HELPER is not None
        summary = validator.validate(
            (TOOLS / "get_land_texture_zydis_ir_spec.json").resolve(),
            image=IMAGE, address_library=ADDRESS, helper=HELPER)
        self.assertTrue(summary["authenticated_inputs"])
        self.assertEqual(summary["failure_offset"], 4)
        self.assertFalse(summary["production_integration"])

        # The native command is executed through the held descriptor, so an
        # ambient PATH substitution cannot select another decoder.
        with mock.patch.dict(os.environ, {"PATH": "/definitely/empty"}, clear=False):
            repeated = analyzer.analyze_inputs(IMAGE, ADDRESS, HELPER)
        self.assertEqual(repeated["zydis"]["failure"], {"reason": "decode-failed", "offset": 4})

    @unittest.skipUnless(REAL, "authenticated helper not configured")
    def test_helper_cli_hashes_sealed_bytes_before_decoding(self) -> None:
        """The production descriptor contract rejects asserted-but-wrong bytes."""
        assert HELPER is not None
        descriptor = -1
        helper_fd = -1
        try:
            synthetic = bytes([0x90]) * analyzer.INTERVAL_SIZE
            descriptor, _ = analyzer.static_ir._create_sealed_memfd(  # type: ignore[attr-defined]
                synthetic, "F-282 synthetic hash-mismatch vector",
            )
            helper_fd, listed = analyzer._open_authenticated_helper(HELPER)
            command = [
                f"/proc/self/fd/{helper_fd}", "--fd", str(descriptor),
                "--size", str(analyzer.INTERVAL_SIZE), "--sha256",
                analyzer.INTERVAL_SHA256,
            ]
            stdout, _ = analyzer.static_ir._run_bounded_decoder(  # type: ignore[attr-defined]
                command, pass_fds=(helper_fd, descriptor), timeout_seconds=10.0,
            )
            analyzer._verify_helper_path(HELPER, helper_fd, listed)
            result = analyzer._parse_helper_output(stdout)
            analyzer._validate_helper_result(result)
            self.assertEqual(result["status"], "refused")
            self.assertEqual(result["failure"], {"reason": "expected-hash", "offset": 0})
            reachable = result["reachable"]
            self.assertEqual(reachable["instruction_count"], 0)
            self.assertEqual(reachable["claimed_byte_count"], 0)
            self.assertEqual(reachable["unclaimed_byte_count"], 0)
            for key in ("instructions", "edges", "direct_calls", "terminals"):
                self.assertEqual(reachable[key], [])
        finally:
            if helper_fd >= 0:
                os.close(helper_fd)
            if descriptor >= 0:
                os.close(descriptor)

    def test_canonical_spec_and_evaluator_are_fail_closed(self) -> None:
        summary = validator.validate((TOOLS / "get_land_texture_zydis_ir_spec.json").resolve())
        self.assertFalse(summary["authenticated_inputs"])
        result = evaluator.evaluate(self.spec)
        self.assertEqual(result["selection"], "not-admitted")
        self.assertEqual(result["reason"], "decode-failed")
        self.assertFalse(result["production_integration"])

    def test_spec_mutations_unknown_duplicate_and_wrong_identity_refuse(self) -> None:
        cases: list[dict[str, object]] = []
        unknown = copy.deepcopy(self.spec)
        unknown["unexpected"] = True
        cases.append(unknown)
        wrong_target = copy.deepcopy(self.spec)
        wrong_target["target"]["interval_sha256"] = "0" * 64
        cases.append(wrong_target)
        wrong_helper = copy.deepcopy(self.spec)
        wrong_helper["helper"]["size"] += 1
        cases.append(wrong_helper)
        wrong_pin = copy.deepcopy(self.spec)
        wrong_pin["source_pins"]["zydis"]["version"] = "4.1.0"
        cases.append(wrong_pin)
        wrong_result = copy.deepcopy(self.spec)
        wrong_result["zydis"]["failure"]["offset"] = 5
        cases.append(wrong_result)
        for case in cases:
            with self.subTest(case=list(case)):
                with self.assertRaises(analyzer.ZydisIrError):
                    # Exercise all contract layers without authentic inputs.
                    with tempfile.NamedTemporaryFile("w", suffix=".json") as handle:
                        json.dump(case, handle, separators=(",", ":"))
                        handle.flush()
                        validator.validate(Path(handle.name).resolve())
        duplicate = (b'{"schema":1,"schema":1}')
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "duplicate.json"
            path.write_bytes(duplicate)
            with self.assertRaises(analyzer.static_ir.StaticIrError):  # type: ignore[attr-defined]
                analyzer.static_ir.read_json(path.resolve())  # type: ignore[attr-defined]

    def test_native_result_shape_rejects_facts_and_malformed_fields(self) -> None:
        result = copy.deepcopy(self.spec["zydis"])
        result["extra"] = 1
        with self.assertRaises(analyzer.ZydisIrError):
            analyzer._validate_helper_result(result)
        result = copy.deepcopy(self.spec["zydis"])
        result["status"] = "complete"
        result["failure"] = None
        result["reachable"]["instruction_count"] = 1
        result["reachable"]["instructions"] = [{
            "offset": 0, "length": 1, "category": "ordinary", "operand_kinds": [],
        }]
        with self.assertRaises(analyzer.ZydisIrError):
            analyzer._validate_helper_result(result)
        result = copy.deepcopy(self.spec["zydis"])
        result["failure"]["reason"] = "made-up"
        with self.assertRaises(analyzer.ZydisIrError):
            analyzer._validate_helper_result(result)

    def test_helper_output_is_bounded_and_invocation_failures_are_opaque(self) -> None:
        with mock.patch.object(analyzer.static_ir, "_run_bounded_decoder",  # type: ignore[attr-defined]
                               side_effect=analyzer.static_ir.DecoderFailure(
                                   "decoder-output-overflow")):
            if REAL:
                assert HELPER is not None
                value = analyzer._invoke_helper(HELPER, b"x" * analyzer.INTERVAL_SIZE)
                self.assertEqual(value["failure"]["reason"], "helper-output-overflow")
                analyzer._validate_helper_result(value)
        with self.assertRaises(analyzer.ZydisIrError):
            analyzer._parse_helper_output(b"{} trailing")
        with self.assertRaises(analyzer.ZydisIrError):
            analyzer._parse_helper_output(b"x" * (analyzer.MAX_HELPER_OUTPUT_BYTES + 1))

    def test_helper_identity_and_path_replacement_refuse(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "helper"
            path.write_bytes(b"project-owned-test-helper")
            os.chmod(path, 0o755)
            # The production helper opener has a fixed identity contract.  A
            # test-sized executable must therefore fail before any child.
            with self.assertRaises(analyzer.ZydisIrError):
                analyzer._open_authenticated_helper(path)
            path.unlink()
            path.symlink_to(Path(temporary) / "missing")
            with self.assertRaises(analyzer.ZydisIrError):
                analyzer._open_authenticated_helper(path)

    def test_isolated_cli_paths_are_supported_and_private_safe(self) -> None:
        scripts = (
            (TOOLS / "get_land_texture_zydis_ir.py", ("--image",)),
            (TOOLS / "validate_get_land_texture_zydis_ir.py", ("--spec",)),
            (TOOLS / "evaluate_get_land_texture_zydis.py", ("--spec",)),
        )
        for script, _ in scripts:
            with self.subTest(script=script.name):
                if script.name.startswith("get_land_texture_zydis_ir"):
                    command = [sys.executable, "-I", str(script), "--image", "/missing",
                               "--address-library", "/missing", "--helper", "/missing"]
                else:
                    command = [sys.executable, "-I", str(script), "--spec",
                               str((TOOLS / "get_land_texture_zydis_ir_spec.json").resolve())]
                completed = subprocess.run(command, capture_output=True, text=True, check=False)
                self.assertNotEqual(completed.returncode, 0) if script.name.startswith("get_") else self.assertEqual(completed.returncode, 0)
                self.assertNotIn("Traceback", completed.stderr)


if __name__ == "__main__":
    unittest.main()
