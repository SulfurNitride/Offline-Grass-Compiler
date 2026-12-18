#!/usr/bin/env python3
"""Process-free F-283 PE section/relocation correspondence regressions."""

from __future__ import annotations

import copy
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
import get_land_texture_pe_correspondence as analyzer  # noqa: E402
import validate_get_land_texture_pe_correspondence as validator  # noqa: E402
import evaluate_get_land_texture_pe_correspondence as evaluator  # noqa: E402

IMAGE = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_IMAGE"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_IMAGE") else None
ADDRESS = Path(os.environ["OGC_STATIC_GET_LAND_TEXTURE_ADDRESS_LIBRARY"]) if os.environ.get(
    "OGC_STATIC_GET_LAND_TEXTURE_ADDRESS_LIBRARY") else None
REAL = IMAGE is not None and ADDRESS is not None and IMAGE.is_file() and ADDRESS.is_file()


def make_pe(*, payload: bytes | None = None, raw_size: int = 0x1000,
            virtual_size: int = 0x1000, second_va: int = 0x1B0000,
            reloc_words: list[int] | None = None,
            reloc_blob: bytes | None = None,
            machine: int = analyzer.MACHINE_X64,
            file_alignment: int = 0x200) -> bytes:
    """Build a tiny project-authored PE32+ image for pure parser tests."""
    if payload is None:
        payload = bytes((index * 17 + 3) & 0xFF for index in range(analyzer.TARGET_SIZE))
    dos_offset = 0x80
    header_size = 0x400
    text_raw = 0x400
    reloc_raw = 0x1400
    reloc_capacity = 0x400
    file_end = reloc_raw + reloc_capacity
    data = bytearray(file_end)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, dos_offset)
    data[dos_offset:dos_offset + 4] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", data, dos_offset + 4,
                     machine, 2, 0, 0, 0, 240, 0x2022)
    optional = dos_offset + 24
    struct.pack_into("<H", data, optional, analyzer.OPTIONAL_MAGIC_PE32_PLUS)
    struct.pack_into("<Q", data, optional + 24, 0x140000000)
    struct.pack_into("<I", data, optional + 32, 0x1000)
    struct.pack_into("<I", data, optional + 36, file_alignment)
    struct.pack_into("<I", data, optional + 56, 0x1B1000)
    struct.pack_into("<I", data, optional + 60, header_size)
    struct.pack_into("<I", data, optional + 108, 16)
    table = optional + 240
    data[table:table + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", data, table + 8,
                     virtual_size, 0x1A0000, raw_size, text_raw)
    struct.pack_into("<I", data, table + 36, 0x60000020)
    second = table + 40
    data[second:second + 8] = b".reloc\0\0"
    struct.pack_into("<IIII", data, second + 8,
                     0x1000, second_va, reloc_capacity, reloc_raw)
    struct.pack_into("<I", data, second + 36, 0x42000040)
    delta = analyzer.TARGET_RVA - 0x1A0000
    if raw_size > delta:
        available = min(len(payload), raw_size - delta)
        data[text_raw + delta:text_raw + delta + available] = payload[:available]
    if reloc_blob is None and reloc_words is not None:
        reloc_blob = struct.pack("<II", 0x1A0000,
                                 8 + 2 * len(reloc_words)) + b"".join(
                                     struct.pack("<H", word) for word in reloc_words)
    if reloc_blob:
        if len(reloc_blob) > reloc_capacity:
            raise ValueError("test relocation fixture exceeds capacity")
        data[reloc_raw:reloc_raw + len(reloc_blob)] = reloc_blob
        struct.pack_into("<II", data, optional + 112 + 5 * 8,
                         second_va, len(reloc_blob))
    return bytes(data)


class GetLandTexturePeCorrespondenceTests(unittest.TestCase):
    def test_project_fixture_raw_mapping_is_equal_and_bounded(self) -> None:
        value = analyzer.analyze_pe_bytes(make_pe())
        self.assertEqual(
            value["semantic_boundary"]["conclusion"],
            "standard-section-mapping-preserves-interval",
        )
        pe = value["pe"]
        self.assertTrue(pe["target_raw_backed"])
        self.assertTrue(pe["mapped_equals_raw"])
        self.assertEqual(pe["target_raw_interval_sha256"], pe["target_mapped_interval_sha256"])
        self.assertEqual(value["relocations"]["entry_count"], 0)
        self.assertFalse(value["semantic_boundary"]["nonpreferred_base_relocation_changes_target"])

    def test_target_zero_fill_and_mapped_difference_refuse(self) -> None:
        image = make_pe(raw_size=0x400)
        with self.assertRaises(analyzer.CorrespondenceError) as context:
            analyzer.analyze_pe_bytes(image)
        self.assertEqual(str(context.exception), "target-zero-fill")
        layout = analyzer._parse_layout(image)
        mapped, backed, mapping, _ = analyzer._map_rva(
            image, layout, analyzer.TARGET_RVA, analyzer.TARGET_SIZE,
        )
        self.assertFalse(backed)
        self.assertEqual(mapping, "section-zero-fill")
        payload = bytes((index * 17 + 3) & 0xFF for index in range(analyzer.TARGET_SIZE))
        self.assertNotEqual(hashlib.sha256(mapped).hexdigest(),
                            hashlib.sha256(payload).hexdigest())

    def test_headers_alignment_and_section_overlap_refuse(self) -> None:
        bad_machine = make_pe(machine=0x14C)
        with self.assertRaises(analyzer.CorrespondenceError):
            analyzer.analyze_pe_bytes(bad_machine)
        non_executable = bytearray(make_pe())
        struct.pack_into("<I", non_executable, 0x80 + 24 + 240 + 36, 0x60000020 & ~analyzer.IMAGE_SCN_MEM_EXECUTE)
        with self.assertRaisesRegex(analyzer.CorrespondenceError, "not executable"):
            analyzer.analyze_pe_bytes(bytes(non_executable))
        bad_alignment = make_pe(file_alignment=0x180)
        with self.assertRaises(analyzer.CorrespondenceError):
            analyzer.analyze_pe_bytes(bad_alignment)
        overlapping = make_pe(second_va=0x1A0000)
        with self.assertRaises(analyzer.CorrespondenceError):
            analyzer.analyze_pe_bytes(overlapping)
        malformed_header = bytearray(make_pe())
        struct.pack_into("<I", malformed_header, 0x80 + 24 + 60, 0x100)
        with self.assertRaises(analyzer.CorrespondenceError):
            analyzer.analyze_pe_bytes(bytes(malformed_header))

    def test_relocation_none_outside_inside_and_cross_boundary(self) -> None:
        none = analyzer.analyze_pe_bytes(make_pe())
        self.assertFalse(none["relocations"]["base_relocations_overlap_target"])
        outside = analyzer.analyze_pe_bytes(make_pe(reloc_words=[(10 << 12) | 0x000]))
        self.assertEqual(outside["relocations"]["dir64_count"], 1)
        self.assertFalse(outside["relocations"]["base_relocations_overlap_target"])
        inside = analyzer.analyze_pe_bytes(make_pe(reloc_words=[(10 << 12) | 0x450]))
        self.assertTrue(inside["relocations"]["base_relocations_overlap_target"])
        self.assertEqual(inside["relocations"]["overlap_count"], 1)
        self.assertEqual(inside["semantic_boundary"]["conclusion"],
                         "base-relocations-overlap-target")
        self.assertTrue(inside["semantic_boundary"]["nonpreferred_base_relocation_changes_target"])
        crossing = analyzer.analyze_pe_bytes(make_pe(reloc_words=[(10 << 12) | 0x44C]))
        self.assertEqual(crossing["relocations"]["overlap_count"], 1)

    def test_relocation_unknown_and_truncated_blocks_refuse(self) -> None:
        with self.assertRaises(analyzer.CorrespondenceError) as unknown:
            analyzer.analyze_pe_bytes(make_pe(reloc_words=[(5 << 12) | 0x450]))
        self.assertEqual(str(unknown.exception), "unknown relocation type")
        truncated = struct.pack("<IIH", 0x1A0000, 12, 0)
        with self.assertRaises(analyzer.CorrespondenceError):
            analyzer.analyze_pe_bytes(make_pe(reloc_blob=truncated))
        bad_size = struct.pack("<II", 0x1A0000, 7)
        with self.assertRaises(analyzer.CorrespondenceError):
            analyzer.analyze_pe_bytes(make_pe(reloc_blob=bad_size))

    def test_validator_rejects_mutations_and_duplicate_json(self) -> None:
        spec, _ = analyzer.static_ir.read_json(  # type: ignore[attr-defined]
            (TOOLS / "get_land_texture_pe_correspondence_spec.json").resolve(),
        )
        cases: list[dict[str, object]] = []
        for field in ("target", "pe", "loader", "relocations", "semantic_boundary"):
            mutated = copy.deepcopy(spec)
            value = mutated[field]
            if isinstance(value, dict):
                key = next(iter(value))
                if isinstance(value[key], bool):
                    value[key] = not value[key]
                elif isinstance(value[key], int):
                    value[key] += 1
                else:
                    value[key] = "mutated"
            cases.append(mutated)
        unknown = copy.deepcopy(spec)
        unknown["unexpected"] = True
        cases.append(unknown)
        for case in cases:
            with self.subTest(fields=list(case)):
                with tempfile.NamedTemporaryFile("w", suffix=".json") as handle:
                    json.dump(case, handle, separators=(",", ":"))
                    handle.flush()
                    with self.assertRaises(analyzer.CorrespondenceError):
                        validator.validate(Path(handle.name).resolve())
        with tempfile.NamedTemporaryFile("wb", suffix=".json") as handle:
            handle.write(b'{"schema":1,"schema":1}')
            handle.flush()
            with self.assertRaises(analyzer.static_ir.StaticIrError):  # type: ignore[attr-defined]
                analyzer.static_ir.read_json(Path(handle.name).resolve())  # type: ignore[attr-defined]

    def test_evaluator_is_structural_only_and_private_safe(self) -> None:
        spec_path = (TOOLS / "get_land_texture_pe_correspondence_spec.json").resolve()
        result = evaluator.evaluate(spec_path)
        self.assertEqual(result["selection"], "not-admitted")
        self.assertFalse(result["production_integration"])
        encoded = json.dumps(result, sort_keys=True)
        self.assertNotIn("/home/", encoded)
        self.assertNotIn("SkyrimSE", encoded)
        self.assertNotIn(".bin", encoded)

    def test_isolated_cli_paths_are_supported(self) -> None:
        spec = (TOOLS / "get_land_texture_pe_correspondence_spec.json").resolve()
        for script, expected in (
            (TOOLS / "validate_get_land_texture_pe_correspondence.py", 0),
            (TOOLS / "evaluate_get_land_texture_pe_correspondence.py", 0),
        ):
            completed = subprocess.run(
                [sys.executable, "-I", str(script), "--spec", str(spec)],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(completed.returncode, expected)
            self.assertNotIn("Traceback", completed.stderr)
        analyzer_cli = subprocess.run(
            [sys.executable, "-I", str(TOOLS / "get_land_texture_pe_correspondence.py"),
             "--image", "/missing", "--address-library", "/missing"],
            capture_output=True, text=True, check=False,
        )
        self.assertEqual(analyzer_cli.returncode, 2)
        self.assertNotIn("Traceback", analyzer_cli.stderr)

    @unittest.skipUnless(REAL, "explicit static inputs not configured")
    def test_real_result_is_repeatable_and_matches_spec(self) -> None:
        first = analyzer.analyze_inputs(IMAGE, ADDRESS)
        second = analyzer.analyze_inputs(IMAGE, ADDRESS)
        self.assertEqual(first, second)
        spec, _ = analyzer.static_ir.read_json(  # type: ignore[attr-defined]
            (TOOLS / "get_land_texture_pe_correspondence_spec.json").resolve(),
        )
        self.assertEqual(first, spec)
        self.assertEqual(first["semantic_boundary"]["conclusion"],
                         "standard-section-mapping-preserves-interval")
        self.assertTrue(first["pe"]["mapped_equals_raw"])
        self.assertFalse(first["relocations"]["base_relocations_overlap_target"])
        self.assertEqual(first["relocations"]["overlap_count"], 0)


if __name__ == "__main__":
    unittest.main()
