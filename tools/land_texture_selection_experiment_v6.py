#!/usr/bin/env python3
"""Closed v6 contract for nested texture-set provenance only.

The v6 diagnostic reuses the immutable v5 fixture and artifact bytes.  It adds
no fixture records and never treats nested provenance as an engine selection
result or as production sampler input.
"""

from __future__ import annotations

import copy
import importlib.util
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
SPEC_PATH = Path(__file__).with_name("land_texture_selection_experiment_v5_spec.json")
SCHEMA = 6
EVENT = "land-texture-selection-experiment-v6"
CONTRACT = "ogc-land-texture-selection-staging-v6"
OBSERVATION_SCHEMA = 6
OBSERVATION_EVENT = "land-texture-observation-v6"
TERMINAL_EVENT = "land-texture-observation-terminal-v6"
ENVELOPE_EVENT = "land-texture-observation-envelope-v6"
RUNTIME_TARGET = "future-authorized-skyrim-runtime"
GENERATOR_ID = "ogc-land-texture-selection-plugin-fixture-v5"
ARTIFACT_ID = "ogc-land-texture-selection-probe-v6"
PLUGIN_NAME = "OgcLandTextureSelectionFixtureV5.esp"
SEMANTIC_FIXTURE_SHA256 = _v5.SEMANTIC_FIXTURE_SHA256
ARTIFACT_SHA256 = _v5.ARTIFACT_SHA256
ARTIFACT_SIZE = _v5.ARTIFACT_SIZE
WORLDSPACE_ID = _v5.WORLDSPACE_ID
EXPECTED_TEXTURE_IDS = dict(_v5.EXPECTED_TEXTURE_IDS)
TEXTURE_SET_IDS = dict(_v5.TEXTURE_SET_IDS)
POINT_COUNT = _v5.POINT_COUNT
CASE_COUNT = _v5.CASE_COUNT
LABELS = _v5.LABELS
IDENTITY_RELATIONS = _v5.IDENTITY_RELATIONS
POSITION_KEYS = _v5.POSITION_KEYS
NESTED_POINTER_RELATIONS = ("T0", "T1", "T2", "other")
NESTED_ID_RELATIONS = (
    "equals-T0-form-id", "equals-T1-form-id", "equals-T2-form-id",
    "zero-form-id", "other-nonzero-form-id",
)
NESTED_SOURCE_RELATIONS = (
    "no-or-empty-source", "single-fixture-source",
    "single-nonfixture-source", "multiple-sources",
)
NESTED_FAILURE = "unexpected-texture-provenance-anonymous-nested-texture-set-refused"
NESTED_INVARIANT_FAILURE = "unexpected-texture-provenance-nested-invariant-refused"
TEXTURE_FAILURES = (
    "unexpected-texture-provenance-contract-refused",
    "unexpected-texture-provenance-nonzero-id-refused",
    "unexpected-texture-provenance-anonymous-source-refused",
    "unexpected-texture-provenance-anonymous-texture-set-null-refused",
    NESTED_FAILURE,
    NESTED_INVARIANT_FAILURE,
    "unexpected-texture-provenance-anonymous-ambiguous-refused",
)

_read_held_file = _v5._read_held_file
_unique_json = _v5._unique_json


def load_spec() -> tuple[dict[str, Any], str]:
    base, _ = _v5.load_spec()
    spec = copy.deepcopy(base)
    spec.update({
        "schema": SCHEMA,
        "event": EVENT,
        "contract": CONTRACT,
        "fixture_sha256": SEMANTIC_FIXTURE_SHA256,
        "artifact_binding": {
            "generator_id": GENERATOR_ID,
            "artifact_id": ARTIFACT_ID,
            "plugin_name": PLUGIN_NAME,
            "artifact_sha256": ARTIFACT_SHA256,
            "artifact_size": ARTIFACT_SIZE,
        },
        "provenance": {
            "owner": "project-authored",
            "assets": "none",
            "native_execution": False,
            "source_evidence": "v6 classifies only bounded nested TXST provenance on an admitted v5 surface",
        },
    })
    return spec, SEMANTIC_FIXTURE_SHA256


def validate_spec() -> dict[str, Any]:
    spec, _ = load_spec()
    if spec["artifact_binding"]["plugin_name"] != PLUGIN_NAME:
        raise ContractError("v6-spec-plugin-refused")
    return spec


def point_case_mapping(spec: dict[str, Any]) -> tuple[tuple[int, int], ...]:
    return _v5.point_case_mapping(spec)


def _checked_fixture_ids(fixture_form_ids: Any) -> tuple[int, int, int]:
    if not isinstance(fixture_form_ids, (tuple, list)) or len(fixture_form_ids) != 3:
        raise ContractError("v6-fixture-form-ids-refused")
    values = tuple(fixture_form_ids)
    if any(isinstance(value, bool) or not isinstance(value, int) or value == 0
           or not 0 <= value <= 0xFFFFFFFF for value in values):
        raise ContractError("v6-fixture-form-ids-refused")
    if len(set(values)) != 3:
        raise ContractError("v6-fixture-form-ids-refused")
    return values


def classify_nested_source(
    *,
    array_present: bool,
    source_count: int,
    first_source_is_fixture: bool,
    first_source_present: bool,
) -> str:
    """Mirror the native TESFileArray source classification.

    A one-entry array whose entry is null is not evidence of a nonfixture
    owner.  It is the same no-or-empty category as an absent or empty array.
    This pure model is kept aligned with the compiled helper used by the
    native probe and is deliberately limited to bounded categories.
    """
    if (not isinstance(array_present, bool) or
            not isinstance(source_count, int) or isinstance(source_count, bool) or
            not 0 <= source_count <= 0xFFFF or
            not isinstance(first_source_is_fixture, bool) or
            not isinstance(first_source_present, bool)):
        raise ContractError("v6-source-array-refused")
    if (not array_present or source_count == 0 or
            (source_count == 1 and not first_source_present)):
        return "no-or-empty-source"
    if source_count != 1:
        return "multiple-sources"
    return "single-fixture-source" if first_source_is_fixture else "single-nonfixture-source"


def classify_nested_provenance(
    *,
    pointer_relation: str,
    nested_form_id: int,
    fixture_form_ids: Any = (0x804, 0x805, 0x806),
    source_relation: str,
) -> dict[str, str]:
    """Classify only bounded nested pointer/ID/source relations.

    Pointer equality is an internal observation.  This return value contains
    categories only; it never contains a pointer, address, FormID, or source
    identity.  A controlled pointer is accepted only with its corresponding
    effective FormID and exact fixture ownership.
    """
    ids = _checked_fixture_ids(fixture_form_ids)
    if pointer_relation not in NESTED_POINTER_RELATIONS:
        raise ContractError("v6-pointer-relation-refused")
    if source_relation not in NESTED_SOURCE_RELATIONS:
        raise ContractError("v6-source-relation-refused")
    if (isinstance(nested_form_id, bool) or not isinstance(nested_form_id, int)
            or not 0 <= nested_form_id <= 0xFFFFFFFF):
        raise ContractError("v6-nested-form-id-refused")
    if nested_form_id == 0:
        id_relation = "zero-form-id"
    elif nested_form_id == ids[0]:
        id_relation = "equals-T0-form-id"
    elif nested_form_id == ids[1]:
        id_relation = "equals-T1-form-id"
    elif nested_form_id == ids[2]:
        id_relation = "equals-T2-form-id"
    else:
        id_relation = "other-nonzero-form-id"
    result = {
        "nested_pointer_relation": pointer_relation,
        "nested_id_relation": id_relation,
        "nested_source_relation": source_relation,
    }
    if pointer_relation != "other":
        expected = f"equals-{pointer_relation}-form-id"
        if id_relation != expected or source_relation != "single-fixture-source":
            result["failure"] = NESTED_INVARIANT_FAILURE
    return result


def classify_texture_result(
    *,
    returned_present: bool,
    returned_form_id: int | None,
    returned_source_relation: str,
    nested_pointer_relation: str | None = None,
    nested_form_id: int | None = None,
    nested_source_relation: str | None = None,
) -> dict[str, Any]:
    """Native-equivalent model for direct/null/anonymous texture branches."""
    if not isinstance(returned_present, bool):
        raise ContractError("v6-returned-presence-refused")
    if not returned_present:
        if returned_form_id is not None:
            raise ContractError("v6-null-form-id-refused")
        return {"label": None, "identity_relation": "no-texture"}
    if (returned_form_id is None or isinstance(returned_form_id, bool)
            or not 0 <= returned_form_id <= 0xFFFFFFFF):
        raise ContractError("v6-returned-form-id-refused")
    if returned_source_relation not in NESTED_SOURCE_RELATIONS:
        raise ContractError("v6-returned-source-relation-refused")
    if returned_form_id != 0:
        return {"failure": "unexpected-texture-provenance-nonzero-id-refused"}
    if returned_source_relation != "no-or-empty-source":
        return {"failure": "unexpected-texture-provenance-anonymous-source-refused"}
    if nested_pointer_relation is None:
        return {"failure": "unexpected-texture-provenance-anonymous-texture-set-null-refused"}
    if nested_form_id is None or nested_source_relation is None:
        raise ContractError("v6-nested-observation-required")
    nested = classify_nested_provenance(
        pointer_relation=nested_pointer_relation,
        nested_form_id=nested_form_id,
        source_relation=nested_source_relation,
    )
    if "failure" in nested:
        return nested
    return {"failure": NESTED_FAILURE, **nested}
