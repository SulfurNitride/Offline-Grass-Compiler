#!/usr/bin/env python3
"""Generate the deterministic v4 LTEX scalar-fingerprint fixture.

This generator reuses the frozen v3 case/layout bytes and changes only the
versioned LTEX/TES4 identity labels plus one schema-supported SNAM byte on
each K record.  It never embeds an expected engine selection or game asset.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import sys
from typing import Any

try:
    import generate_land_texture_selection_fixture_v3 as _v3_generator
except ModuleNotFoundError:
    _module_spec = importlib.util.spec_from_file_location(
        "generate_land_texture_selection_fixture_v3",
        Path(__file__).with_name("generate_land_texture_selection_fixture_v3.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("frozen v3 generator is unavailable")
    _v3_generator = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(_v3_generator)

try:
    import land_texture_selection_experiment_v4 as contract
except ModuleNotFoundError:
    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v4",
        Path(__file__).with_name("land_texture_selection_experiment_v4.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("v4 land texture contract is unavailable")
    contract = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(contract)


ContractError = contract.ContractError
GENERATOR_ID = contract.GENERATOR_ID
ARTIFACT_ID = contract.ARTIFACT_ID
PLUGIN_NAME = contract.PLUGIN_NAME
MAX_ARTIFACT_BYTES = 1024 * 1024
MAX_OUTPUT_METADATA_BYTES = 64 * 1024
WORLDSPACE_ID = contract.WORLDSPACE_ID
CASE_LAND_BASE = _v3_generator.CASE_LAND_BASE


def _ltex(form_id: int, label: str) -> bytes:
    value = contract.scalar_fingerprint(label)
    if not 0 <= value <= 127:
        raise ContractError("fixture-scalar-domain-refused")
    payload = _v3_generator._subrecord(
        "EDID", _v3_generator._text(f"OGC_V4_{label}")
    ) + _v3_generator._subrecord("SNAM", bytes((value,)))
    return _v3_generator._record("LTEX", form_id, payload)


def build_payload(spec: dict[str, Any] | None = None) -> tuple[bytes, dict[str, Any]]:
    if spec is None:
        spec, _ = contract.load_spec()
    texture_ids = _v3_generator._texture_form_ids(spec)
    case_count = len(spec["cases"])
    support_count = sum(len(case["neighbors"]) for case in spec["cases"])
    present_cases = sum(case["land"]["presence"] == "present" for case in spec["cases"])
    world_children, world_counts = _v3_generator._world_children(spec, texture_ids)
    record_count = 3 + 1 + case_count + present_cases + 2 * support_count
    tes4 = _v3_generator._record(
        "TES4",
        0,
        _v3_generator._subrecord("HEDR", struct.pack("<fII", 1.71, record_count, 0x600001))
        + _v3_generator._subrecord("CNAM", _v3_generator._text("Offline Grass Compiler v4")),
    )
    ltex_group = _v3_generator._group(
        int.from_bytes(_v3_generator._fourcc("LTEX"), "little"),
        0,
        b"".join(
            _ltex(int(record["project_local_id"][2:], 16), record["label"])
            for record in spec["synthetic_records"]
        ),
    )
    world_group = _v3_generator._group(
        int.from_bytes(_v3_generator._fourcc("WRLD"), "little"),
        0,
        _v3_generator._worldspace(spec) + world_children,
    )
    artifact = tes4 + ltex_group + world_group
    if len(artifact) > MAX_ARTIFACT_BYTES:
        raise ContractError("fixture-artifact-size-refused")
    metadata = {
        "schema": contract.SCHEMA,
        "event": "land-texture-selection-plugin-fixture-v4",
        "generator_id": contract.GENERATOR_ID,
        "artifact_id": contract.ARTIFACT_ID,
        "plugin_name": contract.PLUGIN_NAME,
        "semantic_fixture_sha256": spec["fixture_sha256"],
        "artifact_sha256": hashlib.sha256(artifact).hexdigest(),
        "artifact_size": len(artifact),
        "record_count": record_count,
        "case_count": case_count,
        "worldspace_count": 1,
        "texture_record_count": 3,
        "case_cell_count": case_count,
        "neighbor_cell_count": support_count,
        "land_record_count": present_cases + support_count,
        "missing_land_case_count": case_count - present_cases,
        "top_level_record_group_count": 2,
        "scalar_field": contract.SCALAR_FIELD,
        "scalar_name": contract.SCALAR_NAME,
        "scalar_fingerprints": dict(contract.SCALAR_FINGERPRINTS),
        **world_counts,
        "mapping": world_counts["mapping"],
        "native_validity": "unknown",
        "native_execution": False,
        "staging_candidate": True,
        "expected_engine_selection_embedded": False,
        "selection_semantics_claimed": False,
    }
    encoded = json.dumps(metadata, sort_keys=True, separators=(",", ":")).encode("ascii")
    if len(encoded) > MAX_OUTPUT_METADATA_BYTES:
        raise ContractError("fixture-metadata-size-refused")
    return artifact, metadata


class FixtureArtifact:
    def __init__(self, payload: bytes, metadata: dict[str, Any]) -> None:
        self.bytes = payload
        self.metadata = metadata


def build_fixture(spec: dict[str, Any] | None = None) -> FixtureArtifact:
    artifact, metadata = build_payload(spec)
    binding = (spec or contract.load_spec()[0])["artifact_binding"]
    if (
        len(artifact) != binding["artifact_size"]
        or metadata["artifact_sha256"] != binding["artifact_sha256"]
    ):
        raise ContractError("fixture-artifact-identity-refused")
    return FixtureArtifact(artifact, metadata)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args(argv)
    try:
        artifact = build_fixture()
        if args.output is not None:
            _v3_generator._write_output(args.output, artifact.bytes)
        print(json.dumps(artifact.metadata, sort_keys=True, separators=(",", ":")))
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, MemoryError, OverflowError):
        print("land texture v4 fixture refused: bounded-generation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
