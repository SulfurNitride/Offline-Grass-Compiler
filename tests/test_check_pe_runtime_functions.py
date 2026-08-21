#!/usr/bin/env python3
"""Synthetic tests for the bounded PE32+ runtime-function checker."""

from __future__ import annotations

import struct
import subprocess
import sys
import unittest


TOOLS = __import__("pathlib").Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import check_pe_runtime_functions as checker  # noqa: E402


def synthetic_pe(
    *,
    entries: list[tuple[int, int, int]] | None = None,
    exception_size: int | None = None,
    exception_rva: int = 0x3000,
    section_count: int = 2,
    optional_size: int = 0xF0,
    magic: int = 0x20B,
    directory_count: int = 16,
    section_table_truncated: bool = False,
    virtual_overlap: bool = False,
    raw_overlap: bool = False,
) -> bytearray:
    entries = entries or [(0x1100, 0x1120, 0x4000), (0x1120, 0x1140, 0x4010)]
    exception_size = exception_size if exception_size is not None else len(entries) * 12
    image_size = 0x5000
    section_table_size = section_count * 40
    file_size = 0x800 + min(max(0, exception_size), 0x1000)
    data = bytearray(max(file_size, 0x800))
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    pe = 0x80
    data[pe:pe + 4] = b"PE\0\0"
    struct.pack_into(
        "<HHIIIHH",
        data,
        pe + 4,
        0x8664,
        section_count,
        0,
        0,
        0,
        optional_size,
        0,
    )
    optional = pe + 24
    if optional_size >= 2:
        struct.pack_into("<H", data, optional, magic)
    if optional_size >= 60:
        struct.pack_into("<I", data, optional + 56, image_size)
    if optional_size >= 112:
        struct.pack_into("<I", data, optional + 108, directory_count)
    if optional_size >= 144:
        struct.pack_into("<II", data, optional + 112 + 3 * 8, exception_rva, exception_size)
    section_table = optional + optional_size
    if section_table_truncated:
        data = data[:section_table + max(0, section_table_size - 1)]
    else:
        data.extend(b"\0" * max(0, section_table + section_table_size - len(data)))
    sections = [
        (0x1000, 0x1000, 0x400, 0x200, 0x60000020),
        (0x3000, 0x1000, 0x600, 0x400, 0x40000040),
    ]
    if virtual_overlap:
        sections[1] = (0x1800, 0x1000, 0x600, 0x400, 0x40000040)
    if raw_overlap:
        sections[1] = (0x3000, 0x1000, 0x500, 0x400, 0x40000040)
    for index, (va, vsize, raw, rsize, characteristics) in enumerate(sections[:section_count]):
        offset = section_table + index * 40
        if offset + 40 > len(data):
            break
        struct.pack_into(
            "<IIIIIIHHI",
            data,
            offset + 8,
            vsize,
            va,
            rsize,
            raw,
            0,
            0,
            0,
            0,
            characteristics,
        )
        data.extend(b"\0" * max(0, raw + rsize - len(data)))
    if section_table_truncated:
        return data
    if exception_size <= checker.MAX_EXCEPTION_DIRECTORY_BYTES:
        data.extend(b"\0" * max(0, 0x3000 + max(exception_size, 0) - len(data)))
    for index, entry in enumerate(entries):
        offset = 0x600 + index * 12
        if offset + 12 <= len(data):
            struct.pack_into("<III", data, offset, *entry)
    return data


class RuntimeFunctionCheckerTests(unittest.TestCase):
    def test_cli_missing_input_does_not_echo_path(self) -> None:
        marker = "/definitely/missing/grass_oracle_pe_checker_marker_7f3a"
        completed = subprocess.run(
            [
                sys.executable,
                str(TOOLS / "check_pe_runtime_functions.py"),
                marker,
                "--target-rva",
                "0x1130",
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertNotEqual(completed.returncode, 0)
        self.assertEqual(completed.stdout, "")
        self.assertEqual(
            completed.stderr.strip(),
            "PE runtime-function check failed: input unavailable",
        )
        self.assertNotIn(marker, completed.stdout + completed.stderr)

    def test_valid_target_coverage_and_no_coverage(self) -> None:
        parsed = checker.parse_pe_runtime_functions(synthetic_pe(), 0x1130)
        self.assertEqual(parsed["pdata_entries"], 2)
        self.assertEqual(parsed["covering_entries"], 1)
        self.assertEqual(
            checker.parse_pe_runtime_functions(synthetic_pe(), 0x1200)["covering_entries"],
            0,
        )

    def test_exact_expected_interval_contract(self) -> None:
        parsed = checker.parse_pe_runtime_functions(
            synthetic_pe(),
            0x1130,
            expected_begin_rva=0x1120,
            expected_end_rva=0x1140,
        )
        self.assertTrue(parsed["expected_interval_match"])
        self.assertNotIn("expected_begin_rva", parsed)
        self.assertNotIn("expected_end_rva", parsed)

        for expected_begin, expected_end in (
            (0x1100, 0x1120),
            (0x1120, 0x1130),
        ):
            with self.assertRaises(checker.PeFormatError):
                checker.parse_pe_runtime_functions(
                    synthetic_pe(),
                    0x1130,
                    expected_begin,
                    expected_end,
                )

        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(
                synthetic_pe(),
                0x1200,
                0x1120,
                0x1140,
            )
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(
                synthetic_pe(
                    entries=[(0x1100, 0x1140, 0x4000), (0x1120, 0x1160, 0x4010)]
                ),
                0x1130,
                0x1100,
                0x1140,
            )

    def test_bad_headers_and_truncation_fail_closed(self) -> None:
        for mutate in (
            lambda data: data.__setitem__(slice(0, 2), b"ZZ"),
            lambda data: data.__setitem__(slice(0x80, 0x84), b"NOPE"),
            lambda data: struct.pack_into("<H", data, 0x98, 0x10B),
            lambda data: data.__setitem__(slice(0x80 + 24 + 0xF0, None), b""),
        ):
            data = synthetic_pe()
            mutate(data)
            with self.assertRaises(checker.PeFormatError):
                checker.parse_pe_runtime_functions(bytes(data), 0x1130)
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(bytes(synthetic_pe(section_table_truncated=True)), 0x1130)

    def test_directory_mapping_size_and_section_overlap_fail(self) -> None:
        for kwargs in (
            {"exception_rva": 0x7000},
            {"exception_size": 13},
            {"virtual_overlap": True},
            {"raw_overlap": True},
        ):
            with self.assertRaises(checker.PeFormatError):
                checker.parse_pe_runtime_functions(bytes(synthetic_pe(**kwargs)), 0x1130)

    def test_runtime_entry_bounds_order_and_executable_mapping_fail(self) -> None:
        for entries in (
            [(0x1120, 0x1110, 0x5000)],
            [(0x1120, 0x1140, 0x5000), (0x1130, 0x1150, 0x5010)],
            [(0x3000, 0x3020, 0x5000)],
            [(0x1100, 0x1120, 0)],
        ):
            with self.assertRaises(checker.PeFormatError):
                checker.parse_pe_runtime_functions(bytes(synthetic_pe(entries=entries)), 0x1130)

    def test_optional_directory_and_overflow_limits_fail(self) -> None:
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(
                bytes(synthetic_pe(optional_size=120)), 0x1130
            )
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(
                bytes(synthetic_pe(directory_count=3)), 0x1130
            )
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(
                bytes(synthetic_pe(exception_size=checker.MAX_EXCEPTION_DIRECTORY_BYTES + 1)),
                0x1130,
            )
        overflowing_image = synthetic_pe()
        struct.pack_into("<I", overflowing_image, 0x98 + 56, 0x2000)
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(bytes(overflowing_image), 0x1130)
        with self.assertRaises(checker.PeFormatError):
            checker.parse_pe_runtime_functions(bytes(synthetic_pe()), 0x1_0000_0000)


if __name__ == "__main__":
    unittest.main()
