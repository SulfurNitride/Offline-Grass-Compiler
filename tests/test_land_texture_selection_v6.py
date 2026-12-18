#!/usr/bin/env python3
"""Offline tests for v6 nested texture-set provenance."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = load("land_contract_v6_test", TOOLS / "land_texture_selection_experiment_v6.py")
GENERATOR = load("land_generator_v5_for_v6_test", TOOLS / "generate_land_texture_selection_fixture_v5.py")
NORMALIZER = load("land_normalizer_v6_test", TOOLS / "normalize_land_texture_selection_v6.py")
RUNNER = load("land_runner_v6_test", TOOLS / "run_land_texture_selection_v6.py")
V6_WRITER = load("land_v6_native_outcome_test", TOOLS / "write_land_texture_v6_native_outcome.py")


def identity(event: str, *, status: str = "refused", failure: str | None = None) -> dict:
    value = {
        "schema": 6,
        "event": event,
        "contract": CONTRACT.CONTRACT,
        "runtime_target": CONTRACT.RUNTIME_TARGET,
        "fixture_sha256": CONTRACT.SEMANTIC_FIXTURE_SHA256,
        "artifact_id": CONTRACT.ARTIFACT_ID,
        "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
        "run_id": "run-01",
        "role": "run-01",
        "repetition": 1,
        "status": status,
        "observation_count": 0 if status == "refused" else 25,
        "native_execution": True,
    }
    if failure is not None:
        value["failure"] = failure
    return value


class LandTextureSelectionV6Tests(unittest.TestCase):
    def test_v6_reuses_frozen_v5_fixture_exactly(self):
        spec, digest = CONTRACT.load_spec()
        artifact = GENERATOR.build_fixture().bytes
        self.assertEqual(digest, CONTRACT.SEMANTIC_FIXTURE_SHA256)
        self.assertEqual(len(artifact), 121242)
        self.assertEqual(hashlib.sha256(artifact).hexdigest(), CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(spec["artifact_binding"]["artifact_size"], 121242)
        self.assertEqual(spec["artifact_binding"]["artifact_id"], CONTRACT.ARTIFACT_ID)
        self.assertEqual(spec["artifact_binding"]["plugin_name"], CONTRACT.PLUGIN_NAME)

    def test_shared_classifier_exhausts_pointer_id_source_categories(self):
        self.assertEqual(
            CONTRACT.classify_nested_source(
                array_present=True, source_count=1,
                first_source_is_fixture=False, first_source_present=False),
            "no-or-empty-source")
        self.assertEqual(
            CONTRACT.classify_nested_source(
                array_present=True, source_count=1,
                first_source_is_fixture=False, first_source_present=True),
            "single-nonfixture-source")
        self.assertEqual(
            CONTRACT.classify_nested_source(
                array_present=False, source_count=0,
                first_source_is_fixture=False, first_source_present=False),
            "no-or-empty-source")
        for pointer, id_value in zip(("T0", "T1", "T2"), (0x804, 0x805, 0x806)):
            result = CONTRACT.classify_nested_provenance(
                pointer_relation=pointer, nested_form_id=id_value,
                source_relation="single-fixture-source")
            self.assertNotIn("failure", result)
        expected = {
            0: "zero-form-id", 0x804: "equals-T0-form-id",
            0x805: "equals-T1-form-id", 0x806: "equals-T2-form-id",
            0x999: "other-nonzero-form-id",
        }
        for nested_id, expected_relation in expected.items():
            for source in CONTRACT.NESTED_SOURCE_RELATIONS:
                result = CONTRACT.classify_nested_provenance(
                    pointer_relation="other", nested_form_id=nested_id,
                    source_relation=source)
                self.assertEqual(result["nested_pointer_relation"], "other")
                self.assertEqual(result["nested_id_relation"], expected_relation)
                self.assertEqual(result["nested_source_relation"], source)
                self.assertNotIn("failure", result)

    def test_pointer_consistency_invariant_is_closed(self):
        for pointer, wrong_id in (("T0", 0x805), ("T1", 0), ("T2", 0x804)):
            result = CONTRACT.classify_nested_provenance(
                pointer_relation=pointer, nested_form_id=wrong_id,
                source_relation="single-fixture-source")
            self.assertEqual(result["failure"], CONTRACT.NESTED_INVARIANT_FAILURE)
        result = CONTRACT.classify_nested_provenance(
            pointer_relation="T0", nested_form_id=0x804,
            source_relation="no-or-empty-source")
        self.assertEqual(result["failure"], CONTRACT.NESTED_INVARIANT_FAILURE)
        with self.assertRaises(CONTRACT.ContractError):
            CONTRACT.classify_nested_provenance(
                pointer_relation="invalid", nested_form_id=0,
                source_relation="no-or-empty-source")

    def test_native_equivalent_null_direct_and_anonymous_branches(self):
        self.assertEqual(
            CONTRACT.classify_texture_result(
                returned_present=False, returned_form_id=None,
                returned_source_relation="no-or-empty-source"),
            {"label": None, "identity_relation": "no-texture"})
        for index, label in enumerate(("T0", "T1", "T2")):
            result = CONTRACT.classify_nested_provenance(
                pointer_relation=label, nested_form_id=0x804 + index,
                source_relation="single-fixture-source")
            self.assertNotIn("failure", result)
        result = CONTRACT.classify_texture_result(
            returned_present=True, returned_form_id=0,
            returned_source_relation="no-or-empty-source",
            nested_pointer_relation="other", nested_form_id=0,
            nested_source_relation="multiple-sources")
        self.assertEqual(result["failure"], CONTRACT.NESTED_FAILURE)
        self.assertEqual(result["nested_source_relation"], "multiple-sources")
        self.assertEqual(
            CONTRACT.classify_texture_result(
                returned_present=True, returned_form_id=0,
                returned_source_relation="no-or-empty-source")["failure"],
            "unexpected-texture-provenance-anonymous-texture-set-null-refused")

    def test_nested_terminal_normalizes_and_rejects_cross_version_or_raw_fields(self):
        terminal = identity(CONTRACT.TERMINAL_EVENT, failure=CONTRACT.NESTED_FAILURE)
        terminal.update({
            "case_index": 2, "point_index": 2,
            "nested_pointer_relation": "other",
            "nested_id_relation": "zero-form-id",
            "nested_source_relation": "no-or-empty-source",
        })
        payload = (json.dumps(terminal, separators=(",", ":")) + "\n").encode()
        outcome = NORMALIZER.detect_terminal(payload, "run-01")
        self.assertEqual(outcome["failure"], CONTRACT.NESTED_FAILURE)
        self.assertEqual(outcome["point_index"], 2)
        bad = dict(terminal, pointer="0x1234")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal((json.dumps(bad) + "\n").encode())
        old = dict(terminal, schema=5, event="land-texture-observation-terminal-v5")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal((json.dumps(old) + "\n").encode())
        generic = identity(CONTRACT.TERMINAL_EVENT, failure="fixture-contract-refused")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.normalize_probe_log(
                (json.dumps(generic, separators=(",", ":")) + "\n").encode())
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.normalize_refused_probe_log(
                (json.dumps(generic, separators=(",", ":")) + "\n").encode(),
                "run-01")

    def test_complete_log_accepts_native_null_observation(self):
        spec, _ = CONTRACT.load_spec()
        observations = []
        point_index = 0
        for case in spec["cases"]:
            for ordinal, point in enumerate(case["request"]["points"]):
                observations.append({
                    "schema": 6, "event": CONTRACT.OBSERVATION_EVENT,
                    "contract": CONTRACT.CONTRACT,
                    "runtime_target": CONTRACT.RUNTIME_TARGET,
                    "fixture_sha256": CONTRACT.SEMANTIC_FIXTURE_SHA256,
                    "artifact_id": CONTRACT.ARTIFACT_ID,
                    "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
                    "run_id": "run-01", "repetition": 1,
                    "case_id": case["case_id"], "point_ordinal": ordinal,
                    "point_order": case["request"]["point_order"][ordinal],
                    "query_position": point,
                    "returned_label": None if point_index == 0 else "K0",
                    "identity_relation": "no-texture" if point_index == 0 else "direct-form",
                })
                point_index += 1
        terminal = identity(CONTRACT.TERMINAL_EVENT, status="complete")
        payload = "\n".join(json.dumps(item, separators=(",", ":")) for item in observations + [terminal]) + "\n"
        normalized = NORMALIZER.normalize_probe_log(payload.encode())
        self.assertEqual(normalized["status"], "complete")
        self.assertEqual(normalized["observation_count"], 25)
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / "complete.log"
            source.write_bytes(payload.encode())
            validated = subprocess.run(
                ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                 "--input", str(source), "--validate-only"],
                capture_output=True, check=False)
            self.assertEqual(validated.returncode, 0, validated.stderr.decode())
            cli_normalized = json.loads(validated.stdout)
            self.assertEqual(cli_normalized["status"], "complete")
            self.assertEqual(cli_normalized["observation_count"], 25)

    def test_runner_is_v6_only_shared_lock_and_v5_artifact_bound(self):
        env = RUNNER.environment_contract("run-01")
        self.assertEqual(env["GRASS_ORACLE_MODE"], "land-texture-v6")
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID"], CONTRACT.ARTIFACT_ID)
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256"], CONTRACT.ARTIFACT_SHA256)
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v6-isolated.sh").read_text()
        self.assertIn(".land-v2-native.lock", shell)
        self.assertIn("land-texture-observation-terminal-v6", shell)
        self.assertIn("validation-win-land-v6/GrassOracle.dll", shell)
        self.assertIn("write_land_texture_v6_native_outcome.py", shell)
        self.assertIn(
            f'native_outcome_writer_sha256="{hashlib.sha256((TOOLS / "write_land_texture_v6_native_outcome.py").read_bytes()).hexdigest()}"',
            shell)
        self.assertIn("observer-land-v6-finalization.sh", shell)
        finalizer = (ROOT / "scripts" / "observer-land-v6-finalization.sh").read_text()
        self.assertIn("valid-terminal-refused", finalizer)
        self.assertIn("--refusal-envelope", finalizer)
        self.assertLess(
            finalizer.index('--terminal'),
            finalizer.index('--refusal-envelope'))
        self.assertLess(
            finalizer.index('--publish-validated --output "${terminal_json_path}"'),
            finalizer.rindex('observer_native_outcome_set_v6_diagnostic_refused'))
        self.assertNotIn("run_land_texture_selection_v5.py", shell)
        self.assertNotIn("normalize_land_texture_selection_v5.py", shell)
        self.assertIn('GRASS_ORACLE_LAND_TEXTURE_PLUGIN=OgcLandTextureSelectionFixtureV5.esp', shell)

    def test_dedicated_v6_dll_and_package_pins_are_exact(self):
        dll = ROOT / "build" / "validation-win-land-v6" / "GrassOracle.dll"
        package = ROOT / "build" / "validation-win-land-v6" / "dist" / "GrassOracle-0.3.75.zip"
        self.assertEqual(dll.stat().st_mode & 0o777, 0o755)
        self.assertEqual(dll.stat().st_size, 1485312)
        self.assertEqual(hashlib.sha256(dll.read_bytes()).hexdigest(), "568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a")
        self.assertEqual(package.stat().st_mode & 0o777, 0o644)
        self.assertEqual(package.stat().st_size, 509952)
        self.assertEqual(hashlib.sha256(package.read_bytes()).hexdigest(), "e6042b880e754beab94244f4dd223d3a0e43e7644add1bbd36839aedaffd6443")
        with zipfile.ZipFile(package) as archive:
            self.assertEqual(archive.namelist(), ["SKSE/", "SKSE/Plugins/", "SKSE/Plugins/GrassOracle.dll"])
            self.assertEqual(hashlib.sha256(archive.read("SKSE/Plugins/GrassOracle.dll")).hexdigest(), "568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a")
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v6-isolated.sh").read_text()
        self.assertIn('dll_sha256="568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a"', shell)

    def test_publication_cli_is_exercised_with_owner_only_exclusive_output(self):
        terminal = identity(CONTRACT.TERMINAL_EVENT, failure=CONTRACT.NESTED_FAILURE)
        terminal.update({
            "case_index": 2, "point_index": 2,
            "nested_pointer_relation": "other",
            "nested_id_relation": "zero-form-id",
            "nested_source_relation": "no-or-empty-source",
        })
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / "input.log"
            source.write_text("\n".join((
                "[info] LAND texture v6 probe active: runtime=1.6.1170.0 contract=ogc-land-texture-selection-staging-v6 artifact=ogc-land-texture-selection-probe-v6 size=121242 run=run-01",
                "[info] LAND texture v6 probe admitted lifecycle gate; waiting for main menu",
                "[info] " + json.dumps(terminal, separators=(",", ":")),
            )) + "\n")
            validated = subprocess.run(
                ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                 "--terminal", "--input", str(source), "--validate-only"],
                capture_output=True, check=False)
            self.assertEqual(validated.returncode, 0, validated.stderr.decode())
            envelope_validated = subprocess.run(
                ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                 "--refusal-envelope", "--input", str(source),
                 "--expected-run", "run-01", "--validate-only"],
                capture_output=True, check=False)
            self.assertEqual(envelope_validated.returncode, 0, envelope_validated.stderr.decode())
            with tempfile.TemporaryDirectory() as output_temporary:
                output = Path(output_temporary)
                terminal_destination = output / "LandTerminal.json"
                envelope_destination = output / "LandEnvelope.json"
                for destination, payload in (
                    (terminal_destination, validated.stdout),
                    (envelope_destination, envelope_validated.stdout),
                ):
                    published = subprocess.run(
                        ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                         "--publish-validated", "--output", str(destination)],
                        input=payload, capture_output=True, check=False)
                    self.assertEqual(published.returncode, 0, published.stderr.decode())
                    self.assertEqual(destination.read_bytes(), payload)
                    self.assertEqual(destination.stat().st_mode & 0o777, 0o600)
                    collision = subprocess.run(
                        ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                         "--publish-validated", "--output", str(destination)],
                        input=payload, capture_output=True, check=False)
                    self.assertEqual(collision.returncode, 2)
                    self.assertEqual(destination.read_bytes(), payload)

                generic = identity(CONTRACT.TERMINAL_EVENT, failure="fixture-contract-refused")
                generic_source = output / "generic-refusal.log"
                generic_source.write_text(
                    "[info] " + json.dumps(generic, separators=(",", ":")) + "\n",
                    encoding="ascii")
                generic_refused = subprocess.run(
                    ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                     "--input", str(generic_source), "--validate-only"],
                    capture_output=True, check=False)
                self.assertEqual(generic_refused.returncode, 2)

                malformed = dict(terminal, nested_pointer_relation="private-pointer")
                malformed_source = output / "malformed.log"
                malformed_source.write_text(
                    "[info] " + json.dumps(malformed, separators=(",", ":")) + "\n",
                    encoding="ascii")
                malformed_output = output / "malformed-output.json"
                refused = subprocess.run(
                    ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v6.py"),
                     "--refusal-envelope", "--input", str(malformed_source),
                     "--expected-run", "run-01", "--validate-only"],
                    capture_output=True, check=False)
                self.assertEqual(refused.returncode, 2)
                self.assertFalse(malformed_output.exists())

    def test_valid_refusal_uses_v6_outcome_reason_and_nonzero_lifecycle_result(self):
        terminal = identity(CONTRACT.TERMINAL_EVENT, failure=CONTRACT.NESTED_FAILURE)
        terminal.update({
            "case_index": 2, "point_index": 2,
            "nested_pointer_relation": "other",
            "nested_id_relation": "zero-form-id",
            "nested_source_relation": "no-or-empty-source",
        })

        def raw_log(value: dict) -> str:
            return "\n".join((
                "[info] LAND texture v6 probe active: runtime=1.6.1170.0 contract=ogc-land-texture-selection-staging-v6 artifact=ogc-land-texture-selection-probe-v6 size=121242 run=run-01",
                "[info] LAND texture v6 probe admitted lifecycle gate; waiting for main menu",
                "[info] " + json.dumps(value, separators=(",", ":")),
            )) + "\n"

        def run_finalizer(directory: Path, expected_status: int) -> dict:
            process_lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
            lifecycle = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
            finalizer = ROOT / "scripts" / "observer-land-v6-finalization.sh"
            command = f"""
set -euo pipefail
source {shlex.quote(str(process_lifecycle))}
source {shlex.quote(str(lifecycle))}
source {shlex.quote(str(finalizer))}
capture_directory={shlex.quote(str(directory))}
raw_log={shlex.quote(str(directory / "GrassOracle.raw.log"))}
normalizer={shlex.quote(str(TOOLS / "normalize_land_texture_selection_v6.py"))}
role=run-01
terminal_json={shlex.quote(str(directory / "LandTerminal.json"))}
cleanup() {{ return 0; }}
observer_finalize_runtime_root_retained() {{ return 0; }}
native_outcome_writer={shlex.quote(str(TOOLS / "write_land_texture_v6_native_outcome.py"))}
native_outcome_writer_sha256={hashlib.sha256((TOOLS / "write_land_texture_v6_native_outcome.py").read_bytes()).hexdigest()}
exec {{capture_directory_fd}}<"${{capture_directory}}"
capture_directory_device="$(stat -Lc '%d' /proc/self/fd/${{capture_directory_fd}})"
capture_directory_inode="$(stat -Lc '%i' /proc/self/fd/${{capture_directory_fd}})"
OBSERVER_NATIVE_OUTCOME_ENABLED=1
runner_final_success=0
observer_finalize_land_v6_terminal
"""
            result = subprocess.run(["bash", "-c", command], capture_output=True, text=True)
            self.assertEqual(result.returncode, expected_status, result.stderr)
            return result

        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            (directory / "GrassOracle.raw.log").write_text(raw_log(terminal), encoding="ascii")
            run_finalizer(directory, 1)
            outcome = json.loads((directory / V6_WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(outcome["stage"], "terminal")
            self.assertEqual(outcome["status"], "failed")
            self.assertEqual(outcome["reason"], "valid-terminal-refused")
            self.assertEqual(outcome["body_status"], 1)
            self.assertEqual(outcome["cleanup_status"], 0)
            self.assertEqual(outcome["retention_status"], 0)
            self.assertEqual((directory / V6_WRITER.ARTIFACT_NAME).stat().st_mode & 0o777, 0o600)
            terminal_output = json.loads((directory / "LandTerminal.json").read_text())
            envelope_output = json.loads((directory / "LandEnvelope.json").read_text())
            self.assertEqual(terminal_output["status"], "refused")
            self.assertEqual(envelope_output["status"], "refused")
            self.assertEqual(envelope_output["observation_count"], 0)

        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            malformed = dict(terminal, nested_pointer_relation="private-pointer")
            (directory / "GrassOracle.raw.log").write_text(raw_log(malformed), encoding="ascii")
            run_finalizer(directory, 1)
            self.assertFalse((directory / "LandTerminal.json").exists())
            self.assertFalse((directory / "LandEnvelope.json").exists())
            outcome = json.loads((directory / V6_WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(outcome["stage"], "native-log")
            self.assertEqual(outcome["reason"], "native-log-refused")
            self.assertEqual(outcome["status"], "failed")

        invalid_inputs = (
            dict(terminal, schema=5, event="land-texture-observation-terminal-v5"),
            dict(terminal, case_index=1),
            dict(terminal, pointer="private-pointer"),
        )
        for invalid in invalid_inputs:
            with tempfile.TemporaryDirectory() as temporary:
                directory = Path(temporary)
                (directory / "GrassOracle.raw.log").write_text(
                    raw_log(invalid), encoding="ascii")
                run_finalizer(directory, 1)
                self.assertFalse((directory / "LandTerminal.json").exists())
                self.assertFalse((directory / "LandEnvelope.json").exists())

    def test_dedicated_artifact_and_cpp_ctest_are_wired(self):
        cmake = (ROOT / "CMakeLists.txt").read_text()
        self.assertIn("VERSION 0.3.76", cmake)
        self.assertIn("src/LandTextureSelectionProbeV6.cpp", cmake)
        self.assertIn("src/NestedLandTextureProvenance.cpp", cmake)
        self.assertIn("grass_oracle_nested_land_texture_provenance_tests", cmake)
        source = (ROOT / "src" / "LandTextureSelectionProbeV6.cpp").read_text()
        self.assertIn("ClassifyNestedLandTextureProvenance", source)
        helper = (ROOT / "src" / "NestedLandTextureProvenance.h").read_text()
        self.assertIn("ClassifyNestedSourceRelation", helper)
        self.assertIn("firstSource != nullptr", source)
        self.assertIn('schema\\":6', source)
        self.assertNotIn("std::to_string(texture->textureSet->GetFormID())", source)


if __name__ == "__main__":
    unittest.main()
