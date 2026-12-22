# Experiment: distant grass in New Vegas

- Status: Works at one place on one load order; open points below
- Priority: P1

## Question

Can the plugin show cached grass on cells that are not loaded, and hand over
to the game's own grass when the player gets there?

## Evidence before the test (fnv_decomp `091be58e3187654bc499bb8827dd26da43e92f06`, `src/`)

- `fallout_shared/testerrainlodmanager.cpp:328` (`UpdateGrass`): visits only
  the 5x5 cells around the camera, sets the fade from two settings each time,
  and drops all grass indoors.
- `staging/blk_00b60000_o2.cpp:7719` (`RemoveFromCell`): takes a cell's grass
  away by its coordinates, whoever added it.
- `bsshader/tallgrassshaderproperty.cpp:229` (`GetOrCreateGrassGroup`): copies
  the grass parameters, so ours need no land record.

## Method

The plugin adds cells nearest first, within a time limit a frame, and removes a
cell right before the update in which the game fills it. Beyond the first ring
outside the game's square, plants are thinned with the square of the distance.
The fade settings are changed only during the game's update call.

`fnv/oracle/steps/distant.py`, density 6, 1280x720, 6 cells and none
(captures `d6`, `d0`).

## Results (2026-12-21, Viva New Vegas Extended, WastelandNV)

- **Confirmed:** grass shows on far slopes that are bare without it. The game
  walked three cells, went into a building and out again without a crash, and
  all distant grass was there again afterwards.
- **Confirmed:** 144 cells with 132,309 plants took 16 ms in all. No frame
  spent more than 1.7 ms on it; the limit is 1 ms and a started cell is
  finished.
- **Confirmed:** median frame 2.71 to 2.97 ms east, 2.75 to 2.96 ms north, 2.30
  to 2.47 ms south (one run each).
- **Confirmed** (user, in game at 3840x2160, around Goodsprings, density 6 and
  6 cells): placement looks good, nothing floating or out of place. The game
  held its limit of about 120 FPS for most of the session (median 8.3 ms).
- User's reading of a GPU monitor: about 20% lower use with the mod off. Not
  measured by us; it covers the dense near grass and the distant grass together.

## Open

- **Unknown:** how far distant land lies from the real land, and so whether
  grass floats or sinks there. Nothing stood out in the pictures or to the
  user. Skyrim's distant grass has the same limit.
- **Unknown:** whether the hand-over is visible while walking. Only pictures
  before and after the walk were looked at.
- Uncapped frame cost at 4K, in dense areas, and with more than 6 cells;
  how much of the GPU use is near and how much is distant grass.
- Other worldspaces.
