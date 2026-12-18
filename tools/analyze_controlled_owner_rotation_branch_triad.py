#!/usr/bin/env python3
"""Aggregate-only schema-25 branch-triad analyzer.

The analyzer consumes normalized public dictionaries supplied by a caller;
raw capture roots, paths, addresses, and private artifacts are intentionally
outside this interface.  It refuses zero or multiple exact semantic classes.
"""

from __future__ import annotations

import hashlib
import json
import sys
from pathlib import Path
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))

from admit_owner_rotation_candidates_schema25 import (
    AdmissionError,
    aggregate_candidate_partition,
    candidate_outputs,
    semantic_classes,
)
from schema25_owner_rotation_branch_contract import (
    BRANCHES,
    EVENT,
    ROLE_ORDER,
    load_spec,
)


class AnalysisError(ValueError):
    pass


ROLE_KEYS = {
    "schema", "event", "status", "role", "branch", "marker", "fixture",
    "matrix_words", "quaternion_lanes", "motion_lanes", "cleanup",
    "retention", "production_integration",
}
SUMMARY_KEYS = {
    "quaternion_lane_count", "motion_lane_count", "quaternion_digest",
    "motion_digest", "private_inputs",
}
SUMMARY_EVENT = "schema25-capture-summary"


def _summary_metadata(record: dict[str, Any], *, branch: str) -> None:
    """Accept only the metadata emitted by the schema-25 summarizer."""

    extras = set(record) - ROLE_KEYS
    if not extras <= SUMMARY_KEYS:
        raise AnalysisError("role-summary-grammar-refused")
    if "private_inputs" in record and record["private_inputs"] is not False:
        raise AnalysisError("role-private-inputs-refused")
    expected_quaternion_count = 0 if branch == "control" else 4
    expected_motion_count = 0 if branch == "control" else 12
    if ("quaternion_lane_count" in record and
            record["quaternion_lane_count"] != expected_quaternion_count):
        raise AnalysisError("role-quaternion-count-refused")
    if ("motion_lane_count" in record and
            record["motion_lane_count"] != expected_motion_count):
        raise AnalysisError("role-motion-count-refused")
    for digest_name, lane_name in (
        ("quaternion_digest", "quaternion_lanes"),
        ("motion_digest", "motion_lanes"),
    ):
        if digest_name not in record:
            continue
        digest = record[digest_name]
        if (not isinstance(digest, str) or len(digest) != 64 or
                any(character not in "0123456789abcdef" for character in digest)):
            raise AnalysisError("role-summary-digest-refused")
        expected = hashlib.sha256(
            json.dumps(record[lane_name], separators=(",", ":")).encode("ascii")
        ).hexdigest()
        if digest != expected:
            raise AnalysisError("role-summary-digest-refused")


def _exact_role(record: dict[str, Any], role: str, branch: str) -> None:
    if not ROLE_KEYS <= set(record):
        raise AnalysisError("role-grammar-refused")
    _summary_metadata(record, branch=branch)
    if record["schema"] != 25 or record["event"] not in {"collision-loader-capture", SUMMARY_EVENT} or record["status"] != "ready" or record["role"] != role or record["branch"] != branch or record["marker"] != f"verified-schema25-largest-diagonal-{branch}-owner-rotation" or record["fixture"] != "meshes/landscape/trees/treepineforest05.nif" or record["cleanup"] != 0 or record["retention"] != 0 or record["production_integration"] is not False:
        raise AnalysisError("role-contract-refused")
    if not isinstance(record["matrix_words"], list) or len(record["matrix_words"]) != 9 or not all(isinstance(word, str) and len(word) == 10 and word.startswith("0x") for word in record["matrix_words"]):
        raise AnalysisError("role-matrix-refused")
    for key in ("quaternion_lanes", "motion_lanes"):
        if not isinstance(record[key], list) or not all(isinstance(word, str) and len(word) == 10 and word.startswith("0x") for word in record[key]):
            raise AnalysisError(f"role-{key}-refused")
    if len(record["quaternion_lanes"]) != 4 or len(record["motion_lanes"]) != 12:
        raise AnalysisError("role-lane-count-refused")


def _control_ok(record: dict[str, Any], role: str) -> None:
    if not ROLE_KEYS <= set(record):
        raise AnalysisError("control-summary-grammar-refused")
    extras = set(record) - ROLE_KEYS
    if not extras <= SUMMARY_KEYS:
        raise AnalysisError("control-summary-grammar-refused")
    _summary_metadata(record, branch="control")
    expected = {"schema": 25, "status": "ready", "role": role, "branch": "control", "marker": "", "fixture": "meshes/landscape/trees/treepineforest05.nif", "matrix_words": [], "quaternion_lanes": [], "motion_lanes": [], "cleanup": 0, "retention": 0, "production_integration": False}
    if record.get("event") not in {"collision-loader-capture", SUMMARY_EVENT} or {key: record.get(key) for key in ROLE_KEYS if key != "event"} != {key: value for key, value in expected.items() if key != "event"}:
        raise AnalysisError("control-contract-refused")


def analyze(records: list[dict[str, Any]]) -> dict[str, Any]:
    spec, spec_digest = load_spec()
    if not isinstance(records, list) or len(records) != len(ROLE_ORDER):
        raise AnalysisError("exact-ten-roles-required")
    for index, branch in enumerate(BRANCHES):
        for repetition in range(3):
            role = ROLE_ORDER[index * 3 + repetition]
            record = records[index * 3 + repetition]
            _exact_role(record, role, branch)
            expected = spec["matrix_by_branch"][branch]
            if record["matrix_words"] != expected:
                raise AnalysisError("role-matrix-identity-refused")
    _control_ok(records[-1], ROLE_ORDER[-1])
    branches: dict[str, Any] = {}
    for index, branch in enumerate(BRANCHES):
        rows = records[index * 3:index * 3 + 3]
        matrix = [int(word, 16) for word in rows[0]["matrix_words"]]
        try:
            outputs = candidate_outputs(matrix, branch)
            classes = semantic_classes(outputs)
        except (AdmissionError, ValueError) as error:
            raise AnalysisError("candidate-evaluation-refused") from error
        quaternion_sequences = [
            tuple(int(word, 16) for word in row["quaternion_lanes"])
            for row in rows
        ]
        quaternion_repetition_agreement = len(set(quaternion_sequences)) == 1
        observed = quaternion_sequences[0]
        exact = [name for name in outputs if outputs[name] == observed]
        exact_classes = {next(item["class"] for item in classes if item["output"] == outputs[name]) for name in exact}
        motion_repetition_agreement = len({tuple(row["motion_lanes"]) for row in rows}) == 1
        candidate_semantic_unique = len(exact_classes) == 1
        candidate_unique = len(exact) == 1
        branch_unique = (
            quaternion_repetition_agreement and motion_repetition_agreement and
            candidate_semantic_unique and len(exact) >= 1
        )
        if not quaternion_repetition_agreement:
            refusal_reason = "repetition-quaternion-disagreement"
        elif not motion_repetition_agreement:
            refusal_reason = "repetition-motion-disagreement"
        elif not exact:
            refusal_reason = "no-exact-candidate"
        elif not candidate_semantic_unique:
            refusal_reason = "multiple-exact-semantic-classes"
        else:
            refusal_reason = "none"
        branches[branch] = {"role_count": 3, "quaternion_lane_count": len(rows[0]["quaternion_lanes"]), "motion_lane_count": len(rows[0]["motion_lanes"]), "quaternion_repetition_agreement": quaternion_repetition_agreement, "motion_repetition_agreement": motion_repetition_agreement, "exact_sequence_count": len(exact), "exact_semantic_class_count": len(exact_classes), "candidate_semantic_unique": candidate_semantic_unique, "candidate_unique": candidate_unique, "status": "candidate-unique" if branch_unique else "candidate-refused", "refusal_reason": refusal_reason, "candidate_partition": aggregate_candidate_partition(matrix, branch)}
    status = "schema25-branch-triad-candidate-unique" if all(value["status"] == "candidate-unique" for value in branches.values()) else "schema25-branch-triad-candidate-refused"
    refusal_reasons = [
        value["refusal_reason"] for value in branches.values()
        if value["refusal_reason"] != "none"
    ]
    result: dict[str, Any] = {"schema": 25, "event": EVENT, "status": status, "refusal_reason": refusal_reasons[0] if refusal_reasons else "none", "production_integration": False, "private_inputs": False, "role_count": 10, "branches": branches, "control": {"role": ROLE_ORDER[-1], "schema": 25, "marker_absent": True, "status": "ready"}, "spec_sha256": spec_digest}
    result["result_sha256"] = hashlib.sha256((json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")).hexdigest()
    return result


def main() -> int:
    print("schema25 analyzer requires held normalized role records", flush=True)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
