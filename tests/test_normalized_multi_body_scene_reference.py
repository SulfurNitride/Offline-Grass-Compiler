#!/usr/bin/env python3
"""Check four-triangle, three-body phantom scenes against a rational oracle."""

import argparse
from collections import Counter
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from test_normalized_capsule_exact_distance import exact_distance, generate_cases


EXPECTED_CASES = 770
EXPECTED_INPUT_SHA256 = "69975ad27d7132b8c3e1197d130d465b7cf80dab3df35848a0ce915f7783c92f"
ROUNDING_MODES = ("nearest", "downward", "upward", "towardzero")


def make_cases():
    source = generate_cases(random_count=0, mixed_count=3000)
    cases = []
    for index in range(0, len(source), 5):
        name, primary = source[index]
        second = source[(index + 997) % len(source)][1]
        fourth = source[(index * 13 + 19) % len(source)][1]
        reversed_primary = primary[7:10] + primary[13:16] + primary[10:13]
        triangles = (primary[7:16], second[7:16],
                     reversed_primary, fourth[7:16])
        values = primary[:7] + tuple(value for triangle in triangles for value in triangle)
        cases.append((name, values, triangles))
    return cases


def expected_bodies(values, triangles):
    radius_squared = Fraction(values[6]) ** 2
    overlapping = tuple(exact_distance(values[:7] + triangle) <= radius_squared
                        for triangle in triangles)
    bodies = []
    if overlapping[0] or overlapping[1]:
        bodies.append(1)
    if overlapping[2]:
        bodies.append(2)
    if overlapping[3]:
        bodies.append(3)
    return tuple(bodies)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path, required=True)
    arguments = parser.parse_args()
    cases = make_cases()
    rows = [" ".join(f"{struct.unpack('<I', struct.pack('<f', value))[0]:08x}"
                     for value in values) for _, values, _ in cases]
    payload = "\n".join(rows) + "\n"
    digest = hashlib.sha256(payload.encode("ascii")).hexdigest()
    if len(cases) != EXPECTED_CASES or digest != EXPECTED_INPUT_SHA256:
        raise AssertionError(f"multi-body fixture changed: {len(cases)} cases, sha256 {digest}")
    expected = [expected_bodies(values, triangles)
                for _, values, triangles in cases]
    for bad_input in ("", rows[0][:-9] + "\n", "7f800000" + rows[0][8:] + "\n"):
        refused = subprocess.run([str(arguments.probe.resolve()), "--multi"],
                                 input=bad_input, text=True, capture_output=True,
                                 timeout=5, check=False)
        if refused.returncode == 0 or refused.stdout:
            raise AssertionError("multi-body probe accepted malformed/nonfinite input")
    modes = []
    for mode in ROUNDING_MODES:
        completed = subprocess.run([str(arguments.probe.resolve()), "--multi", "--rounding", mode],
                                   input=payload, text=True, capture_output=True,
                                   timeout=30, check=False)
        if completed.returncode != 0:
            raise AssertionError(f"multi-body probe failed in {mode} "
                                 f"({completed.returncode}): {completed.stderr[:400]}")
        actual = completed.stdout.splitlines()
        if len(actual) != len(cases):
            raise AssertionError(f"{mode}: probe returned {len(actual)} of {len(cases)} rows")
        counts = Counter()
        for index, ((name, _, _), bodies, row) in enumerate(zip(cases, expected, actual, strict=True)):
            fields = row.split()
            if len(fields) != 5 or fields[0] != str(index):
                raise AssertionError(f"{mode}/{name}: malformed probe row {row!r}")
            _, build, query, candidates, found_bodies = fields
            expected_query = 0 if bodies else 1
            expected_body_text = ",".join(map(str, bodies)) if bodies else "-"
            if int(build) != 0 or int(query) != expected_query or found_bodies != expected_body_text:
                raise AssertionError(f"{mode}/{name}: provider {row!r}; expected "
                                     f"build=0 query={expected_query} bodies={expected_body_text}; "
                                     f"input words: {rows[index]}")
            candidate_count = int(candidates)
            if not 0 <= candidate_count <= 4 or candidate_count < len(bodies):
                raise AssertionError(f"{mode}/{name}: impossible candidate count {row!r}")
            counts[f"body_set_{expected_body_text}"] += 1
            counts[f"candidate_{candidate_count}"] += 1
        modes.append({"rounding": mode, "cases": len(cases),
                      "counts": dict(sorted(counts.items())), "mismatches": 0})
    print(json.dumps({"policy": "project-normalized-multi-body-scene-reference",
                      "input_sha256": digest, "rounding_modes": modes,
                      "native_equivalence": False}, sort_keys=True))


if __name__ == "__main__":
    main()
