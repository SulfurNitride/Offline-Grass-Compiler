# Experiment: object LOD for New Vegas

- Status: Built and seen in game from eight views
- Priority: P1
- Closes when: compared with xLODGen from the same models, and flown past in game

## Question

Can we make New Vegas' distant objects as xLODGen does, and add what it leaves out?

## Answer so far

Yes. `fnv_grass_compiler --lod FOLDER` (`core/src/gamebryo/NestedObjectLod.cpp`) writes 295 files for the Mojave
and one atlas with normals. 1, 5 and 8 threads give the same bytes, and so do Windows and Linux (the Strip).

**Which objects** (xEdit `53bfa88`, `Core/wbLOD.pas` 2840-3010): STAT, SCOL, ACTI and MSTT with a `_lod.nif` beside
their model; not when disabled at the start, nor with an enable parent unless "visible when distant".
References with "high priority" go into the `.High` files as well. Not copied: xEdit's exception for the Megaton
toggle of Fallout 3.

**What we add:**

- A model for objects from 1,000 units that have none: 4,704 in the Mojave, mostly canyon rocks. It has few points and
  the mean colours of its textures, **an approximation**: seen up close it is plain. Not for stand-ins (`imposter`), effects, lights,
  wires and the monorail's engines, which are known **by name**: a mod's own could slip through.
- No faces under the land or water. We compare with the land of the plugins, not with the distant land.
- Textures that repeat are cut where a repeat begins, since an atlas cannot repeat.

## The files (Confirmed: decoded from the game's and xLODGen's)

- `Meshes\Landscape\LOD\<W>\Blocks\<W>.Level4[.High].X<x>.Y<y>.nif`, four by four cells, only this level.
- BSMultiBoundNode with BSSegmentedTriShapes, at the south-west corner of the tile, and a BSMultiBoundAABB.
  Each shape has 16 segments of triangles, one for each cell: number y + 4x. The game hides those of loaded cells.
  All our triangles lie in or beside the cell of their segment, as 99.9% of the game's do.
- All shapes name `<W>.Buildings.dds` and `_n.dds`. We write a file for each the game has, if need be an empty one:
  the game's own would show our atlas.
- The game reads the first shape only, 65,535 points. More need LOD Fixes (`ac3c3b6`, `main.cpp`): 6 files here.

## Compared

| The Mojave, normal files | Files | Triangles | Points |
|---|---:|---:|---:|
| the game | 289 | 1,701,884 | 2,281,946 |
| ours, from the game's models | 289 | 2,514,873 | 3,559,507 |

xLODGen's files here come from packs with more models; an equal comparison is still to do.

Colours at the vertices are used, as xLODGen does and the game's own files do not: shaded walls are darker than in the game's.

## Limits

- Pieces that see-through textures make up by more than half are left out of our models: mesh fences, wires.
- Two-sided shapes are written twice, once for each side.
- Trees: not yet. Fallout 3: not tried.
