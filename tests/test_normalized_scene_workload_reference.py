#!/usr/bin/env python3
"""Independent rational checks for the synthetic provider timing workloads."""

from fractions import Fraction
import unittest

from test_normalized_capsule_exact_distance import exact_distance
from test_normalized_ray_exact_classification import reference as ray_reference


class WorkloadGeometryReferenceTests(unittest.TestCase):
    def test_hits_and_misses_across_cells_and_layers(self):
        checked = 0
        for layers in (1, 4, 16):
            for cell in (0, 528, 1023):
                cell_x, cell_y = cell % 32, cell // 32
                left, bottom = cell_x * 128, cell_y * 128
                adjacent_x = cell_x + 1 if cell_x < 31 else cell_x - 1
                for layer in {0, layers // 2, layers - 1}:
                    plane = layer * 4
                    triangles = (
                        (left, bottom, plane, left + 128, bottom, plane,
                         left, bottom + 128, plane),
                        (adjacent_x * 128, bottom, plane,
                         adjacent_x * 128 + 128, bottom, plane,
                         adjacent_x * 128, bottom + 128, plane),
                    )
                    for workload in ("interior-hit", "triangle-bounds-miss",
                                     "above-scene", "outside-scene"):
                        local = 100 if workload == "triangle-bounds-miss" else 40
                        x = -256 if workload == "outside-scene" else left + local
                        y = -256 if workload == "outside-scene" else bottom + local
                        start = 256 if workload == "above-scene" else 80
                        end = 128 if workload == "above-scene" else -16
                        for triangle_index, triangle in enumerate(triangles):
                            ray = (x, y, start, x, y, end) + triangle
                            capsule = (x, y, start, x, y, end, 8) + triangle
                            expected = workload == "interior-hit" and triangle_index == 0
                            with self.subTest(layers=layers, cell=cell, layer=layer,
                                              workload=workload, triangle=triangle_index):
                                ray_hit, parameter, front = ray_reference(ray)
                                self.assertEqual(ray_hit, expected)
                                if expected:
                                    self.assertTrue(front)
                                    self.assertEqual(parameter, Fraction(80 - plane, 96))
                                squared_distance = exact_distance(capsule)
                                self.assertEqual(squared_distance <= 64, expected)
                                if workload == "triangle-bounds-miss" and triangle_index == 0:
                                    self.assertEqual(squared_distance, 2592)
                            checked += 1
        self.assertEqual(checked, 168)


if __name__ == "__main__":
    unittest.main()
