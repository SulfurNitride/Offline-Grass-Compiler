#!/usr/bin/env python3
"""Offline contract tests for the v3 LAND texture provenance diagnostic."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def _load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {name}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = _load(
    "land_contract_v3_provenance_test",
    TOOLS / "land_texture_selection_experiment_v3_provenance.py",
)
NORMALIZER = _load(
    "land_normalizer_v3_provenance_test",
    TOOLS / "normalize_land_texture_selection_v3_provenance.py",
)
RUNNER = _load(
    "land_runner_v3_provenance_test",
    TOOLS / "run_land_texture_selection_v3_provenance.py",
)


def _terminal(**overrides):
    spec, _ = CONTRACT.load_spec()
    record = {
        "schema": 2,
        "event": CONTRACT.TERMINAL_EVENT,
        "contract": CONTRACT.CONTRACT,
        "runtime_target": spec["runtime_target_label"],
        "fixture_sha256": spec["fixture_sha256"],
        "artifact_id": spec["artifact_binding"]["artifact_id"],
        "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
        "run_id": "run-01",
        "role": "run-01",
        "repetition": 1,
        "status": "refused",
        "observation_count": 0,
        "native_execution": True,
        "failure": CONTRACT.PROVENANCE_FAILURE,
        "case_index": 0,
        "point_index": 0,
        "id_relation": "other-nonzero-form-id",
        "source_relation": "single-fixture-source",
        "loaded_relation": "def-only",
        "def_fixture_mask": 7,
        "layer_fixture_mask": 7,
        "def_null_count": 0,
        "def_fixture_count": 3,
        "def_unexpected_count": 1,
        "layer_null_count": 3,
        "layer_fixture_count": 18,
        "layer_unexpected_count": 3,
    }
    record.update(overrides)
    return (json.dumps(record, separators=(",", ":")) + "\n").encode("ascii")


class LandTextureSelectionV3ProvenanceTests(unittest.TestCase):
    def test_frozen_v3_fixture_identity_is_unchanged(self) -> None:
        spec, digest = CONTRACT.load_spec()
        self.assertEqual(digest, "975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890")
        self.assertEqual(spec["artifact_binding"]["artifact_sha256"], CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(spec["artifact_binding"]["artifact_size"], 120978)
        self.assertEqual(CONTRACT.CONTRACT, "ogc-land-texture-selection-staging-v3-provenance")
        self.assertEqual(CONTRACT.point_case_mapping(spec)[-1], (12, 0))

    def test_classifier_exhausts_id_source_and_loaded_domains(self) -> None:
        expected = (0x801, 0x802, 0x803)
        for index, relation in enumerate(CONTRACT.ID_RELATIONS[:3]):
            result = CONTRACT.classify_provenance(
                case_index=0, point_index=0, returned_form_id=expected[index],
                expected_form_ids=expected, source_count=1,
                source_is_fixture=True, def_entries=("K0", "K1", None, "unexpected"),
                layer_entries=("unexpected",) * 24, returned_in_def=True,
                returned_in_layer=False,
            )
            self.assertEqual(result["id_relation"], relation)
        for form_id, relation in ((0, "zero-form-id"), (0x900, "other-nonzero-form-id")):
            result = CONTRACT.classify_provenance(
                case_index=0, point_index=0, returned_form_id=form_id,
                expected_form_ids=expected, source_count=1,
                source_is_fixture=True, def_entries=(None,) * 4,
                layer_entries=(None,) * 24, returned_in_def=False,
                returned_in_layer=False,
            )
            self.assertEqual(result["id_relation"], relation)
        for count, fixture, relation in (
            (0, False, "no-or-empty-source"),
            (1, True, "single-fixture-source"),
            (1, False, "single-nonfixture-source"),
            (2, False, "multiple-sources"),
        ):
            result = CONTRACT.classify_provenance(
                case_index=0, point_index=0, returned_form_id=0x900,
                expected_form_ids=expected, source_count=count,
                source_is_fixture=fixture, def_entries=(None,) * 4,
                layer_entries=(None,) * 24, returned_in_def=False,
                returned_in_layer=(relation == "layer-only"),
            )
            self.assertEqual(result["source_relation"], relation)
        for in_def, in_layer, relation in (
            (True, False, "def-only"), (False, True, "layer-only"),
            (True, True, "both"), (False, False, "neither"),
        ):
            def_entries = ("unexpected", None, None, None) if in_def else (None,) * 4
            layer_entries = ("unexpected",) + (None,) * 23 if in_layer else (None,) * 24
            result = CONTRACT.classify_provenance(
                case_index=0, point_index=0, returned_form_id=0x900,
                expected_form_ids=expected, source_count=1,
                source_is_fixture=True, def_entries=def_entries,
                layer_entries=layer_entries, returned_in_def=in_def,
                returned_in_layer=in_layer,
            )
            self.assertEqual(result["loaded_relation"], relation)

    def test_classifier_aggregates_exact_sizes_masks_and_point_mapping(self) -> None:
        result = CONTRACT.classify_provenance(
            case_index=6, point_index=6, returned_form_id=0x900,
            expected_form_ids=(0x801, 0x802, 0x803), source_count=1,
            source_is_fixture=False,
            def_entries=("K0", "K2", None, "unexpected"),
            layer_entries=("K1",) * 8 + ("K2",) * 8 + (None,) * 4 + ("unexpected",) * 4,
            returned_in_def=False, returned_in_layer=True,
        )
        self.assertEqual(result["def_fixture_mask"], 5)
        self.assertEqual((result["def_null_count"], result["def_fixture_count"], result["def_unexpected_count"]), (1, 2, 1))
        self.assertEqual((result["layer_null_count"], result["layer_fixture_count"], result["layer_unexpected_count"]), (4, 16, 4))
        for kwargs in (
            {"case_index": 0, "point_index": 1},
            {"case_index": 0, "point_index": 25},
        ):
            with self.assertRaises(CONTRACT.ContractError):
                CONTRACT.classify_provenance(
                    **kwargs, returned_form_id=0x900,
                    expected_form_ids=(0x801, 0x802, 0x803), source_count=1,
                    source_is_fixture=True, def_entries=(None,) * 4,
                    layer_entries=(None,) * 24, returned_in_def=False,
                    returned_in_layer=False,
                )
        with self.assertRaises(CONTRACT.ContractError):
            CONTRACT.classify_provenance(
                case_index=0, point_index=0, returned_form_id=0x900,
                expected_form_ids=(0x801, 0x802, 0x803), source_count=1,
                source_is_fixture=True, def_entries=(None,) * 3,
                layer_entries=(None,) * 24, returned_in_def=False,
                returned_in_layer=False,
            )

    def test_normalizer_accepts_only_bounded_provenance_terminal(self) -> None:
        self.assertEqual(len(NORMALIZER.FIXTURE_ADMISSION_FAILURES), 204)
        self.assertEqual(len(NORMALIZER.REFUSAL_FAILURES), 214)
        self.assertEqual(NORMALIZER.PROVENANCE_FAILURES, {CONTRACT.PROVENANCE_FAILURE})
        source = (ROOT / "src" / "LandTextureSelectionProbeV3Provenance.cpp").read_text()
        producer_codes = set(re.findall(r'"(fixture-[a-z0-9-]+-refused)"', source))
        self.assertEqual(producer_codes, NORMALIZER.FIXTURE_ADMISSION_FAILURES)
        outcome = NORMALIZER.detect_terminal(_terminal(), "run-01")
        self.assertEqual(outcome["failure"], CONTRACT.PROVENANCE_FAILURE)
        self.assertEqual(outcome["point_index"], 0)
        envelope = NORMALIZER.normalize_probe_log(_terminal())
        self.assertEqual(envelope["status"], "refused")
        self.assertEqual(envelope["observation_count"], 0)
        for key in CONTRACT.PROVENANCE_FIELDS:
            self.assertIn(key, outcome)

    def test_normalizer_rejects_loaded_membership_without_unexpected_count(self) -> None:
        for mutation in (
            {
                "loaded_relation": "def-only",
                "def_null_count": 1,
                "def_fixture_count": 3,
                "def_unexpected_count": 0,
            },
            {
                "loaded_relation": "layer-only",
                "layer_null_count": 6,
                "layer_fixture_count": 18,
                "layer_unexpected_count": 0,
            },
            {
                "loaded_relation": "both",
                "def_null_count": 1,
                "def_fixture_count": 3,
                "def_unexpected_count": 0,
                "layer_null_count": 6,
                "layer_fixture_count": 18,
                "layer_unexpected_count": 0,
            },
        ):
            with self.assertRaises(NORMALIZER.ContractError):
                NORMALIZER.detect_terminal(_terminal(**mutation))

    def test_normalizer_rejects_raw_identity_unknown_enums_and_bad_sums(self) -> None:
        for mutation in (
            {"id_relation": "raw-form-id-0x123456"},
            {"source_relation": "source=/private/file"},
            {"loaded_relation": "def-layer-maybe"},
            {"pointer": "0x1234"},
            {"def_unexpected_count": 2},
            {"case_index": 1},
        ):
            with self.assertRaises(NORMALIZER.ContractError):
                NORMALIZER.detect_terminal(_terminal(**mutation))
        for event in ("land-texture-observation-terminal-v2", "land-texture-observation-terminal-v3"):
            record = json.loads(_terminal())
            record["event"] = event
            with self.assertRaises(NORMALIZER.ContractError):
                NORMALIZER.detect_terminal((json.dumps(record) + "\n").encode("ascii"))
        generic = json.loads(_terminal())
        generic["failure"] = "unexpected-texture-pointer"
        generic.pop("case_index")
        for key in CONTRACT.PROVENANCE_FIELDS - {"case_index"}:
            generic.pop(key, None)
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal((json.dumps(generic) + "\n").encode("ascii"))

    def test_runner_shell_and_artifact_pair_are_distinct_and_isolated(self) -> None:
        env = RUNNER.environment_contract("run-01")
        self.assertEqual(env["GRASS_ORACLE_MODE"], CONTRACT.MODE)
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_CONTRACT"], CONTRACT.CONTRACT)
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v3-provenance-isolated.sh").read_text()
        old_shell = (ROOT / "scripts" / "run-oracle-land-texture-v3-isolated.sh").read_text()
        self.assertIn("validation-win-land-v3-provenance/GrassOracle.dll", shell)
        self.assertIn('native_lock="$runtime_private_root/.land-v2-native.lock"', shell)
        self.assertIn('gamescope_env=("${proton_env[@]}")', shell)
        self.assertIn('/usr/bin/bash "$headless_launcher"', shell)
        self.assertNotIn("env -i \"$gamescope", shell)
        self.assertIn('GRASS_ORACLE_MODE=land-texture-v3-provenance', shell)
        self.assertIn('land-texture-observation-terminal-v3-provenance', shell)
        self.assertIn('GRASS_ORACLE_MODE=land-texture-v3', old_shell)
        self.assertNotIn("detect_historical_terminal", shell)

    def test_current_source_has_fixed_fields_and_no_raw_identity_serialization(self) -> None:
        source = (ROOT / "src" / "LandTextureSelectionProbeV3Provenance.cpp").read_text()
        self.assertIn('kMode = "land-texture-v3-provenance"', source)
        self.assertIn('unexpected-texture-provenance', source)
        self.assertIn("defQuadTextures[quadrant]", source)
        self.assertIn("quadTextures[quadrant][layer]", source)
        self.assertNotIn('std::to_string(texture->GetFormID())', source)
        self.assertIn("AppendJsonString(output, ProvenanceIdName", source)
        cmake = (ROOT / "CMakeLists.txt").read_text()
        self.assertIn("src/LandTextureSelectionProbeV6.cpp", cmake)
        self.assertIn('VERSION 0.3.76', cmake)

    def test_v3_fixture_artifact_pin_remains_old_and_build_is_not_rewritten(self) -> None:
        dll = ROOT / "build" / "validation-win-land-v3" / "GrassOracle.dll"
        self.assertEqual(dll.stat().st_size, 1479168)
        self.assertEqual(hashlib.sha256(dll.read_bytes()).hexdigest(), "255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843")
        package = ROOT / "build" / "validation-win-land-v3" / "dist" / "GrassOracle-0.3.71.zip"
        self.assertTrue(package.is_file())

    def test_provenance_dll_and_package_pins_are_exact(self) -> None:
        dll = ROOT / "build" / "validation-win-land-v3-provenance" / "GrassOracle.dll"
        package = ROOT / "build" / "validation-win-land-v3-provenance" / "dist" / "GrassOracle-0.3.72.zip"
        self.assertEqual(dll.stat().st_mode & 0o777, 0o755)
        self.assertEqual(dll.stat().st_size, 1490944)
        self.assertEqual(hashlib.sha256(dll.read_bytes()).hexdigest(), "a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3")
        self.assertEqual(package.stat().st_size, 511061)
        self.assertEqual(hashlib.sha256(package.read_bytes()).hexdigest(), "cc9a229e966d3b22ed7a0e50295de96bfbea822a1dff0b251cccd07fef33eabb")
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v3-provenance-isolated.sh").read_text()
        self.assertIn("a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3", shell)


if __name__ == "__main__":
    unittest.main()
