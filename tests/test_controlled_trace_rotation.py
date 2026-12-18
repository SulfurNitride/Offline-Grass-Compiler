#!/usr/bin/env python3
"""Offline tests for the closed trace-positive private derivative patcher."""

from __future__ import annotations

import hashlib
import importlib.util
import os
import stat
import tempfile
import unittest
from pathlib import Path
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "patch_controlled_trace_rotation", ROOT / "tools" / "patch_controlled_trace_rotation.py"
)
assert SPEC and SPEC.loader
PATCHER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PATCHER)


class ControlledTraceRotationTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.source = self.root / "source.nif"
        self.destination = self.root / "trace.nif"
        self.offset = 8
        self.source_words = (0x01020304,) * 9
        self.trace_words = tuple(word ^ 0x01000000 for word in self.source_words)
        payload = bytearray(range(64))
        for index, word in enumerate(self.source_words):
            payload[self.offset + index * 4 : self.offset + (index + 1) * 4] = word.to_bytes(
                4, "little"
            )
        self.source.write_bytes(payload)
        self.source.chmod(0o600)
        changed = tuple(
            self.offset + index * 4 + byte
            for index, (source_word, trace_word) in enumerate(
                zip(self.source_words, self.trace_words)
            )
            for byte in range(4)
            if ((source_word >> (byte * 8)) & 0xFF)
            != ((trace_word >> (byte * 8)) & 0xFF)
        )
        self.patcher = mock.patch.multiple(
            PATCHER,
            SOURCE_SIZE=64,
            SOURCE_SHA256=hashlib.sha256(payload).hexdigest(),
            MATRIX_OFFSET=self.offset,
            EXPECTED_WORDS=self.source_words,
            TRACE_POSITIVE_WORDS=self.trace_words,
            EXPECTED_CHANGED_OFFSETS=changed,
        )
        self.patcher.start()

    def tearDown(self) -> None:
        self.patcher.stop()
        self.temp.cleanup()

    def test_exact_patch_shape_and_unchanged_bytes(self) -> None:
        digest = PATCHER.create_derivative(self.source, self.destination)
        result = self.destination.read_bytes()
        self.assertEqual(len(result), 64)
        self.assertEqual(digest, hashlib.sha256(result).hexdigest())
        self.assertEqual(PATCHER._words(result), self.trace_words)
        changed = [index for index, (left, right) in enumerate(zip(self.source.read_bytes(), result)) if left != right]
        self.assertEqual(tuple(changed), PATCHER.EXPECTED_CHANGED_OFFSETS)
        self.assertEqual(stat.S_IMODE(self.destination.stat().st_mode), 0o600)

    def test_wrong_source_words_and_outside_mutation_refuse(self) -> None:
        wrong_words = bytearray(self.source.read_bytes())
        wrong_words[0] ^= 1
        self.source.write_bytes(wrong_words)
        self.source.chmod(0o600)
        with self.assertRaisesRegex(ValueError, "source-hash-refused"):
            PATCHER.create_derivative(self.source, self.destination)
        self.assertFalse(self.destination.exists())

    def test_source_symlink_and_destination_sentinel_are_not_followed(self) -> None:
        alias = self.root / "source-alias.nif"
        alias.symlink_to(self.source)
        with self.assertRaisesRegex(ValueError, "source-identity-refused"):
            PATCHER.create_derivative(alias, self.destination)
        sentinel = self.root / "outside-sentinel"
        sentinel.write_text("untouched", encoding="ascii")
        self.destination.symlink_to(sentinel)
        with self.assertRaisesRegex(ValueError, "destination-exists"):
            PATCHER.create_derivative(self.source, self.destination)
        self.assertEqual(sentinel.read_text(encoding="ascii"), "untouched")

    def test_wrong_expected_hash_refuses_before_destination_creation(self) -> None:
        with mock.patch.object(PATCHER, "SOURCE_SHA256", "0" * 64):
            with self.assertRaisesRegex(ValueError, "source-hash-refused"):
                PATCHER.create_derivative(self.source, self.destination)
        self.assertFalse(self.destination.exists())


if __name__ == "__main__":
    unittest.main()
