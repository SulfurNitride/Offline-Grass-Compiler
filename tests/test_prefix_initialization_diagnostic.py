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
LIFECYCLE = ROOT / "scripts" / "observer-process-lifecycle.sh"
RUNNER = ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh"
WRITER_PATH = ROOT / "tools" / "write_large_ref_prefix_initialization.py"
BOUNDED_HELPER = ROOT / "tools" / "run_bounded_helper.py"


def load_writer():
    spec = importlib.util.spec_from_file_location("prefix_initialization_writer", WRITER_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load prefix initialization writer")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


WRITER = load_writer()


class PrefixInitializationDiagnosticTests(unittest.TestCase):
    def make_dirs(self) -> tuple[tempfile.TemporaryDirectory[str], pathlib.Path, pathlib.Path]:
        temporary = tempfile.TemporaryDirectory()
        root = pathlib.Path(temporary.name)
        runtime = root / "runtime"
        capture = root / "capture"
        runtime.mkdir(mode=0o700)
        capture.mkdir(mode=0o700)
        return temporary, runtime, capture

    def run_lifecycle_helper(self, helper: str, *, grace: int = 100) -> tuple[int, dict[str, object]]:
        temporary, runtime, capture = self.make_dirs()
        try:
            runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
            capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
            try:
                runtime_info = os.fstat(runtime_fd)
                capture_info = os.fstat(capture_fd)
                shell = f"""
source {str(LIFECYCLE)!r}
observer_prefix_verify_identity() {{ return 0; }}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD={runtime_fd}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE={runtime_info.st_dev}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE={runtime_info.st_ino}
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD={capture_fd}
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE={capture_info.st_dev}
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE={capture_info.st_ino}
OBSERVER_HELPER_GRACE_TICKS={grace}
OBSERVER_CLEANUP_INTERVAL_SECONDS=0.01
observer_run_tagged_helper prefix-initialization bash -c {helper!r}
run_status=$?
if [[ "${{OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}}" == 1 ]]; then
    observer_wait_process_exit_bounded "${{OBSERVER_TAGGED_HELPER_PID}}" 100 || :
fi
observer_finalize_tagged_helper_diagnostic
final_status=$?
printf 'result:%s:%s:%s:%s\\n' "$run_status" "$final_status" \
    "${{OBSERVER_TAGGED_HELPER_EXIT_STATUS:-null}}" \
    "${{OBSERVER_TAGGED_HELPER_IDENTITY_STATUS:-not-observed}}"
"""
                result = subprocess.run(
                    ["bash", "-c", shell],
                    pass_fds=(runtime_fd, capture_fd),
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                result_line = next(line for line in result.stdout.splitlines() if line.startswith("result:"))
                _, run_status, final_status, helper_status, identity = result_line.split(":")
                self.assertEqual(final_status, "0", result.stderr)
                payload = json.loads((capture / "PrefixInitialization.json").read_text())
                payload["_run_status"] = int(run_status)
                payload["_helper_status"] = helper_status
                payload["_identity"] = identity
                return int(run_status), payload
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
        finally:
            temporary.cleanup()

    def run_timeout_with_exact_cleanup(self, helper: str) -> tuple[dict[str, str], dict[str, object]]:
        """Run a hanging wrapper, then use the production exact-prefix cleanup."""
        temporary, runtime, capture = self.make_dirs()
        prefix_root = runtime / "compatdata"
        prefix_pfx = prefix_root / "pfx"
        prefix_pfx.mkdir(parents=True, mode=0o700)
        try:
            fake_scanner = runtime.parent / "prefix-scanner.py"
            fake_scanner.write_text(
                f"""#!/usr/bin/env python3
import pathlib
import subprocess
import sys
import tempfile

actual = pathlib.Path({str(ROOT / "scripts" / "observer-prefix-process-scan.py")!r})
arguments = sys.argv[1:]
if len(arguments) < 6:
    raise SystemExit(2)
mode, original_root, uid, runtime_path, data_path, prefix_path = arguments[:6]
original = pathlib.Path(original_root)
target = arguments[6] if mode != "scan" and len(arguments) > 6 else ""
with tempfile.TemporaryDirectory(prefix="ogc-prefix-proc-") as temporary_proc:
    fake = pathlib.Path(temporary_proc)
    wanted = {{
        ("WINEPREFIX=" + prefix_path).encode(),
        ("STEAM_COMPAT_DATA_PATH=" + data_path).encode(),
    }}
    for entry in original.iterdir():
        if not entry.name.isdigit():
            continue
        include = entry.name == target
        if not include:
            try:
                fields = (entry / "environ").read_bytes().split(b"\\0")
                include = wanted.issubset(fields)
            except OSError:
                continue
        if include:
            (fake / entry.name).symlink_to(entry)
    result = subprocess.run(
        [sys.executable, str(actual), mode, str(fake), *arguments[2:]],
        capture_output=True,
        check=False,
    )
    sys.stdout.buffer.write(result.stdout)
    sys.stderr.buffer.write(result.stderr)
    raise SystemExit(result.returncode)
""",
                encoding="ascii",
            )
            fake_scanner.chmod(0o700)
            runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
            capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
            try:
                runtime_info = os.fstat(runtime_fd)
                capture_info = os.fstat(capture_fd)
                shell = f"""
source {str(LIFECYCLE)!r}
observer_prefix_verify_identity() {{ return 0; }}
runtime_root={shlex.quote(str(runtime))}
prefix_root={shlex.quote(str(prefix_root))}
prefix_pfx={shlex.quote(str(prefix_pfx))}
OBSERVER_PREFIX_INITIALIZED=0
OBSERVER_CURRENT_UID=$(id -u)
OBSERVER_CLEANUP_INTERVAL_SECONDS=0.01
OBSERVER_CLEANUP_TERM_GRACE_TICKS=20
OBSERVER_CLEANUP_KILL_GRACE_TICKS=20
OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD={runtime_fd}
OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE={runtime_info.st_dev}
OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE={runtime_info.st_ino}
OBSERVER_PREFIX_SCAN_TOOL={shlex.quote(str(fake_scanner))}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_FD={runtime_fd}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_DEVICE={runtime_info.st_dev}
OBSERVER_TAGGED_HELPER_CAPTURE_RUNTIME_INODE={runtime_info.st_ino}
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_FD={capture_fd}
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_DEVICE={capture_info.st_dev}
OBSERVER_TAGGED_HELPER_CAPTURE_DIRECTORY_INODE={capture_info.st_ino}
OBSERVER_HELPER_GRACE_TICKS=1
observer_prefix_scope_is_safe "$runtime_root" "$prefix_root" "$prefix_pfx"
scope_status=$?
observer_run_tagged_helper prefix-initialization env \\
    WINEPREFIX="$prefix_pfx" STEAM_COMPAT_DATA_PATH="$prefix_root" \\
    bash -c {helper!r}
run_status=$?
before_artifact=0
[[ -e {shlex.quote(str(capture / 'PrefixInitialization.json'))} ]] && before_artifact=1
before_fd_open=0
if [[ "${{OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD:-}}" =~ ^[1-9][0-9]*$ ]] &&
    [[ -e "/proc/self/fd/${{OBSERVER_TAGGED_HELPER_CAPTURE_STDOUT_FD}}" ]]; then
    before_fd_open=1
fi
before_finalized="${{OBSERVER_TAGGED_HELPER_DIAGNOSTIC_FINALIZED:-0}}"
before_status="${{OBSERVER_TAGGED_HELPER_EXIT_STATUS:-null}}"
before_timed_out="${{OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}}"
cleanup_status=0
observer_runner_cleanup 1 || cleanup_status=$?
final_status=0
observer_finalize_tagged_helper_diagnostic || final_status=$?
scan_status=0
observer_prefix_scan || scan_status=$?
scan_count="${{#OBSERVER_PREFIX_IDENTITIES[@]}}"
printf 'timeout-result:%s:%s:%s:%s:%s:%s:%s:%s:%s:%s:%s:%s:%s:%s:%s\\n' \\
    "$scope_status" "$run_status" "$before_artifact" "$before_fd_open" \\
    "$before_finalized" "$before_status" "$before_timed_out" "$cleanup_status" \\
    "$final_status" "$scan_status" "$scan_count" \\
    "${{OBSERVER_TAGGED_HELPER_EXIT_STATUS:-null}}" \\
    "${{OBSERVER_TAGGED_HELPER_TIMED_OUT:-0}}" \\
    "${{OBSERVER_CLEANUP_STAGE:-none}}" "${{OBSERVER_PREFIX_SCAN_ERROR:-none}}"
"""
                result = subprocess.run(
                    ["bash", "-c", shell],
                    pass_fds=(runtime_fd, capture_fd),
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                result_line = next(
                    line for line in result.stdout.splitlines() if line.startswith("timeout-result:")
                )
                fields = result_line.split(":")
                self.assertEqual(len(fields), 16, result.stdout)
                values = dict(zip(
                    (
                        "scope", "run", "before_artifact", "before_fd_open",
                        "before_finalized", "before_status", "before_timed_out",
                        "cleanup", "final", "scan", "scan_count",
                        "after_status", "after_timed_out",
                        "cleanup_stage", "scan_error",
                    ),
                    fields[1:],
                ))
                payload = json.loads((capture / "PrefixInitialization.json").read_text())
                return values, payload
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
        finally:
            temporary.cleanup()

    def test_success_preserves_exit_and_bounded_streams(self) -> None:
        status, record = self.run_lifecycle_helper(
            "printf out; printf err >&2; sleep .1"
        )
        self.assertEqual(status, 0)
        self.assertEqual(record["outcome"], "success")
        self.assertEqual(record["helper_status"], 0)
        self.assertEqual(record["identity"], "verified")
        self.assertEqual(bytes.fromhex(record["stdout"]["hex"]), b"out")
        self.assertEqual(bytes.fromhex(record["stderr"]["hex"]), b"err")

    def test_nonzero_preserves_exact_helper_status(self) -> None:
        status, record = self.run_lifecycle_helper(
            "printf failed >&2; sleep .1; exit 23"
        )
        self.assertNotEqual(status, 0)
        self.assertEqual(record["outcome"], "nonzero-exit")
        self.assertEqual(record["helper_status"], 23)
        self.assertEqual(record["stderr"]["size"], 6)

    def test_timeout_preserves_bounded_timeout_outcome(self) -> None:
        values, record = self.run_timeout_with_exact_cleanup("sleep 30")
        self.assertEqual(values["scope"], "0")
        self.assertNotEqual(int(values["run"]), 0)
        self.assertEqual(values["before_artifact"], "0")
        self.assertEqual(values["before_fd_open"], "1")
        self.assertEqual(values["before_finalized"], "0")
        self.assertEqual(values["before_status"], "null")
        self.assertEqual(values["before_timed_out"], "1")
        self.assertEqual(values["cleanup"], "0", values)
        self.assertEqual(values["final"], "0")
        self.assertEqual(values["scan"], "0")
        self.assertEqual(values["scan_count"], "0")
        self.assertEqual(values["after_status"], "null")
        self.assertEqual(values["after_timed_out"], "1")
        self.assertEqual(record["outcome"], "timeout")
        self.assertTrue(record["timed_out"])
        self.assertIsNone(record["helper_status"])

    def test_inherited_pipe_descendant_cannot_fabricate_clean_result(self) -> None:
        values, record = self.run_timeout_with_exact_cleanup(
            "python3 -c 'import os,time; child=os.fork(); "
            "(time.sleep(30) if child == 0 else os._exit(0))'"
        )
        self.assertEqual(values["run"], "1")
        self.assertEqual(values["before_artifact"], "0")
        self.assertEqual(values["before_status"], "null")
        self.assertEqual(values["before_timed_out"], "1")
        self.assertEqual(values["cleanup"], "0", values)
        self.assertEqual(values["final"], "0")
        self.assertEqual(values["scan_count"], "0")
        self.assertEqual(record["outcome"], "timeout")
        self.assertIsNone(record["helper_status"])

    def test_writer_rejects_replaced_output_and_preserves_oversize_reason(self) -> None:
        temporary, runtime, capture = self.make_dirs()
        runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            (runtime / "prefix-initialization.stdout").write_bytes(b"x" * (WRITER.MAX_OUTPUT_BYTES + 1))
            (runtime / "prefix-initialization.stderr").write_bytes(b"")
            runtime_info = os.fstat(runtime_fd)
            capture_info = os.fstat(capture_fd)
            WRITER.write_diagnostic(
                capture_fd,
                capture_info.st_dev,
                capture_info.st_ino,
                runtime_fd,
                runtime_info.st_dev,
                runtime_info.st_ino,
                153,
                False,
                "verified",
            )
            record = json.loads((capture / "PrefixInitialization.json").read_text())
            self.assertEqual(record["outcome"], "output-invalid")
            self.assertEqual(record["stdout"], {"status": "oversized", "size": WRITER.MAX_OUTPUT_BYTES + 1})
            with self.assertRaises(ValueError):
                WRITER.write_diagnostic(
                    capture_fd,
                    capture_info.st_dev,
                    capture_info.st_ino,
                    runtime_fd,
                    runtime_info.st_dev,
                    runtime_info.st_ino,
                    0,
                    False,
                    "verified",
                )
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_writer_marks_reserved_wrapper_overflow_status(self) -> None:
        temporary, runtime, capture = self.make_dirs()
        runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            (runtime / "prefix-initialization.stdout").write_bytes(b"x" * WRITER.MAX_OUTPUT_BYTES)
            (runtime / "prefix-initialization.stderr").write_bytes(b"")
            runtime_info = os.fstat(runtime_fd)
            capture_info = os.fstat(capture_fd)
            WRITER.write_diagnostic(
                capture_fd,
                capture_info.st_dev,
                capture_info.st_ino,
                runtime_fd,
                runtime_info.st_dev,
                runtime_info.st_ino,
                125,
                False,
                "verified",
            )
            record = json.loads((capture / "PrefixInitialization.json").read_text())
            self.assertEqual(record["outcome"], "output-invalid")
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_identity_failure_is_hard_and_diagnostic_is_exclusive(self) -> None:
        temporary, runtime, capture = self.make_dirs()
        runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            (runtime / "prefix-initialization.stdout").write_bytes(b"")
            (runtime / "prefix-initialization.stderr").write_bytes(b"identity\n")
            runtime_info = os.fstat(runtime_fd)
            capture_info = os.fstat(capture_fd)
            WRITER.write_diagnostic(
                capture_fd,
                capture_info.st_dev,
                capture_info.st_ino,
                runtime_fd,
                runtime_info.st_dev,
                runtime_info.st_ino,
                0,
                False,
                "identity-error",
            )
            record = json.loads((capture / "PrefixInitialization.json").read_text())
            self.assertEqual(record["outcome"], "identity-failure")
            self.assertEqual(record["identity"], "identity-error")
            replacement = capture / "replacement"
            replacement.write_text("replacement")
            with self.assertRaises(ValueError):
                WRITER.write_diagnostic(
                    capture_fd,
                    capture_info.st_dev,
                    capture_info.st_ino,
                    runtime_fd,
                    runtime_info.st_dev,
                    runtime_info.st_ino,
                    0,
                    False,
                    "identity-error",
                )
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_bounded_pipe_wrapper_preserves_nonzero_without_inheriting_file_limit(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            stdout_path = root / "stdout"
            stderr_path = root / "stderr"
            stdout_fd = os.open(stdout_path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            stderr_fd = os.open(stderr_path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            try:
                result = subprocess.run(
                    [
                        "python3", str(BOUNDED_HELPER),
                        "--stdout-fd", str(stdout_fd), "--stderr-fd", str(stderr_fd),
                        "--limit", "8192", "--",
                        "bash", "-c", "printf out; printf err >&2; exit 19",
                    ],
                    pass_fds=(stdout_fd, stderr_fd),
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(result.returncode, 19, result.stderr)
            finally:
                os.close(stdout_fd)
                os.close(stderr_fd)
            self.assertEqual(stdout_path.read_bytes(), b"out")
            self.assertEqual(stderr_path.read_bytes(), b"err")

    def test_bounded_pipe_wrapper_refuses_stream_overflow(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            stdout_path = root / "stdout"
            stderr_path = root / "stderr"
            stdout_fd = os.open(stdout_path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            stderr_fd = os.open(stderr_path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            try:
                result = subprocess.run(
                    [
                        "python3", str(BOUNDED_HELPER),
                        "--stdout-fd", str(stdout_fd), "--stderr-fd", str(stderr_fd),
                        "--limit", "8192", "--",
                        "bash", "-c", "head -c 9000 /dev/zero",
                    ],
                    pass_fds=(stdout_fd, stderr_fd),
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(result.returncode, 125, result.stderr)
            finally:
                os.close(stdout_fd)
                os.close(stderr_fd)
            self.assertEqual(stdout_path.stat().st_size, 8192)
            self.assertEqual(stderr_path.stat().st_size, 0)

    def test_runner_has_explicit_prefix_failure_wiring(self) -> None:
        source = RUNNER.read_text(encoding="utf-8")
        call = source.index("observer_run_tagged_helper prefix-initialization")
        after = source[call:]
        self.assertIn("prefix_initialization_status=$?", after[:1200])
        self.assertIn("observer_finalize_tagged_helper_diagnostic", after[:1600])
        self.assertIn("prefix-initialization refused:", after[:1800])
        self.assertNotIn(") >/dev/null 2>&1 &", after[:400])


if __name__ == "__main__":
    unittest.main()
