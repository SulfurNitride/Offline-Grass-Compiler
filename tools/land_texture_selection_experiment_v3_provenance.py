#!/usr/bin/env python3
"""Closed v3-provenance contract layered over the frozen v3 fixture.

The fixture bytes and manifest remain owned by the frozen v3 contract.  This
module only gives the next probe and its normalizer a distinct namespace and a
bounded, identity-free diagnostic for an unexpected LAND texture pointer.
It never launches a runtime and never serializes pointers, unknown FormIDs,
source names, or paths.
"""

from __future__ import annotations

import importlib.util
from pathlib import Path
from typing import Any, Iterable

try:
    import land_texture_selection_experiment_v3 as _v3
except ModuleNotFoundError:
    _spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v3",
        Path(__file__).with_name("land_texture_selection_experiment_v3.py"),
    )
    if _spec is None or _spec.loader is None:
        raise RuntimeError("frozen v3 contract is unavailable")
    _v3 = importlib.util.module_from_spec(_spec)
    _spec.loader.exec_module(_v3)


ContractError = _v3.ContractError
ROOT = _v3.ROOT
SPEC_PATH = _v3.SPEC_PATH
SCHEMA = _v3.SCHEMA
EVENT = _v3.EVENT
CONTRACT = "ogc-land-texture-selection-staging-v3-provenance"
OBSERVATION_SCHEMA = 2
OBSERVATION_EVENT = "land-texture-observation-v3-provenance"
TERMINAL_EVENT = "land-texture-observation-terminal-v3-provenance"
RUNTIME_TARGET = _v3.RUNTIME_TARGET
GENERATOR_ID = _v3.GENERATOR_ID
ARTIFACT_ID = _v3.ARTIFACT_ID
PLUGIN_NAME = _v3.PLUGIN_NAME
SEMANTIC_FIXTURE_SHA256 = _v3.SEMANTIC_FIXTURE_SHA256
ARTIFACT_SHA256 = _v3.ARTIFACT_SHA256
ARTIFACT_SIZE = _v3.ARTIFACT_SIZE
MODE = "land-texture-v3-provenance"
PROVENANCE_FAILURE = "unexpected-texture-provenance"
LAND_UNAVAILABLE_FAILURE = "land-provenance-unavailable"
PROVENANCE_CONTRACT_FAILURE = "unexpected-texture-provenance-contract-refused"

ID_RELATIONS = (
    "equals-k0", "equals-k1", "equals-k2", "zero-form-id",
    "other-nonzero-form-id",
)
SOURCE_RELATIONS = (
    "no-or-empty-source", "single-fixture-source",
    "single-nonfixture-source", "multiple-sources",
)
LOADED_RELATIONS = ("def-only", "layer-only", "both", "neither")
FIXTURE_LABELS = ("K0", "K1", "K2")
PROVENANCE_FIELDS = frozenset({
    "case_index", "point_index", "id_relation", "source_relation",
    "loaded_relation", "def_fixture_mask", "layer_fixture_mask",
    "def_null_count", "def_fixture_count", "def_unexpected_count",
    "layer_null_count", "layer_fixture_count", "layer_unexpected_count",
})

# The old v3 module remains the sole validator/generator for the fixture.
load_spec = _v3.load_spec
_read_held_file = _v3._read_held_file
_unique_json = _v3._unique_json
_position = _v3._position
_bounded_string = _v3._bounded_string


def validate_loaded_relation_counts(
    loaded_relation: str,
    def_unexpected_count: int,
    layer_unexpected_count: int,
) -> None:
    """Require loaded-surface membership to agree with producer counts.

    The native producer classifies the returned non-fixture pointer while it
    walks each loaded-data array.  Membership in a surface therefore means
    that surface's unexpected count includes at least that pointer.
    """

    requirements = {
        "def-only": (True, False),
        "layer-only": (False, True),
        "both": (True, True),
        "neither": (False, False),
    }
    required = requirements.get(loaded_relation)
    if required is None:
        raise ContractError("provenance-loaded-relation-refused")
    if (required[0] and def_unexpected_count < 1) or (
        required[1] and layer_unexpected_count < 1
    ):
        raise ContractError("provenance-loaded-relation-count-refused")


def point_case_mapping(spec: dict[str, Any]) -> tuple[tuple[int, int], ...]:
    """Return the held spec's exact global-point to case mapping."""

    result: list[tuple[int, int]] = []
    for case_index, case in enumerate(spec["cases"]):
        result.extend((case_index, ordinal) for ordinal in range(
            len(case["request"]["points"])
        ))
    return tuple(result)


def _fixture_mask(entries: Iterable[str | None]) -> tuple[int, int, int, int]:
    entries = tuple(entries)
    if len(entries) != 4 and len(entries) != 24:
        raise ContractError("provenance-array-size-refused")
    mask = 0
    null_count = fixture_count = unexpected_count = 0
    for entry in entries:
        if entry is None:
            null_count += 1
        elif entry in FIXTURE_LABELS:
            fixture_count += 1
            mask |= 1 << FIXTURE_LABELS.index(entry)
        elif entry == "unexpected":
            unexpected_count += 1
        else:
            raise ContractError("provenance-array-value-refused")
    return mask, null_count, fixture_count, unexpected_count


def classify_provenance(
    *,
    case_index: int,
    point_index: int,
    returned_form_id: int,
    expected_form_ids: tuple[int, int, int],
    source_count: int,
    source_is_fixture: bool = False,
    def_entries: Iterable[str | None],
    layer_entries: Iterable[str | None],
    returned_in_def: bool,
    returned_in_layer: bool,
    spec: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Classify synthetic test inputs using the producer's fixed domains.

    The native producer performs the same category mapping from public
    CommonLib fields.  This pure function is deliberately used only for
    deterministic contract tests and cannot emit any caller-supplied identity.
    """

    if spec is None:
        spec, _ = load_spec()
    mapping = point_case_mapping(spec)
    if (
        isinstance(case_index, bool) or isinstance(point_index, bool)
        or not isinstance(case_index, int) or not isinstance(point_index, int)
        or point_index < 0 or point_index >= len(mapping)
        or mapping[point_index][0] != case_index
    ):
        raise ContractError("provenance-point-case-refused")
    if (
        not isinstance(returned_form_id, int)
        or isinstance(returned_form_id, bool)
        or not 0 <= returned_form_id <= 0xFFFFFFFF
        or not isinstance(expected_form_ids, tuple)
        or len(expected_form_ids) != 3
        or any(not isinstance(item, int) or not 0 <= item <= 0xFFFFFFFF
               for item in expected_form_ids)
    ):
        raise ContractError("provenance-form-id-refused")
    if returned_form_id in expected_form_ids:
        id_relation = ID_RELATIONS[expected_form_ids.index(returned_form_id)]
    elif returned_form_id == 0:
        id_relation = "zero-form-id"
    else:
        id_relation = "other-nonzero-form-id"
    if (
        isinstance(source_count, bool) or not isinstance(source_count, int)
        or source_count < 0
    ):
        raise ContractError("provenance-source-count-refused")
    if source_count == 0:
        source_relation = "no-or-empty-source"
    elif source_count > 1:
        source_relation = "multiple-sources"
    elif not isinstance(source_is_fixture, bool):
        raise ContractError("provenance-source-owner-refused")
    else:
        source_relation = (
            "single-fixture-source" if source_is_fixture
            else "single-nonfixture-source"
        )
    def_entries = tuple(def_entries)
    layer_entries = tuple(layer_entries)
    if len(def_entries) != 4 or len(layer_entries) != 24:
        raise ContractError("provenance-array-size-refused")
    def_mask, def_null, def_fixture, def_unexpected = _fixture_mask(def_entries)
    layer_mask, layer_null, layer_fixture, layer_unexpected = _fixture_mask(layer_entries)
    if not isinstance(returned_in_def, bool) or not isinstance(returned_in_layer, bool):
        raise ContractError("provenance-loaded-membership-refused")
    if returned_in_def and returned_in_layer:
        loaded_relation = "both"
    elif returned_in_def:
        loaded_relation = "def-only"
    elif returned_in_layer:
        loaded_relation = "layer-only"
    else:
        loaded_relation = "neither"
    validate_loaded_relation_counts(
        loaded_relation, def_unexpected, layer_unexpected
    )
    return {
        "case_index": case_index,
        "point_index": point_index,
        "id_relation": id_relation,
        "source_relation": source_relation,
        "loaded_relation": loaded_relation,
        "def_fixture_mask": def_mask,
        "layer_fixture_mask": layer_mask,
        "def_null_count": def_null,
        "def_fixture_count": def_fixture,
        "def_unexpected_count": def_unexpected,
        "layer_null_count": layer_null,
        "layer_fixture_count": layer_fixture,
        "layer_unexpected_count": layer_unexpected,
    }
