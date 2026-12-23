# How Fallout 4 places grass

- Status: **Confirmed** for `Fallout4.exe` 1.11.240 by disassembly and by replaying two recordings
  of 75 cells: from the plugins alone we get the input of all 82,826 calls bit for bit and in
  order, and with the game's draws all 323,334 plants byte for byte.
- Our copy: `fallout4/compiler/src/Cell.cpp` (input) and `Placement.cpp` (plants). The recorder: `fallout4/oracle`.
- Addresses are RVAs.

## The same as Skyrim

The game makes the grass of a cell in `0x33A690`: four quadrants, 64 patches of 256 units in each,
the default texture's grass types and then those of the layers, each type through `0x33C900`. Grid,
density of 3 x 3 points, height, normal, colour, water and slope rules, packing into 16 half words
and the origin of 12 x 12 cells are those of
[Skyrim](grass-function-1.6.1170.md); our Skyrim code computes them without a change.

## What the land gives

- **Twelve blend layers**, not six (`0x4B9700`, `0x4B3960`). `Fallout4.esm` uses up to number 8. A
  number above 11 counts as 11, also for its opacity (`0x4B7C1B`).
- A layer without a texture has the default one (`0x31EDA88`). **Unknown:** whether that one can have
  grass; we give it none.
- **A cell has water only when some of its land is below the water** (all 75 cells). Else the
  level passed is the lowest float. A cell without its own level has the worldspace's.
- No grass in a quadrant the cell hides (`XCLC` flags), nor in a worldspace with the flag "no
  landscape" (`0x4CB980`). **Hypothesis:** nor with "no grass"; not seen in a recording.

## The random numbers differ

- **Where a plant stands, its light, turn and size** come from a table of 512 floats (`0x165B590`,
  table at `0x339EC10`). The game fills it from the fixed seed 1, so it is the same in every run.
  Each type on each patch starts at entry `cell x * cell y`. A plant that passes the density test
  takes two entries, and three more when ground, water and slope accept it.
- **Whether a plant appears** is a draw from 0 to 32,766 below `density * 32768` (`0x33CC0A`). The
  generator behind it is seeded once, with the clock (`_time64`, `0xC302A5`), and
  shared with hundreds of other callers.

So the layout is different in every run: of 41,144 patches with the same input in two runs, 511
had the same draws. An appearing plant also moves the table for the plants after it. **There is no vanilla
layout to match.** What can be exact is everything but the draws, and it is.

## A replay needs the terrain of the load order

With `Fallout4.esm` alone 1,253 of 161,484 plants differed. All of them were on land that
`ppf.esm` (Previsibines Repair Pack) changes; with it, none.

## Limits seen

- `iMinGrassSize` 20, `fTexturePctThreshold` 0.005, `iMaxGrassTypesPerTexure` 2 are the
  defaults in the program. The ini counts: the recorded profile has 4 types per texture. As in
  Skyrim, one type more than the number is made.
- A model's most plants in one group is, as in Skyrim, the lower of `65535 / (3 * triangles)` and
  `65535 / vertices`, rounded down (shape `+0x18C`; triangles `+0x160`, vertices `+0x164`).
