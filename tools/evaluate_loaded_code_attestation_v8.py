#!/usr/bin/env python3
"""Evaluate the schema-8 boundary without admitting selector semantics."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

try:
    import loaded_code_attestation_experiment as contract
except ModuleNotFoundError:
    import importlib.util
    path = Path(__file__).with_name("loaded_code_attestation_experiment.py")
    spec = importlib.util.spec_from_file_location("loaded_code_attestation_experiment", path)
    if spec is None or spec.loader is None:
        raise RuntimeError("v8 contract unavailable")
    contract = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = contract
    spec.loader.exec_module(contract)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--spec", type=Path, default=contract.SPEC_PATH)
    args = parser.parse_args(argv)
    if args.spec.resolve() != contract.SPEC_PATH.resolve():
        raise SystemExit("v8 spec path refused")
    contract.validate_spec()
    print(json.dumps({
        "schema": contract.SCHEMA,
        "mode": contract.MODE,
        "attestation": "bounded-loaded-code-digest-only",
        "selection": "not-admitted",
        "production_integration": False,
    }, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except contract.ContractError as exc:
        print(str(exc), file=sys.stderr)
        raise SystemExit(2)
