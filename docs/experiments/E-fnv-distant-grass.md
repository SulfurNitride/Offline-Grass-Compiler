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

`fallout-nv/oracle/steps/distant.py`, density 6, 1280x720, 6 cells and none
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
- **Confirmed** (tour of all 15 maps with grass, 23 stops, captures `tour`,
  `tour2`, `tour3`): grass shows in every map visited. Adding whole cells took up
  to 18.8 ms in a frame in dense places; in slices of 1,024 plants at most 1.5 ms
  for the same 1,104,522 plants.
- **Confirmed:** jumping from Caesar's camp to the Strip in this list crashes in
  an actor's package (`VMS18ChaunceyPatrol`), at the same address with and without
  the plugin. Not ours; the tour goes on in a second run.
- **Confirmed:** 3 chunks were left to the game, after the stops in the
  Greenhouse and Lucky 38 maps. **Inference:** they lie in cells whose land has no
  heights, which the cache does not list.

- **Confirmed** (captures `dist-*`, 4K, density 6, uncapped, standing still, four
  views at the tower and the prison, one run each): median frame

  | Cells | Thinned (default) | Not thinned |
  |---|---|---|
  | game's own grass | 6.1 to 6.5 ms | |
  | 6 | 7.8 to 8.5 ms | |
  | 10 | 8.1 to 8.4 ms | 9.6 to 11.5 ms |
  | 15 | 8.3 to 8.7 ms | |
  | 20 | 8.4 to 8.9 ms | 13.6 to 15.2 ms |

  The columns for grass that is not thinned leave out the last view, whose
  time changed between runs. 20 cells thinned fill the valley beside the town,
  which is bare at 6; without thinning it looks much the same for nearly twice
  the frame time. The game had 734 MB committed in the largest case.

- **Confirmed** (captures `w6-*`, `w12-*`: one walk across eight cells at 4K and
  density 6, two runs each): median frame 7.6 ms with 6 cells and 7.7 with 12,
  slowest 1% 11.4 and 11.5. Frames more than 4 ms above their neighbours: 1 and 1
  against 2 and 3; the extra ones are grass updates at cell borders, 6 to 8 ms
  against 4. The slowest frame, 16 to 17 ms, comes with both and is not a grass
  update. 12 is the default.

## Open

- Walking with more than 12 cells was not measured.

- Walking through a dense area (captures `dense`, `dense-off`, 720p): the slowest
  frames are the game's own update of the near cells, 7.3 ms at a cell border
  against 3.1 without distant grass, and single frames of 20 against 10 ms outside
  grass updates. Not explained yet; for the performance work.
- **Unknown:** how far distant land lies from the real land, and so whether
  grass floats or sinks there. Nothing stood out in the pictures or to the
  user. Skyrim's distant grass has the same limit.
- **Unknown:** whether the hand-over is visible while walking. Only pictures
  before and after the walk were looked at.
- How much of the GPU use is near and how much is distant grass.
