"""Focused contract, hierarchy, and safety tests for the v2 LAND fixture."""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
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


CONTRACT = load_module(
    ROOT / "tools" / "land_texture_selection_experiment_v2.py",
    "land_texture_selection_experiment_v2_tests",
)
GENERATOR = load_module(
    ROOT / "tools" / "generate_land_texture_selection_fixture_v2.py",
    "land_texture_selection_fixture_v2_generator_tests",
)
V1_GENERATOR = load_module(
    ROOT / "tools" / "generate_land_texture_selection_fixture.py",
    "land_texture_selection_fixture_v1_replay_tests",
)


def parse_tree(payload: bytes) -> list[dict[str, object]]:
    def walk(begin: int, end: int) -> list[dict[str, object]]:
        nodes: list[dict[str, object]] = []
        cursor = begin
        while cursor < end:
            if cursor + 24 > end:
                raise AssertionError("truncated TES header")
            kind = payload[cursor:cursor + 4]
            size = int.from_bytes(payload[cursor + 4:cursor + 8], "little")
            field2 = int.from_bytes(payload[cursor + 8:cursor + 12], "little")
            field3 = int.from_bytes(payload[cursor + 12:cursor + 16], "little")
            item_end = cursor + (size if kind == b"GRUP" else 24 + size)
            if item_end > end:
                raise AssertionError("TES node exceeds parent")
            children = walk(cursor + 24, item_end) if kind == b"GRUP" else []
            nodes.append({
                "kind": kind,
                "label": field2,
                "group_type": field3 if kind == b"GRUP" else None,
                "form_id": field3 if kind != b"GRUP" else None,
                "children": children,
                "offset": cursor,
            })
            cursor = item_end
        if cursor != end:
            raise AssertionError("TES range does not end exactly")
        return nodes

    return walk(0, len(payload))


def payload_of(payload: bytes, node: dict[str, object]) -> bytes:
    offset = int(node["offset"])
    size = int.from_bytes(payload[offset + 4:offset + 8], "little")
    return payload[offset + 24:offset + 24 + size]


class LandTextureSelectionFixtureV2Tests(unittest.TestCase):
    def test_generation_identity_counts_and_v1_replay(self) -> None:
        first = GENERATOR.build_fixture()
        second = GENERATOR.build_fixture()
        self.assertEqual(first.bytes, second.bytes)
        self.assertEqual(first.metadata, second.metadata)
        self.assertEqual(len(first.bytes), 120978)
        self.assertEqual(hashlib.sha256(first.bytes).hexdigest(), "220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8")
        self.assertEqual(first.metadata["semantic_fixture_sha256"], "e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671")
        self.assertEqual(first.metadata["record_count"], 31)
        self.assertEqual(first.metadata["case_count"], 13)
        self.assertEqual(first.metadata["case_cell_count"], 13)
        self.assertEqual(first.metadata["neighbor_cell_count"], 1)
        self.assertEqual(first.metadata["land_record_count"], 13)
        self.assertFalse(first.metadata["expected_engine_selection_embedded"])
        self.assertFalse(first.metadata["selection_semantics_claimed"])
        old = V1_GENERATOR.build_fixture()
        self.assertEqual(old.metadata["semantic_fixture_sha256"], V1_GENERATOR.SEMANTIC_FIXTURE_SHA256)
        self.assertEqual(old.metadata["artifact_sha256"], V1_GENERATOR.ARTIFACT_SHA256)
        self.assertEqual(len(old.bytes), V1_GENERATOR.ARTIFACT_SIZE)

    def test_unique_hierarchy_and_translated_queries(self) -> None:
        artifact = GENERATOR.build_fixture()
        spec, digest = CONTRACT.load_spec()
        self.assertEqual(artifact.metadata["semantic_fixture_sha256"], digest)
        mapping = artifact.metadata["mapping"]
        self.assertEqual(len(mapping), 13)
        coordinates = [tuple(item["coordinates"].values()) for item in mapping]
        self.assertEqual(len(set(coordinates)), 13)
        self.assertEqual(mapping[8]["coordinates"], {"x": 8, "y": 4})
        self.assertEqual(mapping[8]["query_points"][0], {"x": "36864", "y": "17408", "z": "0"})
        self.assertEqual(mapping[0]["local_points"][0], {"x": "512", "y": "512", "z": "0"})
        self.assertEqual(mapping[1]["local_points"][0], {"x": "512", "y": "512", "z": "0"})
        self.assertEqual(mapping[6]["local_points"], [
            {"x": "2048", "y": "1024", "z": "0"},
            {"x": "2049", "y": "1024", "z": "0"},
            {"x": "2047", "y": "1024", "z": "0"},
            {"x": "2048", "y": "1025", "z": "0"},
            {"x": "2048", "y": "1023", "z": "0"},
        ])
        self.assertEqual(mapping[8]["local_points"], [
            {"x": "4096", "y": "1024", "z": "0"},
            {"x": "4097", "y": "1024", "z": "0"},
            {"x": "4095", "y": "1024", "z": "0"},
            {"x": "4096", "y": "1025", "z": "0"},
            {"x": "4096", "y": "1023", "z": "0"},
        ])
        self.assertIsNone(mapping[11]["land_form_id"])
        self.assertEqual(mapping[11]["land"], "missing")
        self.assertEqual(artifact.metadata["block_group_count"], 1)
        self.assertEqual(artifact.metadata["subblock_group_count"], 4)

        roots = parse_tree(artifact.bytes)
        self.assertEqual([node["kind"] for node in roots], [b"TES4", b"GRUP", b"GRUP"])
        self.assertEqual(roots[1]["group_type"], 0)
        self.assertEqual(roots[1]["label"], int.from_bytes(b"LTEX", "little"))
        self.assertEqual(roots[2]["group_type"], 0)
        self.assertEqual(roots[2]["label"], int.from_bytes(b"WRLD", "little"))
        world_children = roots[2]["children"]
        self.assertEqual(world_children[0]["kind"], b"WRLD")
        self.assertEqual(world_children[1]["kind"], b"GRUP")
        self.assertEqual(world_children[1]["group_type"], 1)
        blocks = world_children[1]["children"]
        self.assertTrue(blocks)
        seen_cells: set[int] = set()
        for block in blocks:
            self.assertEqual(block["group_type"], 4)
            for subblock in block["children"]:
                self.assertEqual(subblock["group_type"], 5)
                nodes = subblock["children"]
                self.assertEqual(len(nodes) % 2, 0)
                for index in range(0, len(nodes), 2):
                    cell, child_group = nodes[index:index + 2]
                    self.assertEqual(cell["kind"], b"CELL")
                    self.assertEqual(child_group["kind"], b"GRUP")
                    self.assertEqual(child_group["group_type"], 6)
                    self.assertEqual(child_group["label"], cell["form_id"])
                    self.assertNotIn(cell["form_id"], seen_cells)
                    seen_cells.add(cell["form_id"])
        self.assertEqual(len(seen_cells), 14)

    def test_explicit_selection_relevant_nulls_and_duplicates(self) -> None:
        spec, _ = CONTRACT.load_spec()
        cases = {case["case_id"]: case for case in spec["cases"]}
        self.assertEqual(cases["base-only-zero-alpha"]["land"]["declarations"], [{"kind": "BTXT", "texture": "K0", "quadrant": 0, "layer": 0}])
        self.assertIsNone(cases["null-base-reference"]["land"]["declarations"][0]["texture"])
        self.assertIsNone(cases["null-alpha-reference"]["land"]["declarations"][1]["texture"])
        forward = cases["equal-layer-tie-forward"]["land"]["declarations"]
        reverse = cases["equal-layer-tie-reversed-serialized-order"]["land"]["declarations"]
        self.assertEqual(forward[1:3], reverse[3:5])
        self.assertEqual(forward[3:5], reverse[1:3])
        for declarations in (cases["full-alpha"]["land"]["declarations"], forward, reverse):
            entries = declarations[2]["entries"]
            expected_opacity = "1" if declarations is cases["full-alpha"]["land"]["declarations"] else "0.5"
            self.assertEqual(len(entries), 289)
            self.assertEqual([entry["position"] for entry in entries], list(range(289)))
            self.assertTrue(all(entry["opacity"] == expected_opacity for entry in entries))
        duplicate = cases["duplicate-btxt-atxt"]["land"]["declarations"]
        self.assertEqual(duplicate[:3], duplicate[3:])
        duplicate_vtxt = cases["duplicate-vtxt"]["land"]["declarations"]
        self.assertEqual(len(duplicate_vtxt[2]["entries"]), 289)
        self.assertEqual(duplicate_vtxt[-2]["entries"][0]["position"], duplicate_vtxt[-1]["entries"][0]["position"])
        self.assertEqual(cases["missing-land"]["land"]["declarations"], [])

        payload = GENERATOR.build_fixture().bytes
        self.assertNotIn(b"VTEX", payload)
        self.assertFalse(GENERATOR.build_fixture().metadata["selection_semantics_claimed"])

    def test_v2_observation_envelope_binds_translated_points_and_rejects_v1(self) -> None:
        spec, _ = CONTRACT.load_spec()
        rows: list[str] = []
        for repetition in range(1, 4):
            for case in spec["cases"]:
                for ordinal, point in enumerate(case["request"]["points"]):
                    rows.append(json.dumps({
                        "schema": 2,
                        "event": CONTRACT.OBSERVATION_EVENT,
                        "contract": CONTRACT.CONTRACT,
                        "runtime_target": spec["runtime_target_label"],
                        "fixture_sha256": spec["fixture_sha256"],
                        "artifact_id": spec["artifact_binding"]["artifact_id"],
                        "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
                        "run_id": f"run-{repetition:02d}",
                        "repetition": repetition,
                        "case_id": case["case_id"],
                        "point_ordinal": ordinal,
                        "point_order": case["request"]["point_order"][ordinal],
                        "query_position": point,
                        "returned_label": None,
                    }, sort_keys=True, separators=(",", ":")))
        result = CONTRACT.analyze_observations("\n".join(rows) + "\n")
        self.assertEqual(result["status"], "validated-native-selection-unknown")
        self.assertEqual(result["observation_count"], len(rows))
        self.assertEqual(result["decision"]["classification"], "ambiguous")
        with self.assertRaises(CONTRACT.ContractError):
            CONTRACT.analyze_observations(b'{"schema":1,"event":"land-texture-observation"}\n')

    def test_digest_tamper_and_output_are_fail_closed(self) -> None:
        spec, _ = CONTRACT.load_spec()
        tampered = copy.deepcopy(spec)
        tampered["cases"][0]["cell"]["coordinates"]["x"] = 1
        with self.assertRaisesRegex(CONTRACT.ContractError, "spec-hash-refused"):
            CONTRACT._validate_spec(tampered)
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "fixture.esp"
            artifact = GENERATOR.build_fixture()
            GENERATOR._write_output(target, artifact.bytes)
            self.assertEqual(target.read_bytes(), artifact.bytes)
            with self.assertRaises(GENERATOR.ContractError):
                GENERATOR._write_output(target, artifact.bytes)
            link = Path(directory) / "link.esp"
            link.symlink_to(target)
            with self.assertRaises(GENERATOR.ContractError):
                GENERATOR._write_output(link, artifact.bytes)


if __name__ == "__main__":
    unittest.main()
