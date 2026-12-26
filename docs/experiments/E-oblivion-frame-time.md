# Experiment: what limits Oblivion's frame rate

- Status: Open. Limits found for eleven places; the half-second hitches have no cause yet
- Priority: P1

## Method

- `scripts/benchmark-oblivion.py survey`: eleven places, four directions. `split`: one view, with one part of the game off at a time.
- `scripts/oblivion-profile.py`: names what the main thread did, from some 500 samples a second (`core/include/ogc/gamebryo/Sampler.h`) and
  the names of `tes4decomp-public` 56de3ba. Each sample counts once, in the first group on its stack.
- OME list, 3840x2160, HDR, noon, nobody fighting, grass 12 cells at density 2, no ORC. Ryzen 7 9800X3D, Radeon RX 9070 series, Proton with
  DXVK. One run each.

## Results

- **Confirmed:** the slowest of 44 views runs at 219 frames a second (Blackwood, east), the fastest at 620.
- **Confirmed:** in most views the main thread is the limit (95 % busy or more), the graphics card in the grassy open ones.

| Off | Blackwood, 4.22 ms | Shivering Isles, 3.0 ms | Gold Coast, 3.8 ms |
|---|---:|---:|---:|
| limit | main thread | main thread | graphics card |
| grass | -0.65 | -0.2 | **-2.2** |
| water | -0.13 | **-1.15** | none |
| distant land | -0.3 | -0.25 | -0.3 |
| trees | -0.15 | -0.25 | +0.5 |
| actors' AI, scripts | -0.15 at most | none | none |

`ToggleShadowVolumes` changed nothing; it does not turn off the actors' shadow maps, which take 5.5 % of the thread in Blackwood.

Main thread, Blackwood: about 70 % sends draws (15 % of it all is grass, 12 % people and animals, 10 % shadows and lamps), 8 % finds what is in
view, 7 % is people and AI.

- **Confirmed:** in the Gold Coast grass costs pixels, most of them of plants near the eye ([measured](E-oblivion-instancing.md)).
- **Inference:** the Shivering Isles' water costs so much because the scene is drawn again for its reflection. Not looked at.
- **Confirmed:** every half second or so 3 to 5 frames take 4 to 5 ms longer, in most views. It is not the test runner: polling the game every 1.7 s
  in place of 0.5 s changed nothing. **Unknown:** the cause. Also seen with grass off.

- **Confirmed:** in Blackwood 0.78 ms of 4.2 go to sending people's faces again and again ([fix](E-oblivion-faces.md)).

### With Oblivion Reloaded Combined 3.1.5F

Same settings, instanced grass, `FPSCap=0`, eight views in the Gold Coast and Blackwood. The graphics card is busy 100 % of the time in all of them;
the main thread 31 to 64 %. Mean frame 7.6 ms (two runs). One run with each part off:

| Off | saves, ms | range |
|---|---:|---|
| `Shadows` | 2.3 | 0.8 to 3.5 |
| `Terrain` | 1.2 | 0.2 to 2.0 |
| `AmbientOcclusion` | 1.0 | 0.8 to 1.2 |
| `SMAA` and `DistantBlur` | 0.7 | 0.4 to 1.1 |
| `Grass` (its shader) | none (0.3 slower) | |

- **Confirmed:** with ORC the limit is the graphics card, and shadows are the largest part measured.
- Shadow maps of 1500 and 2048 in place of 3000 and 4096 save 0.7 ms (one run, with some slow frames). **Inference:** most of the shadows' cost
  is not in the size of the maps.
- The parts may overlap: the terrain shader also draws shadows. Do not add them up.
- `SkipAllEffects=1` changed nothing. **Unknown** why; it is no measure of all effects.

## Not covered

Fights and crowds, cities other than Anvil, interiors, the graphics card's time for each kind of drawing, travel.

## What will close it

The cause of the hitches, the same tables for a crowded city and a fight, and times on the graphics card for each kind of drawing.
