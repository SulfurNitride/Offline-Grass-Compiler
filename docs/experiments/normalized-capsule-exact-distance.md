# Experiment: exact reference for normalized capsule distance

Date: 2026-09-07

Final follow-up: **103,846/103,846** capsule cases pass after exact shared area
admission, including 3,000 mixed-coordinate inputs (37,361 overlaps, 66,485
misses; SHA-256 `6b2fc771301b1911dc0fecab40979dbaece8c41f641ca935d4f7310a84b2ae03`).
Both capsule APIs are checked against the independent reference. The shared
validator limitation discovered below is retired by
[ADR 0108](../decisions/0108-exact-ray-boundaries-and-triangle-area.md).

## Question and boundary

Does the project-normalized capsule/triangle kernel preserve the expected
overlap class for nearly parallel edges, thin triangles, endpoint reversal,
and triangle permutations? Existing simple fixtures pass, but they do not
establish the arithmetic boundary for ill-conditioned binary32 inputs.

**Hypothesis:** subtracting nearly equal squared dot products in the
segment/segment closest-point calculation can collapse a nonparallel pair to
the parallel branch and miss a valid capsule overlap.

This tests the project's geometric policy only. It does not establish Havok
tolerances, native phantom construction, source-equivalent collector order,
or production collision-cache compatibility.

## Method

Use project-authored finite binary32 capsules and triangles. An independent
Python `Fraction` reference computes exact squared distance by enumerating
segment endpoint projections, edge/edge interior stationary points and their
boundaries, and segment intersections with the triangle's plane and interior.
The reference compares that rational distance directly with the exact square
of the binary32 radius. No epsilon or game data is used.

Compare the C++ kernel's status against this reference. Reduce any mismatch to
a fixed regression case and test endpoint reversal and all six triangle
permutations. Check accelerated provider results against the same geometry
after repairing a confirmed kernel defect. Seeded sampling supplements these
cases; it does not prove all finite-input behavior.

## Result

**Confirmed:** the hypothesis reproduces. The former kernel reports a miss for
the following coplanar segment/triangle crossing, whose exact squared distance
is zero:

```text
triangle = (0, 0, 0), (32768, 1, 0), (65536, 2 + 2^-20, 0)
start = (-32768, -1 - 2^-10, 0)
end   = (98304, 3 + 2^-11, 0)
radius = 2^-20
```

**Confirmed:** replacing a cancelling Gram determinant with cross products
alone is insufficient. A second witness is an exact face tangent with
`length = 234.382537841796875` and `radius = 33.0634765625`:

```text
triangle = (0, 0, 0), (length, 0, 0), (0, length, 0)
start = (46.876506805419921875, 46.876506805419921875, radius)
end   = (70.31475830078125, 70.31475830078125, radius)
```

The rounded distance quotient can exceed the exact radius square and change
the inclusive tangent to a miss. The repair uses bounded exact integers for
feature selection and rational comparisons. A separate interval filter can
certify clear classes; ambiguous cases run the exact kernel. See
[ADR 0107](../decisions/0107-exact-normalized-capsule-predicates.md).

**Confirmed (initial extended sample):** both the exact-distance API and the
filtered classification API match the independent reference on 100,402 cases
(35,966 overlaps, 64,436 misses), seed 284285, input SHA-256
`cb5864e773604e5b9f35e6f97d2066a909c5911bbf6b75fefed9b41636140f96`.
The corpus includes thin triangles, all vertex permutations, endpoint reversal,
nonintegral tangencies and adjacent binary32 radii, axis permutations, and
widely separated overall scales.

The extended fixed corpus also combines coordinates at `2^127` and `2^-149`
in the same query. The pre-area-repair nearest-rounding run passed **100,834/100,834**
cases (36,254 overlaps, 64,580 misses), input SHA-256
`20553443df1c4a28fd276d12f09dfa1952443bbf5eff5adb0b7b6521b2a5216a`.
With 2,000 random cases, all 2,834 cases pass under downward,
upward, and toward-zero rounding separately (1,264 overlaps, 1,570 misses;
input SHA-256
`6e4bd441de6c96614616a95fa7d7289b49ff75fcb633e4b67355a5fdf0581017`).
Clang 22.1.8 with AddressSanitizer and UndefinedBehaviorSanitizer passes the
kernel tests and these 2,834 cases at nearest rounding. The diagnostic distance
comparison permits four binary64 ULPs; the overlap comparison permits no
tolerance. Sampling is evidence, not an exhaustive proof over all inputs.

Provider integration tests retain the crossing and inclusive tangent as
body-pair hits and reject one binary32 radius step below the tangent. The
capsule-only checkpoint passed 53/53 portable CTests. The final suite passes
54/54 after adding the ray reference test; the pinned-host namespace test is
excluded explicitly.

## Shared validator follow-up (initial audit and subsequent repair)

**Confirmed:** a separate 3,000-case mixed-coordinate audit (seed 284286)
found 21 mathematically nondegenerate triangles rejected by shared binary64
validation, with zero capsule class mismatches among the 2,979 accepted cases.
The reduced witness is:

```text
triangle = (2^100, 2^100, 0), (0, 0, 0), (1, 0, 0)
start = (0.5, 0.25, -1)
end   = (0.5, 0.25, 1)
radius = 0.125
```

The exact area is nonzero and the exact segment distance is zero. The former
validator subtracted the first vertex in binary64, losing the unit offset and
collapsing the computed normal. Both capsule APIs returned `invalidInput`;
swapping the first two vertices permitted validation and returned overlap.
This established a geometry-admission defect distinct from capsule overlap
classification. Fixed C++ and analytic Python tests retain the witness.

**Confirmed follow-up:** the [ray audit](normalized-ray-exact-classification.md)
exposed and repaired endpoint/slab errors before shared area admission changed.
The validator now uses interval certificates plus exact integer cross products,
and all vertex orders of this witness pass both capsule APIs and ray/provider
integration. All 21 former mixed-coordinate refusals are admitted. Native
asset/scene equivalence remains unknown.

## Reproduction and cost

After building with `scripts/build-offline.sh`, run:

```bash
python3 tests/test_normalized_capsule_exact_distance.py \
  --probe build/offline-native/offline_collision_capsule_probe \
  --random-count 100000 --mixed-count 3000
python3 tests/test_normalized_capsule_exact_distance.py \
  --probe build/offline-native/offline_collision_capsule_probe \
  --random-count 2000 --rounding upward
build/offline-native/offline_collision_capsule_benchmark 100000
```

The benchmark uses project-authored vertical segments across one triangle.
On this GCC 16.2.1 Release build, one 100,000-query run took approximately
4,832 ns/query for the exact minimum and 929 ns/query for filtered
classification. Both reported 43,731 overlaps and zero errors. This is about
5.2 times faster than always selecting the exact minimum, but still slower
than the old rounded kernel (an initial local baseline was about 60 ns/query).
These are synthetic local measurements, not a real workload throughput claim.

After exact area admission, a local 100,000-query run measured approximately
5,303 ns/query for exact distance and 961 ns/query for filtered classification,
with the same 43,731 overlaps and zero errors. Clang 22.1.8 ASan/UBSan passes
5,846 final capsule reference cases, including all 3,000 mixed-coordinate
inputs; SHA-256 `fa51fc243e75a7c95ea97eb1e45fc1aa0e435d842f30910e5b957f6bffc1d4c2`.

**Unknown:** native engine equivalence remains unchanged. Upstream context is
NGIO commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:372-375,394-413,461-470`: native capsule/phantom
construction and body-pair penetration collection do not establish this
normalized numerical convention. No private input or game execution is used.
