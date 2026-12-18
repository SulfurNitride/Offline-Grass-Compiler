from __future__ import annotations

import importlib.util
import hashlib
import json
import os
import pathlib
import shlex
import stat
import subprocess
import tempfile
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]
WRITER_PATH = ROOT / "tools" / "write_collision_native_outcome.py"
LIFECYCLE_PATH = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
PROCESS_LIFECYCLE_PATH = ROOT / "scripts" / "observer-process-lifecycle.sh"


def load_writer():
    spec = importlib.util.spec_from_file_location("collision_native_outcome", WRITER_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load native outcome writer")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


WRITER = load_writer()


class CollisionNativeOutcomeTests(unittest.TestCase):
    def test_allowlisted_combinations_and_impossible_records(self) -> None:
        valid = {
            "schema": 1,
            "event": "collision-loader-native-outcome",
            "stage": "terminal",
            "status": "success",
            "body_status": 0,
            "cleanup_status": 0,
            "retention_status": 0,
            "reason": "complete",
        }
        self.assertTrue(WRITER.validate_record(valid).endswith(b"\n"))
        for stage, reason in (
            ("launch", "launch-failed"),
            ("launch", "telemetry-publication-failed"),
            ("launch", "telemetry-sensitive-fd-boundary-failed"),
            ("launch", "telemetry-source-authentication-failed"),
            ("launch", "telemetry-publisher-execution-failed"),
            ("admission", "admission-failed"),
            ("admission", "staging-failed"),
            ("admission", "staged-surface-failed"),
            ("native-log", "native-log-missing"),
            ("native-log", "native-log-unreadable"),
            ("native-log", "native-log-refused"),
            ("publication", "publication-failed"),
            ("terminal", "body-failed"),
            ("terminal", "signal-terminated"),
            ("terminal", "runner-not-success"),
        ):
            record = {
                **valid,
                "stage": stage,
                "status": "failed",
                "body_status": 7 if reason != "runner-not-success" else 0,
                "reason": reason,
            }
            self.assertTrue(WRITER.validate_record(record).endswith(b"\n"))
        cleanup = {
            **valid,
            "stage": "cleanup", "status": "failed", "body_status": 7,
            "cleanup_status": 3, "retention_status": 9,
            "reason": "cleanup-failed",
        }
        retention = {
            **valid,
            "stage": "retention", "status": "failed", "body_status": 7,
            "retention_status": 9, "reason": "retention-failed",
        }
        self.assertTrue(WRITER.validate_record(cleanup).endswith(b"\n"))
        self.assertTrue(WRITER.validate_record(retention).endswith(b"\n"))
        impossible = [
            {**valid, "status": "failed"},
            {**valid, "status": "success", "body_status": 1},
            {**valid, "stage": "cleanup", "status": "failed", "body_status": 7,
             "cleanup_status": 0, "reason": "cleanup-failed"},
            {**valid, "stage": "retention", "status": "failed", "body_status": 7,
             "retention_status": 0, "reason": "retention-failed"},
            {**valid, "stage": "native-log", "status": "failed", "body_status": 7,
             "reason": "publication-failed"},
            {**valid, "stage": "terminal", "status": "failed", "body_status": 0,
             "reason": "body-failed"},
            {**valid, "stage": "terminal", "status": "failed", "body_status": 7,
             "reason": "runner-not-success"},
            {**valid, "stage": "unknown", "status": "failed", "body_status": 7,
             "reason": "body-failed"},
            {**valid, "stage": "terminal", "status": "failed", "body_status": 256,
             "reason": "body-failed"},
            {**valid, "stage": "terminal", "status": "failed", "body_status": 7,
             "reason": "private sentinel"},
        ]
        for record in impossible:
            with self.assertRaises(ValueError):
                WRITER.validate_record(record)

    def test_land_admission_reasons_publish_through_lifecycle_exit(self) -> None:
        for reason in ("staging-failed", "staged-surface-failed"):
            with self.subTest(reason=reason), tempfile.TemporaryDirectory() as temporary:
                result = self._lifecycle_harness(
                    pathlib.Path(temporary),
                    f"observer_native_outcome_set_progress admission {reason}\nexit 1",
                )
                self.assertEqual(result.returncode, 1, result.stderr)
                record = json.loads(
                    (pathlib.Path(temporary) / WRITER.ARTIFACT_NAME).read_text()
                )
                self.assertEqual(record["stage"], "admission")
                self.assertEqual(record["status"], "failed")
                self.assertEqual(record["reason"], reason)
                self.assertEqual(record["body_status"], 1)
                self.assertEqual(record["cleanup_status"], 0)
                self.assertEqual(record["retention_status"], 0)

    def test_land_post_launch_failure_reasons_publish_through_lifecycle_exit(self) -> None:
        for stage, reason in (
            ("native-log", "native-log-unreadable"),
            ("admission", "staged-surface-failed"),
            ("native-log", "native-log-refused"),
            ("publication", "publication-failed"),
        ):
            with self.subTest(stage=stage, reason=reason), tempfile.TemporaryDirectory() as temporary:
                result = self._lifecycle_harness(
                    pathlib.Path(temporary),
                    f"observer_native_outcome_set_progress {stage} {reason}\nexit 1",
                )
                self.assertEqual(result.returncode, 1, result.stderr)
                record = json.loads(
                    (pathlib.Path(temporary) / WRITER.ARTIFACT_NAME).read_text()
                )
                self.assertEqual(record["stage"], stage)
                self.assertEqual(record["reason"], reason)
                self.assertEqual(record["body_status"], 1)

    def test_descriptor_bound_exclusive_owner_only_publication_and_attestation(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            sentinel = "private-native-log-sentinel"
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                payload = WRITER.write_record(
                    directory_fd, info.st_dev, info.st_ino, "terminal", "failed",
                    7, 0, 0, "body-failed",
                )
                artifact = directory / WRITER.ARTIFACT_NAME
                self.assertEqual(stat.S_IMODE(artifact.stat().st_mode), 0o600)
                self.assertNotIn(sentinel, payload.decode("ascii"))
                self.assertEqual(WRITER.attest_record(directory_fd, info.st_dev, info.st_ino), payload)
                with self.assertRaises(ValueError):
                    WRITER.write_record(
                        directory_fd, info.st_dev, info.st_ino, "terminal", "success",
                        0, 0, 0, "complete",
                    )
                artifact.unlink()
                outside = directory / "outside"
                outside.write_text(sentinel, encoding="ascii")
                artifact.symlink_to(outside)
                with self.assertRaises((ValueError, OSError)):
                    WRITER.write_record(
                        directory_fd, info.st_dev, info.st_ino, "terminal", "success",
                        0, 0, 0, "complete",
                    )
                self.assertEqual(outside.read_text(encoding="ascii"), sentinel)
            finally:
                os.close(directory_fd)

    def test_attestation_rejects_malformed_and_oversized_bytes(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                artifact = directory / WRITER.ARTIFACT_NAME
                artifact.write_bytes(b'{"schema":1}\n')
                artifact.chmod(0o600)
                with self.assertRaises(ValueError):
                    WRITER.attest_record(directory_fd, info.st_dev, info.st_ino)
                artifact.unlink()
                artifact.write_bytes(b"x" * (WRITER.MAX_ARTIFACT_BYTES + 1))
                artifact.chmod(0o600)
                with self.assertRaises(ValueError):
                    WRITER.attest_record(directory_fd, info.st_dev, info.st_ino)
            finally:
                os.close(directory_fd)

    def test_attestation_rejects_same_inode_truncation_and_namespace_replacement(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                WRITER.write_record(
                    directory_fd, info.st_dev, info.st_ino, "terminal", "success",
                    0, 0, 0, "complete",
                )
                artifact = directory / WRITER.ARTIFACT_NAME
                original_read = WRITER.os.read
                truncated = False

                def truncate_after_read(fd: int, size: int) -> bytes:
                    nonlocal truncated
                    data = original_read(fd, size)
                    if data and not truncated:
                        truncated = True
                        mutator_fd = os.open(f"/proc/self/fd/{fd}", os.O_WRONLY)
                        try:
                            os.ftruncate(mutator_fd, 0)
                        finally:
                            os.close(mutator_fd)
                    return data

                with mock.patch.object(WRITER.os, "read", side_effect=truncate_after_read):
                    with self.assertRaises(ValueError) as refusal:
                        WRITER.attest_record(directory_fd, info.st_dev, info.st_ino)
                self.assertIn("changed", str(refusal.exception))

                artifact.unlink()
                WRITER.write_record(
                    directory_fd, info.st_dev, info.st_ino, "terminal", "success",
                    0, 0, 0, "complete",
                )
                outside = directory / "outside"
                outside.write_text("namespace-sentinel", encoding="ascii")
                original_read = WRITER.os.read
                swapped = False

                def swap_after_read(fd: int, size: int) -> bytes:
                    nonlocal swapped
                    data = original_read(fd, size)
                    if data and not swapped:
                        swapped = True
                        artifact.unlink()
                        artifact.symlink_to(outside)
                    return data

                with mock.patch.object(WRITER.os, "read", side_effect=swap_after_read):
                    with self.assertRaises(ValueError) as refusal:
                        WRITER.attest_record(directory_fd, info.st_dev, info.st_ino)
                self.assertIn("entry changed", str(refusal.exception))
                self.assertEqual(outside.read_text(encoding="ascii"), "namespace-sentinel")
                artifact.unlink()
                artifact.write_bytes(b"bad")
                artifact.chmod(0o600)
                with self.assertRaises(ValueError):
                    WRITER.attest_record(directory_fd, info.st_dev, info.st_ino)
            finally:
                os.close(directory_fd)

    def test_write_readback_rejects_same_inode_mutation(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                original_write = WRITER.os.write
                mutated = False

                def mutate_after_write(fd: int, data: bytes) -> int:
                    nonlocal mutated
                    count = original_write(fd, data)
                    if count and not mutated:
                        mutated = True
                        mutator_fd = os.open(f"/proc/self/fd/{fd}", os.O_WRONLY)
                        try:
                            os.ftruncate(mutator_fd, 0)
                        finally:
                            os.close(mutator_fd)
                    return count

                with mock.patch.object(WRITER.os, "write", side_effect=mutate_after_write):
                    with self.assertRaises(ValueError) as refusal:
                        WRITER.write_record(
                            directory_fd, info.st_dev, info.st_ino, "terminal", "success",
                            0, 0, 0, "complete",
                        )
                self.assertIn("readback", str(refusal.exception) + " readback")
            finally:
                os.close(directory_fd)

    def _lifecycle_harness(self, directory: pathlib.Path, body: str) -> subprocess.CompletedProcess[str]:
        command = f"""\
set -euo pipefail
source {shlex.quote(str(PROCESS_LIFECYCLE_PATH))}
source {shlex.quote(str(LIFECYCLE_PATH))}
capture_directory={shlex.quote(str(directory))}
cleanup_evidence_writer={shlex.quote(str(ROOT / 'tools' / 'write_observer_cleanup_failure.py'))}
native_outcome_writer={shlex.quote(str(WRITER_PATH))}
native_outcome_writer_sha256={hashlib.sha256(WRITER_PATH.read_bytes()).hexdigest()}
exec {{capture_directory_fd}}<"${{capture_directory}}"
capture_directory_device="$(stat -Lc '%d' /proc/self/fd/${{capture_directory_fd}})"
capture_directory_inode="$(stat -Lc '%i' /proc/self/fd/${{capture_directory_fd}})"
OBSERVER_NATIVE_OUTCOME_ENABLED=1
runner_final_success=0
cleanup() {{
    OBSERVER_CLEANUP_STAGE=cleanup-prefix-scan
    OBSERVER_CLEANUP_REASON=scan-failed
    return "${{OBSERVER_TEST_CLEANUP_STATUS:-0}}"
}}
observer_finalize_runtime_root_retained() {{ return "${{OBSERVER_TEST_RETENTION_STATUS:-0}}"; }}
{body}
"""
        return subprocess.run(["bash", "-c", command], capture_output=True, text=True)

    def test_body_failure_cleanup_success_is_durable_and_numeric_status_is_preserved(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            result = self._lifecycle_harness(pathlib.Path(temporary), "exit 7")
            self.assertEqual(result.returncode, 7, result.stderr)
            record = json.loads((pathlib.Path(temporary) / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "terminal")
            self.assertEqual(record["reason"], "body-failed")
            self.assertEqual(record["body_status"], 7)
            self.assertEqual(record["cleanup_status"], 0)
            self.assertEqual(record["retention_status"], 0)

    def test_cleanup_failure_records_cleanup_and_retention_statuses(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            result = self._lifecycle_harness(
                pathlib.Path(temporary),
                "OBSERVER_TEST_CLEANUP_STATUS=3\nOBSERVER_TEST_RETENTION_STATUS=9\nexit 7",
            )
            self.assertEqual(result.returncode, 7, result.stderr)
            directory = pathlib.Path(temporary)
            record = json.loads((directory / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "cleanup")
            self.assertEqual(record["reason"], "cleanup-failed")
            self.assertEqual(record["cleanup_status"], 3)
            self.assertEqual(record["retention_status"], 9)
            marker = json.loads((directory / "CleanupFailure.json").read_text())
            self.assertEqual(marker["cleanup_status"], 3)
            self.assertEqual(marker["retain_status"], 9)

    def test_retention_failure_and_writer_failure_cannot_fabricate_success(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            result = self._lifecycle_harness(
                directory,
                "OBSERVER_TEST_RETENTION_STATUS=9\nexit 1",
            )
            self.assertEqual(result.returncode, 1, result.stderr)
            record = json.loads((directory / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "retention")
            self.assertEqual(record["reason"], "retention-failed")
            preexisting = directory / "preexisting"
            preexisting.mkdir()
            (preexisting / WRITER.ARTIFACT_NAME).write_text("existing\n", encoding="ascii")
            result = self._lifecycle_harness(
                preexisting,
                "runner_final_success=1\nexit 0",
            )
            self.assertEqual(result.returncode, 125)
            self.assertEqual((preexisting / WRITER.ARTIFACT_NAME).read_text(), "existing\n")

    def test_authenticated_native_publisher_failure_cannot_fabricate_success(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            result = self._lifecycle_harness(
                directory,
                "native_outcome_writer_sha256='0'$(printf '%063d' 0)\n"
                "runner_final_success=1\nexit 0",
            )
            self.assertEqual(result.returncode, 125, result.stderr)
            self.assertFalse((directory / WRITER.ARTIFACT_NAME).exists())

    def test_signal_statuses_publish_and_propagate(self) -> None:
        for signal_status in (130, 143):
            with self.subTest(signal_status=signal_status), tempfile.TemporaryDirectory() as temporary:
                result = self._lifecycle_harness(
                    pathlib.Path(temporary), f"observer_handle_signal {signal_status}",
                )
                self.assertEqual(result.returncode, signal_status, result.stderr)
                record = json.loads(
                    (pathlib.Path(temporary) / WRITER.ARTIFACT_NAME).read_text()
                )
                self.assertEqual(record["reason"], "signal-terminated")
                self.assertEqual(record["body_status"], signal_status)

    def test_signal_telemetry_failure_overrides_signal_status(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            (directory / WRITER.ARTIFACT_NAME).write_text("existing\n", encoding="ascii")
            result = self._lifecycle_harness(
                directory, "observer_handle_signal 130",
            )
            self.assertEqual(result.returncode, 125, result.stderr)
            self.assertEqual((directory / WRITER.ARTIFACT_NAME).read_text(), "existing\n")

    def test_staging_only_signal_during_finalizer_never_reaches_launch_or_success(self) -> None:
        """A signal in the cleanup half of staging-only remains a failed run.

        The cleanup callback is the deterministic injection point: it sends
        the signal on its first invocation, before the staging-only finalizer
        can disable native outcome publication or set runner_final_success.
        The callback is test-local and does not add a production hook.
        """
        for signal_name, signal_status in (("INT", 130), ("TERM", 143)):
            with self.subTest(signal_name=signal_name), tempfile.TemporaryDirectory() as temporary:
                directory = pathlib.Path(temporary)
                launch_marker = directory / "launch-sentinel-ran"
                launch_probe = directory / "launch-sentinel.sh"
                cleanup_marker = directory / "signal-cleanup-ran"
                launch_probe.write_text(
                    f"#!/bin/sh\nprintf '%s\\n' launched > {shlex.quote(str(launch_marker))}\n",
                    encoding="ascii",
                )
                launch_probe.chmod(0o700)
                body = f"""
OBSERVER_PRELAUNCH_SETUP_FINALIZED=1
OBSERVER_PRELAUNCH_SETUP_STATUS=0
OBSERVER_PRELAUNCH_SETUP_RESULT_STATUS=success
signal_sent=0
observer_runner_cleanup() {{
    printf '%s\\n' cleanup >> {shlex.quote(str(cleanup_marker))}
    if [[ "${{signal_sent}}" == 0 ]]; then
        signal_sent=1
        kill -{signal_name} "$$"
    fi
    return 0
}}
cleanup() {{
    printf '%s\\n' cleanup >> {shlex.quote(str(cleanup_marker))}
    return 0
}}
observer_finalize_runtime_root_retained() {{ return 0; }}
observer_complete_collision_staging_only
{shlex.quote(str(launch_probe))}
"""
                result = self._lifecycle_harness(directory, body)
                self.assertEqual(result.returncode, signal_status, result.stderr)
                self.assertNotIn("Collision loader prelaunch staging completed.", result.stdout)
                self.assertFalse(launch_marker.exists())
                self.assertEqual(cleanup_marker.read_text(encoding="ascii"), "cleanup\ncleanup\n")
                # The staging-only finalizer disables native telemetry before
                # cleanup.  A signal in that window therefore publishes no
                # NativeRunOutcome at all; in particular it cannot fabricate
                # a terminal success record.  The ordinary signal path's
                # failed outcome is covered by test_signal_statuses_* above.
                self.assertFalse((directory / WRITER.ARTIFACT_NAME).exists())


if __name__ == "__main__":
    unittest.main()
