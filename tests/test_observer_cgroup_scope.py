from __future__ import annotations

import importlib.util
import os
import pathlib
import signal
import subprocess
import tempfile
import unittest
from unittest import mock


ROOT = pathlib.Path(__file__).resolve().parents[1]


def load(path: pathlib.Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


SCAN = load(ROOT / "scripts" / "observer-prefix-process-scan.py", "scope_scan")
SCOPE = load(ROOT / "scripts" / "observer-cgroup-scope.py", "scope_validator")


class RecordingBackend:
    def __init__(self, events: list[object]):
        self.events = events

    def open(self, pid: int) -> int:
        self.events.append(("open", pid))
        return 91

    def send(self, pidfd: int, signal_number: int) -> None:
        self.events.append(("send", pidfd, signal_number))

    def close(self, pidfd: int) -> None:
        self.events.append(("close", pidfd))


class ObserverCgroupScopeTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.temp.name)
        self.proc = self.root / "proc"
        self.proc.mkdir()
        self.runtime = self.root / "runtime"
        self.data = self.runtime / "compatdata"
        self.prefix = self.data / "pfx"
        self.prefix.mkdir(parents=True)
        self.cgroup = self.root / "cgroup"
        self.cgroup.mkdir()
        self.cgroup.joinpath("cgroup.procs").write_text("", encoding="ascii")
        self.cgroup_fd = os.open(self.cgroup, os.O_RDONLY | os.O_DIRECTORY)

    def tearDown(self) -> None:
        os.close(self.cgroup_fd)
        self.temp.cleanup()

    def write_process(
        self, pid: int, *, missing_data: bool = False, starttime: int = 42
    ) -> None:
        process = self.proc / str(pid)
        process.mkdir()
        uid = os.getuid()
        process.joinpath("status").write_text(
            f"Uid:\t{uid}\t{uid}\t{uid}\t{uid}\n", encoding="ascii"
        )
        process.joinpath("stat").write_text(
            f"{pid} (scope test) S " + " ".join(str(i) for i in range(1, 20))[:-2]
            + str(starttime)
            + "\n",
            encoding="ascii",
        )
        process.joinpath("comm").write_text("external-test\n", encoding="ascii")
        values = [f"WINEPREFIX={self.prefix}"]
        if not missing_data:
            values.append(f"STEAM_COMPAT_DATA_PATH={self.data}")
        process.joinpath("environ").write_bytes(("\0".join(values) + "\0").encode())

    def held(self) -> object:
        info = os.fstat(self.cgroup_fd)
        return SCAN.HeldCgroup(self.cgroup_fd, info.st_dev, info.st_ino)

    def set_members(self, *pids: int) -> None:
        self.cgroup.joinpath("cgroup.procs").write_text(
            "".join(f"{pid}\n" for pid in pids), encoding="ascii"
        )

    def test_scoped_scan_does_not_inspect_unlisted_unreadable_process(self) -> None:
        self.write_process(101)
        self.write_process(102)
        self.proc.joinpath("102", "environ").unlink()
        self.proc.joinpath("102", "environ").mkdir()
        self.set_members(101)
        found = SCAN.scan(
            self.proc,
            os.getuid(),
            str(self.runtime),
            str(self.data),
            str(self.prefix),
            cgroup=self.held(),
        )
        self.assertEqual(found, [("101", 42)])

    def test_scoped_partial_identity_inside_cgroup_fails_closed(self) -> None:
        self.write_process(103, missing_data=True)
        self.set_members(103)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
            )

    def test_scoped_wineserver_without_both_prefix_vars_fails_closed(self) -> None:
        self.write_process(105)
        self.proc.joinpath("105", "comm").write_text("wineserver\n", encoding="ascii")
        self.proc.joinpath("105", "environ").write_bytes(b"")
        self.set_members(105)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
            )

    def test_scoped_missing_environment_file_fails_closed(self) -> None:
        self.write_process(107)
        self.proc.joinpath("107", "environ").unlink()
        self.set_members(107)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
            )

    def test_scoped_foreign_uid_fails_closed_during_scan(self) -> None:
        self.write_process(108)
        foreign_uid = os.getuid() + 1
        self.proc.joinpath("108", "status").write_text(
            f"Uid:\t{foreign_uid}\t{foreign_uid}\t{foreign_uid}\t{foreign_uid}\n",
            encoding="ascii",
        )
        self.set_members(108)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
            )

    def test_scoped_foreign_uid_fails_closed_before_pidfd_signal(self) -> None:
        self.write_process(109)
        foreign_uid = os.getuid() + 1
        self.proc.joinpath("109", "status").write_text(
            f"Uid:\t{foreign_uid}\t{foreign_uid}\t{foreign_uid}\t{foreign_uid}\n",
            encoding="ascii",
        )
        self.set_members(109)
        events: list[object] = []
        with self.assertRaises(SCAN.ScanError):
            SCAN.signal_exact_identity(
                self.proc,
                109,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                42,
                "TERM",
                backend=RecordingBackend(events),
                cgroup=self.held(),
            )
        self.assertEqual(events, [("open", 109), ("close", 91)])

    def test_authenticated_runner_without_prefix_vars_is_infrastructure_only(self) -> None:
        self.write_process(106)
        self.proc.joinpath("106", "environ").write_bytes(b"")
        self.set_members(106)
        self.assertEqual(
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
                trusted_pid=106,
                trusted_starttime=42,
            ),
            [],
        )

    def test_scanner_cgroup_short_reads_are_accumulated_to_eof(self) -> None:
        self.set_members(201, 202)
        chunks = iter((b"201\n", b"202\n", b""))
        with mock.patch.object(SCAN.os, "read", side_effect=lambda fd, size: next(chunks)):
            self.assertEqual(self.held().pids(), {201, 202})

    def test_scope_validator_cgroup_short_reads_are_accumulated_to_eof(self) -> None:
        self.set_members(301, 302)
        chunks = iter((b"301\n", b"302\n", b""))
        with mock.patch.object(SCOPE.os, "read", side_effect=lambda fd, size: next(chunks)):
            self.assertEqual(SCOPE.read_members(self.cgroup_fd), [301, 302])

    def test_scanner_cgroup_cap_plus_one_is_rejected(self) -> None:
        oversized = b"1" * (SCAN.MAX_CGROUP_PROCS_BYTES + 1)
        with mock.patch.object(SCAN.os, "read", return_value=oversized):
            with self.assertRaises(SCAN.ScanError):
                self.held().pids()

    def test_scope_validator_cgroup_cap_plus_one_is_rejected(self) -> None:
        oversized = b"1" * (SCOPE.MAX_CGROUP_PROCS_BYTES + 1)
        with mock.patch.object(SCOPE.os, "read", return_value=oversized):
            with self.assertRaises(SCOPE.ScopeError):
                SCOPE.read_members(self.cgroup_fd)

    def test_membership_migration_after_revalidation_never_signals(self) -> None:
        self.write_process(104)
        self.set_members(104)
        events: list[object] = []

        def identity(*args: object, **kwargs: object) -> tuple[str, int]:
            self.set_members()
            return ("104", 42)

        with self.assertRaises(SCAN.ScanError):
            SCAN.signal_exact_identity(
                self.proc,
                104,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                42,
                "TERM",
                backend=RecordingBackend(events),
                identity_check=identity,
                cgroup=self.held(),
            )
        self.assertEqual(events, [("open", 104), ("close", 91)])

    def test_scope_unit_is_strict_and_parent_path_is_exact(self) -> None:
        unit = "ogc-large-ref-merge-20260824T052000Z-1234-5678.service"
        expected = SCOPE.expected_path(unit, uid=1000)
        self.assertTrue(expected.endswith("/app.slice/" + unit))
        with self.assertRaises(SCOPE.ScopeError):
            SCOPE.expected_path("ogc-large-ref-merge-20260824T052000Z-1234.scope")
        with self.assertRaises(SCOPE.ScopeError):
            SCOPE.expected_path("steam-ogc-large-ref-merge-20260824T052000Z-1-2.service")

    def test_runner_bootstrap_is_before_runtime_and_uses_collected_unit(self) -> None:
        source = (ROOT / "scripts" / "run-oracle-large-ref-merge-isolated.sh").read_text(
            encoding="utf-8"
        )
        self.assertLess(source.index("observer_scope_bootstrap"), source.index("mkdir -m 700 -- \"${capture_candidate}\""))
        scope = (ROOT / "scripts" / "observer-cgroup-scope.sh").read_text(encoding="utf-8")
        self.assertIn("--service-type=exec", scope)
        self.assertIn("--wait", scope)
        self.assertIn("--collect", scope)
        self.assertIn("--property=KillMode=control-group", scope)
        self.assertIn("observer_scope_validate_and_hold", source)

    def test_fake_systemd_bootstrap_reexecs_only_after_marker_and_unit(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            fake_bin = root / "bin"
            fake_bin.mkdir()
            args_file = root / "args"
            fake_systemctl = fake_bin / "systemctl"
            fake_systemctl.write_text("#!/bin/sh\nexit 0\n", encoding="ascii")
            fake_systemctl.chmod(0o700)
            fake_systemd = fake_bin / "systemd-run"
            fake_systemd.write_text(
                "#!/bin/sh\n"
                f"printf '%s\\n' \"$*\" >{shlex_quote(args_file)}\n"
                "while [ $# -gt 0 ]; do\n"
                "  if [ \"$1\" = env ]; then shift; exec env \"$@\"; fi\n"
                "  shift\n"
                "done\nexit 97\n",
                encoding="ascii",
            )
            fake_systemd.chmod(0o700)
            child = root / "child.sh"
            child.write_text(
                "#!/bin/sh\nprintf '%s\\n' \"$OBSERVER_SCOPE_INNER $OBSERVER_SCOPE_UNIT\"\n",
                encoding="ascii",
            )
            child.chmod(0o700)
            command = (
                "set -eu; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-cgroup-scope.sh')}; "
                f"observer_scope_bootstrap {shlex_quote(child)} marker-value"
            )
            result = subprocess.run(
                ["bash", "-c", command],
                env={**os.environ, "PATH": str(fake_bin) + os.pathsep + os.environ["PATH"]},
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertRegex(result.stdout, r"^1 ogc-large-ref-merge-.*\.service$")
            args = args_file.read_text(encoding="ascii")
            self.assertIn("--service-type=exec", args)
            self.assertIn("--wait", args)
            self.assertIn("--collect", args)
            self.assertIn("KillMode=control-group", args)

    def test_inner_marker_mismatch_fails_before_child(self) -> None:
        helper = ROOT / "scripts" / "observer-cgroup-scope.sh"
        result = subprocess.run(
            [
                "bash",
                "-c",
                f"source {shlex_quote(helper)}; observer_scope_bootstrap /bin/true",
            ],
            env={**os.environ, "OBSERVER_SCOPE_INNER": "1", "OBSERVER_SCOPE_UNIT": "bad"},
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertNotEqual(result.returncode, 0)

    def test_inherited_cgroup_variables_do_not_enable_legacy_lifecycle(self) -> None:
        lifecycle = (ROOT / "scripts" / "observer-process-lifecycle.sh").read_text(
            encoding="utf-8"
        )
        self.assertIn("OBSERVER_CGROUP_SCOPE_ENABLED=0", lifecycle)
        self.assertIn('[[ "${OBSERVER_CGROUP_SCOPE_ENABLED:-0}" == 1 ]]', lifecycle)
        self.assertIn("observer_enable_cgroup_scope", lifecycle)

    def test_inherited_cgroup_fd_is_ignored_by_legacy_scan(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            marker = root / "scanner-args"
            scanner = root / "scanner.py"
            scanner.write_text(
                "import os, sys\n"
                "open(os.environ['OBSERVER_TEST_MARKER'], 'w', encoding='ascii').write(' '.join(sys.argv[1:]))\n",
                encoding="ascii",
            )
            command = (
                "set -eu; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                "export OBSERVER_PREFIX_SCAN_TOOL OBSERVER_PREFIX_RUNTIME_ROOT "
                "OBSERVER_PREFIX_DATA_PATH OBSERVER_PREFIX_PATH; "
                "observer_prefix_scan"
            )
            environment = {
                **os.environ,
                "OBSERVER_TEST_MARKER": str(marker),
                "OBSERVER_CGROUP_SCOPE_ENABLED": "1",
                "OBSERVER_CGROUP_DIR_FD": "99",
                "OBSERVER_CGROUP_DEVICE": "1",
                "OBSERVER_CGROUP_INODE": "2",
                "OBSERVER_CGROUP_TRUSTED_PID": "3",
                "OBSERVER_CGROUP_TRUSTED_STARTTIME": "4",
            }
            result = subprocess.run(
                ["bash", "-c", command],
                env=environment,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertNotIn("--cgroup-fd", marker.read_text(encoding="ascii"))

    def test_tagged_helper_timeout_skips_wineserver_helpers(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            marker = root / "wineserver-called"
            command = (
                "set -eu; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                f"runtime_root={shlex_quote(runtime)}; "
                f"prefix_root={shlex_quote(data)}; "
                f"prefix_pfx={shlex_quote(prefix)}; "
                "OBSERVER_PREFIX_INITIALIZED=1; "
                "OBSERVER_TAGGED_HELPER_TIMED_OUT=1; "
                "observer_run_wineserver_action() { : >" + shlex_quote(marker) + "; return 0; }; "
                "observer_prefix_scan() { OBSERVER_PREFIX_IDENTITIES=(); return 0; }; "
                "observer_prefix_scope_is_safe() { return 0; }; "
                "observer_cleanup_dedicated_prefix"
            )
            result = subprocess.run(
                ["bash", "-c", command],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists(), result.stderr)

    def test_tagged_helper_identity_error_skips_wineserver_helpers(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            marker = root / "wineserver-called"
            command = (
                "set -eu; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                f"runtime_root={shlex_quote(runtime)}; "
                f"prefix_root={shlex_quote(data)}; "
                f"prefix_pfx={shlex_quote(prefix)}; "
                "OBSERVER_PREFIX_INITIALIZED=1; "
                "OBSERVER_TAGGED_HELPER_IDENTITY_ERROR=1; "
                "observer_run_wineserver_action() { : >" + shlex_quote(marker) + "; return 0; }; "
                "observer_prefix_scan() { OBSERVER_PREFIX_IDENTITIES=(); return 0; }; "
                "observer_prefix_scope_is_safe() { return 0; }; "
                "observer_cleanup_dedicated_prefix"
            )
            result = subprocess.run(
                ["bash", "-c", command],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(marker.exists(), result.stderr)

    def test_tagged_helper_timeout_precedes_wineserver_helpers(self) -> None:
        lifecycle = (ROOT / "scripts" / "observer-process-lifecycle.sh").read_text(
            encoding="utf-8"
        )
        timeout_gate = lifecycle.index('OBSERVER_TAGGED_HELPER_TIMED_OUT')
        first_wineserver = lifecycle.index('observer_run_wineserver_action -k')
        self.assertLess(timeout_gate, first_wineserver)
        self.assertIn("exact scoped", lifecycle[timeout_gate:first_wineserver])

    @unittest.skipUnless(
        os.environ.get("OGC_REAL_SCOPE_PROBE") == "1",
        "real user-systemd probe is opt-in",
    )
    def test_real_bootstrap_validate_and_hold_probe(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            child = pathlib.Path(temporary) / "scope-child.sh"
            validation = pathlib.Path(temporary) / "validated-unit"
            helper = ROOT / "scripts" / "observer-cgroup-scope.sh"
            lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
            child.write_text(
                "#!/usr/bin/env bash\n"
                "set -euo pipefail\n"
                f"source {shlex_quote(helper)}\n"
                "if [[ \"${OBSERVER_SCOPE_INNER:-}\" == 1 ]]; then\n"
                "  observer_scope_validate_and_hold\n"
                f"  source {shlex_quote(lifecycle)}\n"
                "  observer_enable_cgroup_scope\n"
                f"  printf 'validated %s\\n' \"${{OBSERVER_SCOPE_UNIT}}\" >{shlex_quote(validation)}\n"
                "else\n"
                "  observer_scope_bootstrap \"$0\"\n"
                "fi\n",
                encoding="ascii",
            )
            child.chmod(0o700)
            result = subprocess.run(
                ["bash", str(child)],
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertRegex(
                validation.read_text(encoding="ascii"),
                r"validated ogc-large-ref-merge-.*\.service\n",
            )


def shlex_quote(value: pathlib.Path) -> str:
    import shlex

    return shlex.quote(str(value))


if __name__ == "__main__":
    unittest.main()
