# Exact SSE direct primitive collision-shape catalog

## Boundary

**Confirmed:** The offline parser now has a parallel, opt-in catalog result for
the exact direct chain

```text
NiAVObject -> bhkCollisionObject -> bhkRigidBody|bhkRigidBodyT
  -> bhkBoxShape | bhkSphereShape | bhkCapsuleShape | bhkConvexVerticesShape
```

The owner prefix and four leaf payloads are decoded from the canonical SSE
block spans. Existing serialized-MOPP/CMSD fields, statuses, counters, and
authoring behavior are unchanged. A primitive-only owner therefore does not
become local CMSD triangle geometry or a CGID input.

## Primary evidence and exact fields

**Confirmed:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` is the pinned primary schema
reference. Base-first `NiStreamable` transfer is documented at
`research/upstream/nifly/include/BasicTypes.hpp:447-466`; `Vector3` is three
serialized floats at `include/Object3d.hpp:89-106`; and `NiVector` is a u32
count followed by each element at `include/BasicTypes.hpp:606-649`.

The primitive records retain:

- material u32 and convex radius float inherited from `bhkSphereRepShape` and
  `bhkConvexShape`;
- box opaque u64 padding, three dimensions, and radius2;
- sphere's base-only payload;
- capsule opaque u64 padding, two Vector3 endpoints, and two radii;
- convex-vertices property triples and independently bounded `verts` and
  `normals` u32-counted Vector4 arrays.

The source order is pinned to `include/bhk.hpp:531-578,610-642,684-698` and
`src/bhk.cpp:111-117,151-163,196-202`. Semantic float fields must be finite. Opaque
property/padding words are retained as raw integer bits. Counts, byte products,
aggregate retained storage, and exact block EOF are checked before a result is
published; malformed input returns no partial primitive chain.

## Explicit non-claims

The primitive result carries blockers for filter conversion, rigid-body units,
primitive conversion, material conversion, owner/world composition, target/body
association, scene membership, query semantics, and native numeric equivalence.
It does not establish Havok overlap/ray behavior, native units, transforms,
material conversion, scene order/membership, body ownership, or numeric
equivalence. List, transform, convex-transform, phantom, nested, MOPP, and
other wrapper/topology layouts are explicit unsupported statuses. No primitive
record is sent to CGID generation or triangle authoring.

The decoder has one deliberate semantic non-ready result that retains its
fully decoded typed chain: a non-empty rigid-body constraint vector returns
raw `unsupportedConstraints`, with the exact chain, blocker mask, kind, and
error preserved. The authoring join maps that raw result to aggregate
`ownerNotReady` while counting its typed shape/kind, not its serialized-ready
total. All other primitive decoder failures are chainless; CMSD-only statuses
such as `unsupportedNamedMaterials` and `unsupportedConvexPieces` are not
valid primitive combinations.

The public `collision-asset-catalog` diagnostic reports aggregate primitive
counts under schema 3. The full `collision-asset-selection` event is schema 6
and adds only explicitly prefixed `primitive_serialized_*` authoring asset and
reference counters. The immutable authoring join preserves status, chain
presence, blocker bits, bounded errors, and typed kind without copying shape
arrays. The opt-in private reference manifest emits those per-reference,
asset, and owner summaries; it does not emit raw NIF bytes. Private paths
remain subject to the existing private-manifest policy.

The same authoring event reports demand-filtered CMSD work separately. Asset
demand is the raw prepass bit for any bound direct CELL candidate, including
structurally unavailable/non-ready assets; reference demand is independently
true only for that reference's eligible bound membership. A valid sole-owner
MOPP/CMSD asset can be `notDemanded` when no eligible direct CELL reference
binds it; it then contributes no local input/triangle work. Schema-5 raw,
decode-attempted, and decode-skipped-not-demanded counters keep those facts
separate. This is an offline workload boundary, not a native scene or query
claim.

## Reproducible project evidence

Project-authored fixtures in `offline/tests/NifCollisionChainTests.cpp` cover
both rigid-body names, all four direct leaves, non-adjacent block indices,
nullable target pointers, exhaustive truncation prefixes and trailing bytes for
each leaf, representative non-finite values for each leaf, count and caller-
cap failures, wrong/null/wrapper references, independent convex vectors, and
deterministic typed records. They also assert that malformed/resource failures
publish no partial primitive chain. Catalog fixtures in
`offline/tests/NifCollisionAssetCatalogTests.cpp` prove the primitive result
joins without changing MOPP status/counters, dynamically cover all four kind
counter branches, and that primitive storage uses separate retained-capacity
accounting. The CLI regression script proves `--catalog-only` is mutually
exclusive with all three private-output options in both separated and `=`
forms before plugin/private-path work, with no private output creation.

## Controlled stock census

**Confirmed:** Using only the documented project stock copy and explicit
`Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa`
sources, the pinned-LZ4 `--catalog-only` diagnostic reported 12,185 selected
requests, 8,141 distinct assets, 8,135 decoded assets, 49,175 reachable AV
objects, and 7,917 collision owners. Existing MOPP decoding produced 5,722
serialized-ready owners. The direct primitive slice parsed 1,896 owners:
362 box, 18 sphere, 214 capsule, and 1,302 convex-vertices. Of those, 1,719
were serialized-ready and 177 retained exact payloads with semantic-unsupported
status. No assets were extracted or retained, and no runtime was launched.

This is an exact serialized prerequisite only. The 1,719-owner delta is not a
native collision/query, scene, triangle, or CGID coverage claim.
