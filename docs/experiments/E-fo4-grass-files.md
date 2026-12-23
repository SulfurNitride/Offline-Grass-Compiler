# Experiment: does Fallout 4 load grass we built?

- Status: **Closed: yes**, loose and in a BA2 (2026-12-23).
- Game: `Fallout4.exe` 1.11.240 (Steam). Addresses are RVAs in that file, whose
  `.text` is not encrypted.

## Question

Can the unmodified game show grass from our files, without a game plugin?

## Code evidence

**Confirmed** by disassembly:

- `bAllowLoadGrass`, `bAllowCreateGrass` and `bGenerateGrassDataFiles` are all
  read by the shipped game. Defaults are 0, 1 and 0.
- For each cell (function at `0x33A6F9`, decision at `0x33A776`):
  1. With `bAllowLoadGrass` on, it tries grass data attached to the cell
     (`0x33B330`), then the file `Grass\<world>x<X>y<Y>.gid` (`0x33BBA0`; name
     format `%sx%04dy%04d`).
  2. If neither gave grass and `bAllowCreateGrass` is on, it makes the grass
     itself. So a missing file falls back to normal grass, cell by cell.
- The file reader takes the same fields in the same order as Skyrim's
  [CGID](../research/cgid-format.md): type count; path length, path, float, form
  ID, three flag bytes, patch count; then per patch a 36-byte header and
  `count * stride * 2` bytes of instances (`0x17D7330`, `0x17D85C0`).
- **The game's own writer is broken:** `0x17D7C30` writes the 36-byte header and
  returns without the instances, which the reader then expects. Skyrim SE has
  the same fault, repaired by NGIO. `bGenerateGrassDataFiles` therefore cannot
  give us reference files. Do not tell users to turn it on.
- The data attached to a cell is extra data type `0xB2` (`0x4DA500`,
  `0x28FDD0`). The cell reader has a branch for a CELL field `XCGD` (`0x276595`)
  that uses the same type (`0x276644`). No CELL in the base game, its DLC and
  Creation Club plugins, or The Midnight Ride has that field.
- The fade end is `fGrassStartFadeDistance + fGrassFadeRange`, capped at
  `uGridsToLoad * 4096` (`0x33A37D..0x33A3A5`), so 20,480 units by default.

**Inference:** a plugin can carry a cell's grass in `XCGD`, in the same layout.
It would have to override the CELL record, which also holds the precombined
data, so it would conflict with the Previsibines Repair Pack and similar mods.
Files do not. Prefer files.

## Result

**Confirmed** in game, 2026-12-23, with `bAllowLoadGrass=1` and one file,
`Commonwealthx-020y0021.gid`: a square lattice of 400 plants over the road in Sanctuary.

- The game drew the lattice, and hid it with the console's `tg`.
- It made the grass of the other 24 loaded cells itself, and none for this one.
- An instance is Skyrim's 32 bytes. The three flag bytes are fits to slope, then the parameter bytes
  `+0x21` and `+0x20`. The triangle count in the patch header is 0, as in the game's own patches.
- The game reads the file as it is: plants 64 units lower were hidden in the road.

With all files of `fo4_grass_compiler`, the same day:

- At seven places the game made no grass itself (0 calls of `0x33C900`; without our files, over
  70,000), from loose files and from a BA2 in `SResourceArchiveList2`.
- **A file without types keeps a cell empty** (cell -5,0). So the compiler writes one where all
  grass would stand in objects.
- Grass that came through a mound of rubble, a railway and a road is gone; that beside them is there.
