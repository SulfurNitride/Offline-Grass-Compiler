# ADR 0108: exact normalized ray boundaries and triangle area

Date: 2026-09-07

## Decision

Use the bounded integer arithmetic from ADR 0107 for project-normalized ray
classification and shared triangle area validation. Preserve the explicit
parallel/coplanar no-hit convention, endpoint policies, front-face/two-sided
choice, and ordering by published fraction then stable triangle key.

The ray intersects the exact triangle plane, compares its rational parameter
against the requested endpoints, and tests three exact oriented edge signs.
No rounded reciprocal or barycentric coordinate decides a hit. The largest
predicate has degree seven; the existing 3072-bit integer capacity covers the
full binary32 exponent span with independently checked overflow.

BVH slab traversal uses outward-rounded interval subtraction and division.
Only disjoint conservative parameter bounds may discard a node or primitive.
An invalid enclosure retains the candidate for exact narrow-phase testing.
The accelerated and brute-force paths continue to share these primitives;
correctness is additionally checked against an independent `Fraction` oracle.

Shared triangle validation certifies nonzero/zero area using intervals when
possible and exact integer cross products otherwise. It rejects exact zero
area, not a rounded normal that happens to collapse. This retires the
vertex-order-sensitive admission limitation found during the capsule audit.
Bounds and finite-coordinate validation remain required.

## Published fractions and diagnostics

Hit fraction is binary32 round-to-nearest/ties-to-even of the exact rational
parameter. An approximate ratio proposes a candidate; exact comparisons against
adjacent binary32 midpoints certify its rounding. A bounded correction failure
returns an arithmetic error, never an uncertified hit. The Python reference
rounds with integer quotient/remainder, avoiding binary64 double rounding.

If an exact interior hit rounds to an endpoint excluded by the requested
policy, return explicit `unsupported`. Publishing that endpoint or silently
discarding the geometric hit would both change the requested contract. Position
and normal remain approximate binary32 diagnostics; no native contact-bit
equivalence is asserted. Sorting remains by the published binary32 fraction,
not a newly introduced arbitrary-precision order.

An exact parameter of zero or one publishes the corresponding input endpoint
position directly. For an exact interior hit, bound each approximate position
coordinate by the segment's representable coordinate extrema before binary32
conversion. Those bounds follow from the already-proven parameter range; they
do not participate in intersection classification. This prevents a rounded
diagnostic just beyond the largest float from becoming infinity under directed
rounding. It does not make an interior contact position bit-exact.

## Build contract

Interval proofs require individually rounded operations, with reassociation
and contraction disabled. The core propagates `/fp:strict` for MSVC and
`-fno-fast-math -ffp-contract=off` for GCC/Clang consumers. GCC/Clang executable
linkage also receives `-fno-fast-math`, preventing a global fast-math option
from installing FTZ/DAZ startup behavior. An explicit `-ffast-math` configuration
passes the focused suite plus mixed-coordinate reference samples under this
override. The recorded runtime validation is on Linux/GCC/Clang; it is not a
new MSVC or native-engine parity observation.

## Evidence and consequences

**Confirmed:** the original 6,200-case boundary-focused sample found 1,167
inclusive two-sided class mismatches and 369 excluded-end two-sided mismatches.
Both original query implementations agreed on those incorrect classes because
they shared the predicates. Exact endpoint witnesses and the independent oracle
are in the [experiment](../experiments/normalized-ray-exact-classification.md).

The repaired ray path passes 506,560 policy comparisons (63,320 inputs across
eight policies), including 3,000 mixed-coordinate cases. Both capsule APIs pass
103,846 reference cases after exact area admission, including the 21 triangles
formerly refused in that mixed-coordinate sample. Fixed provider integration
tests exercise newly admitted geometry through both ray contacts and capsule
body pairs. The portable suite passes 54/54; the pinned-host namespace test is
explicitly excluded.

Exact predicates cost more than rounded floating-point decisions. Existing
resource limits, explicit unsupported shape handling, and production cache
publication gates remain in force. Exhaustive finite-input proof by testing,
native geometry membership, source transforms, collision margins, and native
collector equivalence remain **Unknown**.

Upstream context is NGIO commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:169-180,249-278`: inputs are scaled and sent to a native
phantom raycast, and returned fractions drive hit selection and interpolation.
Those calls do not specify this project's normalized edge or endpoint policy.
