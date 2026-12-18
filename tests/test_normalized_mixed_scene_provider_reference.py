#!/usr/bin/env python3
"""Compare bounded mixed-coordinate provider scenes with a rational oracle."""

import argparse
from collections import Counter
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from test_normalized_capsule_exact_distance import exact_distance, generate_cases


MIXED_COUNT = 3000
EXPECTED_CASES = 3846
EXPECTED_INPUT_SHA256 = "0f2df26b8d630403b00c02a1bddcf466499223eef34475a2f0d3695a93c83ab9"
ROUNDING_MODES = ("nearest", "downward", "upward", "towardzero")


def audit(probe: Path, rounding: str) -> dict:
    # generate_cases contains fixed boundary witnesses plus 3,000 seeded
    # mixed-coordinate inputs. It rounds every word to binary32 before return.
    cases = generate_cases(random_count=0, mixed_count=MIXED_COUNT)
    rows = [" ".join(f"{struct.unpack('<I', struct.pack('<f', value))[0]:08x}"
                     for value in values) for _, values in cases]
    payload = "\n".join(rows) + "\n"
    digest = hashlib.sha256(payload.encode("ascii")).hexdigest()
    if len(cases) != EXPECTED_CASES or digest != EXPECTED_INPUT_SHA256:
        raise AssertionError(f"mixed-scene fixture changed: {len(cases)} cases, sha256 {digest}")
    completed = subprocess.run([str(probe.resolve()), "--rounding", rounding], input=payload,
                               text=True, capture_output=True, timeout=30, check=False)
    if completed.returncode != 0:
        raise AssertionError(f"mixed-scene probe failed ({completed.returncode}): "
                             f"{completed.stderr[:400]}")
    actual = completed.stdout.splitlines()
    if len(actual) != len(cases):
        raise AssertionError(f"probe returned {len(actual)} of {len(cases)} rows")
    counts = Counter()
    for index, ((name, values), row) in enumerate(zip(cases, actual, strict=True)):
        fields = row.split()
        if len(fields) != 8 or fields[0] != str(index):
            raise AssertionError(f"{name}: malformed probe row {row!r}")
        _, direct, filter_result, build, query, candidates, hits, body = fields
        expected_hit = exact_distance(values) <= Fraction(values[6]) ** 2
        expected_direct = 0 if expected_hit else 1
        expected_query = 0 if expected_hit else 1
        if int(direct) != expected_direct:
            raise AssertionError(f"{name}: direct classifier {direct} differs "
                                 f"from rational class {expected_direct}")
        if int(build) != 0 or int(query) != expected_query:
            raise AssertionError(f"{name}: provider build/query status "
                                 f"{build}/{query}; expected ready/{expected_query}; "
                                 f"input words: {rows[index]}")
        if int(candidates) not in (0, 1) or int(hits) != int(expected_hit) or \
                int(body) != int(expected_hit):
            raise AssertionError(f"{name}: wrong candidate/hit/body result {row!r}")
        if filter_result not in ("C", "E"):
            raise AssertionError(f"{name}: invalid direct filter result {filter_result!r}")
        if expected_hit and candidates == "0":
            raise AssertionError(f"{name}: provider missed a rational overlap")
        counts["hits" if expected_hit else "misses"] += 1
        counts["candidate_" + candidates] += 1
        counts["direct_filter_" + filter_result] += 1
        if candidates == "1":
            counts["candidate_filter_" + filter_result] += 1
        elif filter_result == "E":
            counts["no_candidate_direct_ambiguous"] += 1
    return {
        "policy": "project-normalized-mixed-scene-provider-reference",
        "rounding": rounding,
        "cases": len(cases),
        "mixed_cases": MIXED_COUNT,
        "input_sha256": digest,
        "counts": dict(sorted(counts.items())),
        "mismatches": 0,
        "native_equivalence": False,
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path, required=True)
    arguments = parser.parse_args()
    results = [audit(arguments.probe, mode) for mode in ROUNDING_MODES]
    print(json.dumps({"rounding_modes": results}, sort_keys=True))


if __name__ == "__main__":
    main()
