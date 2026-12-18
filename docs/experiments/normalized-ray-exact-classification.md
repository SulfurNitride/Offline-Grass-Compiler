# Experiment: exact reference for normalized ray classification

Date: 2026-09-07

## Question

The capsule audit found rounded predicate failures and a vertex-order-sensitive
shared geometry admission boundary. Do normalized ray-triangle queries and BVH
slab traversal retain exact hits and endpoint classifications on finite
binary32 inputs?

**Hypothesis:** rounded barycentric coordinates or slab fractions can lose
boundary hits or change endpoint inclusion, even when shared geometry
validation succeeds. The current accelerated and brute-force implementations
share the same slab and triangle predicates, so their mutual agreement alone
cannot establish correctness.

## Method

Use project-authored binary32 geometry and an independent Python `Fraction`
reference. Intersect the exact segment with the triangle plane and apply exact
oriented edge half-space signs. Compare inclusive/exclusive endpoint and
front-face/two-sided policies separately. Preserve the existing explicit
coplanar/parallel no-hit convention. Compare both existing query APIs and record
shared-validator refusals separately from accepted-input class mismatches.

Start with face/edge/vertex witnesses, endpoint reversal, vertex permutations,
mixed scales, and deterministic random samples. Reduce discrepancies before
deciding whether an implementation repair fits the existing output and
admission contract. No private assets or game execution are needed.

## Result

**Confirmed:** a boundary-focused sample of 6,200 inputs (seed 284287) found
incorrect classes in both original query implementations. All inputs passed
the original geometry validator.

| Endpoint policy | Two-sided mismatches | Front-face mismatches |
| --- | ---: | ---: |
| Inclusive | 1,167 | 587 |
| Exclude start | 1,167 | 587 |
| Exclude end | 369 | 200 |
| Exclusive | 369 | 200 |

This sample deliberately targets vertex/face endpoints; these rates are not a
real-workload error estimate.

The slab false-miss reduces to triangle `(0,0,0), (0,1,0), (-1,0,0)` and ray
`(-49,-1,1) -> (0,0,0)`. Exact inclusive fraction is one. The rounded product
`49 * (1/49)` lies below one, so one axis's upper slab bound can precede
another axis's lower bound and discard the vertex hit.

The excluded-end false hit reduces to triangle `(0,0,0), (2,0,0), (0,2,0)` and
ray `(0.5,0.5,49) -> (0.5,0.5,0)`. The exact parameter is one; rounded reciprocal
multiplication can move it just below one before endpoint exclusion.

The repair uses conservative interval slabs and exact triangle/endpoint
predicates. An additional witness exposes double rounding of the published
fraction: a ray from `z=2^25` to `z=-2^-100` through a triangle at `z=1` has a
parameter just below the binary32 midpoint preceding one. Rounding through
binary64 can erase that distinction. Exact midpoint certification returns
`0x3f7fffff`; the true midpoint and a point just above it return `0x3f800000`.
Fixed C++ tests preserve these bits under all four host rounding modes.

## Extended validation

**Confirmed:** the final mixed-scale ray corpus passes **506,560/506,560**
policy comparisons: 63,320 inputs, four endpoint policies, two backface
policies, and both compiled query APIs. It includes 20,000 seeded random
triangle groups, 3,000 independently mixed-coordinate inputs, face/vertex
endpoints, permutations/reversals, coplanar/parallel cases, and fraction
midpoints. Input SHA-256 is
`8526a93755a9f855f2790ad33c49d3c62b8c9d281197a8a23b5f0a68a99e1e7a`.
Inclusive two-sided results contain 42,394 hits and 20,926 misses.

Exact interior hits whose rounded fraction cannot express an excluded endpoint
are explicitly `unsupported`; the reference checks those outcomes separately
from misses. All published fractions for supported hits match independent
integer quotient/remainder rounding exactly. Position and normal are still
approximate diagnostics. Sampling does not exhaust the finite-input domain.

Exact shared area validation now admits the 21 nondegenerate triangles rejected
in the earlier 3,000-case capsule audit, while true zero-area geometry remains
rejected. The normalized provider exercises repaired vertex endpoints and
newly admitted geometry through both ray and capsule paths. Portable CTest
passes 54/54 with the pinned-host namespace test explicitly excluded.

Clang 22.1.8 with AddressSanitizer and UndefinedBehaviorSanitizer passes the
BVH test executable and **74,560** policy comparisons (9,320 inputs, including
3,000 mixed-coordinate cases); input SHA-256
`921c90936c988b5fd60c44375c48f3bcdccc99b4ae355e96ca27cfbabbd8d080`.

Reproduce after a standalone build:

```bash
python3 tests/test_normalized_ray_exact_classification.py \
  --probe build/offline-native/offline_collision_ray_probe \
  --random-count 20000 --mixed-count 3000
python3 -m unittest tests.test_normalized_ray_exact_classification -v
```

## Contact diagnostic follow-up

**Confirmed:** an additional maximum-coordinate audit found valid endpoint hits
refused as arithmetic errors during approximate contact-position publication.
The exact intersection and fraction decisions succeeded, but the approximate
ratio could lie slightly beyond the largest finite binary32 coordinate. Its
conversion then produced infinity under the outward directed host mode.

The initial sample uses seed 284289, 2,000 generated triangles, and both ray
directions: 4,000 cases per mode. Nearest and toward-zero rounding had zero
refusals; downward had 1,000 and upward had 1,046. Input SHA-256 is
`2baf350aec6d8b5f40b0182b095591d77f4216665e7b6841508d7caa4c982e36`.
These are diagnostic-publication failures, distinct from geometric misses.

A reduced upward-rounding witness uses the following binary32 values:

```text
M = float bits 0x7f7fffff  (largest finite positive binary32)
H = float bits 0x7f456f1f
T = float bits 0x8a61740a
triangle = (M,0,T), (0,0,0), (0,0,1)
endpoint ray = (0,-H,0) -> (M,0,T)
interior ray = (M,H,T) -> (M,-H,T)
```

Both rays intersect the first vertex exactly. The repair copies exact segment
endpoint positions directly and bounds interior diagnostic coordinates by the
segment extrema before conversion. Fixed tests preserve endpoint reversal,
both signs of `M`, both query APIs, and all four host rounding modes. Interior
position and normal remain approximate; no native bit identity is inferred.

Reproduce the extended maximum-coordinate and mixed-coordinate check with:

```bash
python3 tests/test_normalized_ray_exact_classification.py \
  --probe build/offline-native/offline_collision_ray_probe \
  --random-count 128 --mixed-count 3000 --extreme-count 2000 --rounding upward
```

The `--extreme-count` value counts generated triangles; each adds start/end
vertex cases. Repeat with `nearest`, `downward`, or `towardzero` for the other
host modes. The default corpus remains unchanged when this option is omitted.

**Confirmed after repair:** all 7,704 inputs pass eight policies under each
host mode: 61,632 comparisons per mode, **246,528** across the four modes,
with zero mismatches in either compiled API. Each run contains 3,000 mixed
and 4,000 maximum-coordinate inputs; SHA-256 is
`da7cf616d16a3bbd1cd92d8745d37998eaba4619494c6fe3adabab6b383cbe02`.
The rebuilt portable CTest suite remains 54/54, and all six analytic Python
checks pass. These are bounded synthetic observations, not a native claim.

The final Clang 22.1.8 ASan/UBSan build passes the updated BVH tests and all
61,632 comparisons of this corpus under upward rounding. The explicit global
fast-math configuration, overridden by the core's strict compile/link policy,
also passes those 61,632 comparisons and all four focused collision CTests.

**Unknown:** native Havok endpoints, margins, transforms, and collector behavior.
NGIO commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:169-180,249-278`, establishes input scaling, delegation to
a native phantom raycast, and use of returned fractions; it does not establish
the normalized geometric convention. See
[ADR 0108](../decisions/0108-exact-ray-boundaries-and-triangle-area.md).
