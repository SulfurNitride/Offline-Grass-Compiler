# Experiment: effective CELL and WRLD water resolution

- Status: Complete for the CommonLib exterior-water path; malformed input is
  reported explicitly
- Priority: P0

## Objective

Determine the exact water level supplied to grass placement for every exterior
cell, including explicit CELL `XCLW`, the CELL default-water marker, WRLD DNAM
defaults, and parent-worldspace water inheritance.

## Confirmed algorithm

Pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`
defines WRLD `WNAM`/`PNAM`, `NAM2`, `NAM3`, `NAM4`, and the two-float `DNAM`
layout in
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:3-17,93-104`.
Pinned xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
names PNAM bit 3 `Use Water Data` at
`Core/wbDefinitionsTES5.pas:10659-10678` and independently defines the NAM3/
NAM4 and DNAM layouts at `Core/wbDefinitionsCommon.pas:9714-9734`.

The standalone raw decoder and synthetic tests cover those fields without
discarding provenance. All 37 WRLD records in the local official `Skyrim.esm`
decode: 34 have parent data, 31 NAM2 water, 30 paired NAM3/NAM4 LOD water, and
30 DNAM defaults.

Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` supplies the complete pure path:

- `src/RE/T/TESObjectCELL.cpp:102-114` returns negative FLT_MAX when `HasWater`
  is clear or `IsInteriorCell` is set. XCLW wins only when it is less than
  float `2147483600.0f`; otherwise the owning WRLD supplies its default.
  A null owning-WRLD pointer returns the same negative-FLT_MAX value with the
  offline status retained as `missing-worldspace`.
- `src/RE/T/TESWorldSpace.cpp:17-24` follows `parentWorld` while the current
  WRLD has `ParentUseFlag::kUseLandData`, then returns that WRLD's DNAM water
  height. This is bit 0, not the separately named bit-3 `kUseWaterData`.
- `include/RE/N/NiMath.h:5` defines the engine-facing `NI_INFINITY` used here as
  FLT_MAX, so the no-water result is negative FLT_MAX rather than IEEE
  negative infinity.

Pinned xEdit additionally confirms legacy one-byte CELL DATA expansion at
`Core/wbDefinitionsTES5.pas:1703-1709` and the maximum-float XCLW `Default`
representation at lines 1710-1719.

## Implemented safety extension

Valid loaded engine records provide pointers and initialized float members, so
CommonLib does not need graph-error handling. Offline inputs can be malformed.
The resolver therefore preserves the exact valid-path branches and adds
distinct `missing-cell-flags`, `missing-worldspace`, `missing-parent`,
`missing-worldspace-default`, and `parent-cycle` statuses. It never substitutes
a plausible height for one of these failures.

Synthetic tests cover the multi-level bit-0 loop, prove bit 3 alone does not
traverse, finite/threshold/absent/maximum/NaN XCLW branches, interior/no-water return,
legacy flags, every explicit graph failure, and cycle termination.

## Stock acceptance

The `Skyrim.esm` plus `Update.esm` plan resolves all 15,648 exterior LAND jobs:
689 use literal CELL XCLW, 14,955 use a WRLD default (including parent
inheritance), and 4 report `no-water`. No job reports missing flags,
worldspace/default/parent, cycle, or interior status. Cell events retain raw
DATA/XCLW/DNAM/PNAM fields, raw parent FormID, resolved parent FormKey, and the
effective source WRLD.

The five base masters extend this to 52,183 jobs: 754 `resolved-cell`, 51,425
`resolved-worldspace`, and 4 `no-water`, again with every unsupported count at
zero.
