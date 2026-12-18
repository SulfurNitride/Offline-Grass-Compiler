#!/usr/bin/env python3
"""Closed v7 LAND content-provenance contract.

v7 is an asset-backed differential of the frozen v5 plugin.  It adds only
three project-authored TX00 strings and does not encode an expected engine
selection.  A content match is bounded nested-TXST provenance, never a
FormID/pointer identity or production sampler result.
"""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
from pathlib import Path
from typing import Any

try:
    import land_texture_selection_experiment_v5 as _v5
except ModuleNotFoundError:
    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v5",
        Path(__file__).with_name("land_texture_selection_experiment_v5.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("frozen v5 contract is unavailable")
    _v5 = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(_v5)


ContractError = _v5.ContractError
ROOT = _v5.ROOT
SPEC_PATH = Path(__file__).with_name("land_texture_selection_experiment_v7_spec.json")
MAX_SPEC_BYTES = 32 * 1024
SCHEMA = 7
EVENT = "land-texture-selection-experiment-v7"
CONTRACT = "ogc-land-texture-selection-staging-v7"
OBSERVATION_SCHEMA = 7
OBSERVATION_EVENT = "land-texture-observation-v7"
TERMINAL_EVENT = "land-texture-observation-terminal-v7"
ENVELOPE_EVENT = "land-texture-observation-envelope-v7"
RUNTIME_TARGET = "future-authorized-skyrim-runtime"
GENERATOR_ID = "ogc-land-texture-selection-plugin-fixture-v7"
ARTIFACT_ID = "ogc-land-texture-selection-probe-v7"
PLUGIN_NAME = "OgcLandTextureSelectionFixtureV7.esp"
SEMANTIC_FIXTURE_SHA256 = "7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57"
ARTIFACT_SHA256 = "833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953"
ARTIFACT_SIZE = 121344
WORLDSPACE_ID = _v5.WORLDSPACE_ID
EXPECTED_TEXTURE_IDS = dict(_v5.EXPECTED_TEXTURE_IDS)
TEXTURE_SET_IDS = dict(_v5.TEXTURE_SET_IDS)
TX00_PATHS = {
    "K0": r"textures\ogc\land_v7_k0.dds",
    "K1": r"textures\ogc\land_v7_k1.dds",
    "K2": r"textures\ogc\land_v7_k2.dds",
}
ASSET_METADATA = {
    "K0": {"size": 136, "sha256": "1805c8774fd5de590a9691956199a803e00206f3b2fcffb4e503e055a34fa889"},
    "K1": {"size": 136, "sha256": "fb18961aad6a39f4c885592094c879a507909760390079bae637ad12a925925d"},
    "K2": {"size": 136, "sha256": "a6da9ebe23ac57945e2553114663a7689419c7c8565f2827d6175d3f8e8aec2e"},
}
POINT_COUNT = _v5.POINT_COUNT
CASE_COUNT = _v5.CASE_COUNT
LABELS = _v5.LABELS
IDENTITY_RELATIONS = ("direct-form", "anonymous-nested-content", "no-texture")
CONTENT_RELATIONS = ("K0-content", "K1-content", "K2-content", "empty-content", "other-content", "invalid-content")
CONTENT_FAILURES = (
    "unexpected-texture-provenance-anonymous-content-empty-refused",
    "unexpected-texture-provenance-anonymous-content-other-refused",
    "unexpected-texture-provenance-anonymous-content-invalid-refused",
)
SOURCE_RELATIONS = (
    "no-or-empty-source", "single-fixture-source",
    "single-nonfixture-source", "multiple-sources",
)
TEXTURE_FAILURES = (
    "unexpected-texture-provenance-contract-refused",
    "unexpected-texture-provenance-nonzero-id-refused",
    "unexpected-texture-provenance-anonymous-source-refused",
    "unexpected-texture-provenance-anonymous-texture-set-null-refused",
    "unexpected-texture-provenance-anonymous-nested-texture-set-refused",
    "unexpected-texture-provenance-nested-invariant-refused",
    *CONTENT_FAILURES,
)

_read_held_file = _v5._read_held_file
_unique_json = _v5._unique_json


def _canonical_without_hash(value: dict[str, Any]) -> bytes:
    item = dict(value)
    item.pop("spec_sha256", None)
    return json.dumps(item, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def _validate_raw(value: Any) -> dict[str, Any]:
    expected = {
        "spec_sha256", "schema", "base_semantic_fixture_sha256", "base_artifact_sha256",
        "event", "contract", "generator_id", "artifact_id", "plugin_name",
        "worldspace_edid", "ltex_edids", "scalar_field", "scalar_name",
        "scalar_fingerprints", "texture_set_records", "tx00_paths", "assets",
        "artifact_binding", "evidence",
    }
    if not isinstance(value, dict) or set(value) != expected:
        raise ContractError("v7-spec-fields-refused")
    if value["schema"] != SCHEMA or value["event"] != EVENT or value["contract"] != CONTRACT:
        raise ContractError("v7-spec-identity-refused")
    digest = value["spec_sha256"]
    if not isinstance(digest, str) or len(digest) != 64 or any(c not in "0123456789abcdef" for c in digest):
        raise ContractError("v7-spec-hash-format-refused")
    if hashlib.sha256(_canonical_without_hash(value)).hexdigest() != digest:
        raise ContractError("v7-spec-hash-refused")
    if value["base_semantic_fixture_sha256"] != _v5.SEMANTIC_FIXTURE_SHA256 or value["base_artifact_sha256"] != _v5.ARTIFACT_SHA256:
        raise ContractError("v7-base-identity-refused")
    if value["generator_id"] != GENERATOR_ID or value["artifact_id"] != ARTIFACT_ID or value["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v7-artifact-identity-refused")
    if value["worldspace_edid"] != "OGC_LandTextureSelectionV4World":
        raise ContractError("v7-worldspace-edid-refused")
    if value["ltex_edids"] != {"K0": "OGC_V5_K0", "K1": "OGC_V5_K1", "K2": "OGC_V5_K2"}:
        raise ContractError("v7-ltex-edid-refused")
    if value["scalar_field"] != _v5.SCALAR_FIELD or value["scalar_name"] != _v5.SCALAR_NAME:
        raise ContractError("v7-scalar-identity-refused")
    if value["scalar_fingerprints"] != _v5.SCALAR_FINGERPRINTS:
        raise ContractError("v7-scalar-domain-refused")
    if value["texture_set_records"] != {
        label: {"project_local_id": f"0x00080{4 + i:X}", "label": label}
        for i, label in enumerate(("K0", "K1", "K2"))
    }:
        raise ContractError("v7-texture-set-records-refused")
    paths = value["tx00_paths"]
    if (not isinstance(paths, dict) or paths != TX00_PATHS or
            any(not isinstance(path, str) or not path or "\x00" in path or
                path.startswith(("/", "\\")) or "/" in path or
                any(part in ("", ".", "..") for part in path.split("\\")) or
                any(ord(character) > 0x7F for character in path)
                for path in paths.values()) or
            len({len(path) for path in paths.values()}) != 1):
        raise ContractError("v7-tx00-paths-refused")
    if set(value["assets"]) != set(TX00_PATHS) or any(
        value["assets"][label] != {**ASSET_METADATA[label], "relative_path": TX00_PATHS[label], "format": "BC1/DXT1", "width": 4, "height": 4}
        for label in TX00_PATHS
    ):
        raise ContractError("v7-assets-refused")
    binding = value["artifact_binding"]
    if not isinstance(binding, dict) or set(binding) != {"artifact_sha256", "artifact_size"}:
        raise ContractError("v7-artifact-binding-refused")
    if not isinstance(binding["artifact_sha256"], str) or len(binding["artifact_sha256"]) != 64 or any(c not in "0123456789abcdef" for c in binding["artifact_sha256"]):
        raise ContractError("v7-artifact-hash-refused")
    if isinstance(binding["artifact_size"], bool) or not isinstance(binding["artifact_size"], int) or not 1 <= binding["artifact_size"] <= 1024 * 1024:
        raise ContractError("v7-artifact-size-refused")
    evidence = value["evidence"]
    if not isinstance(evidence, dict) or set(evidence) != {
        "xedit_commit", "xedit_location", "mutagen_commit", "mutagen_location",
        "commonlib_commit", "commonlib_location",
    }:
        raise ContractError("v7-evidence-fields-refused")
    return value


def load_spec() -> tuple[dict[str, Any], str]:
    raw = _validate_raw(_unique_json(_read_held_file(SPEC_PATH, MAX_SPEC_BYTES), "v7-spec"))
    base, _ = _v5.load_spec()
    spec = copy.deepcopy(base)
    spec.update({
        "schema": SCHEMA,
        "event": EVENT,
        "contract": CONTRACT,
        "fixture_sha256": raw["spec_sha256"],
        "worldspace": {"form_id": "0x000800", "edid": raw["worldspace_edid"]},
        "artifact_binding": {
            "generator_id": GENERATOR_ID, "artifact_id": ARTIFACT_ID,
            "plugin_name": PLUGIN_NAME, **raw["artifact_binding"],
        },
        "provenance": {
            "owner": "project-authored", "assets": "three deterministic BC1/DXT1 DDS files",
            "native_execution": False,
            "source_evidence": "v7 adds only three bounded TX00 paths and separately generated project-authored DDS inputs",
            "format_evidence": "xEdit 93cc0bc5a1251936c3c7859eee3150eda12a62d7:Core/wbDefinitionsTES5.pas:5258-5277; Mutagen 8c353751dfe442d5bfa943f142543a2416b624e8:TextureSet.xml:3-16; CommonLib b93280e832f263dbef44e44cbe2936622a02f91a:include/RE/T/TESTexture.h:9-29",
        },
        "v7_tx00_paths": dict(raw["tx00_paths"]),
        "v7_assets": copy.deepcopy(raw["assets"]),
        "texture_set_records": copy.deepcopy(raw["texture_set_records"]),
    })
    return spec, raw["spec_sha256"]


def validate_spec() -> dict[str, Any]:
    spec, _ = load_spec()
    if spec["artifact_binding"]["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v7-spec-plugin-refused")
    return spec


def point_case_mapping(spec: dict[str, Any]) -> tuple[tuple[int, int], ...]:
    return _v5.point_case_mapping(spec)


def _demand(condition: bool) -> None:
    if not condition:
        raise ContractError("v7-differential-refused")


def _node_id(node: dict[str, Any]) -> int:
    _demand(node.get("kind") == "record")
    return int.from_bytes(node["header"][8:12], "little")


def validate_v5_to_v7_differential(old_payload: bytes, new_payload: bytes) -> None:
    """Validate the exact v5->v7 TX00-only structural differential."""
    old = _v5._differential_tree(old_payload)
    new = _v5._differential_tree(new_payload)
    _demand(len(new_payload) == len(old_payload) + 102)
    _demand(len(old) == len(new) == 4)
    for old_node, new_node in zip(old, new):
        if old_node["kind"] != "group" or old_node["header"][4:8] != b"TXST":
            _demand(old_payload[old_node["start"]:old_node["end"]] == new_payload[new_node["start"]:new_node["end"]])
            continue
        _demand(new_node["kind"] == "group" and old_node["header"][4:] == new_node["header"][4:])
        _demand(len(old_node["children"]) == len(new_node["children"]) == 3)
        _demand(int.from_bytes(new_node["header"][:4], "little") == int.from_bytes(old_node["header"][:4], "little") + 102)
        for old_record, new_record in zip(old_node["children"], new_node["children"]):
            _demand(_node_id(old_record) in (0x804, 0x805, 0x806))
            _demand(_node_id(old_record) == _node_id(new_record))
            _demand(new_record["kind"] == "record" and new_record["type"] == b"TXST")
            _demand(new_record["header"][4:] == old_record["header"][4:])
            _demand(int.from_bytes(new_record["header"][:4], "little") == int.from_bytes(old_record["header"][:4], "little") + 34)
            _demand(old_record["subrecords"] and len(old_record["subrecords"]) == 2)
            _demand(len(new_record["subrecords"]) == 3)
            for left, right in zip(old_record["subrecords"], new_record["subrecords"][:2]):
                _demand(left["kind"] == right["kind"] and left["header"] == right["header"] and left["data"] == right["data"])
            label = f"K{_node_id(old_record) - 0x804}"
            tx00 = new_record["subrecords"][2]
            _demand(tx00["kind"] == b"TX00" and tx00["data"] == TX00_PATHS[label].encode("ascii") + b"\x00")


def content_relation(observed: str | None, expected: tuple[str, str, str] = tuple(TX00_PATHS.values())) -> str:
    if not isinstance(expected, tuple) or len(expected) != 3 or any(not isinstance(v, str) or not v for v in expected) or len(set(expected)) != 3:
        raise ContractError("v7-content-expected-refused")
    if any("\x00" in value for value in expected):
        raise ContractError("v7-content-expected-nul-refused")
    if observed is None or observed == "":
        return "empty-content"
    if not isinstance(observed, str):
        return "invalid-content"
    # The parser boundary is intentionally stricter than C-string equality:
    # a NUL may not hide a trailing payload or turn a prefix into a match.
    if "\x00" in observed:
        return "invalid-content"
    matches = tuple(index for index, value in enumerate(expected) if observed == value)
    if len(matches) == 1:
        return f"K{matches[0]}-content"
    return "other-content"


def classify_content(observed: str | None, expected: tuple[str, str, str] = tuple(TX00_PATHS.values())) -> dict[str, str]:
    relation = content_relation(observed, expected)
    if relation in ("K0-content", "K1-content", "K2-content"):
        return {"label": relation[:2], "identity_relation": "anonymous-nested-content", "content_relation": relation}
    return {"failure": {
        "empty-content": CONTENT_FAILURES[0],
        "other-content": CONTENT_FAILURES[1],
    }.get(relation, CONTENT_FAILURES[2]), "content_relation": relation}


def classify_texture_result(*, returned_present: bool, returned_form_id: int | None, returned_source_relation: str, nested_pointer_relation: str | None = None, nested_form_id: int | None = None, nested_source_relation: str | None = None, observed_content: str | None = None) -> dict[str, str]:
    if not isinstance(returned_present, bool):
        raise ContractError("v7-returned-presence-refused")
    if not returned_present:
        if returned_form_id is not None:
            raise ContractError("v7-null-form-id-refused")
        return {"label": None, "identity_relation": "no-texture"}
    if isinstance(returned_form_id, bool) or not isinstance(returned_form_id, int) or not 0 <= returned_form_id <= 0xFFFFFFFF:
        raise ContractError("v7-returned-form-id-refused")
    if returned_source_relation not in SOURCE_RELATIONS:
        raise ContractError("v7-returned-source-refused")
    if returned_form_id != 0:
        return {"failure": "unexpected-texture-provenance-nonzero-id-refused"}
    if returned_source_relation != "no-or-empty-source":
        return {"failure": "unexpected-texture-provenance-anonymous-source-refused"}
    if nested_pointer_relation is None:
        return {"failure": "unexpected-texture-provenance-anonymous-texture-set-null-refused"}
    if nested_pointer_relation in ("T0", "T1", "T2"):
        index = int(nested_pointer_relation[1])
        if nested_form_id == 0x804 + index and nested_source_relation == "single-fixture-source":
            return {"failure": "unexpected-texture-provenance-anonymous-nested-texture-set-refused"}
        return {"failure": "unexpected-texture-provenance-nested-invariant-refused"}
    if nested_pointer_relation != "other" or nested_form_id != 0 or nested_source_relation != "no-or-empty-source":
        return {"failure": "unexpected-texture-provenance-nested-invariant-refused"}
    return classify_content(observed_content)
