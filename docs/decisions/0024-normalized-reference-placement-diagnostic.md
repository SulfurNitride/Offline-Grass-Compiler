# ADR-0024: Project-normalized REFR collision placement diagnostic

Date: 2026-08-20

## Status

Accepted for a bounded diagnostic/staging layer. This is not native collision
attachment, world-space conversion, scene membership, query readiness, or a
CGID/compiler behavior.

The v1 host-libm rotation portion is superseded by ADR-0027 and the v2 bounded
native-matrix integration. The point application, owner composition,
scale/translation, and final-coordinate policy remain project diagnostics.

## Decision

`PlaceNifCollisionReference` consumes one `PhysicalReferenceRow` and one
normalized owner-space attachment. It retains the serialized DATA position and
radian rotations and raw XSCL bits. The original v1 convention was:

```text
R = Rz * Ry * Rx
p_reference = translation + scale * (R * p_owner)
```

The matrices are active, right-handed, column-vector matrices. Binary64
intermediates are used for the project calculation, followed by finite
binary32-range and exact post-conversion geometry checks. Negative nonzero
scale is accepted; zero/nonfinite values, arithmetic/range failure, and exact
degeneracy fail closed. Triangle keys and source order are preserved, AABBs
are recomputed exactly, and the existing canonical final-float digest is used.
No epsilon, matrix normalization, orthogonalization, rigid-body/MOPP/CMSD
transform, body association, or runtime enable/parent behavior is inferred.

`BuildNifCollisionReferencePlacementIndex` joins the physical index,
authoring inventory, and owner-attachment index by CELL/reference/base/asset
identity and an opt-in exact raw DATA/XSCL snapshot aligned with each
reference. It emits one row per
authoring direct-reference record in canonical CELL/reference order. Only
`directCellCandidate` rows are evaluated; unsupported groups, actor rows,
persistent/visible-distant rows, blocked rows, and unavailable assets/owner
geometry remain explicit non-ready summaries. Ready rows retain NIF semantic
blockers and are never promoted to scene-ready. Placed triangles are released
after each summary row.

All structural, allocation, and resource failures are transactional. The
caller may narrow per-reference and aggregate work/triangle/string/retained
limits. Summary storage reports actual row/string/digest capacities. The
diagnostic does not mutate shared asset attachments and does not create a
native body identity for references sharing an asset. Placement mode additionally
retains fixed content provenance (asset byte count, catalog/local status, and a
parsed 32-byte SHA-256 when present) in an optional parallel owner-index vector;
the existing owner-entry layout and default private asset-manifest storage
remain unchanged. The placement join compares this exact content identity and
does not treat it as a native body identity.

Revision 2026-08-23: v2 constructs the bounded native REFR matrix exactly as
`Rx(-x) * (Ry(-y) * Rz(-z))`, retains all nine bits, and transposes it before
the existing active column-vector diagnostic. Inputs outside ADR-0027's proven
domain fail explicitly. This revision promotes only matrix construction, not
the surrounding placement formula.

## Evidence boundary

**Confirmed:** serialized REFR DATA contains three position and three rotation
float32 values, and XSCL is a float32 with a default of one when absent, from
Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/PlacedObject.xml:3-80` and
`Common Subrecords/Placement.xml:3-7` (Placement DATA/XSCL declarations).
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbInterface.pas:8104-8112,8145-8152` (`wbFloatAngle`) and
`Core/wbInterface.pas:300,5339-5348` (4096-unit/floor position-to-grid
mapping), establishes the tool display/radian and cell mapping facts used by
this boundary. `Core/wbDefinitionsCommon.pas:8416-8432` is retained only for
the serialized XCLC CELL schema.

**Confirmed project behavior:**
`offline/include/ogc/NifCollisionReferencePlacement.h`,
`offline/src/NifCollisionReferencePlacement.cpp`, and
`offline/tests/NifCollisionReferencePlacementTests.cpp` establish the named
matrix convention, raw-bit retention, deterministic digest, AABB policy,
failure statuses, and bounded transactional placement under synthetic input.
`PhysicalReferenceIndex` and `CollisionAuthoringInventory` retain the
identity/blocker joins at their existing source locations. Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` is used only for the existing NIF
owner-space algebra boundary.

**Unknown:** Skyrim's Euler order/handedness, REFR-to-body transform,
CELL/world attachment, RNAM merge, enable/XESP/XATR/parent-worldspace
semantics, rigid/MOPP/CMSD transforms, body association, filters/materials,
scene membership/order/query readiness, and native numeric equivalence. The
Rz*Ry*Rx operation is therefore a project convention/approximation only.
