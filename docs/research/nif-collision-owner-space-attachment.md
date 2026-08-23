# NIF owner-space attachment diagnostic

## Question

Can the existing decoded scene-graph path and CMSD-local triangles be joined
into a deterministic owner-space diagnostic without claiming native collision
attachment or scene readiness?

## Confirmed project boundary

`NifCollisionAssetCatalog` retains a bounded exact root-to-owner path from the
validated `ParentIndices()` relation and decoded AV transforms. Each retained
element records its block and parent identity. `NifCollisionOwnerAttachment`
validates that relation again, requires one serialized-ready owner chain, and
applies a project convention named `normalizedOwnerSpace`. It composes row-major
transforms as parent * local using binary64 intermediates, converts only final
coordinates to finite binary32, recomputes vertex-extrema bounds, preserves
keys/order, and rejects non-finite, range-overflow, or exactly degenerate output.
The implementation and capacity accounting are in
`offline/include/ogc/NifCollisionOwnerAttachment.h:1-210`,
`offline/src/NifCollisionOwnerAttachment.cpp:1-746`, and
`offline/src/NifCollisionAssetCatalog.cpp:157-762`.

The separate owner-attachment index evaluates each catalog asset exactly once
in catalog order over the existing local inventory. Non-ready local geometry
remains an explicit status; membership remains in `CollisionAuthoringInventory`
and is not consumed as a scene attachment. The asset-select CLI constructs the
index only for the opt-in `--private-manifest`; default public execution keeps
its prior resource/failure boundary. Normalized geometry is not added to the
public diagnostic event (schema 6 for full selection; schema 3 remains the
catalog-only aggregate event) or wired to a provider/compiler.

## Evidence and precision

**Confirmed:** project-authored synthetic tests cover identity, translation,
negative scale, noncommuting nested transforms, AABB recomputation, exact key
order, binary32 range and post-conversion degeneracy, double overflow,
malformed/duplicate/non-adjacent paths, owner/chain mismatch, empty geometry,
caller caps, blockers, deterministic digest, catalog path caps, and index
order/capacity at `offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

**Confirmed serialized facts:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` documents serialized transform
ordering and local-object-to-parent semantics in `include/Objects.hpp:33-50`
and `src/Objects.cpp:43-67`; its row-major matrix/column-vector and point
operations are at `include/Object3d.hpp:488-563,1093-1098`, and composition
application order is at `include/Object3d.hpp:1121-1124` and
`src/Object3d.cpp:323-328`.

**Inference:** validated graph aggregation uses parent * local because those
serialized local-to-parent semantics compose in that order. Nifly/CommonLib
direct arithmetic is float; this project's binary64 intermediate/final
binary32 policy is a reproducible diagnostic convention and is not claimed to
be numerically native-compatible. Serialized NiAV fields are not copied into
runtime `NiTransform` memory layouts, and CMSD transform fields remain out of
scope.

**Unknown:** whether Skyrim applies this path to collision bodies, how rigid
bodies/MOPP/Havok and body association behave, whether any reference belongs
to a runtime scene/CELL, and whether normalized results are query-ready.
