# Experiment: land LOD for Oblivion that does not bury the grass

- Status: Open; measured from files, nothing built
- Priority: P1
- Closes when: our land meshes are in game, and no distant grass is lost under them

## Goal

Build Oblivion's distant land meshes from the real land heights, so that distant grass
stands on them. First only the shape; the textures that exist are kept. Textures,
objects and trees are later steps, and so are the other games.

## Why

A player saw smooth, blurry patches without grass among distant grass (modded list with
the Unofficial Oblivion Patch, Tamriel near -46 1, 12 cells, density 2).

**Confirmed** (computed from the files): height of the land mesh above our plants in
the 32 x 32 cells from -64 0, the mesh sampled every 128 units:

| Mesh | Triangles | Mesh above the ground | by over 32 | over 64 | over 128 |
|---|---:|---:|---:|---:|---:|
| base game | 23,326 | 55% of plants | 47% | 40% | 32% |
| Unofficial Oblivion Patch | 39,720 | 48% | 30% | 19% | 8% |

**Inference:** this is what hides the grass. To confirm in game: `tll` turns the distant
land off and on; grass should appear in the patches.

## How the game does it

**Confirmed** in `tes4decomp-public` 56de3ba, `TESTerrainLODManager.cpp` and
`TESTerrainLODQuad.cpp` (no licence: read for facts only):

- One mesh for each 32 x 32 cells (131,072 units):
  `Meshes\Landscape\LOD\<worldspace FormID, decimal>.<x>.<y>.32.NIF`; x and y are the
  south-west cell, printed with `%02i`. `ScanForLOD` looks for x and y from -1024 to 992.
- Textures: `Textures\LandscapeLOD\Generated\<same name>.dds` and `_FN.dds` (normals).
- `SelectMeshes` places the mesh at the quad's corner, height 0.
- `fLODLandVerticalBias:LOD` (default 0) goes into a z bias in `Main.cpp:3565`. Not
  tried: it may uncover grass, at the price of gaps.
- The game gives the shader the loaded area (`SetLoadedRange`). **Hypothesis:** the
  mesh is cut away there, so only cells outside it matter.

**Confirmed** from the files: NIF 20.0.0.5, user version 11, two blocks, `NiTriStrips`
and `NiTriStripsData`; the quad above has 11,837 vertices in the base game and 20,082 in
the patch. The base game's meshes are in `Oblivion - Meshes.bsa` (4 more in the
Shivering Isles BSA). The patch replaces 29 as loose files.

## Open

- **Unknown:** the base game's mesh has corner-relative vertices and a translation; the
  patch's has world coordinates and none. By the decompilation the game sets the
  translation to the corner, which would put the patch's mesh one offset too far. Which
  of the two is on screen, and why, comes first: it decides what we write.
- **Unknown:** the vertex and index limits of a mesh. Heights are 128 units apart, 1025 x
  1025 points in a quad, too many for 16-bit indices: the mesh has to be simplified.
- **Unknown:** what a mesh kept below the ground does to the horizon, coasts, and the
  border of the loaded area.
- **Unknown:** land without height data, and child worldspaces that use Tamriel's LOD.

## Plan

1. Confirm the cause with `tll`, and settle the mesh's coordinates.
2. Write a mesh from the compiler's own land (`core/src/gamebryo/World.cpp` reads every
   LAND): simplify by error, more finely where grass grows, never above the ground
   there. Same bytes on every platform and with any number of threads.
3. Measure it as above, for all quads. Then see it in game: horizon, coasts, borders,
   frame time.
4. Decide on textures, then objects.

## Other tools

- [slowLODGen](https://github.com/slowpard/slowLODGen) `cb5f850`: objects only; its
  README says land needs tes4ll. It merges the `_far.nif` meshes of a cell into one,
  for fewer draw calls, and writes `distantlod\*.lod`. No licence for its own code
  found: read for facts, copy nothing.
- tes4ll: makes land LOD; not looked at.
- [lodlite](https://github.com/YoucefNabil/lodlite): Skyrim AE only, GPL-3.0: learn from
  it; copying code would put ours under the GPL.
