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


if __name__ == "__main__":
    unittest.main()
