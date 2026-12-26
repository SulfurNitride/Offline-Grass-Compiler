# Experiment: object LOD for New Vegas

- Status: Built, seen in game from eight views, and flown past beside xLODGen's
- Priority: P1
- Closes when: played with for a while

## Question

Can we make New Vegas' distant objects as xLODGen does, and add what it leaves out?

## Answer so far

Yes. `fnv_grass_compiler --lod FOLDER` (`core/src/gamebryo/NestedObjectLod.cpp`) writes 295 files for the Mojave
and one atlas with normals. 1, 5 and 8 threads give the same bytes, and so do Windows and Linux (the Strip).

**Which objects** (xEdit `53bfa88`, `Core/wbLOD.pas` 2840-3010): STAT, SCOL, ACTI and MSTT with a `_lod.nif` beside
their model; not when disabled at the start, nor with an enable parent unless "visible when distant".
References with "high priority" go into the `.High` files as well, which the game shows in the far range. Not copied: xEdit's exception for the Megaton
toggle of Fallout 3.

**What we add:**

- Every object from 1,000 units in the `.High` files too: some 30,000 units away it is still 40 pixels wide at 1440p. Plugins mark too few.
- A model for objects from 400 units that have none, such as trucks and excavator buckets (at first from 1,000). It has [fewer triangles](#fewer-triangles)
  and a painted texture, **an approximation**. Not for stand-ins (`imposter`), effects, lights,
  wires and the monorail's engines, which are known **by name**: a mod's own could slip through.
- Placed water (PWAT), such as the ponds of Quarry Junction, and the contents of three cities. See below.
- No faces under the land or water. We compare with the land of the plugins, not with the distant land.
- Textures that repeat are cut where a repeat begins, since an atlas cannot repeat.

## The files (Confirmed: decoded from the game's and xLODGen's)

- `Meshes\Landscape\LOD\<W>\Blocks\<W>.Level4[.High].X<x>.Y<y>.nif`, four by four cells, only this level.
- BSMultiBoundNode with BSSegmentedTriShapes, at the south-west corner of the tile, and a BSMultiBoundAABB.
  Each shape has 16 segments of triangles, one for each cell: number y + 4x. The game hides those of loaded cells.
  All our triangles lie in or beside the cell of their segment, as 99.9% of the game's do.
- The game's shapes name `<W>.Buildings.dds` and `_n.dds`; with LOD Fixes each may name its own. We write a file for each the game has, if need be an empty one:
  the game's own would show our atlas.
- The game reads the first shape only, 65,535 points. More need LOD Fixes (`ac3c3b6`, `main.cpp`): 6 files here.

## Compared

The game's models only, normal files of the Mojave: the game 1,701,884 triangles, ours 2,514,873, both 289 files.

With the mods that Viva New Vegas' ready-made xLODGen files were made from (its "Extended" profile, 43 plugins):

| The Mojave | xLODGen | Ours |
|---|---:|---:|
| files, normal and High | 580 | 580 |
| triangles, normal | 6,070,626 | about 7.4 million |
| triangles, High | 2,440,383 | 2,640,019 |
| textures | 358 MB | 179 MB |
| memory in game, eight views | 577-623 MB | 591-662 MB |

In the eight views both show the same city, bridges, rocks and masts, near and far. Ours needs more memory.

**Confirmed** (2026-12-23, 3840x2160, Radeon RX 9070 XT): a flight from Novac by Helios to New Vegas, 30 s, 250 units above
the ground, with our land in all three:

| | no such files | xLODGen | ours |
|---|---:|---:|---:|
| median frame, ms | 3.13, 3.12 | 3.60, 3.60, 3.61 | 3.65, 3.64, 3.66 |
| memory at three labels, MB | 428-477 | 568-613 | 590-638 |

Jumps differ more between sessions (66 to 343 for the same files) than between the two sets. Merging points closer than
one can see saves only 2% of them, so we do not.

**Unknown:** how the author of those files chose the objects of the High files. **Refuted:** by flag 0x10000 of the base
object (sidewalks and lamp posts have it), by any other of its flags, or by the pack or type of its model. Our rule by
size gives similar numbers tile by tile.

Colours at the vertices are used, as xLODGen does and the game's own files do not: shaded walls are darker than in the game's.

LOD Fixes tests the alpha of everything. A solid texture with something else in its alpha would get holes, so we write it solid,
unless the model has a NiAlphaProperty (even switched off) or the picture clearly has holes. **Inference** from one stall of wire mesh
that turned solid in game, and right with this rule.

## Painted anew

**Confirmed** by measuring 1,056 distant models of the "Extended" packs against their real ones: the middle half has 0.92 to 1.24 times
the brightness, but 5% less than 0.70 and 5% more than 1.69, and hues differ too. A pack is made for certain textures, not for those
of the user's other mods. **Confirmed** in game: shacks and pavements then change their look when one comes near.

So each distant model keeps its shape and gets a new texture, painted from the real model as this load order has it
(`core/src/gamebryo/BakeModel.cpp`). xLODGen does not do this. The models we make get one too, instead of a colour for each point.

- Faces are laid flat, one of six ways. For each pixel a ray looks from outside at the real model; its texture and vertex colours are taken there.
- If it hits nothing, or only something more than 16 units further in, the nearest real surface counts. If there is none within 4 units, the
  pack's own texture stays: a roller coaster has open gaps between its rails, where the pack has a picture of rails.
- A texture with holes keeps them. New ones are never made. **Refuted:** that the pack's surface can go where nothing real is within 24 units. It cut
  into 197 models: Camp McCarran's walls disappeared and a casino in Primm became see-through.
- The real model is read without the place and turn of its outermost node: the game replaces it by the object's. **Confirmed** with the bounds in the
  plugins (OBND): of 43 real models where it matters, 37 fit only without it, 2 only with it. McCarran's walls were painted from a wall turned
  by 90 degrees. The pack's `_lod.nif` do need theirs: 145 of 159 then fit the real model, 12 without.
- 8 units to a pixel, at most 512 pixels, or 1,024 for the 49 models that would lose more than half of that.

**Approximations:** shapes of which more than half is holes (fences, masts) keep the pack's texture and its colours. Shiny parts and decals are left out. The shape is still the pack's: a dome with open ribs stays closed.

**Confirmed** in game: six places photographed with the old distant objects, the new ones, and the real ones at the same distance
(`uGridsToLoad=11`). The first version painted a dark disc on Black Mountain's dishes, whose real bowl is 100 units before the pack's.

**Cost** of painting, two flights each over the Mojave at 4K: 7.51 and 7.52 ms a frame, before 7.43 and 7.43; at most 727 MB committed, before 677. Building the
Mojave's objects takes 20 to 30 s instead of 3. Adding cities, ponds and small objects costs nothing that can be measured: 7.47 and 7.58 ms,
in the same session without them 7.50 and 7.40; the same memory. The build takes 34 s.

This replaces the first correction, one factor of brightness for each texture. It kept wrong hues, and made them brighter: **Inference:** that is why rail
tracks looked orange.

## Holes from afar

**Confirmed** (LOD Fixes `ac3c3b6`, `main.cpp:52-53`): a pixel shows if its alpha is above 128. Averaged into smaller levels, thin bars mix with the
holes between them, and all of them fall under that. A test has bars on an eighth of a picture: at a quarter of the size, none was left. Now each
8x8 pixels of every level, and of every texture we make smaller, show as many as the full picture has there; of equally faint ones, a fixed pattern.

## Models that lack parts

Measured in the `Wasteland` of a Tale of Two Wastelands list, 2026-12-26: 306,316 objects.

- **Confirmed:** no large object is left out by mistake. Of 600 units or more, these are: things that move, glow or are smoke; wires, fences and
  signs of see-through textures; doors; 127 with an enable parent, such as Megaton's gate, which can be gone after its quest; and one
  memorial whose model we cannot read.
- **Confirmed:** 43 of 744 models that mods made for afar lack 15 % or more of what one sees of the real one: from 8 sides and 2 heights, 48x48
  looks each, with nothing within 150 units, or 4 % of its size. A train station lacks 80 %, the entrance of Tenpenny Tower 68 %, the Citadel's
  broken corner 38 %.

For those we make one from the real model, and keep it if it lacks less than half as much: 41 of the 43. The other two are the backdrop's crude houses.
In game, four places looked like the loaded ones after that, but for the crane's cables. Highest use of memory, on one flight: High 808 MB as
before, Medium 712 MB (744 before, with more branches on trees). Frame at 4K, four views: within 0.1 ms, one run each.

**Approximation:** ours lack pieces that are more than half see-through, as [below](#limits).

## Bumps

A painted model also gets a normal map, painted from the real one's, at half the size, with the shine in its alpha. xLODGen does not do this.

- **Confirmed** by 119 shapes of real models: a NIF's first direction ("tangent") is the way v grows, the second ("bitangent") the way u
  grows (medians 1.00, 0 with the other). We had them the other way around for models that come without.
- **Confirmed** in game, with domes painted on all walls: seen to the north, the domes are lit from the right at 8:00
  and from the left at 17:00. With all normals turned 45 degrees up, a wall at noon gets brighter: 131.8, flat 117.5.
- A warehouse's wall at noon: 115.4 with bumps, 117.5 without, 113.4 for the real one at the same distance.
- **Confirmed** (LOD Fixes `ac3c3b6`): shine counts only with `bUseSpecular = 1` in `LOD Fixes.ini`.
- The points where faces of one painted patch meet share one direction; the picture holds the rest. One for each face needed
  25% more points: 270 MB more on disk, and about 55 MB more in game.
- **Cost**, two flights each over the Mojave at 4K: 7.72 and 7.73 ms a frame, without bumps 7.72 and 7.72; at most 724 MB committed, both.

**Approximations:** the pack's own pixels stay flat, without shine. 8 units to a pixel keep pillars and frames, not bricks.

Textures are encoded with rgbcx (`b9438627eef73a1157e84201b6fa6eb2ffd6d9f0`), level 10: 38.13 dB. Our own encoder had 37.65, level 5 has 37.64,
level 18 has 38.25 at an eighth of the speed of level 10. The Mojave's objects take 4 s longer.

## Trees with branches

In the near range, a tree of 300 units or more whose distant model is crossed pictures is made from the real one instead. Real crowns are loose cards
(**Confirmed** for the Joshua trees, cedars, aspens and junipers of the test setup): some of them are kept, 0.3 triangles for each unit of size, spread over the
whole crown and up to twice as large, so that it stays as dense. The trunk is simplified to within 12 units and has colours at its points.
**Confirmed** in game beside the real trees, 14,000 to 15,000 units away: shape and colour match, where the crossed pictures were too yellow and too wide.
It takes 235 MB on disk (1,335 before). Flying at Jacobstown's forest at 4K with vsync off, a frame takes 0.24 ms more (6.53 to 6.77 ms on average, two flights
each, both the same), and the game commits some 50 MB more.

**Approximations:** a crown that needs leaves more than twice as large gets thinner, as the cedars do. Only paths with "tree", "plant" or "bush" count, for some
ruined walls and pillars are crossed pictures too.

## Far trees

Objects under 1,000 units are left out of the far range. Trees whose distant model is a few crossed pictures are kept from 300 units:
they have 8 triangles each, and add 17 MB to 275. **Confirmed** in game 38,000 units from Jacobstown, whose hills were half bare.

Their pictures are ours: the real tree seen along two axes, 128 pixels each, with its colours, bumps, and as alpha the part of each pixel that it covers.
They cross where the model has its own middle, where the trunk is. **Confirmed** in game 22,000 and 34,000 units away: the far trees have the colour of the
near ones, where those of the LOD pack were yellower. The files got 23 MB smaller.

## Glow

The real model's glow map times its emissive colour and strength is added to the painted colour. **Confirmed** in game at HELIOS One, at noon and at 22:00,
beside the real one: the letters were brown before, and now have its colour.

**Approximations:** it is part of the paint, so by night it gets darker with the rest, unlike a real light. Shapes with a shader that knows no light
(BSShaderNoLightingProperty: neon tubes, smoke, shadows) are not painted. **Unknown:** whether the distant shader can show light of its own.

## Cities

The Mojave has only the outer walls and stand-ins of places with a worldspace of their own. These have other coordinates, and the map offset in
their record (ONAM) is off by 8,000 units for Boulder City. So we look for things that both worldspaces have, by name and turn, for each connected
piece of a city, and take the shift that most different names agree on (`CityInPlace`).

**Confirmed** for the "Extended" load order: right places share 11 to 84 names, wrong ones at most 3; we ask for 8. `WastelandNVmini` has four
pieces from different places, one of them the inside of Camp McCarran.

Neighbours in one piece can be 2,000 units closer or farther in the Mojave (Crimson Caravan against Camp McCarran), so each cell votes again with
those around it.

**The Strip and Freeside do not fit** (Confirmed: at most 2 common names): they are built bigger than their gaps. `SqueezedCity` has two fixed rules
for them, found from landmarks. They are an approximation, and knowledge of this game, not of a load order:

| Worldspace | East | North | Up | From |
|---|---|---|---|---|
| `Freeside*` | 0.5967 x - 15,175 | 0.5967 y + 107,309 | 0.5967 z + 3,765 | its two outer gates, in both worlds; its gate to the Strip then lands at the Strip's end |
| `TheStripWorldNew` | 0.512 x - 20,656 | 1.063 y + 90,045 | z + 3,360 | its casinos against their stand-ins |

Only flat things of the Strip, its streets, are squeezed like that. What stands on them has one scale, 0.738 (the root of the two), or signs and gates
would be narrow and slanted. Its casinos and the monorail are left out: the Mojave's stand-ins stay.

**What is shown of a city:**

- Things of 300 units and more, pavements from 100 (they had holes otherwise).
- Nothing over the Mojave's navigation meshes: where one can walk it would be a thing without collision. Of what is partly over them that part is cut
  off; what is mostly over them goes. **Confirmed:** the camp's runway had been drawn twice outside its wall, which gave patches.
- Not what the Mojave has in another variant within half its size: `BoxcarWall03B` of the city stood 316 units from the Mojave's `BoxcarWall01`.
  City things never go, so it was blurry beside the real one.
- Of the Strip and Freeside, nothing but pavements within 800 units of ground where one can walk: the Mojave's own walls are there.
- What the Mojave has itself stays, and the city's copy goes. Before, the camp's control tower replaced the Mojave's, 720 units away, and left a gap in
  the wall. What is high up in such a copy goes too, or it hangs in the air.

**It stays when one comes near.** The game hides each of a file's 16 parts when its cell is loaded, but the Mojave has nothing there to take its place.
City things are in a 17th part of the shape. **Confirmed** (code of 1.4.0.525 and in game): the game and LOD Fixes `ac3c3b6` only touch the first 16, and
loading marks every part as hidden (`0x00A874BF`). `GrassCacheFNV.dll` changes that byte to shown; the first 16 are set right afterwards. Without our
plugin the insides of cities are never seen. A plain shape instead does not work: LOD Fixes gives a shader to segmented shapes only.

Cost, measured in a flight from Novac to Vegas at 4K: 7.80 ms a frame, before 7.73 and 7.77; no more memory.

## Water

The game's own land files, which we keep, hold the water of cells, raised lakes too. Placed water is not in them. We add its real shape in one colour: 6 parts the
water's deep colour, 1 part its shallow one, 1 part sky. **Inference** from one comparison: Quarry Junction's ponds then look like the real ones by day. At
night, or for other water, it can differ. It does not mirror or move. No part of it is left out for being in the ground: its corners often are.

**Confirmed** in game: the game loses the distant water of a small lake when one moves away from it and its land changes to the next level, at 15,000 to
19,000 units, with its own files too. After a teleport to the same place it is there. **Unknown:** why. So lakes of up to 16 cells with a height of their own
(XCLW) also get a flat surface 32 units under the game's, in the colour of their water type with 2 parts of 8 of sky. It is seen only where the game's
is lost: at Spring Mountain Ranch 129, 123, 87 beside 125, 127, 101. Lake Mead does not get one (412 cells; not tried whether it is lost).

## The change to the real object

**Confirmed** in the game's code (1.4.0.525): when a cell is attached, its objects fade in, and `bCanHideLOD` (cell + 0xD0) is
set only once a timer (cell + 0xC8) passes 1.0 * 1.2 s, two constants at 0x118B698 and 0x118B694 that no code writes directly.
LOD Fixes (`ac3c3b6`, `main.cpp`, `UpdateBlockVisibility`) waits for the same flag. Until then both versions are drawn at the same place.

**Confirmed** on film at the NCR Correctional Facility (60 pictures a second, walking pace): the distant building covers much of the real one
for half a second or more, then goes in one frame. **Inference:** this is the flicker that is seen among many buildings.

**Refuted:** that moving the distant surfaces inwards helps. Pixels that change in the last frame: 335 as is, 475 with 8 units,
448 with 24. The models differ in shape, not by a small distance. **Not tried:** xLODGen's files on the same walk.

**Our fix**, in `fallout-nv/plugin/src/ObjectChange.h` (`ChangeAtOnce=1` in the ini): when a cell is attached, call the game's own
0x557AE0, which gives all objects of a cell their full strength and sets `bCanHideLOD`. Filmed on the same walk: the distant version
until one frame, the real one from the next. Things without a distant version appear at once too, some 8,000 units or more away.

**Unknown:** whether it has a part in one crash of a long, fast play session with it on (0x00CBF76C, a ray cast of Havok's, called by the
path finding of an NPC; none of our code in the trace). Six fast flights over the same place, three with it and three without, had no crash.

**Also tried:** moving the distant blocks 2% and 5% back for that time (enlarged around the camera, so that they look the same). The real
objects then cover them, but the game draws them too dark while they fade in, and they still jump at the end. Not kept.

## Fewer triangles

Our models are made with `meshopt_simplify` (`third_party/meshoptimizer`, `67a14bf`), before they are painted. Points at one place are made one first.
Triangles go as long as the model stays within 4 units of the real one, about a pixel at 4K where distant objects begin, but 256 may always stay.

**Confirmed** by measuring the 352 models we make for the Mojave, 300 points on each surface, medians in units and degrees:

| | triangles, all | real to ours | ours to real | direction of faces |
|---|---:|---:|---:|---:|
| one point for each box of a grid (before) | 70,800 | 5.49 | 3.11 | 24.3 |
| meshoptimizer, as many triangles | 68,777 | 2.69 | 1.09 | 16.1 |
| the same, weighing normals too | 68,708 | 3.09 | 1.14 | 18.5 |
| within 4 units, at least 256 (now) | 217,105 | 0.31 | 0.19 | 3.1 |

- Weighing normals does not help, so we do not. With an error limit alone, thin things vanish: hence the 256.
- 7 models come out less close than before, among them a clothesline and a destroyed scaffold: thin parts still go first.
- **Confirmed** in game: the scaffolds at REPCONN and on Hoover Dam now look like the real ones. 5 threads, all threads and Windows give the same bytes.
- **Cost:** flights at 4K take 7.77 and 7.73 ms (median), before 7.71 and 7.69; 20 to 30 MB more memory; 10% bigger meshes.

## Against the LOD packs of a mod list

2026-12-25, the list Viva New Vegas Extended: its own pregenerated packs for objects and land, against our build from the same mods, with
the same grass. "Real" is the game with `uGridsToLoad` 9.

**Confirmed**, five views at noon. Mean difference from the real objects, of 255, counted only where those were loaded and one of the two
looked different from them:

| | Goodsprings | Novac | Vegas from the south | the Strip | Primm |
|---|---:|---:|---:|---:|---:|
| the packs | 9.2 | 11.1 | 14.4 | 12.9 | 15.7 |
| ours | 8.2 | 12.5 | 9.3 | 8.0 | 10.7 |

At Novac this is 0.3% of the picture, elsewhere 6 to 11%. With the packs the ground between the casinos of the Strip is bare; ours has its
streets, signs and houses.

**Confirmed**, the price: the flight from Novac to New Vegas at 4K, two runs each, takes 7.75 and 7.78 ms a frame with the packs, 8.19 and
8.05 with ours. The game commits 621 to 640 MB with the packs, 775 to 786 with ours.

**Confirmed**, what costs what: the same flight without the packs, one run each, each part alone over the game's own distant files.

| | ms a frame | memory at the end |
|---|---:|---:|
| the game's own | 5.75 | 490 MB |
| our land | 5.88 | 493 MB |
| our trees | 5.79 | 490 MB |
| our objects | 6.64 | 723 MB |
| all three | 6.79 | 749 MB |
| all three, and grass at density 4 to 12 cells | 8.21 | 776 MB |

So objects are where memory can be saved, and grass where time can. No frame was over 33 ms, and the game did not crash in some 30 such flights.

## Things that move or shine

**Status:** not started, on the [roadmap](../ROADMAP.md#new-vegas-lod). We make no `.esp`.

The game shows the lights of the Strip from afar with references it calls imposters. **Confirmed** in the records:

- the reference is persistent (0x400) and has `XSRF` with flag 2 (xEdit `53bfa88`, `wbDefinitionsFNV.pas:7649`);
- a region with data of type 8 lists it in `RDID` (the same file, 7827 and 7897). 239 of the 243 in the Mojave of the test setup are in such a list.

**Inference:** it is shown while the player is in that region. LOD Fixes (`ac3c3b6`, `main.cpp:257`) keeps imposters animated.
All five windmill models have an animation; there are 28 windmills in the Mojave, 4 of them `spinningwindmill.nif`.

**Hypothesis:** our game plugin could do it without an `.esp`, by marking references while the game loads, or by showing the real model itself.
Closed by one windmill that turns, seen from beyond the loaded cells, and is not there twice from near.

## Detail

`--lod-detail` chooses how close our models are to the real ones (`DetailOf` in `NestedObjectLod.cpp`). **Confirmed** by measuring: files of the Mojave's objects,
and two flights each at Jacobstown's forest at 4K, vsync off, which differ by at most 0.05 ms and some 20 MB.

| | low | medium | high |
|---|---:|---:|---:|
| units our models may be off | 8 | 4 | 2 |
| units to a painted pixel | 16 | 8 | 4 |
| far range, objects from | 1,000 | 1,000 | 700 |
| trees | crossed pictures | branches | twice the leaves |
| on disk | 1,207 MB | 1,547 MB | 1,935 MB |
| a frame, mean | 6.40 ms | 6.66 ms | 6.92 ms |
| the game commits, at the end | 682 MB | 755 MB | 864 MB |

## Limits

- Pieces that see-through textures make up by more than half are left out of our models: mesh fences, wires.
- Two-sided shapes are written twice, once for each side.
- Fallout 3: not tried.
