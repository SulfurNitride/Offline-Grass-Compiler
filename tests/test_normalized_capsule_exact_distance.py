#!/usr/bin/env python3
"""Independent Fraction reference for project-normalized capsule geometry.

Normal unittest discovery exercises only the reference's analytic witnesses.
CTest supplies --probe to compare the compiled kernel with exact arithmetic.
All inputs are project-authored; no game, private data, or runtime is used.
"""

from __future__ import annotations

import argparse
import hashlib
import itertools
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import unittest
from fractions import Fraction


SEED = 284285
Vector = tuple[Fraction, ...]


def subtract(a: Vector, b: Vector) -> Vector:
    return tuple(x - y for x, y in zip(a, b, strict=True))


def add(a: Vector, b: Vector) -> Vector:
    return tuple(x + y for x, y in zip(a, b, strict=True))


def scale(a: Vector, value: Fraction) -> Vector:
    return tuple(x * value for x in a)


def dot(a: Vector, b: Vector) -> Fraction:
    return sum((x * y for x, y in zip(a, b, strict=True)), Fraction(0))


def cross(a: Vector, b: Vector) -> Vector:
    return (a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def distance_squared(a: Vector, b: Vector) -> Fraction:
    difference = subtract(a, b)
    return dot(difference, difference)


def point_segment(point: Vector, start: Vector, end: Vector) -> Fraction:
    direction = subtract(end, start)
    length = dot(direction, direction)
    if length == 0:
        return distance_squared(point, start)
    parameter = max(Fraction(0), min(Fraction(1),
                    dot(subtract(point, start), direction) / length))
    return distance_squared(point, add(start, scale(direction, parameter)))


def inside(point: Vector, triangle: tuple[Vector, ...], normal: Vector) -> bool:
    return all(dot(normal, cross(subtract(triangle[(i + 1) % 3], triangle[i]),
                                 subtract(point, triangle[i]))) >= 0
               for i in range(3))


def point_triangle(point: Vector, triangle: tuple[Vector, ...]) -> Fraction:
    a, b, c = triangle
    normal = cross(subtract(b, a), subtract(c, a))
    normal_squared = dot(normal, normal)
    if normal_squared == 0:
        raise ValueError("degenerate reference triangle")
    height = dot(subtract(point, a), normal)
    projected = subtract(point, scale(normal, height / normal_squared))
    candidates = [point_segment(point, triangle[i], triangle[(i + 1) % 3])
                  for i in range(3)]
    if inside(projected, triangle, normal):
        candidates.append(distance_squared(point, projected))
    return min(candidates)


def segment_segment(a: Vector, b: Vector, c: Vector, d: Vector) -> Fraction:
    # Enumerate the four constrained boundaries and the interior stationary
    # point of the quadratic distance. Fraction keeps the cancelling Gram
    # determinant exact; the C++ implementation uses scalar triple products.
    candidates = [point_segment(a, c, d), point_segment(b, c, d),
                  point_segment(c, a, b), point_segment(d, a, b)]
    u, v, w = subtract(b, a), subtract(d, c), subtract(a, c)
    uu, vv, uv, uw, vw = dot(u, u), dot(v, v), dot(u, v), dot(u, w), dot(v, w)
    determinant = uu * vv - uv * uv
    if determinant != 0:
        s = (uv * vw - vv * uw) / determinant
        t = (uu * vw - uv * uw) / determinant
        if 0 <= s <= 1 and 0 <= t <= 1:
            candidates.append(distance_squared(add(a, scale(u, s)), add(c, scale(v, t))))
    return min(candidates)


def exact_distance(values: tuple[float, ...]) -> Fraction:
    start, end = tuple(map(Fraction, values[:3])), tuple(map(Fraction, values[3:6]))
    triangle = tuple(tuple(map(Fraction, values[i:i + 3])) for i in (7, 10, 13))
    candidates = [point_triangle(start, triangle), point_triangle(end, triangle)]
    candidates.extend(segment_segment(start, end, triangle[i], triangle[(i + 1) % 3])
                      for i in range(3))
    normal = cross(subtract(triangle[1], triangle[0]), subtract(triangle[2], triangle[0]))
    direction = subtract(end, start)
    denominator = dot(normal, direction)
    if denominator != 0:
        parameter = dot(normal, subtract(triangle[0], start)) / denominator
        if 0 <= parameter <= 1 and inside(add(start, scale(direction, parameter)), triangle, normal):
            candidates.append(Fraction(0))
    return min(candidates)


def binary32(value: float) -> float:
    return struct.unpack("<f", struct.pack("<f", value))[0]


def adjacent_positive(value: float, direction: int) -> float:
    bits = struct.unpack("<I", struct.pack("<f", value))[0]
    return struct.unpack("<f", struct.pack("<I", bits + direction))[0]


def variants(values: tuple[float, ...]):
    vertices = (values[7:10], values[10:13], values[13:16])
    for permutation in itertools.permutations(vertices):
        tail = tuple(itertools.chain.from_iterable(permutation))
        yield values[:7] + tail
        yield values[3:6] + values[:3] + values[6:7] + tail


def generate_mixed_cases(count: int):
    rng = random.Random(284286)
    cases = []
    while len(cases) < count:
        values = tuple(binary32(rng.uniform(-1, 1) * 2.0 ** rng.choice((-149, -100, -10, 0, 10, 100, 120)))
                       for _ in range(16))
        values = values[:6] + (2.0 ** rng.choice((-149, -120, -60, 0, 60, 120)),) + values[7:]
        triangle = tuple(tuple(map(Fraction, values[index:index + 3])) for index in (7, 10, 13))
        normal = cross(subtract(triangle[1], triangle[0]), subtract(triangle[2], triangle[0]))
        if dot(normal, normal) != 0 and values[:3] != values[3:6]:
            cases.append(values)
    return cases


def generate_cases(random_count: int = 256, mixed_count: int = 0) -> list[tuple[str, tuple[float, ...]]]:
    cases: list[tuple[str, tuple[float, ...]]] = []

    def append(name: str, values, permute: bool = False):
        rounded = tuple(map(binary32, values))
        for index, case in enumerate(variants(rounded) if permute else (rounded,)):
            cases.append((f"{name}/{index}", case))

    append("exact-area-admission", (0.5, 0.25, -1, 0.5, 0.25, 1, 0.125,
                                   2.0 ** 100, 2.0 ** 100, 0, 0, 0, 0, 1, 0, 0), True)

    for exponent in (10, 15, 25, 100):
        length = 2.0 ** exponent
        for width in (2.0 ** -20, 2.0 ** -10, 0.125):
            append(f"thin-crossing/{exponent}/{width}",
                   (-length, -1 - 2.0 ** -10, 0, 3 * length, 3 + 2.0 ** -11, 0,
                    2.0 ** -20, 0, 0, 0, length, 1, 0, 2 * length, 2 + width, 0), True)

    rng = random.Random(SEED)
    for index in range(32):
        length = binary32(rng.uniform(0.5, 1000))
        height = binary32(rng.uniform(0.001, 100))
        for neighbor in (-1, 0, 1):
            radius = adjacent_positive(height, neighbor)
            append(f"face-tangent/{index}/{neighbor}",
                   (length * 0.2, length * 0.2, height,
                    length * 0.3, length * 0.3, height, radius,
                    0, 0, 0, length, 0, 0, 0, length, 0), index < 4)

    # Axis permutations, reflections, widely separated scales, and mantissa
    # carry boundaries test the integer representation as well as geometry.
    for exponent in (-120, -60, 0, 60, 100):
        factor = 2.0 ** exponent
        for axis in itertools.permutations(range(3)):
            values = tuple(value * factor for value in
                           (0.25, 0.25, -1, 0.25, 0.25, 1, 0.125,
                            0, 0, 0, 2, 0, 0, 0, 2, 0))
            transformed = []
            for start in (0, 3):
                transformed.extend(values[start + coordinate] for coordinate in axis)
            transformed.append(values[6])
            for start in (7, 10, 13):
                transformed.extend(values[start + coordinate] for coordinate in axis)
            append(f"axis-scale/{exponent}/{axis}", transformed)

    # Exercise the complete binary32 exponent span in one query, including
    # subnormal inputs, without relying on randomly finding extreme ratios.
    for large_exponent in (60, 120, 127):
        length = 2.0 ** large_exponent
        for small_exponent in (-149, -120, -60, 0):
            small = 2.0 ** small_exponent
            append(f"mixed-face/{large_exponent}/{small_exponent}",
                   (length / 4, length / 4, -small,
                    length / 4, length / 4, small, small,
                    0, 0, 0, length, 0, 0, 0, length, 0), True)
            append(f"mixed-edge/{large_exponent}/{small_exponent}",
                   (0, 0, -small, 0, 0, small, small,
                    -length, 0, 0, length, 0, 0, 0, small, 0), True)
            append(f"mixed-miss/{large_exponent}/{small_exponent}",
                   (length / 4, length / 4, 2 * small,
                    length / 4, length / 4, 3 * small, small,
                    0, 0, 0, length, 0, 0, 0, length, 0), True)

    for index in range(random_count):
        factor = 2.0 ** rng.randint(-100, 100)
        values = [binary32(rng.uniform(-32, 32) * factor) for _ in range(16)]
        values[6] = binary32(rng.uniform(0.125, 16) * factor)
        append(f"seeded/{index}", values)
    for index, values in enumerate(generate_mixed_cases(mixed_count)):
        append(f"mixed/{index}", values)
    return cases


def run_comparison(probe: Path, random_count: int, rounding: str = "nearest", mixed_count: int = 0) -> dict:
    cases = generate_cases(random_count, mixed_count)
    rows = [" ".join(f"{struct.unpack('<I', struct.pack('<f', v))[0]:08x}" for v in values)
            for _, values in cases]
    payload = "\n".join(rows) + "\n"
    completed = subprocess.run([str(probe.resolve()), "--rounding", rounding], input=payload,
                               capture_output=True, text=True, timeout=30, check=False)
    if completed.returncode != 0:
        raise AssertionError(f"probe failed ({completed.returncode}): {completed.stderr}")
    actual = completed.stdout.splitlines()
    if len(actual) != len(cases):
        raise AssertionError(f"probe returned {len(actual)} rows for {len(cases)} cases")
    overlaps = 0
    for index, ((name, values), row) in enumerate(zip(cases, actual, strict=True)):
        fields = row.split()
        if len(fields) != 4 or fields[0] != str(index) or len(fields[3]) != 16:
            raise AssertionError(f"invalid probe row: {row!r}")
        distance = exact_distance(values)
        overlap = distance <= Fraction(values[6]) ** 2
        expected_status = "0" if overlap else "1"
        if fields[1] != expected_status or fields[2] != expected_status:
            raise AssertionError(f"{name}: expected status {expected_status}, got {row}; "
                                 f"exact squared distance {distance}; words {rows[index]}")
        diagnostic = struct.unpack("<d", bytes.fromhex(fields[3])[::-1])[0]
        rounded_distance = float(distance)
        if not math.isfinite(diagnostic) or diagnostic < 0:
            raise AssertionError(f"{name}: invalid diagnostic distance")
        # This checks the diagnostic's binary64 approximation only. Overlap
        # above uses an exact rational comparison, without any tolerance.
        if abs(diagnostic - rounded_distance) > 4 * math.ulp(rounded_distance):
            raise AssertionError(f"{name}: inaccurate diagnostic {diagnostic} vs {rounded_distance}")
        overlaps += overlap
    return {"policy": "project-normalized-exact-capsule-distance", "seed": SEED,
            "rounding": rounding,
            "mixed_cases": mixed_count,
            "cases": len(cases), "overlaps": overlaps, "misses": len(cases) - overlaps,
            "input_sha256": hashlib.sha256(payload.encode("ascii")).hexdigest(),
            "mismatches": 0, "native_equivalence": False}


class ExactReferenceWitnessTests(unittest.TestCase):
    def test_large_vertex_offset_triangle_is_mathematically_nondegenerate(self):
        values = (0.5, 0.25, -1, 0.5, 0.25, 1, 0.125,
                  2.0 ** 100, 2.0 ** 100, 0, 0, 0, 0, 1, 0, 0)
        for case in variants(values):
            self.assertEqual(exact_distance(case), 0)

    def test_face_and_edge_distances_have_known_rational_values(self):
        triangle = tuple(tuple(map(Fraction, point)) for point in ((0, 0, 0), (2, 0, 0), (0, 2, 0)))
        self.assertEqual(point_triangle(tuple(map(Fraction, (0.5, 0.5, 2))), triangle), 4)
        self.assertEqual(point_triangle(tuple(map(Fraction, (2, 2, 1))), triangle), 3)
        self.assertEqual(point_triangle(tuple(map(Fraction, (-1, -1, 0))), triangle), 2)

    def test_skew_and_parallel_segments_have_known_distances(self):
        points = [tuple(map(Fraction, p)) for p in
                  ((-1, 0, 0), (1, 0, 0), (0, -1, 2), (0, 1, 2))]
        self.assertEqual(segment_segment(*points), 4)
        points = [tuple(map(Fraction, p)) for p in
                  ((0, 0, 0), (2, 0, 0), (1, 3, 0), (3, 3, 0))]
        self.assertEqual(segment_segment(*points), 9)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--random-count", type=int, default=256)
    parser.add_argument("--mixed-count", type=int, default=0)
    parser.add_argument("--rounding", choices=("nearest", "downward", "upward", "towardzero"),
                        default="nearest")
    arguments = parser.parse_args()
    if not 0 <= arguments.random_count <= 100000 or not 0 <= arguments.mixed_count <= 100000:
        parser.error("sample counts must be between zero and 100000")
    print(json.dumps(run_comparison(arguments.probe, arguments.random_count, arguments.rounding,
                                    arguments.mixed_count), sort_keys=True))
