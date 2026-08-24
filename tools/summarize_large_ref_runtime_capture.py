#!/usr/bin/env python3
"""Validate and compare bounded WRLD RNAM runtime-map diagnostics.

The tool consumes only the numeric JSON emitted by the diagnostic mode.  It
never resolves or reads plugin/game bytes and never treats a map as an
attachment or collision result.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path
from typing import Any


SCHEMA = 1
EVENT = "large-ref-merge-capture"
RUNTIME = "1.6.1170.0"
PHASE = "kDataLoaded-read-only-before-cell-attachment"
ALLOWED_CASES = {"stock-solitude", "fixture-order-a", "fixture-order-b"}
HASH_RE = re.compile(r"^[0-9a-f]{64}$")
WORLDSPACE_RE = re.compile(r"^[0-9A-F]{8}$")
MAX_BUCKETS = 8192
MAX_REVERSE = 65536
MAX_FORM_IDS = 262144
MAX_JSON_BYTES = 16 * 1024 * 1024


class CaptureError(ValueError):
    pass


def _load_record(path: Path) -> dict[str, Any]:
    if not path.is_file() or path.is_symlink():
        raise CaptureError("capture input must be a regular file")
    if path.stat().st_size > MAX_JSON_BYTES:
        raise CaptureError("capture input exceeds hard byte cap")
    records: list[dict[str, Any]] = []
    for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or not line.lstrip().startswith("{"):
            continue
        try:
            value = json.loads(line)
        except json.JSONDecodeError:
            continue
        if isinstance(value, dict) and value.get("event") == EVENT:
            records.append(value)
    if len(records) != 1:
        raise CaptureError(f"expected one {EVENT} record, found {len(records)}")
    return records[0]


def _require_keys(value: dict[str, Any], keys: set[str], label: str) -> None:
    if set(value) != keys:
        raise CaptureError(f"{label} keys do not match the schema")


def _cell(value: Any, label: str) -> tuple[int, int]:
    if (
        not isinstance(value, list)
        or len(value) != 2
        or any(not isinstance(item, int) or isinstance(item, bool) for item in value)
        or any(item < -32768 or item > 32767 for item in value)
    ):
        raise CaptureError(f"{label} is not a signed cell pair")
    return int(value[0]), int(value[1])


def _form_ids(value: Any, label: str) -> list[int]:
    if not isinstance(value, list) or len(value) > MAX_FORM_IDS:
        raise CaptureError(f"{label} exceeds the FormID cap")
    result: list[int] = []
    for item in value:
        if not isinstance(item, int) or isinstance(item, bool) or not 0 < item <= 0xFFFFFFFF:
            raise CaptureError(f"{label} contains an invalid FormID")
        result.append(item)
    return result


def _bucket(value: Any, label: str) -> tuple[tuple[int, int], list[int], int]:
    if not isinstance(value, dict):
        raise CaptureError(f"{label} is not an object")
    _require_keys(value, {"cell", "form_ids", "iteration"}, label)
    cell = _cell(value["cell"], f"{label}.cell")
    form_ids = _form_ids(value["form_ids"], f"{label}.form_ids")
    iteration = value["iteration"]
    if not isinstance(iteration, int) or isinstance(iteration, bool) or iteration < 0:
        raise CaptureError(f"{label}.iteration is invalid")
    return cell, form_ids, iteration


def _reverse(value: Any, label: str) -> tuple[int, tuple[int, int], int]:
    if not isinstance(value, dict):
        raise CaptureError(f"{label} is not an object")
    _require_keys(value, {"form_id", "containing_cell", "iteration"}, label)
    form_id = value["form_id"]
    if not isinstance(form_id, int) or isinstance(form_id, bool) or not 0 < form_id <= 0xFFFFFFFF:
        raise CaptureError(f"{label}.form_id is invalid")
    cell = _cell(value["containing_cell"], f"{label}.containing_cell")
    iteration = value["iteration"]
    if not isinstance(iteration, int) or isinstance(iteration, bool) or iteration < 0:
        raise CaptureError(f"{label}.iteration is invalid")
    return form_id, cell, iteration


def _validate_iteration(items: list[Any], label: str) -> None:
    iterations = [item[2] for item in items]
    if iterations != list(range(len(items))):
        raise CaptureError(f"{label} does not retain contiguous raw iteration order")


def _canonical_bucket_key(item: tuple[tuple[int, int], list[int], int]) -> tuple[Any, ...]:
    return item[0], item[1]


def _reject_duplicate_cells(
    items: list[tuple[tuple[int, int], list[int], int]], label: str
) -> None:
    cells = [item[0] for item in items]
    if len(cells) != len(set(cells)):
        raise CaptureError(f"{label} contains duplicate map keys")


def validate_record(
    record: dict[str, Any],
    *,
    expected_exe: str | None = None,
    expected_address_library: str | None = None,
    expected_plugin: str | None = None,
    expected_worldspace: str | None = None,
    allowed_forms: set[int] | None = None,
) -> dict[str, Any]:
    required = {
        "schema", "event", "status", "runtime", "phase", "executable_sha256",
        "address_library_sha256", "plugin_sha256", "case_id",
        "worldspace_form_id", "maps",
    }
    _require_keys(record, required, "capture")
    if record["schema"] != SCHEMA or record["event"] != EVENT or record["status"] != "ready":
        raise CaptureError("capture schema/event/status is not ready")
    if record["runtime"] != RUNTIME:
        raise CaptureError("capture runtime does not match 1.6.1170.0")
    if record["phase"] != PHASE:
        raise CaptureError("capture phase is not the pre-attachment read-only boundary")
    for key, expected in (
        ("executable_sha256", expected_exe),
        ("address_library_sha256", expected_address_library),
        ("plugin_sha256", expected_plugin),
    ):
        value = record[key]
        if not isinstance(value, str) or not HASH_RE.fullmatch(value):
            raise CaptureError(f"identity {key} is not a lowercase SHA-256")
        if expected is not None and value != expected:
            raise CaptureError(f"{key} does not match the expected identity")
    case_id = record["case_id"]
    if case_id not in ALLOWED_CASES:
        raise CaptureError("case_id is not allowlisted")
    worldspace = record["worldspace_form_id"]
    if not isinstance(worldspace, str) or not WORLDSPACE_RE.fullmatch(worldspace):
        raise CaptureError("worldspace_form_id is not uppercase eight-digit hex")
    if expected_worldspace is not None and worldspace != expected_worldspace:
        raise CaptureError("worldspace_form_id does not match the expected target")
    maps = record["maps"]
    if not isinstance(maps, dict):
        raise CaptureError("maps is not an object")
    _require_keys(maps, {"full", "reverse", "filtered"}, "maps")
    parsed: dict[str, Any] = {}
    total_form_ids = 0
    for map_name, limit in (("full", MAX_BUCKETS), ("filtered", MAX_BUCKETS)):
        value = maps[map_name]
        if not isinstance(value, dict):
            raise CaptureError(f"maps.{map_name} is not an object")
        _require_keys(value, {"iteration", "canonical"}, f"maps.{map_name}")
        raw_value = value["iteration"]
        canonical_value = value["canonical"]
        if not isinstance(raw_value, list) or not isinstance(canonical_value, list):
            raise CaptureError(f"maps.{map_name} order fields are not arrays")
        if len(raw_value) > limit or len(canonical_value) != len(raw_value):
            raise CaptureError(f"maps.{map_name} exceeds or changes its bucket bound")
        raw = [_bucket(item, f"maps.{map_name}.iteration[{i}]") for i, item in enumerate(raw_value)]
        canonical = [_bucket(item, f"maps.{map_name}.canonical[{i}]") for i, item in enumerate(canonical_value)]
        _validate_iteration(raw, f"maps.{map_name}.iteration")
        _reject_duplicate_cells(raw, f"maps.{map_name}.iteration")
        if [(item[0], item[1]) for item in canonical] != sorted(
            [(item[0], item[1]) for item in canonical]
        ):
            raise CaptureError(f"maps.{map_name}.canonical is not sorted")
        expected_canonical = sorted(raw, key=_canonical_bucket_key)
        if expected_canonical != canonical:
            raise CaptureError(f"maps.{map_name}.canonical does not match raw content")
        total_form_ids += sum(len(item[1]) for item in raw)
        parsed[map_name] = raw
    reverse = maps["reverse"]
    if not isinstance(reverse, dict):
        raise CaptureError("maps.reverse is not an object")
    _require_keys(reverse, {"iteration", "canonical"}, "maps.reverse")
    raw_reverse_value = reverse["iteration"]
    canonical_reverse_value = reverse["canonical"]
    if (
        not isinstance(raw_reverse_value, list)
        or not isinstance(canonical_reverse_value, list)
        or len(raw_reverse_value) > MAX_REVERSE
        or len(raw_reverse_value) != len(canonical_reverse_value)
    ):
        raise CaptureError("maps.reverse exceeds or changes its entry bound")
    raw_reverse = [_reverse(item, f"maps.reverse.iteration[{i}]") for i, item in enumerate(raw_reverse_value)]
    canonical_reverse = [_reverse(item, f"maps.reverse.canonical[{i}]") for i, item in enumerate(canonical_reverse_value)]
    _validate_iteration(raw_reverse, "maps.reverse.iteration")
    raw_reverse_ids = [item[0] for item in raw_reverse]
    if len(raw_reverse_ids) != len(set(raw_reverse_ids)):
        raise CaptureError("maps.reverse.iteration contains duplicate FormIDs")
    if [item[0] for item in canonical_reverse] != sorted(item[0] for item in canonical_reverse):
        raise CaptureError("maps.reverse.canonical is not sorted")
    if sorted(raw_reverse, key=lambda item: item[0]) != canonical_reverse:
        raise CaptureError("maps.reverse.canonical does not match raw content")
    parsed["reverse"] = raw_reverse
    total_form_ids += len(raw_reverse)
    if total_form_ids > MAX_FORM_IDS:
        raise CaptureError("total runtime FormID count exceeds cap")
    if allowed_forms is not None:
        observed = set()
        for cell, form_ids, _ in parsed["full"] + parsed["filtered"]:
            del cell
            observed.update(form_ids)
        observed.update(item[0] for item in parsed["reverse"])
        if not observed <= allowed_forms:
            raise CaptureError("capture contains a FormID outside the allowlist")
    canonical = {
        "full": [
            {"cell": list(item[0]), "form_ids": item[1], "iteration": item[2]}
            for item in sorted(parsed["full"], key=_canonical_bucket_key)
        ],
        "reverse": [
            {"form_id": item[0], "containing_cell": list(item[1]), "iteration": item[2]}
            for item in sorted(parsed["reverse"], key=lambda item: item[0])
        ],
        "filtered": [
            {"cell": list(item[0]), "form_ids": item[1], "iteration": item[2]}
            for item in sorted(parsed["filtered"], key=_canonical_bucket_key)
        ],
    }
    iteration = {
        "full": [{"cell": list(item[0]), "form_ids": item[1], "iteration": item[2]} for item in parsed["full"]],
        "reverse": [{"form_id": item[0], "containing_cell": list(item[1]), "iteration": item[2]} for item in parsed["reverse"]],
        "filtered": [{"cell": list(item[0]), "form_ids": item[1], "iteration": item[2]} for item in parsed["filtered"]],
    }
    return {
        "identity": {
            "runtime": record["runtime"],
            "executable_sha256": record["executable_sha256"],
            "address_library_sha256": record["address_library_sha256"],
            "plugin_sha256": record["plugin_sha256"],
            "case_id": case_id,
            "worldspace_form_id": worldspace,
        },
        "canonical": canonical,
        "iteration": iteration,
    }


def _digest(value: Any) -> str:
    return hashlib.sha256(
        json.dumps(value, sort_keys=True, separators=(",", ":")).encode("utf-8")
    ).hexdigest()


def _parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    validate = subparsers.add_parser("validate")
    validate.add_argument("capture", type=Path)
    validate.add_argument("--expected-exe-sha256")
    validate.add_argument("--expected-address-library-sha256")
    validate.add_argument("--expected-plugin-sha256")
    validate.add_argument("--expected-worldspace")
    validate.add_argument("--allow-form-id", action="append", default=[])
    compare = subparsers.add_parser("compare")
    compare.add_argument("captures", nargs="+", type=Path)
    compare.add_argument("--expect-order-difference", action="store_true")
    compare.add_argument("--expected-exe-sha256")
    compare.add_argument("--expected-address-library-sha256")
    compare.add_argument("--expected-plugin-sha256")
    compare.add_argument("--expected-worldspace")
    compare.add_argument("--allow-form-id", action="append", default=[])
    return parser


def main(argv: list[str]) -> int:
    args = _parser().parse_args(argv)
    if args.command == "validate":
        allowed_forms = None
        if args.allow_form_id:
            try:
                allowed_forms = {int(item, 0) for item in args.allow_form_id}
            except ValueError as error:
                raise CaptureError(f"invalid --allow-form-id: {error}") from error
        normalized = validate_record(
            _load_record(args.capture),
            expected_exe=args.expected_exe_sha256,
            expected_address_library=args.expected_address_library_sha256,
            expected_plugin=args.expected_plugin_sha256,
            expected_worldspace=args.expected_worldspace,
            allowed_forms=allowed_forms,
        )
        print(json.dumps({
            "schema": SCHEMA,
            "event": EVENT,
            "status": "validated",
            **normalized["identity"],
            "canonical_sha256": _digest(normalized["canonical"]),
            "iteration_sha256": _digest(normalized["iteration"]),
        }, sort_keys=True, separators=(",", ":")))
        return 0
    allowed_forms = None
    if args.allow_form_id:
        try:
            allowed_forms = {int(item, 0) for item in args.allow_form_id}
        except ValueError as error:
            raise CaptureError(f"invalid --allow-form-id: {error}") from error
    normalized = [
        validate_record(
            _load_record(path),
            expected_exe=args.expected_exe_sha256,
            expected_address_library=args.expected_address_library_sha256,
            expected_plugin=args.expected_plugin_sha256,
            expected_worldspace=args.expected_worldspace,
            allowed_forms=allowed_forms,
        )
        for path in args.captures
    ]
    first = normalized[0]
    if any(item["identity"] != first["identity"] for item in normalized[1:]):
        raise CaptureError("capture identities differ")
    canonical_same = all(item["canonical"] == first["canonical"] for item in normalized[1:])
    iteration_same = all(item["iteration"] == first["iteration"] for item in normalized[1:])
    if args.expect_order_difference and (canonical_same is False or iteration_same is True):
        raise CaptureError("expected canonical equality with raw order difference")
    if not args.expect_order_difference and not canonical_same:
        raise CaptureError("canonical maps differ across repeat captures")
    print(json.dumps({
        "schema": SCHEMA,
        "event": EVENT,
        "status": "compared",
        **first["identity"],
        "capture_count": len(normalized),
        "canonical_same": canonical_same,
        "iteration_same": iteration_same,
        "canonical_sha256": _digest(first["canonical"]),
        "iteration_sha256": _digest(first["iteration"]),
    }, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except CaptureError as error:
        print(f"capture validation failed: {error}", file=sys.stderr)
        raise SystemExit(1)
