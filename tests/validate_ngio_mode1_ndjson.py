#!/usr/bin/env python3
"""Validate the canonical project-normalized NGIO mode-one fixture."""

import json
from pathlib import Path
import sys


def validate(path: Path, assembly: bool) -> None:
    rows = []
    for line_number, line in enumerate(path.read_bytes().splitlines(), 1):
        if not line:
            raise AssertionError(f"{path}:{line_number}: blank NDJSON line")
        try:
            value = json.loads(line.decode("utf-8"), parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))
        except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as error:
            raise AssertionError(f"{path}:{line_number}: invalid JSON: {error}") from error
        if not isinstance(value, dict):
            raise AssertionError(f"{path}:{line_number}: JSON value is not an object")
        rows.append(value)

    def one(event: str) -> dict:
        matches = [row for row in rows if row.get("event") == event]
        if len(matches) != 1:
            raise AssertionError(f"{path}: expected one {event}, got {len(matches)}")
        return matches[0]

    settings = one("collision-settings")
    if settings.get("status") != "ready" or settings.get("declared_mode") != 1 or settings.get("effective_mode") != 1 or settings.get("blockers") != []:
        raise AssertionError(f"{path}: mode-one settings were not admitted")
    start = one("start")
    cell = one("cell")
    summary = one("collision-scene-preflight-summary")
    for row in (start, cell, summary):
        if row.get("collision_ray_depth") != 5 or row.get("collision_ray_height") != 7.5 or row.get("collision_layer_mask") != (1 << 7):
            raise AssertionError(f"{path}: resolved mode-one settings changed")
    expected_policy = "project-normalized-capsule-phantom-placement"
    if start.get("collision_scene_mode") != expected_policy or cell.get("collision_ray_placement_policy") != expected_policy or summary.get("collision_ray_placement_policy") != expected_policy:
        raise AssertionError(f"{path}: capsule placement policy missing")
    for key, expected in {
        "collision_ray_placement_status": "ready",
        "collision_ray_placement_ran": True,
        "collision_ray_candidates": 256,
        "collision_ray_scene_queries": 256,
        "collision_ray_accepted_unchanged": 125,
        "collision_ray_accepted_instances": 125,
        "collision_ray_baseline_accepted_instances": 256,
        "collision_ray_rejected": 131,
        "collision_ray_unsupported": 0,
        "collision_ray_errors": 0,
    }.items():
        if cell.get(key) != expected:
            raise AssertionError(f"{path}: cell {key}={cell.get(key)!r}, expected {expected!r}")
    if summary.get("outcome") != "completed" or summary.get("ray_ready_cells") != 1 or summary.get("ray_failed_cells") != 0:
        raise AssertionError(f"{path}: capsule collision summary did not complete")
    if assembly:
        assembly_summary = one("collision-cgid-assembly-summary")
        if assembly_summary.get("outcome") != "completed" or assembly_summary.get("instances") != 125 or assembly_summary.get("publication_authorized") is not False or assembly_summary.get("output_written") is not False:
            raise AssertionError(f"{path}: in-memory capsule assembly contract changed")


def main(arguments: list[str]) -> int:
    if len(arguments) not in (1, 2):
        raise SystemExit("usage: validate_ngio_mode1_ndjson.py FILE [--assembly]")
    validate(Path(arguments[0]), len(arguments) == 2 and arguments[1] == "--assembly")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except AssertionError as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
