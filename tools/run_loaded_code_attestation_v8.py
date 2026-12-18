#!/usr/bin/env python3
"""Process-free admission and one-shot runner for loaded-code schema 8.

The ordinary command is launch-review gated.  ``--fake-child`` is a strictly
offline lifecycle harness: its records are never promoted to native terminal
or envelope names.  A real future invocation must supply an independently
reviewed token and a private overlay loader explicitly.
"""

from __future__ import annotations

import argparse
import contextlib
import fcntl
import json
import os
from pathlib import Path
import re
import signal
import stat
import subprocess
import sys
import tempfile
import time
from typing import Iterator

_project_root_text = os.environ.get("OGC_V8_PROJECT_ROOT", "")
_project_root = Path(_project_root_text).resolve() if _project_root_text else None
try:
    if os.environ.get("F284B_SEALED_CONTRACT_PATH"):
        raise ModuleNotFoundError
    import loaded_code_attestation_experiment as contract
except ModuleNotFoundError:
    import importlib.util
    from importlib.machinery import SourceFileLoader
    _path = (Path(os.environ["F284B_SEALED_CONTRACT_PATH"])
             if os.environ.get("F284B_SEALED_CONTRACT_PATH") else
             ((_project_root / "tools" / "loaded_code_attestation_experiment.py")
              if _project_root is not None else
              Path(__file__).with_name("loaded_code_attestation_experiment.py")))
    _loader = SourceFileLoader("loaded_code_attestation_experiment", str(_path))
    _spec = importlib.util.spec_from_loader("loaded_code_attestation_experiment", _loader)
    if _spec is None or _spec.loader is None:
        raise RuntimeError("v8 contract unavailable")
    contract = importlib.util.module_from_spec(_spec)
    sys.modules[_spec.name] = contract
    _spec.loader.exec_module(contract)


_sealed_root = Path("/sealed") if os.environ.get("F284B_SEALED_COMPONENT_MODE") == "1" else None
ROOT = _project_root or _sealed_root or Path(__file__).resolve().parents[1]
FAKE_CHILD = (Path("/sealed/project-fake-child") if _sealed_root else
              ROOT / "tools" / "fake_loaded_code_attestation_v8_child.py")
NORMALIZER = (Path("/sealed/project-normalizer") if _sealed_root else
              ROOT / "tools" / "normalize_loaded_code_attestation_v8.py")
OUTCOME_WRITER = (Path("/sealed/project-runner-outcome-writer") if _sealed_root else
                  ROOT / "tools" / "write_loaded_code_attestation_runner_outcome.py")
LIFECYCLE_WRITER = (Path("/sealed/project-lifecycle-writer") if _sealed_root else
                    ROOT / "tools" / "write_loaded_code_attestation_lifecycle.py")
ROLE = contract.ROLE
REVIEW_TOKEN = "OGC-F284-LOADED-CODE-REVIEW-01"
ROOT_RE = re.compile(r"^land-loaded-code-loaded-code-01-[A-Za-z0-9][A-Za-z0-9_-]*$")
MAX_CHILD_SECONDS = 30.0
MAX_TOOL_SECONDS = 10.0
MAX_TOOL_OUTPUT_BYTES = 16 * 1024
# The schema-8 real path is intentionally disabled until it is hosted by the
# reviewed cgroup/prefix lifecycle boundary used by the LAND runners.  Keeping
# a nominal Python process-group implementation callable here would make a
# future invocation look launch-ready while it cannot account for Proton's
# reparented wineserver descendants.  Preflight, command printing, and the
# fake-child harness remain process-free and usable.
REAL_LAUNCH_ENABLED = False


class RunnerError(RuntimeError):
    pass


def _owner_dir(path: Path, label: str) -> os.stat_result:
    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise RunnerError(f"{label}-path-refused")
    info = os.lstat(path)
    if stat.S_ISLNK(info.st_mode) or not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
        raise RunnerError(f"{label}-identity-refused")
    return info


def _root_parent(path: Path, label: str) -> tuple[int, os.stat_result]:
    parent = path.parent
    info = _owner_dir(parent, f"{label}-parent")
    fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    opened = os.fstat(fd)
    if (opened.st_dev, opened.st_ino, opened.st_uid, stat.S_IMODE(opened.st_mode)) != (info.st_dev, info.st_ino, os.getuid(), 0o700):
        os.close(fd)
        raise RunnerError(f"{label}-parent-replaced")
    return fd, opened


@contextlib.contextmanager
def _fresh_root(path: Path, label: str) -> Iterator[tuple[int, os.stat_result]]:
    if not ROOT_RE.fullmatch(path.name):
        raise RunnerError(f"{label}-role-binding-refused")
    parent_fd, _ = _root_parent(path, label)
    try:
        try:
            os.mkdir(path.name, 0o700, dir_fd=parent_fd)
        except FileExistsError as exc:
            raise RunnerError(f"{label}-preexisting-refused") from exc
        except OSError as exc:
            raise RunnerError(f"{label}-create-refused") from exc
        fd = os.open(path.name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=parent_fd)
        try:
            info = os.fstat(fd)
            by_parent = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
            if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700 or
                    stat.S_ISLNK(by_parent.st_mode) or (info.st_dev, info.st_ino) != (by_parent.st_dev, by_parent.st_ino)):
                raise RunnerError(f"{label}-identity-refused")
            yield fd, info
        finally:
            os.close(fd)
    finally:
        os.close(parent_fd)


def _root_is_same(fd: int, path: Path, expected: os.stat_result) -> bool:
    try:
        held = os.fstat(fd)
        current = os.lstat(path)
    except OSError:
        return False
    return (stat.S_ISDIR(held.st_mode) and held.st_uid == os.getuid() and stat.S_IMODE(held.st_mode) == 0o700 and
            not stat.S_ISLNK(current.st_mode) and (held.st_dev, held.st_ino, held.st_uid, stat.S_IMODE(held.st_mode)) ==
            (expected.st_dev, expected.st_ino, expected.st_uid, stat.S_IMODE(expected.st_mode)) and
            (current.st_dev, current.st_ino, current.st_uid, stat.S_IMODE(current.st_mode)) ==
            (expected.st_dev, expected.st_ino, expected.st_uid, stat.S_IMODE(expected.st_mode)))


def _mkdir_at(fd: int, name: str) -> int:
    try:
        os.mkdir(name, 0o700, dir_fd=fd)
    except FileExistsError:
        pass
    child = os.open(name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=fd)
    info = os.fstat(child)
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
        os.close(child)
        raise RunnerError("overlay-directory-identity-refused")
    return child


def _environment_contract(runtime_fd: int, capture_fd: int) -> dict[str, str]:
    # This allowlist is the only environment passed across the fake or future
    # Gamescope boundary.  Descriptor paths are intentionally process-local.
    return {
        "GRASS_ORACLE_MODE": contract.MODE,
        "GRASS_ORACLE_LOADED_CODE_CONTRACT": contract.CONTRACT,
        "GRASS_ORACLE_LOADED_CODE_ARTIFACT_ID": contract.ARTIFACT_ID,
        "GRASS_ORACLE_LOADED_CODE_ARTIFACT_CONTRACT_SHA256": contract.ARTIFACT_CONTRACT_SHA256,
        "GRASS_ORACLE_LOADED_CODE_MANIFEST_SHA256": contract.MANIFEST_SHA256,
        "GRASS_ORACLE_LOADED_CODE_ROLE": ROLE,
        "GRASS_ORACLE_LOADED_CODE_RUN_ID": ROLE,
        "GRASS_ORACLE_LOADED_CODE_REPETITION": "1",
        "GRASS_ORACLE_RUNTIME": contract.RUNTIME_TARGET,
        "GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_ID": str(contract.ADDRESS_LIBRARY_ID),
        "GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SHA256": contract.ADDRESS_LIBRARY_SHA256,
        "GRASS_ORACLE_LOADED_CODE_ADDRESS_LIBRARY_SIZE": str(contract.ADDRESS_LIBRARY_SIZE),
        "GRASS_ORACLE_LOADED_CODE_ADJACENT_ID": str(contract.ADJACENT_ADDRESS_LIBRARY_ID),
        "GRASS_ORACLE_TARGET_RVA": str(contract.TARGET_RVA),
        "GRASS_ORACLE_LOADED_CODE_TARGET_RVA": str(contract.TARGET_RVA),
        "GRASS_ORACLE_LOADED_CODE_ADJACENT_RVA": str(contract.ADJACENT_RVA),
        "GRASS_ORACLE_TARGET_SIZE": str(contract.TARGET_SIZE),
        "GRASS_ORACLE_LOADED_CODE_TARGET_SIZE": str(contract.TARGET_SIZE),
        "GRASS_ORACLE_EXPECTED_DISK_SHA256": contract.DISK_SHA256,
        "GRASS_ORACLE_LOADED_CODE_EXPECTED_DISK_SHA256": contract.DISK_SHA256,
        "GRASS_ORACLE_LOADED_CODE_IMAGE_SHA256": contract.IMAGE_SHA256,
        "GRASS_ORACLE_RUNTIME_ROOT": f"/proc/self/fd/{runtime_fd}",
        "GRASS_ORACLE_CAPTURE_ROOT": f"/proc/self/fd/{capture_fd}",
        "HOME": f"/proc/self/fd/{runtime_fd}/home",
        "WINEPREFIX": f"/proc/self/fd/{runtime_fd}/prefix/pfx",
        "STEAM_COMPAT_DATA_PATH": f"/proc/self/fd/{runtime_fd}/prefix",
        "STEAM_COMPAT_CLIENT_INSTALL_PATH": f"/proc/self/fd/{runtime_fd}/steam-client",
        "STEAM_COMPAT_APP_ID": "489830",
        "SteamAppId": "489830",
        "SteamGameId": "489830",
        "PROTON_LOG": "1",
        "PROTON_LOG_DIR": f"/proc/self/fd/{capture_fd}/proton-logs",
        "LC_ALL": "C",
        "LANG": "C",
        "TERM": "dumb",
        "PYTHONNOUSERSITE": "1",
        "PATH": "/usr/bin:/bin",
    }


def environment_contract(runtime_fd: int, capture_fd: int) -> dict[str, str]:
    """Public test hook for the exact real-child allowlist."""
    return dict(_environment_contract(runtime_fd, capture_fd))


def _write_marker(runtime_fd: int) -> None:
    data_fd = _mkdir_at(runtime_fd, "Data")
    try:
        skse_fd = _mkdir_at(data_fd, "SKSE")
        try:
            plugins_fd = _mkdir_at(skse_fd, "Plugins")
            os.close(plugins_fd)
        finally:
            os.close(skse_fd)
        marker = b"schema=8\nmode=loaded-code-attestation-v8\nrole=loaded-code-01\n"
        out = os.open("LoadedCodeContract.txt", os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=data_fd)
        try:
            if os.write(out, marker) != len(marker):
                raise RunnerError("contract-marker-write-refused")
            os.fsync(out)
        finally:
            os.close(out)
    finally:
        os.close(data_fd)


def _acquire_lock(parent: Path) -> tuple[int, object]:
    lock = parent / ".land-v2-native.lock"
    if lock.exists() and (lock.is_symlink() or not lock.is_file()):
        raise RunnerError("shared-lock-identity-refused")
    fd = os.open(lock, os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
    info = os.fstat(fd)
    if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o600:
        os.close(fd)
        raise RunnerError("shared-lock-identity-refused")
    try:
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError as exc:
        os.close(fd)
        raise RunnerError("shared-lock-contended") from exc
    return fd, info


def _proc_identity(pid: int) -> int | None:
    if pid <= 0:
        return None
    try:
        raw = Path(f"/proc/{pid}/stat").read_text(encoding="ascii")
        end = raw.rfind(")")
        if end < 0:
            return None
        fields = raw[end + 2 :].split()
        if len(fields) <= 19:
            return None
        return int(fields[19])
    except (OSError, ValueError, UnicodeError):
        return None


def _proc_session(pid: int) -> int | None:
    try:
        raw = Path(f"/proc/{pid}/stat").read_text(encoding="ascii")
        end = raw.rfind(")")
        if end < 0:
            return None
        fields = raw[end + 2 :].split()
        return int(fields[3])
    except (OSError, ValueError, UnicodeError):
        return None


def _fake_owned_descendants(
    root_pid: int,
    known: dict[int, int],
    session_id: int | None = None,
) -> None:
    """Add same-identity descendants to the private launch ownership set."""
    parents: dict[int, int] = {}
    identities: dict[int, int] = {}
    try:
        entries = os.listdir("/proc")
    except OSError:
        return
    for entry in entries[:4096]:
        if not entry.isdigit():
            continue
        pid = int(entry)
        identity = _proc_identity(pid)
        if identity is None:
            continue
        try:
            raw = Path(f"/proc/{pid}/stat").read_text(encoding="ascii")
            end = raw.rfind(")")
            fields = raw[end + 2 :].split()
            parents[pid] = int(fields[1])
            identities[pid] = identity
            process_group = int(fields[2])
            process_session = int(fields[3])
            if (process_group == root_pid and
                    (session_id is None or process_session == session_id) and
                    os.stat(f"/proc/{pid}").st_uid == os.getuid()):
                known.setdefault(pid, identity)
        except (OSError, ValueError, UnicodeError, IndexError):
            continue
    changed = True
    while changed:
        changed = False
        for pid, parent in parents.items():
            if parent == root_pid or parent in known:
                if pid not in known and pid in identities:
                    known[pid] = identities[pid]
                    changed = True


def _signal_fake_owned(known: dict[int, int], root_pid: int, signal: int) -> bool:
    """Signal only identities captured under the one private launch."""
    success = True
    root_identity = known.get(root_pid)
    if root_identity is not None and _proc_identity(root_pid) == root_identity:
        try:
            if os.getpgid(root_pid) == root_pid:
                os.killpg(root_pid, signal)
        except (OSError, ProcessLookupError):
            success = False
    for pid, identity in tuple(known.items()):
        if pid == root_pid or _proc_identity(pid) != identity:
            continue
        try:
            os.kill(pid, signal)
        except ProcessLookupError:
            continue
        except OSError:
            success = False
    return success


def _remaining_fake_owned(known: dict[int, int]) -> set[int]:
    return {pid for pid, identity in known.items() if _proc_identity(pid) == identity}


def _wait_fake_child_process(
    process: subprocess.Popen[bytes],
    *,
    timeout_seconds: float = MAX_CHILD_SECONDS,
) -> tuple[int | None, str, int]:
    known = {process.pid: _proc_identity(process.pid) or -1}
    session_id = _proc_session(process.pid)
    deadline = time.monotonic() + timeout_seconds
    timed_out = False
    while process.poll() is None:
        _fake_owned_descendants(process.pid, known, session_id)
        if time.monotonic() >= deadline:
            timed_out = True
            break
        time.sleep(0.01)
    if timed_out:
        _fake_owned_descendants(process.pid, known, session_id)
        cleanup_ok = _signal_fake_owned(known, process.pid, signal.SIGTERM)
        try:
            process.wait(timeout=2.0)
        except subprocess.TimeoutExpired:
            cleanup_ok = _signal_fake_owned(known, process.pid, signal.SIGKILL) and cleanup_ok
            try:
                process.wait(timeout=2.0)
            except subprocess.TimeoutExpired:
                cleanup_ok = False
    else:
        exit_code = process.wait()
        _fake_owned_descendants(process.pid, known, session_id)
        cleanup_ok = True
    survivors = _remaining_fake_owned(known)
    if survivors:
        cleanup_ok = _signal_fake_owned(known, process.pid, signal.SIGKILL) and cleanup_ok
        time.sleep(0.02)
        survivors = _remaining_fake_owned(known)
    if timed_out:
        return None, "clean" if cleanup_ok and not survivors else "failed", len(survivors)
    return exit_code, "clean" if cleanup_ok and not survivors else "failed", len(survivors)


def _run_child(mode: str, capture_fd: int, env: dict[str, str]) -> tuple[int | None, str, int]:
    command = [sys.executable, "-I", str(FAKE_CHILD), "--capture-root", f"/proc/self/fd/{capture_fd}", "--mode", mode]
    child_env = dict(env)
    child_env["PYTHONPATH"] = ""
    process = subprocess.Popen(
        ["/usr/bin/setsid", *command],
        env=child_env,
        pass_fds=(capture_fd,),
        close_fds=True,
    )
    return _wait_fake_child_process(process)


def _run_bounded_tool(
    command: list[str],
    *,
    input_text: str | None = None,
    pass_fds: tuple[int, ...] = (),
) -> tuple[int, bytes, bytes]:
    """Run a project helper with bounded, unlinked stdout and stderr.

    The normalizer and publication writers are authenticated project helpers,
    but their pipes are still file-backed and polled so a replacement cannot
    consume unbounded supervisor memory. Their output is never echoed.
    """
    with (tempfile.TemporaryFile(mode="w+b") as stdout_file,
          tempfile.TemporaryFile(mode="w+b") as stderr_file):
        process = subprocess.Popen(
            command,
            stdin=subprocess.PIPE if input_text is not None else subprocess.DEVNULL,
            stdout=stdout_file,
            stderr=stderr_file,
            pass_fds=pass_fds,
            close_fds=True,
            env={"PATH": "/usr/bin:/bin", "PYTHONNOUSERSITE": "1"},
        )
        if input_text is not None and process.stdin is not None:
            try:
                process.stdin.write(input_text.encode("ascii"))
                process.stdin.close()
            except BrokenPipeError:
                pass
        deadline = time.monotonic() + MAX_TOOL_SECONDS
        overflow = False
        timed_out = False
        while process.poll() is None:
            if (os.fstat(stdout_file.fileno()).st_size > MAX_TOOL_OUTPUT_BYTES or
                    os.fstat(stderr_file.fileno()).st_size > MAX_TOOL_OUTPUT_BYTES):
                overflow = True
                process.terminate()
                break
            if time.monotonic() >= deadline:
                timed_out = True
                process.terminate()
                break
            time.sleep(0.01)
        if process.poll() is None:
            try:
                process.wait(timeout=1.0)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=1.0)
        if (os.fstat(stdout_file.fileno()).st_size > MAX_TOOL_OUTPUT_BYTES or
                os.fstat(stderr_file.fileno()).st_size > MAX_TOOL_OUTPUT_BYTES):
            overflow = True
        if timed_out:
            raise RunnerError("helper-timeout")
        if overflow:
            raise RunnerError("helper-output-overflow")
        stdout_file.seek(0)
        stderr_file.seek(0)
        return (
            process.returncode,
            stdout_file.read(MAX_TOOL_OUTPUT_BYTES + 1),
            stderr_file.read(MAX_TOOL_OUTPUT_BYTES + 1),
        )


def _descriptor_path(fd: int, name: str = "") -> Path:
    return Path(f"/proc/self/fd/{fd}" + (f"/{name}" if name else ""))


def _publish_outcome(
    capture_fd: int,
    capture_path: Path,
    child_status: str,
    child_exit: str,
    failure: str,
    *,
    cleanup_status: str,
    survivor_count: int,
) -> None:
    result, _, _ = _run_bounded_tool([sys.executable, "-I", str(OUTCOME_WRITER), "--output", str(_descriptor_path(capture_fd, "LoadedCodeRunnerTerminal.json")), "--directory-fd", str(capture_fd), "--role", ROLE, "--child-status", child_status, "--child-exit-status", child_exit, "--failure", failure, "--cleanup-status", cleanup_status, "--survivor-count", str(survivor_count)], pass_fds=(capture_fd,))
    if result != 0:
        raise RunnerError("publication-failed")


def _publish_lifecycle(
    capture_fd: int,
    capture_path: Path,
    child_status: str,
    child_exit: str,
    terminal_status: str,
    *,
    cleanup_status: str,
    survivor_count: int,
) -> None:
    result, _, _ = _run_bounded_tool([sys.executable, "-I", str(LIFECYCLE_WRITER), "--output", str(_descriptor_path(capture_fd, "LoadedCodeLifecycle.json")), "--directory-fd", str(capture_fd), "--role", ROLE, "--child-status", child_status, "--child-exit-status", child_exit, "--cleanup-status", cleanup_status, "--survivor-count", str(survivor_count), "--retention-status", "retained-verified", "--terminal-status", terminal_status], pass_fds=(capture_fd,))
    if result != 0:
        raise RunnerError("publication-failed")


def preflight() -> dict[str, object]:
    contract.validate_spec()
    for path in (FAKE_CHILD, NORMALIZER, OUTCOME_WRITER, LIFECYCLE_WRITER):
        info = os.lstat(path)
        if stat.S_ISLNK(info.st_mode) or not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid():
            raise RunnerError("tool-identity-refused")
    return {
        "schema": 8, "mode": contract.MODE, "role": ROLE,
        "launch": "disabled-until-cgroup-prefix-boundary",
        "real_launch_enabled": REAL_LAUNCH_ENABLED,
        "production_integration": False, "roots_created": False,
        "runtime_launched": False,
        "artifact_id": contract.ARTIFACT_ID,
        "artifact_contract_sha256": contract.ARTIFACT_CONTRACT_SHA256,
        "target_rva": contract.TARGET_RVA, "target_size": contract.TARGET_SIZE,
        "expected_disk_sha256": contract.DISK_SHA256,
        "image_sha256": contract.IMAGE_SHA256,
        "address_library_sha256": contract.ADDRESS_LIBRARY_SHA256,
        "address_library_size": contract.ADDRESS_LIBRARY_SIZE,
    }


def print_command() -> dict[str, object]:
    return {
        "schema": 8, "mode": contract.MODE, "role": ROLE,
        "loader": "private-overlay-loader", "data_binding": "descriptor-rooted-private-overlay",
        "environment": "exact-allowlist", "review_required": True,
        "real_launch_enabled": REAL_LAUNCH_ENABLED,
        "launch_boundary": "disabled-until-cgroup-prefix-boundary", "retry": False,
        "runtime_launched": False, "artifact_id": contract.ARTIFACT_ID,
        "artifact_contract_sha256": contract.ARTIFACT_CONTRACT_SHA256,
        "target_rva": contract.TARGET_RVA, "target_size": contract.TARGET_SIZE,
        "expected_disk_sha256": contract.DISK_SHA256,
        "image_sha256": contract.IMAGE_SHA256,
        "address_library_sha256": contract.ADDRESS_LIBRARY_SHA256,
        "address_library_size": contract.ADDRESS_LIBRARY_SIZE,
    }


def run_fake(mode: str, capture_root: Path, runtime_root: Path) -> int:
    if (not ROOT_RE.fullmatch(capture_root.name) or
            not ROOT_RE.fullmatch(runtime_root.name) or
            capture_root.name != runtime_root.name):
        raise RunnerError("capture-runtime-role-binding-refused")
    # Validate both authenticated parents before either fresh leaf is made.
    _owner_dir(capture_root.parent, "capture-parent")
    _owner_dir(runtime_root.parent, "runtime-parent")
    lock_fd, _ = _acquire_lock(runtime_root.parent)
    try:
        with _fresh_root(capture_root, "capture") as (capture_fd, capture_info), _fresh_root(runtime_root, "runtime") as (runtime_fd, runtime_info):
            _write_marker(runtime_fd)
            if not _root_is_same(capture_fd, capture_root, capture_info) or not _root_is_same(runtime_fd, runtime_root, runtime_info):
                raise RunnerError("root-replaced")
            env = _environment_contract(runtime_fd, capture_fd)
            child_exit: int | None = None
            cleanup_status = "not-needed"
            survivor_count = 0
            try:
                child_exit, cleanup_status, survivor_count = _run_child(mode, capture_fd, env)
                if (not _root_is_same(capture_fd, capture_root, capture_info) or
                        not _root_is_same(runtime_fd, runtime_root, runtime_info)):
                    raise RunnerError("root-replaced")
                if cleanup_status != "clean" or survivor_count != 0:
                    raise RunnerError("cleanup-failed")
                native = mode in {"match", "mismatch", "refused"}
                if native:
                    # Fake logs are useful for parser tests but may not claim
                    # native execution or occupy the retained-native names.
                    _publish_outcome(capture_fd, capture_root, "complete", str(child_exit), "setup-refused", cleanup_status=cleanup_status, survivor_count=survivor_count)
                    _publish_lifecycle(capture_fd, capture_root, "complete", str(child_exit), "malformed", cleanup_status=cleanup_status, survivor_count=survivor_count)
                else:
                    _publish_outcome(capture_fd, capture_root, "complete", str(child_exit), "native-log-missing" if mode == "missing" else "native-log-invalid", cleanup_status=cleanup_status, survivor_count=survivor_count)
                    _publish_lifecycle(capture_fd, capture_root, "complete", str(child_exit), "malformed", cleanup_status=cleanup_status, survivor_count=survivor_count)
            except RunnerError as error:
                failure = str(error)
                _publish_outcome(capture_fd, capture_root, "failed", "null" if child_exit is None else str(child_exit), failure if failure in {"child-timeout", "native-log-missing", "native-log-invalid", "publication-failed", "root-replaced", "setup-refused", "cleanup-failed", "survivors-present"} else "setup-refused", cleanup_status=cleanup_status, survivor_count=survivor_count)
                _publish_lifecycle(capture_fd, capture_root, "failed", "null" if child_exit is None else str(child_exit), "malformed", cleanup_status=cleanup_status, survivor_count=survivor_count)
                return 2
        return 0
    finally:
        fcntl.flock(lock_fd, fcntl.LOCK_UN)
        os.close(lock_fd)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--preflight", action="store_true")
    action.add_argument("--print-command", action="store_true")
    action.add_argument("--fake-child", choices=("match", "mismatch", "refused", "malformed", "missing"))
    parser.add_argument("--capture-root", type=Path)
    parser.add_argument("--runtime-root", type=Path)
    args = parser.parse_args(argv)
    if args.preflight:
        print(json.dumps(preflight(), sort_keys=True, separators=(",", ":")))
        return 0
    if args.print_command:
        print(json.dumps(print_command(), sort_keys=True, separators=(",", ":")))
        return 0
    if args.fake_child:
        if args.capture_root is None or args.runtime_root is None:
            raise SystemExit("fake lifecycle roots required")
        return run_fake(args.fake_child, args.capture_root, args.runtime_root)
    # Deliberately no real-launch action or dispatch exists in this module.
    # The shell owner boundary is the only future launch authority; this
    # Python entry point is limited to admission/preflight and fake tests.
    raise SystemExit("real-launch-disabled-process-free-only")


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RunnerError, contract.ContractError) as exc:
        print(str(exc), file=sys.stderr)
        raise SystemExit(2)
