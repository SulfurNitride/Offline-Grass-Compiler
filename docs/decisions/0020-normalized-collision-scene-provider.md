# ADR-0020: Normalized collision scene-provider lifetime and ray policy

Date: 2026-08-20

## Status

Accepted for the synthetic offline provider seam. It is not the production
scene provider and does not authorize native/game integration.

## Decision

Use `NormalizedCollisionSceneProvider` as the bounded bridge between explicit
normalized `CollisionTriangle`/`CollisionBvh` data and the existing
`NgioCollisionSceneProvider` interface. A build owns scene identities,
triangles, optional FormKeys, body metadata, and one BVH per nonempty scene.
Builds are all-or-nothing and canonically sort scene identities and body
records. Duplicate identities, invalid geometry, missing triangle-body
metadata, unused metadata, and bounded-resource failures reset the provider to
not-ready.

The provider has three observable states: not successfully built, successfully
built with an unknown requested identity, and successfully built with a known
identity. A known scene with zero triangles is an explicit ready/no-hit scene;
it is never inferred for an unknown identity. Ray results use the explicit
project normalized inclusive/two-sided policy exposed by
`MakeNormalizedCollisionRayQueryOptions()`. This policy is a project
convention, not a claim about Skyrim/Havok endpoint or backface behavior.

Ready results borrow the provider-owned scene identity pointer and sorted body
table; hit spans and identity pointers are valid until the next provider
operation. Build/rebuild and destruction invalidate borrowed results. The
provider uses one bounded mutable hit workspace and is
single-query-at-a-time, non-reentrant, and non-thread-safe. Callers must
consume results before querying again. Phantom casts, landscape texture
sampling, and nearest visual-shape classification return explicit unsupported
results rather than being approximated with rays.

The provider remains independent of native NIF/Havok/MOPP conversion, scene
membership/filter/phantom behavior, world transforms, asset catalogs,
BaseLandCompiler, and the CLI. It is not wired as a production default.

## Rationale

The existing BVH deliberately accepts only finite normalized triangles and
stable identities. The provider preserves that deterministic contract while
making the lifetime boundary explicit: source spans may be temporary because
the provider deep-copies them, and result spans cannot outlive the next
provider operation or Build/rebuild.
Canonical sorted records avoid pointer/address or unordered-container ordering
from becoming observable. Bounded aggregate counts, bytes, BVH limits, and a
single preallocated query workspace prevent a malformed scene or hit set from
turning into unbounded work.

The NGIO state-machine adapter already distinguishes owner CELL phantom roles
from active CELL ray/support roles. This provider implements only the active
ray half, so the role remains explicit and future phantom/native providers
cannot be silently substituted. The source basis is NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, particularly
`src/Hooks.cpp:237-305` and
`src/RaycastHelper.cpp:49-143,169-489,521-855`; CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` is declaration evidence only.

## Consequences

- Synthetic normalized ray collision can flow through the accepted NGIO
  decision state machine with deterministic hit/body identities.
- Empty scenes can be represented safely, while absent or unbuilt scenes fail
  closed instead of becoming accidental empty space.
- Callers must serialize provider queries and consume borrowed spans promptly.
- Native scene construction, primitive overlap, filtering, endpoint/backface/
  coplanar behavior, collector ordering, and engine numeric equivalence remain
  Unknown and require a separately evidenced adapter.
- Production integration remains blocked until world-space transforms, native
  scene membership, and non-ray primitive semantics are established.
