# Normalized direct-CELL collision slices

This note records the bounded diagnostic scene assembler accepted by ADR-0030.

## Confirmed project behavior

`BuildNifCollisionDirectCellScene` consumes immutable physical-reference,
collision-authoring, owner-attachment, and winning-record snapshots for one
CELL. Before transformation it checks CELL identity, reference order, exact
DATA/XSCL placement bits, asset ordinals, and asset-content provenance. Every
included temporary object must have normalized owner geometry and an exact
serialized rigid-body layer byte in the provider's 0..63 metadata range.

The builder computes a nonzero `winning-record-id-plus-one-v1` body ID for each
reference. Reference placement remaps the asset-local triangle body key to that
ID while retaining the source triangle ordinal. Bodies and triangles are
sorted by their stable keys before publication. Duplicate bodies/triangles,
inconsistent metadata, invalid geometry, unavailable owners, unsupported
layers, and resource failures return no partial vectors.

Geometry demand for this diagnostic is separately opt-in. A temporary object
may demand local geometry when the only effective CELL blocker is
`largeReferenceMergeUnknown`; the inventory still retains `blockedCell`, raw
and effective blocker bits, and default non-census demand behavior. Thus the
optimization does not claim that Skyrim selected the reference.

Every successful result is a **Confirmed project-normalized direct slice** and
sets `nativeSceneComplete=false`. Feeding its definition to the normalized BVH
provider confirms only deterministic project query plumbing.

## Controlled stock census

Two explicit ordered BSA sources and Skyrim.esm plus Update.esm were evaluated
without launching Skyrim or accessing the deferred modlist. The schema-7
`--cell-scene-census` result examined 7,844 referenced cells:

- 1,336 candidate-bearing slices ready;
- one excluded-only slice ready;
- 2,866 normalized reference bodies and 1,859,729 transformed triangles;
- 1,337 successful slices with unresolved native large-reference merge;
- zero native-complete slices;
- 1,266 first-failure physical-blocked cells;
- 236 first-failure asset-unavailable cells;
- 4,966 first-failure owner-unavailable cells;
- 38 unsupported (non-exterior) CELL identities;
- one resource-limited cell; and
- zero unsupported-layer, placement-failure, or allocation-failure cells.

Direct-slice demand evaluated 3,257 asset ordinals and decoded 1,918 viable
assets once, retaining 635,090 asset-local triangles before per-reference
placement. Two final complete census runs produced byte-identical schema-7
public output with SHA-256
`b77fff2ed4bafc4b851207cb35b4ea975eda5263eac442d9ef5c3b1848d2cdb2`.

## Evidence labels and nonclaims

**Confirmed:** snapshot validation, exact serialized layer retention, stable
project body IDs, canonical per-cell assembly, transactional limits, provider
construction, CLI classification, and controlled-corpus counts.

**Inference:** a winning-record-derived ID is a useful deterministic project
body namespace for one snapshot. It does not imply Skyrim uses this identity.

**Unknown:** native WRLD RNAM merge and attachment, persistent/visible-distant
and enable-state membership, body creation/order, collision-filter conversion,
Havok units/materials/MOPP behavior, primitive conversion, neighborhood scene
scope, and NGIO overlap/ray equivalence. No successful slice is evidence that
the corresponding native scene is complete.
