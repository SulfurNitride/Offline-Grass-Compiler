#!/usr/bin/env python3
"""Normalize the closed v7 TX00 content-provenance event stream."""

from __future__ import annotations

import argparse
from datetime import datetime
import json
import os
from pathlib import Path
import re
import stat
import sys
from typing import Any

try:
    import land_texture_selection_experiment_v7 as contract
except ModuleNotFoundError:
    import importlib.util
    _spec = importlib.util.spec_from_file_location("land_texture_selection_experiment_v7", Path(__file__).with_name("land_texture_selection_experiment_v7.py"))
    if _spec is None or _spec.loader is None:
        raise RuntimeError("v7 contract unavailable")
    contract = importlib.util.module_from_spec(_spec)
    _spec.loader.exec_module(contract)


ContractError = contract.ContractError
SCHEMA = contract.OBSERVATION_SCHEMA
CONTRACT = contract.CONTRACT
OBSERVATION_EVENT = contract.OBSERVATION_EVENT
TERMINAL_EVENT = contract.TERMINAL_EVENT
ENVELOPE_EVENT = contract.ENVELOPE_EVENT
MAX_LOG_BYTES = 256 * 1024
MAX_LINES = 128
NATIVE_ORIGIN = "native-held-observation"
RUNS = {"run-01", "run-02", "run-03"}
CONTENT_FAILURES = frozenset(contract.CONTENT_FAILURES)
BASE_FAILURES = frozenset({
    "allocation-failure", "center-on-cell-refused", "probe-exception",
    "publication-failure", "task-budget-timeout", "task-interface-unavailable",
    "tes-singleton-unavailable", "ui-singleton-unavailable",
    "fixture-admission-internal-refused", "fixture-plugin-handler-refused",
    "fixture-plugin-lookup-refused", "fixture-plugin-identity-refused",
    "fixture-plugin-list-refused", "fixture-plugin-multiplicity-refused",
    "fixture-plugin-index-refused", "fixture-contract-refused",
})
FIXTURE_FAILURES = frozenset({
    *(f"fixture-worldspace-{kind}-refused" for kind in ("lookup", "type", "local-id", "owner", "override")),
    *(f"fixture-texture-{label}-{kind}-refused" for label in ("k0", "k1", "k2") for kind in ("lookup", "type", "local-id", "owner", "override")),
    *(f"fixture-cell-{index:02d}-{kind}-refused" for index in range(14) for kind in ("lookup", "type", "local-id", "owner", "override", "coordinates", "exterior")),
    *(f"fixture-land-{index:02d}-{kind}-refused" for index in (0,1,2,3,4,5,6,7,8,9,10,12,13) for kind in ("lookup", "type", "local-id", "owner", "override", "parent")),
    "fixture-texture-k0-scalar-refused", "fixture-texture-k1-scalar-refused", "fixture-texture-k2-scalar-refused",
    "fixture-texture-k0-texture-set-refused", "fixture-texture-k1-texture-set-refused", "fixture-texture-k2-texture-set-refused",
    "fixture-texture-k0-content-refused", "fixture-texture-k1-content-refused", "fixture-texture-k2-content-refused",
})
REFUSAL_FAILURES = BASE_FAILURES | FIXTURE_FAILURES | frozenset(contract.TEXTURE_FAILURES)
BASE_FIELDS = frozenset({
    "schema", "event", "contract", "runtime_target", "fixture_sha256", "artifact_id",
    "artifact_sha256", "run_id", "role", "repetition", "status", "observation_count",
    "native_execution", "failure",
})
COMPLETE_FIELDS = BASE_FIELDS - {"failure"}
DIAGNOSTIC_FIELDS = BASE_FIELDS | {
    "case_index", "point_index", "nested_pointer_relation", "nested_id_relation",
    "nested_source_relation", "content_relation",
}
OBSERVATION_FIELDS = frozenset({
    "schema", "event", "contract", "runtime_target", "fixture_sha256", "artifact_id",
    "artifact_sha256", "run_id", "repetition", "case_id", "point_ordinal", "point_order",
    "query_position", "returned_label", "identity_relation", "native_execution",
})

# The native plugin writes these two v7 admission lines through spdlog.  The
# surrounding timestamp/level is part of the production framing contract,
# while the timestamp itself is deliberately not retained in normalized
# evidence.  A fixed startup line is included because it proves the same
# plugin/runtime boundary as the active line without exposing private data.
_SPDLOG_PREFIX = re.compile(
    r"^\[(?P<timestamp>[0-9]{4}-[0-9]{2}-[0-9]{2} "
    r"[0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3})\] "
    r"\[(?P<level>[A-Za-z]+)\] (?P<message>[^\r\n]*)\Z"
)
_STARTUP_LINE = "GrassOracle v0.3.76 loading on runtime 1.6.1170.0"
_ACTIVE_STATUS = re.compile(
    r"LAND texture v7 probe active: runtime=(?P<runtime>[^\s]+) "
    r"contract=(?P<contract>[^\s]+) artifact=(?P<artifact>[^\s]+) "
    r"size=(?P<size>[0-9]+) run=(?P<run>run-0[1-3])\Z"
)
_ADMITTED_LINE = "LAND texture v7 probe admitted lifecycle gate; waiting for main menu"
_NAMESPACE_MARKERS = (
    "GrassOracle v",
    "LAND texture v7",
    "land-texture-selection-v7",
)
_EVENT_NAMESPACE_PREFIX = "land-texture-"


_DESCRIPTOR_ROOT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+(?:/|$)")
_DESCRIPTOR_ROOT_EXACT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+$")


def _descriptor_anchored(path: Path) -> bool:
    value = str(path)
    if not _DESCRIPTOR_ROOT.match(value):
        return False
    fd_text = value.split("/")[4]
    return (fd_text.isdigit() and int(fd_text) >= 3 and
            all(part not in {"", ".", ".."} for part in value.split("/")[5:]))


def _absolute_stable(path: Path) -> bool:
    if not path.is_absolute() or "\x00" in str(path):
        return False
    return _descriptor_anchored(path) or path.resolve(strict=False) == path


def _pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for key, value in pairs:
        if key in out:
            raise ContractError("probe-log-duplicate-key")
        out[key] = value
    return out


def _parse(
    payload: bytes | str,
    *,
    require_framing: bool = False,
) -> tuple[list[dict[str, Any]], dict[str, Any]]:
    if isinstance(payload, str):
        payload = payload.encode("ascii")
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("probe-log-size-refused")
    if not payload.endswith(b"\n"):
        # A native logger record is committed only at a complete LF/CRLF line
        # boundary.  This also rejects a truncated CRLF (a final lone CR).
        raise ContractError("probe-log-final-newline-refused")
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise ContractError("probe-log-encoding-refused") from error
    # Captured spdlog output is line-oriented ASCII with LF or CRLF only.
    # ``str.splitlines`` also accepts vertical tabs and other separators,
    # which would silently widen the production framing grammar.
    text = text.replace("\r\n", "\n")
    if "\r" in text:
        raise ContractError("probe-log-line-ending-refused")
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    if not lines or len(lines) > MAX_LINES:
        raise ContractError("probe-log-lines-refused")
    records = []
    framing: dict[str, Any] = {
        "startup": False,
        "active": False,
        "admitted": False,
        "active_run": None,
    }
    saw_record = False

    def consume_namespace(line: str) -> bool:
        """Validate one known v7 logger line, without retaining its text."""
        if not any(marker in line for marker in _NAMESPACE_MARKERS):
            return False
        match = _SPDLOG_PREFIX.fullmatch(line)
        if match is None:
            raise ContractError("probe-log-prefix-refused")
        try:
            datetime.strptime(match.group("timestamp"), "%Y-%m-%d %H:%M:%S.%f")
        except ValueError as error:
            raise ContractError("probe-log-timestamp-refused") from error
        if match.group("level") != "info":
            raise ContractError("probe-log-level-refused")
        message = match.group("message")
        if message == _STARTUP_LINE:
            if saw_record or framing["startup"] or framing["active"] or framing["admitted"]:
                raise ContractError("probe-log-framing-order-refused")
            framing["startup"] = True
            return True
        active = _ACTIVE_STATUS.fullmatch(message)
        if active is not None:
            if (not framing["startup"] or framing["active"] or
                    framing["admitted"] or saw_record):
                raise ContractError("probe-log-framing-order-refused")
            if (active.group("runtime") != "1.6.1170.0" or
                    active.group("contract") != CONTRACT or
                    active.group("artifact") != contract.ARTIFACT_ID or
                    active.group("size") != str(contract.ARTIFACT_SIZE)):
                raise ContractError("probe-log-framing-identity-refused")
            framing["active"] = True
            framing["active_run"] = active.group("run")
            return True
        if message == _ADMITTED_LINE:
            if (not framing["active"] or framing["admitted"] or saw_record):
                raise ContractError("probe-log-framing-order-refused")
            framing["admitted"] = True
            return True
        raise ContractError("probe-log-namespace-refused")

    for line in lines:
        if not line.strip():
            continue
        if consume_namespace(line):
            continue
        start = line.find("{")
        if start < 0:
            if any(marker in line for marker in _NAMESPACE_MARKERS):
                raise ContractError("probe-log-namespace-refused")
            continue
        try:
            value, end = json.JSONDecoder(object_pairs_hook=_pairs).raw_decode(line[start:])
        except (json.JSONDecodeError, ContractError) as error:
            raise ContractError("probe-log-json-refused") from error
        if not isinstance(value, dict) or line[start + end:].strip():
            raise ContractError("probe-log-object-refused")
        event = value.get("event")
        if event in (OBSERVATION_EVENT, TERMINAL_EVENT):
            records.append(value)
            # Production framing must precede every native JSON record.  The
            # explicit JSON-only test mode remains useful for unit fixtures,
            # but a real child cannot reorder its authenticated gate.
            if framing["startup"] or framing["active"] or framing["admitted"]:
                if not all((framing["startup"], framing["active"], framing["admitted"])):
                    raise ContractError("probe-log-framing-order-refused")
            saw_record = True
        elif isinstance(event, str) and event.startswith(_EVENT_NAMESPACE_PREFIX):
            raise ContractError("probe-event-version-refused")
    has_framing = any(framing.values())
    if has_framing and not all((framing["startup"], framing["active"], framing["admitted"])):
        raise ContractError("probe-log-framing-missing-refused")
    if require_framing and not has_framing:
        raise ContractError("probe-log-framing-required")
    return records, framing


def _integer(value: Any, name: str, low: int, high: int) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not low <= value <= high:
        raise ContractError(f"{name}-refused")
    return value


def _role(record: dict[str, Any]) -> tuple[str, int]:
    run = record.get("run_id")
    repetition = record.get("repetition")
    if run not in RUNS or record.get("role") != run or isinstance(repetition, bool) or repetition != int(run[-2:]):
        raise ContractError("probe-role-refused")
    return run, repetition


def _identity(record: dict[str, Any], event: str, spec: dict[str, Any]) -> None:
    binding = spec["artifact_binding"]
    if (record.get("schema") != SCHEMA or record.get("event") != event or record.get("contract") != CONTRACT
            or record.get("runtime_target") != spec["runtime_target_label"]
            or record.get("fixture_sha256") != spec["fixture_sha256"]
            or record.get("artifact_id") != binding["artifact_id"]
            or record.get("artifact_sha256") != binding["artifact_sha256"]
            or record.get("native_execution") is not True):
        raise ContractError("probe-identity-refused")


def _validate_observation(record: dict[str, Any], spec: dict[str, Any]) -> tuple[str, int, str, int]:
    if set(record) != OBSERVATION_FIELDS:
        raise ContractError("observation-fields-refused")
    _identity(record, OBSERVATION_EVENT, spec)
    run, repetition = _role({"run_id": record["run_id"], "role": record["run_id"], "repetition": record["repetition"]})
    case = next((item for item in spec["cases"] if item["case_id"] == record["case_id"]), None)
    if case is None:
        raise ContractError("observation-case-refused")
    ordinal = _integer(record["point_ordinal"], "observation-point", 0, len(case["request"]["points"]) - 1)
    label, identity = record["returned_label"], record["identity_relation"]
    if record["point_order"] != case["request"]["point_order"][ordinal] or record["query_position"] != case["request"]["points"][ordinal]:
        raise ContractError("observation-position-refused")
    if label not in ("K0", "K1", "K2", None) or identity not in contract.IDENTITY_RELATIONS:
        raise ContractError("observation-label-refused")
    if (label is None) != (identity == "no-texture") and not (label is not None and identity == "anonymous-nested-content"):
        raise ContractError("observation-identity-relation-refused")
    return run, repetition, record["case_id"], ordinal


def _terminal(record: dict[str, Any], spec: dict[str, Any]) -> dict[str, Any]:
    status = record.get("status")
    if status == "complete":
        if set(record) != COMPLETE_FIELDS:
            raise ContractError("probe-complete-fields-refused")
        _identity(record, TERMINAL_EVENT, spec)
        if record["observation_count"] != contract.POINT_COUNT:
            raise ContractError("probe-complete-count-refused")
    elif status == "refused":
        failure = record.get("failure")
        if failure not in REFUSAL_FAILURES:
            raise ContractError("probe-refusal-failure-refused")
        diagnostic = failure in CONTENT_FAILURES
        if diagnostic:
            if set(record) != DIAGNOSTIC_FIELDS:
                raise ContractError("probe-diagnostic-fields-refused")
            _identity(record, TERMINAL_EVENT, spec)
            if record["observation_count"] != 0:
                raise ContractError("probe-diagnostic-count-refused")
            case_index = _integer(record.get("case_index"), "probe-case-index", 0, contract.CASE_COUNT - 1)
            point_index = _integer(record.get("point_index"), "probe-point-index", 0, contract.POINT_COUNT - 1)
            if contract.point_case_mapping(spec)[point_index][0] != case_index:
                raise ContractError("probe-case-point-refused")
            if record.get("content_relation") not in contract.CONTENT_RELATIONS:
                raise ContractError("probe-content-relation-refused")
            if record.get("nested_pointer_relation") not in ("T0", "T1", "T2", "other"):
                raise ContractError("probe-nested-pointer-relation-refused")
            if record.get("nested_id_relation") not in (
                    "equals-T0-form-id", "equals-T1-form-id", "equals-T2-form-id",
                    "zero-form-id", "other-nonzero-form-id"):
                raise ContractError("probe-nested-id-relation-refused")
            if record.get("nested_source_relation") not in contract.SOURCE_RELATIONS:
                raise ContractError("probe-nested-source-relation-refused")
            # Content is reached only through the v6 anonymous nested gate.
            if (record["nested_pointer_relation"] != "other" or
                    record["nested_id_relation"] != "zero-form-id" or
                    record["nested_source_relation"] != "no-or-empty-source"):
                raise ContractError("probe-nested-invariant-refused")
            expected = {
                contract.CONTENT_FAILURES[0]: "empty-content",
                contract.CONTENT_FAILURES[1]: "other-content",
                contract.CONTENT_FAILURES[2]: "invalid-content",
            }
            if expected[failure] != record["content_relation"]:
                raise ContractError("probe-content-failure-refused")
        else:
            if set(record) != BASE_FIELDS:
                raise ContractError("probe-refusal-fields-refused")
            _identity(record, TERMINAL_EVENT, spec)
            if record["observation_count"] != 0:
                raise ContractError("probe-refusal-count-refused")
    else:
        raise ContractError("probe-terminal-status-refused")
    run, repetition = _role(record)
    return {"status": status, "run_id": run, "repetition": repetition, **({"failure": record["failure"]} if status == "refused" else {})}


def _check_framing(framing: dict[str, Any], run_id: str) -> None:
    active_run = framing.get("active_run")
    if active_run is not None and active_run != run_id:
        raise ContractError("probe-log-framing-role-refused")


def detect_terminal(
    payload: bytes | str,
    expected_run: str | None = None,
    *,
    require_framing: bool = False,
) -> dict[str, Any]:
    spec, _ = contract.load_spec()
    records, framing = _parse(payload, require_framing=require_framing)
    terminals = [r for r in records if r.get("event") == TERMINAL_EVENT]
    observations = [r for r in records if r.get("event") == OBSERVATION_EVENT]
    if len(terminals) != 1:
        raise ContractError("probe-terminal-count-refused")
    outcome = _terminal(terminals[0], spec)
    if outcome["status"] == "refused" and observations:
        raise ContractError("probe-refusal-observations-refused")
    if outcome["status"] == "complete":
        expected = []
        for case in spec["cases"]:
            expected.extend((outcome["run_id"], outcome["repetition"], case["case_id"], i) for i in range(len(case["request"]["points"])))
        observed = [_validate_observation(r, spec) for r in observations]
        if observed != expected or len(observed) != contract.POINT_COUNT:
            raise ContractError("probe-observation-coverage-refused")
    if expected_run is not None and outcome["run_id"] != expected_run:
        raise ContractError("probe-role-refused")
    _check_framing(framing, outcome["run_id"])
    return outcome


def _normalize(payload: bytes | str, *, require_framing: bool = False) -> dict[str, Any]:
    spec, digest = contract.load_spec()
    records, framing = _parse(payload, require_framing=require_framing)
    terminals = [r for r in records if r.get("event") == TERMINAL_EVENT]
    observations = [r for r in records if r.get("event") == OBSERVATION_EVENT]
    if len(terminals) != 1:
        raise ContractError("probe-terminal-count-refused")
    outcome = _terminal(terminals[0], spec)
    if outcome["status"] == "refused":
        if observations:
            raise ContractError("probe-refusal-observations-refused")
        _check_framing(framing, outcome["run_id"])
        return {"schema": SCHEMA, "event": ENVELOPE_EVENT, "contract": CONTRACT,
                "evidence_origin": NATIVE_ORIGIN, "native_execution": True,
                "runtime_target": spec["runtime_target_label"], "fixture_sha256": digest,
                "artifact_id": spec["artifact_binding"]["artifact_id"],
                "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
                "observation_count": 0, **outcome}
    expected = [_validate_observation(r, spec) for r in observations]
    if len(expected) != contract.POINT_COUNT:
        raise ContractError("probe-observation-coverage-refused")
    _check_framing(framing, outcome["run_id"])
    return {"schema": SCHEMA, "event": ENVELOPE_EVENT, "contract": CONTRACT,
            "evidence_origin": NATIVE_ORIGIN, "native_execution": True,
            "runtime_target": spec["runtime_target_label"], "fixture_sha256": digest,
            "artifact_id": spec["artifact_binding"]["artifact_id"],
            "artifact_sha256": spec["artifact_binding"]["artifact_sha256"],
            "observation_count": len(expected), **outcome, "observations": [r for r in records if r.get("event") == OBSERVATION_EVENT]}


def normalize_probe_log(payload: bytes | str, *, require_framing: bool = False) -> dict[str, Any]:
    result = _normalize(payload, require_framing=require_framing)
    if result["status"] != "complete":
        raise ContractError("probe-refusal-envelope-required")
    return result


def normalize_refused_probe_log(
    payload: bytes | str,
    expected_run: str,
    *,
    require_framing: bool = False,
) -> dict[str, Any]:
    outcome = detect_terminal(payload, expected_run, require_framing=require_framing)
    if outcome["status"] != "refused" or outcome.get("failure") not in CONTENT_FAILURES:
        raise ContractError("probe-refusal-envelope-failure-refused")
    return _normalize(payload, require_framing=require_framing)


def canonical_json(value: dict[str, Any]) -> bytes:
    payload = json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    if len(payload) > MAX_LOG_BYTES:
        raise ContractError("probe-envelope-size-refused")
    return payload + b"\n"


def write_exclusive(path: Path, payload: bytes, directory_fd: int | None = None,
                    directory_device: int | None = None,
                    directory_inode: int | None = None,
                    path_only_test: bool = False) -> None:
    if not _absolute_stable(path) or path.name in {"", ".", ".."}:
        raise ContractError("probe-output-path-refused")
    parent_fd = fd = -1
    close_parent = False
    try:
        if directory_fd is None:
            if not path_only_test:
                raise ContractError("probe-output-descriptor-bound-required")
            info = os.lstat(path.parent)
            if stat.S_ISLNK(info.st_mode) or not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
                raise ContractError("probe-output-parent-refused")
            parent_fd = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
            close_parent = True
        else:
            if directory_device is None or directory_inode is None or directory_fd < 3:
                raise ContractError("probe-output-directory-identity-refused")
            parent_fd = directory_fd
            held = os.fstat(parent_fd)
            descriptor_parent = _descriptor_anchored(path.parent)
            if descriptor_parent and str(path.parent).split("/")[4] != str(directory_fd):
                raise ContractError("probe-output-directory-fd-mismatch")
            held_path = path.parent if descriptor_parent else Path(os.path.realpath(f"/proc/self/fd/{parent_fd}"))
            current = (os.stat(path.parent) if descriptor_parent and
                       _DESCRIPTOR_ROOT_EXACT.fullmatch(str(path.parent))
                       else os.lstat(path.parent))
            if (not stat.S_ISDIR(held.st_mode) or held.st_uid != os.getuid() or
                    stat.S_IMODE(held.st_mode) != 0o700 or
                    (held.st_dev, held.st_ino) != (directory_device, directory_inode) or
                    path.parent != held_path or stat.S_ISLNK(current.st_mode) or
                    not stat.S_ISDIR(current.st_mode) or current.st_uid != os.getuid() or
                    stat.S_IMODE(current.st_mode) != 0o700 or
                    (current.st_dev, current.st_ino) != (directory_device, directory_inode)):
                raise ContractError("probe-output-directory-identity-refused")
        fd = os.open(path.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), 0o600, dir_fd=parent_fd)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise ContractError("probe-output-write-refused")
            view = view[count:]
        os.fsync(fd)
        checked = os.fstat(fd)
        if not stat.S_ISREG(checked.st_mode) or checked.st_uid != os.getuid() or stat.S_IMODE(checked.st_mode) != 0o600 or checked.st_size != len(payload):
            raise ContractError("probe-output-identity-refused")
        if directory_fd is not None:
            held = os.fstat(parent_fd)
            current = os.lstat(path.parent)
            descriptor_parent = _descriptor_anchored(path.parent)
            if descriptor_parent and str(path.parent).split("/")[4] != str(directory_fd):
                raise ContractError("probe-output-directory-fd-mismatch")
            held_path = path.parent if descriptor_parent else Path(os.path.realpath(f"/proc/self/fd/{parent_fd}"))
            current = (os.stat(path.parent) if descriptor_parent and
                       _DESCRIPTOR_ROOT_EXACT.fullmatch(str(path.parent))
                       else os.lstat(path.parent))
            if (path.parent != held_path or
                    stat.S_ISLNK(current.st_mode) or
                    (held.st_dev, held.st_ino) != (directory_device, directory_inode) or
                    not stat.S_ISDIR(current.st_mode) or
                    current.st_uid != os.getuid() or stat.S_IMODE(current.st_mode) != 0o700 or
                    (current.st_dev, current.st_ino) != (directory_device, directory_inode)):
                raise ContractError("probe-output-directory-changed")
    except FileExistsError as error:
        raise ContractError("probe-output-collision-refused") from error
    except OSError as error:
        raise ContractError("probe-output-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0 and close_parent:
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
    parser.add_argument("--directory-fd", type=int)
    parser.add_argument("--directory-device", type=int)
    parser.add_argument("--directory-inode", type=int)
    parser.add_argument("--path-only-test", action="store_true",
                        help="allow pathname-only output for an offline unit test")
    parser.add_argument("--json-only-test", action="store_true",
                        help="allow unframed JSONL only for an offline validation test")
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)
    try:
        if args.json_only_test and (
                not args.validate_only or not args.terminal or
                args.refusal_envelope or args.publish_validated or
                args.output is not None):
            # This switch is an offline parser unit-test seam only.  Keeping
            # it terminal/validate-only means it cannot emit a native
            # envelope or reach any retained-evidence writer.
            raise ContractError("probe-json-only-test-terminal-validation-only")
        if args.publish_validated:
            if args.input is not None or args.terminal or args.refusal_envelope or not args.output:
                raise ContractError("probe-publication-mode-conflict-refused")
            payload = sys.stdin.buffer.read(MAX_LOG_BYTES + 1)
            if canonical_json(json.loads(payload.decode("ascii"))) != payload:
                raise ContractError("probe-publication-payload-not-canonical")
            write_exclusive(args.output, payload, args.directory_fd,
                            args.directory_device, args.directory_inode,
                            args.path_only_test)
            return 0
        if args.input is None:
            raise ContractError("probe-input-required")
        payload = contract._read_held_file(args.input, MAX_LOG_BYTES)
        if args.refusal_envelope:
            if args.expected_run is None or args.terminal:
                raise ContractError("probe-refusal-envelope-mode-conflict-refused")
            result = normalize_refused_probe_log(
                payload, args.expected_run,
                require_framing=not args.json_only_test,
            )
        elif args.terminal:
            result = detect_terminal(
                payload, args.expected_run,
                require_framing=not args.json_only_test,
            )
        else:
            if args.expected_run is not None:
                raise ContractError("probe-expected-run-mode-refused")
            result = normalize_probe_log(
                payload, require_framing=not args.json_only_test,
            )
        encoded = canonical_json(result)
        if args.output is not None:
            if args.validate_only:
                raise ContractError("probe-validation-output-conflict-refused")
            write_exclusive(args.output, encoded, args.directory_fd,
                            args.directory_device, args.directory_inode,
                            args.path_only_test)
        else:
            sys.stdout.buffer.write(encoded)
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, UnicodeError):
        print("land texture v7 normalization refused: bounded-contract-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
