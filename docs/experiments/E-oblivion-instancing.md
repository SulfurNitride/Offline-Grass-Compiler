# Experiment: Oblivion's grass drawn with instancing

- Status: Open. Works with the game's own shaders, on the branch `oblivion-instancing`, off by default
- Priority: P2

## Question

Fallout 4 keeps its plants on the graphics card. Oblivion sends each group of up to 228 again as shader constants
([why](../research/grass-drawing-cost.md)). Is distant grass cheaper if Oblivion does it the Fallout 4 way?

## How it works

`[Experimental] Instancing=1` in `GrassCacheOB.ini`; code in `oblivion/plugin/src/Instancing.h`.

- The plugin's plants go into one Direct3D buffer for each grass type and cell, with the numbers `AddGrass` (0x007C4F50) makes.
- The game keeps one sample plant of each type, far below the land. When it draws that plant, all of its state is set. The plugin repeats
  the draw with its buffers, cell by cell, near ones first, leaving out cells that are out of view.
- Instancing needs shader model 3. The compiled shader that is in use is changed to model 3, with the plant read from the buffer in place of
  `c20[a0]` (`ShaderModel3.h`). So no shader of our own, and light, fog, fade and wind stay the game's.
- The hill check is off with it.

## Results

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

## Travel

The game drops the grass of single cells too, and with them samples: a stale pointer, or a type that stays invisible. The plugin holds
a reference on each sample and makes dropped ones again. **Confirmed:** three runs of 16 jumps between far places, five of them by way of an
interior and one to the Shivering Isles, finished without a crash; 26 samples were dropped and made again in each. The last views match a normal run.

## Oblivion Reloaded Combined 3.1.5F

**Confirmed** at 1280x720, one run each: grass is drawn with its shaders both ways, and the pictures match. Median 2.98 / 2.71 / 2.56 ms the released way,
2.83 / 2.54 / 2.49 instanced. A first run hung before its first frame; cause **unknown**, not repeated.

## Not covered

- Windows without DXVK; other graphics cards; full screen and Alt+Tab.
- Plants that the game itself makes, where there is no cache, are drawn the old way.


## What will close it

A decision by the user whether it goes into a release, after a test on Windows and on a slower processor.
