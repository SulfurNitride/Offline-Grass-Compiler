# Oblivion's grass and models

Game version 1.2.0.416. "Source" is `surdno/tes4decomp-public` at
`56de3ba927dd75906d71ccd655642c3d5af9066f`; it has no licence, so nothing is
copied from it. The installed program matches its address column `PC1.2.1`.

## Functions

**Confirmed** by function starts and call sites in the program.

| Function | Address |
|---|---|
| CreateGrass | 0x4EA8A0 |
| UpdateGrassForCell | 0x4EB3F0 |
| UpdateGrass | 0x4EBDA0 |
| CalculateGrasParams | 0x4C0640 |
| InitGrass | 0x4EA750 |

## Placement

`src/TESShared/TESTerrainLODManager.cpp:1204`, `TESLand.cpp:1184`, `:2622` and
`:3308`, `TES.cpp:2694`. The rules are New Vegas's except for the following. They
are read in the source, and **Confirmed** in the program only where it says so.

| | Oblivion | New Vegas |
|---|---|---|
| Texture layers over the base | 8; a higher number counts as the last | 6; higher ones are left out |
| `fTexturePctThreshold` | 0.3 (default from the source, **not** checked in the program) | 0 |
| `iMinGrassSize` lowers the number of tries | the density is raised to match (program, 0x4EA9CB) | it thins the grass |
| Normal | of the land square's first corner, or its second for the upper triangle of an odd square | of the nearest vertex |
| Fit to slope | with vertex lighting the triangle's normal; without, halfway to the vertex's | the engine does the same; our compiler does not yet (below) |
| Water | the cell's height or 0, only where land is lower | also the worldspace's |
| Worldspace with a parent | has the parent's land | its own |
| Land edges | grass starts at the square's corner (program: 256 is taken off again) | the same |

- **Open, New Vegas:** its engine has the same fit-to-slope branch (fnv_decomp
  091be58, `testerrainlodmanager.cpp`, CreateGrass), but our compiler always takes
  the vertex normal. That affects lighting, and which plants the slope limit
  rejects. How much, and whether New Vegas's grasses set the flag, is not measured.
- The raised densities are written back, so they grow each time the game makes a
  square again. The compiler does it once.
- Random numbers come from `rand()`, seeded from the clock. There is no vanilla
  layout to match.
- The game makes grass only in the 3x3 cells around the camera. It fades to
  nothing at `fGrassEndDistance`, at most `uGridsToLoad` cells.

For a worldspace with a parent, the compiler takes the cells it has itself and two
around them. **Inference:** those are the cells the game can load there with
`uGridsToLoad=5`.

## Models

10.0.1.0 to 20.0.0.5. Files do not store block sizes, so each block is measured;
the reader accepts a file only if the last block ends where the file does.

- **Confirmed:** 9,595 of 9,612 models in the archives. The rest: 6 markers in
  older formats, 3 models of 10.0.1.2, and 8 distant-land meshes, which are not
  placed.
- Most grass models are 10.0.1.2. In 10.0.1.x, Havok blocks have no zero before
  them, unlike all others (found from the bytes; `nif.xml` does not say it).
- Collision uses New Vegas's block types with older layouts. One Havok unit is
  6.99904 game units (`ArrowProjectile.cpp:1108`).
- **Confirmed:** collision and visible mesh have the same box within 5% for 506 of
  521 rocks and 2,027 of 2,416 dungeon parts. Buildings agree less (1,527 of
  2,098), because parts of them have no collision.

## Not read

- SpeedTree (`.spt`): 124,837 of 577,508 objects in Tamriel. Grass grows there.
- Collision in 10.0.1.x models (3 of those read), `bhkMultiSphereShape` (1),
  `bhkSPCollisionObject` (58, triggers).
- **Unknown:** `rockwestwealdburnt09.nif`, whose root is turned, has a box off by
  half its size. The game may turn collision differently there.
