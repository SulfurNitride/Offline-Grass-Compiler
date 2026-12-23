# Experiment: land LOD for Oblivion that does not bury the grass

- Status: Answered; the shape is built and seen in game
- Priority: P1
- Next: textures, then objects and trees (see "Not done")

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
| ours | 0.02% | 0.00% |
| Unofficial Oblivion Patch | 27.1% | 6.9% |
| base game | 35.6% | 16.9% |

Ours is a median of 3 to 23 units below the ground, by quad, and at most 86 at the 95th
percentile. It has about 42,000 triangles in a full quad; the patch's have about 40,000.

**Confirmed** in game (2026-12-22, 1920x1080, 12 cells, the patch's meshes and ours, one
run each; captures in `captures/private/oblivion/lod*`):

- Tamriel -46 1, looking north: the smooth patches without grass are there with the
  patch's meshes and gone with ours.
- No cracks near the corner where four quads meet (-33 0), at Anvil (-46 -8), in the
  middle of the map (0 0) or in the Shivering Isles (0 0). Horizons look the same.
- Frame times are the same: medians of 2.2 to 4.2 ms with the patch, 2.2 to 3.9 with ours.

**Confirmed** for the 68 files: every quad is covered exactly once, right side up, and
all 72 shared edges have the same points. The Windows build and 1 or 6 threads give the
same bytes (tried on the Shivering Isles).

## How ours is made

- Points are added where the mesh is worst, in a Delaunay triangulation. Land over grass
  counts four times land under it. Then the heights are fitted to the land.
- The points on a quad's edge depend on that edge only, so neighbours meet.
- Only meshes the game has already are replaced: others would have no texture.
- Cells without land are at -2048, as in the patch's sea.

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
- The game gives the shader the loaded area (`SetLoadedRange`). **Hypothesis:** the
  mesh is cut away there.

**Confirmed** in `Oblivion.exe` (0x004ED4D4 to 0x004ED515): the mesh is moved to the
quad's corner only if it is there when `BuildMesh` returns. **Inference:** it loads in the
background, so normally its own translation counts. The base game's meshes have points
from the corner and a translation; most of the patch's have world coordinates and none,
but its `60.-96.00` is like the base game's. Ours are too: right in either case.

**Confirmed** from the files: NIF 20.0.0.5, user version 11, `NiTriStrips` and
`NiTriStripsData`, no normals, one strip. The strip's triangles are counted in 16 bits,
with the empty ones that join its parts: 65,535 at most.

## Not done

- **Unknown:** the view from the ground: the one place tried was inside a tree.
- **Unknown:** lists with mods that change land. The textures still show the old land.
- **Unknown:** meshes for quads the game has none for; they need textures first.
- Textures, objects (`_far.nif`, `distantlod\*.lod`) and trees. For objects, read
  [slowLODGen](https://github.com/slowpard/slowLODGen) `cb5f850` for facts: it merges the
  meshes of a cell for fewer draw calls. No licence for its own code found: copy nothing.
