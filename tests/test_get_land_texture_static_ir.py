#!/usr/bin/env python3
"""Process-free tests for the authenticated GetLandTexture static boundary."""

from __future__ import annotations

import copy
import fcntl
import hashlib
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
IMAGE = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_IMAGE"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_IMAGE"
) else None
ADDRESS_LIBRARY = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_ADDRESS_LIBRARY"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_ADDRESS_LIBRARY"
) else None
HAS_AUTHENTICATED_INPUTS = IMAGE is not None and ADDRESS_LIBRARY is not None
sys.path.insert(0, str(TOOLS))
import evaluate_get_land_texture_static as evaluator  # noqa: E402
import get_land_texture_static_ir as analyzer  # noqa: E402
import validate_get_land_texture_static_ir as validator  # noqa: E402


class GetLandTextureStaticIrTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.spec, cls.spec_bytes = analyzer.read_json(
            (TOOLS / "get_land_texture_static_ir_spec.json").resolve()
        )

    @unittest.skipUnless(HAS_AUTHENTICATED_INPUTS, "explicit static inputs not configured")
    def test_authenticated_real_inputs_and_exact_structural_refusal(self) -> None:
        assert IMAGE is not None and ADDRESS_LIBRARY is not None
        result = analyzer.analyze_inputs(IMAGE, ADDRESS_LIBRARY)
        self.assertEqual(result, self.spec)
        self.assertEqual(result["target"]["address_library_id"], 13348)
        self.assertEqual(result["target"]["adjacent_address_library_id"], 13349)
        self.assertEqual(result["target"]["target_rva"], 0x1A0450)
        self.assertEqual(result["target"]["end_rva"], 0x1A05AD)
        self.assertEqual(result["target"]["window_size"], 349)
        self.assertEqual(result["target"]["pdata_covering_entries"], 1)
        self.assertEqual(result["ir"]["decode_status"], "opaque-refused")
        self.assertFalse(result["semantic_boundary"]["production_integration"])

    @unittest.skipUnless(HAS_AUTHENTICATED_INPUTS, "explicit static inputs not configured")
    def test_analyzer_cli_is_deterministic_and_privacy_bounded(self) -> None:
        assert IMAGE is not None and ADDRESS_LIBRARY is not None
        command = [
            sys.executable, str(TOOLS / "get_land_texture_static_ir.py"),
            "--image", str(IMAGE), "--address-library", str(ADDRESS_LIBRARY),
        ]
        first = subprocess.run(command, capture_output=True, text=True, check=False)
        second = subprocess.run(command, capture_output=True, text=True, check=False)
        self.assertEqual(first.returncode, 0)
        self.assertEqual(first.stdout, second.stdout)
        self.assertEqual(first.stderr, "")
        self.assertNotIn(str(IMAGE), first.stdout)
        self.assertNotIn(str(ADDRESS_LIBRARY), first.stdout)
        self.assertNotIn("MZ", first.stdout)
        self.assertLessEqual(len(first.stdout.encode("ascii")), analyzer.MAX_RESULT_BYTES)
        self.assertEqual(json.loads(first.stdout), self.spec)

    @unittest.skipUnless(HAS_AUTHENTICATED_INPUTS, "explicit static inputs not configured")
    def test_validator_matches_spec_and_authenticated_inputs(self) -> None:
        assert IMAGE is not None and ADDRESS_LIBRARY is not None
        summary = validator.validate(
            (TOOLS / "get_land_texture_static_ir_spec.json").resolve(),
            image=IMAGE, address_library=ADDRESS_LIBRARY,
        )
        self.assertTrue(summary["authenticated_inputs"])
        self.assertEqual(summary["decoder_status"], "decoder-undecodable-instruction")
        self.assertFalse(summary["evaluator_admissible"])
        self.assertFalse(summary["production_integration"])
        self.assertEqual(summary["spec_sha256"], hashlib.sha256(self.spec_bytes).hexdigest())

    def test_validator_rejects_unknown_and_mutated_contract_fields(self) -> None:
        cases = []
        unknown = copy.deepcopy(self.spec)
        unknown["unexpected"] = True
        cases.append(unknown)
        target = copy.deepcopy(self.spec)
        target["target"]["target_rva"] += 1
        cases.append(target)
        target_hash = copy.deepcopy(self.spec)
        target_hash["target"]["interval_sha256"] = "0" * 64
        cases.append(target_hash)
        pin = copy.deepcopy(self.spec)
        pin["source_pins"]["local_decoder"]["lines"] = "1-454"
        cases.append(pin)
        boundary = copy.deepcopy(self.spec)
        boundary["semantic_boundary"]["production_integration"] = True
        cases.append(boundary)
        for case in cases:
            with self.subTest(case=case):
                with self.assertRaises(analyzer.StaticIrError):
                    analyzer.validate_spec(case)

    def test_validator_rejects_opaque_semantic_facts_and_wrong_identity(self) -> None:
        populated = copy.deepcopy(self.spec)
        populated["ir"]["instructions"] = [{
            "rva_delta": 0, "size": 1, "mnemonic": "ret", "operand_kinds": ["none"],
        }]
        populated["ir"]["instruction_count"] = 1
        with self.assertRaises(analyzer.StaticIrError):
            analyzer.validate_spec(populated)
        decoded = copy.deepcopy(self.spec)
        decoded["ir"]["decode_status"] = "decoded"
        with self.assertRaises(analyzer.StaticIrError):
            analyzer.validate_spec(decoded)
        identity = copy.deepcopy(self.spec)
        identity["runtime"] = "1.6.1170.1"
        with self.assertRaises(analyzer.StaticIrError):
            analyzer.validate_spec(identity)

    def test_validator_rejects_duplicate_json_and_oversized_spec(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            duplicate = root / "duplicate.json"
            duplicate.write_text('{"schema":1,"schema":1}', encoding="ascii")
            with self.assertRaises(analyzer.StaticIrError):
                analyzer.read_json(duplicate.resolve())
            oversized = root / "oversized.json"
            oversized.write_bytes(b"{" + b" " * analyzer.MAX_RESULT_BYTES)
            with self.assertRaises(analyzer.StaticIrError):
                analyzer.read_json(oversized.resolve())
            link = root / "spec-link.json"
            link.symlink_to(duplicate)
            with self.assertRaises(analyzer.StaticIrError):
                analyzer.read_json(link)

    def test_input_identity_and_pe_binding_fail_closed(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "input.bin"
            path.write_bytes(b"not-an-image")
            with self.assertRaises(analyzer.StaticIrError):
                analyzer.read_authenticated_file(path.resolve(), 12, "0" * 64, "test input")
            with self.assertRaises(analyzer.StaticIrError):
                analyzer.read_authenticated_file(path.resolve(), 11, None, "test input")
            symlink = Path(temporary) / "input-link.bin"
            symlink.symlink_to(path)
            with self.assertRaises(analyzer.StaticIrError):
                analyzer.read_authenticated_file(symlink, 12, None, "test input")
        for payload in (b"", b"MZ", b"not PE"):
            with self.subTest(payload=payload):
                with self.assertRaises(analyzer.StaticIrError):
                    analyzer._pe_target_file_offset(payload)

    def test_missing_or_unpaired_cli_inputs_refuse_without_echo(self) -> None:
        marker = "/definitely/missing/get_land_texture_static_identity_marker"
        command = [
            sys.executable, str(TOOLS / "validate_get_land_texture_static_ir.py"),
            "--spec", str((TOOLS / "get_land_texture_static_ir_spec.json").resolve()),
            "--image", marker,
        ]
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertNotIn(marker, result.stderr)

    def test_evaluator_is_structural_only_and_fail_closed(self) -> None:
        result = evaluator.evaluate_static_ir(self.spec)
        self.assertEqual(result["status"], "refused")
        self.assertEqual(result["selection"], "not-admitted")
        self.assertFalse(result["production_integration"])
        self.assertEqual(result["next_decisive_helper"], "function-local decoder/control-flow recovery")

    def test_v7_content_bridge_requires_anonymous_nested_other_pointer(self) -> None:
        base = {
            "pointer_relation": "other",
            "nested_form_id": "zero-form-id",
            "nested_source": "no-or-empty-source",
            "content_relation": "K0-content",
        }
        for label, expected in (("K0-content", "K0"), ("K1-content", "K1"), ("K2-content", "K2")):
            facts = dict(base, content_relation=label)
            result = evaluator.classify_v7_nested_content(facts)
            self.assertEqual(result["status"], "provenance-only")
            self.assertEqual(result["content_label"], expected)
            self.assertFalse(result["selection_admitted"])
        for pointer in ("T0", "T1", "T2", "controlled-txst", "null", ""):
            with self.subTest(pointer=pointer):
                result = evaluator.classify_v7_nested_content(dict(base, pointer_relation=pointer))
                self.assertEqual(result["status"], "refused")
                self.assertEqual(result["reason"], "nested-pointer-not-other")

    def test_v7_content_bridge_rejects_gate_failures_and_non_k_content(self) -> None:
        base = {
            "pointer_relation": "other",
            "nested_form_id": "zero-form-id",
            "nested_source": "no-or-empty-source",
            "content_relation": "K0-content",
        }
        for key, values in {
            "nested_form_id": ("nonzero-form-id", "anonymous", ""),
            "nested_source": ("source", "named-source", ""),
            "content_relation": ("empty-content", "other-content", "invalid-content", "K9-content"),
        }.items():
            for value in values:
                with self.subTest(key=key, value=value):
                    result = evaluator.classify_v7_nested_content(dict(base, **{key: value}))
                    self.assertEqual(result["status"], "refused")
                    self.assertFalse(result["selection_admitted"])
        with self.assertRaises(KeyError):
            _ = base["missing"]
        malformed = dict(base)
        malformed["extra"] = "reject"
        self.assertEqual(evaluator.classify_v7_nested_content(malformed)["reason"], "content-facts-shape-refused")
        malformed = dict(base)
        malformed["content_relation"] = None
        self.assertEqual(evaluator.classify_v7_nested_content(malformed)["reason"], "content-facts-type-refused")

    def test_decoded_ir_contract_rejects_gaps_escapes_indirect_and_effects(self) -> None:
        decoded = copy.deepcopy(self.spec)
        instructions = []
        offset = 0
        while offset < analyzer.TARGET_SIZE:
            size = min(15, analyzer.TARGET_SIZE - offset)
            instructions.append({
                "rva_delta": offset, "size": size, "mnemonic": "nop",
                "operand_kinds": ["none"],
            })
            offset += size
        edges = [
            [item["rva_delta"], instructions[index + 1]["rva_delta"], "fallthrough"]
            for index, item in enumerate(instructions[:-1])
        ]
        decoded["ir"] = {
            "decode_status": "decoded", "decoder_refusal": None,
            "instruction_count": len(instructions), "instructions": instructions,
            "cfg_edges": edges, "direct_calls": [], "memory_accesses": [],
            "predicates": [], "terminal_rva_deltas": [], "return_states": [],
        }
        decoded["target"]["decoder_status"] = "decoded"
        # The canonical target remains intentionally opaque; a bounded
        # decoded shape is tested by the IR validator in isolation before the
        # canonical target gate.
        analyzer._validate_ir(decoded["ir"])
        with self.assertRaises(analyzer.StaticIrError):
            analyzer.validate_spec(decoded)
        for mutation in ("gap", "reorder", "escape", "indirect", "call", "memory"):
            ir = copy.deepcopy(decoded["ir"])
            if mutation == "gap":
                ir["instructions"][1]["rva_delta"] += 1
            elif mutation == "reorder":
                ir["instructions"][0], ir["instructions"][1] = (
                    ir["instructions"][1], ir["instructions"][0]
                )
            elif mutation == "escape":
                ir["cfg_edges"] = [[0, analyzer.TARGET_SIZE, "unconditional"]]
            elif mutation == "indirect":
                ir["instructions"][0]["operand_kinds"] = ["indirect"]
            elif mutation == "call":
                ir["direct_calls"] = [{
                    "instruction_rva_delta": 0,
                    "target_relation": "indirect", "role": "unknown",
                }]
            else:
                ir["memory_accesses"] = [{
                    "instruction_rva_delta": 0, "access": "write",
                    "base_register": "RAX", "index_register": None, "scale": 1,
                    "displacement": "zero", "ownership": "unknown",
                }]
            with self.subTest(mutation=mutation):
                with self.assertRaises(analyzer.StaticIrError):
                    analyzer._validate_ir(ir)

    def test_authenticated_image_uses_sealed_memfd(self) -> None:
        payload = b"project-owned-static-test-input"
        fd, identity = analyzer._create_sealed_memfd(payload, "test input")
        try:
            self.assertEqual(os.fstat(fd).st_size, len(payload))
            self.assertEqual(os.pread(fd, len(payload), 0), payload)
            seals = fcntl.fcntl(fd, fcntl.F_GET_SEALS)
            self.assertEqual(
                seals & (fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                         fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL),
                fcntl.F_SEAL_WRITE | fcntl.F_SEAL_GROW |
                fcntl.F_SEAL_SHRINK | fcntl.F_SEAL_SEAL,
            )
            with self.assertRaises(OSError):
                os.write(fd, b"x")
            self.assertEqual((identity.st_dev, identity.st_ino),
                             (os.fstat(fd).st_dev, os.fstat(fd).st_ino))
            analyzer._verify_sealed_memfd(
                fd, identity, hashlib.sha256(payload).hexdigest(), len(payload),
            )
        finally:
            os.close(fd)

    def test_decoder_identity_is_authenticated_and_mode_bound(self) -> None:
        fd, identity = analyzer._open_authenticated_decoder()
        try:
            self.assertEqual(identity.st_size, analyzer.DECODER_SIZE)
            self.assertEqual(identity.st_uid, analyzer.DECODER_UID)
            self.assertEqual(os.fstat(fd).st_ino, identity.st_ino)
        finally:
            os.close(fd)
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "decoder"
            path.write_bytes(b"x")
            os.chmod(path, 0o600)
            with self.assertRaises(analyzer.DecoderFailure) as mode_error:
                analyzer._open_authenticated_decoder(
                    path, expected_size=1, expected_sha256=hashlib.sha256(b"x").hexdigest(),
                    expected_uid=os.getuid(), expected_mode=0o755,
                )
            self.assertEqual(mode_error.exception.reason, "decoder-invocation-refused")
            path.unlink()
            path.symlink_to(Path(temporary) / "missing")
            with self.assertRaises(analyzer.DecoderFailure):
                analyzer._open_authenticated_decoder(
                    path, expected_size=1, expected_sha256=hashlib.sha256(b"x").hexdigest(),
                    expected_uid=os.getuid(), expected_mode=0o755,
                )

    def test_held_decoder_identity_rejects_leaf_replacement(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "decoder"
            path.write_bytes(b"x")
            os.chmod(path, 0o755)
            digest = hashlib.sha256(b"x").hexdigest()
            fd, identity = analyzer._open_authenticated_decoder(
                path, expected_size=1, expected_sha256=digest,
                expected_uid=os.getuid(), expected_mode=0o755,
            )
            try:
                path.unlink()
                path.write_bytes(b"y")
                os.chmod(path, 0o755)
                with self.assertRaises(analyzer.StaticIrError):
                    analyzer._verify_held_identity(
                        path, fd, identity, expected_size=1,
                        expected_sha256=digest, expected_uid=os.getuid(),
                        expected_mode=0o755, label="decoder",
                    )
            finally:
                os.close(fd)

    def test_decoder_command_is_descriptor_rooted_and_not_path_bound(self) -> None:
        observed: dict[str, object] = {}

        def fake_run(command: list[str], *, pass_fds: tuple[int, ...], **_: object) -> tuple[bytes, bytes]:
            observed["command"] = command
            observed["pass_fds"] = pass_fds
            return b"", b""

        with mock.patch.object(analyzer, "_run_bounded_decoder", side_effect=fake_run):
            result = analyzer._decode_target(b"authenticated immutable bytes", 0x140000000)
        self.assertEqual(result["decoder_refusal"], "decoder-listing-malformed")
        command = observed["command"]
        self.assertIsInstance(command, list)
        assert isinstance(command, list)
        self.assertTrue(command[0].startswith("/proc/self/fd/"))
        self.assertTrue(command[-1].startswith("/proc/self/fd/"))
        self.assertNotIn(str(analyzer.DECODER_PATH), command)
        self.assertEqual(len(observed["pass_fds"]), 2)

    def test_authenticated_image_path_replacement_cannot_change_decode_input(self) -> None:
        payload = b"immutable image bytes"
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "image"
            path.write_bytes(payload)
            authenticated = analyzer.read_authenticated_file(
                path.resolve(), len(payload), hashlib.sha256(payload).hexdigest(), "image",
            )
            path.unlink()
            path.write_bytes(b"replacement bytes")
            observed: dict[str, object] = {}

            def fake_run(command: list[str], *, pass_fds: tuple[int, ...], **_: object) -> tuple[bytes, bytes]:
                observed["command"] = command
                observed["pass_fds"] = pass_fds
                return b"", b""

            with mock.patch.object(analyzer, "_run_bounded_decoder", side_effect=fake_run):
                result = analyzer._decode_target(authenticated, 0x140000000)
            self.assertEqual(result["decoder_refusal"], "decoder-listing-malformed")
            command = observed["command"]
            assert isinstance(command, list)
            self.assertTrue(command[-1].startswith("/proc/self/fd/"))

    def test_bounded_decoder_output_and_timeout_faults(self) -> None:
        with self.assertRaises(analyzer.DecoderFailure) as overflow:
            analyzer._run_bounded_decoder(
                [sys.executable, "-c", "import sys;sys.stdout.write('x' * 1100000)"],
                pass_fds=(), timeout_seconds=5,
            )
        self.assertEqual(overflow.exception.reason, "decoder-output-overflow")
        with self.assertRaises(analyzer.DecoderFailure) as stderr_overflow:
            analyzer._run_bounded_decoder(
                [sys.executable, "-c", "import sys;sys.stderr.write('x' * 1100000)"],
                pass_fds=(), timeout_seconds=5,
            )
        self.assertEqual(stderr_overflow.exception.reason, "decoder-output-overflow")
        with self.assertRaises(analyzer.DecoderFailure) as timed_out:
            analyzer._run_bounded_decoder(
                [sys.executable, "-c", "import time;time.sleep(2)"],
                pass_fds=(), timeout_seconds=0.1,
            )
        self.assertEqual(timed_out.exception.reason, "decoder-timeout-refused")
        with self.assertRaises(analyzer.DecoderFailure) as nonzero:
            analyzer._run_bounded_decoder(
                [sys.executable, "-c", "raise SystemExit(7)"],
                pass_fds=(), timeout_seconds=5,
            )
        self.assertEqual(nonzero.exception.reason, "decoder-invocation-refused")

    def test_decoder_listing_failures_are_distinct(self) -> None:
        bad = b"  1401a0450:\t90\t (bad)\n"
        malformed = b"not a listing\n"
        unsupported = b"  1401a0450:\tff e0\t jmp *%rax\n"
        for listing, expected in (
            (bad, "decoder-undecodable-instruction"),
            (malformed, "decoder-listing-malformed"),
            (unsupported, "decoder-control-flow-unsupported"),
        ):
            with self.subTest(expected=expected), mock.patch.object(
                analyzer, "_run_bounded_decoder", return_value=(listing, b"")
            ):
                result = analyzer._decode_target(b"immutable", 0x140000000)
                self.assertEqual(result["decoder_refusal"], expected)

    @unittest.skipUnless(HAS_AUTHENTICATED_INPUTS, "explicit static inputs not configured")
    def test_exact_decoder_ignores_ambient_path_substitution(self) -> None:
        assert IMAGE is not None and ADDRESS_LIBRARY is not None
        with tempfile.TemporaryDirectory() as temporary:
            fake = Path(temporary) / "objdump"
            fake.write_text("#!/bin/sh\necho substituted\n", encoding="ascii")
            os.chmod(fake, 0o755)
            old_path = os.environ.get("PATH")
            os.environ["PATH"] = temporary
            try:
                result = analyzer.analyze_inputs(IMAGE, ADDRESS_LIBRARY)
            finally:
                if old_path is None:
                    os.environ.pop("PATH", None)
                else:
                    os.environ["PATH"] = old_path
        self.assertEqual(result["ir"]["decoder_refusal"], "decoder-undecodable-instruction")

    @unittest.skipUnless(HAS_AUTHENTICATED_INPUTS, "explicit static inputs not configured")
    def test_all_direct_clis_work_in_isolated_mode(self) -> None:
        assert IMAGE is not None and ADDRESS_LIBRARY is not None
        analyzer_command = [
            sys.executable, "-I", str(TOOLS / "get_land_texture_static_ir.py"),
            "--image", str(IMAGE), "--address-library", str(ADDRESS_LIBRARY),
        ]
        validator_command = [
            sys.executable, "-I", str(TOOLS / "validate_get_land_texture_static_ir.py"),
            "--spec", str((TOOLS / "get_land_texture_static_ir_spec.json").resolve()),
        ]
        evaluator_command = [
            sys.executable, "-I", str(TOOLS / "evaluate_get_land_texture_static.py"),
            "--spec", str((TOOLS / "get_land_texture_static_ir_spec.json").resolve()),
        ]
        for command in (analyzer_command, validator_command, evaluator_command):
            with self.subTest(script=command[2]):
                completed = subprocess.run(command, capture_output=True, text=True, check=False)
                self.assertEqual(completed.returncode, 0, completed.stderr)
                self.assertNotEqual(completed.stdout, "")
                self.assertNotIn(str(IMAGE), completed.stdout)
                self.assertNotIn(str(ADDRESS_LIBRARY), completed.stdout)


if __name__ == "__main__":
    unittest.main()
