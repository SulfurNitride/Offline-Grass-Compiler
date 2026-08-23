#!/usr/bin/env python3
"""Bounded exact-prefix process census and pidfd signaling for cleanup.

The scanner intentionally uses only /proc metadata.  It emits PID/starttime
pairs for same-UID processes whose WINEPREFIX and STEAM_COMPAT_DATA_PATH both
normalize to the already validated dedicated prefix.  The signal mode opens a
Linux pidfd before revalidating one PID/starttime and exact environment, then
signals only through that held pidfd; numeric PID signaling is never used.
"""

from __future__ import annotations

import argparse
import errno
import os
import pathlib
import signal
import sys


MAX_PROC_ENTRIES = 8192
MAX_STATUS_BYTES = 16 * 1024
MAX_ENVIRON_BYTES = 128 * 1024
MAX_STAT_BYTES = 16 * 1024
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
) -> tuple[str, int] | None:
    proc = proc_root / str(pid)
    try:
        uid = process_uid(read_bounded(proc / "status", MAX_STATUS_BYTES, "status"), pid)
    except FileNotFoundError:
        return None
    if uid != expected_uid:
        return None
    try:
        starttime = process_starttime(
            read_bounded(proc / "stat", MAX_STAT_BYTES, "stat"), pid
        )
    except FileNotFoundError:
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
        return None
    except ScanError:
        if not process_candidate:
            return None
        raise
    if expected_starttime is not None and starttime != expected_starttime:
        raise ScanError("PID starttime changed before signal")
    data_value = environment.get("STEAM_COMPAT_DATA_PATH")
    prefix_value = environment.get("WINEPREFIX")
    if data_value is None and prefix_value is None:
        if cwd_candidate is True:
            raise ScanError(f"/proc/{pid} runtime-cwd candidate has no prefix identity")
        return None
    if data_value is None or prefix_value is None:
        raise ScanError(f"/proc/{pid}/environ has an ambiguous prefix identity")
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


def scan(
    proc_root: pathlib.Path,
    expected_uid: int,
    runtime_path: str,
    data_path: str,
    prefix_path: str,
) -> list[tuple[str, int]]:
    try:
        entries = sorted(proc_root.iterdir(), key=lambda item: item.name)
    except OSError as error:
        raise ScanError(f"cannot enumerate proc root: {error}") from error
    numeric = [entry for entry in entries if entry.name.isdigit()]
    if len(numeric) > MAX_PROC_ENTRIES:
        raise ScanError("proc entry count exceeds its bounded cap")
    matches: list[tuple[str, int]] = []
    for entry in numeric:
        pid = int(entry.name, 10)
        try:
            identity = exact_identity(
                proc_root, pid, expected_uid, runtime_path, data_path, prefix_path
            )
        except FileNotFoundError:
            continue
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
) -> int:
    """Signal one exact identity through a pidfd held across revalidation.

    ``SIGNAL_GONE`` is safe for cleanup: the original process exited before
    or during the operation, and pidfd signaling cannot retarget a reused PID.
    Any inability to establish identity or use pidfds raises ``ScanError`` so
    the caller preserves the runtime root.
    """
    signal_number = {"TERM": signal.SIGTERM, "KILL": signal.SIGKILL}.get(signal_name)
    if signal_number is None:
        raise ScanError("unsupported cleanup signal")
    if pid <= 0 or expected_starttime < 0:
        raise ScanError("identity is outside its bounded range")
    pidfd_backend = PidfdBackend() if backend is None else backend
    try:
        pidfd = pidfd_backend.open(pid)
    except ProcessLookupError:
        return SIGNAL_GONE
    except OSError as error:
        raise ScanError(f"pidfd_open failed: {error}") from error
    try:
        identity = identity_check(
            proc_root,
            pid,
            expected_uid,
            runtime_path,
            data_path,
            prefix_path,
            expected_starttime,
        )
        if identity is None:
            return SIGNAL_GONE
        try:
            pidfd_backend.send(pidfd, signal_number)
        except ProcessLookupError:
            return SIGNAL_GONE
        except OSError as error:
            raise ScanError(f"pidfd_send_signal failed: {error}") from error
        return SIGNAL_SIGNED
    finally:
        pidfd_backend.close(pidfd)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("scan", "verify", "signal"))
    parser.add_argument("proc_root", type=pathlib.Path)
    parser.add_argument("uid", type=int)
    parser.add_argument("runtime_root")
    parser.add_argument("data_path")
    parser.add_argument("prefix_path")
    parser.add_argument("pid", type=int, nargs="?")
    parser.add_argument("starttime", type=int, nargs="?")
    parser.add_argument("signal_name", nargs="?")
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv)
    if args.uid < 0 or args.pid is not None and args.pid <= 0:
        raise ScanError("identity is outside its bounded range")
    if args.starttime is not None and args.starttime < 0:
        raise ScanError("starttime is outside its bounded range")
    runtime_path, data_path, prefix_path = validate_scope(
        args.runtime_root, args.data_path, args.prefix_path
    )
    if not args.proc_root.is_dir() or args.proc_root.is_symlink():
        raise ScanError("proc root is not a real directory")
    if args.mode == "scan":
        if (
            args.pid is not None
            or args.starttime is not None
            or args.signal_name is not None
        ):
            raise ScanError("scan does not accept a PID identity")
        for pid, starttime in scan(
            args.proc_root, args.uid, runtime_path, data_path, prefix_path
        ):
            print(f"{pid} {starttime}")
        return 0
    if args.pid is None or args.starttime is None:
        raise ScanError(f"{args.mode} requires PID and starttime")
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
            )
        except ScanError as error:
            print(f"observer prefix signal refused: {error}", file=sys.stderr)
            return 2
    try:
        identity = exact_identity(
            args.proc_root,
            args.pid,
            args.uid,
            runtime_path,
            data_path,
            prefix_path,
            args.starttime,
        )
    except ScanError:
        return 2
    if identity is None:
        return 1
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except (OSError, ScanError) as error:
        print(f"observer prefix scan refused: {error}", file=sys.stderr)
        raise SystemExit(3)
