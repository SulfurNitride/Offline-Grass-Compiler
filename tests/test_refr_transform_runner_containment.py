#!/usr/bin/env python3
"""Synthetic containment and identity tests for the REFR runner helpers."""

from __future__ import annotations

import hashlib
import os
import stat
import sys
import tempfile
import unittest
from pathlib import Path


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import refr_transform_runner_security as security  # noqa: E402


class RefrTransformRunnerContainmentTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.private = self.root / "private"
        self.private.mkdir(mode=0o700)
        os.chmod(self.private, 0o700)

    def tearDown(self) -> None:
        self.temp.cleanup()

    def write(self, path: Path, value: bytes = b"fixture") -> str:
        path.write_bytes(value)
        os.chmod(path, 0o600)
        return hashlib.sha256(value).hexdigest()

    def test_hardlink_symlink_and_unsafe_mode_rejected(self) -> None:
        source = self.private / "source.bin"
        digest = self.write(source)
        os.link(source, self.private / "hardlink.bin")
        with self.assertRaisesRegex(ValueError, "hardlinked"):
            security.require_private_file(self.private / "hardlink.bin")

        os.symlink(source, self.private / "link.bin")
        with self.assertRaisesRegex(ValueError, "symlink"):
            security.require_private_file(self.private / "link.bin")
        (self.private / "hardlink.bin").unlink()

        os.chmod(source, 0o640)
        with self.assertRaisesRegex(ValueError, "owner-only"):
            security.require_private_file(source)
        os.chmod(source, 0o600)
        identity = security.require_private_file(source, expected_sha256=digest)
        self.assertEqual(identity.inode, source.stat().st_ino)

    def test_identity_and_hash_swap_rejected(self) -> None:
        source = self.private / "source.bin"
        digest = self.write(source, b"before")
        identity = security.require_private_file(source)
        source.write_bytes(b"after")
        with self.assertRaisesRegex(ValueError, "identity changed"):
            security.require_private_file(source, expected=identity)
        os.chmod(source, 0o600)
        with self.assertRaisesRegex(ValueError, "hash changed"):
            security.require_private_file(source, expected_sha256=digest)

    def test_secure_copy_and_output_containment(self) -> None:
        source = self.root / "SkyrimSE.exe"
        value = b"immutable executable snapshot"
        digest = self.write(source, value)
        source_identity = security.require_private_file(source, owner_only=False)
        destination = self.private / "SkyrimSE.exe"
        copied = security.secure_copy(
            source, destination, self.private, source_identity, digest
        )
        self.assertEqual(destination.read_bytes(), value)
        self.assertEqual(copied.inode, destination.stat().st_ino)
        self.assertEqual(stat.S_IMODE(destination.stat().st_mode), 0o600)

        outside = self.root / "outside"
        outside.mkdir(mode=0o700)
        with self.assertRaisesRegex(ValueError, "outside"):
            security.secure_write(outside / "leak", self.private, b"no")

        outside_target = self.root / "outside-target"
        outside_target.write_bytes(b"must remain unchanged")
        redirected = self.private / "redirected"
        os.symlink(outside_target, redirected)
        security.secure_write(redirected, self.private, b"private replacement")
        self.assertEqual(outside_target.read_bytes(), b"must remain unchanged")
        self.assertEqual(redirected.read_bytes(), b"private replacement")
        self.assertFalse(redirected.is_symlink())

    def test_path_replacement_and_dedicated_cleanup_reject(self) -> None:
        child, identity = security.create_private_dir(self.private, "run")
        replacement = self.private / "replacement"
        replacement.mkdir(mode=0o700)
        with self.assertRaisesRegex(ValueError, "identity changed"):
            security.remove_exact_child(self.private, replacement, identity)
        security.remove_exact_child(self.private, child, identity)
        self.assertFalse(child.exists())

        with self.assertRaisesRegex(ValueError, "single path"):
            security.create_private_dir(self.root, "../escape")

    def test_cleanup_quarantine_leaves_detected_basename_replacement(self) -> None:
        child, identity = security.create_private_dir(self.private, "run")
        (child / "expected-marker").write_bytes(b"expected")
        os.chmod(child / "expected-marker", 0o600)
        original_rename = security.os.rename

        def replace_before_quarantine(
            source: str,
            destination: str,
            *,
            src_dir_fd: int,
            dst_dir_fd: int,
        ) -> None:
            # Simulate a basename replacement after the held identity check
            # and immediately before the quarantine rename.
            original_rename(
                source,
                ".expected-residue",
                src_dir_fd=src_dir_fd,
                dst_dir_fd=dst_dir_fd,
            )
            os.mkdir(source, mode=0o700, dir_fd=src_dir_fd)
            marker = self.private / source / "replacement-marker"
            marker.write_bytes(b"replacement")
            os.chmod(marker, 0o600)
            original_rename(
                source,
                destination,
                src_dir_fd=src_dir_fd,
                dst_dir_fd=dst_dir_fd,
            )

        security.os.rename = replace_before_quarantine
        try:
            with self.assertRaisesRegex(ValueError, "quarantine identity changed"):
                security.remove_exact_child(self.private, child, identity)
        finally:
            security.os.rename = original_rename

        self.assertTrue((self.private / ".expected-residue" / "expected-marker").is_file())
        self.assertFalse((self.private / "run").exists())
        quarantine_dirs = list(self.private.glob(".refr-quarantine-*"))
        self.assertEqual(len(quarantine_dirs), 1)
        self.assertTrue((quarantine_dirs[0] / "replacement-marker").is_file())


if __name__ == "__main__":
    unittest.main()
