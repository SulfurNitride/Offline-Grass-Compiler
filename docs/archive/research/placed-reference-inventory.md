# Winning placed-reference inventory

- Status: Plugin-data inventory implemented; runtime scene attachment unknown
- Version: `OfflineGrassCore 0.2.1`
- Stock inputs: Skyrim.esm followed by Update.esm

## Implemented boundary

`PluginScanner` retains the physical WRLD/CELL context and CELL child-group
type for every record. Group 8 is persistent children, group 9 is temporary
children, and group 10 is visible-distant children. The scanner does not turn
that physical provenance into a claim about runtime attachment.

The common REFR/ACHR decoder retains raw record flags, required nonzero `NAME`,
the six finite `DATA` position/rotation floats, optional finite `XSCL`, the
eight raw `XESP` bytes, and optional `XOWN`/`XRNK`. Rotations remain stored in
radians. Absent scale has the declared authoring default `1.0`; finite zero and
negative values are preserved without assigning runtime scale policy. Deleted
winning references are payload-independent tombstones.

`BuildWinningPlacedReferenceInventory` resolves each active winner's base,
WRLD, CELL, enable-parent, and gameplay-owner FormIDs in the winning record's
source-plugin context. It validates ACHR bases as `NPC_`, REFR bases against
xEdit's declared permitted type set, physical owners as live WRLD/CELL winners,
enable parents against the pinned placed-reference family, and owners as live
FACT/NPC_ winners. Missing/deleted targets, malformed data, unresolved
references, invalid base types, and deleted placed winners remain separate
statuses and counters. `DecodedRecord()` exposes payload only for the exact
`decoded` status, so partial failed decodes and tombstones are not usable by
future scene code accidentally.

This API is deliberately not a collision scene. Inventory membership does not
prove final enabled state, large-reference ownership, loaded-cell attachment,
Havok body creation, body order, or collision-layer inclusion.

## Stock result

The two-master inventory contains 713,023 winning placed references: 702,491
REFR and 10,532 ACHR. It decoded 712,929 active entries and retained 93 deleted
tombstones. There were zero missing required fields, malformed payloads or
records, unresolved links, missing bases, or deleted bases.

One official record remains an explicit schema exception rather than being
silently accepted: Skyrim.esm REFR `000A9D18` resolves `NAME` to SPEL
`0004D3F8`, outside xEdit's permitted REFR base set.

The physical/flag inventory contains:

- 41,488 persistent flags and exactly 41,488 group-8 records;
- 671,535 group-9 records;
- zero group-10 or missing-group records;
- 4,074 initially-disabled flags;
- 23,268 XESP enable-parent declarations; and
- 7,913 XOWN gameplay-owner declarations.

These counts are **Confirmed** for the explicit Skyrim.esm-plus-Update.esm
snapshot. Their equality does not generalize group placement or runtime
attachment rules to arbitrary modlists.

## Evidence

Pinned Mutagen layouts are `PlacedObject.xml:3-80`, `PlacedNpc.xml:3-40`,
`Placement.xml:3-7`, and `EnableParent.xml:3-11`. Pinned xEdit evidence is
`wbDefinitionsTES5.pas:3075-3082,3108-3204,9501-9880` for fields and allowed
bases, `wbImplementation.pas:8104-8112,8145-8152` for radian display
conversion, and `wbImplementation.pas:12491-12523` for the absent-XSCL default.
The implemented decoder/inventory is in `offline/src/PlacedReferenceRecords.cpp`
with project-authored coverage in `offline/tests/PackedInstanceTests.cpp`.
`offline_load_order_scan` emits the complete status and provenance counter set.
It shares one compact winner/resolver snapshot, reserves only the 713,023
placed winners rather than all 880,125 winners, and releases the wide resolved
winner vector before materializing references. The final stock two-master
diagnostic completed in 0.93 seconds at 725,080 KiB peak RSS on the documented
host, down from the earlier approximately 819 MiB wide diagnostic without
changing any status count. This remains intentionally too wide for the future
hot CLI scene index; it is a diagnostic representation, not that compact index.

## Next boundary

Raw per-definition WRLD `RNAM` decoding is now available. The next exact slice
is runtime evidence for merged large-reference and enable-parent attachment.
Collision bodies and NIF `bhk*` traversal come only after those ownership rules
are closed.
