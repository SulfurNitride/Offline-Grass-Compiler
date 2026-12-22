# Experiment: Oblivion's grass from a cache

- Status: Answered; follow-ups below
- Priority: P1

## Question

Does New Vegas's way work in Oblivion: a plugin that gives the game compiled grass,
also on cells that are not loaded?

## Test (2026-12-22, OME list, 31 plugins, xOBSE 22.9, Proton, 1280x720)

`scripts/run-in-game.py` with `distant.py Tamriel -8 5 3900 WeyeTheWawnetInn`: three
views, a walk of three cells, into an inn and out again. `Tamriel.obgrass` at
density 1 (the game's) and 4, 12 cells. Captures in `captures/private/oblivion/`.

## Results

- **Confirmed:** the grass functions are at the addresses of `tes4decomp-public`
  56de3ba, column `PC1.2.1`, with 5, 1, 1 and 2 call sites.
- **Confirmed:** all 24,509 chunks the game asked for came from the cache, none was
  left to the game. No crash in either run.
- **Confirmed:** distant grass is on screen (Gold Coast, cell -46 1, same view with
  and without it).
- Frame times in ms, one run each. The camera looks over forest, so an open
  view may cost more:

  | | density 1, median | 99% | density 4, median | 99% |
  |---|---:|---:|---:|---:|
  | standing, three views | 2.7 to 3.2 | 3.3 to 5.3 | 3.2 to 3.9 | 4.1 to 5.4 |
  | walking | 3.2 | 8.5 | 5.9 | 12.0 |

  Up to 229,000 plants were in the scene at density 1, 914,000 at density 4.
- **Confirmed:** drawing a grass group before it has properties crashes at
  0x007E6186. `UpdateGrass` ends by updating the grass node (0x00707370) and its
  properties (0x00707610); the plugin now does so after adding distant grass.
- **Confirmed:** `UpdateGrass` runs only when the camera moves, and xOBSE has no
  message for each frame, so the plugin wraps the one call of the game's frame
  (0x0040F270).
- **Confirmed:** `cow` leaves the main menu open and the game draws nothing. The
  runner starts in the first `cow`'s cell with `sStartingWorld` and
  `sStartingCellX/Y`.

## Open

- **Unknown:** the game hangs after a teleport to Tamriel -9 -13, also without the
  grass plugin, and to -13 -9 (tried only with it). The research plugin was there
  each time.
- **Unknown:** how it runs with heavily modded lists, on Windows, and beside other
  plugins that change grass, such as Oblivion Reloaded.
- **Unknown:** the best default density.
