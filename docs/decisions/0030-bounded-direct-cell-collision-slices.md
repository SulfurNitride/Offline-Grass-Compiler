# ADR-0030: Bounded normalized direct-CELL collision slices

Date: 2026-08-23

## Status

Accepted for diagnostic scene assembly. Not accepted as native Skyrim scene
membership or collision equivalence.

## Context

ADR-0029 made corpus-wide reference placement measurable, but its compact
summary intentionally retains no triangles. Generation needs cell-local
geometry without retaining transformed triangles for the whole load order or
depending on a near-cap private JSON document.

Every exterior CELL also retains
`PhysicalReferenceBlocker::largeReferenceMergeUnknown`. Clearing that bit would
invent the unresolved WRLD RNAM merge and runtime attachment result. Refusing
all geometry because of that one nonclaim, however, prevents measuring the
strictly smaller direct temporary-object slice whose serialized relation and
project-normalized transforms are already available.

## Decision

- `winning-record-id-plus-one-v1` is the project-owned stable body identity for
  one immutable winning-record snapshot. It is nonzero and unique within that
  snapshot. It is not a native Havok body identity.
- Reference placement replaces the asset-local body component of each triangle
  key with that stable reference body identity while preserving its triangle
  ordinal. This prevents two REFRs sharing one NIF from colliding in the
  normalized provider's key space.
- Owner attachment retains the exact serialized rigid-body collision-filter
  layer byte. Its interpretation as NGIO/provider filtering remains Unknown and
  does not promote native collision equivalence.
- An explicit `demandNormalizedDirectSlices` inventory mode may demand geometry
  for temporary object rows when the only effective CELL blocker is
  `largeReferenceMergeUnknown`. Default authoring demand remains unchanged.
  The blocker and the row's `blockedCell` membership are never cleared or
  relabeled.
- `BuildNifCollisionDirectCellScene` works on one CELL at a time. It validates
  the physical/authoring/owner content snapshots, requires an exterior
  worldspace/cell/coordinate identity, rejects every blocker other than the
  unresolved native merge, requires every included direct reference to be
  owner-ready, validates collision-layer range, transforms references, sorts
  bodies and triangles canonically, and returns no partial geometry on any
  failure.
- Successful results are named `normalizedDirectSliceReady`, retain the
  unresolved blocker mask, and always set `nativeSceneComplete` false. The
  resulting definition may exercise the normalized BVH provider, but a
  compiler must not treat it as a complete native collision scene.
- `--cell-scene-census` opts into this work and emits aggregate schema-7
  diagnostics. It writes no private manifest or cache.

## Consequences

The controlled Skyrim.esm-plus-Update.esm census can now assemble 1,336
candidate-bearing exterior slices containing 2,866 reference bodies and
1,859,729 transformed triangles. One excluded-only slice also builds. All
1,337 successful slices retain native-merge-unknown and zero claim native
completeness.

The current first-failure order classifies 6,469 incomplete cells as 1,267
physical-state blocked, 236 asset-unavailable, and 4,966 owner/shape
unavailable. Thirty-eight referenced cells lack the required exterior identity
and no cell reaches a resource limit. The earlier census reported one
resource-limited cell with 15,172 references, but that cell already had
physical attachment blockers. These are diagnostic cell classifications, not
counts of every failing reference in each cell.

The 2026-09-12 refusal-order amendment checks the validated CELL's physical
blockers and exterior identity before applying the 4,096-reference cap.
Unsupported cells now report the reason they cannot form a direct slice;
eligible oversized cells still refuse before per-reference geometry work.
This supersedes both the initial triangle-limit interpretation and the
intermediate reference-limit classification for the blocked stock cell. See
`offline/src/NifCollisionCellScene.cpp:233-270` and the
[controlled experiment](../experiments/nif-collision-direct-cell-scene.md).

The next generation integration may use these slices only behind an explicit
incomplete-scene gate. Native RNAM merge/membership, missing shape families,
primitive conversion, filter semantics, MOPP execution, neighborhood scope,
and collision-query equivalence remain blockers to an accurate cache claim.

## Evidence

- Implementation: `offline/include/ogc/NifCollisionCellScene.h`,
  `offline/src/NifCollisionCellScene.cpp`,
  `offline/src/NifCollisionReferencePlacement.cpp`, and
  `offline/src/CollisionAuthoringInventory.cpp`.
- Synthetic coverage:
  `offline/tests/CollisionAuthoringInventoryTests.cpp`,
  `offline/tests/NifCollisionReferencePlacementTests.cpp`, and
  `offline/tests/NifCollisionOwnerAttachmentTests.cpp`.
- Controlled corpus and validation results: `docs/RESEARCH_LOG.md` and
  `docs/build-report.md`.
