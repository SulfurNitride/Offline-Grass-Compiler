"""Offline tests for the separately gated v2 native probe boundary."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace
from unittest.mock import patch
import unittest


ROOT = Path(__file__).resolve().parents[1]


def load_module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = load_module(
    ROOT / "tools" / "land_texture_selection_experiment_v2.py",
    "land_texture_selection_experiment_v2_native_contract_tests",
)
NORMALIZER = load_module(
    ROOT / "tools" / "normalize_land_texture_selection_v2.py",
    "land_texture_selection_v2_normalizer_tests",
)
RUNNER = load_module(
    ROOT / "tools" / "run_land_texture_selection_v2.py",
    "land_texture_selection_v2_runner_tests",
)
GENERATOR = load_module(
    ROOT / "tools" / "generate_land_texture_selection_fixture_v2.py",
    "land_texture_selection_v2_generator_tests",
)


def run_records(repetition: int, label: object = "K0") -> list[dict[str, object]]:
    spec, _ = CONTRACT.load_spec()
    rows: list[dict[str, object]] = []
    for case in spec["cases"]:
        for ordinal, point in enumerate(case["request"]["points"]):
            rows.append({
                "schema": 2,
                "event": CONTRACT.OBSERVATION_EVENT,
                "contract": CONTRACT.CONTRACT,
                "runtime_target": spec["runtime_target_label"],
                "fixture_sha256": spec["fixture_sha256"],
                "artifact_id": CONTRACT.ARTIFACT_ID,
                "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
                "run_id": f"run-{repetition:02d}",
                "repetition": repetition,
                "case_id": case["case_id"],
                "point_ordinal": ordinal,
                "point_order": case["request"]["point_order"][ordinal],
                "query_position": point,
                "returned_label": label,
            })
    return rows


def run_payload(repetition: int, label: object = "K0") -> bytes:
    rows = run_records(repetition, label)
    spec, _ = CONTRACT.load_spec()
    rows.append({
        "schema": 2,
        "event": NORMALIZER.TERMINAL_EVENT,
        "contract": CONTRACT.CONTRACT,
        "runtime_target": spec["runtime_target_label"],
        "fixture_sha256": spec["fixture_sha256"],
        "artifact_id": CONTRACT.ARTIFACT_ID,
        "artifact_sha256": CONTRACT.ARTIFACT_SHA256,
        "run_id": f"run-{repetition:02d}",
        "role": f"run-{repetition:02d}",
        "repetition": repetition,
        "status": "complete",
        "observation_count": 25,
        "native_execution": True,
    })
    return ("\n".join(
        json.dumps(row, sort_keys=True, separators=(",", ":")) for row in rows
    ) + "\n").encode("ascii")


class NativeLandTextureSelectionStagingTests(unittest.TestCase):
    def test_validation_and_exclusive_publication_failures_are_distinct(self) -> None:
        normalizer_path = ROOT / "tools" / "normalize_land_texture_selection_v2.py"
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            raw = root / "raw.log"
            raw.write_bytes(run_payload(1))
            validated = subprocess.run(
                [
                    "python3", "-I", str(normalizer_path), "--terminal",
                    "--input", str(raw), "--expected-run", "run-01",
                    "--validate-only",
                ],
                capture_output=True,
                check=False,
            )
            self.assertEqual(validated.returncode, 0, validated.stderr.decode())
            self.assertEqual(
                validated.stdout,
                NORMALIZER.canonical_json(NORMALIZER.detect_terminal(raw.read_bytes(), "run-01")),
            )

            malformed = root / "malformed.log"
            lines = run_payload(1).decode("ascii").splitlines()
            lines[0], lines[1] = lines[1], lines[0]
            malformed.write_text("\n".join(lines) + "\n", encoding="ascii")
            refused = subprocess.run(
                [
                    "python3", "-I", str(normalizer_path), "--input", str(malformed),
                    "--validate-only",
                ],
                capture_output=True,
                check=False,
            )
            self.assertEqual(refused.returncode, 2)
            self.assertEqual(refused.stdout, b"")

            published = root / "published.json"
            published.write_bytes(b"publication-sentinel\n")
            collision = subprocess.run(
                [
                    "python3", "-I", str(normalizer_path), "--publish-validated",
                    "--output", str(published),
                ],
                input=validated.stdout,
                capture_output=True,
                check=False,
            )
            self.assertEqual(collision.returncode, 2)
            self.assertEqual(published.read_bytes(), b"publication-sentinel\n")

    def test_one_run_normalizes_and_exact_three_runs_analyze_as_native(self) -> None:
        payload = run_payload(1).decode("ascii")
        mixed_log = (
            "[2026-08-28 00:00:00.000] [info] unrelated startup text\n"
            "[2026-08-28 00:00:00.001] [info] {\"event\":\"other-plugin\","
            "\"path\":\"/private/should-not-cross\"}\n"
            "[2026-08-28 00:00:00.002] [info] "
            "LAND texture v2 probe admitted lifecycle gate; waiting for main menu\n"
            "[2026-08-28 00:00:00.003] [info] "
            "LAND texture v2 probe active: runtime=1.6.1170.0 "
            "contract=ogc-land-texture-selection-staging-v2 "
            "artifact=ogc-land-texture-selection-plugin-v2 size=120978 run=run-01\n"
            "\n" + payload +
            "[2026-08-28 00:00:00.004] [info] unrelated shutdown text\n"
            "[2026-08-28 00:00:00.005] [info] "
            "LAND texture v2 probe admitted lifecycle gate; waiting for main menu\n"
        ).encode("ascii")
        one = NORMALIZER.normalize_probe_log(mixed_log)
        self.assertEqual(one["observation_count"], 25)
        self.assertTrue(one["native_execution"])
        self.assertNotIn(b"/private/should-not-cross", NORMALIZER.canonical_json(one))
        combined = NORMALIZER.combine_runs(
            NORMALIZER.normalize_probe_log(run_payload(index))
            for index in range(1, 4)
        )
        result = CONTRACT.analyze_observations(NORMALIZER.canonical_json(combined))
        self.assertTrue(result["native_execution"])
        self.assertEqual(result["evidence_origin"], "native-held-observation")
        self.assertEqual(result["observation_count"], 75)
        self.assertEqual(result["case_decisions"][0]["classification"], "stable-observed-label")
        self.assertEqual(result["group_decisions"][0]["classification"], "stable-observed-labels")
        self.assertFalse(result["decision"]["engine_rule_inferred"])

    def test_normalizer_rejects_partial_duplicate_reordered_mixed_and_private_rows(self) -> None:
        valid = json.loads(run_payload(1).decode("ascii").splitlines()[0])
        partial_lines = run_payload(1).decode("ascii").splitlines()
        cases = [
            ("\n".join(partial_lines[:-1]) + "\n").encode("ascii"),
            run_payload(1) + run_payload(1),
        ]
        reordered = run_payload(1).decode("ascii").splitlines()
        reordered[0], reordered[1] = reordered[1], reordered[0]
        cases.append(("\n".join(reordered) + "\n").encode("ascii"))
        private = dict(valid)
        private["address"] = "0xprivate"
        rows = run_payload(1).decode("ascii").splitlines()
        rows[0] = json.dumps(private, sort_keys=True, separators=(",", ":"))
        cases.append(("\n".join(rows) + "\n").encode("ascii"))
        mixed = run_payload(1).decode("ascii").replace('"run_id":"run-01"', '"run_id":"run-02"', 1)
        cases.append(mixed.encode("ascii"))
        cases.extend([
            (
                "LAND texture v2 probe active: runtime=1.6.1170.1 "
                "contract=ogc-land-texture-selection-staging-v2 "
                "artifact=ogc-land-texture-selection-plugin-v2 size=120978 run=run-01\n"
                + run_payload(1).decode("ascii")
            ).encode("ascii"),
            (
                "{\"schema\":1,\"event\":\"land-texture-observation-v1\"}\n"
                + run_payload(1).decode("ascii")
            ).encode("ascii"),
            (
                "land-texture-observation-v2 malformed\n"
                + run_payload(1).decode("ascii")
            ).encode("ascii"),
            (
                "LAND texture v2 probe refused: artifact size is not exact\n"
                + run_payload(1).decode("ascii")
            ).encode("ascii"),
        ])
        for payload in cases:
            with self.subTest(payload=payload[:24]):
                with self.assertRaises(ValueError):
                    NORMALIZER.normalize_probe_log(payload)

    def test_native_analyzer_rejects_v1_and_native_execution_is_not_false(self) -> None:
        with self.assertRaises(ValueError):
            CONTRACT.analyze_observations(b'{"schema":1,"event":"land-texture-observation"}\n')
        result = CONTRACT.analyze_observations(
            b"\n".join(
                json.dumps(row, sort_keys=True, separators=(",", ":")).encode("ascii")
                for repetition in range(1, 4)
                for row in run_records(repetition)
            ) + b"\n"
        )
        self.assertFalse(result["native_execution"])

    def test_preflight_and_transactional_stage_only_are_offline(self) -> None:
        fixture = GENERATOR.build_fixture()
        preflight = RUNNER.preflight(None, None)
        self.assertEqual(preflight["artifact_sha256"], CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(preflight["runtime_version_requirement"], "1.6.1170.0")
        self.assertFalse(preflight["launch_performed"])
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            overlay = root / "overlay"
            overlay.mkdir(mode=0o700)
            (overlay / "Data" / "SKSE" / "Plugins").mkdir(
                mode=0o700, parents=True
            )
            dll = root / "GrassOracle.dll.source"
            dll.write_bytes(b"project-owned synthetic DLL test double")
            dll.chmod(0o600)
            expected = hashlib.sha256(dll.read_bytes()).hexdigest()
            result = RUNNER.stage(overlay, dll, expected)
            self.assertEqual(result["status"], "staged-no-launch")
            self.assertEqual(
                result["stage_layout"],
                "Data/OgcLandTextureSelectionFixtureV2.esp + "
                "Data/SKSE/Plugins/GrassOracle.dll",
            )
            self.assertEqual(
                (overlay / "Data" / RUNNER.ESP_NAME).read_bytes(), fixture.bytes
            )
            self.assertEqual(
                (overlay / "Data" / "SKSE" / "Plugins" / RUNNER.DLL_NAME).read_bytes(),
                dll.read_bytes(),
            )
            with self.assertRaises(ValueError):
                RUNNER.stage(overlay, dll, expected)
            self.assertEqual(
                (overlay / "Data" / RUNNER.ESP_NAME).read_bytes(), fixture.bytes
            )

    def test_stage_destination_rejects_post_open_identity_substitution(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            overlay = Path(temporary) / "overlay"
            overlay.mkdir(mode=0o700)
            info = overlay.stat()
            mismatched = SimpleNamespace(
                st_mode=info.st_mode,
                st_uid=info.st_uid,
                st_dev=info.st_dev,
                st_ino=info.st_ino + 1,
            )
            with patch.object(RUNNER.os, "fstat", return_value=mismatched):
                with self.assertRaises(ValueError):
                    RUNNER._safe_parent(overlay)

    def test_native_source_is_separate_opt_in_and_contains_closed_identity(self) -> None:
        source = (ROOT / "src" / "LandTextureSelectionProbe.cpp").read_text()
        plugin = (ROOT / "src" / "Plugin.cpp").read_text()
        self.assertIn('"land-texture-v2"', source)
        self.assertIn(CONTRACT.SEMANTIC_FIXTURE_SHA256, source)
        self.assertIn(CONTRACT.ARTIFACT_SHA256, source)
        self.assertIn('GetLandTexture(RE::NiPoint3', source)
        self.assertIn("CenterOnCell", source)
        self.assertIn('GRASS_ORACLE_LAND_TEXTURE_ROLE', source)
        self.assertIn("IsMenuOpen(RE::MainMenu::MENU_NAME)", source)
        self.assertIn("g_lifecycleRegistered", source)
        self.assertIn("QueueTick();", source)
        self.assertIn("version.patch() == 1170", plugin)
        self.assertIn("version.build() == 0", plugin)
        self.assertIn('"land-texture-v6"', plugin)
        self.assertNotIn("captures/private", source)
        self.assertNotIn("GetEnvironmentVariableA(\n            \"PATH\"", source)


if __name__ == "__main__":
    unittest.main()
