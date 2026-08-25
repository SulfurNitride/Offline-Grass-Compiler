#!/usr/bin/env python3
"""Validate one bounded large-reference runtime refusal event.

Refusal records are deliberately separate from admission records.  A valid
record proves only that the plugin reached a named validation gate and refused
the capture; it never proves map access, attachment, or collision behavior.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import stat
import sys
from pathlib import Path
from typing import Any


SCHEMA = 3
EVENT = "large-ref-merge-refusal"
RUNTIME = "1.6.1170.0"
PHASE = "kDataLoaded-read-only-before-cell-attachment"
HASH_RE = re.compile(r"^[0-9a-f]{64}$")
WORLDSPACE_RE = re.compile(r"^[0-9A-F]{8}$")
CASES = {"stock-solitude", "fixture-order-a", "fixture-order-b"}
BASE_MASTERS = (
    "Skyrim.esm",
    "Update.esm",
    "Dawnguard.esm",
    "HearthFires.esm",
    "Dragonborn.esm",
)
FIXTURE_WORLDSPACE = "05000800"
LOGGER_PREFIX_RE = re.compile(
    r"^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}\] \[[A-Za-z]+\] (.*)$"
)
REASONS = {
    "environment-runtime-identity",
    "data-handler-unavailable",
    "data-handler-unreadable",
    "full-plugin-count-mismatch",
    "light-plugin-count-mismatch",
    "plugin-entry-unavailable",
    "plugin-entry-unreadable",
    "plugin-name-mismatch",
    "plugin-index-mismatch",
    "worldspace-unavailable",
    "worldspace-unreadable",
    "worldspace-form-id-mismatch",
    "fixture-cell-unavailable",
    "fixture-cell-unreadable",
    "fixture-cell-form-id-mismatch",
    "fixture-cell-runtime-data-unreadable",
    "fixture-cell-identity-mismatch",
    "large-ref-data-unreadable",
    "native-module-attestation-failed",
}
COUNT_REASONS = {"full-plugin-count-mismatch", "light-plugin-count-mismatch"}
INDEX_REASONS = {"plugin-entry-unavailable", "plugin-entry-unreadable", "plugin-name-mismatch", "plugin-index-mismatch"}
IDENTITY_ABSENT_REASON = "environment-runtime-identity"
MAX_DETAIL = 65535
NATIVE_MODULE_RELATION = "main-module-selected-proton-mapped-image-attested"
SELECTED_PROTON_PROFILE_ID = "ogc.selected-proton-10.0-5-input-v1"
SELECTED_PROTON_PROFILE_SHA256 = "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
NATIVE_MAPPED_IMAGE_STATUS = "not-established"


def expected_full_plugin_count(case_id: str) -> int:
    """Return the fail-closed full-plugin capacity for an attested case."""
    return len(BASE_MASTERS) if case_id == "stock-solitude" else len(BASE_MASTERS) + 3


class RefusalError(ValueError):
    pass


def _pairs_without_duplicates(pairs: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in pairs:
        if key in result:
            raise RefusalError("duplicate JSON key")
        result[key] = value
    return result


def _logger_json(line: str) -> Any | None:
    match = LOGGER_PREFIX_RE.fullmatch(line)
    if match is None:
        return None
    payload = match.group(1)
    if not payload.startswith("{"):
        return None
    try:
        value = json.loads(payload, object_pairs_hook=_pairs_without_duplicates)
    except json.JSONDecodeError:
        return None
    return value if isinstance(value, dict) else None


def _records_from_bytes(content: bytes, *, allow_normalized: bool = False) -> list[dict[str, Any]]:
    records: list[dict[str, Any]] = []
    for line in content.decode("utf-8", errors="strict").splitlines():
        value = _logger_json(line)
        if value is None and allow_normalized and line.startswith("{"):
            try:
                normalized = json.loads(line, object_pairs_hook=_pairs_without_duplicates)
            except json.JSONDecodeError:
                normalized = None
            value = normalized if isinstance(normalized, dict) else None
        if value is not None and value.get("event") == EVENT:
            records.append(value)
    return records


def _require_keys(value: dict[str, Any], expected: set[str], label: str) -> None:
    if set(value) != expected:
        raise RefusalError(f"{label} keys do not match refusal schema")


def _bounded_int(value: Any, label: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= MAX_DETAIL:
        raise RefusalError(f"{label} is not a bounded integer")
    return value


def validate_record(
    record: dict[str, Any],
    *,
    expected_exe: str | None = None,
    expected_address_library: str | None = None,
    expected_target_input: str | None = None,
    expected_case: str | None = None,
    expected_worldspace: str | None = None,
    expected_profile_id: str | None = None,
    expected_profile_sha256: str | None = None,
) -> dict[str, Any]:
    required = {"schema", "event", "status", "reason", "runtime", "phase"}
    identity = {
        "executable_sha256", "address_library_sha256", "target_input_sha256",
        "case_id", "worldspace_form_id",
    }
    detail = {"expected_count", "observed_count"}
    index_detail = {"expected_index", "observed_index"}
    native_relation = {
        "native_module_relation", "selected_proton_profile_id",
        "selected_proton_profile_sha256", "native_mapped_image_status",
    }
    allowed = required | identity | detail | index_detail | native_relation
    if not required.issubset(record) or not set(record).issubset(allowed):
        raise RefusalError("refusal keys do not match refusal schema")
    if (isinstance(record["schema"], bool) or not isinstance(record["schema"], int) or
            record["schema"] != SCHEMA or record["event"] != EVENT):
        raise RefusalError("refusal schema/event mismatch")
    if record["status"] != "blocked" or record["runtime"] != RUNTIME or record["phase"] != PHASE:
        raise RefusalError("refusal status/runtime/phase mismatch")
    reason = record["reason"]
    if not isinstance(reason, str) or reason not in REASONS:
        raise RefusalError("refusal reason is not a closed enum value")
    present_identity = set(record) & identity
    if reason == IDENTITY_ABSENT_REASON:
        if present_identity:
            raise RefusalError("environment refusal must omit all identity fields")
    elif present_identity != identity:
        raise RefusalError("structured refusal must carry complete attested identities")
    present_native = set(record) & native_relation
    if reason == "native-module-attestation-failed":
        if present_identity != identity or present_native != native_relation or \
                record["native_module_relation"] != "not-established" or \
                record["selected_proton_profile_id"] != SELECTED_PROTON_PROFILE_ID:
            raise RefusalError("native module refusal must carry explicit unestablished relation")
        if (expected_profile_id is not None and
                record["selected_proton_profile_id"] != expected_profile_id):
            raise RefusalError("native module refusal profile identifier mismatch")
        if (record["selected_proton_profile_sha256"] != SELECTED_PROTON_PROFILE_SHA256 or
                (expected_profile_sha256 is not None and
                 record["selected_proton_profile_sha256"] != expected_profile_sha256) or
                record["native_mapped_image_status"] != NATIVE_MAPPED_IMAGE_STATUS):
            raise RefusalError("native module refusal profile/status is not exact")
    elif present_native:
        raise RefusalError("native module relation is not valid for this refusal")
    if present_identity:
        for key, expected in (
            ("executable_sha256", expected_exe),
            ("address_library_sha256", expected_address_library),
            ("target_input_sha256", expected_target_input),
        ):
            value = record[key]
            if not isinstance(value, str) or not HASH_RE.fullmatch(value):
                raise RefusalError(f"{key} is not lowercase SHA-256")
            if expected is not None and value != expected:
                raise RefusalError(f"{key} does not match expected identity")
        case_id = record["case_id"]
        if not isinstance(case_id, str) or case_id not in CASES:
            raise RefusalError("case_id is not allowlisted")
        if expected_case is not None and case_id != expected_case:
            raise RefusalError("case_id does not match expected case")
        worldspace = record["worldspace_form_id"]
        if not isinstance(worldspace, str) or not WORLDSPACE_RE.fullmatch(worldspace):
            raise RefusalError("worldspace_form_id is not uppercase eight-digit FormID")
        expected_case_worldspace = (
            "00037EDF" if case_id == "stock-solitude" else FIXTURE_WORLDSPACE
        )
        if worldspace != expected_case_worldspace:
            raise RefusalError("worldspace_form_id is not the case target")
        if expected_worldspace is not None and worldspace != expected_worldspace:
            raise RefusalError("worldspace_form_id does not match expected target")
    present_detail = set(record) & detail
    present_index = set(record) & index_detail
    if present_detail and present_detail != detail:
        raise RefusalError("refusal count detail must contain expected and observed")
    if present_index and present_index != index_detail:
        raise RefusalError("refusal index detail must contain expected and observed")
    if present_detail and reason not in COUNT_REASONS:
        raise RefusalError("count detail is not valid for this refusal reason")
    if present_index and reason not in INDEX_REASONS:
        raise RefusalError("index detail is not valid for this refusal reason")
    if reason in COUNT_REASONS and not present_detail:
        raise RefusalError("count refusal is missing bounded details")
    if reason in INDEX_REASONS and not present_index:
        raise RefusalError("plugin refusal is missing bounded index details")
    for key in detail | index_detail:
        if key in record:
            _bounded_int(record[key], key)
    if present_identity and reason == "full-plugin-count-mismatch":
        case_id = record["case_id"]
        if record["expected_count"] != expected_full_plugin_count(case_id):
            raise RefusalError("full-plugin count expectation does not match case contract")
    if present_identity and reason == "light-plugin-count-mismatch":
        if record["expected_count"] != 0:
            raise RefusalError("light-plugin count expectation is not zero")
    return record


def _read_regular_at(directory_fd: int, name: str, expected_device: int | None, expected_inode: int | None) -> bytes:
    if not hasattr(os, "O_NOFOLLOW") or not hasattr(os, "O_DIRECTORY"):
        raise RefusalError("safe descriptor APIs are unavailable")
    directory_info = os.fstat(directory_fd)
    if not stat.S_ISDIR(directory_info.st_mode):
        raise RefusalError("refusal descriptor is not a directory")
    if ((expected_device is not None and directory_info.st_dev != expected_device) or
            (expected_inode is not None and directory_info.st_ino != expected_inode)):
        raise RefusalError("refusal directory identity changed")
    try:
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW, dir_fd=directory_fd)
    except OSError as error:
        raise RefusalError("refusal log cannot be opened safely") from error
    try:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > 16 * 1024 * 1024:
            raise RefusalError("refusal log is not a bounded regular file")
        chunks: list[bytes] = []
        remaining = info.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise RefusalError("refusal log ended during bounded read")
            chunks.append(chunk)
            remaining -= len(chunk)
        if os.fstat(fd).st_size != info.st_size:
            raise RefusalError("refusal log changed during bounded read")
        return b"".join(chunks)
    finally:
        os.close(fd)


def discover(path: Path, **kwargs: str | None) -> dict[str, Any]:
    if not path.is_file() or path.is_symlink():
        raise RefusalError("refusal log is not a regular file")
    records = _records_from_bytes(path.read_bytes())
    if len(records) != 1:
        raise RefusalError(f"expected exactly one refusal event, found {len(records)}")
    return validate_record(records[0], **kwargs)


def discover_fd(directory_fd: int, *, expected_device: int | None = None,
                expected_inode: int | None = None, **kwargs: str | None) -> dict[str, Any]:
    records = _records_from_bytes(
        _read_regular_at(directory_fd, "refusal.jsonl", expected_device, expected_inode),
        allow_normalized=True,
    )
    if len(records) != 1:
        raise RefusalError(f"expected exactly one refusal event, found {len(records)}")
    return validate_record(records[0], **kwargs)


def validate_open_fd(file_fd: int, **kwargs: str | None) -> dict[str, Any]:
    info = os.fstat(file_fd)
    if not stat.S_ISREG(info.st_mode) or info.st_size > 16 * 1024 * 1024:
        raise RefusalError("refusal descriptor is not a bounded regular file")
    os.lseek(file_fd, 0, os.SEEK_SET)
    chunks: list[bytes] = []
    remaining = info.st_size
    while remaining:
        chunk = os.read(file_fd, min(1024 * 1024, remaining))
        if not chunk:
            raise RefusalError("refusal descriptor ended during bounded read")
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.fstat(file_fd).st_size != info.st_size:
        raise RefusalError("refusal descriptor changed during bounded read")
    records = _records_from_bytes(b"".join(chunks), allow_normalized=True)
    if len(records) != 1:
        raise RefusalError(f"expected exactly one refusal event, found {len(records)}")
    return validate_record(records[0], **kwargs)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("log", type=Path, nargs="?")
    parser.add_argument("--refusal-fd", type=int)
    parser.add_argument("--log-fd", type=int)
    parser.add_argument("--capture-device", type=int)
    parser.add_argument("--capture-inode", type=int)
    parser.add_argument("--expected-exe-sha256")
    parser.add_argument("--expected-address-library-sha256")
    parser.add_argument("--expected-target-input-sha256")
    parser.add_argument("--expected-case")
    parser.add_argument("--expected-worldspace")
    parser.add_argument("--expected-module-size", type=int)
    parser.add_argument("--expected-profile-id")
    parser.add_argument("--expected-profile-sha256")
    args = parser.parse_args(argv)
    kwargs = {
        "expected_exe": args.expected_exe_sha256,
        "expected_address_library": args.expected_address_library_sha256,
        "expected_target_input": args.expected_target_input_sha256,
        "expected_case": args.expected_case,
        "expected_worldspace": args.expected_worldspace,
        "expected_profile_id": args.expected_profile_id,
        "expected_profile_sha256": args.expected_profile_sha256,
    }
    try:
        if args.refusal_fd is not None:
            validate_open_fd(args.refusal_fd, **kwargs)
        elif args.log_fd is not None:
            discover_fd(args.log_fd, expected_device=args.capture_device,
                        expected_inode=args.capture_inode, **kwargs)
        elif args.log is not None:
            discover(args.log, **kwargs)
        else:
            raise RefusalError("a refusal log path or held descriptor is required")
    except (RefusalError, OSError, UnicodeError) as error:
        print(f"refusal validation failed: {error}", file=sys.stderr)
        return 1
    print("large-ref refusal validated")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
