# Enable-parent collision-scene boundary

- Status: immutable authoring inventory implemented; collision membership
  remains runtime-capture-blocked
- Version: `OfflineGrassCore 0.2.1`
- Runtime launch: none

## Confirmed authoring and runtime structures

`XESP` is exactly eight bytes: a placed-reference FormID, a flags byte, and
three trailing bytes. Flag `0x01` means the child is the opposite state of its
parent and `0x02` is named Pop In. The permitted parent family is `PLYR`,
`ACHR`, `REFR`, `PGRE`, `PHZD`, `PMIS`, `PARW`, `PBAR`, `PBEA`, `PCON`, and
`PFLA`. Bits outside `0x03` and nonzero trailing bytes have no pinned runtime
meaning and must remain explicit unsupported data.

Skyrim materializes a separate runtime graph. CommonLib's
`ExtraEnableStateParent` contains flags plus an `ObjectRefHandle` parent, while
`ExtraEnableStateChildren` retains reciprocal child handles. Deletion remains
form flag `0x20`; both CommonLib `IsDisabled()` and `IsInitiallyDisabled()` read
the mutable `0x800` form flag. That naming does not prove the flag is immutable
authoring state after load.

`XLKR` is unrelated. It is a keyword/reference table exposed as
`ExtraLinkedRef`; it must not be treated as an enable edge or used to propagate
state.

## Collision boundary

NGIO does not inspect XESP, deletion, initial-disable, or XLKR during candidate
filtering. It queries only bodies already present in the attached CELL's Havok
world. Therefore a plugin-only boolean filter cannot claim compatibility until
the earlier engine attachment, enable propagation, 3D creation, and Havok body
membership rules are reproduced.

xEdit's LOD tool uses this authoring formula:

```text
without XESP: declared_disabled = child.initially_disabled
with XESP:    declared_disabled = parent_disabled XOR opposite_flag
```

That formula is corroborating tool behavior, not Skyrim runtime evidence. In
particular, missing/deleted parents, parent chains/cycles, Pop In, script or
quest changes, and runtime Enable/Disable calls remain unresolved. A future
index may expose the formula only under an explicitly non-runtime inferred
status.

## Smallest safe implementation

`EnableStateAuthoringGraph` now implements this boundary. It accepts only active
placed-inventory `DecodedRecord()` values and validates every node against the
same immutable winning-record snapshot. Non-decoded tombstone, malformed, or
unresolved entries are counted but never become active nodes.

For each root it retains the clear/set initial flag. For each XESP edge it keeps
the raw parent FormID, resolved FormKey, raw flags, opposite/Pop-In/unknown-bit
classification, all three trailing bytes, and winning parent type/source/
deletion provenance. Parent status distinguishes another decoded graph node,
a valid external placed type, missing, deleted, invalid type, and a live REFR/
ACHR whose decoded inventory node is unavailable.

An iterative traversal records the terminal class and decoded-parent hop count.
Cycle members have a deterministic representative and cycle length; nodes
leading into a cycle remain distinct and retain their distance. There is no XOR
evaluator, `runtimeEnabled`, CELL attachment, or collision-inclusion field.
Nothing is wired to CompilePlan or BaseLand.

## Closing experiment

Use a project-authored exterior CELL containing identical collision statics for
enabled and initially-disabled controls, same/opposite children of both parent
states, Pop In, a deleted parent, a two-level chain, and an XLKR-only control.
At post-plugin-load, pre-attach, and post-attach, log form flags,
`ExtraEnableStateParent`, reciprocal children, `Get3D()`, and matching Havok
bodies. Toggle parents through AE Enable ID `19800` and TESObjectREFR virtual
slot `0x89`, then observe child flags, 3D, and Havok insertion/removal.

The bounded static start points are TESObjectREFR AE vtable ID `190259` slots
`0x06` Load, `0x11` FinishLoadGame, `0x66` InitHavok, `0x6A` Load3D, and `0x89`
Disable, plus xrefs to ExtraEnableStateParent/Children AE vtables `186717` and
`186719`.

## Evidence

- Mutagen `EnableParent.xml:3-11` and `EnableParent.cs:5-10`.
- xEdit `wbDefinitionsTES5.pas:3075-3082` and, as tool-only inference,
  `wbLOD.pas:3278-3295`.
- CommonLib `ExtraEnableStateParent.h:9-27`,
  `ExtraEnableStateChildren.h:10-24`, `TESObjectREFR.cpp:655-658,699-702,
  719-722`, `TESObjectREFR.h:164-183`, `ExtraLinkedRef.h:12-34`, and
  `ExtraDataList.cpp:223-246`.
- Pinned NGIO `RaycastHelper.cpp:299-319,599-616` and `Hooks.cpp:49-80`.
- Implementation: `offline/include/ogc/EnableStateGraph.h`,
  `offline/src/EnableStateGraph.cpp`, and the project-authored
  `offline/tests/EnableStateGraphTests.cpp`.
