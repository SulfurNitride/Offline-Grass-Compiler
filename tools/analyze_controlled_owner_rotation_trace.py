#!/usr/bin/env python3
"""Authenticate and compare the bounded trace-positive owner-rotation role.

This is an offline, descriptor-bound diagnostic only.  It accepts exactly
three fresh controlled trace roots and one stock pine05 control root, then
compares the two named trace-positive conversion orders.  Matrix/quaternion
words stay in memory; the result contains only bounded classifications and
digests.  No production or collision path imports this module.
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
import sys
import types
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
CAPTURE_BASE = ROOT / "captures" / "private"
SCHEMA = 1
EVENT = "controlled-owner-rotation-trace-discriminator"
MAX_RESULT_BYTES = 8192
MAX_SOURCE_BYTES = 2 * 1024 * 1024
VALIDATOR_SHA256 = "07426a24bb61401e180feb1a32e7784c21de3e9500fc59192fc22fa23b4ce00b"
CANDIDATE_SHA256 = "1771ac785d12bd4d51a88687f6fb2349419a859b0f8d15a209a71c8566bc5638"
TRACE_PLUGIN_SHA256 = "8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0"
TRACE_ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
TRACE_FIXTURE = "meshes/landscape/trees/treepineforest05.nif"
TRACE_KIND = "verified-trace-positive-owner-rotation"
TRACE_MATRIX = (
    0x3DCCF3BF, 0xBF7EB702, 0x00000000,
    0x3F7EB702, 0x3DCCF3BF, 0x00000000,
    0x00000000, 0x00000000, 0x3F800000,
)
# The original trace-01, retry-series, and post-staging roots are retained as
# failure evidence and cannot be reused.  A fresh exact-three series therefore
# has a distinct typed-phase role prefix; a role name is part of the closed
# evidence-set contract.
TRACE_ROOT_NAMES = tuple(f"20260826-owner-rotation-trace-typed-phase-{index:02d}" for index in range(1, 4))
CONTROL_ROOT_NAME = "20260826-owner-rotation-trace-typed-phase-pine05-control-01"
ROOT_NAME = re.compile(r"^20260826-owner-rotation-trace-typed-phase-(?:0[1-3]|pine05-control-01)$")


class TraceAdmissionError(ValueError):
    """Malformed, stale, or unauthenticated evidence fails closed."""


def _owner(info: os.stat_result, label: str, *, directory: bool = False) -> None:
    if (stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)) is False:
        raise TraceAdmissionError(f"{label}-type-refused")
    if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise TraceAdmissionError(f"{label}-ownership-refused")


def _read_module(path: pathlib.Path, expected: str, name: str) -> types.ModuleType:
    if path.parent != ROOT / "tools" or not path.is_absolute() or not re.fullmatch(r"[A-Za-z0-9._-]+", path.name):
        raise TraceAdmissionError(f"{name}-source-path-refused")
    parent_fd = os.open(ROOT / "tools", os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW)
    fd = -1
    try:
        parent_before = os.fstat(parent_fd)
        _owner(parent_before, f"{name}-source-parent", directory=True)
        fd = os.open(path.name, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW, dir_fd=parent_fd)
        before = os.fstat(fd)
        _owner(before, name)
        if before.st_size < 1 or before.st_size > MAX_SOURCE_BYTES:
            raise TraceAdmissionError(f"{name}-source-size-refused")
        chunks: list[bytes] = []
        remaining = before.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise TraceAdmissionError(f"{name}-source-short-read")
            chunks.append(chunk)
            remaining -= len(chunk)
        payload = b"".join(chunks)
        after = os.fstat(fd)
        parent_after = os.fstat(parent_fd)
        if ((before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode)) !=
                (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode)) or
                (parent_before.st_dev, parent_before.st_ino, stat.S_IMODE(parent_before.st_mode)) !=
                (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode))):
            raise TraceAdmissionError(f"{name}-source-identity-refused")
    except OSError as error:
        raise TraceAdmissionError(f"{name}-source-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        os.close(parent_fd)
    if hashlib.sha256(payload).hexdigest() != expected:
        raise TraceAdmissionError(f"{name}-source-hash-refused")
    module = types.ModuleType(name)
    module.__file__ = str(path)
    sys.modules[name] = module
    try:
        exec(compile(payload, str(path), "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(name, None)
        raise TraceAdmissionError(f"{name}-source-compile-refused") from error
    return module


def _open_root(value: str, expected_name: str):
    if not isinstance(value, str) or "\x00" in value or not os.path.isabs(value):
        raise TraceAdmissionError("capture-root-path-refused")
    path = pathlib.Path(value)
    if path.parent != CAPTURE_BASE or path.name != expected_name or not ROOT_NAME.fullmatch(path.name):
        raise TraceAdmissionError("capture-root-name-refused")
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW)
    try:
        info = os.fstat(fd)
        _owner(info, "capture-root", directory=True)
        entry = os.stat(path, follow_symlinks=False)
        if (entry.st_dev, entry.st_ino) != (info.st_dev, info.st_ino):
            raise TraceAdmissionError("capture-root-entry-replaced")
        return fd, info.st_dev, info.st_ino
    except Exception:
        os.close(fd)
        raise


def _load_validator() -> types.ModuleType:
    return _read_module(ROOT / "tools" / "validate_collision_evidence_set.py", VALIDATOR_SHA256, "capture-validator")


def _load_candidate() -> tuple[types.ModuleType, types.ModuleType]:
    candidate = _read_module(ROOT / "tools" / "admit_owner_rotation_candidates.py", CANDIDATE_SHA256, "candidate-tool")
    try:
        arithmetic = candidate._load_admission()
    except Exception as error:
        raise TraceAdmissionError("candidate-arithmetic-source-refused") from error
    return candidate, arithmetic


def _controlled_record(record: dict[str, Any], summarizer: types.ModuleType) -> None:
    if (record.get("schema") != 23 or record.get("event") != "collision-loader-capture" or
            record.get("status") != "ready" or record.get("model_path") != TRACE_FIXTURE):
        raise TraceAdmissionError("controlled-trace-record-refused")
    try:
        normalized = summarizer.normalized_fields(record)
    except (KeyError, TypeError, ValueError) as error:
        raise TraceAdmissionError("controlled-trace-normalization-refused") from error
    if (not normalized.get("native_rigid_motion_set_rotation_trace_discriminator_present") or
            normalized.get("native_rigid_motion_set_rotation_trace_discriminator_observation_kind") != TRACE_KIND or
            tuple(normalized.get("collision_owner_world_rotation_bits", ())) != TRACE_MATRIX or
            not normalized.get("native_rigid_motion_set_rotation_experiment_present") or
            not normalized.get("native_rigid_motion_set_rotation_range_nonalias_present") or
            not normalized.get("native_rigid_motion_set_rotation_constant_operands_present") or
            not normalized.get("native_rigid_motion_set_rotation_mxcsr_present")):
        raise TraceAdmissionError("controlled-trace-contract-refused")
    if not _abi_absent(normalized):
        raise TraceAdmissionError("controlled-trace-abi-present")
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
        raise TraceAdmissionError("controlled-trace-range-refused")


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


def _stock_control(record: dict[str, Any], summarizer: types.ModuleType) -> None:
    if record.get("schema") != 23 or record.get("model_path") != TRACE_FIXTURE or record.get("status") != "ready":
        raise TraceAdmissionError("control-record-refused")
    try:
        normalized = summarizer.normalized_fields(record)
        summarizer.validate_absence_record(record)
    except (KeyError, TypeError, ValueError) as error:
        raise TraceAdmissionError("control-absence-refused") from error
    if not _abi_absent(normalized):
        raise TraceAdmissionError("control-abi-present")


def compare_candidates(candidate: types.ModuleType, arithmetic: types.ModuleType, records: list[dict[str, Any]]) -> list[dict[str, Any]]:
    """Compare only the two closed, trace-positive arithmetic orders."""
    specs = (
        ("reciprocal-trace-positive", "reciprocal-trace"),
        ("divide-by-rounded-scale-trace", "trace"),
    )
    results: list[dict[str, Any]] = []
    for name, branch in specs:
        q_matches = motion_matches = 0
        q_total = motion_total = 0
        refused = 0
        for record in records:
            try:
                q, motion = candidate._evaluate_candidate(
                    arithmetic,
                    (name, "row-major", branch, "as-computed", "none"),
                    record["collision_owner_world_rotation_bits"],
                )
            except (ArithmeticError, KeyError, TypeError, ValueError):
                refused += 1
                continue
            expected_q = record.get("native_rigid_motion_quaternion0_bits")
            expected_motion = record.get("native_rigid_motion_rotation_bits")
            if not isinstance(expected_q, list) or not isinstance(expected_motion, list) or len(expected_q) != 4 or len(expected_motion) != 9:
                raise TraceAdmissionError("controlled-trace-output-shape-refused")
            q_matches += sum(left == right for left, right in zip(q, expected_q))
            motion_matches += sum(left == right for left, right in zip(motion, expected_motion))
            q_total += 4
            motion_total += 9
        results.append({
            "candidate": name,
            "quaternion_lane_matches": q_matches,
            "quaternion_lane_total": q_total,
            "motion_lane_matches": motion_matches,
            "motion_lane_total": motion_total,
            "refused_records": refused,
            "exact": q_matches == q_total and motion_matches == motion_total and refused == 0,
        })
    return results


def classify_candidate_results(results: list[dict[str, Any]]) -> tuple[str, str, bool]:
    exact = [result for result in results if result.get("exact") is True]
    if len(exact) == 1:
        return "trace-positive-owner-rotation-candidate-unique", "none", True
    if len(exact) > 1:
        return "trace-positive-owner-rotation-candidate-refused", "multiple-exact-candidates", False
    return "trace-positive-owner-rotation-candidate-refused", "no-exact-candidate", False


def analyze(trace_roots: list[str], control_root: str) -> dict[str, Any]:
    if len(trace_roots) != 3 or len(set(trace_roots)) != 3:
        raise TraceAdmissionError("exactly-three-trace-roots-required")
    expected = list(TRACE_ROOT_NAMES)
    if [pathlib.Path(value).name for value in trace_roots] != expected or pathlib.Path(control_root).name != CONTROL_ROOT_NAME:
        raise TraceAdmissionError("trace-root-role-order-refused")
    roots = []
    validator = _load_validator()
    candidate, arithmetic = _load_candidate()
    try:
        for value, name in zip(trace_roots, TRACE_ROOT_NAMES):
            roots.append((name, _open_root(value, name)))
        roots.append((CONTROL_ROOT_NAME, _open_root(control_root, CONTROL_ROOT_NAME)))
        identities = [(item[1][1], item[1][2]) for item in roots]
        if len(set(identities)) != 4:
            raise TraceAdmissionError("capture-root-identity-alias")
        summarizer = validator._load_authenticated_module(
            ROOT / "tools" / "summarize_collision_capture.py", validator.SUMMARIZER_SHA256, "collision summarizer"
        )
        setup = validator._load_authenticated_module(ROOT / "tools" / "write_collision_prelaunch_setup.py", validator.SETUP_WRITER_SHA256, "setup writer")
        outcome = validator._load_authenticated_module(ROOT / "tools" / "write_collision_native_outcome.py", validator.OUTCOME_WRITER_SHA256, "outcome writer")
        records: list[dict[str, Any]] = []
        labels: tuple[str, ...] | None = None
        for index, (role, held) in enumerate(roots):
            record, _manifest, _log, entries = validator._validate_role(
                validator.HeldRoot(held[0], held[1], held[2]),
                role,
                summarizer,
                setup,
                outcome,
                expected_plugin_sha256=TRACE_PLUGIN_SHA256,
                expected_address_library_sha256=TRACE_ADDRESS_LIBRARY_SHA256,
            )
            current = tuple(entries[name] for name in validator.IDENTITY_ONLY_NAMES)
            if labels is None:
                labels = current
            elif labels != current:
                raise TraceAdmissionError("source-identity-drift")
            if index < 3:
                _controlled_record(record, summarizer)
                records.append(record)
            else:
                _stock_control(record, summarizer)
        if labels is None:
            raise TraceAdmissionError("source-identity-missing")
        results = compare_candidates(candidate, arithmetic, records)
        status, reason, unique = classify_candidate_results(results)
        output = {
            "schema": SCHEMA,
            "event": EVENT,
            "status": status,
            "scope": "three-controlled-trace-roots-only" if unique else "not-admitted",
            "production_integration": False,
            "controlled_runs": 3,
            "control_verified": True,
            "quaternion_lanes": 12,
            "motion_lanes": 27,
            "candidate_family_count": 2,
            "candidate_exact_count": sum(result["exact"] for result in results),
            "candidate_unique": unique,
            "candidate_results": results,
            "candidate_results_sha256": hashlib.sha256(json.dumps(results, sort_keys=True, separators=(",", ":")).encode("ascii")).hexdigest(),
            "source_identity_sha256": hashlib.sha256(json.dumps(labels, separators=(",", ":")).encode("ascii")).hexdigest(),
            "capture_validator_sha256": VALIDATOR_SHA256,
            "candidate_tool_sha256": CANDIDATE_SHA256,
            "refusal_reason": reason,
        }
        encoded = (json.dumps(output, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        if len(encoded) > MAX_RESULT_BYTES:
            raise TraceAdmissionError("result-size-refused")
        return output
    finally:
        for _, held in roots:
            os.close(held[0])


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--trace-root", action="append", required=True)
    parser.add_argument("--control-root", required=True)
    try:
        args = parser.parse_args(argv)
        result = analyze(args.trace_root, args.control_root)
        print(json.dumps(result, sort_keys=True, separators=(",", ":")))
        return 0
    except (TraceAdmissionError, OSError, ValueError, KeyError, TypeError):
        print("controlled owner-rotation trace refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
