#!/usr/bin/env python3
"""Validate the frozen, sanitized schema-8 launch-review manifest."""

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
    parser.add_argument("--manifest", type=Path, default=Path(__file__).with_name("loaded_code_attestation_launch_manifest_v8.json"))
    args = parser.parse_args(argv)
    if args.manifest.resolve() != Path(__file__).with_name("loaded_code_attestation_launch_manifest_v8.json").resolve():
        raise SystemExit("manifest path refused")
    value = json.loads(args.manifest.read_text(encoding="ascii"))
    expected = {
        "schema": 8, "mode": contract.MODE, "role": contract.ROLE,
        "runtime": contract.RUNTIME_TARGET, "contract": contract.CONTRACT,
        "production_integration": False, "retry_performed": False,
        "data_binding": "descriptor-rooted-private-overlay",
        "artifact": {"id": contract.ARTIFACT_ID, "contract_sha256": contract.ARTIFACT_CONTRACT_SHA256},
        "build_artifacts": {
            "plugin": {"mode": 0o755, "size": 1527296, "sha256": "3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b"},
            "package": {"mode": 0o644, "size": 522312, "sha256": "6c9b2be34d6ebad1e4eccb93f945f6568b4d1fc90933b76636fbcecc5b7cbdba"},
        },
        "component_binding": {
            "native_source_sha256": "a33e8118353d647304579664a88807cfd9a8f5305629ac75f19c3da464c603a7",
            "runner_sha256": "adfbc5c79c8c3296294fbd869dd673fc64c9150daf280f653b086e6ddbd91757",
            "normalizer_sha256": "ae474fb588e90286c73f47fcedaf686d8be528ec462099090c2f70f06c89ef5d",
            "shell_runner_sha256": "3c4c0fc9add5a2983ac101b892c14f8edc5f926ac1e3bbaad0d391f9900dd485",
        },
        "input_binding": {"image_sha256": contract.IMAGE_SHA256, "address_library_sha256": contract.ADDRESS_LIBRARY_SHA256, "address_library_size": contract.ADDRESS_LIBRARY_SIZE, "disk_interval_sha256": contract.DISK_SHA256},
        "target": {"rva": contract.TARGET_RVA, "size": contract.TARGET_SIZE, "disk_sha256": contract.DISK_SHA256, "adjacent_id": contract.ADJACENT_ADDRESS_LIBRARY_ID, "adjacent_rva": contract.ADJACENT_RVA},
    }
    if value != expected:
        raise SystemExit("manifest identity refused")
    print(json.dumps({"schema": 8, "valid": True}, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
