#!/usr/bin/env python3
"""Validate the canonical, privacy-safe GetLandTexture static IR contract.

The default operation validates only the tracked semantic specification and
its pinned repository sources.  Supplying both explicit ``--image`` and
``--address-library`` paths additionally reruns the authenticated analyzer and
requires a byte-for-byte semantic match with the specification.  This tool
never emits the supplied paths or executable/address-library content.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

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


def _bounded_json(value: object) -> str:
    encoded = (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if len(encoded) > ir.MAX_RESULT_BYTES:
        raise ir.StaticIrError("validation result refused")
    return encoded.decode("ascii")


def validate(
    spec_path: Path,
    *,
    source_root: Path = ir.ROOT,
    image: Path | None = None,
    address_library: Path | None = None,
) -> dict[str, object]:
    if (image is None) != (address_library is None):
        raise ir.StaticIrError("authenticated inputs must be paired")
    spec, spec_bytes = ir.read_json(spec_path)
    summary = ir.validate_spec(spec, source_root=source_root)
    if image is not None and address_library is not None:
        observed = ir.analyze_inputs(image, address_library)
        if observed != spec:
            raise ir.StaticIrError("authenticated analyzer result differs from spec")
        summary = dict(summary)
        summary["authenticated_inputs"] = True
    else:
        summary = dict(summary)
        summary["authenticated_inputs"] = False
    summary["spec_sha256"] = hashlib.sha256(spec_bytes).hexdigest()
    return summary


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--spec", type=Path, required=True)
    parser.add_argument("--source-root", type=Path, default=ir.ROOT)
    parser.add_argument("--image", type=Path)
    parser.add_argument("--address-library", type=Path)
    args = parser.parse_args(argv)
    try:
        result = validate(
            args.spec.absolute(),
            source_root=args.source_root.absolute(),
            image=args.image,
            address_library=args.address_library,
        )
        output = _bounded_json(result)
    except (OSError, ir.StaticIrError, ValueError, TypeError, KeyError):
        print("GetLandTexture static IR validation refused: bounded-contract-failure", file=sys.stderr)
        return 2
    print(output, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
