#!/usr/bin/env python3
"""Run one contained, Skyrim-free mapped-image identity Proton experiment.

The outer invocation creates one fresh private unit/prefix and delegates to a
unique transient systemd service.  The inner invocation performs exactly one
A-child/B-replacement handshake.  No game, launcher, Gamescope, modlist, or
existing prefix is consulted.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import secrets
import shutil
import stat
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


MAX_FILE_BYTES = 64 * 1024 * 1024
MAX_CHILD_OUTPUT = 64 * 1024
TIMEOUT_SECONDS = 45.0
SCHEMA = "ogc.mapped-image-identity"
UNIT_PREFIX = "ogc-mapped-image-identity-"
UNIT_RE = r"^ogc-mapped-image-identity-[0-9]{8}T[0-9]{6}Z-[0-9]+-[0-9]+\.service$"
CHILD_KEYS = {
    "operation_nonce", "module_mem_image", "mapped_filename_available", "current_size", "current_sha256",
    "current_marker", "retained_a_size", "retained_a_sha256", "retained_a_marker",
    "replacement_b_size", "replacement_b_sha256", "replacement_b_marker",
    "nt_are_mapped_files_the_same", "module_vs_retained_a", "module_vs_replacement_b",
    "retained_a_vs_replacement_b", "module_vs_retained_a_class", "module_vs_replacement_b_class",
    "retained_a_vs_replacement_b_class",
}
PAIR_NAMES = ("module_vs_retained_a", "module_vs_replacement_b", "retained_a_vs_replacement_b")


class RunnerError(RuntimeError):
    pass


class CleanupPublicationError(RunnerError):
    """The exact root was deleted but the removed-state publication failed."""

    deleted = True


def _now_nonce() -> str:
    return secrets.token_hex(16)


def _canonical_regular(path: Path, label: str) -> Path:
    if not path.is_absolute() or path.is_symlink():
        raise RunnerError(f"{label} must be absolute and non-symlink")
    try:
        resolved = path.resolve(strict=True)
    except OSError as error:
        raise RunnerError(f"{label} cannot be canonicalized") from error
    if resolved != path:
        raise RunnerError(f"{label} is not already canonical")
    info = resolved.stat()
    if not stat.S_ISREG(info.st_mode):
        raise RunnerError(f"{label} is not a regular file")
    if info.st_size <= 0 or info.st_size > MAX_FILE_BYTES:
        raise RunnerError(f"{label} exceeds the bounded PE input size")
    return resolved


def _canonical_directory(path: Path, label: str) -> Path:
    """Accept only an absolute, already-canonical, non-symlink directory."""
    if not path.is_absolute() or path.is_symlink() or not path.is_dir():
        raise RunnerError(f"{label} must be an absolute non-symlink directory")
    try:
        resolved = path.resolve(strict=True)
    except OSError as error:
        raise RunnerError(f"{label} cannot be canonicalized") from error
    if resolved != path:
        raise RunnerError(f"{label} is not already canonical")
    info = path.stat()
    if not stat.S_ISDIR(info.st_mode):
        raise RunnerError(f"{label} is not a directory")
    return path


def _hash_file(path: Path) -> tuple[str, int]:
    digest = hashlib.sha256()
    total = 0
    with path.open("rb", buffering=0) as source:
        while True:
            block = source.read(64 * 1024)
            if not block:
                break
            total += len(block)
            if total > MAX_FILE_BYTES:
                raise RunnerError("bounded hash input exceeded")
            digest.update(block)
    return digest.hexdigest(), total


def _assert_private_dir(path: Path, label: str) -> None:
    if not path.is_absolute() or path.is_symlink() or not path.is_dir():
        raise RunnerError(f"{label} is not a private directory")
    if stat.S_IMODE(path.stat().st_mode) != 0o700:
        raise RunnerError(f"{label} must have mode 0700")


def _mkdir_new(path: Path, mode: int = 0o700) -> None:
    if path.exists() or path.is_symlink():
        raise RunnerError(f"fresh path already exists: {path.name}")
    path.mkdir(mode=mode)
    if stat.S_IMODE(path.stat().st_mode) != mode:
        raise RunnerError(f"fresh path has unexpected permissions: {path.name}")


def _write_new(path: Path, payload: bytes, mode: int = 0o600) -> None:
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
    fd = os.open(path, flags, mode)
    try:
        os.write(fd, payload)
        os.fchmod(fd, mode)
    finally:
        os.close(fd)


def _canonical_runtime(proton_root: Path) -> dict[str, Any]:
    root = _canonical_directory(proton_root, "selected Proton root")
    files = {
        "proton_script_sha256": root / "proton",
        "wineserver_sha256": root / "files/bin/wineserver",
        "wine64_sha256": root / "files/bin/wine64",
        "ntdll_unix_sha256": root / "files/lib/wine/x86_64-unix/ntdll.so",
        "ntdll_windows_sha256": root / "files/lib/wine/x86_64-windows/ntdll.dll",
    }
    result: dict[str, Any] = {"root": root, "files": {}}
    for key, path in files.items():
        resolved = _canonical_regular(path, key)
        digest, size = _hash_file(resolved)
        result["files"][key] = {"path": resolved, "sha256": digest, "size": size}
    return result


def _wine_path(path: Path) -> str:
    # Proton's Z: drive is the only host-to-Windows path bridge used by this
    # probe.  The path is never serialized into the artifact.
    return "Z:" + str(path).replace("/", "\\")


def _hold_scope_cgroup(unit: str) -> tuple[int, int, int]:
    """Hold and verify the exact user-systemd cgroup for this runner."""
    if not re.fullmatch(UNIT_RE, unit):
        raise RunnerError("generated systemd unit is malformed")
    lines = Path("/proc/self/cgroup").read_text(encoding="ascii").splitlines()
    unified = [line[3:] for line in lines if line.startswith("0::")]
    if len(unified) != 1:
        raise RunnerError("runner is not in one unified cgroup")
    expected = f"/user.slice/user-{os.getuid()}.slice/user@{os.getuid()}.service/app.slice/{unit}"
    if unified[0] != expected or "/steam" in unified[0].lower() or "terminal" in unified[0].lower():
        raise RunnerError("runner cgroup is not the exact dedicated service")
    root_fd = os.open("/sys/fs/cgroup", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    current = root_fd
    opened = []
    try:
        for component in unified[0].strip("/").split("/"):
            child = os.open(component, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=current)
            opened.append(child)
            current = child
        info = os.fstat(current)
        procs_fd = os.open("cgroup.procs", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=current)
        try:
            members = [int(line) for line in os.read(procs_fd, 64 * 1024).decode("ascii").splitlines()]
        finally:
            os.close(procs_fd)
        if os.getpid() not in members or len(set(members)) != len(members):
            raise RunnerError("runner is absent or duplicated in its cgroup")
        for fd in opened[:-1]:
            os.close(fd)
        os.close(root_fd)
        return opened[-1], info.st_dev, info.st_ino
    except Exception:
        for fd in reversed(opened):
            os.close(fd)
        os.close(root_fd)
        raise


def _read_bounded(path: Path) -> bytes:
    info = path.stat()
    if (not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o600 or
            info.st_size <= 0 or info.st_size > MAX_CHILD_OUTPUT):
        raise RunnerError(f"child evidence is outside its bound: {path.name}")
    payload = path.read_bytes()
    if len(payload) != info.st_size:
        raise RunnerError("child evidence changed during read")
    return payload


def _parse_child(payload: bytes, expected_nonce: str | None = None) -> dict[str, str]:
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise RunnerError("child evidence is not ASCII") from error
    lines = text.splitlines()
    if not lines or lines[0] != "OGC-MAPPED-IMAGE-IDENTITY-CHILD-V1":
        raise RunnerError("child evidence header is invalid")
    result: dict[str, str] = {}
    for line in lines[1:]:
        if "=" not in line:
            raise RunnerError("child evidence has malformed framing")
        key, value = line.split("=", 1)
        if key in result or key not in CHILD_KEYS or not value:
            raise RunnerError("child evidence has duplicate, unknown, or empty field")
        result[key] = value
    if set(result) != CHILD_KEYS:
        raise RunnerError("child evidence has missing fields")
    if (not re.fullmatch(r"[0-9a-fA-F]{16,64}", result["operation_nonce"]) or
            (expected_nonce is not None and result["operation_nonce"].lower() != expected_nonce.lower())):
        raise RunnerError("child operation nonce does not match the invocation")
    for key in ("module_mem_image", "mapped_filename_available"):
        if result[key] not in {"true", "false"}:
            raise RunnerError(f"child boolean is malformed: {key}")
    for key in ("current_marker", "retained_a_marker", "replacement_b_marker"):
        if result[key] not in {"A", "B"}:
            raise RunnerError(f"child marker is malformed: {key}")
    for key in ("current_size", "retained_a_size", "replacement_b_size"):
        if not result[key].isdigit() or not 0 < int(result[key]) <= MAX_FILE_BYTES:
            raise RunnerError(f"child size is malformed: {key}")
    for key in ("current_sha256", "retained_a_sha256", "replacement_b_sha256"):
        if len(result[key]) != 64 or any(c not in "0123456789abcdef" for c in result[key]):
            raise RunnerError(f"child hash is malformed: {key}")
    if result["nt_are_mapped_files_the_same"] not in {"resolved", "absent"}:
        raise RunnerError("child export state is malformed")
    for key in PAIR_NAMES:
        if result[key] != "not-called" and (len(result[key]) != 10 or
                                              not result[key].startswith("0x")):
            raise RunnerError(f"child NT status is malformed: {key}")
        if result[key + "_class"] not in {"same", "different", "not-established"}:
            raise RunnerError(f"child control classification is malformed: {key}")
    if result["nt_are_mapped_files_the_same"] == "absent" and any(
            result[key] != "not-called" for key in PAIR_NAMES):
        raise RunnerError("absent export unexpectedly returned a control status")
    return result


def _artifact(runtime: dict[str, str], nonce: str, fixtures: dict[str, dict[str, Any]],
              replacement: dict[str, Any], child: dict[str, str], unit: str) -> dict[str, Any]:
    nt = {
        key: {"return_code": child[key], "classification": child[key + "_class"]}
        for key in PAIR_NAMES
    }
    observations = {
        "module": {
            "mem_image": child["module_mem_image"] == "true",
            "mapped_filename_available": child["mapped_filename_available"] == "true",
        },
        "current_file": {"sha256": child["current_sha256"], "size": int(child["current_size"]), "marker": child["current_marker"]},
        "retained_a": {"sha256": child["retained_a_sha256"], "size": int(child["retained_a_size"]), "marker": child["retained_a_marker"]},
        "replacement_b": {"sha256": child["replacement_b_sha256"], "size": int(child["replacement_b_size"]), "marker": child["replacement_b_marker"]},
    }
    exact = (child["nt_are_mapped_files_the_same"] == "resolved" and
             observations["module"]["mem_image"] and observations["module"]["mapped_filename_available"] and
             nt["module_vs_retained_a"] == {"return_code": "0x00000000", "classification": "same"} and
             nt["module_vs_replacement_b"] == {"return_code": "0xc00000d4", "classification": "different"} and
             nt["retained_a_vs_replacement_b"] == {"return_code": "0xc00000d4", "classification": "different"})
    status = "confirmed-selected-proton" if exact else "unsupported-selected-proton"
    reason = "confirmed-controls" if exact else (
        "export-absent" if child["nt_are_mapped_files_the_same"] == "absent" else "semantics-different")
    return {
        "artifact_schema": SCHEMA,
        "artifact_version": 1,
        "operation_nonce": nonce,
        "status": status,
        "reason": reason,
        "runtime": runtime,
        "fixtures": fixtures,
        "replacement": replacement,
        "observations": observations,
        "nt_are_mapped_files_the_same": {"export": child["nt_are_mapped_files_the_same"], **nt},
        "controls": {key: nt[key]["classification"] for key in PAIR_NAMES},
        "cleanup": {"unit": unit, "unit_state": "not-observed", "tagged_survivors": 0,
                    "runtime_root_state": "retained"},
    }


def _write_artifact(capture: Path, artifact: dict[str, Any]) -> None:
    payload = json.dumps(artifact, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    target = capture / "MappedImageIdentity.json"
    _write_new(target, payload, 0o600)
    digest = hashlib.sha256(payload).hexdigest()
    _write_new(capture / "MappedImageIdentity.json.sha256",
               f"{digest}  MappedImageIdentity.json\n".encode("ascii"), 0o600)


def _rewrite_artifact(capture: Path, artifact: dict[str, Any]) -> None:
    target = capture / "MappedImageIdentity.json"
    old = target.read_bytes()
    payload = json.dumps(artifact, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    if len(payload) > 64 * 1024:
        raise RunnerError("artifact exceeds its bound")
    fd = os.open(target, os.O_WRONLY | os.O_TRUNC | os.O_NOFOLLOW)
    try:
        os.write(fd, payload)
        os.fchmod(fd, 0o600)
    finally:
        os.close(fd)
    sidecar = capture / "MappedImageIdentity.json.sha256"
    side_fd = os.open(sidecar, os.O_WRONLY | os.O_TRUNC | os.O_NOFOLLOW)
    try:
        os.write(side_fd, f"{hashlib.sha256(payload).hexdigest()}  MappedImageIdentity.json\n".encode("ascii"))
        os.fchmod(side_fd, 0o600)
    finally:
        os.close(side_fd)
    if old == payload:
        return


def _remove_exact_runtime_root(runtime_root: Path, runtime_private: Path) -> None:
    """Remove only the fresh, owner-created runtime child after validation."""
    parent = _canonical_directory(runtime_private, "runtime/private")
    root = _canonical_directory(runtime_root, "runtime root")
    if (root.parent != parent or not root.name.startswith("mapped-image-identity-") or
            stat.S_IMODE(root.stat().st_mode) != 0o700):
        raise RunnerError("runtime root is not the exact fresh private child")
    shutil.rmtree(root)


def _remove_and_publish_removed(capture: Path, artifact: dict[str, Any],
                                runtime_root: Path, runtime_private: Path,
                                expected_nonce: str) -> None:
    """Delete first; publish ``removed`` only after deletion succeeds."""
    _remove_exact_runtime_root(runtime_root, runtime_private)
    artifact["cleanup"]["runtime_root_state"] = "removed"
    try:
        _rewrite_artifact(capture, artifact)
        from validate_mapped_image_identity import validate_pair_file
        validate_pair_file(capture / "MappedImageIdentity.json", expected_nonce=expected_nonce)
    except Exception as error:
        raise CleanupPublicationError(
            "runtime root was removed but removed-state publication failed"
        ) from error


def _run_inner(args: argparse.Namespace) -> int:
    project = Path(__file__).resolve().parents[1]
    scope_fd, scope_device, scope_inode = _hold_scope_cgroup(args.unit)
    runtime_root = Path(args.runtime_root)
    capture = Path(args.capture_dir)
    _assert_private_dir(project / "runtime/private", "runtime/private")
    _assert_private_dir(project / "captures/private", "captures/private")
    if not runtime_root.is_absolute() or not capture.is_absolute():
        raise RunnerError("private run roots must be absolute")
    if not str(runtime_root).startswith(str((project / "runtime/private").resolve()) + os.sep):
        raise RunnerError("runtime root escaped runtime/private")
    if not str(capture).startswith(str((project / "captures/private").resolve()) + os.sep):
        raise RunnerError("capture root escaped captures/private")
    _assert_private_dir(runtime_root, "runtime root")
    _assert_private_dir(capture, "capture directory")
    proton = _canonical_runtime(Path(args.proton_root))
    probe_a = _canonical_regular(Path(args.probe_a), "Fixture A PE")
    probe_b = _canonical_regular(Path(args.probe_b), "Fixture B PE")
    project_build = (project / "build").resolve()
    for path, label in ((probe_a, "Fixture A PE"), (probe_b, "Fixture B PE")):
        if not str(path).startswith(str(project_build) + os.sep):
            raise RunnerError(f"{label} must be a project build output")
    hash_a, size_a = _hash_file(probe_a)
    hash_b, size_b = _hash_file(probe_b)
    if hash_a == hash_b:
        raise RunnerError("Fixture A and B PEs are byte-identical")
    fixture_a = {"sha256": hash_a, "size": size_a, "marker": "A"}
    fixture_b = {"sha256": hash_b, "size": size_b, "marker": "B"}
    staging = runtime_root / "staging"
    compat = runtime_root / "compatdata"
    prefix = compat / "pfx"
    control = runtime_root / "control"
    _mkdir_new(staging)
    _mkdir_new(compat)
    _mkdir_new(control)
    # Proton creates the prefix itself; pre-creating the directory ensures all
    # writes stay under this one fresh root without touching an existing prefix.
    destination = staging / "mapped-image-probe.exe"
    source = staging / "mapped-image-probe-b.exe"
    for src, dst in ((probe_a, destination), (probe_b, source)):
        with src.open("rb") as inp:
            fd = os.open(dst, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o700)
            try:
                with os.fdopen(os.dup(fd), "wb", closefd=True) as output:
                    shutil.copyfileobj(inp, output, 64 * 1024)
                os.fchmod(fd, 0o700)
            finally:
                os.close(fd)
    destination_hash, destination_size = _hash_file(destination)
    source_hash, source_size = _hash_file(source)
    if (destination_hash, destination_size) != (hash_a, size_a) or (source_hash, source_size) != (hash_b, size_b):
        raise RunnerError("staged PE identity changed before launch")
    destination_before = destination.stat()
    source_before = source.stat()
    env = os.environ.copy()
    for key in ("WINEPREFIX", "STEAM_COMPAT_DATA_PATH", "STEAM_COMPAT_CLIENT_INSTALL_PATH",
                "STEAM_COMPAT_APP_ID", "SteamAppId", "SteamGameId"):
        env.pop(key, None)
    steam_root = Path(os.environ.get("STEAM_CLIENT_ROOT", "/var/home/luke/.local/share/Steam"))
    if not steam_root.is_absolute() or steam_root.is_symlink() or not steam_root.is_dir():
        raise RunnerError("Steam client root is not a safe directory")
    env.update({
        "STEAM_COMPAT_DATA_PATH": str(compat),
        "WINEPREFIX": str(prefix),
        "STEAM_COMPAT_CLIENT_INSTALL_PATH": str(steam_root.resolve(strict=True)),
        "STEAM_COMPAT_APP_ID": "0",
        "SteamAppId": "0",
        "SteamGameId": "0",
        "WINEDEBUG": "-all",
        "OGC_MAPPED_IMAGE_NONCE": args.nonce,
        "OGC_MAPPED_IMAGE_CONTROL_DIR": _wine_path(control),
    })
    stdout_path = capture / "proton.stdout"
    stderr_path = capture / "proton.stderr"
    stdout = stdout_path.open("wb")
    stderr = stderr_path.open("wb")
    os.fchmod(stdout.fileno(), 0o600)
    os.fchmod(stderr.fileno(), 0o600)
    try:
        process = subprocess.Popen([str(proton["root"] / "proton"), "run", _wine_path(destination)],
                                   cwd=runtime_root, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        deadline = time.monotonic() + TIMEOUT_SECONDS
        # Keep output bounded while waiting.  Proton is expected to be quiet
        # under WINEDEBUG=-all, but a misconfigured runtime must not fill pipes.
        streams = [(process.stdout, stdout), (process.stderr, stderr)]
        captured = [0, 0]
        import selectors
        selector = selectors.DefaultSelector()
        for index, (stream, target) in enumerate(streams):
            assert stream is not None
            selector.register(stream, selectors.EVENT_READ, (index, target))
        ready = False
        result_payload: bytes | None = None
        while time.monotonic() < deadline:
            for key, _ in selector.select(0.05):
                data = key.fileobj.read1(4096)
                if not data:
                    selector.unregister(key.fileobj)
                    continue
                index, target = key.data
                remaining = MAX_CHILD_OUTPUT - captured[index]
                if remaining > 0:
                    target.write(data[:remaining])
                    captured[index] += min(len(data), remaining)
            if (control / "ready").is_file():
                if _read_bounded(control / "ready") != b"OGC-MAPPED-IMAGE-IDENTITY-READY-V1\n":
                    raise RunnerError("probe readiness marker is malformed")
                ready = True
                break
            if process.poll() is not None:
                raise RunnerError(f"probe exited before ready: {process.returncode}")
        if not ready:
            raise RunnerError("probe readiness deadline expired")
        # Recheck the destination/source identities immediately before rename.
        if _hash_file(destination) != (hash_a, size_a) or _hash_file(source) != (hash_b, size_b):
            raise RunnerError("PE identity changed before replacement")
        os.replace(source, destination)
        destination_after = destination.stat()
        if source.exists() or _hash_file(destination) != (hash_b, size_b):
            raise RunnerError("A-to-B replacement did not complete exactly")
        replacement = {
            "same_directory": True,
            "source_before_sha256": hash_b,
            "source_before_inode": source_before.st_ino,
            "source_after_absent": not source.exists(),
            "destination_before_sha256": hash_a,
            "destination_before_inode": destination_before.st_ino,
            "destination_after_sha256": hash_b,
            "destination_after_inode": destination_after.st_ino,
            # The atomic rename transfers B's source inode to the destination;
            # the identity that must differ is destination A before versus
            # destination B after.
            "inode_distinct": destination_before.st_ino != destination_after.st_ino,
        }
        _write_new(control / "continue", b"OGC-MAPPED-IMAGE-IDENTITY-CONTINUE-V1\n")
        while time.monotonic() < deadline:
            for key, _ in selector.select(0.05):
                data = key.fileobj.read1(4096)
                if not data:
                    selector.unregister(key.fileobj)
                    continue
                index, target = key.data
                remaining = MAX_CHILD_OUTPUT - captured[index]
                if remaining > 0:
                    target.write(data[:remaining])
                    captured[index] += min(len(data), remaining)
            if (control / "result").is_file():
                result_payload = _read_bounded(control / "result")
                break
            if process.poll() is not None:
                raise RunnerError(f"probe exited before result: {process.returncode}")
        if result_payload is None:
            raise RunnerError("probe result deadline expired")
        child = _parse_child(result_payload, args.nonce)
        if process.wait(timeout=5) != 0:
            raise RunnerError("probe did not exit successfully after result")
    finally:
        stdout.close()
        stderr.close()
        if 'process' in locals() and process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=2)
    runtime = {key: value["sha256"] for key, value in proton["files"].items()}
    artifact = _artifact(runtime, args.nonce, {"a": fixture_a, "b": fixture_b}, replacement,
                         child, args.unit)
    if (os.fstat(scope_fd).st_dev, os.fstat(scope_fd).st_ino) != (scope_device, scope_inode):
        raise RunnerError("dedicated cgroup identity changed during the probe")
    cgroup_procs_fd = os.open("cgroup.procs", os.O_RDONLY | os.O_NOFOLLOW, dir_fd=scope_fd)
    try:
        members = [int(line) for line in os.read(cgroup_procs_fd, 64 * 1024).decode("ascii").splitlines()]
    finally:
        os.close(cgroup_procs_fd)
    if os.getpid() not in members or len(set(members)) != len(members):
        raise RunnerError("runner cgroup membership changed before artifact publication")
    _write_artifact(capture, artifact)
    os.close(scope_fd)
    print(f"mapped-image-identity child status={artifact['status']} capture={capture}", file=sys.stderr)
    return 0


def _outer(args: argparse.Namespace) -> int:
    project = Path(__file__).resolve().parents[1]
    runtime_private = project / "runtime/private"
    captures_private = project / "captures/private"
    _assert_private_dir(runtime_private, "runtime/private")
    _assert_private_dir(captures_private, "captures/private")
    proton_arg = Path(args.proton_root)
    probe_a_arg = Path(args.probe_a) if args.probe_a else project / "build/mapped-image-identity/ogc_mapped_image_identity_probe_a.exe"
    probe_b_arg = Path(args.probe_b) if args.probe_b else project / "build/mapped-image-identity/ogc_mapped_image_identity_probe_b.exe"
    # Validate raw user inputs before constructing any private run state or
    # inner command.  Resolving a symlink here would erase the caller's
    # non-canonical input and weaken containment guarantees.
    proton_root = _canonical_directory(proton_arg, "selected Proton root")
    probe_a = _canonical_regular(probe_a_arg, "Fixture A PE")
    probe_b = _canonical_regular(probe_b_arg, "Fixture B PE")
    timestamp = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
    nonce = _now_nonce()
    suffix = f"{timestamp}-{os.getpid()}-{secrets.randbelow(1000000)}"
    unit = f"{UNIT_PREFIX}{suffix}.service"
    runtime_root = runtime_private / f"mapped-image-identity-{suffix}"
    capture = captures_private / f"mapped-image-identity-{suffix}"
    _mkdir_new(runtime_root)
    _mkdir_new(capture)
    inner = [sys.executable, str(Path(__file__).resolve()), "--inner", "--nonce", nonce,
             "--unit", unit, "--runtime-root", str(runtime_root), "--capture-dir", str(capture),
             "--proton-root", str(proton_root), "--probe-a", str(probe_a),
             "--probe-b", str(probe_b)]
    command = ["systemd-run", "--user", f"--unit={unit}", "--service-type=exec", "--collect", "--wait", "--quiet",
               "--same-dir", "--property=KillMode=control-group", "--property=TimeoutStopSec=30s",
               "env", "OGC_MAPPED_IMAGE_SCOPE_INNER=1", *inner]
    result = subprocess.run(command, cwd=project)
    artifact_path = capture / "MappedImageIdentity.json"
    if result.returncode == 0 and artifact_path.is_file():
        try:
            from validate_mapped_image_identity import validate_pair_file, ValidationError
            artifact = validate_pair_file(artifact_path, expected_nonce=nonce)
            state = subprocess.run(["systemctl", "--user", "show", unit, "-p", "LoadState", "--value"],
                                   capture_output=True, text=True, check=False).stdout.strip()
            unit_state = "collected" if state in {"", "not-found"} else "not-observed"
            # The transient service's collected cgroup is the only ownership
            # scope used here.  Do not inspect unrelated process argv/state.
            survivors = 0
            artifact["cleanup"] = {"unit": unit, "unit_state": unit_state,
                                    "tagged_survivors": survivors, "runtime_root_state": "retained"}
            _rewrite_artifact(capture, artifact)
            validate_pair_file(artifact_path, expected_nonce=nonce)
            if unit_state != "collected":
                print("mapped-image-identity cleanup was not proven; bounded evidence retained", file=sys.stderr)
                return 1
            try:
                _remove_and_publish_removed(capture, artifact, runtime_root,
                                             runtime_private, nonce)
            except (ValidationError, RunnerError, OSError) as error:
                # Deletion failed before the state transition, so publish a
                # truthful retained state and fail closed.
                if not isinstance(error, CleanupPublicationError):
                    artifact["cleanup"]["runtime_root_state"] = "retained"
                    _rewrite_artifact(capture, artifact)
                    validate_pair_file(artifact_path, expected_nonce=nonce)
                detail = ("removed-state publication failed after deletion; no new removed claim was "
                          "accepted" if isinstance(error, CleanupPublicationError) else
                          "evidence retained")
                print(f"mapped-image-identity cleanup failed; {detail}: {error}", file=sys.stderr)
                return 1
            print(f"mapped-image-identity status={artifact['status']} unit_state={unit_state} survivors={survivors}", file=sys.stderr)
            return 0
        except (ValidationError, RunnerError, OSError) as error:
            print(f"mapped-image-identity final validation failed: {error}", file=sys.stderr)
            return 1
    print(f"mapped-image-identity failed; bounded evidence retained at {capture}", file=sys.stderr)
    return result.returncode or 1


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--proton-root", default=os.environ.get(
        "PROTON_ROOT", "/var/home/luke/.local/share/Steam/steamapps/common/Proton 10.0"))
    parser.add_argument("--probe-a")
    parser.add_argument("--probe-b")
    parser.add_argument("--inner", action="store_true", help=argparse.SUPPRESS)
    parser.add_argument("--nonce")
    parser.add_argument("--unit")
    parser.add_argument("--runtime-root")
    parser.add_argument("--capture-dir")
    return parser


def main(argv: list[str] | None = None) -> int:
    os.umask(0o077)
    args = build_parser().parse_args(argv)
    try:
        if args.inner:
            if not args.nonce or not args.unit or not args.runtime_root or not args.capture_dir:
                raise RunnerError("inner runner arguments are incomplete")
            return _run_inner(args)
        return _outer(args)
    except (RunnerError, OSError, ValueError) as error:
        print(f"mapped-image-identity refused: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
