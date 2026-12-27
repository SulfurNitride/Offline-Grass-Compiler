# Experiment: the distant view of Fallout 4

- Status: The game shows our files. Being tuned
- Priority: P1
- Closes when: it matches or beats the ready-made packs in all test views, for no more frame time, and has been played with

## Question

Can we make Fallout 4's distant objects, trees and land ourselves, as good as the packs players download, without any mod's models for afar and without an `.esp`?

## Answer so far

The game shows them. `fo4_grass_compiler --lod` writes all four levels of the Commonwealth, objects, trees and land, in some 55 s (2026-12-26, 14
threads): 2.3 GB, before compression. Maps without a `lodsettings` file have no distant view and are skipped. The formats are in [fo4-lod](../research/fo4-lod.md).

- **What has a model for afar** uses it, with the texture it has. Where it lacks 15 % or more of what one sees of the real one, we make one.
- **What has none** gets one from a size on: fewer triangles, and a painted texture with normals and shine. **An approximation.** Fewer
  triangles the more copies there are.
- Parts that are 35 % holes or more, such as lattices and lamps, keep their own faces. What counts is the part of the texture they use.
- **Trees** at level 4 are the real ones with fewer triangles: up to 40 for the trunk, and at least half of the cards with twigs, each made
  flat, and larger so that they have the area of the real ones, 1.6 times at most. The game's own have 20 to 50 and look like clumps. Bark that repeats is stretched to be there once.
- Holes in smaller textures are all or nothing (`ResizedSharply`). **Confirmed** by calculation: the game mixes neighbouring pixels
  before it tests alpha, so a line one pixel wide with alpha 144 between zeros was a quarter as wide, and a dot next to nothing. New Vegas
  still has the older way.
- **Confirmed**, seen in the game: from the same distance, 8,500 units, Far Harbor's real bare pines (`TreeBeachPine`) look like ours. The
  packs' have far more and thicker branches. The real trees are what we follow.
- Groups of shrubs with very many twigs, and all trees at levels 8 and 16 are two crossed pictures of the real one. Their
  normals point up as well as out, and they are a quarter more see-through: without that they were dark and too dense. **Chosen by eye.**
- Man-made things without a model for afar are shown at level 8 from 450 units, with some 40 triangles and a small picture. Rocks and
  rubble, which look like the land, are shown from 1,800. They are told apart **by the folder or name** of their model.
- Trees and bushes the game never shows from afar are shown from 800, 1,000 and 2,200 units at levels 4, 8 and 16.
- **Land** is made as for New Vegas: simpler triangles from the land itself, its textures at 32 units a pixel, and its normals. The game's
  water stays. Grass is not painted on it yet.
- Left out: effects, water, kelp, markers and actors, known **by the folder or name** of their model.
- No faces under the land.

## Measured

Milliseconds a frame at 4K, same places as with the packs. One run each. The same files
differed by up to 0.7 between runs, so smaller differences say little:

| Place | Packs | Ours |
|---|---|---|
| Boston from Diamond City | 4.72 | 5.04 |
| Sanctuary, south-east | 6.42 | 6.77 |
| Concord, south | 6.81 | 7.45 |
| Glowing Sea | 4.94 | 5.18 |
| Coast | 5.63 | 6.04 |
| Far Harbor, the town | 5.87 | 6.16 |
| Far Harbor, north | 5.56 | 5.70 |
| Nuka-World | 6.85 | 5.76 |
| Nuka-World, west | 4.66 | 5.13 |

Far Harbor's two were taken in one session. An earlier run of the packs had 4.31 ms in its north, two later ones 5.53 and 5.56: that
one was the exception. At 1080p ours took 2.51 ms there and the packs 2.31.

Before the trees had their own models ours took as long as the packs.

The three qualities, for the Commonwealth, before compression, measured before small things were shown
at level 8 (Medium is 2.5 GB with them). Trees at Low are pictures at every level:

| Quality | Size | Triangles at level 4 | Sanctuary | Concord, south |
|---|---|---|---|---|
| Low | 0.8 GB | 6.1 million | 6.37 ms | 6.82 ms |
| Medium | 2.3 GB | 27 million | 6.71 ms | 7.19 ms |
| High | 5.0 GB | 49 million | 7.09 ms | 7.75 ms |

High needs some 10 GB of memory to build. The Windows program wrote the same bytes as the Linux one for a part of the Commonwealth
(41 files, under Wine).

## Open

- The time a frame more than the packs: 0.2 to 0.6 ms in the Commonwealth, 0.1 to 0.3 ms in Far Harbor.
- Nuka-World: the giant blue bottles are darker than in the packs, and some signs are paler. Which is closer to the real ones was not checked.
- Not played with yet, and the window was tested outside Mod Organizer only.
- Light from behind: 0 in the materials of these pines and of most dead trees, so we write 0 for all. A few shrubs have more.
- Objects that move with another (`XATR`) and are always shown whole are the Prydwen and a UFO. **Confirmed:** neither is in our files, as
  both are disabled at the start of a game. A mod could enable such a thing.
- One billboard in the Glowing Sea shows only part of its picture.
- Whether the points of a shape may have colours: used where a model cannot be painted. **Unknown.**
- Half floats place the texture to 4 pixels in an atlas of 8,192.
- Things players can scrap in a settlement stay in the distance, as in the game's own files.
