# ADR-0088: Project-normalized capsule phantom pair boundary

## Status

Accepted for the bounded offline collision milestone.

Numerical implementation updated on 2026-09-07 by
[ADR 0107](0107-exact-normalized-capsule-predicates.md) and
[ADR 0108](0108-exact-ray-boundaries-and-triangle-area.md). The pair-only
representation and native/publication boundaries below still apply.

## Decision

Use a project-owned static capsule-versus-triangle overlap kernel over the
finite segment `NgioCastRequest.start` to `.end`. The kernel computes the
exact rational minimum segment/triangle distance and admits inclusive tangency
with no unproven epsilon. It rejects non-finite endpoints/radius, zero-length
segments, nonpositive radius, invalid triangles, and arithmetic failure. This
policy is explicitly project-normalized and is not Havok equivalence.
Binary64 minimum distance is diagnostic only. The provider uses certified
interval classification with exact integer fallback and does not need a
minimum-distance diagnostic for pair collection.

The normalized provider uses the existing deterministic BVH for inclusive
capsule AABB broad phase, then a bounded narrow-phase scan of only candidate
triangles. Candidates are sorted by stable triangle key. The provider emits
one `NgioRawHit` per intersected body in stable body-ID order, with
`NgioHitGeometryKind::phantomBodyPair`; fraction, position, and normal are
unavailable and carry no geometry meaning. Box phantoms remain unsupported.

`NgioCollisionSceneQuery` validates ray-contact and pair-only batches as
different representations. Pair-only hits are consumed only for layer/base
filtering and first-body visual routing; any branch requiring contact
geometry remains fail-closed. Effective NGIO mode 1 is admitted by the
canonical config converter when all other required settings are supported.

The capsule endpoints are authoritative. `verticalSpan` is redundant finite
request metadata: it must remain positive and agree with the explicit
Z half-extent, but it is not required to equal a separately rounded endpoint
delta. This is a project request-contract rule, not a tolerance or native
Havok claim.

## Consequences

Synthetic normalized scenes can drive deterministic capsule placement and
in-memory logical CGID assembly. Publication remains disabled and native scene,
collector order, narrowphase tolerance, transforms, and Havok equivalence are
Unknown/refused. BVH broad phase bounds candidate work by the configured scene
triangle limit and provider workspace; successful provider batches report that
candidate count as diagnostic work evidence. A worst-case broad-phase result
may still visit every bounded scene triangle, so no production performance
readiness or unbounded-query claim is made.

## Evidence

- NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`,
  `src/RaycastHelper.cpp:299-489` constructs mode 1+ phantoms and consumes
  penetration pairs; `src/RaycastHelper.cpp:49-143` supplies body/layer
  filtering and `src/RaycastHelper.cpp:521-691` supplies ordinary reduction
  context. These lines do not provide ray fraction/contact geometry for the
  collector pair.
- Project kernel: `offline/include/ogc/CollisionCapsule.h` and
  `offline/src/CollisionCapsule.cpp`.
- Project BVH broad phase: `offline/include/ogc/CollisionBvh.h` and
  `offline/src/CollisionBvh.cpp`.
- Provider/query boundary: `offline/include/ogc/NgioCollisionSceneQuery.h`,
  `offline/src/NormalizedCollisionSceneProvider.cpp`, and
  `offline/src/NgioCollisionSceneQuery.cpp`.
- Synthetic tests: `offline/tests/CollisionCapsuleTests.cpp`,
  `offline/tests/NormalizedCollisionSceneProviderTests.cpp`, and
  `offline/tests/NgioCollisionSceneQueryTests.cpp`.
- Follow-up source evidence: NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`,
  [`src/RaycastHelper.cpp`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/RaycastHelper.cpp)
  lines 89-131, 279-335, and 437-452 confirms scale, lower-endpoint/local
  height, radius-only cache gate, root filtering, pair append/early-out,
  first-body selection, and cliff OR. It does not establish narrowphase or
  collector-order equivalence.
