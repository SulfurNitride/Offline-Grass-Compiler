"""Offline contract tests for the schema-25 triad evidence plan."""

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


CONTRACT = load_module(ROOT / "tools" / "schema25_owner_rotation_branch_contract.py", "schema25_branch_contract_tests")


class Schema25BranchContractTests(unittest.TestCase):
    def setUp(self) -> None:
        self.spec, self.digest = CONTRACT.load_spec()

    def test_exact_closed_plan_and_preflight(self) -> None:
        self.assertEqual(self.digest, "095cc0a4d5d1ccb4a7f5d12eed2a29df6c0c1bf117d59343ad553629a94a2084")
        self.assertEqual(self.spec["capture_schema"], 25)
        self.assertEqual(self.spec["branches"], ["m00", "m11", "m22"])
        self.assertEqual(self.spec["candidate_family"], ["reciprocal-largest-diagonal", "inverse-scale-largest-diagonal", "standard-divide", "standard-final-only", "transposed-reciprocal", "global-negation", "reassociated-term"])
        self.assertEqual(self.spec["repetition_count"], 3)
        self.assertTrue(self.spec["control_last"])
        self.assertEqual(CONTRACT.preflight()["status"], "schema25-contract-defined-native-prerequisite-pending")
        self.assertFalse(CONTRACT.preflight()["production_integration"])

    def test_role_alias_and_order_mutations_refuse(self) -> None:
        plan = {"schema": 25, "event": CONTRACT.EVENT, "roles": list(CONTRACT.ROLE_ORDER[:9]), "control": CONTRACT.ROLE_ORDER[9], "production_integration": False}
        CONTRACT.validate_plan(plan)
        for mutated in (
            {**plan, "roles": list(plan["roles"][:-1]) + [plan["roles"][-2]]},
            {**plan, "roles": list(reversed(plan["roles"]))},
            {**plan, "control": plan["roles"][0]},
            {**plan, "production_integration": True},
            {**plan, "schema": 24},
        ):
            with self.assertRaises(CONTRACT.ContractError):
                CONTRACT.validate_plan(mutated)

    def test_markers_and_matrices_are_exact_and_distinct(self) -> None:
        markers = self.spec["marker_by_branch"]
        matrices = self.spec["matrix_by_branch"]
        self.assertEqual(set(markers), set(CONTRACT.BRANCHES))
        self.assertEqual(set(matrices), set(CONTRACT.BRANCHES))
        self.assertEqual(len({tuple(matrices[branch]) for branch in CONTRACT.BRANCHES}), 3)
        for branch in CONTRACT.BRANCHES:
            self.assertEqual(markers[branch], f"verified-schema25-largest-diagonal-{branch}-owner-rotation")
            self.assertEqual(len(matrices[branch]), 9)
            self.assertTrue(all(word.startswith("0x") and len(word) == 10 for word in matrices[branch]))

    def test_spec_tamper_and_duplicate_keys_refuse(self) -> None:
        payload = CONTRACT.SPEC_PATH.read_bytes()
        with self.assertRaises(CONTRACT.ContractError):
            CONTRACT._unique_json(b'{"schema":1,"schema":2}')
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            path = directory / CONTRACT.SPEC_PATH.name
            path.write_bytes(payload.replace(b'"control_last": true', b'"control_last": false'))
            path.chmod(0o600)
            with mock.patch.object(CONTRACT, "TOOLS", directory), mock.patch.object(CONTRACT, "SPEC_PATH", path):
                with self.assertRaisesRegex(CONTRACT.ContractError, "spec-hash-refused"):
                    CONTRACT.load_spec()

    def test_public_only_no_capture_or_runtime_access(self) -> None:
        source = (ROOT / "tools" / "schema25_owner_rotation_branch_contract.py").read_text()
        self.assertNotIn("captures/private", source)
        self.assertNotIn("subprocess", source)
        self.assertNotIn("Popen", source)
        encoded = json.dumps(CONTRACT.preflight(), sort_keys=True)
        self.assertNotIn("native_output", encoded)
        self.assertFalse(CONTRACT.preflight()["private_inputs"])


if __name__ == "__main__":
    unittest.main()
