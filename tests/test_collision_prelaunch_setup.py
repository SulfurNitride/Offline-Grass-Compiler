from __future__ import annotations

import contextlib
import hashlib
import importlib.util
import io
import json
import os
import pathlib
import re
import shlex
import shutil
import stat
import subprocess
import tempfile
import types
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
LIFECYCLE = ROOT / "scripts" / "observer-process-lifecycle.sh"
RUNNER_LIFECYCLE = ROOT / "scripts" / "observer-collision-runner-lifecycle.sh"
HELPER = ROOT / "scripts" / "observer-collision-prelaunch-setup.sh"
WRITER_PATH = ROOT / "tools" / "write_collision_prelaunch_setup.py"
RUNNER = ROOT / "scripts" / "run-oracle-collision-isolated.sh"
VALIDATOR_PATH = ROOT / "tools" / "validate_collision_registry_query.py"
TRANSPORT_PATH = ROOT / "tools" / "run_collision_registry_transport.py"
PROFILE_ATTESTOR_PATH = ROOT / "tools" / "attest_selected_proton_profile.py"


def load_writer():
    spec = importlib.util.spec_from_file_location("collision_prelaunch_writer", WRITER_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load prelaunch writer")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


WRITER = load_writer()


def load_validator():
    spec = importlib.util.spec_from_file_location(
        "collision_registry_query_validator", VALIDATOR_PATH
    )
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load registry query validator")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


VALIDATOR = load_validator()


def load_transport():
    spec = importlib.util.spec_from_file_location(
        "collision_registry_transport", TRANSPORT_PATH
    )
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load registry transport")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


TRANSPORT = load_transport()


class CollisionPrelaunchSetupTests(unittest.TestCase):
    def dirs(self):
        temporary = tempfile.TemporaryDirectory()
        root = pathlib.Path(temporary.name)
        runtime = root / "runtime"
        capture = root / "capture"
        runtime.mkdir(mode=0o700)
        capture.mkdir(mode=0o700)
        return temporary, root, runtime, capture

    def run_shell(self, script: str, fds: tuple[int, ...] = ()):
        return subprocess.run(
            ["bash", "-c", script], pass_fds=fds, capture_output=True,
            text=True, check=False,
        )

    def authenticated_loader_source(self, root: pathlib.Path) -> pathlib.Path:
        source = root / "publisher-source.py"
        source.write_text(
            "import os, pathlib, sys\n"
            "capture_fd = int(sys.argv[1])\n"
            "marker = pathlib.Path(sys.argv[2])\n"
            "sentinel_fd = int(sys.argv[3])\n"
            "source_open = False\n"
            "for entry in pathlib.Path('/proc/self/fd').glob('*'):\n"
            "    try:\n"
            "        if os.readlink(entry) == sys.argv[0]:\n"
            "            source_open = True\n"
            "    except OSError:\n"
            "        pass\n"
            "marker.write_text(\n"
            "    f'capture={os.path.exists(\"/proc/self/fd/\" + str(capture_fd))} '\n"
            "    f'sentinel={os.path.exists(\"/proc/self/fd/\" + str(sentinel_fd))} '\n"
            "    f'source={source_open}', encoding='ascii')\n",
            encoding="ascii",
        )
        source.chmod(0o700)
        return source

    def run_authenticated_loader(self, source: pathlib.Path, capture: pathlib.Path,
                                  marker: pathlib.Path, sentinel: pathlib.Path,
                                  expected_hash: str):
        script = "\n".join([
            f"source {shlex.quote(str(LIFECYCLE))}",
            f"source {shlex.quote(str(RUNNER_LIFECYCLE))}",
            f"capture_directory={shlex.quote(str(capture))}",
            f"exec {{capture_directory_fd}}<{shlex.quote(str(capture))}",
            f"exec {{sentinel_fd}}<{shlex.quote(str(sentinel))}",
            'OBSERVER_SENSITIVE_FDS="$capture_directory_fd $sentinel_fd"',
            "export OBSERVER_SENSITIVE_FDS",
            f'observer_exec_authenticated_python_source {shlex.quote(str(source))} {expected_hash} "$capture_directory_fd" {shlex.quote(str(marker))} "$sentinel_fd"; rc=$?',
            "trap - EXIT INT TERM",
            'printf "result:%s\\n" "$rc"',
            'exit "$rc"',
        ])
        return self.run_shell(script)

    def run_extracted_loader_with_mutation(self, source: pathlib.Path,
                                           capture: pathlib.Path,
                                           marker: pathlib.Path,
                                           expected_hash: str,
                                           mutate):
        lifecycle_source = RUNNER_LIFECYCLE.read_text(encoding="utf-8")
        start_marker = 'python3 -I - "${source_path}" "${expected_hash}" "$@" <<\'PY\'\n'
        self.assertIn(start_marker, lifecycle_source)
        loader = lifecycle_source.split(start_marker, 1)[1].split("\nPY\n", 1)[0]
        sync_marker = "    after = os.fstat(source_fd)"
        self.assertEqual(loader.count(sync_marker), 1)
        ready_read, ready_write = os.pipe()
        ack_read, ack_write = os.pipe()
        loader = loader.replace(
            sync_marker,
            f"    os.write({ready_write}, b'r')\n"
            f"    if os.read({ack_read}, 1) != b'a':\n"
            f"        refuse()\n{sync_marker}",
            1,
        )
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        process = subprocess.Popen(
            ["python3", "-I", "-", str(source), expected_hash,
             str(capture_fd), str(marker)],
            stdin=subprocess.PIPE, pass_fds=(capture_fd, ready_write, ack_read),
            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        )
        process.stdin.write(loader.encode("ascii"))
        process.stdin.close()
        os.close(ready_write)
        os.close(ack_read)
        try:
            self.assertEqual(os.read(ready_read, 1), b"r")
            mutate()
            os.write(ack_write, b"a")
            returncode = process.wait(timeout=10)
            stdout = process.stdout.read() if process.stdout is not None else b""
            stderr = process.stderr.read() if process.stderr is not None else b""
            if process.stdout is not None:
                process.stdout.close()
            if process.stderr is not None:
                process.stderr.close()
            return returncode, stdout.decode("ascii", "replace"), stderr.decode("ascii", "replace")
        finally:
            os.close(ready_read)
            os.close(ack_write)
            os.close(capture_fd)
            if process.poll() is None:
                process.kill()
                process.wait()

    def test_authenticated_publisher_loader_executes_held_bytes_and_only_capture_fd(self):
        temporary, root, runtime, capture = self.dirs()
        sentinel = root / "sentinel"
        marker = root / "marker"
        sentinel.write_bytes(b"sentinel")
        source = self.authenticated_loader_source(root)
        try:
            result = self.run_authenticated_loader(
                source, capture, marker, sentinel,
                hashlib.sha256(source.read_bytes()).hexdigest(),
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "result:0\n")
            self.assertEqual(marker.read_text(encoding="ascii"),
                             "capture=True sentinel=False source=False")
        finally:
            temporary.cleanup()

    def test_authenticated_publisher_low_level_exit_signal_and_status_cannot_select_phase(self):
        temporary, root, runtime, capture = self.dirs()
        sentinel = root / "sentinel"
        marker = root / "marker"
        sentinel.write_bytes(b"sentinel")
        source = self.authenticated_loader_source(root)
        cases = (
            ("os._exit(120)", 122),
            ("os._exit(121)", 122),
            ("os._exit(122)", 122),
            ("os._exit(0)", 122),
            ("raise SystemExit(120)", 122),
            ("raise SystemExit(121)", 122),
            ("raise SystemExit(122)", 122),
            ("raise SystemExit(0)", 0),
            ("raise RuntimeError('publisher failure')", 122),
            ("os.kill(os.getpid(), signal.SIGTERM)", 122),
        )
        try:
            for statement, expected_status in cases:
                with self.subTest(statement=statement):
                    imports = "import os, signal\n" if "signal." in statement else "import os\n"
                    source.write_text(imports + statement + "\n", encoding="ascii")
                    source.chmod(0o700)
                    result = self.run_authenticated_loader(
                        source, capture, marker, sentinel,
                        hashlib.sha256(source.read_bytes()).hexdigest(),
                    )
                    self.assertEqual(result.returncode, expected_status, result.stderr)
                    if expected_status == 0:
                        self.assertFalse(marker.exists())
                    else:
                        self.assertFalse(marker.exists())
                    self.assertNotIn("120", result.stdout + result.stderr)
                    self.assertNotIn("121", result.stdout + result.stderr)
        finally:
            temporary.cleanup()

    def test_authenticated_publisher_loader_refuses_wrong_hash_symlink_mode_and_oversize(self):
        temporary, root, runtime, capture = self.dirs()
        sentinel = root / "sentinel"
        sentinel.write_bytes(b"sentinel")
        try:
            source = self.authenticated_loader_source(root)
            marker = root / "marker"
            result = self.run_authenticated_loader(source, capture, marker, sentinel, "0" * 64)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists())

            target = root / "target.py"
            target.write_bytes(source.read_bytes())
            target.chmod(0o700)
            source.unlink()
            source.symlink_to(target)
            result = self.run_authenticated_loader(
                source, capture, marker, sentinel,
                hashlib.sha256(target.read_bytes()).hexdigest(),
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists())

            source.unlink()
            source.write_bytes(b"print('not executed')\n")
            source.chmod(0o702)
            result = self.run_authenticated_loader(
                source, capture, marker, sentinel,
                hashlib.sha256(source.read_bytes()).hexdigest(),
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists())

            source.chmod(0o700)
            source.write_bytes(b"#" * (4 * 1024 * 1024 + 1))
            result = self.run_authenticated_loader(
                source, capture, marker, sentinel,
                hashlib.sha256(source.read_bytes()).hexdigest(),
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists())
        finally:
            temporary.cleanup()

    def test_authenticated_publisher_loader_rejects_same_inode_mutation_after_read(self):
        temporary, root, runtime, capture = self.dirs()
        marker = root / "marker"
        source = self.authenticated_loader_source(root)
        original = source.read_bytes()
        try:
            def mutate():
                fd = os.open(source, os.O_WRONLY)
                try:
                    os.ftruncate(fd, 1)
                finally:
                    os.close(fd)

            returncode, stdout, stderr = self.run_extracted_loader_with_mutation(
                source, capture, marker, hashlib.sha256(original).hexdigest(), mutate,
            )
            self.assertNotEqual(returncode, 0)
            self.assertNotIn("private", stdout + stderr)
            self.assertFalse(marker.exists())
        finally:
            temporary.cleanup()

    def test_authenticated_publisher_loader_rejects_path_replacement_after_read(self):
        temporary, root, runtime, capture = self.dirs()
        marker = root / "marker"
        source = self.authenticated_loader_source(root)
        original = source.read_bytes()
        replacement = root / "replacement.py"
        replacement.write_bytes(original)
        replacement.chmod(0o700)
        try:
            def mutate():
                os.replace(replacement, source)

            returncode, stdout, stderr = self.run_extracted_loader_with_mutation(
                source, capture, marker, hashlib.sha256(original).hexdigest(), mutate,
            )
            self.assertNotEqual(returncode, 0)
            self.assertNotIn("private", stdout + stderr)
            self.assertFalse(marker.exists())
        finally:
            temporary.cleanup()

    def writer_args(self, fd: int, info: os.stat_result, stage: str,
                    status: str, child: str, reason: str) -> list[str]:
        return [
            "python3", str(WRITER_PATH), str(fd), str(info.st_dev),
            str(info.st_ino), stage, status, child, reason,
        ]

    def test_writer_is_exclusive_owner_only_and_strict(self):
        temporary, root, runtime, capture = self.dirs()
        fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            info = os.fstat(fd)
            result = subprocess.run(
                self.writer_args(fd, info, "registry-readback", "success", "0",
                                 "setup-only-complete"),
                pass_fds=(fd,), capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            artifact = capture / WRITER.ARTIFACT_NAME
            self.assertEqual(stat.S_IMODE(artifact.stat().st_mode), 0o600)
            record = json.loads(artifact.read_text(encoding="ascii"))
            self.assertEqual(set(record), {
                "schema", "event", "stage", "status", "child_status", "reason",
            })
            self.assertNotIn(str(root), artifact.read_text(encoding="ascii"))
            duplicate = subprocess.run(
                self.writer_args(fd, info, "registry-add", "failed", "7", "child-nonzero"),
                pass_fds=(fd,), capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(duplicate.returncode, 0)
            artifact.unlink()
            artifact.symlink_to(runtime)
            symlink_result = subprocess.run(
                self.writer_args(fd, info, "registry-add", "failed", "7", "child-nonzero"),
                pass_fds=(fd,), capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(symlink_result.returncode, 0)
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_writer_enforces_stage_status_reason_child_combinations(self):
        valid = {
            "schema": 1,
            "event": "collision-loader-prelaunch-setup",
            "stage": "registry-readback",
            "status": "success",
            "child_status": 0,
            "reason": "setup-only-complete",
        }
        self.assertEqual(
            WRITER.validate_record(valid),
            b'{"schema":1,"event":"collision-loader-prelaunch-setup",'
            b'"stage":"registry-readback","status":"success",'
            b'"child_status":0,"reason":"setup-only-complete"}\n',
        )
        profile_failure = {
            **valid,
            "stage": "profile-attestation",
            "status": "failed",
            "child_status": None,
            "reason": "child-status-unavailable",
        }
        self.assertTrue(WRITER.validate_record(profile_failure).endswith(b"\n"))
        for category in (
            "source-path-refused",
            "source-open-refused",
            "source-identity-refused",
            "source-hash-refused",
            "selected-profile-refused",
            "loader-compile-refused",
            "command-status-unavailable",
        ):
            protocol_failure = {
                **valid,
                "stage": "profile-attestation",
                "status": "failed",
                "child_status": None,
                "reason": category,
            }
            self.assertTrue(WRITER.validate_record(protocol_failure).endswith(b"\n"))
        for phase in (
            "telemetry-sensitive-fd-boundary",
            "telemetry-source-authentication",
            "telemetry-publisher-execution",
        ):
            phase_failure = {
                **valid,
                "stage": "profile-attestation",
                "status": "failed",
                "child_status": None,
                "reason": phase,
            }
            with self.assertRaises(ValueError):
                WRITER.validate_record(phase_failure)
        for impossible_reason, impossible_child in (
            ("prefix-missing", 0),
            ("registry-add-failed", None),
            ("staging-preconditions-failed", 17),
            ("setup-only-complete", 0),
        ):
            impossible = {
                **valid,
                "stage": "profile-attestation",
                "status": "failed" if impossible_reason != "setup-only-complete" else "success",
                "child_status": impossible_child,
                "reason": impossible_reason,
            }
            with self.assertRaises(ValueError):
                WRITER.validate_record(impossible)
        for reason in (
            "registry-query-empty",
            "registry-query-oversize",
            "registry-query-decode-format",
            "registry-query-row-count",
            "registry-query-name-type",
            "registry-query-value-mismatch",
            "registry-query-traversal",
            "registry-query-transport-cleanup-failed",
        ):
            diagnostic_failure = {
                **valid,
                "status": "failed",
                "child_status": None,
                "reason": reason,
            }
            self.assertTrue(WRITER.validate_record(diagnostic_failure).endswith(b"\n"))
        legacy_failure = {
            **valid,
            "status": "failed",
            "child_status": None,
            "reason": "registry-query-empty-or-oversize",
        }
        with self.assertRaises(ValueError):
            WRITER.validate_record(legacy_failure)
        self.assertTrue(WRITER.validate_legacy_record(legacy_failure).endswith(b"\n"))
        invalid = [
            {**valid, "stage": "prefix-initialization"},
            {**valid, "child_status": 1},
            {**valid, "reason": "setup-complete"},
            {**valid, "status": "failed", "reason": "child-nonzero", "child_status": 0},
            {**valid, "status": "failed", "reason": "child-status-unavailable", "child_status": 125},
            {**valid, "stage": "staging-preconditions", "reason": "setup-only-complete", "child_status": 0},
        ]
        for record in invalid:
            with self.assertRaises(ValueError):
                WRITER.validate_record(record)

    def test_writer_rejects_legacy_combined_reason_without_creating_artifact(self):
        temporary, root, runtime, capture = self.dirs()
        fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            info = os.fstat(fd)
            legacy = {
                "schema": 1,
                "event": "collision-loader-prelaunch-setup",
                "stage": "registry-readback",
                "status": "failed",
                "child_status": None,
                "reason": "registry-query-empty-or-oversize",
            }
            legacy_payload = WRITER.validate_legacy_record(legacy)
            self.assertEqual(
                WRITER.validate_legacy_record(json.loads(legacy_payload)),
                legacy_payload,
            )
            result = subprocess.run(
                self.writer_args(
                    fd, info, "registry-readback", "failed", "null",
                    "registry-query-empty-or-oversize",
                ),
                pass_fds=(fd,), capture_output=True, text=True, check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(capture / WRITER.ARTIFACT_NAME in capture.iterdir())
            self.assertEqual(list(capture.iterdir()), [])
        finally:
            os.close(fd)
            temporary.cleanup()

    def test_writer_readback_rejects_same_inode_mutation(self):
        temporary, root, runtime, capture = self.dirs()
        fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        original_open = WRITER.os.open
        mutated = False

        def mutate_on_read(path, flags, *args, **kwargs):
            nonlocal mutated
            result = original_open(path, flags, *args, **kwargs)
            if (
                not mutated
                and path == WRITER.ARTIFACT_NAME
                and (flags & os.O_ACCMODE) == os.O_RDONLY
            ):
                mutated = True
                replacement_fd = original_open(
                    path, os.O_WRONLY | os.O_NOFOLLOW, dir_fd=kwargs["dir_fd"]
                )
                try:
                    size = os.fstat(result).st_size
                    os.write(replacement_fd, b"X" * size)
                finally:
                    os.close(replacement_fd)
            return result

        WRITER.os.open = mutate_on_read
        try:
            info = os.fstat(fd)
            with self.assertRaises(ValueError):
                WRITER.write_record(
                    fd, info.st_dev, info.st_ino, "registry-readback", "success", 0,
                    "setup-only-complete",
                )
            self.assertTrue(mutated)
        finally:
            WRITER.os.open = original_open
            os.close(fd)
            temporary.cleanup()

    def test_writer_readback_rejects_namespace_substitution(self):
        temporary, root, runtime, capture = self.dirs()
        fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        original_open = WRITER.os.open
        substituted = False

        def substitute_on_read(path, flags, *args, **kwargs):
            nonlocal substituted
            if (
                not substituted
                and path == WRITER.ARTIFACT_NAME
                and (flags & os.O_ACCMODE) == os.O_RDONLY
            ):
                substituted = True
                directory_fd = kwargs["dir_fd"]
                os.unlink(path, dir_fd=directory_fd)
                replacement_fd = original_open(
                    path,
                    os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
                    0o600,
                    dir_fd=directory_fd,
                )
                try:
                    os.write(replacement_fd, b"replacement")
                finally:
                    os.close(replacement_fd)
            return original_open(path, flags, *args, **kwargs)

        WRITER.os.open = substitute_on_read
        try:
            info = os.fstat(fd)
            with self.assertRaises(ValueError):
                WRITER.write_record(
                    fd, info.st_dev, info.st_ino, "registry-readback", "success", 0,
                    "setup-only-complete",
                )
            self.assertTrue(substituted)
        finally:
            WRITER.os.open = original_open
            os.close(fd)
            temporary.cleanup()

    def test_registry_validator_rejects_wrong_rows_duplicate_and_oversize(self):
        expected = "Z:\\overlay\\"
        cases = [
            "",
            "installed path    REG_SZ    Z:\\other\\\n",
            "installed path    REG_EXPAND_SZ    " + expected + "\n",
            "installed path2   REG_SZ    " + expected + "\n",
            "installed path    REG_SZ    " + expected + "\ninstalled path    REG_SZ    " + expected + "\n",
            "x" * 65_537,
        ]
        for value in cases:
            result = subprocess.run(
                ["python3", str(VALIDATOR_PATH), expected],
                input=value.encode("ascii"), capture_output=True, check=False,
            )
            self.assertNotEqual(result.returncode, 0, repr(value[:80]))
        valid = subprocess.run(
            ["python3", str(VALIDATOR_PATH), expected],
            input=("HKEY_TEST\n    installed path    REG_SZ    " + expected + "\n").encode("ascii"),
            capture_output=True, check=False,
        )
        self.assertEqual(valid.returncode, 0, valid.stderr)

    def test_registry_validator_uses_bounded_privacy_preserving_statuses(self):
        expected = "Z:\\overlay\\"
        cases = [
            (b"", VALIDATOR.STATUS_EMPTY),
            (b"x" * (VALIDATOR.MAX_QUERY_BYTES + 1), VALIDATOR.STATUS_OVERSIZE),
            (b"\xff", VALIDATOR.STATUS_DECODE_FORMAT),
            (b"installed path    REG_SZ\n", VALIDATOR.STATUS_DECODE_FORMAT),
            (b"HKEY_TEST\n", VALIDATOR.STATUS_ROW_COUNT),
            (
                ("installed path    REG_SZ    " + expected + "\n"
                 "installed path    REG_SZ    " + expected + "\n").encode("ascii"),
                VALIDATOR.STATUS_ROW_COUNT,
            ),
            (b"wrong path    REG_SZ    Z:\\overlay\\\n", VALIDATOR.STATUS_NAME_TYPE),
            (b"installed path    REG_EXPAND_SZ    Z:\\overlay\\\n", VALIDATOR.STATUS_NAME_TYPE),
            (b"installed path    REG_SZ    Z:\\other\\\n", VALIDATOR.STATUS_VALUE_MISMATCH),
            (b"installed path    REG_SZ    Z:\\..\\overlay\\\n", VALIDATOR.STATUS_TRAVERSAL),
        ]
        for query, expected_status in cases:
            result = subprocess.run(
                ["python3", str(VALIDATOR_PATH), expected],
                input=query, capture_output=True, check=False,
            )
            self.assertEqual(result.returncode, expected_status, query[:80])
            self.assertEqual(result.stderr, b"", query[:80])

        valid_utf16 = ("HKEY_TEST\r\n    installed path    REG_SZ    "
                       + expected + "\r\n").encode("utf-16le")
        result = subprocess.run(
            ["python3", str(VALIDATOR_PATH), expected],
            input=valid_utf16, capture_output=True, check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def helper_script(self, runtime, capture, fake, *, setup_only: bool):
        prefix = runtime / "compatdata" / "pfx"
        overlay = runtime / "game-overlay"
        overlay.mkdir(mode=0o700)
        fake_profile = runtime.parent / "fake-profile.py"
        fake_profile.write_text(
            "import os, subprocess, sys\n"
            "diagnostic_fd = os.environ.pop('OGC_PROFILE_DIAGNOSTIC_FD', None)\n"
            "if diagnostic_fd is not None:\n"
            "    marker = (b'profile-status=attested\\n' if sys.argv[1:] == ['--verify-only'] else b'profile-status=profile-attested\\n')\n"
            "    os.write(int(diagnostic_fd), marker)\n"
            "    os.close(int(diagnostic_fd))\n"
            f"raise SystemExit(subprocess.run([{str(fake)!r}, *sys.argv[1:]], check=False).returncode)\n",
            encoding="ascii",
        )
        fake_profile.chmod(0o700)
        runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        runtime_info = os.fstat(runtime_fd)
        capture_info = os.fstat(capture_fd)
        lines = [
            f"source {shlex.quote(str(LIFECYCLE))}",
            f"source {shlex.quote(str(RUNNER_LIFECYCLE))}",
            "trap - EXIT INT TERM",
            f"source {shlex.quote(str(HELPER))}",
            f"project_root={shlex.quote(str(ROOT))}",
            f"prelaunch_setup_writer={shlex.quote(str(WRITER_PATH))}",
            f"prelaunch_setup_writer_sha256={hashlib.sha256(WRITER_PATH.read_bytes()).hexdigest()}",
            f"registry_query_validator={shlex.quote(str(ROOT / 'tools' / 'validate_collision_registry_query.py'))}",
            f"registry_transport_tool={shlex.quote(str(ROOT / 'tools' / 'run_collision_registry_transport.py'))}",
            f"profile_attestor={shlex.quote(str(fake_profile))}",
            f"expected_profile_attestor_sha256={hashlib.sha256(fake_profile.read_bytes()).hexdigest()}",
            f"expected_registry_transport_sha256={hashlib.sha256(TRANSPORT_PATH.read_bytes()).hexdigest()}",
            f"expected_registry_validator_sha256={hashlib.sha256(VALIDATOR_PATH.read_bytes()).hexdigest()}",
            "registry_transport_timeout_args=()",
            f"capture_directory_fd={capture_fd}",
            f"capture_directory_device={capture_info.st_dev}",
            f"capture_directory_inode={capture_info.st_ino}",
            f"runtime_directory_fd={runtime_fd}",
            f'OBSERVER_SENSITIVE_FDS="{runtime_fd} {capture_fd}"',
            "export OBSERVER_SENSITIVE_FDS",
            f"prefix_pfx={shlex.quote(str(prefix))}",
            f"proton_bin={shlex.quote(str(fake))}",
            f"proton_env=(env WINEPREFIX={shlex.quote(str(prefix))})",
            "windows_overlay='Z:\\overlay\\'",
            f"prelaunch_setup_only={'1' if setup_only else '0'}",
            "observer_collision_prelaunch_prefix_init",
            "prefix_status=$?",
            "if [[ $prefix_status == 0 ]]; then observer_collision_prelaunch_registry_and_stage; registry_status=$?; else registry_status=99; fi",
            "printf 'statuses:%s:%s\\n' \"$prefix_status\" \"$registry_status\"",
            "trap - EXIT INT TERM",
        ]
        return "\n".join(lines), runtime_fd, capture_fd, prefix, overlay

    def test_prefix_init_uses_explicit_zero_cmd_argv(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        argv_log = root / "prefix-argv.log"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "{\n"
            "    printf 'argc=%s\\n' \"$#\"\n"
            "    for argument in \"$@\"; do printf '<%s>\\n' \"$argument\"; done\n"
            f"}} >> {shlex.quote(str(argv_log))}\n"
            "mkdir -p \"$WINEPREFIX/drive_c\"\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then\n"
            "    printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"\n"
            "fi\n"
            "exit 0\n",
            encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:0", result.stdout)
            self.assertEqual(
                argv_log.read_text(encoding="ascii").splitlines()[:7],
                [
                    "argc=6",
                    "<run>",
                    "<cmd.exe>",
                    "</d>",
                    "</s>",
                    "</c>",
                    "<exit /b 0>",
                ],
            )
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def staging_fixture(self, root: pathlib.Path, fault: str = ""):
        """Build a small offline-only source/overlay for the staging boundary."""
        source_game = root / "source-game"
        (source_game / "Data" / "meshes").mkdir(parents=True, mode=0o700)
        (source_game / "Data" / "Grass").mkdir(mode=0o700)
        (source_game / "Data" / "SKSE").mkdir(mode=0o700)
        (source_game / "SkyrimSE.exe").write_bytes(b"fixture-exe")
        (source_game / "PrecacheGrass.txt").write_bytes(b"must-not-link")
        (source_game / "Data" / "meshes" / "tree.nif").write_bytes(b"fixture-mesh")
        overlay = root / "game-overlay"
        (overlay / "Data" / "SKSE" / "Plugins").mkdir(parents=True, mode=0o700)
        prefix = root / "prefix"
        (prefix / "drive_c" / "users" / "steamuser").mkdir(parents=True, mode=0o700)
        plugin_source = root / "GrassOracle.dll"
        address_source = root / "versionlib.bin"
        (root / "fd-probe").write_bytes(b"fd-probe")
        plugin_source.write_bytes(b"fixture-plugin")
        address_source.write_bytes(b"fixture-address-library")
        fault_bin = root / "fault-bin"
        if fault:
            fault_bin.mkdir(mode=0o700)
            sentinel = "PRIVATE_STAGING_SENTINEL"
            if fault in {"root-enumeration", "data-enumeration"}:
                find_mode = "root" if fault == "root-enumeration" else "data"
                (fault_bin / "find").write_text(
                    "#!/usr/bin/env bash\n"
                    f"printf '%s\\n' {sentinel!r} >&2\n"
                    + ("if [[ \"$1\" != */Data ]]; then exit 73; fi\n"
                       if find_mode == "root" else
                       "if [[ \"$1\" == */Data ]]; then exit 73; fi\n")
                    + "exec /usr/bin/find \"$@\"\n",
                    encoding="ascii",
                )
            elif fault in {"root-link", "data-link"}:
                (fault_bin / "ln").write_text(
                    "#!/usr/bin/env bash\n"
                    f"printf '%s\\n' {sentinel!r} >&2\n"
                    "exit 73\n",
                    encoding="ascii",
                )
                if fault == "root-link":
                    # The root enumerator skips Data, so this is the first
                    # and only link operation in the root pass.
                    (source_game / "root-file.bin").write_bytes(b"root")
            elif fault in {
                "plugin-copy", "address-copy", "config-copy", "sanitize", "log-reset"
            }:
                (fault_bin / "python3").write_text(
                    "#!/usr/bin/env bash\n"
                    f"printf '%s\\n' {sentinel!r} >&2\n"
                    f"if [[ \"{fault}\" == plugin-copy && \"$*\" == *GrassOracle.dll* ]]; then exit 105; fi\n"
                    f"if [[ \"{fault}\" == address-copy && \"$*\" == *versionlib* ]]; then exit 106; fi\n"
                    f"if [[ \"{fault}\" == config-copy && \"$*\" == *Skyrim.ini* ]]; then exit 109; fi\n"
                    f"if [[ \"{fault}\" == sanitize && \"$OGC_TEST_STAGE_FAULT\" == sanitize ]]; then exit 73; fi\n"
                    f"if [[ \"{fault}\" == log-reset && \"$OGC_TEST_STAGE_FAULT\" == log-reset ]]; then exit 73; fi\n"
                    f"exec {shlex.quote(shutil.which('python3') or 'python3')} \"$@\"\n",
                    encoding="ascii",
                )
            elif fault == "source-mutation":
                (fault_bin / "python3").write_text(
                    "#!/usr/bin/env bash\n"
                    f"printf '%s\\n' {sentinel!r} >&2\n"
                    "printf '%s' source-mutated > \"$9\"\n"
                    f"exec {shlex.quote(shutil.which('python3') or 'python3')} \"$@\"\n",
                    encoding="ascii",
                )
            elif fault in {
                "identity", "identity-al", "regular-destination", "regular-al",
                "plugins-directory-substitution",
                "config-directory", "source-symlink", "source-hash", "identity-mismatch",
                "overlay-directory-substitution", "data-directory-substitution",
                "prefix-documents-substitution", "prefix-ini-substitution",
            }:
                if fault == "identity-mismatch":
                    (fault_bin / "sha256sum").write_text(
                        "#!/usr/bin/env bash\n"
                        "if [[ \"$1\" == *GrassOracle.dll ]]; then printf '%064d  %s\\n' 0 \"$1\"; else exec /usr/bin/sha256sum \"$@\"; fi\n",
                        encoding="ascii",
                    )
            else:
                raise AssertionError(f"unknown staging fixture fault: {fault}")
            for command in fault_bin.iterdir():
                command.chmod(0o700)
        if fault == "identity":
            # A pre-existing symlink must be refused before its outside target
            # can be modified. The typed result is plugin-copy failure.
            outside = root / "outside-plugin.bin"
            outside.write_bytes(b"outside-before")
            (overlay / "Data" / "SKSE" / "Plugins" / "GrassOracle.dll").symlink_to(outside)
        if fault == "identity-al":
            outside = root / "outside-address.bin"
            outside.write_bytes(b"outside-address-before")
            (overlay / "Data" / "SKSE" / "Plugins" / "versionlib-1-6-1170-0.bin").symlink_to(outside)
        if fault == "regular-destination":
            (overlay / "Data" / "SKSE" / "Plugins" / "GrassOracle.dll").write_bytes(b"existing-before")
        if fault == "regular-al":
            (overlay / "Data" / "SKSE" / "Plugins" / "versionlib-1-6-1170-0.bin").write_bytes(b"existing-address-before")
        if fault == "plugins-directory-substitution":
            plugins = overlay / "Data" / "SKSE" / "Plugins"
            replacement = root / "replacement-plugins"
            replacement.mkdir(mode=0o700)
            plugins.rmdir()
            plugins.symlink_to(replacement, target_is_directory=True)
        if fault == "source-symlink":
            outside_source = root / "outside-source.dll"
            outside_source.write_bytes(b"outside-source")
            plugin_source.unlink()
            plugin_source.symlink_to(outside_source)
        if fault == "root-enumeration":
            shutil.rmtree(source_game)
            source_game.write_bytes(b"not-a-directory")
        if fault == "data-enumeration":
            data_dir = source_game / "Data"
            for child in sorted(data_dir.iterdir()):
                if child.is_dir():
                    shutil.rmtree(child)
                else:
                    child.unlink()
            data_dir.rmdir()
            data_dir.write_bytes(b"not-a-directory")
        if fault == "root-link":
            (overlay / "SkyrimSE.exe").write_bytes(b"existing-root-entry")
        if fault == "data-link":
            (overlay / "Data" / "meshes").write_bytes(b"existing-data-entry")
        if fault == "config-directory":
            (prefix / "drive_c" / "users" / "steamuser" / "Documents" / "My Games").parent.mkdir(parents=True, mode=0o700)
            (prefix / "drive_c" / "users" / "steamuser" / "Documents" / "My Games").write_bytes(b"not-a-directory")
        if fault == "sanitize":
            (overlay / "Data" / "SKSE" / "Plugins" / "GrassControl.ini").write_bytes(b"must-not-remove")
        if fault == "log-reset":
            outside_log = root / "outside-log.txt"
            outside_log.write_bytes(b"outside-log-before")
            ini_skse = prefix / "drive_c" / "users" / "steamuser" / "Documents" / "My Games" / "Skyrim.INI" / "SKSE"
            ini_skse.mkdir(parents=True, mode=0o700)
            (ini_skse / "GrassOracle.log").symlink_to(outside_log)
        if fault == "overlay-directory-substitution":
            outside = root / "outside-overlay"
            outside.mkdir(mode=0o700)
            shutil.rmtree(overlay)
            overlay.symlink_to(outside, target_is_directory=True)
        if fault == "data-directory-substitution":
            outside = root / "outside-data"
            outside.mkdir(mode=0o700)
            shutil.rmtree(overlay / "Data")
            (overlay / "Data").symlink_to(outside, target_is_directory=True)
        if fault == "prefix-documents-substitution":
            outside = root / "outside-documents"
            outside.mkdir(mode=0o700)
            documents = prefix / "drive_c" / "users" / "steamuser" / "Documents"
            documents.symlink_to(outside, target_is_directory=True)
        if fault == "prefix-ini-substitution":
            outside = root / "outside-ini"
            outside.mkdir(mode=0o700)
            documents = prefix / "drive_c" / "users" / "steamuser" / "Documents"
            my_games = documents / "My Games"
            my_games.mkdir(parents=True, mode=0o700)
            (my_games / "Skyrim.INI").symlink_to(outside, target_is_directory=True)
        return source_game, overlay, plugin_source, address_source, prefix, fault_bin

    def run_staging_fixture(self, root: pathlib.Path, fault: str = "",
                            publish_setup: bool = False,
                            staging_only: bool = False,
                            cleanup_status: int = 0,
                            retention_status: int = 0,
                            failing_writer: bool = False):
        source_game, overlay, plugin_source, address_source, prefix, fault_bin = self.staging_fixture(root, fault)
        self.last_staging_paths = (source_game, overlay, plugin_source, address_source)
        writer_path = WRITER_PATH
        if failing_writer:
            writer_path = root / "failing-prelaunch-writer.py"
            writer_path.write_text("raise SystemExit(73)\n", encoding="ascii")
            writer_path.chmod(0o700)
        gamescope_sentinel = root / "gamescope-sentinel"
        fake_gamescope = root / "fake-gamescope"
        fake_launcher = root / "fake-headless-launcher"
        fake_gamescope.write_text(
            f"#!/usr/bin/env bash\nprintf '%s\\n' launched > {shlex.quote(str(gamescope_sentinel))}\n",
            encoding="ascii",
        )
        fake_launcher.write_text(
            f"#!/usr/bin/env bash\nprintf '%s\\n' launched > {shlex.quote(str(gamescope_sentinel))}\n",
            encoding="ascii",
        )
        fake_gamescope.chmod(0o700)
        fake_launcher.chmod(0o700)
        prefix_fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY)
        prefix_info = os.fstat(prefix_fd)
        script = "\n".join([
            "source " + shlex.quote(str(LIFECYCLE)),
            "source " + shlex.quote(str(RUNNER_LIFECYCLE)),
            "trap - EXIT INT TERM",
            "source " + shlex.quote(str(HELPER)),
            f"exec {{runtime_directory_fd}}<{shlex.quote(str(root))}",
            "observer_register_sensitive_fd \"$runtime_directory_fd\"",
            f"runtime_directory_device={root.stat().st_dev}",
            f"runtime_directory_inode={root.stat().st_ino}",
            f"exec {{capture_directory_fd}}<{shlex.quote(str(root))}",
            f"capture_directory_device={root.stat().st_dev}",
            f"capture_directory_inode={root.stat().st_ino}",
            f"exec {{staging_probe_fd}}<{shlex.quote(str(root / 'fd-probe'))}",
            "observer_register_sensitive_fd \"$staging_probe_fd\"",
            f"prefix_directory_fd={prefix_fd}",
            "observer_register_sensitive_fd \"$prefix_directory_fd\"",
            "prefix_directory_device=" + str(prefix_info.st_dev),
            "prefix_directory_inode=" + str(prefix_info.st_ino),
            "OBSERVER_SENSITIVE_FDS=\"$runtime_directory_fd $staging_probe_fd $prefix_directory_fd $capture_directory_fd\"",
            "export OBSERVER_SENSITIVE_FDS",
            f"gamescope_bin={shlex.quote(str(fake_gamescope))}",
            f"headless_fixture_launcher={shlex.quote(str(fake_launcher))}",
            f"STAGING_CLEANUP_STATUS={cleanup_status}",
            f"STAGING_RETENTION_STATUS={retention_status}",
            f"if [[ {1 if staging_only else 0} == 1 ]]; then",
            "  OBSERVER_NATIVE_OUTCOME_ENABLED=1",
            "  runner_final_success=0",
            "  observer_native_outcome_set_progress launch launch-failed",
            "fi",
            f"project_root={shlex.quote(str(ROOT))}",
            f"source_game={shlex.quote(str(source_game))}",
            f"overlay_game={shlex.quote(str(overlay))}",
            f"overlay_plugin={shlex.quote(str(overlay / 'Data/SKSE/Plugins/GrassOracle.dll'))}",
            f"overlay_address_library={shlex.quote(str(overlay / 'Data/SKSE/Plugins/versionlib-1-6-1170-0.bin'))}",
            f"plugin_source={shlex.quote(str(plugin_source))}",
            f"address_library_source={shlex.quote(str(address_source))}",
            "plugin_source_hash_before=$(sha256sum \"$plugin_source\" | cut -d' ' -f1)",
            "if [[ " + shlex.quote(fault) + " == source-hash ]]; then plugin_source_hash_before=" + "0" * 64 + "; fi",
            "actual_address_library_hash=$(sha256sum \"$address_library_source\" | cut -d' ' -f1)",
            f"export PATH={shlex.quote(str(fault_bin))}:$PATH" if fault in {"plugin-copy", "address-copy", "config-copy", "source-mutation", "identity-mismatch"} else ":",
            f"OGC_TEST_STAGE_FAULT={shlex.quote(fault)}",
            "export OGC_TEST_STAGE_FAULT",
            "observer_collision_stage_overlay",
            "stage_status=$?",
            f"if [[ {1 if publish_setup else 0} == 1 ]]; then",
            "  if [[ \"$stage_status\" == 0 ]]; then",
            "    prelaunch_setup_writer=" + shlex.quote(str(writer_path)),
            "    prelaunch_setup_writer_sha256=" + hashlib.sha256(writer_path.read_bytes()).hexdigest(),
            "    observer_collision_prelaunch_success staging-preconditions setup-complete; setup_status=$?",
            "  else",
            "    prelaunch_setup_writer=" + shlex.quote(str(writer_path)),
            "    prelaunch_setup_writer_sha256=" + hashlib.sha256(writer_path.read_bytes()).hexdigest(),
            "    staging_reason=staging-preconditions-failed",
            "    if mapped_reason=$(observer_collision_staging_reason_for_status \"$stage_status\"); then staging_reason=$mapped_reason; fi",
            "    observer_collision_prelaunch_fail staging-preconditions null \"$staging_reason\"; setup_status=$?",
            "  fi",
            "fi",
            f"if [[ {1 if staging_only else 0} == 1 ]]; then",
            "  if [[ \"$stage_status\" != 0 || \"${setup_status:-1}\" != 0 ]]; then",
            "    if [[ \"${OBSERVER_PRELAUNCH_SETUP_ERROR:-}\" != \"\" ]]; then",
            "      native_outcome_writer=" + shlex.quote(str(ROOT / "tools" / "write_collision_native_outcome.py")),
            "      native_outcome_writer_sha256=" + hashlib.sha256((ROOT / "tools" / "write_collision_native_outcome.py").read_bytes()).hexdigest(),
            "      observer_write_native_outcome \"${setup_status:-1}\" 0 0; native_status=$?",
            "      printf 'staging-only-publication-status:%s:%s\\n' \"${setup_status:-1}\" \"$native_status\"",
            "    fi",
            "    printf 'staging-only-status:125:native-enabled:%s:final:%s\\n' \"$OBSERVER_NATIVE_OUTCOME_ENABLED\" \"$runner_final_success\"",
            "    exit \"${setup_status:-125}\"",
            "  fi",
            "  observer_runner_cleanup() { printf 'staging-event:cleanup\\n'; return \"${STAGING_CLEANUP_STATUS:-0}\"; }",
            "  observer_finalize_runtime_root_retained() { printf 'staging-event:retention\\n'; return \"${STAGING_RETENTION_STATUS:-0}\"; }",
            "  OBSERVER_NATIVE_OUTCOME_ENABLED=1",
            "  runner_final_success=0",
            "  observer_complete_collision_staging_only; staging_only_status=$?",
            "  printf 'staging-only-status:%s:native-enabled:%s:final:%s\\n' \"$staging_only_status\" \"$OBSERVER_NATIVE_OUTCOME_ENABLED\" \"$runner_final_success\"",
            "  exit \"$staging_only_status\"",
            "fi",
            "stage_reason=staging-preconditions-failed",
            "if mapped_reason=$(observer_collision_staging_reason_for_status \"$stage_status\"); then stage_reason=$mapped_reason; fi",
            "printf 'stage-status:%s:%s\\n' \"$stage_status\" \"$stage_reason\"",
            "set -u",
            "if [[ \"$stage_status\" == 0 ]]; then printf 'parent-consumers:%s:%s\\n' \"$(sha256sum \"$overlay_plugin\" | cut -d' ' -f1)\" \"$(sha256sum \"$overlay_address_library\" | cut -d' ' -f1)\"; fi",
            f"if [[ {1 if publish_setup else 0} == 1 && \"$stage_status\" != 0 ]]; then",
            "  native_outcome_writer=" + shlex.quote(str(ROOT / "tools" / "write_collision_native_outcome.py")),
            "  native_outcome_writer_sha256=" + hashlib.sha256((ROOT / "tools" / "write_collision_native_outcome.py").read_bytes()).hexdigest(),
            "  OBSERVER_NATIVE_OUTCOME_ENABLED=1",
            "  runner_final_success=0",
            "  observer_native_outcome_set_progress launch launch-failed",
            "  observer_write_native_outcome 1 0 0; native_status=$?",
            "fi",
        ])
        try:
            return self.run_shell(script, (prefix_fd,))
        finally:
            os.close(prefix_fd)

    def test_staging_success_preserves_exact_copy_hashes_and_parent_paths(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            result = self.run_staging_fixture(root)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("stage-status:0:staging-preconditions-failed", result.stdout)
            self.assertIn(
                "parent-consumers:"
                + hashlib.sha256(b"fixture-plugin").hexdigest()
                + ":"
                + hashlib.sha256(b"fixture-address-library").hexdigest(),
                result.stdout,
            )
            _, overlay, _, _ = self.last_staging_paths
            self.assertTrue((overlay / "Data" / "Grass").is_dir())
            self.assertFalse((overlay / "Data" / "Grass").is_symlink())
            self.assertFalse((overlay / "PrecacheGrass.txt").exists())
            self.assertFalse((overlay / "Data" / "SKSE" / "Plugins" / "NGIO-NG.dll").exists())
            self.assertEqual(
                (pathlib.Path(temporary) / "prefix" / "drive_c" / "users" /
                 "steamuser" / "Documents" / "My Games" /
                 "Skyrim Special Edition" / "Skyrim.ini").read_bytes(),
                (ROOT / "config/test/Skyrim.ini").read_bytes(),
            )
            self.assertEqual(result.stderr, "")

    def test_controlled_model_staging_chains_to_authenticated_setup_without_launch(self):
        """Exercise the real controlled-model child and setup publisher offline."""
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            capture = root / "capture"
            runtime.mkdir(mode=0o700)
            capture.mkdir(mode=0o700)
            (runtime / "game-overlay" / "Data").mkdir(parents=True, mode=0o700)
            source = root / "controlled-model.nif"
            source.write_bytes(b"public controlled-model fixture")
            source.chmod(0o600)
            setup_sentinel = root / "launch-sentinel"
            runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
            capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
            runtime_info = os.fstat(runtime_fd)
            capture_info = os.fstat(capture_fd)
            script = "\n".join([
                f"source {shlex.quote(str(LIFECYCLE))}",
                f"source {shlex.quote(str(RUNNER_LIFECYCLE))}",
                f"source {shlex.quote(str(HELPER))}",
                "trap - EXIT INT TERM",
                f"runtime_directory_fd={runtime_fd}",
                f"runtime_directory_device={runtime_info.st_dev}",
                f"runtime_directory_inode={runtime_info.st_ino}",
                f"capture_directory_fd={capture_fd}",
                f"capture_directory_device={capture_info.st_dev}",
                f"capture_directory_inode={capture_info.st_ino}",
                f"controlled_trace_source={shlex.quote(str(source))}",
                f"controlled_trace_hash={hashlib.sha256(source.read_bytes()).hexdigest()}",
                "controlled_trace_mode=0",
                "controlled_model_stage_mode=1",
                f"setup_sentinel={shlex.quote(str(setup_sentinel))}",
                "OBSERVER_SENSITIVE_FDS=\"$runtime_directory_fd $capture_directory_fd\"",
                "export OBSERVER_SENSITIVE_FDS",
                f"project_root={shlex.quote(str(ROOT))}",
                f"prelaunch_setup_writer={shlex.quote(str(WRITER_PATH))}",
                f"prelaunch_setup_writer_sha256={hashlib.sha256(WRITER_PATH.read_bytes()).hexdigest()}",
                "stage_status=0",
                "observer_collision_stage_controlled_model || stage_status=\"$?\"",
                "setup_status=0",
                "if [[ \"$stage_status\" == 0 ]]; then",
                "  observer_collision_prelaunch_success staging-preconditions setup-complete || setup_status=\"$?\"",
                "else",
                "  setup_status=1",
                "fi",
                "printf 'controlled-status:%s:%s:%s:fds:%s:%s\\n' \"$stage_status\" \"$setup_status\" \"${OBSERVER_PRELAUNCH_SETUP_ERROR:-none}\" \"$(test -e /proc/self/fd/$runtime_directory_fd; echo $?)\" \"$(test -e /proc/self/fd/$capture_directory_fd; echo $?)\"",
                "trap - EXIT INT TERM",
            ])
            try:
                result = self.run_shell(script, (runtime_fd, capture_fd))
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("controlled-status:0:0:none:fds:0:0", result.stdout)
                staged = runtime / "game-overlay" / "Data" / "meshes" / "landscape" / "trees" / "treepineforest05.nif"
                self.assertEqual(staged.read_bytes(), source.read_bytes())
                setup = json.loads((capture / WRITER.ARTIFACT_NAME).read_text(encoding="ascii"))
                self.assertEqual(
                    (setup["stage"], setup["status"], setup["reason"]),
                    ("staging-preconditions", "success", "setup-complete"),
                )
                self.assertFalse(setup_sentinel.exists())
                self.assertNotIn("controlled-model", result.stdout + result.stderr)
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)

    def test_full_mode_shaped_staging_success_publishes_setup_before_runtime(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            result = self.run_staging_fixture(root, publish_setup=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("stage-status:0:staging-preconditions-failed", result.stdout)
            setup = json.loads((root / WRITER.ARTIFACT_NAME).read_text(encoding="ascii"))
            self.assertEqual(setup["stage"], "staging-preconditions")
            self.assertEqual(setup["status"], "success")
            self.assertEqual(setup["reason"], "setup-complete")
            self.assertFalse((root / "NativeRunOutcome.json").exists())
            self.assertNotIn("PRIVATE_STAGING_SENTINEL", result.stdout + result.stderr)

    def test_staging_only_publishes_setup_then_proves_cleanup_before_retention(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            result = self.run_staging_fixture(
                root, publish_setup=True, staging_only=True,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("staging-event:cleanup", result.stdout)
            self.assertIn("staging-event:retention", result.stdout)
            self.assertLess(
                result.stdout.index("staging-event:cleanup"),
                result.stdout.index("staging-event:retention"),
            )
            self.assertIn("staging-only-status:0:native-enabled:0:final:1", result.stdout)
            self.assertFalse((root / "NativeRunOutcome.json").exists())
            self.assertFalse((root / "gamescope-sentinel").exists())
            setup = json.loads((root / WRITER.ARTIFACT_NAME).read_text(encoding="ascii"))
            self.assertEqual(
                (setup["stage"], setup["status"], setup["reason"]),
                ("staging-preconditions", "success", "setup-complete"),
            )

    def test_staging_only_cannot_complete_without_successful_setup_record(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            result = self.run_staging_fixture(root, staging_only=True)
            self.assertEqual(result.returncode, 125, result.stderr)
            self.assertIn("staging-only-status:125:native-enabled:1:final:0", result.stdout)
            self.assertFalse((root / "NativeRunOutcome.json").exists())
            self.assertFalse((root / "gamescope-sentinel").exists())

    def test_staging_only_refuses_cleanup_or_retention_failure(self):
        for cleanup_status, retention_status, expected in (
            (1, 0, "staging-event:cleanup"),
            (0, 1, "staging-event:retention"),
        ):
            with self.subTest(cleanup_status=cleanup_status, retention_status=retention_status), tempfile.TemporaryDirectory() as temporary:
                result = self.run_staging_fixture(
                    pathlib.Path(temporary), publish_setup=True,
                    staging_only=True, cleanup_status=cleanup_status,
                    retention_status=retention_status,
                )
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertIn(expected, result.stdout)
                self.assertIn("staging-only-status", result.stdout)
                self.assertFalse((pathlib.Path(temporary) / "NativeRunOutcome.json").exists())

    def test_staging_only_publisher_failure_is_typed_and_not_success(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            result = self.run_staging_fixture(
                root, publish_setup=True, staging_only=True, failing_writer=True,
            )
            self.assertEqual(result.returncode, 125, result.stderr)
            self.assertIn("staging-only-publication-status:125:0", result.stdout)
            outcome = json.loads((root / "NativeRunOutcome.json").read_text(encoding="ascii"))
            self.assertEqual(outcome["stage"], "launch")
            self.assertEqual(outcome["reason"], "telemetry-publisher-execution-failed")
            self.assertEqual(outcome["body_status"], 125)
            self.assertFalse((root / WRITER.ARTIFACT_NAME).exists())

    def test_staging_failure_with_successful_setup_publication_stays_launch_failed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            result = self.run_staging_fixture(root, "plugin-copy", publish_setup=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("stage-status:105:staging-plugin-copy-failed", result.stdout)
            setup = json.loads((root / WRITER.ARTIFACT_NAME).read_text(encoding="ascii"))
            self.assertEqual(setup["status"], "failed")
            self.assertEqual(setup["stage"], "staging-preconditions")
            self.assertEqual(setup["reason"], "staging-plugin-copy-failed")
            outcome = json.loads((root / "NativeRunOutcome.json").read_text(encoding="ascii"))
            self.assertEqual(outcome["stage"], "launch")
            self.assertEqual(outcome["reason"], "launch-failed")
            self.assertEqual(outcome["body_status"], 1)

    def test_staging_failures_are_bounded_typed_and_private_silent(self):
        expected = {
            "root-enumeration": (101, "staging-root-link-enumeration-failed"),
            "root-link": (102, "staging-root-link-failed"),
            "data-enumeration": (103, "staging-data-link-enumeration-failed"),
            "data-link": (104, "staging-data-link-failed"),
            "plugin-copy": (105, "staging-plugin-copy-failed"),
            "address-copy": (106, "staging-address-library-copy-failed"),
            "identity": (105, "staging-plugin-copy-failed"),
            "identity-al": (106, "staging-address-library-copy-failed"),
            "regular-destination": (105, "staging-plugin-copy-failed"),
            "regular-al": (106, "staging-address-library-copy-failed"),
            "plugins-directory-substitution": (105, "staging-plugin-copy-failed"),
            "overlay-directory-substitution": (102, "staging-root-link-failed"),
            "data-directory-substitution": (104, "staging-data-link-failed"),
            "prefix-documents-substitution": (109, "staging-config-directory-failed"),
            "prefix-ini-substitution": (109, "staging-config-directory-failed"),
            "source-symlink": (105, "staging-plugin-copy-failed"),
            "source-hash": (105, "staging-plugin-copy-failed"),
            "source-mutation": (105, "staging-plugin-copy-failed"),
            "identity-mismatch": (107, "staging-staged-identity-hash-mismatch"),
            "sanitize": (108, "staging-sanitization-failed"),
            "config-directory": (109, "staging-config-directory-failed"),
            "config-copy": (109, "staging-config-directory-failed"),
            "log-reset": (110, "staging-log-reset-failed"),
        }
        for fault, (status, reason) in expected.items():
            with self.subTest(fault=fault), tempfile.TemporaryDirectory() as temporary:
                result = self.run_staging_fixture(pathlib.Path(temporary), fault)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f"stage-status:{status}:{reason}", result.stdout)
                self.assertNotIn("PRIVATE_STAGING_SENTINEL", result.stdout)
                self.assertNotIn("PRIVATE_STAGING_SENTINEL", result.stderr)

    def test_staging_status_mapper_and_writer_reject_unknown_or_impossible(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            script = "\n".join([
                "source " + shlex.quote(str(HELPER)),
                "if observer_collision_staging_reason_for_status 99; then exit 1; fi",
                "printf 'unknown-status-fail-closed\\n'",
            ])
            result = self.run_shell(script)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "unknown-status-fail-closed\n")
            self.assertEqual(result.stderr, "")
            fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            try:
                info = os.fstat(fd)
                for reason in (
                    "staging-root-link-failed",
                    "staging-data-link-failed",
                    "staging-plugin-copy-failed",
                    "staging-address-library-copy-failed",
                    "staging-staged-identity-hash-mismatch",
                    "staging-sanitization-failed",
                    "staging-config-directory-failed",
                    "staging-log-reset-failed",
                ):
                    record = {
                        "schema": 1,
                        "event": "collision-loader-prelaunch-setup",
                        "stage": "staging-preconditions",
                        "status": "failed",
                        "child_status": None,
                        "reason": reason,
                    }
                    self.assertTrue(WRITER.validate_record(record).endswith(b"\n"))
                for impossible in (
                    {"child_status": 0, "reason": "staging-plugin-copy-failed"},
                    {"child_status": None, "reason": "prefix-missing"},
                    {"child_status": 125, "reason": "staging-preconditions-failed"},
                ):
                    record = {
                        "schema": 1,
                        "event": "collision-loader-prelaunch-setup",
                        "stage": "staging-preconditions",
                        "status": "failed",
                        **impossible,
                    }
                    with self.assertRaises(ValueError):
                        WRITER.validate_record(record)
                published = subprocess.run(
                    self.writer_args(
                        fd, info, "staging-preconditions", "failed", "null",
                        "staging-plugin-copy-failed",
                    ),
                    pass_fds=(fd,), capture_output=True, text=True, check=False,
                )
                self.assertEqual(published.returncode, 0, published.stderr)
                artifact_text = (root / WRITER.ARTIFACT_NAME).read_text(encoding="ascii")
                self.assertNotIn("PRIVATE_STAGING_SENTINEL", artifact_text)
                self.assertEqual(
                    json.loads(artifact_text)["reason"], "staging-plugin-copy-failed"
                )
            finally:
                os.close(fd)

    def test_copy_refusals_leave_existing_names_and_outside_sentinels_unchanged(self):
        for fault in (
            "identity", "identity-al", "regular-destination", "regular-al",
            "plugins-directory-substitution",
            "overlay-directory-substitution", "data-directory-substitution",
            "prefix-documents-substitution", "prefix-ini-substitution",
            "source-symlink", "log-reset",
        ):
            with self.subTest(fault=fault), tempfile.TemporaryDirectory() as temporary:
                root = pathlib.Path(temporary)
                result = self.run_staging_fixture(root, fault)
                self.assertEqual(result.returncode, 0, result.stderr)
                expected_status = (
                    "stage-status:106:staging-address-library-copy-failed"
                    if fault in {"identity-al", "regular-al"}
                    else {
                        "overlay-directory-substitution": "stage-status:102:staging-root-link-failed",
                        "data-directory-substitution": "stage-status:104:staging-data-link-failed",
                        "prefix-documents-substitution": "stage-status:109:staging-config-directory-failed",
                        "prefix-ini-substitution": "stage-status:109:staging-config-directory-failed",
                        "log-reset": "stage-status:110:staging-log-reset-failed",
                    }.get(fault, "stage-status:105:staging-plugin-copy-failed")
                )
                self.assertIn(expected_status, result.stdout)
                _, overlay, _, _ = self.last_staging_paths
                destination = overlay / "Data" / "SKSE" / "Plugins" / "GrassOracle.dll"
                if fault == "identity":
                    outside = root / "outside-plugin.bin"
                    self.assertTrue(destination.is_symlink())
                    self.assertEqual(destination.resolve(), outside)
                    self.assertEqual(outside.read_bytes(), b"outside-before")
                elif fault == "identity-al":
                    outside = root / "outside-address.bin"
                    address_destination = destination.parent / "versionlib-1-6-1170-0.bin"
                    self.assertTrue(address_destination.is_symlink())
                    self.assertEqual(address_destination.resolve(), outside)
                    self.assertEqual(outside.read_bytes(), b"outside-address-before")
                elif fault == "regular-destination":
                    self.assertTrue(destination.is_file())
                    self.assertFalse(destination.is_symlink())
                    self.assertEqual(destination.read_bytes(), b"existing-before")
                elif fault == "regular-al":
                    address_destination = destination.parent / "versionlib-1-6-1170-0.bin"
                    self.assertTrue(address_destination.is_file())
                    self.assertFalse(address_destination.is_symlink())
                    self.assertEqual(address_destination.read_bytes(), b"existing-address-before")
                elif fault == "plugins-directory-substitution":
                    self.assertTrue((overlay / "Data" / "SKSE" / "Plugins").is_symlink())
                    self.assertFalse(destination.exists())
                elif fault == "overlay-directory-substitution":
                    self.assertTrue(overlay.is_symlink())
                    self.assertEqual((root / "outside-overlay").read_bytes() if
                                     (root / "outside-overlay").is_file() else
                                     list((root / "outside-overlay").iterdir()), [])
                elif fault == "data-directory-substitution":
                    self.assertTrue((overlay / "Data").is_symlink())
                    self.assertEqual(list((root / "outside-data").iterdir()), [])
                elif fault == "prefix-documents-substitution":
                    documents = root / "prefix" / "drive_c" / "users" / "steamuser" / "Documents"
                    self.assertTrue(documents.is_symlink())
                    self.assertEqual(list((root / "outside-documents").iterdir()), [])
                elif fault == "prefix-ini-substitution":
                    ini = root / "prefix" / "drive_c" / "users" / "steamuser" / "Documents" / "My Games" / "Skyrim.INI"
                    self.assertTrue(ini.is_symlink())
                    self.assertEqual(list((root / "outside-ini").iterdir()), [])
                elif fault == "log-reset":
                    log = root / "prefix" / "drive_c" / "users" / "steamuser" / "Documents" / "My Games" / "Skyrim.INI" / "SKSE" / "GrassOracle.log"
                    self.assertTrue(log.is_symlink())
                    self.assertEqual((root / "outside-log.txt").read_bytes(), b"outside-log-before")
                else:
                    outside = root / "outside-source.dll"
                    self.assertTrue((root / "GrassOracle.dll").is_symlink())
                    self.assertEqual(outside.read_bytes(), b"outside-source")

    def test_fake_prefix_failure_publishes_stage_and_does_not_stage(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text("#!/usr/bin/env bash\nexit 17\n", encoding="ascii")
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=False
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:1:99", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "prefix-initialization")
            self.assertEqual(record["status"], "failed")
            self.assertEqual(record["child_status"], 17)
            self.assertEqual(record["reason"], "child-nonzero")
            self.assertFalse((overlay / "Data").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_fake_setup_only_success_runs_add_and_readback_without_staging(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
            "printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:0", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record, {
                "schema": 1,
                "event": "collision-loader-prelaunch-setup",
                "stage": "registry-readback",
                "status": "success",
                "child_status": 0,
                "reason": "setup-only-complete",
            })
            self.assertTrue(prefix.is_dir())
            self.assertFalse((overlay / "Data").exists())
            self.assertFalse((prefix / "drive_c" / "ogc-registry").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_shell_maps_validator_statuses_without_persisting_query_text(self):
        expected_reasons = {
            3: "registry-query-empty",
            4: "registry-query-decode-format",
            5: "registry-query-row-count",
            6: "registry-query-name-type",
            7: "registry-query-value-mismatch",
            8: "registry-query-traversal",
            9: "registry-query-oversize",
            10: "registry-readback-failed",
        }
        for validator_status, expected_reason in expected_reasons.items():
            temporary, root, runtime, capture = self.dirs()
            fake_proton = root / "fake-proton"
            fake_proton.write_text(
                "#!/usr/bin/env bash\n"
                "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
                "printf '%s\\n' 'private-query-value-must-not-be-retained' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
                "exit 0\n", encoding="ascii",
            )
            fake_proton.chmod(0o700)
            fake_validator = root / "fake-validator.py"
            fake_validator.write_text(
                "class ValidationFailure(Exception):\n"
                f"    status = {validator_status}\n"
                "def validate_query_bytes(data, expected):\n"
                "    raise ValidationFailure()\n",
                encoding="ascii",
            )
            script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                runtime, capture, fake_proton, setup_only=True
            )
            script = script.replace(
                f"registry_query_validator={shlex.quote(str(VALIDATOR_PATH))}",
                f"registry_query_validator={shlex.quote(str(fake_validator))}",
            )
            script = script.replace(
                f"expected_registry_validator_sha256={hashlib.sha256(VALIDATOR_PATH.read_bytes()).hexdigest()}",
                f"expected_registry_validator_sha256={hashlib.sha256(fake_validator.read_bytes()).hexdigest()}",
            )
            try:
                result = self.run_shell(script, (runtime_fd, capture_fd))
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("statuses:0:1", result.stdout)
                artifact_text = (capture / WRITER.ARTIFACT_NAME).read_text(
                    encoding="ascii"
                )
                record = json.loads(artifact_text)
                self.assertEqual(record["reason"], expected_reason)
                self.assertIsNone(record["child_status"])
                self.assertNotIn("private-query-value", artifact_text)
                self.assertNotIn("private-query-value", result.stdout)
                self.assertNotIn("private-query-value", result.stderr)
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
                temporary.cleanup()

    def test_real_validator_over_cap_precedence_is_stable(self):
        for _ in range(3):
            temporary, root, runtime, capture = self.dirs()
            fake = root / "fake-proton"
            fake.write_text(
                "#!/usr/bin/env bash\n"
                "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
                "head -c 1048576 /dev/zero > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; exit 141; fi\n"
                "exit 0\n", encoding="ascii",
            )
            fake.chmod(0o700)
            script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                runtime, capture, fake, setup_only=True
            )
            try:
                result = self.run_shell(script, (runtime_fd, capture_fd))
                self.assertEqual(result.returncode, 0, result.stderr)
                record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
                self.assertEqual(record["reason"], "registry-query-oversize")
                self.assertIsNone(record["child_status"])
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
                temporary.cleanup()

    def test_over_cap_preserves_nonvalidator_producer_outcomes_without_reading(self):
        cases = ((17, "child-nonzero"), (125, "child-status-unavailable"))
        for producer_status, expected_reason in cases:
            temporary, root, runtime, capture = self.dirs()
            fake = root / "fake-proton"
            fake.write_text(
                "#!/usr/bin/env bash\n"
                "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
                f"head -c 1048576 /dev/zero > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; exit {producer_status}; fi\n"
                "exit 0\n", encoding="ascii",
            )
            fake.chmod(0o700)
            script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                runtime, capture, fake, setup_only=True
            )
            try:
                result = self.run_shell(script, (runtime_fd, capture_fd))
                self.assertEqual(result.returncode, 0, result.stderr)
                record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
                self.assertEqual(record["reason"], expected_reason)
                self.assertFalse((prefix / "drive_c" / "ogc-registry").exists())
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
                temporary.cleanup()

    def test_over_cap_timeout_preserves_timeout_without_bounded_read(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env python3\n"
            "import os, sys, time\n"
            "if 'cmd.exe' in ' '.join(sys.argv):\n"
            "    os.makedirs(os.path.join(os.environ['WINEPREFIX'], 'drive_c'), exist_ok=True)\n"
            "if 'query-installed-path.cmd' in ' '.join(sys.argv):\n"
            "    path = os.path.join(os.environ['WINEPREFIX'], 'drive_c', 'ogc-registry', 'installed-path-query.txt')\n"
            "    os.makedirs(os.path.dirname(path), exist_ok=True)\n"
            "    with open(path, 'wb') as stream: stream.write(b'\\0' * 1048576)\n"
            "    time.sleep(1)\n",
            encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        script = script.replace(
            "registry_transport_timeout_args=()",
            "registry_transport_timeout_args=(--timeout-seconds 0.01)",
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["reason"], "child-status-unavailable")
            self.assertFalse((prefix / "drive_c" / "ogc-registry").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_real_validator_empty_pipeline_maps_empty_only_with_clean_producer(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then exit 0; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["reason"], "registry-query-empty")
            self.assertIsNone(record["child_status"])
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_simultaneous_query_failures_use_conservative_precedence(self):
        cases = [
            (0, 3, "registry-query-empty", None),
            (0, 9, "registry-query-oversize", None),
            (141, 9, "registry-query-oversize", None),
            (141, 0, "child-nonzero", 141),
            (141, 3, "child-nonzero", 141),
            (17, 3, "child-nonzero", 17),
            (125, 3, "child-status-unavailable", None),
            (141, 4, "child-nonzero", 141),
            (0, 4, "registry-query-decode-format", None),
        ]
        for producer_status, validator_status, reason, child_status in cases:
            temporary, root, runtime, capture = self.dirs()
            fake = root / "fake-proton"
            fake.write_text(
                "#!/usr/bin/env bash\n"
                "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
                f"printf '%s' 'producer-data' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; exit {producer_status}; fi\n"
                "exit 0\n", encoding="ascii",
            )
            fake.chmod(0o700)
            fake_validator = root / "fake-validator.py"
            if validator_status == 0:
                validator_source = "def validate_query_bytes(data, expected):\n    return None\n"
            else:
                validator_source = (
                    "class ValidationFailure(Exception):\n"
                    f"    status = {validator_status}\n"
                    "def validate_query_bytes(data, expected):\n"
                    "    raise ValidationFailure()\n"
                )
            fake_validator.write_text(validator_source, encoding="ascii")
            script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                runtime, capture, fake, setup_only=True
            )
            script = script.replace(
                f"registry_query_validator={shlex.quote(str(VALIDATOR_PATH))}",
                f"registry_query_validator={shlex.quote(str(fake_validator))}",
            )
            script = script.replace(
                f"expected_registry_validator_sha256={hashlib.sha256(VALIDATOR_PATH.read_bytes()).hexdigest()}",
                f"expected_registry_validator_sha256={hashlib.sha256(fake_validator.read_bytes()).hexdigest()}",
            )
            try:
                result = self.run_shell(script, (runtime_fd, capture_fd))
                self.assertEqual(result.returncode, 0, result.stderr)
                record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
                self.assertEqual(record["reason"], reason)
                self.assertEqual(record["child_status"], child_status)
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
                temporary.cleanup()

    def test_fake_registry_value_mismatch_maps_through_real_validator(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
            "printf '%s\\n' 'installed path    REG_SZ    Z:\\wrong\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:1", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "registry-readback")
            self.assertEqual(record["reason"], "registry-query-value-mismatch")
            self.assertIsNone(record["child_status"])
            self.assertNotIn("wrong", (capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertFalse((overlay / "Data").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_transport_timeout_is_typed_without_external_launch(self):
        original_run = TRANSPORT.subprocess.run

        def timeout(*args, **kwargs):
            raise subprocess.TimeoutExpired(kwargs.get("args", args[0] if args else ""), 1)

        TRANSPORT.subprocess.run = timeout
        try:
            self.assertEqual(
                TRANSPORT.run_producer(
                    "project-owned-fake-proton", profile_digest="0" * 64
                ),
                ("profile-status-unavailable", None),
            )
        finally:
            TRANSPORT.subprocess.run = original_run

    def test_profile_wrapper_requires_marker_for_zero_and_nonzero_outcomes(self):
        for status in (0, 17, 125):
            with self.subTest(status=status):
                temporary, root, runtime, capture = self.dirs()
                profile = root / "profile.py"
                profile.write_text(
                    f"raise SystemExit({status})\n", encoding="ascii"
                )
                digest = hashlib.sha256(profile.read_bytes()).hexdigest()
                try:
                    self.assertEqual(
                        TRANSPORT.run_producer(
                            str(profile), profile_digest=digest, timeout_seconds=1
                        ),
                        ("profile-status-unavailable", None),
                    )
                finally:
                    temporary.cleanup()

    def test_duplicate_or_mismatched_profile_marker_cannot_authorize_child(self):
        payloads = (
            b"profile-status=profile-attested\nprofile-status=profile-attested\n",
            b"profile-status=attested\n",
            b"profile-status=unknown\n",
            b"profile-status=profile-attested\n" + b"X" * (TRANSPORT.MAX_PROTOCOL_BYTES + 1),
        )
        for payload in payloads:
            with self.subTest(payload=payload[:48]):
                temporary, root, runtime, capture = self.dirs()
                profile = root / "profile.py"
                profile.write_text(
                    "import os\n"
                    "fd = int(os.environ.pop('OGC_PROFILE_DIAGNOSTIC_FD'))\n"
                    f"os.write(fd, {payload!r})\n"
                    "os.close(fd)\n"
                    "raise SystemExit(0)\n",
                    encoding="ascii",
                )
                digest = hashlib.sha256(profile.read_bytes()).hexdigest()
                try:
                    self.assertEqual(
                        TRANSPORT.run_producer(
                            str(profile), profile_digest=digest, timeout_seconds=1
                        ),
                        ("profile-status-unavailable", None),
                    )
                finally:
                    temporary.cleanup()

    def test_missing_profile_proof_does_not_consume_registry_or_run_validator(self):
        temporary, root, runtime, capture = self.dirs()
        prefix = runtime / "compatdata" / "pfx"
        (prefix / "drive_c").mkdir(parents=True, mode=0o700)
        profile = root / "profile.py"
        profile.write_text("raise SystemExit(0)\n", encoding="ascii")
        validator_marker = root / "validator-ran"
        validator = root / "validator.py"
        validator.write_text(
            f"from pathlib import Path\nPath({str(validator_marker)!r}).write_text('ran')\n"
            "def validate_query_bytes(data, expected):\n    return None\n",
            encoding="ascii",
        )
        prefix_fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY)
        info = os.fstat(prefix_fd)
        args = types.SimpleNamespace(
            prefix_fd=str(prefix_fd),
            prefix_device=str(info.st_dev),
            prefix_inode=str(info.st_ino),
            proton=str(profile),
            validator_path=str(validator),
            expected_path="Z:\\overlay\\",
            validator_sha256=hashlib.sha256(validator.read_bytes()).hexdigest(),
            profile_attestor_sha256=hashlib.sha256(profile.read_bytes()).hexdigest(),
        )
        output = io.StringIO()
        try:
            with contextlib.redirect_stdout(output):
                self.assertEqual(TRANSPORT.run(args), 0)
            self.assertIn(
                "result=profile-status-unavailable;child_status=null;validator_status=null",
                output.getvalue(),
            )
            self.assertFalse(validator_marker.exists())
            self.assertFalse((prefix / "drive_c" / TRANSPORT.REGISTRY_DIRECTORY).exists())
        finally:
            os.close(prefix_fd)
            temporary.cleanup()

    def test_transport_cleanup_failure_is_status_only_and_fail_closed(self):
        temporary, root, runtime, capture = self.dirs()
        prefix = runtime / "compatdata" / "pfx"
        (prefix / "drive_c").mkdir(parents=True, mode=0o700)
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            f"if [[ \"$*\" == *query-installed-path.cmd* ]]; then printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > {shlex.quote(str(prefix / 'drive_c' / 'ogc-registry' / 'installed-path-query.txt'))}; fi\n"
            "exit 0\n",
            encoding="ascii",
        )
        fake.chmod(0o700)
        profile = root / "profile.py"
        profile.write_text(
            "import os, subprocess, sys\n"
            "diagnostic_fd = os.environ.pop('OGC_PROFILE_DIAGNOSTIC_FD')\n"
            "os.write(int(diagnostic_fd), b'profile-status=profile-attested\\n')\n"
            "os.close(int(diagnostic_fd))\n"
            "raise SystemExit(subprocess.run([os.environ['OGC_FAKE_PROTON'], *sys.argv[1:]], check=False).returncode)\n",
            encoding="ascii",
        )
        profile.chmod(0o700)
        prefix_fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY)
        info = os.fstat(prefix_fd)
        original_rmdir = TRANSPORT.os.rmdir
        output = io.StringIO()
        TRANSPORT.os.rmdir = lambda *args, **kwargs: (_ for _ in ()).throw(
            OSError("test cleanup refusal")
        )
        try:
            args = types.SimpleNamespace(
                prefix_fd=str(prefix_fd),
                prefix_device=str(info.st_dev),
                prefix_inode=str(info.st_ino),
                proton=str(profile),
                validator_path=str(VALIDATOR_PATH),
                expected_path="Z:\\overlay\\",
                validator_sha256=hashlib.sha256(VALIDATOR_PATH.read_bytes()).hexdigest(),
                profile_attestor_sha256=hashlib.sha256(profile.read_bytes()).hexdigest(),
            )
            previous_fake = os.environ.get("OGC_FAKE_PROTON")
            os.environ["OGC_FAKE_PROTON"] = str(fake)
            with contextlib.redirect_stdout(output):
                self.assertEqual(TRANSPORT.run(args), 0)
            if previous_fake is None:
                os.environ.pop("OGC_FAKE_PROTON", None)
            else:
                os.environ["OGC_FAKE_PROTON"] = previous_fake
            self.assertEqual(
                output.getvalue().strip(),
                "result=cleanup-failed;child_status=null;validator_status=null",
            )
            self.assertTrue((prefix / "drive_c" / "ogc-registry").is_dir())
            self.assertFalse(
                (prefix / "drive_c" / "ogc-registry" / TRANSPORT.QUERY_OUTPUT).exists()
            )
        finally:
            TRANSPORT.os.rmdir = original_rmdir
            os.close(prefix_fd)
            temporary.cleanup()

    def test_transport_cleanup_never_deletes_replaced_file(self):
        temporary, root, runtime, capture = self.dirs()
        drive = runtime / "drive_c"
        registry = drive / TRANSPORT.REGISTRY_DIRECTORY
        drive.mkdir(mode=0o700)
        registry.mkdir(mode=0o700)
        script = registry / TRANSPORT.QUERY_SCRIPT
        output = registry / TRANSPORT.QUERY_OUTPUT
        script.write_bytes(TRANSPORT.QUERY_SCRIPT_BYTES)
        output.write_bytes(b"query-bytes")
        script.chmod(0o600)
        output.chmod(0o600)
        drive_fd = os.open(drive, os.O_RDONLY | os.O_DIRECTORY)
        registry_fd = os.open(registry, os.O_RDONLY | os.O_DIRECTORY)
        try:
            drive_info = os.fstat(drive_fd)
            registry_info = os.fstat(registry_fd)
            script_info = os.stat(script, follow_symlinks=False)
            output_info = os.stat(output, follow_symlinks=False)
            script.unlink()
            script.write_bytes(b"replacement-query-script")
            script.chmod(0o600)
            self.assertFalse(
                TRANSPORT.cleanup_transport_directory(
                    drive_fd, registry_fd, drive_info, registry_info,
                    script_info, output_info,
                )
            )
            self.assertEqual(script.read_bytes(), b"replacement-query-script")
            self.assertTrue(registry.exists())
        finally:
            os.close(registry_fd)
            os.close(drive_fd)
            temporary.cleanup()

    def test_transport_cleanup_keeps_renamed_original_and_replacement_directory(self):
        temporary, root, runtime, capture = self.dirs()
        drive = runtime / "drive_c"
        registry = drive / TRANSPORT.REGISTRY_DIRECTORY
        drive.mkdir(mode=0o700)
        registry.mkdir(mode=0o700)
        script = registry / TRANSPORT.QUERY_SCRIPT
        output = registry / TRANSPORT.QUERY_OUTPUT
        script.write_bytes(TRANSPORT.QUERY_SCRIPT_BYTES)
        output.write_bytes(b"query-bytes")
        script.chmod(0o600)
        output.chmod(0o600)
        drive_fd = os.open(drive, os.O_RDONLY | os.O_DIRECTORY)
        registry_fd = os.open(registry, os.O_RDONLY | os.O_DIRECTORY)
        try:
            drive_info = os.fstat(drive_fd)
            registry_info = os.fstat(registry_fd)
            script_info = os.stat(script, follow_symlinks=False)
            output_info = os.stat(output, follow_symlinks=False)
            renamed = drive / "ogc-registry-renamed"
            registry.rename(renamed)
            (drive / TRANSPORT.REGISTRY_DIRECTORY).mkdir(mode=0o700)
            self.assertFalse(
                TRANSPORT.cleanup_transport_directory(
                    drive_fd, registry_fd, drive_info, registry_info,
                    script_info, output_info,
                )
            )
            self.assertTrue(renamed.is_dir())
            self.assertTrue((drive / TRANSPORT.REGISTRY_DIRECTORY).is_dir())
            self.assertFalse((renamed / TRANSPORT.QUERY_SCRIPT).exists())
            self.assertFalse((renamed / TRANSPORT.QUERY_OUTPUT).exists())
        finally:
            os.close(registry_fd)
            os.close(drive_fd)
            temporary.cleanup()

    def test_transport_rejects_noncanonical_proton_before_creating_transport(self):
        temporary, root, runtime, capture = self.dirs()
        prefix = runtime / "compatdata" / "pfx"
        (prefix / "drive_c").mkdir(parents=True, mode=0o700)
        real_proton = root / "fake-proton"
        real_proton.write_text("#!/usr/bin/env bash\nexit 0\n", encoding="ascii")
        real_proton.chmod(0o700)
        proton_link = root / "fake-proton-link"
        proton_link.symlink_to(real_proton)
        prefix_fd = os.open(prefix, os.O_RDONLY | os.O_DIRECTORY)
        info = os.fstat(prefix_fd)
        try:
            result = subprocess.run(
                [
                    "python3", str(TRANSPORT_PATH), str(prefix_fd),
                    str(info.st_dev), str(info.st_ino), str(proton_link),
                    str(VALIDATOR_PATH), "Z:\\overlay\\",
                ],
                pass_fds=(prefix_fd,), capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 2)
            self.assertNotIn("fake-proton-link", result.stderr)
            self.assertFalse((prefix / "drive_c" / TRANSPORT.REGISTRY_DIRECTORY).exists())
        finally:
            os.close(prefix_fd)
            temporary.cleanup()

    def test_authenticated_loader_rejects_wrong_transport_digest_before_payload_execution(self):
        temporary, root, runtime, capture = self.dirs()
        prefix = runtime / "compatdata" / "pfx"
        (prefix / "drive_c").mkdir(parents=True, mode=0o700)
        fake = root / "fake-proton"
        fake.write_text("#!/usr/bin/env bash\nexit 0\n", encoding="ascii")
        fake.chmod(0o700)
        try:
            with self.assertRaises(ValueError):
                TRANSPORT.load_verified_source(
                    str(TRANSPORT_PATH), "0" * 64, "registry transport"
                )
            self.assertFalse((prefix / "drive_c" / TRANSPORT.REGISTRY_DIRECTORY).exists())
        finally:
            temporary.cleanup()

    def test_strict_tool_hash_rejects_same_inode_same_size_mutation(self):
        temporary, root, runtime, capture = self.dirs()
        tool = root / "tool.py"
        tool.write_bytes(b"attested tool bytes\n")
        digest = hashlib.sha256(tool.read_bytes()).hexdigest()
        try:
            self.assertEqual(
                TRANSPORT.load_verified_source(str(tool), digest, "registry tool"),
                b"attested tool bytes\n",
            )
            # Mutate in place without changing device, inode, mode, or size;
            # the next authenticated acquisition must reject the digest.
            tool.write_bytes(b"changed tool bytes\n")
            with self.assertRaises(ValueError):
                TRANSPORT.load_verified_source(str(tool), digest, "registry tool")
        finally:
            temporary.cleanup()

    def test_strict_tool_size_cap_rejects_oversized_input(self):
        temporary, root, runtime, capture = self.dirs()
        tool = root / "oversized-tool.py"
        with tool.open("wb") as stream:
            stream.truncate(TRANSPORT.MAX_TOOL_BYTES + 1)
        try:
            with self.assertRaises(ValueError):
                TRANSPORT._source_identity(str(tool), "registry tool")
        finally:
            temporary.cleanup()

    def test_authenticated_loader_refuses_replacement_before_read_without_running_payload(self):
        temporary, root, runtime, capture = self.dirs()
        source = root / "transport.py"
        replacement = root / "replacement.py"
        marker = root / "payload-ran"
        source.write_bytes(b"trusted source bytes\n")
        replacement.write_text(
            f"from pathlib import Path\nPath({str(marker)!r}).write_text('ran')\n",
            encoding="ascii",
        )
        expected = hashlib.sha256(source.read_bytes()).hexdigest()
        original_open = TRANSPORT.os.open
        replaced = False

        def replace_before_acquisition(path, flags, *args, **kwargs):
            nonlocal replaced
            if path == str(source) and not replaced:
                replaced = True
                os.replace(replacement, source)
            return original_open(path, flags, *args, **kwargs)

        TRANSPORT.os.open = replace_before_acquisition
        try:
            with self.assertRaises((OSError, ValueError)):
                TRANSPORT.load_verified_source(str(source), expected, "transport")
        finally:
            TRANSPORT.os.open = original_open
            temporary.cleanup()
        self.assertTrue(replaced)
        self.assertFalse(marker.exists())

    def test_authenticated_loader_requires_no_follow_and_rejects_symlink(self):
        temporary, root, runtime, capture = self.dirs()
        source = root / "source.py"
        target = root / "target.py"
        source.write_bytes(b"verified source\n")
        expected = hashlib.sha256(source.read_bytes()).hexdigest()
        original_open = TRANSPORT.os.open
        observed_flags = []

        def record_flags(path, flags, *args, **kwargs):
            if path == str(source):
                observed_flags.append(flags)
            return original_open(path, flags, *args, **kwargs)

        TRANSPORT.os.open = record_flags
        try:
            self.assertEqual(
                TRANSPORT.load_verified_source(str(source), expected, "source"),
                b"verified source\n",
            )
        finally:
            TRANSPORT.os.open = original_open
        self.assertEqual(len(observed_flags), 1)
        self.assertTrue(observed_flags[0] & os.O_NOFOLLOW)
        self.assertTrue(observed_flags[0] & os.O_CLOEXEC)

        target.write_bytes(b"target\n")
        source.unlink()
        source.symlink_to(target)
        with self.assertRaises(ValueError):
            TRANSPORT.load_verified_source(str(source), expected, "source")
        temporary.cleanup()

    def test_validator_is_loaded_from_verified_bytes_before_top_level_execution(self):
        temporary, root, runtime, capture = self.dirs()
        validator = root / "validator.py"
        marker = root / "validator-ran"
        validator.write_text(
            f"from pathlib import Path\nPath({str(marker)!r}).write_text('ran')\n"
            "def validate_query_bytes(data, expected):\n"
            "    return None\n",
            encoding="ascii",
        )
        expected = hashlib.sha256(validator.read_bytes()).hexdigest()
        result = TRANSPORT.run_validator_source(
            str(validator), "0" * 64, "Z:\\overlay\\", b""
        )
        self.assertEqual(result, ("transport", None))
        self.assertFalse(marker.exists())
        self.assertEqual(
            TRANSPORT.run_validator_source(
                str(validator), expected, "Z:\\overlay\\", b""
            ),
            ("success", 0),
        )
        self.assertTrue(marker.exists())
        temporary.cleanup()

    def test_shell_rejects_malformed_or_oversized_transport_protocol(self):
        for payload in ("forged-protocol\n", "X" * 513):
            with self.subTest(payload_size=len(payload)):
                temporary, root, runtime, capture = self.dirs()
                fake = root / "fake-proton"
                fake.write_text(
                    "#!/usr/bin/env bash\n"
                    "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                    "exit 0\n", encoding="ascii",
                )
                fake.chmod(0o700)
                fake_transport = root / "fake-transport.py"
                fake_transport.write_text(
                    "import sys\n"
                    f"sys.stdout.write({payload!r})\n",
                    encoding="ascii",
                )
                script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                    runtime, capture, fake, setup_only=True
                )
                script = script.replace(
                    f"registry_transport_tool={shlex.quote(str(TRANSPORT_PATH))}",
                    f"registry_transport_tool={shlex.quote(str(fake_transport))}",
                )
                script = script.replace(
                    f"expected_registry_transport_sha256={hashlib.sha256(TRANSPORT_PATH.read_bytes()).hexdigest()}",
                    f"expected_registry_transport_sha256={hashlib.sha256(fake_transport.read_bytes()).hexdigest()}",
                )
                try:
                    result = self.run_shell(script, (runtime_fd, capture_fd))
                    self.assertEqual(result.returncode, 0, result.stderr)
                    record = json.loads(
                        (capture / WRITER.ARTIFACT_NAME).read_text(encoding="ascii")
                    )
                    self.assertEqual(record["reason"], "child-status-unavailable")
                    self.assertIsNone(record["child_status"])
                    self.assertNotIn("forged-protocol", result.stdout)
                    self.assertNotIn("forged-protocol", result.stderr)
                finally:
                    os.close(runtime_fd)
                    os.close(capture_fd)
                    temporary.cleanup()

    def test_collision_runner_binds_exact_selected_proton_profile_before_prefix_use(self):
        source = RUNNER.read_text(encoding="utf-8")
        self.assertNotIn("pgrep", source)
        self.assertIn('profile_attestor="${project_root}/tools/attest_selected_proton_profile.py"', source)
        self.assertIn('selected_proton_profile_id="ogc.selected-proton-10.0-5-input-v1"', source)
        self.assertIn('selected_proton_profile_sha256="e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"', source)
        for variable in (
            "OGC_SELECTED_PROTON_SCRIPT", "OGC_SELECTED_PROTON_WINESERVER",
            "OGC_SELECTED_PROTON_WINE64", "OGC_SELECTED_PROTON_NTDLL_UNIX",
            "OGC_SELECTED_PROTON_NTDLL_WINDOWS",
        ):
            self.assertIn(f"export {variable}=", source)
        self.assertIn('observer_collision_prelaunch_profile_attestor --verify-only', source)
        self.assertIn('expected_profile_attestor_sha256=', source)
        self.assertIn('overlay_plugins_directory_canonical="$(realpath -e --', source)
        self.assertIn('overlay_plugin="${overlay_plugins_directory}/GrassOracle.dll"', source)
        self.assertIn('overlay_address_library="${overlay_plugins_directory}/versionlib-1-6-1170-0.bin"', source)
        self.assertIn('overlay_plugins_directory_device="$(stat -Lc', source)
        self.assertIn('overlay_plugins_directory_inode="$(stat -Lc', source)
        self.assertNotIn('OGC_COLLISION_PROFILE_SOURCE_HELD', source)
        self.assertNotIn('OGC_COLLISION_PROFILE_FD', source)
        self.assertNotIn('expected_profile_attestor_source_sha256=', source)
        sha_constants = {
            "expected_profile_attestor_sha256": PROFILE_ATTESTOR_PATH,
            "expected_registry_transport_sha256": TRANSPORT_PATH,
            "expected_registry_validator_sha256": VALIDATOR_PATH,
        }
        for name, path in sha_constants.items():
            match = re.search(rf'^{name}="([0-9a-f]{{64}})"$', source, re.MULTILINE)
            self.assertIsNotNone(match, name)
            self.assertEqual(match.group(1), hashlib.sha256(path.read_bytes()).hexdigest(), name)
        helper_source = HELPER.read_text(encoding="utf-8")
        self.assertIn('os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)', helper_source)
        self.assertIn('os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC', helper_source)
        self.assertIn('os.open("game-overlay", DIRECTORY_FLAGS, dir_fd=runtime_fd)', helper_source)
        self.assertIn('os.open("Data", DIRECTORY_FLAGS, dir_fd=game_fd)', helper_source)
        self.assertIn('os.open("SKSE", DIRECTORY_FLAGS, dir_fd=data_fd)', helper_source)
        self.assertIn('os.open("Plugins", DIRECTORY_FLAGS, dir_fd=skse_fd)', helper_source)
        self.assertNotIn('cmake -E copy_if_different \\\n        "${plugin_source}"', helper_source)
        self.assertNotIn('cmake -E copy_if_different \\\n        "${address_library_source}"', helper_source)
        self.assertIn("observer_collision_prelaunch_profile_attestor \\\n            run cmd.exe /d /s /c 'exit /b 0'", helper_source)
        self.assertIn('observer_collision_prelaunch_profile_attestor \\\n        run reg.exe add', helper_source)
        self.assertIn('observer_collision_prelaunch_profile_attestor', helper_source)

    def test_shell_tool_attestation_rejects_path_namespace_substitution(self):
        temporary, root, runtime, capture = self.dirs()
        transport = root / "transport.py"
        validator = root / "validator.py"
        transport.write_bytes(TRANSPORT_PATH.read_bytes())
        validator.write_bytes(VALIDATOR_PATH.read_bytes())
        transport.chmod(0o644)
        validator.chmod(0o644)
        transport_fd = os.open(transport, os.O_RDONLY)
        validator_fd = os.open(validator, os.O_RDONLY)
        transport_info = os.fstat(transport_fd)
        validator_info = os.fstat(validator_fd)
        transport_hash = hashlib.sha256(transport.read_bytes()).hexdigest()
        validator_hash = hashlib.sha256(validator.read_bytes()).hexdigest()
        script = "\n".join([
            f"source {shlex.quote(str(LIFECYCLE))}",
            f"source {shlex.quote(str(HELPER))}",
            f"registry_transport_tool={shlex.quote(str(transport))}",
            f"registry_query_validator={shlex.quote(str(validator))}",
            f"registry_transport_fd={transport_fd}",
            f"registry_validator_fd={validator_fd}",
            f"registry_transport_device={transport_info.st_dev}",
            f"registry_transport_inode={transport_info.st_ino}",
            f"registry_validator_device={validator_info.st_dev}",
            f"registry_validator_inode={validator_info.st_ino}",
            f"expected_registry_transport_sha256={transport_hash}",
            f"expected_registry_validator_sha256={validator_hash}",
            "observer_collision_prelaunch_attest_registry_tools; first=$?",
            f"replacement={shlex.quote(str(root / 'replacement.py'))}",
            "printf 'replacement\\n' > \"$replacement\"",
            f"rm {shlex.quote(str(validator))}",
            f"ln -s {shlex.quote(str(root / 'replacement.py'))} {shlex.quote(str(validator))}",
            "observer_collision_prelaunch_attest_registry_tools; second=$?",
            "printf 'statuses:%s:%s\\n' \"$first\" \"$second\"",
        ])
        try:
            result = self.run_shell(script, (transport_fd, validator_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:1", result.stdout)
            self.assertTrue(validator.is_symlink())
        finally:
            os.close(validator_fd)
            os.close(transport_fd)
            temporary.cleanup()

    def test_profile_loader_has_no_cross_systemd_fd_dependency(self):
        temporary, root, runtime, capture = self.dirs()
        fd_log = root / "profile-fds.txt"
        profile = root / "profile.py"
        profile.write_text(
            "import os, pathlib\n"
            "diagnostic_fd = os.environ.pop('OGC_PROFILE_DIAGNOSTIC_FD')\n"
            "os.write(int(diagnostic_fd), b'profile-status=attested\\n')\n"
            "os.close(int(diagnostic_fd))\n"
            "entries = []\n"
            "for item in pathlib.Path('/proc/self/fd').glob('*'):\n"
            "    try:\n"
            "        entries.append(os.readlink(item))\n"
            "    except OSError:\n"
            "        pass\n"
            f"pathlib.Path({str(fd_log)!r}).write_text('\\n'.join(entries), encoding='ascii')\n"
            "raise SystemExit(0)\n",
            encoding="ascii",
        )
        profile.chmod(0o700)
        sentinel = root / "sentinel"
        sentinel.write_bytes(b"sentinel")
        sentinel_fd = os.open(sentinel, os.O_RDONLY)
        script = "\n".join([
            f"source {shlex.quote(str(LIFECYCLE))}",
            f"source {shlex.quote(str(HELPER))}",
            f"profile_attestor={shlex.quote(str(profile))}",
            f"expected_profile_attestor_sha256={hashlib.sha256(profile.read_bytes()).hexdigest()}",
            f"proton_bin={shlex.quote(str(profile))}",
            "proton_env=(env)",
            f"OBSERVER_SENSITIVE_FDS=\"{sentinel_fd}\"",
            "export OBSERVER_SENSITIVE_FDS",
            "observer_collision_prelaunch_profile_attestor --verify-only; rc=$?",
            "printf 'result:%s\\n' \"$rc\"",
        ])
        try:
            result = self.run_shell(script, (sentinel_fd,))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("result:0", result.stdout)
            self.assertTrue(fd_log.exists())
            inherited = fd_log.read_text(encoding="ascii")
            self.assertNotIn(str(sentinel), inherited)
        finally:
            os.close(sentinel_fd)
            temporary.cleanup()

    def test_profile_loader_passes_diagnostic_fd_through_hermetic_env(self):
        temporary, root, runtime, capture = self.dirs()
        profile = root / "profile.py"
        profile.write_text(
            "import os\n"
            "diagnostic_fd = int(os.environ.pop('OGC_PROFILE_DIAGNOSTIC_FD'))\n"
            "os.write(diagnostic_fd, b'profile-status=attested\\n')\n"
            "os.close(diagnostic_fd)\n"
            "raise SystemExit(0)\n",
            encoding="ascii",
        )
        profile.chmod(0o700)
        try:
            for env_executable in ("env", "/usr/bin/env"):
                with self.subTest(env_executable=env_executable):
                    script = "\n".join([
                        f"source {shlex.quote(str(LIFECYCLE))}",
                        f"source {shlex.quote(str(HELPER))}",
                        f"profile_attestor={shlex.quote(str(profile))}",
                        f"expected_profile_attestor_sha256={hashlib.sha256(profile.read_bytes()).hexdigest()}",
                        f"proton_bin={shlex.quote(str(profile))}",
                        f"proton_env=({env_executable} -i PATH=/usr/bin:/bin)",
                        'OBSERVER_SENSITIVE_FDS=""',
                        "export OBSERVER_SENSITIVE_FDS",
                        "observer_collision_prelaunch_profile_attestor --verify-only; rc=$?",
                        'printf "result:%s:%s\\n" "$rc" "${OBSERVER_COLLISION_PROFILE_PROTOCOL:-none}"',
                    ])
                    result = self.run_shell(script)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("result:0:profile-status=attested", result.stdout)
        finally:
            temporary.cleanup()

    def test_profile_attestation_failure_publishes_typed_artifact_before_prefix_use(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text("#!/usr/bin/env bash\nexit 17\n", encoding="ascii")
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        script = script.replace(
            f"expected_profile_attestor_sha256={hashlib.sha256((runtime.parent / 'fake-profile.py').read_bytes()).hexdigest()}",
            "expected_profile_attestor_sha256=" + "0" * 64,
        )
        profile_gate = "\n".join([
            "profile_attestation_status=0",
            "observer_collision_prelaunch_profile_attestor --verify-only || profile_attestation_status=\"$?\"",
            "if [[ \"$profile_attestation_status\" != 0 ]]; then",
            "  profile_attestation_child_status=null",
            "  profile_attestation_reason=child-status-unavailable",
            "  profile_attestation_telemetry_status=0",
            "  observer_collision_prelaunch_fail profile-attestation \"$profile_attestation_child_status\" \"$profile_attestation_reason\" || { profile_attestation_writer_status=\"$?\"; if [[ \"$profile_attestation_writer_status\" != 1 ]]; then profile_attestation_telemetry_status=\"$profile_attestation_writer_status\"; fi; }",
            "  printf 'profile-status:%s:%s\\n' \"$profile_attestation_status\" \"$profile_attestation_telemetry_status\"",
            "  exit \"$profile_attestation_telemetry_status\"",
            "fi",
        ])
        script = script.replace(
            "observer_collision_prelaunch_prefix_init",
            profile_gate + "\nobserver_collision_prelaunch_prefix_init",
            1,
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("profile-status:125:0", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text(encoding="ascii"))
            self.assertEqual(record["stage"], "profile-attestation")
            self.assertEqual(record["status"], "failed")
            self.assertIsNone(record["child_status"])
            self.assertEqual(record["reason"], "child-status-unavailable")
            self.assertFalse(prefix.exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_setup_telemetry_failure_is_distinct_from_launch_failure(self):
        temporary, root, runtime, capture = self.dirs()
        failing_writer = root / "failing-prelaunch-writer.py"
        failing_writer.write_text("raise SystemExit(73)\n", encoding="ascii")
        failing_writer.chmod(0o700)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            info = os.fstat(capture_fd)
            script = "\n".join([
                f"source {shlex.quote(str(LIFECYCLE))}",
                f"source {shlex.quote(str(RUNNER_LIFECYCLE))}",
                f"source {shlex.quote(str(HELPER))}",
                f"prelaunch_setup_writer={shlex.quote(str(failing_writer))}",
                f"prelaunch_setup_writer_sha256={hashlib.sha256(failing_writer.read_bytes()).hexdigest()}",
                f"native_outcome_writer={shlex.quote(str(ROOT / 'tools' / 'write_collision_native_outcome.py'))}",
                f"native_outcome_writer_sha256={hashlib.sha256((ROOT / 'tools' / 'write_collision_native_outcome.py').read_bytes()).hexdigest()}",
                f"capture_directory_fd={capture_fd}",
                f"capture_directory_device={info.st_dev}",
                f"capture_directory_inode={info.st_ino}",
                f"OBSERVER_SENSITIVE_FDS={capture_fd!r}",
                "export OBSERVER_SENSITIVE_FDS",
                "OBSERVER_NATIVE_OUTCOME_ENABLED=1",
                "runner_final_success=0",
                "cleanup() { return 0; }",
                "observer_finalize_runtime_root_retained() { return 0; }",
                "observer_native_outcome_set_progress launch launch-failed",
                "observer_collision_prelaunch_fail profile-attestation null child-status-unavailable || setup_status=\"$?\"",
                "observer_write_native_outcome 125 0 0",
                "trap - EXIT INT TERM",
                "printf 'statuses:%s:%s:%s\\n' \"${setup_status:-0}\" \"${OBSERVER_PRELAUNCH_SETUP_ERROR:-none}\" \"${OBSERVER_NATIVE_OUTCOME_STATUS}\"",
            ])
            result = self.run_shell(script, (capture_fd,))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:125:telemetry-publisher-execution:0", result.stdout)
            record = json.loads((capture / "NativeRunOutcome.json").read_text(encoding="ascii"))
            self.assertEqual(record["stage"], "launch")
            self.assertEqual(record["reason"], "telemetry-publisher-execution-failed")
            self.assertEqual(record["body_status"], 125)
            self.assertFalse((capture / WRITER.ARTIFACT_NAME).exists())
        finally:
            os.close(capture_fd)
            temporary.cleanup()

    def test_setup_publisher_source_authentication_failure_is_typed(self):
        temporary, root, runtime, capture = self.dirs()
        writer = root / "publisher.py"
        writer.write_text("raise SystemExit(73)\n", encoding="ascii")
        writer.chmod(0o700)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            info = os.fstat(capture_fd)
            script = "\n".join([
                f"source {shlex.quote(str(LIFECYCLE))}",
                f"source {shlex.quote(str(RUNNER_LIFECYCLE))}",
                f"source {shlex.quote(str(HELPER))}",
                f"prelaunch_setup_writer={shlex.quote(str(writer))}",
                "prelaunch_setup_writer_sha256=" + "0" * 64,
                f"native_outcome_writer={shlex.quote(str(ROOT / 'tools' / 'write_collision_native_outcome.py'))}",
                f"native_outcome_writer_sha256={hashlib.sha256((ROOT / 'tools' / 'write_collision_native_outcome.py').read_bytes()).hexdigest()}",
                f"capture_directory_fd={capture_fd}",
                f"capture_directory_device={info.st_dev}",
                f"capture_directory_inode={info.st_ino}",
                f"OBSERVER_SENSITIVE_FDS={capture_fd!r}",
                "export OBSERVER_SENSITIVE_FDS",
                "OBSERVER_NATIVE_OUTCOME_ENABLED=1",
                "runner_final_success=0",
                "observer_native_outcome_set_progress launch launch-failed",
                "observer_collision_prelaunch_success staging-preconditions setup-complete || setup_status=\"$?\"",
                "observer_write_native_outcome 125 0 0",
                "trap - EXIT INT TERM",
                "printf 'statuses:%s:%s:%s\\n' \"${setup_status:-0}\" \"${OBSERVER_PRELAUNCH_SETUP_ERROR:-none}\" \"${OBSERVER_NATIVE_OUTCOME_STATUS}\"",
            ])
            result = self.run_shell(script, (capture_fd,))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:125:telemetry-source-authentication:0", result.stdout)
            record = json.loads((capture / "NativeRunOutcome.json").read_text(encoding="ascii"))
            self.assertEqual(record["stage"], "launch")
            self.assertEqual(record["reason"], "telemetry-source-authentication-failed")
            self.assertEqual(record["body_status"], 125)
            self.assertFalse((capture / WRITER.ARTIFACT_NAME).exists())
        finally:
            os.close(capture_fd)
            temporary.cleanup()

    def test_authenticated_publisher_loader_reports_sensitive_fd_boundary_failure(self):
        temporary, root, runtime, capture = self.dirs()
        marker = root / "marker"
        source = self.authenticated_loader_source(root)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            info = os.fstat(capture_fd)
            script = "\n".join([
                f"source {shlex.quote(str(LIFECYCLE))}",
                f"source {shlex.quote(str(RUNNER_LIFECYCLE))}",
                "trap - EXIT INT TERM",
                f"capture_directory_fd={capture_fd}",
                f"capture_directory_device={info.st_dev}",
                f"capture_directory_inode={info.st_ino}",
                f"OBSERVER_SENSITIVE_FDS=\"{capture_fd} 9999999\"",
                "export OBSERVER_SENSITIVE_FDS",
                f"observer_exec_authenticated_python_source {shlex.quote(str(source))} {hashlib.sha256(source.read_bytes()).hexdigest()} {capture_fd} {shlex.quote(str(marker))} 9999999; rc=\"$?\"",
                "printf 'boundary:%s\\n' \"$rc\"",
            ])
            result = self.run_shell(script, (capture_fd,))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("boundary:120", result.stdout)
            self.assertFalse(marker.exists())
            self.assertNotIn("9999999", result.stderr)
        finally:
            os.close(capture_fd)
            temporary.cleanup()

    def test_profile_loader_protocol_publishes_source_refusal_without_paths(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text("#!/usr/bin/env bash\nexit 17\n", encoding="ascii")
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        script = script.replace(
            f"expected_profile_attestor_sha256={hashlib.sha256((runtime.parent / 'fake-profile.py').read_bytes()).hexdigest()}",
            "expected_profile_attestor_sha256=" + "0" * 64,
        )
        script = script.replace(
            "observer_collision_prelaunch_prefix_init",
            "observer_collision_prelaunch_prefix_init || prefix_status=\"$?\"; printf 'status:%s:%s\\n' \"$?\" \"${OBSERVER_COLLISION_PROFILE_PROTOCOL:-none}\"",
            1,
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("status:0:profile-status=source-hash-refused", result.stdout)
            artifact = capture / WRITER.ARTIFACT_NAME
            record = json.loads(artifact.read_text(encoding="ascii"))
            self.assertEqual(record["stage"], "profile-attestation")
            self.assertEqual(record["reason"], "source-hash-refused")
            self.assertIsNone(record["child_status"])
            self.assertNotIn(str(root), artifact.read_text(encoding="ascii"))
            self.assertNotIn("fake-proton", result.stdout + result.stderr)
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_profile_marker_is_required_before_prefix_success_for_each_child_status(self):
        for status in (0, 17, 125):
            with self.subTest(status=status):
                temporary, root, runtime, capture = self.dirs()
                fake = root / "fake-proton"
                fake.write_text("#!/usr/bin/env bash\nexit 0\n", encoding="ascii")
                fake.chmod(0o700)
                profile = root / "no-marker-profile.py"
                profile.write_text(
                    f"raise SystemExit({status})\n", encoding="ascii"
                )
                script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                    runtime, capture, fake, setup_only=True
                )
                old_profile = runtime.parent / "fake-profile.py"
                script = script.replace(
                    f"profile_attestor={shlex.quote(str(old_profile))}",
                    f"profile_attestor={shlex.quote(str(profile))}",
                ).replace(
                    f"expected_profile_attestor_sha256={hashlib.sha256(old_profile.read_bytes()).hexdigest()}",
                    f"expected_profile_attestor_sha256={hashlib.sha256(profile.read_bytes()).hexdigest()}",
                )
                try:
                    result = self.run_shell(script, (runtime_fd, capture_fd))
                    self.assertEqual(result.returncode, 0, result.stderr)
                    record = json.loads(
                        (capture / WRITER.ARTIFACT_NAME).read_text(encoding="ascii")
                    )
                    self.assertEqual(record["stage"], "profile-attestation")
                    self.assertEqual(record["reason"], "child-status-unavailable")
                    self.assertIsNone(record["child_status"])
                    self.assertFalse(prefix.exists())
                    self.assertFalse((overlay / "Data").exists())
                finally:
                    os.close(runtime_fd)
                    os.close(capture_fd)
                    temporary.cleanup()

    def test_registry_tool_attestor_does_not_spawn_untrusted_child(self):
        temporary, root, runtime, capture = self.dirs()
        fake_bin = root / "bin"
        fake_bin.mkdir(mode=0o700)
        fd_log = root / "registry-fds.txt"
        fake_python = fake_bin / "python3"
        fake_python.write_text(
            "#!/usr/bin/env bash\n"
            f"for fd in /proc/self/fd/*; do readlink \"$fd\"; done > {shlex.quote(str(fd_log))}\n"
            "exec /usr/bin/python3 \"$@\"\n",
            encoding="ascii",
        )
        fake_python.chmod(0o700)
        transport_fd = os.open(TRANSPORT_PATH, os.O_RDONLY)
        validator_fd = os.open(VALIDATOR_PATH, os.O_RDONLY)
        sentinel = root / "sentinel"
        sentinel.write_bytes(b"sentinel")
        sentinel_fd = os.open(sentinel, os.O_RDONLY)
        transport_info = os.fstat(transport_fd)
        validator_info = os.fstat(validator_fd)
        script = "\n".join([
            f"source {shlex.quote(str(LIFECYCLE))}",
            f"source {shlex.quote(str(HELPER))}",
            f"registry_transport_fd={transport_fd}",
            f"registry_validator_fd={validator_fd}",
            f"registry_transport_tool={shlex.quote(str(TRANSPORT_PATH))}",
            f"registry_query_validator={shlex.quote(str(VALIDATOR_PATH))}",
            f"expected_registry_transport_sha256={hashlib.sha256(TRANSPORT_PATH.read_bytes()).hexdigest()}",
            f"expected_registry_validator_sha256={hashlib.sha256(VALIDATOR_PATH.read_bytes()).hexdigest()}",
            f"OBSERVER_SENSITIVE_FDS=\"{transport_fd} {validator_fd} {sentinel_fd}\"",
            "export OBSERVER_SENSITIVE_FDS",
            f"PATH={shlex.quote(str(fake_bin))}:$PATH",
            "export PATH",
            "observer_collision_prelaunch_attest_registry_tools; rc=$?",
            f"printf 'result:%s:%s:%s\\n' \"$rc\" \"${{registry_transport_device:-}}\" \"${{registry_validator_device:-}}\"",
        ])
        try:
            result = self.run_shell(script, (transport_fd, validator_fd, sentinel_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("result:0:", result.stdout)
            self.assertFalse(fd_log.exists())
            self.assertNotIn(str(sentinel), result.stdout)
            self.assertNotIn(str(sentinel), result.stderr)
        finally:
            os.close(sentinel_fd)
            os.close(validator_fd)
            os.close(transport_fd)
            temporary.cleanup()

    def test_attested_profile_loader_closes_source_before_fake_proton(self):
        temporary, root, runtime, capture = self.dirs()
        fake_proton = root / "fake-proton"
        fd_log = root / "proton-fds.txt"
        fake_proton.write_text(
            "#!/usr/bin/env bash\n"
            f"for fd in /proc/self/fd/*; do readlink \"$fd\"; done > {shlex.quote(str(fd_log))}\n"
            "closed_fd=\"${OGC_EXPECT_CLOSED_FD:-}\"\n"
            "if [[ \"$closed_fd\" =~ ^[1-9][0-9]*$ && -e \"/proc/self/fd/$closed_fd\" ]]; then\n"
            f"    printf 'diagnostic-open\\n' >> {shlex.quote(str(fd_log))}\n"
            "else\n"
            f"    printf 'diagnostic-closed\\n' >> {shlex.quote(str(fd_log))}\n"
            "fi\n"
            "exit 0\n",
            encoding="ascii",
        )
        fake_proton.chmod(0o700)
        profile = root / "profile.py"
        profile.write_text(
            "import os, sys\n"
            "diagnostic_fd = os.environ.pop('OGC_PROFILE_DIAGNOSTIC_FD')\n"
            "os.environ['OGC_EXPECT_CLOSED_FD'] = diagnostic_fd\n"
            "os.write(int(diagnostic_fd), b'profile-status=profile-attested\\n')\n"
            "os.close(int(diagnostic_fd))\n"
            "def main(argv):\n"
            "    os.execv(os.environ['OGC_FAKE_PROTON'], [os.environ['OGC_FAKE_PROTON'], *argv])\n"
            "if __name__ == '__main__':\n"
            "    main(sys.argv[1:])\n",
            encoding="ascii",
        )
        profile.chmod(0o644)
        profile_fd = os.open(profile, os.O_RDONLY)
        sentinel = root / "sentinel"
        sentinel.write_bytes(b"sentinel")
        sentinel_fd = os.open(sentinel, os.O_RDONLY)
        info = os.fstat(profile_fd)
        digest = hashlib.sha256(profile.read_bytes()).hexdigest()
        try:
            os.environ["OGC_FAKE_PROTON"] = str(fake_proton)
            result = TRANSPORT.run_producer(
                str(profile),
                profile_digest=digest,
            )
            self.assertEqual(result, ("success", 0))
            inherited = fd_log.read_text(encoding="ascii")
            self.assertNotIn(str(profile), inherited)
            self.assertNotIn(str(sentinel), inherited)
            self.assertIn("diagnostic-closed", inherited)
        finally:
            os.environ.pop("OGC_FAKE_PROTON", None)
            os.close(sentinel_fd)
            os.close(profile_fd)
            temporary.cleanup()

    def test_profile_loader_refuses_symlink_before_profile_code_execution(self):
        temporary, root, runtime, capture = self.dirs()
        target = root / "profile-target.py"
        link = root / "profile-link.py"
        marker = root / "profile-ran"
        target.write_text(
            f"from pathlib import Path\nPath({str(marker)!r}).write_text('ran')\n",
            encoding="ascii",
        )
        link.symlink_to(target)
        digest = hashlib.sha256(target.read_bytes()).hexdigest()
        result = subprocess.run(
            [
                "python3", "-c", TRANSPORT.ATTESTED_PROFILE_LOADER,
                str(link), digest, "--verify-only",
            ], capture_output=True, text=True, check=False,
        )
        self.assertEqual(result.returncode, 125)
        self.assertFalse(marker.exists())
        temporary.cleanup()

    def test_authenticated_transport_validates_validator_source_path_and_digest(self):
        temporary, root, runtime, capture = self.dirs()
        validator = root / "validator.py"
        marker = root / "validator-marker"
        validator.write_text(
            f"from pathlib import Path\nPath({str(marker)!r}).write_text('ran')\n"
            "def validate_query_bytes(data, expected):\n"
            "    return None\n",
            encoding="ascii",
        )
        digest = hashlib.sha256(validator.read_bytes()).hexdigest()
        try:
            self.assertEqual(
                TRANSPORT.run_validator_source(
                    str(validator), digest, "Z:\\overlay\\", b""
                ),
                ("success", 0),
            )
            self.assertTrue(marker.exists())
            validator.write_text("raise SystemExit(7)\n", encoding="ascii")
            self.assertEqual(
                TRANSPORT.run_validator_source(
                    str(validator), digest, "Z:\\overlay\\", b""
                ),
                ("transport", None),
            )
        finally:
            temporary.cleanup()

    def test_query_producer_stderr_is_contained_at_pipeline_boundary(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        sentinel = "PRIVATE_PRODUCER_STDERR_SENTINEL"
        fd_leak_marker = root / "sensitive-fd-leak"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
            "for fd in $OBSERVER_SENSITIVE_FDS; do "
            f"if [[ \"$fd\" != \"$prefix_directory_fd\" && -e /proc/self/fd/$fd ]]; then touch {shlex.quote(str(fd_leak_marker))}; fi; "
            "done; "
            f"printf '%s\\n' '{sentinel}' >&2; "
            "printf '%s\\n' 'installed path    REG_SZ    Z:\\wrong\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertNotIn(sentinel, result.stdout)
            self.assertNotIn(sentinel, result.stderr)
            self.assertFalse(fd_leak_marker.exists())
            artifact = capture / WRITER.ARTIFACT_NAME
            self.assertNotIn(sentinel, artifact.read_text(encoding="ascii"))
            for retained in capture.rglob("*"):
                if retained.is_file():
                    self.assertNotIn(sentinel.encode("ascii"), retained.read_bytes())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_fixed_transport_rejects_output_or_script_replacement_and_cleans(self):
        for mode in ("output-missing", "output-symlink", "script-mutation"):
            with self.subTest(mode=mode):
                temporary, root, runtime, capture = self.dirs()
                outside = root / "outside-query"
                outside.write_bytes(b"private-query-value-must-not-escape\n")
                fake = root / "fake-proton"
                fake.write_text(
                    "#!/usr/bin/env bash\n"
                    "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                    "if [[ \"$*\" == *query-installed-path.cmd* ]]; then\n"
                    f"  if [[ {mode!r} == output-missing ]]; then rm -f \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
                    f"  if [[ {mode!r} == output-symlink ]]; then rm -f \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; ln -s {shlex.quote(str(outside))} \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
                    f"  if [[ {mode!r} == script-mutation ]]; then printf X > \"$WINEPREFIX/drive_c/ogc-registry/query-installed-path.cmd\"; fi\n"
                    "  if [[ \"$*\" == *query-installed-path.cmd* && ! -L \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\" && -e \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\" ]]; then printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
                    "fi\n"
                    "exit 0\n",
                    encoding="ascii",
                )
                fake.chmod(0o700)
                script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                    runtime, capture, fake, setup_only=True
                )
                try:
                    result = self.run_shell(script, (runtime_fd, capture_fd))
                    self.assertEqual(result.returncode, 0, result.stderr)
                    record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
                    self.assertEqual(
                        record["reason"], "registry-query-transport-cleanup-failed"
                    )
                    self.assertTrue((prefix / "drive_c" / "ogc-registry").exists())
                    self.assertNotIn("private-query-value", result.stdout)
                    self.assertNotIn("private-query-value", result.stderr)
                    if mode == "output-symlink":
                        self.assertEqual(
                            outside.read_bytes(), b"private-query-value-must-not-escape\n"
                        )
                finally:
                    os.close(runtime_fd)
                    os.close(capture_fd)
                    temporary.cleanup()

    def test_fixed_transport_timeout_status_is_bounded_and_nonleaking(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then exit 125; fi\n"
            "exit 0\n",
            encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["reason"], "child-status-unavailable")
            self.assertFalse((prefix / "drive_c" / "ogc-registry").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_fake_query_wrapper_sentinel_stays_distinct_from_validator_statuses(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then exit 125; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=True
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:1", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["reason"], "child-status-unavailable")
            self.assertIsNone(record["child_status"])
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_external_status_125_is_unavailable_for_prefix_and_registry_add(self):
        cases = [
            (
                "#!/usr/bin/env bash\nexit 125\n",
                "prefix-initialization",
            ),
            (
                "#!/usr/bin/env bash\n"
                "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
                "if [[ \"$*\" == *'reg.exe add'* ]]; then exit 125; fi\n"
                "exit 0\n",
                "registry-add",
            ),
        ]
        for fake_text, expected_stage in cases:
            temporary, root, runtime, capture = self.dirs()
            fake = root / "fake-proton"
            fake.write_text(fake_text, encoding="ascii")
            fake.chmod(0o700)
            script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
                runtime, capture, fake, setup_only=False
            )
            try:
                result = self.run_shell(script, (runtime_fd, capture_fd))
                self.assertEqual(result.returncode, 0, result.stderr)
                record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
                self.assertEqual(record["stage"], expected_stage)
                self.assertEqual(record["reason"], "child-status-unavailable")
                self.assertIsNone(record["child_status"])
            finally:
                os.close(runtime_fd)
                os.close(capture_fd)
                temporary.cleanup()

    def test_shell_maps_transport_cleanup_failure_without_success(self):
        temporary, root, runtime, capture = self.dirs()
        fake_proton = root / "fake-proton"
        fake_proton.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "exit 0\n",
            encoding="ascii",
        )
        fake_proton.chmod(0o700)
        fake_transport = root / "fake-transport.py"
        fake_transport.write_text(
            "print('result=cleanup-failed;child_status=null;validator_status=null')\n",
            encoding="ascii",
        )
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake_proton, setup_only=True
        )
        script = script.replace(
            f"registry_transport_tool={shlex.quote(str(TRANSPORT_PATH))}",
            f"registry_transport_tool={shlex.quote(str(fake_transport))}",
        )
        script = script.replace(
            f"expected_registry_transport_sha256={hashlib.sha256(TRANSPORT_PATH.read_bytes()).hexdigest()}",
            f"expected_registry_transport_sha256={hashlib.sha256(fake_transport.read_bytes()).hexdigest()}",
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:1", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["reason"], "registry-query-transport-cleanup-failed")
            self.assertIsNone(record["child_status"])
            self.assertFalse((overlay / "Data").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_fake_registry_add_failure_is_published_before_readback(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
            "printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
            "if [[ \"$*\" == *'reg.exe add'* ]]; then exit 17; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=False
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:1", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "registry-add")
            self.assertEqual(record["status"], "failed")
            self.assertEqual(record["child_status"], 17)
            self.assertEqual(record["reason"], "child-nonzero")
            self.assertFalse((overlay / "Data").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_fake_registry_readback_failure_is_published_before_staging(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
            "printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; exit 18; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=False
        )
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:1", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "registry-readback")
            self.assertEqual(record["status"], "failed")
            self.assertEqual(record["child_status"], 18)
            self.assertEqual(record["reason"], "child-nonzero")
            self.assertFalse((overlay / "Data").exists())
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_staging_failure_maps_to_staging_preconditions(self):
        temporary, root, runtime, capture = self.dirs()
        fake = root / "fake-proton"
        fake.write_text(
            "#!/usr/bin/env bash\n"
            "if [[ \"$*\" == *cmd.exe* ]]; then mkdir -p \"$WINEPREFIX/drive_c\"; fi\n"
            "if [[ \"$*\" == *query-installed-path.cmd* ]]; then "
            "printf '%s\\n' 'installed path    REG_SZ    Z:\\overlay\\' > \"$WINEPREFIX/drive_c/ogc-registry/installed-path-query.txt\"; fi\n"
            "exit 0\n", encoding="ascii",
        )
        fake.chmod(0o700)
        script, runtime_fd, capture_fd, prefix, overlay = self.helper_script(
            runtime, capture, fake, setup_only=False
        )
        source_game = root / "source-game"
        (source_game / "Data").mkdir(parents=True, mode=0o700)
        address = root / "address.bin"
        address.write_bytes(b"address")
        lines = [
            f"source_game={shlex.quote(str(source_game))}",
            f"overlay_game={shlex.quote(str(overlay))}",
            f"mkdir -p {shlex.quote(str(overlay / 'Data/SKSE/Plugins'))}",
            f"plugin_source={shlex.quote(str(root / 'missing-plugin.dll'))}",
            "plugin_source_hash_before=" + "0" * 64,
            f"address_library_source={shlex.quote(str(address))}",
            "actual_address_library_hash=$(sha256sum \"$address_library_source\" | cut -d' ' -f1)",
            f"overlay_plugin={shlex.quote(str(overlay / 'Data/SKSE/Plugins/GrassOracle.dll'))}",
            f"overlay_address_library={shlex.quote(str(overlay / 'Data/SKSE/Plugins/versionlib-1-6-1170-0.bin'))}",
            f"ini_directory={shlex.quote(str(root / 'ini'))}",
            f"oracle_log_directory={shlex.quote(str(root / 'log'))}",
            "log_file=\"$oracle_log_directory/GrassOracle.log\"",
            "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/$runtime_directory_fd)",
            "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/$runtime_directory_fd)",
            "exec {prefix_directory_fd}<\"$prefix_pfx\"",
            "observer_register_sensitive_fd \"$prefix_directory_fd\"",
            "prefix_directory_device=$(stat -Lc '%d' /proc/self/fd/$prefix_directory_fd)",
            "prefix_directory_inode=$(stat -Lc '%i' /proc/self/fd/$prefix_directory_fd)",
            "OBSERVER_SENSITIVE_FDS=\"$runtime_directory_fd $prefix_directory_fd\"",
            "export OBSERVER_SENSITIVE_FDS",
            "observer_collision_stage_overlay || stage_status=$?",
            "printf 'stage-status:%s\\n' \"${stage_status:-0}\"",
        ]
        script = script + "\n" + "\n".join(lines)
        try:
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("stage-status:105", result.stdout)
            record = json.loads((capture / WRITER.ARTIFACT_NAME).read_text())
            self.assertEqual(record["stage"], "staging-preconditions")
            self.assertEqual(record["status"], "failed")
            self.assertEqual(record["reason"], "child-status-unavailable")
            self.assertIsNone(record["child_status"])
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_child_boundary_closes_registered_fds_and_rejects_invalid_boundary(self):
        temporary, root, runtime, capture = self.dirs()
        runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
        capture_fd = os.open(capture, os.O_RDONLY | os.O_DIRECTORY)
        try:
            child = 'import os,sys; raise SystemExit(any(os.path.exists("/proc/self/fd/" + x) for x in sys.argv[1:]))'
            script = "\n".join([
                f"source {shlex.quote(str(LIFECYCLE))}",
                f"source {shlex.quote(str(HELPER))}",
                f'OBSERVER_SENSITIVE_FDS="{runtime_fd} {capture_fd}"',
                "export OBSERVER_SENSITIVE_FDS",
                f"observer_collision_prelaunch_child python3 -c {shlex.quote(child)} {runtime_fd} {capture_fd}",
                "closed_status=$?",
                f"exec {runtime_fd}>&-",
                "observer_collision_prelaunch_child true",
                "invalid_status=$?",
                "printf 'statuses:%s:%s\\n' \"$closed_status\" \"$invalid_status\"",
            ])
            result = self.run_shell(script, (runtime_fd, capture_fd))
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("statuses:0:125", result.stdout)
        finally:
            os.close(runtime_fd)
            os.close(capture_fd)
            temporary.cleanup()

    def test_runner_rejects_setup_only_capture_combination_before_scope(self):
        with tempfile.TemporaryDirectory() as temporary:
            result = subprocess.run(
                [str(RUNNER), "meshes/landscape/trees/treepineforest04.nif",
                 str(pathlib.Path(temporary) / "capture"), "--prelaunch-setup-only",
                 "--capture-loaded-window"],
                capture_output=True, text=True, check=False,
            )
            self.assertEqual(result.returncode, 2)
            self.assertIn("cannot be combined", result.stderr)

    def test_setup_only_runner_cleans_before_attempting_retention(self):
        source = RUNNER.read_text(encoding="utf-8")
        start = source.index('if [[ "${prelaunch_setup_only}" == 1 ]]')
        end = source.index("fi\n\n(", start)
        setup_only_block = source[start:end]
        cleanup = setup_only_block.index("observer_runner_cleanup 0")
        retention = setup_only_block.index("observer_finalize_collision_retention_once")
        self.assertLess(
            cleanup, retention,
            "setup-only retention must be a post-cleanup proof",
        )


if __name__ == "__main__":
    unittest.main()
