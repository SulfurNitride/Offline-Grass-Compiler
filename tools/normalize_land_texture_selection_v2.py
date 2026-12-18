#!/usr/bin/env python3
"""Normalize one held native LAND-selection probe log.

This module is deliberately a private-log boundary. It extracts only
allow-listed v2 observation and terminal events from a bounded mixed logger
stream, discards unrelated text/JSON and logger prefixes, and returns a
path-free canonical envelope. Probe-looking malformed or wrong-version lines
are refused. It does not launch a process, read a game installation, infer an
engine rule, or publish evidence.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import sys
from typing import Any, Iterable
from types import MappingProxyType

try:
    import land_texture_selection_experiment_v2 as contract
except ModuleNotFoundError:
    import importlib.util

    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v2",
        Path(__file__).with_name("land_texture_selection_experiment_v2.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("v2 land texture contract is unavailable")
    contract = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(contract)


ContractError = contract.ContractError
SCHEMA = contract.OBSERVATION_SCHEMA
CONTRACT = contract.CONTRACT
OBSERVATION_EVENT = contract.OBSERVATION_EVENT
TERMINAL_EVENT = "land-texture-observation-terminal-v2"
ENVELOPE_EVENT = "land-texture-observation-envelope-v2"
COMBINED_EVENT = "land-texture-observation-combined-v2"
NATIVE_ORIGIN = "native-held-observation"
MAX_LOG_BYTES = 256 * 1024
MAX_LINES = 128
MAX_PREFIX_BYTES = 512
RUN_PATTERN = re.compile(r"run-(0[1-3])\Z")
PROBE_STATUS_PREFIX = "LAND texture v2 probe "
PROBE_EVENT_MARKERS = (
    PROBE_STATUS_PREFIX,
    "land-texture-observation",
    "land-texture-selection",
)
PROBE_ACTIVE_STATUS = re.compile(
    r"LAND texture v2 probe active: runtime=1\.6\.1170\.0 "
    r"contract=ogc-land-texture-selection-staging-v2 "
    r"artifact=ogc-land-texture-selection-plugin-v2 size=120978 "
    r"run=run-0[1-3]\Z"
)
PROBE_STATUS_LINES = frozenset({
    "LAND texture v2 probe admitted lifecycle gate; waiting for main menu",
})
REFUSAL_PATTERN = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+){0,7}\Z")
_FIXTURE_INDEXES = range(14)
# The fixture's index 11 is deliberately the missing-LAND case.  AdmitFixture
# only resolves LAND for the other 13 cells, including the index-13 neighbor.
_LAND_FAILURE_INDEXES = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13)
_RECORD_RESOLUTION_KINDS = ("lookup", "type", "local-id", "owner", "override")
FIXTURE_ADMISSION_FAILURES = frozenset({
    "fixture-admission-internal-refused",
    "fixture-plugin-handler-refused",
    "fixture-plugin-lookup-refused",
    "fixture-plugin-identity-refused",
    "fixture-plugin-list-refused",
    "fixture-plugin-multiplicity-refused",
    "fixture-plugin-index-refused",
    "fixture-contract-refused",
    *{
        f"fixture-worldspace-{kind}-refused"
        for kind in _RECORD_RESOLUTION_KINDS
    },
    *{
        f"fixture-texture-{label}-{kind}-refused"
        for label in ("k0", "k1", "k2")
        for kind in _RECORD_RESOLUTION_KINDS
    },
    *{
        f"fixture-cell-{index:02d}-{resolution}-refused"
        for index in _FIXTURE_INDEXES
        for resolution in _RECORD_RESOLUTION_KINDS
    },
    *{
        f"fixture-cell-{index:02d}-{kind}-refused"
        for index in _FIXTURE_INDEXES
        for kind in ("coordinates", "exterior")
    },
    *{
        f"fixture-land-{index:02d}-{resolution}-refused"
        for index in _LAND_FAILURE_INDEXES
        for resolution in _RECORD_RESOLUTION_KINDS
    },
    *{
        f"fixture-land-{index:02d}-parent-refused"
        for index in _LAND_FAILURE_INDEXES
    },
})
# These generic codes are retained solely for the explicit digest-bound
# historical API below.  They are intentionally absent from the default live
# refusal set, because no current producer path can emit either generic code.
HISTORICAL_FIXTURE_ADMISSION_FAILURES = frozenset({
    "fixture-admission-refused",
    "fixture-worldspace-refused",
})
# Only these two retained raw-log byte identities are trusted for historical
# compatibility.  The tuple fixes the expected failure and run; a caller
# cannot authenticate an arbitrary self-hashed payload by supplying its own
# digest or expected metadata.
HISTORICAL_TERMINAL_PROVENANCE = MappingProxyType({
    "d25765914032c6f34f0828050ec274714e23fd1789ca7a9565544530c6ba99da":
        ("fixture-admission-refused", "run-01"),
    "1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11":
        ("fixture-worldspace-refused", "run-01"),
})
# Native probe terminal failures are a closed vocabulary.  Keeping the
# existing non-admission codes here preserves typed failures from earlier
# probe builds while refusing arbitrary caller-provided strings.
REFUSAL_FAILURES = frozenset({
    "allocation-failure",
    "center-on-cell-refused",
    "probe-exception",
    "publication-failure",
    "task-budget-timeout",
    "task-interface-unavailable",
    "tes-singleton-unavailable",
    "ui-singleton-unavailable",
    "unexpected-texture-pointer",
}) | FIXTURE_ADMISSION_FAILURES


def _is_probe_namespace(value: str) -> bool:
    return any(marker in value for marker in PROBE_EVENT_MARKERS)


def _discard_or_refuse_probe_text(line: str) -> bool:
    """Discard unrelated logger text, refusing ambiguous probe-looking text."""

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
    """Extract one probe JSON object and discard unrelated logger lines."""

    if not isinstance(line, str) or not line:
        raise ContractError("probe-log-line-refused")
    try:
        if len(line.encode("ascii")) > MAX_LOG_BYTES:
            raise ContractError("probe-log-line-refused")
    except UnicodeEncodeError as error:
        raise ContractError("probe-log-encoding-refused") from error
    if _discard_or_refuse_probe_text(line):
        return None
    start = line.find("{")
    if start < 0 or start > MAX_PREFIX_BYTES:
        if _is_probe_namespace(line):
            raise ContractError("probe-log-prefix-refused")
        return None
    try:
        decoder = json.JSONDecoder(object_pairs_hook=_unique_pairs)
        value, end = decoder.raw_decode(line[start:])
    except (ContractError, UnicodeDecodeError, json.JSONDecodeError) as error:
        if _is_probe_namespace(line):
            raise ContractError("probe-log-json-refused") from error
        return None
    if line[start + end:].strip():
        if _is_probe_namespace(line):
            raise ContractError("probe-log-trailing-data-refused")
        return None
    if not isinstance(value, dict):
        if _is_probe_namespace(line):
            raise ContractError("probe-log-object-refused")
        return None
    event = value.get("event")
    if event == OBSERVATION_EVENT or event == TERMINAL_EVENT:
        return value
    if isinstance(event, str) and _is_probe_namespace(event):
        raise ContractError("probe-event-version-refused")
    if _is_probe_namespace(line):
        raise ContractError("probe-namespace-json-refused")
    return None


def _unique_pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise ContractError("probe-log-duplicate-key")
        result[key] = value
    return result


def _terminal(record: dict[str, Any], spec: dict[str, Any]) -> tuple[str, int]:
    expected = {
        "schema", "event", "contract", "runtime_target", "fixture_sha256",
        "artifact_id", "artifact_sha256", "run_id", "role", "repetition",
        "status", "observation_count", "native_execution",
    }
    if set(record) != expected:
        raise ContractError("probe-terminal-fields-refused")
    binding = spec["artifact_binding"]
    if (
        record["schema"] != SCHEMA
        or record["event"] != TERMINAL_EVENT
        or record["contract"] != CONTRACT
        or record["runtime_target"] != spec["runtime_target_label"]
        or record["fixture_sha256"] != spec["fixture_sha256"]
        or record["artifact_id"] != binding["artifact_id"]
        or record["artifact_sha256"] != binding["artifact_sha256"]
        or record["status"] != "complete"
        or record["observation_count"] != 25
        or record["native_execution"] is not True
    ):
        raise ContractError("probe-terminal-identity-refused")
    run_id = record["run_id"]
    role = record["role"]
    if (
        not isinstance(run_id, str)
        or not RUN_PATTERN.fullmatch(run_id)
        or role != run_id
    ):
        raise ContractError("probe-terminal-role-refused")
    repetition = record["repetition"]
    if (
        isinstance(repetition, bool)
        or not isinstance(repetition, int)
        or repetition != int(run_id[-2:])
    ):
        raise ContractError("probe-terminal-repetition-refused")
    return run_id, repetition


def _terminal_outcome(
    record: dict[str, Any],
    spec: dict[str, Any],
    accepted_refusals: frozenset[str],
) -> dict[str, Any]:
    """Validate either complete or typed refusal without leaking private fields."""

    if record.get("status") == "complete":
        run_id, repetition = _terminal(record, spec)
        return {"status": "complete", "run_id": run_id, "repetition": repetition}
    expected = {
        "schema", "event", "contract", "runtime_target", "fixture_sha256",
        "artifact_id", "artifact_sha256", "run_id", "role", "repetition",
        "status", "observation_count", "native_execution", "failure",
    }
    binding = spec["artifact_binding"]
    if (
        set(record) != expected
        or record["schema"] != SCHEMA
        or record["event"] != TERMINAL_EVENT
        or record["contract"] != CONTRACT
        or record["runtime_target"] != spec["runtime_target_label"]
        or record["fixture_sha256"] != spec["fixture_sha256"]
        or record["artifact_id"] != binding["artifact_id"]
        or record["artifact_sha256"] != binding["artifact_sha256"]
        or record["status"] != "refused"
        or record["observation_count"] != 0
        or record["native_execution"] is not True
    ):
        raise ContractError("probe-refusal-identity-refused")
    run_id = record["run_id"]
    repetition = record["repetition"]
    failure = record["failure"]
    if (
        not isinstance(run_id, str)
        or not RUN_PATTERN.fullmatch(run_id)
        or record["role"] != run_id
        or isinstance(repetition, bool)
        or not isinstance(repetition, int)
        or repetition != int(run_id[-2:])
        or not isinstance(failure, str)
        or not REFUSAL_PATTERN.fullmatch(failure)
        or failure not in accepted_refusals
        or len(failure) > 128
    ):
        raise ContractError("probe-refusal-fields-refused")
    return {"status": "refused", "run_id": run_id, "repetition": repetition, "failure": failure}


def _payload_bytes(payload: bytes | str) -> bytes:
    if isinstance(payload, str):
        try:
            payload = payload.encode("ascii")
        except UnicodeEncodeError as error:
            raise ContractError("probe-log-encoding-refused") from error
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("probe-log-size-refused")
    return payload


def _detect_terminal(
    payload: bytes,
    expected_run: str | None,
    accepted_refusals: frozenset[str],
) -> dict[str, Any]:
    """Validate one terminal using an explicitly supplied refusal set."""

    try:
        lines = payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        raise ContractError("probe-log-encoding-refused") from error
    if not lines or len(lines) > MAX_LINES:
        raise ContractError("probe-log-lines-refused")
    spec, _ = contract.load_spec()
    terminals: list[dict[str, Any]] = []
    observations = 0
    for line in lines:
        if not line.strip():
            continue
        record = _decode_json_line(line)
        if record is not None:
            if record.get("event") == TERMINAL_EVENT:
                terminals.append(record)
            elif record.get("event") == OBSERVATION_EVENT:
                observations += 1
    if len(terminals) != 1:
        raise ContractError("probe-terminal-count-refused")
    outcome = _terminal_outcome(terminals[0], spec, accepted_refusals)
    if outcome["status"] == "refused" and observations:
        raise ContractError("probe-refusal-observations-refused")
    if expected_run is not None and outcome["run_id"] != expected_run:
        raise ContractError("probe-terminal-role-refused")
    return outcome


def detect_terminal(payload: bytes | str, expected_run: str | None = None) -> dict[str, Any]:
    """Return one current producer terminal from a bounded mixed private log."""

    return _detect_terminal(
        _payload_bytes(payload), expected_run, REFUSAL_FAILURES
    )


def detect_historical_terminal(
    payload: bytes | str,
) -> dict[str, Any]:
    """Validate one explicitly pinned retained terminal from an older build.

    Historical generic refusal values are accepted only for one of the two
    documented retained raw-log byte identities, with failure and run fixed
    by the trusted map above.  This API is intentionally not used by the
    normal live CLI or runner.
    """

    raw_payload = _payload_bytes(payload)
    digest = hashlib.sha256(raw_payload).hexdigest()
    trusted = HISTORICAL_TERMINAL_PROVENANCE.get(digest)
    if trusted is None:
        raise ContractError("probe-historical-digest-refused")
    expected_failure, expected_run = trusted
    return _detect_terminal(
        raw_payload,
        expected_run,
        frozenset({expected_failure}),
    )


def _canonical_observations(
    records: list[dict[str, Any]],
    spec: dict[str, Any],
    run_id: str,
    repetition: int,
) -> list[dict[str, Any]]:
    expected: list[tuple[str, int, str, int]] = []
    for case in spec["cases"]:
        for point in range(len(case["request"]["points"])):
            expected.append((run_id, repetition, case["case_id"], point))
    seen: set[tuple[str, int, str, int]] = set()
    identities: list[tuple[str, int, str, int]] = []
    for record in records:
        identity = contract._validate_observation(record, spec)
        if identity[0] != run_id or identity[1] != repetition:
            raise ContractError("probe-observation-role-mixed")
        if identity in seen:
            raise ContractError("probe-observation-duplicate")
        seen.add(identity)
        identities.append(identity)
    if identities != expected or len(records) != 25:
        raise ContractError("probe-observation-order-or-coverage-refused")
    return records


def normalize_probe_log(payload: bytes | str) -> dict[str, Any]:
    """Return one canonical, path-free envelope for a complete native run."""

    spec, digest = contract.load_spec()
    if isinstance(payload, str):
        try:
            payload = payload.encode("ascii")
        except UnicodeEncodeError as error:
            raise ContractError("probe-log-encoding-refused") from error
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("probe-log-size-refused")
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as error:
        raise ContractError("probe-log-encoding-refused") from error
    lines = text.splitlines()
    if not lines or len(lines) > MAX_LINES:
        raise ContractError("probe-log-lines-refused")
    observations: list[dict[str, Any]] = []
    terminals: list[dict[str, Any]] = []
    terminal_position = -1
    for index, line in enumerate(lines):
        if not line.strip():
            continue
        record = _decode_json_line(line)
        if record is None:
            continue
        event = record.get("event")
        if event == OBSERVATION_EVENT:
            if terminal_position >= 0:
                raise ContractError("probe-observation-after-terminal-refused")
            observations.append(record)
        elif event == TERMINAL_EVENT:
            if terminals:
                raise ContractError("probe-terminal-duplicate")
            terminals.append(record)
            terminal_position = index
        else:
            raise ContractError("probe-log-event-refused")
    if len(terminals) != 1 or terminal_position < 0:
        raise ContractError("probe-terminal-missing-or-order-refused")
    run_id, repetition = _terminal(terminals[0], spec)
    observations = _canonical_observations(observations, spec, run_id, repetition)
    binding = spec["artifact_binding"]
    # Rebuild the envelope using only fields validated above.  In particular,
    # logger prefixes, paths, addresses, and any unrecognized private values
    # never cross this boundary.
    return {
        "schema": SCHEMA,
        "event": ENVELOPE_EVENT,
        "contract": CONTRACT,
        "evidence_origin": NATIVE_ORIGIN,
        "native_execution": True,
        "runtime_target": spec["runtime_target_label"],
        "fixture_sha256": digest,
        "artifact_id": binding["artifact_id"],
        "artifact_sha256": binding["artifact_sha256"],
        "run_id": run_id,
        "role": run_id,
        "repetition": repetition,
        "observation_count": len(observations),
        "observations": observations,
    }


def normalize_held_file(path: Path) -> dict[str, Any]:
    """Normalize a private owner-only file through the v2 held-file reader."""

    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise ContractError("probe-log-path-refused")
    payload = contract._read_held_file(path, MAX_LOG_BYTES)
    return normalize_probe_log(payload)


def combine_runs(envelopes: Iterable[dict[str, Any]]) -> dict[str, Any]:
    """Combine exactly the three canonical native envelopes in run order."""

    items: list[dict[str, Any]] = []
    for envelope in envelopes:
        if len(items) >= 3:
            raise ContractError("probe-run-count-refused")
        items.append(envelope)
    if len(items) != 3:
        raise ContractError("probe-run-count-refused")
    spec, digest = contract.load_spec()
    expected_runs = [f"run-{index:02d}" for index in range(1, 4)]
    if [item.get("run_id") for item in items] != expected_runs:
        raise ContractError("probe-run-order-refused")
    for index, item in enumerate(items, 1):
        if (
            set(item) != {
                "schema", "event", "contract", "evidence_origin",
                "native_execution", "runtime_target", "fixture_sha256",
                "artifact_id", "artifact_sha256", "run_id", "role",
                "repetition", "observation_count", "observations",
            }
            or item["schema"] != SCHEMA
            or item["event"] != ENVELOPE_EVENT
            or item["contract"] != CONTRACT
            or item["evidence_origin"] != NATIVE_ORIGIN
            or item["native_execution"] is not True
            or item["fixture_sha256"] != digest
            or item["run_id"] != item["role"]
            or item["repetition"] != index
            or item["observation_count"] != 25
            or not isinstance(item["observations"], list)
        ):
            raise ContractError("probe-run-envelope-refused")
        _canonical_observations(item["observations"], spec, item["run_id"], index)
    binding = spec["artifact_binding"]
    return {
        "schema": SCHEMA,
        "event": COMBINED_EVENT,
        "contract": CONTRACT,
        "evidence_origin": NATIVE_ORIGIN,
        "native_execution": True,
        "runtime_target": spec["runtime_target_label"],
        "fixture_sha256": digest,
        "artifact_id": binding["artifact_id"],
        "artifact_sha256": binding["artifact_sha256"],
        "run_count": 3,
        "observation_count": 75,
        "runs": items,
    }


def canonical_json(value: dict[str, Any]) -> bytes:
    payload = json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
    if len(payload.encode("ascii")) > MAX_LOG_BYTES:
        raise ContractError("probe-envelope-size-refused")
    return (payload + "\n").encode("ascii")


def _read_validated_payload(stream: Any) -> bytes:
    """Read one canonical payload for the separate publication boundary.

    Validation and path publication intentionally happen in different CLI
    modes.  This reader only accepts the exact canonical JSON bytes emitted by
    this module; it never interprets a caller's arbitrary JSON as evidence.
    """

    payload = stream.read(MAX_LOG_BYTES + 1)
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("probe-publication-payload-size-refused")
    try:
        text = payload.decode("ascii")
        decoder = json.JSONDecoder(object_pairs_hook=_unique_pairs)
        value, end = decoder.raw_decode(text)
    except (UnicodeDecodeError, json.JSONDecodeError, ContractError) as error:
        raise ContractError("probe-publication-payload-refused") from error
    if not isinstance(value, dict) or text[end:].strip() or canonical_json(value) != payload:
        raise ContractError("probe-publication-payload-not-canonical")
    return payload


def write_exclusive(path: Path, payload: bytes) -> None:
    """Publish one canonical result without following/replacing a pathname."""

    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise ContractError("probe-output-path-refused")
    if not path.name or path.name in {".", ".."} or "/" in path.name:
        raise ContractError("probe-output-name-refused")
    parent = path.parent
    parent_fd = -1
    fd = -1
    identity: tuple[int, int] | None = None
    complete = False
    try:
        parent_info = os.lstat(parent)
        if (
            stat.S_ISLNK(parent_info.st_mode)
            or not stat.S_ISDIR(parent_info.st_mode)
            or parent_info.st_uid != os.getuid()
            or stat.S_IMODE(parent_info.st_mode) & 0o022
        ):
            raise ContractError("probe-output-parent-refused")
        parent_fd = os.open(
            parent,
            os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
        )
        opened_parent = os.fstat(parent_fd)
        if (
            (opened_parent.st_dev, opened_parent.st_ino) !=
            (parent_info.st_dev, parent_info.st_ino)
            or stat.S_IMODE(opened_parent.st_mode) & 0o022
            or opened_parent.st_uid != os.getuid()
        ):
            raise ContractError("probe-output-parent-changed-refused")
        fd = os.open(
            path.name,
            os.O_WRONLY
            | os.O_CREAT
            | os.O_EXCL
            | os.O_CLOEXEC
            | getattr(os, "O_NOFOLLOW", 0),
            0o600,
            dir_fd=parent_fd,
        )
        created = os.fstat(fd)
        identity = (created.st_dev, created.st_ino)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise ContractError("probe-output-write-refused")
            view = view[count:]
        os.fsync(fd)
        info = os.fstat(fd)
        if (
            not stat.S_ISREG(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) != 0o600
            or info.st_size != len(payload)
        ):
            raise ContractError("probe-output-identity-refused")
        complete = True
    except FileExistsError as error:
        raise ContractError("probe-output-collision-refused") from error
    except OSError as error:
        raise ContractError("probe-output-open-refused") from error
    finally:
        if fd >= 0:
            try:
                os.close(fd)
            except OSError:
                pass
        if not complete and identity is not None and parent_fd >= 0:
            try:
                current = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
                if (
                    stat.S_ISREG(current.st_mode)
                    and (current.st_dev, current.st_ino) == identity
                ):
                    os.unlink(path.name, dir_fd=parent_fd)
            except OSError:
                pass
        if parent_fd >= 0:
            try:
                os.close(parent_fd)
            except OSError:
                pass


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path)
    parser.add_argument("--combine", action="store_true")
    parser.add_argument("--terminal", action="store_true")
    parser.add_argument(
        "--validate-only",
        action="store_true",
        help="validate and emit one canonical payload without writing a path",
    )
    parser.add_argument(
        "--publish-validated",
        action="store_true",
        help="publish canonical bytes from stdin using exclusive output creation",
    )
    parser.add_argument("--expected-run")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)
    try:
        if args.publish_validated:
            if (
                args.input is not None
                or args.combine
                or args.terminal
                or args.validate_only
                or args.expected_run is not None
                or args.output is None
            ):
                raise ContractError("probe-publication-mode-conflict-refused")
            write_exclusive(args.output, _read_validated_payload(sys.stdin.buffer))
            return 0
        if args.input is None:
            raise ContractError("probe-input-required")
        if args.terminal and args.combine:
            raise ContractError("probe-terminal-mode-conflict-refused")
        if args.terminal:
            result = detect_terminal(
                contract._read_held_file(args.input, MAX_LOG_BYTES), args.expected_run
            )
        elif args.combine:
            if not args.input.is_absolute() or args.input.resolve(strict=False) != args.input:
                raise ContractError("probe-run-input-list-path-refused")
            list_payload = contract._read_held_file(args.input, MAX_LOG_BYTES)
            try:
                path_lines = list_payload.decode("ascii").splitlines()
            except UnicodeDecodeError as error:
                raise ContractError("probe-run-input-list-encoding-refused") from error
            paths = [Path(item) for item in path_lines]
            if not paths:
                raise ContractError("probe-run-inputs-refused")
            result = combine_runs(normalize_held_file(path) for path in paths)
        else:
            result = normalize_held_file(args.input)
        payload = canonical_json(result)
        if args.validate_only:
            if args.output is not None:
                raise ContractError("probe-validation-output-conflict-refused")
            sys.stdout.buffer.write(payload)
            return 0
        if args.output is None:
            sys.stdout.buffer.write(payload)
        else:
            write_exclusive(args.output, payload)
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, MemoryError, OverflowError):
        print("land texture v2 probe normalization refused: bounded-contract-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
