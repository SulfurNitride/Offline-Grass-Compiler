# Experiment: the distant view of Fallout 4

- Status: The game shows our files. Being tuned
- Priority: P1
- Closes when: it matches or beats the ready-made packs in all test views, for no more frame time, and has been played with

## Question

Can we make Fallout 4's distant objects, trees and land ourselves, as good as the packs players download, without any mod's models for afar and without an `.esp`?

## Answer so far

The game shows them. `fo4_grass_compiler --lod` writes all four levels of the Commonwealth, objects, trees and land, in some 80 s (2026-12-27, 16
threads): 2.5 GB, before compression. Maps without a `lodsettings` file have no distant view and are skipped. The formats are in [fo4-lod](../research/fo4-lod.md).

- **What has a model for afar** uses it, with the texture it has. Where it lacks 15 % or more of what one sees of the real one, we make one.
  The same where it covers what is open in the real one, such as a ruin that is whole from afar: 15 % from 1,000 units, 3 % from 2,500. If fewer triangles
  would still cover it, or it is large and rare, it is the real one itself, up to 6,000 triangles.
- **Materials** that a swap names and that do not exist change nothing. The game's `TempArtSwap` (`0007E24B`) turns everything into `test\TempArtShader01.bgsm`, which no
  archive has, and 3,529 objects have it. We left out those it was on: a restaurant had no roof. How many could be seen from afar was not counted. **Confirmed** in game that the real ones look as without it. Another
  swap, for cliffs in Far Harbor, names `lod\rockslab*lod.bgsm` for a path without a star; that it changes nothing either is a **hypothesis**.
- A material says below which alpha there is a hole. With a palette we took 128 for all of them, so there were too many holes.
- **What has none** gets one from a size on: fewer triangles, and a painted texture with normals and shine. **An approximation.** Fewer
  triangles the more copies there are.
- Parts that are 35 % holes or more, such as lattices, and what glows by itself, keep their own faces. What counts is the part of the texture they use.
- **Trees** at level 4 are the real ones with fewer triangles: a trunk of three sides, laid through cuts of the real one, and some 14 for twigs (High: 24 and 28), each card made
  flat, and larger so that they have the area of the real ones, 2.2 times at most. The game's own have 20 to 50 and look like clumps. Bark that repeats is stretched to be there once.
- Holes in smaller textures are all or nothing (`ResizedSharply`). **Confirmed** by calculation: the game mixes neighbouring pixels
  before it tests alpha, so a line one pixel wide with alpha 144 between zeros was a quarter as wide, and a dot next to nothing. New Vegas
  still has the older way.
- **Confirmed**, seen in the game: from the same distance, 8,500 units, Far Harbor's real bare pines (`TreeBeachPine`) look like ours. The
  packs' have far more and thicker branches. The real trees are what we follow.
- Bushes, and all trees at levels 8 and 16, are two crossed pictures of the real one. Their
  normals point up as well as out, and they are a quarter more see-through: without that they were dark and too dense. **Chosen by eye.**
- Man-made things without a model for afar are shown at level 8 from 450 units, with some 40 triangles and a small picture. Rocks and
  rubble, which look like the land, are shown from 1,800. They are told apart **by the folder or name** of their model.
- Trees and bushes the game never shows from afar are shown from 800, 1,000 and 2,200 units at levels 4, 8 and 16.
- **Land** is made as for New Vegas: simpler triangles from the land itself, its textures at 32 units a pixel, and its normals. The game's
  water stays. Grass is not painted on it yet.
- **Ponds.** The game's files for afar have the water of cells only. Ponds and creeks are squares and circles of water (`Water1024.nif`, `WaterCircle1024.nif`)
  placed at heights of their own, 305 pieces in the Commonwealth and 113 in Nuka-World: from afar they were dry, in the game and in the packs. We add
  them to the file of the land, cut at the borders of cells, and sink the land under them by 128 units as under other water. They have the colour of the map's distant water, not their own.
- **Paving** (`sidewalks`, `roads`, `rwpiecesw…`) is shown from 150 units: each slab is small, but a courtyard of them is not.
- **Chimneys.** The game's models for afar have flat cards for them. A real part counted as shown with anything within 150 units, so they stayed. Now it is 40.
- **Vines** hang on trees as objects of their own, 243 to 607 units large, over 5,000 in the Commonwealth. Without them woods look bare: shown from 200 units, and from 400 at level 8.
- A model for afar of the game is painted anew from a difference of 7 of 255 on, not 12: a skylight whose real panes are even had light and dark ones.
- Pictures of the real objects, loaded with a larger grid, have the ground of the game's files for afar. A light patch near a ruined suburb is not in
  them, but **confirmed** from close up: a playground of sand.
- Low, wide plants keep twigs near by: two crossed pictures of a hedge are a dark cross, seen from above. Pictures are for those higher than wide.
- Left out: effects, kelp, markers and actors, known **by the folder or name** of their model.
- No faces under the land.

## One atlas

**Confirmed:** `Fallout4.exe` names one atlas for each map: `Data\Textures\Terrain\%s\Objects\%s.Objects.DDS`, with `_n` and `_s`. We had up to four,
`<map>.Distant0.dds` and so on. **Confirmed** in game: from one place, 5 s after a turn, all of ours was blurred. In one run it became sharp
after some 15 s. In another, where only the first atlas had the game's name, that one was sharp after 1.5 s and the others were still blurred
after 15 s. **Inference:** the others are streamed like any texture, from the level an eighth as large. With all in the one atlas everything
was sharp after 1.5 s.

- 8,192 by 8,192 pixels at Low, 16,384 by 16,384 at Medium and High; smaller when less is needed. DXT5, for some of it has holes.
- What does not fit is halved, first what one sees least of for its pixels. That is the surface the texture is on, times the fourth root of the number of copies.
  Until 2026-12-27 it was the size of the object squared times the square root of the copies, in half the atlas: the ruined houses of Sanctuary, of which there
  are one or two each, had 128 by 64 pixels instead of 512 by 256, and were a blur.
- A picture's side is a power of two. What is left of it makes the picture finer, up to twice. The largest is 1,024 at Medium, for the bridge at Sanctuary.
- Equal pictures are there once. Places in the texture are from -0.5 to 0.5, where half floats are finer.

Pictures of ours taken before 2026-12-27 may show this blur, and comparisons made with them are too hard on ours.

## Colours

The game's textures for afar are pictures of their own. **Confirmed** from the files, mean colours of Nuka-World's bottles, real paint against the
one for afar: blue 99 124 136 and 88 109 120, silver 137 132 130 and 103 107 109, red nearly the same.

- Each such model is compared with the real one, in patches of 8 pixels of 16 units. If the mean difference is over 12 of 255, it is painted
  anew from the real one, twice as fine as models of our own. That is 1,064 of 2,000 in Nuka-World and 4,091 of 7,337 in the Commonwealth. The limit was
  **chosen by eye**. The others keep the game's texture.
- Points of one shape can choose other rows of a palette: stripes of a roof, snow on a mountain. They were averaged; now each is a shape of its own.
- Models without a material file can have a palette too: shader flag `0x10`, the fourth texture, and the row 92 bytes after the flags. It was not read.
- **Confirmed** in game, beside the real ones: Nuka-World's red rocks and striped building, and by the same views the mountain's snow.

- What a material mirrors is part of its colour: the State House's dome is dark paint that mirrors bronze, and came out black. We add the mean of
  the mirrored picture times its strength, where it shines. **Confirmed** beside the real dome, the mean of the same 70 by 60 pixels: real
  143 137 122, ours 145 139 128, the packs 202 189 156. Light adds up as the squares of the colours; added as they are, the dome was 189 173 134
  and walls that mirror weakly were pale.
- Painting looks for the real surface up to a tenth of the model's size away. The rims of the round towers are 59 units outside the game's
  model for afar; at a sixteenth, 45 units, they kept its black texture. New Vegas has the sixteenth still.

## Lamps

The lights of Diamond City were lit when the sun was on them and dark else. **Confirmed** by the material: they glow by themselves, white times 6. **Confirmed**
in game: a tile's shader property may have a light of its own (the four numbers after the texture set), and the game shows it by day. Neither the game's
tiles nor the packs' for the Commonwealth's level 4 use it. Now what glows as a whole, without a picture of where, has it, if we make the model. Not done: what glows in
parts, and the game's own models for afar. Lamps also have a lit sheet and a dark one in the same place, seen from one side each, so models we make keep the sides of the real one.

## Memory

The Commonwealth took 10.3 GB with 16 threads, of which 3.7 GB were painted pictures, 1.5 GB textures that were kept, 1.4 GB empty tables of the layers of land
and 1.5 GB the plugins. Now 5.3 GB, with the same bytes written in the same time: normals and shine are halved at once, 512 MB of textures are kept, the
tables are there only where there are layers, and the plugins go before the last and largest map. Far Harbor 3.1 GB, Nuka-World 3.4 GB, all maps in one run 5.3 GB, the Commonwealth at High 8.0 GB.

## Measured

Milliseconds a frame at 4K, same places, 2026-12-27. Without packs is the game with its own distant view. The same files
differ by up to 0.7 between times of the day, but by some 0.05 when runs follow each other, so packs and ours have to be measured in turn
(the first column is from earlier the same day and is some 0.15 too low beside the others). Means of two rounds; Far Harbor's north varies too much for one:

| Place | Without packs | Packs | Ours |
|---|---|---|---|
| Boston from Diamond City | 4.35 | 4.81 | 5.33 |
| Sanctuary, south-east | 6.22 | 6.51 | 7.02 |
| Concord, south | 6.58 | 6.97 | 7.61 |
| Glowing Sea | 4.81 | 4.96 | 5.12 |
| Coast | 5.39 | 5.87 | 6.22 |
| Far Harbor, the town | 5.57 | 6.16 | 6.54 |
| Far Harbor, north | 5.10 | 4.64 and 5.57 | 5.89 and 6.08 |
| Nuka-World | 5.26 | 5.57 | 6.02 |
| Nuka-World, west | 4.57 | 4.85 | 5.28 |

Building the Commonwealth takes 80 s with 16 threads, Far Harbor and Nuka-World some 30 s each. Far Harbor's north varies most: 4.31 to 5.62 ms with the packs, 5.05 to 6.11 with ours. At 1080p ours took 2.51 ms there and the packs 2.31.

Measured in turn, three times each at the first four places, ours was 0.24 to 0.52 ms slower than the packs in every round. At level 4 the
Commonwealth had 30.8 million triangles, the packs 7.2, the game 3.7: half of ours were plants (194,000 of them), a third rocks and rubble, most of which
neither the packs nor the game show. Left out, plants save 0.10 to 0.37 ms and rocks 0 to 0.12, so triangles are not all of it; our land takes some 0.07
more than the packs'. With bushes as pictures and trees with a third less it is 27 million and 0.1 ms less.

Then with parts left out, the difference to the packs at the same four places was 0.15, 0.01, 0.17 and 0.19 ms for land alone and 0.16, 0.32, 0.25 and 0.07 for
objects. A graphics card keeps the last points it worked out. Our land made it work out 2.57 for each triangle, as its triangles were in the order they were
made in; the game's land needs 0.66 and the packs' 2.18. In a better order (`OrderForDrawing`) it is 0.61, and the picture is the same: some 0.1 ms less.
Objects went from 1.64 to 1.47 only: most of their points have a texture place or a normal of their own. Fewer triangles for land at levels 8 to 32, by
twice the error, gave nothing more, so it stays as fine as it was. What is left is the objects: there are more of them. Later the same day paving, real chimneys, twigs of hedges and
the larger atlas took some 0.1 ms of that again, for 30.4 million triangles.
Vines and fuller trees took 0.1 to 0.15 ms more, for 35.1 million; the table has these.

The three qualities, for the Commonwealth, before compression, measured before small things were shown
at level 8 (Medium is 2.5 GB with them). Trees at Low are pictures at every level:

| Quality | Size | Triangles at level 4 | Sanctuary | Concord, south |
|---|---|---|---|---|
| Low | 0.8 GB | 6.1 million | 6.37 ms | 6.82 ms |
| Medium | 2.3 GB | 27 million | 6.71 ms | 7.19 ms |
| High | 5.0 GB | 49 million | 7.09 ms | 7.75 ms |

The Windows program wrote the same bytes as the Linux one for a part of the Commonwealth
(41 files, under Wine).

## Fewer triangles

2026-12-28. Level 4 of the Commonwealth had 35.1 million triangles, five times those of the packs. The aim is below 10 million. Medium quality now,
with the same mods:

| Level | Before | Now |
|---|---|---|
| 4 | 35.1 million | 9.9 million |
| 8 | 7.1 million | 4.3 million |
| 16 | 0.80 million | 0.30 million |
| 32 | 0.07 million | 0.02 million |

- **Trunks.** A simplifier with so few triangles makes spikes of trunks, seen in game. `Trunk` cuts the real one at three heights, takes the middle and
  the thickness of each cut, and lays three sides through them. Split trees have their wood as a trunk inside the bark: it is left out,
  and splinters get no trunk of their own.
- **Twigs.** With 12 triangles instead of 14 for them, a few cards are enlarged so much that treetops become curls. 14 is the least that looked right.
- **Thin poles**, spokes and rails become sticks of three sides. A simplifier drops them or needs many triangles.
- **Farther out** each level has a simpler model of its own, off by at most 24, 26, 48 and 96 units: some pixels at 4K where the level begins.
- **Rocks** at level 4 are shown from 900 units, single things from 450. Parts of buildings stay at 400: with 440 a round wall
  made of pieces lost half of them.
- **Dropped parts.** With few triangles a simplifier leaves out whole walls, and does so without an error that says it. `Lacking` compares each model with
  the real one, and if more than 5 % is gone the step before is used, up to a price: 80 triangles, or more for what is rare. Without the
  price cars took 0.7 million more, for their seats and floors.
- **Raised roads** are no slabs: their folder is that of paving, which may be coarse, and they lost their fences and tore. They are told apart **by name**.

Milliseconds a frame at 4K, measured in turn:

| Place | Without packs | Packs | Ours before | Ours now |
|---|---|---|---|---|
| Boston from Diamond City | 4.25 | 4.74 | 5.27 | 4.83 |
| Sanctuary, south-east | 6.14 | 6.42 | 6.94 | 6.46 |
| Concord, south | 6.51 | 6.82 | 7.48 | 7.02 |
| Glowing Sea | 4.76 | 4.91 | 5.06 | 4.93 |

So a quarter of the triangles took 0.1 to 0.5 ms off, and the packs are still up to 0.2 ms ahead. Packs are means of four rounds, ours of one each;
ours now is of a build with 9.88 million triangles, before the last repairs, and the final one has 9.86.

With a much larger mod list, whose own distant view has 14.6 million triangles at level 4 and ours 11.4, there are more objects. Means of two rounds in turn, with a build that
had 11.3 million:

| Place | Without packs | The list's packs | Ours |
|---|---|---|---|
| Boston from Diamond City | 6.45 | 7.12 | 7.36 |
| Sanctuary, south-east | 9.15 | 9.46 | 9.84 |
| Concord, south | 8.91 | 9.62 | 9.88 |
| Glowing Sea | 9.43 | 10.01 | 9.99 |

So ours is slower there by 0.2 to 0.4 ms at three of four places, with fewer triangles: something else costs time. What it is, is **unknown**.

## Textures of mods

Found with a large mod list, where our windows were pale pink and panels blotchy:

- Cube maps saved by mods often have the shorter header of 128 bytes. We read all with 148, so the faces were 20 bytes off. **Confirmed.**
- Some bump maps leave blue empty, since the game works it out of red and green. We took it for bumps that point inwards. **Confirmed.**
- A real model that is shown as itself lost its posters and murals, as they lie on the wall. They stay from 150 units on, raised by 4.

## Open

- The time a frame more than the packs: up to 0.2 ms at the four places measured last, not measured since in Far Harbor's north, where it varies.
- Some thin trees have a yellow sliver: a few triangles are left of their bark, which has the wood inside in the same texture. **Inference.**
- Pillars under raised roads are spikes, and far rubble is whiter than the real one.
- Windows of some towers in Boston are fainter than the real ones.
- High and Low have not been measured since there is one atlas and fewer triangles.
- What is mirrored is only a mean colour: it does not move with the view.
- Not played with yet, and the window was tested outside Mod Organizer only.
- Light from behind: 0 in the materials of these pines and of most dead trees, so we write 0 for all. A few shrubs have more.
- Objects that move with another (`XATR`) and are always shown whole are the Prydwen and a UFO. **Confirmed:** neither is in our files, as
  both are disabled at the start of a game. A mod could enable such a thing.
- One billboard in the Glowing Sea shows only part of its picture.
- Whether the points of a shape may have colours: used where a model cannot be painted. **Unknown.**
- Half floats place the texture to 4 pixels in an atlas of 8,192.
- Things players can scrap in a settlement stay in the distance, as in the game's own files.
