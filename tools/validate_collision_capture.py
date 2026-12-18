#!/usr/bin/env python3
"""Validate one already-published collision capture through held descriptors.

The runner invokes this source through its authenticated in-memory loader after
the capture publisher has completed.  The collision log is read only from the
held capture directory descriptor; no pathname is reopened for semantic
validation.  The summarizer source is independently bounded, no-follow,
identity-checked, hash-pinned, and compiled from bytes.
"""

from __future__ import annotations

import hashlib
import json
import os
import pathlib
import re
import stat
import types


MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_LOG_BYTES = 8 * 1024 * 1024
MAX_MANIFEST_BYTES = 16 * 1024
SUMMARIZER_SHA256 = "da54de106b29845408f08d998b71d18cb3d1d1bdeef92f80a5283e7fe7113bff"
LEGACY_CAPTURE_SCHEMA = 22
CAPTURE_SCHEMA = 23
M00_CAPTURE_SCHEMA = 24
BRANCH_TRIAD_CAPTURE_SCHEMA = 25
CAPTURE_LOG_NAME = "GrassOracle.log"
CAPTURE_ARTIFACT_NAMES = ("GrassOracle.log", "Skyrim.ini", "SkyrimPrefs.ini")
EXPECTED_PLUGIN_SHA256 = "400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766"
EXPECTED_SCHEMA25_PLUGIN_SHA256 = "d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be"
EXPECTED_ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
EXPECTED_IDENTITY_LINES = (
    f"{EXPECTED_PLUGIN_SHA256}  GrassOracle.dll.source\n",
    f"{EXPECTED_PLUGIN_SHA256}  GrassOracle.dll.overlay\n",
    f"{EXPECTED_ADDRESS_LIBRARY_SHA256}  versionlib-1-6-1170-0.bin.source-overlay\n",
)
CAPSULE_PINE04_FIXTURE = "meshes/landscape/trees/treepineforest04.nif"
CONTROLLED_TRACE_FIXTURE = "meshes/landscape/trees/treepineforest05.nif"
CONTROLLED_TRACE_OWNER_WORLD_ROTATION_BITS = [
    0x3DCCF3BF, 0xBF7EB702, 0x00000000,
    0x3F7EB702, 0x3DCCF3BF, 0x00000000,
    0x00000000, 0x00000000, 0x3F800000,
]
CONTROLLED_M00_OWNER_WORLD_ROTATION_BITS = [
    0x3E860DCA, 0x3F1197EE, 0xBF479D4D,
    0xBE8F3FF6, 0xBF3A7F5D, 0xBF2013A2,
    0xBF6C75B9, 0x3EC385A4, 0xBD0183C6,
]
SET_ROTATION_HELPER_RVA = 11049840
SET_ROTATION_HELPER_CALL_RVA = 12477950
CAPTURE_FLAGS = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
SOURCE_FLAGS = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
WINDOW_PATTERNS = (
    re.compile(rb"Private motion SetRotation \+0x[0-9A-F]{3}: [0-9A-F]{32}"),
    re.compile(rb"Private motion SetRotation target \+0x[0-9A-F]{3}: [0-9A-F]{32}"),
    re.compile(rb"Private motion SetRotation quaternion helper \+0x[0-9A-F]{3}: [0-9A-F]{32}"),
)
CONSTANT_PATTERN = re.compile(
    rb"Private motion SetRotation constant 0x(?:0193B300|0193AF40|0193B310): [0-9A-F]{32}"
)
# Experiment-only captures must contain no ABI-observer evidence.  Keep the
# complete normalized field set here rather than checking only the top-level
# presence bit: a malformed or partial observer record is not static evidence.
ABI_OBSERVER_FIELDS = (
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


class CaptureValidationError(ValueError):
    """A bounded semantic or descriptor validation refusal."""


def _require_abi_observer_absent(normalized: dict[str, object]) -> None:
    """Refuse every non-empty normalized ABI-observer field."""

    for name in ABI_OBSERVER_FIELDS:
        value = normalized.get(name)
        if isinstance(value, list):
            present = any(value)
        else:
            present = value is True or value not in (False, 0, "", None)
        if present:
            raise CaptureValidationError("native-log-abi-observer-refused")


def _read_exact(fd: int, size: int, label: str) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        try:
            chunk = os.read(fd, min(1024 * 1024, remaining))
        except OSError as error:
            raise CaptureValidationError(f"{label}-read-refused") from error
        if not chunk:
            raise CaptureValidationError(f"{label}-truncated")
        chunks.append(chunk)
        remaining -= len(chunk)
    try:
        if os.read(fd, 1):
            raise CaptureValidationError(f"{label}-grown")
    except OSError as error:
        raise CaptureValidationError(f"{label}-read-refused") from error
    return b"".join(chunks)


def _check_directory(fd: int, device: int, inode: int) -> os.stat_result:
    info = os.fstat(fd)
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
        or info.st_dev != device
        or info.st_ino != inode
    ):
        raise CaptureValidationError("capture-root-identity-refused")
    return info


def _owner_regular(info: os.stat_result) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) != 0o600
    ):
        raise CaptureValidationError("capture-log-identity-refused")


def _read_held_artifact(
    capture_fd: int,
    device: int,
    inode: int,
    name: str,
    maximum: int,
    label: str,
) -> bytes:
    _check_directory(capture_fd, device, inode)
    try:
        log_fd = os.open(name, CAPTURE_FLAGS, dir_fd=capture_fd)
    except OSError as error:
        raise CaptureValidationError(f"{label}-open-refused") from error
    try:
        before = os.fstat(log_fd)
        _owner_regular(before)
        if before.st_size <= 0 or before.st_size > maximum:
            raise CaptureValidationError(f"{label}-size-refused")
        payload = _read_exact(log_fd, before.st_size, label)
        after = os.fstat(log_fd)
        if (
            after.st_dev != before.st_dev
            or after.st_ino != before.st_ino
            or after.st_size != before.st_size
            or stat.S_IMODE(after.st_mode) != stat.S_IMODE(before.st_mode)
        ):
            raise CaptureValidationError(f"{label}-identity-refused")
    except OSError as error:
        raise CaptureValidationError(f"{label}-read-refused") from error
    finally:
        os.close(log_fd)
    try:
        entry = os.stat(name, dir_fd=capture_fd, follow_symlinks=False)
    except OSError as error:
        raise CaptureValidationError(f"{label}-entry-refused") from error
    _owner_regular(entry)
    if (entry.st_dev, entry.st_ino, entry.st_size) != (
        before.st_dev,
        before.st_ino,
        len(payload),
    ):
        raise CaptureValidationError(f"{label}-entry-refused")
    _check_directory(capture_fd, device, inode)
    return payload


def _read_held_log(capture_fd: int, device: int, inode: int) -> bytes:
    return _read_held_artifact(
        capture_fd, device, inode, CAPTURE_LOG_NAME, MAX_LOG_BYTES, "capture-log"
    )


def _validate_manifest_and_artifacts(
    capture_fd: int, device: int, inode: int,
    expected_plugin_hash: str = EXPECTED_PLUGIN_SHA256,
) -> bytes:
    manifest = _read_held_artifact(
        capture_fd, device, inode, "SHA256SUMS", MAX_MANIFEST_BYTES, "capture-manifest"
    )
    artifacts = {
        name: _read_held_artifact(capture_fd, device, inode, name, MAX_LOG_BYTES, "capture-file")
        for name in CAPTURE_ARTIFACT_NAMES
    }
    manifest_after = _read_held_artifact(
        capture_fd, device, inode, "SHA256SUMS", MAX_MANIFEST_BYTES, "capture-manifest"
    )
    if manifest_after != manifest:
        raise CaptureValidationError("capture-manifest-mutated")
    if expected_plugin_hash not in (
        EXPECTED_PLUGIN_SHA256, EXPECTED_SCHEMA25_PLUGIN_SHA256
    ):
        raise CaptureValidationError("capture-plugin-identity-refused")
    expected = b"".join(
        f"{hashlib.sha256(artifacts[name]).hexdigest()}  {name}\n".encode("ascii")
        for name in CAPTURE_ARTIFACT_NAMES
    ) + (
        f"{expected_plugin_hash}  GrassOracle.dll.source\n"
        f"{expected_plugin_hash}  GrassOracle.dll.overlay\n"
        f"{EXPECTED_ADDRESS_LIBRARY_SHA256}  versionlib-1-6-1170-0.bin.source-overlay\n"
    ).encode("ascii")
    if manifest != expected:
        raise CaptureValidationError("capture-manifest-mismatch")
    return artifacts[CAPTURE_LOG_NAME]


def _read_authenticated_source(
    path: pathlib.Path, expected_hash: str = SUMMARIZER_SHA256
) -> bytes:
    if not path.is_absolute() or os.path.realpath(path) != str(path):
        raise CaptureValidationError("summarizer-path-refused")
    try:
        path_before = os.lstat(path)
    except OSError as error:
        raise CaptureValidationError("summarizer-path-refused") from error
    if (
        stat.S_ISLNK(path_before.st_mode)
        or not stat.S_ISREG(path_before.st_mode)
        or path_before.st_uid != os.getuid()
        or stat.S_IMODE(path_before.st_mode) & 0o022
        or path_before.st_size <= 0
        or path_before.st_size > MAX_SOURCE_BYTES
    ):
        raise CaptureValidationError("summarizer-identity-refused")
    try:
        source_fd = os.open(path, SOURCE_FLAGS)
    except OSError as error:
        raise CaptureValidationError("summarizer-open-refused") from error
    try:
        before = os.fstat(source_fd)
        if (
            before.st_dev,
            before.st_ino,
            before.st_mode,
            before.st_size,
        ) != (
            path_before.st_dev,
            path_before.st_ino,
            path_before.st_mode,
            path_before.st_size,
        ):
            raise CaptureValidationError("summarizer-identity-refused")
        payload = _read_exact(source_fd, before.st_size, "summarizer")
        after = os.fstat(source_fd)
        path_after = os.lstat(path)
        if (
            (after.st_dev, after.st_ino, after.st_mode, after.st_size)
            != (before.st_dev, before.st_ino, before.st_mode, before.st_size)
            or stat.S_ISLNK(path_after.st_mode)
            or (path_after.st_dev, path_after.st_ino, path_after.st_mode, path_after.st_size)
            != (before.st_dev, before.st_ino, before.st_mode, before.st_size)
        ):
            raise CaptureValidationError("summarizer-identity-refused")
    except OSError as error:
        raise CaptureValidationError("summarizer-read-refused") from error
    finally:
        os.close(source_fd)
    if hashlib.sha256(payload).hexdigest() != expected_hash:
        raise CaptureValidationError("summarizer-hash-refused")
    return payload


def _load_summarizer() -> types.ModuleType:
    source_path = pathlib.Path(__file__).resolve().with_name("summarize_collision_capture_schema24.py")
    source = _read_authenticated_source(source_path)
    namespace: dict[str, object] = {
        "__name__": "summarize_collision_capture_schema24",
        "__file__": str(source_path),
    }
    try:
        code = compile(source, str(source_path), "exec")
        exec(code, namespace)
    except (SyntaxError, TypeError, ValueError) as error:
        raise CaptureValidationError("summarizer-compile-refused") from error
    module = types.ModuleType("summarize_collision_capture_schema24")
    module.__dict__.update(namespace)
    return module


def _load_branch_triad_summarizer() -> types.ModuleType:
    """Load the separately versioned schema-25 reader from authenticated bytes."""

    source_path = pathlib.Path(__file__).resolve().with_name(
        "summarize_collision_capture_schema25.py"
    )
    expected = "6f9bcf573187b8a4307be296bf9e652f96c0b5472741fd2a43df5a62c7c9d9ff"
    source = _read_authenticated_source(source_path, expected)
    if hashlib.sha256(source).hexdigest() != expected:
        raise CaptureValidationError("schema25-summarizer-hash-refused")
    namespace: dict[str, object] = {
        "__name__": "summarize_collision_capture_schema25",
        "__file__": str(source_path),
    }
    try:
        code = compile(source, str(source_path), "exec")
        exec(code, namespace)
    except (SyntaxError, TypeError, ValueError) as error:
        raise CaptureValidationError("schema25-summarizer-compile-refused") from error
    module = types.ModuleType("summarize_collision_capture_schema25")
    module.__dict__.update(namespace)
    return module


def validate_capture(
    capture_fd: int,
    capture_device: int,
    capture_inode: int,
    model_path: str,
    capture_motion_window: bool,
    capture_motion_experiment: bool,
    capture_controlled_trace: bool = False,
    capture_controlled_m00: bool = False,
    capture_controlled_branch: str | None = None,
    capture_controlled_role: str | None = None,
) -> dict[str, object]:
    # Schema 25 has a distinct reader and contract.  Keep this dispatch ahead
    # of the historical normalizer so a schema-25 record can never be
    # reinterpreted as schema-23 trace or schema-24 m00 evidence.
    if capture_controlled_branch == "none":
        capture_controlled_branch = None
    if capture_controlled_role == "none":
        capture_controlled_role = None
    if capture_controlled_branch is None and capture_controlled_role is not None:
        raise CaptureValidationError("schema25-role-unbound-refused")
    expected_plugin_hash = (
        EXPECTED_SCHEMA25_PLUGIN_SHA256
        if capture_controlled_branch is not None
        else EXPECTED_PLUGIN_SHA256
    )
    payload = _validate_manifest_and_artifacts(
        capture_fd, capture_device, capture_inode, expected_plugin_hash
    )
    if capture_controlled_branch is not None:
        if capture_controlled_trace or capture_controlled_m00:
            raise CaptureValidationError("multiple-controlled-rotation-modes-refused")
        schema25 = _load_branch_triad_summarizer()
        try:
            record25 = schema25.read_record_bytes(payload, "held-capture-log")
            if model_path != schema25.FIXTURE:
                raise CaptureValidationError("schema25-fixture-refused")
            expected_role = capture_controlled_role
            if expected_role is None:
                record_role = record25.get("role")
                expected_role = record_role if isinstance(record_role, str) else ""
            if capture_controlled_branch == "control":
                schema25.validate_control_record(
                    record25, expected_role, require_native_envelope=True
                )
            elif capture_controlled_branch in schema25.BRANCHES:
                schema25.validate_role_record(
                    record25, expected_role,
                    capture_controlled_branch, require_native_body=True,
                    require_native_envelope=True,
                )
            else:
                raise CaptureValidationError("schema25-branch-refused")
        except (KeyError, TypeError, ValueError, AttributeError) as error:
            if isinstance(error, CaptureValidationError):
                raise
            raise CaptureValidationError("schema25-native-log-refused") from error
        return {
            "status": "ready",
            "schema": BRANCH_TRIAD_CAPTURE_SCHEMA,
            "model_path": model_path,
            "experiment": capture_controlled_branch != "control",
            "controlled_branch": capture_controlled_branch,
            "controlled_role": expected_role,
            "motion_window": bool(capture_motion_window),
        }
    summarizer = _load_summarizer()
    try:
        record = summarizer.read_record_bytes(payload, "held-capture-log")
        normalized = summarizer.normalized_fields(record)
        summarizer._validate_ready_record(normalized)
    except (KeyError, TypeError, ValueError, AttributeError) as error:
        raise CaptureValidationError("native-log-semantic-refused") from error
    if record.get("status") != "ready":
        raise CaptureValidationError("native-log-status-refused")
    if record.get("model_path") != model_path:
        raise CaptureValidationError("native-log-model-refused")
    if capture_controlled_trace and model_path != CONTROLLED_TRACE_FIXTURE:
        raise CaptureValidationError("controlled-trace-fixture-refused")
    if capture_controlled_trace and capture_controlled_m00:
        raise CaptureValidationError("multiple-controlled-rotation-modes-refused")
    if capture_controlled_m00 and model_path != CONTROLLED_TRACE_FIXTURE:
        raise CaptureValidationError("controlled-m00-fixture-refused")
    _require_abi_observer_absent(normalized)
    required = (
        "native_root_shape_vtable_match",
        "collision_owner_transforms_present",
        "native_rigid_motion_transform_present",
        "native_rigid_motion_quaternions_present",
        "native_capsule_fields_present",
        "native_capsule_aabbs_present",
        "native_capsule_distinguishing_aabb_present",
        "native_capsule_rays_present",
    )
    if normalized["native_root_shape_vtable_match"] != "hkpCapsuleShape" or not all(
        normalized[name] for name in required[1:]
    ):
        raise CaptureValidationError("native-log-fixture-refused")
    if model_path == CAPSULE_PINE04_FIXTURE or capture_controlled_trace or capture_controlled_m00:
        if (
            not normalized["native_rigid_motion_set_rotation_target_present"]
            or not normalized["native_rigid_motion_set_rotation_slot_rva"]
            or not normalized["native_rigid_motion_set_rotation_resolved_rva"]
            or not normalized["native_rigid_motion_set_rotation_quaternion_helper_present"]
            or normalized["native_rigid_motion_set_rotation_quaternion_helper_rva"]
            != SET_ROTATION_HELPER_RVA
            or normalized["native_rigid_motion_set_rotation_quaternion_helper_call_rva"]
            != SET_ROTATION_HELPER_CALL_RVA
            or not 1 <= normalized["native_rigid_motion_set_rotation_quaternion_helper_closure_count"] <= 8
        ):
            raise CaptureValidationError("native-log-set-rotation-target-refused")
    if capture_motion_experiment:
        if (
            not normalized["native_rigid_motion_set_rotation_experiment_present"]
            or normalized["native_rigid_motion_set_rotation_experiment_observation_kind"]
            != "verified-set-rotation-output"
            or normalized["native_rigid_motion_set_rotation_experiment_sample_count"] != 13
            or not normalized["native_rigid_motion_set_rotation_range_nonalias_present"]
            or not normalized["native_rigid_motion_set_rotation_constant_operands_present"]
            or not normalized["native_rigid_motion_set_rotation_mxcsr_present"]
        ):
            raise CaptureValidationError("native-log-experiment-refused")
        if len(CONSTANT_PATTERN.findall(payload)) != 3:
            raise CaptureValidationError("native-log-constant-refused")
    if capture_controlled_trace:
        if record.get("schema") != CAPTURE_SCHEMA:
            raise CaptureValidationError("controlled-trace-schema-refused")
        if (
            not normalized["native_rigid_motion_set_rotation_trace_discriminator_present"]
            or normalized[
                "native_rigid_motion_set_rotation_trace_discriminator_observation_kind"
            ] != "verified-trace-positive-owner-rotation"
            or normalized["collision_owner_world_rotation_bits"]
            != CONTROLLED_TRACE_OWNER_WORLD_ROTATION_BITS
        ):
            raise CaptureValidationError("controlled-trace-evidence-refused")
    if capture_controlled_m00:
        if record.get("schema") != M00_CAPTURE_SCHEMA:
            raise CaptureValidationError("controlled-m00-schema-refused")
        if (
            not normalized["native_rigid_motion_set_rotation_m00_discriminator_present"]
            or normalized[
                "native_rigid_motion_set_rotation_m00_discriminator_observation_kind"
            ] != "verified-largest-diagonal-m00-owner-rotation"
            or normalized["collision_owner_world_rotation_bits"]
            != CONTROLLED_M00_OWNER_WORLD_ROTATION_BITS
            or normalized["native_rigid_motion_set_rotation_trace_discriminator_present"]
        ):
            raise CaptureValidationError("controlled-m00-evidence-refused")
    if capture_motion_window and any(len(pattern.findall(payload)) != 16 for pattern in WINDOW_PATTERNS):
        raise CaptureValidationError("native-log-motion-window-refused")
    return {
        "status": "ready",
        "schema": record.get("schema"),
        "model_path": model_path,
        "experiment": bool(capture_motion_experiment),
        "controlled_trace": bool(capture_controlled_trace),
        "motion_window": bool(capture_motion_window),
    }


def main() -> int:
    import argparse

    parser = argparse.ArgumentParser()
    parser.add_argument("capture_fd", type=int)
    parser.add_argument("capture_device", type=int)
    parser.add_argument("capture_inode", type=int)
    parser.add_argument("model_path")
    parser.add_argument("capture_motion_window", choices=("0", "1"))
    parser.add_argument("capture_motion_experiment", choices=("0", "1"))
    parser.add_argument("capture_controlled_trace", choices=("0", "1"), nargs="?", default="0")
    parser.add_argument("capture_controlled_m00", choices=("0", "1"), nargs="?", default="0")
    parser.add_argument("capture_controlled_branch", choices=("m00", "m11", "m22", "control", "none"), nargs="?", default=None)
    parser.add_argument("capture_controlled_role", nargs="?", default=None)
    args = parser.parse_args()
    try:
        validate_capture(
            args.capture_fd,
            args.capture_device,
            args.capture_inode,
            args.model_path,
            args.capture_motion_window == "1",
            args.capture_motion_experiment == "1",
            args.capture_controlled_trace == "1",
            args.capture_controlled_m00 == "1",
            args.capture_controlled_branch,
            args.capture_controlled_role,
        )
    except (CaptureValidationError, OSError, ValueError, TypeError, KeyError):
        print("collision capture validation refused: bounded-held-log-failure", file=os.sys.stderr)
        return 125
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
