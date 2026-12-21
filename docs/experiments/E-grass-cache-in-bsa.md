# Experiment: grass caches packed in a BSA

- Status: Answered (one open check)
- Priority: P2

## Question

Does NGIO load `.cgid` caches from a BSA loaded by an empty ESL plugin,
including the cells it loads beyond the loaded grid (`Extend-grass-distance`)?

## Evidence before the test (NGIO-NG `cae68b63291b221dc79d36dc2751da35735c3ed6`)

- **Inference** (`GidFileCache.h`): NGIO renames the game's `.gid` path to
  `.cgid` and the game's own loader opens it, so archives should work.
- **Inference**, refuted below (`src/DistantGrass.cpp:18-38`): `checkHasFile`
  tests `std::filesystem::exists("Data/Grass/...")`, which suggested
  distant cells would get no grass from an archive.
- `src/Config.cpp:95/178`, `src/Main.cpp:33`: `Load-from-BSA` only
  suppresses the main-menu message, shown when `data/grass` is missing or
  empty.

## Test (2026-12-21, user, Frostbound)

Frostbound Match NGIO cache (7,371 files) packed with bsa-ba2-tool 0.0.4
into `Offline Grass Cache BSA Test.bsa` with an empty ESL
`Offline Grass Cache BSA Test.esp`; loose cache mod disabled; NGIO
`Extend-grass-distance = true`, `Overwrite-grass-distance = 40000`,
`Load-from-BSA = false`.

**Confirmed:** grass visible from Riverwood almost to Whiterun; the
missing-cache message showed at the main menu.

## Second test (2026-12-21, plugin's packed output)

**Confirmed:** a `.txt` note in `Grass/` does not stop the message. NGIO
installed is 2.3.1, whose check is its loose `.cgid` index (see the
research log). The plugin now also leaves an empty marker
`OfflineGrassCompilerPackedx0000y0000.cgid`.

## Open

- **Hypothesis:** the marker stops the main-menu message (NGIO 2.3.1,
  `Load-from-BSA = false`). Check in game.
- **Inference:** with `Only-load-from-cache = false`, NGIO 2.3 ignores
  packed caches and builds grass in game. Not tested; the plugin advises
  against packing in that case.
- **Unknown:** loading speed versus loose files; not measured.
