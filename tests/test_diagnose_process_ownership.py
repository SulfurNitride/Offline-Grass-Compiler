#!/usr/bin/env python3
"""Synthetic tests for the metadata-only process ownership census."""

from __future__ import annotations

import hashlib
import os
import struct
import sys
import tempfile
import time
import unittest
from dataclasses import replace
from pathlib import Path
from unittest import mock


TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import capture_process_window as capture  # noqa: E402
import diagnose_process_ownership as census  # noqa: E402


def fake_stat(pid: int, parent: int, group: int, session: int, start: int, comm: str) -> str:
    fields = ["S", str(parent), str(group), str(session)] + ["0"] * 16
    fields[19] = str(start)
    return f"{pid} ({comm}) " + " ".join(fields) + "\n"


def make_pe() -> bytes:
    data = bytearray(0x240)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", data, 0x80 + 20, 0xF0)
    optional = 0x80 + 24
    struct.pack_into("<H", data, optional, 0x20B)
    struct.pack_into("<Q", data, optional + 24, 0x140000000)
    struct.pack_into("<I", data, optional + 56, 0x10000)
    return bytes(data)


class OwnershipCensusTests(unittest.TestCase):
    def _fixture(self, candidate_parent: int = 100, candidate_group: int = 100):
        temporary = tempfile.TemporaryDirectory()
        root = Path(temporary.name)
        overlay = root / "overlay"
        overlay.mkdir()
        image = overlay / "SkyrimSE.exe"
        image.write_bytes(make_pe())
        prefix = root / "compatdata"
        (prefix / "pfx").mkdir(parents=True)
        private = root / "private"
        private.mkdir()
        capture_dir = private / "run"
        capture_dir.mkdir()
        proc = root / "proc"
        proc.mkdir()
        for pid, parent, group, session, start, comm in (
            (100, 1, 100, 100, 77, "runner (root)"),
            (200, candidate_parent, candidate_group, 100, 88, "wine (candidate)")
        ):
            process = proc / str(pid)
            (process / "task" / str(pid)).mkdir(parents=True)
            (process / "stat").write_text(
                fake_stat(pid, parent, group, session, start, comm), encoding="ascii"
            )
            (process / "task" / str(pid) / "children").write_text(
                "200\n" if pid == 100 and candidate_parent == 100 else "", encoding="ascii"
            )
            (process / "cgroup").write_text(
                "0::/runner/wine\n" if pid == 200 else "0::/runner\n", encoding="ascii"
            )
            (process / "environ").write_bytes(
                b"STEAM_COMPAT_DATA_PATH="
                + str(prefix).encode()
                + b"\0WINEPREFIX="
                + str(prefix / "pfx").encode()
                + b"\0"
                if pid == 200
                else b"OTHER=value\0"
            )
            (process / "maps").write_text(self._maps(image), encoding="ascii")
        identity = capture._identity_from_stat(image.stat())
        return temporary, root, overlay, image, prefix, private, capture_dir, proc, identity

    @staticmethod
    def _maps(image: Path, wrong_inode: tuple[int, int, int] | None = None) -> str:
        identity = capture._identity_from_stat(image.stat())
        device_major, device_minor, inode = wrong_inode or (
            identity.device_major, identity.device_minor, identity.inode
        )
        device = f"{device_major:x}:{device_minor:x}"
        return f"100000-110000 r-xp 00000000 {device} {inode} {image}\n"

    def test_stable_exact_match_records_kernel_relations_without_raw_proc_data(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, _ = fixture
        with temporary:
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            value = census.census(
                100, os.getuid(), 77, overlay, image, digest, 0x200,
                private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                wait_seconds=0.05, sample_interval=0.001, proc_root=proc,
                hold_pidfd=False,
            )
            self.assertEqual(value["status"], "exact-match-stable")
            self.assertTrue(value["relations_stable"])
            self.assertTrue(value["descendant"])
            self.assertFalse(value["process_group_match"] is False)
            self.assertTrue(value["session_match"])
            self.assertTrue(value["cgroup_nested"])
            self.assertEqual(value["sample_count"], 2)
            payload = (capture_dir / "ProcessOwnership.json").read_text(encoding="ascii")
            self.assertNotIn(str(image), payload)
            self.assertNotIn("STEAM_COMPAT_DATA_PATH", payload)
            self.assertNotIn("cmdline", payload)
            self.assertNotIn("/proc", payload)

    def test_non_descendant_and_process_group_difference_are_reported(self) -> None:
        fixture = self._fixture(candidate_parent=1, candidate_group=999)
        temporary, root, overlay, image, prefix, private, capture_dir, proc, _ = fixture
        with temporary:
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            value = census.census(
                100, os.getuid(), 77, overlay, image, digest, 0x200,
                private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                wait_seconds=0.05, sample_interval=0.001, proc_root=proc,
                hold_pidfd=False,
            )
            self.assertEqual(value["status"], "exact-match-stable")
            self.assertFalse(value["descendant"])
            self.assertFalse(value["process_group_match"])
            self.assertTrue(value["parent_chain_reparented"])

    def test_multiple_exact_matches_fail_closed_with_explicit_status(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, identity = fixture
        with temporary:
            process = proc / "201"
            (process / "task" / "201").mkdir(parents=True)
            (process / "stat").write_text(
                fake_stat(201, 100, 100, 100, 89, "second"), encoding="ascii"
            )
            (process / "task" / "201" / "children").write_text("", encoding="ascii")
            (process / "cgroup").write_text("0::/runner/wine\n", encoding="ascii")
            (process / "environ").write_bytes(
                f"STEAM_COMPAT_DATA_PATH={prefix}\0WINEPREFIX={prefix / 'pfx'}\0".encode()
            )
            (process / "maps").write_text(self._maps(image), encoding="ascii")
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            value = census.census(
                100, os.getuid(), 77, overlay, image, digest, 0x200,
                private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                wait_seconds=0.05, sample_interval=0.001, proc_root=proc,
                hold_pidfd=False,
            )
            self.assertEqual(value["status"], "multiple-exact-matches")
            self.assertFalse(value["relations_stable"])

    def test_no_exact_match_is_metadata_success_and_wrong_identity_is_ignored(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, identity = fixture
        with temporary:
            (proc / "200" / "environ").write_bytes(b"STEAM_COMPAT_DATA_PATH=/wrong\0")
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            value = census.census(
                100, os.getuid(), 77, overlay, image, digest, 0x200,
                private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                wait_seconds=0.01, sample_interval=0.001, proc_root=proc,
                hold_pidfd=False,
            )
            self.assertEqual(value["status"], "no-exact-match")
            self.assertEqual(value["candidate_observations"], 0)
            self.assertTrue((capture_dir / "ProcessOwnership.json").is_file())

    def test_parsers_and_image_map_reject_malformed_or_wrong_identity(self) -> None:
        with self.assertRaises(census.CensusError):
            census.parse_proc_stat("1 (bad\n", 1, os.getuid())
        with self.assertRaises(census.CensusError):
            census.parse_cgroup("bad\n")
        with self.assertRaises(census.CensusError):
            census.parse_environment(b"BROKEN\0")
        tolerated_deleted = capture.parse_maps(
            "1000-2000 r-xp 00000000 00:01 2 unrelated (deleted)\n",
            reject_deleted=False,
        )
        self.assertTrue(tolerated_deleted[0].path.endswith(" (deleted)"))
        self.assertEqual(census.cgroup_relation(
            census.parse_cgroup("0::/runner\n"), census.parse_cgroup("0::/runner/wine\n")
        ), (False, True))
        with tempfile.TemporaryDirectory() as temporary:
            image = Path(temporary) / "SkyrimSE.exe"
            image.write_bytes(make_pe())
            identity = capture._identity_from_stat(image.stat())
            entries = [capture.MapEntry(
                0x100000, 0x110000, "r-xp", 0, str(image),
                identity.device_major, identity.device_minor, identity.inode,
            )]
            self.assertIsNotNone(census._map_matches_image(entries, image, identity, 0x200))
            wrong = list(entries)
            wrong[0] = capture.MapEntry(
                0x100000, 0x110000, "r-xp", 0, str(image), 99, 99, 99
            )
            self.assertIsNone(census._map_matches_image(wrong, image, identity, 0x200))
            deleted = list(entries)
            deleted[0] = capture.MapEntry(
                0x100000, 0x110000, "r-xp", 0, f"{image} (deleted)",
                identity.device_major, identity.device_minor, identity.inode,
            )
            self.assertIsNone(census._map_matches_image(deleted, image, identity, 0x200))

            duplicate_base = list(entries)
            duplicate_base.append(capture.MapEntry(
                0x110000, 0x120000, "r-xp", 0, str(image),
                identity.device_major, identity.device_minor, identity.inode,
            ))
            self.assertIsNone(census._map_matches_image(
                duplicate_base, image, identity, 0x200
            ))

    def test_caps_and_launcher_reuse_fail_closed(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            proc = Path(temporary)
            (proc / "100").mkdir()
            (proc / "101").mkdir()
            with self.assertRaisesRegex(census.CensusError, "process count"):
                census.enumerate_numeric_pids(proc, limit=1)

            root = census.ProcRecord(100, os.getuid(), 77, 1, 100, 100)
            replacement = census.ProcRecord(100, os.getuid(), 78, 1, 100, 100)
            with mock.patch.object(census, "_read_record", side_effect=[root, replacement]):
                with self.assertRaisesRegex(census.CensusError, "launcher identity"):
                    census.census(
                        100, os.getuid(), 77, proc, proc / "missing.exe", "0" * 64,
                        0x200, proc, proc, proc / "ProcessOwnership.json", proc,
                        wait_seconds=0.01, proc_root=proc, hold_pidfd=False,
                    )

    def test_caps_transaction_and_no_memory_reader(self) -> None:
        with self.assertRaises(census.CensusError):
            census.enumerate_numeric_pids(Path("/does/not/exist"))
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            private = root / "private"
            private.mkdir()
            child = private / "run"
            child.mkdir()
            metadata = child / "ProcessOwnership.json"
            metadata.write_text("existing", encoding="ascii")
            with self.assertRaises(capture.ObservationError):
                census._publish_metadata(private, child, metadata, {"status": "x"})
            self.assertEqual(metadata.read_text(encoding="ascii"), "existing")
        source = (TOOLS / "diagnose_process_ownership.py").read_text(encoding="utf-8")
        self.assertNotIn("/proc/<pid>/mem", source)
        self.assertNotIn("ptrace", source.lower())

    def test_aggregate_budgets_and_bounded_reads_fail_without_large_allocations(self) -> None:
        budget = census.SampleBudget(time.monotonic() + 5.0)
        budget.consume(
            "process_observations",
            census.MAX_SAMPLE_PROCESS_OBSERVATIONS,
            census.MAX_SAMPLE_PROCESS_OBSERVATIONS,
        )
        with self.assertRaises(census.CensusLimitError):
            budget.consume("process_observations", 1, census.MAX_SAMPLE_PROCESS_OBSERVATIONS)
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "maps"
            path.write_bytes(b"x" * 17)
            small_budget = census.SampleBudget(time.monotonic() + 5.0)
            with self.assertRaisesRegex(census.CensusError, "maps exceeds"):
                census._read_bounded(path, 16, small_budget, "maps")
            self.assertLessEqual(small_budget.metadata_bytes, 17)
            capped_budget = census.SampleBudget(time.monotonic() + 5.0)
            capped_budget.map_bytes = census.MAX_SAMPLE_MAP_BYTES
            with self.assertRaises(census.CensusLimitError):
                census._read_bounded(path, 64, capped_budget, "maps")

    def test_budget_is_preflighted_before_read_and_before_parser_materialization(self) -> None:
        exhausted = census.SampleBudget(time.monotonic() + 5.0)
        exhausted.metadata_bytes = census.MAX_SAMPLE_METADATA_BYTES
        stream = mock.MagicMock()
        stream.__enter__.return_value = stream
        with mock.patch.object(Path, "open", return_value=stream):
            with self.assertRaises(census.CensusLimitError):
                census._read_bounded(Path("unused"), 16, exhausted)
        stream.read.assert_not_called()

        map_budget = census.SampleBudget(time.monotonic() + 5.0)
        map_budget.map_entries = census.MAX_SAMPLE_MAP_ENTRIES - 1
        child_budget = census.SampleBudget(time.monotonic() + 5.0)
        child_budget.child_observations = census.MAX_SAMPLE_CHILD_OBSERVATIONS - 1
        with tempfile.TemporaryDirectory() as temporary:
            proc = Path(temporary)
            (proc / "100" / "task" / "100").mkdir(parents=True)
            (proc / "100" / "maps").write_bytes(b"map-one\nmap-two\n")
            (proc / "100" / "task" / "100" / "children").write_bytes(b"1 2\n")
            with mock.patch.object(census.capture, "parse_maps") as parse_maps:
                with self.assertRaises(census.CensusLimitError):
                    census._read_maps(proc, 100, map_budget)
            parse_maps.assert_not_called()
            with mock.patch.object(census.capture, "parse_children") as parse_children:
                with self.assertRaises(census.CensusLimitError):
                    list(census._thread_children(proc, 100, 100, child_budget))
            parse_children.assert_not_called()

    def test_map_matching_checks_deadline_inside_each_entry(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            image = Path(temporary) / "SkyrimSE.exe"
            image.write_bytes(make_pe())
            identity = capture._identity_from_stat(image.stat())
            entries = [
                capture.MapEntry(
                    0x100000 + index * 0x1000,
                    0x101000 + index * 0x1000,
                    "r-xp",
                    0,
                    str(image),
                    identity.device_major,
                    identity.device_minor,
                    identity.inode,
                )
                for index in range(3)
            ]
            with self.assertRaises(census.CensusLimitError):
                census._map_matches_image(
                    entries,
                    image,
                    identity,
                    0x200,
                    census.SampleBudget(time.monotonic() - 1),
                )

    def test_streaming_process_and_thread_caps_are_explicit(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            proc = Path(temporary)
            for pid in (100, 101, 102):
                (proc / str(pid)).mkdir()
            with self.assertRaises(census.CensusLimitError):
                list(census._iter_numeric_pids(proc, limit=2))

    def test_exhausted_thread_and_child_capacity_prevents_scanning_or_insertion(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            proc = Path(temporary)
            task_root = proc / "100" / "task"
            (task_root / "100").mkdir(parents=True)
            (task_root / "101").mkdir()
            exhausted_budget = census.SampleBudget(time.monotonic() + 5.0)
            exhausted_budget.thread_observations = census.MAX_SAMPLE_THREAD_OBSERVATIONS
            with mock.patch.object(census.os, "scandir") as scandir:
                with self.assertRaises(census.CensusLimitError):
                    census._task_ids(proc, 100, exhausted_budget, remaining_capacity=0)
            scandir.assert_not_called()

            children = task_root / "100" / "children"
            children.write_bytes(b"101 102\n")
            with mock.patch.object(Path, "open") as open_file:
                with self.assertRaises(census.CensusLimitError):
                    list(
                        census._thread_children(
                            proc,
                            100,
                            100,
                            census.SampleBudget(time.monotonic() + 5.0),
                            known={100},
                            remaining_capacity=0,
                        )
                    )
            open_file.assert_not_called()

    def test_near_full_descendant_queue_fails_before_child_reader(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, identity = fixture
        with temporary:
            with mock.patch.object(census, "MAX_PROCESS_NODES", 1):
                with mock.patch.object(census, "_thread_children") as child_reader:
                    with self.assertRaises(census.CensusLimitError):
                        census.descendants(
                            proc,
                            census._read_record(proc, 100),
                            os.getuid(),
                            census.SampleBudget(time.monotonic() + 5.0),
                        )
            child_reader.assert_not_called()

    def test_child_reader_deduplicates_against_known_and_pending_without_growth(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            proc = Path(temporary)
            children = proc / "100" / "task" / "100"
            children.mkdir(parents=True)
            (children / "children").write_bytes(b"101 101 100 102 102\n")
            budget = census.SampleBudget(time.monotonic() + 5.0)
            result = list(
                census._thread_children(
                    proc,
                    100,
                    100,
                    budget,
                    known={100},
                    remaining_capacity=2,
                )
            )
            self.assertEqual(result, [101, 102])
            self.assertEqual(len(result), 2)

    def test_interrupted_observation_resets_stability_and_indices_are_actual(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, _ = fixture
        with temporary:
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            first_value = census.census(
                100, os.getuid(), 77, overlay, image, digest, 0x200,
                private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                wait_seconds=0.05, sample_interval=0.001, proc_root=proc,
                hold_pidfd=False,
            )
            # The pure state transition is the regression for [candidate], [],
            # [candidate]; it must not reach the two-consecutive threshold.
            match = census.Match(
                census.ProcRecord(200, os.getuid(), 88, 100, 100, 100),
                0x100000,
                1,
                census.Relation(True, True, True, False, True, 1, False, ((100, 77),)),
                "a" * 64,
            )
            previous, stable = None, 0
            for current in (match, None, match):
                previous, stable = census._advance_stability(previous, stable, current)
            self.assertEqual(stable, 1)

            calls = 0

            def intermittent(*_args, **_kwargs):
                nonlocal calls
                calls += 1
                return [match] if calls in (1, 3) else []

            (capture_dir / "ProcessOwnership.json").unlink()
            with mock.patch.object(census, "_scan_sample", side_effect=intermittent):
                interrupted = census.census(
                    100, os.getuid(), 77, overlay, image, digest, 0x200,
                    private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                    wait_seconds=0.1, sample_interval=0.001, proc_root=proc,
                    hold_pidfd=False,
                )
            self.assertGreaterEqual(calls, 3)
            self.assertEqual(interrupted["status"], "unstable-exact-match")
            self.assertEqual(interrupted["first_sample"], 0)
            self.assertEqual(interrupted["last_sample"], 2)

            self.assertEqual(first_value["first_sample"], 0)
            self.assertEqual(first_value["last_sample"], 1)

    def test_parent_chain_binds_full_root_identity_and_candidate_race_is_churn(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, identity = fixture
        with temporary:
            record = census._read_record(proc, 200)
            wrong_root = replace(census._read_record(proc, 100), starttime=999)
            with self.assertRaisesRegex(census.CensusError, "launcher identity"):
                census.parent_chain(proc, record, wrong_root)

            real_read = census._read_record
            candidate_reads = 0

            def raced_read(proc_root, pid, budget=None):
                nonlocal candidate_reads
                value = real_read(proc_root, pid, budget)
                if pid == 200:
                    candidate_reads += 1
                    if candidate_reads >= 3:
                        value = replace(value, starttime=value.starttime + 1)
                return value

            counters = census.ScanCounters()
            with mock.patch.object(census, "_read_record", side_effect=raced_read):
                matches = census._scan_sample(
                    proc, census._read_record(proc, 100), prefix, image, identity, 0x200,
                    counters, census.SampleBudget(time.monotonic() + 5.0),
                )
            self.assertEqual(matches, [])
            self.assertGreaterEqual(counters.churn, 1)

    def test_sample_cap_is_inconclusive_not_a_complete_no_match(self) -> None:
        fixture = self._fixture()
        temporary, root, overlay, image, prefix, private, capture_dir, proc, _ = fixture
        with temporary:
            (proc / "200" / "environ").write_bytes(b"STEAM_COMPAT_DATA_PATH=/wrong\0")
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            with mock.patch.object(census, "MAX_SAMPLES", 1):
                value = census.census(
                    100, os.getuid(), 77, overlay, image, digest, 0x200,
                    private, capture_dir, capture_dir / "ProcessOwnership.json", prefix,
                    wait_seconds=0.05, sample_interval=0.001, proc_root=proc,
                    hold_pidfd=False,
                )
            self.assertEqual(value["status"], "inconclusive-capped")
            self.assertTrue(value["scan_capped"])


if __name__ == "__main__":
    unittest.main()
