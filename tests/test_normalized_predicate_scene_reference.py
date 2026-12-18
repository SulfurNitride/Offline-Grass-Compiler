#!/usr/bin/env python3
"""Rational classes for the fixed difficult-predicate provider benchmark."""

from fractions import Fraction
import struct
import unittest

from test_normalized_capsule_exact_distance import exact_distance


class PredicateSceneReferenceTests(unittest.TestCase):
    def test_retained_capsule_witnesses(self):
        thin = (
            -32768.0, -1.0 - 2**-10, 0.0,
            98304.0, 3.0 + 2**-11, 0.0, 2**-20,
            0.0, 0.0, 0.0, 32768.0, 1.0, 0.0,
            65536.0, 2.0 + 2**-20, 0.0,
        )
        length = 234.382537841796875
        radius = 33.0634765625
        radius_bits = struct.unpack("<I", struct.pack("<f", radius))[0]
        below = struct.unpack("<f", struct.pack("<I", radius_bits - 1))[0]
        tangent_segment = (
            46.876506805419921875, 46.876506805419921875, radius,
            70.31475830078125, 70.31475830078125, radius,
        )
        tangent_triangle = (0, 0, 0, length, 0, 0, 0, length, 0)
        ordinary_triangle = (0, 0, 0, 128, 0, 0, 0, 128, 0)
        cases = (
            ("thin-coplanar-crossing", thin, True, Fraction(0)),
            ("nonintegral-face-tangent",
             tangent_segment + (radius,) + tangent_triangle,
             True, Fraction(radius) ** 2),
            ("one-ulp-below-tangent",
             tangent_segment + (below,) + tangent_triangle,
             False, Fraction(radius) ** 2),
            ("ordinary-interior",
             (40, 40, 80, 40, 40, -16, 8) + ordinary_triangle,
             True, Fraction(0)),
            ("ordinary-bounds-miss",
             (100, 100, 80, 100, 100, -16, 8) + ordinary_triangle,
             False, Fraction(2592)),
        )
        for name, data, expected_hit, expected_distance in cases:
            with self.subTest(witness=name):
                distance = exact_distance(data)
                self.assertEqual(distance, expected_distance)
                self.assertEqual(distance <= Fraction(data[6]) ** 2,
                                 expected_hit)


if __name__ == "__main__":
    unittest.main()
