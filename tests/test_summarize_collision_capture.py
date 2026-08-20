#!/usr/bin/env python3
"""Project-authored tests for the private collision-capture summarizer."""

from __future__ import annotations

import copy
import json
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import summarize_collision_capture as summarizer  # noqa: E402


def digest(character: str) -> str:
    return character * 64


def capture_record() -> dict[str, object]:
    arrays = {
        name: {"count": 0, "capacity": 0, "digest": digest("0")}
        for name in summarizer.ARRAY_NAMES
    }
    return {
        "schema": 1,
        "event": "collision-loader-capture",
        "status": "unsupported-type",
        "model_path": "meshes/private/selected.nif",
        "demand_error": 0,
        "root_present": True,
        "root_parent_null": True,
        "root_user_data_null": True,
        "scene_object_count": 1,
        "maximum_depth": 0,
        "collision_owner_count": 1,
        "collision_object_type": "bhkCollisionObject",
        "body_type": "bhkRigidBody",
        "native_rigid_type": "hkpRigidBody",
        "native_root_shape_type": "unsupported-native-shape",
        "mopp_type": "",
        "compressed_shape_type": "",
        "collision_scene_object_matches": True,
        "body_world_null": True,
        "body_user_data_null": False,
        "native_rigid_vtable_matched": True,
        "native_root_shape_present": True,
        "native_root_shape_runtime_type": 10,
        "mopp_child_present": False,
        "compressed_wrapper_present": False,
        "compressed_data_present": False,
        "collision_flags": 1,
        "mopp_data_bytes": 0,
        "mopp_digest": "",
        "mopp_code_info": [0, 0, 0, 0],
        **arrays,
        "transform_values": [],
        "chunk_values": [],
        "semantic_digest": "",
        "diagnostic_digest": digest("a"),
        "error": "native rigid body shape is not exact MOPP shape",
    }


def write_log(directory: Path, record: dict[str, object], suffix: str = "") -> Path:
    path = directory / f"capture{suffix}.log"
    path.write_text(
        "[GrassOracle] " + json.dumps(record, separators=(",", ":")) + "\n",
        encoding="utf-8",
    )
    return path


class SummarizeCollisionCaptureTests(unittest.TestCase):
    def test_three_run_agreement_excludes_model_path(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            records = [capture_record() for _ in range(3)]
            for record in records:
                for name in summarizer.ARRAY_NAMES:
                    record[name]["digest"] = ""
            records[1]["model_path"] = "meshes/private/another.nif"
            records[2]["model_path"] = "meshes/private/third.nif"
            result = summarizer.summarize_records(
                [summarizer.read_record(write_log(root, record, str(index)))
                 for index, record in enumerate(records)]
            )
            self.assertTrue(result["agreement"])
            self.assertNotIn("model_path", json.dumps(result))

    def test_forged_identical_digest_does_not_hide_field_difference(self) -> None:
        first = capture_record()
        second = copy.deepcopy(first)
        second["collision_flags"] = 99
        third = copy.deepcopy(first)
        with self.assertRaisesRegex(ValueError, "normalized fields disagree"):
            summarizer.summarize_records([first, second, third])

    def test_different_status_or_digest_fails(self) -> None:
        first = capture_record()
        different_status = copy.deepcopy(first)
        different_status["status"] = "truncated"
        third = copy.deepcopy(first)
        with self.assertRaisesRegex(ValueError, "semantic digests disagree"):
            summarizer.summarize_records([first, different_status, third])

        different_digest = copy.deepcopy(first)
        different_digest["diagnostic_digest"] = digest("b")
        with self.assertRaisesRegex(ValueError, "semantic digests disagree"):
            summarizer.summarize_records([first, different_digest, third])

        invalid_status = copy.deepcopy(first)
        invalid_status["status"] = "demand-error"
        with self.assertRaisesRegex(ValueError, "status is not allowed"):
            summarizer.summarize_records([first, invalid_status, third])

    def test_missing_malformed_and_truncated_records_fail(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            empty = root / "empty.log"
            empty.write_text("no capture\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "expected exactly one"):
                summarizer.read_record(empty)

            malformed = root / "malformed.log"
            malformed.write_text(
                '[log] {"schema":1,"event":"collision-loader-capture"\n',
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "malformed"):
                summarizer.read_record(malformed)

            truncated = capture_record()
            del truncated["chunks"]
            with self.assertRaisesRegex(ValueError, "array 'chunks'"):
                summarizer.summarize_records(
                    [truncated, capture_record(), capture_record()]
                )

            with self.assertRaisesRegex(ValueError, "exactly 3"):
                summarizer.summarize_records([capture_record()])

            trailing = root / "trailing.log"
            write_log(root, capture_record(), "-trailing")
            trailing.write_text(
                "[log] "
                + json.dumps(capture_record(), separators=(",", ":"))
                + " trailing\n",
                encoding="utf-8",
            )
            with self.assertRaisesRegex(ValueError, "trailing data"):
                summarizer.read_record(trailing)


if __name__ == "__main__":
    unittest.main()
