#!/usr/bin/env python3
"""Validate and print the process-free F-284B launch-readiness packet.

This module is deliberately an admission/manifest boundary, not a launcher.
The only launch action is closed until a later review wires the established
observer cgroup and dedicated-prefix lifecycle into this schema-8 mode.  The
manifest contains sanitized relative project paths for source-owned helpers
and labels plus identities for private runtime dependencies; it never records
private absolute paths or runtime data.
"""

from __future__ import annotations

import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import stat
import sys
from typing import Any


_project_root = os.environ.get("F284B_PROJECT_ROOT")
ROOT = Path(_project_root) if _project_root else Path(__file__).resolve().parents[1]
# The lifecycle may execute this packet through an authenticated held packet
# FD.  In that boundary ``__file__`` is ``/proc/self/fd/N``; the manifest is
# therefore supplied through a separately held descriptor, never recovered
# from a mutable pathname.  Ordinary direct use retains the project-local
# default for offline packet tests.
MANIFEST = Path(os.environ.get(
    "F284B_MANIFEST_PATH",
    str(Path(__file__).with_name("loaded_code_attestation_launch_manifest_f284b.json")),
))
SEALED_COMPONENT_MODE = os.environ.get("F284B_SEALED_COMPONENT_MODE") == "1"
SEALED_COMPONENT_ROOT = "/sealed"
MAX_MANIFEST_BYTES = 64 * 1024
MAX_COMPONENT_BYTES = 2 * 1024 * 1024
SCHEMA = 2841
MODE = "loaded-code-attestation-v8"
ROLE = "loaded-code-01"
RUNTIME = "1.6.1170.0"
CONTRACT = "ogc-loaded-code-attestation-staging-v1"
ARTIFACT_ID = "ogc-loaded-code-attestation-probe-v1"
ARTIFACT_CONTRACT_SHA256 = "959ef846e388f9c4424778fa80856dc075540fb4ad6687dfdaaaa7cdf384bf1d"
ARTIFACT_DLL_SHA256 = "3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b"
ARTIFACT_DLL_SIZE = 1527296
ARTIFACT_DLL_MODE = 493
ARTIFACT_ZIP_SHA256 = "6c9b2be34d6ebad1e4eccb93f945f6568b4d1fc90933b76636fbcecc5b7cbdba"
ARTIFACT_ZIP_SIZE = 522312
ARTIFACT_ZIP_MODE = 420
INPUT_IDENTITIES = {
    "input-address-library": (420, 795129, "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"),
    "input-gamescope": (493, 3396272, "b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082"),
    "input-ntdll-unix": (365, 725048, "fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3"),
    "input-ntdll-windows": (365, 1121318, "99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f"),
    "input-proton": (493, 88099, "f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e"),
    "input-skse-loader": (420, 225792, "730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc"),
    "input-skyrim-image": (493, 37157144, "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"),
    "input-steamclient32": (493, 48880896, "79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b"),
    "input-steamclient64": (493, 46520512, "abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7"),
    "input-wine64": (493, 16904, "0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35"),
    "input-wineserver": (493, 729712, "e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149"),
}


class PacketError(ValueError):
    """A bounded packet or source identity cannot be authenticated."""


def _bounded_pread(fd: int, size: int, label: str) -> bytes:
    """Read exactly one bounded descriptor snapshot without changing offset."""
    if size < 1 or size > MAX_COMPONENT_BYTES:
        raise PacketError(f"{label}-size-refused")
    chunks: list[bytes] = []
    offset = 0
    while offset < size:
        try:
            chunk = os.pread(fd, min(65536, size - offset), offset)
        except OSError as exc:
            raise PacketError(f"{label}-read-refused") from exc
        if not chunk:
            raise PacketError(f"{label}-short-read")
        chunks.append(chunk)
        offset += len(chunk)
    if offset != size:
        raise PacketError(f"{label}-size-refused")
    return b"".join(chunks)


def _sealed_descriptor_identity(fd: int, expected: dict[str, Any], label: str) -> None:
    """Authenticate a native sealed memfd; never consult a public pathname."""
    if not isinstance(fd, int) or fd < 3 or fd > 1048575:
        raise PacketError(f"{label}-descriptor-refused")
    try:
        held = os.fstat(fd)
        seals = fcntl_get_seals(fd) if IMMUTABLE_SNAPSHOT_MODE else 0
    except OSError as exc:
        raise PacketError(f"{label}-descriptor-refused") from exc
    if (not stat.S_ISREG(held.st_mode) or held.st_uid != os.getuid() or
            stat.S_IMODE(held.st_mode) != expected["mode"] or
            held.st_size != expected["size"] or
            (IMMUTABLE_SNAPSHOT_MODE and seals & REQUIRED_SEALS != REQUIRED_SEALS)):
        raise PacketError(f"{label}-identity-refused")
    raw = _bounded_pread(fd, expected["size"], label)
    if hashlib.sha256(raw).hexdigest() != expected["sha256"]:
        raise PacketError(f"{label}-digest-refused")


F_SEAL_SEAL = getattr(fcntl, "F_SEAL_SEAL", 0x0001)
F_SEAL_SHRINK = getattr(fcntl, "F_SEAL_SHRINK", 0x0002)
F_SEAL_GROW = getattr(fcntl, "F_SEAL_GROW", 0x0004)
F_SEAL_WRITE = getattr(fcntl, "F_SEAL_WRITE", 0x0008)
REQUIRED_SEALS = F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE
IMMUTABLE_SNAPSHOT_MODE = os.environ.get("F284B_IMMUTABLE_SNAPSHOT") == "1"


def fcntl_get_seals(fd: int) -> int:
    # Python's fcntl module exposes F_GET_SEALS only on some libc/Python
    # combinations.  The Linux command value is stable and is the same one
    # used by the native bootstrap.
    return fcntl.fcntl(fd, getattr(fcntl, "F_GET_SEALS", 1034))


def _component_fd_map() -> dict[str, int]:
    raw = os.environ.get("F284B_COMPONENT_FDS", "")
    if not raw:
        return {}
    values: dict[str, int] = {}
    for token in raw.split(","):
        label, separator, fd_text = token.partition("=")
        if (not separator or not label or label in values or
                not fd_text.isdigit() or not 3 <= int(fd_text) <= 1048575):
            raise PacketError("component-descriptor-map-refused")
        values[label] = int(fd_text)
    return values


def _pairs(items: list[tuple[str, Any]]) -> dict[str, Any]:
    value: dict[str, Any] = {}
    for key, item in items:
        if key in value:
            raise PacketError("manifest-duplicate-key")
        value[key] = item
    return value


def _read_manifest() -> tuple[dict[str, Any], bytes]:
    descriptor_fd: int | None = None
    manifest_text = os.fspath(MANIFEST)
    if SEALED_COMPONENT_MODE and manifest_text != "/sealed/manifest":
        raise PacketError("sealed-manifest-path-refused")
    if manifest_text.startswith("/proc/self/fd/"):
        suffix = manifest_text.removeprefix("/proc/self/fd/")
        if (not suffix.isdigit() or int(suffix) < 3 or int(suffix) > 1048575):
            raise PacketError("manifest-descriptor-refused")
        descriptor_fd = int(suffix)
    try:
        info = os.fstat(descriptor_fd) if descriptor_fd is not None else os.lstat(MANIFEST)
    except OSError as exc:
        raise PacketError("manifest-missing") from exc
    if ((descriptor_fd is None and stat.S_ISLNK(info.st_mode)) or
            not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != 0o644 or info.st_size > MAX_MANIFEST_BYTES or
            (descriptor_fd is not None and IMMUTABLE_SNAPSHOT_MODE and
             (fcntl_get_seals(descriptor_fd) & REQUIRED_SEALS) != REQUIRED_SEALS)):
        raise PacketError("manifest-identity-refused")
    try:
        if descriptor_fd is not None:
            held = os.fstat(descriptor_fd)
            if ((held.st_dev, held.st_ino, held.st_size, held.st_uid,
                 stat.S_IMODE(held.st_mode)) !=
                (info.st_dev, info.st_ino, info.st_size, os.getuid(), 0o644)):
                raise PacketError("manifest-replaced")
            fd = os.dup(descriptor_fd)
            os.set_inheritable(fd, False)
        else:
            flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_CLOEXEC", 0)
            fd = os.open(MANIFEST, flags)
    except OSError as exc:
        raise PacketError("manifest-open-refused") from exc
    try:
        held = os.fstat(fd)
        if (not stat.S_ISREG(held.st_mode) or held.st_uid != os.getuid() or
                stat.S_IMODE(held.st_mode) != 0o644 or held.st_size > MAX_MANIFEST_BYTES or
                (held.st_dev, held.st_ino) != (info.st_dev, info.st_ino)):
            raise PacketError("manifest-replaced")
        raw = _bounded_pread(fd, info.st_size, "manifest")
        after = os.fstat(fd)
    finally:
        os.close(fd)
    current = None if descriptor_fd is not None else os.lstat(MANIFEST)
    if ((after.st_dev, after.st_ino, after.st_size) !=
            (info.st_dev, info.st_ino, len(raw)) or
            (current is not None and
             (current.st_dev, current.st_ino, current.st_size) !=
             (info.st_dev, info.st_ino, len(raw)))):
        raise PacketError("manifest-changed")
    expected_digest = os.environ.get("F284B_MANIFEST_SHA256", "")
    if expected_digest:
        if (len(expected_digest) != 64 or
                any(char not in "0123456789abcdef" for char in expected_digest) or
                hashlib.sha256(raw).hexdigest() != expected_digest):
            raise PacketError("manifest-digest-refused")
    try:
        value = json.loads(raw.decode("ascii"), object_pairs_hook=_pairs)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise PacketError("manifest-json-refused") from exc
    if not isinstance(value, dict):
        raise PacketError("manifest-object-refused")
    return value, raw


def _hex(value: Any, label: str) -> None:
    if (not isinstance(value, str) or len(value) != 64 or
            any(char not in "0123456789abcdef" for char in value)):
        raise PacketError(f"{label}-hash-refused")


def _safe_relative(value: Any, label: str) -> Path:
    if (not isinstance(value, str) or not value or value.startswith("/") or
            "\\" in value or "\x00" in value):
        raise PacketError(f"{label}-path-refused")
    path = Path(value)
    if path.is_absolute() or any(part in {"", ".", ".."} for part in path.parts):
        raise PacketError(f"{label}-path-refused")
    return path


def _regular_identity(path: Path, expected: dict[str, Any], label: str) -> None:
    try:
        info = os.lstat(path)
    except OSError as exc:
        raise PacketError(f"{label}-missing") from exc
    expected_mode = expected["mode"]
    if (stat.S_ISLNK(info.st_mode) or not stat.S_ISREG(info.st_mode) or
            info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != expected_mode or
            info.st_size != expected["size"]):
        raise PacketError(f"{label}-identity-refused")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_CLOEXEC", 0)
    try:
        fd = os.open(path, flags)
    except OSError as exc:
        raise PacketError(f"{label}-open-refused") from exc
    try:
        held = os.fstat(fd)
        if ((held.st_dev, held.st_ino, held.st_size, held.st_uid,
             stat.S_IMODE(held.st_mode)) !=
            (info.st_dev, info.st_ino, expected["size"], os.getuid(), expected_mode)):
            raise PacketError(f"{label}-replaced")
        digest = hashlib.sha256()
        total = 0
        while True:
            chunk = os.read(fd, min(65536, MAX_COMPONENT_BYTES + 1 - total))
            if not chunk:
                break
            total += len(chunk)
            if total > MAX_COMPONENT_BYTES:
                raise PacketError(f"{label}-size-refused")
            digest.update(chunk)
        after = os.fstat(fd)
    finally:
        os.close(fd)
    current = os.lstat(path)
    if (total != expected["size"] or digest.hexdigest() != expected["sha256"] or
            (after.st_dev, after.st_ino, after.st_size) !=
            (info.st_dev, info.st_ino, info.st_size) or
            (current.st_dev, current.st_ino, current.st_size) !=
            (info.st_dev, info.st_ino, info.st_size)):
        raise PacketError(f"{label}-digest-refused")


def _sealed_component_identity(expected: dict[str, Any], label: str) -> None:
    """Authenticate the fixed read-only mount for one sealed component.

    The destination is derived from the manifest label, never from caller
    input.  In sealed mode this is the only component source path and the
    public project tree is intentionally unavailable.
    """
    if (not label.isascii() or not label.startswith("project-") or
            "/" in label or label in {".", ".."}):
        raise PacketError(f"{label}-sealed-label-refused")
    path = Path(f"{SEALED_COMPONENT_ROOT}/{label}")
    try:
        info = os.lstat(path)
    except OSError as exc:
        raise PacketError(f"{label}-sealed-missing") from exc
    if (stat.S_ISLNK(info.st_mode) or not stat.S_ISREG(info.st_mode) or
            info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != expected["mode"] or
            info.st_size != expected["size"]):
        raise PacketError(f"{label}-sealed-identity-refused")
    try:
        with path.open("rb") as stream:
            raw = stream.read(expected["size"] + 1)
    except OSError as exc:
        raise PacketError(f"{label}-sealed-read-refused") from exc
    if len(raw) != expected["size"] or hashlib.sha256(raw).hexdigest() != expected["sha256"]:
        raise PacketError(f"{label}-sealed-digest-refused")
    try:
        descriptor = os.open(path, os.O_WRONLY | os.O_APPEND | os.O_CLOEXEC)
    except OSError:
        return
    os.close(descriptor)
    raise PacketError(f"{label}-sealed-write-refused")


def _validate_entry(entry: Any, label: str, *, local: bool) -> None:
    if not isinstance(entry, dict):
        raise PacketError(f"{label}-entry-refused")
    expected = {"mode", "size", "sha256", "kind"} | ({"path"} if local else {"source_label"})
    if set(entry) != expected:
        raise PacketError(f"{label}-fields-refused")
    if entry["kind"] != ("project-source" if local else "private-runtime-input"):
        raise PacketError(f"{label}-kind-refused")
    if not isinstance(entry["mode"], int) or isinstance(entry["mode"], bool) or not 0 <= entry["mode"] <= 0o777:
        raise PacketError(f"{label}-mode-refused")
    if not isinstance(entry["size"], int) or isinstance(entry["size"], bool) or not 1 <= entry["size"] <= 128 * 1024 * 1024:
        raise PacketError(f"{label}-size-refused")
    _hex(entry["sha256"], label)
    if local:
        _safe_relative(entry["path"], label)
    elif (not isinstance(entry["source_label"], str) or
          not entry["source_label"].startswith("private-") or
          not entry["source_label"].isascii() or
          len(entry["source_label"]) > 96):
        raise PacketError(f"{label}-source-label-refused")


def validate_manifest() -> tuple[dict[str, Any], str]:
    value, raw = _read_manifest()
    fields = {"schema", "mode", "contract", "role", "repetition", "runtime",
              "launch", "production_integration", "retry_performed", "artifact",
              "target", "lifecycle", "overlay", "publication", "components",
              "inputs"}
    if set(value) != fields:
        raise PacketError("manifest-fields-refused")
    if (value["schema"], value["mode"], value["contract"], value["role"],
            value["repetition"], value["runtime"], value["launch"],
            value["production_integration"], value["retry_performed"]) != (
                SCHEMA, MODE, CONTRACT, ROLE, 1, RUNTIME,
                "closed-until-independent-review", False, False):
        raise PacketError("manifest-contract-refused")
    artifact = value["artifact"]
    if not isinstance(artifact, dict) or set(artifact) != {"id", "contract_sha256", "dll_sha256", "dll_size", "dll_mode", "zip_sha256", "zip_size", "zip_mode"} or artifact != {
        "id": ARTIFACT_ID, "contract_sha256": ARTIFACT_CONTRACT_SHA256,
        "dll_sha256": ARTIFACT_DLL_SHA256, "dll_size": ARTIFACT_DLL_SIZE,
        "dll_mode": ARTIFACT_DLL_MODE, "zip_sha256": ARTIFACT_ZIP_SHA256,
        "zip_size": ARTIFACT_ZIP_SIZE, "zip_mode": ARTIFACT_ZIP_MODE}:
        raise PacketError("manifest-artifact-refused")
    target = value["target"]
    if (not isinstance(target, dict) or set(target) != {"address_library_id", "rva", "size", "adjacent_id", "adjacent_rva", "disk_sha256"} or
            target != {"address_library_id": 13348, "rva": 0x1A0450, "size": 349, "adjacent_id": 13349, "adjacent_rva": 0x1A05C0, "disk_sha256": "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e"}):
        raise PacketError("manifest-target-refused")
    lifecycle = value["lifecycle"]
    expected_lifecycle = {
        "cgroup_bootstrap": "scripts/observer-cgroup-scope.sh",
        "cgroup_validator": "scripts/observer-cgroup-scope.py",
        "process_lifecycle": "scripts/observer-process-lifecycle.sh",
        "prefix_scanner": "scripts/observer-prefix-process-scan.py",
        "ownership": "held-cgroup-plus-exact-prefix-pidfd",
        "cleanup": "bounded-cgroup-and-prefix-zero-survivor-proof",
        "systemd_mode": "future-reviewed-user-service-only",
    }
    if lifecycle != expected_lifecycle:
        raise PacketError("manifest-lifecycle-refused")
    overlay = value["overlay"]
    if overlay != {
        "binding": "descriptor-rooted-private-overlay",
        "loader_location": "overlay-root/skse64_loader.exe",
        "game_location": "overlay-root/SkyrimSE.exe",
        "plugin_location": "overlay-root/Data/SKSE/Plugins/GrassOracle.dll",
        "address_library_location": "overlay-root/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin",
        "activation": "none",
        "source_tree_mutation": False,
        "environment": "env-i-exact-allowlist-with-bounded-xdg",
    }:
        raise PacketError("manifest-overlay-refused")
    if value["publication"] != {
        "raw_log": "descriptor-rooted-private-capture/GrassOracle.raw.log",
        "terminal_first": True,
        "terminal": "LoadedCodeTerminal.json",
        "envelope": "LoadedCodeEnvelope.json",
        "lifecycle": "LoadedCodeLifecycle.json",
        "native_fake_separation": True,
        "retry_performed": False,
    }:
        raise PacketError("manifest-publication-refused")
    components = value["components"]
    if not isinstance(components, dict) or len(components) < 14:
        raise PacketError("manifest-components-refused")
    component_fds = _component_fd_map()
    descriptor_mode = bool(os.environ.get("F284B_COMPONENT_FDS", ""))
    for label, entry in components.items():
        if not isinstance(label, str) or not label.isascii() or not label.startswith("project-"):
            raise PacketError("manifest-component-label-refused")
        _validate_entry(entry, label, local=True)
        if SEALED_COMPONENT_MODE:
            if os.environ.get("F284B_SEALED_COMPONENT_ROOT") != SEALED_COMPONENT_ROOT:
                raise PacketError("sealed-component-root-refused")
            _sealed_component_identity(entry, label)
        elif descriptor_mode:
            if label not in component_fds:
                raise PacketError(f"{label}-descriptor-refused")
            _sealed_descriptor_identity(component_fds[label], entry, label)
        else:
            relative = _safe_relative(entry["path"], label)
            _regular_identity(ROOT / relative, entry, label)
    if descriptor_mode and set(component_fds) != set(components):
        raise PacketError("component-descriptor-set-refused")
    inputs = value["inputs"]
    if not isinstance(inputs, dict) or set(inputs) != set(INPUT_IDENTITIES):
        raise PacketError("manifest-inputs-refused")
    for label, entry in inputs.items():
        if not isinstance(label, str) or not label.isascii() or not label.startswith("input-"):
            raise PacketError("manifest-input-label-refused")
        _validate_entry(entry, label, local=False)
        mode, size, digest = INPUT_IDENTITIES[label]
        if (entry["mode"], entry["size"], entry["sha256"]) != (mode, size, digest):
            raise PacketError(f"{label}-identity-refused")
    return value, hashlib.sha256(raw).hexdigest()


def _packet(command: str) -> dict[str, Any]:
    manifest, digest = validate_manifest()
    return {
        "schema": SCHEMA,
        "mode": MODE,
        "role": ROLE,
        "repetition": 1,
        "runtime": RUNTIME,
        # Keep the v8 preflight field stable for existing consumers.  The
        # stronger F-284B packet boundary is explicit alongside it.
        "launch": "disabled-until-cgroup-prefix-boundary",
        "launch_boundary": manifest["launch"],
        "real_launch_enabled": False,
        "roots_created": False,
        "runtime_launched": False,
        "production_integration": False,
        "retry_performed": False,
        "manifest_sha256": digest,
        "manifest_component_count": len(manifest["components"]),
        "manifest_input_count": len(manifest["inputs"]),
        # The runner digest is an external manifest fact.  Consumers use it
        # to authenticate the service-side held runner; it is intentionally
        # not embedded by the runner itself (which would create a recursive
        # self-hash).
        "runner_sha256": manifest["components"]["project-shell-runner"]["sha256"],
        "runner_size": manifest["components"]["project-shell-runner"]["size"],
        "artifact_id": ARTIFACT_ID,
        "artifact_contract_sha256": ARTIFACT_CONTRACT_SHA256,
        "target_rva": 0x1A0450,
        "target_size": 349,
        "expected_disk_sha256": "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e",
        "image_sha256": "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9",
        "address_library_sha256": "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452",
        "address_library_size": 795129,
        "ownership_boundary": "observer-cgroup-plus-exact-prefix-pidfd",
        "command": command,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    actions = parser.add_mutually_exclusive_group(required=True)
    actions.add_argument("--preflight", action="store_true")
    actions.add_argument("--print-command", action="store_true")
    args = parser.parse_args(argv)
    command = "admission-only" if args.preflight else "future-reviewed-cgroup-prefix-launch"
    try:
        result = _packet(command)
    except (OSError, PacketError) as exc:
        raise SystemExit(str(exc)) from exc
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
