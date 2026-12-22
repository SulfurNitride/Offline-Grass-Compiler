# Offline normalized collision geometry and BVH

- Status: Geometry/query primitive implemented; native scene conversion remains
  unsupported
- Date: 2026-09-07 (updated from the 2026-08-20 boundary)

## Evidence boundary

**Confirmed:** The pinned NGIO-NG source commit is
`cae68b63291b221dc79d36dc2751da35735c3ed6`. Its collision note identifies the
source control flow in `src/Hooks.cpp:11-47,212-328`,
`src/RaycastHelper.cpp:49-489,491-857`, and
`src/Util.cpp:54-100,103-252` (see
`docs/research/ngio-collision-cliff-boundary.md:9-21`). The pinned
CommonLibSSE-NG evidence is commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, recorded in `docs/SOURCES.md:125-129`.

**Confirmed:** The project has not established that Skyrim/Havok uses the
normalized triangle segment endpoint or backface rules implemented here. The
NGIO note records a native `hkpCastRay` minimum-fraction selection and an
independent maximum-Z update (`docs/research/ngio-collision-cliff-boundary.md:
151-155`), and records separate scene ownership for ordinary and cliff queries
(`docs/research/ngio-collision-cliff-boundary.md:185-202`). Those observations
are not treated as a triangle-intersection or ordering specification.

**Unknown:** Native NIF collision conversion, MOPP execution, scene membership,
body association, collision filters, phantom overlap, coplanar-ray behavior,
endpoint inclusion, and backface culling remain unimplemented. This milestone
does not claim NGIO or Havok compatibility.

## Implemented normalized boundary

`CollisionTriangle` accepts three finite `float` vertices, a finite ordered AABB
that encloses those vertices, and a unique `(body, triangle)` stable identity.
Exact zero-area triangles, duplicate identities, malformed bounds, non-finite
coordinates, and configured resource-limit violations fail closed. No epsilon is
used for degeneracy or intersection comparisons.

`CollisionBvh` canonicalizes triangles by stable identity, selects the split
axis by largest centroid extent with X/Y/Z tie order, stable-sorts each split by
centroid and identity, and emits pre-order nodes with deterministic leaf
primitive order. Query traversal uses a bounded local stack, while hit output is
sorted by strict fraction then stable identity. `QueryCollisionTrianglesBruteForce`
checks acceleration parity while sharing the predicates. Independent exact
`Fraction` tests now check geometry and fraction rounding as well. A BVH is not
query-ready until a complete build succeeds; default-constructed and
post-failure instances return `unsupported` rather than treating missing
geometry as empty space.

Query options default to unknown endpoint and backface semantics. Callers must
explicitly request `MakeNormalizedCollisionRayQueryOptions()` for the bounded
normalized convention (inclusive segment endpoints and two-sided triangles), or
choose `excludeStart`, `excludeEnd`, `exclusive`, and `frontFaceOnly` directly.
Unknown and invalid enum representations return
`CollisionQueryStatus::unsupported`; they are never guessed. Shared area and
ray plane/edge/endpoint classification use bounded exact integer arithmetic for
binary32 inputs. Outward-rounded binary64 interval slabs are conservative; an
uncertain enclosure retains the candidate. Published fractions are certified
binary32 round-to-nearest/ties-to-even of the exact parameter. Exact interior
hits whose fraction cannot express a requested excluded endpoint are explicitly
unsupported. Position and normalized geometric normal remain approximate
diagnostics. See [ADR 0108](../decisions/0108-exact-ray-boundaries-and-triangle-area.md)
for bounds, rounding, and evidence. This does not claim Havok numeric equivalence
or reproduce NGIO's independent hit-object and maximum-Z fields.
