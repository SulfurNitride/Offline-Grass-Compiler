#!/usr/bin/env python3
"""Evaluate the PE correspondence result without selecting a texture."""

from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import sys

try:
    import validate_get_land_texture_pe_correspondence as validator
except ModuleNotFoundError:  # python3 -I direct-script support
    _PATH = Path(__file__).with_name("validate_get_land_texture_pe_correspondence.py")
    _SPEC = importlib.util.spec_from_file_location(
        "validate_get_land_texture_pe_correspondence", _PATH,
    )
    if _SPEC is None or _SPEC.loader is None:
        raise RuntimeError("PE correspondence validator unavailable")
    validator = importlib.util.module_from_spec(_SPEC)
    sys.modules["validate_get_land_texture_pe_correspondence"] = validator
    _SPEC.loader.exec_module(validator)


def evaluate(spec_path: Path) -> dict[str, object]:
    summary = validator.validate(spec_path)
    if summary["conclusion"] != "standard-section-mapping-preserves-interval":
        raise validator.ir.CorrespondenceError("unsupported correspondence conclusion")
    return {
        "schema": 1,
        "event": "tes-get-land-texture-pe-correspondence-evaluation",
        "runtime": validator.ir.RUNTIME,
        "status": "refused",
        "selection": "not-admitted",
        "selection_admitted": False,
        "production_integration": False,
        "reason": "static-correspondence-not-selection",
        "conclusion": summary["conclusion"],
        "next_decisive_step": "new-reviewed-loaded-code-byte-attestation",
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        print(json.dumps(evaluate(args.spec), sort_keys=True, separators=(",", ":")))
        return 0
    except (OSError, validator.ir.CorrespondenceError, ValueError, TypeError, KeyError):
        print("GetLandTexture PE correspondence evaluation refused: bounded-boundary-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
