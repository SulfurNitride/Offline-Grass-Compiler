#!/usr/bin/env python3
"""Bounded exact-prefix process census and pidfd signaling for cleanup.

The scanner intentionally uses only /proc metadata.  It emits PID/starttime
pairs for same-UID processes whose WINEPREFIX and STEAM_COMPAT_DATA_PATH both
normalize to the already validated dedicated prefix.  In scoped scan mode,
the capture helper is excluded only after proving its exact PID/starttime,
same UID, held-cgroup membership, and direct parentage to the authenticated
runner.  The signal mode opens a Linux pidfd before revalidating one
PID/starttime and exact environment, then signals only through that held
pidfd; numeric PID signaling is never used.
"""

from __future__ import annotations

import argparse
import errno
import os
import pathlib
import re
import signal
import sys


MAX_PROC_ENTRIES = 8192
MAX_STATUS_BYTES = 16 * 1024
MAX_ENVIRON_BYTES = 128 * 1024
MAX_STAT_BYTES = 16 * 1024
MAX_CGROUP_PROCS_BYTES = 64 * 1024
MAX_CGROUP_PROCS = 4096
WINE_PROCESS_PREFIXES = (
    "wine",
    "winedevice",
    "wineboot",
    "services.exe",
    "explorer.exe",
    "cmd.exe",
    "conhost.exe",
    "skyrimse.exe",
)


class ScanError(ValueError):
    """The bounded /proc view cannot establish ownership safely."""


class PermissionDeniedError(ScanError):
    """A non-candidate /proc record is unreadable under host hardening."""


SIGNAL_CGROUP_REFUSED = "signal-cgroup-refused"
SIGNAL_PIDFD_OPEN_REFUSED = "signal-pidfd-open-refused"
SIGNAL_PIDFD_SEND_REFUSED = "signal-pidfd-send-refused"
SIGNAL_PIDFD_CLOSE_REFUSED = "signal-pidfd-close-refused"
SIGNAL_IDENTITY_REFUSED = "signal-identity-refused"
SIGNAL_PROTOCOL_REFUSED = "signal-protocol-refused"
SIGNAL_REFUSAL_TOKENS = frozenset({
    SIGNAL_CGROUP_REFUSED,
    SIGNAL_PIDFD_OPEN_REFUSED,
    SIGNAL_PIDFD_SEND_REFUSED,
    SIGNAL_PIDFD_CLOSE_REFUSED,
    SIGNAL_IDENTITY_REFUSED,
    SIGNAL_PROTOCOL_REFUSED,
})


class SignalRefusal(ScanError):
    """A bounded signal-mode refusal with a path/PID-free public token."""

    def __init__(self, token: str, detail: str | None = None):
        if token not in SIGNAL_REFUSAL_TOKENS:
            raise ValueError("signal refusal token is not allowlisted")
        self.token = token
        super().__init__(detail or token)


class HeldCgroup:
    """A caller-owned, identity-pinned unified cgroup directory."""

    def __init__(self, fd: int, device: int, inode: int):
        if fd < 0 or device < 0 or inode < 0:
            raise ScanError("cgroup descriptor identity is outside its bounds")
        try:
            info = os.fstat(fd)
        except OSError as error:
            raise ScanError(f"cannot stat held cgroup: {error}") from error
        if not stat_is_directory(info.st_mode) or info.st_dev != device or info.st_ino != inode:
            raise ScanError("held cgroup identity changed")
        self.fd = fd
        self.device = device
        self.inode = inode

    def pids(self) -> set[int]:
        try:
            fd = os.open("cgroup.procs", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=self.fd)
            try:
                info = os.fstat(fd)
                if not stat_is_regular(info.st_mode):
                    raise ScanError("held cgroup.procs is not a regular control file")
                chunks: list[bytes] = []
                total = 0
                while True:
                    chunk = os.read(fd, min(8192, MAX_CGROUP_PROCS_BYTES + 1 - total))
                    if not chunk:
                        break
                    chunks.append(chunk)
                    total += len(chunk)
                    if total > MAX_CGROUP_PROCS_BYTES:
                        raise ScanError("held cgroup.procs exceeds its bounded size")
                data = b"".join(chunks)
            finally:
                os.close(fd)
        except OSError as error:
            raise ScanError(f"cannot read held cgroup.procs: {error}") from error
        try:
            text = data.decode("ascii", errors="strict")
        except UnicodeDecodeError as error:
            raise ScanError("held cgroup.procs is not ASCII") from error
        values: set[int] = set()
        for line in text.splitlines():
            if not re.fullmatch(r"[1-9][0-9]*", line):
                raise ScanError("held cgroup.procs contains a malformed PID")
            pid = int(line, 10)
            if pid in values:
                raise ScanError("held cgroup.procs contains a duplicate PID")
            values.add(pid)
            if len(values) > MAX_CGROUP_PROCS:
                raise ScanError("held cgroup.procs exceeds its PID cap")
        return values

    def contains(self, pid: int) -> bool:
        return pid in self.pids()


def stat_is_directory(mode: int) -> bool:
    return (mode & 0o170000) == 0o040000


def stat_is_regular(mode: int) -> bool:
    return (mode & 0o170000) == 0o100000


SIGNAL_SIGNED = 0
SIGNAL_GONE = 1


class PidfdBackend:
    """Small injectable boundary around Linux pidfd operations."""

    def open(self, pid: int) -> int:
        try:
            pidfd_open = os.pidfd_open
        except AttributeError as error:
            raise ScanError("pidfd_open is unavailable") from error
        try:
            return pidfd_open(pid, 0)
        except OSError as error:
            if error.errno in (errno.ESRCH, errno.ENOENT):
                raise ProcessLookupError(pid) from error
            raise ScanError(f"pidfd_open failed: {error}") from error

    def send(self, pidfd: int, signal_number: int) -> None:
        try:
            pidfd_send_signal = signal.pidfd_send_signal
        except AttributeError as error:
            raise ScanError("pidfd_send_signal is unavailable") from error
        try:
            pidfd_send_signal(pidfd, signal_number)
        except OSError as error:
            if error.errno == errno.ESRCH:
                raise ProcessLookupError(pidfd) from error
            raise ScanError(f"pidfd_send_signal failed: {error}") from error

    def close(self, pidfd: int) -> None:
        try:
            os.close(pidfd)
        except OSError as error:
            raise ScanError(f"pidfd close failed: {error}") from error


def normalized_absolute(value: str, label: str) -> str:
    if not isinstance(value, str) or not value.startswith("/") or "\x00" in value:
        raise ScanError(f"{label} is not an absolute path")
    normalized = os.path.normpath(value)
    if normalized == "/" or not normalized.startswith("/"):
        raise ScanError(f"{label} is outside an owned path")
    return normalized


def path_is_within(root: str, value: str) -> bool:
    return value == root or value.startswith(root + os.sep)


def validate_scope(runtime_root: str, data_path: str, prefix_path: str) -> tuple[str, str, str]:
    runtime = normalized_absolute(runtime_root, "runtime root")
    data = normalized_absolute(data_path, "compatdata path")
    prefix = normalized_absolute(prefix_path, "WINEPREFIX path")
    if not data.startswith(runtime + os.sep) or not prefix.startswith(runtime + os.sep):
        raise ScanError("dedicated prefix is outside the validated runtime root")
    if not prefix.startswith(data + os.sep):
        raise ScanError("WINEPREFIX is outside STEAM_COMPAT_DATA_PATH")
    return runtime, data, prefix


def read_bounded(path: pathlib.Path, maximum: int, label: str) -> bytes:
    try:
        payload = path.read_bytes()
    except FileNotFoundError:
        raise
    except OSError as error:
        if error.errno in (errno.ENOENT, errno.ESRCH):
            raise FileNotFoundError(path) from error
        if error.errno in (errno.EACCES, errno.EPERM):
            raise PermissionDeniedError(f"cannot read {label}: access denied") from error
        raise ScanError(f"cannot read {label}: {error}") from error
    if len(payload) > maximum:
        raise ScanError(f"{label} exceeds its bounded size")
    return payload


def process_uid(status: bytes, pid: int) -> int:
    if len(status) > MAX_STATUS_BYTES:
        raise ScanError(f"/proc/{pid}/status exceeds its bounded size")
    values: list[int] = []
    for line in status.decode("ascii", errors="strict").splitlines():
        if line.startswith("Uid:"):
            fields = line.split()
            if len(fields) != 5 or values:
                raise ScanError(f"/proc/{pid}/status has ambiguous Uid")
            try:
                values = [int(fields[1], 10)]
            except ValueError as error:
                raise ScanError(f"/proc/{pid}/status has malformed Uid") from error
    if len(values) != 1 or values[0] < 0:
        raise ScanError(f"/proc/{pid}/status has no usable Uid")
    return values[0]


def process_starttime(stat: bytes, pid: int) -> int:
    if len(stat) > MAX_STAT_BYTES:
        raise ScanError(f"/proc/{pid}/stat exceeds its bounded size")
    close = stat.rfind(b")")
    if close < 0:
        raise ScanError(f"/proc/{pid}/stat has no complete comm field")
    fields = stat[close + 2 :].split()
    if len(fields) <= 19:
        raise ScanError(f"/proc/{pid}/stat is truncated")
    try:
        starttime = int(fields[19], 10)
    except ValueError as error:
        raise ScanError(f"/proc/{pid}/stat has malformed starttime") from error
    if starttime < 0:
        raise ScanError(f"/proc/{pid}/stat has a negative starttime")
    return starttime


def process_parent_pid(stat: bytes, pid: int) -> int:
    if len(stat) > MAX_STAT_BYTES:
        raise ScanError(f"/proc/{pid}/stat exceeds its bounded size")
    close = stat.rfind(b")")
    if close < 0:
        raise ScanError(f"/proc/{pid}/stat has no complete comm field")
    fields = stat[close + 2 :].split()
    if len(fields) <= 1:
        raise ScanError(f"/proc/{pid}/stat is truncated")
    try:
        parent_pid = int(fields[1], 10)
    except ValueError as error:
        raise ScanError(f"/proc/{pid}/stat has malformed parent PID") from error
    if parent_pid <= 0:
        raise ScanError(f"/proc/{pid}/stat has an invalid parent PID")
    return parent_pid


def process_environment(environ: bytes, pid: int) -> dict[str, str]:
    if len(environ) > MAX_ENVIRON_BYTES:
        raise ScanError(f"/proc/{pid}/environ exceeds its bounded size")
    values: dict[str, str] = {}
    for field in environ.split(b"\0"):
        if not field:
            continue
        if b"=" not in field:
            if field.startswith(b"WINEPREFIX") or field.startswith(
                b"STEAM_COMPAT_DATA_PATH"
            ):
                raise ScanError(f"/proc/{pid}/environ has an ambiguous prefix field")
            # Some long-lived Chromium utility processes rewrite their
            # environment block and leave a non-assignment marker/padding.
            # It cannot claim this exact prefix, so it is safely unrelated.
            continue
        key_bytes, value_bytes = field.split(b"=", 1)
        try:
            key = key_bytes.decode("ascii")
            value = value_bytes.decode("utf-8")
        except UnicodeDecodeError as error:
            raise ScanError(f"/proc/{pid}/environ is not canonical text") from error
        if key in values:
            raise ScanError(f"/proc/{pid}/environ has duplicate {key}")
        values[key] = value
    return values


def cwd_is_owned_candidate(
    proc: pathlib.Path, runtime_path: str, pid: int
) -> bool | None:
    try:
        target = os.readlink(proc / "cwd")
    except FileNotFoundError:
        # Synthetic proc views and a process exiting during the scan may not
        # expose cwd.  The environment remains the authoritative ownership
        # field when the process path itself is no longer readable.
        return None
    except PermissionError:
        # A same-UID process may be protected by Yama even though its
        # environment is readable.  Let the exact environment decide; if
        # that is also unreadable, it cannot be proven to own this prefix and
        # is left untouched.
        return None
    except OSError as error:
        if error.errno in (errno.ENOENT, errno.ESRCH):
            return True
        raise ScanError(f"cannot read /proc/{pid}/cwd: {error}") from error
    if target.endswith(" (deleted)"):
        target = target[: -len(" (deleted)")]
    if not target.startswith("/"):
        raise ScanError(f"/proc/{pid}/cwd is not an absolute path")
    normalized = os.path.normpath(target)
    return normalized == runtime_path or normalized.startswith(runtime_path + os.sep)


def likely_wine_process(proc: pathlib.Path, pid: int) -> bool:
    try:
        comm = read_bounded(proc / "comm", 256, "comm").decode("ascii").strip().lower()
    except FileNotFoundError:
        return True
    except (PermissionError, UnicodeDecodeError):
        return True
    return any(comm.startswith(prefix) for prefix in WINE_PROCESS_PREFIXES)


def exact_identity(
    proc_root: pathlib.Path,
    pid: int,
    expected_uid: int,
    runtime_path: str,
    data_path: str,
    prefix_path: str,
    expected_starttime: int | None = None,
    *,
    scoped: bool = False,
    trusted_pid: int | None = None,
    trusted_starttime: int | None = None,
    trusted_helper_pid: int | None = None,
    trusted_helper_starttime: int | None = None,
) -> tuple[str, int] | None:
    proc = proc_root / str(pid)
    try:
        uid = process_uid(read_bounded(proc / "status", MAX_STATUS_BYTES, "status"), pid)
    except FileNotFoundError:
        return None
    if uid != expected_uid:
        if scoped:
            raise ScanError(f"/proc/{pid} has a foreign UID inside the held cgroup")
        return None
    try:
        starttime = process_starttime(
            read_bounded(proc / "stat", MAX_STAT_BYTES, "stat"), pid
        )
    except FileNotFoundError:
        return None
    if scoped and (
        pid == os.getpid()
        or (
            trusted_pid is not None
            and trusted_starttime is not None
            and pid == trusted_pid
            and starttime == trusted_starttime
        )
        or (
            trusted_helper_pid is not None
            and trusted_helper_starttime is not None
            and pid == trusted_helper_pid
            and starttime == trusted_helper_starttime
        )
    ):
        # Authenticated infrastructure is excluded before environment
        # inspection; it may legitimately inherit the exact prefix variables.
        return None
    cwd_candidate = cwd_is_owned_candidate(proc, runtime_path, pid)
    process_candidate = likely_wine_process(proc, pid) or cwd_candidate is True
    try:
        environment = process_environment(
            read_bounded(proc / "environ", MAX_ENVIRON_BYTES, "environ"), pid
        )
    except FileNotFoundError:
        if cwd_candidate is True:
            raise ScanError(
                f"/proc/{pid} runtime-cwd candidate lost ownership metadata"
            )
        if scoped:
            if pid == os.getpid() or (
                trusted_pid is not None
                and trusted_starttime is not None
                and pid == trusted_pid
                and starttime == trusted_starttime
            ) or (
                trusted_helper_pid is not None
                and trusted_helper_starttime is not None
                and pid == trusted_helper_pid
                and starttime == trusted_helper_starttime
            ):
                return None
            raise ScanError(f"/proc/{pid}/environ is missing scoped prefix identity")
        return None
    except PermissionDeniedError:
        # Some same-UID host processes (notably the user service manager)
        # intentionally deny environ reads under ptrace/Yama hardening.  A
        # process that is neither Wine-like nor running from the authenticated
        # runtime root cannot be an owned-prefix match, so skip it.  Candidate
        # processes remain fail-closed: ownership must be proven before any
        # cleanup signal is attempted.
        if process_candidate or cwd_candidate is True:
            raise
        return None
    except ScanError:
        # A malformed or duplicated environment is never evidence of an
        # unrelated process. It must veto cleanup even when the process
        # name/cwd is not Wine-like; access-denied records were classified
        # above and are skipped only when no candidate signal exists.
        raise
    if expected_starttime is not None and starttime != expected_starttime:
        raise ScanError("PID starttime changed before signal")
    data_value = environment.get("STEAM_COMPAT_DATA_PATH")
    prefix_value = environment.get("WINEPREFIX")
    if data_value is None and prefix_value is None:
        if cwd_candidate is True:
            raise ScanError(f"/proc/{pid} runtime-cwd candidate has no prefix identity")
        if scoped:
            if pid == os.getpid() or (
                trusted_pid is not None
                and trusted_starttime is not None
                and pid == trusted_pid
                and starttime == trusted_starttime
            ) or (
                trusted_helper_pid is not None
                and trusted_helper_starttime is not None
                and pid == trusted_helper_pid
                and starttime == trusted_helper_starttime
            ):
                return None
            raise ScanError(f"/proc/{pid}/environ has no scoped prefix identity")
        return None
    if data_value is None or prefix_value is None:
        if scoped:
            raise ScanError(f"/proc/{pid}/environ has an incomplete scoped prefix identity")
        # A clearly external non-Wine process can carry one unrelated
        # ownership-looking variable (some launchers copy only one Proton
        # variable). It cannot claim this exact prefix and may be ignored.
        # Likely Wine, runtime-cwd, malformed, and in-scope values remain
        # fail-closed below.
        if process_candidate or cwd_candidate is not False:
            raise ScanError(f"/proc/{pid}/environ has an ambiguous prefix identity")
        present_value = data_value if data_value is not None else prefix_value
        assert present_value is not None
        try:
            normalized_present = normalized_absolute(
                present_value,
                "process data path" if data_value is not None else "process prefix path",
            )
        except ScanError as error:
            raise ScanError(
                f"/proc/{pid}/environ has an unsafe prefix identity"
            ) from error
        if path_is_within(runtime_path, normalized_present):
            raise ScanError(f"/proc/{pid} has ambiguous runtime ownership metadata")
        return None
    try:
        normalized_data = normalized_absolute(data_value, "process data path")
        normalized_prefix = normalized_absolute(prefix_value, "process prefix path")
    except ScanError as error:
        # A process with one of the two ownership variables but a malformed
        # value cannot be safely classified as unrelated.
        raise ScanError(f"/proc/{pid}/environ has an unsafe prefix identity") from error
    if normalized_data != data_path or normalized_prefix != prefix_path:
        if cwd_candidate is True or path_is_within(runtime_path, normalized_data) or path_is_within(
            runtime_path, normalized_prefix
        ):
            raise ScanError(
                f"/proc/{pid} has ambiguous runtime ownership metadata"
            )
        return None
    return str(pid), starttime


def validate_trusted_capture_helper(
    proc_root: pathlib.Path,
    helper_pid: int,
    helper_starttime: int,
    expected_uid: int,
    cgroup: HeldCgroup,
    trusted_pid: int,
    trusted_starttime: int,
) -> None:
    """Prove the capture helper is the runner's direct scoped child."""
    if helper_pid <= 0 or helper_starttime < 0:
        raise ScanError("trusted capture-helper identity is outside its bounds")
    if helper_pid in (os.getpid(), trusted_pid):
        raise ScanError("trusted capture-helper identity aliases runner/scanner")
    if not cgroup.contains(helper_pid) or not cgroup.contains(trusted_pid):
        raise ScanError("trusted capture-helper/runner is outside the held cgroup")
    helper_proc = proc_root / str(helper_pid)
    runner_proc = proc_root / str(trusted_pid)
    try:
        helper_uid = process_uid(
            read_bounded(helper_proc / "status", MAX_STATUS_BYTES, "helper status"),
            helper_pid,
        )
        helper_stat = read_bounded(
            helper_proc / "stat", MAX_STAT_BYTES, "helper stat"
        )
        runner_uid = process_uid(
            read_bounded(runner_proc / "status", MAX_STATUS_BYTES, "runner status"),
            trusted_pid,
        )
        runner_stat = read_bounded(
            runner_proc / "stat", MAX_STAT_BYTES, "runner stat"
        )
    except FileNotFoundError as error:
        raise ScanError("trusted capture-helper/runner disappeared") from error
    if helper_uid != expected_uid or runner_uid != expected_uid:
        raise ScanError("trusted capture-helper/runner has a foreign UID")
    if process_starttime(runner_stat, trusted_pid) != trusted_starttime:
        raise ScanError("trusted runner starttime changed")
    if process_starttime(helper_stat, helper_pid) != helper_starttime:
        raise ScanError("trusted capture-helper starttime changed")
    if process_parent_pid(helper_stat, helper_pid) != trusted_pid:
        raise ScanError("trusted capture-helper is not directly parented by runner")


def validate_scanner_capture_child(
    expected_uid: int,
    cgroup: HeldCgroup,
    helper_pid: int,
    helper_starttime: int,
    trusted_pid: int,
    trusted_starttime: int,
) -> None:
    """Prove this scanner is the authenticated helper's direct child.

    The helper identity alone is insufficient: a cgroup sibling could invoke
    the scanner and name a real helper/runner pair. The scanner therefore
    authenticates its own live process through the host /proc view, checks
    direct parentage and cgroup membership, and then revalidates the helper
    -> runner chain before beginning the census.
    """
    scanner_pid = os.getpid()
    if scanner_pid in (helper_pid, trusted_pid) or os.getppid() != helper_pid:
        raise ScanError("scanner is not directly parented by the trusted capture helper")
    if not cgroup.contains(scanner_pid):
        raise ScanError("scanner is outside the held cgroup")
    scanner_proc = pathlib.Path("/proc") / str(scanner_pid)
    try:
        scanner_status = read_bounded(
            scanner_proc / "status", MAX_STATUS_BYTES, "scanner status"
        )
        scanner_stat = read_bounded(
            scanner_proc / "stat", MAX_STAT_BYTES, "scanner stat"
        )
    except FileNotFoundError as error:
        raise ScanError("scanner process metadata disappeared") from error
    if process_uid(scanner_status, scanner_pid) != expected_uid:
        raise ScanError("scanner has a foreign UID")
    if process_parent_pid(scanner_stat, scanner_pid) != helper_pid:
        raise ScanError("scanner parent identity changed")
    # Parsing the scanner starttime proves the complete bounded stat record;
    # the helper has no prior scanner identity to compare against.
    process_starttime(scanner_stat, scanner_pid)
    validate_trusted_capture_helper(
        pathlib.Path("/proc"),
        helper_pid,
        helper_starttime,
        expected_uid,
        cgroup,
        trusted_pid,
        trusted_starttime,
    )


def scan(
    proc_root: pathlib.Path,
    expected_uid: int,
    runtime_path: str,
    data_path: str,
    prefix_path: str,
    *,
    cgroup: HeldCgroup | None = None,
    trusted_pid: int | None = None,
    trusted_starttime: int | None = None,
    trusted_helper_pid: int | None = None,
    trusted_helper_starttime: int | None = None,
) -> list[tuple[str, int]]:
    if trusted_helper_pid is not None or trusted_helper_starttime is not None:
        if trusted_helper_pid is None or trusted_helper_starttime is None:
            raise ScanError("trusted capture-helper PID and starttime are both required")
        if cgroup is None or trusted_pid is None or trusted_starttime is None:
            raise ScanError("trusted capture-helper requires a scoped runner identity")
        validate_trusted_capture_helper(
            proc_root,
            trusted_helper_pid,
            trusted_helper_starttime,
            expected_uid,
            cgroup,
            trusted_pid,
            trusted_starttime,
        )
    if cgroup is None:
        try:
            entries = sorted(proc_root.iterdir(), key=lambda item: item.name)
        except OSError as error:
            raise ScanError(f"cannot enumerate proc root: {error}") from error
        numeric = [entry for entry in entries if entry.name.isdigit()]
        if len(numeric) > MAX_PROC_ENTRIES:
            raise ScanError("proc entry count exceeds its bounded cap")
        pids = [int(entry.name, 10) for entry in numeric]
    else:
        # Scoped mode never enumerates global /proc.  Every identity read is
        # bracketed by membership observations against the held cgroup.
        pids = sorted(cgroup.pids())
    matches: list[tuple[str, int]] = []
    for pid in pids:
        if cgroup is not None and not cgroup.contains(pid):
            continue
        try:
            identity = exact_identity(
                proc_root,
                pid,
                expected_uid,
                runtime_path,
                data_path,
                prefix_path,
                scoped=cgroup is not None,
                trusted_pid=trusted_pid,
                trusted_starttime=trusted_starttime,
                trusted_helper_pid=trusted_helper_pid,
                trusted_helper_starttime=trusted_helper_starttime,
            )
        except FileNotFoundError:
            continue
        if cgroup is not None and identity is not None and not cgroup.contains(pid):
            raise ScanError("process migrated out of the held cgroup during scan")
        if identity is not None:
            matches.append(identity)
    return matches


def signal_exact_identity(
    proc_root: pathlib.Path,
    pid: int,
    expected_uid: int,
    runtime_path: str,
    data_path: str,
    prefix_path: str,
    expected_starttime: int,
    signal_name: str,
    *,
    backend: PidfdBackend | None = None,
    identity_check=exact_identity,
    cgroup: HeldCgroup | None = None,
    trusted_pid: int | None = None,
    trusted_starttime: int | None = None,
) -> int:
    """Signal one exact identity through a pidfd held across revalidation.

    ``SIGNAL_GONE`` is safe for cleanup: the original process exited before
    or during the operation, and pidfd signaling cannot retarget a reused PID.
    Any inability to establish identity or use pidfds raises ``ScanError`` so
    the caller preserves the runtime root.
    """
    signal_number = {"TERM": signal.SIGTERM, "KILL": signal.SIGKILL}.get(signal_name)
    if signal_number is None:
        raise SignalRefusal(SIGNAL_PROTOCOL_REFUSED, "unsupported cleanup signal")
    if pid <= 0 or expected_starttime < 0:
        raise SignalRefusal(SIGNAL_PROTOCOL_REFUSED, "identity is outside its bounded range")
    pidfd_backend = PidfdBackend() if backend is None else backend
    if cgroup is not None:
        try:
            if not cgroup.contains(pid):
                return SIGNAL_GONE
        except (OSError, ScanError) as error:
            raise SignalRefusal(
                SIGNAL_CGROUP_REFUSED, "held cgroup membership could not be read"
            ) from error
    try:
        pidfd = pidfd_backend.open(pid)
    except ProcessLookupError:
        return SIGNAL_GONE
    except (OSError, ScanError) as error:
        raise SignalRefusal(SIGNAL_PIDFD_OPEN_REFUSED, "pidfd open refused") from error
    result = SIGNAL_SIGNED
    refusal: SignalRefusal | None = None
    try:
        if cgroup is not None:
            try:
                if not cgroup.contains(pid):
                    refusal = SignalRefusal(
                        SIGNAL_CGROUP_REFUSED,
                        "process left the held cgroup after pidfd open",
                    )
            except (OSError, ScanError) as error:
                refusal = SignalRefusal(
                    SIGNAL_CGROUP_REFUSED,
                    "held cgroup membership could not be read after pidfd open",
                )
        if refusal is None and result != SIGNAL_GONE:
            identity_args = (
                proc_root,
                pid,
                expected_uid,
                runtime_path,
                data_path,
                prefix_path,
                expected_starttime,
            )
            try:
                if cgroup is None:
                    identity = identity_check(*identity_args)
                elif trusted_pid is None:
                    identity = identity_check(*identity_args, scoped=True)
                else:
                    identity = identity_check(
                        *identity_args,
                        scoped=True,
                        trusted_pid=trusted_pid,
                        trusted_starttime=trusted_starttime,
                    )
            except (OSError, ScanError) as error:
                refusal = SignalRefusal(
                    SIGNAL_IDENTITY_REFUSED,
                    "exact process identity could not be revalidated",
                )
            else:
                if identity is None:
                    result = SIGNAL_GONE
        if refusal is None and result != SIGNAL_GONE and cgroup is not None:
            try:
                if not cgroup.contains(pid):
                    refusal = SignalRefusal(
                        SIGNAL_CGROUP_REFUSED,
                        "process left the held cgroup before signal",
                    )
            except (OSError, ScanError) as error:
                refusal = SignalRefusal(
                    SIGNAL_CGROUP_REFUSED,
                    "held cgroup membership could not be read before signal",
                )
        if refusal is None and result != SIGNAL_GONE:
            try:
                pidfd_backend.send(pidfd, signal_number)
            except ProcessLookupError:
                result = SIGNAL_GONE
            except (OSError, ScanError) as error:
                refusal = SignalRefusal(
                    SIGNAL_PIDFD_SEND_REFUSED, "pidfd signal refused"
                )
    finally:
        try:
            pidfd_backend.close(pidfd)
        except (OSError, ScanError) as error:
            if refusal is None:
                refusal = SignalRefusal(SIGNAL_PIDFD_CLOSE_REFUSED, "pidfd close refused")
    if refusal is not None:
        raise refusal
    return result


def build_parser() -> argparse.ArgumentParser:
    parser = SignalArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("scan", "verify", "signal"))
    parser.add_argument("proc_root", type=pathlib.Path)
    parser.add_argument("uid", type=int)
    parser.add_argument("runtime_root")
    parser.add_argument("data_path")
    parser.add_argument("prefix_path")
    parser.add_argument("pid", type=int, nargs="?")
    parser.add_argument("starttime", type=int, nargs="?")
    parser.add_argument("signal_name", nargs="?")
    parser.add_argument("--cgroup-fd", type=int)
    parser.add_argument("--cgroup-device", type=int)
    parser.add_argument("--cgroup-inode", type=int)
    parser.add_argument("--trusted-pid", type=int)
    parser.add_argument("--trusted-starttime", type=int)
    parser.add_argument("--trusted-helper-pid", type=int)
    parser.add_argument("--trusted-helper-starttime", type=int)
    return parser


class SignalArgumentParser(argparse.ArgumentParser):
    """Keep signal-mode parser failures inside the bounded token protocol."""

    def error(self, message: str) -> None:
        raise SignalRefusal(SIGNAL_PROTOCOL_REFUSED, "signal invocation refused")


def _main(argv: list[str]) -> int:
    try:
        args = build_parser().parse_args(argv)
    except SignalRefusal as error:
        print(error.token)
        return 2
    except ScanError:
        if argv and argv[0] == "signal":
            print(SIGNAL_PROTOCOL_REFUSED)
            return 2
        raise
    if args.uid < 0 or args.pid is not None and args.pid <= 0:
        raise ScanError("identity is outside its bounded range")
    if args.starttime is not None and args.starttime < 0:
        raise ScanError("starttime is outside its bounded range")
    runtime_path, data_path, prefix_path = validate_scope(
        args.runtime_root, args.data_path, args.prefix_path
    )
    cgroup_values = (args.cgroup_fd, args.cgroup_device, args.cgroup_inode)
    if any(value is not None for value in cgroup_values) and not all(
        value is not None for value in cgroup_values
    ):
        raise ScanError("cgroup descriptor, device, and inode are all required")
    trusted_values = (args.trusted_pid, args.trusted_starttime)
    if any(value is not None for value in trusted_values) and not all(
        value is not None for value in trusted_values
    ):
        raise ScanError("trusted runner PID and starttime are both required")
    if args.trusted_pid is not None and args.trusted_pid <= 0:
        raise ScanError("trusted runner PID is outside its bounded range")
    if args.trusted_starttime is not None and args.trusted_starttime < 0:
        raise ScanError("trusted runner starttime is outside its bounded range")
    helper_values = (args.trusted_helper_pid, args.trusted_helper_starttime)
    if any(value is not None for value in helper_values) and not all(
        value is not None for value in helper_values
    ):
        raise ScanError("trusted capture-helper PID and starttime are both required")
    if any(value is not None for value in helper_values):
        if args.cgroup_fd is None or args.trusted_pid is None:
            raise ScanError("trusted capture-helper requires scoped runner identity")
        if args.trusted_helper_pid <= 0 or args.trusted_helper_starttime < 0:
            raise ScanError("trusted capture-helper identity is outside its bounds")
        if args.trusted_helper_pid in (os.getpid(), args.trusted_pid):
            raise ScanError("trusted capture-helper identity aliases runner/scanner")
    cgroup = None
    if all(value is not None for value in cgroup_values):
        try:
            cgroup = HeldCgroup(args.cgroup_fd, args.cgroup_device, args.cgroup_inode)
        except ScanError as error:
            if args.mode == "signal":
                raise SignalRefusal(
                    SIGNAL_CGROUP_REFUSED, "held cgroup identity refused"
                ) from error
            raise
    if not args.proc_root.is_dir() or args.proc_root.is_symlink():
        raise ScanError("proc root is not a real directory")
    if args.mode == "scan":
        if (
            args.pid is not None
            or args.starttime is not None
            or args.signal_name is not None
        ):
            raise ScanError("scan does not accept a PID identity")
        if all(value is not None for value in helper_values):
            assert cgroup is not None
            assert args.trusted_pid is not None
            assert args.trusted_starttime is not None
            validate_scanner_capture_child(
                args.uid,
                cgroup,
                args.trusted_helper_pid,
                args.trusted_helper_starttime,
                args.trusted_pid,
                args.trusted_starttime,
            )
        for pid, starttime in scan(
            args.proc_root,
            args.uid,
            runtime_path,
            data_path,
            prefix_path,
            cgroup=cgroup,
            trusted_pid=args.trusted_pid,
            trusted_starttime=args.trusted_starttime,
            trusted_helper_pid=args.trusted_helper_pid,
            trusted_helper_starttime=args.trusted_helper_starttime,
        ):
            print(f"{pid} {starttime}")
        return 0
    if args.pid is None or args.starttime is None:
        raise ScanError(f"{args.mode} requires PID and starttime")
    if any(value is not None for value in helper_values):
        raise ScanError("trusted capture-helper identity is accepted only by scan")
    if args.mode == "verify":
        if args.signal_name is not None:
            raise ScanError("verify does not accept a signal")
    elif args.signal_name is None:
        raise ScanError("signal requires TERM or KILL")
    elif args.signal_name not in ("TERM", "KILL"):
        raise ScanError("signal requires TERM or KILL")
    if args.mode == "signal":
        try:
            return signal_exact_identity(
                args.proc_root,
                args.pid,
                args.uid,
                runtime_path,
                data_path,
                prefix_path,
                args.starttime,
                args.signal_name,
                cgroup=cgroup,
                trusted_pid=args.trusted_pid,
                trusted_starttime=args.trusted_starttime,
            )
        except SignalRefusal as error:
            print(error.token)
            return 2
        except ScanError:
            print(SIGNAL_PROTOCOL_REFUSED)
            return 2
    try:
        if cgroup is not None and not cgroup.contains(args.pid):
            return 1
        identity = exact_identity(
            args.proc_root,
            args.pid,
            args.uid,
            runtime_path,
            data_path,
            prefix_path,
            args.starttime,
            scoped=cgroup is not None,
            trusted_pid=args.trusted_pid,
            trusted_starttime=args.trusted_starttime,
        )
    except ScanError:
        return 2
    if identity is None:
        return 1
    if cgroup is not None and not cgroup.contains(args.pid):
        raise ScanError("process migrated out of the held cgroup during verify")
    return 0


def main(argv: list[str]) -> int:
    """Run the scanner, keeping every signal-mode refusal path token-only."""
    try:
        return _main(argv)
    except SignalRefusal as error:
        print(error.token)
        return 2
    except ScanError:
        if argv and argv[0] == "signal":
            print(SIGNAL_PROTOCOL_REFUSED)
            return 2
        raise


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except (OSError, ScanError) as error:
        print(f"observer prefix scan refused: {error}", file=sys.stderr)
        raise SystemExit(3)
