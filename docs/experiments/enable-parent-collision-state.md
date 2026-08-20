# Enable-parent collision-state experiment

- Status: Designed, not run
- Target runtime: Skyrim SE `1.6.1170.0`
- Authoring-graph prerequisite: Complete

## Unknown

The immutable offline graph now preserves every supported XESP declaration and
classifies missing, deleted, invalid, external, unavailable, chained, and cyclic
parents. It intentionally does not establish which active reference has a 3D or
Havok body when NGIO queries an attached CELL.

## Smallest controlled fixture

Use one project-authored exterior CELL containing identical collision statics
for an enabled root, initially-disabled root, same/opposite children of both
parent states, Pop-In, deleted parent, two-level chain, two-node cycle, and an
XLKR-only control.

At post-plugin-load, pre-attach, and post-attach, record each reference's form
flags, `ExtraEnableStateParent`, reciprocal children, `Get3D()`, and matching
Havok bodies. Toggle parents through AE Enable ID `19800` and TESObjectREFR
virtual slot `0x89`, then observe child flags, 3D, and Havok insertion/removal.

Static capture begins from TESObjectREFR AE vtable ID `190259` slots `0x06`
Load, `0x11` FinishLoadGame, `0x66` InitHavok, `0x6A` Load3D, and `0x89`
Disable, plus xrefs to ExtraEnableStateParent/Children AE vtables `186717` and
`186719`.

## Acceptance criteria

- Confirm own-initial-flag precedence with and without XESP.
- Confirm same/opposite propagation through chains and the engine's cycle rule.
- Determine missing/deleted-parent and Pop-In behavior.
- Correlate current disabled flags with actual 3D and Havok body membership at
  the exact NGIO query time.
- Prove Enable/Disable propagation and body insertion/removal ordering.
- Confirm XLKR remains independent in the runtime fixture.

Until these observations agree across repeated runs, `runtimeEnabled` and
collision inclusion remain **Unknown** and unavailable from the offline graph.
