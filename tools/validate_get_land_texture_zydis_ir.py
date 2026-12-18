#!/usr/bin/env python3
"""Validate the sealed-input Zydis GetLandTexture structural contract.

This validator accepts a tracked JSON specification and, when all three
explicit static inputs are supplied, reruns the authenticated analyzer and
requires an exact result match.  It never accepts a caller-supplied image or
Address Library path as evidence without the F-281 authentication boundary,
and it never emits those paths or any decoder bytes.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

try:
    import get_land_texture_zydis_ir as ir
except ModuleNotFoundError:  # python3 -I direct-script support
    _PATH = Path(__file__).with_name("get_land_texture_zydis_ir.py")
    _SPEC = importlib.util.spec_from_file_location("get_land_texture_zydis_ir", _PATH)
    if _SPEC is None or _SPEC.loader is None:
        raise RuntimeError("Zydis IR analyzer unavailable")
    ir = importlib.util.module_from_spec(_SPEC)
    sys.modules["get_land_texture_zydis_ir"] = ir
    _SPEC.loader.exec_module(ir)


def _bounded(value: object) -> str:
    payload = (json.dumps(value, sort_keys=True, separators=(",", ":"),
                         ensure_ascii=True) + "\n").encode("ascii")
    if len(payload) > ir.MAX_RESULT_BYTES:
        raise ir.ZydisIrError("validation result bound refused")
    return payload.decode("ascii")


def _expect_pin(actual: object, expected: object, name: str) -> None:
    if not isinstance(actual, dict) or actual != expected:
        raise ir.ZydisIrError(f"{name} source pin changed")
    allowed = {"path", "sha256", "lines", "role"}
    if set(actual) != allowed:
        raise ir.ZydisIrError(f"{name} source pin shape refused")
    relative = actual["path"]
    if (not isinstance(relative, str) or
            (not relative.startswith("offline/") and
             not relative.startswith("tools/"))):
        raise ir.ZydisIrError(f"{name} source pin namespace refused")
    path = (ir.ROOT / relative).absolute()
    if not path.is_file() or path.is_symlink():
        raise ir.ZydisIrError(f"{name} source unavailable")
    payload = ir.static_ir.read_authenticated_file(  # type: ignore[attr-defined]
        path, path.stat().st_size, actual["sha256"], f"F-282 source {name}",
    )
    del payload


def _validate_sources(value: object) -> None:
    expected = ir.source_pins()
    if not isinstance(value, dict) or set(value) != set(expected):
        raise ir.ZydisIrError("source pin set refused")
    for name in ("supervisor", "f281_authenticator", "helper_header", "helper_source", "helper_cli"):
        _expect_pin(value[name], expected[name], name)
    if value["zydis"] != expected["zydis"] or value["vcpkg"] != expected["vcpkg"]:
        raise ir.ZydisIrError("Zydis source pin changed")


def _validate_target(value: object) -> None:
    expected = {
        "abi_symbol": "TES::GetLandTexture",
        "address_library_id": ir.static_ir.TARGET_FORM_ID,
        "adjacent_address_library_id": ir.static_ir.ADJACENT_FORM_ID,
        "target_rva": ir.static_ir.TARGET_RVA,
        "end_rva": ir.static_ir.TARGET_END_RVA,
        "adjacent_rva": ir.static_ir.ADJACENT_RVA,
        "window_size": ir.INTERVAL_SIZE,
        "image_size": 59_179_008,
        "image_sha256": ir.static_ir.IMAGE_SHA256,
        "address_library_size": ir.static_ir.ADDRESS_LIBRARY_SIZE,
        "address_library_sha256": ir.static_ir.ADDRESS_LIBRARY_SHA256,
        "interval_sha256": ir.INTERVAL_SHA256,
        "pdata_exception_directory_rva": 56_565_760,
        "pdata_exception_directory_size": 1_440_960,
        "pdata_entries": 120_080,
        "pdata_covering_entries": 1,
    }
    if value != expected:
        raise ir.ZydisIrError("target evidence changed")


def _validate_helper_metadata(value: object) -> None:
    expected = {
        "logical_name": ir.HELPER_LOGICAL_NAME,
        "size": ir.HELPER_SIZE,
        "sha256": ir.HELPER_SHA256,
        "mode": ir.HELPER_MODE,
        "owner_policy": "current-user",
    }
    if value != expected:
        raise ir.ZydisIrError("helper identity changed")


def validate(
    spec_path: Path,
    *,
    image: Path | None = None,
    address_library: Path | None = None,
    helper: Path | None = None,
) -> dict[str, object]:
    if (image is None) != (address_library is None) or (image is None) != (helper is None):
        raise ir.ZydisIrError("authenticated inputs must be supplied as a complete set")
    spec, spec_bytes = ir.static_ir.read_json(spec_path)  # type: ignore[attr-defined]
    fields = {"schema", "event", "runtime", "target", "helper", "source_pins",
              "zydis", "semantic_boundary"}
    if not isinstance(spec, dict) or set(spec) != fields:
        raise ir.ZydisIrError("spec shape refused")
    if (spec["schema"] != ir.SCHEMA or spec["event"] != ir.EVENT or
            spec["runtime"] != ir.RUNTIME):
        raise ir.ZydisIrError("spec identity refused")
    _validate_target(spec["target"])
    _validate_helper_metadata(spec["helper"])
    _validate_sources(spec["source_pins"])
    ir._validate_helper_result(spec["zydis"])
    expected_zydis = {
        "schema": 1,
        "event": ir.EVENT,
        "runtime": ir.RUNTIME,
        "interval_size": ir.INTERVAL_SIZE,
        "interval_sha256": ir.INTERVAL_SHA256,
        "status": "refused",
        "failure": {"reason": "decode-failed", "offset": 4},
        "reachable": {
            "instruction_count": 0,
            "claimed_byte_count": 0,
            "unclaimed_byte_count": 0,
            "instructions": [], "edges": [], "direct_calls": [], "terminals": [],
        },
    }
    if spec["zydis"] != expected_zydis:
        raise ir.ZydisIrError("canonical Zydis result changed")
    boundary = spec["semantic_boundary"]
    expected_boundary = {
        "status": "structural-only-refused",
        "selection": "not-admitted",
        "selection_admitted": False,
        "production_integration": False,
        "refusal_reason": "decode-failed",
        "next_decisive_helper": "on-disk-to-loaded-code-correspondence-audit",
        "v7_content_bridge": "provenance-only-gate-not-selection",
    }
    if boundary != expected_boundary:
        raise ir.ZydisIrError("semantic boundary changed")
    authenticated = False
    if image is not None and address_library is not None and helper is not None:
        observed = ir.analyze_inputs(image.absolute(), address_library.absolute(), helper.absolute())
        if observed != spec:
            raise ir.ZydisIrError("authenticated analyzer result differs from spec")
        authenticated = True
    return {
        "schema": 1,
        "event": "tes-get-land-texture-zydis-ir-validation",
        "runtime": ir.RUNTIME,
        "status": "validated",
        "authenticated_inputs": authenticated,
        "spec_sha256": hashlib.sha256(spec_bytes).hexdigest(),
        "decoder_status": spec["zydis"]["status"],  # type: ignore[index]
        "failure_offset": spec["zydis"]["failure"]["offset"],  # type: ignore[index]
        "production_integration": False,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, required=True)
    parser.add_argument("--image", type=Path)
    parser.add_argument("--address-library", type=Path)
    parser.add_argument("--helper", type=Path)
    args = parser.parse_args(argv)
    try:
        result = validate(args.spec.absolute(), image=args.image,
                          address_library=args.address_library, helper=args.helper)
        print(_bounded(result), end="")
        return 0
    except (OSError, ir.ZydisIrError, ValueError, TypeError, KeyError):
        print("GetLandTexture Zydis IR validation refused: bounded-contract-failure",
              file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
