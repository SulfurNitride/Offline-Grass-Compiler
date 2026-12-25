# Experiment: land LOD for New Vegas

- Status: Built, measured and seen in game, from a height and on a fast flight over the ground
- Priority: P1
- Closes when: seen with distant grass, and at walking speed

## Question

Can the method of [Oblivion's distant land](E-oblivion-land-lod.md) make New Vegas' too, and how
does it compare with xLODGen, which people use now?

## Answer so far

Yes. `fnv_grass_compiler --lod FOLDER` makes the meshes, colours and normals
(`core/src/gamebryo/NestedLandLod.cpp`): 1,360 tiles of WastelandNV in 11 s here, 25 maps in under a minute.
The Windows build gives the same bytes (Freeside and Boulder City), and so do 1 and 4 threads (Freeside).

**Confirmed** (computed): height of the mesh minus the land of `FalloutNV.esm`, every 128 units. xLODGen is
the terrain that the Viva New Vegas list offers ready-made, its settings unknown. The same tiles for all
three, but few: 4 of level 4, 4 of level 8, 2 of level 16, 1 of level 32.

| 95% of the land is within | Level 4 | Level 8 | Level 16 | Level 32 |
|---|---:|---:|---:|---:|
| the game | 51 units | 163 | 373 | 658 |
| xLODGen | 28 | 78 | 202 | 464 |
| ours | 8 | 19 | 42 | 88 |
| more than 32 too high: xLODGen | 1.1% | 19.7% | 32.8% | 42.4% |
| more than 32 too high: ours | 0.0% | 0.0% | 3.8% | 11.6% |
| triangles: xLODGen | 2,971 | 3,513 | 3,589 | 3,623 |
| triangles: ours | 15,418 | 24,576 | 32,768 | 49,152 |

On 24 random tiles each of level 4 and 8 ours is the same as here. The price is size: 371 MB of meshes for
WastelandNV, xLODGen's 69.

**Confirmed:** no triangle of the sampled tiles crosses the border of a cell (xLODGen: none at level 4, 25% to 76%
of them at the others), and all 2,176 cell edges on tile borders between -32 and 32 have the same points in every
tile, also where levels meet (1,152). In the game's files 2,160 of them differ.

**Confirmed** for colours, five tiles: the mean differs from the game's by at most 2 of 255. Correlation with
the game's 0.92 to 0.98 (xLODGen 0.90 to 0.97), normals 0.91 to 0.98 (0.89 to 0.97).

**Confirmed** in game (2026-12-23, `Viva New Vegas` without its LOD mods but with LOD Fixes, 1280x720, one run
of each set, nine views from a height at four places):

- No holes, cracks or wrong colours seen. At this size it looks much like xLODGen's.
- Median frame time 0.58 to 1.94 ms, within 0.08 ms of the game's own land and 0.05 ms of xLODGen's in every view.
  The slowest 1% of frames varies too much from run to run to compare.
- Committed memory 32 to 43 MB more than with the game's land, 26 to 36 MB more than with xLODGen's.

### How much detail

**Confirmed** (2026-12-23): the table above is with `--lod-detail high`. The same tiles, and two flights each at 4K
from Novac by Helios to New Vegas, without distant objects:

| | high | medium (default) | low | xLODGen |
|---|---:|---:|---:|---:|
| meshes of the Mojave | 371 MB | 219 MB | 118 MB | 72 MB |
| 95% of the land is within: level 4 | 8 units | 14 | 26 | 28 |
| level 8 | 19 | 34 | 59 | 78 |
| level 16 | 41 | 72 | 130 | 202 |
| level 32 | 87 | 156 | 283 | 464 |
| more than 32 too high, level 8 | 0.0% | 1.8% | 7.5% | 19.7% |
| mean frame, ms | 3.16, 3.16 | 3.05, 3.03 | 2.96, 2.98 | 2.94, 2.94 |

- Tiles meet at all 2,176 cell edges checked, with medium and low too. Eight pictures with medium: no cracks seen.
- At xLODGen's size, an eighth of the triangles (64 MB), xLODGen's is closer: 28 against 46 units at level 4, 464
  against 542 at level 32. **Inference:** our points on every cell border, which keep tiles together, cost that much.

### Is the highest quality worth it?

**Confirmed** (2026-12-23, 3840x2160, Radeon RX 9070 XT, the "Extended" profile with distant grass, objects and trees): the flight from Novac to
New Vegas, twice each. Highest is `--lod-detail high --lod-textures 2048`, which gives levels 4 and 8 2048 pixels and the others 1024.

| | default | highest |
|---|---:|---:|
| mean frame, ms | 7.42, 7.42 | 7.52, 7.56 |
| jumps over 4 ms | 86, 76 | 77, 96 |
| longest frame, ms | 17.6, 18.5 | 22.0, 26.2 |
| memory at three labels, MB | 632-679 | 644-692 |

It is cheap, but in two views, over rocks and over open ground by Helios One, no difference was seen; neighbouring pixels differ by 1-2% more in
the far rows. Rocks, grass and haze cover most of the distant land. The default stays.

### Across the Mojave

**Confirmed** (2026-12-23, 3840x2160, Radeon RX 9070 XT): 67 cells in 77 s, 250 units above the ground, from Goodsprings by
Primm, Novac and Helios to New Vegas. Two runs of each set:

| | the game | xLODGen | ours |
|---|---:|---:|---:|
| mean frame, ms | 2.96, 2.96 | 2.98, 3.00 | 3.17, 3.17 |
| slowest 1% of frames from, ms | 5.27, 5.48 | 5.40, 5.83 | 5.63, 5.71 |
| frames 4 ms over the median around them | 205, 217 | 207, 219 | 197, 204 |
| most memory at the five labels, MB | 492, 496 | 508, 502 | 516, 504 |

- Ours costs 0.2 ms a frame here, and no more jumps. **Inference:** the triangles; fewer would be cheaper.
- 19 pictures on the way with ours: no cracks or holes seen.
- In one the ground at the camera has the distant texture. It is the same with the game's and xLODGen's land after
  that flight, also 11 s later, and with none of them after `cow` to the place. So it is not from our files.
  **Unknown:** why the game does not change it.
- One more run, with the game's own land, crashed (C0000417, `WastelandShrub01.spt` on the stack). It did not
  happen again. **Unknown:** why.

## How the game does it

**Confirmed** in `fnv_decomp` 3cbfabe, `src/fallout_shared/distant terrain system/` and `src/bgsterrainnode.cpp`:

- A tree of tiles, 32 cells wide at most, each split into four while the player is near
  (`bgsterrainnode.cpp:140-151`, `fSplitDistanceMult`).
- `Meshes\Landscape\LOD\<world>\<world>.Level<n>.X<x>.Y<y>.NIF` (`bgsterrainchunk.cpp:221`), textures
  `Diffuse\<world>.n.Level...dds` and `Normals\` of the same name (313, 479). Where the tiles of a map begin is
  in `LODSettings\<world>.dlodsettings`; we look which files there are.

**Confirmed** from the files:

- NIF 20.2.0.7: a `BSMultiBoundNode` at the tile's corner, the land as a `NiTriShape` without normals, a
  height for every point in `NiAdditionalGeometryData`, then the water.
- Those heights are for a change of level, but equal the points' own in all files read, xLODGen's too: nothing moves.
- The first row of a texture is the south, the first column the **east** (Oblivion: the west). Normals are in the
  world's axes.
- Level 4 has 129 x 129 land points: all of them would fit in one mesh, with 32,768 triangles.

**Confirmed** from the code of the running game: a ground texture repeats every 256 units, two land points, from
the corner of the cell. The coordinates are the point's number divided by 4 / `fLandTextureTilingMult` (0x533A14 to 0x533CC9; 4.0
at 0x101DB80, default 2.0 at 0x10162C0).

## How ours is made

- As Oblivion's: each cell triangulated for itself, points added where the mesh is worst, land over grass counts more.
- The points on an edge depend on that edge only, not on the level. So tiles of different levels meet without a
  crack, and need no skirts.
- **The game's own file is kept, and only the land in it replaced.** The water, the shader and the names of the
  textures stay. So a mod that changes water needs its own distant water, as before.
- Cells without land have the map's default height (WRLD, first value of DNAM), as in the game's files:
  **confirmed** for four maps, 99% of the points and more. An early build had -2048, a pit around Freeside.
- Colours: the ground's textures as the cell mixes them, with their pattern (since 2026-12-23), and the grass
  that stands there. 1024 pixels a tile by default: 16 for each repeat at level 4. `--lod-textures` takes 512 or 2048 too.
  Means stay within 1 of the game's on the five tiles. **Unknown:** in game, and what it costs there.
- Normals are the land's own: 256 pixels at level 4 are two for each land point, so more would add nothing.
- Land under the water of its cell is 128 units deeper, against flicker.

## xEdit and xLODGen

Read on 2026-12-23:

- [TES5Edit](https://github.com/TES5Edit/TES5Edit) `53bfa88`, MPL-2.0. `Core/wbLOD.pas` picks the references and
  builds texture atlases; it has nothing for land. For Oblivion (2085) it only lists objects that have a
  `_far.nif`: less than we do. For Fallout (2402) it takes STAT, SCOL, ACTI and MSTT whose model has a `_lod.nif`, or none.
- [LODGen](https://github.com/sheson/LODGen) `80f0f5b`, called by both: merges objects, and makes land meshes. No
  licence found: read for facts, nothing copied.
- xLODGen's own code, with the textures of the land, was not found.

**For Oblivion's land and object list we found nothing there to take over.** For New Vegas' objects, worth taking as facts:

- Which are left out: disabled at the start; with an enable parent, unless "visible when distant" (2860-2875).
- Objects flagged high priority (0x10000) also go into a second file, `Level4.High...` (2989).
- Objects of one tile are one `BSSegmentedTriShape`, one segment for each cell, so that the game can hide loaded cells.
- The game takes only the first shape of a file, at most 65,535 points. The plugin
  [LOD Fixes](https://github.com/WallSoGB/Fallout-LOD-Fixes) (`ac3c3b6`, LGPL-2.1) lifts that; Viva New Vegas has it.
- The gap is in models, as in Fallout 4: without `_lod.nif` an object is not there. LOD mods are mostly such
  models. Our Oblivion generator makes them itself.

## As bright as the ground near the player

- **Confirmed** (`shaderpackage019.sdp`, disassembled): the shaders of distant land, `SLS2003.pso`, `SLS2006.pso` and `SLS2082.pso`,
  multiply its colour by 0.55 + 0.8 times the red of `textures\effects\NoiseMap.dds`. The ground near the player has no such factor.
  Its mean is 1.079 with the game's file and 0.982 with that of the mod "Special Series - LOD Noise Texture".
- **Confirmed** (`SLS2080.vso`, c4 and c5): the game also lays the distant texture over the **loaded** ground, from 6,963 units on and
  fully from 9,626. So a difference is seen close by, and more loaded cells (`uGridsToLoad`) do not show the real ground.
- We now divide by the mean of the file in the load order. Without one that can be read we take the game's, and say so.
- **Confirmed** in game, five places at noon. The same views were taken with distant textures and without them (a private copy of the
  shader), and the ground's mean colour compared where only the texture differs. 1.00 is the same brightness:

  | | Goodsprings | Primm | Novac | dry lake | north | furthest off |
  |---|---:|---:|---:|---:|---:|---:|
  | Viva New Vegas, before | 0.96 | 1.01 | 1.04 | 1.07 | 1.01 | 7% |
  | Viva New Vegas, now | 0.99 | 0.96 | 1.01 | 1.00 | 0.99 | 5% |
  | Extended, its own LOD packs | 0.98 | 0.95 | 0.97 | 0.96 | 0.90 | 10% |
  | Extended, now | 0.99 | 0.95 | 1.00 | 1.00 | 1.00 | 5% |

  "Before" is a build of 2026-12-24. **Unknown:** other hours and weathers; both kinds of ground get the same light, so little should change.

## Not done

- **Unknown:** how the change of level looks in motion (only still pictures were compared), distant grass on it, and how it is on a slow graphics card.
- **Unknown:** Fallout 3 and Tale of Two Wastelands.
- Objects and trees.
