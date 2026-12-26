# Experiment: New Vegas' grass drawn with instancing

- Status: Open. On by default since 2026-12-24, by the user's decision after playing with it. Not tried in the game on Windows
- Priority: P2

## Question

Oblivion's far grass costs much less when the plugin draws it with instancing ([how](E-oblivion-instancing.md#how-it-works)). Is it the
same in New Vegas?

## How it works

As in Oblivion, with the same code: `core/include/ogc/gamebryo/Instancing.h`, `ShaderModel3.h`, `Trim.h`. What differs is in
`fallout-nv/plugin/src/Engine.h`:

- **Confirmed** (the running program): `AddGrass` (0x00B62DE0) makes the same numbers as Oblivion's. The plants are copied to the shader
  in 0x00BAAF40, called only at 0x00BACBA8. Constants: c9 to c12 the view, plants from c20.
- **Confirmed:** objects have a second bound, a box. Without widening it too, the game left out the samples and no plant was drawn.
- **Confirmed:** the models are triangle strips. Some of Oblivion's are too: 1.0.1 read those as lists and drew them garbled (`bwfern03`:
  94 triangles in place of 48). Fixed for both.

## Results (2026-12-24)

Ryzen 9800X3D, RX 9070 series, uncapped, hidden screen, nine views, cache of density 4, 12 cells, one run each. Milliseconds, median frame.

| Far grass | 4K, mean | 4K, heaviest view | 1280x720, mean | 1280x720, heaviest |
|---|---:|---:|---:|---:|
| none | 7.79 | 7.60 | 2.35 | |
| thinned, drawn by the game (as now) | 8.17 | 8.82 | 2.71 | |
| thinned, instanced | 7.87 | 7.75 | | |
| all, drawn by the game | 9.13 | 13.5 | 3.43 | 7.16 |
| all, instanced | 8.35 | 9.96 | 2.75 to 2.78 | 3.33 |

- **Confirmed:** it saves the processor's work. At 4K the graphics card is the limit here, so less is left of it than in Oblivion.
- **Confirmed:** pictures with and without differ as much as two runs of the same kind (0.2 to 0.9 %; one windy view 2.8 to 3.4 %).
- **Confirmed:** `SimpleFarPlants` matters (heaviest view 12.0 to 9.9 ms). `FitCards` gives nothing here and is off.
- One view of flat land is about 0.25 ms slower instanced. **Unknown** why.
- **Confirmed** (`LogLongFrames`): the first version stopped the game for up to 407 ms: 334 ms to fill all buffers in the first frame that
  drew them, 61 ms to read textures. Now a buffer is filled as its plants are added. Longest frame of a flight over a forest: 39 ms, with
  and without instancing.

### With the default settings

After the fix below, 4K, two runs each, frames a second from the mean frame. Running: about 11 s near Goodsprings, with a turn.

| Far grass | running | nine views, mean | heaviest view |
|---|---:|---:|---:|
| thinned, drawn by the game (default before) | 137 | 121 | 116 |
| **all, instanced (default now)** | 142 | 118 | 102 |
| all, drawn by the game | 134 | 108 | 75 |

### Multisampling

`SmoothCells=2` (2026-12-25): grass more than two cells away is drawn with `D3DRS_MULTISAMPLEANTIALIAS` off. 3840x2160, density 4, uncapped,
one run each, milliseconds, median frame; `99` is all grass with multisampling, as before.

| View | 8x, 99 | 8x, 2 | 4x, 99 | 4x, 2 | 2x, 99 | 2x, 2 |
|---|---:|---:|---:|---:|---:|---:|
| Black Mountain to the Strip | 10.19 | 8.94 | | | | |
| hill, 120 degrees | 10.52 | 10.23 | 5.67 | 5.56 | 3.82 | 3.74 |
| hill, 240 degrees | 7.51 | 7.11 | 3.90 | 3.72 | 2.67 | 2.55 |
| plain, 200 degrees | 11.06 | 10.97 | 6.56 | 6.55 | 4.53 | 4.52 |

- **Confirmed:** at Black Mountain grass costs 2.7 ms at 8x, 1.6 with the setting, and 0.2 without grass beyond two cells.
- **Confirmed:** no difference seen in still pictures, and the user saw no shimmer in play (2x, DXVK).
- **Confirmed:** plants with a quarter of their parts beyond five cells saved 0 to 0.3 ms more. Left out.
- **Unknown:** whether drivers on Windows follow the state. If not, nothing changes. Not set in Oblivion.

### Thinning without steps

2026-12-26. Before, `ThinWithDistance` left out plants by the cell, 4 / ring² of them, which changed at once for a whole cell. With instancing all
plants are now in the buffers, in a fixed random order within each part. A draw takes the first (10,240 / distance)² of them, 1 / sqrt(share) times
as wide, 2 at most. From the fourth ring on a cell has 2 x 2 parts in place of 4 x 4, as each thinned part is a draw of its own.

Tale of Two Wastelands, 3840x2160, 4x multisampling, median ms, one run each:

| | hill | hill, 330 | low | north | wood | woods | fast flight, median and 99 % |
|---|---:|---:|---:|---:|---:|---:|---:|
| all plants | 6.75 | 6.11 | 7.82 | 5.93 | 6.26 | 9.08 | 7.1, 10.8 |
| thinned | 6.33 | 5.86 | 6.77 | 5.65 | 5.66 | 6.72 | 6.3, 8.7 |

- **Confirmed:** four views of the Mojave change by 0.1 ms at most.
- **Confirmed:** in still pictures of both games, also twice as large, all, thinned and the old way are hard to tell apart. In `woods` the far ground is
  2 % brighter thinned.
- Draws a frame: up to 900 with all plants, 2,600 thinned (5,000 before the larger parts). **Unknown:** what that costs a slow processor.
- **Unknown:** how it looks in motion to a player.
- Oblivion, Gold Coast, 1920x1080, one run each, not the same weather: 3.3 to 3.4 ms with all plants, 3.5 to 3.7 thinned. No gain there; off by default.
- Once or twice in 40 s of fast flight, one buffer takes 5 to 18 ms to lock, thinned or not. **Refuted:** that a lock waits for the drawing of
  the same buffer, or for a new one (buffers used again changed nothing). **Hypothesis:** another thread holds the device.

## Blinking

The user saw grass vanish and come back while moving (2026-12-24). The tests above looked at still pictures and frame times only.

- **Confirmed:** when the player has moved some way, the game's `UpdateGrass` gives all grass its real bounds again. The samples lie far below
  the world and were then left out, and with them all plants of the plugin, for that frame. The plugin now widens their bounds again right
  after `UpdateGrass`.

| Moving frames without any grass | before | after |
|---|---:|---:|
| New Vegas, moved in small steps | 27 of 240 | 0 of 240 |
| New Vegas, the player runs | 56 of 1,511 | 0 of 1,491 |
| Oblivion, moved in small steps | 26 of 240 | 0 of 240 |

## What will close it

A release with it, without reports of missing grass, and a run on Windows.
