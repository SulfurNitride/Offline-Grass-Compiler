#!/usr/bin/env python3
"""Independent exact reference for project-normalized ray/triangle policies."""

from __future__ import annotations

import argparse
from fractions import Fraction
import hashlib
import itertools
import json
from pathlib import Path
import random
import struct
import subprocess
import unittest

if __package__:
    from .test_normalized_capsule_exact_distance import add, binary32, cross, dot, generate_mixed_cases, inside, scale, subtract
else:
    from test_normalized_capsule_exact_distance import add, binary32, cross, dot, generate_mixed_cases, inside, scale, subtract


SEED = 284287
EXTREME_SEED = 284289


def fraction_binary32_bits(value: Fraction) -> int:
    """Round a nonnegative unit-interval Fraction directly, without double rounding."""
    if not 0 <= value <= 1:
        raise ValueError("reference hit fraction is outside the unit interval")
    if value == 0:
        return 0
    numerator, denominator = value.numerator, value.denominator
    exponent = numerator.bit_length() - denominator.bit_length()
    if ((numerator < denominator << exponent) if exponent >= 0 else
            (numerator << -exponent < denominator)):
        exponent -= 1
    step = max(exponent - 23, -149)
    quotient, remainder = divmod(numerator << -step, denominator)
    if 2 * remainder > denominator or (2 * remainder == denominator and quotient & 1):
        quotient += 1
    if quotient < 1 << 23:
        return quotient
    if quotient == 1 << 24:
        quotient >>= 1
        step += 1
    return ((step + 23 + 127) << 23) | (quotient - (1 << 23))


def reference(values):
    start, end = tuple(map(Fraction, values[:3])), tuple(map(Fraction, values[3:6]))
    triangle = tuple(tuple(map(Fraction, values[index:index + 3])) for index in (6, 9, 12))
    normal = cross(subtract(triangle[1], triangle[0]), subtract(triangle[2], triangle[0]))
    if dot(normal, normal) == 0:
        raise ValueError("degenerate reference triangle")
    direction = subtract(end, start)
    denominator = dot(normal, direction)
    if denominator == 0:
        return False, None, False
    fraction = dot(normal, subtract(triangle[0], start)) / denominator
    hit = 0 <= fraction <= 1 and inside(add(start, scale(direction, fraction)), triangle, normal)
    return hit, fraction, denominator < 0


def expected_status(result, endpoint: int, backface: int) -> str:
    hit, fraction, front = result
    if not hit or (backface == 1 and not front):
        return "1"
    if (endpoint in (1, 3) and fraction == 0) or (endpoint in (2, 3) and fraction == 1):
        return "1"
    published_bits = fraction_binary32_bits(fraction)
    if ((endpoint in (1, 3) and published_bits == 0) or
            (endpoint in (2, 3) and published_bits == 0x3F800000)):
        return "3"  # Exact hit whose fraction cannot express this endpoint policy.
    return "0"


def generate_cases(random_count: int, mixed_count: int = 0, extreme_count: int = 0):
    cases = []

    def append(name, values, permute=False):
        values = tuple(map(binary32, values))
        vertices = (values[6:9], values[9:12], values[12:15])
        for index, triangle in enumerate(itertools.permutations(vertices) if permute else (vertices,)):
            tail = tuple(itertools.chain.from_iterable(triangle))
            cases.append((f"{name}/{index}", values[:6] + tail))
            if permute:
                cases.append((f"{name}/{index}/reversed", values[3:6] + values[:3] + tail))

    append("slab-vertex-end", (-49, -1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, -1, 0, 0), True)
    append("exact-area-admission", (0.5, 0.25, -1, 0.5, 0.25, 1,
                                   2.0 ** 100, 2.0 ** 100, 0, 0, 0, 0, 1, 0, 0), True)
    triangle = (0, 0, 0, 2, 0, 0, 0, 2, 0)
    append("face-end", (0.5, 0.5, 49, 0.5, 0.5, 0) + triangle, True)
    append("fraction-rounds-to-end", (0.5, 0.5, 2.0 ** 100, 0.5, 0.5, -1) + triangle, True)
    append("fraction-rounds-to-start", (0.5, 0.5, 2.0 ** -100, 0.5, 0.5, -2.0 ** 100) + triangle, True)
    append("coplanar", (0.25, 0.25, 0, 1, 0.25, 0) + triangle, True)
    append("parallel-separated", (0.25, 0.25, 1, 1, 0.25, 1) + triangle, True)
    shifted = (0, 0, 1, 2, 0, 1, 0, 2, 1)
    for offset in (-2.0 ** -100, 0, 2.0 ** -100):
        append(f"fraction-midpoint/{offset}",
               (0.5, 0.5, 2.0 ** 25, 0.5, 0.5, offset) + shifted, True)

    rng = random.Random(SEED)
    for index in range(random_count):
        factor = 2.0 ** rng.randint(-100, 100)
        triangle = tuple(binary32(rng.uniform(-32, 32) * factor) for _ in range(9))
        start = tuple(binary32(rng.uniform(-32, 32) * factor) for _ in range(3))
        append(f"vertex-end/{index}", start + triangle[:3] + triangle)
        append(f"vertex-start/{index}", triangle[:3] + start + triangle)
        append(f"general/{index}", start + tuple(binary32(rng.uniform(-32, 32) * factor)
                                                for _ in range(3)) + triangle)
    for index in range(100):
        length = binary32(rng.uniform(1, 1000))
        height = binary32(rng.uniform(1, 100))
        triangle = (0, 0, 0, length, 0, 0, 0, length, 0)
        end = tuple(map(binary32, (length * 0.2, length * 0.3, 0)))
        start = (end[0], end[1], height)
        append(f"scaled-face-end/{index}", start + end + triangle)
        append(f"scaled-face-start/{index}", end + start + triangle)
    for index, values in enumerate(generate_mixed_cases(mixed_count)):
        append(f"mixed/{index}", values[:6] + values[7:])

    extreme_rng = random.Random(EXTREME_SEED)

    def decode(bits):
        return struct.unpack('<f', struct.pack('<I', bits))[0]

    def coordinate():
        exponent = extreme_rng.choice((1, 20, 80, 120, 127, 180, 240, 254))
        return decode((extreme_rng.getrandbits(1) << 31) | (exponent << 23) | extreme_rng.getrandbits(23))

    for index in range(extreme_count):
        endpoint = ((-1 if index & 1 else 1) * decode(0x7F7FFFFF), coordinate(), coordinate())
        triangle = endpoint + tuple(coordinate() for _ in range(6))
        start = tuple(coordinate() for _ in range(3))
        append(f"maximum-vertex-end/{index}", start + endpoint + triangle)
        append(f"maximum-vertex-start/{index}", endpoint + start + triangle)
    return cases


def run_comparison(probe: Path, random_count: int, mixed_count: int = 0,
                   rounding: str = "nearest", extreme_count: int = 0) -> dict:
    cases = generate_cases(random_count, mixed_count, extreme_count)
    rows = [" ".join(f"{struct.unpack('<I', struct.pack('<f', value))[0]:08x}" for value in values)
            for _, values in cases]
    payload = "\n".join(rows) + "\n"
    references = [reference(values) for _, values in cases]
    results = []
    for endpoint in range(4):
        for backface in range(2):
            completed = subprocess.run([str(probe.resolve()), str(endpoint), str(backface), "--rounding", rounding],
                                       input=payload, capture_output=True, text=True, timeout=30, check=False)
            if completed.returncode != 0:
                raise AssertionError(f"ray probe failed ({completed.returncode}): {completed.stderr}")
            actual = completed.stdout.splitlines()
            if len(actual) != len(cases):
                raise AssertionError("ray probe row count differs")
            counts = {"hits": 0, "misses": 0, "unrepresentable_endpoint": 0}
            for index, ((name, _), exact, row) in enumerate(zip(cases, references, actual, strict=True)):
                fields = row.split()
                if (len(fields) != 7 or fields[0] != str(index) or fields[1] != "0" or fields[3] != "0" or
                        any(len(field) != 8 for field in fields[5:])):
                    raise AssertionError(f"{name}: invalid geometry/build/probe row: {row}")
                expected = expected_status(exact, endpoint, backface)
                if fields[2] != expected or fields[4] != expected:
                    raise AssertionError(f"{name}: endpoint={endpoint}, backface={backface}, "
                                         f"expected {expected}, got {row}; exact fraction {exact[1]}; words {rows[index]}")
                if expected == "0":
                    reference_bits = fraction_binary32_bits(exact[1])
                    if any(int(field, 16) != reference_bits for field in fields[5:]):
                        raise AssertionError(f"{name}: incorrect published hit fraction rounding")
                counts[{"0": "hits", "1": "misses", "3": "unrepresentable_endpoint"}[expected]] += 1
            results.append({"endpoint": endpoint, "backface": backface, **counts})
    return {"policy": "project-normalized-exact-ray-classification", "seed": SEED,
            "mixed_cases": mixed_count, "extreme_cases": extreme_count * 2, "extreme_seed": EXTREME_SEED,
            "rounding": rounding,
            "cases_per_policy": len(cases), "policy_comparisons": len(cases) * 8,
            "input_sha256": hashlib.sha256(payload.encode("ascii")).hexdigest(),
            "mismatches": 0, "native_equivalence": False, "results": results}


class ExactRayReferenceWitnessTests(unittest.TestCase):
    def test_fraction_rounding_ties_and_double_rounding_trap(self):
        midpoint = 1 - Fraction(1, 2 ** 25)
        self.assertEqual(fraction_binary32_bits(midpoint), 0x3F800000)
        self.assertEqual(fraction_binary32_bits(midpoint - Fraction(1, 2 ** 125)), 0x3F7FFFFF)
        self.assertEqual(fraction_binary32_bits(Fraction(1, 2 ** 150)), 0)
        self.assertEqual(fraction_binary32_bits(Fraction(3, 2 ** 150)), 2)

    def test_end_vertex_and_exclusion_have_exact_fraction_one(self):
        result = reference((-49, -1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, -1, 0, 0))
        self.assertEqual(result, (True, Fraction(1), True))
        self.assertEqual(expected_status(result, 0, 1), "0")
        self.assertEqual(expected_status(result, 2, 1), "1")

    def test_coplanar_convention_and_unrepresentable_endpoint(self):
        triangle = (0, 0, 0, 2, 0, 0, 0, 2, 0)
        self.assertFalse(reference((0.25, 0.25, 0, 1, 0.25, 0) + triangle)[0])
        result = reference((0.5, 0.5, 2.0 ** 100, 0.5, 0.5, -1) + triangle)
        self.assertLess(result[1], 1)
        self.assertEqual(expected_status(result, 2, 0), "3")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--random-count", type=int, default=128)
    parser.add_argument("--mixed-count", type=int, default=0)
    parser.add_argument("--extreme-count", type=int, default=0,
                        help="maximum-coordinate endpoint pairs generated with a separate fixed seed")
    parser.add_argument("--rounding", choices=("nearest", "downward", "upward", "towardzero"),
                        default="nearest")
    arguments = parser.parse_args()
    if any(not 0 <= count <= 100000 for count in
           (arguments.random_count, arguments.mixed_count, arguments.extreme_count)):
        parser.error("sample counts must be between zero and 100000")
    print(json.dumps(run_comparison(arguments.probe, arguments.random_count, arguments.mixed_count,
                                    arguments.rounding, arguments.extreme_count), sort_keys=True))
