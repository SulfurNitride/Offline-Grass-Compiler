# ADR-0023: Project-normalized NIF owner-space diagnostic

Date: 2026-08-20

## Status

Accepted for a bounded diagnostic layer. This is not native collision
attachment, world-space conversion, a scene provider, or a CGID mode.

## Decision

The catalog retains only the validated root-to-owner path of decoded AV
objects: block index, parent block index, and the exact serialized
`NifSceneTransform`, root first and owner last. Per-owner and catalog-wide path
element limits are preflighted; actual retained path/vector/string capacities
are charged to the catalog and owner-attachment budgets. The whole scene graph
is not retained by this boundary.

`AttachNifCollisionOwnerSpace` applies the explicitly named
`normalizedOwnerSpace` project convention to already validated CMSD-local
triangles. Serialized matrices are treated as row-major and each path element
maps `p_parent = translation + scale * (rotation * p_local)`. Parent * local
composition uses IEEE binary64 intermediates; only the final point is checked
for finite IEEE binary32 range and converted. No matrix normalization,
orthogonalization, epsilon, rigid-body transform, MOPP/shape transform, unit
conversion, or CMSD non-sentinel transform/reference interpretation is added.
Negative nonzero scale is preserved, vertex/key order is retained, and AABBs
are recomputed from output vertices. Exact post-conversion degeneracy and
non-finite/overflow results fail closed.

Revision 2026-08-23: upstream local triangles may now contain ADR-0028's
explicitly project-normalized CMSD chunk transform. This owner-space layer
still performs no CMSD interpretation and does not promote either convention
to native composition.

The owning result keeps the raw ordered path, composed diagnostic transform,
triangle keys/order, digest, capacities, and all serialized semantic blocker
bits. A successful normalized result says only that this project convention
was evaluated. `worldTransformCompositionUnknown` and
`targetBodyAssociationUnknown` remain set when supplied. The separate index
evaluates each catalog asset once in catalog order over the existing local
geometry inventory; membership and physical CELL classification are unchanged.

The existing opt-in private asset manifest reports owner path metadata,
normalized status, blockers, counts, and a canonical geometry digest. Digest
work and private serialization are bounded and transactional. The full
selection event is schema 6 because it now names ADR-0028's normalized CMSD
transform convention in addition to exposing the primitive-authoring counters;
`--catalog-only` remains its schema-3 aggregate event. The
owner-space fields and existing MOPP counters remain backward-compatible. The CLI builds this diagnostic
index only for `--private-manifest`; default execution does not add its
allocation/failure boundary. No normalized triangles are wired to
`NormalizedCollisionSceneProvider` or any compiler/CGID path.

## Evidence boundary

**Confirmed:** project-owned synthetic tests establish path retention,
capacity limits, binary64 project composition, final binary32 conversion,
AABB/key/order preservation, digest determinism, explicit failure statuses,
semantic-blocker preservation, and once-per-asset index order at
`offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

**Confirmed serialized transform evidence:** pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` identifies serialized transform
order/local object-to-parent meaning at `include/Objects.hpp:33-50` and
`src/Objects.cpp:43-67`, row-major matrix/column-vector operations at
`include/Object3d.hpp:488-563`, point application at
`include/Object3d.hpp:1093-1098`, and compose application order at
`include/Object3d.hpp:1121-1124` and `src/Object3d.cpp:323-328`.

**Inference:** parent * local aggregation along a validated graph path follows
those local-to-parent semantics. The binary64 intermediate/final binary32
policy is a deterministic project convention, not a claim of Nifly or
CommonLib numeric equivalence; the pinned sources use float arithmetic in
their direct operations.

**Unknown:** Skyrim's application of owner/root transforms to collision bodies,
runtime scene membership, rigid-body/MOPP/Havok behavior, body association,
world-space conversion, CELL attachment timing, filters/materials, and query
readiness. These remain explicit blockers/nonclaims.
