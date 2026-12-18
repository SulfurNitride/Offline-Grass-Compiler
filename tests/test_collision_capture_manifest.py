from __future__ import annotations

import hashlib
import importlib.util
import os
import pathlib
import stat
import sys
import tempfile
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
HELPER_PATH = ROOT / "tools" / "write_collision_capture_manifest.py"


def load_helper():
    spec = importlib.util.spec_from_file_location("collision_capture_manifest", HELPER_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load manifest helper")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


HELPER = load_helper()


class CollisionCaptureManifestTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.temp.name)
        self.runtime = self.root / "runtime"
        self.capture = self.root / "capture"
        self.runtime.mkdir(mode=0o700)
        self.capture.mkdir(mode=0o700)
        for name, components in HELPER.SOURCE_SPECS:
            directory = self.runtime.joinpath(*components)
            directory.mkdir(mode=0o700, parents=True, exist_ok=True)
            (directory / name).write_bytes(f"{name}-held-bytes\n".encode("ascii"))
            (directory / name).chmod(0o600)
        self.capture_fd = os.open(self.capture, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC)
        self.runtime_fd = os.open(self.runtime, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC)
        capture_info = os.fstat(self.capture_fd)
        runtime_info = os.fstat(self.runtime_fd)
        self.args = (
            self.capture_fd,
            capture_info.st_dev,
            capture_info.st_ino,
            self.runtime_fd,
            runtime_info.st_dev,
            runtime_info.st_ino,
        )

    def tearDown(self) -> None:
        os.close(self.capture_fd)
        os.close(self.runtime_fd)
        self.temp.cleanup()

    def test_only_current_schema22_plugin_identity_is_audited(self) -> None:
        current = "400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766"
        historical = "65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e"
        self.assertEqual(HELPER.EXPECTED_PLUGIN_SHA256, current)
        with self.assertRaises(HELPER.PublicationError):
            HELPER._require_audited_hash(historical, current, "plugin-source")
        self.assertEqual(HELPER._require_audited_hash(current, current, "plugin-source"), current)

    def test_success_hashes_held_capture_bytes_and_publishes_exact_six_lines(self) -> None:
        payload = HELPER.publish_manifest(*self.args)
        self.assertEqual(payload, (self.capture / "SHA256SUMS").read_bytes())
        lines = payload.decode("ascii").splitlines()
        self.assertEqual(len(lines), 6)
        self.assertEqual(
            lines[:3],
            [
                f"{hashlib.sha256((self.capture / name).read_bytes()).hexdigest()}  {name}"
                for name, _ in HELPER.SOURCE_SPECS
            ],
        )
        self.assertEqual(
            stat.S_IMODE((self.capture / "SHA256SUMS").stat().st_mode), 0o600
        )
        for name, _ in HELPER.SOURCE_SPECS:
            self.assertEqual(stat.S_IMODE((self.capture / name).stat().st_mode), 0o600)

    def test_existing_manifest_regular_or_symlink_refuses_without_touching_sentinel(self) -> None:
        manifest = self.capture / "SHA256SUMS"
        manifest.write_bytes(b"existing\n")
        with self.assertRaises(HELPER.PublicationError):
            HELPER.publish_manifest(*self.args)
        self.assertEqual(manifest.read_bytes(), b"existing\n")
        self.assertFalse((self.capture / "GrassOracle.log").exists())
        self.assertFalse((self.capture / "NativeRunOutcome.json").exists())
        manifest.unlink()
        sentinel = self.root / "outside-sentinel"
        sentinel.write_bytes(b"must-remain")
        manifest.symlink_to(sentinel)
        with self.assertRaises(HELPER.PublicationError):
            HELPER.publish_manifest(*self.args)
        self.assertEqual(sentinel.read_bytes(), b"must-remain")
        self.assertFalse((self.capture / "GrassOracle.log").exists())
        self.assertFalse((self.capture / "NativeRunOutcome.json").exists())

    def test_held_capture_root_survives_path_replacement(self) -> None:
        moved = self.root / "moved-capture"
        sentinel = self.root / "outside-root-sentinel"
        sentinel.write_bytes(b"must-remain")
        os.rename(self.capture, moved)
        self.capture.symlink_to(sentinel, target_is_directory=False)
        HELPER.publish_manifest(*self.args)
        self.assertTrue((moved / "SHA256SUMS").is_file())
        self.assertEqual(sentinel.read_bytes(), b"must-remain")
        self.capture.unlink()

    def test_source_truncation_after_read_fails_from_helper_invariant(self) -> None:
        real_read = HELPER.os.read
        mutated = False

        def truncate_after_read(fd: int, size: int) -> bytes:
            nonlocal mutated
            result = real_read(fd, size)
            if not mutated and result:
                mutated = True
                mutator = os.open(f"/proc/self/fd/{fd}", os.O_WRONLY)
                try:
                    os.ftruncate(mutator, 0)
                finally:
                    os.close(mutator)
            return result

        with mock.patch.object(HELPER.os, "read", side_effect=truncate_after_read):
            with self.assertRaises(HELPER.PublicationError) as refusal:
                HELPER.publish_manifest(*self.args)
        self.assertIn("source", str(refusal.exception))
        self.assertNotEqual(str(refusal.exception), "[Errno 22] Invalid argument")

    def test_source_growth_after_read_fails_from_helper_invariant(self) -> None:
        real_read = HELPER.os.read
        mutated = False

        def grow_after_read(fd: int, size: int) -> bytes:
            nonlocal mutated
            result = real_read(fd, size)
            if not mutated and result:
                mutated = True
                mutator = os.open(f"/proc/self/fd/{fd}", os.O_WRONLY)
                try:
                    os.lseek(mutator, 0, os.SEEK_END)
                    os.write(mutator, b"growth")
                finally:
                    os.close(mutator)
            return result

        with mock.patch.object(HELPER.os, "read", side_effect=grow_after_read):
            with self.assertRaises(HELPER.PublicationError) as refusal:
                HELPER.publish_manifest(*self.args)
        self.assertIn("source", str(refusal.exception))

    def test_final_manifest_entry_replacement_refuses_and_preserves_outside_sentinel(self) -> None:
        sentinel = self.root / "manifest-sentinel"
        sentinel.write_bytes(b"must-remain")
        real_write = HELPER.os.write
        swapped = False

        def swap_after_write(fd: int, payload: bytes) -> int:
            nonlocal swapped
            count = real_write(fd, payload)
            fd_target = os.readlink(f"/proc/self/fd/{fd}")
            if not swapped and payload and fd_target.endswith("/SHA256SUMS"):
                swapped = True
                manifest = self.capture / "SHA256SUMS"
                manifest.unlink()
                manifest.symlink_to(sentinel)
            return count

        with mock.patch.object(HELPER.os, "write", side_effect=swap_after_write):
            with self.assertRaises(HELPER.PublicationError) as refusal:
                HELPER.publish_manifest(*self.args)
        self.assertIn("manifest", str(refusal.exception))
        self.assertEqual(sentinel.read_bytes(), b"must-remain")

    def test_final_manifest_post_open_same_inode_mutation_refuses(self) -> None:
        real_read = HELPER.os.read
        mutated = False

        def mutate_manifest_before_read(fd: int, size: int) -> bytes:
            nonlocal mutated
            fd_target = os.readlink(f"/proc/self/fd/{fd}")
            if not mutated and fd_target.endswith("/SHA256SUMS"):
                mutated = True
                mutator_fd = os.open(f"/proc/self/fd/{fd}", os.O_RDWR)
                try:
                    os.lseek(mutator_fd, 0, os.SEEK_SET)
                    os.write(mutator_fd, b"X")
                finally:
                    os.close(mutator_fd)
            return real_read(fd, size)

        with mock.patch.object(HELPER.os, "read", side_effect=mutate_manifest_before_read):
            with self.assertRaises(HELPER.PublicationError) as refusal:
                HELPER.publish_manifest(*self.args)
        self.assertIn("readback", str(refusal.exception))

    def test_oversized_source_refuses_before_capture_publication(self) -> None:
        source = self.runtime.joinpath(*HELPER.SOURCE_SPECS[0][1], HELPER.SOURCE_SPECS[0][0])
        source.write_bytes(b"x" * (HELPER.MAX_SOURCE_BYTES + 1))
        with self.assertRaises(HELPER.PublicationError):
            HELPER.publish_manifest(*self.args)
        self.assertFalse((self.capture / "SHA256SUMS").exists())
        self.assertFalse((self.capture / "GrassOracle.log").exists())

    def test_cli_publication_failure_returns_bounded_failure_without_outcome(self) -> None:
        manifest = self.capture / "SHA256SUMS"
        manifest.write_bytes(b"existing\n")
        cli_args = (
            *self.args,
            HELPER.EXPECTED_PLUGIN_SHA256,
            HELPER.EXPECTED_PLUGIN_SHA256,
            HELPER.EXPECTED_ADDRESS_LIBRARY_SHA256,
        )
        with mock.patch.object(sys, "argv", [str(HELPER_PATH), *(str(value) for value in cli_args)]):
            self.assertEqual(HELPER.main(), 125)
        self.assertEqual(manifest.read_bytes(), b"existing\n")
        self.assertFalse((self.capture / "NativeRunOutcome.json").exists())

    def test_mismatched_audited_identity_refuses_before_capture_publication(self) -> None:
        with self.assertRaises(HELPER.PublicationError):
            HELPER.publish_manifest(
                *self.args,
                "0" * 64,
                HELPER.EXPECTED_PLUGIN_SHA256,
                HELPER.EXPECTED_ADDRESS_LIBRARY_SHA256,
            )
        self.assertFalse((self.capture / "GrassOracle.log").exists())
        self.assertFalse((self.capture / "SHA256SUMS").exists())


if __name__ == "__main__":
    unittest.main()
