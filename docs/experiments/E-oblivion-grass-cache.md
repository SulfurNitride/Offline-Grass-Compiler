# Experiment: Oblivion's grass from a cache

- Status: Answered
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
- Open country (Gold Coast, cell -46 1), 2560x1440, density 4, standing still,
  one run each, median frame in ms:

  | Cells | low view, east | high view, east | high view, south |
  |---|---:|---:|---:|
  | 1 (no distant grass) | 1.7 | 1.5 | 1.5 |
  | 12 | 4.2 | 3.2 | 3.2 |
  | 20 | 4.3 | 3.2 | 3.2 |

  From 12 to 20 cells only 54,000 plants are added, thinned as they are, and little
  is seen of them. No floating grass was seen in these pictures.
- **Confirmed:** drawing a grass group before it has properties crashes at
  0x007E6186. `UpdateGrass` ends by updating the grass node (0x00707370) and its
  properties (0x00707610); the plugin now does so after adding distant grass.
- **Confirmed:** `UpdateGrass` runs only when the camera moves, and xOBSE has no
  message for each frame, so the plugin wraps the one call of the game's frame
  (0x0040F270).
- **Confirmed:** `cow` leaves the main menu open and the game draws nothing. The
  runner starts in the first `cow`'s cell with `sStartingWorld` and
  `sStartingCellX/Y`.

## The game's own grass update

Seen by a player: turning a free camera removes the grass behind it.

- **Confirmed** (code): `UpdateGrassForCell` (0x004EB3F0; New Vegas 0x0057D4F0)
  removes chunks more than 512 units away that are outside twice the update angle,
  and asks for them again later. This applied to every near cell that the plugin did
  not hold whole.
- **Confirmed** (code): it returns at once when a byte is not 0: 0x00B360A4, New
  Vegas 0x011CA534. Nothing else in either game's code refers to that byte.
  `UpdateGrass` still makes the scene node and sets the fading.
- The plugin sets the byte during `UpdateGrass` where there is a cache, but for one
  pass in each cell entered, which only looks for grass the cache lacks.
- **Confirmed** (OME, density 4, 12 cells, a player's session of 92 s): the grass
  behind the camera stays when turning. The game made and asked for none; the plugin
  filled 930 cells, at most 5.5 ms in a frame.
- **Unknown:** New Vegas with this change; in Oblivion, going in and out of a building
  and changing worldspace. To close: do these in game.

## Default density

Density 2 with 12 cells is the recommended setting: the player found 4 very dense
beside New Vegas at 4. Density 2 has not been run in game yet.

## Open

- **Unknown:** the game hangs after a teleport to Tamriel -9 -13, also without the
  grass plugin, and to -13 -9 (tried only with it). The research plugin was there
  each time.
- **Unknown:** how it runs with heavily modded lists, on Windows, and beside other
  plugins that change grass, such as Oblivion Reloaded.
- The game's distant land is above much of the distant grass; ours is not:
  [E-oblivion-land-lod](E-oblivion-land-lod.md).

## Grass through the rim of an object (2026-12-23)

Seen in a picture of an Ayleid ruin (`artowerfloor01.nif` at -49760 -16416, Tamriel).

- **Confirmed** (decompilation, `AddGrass`, 0x007C4F50): each plant is scaled by 1 plus or
  minus up to the type's height range (0.35 to 0.4 here). The check used the model's own size:
  78 units under a rim at 91, where the plant can have 109.
- **Inference:** with the flag "uniform scaling" the width grows as well (named so in the
  record; seen in the picture, not read in the shader).
- Plants of Tamriel at density 2, with the largest size and a share of the width:

  | Share | Left within 370 units of the centre | Fewer plants in all |
  |---|---:|---:|
  | release 1.0.0 (own size, 0.25) | 17 | |
  | 0.25 | 9 | 0.7% |
  | **0.5** | 0 | 2.8% |
  | 0.75 | 0 | 5.7%, bare strips along rocks and walks |

- **Known limit:** the collision of this floor ends some 20 units inside the stone that is
  seen, so a few leaves of a wide plant still show at one place.
