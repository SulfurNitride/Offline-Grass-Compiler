# Experiment: can a New Vegas plugin supply the grass?

- Status: Answered for the two feasibility questions; follow-ups below
- Priority: P1

## Question

Can a plugin give Fallout: New Vegas its own grass positions, also on cells
that are not loaded? What does the game's own grass creation cost?

## Evidence before the test (fnv_decomp `091be58e3187654bc499bb8827dd26da43e92f06`)

Read for understanding; no code is copied. In `src/`:

- `fallout/ai/playercharacter.cpp:19027`: grass updates when the camera moved
  64 units or turned enough.
- `fallout_shared/testerrainlodmanager.cpp:328` (`UpdateGrass`): visits 5x5
  cells but creates grass only in the middle 3x3.
- `:501` (`UpdateGrassForCell`): works in chunks of 512 units and removes the
  chunks out of range or out of view.
- `:720` (`CreateGrass`): density, water height and slope decide. No object
  collision. Random numbers come from the game's shared generator.
- `bsshader/tallgrassshaderproperty.cpp` (`AddGrass`, 0x00B62DE0): takes a plain
  list of positions and brightness. The fractions of a position hold the ground
  normal.

## Test (2026-12-21, Viva New Vegas Extended, 5 grids, xNVSE 6.4.7, Proton)

`fnv/oracle` with `steps/walk.py` and `steps/far.txt`, at Goodsprings. Captures
in `captures/private/fnv/` (`walk`, `far`).

## Results

- **Confirmed:** the functions are at the decompiled addresses and are called
  directly (5, 1, 1 and 1 call sites), so hooking the calls works.
- **Confirmed:** in this list grass covers 5x5 cells, not 3x3. The running code
  has a jump over the 3x3 test at 0x0057D3B9 that the decompiled code lacks.
  **Inference:** a mod adds it; which one is unknown.
- **Confirmed:** the game never makes the same grass twice. Of 2,811 chunk and
  grass type pairs created more than once, none repeated. There is no layout to
  reproduce.
- **Confirmed:** cost of the game's own sparse grass (about 16,000 plants):

  | | updates | median update | longest update |
  |---|---:|---:|---:|
  | turning (360 degrees) | 12-13 | 2.5-3.0 ms | 5.2 ms |
  | walking 3 cells | 123 | 0.3 ms | 8.7 ms |

  Frames stayed at the 120 FPS limit (99th percentile 8.3 to 9.0 ms), so this
  list has no grass stutter to win back at Goodsprings. **Unknown:** a list with
  dense grass.
- **Confirmed:** positions of our own replace the game's grass: a square
  lattice, 333,056 plants in the first update, is on screen as such.
- **Confirmed:** grass is drawn on cells 3 to 6 away, beyond the loaded 5x5: a
  flat sheet of 589,824 plants was added in 148 ms and is on screen (`shot08`).
  GPU load went from about 30% to 70-80% at 1280x720 in the overlay's readings;
  the frame limit hides the cost in frame time.

## Consequences

- A cache can hand its positions to `AddGrass` and needs no loaded land.
- Distant grass must be thinned or replaced by something cheaper.

## What is left

- Heights from LAND records against distant land meshes: does grass float?
- Memory of a 32-bit game with a wide range.
- Frame time without a limit, and a list with dense grass.
- Loading in pieces: one large update takes 133 ms and must be spread out.
