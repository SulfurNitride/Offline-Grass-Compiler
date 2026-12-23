# Experiment: land LOD for Oblivion that does not bury the grass

- Status: Answered; shape and textures are built and seen in game
- Priority: P1
- Next: trees; [objects](E-oblivion-object-lod.md) are done

## Question

Oblivion's distant land is above the real ground in many places. Does a mesh made from
the real land heights bring back the distant grass it hides?

## Answer

Yes. `oblivion_grass_compiler --land-lod FOLDER` makes the meshes
(`core/src/gamebryo/LandLod.cpp`).

**Confirmed** (computed, OME list, density 2): plants under the distant land in all of
Tamriel, the mesh sampled every 128 units:

| Mesh | more than 32 units | more than 128 |
|---|---:|---:|
| ours | 0.00% | 0.00% |
| Unofficial Oblivion Patch | 27.1% | 6.9% |
| base game | 35.6% | 16.9% |

Ours is a median of 2 to 18 units below the ground, by quad, and at most 71 at the 95th
percentile. It has 65,535 triangles in a full quad; the patch's have about 40,000.

**Confirmed** in game (2026-12-22, 1920x1080, 12 cells, the patch's meshes and our first
ones, one run each; captures in `captures/private/oblivion/lod*`):

- Tamriel -46 1, looking north: the smooth patches without grass are there with the
  patch's meshes and gone with ours.
- No cracks near the corner where four quads meet (-33 0), at Anvil (-46 -8), in the
  middle of the map (0 0) or in the Shivering Isles (0 0). Horizons look the same.
- Frame times are the same: medians of 2.2 to 4.2 ms with the patch, 2.2 to 3.9 with ours.

## The hole at the edge of the loaded cells

A player saw through the world near Anvil, with the camera outside the loaded cells.

- **Confirmed** in the vertex shader `SLS2001.vso`: points strictly inside the loaded
  area sink by 2048 units, points on its border stay. In our first meshes 10,554 of
  42,261 triangles of quad -64 -32 crossed a cell border (the patch: 0; the base game:
  200 of 16,840), and were pulled down with them.
- Now every cell is triangulated for itself, shares the points on its border, and has
  a point in its middle, so that it sinks as a whole. A test checks it.
- **Confirmed** with the shader's rule on that quad, 300 places: 126 triangles outside the
  loaded cells were pulled down on average, now 0.
- **Confirmed** in game from two places outside the loaded cells (-46 -7 and -47 -7, the
  player at -46 -4, `captures/private/oblivion/hole4-*`): the hole is there with the first
  meshes and gone with the new ones. From inside the loaded cells it did not show.

**Confirmed** for the 68 files: every quad is covered exactly once, right side up, and
all 72 shared edges have the same points. The Windows build and 1 or 6 threads give the
same bytes (tried on the Shivering Isles).

## How ours is made

- Points are added where the mesh is worst, in a Delaunay triangulation of each cell. Land
  over grass counts four times land under it. On cell borders all errors count more, and
  most of all land over the ground, which would be a wall where the loaded cells end.
  Then the heights are fitted to the land.
- The points on a quad's edge depend on that edge only, so neighbours meet.
- Only meshes the game has already are replaced: others would have no texture.
- Cells without land are at -2048, as in the patch's sea.

## Textures

Colours, 2048 pixels along a quad (`core/src/gamebryo/LandTexture.cpp`): the mean colour of
each ground texture, mixed by the land's layers, times the vertex colours. Land without a
texture has `Landscape\Default.dds`. Then the grass the compiler placed there, by the mean
colour of its texture and its size. Normals, 1024 pixels: those of the land.

- **Confirmed** in the pixel shaders `SLS2001.pso` (distant) and `SLS2068.pso` (the fade of
  the loaded land into it): colour = texture x light x (0.5 + 0.5 x noise), the noise being
  `Textures\Effects\terrainnoise.dds`, 20 times along a quad. It darkens to 0.857 on
  average.
- The game's noise has hard black dots, which a player saw from near. We write our own in
  its place (`LandNoise`), 1024 pixels, soft, and divide our colours by its mean.
  **Confirmed** in game (`captures/private/oblivion/noise-*`): the dots are there with the
  game's own files and gone with ours.
- **Confirmed:** the first row of the texture is the south, the normals are in the world's
  axes. Ours correlate with the base game's at 0.60 to 0.85 in two quads, and at 0.09 or
  less when turned upside down.
- **Confirmed** in game (10 views, one run each, `captures/private/oblivion/tex*`): roads
  go on into the distance, hills beyond the grass have its colour, and white patches around
  ruins are gone. Frame times are the same (1.2 to 3.0 ms, was 1.3 to 3.1).
- An approximation: how much ground a plant hides is an estimate from its model's size,
  not measured. Mean colours have no pattern of their own; near it is the game's noise that
  gives the land its grain.
- The base game's colours are darker (mean 98 against our 121 in green, quad -64 -32): its
  textures have trees drawn on them. Ours have none, because trees stand there already.

## How the game does it

**Confirmed** in `tes4decomp-public` 56de3ba, `TESTerrainLODManager.cpp` and
`TESTerrainLODQuad.cpp` (no licence: read for facts only):

- One mesh for each 32 x 32 cells (131,072 units):
  `Meshes\Landscape\LOD\<worldspace FormID, decimal>.<x>.<y>.32.NIF`; x and y are the
  south-west cell, printed with `%02i`. `ScanForLOD` looks for x and y from -1024 to 992.
- Textures: `Textures\LandscapeLOD\Generated\<same name>.dds` and `_FN.dds` (normals).
- `fLODLandVerticalBias:LOD` (default 0) moves all distant land up or down
  (`Main.cpp:3565`). Computed: -128 would leave 9% of the plants near -46 1 under the
  patch's mesh, with the rest floating as much. Not needed, and not tried in game.
- The game gives the shader the loaded area (`SetLoadedRange`), which sinks the land there.

**Confirmed** in `Oblivion.exe` (0x004ED4D4 to 0x004ED515): the mesh is moved to the
quad's corner only if it is there when `BuildMesh` returns. **Inference:** it loads in the
background, so normally its own translation counts. The base game's meshes have points
from the corner and a translation; most of the patch's have world coordinates and none,
but its `60.-96.00` is like the base game's. Ours are too: right in either case.

**Confirmed** from the files: NIF 20.0.0.5, user version 11, `NiTriStrips` and
`NiTriStripsData`, no normals, one strip. The strip's triangles are counted in 16 bits,
with the empty ones that join its parts: 65,535 at most. Ours is a `NiTriShape`, which the
game takes too and which has no empty ones; tes4ll's best setting also writes those.

## Not done

- **Unknown:** the view from the ground: the one place tried was inside a tree.
- **Unknown:** lists with mods that change land.
- **Unknown:** quads the game has no mesh for: we make none.
- Mod Organizer's window has no switch for `--land-lod` yet.
- Cities. AnvilWorld is a worldspace of its own; in Tamriel stand simpler houses in its
  place. **Corrected:** the chapel stands there too, but had no distant mesh. **Confirmed** in game: seen from above, inside AnvilWorld the
  sea outside the harbour is missing, with the game's own files too.

## Other tools

- [tes4ll](https://github.com/Gruftikus/tes4ll) `98404f6`, GPL-3.0: makes land meshes,
  normal maps and colour maps for Oblivion. Learn from it; copying code would put ours
  under the GPL. Its manual (`REFERENCE_MANUAL-tes4ll.pdf`, I.c) explains the sinking.
  Its `ultimate` setting puts 18,000 points in a quad, and more on cell borders until
  they are within 80 units ("wall remover"). For textures: it shrinks each ground texture
  to 4 x 4 pixels, blends those by the land's layers, and makes 1024 to 4096 pixels
  for each quad.
- [slowLODGen](https://github.com/slowpard/slowLODGen) `cb5f850`, no licence for its own
  code found: copy nothing. Objects only; it says to use tes4ll for land. It
  merges the `_far.nif` meshes of a cell into one, up to 3 times the frame rate by its
  own tests, and leaves out what is under water. The `.lod` files name objects by
  their full FormID, so they break when the load order changes. Only its README and
  settings were read, not yet its code.
