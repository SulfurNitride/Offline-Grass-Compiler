# Experiment: an offline grass cache for New Vegas

- Status: Answered for one worldspace on one load order; follow-ups below
- Priority: P1

## Question

Can the grass of New Vegas be built offline by the game's rules, kept out of
objects, and shown by the game from a file?

## Evidence before the test (fnv_decomp `091be58e3187654bc499bb8827dd26da43e92f06`, `src/`)

- `fallout_shared/tesland_od_variant.cpp:4236` (`CalculateGrasParams`): in each
  512-unit chunk a grass has its full density at each of 3x3 vertices where its
  texture covers more than `fTexturePctThreshold`, else none. The limit of
  `iMaxGrassTypesPerTexure` lets one more type through than it says.
- `fallout_shared/testerrainlodmanager.cpp:720` (`CreateGrass`): placement.
- `fallout_shared/tesland_od_variant.cpp:3993` (`GetCoordData`): normal and
  light come from the nearest corner of the land triangle.

## Test (2026-12-21, Viva New Vegas Extended, 43 plugins, WastelandNV)

`fnv_capture_check` against the game run `walk`; then the game with
`GrassCacheFNV.dll` and four builds (captures `v-*`, `w-*`).

## Results

- **Confirmed:** all 4,954 recorded pairs of chunk and grass type get the same
  densities offline. Ground height is the same for 79,301 of 79,602 plants; for
  the other 301 the game had put the plant about 10,000 units too low.
  **Inference:** those had landed on a cell not loaded yet.
- Normals differ for 296 plants and light for 1,254 (1.6%). **Unknown** why
  about 950 of these light values differ.
- **Unknown:** the game reports no water for all recorded cells, although their
  records have the water flag and a world water height of -2,300. It changes
  nothing there: the land is about 8,000 units up.
- **Confirmed:** the plugin gave the game every chunk it asked for in the test
  views (up to 10,474); none was left to the game.
- **Confirmed** (same build with and without the object check, same views):
  grass no longer stands in a water trough and on broken road pieces near
  Goodsprings (`object-check-before-after.png`).
- Model scale: collision is stored in units of 6.999125. **Confirmed** by the
  size of drawn and collision geometry of 24 models.
- The whole worldspace: 16,386 cells, 145,165 objects, 1,033,729 plants, 94,974
  removed in objects, under 1 s, 13 MB; the same bytes with 1, 5 and 24 threads.
- Frame time at 6 times the game's density: median 2.1 ms against 2.0 ms with
  the game's grass, at 1280x720. Grass updates took 5.7 ms against 7.7 ms at
  the median (12 updates each, so only a rough comparison).

## Choices

- Object check: the rules of the Skyrim compiler's Improved mode, with
  collision layers 1, 2, 9, 13 and 17 (static, animated static, trees, terrain,
  ground). Not fences (3) and things that move (4, 10).
- Closed places (found by the user in the Highway Patrol office,
  `officebldg04.nif`): a building's collision is a shell without a floor, so
  grass in its middle touches nothing. The Improved mode's "solid above" rule
  caught only half of it, as the roof's two triangles are wound differently.
  `SealedIn` also leaves out a plant when one object is above it and in the way
  in 56 of 64 level and 56 of 64 rising directions within 2,048 units. Asking for
  all 64 left a dozen plants that see out through the doorway: the door is an
  object of its own. **Confirmed** in game (capture `office-in`, four directions,
  and by the user): bare inside, grass outside.
  Removed at density 6: 15,779 of 6,456,980 plants on the main map, in closed
  houses, shacks, rocks and cliffs. Counting all objects together instead of
  one would remove 1,824 of 2,135 plants of Higgs Village, a valley the player
  walks in. Four plants inside the playable greenhouse go, too.
- New Vegas grass records have empty bounds, so sizes come from the models.
- **Inference:** loose files win over archives and later plugins' archives over
  earlier ones.

## What is left

- Close-up views at high density at 3840x2160.
- 18,360 SpeedTree shrubs have no collision read.
- Other worldspaces, and those that use a parent's land.
- **Hypothesis:** the Skyrim compiler's Improved mode keeps such hidden grass
  too; not looked at.
