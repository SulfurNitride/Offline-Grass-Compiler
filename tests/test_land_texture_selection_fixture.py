"""Deterministic, fail-closed tests for the F-263 parser fixture generator."""

from __future__ import annotations

import copy
import importlib.util
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


def load_module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


GENERATOR = load_module(
    ROOT / "tools" / "generate_land_texture_selection_fixture.py",
    "land_texture_selection_fixture_generator_tests",
)


class LandTextureSelectionFixtureGeneratorTests(unittest.TestCase):
    def test_two_fresh_generations_are_byte_identical_and_bounded(self) -> None:
        first = GENERATOR.build_fixture()
        second = GENERATOR.build_fixture()
        self.assertEqual(first.bytes, second.bytes)
        self.assertEqual(first.metadata, second.metadata)
        self.assertEqual(first.metadata["artifact_size"], GENERATOR.ARTIFACT_SIZE)
        self.assertEqual(
            first.metadata["artifact_sha256"],
            GENERATOR.ARTIFACT_SHA256,
        )
        self.assertEqual(first.metadata["semantic_fixture_sha256"], GENERATOR.SEMANTIC_FIXTURE_SHA256)
        self.assertEqual(first.metadata["case_count"], 13)
        self.assertEqual(first.metadata["case_cell_count"], 13)
        self.assertEqual(first.metadata["land_record_count"], 14)
        self.assertEqual(first.metadata["missing_land_case_count"], 1)
        self.assertFalse(first.metadata["expected_engine_selection_embedded"])
        self.assertEqual(
            first.metadata["semantic_boundaries"],
            {
                "manifest_revision_required_for_native_mapping": True,
                "texture_reference_encoding": GENERATOR.NULL_REFERENCE_ENCODING,
                "texture_reference_get_land_texture_claim": False,
                "texture_reference_native_status": GENERATOR.NULL_REFERENCE_NATIVE_STATUS,
            },
        )
        self.assertEqual(first.metadata["generator_id"], GENERATOR.GENERATOR_ID)
        self.assertEqual(first.metadata["artifact_id"], GENERATOR.ARTIFACT_ID)
        self.assertLessEqual(len(first.bytes), GENERATOR.MAX_ARTIFACT_BYTES)

    def test_mapping_is_explicit_and_case_bound(self) -> None:
        artifact = GENERATOR.build_fixture()
        mapping = artifact.metadata["mapping"]
        self.assertEqual(len(mapping), 13)
        self.assertEqual(
            [item["case_id"] for item in mapping],
            [case["case_id"] for case in GENERATOR.load_spec()[0]["cases"]],
        )
        self.assertEqual(mapping[8]["coordinates"], {"x": 1, "y": 0})
        self.assertIsNone(mapping[11]["land_form_id"])
        self.assertEqual(mapping[11]["land"], "missing")
        self.assertEqual(mapping[12]["land_form_id"], "0x10000D")
        self.assertEqual(
            artifact.metadata["support_cells"],
            [
                {"cell_form_id": "0x300001", "land_form_id": "0x310001", "coordinates": {"x": 0, "y": 0}},
                {"cell_form_id": "0x300002", "land_form_id": "0x310002", "coordinates": {"x": 1, "y": -1}},
            ],
        )

    def test_spec_digest_mismatch_and_shape_mutation_refuse(self) -> None:
        spec, _ = GENERATOR.load_spec()
        mismatch = copy.deepcopy(spec)
        mismatch["fixture_sha256"] = "0" * 64
        with self.assertRaisesRegex(GENERATOR.ContractError, "spec-hash-refused"):
            GENERATOR.build_fixture(mismatch)
        malformed = copy.deepcopy(spec)
        malformed["cases"].pop()
        with self.assertRaisesRegex(GENERATOR.ContractError, "spec-hash-refused"):
            GENERATOR.build_fixture(malformed)

    def test_output_is_explicit_exclusive_and_symlink_safe(self) -> None:
        artifact = GENERATOR.build_fixture()
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            relative = directory / "fixture.esp"
            GENERATOR._write_output(relative, artifact.bytes)
            self.assertEqual(relative.read_bytes(), artifact.bytes)
            with self.assertRaisesRegex(GENERATOR.ContractError, "fixture-output-write-refused"):
                GENERATOR._write_output(relative, artifact.bytes)
            symlink = directory / "symlink.esp"
            symlink.symlink_to(relative)
            with self.assertRaisesRegex(GENERATOR.ContractError, "fixture-output-write-refused"):
                GENERATOR._write_output(symlink, artifact.bytes)
            self.assertEqual(relative.read_bytes(), artifact.bytes)
            with self.assertRaisesRegex(GENERATOR.ContractError, "fixture-output-path-refused"):
                GENERATOR._write_output(Path("fixture.esp"), artifact.bytes)

    def test_failed_write_does_not_leave_partial_output(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "fixture.esp"
            with self.assertRaisesRegex(GENERATOR.ContractError, "fixture-output-size-refused"):
                GENERATOR._write_output(path, b"x" * (GENERATOR.MAX_ARTIFACT_BYTES + 1))
            self.assertFalse(path.exists())


if __name__ == "__main__":
    unittest.main()
