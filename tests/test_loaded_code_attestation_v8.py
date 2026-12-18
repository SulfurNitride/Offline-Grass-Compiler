#!/usr/bin/env python3
"""Process-free schema-8 loaded-code attestation regressions."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


CONTRACT = load("loaded_code_attestation_experiment", TOOLS / "loaded_code_attestation_experiment.py")
NORMALIZER = load("normalize_loaded_code_attestation_v8_test", TOOLS / "normalize_loaded_code_attestation_v8.py")


def record(*, observed: str | None = None, result: str = "mismatch", status: str = "complete", failure: str = "", region: str = "committed-readable-executable") -> dict[str, object]:
    return {
        "schema": 8, "event": CONTRACT.TERMINAL_EVENT, "mode": CONTRACT.MODE,
        "contract": CONTRACT.CONTRACT, "run_id": CONTRACT.RUN_ID,
        "role": CONTRACT.ROLE, "repetition": 1, "native_execution": True,
        "runtime_target": CONTRACT.RUNTIME_TARGET, "artifact_id": CONTRACT.ARTIFACT_ID,
        "artifact_contract_sha256": CONTRACT.ARTIFACT_CONTRACT_SHA256, "target_rva": CONTRACT.TARGET_RVA,
        "target_size": CONTRACT.TARGET_SIZE, "expected_disk_sha256": CONTRACT.DISK_SHA256,
        "observed_loaded_sha256": observed if observed is not None else ("1" * 64 if status == "complete" else None),
        "region_class": region, "result": result, "status": status, "failure": failure,
        "observation_count": 1 if status == "complete" else 0,
    }


def framed(value: dict[str, object], *, crlf: bool = False) -> bytes:
    lines = [
        "[2026-08-31 12:00:00.000] [info] " + NORMALIZER._ACTIVE,
        "[2026-08-31 12:00:00.001] [info] " + NORMALIZER._ADMITTED,
        "[2026-08-31 12:00:00.002] [info] " + json.dumps(value, sort_keys=True, separators=(",", ":")),
    ]
    return ("\n".join(lines) + "\n").replace("\n", "\r\n" if crlf else "\n").encode("ascii")


class LoadedCodeAttestationV8Tests(unittest.TestCase):
    def test_native_mode_is_separate_and_build_wired(self) -> None:
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        plugin = (ROOT / "src" / "Plugin.cpp").read_text(encoding="utf-8")
        self.assertIn("src/LandTextureSelectionProbeV8.cpp", cmake)
        self.assertIn("src/LoadedCodeAttestationContract.cpp", cmake)
        self.assertIn('"loaded-code-attestation-v8"', plugin)
        self.assertNotIn("land-texture-selection-v7", (TOOLS / "normalize_loaded_code_attestation_v8.py").read_text(encoding="utf-8"))

    def test_spec_is_exact_and_evaluator_is_not_selection(self) -> None:
        spec = CONTRACT.validate_spec()
        self.assertEqual(spec["schema"], 8)
        completed = subprocess.run([sys.executable, "-I", str(TOOLS / "validate_loaded_code_attestation_v8.py")], capture_output=True, text=True, check=False)
        self.assertEqual(completed.returncode, 0, completed.stderr)
        manifest = subprocess.run([sys.executable, "-I", str(TOOLS / "validate_loaded_code_attestation_launch_manifest_v8.py")], capture_output=True, text=True, check=False)
        self.assertEqual(manifest.returncode, 0, manifest.stderr)
        evaluated = subprocess.run([sys.executable, "-I", str(TOOLS / "evaluate_loaded_code_attestation_v8.py")], capture_output=True, text=True, check=False)
        self.assertEqual(evaluated.returncode, 0, evaluated.stderr)
        self.assertIn('"production_integration":false', evaluated.stdout)

    def test_match_mismatch_and_refusal_are_closed(self) -> None:
        match = record(observed=CONTRACT.DISK_SHA256, result="match")
        self.assertEqual(NORMALIZER.parse_native_log(framed(match))["result"], "match")
        mismatch = record(observed="2" * 64)
        self.assertEqual(NORMALIZER.parse_native_log(framed(mismatch))["status"], "complete")
        refused = record(observed=None, result="unreadable", status="refused", failure="range-unreadable", region="unreadable")
        self.assertEqual(NORMALIZER.parse_native_log(framed(refused))["observation_count"], 0)
        for mutation in ("schema", "role", "artifact_contract_sha256", "target_rva", "native_execution"):
            bad = copy.deepcopy(match)
            bad[mutation] = {"schema": 7, "role": "run-01", "artifact_contract_sha256": "0" * 64, "target_rva": 7, "native_execution": False}[mutation]
            with self.subTest(mutation=mutation), self.assertRaises(CONTRACT.ContractError):
                NORMALIZER.parse_native_log(framed(bad))

    def test_framing_requires_complete_lf_or_crlf_and_rejects_json_only(self) -> None:
        value = record(observed=CONTRACT.DISK_SHA256, result="match")
        payload = framed(value)
        self.assertEqual(NORMALIZER.parse_native_log(framed(value, crlf=True))["result"], "match")
        for bad in (payload[:-1], payload[:-2] + b"\r", json.dumps(value).encode("ascii") + b"\n", payload.replace(NORMALIZER._ACTIVE.encode(), b"Loaded-code attestation v8 active: bad"), payload.replace(NORMALIZER._ADMITTED.encode(), NORMALIZER._ADMITTED.encode() + b"\n" + NORMALIZER._ADMITTED.encode())):
            with self.subTest(length=len(bad)), self.assertRaises(CONTRACT.ContractError):
                NORMALIZER.parse_native_log(bad)

    def test_namespace_order_and_schema7_injection_refuse(self) -> None:
        value = record(observed=CONTRACT.DISK_SHA256, result="match")
        payload = framed(value)
        injected = payload.replace(b"[2026-08-31 12:00:00.001] [info]", b"[2026-08-31 12:00:00.000] [info] land-texture-observation-terminal-v7\n[2026-08-31 12:00:00.001] [info]")
        with self.assertRaises(CONTRACT.ContractError):
            NORMALIZER.parse_native_log(injected)
        reordered = payload.splitlines(keepends=True)
        reordered[0], reordered[1] = reordered[1], reordered[0]
        with self.assertRaises(CONTRACT.ContractError):
            NORMALIZER.parse_native_log(b"".join(reordered))

    def test_publish_is_owner_exclusive_and_collision_safe(self) -> None:
        value = record(observed=CONTRACT.DISK_SHA256, result="match")
        payload = framed(value)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            root.chmod(0o700)
            log = root / "raw.log"
            log.write_bytes(payload)
            log.chmod(0o600)
            output = root / "LoadedCodeTerminal.json"
            cmd = [sys.executable, "-I", str(TOOLS / "normalize_loaded_code_attestation_v8.py"), "--terminal", "--input", str(log), "--validate-only"]
            done = subprocess.run(cmd, capture_output=True, text=True, check=False)
            self.assertEqual(done.returncode, 0, done.stderr)
            publish = subprocess.run([sys.executable, "-I", str(TOOLS / "normalize_loaded_code_attestation_v8.py"), "--terminal", "--publish-validated", "--input", str(log), "--output", str(output)], input=done.stdout, capture_output=True, text=True, check=False)
            self.assertEqual(publish.returncode, 0, publish.stderr)
            self.assertEqual(stat.S_IMODE(output.stat().st_mode), 0o600)
            collision = subprocess.run([sys.executable, "-I", str(TOOLS / "normalize_loaded_code_attestation_v8.py"), "--terminal", "--publish-validated", "--input", str(log), "--output", str(output)], input=done.stdout, capture_output=True, text=True, check=False)
            self.assertNotEqual(collision.returncode, 0)

    def test_envelope_requires_external_plugin_digest(self) -> None:
        value = record(observed=CONTRACT.DISK_SHA256, result="match")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            root.chmod(0o700)
            log = root / "raw.log"
            log.write_bytes(framed(value))
            log.chmod(0o600)
            missing = subprocess.run(
                [sys.executable, "-I", str(TOOLS / "normalize_loaded_code_attestation_v8.py"), "--envelope", "--input", str(log), "--validate-only"],
                capture_output=True, text=True, check=False)
            self.assertNotEqual(missing.returncode, 0)
            digest = "a" * 64
            valid = subprocess.run(
                [sys.executable, "-I", str(TOOLS / "normalize_loaded_code_attestation_v8.py"), "--envelope", "--authenticated-plugin-sha256", digest, "--input", str(log), "--validate-only"],
                capture_output=True, text=True, check=False)
            self.assertEqual(valid.returncode, 0, valid.stderr)
            envelope = json.loads(valid.stdout)
            self.assertEqual(envelope["authenticated_plugin_sha256"], digest)
            self.assertEqual(envelope["artifact_contract_sha256"], CONTRACT.ARTIFACT_CONTRACT_SHA256)


if __name__ == "__main__":
    unittest.main()
