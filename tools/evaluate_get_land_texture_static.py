#!/usr/bin/env python3
"""Evaluate the deliberately fail-closed GetLandTexture static boundary.

This is not a selector and does not synthesize a texture.  It exposes only the
bounded refusal produced by the authenticated structural specification.  The
small v7 content bridge is retained as a provenance-only classifier for tests
and cannot admit controlled pointers or production integration.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import sys
from typing import Any

try:
    import get_land_texture_static_ir as ir
except ModuleNotFoundError:  # python3 -I direct-script support
    _IR_PATH = Path(__file__).with_name("get_land_texture_static_ir.py")
    _IR_SPEC = importlib.util.spec_from_file_location("get_land_texture_static_ir", _IR_PATH)
    if _IR_SPEC is None or _IR_SPEC.loader is None:
        raise RuntimeError("static IR analyzer unavailable")
    ir = importlib.util.module_from_spec(_IR_SPEC)
    sys.modules["get_land_texture_static_ir"] = ir
    _IR_SPEC.loader.exec_module(ir)


CONTENT_LABELS = {
    "K0-content": "K0",
    "K1-content": "K1",
    "K2-content": "K2",
    "empty-content": "empty",
    "other-content": "other",
    "invalid-content": "invalid",
}
PROVENANCE_FIELDS = {
    "pointer_relation", "nested_form_id", "nested_source", "content_relation",
}


def _refusal(reason: str, *, stage: str = "nested-content-gate") -> dict[str, object]:
    return {
        "schema": 1,
        "event": "tes-get-land-texture-content-provenance",
        "status": "refused",
        "stage": stage,
        "reason": reason,
        "selection_admitted": False,
        "production_integration": False,
    }


def classify_v7_nested_content(facts: dict[str, Any]) -> dict[str, object]:
    """Classify only the exact v6-observed anonymous nested state.

    All inputs are enums rather than pointers, IDs, names, paths, or bytes.
    A K label is a provenance observation and never a selected texture.
    """
    if not isinstance(facts, dict) or set(facts) != PROVENANCE_FIELDS:
        return _refusal("content-facts-shape-refused")
    if not all(isinstance(facts[key], str) for key in PROVENANCE_FIELDS):
        return _refusal("content-facts-type-refused")
    if facts["pointer_relation"] != "other":
        return _refusal("nested-pointer-not-other")
    if facts["nested_form_id"] != "zero-form-id":
        return _refusal("nested-form-id-not-zero")
    if facts["nested_source"] != "no-or-empty-source":
        return _refusal("nested-source-not-empty")
    relation = facts["content_relation"]
    if relation not in CONTENT_LABELS:
        return _refusal("content-relation-invalid")
    if relation not in {"K0-content", "K1-content", "K2-content"}:
        return _refusal(f"content-relation-{CONTENT_LABELS[relation]}-refused")
    return {
        "schema": 1,
        "event": "tes-get-land-texture-content-provenance",
        "status": "provenance-only",
        "stage": "anonymous-nested-content-gate",
        "content_label": CONTENT_LABELS[relation],
        "selection_admitted": False,
        "production_integration": False,
    }


def evaluate_static_ir(spec: dict[str, object]) -> dict[str, object]:
    """Return a typed refusal; no selector result exists at this boundary."""
    ir.validate_spec(spec)
    boundary = spec["semantic_boundary"]
    assert isinstance(boundary, dict)
    return {
        "schema": 1,
        "event": "tes-get-land-texture-static-evaluation",
        "runtime": ir.RUNTIME,
        "status": "refused",
        "selection": "not-admitted",
        "selection_admitted": False,
        "production_integration": False,
        "reason": boundary["refusal_reason"],
        "next_decisive_helper": boundary["next_decisive_helper"],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        spec, _ = ir.read_json(args.spec.absolute())
        result = evaluate_static_ir(spec)
        encoded = (json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
        if len(encoded) > ir.MAX_RESULT_BYTES:
            raise ir.StaticIrError("evaluation result refused")
    except (OSError, ir.StaticIrError, ValueError, TypeError, KeyError):
        print("GetLandTexture static evaluation refused: bounded-boundary-failure", file=sys.stderr)
        return 2
    print(encoded.decode("ascii"), end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
