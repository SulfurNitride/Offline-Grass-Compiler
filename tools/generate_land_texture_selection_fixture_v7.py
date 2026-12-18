#!/usr/bin/env python3
"""Generate the deterministic v7 TX00 differential of the frozen v5 ESP."""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import sys
import struct
from typing import Any

try:
    import generate_land_texture_selection_fixture_v5 as _v5_generator
except ModuleNotFoundError:
    spec = importlib.util.spec_from_file_location(
        "generate_land_texture_selection_fixture_v5",
        Path(__file__).with_name("generate_land_texture_selection_fixture_v5.py"),
    )
    if spec is None or spec.loader is None:
        raise RuntimeError("v5 generator unavailable")
    _v5_generator = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(_v5_generator)

try:
    import land_texture_selection_experiment_v7 as contract
except ModuleNotFoundError:
    spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v7",
        Path(__file__).with_name("land_texture_selection_experiment_v7.py"),
    )
    if spec is None or spec.loader is None:
        raise RuntimeError("v7 contract unavailable")
    contract = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(contract)


ContractError = contract.ContractError
GENERATOR_ID = contract.GENERATOR_ID
ARTIFACT_ID = contract.ARTIFACT_ID
PLUGIN_NAME = contract.PLUGIN_NAME
MAX_ARTIFACT_BYTES = 1024 * 1024
MAX_METADATA_BYTES = 64 * 1024
_V5_ARTIFACT_SHA256 = "0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8"


def _transform(payload: bytes, paths: dict[int, bytes]) -> bytes:
    """Recursively append one TX00 subrecord to each expected TXST record.

    Rebuilding group headers from held child bytes avoids offset/path edits and
    leaves every WRLD/CELL/LAND/BTXT/ATXT/VTXT byte exactly as v5 emitted it.
    """
    def region(start: int, end: int) -> bytes:
        out = bytearray()
        offset = start
        while offset < end:
            if end - offset < 24:
                raise ContractError("v7-fixture-structure-refused")
            kind = payload[offset:offset + 4]
            size = struct.unpack_from("<I", payload, offset + 4)[0]
            if kind == b"GRUP":
                finish = offset + size
                if size < 24 or finish > end:
                    raise ContractError("v7-fixture-group-refused")
                child = region(offset + 24, finish)
                out += payload[offset:offset + 24]
                out[ len(out) - 20 : len(out) - 16 ] = struct.pack("<I", 24 + len(child))
                out += child
            else:
                finish = offset + 24 + size
                if finish > end:
                    raise ContractError("v7-fixture-record-refused")
                record = payload[offset:finish]
                form_id = struct.unpack_from("<I", record, 12)[0]
                if kind == b"TXST" and form_id in paths:
                    addition = _v5_generator._v3_generator._subrecord("TX00", paths[form_id])
                    record = record + addition
                    record = record[:4] + struct.pack("<I", size + len(addition)) + record[8:]
                out += record
            offset = finish
        if offset != end:
            raise ContractError("v7-fixture-tail-refused")
        return bytes(out)

    return region(0, len(payload))


def build_payload(spec: dict[str, Any] | None = None) -> tuple[bytes, dict[str, Any]]:
    if spec is None:
        spec, _ = contract.load_spec()
    base_fixture = _v5_generator.build_fixture()
    base = base_fixture.bytes
    if hashlib.sha256(base).hexdigest() != _V5_ARTIFACT_SHA256:
        raise ContractError("v5-base-artifact-changed")
    paths = {
        int(spec["texture_set_records"][label]["project_local_id"], 16):
        path.encode("ascii") + b"\x00"
        for label, path in spec["v7_tx00_paths"].items()
    }
    if set(paths) != {0x804, 0x805, 0x806} or len(set(paths.values())) != 3:
        raise ContractError("v7-tx00-paths-refused")
    artifact = _transform(base, paths)
    # Retain the v5 structural counts/mapping for the standalone stage
    # runner.  The v7 identity fields below are the only changed metadata;
    # fixture bytes remain bound by the differential validator.
    metadata = {
        **base_fixture.metadata,
        "schema": contract.SCHEMA,
        "event": "land-texture-selection-plugin-fixture-v7",
        "generator_id": contract.GENERATOR_ID,
        "artifact_id": contract.ARTIFACT_ID,
        "plugin_name": contract.PLUGIN_NAME,
        "base_artifact_sha256": _V5_ARTIFACT_SHA256,
        "semantic_fixture_sha256": spec["fixture_sha256"],
        "artifact_sha256": hashlib.sha256(artifact).hexdigest(),
        "artifact_size": len(artifact),
        "tx00_paths": dict(spec["v7_tx00_paths"]),
        "assets": dict(spec["v7_assets"]),
        "record_delta": "three TX00 subrecords plus required enclosing sizes",
        "native_validity": "unknown",
        "native_execution": False,
        "expected_engine_selection_embedded": False,
        "selection_semantics_claimed": False,
    }
    if len(json.dumps(metadata, sort_keys=True, separators=(",", ":")).encode("ascii")) > MAX_METADATA_BYTES:
        raise ContractError("v7-fixture-metadata-size-refused")
    return artifact, metadata


class FixtureArtifact:
    def __init__(self, payload: bytes, metadata: dict[str, Any]) -> None:
        self.bytes = payload
        self.metadata = metadata


def build_fixture(spec: dict[str, Any] | None = None) -> FixtureArtifact:
    artifact, metadata = build_payload(spec)
    binding = (spec or contract.load_spec()[0])["artifact_binding"]
    if len(artifact) != binding["artifact_size"] or metadata["artifact_sha256"] != binding["artifact_sha256"]:
        raise ContractError("v7-artifact-identity-refused")
    return FixtureArtifact(artifact, metadata)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args(argv)
    try:
        artifact = build_fixture()
        if args.output is not None:
            # v5 is itself a differential generator and does not re-export
            # the v3 descriptor-bound writer; use that frozen writer directly.
            _v5_generator._v3_generator._write_output(args.output, artifact.bytes)
        print(json.dumps(artifact.metadata, sort_keys=True, separators=(",", ":")))
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, OverflowError, MemoryError):
        print("land texture v7 fixture refused: bounded-generation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
