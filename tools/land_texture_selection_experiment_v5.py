#!/usr/bin/env python3
"""Closed v5 LAND contract for texture-set-pointer provenance observations.

The v5 fixture is an exact differential of the frozen v4 fixture.  It adds one
top-level TXST group containing three asset-free records and one schema-
supported LTEX TNAM link per K record while retaining the v4 SNAM values and
all WRLD/CELL/LAND payload bytes.  It does not embed an engine answer or an
expected GetLandTexture selection.
"""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
from typing import Any

try:
    import land_texture_selection_experiment_v4 as _v3
except ModuleNotFoundError:
    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v4",
        Path(__file__).with_name("land_texture_selection_experiment_v4.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("frozen v4 contract is unavailable")
    _v3 = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(_v3)


ContractError = _v3.ContractError
ROOT = _v3.ROOT
SPEC_PATH = Path(__file__).with_name("land_texture_selection_experiment_v5_spec.json")
MAX_SPEC_BYTES = 32 * 1024
SCHEMA = 5
EVENT = "land-texture-selection-experiment-v5"
CONTRACT = "ogc-land-texture-selection-staging-v5"
OBSERVATION_SCHEMA = 5
OBSERVATION_EVENT = "land-texture-observation-v5"
TERMINAL_EVENT = "land-texture-observation-terminal-v5"
ENVELOPE_EVENT = "land-texture-observation-envelope-v5"
RUNTIME_TARGET = "future-authorized-skyrim-runtime"
GENERATOR_ID = "ogc-land-texture-selection-plugin-fixture-v5"
ARTIFACT_ID = "ogc-land-texture-selection-plugin-v5"
PLUGIN_NAME = "OgcLandTextureSelectionFixtureV5.esp"
SEMANTIC_FIXTURE_SHA256 = "67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9"
ARTIFACT_SHA256 = "0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8"
ARTIFACT_SIZE = 121242
BASE_SEMANTIC_FIXTURE_SHA256 = "0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179"
BASE_ARTIFACT_SHA256 = "a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81"
WORLDSPACE_ID = 0x000800
EXPECTED_TEXTURE_IDS = {"K0": 0x000801, "K1": 0x000802, "K2": 0x000803}
SCALAR_FIELD = "SNAM"
SCALAR_NAME = "TextureSpecularExponent"
SCALAR_FINGERPRINTS = {"K0": 17, "K1": 34, "K2": 51}
SCALAR_ADMISSION_FAILURES = (
    "fixture-texture-k0-scalar-refused",
    "fixture-texture-k1-scalar-refused",
    "fixture-texture-k2-scalar-refused",
)
TEXTURE_SET_IDS = {"K0": 0x000804, "K1": 0x000805, "K2": 0x000806}
LABELS = ("K0", "K1", "K2", None)
IDENTITY_RELATIONS = ("direct-form", "anonymous-texture-set", "no-texture")
TEXTURE_FAILURES = (
    "unexpected-texture-provenance-contract-refused",
    "unexpected-texture-provenance-nonzero-id-refused",
    "unexpected-texture-provenance-anonymous-source-refused",
    "unexpected-texture-provenance-anonymous-texture-set-null-refused",
    "unexpected-texture-provenance-anonymous-texture-set-refused",
    "unexpected-texture-provenance-anonymous-ambiguous-refused",
)
POINT_COUNT = 25
CASE_COUNT = 13
POSITION_KEYS = ("x", "y", "z")

_read_held_file = _v3._read_held_file
_unique_json = _v3._unique_json


def _differential_refused() -> None:
    """Raise one bounded error for any malformed differential input."""
    raise ContractError("v5-differential-refused")


def _differential_tree(payload: bytes) -> tuple[dict[str, Any], ...]:
    """Parse complete TES4/group/subrecord structure for the v4/v5 proof.

    This intentionally retains every record and group header byte.  The
    differential validator below is the single allowlist implementation used
    by tests; it does not use a reduced semantic projection that could hide a
    CELL/LAND payload or header mutation.
    """
    if not isinstance(payload, bytes) or not payload:
        _differential_refused()

    def walk(start: int, end: int) -> tuple[dict[str, Any], ...]:
        nodes: list[dict[str, Any]] = []
        offset = start
        while offset < end:
            if end - offset < 24:
                _differential_refused()
            kind = payload[offset : offset + 4]
            size = struct.unpack_from("<I", payload, offset + 4)[0]
            if kind == b"GRUP":
                item_end = offset + size
                if size < 24 or item_end > end:
                    _differential_refused()
                nodes.append({
                    "kind": "group",
                    "start": offset,
                    "end": item_end,
                    "header": payload[offset + 4 : offset + 24],
                    "children": walk(offset + 24, item_end),
                })
            else:
                item_end = offset + 24 + size
                if item_end > end:
                    _differential_refused()
                subrecords: list[dict[str, Any]] = []
                cursor = offset + 24
                while cursor < item_end:
                    if item_end - cursor < 6:
                        _differential_refused()
                    subsize = struct.unpack_from("<H", payload, cursor + 4)[0]
                    subend = cursor + 6 + subsize
                    if subend > item_end:
                        _differential_refused()
                    subrecords.append({
                        "kind": payload[cursor : cursor + 4],
                        "start": cursor,
                        "end": subend,
                        "header": payload[cursor : cursor + 6],
                        "data": payload[cursor + 6 : subend],
                    })
                    cursor = subend
                if cursor != item_end:
                    _differential_refused()
                nodes.append({
                    "kind": "record",
                    "type": kind,
                    "start": offset,
                    "end": item_end,
                    "header": payload[offset + 4 : offset + 24],
                    "subrecords": tuple(subrecords),
                })
            offset = item_end
        if offset != end:
            _differential_refused()
        return tuple(nodes)

    return walk(0, len(payload))


def _demand(condition: bool) -> None:
    if not condition:
        _differential_refused()


def _record_id(node: dict[str, Any]) -> int:
    _demand(node.get("kind") == "record" and len(node["header"]) == 20)
    return struct.unpack_from("<I", node["header"], 8)[0]


def _record_size(node: dict[str, Any]) -> int:
    _demand(node.get("kind") == "record" and len(node["header"]) == 20)
    return struct.unpack_from("<I", node["header"], 0)[0]


def _group_size(node: dict[str, Any]) -> int:
    _demand(node.get("kind") == "group" and len(node["header"]) == 20)
    return struct.unpack_from("<I", node["header"], 0)[0]


def _text(value: str) -> bytes:
    return value.encode("ascii") + b"\x00"


def _single_subrecord(
    node: dict[str, Any], kind: bytes, data: bytes
) -> None:
    _demand(node["kind"] == kind)
    _demand(node["data"] == data)
    _demand(node["header"][4:6] == struct.pack("<H", len(data)))


def _validate_txst_group(node: dict[str, Any]) -> None:
    """Validate the complete, newly inserted TXST group and record map."""
    _demand(node["kind"] == "group")
    header = node["header"]
    _demand(header[4:8] == b"TXST" and header[8:] == bytes(12))
    children = node["children"]
    expected = (0x804, 0x805, 0x806)
    _demand(len(children) == len(expected))
    for child, form_id in zip(children, expected):
        _demand(child["kind"] == "record" and child["type"] == b"TXST")
        _demand(_record_id(child) == form_id and _record_size(child) == 39)
        child_header = child["header"]
        _demand(child_header[4:8] == bytes(4) and child_header[12:] == bytes(8))
        label = f"K{form_id - 0x804}"
        subs = child["subrecords"]
        _demand(len(subs) == 2)
        _single_subrecord(subs[0], b"EDID", _text(f"OGC_V5_TXST_{label}"))
        _single_subrecord(subs[1], b"OBND", bytes(12))
    _demand(_group_size(node) == 24 + sum(child["end"] - child["start"] for child in children))


def _validate_tes4_delta(old: dict[str, Any], new: dict[str, Any]) -> None:
    _demand(old["kind"] == new["kind"] == "record")
    _demand(old["type"] == new["type"] == b"TES4")
    _demand(old["header"] == new["header"])
    old_subs, new_subs = old["subrecords"], new["subrecords"]
    _demand(len(old_subs) == len(new_subs) == 2)
    for old_sub, new_sub in zip(old_subs, new_subs):
        _demand(old_sub["kind"] == new_sub["kind"])
        _demand(old_sub["header"] == new_sub["header"])
        if old_sub["kind"] == b"HEDR":
            _demand(len(old_sub["data"]) == len(new_sub["data"]) == 12)
            old_data, new_data = old_sub["data"], new_sub["data"]
            _demand(old_data[:4] == new_data[:4] and old_data[8:] == new_data[8:])
            old_count = struct.unpack_from("<I", old_data, 4)[0]
            new_count = struct.unpack_from("<I", new_data, 4)[0]
            _demand(new_count == old_count + 3)
        elif old_sub["kind"] == b"CNAM":
            _demand(old_sub["data"] == _text("Offline Grass Compiler v4"))
            _demand(new_sub["data"] == _text("Offline Grass Compiler v5"))
        else:
            _demand(old_sub["data"] == new_sub["data"])


def _validate_ltex_delta(old: dict[str, Any], new: dict[str, Any]) -> None:
    _demand(old["kind"] == new["kind"] == "record")
    _demand(old["type"] == new["type"] == b"LTEX")
    form_id = _record_id(old)
    _demand(form_id in EXPECTED_TEXTURE_IDS.values() and _record_id(new) == form_id)
    _demand(_record_size(new) == _record_size(old) + 10)
    _demand(old["header"][4:] == new["header"][4:])
    old_subs, new_subs = old["subrecords"], new["subrecords"]
    _demand(len(old_subs) == 2 and len(new_subs) == 3)
    index = form_id - 0x801
    label = f"K{index}"
    _demand([item["kind"] for item in old_subs] == [b"EDID", b"SNAM"])
    _demand([item["kind"] for item in new_subs] == [b"EDID", b"SNAM", b"TNAM"])
    _demand(old_subs[0]["header"] == new_subs[0]["header"])
    _demand(old_subs[1]["header"] == new_subs[1]["header"])
    _demand(old_subs[0]["data"] == _text(f"OGC_V4_{label}"))
    _demand(new_subs[0]["data"] == _text(f"OGC_V5_{label}"))
    _demand(old_subs[1]["data"] == new_subs[1]["data"] == bytes((SCALAR_FINGERPRINTS[label],)))
    _demand(new_subs[2]["data"] == struct.pack("<I", TEXTURE_SET_IDS[label]))


def _validate_ltex_group_delta(old: dict[str, Any], new: dict[str, Any]) -> None:
    _demand(old["kind"] == new["kind"] == "group")
    _demand(old["header"][4:] == new["header"][4:])
    _demand(old["header"][4:8] == b"LTEX")
    _demand(_group_size(new) == _group_size(old) + 30)
    old_children, new_children = old["children"], new["children"]
    _demand(len(old_children) == len(new_children) == 3)
    expected = (0x801, 0x802, 0x803)
    for old_child, new_child, form_id in zip(old_children, new_children, expected):
        _demand(_record_id(old_child) == form_id)
        _validate_ltex_delta(old_child, new_child)


def validate_v4_to_v5_differential(old_payload: bytes, new_payload: bytes) -> None:
    """Enforce the complete, exact v4→v5 byte/structure allowlist.

    The sole permitted semantic additions are one TXST group with exactly the
    three expected records and one four-byte TNAM target in each controlled
    LTEX.  Necessary size/count fields (LTEX group/record sizes and TES4 HEDR
    record count) and the same-length v4→v5 identity bytes are checked
    explicitly.  Every WRLD/CELL/LAND node, complete header, and payload is
    otherwise compared byte-for-byte, so an aligned or shifted mutation cannot
    pass through a reduced parser projection.
    """
    old = _differential_tree(old_payload)
    new = _differential_tree(new_payload)
    _demand(len(new_payload) == len(old_payload) + 243)
    _demand(len(old) == 3 and len(new) == 4)
    _validate_tes4_delta(old[0], new[0])
    _validate_ltex_group_delta(old[1], new[1])
    _validate_txst_group(new[2])
    _demand(old[2]["kind"] == new[3]["kind"] == "group")
    _demand(old_payload[old[2]["start"] : old[2]["end"]] ==
            new_payload[new[3]["start"] : new[3]["end"]])


def _canonical_without_hash(value: dict[str, Any]) -> bytes:
    payload = dict(value)
    payload.pop("spec_sha256", None)
    return json.dumps(payload, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def _validate_delta(value: Any) -> dict[str, Any]:
    expected = {
        "spec_sha256", "schema", "base_semantic_fixture_sha256", "base_artifact_sha256",
        "event", "contract", "generator_id", "artifact_id", "plugin_name",
        "worldspace_edid", "ltex_edids", "scalar_field", "scalar_name",
        "scalar_fingerprints", "texture_set_records", "artifact_binding", "evidence",
    }
    if not isinstance(value, dict) or set(value) != expected:
        raise ContractError("v5-spec-fields-refused")
    if value["schema"] != SCHEMA or value["event"] != EVENT or value["contract"] != CONTRACT:
        raise ContractError("v5-spec-identity-refused")
    if value["base_semantic_fixture_sha256"] != BASE_SEMANTIC_FIXTURE_SHA256 or value["base_artifact_sha256"] != BASE_ARTIFACT_SHA256:
        raise ContractError("v5-base-identity-refused")
    spec_hash = value["spec_sha256"]
    if not isinstance(spec_hash, str) or len(spec_hash) != 64 or any(ch not in "0123456789abcdef" for ch in spec_hash):
        raise ContractError("v5-spec-hash-format-refused")
    if hashlib.sha256(_canonical_without_hash(value)).hexdigest() != spec_hash:
        raise ContractError("v5-spec-hash-refused")
    if value["generator_id"] != GENERATOR_ID or value["artifact_id"] != ARTIFACT_ID or value["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v5-artifact-identity-refused")
    if not isinstance(value["worldspace_edid"], str) or value["worldspace_edid"] != "OGC_LandTextureSelectionV4World":
        raise ContractError("v5-worldspace-edid-refused")
    if set(value["ltex_edids"]) != set(EXPECTED_TEXTURE_IDS) or any(
        value["ltex_edids"][label] != f"OGC_V5_{label}" for label in EXPECTED_TEXTURE_IDS
    ):
        raise ContractError("v5-ltex-edid-refused")
    if value["scalar_field"] != SCALAR_FIELD or value["scalar_name"] != SCALAR_NAME:
        raise ContractError("v5-scalar-identity-refused")
    if set(value["scalar_fingerprints"]) != set(EXPECTED_TEXTURE_IDS) or any(
        isinstance(value["scalar_fingerprints"][label], bool)
        or not isinstance(value["scalar_fingerprints"][label], int)
        or not 0 <= value["scalar_fingerprints"][label] <= 127
        for label in EXPECTED_TEXTURE_IDS
    ) or len(set(value["scalar_fingerprints"].values())) != 3:
        raise ContractError("v5-scalar-domain-refused")
    texture_sets = value["texture_set_records"]
    if not isinstance(texture_sets, dict) or set(texture_sets) != set(EXPECTED_TEXTURE_IDS):
        raise ContractError("v5-texture-set-records-refused")
    if any(texture_sets[label] != {"project_local_id": f"0x00080{4 + index:X}", "label": label}
           for index, label in enumerate(("K0", "K1", "K2"))):
        raise ContractError("v5-texture-set-records-refused")
    binding = value["artifact_binding"]
    if not isinstance(binding, dict) or set(binding) != {"artifact_sha256", "artifact_size"}:
        raise ContractError("v5-artifact-binding-refused")
    if not isinstance(binding["artifact_sha256"], str) or len(binding["artifact_sha256"]) != 64 or any(ch not in "0123456789abcdef" for ch in binding["artifact_sha256"]):
        raise ContractError("v5-artifact-hash-refused")
    if isinstance(binding["artifact_size"], bool) or not isinstance(binding["artifact_size"], int) or not 1 <= binding["artifact_size"] <= 1024 * 1024:
        raise ContractError("v5-artifact-size-refused")
    evidence = value["evidence"]
    if not isinstance(evidence, dict) or set(evidence) != {
        "xedit_commit", "xedit_location", "mutagen_commit", "mutagen_location",
        "commonlib_commit", "commonlib_location",
    }:
        raise ContractError("v5-evidence-fields-refused")
    return value


def load_spec() -> tuple[dict[str, Any], str]:
    raw = _validate_delta(_unique_json(_read_held_file(SPEC_PATH, MAX_SPEC_BYTES), "v5-spec"))
    base, _ = _v3.load_spec()
    spec = copy.deepcopy(base)
    spec.update({
        "schema": SCHEMA,
        "event": EVENT,
        "contract": CONTRACT,
        "fixture_sha256": raw["spec_sha256"],
        "worldspace": {"form_id": "0x000800", "edid": raw["worldspace_edid"]},
        "artifact_binding": {
            "generator_id": GENERATOR_ID,
            "artifact_id": ARTIFACT_ID,
            "plugin_name": PLUGIN_NAME,
            **raw["artifact_binding"],
        },
        "provenance": {
            "owner": "project-authored",
            "assets": "none",
            "native_execution": False,
            "source_evidence": "v5 differential adds only project-owned asset-free TXST records and LTEX TNAM links; no expected engine labels",
            "format_evidence": "xEdit 93cc0bc5a1251936c3c7859eee3150eda12a62d7:Core/wbDefinitionsTES5.pas:5258-5277,8000-8015; Mutagen 8c353751dfe442d5bfa943f142543a2416b624e8:TextureSet.xml:3-16,LandscapeTexture.xml:3-19",
        },
        "v5_scalar_fingerprints": dict(raw["scalar_fingerprints"]),
        "texture_set_records": copy.deepcopy(raw["texture_set_records"]),
    })
    return spec, raw["spec_sha256"]


def validate_spec() -> dict[str, Any]:
    spec, _ = load_spec()
    if spec["artifact_binding"]["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v5-spec-plugin-refused")
    return spec


def point_case_mapping(spec: dict[str, Any]) -> tuple[tuple[int, int], ...]:
    result: list[tuple[int, int]] = []
    for case_index, case in enumerate(spec["cases"]):
        result.extend((case_index, ordinal) for ordinal in range(len(case["request"]["points"])))
    if len(result) != POINT_COUNT:
        raise ContractError("v5-point-count-refused")
    return tuple(result)


def scalar_fingerprint(label: str) -> int:
    if label not in SCALAR_FINGERPRINTS:
        raise ContractError("v5-scalar-label-refused")
    return SCALAR_FINGERPRINTS[label]


def scalar_admission_failure(index: int) -> str:
    """Return the producer's bounded scalar-admission code for one K index."""
    if isinstance(index, bool) or not isinstance(index, int):
        raise ContractError("v5-scalar-index-refused")
    if not 0 <= index < len(SCALAR_ADMISSION_FAILURES):
        raise ContractError("v5-scalar-index-refused")
    return SCALAR_ADMISSION_FAILURES[index]


def classify_texture_set_result(
    *,
    returned_present: bool = True,
    returned_form_id: int | None,
    source_count: int,
    texture_set_label: str | None = None,
) -> dict[str, Any]:
    """Classify a returned texture using only pointer-bound fixture identities.

    ``texture_set_label`` models an internal pointer comparison to an admitted
    TXST.  It is never serialized and zero-ID/source-less objects may only be
    classified through this relation.
    """
    if not isinstance(returned_present, bool):
        raise ContractError("v5-classifier-presence-refused")
    if not returned_present:
        if returned_form_id is not None:
            raise ContractError("v5-classifier-null-form-id-refused")
        return {"label": None, "identity_relation": "no-texture"}
    if returned_form_id is None or isinstance(returned_form_id, bool) or returned_form_id < 0:
        raise ContractError("v5-classifier-form-id-refused")
    if isinstance(source_count, bool) or not isinstance(source_count, int) or not 0 <= source_count <= 2:
        raise ContractError("v5-classifier-source-count-refused")
    if texture_set_label is not None and texture_set_label not in (*SCALAR_FINGERPRINTS, "other", "null", "ambiguous"):
        raise ContractError("v5-classifier-texture-set-label-refused")
    if texture_set_label in SCALAR_FINGERPRINTS and returned_form_id == EXPECTED_TEXTURE_IDS[texture_set_label]:
        return {"label": texture_set_label, "identity_relation": "direct-form"}
    if returned_form_id != 0:
        return {"failure": "unexpected-texture-provenance-nonzero-id-refused"}
    if source_count:
        return {"failure": "unexpected-texture-provenance-anonymous-source-refused"}
    if texture_set_label == "null":
        return {"failure": "unexpected-texture-provenance-anonymous-texture-set-null-refused"}
    if texture_set_label == "ambiguous":
        return {"failure": "unexpected-texture-provenance-anonymous-ambiguous-refused"}
    if texture_set_label not in SCALAR_FINGERPRINTS:
        return {"failure": "unexpected-texture-provenance-anonymous-texture-set-refused"}
    return {"label": texture_set_label, "identity_relation": "anonymous-texture-set"}


classify_texture_result = classify_texture_set_result
