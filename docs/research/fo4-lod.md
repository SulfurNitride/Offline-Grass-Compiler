# Fallout 4: the distant view

- Source: `Fallout4.esm` 1.11.240 and its archives; a ready-made pack of xLODGen's files for a mod list, as a comparison.
- The generator and how it compares: [E-fo4-object-lod](../experiments/E-fo4-object-lod.md).

## Where the files are

**Confirmed**, from the archives:

- Objects: `Meshes\Terrain\<W>\Objects\<W>.<level>.<x>.<y>.bto`. Land: `Meshes\Terrain\<W>\<W>.<level>.<x>.<y>.btr` and
  `Textures\Terrain\<W>\<W>.<level>.<x>.<y>.dds` with `_msn.dds`. The level is the side of a tile in cells: 4, 8, 16 or 32;
  x and y are its south-west cell. The Commonwealth has 344, 97, 20 and 4 files of objects.
- `lodsettings\<W>.lod`: the south-west cell (two 16-bit numbers), the side in cells, the smallest and the largest level.
- Distances come from the INI, `[TerrainManager]`: level 4 to 60,000 units, 8 to 90,000, 16 to 110,000 and 32 beyond, times 1.5, at the "Ultra" setting.
- Trees are among the objects. There are no pictures of trees as in Skyrim.
- **Loose files are enough, without an `.esp`:** the game showed ours in place of those in its archives, with
  `bInvalidateOlderFiles=1` (2026-12-27).

## A tile of objects (`.bto`)

**Confirmed:** all 465 files of the game and 451 of the pack decode with no byte left. The numbers are little-endian.

- NIF 20.2.0.7, user version 12, stream 130. Root: NiNode `obj`. For each shape a BSMultiBoundNode (culling mode 1), a BSSubIndexTriShape
  and a BSMultiBoundAABB in units of the world.
- A shape is named `obj`, or `obj-at` with an NiAlphaProperty (flags `0x12EC`, limit 128). Flags 14. Its scale is the level,
  its place the tile's south-west corner.
- Points: 20 bytes, layout `0x1b00000430205`: place as three half floats, bitangent x, texture place as two half floats, normal
  and bitangent y, tangent and bitangent z as bytes. The bitangent is the way in which u grows, the tangent that of v.
- Half floats have steps of 2 above 2048, which at level 4 are 8 units. Our shapes stand in the middle of the tile, which
  halves the steps. The game shows them right.
- Segments of triangles: at level 4 16, one a cell, number `4x + y` from the tile's corner, of (first index, triangles, `0xFFFFFFFF`, 0). At
  other levels one. The game hides those of loaded cells.
- BSLightingShaderProperty with flags `0x80400001` and `0x5`, `0x15` when seen from both sides. No material file. Its texture set has ten
  paths: 0 colours, 1 normals, 7 shine. The game gives a worldspace one atlas, but **each shape can name its own**. Those
  with other names are streamed and can stay blurred: [One atlas](../experiments/E-fo4-object-lod.md#one-atlas). The four numbers after the texture set are a
  light of its own, red, green, blue and strength: 0 0 0 1 in the game's files, but it works.
- `NiIntegerExtraData` named `ToggleRefID` on a shape: it is there while that reference is enabled.

## Land (`.btr`)

**Confirmed:** root BSMultiBoundNode `chunk`; a BSTriShape `Land`, its scale the level, with points of 12 bytes (layout `0x300000000203`: place and
texture place) and no normals: those are in `_msn.dds`. Shader flags `0x80401000` and `0x3`. `WATER` is a node with squares of a
BSEffectShaderProperty: a BSSubIndexTriShape with a part for each of the 16 cells at level 4 (**Confirmed** in 400 tiles: x * 4 + y), a BSTriShape at others, with places only
(layout `0x100000000002`). It may have several shapes. A second `WATER` node made the water of the first white: **confirmed** in game. A point's place in the texture is x / 4096 and 1 - y / 4096: north is at the top. The block ends after the
triangles: four more bytes, which Skyrim's have, crash the game. The root names the box around it all. In `_msn.dds` red is east, green is up and
blue is north. The game's textures have 512 pixels a side at all levels. At level 4 a tile has some 2,080 triangles in the game and 29,256 in the pack.

Land textures repeat 12 times along a cell, 341 1/3 units. **Inference:** measured in the pack's tiles, not in the game. An LTEX names a
TXST, whose textures are those of its material (`MNAM`, 31 of 105) or its own (`TX00`).

## Which objects

**Confirmed** (xEdit `53bfa88039ee6fba1a026a213d8a2d8a5d7d6375`, `Core/wbLOD.pas` 3297-3819; and the records):

- A STAT with the flag "has distant LOD" (`0x8000`) names in `MNAM` four models of 260 characters each, for the levels 4, 8, 16 and 32.
- Merged objects (SCOL) have none: each part counts (`ONAM`, and `DATA` with place, turn and scale).
- Materials are exchanged by an MSWP that the reference (`XMSP`) or the base object (`MODS`) names. `*` stands for any part of a name. `CNAM` and
  `MODC` choose the row of a palette.
- An enable parent with the flag "LOD respects enable state" (`0x100`) toggles the shape.
- A reference linked with the keyword `MultirefLOD` is part of a group, for which the object it links to has the model. That model is a
  rough one of the whole building, for level 8 and beyond. At level 4 the parts have their own.

Enabled objects of the Commonwealth, by their largest side:

| Size in units | Objects | With a distant model |
|---|---|---|
| 256 to 512 | 228,796 | 26% |
| 512 to 1024 | 102,900 | 35% |
| 1024 to 2048 | 44,519 | 62% |
| over 2048 | 7,002 | 67% |

Of those over 1024 units, by editor name (roughly): 14% of the trees have none, 62% of the rocks and cliffs, 92% of the road pieces.

## Materials (BGSM, version 2)

**Confirmed:** 9,482 files decode with no byte left. Layout in `fallout4/compiler/src/Material.cpp`. 365 use a palette of colours.

**Inference** (from how other tools draw it; not compared pixel by pixel with the game): with a palette, the green of the texture says how
far along the palette, and the setting, times the red of the point, which row. Trees use the colours of points for wind.
