#!/usr/bin/env python3
"""Project-owned fake v7 child used only for process-free lifecycle tests.

This is deliberately not a Skyrim substitute.  It emits the same bounded
JSONL contract as a native child so the shell lifecycle can be exercised
without starting Proton, Wine, Steam, or a game process.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import os
import re
import stat
import subprocess
import time


ROOT = Path(__file__).resolve().parents[1]
_spec = importlib.util.spec_from_file_location(
    "land_texture_selection_experiment_v7",
    Path(__file__).with_name("land_texture_selection_experiment_v7.py"),
)
if _spec is None or _spec.loader is None:
    raise RuntimeError("v7 contract unavailable")
contract = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(contract)


_DESCRIPTOR_ROOT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+(?:/|$)")
_DESCRIPTOR_ROOT_EXACT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+$")


def _absolute_stable(path: Path) -> bool:
    value = str(path)
    if not path.is_absolute() or "\x00" in value:
        return False
    if _DESCRIPTOR_ROOT.match(value):
        fd_text = value.split("/")[4]
        return fd_text.isdigit() and int(fd_text) >= 3 and all(
            part not in {"", ".", ".."} for part in value.split("/")[5:]
        )
    return path.resolve(strict=False) == path


def _identity(role: str, event: str, *, status: str = "refused", failure: str | None = None) -> dict:
    value = {
        "schema": 7,
        "event": event,
        "contract": contract.CONTRACT,
        "runtime_target": contract.RUNTIME_TARGET,
        "fixture_sha256": contract.SEMANTIC_FIXTURE_SHA256,
        "artifact_id": contract.ARTIFACT_ID,
        "artifact_sha256": contract.ARTIFACT_SHA256,
        "run_id": role,
        "role": role,
        "repetition": int(role[-2:]),
        "status": status,
        "observation_count": 0 if status == "refused" else contract.POINT_COUNT,
        "native_execution": True,
    }
    if failure is not None:
        value["failure"] = failure
    return value


def _complete(role: str) -> list[dict]:
    spec, _ = contract.load_spec()
    records: list[dict] = []
    point_index = 0
    for case in spec["cases"]:
        for ordinal, point in enumerate(case["request"]["points"]):
            records.append({
                "schema": 7,
                "event": contract.OBSERVATION_EVENT,
                "contract": contract.CONTRACT,
                "runtime_target": contract.RUNTIME_TARGET,
                "fixture_sha256": contract.SEMANTIC_FIXTURE_SHA256,
                "artifact_id": contract.ARTIFACT_ID,
                "artifact_sha256": contract.ARTIFACT_SHA256,
                "run_id": role,
                "repetition": int(role[-2:]),
                "case_id": case["case_id"],
                "point_ordinal": ordinal,
                "point_order": case["request"]["point_order"][ordinal],
                "query_position": point,
                "returned_label": f"K{point_index % 3}",
                "identity_relation": "anonymous-nested-content",
                "native_execution": True,
            })
            point_index += 1
    records.append(_identity(role, contract.TERMINAL_EVENT, status="complete"))
    return records


def _refused(role: str) -> list[dict]:
    terminal = _identity(
        role,
        contract.TERMINAL_EVENT,
        failure=contract.CONTENT_FAILURES[1],
    )
    terminal.update({
        "case_index": 2,
        "point_index": 2,
        "nested_pointer_relation": "other",
        "nested_id_relation": "zero-form-id",
        "nested_source_relation": "no-or-empty-source",
        "content_relation": "other-content",
    })
    return [terminal]


def _malformed(role: str) -> list[dict]:
    # A bounded but incomplete terminal exercises the normalizer's terminal
    # failure path.  No path, pointer, source, or asset data is emitted.
    return [{"schema": 7, "event": contract.TERMINAL_EVENT, "run_id": role}]


def _framing(role: str) -> list[str]:
    """Return sanitized spdlog framing used by the real v7 plugin."""
    return [
        "[2026-01-02 03:04:05.006] [info] "
        "GrassOracle v0.3.76 loading on runtime 1.6.1170.0",
        "[2026-01-02 03:04:05.007] [info] "
        "LAND texture v7 probe active: runtime=1.6.1170.0 "
        "contract=ogc-land-texture-selection-staging-v7 "
        "artifact=ogc-land-texture-selection-probe-v7 size=121344 "
        f"run={role}",
        "[2026-01-02 03:04:05.008] [info] "
        "LAND texture v7 probe admitted lifecycle gate; waiting for main menu",
    ]


def _spawn_descendant(mode: str, runtime_root: str | None) -> None:
    if mode == "none":
        return
    if mode not in {"outlive", "unrelated"}:
        raise SystemExit("unsupported descendant mode")
    child_env = dict(os.environ)
    if mode == "unrelated":
        child_env["WINEPREFIX"] = "/tmp/ogc-v7-unrelated/pfx"
        child_env["STEAM_COMPAT_DATA_PATH"] = "/tmp/ogc-v7-unrelated"
    command = [
        os.environ.get("PYTHON", "python3"), "-c",
        "import time; time.sleep(30)",
    ]
    kwargs = {"env": child_env, "stdin": subprocess.DEVNULL,
              "stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL}
    # An owned descendant must be discoverable by the prefix scanner through
    # the held run root.  The unrelated simulation intentionally keeps both
    # its cwd and its prefix outside that root so a lookalike cannot become an
    # ambiguous owned process or be cleaned up.
    if runtime_root and mode == "outlive":
        kwargs["cwd"] = runtime_root
    subprocess.Popen(command, **kwargs)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("complete", "refused", "malformed", "exit-before-log"), required=True)
    parser.add_argument("--role", choices=("run-01", "run-02", "run-03"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--descendant-mode", choices=("none", "outlive", "unrelated"), default="none")
    parser.add_argument("--hang-seconds", type=float, default=0.0)
    args = parser.parse_args()
    output = args.output
    if not _absolute_stable(output):
        raise SystemExit("output must be an absolute canonical path")
    parent = output.parent
    if not _absolute_stable(parent):
        raise SystemExit("output parent must be canonical")
    info = (os.stat(parent) if _DESCRIPTOR_ROOT_EXACT.fullmatch(str(parent))
            else os.lstat(parent))
    if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != 0o700):
        raise SystemExit("output parent must be owner-only")
    if output.exists() or output.is_symlink():
        raise SystemExit("output collision")
    if args.mode == "exit-before-log":
        # Simulate Gamescope/loader exit before the native probe can publish
        # any raw log.  This is intentionally a nonzero child status.
        return 42
    if args.mode == "complete":
        records = _complete(args.role)
    elif args.mode == "refused":
        records = _refused(args.role)
    else:
        records = _malformed(args.role)
    _spawn_descendant(args.descendant_mode, os.environ.get("GRASS_ORACLE_V7_RUNTIME_ROOT"))
    payload = "\n".join(_framing(args.role) + [
        json.dumps(record, sort_keys=True, separators=(",", ":")) for record in records
    ]) + "\n"
    parent_flags = os.O_RDONLY | os.O_DIRECTORY
    if not _DESCRIPTOR_ROOT_EXACT.fullmatch(str(parent)):
        parent_flags |= os.O_NOFOLLOW
    parent_fd = os.open(parent, parent_flags)
    fd = os.open(output.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=parent_fd)
    try:
        os.write(fd, payload.encode("ascii"))
        os.fsync(fd)
        final = os.fstat(fd)
        if stat.S_IMODE(final.st_mode) != 0o600 or final.st_size != len(payload.encode("ascii")):
            raise SystemExit("output identity failure")
    finally:
        os.close(fd)
        os.close(parent_fd)
    if args.hang_seconds:
        if args.hang_seconds < 0 or args.hang_seconds > 120:
            raise SystemExit("hang duration refused")
        time.sleep(args.hang_seconds)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
