# Experiment: LAND with grass textures but no height data

- Status: Complete for exterior LAND with DATA bit 0x1 clear and no
  VHGT/VNML/VCLR
- Priority: P1

## Question

Some LAND records carry texture layers but no `VHGT`, `VNML` or `VCLR`
(`DATA = 0x1C`: bit `0x1`, "has vertex normals/height map", is clear). When a
texture on such a record has grass, what surface does the engine place it on?
F-061 settled this for four Soul Cairn records, whose worldspace default
height is 0. A large test list has 1,390 such records with grass, in
worldspaces whose default heights include 1024, -1024, -2048, 100, -4940.2 and
-27000.

## Code evidence (Skyrim 1.6.1170, decrypted `.text`)

- ID `18788` (`0x2ACF00`), the LAND loaded-data initializer, runs before
  DATA/VHGT are parsed (F-061). At `0x1402ACF99` it loads `-2048.0f`
  (`.rdata 0x1417A7958`). If the LAND's CELL exists, is exterior (CELL
  `+0x40` bit `0x1` clear) and has a worldspace (`+0x128`), it calls ID
  `20483` instead (`0x1402ACFBC`). It then writes that height to all four
  289-entry height planes, `[0,0,127]` to every normal and white to every
  colour.
- ID `20483` (`0x3077A0`): while the worldspace has a parent (`+0x158`) and
  its parent-use flags (`+0xA2`) have bit `0x1` (`kUseLandData`) set, move to
  the parent; then return `+0x210`, the DNAM default land height.

**Inference from code:** a LAND with no height subrecords keeps that flat
surface at the worldspace's default land height.

## Engine test

A test plugin (`OGCMissingHeightTest.esp`, master Skyrim.esm only) overrode
`LTEX 057DCF` with Skyrim.esm's own fields plus `GNAM 048749` (RockGrass01).
That texture is the only texture on all seven of `BluePalaceWingWorld`'s
height-less LAND records; the worldspace's default land height is 1024. NGIO
resumed with every other Frostbound worldspace marked done, without
GrassOracle. The compiler ran on the same load order plus the plugin.

**Confirmed:** all seven height-less cells are byte-identical to the engine
(117, 122, 124, 224, 165, 22 and 135 instances). Across the worldspace, 47 of
48 cells match (14 identical, 33 aux-only); the one difference is a cell with
its own height data.

NGIO also wrote cells in five other worldspaces before the run was stopped;
some were cut off mid-write. They were not part of this test.

## Implementation

`ApplyMissingHeightLandInitialization` applies the initializer when DATA bit
`0x1` is clear and VHGT, VNML and VCLR are all absent: VHGT offset
`default / 8` with zero deltas (exact, since the rebuilt height is
`(offset + deltas) * 8`), up normals and white colours. The default comes from
the ID 20483 parent walk. A missing DNAM or an unresolved parent is reported
as `unresolved_default_cells` and the cell still fails if it needs heights.
The compiler reports a `missing-height-land-worldspace` event per worldspace
and a `missing-height-land` total. The pinned Soul Cairn path is unchanged.

## Not covered

- Default height when the worldspace has no DNAM (left unresolved).
- LAND with only some of VHGT/VNML/VCLR, or with DATA bit `0x1` set but no
  VHGT (still rejected).
