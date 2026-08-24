from __future__ import annotations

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
    def __init__(self, events: list[object], *, send_error: BaseException | None = None):
        self.events = events
        self.send_error = send_error

    def open(self, pid: int) -> int:
        self.events.append(("open", pid))
        return 91

    def send(self, pidfd: int, signal_number: int) -> None:
        self.events.append(("send", pidfd, signal_number))
        if self.send_error is not None:
            raise self.send_error

    def close(self, pidfd: int) -> None:
        self.events.append(("close", pidfd))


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

    def test_scan_exact_and_unrelated_prefix(self) -> None:
        self.write_process(101)
        unrelated_data = self.root / "other" / "compatdata"
        unrelated_prefix = unrelated_data / "pfx"
        self.write_process(102, data=unrelated_data, prefix=unrelated_prefix)
        found = SCAN.scan(
            self.proc, os.getuid(), str(self.runtime), str(self.data), str(self.prefix)
        )
        self.assertEqual(found, [("101", 42)])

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
