#!/usr/bin/env python3
"""Offline contract tests for the v5 TXST/TNAM differential."""

from __future__ import annotations

import hashlib
import importlib.util
import json
from pathlib import Path
import struct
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


CONTRACT = load("land_contract_v5_test", TOOLS / "land_texture_selection_experiment_v5.py")
GENERATOR = load("land_generator_v5_test", TOOLS / "generate_land_texture_selection_fixture_v5.py")
NORMALIZER = load("land_normalizer_v5_test", TOOLS / "normalize_land_texture_selection_v5.py")
RUNNER = load("land_runner_v5_test", TOOLS / "run_land_texture_selection_v5.py")


def record_spans(payload: bytes):
    result = []

    def walk(start: int, end: int):
        offset = start
        while offset < end:
            kind = payload[offset:offset + 4]
            size = struct.unpack_from("<I", payload, offset + 4)[0]
            if kind == b"GRUP":
                finish = offset + size
                result.append(("GRUP", offset, finish, payload[offset + 4:offset + 24]))
                walk(offset + 24, finish)
                offset = finish
            else:
                finish = offset + 24 + size
                result.append((kind.decode("ascii"), offset, finish, payload[offset + 4:offset + 24]))
                offset = finish
    walk(0, len(payload))
    return result


def group_offset(payload: bytes, label: bytes) -> int:
    cursor = 0
    while True:
        offset = payload.find(b"GRUP", cursor)
        if offset < 0:
            raise AssertionError(f"group {label!r} is absent")
        if payload[offset + 8 : offset + 12] == label:
            return offset
        cursor = offset + 4


def mutate_byte(payload: bytes, offset: int) -> bytes:
    mutated = bytearray(payload)
    mutated[offset] ^= 1
    return bytes(mutated)


class LandTextureSelectionV5Tests(unittest.TestCase):
    def test_v5_spec_and_artifact_are_deterministic(self):
        spec, digest = CONTRACT.load_spec()
        artifact = GENERATOR.build_fixture().bytes
        self.assertEqual(digest, "67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9")
        self.assertEqual(hashlib.sha256(artifact).hexdigest(), "0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8")
        self.assertEqual(len(artifact), 121242)
        self.assertEqual(spec["artifact_binding"]["artifact_size"], len(artifact))

    def test_v4_to_v5_keeps_world_and_land_bytes_exact(self):
        old = load("land_generator_v4_for_v5", TOOLS / "generate_land_texture_selection_fixture_v4.py").build_fixture().bytes
        new = GENERATOR.build_fixture().bytes
        CONTRACT.validate_v4_to_v5_differential(old, new)
        old_records = record_spans(old)
        new_records = record_spans(new)
        self.assertEqual(sum(x[0] == "TXST" for x in new_records), 3)
        self.assertEqual(sum(x[0] == "TXST" for x in old_records), 0)
        old_world = old[next(x[1] for x in old_records if x[0] == "WRLD"):]
        new_world = new[next(x[1] for x in new_records if x[0] == "WRLD"):]
        self.assertEqual(old_world, new_world)

    def test_v4_to_v5_ltex_change_allowlist_and_mutation_negative(self):
        old = load("land_generator_v4_allowlist", TOOLS / "generate_land_texture_selection_fixture_v4.py").build_fixture().bytes
        new = GENERATOR.build_fixture().bytes
        CONTRACT.validate_v4_to_v5_differential(old, new)

        def rejected(candidate: bytes) -> None:
            with self.assertRaises(CONTRACT.ContractError):
                CONTRACT.validate_v4_to_v5_differential(old, candidate)

        # The centralized proof retains complete headers and payloads. Each
        # mutation below must therefore fail, including surfaces that a
        # reduced record/subrecord projection could accidentally discard.
        land = new.find(b"LAND")
        cell = new.find(b"CELL")
        btxt = new.find(b"BTXT")
        atxt = new.find(b"ATXT")
        vtxt = new.find(b"VTXT")
        txst_record = new.find(b"TXST", group_offset(new, b"TXST") + 24)
        ltex_record = new.find(b"LTEX", group_offset(new, b"LTEX") + 24)
        wrld_record = new.find(b"WRLD", group_offset(new, b"WRLD") + 24)
        hedr = new.find(b"HEDR")
        self.assertGreaterEqual(min(land, cell, btxt, atxt, vtxt, txst_record, ltex_record, wrld_record, hedr), 0)
        mutations = {
            "LAND payload": land + 30,
            "CELL payload": cell + 30,
            "BTXT payload": btxt + 6,
            "ATXT payload": atxt + 6,
            "VTXT payload": vtxt + 6,
            "WRLD group header": group_offset(new, b"WRLD") + 20,
            "WRLD record header": wrld_record + 20,
            "CELL record header": cell + 20,
            "LAND record header": land + 20,
            "LTEX group header": group_offset(new, b"LTEX") + 20,
            "LTEX record header": ltex_record + 20,
            "TXST group header": group_offset(new, b"TXST") + 20,
            "TXST record header": txst_record + 20,
            "TES4 record header": 20,
            "TES4 HEDR record count": hedr + 10,
            "TNAM target": new.find(b"TNAM") + 6,
            "TNAM high byte": new.find(b"TNAM") + 9,
        }
        for description, offset in mutations.items():
            with self.subTest(description=description):
                rejected(mutate_byte(new, offset))

    def test_texture_set_records_are_asset_free_and_linked(self):
        artifact = GENERATOR.build_fixture().bytes
        self.assertEqual(artifact.count(b"TXST"), 7)
        self.assertEqual(artifact.count(b"TNAM"), 3)
        self.assertNotIn(b"TX00", artifact)
        self.assertNotIn(b"TX01", artifact)
        for form_id in (0x000804, 0x000805, 0x000806):
            self.assertIn(struct.pack("<I", form_id), artifact)

    def test_texture_set_classifier_direct_anonymous_null_and_refusals(self):
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=False, returned_form_id=None, source_count=0), {"label": None, "identity_relation": "no-texture"})
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0, source_count=0, texture_set_label="K0"), {"label": "K0", "identity_relation": "anonymous-texture-set"})
        for index, label in enumerate(("K0", "K1", "K2")):
            self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0x801 + index, source_count=0, texture_set_label=label), {"label": label, "identity_relation": "direct-form"})
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0, source_count=0, texture_set_label="null"), {"failure": "unexpected-texture-provenance-anonymous-texture-set-null-refused"})
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0, source_count=0, texture_set_label="ambiguous"), {"failure": "unexpected-texture-provenance-anonymous-ambiguous-refused"})
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0, source_count=1, texture_set_label="K0"), {"failure": "unexpected-texture-provenance-anonymous-source-refused"})
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0, source_count=0, texture_set_label="other"), {"failure": "unexpected-texture-provenance-anonymous-texture-set-refused"})
        self.assertEqual(CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0x999, source_count=0, texture_set_label="K0"), {"failure": "unexpected-texture-provenance-nonzero-id-refused"})

    def test_current_normalizer_is_v5_only(self):
        def terminal(failure):
            return json.dumps({"schema": 5, "event": CONTRACT.TERMINAL_EVENT, "contract": CONTRACT.CONTRACT, "runtime_target": CONTRACT.RUNTIME_TARGET, "fixture_sha256": CONTRACT.SEMANTIC_FIXTURE_SHA256, "artifact_id": CONTRACT.ARTIFACT_ID, "artifact_sha256": CONTRACT.ARTIFACT_SHA256, "run_id": "run-01", "role": "run-01", "repetition": 1, "status": "refused", "observation_count": 0, "native_execution": True, "failure": failure})
        self.assertEqual(NORMALIZER.detect_terminal(terminal("unexpected-texture-provenance-anonymous-texture-set-refused"))["status"], "refused")
        self.assertEqual(NORMALIZER.detect_terminal(terminal("unexpected-texture-provenance-anonymous-texture-set-null-refused"))["status"], "refused")
        self.assertEqual(NORMALIZER.detect_terminal(terminal("unexpected-texture-provenance-anonymous-ambiguous-refused"))["status"], "refused")
        with self.assertRaises(Exception):
            NORMALIZER.detect_terminal(terminal("unexpected-texture-provenance-anonymous-fingerprint-refused"))

    def test_tnam_admission_refusals_are_closed_and_normalized(self):
        expected = (
            "fixture-texture-k0-texture-set-refused",
            "fixture-texture-k1-texture-set-refused",
            "fixture-texture-k2-texture-set-refused",
        )
        self.assertTrue(all(value in NORMALIZER.FIXTURE_ADMISSION_FAILURES or value in NORMALIZER.REFUSAL_FAILURES for value in expected))
        self.assertEqual(len(expected), len(CONTRACT.TEXTURE_SET_IDS))

    def test_runner_has_v5_identity_and_global_lock(self):
        env = RUNNER.environment_contract("run-01")
        self.assertEqual(env["GRASS_ORACLE_MODE"], "land-texture-v5")
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256"], CONTRACT.ARTIFACT_SHA256)
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v5-isolated.sh").read_text()
        self.assertIn(".land-v2-native.lock", shell)
        self.assertNotIn("run-oracle-land-texture-v4", shell)

    def test_dedicated_dll_and_package_pins_are_exact(self):
        dll = ROOT / "build" / "validation-win-land-v5" / "GrassOracle.dll"
        package = ROOT / "build" / "validation-win-land-v5" / "dist" / "GrassOracle-0.3.74.zip"
        self.assertEqual(dll.stat().st_mode & 0o777, 0o755)
        self.assertEqual(dll.stat().st_size, 1482240)
        self.assertEqual(hashlib.sha256(dll.read_bytes()).hexdigest(), "10da5bc08250e91ac0e47a47fcd93cf17ef143306e3814bfc953994cc340c003")
        self.assertEqual(package.stat().st_mode & 0o777, 0o644)
        self.assertEqual(package.stat().st_size, 508733)
        self.assertEqual(hashlib.sha256(package.read_bytes()).hexdigest(), "ad2c9ecf533b21093f273a885537a714e836e72d4882fdb4a3d1b1fec97d1e3a")
        with zipfile.ZipFile(package) as archive:
            self.assertEqual(hashlib.sha256(archive.read("SKSE/Plugins/GrassOracle.dll")).hexdigest(), "10da5bc08250e91ac0e47a47fcd93cf17ef143306e3814bfc953994cc340c003")

    def test_contract_output_has_no_raw_identity(self):
        output = CONTRACT.classify_texture_set_result(returned_present=True, returned_form_id=0, source_count=0, texture_set_label="K0")
        self.assertNotIn("pointer", output)
        self.assertNotIn("FormID", output)


if __name__ == "__main__":
    unittest.main()
