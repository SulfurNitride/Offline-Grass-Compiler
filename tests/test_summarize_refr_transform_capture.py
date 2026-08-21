#!/usr/bin/env python3
"""Contract tests for the bounded TESObjectREFR transform summarizer."""

from __future__ import annotations

import copy
import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import summarize_refr_transform_capture as summarizer  # noqa: E402


def sample(form_id: int, angle_bits: tuple[int, int, int]) -> dict[str, object]:
    angles = tuple(summarizer.float_from_bits(value) for value in angle_bits)
    location_bits = [summarizer.float_bits(value) for value in (100.0 + form_id, -20.0, 3.0)]
    matrix = summarizer.candidate_matrix(list(angles), "ZYX", (1, 1, 1), False)
    rotation_bits = [summarizer.float_bits(value) for row in matrix for value in row]
    return {
        "form_id": form_id,
        "form_type": 0x3D,
        "parent_cell": summarizer.FIXTURE_CELL,
        "angle_bits": list(angle_bits),
        "location_bits": location_bits,
        "scale_bits": summarizer.float_bits(1.0),
        "translation_bits": location_bits,
        "rotation_bits": rotation_bits,
        "output_scale_bits": summarizer.float_bits(1.0),
    }


def record(token: int = 1) -> dict[str, object]:
    samples = [
        sample(form_id, angle_bits)
        for form_id, angle_bits in summarizer.EXPECTED_SAMPLE_ANGLES.items()
    ]
    return {
        "schema": summarizer.SCHEMA,
        "event": "refr-transform-capture",
        "status": "ready",
        "runtime": summarizer.RUNTIME,
        "executable_sha256": summarizer.EXPECTED_EXE_SHA256,
        "address_library_sha256": summarizer.EXPECTED_ADDRESS_LIBRARY_SHA256,
        "address_library_id": summarizer.ADDRESS_LIBRARY_ID,
        "target_rva": summarizer.TARGET_RVA,
        "process_token": token,
        "function_begin_rva": summarizer.TARGET_RVA,
        "function_end_rva": summarizer.TARGET_RVA + 16,
        "direct_callee_complete": True,
        "control_flow_complete": True,
        "sample_selection_complete": True,
        "fixture_id": summarizer.FIXTURE_ID,
        "fixture_cell": summarizer.FIXTURE_CELL,
        "code_ranges": [
            {
                "target_rva": summarizer.TARGET_RVA,
                "begin_rva": summarizer.TARGET_RVA,
                "end_rva": summarizer.TARGET_RVA + 16,
                "size": 16,
                "sha256": "a" * 64,
                "module": "SkyrimSE.exe",
                "complete": True,
            }
        ],
        "samples": samples,
    }


class RefrTransformSummarizerTests(unittest.TestCase):
    def test_three_fresh_runs_and_noncommuting_discriminator(self) -> None:
        result = summarizer.summarize_records([record(1), record(2), record(3)])
        self.assertTrue(result["agreement"])
        self.assertEqual(result["status"], "ready")
        self.assertEqual(result["run_count"], 3)
        self.assertTrue(result["candidate"]["gate_satisfied"])
        self.assertTrue(result["candidate"]["exact"])
        # A transpose plus all-axis sign inversion is algebraically equivalent
        # to the positive active convention. The analyzer reports one class
        # with transparent aliases instead of treating representation aliases
        # as independent evidence.
        self.assertTrue(result["candidate"]["unique"])
        self.assertEqual(result["candidate"]["admissible_count"], 1)
        aliases = result["candidate"]["admissible"][0]["aliases"]
        self.assertEqual(len(aliases), 2)
        self.assertEqual({item["order"] for item in aliases}, {"XYZ", "ZYX"})
        aliases = result["candidate"]["admissible"][0]["aliases"]
        self.assertIn("ZYX", {item["order"] for item in aliases})
        self.assertIn([1, 1, 1], [item["signs"] for item in aliases])
        self.assertEqual(result["observation_shape"], {
            "identity": True,
            "axis_x": True,
            "axis_y": True,
            "axis_z": True,
            "noncommuting_xyz": True,
        })
        self.assertNotIn("process_token", result)
        self.assertTrue(result["samples"])
        self.assertEqual(set(result["samples"][0]), summarizer.SAMPLE_KEYS)
        self.assertNotIn("raw_bytes", result["samples"][0])
        self.assertNotIn("private_path", result["samples"][0])

    def test_duplicate_missing_and_inconsistent_runs_fail_closed(self) -> None:
        with self.assertRaisesRegex(ValueError, "duplicate process"):
            summarizer.summarize_records([record(1), record(1), record(2)])
        with self.assertRaisesRegex(ValueError, "exactly 3"):
            summarizer.summarize_records([record(1), record(2)])
        changed = record(3)
        changed["samples"][0]["rotation_bits"][0] ^= 1
        with self.assertRaisesRegex(ValueError, "inconclusive|normalized"):
            summarizer.summarize_records([record(1), record(2), changed])

    def test_wrong_runtime_bounds_truncation_and_raw_bytes_reject(self) -> None:
        wrong_runtime = record(1)
        wrong_runtime["runtime"] = "1.6.640.0"
        with self.assertRaisesRegex(ValueError, "wrong Skyrim runtime"):
            summarizer.validate_record(wrong_runtime)

        wrong_bounds = record(1)
        wrong_bounds["function_end_rva"] = wrong_bounds["function_begin_rva"]
        with self.assertRaisesRegex(ValueError, "function bounds"):
            summarizer.validate_record(wrong_bounds)

        truncated = record(1)
        del truncated["samples"][0]["rotation_bits"]
        with self.assertRaisesRegex(ValueError, "rotation_bits"):
            summarizer.validate_record(truncated)

        raw = record(1)
        raw["raw_bytes"] = "deadbeef"
        with self.assertRaisesRegex(ValueError, "unknown keys"):
            summarizer.validate_record(raw)

        nested_raw = record(1)
        nested_raw["samples"][0]["raw_bytes"] = {"private_path": "/secret"}
        with self.assertRaisesRegex(ValueError, "unknown keys"):
            summarizer.validate_record(nested_raw)

        nested_unknown = record(1)
        nested_unknown["code_ranges"][0]["metadata"] = {"raw_bytes": "deadbeef"}
        with self.assertRaisesRegex(ValueError, "unknown keys"):
            summarizer.validate_record(nested_unknown)

    def test_partial_status_is_explicitly_inconclusive(self) -> None:
        partial = [record(1), record(2), record(3)]
        partial[1]["status"] = "partial-code"
        result = summarizer.summarize_records(partial)
        self.assertTrue(result["agreement"])
        self.assertEqual(result["status"], "inconclusive")
        self.assertFalse(result["candidate"]["gate_satisfied"])

        incomplete_flow = record(1)
        incomplete_flow["control_flow_complete"] = False
        with self.assertRaisesRegex(ValueError, "ready capture"):
            summarizer.validate_record(incomplete_flow)

        partial_range = record(1)
        partial_range["status"] = "partial-code"
        partial_range["control_flow_complete"] = False
        partial_range["code_ranges"][0]["complete"] = False
        summarizer.validate_record(partial_range)
        ready_range = record(1)
        ready_range["code_ranges"][0]["complete"] = False
        with self.assertRaisesRegex(ValueError, "ready capture"):
            summarizer.validate_record(ready_range)

    def test_legacy_schema_one_requires_opt_in_and_is_projected_partial(self) -> None:
        legacy = record(1)
        legacy["fixture_id"] = summarizer.LEGACY_FIXTURE_ID
        legacy["fixture_cell"] = 0x1234
        for item in legacy["samples"]:
            item["parent_cell"] = 0x1234
        legacy["schema"] = 1
        del legacy["control_flow_complete"]
        with self.assertRaisesRegex(ValueError, "unsupported refr-transform capture schema"):
            summarizer.validate_record(legacy)

        converted = summarizer.migrate_legacy_schema_1_partial(legacy)
        self.assertEqual(converted["schema"], summarizer.SCHEMA)
        self.assertEqual(converted["status"], "partial-code")
        self.assertTrue(converted["direct_callee_complete"])
        self.assertFalse(converted["control_flow_complete"])

        migrated = summarizer.summarize_records(
            [copy.deepcopy(legacy) | {"process_token": token} for token in (1, 2, 3)],
            legacy_schema_1_partial=True,
        )
        self.assertEqual(migrated["status"], "inconclusive")
        self.assertFalse(migrated["candidate"]["gate_satisfied"])
        self.assertTrue(migrated["function"]["code_ranges"][0]["complete"])
        self.assertEqual(set(migrated["samples"][0]), summarizer.SAMPLE_KEYS)

        nested_unknown = copy.deepcopy(legacy)
        nested_unknown["samples"][0]["private_path"] = "/secret"
        with self.assertRaisesRegex(ValueError, "unknown keys"):
            summarizer.summarize_records(
                [copy.deepcopy(nested_unknown) | {"process_token": token} for token in (1, 2, 3)],
                legacy_schema_1_partial=True,
            )

        missing_top_level = copy.deepcopy(legacy)
        del missing_top_level["fixture_id"]
        with self.assertRaisesRegex(ValueError, "missing required keys"):
            summarizer.migrate_legacy_schema_1_partial(missing_top_level)

        missing_sample_field = copy.deepcopy(legacy)
        del missing_sample_field["samples"][0]["rotation_bits"]
        with self.assertRaisesRegex(ValueError, "missing required keys"):
            summarizer.migrate_legacy_schema_1_partial(missing_sample_field)

        missing_range_field = copy.deepcopy(legacy)
        del missing_range_field["code_ranges"][0]["sha256"]
        with self.assertRaisesRegex(ValueError, "missing required keys"):
            summarizer.migrate_legacy_schema_1_partial(missing_range_field)

        with tempfile.TemporaryDirectory() as temporary:
            paths = []
            for token in (11, 12, 13):
                path = Path(temporary) / f"run-{token}.log"
                item = copy.deepcopy(legacy)
                item["process_token"] = token
                path.write_text(json.dumps(item) + "\n", encoding="utf-8")
                paths.append(path)
            stdout = io.StringIO()
            stderr = io.StringIO()
            with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
                self.assertEqual(summarizer.main([*(str(path) for path in paths)]), 2)
            self.assertIn("unsupported refr-transform capture schema", stderr.getvalue())
            stdout = io.StringIO()
            stderr = io.StringIO()
            with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
                self.assertEqual(
                    summarizer.main([
                        "--legacy-schema-1-partial",
                        *(str(path) for path in paths),
                    ]),
                    0,
                )
            self.assertEqual(stderr.getvalue(), "")
            self.assertNotIn("private_path", stdout.getvalue())
            self.assertNotIn("raw_bytes", stdout.getvalue())

            malformed_path = Path(temporary) / "malformed.log"
            malformed = copy.deepcopy(legacy)
            del malformed["fixture_id"]
            malformed_path.write_text(json.dumps(malformed) + "\n", encoding="utf-8")
            stdout = io.StringIO()
            stderr = io.StringIO()
            with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
                self.assertEqual(
                    summarizer.main([
                        "--legacy-schema-1-partial",
                        str(malformed_path),
                        str(paths[1]),
                        str(paths[2]),
                    ]),
                    2,
                )
            self.assertIn("missing required keys", stderr.getvalue())
            self.assertNotIn("Traceback", stderr.getvalue())

    def test_archived_schema_one_digest_when_available(self) -> None:
        root = Path(__file__).resolve().parents[1]
        paths = [root / "captures" / "private" / f"refr-transform-run{n}" / "GrassOracle.log" for n in (7, 8, 9)]
        if not all(path.is_file() and not path.is_symlink() for path in paths):
            self.skipTest("archived private runs are not present")
        result = summarizer.summarize_records(
            [summarizer.read_record(path) for path in paths],
            legacy_schema_1_partial=True,
        )
        self.assertEqual(
            result["semantic_sha256"],
            "1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589",
        )
        self.assertEqual(result["status"], "inconclusive")
        self.assertFalse(result["candidate"]["gate_satisfied"])

    def test_address_library_identity_and_duplicate_range_reject(self) -> None:
        wrong_id = record(1)
        wrong_id["address_library_id"] = 19754
        with self.assertRaisesRegex(ValueError, "Address Library identity"):
            summarizer.validate_record(wrong_id)
        duplicate_range = record(1)
        duplicate_range["code_ranges"].append(copy.deepcopy(duplicate_range["code_ranges"][0]))
        with self.assertRaisesRegex(ValueError, "duplicate code-range"):
            summarizer.validate_record(duplicate_range)

        wrong_module = record(1)
        wrong_module["code_ranges"][0]["module"] = "Other.exe"
        with self.assertRaisesRegex(ValueError, "wrong module"):
            summarizer.validate_record(wrong_module)

        negative_bound = record(1)
        negative_bound["code_ranges"][0]["begin_rva"] = -1
        with self.assertRaisesRegex(ValueError, "negative"):
            summarizer.validate_record(negative_bound)

        wrong_parent = record(1)
        wrong_parent["samples"][0]["parent_cell"] += 1
        with self.assertRaisesRegex(ValueError, "parent cell disagrees"):
            summarizer.validate_record(wrong_parent)

        dynamic_actor = record(1)
        dynamic_actor["samples"][0]["form_type"] = 0x3E
        with self.assertRaisesRegex(ValueError, "static REFR"):
            summarizer.validate_record(dynamic_actor)

    def test_exact_tamriel_fixture_identity_and_sample_set(self) -> None:
        valid = record(1)
        self.assertEqual(
            [item["form_id"] for item in valid["samples"]],
            list(summarizer.EXPECTED_SAMPLE_ANGLES),
        )
        wrong_id = copy.deepcopy(valid)
        wrong_id["fixture_id"] = summarizer.LEGACY_FIXTURE_ID
        with self.assertRaisesRegex(ValueError, "unknown fixture identity"):
            summarizer.validate_record(wrong_id)

        wrong_cell = copy.deepcopy(valid)
        wrong_cell["fixture_cell"] += 1
        with self.assertRaisesRegex(ValueError, "wrong transform fixture cell"):
            summarizer.validate_record(wrong_cell)

        duplicate = copy.deepcopy(valid)
        duplicate["samples"].append(copy.deepcopy(duplicate["samples"][0]))
        with self.assertRaisesRegex(ValueError, "duplicated"):
            summarizer.validate_record(duplicate)

        missing = copy.deepcopy(valid)
        missing["samples"].pop()
        with self.assertRaisesRegex(ValueError, "exact fixture set"):
            summarizer.validate_record(missing)
        partial_missing = copy.deepcopy(missing)
        partial_missing["status"] = "partial-samples"
        partial_missing["sample_selection_complete"] = False
        summarizer.validate_record(partial_missing)
        partial_missing["status"] = "partial-code"
        with self.assertRaisesRegex(ValueError, "wrong status"):
            summarizer.validate_record(partial_missing)

        unexpected = copy.deepcopy(valid)
        unexpected["samples"][0]["form_id"] = 0xDEADBEEF
        with self.assertRaisesRegex(ValueError, "exact fixture set"):
            summarizer.validate_record(unexpected)

        changed_angle = copy.deepcopy(valid)
        changed_angle["samples"][0]["angle_bits"][0] ^= 1
        with self.assertRaisesRegex(ValueError, "angle bits"):
            summarizer.validate_record(changed_angle)


if __name__ == "__main__":
    unittest.main()
