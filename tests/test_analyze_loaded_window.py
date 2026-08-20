#!/usr/bin/env python3
"""Synthetic tests for bounded loaded-window semantic analysis."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import analyze_loaded_window as analyzer  # noqa: E402


def instruction(rva: int, size: int, mnemonic: str, operands: str = "") -> dict[str, object]:
    return {"rva": rva, "size": size, "mnemonic": mnemonic, "operands": operands}


class AnalyzeLoadedWindowTests(unittest.TestCase):
    def test_complete_leaf_and_digest(self) -> None:
        result = analyzer.analyze_instructions(
            [
                instruction(0x1000, 4, "mov", "0x8(%rdi),%rax"),
                instruction(0x1004, 1, "ret"),
            ],
            0x1000,
            0x20,
        )
        self.assertTrue(result["complete"])
        self.assertEqual(result["terminal_rva_delta"], 4)
        self.assertEqual(result["instruction_count"], 2)
        self.assertEqual(len(result["semantic_sha256"]), 64)

    def test_conditional_direct_branch_requires_both_paths(self) -> None:
        result = analyzer.analyze_instructions(
            [
                instruction(0x1000, 2, "je", "0x1005"),
                instruction(0x1002, 1, "ret"),
                instruction(0x1005, 1, "ret"),
            ],
            0x1000,
            0x10,
        )
        self.assertTrue(result["complete"])

    def test_indirect_branch_fallthrough_and_external_target_fail(self) -> None:
        cases = (
            [instruction(0x1000, 2, "jmp", "*%rax")],
            [instruction(0x1000, 1, "nop")],
            [instruction(0x1000, 5, "jmp", "0x2000")],
            [instruction(0x1000, 5, "call", "0x1005"), instruction(0x1005, 1, "ret")],
        )
        for instructions in cases:
            with self.assertRaises(analyzer.DecodeError):
                analyzer.analyze_instructions(instructions, 0x1000, 0x10)

    def test_traps_system_transfers_and_far_returns_fail_closed(self) -> None:
        for mnemonic in (
            "int3", "int", "sysretq", "sysexit", "iretq", "hlt", "ud2", "lretq",
            "cli", "sti", "lgdt", "in", "out", "xabort", "jfoo", "unknown-op",
            "addbogus", "leax", "movbogus", "movsxbogus", "setbogus",
            "setnebogus", "setzz", "cmovbogus", "cmovnebogus", "cmovzz",
            "movx",
        ):
            with self.assertRaises(analyzer.DecodeError):
                analyzer.analyze_instructions(
                    [instruction(0x1000, 1, mnemonic), instruction(0x1001, 1, "ret")],
                    0x1000,
                    0x10,
                )

    def test_control_debug_test_registers_and_setssbsy_fail_closed(self) -> None:
        result = analyzer.analyze_instructions(
            [
                instruction(0x1000, 3, "mov", "0x8(%rdi),%rax"),
                instruction(0x1003, 3, "lea", "0x10(%rax),%rcx"),
                instruction(0x1006, 3, "test", "%rcx,%rcx"),
                instruction(0x1009, 3, "setne", "%cl"),
                instruction(0x100C, 1, "ret"),
            ],
            0x1000,
            0x10,
        )
        self.assertTrue(result["complete"])
        cases = (
            "%rax,%cr3",
            "%cr3,%rax",
            "%rax,%dr0",
            "%tr7,%rax",
            "rax,CR3",
            "%%rax,%%xcr0",
            "%fs:0x8(%rax),%rcx",
            "%rax,%ss",
        )
        for operands in cases:
            with self.assertRaises(analyzer.DecodeError):
                analyzer.analyze_instructions(
                    [instruction(0x1000, 3, "mov", operands), instruction(0x1003, 1, "ret")],
                    0x1000,
                    0x10,
                )
        for mnemonic in ("setss", "setssbsy"):
            with self.assertRaises(analyzer.DecodeError):
                analyzer.analyze_instructions(
                    [instruction(0x1000, 3, mnemonic, "%al"), instruction(0x1003, 1, "ret")],
                    0x1000,
                    0x10,
                )

    def test_bare_hex_direct_branch_target_is_normalized(self) -> None:
        result = analyzer.analyze_instructions(
            [
                instruction(0x1000, 2, "jmp", "1002"),
                instruction(0x1002, 1, "ret"),
            ],
            0x1000,
            0x10,
        )
        self.assertTrue(result["complete"])

    def test_missing_target_and_overlap_fail(self) -> None:
        with self.assertRaises(analyzer.DecodeError):
            analyzer.parse_objdump_listing(
                "  1000:\t90\t nop\n  1000:\tc3\t ret\n", 0x1000, 0x10
            )
        with self.assertRaises(analyzer.DecodeError):
            analyzer.analyze_instructions(
                [instruction(0x1000, 2, "je", "0x1001"), instruction(0x1002, 1, "ret")],
                0x1000,
                0x10,
            )
        with self.assertRaises(analyzer.DecodeError):
            analyzer.parse_objdump_listing(
                "  1000:\t90 90\t nop\n  1001:\tc3\t ret\n",
                0x1000,
                0x10,
            )

    def test_private_window_round_trip_uses_bounded_decoder(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "window.bin"
            path.write_bytes(bytes.fromhex("488b4708c3"))
            result = analyzer.analyze_window(path, 0x1000, 5)
            self.assertTrue(result["complete"])
            self.assertEqual(result["window_size"], 5)
            self.assertEqual(len(result["window_sha256"]), 64)


if __name__ == "__main__":
    unittest.main()
