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
- **Trees** at level 4 are the real ones with fewer triangles: some 24 for the trunk, and at least half of the cards with twigs, each made
  flat and up to 1.3 times as large. The game's own have 20 to 50 and look like clumps. Bark that repeats is stretched to be there once.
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
| Boston from Diamond City | 4.72 | 5.03 |
| Sanctuary, south-east | 6.42 | 6.78 |
| Concord, south | 6.81 | 7.33 |
| Glowing Sea | 4.94 | 5.17 |
| Coast | 5.63 | 6.10 |
| Far Harbor, the town | 5.88 | 6.23 |
| Far Harbor, north | 4.31 | 5.93 |
| Nuka-World, before cars at level 8 | 6.85 | 5.65 |
| Nuka-World, west, the same | 4.66 | 5.04 |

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

- The time a frame more than the packs: 0.2 to 0.5 ms in the Commonwealth, 1 to 1.6 ms in Far Harbor's north.
- Nuka-World: the giant blue bottles are darker than in the packs, and some signs are paler. Which is closer to the real ones was not checked.
- Not played with yet, and the window was tested outside Mod Organizer only.
- Far Harbor's bare white trees (`TreeBeachPine`) show too few of their thin branches. The packs show them whiter and thicker than they
  are up close.
- One billboard in the Glowing Sea shows only part of its picture.
- Whether the points of a shape may have colours: used where a model cannot be painted. **Unknown.**
- Half floats place the texture to 4 pixels in an atlas of 8,192.
- Things players can scrap in a settlement stay in the distance, as in the game's own files.
