#!/usr/bin/env python3
"""Validate every line of a successful collision preflight NDJSON stream."""

import json
from pathlib import Path
import sys


EXPECTED_DEPTH = 5
EXPECTED_HEIGHT = 7.5
EXPECTED_MASK = (1 << 64) - 1


def _reject_constant(value: str) -> None:
    raise ValueError(f"non-finite JSON constant {value}")


def validate(path: Path) -> None:
    data = path.read_bytes()
    if not data:
        raise AssertionError(f"{path}: output is empty")
    lines = data.splitlines()
    if any(not line for line in lines):
        raise AssertionError(f"{path}: output contains a blank NDJSON line")

    rows = []
    for line_number, line in enumerate(lines, 1):
        try:
            row = json.loads(
                line.decode("utf-8"), parse_constant=_reject_constant
            )
        except (UnicodeDecodeError, json.JSONDecodeError, ValueError) as error:
            raise AssertionError(
                f"{path}:{line_number}: invalid JSON: {error}"
            ) from error
        if not isinstance(row, dict):
            raise AssertionError(f"{path}:{line_number}: JSON value is not an object")
        rows.append(row)

    events = [row.get("event") for row in rows]
    if events.count("start") != 1:
        raise AssertionError(f"{path}: expected one start event")
    if events.count("collision-scene-preflight-summary") != 1:
        raise AssertionError(f"{path}: expected one collision summary event")
    if events.count("collision-scene-preflight-outcome") != 1:
        raise AssertionError(f"{path}: expected one collision outcome event")
    if events.count("cell") < 1:
        raise AssertionError(f"{path}: expected at least one per-job cell event")

    def rows_for(event: str):
        return [row for row in rows if row.get("event") == event]

    for event in (
        "start",
        "cell",
        "collision-scene-preflight-summary",
    ):
        for row in rows_for(event):
            if row.get("collision_ray_depth") != EXPECTED_DEPTH:
                raise AssertionError(f"{path}: {event} has wrong ray depth")
            if row.get("collision_ray_height") != EXPECTED_HEIGHT:
                raise AssertionError(f"{path}: {event} has wrong ray height")
            if row.get("collision_layer_mask") != EXPECTED_MASK:
                raise AssertionError(f"{path}: {event} has wrong layer mask")

    outcome = rows_for("collision-scene-preflight-outcome")[0]
    if outcome.get("outcome") != "completed":
        raise AssertionError(f"{path}: collision preflight did not complete")
    if outcome.get("status") != "diagnostic-complete":
        raise AssertionError(f"{path}: collision outcome status is not complete")
    if outcome.get("native_scene_complete") is not False:
        raise AssertionError(f"{path}: native completion boundary changed")


def main(arguments: list[str]) -> int:
    if not arguments:
        raise SystemExit("usage: validate_compile_plan_ndjson.py FILE [FILE ...]")
    for argument in arguments:
        validate(Path(argument))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv[1:]))
    except AssertionError as error:
        print(error, file=sys.stderr)
        raise SystemExit(1) from error
