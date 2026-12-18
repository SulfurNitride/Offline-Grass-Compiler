#!/usr/bin/env python3
"""Offline tests for the v4 LTEX scalar-fingerprint differential."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
from pathlib import Path
import struct
import subprocess
import unittest
import zipfile


ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"


def _load(name: str, path: Path):
    module_spec = importlib.util.spec_from_file_location(name, path)
    if module_spec is None or module_spec.loader is None:
        raise RuntimeError(f"cannot load {name}")
    module = importlib.util.module_from_spec(module_spec)
    module_spec.loader.exec_module(module)
    return module


CONTRACT = _load("land_contract_v4_test", TOOLS / "land_texture_selection_experiment_v4.py")
GENERATOR = _load("land_generator_v4_test", TOOLS / "generate_land_texture_selection_fixture_v4.py")
V3_GENERATOR = _load("land_generator_v3_for_v4_test", TOOLS / "generate_land_texture_selection_fixture_v3.py")
NORMALIZER = _load("land_normalizer_v4_test", TOOLS / "normalize_land_texture_selection_v4.py")
RUNNER = _load("land_runner_v4_test", TOOLS / "run_land_texture_selection_v4.py")


def _parse(payload: bytes):
    """Parse enough TES4 structure to compare every v3/v4 child exactly."""
    def record(offset: int, end: int):
        result = []
        while offset < end:
            kind = payload[offset:offset + 4]
            size = struct.unpack_from("<I", payload, offset + 4)[0]
            if kind == b"GRUP":
                item_end = offset + size
                if size < 24 or item_end > end:
                    raise AssertionError("invalid group")
                # Keep the complete group header.  The v3/v4 proof is allowed
                # to account for the one LTEX group-size delta, but must not
                # discard stamps, versions, labels, or group type metadata.
                result.append(("group", payload[offset + 4:offset + 24],
                               record(offset + 24, item_end)))
                offset = item_end
                continue
            item_end = offset + 24 + size
            if offset + 24 > end or item_end > end:
                raise AssertionError("invalid record")
            subrecords = []
            cursor = offset + 24
            while cursor < item_end:
                subkind = payload[cursor:cursor + 4]
                subsize = struct.unpack_from("<H", payload, cursor + 4)[0]
                subend = cursor + 6 + subsize
                if subend > item_end:
                    raise AssertionError("invalid subrecord")
                subrecords.append((subkind, payload[cursor + 6:subend]))
                cursor = subend
            # Preserve all bytes after the record signature through the 24-byte
            # header (size, flags, FormID, revision, and version).  Only the
            # three LTEX record sizes are permitted to change in v4.
            result.append(("record", kind, payload[offset + 4:offset + 24],
                           tuple(subrecords)))
            offset = item_end
        return tuple(result)
    return record(0, len(payload))


def _raw_entries(payload: bytes):
    """Yield exact record/group bounds and subrecord offsets independently."""
    result = []

    def visit(offset: int, end: int) -> None:
        while offset < end:
            kind = payload[offset:offset + 4]
            size = struct.unpack_from("<I", payload, offset + 4)[0]
            if kind == b"GRUP":
                item_end = offset + size
                if size < 24 or item_end > end:
                    raise AssertionError("invalid group")
                result.append({
                    "kind": "group", "type": payload[offset + 8:offset + 12],
                    "offset": offset, "end": item_end, "size": size,
                })
                visit(offset + 24, item_end)
                offset = item_end
                continue
            item_end = offset + 24 + size
            if offset + 24 > end or item_end > end:
                raise AssertionError("invalid record")
            subrecords = []
            cursor = offset + 24
            while cursor < item_end:
                subsize = struct.unpack_from("<H", payload, cursor + 4)[0]
                subend = cursor + 6 + subsize
                if subend > item_end:
                    raise AssertionError("invalid subrecord")
                subrecords.append({
                    "kind": payload[cursor:cursor + 4], "offset": cursor,
                    "end": subend, "size": subsize,
                })
                cursor = subend
            result.append({
                "kind": "record", "type": kind, "offset": offset,
                "end": item_end, "size": size, "subrecords": subrecords,
            })
            offset = item_end

    visit(0, len(payload))
    return tuple(result)


def _compare_differential(old, new):
    if old[0] != new[0]:
        raise AssertionError("v3/v4 tree node kind differs")
    if old[0] == "group":
        old_header, new_header = old[1], new[1]
        old_size = struct.unpack_from("<I", old_header)[0]
        new_size = struct.unpack_from("<I", new_header)[0]
        group_label = old_header[4:8]
        expected_size_delta = 21 if group_label == b"LTEX" else 0
        expected_header = bytearray(old_header)
        struct.pack_into("<I", expected_header, 0, old_size + expected_size_delta)
        if bytes(expected_header) != new_header:
            raise AssertionError("group header metadata or size differs")
        if len(old[2]) != len(new[2]):
            raise AssertionError("group child count differs")
        for left, right in zip(old[2], new[2]):
            _compare_differential(left, right)
        return
    if old[1] != new[1]:
        raise AssertionError("record kind differs")
    kind = old[1]
    old_header, new_header = old[2], new[2]
    old_size = struct.unpack_from("<I", old_header)[0]
    expected_size_delta = 7 if kind == b"LTEX" else 0
    expected_header = bytearray(old_header)
    struct.pack_into("<I", expected_header, 0, old_size + expected_size_delta)
    if bytes(expected_header) != new_header:
        raise AssertionError("record header metadata or size differs")
    old_subrecords, new_subrecords = old[3], new[3]
    if kind in (b"CELL", b"LAND"):
        if old_subrecords != new_subrecords:
            raise AssertionError("CELL/LAND bytes changed")
        return
    if kind == b"TES4":
        if len(old_subrecords) != len(new_subrecords):
            raise AssertionError("TES4 shape changed")
        for (left_kind, left), (right_kind, right) in zip(old_subrecords, new_subrecords):
            if left_kind != right_kind:
                raise AssertionError("TES4 subrecord order changed")
            if left_kind == b"CNAM":
                if left != b"Offline Grass Compiler v3\x00" or right != b"Offline Grass Compiler v4\x00":
                    raise AssertionError("TES4 version label is not the sole allowed change")
            elif left != right:
                raise AssertionError("TES4 non-version bytes changed")
        return
    if kind == b"WRLD":
        if len(old_subrecords) != len(new_subrecords):
            raise AssertionError("WRLD shape changed")
        for (left_kind, left), (right_kind, right) in zip(old_subrecords, new_subrecords):
            if left_kind != right_kind:
                raise AssertionError("WRLD subrecord order changed")
            expected_left = b"OGC_LandTextureSelectionV3World\x00"
            expected_right = b"OGC_LandTextureSelectionV4World\x00"
            if left_kind == b"EDID":
                if left != expected_left or right != expected_right:
                    raise AssertionError("WRLD identity label is not exact")
            elif left != right:
                raise AssertionError("WRLD payload changed outside EDID")
        return
    if kind == b"LTEX":
        if len(old_subrecords) != 1 or len(new_subrecords) != 2:
            raise AssertionError("LTEX scalar shape is not exact")
        if old_subrecords[0][0] != b"EDID" or new_subrecords[0][0] != b"EDID":
            raise AssertionError("LTEX EDID order changed")
        form_id = struct.unpack_from("<I", old_header, 8)[0]
        label = {0x801: b"K0", 0x802: b"K1", 0x803: b"K2"}[form_id]
        if old_subrecords[0][1] != b"OGC_V3_" + label + b"\x00":
            raise AssertionError("v3 LTEX EDID changed")
        if new_subrecords[0][1] != b"OGC_V4_" + label + b"\x00":
            raise AssertionError("v4 LTEX EDID changed unexpectedly")
        if new_subrecords[1][0] != b"SNAM" or new_subrecords[1][1] != bytes((CONTRACT.SCALAR_FINGERPRINTS[label.decode()],)):
            raise AssertionError("v4 scalar fingerprint is not exact")
        return
    raise AssertionError(f"unhandled record type {kind!r}")


def _compare_fixture_differential(old, new):
    if len(old) != len(new):
        raise AssertionError("v3/v4 root record count differs")
    for left, right in zip(old, new):
        _compare_differential(left, right)


def _assert_exact_v3_v4_byte_differential(old: bytes, new: bytes) -> None:
    """Require the exact aligned edits and three inserted SNAM records."""
    if len(new) - len(old) != 21:
        raise AssertionError("v4 must add exactly three seven-byte SNAM records")
    old_entries = _raw_entries(old)
    new_entries = _raw_entries(new)
    old_ltex = [entry for entry in old_entries
                if entry["kind"] == "record" and entry["type"] == b"LTEX"]
    new_ltex = [entry for entry in new_entries
                if entry["kind"] == "record" and entry["type"] == b"LTEX"]
    if len(old_ltex) != 3 or len(new_ltex) != 3:
        raise AssertionError("v3/v4 must contain exactly three LTEX records")
    if any(len(entry["subrecords"]) != 1 for entry in old_ltex) or any(
        [sub["kind"] for sub in entry["subrecords"]] != [b"EDID", b"SNAM"]
        for entry in new_ltex
    ):
        raise AssertionError("v3/v4 LTEX subrecord shape is not exact")
    old_insertion_boundaries = tuple(entry["end"] for entry in old_ltex)
    new_insertion_starts = tuple(entry["subrecords"][1]["offset"] for entry in new_ltex)
    insertion = {
        index: new[index:index + 7] for index in new_insertion_starts
    }
    expected_insertions = {
        new_ltex[0]["subrecords"][1]["offset"]: b"SNAM\x01\x00\x11",
        new_ltex[1]["subrecords"][1]["offset"]: b"SNAM\x01\x00\x22",
        new_ltex[2]["subrecords"][1]["offset"]: b"SNAM\x01\x003",
    }
    if insertion != expected_insertions:
        raise AssertionError(f"unexpected SNAM insertion bytes: {insertion!r}")

    # These are offsets in the frozen v3 byte stream.  The corresponding v4
    # offset is shifted by each preceding seven-byte insertion.  The map is
    # intentionally explicit so a parser that drops header bytes cannot make
    # an unapproved edit appear equivalent.
    def version_digit(phrase: bytes) -> int:
        start = old.find(phrase)
        if start < 0 or old.find(phrase, start + 1) >= 0:
            raise AssertionError(f"version phrase is not unique: {phrase!r}")
        return start + phrase.index(b"3")

    ltex_group = next(entry for entry in old_entries
                      if entry["kind"] == "group" and entry["type"] == b"LTEX")
    expected_replacements = {
        version_digit(b"Offline Grass Compiler v3"): (0x33, 0x34, "TES4 version label"),
        ltex_group["offset"] + 4: (0x90, 0xA5, "LTEX group size"),
        old_ltex[0]["offset"] + 4: (0x10, 0x17, "LTEX K0 record size"),
        version_digit(b"OGC_V3_K0"): (0x33, 0x34, "LTEX K0 version label"),
        old_ltex[1]["offset"] + 4: (0x10, 0x17, "LTEX K1 record size"),
        version_digit(b"OGC_V3_K1"): (0x33, 0x34, "LTEX K1 version label"),
        old_ltex[2]["offset"] + 4: (0x10, 0x17, "LTEX K2 record size"),
        version_digit(b"OGC_V3_K2"): (0x33, 0x34, "LTEX K2 version label"),
        version_digit(b"OGC_LandTextureSelectionV3World"): (0x33, 0x34, "WRLD version label"),
    }

    def shifted(offset: int) -> int:
        return offset + 7 * sum(
            start <= offset for start in old_insertion_boundaries
        )

    actual_replacements = {
        old_index: (old[old_index], new[shifted(old_index)])
        for old_index in range(len(old))
        if old[old_index] != new[shifted(old_index)]
    }
    if actual_replacements != {
        offset: pair[:2] for offset, pair in expected_replacements.items()
    }:
        raise AssertionError(
            f"unexpected aligned v3/v4 changes: {actual_replacements!r}"
        )
    insertion_positions = {
        index
        for start in new_insertion_starts
        for index in range(start, start + 7)
    }
    actual_non_insertions = {
        index: new[index]
        for index in range(len(new))
        if index not in insertion_positions
        and new[index] != old[index - 7 * sum(
            start <= index - 1 for start in new_insertion_starts
        )]
    }
    if set(actual_non_insertions) != {
        shifted(offset) for offset in expected_replacements
    }:
        raise AssertionError("unexpected v4 non-insertion offset set")
    if len(expected_replacements) != 9 or len(insertion_positions) != 21:
        raise AssertionError("v3/v4 differential edit counts are not exact")


def _refusal(failure: str) -> bytes:
    spec, _ = CONTRACT.load_spec()
    value = {
        "schema": 4, "event": CONTRACT.TERMINAL_EVENT, "contract": CONTRACT.CONTRACT,
        "runtime_target": spec["runtime_target_label"], "fixture_sha256": spec["fixture_sha256"],
        "artifact_id": spec["artifact_binding"]["artifact_id"],
        "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
        "run_id": "run-01", "role": "run-01", "repetition": 1,
        "status": "refused", "observation_count": 0, "native_execution": True,
        "failure": failure,
    }
    return (json.dumps(value, separators=(",", ":")) + "\n").encode("ascii")


def _complete() -> bytes:
    spec, _ = CONTRACT.load_spec()
    records = []
    for case in spec["cases"]:
        for ordinal, point in enumerate(case["request"]["points"]):
            records.append({
                "schema": 4, "event": CONTRACT.OBSERVATION_EVENT, "contract": CONTRACT.CONTRACT,
                "runtime_target": spec["runtime_target_label"], "fixture_sha256": spec["fixture_sha256"],
                "artifact_id": spec["artifact_binding"]["artifact_id"],
                "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
                "run_id": "run-01", "repetition": 1, "case_id": case["case_id"],
                "point_ordinal": ordinal, "point_order": case["request"]["point_order"][ordinal],
                "query_position": point, "returned_label": None, "identity_relation": "no-texture",
            })
    terminal = json.loads(_refusal("allocation-failure"))
    terminal.pop("failure")
    terminal["status"] = "complete"
    terminal["observation_count"] = 25
    return ("\n".join(json.dumps(item, separators=(",", ":")) for item in records + [terminal]) + "\n").encode("ascii")


class LandTextureSelectionV4Tests(unittest.TestCase):
    def test_spec_artifact_and_frozen_v3_identity(self):
        spec, digest = CONTRACT.load_spec()
        self.assertEqual(digest, CONTRACT.SEMANTIC_FIXTURE_SHA256)
        self.assertEqual(digest, "0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179")
        self.assertEqual(spec["artifact_binding"]["artifact_size"], 120999)
        self.assertEqual(spec["artifact_binding"]["artifact_sha256"], CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(CONTRACT.BASE_ARTIFACT_SHA256, "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2")
        self.assertEqual(CONTRACT.SCALAR_FINGERPRINTS, {"K0": 17, "K1": 34, "K2": 51})
        self.assertEqual(len(GENERATOR.build_fixture().bytes), CONTRACT.ARTIFACT_SIZE)
        self.assertEqual(hashlib.sha256(GENERATOR.build_fixture().bytes).hexdigest(), CONTRACT.ARTIFACT_SHA256)

    def test_v3_v4_structural_differential_and_negative_mutation(self):
        old = V3_GENERATOR.build_fixture().bytes
        new = GENERATOR.build_fixture().bytes
        _compare_fixture_differential(_parse(old), _parse(new))
        _assert_exact_v3_v4_byte_differential(old, new)
        mutated = bytearray(new)
        cell = mutated.find(b"CELL")
        self.assertGreaterEqual(cell, 0)
        mutated[cell + 24 + 6 + 1] ^= 1
        with self.assertRaises(AssertionError):
            _compare_fixture_differential(_parse(old), _parse(bytes(mutated)))

    def test_v3_v4_rejects_all_header_and_payload_mutations(self):
        old = V3_GENERATOR.build_fixture().bytes
        new = GENERATOR.build_fixture().bytes

        def mutate(signature: bytes, offset: int) -> bytes:
            mutated = bytearray(new)
            start = mutated.find(signature)
            self.assertGreaterEqual(start, 0, signature)
            mutated[start + offset] ^= 1
            return bytes(mutated)

        # Each mutation targets an independently required surface of the
        # differential.  A comparator that drops headers or payloads would
        # incorrectly accept at least one of these.
        mutations = (
            (b"CELL", 8, "record header"),
            (b"GRUP", 16, "group header"),
            (b"LAND", 8, "LAND record header"),
            (b"DATA", 6, "LAND DATA payload"),
            (b"BTXT", 6, "BTXT payload"),
            (b"ATXT", 6, "ATXT payload"),
            (b"VTXT", 6, "VTXT payload"),
        )
        for signature, offset, description in mutations:
            with self.subTest(description=description):
                with self.assertRaises(AssertionError):
                    _compare_fixture_differential(_parse(old), _parse(mutate(signature, offset)))

    def test_classifier_exhausts_direct_anonymous_and_refusal_domains(self):
        ids = CONTRACT.EXPECTED_TEXTURE_IDS
        for label in ("K0", "K1", "K2"):
            self.assertEqual(
                CONTRACT.classify_texture_result(
                    returned_form_id=ids[label], source_count=0,
                    scalar_value=CONTRACT.SCALAR_FINGERPRINTS[label], pointer_label=label,
                ), {"label": label, "identity_relation": "direct-form"})
        for index, label in enumerate(("K0", "K1", "K2")):
            self.assertEqual(
                CONTRACT.classify_texture_result(
                    returned_form_id=0, source_count=0,
                    scalar_value=CONTRACT.SCALAR_FINGERPRINTS[label], pointer_label="other",
                ), {"label": label, "identity_relation": "anonymous-fingerprint"})
        self.assertEqual(CONTRACT.classify_texture_result(returned_present=False, returned_form_id=None, source_count=0, scalar_value=None), {"label": None, "identity_relation": "no-texture"})
        self.assertEqual(CONTRACT.classify_texture_result(returned_form_id=0x900, source_count=0, scalar_value=17), {"failure": CONTRACT.TEXTURE_FAILURES[1]})
        self.assertEqual(CONTRACT.classify_texture_result(returned_form_id=0, source_count=1, scalar_value=17), {"failure": CONTRACT.TEXTURE_FAILURES[2]})
        self.assertEqual(CONTRACT.classify_texture_result(returned_form_id=0, source_count=0, scalar_value=17, fingerprints=(17, 17, 51)), {"failure": CONTRACT.TEXTURE_FAILURES[4]})
        self.assertEqual(CONTRACT.classify_texture_result(returned_form_id=0, source_count=0, scalar_value=99), {"failure": CONTRACT.TEXTURE_FAILURES[3]})

    def test_normalizer_is_strict_current_v4_only(self):
        self.assertEqual(NORMALIZER.detect_terminal(_refusal("unexpected-texture-provenance-anonymous-fingerprint-refused"), "run-01")["status"], "refused")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal(_refusal("unexpected-texture-provenance"), "run-01")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal(_refusal("unexpected-texture-provenance-nonzero-id-refused").replace(b'"schema":4', b'"schema":3'), "run-01")
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.detect_terminal(_refusal("allocation-failure").replace(b'"failure":"allocation-failure"', b'"failure":"unexpected-texture-provenance-pointer-0x1234"'), "run-01")
        result = NORMALIZER.normalize_probe_log(_complete())
        self.assertEqual(result["status"], "complete")
        self.assertEqual(result["observation_count"], 25)

    def test_normalizer_rejects_raw_identity_observation_fields(self):
        payload = json.loads(_complete().splitlines()[0])
        payload["pointer"] = "0x1234"
        lines = [_complete().splitlines()[0]]
        lines[0] = json.dumps(payload, separators=(",", ":"))
        with self.assertRaises(NORMALIZER.ContractError):
            NORMALIZER.normalize_probe_log(("\n".join(lines) + "\n").encode("ascii"))

    def test_normalizer_cli_publishes_exclusive_complete_output(self):
        with __import__("tempfile").TemporaryDirectory() as temporary:
            root = Path(temporary)
            root.chmod(0o700)
            raw = root / "raw.log"
            output = root / "LandTerminal.json"
            raw.write_bytes(_complete())
            command = [
                "python3", "-I", str(TOOLS / "normalize_land_texture_selection_v4.py"),
                "--terminal", "--input", str(raw), "--expected-run", "run-01",
                "--validate-only",
            ]
            validated = subprocess.run(command, capture_output=True, check=False)
            self.assertEqual(validated.returncode, 0, validated.stderr.decode())
            self.assertEqual(json.loads(validated.stdout)["status"], "complete")
            published = subprocess.run(
                ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v4.py"),
                 "--publish-validated", "--output", str(output)],
                input=validated.stdout, capture_output=True, check=False,
            )
            self.assertEqual(published.returncode, 0, published.stderr.decode())
            self.assertEqual(output.read_bytes(), validated.stdout)
            self.assertEqual(output.stat().st_mode & 0o777, 0o600)
            self.assertEqual(output.stat().st_uid, os.getuid())
            self.assertEqual(hashlib.sha256(output.read_bytes()).hexdigest(), hashlib.sha256(validated.stdout).hexdigest())

            collision = subprocess.run(
                ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v4.py"),
                 "--publish-validated", "--output", str(output)],
                input=validated.stdout, capture_output=True, check=False,
            )
            self.assertEqual(collision.returncode, 2)
            self.assertEqual(output.read_bytes(), validated.stdout)

            target = root / "symlink-target"
            target.write_bytes(b"untouched")
            symlink = root / "symlink-output"
            symlink.symlink_to(target)
            rejected = subprocess.run(
                ["python3", "-I", str(TOOLS / "normalize_land_texture_selection_v4.py"),
                 "--publish-validated", "--output", str(symlink)],
                input=validated.stdout, capture_output=True, check=False,
            )
            self.assertEqual(rejected.returncode, 2)
            self.assertTrue(symlink.is_symlink())
            self.assertEqual(target.read_bytes(), b"untouched")

    def test_v4_artifact_remains_historical_while_v6_is_current(self):
        env = RUNNER.environment_contract("run-01")
        self.assertEqual(env["GRASS_ORACLE_MODE"], "land-texture-v4")
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_MANIFEST_SHA256"], CONTRACT.SEMANTIC_FIXTURE_SHA256)
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256"], CONTRACT.ARTIFACT_SHA256)
        self.assertEqual(env["GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE"], str(CONTRACT.ARTIFACT_SIZE))
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v4-isolated.sh").read_text()
        self.assertIn("validation-win-land-v4/GrassOracle.dll", shell)
        self.assertIn(".land-v2-native.lock", shell)
        self.assertNotIn("land-texture-v3", shell)
        self.assertEqual(shell.count("proton_env=(env -i"), 1)
        self.assertNotIn("env -i", shell[shell.find("-- /usr/bin/bash"):])
        plugin = (ROOT / "src" / "Plugin.cpp").read_text()
        self.assertIn('"land-texture-v6"', plugin)
        self.assertNotIn('"land-texture-v5"', plugin)
        self.assertNotIn('"land-texture-v4"', plugin)
        self.assertNotIn('"land-texture-v3-provenance"', plugin)
        cmake = (ROOT / "CMakeLists.txt").read_text()
        self.assertIn("VERSION 0.3.76", cmake)
        self.assertIn("src/LandTextureSelectionProbeV6.cpp", cmake)

    def test_source_has_scalar_admission_and_privacy_boundaries(self):
        source = (ROOT / "src" / "LandTextureSelectionProbeV4.cpp").read_text()
        expected_failures = (
            "fixture-texture-k0-scalar-refused",
            "fixture-texture-k1-scalar-refused",
            "fixture-texture-k2-scalar-refused",
        )
        self.assertEqual(CONTRACT.SCALAR_ADMISSION_FAILURES, expected_failures)
        for index, value in enumerate(expected_failures):
            self.assertEqual(CONTRACT.scalar_admission_failure(index), value)
            self.assertIn(value, NORMALIZER.REFUSAL_FAILURES)
            self.assertIn(value, source)
        for invalid in (-1, 3, True, "0"):
            with self.assertRaises(CONTRACT.ContractError):
                CONTRACT.scalar_admission_failure(invalid)
        self.assertIn("kScalarAdmissionFailures", source)
        self.assertIn("ScalarAdmissionFailureName", source)
        for value in ("17", "34", "51"):
            self.assertIn(value, source)
        self.assertIn("specularExponent", source)
        self.assertIn("anonymous-fingerprint", source)
        for forbidden in ("pointer", "GetFormID()", "sourceFiles.array"):
            self.assertIn(forbidden, source)
        self.assertNotIn("std::to_string(texture", source)

    def test_dedicated_dll_and_package_pins_are_exact(self):
        dll = ROOT / "build" / "validation-win-land-v4" / "GrassOracle.dll"
        package = ROOT / "build" / "validation-win-land-v4" / "dist" / "GrassOracle-0.3.73.zip"
        self.assertEqual(dll.stat().st_mode & 0o777, 0o755)
        self.assertEqual(dll.stat().st_size, 1480704)
        self.assertEqual(hashlib.sha256(dll.read_bytes()).hexdigest(), "720cc1cb40da59315824770ff6b8237a32d7463c8f28076745671461c0d9d4aa")
        self.assertEqual(package.stat().st_size, 507944)
        self.assertEqual(hashlib.sha256(package.read_bytes()).hexdigest(), "be4d07efae6fecab28a40518f665269b42b122b61ef38eb100046515b4c73375")
        with zipfile.ZipFile(package) as archive:
            self.assertEqual(archive.namelist(), ["SKSE/", "SKSE/Plugins/", "SKSE/Plugins/GrassOracle.dll"])
            self.assertEqual(hashlib.sha256(archive.read("SKSE/Plugins/GrassOracle.dll")).hexdigest(), "720cc1cb40da59315824770ff6b8237a32d7463c8f28076745671461c0d9d4aa")
        shell = (ROOT / "scripts" / "run-oracle-land-texture-v4-isolated.sh").read_text()
        self.assertIn('dll_sha256="720cc1cb40da59315824770ff6b8237a32d7463c8f28076745671461c0d9d4aa"', shell)


if __name__ == "__main__":
    unittest.main()
