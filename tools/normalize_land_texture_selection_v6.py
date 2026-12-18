#!/usr/bin/env python3
"""Normalize the closed v6 nested texture-set provenance contract."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import re
import stat
import sys
from typing import Any

try:
    import land_texture_selection_experiment_v6 as contract
except ModuleNotFoundError:
    import importlib.util
    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v6",
        Path(__file__).with_name("land_texture_selection_experiment_v6.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("v6 contract is unavailable")
    contract = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(contract)


ContractError = contract.ContractError
SCHEMA = contract.OBSERVATION_SCHEMA
CONTRACT = contract.CONTRACT
OBSERVATION_EVENT = contract.OBSERVATION_EVENT
TERMINAL_EVENT = contract.TERMINAL_EVENT
ENVELOPE_EVENT = contract.ENVELOPE_EVENT
NATIVE_ORIGIN = "native-held-observation"
MAX_LOG_BYTES = 256 * 1024
MAX_LINES = 128
MAX_PREFIX_BYTES = 512
RUN_PATTERN = re.compile(r"run-(0[1-3])\Z")
PROBE_STATUS_PREFIX = "LAND texture v6 probe "
PROBE_STATUS_LINES = frozenset({
    "LAND texture v6 probe admitted lifecycle gate; waiting for main menu",
})
PROBE_ACTIVE_STATUS = re.compile(
    r"LAND texture v6 probe active: runtime=1\.6\.1170\.0 "
    r"contract=ogc-land-texture-selection-staging-v6 "
    r"artifact=ogc-land-texture-selection-probe-v6 size=121242 run=run-0[1-3]\Z"
)
_FIXTURE_INDEXES = range(14)
_LAND_FAILURE_INDEXES = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13)
_RESOLUTION_KINDS = ("lookup", "type", "local-id", "owner", "override")
FIXTURE_ADMISSION_FAILURES = frozenset({
    "fixture-admission-internal-refused", "fixture-plugin-handler-refused",
    "fixture-plugin-lookup-refused", "fixture-plugin-identity-refused",
    "fixture-plugin-list-refused", "fixture-plugin-multiplicity-refused",
    "fixture-plugin-index-refused", "fixture-contract-refused",
    *{f"fixture-worldspace-{kind}-refused" for kind in _RESOLUTION_KINDS},
    *{f"fixture-texture-{label}-{kind}-refused"
      for label in ("k0", "k1", "k2") for kind in _RESOLUTION_KINDS},
    *{f"fixture-cell-{index:02d}-{kind}-refused"
      for index in _FIXTURE_INDEXES for kind in _RESOLUTION_KINDS},
    *{f"fixture-cell-{index:02d}-{kind}-refused"
      for index in _FIXTURE_INDEXES for kind in ("coordinates", "exterior")},
    *{f"fixture-land-{index:02d}-{kind}-refused"
      for index in _LAND_FAILURE_INDEXES for kind in _RESOLUTION_KINDS},
    *{f"fixture-land-{index:02d}-parent-refused" for index in _LAND_FAILURE_INDEXES},
})
REFUSAL_FAILURES = frozenset({
    "allocation-failure", "center-on-cell-refused", "probe-exception",
    "publication-failure", "task-budget-timeout", "task-interface-unavailable",
    "tes-singleton-unavailable", "ui-singleton-unavailable",
    "fixture-texture-k0-scalar-refused", "fixture-texture-k1-scalar-refused",
    "fixture-texture-k2-scalar-refused",
    "fixture-texture-k0-texture-set-refused", "fixture-texture-k1-texture-set-refused",
    "fixture-texture-k2-texture-set-refused",
    *contract.TEXTURE_FAILURES,
}) | FIXTURE_ADMISSION_FAILURES
_BASE_TERMINAL_FIELDS = frozenset({
    "schema", "event", "contract", "runtime_target", "fixture_sha256",
    "artifact_id", "artifact_sha256", "run_id", "role", "repetition",
    "status", "observation_count", "native_execution", "failure",
})
_NESTED_TERMINAL_FIELDS = _BASE_TERMINAL_FIELDS | {
    "case_index", "point_index", "nested_pointer_relation",
    "nested_id_relation", "nested_source_relation",
}
_COMPLETE_TERMINAL_FIELDS = _BASE_TERMINAL_FIELDS - {"failure"}
_OBSERVATION_FIELDS = frozenset({
    "schema", "event", "contract", "runtime_target", "fixture_sha256",
    "artifact_id", "artifact_sha256", "run_id", "repetition", "case_id",
    "point_ordinal", "point_order", "query_position", "returned_label",
    "identity_relation",
})


def _unique_pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise ContractError("probe-log-duplicate-key")
        result[key] = value
    return result


def _is_probe_namespace(value: str) -> bool:
    return "land-texture" in value or "LAND texture v6" in value


def _discard_or_refuse_text(line: str) -> bool:
    marker = line.find(PROBE_STATUS_PREFIX)
    if marker >= 0:
        if marker > MAX_PREFIX_BYTES:
            raise ContractError("probe-status-prefix-refused")
        status = line[marker:]
        if status in PROBE_STATUS_LINES or PROBE_ACTIVE_STATUS.fullmatch(status):
            return True
        raise ContractError("probe-status-refused")
    if "{" not in line and _is_probe_namespace(line):
        raise ContractError("probe-namespace-line-refused")
    return False


def _decode_json_line(line: str) -> dict[str, Any] | None:
    if not line or _discard_or_refuse_text(line):
        return None
    try:
        if len(line.encode("ascii")) > MAX_LOG_BYTES:
            raise ContractError("probe-log-line-refused")
    except UnicodeEncodeError as error:
        raise ContractError("probe-log-encoding-refused") from error
    start = line.find("{")
    if start < 0 or start > MAX_PREFIX_BYTES:
        if _is_probe_namespace(line):
            raise ContractError("probe-log-prefix-refused")
        return None
    try:
        value, end = json.JSONDecoder(object_pairs_hook=_unique_pairs).raw_decode(line[start:])
    except (ContractError, UnicodeDecodeError, json.JSONDecodeError) as error:
        if _is_probe_namespace(line):
            raise ContractError("probe-log-json-refused") from error
        return None
    if line[start + end:].strip() or not isinstance(value, dict):
        if _is_probe_namespace(line):
            raise ContractError("probe-log-object-refused")
        return None
    event = value.get("event")
    if event in (OBSERVATION_EVENT, TERMINAL_EVENT):
        return value
    if _is_probe_namespace(line):
        raise ContractError("probe-event-version-refused")
    return None


def _role(record: dict[str, Any]) -> tuple[str, int]:
    run_id = record.get("run_id")
    repetition = record.get("repetition")
    if (not isinstance(run_id, str) or not RUN_PATTERN.fullmatch(run_id)
            or record.get("role") != run_id
            or isinstance(repetition, bool) or not isinstance(repetition, int)
            or repetition != int(run_id[-2:])):
        raise ContractError("probe-terminal-role-refused")
    return run_id, repetition


def _integer(value: Any, label: str, minimum: int, maximum: int) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not minimum <= value <= maximum:
        raise ContractError(f"{label}-refused")
    return value


def _identity_ok(record: dict[str, Any], spec: dict[str, Any], event: str) -> None:
    binding = spec["artifact_binding"]
    if (record.get("schema") != SCHEMA or record.get("event") != event
            or record.get("contract") != CONTRACT
            or record.get("runtime_target") != spec["runtime_target_label"]
            or record.get("fixture_sha256") != spec["fixture_sha256"]
            or record.get("artifact_id") != binding["artifact_id"]
            or record.get("artifact_sha256") != binding["artifact_sha256"]
            or record.get("status") != "refused"
            or record.get("observation_count") != 0
            or record.get("native_execution") is not True):
        raise ContractError("probe-refusal-identity-refused")


def _validate_nested_terminal(record: dict[str, Any], spec: dict[str, Any]) -> None:
    case_index = _integer(record.get("case_index"), "probe-case-index", 0, contract.CASE_COUNT - 1)
    point_index = _integer(record.get("point_index"), "probe-point-index", 0, contract.POINT_COUNT - 1)
    mapping = contract.point_case_mapping(spec)
    if mapping[point_index][0] != case_index:
        raise ContractError("probe-case-point-mismatch-refused")
    pointer = record.get("nested_pointer_relation")
    id_relation = record.get("nested_id_relation")
    source = record.get("nested_source_relation")
    if pointer not in contract.NESTED_POINTER_RELATIONS:
        raise ContractError("probe-nested-pointer-refused")
    if id_relation not in contract.NESTED_ID_RELATIONS:
        raise ContractError("probe-nested-id-refused")
    if source not in contract.NESTED_SOURCE_RELATIONS:
        raise ContractError("probe-nested-source-refused")
    expected_id = {
        "T0": "equals-T0-form-id", "T1": "equals-T1-form-id",
        "T2": "equals-T2-form-id",
    }
    valid = pointer == "other" or (
        id_relation == expected_id[pointer] and source == "single-fixture-source"
    )
    failure = record.get("failure")
    if valid and failure != contract.NESTED_FAILURE:
        raise ContractError("probe-nested-failure-refused")
    if not valid and failure != contract.NESTED_INVARIANT_FAILURE:
        raise ContractError("probe-nested-invariant-refused")


def _terminal_outcome(record: dict[str, Any], spec: dict[str, Any]) -> dict[str, Any]:
    status = record.get("status")
    if status == "complete":
        if set(record) != _COMPLETE_TERMINAL_FIELDS:
            raise ContractError("probe-complete-fields-refused")
        binding = spec["artifact_binding"]
        if (record.get("schema") != SCHEMA or record.get("event") != TERMINAL_EVENT
                or record.get("contract") != CONTRACT
                or record.get("runtime_target") != spec["runtime_target_label"]
                or record.get("fixture_sha256") != spec["fixture_sha256"]
                or record.get("artifact_id") != binding["artifact_id"]
                or record.get("artifact_sha256") != binding["artifact_sha256"]
                or record.get("observation_count") != contract.POINT_COUNT
                or record.get("native_execution") is not True):
            raise ContractError("probe-complete-identity-refused")
        run_id, repetition = _role(record)
        return {"status": "complete", "run_id": run_id, "repetition": repetition}
    if status != "refused":
        raise ContractError("probe-terminal-status-refused")
    failure = record.get("failure")
    if not isinstance(failure, str) or failure not in REFUSAL_FAILURES:
        raise ContractError("probe-refusal-fields-refused")
    if failure in (contract.NESTED_FAILURE, contract.NESTED_INVARIANT_FAILURE):
        if set(record) != _NESTED_TERMINAL_FIELDS:
            raise ContractError("probe-nested-terminal-fields-refused")
        _identity_ok(record, spec, TERMINAL_EVENT)
        _validate_nested_terminal(record, spec)
    else:
        if set(record) != _BASE_TERMINAL_FIELDS:
            raise ContractError("probe-refusal-fields-refused")
        _identity_ok(record, spec, TERMINAL_EVENT)
    run_id, repetition = _role(record)
    return {"status": "refused", "run_id": run_id, "repetition": repetition,
            "failure": failure, **({key: record[key] for key in (
                "case_index", "point_index", "nested_pointer_relation",
                "nested_id_relation", "nested_source_relation")}
                if failure in (contract.NESTED_FAILURE, contract.NESTED_INVARIANT_FAILURE)
                else {})}


def _parse_payload(payload: bytes | str) -> list[dict[str, Any]]:
    if isinstance(payload, str):
        try:
            payload = payload.encode("ascii")
        except UnicodeEncodeError as error:
            raise ContractError("probe-log-encoding-refused") from error
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("probe-log-size-refused")
    try:
        lines = payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        raise ContractError("probe-log-encoding-refused") from error
    if not lines or len(lines) > MAX_LINES:
        raise ContractError("probe-log-lines-refused")
    records = []
    for line in lines:
        if line.strip():
            record = _decode_json_line(line)
            if record is not None:
                records.append(record)
    return records


def _validate_observation(record: dict[str, Any], spec: dict[str, Any]) -> tuple[str, int, str, int]:
    if set(record) != _OBSERVATION_FIELDS:
        raise ContractError("observation-fields-refused")
    binding = spec["artifact_binding"]
    if any((record["schema"] != SCHEMA, record["event"] != OBSERVATION_EVENT,
            record["contract"] != CONTRACT,
            record["runtime_target"] != spec["runtime_target_label"],
            record["fixture_sha256"] != spec["fixture_sha256"],
            record["artifact_id"] != binding["artifact_id"],
            record["artifact_sha256"] != binding["artifact_sha256"])):
        raise ContractError("observation-identity-refused")
    run_id, repetition = _role({"run_id": record["run_id"], "role": record["run_id"],
                                 "repetition": record["repetition"]})
    cases = {case["case_id"]: case for case in spec["cases"]}
    case = cases.get(record["case_id"])
    if case is None:
        raise ContractError("observation-case-refused")
    ordinal = _integer(record["point_ordinal"], "observation-point", 0,
                       len(case["request"]["points"]) - 1)
    label = record["returned_label"]
    identity = record["identity_relation"]
    if (record["point_order"] != case["request"]["point_order"][ordinal]
            or record["query_position"] != case["request"]["points"][ordinal]
            or label not in ("K0", "K1", "K2", None)
            or identity not in ("direct-form", "anonymous-texture-set", "no-texture")
            or (label is None and identity != "no-texture")
            or (label is not None and identity == "no-texture")):
        raise ContractError("observation-position-or-label-refused")
    return run_id, repetition, record["case_id"], ordinal


def _canonical_observations(records: list[dict[str, Any]], spec: dict[str, Any],
                            run_id: str, repetition: int) -> list[dict[str, Any]]:
    expected = []
    for case in spec["cases"]:
        for ordinal in range(len(case["request"]["points"])):
            expected.append((run_id, repetition, case["case_id"], ordinal))
    observed = [_validate_observation(record, spec) for record in records]
    if observed != expected or len(records) != contract.POINT_COUNT or len(set(observed)) != contract.POINT_COUNT:
        raise ContractError("probe-observation-order-or-coverage-refused")
    return records


def detect_terminal(payload: bytes | str, expected_run: str | None = None) -> dict[str, Any]:
    spec, _ = contract.load_spec()
    records = _parse_payload(payload)
    terminals = [record for record in records if record.get("event") == TERMINAL_EVENT]
    observations = [record for record in records if record.get("event") == OBSERVATION_EVENT]
    if len(terminals) != 1:
        raise ContractError("probe-terminal-count-refused")
    outcome = _terminal_outcome(terminals[0], spec)
    if outcome["status"] == "refused" and observations:
        raise ContractError("probe-refusal-observations-refused")
    if outcome["status"] == "complete":
        _canonical_observations(observations, spec, outcome["run_id"], outcome["repetition"])
    if expected_run is not None and outcome["run_id"] != expected_run:
        raise ContractError("probe-terminal-role-refused")
    return outcome


def _normalize_probe_log(payload: bytes | str) -> dict[str, Any]:
    spec, digest = contract.load_spec()
    records = _parse_payload(payload)
    terminals = [item for item in records if item.get("event") == TERMINAL_EVENT]
    observations = [item for item in records if item.get("event") == OBSERVATION_EVENT]
    if len(terminals) != 1:
        raise ContractError("probe-terminal-count-refused")
    outcome = _terminal_outcome(terminals[0], spec)
    if outcome["status"] == "refused":
        if observations:
            raise ContractError("probe-refusal-observations-refused")
        return {"schema": SCHEMA, "event": ENVELOPE_EVENT, "contract": CONTRACT,
                "evidence_origin": NATIVE_ORIGIN, "native_execution": True,
                "runtime_target": spec["runtime_target_label"],
                "fixture_sha256": digest, "artifact_id": spec["artifact_binding"]["artifact_id"],
                "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
                **outcome, "observation_count": 0}
    canonical = _canonical_observations(observations, spec, outcome["run_id"], outcome["repetition"])
    return {"schema": SCHEMA, "event": ENVELOPE_EVENT, "contract": CONTRACT,
            "evidence_origin": NATIVE_ORIGIN, "native_execution": True,
            "runtime_target": spec["runtime_target_label"], "fixture_sha256": digest,
            "artifact_id": spec["artifact_binding"]["artifact_id"],
            "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
            **outcome, "observation_count": len(canonical), "observations": canonical}


def normalize_probe_log(payload: bytes | str) -> dict[str, Any]:
    """Normalize only a complete current v6 observation log.

    Refused diagnostics have a separate, explicit refusal-envelope operation;
    keeping the default API complete-only prevents generic refusal terminals
    from being mistaken for publishable evidence.
    """
    result = _normalize_probe_log(payload)
    if result.get("status") != "complete":
        raise ContractError("probe-refusal-envelope-required")
    return result


def normalize_held_file(path: Path) -> dict[str, Any]:
    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise ContractError("probe-log-path-refused")
    return normalize_probe_log(contract._read_held_file(path, MAX_LOG_BYTES))


def normalize_refused_probe_log(
    payload: bytes | str,
    expected_run: str,
) -> dict[str, Any]:
    """Normalize only a terminal-first, strictly validated refusal.

    This separate operation is the runner's refusal-envelope boundary.  It
    rejects complete logs and validates the exact terminal identity, role,
    case/point relation, closed failure vocabulary, and zero-observation
    invariant before constructing the envelope.  Keeping the operation
    explicit prevents a lifecycle caller from treating an arbitrary
    ``status=refused`` line as publishable evidence.
    """
    outcome = detect_terminal(payload, expected_run)
    if outcome["status"] != "refused":
        raise ContractError("probe-refusal-envelope-status-refused")
    # This operation is only the publication boundary for the v6 nested
    # provenance diagnostic.  Admission, allocation, and other refusal
    # terminals have no diagnostic projection and must remain unpublishable
    # through this path.
    if outcome.get("failure") not in (
        contract.NESTED_FAILURE, contract.NESTED_INVARIANT_FAILURE
    ):
        raise ContractError("probe-refusal-envelope-failure-refused")
    envelope = _normalize_probe_log(payload)
    if (envelope.get("status") != "refused" or
            envelope.get("observation_count") != 0 or
            envelope.get("run_id") != outcome["run_id"] or
            envelope.get("repetition") != outcome["repetition"] or
            envelope.get("failure") != outcome["failure"]):
        raise ContractError("probe-refusal-envelope-mismatch-refused")
    return envelope


def normalize_refused_held_file(path: Path, expected_run: str) -> dict[str, Any]:
    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise ContractError("probe-log-path-refused")
    return normalize_refused_probe_log(
        contract._read_held_file(path, MAX_LOG_BYTES), expected_run
    )


def canonical_json(value: dict[str, Any]) -> bytes:
    payload = json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    if len(payload) > MAX_LOG_BYTES:
        raise ContractError("probe-envelope-size-refused")
    return payload + b"\n"


def _read_validated_payload(stream: Any) -> bytes:
    payload = stream.read(MAX_LOG_BYTES + 1)
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("probe-publication-payload-size-refused")
    try:
        text = payload.decode("ascii")
        value, end = json.JSONDecoder(object_pairs_hook=_unique_pairs).raw_decode(text)
    except (UnicodeDecodeError, json.JSONDecodeError, ContractError) as error:
        raise ContractError("probe-publication-payload-refused") from error
    if not isinstance(value, dict) or text[end:].strip() or canonical_json(value) != payload:
        raise ContractError("probe-publication-payload-not-canonical")
    return payload


def write_exclusive(path: Path, payload: bytes) -> None:
    if not path.is_absolute() or path.resolve(strict=False) != path or path.name in {"", ".", ".."}:
        raise ContractError("probe-output-path-refused")
    parent_fd = fd = -1
    try:
        parent_info = os.lstat(path.parent)
        if (stat.S_ISLNK(parent_info.st_mode) or not stat.S_ISDIR(parent_info.st_mode)
                or parent_info.st_uid != os.getuid() or stat.S_IMODE(parent_info.st_mode) & 0o022):
            raise ContractError("probe-output-parent-refused")
        parent_fd = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        fd = os.open(path.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), 0o600, dir_fd=parent_fd)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise ContractError("probe-output-write-refused")
            view = view[count:]
        os.fsync(fd)
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid()
                or stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != len(payload)):
            raise ContractError("probe-output-identity-refused")
    except FileExistsError as error:
        raise ContractError("probe-output-collision-refused") from error
    except OSError as error:
        raise ContractError("probe-output-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path)
    parser.add_argument("--terminal", action="store_true")
    parser.add_argument("--refusal-envelope", action="store_true")
    parser.add_argument("--validate-only", action="store_true")
    parser.add_argument("--publish-validated", action="store_true")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--expected-run")
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)
    try:
        if args.publish_validated:
            if (args.input is not None or args.terminal or args.refusal_envelope
                    or not args.output):
                raise ContractError("probe-publication-mode-conflict-refused")
            write_exclusive(args.output, _read_validated_payload(sys.stdin.buffer))
            return 0
        if args.input is None:
            raise ContractError("probe-input-required")
        if args.refusal_envelope:
            if args.terminal or args.expected_run is None:
                raise ContractError("probe-refusal-envelope-mode-conflict-refused")
            result = normalize_refused_held_file(args.input, args.expected_run)
        elif args.terminal:
            result = detect_terminal(contract._read_held_file(args.input, MAX_LOG_BYTES), args.expected_run)
        else:
            if args.expected_run is not None:
                raise ContractError("probe-expected-run-mode-refused")
            result = normalize_held_file(args.input)
        payload = canonical_json(result)
        if args.output is not None:
            if not args.validate_only:
                write_exclusive(args.output, payload)
            else:
                raise ContractError("probe-validation-output-conflict-refused")
        else:
            sys.stdout.buffer.write(payload)
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, MemoryError, OverflowError):
        print("land texture v6 normalization refused: bounded-contract-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
