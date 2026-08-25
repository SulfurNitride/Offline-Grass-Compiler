"""Synthetic tests for the diagnostic-only cmdline-shape refusal boundary."""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import stat
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import large_ref_root_census as census  # noqa: E402


VALIDATOR_PATH = Path(__file__).resolve().parents[1] / "tools" / "validate_large_ref_cmdline_shape_refusal.py"
TRIGGER_VALIDATOR_PATH = Path(__file__).resolve().parents[1] / "tools" / "validate_large_ref_root_trigger_identity.py"


def event() -> dict[str, object]:
    return {
        "schema": 3,
        "event": census.EVENT,
        "status": "held",
        "operation_nonce": "a" * 64,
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
        "root_address": "0x0000000000200100",
        "root_size": 0x90,
        "region_base": "0x0000000000200000",
        "region_size": "0x0000000000010000",
        "region_protect": 4,
        "linux_pid_binding": "not-established",
    }


def stat_line(pid: int, starttime: int) -> str:
    fields = ["S", "1", "1", "1"] + ["0"] * 16
    fields[19] = str(starttime)
    return f"{pid} (wine test) " + " ".join(fields) + "\n"


class CmdlineShapeRefusalTests(unittest.TestCase):
    def fixture(self):
        temporary = tempfile.TemporaryDirectory()
        root = Path(temporary.name)
        cgroup = root / "cgroup"
        proc = root / "proc"
        output = root / "capture"
        cgroup.mkdir()
        proc.mkdir()
        output.mkdir(mode=0o700)
        image = root / "SkyrimSE.exe"
        image.write_bytes(b"staged")
        pids = [100, 200, 201]
        (cgroup / "cgroup.procs").write_text("100\n200\n201\n", encoding="ascii")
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
        cmdlines = {
            100: str(image).encode() + b"\0",
            200: str(image).encode() + b"\0alpha\0\0omega\0",
            201: ("Z:" + str(image).replace("/", "\\")).encode() + b"\0plain\0",
        }
        for pid in pids:
            process = proc / str(pid)
            process.mkdir()
            (process / "stat").write_text(stat_line(pid, pid + 10), encoding="ascii")
            maps = "100000-110000 r--p 00000000 00:00 0 [heap]\n"
            if pid == 200:
                maps += "200000-210000 r--p 00000000 00:00 0 [heap]\n"
            (process / "maps").write_text(maps, encoding="ascii")
            (process / "cmdline").write_bytes(cmdlines[pid])
            (process / "comm").write_bytes(b"SkyrimSE.exe\n" if pid == 200 else b"helper\n")
            (process / "cwd").symlink_to(image.parent, target_is_directory=True)
            (process / "environ").write_bytes(
                b"".join(f"{key}={value}\0".encode("ascii") for key, value in environment.items())
            )
        cgroup_fd = os.open(cgroup, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        output_fd = os.open(output, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        return temporary, root, cgroup, proc, output, image, cgroup_fd, output_fd

    def writer_inputs(self, fixture):
        _temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        image_identity = census._image_identity(
            image, hashlib.sha256(image.read_bytes()).hexdigest()
        )
        members = census._member_snapshot(
            cgroup_fd, cgroup.stat().st_dev, cgroup.stat().st_ino,
            proc, os.getuid(), deadline=census.Deadline(census.time.monotonic() + 1),
        )
        return cgroup, proc, output, image_identity, members, cgroup_fd, output_fd

    def write_artifact(self, fixture, *, deadline=None, proc_reader=census._proc_read):
        cgroup, proc, _output, image_identity, members, cgroup_fd, output_fd = self.writer_inputs(fixture)
        return census._write_cmdline_shape_artifact(
            event=event(), members=members, cgroup_fd=cgroup_fd,
            cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
            proc_root=proc, image=image_identity, expected_uid=os.getuid(),
            output_dir_fd=output_fd, proc_reader=proc_reader, deadline=deadline,
        )

    def run_external_validator(self, output: Path, output_fd: int) -> int:
        args = [
            sys.executable, str(VALIDATOR_PATH),
            "--capture-dir-fd", str(output_fd),
            "--capture-device", str(output.stat().st_dev),
            "--capture-inode", str(output.stat().st_ino),
            "--expected-nonce", "a" * 64,
            "--expected-case", "fixture-order-a",
            "--expected-worldspace", "05000800",
            "--expected-exe", "b" * 64,
            "--expected-address-library", "c" * 64,
            "--expected-target-input", "d" * 64,
        ]
        return subprocess.run(args, pass_fds=(output_fd,), check=False).returncode

    def run_trigger_validator(self, output: Path, output_fd: int) -> int:
        args = [
            sys.executable, str(TRIGGER_VALIDATOR_PATH),
            "--capture-dir-fd", str(output_fd),
            "--capture-device", str(output.stat().st_dev),
            "--capture-inode", str(output.stat().st_ino),
            "--expected-root", "0x0000000000200100",
            "--expected-nonce", "a" * 64,
            "--expected-case", "fixture-order-a",
            "--expected-worldspace", "05000800",
            "--expected-exe", "b" * 64,
            "--expected-address-library", "c" * 64,
            "--expected-target-input", "d" * 64,
        ]
        return subprocess.run(args, pass_fds=(output_fd,), check=False).returncode

    def run_trigger_validator_with_prefix(self, output: Path, output_fd: int, prefix: Path, prefix_fd: int) -> int:
        args = [
            sys.executable, str(TRIGGER_VALIDATOR_PATH),
            "--capture-dir-fd", str(output_fd),
            "--capture-device", str(output.stat().st_dev),
            "--capture-inode", str(output.stat().st_ino),
            "--prefix-fd", str(prefix_fd),
            "--prefix-device", str(prefix.stat().st_dev),
            "--prefix-inode", str(prefix.stat().st_ino),
            "--expected-nonce", "a" * 64,
            "--expected-case", "fixture-order-a",
            "--expected-worldspace", "05000800",
            "--expected-exe", "b" * 64,
            "--expected-address-library", "c" * 64,
            "--expected-target-input", "d" * 64,
        ]
        return subprocess.run(args, pass_fds=(output_fd, prefix_fd), check=False).returncode

    def test_empty_argument_refusal_writes_structural_artifact_without_release(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaisesRegex(census.EmptyArgumentRefusal, "empty argument"):
                census.census(
                    event=event(), cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
                    proc_root=proc, staged_image=image,
                    staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                    expected_uid=os.getuid(), output_dir_fd=output_fd,
                    runner_pid=100, runner_starttime=110,
                    timeout_seconds=0.05, interval_seconds=0.001,
                )
            artifact = output / census.CMDLINE_SHAPE_FILENAME
            payload = artifact.read_bytes()
            value = census.parse_cmdline_shape_refusal_bytes(
                payload,
                expected_nonce="a" * 64,
                expected_case="fixture-order-a",
                expected_worldspace="05000800",
                expected_exe="b" * 64,
                expected_address_library="c" * 64,
                expected_target_input="d" * 64,
            )
            self.assertEqual(stat.S_IMODE(artifact.stat().st_mode), 0o600)
            self.assertEqual(value["member_count"], 3)
            self.assertEqual(value["cgroup_device"], cgroup.stat().st_dev)
            self.assertEqual(value["cgroup_inode"], cgroup.stat().st_ino)
            members = value["members"]
            self.assertEqual([member["ordinal"] for member in members], [0, 1, 2])
            self.assertEqual(members[0]["empty_argument_indices"], [])
            self.assertEqual(members[0]["argv0_relation"], "exact-staged-path")
            self.assertEqual(members[1]["empty_argument_indices"], [2])
            self.assertEqual(members[1]["argv0_relation"], "exact-staged-path")
            self.assertEqual(members[2]["empty_argument_indices"], [])
            self.assertEqual(members[2]["argv0_relation"], "exact-staged-path")
            forbidden = {
                "argv", "argv_bytes", "argument_hash", "argument_sha256", "environment",
                "comm", "cwd", "path", "staged_image_path",
            }
            self.assertTrue(forbidden.isdisjoint(value))
            serialized = payload.decode("utf-8")
            self.assertNotIn(str(image), serialized)
            self.assertNotIn("alpha", serialized)
            self.assertNotIn("omega", serialized)
            self.assertFalse(any(name.startswith("root-release-") for name in os.listdir(output)))
            self.assertFalse((output / "RootReleaseAck.json").exists())
            digest = output / (census.CMDLINE_SHAPE_FILENAME + ".sha256")
            self.assertIn(hashlib.sha256(payload).hexdigest(), digest.read_text(encoding="ascii"))
            trigger = output / census.ROOT_TRIGGER_FILENAME
            trigger_value = census.parse_root_trigger_identity_bytes(
                trigger.read_bytes(), expected_nonce="a" * 64,
                expected_case="fixture-order-a", expected_worldspace="05000800",
                expected_root=0x200100, expected_exe="b" * 64,
                expected_address_library="c" * 64, expected_target_input="d" * 64,
            )
            self.assertEqual(trigger_value["trigger"]["ordinal"], 1)
            self.assertEqual(trigger_value["trigger"]["pid"], 200)
            self.assertEqual(trigger_value["trigger"]["root_mapping_attestation"], "two-stable-maps-reads")
            self.assertEqual(trigger_value["trigger"]["environment_relation"], "expected-fields")
            self.assertEqual(trigger_value["trigger"]["native_module_relation"], census.NATIVE_MODULE_RELATION)
            self.assertEqual(trigger_value["trigger"]["executable_provenance"], census.LINUX_IMAGE_PROVENANCE)
            self.assertEqual(trigger_value["trigger"]["cmdline_shape"]["empty_argument_indices"], [2])
            forbidden_trigger = {
                "argv", "argv_bytes", "argument_hash", "argument_sha256", "environment",
                "comm", "cwd", "path", "staged_image_path", "memory", "module_hash",
            }
            self.assertTrue(forbidden_trigger.isdisjoint(trigger_value))
            self.assertNotIn(str(image), trigger.read_text(encoding="utf-8"))
            self.assertEqual(self.run_trigger_validator(output, output_fd), 0)
            trigger_path = output / census.ROOT_TRIGGER_FILENAME
            sidecar_path = output / (census.ROOT_TRIGGER_FILENAME + ".sha256")
            os.chmod(trigger_path, 0o644)
            self.assertEqual(self.run_trigger_validator(output, output_fd), 2)
            os.chmod(trigger_path, 0o600)
            os.chmod(sidecar_path, 0o644)
            self.assertEqual(self.run_trigger_validator(output, output_fd), 2)
            os.chmod(sidecar_path, 0o600)
            prefix = output.parent / "prefix"
            log = prefix / "drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/GrassOracle.log"
            log.parent.mkdir(parents=True)
            log.write_text(
                "[2026-08-24 00:00:00.000] [GrassOracle] " + json.dumps(event()) + "\n",
                encoding="utf-8",
            )
            prefix_fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
            try:
                self.assertEqual(self.run_trigger_validator_with_prefix(output, output_fd, prefix, prefix_fd), 0)
            finally:
                os.close(prefix_fd)
            trigger_digest = output / (census.ROOT_TRIGGER_FILENAME + ".sha256")
            self.assertIn(hashlib.sha256(trigger.read_bytes()).hexdigest(), trigger_digest.read_text(encoding="ascii"))
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_root_trigger_schema_rejects_wrong_or_duplicate_trigger_and_overclaim(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaises(census.RootTriggerIdentityRefusal):
                census.census(
                    event=event(), cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
                    proc_root=proc, staged_image=image,
                    staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                    expected_uid=os.getuid(), output_dir_fd=output_fd,
                    runner_pid=100, runner_starttime=110,
                    timeout_seconds=0.05, interval_seconds=0.001,
                )
            value = json.loads((output / census.ROOT_TRIGGER_FILENAME).read_text(encoding="utf-8"))
            forged = json.loads(json.dumps(value))
            forged["trigger"]["ordinal"] = 0
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(forged, expected_root=0x200100)
            forged = json.loads(json.dumps(value))
            forged["trigger"]["native_module_relation"] = "exact-staged-image"
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(forged, expected_root=0x200100)
            forged = json.loads(json.dumps(value))
            forged["trigger"]["cmdline_shape"]["empty_argument_classification"] = "suffix-empty"
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(forged, expected_root=0x200100)
            forged = json.loads(json.dumps(value))
            forged["trigger"]["cmdline_shape"]["argv0_relation"] = "unavailable"
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(forged, expected_root=0x200100)
            forged = json.loads(json.dumps(value))
            forged["trigger"]["cmdline_shape"]["cmdline_byte_length"] = 4
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(forged, expected_root=0x200100)
            forged = json.loads(json.dumps(value))
            forged["trigger"]["environment_relation"] = "mismatch"
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(forged, expected_root=0x200100)
            duplicate = json.dumps(value, separators=(",", ":"))[:-1] + ',"schema":1}'
            with self.assertRaises(census.CensusError):
                census.parse_root_trigger_identity_bytes(duplicate.encode("utf-8"))
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_root_trigger_metadata_mismatch_is_labeled_and_malformed_metadata_refuses(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            (proc / "200" / "environ").write_bytes(b"GRASS_ORACLE_MODE=wrong\0")
            members = census._member_snapshot(
                cgroup_fd, cgroup.stat().st_dev, cgroup.stat().st_ino,
                proc, os.getuid(), deadline=census.Deadline(census.time.monotonic() + 1),
            )
            image_identity = census._image_identity(image, hashlib.sha256(image.read_bytes()).hexdigest())
            result = census._write_root_trigger_identity_artifact(
                event=event(), members=members, trigger_identity=members[1],
                cgroup_fd=cgroup_fd, cgroup_device=cgroup.stat().st_dev,
                cgroup_inode=cgroup.stat().st_ino, proc_root=proc, address=0x200100,
                image=image_identity, expected_uid=os.getuid(), output_dir_fd=output_fd,
            )
            self.assertEqual(result["trigger"]["environment_relation"], "mismatch")
            self.assertEqual(result["trigger"]["launch_correlation"], "metadata-mismatch")
            (proc / "200" / "comm").write_bytes(b"malformed")
            with self.assertRaises(census.CensusError):
                census._write_root_trigger_identity_artifact(
                    event=event(), members=members, trigger_identity=members[1],
                    cgroup_fd=cgroup_fd, cgroup_device=cgroup.stat().st_dev,
                    cgroup_inode=cgroup.stat().st_ino, proc_root=proc, address=0x200100,
                    image=image_identity, expected_uid=os.getuid(), output_dir_fd=output_fd,
                    output_name="malformed.json",
                )
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_root_trigger_validator_rejects_pair_cross_binding_forgery(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaises(census.RootTriggerIdentityRefusal):
                census.census(
                    event=event(), cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
                    proc_root=proc, staged_image=image,
                    staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                    expected_uid=os.getuid(), output_dir_fd=output_fd,
                    runner_pid=100, runner_starttime=110,
                    timeout_seconds=0.05, interval_seconds=0.001,
                )
            shape_path = output / census.CMDLINE_SHAPE_FILENAME
            shape_value = json.loads(shape_path.read_text(encoding="utf-8"))
            shape_value["members"][2]["pid"] = 202
            shape_payload = (json.dumps(shape_value, separators=(",", ":"), sort_keys=True) + "\n").encode()
            shape_path.write_bytes(shape_payload)
            (output / (census.CMDLINE_SHAPE_FILENAME + ".sha256")).write_text(
                hashlib.sha256(shape_payload).hexdigest() + "  " + census.CMDLINE_SHAPE_FILENAME + "\n",
                encoding="ascii",
            )
            os.chmod(shape_path, 0o600)
            os.chmod(output / (census.CMDLINE_SHAPE_FILENAME + ".sha256"), 0o600)
            self.assertEqual(self.run_trigger_validator(output, output_fd), 2)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_root_trigger_empty_classification_preserves_all_prefix_and_suffix(self):
        self.assertEqual(census._empty_argument_classification([0], 1), "all-empty")
        self.assertEqual(census._empty_argument_classification([0, 1], 4), "prefix-empty")
        self.assertEqual(census._empty_argument_classification([2, 3], 4), "suffix-empty")
        self.assertEqual(census._empty_argument_classification([1], 4), "interior-empty")
        self.assertEqual(census._empty_argument_classification([0, 2], 4), "mixed-empty")

    def test_root_trigger_validator_rejects_nonreadable_mapping_permissions(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            with self.assertRaises(census.RootTriggerIdentityRefusal):
                census.census(
                    event=event(), cgroup_fd=cgroup_fd,
                    cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
                    proc_root=proc, staged_image=image,
                    staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                    expected_uid=os.getuid(), output_dir_fd=output_fd,
                    runner_pid=100, runner_starttime=110,
                    timeout_seconds=0.05, interval_seconds=0.001,
                )
            value = json.loads((output / census.ROOT_TRIGGER_FILENAME).read_text(encoding="utf-8"))
            value["trigger"]["mapping_permissions"] = "-r-p"
            with self.assertRaises(census.CensusError):
                census.validate_root_trigger_identity(value, expected_root=0x200100)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_root_trigger_partial_artifact_is_retained_but_validator_rejects(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            members = census._member_snapshot(
                cgroup_fd, cgroup.stat().st_dev, cgroup.stat().st_ino,
                proc, os.getuid(), deadline=census.Deadline(census.time.monotonic() + 1),
            )
            image_identity = census._image_identity(image, hashlib.sha256(image.read_bytes()).hexdigest())
            real_write = os.write
            partial_prefix = b""
            first_write = True

            def partial_then_fail(fd, payload):
                nonlocal first_write, partial_prefix
                if first_write:
                    first_write = False
                    partial_prefix = payload[:4]
                    real_write(fd, partial_prefix)
                    raise OSError("synthetic partial write")
                return real_write(fd, payload)

            with mock.patch.object(census.os, "write", side_effect=partial_then_fail):
                with self.assertRaises(OSError):
                    census._write_root_trigger_identity_artifact(
                        event=event(), members=members, trigger_identity=members[1],
                        cgroup_fd=cgroup_fd, cgroup_device=cgroup.stat().st_dev,
                        cgroup_inode=cgroup.stat().st_ino, proc_root=proc, address=0x200100,
                        image=image_identity, expected_uid=os.getuid(), output_dir_fd=output_fd,
                    )
            artifact = output / census.ROOT_TRIGGER_FILENAME
            self.assertEqual(artifact.read_bytes(), partial_prefix)
            self.assertFalse((output / (census.ROOT_TRIGGER_FILENAME + ".sha256")).exists())
            self.assertEqual(self.run_trigger_validator(output, output_fd), 2)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_shape_parser_relations_and_strict_fail_closed_inputs(self):
        fixture = self.fixture()
        temporary, _root, _cgroup, _proc, _output, image, cgroup_fd, output_fd = fixture
        try:
            image_identity = census._image_identity(
                image, hashlib.sha256(image.read_bytes()).hexdigest()
            )
            exact = census._parse_cmdline_shape(str(image).encode() + b"\0\0", image_identity)
            self.assertEqual(exact["empty_argument_indices"], [1])
            self.assertEqual(exact["argv0_relation"], "exact-staged-path")
            windows = census._parse_cmdline_shape(
                ("Z:" + str(image).replace("/", "\\")).encode() + b"\0x\0\0",
                image_identity,
            )
            self.assertEqual(windows["argv0_relation"], "exact-staged-path")
            unavailable = census._parse_cmdline_shape(b"\0x\0", image_identity)
            self.assertEqual(unavailable["argv0_relation"], "unavailable")
            other = census._parse_cmdline_shape(b"other\0x\0\0", image_identity)
            self.assertEqual(other["argv0_relation"], "other")
            no_empty = census._parse_cmdline_shape(str(image).encode() + b"\0x\0", image_identity)
            self.assertEqual(no_empty["empty_argument_indices"], [])
            for payload in (b"x", b"x\0\xff\0", b"x\0", b"x\0" + b"a" * census.MAX_CMDLINE_BYTES):
                if payload == b"x\0":
                    continue
                with self.assertRaises(census.CensusError):
                    census._parse_cmdline_shape(payload, image_identity)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_artifact_schema_rejects_duplicates_forbidden_fields_and_noncanonical_members(self):
        fixture = self.fixture()
        temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
        try:
            image_identity = census._image_identity(
                image, hashlib.sha256(image.read_bytes()).hexdigest()
            )
            members = census._member_snapshot(
                cgroup_fd, cgroup.stat().st_dev, cgroup.stat().st_ino,
                proc, os.getuid(), deadline=census.Deadline(census.time.monotonic() + 1),
            )
            result = census._write_cmdline_shape_artifact(
                event=event(), members=members, cgroup_fd=cgroup_fd,
                cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
                proc_root=proc, image=image_identity, expected_uid=os.getuid(),
                output_dir_fd=output_fd,
            )
            with self.assertRaises(census.CensusError):
                census.validate_cmdline_shape_refusal({**result, "argv": "forbidden"})
            duplicate = json.dumps(result, separators=(",", ":"))[:-1] + ',"schema":1}'
            with self.assertRaises(census.CensusError):
                census.parse_cmdline_shape_refusal_bytes(duplicate.encode("utf-8"))
            duplicate_pid = json.loads(json.dumps(result))
            duplicate_pid["members"][1]["pid"] = duplicate_pid["members"][0]["pid"]
            with self.assertRaisesRegex(census.CensusError, "strictly increasing"):
                census.validate_cmdline_shape_refusal(duplicate_pid)
            swapped_pid = json.loads(json.dumps(result))
            swapped_pid["members"][0]["pid"], swapped_pid["members"][1]["pid"] = (
                swapped_pid["members"][1]["pid"], swapped_pid["members"][0]["pid"]
            )
            with self.assertRaisesRegex(census.CensusError, "strictly increasing"):
                census.validate_cmdline_shape_refusal(swapped_pid)
            reordered = dict(result)
            reordered["members"] = list(reversed(reordered["members"]))
            with self.assertRaises(census.CensusError):
                census.validate_cmdline_shape_refusal(reordered)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_external_validator_checks_sidecar_and_namespace_binding(self):
        fixture = self.fixture()
        temporary, _root, _cgroup, _proc, output, _image, cgroup_fd, output_fd = fixture
        try:
            self.write_artifact(fixture)
            self.assertEqual(self.run_external_validator(output, output_fd), 0)

            validator_spec = importlib.util.spec_from_file_location(
                "cmdline_shape_validator_for_test", VALIDATOR_PATH
            )
            self.assertIsNotNone(validator_spec)
            assert validator_spec is not None and validator_spec.loader is not None
            validator = importlib.util.module_from_spec(validator_spec)
            validator_spec.loader.exec_module(validator)
            sidecar_name = census.CMDLINE_SHAPE_FILENAME + ".sha256"
            real_stat = os.stat

            def replaced_sidecar(path, *args, **kwargs):
                result = real_stat(path, *args, **kwargs)
                if path == sidecar_name:
                    fields = list(result)
                    fields[1] += 1
                    return os.stat_result(fields)
                return result

            with mock.patch.object(validator.os, "stat", side_effect=replaced_sidecar):
                with self.assertRaises(census.CensusError, msg="sidecar namespace race"):
                    validator._read_artifact(
                        output_fd, output.stat().st_dev, output.stat().st_ino
                    )
            os.chmod(output / census.CMDLINE_SHAPE_FILENAME, 0o644)
            self.assertEqual(self.run_external_validator(output, output_fd), 2)
            os.chmod(output / census.CMDLINE_SHAPE_FILENAME, 0o600)
            os.chmod(output / (census.CMDLINE_SHAPE_FILENAME + ".sha256"), 0o644)
            self.assertEqual(self.run_external_validator(output, output_fd), 2)
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_root_trigger_validator_holds_pair_and_rejects_each_final_replacement_race(self):
        validator_spec = importlib.util.spec_from_file_location(
            "root_trigger_validator_for_test", TRIGGER_VALIDATOR_PATH
        )
        self.assertIsNotNone(validator_spec)
        assert validator_spec is not None and validator_spec.loader is not None
        validator = importlib.util.module_from_spec(validator_spec)
        validator_spec.loader.exec_module(validator)
        for replaced_name in (
            census.ROOT_TRIGGER_FILENAME,
            census.CMDLINE_SHAPE_FILENAME,
            census.ROOT_TRIGGER_FILENAME + ".sha256",
            census.CMDLINE_SHAPE_FILENAME + ".sha256",
        ):
            fixture = self.fixture()
            temporary, _root, cgroup, proc, output, image, cgroup_fd, output_fd = fixture
            held = ()
            try:
                with self.assertRaises(census.RootTriggerIdentityRefusal):
                    census.census(
                        event=event(), cgroup_fd=cgroup_fd,
                        cgroup_device=cgroup.stat().st_dev, cgroup_inode=cgroup.stat().st_ino,
                        proc_root=proc, staged_image=image,
                        staged_image_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                        expected_uid=os.getuid(), output_dir_fd=output_fd,
                        runner_pid=100, runner_starttime=110,
                        timeout_seconds=0.05, interval_seconds=0.001,
                    )
                opened = validator._read_artifact(
                    output_fd, output.stat().st_dev, output.stat().st_ino,
                )
                self.assertIsNotNone(opened)
                assert opened is not None
                held = opened
                by_name = {item.name: item for item in held}
                validator._validate_sidecars(held)
                trigger_value = census.parse_root_trigger_identity_bytes(
                    by_name[census.ROOT_TRIGGER_FILENAME].payload,
                    expected_root=0x200100,
                )
                shape_value = census.parse_cmdline_shape_refusal_bytes(
                    by_name[census.CMDLINE_SHAPE_FILENAME].payload,
                )
                validator._cross_validate_pair(trigger_value, shape_value)
                path = output / replaced_name
                original = path.read_bytes()
                path.unlink()
                path.write_bytes(original)
                os.chmod(path, 0o600)
                with self.assertRaises(census.CensusError):
                    validator._final_restat(
                        output_fd, output.stat().st_dev, output.stat().st_ino, held,
                    )
            finally:
                for item in held:
                    os.close(item.fd)
                os.close(cgroup_fd)
                os.close(output_fd)
                temporary.cleanup()

    def test_writer_existing_symlink_and_identity_races_refuse_without_artifacts(self):
        fixture = self.fixture()
        temporary, root, _cgroup, _proc, output, _image, cgroup_fd, output_fd = fixture
        try:
            artifact = output / census.CMDLINE_SHAPE_FILENAME
            artifact.write_bytes(b"existing")
            with self.assertRaises(census.CensusError):
                self.write_artifact(fixture)
            artifact.unlink()
            replacement = root / "replacement"
            replacement.write_bytes(b"replacement")
            artifact.symlink_to(replacement)
            with self.assertRaises(census.CensusError):
                self.write_artifact(fixture)
            artifact.unlink()

            original_identity = census._proc_identity
            calls = 0

            def changed_identity(*args, **kwargs):
                nonlocal calls
                value = original_identity(*args, **kwargs)
                calls += 1
                if calls > 2 and value.pid == 200:
                    return census.ProcIdentity(value.pid, value.uid, value.starttime + 1)
                return value

            with mock.patch.object(census, "_proc_identity", side_effect=changed_identity):
                with self.assertRaisesRegex(census.CensusError, "PID/starttime/UID"):
                    self.write_artifact(fixture)
            self.assertFalse(artifact.exists())

            calls = 0

            def changed_uid(*args, **kwargs):
                nonlocal calls
                value = original_identity(*args, **kwargs)
                calls += 1
                if calls > 2 and value.pid == 200:
                    return census.ProcIdentity(value.pid, value.uid + 1, value.starttime)
                return value

            with mock.patch.object(census, "_proc_identity", side_effect=changed_uid):
                with self.assertRaisesRegex(census.CensusError, "PID/starttime/UID"):
                    self.write_artifact(fixture)
            self.assertFalse(artifact.exists())

            original_read_cgroup = census._read_cgroup
            calls = 0

            def changed_membership(*args, **kwargs):
                nonlocal calls
                calls += 1
                if calls > 1:
                    return [100, 200]
                return original_read_cgroup(*args, **kwargs)

            with mock.patch.object(census, "_read_cgroup", side_effect=changed_membership):
                with self.assertRaisesRegex(census.CensusError, "membership"):
                    self.write_artifact(fixture)
            self.assertFalse(artifact.exists())
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()

    def test_writer_deadline_partial_write_and_replacement_preserved(self):
        fixture = self.fixture()
        temporary, _root, _cgroup, _proc, output, _image, cgroup_fd, output_fd = fixture
        artifact = output / census.CMDLINE_SHAPE_FILENAME
        sidecar = output / (census.CMDLINE_SHAPE_FILENAME + ".sha256")
        try:
            class Clock:
                expired = False

                def __call__(self):
                    return 2.0 if self.expired else 0.0

            clock = Clock()
            real_write = os.write
            first_write = True

            def expire_after_write(fd, payload):
                nonlocal first_write
                result = real_write(fd, payload)
                if first_write:
                    first_write = False
                    clock.expired = True
                return result

            with mock.patch.object(census.os, "write", side_effect=expire_after_write):
                with self.assertRaises(census.CensusError):
                    self.write_artifact(
                        fixture, deadline=census.Deadline(1.0, clock)
                    )
            self.assertTrue(artifact.exists())
            self.assertFalse(sidecar.exists())
            self.assertEqual(self.run_external_validator(output, output_fd), 2)
            self.assertFalse((output / "RootReleaseAck.json").exists())
            self.assertFalse(any(name.startswith("root-release-") for name in os.listdir(output)))
            artifact.unlink()

            first_write = True
            partial_prefix = b""

            def partial_then_fail(fd, payload):
                nonlocal first_write, partial_prefix
                if first_write:
                    first_write = False
                    partial_prefix = payload[:4]
                    real_write(fd, partial_prefix)
                    raise OSError("synthetic partial write")
                return real_write(fd, payload)

            with mock.patch.object(census.os, "write", side_effect=partial_then_fail):
                with self.assertRaises(OSError):
                    self.write_artifact(fixture)
            self.assertTrue(artifact.exists())
            self.assertEqual(artifact.read_bytes(), partial_prefix)
            self.assertFalse(sidecar.exists())
            self.assertEqual(self.run_external_validator(output, output_fd), 2)
            self.assertFalse((output / "RootReleaseAck.json").exists())
            artifact.unlink()

            first_write = True

            def replace_after_write(fd, payload):
                nonlocal first_write
                result = real_write(fd, payload)
                if first_write:
                    first_write = False
                    artifact.unlink()
                    artifact.write_bytes(b"replacement")
                    os.chmod(artifact, 0o600)
                return result

            with mock.patch.object(census.os, "write", side_effect=replace_after_write):
                with self.assertRaises(census.CensusError):
                    self.write_artifact(fixture)
            self.assertEqual(artifact.read_bytes(), b"replacement")
            self.assertFalse(sidecar.exists())
            self.assertEqual(self.run_external_validator(output, output_fd), 2)
            self.assertFalse((output / "RootReleaseAck.json").exists())
            self.assertFalse(any(name.startswith("root-release-") for name in os.listdir(output)))
        finally:
            os.close(cgroup_fd)
            os.close(output_fd)
            temporary.cleanup()


if __name__ == "__main__":
    unittest.main()
