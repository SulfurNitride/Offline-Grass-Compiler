# Normalized collision scene-provider ray and capsule boundary

Date: 2026-09-07 (updated from the 2026-08-20 ray boundary)

## Scope

This note records the synthetic, runtime-independent bridge from normalized
triangle geometry to the accepted NGIO state-machine seam. It does not decode
NIF/Havok/MOPP data, construct Skyrim cells, or claim that the project’s
normalized ray policy matches a native engine query.

## Contract

`NormalizedCollisionSceneProvider` accepts a bounded set of scene definitions.
Each definition contains a complete `GrassSceneCellIdentity`, normalized
`CollisionTriangle` values, and `NgioBodyMetadata`. The provider deep-copies
all vectors, identities, optional FormKeys, and metadata. It then canonically
sorts scenes by worldspace FormKey, cell FormKey, and cell coordinates, sorts
bodies by nonzero stable body ID, validates collision layers and optional keys,
requires every triangle body to have metadata, rejects unused metadata, and
builds one deterministic `CollisionBvh` for every nonempty scene.

Build is all-or-nothing. A default provider or any provider whose latest build
failed is not ready and reports `unsupported`; a known scene with no triangles
is a deliberate ready/no-hit scene; an unknown identity never becomes empty
space. Aggregate scene, triangle, body, byte, BVH, and query-hit limits are
checked before or during the corresponding work. Resource and malformed-input
failures clear the prior scene set.

The implementation is at
`offline/include/ogc/NormalizedCollisionSceneProvider.h` and
`offline/src/NormalizedCollisionSceneProvider.cpp`. The focused synthetic
tests are at
`offline/tests/NormalizedCollisionSceneProviderTests.cpp`.

## Ray mapping

The provider accepts only a finite `NgioCastRequest` with `shape == ray`, zero
phantom extents and capsule radius, distinct finite endpoints, and a positive
finite `verticalSpan`. Endpoints are authoritative; the redundant span is not
compared to a recomputed endpoint difference because float rounding at large
world coordinates can make those values differ. It maps the request to
`CollisionRay` and uses `MakeNormalizedCollisionRayQueryOptions()`: inclusive
endpoints and two-sided triangles. This is an explicit project normalized
policy, not a source-confirmed Skyrim/Havok endpoint or backface rule.

Collision hits are already ordered by the BVH’s stable fraction/key contract.
The provider copies each finite contact into `NgioRawHit`, assigns strictly
increasing collector orders, and returns the scene’s already-owned sorted body
table (bounded by `maximumReturnedBodies`). This avoids copying optional
FormKey strings during a query while preserving the inherited batch contract;
callers’ NGIO `maximumBodies` must accept the explicit table. A hit or body
table bound overflow is unsupported and never silently truncated. One mutable
hit workspace is reserved at build time; provider-owned identity pointers and
spans are valid only until the next provider operation. Build/rebuild and
destruction also invalidate borrowed results. The provider is
single-query-at-a-time and not reentrant or thread-safe.

Triangle area and ray boundary decisions now use exact predicates with
conservative interval BVH slabs. Hit fractions use certified binary32 rounding;
position and normal remain approximate. The normalized policy is documented in
[ADR 0108](../decisions/0108-exact-ray-boundaries-and-triangle-area.md).

## Capsule phantom and unsupported operations

Mode-one capsule phantoms are supported only as a project-normalized static
overlap query. The request segment is tested against each BVH-pruned triangle
with the inclusive segment/triangle distance policy recorded in
`docs/decisions/0088-normalized-capsule-phantom-pair-boundary.md`. Candidate
classification now uses the exact dyadic v2 policy and a certified interval
filter with exact fallback, as recorded in
[ADR 0107](../decisions/0107-exact-normalized-capsule-predicates.md). Candidate
triangle keys are sorted before testing; one pair-only hit is retained per
body, and the final body-ID order is the project policy. Pair hits contain
body identity and collector order only: fraction, position, and normal are
not available and are never assigned meaning. Box phantoms, texture sampling,
and nearest visual-shape classification remain explicitly unsupported. Known
empty scenes return no-hit; malformed dimensions, workspace overflow, and
provider failures return no partial results.

The explicit capsule endpoints are authoritative. `verticalSpan` is redundant
finite request metadata and remains positive and coherent with the requested
Z half-extent, but it is not compared exactly with an independently rounded
endpoint delta. This avoids rejecting ordinary binary32 endpoint arithmetic;
it does not add an epsilon or claim native equivalence.

The provider is safe to use for the active-scene legacy/upward/support ray
path and owner-scene normalized capsule mode in `NgioCollisionSceneQuery`.
The diagnostic direct-CELL preflight path connects project-normalized source
triangles, candidate placement, and in-memory CGID assembly. Production
collision-modified output remains disabled because native transform and
membership contracts are not established; see
[the direct-CELL scene note](nif-collision-direct-cell-scene.md).

## Evidence and boundaries

**Confirmed:** The provider’s ownership, state, validation, deterministic
ordering, normalized ray/capsule mapping, pair-only provenance, unsupported
operations, and NGIO integration are established by project-authored tests.
The existing BVH’s normalized input and explicit policy contract is documented in
[`offline-collision-bvh.md`](offline-collision-bvh.md).

**Confirmed source context:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` (`src/Hooks.cpp:237-305`,
`src/RaycastHelper.cpp:49-143,169-489,521-855`) establishes the surrounding
owner/active scene roles and reduction/state-machine context. CommonLibSSE-NG
commit `b93280e832f263dbef44e44cbe2936622a02f91a` is pinned declaration
evidence used by the broader adapter.

**Unknown:** Native scene membership and filters, world transforms, NIF/Havok/
MOPP conversion, phantom cache behavior, endpoint/backface/coplanar rules,
native collector ordering, and numeric or engine/NGIO equivalence. The
project-normalized overlap is not a Havok substitute; those boundaries must be
resolved by separately controlled evidence before production wiring.
