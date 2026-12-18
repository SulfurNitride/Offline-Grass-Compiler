#!/usr/bin/env python3
"""Evaluate the F-282 structural boundary without selecting a texture.

Zydis decoding is evidence about instruction structure only.  This evaluator
therefore always returns a typed refusal and keeps production integration
disabled; it cannot promote a decoder result into LAND sampling behavior.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import sys

try:
    import validate_get_land_texture_zydis_ir as validator
except ModuleNotFoundError:  # python3 -I direct-script support
    _PATH = Path(__file__).with_name("validate_get_land_texture_zydis_ir.py")
    _SPEC = importlib.util.spec_from_file_location(
        "validate_get_land_texture_zydis_ir", _PATH,
    )
    if _SPEC is None or _SPEC.loader is None:
        raise RuntimeError("Zydis IR validator unavailable")
    validator = importlib.util.module_from_spec(_SPEC)
    sys.modules["validate_get_land_texture_zydis_ir"] = validator
    _SPEC.loader.exec_module(validator)


def evaluate(spec: dict[str, object]) -> dict[str, object]:
    # validate() also authenticates pinned source identities; use a temporary
    # in-memory contract check here by invoking the same structural checks.
    fields = {"schema", "event", "runtime", "target", "helper", "source_pins",
              "zydis", "semantic_boundary"}
    if not isinstance(spec, dict) or set(spec) != fields:
        raise validator.ir.ZydisIrError("spec shape refused")
    # The validator's public API needs a file for authenticated JSON.  The
    # canonical CLI calls validate() below; this function is intentionally
    # private-safe and repeats only the immutable semantic boundary check.
    boundary = spec["semantic_boundary"]
    if not isinstance(boundary, dict) or boundary.get("production_integration") is not False:
        raise validator.ir.ZydisIrError("production boundary refused")
    validator._validate_target(spec["target"])
    validator._validate_helper_metadata(spec["helper"])
    validator._validate_sources(spec["source_pins"])
    validator.ir._validate_helper_result(spec["zydis"])
    if boundary.get("status") != "structural-only-refused":
        raise validator.ir.ZydisIrError("structural status refused")
    failure = spec["zydis"].get("failure")  # type: ignore[union-attr]
    reason = failure.get("reason") if isinstance(failure, dict) else "selector-semantics-unproven"
    return {
        "schema": 1,
        "event": "tes-get-land-texture-zydis-evaluation",
        "runtime": validator.ir.RUNTIME,
        "status": "refused",
        "selection": "not-admitted",
        "selection_admitted": False,
        "production_integration": False,
        "reason": reason,
        "next_decisive_helper": boundary["next_decisive_helper"],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        # Loading through the authenticated JSON boundary rejects symlinks,
        # duplicate fields, oversized payloads, and non-ASCII data.
        spec, _ = validator.ir.static_ir.read_json(args.spec.absolute())
        result = evaluate(spec)
        payload = (json.dumps(result, sort_keys=True, separators=(",", ":"),
                              ensure_ascii=True) + "\n").encode("ascii")
        if len(payload) > validator.ir.MAX_RESULT_BYTES:
            raise validator.ir.ZydisIrError("evaluation result bound refused")
        sys.stdout.buffer.write(payload)
        return 0
    except (OSError, validator.ir.ZydisIrError, ValueError, TypeError, KeyError):
        print("GetLandTexture Zydis evaluation refused: bounded-boundary-failure",
              file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
