from __future__ import annotations

import contextlib
import io
import importlib.util
import errno
import os
import pathlib
import signal
import tempfile
import unittest


SCRIPT = pathlib.Path(__file__).parents[1] / "scripts" / "observer-prefix-process-scan.py"
SPEC = importlib.util.spec_from_file_location("observer_prefix_process_scan", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
SCAN = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SCAN)


class RecordingPidfdBackend:
    def __init__(
        self,
        events: list[object],
        *,
        open_error: BaseException | None = None,
        send_error: BaseException | None = None,
        close_error: BaseException | None = None,
    ):
        self.events = events
        self.open_error = open_error
        self.send_error = send_error
        self.close_error = close_error

    def open(self, pid: int) -> int:
        self.events.append(("open", pid))
        if self.open_error is not None:
            raise self.open_error
        return 91

    def send(self, pidfd: int, signal_number: int) -> None:
        self.events.append(("send", pidfd, signal_number))
        if self.send_error is not None:
            raise self.send_error

    def close(self, pidfd: int) -> None:
        self.events.append(("close", pidfd))
        if self.close_error is not None:
            raise self.close_error


class RefusingCgroup:
    def contains(self, pid: int) -> bool:
        raise SCAN.ScanError("private cgroup refusal for pid")


class SequencedCgroup:
    """Return a controlled membership sequence for signal race tests."""

    def __init__(self, memberships: list[bool]):
        self.memberships = iter(memberships)

    def contains(self, pid: int) -> bool:
        return next(self.memberships)


class UnsupportedPidfdBackend:
    def open(self, pid: int) -> int:
        raise OSError(errno.ENOSYS, "pidfd unavailable")

    def send(self, pidfd: int, signal_number: int) -> None:
        raise AssertionError("unsupported pidfd must not signal")

    def close(self, pidfd: int) -> None:
        raise AssertionError("unsupported pidfd must not close an fd")


class ObserverPrefixProcessScanTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.temp.name)
        self.proc = self.root / "proc"
        self.proc.mkdir()
        self.runtime = self.root / "runtime"
        self.data = self.runtime / "compatdata"
        self.prefix = self.data / "pfx"
        self.prefix.mkdir(parents=True)

    def tearDown(self) -> None:
        self.temp.cleanup()

    def write_process(
        self,
        pid: int,
        *,
        starttime: int = 42,
        data: pathlib.Path | None = None,
        prefix: pathlib.Path | None = None,
        duplicate_data: bool = False,
        malformed_status: bool = False,
        environ_directory: bool = False,
        cwd: pathlib.Path | None = None,
        comm: str | None = None,
        missing_data: bool = False,
        missing_prefix: bool = False,
    ) -> None:
        process = self.proc / str(pid)
        process.mkdir()
        uid = os.getuid()
        process.joinpath("status").write_text(
            "bad\n" if malformed_status else f"Name:\\ttest\nUid:\t{uid}\t{uid}\t{uid}\t{uid}\n",
            encoding="ascii",
        )
        fields = " ".join(str(index) for index in range(1, 20))
        fields = fields[: -len(str(19))] + str(starttime)
        process.joinpath("stat").write_text(
            f"{pid} (test process) S {fields}\n", encoding="ascii"
        )
        if comm is not None:
            process.joinpath("comm").write_text(comm + "\n", encoding="ascii")
        if cwd is not None:
            process.joinpath("cwd").symlink_to(cwd, target_is_directory=True)
        if environ_directory:
            process.joinpath("environ").mkdir()
            return
        data = self.data if data is None else data
        prefix = self.prefix if prefix is None else prefix
        payload_parts = []
        if not missing_prefix:
            payload_parts.append(f"WINEPREFIX={prefix}")
        if not missing_data:
            payload_parts.append(f"STEAM_COMPAT_DATA_PATH={data}")
        payload = ("\0".join(payload_parts) + "\0").encode()
        if duplicate_data:
            payload += f"STEAM_COMPAT_DATA_PATH={data}\0".encode()
        process.joinpath("environ").write_bytes(payload)

    def held_cgroup(self, pids: list[int]) -> tuple[SCAN.HeldCgroup, int]:
        cgroup_path = self.root / "held-cgroup"
        cgroup_path.mkdir(exist_ok=True)
        cgroup_path.joinpath("cgroup.procs").write_text(
            "".join(f"{pid}\n" for pid in pids), encoding="ascii"
        )
        fd = os.open(cgroup_path, os.O_RDONLY | os.O_DIRECTORY)
        info = os.fstat(fd)
        return SCAN.HeldCgroup(fd, info.st_dev, info.st_ino), fd

    def test_scan_exact_and_unrelated_prefix(self) -> None:
        self.write_process(101)
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(102, data=unrelated_data, prefix=unrelated_prefix)
        found = SCAN.scan(
            self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
        )
        self.assertEqual(found, [("101", 42)])

    def test_scoped_scan_ignores_unreadable_unrelated_proc_entry(self) -> None:
        self.write_process(119)
        unrelated = self.proc / "999"
        unrelated.mkdir()
        unrelated.joinpath("environ").mkdir()
        cgroup, fd = self.held_cgroup([119])
        try:
            found = SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=cgroup,
            )
        finally:
            os.close(fd)
        self.assertEqual(found, [("119", 42)])

    def test_scoped_scan_refuses_unreadable_in_scope_member(self) -> None:
        self.write_process(120)
        unreadable = self.proc / "121"
        unreadable.mkdir()
        unreadable.joinpath("status").write_text(
            f"Uid:\t{os.getuid()}\t{os.getuid()}\t{os.getuid()}\t{os.getuid()}\n",
            encoding="ascii",
        )
        unreadable.joinpath("stat").write_text(
            "121 (test process) S " + " ".join(str(index) for index in range(1, 20)) + "\n",
            encoding="ascii",
        )
        unreadable.joinpath("environ").mkdir()
        cgroup, fd = self.held_cgroup([120, 121])
        try:
            with self.assertRaises(SCAN.ScanError):
                SCAN.scan(
                    self.proc,
                    os.getuid(),
                    str(self.runtime),
                    str(self.data),
                    str(self.prefix),
                    cgroup=cgroup,
                )
        finally:
            os.close(fd)

    def test_scoped_snapshot_boundary_does_not_claim_pre_snapshot_descendant(self) -> None:
        self.write_process(122)
        # A process that is absent from the first held cgroup.procs snapshot
        # is deliberately not discoverable by this bounded scanner. This is
        # a documented residual, not evidence of complete containment.
        cgroup, fd = self.held_cgroup([])
        try:
            found = SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=cgroup,
            )
        finally:
            os.close(fd)
        self.assertEqual(found, [])

    def test_verify_starttime_mismatch_fails_closed(self) -> None:
        self.write_process(103, starttime=77)
        with self.assertRaises(SCAN.ScanError):
            SCAN.exact_identity(
                self.proc,
                103,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                expected_starttime=76,
            )

    def test_duplicate_or_unreadable_identity_fails_closed(self) -> None:
        self.write_process(104, duplicate_data=True)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )

        self.proc.joinpath("104").rename(self.proc / "105")
        self.write_process(106, environ_directory=True)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )

    def test_deleted_prefix_paths_remain_scannable_by_exact_saved_identity(self) -> None:
        self.write_process(107)
        self.prefix.rmdir()
        self.data.rmdir()
        found = SCAN.scan(
            self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
        )
        self.assertEqual(found, [("107", 42)])

    def test_pidfd_opens_before_final_identity_check_and_closes_after_signal(self) -> None:
        self.write_process(108)
        events: list[object] = []

        def identity_check(*args: object) -> tuple[str, int]:
            events.append("identity")
            return ("108", 42)

        result = SCAN.signal_exact_identity(
            self.proc,
            108,
            os.getuid(),
            str(self.runtime),
            str(self.data),
            str(self.prefix),
            42,
            "TERM",
            backend=RecordingPidfdBackend(events),
            identity_check=identity_check,
        )
        self.assertEqual(result, SCAN.SIGNAL_SIGNED)
        self.assertEqual(
            events,
            [
                ("open", 108),
                "identity",
                ("send", 91, signal.SIGTERM),
                ("close", 91),
            ],
        )

    def test_pidfd_starttime_mismatch_never_signals(self) -> None:
        self.write_process(109, starttime=77)
        events: list[object] = []
        with self.assertRaises(SCAN.ScanError):
            SCAN.signal_exact_identity(
                self.proc,
                109,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                76,
                "KILL",
                backend=RecordingPidfdBackend(events),
            )
        self.assertEqual(events, [("open", 109), ("close", 91)])

    def test_pidfd_esrch_after_revalidation_is_safely_gone(self) -> None:
        self.write_process(110)
        events: list[object] = []
        result = SCAN.signal_exact_identity(
            self.proc,
            110,
            os.getuid(),
            str(self.runtime),
            str(self.data),
            str(self.prefix),
            42,
            "TERM",
            backend=RecordingPidfdBackend(
                events, send_error=ProcessLookupError(errno.ESRCH, "exited")
            ),
        )
        self.assertEqual(result, SCAN.SIGNAL_GONE)
        self.assertEqual(
            events,
            [("open", 110), ("send", 91, signal.SIGTERM), ("close", 91)],
        )

    def test_pidfd_unavailable_fails_closed(self) -> None:
        self.write_process(111)
        with self.assertRaises(SCAN.ScanError):
            SCAN.signal_exact_identity(
                self.proc,
                111,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                42,
                "TERM",
                backend=UnsupportedPidfdBackend(),
            )

    def test_signal_refusal_categories_are_bounded_and_distinct(self) -> None:
        self.write_process(101)
        cases = [
            (
                SCAN.SIGNAL_CGROUP_REFUSED,
                dict(cgroup=RefusingCgroup()),
            ),
            (
                SCAN.SIGNAL_PIDFD_OPEN_REFUSED,
                dict(backend=RecordingPidfdBackend([], open_error=OSError(errno.EPERM, "private pid"))),
            ),
            (
                SCAN.SIGNAL_PIDFD_SEND_REFUSED,
                dict(backend=RecordingPidfdBackend([], send_error=OSError(errno.EPERM, "private send"))),
            ),
            (
                SCAN.SIGNAL_PIDFD_CLOSE_REFUSED,
                dict(backend=RecordingPidfdBackend([], close_error=OSError(errno.EIO, "private close"))),
            ),
            (
                SCAN.SIGNAL_IDENTITY_REFUSED,
                dict(
                    backend=RecordingPidfdBackend([]),
                    identity_check=lambda *args, **kwargs: (_ for _ in ()).throw(
                        SCAN.ScanError("private identity")
                    ),
                ),
            ),
            (
                SCAN.SIGNAL_PROTOCOL_REFUSED,
                dict(backend=RecordingPidfdBackend([])),
            ),
        ]
        for expected, kwargs in cases:
            with self.subTest(expected=expected):
                try:
                    if expected == SCAN.SIGNAL_PROTOCOL_REFUSED:
                        SCAN.signal_exact_identity(
                            self.proc,
                            101,
                            os.getuid(),
                            str(self.runtime),
                            str(self.data),
                            str(self.prefix),
                            42,
                            "HUP",
                            **kwargs,
                        )
                    else:
                        SCAN.signal_exact_identity(
                            self.proc,
                            101,
                            os.getuid(),
                            str(self.runtime),
                            str(self.data),
                            str(self.prefix),
                            42,
                            "TERM",
                            **kwargs,
                        )
                except SCAN.SignalRefusal as error:
                    self.assertEqual(error.token, expected)
                else:
                    self.fail(f"{expected} did not refuse")

    def test_signal_cli_status_two_is_exact_single_token(self) -> None:
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = SCAN.main(["signal"])
        self.assertEqual(status, 2)
        self.assertEqual(output.getvalue(), f"{SCAN.SIGNAL_PROTOCOL_REFUSED}\n")

    def test_post_open_cgroup_migration_is_refused_not_gone(self) -> None:
        self.write_process(102)
        events: list[object] = []
        with self.assertRaises(SCAN.SignalRefusal) as refusal:
            SCAN.signal_exact_identity(
                self.proc,
                102,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                42,
                "TERM",
                backend=RecordingPidfdBackend(events),
                cgroup=SequencedCgroup([True, False]),
            )
        self.assertEqual(refusal.exception.token, SCAN.SIGNAL_CGROUP_REFUSED)
        self.assertEqual(events, [("open", 102), ("close", 91)])

    def test_unrelated_prefix_never_signals(self) -> None:
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(112, data=unrelated_data, prefix=unrelated_prefix)
        events: list[object] = []
        result = SCAN.signal_exact_identity(
            self.proc,
            112,
            os.getuid(),
            str(self.runtime),
            str(self.data),
            str(self.prefix),
            42,
            "KILL",
            backend=RecordingPidfdBackend(events),
        )
        self.assertEqual(result, SCAN.SIGNAL_GONE)
        self.assertEqual(events, [("open", 112), ("close", 91)])

    def test_runtime_cwd_with_mismatched_prefix_is_ambiguous(self) -> None:
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(
            113,
            data=unrelated_data,
            prefix=unrelated_prefix,
            cwd=self.runtime / "deleted-work",
        )
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )

    def test_runtime_owned_env_mismatch_is_ambiguous_even_with_external_cwd(self) -> None:
        mismatched_data = self.data / "other"
        mismatched_prefix = mismatched_data / "pfx"
        self.write_process(
            114,
            data=mismatched_data,
            prefix=mismatched_prefix,
            cwd=self.root / "external-work",
        )
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )

    def test_external_non_wine_partial_identity_outside_runtime_is_ignored(self) -> None:
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(
            115,
            data=unrelated_data,
            prefix=unrelated_prefix,
            comm="external-launcher",
            missing_data=True,
            cwd=self.root / "external-work",
        )
        found = SCAN.scan(
            self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
        )
        self.assertEqual(found, [])

    def test_likely_wine_partial_identity_outside_runtime_is_rejected(self) -> None:
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(
            116,
            data=unrelated_data,
            prefix=unrelated_prefix,
            comm="wineserver",
            missing_data=True,
        )
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )

    def test_external_non_wine_partial_identity_inside_runtime_is_rejected(self) -> None:
        self.write_process(
            117,
            data=self.data,
            prefix=self.prefix,
            comm="external-launcher",
            missing_data=True,
            cwd=self.root / "external-work",
        )
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )

    def test_external_partial_without_proven_external_cwd_is_rejected(self) -> None:
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(
            118,
            data=unrelated_data,
            prefix=unrelated_prefix,
            comm="external-launcher",
            missing_data=True,
        )
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
            )


if __name__ == "__main__":
    unittest.main()
