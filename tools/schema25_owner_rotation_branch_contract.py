#!/usr/bin/env python3
"""Static schema-25 branch-triad experiment contract.

This contract is deliberately a preflight artifact.  It defines the exact
future role/marker/fixture tuple and validates only public plan metadata.  It
does not read a capture, launch a process, patch a private asset, or promote a
converter.
"""

from __future__ import annotations

import hashlib
import json
import os
import pathlib
import stat
import sys
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
SPEC_PATH = TOOLS / "schema25_owner_rotation_branch_contract_spec.json"
CANONICAL_SPEC_SHA256 = "095cc0a4d5d1ccb4a7f5d12eed2a29df6c0c1bf117d59343ad553629a94a2084"
SELECTOR_SHA256 = "d16446d8ccb4ec4f48c82b69784e0ca1bec7e980dc7a537deeabbef30b6db567"
SELECTOR_RESULT_SHA256 = "a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b"
MAX_SPEC_BYTES = 32 * 1024
SCHEMA = 25
EVENT = "controlled-owner-rotation-branch-triad"
BRANCHES = ("m00", "m11", "m22")
ROLE_ORDER = (
    "20260826-schema25-m00-run-01", "20260826-schema25-m00-run-02", "20260826-schema25-m00-run-03",
    "20260826-schema25-m11-run-01", "20260826-schema25-m11-run-02", "20260826-schema25-m11-run-03",
    "20260826-schema25-m22-run-01", "20260826-schema25-m22-run-02", "20260826-schema25-m22-run-03",
    "20260826-schema25-pine05-control-01",
)


class ContractError(ValueError):
    pass


def _read_exact(fd: int, size: int) -> bytes:
    chunks: list[bytes] = []
    while size:
        chunk = os.read(fd, min(1024 * 1024, size))
        if not chunk:
            raise ContractError("spec-short-read")
        chunks.append(chunk)
        size -= len(chunk)
    if os.read(fd, 1):
        raise ContractError("spec-grew")
    return b"".join(chunks)


def _read_spec_bytes() -> bytes:
    parent_fd = fd = -1
    try:
        parent_fd = os.open(TOOLS, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        parent = os.fstat(parent_fd)
        if not stat.S_ISDIR(parent.st_mode) or parent.st_uid != os.getuid() or stat.S_IMODE(parent.st_mode) & 0o022:
            raise ContractError("spec-parent-refused")
        fd = os.open(SPEC_PATH.name, os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), dir_fd=parent_fd)
        before = os.fstat(fd)
        if not stat.S_ISREG(before.st_mode) or before.st_uid != os.getuid() or stat.S_IMODE(before.st_mode) & 0o022 or not 1 <= before.st_size <= MAX_SPEC_BYTES:
            raise ContractError("spec-identity-refused")
        payload = _read_exact(fd, before.st_size)
        after = os.fstat(fd)
        if (before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns, after.st_ctime_ns):
            raise ContractError("spec-held-replacement")
        entry = os.stat(SPEC_PATH.name, dir_fd=parent_fd, follow_symlinks=False)
        if (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, before.st_size) or stat.S_ISLNK(entry.st_mode):
            raise ContractError("spec-entry-changed")
        return payload
    except OSError as error:
        raise ContractError("spec-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def _unique_json(payload: bytes) -> dict[str, Any]:
    def hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in pairs:
            if key in result:
                raise ContractError("spec-duplicate-key")
            result[key] = value
        return result
    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=hook)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ContractError("spec-json-refused") from error
    if not isinstance(value, dict):
        raise ContractError("spec-object-refused")
    return value


def _validate_spec(spec: dict[str, Any]) -> dict[str, Any]:
    expected = {"schema", "event", "capture_schema", "fixture", "role_order", "branches", "marker_by_branch", "matrix_by_branch", "candidate_family", "repetition_count", "control_last", "certificate_result_sha256", "selector_sha256", "selector_result_sha256", "private_inputs", "production_integration"}
    if set(spec) != expected or spec["schema"] != 1 or spec["event"] != EVENT or spec["capture_schema"] != SCHEMA or spec["fixture"] != "meshes/landscape/trees/treepineforest05.nif" or spec["role_order"] != list(ROLE_ORDER) or spec["branches"] != list(BRANCHES) or spec["repetition_count"] != 3 or spec["control_last"] is not True or spec["certificate_result_sha256"] != "9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff" or spec["selector_sha256"] != SELECTOR_SHA256 or spec["selector_result_sha256"] != SELECTOR_RESULT_SHA256 or spec["candidate_family"] != ["reciprocal-largest-diagonal", "inverse-scale-largest-diagonal", "standard-divide", "standard-final-only", "transposed-reciprocal", "global-negation", "reassociated-term"] or spec["private_inputs"] is not False or spec["production_integration"] is not False:
        raise ContractError("spec-contract-refused")
    markers = spec["marker_by_branch"]
    matrices = spec["matrix_by_branch"]
    if set(markers) != set(BRANCHES) or set(matrices) != set(BRANCHES):
        raise ContractError("branch-contract-refused")
    for branch in BRANCHES:
        if markers[branch] != f"verified-schema25-largest-diagonal-{branch}-owner-rotation" or not isinstance(matrices[branch], list) or len(matrices[branch]) != 9 or not all(isinstance(word, str) and len(word) == 10 and word.startswith("0x") for word in matrices[branch]):
            raise ContractError("branch-marker-or-matrix-refused")
    return spec


def load_spec() -> tuple[dict[str, Any], str]:
    payload = _read_spec_bytes()
    digest = hashlib.sha256(payload).hexdigest()
    if digest != CANONICAL_SPEC_SHA256:
        raise ContractError("spec-hash-refused")
    return _validate_spec(_unique_json(payload)), digest


def validate_plan(plan: dict[str, Any]) -> None:
    spec, _ = load_spec()
    if set(plan) != {"schema", "event", "roles", "control", "production_integration"} or plan["schema"] != SCHEMA or plan["event"] != EVENT or plan["production_integration"] is not False:
        raise ContractError("plan-contract-refused")
    if plan["roles"] != list(spec["role_order"][:9]) or plan["control"] != spec["role_order"][9]:
        raise ContractError("plan-role-order-refused")
    if len(set(plan["roles"])) != 9 or any("schema25" not in name or "run-" not in name for name in plan["roles"]):
        raise ContractError("plan-role-identity-refused")


def preflight() -> dict[str, Any]:
    spec, digest = load_spec()
    return {"schema": SCHEMA, "event": EVENT, "status": "schema25-contract-defined-native-prerequisite-pending", "role_count": len(spec["role_order"]), "repetition_count": spec["repetition_count"], "branches": list(BRANCHES), "control_last": True, "selector_result_sha256": SELECTOR_RESULT_SHA256, "spec_sha256": digest, "private_inputs": False, "production_integration": False}


def main() -> int:
    try:
        print(json.dumps(preflight(), sort_keys=True, separators=(",", ":")))
        return 0
    except (OSError, ContractError, ValueError, TypeError, KeyError):
        print("schema25 branch contract refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
