from __future__ import annotations

import ctypes
import hashlib
import importlib.util
import json
import os
import pathlib
import shutil
import stat
import subprocess
import tempfile
import unittest
from types import SimpleNamespace
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("rnam_freeze_snapshot", ROOT / "tools" / "rnam_freeze_snapshot.py")
assert SPEC is not None and SPEC.loader is not None
RNAM = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RNAM)


class RnamFreezeSnapshotTests(unittest.TestCase):
    def owned_dir(self) -> tuple[tempfile.TemporaryDirectory[str], pathlib.Path, int]:
        temporary = tempfile.TemporaryDirectory(prefix="ogc-rnam-")
        root = pathlib.Path(temporary.name)
        fd = RNAM.open_absolute_dir(root)
        return temporary, root, fd

    def test_sentinel_bounds_and_unreadable_read(self) -> None:
        self.assertEqual(RNAM.SENTINEL_SHA256, hashlib.sha256(RNAM.SENTINEL).hexdigest())
        with self.assertRaises(RNAM.TransportError):
            RNAM.bounded_decimal(True)
        with self.assertRaises(RNAM.TransportError):
            RNAM.bounded_decimal(RNAM.UINT64_MAX + 1)
        with self.assertRaises(RNAM.TransportError):
            RNAM.process_vm_read(os.getpid(), 1, RNAM.MAX_READ + 1)
        with self.assertRaises(RNAM.TransportError) as unreadable:
            RNAM.process_vm_read(os.getpid(), 1, len(RNAM.SENTINEL))
        self.assertEqual(unreadable.exception.code, "read-failed")
        with self.assertRaises(RNAM.TransportError):
            RNAM.process_vm_read(os.getpid(), RNAM.UINT64_MAX - 2, 4)

    def test_process_vm_read_rejects_short_positive_read(self) -> None:
        fake_readv = mock.Mock(return_value=len(RNAM.SENTINEL) - 1)
        with mock.patch.object(RNAM.ctypes, "CDLL", return_value=SimpleNamespace(process_vm_readv=fake_readv)):
            with self.assertRaises(RNAM.TransportError) as partial:
                RNAM.process_vm_read(os.getpid(), 1, len(RNAM.SENTINEL))
        self.assertEqual(partial.exception.code, "read-partial")

    def test_fixture_identity_and_range_fail_closed(self) -> None:
        buffer = ctypes.create_string_buffer(RNAM.SENTINEL, len(RNAM.SENTINEL))
        pid = os.getpid()
        starttime = RNAM.proc_starttime(pid)
        executable = RNAM.proc_exe(pid)
        metadata = {
            "schema": 1,
            "kind": "ogc-rnam-freeze-fixture",
            "nonce": "fixture-test-nonce",
            "pid": pid,
            "starttime": starttime,
            "uid": os.getuid(),
            "executable": str(executable),
            "executable_sha256": RNAM.sha256_file(executable),
            "fixture": str(RNAM.SCRIPT),
            "fixture_sha256": RNAM.sha256_file(RNAM.SCRIPT),
            "address": ctypes.addressof(buffer),
            "length": len(RNAM.SENTINEL),
            "sentinel_sha256": RNAM.SENTINEL_SHA256,
        }
        self.assertEqual(
            RNAM.strict_fixture(
                metadata,
                nonce=metadata["nonce"],
                expected_executable=str(executable),
                expected_script=str(RNAM.SCRIPT),
                expected_executable_sha256=metadata["executable_sha256"],
                expected_script_sha256=metadata["fixture_sha256"],
                pid=pid,
                starttime=starttime,
            ),
            (metadata["address"], len(RNAM.SENTINEL)),
        )
        for field, value in (
            ("nonce", "wrong-nonce"),
            ("starttime", starttime + 1),
            ("uid", os.getuid() + 1),
            ("executable_sha256", "0" * 64),
            ("fixture_sha256", "0" * 64),
            ("address", RNAM.UINT64_MAX - 1),
            ("length", RNAM.MAX_READ + 1),
        ):
            mutated = dict(metadata)
            mutated[field] = value
            with self.assertRaises(RNAM.TransportError, msg=field):
                RNAM.strict_fixture(
                    mutated,
                    nonce=metadata["nonce"],
                    expected_executable=str(executable),
                    expected_script=str(RNAM.SCRIPT),
                    expected_executable_sha256=metadata["executable_sha256"],
                    expected_script_sha256=metadata["fixture_sha256"],
                    pid=pid,
                    starttime=starttime,
                )

    def test_work_path_component_and_mode_attestation(self) -> None:
        with tempfile.TemporaryDirectory(prefix="ogc-rnam-parent-") as parent:
            parent_path = pathlib.Path(parent)
            child = parent_path / "child"
            child.mkdir(mode=0o700)
            fd = RNAM.open_absolute_dir(child)
            os.close(fd)
            link = parent_path / "link"
            link.symlink_to(child, target_is_directory=True)
            with self.assertRaises(RNAM.TransportError):
                RNAM.open_absolute_dir(link)
            intermediate = parent_path / "intermediate"
            intermediate.symlink_to(parent_path, target_is_directory=True)
            with self.assertRaises(RNAM.TransportError):
                RNAM.open_absolute_dir(intermediate / "child")
            os.chmod(child, 0o755)
            with self.assertRaises(RNAM.TransportError):
                RNAM.open_absolute_dir(child)

    def test_work_root_policy_allows_private_capture_and_tmp_only(self) -> None:
        capture_parent = ROOT / "captures" / "private"
        with tempfile.TemporaryDirectory(prefix="ogc-policy-", dir=capture_parent) as capture:
            fd = RNAM.open_absolute_dir(pathlib.Path(capture))
            os.close(fd)
        with tempfile.TemporaryDirectory(prefix="ogc-policy-") as temporary:
            fd = RNAM.open_absolute_dir(pathlib.Path(temporary))
            os.close(fd)
        with tempfile.TemporaryDirectory(prefix="ogc-policy-", dir="/var/tmp") as arbitrary:
            with self.assertRaises(RNAM.TransportError) as rejected:
                RNAM.open_absolute_dir(pathlib.Path(arbitrary))
            self.assertEqual(rejected.exception.code, "work-policy")
        with self.assertRaises(RNAM.TransportError):
            RNAM.open_absolute_dir(ROOT / "captures" / "private")

    def test_protocol_duplicate_trailing_and_symlink_refusal(self) -> None:
        temporary, root, fd = self.owned_dir()
        try:
            pathlib.Path(root / "duplicate.json").write_bytes(b'{"schema":1,"schema":1}\n')
            (root / "duplicate.json").chmod(0o600)
            with self.assertRaises(RNAM.TransportError) as duplicate:
                RNAM.read_private_json(fd, "duplicate.json")
            self.assertEqual(duplicate.exception.code, "protocol-duplicate")
            pathlib.Path(root / "trailing.json").write_bytes(b'{"schema":1}\nextra\n')
            (root / "trailing.json").chmod(0o600)
            with self.assertRaises(RNAM.TransportError) as trailing:
                RNAM.read_private_json(fd, "trailing.json")
            self.assertEqual(trailing.exception.code, "protocol-framing")
            (root / "link.json").symlink_to(root / "duplicate.json")
            with self.assertRaises(RNAM.TransportError):
                RNAM.read_private_json(fd, "link.json")
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_exclusive_output_preserves_replacement_and_existing_names(self) -> None:
        temporary, root, fd = self.owned_dir()
        try:
            device, inode, size = RNAM.write_exclusive(fd, "snapshot.bin", RNAM.SENTINEL)
            self.assertEqual((size, device, inode), (len(RNAM.SENTINEL), (root / "snapshot.bin").stat().st_dev, (root / "snapshot.bin").stat().st_ino))
            with self.assertRaises(RNAM.TransportError) as existing:
                RNAM.write_exclusive(fd, "snapshot.bin", RNAM.SENTINEL)
            self.assertEqual(existing.exception.code, "output-create")
            replacement = type("Replacement", (), {"st_dev": device, "st_ino": inode + 100000, "st_size": len(RNAM.SENTINEL), "st_mode": stat.S_IFREG | 0o600})()
            with mock.patch.object(RNAM.os, "stat", return_value=replacement):
                with self.assertRaises(RNAM.TransportError) as replaced:
                    RNAM.write_exclusive(fd, "replacement.bin", RNAM.SENTINEL)
            self.assertEqual(replaced.exception.code, "output-identity")
            # The current name remains present: no foreign/replaced name is
            # ever removed merely because post-create attestation failed.
            self.assertTrue((root / "replacement.bin").exists())
            (root / "symlink.bin").symlink_to(root / "outside.bin")
            with self.assertRaises(RNAM.TransportError):
                RNAM.write_exclusive(fd, "symlink.bin", RNAM.SENTINEL)
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_every_control_symlink_and_existing_name_refuses(self) -> None:
        temporary, root, fd = self.owned_dir()
        try:
            for name in RNAM.CONTROL_NAMES:
                (root / name).symlink_to(root / "outside")
                with self.assertRaises(RNAM.TransportError, msg=name):
                    RNAM.write_exclusive(fd, name, b"x\n")
                (root / name).unlink()
                RNAM.write_exclusive(fd, name, b"x\n")
                with self.assertRaises(RNAM.TransportError, msg=name):
                    RNAM.write_exclusive(fd, name, b"x\n")
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_snapshot_acceptance_revalidates_identity_hash_and_mutation(self) -> None:
        temporary, root, fd = self.owned_dir()
        try:
            device, inode, size = RNAM.write_exclusive(fd, RNAM.SNAPSHOT_NAME, RNAM.SENTINEL)
            result = {"snapshot": {"name": RNAM.SNAPSHOT_NAME, "device": device, "inode": inode, "size": size}, "read_sha256": RNAM.SENTINEL_SHA256}
            accepted = RNAM.read_snapshot(fd, result)
            self.assertEqual(accepted["sha256"], RNAM.SENTINEL_SHA256)
            (root / RNAM.SNAPSHOT_NAME).chmod(0o644)
            with self.assertRaises(RNAM.TransportError):
                RNAM.read_snapshot(fd, result)
            (root / RNAM.SNAPSHOT_NAME).chmod(0o600)
            bad = dict(result)
            bad["snapshot"] = dict(result["snapshot"], inode=inode + 1)
            with self.assertRaises(RNAM.TransportError):
                RNAM.read_snapshot(fd, bad)
            os.unlink(RNAM.SNAPSHOT_NAME, dir_fd=fd)
            with self.assertRaises((RNAM.TransportError, FileNotFoundError)):
                RNAM.read_snapshot(fd, result)
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_cleanup_stop_failure_query_timeout_and_survivor_fail_closed(self) -> None:
        successful_stop = subprocess.CompletedProcess(["systemctl"], 0, "", "")
        expected = {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"}
        with mock.patch.object(RNAM, "systemctl", return_value=successful_stop), mock.patch.object(RNAM, "unit_state", return_value=expected), mock.patch.object(RNAM, "proc_starttime", return_value=77):
            with self.assertRaises(RNAM.TransportError) as survivor:
                RNAM.stop_unit_checked("ogc-rnam-freeze-target-20260824T000000Z-000001.service", 123, 77, None)
            self.assertEqual(survivor.exception.code, "cleanup-survivor")
        failed_stop = subprocess.CompletedProcess(["systemctl"], 1, "", "stop failed")
        with mock.patch.object(RNAM, "systemctl", return_value=failed_stop):
            with self.assertRaises(RNAM.TransportError) as stop_error:
                RNAM.stop_unit_checked("ogc-rnam-freeze-target-20260824T000000Z-000001.service", 0, 0, None)
            self.assertEqual(stop_error.exception.code, "cleanup-stop")
        with mock.patch.object(RNAM, "systemctl", return_value=successful_stop), mock.patch.object(RNAM, "unit_state", side_effect=RNAM.fail("unit-query", "transient query")):
            with self.assertRaises(RNAM.TransportError) as query_error:
                RNAM.stop_unit_checked("ogc-rnam-freeze-target-20260824T000000Z-000001.service", 0, 0, None)
            self.assertEqual(query_error.exception.code, "unit-query")
        with mock.patch.object(RNAM, "systemctl", return_value=successful_stop), mock.patch.object(RNAM, "unit_state", return_value={"LoadState": "loaded", "ActiveState": "active", "SubState": "running"}), mock.patch.object(RNAM.time, "monotonic", side_effect=[0, 9]):
            with self.assertRaises(RNAM.TransportError) as timeout_error:
                RNAM.stop_unit_checked("ogc-rnam-freeze-target-20260824T000000Z-000001.service", 0, 0, None)
            self.assertEqual(timeout_error.exception.code, "cleanup-timeout")
        with mock.patch.object(RNAM.subprocess, "run", side_effect=subprocess.TimeoutExpired(["systemd-run"], 1)):
            with self.assertRaises(RNAM.TransportError) as run_timeout:
                RNAM.systemd_run("ogc-rnam-freeze-reader-20260824T000000Z-000002.service", ["true"], wait=True, env={})
            self.assertEqual(run_timeout.exception.code, "systemd-run")

    def test_unit_allowlist_and_no_unit_freezer_mutations(self) -> None:
        target = "ogc-rnam-freeze-target-20260824T000000Z-000001.service"
        reader = "ogc-rnam-freeze-reader-20260824T000000Z-000002.service"
        self.assertTrue(RNAM.unit_ok(target, RNAM.TARGET_RE))
        self.assertTrue(RNAM.unit_ok(reader, RNAM.READER_RE))
        self.assertEqual(RNAM.expected_cgroup_path(target).split("/")[-1], target)
        with self.assertRaises(RNAM.TransportError):
            RNAM.expected_cgroup_path("ogc-large-ref-merge-20260824T000000Z-1-2.service")
        source = (ROOT / "tools" / "rnam_freeze_snapshot.py").read_text(encoding="utf-8")
        self.assertNotIn('systemctl("freeze"', source)
        self.assertNotIn('systemctl("thaw"', source)

    def test_operation_bound_results_and_recovery_reject_foreign_artifacts(self) -> None:
        target = "ogc-rnam-freeze-target-20260824T000000Z-000001.service"
        reader = "ogc-rnam-freeze-reader-20260824T000000Z-000002.service"
        target_cgroup = {"path": RNAM.expected_cgroup_path(target), "device": 30, "inode": 40, "members": [1234]}
        expected = {"scenario": "success", "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": target_cgroup}
        success = {"schema": 1, "event": "ogc-rnam-freeze-snapshot", "scenario": "success", "status": 0, "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": dict(target_cgroup, state_frozen={"freeze": 1, "frozen": 1, "populated": 1}), "read_length": len(RNAM.SENTINEL), "read_sha256": RNAM.SENTINEL_SHA256, "snapshot": {"name": RNAM.SNAPSHOT_NAME, "device": 54, "inode": 99, "size": len(RNAM.SENTINEL)}, "thaw": {"freeze": 0, "frozen": 0, "populated": 1}}
        temporary, root, fd = self.owned_dir()
        try:
            RNAM.write_exclusive(fd, RNAM.RESULT_NAME, (json.dumps(success, separators=(",", ":")) + "\n").encode("ascii"))
            self.assertEqual(RNAM.strict_result(fd, expected)["target_pid"], 1234)
            foreign = dict(success, target_unit="ogc-rnam-freeze-target-20260824T000000Z-000003.service")
            (root / RNAM.RESULT_NAME).unlink()
            RNAM.write_exclusive(fd, RNAM.RESULT_NAME, (json.dumps(foreign, separators=(",", ":")) + "\n").encode("ascii"))
            with self.assertRaises(RNAM.TransportError):
                RNAM.strict_result(fd, expected)
            recovery = {"schema": 1, "event": "ogc-rnam-freeze-recovery", "scenario": "success", "status": 0, "action": "already-thawed", "nonce": "nonce", "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": target_cgroup, "work_device": os.fstat(fd).st_dev, "work_inode": os.fstat(fd).st_ino, "lease_device": 54, "lease_inode": 77, "lease_size": 2, "lease_sha256": "0" * 64, "lease_retained": True, "after": {"freeze": 0, "frozen": 0, "populated": 1}}
            (root / RNAM.RESULT_NAME).unlink()
            RNAM.write_exclusive(fd, RNAM.RECOVERY_NAME, (json.dumps(recovery, separators=(",", ":")) + "\n").encode("ascii"))
            with self.assertRaises(RNAM.TransportError):
                RNAM.validate_recovery_artifact(fd, 0, dict(expected, nonce="wrong", lease_device=54, lease_inode=77))
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_harness_report_rejects_forged_nested_result_snapshot_and_recovery(self) -> None:
        target = "ogc-rnam-freeze-target-20260824T000000Z-000001.service"
        reader = "ogc-rnam-freeze-reader-20260824T000000Z-000002.service"
        cgroup = {"path": RNAM.expected_cgroup_path(target), "device": 30, "inode": 40, "members": [1234]}
        expected = {"scenario": "success", "nonce": "nonce", "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": cgroup, "work_device": 54, "work_inode": 90}
        helper = {"schema": 1, "event": "ogc-rnam-freeze-snapshot", "scenario": "success", "status": 0, "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": dict(cgroup, state_frozen={"freeze": 1, "frozen": 1, "populated": 1}), "read_length": len(RNAM.SENTINEL), "read_sha256": RNAM.SENTINEL_SHA256, "snapshot": {"name": RNAM.SNAPSHOT_NAME, "device": 54, "inode": 99, "size": len(RNAM.SENTINEL)}, "thaw": {"freeze": 0, "frozen": 0, "populated": 1}}
        recovery = {"schema": 1, "event": "ogc-rnam-freeze-recovery", "scenario": "success", "status": 0, "action": "already-thawed", "nonce": "nonce", "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": cgroup, "work_device": 54, "work_inode": 90, "lease_device": 54, "lease_inode": 91, "lease_size": 1226, "lease_sha256": "a" * 64, "lease_retained": True, "after": {"freeze": 0, "frozen": 0, "populated": 1}}
        cleanup = [{"unit": reader, "pid": 0, "starttime": 0, "pid_absent": True, "members": [], "state": {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"}}, {"unit": target, "pid": 1234, "starttime": 5678, "pid_absent": True, "members": [], "state": {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"}}]
        report = {"schema": 1, "event": "ogc-rnam-freeze-harness", "scenario": "success", "status": 0, "target_unit": target, "reader_unit": reader, "target_pid": 1234, "target_starttime": 5678, "target_cgroup": cgroup, "work_device": 54, "work_inode": 90, "result": helper, "helper": helper, "recovery": recovery, "snapshot": {"device": 54, "inode": 99, "size": len(RNAM.SENTINEL), "sha256": RNAM.SENTINEL_SHA256}, "manager_recovery": None, "prefrozen_preserved": None, "cleanup": cleanup, "cleanup_errors": []}
        self.assertIs(RNAM.validate_harness_report(report, expected), report)
        for key, forged in (("helper", dict(helper, target_pid=4321)), ("snapshot", dict(report["snapshot"], inode=100)), ("recovery", dict(recovery, nonce="foreign"))):
            mutated = dict(report)
            mutated[key] = forged
            if key == "helper":
                mutated["result"] = forged
            with self.assertRaises(RNAM.TransportError, msg=key):
                RNAM.validate_harness_report(mutated, expected)

    def test_unit_cgroup_path_and_identity_substitution_fail_closed(self) -> None:
        target = "ogc-rnam-freeze-target-20260824T000000Z-000001.service"
        expected_path = RNAM.expected_cgroup_path(target)
        with mock.patch.object(RNAM, "show", return_value=expected_path + ".foreign"):
            with self.assertRaises(RNAM.TransportError) as path_error:
                RNAM.validate_unit_cgroup(target, expected_path, 30, 40)
        self.assertEqual(path_error.exception.code, "cgroup-substitution")
        with mock.patch.object(RNAM, "show", return_value=expected_path), mock.patch.object(RNAM, "cgroup_open", return_value=11), mock.patch.object(RNAM, "cgroup_identity", return_value=(31, 40)), mock.patch.object(RNAM.os, "close"):
            with self.assertRaises(RNAM.TransportError) as identity_error:
                RNAM.validate_unit_cgroup(target, expected_path, 30, 40)
        self.assertEqual(identity_error.exception.code, "cgroup-substitution")

    def test_target_revalidate_rejects_pid_outside_frozen_membership(self) -> None:
        lease = {"target_device": 30, "target_inode": 40, "target_pid": 1234, "target_starttime": 5678, "target_uid": os.getuid(), "target_executable": "/bin/fixture", "target_executable_sha256": "a" * 64, "fixture_script": "/tmp/fixture.py", "fixture_sha256": "b" * 64}
        with mock.patch.object(RNAM, "cgroup_identity", return_value=(30, 40)), mock.patch.object(RNAM, "proc_starttime", return_value=5678), mock.patch.object(RNAM, "proc_uid", return_value=os.getuid()), mock.patch.object(RNAM, "proc_exe", return_value=pathlib.Path("/bin/fixture")), mock.patch.object(RNAM, "sha256_file", side_effect=["a" * 64, "b" * 64]), mock.patch.object(RNAM, "cgroup_state", return_value={"freeze": 1, "frozen": 1, "populated": 1}), mock.patch.object(RNAM, "cgroup_members", return_value=[4321]):
            with self.assertRaises(RNAM.TransportError) as membership_error:
                RNAM.target_revalidate(11, lease, True)
        self.assertEqual(membership_error.exception.code, "target-state")

    def _recovery_state_case(self, states: list[dict[str, int]], *, expect_write: bool, expected_code: str) -> None:
        target = "ogc-rnam-freeze-target-20260824T000000Z-000001.service"
        reader = "ogc-rnam-freeze-reader-20260824T000000Z-000002.service"
        target_path = RNAM.expected_cgroup_path(target)
        reader_path = RNAM.expected_cgroup_path(reader)
        lease = {"target_unit": target, "reader_unit": reader, "target_cgroup": target_path, "nonce": "nonce", "target_device": 30, "target_inode": 40, "target_pid": 1234, "target_starttime": 5678, "target_uid": os.getuid(), "target_executable": "/bin/fixture", "target_executable_sha256": "a" * 64, "fixture_script": "/tmp/fixture.py", "fixture_sha256": "b" * 64, "reader_cgroup": reader_path, "reader_device": 50, "reader_inode": 60}
        info = SimpleNamespace(st_dev=54, st_ino=90, st_size=1226)
        values = {"OGC_RNAM_TARGET_UNIT": target, "OGC_RNAM_READER_UNIT": reader, "OGC_RNAM_SCENARIO": "forced-termination", "OGC_RNAM_NONCE": "nonce", "OGC_RNAM_TARGET_PID": "1234", "OGC_RNAM_TARGET_STARTTIME": "5678", "OGC_RNAM_WORK_DIR": "/tmp", "OGC_RNAM_WORK_DEVICE": "54", "OGC_RNAM_WORK_INODE": "80", "OGC_RNAM_TARGET_CGROUP": target_path, "OGC_RNAM_TARGET_DEVICE": "30", "OGC_RNAM_TARGET_INODE": "40"}
        entry_results = iter([False, True, False])
        identities = iter([(30, 40), (50, 60)])
        with mock.patch.dict(os.environ, values, clear=False), mock.patch.object(RNAM, "open_attested_dir", return_value=10), mock.patch.object(RNAM, "entry_exists", side_effect=lambda _fd, _name: next(entry_results)), mock.patch.object(RNAM, "read_private_json_attested", return_value=(lease, info, b"lease\n")), mock.patch.object(RNAM, "validate_lease"), mock.patch.object(RNAM, "show", side_effect=lambda unit, _prop: target_path if unit == target else reader_path), mock.patch.object(RNAM, "cgroup_open", side_effect=[11, 12]), mock.patch.object(RNAM, "cgroup_identity", side_effect=lambda _fd: next(identities)), mock.patch.object(RNAM, "proc_starttime", return_value=5678), mock.patch.object(RNAM, "proc_uid", return_value=os.getuid()), mock.patch.object(RNAM, "cgroup_members", return_value=[1234]), mock.patch.object(RNAM, "proc_exe", return_value=pathlib.Path("/bin/fixture")), mock.patch.object(RNAM, "sha256_file", side_effect=["a" * 64, "b" * 64]), mock.patch.object(RNAM, "cgroup_state", side_effect=states), mock.patch.object(RNAM, "cgroup_write") as freezer_write, mock.patch.object(RNAM, "write_exclusive") as write_artifact, mock.patch.object(RNAM.os, "close"):
            self.assertEqual(RNAM.recovery_main_from_env(), 1)
        self.assertEqual(freezer_write.called, expect_write)
        self.assertTrue(write_artifact.called)
        refusal = write_artifact.call_args.args[2]
        self.assertIn(expected_code.encode("ascii"), refusal)

    def test_recovery_rejects_target_fd_identity_substitution(self) -> None:
        target = "ogc-rnam-freeze-target-20260824T000000Z-000001.service"
        reader = "ogc-rnam-freeze-reader-20260824T000000Z-000002.service"
        target_path = RNAM.expected_cgroup_path(target)
        lease = {"target_unit": target, "reader_unit": reader, "target_cgroup": target_path, "reader_cgroup": RNAM.expected_cgroup_path(reader), "nonce": "nonce", "target_pid": 1234, "target_starttime": 5678}
        info = SimpleNamespace(st_dev=54, st_ino=90, st_size=1226)
        values = {"OGC_RNAM_TARGET_UNIT": target, "OGC_RNAM_READER_UNIT": reader, "OGC_RNAM_SCENARIO": "forced-termination", "OGC_RNAM_NONCE": "nonce", "OGC_RNAM_TARGET_PID": "1234", "OGC_RNAM_TARGET_STARTTIME": "5678", "OGC_RNAM_WORK_DIR": "/tmp", "OGC_RNAM_WORK_DEVICE": "54", "OGC_RNAM_WORK_INODE": "80", "OGC_RNAM_TARGET_CGROUP": target_path, "OGC_RNAM_TARGET_DEVICE": "30", "OGC_RNAM_TARGET_INODE": "40"}
        with mock.patch.dict(os.environ, values, clear=False), mock.patch.object(RNAM, "open_attested_dir", return_value=10), mock.patch.object(RNAM, "entry_exists", side_effect=[False, True, False]), mock.patch.object(RNAM, "read_private_json_attested", return_value=(lease, info, b"lease\n")), mock.patch.object(RNAM, "validate_lease"), mock.patch.object(RNAM, "show", return_value=target_path), mock.patch.object(RNAM, "cgroup_open", return_value=11), mock.patch.object(RNAM, "cgroup_identity", return_value=(31, 40)), mock.patch.object(RNAM, "write_exclusive") as write_artifact, mock.patch.object(RNAM.os, "close"):
            self.assertEqual(RNAM.recovery_main_from_env(), 1)
        self.assertTrue(write_artifact.called)
        self.assertIn(b"cgroup-substitution", write_artifact.call_args.args[2])

    def test_recovery_rejects_pre_and_post_thaw_state_failures(self) -> None:
        self._recovery_state_case([{"freeze": 2, "frozen": 1, "populated": 1}], expect_write=False, expected_code="freeze-state")
        self._recovery_state_case([{"freeze": 1, "frozen": 1, "populated": 1}, {"freeze": 1, "frozen": 1, "populated": 1}], expect_write=True, expected_code="thaw-failed")

    def test_recovery_without_lease_refuses_and_does_not_mutate(self) -> None:
        temporary, root, fd = self.owned_dir()
        try:
            info = os.fstat(fd)
            values = {
                "OGC_RNAM_TARGET_UNIT": "ogc-rnam-freeze-target-20260824T000000Z-000001.service",
                "OGC_RNAM_READER_UNIT": "ogc-rnam-freeze-reader-20260824T000000Z-000002.service",
                "OGC_RNAM_WORK_DIR": str(root),
                "OGC_RNAM_WORK_DEVICE": str(info.st_dev),
                "OGC_RNAM_WORK_INODE": str(info.st_ino),
                "OGC_RNAM_TARGET_CGROUP": RNAM.expected_cgroup_path("ogc-rnam-freeze-target-20260824T000000Z-000001.service"),
                "OGC_RNAM_TARGET_DEVICE": "1",
                "OGC_RNAM_TARGET_INODE": "1",
            }
            with mock.patch.dict(os.environ, values, clear=False):
                self.assertEqual(RNAM.recovery_main_from_env(), 1)
            artifact = RNAM.validate_recovery_artifact(fd, 1)
            self.assertEqual(artifact["error"], "lease-missing")
            self.assertFalse((root / RNAM.LEASE_NAME).exists())
        finally:
            os.close(fd)
            temporary.cleanup()

    @unittest.skipUnless(shutil.which("systemd-run") and shutil.which("systemctl"), "user systemd unavailable")
    def run_harness(self, scenario: str) -> dict[str, object]:
        with tempfile.TemporaryDirectory(prefix=f"ogc-rnam-{scenario}-") as directory:
            process = subprocess.run(["bash", str(ROOT / "scripts" / "run-rnam-freeze-snapshot.sh"), scenario, directory], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=35, check=False)
            self.assertEqual(process.returncode, 0, process.stderr)
            report = json.loads(process.stdout.splitlines()[-1])
            self.assertEqual(report["status"], 0, report)
            for cleanup in report["cleanup"]:
                self.assertEqual(cleanup["state"], {"LoadState": "not-found", "ActiveState": "inactive", "SubState": "dead"})
                self.assertEqual(cleanup["members"], [])
            return report

    @unittest.skipUnless(shutil.which("systemd-run") and shutil.which("systemctl"), "user systemd unavailable")
    def test_user_systemd_success_snapshot_cleanup(self) -> None:
        report = self.run_harness("success")
        self.assertEqual(report["snapshot"]["sha256"], RNAM.SENTINEL_SHA256)
        self.assertEqual(report["recovery"]["status"], 0)

    @unittest.skipUnless(shutil.which("systemd-run") and shutil.which("systemctl"), "user systemd unavailable")
    def test_user_systemd_declared_failure_cleanup(self) -> None:
        report = self.run_harness("fail-after-freeze")
        self.assertEqual(report["helper"]["error"], "declared-failure")

    @unittest.skipUnless(shutil.which("systemd-run") and shutil.which("systemctl"), "user systemd unavailable")
    def test_user_systemd_forced_sigkill_recovery_cleanup(self) -> None:
        report = self.run_harness("forced-termination")
        self.assertEqual(report["manager_recovery"], "confirmed")
        self.assertEqual(report["recovery"]["action"], "thawed")

    @unittest.skipUnless(shutil.which("systemd-run") and shutil.which("systemctl"), "user systemd unavailable")
    def test_user_systemd_prefrozen_refusal_cleanup(self) -> None:
        report = self.run_harness("pre-frozen")
        self.assertTrue(report["prefrozen_preserved"])
        self.assertEqual(report["helper"]["error"], "pre-frozen")
        self.assertEqual(report["recovery"]["status"], 1)


if __name__ == "__main__":
    unittest.main()
