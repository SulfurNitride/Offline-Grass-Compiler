"""Offline tests for the public LAND texture-selection experiment contract."""

from __future__ import annotations

import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]


def load_module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = load_module(
    ROOT / "tools" / "land_texture_selection_experiment.py",
    "land_texture_selection_experiment_tests",
)


class LandTextureSelectionExperimentTests(unittest.TestCase):
    def setUp(self) -> None:
        self.spec, self.digest = CONTRACT.load_spec()
        self.cases = {case["case_id"]: case for case in self.spec["cases"]}
        self.labels = {
            "base-only-zero-alpha": "K0",
            "null-texture-reference": None,
            "full-alpha": "K1",
            "single-vertex-alpha": "K2",
            "equal-layer-tie-forward": "K0",
            "equal-layer-tie-reversed-serialized-order": "K1",
            "quadrant-boundary-cross-five": ["K0", "K1", "K2", None, "K1"],
            "alpha-grid-boundary": ["K0", "K1", "K2", None, "K1"],
            "adjacent-cell-boundary": ["K1", "K2", None, "K0", "K1"],
            "duplicate-btxt-atxt": "K1",
            "duplicate-vtxt": "K2",
            "missing-land": None,
            "no-base-reference": None,
        }

    def _records(self, labels=None, runs=3):
        labels = self.labels if labels is None else labels
        records = []
        for repetition in range(1, runs + 1):
            for case in self.spec["cases"]:
                case_labels = labels[case["case_id"]]
                if not isinstance(case_labels, list):
                    case_labels = [case_labels]
                for point_ordinal, point in enumerate(case["request"]["points"]):
                    records.append({
                        "schema": CONTRACT.OBSERVATION_SCHEMA,
                        "event": CONTRACT.OBSERVATION_EVENT,
                        "runtime_target": self.spec["runtime_target_label"],
                        "fixture_sha256": self.digest,
                        "run_id": f"run-{repetition:02d}",
                        "repetition": repetition,
                        "case_id": case["case_id"],
                        "point_ordinal": point_ordinal,
                        "point_order": case["request"]["point_order"][point_ordinal],
                        "query_position": point,
                        "returned_label": case_labels[point_ordinal],
                    })
        return records

    def _payload(self, labels=None, records=None):
        if records is None:
            records = self._records(labels)
        return b"\n".join(
            json.dumps(record, sort_keys=True, separators=(",", ":")).encode("ascii")
            for record in records
        ) + b"\n"

    def test_canonical_spec_and_preflight_are_deterministic(self) -> None:
        self.assertEqual(
            self.digest,
            "c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180",
        )
        self.assertEqual(len(self.spec["cases"]), 13)
        self.assertEqual(
            CONTRACT.preflight(),
            {
                "schema": 1,
                "event": CONTRACT.EVENT,
                "status": "fixture-defined-native-observation-pending",
                "contract": CONTRACT.CONTRACT,
                "fixture_sha256": self.digest,
                "case_count": 13,
                "repetition_count": 3,
                "synthetic_labels": ["K0", "K1", "K2"],
                "native_execution": False,
                "production_sampler_changed": False,
            },
        )
        self.assertEqual(CONTRACT.preflight(), CONTRACT.preflight())
        self.assertEqual(CONTRACT.SPEC_PATH.read_bytes(), CONTRACT.SPEC_PATH.read_bytes())

    def test_positive_three_run_analysis_emits_only_bounded_decisions(self) -> None:
        result = CONTRACT.analyze_observations(self._payload())
        self.assertEqual(result["status"], "ready")
        self.assertEqual(result["case_count"], 13)
        self.assertEqual(result["observation_count"], 75)
        self.assertEqual(result["runs"], ["run-01", "run-02", "run-03"])
        self.assertFalse(result["native_execution"])
        self.assertFalse(result["production_sampler_changed"])
        classifications = {item["group"]: item["classification"] for item in result["decisions"]}
        self.assertEqual(classifications["base-vs-null-zero-alpha"], "distinguishable")
        self.assertEqual(classifications["alpha-consideration"], "label-changes")
        self.assertEqual(classifications["equal-layer-tie-order"], "serialized-order-sensitive")
        self.assertEqual(classifications["alpha-grid-boundary-ownership"], "three-point-vector-observed")
        self.assertEqual(classifications["quadrant-boundary-ownership"], "ordered-vector-observed")
        self.assertEqual(classifications["cell-boundary-ownership"], "ordered-vector-observed")
        self.assertEqual(classifications["ordered-five-point-vector"], "ordered-vector-observed")
        serialized = json.dumps(result, sort_keys=True)
        self.assertNotIn("FormID", serialized)
        self.assertNotIn("address", serialized)
        self.assertNotIn("path", serialized)

    def test_analyzer_can_report_ambiguous_without_guessing(self) -> None:
        labels = {case_id: "K0" for case_id in self.cases}
        labels["quadrant-boundary-cross-five"] = ["K0"] * 5
        labels["alpha-grid-boundary"] = ["K0"] * 5
        labels["adjacent-cell-boundary"] = ["K0"] * 5
        result = CONTRACT.analyze_observations(self._payload(labels))
        classifications = {item["group"]: item["classification"] for item in result["decisions"]}
        self.assertEqual(classifications["alpha-consideration"], "ambiguous")
        self.assertEqual(classifications["equal-layer-tie-order"], "same-label-under-reversal")
        self.assertEqual(classifications["alpha-grid-boundary-ownership"], "ambiguous")

    def test_duplicate_keys_and_malformed_json_refuse(self) -> None:
        record = self._records()[0]
        line = json.dumps(record, separators=(",", ":"))
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-duplicate-key"):
            CONTRACT._read_observations(
                (line[:-1] + ',"schema":1}').encode("ascii"), self.spec
            )
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-json-refused"):
            CONTRACT._read_observations(b"{not-json}\n", self.spec)
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-lines-refused"):
            CONTRACT._read_observations(b"\n", self.spec)

    def test_identity_version_and_extra_field_mutations_refuse(self) -> None:
        record = self._records()[0]
        for key, value, error in (
            ("schema", 2, "observation-version-refused"),
            ("event", "wrong", "observation-version-refused"),
            ("runtime_target", "other", "observation-identity-refused"),
            ("fixture_sha256", "0" * 64, "observation-identity-refused"),
        ):
            mutated = dict(record)
            mutated[key] = value
            with self.assertRaisesRegex(CONTRACT.ContractError, error):
                CONTRACT._read_observations(
                    self._payload(records=[mutated]), self.spec
                )
        mutated = dict(record)
        mutated["unexpected"] = False
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-fields-refused"):
            CONTRACT._read_observations(self._payload(records=[mutated]), self.spec)

    def test_run_repetition_case_and_label_mutations_refuse(self) -> None:
        record = self._records()[0]
        for key, value, error in (
            ("run_id", "machine-name", "observation-run-refused"),
            ("repetition", 0, "observation-repetition-refused"),
            ("case_id", "not-a-case", "observation-case-refused"),
            ("point_ordinal", 99, "observation-point-refused"),
            ("returned_label", "0x123456", "observation-label-refused"),
        ):
            mutated = dict(record)
            mutated[key] = value
            with self.assertRaisesRegex(CONTRACT.ContractError, error):
                CONTRACT._read_observations(
                    self._payload(records=[mutated]), self.spec
                )

    def test_position_order_and_coverage_mutations_refuse(self) -> None:
        record = self._records()[0]
        for key, value in (
            ("point_order", "+x"),
            ("query_position", {"x": "1", "y": "0", "z": "0"}),
        ):
            mutated = dict(record)
            mutated[key] = value
            with self.assertRaisesRegex(CONTRACT.ContractError, "observation-order-or-position-refused"):
                CONTRACT._read_observations(
                    self._payload(records=[mutated]), self.spec
                )
        records = self._records()
        records.pop()
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-(?:order|coverage)-refused"):
            CONTRACT._read_observations(self._payload(records=records), self.spec)

    def test_duplicate_nonstable_and_mixed_run_inputs_refuse(self) -> None:
        records = self._records()
        duplicate = records + [dict(records[0])]
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-duplicate"):
            CONTRACT._read_observations(self._payload(records=duplicate), self.spec)
        records[1]["returned_label"] = "K2"
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-nonstable"):
            CONTRACT._read_observations(self._payload(records=records), self.spec)
        records = self._records()
        records[0]["run_id"] = "run-04"
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-run-identity-refused"):
            CONTRACT._read_observations(self._payload(records=records), self.spec)

    def test_canonical_line_order_is_required(self) -> None:
        records = self._records()
        records[0], records[1] = records[1], records[0]
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-order-refused"):
            CONTRACT._read_observations(self._payload(records=records), self.spec)

    def test_oversize_and_held_spec_tamper_or_symlink_refuse(self) -> None:
        with self.assertRaisesRegex(CONTRACT.ContractError, "observation-size-refused"):
            CONTRACT._read_observations(b"x" * (CONTRACT.MAX_OBSERVATION_BYTES + 1), self.spec)
        payload = CONTRACT.SPEC_PATH.read_bytes()
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            tampered = directory / CONTRACT.SPEC_PATH.name
            tampered.write_bytes(payload.replace(b'"schema": 1', b'"schema": 2', 1))
            tampered.chmod(0o600)
            with mock.patch.object(CONTRACT, "SPEC_PATH", tampered):
                with self.assertRaisesRegex(CONTRACT.ContractError, "spec-(?:contract|hash)-refused"):
                    CONTRACT.load_spec()
            link = directory / "symlink.json"
            link.symlink_to(CONTRACT.SPEC_PATH)
            with mock.patch.object(CONTRACT, "SPEC_PATH", link):
                with self.assertRaises(CONTRACT.ContractError):
                    CONTRACT._read_held_file(link, CONTRACT.MAX_SPEC_BYTES)

    def test_public_contract_has_no_runtime_or_sampler_access(self) -> None:
        source = (ROOT / "tools" / "land_texture_selection_experiment.py").read_text()
        self.assertNotIn("GetLandTexture(", source)
        self.assertNotIn("subprocess", source)
        self.assertNotIn("Popen", source)
        self.assertNotIn("captures/private", source)
        self.assertNotIn("plugins.txt", source)


if __name__ == "__main__":
    unittest.main()
