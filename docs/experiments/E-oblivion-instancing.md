# Experiment: Oblivion's grass drawn with instancing

- Status: Open. On by default since Oblivion 1.0.1, by the user's decision. Not tried in the game on Windows
- Priority: P2

## Question

Fallout 4 keeps its plants on the graphics card. Oblivion sends each group of up to 228 again as shader constants
([why](../research/grass-drawing-cost.md)). Is distant grass cheaper if Oblivion does it the Fallout 4 way?

**1.0.1 blinks:** all instanced grass is missing for one frame in about 30 while the player walks. Fixed on 2026-12-24
([cause](E-fnv-instancing.md#blinking)), released in 1.0.2.

## How it works

`[Performance] Instancing=1` in `GrassCacheOB.ini`; code in
`core/include/ogc/gamebryo/Instancing.h`, shared with [New Vegas](E-fnv-instancing.md).

- The plugin's plants go into one Direct3D buffer for each grass type and cell, with the numbers `AddGrass` (0x007C4F50) makes.
- The game keeps one sample plant of each type, far below the land. When it draws that plant, all of its state is set. The plugin repeats
  the draw with its buffers, cell by cell, near ones first, leaving out cells that are out of view.
- Instancing needs shader model 3. The compiled shader that is in use is changed to model 3, with the plant read from the buffer in place of
  `c20[a0]` (`ShaderModel3.h`). So no shader of our own, and light, fog, fade and wind stay the game's.
- The hill check works on its cells too; cells with more than 256 plants of a type are split into 4 x 4 parts.
- `FitCards=1`: a plant's cards are cut to where its texture shows something (`Trim.h`), read from the game's model and texture when first drawn.
- `SimpleFarPlants=1`: from the second ring of cells on, about half of a plant's parts, 1.4 times as wide.
- A shader or layout it does not understand, or a buffer it cannot make, gives the grass back to the game.
- Its buffers are managed, which survive a lost device. A Direct3D 9Ex device refuses those, so there they are in the default pool.
  **Unknown:** no such device was at hand.

## Results, first version: no hill check, the game's models

Ryzen 7 9800X3D, Radeon RX 9070 series, Proton with DXVK, OME list, HDR, density 2, cell -46 1. Median frame in ms, three views. One
run each; three normal runs at 1280x720 gave 2.16 to 2.42 for the first view.

| | 1280x720 | main thread | 3840x2160 | main thread |
|---|---:|---:|---:|---:|
| 1 cell | 1.51 / 1.45 / 1.49 | 1.45 | 1.92 / 1.64 / 1.50 | |
| 12 cells, as released | 2.42 / 2.25 / 2.15 | 2.25 | 3.69 / 3.23 / 2.97 | 2.29 |
| 12 cells, no hill check | 2.16 / 2.15 / 2.16 | 2.13 | 3.73 / 3.35 / 3.09 | |
| 12 cells, instanced | 1.76 / 1.74 / 1.79 | 1.72 | 3.70 / 3.34 / 3.06 | 1.75 |

- **Confirmed:** there are two limits. At 1280x720 the game's main thread fills the frame, and instancing takes off about 60 % of what
  distant grass adds. At 3840x2160 the graphics card is 100 % busy, and instancing gains nothing.
- **Confirmed:** the picture is the same: instanced and normal differ by 0.9, 0.2 and 0.3 % on average, two normal runs by 1.2, 0.4 and 0.5 %.
- **Confirmed:** blocks of 4 x 4 cells are worse: 4.24 ms in place of 3.70 at 3840x2160. More plants out of view are drawn.
- **Inference:** a slower processor gains more, also at higher resolutions. Not tested.

## What grass costs the graphics card

3840x2160, Gold Coast (cell -46 1), east, D3D9 timestamps around the plugin's draws and switches that are gone again. 2.9 ms in all.

- **Confirmed:** the player's own cell costs 1.7 ms with 5 % of the plants, and next to nothing (0.03 ms) when its plants have no width: it is
  pixels. The plants within 1,000 units, 1 % of all, are 1.0 ms of it.
- **Confirmed:** cells three and more away cost 0.44 ms, of which 0.32 are corners. So thinning them more, beyond today's 4 / ring², cannot gain much.
- **Confirmed:** no gain: plants sorted from near to far (0 to 0.2 ms, four directions), blending off. A pass for depth first adds 1.8 ms.
- **Confirmed:** 14 to 47 % of a grass texture is not empty. Cards cut to one box: -0.5 ms. Cut to 4 or more strips: worse, up to 5.1 ms with 32,
  as small triangles cost more than the pixels they save.
- **Confirmed:** half of the cards from the second ring on: -0.3 ms.

## Results, this version

3840x2160, OME, 12 cells, four places, four directions. Median frame in ms; the release twice, this version once.

| | released | this version |
|---|---:|---:|
| Gold Coast, 0 / 90 / 180 / 270 | 3.81 / 3.82 / 3.21 / 2.32 | 3.27 / 3.06 / 2.53 / 1.87 |
| Great Forest | 3.16 / 2.69 / 2.60 / 2.77 | 3.08 / 2.53 / 2.39 / 2.82 |
| West Weald | 2.23 / 2.25 / 3.02 / 2.59 | 2.13 / 2.12 / 2.87 / 2.40 |
| Blackwood | 3.05 / 4.23 / 2.50 / 1.43 | 2.87 / 3.99 / 2.46 / 1.50 |

- **Confirmed:** 14 to 21 % shorter frames in the Gold Coast. Elsewhere 2 to 7 % in most views, which is little more than two runs differ (up to
  7 %), and two views are not faster.
- **Confirmed:** without the hill check, instancing is slower than the release where hills hide much: Blackwood, west, 2.26 ms against 1.44. The
  release hid 39 to 71 % of the plants in these runs.
- The picture: no difference seen in two views at full size. Wind changes two normal pictures as much (9.9 of 255 on average) as this does
  (10.0 with cut cards, 10.1 with fewer too), so numbers do not settle it.
- One travel run (16 jumps) finished without a crash.

## Without thinning

`ThinWithDistance=0`, the default since 1.0.1; 3840x2160, density 2, 12 cells: 1.8 million plants. One run each, median frame in ms.

| | the game draws | instanced |
|---|---:|---:|
| Gold Coast, 0 / 90 / 180 / 270 | 5.47 / 5.02 / 3.27 / 2.67 | 3.72 / 3.50 / 2.49 / 2.24 |
| Great Forest, 0 / 90 / 180 / 270 | 8.53 / 7.74 / 2.91 / 4.55 | 3.52 / 2.61 / 2.54 / 3.28 |

- **Confirmed:** here instancing matters: the slowest view goes from 117 to 269 frames a second. In the Great Forest the main thread was the limit
  (98 %), sending the plants.

## Travel

The game drops the grass of single cells too, and with them samples: a stale pointer, or a type that stays invisible. The plugin holds
a reference on each sample and makes dropped ones again. **Confirmed:** three runs of 16 jumps between far places, five of them by way of an
interior and one to the Shivering Isles, finished without a crash; 26 samples were dropped and made again in each. The last views match a normal run.

Without thinning (1.0.1's defaults), one run of 16 jumps each: grass only, with ORC, and with our distant land, objects and trees. None crashed,
and the last views look right. Up to 2.5 GB of the game's 4 GB of addresses were in use with ORC.

## Oblivion Reloaded Combined 3.1.5F

Its default settings, except `FPSCap=0`: as delivered it caps the game at 60 frames a second. 3840x2160, eight views in two places, mean of two
runs each.

| Mean frame in ms | release | new |
|---|---:|---:|
| Gold Coast | 8.26 | 7.55 |
| Blackwood | 7.91 | 7.67 |

- **Confirmed:** the cards were not cut at first, because the grass textures are in D3DPOOL_DEFAULT with ORC and cannot be locked (0x8876086C).
  The graphics card now copies such a texture into a picture that can be read. 71 to 98 % of the area of the cards logged is kept.
- Gold Coast is 9 % shorter. Blackwood's 3 % is hardly more than two runs differ there (up to 6 %).
- One view compared in pictures: no difference seen.
- One early run at 1280x720 hung before its first frame; cause **unknown**, not seen again.
- What limits the frame with ORC: [frame time](E-oblivion-frame-time.md).
- In an earlier version far grass was missing by mistake; that run showed that far grass costs 2 to 2.6 ms with ORC.

## Not covered

- Windows without DXVK; other graphics cards; full screen and Alt+Tab.
- Plants that the game itself makes, where there is no cache, are drawn the old way.


## What will close it

Reports from Windows and from slower computers.
