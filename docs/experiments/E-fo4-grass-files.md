# Experiment: does Fallout 4 load grass we built?

- Status: Open. The code is read; nothing has been run in game.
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

**Unknown:** the packing inside an instance (Skyrim uses 32 bytes); whether
files load from a BA2; whether the game draws loaded grass correctly.

## Test

1. Record the grass the game makes for a few cells from memory, with a small
   F4SE plugin. This replaces the files the writer cannot make.
2. Write one `.gid` from the recording, with one patch moved to a visible place.
3. Temporary Mod Organizer profile, `bAllowLoadGrass=1`: is the moved patch
   there? Do cells without a file still have grass?
4. Repeat with the file in a BA2.

Closes when step 3 is answered. If it fails, an F4SE plugin has to load the
files, as `GrassCacheFNV.dll` does for New Vegas.
