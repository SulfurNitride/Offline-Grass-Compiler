from __future__ import annotations

import importlib.util
import json
import os
import pathlib
import shlex
import subprocess
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
EVIDENCE_TOOL = ROOT / "tools" / "write_observer_cleanup_failure.py"


def load_tool(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load cleanup evidence tool")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


EVIDENCE = load_tool(EVIDENCE_TOOL, "cleanup_evidence")


class CleanupEvidenceTests(unittest.TestCase):
    def _lifecycle(self) -> pathlib.Path:
        return ROOT / "scripts" / "observer-process-lifecycle.sh"

    def _retention_command(
        self,
        root: pathlib.Path,
        *,
        device: str | None = None,
        inode: str | None = None,
        scanner: str = "empty",
        repeat: bool = False,
    ) -> str:
        data = root / "compatdata"
        prefix = data / "pfx"
        scanner_body = "OBSERVER_PREFIX_IDENTITIES=(); return 0"
        if scanner == "ambiguous":
            scanner_body = 'OBSERVER_PREFIX_IDENTITIES=("ambiguous"); return 0'
        stat_device = device or "$(stat -Lc '%d' -- /proc/self/fd/${runtime_directory_fd})"
        stat_inode = inode or "$(stat -Lc '%i' -- /proc/self/fd/${runtime_directory_fd})"
        calls = [
            "set -euo pipefail",
            f"source {shlex.quote(str(self._lifecycle()))}",
            f"runtime_root={shlex.quote(str(root))}",
            f"prefix_root={shlex.quote(str(data))}",
            f"prefix_pfx={shlex.quote(str(prefix))}",
            "OBSERVER_RUNNER_CLEANUP_DONE=1",
            "OBSERVER_RUNNER_CLEANUP_STATUS=0",
            "exec {runtime_directory_fd}<\"${runtime_root}\"",
            "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}",
            f"OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE={stat_device}",
            f"OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE={stat_inode}",
            "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE",
            f"observer_prefix_scan() {{ {scanner_body}; }}",
            "observer_finalize_runtime_root_retained",
        ]
        if repeat:
            calls.append("observer_finalize_runtime_root_retained")
        return "\n".join(calls)

    def test_source_has_retain_boundary_and_no_deletion_helper(self) -> None:
        lifecycle = self._lifecycle().read_text(encoding="utf-8")
        large_runner = (ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh").read_text(
            encoding="utf-8"
        )
        collision_runner = (ROOT / "scripts" / "run-oracle-collision-isolated.sh").read_text(
            encoding="utf-8"
        )
        collision_lifecycle = (
            ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
        ).read_text(encoding="utf-8")
        self.assertIn("observer_finalize_runtime_root_retained", lifecycle)
        self.assertIn("observer_runtime_root_text_is_safe", lifecycle)
        self.assertIn('"${root}" != "${canonical_root}"', lifecycle)
        self.assertNotIn("observer_remove_runtime_root_after_cleanup", lifecycle)
        self.assertNotIn("observer_cleanup_runtime_root_tool", lifecycle)
        self.assertNotIn("OBSERVER_RUNTIME_ROOT_REMOVER", lifecycle)
        self.assertNotIn("/usr/bin/python3", lifecycle)
        self.assertNotIn("cmake -E remove_directory", large_runner)
        self.assertNotIn("observer_remove_runtime_root_after_cleanup", large_runner)
        self.assertNotIn("observer_remove_runtime_root_after_cleanup", collision_runner)
        self.assertNotIn("remove_observer_runtime_root.py", large_runner + collision_runner)
        self.assertIn("write_observer_cleanup_failure.py", collision_runner)
        self.assertIn("collision-loader-cleanup-failure", collision_lifecycle)
        self.assertIn("cleanup failure stage=", collision_lifecycle)
        self.assertIn("observer_scope_bootstrap", collision_runner)
        self.assertIn("observer_enable_cgroup_scope", collision_runner)

    def test_success_retains_nested_content_and_reports_identity(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary) / "runtime"
            nested = root / "compatdata" / "pfx" / "nested"
            nested.mkdir(parents=True)
            (nested / "owned.txt").write_text("keep", encoding="ascii")
            command = self._retention_command(root)
            result = subprocess.run(
                ["bash", "-c", command], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
            self.assertIn(f"runtime-root-retained path={root}", result.stdout)
            self.assertTrue(root.is_dir())
            self.assertEqual((nested / "owned.txt").read_text(encoding="ascii"), "keep")

    def test_success_is_idempotent_and_does_not_mutate_symlink_sentinel(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary) / "runtime"
            root.mkdir()
            outside = pathlib.Path(temporary) / "outside"
            outside.write_text("sentinel", encoding="ascii")
            (root / "outside-link").symlink_to(outside)
            result = subprocess.run(
                ["bash", "-c", self._retention_command(root, repeat=True)],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
            self.assertTrue(root.is_dir())
            self.assertEqual(outside.read_text(encoding="ascii"), "sentinel")

    def test_retained_root_path_allowlist_rejects_control_and_oversize(self) -> None:
        lifecycle = self._lifecycle()
        safe = subprocess.run(
            ["bash", "-c", f"source {shlex.quote(str(lifecycle))}; observer_runtime_root_text_is_safe \"$1\"", "bash", "/tmp/ogc-safe root"],
            capture_output=True,
            text=True,
        )
        self.assertEqual(safe.returncode, 0, safe.stderr)
        control = subprocess.run(
            ["bash", "-c", f"source {shlex.quote(str(lifecycle))}; observer_runtime_root_text_is_safe \"$1\"", "bash", "/tmp/ogc\tbad"],
            capture_output=True,
            text=True,
        )
        self.assertNotEqual(control.returncode, 0)
        oversized = "/tmp/" + ("x" * 4093)
        too_long = subprocess.run(
            ["bash", "-c", f"source {shlex.quote(str(lifecycle))}; observer_runtime_root_text_is_safe \"$1\"", "bash", oversized],
            capture_output=True,
            text=True,
        )
        self.assertNotEqual(too_long.returncode, 0)

    def test_finalizer_clears_prior_success_on_intermediate_alias_retry(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            base = pathlib.Path(temporary)
            physical = base / "a" / "runtime"
            physical.mkdir(parents=True)
            alias = base / "a" / ".." / "a" / "runtime"
            command = self._retention_command(physical)
            command += "\n"
            command += f"runtime_root={shlex.quote(str(alias))}\n"
            command += "if observer_finalize_runtime_root_retained; then exit 2; fi\n"
            command += "[[ -z ${OBSERVER_RUNTIME_ROOT_RETAINED:-} ]]\n"
            result = subprocess.run(
                ["bash", "-c", command], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)

    def test_identity_mismatch_fails_closed_and_retains_root(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary) / "runtime"
            root.mkdir()
            result = subprocess.run(
                ["bash", "-c", self._retention_command(root, device="999999")],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(root.is_dir())

    def test_zero_process_proof_is_required(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary) / "runtime"
            root.mkdir()
            result = subprocess.run(
                ["bash", "-c", self._retention_command(root, scanner="ambiguous")],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(root.is_dir())

    def test_missing_root_and_missing_cleanup_are_refused(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary) / "runtime"
            root.mkdir()
            command = self._retention_command(root).replace(
                "OBSERVER_RUNNER_CLEANUP_DONE=1", "OBSERVER_RUNNER_CLEANUP_DONE=0"
            )
            result = subprocess.run(["bash", "-c", command], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(root.is_dir())

    def test_path_substitution_is_refused_without_touching_replacement(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            base = pathlib.Path(temporary)
            root = base / "runtime"
            replacement = base / "replacement"
            root.mkdir()
            replacement.mkdir()
            root.rename(base / "old-runtime")
            root.symlink_to(replacement, target_is_directory=True)
            command = "\n".join([
                    "set -euo pipefail",
                    f"source {shlex.quote(str(self._lifecycle()))}",
                    f"runtime_root={shlex.quote(str(root))}",
                    f"prefix_root={shlex.quote(str(base))}",
                    f"prefix_pfx={shlex.quote(str(replacement))}",
                    f"replacement={shlex.quote(str(replacement))}",
                    "OBSERVER_RUNNER_CLEANUP_DONE=1",
                    "OBSERVER_RUNNER_CLEANUP_STATUS=0",
                    f"exec {{runtime_directory_fd}}<{shlex.quote(str(base / 'old-runtime'))}",
                    "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}",
                    "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=$(stat -Lc '%d' /proc/self/fd/${OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD})",
                    "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=$(stat -Lc '%i' /proc/self/fd/${OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD})",
                    "OBSERVER_PREFIX_IDENTITIES=()",
                    "observer_prefix_scan() { OBSERVER_PREFIX_IDENTITIES=(); return 0; }",
                    "if observer_finalize_runtime_root_retained; then exit 2; fi",
                    "[[ -L ${runtime_root} && -d ${replacement} ]]",
                ])
            result = subprocess.run(["bash", "-c", command], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr + result.stdout)

    def test_marker_is_deterministic_and_descriptor_bound(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                payload = EVIDENCE.write_marker(
                    directory_fd, info.st_dev, info.st_ino,
                    "runtime-retain-precondition", "identity-failed", 1, 1, True,
                )
            finally:
                os.close(directory_fd)
            record = json.loads(payload)
            self.assertEqual(record["retain_status"], 1)
            self.assertEqual(record["stage"], "runtime-retain-precondition")
            self.assertEqual(record["reason"], "identity-failed")

    def test_collision_marker_event_is_allowlisted_and_descriptor_bound(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                payload = EVIDENCE.write_marker(
                    directory_fd, info.st_dev, info.st_ino,
                    "cleanup-prefix-scan", "scan-failed", 1, 1, False,
                    "collision-loader-cleanup-failure",
                )
            finally:
                os.close(directory_fd)
            record = json.loads(payload)
            self.assertEqual(record["event"], "collision-loader-cleanup-failure")
            self.assertEqual(record["stage"], "cleanup-prefix-scan")

    def _signal_exit_harness(
        self, directory: pathlib.Path, scanner_output: str
    ) -> subprocess.CompletedProcess[str]:
        """Exercise scanner status-2 parsing through the EXIT writer boundary."""
        scanner = directory / "synthetic-signal-scanner.py"
        scanner.write_text(
            "#!/usr/bin/env python3\n"
            "import os\n"
            "print(os.environ['OBSERVER_TEST_SIGNAL_OUTPUT'])\n"
            "raise SystemExit(2)\n",
            encoding="ascii",
        )
        scanner.chmod(0o700)
        process_lifecycle = self._lifecycle()
        collision_lifecycle = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
        command = f"""\
set -euo pipefail
source {shlex.quote(str(process_lifecycle))}
capture_directory={shlex.quote(str(directory))}
cleanup_evidence_writer={shlex.quote(str(EVIDENCE_TOOL))}
exec {{capture_directory_fd}}<"${{capture_directory}}"
capture_directory_device="$(stat -Lc '%d' /proc/self/fd/${{capture_directory_fd}})"
capture_directory_inode="$(stat -Lc '%i' /proc/self/fd/${{capture_directory_fd}})"
OBSERVER_PREFIX_SCAN_TOOL={shlex.quote(str(scanner))}
OBSERVER_TEST_SIGNAL_OUTPUT={shlex.quote(scanner_output)}
export OBSERVER_TEST_SIGNAL_OUTPUT
OBSERVER_CURRENT_UID="$(id -u)"
OBSERVER_PREFIX_RUNTIME_ROOT={shlex.quote(str(directory / 'runtime'))}
OBSERVER_PREFIX_DATA_PATH={shlex.quote(str(directory / 'runtime' / 'compatdata'))}
OBSERVER_PREFIX_PATH={shlex.quote(str(directory / 'runtime' / 'compatdata' / 'pfx'))}
OBSERVER_PREFIX_IDENTITIES=("101 42")
source {shlex.quote(str(collision_lifecycle))}
observer_runner_cleanup() {{
    observer_signal_exact_prefix_identities TERM
}}
exit 1
"""
        return subprocess.run(["bash", "-c", command], capture_output=True, text=True)

    def test_cleanup_signal_refusal_tokens_publish_through_exit_writer(self) -> None:
        tokens = (
            "signal-cgroup-refused",
            "signal-pidfd-open-refused",
            "signal-pidfd-send-refused",
            "signal-pidfd-close-refused",
            "signal-identity-refused",
            "signal-protocol-refused",
        )
        with tempfile.TemporaryDirectory() as temporary:
            base = pathlib.Path(temporary)
            for token in tokens:
                with self.subTest(token=token):
                    directory = base / token
                    directory.mkdir()
                    result = self._signal_exit_harness(directory, token)
                    self.assertEqual(result.returncode, 1, result.stderr)
                    marker = json.loads(
                        (directory / "CleanupFailure.json").read_text(encoding="ascii")
                    )
                    self.assertEqual(marker["stage"], "cleanup-signal")
                    self.assertEqual(marker["reason"], token)
                    self.assertNotIn("424242", result.stdout + result.stderr)
                    self.assertNotIn("/private/secret", result.stdout + result.stderr)

    def test_unrecognized_signal_scanner_protocol_is_bounded_before_writer(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            result = self._signal_exit_harness(
                directory, "scanner-pid=424242 path=/private/secret"
            )
            self.assertEqual(result.returncode, 1, result.stderr)
            marker = json.loads(
                (directory / "CleanupFailure.json").read_text(encoding="ascii")
            )
            self.assertEqual(marker["stage"], "cleanup-signal")
            self.assertEqual(marker["reason"], "signal-protocol-refused")
            self.assertNotIn("424242", result.stdout + result.stderr)
            self.assertNotIn("/private/secret", result.stdout + result.stderr)

    def test_cleanup_signal_writer_rejects_unallowlisted_reason(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                with self.assertRaises(ValueError):
                    EVIDENCE.write_marker(
                        directory_fd, info.st_dev, info.st_ino,
                        "cleanup-signal", "scanner-pid=424242", 2, 1, False,
                        "collision-loader-cleanup-failure",
                    )
            finally:
                os.close(directory_fd)

    def test_preexisting_marker_and_crossed_stage_are_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            marker = directory / "CleanupFailure.json"
            marker.write_bytes(b"preexisting\n")
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                with self.assertRaises(ValueError):
                    EVIDENCE.write_marker(
                        directory_fd, info.st_dev, info.st_ino,
                        "runtime-retain-precondition", "remove-command-failed", 1, 1, True,
                    )
            finally:
                os.close(directory_fd)
            self.assertEqual(marker.read_bytes(), b"preexisting\n")

    def test_marker_attestation_rejects_bool_and_replacement(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            directory_fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(directory_fd)
                EVIDENCE.write_marker(
                    directory_fd, info.st_dev, info.st_ino,
                    "runtime-retain-precondition", "retain-precondition", 1, 1, True,
                )
                marker = directory / "CleanupFailure.json"
                marker.unlink()
                with self.assertRaises(FileNotFoundError):
                    EVIDENCE.attest_marker(directory_fd, info.st_dev, info.st_ino)
                marker.write_text(json.dumps({"retain_status": True}), encoding="ascii")
                with self.assertRaises(ValueError):
                    EVIDENCE.attest_marker(directory_fd, info.st_dev, info.st_ino)
            finally:
                os.close(directory_fd)

    def test_external_child_close_list_source_boundary_remains(self) -> None:
        lifecycle = self._lifecycle().read_text(encoding="utf-8")
        self.assertIn("observer_close_sensitive_fds_in_child", lifecycle)
        self.assertIn("observer_register_sensitive_fd", lifecycle)

    def _collision_lifecycle_harness(
        self, directory: pathlib.Path, body: str, *, preexisting: bool = False
    ) -> subprocess.CompletedProcess[str]:
        helper = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
        lifecycle = self._lifecycle()
        if preexisting:
            (directory / "CleanupFailure.json").write_text("preexisting\n", encoding="ascii")
        command = f"""\
set -euo pipefail
source {shlex.quote(str(lifecycle))}
capture_directory={shlex.quote(str(directory))}
cleanup_evidence_writer={shlex.quote(str(EVIDENCE_TOOL))}
exec {{capture_directory_fd}}<"${{capture_directory}}"
capture_directory_device="$(stat -Lc '%d' /proc/self/fd/${{capture_directory_fd}})"
capture_directory_inode="$(stat -Lc '%i' /proc/self/fd/${{capture_directory_fd}})"
runner_final_success=0
OBSERVER_RUNNER_CLEANUP_DONE=0
OBSERVER_RUNNER_CLEANUP_RUNNING=0
OBSERVER_RUNNER_CLEANUP_STATUS=125
observer_runner_cleanup() {{
    OBSERVER_CLEANUP_STAGE=cleanup-prefix-scan
    OBSERVER_CLEANUP_REASON=scan-failed
    return "${{OBSERVER_TEST_CLEANUP_STATUS:-0}}"
}}
observer_finalize_runtime_root_retained() {{ return "${{OBSERVER_TEST_RETENTION_STATUS:-0}}"; }}
source {shlex.quote(str(helper))}
{body}
"""
        return subprocess.run(["bash", "-c", command], capture_output=True, text=True)

    def test_collision_lifecycle_traps_are_transactional_and_idempotent(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            success = self._collision_lifecycle_harness(
                directory,
                "OBSERVER_TEST_RETENTION_STATUS=0\n"
                "observer_finalize_collision_retention_once\n"
                "runner_final_success=1\n"
                "exit 0",
            )
            self.assertEqual(success.returncode, 0, success.stderr)
            self.assertFalse((directory / "CleanupFailure.json").exists())

            failed_directory = directory / "failed"
            failed_directory.mkdir()
            failed = self._collision_lifecycle_harness(
                failed_directory,
                "OBSERVER_TEST_CLEANUP_STATUS=7\nexit 7",
            )
            self.assertEqual(failed.returncode, 7, failed.stderr)
            marker = failed_directory / "CleanupFailure.json"
            self.assertTrue(marker.is_file())
            self.assertEqual(json.loads(marker.read_text(encoding="ascii"))["cleanup_status"], 7)
            self.assertEqual(len(list(failed_directory.glob("CleanupFailure.json"))), 1)

            signal_directory = directory / "signal"
            signal_directory.mkdir()
            signaled = self._collision_lifecycle_harness(
                signal_directory,
                "OBSERVER_TEST_CLEANUP_STATUS=7\nobserver_handle_signal 130",
            )
            self.assertEqual(signaled.returncode, 130, signaled.stderr)
            self.assertTrue((signal_directory / "CleanupFailure.json").is_file())
            self.assertEqual(len(list(signal_directory.glob("CleanupFailure.json"))), 1)

            retained_failure_directory = directory / "retention-failure"
            retained_failure_directory.mkdir()
            retained_failure = self._collision_lifecycle_harness(
                retained_failure_directory,
                "OBSERVER_TEST_RETENTION_STATUS=9\n"
                "if observer_finalize_collision_retention_once; then exit 2; fi\n"
                "exit 1",
            )
            self.assertEqual(retained_failure.returncode, 1, retained_failure.stderr)
            retained_marker = retained_failure_directory / "CleanupFailure.json"
            self.assertEqual(
                json.loads(retained_marker.read_text(encoding="ascii"))["retain_status"],
                9,
            )

    def test_collision_lifecycle_marker_failure_cannot_fabricate_success(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            base = pathlib.Path(temporary)
            preexisting = base / "preexisting"
            preexisting.mkdir()
            result = self._collision_lifecycle_harness(
                preexisting,
                "OBSERVER_TEST_CLEANUP_STATUS=7\nexit 0",
                preexisting=True,
            )
            self.assertEqual(result.returncode, 125)
            self.assertEqual(
                (preexisting / "CleanupFailure.json").read_text(encoding="ascii"),
                "preexisting\n",
            )

            writer_failed = base / "writer-failed"
            writer_failed.mkdir()
            result = self._collision_lifecycle_harness(
                writer_failed,
                "cleanup_evidence_writer=/does/not/exist\n"
                "OBSERVER_TEST_CLEANUP_STATUS=7\nexit 0",
            )
            self.assertEqual(result.returncode, 125)
            self.assertFalse((writer_failed / "CleanupFailure.json").exists())

    def test_collision_runner_child_boundary_closes_authenticated_fds(self) -> None:
        lifecycle = self._lifecycle()
        runner = (ROOT / "scripts" / "run-oracle-collision-isolated.sh").read_text(
            encoding="utf-8"
        )
        self.assertIn("observer_exec_without_sensitive_fds", runner)
        self.assertIn("observer-collision-runner-lifecycle.sh", runner)
        with tempfile.TemporaryDirectory() as temporary:
            directory = pathlib.Path(temporary)
            shim = directory / "fd-shim.sh"
            shim.write_text(
                "#!/usr/bin/env bash\n"
                "for fd in \"$@\"; do\n"
                "  [[ -e \"/proc/self/fd/${fd}\" ]] && exit 3\n"
                "done\n"
                "exit 0\n",
                encoding="ascii",
            )
            shim.chmod(0o700)
            command = f"""\
set -euo pipefail
source {shlex.quote(str(lifecycle))}
exec {{first_fd}}<"{directory}"
exec {{second_fd}}<"{directory}"
observer_register_sensitive_fd "${{first_fd}}"
observer_register_sensitive_fd "${{second_fd}}"
observer_exec_without_sensitive_fds python3 -c 'import os, sys; raise SystemExit(3) if any(os.path.exists("/proc/self/fd/" + value) for value in sys.argv[1:]) else SystemExit(0)' \\
    "${{first_fd}}" "${{second_fd}}"
"""
            result = subprocess.run(["bash", "-c", command], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            for role in ("prefix-init", "registry", "gamescope", "diagnostic"):
                command = f"""\
set -euo pipefail
source {shlex.quote(str(lifecycle))}
exec {{first_fd}}<"{directory}"
exec {{second_fd}}<"{directory}"
observer_register_sensitive_fd "${{first_fd}}"
observer_register_sensitive_fd "${{second_fd}}"
observer_exec_without_sensitive_fds {shlex.quote(str(shim))} \\
    "${{first_fd}}" "${{second_fd}}"
"""
                result = subprocess.run(["bash", "-c", command], capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, role + ": " + result.stderr)


if __name__ == "__main__":
    unittest.main()
