# Normalized collision scene-provider ray boundary

Date: 2026-08-20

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
The provider maps each to an exact finite `NgioRawHit`, assigns strictly
increasing collector orders, and returns the scene’s already-owned sorted body
table (bounded by `maximumReturnedBodies`). This avoids copying optional
FormKey strings during a query while preserving the inherited batch contract;
callers’ NGIO `maximumBodies` must accept the explicit table. A hit or body
table bound overflow is unsupported and never silently truncated. One mutable
hit workspace is reserved at build time; provider-owned identity pointers and
spans are valid only until the next provider operation. Build/rebuild and
destruction also invalidate borrowed results. The provider is
single-query-at-a-time and not reentrant or thread-safe.

## Unsupported operations and roles

Texture sampling, phantom casts, and nearest visual-shape classification are
explicitly unsupported. Their known-scene responses preserve the reported
identity; unknown or unbuilt scenes remain unknown. The provider is therefore
safe to use for the active-scene legacy/upward/support ray path in
`NgioCollisionSceneQuery`, while owner-scene phantom mode fails closed. It is
not connected to `NifCompressedMeshGeometry`, the collision asset catalog,
`BaseLandCompiler`, or CLI output because local/world transform and native
membership contracts are not established.

## Evidence and boundaries

**Confirmed:** The provider’s ownership, state, validation, deterministic
ordering, normalized ray mapping, unsupported operations, and NGIO integration
are established by project-authored tests. The existing BVH’s normalized input
and explicit policy contract is documented in
[`offline-collision-bvh.md`](offline-collision-bvh.md).

**Confirmed source context:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` (`src/Hooks.cpp:237-305`,
`src/RaycastHelper.cpp:49-143,169-489,521-855`) establishes the surrounding
owner/active scene roles and reduction/state-machine context. CommonLibSSE-NG
commit `b93280e832f263dbef44e44cbe2936622a02f91a` is pinned declaration
evidence used by the broader adapter.

**Unknown:** Native scene membership and filters, world transforms, NIF/Havok/
MOPP conversion, phantom overlap/cache behavior, endpoint/backface/coplanar
rules, native collector ordering, and numeric or engine/NGIO equivalence.
Those boundaries must be resolved by a separately evidenced provider before
production wiring.
