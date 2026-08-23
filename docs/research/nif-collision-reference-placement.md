# Normalized REFR collision placement

This note records the bounded project diagnostic introduced by ADR-0024 and
its ADR-0027 native REFR matrix-construction revision.

## Confirmed serialized inputs

The existing placed-reference decoder retains REFR/ACHR DATA position and
rotation fields as finite binary32 values and XSCL as an optional finite
binary32, using one when XSCL is absent (`offline/src/PlacedReferenceRecords.cpp:145-232`).
The physical index copies those values without changing their bits into its
compact 44-byte rows (`offline/src/PhysicalReferenceIndex.cpp:469-517`).
Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/PlacedObject.xml:3-80` and
`Common Subrecords/Placement.xml:3-7`, is the pinned serialized DATA/XSCL
source. xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbInterface.pas:8104-8112,8145-8152` and
`Core/wbInterface.pas:300,5339-5348`, is the pinned
`wbFloatAngle`/radian-display and 4096-unit/floor authoring cell-coordinate
source. `Core/wbDefinitionsCommon.pas:8416-8432` is the XCLC schema citation.

## Diagnostic policy

`offline/src/NativeRefrRotation.cpp` now constructs the **Confirmed** bounded
native REFR-local matrix `Rx(-x) * (Ry(-y) * Rz(-z))` with the promoted exact
binary32 contract. The placement adapter retains its nine bits and transposes
it to preserve the prior active right-handed column-vector diagnostic before
applying translation plus scaled rotated owner coordinates. Only matrix
construction is native-promoted; transpose/point application and the rest of
the formula remain **Confirmed project-authored behavior**, not native
evidence. Inputs outside the proven normal helper domain fail explicitly.
Binary64 checks precede final binary32 conversion; no epsilon or normalization
is introduced. Source triangle ordinals and order survive; ADR-0030 replaces
the asset-local body component with stable project reference identity
`winning-record-id-plus-one-v1`. Bounds are exact extrema, and the final
geometry digest is canonical over little-endian key and binary32 vertex bits.

The summary index joins CELL/reference/base/asset ordinals and, in placement
mode, checks an exact seven-word raw DATA/XSCL snapshot aligned with each
authoring reference rather than relying on a probabilistic fingerprint.
Placement mode likewise retains fixed asset-content provenance (bytes, parsed
SHA-256, and catalog/local statuses) in an optional parallel owner-index
vector, rejecting a same-sized unrelated owner index before row evaluation
without changing the existing private asset-manifest entry layout.
Rows for persistent group 8, visible-distant group 10, actors, unsupported or
blocked groups, missing assets, and unavailable owner geometry remain
non-ready. Semantic NIF blockers are retained on ready rows. Triangles are
never retained in the summary index.

## Evidence labels and limits

**Confirmed:** synthetic tests establish exact native signed-zero, tiny,
normal-reduction, noncommuting-fixture, and matrix-association bits plus
identity, translation, individual rotations, negative scale, raw-bit/digest
stability, exact AABB, range/zero/nonfinite/domain failures, and release of
placement storage on failure.

**Inference:** treating DATA rotations as radians in the project adapter is
consistent with the pinned xEdit display helper and existing decoder naming.

**Unknown:** the large/table trig domain, native matrix point application,
REFR/NiAV/NIF-owner/body composition, XSCL/translation order, world/CELL
attachment, RNAM merge, enable/XESP/XATR and parent-worldspace behavior,
rigid/MOPP/CMSD conversion, native body identity, filters/materials, and
scene/query readiness. ADR-0030's stable body ID is a project namespace only.
A finite
binary64 overflow is defensively classified by the adapter but cannot be
reached with validated finite binary32 placement/geometry magnitudes alone
(the largest product is roughly 1e77); binary32 range overflow remains
reachable and is tested.
