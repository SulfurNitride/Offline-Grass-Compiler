#!/usr/bin/env python3
"""Validate the four-run schema-22 SetRotation evidence set.

The validator accepts three pine04 experiment captures and one pine05 absence
control.  All capture inputs are opened through held directory descriptors;
the result contains only bounded identities and digests, never private paths
or native payloads.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
import pathlib
import re
import stat
import types
from dataclasses import dataclass


ROOT = pathlib.Path(__file__).resolve().parents[1]
MAX_ARTIFACT_BYTES = 8 * 1024 * 1024
MAX_MANIFEST_BYTES = 16 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_RESULT_BYTES = 4096
ARTIFACT_NAMES = ("GrassOracle.log", "Skyrim.ini", "SkyrimPrefs.ini")
IDENTITY_ONLY_NAMES = (
    "GrassOracle.dll.source",
    "GrassOracle.dll.overlay",
    "versionlib-1-6-1170-0.bin.source-overlay",
)
MANIFEST_NAMES = ARTIFACT_NAMES + IDENTITY_ONLY_NAMES
SAFE_NAME = re.compile(r"^[A-Za-z0-9._-]+$")
# Frozen schema-22 evidence remains bound to the historical plugin.  The
# schema-23 controlled trace uses the current runner validator instead.
EXPECTED_PLUGIN_SHA256 = "f2aed6201be7ea15c12984f96b0e4871c9040efb1138b554e2bda15e27dac47b"
EXPECTED_ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"

# These hashes authenticate the source modules before their code is compiled
# from memory.  They must be updated together with the reviewed source change.
SUMMARIZER_SHA256 = "00ffd88d19f1c0e9d774431c2660b394c2e24715bbe320b939d3842acc139c4a"
SETUP_WRITER_SHA256 = "86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39"
OUTCOME_WRITER_SHA256 = "4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b"


class EvidenceError(ValueError):
    """A bounded evidence-set input failed closed."""


@dataclass(frozen=True)
class HeldRoot:
    fd: int
    device: int
    inode: int


@dataclass(frozen=True)
class Artifact:
    payload: bytes
    device: int
    inode: int
    size: int
    mode: int


def _read_fd(fd: int, size: int, label: str) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, min(1024 * 1024, remaining))
        if not chunk:
            raise EvidenceError(f"{label} became short")
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise EvidenceError(f"{label} grew during readback")
    return b"".join(chunks)


def _owner_regular(info: os.stat_result, label: str, *, exact_mode: int | None = None) -> None:
    if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid():
        raise EvidenceError(f"{label} is not an owner regular file")
    if stat.S_IMODE(info.st_mode) & 0o022:
        raise EvidenceError(f"{label} is group/world writable")
    if exact_mode is not None and stat.S_IMODE(info.st_mode) != exact_mode:
        raise EvidenceError(f"{label} mode is not canonical")


def _check_root(root_fd: int, device: int, inode: int, label: str) -> os.stat_result:
    info = os.fstat(root_fd)
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
        or info.st_dev != device
        or info.st_ino != inode
    ):
        raise EvidenceError(f"{label} directory identity changed")
    return info


def _open_root(value: str, role: str) -> HeldRoot:
    if not value or "\x00" in value:
        raise EvidenceError(f"{role} root is malformed")
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        fd = os.open(value, flags)
    except OSError as error:
        raise EvidenceError(f"{role} root cannot be opened safely") from error
    try:
        info = os.fstat(fd)
        if (
            not stat.S_ISDIR(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) & 0o022
        ):
            raise EvidenceError(f"{role} root is not an owner directory")
        try:
            entry = os.stat(value, follow_symlinks=False)
        except OSError as error:
            raise EvidenceError(f"{role} root identity cannot be revalidated") from error
        if entry.st_dev != info.st_dev or entry.st_ino != info.st_ino:
            raise EvidenceError(f"{role} root was replaced during open")
        return HeldRoot(fd, info.st_dev, info.st_ino)
    except Exception:
        os.close(fd)
        raise


def _read_artifact(root: HeldRoot, name: str, maximum: int, role: str, *, exact_mode: int | None = None) -> Artifact:
    if not SAFE_NAME.fullmatch(name) or name in {".", ".."}:
        raise EvidenceError(f"{role} artifact name is unsafe")
    _check_root(root.fd, root.device, root.inode, role)
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        fd = os.open(name, flags, dir_fd=root.fd)
    except OSError as error:
        raise EvidenceError(f"{role} artifact cannot be opened safely") from error
    try:
        before = os.fstat(fd)
        _owner_regular(before, f"{role} {name}", exact_mode=exact_mode)
        if before.st_size < 0 or before.st_size > maximum:
            raise EvidenceError(f"{role} {name} exceeds its bound")
        payload = _read_fd(fd, before.st_size, f"{role} {name}")
        after = os.fstat(fd)
        _owner_regular(after, f"{role} {name}", exact_mode=exact_mode)
        if (
            before.st_dev != after.st_dev
            or before.st_ino != after.st_ino
            or before.st_size != after.st_size
            or stat.S_IMODE(before.st_mode) != stat.S_IMODE(after.st_mode)
        ):
            raise EvidenceError(f"{role} {name} changed during readback")
        identity = (before.st_dev, before.st_ino)
    finally:
        os.close(fd)
    try:
        entry = os.stat(name, dir_fd=root.fd, follow_symlinks=False)
    except OSError as error:
        raise EvidenceError(f"{role} {name} disappeared during readback") from error
    _owner_regular(entry, f"{role} {name}", exact_mode=exact_mode)
    if (entry.st_dev, entry.st_ino, entry.st_size) != (identity[0], identity[1], len(payload)):
        raise EvidenceError(f"{role} {name} entry identity changed")
    _check_root(root.fd, root.device, root.inode, role)
    return Artifact(payload, before.st_dev, before.st_ino, len(payload), stat.S_IMODE(before.st_mode))


def _load_authenticated_module(path: pathlib.Path, expected_sha256: str, name: str) -> types.ModuleType:
    if not path.is_absolute() or not SAFE_NAME.fullmatch(path.name):
        raise EvidenceError(f"authenticated {name} source is not canonical")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        fd = os.open(path, flags)
    except OSError as error:
        raise EvidenceError(f"authenticated {name} source cannot be opened") from error
    try:
        info = os.fstat(fd)
        _owner_regular(info, f"authenticated {name} source")
        if info.st_size > MAX_SOURCE_BYTES:
            raise EvidenceError(f"authenticated {name} source exceeds its bound")
        source = _read_fd(fd, info.st_size, f"authenticated {name} source")
        after = os.fstat(fd)
        if (after.st_dev, after.st_ino, after.st_size) != (info.st_dev, info.st_ino, info.st_size):
            raise EvidenceError(f"authenticated {name} source changed during read")
    finally:
        os.close(fd)
    if hashlib.sha256(source).hexdigest() != expected_sha256:
        raise EvidenceError(f"authenticated {name} source hash mismatch")
    module = types.ModuleType(name)
    module.__file__ = str(path)
    try:
        code = compile(source, str(path), "exec", dont_inherit=True)
        exec(code, module.__dict__)
    except Exception as error:
        raise EvidenceError(f"authenticated {name} source did not compile") from error
    return module


def _json_record(payload: bytes, label: str, validator) -> dict[str, object]:
    try:
        record = json.loads(payload.decode("ascii"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise EvidenceError(f"{label} is not canonical JSON") from error
    try:
        canonical = validator(record)
    except (TypeError, ValueError, KeyError) as error:
        raise EvidenceError(f"{label} failed its schema validator") from error
    if canonical != payload:
        raise EvidenceError(f"{label} is not canonical JSON")
    if not isinstance(record, dict):
        raise EvidenceError(f"{label} is not an object")
    return record


def _validate_setup(artifact: Artifact, role: str, setup_writer) -> None:
    record = _json_record(artifact.payload, f"{role} PrelaunchSetup.json", setup_writer.validate_record)
    if record != {
        "schema": 1,
        "event": "collision-loader-prelaunch-setup",
        "stage": "staging-preconditions",
        "status": "success",
        "child_status": 0,
        "reason": "setup-complete",
    }:
        raise EvidenceError(f"{role} setup is not a full-run success")


def _validate_outcome(artifact: Artifact, role: str, outcome_writer) -> None:
    record = _json_record(artifact.payload, f"{role} NativeRunOutcome.json", outcome_writer.validate_record)
    if record != {
        "schema": 1,
        "event": "collision-loader-native-outcome",
        "stage": "terminal",
        "status": "success",
        "body_status": 0,
        "cleanup_status": 0,
        "retention_status": 0,
        "reason": "complete",
    }:
        raise EvidenceError(f"{role} native outcome is not terminal success")


def _manifest(
    root: HeldRoot,
    role: str,
    *,
    expected_plugin_sha256: str = EXPECTED_PLUGIN_SHA256,
    expected_address_library_sha256: str = EXPECTED_ADDRESS_LIBRARY_SHA256,
) -> tuple[Artifact, Artifact, dict[str, str]]:
    artifact = _read_artifact(root, "SHA256SUMS", MAX_MANIFEST_BYTES, role)
    if not artifact.payload.endswith(b"\n") or b"\r" in artifact.payload:
        raise EvidenceError(f"{role} manifest framing is malformed")
    try:
        text = artifact.payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise EvidenceError(f"{role} manifest is not ASCII") from error
    entries: dict[str, str] = {}
    log: Artifact | None = None
    for line in text.split("\n")[:-1]:
        match = re.fullmatch(r"([0-9a-f]{64})  ([A-Za-z0-9._-]+)", line)
        if match is None:
            raise EvidenceError(f"{role} manifest line is malformed")
        digest, name = match.groups()
        if name in entries or name not in MANIFEST_NAMES:
            raise EvidenceError(f"{role} manifest contains an unknown or duplicate entry")
        entries[name] = digest
    if set(entries) != set(MANIFEST_NAMES):
        raise EvidenceError(f"{role} manifest artifact set is not exact")
    for name in IDENTITY_ONLY_NAMES:
        try:
            os.stat(name, dir_fd=root.fd, follow_symlinks=False)
        except FileNotFoundError:
            continue
        except OSError as error:
            raise EvidenceError(f"{role} identity-only entry cannot be checked") from error
        raise EvidenceError(f"{role} identity-only manifest label has a file")
    for name in ARTIFACT_NAMES:
        current = _read_artifact(root, name, MAX_ARTIFACT_BYTES, role)
        if hashlib.sha256(current.payload).hexdigest() != entries[name]:
            raise EvidenceError(f"{role} manifest hash mismatch")
        if name == "GrassOracle.log":
            log = current
    if entries["GrassOracle.dll.source"] != entries["GrassOracle.dll.overlay"]:
        raise EvidenceError(f"{role} plugin identity labels disagree")
    if entries["GrassOracle.dll.source"] != expected_plugin_sha256:
        raise EvidenceError(f"{role} plugin identity is not the audited build")
    if entries["versionlib-1-6-1170-0.bin.source-overlay"] != expected_address_library_sha256:
        raise EvidenceError(f"{role} Address Library identity is not the audited database")
    if log is None:
        raise EvidenceError(f"{role} manifest omitted the held collision log")
    return artifact, log, entries


def _abi_is_absent(normalized: dict[str, object]) -> bool:
    names = (
        "native_rigid_motion_set_rotation_abi_observer_present",
        "native_rigid_motion_set_rotation_abi_observer_observation_kind",
        "native_rigid_motion_set_rotation_abi_observer_sample_count",
        "native_rigid_motion_set_rotation_abi_observer_entry_accepted_count",
        "native_rigid_motion_set_rotation_abi_observer_post_accepted_count",
        "native_rigid_motion_set_rotation_abi_observer_return_mismatch_count",
        "native_rigid_motion_set_rotation_abi_observer_return_unreadable_count",
        "native_rigid_motion_set_rotation_abi_observer_reentrant_reject_count",
        "native_rigid_motion_set_rotation_abi_observer_thread_reject_count",
        "native_rigid_motion_set_rotation_abi_observer_overflow_reject_count",
        "native_rigid_motion_set_rotation_abi_observer_entry_site_rva",
        "native_rigid_motion_set_rotation_abi_observer_post_site_rva",
        "native_rigid_motion_set_rotation_abi_observer_expected_return_rva",
        "native_rigid_motion_set_rotation_abi_observer_entry_rip_rvas",
        "native_rigid_motion_set_rotation_abi_observer_post_rip_rvas",
        "native_rigid_motion_set_rotation_abi_observer_entry_return_rvas",
        "native_rigid_motion_set_rotation_abi_observer_entry_mxcsr",
        "native_rigid_motion_set_rotation_abi_observer_post_mxcsr",
        "native_rigid_motion_set_rotation_abi_observer_entry_gpr_roles",
        "native_rigid_motion_set_rotation_abi_observer_post_gpr_roles",
        "native_rigid_motion_set_rotation_abi_observer_entry_xmm_bits",
        "native_rigid_motion_set_rotation_abi_observer_post_xmm_bits",
    )
    for name in names:
        value = normalized.get(name)
        if isinstance(value, list):
            if any(value):
                return False
        elif value is True or value not in (False, 0, ""):
            return False
    return True


def _validate_role(
    root: HeldRoot, role: str, summarizer, setup_writer, outcome_writer, *,
    expected_plugin_sha256: str = EXPECTED_PLUGIN_SHA256,
    expected_address_library_sha256: str = EXPECTED_ADDRESS_LIBRARY_SHA256,
) -> tuple[dict[str, object], Artifact, Artifact, dict[str, str]]:
    setup = _read_artifact(root, "PrelaunchSetup.json", 4096, role, exact_mode=0o600)
    outcome = _read_artifact(root, "NativeRunOutcome.json", 1024, role, exact_mode=0o600)
    _validate_setup(setup, role, setup_writer)
    _validate_outcome(outcome, role, outcome_writer)
    manifest, log, entries = _manifest(
        root,
        role,
        expected_plugin_sha256=expected_plugin_sha256,
        expected_address_library_sha256=expected_address_library_sha256,
    )
    try:
        record = summarizer.read_record_bytes(log.payload, f"{role} GrassOracle.log")
    except (TypeError, ValueError, KeyError) as error:
        raise EvidenceError(f"{role} collision log failed bounded validation") from error
    return record, manifest, log, entries


def validate_set(pine04: list[str], pine05: str) -> dict[str, object]:
    if len(pine04) != 3:
        raise EvidenceError("exactly three pine04 experiment roots are required")
    paths = [(f"pine04-{index}", value) for index, value in enumerate(pine04, 1)]
    paths.append(("pine05-control", pine05))
    roots: list[tuple[str, HeldRoot]] = []
    try:
        for role, value in paths:
            roots.append((role, _open_root(value, role)))
        identities = [(root.device, root.inode) for _, root in roots]
        if len(set(identities)) != 4:
            raise EvidenceError("capture roots do not have four distinct identities")
        summarizer = _load_authenticated_module(
            ROOT / "tools" / "summarize_collision_capture.py", SUMMARIZER_SHA256, "collision summarizer"
        )
        setup_writer = _load_authenticated_module(
            ROOT / "tools" / "write_collision_prelaunch_setup.py", SETUP_WRITER_SHA256, "setup writer"
        )
        outcome_writer = _load_authenticated_module(
            ROOT / "tools" / "write_collision_native_outcome.py", OUTCOME_WRITER_SHA256, "outcome writer"
        )
        records: list[dict[str, object]] = []
        role_metadata: list[dict[str, object]] = []
        identity_labels: tuple[str, ...] | None = None
        for role, root in roots:
            record, manifest, log, entries = _validate_role(
                root, role, summarizer, setup_writer, outcome_writer
            )
            labels = tuple(entries[name] for name in IDENTITY_ONLY_NAMES)
            if identity_labels is None:
                identity_labels = labels
            elif labels != identity_labels:
                raise EvidenceError("source identity labels disagree across captures")
            role_metadata.append({
                "role": role,
                "device": root.device,
                "inode": root.inode,
                "manifest_sha256": hashlib.sha256(manifest.payload).hexdigest(),
                "log_sha256": hashlib.sha256(log.payload).hexdigest(),
            })
            records.append(record)
        for record in records[:3]:
            if record.get("model_path") != summarizer.CAPSULE_PINE04_FIXTURE_PATH:
                raise EvidenceError("pine04 role has the wrong fixture")
            normalized = summarizer.normalized_fields(record)
            if (
                normalized["status"] != "ready"
                or not normalized["native_rigid_motion_set_rotation_experiment_present"]
                or not normalized["native_rigid_motion_set_rotation_constant_operands_present"]
                or not normalized["native_rigid_motion_set_rotation_mxcsr_present"]
                or not normalized["native_rigid_motion_set_rotation_range_nonalias_present"]
                or not _abi_is_absent(normalized)
            ):
                raise EvidenceError("pine04 role lacks experiment-only schema-22 evidence")
        control = records[3]
        control_normalized = summarizer.normalized_fields(control)
        if control_normalized["status"] != "ready":
            raise EvidenceError("pine05 control is not a ready record")
        try:
            summarizer.validate_absence_record(control)
        except (TypeError, ValueError, KeyError) as error:
            raise EvidenceError("pine05 control failed absence validation") from error
        if not _abi_is_absent(control_normalized):
            raise EvidenceError("pine05 control contains ABI observer evidence")
        try:
            comparison = summarizer.summarize_set_rotation_records(records[:3])
        except (TypeError, ValueError, KeyError) as error:
            raise EvidenceError("pine04 SetRotation captures do not agree") from error
        result = {
            "schema": 1,
            "event": "collision-loader-set-rotation-evidence-set",
            "capture_schema": 22,
            "pine04_runs": 3,
            "agreement": comparison["agreement"],
            "normalized_summary_sha256": comparison["normalized_summary_sha256"],
            "absence_verified": True,
            "source_identity_sha256": hashlib.sha256(
                json.dumps(
                    {
                        "plugin_source": identity_labels[0],
                        "plugin_overlay": identity_labels[1],
                        "address_library": identity_labels[2],
                    },
                    sort_keys=True,
                    separators=(",", ":"),
                ).encode("ascii")
            ).hexdigest(),
            "roles": role_metadata,
        }
        payload = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        if len(payload) > MAX_RESULT_BYTES:
            raise EvidenceError("evidence-set result exceeds its bound")
        return result
    finally:
        for _, root in roots:
            os.close(root.fd)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pine04", action="append", required=True)
    parser.add_argument("--pine05", required=True)
    return parser


def main() -> int:
    args = build_parser().parse_args()
    try:
        result = validate_set(args.pine04, args.pine05)
    except (EvidenceError, OSError, ValueError) as error:
        print(f"evidence-set validation refused: {error}", file=os.sys.stderr)
        return 2
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
