#!/usr/bin/env python3
"""Authenticate and compare the bounded schema-24 m00 owner-rotation role.

This diagnostic admits only three newly named m00 roles and one stock pine05
control.  It compares the complete, already reviewed candidate family in
memory and emits aggregate lane counts/digests only.  It does not modify
captures and is not a production matrix converter.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import stat
import sys
import types
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
CAPTURE_BASE = ROOT / "captures" / "private"
SCHEMA = 1
EVENT = "controlled-owner-rotation-m00-discriminator"
CAPTURE_SCHEMA = 24
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_RESULT_BYTES = 16 * 1024
MAX_ARTIFACT_BYTES = 8 * 1024 * 1024
SUMMARIZER_SHA256 = "da54de106b29845408f08d998b71d18cb3d1d1bdeef92f80a5283e7fe7113bff"
CANDIDATE_SHA256 = "17f1661ef0a5c9c079603643c1d375d527c92d9e895faf8f3712349b5524a410"
PLUGIN_SHA256 = "400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766"
ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
SETUP_SUCCESS_SHA256 = "6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891"
OUTCOME_SUCCESS_SHA256 = "a8f183e08a8efa5e328f5dbf8cf5e02693fe57152183973a335b0f6449200e8e"
FIXTURE = "meshes/landscape/trees/treepineforest05.nif"
M00_KIND = "verified-largest-diagonal-m00-owner-rotation"
M00_MATRIX = (
    0x3E860DCA, 0x3F1197EE, 0xBF479D4D,
    0xBE8F3FF6, 0xBF3A7F5D, 0xBF2013A2,
    0xBF6C75B9, 0x3EC385A4, 0xBD0183C6,
)
M00_ROOT_NAMES = tuple(
    f"20260826-owner-rotation-m00-rebuild-typed-phase-{index:02d}"
    for index in range(1, 4)
)
CONTROL_ROOT_NAME = "20260826-owner-rotation-m00-rebuild-typed-phase-pine05-control-01"
ROOT_NAME = re.compile(
    r"^20260826-owner-rotation-m00-rebuild-typed-phase-(?:0[1-3]|pine05-control-01)$"
)
IDENTITY_NAMES = (
    "GrassOracle.dll.source",
    "GrassOracle.dll.overlay",
    "versionlib-1-6-1170-0.bin.source-overlay",
)
ARTIFACTS = ("GrassOracle.log", "Skyrim.ini", "SkyrimPrefs.ini")


class M00AdmissionError(ValueError):
    """Malformed, stale, or unauthenticated evidence fails closed."""


def _owner(info: os.stat_result, label: str, *, directory: bool = False,
           exact_mode: int | None = None) -> None:
    if (stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)) is False:
        raise M00AdmissionError(f"{label}-type-refused")
    if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise M00AdmissionError(f"{label}-ownership-refused")
    if exact_mode is not None and stat.S_IMODE(info.st_mode) != exact_mode:
        raise M00AdmissionError(f"{label}-mode-refused")


def _read_exact(fd: int, size: int, label: str) -> bytes:
    parts: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, min(1024 * 1024, remaining))
        if not chunk:
            raise M00AdmissionError(f"{label}-short-read")
        parts.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise M00AdmissionError(f"{label}-grown")
    return b"".join(parts)


def _read_source(path: pathlib.Path, expected: str, label: str) -> bytes:
    if path.parent != ROOT / "tools" or not path.is_absolute() or not re.fullmatch(r"[A-Za-z0-9._-]+", path.name):
        raise M00AdmissionError(f"{label}-path-refused")
    parent_fd = os.open(ROOT / "tools", os.O_RDONLY | os.O_DIRECTORY |
                        os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
    fd = -1
    try:
        parent_before = os.fstat(parent_fd)
        _owner(parent_before, f"{label}-parent", directory=True)
        fd = os.open(path.name, os.O_RDONLY | os.O_CLOEXEC |
                      getattr(os, "O_NOFOLLOW", 0), dir_fd=parent_fd)
        before = os.fstat(fd)
        _owner(before, label)
        if before.st_size <= 0 or before.st_size > MAX_SOURCE_BYTES:
            raise M00AdmissionError(f"{label}-size-refused")
        payload = _read_exact(fd, before.st_size, label)
        after = os.fstat(fd)
        parent_after = os.fstat(parent_fd)
        if ((before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode)) !=
                (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode)) or
                (parent_before.st_dev, parent_before.st_ino, stat.S_IMODE(parent_before.st_mode)) !=
                (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode))):
            raise M00AdmissionError(f"{label}-identity-refused")
    except OSError as error:
        raise M00AdmissionError(f"{label}-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        os.close(parent_fd)
    if hashlib.sha256(payload).hexdigest() != expected:
        raise M00AdmissionError(f"{label}-hash-refused")
    return payload


def _load_module(path: pathlib.Path, expected: str, name: str) -> types.ModuleType:
    payload = _read_source(path, expected, name)
    module = types.ModuleType(name)
    module.__file__ = str(path)
    # Some authenticated tools use decorators (notably ``dataclass``) that
    # resolve their defining module through ``sys.modules`` while compiling.
    # Register the in-memory module only for the duration of execution; the
    # bytes have already passed the held-descriptor/hash boundary above.
    sys.modules[name] = module
    try:
        exec(compile(payload, str(path), "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(name, None)
        raise M00AdmissionError(f"{name}-compile-refused") from error
    return module


def _open_root(value: str, expected_name: str):
    if not isinstance(value, str) or "\x00" in value or not os.path.isabs(value):
        raise M00AdmissionError("capture-root-path-refused")
    path = pathlib.Path(value)
    if path.parent != CAPTURE_BASE or path.name != expected_name or not ROOT_NAME.fullmatch(path.name):
        raise M00AdmissionError("capture-root-name-refused")
    base_fd = os.open(CAPTURE_BASE, os.O_RDONLY | os.O_DIRECTORY |
                      os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
    try:
        _owner(os.fstat(base_fd), "capture-base", directory=True)
        fd = os.open(path.name, os.O_RDONLY | os.O_DIRECTORY |
                      os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), dir_fd=base_fd)
    finally:
        os.close(base_fd)
    try:
        info = os.fstat(fd)
        _owner(info, "capture-root", directory=True, exact_mode=0o700)
        check_fd = os.open(CAPTURE_BASE, os.O_RDONLY | os.O_DIRECTORY |
                           os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        try:
            entry = os.stat(path.name, dir_fd=check_fd, follow_symlinks=False)
        finally:
            os.close(check_fd)
        if (entry.st_dev, entry.st_ino) != (info.st_dev, info.st_ino):
            raise M00AdmissionError("capture-root-entry-replaced")
        return fd, info.st_dev, info.st_ino
    except Exception:
        os.close(fd)
        raise


def _unique_json(payload: bytes, label: str) -> dict[str, Any]:
    def hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        output: dict[str, Any] = {}
        for key, value in pairs:
            if key in output:
                raise M00AdmissionError(f"{label}-duplicate-key-refused")
            output[key] = value
        return output
    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=hook)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise M00AdmissionError(f"{label}-json-refused") from error
    if not isinstance(value, dict):
        raise M00AdmissionError(f"{label}-object-refused")
    return value


def _m00_manifest(root, artifacts: dict[str, Any]) -> tuple[dict[str, str], str]:
    """Validate the current runner's exact leaf-name manifest grammar.

    The legacy candidate module intentionally authenticates a different
    historical manifest spelling.  The schema-24 runner publishes the three
    real artifacts as exact leaf names, and this analyzer reads them through
    the already-held capture descriptor.  Keep this versioned grammar local so
    the frozen schema-12..14 candidate source remains byte-for-byte pinned.
    """
    try:
        lines = artifacts["SHA256SUMS"].payload.decode("ascii").splitlines()
    except (UnicodeDecodeError, KeyError) as error:
        raise M00AdmissionError("capture-manifest-encoding-refused") from error
    if len(lines) != 6:
        raise M00AdmissionError("capture-manifest-entry-count-refused")
    seen: dict[str, str] = {}
    for line in lines:
        match = re.fullmatch(r"([0-9a-f]{64})  ([A-Za-z0-9._-]+)", line)
        if not match:
            raise M00AdmissionError("capture-manifest-grammar-refused")
        digest, name = match.groups()
        if name in seen or name not in (*ARTIFACTS, *IDENTITY_NAMES):
            raise M00AdmissionError("capture-manifest-name-refused")
        seen[name] = digest
    if set(seen) != set((*ARTIFACTS, *IDENTITY_NAMES)):
        raise M00AdmissionError("capture-manifest-closed-set-refused")
    for name in ARTIFACTS:
        if hashlib.sha256(artifacts[name].payload).hexdigest() != seen[name]:
            raise M00AdmissionError("capture-manifest-artifact-mismatch")
    return (
        {name: seen[name] for name in IDENTITY_NAMES},
        hashlib.sha256(artifacts["SHA256SUMS"].payload).hexdigest(),
    )


def _read_role_artifacts(candidate: types.ModuleType, held, role: str):
    root = candidate.HeldRoot(held[0], role, held[1], held[2])
    artifacts = {
        name: candidate._read_artifact(root, name, MAX_ARTIFACT_BYTES)
        for name in (*ARTIFACTS, "SHA256SUMS")
    }
    for name, artifact in artifacts.items():
        if artifact.mode != 0o600:
            raise M00AdmissionError(f"{role}-{name}-mode-refused")
    labels, manifest_digest = _m00_manifest(root, artifacts)
    if labels != {
        IDENTITY_NAMES[0]: PLUGIN_SHA256,
        IDENTITY_NAMES[1]: PLUGIN_SHA256,
        IDENTITY_NAMES[2]: ADDRESS_LIBRARY_SHA256,
    }:
        raise M00AdmissionError("source-identity-pin-refused")
    setup = artifacts.get("PrelaunchSetup.json")
    # Setup/outcome are read separately because they are not manifest entries.
    setup = candidate._read_artifact(root, "PrelaunchSetup.json", 4096)
    outcome = candidate._read_artifact(root, "NativeRunOutcome.json", 1024)
    if setup.mode != 0o600 or outcome.mode != 0o600 or hashlib.sha256(setup.payload).hexdigest() != SETUP_SUCCESS_SHA256 or hashlib.sha256(outcome.payload).hexdigest() != OUTCOME_SUCCESS_SHA256:
        raise M00AdmissionError(f"{role}-terminal-artifact-refused")
    setup_obj = _unique_json(setup.payload, f"{role}-setup")
    outcome_obj = _unique_json(outcome.payload, f"{role}-outcome")
    if (setup_obj.get("stage"), setup_obj.get("status"), setup_obj.get("child_status"), setup_obj.get("reason")) != ("staging-preconditions", "success", 0, "setup-complete"):
        raise M00AdmissionError("setup-success-shape-refused")
    if (outcome_obj.get("stage"), outcome_obj.get("status"), outcome_obj.get("body_status"), outcome_obj.get("cleanup_status"), outcome_obj.get("retention_status"), outcome_obj.get("reason")) != ("terminal", "success", 0, 0, 0, "complete"):
        raise M00AdmissionError("outcome-success-shape-refused")
    return root, artifacts["GrassOracle.log"], labels, manifest_digest


def _abi_absent(normalized: dict[str, Any]) -> bool:
    prefix = "native_rigid_motion_set_rotation_abi_observer_"
    for key, value in normalized.items():
        if not key.startswith(prefix):
            continue
        if isinstance(value, list):
            if any(value):
                return False
        elif value not in (False, 0, ""):
            return False
    return True


def _m00_record(record: dict[str, Any], summarizer: types.ModuleType) -> dict[str, Any]:
    if (record.get("schema") != CAPTURE_SCHEMA or record.get("status") != "ready" or
            record.get("model_path") != FIXTURE):
        raise M00AdmissionError("m00-record-schema-fixture-refused")
    try:
        normalized = summarizer.normalized_fields(record)
        summarizer._validate_ready_record(normalized)
    except (KeyError, TypeError, ValueError, AttributeError) as error:
        raise M00AdmissionError("m00-record-normalization-refused") from error
    if (not normalized.get("native_rigid_motion_set_rotation_m00_discriminator_present") or
            normalized.get("native_rigid_motion_set_rotation_m00_discriminator_observation_kind") != M00_KIND or
            tuple(normalized.get("collision_owner_world_rotation_bits", ())) != M00_MATRIX or
            normalized.get("native_rigid_motion_set_rotation_trace_discriminator_present") or
            not normalized.get("native_rigid_motion_set_rotation_experiment_present") or
            not normalized.get("native_rigid_motion_set_rotation_range_nonalias_present") or
            not normalized.get("native_rigid_motion_set_rotation_constant_operands_present") or
            not normalized.get("native_rigid_motion_set_rotation_mxcsr_present") or
            not _abi_absent(normalized)):
        raise M00AdmissionError("m00-record-contract-refused")
    expected_range = {
        "native_rigid_motion_set_rotation_range_nonalias_sample_count": 13,
        "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes": 16,
        "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes": 48,
        "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count": 13,
        "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count": 13,
        "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count": 0,
        "native_rigid_motion_set_rotation_range_nonalias_refusal_count": 0,
    }
    if normalized.get("native_rigid_motion_set_rotation_range_nonalias_observation_kind") != "verified-caller-source-destination-range-nonalias" or any(normalized.get(key) != value for key, value in expected_range.items()):
        raise M00AdmissionError("m00-record-range-refused")
    return normalized


def _control_record(record: dict[str, Any], summarizer: types.ModuleType) -> None:
    # A stock absence control has no m00 marker, so the current emitter keeps
    # it on the frozen schema-23 payload.  Permit that exact absence form (and
    # a future schema-24 marker-absent serializer) while requiring all m00
    # roles themselves to remain schema 24.
    if record.get("schema") not in (CAPTURE_SCHEMA - 1, CAPTURE_SCHEMA) or record.get("status") != "ready" or record.get("model_path") != FIXTURE:
        raise M00AdmissionError("control-schema-fixture-refused")
    try:
        normalized = summarizer.normalized_fields(record)
        summarizer.validate_absence_record(record)
    except (KeyError, TypeError, ValueError) as error:
        raise M00AdmissionError("control-absence-refused") from error
    if any(value not in (False, 0, "", []) for key, value in normalized.items() if key.startswith("native_rigid_motion_set_rotation_m00_discriminator_")):
        raise M00AdmissionError("control-m00-present")


def _candidate_result(candidate: types.ModuleType, arithmetic: types.ModuleType, records: list[dict[str, Any]]) -> list[dict[str, Any]]:
    results: list[dict[str, Any]] = []
    for name, layout, branch, sign, normalization in candidate._candidate_names():
        q_matches = motion_matches = q_total = motion_total = role_exact = refused = 0
        for record in records:
            try:
                q, motion = candidate._evaluate_candidate(
                    arithmetic, (name, layout, branch, sign, normalization),
                    record["collision_owner_world_rotation_bits"])
                expected_q = record["native_rigid_motion_quaternion0_bits"]
                expected_motion = record["native_rigid_motion_rotation_bits"]
                if not isinstance(expected_q, list) or not isinstance(expected_motion, list) or len(expected_q) != 4 or len(expected_motion) != 9:
                    raise M00AdmissionError("m00-output-shape-refused")
                q_matches += sum(left == right for left, right in zip(q, expected_q))
                motion_matches += sum(left == right for left, right in zip(motion, expected_motion))
                q_total += 4
                motion_total += 9
                role_exact += int(q == expected_q and motion == expected_motion)
            except (candidate.ModelRefusal, ArithmeticError, KeyError, TypeError, ValueError):
                refused += 1
        results.append({
            "name": name,
            "quaternion_lane_matches": q_matches,
            "quaternion_lane_total": q_total,
            "motion_lane_matches": motion_matches,
            "motion_lane_total": motion_total,
            "role_exact_matches": role_exact,
            "role_count": len(records),
            "refused_records": refused,
        })
    return results


def _classify_exact_sequences(signatures: list[str]) -> tuple[int, int, bool, str]:
    """Collapse exact candidate sequences by their private output signature.

    Two named arithmetic sequences can be observational aliases on this one
    fixed matrix.  The signature is computed from held in-memory q/motion
    words and only its digest is published; no candidate output words escape
    this function.  Sequence ambiguity remains a refusal even when the output
    class is unique.
    """
    classes = set(signatures)
    digest = hashlib.sha256(
        json.dumps(sorted(classes), separators=(",", ":")).encode("ascii")
    ).hexdigest()
    return len(signatures), len(classes), len(classes) == 1 and bool(signatures), digest


def _exact_semantic_signatures(candidate: types.ModuleType, arithmetic: types.ModuleType, records: list[dict[str, Any]], results: list[dict[str, Any]]) -> list[str]:
    specs = {spec[0]: spec for spec in candidate._candidate_names()}
    signatures: list[str] = []
    for result in results:
        if result["role_exact_matches"] != 3 or result["refused_records"] != 0:
            continue
        projected = []
        for record in records:
            q, motion = candidate._evaluate_candidate(
                arithmetic, specs[result["name"]], record["collision_owner_world_rotation_bits"]
            )
            projected.append((q, motion))
        signatures.append(hashlib.sha256(
            json.dumps(projected, separators=(",", ":")).encode("ascii")
        ).hexdigest())
    return signatures


def analyze(m00_roots: list[str], control_root: str) -> dict[str, Any]:
    if len(m00_roots) != 3 or len(set(m00_roots)) != 3:
        raise M00AdmissionError("exactly-three-m00-roots-required")
    if [pathlib.Path(value).name for value in m00_roots] != list(M00_ROOT_NAMES) or pathlib.Path(control_root).name != CONTROL_ROOT_NAME:
        raise M00AdmissionError("m00-root-role-order-refused")
    candidate = _load_module(ROOT / "tools" / "admit_owner_rotation_candidates_schema24.py", CANDIDATE_SHA256, "candidate-tool-schema24")
    arithmetic = candidate._load_admission()
    summarizer = _load_module(ROOT / "tools" / "summarize_collision_capture_schema24.py", SUMMARIZER_SHA256, "collision-summarizer-schema24")
    opened: list[tuple[int, int, int]] = []
    held_roles: list[tuple[str, tuple[int, int, int]]] = []
    try:
        for role, value in zip(M00_ROOT_NAMES, m00_roots):
            held = _open_root(value, role)
            opened.append(held)
            held_roles.append((role, held))
        held = _open_root(control_root, CONTROL_ROOT_NAME)
        opened.append(held)
        held_roles.append((CONTROL_ROOT_NAME, held))
        if len({(item[1], item[2]) for item in opened}) != 4:
            raise M00AdmissionError("m00-root-identity-alias")
        records: list[dict[str, Any]] = []
        labels: tuple[str, ...] | None = None
        manifest_digests: list[str] = []
        log_digests: list[str] = []
        for index, (role, held) in enumerate(held_roles):
            root, log, current_labels, manifest_digest = _read_role_artifacts(candidate, held, role)
            try:
                record = candidate._record(log)
            except (KeyError, TypeError, ValueError, UnicodeDecodeError) as error:
                raise M00AdmissionError("m00-log-record-refused") from error
            if labels is None:
                labels = tuple(current_labels[name] for name in IDENTITY_NAMES)
            elif labels != tuple(current_labels[name] for name in IDENTITY_NAMES):
                raise M00AdmissionError("source-identity-drift")
            manifest_digests.append(manifest_digest)
            log_digests.append(hashlib.sha256(log.payload).hexdigest())
            if index < 3:
                _m00_record(record, summarizer)
                records.append(record)
            else:
                _control_record(record, summarizer)
        if labels is None:
            raise M00AdmissionError("source-identity-missing")
        if any(record != records[0] for record in records[1:]):
            raise M00AdmissionError("m00-exact-three-drift-refused")
        results = _candidate_result(candidate, arithmetic, records)
        exact = [item for item in results if item["role_exact_matches"] == 3 and item["refused_records"] == 0]
        exact_signatures = _exact_semantic_signatures(candidate, arithmetic, records, results)
        exact_sequence_count, exact_semantic_class_count, semantic_unique, exact_semantic_digest = _classify_exact_sequences(exact_signatures)
        if exact_sequence_count == 0:
            status, reason, unique = "owner-rotation-m00-candidate-refused", "no-exact-candidate", False
        elif exact_sequence_count == 1:
            status, reason, unique = "owner-rotation-m00-candidate-unique", "none", True
        elif exact_semantic_class_count == 1:
            # The public result class is unique, but the two operation orders
            # are not distinguishable on this corpus.  Keep admission closed.
            status, reason, unique = "owner-rotation-m00-candidate-refused", "sequence-order-ambiguous", False
        else:
            status, reason, unique = "owner-rotation-m00-candidate-refused", "multiple-exact-candidates", False
        output = {
            "schema": SCHEMA,
            "event": EVENT,
            "status": status,
            "scope": "three-controlled-m00-roots-only" if unique else "not-admitted",
            "production_integration": False,
            "controlled_runs": 3,
            "control_verified": True,
            "capture_schema": CAPTURE_SCHEMA,
            "candidate_family_count": len(results),
            "candidate_exact_count": len(exact),
            "candidate_exact_sequence_count": exact_sequence_count,
            "candidate_exact_semantic_class_count": exact_semantic_class_count,
            "candidate_semantic_unique": semantic_unique,
            "candidate_exact_semantic_digest": exact_semantic_digest,
            "candidate_unique": unique,
            "candidate_results": results,
            "candidate_results_sha256": hashlib.sha256(json.dumps(results, sort_keys=True, separators=(",", ":")).encode("ascii")).hexdigest(),
            "source_identity_sha256": hashlib.sha256(json.dumps(labels, separators=(",", ":")).encode("ascii")).hexdigest(),
            "manifest_identity_sha256": hashlib.sha256(json.dumps(manifest_digests, separators=(",", ":")).encode("ascii")).hexdigest(),
            "log_identity_sha256": hashlib.sha256(json.dumps(log_digests, separators=(",", ":")).encode("ascii")).hexdigest(),
            "candidate_tool_sha256": CANDIDATE_SHA256,
            "summarizer_sha256": SUMMARIZER_SHA256,
            "refusal_reason": reason,
        }
        if len((json.dumps(output, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")) > MAX_RESULT_BYTES:
            raise M00AdmissionError("m00-result-size-refused")
        return output
    finally:
        for fd, _, _ in opened:
            os.close(fd)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--m00-root", action="append", required=True)
    parser.add_argument("--control-root", required=True)
    try:
        args = parser.parse_args(argv)
        print(json.dumps(analyze(args.m00_root, args.control_root), sort_keys=True, separators=(",", ":")))
        return 0
    except (M00AdmissionError, OSError, ValueError, KeyError, TypeError):
        print("controlled owner-rotation m00 refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
