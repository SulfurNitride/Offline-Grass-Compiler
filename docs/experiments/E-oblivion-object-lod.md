# Experiment: distant rocks, buildings and trees for Oblivion

- Status: Answered for objects; built and seen in game
- Priority: P1
- Trees: done (see "Trees")

## Question

The game shows few objects beyond the loaded cells: 817 of Tamriel's, the rest of what
is listed are trees. Can every big rock and building be there without a slow game?

## Answer

Yes. `oblivion_grass_compiler --lod FOLDER` also makes them
(`core/src/gamebryo/ObjectLod.cpp`): in Tamriel 17,447 more objects, in 4,364 meshes.
All 61 worldspaces with grass, land and objects take 30 s here.

**Confirmed** in game (2026-12-22, 1920x1080, clear weather, one run each, medians):

| Tamriel, seen from | without our objects | each object by itself | ours |
|---|---:|---:|---:|
| 10 30, over the Imperial City | 1.28 ms, 291 MB | 14.92 ms, 405 MB | 2.87 ms, 487 MB |
| 10 30, to Bruma | 1.26 ms | 5.58 ms | 2.03 ms |
| -46 1, to the north | 1.03 ms | 3.44 ms | 1.52 ms |

Only the first row is with the cities (below), and only its first column is surely the
game's own files: **corrected**, our distant land was installed in the test profile, so the
other rows may be with our land. `run-in-game.py --off MOD` now leaves a mod out.

Anvil (-46 -4, looking south) gets its chapel, lighthouse and ships; the Shivering
Isles their giant mushrooms.

## How the game does it

**Confirmed** in `tes4decomp-public` 56de3ba (no licence: read for facts only):

- `DistantLOD\<worldspace>_<x>_<y>.lod` lists a cell's distant objects
  (`TESObjectCELL.cpp:6390`): a count; then for each base object its FormID, a count n,
  n positions, n rotations, n scales in percent. `<worldspace>.cmp` names the cells with
  objects, x in the high half, and ends with flags: 7 (`TESWorldSpace.cpp:1820`).
- The mesh is the base object's model with `_far.NIF` for its extension
  (`TESModel.cpp:437`), one for every placement (`TESObject.cpp:445`). A child
  worldspace uses its parent's lists (`DistantLODLoader.cpp`, `QueueCellLoad`).
- A nearby reference uses a `_far` mesh only if it is flagged "visible when distant"
  (`ModelLoader.cpp:1807`).

**Confirmed** from the base game's files: its Tamriel lists follow from its plugin. 92,901
of 92,917 entries are references with that flag. Trees are listed when their picture
(TREE, BNAM) is large: the smallest listed is 440, the largest shrub left out 350. We
draw the line at 400. Its trees stand on its own rough distant land, -4,494 to +2,007
units from where they grow (90% within -271 and +359); ours stand where they grow.

**Confirmed:** the cost is in draw calls: about 19,800 shapes within reach of 10 30 cost
13.8 ms, about 2,700 cost 2.1 ms.

## How ours is made

- All lists are made anew from the plugins, so what a mod adds or takes away counts.
- Objects from 1,000 units across that have no `_far` mesh are merged, one mesh for each
  cell. It has colours at its vertices, from the objects' own textures, and one fine grain
  over all, so it takes one draw call. What is under the land is left out.
- Objects from 4,000 units keep their own model and textures.
- **A mesh needs a base object, and an own plugin for those would break when the load
  order changes.** So each hangs on a base object of `Oblivion.esm` that is never seen from
  afar, such as a spoon: 7,749 have a model of their own, and we need about 5,500. **Confirmed** in
  game: the same meshes on such objects look the same and cost the same.
- Every mesh has a base object to itself, over all worldspaces. In a first version the
  biggest objects used their own, and 41 meshes were overwritten by another worldspace's;
  a test checks it now.
- Our files have our name in the header, so a build does not take an earlier one of ours
  for the game's.
- Trees are lit by the parts of a unit in their position, which stand for the slope of the
  land. With the real slope trees on steep land were nearly black; we write level land.

Approximations: since 2026-12-25 rocks may be a 67th of their size and at least 14 units off the real shape,
the rest a 160th and at least 7, cities a 320th and at least 5. See-through parts are left out when most of the texture is empty.

## With meshoptimizer

Until 2026-12-25 points in boxes of 48 to 96 units were joined, and each point had a normal for the six ways its faces can look.
Now both games use the same step (`Simplify.cpp`): triangles go while the surface stays within an error. Points keep the model's own
normals; a colour is the mean of what was around, as before.

**Confirmed** in game, Tamriel, both with 334 MB of land and object meshes:

- Rocks are round and smoothly shaded as the real ones, where they had flat, hard faces. Ships keep masts and the lighthouse its gallery.
- Mean difference from the real objects (loaded with `uGridsToLoad` 11), only where the models differ, of 255:

  | | city | Bruma | Anvil, east | Anvil | hills |
  |---|---:|---:|---:|---:|---:|
  | boxes | 23.8 | 23.7 | 17.3 | 17.3 | 13.9 |
  | meshoptimizer | 19.2 | 20.6 | 18.2 | 18.8 | 13.8 |

  Anvil measures a little worse and looks better: the number sees shades, not shapes, and trees that differ between the runs count too.
- Frame times, two runs each at 1920x1080 without a frame limit, before the colours were averaged, which changes no triangle: the same within
  0.1 ms in four views, and 3.55 for 3.30 ms looking east from Anvil. **Unknown:** why there.

## Cities

**Confirmed** from the plugins and in game: a city is a worldspace of its own on Tamriel's
land. Tamriel has its walls and plain houses (`anvilhousegeneric01`, `brumalodhouse`), and
nothing in the Imperial City's districts. So the parent's lists also get what stands in
its cities, from 300 units (pavements), and their trees. Left out:

- plain houses with a real one in their place: flagged "visible when distant", and of a
  model that no city has;
- what is there already: 70% of its surface at that of others (boxes of 64 units), or
  the same model moved by less than half its size, such as Anvil's gate tower;
- other versions of a city that share a quarter of their things with an earlier one:
  the two worldspaces of quest MQ16, two of Kvatch's, and `E3Kvatch`.

**Pavements.** A player saw them broken, and changing with every step. **Confirmed**, measured in
all cities: half of their tops are less than 19 units over the ground, and the distant land was
more than 19 units too high in a tenth of the places. Now the distant land is 40 units lower
within 512 units of a city's objects (never below 8, for the water), flat things are 24 higher
and keep their top when simplified. In Anvil they are whole; what still changes when the
camera rises 4 units is single pixels at edges, about as many as before.

**Limit:** in the loaded cells the game shows Tamriel's own plain houses. They
take the place of the real ones when you come near the walls.

## Water

- Objects are cut off at the water: its reflection shows what is below.
- Land under the distant water (height 0) is 128 units deeper. Shallow land flickers: from
  afar the depth buffer cannot tell it from the water. **Confirmed** that the game's own
  land does it too. Pixels in patches that change when the camera rises 3 units, three times,
  from 10 30 at 24,000: the game's 134, 75, 215; ours before 186, 0, 0; now 0, 0, 30.
  A small sample; turning the camera was not measured.
- **Confirmed**, the game's own doing: the water also reflects the distant objects of the loaded
  cells (`TESWater.cpp:1370`). From inside a city, whose worldspace does not have
  Tamriel's rocks, dark reflections without a rock are seen from above the walls.
- **Confirmed**, the same with the game's own files: from above a city's walls there is no sea, and
  the land breaks off where the loaded cells end. Only the city's own cells have land and water.

## Trees

Compared at 10 30 in Tamriel, the same trees as distant ones (`uGridsToLoad` 5) and as real ones (11):

- **Confirmed:** the pictures need no work. Trees that change from distant to real there look the
  same; dark leaves differ by 1 to 3 levels of 255 in areas that hold the same trees.
  **Inference:** the game draws its real trees from the same pictures at that distance.
- **Confirmed:** no tree is missing from the lists. All 103,159 trees of `Oblivion.esm` with a
  picture of 400 or more are marked "visible when distant".
- **Confirmed**, the weak spot: trees end `uGridDistantTreeRange` = 15 cells beyond the loaded ones,
  other objects `uGridDistantCount` = 25 (`GridDistant.cpp:25-29, 302`). The hills between are bare.

With `AsFarAsObjects=1` the plugin makes the game read the second setting for both (0x00483DA9). It does not change the
setting, which the game might save. From 10 30 at 24,000, looking south and south-west, 1920x1080:

| Trees up to | South | South-west | Memory |
|---|---:|---:|---:|
| 15 cells | 2.94 ms | 2.83 ms | 434 MB |
| 25 cells | 2.89 ms | 2.95 ms | 434 MB |

One run each. Worst frame at two cell borders: 27 and 387 ms with 15 cells, 16 and 401 ms with 25. More
borders were not measured: the game stopped drawing after the second jump, with both.

A distant tree is one flat upright picture. From high above it looks narrow and seems to lean; from the
ground it does not. That is the game's own drawing, and stays.

Only objects or only trees can be made (`--lod-parts`). **Confirmed:** the other half then equals the
game's own list, in all 14,686 cells of Tamriel; both kinds were seen in game.

## Not done

- **Unknown:** lists with many mods. If base objects run out, the cells left without their
  distant objects are reported.
- **Unknown:** the course of a game: we assume distant objects do not follow what quests enable or disable.
- Worldspaces built one at a time into one folder share base objects: build all at once.

## Other tools

[slowLODGen](https://github.com/slowpard/slowLODGen) `cb5f850` (no licence found: read for
facts, nothing copied) also merges by cell, from `_far` meshes that must exist, and hangs them on
a plugin of its own, whose place in the load order must not change.
