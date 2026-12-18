#!/usr/bin/env python3
"""Validate the canonical offline PE correspondence contract."""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import sys
from typing import Any

try:
    import get_land_texture_pe_correspondence as ir
except ModuleNotFoundError:  # python3 -I direct-script support
    _PATH = Path(__file__).with_name("get_land_texture_pe_correspondence.py")
    _SPEC = importlib.util.spec_from_file_location(
        "get_land_texture_pe_correspondence", _PATH,
    )
    if _SPEC is None or _SPEC.loader is None:
        raise RuntimeError("PE correspondence analyzer unavailable")
    ir = importlib.util.module_from_spec(_SPEC)
    sys.modules["get_land_texture_pe_correspondence"] = ir
    _SPEC.loader.exec_module(ir)


ROOT = Path(__file__).resolve().parents[1]


def _expect_pin(value: object, expected: dict[str, str], label: str) -> None:
    if value != expected:
        raise ir.CorrespondenceError(f"{label} source pin changed")


def _expected_target() -> dict[str, object]:
    return {
        "abi_symbol": "TES::GetLandTexture",
        "address_library_id": 13348,
        "adjacent_address_library_id": 13349,
        "target_rva": 0x1A0450,
        "end_rva": 0x1A05AD,
        "adjacent_rva": 0x1A05C0,
        "window_size": 349,
        "image_size": 37_157_144,
        "image_sha256": "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9",
        "address_library_size": 795_129,
        "address_library_sha256": "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452",
        "interval_sha256": "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e",
        "pdata_exception_directory_rva": 0x35F2000,
        "pdata_exception_directory_size": 0x15FCC0,
        "pdata_entries": 120_080,
        "pdata_covering_entries": 1,
    }


def _expected_pe() -> dict[str, object]:
    return {
        "machine": "x64",
        "optional_header": "pe32-plus",
        "image_base": 0x140000000,
        "section_alignment": 0x1000,
        "file_alignment": 0x200,
        "size_of_headers": 0x400,
        "size_of_image": 0x3870000,
        "section_count": 9,
        "target_mapping": "section-raw-backed",
        "target_section_index": 0,
        "target_section_rva": 0x1000,
        "target_section_virtual_size": 0x174D938,
        "target_section_raw_size": 0x174DA00,
        "target_section_raw_pointer": 0x400,
        "target_raw_offset": 1_701_968,
        "target_raw_backed": True,
        "target_raw_interval_sha256": "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e",
        "target_mapped_interval_sha256": "5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e",
        "mapped_equals_raw": True,
    }


def _expected_loader() -> dict[str, object]:
    return {
        "preferred_base_mapping": "preserves-raw-interval",
        "zero_fill_bytes": 0,
        "standard_loader_scope": "section-mapping-and-base-relocations-only",
        "directories": [
            {"index": 1, "name": "import", "rva": 0x1FCD374, "size": 0x280,
             "mapped_section_index": 1, "raw_backed": True, "overlaps_target": False},
            {"index": 5, "name": "base-relocations", "rva": 0x37E8000, "size": 0x54C1C,
             "mapped_section_index": 7, "raw_backed": True, "overlaps_target": False},
            {"index": 10, "name": "load-config", "rva": 0x1AD57C0, "size": 0x100,
             "mapped_section_index": 1, "raw_backed": True, "overlaps_target": False},
            {"index": 12, "name": "iat", "rva": 0x174F000, "size": 0x13B0,
             "mapped_section_index": 1, "raw_backed": True, "overlaps_target": False},
            {"index": 13, "name": "delay-import", "rva": 0, "size": 0,
             "mapped_section_index": None, "raw_backed": True, "overlaps_target": False},
        ],
    }


def _expected_relocations() -> dict[str, object]:
    return {
        "directory_rva": 0x37E8000,
        "directory_size": 0x54C1C,
        "block_count": 967,
        "entry_count": 169_714,
        "absolute_count": 460,
        "dir64_count": 169_254,
        "overlap_count": 0,
        "overlap_types": [],
        "base_relocations_overlap_target": False,
    }


def _expected_boundary() -> dict[str, object]:
    return {
        "status": "static-correspondence-complete",
        "conclusion": "standard-section-mapping-preserves-interval",
        "preferred_base_preserves_interval": True,
        "base_relocations_do_not_overlap": True,
        "nonpreferred_base_relocation_changes_target": False,
        "selection": "not-admitted",
        "production_integration": False,
        "next_decisive_step": "new-reviewed-loaded-code-byte-attestation",
    }


def _validate_spec(spec: object) -> None:
    fields = {"schema", "event", "runtime", "target", "pe", "loader",
              "relocations", "source_pins", "semantic_boundary"}
    if not isinstance(spec, dict) or set(spec) != fields:
        raise ir.CorrespondenceError("spec shape refused")
    if (spec["schema"] != ir.SCHEMA or spec["event"] != ir.EVENT or
            spec["runtime"] != ir.RUNTIME):
        raise ir.CorrespondenceError("spec identity refused")
    if spec["target"] != _expected_target():
        raise ir.CorrespondenceError("target identity or metadata changed")
    if spec["pe"] != _expected_pe():
        raise ir.CorrespondenceError("PE mapping metadata changed")
    if spec["loader"] != _expected_loader():
        raise ir.CorrespondenceError("loader directory inventory changed")
    if spec["relocations"] != _expected_relocations():
        raise ir.CorrespondenceError("relocation summary changed")
    if spec["semantic_boundary"] != _expected_boundary():
        raise ir.CorrespondenceError("correspondence conclusion changed")
    if not isinstance(spec["source_pins"], dict):
        raise ir.CorrespondenceError("source pin set refused")
    expected_pins = ir.source_pins()
    if spec["source_pins"] != expected_pins:
        raise ir.CorrespondenceError("source pin set changed")


def validate(spec_path: Path, *, image: Path | None = None,
             address_library: Path | None = None) -> dict[str, object]:
    if (image is None) != (address_library is None):
        raise ir.CorrespondenceError("authenticated inputs must be paired")
    try:
        spec_bytes = ir.static_ir.read_authenticated_file(  # type: ignore[attr-defined]
            spec_path.absolute(), spec_path.stat().st_size, None, "spec",
        )
    except (OSError, AttributeError, ir.static_ir.StaticIrError) as error:  # type: ignore[attr-defined]
        raise ir.CorrespondenceError("spec unavailable") from error
    try:
        spec = json.loads(spec_bytes.decode("ascii"),
                          object_pairs_hook=ir.static_ir._reject_duplicate_json_keys)  # type: ignore[attr-defined]
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise ir.CorrespondenceError("spec JSON refused") from error
    _validate_spec(spec)
    authenticated = False
    if image is not None and address_library is not None:
        actual = ir.analyze_inputs(image.absolute(), address_library.absolute())
        if actual != spec:
            raise ir.CorrespondenceError("authenticated correspondence differs")
        authenticated = True
    return {
        "schema": 1,
        "event": "tes-get-land-texture-pe-correspondence-validation",
        "runtime": ir.RUNTIME,
        "status": "validated",
        "authenticated_inputs": authenticated,
        "spec_sha256": hashlib.sha256(spec_bytes).hexdigest(),
        "conclusion": spec["semantic_boundary"]["conclusion"],  # type: ignore[index]
        "production_integration": False,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, required=True)
    parser.add_argument("--image", type=Path)
    parser.add_argument("--address-library", type=Path)
    args = parser.parse_args(argv)
    try:
        result = validate(args.spec, image=args.image,
                          address_library=args.address_library)
        print(json.dumps(result, sort_keys=True, separators=(",", ":")))
        return 0
    except (OSError, ir.CorrespondenceError, ValueError, TypeError, KeyError):
        print("GetLandTexture PE correspondence validation refused: bounded-contract-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
