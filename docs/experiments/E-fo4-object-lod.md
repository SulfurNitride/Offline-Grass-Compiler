# Experiment: the distant view of Fallout 4

- Status: The game shows our files. Being tuned
- Priority: P1
- Closes when: it matches or beats the ready-made packs in all test views, for no more frame time, and has been played with

## Question

Can we make Fallout 4's distant objects, trees and land ourselves, as good as the packs players download, without any mod's models for afar and without an `.esp`?

## Answer so far

The game shows them. `fo4_grass_compiler --lod` writes all four levels of the Commonwealth, objects, trees and land, in 54 s (2026-12-27, 14
threads): 2.6 GB, before compression. The formats are in [fo4-lod](../research/fo4-lod.md).

- **What has a model for afar** uses it, with the texture it has. Where it lacks 15 % or more of what one sees of the real one, we make one.
- **What has none** gets one from a size on: fewer triangles, and a painted texture with normals and shine. **An approximation.** Fewer
  triangles the more copies there are.
- Parts that are 35 % holes or more, such as lattices and lamps, keep their own faces. What counts is the part of the texture they use.
- **Trees**, at levels 4 and 8, are the real ones with fewer triangles: some 40 for the trunk, and 60 of the cards with twigs, which are up to 1.3
  times as large. The game's own have 20 to 50 and look like clumps. Bark that repeats is stretched to be there once.
- **Land** is made as for New Vegas: simpler triangles from the land itself, its textures at 32 units a pixel, and its normals. The game's
  water stays. Grass is not painted on it yet.
- Left out: effects, water, markers and actors, known **by the folder or name** of their model.
- No faces under the land.

## Measured

Milliseconds a frame at 4K, one run each, same places as with the packs:

| Place | Packs | Ours |
|---|---|---|
| Boston from Diamond City | 4.72 | 5.00 |
| Sanctuary, south-east | 6.42 | 6.72 |
| Concord, south | 6.81 | 7.41 |
| Glowing Sea | 4.94 | 5.17 |
| Coast | 5.63 | 6.04 |

Before the trees had their own models ours took as long as the packs.

## Open

- Trees on the farthest hills: the packs show some at level 16, where the game's records name no model.
- The 0.2 to 0.6 ms a frame more than the packs.
- One billboard in the Glowing Sea shows only part of its picture.
- Whether the points of a shape may have colours: used where a model cannot be painted. **Unknown.**
- Half floats place the texture to 4 pixels in an atlas of 8,192.
- Things players can scrap in a settlement stay in the distance, as in the game's own files.
