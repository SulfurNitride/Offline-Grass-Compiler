"""Synthetic fail-closed tests for the large-reference root census."""

from __future__ import annotations

import hashlib
import json
import os
import stat
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import large_ref_root_census as census  # noqa: E402


def event(root: int = 0x200100, nonce: str = "a" * 64) -> dict[str, object]:
    return {
        "schema": 3,
        "event": census.EVENT,
        "status": "held",
        "operation_nonce": nonce,
        "runtime": census.RUNTIME,
        "phase": census.PHASE,
        "case_id": "fixture-order-a",
        "worldspace_form_id": "05000800",
        "executable_sha256": "b" * 64,
        "address_library_sha256": "c" * 64,
        "target_input_sha256": "d" * 64,
        "native_module_relation": census.NATIVE_MODULE_RELATION,
        "selected_proton_profile_id": census.SELECTED_PROTON_PROFILE_ID,
        "selected_proton_profile_sha256": census.SELECTED_PROTON_PROFILE_SHA256,
        "native_mapped_image_status": census.NATIVE_MAPPED_IMAGE_STATUS,
        "main_module_size": 6,
        "windows_process_id": 42,
        "root_address": f"0x{root:016X}",
        "root_size": 0x90,
        "region_base": "0x0000000000200000",
        "region_size": "0x0000000000010000",
        "region_protect": 4,
        "linux_pid_binding": "not-established",
    }


def release_ack(base: dict[str, object] | None = None) -> dict[str, object]:
    source = event() if base is None else base
    return {
        "schema": 3,
        "event": census.ACK_EVENT,
        "status": "accepted",
        "operation_nonce": source["operation_nonce"],
        "runtime": census.RUNTIME,
        "phase": census.PHASE,
        "case_id": source["case_id"],
        "worldspace_form_id": source["worldspace_form_id"],
        "executable_sha256": source["executable_sha256"],
        "address_library_sha256": source["address_library_sha256"],
        "target_input_sha256": source["target_input_sha256"],
        "windows_process_id": source["windows_process_id"],
        "root_address": source["root_address"],
        "root_size": source["root_size"],
        "bounded_hold_release_accepted": True,
        "native_module_relation": census.NATIVE_MODULE_RELATION,
        "selected_proton_profile_id": census.SELECTED_PROTON_PROFILE_ID,
        "selected_proton_profile_sha256": census.SELECTED_PROTON_PROFILE_SHA256,
        "native_mapped_image_status": census.NATIVE_MAPPED_IMAGE_STATUS,
        "main_module_size": source["main_module_size"],
    }


def stat_line(pid: int, starttime: int) -> str:
    fields = ["S", "1", "1", "1"] + ["0"] * 16
    fields[19] = str(starttime)
    return f"{pid} (wine test) " + " ".join(fields) + "\n"


class RootCensusTests(unittest.TestCase):
    def test_schema_profile_and_status_are_cross_bound(self):
        for key, replacement in (
            ("schema", 2),
            ("selected_proton_profile_id", "wrong"),
            ("selected_proton_profile_sha256", "0" * 64),
            ("native_mapped_image_status", "not-established"),
        ):
            invalid = event()
            invalid[key] = replacement
            with self.subTest(key=key), self.assertRaises(census.CensusError):
                census.validate_event(invalid)
        ack = release_ack()
        ack["selected_proton_profile_id"] = "wrong"
        with self.assertRaises(census.CensusError):
            census.validate_release_ack(ack, event=event())

    def fixture(
        self,
        *,
        second_target: bool = False,
        root_mapping: bool = True,
        tail_non_target: bool = False,
        cgroup_order: list[int] | None = None,
    ):
        temporary = tempfile.TemporaryDirectory()
        root = Path(temporary.name)
        cgroup = root / "cgroup"
        cgroup.mkdir()
        proc = root / "proc"
        proc.mkdir()
        output = root / "capture"
        output.mkdir(mode=0o700)
        image = root / "SkyrimSE.exe"
        image.write_bytes(b"staged-image")
        members = [100, 200] + ([201] if second_target or tail_non_target else [])
        written_members = cgroup_order if cgroup_order is not None else members
        (cgroup / "cgroup.procs").write_text(
            "".join(f"{pid}\n" for pid in written_members), encoding="ascii"
        )

        def add_process(pid: int, starttime: int, target: bool) -> None:
            process = proc / str(pid)
            process.mkdir()
            (process / "stat").write_text(stat_line(pid, starttime), encoding="ascii")
            maps = "100000-110000 r--p 00000000 00:00 0 [heap]\n"
            if target:
                if root_mapping:
                    maps += "200000-210000 r--p 00000000 00:00 0 [heap]\n"
            (process / "maps").write_text(maps, encoding="ascii")
            if target:
                (process / "cmdline").write_bytes(str(image).encode("utf-8") + b"\0")
                (process / "comm").write_bytes(b"SkyrimSE.exe\n")
                (process / "cwd").symlink_to(image.parent, target_is_directory=True)
                environment = {
                    "GRASS_ORACLE_MODE": "large-ref-merge",
                    "GRASS_ORACLE_LARGE_REF_CASE": "fixture-order-a",
                    "GRASS_ORACLE_LARGE_REF_WORLDSPACE": "05000800",
                    "GRASS_ORACLE_LARGE_REF_NONCE": "a" * 64,
                    "GRASS_ORACLE_EXE_SHA256": "b" * 64,
                    "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256": "c" * 64,
                    "GRASS_ORACLE_TARGET_INPUT_SHA256": "d" * 64,
                    "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID": census.SELECTED_PROTON_PROFILE_ID,
                    "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256": census.SELECTED_PROTON_PROFILE_SHA256,
                }
                (process / "environ").write_bytes(
                    b"".join(f"{key}={value}\0".encode("ascii")
                            for key, value in environment.items())
                )

        add_process(100, 11, False)
        add_process(200, 22, True)
        if second_target:
            add_process(201, 23, True)
        elif tail_non_target:
            add_process(201, 23, False)
        cgroup_fd = os.open(cgroup, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        output_fd = os.open(output, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        return temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd

    def _run_census(self, fixture, **kwargs):
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            return census.census(
                event=event(), cgroup_fd=cgroup_fd,
                cgroup_device=cgroup.stat().st_dev,
                cgroup_inode=cgroup.stat().st_ino,
                proc_root=proc, staged_image=image,
                staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                expected_uid=os.getuid(), output_dir_fd=output_fd,
                runner_pid=100, runner_starttime=11,
                timeout_seconds=0.05, interval_seconds=0.001, **kwargs,
            )
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)

    def test_unique_target_records_complete_member_inventory_and_private_artifact(self):
        fixture = self.fixture()
        with fixture[0]:
            result = self._run_census(fixture)
            self.assertEqual(result["status"], "correlated-match")
            self.assertEqual(result["member_count"], 2)
            self.assertEqual(result["target"]["pid"], 200)
            self.assertEqual(result["target"]["starttime"], 22)
            self.assertEqual(result["staged_image_mapping"], "not-observed")
            self.assertEqual(result["launch_correlation"], "nonce-bound-metadata")
            self.assertEqual(result["executable_provenance"], census.LINUX_IMAGE_PROVENANCE)
            self.assertIsNone(result["target"]["path"])
            self.assertEqual(result["windows_linux_pid_equivalence"], "not-established")
            artifact = fixture[4] / "RootRendezvous.json"
            self.assertEqual(stat.S_IMODE(artifact.stat().st_mode), 0o600)
            self.assertNotIn("process_vm_readv", artifact.read_text(encoding="ascii"))
            digest_file = fixture[4] / "RootRendezvous.json.sha256"
            self.assertEqual(stat.S_IMODE(digest_file.stat().st_mode), 0o600)
            self.assertIn(hashlib.sha256(artifact.read_bytes()).hexdigest(), digest_file.read_text(encoding="ascii"))

    def test_no_target_and_multiple_targets_refuse(self):
        fixture = self.fixture(root_mapping=False)
        with fixture[0]:
            with self.assertRaises(census.CensusError):
                self._run_census(fixture)
        fixture = self.fixture(second_target=True)
        with fixture[0]:
            with self.assertRaisesRegex(census.CensusError, "multiple"):
                self._run_census(fixture)

    def test_target_followed_by_non_target_keeps_its_own_maps_snapshot(self):
        fixture = self.fixture(tail_non_target=True)
        with fixture[0]:
            result = self._run_census(fixture)
            self.assertEqual(result["target"]["pid"], 200)
            self.assertEqual(
                [member["pid"] for member in result["members"]], [100, 200, 201]
            )

    def test_cgroup_order_is_canonical_but_duplicates_refuse(self):
        fixture = self.fixture(cgroup_order=[200, 100])
        with fixture[0]:
            result = self._run_census(fixture)
            self.assertEqual([member["pid"] for member in result["members"]], [100, 200])
        self.assertEqual(census.parse_cgroup_procs(b"200\n100\n"), [100, 200])
        with self.assertRaises(census.CensusError):
            census.parse_cgroup_procs(b"200\n100\n200\n")

    def test_complete_root_range_must_fit_one_readable_mapping(self):
        entry = census.MapEntry(0x200000, 0x200100, "r--p", 0, 0, 0, "[heap]")
        with self.assertRaises(census.RootMappingAbsent):
            census._mapping_for_root([entry], 0x200080)
        with self.assertRaises(census.CensusError):
            census._mapping_for_root(
                [
                    census.MapEntry(0x200000, 0x210000, "r--p", 0, 0, 0, "[heap]"),
                    census.MapEntry(0x200000, 0x210000, "r--p", 0, 0, 1, "[heap]"),
                ],
                0x200100,
            )

    def test_procfs_zero_st_size_is_not_content_invariant(self):
        fixture = self.fixture()
        with fixture[0]:
            real_fstat = os.fstat

            def zero_size(fd: int) -> os.stat_result:
                result = real_fstat(fd)
                if stat.S_ISREG(result.st_mode):
                    values = list(result)
                    values[6] = 0
                    return os.stat_result(values)
                return result

            payload = census._proc_read(
                fixture[3], 200, "maps", census.MAX_MAP_BYTES, fstat=zero_size
            )
            self.assertIn(b"200000-210000", payload)

    def test_malformed_and_oversized_proc_inputs_refuse(self):
        with self.assertRaises(census.CensusError):
            census.parse_proc_stat(b"200 (x) S 1\n", 200)
        with self.assertRaises(census.CensusError):
            census.parse_maps(b"not maps\n")
        deleted = census.parse_maps(
            b"100000-110000 r-xp 00000000 00:01 2 helper (deleted)\n"
        )
        self.assertTrue(deleted[0].path.endswith(" (deleted)"))
        with self.assertRaises(census.CensusLimitError):
            census.parse_maps(b"100000-110000 r--p 00000000 00:00 0 [heap]\n" * (census.MAX_MAP_LINES + 1))
        with self.assertRaises(census.CensusError):
            census.parse_cgroup_procs(b"not-a-pid\n")
        with self.assertRaises(census.CensusError):
            census.parse_cgroup_procs(b"1\n" * 2 + b"1\n")

    def test_identity_and_membership_races_refuse(self):
        fixture = self.fixture()
        with fixture[0]:
            original_identity = census._proc_identity
            seen: dict[int, int] = {}

            def reused(proc_root: Path, pid: int, proc_reader=census._proc_read, **kwargs):
                value = original_identity(proc_root, pid, proc_reader, **kwargs)
                seen[pid] = seen.get(pid, 0) + 1
                if pid == 200 and seen[pid] > 1:
                    return census.ProcIdentity(value.pid, value.uid, value.starttime + 1)
                return value

            with mock.patch.object(census, "_proc_identity", side_effect=reused):
                with self.assertRaisesRegex(census.CensusError, "PID/starttime/UID"):
                    self._run_census(fixture)

        fixture = self.fixture()
        with fixture[0]:
            original_read = census._read_cgroup
            calls = 0

            def membership_changed(fd: int, device: int, inode: int, **kwargs) -> list[int]:
                nonlocal calls
                calls += 1
                if calls >= 3:
                    return [100, 200, 201]
                return original_read(fd, device, inode, **kwargs)

            with mock.patch.object(census, "_read_cgroup", side_effect=membership_changed):
                with self.assertRaisesRegex(census.CensusError, "membership"):
                    self._run_census(fixture)

    def test_maps_race_and_foreign_descriptor_refuse(self):
        fixture = self.fixture()
        with fixture[0]:
            original_maps = census._proc_read
            calls: dict[tuple[int, str], int] = {}

            def changing_maps(proc_root: Path, pid: int, name: str, limit: int) -> bytes:
                payload = original_maps(proc_root, pid, name, limit)
                key = (pid, name)
                calls[key] = calls.get(key, 0) + 1
                if pid == 200 and name == "maps" and calls[key] == 2:
                    return payload + b"600000-610000 r--p 00000000 00:00 0 [changed]\n"
                return payload

            with self.assertRaisesRegex(census.CensusError, "maps"):
                self._run_census(fixture, proc_reader=changing_maps)

        fixture = self.fixture()
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaises(census.CensusError):
                census.census(
                    event=event(), cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup.stat().st_dev,
                    cgroup_inode=cgroup.stat().st_ino + 1,
                    proc_root=proc, staged_image=image,
                    staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                    expected_uid=os.getuid(), output_dir_fd=output_fd,
                    timeout_seconds=0.05, interval_seconds=0.001,
                )
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_launch_correlation_fields_are_bounded(self):
        fixture = self.fixture()
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            identity = census._proc_identity(proc, 200)
            image_identity = census._image_identity(
                image, hashlib.sha256(image.read_bytes()).hexdigest()
            )
            launch = census._launch_correlation(
                proc_root=proc, identity=identity, image=image_identity,
                event=event(), expected_release_path=None,
                proc_reader=census._proc_read,
            )
            self.assertEqual(launch.comm, "SkyrimSE.exe")
            self.assertEqual(launch.command_path, str(image))
            translated = "Z:" + str(image).replace("/", "\\")
            (proc / "200" / "cmdline").write_bytes(translated.encode() + b"\0")
            translated_launch = census._launch_correlation(
                proc_root=proc, identity=identity, image=image_identity,
                event=event(), expected_release_path=None,
                proc_reader=census._proc_read,
            )
            self.assertEqual(translated_launch.command_path, translated)

            (proc / "200" / "cmdline").write_bytes(
                b"helper.exe\0" + str(image).encode("utf-8") + b"\0"
            )
            with self.assertRaises(census.LaunchCorrelationAbsent):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "cmdline").write_bytes(str(image).encode() + b"\0")

            # An empty argv element is an untrusted launch shape. Preserve
            # the strict refusal that bounded A observed rather than treating
            # it as equivalent to a missing or normalized argument.
            (proc / "200" / "cmdline").write_bytes(
                str(image).encode("utf-8") + b"\0\0"
            )
            with self.assertRaisesRegex(
                census.CensusError, "proc cmdline contains an empty argument"
            ):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "cmdline").write_bytes(str(image).encode() + b"\0")

            (proc / "200" / "cmdline").write_bytes(b"not-skyrim.exe\0")
            with self.assertRaises(census.LaunchCorrelationAbsent):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "cmdline").write_bytes(
                b"x" * (census.MAX_CMDLINE_BYTES + 1) + b"\0"
            )
            with self.assertRaises(census.CensusLimitError):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "cmdline").write_bytes(str(image).encode() + b"\0")
            (proc / "200" / "comm").write_bytes(b"skyrimse.exe\n")
            with self.assertRaises(census.LaunchCorrelationAbsent):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "comm").write_bytes(b"SkyrimSE.exe\n")
            (proc / "200" / "cwd").unlink()
            (proc / "200" / "cwd").symlink_to(proc, target_is_directory=True)
            with self.assertRaises(census.LaunchCorrelationAbsent):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "cwd").unlink()
            (proc / "200" / "cwd").symlink_to(image.parent, target_is_directory=True)
            (proc / "200" / "environ").write_bytes(b"GRASS_ORACLE_MODE=wrong\0")
            with self.assertRaises(census.LaunchCorrelationAbsent):
                census._launch_correlation(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    proc_reader=census._proc_read,
                )
            (proc / "200" / "environ").write_bytes(b"GRASS_ORACLE_MODE=large-ref-merge")
            with self.assertRaises(census.CensusError):
                census._parse_environ(b"GRASS_ORACLE_MODE=large-ref-merge")

            # A launch correlation changing between the two observations is a
            # refusal, even though its root mapping remains readable.
            (proc / "200" / "environ").write_bytes(
                b"".join(
                    f"{key}={value}\0".encode("ascii")
                    for key, value in {
                        "GRASS_ORACLE_MODE": "large-ref-merge",
                        "GRASS_ORACLE_LARGE_REF_CASE": "fixture-order-a",
                        "GRASS_ORACLE_LARGE_REF_WORLDSPACE": "05000800",
                        "GRASS_ORACLE_LARGE_REF_NONCE": "a" * 64,
                        "GRASS_ORACLE_EXE_SHA256": "b" * 64,
                        "GRASS_ORACLE_ADDRESS_LIBRARY_SHA256": "c" * 64,
                        "GRASS_ORACLE_TARGET_INPUT_SHA256": "d" * 64,
                        "GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID": census.SELECTED_PROTON_PROFILE_ID,
                        "GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256": census.SELECTED_PROTON_PROFILE_SHA256,
                    }.items()
                )
            )
            real_reader = census._proc_read
            comm_reads = 0

            def changing_comm(proc_root: Path, pid: int, name: str, limit: int) -> bytes:
                nonlocal comm_reads
                value = real_reader(proc_root, pid, name, limit)
                if pid == 200 and name == "comm":
                    comm_reads += 1
                    if comm_reads == 2:
                        return b"changed.exe\n"
                return value

            with self.assertRaisesRegex(census.CensusError, "launch correlation"):
                self._run_census(fixture, proc_reader=changing_comm)
            cgroup_fd = output_fd = -1
        finally:
            if cgroup_fd >= 0:
                os.close(cgroup_fd)
            if output_fd >= 0:
                os.close(output_fd)
            temporary.cleanup()

    def test_trigger_metadata_cross_binds_selected_proton_environment(self):
        fixture = self.fixture()
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            (proc / "200" / "cmdline").write_bytes(str(image).encode("utf-8") + b"\0\0")
            identity = census._proc_identity(proc, 200)
            image_identity = census._image_identity(
                image, hashlib.sha256(image.read_bytes()).hexdigest()
            )

            def metadata() -> dict[str, object]:
                return census._trigger_launch_metadata(
                    proc_root=proc, identity=identity, image=image_identity,
                    event=event(), expected_release_path=None,
                    expected_module_path=None, expected_module_size=6,
                    proc_reader=census._proc_read, deadline=None,
                )

            self.assertEqual(metadata()["environment_relation"], "expected-fields")
            original = (proc / "200" / "environ").read_bytes()
            for key, replacement in (
                ("GRASS_ORACLE_SELECTED_PROTON_PROFILE_ID", None),
                ("GRASS_ORACLE_SELECTED_PROTON_PROFILE_SHA256", "0" * 64),
            ):
                fields = []
                for field in original.split(b"\0")[:-1]:
                    if field.startswith((key + "=").encode("ascii")):
                        if replacement is None:
                            continue
                        field = (key + "=" + replacement).encode("ascii")
                    fields.append(field)
                (proc / "200" / "environ").write_bytes(b"\0".join(fields) + b"\0")
                mismatched = metadata()
                self.assertEqual(mismatched["environment_relation"], "mismatch")
                self.assertEqual(mismatched["launch_correlation"], "metadata-mismatch")
                (proc / "200" / "environ").write_bytes(original)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_event_duplicates_wrong_case_hashes_and_forbidden_events_refuse(self):
        valid = json.dumps(event(), separators=(",", ":")).encode()
        with self.assertRaises(census.CensusError):
            census.parse_event_bytes(valid[:-1] + b',"schema":1}')
        with self.assertRaises(census.CensusError):
            census.parse_event_bytes(valid.replace(b'"case_id":"fixture-order-a"', b'"case_id":"FIXTURE-ORDER-A"'))
        with self.assertRaises(census.CensusError):
            census.validate_event({**event(), "executable_sha256": "e" * 64}, expected_exe="b" * 64)
        with self.assertRaises(census.CensusError):
            census.validate_event({**event(), "target_input_sha256": "E" * 64})

        with tempfile.TemporaryDirectory() as temporary:
            prefix = Path(temporary)
            log = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log.parent.mkdir(parents=True)
            line = "[2026-08-24 00:00:00.000] [GrassOracle] "
            log.write_text(line + json.dumps(event()) + "\n" + line + json.dumps(event()) + "\n", encoding="utf-8")
            fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                with self.assertRaises(census.CensusError):
                    census._extract_rendezvous(fd, prefix.stat().st_dev, prefix.stat().st_ino)
            finally:
                os.close(fd)

            log.write_text(line + json.dumps({"event": "large-ref-merge-ready"}) + "\n", encoding="utf-8")
            fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                with self.assertRaises(census.CensusError):
                    census._extract_rendezvous(fd, prefix.stat().st_dev, prefix.stat().st_ino)
            finally:
                os.close(fd)

    def test_image_symlink_hash_and_path_replacement_refuse(self):
        fixture = self.fixture()
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaises(census.CensusError):
                census._image_identity(image, "f" * 64)
            replacement = root / "replacement"
            replacement.write_bytes(b"replacement")
            image.unlink()
            image.symlink_to(replacement)
            with self.assertRaises(census.CensusError):
                census._image_identity(image, hashlib.sha256(replacement.read_bytes()).hexdigest())
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_artifacts_are_exclusive_private_and_descriptor_relative(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            os.chmod(root, 0o700)
            fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                value = event()
                event_fd = census._write_event(fd, "event.json", value)
                os.close(event_fd)
                self.assertEqual(stat.S_IMODE((root / "event.json").stat().st_mode), 0o600)
                with self.assertRaises(census.CensusError):
                    census._write_event(fd, "event.json", value)
                with self.assertRaises(census.CensusError):
                    census._write_json(fd, "../escape", value)
                with self.assertRaises(census.CensusError):
                    census.write_release(output_dir_fd=fd, name="release/evil", nonce="a" * 64)
                outside = root / "outside"
                outside.mkdir()
                release_name = "root-release-" + "a" * 64
                (root / release_name).symlink_to(outside / "release")
                with self.assertRaises((census.CensusError, OSError)):
                    census.write_release(
                        output_dir_fd=fd,
                        name=release_name,
                        nonce="a" * 64,
                    )
            finally:
                os.close(fd)

    def test_cli_no_event_refusal_and_acceptance_exit_contract(self):
        fixture = self.fixture()
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        prefix = root / "prefix"
        log = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
        prefix.mkdir()
        prefix_fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        try:
            common = [
                "--prefix-fd", str(prefix_fd), "--prefix-device", str(prefix.stat().st_dev),
                "--prefix-inode", str(prefix.stat().st_ino), "--capture-dir-fd", str(output_fd),
                "--capture-device", str(output.stat().st_dev), "--capture-inode", str(output.stat().st_ino),
                "--cgroup-fd", str(cgroup_fd), "--cgroup-device", str(cgroup.stat().st_dev),
                "--cgroup-inode", str(cgroup.stat().st_ino), "--proc-root", str(proc),
                "--staged-image", str(image), "--staged-image-sha256", hashlib.sha256(image.read_bytes()).hexdigest(),
                "--uid", str(os.getuid()), "--output-dir-fd", str(output_fd),
            ]
            self.assertEqual(census.main(common), 1)
            log.parent.mkdir(parents=True)
            log.write_text("[2026-08-24 00:00:00.000] [GrassOracle] {malformed\n", encoding="utf-8")
            self.assertEqual(census.main(common), 3)
            log.write_text(
                "[2026-08-24 00:00:00.000] [GrassOracle] " + json.dumps(event()) + "\n",
                encoding="utf-8",
            )
            accepted = common + [
                "--release-dir-fd", str(output_fd),
                "--release-name", "root-release-" + "a" * 64,
            ]
            self.assertEqual(census.main(accepted), 0)
            self.assertEqual(
                (output / ("root-release-" + "a" * 64)).read_text(encoding="ascii"),
                "a" * 64 + "\n",
            )
        finally:
            os.close(prefix_fd)
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_event_nonce_root_and_forbidden_claims_are_strict(self):
        value = event()
        value["schema"] = True
        with self.assertRaises(census.CensusError):
            census.validate_event(value)
        value = event()
        value["operation_nonce"] = "A" * 64
        with self.assertRaises(census.CensusError):
            census.validate_event(value)
        value = event()
        value["linux_pid_binding"] = "established"
        with self.assertRaises(census.CensusError):
            census.validate_event(value)
        value = event()
        value["root_address"] = "0x200100"
        with self.assertRaises(census.CensusError):
            census.validate_event(value)
        with self.assertRaises(census.CensusError):
            census.parse_cgroup_procs(b"100\n100\n")
        with self.assertRaises(census.CensusError):
            census.parse_maps(b"not a maps line\n")

    def test_virtual_query_protection_allows_only_readable_bases(self):
        for protection in (
            census.PAGE_READONLY, census.PAGE_READWRITE, census.PAGE_WRITECOPY,
            census.PAGE_EXECUTE_READ, census.PAGE_EXECUTE_READWRITE,
            census.PAGE_EXECUTE_WRITECOPY,
        ):
            self.assertTrue(census.is_readable_windows_protection(protection))
        for protection in (
            census.PAGE_NOACCESS, census.PAGE_EXECUTE, census.PAGE_GUARD,
            census.PAGE_READONLY | census.PAGE_GUARD,
            census.PAGE_READONLY | 0x200,
            0xDEAD,
        ):
            self.assertFalse(census.is_readable_windows_protection(protection))
        for value in (True, -1, "4", None):
            self.assertFalse(census.is_readable_windows_protection(value))

    def test_maps_permissions_grammar_is_positional_and_readable_is_first_bit(self):
        for permissions in ("-r--", "rrrr", "r--x", "r---", "r--q", "r-wp"):
            with self.assertRaises(census.CensusError, msg=permissions):
                census.parse_maps(
                    f"100000-110000 {permissions} 00000000 00:00 0 [heap]\n".encode()
                )
        entries = census.parse_maps(
            b"100000-110000 r-xp 00000000 00:00 0 [heap]\n"
        )
        self.assertEqual(census._mapping_for_root(entries, 0x100010), entries[0])
        with self.assertRaises(census.RootMappingAbsent):
            census._mapping_for_root(
                census.parse_maps(b"100000-110000 -w-p 00000000 00:00 0 [heap]\n"),
                0x100010,
            )

    def test_release_ack_is_strictly_nonce_root_case_hash_and_event_bound(self):
        root_event = event()
        acknowledged = release_ack(root_event)
        self.assertIs(
            census.validate_release_ack(
                acknowledged,
                event=root_event,
                expected_nonce="a" * 64,
                expected_case="fixture-order-a",
                expected_root=0x200100,
                expected_exe="b" * 64,
                expected_address_library="c" * 64,
                expected_target_input="d" * 64,
            ),
            acknowledged,
        )
        for key, value in (
            ("operation_nonce", "f" * 64),
            ("root_address", "0x0000000000200101"),
            ("case_id", "fixture-order-b"),
            ("executable_sha256", "e" * 64),
            ("address_library_sha256", "e" * 64),
            ("target_input_sha256", "e" * 64),
        ):
            forged = {**acknowledged, key: value}
            with self.assertRaises(census.CensusError, msg=key):
                census.validate_release_ack(forged, event=root_event)
        with self.assertRaises(census.CensusError):
            census.validate_release_ack(
                {**acknowledged, "bounded_hold_release_accepted": False},
                event=root_event,
            )

    def test_release_ack_extraction_rejects_missing_duplicate_and_forbidden_events(self):
        with tempfile.TemporaryDirectory() as temporary:
            prefix = Path(temporary)
            log = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log.parent.mkdir(parents=True)
            line = "[2026-08-24 00:00:00.000] [GrassOracle] "
            root_event = event()
            log.write_text(line + json.dumps(root_event) + "\n", encoding="utf-8")
            fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                with self.assertRaises(census.NoEvent):
                    census._extract_release_ack(fd, prefix.stat().st_dev, prefix.stat().st_ino)
                log.write_text(
                    line + json.dumps(root_event) + "\n" +
                    line + json.dumps(release_ack(root_event)) + "\n" +
                    line + json.dumps(release_ack(root_event)) + "\n",
                    encoding="utf-8",
                )
                with self.assertRaises(census.CensusError):
                    census._extract_release_ack(fd, prefix.stat().st_dev, prefix.stat().st_ino)
                log.write_text(
                    line + json.dumps(root_event) + "\n" +
                    line + json.dumps({"event": "large-ref-merge-ready-map"}) + "\n",
                    encoding="utf-8",
                )
                with self.assertRaises(census.CensusError):
                    census._extract_release_ack(fd, prefix.stat().st_dev, prefix.stat().st_ino)
            finally:
                os.close(fd)

    def test_deadline_is_injected_across_hash_member_read_artifact_and_release(self):
        class SequenceClock:
            def __init__(self, values: list[float]):
                self.values = iter(values)
                self.last = 0.0

            def __call__(self) -> float:
                self.last = next(self.values, self.last)
                return self.last

        fixture = self.fixture()
        temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaises(census.CensusError):
                census._image_identity(
                    image,
                    hashlib.sha256(image.read_bytes()).hexdigest(),
                    deadline=census.Deadline(2.0, SequenceClock([0.0, 0.0, 3.0])),
                )
            with self.assertRaises(census.CensusError):
                census._member_snapshot(
                    cgroup_fd, cgroup.stat().st_dev, cgroup.stat().st_ino,
                    proc, os.getuid(), deadline=census.Deadline(2.0, lambda: 3.0),
                )
            with self.assertRaises(census.CensusError):
                census._proc_read(
                    proc, 200, "maps", census.MAX_MAP_BYTES,
                    deadline=census.Deadline(2.0, lambda: 3.0),
                )
            with self.assertRaises(census.CensusError):
                census._write_json(
                    output_fd, "expired.json", event(),
                    deadline=census.Deadline(2.0, SequenceClock([0.0, 3.0])),
                )
            with self.assertRaises(census.CensusError):
                census.write_release(
                    output_dir_fd=output_fd, name="root-release-" + "a" * 64,
                    nonce="a" * 64, deadline=census.Deadline(2.0, lambda: 3.0),
                )
            self.assertFalse((output / ("root-release-" + "a" * 64)).exists())
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_release_is_nonce_bound_exclusive_and_private(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            os.chmod(root, 0o700)
            fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                nonce = "a" * 64
                name = "root-release-" + nonce
                census.write_release(output_dir_fd=fd, name=name, nonce=nonce)
                self.assertEqual((root / name).read_text(encoding="ascii"), nonce + "\n")
                self.assertEqual(stat.S_IMODE((root / name).stat().st_mode), 0o600)
                with self.assertRaises(OSError):
                    census.write_release(output_dir_fd=fd, name=name, nonce=nonce)
                with self.assertRaises(census.CensusError):
                    census.write_release(output_dir_fd=fd, name="../escape", nonce=nonce)
                with self.assertRaises(census.CensusError):
                    census.write_release(output_dir_fd=fd, name="release", nonce=nonce)
            finally:
                os.close(fd)


if __name__ == "__main__":
    unittest.main()
