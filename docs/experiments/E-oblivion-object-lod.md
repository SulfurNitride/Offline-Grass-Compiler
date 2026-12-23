# Experiment: distant rocks, buildings and trees for Oblivion

- Status: Answered for objects; built and seen in game
- Priority: P1
- Next: trees (see "Not done")

## Question

The game shows few objects beyond the loaded cells: 817 of Tamriel's, the rest of what
is listed are trees. Can every big rock and building be there without a slow game?

## Answer

Yes. `oblivion_grass_compiler --land-lod FOLDER` also makes them
(`core/src/gamebryo/ObjectLod.cpp`): in Tamriel 16,319 more objects, in 4,652 meshes.
All 61 worldspaces with grass, land and objects take 26 s here.

**Confirmed** in game (2026-12-22, 1920x1080, clear weather, one run each, medians):

| Tamriel, seen from | the game's own | each object by itself | ours |
|---|---:|---:|---:|
| 10 30, over the Imperial City | 1.11 ms, 294 MB | 14.92 ms, 405 MB | 2.56 ms, 388 MB |
| 10 30, to Bruma | 1.26 ms | 5.58 ms | 2.03 ms |
| -46 1, to the north | 1.03 ms | 3.44 ms | 1.52 ms |

The Bruma and -46 1 numbers of ours are from before buildings got finer detail.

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
  afar, such as a spoon: 7,749 have a model of their own, and we need 6,133. **Confirmed** in
  game: the same meshes on such objects look the same and cost the same.
- Every mesh has a base object to itself, over all worldspaces. In a first version the
  biggest objects used their own, and 41 meshes were overwritten by another worldspace's;
  a test checks it now.
- Our files have our name in the header, so a build does not take an earlier one of ours
  for the game's.
- Trees are lit by the parts of a unit in their position, which stand for the slope of the
  land. With the real slope trees on steep land were nearly black; we write level land.

Approximations: rocks are simplified to boxes of a tenth of their size and at least 96 units,
the rest to a 24th and at least 48. See-through parts are left out when most of the texture is empty.

## Not done

- **Unknown:** lists with many mods. If base objects run out, the cells left without their
  distant objects are reported.
- **Unknown:** the course of a game: we assume distant objects do not follow what quests enable or disable.
- Worldspaces built one at a time into one folder share base objects: build all at once.
- The pictures of trees are the game's own.
- Mod Organizer's window has no switch for `--land-lod` yet.

## Other tools

[slowLODGen](https://github.com/slowpard/slowLODGen) `cb5f850` (no licence found: read for
facts, nothing copied) also merges by cell, from `_far` meshes that must exist, and hangs them on
a plugin of its own, whose place in the load order must not change.
