# ADR 0107: exact project-normalized capsule predicates

Date: 2026-09-07

## Decision

Classify a capsule against a triangle using the exact rational minimum squared
distance for the supplied finite binary32 coordinates and radius. Tangency is
inclusive. The policy identifier is
`project-normalized-exact-dyadic-segment-triangle-inclusive-tangent-v2`.

`QueryNormalizedCapsuleTriangleOverlap` selects the exact minimum and returns a
binary64 approximation of that minimum as a diagnostic. The diagnostic never
decides overlap. `ClassifyNormalizedCapsuleTriangleOverlap` returns only a class
and an error; the scene provider uses this API because phantom body pairs need
no contact point or distance.
Its exact fallback can stop at the first feasible feature within the radius;
a miss still checks every feature. It does not calculate a global minimum or
convert a diagnostic solely to discard it.

The classifier first tries outward-rounded binary64 interval predicates for
axis/plane separation and feasible triangle-face overlap. Each arithmetic
operation expands its result by an adjacent binary64 value. Only a conclusive
enclosure may return a class. Ambiguous boundaries, a possibly zero normal,
non-finite bounds, and subnormal intermediate bounds fall back to the integer
kernel. This is an arithmetic enclosure, with no geometric tolerance.

## Rationale and bounded arithmetic

**Confirmed:** the former binary64 calculation missed both a coplanar crossing
with nearly parallel edges and a nonintegral exact face tangent. Cross-product
formulas alone repaired the crossing but still allowed rounded divisions to
change the tangent class. Fixed regression inputs and the independent
`Fraction` oracle are recorded in the
[experiment](../experiments/normalized-capsule-exact-distance.md).

All finite binary32 values are integers times a common power of two. The full
exponent span needs at most 277 bits per coordinate and 278 per difference.
The kernel uses allocation-free signed-magnitude integers with 96 32-bit words
(3072 bits), checked carries, borrows, products, and sticky overflow state.

Let each coordinate difference have magnitude below `B = 2^278`. Cross-product
components are below `2 B^2`; their squared norm is below `12 B^4`; a scalar
triple product is below `6 B^3`. A face/interior-line squared-distance numerator
is below `36 B^6`, with denominator below `12 B^4`. Comparing two such rational
distances has degree ten and coefficient below 432. Face-intersection sign
expressions have degree seven and smaller bounds. Thus the conservative
`10 * 278 + 32 < 3072` capacity covers the finite binary32 domain. Capacity is
also checked at runtime; a failure returns an explicit arithmetic error.

Feature enumeration covers endpoint-to-triangle distances, the three
segment-to-edge distances, and an interior segment/face crossing. Constrained
edge distances include endpoint boundaries and a feasible interior stationary
point. No rounded division selects a feature or decides the final inequality.

## Costs and limitations

Exact full-distance calculation is materially slower than the old rounded
kernel. The interval classifier avoids much of that work in clear cases.
`offline_collision_capsule_benchmark` provides a repeatable synthetic timing
comparison; no timing threshold is a correctness test or native performance
claim. Tangent and ill-conditioned queries may still require the full kernel.

The initial capsule checkpoint retained the shared validator's binary64
acceptance domain. A 3,000-case mixed-coordinate audit confirmed 21 nonzero-area
triangles refused when the computed normal collapsed. The subsequent
[ADR 0108](0108-exact-ray-boundaries-and-triangle-area.md) repairs ray boundaries
and replaces shared area classification with exact predicates. The final
capsule reference passes all 103,846 inputs, including those former refusals.

**Unknown:** native Havok tolerances, shape margins, scene membership,
transforms, and collector order. NGIO at commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:372-375,394-413,461-470`, constructs a native capsule and
phantom and retrieves body-pair penetrations. Those calls do not specify this
project's triangle-distance policy. Production collision-modified cache
publication remains disabled.
