#!/usr/bin/env python3
"""Closed v4 LAND contract for scalar-fingerprint provenance observations.

The v4 fixture is a differential of the frozen v3 fixture.  It changes only
versioned identity labels and one schema-supported LTEX SNAM byte per K record;
it does not embed an engine answer or an expected GetLandTexture selection.
"""

from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
from pathlib import Path
from typing import Any

try:
    import land_texture_selection_experiment_v3 as _v3
except ModuleNotFoundError:
    _module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v3",
        Path(__file__).with_name("land_texture_selection_experiment_v3.py"),
    )
    if _module_spec is None or _module_spec.loader is None:
        raise RuntimeError("frozen v3 contract is unavailable")
    _v3 = importlib.util.module_from_spec(_module_spec)
    _module_spec.loader.exec_module(_v3)


ContractError = _v3.ContractError
ROOT = _v3.ROOT
SPEC_PATH = Path(__file__).with_name("land_texture_selection_experiment_v4_spec.json")
MAX_SPEC_BYTES = 32 * 1024
SCHEMA = 4
EVENT = "land-texture-selection-experiment-v4"
CONTRACT = "ogc-land-texture-selection-staging-v4"
OBSERVATION_SCHEMA = 4
OBSERVATION_EVENT = "land-texture-observation-v4"
TERMINAL_EVENT = "land-texture-observation-terminal-v4"
ENVELOPE_EVENT = "land-texture-observation-envelope-v4"
RUNTIME_TARGET = "future-authorized-skyrim-runtime"
GENERATOR_ID = "ogc-land-texture-selection-plugin-fixture-v4"
ARTIFACT_ID = "ogc-land-texture-selection-plugin-v4"
PLUGIN_NAME = "OgcLandTextureSelectionFixtureV4.esp"
SEMANTIC_FIXTURE_SHA256 = "0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179"
ARTIFACT_SHA256 = "a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81"
ARTIFACT_SIZE = 120999
BASE_SEMANTIC_FIXTURE_SHA256 = "975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890"
BASE_ARTIFACT_SHA256 = "587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2"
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
LABELS = ("K0", "K1", "K2", None)
IDENTITY_RELATIONS = ("direct-form", "anonymous-fingerprint", "no-texture")
TEXTURE_FAILURES = (
    "unexpected-texture-provenance-contract-refused",
    "unexpected-texture-provenance-nonzero-id-refused",
    "unexpected-texture-provenance-anonymous-source-refused",
    "unexpected-texture-provenance-anonymous-fingerprint-refused",
    "unexpected-texture-provenance-anonymous-ambiguous-refused",
)
POINT_COUNT = 25
CASE_COUNT = 13
POSITION_KEYS = ("x", "y", "z")

_read_held_file = _v3._read_held_file
_unique_json = _v3._unique_json


def _canonical_without_hash(value: dict[str, Any]) -> bytes:
    payload = dict(value)
    payload.pop("spec_sha256", None)
    return json.dumps(payload, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def _validate_delta(value: Any) -> dict[str, Any]:
    expected = {
        "spec_sha256", "schema", "base_semantic_fixture_sha256", "base_artifact_sha256",
        "event", "contract", "generator_id", "artifact_id", "plugin_name",
        "worldspace_edid", "ltex_edids", "scalar_field", "scalar_name",
        "scalar_fingerprints", "artifact_binding", "evidence",
    }
    if not isinstance(value, dict) or set(value) != expected:
        raise ContractError("v4-spec-fields-refused")
    if value["schema"] != SCHEMA or value["event"] != EVENT or value["contract"] != CONTRACT:
        raise ContractError("v4-spec-identity-refused")
    if value["base_semantic_fixture_sha256"] != BASE_SEMANTIC_FIXTURE_SHA256 or value["base_artifact_sha256"] != BASE_ARTIFACT_SHA256:
        raise ContractError("v4-base-identity-refused")
    spec_hash = value["spec_sha256"]
    if not isinstance(spec_hash, str) or len(spec_hash) != 64 or any(ch not in "0123456789abcdef" for ch in spec_hash):
        raise ContractError("v4-spec-hash-format-refused")
    if hashlib.sha256(_canonical_without_hash(value)).hexdigest() != spec_hash:
        raise ContractError("v4-spec-hash-refused")
    if value["generator_id"] != GENERATOR_ID or value["artifact_id"] != ARTIFACT_ID or value["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v4-artifact-identity-refused")
    if not isinstance(value["worldspace_edid"], str) or value["worldspace_edid"] != "OGC_LandTextureSelectionV4World":
        raise ContractError("v4-worldspace-edid-refused")
    if set(value["ltex_edids"]) != set(EXPECTED_TEXTURE_IDS) or any(
        value["ltex_edids"][label] != f"OGC_V4_{label}" for label in EXPECTED_TEXTURE_IDS
    ):
        raise ContractError("v4-ltex-edid-refused")
    if value["scalar_field"] != SCALAR_FIELD or value["scalar_name"] != SCALAR_NAME:
        raise ContractError("v4-scalar-identity-refused")
    if set(value["scalar_fingerprints"]) != set(EXPECTED_TEXTURE_IDS) or any(
        isinstance(value["scalar_fingerprints"][label], bool)
        or not isinstance(value["scalar_fingerprints"][label], int)
        or not 0 <= value["scalar_fingerprints"][label] <= 127
        for label in EXPECTED_TEXTURE_IDS
    ) or len(set(value["scalar_fingerprints"].values())) != 3:
        raise ContractError("v4-scalar-domain-refused")
    binding = value["artifact_binding"]
    if not isinstance(binding, dict) or set(binding) != {"artifact_sha256", "artifact_size"}:
        raise ContractError("v4-artifact-binding-refused")
    if not isinstance(binding["artifact_sha256"], str) or len(binding["artifact_sha256"]) != 64 or any(ch not in "0123456789abcdef" for ch in binding["artifact_sha256"]):
        raise ContractError("v4-artifact-hash-refused")
    if isinstance(binding["artifact_size"], bool) or not isinstance(binding["artifact_size"], int) or not 1 <= binding["artifact_size"] <= 1024 * 1024:
        raise ContractError("v4-artifact-size-refused")
    evidence = value["evidence"]
    if not isinstance(evidence, dict) or set(evidence) != {
        "xedit_commit", "xedit_location", "mutagen_commit", "mutagen_location",
        "commonlib_commit", "commonlib_location",
    }:
        raise ContractError("v4-evidence-fields-refused")
    return value


def load_spec() -> tuple[dict[str, Any], str]:
    raw = _validate_delta(_unique_json(_read_held_file(SPEC_PATH, MAX_SPEC_BYTES), "v4-spec"))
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
            "source_evidence": "v4 differential adds only schema-supported LTEX SNAM scalar fingerprints; no expected engine labels",
            "format_evidence": "xEdit 93cc0bc5a1251936c3c7859eee3150eda12a62d7:Core/wbDefinitionsTES5.pas:8000-8015; Mutagen 8c353751dfe442d5bfa943f142543a2416b624e8:LandscapeTexture.xml:3-19",
        },
        "v4_scalar_fingerprints": dict(raw["scalar_fingerprints"]),
    })
    return spec, raw["spec_sha256"]


def validate_spec() -> dict[str, Any]:
    spec, _ = load_spec()
    if spec["artifact_binding"]["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v4-spec-plugin-refused")
    return spec


def point_case_mapping(spec: dict[str, Any]) -> tuple[tuple[int, int], ...]:
    result: list[tuple[int, int]] = []
    for case_index, case in enumerate(spec["cases"]):
        result.extend((case_index, ordinal) for ordinal in range(len(case["request"]["points"])))
    if len(result) != POINT_COUNT:
        raise ContractError("v4-point-count-refused")
    return tuple(result)


def scalar_fingerprint(label: str) -> int:
    if label not in SCALAR_FINGERPRINTS:
        raise ContractError("v4-scalar-label-refused")
    return SCALAR_FINGERPRINTS[label]


def scalar_admission_failure(index: int) -> str:
    """Return the producer's bounded scalar-admission code for one K index."""
    if isinstance(index, bool) or not isinstance(index, int):
        raise ContractError("v4-scalar-index-refused")
    if not 0 <= index < len(SCALAR_ADMISSION_FAILURES):
        raise ContractError("v4-scalar-index-refused")
    return SCALAR_ADMISSION_FAILURES[index]


def classify_texture_result(
    *,
    returned_present: bool = True,
    returned_form_id: int | None,
    source_count: int,
    scalar_value: int | None,
    pointer_label: str | None = None,
    fingerprints: tuple[int, int, int] | None = None,
) -> dict[str, Any]:
    """Classify only bounded synthetic identities for offline contract tests.

    ``pointer_label`` stands for an internal pointer comparison performed by
    the native probe; this helper never serializes that pointer.  The optional
    fingerprint tuple lets tests exercise the ambiguity branch without
    weakening the production contract's unique K0/K1/K2 values.
    """
    if not isinstance(returned_present, bool):
        raise ContractError("v4-classifier-presence-refused")
    if not returned_present:
        if returned_form_id is not None:
            raise ContractError("v4-classifier-null-form-id-refused")
        return {"label": None, "identity_relation": "no-texture"}
    if returned_form_id is None or (isinstance(returned_form_id, bool) or returned_form_id < 0):
        raise ContractError("v4-classifier-form-id-refused")
    if isinstance(source_count, bool) or not isinstance(source_count, int) or not 0 <= source_count <= 2:
        raise ContractError("v4-classifier-source-count-refused")
    if pointer_label is not None and pointer_label not in (*SCALAR_FINGERPRINTS, "other"):
        raise ContractError("v4-classifier-pointer-label-refused")
    if scalar_value is not None and (isinstance(scalar_value, bool) or not isinstance(scalar_value, int) or not 0 <= scalar_value <= 127):
        raise ContractError("v4-classifier-scalar-refused")
    values = fingerprints or tuple(SCALAR_FINGERPRINTS[label] for label in ("K0", "K1", "K2"))
    if len(values) != 3:
        raise ContractError("v4-classifier-fingerprint-count-refused")
    if pointer_label in SCALAR_FINGERPRINTS:
        if returned_form_id == EXPECTED_TEXTURE_IDS[pointer_label]:
            return {"label": pointer_label, "identity_relation": "direct-form"}
    if returned_form_id not in (None, 0):
        return {"failure": TEXTURE_FAILURES[1]}
    if source_count:
        return {"failure": TEXTURE_FAILURES[2]}
    if scalar_value is None:
        return {"failure": TEXTURE_FAILURES[3]}
    matches = [index for index, value in enumerate(values) if value == scalar_value]
    if not matches:
        return {"failure": TEXTURE_FAILURES[3]}
    if len(matches) != 1:
        return {"failure": TEXTURE_FAILURES[4]}
    return {
        "label": ("K0", "K1", "K2")[matches[0]],
        "identity_relation": "anonymous-fingerprint",
    }
