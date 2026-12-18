#!/usr/bin/env python3
"""Schema-8 loaded-code attestation contract.

This contract is intentionally independent from the v7 LAND experiment.  A
successful record proves only that the native probe safely read and hashed a
bounded executable span; it says nothing about TES::GetLandTexture semantics.
"""

from __future__ import annotations

import hashlib
import importlib.util
import json
import os
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
SPEC_PATH = Path(os.environ["F284B_SEALED_SPEC_PATH"]) if os.environ.get(
    "F284B_SEALED_SPEC_PATH") else Path(__file__).with_name(
        "loaded_code_attestation_experiment_v8_spec.json")
SCHEMA = 8
EVENT = "loaded-code-attestation-experiment-v8"
CONTRACT = "ogc-loaded-code-attestation-staging-v1"
MODE = "loaded-code-attestation-v8"
TERMINAL_EVENT = "loaded-code-attestation-terminal-v8"
ENVELOPE_EVENT = "loaded-code-attestation-envelope-v8"
ROLE = "loaded-code-01"
RUN_ID = ROLE
REPETITION = 1
RUNTIME_TARGET = "1.6.1170.0"
ARTIFACT_ID = "ogc-loaded-code-attestation-probe-v1"
# This is a stable contract identity, deliberately not the SHA-256 of the
# plugin file. The future runner authenticates that file externally and puts
# its exact digest in the envelope; embedding a file hash in the file itself
# would be recursive and unsatisfiable after every rebuild.
ARTIFACT_CONTRACT_SHA256 = "959ef846e388f9c4424778fa80856dc075540fb4ad6687dfdaaaa7cdf384bf1d"
TARGET_RVA = 0x1A0450
TARGET_SIZE = 349
TARGET_END_RVA = TARGET_RVA + TARGET_SIZE - 1
DISK_SHA256 = "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e"
IMAGE_SHA256 = "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
ADDRESS_LIBRARY_SIZE = 795129
ADDRESS_LIBRARY_ID = 13348
ADJACENT_ADDRESS_LIBRARY_ID = 13349
ADJACENT_RVA = 0x1A05C0
MANIFEST_SHA256 = "b2c3185b09cf6b39c3a18d8f45eec9b5eae5d12e7216eb5025e55f1b56da6833"
MAX_SPEC_BYTES = 32 * 1024
MAX_LOG_BYTES = 64 * 1024

REGION_CLASSES = ("committed-readable-executable", "unreadable", "refused")
RESULTS = ("match", "mismatch", "unreadable", "refused")
FAILURES = (
    "", "contract-refused", "role-refused", "repetition-refused",
    "module-unavailable", "pe-header-refused", "range-overflow-refused",
    "range-not-executable", "range-unreadable", "hash-refused",
    "attestation-internal-refused",
)


class ContractError(ValueError):
    pass


def _unique_json(payload: bytes, label: str) -> Any:
    if len(payload) > MAX_SPEC_BYTES:
        raise ContractError(f"{label}-size-refused")

    def pairs(items: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in items:
            if key in result:
                raise ContractError(f"{label}-duplicate-key")
            result[key] = value
        return result

    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=pairs)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise ContractError(f"{label}-json-refused") from exc
    return value


def _canonical_without_hash(value: dict[str, Any]) -> bytes:
    body = dict(value)
    body.pop("spec_sha256", None)
    return json.dumps(body, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def _hex(value: Any, label: str) -> None:
    if not isinstance(value, str) or len(value) != 64 or any(char not in "0123456789abcdef" for char in value):
        raise ContractError(f"{label}-refused")


def _spec(value: Any) -> dict[str, Any]:
    fields = {
        "spec_sha256", "schema", "event", "contract", "mode", "role",
        "repetition", "runtime_target", "target", "artifact_binding",
        "input_binding", "framing", "failure_domain", "evidence",
    }
    if not isinstance(value, dict) or set(value) != fields:
        raise ContractError("v8-spec-fields-refused")
    _hex(value.get("spec_sha256"), "v8-spec-hash")
    if hashlib.sha256(_canonical_without_hash(value)).hexdigest() != value["spec_sha256"]:
        raise ContractError("v8-spec-hash-refused")
    if (value["schema"], value["event"], value["contract"], value["mode"],
            value["role"], value["repetition"], value["runtime_target"]) != (
                SCHEMA, EVENT, CONTRACT, MODE, ROLE, REPETITION, RUNTIME_TARGET):
        raise ContractError("v8-spec-identity-refused")
    target = value["target"]
    if not isinstance(target, dict) or set(target) != {"address_library_id", "rva", "size", "end_rva", "adjacent_id", "adjacent_rva"}:
        raise ContractError("v8-target-fields-refused")
    if target != {"address_library_id": ADDRESS_LIBRARY_ID, "rva": TARGET_RVA,
                  "size": TARGET_SIZE, "end_rva": TARGET_END_RVA,
                  "adjacent_id": ADJACENT_ADDRESS_LIBRARY_ID, "adjacent_rva": ADJACENT_RVA}:
        raise ContractError("v8-target-refused")
    binding = value["artifact_binding"]
    if not isinstance(binding, dict) or set(binding) != {"artifact_id", "artifact_contract_sha256"}:
        raise ContractError("v8-artifact-fields-refused")
    if binding != {"artifact_id": ARTIFACT_ID, "artifact_contract_sha256": ARTIFACT_CONTRACT_SHA256}:
        raise ContractError("v8-artifact-refused")
    inputs = value["input_binding"]
    if not isinstance(inputs, dict) or set(inputs) != {"image_sha256", "address_library_sha256", "disk_interval_sha256"}:
        raise ContractError("v8-input-fields-refused")
    if inputs != {"image_sha256": IMAGE_SHA256, "address_library_sha256": ADDRESS_LIBRARY_SHA256, "disk_interval_sha256": DISK_SHA256}:
        raise ContractError("v8-input-refused")
    framing = value["framing"]
    if not isinstance(framing, dict) or set(framing) != {"active_line", "admitted_line", "requires_lf", "allows_crlf"}:
        raise ContractError("v8-framing-fields-refused")
    if framing != {"active_line": "Loaded-code attestation v8 active: runtime=1.6.1170.0 contract=ogc-loaded-code-attestation-staging-v1 artifact=ogc-loaded-code-attestation-probe-v1 size=349 role=loaded-code-01", "admitted_line": "Loaded-code attestation v8 admitted: role=loaded-code-01 repetition=1", "requires_lf": True, "allows_crlf": True}:
        raise ContractError("v8-framing-refused")
    if value["failure_domain"] != list(FAILURES[1:]):
        raise ContractError("v8-failure-domain-refused")
    evidence = value["evidence"]
    if not isinstance(evidence, dict) or set(evidence) != {"commonlib_commit", "commonlib_location", "windows_api_evidence"}:
        raise ContractError("v8-evidence-fields-refused")
    return value


def load_spec() -> tuple[dict[str, Any], str]:
    raw = _spec(_unique_json(SPEC_PATH.read_bytes(), "v8-spec"))
    return raw, raw["spec_sha256"]


def validate_spec() -> dict[str, Any]:
    return load_spec()[0]


def validate_record(record: Any, *, envelope: bool = False) -> dict[str, Any]:
    terminal_fields = {
        "schema", "event", "mode", "contract", "run_id", "role", "repetition",
        "native_execution", "runtime_target", "artifact_id", "artifact_contract_sha256",
        "target_rva", "target_size", "expected_disk_sha256", "observed_loaded_sha256",
        "region_class", "result", "status", "failure", "observation_count",
    }
    fields = terminal_fields | ({"evidence_origin", "authenticated_plugin_sha256"} if envelope else set())
    if not isinstance(record, dict) or set(record) != fields:
        raise ContractError("v8-record-fields-refused")
    expected_event = ENVELOPE_EVENT if envelope else TERMINAL_EVENT
    if record["schema"] != SCHEMA or record["event"] != expected_event or record["mode"] != MODE or record["contract"] != CONTRACT:
        raise ContractError("v8-record-identity-refused")
    if (record["run_id"], record["role"], record["repetition"], record["runtime_target"]) != (RUN_ID, ROLE, REPETITION, RUNTIME_TARGET):
        raise ContractError("v8-record-role-refused")
    if record["native_execution"] is not True or record["artifact_id"] != ARTIFACT_ID or record["artifact_contract_sha256"] != ARTIFACT_CONTRACT_SHA256:
        raise ContractError("v8-record-artifact-refused")
    if record["target_rva"] != TARGET_RVA or record["target_size"] != TARGET_SIZE or record["expected_disk_sha256"] != DISK_SHA256:
        raise ContractError("v8-record-target-refused")
    region, result, status, failure, count, observed = (record[key] for key in ("region_class", "result", "status", "failure", "observation_count", "observed_loaded_sha256"))
    if region not in REGION_CLASSES or result not in RESULTS or status not in {"complete", "refused"} or failure not in FAILURES or isinstance(count, bool) or count not in {0, 1}:
        raise ContractError("v8-record-value-refused")
    if result in {"match", "mismatch"}:
        if status != "complete" or region != "committed-readable-executable" or failure != "" or count != 1:
            raise ContractError("v8-record-success-refused")
        _hex(observed, "v8-observed-hash")
        if observed == DISK_SHA256 and result != "match":
            raise ContractError("v8-record-match-refused")
        if observed != DISK_SHA256 and result != "mismatch":
            raise ContractError("v8-record-mismatch-refused")
    else:
        if status != "refused" or observed is not None or count != 0 or result == "match":
            raise ContractError("v8-record-refusal-refused")
        if failure == "" or region == "committed-readable-executable":
            raise ContractError("v8-record-failure-refused")
    if envelope:
        if record["evidence_origin"] != "authenticated-loaded-code-runner":
            raise ContractError("v8-envelope-origin-refused")
        _hex(record["authenticated_plugin_sha256"], "v8-authenticated-plugin-hash")
    return record
