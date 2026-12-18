from __future__ import annotations

import argparse
import importlib.util
import json
import os
import pathlib
import re
import shutil
import signal
import secrets
import stat
import subprocess
import sys
import tempfile
import time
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
CAPTURE = load(ROOT / "tools" / "capture_observer_prefix_scan.py", "scan_capture")


PROBE_PHASE_FAILURE_REASONS = {
    "bootstrap": frozenset({"bootstrap-failed"}),
    "scope-validation": frozenset({"scope-validation-failed"}),
    "lifecycle-source": frozenset({"lifecycle-source-failed"}),
    "cgroup-enable": frozenset({"cgroup-enable-failed"}),
    "dummy-setup": frozenset({"dummy-setup-failed"}),
    "launcher-identity": frozenset({"launcher-identity-failed"}),
    "runner-cleanup": frozenset({"runner-cleanup-failed"}),
    "runtime-retain": frozenset({"runtime-retain-failed"}),
    "validation-write": frozenset({"validation-write-failed"}),
}
PROBE_PHASES = frozenset((*PROBE_PHASE_FAILURE_REASONS, "complete"))
PROBE_CLEANUP_REASONS_BY_STAGE = {
    "cleanup-prefix-scan": frozenset({"scope-invalid", "scan-failed"}),
    "cleanup-wineserver-helper": frozenset({"helper-timeout", "helper-identity"}),
    "cleanup-signal": frozenset({"signal-failed"}),
    "cleanup-final-zero-proof": frozenset({"processes-remain"}),
    "cleanup-tracked-finalization": frozenset({"tracked-process-finalization"}),
    "cleanup-reentrant": frozenset({"cleanup-reentrant"}),
    "cleanup-unknown": frozenset({"unknown"}),
    "runtime-retain-precondition": frozenset({"retain-precondition", "zero-proof-failed", "identity-failed"}),
}
PROBE_PHASES_BY_STAGE = {
    **{
        stage: frozenset({"runner-cleanup"})
        for stage in (
            "cleanup-prefix-scan",
            "cleanup-wineserver-helper",
            "cleanup-signal",
            "cleanup-final-zero-proof",
            "cleanup-tracked-finalization",
            "cleanup-reentrant",
            "cleanup-unknown",
        )
    },
    **{
        stage: frozenset({"runtime-retain"})
        for stage in (
            "runtime-retain-precondition",
        )
    },
}
PROBE_DIAGNOSTIC_MAX_BYTES = 512
PROBE_SCAN_DETAIL_MAX_BYTES = 4096
PROBE_SCAN_DETAIL_NONE = "none\n"
PROBE_SCAN_DETAIL_CREATED_MAX_BYTES = 128
PROBE_UNIT_IDENTITY_MAX_BYTES = 160
PROBE_UNIT_PATTERN = re.compile(
    r"^ogc-large-ref-merge-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$"
)


def probe_payload(status: int, phase: str, stage: str, reason: str) -> str:
    """Build the same bounded one-line shape emitted by the opt-in child."""
    return json.dumps(
        {
            "schema": 1,
            "event": "ogc-large-ref-merge-scope-probe",
            "status": status,
            "phase": phase,
            "stage": stage,
            "reason": reason,
        },
        separators=(",", ":"),
    ) + "\n"


def parse_probe_diagnostic(payload: str) -> dict[str, object]:
    """Strictly parse exactly one bounded probe diagnostic line."""
    if not isinstance(payload, str) or not payload.endswith("\n"):
        raise ValueError("probe diagnostic must end with one newline")
    body = payload[:-1]
    if not body or "\n" in body:
        raise ValueError("probe diagnostic must contain one JSON line")

    def pairs_without_duplicates(pairs: list[tuple[str, object]]) -> dict[str, object]:
        record: dict[str, object] = {}
        for key, value in pairs:
            if key in record:
                raise ValueError("probe diagnostic contains duplicate keys")
            record[key] = value
        return record

    record = json.loads(body, object_pairs_hook=pairs_without_duplicates)
    if not isinstance(record, dict):
        raise ValueError("probe diagnostic is not an object")
    expected_keys = {"schema", "event", "status", "phase", "stage", "reason"}
    if set(record) != expected_keys:
        raise ValueError("probe diagnostic keys changed")
    if type(record["schema"]) is not int or record["schema"] != 1:
        raise ValueError("probe diagnostic schema changed")
    if record["event"] != "ogc-large-ref-merge-scope-probe":
        raise ValueError("probe diagnostic event changed")
    status = record["status"]
    if type(status) is not int or status < 0 or status > 255:
        raise ValueError("probe diagnostic status is not bounded")
    phase = record["phase"]
    stage = record["stage"]
    reason = record["reason"]
    if not all(isinstance(value, str) for value in (phase, stage, reason)):
        raise ValueError("probe diagnostic phase/stage/reason types changed")
    if phase not in PROBE_PHASES:
        raise ValueError("probe diagnostic phase is not allowlisted")
    if phase == "complete":
        if status != 0 or stage != "none" or reason != "none":
            raise ValueError("complete probe diagnostic is inconsistent")
    elif stage == "none":
        if status == 0 or reason not in PROBE_PHASE_FAILURE_REASONS[phase]:
            raise ValueError("probe phase failure is inconsistent")
    elif stage in PROBE_CLEANUP_REASONS_BY_STAGE:
        if phase not in PROBE_PHASES_BY_STAGE[stage]:
            raise ValueError("probe diagnostic phase/stage combination changed")
        if status == 0 or reason not in PROBE_CLEANUP_REASONS_BY_STAGE[stage]:
            raise ValueError("probe cleanup stage/reason is inconsistent")
    else:
        raise ValueError("probe diagnostic stage is not allowlisted")
    return record


def read_bounded_probe_text(
    path: pathlib.Path, maximum: int, *, encoding: str = "ascii"
) -> str:
    """Read one bounded regular probe file without following replacement links."""
    before = os.lstat(path)
    if not stat_is_regular(before) or pathlib.Path(path).is_symlink():
        raise ValueError("probe file is not a regular non-symlink file")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_CLOEXEC", 0)
    fd = os.open(path, flags)
    try:
        held = os.fstat(fd)
        if not stat_is_regular(held) or held.st_dev != before.st_dev or held.st_ino != before.st_ino:
            raise ValueError("probe file identity changed while opening")
        if held.st_size > maximum:
            raise ValueError("probe file exceeds bounded size")
        chunks: list[bytes] = []
        total = 0
        while True:
            chunk = os.read(fd, maximum - total + 1)
            if not chunk:
                break
            chunks.append(chunk)
            total += len(chunk)
            if total > maximum:
                raise ValueError("probe file exceeds bounded read")
        after = os.fstat(fd)
        current = os.lstat(path)
        if (
            after.st_dev != held.st_dev
            or after.st_ino != held.st_ino
            or after.st_size != total
            or current.st_dev != held.st_dev
            or current.st_ino != held.st_ino
            or current.st_size != total
        ):
            raise ValueError("probe file changed after read")
        return b"".join(chunks).decode(encoding)
    finally:
        os.close(fd)


def read_probe_diagnostic(path: pathlib.Path) -> str:
    """Read one bounded regular diagnostic without following replacement links."""
    return read_bounded_probe_text(path, PROBE_DIAGNOSTIC_MAX_BYTES)


def read_probe_scan_detail(path: pathlib.Path) -> str:
    """Read bounded UTF-8 scanner detail without accepting control bytes."""
    payload = read_bounded_probe_text(
        path, PROBE_SCAN_DETAIL_MAX_BYTES, encoding="utf-8"
    )
    if "\x00" in payload:
        raise ValueError("scanner detail contains NUL")
    return payload


def read_probe_scan_creation(path: pathlib.Path, token: str) -> str:
    """Read the current-run exclusive creation marker for scanner detail."""
    payload = read_bounded_probe_text(
        path, PROBE_SCAN_DETAIL_CREATED_MAX_BYTES, encoding="ascii"
    )
    expected = f"created:{token}\n"
    if payload != expected:
        raise ValueError("scanner detail creation marker is not current-run authenticated")
    return payload


def validate_probe_scan_detail(payload: str, *, scan_failed: bool) -> str:
    if not isinstance(payload, str):
        raise ValueError("scanner detail is not text")
    if scan_failed:
        if not payload or payload == PROBE_SCAN_DETAIL_NONE:
            raise ValueError("scanner failure lacks detail")
    elif payload != PROBE_SCAN_DETAIL_NONE:
        raise ValueError("non-scan failure detail is not the exact none record")
    return payload


def stat_is_regular(metadata: os.stat_result) -> bool:
    return stat.S_ISREG(metadata.st_mode)


def stat_is_directory(metadata: os.stat_result) -> bool:
    return stat.S_ISDIR(metadata.st_mode)


def missing_probe_diagnostic_message(status: int, stderr: str, path: pathlib.Path) -> str:
    return (
        "probe produced no inner diagnostic; outer bootstrap versus inner writer "
        "failure remains Unknown: "
        f"status={status}, stderr={stderr!r}, diagnostic={path!r}"
    )


def read_probe_unit_identity(path: pathlib.Path) -> str:
    payload = read_bounded_probe_text(path, PROBE_UNIT_IDENTITY_MAX_BYTES)
    if payload.count("\n") != 1 or not payload.endswith("\n"):
        raise ValueError("probe unit identity is not one bounded line")
    unit = payload[:-1]
    if not PROBE_UNIT_PATTERN.fullmatch(unit):
        raise ValueError("probe unit identity is not allowlisted")
    return unit


def read_expected_probe_unit_identity(path: pathlib.Path, expected_unit: str) -> str:
    if not PROBE_UNIT_PATTERN.fullmatch(expected_unit):
        raise ValueError("expected probe unit is not allowlisted")
    published_unit = read_probe_unit_identity(path)
    if published_unit != expected_unit:
        raise ValueError("published probe unit does not match parent expectation")
    return expected_unit


def missing_probe_unit_message(status: int, stderr: str, path: pathlib.Path) -> str:
    return (
        "probe timeout has no authenticated unit identity; exact-unit cleanup "
        "was refused: "
        f"status={status}, stderr={stderr!r}, unit_file={path!r}"
    )


PROBE_UNIT_INTERMEDIATE_STATE = {
    "LoadState": "loaded",
    "ActiveState": "inactive",
    "SubState": "dead",
    "ControlGroup": "",
}
PROBE_UNIT_COLLECTED_STATE = {
    "LoadState": "not-found",
    "ActiveState": "inactive",
    "SubState": "dead",
    "ControlGroup": "",
}


def read_probe_unit_state(
    unit: str, *, runner=subprocess.run
) -> dict[str, str]:
    state = runner(
        [
            "systemctl",
            "--user",
            "show",
            unit,
            "--property=LoadState",
            "--property=ActiveState",
            "--property=SubState",
            "--property=ControlGroup",
        ],
        capture_output=True,
        text=True,
        check=False,
        timeout=2.0,
    )
    if state.returncode != 0:
        raise RuntimeError(f"exact probe unit state query failed: {state.returncode}")
    fields: dict[str, str] = {}
    for line in state.stdout.splitlines():
        key, separator, value = line.partition("=")
        if not separator or key in fields:
            raise RuntimeError("exact probe unit state output is malformed")
        fields[key] = value
    if fields not in (PROBE_UNIT_INTERMEDIATE_STATE, PROBE_UNIT_COLLECTED_STATE):
        raise RuntimeError(f"exact probe unit state is unexpected: {fields!r}")
    return fields


def prove_probe_unit_collected(unit: str, *, runner=subprocess.run) -> None:
    collected = runner(
        ["systemctl", "--user", "show", unit, "--property=LoadState", "--value"],
        capture_output=True,
        text=True,
        check=False,
        timeout=2.0,
    )
    if collected.returncode != 0 or collected.stdout.splitlines() != ["not-found"]:
        raise RuntimeError("exact probe unit was not proven collected")


def prove_probe_unit_collected_exact(unit: str, *, runner=subprocess.run) -> None:
    """Require the full collected state before accepting a normal completion."""
    fields = read_probe_unit_state(unit, runner=runner)
    if fields != PROBE_UNIT_COLLECTED_STATE:
        raise RuntimeError(f"exact probe unit was not fully collected: {fields!r}")
    prove_probe_unit_collected(unit, runner=runner)


def attest_probe_retained_root(
    path: pathlib.Path,
    directory_fd: int,
    expected_device: int,
    expected_inode: int,
    *,
    sentinel: pathlib.Path | None = None,
) -> None:
    """Attest the retained root against the parent-held directory descriptor."""
    held = os.fstat(directory_fd)
    if (
        not stat_is_directory(held)
        or held.st_dev != expected_device
        or held.st_ino != expected_inode
    ):
        raise ValueError("held retained-root identity changed")
    entry = os.lstat(path)
    if not stat_is_directory(entry):
        raise ValueError("retained root is not a directory")
    if entry.st_dev != expected_device or entry.st_ino != expected_inode:
        raise ValueError("retained root identity changed")
    flags = os.O_RDONLY | getattr(os, "O_DIRECTORY", 0)
    flags |= getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_CLOEXEC", 0)
    opened = os.open(path, flags)
    try:
        reopened = os.fstat(opened)
        if (
            not stat_is_directory(reopened)
            or reopened.st_dev != expected_device
            or reopened.st_ino != expected_inode
        ):
            raise ValueError("retained root no-follow open identity changed")
    finally:
        os.close(opened)
    if sentinel is not None and read_bounded_probe_text(sentinel, 128) != "retained\n":
        raise ValueError("retained-root sentinel changed")


def validate_probe_normal_completion(
    unit_identity: pathlib.Path,
    retained_root: pathlib.Path,
    retained_fd: int,
    retained_device: int,
    retained_inode: int,
    *,
    expected_unit: str,
    runner=subprocess.run,
    sentinel: pathlib.Path | None = None,
) -> str:
    """Validate unit collection and retained-root identity before status 0."""
    read_expected_probe_unit_identity(unit_identity, expected_unit)
    prove_probe_unit_collected_exact(expected_unit, runner=runner)
    attest_probe_retained_root(
        retained_root,
        retained_fd,
        retained_device,
        retained_inode,
        sentinel=sentinel,
    )
    return expected_unit


def launch_probe_client(child: pathlib.Path, *, popen=subprocess.Popen) -> object:
    """Start the owned probe client with Python-version-stable pipe kwargs."""
    return popen(
        ["bash", str(child)],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )


def stop_probe_unit(unit: str, *, runner=subprocess.run, ticks: int = 20) -> None:
    """Stop and prove collection for exactly one authenticated test unit."""
    if not PROBE_UNIT_PATTERN.fullmatch(unit):
        raise ValueError("probe unit identity is not allowlisted")
    stop = runner(
        ["systemctl", "--user", "stop", unit],
        capture_output=True,
        text=True,
        check=False,
        timeout=2.0,
    )
    if stop.returncode != 0:
        raise RuntimeError(f"exact probe unit stop failed: {stop.returncode}")
    for _ in range(ticks):
        active = runner(
            ["systemctl", "--user", "is-active", "--quiet", unit],
            capture_output=True,
            text=True,
            check=False,
            timeout=2.0,
        )
        if active.returncode == 0:
            time.sleep(0.05)
            continue
        if active.returncode not in (3, 4):
            raise RuntimeError(f"exact probe unit activity query failed: {active.returncode}")
        fields = read_probe_unit_state(unit, runner=runner)
        if active.returncode == 4:
            if fields != PROBE_UNIT_COLLECTED_STATE:
                raise RuntimeError("rc4 did not prove an already-collected unit")
            prove_probe_unit_collected(unit, runner=runner)
            return
        if fields == PROBE_UNIT_COLLECTED_STATE:
            prove_probe_unit_collected(unit, runner=runner)
            return
        time.sleep(0.05)
    raise TimeoutError("exact probe unit was not collected after bounded stop")


def finish_probe_client(process: object, timeout: float = 5.0) -> tuple[str, str]:
    """Reap the owned systemd-run client, terminating only after bounded wait."""
    try:
        return process.communicate(timeout=timeout)  # type: ignore[attr-defined]
    except subprocess.TimeoutExpired:
        process.terminate()  # type: ignore[attr-defined]
        try:
            return process.communicate(timeout=timeout)  # type: ignore[attr-defined]
        except subprocess.TimeoutExpired:
            process.kill()  # type: ignore[attr-defined]
            return process.communicate(timeout=timeout)  # type: ignore[attr-defined]


def reject_probe_timeout(
    timeout_error: BaseException,
    unit: str,
    client_status: object,
    retained_root: pathlib.Path,
) -> None:
    """A deadline breach is never a successful probe, even after late exit."""
    raise AssertionError(
        "probe exceeded its bounded deadline; late client completion cannot "
        f"be accepted: unit={unit!r}, client_status={client_status!r}, "
        f"retained_root={retained_root!r}, timeout={timeout_error!r}"
    )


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

    def set_parent_and_starttime(self, pid: int, parent: int, starttime: int) -> None:
        fields = ["0"] * 19
        fields[0] = str(parent)
        fields[18] = str(starttime)
        self.proc.joinpath(str(pid), "stat").write_text(
            f"{pid} (scope test) S {' '.join(fields)}\n", encoding="ascii"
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

    def test_authenticated_capture_helper_exclusion_requires_exact_child_identity(self) -> None:
        self.write_process(101)
        self.write_process(106)
        self.write_process(107)
        self.proc.joinpath("106", "environ").write_bytes(b"")
        # Even if the trusted helper inherits exact prefix variables, its
        # authenticated infrastructure identity must be excluded before env
        # ownership classification.
        self.proc.joinpath("107", "environ").write_bytes(
            f"WINEPREFIX={self.prefix}\0STEAM_COMPAT_DATA_PATH={self.data}\0".encode()
        )
        self.set_parent_and_starttime(106, 1, 42)
        self.set_parent_and_starttime(107, 106, 43)
        self.set_members(101, 106, 107)
        found = SCAN.scan(
            self.proc,
            os.getuid(),
            str(self.runtime),
            str(self.data),
            str(self.prefix),
            cgroup=self.held(),
            trusted_pid=106,
            trusted_starttime=42,
            trusted_helper_pid=107,
            trusted_helper_starttime=43,
        )
        self.assertEqual(found, [("101", 42)])

        self.set_parent_and_starttime(107, 999, 43)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
                trusted_pid=106,
                trusted_starttime=42,
                trusted_helper_pid=107,
                trusted_helper_starttime=43,
            )

    def test_capture_helper_wrong_start_uid_or_membership_fails_closed(self) -> None:
        self.write_process(106)
        self.write_process(107)
        self.proc.joinpath("106", "environ").write_bytes(b"")
        self.proc.joinpath("107", "environ").write_bytes(b"")
        self.set_parent_and_starttime(106, 1, 42)
        self.set_parent_and_starttime(107, 106, 43)
        self.set_members(106, 107)
        for helper_starttime, members, foreign_uid in (
            (44, (106, 107), False),
            (43, (106,), False),
            (43, (106, 107), True),
        ):
            with self.subTest(helper_starttime=helper_starttime, members=members, foreign_uid=foreign_uid):
                self.set_members(*members)
                self.proc.joinpath("107", "status").write_text(
                    f"Uid:\t{os.getuid() + 1}\t{os.getuid() + 1}\t{os.getuid() + 1}\t{os.getuid() + 1}\n"
                    if foreign_uid
                    else f"Uid:\t{os.getuid()}\t{os.getuid()}\t{os.getuid()}\t{os.getuid()}\n",
                    encoding="ascii",
                )
                with self.assertRaises(SCAN.ScanError):
                    SCAN.scan(
                        self.proc,
                        os.getuid(),
                        str(self.runtime),
                        str(self.data),
                        str(self.prefix),
                        cgroup=self.held(),
                        trusted_pid=106,
                        trusted_starttime=42,
                        trusted_helper_pid=107,
                        trusted_helper_starttime=helper_starttime,
                    )

    def test_unrelated_environmentless_cgroup_member_still_vetoes(self) -> None:
        self.write_process(101)
        self.write_process(106)
        self.write_process(107)
        self.write_process(108)
        self.proc.joinpath("106", "environ").write_bytes(b"")
        self.proc.joinpath("107", "environ").write_bytes(b"")
        self.proc.joinpath("108", "environ").write_bytes(b"")
        self.set_parent_and_starttime(106, 1, 42)
        self.set_parent_and_starttime(107, 106, 43)
        self.set_members(101, 106, 107, 108)
        with self.assertRaises(SCAN.ScanError):
            SCAN.scan(
                self.proc,
                os.getuid(),
                str(self.runtime),
                str(self.data),
                str(self.prefix),
                cgroup=self.held(),
                trusted_pid=106,
                trusted_starttime=42,
                trusted_helper_pid=107,
                trusted_helper_starttime=43,
            )

    def test_forged_helper_trust_is_rejected_for_verify_and_unscoped_scan(self) -> None:
        info = os.fstat(self.cgroup_fd)
        common = [
            "verify",
            str(self.proc),
            str(os.getuid()),
            str(self.runtime),
            str(self.data),
            str(self.prefix),
            "101",
            "42",
            "--cgroup-fd",
            str(self.cgroup_fd),
            "--cgroup-device",
            str(info.st_dev),
            "--cgroup-inode",
            str(info.st_ino),
            "--trusted-pid",
            "106",
            "--trusted-starttime",
            "42",
            "--trusted-helper-pid",
            "107",
            "--trusted-helper-starttime",
            "43",
        ]
        with self.assertRaises(SCAN.ScanError):
            SCAN.main(common)
        duplicate = list(common)
        duplicate[-3] = "106"
        duplicate[-1] = "42"
        with self.assertRaises(SCAN.ScanError):
            SCAN.main(duplicate)
        with self.assertRaises(SCAN.ScanError):
            SCAN.main(
                [
                    "scan",
                    str(self.proc),
                    str(os.getuid()),
                    str(self.runtime),
                    str(self.data),
                    str(self.prefix),
                    "--trusted-helper-pid",
                    "107",
                    "--trusted-helper-starttime",
                    "43",
                ]
            )

    def test_scanner_rejects_real_cgroup_sibling_forging_helper_chain(self) -> None:
        """A sibling cannot name a valid helper/runner pair and suppress it."""
        cgroup_relative = next(
            line.split("::", 1)[1]
            for line in pathlib.Path("/proc/self/cgroup").read_text().splitlines()
            if line.startswith("0::")
        )
        cgroup_path = pathlib.Path("/sys/fs/cgroup") / cgroup_relative.lstrip("/")
        cgroup_fd = os.open(cgroup_path, os.O_RDONLY | os.O_DIRECTORY)
        sibling = subprocess.Popen(
            [sys.executable, "-c", "import time; time.sleep(30)"],
            close_fds=True,
        )
        try:
            cgroup_info = os.fstat(cgroup_fd)
            sibling_starttime = SCAN.process_starttime(
                pathlib.Path(f"/proc/{sibling.pid}/stat").read_bytes(), sibling.pid
            )
            runner_starttime = SCAN.process_starttime(
                pathlib.Path("/proc/self/stat").read_bytes(), os.getpid()
            )
            result = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "scripts" / "observer-prefix-process-scan.py"),
                    "scan",
                    "/proc",
                    str(os.getuid()),
                    str(self.runtime),
                    str(self.data),
                    str(self.prefix),
                    "--cgroup-fd", str(cgroup_fd),
                    "--cgroup-device", str(cgroup_info.st_dev),
                    "--cgroup-inode", str(cgroup_info.st_ino),
                    "--trusted-pid", str(os.getpid()),
                    "--trusted-starttime", str(runner_starttime),
                    "--trusted-helper-pid", str(sibling.pid),
                    "--trusted-helper-starttime", str(sibling_starttime),
                ],
                pass_fds=(cgroup_fd,),
                close_fds=True,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 3, result.stderr)
            self.assertIn("directly parented by the trusted capture helper", result.stderr)
        finally:
            os.close(cgroup_fd)
            sibling.terminate()
            sibling.wait(timeout=5)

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

        with self.assertRaises(SCAN.SignalRefusal) as refusal:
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
        self.assertEqual(refusal.exception.token, SCAN.SIGNAL_CGROUP_REFUSED)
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
                "  if [ \"$1\" = env ] || [ \"$1\" = /usr/bin/env ]; then shift; exec /usr/bin/env \"$@\"; fi\n"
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

    def test_fake_systemd_scope_reexec_uses_hermetic_environment(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            fake_bin = root / "bin"
            fake_bin.mkdir()
            args_file = root / "args"
            marker = root / "bash-env-executed"
            bash_env = root / "hostile-bash-env"
            bash_env.write_text(
                f"if [[ \"${{OBSERVER_SCOPE_INNER:-}}\" == 1 ]]; then touch {shlex_quote(marker)}; fi\n",
                encoding="ascii",
            )
            fake_systemctl = fake_bin / "systemctl"
            fake_systemctl.write_text("#!/bin/sh\nexit 0\n", encoding="ascii")
            fake_systemctl.chmod(0o700)
            fake_systemd = fake_bin / "systemd-run"
            fake_systemd.write_text(
                "#!/bin/sh\n"
                f"printf '%s\\n' \"$*\" >{shlex_quote(args_file)}\n"
                "while [ $# -gt 0 ]; do\n"
                "  if [ \"$1\" = env ] || [ \"$1\" = /usr/bin/env ]; then shift; exec /usr/bin/env \"$@\"; fi\n"
                "  shift\n"
                "done\nexit 97\n",
                encoding="ascii",
            )
            fake_systemd.chmod(0o700)
            child = root / "child.sh"
            child.write_text(
                "#!/usr/bin/env bash\n"
                "set -euo pipefail\n"
                "[[ -z \"${BASH_ENV:-}\" ]]\n"
                "[[ -z \"${PYTHONPATH:-}\" ]]\n"
                "[[ -z \"${PYTHONHOME:-}\" ]]\n"
                "[[ -z \"${LD_PRELOAD:-}\" ]]\n"
                "[[ -z \"${LD_LIBRARY_PATH:-}\" ]]\n"
                "[[ \"${PATH}\" == /usr/bin:/bin ]]\n"
                f"[[ \"${{HOME}}\" == {shlex_quote(pathlib.Path.home().resolve())} ]]\n"
                "[[ \"${XDG_RUNTIME_DIR}\" == /run/user/* ]]\n"
                "[[ \"${DBUS_SESSION_BUS_ADDRESS}\" == unix:path=/run/user/*/bus ]]\n"
                "printf '%s\\n' \"$OBSERVER_SCOPE_INNER $OBSERVER_SCOPE_UNIT\"\n",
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
                env={
                    **os.environ,
                    "PATH": str(fake_bin) + os.pathsep + os.environ["PATH"],
                    "BASH_ENV": str(bash_env),
                    "PYTHONPATH": "/tmp/hostile-python",
                    "PYTHONHOME": "/tmp/hostile-python-home",
                    "LD_PRELOAD": "/tmp/hostile-preload.so",
                    "LD_LIBRARY_PATH": "/tmp/hostile-libs",
                },
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse(marker.exists())
            self.assertRegex(result.stdout, r"^1 ogc-large-ref-merge-.*\.service$")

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

    def test_probe_harness_registers_runtime_and_cgroup_before_external_child(self) -> None:
        source = pathlib.Path(__file__).read_text(encoding="utf-8")
        runtime_open = '"  exec {runtime_directory_fd}<\\"${runtime_root}\\"\\n"'
        self.assertIn(runtime_open, source)
        self.assertIn(
            '"  observer_register_sensitive_fd \\"${OBSERVER_CGROUP_DIR_FD}\\"\\n"',
            source,
        )
        self.assertIn(
            '"  observer_register_sensitive_fd \\"${runtime_directory_fd}\\"\\n"',
            source,
        )
        self.assertIn('"  ( observer_close_sensitive_fds_in_child\\n"', source)
        runtime_stat = source.index(
            '"  runtime_directory_device=\\"$(stat -Lc \'%d\' /proc/self/fd/${runtime_directory_fd})\\"\\n"'
        )
        runtime_register = source.index(
            '"  observer_register_sensitive_fd \\"${runtime_directory_fd}\\"\\n"'
        )
        self.assertLess(
            source.index('"  exec {runtime_directory_fd}<\\"${runtime_root}\\"\\n"'),
            runtime_stat,
        )
        self.assertLess(runtime_stat, runtime_register)
        self.assertLess(
            runtime_register,
            source.index('"  ( observer_close_sensitive_fds_in_child\\n"'),
        )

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
            runtime_fd_setup = (
                f"exec {{runtime_directory_fd}}<{shlex_quote(runtime)}; "
                "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd}); "
                "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd}); "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_directory_device}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_directory_inode}; "
                "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE; "
            )
            command = (
                "set -eu; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                + runtime_fd_setup +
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

    def test_scan_without_held_runtime_directory_fd_fails_closed(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            scanner = root / "scanner.py"
            scanner.write_text("print('1 2')\n", encoding="ascii")
            command = (
                "set -u; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                "if observer_prefix_scan; then exit 1; else rc=$?; fi; "
                "printf '%s|%s' \"${rc}\" \"${OBSERVER_PREFIX_SCAN_DETAIL}\""
            )
            result = subprocess.run(
                ["bash", "-c", command], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(
                result.stdout,
                "2|descriptor-bound runtime directory identity is missing",
            )

    def test_scanner_output_cap_fails_closed_without_truncating_detail(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            scanner = root / "scanner.sh"
            scanner.write_text("#!/bin/sh\nprintf '%s' 'xxxxxxxxxxxxxxxxxxxxxxxx'\n", encoding="ascii")
            scanner.chmod(0o700)
            runtime_fd_setup = (
                f"exec {{runtime_directory_fd}}<{shlex_quote(runtime)}; "
                "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd}); "
                "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd}); "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_directory_device}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_directory_inode}; "
                "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE; "
            )
            command = (
                "set -eu; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                + runtime_fd_setup +
                f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                "OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES=8; "
                "export OBSERVER_PREFIX_SCAN_TOOL OBSERVER_PREFIX_RUNTIME_ROOT "
                "OBSERVER_PREFIX_DATA_PATH OBSERVER_PREFIX_PATH; "
                "if observer_prefix_scan; then exit 1; fi; "
                "printf '%s|%s\n' \"${OBSERVER_PREFIX_SCAN_STATUS}\" \"${OBSERVER_PREFIX_SCAN_DETAIL}\""
            )
            result = subprocess.run(
                ["bash", "-c", command],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "125|scanner output exceeded bounded output limit\n")

    def test_capture_refusal_protocol_is_bounded_and_lifecycle_decodes_exactly(self) -> None:
        messages: tuple[Exception, ...] = (
            CAPTURE.CaptureError("é\n/tmp/private\tcontrol"),
            OSError("path=/tmp/runtime/with spaces"),
            ValueError("malformed\tline"),
        )
        for error in messages:
            with self.subTest(error=type(error).__name__):
                protocol = CAPTURE.error_protocol(error)
                match = re.fullmatch(r"error_size=([0-9]+) error_payload=([0-9a-f]+)", protocol)
                self.assertIsNotNone(match)
                assert match is not None
                payload = bytes.fromhex(match.group(2))
                self.assertEqual(int(match.group(1)), len(payload))
                self.assertGreater(len(payload), 0)
                self.assertLessEqual(len(payload), CAPTURE.MAX_ERROR_BYTES)
                self.assertEqual(
                    payload.decode("ascii"),
                    str(error).encode("ascii", errors="backslashreplace").decode("ascii"),
                )

        oversized = CAPTURE.error_protocol(CAPTURE.CaptureError("x" * 4096))
        self.assertEqual(
            bytes.fromhex(oversized.split("error_payload=", 1)[1]),
            CAPTURE.ERROR_FALLBACK,
        )

        class ExplodingString(Exception):
            def __str__(self) -> str:
                raise RuntimeError("string conversion failed")

        self.assertEqual(
            bytes.fromhex(
                CAPTURE.error_protocol(ExplodingString()).split(
                    "error_payload=", 1
                )[1]
            ),
            CAPTURE.ERROR_FALLBACK,
        )

        protocol_cases = [
            (
                CAPTURE.error_protocol(error),
                "descriptor-bound scanner capture refused: "
                + str(error).encode("ascii", errors="backslashreplace").decode("ascii"),
                2,
                True,
            )
            for error in messages
        ]
        protocol_cases.extend(
            (
                protocol,
                "descriptor-bound scanner capture failed",
                2,
                True,
            )
            for protocol in (
                "error_size=1 error_payload=6162",
                "error_size=1 error_payload=00",
                "error_size=513 error_payload=61",
                "error_size=1 error_payload=6g",
                "error_size=1 error_payload=61 error_payload=61\n",
                "error_size=1 error_payload=61\nextra",
                "error_size=1 error_payload=61\n\n",
                "error_size=01 error_payload=61",
                "error_size=008 error_payload=616263",
                "error_size=1\terror_payload=61",
                "error_size=1 error_payload=ff",
            )
        )
        protocol_cases.append(
            (CAPTURE.error_protocol(messages[0]), "descriptor-bound scanner capture failed", 0, True)
        )
        protocol_cases.append(
            ("error_size=1 error_payload=61", "descriptor-bound scanner capture failed", 2, False)
        )
        protocol_cases.extend(
            (
                protocol,
                "descriptor-bound scanner capture failed",
                0,
                append_newline,
            )
            for protocol, append_newline in (
                ("status=0 overflow=0 size=0 payload=\n", True),
                ("status=0 overflow=0 size=0 payload=", False),
                ("status=0\toverflow=0 size=0 payload=", True),
            )
        )
        for protocol, expected_message, helper_status, append_newline in protocol_cases:
            with self.subTest(protocol=protocol):
                with tempfile.TemporaryDirectory() as temporary:
                    root = pathlib.Path(temporary)
                    runtime = root / "runtime"
                    data = runtime / "compatdata"
                    prefix = data / "pfx"
                    prefix.mkdir(parents=True)
                    scanner = root / "scanner.py"
                    scanner.write_text("print('never')\n", encoding="ascii")
                    capture = root / "capture.py"
                    capture.write_text(
                        f"import sys\nsys.stdout.write({(protocol + (chr(10) if append_newline else ''))!r})\n"
                        f"raise SystemExit({helper_status})\n",
                        encoding="ascii",
                    )
                    runtime_fd_setup = (
                        f"exec {{runtime_directory_fd}}<{shlex_quote(runtime)}; "
                        "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd}); "
                        "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd}); "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}; "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_directory_device}; "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_directory_inode}; "
                        "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE; "
                    )
                    command = (
                        "set -u; "
                        f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                        + runtime_fd_setup
                        + f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                        + f"OBSERVER_PREFIX_SCAN_CAPTURE_TOOL={shlex_quote(capture)}; "
                        + f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                        + f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                        + f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                        + "if observer_prefix_scan; then function_rc=0; else function_rc=$?; fi; "
                        + "printf '%s|%s' \"${function_rc}\" \"${OBSERVER_PREFIX_SCAN_STATUS}\"; "
                        + "printf '|%s' \"${OBSERVER_PREFIX_SCAN_DETAIL}\""
                    )
                    result = subprocess.run(
                        ["bash", "-c", command],
                        capture_output=True,
                        text=True,
                        check=False,
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(
                        result.stdout,
                        f"2|2|{expected_message}",
                    )

        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            result = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "tools" / "capture_observer_prefix_scan.py"),
                    "--runtime-fd", "1",
                    "--runtime-device", "1",
                    "--runtime-inode", "1",
                    "--limit", "8",
                    "--scanner", str(root / "missing.py"),
                    "--proc-root", "/proc",
                    "--uid", str(os.getuid()),
                    "--runtime-root", str(runtime),
                    "--data-path", str(data),
                    "--prefix-path", str(prefix),
                ],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 2)
            self.assertRegex(result.stdout, r"^error_size=[1-9][0-9]* error_payload=[0-9a-f]+\n$")
            self.assertEqual(result.stderr, "")

    def test_lifecycle_coproc_preserves_framing_and_direct_helper_parent(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            scanner = root / "scanner.py"
            scanner.write_text("print('unused')\n", encoding="ascii")
            marker = root / "parent-marker"
            capture = root / "capture.py"
            capture.write_text(
                "import os, pathlib, sys\n"
                "pathlib.Path(os.environ['PARENT_MARKER']).write_text(\n"
                "    f'{os.getppid()}:{os.environ[\"PARENT_PID\"]}', encoding='ascii'\n"
                ")\n"
                "sys.stderr.write('untrusted helper stderr\\n')\n"
                "print('status=0 overflow=0 size=0 payload=')\n",
                encoding="ascii",
            )
            runtime_fd_setup = (
                f"exec {{runtime_directory_fd}}<{shlex_quote(runtime)}; "
                "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd}); "
                "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd}); "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_directory_device}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_directory_inode}; "
                "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE; "
            )
            command = (
                "set -u; "
                "PARENT_PID=$$; export PARENT_PID; "
                f"PARENT_MARKER={shlex_quote(marker)}; export PARENT_MARKER; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                + runtime_fd_setup
                + f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                + f"OBSERVER_PREFIX_SCAN_CAPTURE_TOOL={shlex_quote(capture)}; "
                + f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                + f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                + f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                + "export OBSERVER_PREFIX_SCAN_TOOL OBSERVER_PREFIX_SCAN_CAPTURE_TOOL "
                "OBSERVER_PREFIX_RUNTIME_ROOT OBSERVER_PREFIX_DATA_PATH OBSERVER_PREFIX_PATH; "
                + "if observer_prefix_scan; then rc=0; else rc=$?; fi; "
                + "printf '%s|%s|%s' \"${rc}\" \"${OBSERVER_PREFIX_SCAN_STATUS}\" "
                "\"${OBSERVER_PREFIX_SCAN_DETAIL}\""
            )
            result = subprocess.run(
                ["bash", "-c", command],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stderr, "")
            self.assertEqual(result.stdout, "0|0|")
            helper_pid, parent_pid = marker.read_text(encoding="ascii").split(":")
            self.assertEqual(helper_pid, parent_pid)

    def test_descriptor_bound_capture_runs_scanner_and_removes_attested_entry(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            scanner = root / "scanner.py"
            scanner.write_text(
                "import sys\n"
                "sys.stdout.write('1 12345\\n')\n",
                encoding="ascii",
            )
            runtime_fd = os.open(runtime, os.O_RDONLY | os.O_DIRECTORY)
            info = os.fstat(runtime_fd)
            result = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "tools" / "capture_observer_prefix_scan.py"),
                    "--runtime-fd", str(runtime_fd),
                    "--runtime-device", str(info.st_dev),
                    "--runtime-inode", str(info.st_ino),
                    "--limit", "8",
                    "--scanner", str(scanner),
                    "--proc-root", str(self.proc),
                    "--uid", str(os.getuid()),
                    "--runtime-root", str(runtime),
                    "--data-path", str(data),
                    "--prefix-path", str(prefix),
                ],
                pass_fds=(runtime_fd,),
                close_fds=True,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertRegex(result.stdout, r"^status=0 overflow=0 size=8 payload=\\x")
            self.assertEqual(
                [entry.name for entry in runtime.iterdir() if entry.name.startswith(".")],
                [],
            )
            # Replacing the runtime pathname after the descriptor is held
            # must not redirect capture creation into the replacement root.
            original_runtime = root / "runtime-original"
            runtime.rename(original_runtime)
            (runtime / "compatdata" / "pfx").mkdir(parents=True)
            replacement = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "tools" / "capture_observer_prefix_scan.py"),
                    "--runtime-fd", str(runtime_fd),
                    "--runtime-device", str(info.st_dev),
                    "--runtime-inode", str(info.st_ino),
                    "--limit", "8",
                    "--scanner", str(scanner),
                    "--proc-root", str(self.proc),
                    "--uid", str(os.getuid()),
                    "--runtime-root", str(runtime),
                    "--data-path", str(runtime / "compatdata"),
                    "--prefix-path", str(runtime / "compatdata" / "pfx"),
                ],
                pass_fds=(runtime_fd,),
                close_fds=True,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(replacement.returncode, 0, replacement.stderr)
            self.assertEqual(
                [entry.name for entry in original_runtime.iterdir()
                 if entry.name.startswith(".")],
                [],
            )
            self.assertEqual(
                [entry.name for entry in runtime.iterdir()
                 if entry.name.startswith(".")],
                [],
            )
            # The capture helper now authenticates its own membership before
            # spawning the scanner.  Hold the current read-only unified
            # cgroup so the real test and child PIDs are present without
            # moving any process or mutating host cgroup state.
            cgroup_relative = next(
                line.split("::", 1)[1]
                for line in pathlib.Path("/proc/self/cgroup").read_text().splitlines()
                if line.startswith("0::")
            )
            cgroup_path = pathlib.Path("/sys/fs/cgroup") / cgroup_relative.lstrip("/")
            cgroup_fd = os.open(cgroup_path, os.O_RDONLY | os.O_DIRECTORY)
            other_path = root / "other-held-file"
            other_path.write_bytes(b"held only by parent")
            other_fd = os.open(other_path, os.O_RDONLY)
            marker = root / "fd-marker"
            fd_scanner = root / "fd-scanner.py"
            fd_scanner.write_text(
                "import os, sys\n"
                "marker = os.environ['TEST_FD_MARKER']\n"
                "def openable(fd):\n"
                "    try:\n"
                "        os.fstat(fd)\n"
                "        return 1\n"
                "    except OSError:\n"
                "        return 0\n"
                "args = sys.argv\n"
                "if '--cgroup-fd' in args:\n"
                "    cfd = int(args[args.index('--cgroup-fd') + 1])\n"
                "    cgroup = openable(cfd)\n"
                "    with open(f'/proc/self/fd/{cfd}/cgroup.procs', 'rb') as stream:\n"
                "        stream.read()\n"
                "else:\n"
                "    cgroup = 0\n"
                "runtime = openable(int(os.environ['TEST_RUNTIME_FD']))\n"
                "other = openable(int(os.environ['TEST_OTHER_FD']))\n"
                "open(marker, 'w', encoding='ascii').write(f'cgroup={cgroup};runtime={runtime};other={other}')\n",
                encoding="ascii",
            )
            cgroup_info = os.fstat(cgroup_fd)
            trusted_starttime = SCAN.process_starttime(
                pathlib.Path("/proc/self/stat").read_bytes(), os.getpid()
            )
            helper_base = [
                sys.executable,
                str(ROOT / "tools" / "capture_observer_prefix_scan.py"),
                "--runtime-fd", str(runtime_fd),
                "--runtime-device", str(info.st_dev),
                "--runtime-inode", str(info.st_ino),
                "--limit", "8",
                "--scanner", str(fd_scanner),
                "--proc-root", str(self.proc),
                "--uid", str(os.getuid()),
                "--runtime-root", str(runtime),
                "--data-path", str(runtime / "compatdata"),
                "--prefix-path", str(runtime / "compatdata" / "pfx"),
            ]
            helper_env = {
                **os.environ,
                "TEST_FD_MARKER": str(marker),
                "TEST_RUNTIME_FD": str(runtime_fd),
                "TEST_OTHER_FD": str(other_fd),
            }
            scoped = subprocess.run(
                helper_base
                + [
                    "--cgroup-fd", str(cgroup_fd),
                    "--cgroup-device", str(cgroup_info.st_dev),
                    "--cgroup-inode", str(cgroup_info.st_ino),
                    "--trusted-pid", str(os.getpid()),
                    "--trusted-starttime", str(trusted_starttime),
                ],
                env=helper_env,
                pass_fds=(runtime_fd, cgroup_fd, other_fd),
                close_fds=True,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(scoped.returncode, 0, scoped.stderr)
            self.assertEqual(marker.read_text(encoding="ascii"), "cgroup=1;runtime=0;other=0")
            # The trusted capture helper was given both authenticated
            # descriptors, but its scanner child received only cgroup_fd.
            # The parent still owns both capabilities after the child exits.
            os.fstat(runtime_fd)
            os.fstat(cgroup_fd)
            external_marker = root / "external-fd-marker"
            external_child = root / "external-child.sh"
            external_child.write_text(
                "#!/usr/bin/env bash\n"
                "set -eu\n"
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}\n"
                f"OBSERVER_SENSITIVE_FDS='{runtime_fd} {cgroup_fd}'\n"
                "export OBSERVER_SENSITIVE_FDS\n"
                "observer_close_sensitive_fds_in_child\n"
                "python3 -c 'import os,sys\n"
                "out=[]\n"
                "for fd in map(int,sys.argv[2:]):\n"
                " try:\n"
                "  os.fstat(fd); out.append(\"1\")\n"
                " except OSError:\n"
                "  out.append(\"0\")\n"
                "open(sys.argv[1],\"w\",encoding=\"ascii\").write(\"\".join(out))' "
                f"{shlex_quote(external_marker)} {runtime_fd} {cgroup_fd}\n",
                encoding="ascii",
            )
            external_child.chmod(0o700)
            external = subprocess.run(
                ["bash", str(external_child)],
                pass_fds=(runtime_fd, cgroup_fd),
                close_fds=True,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(external.returncode, 0, external.stderr)
            self.assertEqual(external_marker.read_text(encoding="ascii"), "00")
            os.fstat(runtime_fd)
            os.fstat(cgroup_fd)
            marker.unlink()
            unscoped = subprocess.run(
                helper_base,
                env=helper_env,
                pass_fds=(runtime_fd, other_fd),
                close_fds=True,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(unscoped.returncode, 0, unscoped.stderr)
            self.assertEqual(marker.read_text(encoding="ascii"), "cgroup=0;runtime=0;other=0")
            child_marker = root / "long-scanner-pid"
            long_scanner = root / "long-scanner.py"
            long_scanner.write_text(
                "import os, pathlib, sys, time\n"
                "pathlib.Path(os.environ['TEST_LONG_SCANNER_PID']).write_text(str(os.getpid()))\n"
                "sys.stdout.write('x')\n"
                "sys.stdout.flush()\n"
                "time.sleep(30)\n",
                encoding="ascii",
            )
            capture_args = argparse.Namespace(
                runtime_fd=runtime_fd,
                runtime_device=info.st_dev,
                runtime_inode=info.st_ino,
                limit=8,
                scanner=str(long_scanner),
                proc_root=str(self.proc),
                uid=os.getuid(),
                runtime_root=str(runtime),
                data_path=str(runtime / "compatdata"),
                prefix_path=str(runtime / "compatdata" / "pfx"),
                cgroup_fd=None,
                cgroup_device=None,
                cgroup_inode=None,
                trusted_pid=None,
                trusted_starttime=None,
            )
            with mock.patch.dict(os.environ, {"TEST_LONG_SCANNER_PID": str(child_marker)}):
                with mock.patch.object(
                    CAPTURE, "write_all", side_effect=CAPTURE.CaptureError("forced write failure")
                ):
                    with self.assertRaises(CAPTURE.CaptureError):
                        CAPTURE.run_capture(capture_args)
            child_pid = int(child_marker.read_text(encoding="ascii"))
            with self.assertRaises(ProcessLookupError):
                os.kill(child_pid, 0)
            os.close(cgroup_fd)
            os.close(other_fd)
            os.close(runtime_fd)

    def test_anonymous_capture_requires_tmpfile_and_unlinked_regular_file(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime_fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
            try:
                fd, info = CAPTURE.open_anonymous_capture(runtime_fd)
                self.assertTrue(stat.S_ISREG(info.st_mode))
                self.assertEqual(info.st_nlink, 0)
                os.close(fd)
                self.assertEqual(list(root.iterdir()), [])
                with mock.patch.object(
                    CAPTURE.os, "open", side_effect=OSError(95, "operation unsupported")
                ):
                    with self.assertRaises(CAPTURE.CaptureError):
                        CAPTURE.open_anonymous_capture(runtime_fd)
                fake_info = mock.Mock(
                    st_mode=stat.S_IFDIR,
                    st_nlink=0,
                    st_dev=info.st_dev,
                    st_ino=info.st_ino,
                )
                actual_fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY)
                try:
                    with mock.patch.object(CAPTURE.os, "open", return_value=actual_fd):
                        with mock.patch.object(CAPTURE.os, "fstat", return_value=fake_info):
                            with self.assertRaises(CAPTURE.CaptureError):
                                CAPTURE.open_anonymous_capture(runtime_fd)
                finally:
                    try:
                        os.close(actual_fd)
                    except OSError:
                        pass
            finally:
                os.close(runtime_fd)

    def test_scanner_capture_preserves_newline_edges_and_rejects_extreme_limit(self) -> None:
        cases = (
            # limit+1 with one or multiple trailing newlines must be rejected
            # even though command substitution would previously strip them.
            ("1 123456\n", 0, 125, 1, "scanner output exceeded bounded output limit"),
            ("1 12345\n\n", 7, 125, 1, "scanner output exceeded bounded output limit"),
            ("1 12345\n", 0, 0, 0, "1 12345\n"),
            ("1 123456", 7, 7, 1, "1 123456"),
        )
        for index, (payload, scanner_status, expected_status, expected_rc, expected_detail) in enumerate(cases):
            with self.subTest(index=index, payload=payload, scanner_status=scanner_status):
                with tempfile.TemporaryDirectory() as temporary:
                    root = pathlib.Path(temporary)
                    runtime = root / "runtime"
                    data = runtime / "compatdata"
                    prefix = data / "pfx"
                    prefix.mkdir(parents=True)
                    scanner = root / "scanner.py"
                    scanner.write_text(
                        "import sys\n"
                        f"sys.stdout.write({payload!r})\n"
                        f"raise SystemExit({scanner_status})\n",
                        encoding="utf-8",
                    )
                    result_path = root / "result"
                    status_path = root / "status"
                    detail_path = root / "detail"
                    runtime_fd_setup = (
                        f"exec {{runtime_directory_fd}}<{shlex_quote(runtime)}; "
                        "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd}); "
                        "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd}); "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}; "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_directory_device}; "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_directory_inode}; "
                        "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD "
                        "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE; "
                    )
                    command = (
                        "set -u; "
                        f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                        + runtime_fd_setup +
                        f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                        f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                        f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                        f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                        "OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES=8; "
                        "export OBSERVER_PREFIX_SCAN_TOOL OBSERVER_PREFIX_RUNTIME_ROOT "
                        "OBSERVER_PREFIX_DATA_PATH OBSERVER_PREFIX_PATH; "
                        "if observer_prefix_scan; then function_rc=0; else function_rc=$?; fi; "
                        f"printf '%s' \"${{function_rc}}\" >{shlex_quote(result_path)}; "
                        f"printf '%s' \"${{OBSERVER_PREFIX_SCAN_STATUS}}\" >{shlex_quote(status_path)}; "
                        f"printf '%s' \"${{OBSERVER_PREFIX_SCAN_DETAIL}}\" >{shlex_quote(detail_path)}"
                    )
                    result = subprocess.run(
                        ["bash", "-c", command],
                        capture_output=True,
                        text=True,
                        check=False,
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(int(result_path.read_text(encoding="ascii")), expected_rc)
                    self.assertEqual(int(status_path.read_text(encoding="ascii")), expected_status)
                    self.assertEqual(detail_path.read_text(encoding="utf-8"), expected_detail)

        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            runtime = root / "runtime"
            data = runtime / "compatdata"
            prefix = data / "pfx"
            prefix.mkdir(parents=True)
            scanner = root / "scanner.sh"
            scanner.write_text("#!/bin/sh\nprintf '%s' never-run\n", encoding="ascii")
            scanner.chmod(0o700)
            runtime_fd_setup = (
                f"exec {{runtime_directory_fd}}<{shlex_quote(runtime)}; "
                "runtime_directory_device=$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd}); "
                "runtime_directory_inode=$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd}); "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=${runtime_directory_fd}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=${runtime_directory_device}; "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=${runtime_directory_inode}; "
                "export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD "
                "OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE; "
            )
            command = (
                "set -u; "
                f"source {shlex_quote(ROOT / 'scripts' / 'observer-process-lifecycle.sh')}; "
                + runtime_fd_setup +
                f"OBSERVER_PREFIX_SCAN_TOOL={shlex_quote(scanner)}; "
                f"OBSERVER_PREFIX_RUNTIME_ROOT={shlex_quote(runtime)}; "
                f"OBSERVER_PREFIX_DATA_PATH={shlex_quote(data)}; "
                f"OBSERVER_PREFIX_PATH={shlex_quote(prefix)}; "
                "OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES=999999999999999999999999; "
                "export OBSERVER_PREFIX_SCAN_TOOL OBSERVER_PREFIX_RUNTIME_ROOT "
                "OBSERVER_PREFIX_DATA_PATH OBSERVER_PREFIX_PATH; "
                "if observer_prefix_scan; then function_rc=0; else function_rc=$?; fi; "
                "printf '%s|%s|%s' \"${function_rc}\" \"${OBSERVER_PREFIX_SCAN_STATUS}\" "
                "\"${OBSERVER_PREFIX_SCAN_DETAIL}\""
            )
            result = subprocess.run(
                ["bash", "-c", command], capture_output=True, text=True, check=False
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(
                result.stdout,
                "2|2|scanner output limit is invalid",
            )

    def test_scan_detail_writer_uses_byte_cap_and_exclusive_current_run_marker(self) -> None:
        token = secrets.token_hex(16)
        stale_token = secrets.token_hex(16)
        detail = self.root / "cleanup-scan-detail"
        created = self.root / "cleanup-scan-detail.created"
        detail.write_text("old-valid-detail\n", encoding="ascii")
        created.write_text(f"created:{stale_token}\n", encoding="ascii")
        writer = (
            "set -u; "
            f"detail_path={shlex_quote(detail)}; "
            f"created_path={shlex_quote(created)}; "
            f"token={shlex_quote(token)}; "
            "write_detail() { local LC_ALL=C; local value=\"$1\"; "
            "if (( ${#value} > 4096 )); then return 1; fi; "
            "( set -C; printf '%s' \"${value}\" >\"${detail_path}\" ) || return 1; "
            "( set -C; printf 'created:%s\\n' \"${token}\" >\"${created_path}\" ) || return 1; }; "
            "if write_detail 'new-value\\n'; then exit 1; fi"
        )
        result = subprocess.run(
            ["bash", "-c", writer], capture_output=True, text=True, check=False
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(detail.read_text(encoding="ascii"), "old-valid-detail\n")
        self.assertEqual(created.read_text(encoding="ascii"), f"created:{stale_token}\n")
        with self.assertRaises(ValueError):
            read_probe_scan_creation(created, token)

        exact = "é" * 2048  # 4096 bytes in UTF-8.
        oversize = exact + "é"
        exact_path = self.root / "exact-detail"
        exact_writer = (
            "set -u; "
            f"exact={shlex_quote(exact)}; oversize={shlex_quote(oversize)}; "
            "byte_count() { local LC_ALL=C; local value=\"$1\"; "
            "printf '%s' \"${#value}\"; }; "
            "[[ $(byte_count \"${exact}\") == 4096 ]]; "
            "[[ $(byte_count \"${oversize}\") == 4098 ]]; "
            f"( set -C; printf '%s' \"${{exact}}\" >{shlex_quote(exact_path)} ); "
            "[[ $(byte_count \"${oversize}\") -gt 4096 ]]"
        )
        result = subprocess.run(
            ["bash", "-c", exact_writer], capture_output=True, text=True, check=False
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(exact_path.read_bytes(), exact.encode("utf-8"))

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

    def test_probe_diagnostic_accepts_success_and_pre_scope_failure(self) -> None:
        success = parse_probe_diagnostic(probe_payload(0, "complete", "none", "none"))
        self.assertEqual(success["phase"], "complete")
        failure = parse_probe_diagnostic(
            probe_payload(1, "scope-validation", "none", "scope-validation-failed")
        )
        self.assertEqual(failure["status"], 1)

    def test_probe_diagnostic_accepts_cleanup_and_root_removal_failures(self) -> None:
        cleanup = parse_probe_diagnostic(
            probe_payload(1, "runner-cleanup", "cleanup-prefix-scan", "scan-failed")
        )
        self.assertEqual(cleanup["stage"], "cleanup-prefix-scan")
        root = parse_probe_diagnostic(
            probe_payload(1, "runtime-retain", "runtime-retain-precondition", "retain-precondition")
        )
        self.assertEqual(root["phase"], "runtime-retain")

    def test_probe_diagnostic_missing_malformed_or_crossed_is_actionable(self) -> None:
        for payload in (
            "",
            "not-json\n",
            probe_payload(1, "runner-cleanup", "cleanup-prefix-scan", "signal-failed"),
            probe_payload(1, "scope-validation", "cleanup-prefix-scan", "scan-failed"),
            probe_payload(1, "runtime-retain", "cleanup-prefix-scan", "scan-failed"),
            probe_payload(True, "complete", "none", "none"),
        ):
            with self.subTest(payload=payload), self.assertRaises(ValueError):
                parse_probe_diagnostic(payload)

    def test_probe_diagnostic_reader_is_bounded_and_no_follow(self) -> None:
        valid = self.root / "probe-diagnostic"
        payload = probe_payload(0, "complete", "none", "none")
        valid.write_text(payload, encoding="ascii")
        self.assertEqual(read_probe_diagnostic(valid), payload)

        replacement = self.root / "replacement"
        replacement.write_text(payload, encoding="ascii")
        valid.unlink()
        valid.symlink_to(replacement)
        with self.assertRaises((OSError, ValueError)):
            read_probe_diagnostic(valid)

        valid.unlink()
        valid.write_bytes(b"x" * (PROBE_DIAGNOSTIC_MAX_BYTES + 1))
        with self.assertRaises(ValueError):
            read_probe_diagnostic(valid)

        valid.unlink()
        valid.mkdir()
        with self.assertRaises((OSError, ValueError)):
            read_probe_diagnostic(valid)

    def test_probe_scan_detail_is_bounded_utf8_and_stage_specific(self) -> None:
        detail = self.root / "cleanup-scan-detail"
        created = self.root / "cleanup-scan-detail.created"
        token = "0123456789abcdef"
        detail.write_text("scanner: accès\n", encoding="utf-8")
        payload = read_probe_scan_detail(detail)
        self.assertEqual(validate_probe_scan_detail(payload, scan_failed=True), payload)
        created.write_text(f"created:{token}\n", encoding="ascii")
        self.assertEqual(
            read_probe_scan_creation(created, token), f"created:{token}\n"
        )
        with self.assertRaises(ValueError):
            read_probe_scan_creation(created, "different-token")
        detail.write_text(PROBE_SCAN_DETAIL_NONE, encoding="ascii")
        self.assertEqual(
            validate_probe_scan_detail(
                read_probe_scan_detail(detail), scan_failed=False
            ),
            PROBE_SCAN_DETAIL_NONE,
        )
        for payload, scan_failed in (("", True), (PROBE_SCAN_DETAIL_NONE, True), ("other\n", False)):
            with self.subTest(payload=payload, scan_failed=scan_failed), self.assertRaises(ValueError):
                validate_probe_scan_detail(payload, scan_failed=scan_failed)
        detail.write_bytes(b"x" * (PROBE_SCAN_DETAIL_MAX_BYTES + 1))
        with self.assertRaises(ValueError):
            read_probe_scan_detail(detail)
        detail.unlink()
        detail.symlink_to(self.root / "replacement")
        with self.assertRaises((OSError, ValueError)):
            read_probe_scan_detail(detail)

    def test_probe_scan_detail_rejects_nul_and_nonregular(self) -> None:
        detail = self.root / "cleanup-scan-detail"
        detail.write_bytes(b"scanner\x00detail")
        with self.assertRaises(ValueError):
            read_probe_scan_detail(detail)
        detail.unlink()
        detail.mkdir()
        with self.assertRaises((OSError, ValueError)):
            read_probe_scan_detail(detail)

        created = self.root / "cleanup-scan-detail.created"
        created.write_text("created:stale\n", encoding="ascii")
        replacement = self.root / "created-replacement"
        replacement.write_text("created:stale\n", encoding="ascii")
        created.unlink()
        created.symlink_to(replacement)
        with self.assertRaises((OSError, ValueError)):
            read_probe_scan_creation(created, "stale")

    def test_probe_scan_detail_writer_failure_preserves_exit_status(self) -> None:
        script = (
            "set -e; probe_write_scan_detail() { return 1; }; "
            "trap 'probe_status=$?; set +e; probe_write_scan_detail || :; "
            "exit \"${probe_status}\"' EXIT; exit 23"
        )
        result = subprocess.run(
            ["bash", "-c", script], capture_output=True, text=True, check=False
        )
        self.assertEqual(result.returncode, 23)

    def test_probe_harness_keeps_inner_record_and_outer_bootstrap_separate(self) -> None:
        source = pathlib.Path(__file__).read_text(encoding="utf-8")
        inner_marker = '"if [[ \\"${OBSERVER_SCOPE_INNER:-}\\" == 1 ]]; then\\n"'
        trap_marker = '"  trap \'probe_status=$?; set +e; probe_write_scan_detail || :; probe_write_diagnostic'
        scope_marker = '"  observer_scope_validate_and_hold\\n"'
        self.assertEqual(source.count(trap_marker), 1)
        self.assertLess(source.index(inner_marker), source.index(trap_marker))
        self.assertLess(source.index(trap_marker), source.index(scope_marker))
        self.assertIn("outer bootstrap versus inner writer failure remains Unknown", source)
        self.assertIn("--property=RuntimeMaxSec=20s", source)
        self.assertIn("read_probe_unit_identity(unit_identity)", source)
        self.assertIn("read_expected_probe_unit_identity(unit_identity, expected_unit)", source)
        self.assertIn("published_unit != expected_unit", source)
        self.assertIn("probe_unit={shlex_quote(pathlib.Path(expected_unit))}", source)
        self.assertIn("validate_probe_normal_completion(", source)
        self.assertIn("prove_probe_unit_collected_exact", source)
        self.assertIn("attest_probe_retained_root(", source)
        self.assertIn("finish_probe_client(process)", source)
        self.assertIn("reject_probe_timeout(", source)
        self.assertIn("probe_write_scan_detail || :", source)
        self.assertIn(r'exit \"${probe_status}\"', source)
        lifecycle = (ROOT / "scripts" / "observer-process-lifecycle.sh").read_text(
            encoding="utf-8"
        )
        self.assertIn("OBSERVER_PREFIX_SCAN_OUTPUT_MAX_BYTES", lifecycle)
        self.assertNotIn("mktemp --tmpdir=", lifecycle)
        self.assertNotIn("head -c", lifecycle)
        self.assertIn("descriptor-bound runtime directory identity is missing", lifecycle)
        capture_tool = (ROOT / "tools" / "capture_observer_prefix_scan.py").read_text(
            encoding="utf-8"
        )
        self.assertIn("os.O_TMPFILE", capture_tool)
        self.assertIn("os.open(\n            \".\"", capture_tool)
        self.assertIn("dir_fd=runtime_fd", capture_tool)
        self.assertIn("close_fds=True", capture_tool)
        self.assertIn("scanner_pass_fds = [] if args.cgroup_fd is None else [args.cgroup_fd]", capture_tool)
        self.assertIn("verify_capture_helper_identity(args)", capture_tool)
        self.assertIn("def error_protocol(error: Exception)", capture_tool)
        self.assertIn('encode("ascii", errors="backslashreplace")', capture_tool)
        self.assertIn("except Exception:", capture_tool)
        self.assertIn("MAX_ERROR_BYTES = 512", capture_tool)
        self.assertIn('"--trusted-helper-pid"', capture_tool)
        self.assertIn('"--trusted-helper-starttime"', capture_tool)
        self.assertIn("LC_ALL=C", source)
        self.assertIn("created:%s", source)
        self.assertIn("error_size=([0-9]+)", lifecycle)
        self.assertIn("descriptor-bound scanner capture refused:", lifecycle)
        self.assertIn("coproc OBSERVER_PREFIX_SCAN_HELPER", lifecycle)
        self.assertIn('exec python3 "${capture_tool}"', lifecycle)
        self.assertNotIn('helper_output="$(python3', lifecycle)
        self.assertNotIn("[[:space:]]error_payload", lifecycle)
        self.assertIn("error_pattern='^error_size=([0-9]+) error_payload=([0-9a-f]+)$'", lifecycle)
        self.assertIn("success_pattern='^status=([0-9]+) overflow=([01]) size=([0-9]+) payload=(.*)$'", lifecycle)

    def test_normal_completion_requires_collected_unit_and_retained_identity(self) -> None:
        unit = "ogc-large-ref-merge-20260824T052000Z-1234-5678.service"
        runtime = self.root / "retained-runtime"
        runtime.mkdir()
        sentinel = runtime / "retained-sentinel"
        sentinel.write_text("retained\n", encoding="ascii")
        unit_identity = self.root / "unit-identity"
        unit_identity.write_text(f"{unit}\n", encoding="ascii")
        fd = os.open(
            runtime,
            os.O_RDONLY
            | getattr(os, "O_DIRECTORY", 0)
            | getattr(os, "O_NOFOLLOW", 0)
            | getattr(os, "O_CLOEXEC", 0),
        )
        try:
            info = os.fstat(fd)
            calls: list[list[str]] = []

            def runner(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
                calls.append(argv)
                if argv[2:4] == ["show", unit] and len(argv) > 6:
                    return subprocess.CompletedProcess(
                        argv,
                        0,
                        "LoadState=not-found\nActiveState=inactive\nSubState=dead\nControlGroup=\n",
                        "",
                    )
                if argv[2:4] == ["show", unit] and len(argv) == 6:
                    return subprocess.CompletedProcess(argv, 0, "not-found\n", "")
                return subprocess.CompletedProcess(argv, 1, "", "query-error")

            self.assertEqual(
                validate_probe_normal_completion(
                    unit_identity,
                    runtime,
                    fd,
                    info.st_dev,
                    info.st_ino,
                    expected_unit=unit,
                    runner=runner,
                    sentinel=sentinel,
                ),
                unit,
            )
            self.assertEqual(len(calls), 2)
        finally:
            os.close(fd)

    def test_normal_completion_rejects_bad_unit_or_collection_query(self) -> None:
        runtime = self.root / "retained-runtime"
        runtime.mkdir()
        fd = os.open(runtime, os.O_RDONLY | getattr(os, "O_DIRECTORY", 0))
        try:
            info = os.fstat(fd)

            def query_error(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
                return subprocess.CompletedProcess(argv, 1, "", "manager-error")

            bad_identity = self.root / "bad-unit"
            bad_identity.write_text("not-allowlisted\n", encoding="ascii")
            with self.assertRaises(ValueError):
                validate_probe_normal_completion(
                    bad_identity,
                    runtime,
                    fd,
                    info.st_dev,
                    info.st_ino,
                    expected_unit="ogc-large-ref-merge-20260824T052000Z-1234-5678.service",
                    runner=query_error,
                )

            wrong_identity = self.root / "wrong-unit"
            wrong_identity.write_text(
                "ogc-large-ref-merge-20260824T052000Z-9999-8888.service\n",
                encoding="ascii",
            )
            with self.assertRaises(ValueError):
                validate_probe_normal_completion(
                    wrong_identity,
                    runtime,
                    fd,
                    info.st_dev,
                    info.st_ino,
                    expected_unit="ogc-large-ref-merge-20260824T052000Z-1234-5678.service",
                    runner=query_error,
                )

            unit_identity = self.root / "unit-identity"
            unit_identity.write_text(
                "ogc-large-ref-merge-20260824T052000Z-1234-5678.service\n",
                encoding="ascii",
            )

            def active_state(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
                return subprocess.CompletedProcess(
                    argv,
                    0,
                    "LoadState=loaded\nActiveState=active\nSubState=running\nControlGroup=/x\n",
                    "",
                )

            with self.assertRaises(RuntimeError):
                validate_probe_normal_completion(
                    unit_identity,
                    runtime,
                    fd,
                    info.st_dev,
                    info.st_ino,
                    expected_unit="ogc-large-ref-merge-20260824T052000Z-1234-5678.service",
                    runner=active_state,
                )
        finally:
            os.close(fd)

    def test_retained_root_replacement_and_symlink_are_rejected(self) -> None:
        runtime = self.root / "retained-runtime"
        runtime.mkdir()
        replacement = self.root / "replacement"
        replacement.mkdir()
        fd = os.open(runtime, os.O_RDONLY | getattr(os, "O_DIRECTORY", 0))
        try:
            info = os.fstat(fd)
            runtime.rename(self.root / "retained-original")
            runtime.symlink_to(replacement, target_is_directory=True)
            with self.assertRaises(ValueError):
                attest_probe_retained_root(runtime, fd, info.st_dev, info.st_ino)
        finally:
            os.close(fd)

    def test_missing_inner_diagnostic_does_not_fabricate_phase(self) -> None:
        message = missing_probe_diagnostic_message(17, "launcher failed", self.root / "missing")
        self.assertIn("outer bootstrap versus inner writer failure remains Unknown", message)
        self.assertIn("status=17", message)

    def test_probe_timeout_cleanup_is_exact_bounded_and_collected(self) -> None:
        unit = "ogc-large-ref-merge-20260824T052000Z-1234-5678.service"
        calls: list[list[str]] = []

        def runner(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
            calls.append(argv)
            if argv[2:4] == ["is-active", "--quiet"]:
                return subprocess.CompletedProcess(argv, 4, "", "")
            if argv[2:4] == ["show", unit] and len(argv) > 6:
                return subprocess.CompletedProcess(
                    argv, 0, "LoadState=not-found\nActiveState=inactive\nSubState=dead\nControlGroup=\n", ""
                )
            if argv[2:4] == ["show", unit] and len(argv) == 6:
                return subprocess.CompletedProcess(argv, 0, "not-found\n", "")
            return subprocess.CompletedProcess(argv, 0, "", "")

        stop_probe_unit(unit, runner=runner, ticks=1)
        self.assertEqual(calls[0], ["systemctl", "--user", "stop", unit])
        self.assertEqual(calls[1], ["systemctl", "--user", "is-active", "--quiet", unit])
        self.assertEqual(
            calls[2],
            [
                "systemctl",
                "--user",
                "show",
                unit,
                "--property=LoadState",
                "--property=ActiveState",
                "--property=SubState",
                "--property=ControlGroup",
            ],
        )
        self.assertEqual(
            calls[3],
            ["systemctl", "--user", "show", unit, "--property=LoadState", "--value"],
        )
        self.assertTrue(all("*" not in argument for call in calls for argument in call))

    def test_probe_timeout_cleanup_accepts_delayed_collection(self) -> None:
        unit = "ogc-large-ref-merge-20260824T052000Z-1234-5678.service"
        calls: list[list[str]] = []
        active_results = iter((3, 3, 4))
        intermediate = "LoadState=loaded\nActiveState=inactive\nSubState=dead\nControlGroup=\n"
        collected = "LoadState=not-found\nActiveState=inactive\nSubState=dead\nControlGroup=\n"
        state_results = iter((intermediate, intermediate, collected))

        def runner(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
            calls.append(argv)
            if argv[2:4] == ["is-active", "--quiet"]:
                return subprocess.CompletedProcess(argv, next(active_results), "", "")
            if argv[2:4] == ["show", unit] and len(argv) > 6:
                return subprocess.CompletedProcess(argv, 0, next(state_results), "")
            if argv[2:4] == ["show", unit] and len(argv) == 6:
                return subprocess.CompletedProcess(argv, 0, "not-found\n", "")
            return subprocess.CompletedProcess(argv, 0, "", "")

        stop_probe_unit(unit, runner=runner, ticks=3)
        self.assertEqual(sum(call[2:4] == ["is-active", "--quiet"] for call in calls), 3)

    def test_probe_timeout_cleanup_rejects_rc4_without_not_found_state(self) -> None:
        unit = "ogc-large-ref-merge-20260824T052000Z-1234-5678.service"
        intermediate = "LoadState=loaded\nActiveState=inactive\nSubState=dead\nControlGroup=\n"

        def runner(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
            if argv[2:4] == ["is-active", "--quiet"]:
                return subprocess.CompletedProcess(argv, 4, "", "")
            if argv[2:4] == ["show", unit] and len(argv) > 6:
                return subprocess.CompletedProcess(argv, 0, intermediate, "")
            return subprocess.CompletedProcess(argv, 0, "", "")

        with self.assertRaises(RuntimeError):
            stop_probe_unit(unit, runner=runner, ticks=1)

    def test_probe_timeout_cleanup_rejects_query_errors_and_unexpected_state(self) -> None:
        unit = "ogc-large-ref-merge-20260824T052000Z-1234-5678.service"
        valid_state = "LoadState=loaded\nActiveState=inactive\nSubState=dead\nControlGroup=\n"
        cases = (
            [(0, ""), (3, ""), (1, "")],
            [(0, ""), (3, ""), (0, valid_state), (1, "")],
            [(0, ""), (3, ""), (0, "LoadState=loaded\nActiveState=active\nSubState=running\nControlGroup=/x\n")],
            [(0, ""), (3, ""), (0, valid_state), (0, "loaded\n")],
        )
        for responses in cases:
            with self.subTest(responses=responses):
                pending = list(responses)

                def runner(argv: list[str], **kwargs: object) -> subprocess.CompletedProcess[str]:
                    returncode, stdout = pending.pop(0)
                    return subprocess.CompletedProcess(argv, returncode, stdout, "")

                with self.assertRaises((RuntimeError, TimeoutError)):
                    stop_probe_unit(unit, runner=runner, ticks=1)

    def test_probe_timeout_cleanup_refuses_missing_or_malformed_unit(self) -> None:
        for unit in ("", "ogc-large-ref-merge-bad.service", "systemd-user.service"):
            with self.subTest(unit=unit), self.assertRaises(ValueError):
                stop_probe_unit(unit, runner=mock.Mock())
        missing = missing_probe_unit_message(124, "timeout", self.root / "unit")
        self.assertIn("exact-unit cleanup was refused", missing)

    def test_probe_client_is_reaped_after_bounded_timeout(self) -> None:
        client = mock.Mock()
        client.communicate.side_effect = [
            subprocess.TimeoutExpired(["systemd-run"], 5),
            ("", ""),
        ]
        self.assertEqual(finish_probe_client(client), ("", ""))
        client.terminate.assert_called_once_with()
        client.kill.assert_not_called()

    def test_probe_client_uses_explicit_supported_pipe_kwargs(self) -> None:
        popen = mock.Mock(return_value=mock.sentinel.client)
        child = self.root / "scope-child.sh"
        self.assertIs(launch_probe_client(child, popen=popen), mock.sentinel.client)
        args, kwargs = popen.call_args
        self.assertEqual(args, (["bash", str(child)],))
        self.assertIs(kwargs["stdout"], subprocess.PIPE)
        self.assertIs(kwargs["stderr"], subprocess.PIPE)
        self.assertTrue(kwargs["text"])
        self.assertNotIn("capture_output", kwargs)

    def test_probe_client_escalates_after_second_bounded_timeout(self) -> None:
        client = mock.Mock()
        client.communicate.side_effect = [
            subprocess.TimeoutExpired(["systemd-run"], 5),
            subprocess.TimeoutExpired(["systemd-run"], 5),
            ("", ""),
        ]
        self.assertEqual(finish_probe_client(client), ("", ""))
        client.terminate.assert_called_once_with()
        client.kill.assert_called_once_with()

    def test_probe_timeout_rejects_late_zero_complete_diagnostic(self) -> None:
        timeout = subprocess.TimeoutExpired(["systemd-run"], 30)
        with self.assertRaises(AssertionError) as raised:
            reject_probe_timeout(
                timeout,
                "ogc-large-ref-merge-20260824T052000Z-1234-5678.service",
                0,
                self.root / "retained-runtime",
            )
        message = str(raised.exception)
        self.assertIn("late client completion cannot be accepted", message)
        self.assertIn("client_status=0", message)
        self.assertIn("retained-runtime", message)

    @unittest.skipUnless(
        os.environ.get("OGC_REAL_SCOPE_PROBE") == "1",
        "real user-systemd probe is opt-in",
    )
    def test_real_bootstrap_validate_and_hold_probe(self) -> None:
        # This opt-in test intentionally preserves its temp root on any
        # assertion/timeout failure so a service-collection problem cannot
        # erase the only diagnostic before the parent reports it.
        temporary_path = pathlib.Path(tempfile.mkdtemp(prefix="ogc-scope-probe-"))
        temporary = str(temporary_path)
        retained_fd = -1

        try:
            child = temporary_path / "scope-child.sh"
            validation = temporary_path / "validated-unit"
            diagnostic = temporary_path / "cleanup-diagnostic"
            scan_detail = temporary_path / "cleanup-scan-detail"
            scan_detail_created = temporary_path / "cleanup-scan-detail.created"
            scan_detail_token = secrets.token_hex(16)
            unit_identity = temporary_path / "unit-identity"
            dummy_runtime = temporary_path / "dummy-runtime"
            dummy_data = dummy_runtime / "compatdata"
            dummy_prefix = dummy_data / "pfx"
            # Create and hold the retained root in the parent before launch.
            # The service receives only its path; the capability stays in this
            # parent for post-completion identity proof.
            dummy_runtime.mkdir(mode=0o700)
            dummy_data.mkdir(mode=0o700)
            dummy_prefix.mkdir(mode=0o700)
            retained_sentinel = dummy_runtime / "retained-sentinel"
            retained_sentinel.write_text("retained\n", encoding="ascii")
            retained_fd = os.open(
                dummy_runtime,
                os.O_RDONLY
                | getattr(os, "O_DIRECTORY", 0)
                | getattr(os, "O_NOFOLLOW", 0)
                | getattr(os, "O_CLOEXEC", 0),
            )
            retained_info = os.fstat(retained_fd)
            if not stat_is_directory(retained_info):
                self.fail("dummy retained root is not a directory before launch")
            expected_unit = (
                "ogc-large-ref-merge-"
                f"{time.strftime('%Y%m%dT%H%M%SZ', time.gmtime())}-"
                f"{os.getpid()}-{secrets.randbelow(1_000_000_000)}.service"
            )
            if not PROBE_UNIT_PATTERN.fullmatch(expected_unit):
                self.fail("parent-generated probe unit is not allowlisted")
            helper = ROOT / "scripts" / "observer-cgroup-scope.sh"
            lifecycle = ROOT / "scripts" / "observer-process-lifecycle.sh"
            child.write_text(
                "#!/usr/bin/env bash\n"
                "set -euo pipefail\n"
                "if [[ \"${OBSERVER_SCOPE_INNER:-}\" == 1 ]]; then\n"
                f"  diagnostic={shlex_quote(diagnostic)}\n"
                f"  scan_detail={shlex_quote(scan_detail)}\n"
                f"  scan_detail_created={shlex_quote(scan_detail_created)}\n"
                f"  scan_detail_token={shlex_quote(scan_detail_token)}\n"
                "  probe_phase=bootstrap\n"
                "  probe_write_scan_detail() {\n"
                "    local LC_ALL=C\n"
                "    local detail=\"${OBSERVER_PREFIX_SCAN_DETAIL:-}\"\n"
                "    local scan_status=\"${OBSERVER_PREFIX_SCAN_STATUS:-}\"\n"
                "    local scan_failure=0\n"
                "    if [[ \"${probe_phase}\" == runner-cleanup &&\n"
                "        \"${OBSERVER_CLEANUP_STAGE:-none}\" == cleanup-prefix-scan &&\n"
                "        \"${OBSERVER_CLEANUP_REASON:-none}\" == scan-failed ]]; then\n"
                "      scan_failure=1\n"
                "      if [[ ! \"${scan_status}\" =~ ^[0-9]+$ ]]; then return 1; fi\n"
                "      detail=\"status=${scan_status}\\n${detail}\"\n"
                "    else\n"
                "      detail=$'none\\n'\n"
                "    fi\n"
                "    if (( ${#detail} > 4096 )) ||\n"
                "        (( scan_failure == 1 )) && [[ -z \"${detail}\" || \"${detail}\" == $'none\\n' ]]; then\n"
                "      return 1\n"
                "    fi\n"
                "    ( set -C; printf '%s' \"${detail}\" >\"${scan_detail}\" ) || return 1\n"
                "    ( set -C; printf 'created:%s\\n' \"${scan_detail_token}\" >\"${scan_detail_created}\" ) || return 1\n"
                "  }\n"
                "  probe_write_diagnostic() {\n"
                "    local probe_status=\"$1\"\n"
                "    local probe_stage=\"${OBSERVER_CLEANUP_STAGE:-none}\"\n"
                "    local probe_reason=\"${OBSERVER_CLEANUP_REASON:-none}\"\n"
                "    if [[ ! \"${probe_status}\" =~ ^[0-9]+$ || \"${probe_status}\" -gt 255 ]]; then probe_status=125; fi\n"
                "    if [[ \"${probe_stage}\" == none && \"${probe_status}\" -ne 0 ]]; then\n"
                "      case \"${probe_phase}\" in\n"
                "        bootstrap) probe_reason=bootstrap-failed ;;\n"
                "        scope-validation) probe_reason=scope-validation-failed ;;\n"
                "        lifecycle-source) probe_reason=lifecycle-source-failed ;;\n"
                "        cgroup-enable) probe_reason=cgroup-enable-failed ;;\n"
                "        dummy-setup) probe_reason=dummy-setup-failed ;;\n"
                "        launcher-identity) probe_reason=launcher-identity-failed ;;\n"
                "        runner-cleanup) probe_reason=runner-cleanup-failed ;;\n"
                "        runtime-retain) probe_reason=runtime-retain-failed ;;\n"
                "        validation-write) probe_reason=validation-write-failed ;;\n"
                "        *) probe_reason=unknown ;;\n"
                "      esac\n"
                "    fi\n"
                "    printf '{\"schema\":1,\"event\":\"ogc-large-ref-merge-scope-probe\",\"status\":%s,\"phase\":\"%s\",\"stage\":\"%s\",\"reason\":\"%s\"}\n' \"${probe_status}\" \"${probe_phase}\" \"${probe_stage}\" \"${probe_reason}\" >\"${diagnostic}\"\n"
                "  }\n"
                "  trap 'probe_status=$?; set +e; probe_write_scan_detail || :; probe_write_diagnostic \"${probe_status}\" || :; exit \"${probe_status}\"' EXIT\n"
                f"  source {shlex_quote(helper)}\n"
                "  probe_phase=scope-validation\n"
                "  observer_scope_validate_and_hold\n"
                "  probe_phase=lifecycle-source\n"
                f"  source {shlex_quote(lifecycle)}\n"
                "  probe_phase=cgroup-enable\n"
                "  observer_enable_cgroup_scope\n"
                f"  runtime_root={shlex_quote(dummy_runtime)}\n"
                f"  prefix_root={shlex_quote(dummy_data)}\n"
                f"  prefix_pfx={shlex_quote(dummy_prefix)}\n"
                "  probe_phase=dummy-setup\n"
                "  mkdir -p \"${runtime_root}/work\" \"${prefix_pfx}\"\n"
                "  exec {runtime_directory_fd}<\"${runtime_root}\"\n"
                "  observer_register_sensitive_fd \"${OBSERVER_CGROUP_DIR_FD}\"\n"
                "  runtime_directory_device=\"$(stat -Lc '%d' /proc/self/fd/${runtime_directory_fd})\"\n"
                "  runtime_directory_inode=\"$(stat -Lc '%i' /proc/self/fd/${runtime_directory_fd})\"\n"
                "  [[ \"${runtime_directory_device}\" =~ ^[0-9]+$ && \"${runtime_directory_inode}\" =~ ^[0-9]+$ ]]\n"
                "  observer_register_sensitive_fd \"${runtime_directory_fd}\"\n"
                "  OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD=\"${runtime_directory_fd}\"\n"
                "  OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE=\"${runtime_directory_device}\"\n"
                "  OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE=\"${runtime_directory_inode}\"\n"
                "  export OBSERVER_PREFIX_RUNTIME_DIRECTORY_FD OBSERVER_PREFIX_RUNTIME_DIRECTORY_DEVICE OBSERVER_PREFIX_RUNTIME_DIRECTORY_INODE\n"
                "  OBSERVER_PREFIX_INITIALIZED=0\n"
                "  ( observer_close_sensitive_fds_in_child\n"
                "    env WINEPREFIX=\"${prefix_pfx}\" STEAM_COMPAT_DATA_PATH=\"${prefix_root}\" bash -c 'cd \"${1}\"; sleep 30' bash \"${runtime_root}/work\"\n"
                "  ) &\n"
                "  launcher_pid=$!\n"
                "  probe_phase=launcher-identity\n"
                "  launcher_starttime=\"$(observer_process_starttime \"${launcher_pid}\" || true)\"\n"
                "  OBSERVER_RUNNER_CLEANUP_DONE=0\n"
                "  OBSERVER_RUNNER_CLEANUP_STATUS=1\n"
                "  probe_phase=runner-cleanup\n"
                "  observer_runner_cleanup 0\n"
                "  probe_phase=runtime-retain\n"
                "  observer_finalize_runtime_root_retained\n"
                "  probe_phase=validation-write\n"
                f"  printf 'validated %s root-retained=%s\\n' \"${{OBSERVER_SCOPE_UNIT}}\" \"$([[ -d \"${{runtime_root}}\" ]] && echo yes || echo no)\" >{shlex_quote(validation)}\n"
                "  probe_phase=complete\n"
                "else\n"
                f"  source {shlex_quote(helper)}\n"
                f"  probe_unit={shlex_quote(pathlib.Path(expected_unit))}\n"
                f"  ( set -C; printf '%s\\n' \"${{probe_unit}}\" >{shlex_quote(unit_identity)} )\n"
                "  exec systemd-run --user --unit=\"${probe_unit}\" --service-type=exec --collect --wait --quiet --same-dir --property=KillMode=control-group --property=RuntimeMaxSec=20s --property=TimeoutStopSec=5s env OBSERVER_SCOPE_INNER=1 OBSERVER_SCOPE_UNIT=\"${probe_unit}\" bash \"$0\"\n"
                "fi\n",
                encoding="ascii",
            )
            child.chmod(0o700)
            try:
                process = launch_probe_client(child)
            except OSError as error:
                self.fail(f"probe process could not start: {error!r}")
            normal_completion = True
            try:
                stdout, stderr = process.communicate(timeout=30)
            except subprocess.TimeoutExpired as timeout_error:
                normal_completion = False
                unit_error: BaseException | None = None
                cleanup_error: BaseException | None = None
                client_error: BaseException | None = None
                try:
                    unit = read_expected_probe_unit_identity(unit_identity, expected_unit)
                except (OSError, ValueError, UnicodeError) as identity_error:
                    unit_error = identity_error
                    unit = ""
                if not unit_error:
                    try:
                        stop_probe_unit(unit)
                    except (OSError, RuntimeError, TimeoutError, subprocess.TimeoutExpired) as stop_error:
                        cleanup_error = stop_error
                try:
                    stdout, stderr = finish_probe_client(process)
                except BaseException as reap_error:
                    client_error = reap_error
                    stdout, stderr = "", ""
                if unit_error:
                    self.fail(
                        missing_probe_unit_message(
                            process.returncode if process.returncode is not None else 124,
                            repr(timeout_error),
                            unit_identity,
                        )
                        + f"; identity_error={unit_error!r}; client_reaped=yes"
                    )
                if cleanup_error:
                    self.fail(
                        "probe timeout cleanup was not proven for exact unit; "
                        f"unit={unit!r}, cleanup_error={cleanup_error!r}, "
                        f"original_timeout={timeout_error!r}; client_reaped={client_error is None}"
                    )
                if client_error:
                    self.fail(
                        "probe timeout client was not reaped after exact-unit cleanup: "
                        f"unit={unit!r}, client_error={client_error!r}, "
                        f"original_timeout={timeout_error!r}"
                    )
                reject_probe_timeout(
                    timeout_error,
                    unit,
                    process.returncode,
                    dummy_runtime,
                )
            result = subprocess.CompletedProcess(
                ["bash", str(child)], process.returncode, stdout, stderr
            )
            if normal_completion:
                try:
                    unit = validate_probe_normal_completion(
                        unit_identity,
                        dummy_runtime,
                        retained_fd,
                        retained_info.st_dev,
                        retained_info.st_ino,
                        expected_unit=expected_unit,
                        sentinel=retained_sentinel,
                    )
                except (OSError, RuntimeError, ValueError, UnicodeError) as error:
                    self.fail(
                        "normal probe completion lacked exact unit collection or retained-root proof: "
                        f"status={result.returncode}, stderr={result.stderr!r}, "
                        f"unit={unit_identity!r}, retained_root={dummy_runtime!r}, "
                        f"error={error!r}"
                    )
            if diagnostic.exists():
                try:
                    diagnostic_text = read_probe_diagnostic(diagnostic)
                    diagnostic_record = parse_probe_diagnostic(diagnostic_text)
                except (OSError, ValueError, UnicodeError, json.JSONDecodeError) as error:
                    self.fail(
                        "probe exited before producing a valid diagnostic: "
                        f"status={result.returncode}, stderr={result.stderr!r}, "
                        f"diagnostic={diagnostic!r}, parse_error={error}"
                    )
            else:
                self.fail(
                    "probe produced no inner diagnostic; outer bootstrap versus "
                    "inner writer failure remains Unknown: "
                    f"status={result.returncode}, stderr={result.stderr!r}, "
                    f"diagnostic={diagnostic!r}"
                )
            scan_failed = (
                diagnostic_record["stage"] == "cleanup-prefix-scan"
                and diagnostic_record["reason"] == "scan-failed"
            )
            try:
                scan_creation_text = read_probe_scan_creation(
                    scan_detail_created, scan_detail_token
                )
                scan_detail_text = read_probe_scan_detail(scan_detail)
                validate_probe_scan_detail(scan_detail_text, scan_failed=scan_failed)
            except (OSError, ValueError, UnicodeError) as error:
                self.fail(
                    "probe scanner detail was missing or invalid: "
                    f"status={result.returncode}, stderr={result.stderr!r}, "
                    f"diagnostic={diagnostic!r}, detail={scan_detail!r}, "
                    f"creation={scan_detail_created!r}, "
                    f"parse_error={error}"
                )
            diagnostic_context = (
                f"probe diagnostic={diagnostic_text!r}; "
                f"scanner_creation={scan_creation_text!r}; "
                f"scanner_detail={scan_detail_text!r}; stderr={result.stderr!r}"
            )
            self.assertEqual(result.returncode, 0, diagnostic_context)
            self.assertTrue(
                validation.exists(),
                f"{diagnostic_context}; validation marker missing",
            )
            self.assertEqual(
                read_bounded_probe_text(validation, PROBE_DIAGNOSTIC_MAX_BYTES),
                f"validated {expected_unit} root-retained=yes\n",
                diagnostic_context,
            )
            self.assertEqual(diagnostic_record["status"], 0, diagnostic_context)
            self.assertEqual(diagnostic_record["phase"], "complete", diagnostic_context)
            self.assertEqual(diagnostic_record["stage"], "none", diagnostic_context)
            self.assertEqual(diagnostic_record["reason"], "none", diagnostic_context)
            # A successful opt-in probe retains its exact test-owned root for
            # parent-side audit; no automatic deletion is permitted here.
            self.assertTrue(temporary_path.is_dir())
        except BaseException:
            # Preserve the test-owned root and diagnostic for every outcome;
            # this harness never removes a runtime root automatically.
            raise
        finally:
            if retained_fd >= 0:
                os.close(retained_fd)


def shlex_quote(value: pathlib.Path) -> str:
    import shlex

    return shlex.quote(str(value))


if __name__ == "__main__":
    unittest.main()
