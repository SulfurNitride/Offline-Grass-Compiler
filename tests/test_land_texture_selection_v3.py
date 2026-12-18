#!/usr/bin/env python3
"""Offline-only identity and differential tests for the current LAND v3 slice."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import fcntl
from collections import Counter
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import zipfile


ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def _load(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {name}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CONTRACT = _load("land_contract_v3_test", TOOLS / "land_texture_selection_experiment_v3.py")
GENERATOR = _load("land_generator_v3_test", TOOLS / "generate_land_texture_selection_fixture_v3.py")
V2_CONTRACT = _load("land_contract_v2_test", TOOLS / "land_texture_selection_experiment_v2.py")
V2_GENERATOR = _load("land_generator_v2_test", TOOLS / "generate_land_texture_selection_fixture_v2.py")
RUNNER = _load("land_runner_v3_test", TOOLS / "run_land_texture_selection_v3.py")
NORMALIZER = _load("land_normalizer_v3_test", TOOLS / "normalize_land_texture_selection_v3.py")


V3_DLL_SHA256 = "255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843"
V3_DLL_SIZE = 1479168


def _record_form_ids(payload: bytes) -> list[int]:
    """Read record headers from the generated TES4/group stream."""

    result: list[int] = []

    def visit(offset: int, end: int) -> None:
        while offset < end:
            kind = payload[offset : offset + 4]
            if kind == b"GRUP":
                if offset + 24 > end:
                    raise AssertionError("truncated group")
                size = struct.unpack_from("<I", payload, offset + 4)[0]
                child_end = offset + size
                if child_end > end or size < 24:
                    raise AssertionError("invalid group size")
                visit(offset + 24, child_end)
                offset = child_end
            else:
                if offset + 24 > end:
                    raise AssertionError("truncated record")
                size, form_id = struct.unpack_from("<I4xI", payload, offset + 4)
                child_end = offset + 24 + size
                if child_end > end:
                    raise AssertionError("invalid record size")
                result.append(form_id)
                offset = child_end

    visit(0, len(payload))
    return result


def _walk_fixture(payload: bytes):
    """Yield structurally parsed groups and records with their byte bounds."""

    def visit(offset: int, end: int):
        while offset < end:
            kind = payload[offset : offset + 4]
            size = struct.unpack_from("<I", payload, offset + 4)[0]
            if kind == b"GRUP":
                item_end = offset + size
                if item_end > end or size < 24:
                    raise AssertionError("invalid group bounds")
                label = struct.unpack_from("<I", payload, offset + 8)[0]
                group_type = struct.unpack_from("<I", payload, offset + 12)[0]
                yield ("group", kind, label, group_type, offset, offset + 24, item_end)
                yield from visit(offset + 24, item_end)
                offset = item_end
            else:
                item_end = offset + 24 + size
                if item_end > end or offset + 24 > end:
                    raise AssertionError("invalid record bounds")
                form_id = struct.unpack_from("<I", payload, offset + 12)[0]
                yield ("record", kind, form_id, None, offset, offset + 24, item_end)
                offset = item_end

    yield from visit(0, len(payload))


def _exact_v2_v3_differential(v2: bytes, v3: bytes) -> dict[int, tuple[int, int, str]]:
    """Derive the only permitted byte changes from v2 structure and identities."""

    if len(v2) != len(v3):
        raise AssertionError("v2/v3 fixture lengths differ")
    id_map = {0x000001: 0x000800, 0x000101: 0x000801, 0x000102: 0x000802, 0x000103: 0x000803}
    expected: dict[int, tuple[int, int, str]] = {}

    def add_bytes(offset: int, old: bytes, new: bytes, category: str) -> None:
        if len(old) != len(new):
            raise AssertionError("differential field lengths differ")
        for index, (left, right) in enumerate(zip(old, new)):
            if left != right:
                key = offset + index
                if key in expected and expected[key][:2] != (left, right):
                    raise AssertionError("overlapping differential fields")
                expected[key] = (left, right, category)

    for old, new in (
        (b"Offline Grass Compiler v2", b"Offline Grass Compiler v3"),
        (b"OGC_V2_", b"OGC_V3_"),
        (b"OGC_LandTextureSelectionV2World", b"OGC_LandTextureSelectionV3World"),
    ):
        cursor = 0
        while True:
            start = v2.find(old, cursor)
            if start < 0:
                break
            add_bytes(start, old, new, "version-label")
            cursor = start + len(old)

    for entry in _walk_fixture(v2):
        entry_kind, record_kind, identity, group_type, offset, payload_start, end = entry
        if entry_kind == "group":
            replacement = id_map.get(identity)
            if group_type == 1 and replacement is not None:
                add_bytes(offset + 8, struct.pack("<I", identity), struct.pack("<I", replacement), "group-label")
            continue
        replacement = id_map.get(identity)
        if replacement is not None:
            add_bytes(offset + 12, struct.pack("<I", identity), struct.pack("<I", replacement), "record-header")
        cursor = payload_start
        while cursor < end:
            subrecord_kind = v2[cursor : cursor + 4]
            subrecord_size = struct.unpack_from("<H", v2, cursor + 4)[0]
            subrecord_payload = cursor + 6
            subrecord_end = subrecord_payload + subrecord_size
            if subrecord_end > end:
                raise AssertionError("invalid subrecord bounds")
            if record_kind == b"LAND" and subrecord_kind in (b"BTXT", b"ATXT") and subrecord_size >= 4:
                texture_id = struct.unpack_from("<I", v2, subrecord_payload)[0]
                texture_replacement = id_map.get(texture_id)
                if texture_replacement is not None:
                    add_bytes(
                        subrecord_payload,
                        struct.pack("<I", texture_id),
                        struct.pack("<I", texture_replacement),
                        "texture-reference",
                    )
            cursor = subrecord_end

    return expected


def _assert_exact_v2_v3_differential(v2: bytes, v3: bytes) -> dict[int, tuple[int, int, str]]:
    expected = _exact_v2_v3_differential(v2, v3)
    actual = {index: (left, right) for index, (left, right) in enumerate(zip(v2, v3)) if left != right}
    self_describing = {index: pair[:2] for index, pair in expected.items()}
    if actual != self_describing:
        raise AssertionError(f"unexpected v2/v3 byte changes: {sorted(set(actual) ^ set(self_describing))}")
    if len(expected) != 54:
        raise AssertionError(f"expected 54 exact differential bytes, got {len(expected)}")
    if Counter(item[2] for item in expected.values()) != Counter({
        "version-label": 19,
        "record-header": 5,
        "group-label": 2,
        "texture-reference": 28,
    }):
        raise AssertionError("unexpected differential category counts")
    return expected


def _first_cell_xclc_payload_offset(payload: bytes) -> int:
    for entry_kind, record_kind, _identity, _group_type, _offset, payload_start, end in _walk_fixture(payload):
        if entry_kind != "record" or record_kind != b"CELL":
            continue
        cursor = payload_start
        while cursor < end:
            subrecord_kind = payload[cursor : cursor + 4]
            subrecord_size = struct.unpack_from("<H", payload, cursor + 4)[0]
            subrecord_payload = cursor + 6
            if subrecord_kind == b"XCLC":
                return subrecord_payload
            cursor = subrecord_payload + subrecord_size
    raise AssertionError("fixture has no CELL XCLC payload")


class LandTextureSelectionV3Tests(unittest.TestCase):
    def test_manifest_and_identity_are_v3(self) -> None:
        spec, digest = CONTRACT.load_spec()
        self.assertEqual(digest, "975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890")
        self.assertEqual(spec["schema"], 3)
        self.assertEqual(spec["contract"], "ogc-land-texture-selection-staging-v3")
        self.assertEqual(spec["artifact_binding"]["plugin_name"], "OgcLandTextureSelectionFixtureV3.esp")
        self.assertEqual(spec["worldspace"]["form_id"], "0x000800")
        self.assertEqual(
            [item["project_local_id"] for item in spec["synthetic_records"]],
            ["0x000801", "0x000802", "0x000803"],
        )
        self.assertEqual(spec["layout"], CONTRACT.load_spec()[0]["layout"])

    def test_v2_v3_semantic_difference_is_allowlisted(self) -> None:
        v2, _ = V2_CONTRACT.load_spec()
        v3, _ = CONTRACT.load_spec()
        self.assertEqual(v2["layout"], v3["layout"])
        self.assertEqual(v2["cases"], v3["cases"])
        self.assertEqual(v2["repetition_count"], v3["repetition_count"])
        self.assertEqual(v2["runtime_target_label"], v3["runtime_target_label"])
        self.assertEqual(v2["production_sampler_changed"], v3["production_sampler_changed"])
        self.assertEqual(v2["worldspace"]["form_id"], "0x000001")
        self.assertEqual(v3["worldspace"]["form_id"], "0x000800")
        self.assertEqual(
            [x["project_local_id"] for x in v2["synthetic_records"]],
            ["0x000101", "0x000102", "0x000103"],
        )
        self.assertEqual(
            [x["project_local_id"] for x in v3["synthetic_records"]],
            ["0x000801", "0x000802", "0x000803"],
        )
        self.assertNotEqual(v2["fixture_sha256"], v3["fixture_sha256"])
        self.assertNotEqual(v2["artifact_binding"]["artifact_id"], v3["artifact_binding"]["artifact_id"])

    def test_deterministic_artifacts_and_old_pin(self) -> None:
        old = V2_GENERATOR.build_fixture()
        current = GENERATOR.build_fixture()
        self.assertEqual(len(old.bytes), 120978)
        self.assertEqual(hashlib.sha256(old.bytes).hexdigest(), V2_CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(len(current.bytes), 120978)
        self.assertEqual(hashlib.sha256(current.bytes).hexdigest(), CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(current.metadata["artifact_sha256"], "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2")
        expected = _assert_exact_v2_v3_differential(old.bytes, current.bytes)
        self.assertEqual(set(expected), {72, 111, 133, 151, 173, 191, 213, 254, 255, 297, 333, 334,
                                         432, 8194, 8236, 16039, 23809, 23823, 23851, 23907, 31668,
                                         31682, 31786, 39548, 39642, 47394, 47408, 49768, 57529,
                                         57543, 57571, 57627, 65391, 65405, 65433, 65489, 73262,
                                         73304, 81065, 81079, 83411, 83425, 85809, 93574, 93588,
                                         95920, 98280, 106063, 106077, 108409, 110769, 118525,
                                         118539, 120913})
        self.assertEqual(expected[111][:2], (0x01, 0x08))
        self.assertEqual(expected[254][:2], (0x01, 0x00))
        self.assertEqual(expected[255][:2], (0x00, 0x08))
        self.assertEqual(expected[333][:2], (0x01, 0x00))
        self.assertEqual(expected[334][:2], (0x00, 0x08))
        cell_payload_offset = _first_cell_xclc_payload_offset(old.bytes)
        mutated = bytearray(current.bytes)
        mutated[cell_payload_offset] ^= 0x01
        with self.assertRaises(AssertionError):
            _assert_exact_v2_v3_differential(old.bytes, bytes(mutated))
        self.assertEqual(_record_form_ids(current.bytes).count(0x800), 1)
        for form_id in (0x801, 0x802, 0x803):
            self.assertGreaterEqual(_record_form_ids(current.bytes).count(form_id), 1)
        self.assertGreater(current.bytes.find(struct.pack("<I", 0x600001)), -1)
        self.assertGreater(0x600001, max((0x800, 0x801, 0x802, 0x803)))

    def test_v3_stage_environment_and_no_cross_identity(self) -> None:
        self.assertEqual(RUNNER.environment_contract("run-01")["GRASS_ORACLE_MODE"], "land-texture-v3")
        self.assertEqual(RUNNER.environment_contract("run-01")["GRASS_ORACLE_LAND_TEXTURE_PLUGIN"], CONTRACT.PLUGIN_NAME)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "Data").mkdir(mode=0o700)
            result = RUNNER.stage_fixture(root)
            staged = root / "Data" / CONTRACT.PLUGIN_NAME
            self.assertEqual(result["plugin_name"], CONTRACT.PLUGIN_NAME)
            self.assertEqual(staged.read_bytes(), GENERATOR.build_fixture().bytes)
        self.assertFalse((root / "Data" / "OgcLandTextureSelectionFixtureV2.esp").exists())
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v3-isolated.sh").read_text()
        v2_shell = (ROOT / "scripts" / "run-oracle-land-texture-v2-isolated.sh").read_text()
        self.assertIn("validation-win-land-v3/GrassOracle.dll", shell)
        self.assertIn(V3_DLL_SHA256, shell)
        self.assertNotIn("land-texture-v2", shell)
        self.assertNotIn("detect_historical_terminal", shell)
        self.assertIn("OgcLandTextureSelectionFixtureV3.esp", shell)
        self.assertIn("OgcLandTextureSelectionFixtureV2.esp", v2_shell)
        self.assertNotIn("OgcLandTextureSelectionFixtureV3.esp", v2_shell)
        self.assertIn('gamescope_env=("${proton_env[@]}")', shell)
        self.assertIn('/usr/bin/bash "$headless_launcher"', shell)

    def test_v3_uses_global_v2_lock_and_rejects_contention_before_runtime(self) -> None:
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v3-isolated.sh").read_text()
        self.assertIn('native_lock="$runtime_private_root/.land-v2-native.lock"', shell)
        self.assertNotIn('native_lock="$runtime_private_root/.land-v3-native.lock"', shell)
        self.assertLess(shell.index('flock -n "$native_lock_fd"'), shell.index('mkdir -m 700 -- "$capture_candidate"'))

        # Hold the exact shared v2 lock, then execute the runner's admission
        # shape in a process-free harness. A successful acquisition would
        # create the marker; contention must reject before any runtime action.
        with tempfile.TemporaryDirectory() as temporary:
            private_root = Path(temporary)
            lock_path = private_root / ".land-v2-native.lock"
            lock_path.touch(mode=0o600)
            marker = private_root / "runtime-action"
            with lock_path.open("r+") as held:
                fcntl.flock(held.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                result = subprocess.run(
                    [
                        "bash",
                        "-c",
                        "set -euo pipefail; runtime_private_root=$1; native_lock=\"$runtime_private_root/.land-v2-native.lock\"; exec {native_lock_fd}<>\"$native_lock\"; flock -n \"$native_lock_fd\" || exit 2; : > \"$2\"",
                        "v3-lock-admission",
                        str(private_root),
                        str(marker),
                    ],
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertFalse(marker.exists())
                fcntl.flock(held.fileno(), fcntl.LOCK_UN)

    def test_current_normalizer_rejects_v2_and_historical_generic_codes(self) -> None:
        self.assertEqual(len(NORMALIZER.FIXTURE_ADMISSION_FAILURES), 204)
        self.assertEqual(len(NORMALIZER.REFUSAL_FAILURES), 213)
        self.assertNotIn("fixture-admission-refused", NORMALIZER.REFUSAL_FAILURES)
        self.assertNotIn("fixture-worldspace-refused", NORMALIZER.REFUSAL_FAILURES)
        self.assertNotIn("detect_historical_terminal", dir(NORMALIZER))
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal(b'{"event":"land-texture-observation-terminal-v2"}\n')
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal(b'{"event":"land-texture-observation-terminal-v3","failure":"fixture-admission-refused"}\n')

    def test_probe_source_is_v3_only_and_artifact_pin_is_exact(self) -> None:
        source = (ROOT / "src" / "LandTextureSelectionProbeV3.cpp").read_text()
        self.assertIn('kMode = "land-texture-v3"', source)
        self.assertIn("0x000800u", source)
        self.assertIn("0x000801u", source)
        self.assertIn(CONTRACT.SEMANTIC_FIXTURE_SHA256, source)
        self.assertIn(CONTRACT.ARTIFACT_SHA256, source)
        self.assertNotIn("OgcLandTextureSelectionFixtureV2.esp", source)
        self.assertIn("VERSION 0.3.76", (ROOT / "CMakeLists.txt").read_text())
        dll = ROOT / "build" / "validation-win-land-v3" / "GrassOracle.dll"
        package = ROOT / "build" / "validation-win-land-v3" / "dist" / "GrassOracle-0.3.71.zip"
        self.assertEqual(dll.stat().st_size, V3_DLL_SIZE)
        self.assertEqual(hashlib.sha256(dll.read_bytes()).hexdigest(), V3_DLL_SHA256)
        self.assertTrue(package.is_file())
        with zipfile.ZipFile(package) as archive:
            self.assertEqual(archive.namelist(), ["SKSE/", "SKSE/Plugins/", "SKSE/Plugins/GrassOracle.dll"])
            self.assertEqual(hashlib.sha256(archive.read("SKSE/Plugins/GrassOracle.dll")).hexdigest(), V3_DLL_SHA256)


if __name__ == "__main__":
    unittest.main()
