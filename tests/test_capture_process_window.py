#!/usr/bin/env python3
"""Synthetic tests for runner-contained process/window observation helpers."""

from __future__ import annotations

import os
import hashlib
import stat
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import capture_process_window as capture  # noqa: E402


class CaptureProcessWindowTests(unittest.TestCase):
    def test_maps_parser_permissions_identity_and_rejects_deleted_overlap(self) -> None:
        maps = capture.parse_maps(
            "1000-2000 r-xp 00000000 00:01 2 /overlay/SkyrimSE.exe\n"
            "2000-3000 rw-p 00001000 00:01 2 /overlay/SkyrimSE.exe\n"
        )
        self.assertEqual(len(maps), 2)
        self.assertTrue(maps[0].readable)
        self.assertTrue(maps[0].executable)
        self.assertEqual((maps[0].device_major, maps[0].device_minor, maps[0].inode), (0, 1, 2))
        with self.assertRaises(capture.ObservationError):
            capture.parse_maps("1000-1000 r-xp 00000000 00:01 2 bad\n")
        with self.assertRaises(capture.ObservationError):
            capture.parse_maps("not maps\n")
        with self.assertRaises(capture.ObservationError):
            capture.parse_maps(
                "1000-2000 r-xp 00000000 00:01 2 image\n"
                "1fff-3000 r--p 00001000 00:01 2 image\n"
            )
        with self.assertRaises(capture.ObservationError):
            capture.parse_maps("1000-2000 r-xp 00000000 00:01 2 image (deleted)\n")

    def test_pe32_plus_header_is_bounded(self) -> None:
        data = bytearray(0x200)
        data[:2] = b"MZ"
        struct.pack_into("<I", data, 0x3C, 0x80)
        data[0x80:0x84] = b"PE\0\0"
        struct.pack_into("<H", data, 0x80 + 20, 0xF0)
        optional = 0x80 + 24
        struct.pack_into("<H", data, optional, 0x20B)
        struct.pack_into("<Q", data, optional + 24, 0x140000000)
        struct.pack_into("<I", data, optional + 56, 0x4000)
        parsed = capture.parse_pe_image(bytes(data))
        self.assertEqual((parsed.preferred_base, parsed.image_size), (0x140000000, 0x4000))
        with self.assertRaises(capture.ObservationError):
            capture.parse_pe_image(bytes(data[:0x90]))
        data[0x80:0x84] = b"NOPE"
        with self.assertRaises(capture.ObservationError):
            capture.parse_pe_image(bytes(data))

    def test_thread_descendants_include_nonleader_children_and_caps(self) -> None:
        self.assertEqual(
            capture.collect_thread_children([(100, ""), (101, "202")]), [202]
        )
        self.assertEqual(
            capture.collect_thread_children([(100, "202"), (101, "202 203")]), [202, 203]
        )

        def fake_tasks(pid: int) -> list[int]:
            return [pid, pid + 1]

        def fake_children(pid: int, tid: int) -> str:
            return "101" if pid == 100 and tid == 101 else ""

        root_identity = capture.ProcessIdentity(100, os.getuid(), 77)
        with mock.patch.object(capture, "_read_process_identity", return_value=root_identity), mock.patch.object(
            capture.os,
            "stat",
            return_value=SimpleNamespace(st_uid=os.getuid()),
        ), mock.patch.object(capture, "_read_task_ids", side_effect=fake_tasks), mock.patch.object(
            capture, "_read_thread_children", side_effect=fake_children
        ):
            self.assertEqual(capture.descendants(100, root_identity), [100, 101])

        with mock.patch.object(capture, "MAX_PROCESS_NODES", 1), mock.patch.object(
            capture, "_read_process_identity", return_value=root_identity
        ), mock.patch.object(
            capture.os,
            "stat",
            return_value=SimpleNamespace(st_uid=os.getuid()),
        ), mock.patch.object(capture, "_read_task_ids", side_effect=fake_tasks), mock.patch.object(
            capture, "_read_thread_children", side_effect=fake_children
        ):
            with self.assertRaisesRegex(capture.ObservationError, "node cap"):
                capture.descendants(100, root_identity)

    def test_root_identity_reuse_fails_before_tree_selection(self) -> None:
        expected = capture.ProcessIdentity(100, os.getuid(), 77)
        replacement = capture.ProcessIdentity(100, os.getuid(), 78)
        with mock.patch.object(
            capture, "_read_process_identity", side_effect=[expected, replacement]
        ):
            with self.assertRaisesRegex(capture.ObservationError, "launcher identity"):
                capture.descendants(100, expected)

    def test_capture_root_holds_exact_child_and_rejects_symlink_or_existing(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            private = root / "private"
            private.mkdir()
            child = private / "run"
            child.mkdir()
            metadata = child / "LoadedCodeWindow.json"
            handles = capture.open_capture_directories(private, child, metadata)
            try:
                handles.validate()
                self.assertEqual(os.fstat(handles.capture_fd).st_ino, child.stat().st_ino)
                moved = private / "run-moved"
                child.rename(moved)
                child.symlink_to(moved, target_is_directory=True)
                with self.assertRaisesRegex(capture.ObservationError, "linked capture directory"):
                    handles.validate()
                child.unlink()
                moved.rename(child)
            finally:
                handles.close()
            with self.assertRaises(capture.ObservationError):
                capture.verify_capture_root(private, root, root / "x.json")
            link = private / "link"
            link.symlink_to(child, target_is_directory=True)
            with self.assertRaises(capture.ObservationError):
                capture.open_capture_directories(private, link, link / "LoadedCodeWindow.json")
            metadata.write_text("existing", encoding="ascii")
            with self.assertRaises(capture.ObservationError):
                capture.open_capture_directories(private, child, metadata)

    def test_map_selection_requires_identity_and_one_executable_window(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            image = Path(temporary) / "SkyrimSE.exe"
            image.write_bytes(b"image")
            image_real = image.resolve()
            image_identity = capture._identity_from_stat(image.stat())
            maps = (
                capture.MapEntry(
                    0x100000, 0x101000, "r-xp", 0, str(image_real),
                    image_identity.device_major, image_identity.device_minor, image_identity.inode,
                ),
                capture.MapEntry(
                    0x101000, 0x102000, "r--p", 0x1000, str(image_real),
                    image_identity.device_major, image_identity.device_minor, image_identity.inode,
                ),
            )
            process_identity = capture.ProcessIdentity(42, os.getuid(), 77)
            with mock.patch.object(capture, "_read_process_identity", return_value=process_identity), mock.patch.object(
                capture, "_open_pidfd", return_value=None
            ), mock.patch.object(capture, "_read_maps", return_value=maps):
                candidate = capture._find_process_and_mapping(
                    [42], image, 0x200, 0x100, image_identity=image_identity
                )
            self.assertEqual((candidate.identity.pid, candidate.mapping.begin, candidate.base), (42, 0x100000, 0x100000))
            mismatched = list(maps)
            mismatched[0] = capture.MapEntry(0x100000, 0x101000, "r-xp", 0, str(image_real), 9, 9, 9)
            with mock.patch.object(capture, "_read_process_identity", return_value=process_identity), mock.patch.object(
                capture, "_open_pidfd", return_value=None
            ), mock.patch.object(capture, "_read_maps", return_value=mismatched):
                with self.assertRaisesRegex(capture.ObservationError, "found 0"):
                    capture._find_process_and_mapping(
                        [42], image, 0x200, 0x100, image_identity=image_identity
                    )

    def test_prefix_gate_requires_both_canonical_values_and_pid_identity(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            prefix = Path(temporary) / "compatdata"
            (prefix / "pfx").mkdir(parents=True)
            with mock.patch.object(
                capture, "_read_environment", return_value={
                    "STEAM_COMPAT_DATA_PATH": str(prefix),
                    "WINEPREFIX": str(prefix / "pfx"),
                }
            ):
                self.assertTrue(capture._environment_matches(42, prefix))
            with mock.patch.object(capture, "_read_environment", return_value={"WINEPREFIX": str(prefix / "pfx")}):
                with self.assertRaisesRegex(capture.ObservationError, "lacks"):
                    capture._environment_matches(42, prefix)
            other = prefix / "other"
            other.mkdir()
            with mock.patch.object(capture, "_read_environment", return_value={
                "STEAM_COMPAT_DATA_PATH": str(other), "WINEPREFIX": str(prefix / "pfx")
            }):
                self.assertFalse(capture._environment_matches(42, prefix))
            with mock.patch.object(capture.Path, "read_bytes", return_value=b"STEAM_COMPAT_DATA_PATH=x\0bad"):
                with self.assertRaisesRegex(capture.ObservationError, "malformed"):
                    capture._read_environment(42)
            candidate = capture.ProcessCandidate(
                capture.ProcessIdentity(42, os.getuid(), 77),
                None,
                capture.MapEntry(1, 2, "r-xp", 0, ""),
                0,
            )
            with mock.patch.object(capture, "_read_process_identity", return_value=capture.ProcessIdentity(42, os.getuid(), 78)):
                with self.assertRaisesRegex(capture.ObservationError, "identity"):
                    capture._assert_process_identity(candidate)

    def test_transaction_is_create_new_and_rolls_back_partial_outputs(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            private = root / "private"
            private.mkdir()
            child = private / "run"
            child.mkdir()
            metadata = child / "LoadedCodeWindow.json"
            handles = capture.open_capture_directories(private, child, metadata)
            try:
                result = capture._publish_transaction(
                    handles, "loaded-window-00B21760.bin", b"abc", b'{"ok":1}'
                )
                self.assertEqual(result, {"ok": 1})
                self.assertEqual(stat.S_IMODE((child / "loaded-window-00B21760.bin").stat().st_mode), 0o600)
                with self.assertRaises(capture.ObservationError):
                    capture._publish_transaction(handles, "loaded-window-00B21760.bin", b"new", b'{"x":1}')
                self.assertTrue((child / "loaded-window-00B21760.bin").exists())
                (child / "loaded-window-00B21760.bin").unlink()
                (child / "LoadedCodeWindow.json").unlink()
                original = capture._secure_open_new
                def fail_metadata(directory_fd: int, name: str) -> int:
                    if name == "LoadedCodeWindow.json":
                        raise capture.ObservationError("synthetic metadata failure")
                    return original(directory_fd, name)
                with mock.patch.object(capture, "_secure_open_new", side_effect=fail_metadata):
                    with self.assertRaisesRegex(capture.ObservationError, "metadata failure"):
                        capture._publish_transaction(
                            handles, "loaded-window-00B21760.bin", b"abc", b'{"ok":1}'
                        )
                self.assertFalse((child / "loaded-window-00B21760.bin").exists())
                self.assertFalse((child / "LoadedCodeWindow.json").exists())
                with mock.patch.object(
                    capture.os,
                    "write",
                    side_effect=[1, OSError("synthetic short write")],
                ):
                    with self.assertRaises(capture.ObservationError):
                        capture._publish_transaction(
                            handles, "loaded-window-00B21760.bin", b"abc", b'{"ok":1}'
                        )
                self.assertFalse((child / "loaded-window-00B21760.bin").exists())
                self.assertFalse((child / "LoadedCodeWindow.json").exists())
            finally:
                handles.close()

    def test_image_replacement_after_hash_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            image = Path(temporary) / "SkyrimSE.exe"
            image.write_bytes(b"original")
            fd = os.open(image, os.O_RDONLY | os.O_NOFOLLOW)
            try:
                identity = capture._identity_from_stat(os.fstat(fd))
                original = image.with_name("original.exe")
                image.rename(original)
                image.write_bytes(b"replacement")
                with self.assertRaisesRegex(capture.ObservationError, "replaced"):
                    capture._revalidate_image(
                        fd, image, identity, hashlib.sha256(b"original").hexdigest()
                    )
            finally:
                os.close(fd)


if __name__ == "__main__":
    unittest.main()
