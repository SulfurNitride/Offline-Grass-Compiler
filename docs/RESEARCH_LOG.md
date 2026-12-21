# Research log

## 2026-12-21 - NGIO 2.3 reads archived caches only in cache-only mode

**Confirmed** (user, in game): with the plugin's packed output and only a
`.txt` note in `Grass/`, NGIO still showed its missing-cache message. The
installed NGIO-NG is **2.3.1** (DLL file version), not the `cae68b6` source
read before. **Confirmed** (source, NGIO-NG `519649f`, the 2.3.0 tree
before the 2.3.2 bump `d04b10c`; same code at `7027f2c`):

- `src/Main.cpp:84`: the message shows when `GrassCacheIndex::Empty()`;
  `src/DistantGrass.cpp` `GrassCacheIndex::Scan/AddFile` index only loose
  `Data/Grass/<world>x<X>y<Y>.cgid` names. Other files do not count.
- `Only-load-from-cache = true` (`src/Hooks.cpp:586`): cells in range load
  through `CacheOnlyCells::Load` → `AddCellGrassFromFile`, the game's own
  loader, without the index, so archives work. This is the user's setting,
  which explains the earlier test.
- Off: whether a cell uses its cache comes from the index
  (`DistantGrass.cpp:299/346/827/833`, `GrassPatchCreation.cpp:391`).
  **Inference:** packed caches are then ignored and NGIO builds the grass
  in game; distant cells get LOD only. In `7027f2c`,
  `GrassPatchCreation::UsesCache` also reads archives for loaded cells when
  `Load-from-BSA` is on; distant cells still use the index.

Change: the packed mod keeps an empty marker
`OfflineGrassCompilerPackedx0000y0000.cgid` (indexed as world
`offlinegrasscompilerpacked`, which no worldspace is, so never loaded); the
plugin advises against packing when `Only-load-from-cache` is off.
**Hypothesis:** the marker stops the message; to check in game.

## 2026-12-21 - NGIO loads grass caches from a BSA, extended distance included

**Confirmed** (in game, Frostbound, user's test): the Frostbound Match NGIO
cache packed by bsa-ba2-tool 0.0.4 into a BSA beside an empty ESL plugin,
loose `Offline Grass Cache` disabled, NGIO `Extend-grass-distance = true`
and `Overwrite-grass-distance = 40000`: grass showed from Riverwood almost
to Whiterun, so caches for cells outside the loaded grid are read from the
archive. This refutes the earlier **inference** from NGIO-NG
`DistantGrass.cpp:18-38` (`checkHasFile` uses `std::filesystem::exists`)
that distant cells would lose their grass. **Confirmed:** with
`Load-from-BSA = false` NGIO showed its "grass cache missing" message at
the main menu; NGIO-NG `cae68b6` `src/Main.cpp:33` shows it only when
`data/grass` is missing or empty, so a note file there suppresses it
(**Inference**, refuted the same day for the installed NGIO 2.3.1; see the
entry above). Archive checked offline: our own
BSA reader reads back all 7,371 files identical to the loose ones; the
Linux and Windows (Wine) builds of the packer write byte-identical archives.

## 2026-12-21 - A user's grass model the compiler cannot read

**Confirmed** (user report, 974 plugins, Match NGIO): the build stopped at
`skyrim.esm:048749` (`RockGrass01`). The winning `RockGrass01.nif` from an
unknown mod failed the NIF header check: either fewer than 2 blocks, more
than 1,048,576 blocks, or a header cut short. **Hypothesis:** the engine
skips such a model as it skips a missing one. Plan in
[the experiment](experiments/E-unreadable-grass-model.md).

## 2026-12-21 - First per-step timing from a Windows user

**Confirmed** (the user's report, test2 build, 11 plugins, Match Vanilla):
compiler 16.8 s, of which writing 7,610 files took 12.1 s (writing and
checking 8.19 s in parallel, publishing 3.07 s, slowest file 0.46 s); all
other steps 4.7 s together, as fast as Linux. **Inference:** antivirus
real-time scanning of each new file. **Hypothesis**, to test with the
output folder excluded from Defender: writing drops to about 1 s. The user
confirmed the run was on Windows (2026-12-21).

## 2026-12-20 - Where the Windows build's write time goes under Wine

**Confirmed** (new per-step timing, Frostbound, Match Vanilla, Windows build
under Wine 11.23): the write step's 5.7 s is 1.15 s writing and checking the
temporary files (in parallel) and 4.4 s publishing them (renaming each into
the Grass folder, in order); on Linux the two are 0.13 s and 0.10 s.
**Inference:** what is left of the Wine slowdown is the rename into a large
folder. Native Windows: **Unknown** until a tester's run reports its steps.

## 2026-12-20 - One directory lookup per file under Wine

**Confirmed** (runs under Wine 11.23, output on the btrfs disk, old and new
Windows builds back to back): with temporary files in a staging folder and
no separate destination lookups in create-new mode, writing takes Frostbound
14.9 s to 5.6 s and the 1,135-plugin list 62.7 s to 20.5 s (runs 22.3 s to
12.8 s and 84.2 s to 42.2 s). Byte-identical output to the old build and to
Linux (Frostbound Improved `1f282eb7518301e8`, large list
`efa23df2b138fbfb`); Linux Match Vanilla, Match NGIO, grass cliffs and
Improved hashes unchanged; no staging folder left behind. **Inference:**
the remaining time is the rename's lookup of the new name, one per file.

## 2026-12-20 - Windows build under Wine: identical output, slow writes

**Confirmed** (runs, Windows build cross-compiled with clang-cl, Wine
11.23, against the Linux build): Frostbound Match Vanilla
`e2b2183c5ef6fdad`, Match NGIO `b61a8e92213ebe3f`, Match NGIO with grass
cliffs `d9dd227e855587c4`, Improved `1f282eb7518301e8`, and the 1,135-plugin
list Improved `efa23df2b138fbfb`: byte-identical on both. The one-leaf
difference of 2026-12-19 is gone. Before the tie fix, Improved differed in
9 Frostbound leaves: a solid-above ray through the shared edge of two
coplanar triangles facing opposite ways (instance 114485, pieces 357/358,
identical fraction 0.0433579236) kept a different piece on each platform,
because `std::nth_element` (model tree build) orders equal keys differently
in libstdc++ and the MSVC STL. Both builds are deterministic run to run.
New Linux Improved hashes: Frostbound `1f282eb7518301e8`, vanilla
`eb941234860ca5ae`, large list `efa23df2b138fbfb`.

**Confirmed** (timing under Wine): Frostbound 18-19 s per mode (Linux
3.3-4.0 s), of which writing is 11.7 s; the large list 72.5 s with 50.8 s of
writing (Linux 11.3 s, 0.8 s). The cost per written file rises linearly
with the files already in the folder (0.2 ms at 500 to 1.7 ms at 7,000
publications), so total write time grows with the square of the file
count. Removing `MOVEFILE_WRITE_THROUGH` or the per-file directory-chain
check changed little. **Inference:** Wine resolves each lookup or creation
of a not-yet-existing name by scanning the directory case-insensitively;
each file makes several such lookups (destination checks at staging and at
publishing, temporary-file creation, the rename). **Unknown:** time on
native Windows (NTFS has no such scan).

## 2026-12-20 - Visual meshes (#7) built and measured

**Confirmed** (decoder against nifly 965a1da1be7bff145b7b3435def5c04d6e8c8cce,
`research/tools/nifly-shape-report`; NIFs of every model without usable
collision, written by `OGC_VISUAL_DUMP`: Frostbound 901, 1,135-plugin list
1,298, all "no collision", none undecodable): per (file, block), the same
shapes, shape types, shader blocks, shader flags, alpha flags and
thresholds, vertex and triangle counts and bounds within 0.05 units for
every shape both read (2,724 and 3,838). Differences are reporting only
(nifly prints shader type 1 for non-lighting shaders; skinned shapes are not
read). Seven shapes nifly lists are only extra roots in the footer, placed
by no node (`Effects\FXrapidsBig01.nif` 6, also `FireSpitCooking`,
`LineHanging02`, a High Hrothgar tower mod with 28): reported as
`not-read <extra root>`, not used. One mod NIF
(`winterholdrubblewood02.nif`) has BSXFlags as its only root, so its scene
is not reached, the same as for its collision. **Unknown:** whether the game
draws shapes that only extra roots reach.

**Confirmed** (shapes by verdict, large list): solid 1,282, effect shader
1,374, alpha test 730, no shader 167, skinned 151, alpha blend 99, water
23, decal 11, tree animation 1. Solid triangles: 396 models, 901,350
triangles, 26,075 instances (Frostbound 187 models, 232,227 triangles,
7,861 instances).

**Confirmed** (closedness and winding, `offline_visual_shape_report`):
driftwood, branch piles and forest debris have 96-100% of edges shared by
exactly two triangles and positive signed volume. City LOD meshes
(`WR*DistrictTerrainLOD`, `MrkCityLandscapeLOD`, Windhelm `*LOD02`) have
negative volume (wound inward) and 78-95% paired edges; `Markers\BlackPlane01`
is a flat plane. A first build that used every visual mesh for "inside a
solid" removed grass hundreds of units under such sheets (slices of
`BlackPlane01` and `WRWindDistrictTerrainLOD` samples): 393 / 1,173 /
18,057 "inside" removals on Frostbound / vanilla / large list. With only
closed, outward meshes (>= 95% paired edges, positive volume) used for
"inside": 0 / 2 / 494. Of 396 large-list solid models 164 are closed.

**Confirmed** (runs, removals added by visual meshes, against Match NGIO's
decision): Frostbound 4,391 (own space 3,179, footprint 1,212), vanilla
3,157 (3,009 / 146 / inside 2), large list 42,101 (31,883 / 9,724 / 494).
Top objects: `ReachBranchPile01/02`, `CoastDriftWood01-03`, `TreeAspen04`
(trunk, no collision), Nature of the Wild Lands branches and forest debris,
`conifer_young_cluster01/02`, and the Whiterun district terrain LOD sheets
(grass buried in the LOD ground, slices). Match NGIO unchanged (Frostbound
`b61a8e92213ebe3f`, large list `58224ce41d477acd`);
`--improved-no-visual` reproduces the previous Improved caches
(`8ded4459bdd9e61a`, `64b5580bfb09c9cd`). Improved with visual meshes:
`687f801ddcc5ddb8`, vanilla `7f884e2069229a98`, large list
`aa0b1f435c0298d5`. Time on the large list 10.4 s (scene build 4.1 s in the
background, +0.2 s); Frostbound 3.9 s.

## 2026-12-20 - What #7 (visual meshes) would cover

**Confirmed** (earlier `OGC_IMPROVED_AUDIT` runs, OBND boxes of references
without usable collision; kept grass whose space touches such a box):
Frostbound 6,190,114, vanilla 10,539,946, 1,135-plugin list 25,841,031. The
top 200 objects hold 99.8-100% of it. By model path they are almost all
effects and sky: `FXDweSteam01`, falling and blowing snow, drips, mist and
fog volumes, `Sky\CloudDistant*`, markers. With `Effects\`, `Sky\`,
`Markers\`, `Magic\`, `Water\` and fog/cloud/marker names removed, 64
(Frostbound) and 59 (large list) of the 200 remain, with 58,486 and 308,267
box touches: mostly shrubs, bushes, ferns and thickets (left alone by ADR
0125), window glow cards and river effect meshes (not solid), and a few
solid wooden objects: `ReachBranchPile01/02`, `CoastDriftWood01-03`.

**Inference:** visual meshes would change little grass if effects, alpha
foliage and glow cards are excluded: the solid remainder is driftwood and
branch piles, and boxes overstate their triangles. Radium
(`/home/luke/Documents/Radium`, `src/nif_context/nifly_bridge.cpp`) reads
per shape the shader block, shader type and flags and the NiAlphaProperty,
the fields needed to exclude effect, alpha-tested and glow shapes;
this project's `NifGeometry` reads `BSTriShape`/`NiTriShape` triangles but
skips shader and alpha references. Radium's full-profile audit read 62,722
NIFs with no failures (`audit-output/red-face-nif-audit.json`, 38 s for the
whole audit).

## 2026-12-20 - Parallel staging of cache writes

**Confirmed** (runs): byte-identical caches for Match NGIO and `--improved`
on Frostbound and the 1,135-plugin list. Write phase 2.47 s to 0.80 s on the
large list (total 10.4 s to 8.5 s Match NGIO, 12.0 s to 10.2 s Improved);
Frostbound 0.54 s to 0.24 s. Mid-write failure check (scratch script,
Frostbound, `--replace-existing`): a cache leaf replaced by a directory after
the write stage began, at file 7,340 of 7,371 and at the last file. Both runs
published every earlier file, failed at that file with exit 1, and left no
temporary files. A directory planted before the run is refused earlier, by
the output preflight.

## 2026-12-20 - Phase times on the 1,135-plugin list

**Confirmed** (`phase-times` event, one run each, Linux native; runs vary by
about a second, and doubled when the machine was busy):

| Phase | Match NGIO | `--improved` |
| --- | ---: | ---: |
| startup (archive listing) | 0.57 | 0.58 |
| scan | 0.19 | 0.18 |
| resolve + index records | 0.60 | 0.55 |
| plan cells | 1.61 | 1.58 |
| NGIO schedule | 1.25 | 1.23 |
| wait for object scene | 0.55 | 0.70 |
| place cells (grass + checks) | 2.29 | 4.03 |
| task grid + assemble | 0.98 | 1.00 |
| write 16,066 files | 2.47 | 2.32 |
| summary | 0.40 | 0.40 |
| total | 10.36 | 12.01 |

The object scene builds in the background in 4.0 s, during planning.
Improved's extra placement time, by skipping one check at a time (research
switch, not kept): upward solid ray 1.2 s, footprint 0.2 s, trunks 0.2 s;
with all three skipped placement takes 2.24 s, as Match NGIO. Most grass has
nothing above, so a nearest-hit ray saves little (0.1 s). Writing is
sequential, with a read-back, decode and two re-encodes per file.

## 2026-12-20 - Improved changes 2 and 3 measured and slice-checked

- Footprint (quarter width) and tree trunks (layer 9) built into
  `--improved`; audit and `OGC_IMPROVED_SAMPLES` runs on Frostbound, vanilla
  and the 1,135-plugin list; half-width comparison runs. Details and counts
  in E-improved-mode-audit, "Change 2 and 3".
- First footprint version hit buried rocks (seen in slices); fixed by keeping
  the capsule inside the grass's span. Match NGIO hashes unchanged.

## 2026-12-20 - Improved change 1 measured and slice-checked

**Confirmed (runs):** see FINDINGS 2026-12-20 and
[E-improved-mode-audit](experiments/E-improved-mode-audit.md), "Change 1".
Slices of 16 + 16 random Frostbound samples: removed grass lies under
up-facing mountain surfaces or floors inside walls; kept grass lies under
closed shapes with a down-facing underside.

## 2026-12-20 - Improved mode audit on three load orders

**Confirmed (runs):** `OGC_IMPROVED_AUDIT` classifies every Match NGIO check
without changing output (all caches byte-identical with it on and off; the
1,135-plugin output with it off matches the stored `bench/ngio` benchmark).
Results, causes and method:
[E-improved-mode-audit](experiments/E-improved-mode-audit.md). Largest
effects: footprint clipping at the grass's full OBND half-span (830,215
Frostbound checks, 7.9% of what NGIO keeps), buried grass (314,497), grass
in tree trunks and non-collidable shrubs on layers 9 and 15 (170,965 at
NGIO's radius). Objects without collision are almost all effects, sky and
markers; the rest are shrubs.

## 2026-12-20 - Seasons of Skyrim and grass caches (source review)

**Confirmed (source, Seasons of Skyrim `09d30b121a21ef0cf6b322ca9b84a0337b1bbe64`):**
the plugin changes grass in two ways, both at runtime:

- `include/LandscapeSwap.h` (namespace `Grass`) replaces the engine's
  land-texture grass-list getter (`RELOCATION_ID(18414, 18845)`) so a
  texture returns its seasonal swap's grass list (for example snow grass in
  winter). Swaps come from `Data/Seasons/*_<SUFFIX>.ini` form-swap files and,
  for winter, from snow variants generated from each texture's material
  (`src/FormSwapMap.cpp:3-90`, hard-coded Skyrim.esm texture FormIDs).
- `include/FormSwap.h` swaps a reference's base object when its model is
  queued (`ModelLoader::QueueReference`, `RELOCATION_ID(12910, 13057)+0x3E`),
  so statics, trees, activators, furniture, movable statics and flora can
  change model, and with it collision.

The season follows the in-game month (`src/SeasonManager.cpp:20-45`) or a
permanent-season setting (`include/Seasons.h:16-24`), per valid worldspace.

**Confirmed (source, NGIO-NG `7027f2cfd0abffaa60e913bf6a05c3b7913dbc55`,
2026-12-18, and `0173e22`):** NGIO knows about the seasonal grass-list
getter (`include/GrassControl/Engine.h:5`) but keeps one cache file per
cell, `Grass\<world>x<x>y<y>.cgid` (`src/Hooks.cpp:849-870`), with no
season in the name.

**Inference:** with caches loaded (`Only-load-from-cache`), grass types are
whatever was compiled, so Seasons' seasonal grass does not change with the
season. Season-specific caches would need a loader that picks a file by
season; NGIO has none.

## 2026-12-19 - Caches without NGIO

**Confirmed:** one Frostbound launch with NGIO disabled, the engine's
loader enabled (`bAllowLoadGrass=1`) and grass creation off
(`bAllowCreateGrass=0`) showed no grass anywhere, so the compiler's caches
were not loaded. The profile was restored from backups afterwards.

## 2026-12-19 - Where the compiler's peak memory goes

**Confirmed (1,135-plugin test load order, RSS sampled by stage):** memory
reaches its peak (6.6 GB, Match Vanilla) at the end of the placement pass
and stays flat. The plugins and land take about 1.5 GB; the rest is the
held placement results: 16.4 million parameter batches (5.3 million empty)
of 96 bytes each (a `FormKey` with a `std::string` per batch), plus 2.1 GB of
packed words in 2.6 GB of vector capacity. Packing each result right after
placement lowers the peak to 4.1 GB with byte-identical output. The
remaining peak is mostly the packed words of every cell, held because
assembly needs the grass-model catalog, which is built from the grass types
all cells use.

## 2026-12-19 - Benchmark on a 1,135-plugin test load order

**Confirmed (this host, 16 threads, Linux build at the cliffs-normal
commit):** arguments generated by the MO2 plugin's input gathering (1,135
plugins, 698 asset sources, 18 settings files; NGIO INI with
Extend-grass-count and grass cliffs on).

| Mode | Wall | CPU (user) | Peak RSS | Caches |
|---|---|---|---|---|
| Match Vanilla | 13.5 s | 56.7 s | 6.6 GB | 16,066 |
| Match NGIO | 13.5 s | 70.5 s | 7.0 GB | 16,066 |
| Match NGIO + cliffs | 16.3 s | 80.1 s | 6.9 GB | 16,066 |

No failed or blocked cells. Reported, not silently dropped: 12 missing
collision assets, 95 `bhkSPCollisionObject` (unsupported), 143,008
references without collision, 7 missing grass models; 267,522 cliff
relocations. Memory, not time, is the limit: the 56 million placed
instances (1.8 GB payload) are held until output. No engine comparison on
this load order (NGIO is not run on it).

## 2026-12-19 - First divergence in the remaining cliffs-mode misses

With NGIO's logged normals substituted (4,702 of 4,921), 200 stable leaves
still differ; first divergence against run C's logs (**Confirmed**):

| Cells | First difference |
|---|---|
| 115 | no cliff moves on either side; capsule hit sets differ (the cliffs-off gap) |
| 17 | same cliff moves; hit sets differ |
| 20 | NGIO moves grass at x, y positions the compiler never generates |
| 31 | NGIO moves grass the compiler checks but does not move (12 support-far, 6 support-nothing, 5 slope, 7 no cliff hit, 1 up-not-cliff) |
| 16 | the compiler moves grass NGIO does not (14 of them NGIO also hit) |

The 20 "never generated" cells hold 360 such NGIO moves; 336 of those
positions are absent from cliffs-off run A too, so grass cliffs create them.
In 12 of the 20 cells they start after the cell's first cliff move.
**Hypothesis:** a cliff move changes engine state that later placements
read (in the cell, or carried to later cells through the shared
`GrassParam`), so the cell's later positions shift.

## 2026-12-19 - Havok's body order and float normals for grass cliffs

**Inference (runs C, C2 logs):** joining each check where a capsule touches
a cliff and an object with NGIO's first "detected hit" form, a model of the
hkpAabbPhantom overlap list (per-cell list, swap removal, newest first, new
pairs in hkp3AxisSweep order, 14-unit margin) agrees in 8,537 of 8,844
checks; the best fixed rule agreed in 5,293 of 7,249.

**Confirmed (oracle):** substituting NGIO's logged normal and height for
each moved grass lifts the stable-leaf score from 4,604 to 4,702; the
height alone is worth 5 leaves.

**Inference (fits to 61,073 joined moves):** exact normals rise from 233
(double precision) to 50,765 with Havok's float compressed-mesh decode,
`rsqrtss`-plus-Newton normalization, odd strip triangles starting at strip
vertex i + 2, and a body rotation built from the engine's sin/cos
(ADR-0027) and passed through `hkQuaternion::set(hkRotation)` and
`hkRotation::set(hkQuaternion)`. A float matrix from the quaternion for the
chunk transform, a normalized quaternion, and quaternions built directly
from Euler angles all fit worse. With these defaults the score is 4,686 of
4,921 against both C and C2. Linux and Windows builds agree on all 7,371
leaves; ctest (65) and the plugin test pass.

## 2026-12-19 - Run C2 and the restart radius

**Confirmed (run C2):** a second cliffs run, restarts after Tamriel(-21,-11)
and Tamriel(9,-36), 7,371 leaves; it agrees with C on 4,921. Scoring per
launch showed launch 2 of C at 68% with the derived radius 8.775 and 92%
with 7.425. NGIO's launch-2 log starts hitting in Tamriel(-18,-8), the
bottom-left cell of the grid centred on Tamriel(-16,-6), and its first check
there gives 7.425. Visiting the grid from the bottom left fixes C and C2
(4,576 of 4,921 each) and leaves A and A2 unchanged.

## 2026-12-19 - Runs E (Extend-grass-count) and C (grass cliffs)

**Confirmed (run E):** Frostbound with NGIO's ray cast off and
`Extend-grass-count=true`, 3 launches, 7,371 leaves, plus a `.fail` marker
for Tamriel(49,-1), a cell neither the engine nor the compiler writes a
cache for. No leaf has a duplicated grass
type, and `--ngio-extend-grass-count` output equals the plain Match Vanilla
output on this load order. Match Vanilla matches 6,561 of 6,561 leaves that
E and the two 2026-12-18 engine runs agree on. The duplicate-type rule
itself is not exercised by Frostbound.

**Confirmed (run C):** Frostbound with ray cast and grass cliffs on
(NGIO's default cliff list), 3 launches, restarts after Tamriel(-16,-11) and
Tamriel(14,-36). Where NGIO and the compiler both move a grass onto a cliff
(39,397 positions), 39,163 heights agree. Leaf scores and the open
questions are in [the experiment](experiments/ngio-grass-cliffs.md).
**Confirmed (runs):** runs A and A2 (identical settings) differ in 2,140
leaves, so a single run cannot score cliffs; a second cliffs run is needed.


## 2026-12-19 - NGIO-NG 0173e22 grass-cliff flow, read from source

**Confirmed (source):** the patch at `src/Hooks.cpp:215-330` calls
`CanPlaceGrass`; when a capsule hit was on a cliff form it calls
`CreateGrassCliff` (`src/RaycastHelper.cpp:679-826`). That casts a ray 600
units up, takes the highest hit on a cliff form, checks the grass's slope
limits against the negated hit normal, then casts four vertical support rays
(at the grass bounds' half-width plus 40, or 80; 30 units each way, 80 for
steep `*_NGIO.ini` cliffs). Every support ray must hit a cliff form or land
within 20 units. On success the grass moves to the cliff's height and
normal, and the shared `GrassParam` gets `fitsToSlope = true`. On failure
`falseCliff` is set and `CanPlaceGrass` runs again ignoring cliff hits.
**Confirmed (source):** with `Ray-cast-enabled` off and cliffs on,
`CanPlaceGrassWrapper` never writes `hitCliff`, and the patch tests an
uninitialised stack byte (`byte[rsp+0x40]`), so that combination is
**Unknown** at runtime. Implementing cliffs needs ray casts with hit normals
against the collision scene; the capsule test is overlap-only.


## 2026-12-19 - NGIO-NG 0173e22 ray-cast settings, read from source

**Confirmed (source, NGIO-NG `0173e22`):**

- `src/Config.cpp:43-81`: `[RayCastConfig]` is read before `[GrassConfig]`;
  `Ray-cast-mode` goes into `EnsureMaxGrassTypesPerTextureSetting` (line 70),
  so `RayCastMode` stays 1 (capsule) and an INI without
  `Ensure-max-grass-types-setting` takes the mode's value there. FasterNGIO's
  README reports the same.
- SimpleIni `GetBoolValue` is true for t/T/y/Y/1/"on" and otherwise false
  (NGIO passes no default); `GetDoubleValue` gives 0 for an empty value or
  one with trailing text, so an inline comment after a number reads as 0.
- `src/Util.cpp:257-410` `CachedFormList::TryParse`: entries split on `;`
  and not trimmed; the ID must be all hex before a leading `fe`/`0x` is
  removed (so `0x...` is rejected); full plugins mask to 24 bits, light ones
  to 12; the form must exist. A later entry with the same local ID from a
  later-loaded plugin erases the earlier form while iterating (undefined
  behaviour) but `Contains` uses `Ids`, which keeps both; one from an
  earlier-loaded plugin is skipped.
- `src/RaycastHelper.cpp:491-503`: layers split on space, comma, tab and
  `+`; `std::stoi` each; 0..63 kept.
- `src/RaycastHelper.cpp:545-551`: an ignored grass returns before the
  phantom cast, so it neither checks nor sets the capsule radius.
  `:66-121`: ignored bases are dropped per hit after the layer mask.
- `:321-339`: a positive `Ray-cast-width` fixes the radius at half of it.

**Confirmed (run, Frostbound):** see the
[ray-cast settings experiment](experiments/ngio-ray-cast-settings.md):
defaults unchanged (7,371 of 7,371 leaves), empty layers equal Match
Vanilla, and the INI's double 0.3 gives the same output as `0.3f`.


## 2026-12-19 - The Linux/Windows leaf: a segment-triangle bug, not rounding alone

**Confirmed (trace, `OGC_NGIO_TRACE_CELL=-9,4`):** both builds check the same
positions in Tamriel(-9,4); the first different result is at
(-35072, 17136, -6417): Linux clear, Windows a hit on Skyrim.esm 0C5048
triangle 60. The reference's rotation differs by one or two ulps between
the builds (glibc and MSVC sin/cos); model points are identical.
**Confirmed (offline repro, double-precision check):** the capsule axis
crosses the triangle's face in both builds (true distance 0). Moving the
axis by 0.01 units flipped the old routine between 17.17 and 0, because it
required the computed crossing point within 1e-6 squared of the triangle.
**Confirmed (run):** with a sign-based pierce test, Linux and Windows
object-aware output is identical; three-run stable leaves 4,286 to 4,301 of
4,424 (97.22%), A/A2 stable 95.96% to 96.43%; no leaf lost. Supersedes the
rounding hypothesis in the entry below.

## 2026-12-19 - Compile time profile, and one Linux/Windows difference

**Confirmed (measurement, Frostbound, 16 threads):** before this change an
object-aware compile took 8.0 s at 3.2 cores on average. The serial stretches
were the scene build (about 3.3 s, model decode alone 1.48 s on one thread
because a thread count of 0 meant one worker), hashing Skyrim.esm (0.62 s),
cell planning (1.04 s), placement summaries (0.40 s) and file publication
(0.58 s). After the change: 4.7-4.9 s; Match Vanilla 4.2 s. Still serial:
cell planning (now overlapped by the scene build, which is the longer of the
two at about 1.9 s), file publication, and the final summary.
**Confirmed (run):** the Windows build of `72c719a` under Wine and the Linux
build differ in one object-aware leaf of 7,371, Tamriel(-9,4): 3,314
instances against 3,312, first at `type[0].patch[1].instance[51]`. This
change gives the same Windows output as `72c719a`, so the difference is older.
**Hypothesis:** two borderline capsule checks round differently between the
MSVC and glibc maths libraries (sin/cos in reference rotations, sqrt in
GJK). **Inference:** engine-matching leaves are unaffected, as they do not
use the object scene.

## 2026-12-19 - NGIO's sweep crashes at fixed centres, even on vanilla

**Confirmed (runs):** every Frostbound sweep crashes in render culling
(`BSCullingProcess::SubmitCullResults`, `BSJobs` job threads) right after
NGIO moves to Tamriel(-16,-36) and Tamriel(14,-36), after jumping from the
top row of the world. The earlier five-master sweeps restarted at the same
centres (they had no crash logger, so the restarts were not labelled as
crashes). A resumed launch reproduces the second crash with every mod plugin
removed, without lodlite LOD, and without SSE Engine Fixes. Inference: an
engine race during NGIO's long jumps under Proton, independent of the load
order. Not pursued further: changing it would change NGIO or the engine.
**Confirmed (run B1):** a third reference run (lodlite LOD left out, which
cannot affect grass) restarted at the same two centres. A vs B1 agree on
66.45% of leaves; A, A2 and B1 together on 4,424 (60.02%).
**Confirmed (measurement):** with `--ngio-restart-after` at those centres the
derived radii equal the per-launch fits, and object-aware matches 96.88% of
the three-run stable leaves (95.96% of the A/A2 ones).

## 2026-12-19 - NGIO's world order and the derived radius

**Confirmed (source, `0173e22` `src/GidFileCache.cpp:388-409, 435-440`):**
NGIO queues every WRLD from `TESDataHandler::GetFormArray<TESWorldSpace>()`
and runs the queue from the back. Run A's logged order (DLC2ApocryphaWorld,
DLC2SolstheimWorld, the Dawnguard worlds, then Skyrim.esm's in reverse,
Tamriel last) is reverse definition order (**Confirmed**, run A log).
**Confirmed (source, `src/RaycastHelper.cpp:321-339`,
`include/GrassControl/Config.h:29`):** radius = max(|dX|, |dY|) / 4 x 0.3f,
or 20 x 0.3f when an X bound is 0.
**Confirmed (measurement):** the object-aware pre-pass derives 7.425 at
DLC2SolstheimWorld(-2,-2) on Frostbound, the launch-1 radius fitted earlier.
With it alone, stable leaves of launch-1 worlds match 1,306 of 1,319; worlds
the reference runs split over later launches (different radii) do not.
**Unknown:** a single-launch NGIO reference to measure the whole run.

## 2026-12-19 - Large references and a GJK degeneracy

**Confirmed (measurement):** for objects one ring outside the visit's 5×5
grid, large references (own-cell RNAM entry) are present for 17,296 of 17,313
hit checks; other references for 1,108 of 2,808. Keeping objects outside the
grid only when persistent or a large reference within 5 cells cuts false hits
from 2,483 to 785 (misses 197 → 198). A 3-cell large window adds 20 misses,
4 adds 5, 7 changes nothing; 5 matches the default `uLargeRefLODGridSize` 11
(Inference).
**Confirmed (measurement):** capsule depth 5 is right: depth 0 gives 38,107
misses. Reference rotation `R_x(-x) R_y(-y) R_z(-z)` is right: every other
order or sign tried gives over 150,000 errors.
**Confirmed (exact geometry, then unit test):** of the 785 false hits, 605
were more than 3 units deep. For `GiantCampfire01Off` (ref `0EA543`) an exact
hull distance separates NGIO's answers with 1 error where ours gave 17. Our
GJK called a flat tetrahedron (repeated hull points 0.07 units apart) a
contact. Fixed: false hits 785 → 218, misses 198 → 200 (99.995% of
7,748,404 checks).
**Confirmed (measurement):** object-aware Frostbound compile now matches 4,869
of 5,073 engine-stable leaves (95.98%) against both runs; 74.5% of all leaves
(A vs A2: 68.8%). Every one of the 204 missed stable leaves but 6 holds a
mispredicted labelled check.

## 2026-12-19 - Object-aware compile and tri-strip shapes

**Confirmed (measurement):** the 9 unsupported `bhkNiTriStripsShape` blocks
belong to models such as `TreePineForestUprooted01`, which caused 548 of 576
far misses. Their NiTriStripsData vertices are in game units (scale 1 fits best
of the scales tried, `OGC_NGIO_TRISTRIP_SCALE`). With them, check accuracy is 99.965% (2,483 false
hits, 197 misses of 7,748,404).
**Confirmed (measurement):** `--mode object-aware` with run A's three launch
radii reproduces 4,629 of the 5,073 engine-stable leaves (91.25%) against both
runs; over all 7,371 leaves it agrees with A on 70.1% and A2 on 70.55%, where
A and A2 agree on 68.8%. 455 of the 462 missed stable leaves hold at least one
mispredicted labelled check, so the remaining error is in the scene.
**Confirmed (measurement):** objects one ring outside the generating visit's
5×5 grid are present per (visit, object cell) group: 990 groups all present,
92 all absent, 95 mixed. Cells newly entering the 7×7 in that visit are
present 84% of the time, cells already in an earlier 7×7 95-97%. Presence does
not follow generation order within the visit. **Unknown:** the rule.

## 2026-12-19 - Tolerant collision scene scored per check

New research option `--ngio-check-eval` builds `NgioCollisionWorld` (every
exterior reference with a model, every Havok shape that decodes, Skyrim LE
stream-83 NIFs included) and scores it against the labelled checks.
**Confirmed:** the first label set was stale for child worldspaces;
relabelled (518,264 stable rejections). **Confirmed:** WhiterunWorld is
NoGrass and has no NGIO hits; NoGrass checks are skipped.
**Confirmed (disassembly of `0x140EC2D30` and `0x140B1EED0`; Address Library
ID 78799):** NGIO's capsule resize writes the wrong offset, so each process
keeps its first radius. Per-launch fits (7.43, 10.65, 8.78) equal NGIO's
formula for the first checked grass type of each launch (Inference, 3 of 3).
**Confirmed (measurement):** authored enable state removes 1,009 false hits.
Check accuracy: 99.59% → 99.945% (per-launch radius) → 99.958% (enable state).
Rotation `M * p` beats its transpose 10 to 1 in false hits.
**Unknown:** ring-3 object presence; largest single case is
`Skyrim.esm:0614C7` (730 checks).
Stage 1 output is unchanged (Frostbound 7,371 leaves byte-identical).

## 2026-12-18 - Near-cell TES path and replay at 99.8%

**Confirmed (disassembly):** `0x1402AAE30` (TES colour) blends three triangle
VCLR vertices with `fmodf(world, 128) / 128` weights in four flag cases;
`0x1402AA920` (TES height) uses the triangle-local position like the primary
path. Out-struct fields of `0x1402A9390`: `+0x18` quadrant, `+0x40..+0x48`
triangle vertices, `+0x4C` odd square, `+0x4D` alternate triangle.
**Confirmed (two engine runs):** placing corrupted candidates on a neighbour's
LAND only when the same NGIO visit first loaded that neighbour gives the best
match. A 9×9 search window, the TES colour and a coordinate fallback in the
replay lookup together raise stable-leaf agreement from 96.2% to 99.8% for
both runs. Neighbours from earlier visits, or from anywhere in the
current square, do worse. **Unknown:** a second run-to-run variation with no
logged hit.

## 2026-12-18 - NGIO reject register bug and replay oracle

**Confirmed (disassembly, GrassOracle register traces):** NGIO's reject jump
to `0x140203D1E` skips the engine's reload of `xmm7`, `xmm8` and `xmm11` and the
clearing of `edx`. The next density-passing candidate, any column started in
between, and (after a last-row reject) the next column's row count all use
the stale values. GrassOracle gained a skip-seam mode
(`GRASS_ORACLE_SKIP_SEAM=1`) that leaves `0x140203E74` to NGIO, plus a row-advance
hook at `0x140203D1E`. In it, a traced grid matched the replay on 23 of 24
leaves, so the hooks do not disturb NGIO.
**Confirmed:** with each run's own logged rejections replayed, the compiler's
register-level loop matches four of five single-cell engine traces draw for
draw.
**Confirmed:** two identical Frostbound ray-cast runs (A, A2) agree on 68.8%
of leaves; 558 cells diverge at a check that hit in one run only. The replay
matches 96.2–96.3% of the leaves the two runs agree on.
**Inference:** a corrupted candidate in a loaded neighbour cell takes the TES
height path; this accounts for about half of the remaining stable misses.
Details in [the experiment](experiments/E-ngio-raycast-reference.md).

## 2026-12-18 - Stage 2 audit: NGIO 1.6.4 ray cast and existing collision code

**Inference (strong):** the NGIO-NG 1.6.4 DLL used in every sweep matches
source commit `0173e22`, based on its version resource and on strings added
by `5000c3b`, renamed by `0173e22` and added by `036c73e`.
**Confirmed:** NGIO's reject path (patch at `0x140203E74`, reject target
`0x140203D1E`) skips the engine's scale draw at `0x140203EB0`. (Later the same
day: the engine's own rejects skip it too; the cascade comes from the
registers, see the entry above.)
**Confirmed:** on Frostbound, `--collision-scene-preflight` takes 14.7 s and
builds bodies for 3,109 of 331,780 references. 5,453 cells refuse because
owner geometry is not admitted by the exact-transform gates. Details in
[the experiment](experiments/E-ngio-raycast-reference.md).

## 2026-12-18 - LAND without height data

**Confirmed:** ID 18788 picks `-2048.0f` unless the CELL is exterior with a
worldspace, in which case ID 20483 walks `kUseLandData` parents and returns
DNAM land height `+0x210`. With a test plugin giving `BluePalaceWingWorld`'s
seven height-less LANDs grass (default 1024), all seven engine cells were
byte-identical to the compiler. Details in
[the experiment](experiments/E-missing-height-land.md).

## 2026-12-18 - Missing grass model

**Confirmed:** in ID `15372` a null shape for a parameter jumps past the
candidate routine to the next parameter (`0x140201910` to `0x140201B2F`). An
engine run with `ComplexGrassSnow.nif` hidden matched the compiler's skip in
Tamriel (13,23) exactly and in 452 of the 455 affected cells. Runs with
GrassOracle loaded disturb NGIO and are not usable for cache comparisons.
Details in [the experiment](experiments/E-missing-grass-model.md).

## 2026-12-18 - LE grass model counts

**Confirmed:** a GrassOracle hook at RVA `0x2047E3` (ID `15383`) logged the
shape the engine instances for each grass model. With two LE models placed in
the private sweep game, both appeared as `BSTriShape` with the triangle and
vertex counts of their `NiTriShapeData` (8/16 and 62/92). The stream-83 layout
was established by decoding all 24 local LE grass models to exact block sizes.
Frostbound and vanilla output are unchanged. Details in
[the experiment](experiments/E-LE-grass-geometry-counts.md).



## 2026-12-18 - Parallel compile parity

**Confirmed:** with the ADR 0123 changes, the Frostbound output is
byte-identical (`diff -r`) to `frostbound-candidate-first` on all 7,371
leaves. This holds in the default, `--threads 1` and `--self-check` modes.
The NDJSON report is unchanged apart from progress and timing fields. Vanilla
five-master output is byte-identical to `20261217-candidate-resolver` (7,610
leaves). `ctest` passes 63 of 64. The failing `offline_f284b_bootstrap_tests`
fails the same way without the change.

| Frostbound stage | Before | After |
|---|---|---|
| Settings, asset sources, plugin read | 0.8 s | 0.8 s |
| Scan | 0.6 s | 0.6 s |
| Plan, including the NGIO schedule | 9.7 s | 2.5 s |
| Assemble | 6.3 s | 0.3 s |
| Write | 6.0 s | 0.5 s |
| Reports | 0.2 s | 0.2 s |
| **Total** | **23.7 s** | **4.9 s** |

## 2026-12-18 - Engine-side trace of Tamriel (13,23)

**Method:** the GrassOracle Stage 1 hooks, rebuilt with
`GRASS_ORACLE_FIXTURE_CELL`, `GRASS_ORACLE_NO_FIXTURE`, `GRASS_ORACLE_TRACE_SEED`
and `GRASS_ORACLE_TRACE_LIMIT`. They were run through
`scripts/run-engine-cell-trace.sh` and in a full sweep. The builder image now
pairs clang 18.1 with MSVC STL 202503, so the build adds
`/D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH`.

**Confirmed:** four contexts produced our 11 instances, with every logged draw
and committed word equal to the compiler's:
- the direct cell-load fixture;
- NGIO resumed at (14,24);
- NGIO resumed at launch 4's first stop, with or without the hooks, and with
  or without that launch's earlier grass files;
- a full traced sweep.

Sweeps 1 and 2, whose crashes fell at the same points, wrote 14.

**Confirmed:** the three-run stable set has no mismatch (FINDINGS).

## 2026-12-18 - Tracing Tamriel (13,23)

- **Method:**
  1. Logged every candidate in the cell with a trace build.
  2. Added a search mode that drops quadrants 0 and 1 and burns k draws
     before quadrant 2.
  3. Simulated quadrants 0 and 1 offline from the cell's VTXT alpha and the
     seed-299 sequence. The simulator reproduces our 54 draws anchor by
     anchor.
- **Confirmed:** k = 61 reproduces all 14 engine instances, at every position.
  Without the drop, our quadrants 0 and 1 use 54 draws.
- **Inference:** the only model that fits is one accepted-but-unwritten
  candidate in quadrants 0 or 1 (5 possible candidates). Details are in
  FINDINGS.

## 2026-12-18 - Frostbound engine sweeps

**Confirmed:** under Wine, a stale `Plugins.txt` left by the game shadowed the
sweep's new lowercase `plugins.txt`, so every mod plugin loaded as inactive.
The game rewrote the file with no `*` entries. That capture (only masters and
Creation Club content, 7,610 leaves, the same names as vanilla) is kept as
`captures/private/20261218-engine-sweep-frostbound-plugins-inactive`. The
sweep now deletes every case variant first.

**Confirmed (Crash Logger):** without the modlist's SKSE plugins, the game
crashed while loading heads, at the player (`HairMaleNord01`), Dragonborn
Reavers and Redoran Guards (`BSStringPool::Release` in
`BSFaceGenModelExtraData`), and in Scaleform text display. With SSE Engine
Fixes and Crash Logger loaded, and the face, hair and loose-interface assets
left out, the sweep finished in 4 launches. Both runs had no failed cells.

**Confirmed:** across the two runs 6,745 of 6,746 stable single-document
leaves match the compiler, and no multi-document leaf has a stable difference.
**Unknown:** why `Tamrielx0013y0023` differs. See FINDINGS.

## 2026-12-18 - Frostbound: first full compile

**Confirmed (Frostbound plugin bytes):** `Merethic Grasslands.esp` has TES4
flag `0x200` and masters Skyrim, Update, Dawnguard and Dragonborn. Its LTEX
GNAM links are `0x04000xxx`, which is master position 4, the plugin itself.
This refutes F-034's separated full and light master lists for file data. In
Skyrim SE plugin files, light status does not change the MAST index. Only
runtime FormIDs use `0xFE`.

**Confirmed (Frostbound archive):** `UHDAP - MusicHQ.bsa` declares a
file-name block of 11,632 bytes, but its 263 names use 7,657. The game loads
this archive, so the reader accepts the unused tail.

**Confirmed:** Frostbound's Soul Cairn LANDs `00C0D9`, `00C143`, `00C0CD` and
`00C0CE` are still Dawnguard's records without VHGT. Only the CELL or WRLD
winner moved to a later plugin.

**Inference:** the profile's `Merethic Grasslands.ini` plugin INI loads after
`Skyrim.ini`. It sets `iMinGrassSize=65` and `iMaxGrassTypesPerTexure=11`,
overriding the profile's 40 and 15. The compiler reads the INIs in that order.
The engine sweep will confirm it.

## 2026-12-18 - Multi-document leaves, Fixed Dimensions worlds, duplicate LAND

**Confirmed (corpus and NGIO-NG `dfe8d34` `src/GidFileCache.cpp:479-600`):**
the engine appends one CGID document to a leaf each time it generates the
cell. The two runs agree on the document count of all 200 multi-document
leaves. NGIO's logged centres predict that count exactly:

- **Ordinary worlds:** the count is the number of centres whose 5x5 square
  covers the cell. This fits all 7,505 leaves outside Fixed Dimensions
  worlds.
- **Fixed Dimensions worlds** (`0x40`, all 13 such worlds with grass): every
  leaf has one document per logged centre. Every leaf lies in the 5x5 square
  around `WCTR`, even when the centre is far away, for example KatariahWorld
  `WCTR` (-11,27) with centres (-11,25), (-11,29) and (0,0).

The engine's leaf set in those worlds is exactly the square around `WCTR`.
This removes the 61 extra leaves in KatariahWorld and FallowstoneCaveWorldEnd.

**Confirmed (logged centre order):** in a Fixed Dimensions world, NGIO's cell
lookup (ID 20460) also returns grid cells around `WCTR` that have no CELL
record. It does so only after the first visit. Examples are
EastEmpireWarehouse (-2,3), FrostmereCryptWorld (-2,2) and (-2,-1),
KarthspireRedoubtWorld (34,2) and (30,1), and LabyrinthianWorld04 (-7,7) and
(-4,7). Before the first visit the lookup does not return them:
LabyrinthianWorld03, BlindCliffCaveWorld and LabyrinthianMazeWorld start at a
real CELL. With this rule, the simulator reproduces NGIO's logged centres in
exact order for all 49 worldspaces.

**Confirmed (corpus):** per document, all 169 multi-document leaves on which
the two runs agree match the compiler. In each of the 31 others, the document
that differs from ours also differs between the two engine runs, so it is the
engine's own non-repeatability.

**Inference:** at a CELL with two LANDs, the engine uses the LAND from the
latest-loaded plugin. Tamriel (-44,37) uses Dawnguard `222222`, not
Skyrim.esm `0028DF`. It is the only non-empty case, and with the rule it
matches.

## 2026-12-18 - Density sample float order closes the last three leaves

**Confirmed (0x203A66-0x203B22, decrypted `.text`):** the candidate loop
samples the 3x3 density grid as follows:

- `sx = (2 / dim) * (i + 0.5)` and `sy = (2 / dim) * (j + 0.5)`, with
  `fx = sx - trunc(sx)` and the same for `fy`;
- `row0 = (1 - fx) * d[k] + d[k+1] * fx`, then `row0 *= 1 - fy`;
- `row1 = (1 - fx) * d[k+3] + d[k+4] * fx`, then `row1 *= fy`;
- the threshold is `trunc((row0 + row1) * 32768)`. The candidate passes when
  `Draw(0x7FFF) < threshold`.

The compiler used `std::lerp`, which rounds differently.

**Confirmed (trace and corpus):** take Tamriel (-9,28), anchor 147,
RockGrassWater01, 8x8 grid, column 4 row 3. Density cells are
`20 * 0.01F = 0.199999988`, and the density draw is 1535. The `std::lerp`
threshold is exactly 1536, so the candidate passed. The engine's order gives
0.0468749963 and a threshold of 1535, so the engine rejects it. The engine then
accepts row 7 with the shifted draws. The total draw count is unchanged, so the
neighbours stayed in sync and only one instance differed. This earlier looked
like an unexplained relocation.

The earlier forced reject was placed after the position draws, which is why it
desynced. Tamriel (23,-16) and DLC2SolstheimWorld (17,2) were the same
borderline flip.

**Confirmed:** with the fix, stable-leaf parity is 6,747 / 6,747, and Tamriel is
5,078 / 5,078. The unrelated classes are unchanged:

- 1 reference-only leaf;
- 61 candidate-only leaves (Fixed Dimensions worlds);
- 9 stable undecodable leaves;
- 191 multi-document leaves.

**Confirmed (NGIO-NG source):** the 1.6.4 tag is commit `dfe8d34`. Its
`src/Hooks.cpp` installs the candidate-loop patch only when `Config::RayCast` or
`Config::GrassCliffs` is set. With both off, NGIO does not touch candidate
placement.

## 2026-12-18 - Child-world water for absent CELLs

**Confirmed (corpus):** 17 of the last 20 stable differences were UseLandData
child-world leaves at coordinates with no child CELL. Examples are RiftenWorld
(2,2) and (37..39,-22..-26), SolitudeWorld (-4,0) and WhiterunDragonsreachWorld
(8,-4). There the engine dropped underwater grass (`WaterKelpGrass01/02` and
`RockGrassWater01`, water state 2) and placed more above-water grass than the
parent cell. Resolving water from the child world's default (UseWaterData
chain; RiftenWorld has no DNAM) matches all 17. **Inference:** the engine's
temporary child cell has no XCLW of its own.

The remaining three stable differences each come from one accept/reject flip
that shifts the random draws that follow:
- Tamriel (-9,28): one instance, which the engine places on an exact 128-unit
  vertex;
- Tamriel (23,-16): `RockGrassWater01` near the west edge;
- DLC2SolstheimWorld (17,2): `WaterKelpGrass01` near the west edge.

The neighbours' water is identical, and NGIO ray casts are off. **Unknown:**
the cause. A per-candidate trace is needed.

## 2026-12-18 - Candidate grid float order

**Confirmed (0x203A46-0x203AB9, 0x203B7F-0x203BD2):** the engine forms the
sample centre as an accumulated `index + 0.5` and multiplies it by `h + h` for
X. For Y it multiplies by `h` and then doubles the product. It adds the patch
base, then the jitter, then subtracts the block origin before the binary16
round trip. The binary16 encoder (`0xE19360`) rounds the magnitude to nearest
even and handles the sign separately. The residual one-unit differences came
from the old `i × cw + h` order.

## 2026-12-18 - x-edge face normal explained

Searching the decrypted code for `LoadedLandData::Normals` (`+0x3AD4`) found
the following writers:
- the initializer at `0x2ACFF2`, which sets (0, 0, 127);
- two VNML copy loops at `0x2A3B3E` and `0x2A7D91`;
- two setters, `0x2ADF50` and `0x2ADFB0`, that nothing references.

So no normal is rewritten when a neighbour loads. The trigger for the face
normal is instead a stale stack read in ID 18772. Both the trigger and the
face-normal formula are now in `LandscapeSurface.cpp`, and a unit test covers
them. Stable mismatches dropped from 158 to 43. Most of the rest lie in cells
next to the negative axes (x = -1 or y = -1).

## 2026-12-18 - Full decrypted 1.6.1170 code section

`scripts/dump-decrypted-text.py` launches SkyrimSE.exe without SKSE in the
private sweep prefix. It reads the SteamStub-decrypted `.text` (RVA `0x1000`,
`0x174D938` bytes) from process memory and writes a decrypted PE copy to
`captures/private/20261218-text-dump/` (ignored, not redistributed).
**Confirmed:** all 21 GrassOracle ranges in
`captures/private/20260821T022421Z/GrassOracle.log` match the dump byte for
byte. The dump's `.text` SHA-256 is
`47dc979b8d48e33149c66a073c77cc6603026d16668bbe1c03060cbd61b9d4d8`. Any 1.6.1170
function can now be disassembled offline, with
`objdump -d --start-address=0x140XXXXXX`.

## 2026-12-18 - x-edge normal race: decision code ruled out

The pinned skyrim_decomp does not reconstruct the grass surface queries. The
captured 1.6.1170 bodies show that the normal choice in ID 18772 is
deterministic for real coordinates. Every differing x-edge instance lies inside
its own cell, which rules out the cell-state-gated neighbour fallback
(IDs 13344-13346). The new hypothesis is that the engine rewrites shared-edge
LAND normals when a neighbour attaches. Details are in
[engine-reference-sweep](experiments/engine-reference-sweep.md).

## 2026-12-17 - Repeat sweep, scheduler port, layer-5 alpha

**Confirmed:**
- An identical second sweep differs from the first in 662 leaves (aux
  ignored), and in 191 more one side is multi-document.
- ATXT layer 5 never activates, as the native setter predicts.
- A port of NGIO's `FindBestTodo` reproduces every logged tile centre for
  nine worldspaces, including all 456 in Tamriel.
- UseLandData child-world leaves are parent-LAND grass for every cell in the
  scheduled squares with non-empty parent output.
- At Tamriel (-44,37) the engine used Dawnguard LAND `222222`.

**Inference:** the x-edge face normal is a neighbour-LAND load race. It
occurs only on the seam between tile columns dx=0 and dx=+1, in about 5 % of
cells there. **Unknown:** how Fixed Dimensions worlds load their grid.

## 2026-12-17 - Five-master native corpus and comparison

**Confirmed:** a complete stock-engine corpus (7,610 leaves, 49 worldspaces)
was captured with NGIO-NG 1.6.4 and `Extend-grass-count=false`. The engine
wrote no duplicate types and no four-byte empty leaves. It appended another
document to 115 leaves when it generated a cell again, and 6 of those second
documents differ in content from the first. At x-edge vertices (columns 0
and 32) the engine sometimes uses the VHGT triangle face normal instead of
VNML; this explains 5,515 differing edge instances. **Refuted:** an
unconditional x-edge face-normal rule (6,326 different leaves), and a rule
based on whether the neighbour was outside the loaded tile. **Hypothesis:**
the branch depends on the neighbour's load state at generation time. Child
UseLandData worlds produce 535 native-only leaves, which are mostly identical
to parent output. Details are in the
[experiment](experiments/engine-reference-sweep.md).

Also reviewed, pinned in SOURCES:
- FasterNGIO `5a1bff6`: its Mersenne twist reads `state[(i+1)%624]`, so it
  diverges from the engine from draw 624.
- skyrim_decomp `62ae7fa`: its finding G06, that full-width draws use
  `% 4294967295`, conflicts with this project's runtime-confirmed `tempered &
  bound`.
- lodlite `eaeb72c` and TESWorld `763aee7`.
- NGIO-NG head `d734914`: placement replaced from `e750671` onward.

## 2026-10-09 - Prepare actual LAND supplier observation

**Confirmed (additional derived instruction inspection):** an independent
objdump pass on the pinned REA-derived image established a conditional alpha
zero initializer, a five-layer setter within six-byte slots, and an alpha
repair path. Added a separate bounded loaded-array reference with explicit
initialization, rounding-mode and no-repair capture conditions. Twenty
synthetic controls pass; native comparison remains pending. The
[experiment](experiments/land-supplier-probe-v1.md) pins the private instruction
and import evidence; [ADR-0120](decisions/0120-bounded-loaded-land-array-reference.md)
records the reference's limits.

**Confirmed (derived static):** six new REA observations identify Seek's
header-failure success path, ReadData's zero-copy success and truncating
request behavior, compressed payload addressing and XXXX chunk handling.
The [probe experiment](experiments/land-supplier-probe-v1.md) pins all evidence
and source locations. These details prevent hashing uninitialized requested
buffer tails or treating boolean success as payload provenance.

Added a separate typed-call probe and a validator that pairs reader/seek/read
events across threads and can match copied bytes at exact decompressed
subrecord offsets. The final Windows package cross-build and fifteen synthetic
validator tests pass. A cached local toolchain and a matching supplied Address
Library are available on this host. Current-host isolated display smoke passed; native capture is underway and
supplier outcomes are still pending.

**Confirmed (controlled runtime):** the first REA-supervised prefix attempt
failed the native Steam-client library lookup. Adding exact pinned SDK links
to private HOME allowed a second fresh run to initialize Proton, launch the
original Skyrim image and load the probe. Its start event confirms the five
masters and all four complete loaded-code window hashes. A fatal disconnected
Steam pipe then ended the game before target observations; validation correctly
refuses the missing terminal. The [experiment](experiments/land-supplier-probe-v1.md)
records the completed attempts, source hashes, cleanup results and the outstanding
normal IPC transport question. No supplier or compiler-policy claim follows.

Shared `/dev/shm` alone did not remove the disconnect. Valve's pinned source
also warns against private PID namespaces. A reviewed runner now shares PID
transport and authenticates a dedicated user-service cgroup before Wine starts.
An inert smoke confirmed that cleanup through retained cgroup descriptors
kills a child that escaped its original process group, observes an empty or
removed cgroup, and reaps its supervisor. The fourth native attempt uses that
exact frozen runner. It stayed alive through the probe's 120,021 ms budget,
emitted a refused lifecycle timeout with zero readers, and cleaned up its
prefix and owned cgroup successfully. No Steam disconnect appears in that log.
Bounded lifecycle telemetry will distinguish task execution, main-menu and
target-lookup gates; supplier selection remains unobserved.

The subsequent diagnostic confirms 2,317 executed tasks and a persistent null
global CELL lookup after the menu gate. Added one typed native coordinate
resolution under the engine TES lock, with Address Library and complete loaded
function-window attestation. The original attachment and payload gates remain.
The experiment records the fresh trace, exact build and upstream ABI/lock pin.

Retained reader assembly also shows integer truncation, four-quadrant height
scatter, ordered extent updates and a separately stored midpoint subtracted
from the loaded heights. The probe now captures that midpoint's exact bits;
the revised Windows build passes. A reproducible four-record input audit pins
all source bytes and confirms integral/safe height arithmetic and canonical
alpha entries. A separate bounded array-comparison adapter is being prepared;
no production reconstruction algorithm has changed. See the same experiment
for evidence, private audit hashes and scope.

## 2026-10-09 - Trace and emulate flags-6 LAND coordinate queries

**Confirmed (derived static):** 14 additional REA observations establish the
query's integer index fields, binary32 arithmetic/order, constructor-initialized
quadrant origins and real XMM0-returning helpers. Boundary predicates use
truncated integers; the absolute-world grid shortcut can bypass the nearest
vertex for fractional negative coordinates. Flags 6 snap first, then recurse
with flags 4 in the same LAND, overwriting indices while preserving snapped Z.
See the [report](research/rea-land-coordinate-query.md).

**Confirmed (bounded instruction emulation):** the real recovered instructions
and three helpers completed 20,663 synthetic cases / 10,056,848 instructions
with zero execution errors, at most 756 instructions per case. The emulator
uses MXCSR `0x1F80`, distinct synthetic vertex heights and an instruction
whitelist; no OS imports or game entrypoint are executed. Five independently
derived examples match, including first `q3/v0` to final `q0/v288` with the
first height retained. The independent exact-binary32 reference matches all
20,663 cases, 1,653,040 final-buffer bytes, 33,010 entry/return pairs and 44,927
helper returns with zero mismatches. Thirteen reference tests pass. Model and
predictions were frozen before per-sample comparison; prior aggregate feedback
is explicitly disclosed. Full comparison and hashes are recorded in
the [experiment](experiments/land-coordinate-query-emulation.md).

The 110-observation bundle and closed snapshot preserve both admission/index
and query traces. **Unknown:** actual runtime inputs, cache state, loaded
texture provenance and active patches. Neither this emulation nor the static
trace supplies a live LAND supplier or publication decision. The private
derived PE is unchanged; the compiler acquires no emulator dependency.

## 2026-10-09 - Resolve ONAM admission, OFST indexes and ignored-record behavior

**Confirmed (derived static):** REA's next 54 unique observations bind ordinary
Ignored-header skipping before dispatch, constructor-initialized GRUP/CELL/TOFT
tags, TES4 ONAM's FormID-to-source ownership map, and WRLD per-source coordinate
indexes. Indexed zero/out-of-bounds results do not invoke serialized fallback.
CELL temporary-data and existing-form/save-map state still gate child dispatch.
The [report](research/rea-record-admission-and-world-index.md) pins all RVAs,
Evidence IDs, source interpretations and private artifacts.

**Confirmed (serialized):** an independent all-type scan covered 1,178,548
records and found each disputed LAND identity exactly once. No stock file has
an Ignored header or TOFT. Dawnguard's ONAM owns only its two new disputed IDs;
the older LAND IDs have no ONAM restriction. All five Tamriel indexes have
11,400 valid entries. HearthFires/Dragonborn entries are zero for both cells;
Update's first target is zero. Five nonzero entries point exactly to previously
audited CELL headers. **Inference:** under the enumerated fresh/admitted state
conditions, Dawnguard is the later ordinary source for both targets.
**Unknown:** actual registry/map/CELL state, data reads and runtime supplier.

Fixed ordinary ignored-record winner admission, preserving physical indexes
and explicitly refusing unsupported TOFT. Synthetic core/CLI regressions cover
ignored deletion, ignored-only LAND, repeat order and unchanged admitted
overrides. Independent review found no functional regression and corrected
the distinction between native header FormID translation and later skipping.
Complete existing Release build passed; 61/61 portable CTests passed in
18.20 seconds. Five-master planning has 52,183 cells/two conflicts and is
fieldwise identical across all 52,533 events after excluding only elapsed/ETA.
No CGIDs were attempted/published. Pre-existing edits remain intact.

## 2026-10-09 - Follow native LAND identity through deferred source selection

Continued REA MCP analysis of the same pinned private derived Skyrim image.
**Confirmed (derived static):** constructor/vtable evidence identifies real
`LAND::Load` at `0x2A38F0`, contradicting the pinned CommonLib stub comment.
Metadata load can change the attached LAND's FormID and source list. Source
association normalizes thread-safe parents, conditionally retains masters and
appends only new files without moving existing entries.

Ordinary deferred terrain loading uses the last LAND source-list entry and
current object ID. Inherited loading follows parent PNAM policy without child
fallback after recursive failure, then searches the terminal world's source
list backward by CELL coordinates and an admitted LAND record. Child-record
admission and existing CELL/form state intervene before dispatch. The reader
can return true without reading terrain, including inherited lookup failure;
the initializer also sets its read-state mask after a false result.

**Inference:** admitted later different-ID LAND records can influence the
subsequent ordinary supplier. **Unknown:** actual stock admission/state,
selected file/record and loaded payload. The
[report](research/rea-land-source-selection.md) binds exact RVAs, 42 exported
REA observations, explicit failed procedure discovery, upstream commit/line
citations and private artifact hashes. Independent read-only review checked
the decisive branches and decompiler caveats. The
[experiment](experiments/land-source-file-selection.md) requires actual data
reads and payload identity, rather than Boolean success alone.

Added an observational `land-supplier-conflict` planning event and synthetic
controls for distinct-ID conflicts, normal same-ID override, physical source
order and unchanged publication refusal. The complete existing Release build
was rebuilt with GNU 16.2.1; all 61 portable CTests passed in 17.80 seconds.
A five-master ordinary plan produced 52,183 jobs and two conflicts. Independent
raw-header validation matched all five input hashes/sizes, four LAND candidate
provenances and two winning CELL sources; zero files were attempted/published.
The event stream SHA-256 is
`a87587c1e7e3cea3548a704fbe89cd6119f4693ec3c400be5f1ddd6f64a2c40b`.
Full source/build/evidence pins are in the report. No game run or native
selection policy change occurred; pre-existing working-tree edits are retained.

## 2026-10-09 - Project review and REA static investigation

Reviewed the compiler checkpoint, publication gates, texture-probe history
and collision limitations. The working tree already contained extensive
uncommitted work at HEAD `af4543d997b5d1cf996e8ee5d3aa5c6adb3887a0`;
this investigation preserves it and changes research documentation only.

**Confirmed:** the original image SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`
has a SteamStub 3.1.2 x64 encrypted code section. A private text-only
derivation using Steamless protocol source pinned to
`cd770bf9749d3e4f438d23ac643917ad1a804257` yields SHA-256
`d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b`.
Only the documented code-section span differs. The helper passes an AES-256
CBC known-answer check, and all 29 complete address-bound ranges in the
retained no-NGIO log match exactly: 28,264 bytes. An unbound code label is
excluded. Four of five additional historical CGID window hashes match;
the writer mismatch is retained, with a possible NGIO patch explanation
labeled **Inference** rather than fact.

**Confirmed (derived static):** REA 6.2.0/Ghidra 12.1.4 completes analysis
and recovers the GetLandTexture cache and selector, zero-type save guard,
NoGrass transition-to-global-manager chain, and existing-or-created
CELL-associated LAND dispatch. The cache introduces an unobserved variable
into prior texture-probe interpretation. The selector reads five alpha slots;
the separate grass-parameter builder's established six-slot behavior remains
unchanged. The NoGrass chain is global state, not a fresh WRLD test for each
generation CELL. No duplicate serialized LAND winner is established.

The [full report](research/rea-skyrim-static-recovery.md) pins upstream
file/line locations, exact RVAs, 19 principal REA Evidence IDs, and private
artifact hashes. The exported bundle contains 39 evidence records; its
snapshot has no reusable full Ghidra analysis database. The owned REA session
was closed after export. The initial encrypted-input analysis was cancelled
and supplies no semantic conclusion. No Skyrim, Steam, Proton or Wine was
launched.

**Confirmed (existing build):** portable Release CTest passed 61/61 in
21.02 seconds with `-LE pinned-host`; the retained log is pinned in the
report. This is not a rebuild or a new native-parity result.

**Unknown:** live GetLandTexture cache timing, full flags-6 query arithmetic,
actual empty/NoGrass NGIO leaf outcomes, duplicate/parent LAND effective
data, and native collision scene equivalence. The
[experiment](experiments/rea-derived-texture-and-publication.md) isolates
these questions; [ADR-0115](decisions/0115-derived-static-image-evidence.md)
keeps derived/static/runtime identities separate and preserves output gates.

## 2026-09-12 - Bound current-host offline stage timings

**Confirmed (private NDJSON `complete` events):** fresh two-master project
publication of 15,648 leaves, before the later NoGrass and missing-LTEX
gates, took 18.749338 seconds
(`captures/private/sep12-base-land-generated/generation.ndjson`, SHA-256
`590e4e8f33f4211d9d74b4af0d66fe870243dcac138fd489623c7316ab25a79d`).
The latest all-existing two-master resume reused those leaves in 22.689204
seconds (`captures/private/sep12-no-grass-gate/ngio-grid-two-master-resume.ndjson`,
SHA-256
`ed9eafd1f6736f965890447bca8df5544a60f23631a44d8492e135f1e808f865`).
The five-master all-opt-ins preflight refused its two duplicate destinations
with zero publication in 16.704022 seconds
(`captures/private/sep12-five-master-no-grass-optin/ngio-grid-five-master-preflight.ndjson`,
SHA-256
`3cb2da69959d6dbba7a6ef99d96ce7d9d40c078c3607f7c27f8470e47756f7e4`).
These are single observed project-stage wall times on this host, not estimates
of native runtime, parity research, or total completion.

## 2026-09-12 - Bounded Tamriel zero-type publication target

**Confirmed (offline and independent core audit):** the current two-master
project stream reports Tamriel `(2,-9)`, CELL `skyrim.esm:0096D7` / LAND
`skyrim.esm:00A6D7`, with 12 effective texture slots, zero grass links,
zero instances, no unresolved LTEX and clear WRLD NoGrass. A separate
production-core winner/effective-layer check confirms all 12 slots resolve
to four winning LTEX records with zero GNAM occurrences. Its project
four-byte assembly requires the explicit unverified empty policy. The
retained native-positive `(2,-14)` LAND `skyrim.esm:00A772` supplies the
paired nonempty control. The
existing private four-byte project leaf also passes the strict inspector's
exact decode/encode round trip. The
[empty-cell experiment](experiments/cgid-empty-cell-publication.md) pins
source, binary, private output, input hashes and exact offsets.
The selected `(2,-9)` job is the nearest Tamriel project LAND to the
`(2,-14)` control satisfying zero links/types, positive effective slots,
zero missing LTEX, and clear NoGrass (Manhattan distance five); native
joint scheduling is not implied.
**Unknown:** native runtime parameter selection, per-cell save decision and
final file for the zero-type target.
The retained August 17 private native-control archive contains a
SHA-256-pinned `GrassControl.ini` with `Updating-Cache = false` and no
`skip`/`only` overrides; its final NGIO log reports a successful INI read
under NGIO-NG 1.6.3.0 and Skyrim 1.6.1170.0. This is historical
configuration evidence, not an attestation of the current host's effective
filter, grid, progress state, or empty target evaluation. The
[empty-cell experiment](experiments/cgid-empty-cell-publication.md) pins the
private file and log hashes.

## 2026-09-12 - NGIO worldspace scheduling scope versus project jobs

**Confirmed (pinned source):** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`include/GrassControl/Config.h:44-45`, compiles three skipped worldspace
EditorIDs and an empty only-list. `src/Config.cpp:88-89,119-125` permits an
active INI to override those values; `src/GidFileCache.cpp:373-408` applies
case-insensitive only/skip selection before per-world pregeneration tasks.
The same pinned file at `src/GidFileCache.cpp:479-495` creates direct cell
tasks for each x/y from -64 through 64 and no other task origins. Task
neighborhood effects and native writer outcomes are separate.
The pinned scheduler also consults progress entries and per-cell `.fail`
counters (`src/GidFileCache.cpp:252-321,487-490,662-692`), so even a world
and coordinate inside those default bounds may not start a new direct task
on a particular run. The user's progress/failure state is unknown.
The [scope experiment](experiments/ngio-worldspace-generation-scope.md)
pins source copies and exact hashes.

**Confirmed (conditional offline join):** among all winning primary-LAND
project jobs, the pinned compiled skip defaults exclude one of 15,648
two-master jobs (five project instances, 374 encoded bytes) and 460 of
52,183 five-master jobs (199,619 project instances, 6,411,689 encoded
bytes). This compares job membership, not native selected CELLs or saves.
An independent grid join finds 17,742 additional five-master
`DLC2SolstheimWorld` jobs outside the direct task square; all are zero-type
project assemblies totaling 70,968 four-byte-policy bytes. No two-master
jobs are outside. The world filter and grid cohorts are disjoint, leaving
33,981 five-master project jobs in a default-selected world and the task
square. These are task-origin membership counts, not observed file counts.
The final five-master stream identifies adjacent zero-type Solstheim LAND
jobs at `(64,0)` and `(65,0)` with clear NoGrass flags; the
[scope experiment](experiments/ngio-worldspace-generation-scope.md) pins their
CELL/LAND identities for a boundary native probe.
Both current private streams also put all eight NoGrass-gated and 37
missing-LTEX-gated jobs inside the direct task square and outside the three
default-skipped worlds; actual per-run task selection remains unknown.
**Unknown:** actual user INI values and native per-leaf outcomes. The
compiler keeps its all-LAND census and labels both NGIO scheduling
constraints as not applied
([ADR-0114](decisions/0114-explicit-all-land-worldspace-scope.md)).

**Confirmed (conditional no-LAND extension):** a fresh production-core audit
retained the earlier 1,353/20,529 bounded in-grid no-LAND candidate totals.
Grouping winning WRLD EditorIDs under the pinned default filter places
28 two-master candidates and 10,458 five-master candidates in skipped
worlds, leaving 1,325 and 10,071 in conditionally selected worlds.
The 10,425 skipped Apocrypha no-LAND candidates carry both NoGrass and
NoLandscape in winning WRLD DATA, accounting for the earlier both-flagged
candidate total under this stock order.
**Inference (conditional arithmetic):** after the default skip, the
remaining candidate pool has 115 NoGrass and 16 NoLandscape flag memberships
under either stock order, none both; native behavior remains unknown.
The [no-LAND experiment](experiments/cgid-no-land-cell-publication.md)
pins the harness, core archive, private results, and aggregate join.
**Unknown:** loaded CELL pointers, target evaluation, and file outcomes for
these candidate coordinates.

## 2026-09-12 - LAND-present child worlds with PNAM UseLandData

**Confirmed (serialized and project):** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`TESWorldSpace.h:136-146`, names PNAM bit 0 `UseLandData`. A read-only join
of the latest two- and five-master private cell streams finds the same 43
LAND-present child jobs with that bit, each with one same-coordinate
parent-worldspace project job. Twenty-five child jobs are nonempty and 20
of those project assemblies differ from the parent; 13 divergent nonempty
jobs do not carry NoGrass. The parent request therefore names a material
selection question, not a proven parent substitution. The
[experiment](experiments/cgid-child-world-land-selection.md) pins the
audit source, both private inputs, aggregate digest, and an unconfounded
RiftenWorld native target. **Unknown:** which LAND the loaded child CELL
uses and what the native writer publishes. [ADR-0113](decisions/0113-keep-child-land-selection-observational.md)
keeps authored-child selection project-scoped until runtime evidence.

## 2026-09-12 - CWTestHold unresolved layers all point to LTEX 000844

**Confirmed (independent production-core audit):** of 39 live CWTestHold
LANDs, 37 have 101 effective layer slots whose resolved LTEX FormKey is
absent in both the two- and five-master winning-record sets. Every one is
`skyrim.esm:000844`; no winner of any record type has that FormKey. All
37 corresponding project cell rows have zero types/instances and four-byte
documents. The final two- and five-master row identities, unresolved counts,
and assembly hashes match. The
[experiment](experiments/cwtesthold-missing-ltex-000844.md) pins the harness,
core archive, private outputs, exact source seam, input hashes, and native
discriminator. **Unknown:** native fallback texture and writer behavior.

**Confirmed (publication gate):** the current generator refuses those 37
jobs by default, independently of its eight NoGrass and two five-master
duplicate-destination refusals. With the empty-CGID opt-in alone,
two-master generation reported 45 failures (37+8) and no output; five-master
reported 47 (37+8+2) and no output. All three explicit policy opt-ins
revalidated every one of the 15,648 existing two-master leaves and
438,678,257 bytes without writing; five-master still refused its two
duplicates. The [experiment](experiments/cwtesthold-missing-ltex-000844.md)
pins the six private preflight results, final source/binary hashes, and
60/61/60 passing test suites. [ADR-0112](decisions/0112-gate-unresolved-land-texture-output.md)
records the independent unverified-texture policy.
The next diagnostic revision emits distinct unresolved FormKeys per cell;
all 37 affected stock cells report only `skyrim.esm:000844`, consistent with
the independent core harness, and the full two-master exact resume remains
unchanged. The experiment pins the final source/CLI/private-output hashes.

**Confirmed (portable synthetic preflight):** the identity-bound v3 LAND
fixture, with one BTXT reference redirected to an absent synthetic LTEX,
produced one missing-LTEX failure and 12 blocked cells without creating a
Grass directory. Explicitly opting in published 13 four-byte project leaves.
Removing the fixture's WRLD DATA tag instead refused all 13 jobs even with
all three opt-ins. The updated
[experiment](experiments/cwtesthold-missing-ltex-000844.md) pins the test,
fixture, and 61/62/61 passing CTest logs. These are portable project safety
checks, not native texture or writer observations.
The test's separate synthetic GRAS/LTEX/LAND and model path adds a nonempty
NoGrass control: 4,096 project instances encode 131,508 bytes when WRLD
DATA is clear. Setting only the NoGrass bit leaves the assembly identical
and prevents output; the explicit NoGrass opt-in publishes identical bytes.
The experiment pins the source and final test-log hashes. Native flag
semantics remain **Unknown**.

## 2026-09-12 - Nonempty project grass intersects serialized NoGrass

**Confirmed (pinned source):** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Worldspace.xml:27-28`, encodes WRLD DATA as a one-byte flag field;
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`TESWorldSpace.h:124-134`, names bit 7 `kNoGrass`. Neither source proves the
engine CGID writer's branch. The new
[experiment](experiments/cgid-no-grass-worldspace-publication.md) pins exact
source hashes and a native discriminator.

**Confirmed (offline corpus):** after the current decoder carried raw WRLD
flags into production cell events, both two- and five-master generation
passes found the same eight nonempty jobs in NoGrass worldspaces: seven
WhiterunWorld, one LabyrinthianWorld03, 18,010 project instances, 579,696
encoded bytes.
Across all LAND jobs, the two-master NoGrass cohort contains 15 jobs (seven
zero-type, 579,724 total project bytes); the five-master cohort contains 166
(158 zero-type, 580,328 total project bytes). No two-master LAND job has the
NoLandscape bit; 122 five-master jobs have it, all zero-type. These counts
include the eight nonempty jobs and do not establish native output.
An independent production-core WRLD flag exporter matched the new CLI's raw
flags for all 15,648 two-master and 52,183 five-master cell rows with zero
missing worldspaces or mismatches. The experiment pins exporter and private
TSV hashes; agreement tests serialized data, not the native writer.
Two-master default gate produced eight policy failures,
15,640 blocked jobs, and no output; five-master produced those eight plus
two duplicate destinations, 52,173 blocked, and no output. Two-master
`--resume-identical` with the then-available two explicit opt-ins reused all
15,648 existing files, revalidating 438,678,257 bytes without writing.
Five-master with those opt-ins still refused the two duplicate destinations
before creating output.
The experiment pins all four ignored private NDJSON SHA-256 values and the
current CLI hash. **Unknown:** native behavior for those eight cells.

**Confirmed (missing winning DATA discriminator):** a private copy changed
only the winning Update.esm WhiterunWorld WRLD DATA tag at byte offset
17,843,024. The current compiler reported missing flags on seven associated
jobs and blocked all 15,648 output jobs before creating Grass, even with
both unverified-policy opt-ins. Changing the older Skyrim.esm WRLD record
instead did not remove the winning DATA field. The
[experiment](experiments/cgid-no-grass-worldspace-publication.md) pins exact
private input/output and final build/test hashes. Stock reruns after this
revision reproduced the eight/two-master and eight-plus-two/five-master
policy failures, and the 15,648-file exact resume.

## 2026-09-12 - Two-master ordinary exterior CELLs can lack authored LAND

**Confirmed (bounded offline metadata audit):** a two-master last-winner scan
found 17,061 exterior CELL records, corroborated by the production physical
index, and 15,648 active LAND parent identities, matching the compiler's
primary-LAND job count. After excluding persistent, deleted, interior,
out-of-grid, and coordinate-ambiguous CELLs, 1,353 unique ordinary exterior
CELL coordinates across 35 worldspaces lack an authored LAND child. A
RiftenWorld no-LAND target `skyrim.esm:042247` at `(42,-24)` is supplied by
Update.esm; adjacent project control `skyrim.esm:042244` at `(41,-24)` has
LAND `05DB5B` and 5,934 project instances. The
RiftenWorld decoder reports Tamriel as its parent; a second no-LAND target,
CWTestHold `skyrim.esm:01B44B` at `(-8,0)`, is in a worldspace with no decoded
parent. The
[no-LAND experiment](experiments/cgid-no-land-cell-publication.md) pins the
audit script, private JSON digest, input hashes, and capture design.
An independent C++ harness using the production scanner, load-order winner
resolver, and CELL decoder reproduced 17,061 exterior CELLS, 15,648 active
LAND parents, 1,353 unique no-LAND coordinates across 35 worldspaces, and
the exact three target/control source offsets. The experiment pins its local
source, binary, linked archive, and output hashes.

**Confirmed (five-master extension):** the same production-core method over
five base masters found 72,964 exterior CELL winners, 52,183 live LANDs,
52,181 distinct LAND parents, and 20,529 unambiguous ordinary no-LAND
coordinates inside NGIO's `-64..64` bounds across 43 worldspaces. The first
three counts match independent five-master scanner/generation checkpoints.
The Riften target's winning CELL supplier changes from Update.esm to
HearthFires.esm under this order, without gaining a LAND child. The
experiment pins source/binary/private-output hashes. This is authored
membership, not native file obligation.

**Confirmed (pinned parent-flag layout and production decoder):** CommonLib
commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`TESWorldSpace.h:136-146`, names PNAM bit 0 `kUseLandData`. Decoding the same
no-LAND CELL groups partitions the two-master 1,353 into 252 parentless,
307 parent-with-UseLandData, and 794 parent-without-UseLandData. The
five-master 20,529 partition is 252/307/19,970. RiftenWorld has parent
flags `0x77` and CWTestHold has no decoded parent. The experiment pins local
decoder, harness, and private-output hashes. **Unknown:** actual runtime
`cellLand` attachment; a PNAM bit is not a pointer observation.

**Confirmed (pinned one-byte WRLD DATA flag layout):** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`, `Worldspace.xml:27-28`,
describes the one-byte DATA field; pinned CommonLib names bits 4 and 7
NoLandscape and NoGrass. Of the two-master no-LAND candidates, 115 have
NoGrass, 16 NoLandscape, and none both. Of the five-master candidates,
10,540 have NoGrass, 10,441 NoLandscape, and 10,425 both; all sampled
worldspaces had DATA. RiftenWorld and CWTestHold each have DATA `1`, so the
chosen targets carry neither flag. The experiment pins the source/binary
and output hashes. **Unknown:** exact runtime meaning for CGID generation;
these are authored flag categories, not output counts.

**Unknown:** whether the loaded target inherits a LAND, whether native
generation evaluates it, and whether any CGID is written. No game process
was launched. This is separate from a LAND-present zero-type cell.

## 2026-09-12 - NGIO progress entries can cover unprocessed neighbor tasks

**Confirmed (pinned NGIO-NG source):** at commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:479-497` queues `-64..64` coordinates per worldspace,
`515-550` chooses a task using `uGrids`, and `553-590` marks all pending
neighbor coordinates done after one selected task succeeds. Those neighbors
do not each receive an NGIO `Process()` call in that branch. The selected
task's `Begin` obtains one CELL, and `Process` calls engine ID `40744`
(`633-650,657-737`). The local upstream file SHA-256 is
`966be2c6b9fe831c93a854d25c9952b9ad773ac4f0709cf1452cb96a94f1e8d2`.

**Inference:** a progress-only capture cannot classify per-leaf native
publication. **Unknown:** whether the engine writes zero, one, or several
files for that generation call and which LAND it uses for the two conflicted
cells. [ADR-0110](decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md)
records the evidence contract; the
[empty-cell](experiments/cgid-empty-cell-publication.md) and
[LAND collision](experiments/five-master-land-destination-collisions.md)
experiments now require target evaluation and per-leaf save/file evidence.

## 2026-09-12 - Conditional five-master byte range and empty count

**Confirmed (arithmetic on retained private assembly rows):** the 52,183
individually ready jobs sum to 629,108,064 encoded bytes, with 45,096
zero-type jobs. Grouping by worldspace and coordinates leaves 52,181 unique
destinations. Choosing one assembled document per conflict would total either
629,106,345 or 629,108,056 bytes and 45,095 or 45,094 empty leaves,
respectively. The 1,711-byte difference comes entirely from the `222222`
versus `0028DF` LAND pair. The
[collision experiment](experiments/five-master-land-destination-collisions.md)
pins candidate hashes and the private input. These are conditional offline
counts, **not** a selected native result. **Unknown:** active loaded LAND and
native empty-cell write policy; publication remains refused.

## 2026-09-12 - Five-master duplicate diagnostics identify source plugins

**Confirmed (no-write stock preflight):** the two duplicate-destination errors
now name Dawnguard.esm and Skyrim.esm as the respective LAND suppliers. A
fresh 52,183-job five-master preflight again reported 52,181 unique filenames,
two failed destinations, 52,181 blocked jobs, and zero attempted/published
files; its output directory was never created. All cell-event dictionaries
matched the prior generation diagnostic after excluding the intentionally
changed `publication_error` text. The Release portable CTests passed 60/60.
An ASan/UBSan repeat produced identical 52,183 cell dictionaries and no
sanitizer stderr, again with zero writes and the expected conflict exit.
The changed Release CLI also reran the all-existing two-master resume:
15,648 files/438,678,257 bytes reused, zero writes/failures/revalidation,
and an unchanged sorted filename/device/inode/size/mtime/ctime digest. See the
[placement experiment](experiments/grass-placement-oracle.md).
The opt-in current-host profile was rebuilt at this source and again passed
all 61 CTests, including the pinned-host namespace test; its bootstrap ELF
retained the same SHA-256. The
[host audit](experiments/cachyos-runtime-prerequisite-audit.md) pins that log.
The [collision experiment](experiments/five-master-land-destination-collisions.md)
pins the new source/binary/output hashes and comparison. The native active
LAND remains **Unknown**.

## 2026-09-12 - Sanitized portable C++ build passes 60/60 tests

**Confirmed (current-host test run):** a separate GCC 16.2 Debug build with
`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer` completed.
With ASan leak detection and halt-on-error plus UBSan halt-on-error enabled,
all 60 portable CTests passed in 22.39 seconds. The ignored build/test logs
have SHA-256
`27b69a75faf5f59598604b6450fd7b680f22cb321a990cd4fe9c1cafb5fe0b82`
and `b7b47c058523e10daa0331d3ac8df89ef5852412ff5f51f0f4c4db134b9bd9bc`.
The [multi-body experiment](experiments/normalized-multi-body-scene-reference.md)
records the command and coverage limit. **Unknown:** behavior outside these
fixtures and native Skyrim/Havok scene membership.

## 2026-09-12 - Dawnguard CELL overrides accompany both conflicting LANDs

**Confirmed (read-only raw plugin headers/group nesting):** Skyrim.esm has
CELL `0018DF` and LAND `0028DF`, and CELL `0018FD` and LAND `0028FD`.
Update.esm overrides `0018FD`. Dawnguard.esm overrides both CELL IDs and
places the new LANDs `222222` and `0179DB` in their respective type-9 child
groups. The [five-master collision experiment](experiments/five-master-land-destination-collisions.md)
records exact offsets, source-file hashes, and scanner rules. **Inference:**
the Dawnguard authoring intends those LANDs to accompany its CELL overrides.
**Unknown:** which LAND pointer the native loader retains after all records
load. The no-write publication refusal is unchanged.

## 2026-09-12 - Full F-284C staging has additional fixed-input blockers

**Confirmed (read-only local candidate audit):** four of the twelve retained
F-284C input identities are available with exact bytes: the Address Library
database outside this repository plus the existing SKSE loader, Skyrim image,
and GrassOracle build. Among the inspected current Steam/Proton candidates,
seven other labels fail the retained size check; no gamescope executable was
found under the inspected system/user install roots, and `pacman -Q gamescope`
reports it uninstalled. The ignored private source map is also absent. See the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md) for the full
size matrix and source pins. **Unknown:** whether another historical copy
exists elsewhere. No input was copied, repinned, executed, or published.

## 2026-09-12 - Portable loaded-code suite passes against current-profile bootstrap

**Confirmed (synthetic test harness):** the two Python test modules now accept
`OGC_F284B_TEST_NATIVE` as an explicit path, retaining `build/offline` as the
default. With the opt-in CachyOS-profile `ogc_f284b_bootstrap`, all 58
loaded-code F-284B/runner/v8 tests passed in 7.316 seconds. The local log SHA-256
is `8f417ef4447adb262e9cb29c29389f7036fc1ecc9686d94a99def48db2441607`.
The [host audit](experiments/cachyos-runtime-prerequisite-audit.md) records
reproduction and source hashes. These are portable fixture/refusal tests;
**Unknown:** real Proton/Wine loaded-code behavior and native attestation.

## 2026-09-12 - Current-host inert namespace and synthetic transport pass

**Confirmed (exact opt-in helper profile):** `OGC_F284B_HOST_PROFILE` now
accepts `fedora-reviewed` by default and `cachyos-2026-09-12` explicitly;
unknown values fail CMake configuration. The CachyOS profile embeds the
installed/cached helper sizes and digests without runtime learning. Its
existing exact-helper inert namespace CTest passed 1/1, and the full suite
passed 61/61. The default profile still refused the current Bubblewrap
identity before fixture creation. [ADR-0109](decisions/0109-compile-time-f284b-host-helper-profiles.md)
records the architectural constraint.

**Confirmed (opt-in live manager, synthetic only):** a current-profile
`--transport-only` run passed twice for 22-descriptor transport and twice for
joined sealed lifecycle, with descendant completion/timeout and prefix
refusal cases. Twelve transient units were created and collected; no matching
units or fixture roots remained, and every output reported
`runtime_launched=false`. The
[host audit](experiments/cachyos-runtime-prerequisite-audit.md) pins the
profile inputs, build/test source and binary hashes, log digest, and commands.

**Confirmed prerequisite refusal:** the full F-284C test initially failed
after F-284B checks because the ignored private
`runtime/private/f284c-source-map.json` is absent. The test now preflights
that fixture and returns 77 before starting any unit; transport-only excludes
F-284C. **Unknown:** current-host F-284C staging/real-parent behavior,
Proton/Wine lifecycle, loaded-code attestation, and native scene membership.
The production `--launch` gate is unchanged and closed.

## 2026-09-12 - Existing user-manager executable file authenticated

**Confirmed (read-only live process and cached package bytes):** the UID-1000
`systemd --user` process PID 1109 started at 12:58:29 America/Chicago, after
systemd `261.3-1` was installed at 04:06:51. It reports
`Version=261.3-1-arch`. Noninteractive `sudo -n` access to its
`/proc/1109/exe` produced SHA-256
`f1e4548165ccc5dba9b26c83a89b9cb4863a0a383b260bd8cf47f3fbbb780401`;
the installed `/usr/lib/systemd/systemd` has the same digest, device, inode,
size, and ownership. The cached signed package member hashes identically.
The [host audit](experiments/cachyos-runtime-prerequisite-audit.md) records
exact commands and the ordinary same-UID permission denial. No service,
namespace, observer, or game process was started.

**Unknown:** mapped-memory modifications and, more relevant to this project,
current-host inert namespace and descriptor-transport behavior. This file
identity does not justify changing observer pins or opening the native gate.

## 2026-09-12 - Current-host all-existing CGID resume leaves files untouched

**Confirmed (private two-master corpus):** `--resume-identical` preflight
accepted 15,648 exact existing CGIDs and 438,678,257 bytes; no destination was
missing. All cell events ended `reused-identical`, with zero attempted writes,
zero published files, and zero revalidation failures. The sorted content
manifest retained SHA-256
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`.
The sorted filename/device/inode/size/mtime/ctime metadata digest was
`ac50b2e55046cf2fbdc58ff972b92927c3930530ad556316fb8af3cb2aa911c9`
both before and after. The
[grass-placement experiment](experiments/grass-placement-oracle.md) pins the
command and binary. No game process ran.

**Confirmed (one-missing private reflink copy):** a second current-host
`--resume-identical` run found 15,647 exact existing files and one missing
target. It reused 438,427,847 bytes without changing their metadata digest,
published exactly one 250,410-byte target with bytes identical to the
original, and reproduced the full sorted content manifest. It had zero
failed writes or revalidation errors. The experiment records the exact
preflight counters, target/manifest hashes, and metadata digest.

**Unknown:** hostile concurrent edits, other partial-resume mixes, and native
Skyrim/NGIO resume semantics. The earlier portable tests cover synthetic
path cases; these observations are two controlled stock offline runs.

## 2026-09-12 - Five-master CGID preflight exposes two LAND associations

**Confirmed (controlled offline generation preflight):** all 30 encountered
GRAS models resolved from the explicit two-BSA order, and all 52,183
individual LAND placements/assemblies were ready. Two Tamriel CELL coordinates
each had two winning LANDs mapping to one CGID leaf. At `(-43,36)`, LANDs
`skyrim.esm:0179DB` and `skyrim.esm:0028FD` both encoded empty output. At
`(-44,37)`, `skyrim.esm:222222` encoded 46 instances/1,715 bytes while
`skyrim.esm:0028DF` encoded an empty four-byte document. Existing destination
preflight returned nonzero with two duplicate failures, 52,181 blocked jobs,
zero attempted/published files, and no created Grass output directory. A
diagnostic-only implementation change makes each duplicate error name both
LAND FormKeys; the repeat preflight confirmed the same refusal and the 60/60
portable CTests pass. The
[collision experiment](experiments/five-master-land-destination-collisions.md)
pins inputs, binaries, local code, and NGIO source/line evidence.

**Confirmed (raw group provenance):** original LANDs `0028FD` and `0028DF`
come from Skyrim.esm, while the same-CELL LANDs `0179DB` and `222222` occur
in Dawnguard.esm under group type 9, with source-encoded master-space IDs.
No corresponding `0179DB`/`222222` LAND is present in Skyrim.esm. The exact
group labels and byte offsets are recorded in the experiment. This does not
select an active loaded LAND.

**Inference (pinned NGIO-NG source):** the native scheduler requests one CELL
per worldspace coordinate, but its visible source does not determine which
LAND record the loaded CELL uses. Pinned CommonLib declares one `cellLand`
runtime pointer at `TESObjectCELL.h:222-227`, and NGIO separately calls
ID 18970 for one LAND pointer at `DistantGrass.cpp:1116-1123`; neither is a
source-to-loaded-LAND selection rule. **Unknown:** the active native LAND
association. The planner must not choose a conflicting file by arbitrary
record order, and five-master CGID publication remains blocked.

**Confirmed (tooling context only):** pinned xEdit says its UI expects one
LAND per CELL and a script returns the first LAND in temporary group 9.
That does not establish Skyrim's loaded-LAND selection when distinct IDs
coexist. The experiment cites the exact commit and line locations.

## 2026-09-12 - Five-master current-host placement regression

**Confirmed (two controlled offline runs):** ordered Skyrim, Update,
Dawnguard, HearthFires, and Dragonborn ESMs yielded 52,183 byte-identical
cell-event lines per run, SHA-256
`788a68f5186759acc684f219acf88bc0d8c1f0369e64e8596e398e2e44c58a46`.
Both summaries report all 52,183 cells ready, zero placement failures,
110,357,625 candidates, 19,517,021 instances, 624,544,672 logical payload
bytes, and zero published files. The four Soul Cairn LANDs formerly missing
VHGT match the guarded August 20 initializer's 4,645/2,436/14,726/3,238
instance counts. The older August 17 four-failure result predates that
initializer and is not a regression. Input/source/binary hashes and the
reproduction command are in the
[Soul Cairn experiment](experiments/soul-cairn-missing-vhgt-initialization.md).
No game process or CGID publication occurred.

**Unknown:** broader missing-VHGT runtime behavior outside the four guarded
source/state tuples and collision-modified cache equivalence.

## 2026-09-12 - Empty-CGID native policy remains a controlled question

**Confirmed (current private output):** 9,854 of the 15,648 newly generated
stock CGIDs are four-byte zero-type documents; 5,794 are nonempty. This repeats
the prior project-output distribution, not native publication evidence.
**Confirmed (pinned source):** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` repairs the save call at
`src/GidFileCache.cpp:29-55` and redirects `.gid` filenames to `.cgid` at
`include/GrassControl/GidFileCache.h:132-159`. Neither hook directly observes
whether Skyrim invokes the writer for an empty cell. The
[empty-cell experiment](experiments/cgid-empty-cell-publication.md) specifies
a positive control, confirmed empty selection, save-call trace, and repeated
fresh-root outcome. It has not run under the current host's closed native gate.

**Unknown:** the native publish/omit decision for a completed zero-type cell.

## 2026-09-12 - Current-host stock CGID publication reproduced

**Confirmed (controlled offline run and strict full-corpus inspection):** the
current Release compiler published 15,648 CGIDs totaling 438,678,257 bytes
from ordered Skyrim.esm/Update.esm plus Meshes1/Meshes0 BSA inputs to a fresh
ignored private directory. Its complete event reports zero attempted-file
failures and 13,600,394 instances. The project inspector independently
decoded, measured, and re-encoded every file byte-for-byte: 21,465 aggregate
types, 62,174 patches, and 13,600,394 instances. The sorted leaf-name/hash
manifest SHA-256 is
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`,
the exact historical project-generated manifest. The
[grass-placement experiment](experiments/grass-placement-oracle.md) pins the
commands, binaries, inputs, output boundary, and inspection method. No game
process ran.

**Confirmed (retained native target fixture):** comparing the newly generated
250,410-byte target CGID with the private August 17 native fixture finds
exactly 36 byte differences, confined to nine four-byte patch `instanceAux`
fields. The new output has canonical zero there; clearing all 29 patch aux
fields in both files makes every byte equal. Both encode seven types,
29 patches, and 7,781 instances. The experiment records both file digests,
the codec source hash and field locations, and the normalized digest. This
repeats a structural comparison on new output, using an existing native
capture; it does not repeat a game run.

**Unknown:** native zero-type CGID policy and the load/render behavior of the
native writer's constructor-uninitialized aux residue. The run explicitly
opted into unverified empty-CGID publication. Neither this target comparison
nor the full project-output manifest validates collision-modified caches.

## 2026-09-12 - Current-host stock logical placement reproduced

**Confirmed (two controlled offline runs):** the current Release compiler's
`--compile-base-land` diagnostic emitted 15,648 byte-identical cell rows per
run over the ordered Skyrim.esm/Update.esm pair, SHA-256
`bc13c484d17bb796b735ce45d1ef84d7ab375036e8e08e2a0b66cb7a1580a3c7`.
All cells were placement-ready. The complete summary reports 88,939,406
candidates, 13,600,394 accepted instances, 435,212,608 logical payload bytes,
and zero published files. Target LAND `00A772` reports 42,452 candidates,
7,781 instances, seven types, and 248,992 logical payload bytes. These counts
match the historical logical placement checkpoint. The
[grass-placement experiment](experiments/grass-placement-oracle.md) records
input/binary hashes, exact normalization, and private-output boundary.

**At this logical-only checkpoint:** no CGID or native-fixture comparison was
performed. The later generated target comparison is recorded above.
Collision-modified cache equivalence is unaffected.

## 2026-09-12 - Internal fallback counts in multi-body normalized scenes

**Confirmed (test-only debugger trace):** the pinned 770-case four-triangle
corpus yields 1,899 actual provider classifier calls in each of four rounding
modes. The exact-classifier call site is reached 1,175 times under nearest and
downward rounding and 1,176 times under upward and toward-zero. Normalized
traces differ only at case 99, body 3, triangle 1. A direct interval check
certifies overlap for that input in the first two modes and is ambiguous in
the latter two; the independent rational reference says overlap in all modes.
All 770 debugger-run output rows per mode match the same probe without
breakpoints. The [multi-body experiment](experiments/normalized-multi-body-scene-reference.md)
pins the payload, GDB script, source hashes, trace digests, and call-site
lines. No production instrumentation or query logic changed.

**Unknown:** exact fallback frequency in a native collision scene and the
performance cost of this selected corpus. These path counts do not justify a
compiler throughput estimate.

## 2026-09-12 - Direct-CELL refusal order repaired

**Confirmed (private controlled input, bounded synthetic regression):** the
15,172-reference stock cell initially counted as resource-limited also has
effective ambiguous-coordinate, persistent-attachment,
enable-state-runtime, and large-reference-merge blockers. The old builder
tested reference count before blockers. A synthetic blocker-precedence test
failed against that order; after moving blocker/exterior-identity checks ahead
of the same cap, blocked and identity-ineligible cells classify correctly,
while an eligible oversized cell still fails closed before geometry work.

**Confirmed (repeated LZ4-enabled stock census):** both current schema-10
outputs are byte-identical, SHA-256
`b45542b374cfef7d4b5fd67de6932360ef8d859edc3c2ce83e12f055ee6750be`.
Relative to the preceding run, incomplete cells change 6,468 to 6,469,
physical-blocked cells 1,266 to 1,267, and resource-limited cells 1 to zero;
all other output fields, including 1,336 ready candidate slices and 1,859,729
triangles, are identical. The portable suite passes **60/60**. The
[direct-CELL experiment](experiments/nif-collision-direct-cell-scene.md)
pins inputs, before/after outputs, source hashes, and the refusal path.

**Unknown:** native scene membership for that cell. No diagnostic cap or
native-completeness policy changed.

## 2026-09-12 - Cached CachyOS Bubblewrap PKGBUILD hash reconstructed

**Confirmed (local archive plus pinned primary source):** the cached
`bubblewrap-0.12.0-1.1` archive records PKGBUILD SHA-256
`d77e18da8f56934e9ae9127ddea5c776acdc13744383262ac8db18fc4a2864be`.
The [Arch `0.12.0-1` packaging recipe at commit
`de3ede1da96bc18e87fe7f6f54ff08b38f814bcf`, `PKGBUILD:5-7`](https://gitlab.archlinux.org/archlinux/packaging/packages/bubblewrap/-/blob/de3ede1da96bc18e87fe7f6f54ff08b38f814bcf/PKGBUILD#L5-7)
has SHA-256 `7df6166e1a207355d8d9a7b230929ace15cea6edc52b3987658ae2b734648a6c`.
Replacing only its `pkgrel=1` line with `pkgrel=1.1` gives the exact archive
digest. The cached package member still matches installed `/usr/bin/bwrap`.
The [host audit](experiments/cachyos-runtime-prerequisite-audit.md) records
the reproducible calculation and boundary.

**Inference:** CachyOS used this one-line release modification. **Unknown:**
exact compiler invocations, current-host namespace behavior, loaded user
manager bytes, and observer behavior. No helper pin or launch gate changed.

## 2026-09-12 - Exact body sets in multi-triangle normalized scenes

**Confirmed (project-authored synthetic inputs):** 770 pinned cases each build
a scene of four triangles and three bodies; two triangles share one body, and
one reversed-winding triangle belongs to a different body. The independent
rational reference classifies all four triangles and unions by body. Across
nearest, downward, upward, and toward-zero host rounding, all **3,080 provider
queries** return exactly the expected body set with zero build/query refusals
or mismatches. Per mode, 337 cases return no body, 205 return all three, and
228 return one or two other body combinations. The complete distribution,
input/source hashes, and limits are in the
[multi-body experiment](experiments/normalized-multi-body-scene-reference.md).
The prior single-triangle reference still passes after the separate `--multi`
probe mode was added. The LZ4-enabled portable suite passes **60/60**.

**Unknown:** native scene grouping, collision-shape/margin conversion,
phantom collector reduction, and CGID equivalence. Candidate-count bounds
were checked, but their exact floating-point AABB membership was not
independently reproduced.

## Superseded 2026-09-12 - Stock direct-CELL reference-limit diagnosis

**Confirmed (controlled offline stock inputs):** the locally cached LZ4 package
restored asset decoding in the fresh Release build. Two identical schema-10
census runs yield stdout SHA-256
`1e1a3c94fdf0dff30c4b6fca06d720c67edf73cd3620e07fae31d95961f3ad37`.
The earlier 1,336 candidate-bearing scenes, 2,866 normalized bodies,
1,859,729 triangles, and one resource-limited cell are reproduced. A
RelWithDebInfo breakpoint on the reference-count refusal branch recorded
15,172 direct references in that cell, above the 4,096 limit; the branch runs
before asset placement. The earlier ADR's triangle-limit interpretation was
incorrect. The LZ4-enabled portable suite passes **59/59**. Exact inputs,
commands, source locations, and digests are in the
[direct-CELL experiment](experiments/nif-collision-direct-cell-scene.md).

**Unknown:** whether those 15,172 references would form one native collision
scene, because native membership and large-reference merge remain unresolved.
The bounded refusal remains correct for this diagnostic; no limit was raised.

## 2026-09-12 - Systemd 261.3 host prerequisite update

**Confirmed (read-only local evidence):** bubblewrap remains `0.12.0-1.1` with
the September 7 executable digest. Systemd moved from `261.2-1` to `261.3-1`;
`systemd-run` and `systemctl` now have new digests. All three installed helper
bytes match their counterparts in the locally cached package archives. The
systemd archive's recorded PKGBUILD SHA-256 matches Arch packaging commit
`11924369f62a091abdb6adc1283c930ceb0173b1`,
[`PKGBUILD:21-22,41-42,145-147`](https://gitlab.archlinux.org/archlinux/packaging/packages/systemd/-/blob/11924369f62a091abdb6adc1283c930ceb0173b1/PKGBUILD#L21-42).
The existing user manager reports version `261.3-1-arch`, but its loaded
executable bytes could not be read through `/proc`. The CachyOS bubblewrap
archive's recorded PKGBUILD digest differs from Arch recipe commit
`de3ede1da96bc18e87fe7f6f54ff08b38f814bcf`,
[`PKGBUILD:5-7,24-25,35-44`](https://gitlab.archlinux.org/archlinux/packaging/packages/bubblewrap/-/blob/de3ede1da96bc18e87fe7f6f54ff08b38f814bcf/PKGBUILD#L5-44).
Exact hashes and reproduction are in the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Unknown:** CachyOS bubblewrap build recipe, exact loaded manager identity,
and behavior of the observer on this host. No pin, runtime gate, namespace,
user service, or game state changed.

## 2026-09-12 - Mixed-coordinate capsule provider reference

**Confirmed (synthetic, independent exact reference):** a pinned 3,846-case
binary32 corpus passed through one-triangle normalized scenes under all four
host rounding modes: 15,384 exact-reference provider comparisons with zero
build refusals, unsupported query results, class mismatches, or body-ID mismatches.
The rational oracle finds 1,625 overlaps and 2,221 misses. Provider broad
phase returned zero candidates for 1,004 queries and one candidate for 2,842.
A separately invoked direct interval filter certified 1,215 one-candidate
queries and was ambiguous on 1,627; 12 ambiguous direct checks had no provider
candidate. These counts are identical in all modes. Input SHA-256 is
`0f2df26b8d630403b00c02a1bddcf466499223eef34475a2f0d3695a93c83ab9`.
The fresh portable suite passes **59/59**. Method, source hashes, and exact
limits are in the [mixed-scene experiment](experiments/normalized-mixed-scene-provider-reference.md).

**Inference:** the 1,627 ambiguous one-candidate queries take exact fallback
through the provider's unchanged classifier source path; this is not a
measured internal counter. **Unknown:** frequency in native Skyrim scenes,
native collision representation, and production cache equivalence.

## 2026-09-12 - Retained predicate classes in one-triangle scenes

**Confirmed (synthetic):** five provider workloads reuse the retained thin
coplanar crossing and nonintegral tangent coordinates without translation or
rescaling, add the next smaller binary32 radius and two ordinary controls,
and pass per-query result checks. An independent rational reference establishes
all five exact squared distances/classes. A direct diagnostic interval-filter
call yields ambiguity for the thin crossing, tangent, and ordinary bounds miss;
it certifies the ordinary interior hit and the below-tangent miss. The
below-tangent provider query has zero triangle candidates, so the provider
never reaches the filter for that case. The new two CTests pass; the portable
suite is **58/58**. Source SHA-256 hashes and five-process timing ranges are in
the [scene timing experiment](experiments/normalized-collision-scene-timing.md).

**Inference (source plus direct filter check):** the three ambiguous
one-candidate inputs take the provider's exact fallback. The provider timing
median-of-medians is 5.595 microseconds for the thin crossing, 1.443 for the
face tangent, and 5.771 for the ordinary bounds miss, with visible process
variation. No internal fallback counter was added to the timed path.
**Unknown:** frequency of such cases in native scenes or any native Havok
equivalence.

## 2026-09-12 - Normalized scene rejection and overlap timing

**Confirmed (project-authored synthetic fixture):** a 32-by-32 flat triangular
grid with 1, 4, or 16 layers passed per-query preflight for four separately
timed groups: interior hits, misses within triangle bounds, above-scene misses,
and outside-scene misses. The preflight checks exact expected body sets and
capsule candidate counts. A separate rational reference passes 168 selected
ray/capsule cases; the new smoke and reference CTests bring the portable
Release suite to **56/56 at this checkpoint**. The benchmark used GCC 16.2.1,
CMake 4.4.3, Makefiles, and the AMD Ryzen 7 9800X3D. Source SHA-256 is
`58c64ba878d695da263708b16fbfc5e52bedfaa2635bc56ad17fdf0efe9c67be`.

At 16 layers, medians across three 2,000-query runs are 25.915 microseconds
per ray interior hit query, 17.406 per ray triangle-bounds miss, 5.947 per
capsule interior hit query, and 91.318 per capsule triangle-bounds miss.
Above/outside misses are around 0.050/0.030 microseconds for rays and
0.026 microseconds for capsules. Each capsule bounds-miss group at 16 layers
reports 32,000 candidate triangles and zero hits; all groups have zero
errors. Full fixture, build times, checksums, all layer timings, and
reproduction are in the [timing experiment](experiments/normalized-collision-scene-timing.md).

**Inference:** query class and candidate density strongly affect this
normalized provider's cost. **Unknown:** native Skyrim workload distribution,
native query equivalence, and production collision-cache throughput.

## 2026-09-07 - Public host prerequisite inventory

**Confirmed (read-only):** current bwrap, systemd-run, and systemctl are regular
root-owned `0755` files, but all three differ from their retained exact size
and digest pins. The package database reports bubblewrap `0.12.0-1.1` and
systemd `261.2-1`; it does not establish loaded manager identity or behavioral
compatibility. The [host audit](experiments/cachyos-runtime-prerequisite-audit.md)
records current/pinned identities, source-snapshot hashes, and a staged future
experiment. No pin, runtime gate, namespace, or user-manager state changed.

## 2026-09-07 - Finite ray contact publication under directed rounding

**Confirmed:** a separate 4,000-case maximum-coordinate endpoint audit found
1,000 diagnostic-publication refusals under downward rounding and 1,046 under
upward rounding, with none at nearest or toward-zero. The exact geometry was
valid. An approximate position ratio could cross the finite binary32 limit
before conversion. Exact endpoint copies and segment-bounded interior
diagnostics repair the reduced witnesses through both query APIs.

The expanded reference passes 7,704 inputs across eight policies under each
of the four host modes: **246,528 policy comparisons**, with zero mismatches.
Each mode includes 3,000 mixed-coordinate and 4,000 maximum-coordinate inputs;
input SHA-256 is
`da7cf616d16a3bbd1cd92d8745d37998eaba4619494c6fe3adabab6b383cbe02`.
The rebuilt portable suite passes 54/54 and the six analytic Python checks
pass. The [ray experiment](experiments/normalized-ray-exact-classification.md)
records the initial audit hash, fixed input bits, and reproduction options.
The updated Clang ASan/UBSan BVH tests and 61,632 upward-rounding comparisons
pass. The overridden global-fast-math build passes the same comparisons and
all four focused collision CTests.
**Unknown:** native contact-bit equivalence; interior positions and normals
remain approximate diagnostics.

## 2026-09-07 - Compiler contract and provider timing validation

**Confirmed:** an explicit global-fast-math configuration, overridden by the
core's propagated strict compile/link options, passes all four focused
collision tests. Extended checks pass 4,102 capsule cases (SHA-256
`25f24bc1b652772311d2e0d5015a419609489b6dcedf4c8cec3ee0903b3f8013`) and 29,632 ray
policy comparisons (input SHA-256
`37363496b1a761b8284ff5b127502a88663d5679153b9bdb553c55ce4d386ca6`).
Both include 3,000 mixed-coordinate cases. The normal build-helper run passes
54/54 portable CTests. Synthetic tool routing verifies spaced paths, explicit
generator selection, `VCPKG_ROOT`, and invalid-job refusal.

**Confirmed (upstream documentation):** the helper's `--test-dir` and
`--no-tests=error` options are documented in CMake 3.24.4, commit
`451d1c8b6ccf2ebca0885ef05d9c65da33630411`,
[`Help/manual/ctest.1.rst:356-357,418-424`](https://github.com/Kitware/CMake/blob/451d1c8b6ccf2ebca0885ef05d9c65da33630411/Help/manual/ctest.1.rst#L418).
The option review preserves the declared CMake 3.24 minimum; the executable
build/test evidence in this session uses 3.31.6.

**Confirmed:** the new bounded sloped-tile benchmark builds 2,048 triangles and
1,024 bodies and runs 50,000 queries per shape with no misses or errors. Rays
return 50,048 contacts in 0.193 seconds; capsules return 62,792 body pairs in
0.358 seconds, with 125,952 candidate triangles. Source hashes, checksums,
reproduction, and limits are in the
[timing experiment](experiments/normalized-collision-scene-timing.md).
**Unknown:** representative native workload throughput and native equivalence.

## 2026-09-07 - Exact ray and shared triangle area follow-up

**Confirmed:** the initial 6,200-case boundary-focused ray audit found 1,167
inclusive/two-sided and 369 exclude-end/two-sided class mismatches. The BVH and
brute-force APIs agreed on those wrong answers because their slab and triangle
predicates were shared. Reduced witnesses use only coordinates 0, 1, 2, and
49. Conservative interval slabs and exact integer plane/edge/endpoint decisions
repair them. Exact midpoint certification also prevents double rounding of
binary32 hit fractions, including values just below a midpoint by less than a
binary64 ULP. The independent reference uses integer quotient/remainder.

The ray repair passes 506,560 policy comparisons (63,320 inputs across eight
policies), including 3,000 mixed-coordinate cases; input SHA-256
`8526a93755a9f855f2790ad33c49d3c62b8c9d281197a8a23b5f0a68a99e1e7a`.
With downstream ray behavior checked, shared area validation now admits the
21 nondegenerate triangles previously refused in that mixed-coordinate sample.
Both capsule APIs pass 103,846 cases (37,361 overlaps, 66,485 misses), input
SHA-256 `6b2fc771301b1911dc0fecab40979dbaece8c41f641ca935d4f7310a84b2ae03`.
Provider integration covers newly admitted geometry and repaired ray endpoints;
portable CTest is 54/54. Full reproduction and limits are in the
[ray](experiments/normalized-ray-exact-classification.md) and
[capsule](experiments/normalized-capsule-exact-distance.md) experiments.

**Unknown:** native contact positions/normals, collision membership and order,
Havok margins, and source-equivalent cache production. NGIO commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:169-180,249-278`, delegates ray collection to the engine;
it supplies no exact normalized triangle-predicate specification.

## 2026-09-07 - Normalized capsule arithmetic audit (initial checkpoint)

**Confirmed (synthetic independent reference):** exact `Fraction` feature
enumeration reproduced a false miss caused by a cancelling segment/segment
Gram determinant. A cross-product intermediate repair retained the crossing
but still missed some nonintegral face tangencies through rounded division.
The final kernel selects features and compares squared radius with exact
bounded integers. Its binary64 minimum-distance diagnostic is separate from
classification. The provider uses a certified interval filter with mandatory
exact fallback for uncertain predicates.

Both APIs agree with the oracle on the initial 100,402-case sample (zero
mismatches; 35,966 overlaps). The expanded mixed-exponent corpus passes 2,834
cases under each directed rounding mode and in a Clang ASan/UBSan build.
Fixed provider tests prove that BVH candidate selection and body-pair results
retain both repaired witnesses. Portable CTest at this checkpoint was 53/53.
A repository synthetic
benchmark measures the cost of exact predicates and the classifier speedup;
the [experiment](experiments/normalized-capsule-exact-distance.md) records input
digests, numerical witnesses, commands, timings, and limits.

**Unknown:** this establishes no native triangle-overlap tolerance or scene
equivalence. NGIO commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:372-375,394-413,461-470`, delegates capsule/phantom
construction and penetration collection to native engine calls. Shared
binary64 triangle validation was still a distinct acceptance boundary at this
checkpoint; the exact-area follow-up above retires that limitation.

## 2026-09-07 - Portable restart baseline

**Confirmed (reproducible local tests):** a fresh standalone Release build in
`build/offline-cachyos` succeeds with CMake 3.31.6, GCC 16.2.1, Python 3.14.7,
zlib 1.3.1, OpenSSL 3.6.4, and the retained optional Zydis install. The old build
cache names `/var/home/luke/...`; the current project is under `/home/luke/...`.
Initial CTest passed 51/52. `offline_f284b_bootstrap_tests` failed the exact
Bubblewrap authentication and then dereferenced an empty command, causing
SIGSEGV. The current host's helper has 88,560 bytes; the reviewed helper pin
requires 86,552 bytes. No pin was changed.

After prerequisite-first refusal and separate portable snapshot registration,
`scripts/build-offline.sh --cmake .cache/ogc-tooling/bin/cmake --build-dir
build/offline-cachyos` passes all 52 portable CTests. The pinned-host namespace
test remains explicitly excluded from this result. The separate focused Python
baseline ran 58 tests with six failed assertions in native-entry expectations;
each failure was the changed helper's `f284b-native-namespace-helper-refused`.
Logs are local ignored files under `.cache/session-2026-09-07/` and
`.cache/ogc-baseline-ctest.log`.

**Unknown:** runtime instrumentation compatibility on this host and all
previously unresolved engine collision/loaded-code semantics. This establishes
portable development readiness only. No Skyrim input, user-manager experiment,
or game launch was required.

## 2026-09-01 - F-284C production-shaped sealed staging boundary

**Confirmed (reproducible opt-in live evidence):** the native test-linked
executor authenticates 12 fixed private/artifact labels, carries them with
the accepted 23 joined descriptors across the local systemd 259 user manager
and authenticated held bwrap, and enters the actual service-cgroup and
descriptor-broker lock path. It creates fresh descriptor-rooted runtime and
capture leaves under the exact private parents, stages/re-verifies the fixed
surface, and runs the shared exact-prefix scanner/cleanup boundary against an
inert child. Two distinct exact units passed with `runtime_launched:false`,
`staging_integration:true`, `retry_performed:false`, exact leaf removal,
collection, client EOF/reap, and no hostile marker. The missing-local-input
case and 35-slot malformed-map matrix refused before manager I/O. No private
bytes or captures entered repository evidence; Gamescope/Proton were not
staged or executed.

**Inference:** this retires the process-free staging-layout prerequisite for
the reviewed next step, while the confirmed real-parent proof remains a
runtime-free test boundary. **Unknown:** production runtime cgroup/prefix
ownership cleanup, loaded-code attestation, modlist compatibility, and
production wiring remain unobserved. The broad host `/usr`, `/bin`, `/lib*`,
`/etc`, Python, systemd, and bwrap surfaces are trusted read-only inputs, not
sealed or confidential. Native launch remains gate 0 and no runtime or
unrelated unit was accessed.

Current pins: bootstrap 77,624 bytes/mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`, no Build
ID; manifest
`12be71ea304f469591ad43eb6089700523ceace687e89261d0006b608fa9ba3f`;
lifecycle `aeebc310b8ddaebec5295388d0904650407dc09aafff2a18d0857ef6335a21be`;
descriptor-I/O
`080a1978d189fa93461291609e5de007a388d356a14de617612fd7fd36fea401`; the
fixture-only wrapper is
`d20b2f207698c7bb81001ca864384ac28b727ba5bad145c9d82c757d04b862a4`.

# Historical/superseded - 2026-08-31 - F-284B joined manager-to-bwrap sealed lifecycle proof

**Confirmed (explicit opt-in synthetic live experiment):** the test-linked
native executor snapshots the fixed manifest and 20 project components,
retains their sealed descriptors, and adds an embedded sealed verifier plus a
root-owned/authenticated held `/usr/bin/bwrap` descriptor. A uniquely named
systemd 259 transient user service receives exactly 23 ordered
`LISTEN_*` descriptors: `manifest`, the fixed 20 labels, `verifier`, and
`bwrap`; the fixed name-set digest is
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`.

The verifier checks sealed project identities, held bwrap bytes/mode/size/SHA,
clean interpreter state, and descriptor closure, then executes bwrap only via
`/proc/self/fd/N`. Bubblewrap uses the established private tmpfs roots and
read-only sealed mounts, and invokes the existing sealed
`f284b_fixture_lifecycle`; that lifecycle creates and scans a synthetic private
`/prefix/data/prefix`, proves zero survivors, and runs fixed completion and
outliving-output-holder timeout modes. Its terminal lists the
executed/sourced/validated-only/refused roles and `runtime_launched:false`.
The service uses
bounded `Type=exec`/`KillMode=control-group`/`--collect`, protected home and
system, private tmp/network, no-new-privileges, and restrictive umask.

**Confirmed (barrier/cleanup):** public packet, manifest, lifecycle, helper,
observer, scanner/capture, writer, normalizer, and runner leaves are mutated
after snapshot; output remains the original sealed terminal and retained
hostile startup files leave no marker. Two normal units plus completion and
timeout units prove manager admission, joined lifecycle execution, synthetic
prefix scan/zero-survivor evidence, output EOF, direct reap, and exact
collection. Four additional joined prefix failure modes
(child-before-ready, stall-before-release, no-done, scanner-failure) cross the
same 23-descriptor chain and produce typed refusal with no final lifecycle
terminal or FIFO residue; these are distinct from service-level output-holder
timeout.
Joined missing/duplicate/reordered/swapped/wrong-identity/invalid-bwrap/high-FD
maps refuse before manager I/O. The broad host execution surface is trusted,
not sealed or confidential.

**Confirmed (review correction):** joined tests use a separate mutation
callback whose real `BASH_ENV`/`ENV`, exported-function, and Python
`sitecustomize.py` fixtures write the exact joined marker paths asserted by
normal, completion, timeout, and prefix-failure runs; the fixtures remain
present through collection. The synthetic prefix child now uses private ready/release/done
FIFOs, starts with exact prefix variables, changes cwd before readiness, and
is released, acknowledged, directly reaped, and only then scanned for zero
survivors. The parent pre-opens all three FIFO endpoints read/write and uses
held-descriptor I/O, so FIFO open cannot precede the deadline; the scanner is
given no handshake descriptors. Failure cleanup TERM-polls the exact direct
child, escalates to KILL, waits once exit/zombie is established (the unreaped
child prevents PID reuse), closes descriptors, and verifies FIFO removal. This
is bounded handshake evidence, not a timing heuristic.

**Unknown / boundary:** this retires only the process-free joined prerequisite.
Production runtime lifecycle wiring, actual cgroup/prefix cleanup, runtime
descendants, loaded-code attestation, other-manager portability, and private
inputs remain **Unknown**. No runtime, Fluorine, private run root, or unrelated
user unit was accessed; gate `0` remains closed.

Current joined verifier pins are source 7,767 bytes /
`e3fb73e193bb3f26d19a37ab980a7e5605461fa3f65f4791bb3c657630d1ec32` and
launcher 1,345 bytes /
`74c2309b92ef319338b4e9c1c0b78d47f614fd0103df7cf1028a2540cfc8a48b`.
Current lifecycle, shell-runner, and manifest pins are respectively
`8a69df289a114ef1dc64d033f4da7b9e5423e5aa00e7b59ab8e7b56fa0c163e7`,
`2a7ec76a35d155658271902fbd8770b91efffc27df77a627c0b26f04551fd9e2`, and
`46e8f6e87246c3aca9e3611c8d63b5ab99f30cb1d09a93df0784d0b8b34936cd`.
The historical/superseded checkpoint Release bootstrap was 73,528 bytes, mode
`0755`,
SHA-256 `aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`,
with no ELF Build ID.

# Historical/superseded - 2026-08-31 - F-284B live-but-inert user-manager sealed-descriptor transport

**Confirmed (opt-in synthetic live):** the native test-linked proof snapshots
the manifest and all 20 fixed project components into sealed memfds, retains
them through manager admission, and crosses this host's systemd `259.8-1.fc44`
per-user manager boundary through one collision-resistant transient
`Type=exec` user service. Repeated
`OpenFile=/proc/<caller-pid>/fd/N:<fixed-name>:read-only` properties arrive as
exact ordered `LISTEN_PID`, `LISTEN_FDS`, and `LISTEN_FDNAMES` descriptors. The
embedded verifier confirms 22 descriptors, fixed name-set digest
`a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`, all four
memfd seals, exact UID/mode/size/SHA identities, a clean environment, and
`runtime_launched=false`.

**Confirmed (barrier/attack/cleanup):** after snapshot, the synthetic public
tree is mutated and replaced while actual hostile Bash/Python startup fixtures
remain present; no marker executes and the original sealed bytes arrive at the
service. Missing, duplicate, reordered, swapped, extra, unsealed, wrong-size,
wrong-digest, valid-sealed-unregistered, stale-source, and invalid-unit cases
refuse before manager I/O. Two ordinary runs use distinct units and prove
client reap, output EOF, and exact post-run `not-found` collection. Fixed
test-only service verifiers additionally cover a normal forked child and an
outliving output-holder: the bounded timeout path kills/stops only the exact
unit, then requires EOF, collection, and no proof child.

**Unknown / boundary:** this is host-specific inert descriptor transport and
cleanup evidence. Production helper/lifecycle wiring, runtime cgroup/prefix
cleanup, manager behavior on other hosts, runtime descendants, and all
Steam/Proton/Wine/Gamescope/Skyrim/private-input/loaded-byte behavior remain
**Unknown**. The broad host `/usr`, `/bin`, `/lib*`, `/etc`, systemd clients,
and Python surface is trusted read-only execution input, not sealed project
data or a confidentiality sandbox. Gate `0` remains literal; no runtime,
Fluorine, private run root, or unrelated user unit was accessed.

**Historical checkpoint pins:** canonical Release `build/offline/ogc_f284b_bootstrap` was
73,528 bytes, mode `0755`, SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`, with no
ELF Build ID. The embedded verifier is 4,625 bytes /
`cc0fa59ed05f6d087e93cb59eaa93d7f05fd932036a24bf22f4c21838118f466` and the
launcher is 1,480 bytes /
`20e2bc68dfabe9d1828568971134033811a3524daafbc9fd0fda41ccfb8a7789`.

# Historical/superseded - 2026-08-31 F-284B sealed helper/lifecycle migration

**Confirmed (offline/process-free):** the authenticated native test executor
now mounts the manifest and all 20 generated project identities as read-only
`/sealed/<fixed-label>` data, then invokes the existing
`f284b_fixture_lifecycle` function from the sealed lifecycle shell. After the
one-way barrier the fixture has no project-root or sibling fallback. It
sources the sealed cgroup/observer, process-lifecycle, and LAND shells and
executes the sealed packet, runner, descriptor-I/O broker, fixture-safe root
helper, fake child, normalizer plus its sealed contract/spec dependency,
outcome/lifecycle writers, and prefix scanner/capture. Native C++ validates
the descriptor count/order, expected mode/size/SHA-256, required memfd seals,
and uniqueness before constructing the bwrap vector. The fixed contract
reports executed, sourced, `validated-only`, and intentionally refused roles;
data-only native-probe and v8 validator roles are not overclaimed.

**Confirmed (barrier/attack evidence):** after snapshot the synthetic tree
mutates and replaces packet, manifest, lifecycle, broker, observer,
scanner/capture, root-helper, writer, normalizer dependency, runner, and fake
child leaves. Sealed lifecycle output remains deterministic and no malicious
marker runs. Missing, duplicate, swapped, wrong-size/hash, unsealed, and
unregistered descriptor maps refuse before bwrap. The accepted namespace uses
private tmpfs roots plus broad trusted-host read-only `/usr`, `/bin`, `/lib`,
`/lib64`, and `/etc`; those trusted host paths are not sealed or a
confidentiality sandbox. Namespace-provided `/proc` and `/dev` are plumbing,
not project sources. The process-group/EOF/reap boundary proves only the
inert proof tree, not production cgroup/prefix cleanup.

**Unknown / boundary:** production helper/lifecycle wiring, live manager
transport, cgroup/prefix runtime cleanup, and all runtime/loaded-byte behavior
remain **Unknown**. Public native `--launch` remains literal gate `0` (status
`3`) without namespace/root/runtime creation; wrapper public actions remain
typed refusals `2/2/3` and fixture-only. No runtime, user-systemd, Steam,
Proton, Wine, Gamescope, Skyrim, private run root, or private input was
launched or inspected.

**Historical checkpoint pins:** canonical native Release `build/offline/ogc_f284b_bootstrap`
is 73,528 bytes, mode `0755`, SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`, no ELF
Build ID. Historical runner/packet/lifecycle/manifest identities were 4,868 /
`1e927f5fbb70b9822d6f63bcf7c5dc8f6e669f62e13836b77300b7ac80c1afee`, 22,850 /
`bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13`, 104,270 /
`7a4684c0f4bcc71a2557780a417e3abe29a190f13f456f3f503266df5bd19b84`, and
9,976 / `e7a7c72b26e240896bc3cadf8c3cddc771754f7802b75dd83087a6bd7e3cc966`.

# Historical/superseded - 2026-08-31 F-284B Phase 2 authenticated inert namespace execution

**Confirmed (offline/process-free):** on this host `/usr/bin/bwrap` is
bubblewrap 0.11.0, root-owned mode `0755`, size `86552`, SHA-256
`139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc`. The
test-linked native executor authenticates that descriptor, resets sealed-file
offsets for `--ro-bind-data`, closes every unlisted descriptor, and executes
`/proc/self/fd/N` with an empty environment. Its fixed namespace uses
`--unshare-all --unshare-user --disable-userns --new-session
--die-with-parent`, a tmpfs `/`, broad trusted-host read-only execution
surfaces `/usr`, `/bin`, `/lib`, `/lib64`, `/etc`, `/proc`, and `/dev`, and
private tmpfs `/home`, `/prefix`, and `/runtime`. The host surfaces are not
sealed and are not a confidentiality sandbox. No project-root path is mounted
or included in the verifier contract. The authenticated builder accepts only
`/sealed/<single-safe-name>` destinations (ASCII letters, digits, `.`, `_`,
and `-`); nested, traversal, host/runtime, duplicate, and unsealed overlays
are refused at the builder boundary.

**Confirmed (native barrier):** the sealed Python verifier is itself a
bounded snapshot executed with `/usr/bin/python3 -I` from its descriptor-backed
mount. It validates the manifest and all 20 component labels, sizes, and
SHA-256 identities; proves sealed mounts reject append; writes and reads
private-root markers; checks isolated interpreter/allowlisted environment,
absence of project paths and arbitrary inherited descriptors, and emits the
stable inert result. The native parent drains bounded output, waits at most
three seconds, requires output-pipe EOF and an empty proof process group,
propagates typed child/timeout refusal, applies parent-death SIGKILL, and
reaps the child. Normal and forced-timeout sealed verifier fixtures spawn
descendants which retain the output pipe; the former closes normally and the
latter is group-killed, proving this inert proof-tree cleanup only—not
production cgroup/prefix cleanup.

The synthetic full-project callback mutates every public helper same-inode
after the one-way snapshot barrier and replaces packet, manifest, and
lifecycle leaves. The namespace verifier and sealed packet retain original
bytes; census records 20 components, 21 sealed project descriptors, zero
mutable source descriptors, zero unlisted descriptors, and high snapshot
FDs. Substituted/wrong-mode bwrap, unsealed/missing/high-FD and duplicate or
traversal destination cases are refused. A sealed infinite-loop verifier and
the outliving-descendant fixture prove bounded timeout/reap. These are
process-free tests only. Public native
`--launch` still returns `3` after snapshot and before namespace/root/runtime;
the wrapper remains fixture-only with typed public refusal.

**Unknown / residual:** this test-only seam verifies sealed snapshots but does
not claim production helper/lifecycle migration or wire any runtime launch,
user-systemd manager, Proton/Wine/Gamescope process, Skyrim process, private
mod root, or live loaded-byte observation. Production helper/lifecycle
integration beyond the native sealed packet and future Phase-2 production
namespace wiring remain **Unknown** and gate `0` remains literal.

**Historical artifact identity at that superseded checkpoint:** the deterministic Release
`build/offline/ogc_f284b_bootstrap` is 73,528 bytes, mode `0755`, SHA-256
`14ad73698feb95eb936c321383dc6663eb577df5e01e89a7cdf91c87588e8010`, with no
ELF Build ID. Two clean path-distinct Release builds are byte-identical;
native/configured CTest are `1/1` and `52/52`, and focused
F-284B/runner/v8 is `58/58`.

# Historical/superseded - 2026-08-31 F-284B Phase 1 immutable bootstrap/source execution

**Confirmed (offline/process-free):** the standalone Linux native bootstrap
now clears the inherited environment before any interpreted helper, accepts a
closed fixed action surface, and build-generates relative source identities
(size/mode/SHA-256) from the reviewed manifest-bound helper set. It snapshots
the manifest plus all 20 project components via canonical `O_NOFOLLOW`
sources, bounded `pread`/copy/hash, and sealed memfds. The native packet path
passes only those descriptors and an explicit environment to
`/usr/bin/python3 -I /proc/self/fd/N`; Python immutable mode validates sealed
descriptor contents with offset-independent reads and never resolves a public
component pathname. Native closed launch returns before roots or runtime
children. The shell wrapper is fixture-only and immediately typed-refuses its
three public actions; it never probes or executes a native candidate. CMake
disables build-id metadata and fixes `SOURCE_DATE_EPOCH`; two clean release
builds were byte-identical.

**Confirmed (barriers):** the focused C++ test covers same-inode mutation,
public-leaf replacement, high-FD snapshots under the test RLIMIT, oversize and
identity/digest refusal, full seal checks, strict sealed-mount command shape,
hostile environment execution, and exact gate-0 native refusal. Its synthetic
full-project callback mutates packet/manifest public leaves after snapshot,
captures original sealed packet evidence, and records 21 sealed descriptors
with zero unlisted descriptors after closure. The strict namespace command is
At that historical Phase-1 checkpoint, the public command vector was
construction-only and bwrap was never executed.

**Historical/superseded evidence:** canonical Release artifact
`build/offline/ogc_f284b_bootstrap` is 72,952 bytes,
mode `0755`, SHA-256
`70baa88b410c59bc0dd1a9b44097263b904909e9ab11b6a88e6759eb27866a14` and has
no ELF build-id. Historical source pins at that checkpoint were packet 20,825 bytes
`d2dd2c72198e8339ff6424d7d775d980b0ca3d2d502004b37fd514bcd71fdd54`, runner
4,867 bytes `11da5a7bd5bd9c224ef0447f832d6e9972125ca59ab334b3c6843fd806d71fcc`,
lifecycle 95,336 bytes
`b98acfd2f886a27f7cf225b5a9929b9a63743c06cc73f24d7959fa34ed1cb714`, and
manifest 9,975 bytes
`28c418ce9d1b4f88169dfefc893663f2867b6c365980fbbfa0e1017e80679499`.

**Confirmed (validation):** native bootstrap CTest `1/1`; configured offline
CTest is `52/52`; focused F-284B/runner/v8 is `58/58`; the synthetic
full-project barrier exercises
all three native project-root actions and the hostile direct/native wrapper
boundaries.

**Historical Phase-1 boundary:** the old held-FD behavior was replacement-
resistant but not immutable, and namespace execution had not yet been tested
at that checkpoint. The current Phase-2 entry above records the bounded
process-free proof. Gate `0` remains literal; no runtime, systemd, Steam,
Proton, Wine, Gamescope, Skyrim, or private run root was launched or inspected.

# Historical/superseded - 2026-08-31 F-284B native clean bootstrap and sealed snapshots

**Confirmed (process-free):** `offline/src/F284bBootstrap.cpp` uses OpenSSL
EVP SHA-256 over bounded `pread` input, checks canonical no-follow source
identity before and after copying, and verifies a sealed memfd after copying.
`offline/tools/F284bBootstrapMain.cpp` is the standalone native entry and
clears the process environment before fixed-mode handling. The namespace
builder is command construction only: it pins `/usr/bin/bwrap` by root owner,
mode, size, and SHA-256 and uses private tmpfs and descriptor-backed
`--ro-bind-data` mounts. No runtime branch is reachable; gate `0` remains.

**Historical/superseded validation:** native bootstrap CTest `1/1`; configured offline
CTest `52/52`; focused F-284B/runner/v8 `56/56`; shared observer `99/99` with
one opt-in skip; synthetic-only broad Python `820/820` with six ordinary
skips. No systemd, game, or private-root process was started.

**Unknown:** executing the namespace, manager transport, Proton descendants,
loader activation, and loaded Skyrim bytes remain untested.

# Historical/superseded - 2026-08-31 F-284B consolidated held-surface correction

**Confirmed (process-free):** packet, manifest, shell runner, normalizer,
writers, observer sources, descriptor-I/O, and private-root helpers are
consumed from held descriptor identities with exact size/hash checks at point
of use. The future child boundary revalidates the direct Proton/Gamescope
descriptors and the complete descriptor-relative staged surface. This is
structural admission evidence only; the literal gate is `0` and no runtime or
user-systemd service was started.

**Confirmed (validation):** focused F-284B/runner/v8 is `56/56`; shared
observer coverage is `99/99` with one opt-in real-scope skip; offline CTest is
`51/51`; and the synthetic-only broad selection is `820/820` with six
ordinary skips. The four omitted modules are
`tests.test_get_land_texture_static_ir`,
`tests.test_get_land_texture_zydis_ir`,
`tests.test_get_land_texture_pe_correspondence`, and
`tests.test_land_texture_selection_v7`; they were excluded because their
discovery surface can invoke private-path LAND validation. The five fully
qualified prohibited live systemd IDs are listed in the current CHANGELOG
entry. A prior broad selection read a private versionlib path read-only; no
mutation occurred, and that result is superseded rather than reported as safe
evidence.

**Unknown:** service-manager FD transport, Proton/wineserver reparenting,
actual loader activation, and loaded module bytes remain unobserved.
Older same-day F-284B validation counts below are historical and superseded.

# Historical/superseded - 2026-08-31 F-284B registered descriptor-I/O broker continuation

**Confirmed (process-free):** the inner lock path no longer reopens a second
descriptor-I/O helper into an unregistered FD. It consumes the already held
and manifest-bound `F284B_DESCRIPTOR_IO_FD`, revalidates its identity/size/
digest, and passes that exact FD through the broker. The process-free broker
regression shows the registered descriptor remains usable after sanitization,
while a duplicate not in `F284B_HELD_FDS` and an unrelated inherited FD do not
survive.

**Confirmed (validation):** focused F-284B `34/34`; combined observer/LAND/
F-284B/v8 `187/187` with one opt-in real-scope skip; safe discovery `880/880`
with 15 skips after excluding exactly five prohibited live user-systemd RNAM
tests; offline CTest `51/51`. No runtime or user-systemd harness was run.

**Confirmed (identities):** lifecycle `71629` bytes,
`fa74c440f9a68ef5886a7d03485677094e2e9c5c54dcb7cf1c540f4c2bf3b434`;
runner `6887` bytes,
`423e69b14cbe27700c1c7e30c3332d4b12126f1070faa42b74384781eb462d6c`; and
manifest `9975` bytes,
`5bdfc59105bdabc75aa355dfc6373f64f47b9392268a2416a722ebf827fb8082`.
The readonly gate remains `0`; live manager FD transport and loaded bytes are
**Unknown**.

# Historical/superseded - 2026-08-31 F-284B held-FD scanner and final-child boundary

**Confirmed (process-free):** the descriptor-mode prefix capture helper must
hash an inherited regular-file descriptor without changing its shared offset.
Bounded `os.pread` hashing fixes repeated scanner validation and the actual
shared `observer_prefix_scan` path returns an empty, measured survivor set on
an inert descriptor-rooted temporary tree. A production-shaped `env -i` child
sources the held observer lifecycle descriptor after its public pathname is
replaced and closes the lifecycle, scanner, capture-helper, root-helper,
descriptor-I/O, and other sensitive descriptors while retaining the exact
capture/runtime/overlay and Gamescope/Proton keep-list.

**Confirmed (validation):** F-284B focused coverage is `33/33`; the combined
observer/LAND/F-284B suite is `186/186` with one opt-in real-scope skip; safe
Python discovery is `879/879` with 15 skips after excluding exactly five
prohibited live user-systemd RNAM tests; offline CTest is `51/51`. No runtime
or user-systemd harness was launched. Existing Steam processes were unrelated
and were not touched.

**Confirmed (identities):** descriptor broker `24516` bytes,
`1cfbe376323825e919d36bc9600bdbd31b912481fc06cb93e56a00d8c0866759`;
capture helper `20951` bytes,
`b4767e041566fbfbb1b4e3660747279def5520a32c92d24bb54183d8a4590409`;
lifecycle `71083` bytes,
`a909d749e1cd6ac2a34104654f46cb0779906772de741ce5f46d992aea32b570`;
runner `6887` bytes,
`0b324e8208f87806173a74b436a8c8cf299824dad3eb60e0e9d6e62f99b7261a`; and
manifest `9975` bytes,
`1b77702461cc168ca045732ce6bb8fc45613c496fe8328e47989ec1ed94f8f76`.

**Unknown:** these tests do not establish user-manager FD transport,
Proton/wineserver reparenting, live prefix cleanup, loader compatibility, or
loaded bytes. The schema-8 launch gate remains closed and production
integration remains false.

# Historical/superseded - 2026-08-31 F-284B final identity refresh

**Confirmed (process-free):** after the lock continuation was corrected to
carry the explicit authenticated real-gate marker, all dependent source
identities were refreshed from settled bytes. The descriptor broker is 16533
bytes (`c9041d64f119c1ca58e4d8208d7845499d76d48116e7345b6aa42035651665e9`),
the lifecycle library is 58257 bytes
(`3a0cbb46d2fe1fa096db886501c622b066bb3f92c286e3d2863709b4932883cf`), and
the shell runner is 6887 bytes
(`3590b214c9ca412da133521bde1660a96a06151704df68e737023ad461afc315`).
The 9720-byte manifest binds these values. Focused F-284B/F-284/v8 tests
remain `43/43`; safe discovery is `870/870`, with 15 skips and five
explicitly excluded live user-systemd/real-scope tests. Offline CTest is
`51/51`. This refresh is process-free identity evidence; no runtime was
launched and no retained private root was modified.

# Historical/superseded - 2026-08-31 F-284B held-source boundary repair

**Confirmed (process-free):** `f284b_source_reviewed_observers` now requires
the cgroup shell, process lifecycle shell, and prefix scanner to arrive as
retained descriptor paths. The process-free replacement test swaps the public
leaves after descriptor hold; the original held definitions are sourced and
the unheld call refuses. The lock continuation test executes the actual
descriptor broker chain and verifies parent/lock descriptors survive into the
held source while the launch gate remains explicit.

**Confirmed (process-free):** the runner identity used by the service-side
opener is obtained from the packet code executed through its held descriptor
and its validated manifest component, not from a post-preflight pathname
hash. A mutated same-size runner therefore fails identity comparison before
scope execution. This does not establish user-manager or Proton behavior;
those remain **Unknown** and no runtime was launched.

# Historical/superseded - 2026-08-31 F-284 schema-8 loaded-code attestation machinery

**Confirmed (source and process-free tests):** the schema-8 native mode is
separate from v7 and gates one role/repetition. It validates a bounded in-
memory PE64 header/range and readable executable pages before copying exactly
349 bytes into a fixed buffer and hashing them with Windows CNG BCrypt. The
record is digest-only (`match`, `mismatch`, `unreadable`, or `refused`) and
contains no pointer, path, module base, or byte content. The pure gate tests
cover null base, short image, committed/readable/executable page requirements,
and guard/no-access refusal.

**Confirmed (offline runner):** the exact framed parser accepts only the two
schema-8 admission lines in order, complete LF/CRLF records, and one terminal;
schema-7/unknown namespace and JSON-only inputs refuse. Process-free runner
tests cover preflight with no roots, role-bound fresh roots, shared-lock
contention before creation, malformed/missing fake output, and suppression of
native publication for fake records. No runtime or private capture was made.

**Confirmed (F-284 fake-artifact repair):** fake-child modes no longer produce
production-shaped schema-8 records or call the production contract validator.
Each mode was run through the complete runner and every regular file left in
the capture root was enumerated. The fake record (when present), typed runner
outcome, and lifecycle files were each submitted to production validation and
publication; all were refused, with no `LoadedCodeTerminal.json` or
`LoadedCodeEnvelope.json` created. The fake record uses schema 1,
`native_execution=false`, and a distinct fake event namespace. This is
process-free lifecycle evidence and cannot attest loaded bytes.

**Unknown:** the Windows module identity gate cannot establish the stock disk
hash from the loaded process without an independently authenticated runtime
identity boundary; the runner therefore authenticates external inputs before
the child while the native output reports only its bounded target digest. Live
compatibility, page layout, and loaded digest remain Unknown pending review.

**Confirmed (build boundary):** the pure native memory-gate target configures
and passes CTest `1/1` with four-job bounds. A plugin rebuild was not possible
on this host: the recorded Windows cache references the absent `/work` tree,
and a fresh GNU configure stops at the expected missing Windows SDK
`Windows.h`; no new DLL/ZIP identity is claimed.

**Confirmed (offline hardening):** `VirtualQuery` admission now requires
`MEM_IMAGE` and an allocation base equal to the main module for both the
bounded header and target span. The runner rejects a noncanonical stock-image
or plugin digest before fresh-root creation. Normalizer/publication helpers
use owner-only temporary files with a 16 KiB output cap and a ten-second
supervisor timeout, so helper output cannot become an unbounded in-memory
capture. These are process-free boundary checks; loaded bytes and loader
compatibility remain **Unknown**.

**Correction (process-free launch boundary):** the schema-8 Python
process-group implementation is not an adequate ownership proof for a Proton
launch because wineserver descendants may reparent. The nominal `--launch`
action is therefore explicitly refused before root creation until this mode is
hosted by the reviewed cgroup plus dedicated-prefix scanner/cleanup sequence
used by the LAND runners. The private overlay, dependency set, SKSE-log path,
and cleanup fields in the draft real path are not runtime evidence. No
systemd, Proton, Wine, Gamescope, or Skyrim process was launched.

# Historical/superseded - 2026-08-31 F-284B shell-owned launch-readiness packet

**Confirmed (process-free):** `tools/loaded_code_attestation_launch_packet_f284b.py`
authenticates the sanitized F-284B manifest, all 19 project helper/component
identities, and 11 fixed private runtime input identities before exposing an
admission result. It emits only bounded metadata and the manifest digest; it
does not read private runtime inputs or create roots. The manifest digest is
`3056d4b84c9c748af8f3b2d5aabd31a852fd28bc913abd7d33f6a10cb3334f05` and its
size is 9720 bytes.

**Historical/superseded (process-free):** this earlier record described the
schema-8 shell wrapper as the authority for launch admission. That description
is obsolete: the current reviewed Phase-1 admission entry is the direct
`build/offline/ogc_f284b_bootstrap` ELF. The wrapper's public `--preflight`,
`--print-command`, and `--launch` actions now immediately typed-refuse and
never validate or execute a native candidate; it is fixture-only convenience
for explicit fake-child/fixture-lifecycle actions. The former Python direct
process-group path has been removed, leaving Python preflight/fake-only. The packet records the
reviewed reuse boundary:
`observer-cgroup-scope`, `observer-process-lifecycle`, and
`observer-prefix-process-scan`, with descriptor-rooted private overlay,
terminal-first publication, no activation file, and no retry. The concrete
source-only F-284B lifecycle library re-executes the public runner through
the cgroup bootstrap, holds both fresh roots through parent descriptors,
stages fixed-size/hash/mode dependency files, projects the complete contract
environment, collects the bounded SKSE log, and delegates cleanup to the
shared exact-prefix/pidfd state machine. Its process-free fixture drives the
same transitions with inert cgroup/scanner/child callbacks and records
measured survivor and publication outcomes.

**Unknown:** no live cgroup, Proton, wineserver, prefix, or loader behavior is
observed by this packet. The fixture does not authorize a user-systemd
harness or a runtime launch; the readonly gate remains zero. One future run
requires independent review of the packet and explicit enablement after the
authenticated lifecycle boundary is approved.

**Confirmed (identity/lifecycle correction, F-284 design history):** the
native terminal binds the stable artifact-contract digest rather than a
self-referential DLL digest. The earlier Python draft externally hashed the
supplied rebuilt DLL and described a private overlay, SKSE log collection, and
process-group cleanup. F-284B closes that direct draft and binds the future
shell-owned implementation to the reviewed cgroup, exact-prefix scanner, and
pidfd cleanup packet. No child-group or cleanup behavior is runtime evidence;
loader compatibility and live bytes remain **Unknown**.

**Confirmed (process-free admission correction):** source paths are required
to be absolute canonical non-symlinks and every supplied hash is compared to
the fixed manifest identity before scope bootstrap; the inner re-exec repeats
the complete 34-value packet check before fresh roots. The exact review token
crosses `env -i` as a bounded argv field and is set only after the inner marker
is authenticated. Root-owned Gamescope and user-owned private sources are
distinct owner classes; descriptor copies use shell mode strings and verify
the held destination after writing. This does not establish runtime behavior.

**Confirmed (process-free post-capture failure finalizer):** the shell state
machine now has one guarded fallback after measured, exactly-once cleanup. For
setup refusal, missing/invalid native log, or terminal publication failure when
no native terminal is durable, it publishes a descriptor-rooted malformed
runner outcome and malformed lifecycle. If a native terminal is durable but
envelope/publication fails, it publishes only the typed runner failure and
leaves lifecycle absent. Writer failures are not masked into a coherent result;
terminal-first ordering and no-retry behavior are covered by focused
state-machine regressions. Current focused coverage is `43/43`; safe discovery
is `868/868` with 16 skips and five prohibited user-systemd/real-scope tests
excluded. Existing offline CTest is `51/51`, and fresh schema-8 CTest is
`3/3`. No runtime or user-systemd harness was launched.

# 2026-08-31 - F-283 on-disk PE correspondence audit

**Confirmed (read-only static evidence):** the authenticated AE
`1.6.1170.0` image maps Address Library ID `13348` to RVA `0x1A0450`; the
adjacent ID is `13349`/`0x1A05C0`; and the exact `.pdata` interval remains
349 bytes with SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`. The
PE parser found a single raw-backed executable section for the target. At the
preferred image base, ordinary section mapping preserves the interval exactly
(`mapped_equals_raw=true`) and produces zero zero-fill bytes.

**Confirmed (bounded relocation audit):** the base-relocation directory has
`967` blocks and `169714` records: `169254` are x64 `DIR64` and `460` are
`ABSOLUTE`. No relocation patch span intersects the target. Import,
base-relocation, load-config, IAT, and delay-import directory ranges were
also bounded and none overlaps the target. The analyzer emits no PE bytes,
paths, section names, operands, pointers, or relocation addresses.

**Conclusion:** ordinary section mapping and base relocations cannot explain a
changed target interval within this explicitly scoped audit. This is a static
mapping conclusion, not live-memory evidence. **Unknown:** whether an
on-disk/loaded representation gap, DRM/packing/transformation, Address
Library/runtime mismatch, or another loader/self-modification mechanism is
responsible. The retained evidence has no qualifying loaded-module/RVA byte
attestation; no private logs were copied or modified. The canonical result is
`standard-section-mapping-preserves-interval`, while selection remains
`not-admitted` and production integration remains false.

Two complete authenticated outputs matched byte-for-byte, the canonical spec
validated against both external inputs, and focused F-283 tests passed `9/9`.
No runtime or run-03 was performed. The smallest next question is one newly
reviewed minimal loaded-code byte attestation, not another blind fingerprint;
it is not authorized by this entry.

# 2026-08-31 - F-282A sealed-byte hash binding and representation finding

**Confirmed (native, process-free):** the production descriptor boundary now
computes a bounded SHA-256 over the exact 349 bytes read from its sealed
descriptor and requires that digest to equal both the caller assertion and
the canonical interval digest. A project-authored noncanonical 349-byte
sealed vector with the canonical asserted digest is refused as
`expected-hash`, with no semantic facts. The unbound `Decode` API remains
explicitly limited to synthetic unit vectors.

**Confirmed (real input, process-free):** the pinned Zydis result remains
`decode-failed` at offset `4`, repeated byte-identically, with zero reachable
facts. The exact authenticated on-disk interval is not a valid contiguous x64
function body at offset `4`. This corrects the earlier “decoder coverage”
interpretation; it does not claim to identify why the on-disk interval and a
loaded function could differ.

**Unknown:** an on-disk/loaded-code representation gap, DRM/packing/
transformation, and unresolved Address Library meaning are all live
possibilities; no cause is selected. The bounded next action is
`on-disk-to-loaded-code-correspondence-audit`, but it must not begin until
independent review passes this repair. Production integration remains false;
no runtime or run-03 was performed. Safe full Python discovery is `823/823`
with 11 prohibited user-systemd skips.

# 2026-08-31 - F-282 initial sealed-input Zydis recovery (superseded by F-282A)

**Confirmed (read-only inputs):** F-281's authenticated AE `1.6.1170.0`
image/Address Library identities map ID `13348` to RVA `0x1A0450` and the
adjacent ID `13349` to `0x1A05C0`. The exact `.pdata` interval remains
`0x1A0450..0x1A05AD`, 349 bytes, SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.

**Confirmed (native helper):** `offline/src/GetLandTextureZydis.cpp` uses
pinned Zydis `4.1.1` and a bounded reachable-CFG worklist. Its public CLI
accepts only an inherited descriptor, exact size, and the expected interval
digest; it does not accept a game path or serialize bytes, operands, pointers,
or strings from the input. Input descriptors must be sealed against writes,
growth, and shrinkage. The project-built helper identity is size `424880`,
mode `0755`, SHA-256
`52ca369a52b55320b5435c80f7677166721b72db0fcd764344340fa829820e82`.

**Confirmed (process-free real-input result):** two authenticated supervisor
analyses are byte-identical. Zydis fails at offset `4` with
`decode-failed`; no reachable instruction or CFG fact is admitted. This
supersedes neither the earlier objdump refusal nor runtime behavior; it is a
separate decoder result from the same immutable interval.

**Inference:** no direct helper target can be ranked from this refusal.
**Unknown:** the loaded-code correspondence, remaining control flow, field
ownership, helper effects, coordinate/neighbor semantics, interpolation,
weighting, ties, and texture identity. Production integration remains false
and no runtime or run-03 is justified.

Focused F-282 tests are `8/8`; the native/Python CTest boundary is `2/2`, the
existing offline CTest is `48/48`, and safe full Python discovery is `822/822`
with 11 prohibited user-systemd skips.

# 2026-08-31 - F-281A authenticated static GetLandTexture decoder

**Confirmed (read-only inputs):** the explicit stock Skyrim AE image has size
37,157,144 and SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`; the
explicit Address Library file has size 795,129 and SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
The bounded decoders reproduce runtime `1.6.1170.0`, Address Library ID
`13348 -> 0x1A0450`, adjacent ID `13349 -> 0x1A05C0`, and one `.pdata`
covering interval `0x1A0450..0x1A05AD` (349 bytes). The interval digest is
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.

**Confirmed (project analyzer/tests):**
`tools/get_land_texture_static_ir.py` authenticates both files through
owner/read-only, bounded, no-follow descriptors and emits no bytes, pointers,
records, or paths. It copies the authenticated image into a sealed memfd for
decoding and revalidates the seals, identity, and digest after the child exits;
the caller pathname is never reopened by the decoder. The canonical
`tools/get_land_texture_static_ir_spec.json` and validator reject unknown or
duplicate fields, wrong identities, overlapping/gapped instructions, CFG
escapes, unsupported calls/effects, and boundary mutations. Two analyzer runs
are byte-identical. Authenticated GNU objdump returns a bounded listing, but
the first target instruction is undecodable, so the result is specifically
`decoder-undecodable-instruction` before CFG analysis. This does not establish
an encoding, encryption, or runtime behavior.

**Confirmed (boundary):**
`tools/evaluate_get_land_texture_static.py` is fail-closed: it reports
`selection=not-admitted` and `production_integration=false`. The v7 bridge
retains only the bounded provenance labels K0/K1/K2 after pointer-other,
zero-form-ID, and no-or-empty-source gates. Controlled pointers and empty,
other, or invalid content refuse; no label is a sampler result.

**Inference:** static identity and ABI evidence authenticate the function
boundary, but do not establish its selector semantics. **Unknown:** the
function's decoded control flow, coordinate/neighbor helper, interpolation,
weighting, ties, anonymous content/source, and general modlist behavior. The
next smallest decisive experiment is a newly reviewed decoder capable of
recovering instruction boundaries for this exact window; no runtime or run-03
was launched.

# 2026-08-31 - F-280 run-02 refusal and exact production framing

**Confirmed (retained private evidence):** exactly one reviewed `run-02`
command exited `1` after `25.479` seconds, without retry. The native raw log
is 1173 bytes, mode `0600`, SHA-256
`8f79d93bb691e6a9ee68c4e32ace83331a0d4574b1de2b63a3db8882ef7b0718`.
Setup telemetry is 151 bytes, mode `0600`, SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`.
The Proton log is 338876 bytes, mode `0600`, SHA-256
`d931af1c7267739e3130ff8ad3d60c17b9dde64e3ca913868316cc101cebb91c`;
Gamescope is an empty mode-0600 log. No relevant survivor was observed.
These metadata facts were recorded without copying private log contents into
the repository.

**Confirmed (retained native terminal):** the plugin reached the exact v7
active/admitted gate, then emitted one schema-7 refusal for `run-02`,
repetition `2`, case `2`, point `2`, with zero observations. The bounded
diagnostic state was pointer `other`, nested ID `zero-form-id`, nested source
`no-or-empty-source`, and content `other-content`, with failure
`unexpected-texture-provenance-anonymous-content-other-refused`. No typed
terminal/envelope/lifecycle publication was present in the retained run.

**Confirmed (offline parser repair):** the v7 production normalizer now
authenticates only the exact bounded spdlog startup, active-contract, and
admitted-gate messages. Their timestamp/level prefix, exact runtime,
contract, artifact, size, role, uniqueness, and order before the terminal are
checked; malformed or unknown v7 namespace lines, duplicate/missing/reordered
messages, and extra v7 JSON/events refuse. Unrelated non-namespace logger
lines retain the historical discard behavior. Complete LF/CRLF records are
accepted only when the payload ends in LF; truncated or lone-CR records
refuse. JSON-only input is limited to explicit terminal/validate-only
`--json-only-test`; ordinary `--finalize` never enables it. The retained raw
was read-only validated through both terminal and refusal-envelope CLI modes,
yielding the exact refusal and zero observations.

Focused v7 tests pass `24/24`; the combined v6/v7 parser regression passes
`35/35`, and the existing native offline CTest remains `48/48`. The safe
Python suite passed `771/771` with seven skips; only the prohibited
user-systemd harness tests were excluded. No native inputs changed, so
artifact identities remain unchanged.

**Conclusion (bounded fixture provenance):** `other-content` rejects the last
inexpensive content-fingerprint/provenance route for this fixture. It means
only that no exact K0/K1/K2 slot-0 match reached the bounded classifier; it
does not prove DDS nonloading, total texture absence, or general LAND
selection behavior. No run-03 repetition is recommended without a new
hypothesis. The next highest-value work is function-level reconstruction and
newly reviewed static/controlled evidence.

**Unknown:** anonymous nested content bytes/source, `GetLandTexture`
weighting, interpolation, ties, and general-modlist semantics remain
unobserved.

# 2026-08-31 - F-279 descriptor-rooted v7 child boundary and finalizer status repair

**Confirmed (process-free):** once v7 holds the fresh runtime and capture
descriptors, its critical child-facing paths are `/proc/<supervisor>/fd/<fd>`
descendants. The overlay builder/validator, private prefix, activation file,
HOME/WINEPREFIX/CompatData, native and Proton/Gamescope log paths, child
working directory/overlay loader, cleanup scope, and v7 publishers use those
stable descriptor roots. Public capture/runtime leaves are rechecked for
canonical non-symlink device/inode/owner/mode identity before and after each
publication and are not used as the child redirect. Process-free hooks swap
the public leaf during staging, before the child boundary, and before
publication; v7 exits nonzero and the replacement receives no evidence.

**Confirmed (process-free):** `observer-land-v7-finalization.sh` now has a
closed status vocabulary: rc `0` is a fully validated complete terminal and
envelope, rc `1` is reserved for a fully validated native refusal pair, rc `2`
is terminal validation/publication failure, rc `3` is envelope failure, and rc
`4` is fallback runner-outcome publication failure. Terminal and envelope
boundaries each revalidate the held capture descriptor. Lifecycle publication
is suppressed for every rc `>=2`; if envelope publication collides, the
terminal remains durable but is classified incomplete rather than refusal.

Focused v7 tests were initially `22/22`; the follow-up is `23/23` and full
Python discovery is `792/792` with seven skips, including descriptor-root
swaps, exact activation containment, and terminal/envelope collision faults.
These are fake/process-free checks only. No Skyrim,
Proton, Wine, Steam, Gamescope, or new runtime process was launched, and the
retained one-shot private roots were not modified.

**Unknown:** process-free descriptor checks do not establish Proton path
resolution, Skyrim loader compatibility, Plugins.txt activation, TX00/DDS
loading, native terminal production, or content/sampler behavior. One future
controlled run requires a new independent review and explicit authorization.

**Confirmed (process-free follow-up):** a descriptor-rooted prefix and
activation pair is checked without resolving either side through `/proc`.
The validator compares the exact descriptor anchor lexically and accepts only
the fixed Plugins.txt suffix, while rejecting alternate PID/FD anchors,
public/descriptor mixing, traversal, NUL, symlink, replacement, and wrong
suffix inputs. The direct staged-launch-surface CLI path passed with an open
held descriptor and no child process. A malformed fake native log with an
injected fallback outcome writer failure now exits exactly `4`, after no
terminal/envelope/lifecycle publication; this required removing an internal
Bash `set -e` mutation from the outcome function so the caller owns rc
mapping.

# 2026-08-31 - F-278 v7 role binding and authenticated publication repair

**Confirmed (process-free):** the v7 shell now validates a closed role-bound
leaf shape, requires identical capture/runtime basenames, and performs that
pair check before creating either fresh root. Creation calls `mkdir` through
the held canonical private-parent descriptor, records the resulting
device/inode/owner/mode identity, and retains it as the only acceptable later
hold identity. The bounded test hook renames the created leaf and installs a
same-UID replacement; the later descriptor admission refuses before overlay,
asset, or child work. Bash cannot return an `O_NOFOLLOW` directory descriptor
from a short-lived helper, so this is explicitly detect-and-refuse with a
small scheduler window between `mkdirat`-equivalent shell invocation and the
hold; no atomicity claim is made.

**Confirmed (process-free):** `write_land_texture_selection_v7_runner_outcome.py`,
`write_land_texture_selection_v7_lifecycle.py`, and the v7 normalizer
publication path accept expected directory FD/device/inode facts. Real-shell
calls always provide them. The writers validate owner-only mode, canonical
non-symlink pathname, held descriptor identity, and post-write identity, then
open output basenames descriptor-relatively with no-follow/exclusive flags.
The v7 normalizer likewise rejects pathname-only output unless its explicit
`--path-only-test` switch is supplied; it is not a real-runner fallback.
The v7 shell checks the capture pathname against its held descriptor before and
after outcome, lifecycle, and finalizer transactions. Fault injection covered
wrong device/inode, pre-existing terminal, symlink swap, rename/recreate, and
writer failures. Outcome failure leaves no lifecycle; lifecycle failure leaves
the already durable terminal/envelope. No existing record is overwritten.

**Confirmed (process-free):** focused v7 coverage is now 21/21 and full
Python discovery is 790/790 with seven skips. Existing native offline CTest is
48/48; the helper and publication tooling do not alter native inputs. The fake
child-only hooks are not launch authorization; no Skyrim, Proton, Wine,
Gamescope, Steam, or runtime process was started and no retained private root
was changed. The v7 native DLL/ZIP and fixture/DDS identities remain unchanged.

**Unknown:** no runtime conclusion follows for loader/Data resolution,
activation, TX00/DDS loading, native content classification, or production
sampler behavior. Independent review remains required for any future run.

# 2026-08-31 - F-277 retained v7 run aftermath and bounded failure publication

**Confirmed (retained private evidence):** one and only one v7 `run-01` was
launched, with no retry; it exited `1` after `8.87` seconds. The retained
capture has owner-only setup telemetry (schema 1, 151 bytes), a Proton log,
and an empty Gamescope log, with the exact file identities recorded in the
F-277 changelog entry. There is no `GrassOracle.raw.log`, `LandTerminal.json`,
or `LandLifecycle.json` in the retained roots. The Proton log has no Skyrim or
SKSE loader command token, and no matching current survivor was observed.
These statements are absence/metadata facts only; no raw private log content
is copied into tracked documentation.

**Confirmed (static differential):** frozen v2-v6 runners admit a canonical,
owner-only `XDG_RUNTIME_DIR` and pass it through their `env -i` Gamescope
boundary. The v7 source omitted that projection. The current host value is a
canonical owner-1000 mode-`0700` directory, but host state is not runtime
evidence.

**Inference:** the missing XDG projection is a plausible contributor to the
early exit, but the retained run does not establish causality. **Confirmed
(offline repair):** the v7 runner now projects only the same bounded value and
publishes a privacy-bounded runner-terminal/lifecycle pair for pre-log child
exit, missing log, and invalid log. The terminal is written before lifecycle;
child wait status, launch stage, cleanup status, retention status, observed
survivor count, and `retry_performed=false` are typed fields. Fake tests cover
successful and failed cleanup/survivor inputs without a runtime.

**Unknown:** the single run produced no native v7 observation, so TX00/DDS
acceptance, plugin activation in Skyrim, native terminal production, and
content preservation remain Unknown. No second run is authorized here.

Offline validation for this repair: focused v7 `17/17`; full Python discovery
`786/786` with seven skips; native offline CTest `48/48`; `bash -n`, Python
`compileall`, and `git diff --check` passed. No runtime process was launched.

**Confirmed (process-free follow-up):** source inspection found that the real
poll loop only used `observer_child_reaped_or_gone`, which does not set a wait
status. v7 now clears `OBSERVER_WAIT_STATUS` before child creation and invokes
`observer_reap_child_if_safe "$child_pid" "$launcher_starttime"` on the exact
tracked launcher exit. The launcher PID/starttime are cleared only after a
successful reap; prefix descendant cleanup remains shared. The equivalent
harness pre-seeded wait status `0`, observed a direct child exit `42`, and
published `42`; an unavailable identity published `null` without reuse of the
seed. Focused v7 is now `17/17`; no runtime or retained root was touched.

# 2026-08-31 - F-276 v7 shared LAND lock and setup telemetry repair (process-free)

**Confirmed (process-free):** the v7 runner now resolves and holds
`runtime/private/.land-v2-native.lock`, exactly matching the frozen v2/v6
canonical lock protocol. Static and live flock contention checks demonstrate
that either side blocks the other before v7 roots or staging are created; the
ignored stale project-root lock was removed and v7 no longer references it.

**Confirmed (process-free):** v7 sources
`observer-collision-runner-lifecycle.sh` and supplies the shared setup writer
with its held capture descriptor plus device/inode identity. The focused
bridge test publishes `PrelaunchSetup.json` only through that descriptor and
rejects missing, device-mismatched, and inode-mismatched facts. The frozen v2/v6
bridge tests remain passing.

**Unknown:** these are process-free boundary checks only. No child was
launched, so runtime registry behavior, loader/Data resolution, activation,
TX00/DDS acceptance, native terminal output, and survivor behavior remain
Unknown.

Validation counts for this repair: focused v7 `14/14`; v7/v6/shared bridge
`99/99`; combined v2-v7/lifecycle `200/200` with one skip; full Python
discovery `783/783` with seven skips. Shell syntax, Python compilation, and
diff checks also passed.

# 2026-08-31 - F-275 v7 authenticated real-child boundary (process-free)

**Confirmed (process-free):** the real-child environment is generated by the
v7 runner's `environment_contract("run-01")` projection and consumed as the
same shell array. The exact nine contract keys include
`GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID`; focused tests reject missing, extra,
cross-version, and mismatched contract arguments.

**Confirmed (process-free):** a v6-shaped private overlay builder binds the
source executable tree read-only, creates a private `Data` tree, stages only
the authenticated v7 fixture/DDS/DLL/Address Library inputs, and writes the
exact six-entry activation list (five masters plus the controlled fixture) to
the dedicated prefix AppData location. Validation rejects detached runtime
`Data`, stale activation content, symlink/race/layout changes, wrong staged
file modes, and source loader invocation. The real command resolves the
overlay loader through the authenticated Gamescope/headless launcher.

**Confirmed (process-free):** fake v7 lifecycle tests cover complete, typed
refused, malformed, outliving-descendant, and bounded-timeout children. The
shared v6 prefix lifecycle performs bounded waits, exact-prefix pidfd cleanup,
post-cleanup scans, and reports the observed survivor count; if the
authenticated scan scope is absent, the runner fails closed instead of
publishing a synthetic zero. An unrelated
lookalike prefix is outside the cleanup match. A host-hardening case where an
unrelated same-UID process denies `/proc/*/environ` is skipped as non-candidate;
Wine-like or runtime-cwd candidates remain fail-closed.

**Confirmed (process-free):** the real branch also reuses the v6 authenticated
private-prefix registry add/readback boundary in setup-only mode. The registry
value is the canonical overlay path, and this call returns before v7-specific
fixture/DDS staging; no v6 overlay rewrite is performed.
The same checkpoints revalidate the pinned dependency sizes/modes as well as
hashes and canonical paths (the selected Proton ntdll inputs are observed
mode `0555`); generated Proton prefix directories retain only the v6
no-group/other-write invariant.

**Unknown:** no real child was launched. Runtime loader/Data resolution,
Plugins.txt behavior inside Skyrim, synthetic DDS/TX00 loadability, terminal
production, and native survivor behavior remain runtime-Unknown. Another
independent review is required before one future controlled run.

Commands run for this boundary:

    python3 -m unittest -q tests.test_land_texture_selection_v7  # 12/12
    python3 -m unittest -q tests.test_observer_prefix_process_scan tests.test_observer_cgroup_scope  # 79/79, 1 skip
    python3 -m unittest discover -s tests -p 'test_*.py' -q  # 781 passed, 7 skips
    bash -n scripts/run-oracle-land-texture-v7-isolated.sh

# 2026-08-31 - F-274 v7 lifecycle and pointer-match repair (offline)

**Confirmed:** the v7 runner now creates fresh canonical `land-v7-*` capture
and runtime roots only after acquiring `.land-v2-native.lock`. Exclusive
creation, exact mode `0700`, held directory descriptors, and device/inode
checks reject pre-existing, wrong-mode, non-empty, or symlinked roots. The
authenticated ESP, DLL, Address Library dependency, and three generated DDS
assets are revalidated at staging, prelaunch, post-child, and retained
post-cleanup checkpoints. The fake child is project-owned and process-free;
the real child remains behind explicit independent review approval.

**Confirmed:** fake complete, refusal, and malformed children exercised the
actual v7 normalizer/finalizer. Complete returned `0` with 25 observations;
typed refusal and malformed terminal returned `1`; no retry occurred and each
retained lifecycle record had zero survivors. A native controlled nested TXST
pointer match now returns the fixed refusal
`unexpected-texture-provenance-anonymous-nested-texture-set-refused`; only
pointer-other/zero-ID/no-source plus successful bounded TX00 classification
can emit anonymous nested content.

Commands run offline:

    python3 -m unittest -v tests.test_land_texture_selection_v7  # 10/10 passed
    python3 -m unittest discover -s tests -p 'test_*.py' -v  # 779 passed, 7 skipped
    scripts/run-oracle-land-texture-v7-isolated.sh run-02 CAPTURE --launch --fake-child complete --runtime-root RUNTIME  # exit 0
    scripts/run-oracle-land-texture-v7-isolated.sh run-02 CAPTURE --launch --fake-child refused --runtime-root RUNTIME  # exit 1
    scripts/run-oracle-land-texture-v7-isolated.sh run-02 CAPTURE --launch --fake-child malformed --runtime-root RUNTIME  # exit 1
    bash -n scripts/run-oracle-land-texture-v7-isolated.sh

The current Windows rebuild is `GrassOracle.dll` mode `0755`, size `1516032`,
SHA-256
`e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360`; ZIP
mode `0644`, size `518116`, SHA-256
`d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b`, with an
embedded DLL hash match. No Skyrim, Proton, Wine, Steam, Gamescope, or runtime
process was launched.

# 2026-08-31 - F-273 v7 content-fingerprint implementation (offline)

**Confirmed:** the repaired v7 generator starts from the frozen v5 artifact
(121242 bytes, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`) and
inserts exactly one `TX00` subrecord into each K0/K1/K2 TXST. The centralized
differential validator rejects mutations to headers, TX00 targets, and
LAND/CELL/BTXT/ATXT/VTXT surfaces. The v7 artifact is 121344 bytes, SHA-256
`833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953`; its
semantic manifest is SHA-256
`7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57`.

**Confirmed:** deterministic project-authored DDS construction is independent
of Skyrim inputs. Each 4x4 BC1/DXT1 asset is exactly 136 bytes and is validated
for full header/format/block identity and path/hash binding. K0/K1/K2 hashes
are respectively
`1805c8774fd5de590a9691956199a803e00206f3b2fcffb4e503e055a34fa889`,
`fb18961aad6a39f4c885592094c879a507909760390079bae637ad12a925925d`, and
`a6da9ebe23ac57945e2553114663a7689419c7c8565f2827d6175d3f8e8aec2e`.

**Confirmed:** the native v7 probe uses schema 7 and the C++ bounded content
helper after the v6 anonymous zero-ID/no-source/pointer-other gate. The
process-free runner verifies/stages the asset tree and uses terminal-first
normalization. No runtime was launched. A future run requires independent
review; this evidence does not establish runtime loadability or selection.

**Evidence pins:** xEdit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbDefinitionsTES5.pas:5258-5277`; Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8`, `TextureSet.xml:3-16`; CommonLib
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESTexture.h:9-29` and `include/RE/B/BSFixedString.h:107-152`.

# 2026-08-29 - F-272 retained v6 run closeout and finalization boundary

**Confirmed (retained runtime):** exactly one authorized v6 `run-01` completed
with exit `1` after approximately `23.8` seconds. Cleanup and retention were
both `0`; no in-scope process survived and no retry was performed. The
retained private raw log is mode `0600`, size `1143`, SHA-256
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; its
Proton log is mode `0600`, size `344652`, SHA-256
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
Prelaunch is mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
NativeRunOutcome is mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, with
the stale `admission`/`staged-surface-failed` classification. No typed
`LandTerminal.json` or `LandEnvelope.json` was published in the retained
capture; it remains untouched and private.

**Confirmed (bounded terminal facts):** offline validation of the retained raw
terminal succeeds through the explicit terminal projection and yields schema 6,
case/point `2/2`, status `refused`, observation count `0`, pointer `other`,
nested ID `zero-form-id`, and nested source `no-or-empty-source`. The result
rejects controlled nested TXST pointer/reference and fixture-source provenance
for this fixture/run. It does not prove a clone, synthesis, content value,
asset identity, or `GetLandTexture` selection rule; those remain **Unknown**.

**Confirmed (diagnosis and repair):** the executed finalization did not produce
typed artifacts because its envelope-validation composition rejected the
expected refused diagnostic before terminal-first publication. The current
v6 finalizer now validates the terminal first and uses the separate strict
`--refusal-envelope` operation for the exact nested diagnostic refusal. The
default normalizer path accepts complete observations only; generic refusal
terminals cannot be published as envelopes. Valid diagnostic refusal output is
published to individually owner-exclusive `LandTerminal.json` and
`LandEnvelope.json` files, then reports `terminal` /
`valid-terminal-refused` / `failed` with zero observations. Invalid or
cross-version input remains `native-log` / `native-log-refused` and publishes
neither typed file. Individual publication is atomic/exclusive; no claim of a
two-file transaction is made. The v2-v5 finalization paths were not changed.

**Design only (v7 boundary):** pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` at
`Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`, Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` at `TextureSet.xml:3-16` and
`LandscapeTexture.xml:3-19`, and CommonLib commit
`b93280e832f263dbef44e44cbe2936622a02f91a` at `BGSTextureSet.h:13-56` and
`TESLandTexture.h:16-50` establish the bounded TXST/TNAM/schema fields. They
do not establish that a missing-path, project-owned TXST can be loaded into a
runtime clone or that its content remains observable. A future v7 may be
considered only after proving a safe public scalar/content field, preferably a
closed synthetic project-owned TX00 string or equivalent with no redistributed
asset. A content match would establish at most nested TXST-content provenance,
not FormID/pointer identity or the LAND selection rule. If safe runtime
loading cannot be justified, v7 must remain blocked rather than inventing
assets or defaults.

# 2026-08-29 - F-272 v0.3.75 v6 nested texture-set provenance boundary

**Confirmed (retained runtime):** the reviewed v0.3.74 v5 run reached fixture
admission and refused at case/point `2/2` with zero observations and
`unexpected-texture-provenance-anonymous-texture-set-refused`. The private
raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; the
Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.
Cleanup and retention succeeded; no retry occurred. The returned anonymous
object had a non-controlled nested texture-set pointer. Nested identity and
engine selection remain **Unknown**.

**Confirmed (source/implementation):** pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` exposes the public `TESForm`
`GetFormID`/`sourceFiles` surface at `include/RE/T/TESForm.h:273-301,352-360`
and the `BGSTextureSet` form at `include/RE/B/BGSTextureSet.h:13-56`.
The v6 native probe calls the shared pure classifier in
`src/NestedLandTextureProvenance.cpp`; executable host/CTest coverage exercises
all pointer, ID, source, and contradiction branches. v6 reuses the exact v5
fixture (size `121242`, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`) and
manifest SHA-256
`67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.

**Confirmed (offline build):** the v0.3.75 PE64 DLL is mode `0755`, size
`1485312`, SHA-256
`568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a`; the
package is mode `0644`, size `509952`, SHA-256
`e6042b880e754beab94244f4dd223d3a0e43e7644add1bbd36839aedaffd6443`.
No runtime was launched during the implementation/build portion. The single
retained v6 run and its post-run publication repair are recorded above; no
additional v6 retry is authorized.

**Confirmed (offline repair):** v6 validates the complete held native log and
the terminal projection before publishing either typed result. A valid
schema-6 refusal is published to both `LandTerminal.json` and
`LandEnvelope.json`, then exits nonzero with lifecycle outcome
`terminal`/`valid-terminal-refused`/`failed`; a malformed or unnormalizable
log remains `native-log`/`native-log-refused` and publishes neither typed
result. This vocabulary is isolated in the authenticated v6 writer (SHA-256
`4bfde7a48d8470d94e411583af9189c279561bbab9c4652683e0a2c729557651`) so the
frozen v2-v5 runners keep their existing writer contract.

**Confirmed (source and executable tests):** CommonLib's public source array
can contain one entry whose pointer is null; the v6 source classifier now maps
that state to `no-or-empty-source` before comparing fixture ownership. The
native probe calls the same pure `ClassifyNestedSourceRelation` helper used by
the executable CTest and the Python model. This is a source/contract boundary,
not evidence about Skyrim's texture selection semantics.

# 2026-08-29 - F-271 retained v0.3.74 v5 diagnostic run

**Confirmed (retained runtime):** exactly one authorized v5 `run-01` reached
the lifecycle/main-menu and v5 fixture/plugin admission gates, then failed
closed at case/point `2/2` with schema-5 terminal status `refused`,
`observation_count=0`, and fixed failure
`unexpected-texture-provenance-anonymous-texture-set-refused`. Capture
`captures/private/land-v5-run-01-20260829T043047Z` and matching private
runtime are retained. Command exit was `1` after approximately 24.4 seconds;
cleanup and retention statuses were `0`; no in-scope process survived. The
mode-`0600`, size-`150` Prelaunch artifact SHA-256 is
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`; the
mode-`0600`, size-`182` NativeRunOutcome SHA-256 is
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; the
mode-`0600`, size-`991` raw plugin-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; and the
mode-`0600`, size-`345297` Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.
No run-02 or run-03 was performed.

**Confirmed (bounded runtime interpretation):** v5 WRLD/LTEX/TXST/CELL/LAND
admission succeeded. At case/point `2/2`, `GetLandTexture` returned a
zero-FormID, no/empty-source anonymous `TESLandTexture` with a non-null
`textureSet` pointer that did not uniquely equal any controlled fixture TXST
pointer. Direct controlled TXST pointer identity therefore did not survive on
this returned anonymous object. The direct SNAM-copy and direct TXST-pointer
hypotheses are rejected for these fixtures/runs. This does not establish a
zero scalar, nested texture-set source/identity, general cloning, or engine
selection semantics; those remain **Unknown**. Private log bytes are not
reproduced or tracked.

# 2026-08-28 - F-271 v5 texture-set provenance differential

**Confirmed:** retained v0.3.73 v4 run failed closed after an anonymous
SNAM-fingerprint mismatch; no observation was published. Capture
`captures/private/land-v4-run-01-20260828T223200Z` and matching runtime are
retained privately. Outcome SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, raw log
`56113a8aebba9f33b9fc18eff555524631f684d65e67b8e7878e07b8283e5b95`, Proton
`acf1969030c4021e42a61c06d40be9f762eb1b3fbcea71d3d735ab98158f41cc`, and empty
Gamescope `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`
are bounded identities; private bytes are not copied.

**Confirmed (format evidence):** xEdit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
(`Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`) requires TXST OBND while
allowing empty TX00-TX07 slots and permits LTEX TNAM. Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` (`TextureSet.xml:3-16`,
`LandscapeTexture.xml:3-19`) models those fields nullable/optional. CommonLib
`b93280e832f263dbef44e44cbe2936622a02f91a` (`TESLandTexture.h:16-50`,
`BGSTextureSet.h:13-56`) exposes textureSet and BGSTextureSet. This is schema
evidence only; runtime acceptance remains **Unknown**.

**Confirmed (offline):** v5 adds only three asset-free TXST records (IDs
`0x804`-`0x806`), a TXST group, and three LTEX TNAM references. WRLD/CELL/LAND
and BTXT/ATXT/VTXT bytes remain unchanged from v4. Fixture size `121242`,
SHA-256 `0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`;
manifest SHA-256 `67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.

**Confirmed (offline repair):** the executable parser now builds an exact
controlled TXST FormID map, decodes all four TNAM bytes, and rejects duplicate,
missing, out-of-range, or wrongly targeted records. The centralized v4→v5
differential validator retains complete group/record headers and all
WRLD/CELL/LAND/BTXT/ATXT/VTXT bytes; only the documented TXST/TNAM additions,
necessary size/count fields, and identity labels are allowed. Native v5
classification now distinguishes null textureSet and non-unique textureSet
matches with fixed refusal codes.

# 2026-08-28 - F-270 v4 scalar-fingerprint experiment and retained run

**Confirmed (retained private evidence):** the reviewed v0.3.72 v3-provenance
run reached plugin admission and `PointReady`, then refused before publishing
an observation after a non-null zero-FormID/no-source texture appeared in the
definition array. The typed failure was
`unexpected-texture-provenance`, case/point `2/2`, loaded relation `def-only`,
definition mask/layer mask `0/0`, and exact 4/24 counts
`(0,0,4)/(24,0,0)`. Bounded hashes are outcome
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, raw
`004090f870bcd34532bb76db2e70271205bf3a75716c15ccf6f032108234b811`, Proton
`06ef1c9a5a32f13d205257bbea01496b43757e94d34bc4a04baf45e1d825606a`, and
empty gamescope `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
The facts are **Confirmed**; clone/substitution is a **Hypothesis**, the
low-ID explanation an **Inference**, and engine selection **Unknown**.

**Confirmed (schema evidence):** xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`research/upstream/xedit/Core/wbDefinitionsTES5.pas:8000-8015`, defines LTEX
SNAM as an unsigned scalar; Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`research/upstream/mutagen/Mutagen.Bethesda.Skyrim/Records/Major Records/LandscapeTexture.xml:3-19`,
defines `TextureSpecularExponent` as one byte; CommonLibSSE-NG commit
`274b463677936660797b6ada518258fe5e235f3a`,
`research/upstream/commonlibsse-ng/include/RE/T/TESLandTexture.h:40-50`, exposes
the runtime `specularExponent` scalar as `int8_t`. Values `17`, `34`, and `51`
are therefore a safe bounded offline fingerprint domain. This is format and
layout evidence, not a claim about selection behavior.

**Confirmed (offline implementation):** v4 freezes v3 IDs, CELL/LAND bytes,
payloads, order, hierarchy, cases, and points; it adds only K0/K1/K2 SNAM
values and versioned identity labels, with the LTEX group-size and three LTEX
record-size fields updated exactly for those insertions. The v4 native probe checks admitted K
scalars, classifies direct-form versus unique anonymous zero-ID/no-source
scalar matches, and refuses ambiguous/no-match/nonzero/source-owned results.
The normalizer requires exact v4 identities, labels, identity relations, and
observation coverage, with no raw pointer/FormID/source/path fields. Current
v4 fixture SHA-256 is
`a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81`; manifest
SHA-256 is
`0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179`.

# 2026-08-28 - F-269 v3 provenance diagnostic and retained run

**Confirmed (retained private evidence):** the reviewed v0.3.71 v3 run reached
all fixture admission and `PointReady` gates, then `GetLandTexture` returned a
non-null pointer unequal to each admitted K0/K1/K2 pointer. The terminal was
`unexpected-texture-pointer`, status refused, observation count 0, and native
execution true. The retained capture is
`captures/private/land-v3-run-01-20260828T210000Z` with an analogous retained
private runtime root. `PrelaunchSetup.json` is mode `0600`, size `150`,
SHA-256 `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
Bounded identities are outcome SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, raw
plugin-log SHA-256
`13bc27b3958b2437bb156dbaf9634eff65dc1f2416bd00e0ad5eabb44bc10656`, and
Proton-log SHA-256
`10459adc1c36cf188dd9c7f4c4d42c56a176d0f9b0aef53dfc64559257ca35ae`.
The empty `gamescope.log` is mode `0600`, size `0`, SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
The exact source/provenance and engine selection remain **Unknown**; the
low-ID differential remains an **Inference** only.

**Confirmed (source boundary):** the pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` exposes
`TESObjectLAND::LoadedLandData::defQuadTextures[4]` and
`quadTextures[4][6]` at `research/upstream/commonlibsse-ng/include/RE/T/TESObjectLAND.h:62-101`.
The probe's v0.3.72 diagnostic classifies only those arrays plus public
`TESForm::GetFormID()`/`sourceFiles` fields; it performs no mutation and emits
no runtime identity.

**Confirmed (offline build):** version `0.3.72` was built in the dedicated
`build/validation-win-land-v3-provenance` tree by the pinned builder with
maximum parallelism 4 and manifest installation disabled. The PE64 DLL is
mode `0755`, size `1490944`, SHA-256
`a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3`; the
package is size `511061`, SHA-256
`cc9a229e966d3b22ed7a0e50295de96bfbea822a1dff0b251cccd07fef33eabb`.
The v3 fixture and its two frozen digests are unchanged. No runtime was
launched.

# 2026-08-28 - F-268 v3 LAND differential and historical artifact

**Confirmed:** the retained v0.3.70 run reached lifecycle/main-menu wait and
the v2 untyped WRLD lookup at local ID `0x000001` returned null, producing
`fixture-worldspace-lookup-refused` with zero observations. Bounded outcome
SHA-256: `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
private plugin-log SHA-256: `b3ab06010000f245d451183a685c543b9a1991dc88aa3e1ebbdd85d720e9d5bf`.
The omission cause is **Unknown** and low IDs are only a **Hypothesis**.

**Confirmed (offline):** the v3 schema-3 fixture changes only project-owned
new-record IDs (WRLD `0x000800`; LTEX K0/K1/K2 `0x000801`/`0x000802`/`0x000803`).
CELL/LAND IDs, payloads, hierarchy, cases, points, nulls, and duplicates are
unchanged. Semantic SHA-256 is
`975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`; fixture
SHA-256 is `587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`.

**Confirmed (historical offline build):** v0.3.71 PE64 DLL size `1479168`, SHA-256
`255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843`; package
size `507255`, SHA-256
`8e0bc4ef0a8da3eabf0273b8b9b90b0f2a15e2a2e03a3f964cbb9c7d730729dd`. No
runtime was launched; a reviewed v3 run-01 is required to test the
differential.

**Confirmed (offline lock boundary):** the v3 native runner now opens the
same `runtime/private/.land-v2-native.lock` used by the frozen v2 runner,
rather than a version-specific lock. A synthetic held-lock harness rejects
v3 admission with no runtime-action marker, so v2/v3 cannot enter concurrent
Steam/Gamescope launch paths through distinct lock names. This is process-free
coverage and does not establish live containment.

**Confirmed (offline differential proof):** the v2-to-v3 fixture test derives
the exact structural byte allowlist from v2 records, group types, and LAND
BTXT/ATXT references, requiring 54 offsets (19 version labels, 5 record
headers, 2 FormID-bearing group labels, and 28 texture references). A CELL
XCLC payload mutation is rejected, so arbitrary `0x00`/`0x01` to `0x08`
changes cannot pass the isolation proof.

# 2026-08-28 - F-267 worldspace admission boundary and v0.3.70 diagnostic build

**Confirmed (retained run):** exactly one reviewed v0.3.69 run reached the
LAND lifecycle/main-menu wait, then refused with zero observations and
`failure=fixture-worldspace-refused`. Its bounded `NativeRunOutcome.json` is
mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; the
private plugin log is mode `0600`, size `958`, SHA-256
`1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11`.
The run produced no LAND observation.

**Confirmed (source research):** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` implements untyped
`TESDataHandler::LookupForm` by resolving a FormID and `TESForm::LookupByID`
(`research/upstream/commonlibsse-ng/src/RE/T/TESDataHandler.cpp:28-55`),
while its typed overload returns null for a wrong runtime type
(`research/upstream/commonlibsse-ng/include/RE/T/TESDataHandler.h:199-208`).
The v2 generator emits WRLD EDID/DNAM/DATA but no NAMA
(`tools/generate_land_texture_selection_fixture_v2.py:173-185`); pinned xEdit
commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7` marks NAMA required/default
1 (`research/upstream/xedit/Core/wbDefinitionsTES5.pas:10645-10702`), while
pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8` parses NAMA
as optional and writes DATA (`research/upstream/mutagen/Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace_Generated.cs:5218-5521`).
These sources prove a schema/editor distinction, not the Skyrim runtime cause;
whether local ID `0x000001`, the missing NAMA, or another load/ownership fact
caused the refusal remains **Unknown**.

**Confirmed (implementation):** `src/LandTextureSelectionProbe.cpp:148-367`
defines fixed identity-free record codes, and `:605-649` uses untyped lookup
followed by explicit type, public `TESFileArray` cardinality/first-source,
local-ID, and additional-source checks. CommonLib's pinned `GetFile` fallback
returns `array->back()` for out-of-range indexes
(`research/upstream/commonlibsse-ng/include/RE/T/TESForm.h:273-301`), so the
resolver no longer uses out-of-range access as an override sentinel. It maps
lookup absent, wrong type, local-ID
mismatch, first-source owner mismatch, and override/additional-source cases to
fixed identity-free codes. The normalizer's default live vocabulary is the
exact producer set (204 codes); the two generic historical codes are accepted
only through its separate trusted-digest API for retained v0.3.68/v0.3.69
records. No raw runtime identity is serialized, and admission remains
fail-closed.

**Confirmed (offline build):** project/plugin version `0.3.70` was built only
in the dedicated ignored LAND tree with the pinned builder, existing vcpkg
prefix, manifest installation disabled, and maximum parallelism 4. The PE64
DLL is mode `0755`, size `1479168`, SHA-256
`b4e3183bcb5dec2b65c6b57ae4765f77ffb8161bb54b6dc44ebccae1d49af46a`, mtime
`2026-08-28 20:08:35 -0500`; the package is size `507241`, SHA-256
`5b6efc8e1832e4d3c10229e47006bcfa5bae3db14edf47ff638ee79904406b58`.
The earlier provisional v0.3.70 build
(`18173bb3fb8f1617bc97a581b577ee5050be48c06c013ac715f1609b1f820ea6`, package
`d0ab2152a730647a480c55c801d601448efa54142360ddece1f2e9a49e34d07d`) was
superseded by the source-array correction.
No runtime was launched; one future reviewed diagnostic `run-01` is required.

# 2026-08-28 - F-267 fixture-admission branch diagnostics and v0.3.69 rebuild

**Confirmed (retained run):** the fresh dedicated v0.3.68 run reached plugin
startup, emitted the lifecycle-gate/main-menu status, and then emitted one
typed terminal refusal with `observation_count=0` and
`failure=fixture-admission-refused`. Its `NativeRunOutcome.json` is mode
`0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, with
`admission` / `staged-surface-failed`, body `1`, cleanup `0`, retention `0`.
No `GetLandTexture` observation occurred.

**Confirmed (bounded private diagnostics):** the retained `GrassOracle.raw.log`
is mode `0600`, size `957`, SHA-256
`d25765914032c6f34f0828050ec274714e23fd1789ca7a9565544530c6ba99da`; the
private Proton log is mode `0600`, size `344547`, SHA-256
`907991880e4db180472f90fce5ea76affa730a7c537368afc071b6024e78b130`. Its
RADV detection and a Gamescope WSI swapchain are Confirmed for this run;
`gamescope.log` is mode `0600`, size `0`. The display bridge's causal
contribution is only **Inference** because no independent causal marker exists.
No private raw log bytes are reproduced here.

**Confirmed (offline diagnosis):** the generated v2 fixture remains exactly
`120978` bytes with artifact SHA-256
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8` and
semantic fixture SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`.
Inspection of its parser/spec contract and the current CommonLib-bound
`AdmitFixture` checks did not prove a specific failing plugin, worldspace,
texture, cell, or LAND condition. The implementation therefore preserves
fail-closed admission and adds bounded branch diagnostics at
`src/LandTextureSelectionProbe.cpp:148-280,492-625`.

**Confirmed (exact-set repair):** the normalizer now accepts exactly 80
current producer admission codes. LAND lookup/parent branches are reachable
for indexes `0-10,12-13`; index `11` is the fixture's intentional missing-LAND
case and both `fixture-land-11-*` codes are rejected by terminal normalization.

**Confirmed (new artifact):** project/plugin version is now `0.3.69`; the
dedicated ignored PE64 artifact
`build/validation-win-land-v2/GrassOracle.dll` is mode `0755`, size `1472512`,
SHA-256
`48ded1a4fa63d5c2364cb82302adc84006123220088208772852c103238d6ea5`, mtime
`2026-08-28 19:28:48 -0500`; its package is size `505871`, SHA-256
`58fb99b20f9f424de0e7c03725af314bf513bf989ea6e5e5b9f9f3ea0bfc8b12`.
The historical collision artifact and prior v0.3.68 artifact pins are not
overwritten. The normalizer's refusal vocabulary is now closed and identity
free; arbitrary regex-shaped failure strings are refused.

# 2026-08-28 - F-267 versioned LAND artifact and Gamescope child bridge

**Confirmed (stale-artifact diagnosis):** the authorized run's plugin refusal
was tied to the installed `0.3.67` DLL, while current project sources at
`CMakeLists.txt:3-7`, `src/Plugin.cpp:27-36`, and
`src/LandTextureSelectionProbe.cpp:16-36` contain the v2 mode dispatch and
contract. Project version is now `0.3.68`; the dedicated ignored artifact
`build/validation-win-land-v2/GrassOracle.dll` is PE64, mode `0755`, size
`1468928`, SHA-256
`7739bff0d2efb8f1fddcb682c90e49464edb329f704449d538bc08eeaecf914b`, and was
built at `2026-08-28 19:05:33 -0500` in the `grass-oracle-builder` container
using the existing compatible `build/vcpkg_installed` prefix with manifest
installation disabled. Its `GrassOracle-0.3.68.zip` package is size `505003`,
SHA-256 `787595bb1026f526876732f33ac25b4640e402f994d8f40117c5bae3babfc6c8`.
The historical `build/validation-win-release/GrassOracle.dll` remains
unchanged at SHA-256
`d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be`.

**Confirmed (offline launch boundary):**
`scripts/run-oracle-land-texture-v2-isolated.sh:385-390` now constructs
`gamescope_env=("${proton_env[@]}")`, retaining one leading `env -i` and all
authenticated Proton/profile/LAND bindings, then invokes `/usr/bin/bash`
directly after Gamescope's `--`. The old second `env -i` is absent. The
existing sensitive-FD closure and XDG runtime validation remain in force.
The fake-Gamescope/fake-child test in
`tests/test_land_texture_selection_v2_runner.py:819-874` confirms generated
display/session variables survive to the child, required bindings survive,
the hostile outer sentinel does not, and registered sensitive FDs are closed.

**Confirmed (scope):** no Proton, Wine, Gamescope, Skyrim, or SKSE process was
launched in this implementation slice. The prior graphics failure may be
related to the removed nested reset, but that remains **Hypothesis/Unknown**
until an independently reviewed future run.

# 2026-08-28 - F-267 authorized run-01 plugin-version refusal

**Confirmed (exact controlled run):** exactly one reviewer-authorized,
sanitized absolute-path `run-01` invocation was performed. It exited `1`; no
retry or role `02`/`03` invocation occurred. The retained capture root is
`captures/private/land-v2-run-01-steamclient-20260828T235024Z` and the retained
runtime root is
`runtime/private/land-v2-run-01-steamclient-20260828T235024Z`. The post-run
census found zero matching `ogc-*` user units and zero runner, Skyrim, SKSE,
Gamescope, Wine, or Proton processes.

**Confirmed (prefix and staging):** `PrelaunchSetup.json` is owner-only mode
`0600`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`, and
records `staging-preconditions` / `setup-complete` with child status `0`.
The fresh private HOME contains the exact staged native clients at
`.steam/sdk64/steamclient.so` and `.steam/sdk32/steamclient.so`, each mode
`0600`, with linux64 size `46520512` and SHA-256
`abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`, and
linux32 size `48880896` and SHA-256
`79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.

**Confirmed (bounded native boundary):** the runtime retained a 188-byte,
mode-`0600` `GrassOracle.log` with SHA-256
`5cd1042e0bb430d1b5aa9afc97999a88acb2990c3caccdac6e1ee593a36be129`. Its
bounded startup records show plugin `v0.3.67` loaded on runtime `1.6.1170.0`
and refused the unsupported `GRASS_ORACLE_MODE=land-texture-v2`. This confirms
that Skyrim/SKSE reached plugin startup, but does not establish that the v2
probe scheduler ran. `NativeRunOutcome.json` is mode `0600`, SHA-256
`2a3cac07fa7a242eb45096e7ad150c415c0d85c5111d13616f0d6b9690f5c848`, and
records `native-log` / `native-log-missing`. The capture's empty owner-only
`gamescope.log` and selected-Proton log (mode `0600`, size `365534`, SHA-256
`93a673b28754c0a23bd506f7307cd0fd73af1abeee98a055c3af50dda04fe7f7`) are
retained private evidence only.

**Confirmed (strict acceptance):** terminal normalization of the retained
private log exited `2` with `bounded-contract-failure`; the runner therefore
published no `GrassOracle.raw.log`, `LandTerminal.json`, or `LandEnvelope.json`.
No accepted LAND terminal, observation rows, or semantic analyzer result
exists.

**Confirmed (bounded Proton diagnostics):** the final Proton header records
`Command: ['./skse64_loader.exe']`. Its private log records the SKSE loader,
SkyrimSE.exe, `steam_api64.dll`, the SKSE DLL, Steam client, and
`GrassOracle.dll` loading; GrassOracle then unloaded. The same log records no
graphics driver, D3D11 swap-chain creation failure, and a Skyrim access
violation at RVA `0xE4CC81`. `gamescope.log` is empty. These facts establish
that the native launch reached the game/plugin load boundary, but not that the
v2 scheduler ran.

**Confirmed (executed revision; provenance boundary):** the runner revision
used by this retained run put `${proton_env[@]}`—whose first element was
`env -i`—at the front of the child argv after Gamescope. The repository does
not retain an immutable snapshot or digest of that executed revision, so this
historical fact is intentionally not cited to current mutable source lines.
**Hypothesis/Unknown (causal effect):** that prior hermetic reset may have
erased display variables Gamescope supplied to its child, consistent with the
no-driver and swap-chain failures. The empty Gamescope log does not prove the
causal link. The current checkpoint above records the subsequent authenticated
allowlisted bridge repair; broad inheritance remains unacceptable. Do not
rerun until independently reviewed.

**Inference/Unknown:** the smallest next boundary is an offline authenticated
compatibility check or a reviewed plugin rebuild whose declared runtime
artifact supports v2. The run proves the current installed plugin rejects the
mode; it does not prove any LAND selection behavior or that every launcher
stage completed. No further run is authorized by this result.

# 2026-08-28 - F-267 hermetic Steam-client dependency and staging boundary

**Confirmed (retained run-01 evidence):** the untouched rerun root
`captures/private/land-v2-run-01-rerun-20260828T225331Z` retains
`PrelaunchSetup.json` with prefix-initialization child status `3`; cleanup
completed with status `0`, and no matching process or transient unit remained.
Its selected-Proton log contains no `cmd.exe` load and reports native
lsteamclient load failure. This identifies an admission blocker, not native
LAND evidence; the complete causal contribution of the other Wine startup
messages remains **Unknown**.

**Confirmed (pinned upstream control flow):** `git ls-remote` resolves Valve
Proton tag `proton-10.0-4b` to commit
`e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6`. At that pinned source,
`proton:1949-1973` selects Wine's 64-bit `steam.exe` for the normal `run`
verb and `proton:2005-2013` calls `Session.init_session(sys.argv[1] !=
"runinprefix")`, `setup_game_dir_drive()`, `setup_steam_dir_drive()`, and
`Session.run()` for `run`. `proton:1898-1900` invokes
`CompatData.setup_prefix()` when prefix files are updated. Therefore the
runner retains `run`; switching to `runinprefix` would skip required setup and
only move the failure downstream. The corresponding pinned source links are
[`proton:1949-1973`](https://github.com/ValveSoftware/Proton/blob/e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6/proton#L1949-L1973),
[`proton:1898-1900`](https://github.com/ValveSoftware/Proton/blob/e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6/proton#L1898-L1900),
and [`proton:2005-2013`](https://github.com/ValveSoftware/Proton/blob/e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6/proton#L2005-L2013).

**Confirmed (local selected-Proton lookup):** the installed x86-64 and i386
lsteamclient modules are local files at
`Proton 10.0/files/lib/wine/x86_64-unix/lsteamclient.so` and
`Proton 10.0/files/lib/wine/i386-unix/lsteamclient.so`. `strings -a` exposes
`%s/.steam/sdk64/steamclient.so` and `%s/.steam/sdk32/steamclient.so`,
respectively; the modules' local SHA-256 values are
`2b7baae9b87ce195ec11ac8488c22b5085b1384a6e72cc70fa88b6b2f6413c7b` and
`4d0a96a09d3714f858d853f21e80a5489179bd0e66fadf7f7dcbf2ca6640f6a6`.
The fresh hermetic runner HOME did not contain these SDK paths, explaining
the native-client lookup failure. This strings observation is local binary
evidence and is not claimed as a general Proton-version contract.

**Confirmed (canonical source identity recheck):** the current Steam sources
are regular owner-owned files with no final symlink, mode `755`, and exact
identities:

- `/var/home/luke/.local/share/Steam/linux64/steamclient.so`: size
  `46520512`, SHA-256
  `abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`.
- `/var/home/luke/.local/share/Steam/linux32/steamclient.so`: size
  `48880896`, SHA-256
  `79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.

**Confirmed (offline implementation):**
`tools/run_land_texture_selection_v2.py` now opens each source through a held
canonical parent descriptor with `O_NOFOLLOW`, checks exact size and hash,
streams at most `128 MiB` in `64 KiB` chunks, compares source descriptor,
directory-entry, and parent identity before/after. Staging failure performs no
pathname unlink/rmdir: partial owner-only files/directories remain as retained
failure residue because identity-check-then-delete is still racy. It creates
exactly
`HOME/.steam/sdk64/steamclient.so` and `HOME/.steam/sdk32/steamclient.so`
using owner-only `0700` directories and exclusive `0600` files, fsyncs file
and parent descriptors, and rehashes the destination through its held
descriptor before comparing its path identity. The shell runner passes the
exact source sizes and revalidates the source/staged surface immediately
before prefix initialization, before registry add/query, before launch, and
after cleanup before normalization. Synthetic tests cover successful staging,
normal `run` argv, exact HOME paths, missing/wrong-size/wrong-hash/symlink
source, source mutation, destination collision/symlink/namespace and root
identity substitution, post-stage mutation, and failure-residue preservation.
No runtime was launched.

**Confirmed (separate command boundary):** the shared prefix probe now sends
the exact `run cmd.exe /d /s /c 'exit /b 0'` argv. `/d` disables AutoRun and the
explicit `/c` payload avoids inheriting a stale `ERRORLEVEL`; this hardens
child-status determinism but is distinct from the native Steam-client lookup
failure above. A semantic fake-child test captures the six argv values.

**Inference/Unknown:** a held descriptor and path checks bound each staging
operation and detect observed replacement, but cannot prove an atomic
pathname-to-dlopen event against every concurrent same-UID replacement after
the final check. That residual race remains explicitly documented in
ADR-0095; no stronger provenance is claimed.

# 2026-08-28 - F-267 run-01 rerun prefix-initialization refusal

**Confirmed (controlled run):** the one authorized fresh absolute-path
`run-01` rerun exited `1` after 2.45 seconds during prefix initialization.
The bounded artifacts are `PrelaunchSetup.json` (`148` bytes, SHA-256
`27e6e88f526c8ce0522f84f8829707b894dac88f82716ae54ecfc2e2e045c82a`,
`prefix-initialization` / `child-nonzero`, child status `3`) and
`NativeRunOutcome.json` (`177` bytes, SHA-256
`10a1ea61c47b9d098585bb5575d5e772a5e0010fe51435f8a6d007dd5bcdfc41`,
`admission` / `admission-failed`). No `CleanupFailure.json` was produced
because cleanup returned status `0`.

**Confirmed (bounded runtime evidence):** the private selected-Proton log is
`231665` bytes, SHA-256
`5ee92df035a3a0f2413a1ef99c170dc7f7b9e1ac7722c4defefaf9da9653e0` and
contains the expected `cmd.exe /c exit` request followed by Wine headless
window/RPC startup failures. No Skyrim/SKSE process remained; the exact
process census and `ogc-land-v2-*` transient-unit query were empty. The
runtime root is retained owner-only for diagnosis.

**Inference:** unlike the first run's missing diagnostic marker, this run was
classified as a concrete child status `3`, which is consistent with the
profile diagnostic handoff being recognized before the selected Proton child
failed. The persisted artifacts do not prove whether the headless-window/RPC
errors are the sole cause of status `3` or an expected Proton command result.

**Unknown/refused:** no native LAND process or evidence was reached. Do not
rerun this role until an offline/profile-boundary probe deterministically
characterizes the selected Proton `cmd.exe /c exit` return under the exact
hermetic environment. The original failed run-01 artifacts remain immutable.

# 2026-08-28 - F-267 run-01 prelaunch refusal and diagnostic-FD repair

**Confirmed (controlled run evidence):** the single authorized absolute-path
`run-01` invocation exited before the game-launch branch. The bounded private
artifacts record `profile-attestation` / `child-status-unavailable` in
`PrelaunchSetup.json`, `cleanup-failed` in `NativeRunOutcome.json`, and
`cleanup-signal` / `signal-failed` in `CleanupFailure.json`. The Proton log
records only the bounded prefix command `cmd.exe /c exit`; no LAND terminal,
raw GrassOracle log, observations, or normalized output was accepted. The
private runtime was retained and a post-run exact process census found no
matching Skyrim, SKSE, Proton, Wine, wineserver, or Gamescope process.

**Confirmed (source diagnosis and offline test):** the runner's hermetic
`proton_env=(env -i ...)` removed the profile diagnostic-FD assignment that
the prelaunch coprocess supplied outside the environment array. The
authenticated profile attestor therefore could not emit its mandatory
`profile-status` marker, which explains the typed child-status-unavailable
refusal. `observer-collision-prelaunch-setup.sh` now injects the descriptor
inside leading `env -i` or `/usr/bin/env -i` arrays and retains the fallback
for non-hermetic callers; the new synthetic test passes.

**Hypothesis/Unknown:** the retained cleanup artifact reports a fail-closed
signal failure even though no exact-prefix process remained in the post-run
census. The bounded artifacts do not identify whether this was an
already-exiting identity race or another pidfd/cgroup revalidation refusal;
it is not promoted to cleanup success or native evidence. No rerun occurred
after the helper repair.

**Confirmed (offline verification):** the focused prelaunch module passes
**73 tests**, including the new env-i diagnostic-marker case; the narrower
three-test profile check and shell syntax validation also pass. No runtime
was launched after the repair.

# 2026-08-28 - F-267 evidence/publication split and hermetic scope

**Confirmed (offline/reproducible):** LAND validation emits a bounded
canonical payload without writing a path, and a separate exclusive publisher
handles output collisions/writes. The runner maps validation failures to
`native-log-refused` and publication failures to `publication-failed`.
Private capture/runtime roots and the persistent lock require current-owner,
non-group/world-writable canonical identities held across child creation. The
shared transient scope now re-execs through `/usr/bin/env -i` with derived
canonical account, `/run/user/<uid>`, and DBus socket values; hostile BASH_ENV,
Python, and LD_* values do not reach the child harness.

**Confirmed (offline tests):** full discovery passed **701 tests** with
**7 skipped**. No Skyrim, Proton, Wine, Gamescope, registry, prefix, or
modlist operation was launched or mutated.

**Unknown/refused:** live cleanup, runtime terminal handling, and native LAND
semantics remain unobserved.

# 2026-08-28 - F-267 authenticated hash-chain propagation

**Confirmed (offline/reproducible):** after the native-outcome writer update,
the active source-authentication chain was re-derived bottom-up. Current
writer, evidence-validator, static-IR/spec, numeric-spec/domain, adapter,
admission, bridge, owner-candidate, and sequence-search hashes are recorded
in `docs/SOURCES.md`; stale active pins were removed without rewriting
historical evidence records. Full Python discovery passed **698 tests** with
**7 skipped**.

**Unknown/refused:** this propagation authenticates offline source boundaries
only. It establishes no native runtime behavior or LAND observation.

# 2026-08-28 - F-267 typed native-outcome integration repair

**Confirmed (offline/reproducible):** the shared native-outcome writer now
accepts `staging-failed` and `staged-surface-failed` only with the `admission`
stage. Lifecycle EXIT harnesses publish both exact reasons successfully, and
also publish the LAND post-launch `native-log-unreadable`,
`native-log-refused`, `admission:staged-surface-failed`, and
`publication:publication-failed` transitions. Active writer pins use SHA-256
`4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b`.

**Confirmed (offline/static):** LAND post-cleanup source/overlay checks and
normalization/promotion failures no longer inherit a stale native-log or
launch reason. Collision stage/reason combinations remain closed and
unchanged. No runtime or native evidence is inferred.

# 2026-08-28 - F-267 launch admission regression repair

**Confirmed (offline/reproducible):** the LAND shell runner now assigns the
canonical project `observer-prefix-process-scan.py` path before setting
`OBSERVER_PREFIX_SCAN_TOOL`; inherited scanner variables are overwritten. The
explicit `--launch --admission-test` harness reaches this launch-admission
state and exits before cgroup, prefix, Proton, Wine, Gamescope, or Skyrim
setup. It also refuses `--admission-test` with offline modes. No native
behavior is inferred from this boundary.

# 2026-08-28 - F-267 offline launch-boundary review repairs

**Confirmed (offline/reproducible):** future `--launch` rejects every caller
identity/path override and uses only the compiled controlled game, Release
DLL, exact Address Library, and audited hashes. The launch surface is
revalidated through no-follow descriptors and post-hash path identity checks:
the overlay's source-resolved executable/loader, generated ESP, DLL, Address
Library, exact `Plugins.txt`, profile attestor, headless launcher, and the
root-owned canonical `/usr/bin/gamescope` at SHA-256
`b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082`.

**Confirmed (offline/static):** private roots and all lifecycle variables are
initialized before the shared EXIT/INT/TERM traps are sourced; the hermetic
`env -i` Proton and Gamescope arrays are built before dedicated-prefix
initialization. A pre/post-open descriptor/path identity comparison now gates
the retained LAND lock. F-267 fixture/activation staging failures remain an
allowlisted admission/staging outcome and cannot become native evidence.

**Unknown:** these checks do not prove atomic path-to-exec against every
same-UID concurrent replacement, runtime process behavior, or engine plugin
activation. No runtime or prefix was launched in this repair pass.

# 2026-08-28 - F-267 offline LAND observation-runner readiness

**Confirmed (offline/reproducible):** `scripts/run-oracle-land-texture-v2-isolated.sh`
now accepts exactly one role and requires an explicit mode. `--preflight`
performs held canonical/hash checks without creating a capture, runtime, or
prefix; `--stage-only` writes only the generated v2 ESP, release DLL, and an
exact dedicated-prefix `AppData/Local/Skyrim Special Edition/Plugins.txt`
activation list into caller-created private directories. The explicit
`--launch` path is the only path that sources the cgroup, prelaunch, and
exact-prefix lifecycle helpers.

**Confirmed (offline/reproducible):** `tools/run_land_texture_selection_v2.py`
holds and rehashes SkyrimSE.exe, skse64_loader.exe, GrassOracle.dll, and the
exact private Address Library file using O_NOFOLLOW descriptors. Its
`environment_contract()` exposes only the v2 mode, manifest/artifact/contract/
plugin identities, and matching role/run ID. `hold_log()` copies a bounded
native log exclusively into a private capture destination. The stage and
activation writes are exclusive and owner-only.

**Confirmed (offline/reproducible):**
`tools/normalize_land_texture_selection_v2.py::detect_terminal` validates one
complete or typed-refused terminal event. Refusals require zero observations,
the exact v2 identity, matching role/repetition, and a bounded reason; they
are not normalized as observations. Twenty-three focused runner/staging tests pass.

**Confirmed (offline/static):** the shell launch boundary revalidates source
identities before private runtime creation, before a future process start, and
before normalization; a private `flock` serializes all three roles. Stage-only
output is restricted to a canonical owner-only `runtime/private/land-v2-*`
overlay, and the Proton script, wineserver, wine64, and both ntdll inputs are
individually hash-pinned. These controls were not exercised by a native run.

**Unknown/refused:** this phase intentionally launched no Skyrim, SKSE, Wine,
Proton, Gamescope, registry operation, or native probe and did not inspect
mod-manager/modlist state or private runtime captures. Plugin acceptance,
runtime load order/FormID mapping, lifecycle readiness, cleanup under a real
launch, and LAND selection semantics remain Unknown pending independent review
and explicit launch authorization.

**Evidence pins:** the native contract remains bound to this repository's
`src/LandTextureSelectionProbe.cpp:17-52,248-274,714-768` at the current
working-tree revision; serialized shape evidence remains pinned to Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` (`Landscape.xml:3-52`) and xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`
(`wbDefinitionsCommon.pas:8716-8763`). Those upstream pins establish format
shape only, not runtime acceptance or selection.

# 2026-08-28 - Separately gated v2 native LAND probe and offline staging

**Confirmed project evidence:** `src/LandTextureSelectionProbe.cpp` is a new
opt-in-only path selected by the exact `GRASS_ORACLE_MODE=land-texture-v2`
value. Its compile-time admission constants bind the v2 manifest SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`, artifact
ID/hash `ogc-land-texture-selection-plugin-v2` /
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`, size
120,978, plugin name, run role, and exactly 13 cells/25 ordered points. The
probe resolves only the expected project plugin records, rejects source-file
overrides, and performs no `CenterOnCell` or `GetLandTexture` action until
runtime admission completes.

**Confirmed implementation boundary:** after `kDataLoaded`, the probe registers
its menu sink and immediately queues a bounded lifecycle-await task. That task
also checks the supported `UI::IsMenuOpen` state, covering a menu-open event
that preceded sink registration; duplicate lifecycle events are idempotent.
If readiness never arrives, the finite 600-task budget emits a typed refusal.
The task interface does not establish one task per frame, so lifecycle timing
remains **Unknown**. Each point rechecks current-cell attachment, worldspace, expected
CELL/LAND ownership (including missing LAND), and adjacent-cell resolution
before calling `RE::TES::GetLandTexture`. Results are retained in a fixed
25-entry buffer. Complete publication is one bounded set of exact v2 rows and
one terminal event; any refusal, timeout, unexpected texture pointer,
allocation failure, or exception emits only a typed terminal refusal with zero
observation rows. This is source/contract evidence; no runtime occurred.

**Confirmed offline evidence:**
`tools/normalize_land_texture_selection_v2.py` extracts exact v2 probe rows
plus a complete terminal event from a bounded mixed SKSE logger stream,
discarding unrelated text/JSON and logger prefixes. It rejects malformed or
wrong-version probe-looking lines, mixed roles, duplicate/reordered/partial/
private-field input, and returns path-free owner-only envelopes.
`tools/run_land_texture_selection_v2.py` verifies the held v2 artifact and
provides no-launch `--preflight` plus exclusive transactional `--stage-only`
for the synthetic ESP and an explicitly hashed DLL test/build input. Stage-only
uses a pre-created direct `Data/` overlay (`Data/<ESP>` and
`Data/SKSE/Plugins/GrassOracle.dll`). Neither tool invokes a process or reads a
Skyrim/game/profile/modlist path. The v2
analyzer reports per-case/per-group observed-label stability and marks
native-held envelopes with `evidence_origin=native-held-observation` and
`native_execution=true`; it never promotes a selection rule.

**Runtime gate:** `src/Plugin.cpp` validates the actual
`REL::Module::get().version()` as exactly `1.6.1170.0` before dispatching any
opt-in mode. The probe's fixed `future-authorized-skyrim-runtime` label is an
experiment identity, not a replacement for that module-version check.

**Identity boundary:** the runtime probe cannot cryptographically read the
loaded ESP bytes. Its manifest/artifact digest environment values are exact
caller-bound identity assertions, and runtime admission proves only loaded
plugin identity, record type/form ownership, and structure. The stage runner
hashes the generated bytes externally before its exclusive overlay writes.

**Evidence boundary:** the existing pinned Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` and xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` descriptions cited by F-265 remain
serialized-format evidence only. They do not establish runtime API behavior.
Native plugin acceptance, runtime FormID mapping, loaded-cell timing,
`GetLandTexture` selection, and compiler equivalence remain **Unknown**. The
smallest remaining gate is review/authorization of the first isolated native
run with exact built-DLL hashing, private runtime mapping, dedicated fixture
overlay, and three completed normalized runs; this implementation pass did
not launch or access any such inputs.

# 2026-08-28 - Versioned v2 LAND staging-candidate fixture

**Confirmed project evidence:** v2 is a separate manifest/contract with
semantic SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`, separate
generator identity `ogc-land-texture-selection-plugin-fixture-v2`, and artifact
identity `ogc-land-texture-selection-plugin-v2`. Two fresh generations produce
120,978 identical bytes with artifact SHA-256
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`.

**Confirmed format evidence:** the existing pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`, `Landscape.xml:3-52`, describes
LAND VNML/VHGT/VCLR arrays, repeated layer headers, and VTXT entries; its
`Worldspace.xml:3-17,93-104` describes WRLD DATA and worldspace child records.
The existing pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsCommon.pas:8716-8763`, describes BTXT/ATXT headers with
`[LTEX,NULL]`-permitted texture references and VTXT position/opacity fields;
`wbDefinitionsTES5.pas:1703-1719,4193-4266` describes CELL DATA/XCLC. These
existing pins justify explicit nullable BTXT/ATXT fields and fixed geometry
shapes, not any native GetLandTexture selection rule.

**Confirmed project evidence:** v2 uses unique exterior CELL coordinates with
four-cell guards, translates exact local query points by each cell origin, and
serializes canonical top-level LTEX/WRLD groups plus WRLD type-1, block type-4,
sub-block type-5, CELL, and type-6 child groups. The adjacent case has an
explicit east-neighbor CELL/LAND at `(9,4)`. Every LAND has deterministic flat
VNML/VHGT/VCLR data and raw BTXT/ATXT/VTXT order; no VTEX field is emitted.
The repository scanner/decoders round-trip all ownership, declarations,
duplicates, null references, geometry, and missing-LAND state; the TES4 HEDR
count is 31 and matches the materialized non-TES4 records.

The v2 quality gate checks all 289 positions for full-alpha and equal-opacity
tie layers, exact repeated declarations, and interior-Y isolation for the
quadrant/CELL cross-five queries. Decoded flat VNML is the signed byte vector
`[0,0,127]` at every vertex, matching project findings F-043/F-044 and the
parser test; this does not add a native selection claim.

**Unknown/refused:** Skyrim native acceptance, native merge/override behavior,
GetLandTexture coordinate/quadrant/alpha/tie/base/null/neighbor semantics,
runtime FormID mapping, and compiler equivalence remain Unknown. V2 is a
parser-backed staging candidate only. The smallest remaining gate is a
separately authorized native emitter and controlled runtime observation with
private FormID mapping; no such path exists in this milestone. V1 remains
replayable historical parser evidence with its prior hashes.

# 2026-08-28 - Offline LAND parser fixture materialization

**Confirmed project evidence:** the accepted F-263 semantic manifest remains
immutable at SHA-256
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`. The new
generator consumes that held contract, assigns canonical synthetic FormIDs
and case-to-CELL/LAND coordinates, and produces a bounded uncompressed TES4
plugin. The artifact is 3,432 bytes with SHA-256
`76e9b1ae63ec038c36a946349e434c2c679491d247ddb0386b32e67727852f97`.

**Confirmed project evidence:** exact generated bytes round-trip through the
existing `ScanPlugin`, TES4 header decoder, FormID/load-order primitives,
CELL/WRLD/LTEX decoders, and LAND decoder. Raw subrecord validation preserves
BTXT/ATXT/VTXT ordering and duplicate declarations; parsed validation confirms
effective duplicate layers and duplicate alpha entries. This is project/offline
parser evidence only. The manifest `texture_reference` discriminator is
carried in the parser's VTEX field; the null case is VTEX=0 while BTXT remains
K0. No source evidence identifies VTEX as the field consumed by native
`GetLandTexture`, so this is not a native null-selection assertion. A future
manifest revision must make that mapping explicit before native staging.

**Unknown/refused:** Skyrim native plugin acceptance, GetLandTexture selection,
coordinate and alpha ownership, duplicate handling in the engine, runtime
FormID mapping, compiler sampling, native launch, private input, and cache
publication remain unresolved. Native staging still lacks an authorized
runtime emitter and private result-mapping path.

## 2026-08-28 - Offline LAND texture-selection experiment contract

**Confirmed upstream evidence:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:521-597`, uses the center sample alone when configured
width is nonpositive. For positive width it requests center, `+X`, `-X`,
`+Y`, `-Y` in that order, ignores null texture results, and rejects on exact
runtime FormID membership. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `include/RE/T/TES.h:67-76` and
`src/RE/T/TES.cpp:118-123`, establishes only the `TES::GetLandTexture`
declaration/relocation wrapper. Its `TESObjectLAND` layout at
`include/RE/T/TESObjectLAND.h:62-75` is data shape, not selection semantics.

**Confirmed project boundary:**
`tools/land_texture_selection_experiment_spec.json` is a bounded,
project-authored structured fixture manifest with synthetic LTEX labels K0,
K1, and K2; it contains no Bethesda masters, game assets, runtime FormIDs,
or generated plugin bytes. The canonical hash is
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180` over the
canonical JSON with its self-hash field omitted. The held analyzer accepts
exactly three privacy-safe repetitions and exact ordered points, then emits
only bounded label classifications. Positive tests use synthetic labels and
do not assert a native result.

**Unknown/refused:** the current exact alpha reconstruction does not establish
GetLandTexture coordinate/quadrant/interpolation/tie/base/null/neighbor
behavior. No runtime observation, compiler LAND sampler, provider/config
admission, emitter, native launch, or CGID publication was added. A later
experiment requires explicit lead/user authorization and a separately
reviewed native emitter/staging path; raw runtime FormID mapping must remain
private/held if ever needed.

## 2026-08-28 - Strict load-order-bound NGIO FormID lists

**Confirmed upstream evidence:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` defines the four semicolon form
lists and descriptions in `src/Config.cpp:64-70,147-152`, parses them at
main-menu open and turns empty resolved lists into null in
`src/Hooks.cpp:82-116`, and implements `CachedFormList::TryParse` in
`src/Util.cpp:255-432`. The pinned parser removes empty semicolon entries,
uses the first colon, parses hexadecimal IDs, removes the source-visible `fe`
prefix, applies full-plugin 24-bit or light-plugin 12-bit masking, looks up
the plugin/form, and stores runtime IDs with collision-prone source
dedup/load-order behavior.

**Confirmed project implementation:** `BindNgioCollisionConfig` performs a
later strict binding against explicit `PluginHeader`s, `FormIdResolver`, and
`WinningRecordIndex`. It requires a loaded plugin and live winning record,
normalizes plugin identity, rejects malformed/missing/deleted/unrepresentable
entries and resource overflow, and canonically sorts/deduplicates exact
origin `FormKey`s. Its owning settings object repairs spans after moves. Base,
grass, and cliff lists feed the typed normalized query; empty texture lists
make nonzero texture width inert, while nonempty texture lists remain an
explicit `landscape-texture-sampling-unsupported` refusal.

**Confirmed project boundary:** binding reconstructs a resolver from the
supplied header snapshot and requires exact nonempty `SnapshotDescriptor()`
equality for the supplied resolver and winning-record index. Same-count
reordered/altered headers and indexes created from another same-sized snapshot
are refused as `load-order-snapshot-mismatch` before any FormID lookup or
partial list publication. The input-entry budget admits exactly 4,096 entries
(then exact-key deduplicates) and refuses 4,097 transactionally. A moved bound
owner has been exercised through `NgioCollisionSceneQuery` for ignored grass,
ignored base, and cliff routing; this is project evidence, not native filter
or callback-order equivalence.

**Confirmed controlled fixture:** the synthetic placement fixture binds one
case-normalized live list entry twice, reports list provenance/counts in
`collision-settings-binding`, and preserves deterministic capsule placement;
all NDJSON lines parse with Python standard-library JSON and no publication or
output artifact is produced. This is project-normalized behavior only.

**Unknown/refused:** native list warning/drop behavior, runtime-ID collision
semantics as an intended policy, native winning-record timing/membership,
typed form coercion, texture sampling, Havok/native scene equivalence, and
collision-CGID publication remain Unknown or refused.

## 2026-08-28 - Endpoint-authoritative capsule repair and pinned source review

**Confirmed upstream evidence:** the pinned NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` uses
`hkpScale=0.0142875f`, scales the lower endpoint, and constructs the capsule
with local endpoints `(0,0,0)` and `(0,0,end-start)` in
`src/RaycastHelper.cpp:279-305` ([pinned source](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/RaycastHelper.cpp)).
The source's shape mutation is gated by
`abs(oldRadius-radius)>1.0f` and mutates the cached capsule height/box extents
in `src/RaycastHelper.cpp:325-335`; the offline provider deliberately
recomputes each request and does not reproduce that stateful cache hazard.
The pair collector walks to root, applies the root layer/ignore/cliff rules,
sets `earlyOut`, and appends each accepted pair without an NGIO-side dedup
loop in `src/RaycastHelper.cpp:89-131`. The ordinary phantom result derives
the first body and ORs cliff flags in `src/RaycastHelper.cpp:437-452`.

**Confirmed project repair:** capsule endpoints are authoritative. The
redundant positive `verticalSpan` remains finite and coherent with
`halfExtents[2]`, but it is no longer required to equal a separately rounded
binary64 endpoint subtraction. The actual normalized provider and
`NgioCollisionSceneQuery::Evaluate` now accept the independently rounded
binary32 regression values and reach a colliding triangle. Numeric tests cover
near-parallel/coplanar segments, inclusive edge/vertex and large-finite
tangencies; BVH tests cover multi-node traversal, invalid/inverted/non-finite
AABBs, unbuilt queries, shuffled stable keys, and bounded output. Pair-only
visual routing is repeated to confirm the project-defined first-body order.

**Unknown/refused:** the primary source does not establish Havok tangency
epsilon, welding/backface behavior, simple-phantom order, callback
multiplicity, early-out polling, native filtering timing, CELL membership or
order, or equivalence of hkpScale/raw shape caching. Those remain explicit
Unknowns; static overlap remains project-normalized and native collision-CGID
publication remains prohibited.

## 2026-08-28 - Project-normalized NGIO mode-one capsule phantom

**Confirmed source evidence:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:299-489` constructs the mode 1+ capsule/box phantom
from the cast endpoints and consumes `GetPenetrations` body pairs. The
collector contract exposes body/hit-object/cliff identity rather than ray
fraction, contact position, or normal. `src/RaycastHelper.cpp:49-143` supplies
body/layer filtering and `src/RaycastHelper.cpp:521-691` supplies the ordinary
decision context. This is source evidence for pair-only use, not Havok
narrowphase equivalence.

**Confirmed project evidence:** `QueryNormalizedCapsuleTriangleOverlap` uses a
finite segment-to-triangle minimum-distance calculation in binary64, compares
distance squared to radius squared inclusively, and rejects malformed or
nonfinite input. `CollisionBvh::QueryAabb` bounds narrow-phase candidates;
`NormalizedCollisionSceneProvider::QueryPhantom` sorts candidate keys,
deduplicates bodies, emits stable pair-only records, and returns no partial
results on workspace failure. Mode-one config conversion rejects a zero width
multiplier when fallback capsule dimensions would otherwise produce a zero
radius. Successful normalized phantom batches report the BVH candidate count
as bounded diagnostic work; no native performance conclusion is drawn.
`NgioCollisionSceneQuery::ValidateBatch` and
reduction reject geometry-kind mixing and do not read unavailable pair-only
geometry.

**Confirmed controlled fixture:** a synthetic normalized triangle scene and one
explicit canonical `GrassControl.ini` (effective mode 1, depth 5, height 7.5,
layer 7, empty unrelated lists, zero texture width, multiplier 0.3) drove
scene preflight, capsule placement, and in-memory logical CGID assembly twice.
Stdout was byte-identical after elapsed-time normalization, every line parsed
with Python standard-library JSON, placement retained 125 of 256 instances,
and assembly retained 125 instances. Publication authorization and output
were false, and no CGID/private/staging artifacts were created.

**Unknown/refused:** Havok tolerance/narrowphase, native scene membership,
native collector order, transforms, native cache rewrites, and production
collision-CGID publication remain unresolved. No runtime, modlist, private
capture, or proprietary input was used.

## 2026-08-28 - Explicit NGIO collision-config resolver

**Confirmed source evidence:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` defines collision defaults in
`include/GrassControl/Config.h:17-30`, reads the relevant keys in
`src/Config.cpp:60-73`, and tokenizes collision layers with space/comma/tab/plus,
parsing integer layers `0..63` into a 64-bit mask in
`src/RaycastHelper.cpp:493-505`. The same source line 70 assigns
`Ray-cast-mode` to `EnsureMaxGrassTypesPerTextureSetting`, leaving
`Config::RayCastMode` at its default. The repository does not import
SimpleIni; it admits and tests a strict canonical subset instead.

**Confirmed implementation:** `NgioCollisionConfig` resolves the supported
settings from pure text or one explicit regular file with a 1 MiB byte cap,
line/key/string caps, UTF-8/BOM/NUL handling, finite numeric ranges, stable
provenance, and exact input SHA-256. `ConvertNgioCollisionConfig` refuses
unsupported effective mode/cliff/form/width/disabled-ray semantics before the
normalized geometry path. Start, per-job, and final collision diagnostics read
depth, height, and the optional mask from the resolved settings value source;
they do not dereference manual CLI optionals. CLI diagnostics include path,
bytes, hash, parser contract, source commit, declared/effective mode, mask,
and blockers without file contents. Unit and CLI tests cover the boundary,
including an unresolved-mask value-source seam and repeated byte-identical
refusal output with no fixture artifacts. No runtime, modlist, private
capture, or proprietary input was used.
The successful manual collision-ray fixture also parses every stdout line with
Python's standard `json` parser, including start, per-cell, summary, and
outcome records; this is structural NDJSON evidence, not native equivalence.

## 2026-08-26 - Capsule target-owner identity contract and stock census (offline)

**Confirmed (pinned upstream structure):** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` models the collision target as an
`NiBlockPtr<NiAVObject>` at `include/bhk.hpp:340-345`; the
`bhkNiCollisionObject` body reference is separate at `include/bhk.hpp:441-449`,
and `src/bhk.cpp:11-18,46-60` serializes/returns both references separately.
This establishes a serialized AV pointer plus body edge, not native ownership.

**Confirmed (parser-backed tests):** the shared
`ValidateNifPrimitiveChainOwnerIdentity` seam admits null and exact-owner
targets, classifies a valid different AV target as `target-owner-mismatch`,
and refuses every pairwise block alias and body/shape edge mismatch as
`invalid-block-identity`. Both direct and nested diagnostics preserve zero
placement/composition output on refusal. Serialized target census counters are
limited to sole-owner capsule assets and distinguish null, exact owner, other
root-reachable AV, and other decoded AV targets.

**Confirmed (repository-local stock, LZ4):** the command using
`Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa`
selected 8,141 assets and 48 sole-owner capsule assets. Before the contract
change, direct schema 8 classified all 48 as `invalid_block_identity`; nested
schema 9 classified 27 as `invalid_block_identity` and 21 as
`non_nested_path`. After versioning, direct schema 10 classified 15 ready and
33 `unsupported_owner_rotation`; nested schema 11 classified 27
`unsupported_path_transform` and 21 `non_nested_path`. In both modes the 48
target relations were exact selected-owner targets (null 0, other reachable
AV 0, other decoded AV 0); target-owner mismatch was 0.

Repeated direct stdout matched at SHA-256
`252b525594b6546c3b08bfbcc81f8260589e75dac599b629842898671a621ed6` and
repeated nested stdout matched at SHA-256
`e113692a85fe42a53638cc60967a346b5ec3acc784540c9d42969ace7a501d01`.
The pre-change hashes are reconstructed from the same normalized aggregate
records by restoring the old gate and removing versioned fields:
`66c499a58d1948697b226975af7ef823e8aed4d6dd28abf5d925c45a099b6362`
(direct schema 8) and
`8f60ab1005e4989e1b7ac2ab66ad993e5ddc86bbeec581ec6d5252186a72849b`
(nested schema 9). They are historical comparison values, not a second stock
read. No target relation is treated as runtime/native ownership.


## 2026-08-26 - Nested compatibility and typed-refusal counter repairs

**Confirmed (owner attachment compatibility):** adapting the shared binary64
composition seam preserves the v2 owner-attachment contract. A finite path
whose composition overflows reports `nonFiniteOutput`, the exact error
`owner transform composition is non-finite`, and the legacy no-index sentinel.
A non-finite or zero-scale path element reports `malformedPath`, retains its
concrete path index, and emits the exact legacy catalog-path error. The shared
v3 composition result remains richer and is not weakened.

**Confirmed (synthetic catalog metadata):** project-owned decoded metadata
constructs one lane for each reachable v3 refusal status and verifies typed
counter sums, ready/refused partitioning, blocker retention, and zero derived
output on refusals. `sharedCompositionFailure` remains defensive/unreachable
under the exact signed-permutation, positive-zero, unit-scale admission gate;
the gate is not weakened to force a case. Main, repeated, and path-limited
parser-backed results carry the same aggregate invariants.

No runtime, modlist, private capture, proprietary asset, or production/native
integration was used.

## 2026-08-26 - Nested project-normalized capsule composition (offline)

**Confirmed:** `ComposeNifNormalizedOwnerTransform` is the single bounded
parent*local row-major composition implementation used by the existing owner
attachment and the new v3 nested capsule diagnostic. It validates ordered
root-to-owner parent links, unique block identities, caller path limits, and
finite/nonzero scales before binary64 composition.

**Confirmed (parser-backed):** exact signed-permutation SO(3) paths with exact
positive-zero translation and +1 scale admit a genuine nested ancestor. The
synthetic paths `Rz(+90) * Rz(-90)` and
`Rx(+90) * (Rx(-90) * Rz(+90))` compose exactly to identity and positive-Z
quarter-turn respectively. Reversing the second order refuses at the
existing exact composed-rotation bridge. Negative zero, reflection,
translation, and non-unit scale gates refuse explicitly.

**Confirmed (CLI):** `--nested-capsule-placement-diagnostic` emits only
deterministic aggregate schema 9 counts, blocker masks, contract, and bounded
owned-byte accounting. Default selection, schema-8 output, and catalog-only
schema 3 remain separate. No source paths, private bytes, placements, or
production/native-ready flag are emitted.

**Inference:** exact closed-domain composition is auditable project evidence
for these synthetic inputs only. **Unknown/refused:** native Havok/body
attachment, general matrices, owner translation/scale effects, scene/filter/
query semantics, provider wiring, and CGID equivalence.

## 2026-08-26 - Schema-25 evidence review repairs

**Confirmed (offline):** the schema-25 branch-triad analyzer now compares one
quaternion sequence set across all three ordered repetitions for each branch.
It reports the actual quaternion and motion agreement booleans and requires
both gates, along with candidate semantic admission, before branch or
aggregate uniqueness. A run-02/run-03 quaternion mutation and a motion-lane
mutation now produce deterministic refusal status/reasons.

**Confirmed (held validation):** schema-25 role/control validation has an
explicit `require_native_envelope` mode. Compact `branch`/`role`/`marker` /
`matrix_words`/lane records remain available to offline normalization only;
the held `validate_capture` dispatch requires all native branch identity fields
and native observation lanes where applicable. Absent, partial, and mixed
compact/native representations are refused for both experimental and control
records. Schema-22/23/24 compatibility paths are unchanged.

The repaired source hashes are recorded in [SOURCES](SOURCES.md) and the
reproducible validation counts in [build-report](build-report.md). No native
runtime, staging, private capture, proprietary asset, or production
integration was accessed.

## 2026-08-26 - Schema-25 native branch-triad source chain (offline/static)

**Confirmed (source/contract):** the native probe now emits a separately
versioned schema-25 envelope for the closed branch triad. Experimental records
carry the exact role, branch marker, nine matrix words, and existing
SetRotation quaternion/motion observations; the final pine05 control carries
the same envelope with branch observations absent. `src/CollisionProbe.cpp`
and `src/CollisionProbeContract.{h,cpp}` implement the emitter and contract
validation at the current source revisions (see `git diff` and the pinned
source hashes in [SOURCES](SOURCES.md)).

**Confirmed (offline validation):**
`tools/summarize_collision_capture_schema25.py` is an independent schema-25
reader. It authenticates exact schema/event/fixture/lifecycle fields, enforces
the closed role and matrix map, maps native quaternion/motion words, refuses
mixed schema-23/schema-24 fields, and checks the historical bounded body only
through an in-memory schema-24 adapter. The held validator dispatches to this
reader only when the runner supplies the schema-25 branch and role.

**Confirmed (offline patch/staging):**
`tools/patch_controlled_branch_triad_rotation.py` authenticates the retained
57,395-byte pine05 base source (`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`),
requires the exact original nine little-endian words, changes only the
selected public nine-word matrix, and creates a private destination once with
no-follow/owner/identity checks and readback verification. Derived private
hashes are m00 `8e90fbc8f14d15053844484d1280ce0d8f9e2e1065f974dfebeb51e4620a2093`,
m11 `a1182423fca79ee35b4884b4c1bab35ae913926c82bbeb04dddcc1f39d4fa5c0`, and
m22 `773dc4e836129146b5b03d4d2cdf73ad695c8397c437731396710173baec6b4a`.

Focused C++ contract tests pass 1/1 executable; schema-25 reader, validator,
candidate, analyzer, and patch tests pass 16/16; shell syntax and isolated
runner mode tests pass. A setup-only selected-Proton diagnostic produced only
the bounded private `PrelaunchSetup.json`; no private native runtime capture
was created and no Skyrim process was launched during this implementation
pass.

**Unknown:** native branch selection, repeated runtime agreement, native
operation order, collision/provider behavior, and production integration.
Those require the sequential runtime protocol after all build/staging gates;
the production flag remains false.

## 2026-08-26 - Schema-25 public branch-triad selection and contract

**Confirmed (offline):** `tools/owner_rotation_branch_triad_search.py` uses a
clean-room `Fraction`/integer binary32 dependency, authenticated by held
owner/no-follow reads and fixed SHA-256 pins. It generates normalized binary32
quaternions with no host floating-point conversion, rounds a row-major matrix,
and enforces finite, scale-one, orthogonal, determinant-one, strict-largest,
trace-nonpositive gates for each of `m00`, `m11`, and `m22`. The exact branch
term is `1 + ((largest-other_a)-other_b)`; reassociation is a distinct refused
competitor. The search reads no capture, game, modlist, or runtime input.

**Confirmed (bounded result):** seed `2959855665`, attempt bound `65536`, and
candidate bound `2048` produced 12,636 attempts, 10,402 valid rotations, and
branch candidate counts `m00=2204`, `m11=2048`, `m22=2160`; domain-refused
counts were `8198/8354/8242`. Deterministic selected matrices are recorded in
the schema-25 contract spec. Each selected matrix is distinct, has no signed
zero, and has six output semantic classes across the complete seven-member
family; reciprocal and inverse-scale share class 0 and the minimum competitor
distance is one ULP. Selector result digest:
`a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b`.

**Confirmed (contract):** `tools/schema25_owner_rotation_branch_contract.py`
defines schema 25, exact branch markers, exact role order
`m00/run-01..03`, `m11/run-01..03`, `m22/run-01..03`, then
`pine05-control-01`, and fail-closed plan validation. Its preflight is
aggregate/public only and reports native prerequisite pending; no schema-25
emitter/reader is present in the frozen schema-24 runner, so no runtime,
staging, patch, or capture was attempted in this milestone.

**Confirmed (offline implementation seams):** the independently pinned
`admit_owner_rotation_candidates_schema25.py` evaluates the complete seven
member public family; `summarize_collision_capture_schema25.py` accepts only
an already-held normalized record and emits aggregate digests;
`analyze_controlled_owner_rotation_branch_triad.py` requires exact ordered
three-per-branch records plus the final control and refuses zero or multiple
semantic classes; and `patch_controlled_branch_triad_rotation.py` accepts only
the exact base-image word tuple and public branch matrix in a bytes-only
transformation. It intentionally refuses file creation while native schema25
source support is pending. Focused evidence-tool tests pass 6/6.

**Inference/Unknown:** the selected triad closes offline branch-input coverage
prerequisites only. It does not establish native branch behavior, exact
quaternion or motion agreement, operation order, ownership/composition,
provider/collision/CGID behavior, or production integration. The next step is
a separately reviewed schema-25 emitter/reader and closed patcher before any
runtime authorization.

## 2026-08-26 - Schema-24 m00 binary32 equivalence certificate

**Confirmed:** the new standalone certificate authenticates exact held/no-follow
bytes for its versioned specification and clean-room integer/rational math
dependency before parsing or execution. The implementation is pinned at
`tools/schema24_m00_equivalence_certificate.py:39-162,170-275,286-372,376-452,457-520,524-613`
with SHA-256
`c8c9854c883ac3f48257bbe88c8be0d17d7fdd5ff94f8a82bf5e196dc71afaa1`; its
math dependency is pinned at
`tools/schema24_m00_equivalence_math.py:21-165,167-235` with SHA-256
`1247e50b9360ff38f5c5a7293c237f7c457fd76181c9b0aa9c071f87c8d2cf73`; and its
canonical specification is
`tools/schema24_m00_equivalence_certificate_spec.json` with SHA-256
`599c1db92c6efa343aef45cd9aba2624f532eb09a6b5c547e71937b6615ec82a`.

**Confirmed (complete symbolic domain):** the exact common root domain has
2,097,152,001 words: all significands for exponent fields 2..251, plus only
the minimum significand at field 252. The certificate's universal integer
identities establish unchanged significands for exact multiplication/division
by powers of two, and establish `0.5/root == 1/(2*root)` by cross
multiplication for every admitted exponent/significand. The complete
8,388,608-significand reciprocal scan found relation counts exact=1,
lower=4,194,554, upper=4,194,053, tie-even=0, tie-odd=0. Boundary, numerator
implication, relaxed-domain refusal, and deterministic digest checks are
machine-checked; focused tests pass 6/6.

**Confirmed conclusion:** under binary32 RN-ties-even with MXCSR rounding
control `00`, FTZ=false, DAZ=false, the two scalar exact values and reciprocal
exact values are identical before rounding. Equal reciprocal bits and equal
numerator inputs therefore yield identical final `mul32` lanes. The canonical
result digest is
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.

**Inference/Unknown:** this closes F-250/F-251 ambiguity only for the stated
arithmetic/output domain. Native operation order remains unknown but is
output-irrelevant there; arbitrary hardware modes, subnormals, term/matrix
generation, native conversion, runtime, providers, collision, CGID, and
production equivalence remain outside the certificate.

## 2026-08-26 - Bounded offline m00 sequence-order search

**Confirmed:** a separate deterministic tool evaluated the two exact schema-24
m00 sequences over project-authored row-major rotation matrices generated from
binary32-normalized quaternions. The fixed seed is `1592639717`, the attempt
bound is 8,192, and the accepted-matrix bound is 512. The implementation
applies finite/normal binary32 input and intermediate gates, scale-one
orthogonality/determinant checks, strict `m00`-largest and trace-non-positive
branch checks, and the exact `1 + ((m00-m11)-m22)` association. The pinned
integer arithmetic source is `tools/admit_set_rotation_semantics.py`, SHA-256
`d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8`;
implementation locations are
`tools/owner_rotation_m00_sequence_search.py:59-116,173-179,201-223,259-318`.

**Confirmed:** 3,513 attempts yielded 2,657 valid rotations; 512 passed the
strict branch and both candidate safety gates. All 512 sequence pairs were
equivalent, with zero domain refusals and zero separators. The corpus digest
is `dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f` and
the fixed specification digest is
`b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4`.

**Confirmed (loader boundary):** the normal search authenticates the exact
held/no-follow specification bytes against the canonical digest before JSON
parsing or use. Focused tests cover canonical success, same-owner bound
replacements (`8191`, `511`, `15`), held path replacement, in-place tamper,
and explicit override refusal.

**Unknown:** native operation order remains unresolved. This finite search
does not establish arbitrary-matrix, hardware-mode, or runtime equivalence,
so no runtime discriminator was attempted and no production integration was
changed.

## 2026-08-26 - Schema-24 m00 exact-three/control discriminator result

**Confirmed:** the rebuilt plugin completed exactly three ordered m00 schema-24
roles and one stock pine05 control. Held validation, manifest identity,
terminal success, cleanup, and retention passed for all four roots. The m00
analyzer now authenticates a versioned schema-24 candidate source, which in
turn authenticates the frozen legacy candidate source before in-memory use.

**Confirmed (bounded):** the closed family contains 36 candidates. The two
new strict-m00 expressions—reciprocal `0.5/sqrt(term)` and
`1/rounded-scale` multiplied by the off-diagonal sums—both match the captured
quaternion and motion lanes exactly across the three repeated records. The
analyzer therefore returns `sequence-order-ambiguous` with result digest
`8ea671c449ad637ad4c4a61559830bdae6c6373ede37d165aa43478644a93f53` and does
not admit either operation order. The two sequences have one exact output
class, so semantic output is unique while the internal order remains unknown.

**Unknown:** the native m00 operation order remains unresolved. This result is
not evidence for a generalized matrix converter, ownership/composition,
collision behavior, CGID semantics, or production integration. The completed
role series is not repeated; a further formula or discriminator requires
independent review.

## 2026-08-26 - Schema-24 plugin rebuild and fresh m00 role boundary (historical; F-250 supersedes)

**Confirmed (offline):** the existing pinned builder completed the plugin and
package rebuild with four-way caps. The rebuilt ignored DLL is 1,431,040 bytes
and has SHA-256
`400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766`.
The runner, schema-24 held validator, and m00 analyzer now bind this identity;
the prior schema-23 identity remains historical for the retained schema23
evidence.

**Confirmed:** the prior m00 role-01 failure remains retained and excluded. A
new closed role tuple is now required:
`20260826-owner-rotation-m00-rebuild-typed-phase-01`, `-02`, `-03`, and the
matching pine05 control. These fresh roots are absent. No post-build staging or
capture run has occurred, and no prior failed root is reused.

**Unknown/next:** one reviewed staging-only m00 preflight is required before the
new role series. Native m00 branch selection, candidate uniqueness, and exact
quaternion/motion agreement remain unobserved. General conversion, ownership,
composition, collision, CGID, and production equivalence remain outside scope.

## 2026-08-26 - Schema-24 m00 run stopped by stale plugin artifact (historical)

**Confirmed:** the one authorized staging-only m00 preflight completed selected
Proton setup/profile, fresh-prefix/registry setup, controlled-model staging,
authenticated setup publication, cleanup, and retention without a game launch.
The first m00 capture role then exited 1 and was preserved; no later m00 role or
control was run.

**Confirmed held-validation result:** setup publication was canonical, but the
captured plugin produced schema 23 and no m00 discriminator marker or
SetRotation target. The bounded validator returned
`native-log-set-rotation-target-refused`; the result is a stale plugin/source
artifact mismatch, not native candidate evidence. No branch, quaternion, or
motion-lane comparison is admitted.

**Unknown/next:** the pinned 1,428,992-byte plugin artifact predates the schema24
m00 emitter contract despite the current source containing that contract. A
fresh pinned-builder rebuild and pin review are required before any new runtime
series. Roles 02/03 and the pine05 control remain halted; no retry is authorized
in this checkpoint. Native conversion, general ownership/composition,
collision, CGID, and production equivalence remain outside scope.

## 2026-08-26 - Schema-24 largest-diagonal-m00 discriminator preflight (superseded by F-250)

**Confirmed (offline):** the new m00 discriminator uses a distinct schema 24
contract and accepts only the exact public row-major matrix

```text
0x3E860DCA 0x3F1197EE 0xBF479D4D
0xBE8F3FF6 0xBF3A7F5D 0xBF2013A2
0xBF6C75B9 0x3EC385A4 0xBD0183C6
```

It is finite, scale-one, strictly `m00`-largest, and trace-non-positive, so it
selects the intended largest-diagonal branch without a trace-positive shortcut
or diagonal tie. The closed candidate family remains 34 entries. The bounded
synthetic partition test produces digest
`147e2ab073ee74623c4d2ffe7fd44f0c4f2cdcd0f0f7cff3df11031a42d1157a`; this is
candidate-partition test evidence, not native output evidence.

**Confirmed (offline):** schema 24 requires the m00 marker, exact fixture and
matrix identity, the existing SetRotation experiment/range/constants/MXCSR
contract, and the complete absence of the trace marker in the m00 path. The
pine05 control must remain marker-absent. The held analyzer authenticates the
candidate tool and versioned schema-24 summarizer, enforces four distinct held
roots, compares only aggregate lane counts/digests, and publishes no paths,
addresses, or raw words.

**Unknown/pending:** the four new m00 roots are absent, so no native branch,
candidate uniqueness, or exact quaternion/motion result is claimed. The next
reviewed action is one staging-only m00 preflight, followed only after its
success by the three m00 roles and conditional pine05 control. Schema22/23
evidence, native/general conversion, ownership/composition, collision, CGID,
and production equivalence remain outside this checkpoint.

## 2026-08-26 - Catalog-derived direct-capsule placement diagnostic (offline)

**Confirmed:** the new immutable catalog adapter evaluates each decoded asset
once in catalog order and retains bounded typed statuses. A ready entry has
one exact direct serialized capsule chain, coherent block references, a
contiguous owner path whose ancestors have exact identity rotation/unit scale,
and a final owner matrix accepted by the existing three-input owner bridge.
Capsule radii must be bit-identical and positive; serialized rigid translation
XYZ is copied while its fourth lane must be positive zero. Ready values route
through `EvaluateNativeCapsulePlacementCandidate`; refused entries expose no
derived words. Every entry with a primitive chain also retains its exact
`NifPrimitiveSemanticBlocker` mask; ready candidates preserve nonzero masks and
the aggregate output reports the retained OR mask.

**Confirmed test boundary:** synthetic bytes flow through the actual NIF
catalog builder before adapter evaluation. Identity, positive-Z,
trace-positive, box, unequal-radius, nonidentity-ancestor, and unsupported-
final-rotation cases are covered, along with caller-bounded path/retention
limits and transactional refusal. Full selection output adds aggregate schema-
8 bounded candidate fields while catalog-only schema 3 is unchanged.

The focused catalog test additionally runs all 288 one-bit trace-matrix
mutations and explicit negative-zero, transpose, arbitrary finite, nonfinite,
owner-count, chain, radius, and translation-padding cases through the parser.
The collision-preflight CTest invokes the real selector twice and checks
deterministic schema-8 aggregate-only output, including blocker count/OR
invariants, while the schema-3 catalog-only branch remains free of candidate
fields.

**Inference/Unknown:** this is a project-normalized diagnostic join, not proof
of general NIF transform composition, native attachment or query behavior,
serialized-quaternion causality, collision/provider semantics, or production
CGID equivalence. No runtime or private/proprietary input was used.

## 2026-08-26 - Exact trace-positive owner bridge extension (offline)

**Confirmed:** the isolated C++ owner-rotation bridge accepts one additional
public trace-positive row-major matrix only after an exact nine-word match. It
executes the documented reciprocal trace-positive sequence with integer
nearest-even binary32 barriers and sends the resulting XYZW words through the
owned SetRotation v2 bridge. The exact public quaternion and nine motion lanes
match the independent test vectors; identity and positive-Z quarter-turn
behavior is unchanged. A bounded C++/Python parity probe reports 4 quaternion
and 9 motion lanes with aggregate digest `1c9c058ff46d6c4f`.

**Confirmed boundary:** all 288 single-bit matrix mutations, unsupported
layouts/signs, and arithmetic/bridge refusals expose no derived words. No
runtime or capture command ran, and no provider, collision, CLI, CGID, or
production path was changed.

**Unknown/refused:** this does not generalize owner-matrix conversion, prove
native `hkpMotion` ownership or side effects, or establish collision/CGID
equivalence. The next broader conversion step requires separate reviewed
native source/layout/ownership evidence.

## 2026-08-26 - Typed-phase exact-three/control candidate result (three live runs plus control)

**Confirmed:** exactly three fresh typed-phase controlled trace runs and one
fresh typed-phase pine05 control ran sequentially after predecessor held
validation. All four runner commands exited 0; the three trace validations
passed with flags `0 1 1`, and the control passed with flags `0 0 0`. Setup and
terminal outcome artifacts used the canonical SHA-256 identities
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
`a8f183e08a8efa5e328f5dbf8cf5e02693fe57152183973a335b0f6449200e8e`.

**Confirmed:** the bounded analyzer uniquely selected
`reciprocal-trace-positive` from the two-candidate family. It matched 12/12
quaternion lanes and 27/27 motion lanes across the three controlled records;
`divide-by-rounded-scale-trace` matched 9/12 quaternion and 15/27 motion
lanes. Both candidates had zero refused records. The result digest is
`107e38659e873b7630a1873aeeb9d47c9f186d61d6920de98e06df825146fa7a`, and the
source identity digest is
`49952af5ee00a6c4363c06a8aa537136df3fe584eb84f7cc1881fc7d7617460f`.

No cleanup failure, owned survivor, or `ogc` unit remained after any run.
Private Proton/log content remains unpublished. This is bounded evidence for
the pinned runtime/plugin and one public trace-positive matrix only; it does
not establish general matrix conversion, native ownership/composition,
collision, CGID, or production equivalence. No further runtime is authorized
by this checkpoint.

## 2026-08-26 - Preceding controlled-model staging-only live confirmation and typed-phase role reset (superseded by F-244)

**Confirmed:** exactly one fresh
`--prelaunch-staging-only --stage-controlled-owner-model` invocation for the
pine05 fixture exited 0 after selected-Proton verify-only/profile, fresh-prefix
initialization, registry add/readback, controlled-model staging, authenticated
setup publication, and cleanup-before-retention. The owner-only canonical
setup artifact is 150 bytes with SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
records `staging-preconditions/success/child_status=0/reason=setup-complete`.

**Confirmed:** the controlled-model, plugin, and Address Library identities
were respectively
`2ca6649a02b1e3edb4a8075c449a176ae08d983f482199e106741b32d4df40b1`,
`8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0`, and
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
No `NativeRunOutcome`, `CleanupFailure`, Gamescope, Proton game launch,
Skyrim, native capture, manifest, or capture artifact was produced; no owned
runner/launcher/game process or unit remained. This confirms the controlled
staging/setup/no-game boundary only.

**Confirmed offline role boundary:** the analyzer now accepts only
`20260826-owner-rotation-trace-typed-phase-01`, `-02`, `-03`, and
`20260826-owner-rotation-trace-typed-phase-pine05-control-01`, in that order.
Original, retry, and post-staging role names are rejected before evidence
evaluation. Schema 23, emitter/validator semantics, candidate arithmetic,
and exact-three/control logic are unchanged.

**Inference/Unknown:** this successful staging path rules out the controlled
model transaction as a deterministic explanation of the retained
post-staging-01 setup-publication failure, but cannot recover that historical
suppressed phase. No schema23/native conversion, collision, CGID, or
production behavior is established. F-244 records the subsequent exact-three
trace/control result; the remaining general-conversion and production gates
are still refused.

## 2026-08-26 - Publisher-phase repair and controlled-model staging-only path (offline/static)

**Confirmed:** the shared setup/native telemetry loader returns only the
bounded internal statuses `120` (sensitive-FD boundary), `121` (source
authentication/loader), and `122` (publisher execution/write). The prelaunch
boundary translates these into fixed launch-stage reason enums and maps every
other nonzero outcome to the generic publication failure. The compiled
publisher runs in a child and must provide an exact completion token; its
low-level exits, signals, selected exit values, and exception text cannot
choose a phase. No private streams,
paths, commands, or raw statuses are retained.

The completion boundary is an authenticated-source trust boundary, not a
sandbox: a deliberately malicious pinned source could inspect inherited file
descriptors or attack the loader process. The claim is limited to preventing
publisher-selected termination from being interpreted as internal status 120
or 121.

**Confirmed:** the new `--stage-controlled-owner-model` subordinate option is
accepted only alongside `--prelaunch-staging-only` and the pinned pine05
fixture. An offline full-shaped test invokes the real descriptor-bound
controlled-model staging child, then the authenticated setup writer; it checks
the staged destination, held directory descriptors, setup-success tuple, and
absence of a launch sentinel. Selected-Proton verify-only/profile, fresh-prefix
initialization, and registry add/readback still run inside the fresh isolated
prefix. Trace capture remains disabled and the runner does not enter the
Gamescope/headless path or launch a Proton game or Skyrim.

**Unknown:** the suppressed phase of the separately retained
post-staging-01 live failure remains Unknown and is not retroactively
reclassified by this static repair. F-243 subsequently confirmed the
controlled-model staging-only chain in one live run; F-244 records the later
typed-phase trace/control result. General conversion and production gates
remain refused.

## 2026-08-26 - Typed setup-publication phases and controlled-model staging-only path (offline/static)

**Confirmed:** the authenticated setup publisher now returns only bounded
internal phase statuses for sensitive-FD boundary failure, source
authentication/loader failure, or publisher execution/write failure. The
prelaunch helper maps these to the corresponding allowlisted launch-stage
`NativeRunOutcome` reasons while retaining outer status 125 and the historical
generic fallback. No raw status, exception, path, command, or stream is
retained.

**Confirmed:** `--stage-controlled-owner-model` is accepted only together
with `--prelaunch-staging-only` and the pinned pine05 model. The existing
descriptor-bound controlled-model staging child can therefore be exercised
through authenticated setup publication without enabling trace capture or
reaching Gamescope, the headless launcher, a Proton game launch, or Skyrim.
Selected-Proton verify-only/profile, prefix initialization, and registry
add/readback still execute inside the fresh isolated prefix. The offline
full-shaped fixture verified the destination bytes, held descriptors,
setup-success artifact, and absent launch sentinel.

**Unknown:** the one post-staging-01 live attempt remains a typed generic
telemetry-publication failure; its suppressed phase is not retroactively
assigned. F-243 subsequently confirmed the controlled-model staging-only chain
in one live run. F-244 subsequently records the completed typed-phase
exact-three/control sequence.

## 2026-08-26 - Post-staging trace attempt after staging-only pass

**Confirmed:** exactly one fresh post-staging-01 trace command exited 125.
Its only canonical artifact was an owner-only 188-byte schema-1 native
outcome with SHA-256
`801e4e7a308ce6d28342a502b87c382862722d428b2a2384e161ea6bcd41c946`,
classified `launch/failed/telemetry-publication-failed` with
body/cleanup/retention `125/0/0`. The retained private runtime proves the
controlled-model, plugin, and Address Library staging identities, but no
setup/native/schema/manifest artifact was produced.

**Unknown:** the suppressed setup-publication phase and child cause. No
Gamescope/Skyrim launch, owned runner survivor, or owned unit was observed;
roles -02/-03/control were not run. This result is retained as a halted
failure and is not evidence of native conversion.

## 2026-08-26 - Historical post-staging schema-23 trace-role migration (superseded by typed-phase reset)

**Historical confirmed checkpoint:** the controlled trace analyzer then
accepted only the exact fresh `post-staging-*` role sequence and rejected the
original and prior `retry-*` names before evidence evaluation. Those names are
now retired because the first role is retained failure evidence; the current
analyzer accepts the typed-phase series recorded above.

**Confirmed:** this change is limited to evidence-role identity. Schema 23,
the emitter/plugin identity, validator semantics, candidate formulas, and
exact-three/control sequencing are unchanged. The old retry root remains
retained historical failure evidence and is not reused; all four new target
names were absent from the private capture directory at audit time.

**Unknown:** no runtime or capture command was run for this historical
migration, so no valid schema-23 trace/control evidence existed then. The
next action at that checkpoint was exactly one fresh typed-phase-01 trace;
F-244 subsequently records the completed typed-phase exact-three/control
sequence.

## 2026-08-26 - Live staging-only boundary confirmation (one approved run)

**Confirmed:** exactly one fresh `--prelaunch-staging-only` invocation exited
0 after full normal prefix/registry/asset/config staging and authenticated
setup publication. The owner-only 150-byte `PrelaunchSetup.json` has SHA
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`, and
strict canonical readback accepts
`staging-preconditions/success/child_status=0/reason=setup-complete`.
Cleanup completed before retention and no owned runner/game process, unit, or
`CleanupFailure` artifact remained.

**Confirmed boundary:** no native outcome/capture, `SHA256SUMS`, Gamescope,
Proton game, or Skyrim launch occurred. The retained isolated private prefix
had one registry match; this does not support a “no registry state” claim,
while containment showed no use of the user's Steam/Skyrim prefix. The
command emitted no terminal text; canonical exit/artifact/cleanup state is
authoritative.

**Unknown:** the earlier full-mode-only
`telemetry-publication-failed` child cause remains unknown. This run confirms
only full normal staging/setup publication and the no-launch cleanup boundary;
F-243 separately confirms the controlled-model variant. The prelaunch handoff
blocker is removed; F-244 subsequently records the completed typed-phase
exact-three/control sequence under the new role contract.

## 2026-08-26 - Full prelaunch staging-only diagnostic boundary (offline/static)

**Confirmed:** `--prelaunch-staging-only` is a mutually exclusive developer
mode. It follows the full prelaunch helper through fresh-prefix setup,
registry add/readback, descriptor-bound full staging, and authenticated
`staging-preconditions/success/setup-complete` publication, then exits before
the Gamescope/headless launcher. After setup success it disables native outcome
publication, proves cleanup before retention, and emits no native success
artifact. Setup publication failures remain typed
`launch/telemetry-publication-failed` outcomes.

**Confirmed by offline tests:** the new lifecycle finalizer requires a success
setup record, orders cleanup before retention, refuses cleanup/retention
failure, and does not execute Gamescope/headless sentinels. The focused
prelaunch/native packet ran 79 tests; the mode shell suite passed. No runtime,
Proton, Wine, Gamescope, Skyrim, profile, or capture command was run.

The live result and its remaining causal **Unknown** are recorded above. This
static implementation record does not itself establish the prior failure
cause or any native/schema23/collision/CGID behavior.

## 2026-08-26 - Authenticated setup/outcome publisher boundary (offline/static)

**Confirmed:** `observer-collision-runner-lifecycle.sh` now contains one
shared inline Python loader for `PrelaunchSetup.json` and
`NativeRunOutcome.json`. It accepts only a canonical absolute regular source
owned by the current user with owner-safe mode, opens it with
`O_NOFOLLOW|O_CLOEXEC`, caps it at 4 MiB, binds pre-open and post-read
device/inode/mode/size identities, checks the exact lowercase SHA-256, closes
the source descriptor before compiling the verified bytes, and retains only
the capture-directory descriptor across the child boundary. The source path
is never executed directly.

**Confirmed:** the runner pins the two publisher sources at
`86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
`121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`.
Offline tests cover correct and wrong hashes, symlink/writable/oversize
refusals, deterministic same-inode and namespace mutation after the bounded
read, source-FD closure, capture-only inheritance, telemetry failure mapping,
cleanup precedence, and signals.

**Boundary:** the top-level runner and sourced shell helpers remain reviewed
local trusted launch code; they are not immutable or self-authenticating
against same-UID mutation. This repair does not change schema 22/23, native
semantics, or production collision/CGID behavior.

Validation: focused publisher/prelaunch/native tests — 75 passed; full Python
discovery — 580 ran, 6 skipped; CTest — 35/35; all four relevant shell
harnesses, syntax, compile, local documentation links, diff, and tracked
private/proprietary audits passed. No runtime command was run.

## 2026-08-26 - Setup-only validation and retry telemetry result

**Historical sequencing checkpoint; superseded as current next-action guidance
by F-236 and F-237.**

**Confirmed:** one fresh setup-only diagnostic completed with the canonical
`registry-readback/success/setup-only-complete` result, child status 0, no
native/capture publication, and no registry residue. The retained failed
trace-01 root was not reused; a fresh retry-series trace was attempted once.

**Confirmed:** the retry ended at bounded launch status 125 with
`reason=telemetry-publication-failed`, `body=125`, `cleanup=0`, and
`retention=0`, and no `PrelaunchSetup.json`. This proves the repaired
telemetry distinction is observable; it does not identify the suppressed
child cause. No second trace or stock-control run was made.

**Unknown:** native owner-rotation conversion and exact-three/control
agreement remain unobserved. At the time of this checkpoint, the next step
was offline diagnosis of the setup-publication boundary. F-236 records that
setup-only subsequently passed and one typed retry occurred; F-237 now makes
offline/full-mode cause diagnosis and a reviewed decision the current next
step before any new runtime command.

## 2026-08-26 - Static authentication pin-chain repair

**Confirmed:** after the telemetry writer/lifecycle change, the current
static-IR specification, numeric-domain artifact, admission source, candidate
reader, and bridge comparator were rebound transitively by exact SHA-256. The
focused packet ran 170 tests with 5 skips and no failures. This does not alter
the frozen schema-22 digest or create schema-23 runtime evidence.

## 2026-08-26 - Exit-125 setup telemetry diagnosis and hardening

**Historical sequencing checkpoint; superseded as current next-action guidance
by F-236 and F-237.**

**Confirmed by control-flow inspection and an offline failing-writer fixture:**
the runner enables `NativeRunOutcome` before full prelaunch setup. A failure
publishing the setup artifact after prefix/registry/staging work returns 125;
the EXIT trap previously retained its initial `launch-failed` progress, so the
bounded result could contain no `PrelaunchSetup.json` while appearing to be a
native launch refusal. The regression now records the distinct allowlisted
`launch/telemetry-publication-failed` outcome. Successful setup publication
still emits exactly one canonical `PrelaunchSetup.json`.

**Inference for the retained run:** its private runtime state contains the
bounded staged prefix/overlay transaction, while the capture root contains no
setup artifact and a generic launch-failed outcome. This is consistent with a
setup telemetry write failure, but the original private child status was
suppressed and no stronger causal claim is possible.

At the time of this checkpoint no runtime retry had occurred. F-236 records
that a fresh setup-only run subsequently passed and one typed retry then
ended with `telemetry-publication-failed`; F-237 supersedes this next-action
text. The current next step is offline/full-mode cause diagnosis and a
reviewed decision before any new runtime command.

The failed trace root is not reusable. This historical continuation rule was
conditional on a clean setup-only run and is superseded by F-236/F-237:
setup-only passed, one retry occurred, and no further retry role series is
authorized pending offline/full-mode cause diagnosis and a reviewed decision.
The analyzer still rejects the old role names.

## 2026-08-26 - Schema-23 controlled trace run 01 launch refusal

**Confirmed:** one authorized first-run attempt for the schema-23 controlled
trace role ended before a valid setup/capture publication. The outer result
was 125; the bounded terminal outcome classified `body=125`,
`cleanup=0`, `retention=0`, and `reason=launch-failed`. No native record,
candidate comparison, or stock-control result was produced. The ignored
failure evidence was retained, no retry or later sequential run was made, and
no owned runner/Skyrim/Wine/Proton process remained.

**Unknown:** the native trace-positive conversion candidate remains entirely
unobserved. The schema-22 frozen historical validator/digest and all static
schema-23 compatibility gates remain unchanged. No causal attribution beyond
the bounded `launch-failed` category is made.

## 2026-08-26 - F-133 reciprocal-trace candidate evaluation

**Confirmed:** one closed reciprocal-trace candidate was added from the
historically documented F-133 operation order. It is restricted to row-major,
trace-positive matrices and uses authenticated integer binary32 barriers for
the trace, square root, reciprocal, skew multiplication, and W multiplication.
The ignored historical clean-room reference is pinned by SHA-256
`745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189` without
executing or copying it.

The retained result is `owner-rotation-conversion-refused` with 34 candidates,
zero exact candidates, and summary digest
`bece91caa5dc57b0b7c6fc9bfd069b7aeaf828b2d7c029c9f1281dcf2c2a6d2d`. The new
candidate matches 5/7 complete roles, 23/24 quaternion lanes, and 54/54
motion lanes among non-refused records; one trace-ineligible record refuses.
This remains corpus-bounded diagnostic evidence, not native algorithm
identification or production permission.

## 2026-08-26 - Pre-F-133 exact rational owner-rotation competitors

**Confirmed by public exact-vector tests and the unchanged retained corpus:**
the final-only textbook branch candidate and direct component-sqrt/copysign
candidate now use exact input rationals, integer branch/radicand comparisons,
and midpoint-square nearest-even binary32 rounding. No host floating-point
square root or approximation is used. Identity and all three 180-degree axis
matrices, both signs of the three public quarter-turn axes, and strict
diagonal-tie paths agree with the independently stated public outputs;
negative radicands and nonzero-subnormal output boundaries refuse closed.
Direct copysign preserves binary32 subtraction signed zero for all three skew
pairs, while final-only exact-rational zero is canonical positive zero.

The retained analyzer result remains
`owner-rotation-conversion-refused`: seven groups, 21 runs, q0/q1 agreement
7/7, 33 candidates, zero exact candidates, `no-exact-candidate`. The updated
candidate-summary digest is
`3372c9351db74b8a7689cfbc8cd40a3a61a30f657704f5b057e3e0cbb1f18d6b`.
This does not establish a generalized converter or native/engine semantics.

## 2026-08-26 - Duplicate-root admission repair

**Confirmed:** the owner-rotation discriminator now validates each role's
exact canonical `-01`, `-02`, and `-03` root set before opening evidence, then
opens all 21 roots and requires globally distinct held `(st_dev, st_ino)`
identities before reading records or evaluating candidates. Duplicate same-path
arguments, missing/repeated suffixes, and cross-role held-inode aliases refuse
closed. The canonical retained result remains seven groups, 21 runs, q0/q1
agreement 7/7, 33 candidates, zero exact candidates, and
`no-exact-candidate`.

## 2026-08-26 - Owner-world rotation candidate discriminator (offline)

**Confirmed by the descriptor-bound retained-evidence analyzer and focused
tests:** the seven declared role groups (three runs each) authenticate as
ready schema 12/13/14 records with exact repeated owner-world matrices,
matching native motion fields, q0/q1 agreement in all seven groups, finite
nonzero quaternion words, and bounded finite rotation matrices. The analyzer
keeps words in memory and publishes no capture paths or payloads.

The closed diagnostic inventory contains 33 named candidates spanning
row-major/transposed layout, trace/largest-diagonal branch order, per-operation
binary32 rounding, sign policy, optional final normalization, and the two
additional formulas required by the spec. The retained result is
`owner-rotation-conversion-refused`: 7 groups, 21 runs, q0/q1 agreement 7/7,
zero exact candidates, and refusal `no-exact-candidate`. The strongest
per-operation candidates remain mismatched on at least two groups; the
final-only-rounding and direct-component-sqrt/copy-sign entries are evaluated
as exact rational competitors using integer midpoint-square rounding. No
candidate is exact across the retained corpus.

This does not establish a generalized matrix converter. Serialized rigid-body
quaternion input remains excluded under ADR-0042; native ownership, nested
composition, engine behavior, and production collision/provider/compile-plan/
CLI/CGID integration remain **Unknown/refused**. No runtime or capture command
was run.

## 2026-08-26 - Bounded owner rotation routed through the owned bridge (historical baseline; superseded by F-245)

**Confirmed by the offline C++ build and capsule CTest:** the exact identity
and positive-Z quarter-turn owner-world row-major matrices route through
`NativeOwnerRotationBridge`, which emits the documented XYZW quaternion words
and then calls the v2 owned SetRotation arithmetic. Both paths match the
existing nine motion-rotation words bit-for-bit; all three padding lanes are
positive zero. One-bit, negative-zero, negative-Z, arbitrary finite, and
nonfinite owner mutations refuse with zero derived words.

This is a bounded lookup/source-to-arithmetic join, not a general Ni
conversion or native `hkpMotion` claim. Nested composition, scene membership,
collision/provider/compile-plan/CLI/CGID behavior, and production integration
remain **Unknown/refused**. No runtime or capture command was run.

## 2026-08-26 - Numeric bridge v2 and authenticated source-to-bridge comparison

**Confirmed by offline build, CTest, and one read-only retained-evidence run:**
the project-owned bridge now uses contract v2. Its exact input policy is four
finite binary32 normal-or-signed-zero words with `abs(component) <= 2`; the
next representable value outside either signed boundary refuses. The
machine-checked graph proof derives bounds through `2, 4, 8, 9, 17`, with
output envelope `17` and conservative ceiling `32`; nonzero subnormal
intermediates remain refused.

The compare probe now emits closed per-status refusal tokens, the controller
pins the exact reviewed probe binary internally, and it uses `pass_fds` without
flipping the parent descriptor inheritable bit. The retained schema-22
comparison is `468/468`, zero refusals, zero mismatches, digest
`6d973808c8f698f48e1b284367dbf3032d9438348633ae2b74ece22a9b938053`.

The focused security regression also constructs a temporary executable that
emits a valid matched protocol. Its output parses successfully in isolation,
but the controller refuses its caller-supplied digest and never executes it;
the reviewed binary pin remains the sole authorization.

The earlier same-day `432/468` diagnosis is corrected: its three refusals
were `inputComponentOutOfSupportedDomain` under the superseded `abs<=1`
policy, not intermediate-subnormal results. This remains numeric
source-to-bridge evidence only; native object ownership, general engine
semantics, collision behavior, and production integration remain
**Unknown/refused**.

## 2026-08-26 - Superseded v1 authenticated schema-22 source-to-bridge comparison (offline/static)

**Confirmed by the bounded controller and C++ probe:** the development-only
comparison seam authenticates the existing schema-22 exact-four admission,
retains exactly 39 source/output records in memory, and executes the held
hash-pinned probe through a descriptor. Its protocol rejects malformed,
truncated, oversize, extra-record, wrong-index, and invalid-word streams; its
public result contains only aggregate counts and source/proof digests.

The historical v1 comparison result was `compare-only-refused`: `432/468`
output lanes matched, `3` records were refused, and `0` records mismatched.
The three refusals were one final-sample record in each pine04 run,
classified as `inputComponentOutOfSupportedDomain` under the superseded
`abs<=1` policy. The v2 policy now admits those records without weakening the
nonzero-subnormal rule.

**Unknown/refused:** whether these captured native samples should be admitted
under a widened numeric policy, and whether a widened policy would preserve
the approved exact bit contract, require a separately reviewed numeric-domain
decision. No runtime, capture, or production path was used.

## 2026-08-26 - Tracked C++/Python bridge parity (offline/static)

**Confirmed by named CTest:** the tracked C++ probe and Python harness produce
and compare exactly 500 public vectors from fixed seed `0x13579bdf`. Ten
deliberate records cover zero/signed-zero, ±1, ±2, least-normal,
nonzero-subnormal intermediate, input-subnormal, and nonfinite refusal
boundaries; 490 further records use the documented deterministic LCG. The
authenticated Python numeric seam and C++ bridge agree on 133 accepted and
367 refused records.

The stable aggregate values are corpus SHA-256
`996ee2b6c6e95da6c3a2e45eacca461fc3ccf42a5fbe54daabceefc0d0c6b893`, status
SHA-256
`71efac75de466df285bbdffed9f4f8341d932eac861283ffb07b081b65cb2be8`, and
accepted-output SHA-256
`92b3c98d7956e9a3647bb73245e4242e1914857f165a969c2d86e420e5b4316b`.
The parser/comparator refuses malformed, truncated, oversize, extra-record,
invalid-word, and unknown-status streams without printing the corpus.

This is cross-language parity evidence, not an independent oracle claim; the
independent Fraction fixtures remain in the focused C++ tests. No runtime,
capture, private input, or production integration was used.

## 2026-08-26 - Superseded v1 owned-buffer C++ numeric bridge (offline/static)

**Confirmed by the C++ build and CTest:** `ogc::EvaluateSetRotationNumericBridge`
copies exactly four binary32 words into an owned fixed object and evaluates
into a separate fixed twelve-word object returned by value. The public API
has no caller-supplied output pointer, so the input/output lifetime and
non-alias boundary is established by construction. The result contains
output words only for `numericReady` and otherwise retains a bounded status.

The implementation uses fixed 256-bit integer limbs and explicit binary32
nearest-even rounding after every add/subtract/multiply. It preserves the
authenticated graph's six shuffle immediates, `MOVHLPS` direction, scalar
upper-lane preservation, sign-XOR constants, and three output store order.
Inputs and every arithmetic/output word must be finite normal or signed zero;
nonzero subnormal, nonfinite, component-bound, overflow, and envelope
violations refuse. The public C++ vectors were independently generated from
the Fraction oracle and include deterministic normal-finite cases and exact
signed-zero/refusal boundaries.

**Unknown/refused:** this bridge proves only project-owned numeric storage and
numeric parity. It does not establish quaternion source provenance, native
pointer/object ownership, `hkpMotion`, SetRotation side effects, collision,
provider, compile-plan, CLI, CGID, or production equivalence. No runtime or
capture command was run.

## 2026-08-26 - Superseded v1 numeric safe-domain reference and loader hardening (offline/static)

**Confirmed by focused and full offline tests:** the independent Fraction
oracle now handles the largest-subnormal/least-normal boundary correctly. A
value immediately below the exact midpoint refuses as a nonzero subnormal;
the exact midpoint (ties-to-even) and a value immediately above it round to
the least normal for both signs. Underflow to signed zero remains accepted.
The evaluator's signed-zero output words are compared bit-for-bit with the
independent graph oracle for representative sign combinations.

The same suite now attacks the generic authenticated artifact reader with
temporary admission-source symlink, writable-mode, oversize, and genuine
post-open entry-replacement fixtures. All fail closed; canonical files are
untouched. The graph-level proof and public numeric tool/spec/certificate are
unchanged. No runtime or capture command ran.

## 2026-08-26 - Superseded v1 general numeric SetRotation safe-domain certificate (offline/static)

**Confirmed by reproducible offline proof and tests:** the authenticated
normalized helper graph has a finite magnitude envelope of `5` for four finite
binary32 input words with `abs(component) <= 1`. Shuffles and sign-XOR preserve
magnitude; the explicit add/product/subtract nodes derive bounds
`1 -> 2 -> 3 -> 5`, and every result remains below the conservative `2^3`
ceiling. The certificate authenticates the tracked static IR and named
positive-zero/one/sign-mask constant semantics through held no-follow files.

The diagnostic numeric seam applies nearest-even binary32 rounding after every
arithmetic instruction and rejects nonfinite or nonzero-subnormal input,
intermediate, and output. Thus the operational domain is the component box
**plus successful finite-normal-or-zero execution**; the box alone does not
promise that every input executes successfully. A structurally independent
Fraction midpoint oracle covers signed zero, ties, boundaries, cancellation,
deterministic normal inputs, and stable refusal.

**Unknown/refused:** this certificate proves numeric behavior only. It does not
prove native pointer ownership, external `hkpMotion` semantics, complete
SetRotation side effects, collision/provider/compile-plan/CLI/CGID behavior,
or production reachability. The existing schema-22 exact-corpus evaluator is
unchanged and remains exact-corpus-only. No runtime or capture command ran.

## 2026-08-26 - Schema-22 corpus-bounded semantic admission (offline/static)

**Confirmed by a read-only authenticated run of the admission tool:** the
accepted exact-four schema-22 evidence set passes all declared gates: static
helper/operation inventory, authenticated historical adapter and CommonLib
layout, exact named constant/MXCSR classifications, unique candidate
comparison, and the observed fixed range group for all three pine04 records.
The result is `semantic-admission-corpus-bounded` with
`evaluator_admissible=true`, `468/468` model lanes, exact schema-22 range
digest `6d06357058aa08f00a984805ce7d5095b048847df0adfe9d015aeeaac4dbcad8`,
and proof digest
`ea7eb5d213f15a37dac6339a1980c0de722d86f27fa02bd6787db5b7017eddf7`.

The evaluator is an authenticated diagnostic seam only: it re-runs admission
from held roots and the retained authenticated adapter log, then accepts one
of the exact thirteen captured input tuples. It refuses a caller-created
success dict, a missing adapter, an out-of-corpus tuple, and a one-bit input
mutation. No native hook, production import, collision/provider/compile-plan,
CLI, or CGID behavior changed.

**Unknown/refused:** this does not establish arbitrary-input safety, general
`hkpMotion` ownership, complete SetRotation or engine semantics, or production
collision/CGID equivalence. Those remain separate proof gates.

## 2026-08-26 - Schema-22 exact-three pine04 plus pine05 control accepted

**Confirmed by the exact-four held validator:** three distinct pine04
experiment roots and one distinct pine05 control pass the closed schema-22
evidence-set contract. The result is schema 1,
`collision-loader-set-rotation-evidence-set`, with `capture_schema=22`,
`pine04_runs=3`, `agreement=true`, and `absence_verified=true`. All three
pine04 records carry the fixed caller-local range evidence (13 samples,
16/48-byte ranges, 13/13 accepted checks, zero rejection counts), constants
and MXCSR presence, and ABI-observer absence; pine05 passes complete absence.

The normalized-summary digest is
`4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154`; the
source-identity digest is
`67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f`.
Per-role log and manifest digests are in the build report. Held roots are
distinct and canonical; every setup/outcome is `0/0/0`, cleanup/retention are
zero, and no cleanup failure, registry remnant, owned survivor, or `ogc-*`
unit remains.

The first collection attempt launched the control before A3 due to an
operator sequencing error; the control was not repeated. A3 was subsequently
collected once in its fresh leaf, after which the exact-four validator passed.
This does not alter the evidence interpretation.

**Unknown/refused:** this accepted set proves only the bounded repeatable
normalized schema-22 experiment/control claim. Native ownership, complete
SetRotation/engine semantics, evaluator admission, and production
collision/CGID equivalence remain separate gates.

## 2026-08-26 - First schema-22 Phase-B pine04 experiment run (one-run evidence)

**Confirmed by one authorized run and independent held-descriptor validation:**
the experiment-only pine04 command exited 0 and produced a schema-22 ready
record for the exact controlled fixture. The caller-local range contract is
present with kind `verified-caller-source-destination-range-nonalias`, 13
samples, source/destination sizes 16/48, 13 pre-call and 13 post-call
accepted checks, and zero overlap, overflow, or refusal counts. Constants and
MXCSR evidence are present; all ABI-observer fields are absent. Restoration
invariants and the existing ready-capture checks pass.

The bounded record semantic digest is
`30b25c565b0f05e13c04ecde2245f2d73805c7b62c7b50d7d9744bdc04fde188`; the
held log SHA-256 is
`94690a78ec666897e318bab36d5c6e943411a33137a8d944998a3d22da901b15`, and
the closed six-entry manifest SHA-256 is
`e957815753dc01a3ddca2faa56da53fa7b2aaea0d893206a94358c536daf3b4d`.
Canonical setup/outcome digests are
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
`a8f183e08a8efa5e328f5dbf8cf5e02693fe57152183973a335b0f6449200e8e`.
Cleanup and retention are zero; no cleanup-failure artifact, registry
transport remnant, owned Skyrim/oracle process, or `ogc-*` unit remains.

**Unknown/pending:** this is one-run supporting evidence only. Exact-three
pine04 normalized agreement and the pine05 absence control have not been
collected for schema 22. No semantic promotion or production integration is
claimed.

## 2026-08-26 - Schema-22 Windows plugin rebuild and identity pin closure (offline)

**Confirmed by the pinned builder and read-only artifact inspection:** the
existing `localhost/grass-oracle-builder:latest` image ID is
`f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5` with
digest `sha256:55e7e2d5a87947428d369ef1608962ac7736b13e3d9af767ffcb3b19cdc8120a`.
The Windows target containing `src/CollisionProbe.cpp` built with
`VCPKG_MAX_CONCURRENCY=4`, `CMAKE_BUILD_PARALLEL_LEVEL=4`, and
`cmake --build ... --parallel 4`; the package target also completed.

The resulting ignored DLL is 1,427,456 bytes,
`f2aed6201be7ea15c12984f96b0e4871c9040efb1138b554e2bda15e27dac47b`; the
package is 489,449 bytes,
`4ace83b5dae872992cfb6eb50e32897477d4357a674361b8ed30536efb64ed2a`, and
the embedded DLL has the same digest. The collision runner and its
descriptor-bound manifest/capture/evidence validators now require the rebuilt
identity, while the prior `65ae...` identity is historical and refused.

No runtime, capture, deployment, Steam/profile, Proton, Wine, or Gamescope
operation occurred. **Unknown:** whether a fresh schema-22 run will produce
the required native range observation; that remains a separately reviewed
gate.

## 2026-08-26 - Schema-22 caller-local source/destination range contract (offline/static)

**Confirmed by implementation and offline tests:** collision evidence is now
schema 22. The experiment-only record contains only a fixed observation kind,
sample count 13, source range size 16, destination range size 48, pre/post
accepted counts, and overlap/overflow/refusal counts. The native experiment
derives half-open ranges from `std::addressof` values converted to `uintptr_t`
with checked end arithmetic and integer interval checks; it never serializes
addresses, deltas, address hashes, classifications, or memory contents.

**Confirmed:** C++/Python validation, semantic/diagnostic digests,
serialization, exact-three comparison, and pine05 absence validation require
the same schema-22 group. Missing, stale schema-21, wrong kind/sizes/counts,
overlap, overflow, and refusal evidence fail closed. The standalone C++
contract test and focused Python tests pass; a full CMake configure is blocked
only because CommonLibSSE is absent in this environment.

**Unknown/pending:** no schema-22 runtime result exists. The smallest next
step is one reviewed experiment-only pine04 run using the schema-22 binary,
followed by fresh exact-three pine04 and pine05 absence validation. Evaluator,
production collision/provider, compile-plan, CLI, and CGID paths remain
disconnected.

## 2026-08-26 - Independent exact binary32 reference correction (offline/static)

**Confirmed by focused deterministic tests:** the previous sqrt oracle shared
the production implementation's scale/isqrt/neighbor-distance structure. It
has been replaced with an exact rational reference that independently
brackets the significand. Square-root rounding uses the squared midpoint
predicate `4*S` versus `D*(2*q+1)^2`; division rounding uses direct comparison
against adjacent representable binary32 values and their midpoint. Neither
reference calls production rounding helpers or host floating-point operations.

Midpoint parity, carry into the next exponent, signed zero, minimum/maximum
normal values, refusal states, and the fixed-seed random normal-finite corpus
all pass. This confirms the production diagnostic sqrt/division behavior
against an algorithmically independent test oracle, not a new semantic or
native claim. The four-root admission remains `468/468`, evaluator false, and
source/workspace non-alias Unknown.

## 2026-08-26 - Adapter provenance and numeric reference hardening (offline/static)

**Confirmed by read-only analysis and focused tests:** the retained adapter
boundary now authenticates the historical full-log SHA
`cf772b3f140ce0ae7b45f0593ea5895c162b5972c8b96a239913599ac9101cea` and its
descriptor-bound six-entry manifest SHA
`772b4db1ccbf7248a9ddf746cc7915af60dd5db8fbb233811ecc9a955a25fd01`.
Every traversed private directory and file is owner-safe and revalidated.
The decoder receives a sealed memfd via an inherited descriptor and its output
is streamed under a fixed size cap and timeout, so no mutable named temporary
is reopened.

The CommonLib join is now derived from exact no-follow authenticated header
files, not a hard-coded checkout label. The current pins are hkpMotion.h
`af0e21f226d789e74972a957b513687203aad5350d065aeb86a985040c8c4132`,
hkMotionState.h `1745535fe76e240eea12ae7c42e43d367dae16718c2ad8a794ce307228934fe6`,
hkTransform.h `17b28407bdbdf9b9efef6816619f2d5563892d311a264829332370a96c7b99eb`,
hkRotation.h `a4c689d6a6d795af4a36f5939c5a8b4e8c082fcb982e77971b5815fba2e0b4ce`,
and hkMatrix3.h `8b0c5e242622a7d84ffde4aa515440e144aca7291d53a546c2bfdcca6b915096`.
This establishes only the bounded source/layout join; native object ownership
and source/workspace pointer non-alias remain **Unknown**.

The exact integer-significand binary32 reference tests now independently
exercise square-root and division midpoint/adjacent rounding, signed zero,
normal limits, refusal states, and a deterministic finite corpus. The invariant
is integer rational round-to-nearest-even per operation, with no host float64
or FMA assumption. MXCSR classification explicitly treats bit 7 as an
exception mask and reserves only bits outside the 16-bit register. The
evaluator remains refused at `source-destination-nonalias-unproven`; no
runtime or capture mutation occurred.

## 2026-08-26 - Adapter attribution and normalize-first competitor (offline/static)

**Confirmed by read-only bounded analysis:**
`tools/analyze_set_rotation_adapter.py` securely reads the retained historical
window, accepts only the two fixed labeled 256-byte records, authenticates
the exact 15-byte and 18-byte adapter ranges and INT3 boundaries, and decodes
their normalized instruction semantics through the pinned decoder. The entry
adapter forwards the caller quaternion address and derives the implementation
workspace from `hkpMotion*+0x20`; the target adapter forwards the quaternion and
tail-jumps to the pinned implementation. The project source binds the same
motion-state transform rotation columns for capture. The result is a
controlled source/layout attribution, not a general native Havok claim.

**Confirmed within the approved private evidence boundary:** the new exact
binary32 normalize-first model uses integer significands, explicit
round-to-nearest-even norm-square accumulation, correctly rounded square-root
and reciprocal, and per-operation finite/subnormal/overflow refusal. It
misses `[80,80,80]` lanes; its transposed variant misses `[91,91,91]`. Every
other named candidate has a stable nonzero mismatch, so the bounded candidate
inventory is complete and unique for this corpus.

**Unknown/blocking:** static source roles do not prove native pointer
inequality between the caller-local quaternion and motion workspace, nor
general external object ownership or complete SetRotation semantics. The
admission result with the adapter proof therefore remains evaluator-refused
with `source-destination-nonalias-unproven`. No runtime, capture mutation,
hook, or production/provider/collision/CGID integration occurred.

## 2026-08-26 - Caller provenance and competing-candidate gate (offline/static)

**Confirmed:** the admission tool now symbolically checks the relevant
caller/helper register and memory edges from the authenticated normalized
windows. Caller-supplied `RDX` is forwarded/read at the helper call, `RCX=R8`
is the caller-local destination, `RDI=R8` is the later workspace alias, helper
stores are exactly the three reviewed column offsets, and post-call caller
stores do not overlap them. This closes only a path-local provenance
statement. Adapter origin, source/destination non-alias, and the relationship
between the local workspace and the native capture's external motion object
remain **Unknown**.

**Confirmed within the private set:** named alternate layout, lane, constant
slot, arithmetic, MOVHLPS, SHUFPS, and sign-mask candidates each produce a
stable nonzero mismatch on all three records. The normalize-first candidate is
not evaluated because no safe exact binary32 normalization model has been
authenticated. The uniqueness gate therefore remains **not admitted** rather
than converting unsupported semantics into a negative result.

The bounded result continues to report `468/468` for the canonical diagnostic
graph, `evaluator_admissible=false`, and no production/provider/collision/
compile-plan/CLI/CGID linkage. No runtime or capture command was run.

## 2026-08-26 - Bounded semantic-admission candidate (offline/static)

**Confirmed by read-only offline execution:**
`tools/admit_set_rotation_semantics.py` authenticates the pinned evidence-set,
summarizer, setup/outcome writers, static IR, and static specification sources
before holding the four role roots. It reuses the already authenticated
artifacts and performs semantic work in memory. The bounded result retains no
private path, raw constant, input quaternion, output matrix, or raw MXCSR.

The authenticated private constant vectors classify consistently as two
sign-mask lane vectors and one scalar-one vector, with exact positive-zero
bits in every nominal-zero lane; negative-zero alternatives are refused so
XORPS cannot silently change the candidate. Their aggregate public
classification digest is
`421eef8a1a87931240d9e76cc8fc304c79dd89a3834d927d88d9b192f8bcd1bf`.
MXCSR is stable at the named nearest/FTZ-off/DAZ-off mode; sticky status/mask
classification is ambient evidence, not a universal engine precondition. Its
aggregate digest is
`d8c09684f882d1f2cdd1cdffae699d9a55abdd2facc09990f2057aea93c00f6`.

The clean-room interpreter uses integer significands and explicit
round-to-nearest-even binary32 arithmetic, models every pinned helper
operation and store. A structured trace binds SHUFPS immediates
`41,fe,a5,1a,b1,8d`, MOVHLPS source-high-to-destination-low, scalar-lane
preservation, and output-store order. Its trace digest is
`7582800ea776304628e6f5b07863540fb6286e6ea894afd3860eddb234cfe49b`; it
agrees with all `468/468` private matrix lanes. This
does not authenticate external caller ownership or prove the candidate is
unique. The tool therefore refuses evaluator admission with
`caller-ownership-and-competing-candidate-gates-unproven`; no production or
native behavior changed and no runtime command was run.

## 2026-08-26 - Normalized SetRotation helper IR and evaluator refusal (offline/static)

**Confirmed by deterministic verifier:** the tracked normalized specification
binds the approved schema-21 normalized-summary digest
`4153dd9f93b77dab7ebcd22acc52ce9a9d9e469ac2c60a4549a55a3d776fbee8`, source
identity digest
`be6b7abfc487047b660cebc21ed46abec2026cc3bf5099057bca15e14a1b9e9e`, helper
range `[0xA89B70,0xA89C07)`, helper 151-byte hash
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`, caller
139-byte hash
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54`, the
three operand RVAs `0x193B300`, `0x193AF40`, `0x193B310`, direct call
`0xBE65FE`, and post-call boundary `0xBE6603`. It checks the complete
normalized helper/caller order, source shuffles, packed/scalar operations,
constant-read order, three result-column stores, register save/restore, and
the single direct helper call. A bounded decoder-continuation marker accounts
for the reviewed 37-entry caller inventory without retaining raw bytes.

**Confirmed by tests:** digest, RVA, count, order, unsupported-instruction,
constant-association, candidate-status, namespace, oversize, and deterministic
rerun mutations refuse. The verifier authenticates the canonical decoder
source at SHA-256
`a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25` and the
corpus validator at SHA-256
`dbbcff72cb2c37892a564d0b0de258a94c436fda569fe88ba3fef43b6fe76339` through
held no-follow descriptors. The clean-room evaluator seam validates only four
binary32 words, permits signed zero, rejects non-finite and nonzero-subnormal
inputs, and then refuses with `helper-semantics-unproven`.

**Confirmed within the private evidence boundary:** schema-21 authenticated
the three ordered same-image constant operands. Their words/digests are not
retained in the tracked IR. **Unknown:** their mathematical/operation
semantic association, external entry ownership/aliases, MXCSR
rounding/FTZ/DAZ/exception state, and the smallest safe intermediate domain.
Therefore no quaternion-to-matrix
arithmetic is promoted, and no collision, provider, compile-plan, CLI, or
CGID integration is present. No runtime command or new capture was used.

## 2026-08-26 - Approved exact schema-21 experiment/control set

**Confirmed by independent review and a read-only validator run:** the four
role-labeled ignored roots contain three distinct pine04 experiment captures
and one distinct pine05 control. All setup records are canonical successes;
all terminal outcomes are `0/0/0`; held roots/artifacts, closed manifests,
audited plugin/Address Library identity labels, and cleanup/transport/unit
absence checks pass. Pine04 passes held capture validation with flags `0/1`,
pine05 passes with `0/0`, and ABI-observer evidence is absent everywhere.

The bounded result is schema 1, event
`collision-loader-set-rotation-evidence-set`, `agreement=true`,
`absence_verified=true`, with `pine04_runs=3`, normalized-summary digest
`4153dd9f93b77dab7ebcd22acc52ce9a9d9e469ac2c60a4549a55a3d776fbee8`, and
source-identity digest
`be6b7abfc487047b660cebc21ed46abec2026cc3bf5099057bca15e14a1b9e9e`.
Per-role log/manifest digests are recorded in the reproducible build report;
the common audited identity pins are GrassOracle
`65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e` and
Address Library
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`. No raw
constants or private paths are published here.

**Confirmed only within this boundary:** the set establishes repeatable
normalized schema-21 SetRotation experiment evidence for the controlled pine04
fixture and pine05 absence. **Unknown:** external `hkpMotion`, rigid-body,
collision, CGID, engine ownership, complete SetRotation semantics, and general
semantic equivalence. The next milestone is the normalized static-helper IR
and disconnected clean-room bit-level internal evaluator.

## 2026-08-26 - Experiment-only ABI absence and inherited-environment scrub (offline/static)

**Confirmed by offline tests:** the held-capture validator checks the complete
normalized ABI-observer field set, not only its presence bit. Any non-empty
observation kind, count, site RVA, RIP/MXCSR/GPR/XMM array, or presence marker
refuses before successful terminal validation.

**Confirmed by offline tests:** the collision launch environment removes
`GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER` with `env -u` while retaining
only the experiment enable. An inherited caller value therefore cannot turn
the rejected observer hook back on; the static shell harness verifies this
behavior. No native command ran.

This was the pre-evidence static checkpoint; the approved exact-three/control
set is recorded in the newer entry above.

## 2026-08-26 - Publish-then-validate held capture ordering (offline/static)

**Confirmed by offline tests:** after cleanup and capture completeness, the
runner now reattests the audited plugin/Address Library hashes, publishes the
three real artifacts and six-entry manifest through held descriptors, and only
then validates schema-21 semantics. The validator reads the manifest-published
`GrassOracle.log` through the held capture FD with no-follow regular-file,
owner, size, readback, and entry/root identity checks; it does not reopen the
mutable capture pathname or runtime log.

**Confirmed by offline tests:** the validator authenticates the existing
summarizer source by bounded no-follow read, identity, SHA-256, close-before-
compile, and in-memory execution. It preserves exact ready capsule, pine04
SetRotation target/helper, experiment/constants/MXCSR, and motion-window
contracts. Missing, malformed, same-entry replacement, and semantic mismatch
cases refuse before success telemetry.

**Confirmed by offline tests:** the publisher receives actual source/staged
plugin and Address Library hashes and rejects a non-audited plugin before any
capture artifact is created. Fixed manifest labels therefore cannot stand in
for an unreviewed equal source/overlay pair.

This was a pre-evidence static checkpoint. The later approved set is recorded
above; the broader native and arithmetic claims remain Unknown.

## 2026-08-26 - Held-descriptor capture publication (offline/static)

**Confirmed by offline tests:** the final collision publication transaction is
now performed by an authenticated bounded helper over the already-held runtime
and capture directory descriptors. Source files are opened through no-follow
directory chains, read with owner/regular-file/size/identity/readback checks,
and copied to exclusive `0600` capture entries. The helper fsyncs each file and
directory, verifies the closed six-entry manifest by rereading the held bytes,
and checks the manifest entry and capture-root identity after close.

**Confirmed by offline tests:** pre-existing regular files or symlinks,
capture-root pathname replacement, independent-FD source truncation/growth,
post-open manifest substitution, and oversize source bytes fail closed without
modifying outside sentinels. The three identity-only source/overlay labels are
fixed audited values; optional loaded-window/process diagnostic files are not
included in this manifest. Publication failure is staged before successful
native-outcome publication.

This was a static transaction checkpoint before the approved set; F-210
records the later bounded evidence result. No native or arithmetic claim
follows from the transaction tests.

## 2026-08-26 - Experiment-only schema-21 evidence-set validator (offline/static)

**Confirmed by offline tests:** the collision runner rejects the ABI-observer
option before capture-directory, setup, or runtime creation with the bounded
`unwind_metadata_unproven` admission reason. The only shell route remaining
for this milestone is `--capture-motion-set-rotation-experiment`; the rejected
observer implementation and fail-closed C++ tests were not weakened.

**Confirmed by offline tests:**
`tools/validate_collision_evidence_set.py` requires exactly three pine04 and
one pine05 directory with four distinct held `(device,inode)` identities. Each
root and artifact is opened no-follow and revalidated by descriptor identity;
setup and native-outcome records must be canonical full-run successes. The
manifest grammar is closed to the three real files (`GrassOracle.log`, the two
INI files) and the runner's three identity-only labels; traversal, duplicate,
unknown, symlink, type, owner, mutation, and hash mismatch states fail closed.
The runner now emits the three real manifest entries relative to the held
capture root, so its production manifest is admissible under that grammar.
The validator also pins the reviewed GrassOracle build and Address Library
identities and emits only their aggregate digest in the deterministic result.
The runner removes the historical ABI-observer environment handoff after its
early refusal, leaving no executable ABI route in this shell boundary.

**Confirmed by offline tests:** authenticated validator source bytes are
bounded, hash-pinned, closed before in-memory compilation, and used to parse
schema 21. Three pine04 records must agree through the existing exact-three
SetRotation comparator, carry experiment/constants/MXCSR evidence, and have
zero/absent ABI fields. The pine05 record must pass the absence contract,
including zero/absent ABI fields. The deterministic result exposes only role
identities and digests.

This was a pre-evidence static checkpoint. The later approved set is recorded
above; arithmetic and native ABI promotion remain unclaimed.

## 2026-08-25 - Native terminal outcome boundary and preflight-05 refusal diagnosis (static)

**Confirmed:** source inspection maps retained preflight-05's bounded native
`unreadable` result to the existing `RuntimeObserverInstallGate` refusal
`unwind_metadata_unproven` in `src/RestorableContextHook.cpp:445-466`, called
by `src/CollisionProbe.cpp:3212-3222` before ABI observer site/range
instrumentation. `tests/RestorableContextHookTests.cpp:300` proves that this
gate performs no mutation.
The observed record therefore does not establish a bad address, asset, or
plugin hash; no host/plugin contract was changed and no C++ rebuild was run.

**Confirmed by offline tests:** full-mode terminal paths now have a strict,
owner-only `NativeRunOutcome.json` publication through the held capture FD.
Its closed vocabulary distinguishes launch/admission/native-log/publication,
cleanup, retention, and terminal states while preserving bounded numeric body,
cleanup, and retention statuses. Exclusive creation, fsync/readback, entry
identity, and directory identity are checked. Setup-only remains outside this
artifact boundary.

**Confirmed:** lifecycle cleanup uses the held cgroup descriptor when scoped;
`observer-prefix-process-scan.py` does not enumerate global `/proc` in that
mode. The permission-denied `/proc` observation associated with preflight-05
was a separate manual unscoped scan and is not runner-authoritative evidence.
The retained preflight-05 numeric outer status and authoritative cleanup/
retention result remain **Unknown**.

## 2026-08-26 - Full-mode pine04 preflight-05 native gate refusal

**Confirmed:** exactly one approved fresh full-mode command reached a valid
setup artifact: schema 1 `staging-preconditions/success`, child status 0,
reason `setup-complete`, 150 bytes, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
Descriptor-relative staging produced plugin and Address Library files whose
bytes matched their reviewed source identities. The private native log was
accepted by the existing record reader as schema 21 for the exact pine04
fixture, but its bounded status was `unreadable`; normalized validation did
not accept the ABI-observer/reset contract. No public native summary or
capture artifact exists.

**Confirmed:** post-run checks found no exact-prefix command-line survivor,
`CleanupFailure.json`, `ogc-registry` transport object, CGID output, or
systemd `ogc-*` unit. **Unknown:** the terminal session did not return the
numeric outer exit or an authoritative cleanup artifact, so cleanup-before-
retention and the exact outer status are not promoted.

**Unknown:** constants/RVAs/ordered words, MXCSR boundary arrays, ABI helper
acceptance, loaded-runtime provenance, and native capture validity remain
unestablished. No retry or other mode was run.

## 2026-08-25 - Descriptor-relative full staging and large-reference profile loader (static)

**Confirmed by offline tests:** root/Data source links, prohibited-entry
checks, fresh Data/Grass creation, plugin and Address Library copies, prefix
Documents/INI/log directory creation, configuration copies, and log reset now
share one held-descriptor transaction. Directory chains use
`O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC`; exclusive writes require bounded source
hashes, fsync, readback, and inode checks. No recursive cleanup or pathname
mutation remains in the active staging function. Existing typed substage
statuses remain fail-closed.

**Confirmed by static/behavioral tests:** large-reference profile-attestor
override paths must be canonical non-symlinks whose bytes match the pinned
`d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd` digest.
Both verify-only and tagged prefix initialization use the bounded authenticated
in-memory loader and exact positive diagnostic marker contract; the large-ref
registry helper now uses that same loader instead of passing the attestor
pathname to Python subprocesses. No Proton,
Wine, Gamescope, Skyrim, or native runtime command ran.

**Unknown:** the retained preflight-04 generic refusal is not retroactively
assigned to any staging substage. Setup-05 remains **Unknown**; no retry was
performed.

## 2026-08-25 - Descriptor-relative plugin staging hardening (static)

**Confirmed by offline tests:** GrassOracle.dll and Address Library bytes are
now acquired from canonical regular non-symlink sources through bounded
`O_NOFOLLOW|O_CLOEXEC` descriptors, hashed before destination creation, and
copied through a descriptor-relative runtime-root/game-overlay/Data/SKSE/
Plugins chain. Destination creation is exclusive, owner-safe, and
`O_NOFOLLOW`; write progress, fsync, regular-file mode/size/hash/readback, and
directory-entry inode checks are required. Directory dev/inode/mode snapshots
are checked before, during, and after the copy.

**Confirmed by offline tests:** existing destination files and symlinks are
refused without modifying outside sentinels; plugins-directory substitution,
source symlink/hash/mutation, and post-copy identity mismatch fail closed with
bounded plugin-copy or staged-identity categories. The staging child retains
only the held runtime-root descriptor and rejects any other registered
sensitive descriptor still visible to the copier. Parent post-stage variables
and exact hash re-attestation remain unchanged.

**Inference:** the retained preflight-04 generic staging status cannot be
retroactively attributed to pathname-copy failure or any new typed substage.
No live retry was performed, and setup-05 remains **Unknown**.

## 2026-08-25 - Typed staging substage protocol and parent-scope repair (static)

**Confirmed by offline tests:** the staging helper now returns only bounded
numeric substage statuses. The parent maps them to fixed categories for root
and Data link enumeration/link failure, plugin and Address Library copy
failure, staged identity/hash mismatch, sanitization, config/directory
creation, and log reset. The schema-1 writer accepts those reasons only at
`staging-preconditions` with `status=failed` and `child_status=null`; the
legacy generic nonzero combination remains valid, while success combinations
are unchanged. Unknown mapper values do not produce a typed success.

**Confirmed by offline tests:** canonical overlay plugin and Address Library
destination variables are defined in the runner parent after overlay
canonicalization. A successful staging reproduction consumes both variables
under `set -u` and verifies exact source hashes. The staging child closes
sensitive descriptors and suppresses its stdout/stderr, so injected private
sentinels do not reach the parent, artifact, or public output. Partial staging
failure returns before the runner's Gamescope branch.

**Inference:** the prior full-mode preflight's generic status 1 may have come
from any operation that was previously collapsed into one category. The
read-only reproduction with the exact source files passed staging and parent
post-stage hash consumption, so the retained preflight-04 artifact remains
**Unknown** at the substage level and is not retroactively reclassified.

**Confirmed validation:** focused collision setup tests pass with the typed
staging fault matrix; no Proton/Wine/Gamescope/Skyrim/native runtime command
ran. Setup-05 remains **Unknown**.

## 2026-08-26 - Full-mode pine04 preflight-04 refusal before native capture

**Confirmed:** exactly one approved command was executed:
`scripts/run-oracle-collision-isolated.sh meshes/landscape/trees/treepineforest04.nif captures/private/20260826-collision-pine04-schema21-preflight-04 --capture-motion-set-rotation-abi-observer`.
It exited 1. The bounded artifact at
`captures/private/20260826-collision-pine04-schema21-preflight-04/PrelaunchSetup.json`
is schema 1, 163 bytes, mode 0600, and SHA-256
`bc61815c9f77d323cadbcd36f3781d118efea67f0146e7bdc88ae4b818cc1502`. Its
exact typed state is `stage=staging-preconditions`, `status=failed`,
`child_status=1`, `reason=staging-preconditions-failed`; current writer
validation passes.

**Confirmed:** no native launch was reached. The capture has only the typed
artifact and a private Proton diagnostic log; no `GrassOracle.log`, schema-21
summary/public record, `SHA256SUMS`, Gamescope log, Skyrim INI, process
ownership, or loaded-window artifact exists. The fresh runtime root
`collision-loader-20260826T025908Z-95178` is preserved; its dedicated-prefix
survivor scan is zero and no `CleanupFailure.json` exists. Game-overlay source
links were created before refusal, but the GrassOracle and Address Library
destination files are absent. The private Proton log was not read or
published.

Read-only source hashes were GrassOracle.dll
`65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e` and
Address Library
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`;
because neither destination file exists, no source-to-overlay identity claim
is made.

Read-only source hashes were GrassOracle.dll
`65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e` and
Address Library
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`;
because neither destination file exists, no source-to-overlay identity claim
is made.

**Unknown:** no private native log existed for the schema-21 validators, so
constants/RVAs/digests/words, MXCSR reset/restore/call boundaries, ABI/helper/
target contracts, and exact pine04 native fixture evidence cannot be accepted.
Retention was not independently promoted as a success claim on this refusal;
the runtime is preserved failure evidence. Setup-06 remains the prior
setup-only success checkpoint. No retry or other mode was run.

## 2026-08-26 - Fresh setup-06 prelaunch setup-only result

**Confirmed:** exactly one approved command was executed:
`scripts/run-oracle-collision-isolated.sh meshes/landscape/trees/treepineforest04.nif captures/private/20260825-collision-prelaunch-setup-06 --prelaunch-setup-only`.
The bounded artifact at
`captures/private/20260825-collision-prelaunch-setup-06/PrelaunchSetup.json`
is schema 1, 151 bytes, mode 0600, and SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`. Its
exact typed state is `stage=registry-readback`, `status=success`,
`child_status=0`, `reason=setup-only-complete`, and it round-trips through the
current writer validator.

**Confirmed:** cleanup preceded retention. The fresh runtime root
`collision-loader-20260826T025146Z-82562` is mode 0700 and retained; no
dedicated-prefix process survivor was found after completion, no
`CleanupFailure.json` exists, and no `ogc-registry`, command script, or query
output remains. The fresh overlay is empty. The capture has only the typed
setup artifact and a private Proton diagnostic log; the log was not read or
retained in tracked/public evidence.

**Confirmed absence:** no plugin, Address Library, overlay `Data`, Gamescope,
Skyrim/native capture or log/schema artifact, `GrassOracle.log`, process
ownership/loaded-window artifact, `SHA256SUMS`, pine05, comparator, candidate,
or full-mode launch occurred. The positive profile marker itself is not
retained; the setup-success state is evidence under the mandatory marker
contract, not a raw protocol capture.

**Unknown/residual:** the tool session did not expose a separate final shell
exit field after completion; the successful typed artifact, cleanup state,
and retained-root proof are consistent with the runner's normal success path.
No retry was made. Setup-05 remains **Unknown** and is not reclassified by
this result. Native/runtime evidence remains a separate future gate.

## 2026-08-25 - Mandatory profile proof before child attribution (static)

**Confirmed implementation:** when the parent configures the diagnostic pipe,
the profile attestor must successfully write and close its fixed allowlisted
marker before verify-only or Proton exec can succeed. Verify-only requires
exactly one `profile-status=attested`; executable wrapper paths require exactly
one `profile-status=profile-attested`. Diagnostic FD inheritable/write/close
failures return failure and do not launch Proton. Legacy callers without a
configured descriptor retain the optional no-protocol behavior.

**Confirmed implementation:** the shell profile boundary and registry
transport parser reject empty, duplicate, malformed, oversized, unknown, and
mode-mismatched payloads as `profile-status-unavailable`. They preserve a
Proton child status only after the positive marker, and the transport does not
read or validate private registry output without that proof. Concrete fixed
profile refusal categories remain separately observable.

**Confirmed static validation:** adversarial tests cover correctly hashed
profile sources returning 0/17/125 without a marker, duplicate/mismatched and
oversized payloads, diagnostic FD inheritable/write/close failures, and the
no-exec/no-validator paths. No Proton/Wine/Gamescope/Skyrim/native runtime
command ran. Setup-05 remains **Unknown**; setup-06 requires a fresh lead-
authorized setup-only run after review.

## 2026-08-25 - Typed profile diagnostics and authenticated full launcher (static)

**Confirmed implementation:** the selected-Proton attestor emits at most one
512-byte ASCII status line through a caller-provided descriptor and closes that
descriptor before Proton pathname execution. The vocabulary is fixed to
`source-path-refused`, `source-open-refused`, `source-identity-refused`,
`source-hash-refused`, `selected-profile-refused`, `loader-compile-refused`,
`attested`, and `profile-attested`. The parent rejects malformed, oversized,
or unallowlisted lines. Raw child stdout/stderr remains suppressed at the
profile and registry boundaries; no path, argv, registry, Proton output, or
exception text enters the protocol or setup artifact.

**Confirmed implementation:** a `profile-attested` line followed by a nonzero
Proton status is classified as the command child outcome at prefix-init or
registry-add. A profile-loader category is instead published as a strict
`profile-attestation` refusal with `child_status=null`. The setup writer rejects
`prefix-missing`, registry, staging, and success combinations at that stage.

**Confirmed implementation:** full-mode `launch-headless-fixture.sh` no longer
executes the attestor pathname. It bounds the path, digest, and fixed loader
arguments, reads and hashes the source through `O_NOFOLLOW|O_CLOEXEC`, checks
identity, closes the source descriptor, and compiles the verified bytes in
memory. The runner passes the reviewed source digest. The exact five selected
Proton witness descriptors remain the only intentional profile descriptors
that cross Proton exec.

**Static validation:** focused profile/setup tests cover every protocol
category, malformed profile-stage combinations, source hash refusal, launcher
loader shape, no-path/no-sentinel diagnostics, and exact launcher argv. No
Proton/Wine/Gamescope/Skyrim/runtime command was run. Setup-05 remains
**Unknown** and is not attributed to this repair.

## 2026-08-25 - Remove redundant pre-capture profile re-exec (static)

**Confirmed implementation:** the collision runner no longer re-execs the
whole Bash runner through a Python profile-source opener before cgroup/capture
bootstrap. It no longer accepts or registers `OGC_COLLISION_PROFILE_SOURCE_HELD`
or `OGC_COLLISION_PROFILE_FD`. After the capture descriptor exists, every
profile verification, prefix initialization, registry add, and query producer
invokes the canonical pinned profile-attestor through the existing
`O_NOFOLLOW|O_CLOEXEC` authenticated-byte loader and closes sensitive FDs at
the child boundary.

**Confirmed telemetry:** a profile-loader refusal now publishes a strict
`profile-attestation` failure with `child-status-unavailable` for ambiguous
loader status before prefix initialization. Static tests cover the typed
artifact and no cross-systemd descriptor dependency.

**Unknown:** setup-05's exact early refusal stage remains Unknown; removing
the redundant pre-capture re-exec addresses a proven unnecessary failure
surface but does not establish that it caused setup-05. No runtime command was
run for this repair.

## 2026-08-25 - Fresh setup-05 prelaunch refusal

**Confirmed:** exactly one approved command, `pine04 --prelaunch-setup-only`,
exited 1. The requested fresh capture directory remained absent and no new
runtime root was observed after the invocation, so there is no current-schema
artifact, SHA-256, validator status, or normalized reason to validate. No raw
query text was retained.

**Unknown:** the exact prelaunch stage and child status were not durably
reported. The command therefore cannot be classified as empty, oversize,
registry value mismatch, cleanup failure, or successful setup. No plugin,
Address Library, overlay, Gamescope, Skyrim, native capture, pine05,
comparator, or candidate work was reached; no project-owned unit remained.
The run was not retried.

## 2026-08-25 - Authenticated-byte source loaders for collision preflight (static)

**Confirmed implementation:** production collision setup no longer acquires
transport or validator source FDs through Bash redirection or executes source
through `/proc/self/fd`. A fixed child-boundary loader accepts only a bounded
canonical source path, opens it with `O_NOFOLLOW|O_CLOEXEC`, checks regular-file
size and pathname/descriptor identity, streams and compares the expected
lowercase SHA-256, rechecks identity, closes the source FD, and then compiles
the verified bytes in memory. The transport loader uses this boundary for the
transport itself; the transport uses the same verified-byte function for the
validator; the profile loader uses `__main__` semantics and closes its source
before the attestor can invoke Proton.

**Confirmed static validation:** 47 focused collision tests pass, including
replacement-before-acquisition, symlink refusal, explicit `O_NOFOLLOW`/
`O_CLOEXEC` observation, validator top-level non-execution on digest failure,
profile-child FD closure, and runner pin equality. Full Python discovery passes
415 tests with one skip. No runtime command was run.

**Unknown/residual:** a same-UID writer can still mutate the fixed `.cmd`
pathname after final descriptor re-attestation and before Wine pathname lookup;
selected Proton's final executable pathname lookup has the same residual. The
loader proves the source bytes authenticated before execution, not immutable
loaded-runtime provenance or exact fixed-command bytes consumed by Wine.

## 2026-08-25 - Held-source authentication for collision preflight (historical checkpoint)

**Historical checkpoint:** this earlier implementation held and re-attested
the canonical profile-attestor source and used held transport/validator input
descriptors. The authenticated-byte-loader entry above supersedes source
execution details while retaining the profile digest, selected five-input
runtime, and child FD-closure gates.

**Confirmed static validation:** runner SHA constants are compared against the
current transport, validator, and profile-attestor files. Behavioral tests
enumerate attestation-child descriptors and prove sensitive sentinel FDs do
not reach those children or the fake Proton descendant. No runtime command was
run.

**Unknown/residual:** a same-UID writer can still mutate the fixed command
pathname between final descriptor re-attestation and Wine's pathname lookup;
pre/post checks do not establish the exact bytes executed. The selected
profile's final pathname-to-exec residual and lack of immutable loaded-runtime
provenance remain unchanged.

## 2026-08-25 - Hardened fixed-command collision transport (static)

**Confirmed implementation:** cleanup now proves the exact registry directory,
fixed command, and output identities before each deletion. Replaced entries
and renamed/replaced directories are never deleted; cleanup fails closed and
makes no claim that raw query output was removed. Transport and validator
source files are bounded canonical inputs loaded through the authenticated
byte loader with SHA-256 checks before top-level execution and a validator
source recheck after validation.

**Confirmed protocol/profile boundary:** the status-only protocol is capped at
512 bytes. Over-cap query output is never read; status 9 is emitted only for
producer status 0 or 141, while producer 17, ambiguous 125, unavailable, and
timeout outcomes remain distinct refusals. Prefix initialization, registry
add, and query production invoke the selected-Proton attestor bound to the
exact five-input profile ID/digest. Its final pathname-to-exec race remains an
explicit residual; no immutable loaded-runtime provenance is claimed. The
collision runner no longer performs a global raw-argv Skyrim preflight.

**Confirmed static validation:** 40 focused collision tests pass, including
wrong hash, same-inode mutation, oversized tool/protocol, cleanup namespace
substitution, status precedence, and profile binding. No runtime command was
run for this repair.

**Unknown:** no new Proton setup-only run has exercised this transport;
successful live readback, cleanup/retention, and the final pathname-to-exec
race remain unestablished.

## 2026-08-25 - Fixed command-file registry transport (static)

**Confirmed implementation:** collision setup now creates one fixed command
file and one fixed output file beneath a fresh `drive_c/ogc-registry` directory
using the held Proton-prefix descriptor. The transport uses `O_NOFOLLOW`,
exclusive owner-only files, bounded output (65,536 bytes), held-file
device/inode/mode/size checks, and final descriptor-relative unlink/fsync/
absence proof. The existing large-reference descriptor-bound registry helper
(`scripts/run-oracle-large-ref-merge-isolated.sh`, `write_registry_and_verify`
around lines 643-900) is the internal pattern; no upstream behavior is inferred.

**Confirmed privacy boundary:** the fixed script invokes only the expected
registry query; producer stdout/stderr and validator output are suppressed.
Only `result`, bounded child status, and bounded validator status cross the
transport boundary. Script/output replacement, missing/symlink output,
producer stderr, ambiguous 125, over-cap/SIGPIPE precedence, timeout, and
sensitive-FD inheritance are covered by fake/local tests. No runtime command
was run for this implementation change.

**Unknown:** no live Proton setup-only result has been obtained with this
transport. The existing setup-04 empty-stream refusal predates the transport
and remains its exact bounded failure evidence; successful registry readback
and retention remain unestablished.

## 2026-08-25 - Fresh setup-04 empty-stream discriminator

**Confirmed:** exactly one approved fresh
`pine04 --prelaunch-setup-only` command reached registry readback and exited
1. The current strict validator accepted the owner-only artifact as
`stage=registry-readback`, `status=failed`, `child_status=null`,
`reason=registry-query-empty` (status 3). Its SHA-256 is
`b684f686467664cac62f43c316f599b184cfe9e1b1a3a1b5f5bb9752bb6a20c5`.

**Confirmed boundary:** no plugin or Address Library staging, overlay `Data`,
Gamescope, Skyrim, native capture, pine05, comparator, or candidate work
occurred. The capture contains only the bounded setup artifact and Proton log;
no query text was published. No `CleanupFailure.json` was present and no exact
project-owned user unit remained. The dedicated ignored runtime root is
retained as failure evidence, not accepted setup-only success or final native
containment proof.

**Unknown:** this single discriminator established an empty stream under the
current status contract; it did not test a current oversize stream or establish
successful registry readback/retention. No retry was made.

## 2026-08-25 - Split empty and oversize registry telemetry

**Confirmed implementation:** new validator status 3 means empty input and
status 9 means over-bound input. The shell maps them to separate
`registry-query-empty` and `registry-query-oversize` reasons. Empty requires
producer status 0; oversize permits producer status 0 or 141. Statuses 4-8
retain their meanings, and all other simultaneous failures remain
conservative. Retained combined artifacts are readable only through the
explicit legacy validator; the descriptor-bound writer rejects that reason
for new publication.

No runtime command was run for this static split.

## 2026-08-25 - Historical setup-03 categorical verification

**Confirmed historical evidence:** setup-03's `pine04
--prelaunch-setup-only` verification exited 1 at registry readback and its
independently readable pre-split artifact records
`registry-query-empty-or-oversize` with `child_status=null` and SHA-256
`51b135650139955a78122d4cea8d55b2b8be22cc203417ad9628f4faf9f3781e`. It is
not a current split-category result.

**Confirmed boundary:** no plugin or Address Library staging, overlay `Data`,
Gamescope, Skyrim, or native capture occurred. No cleanup-failure marker or
project-owned unit was observed. The ignored runtime/capture remain failure
evidence; this failed prelaunch result is not final retention proof.

**Unknown:** the combined category does not distinguish an empty stream from
an over-cap stream, and no raw query output was retained. No retry was made.

**Confirmed static retained-prefix inspection:** `system.reg` contains exactly
one target key section and exactly one well-formed string value row; its
decoded value exactly matches the intended overlay identity. The retained
Proton log contains bounded evidence counts of two `reg.exe` mentions and one
`installed path` mention, but no raw query output. This confirms stored prefix
state, not the `reg.exe query` stream or its empty/over-cap subcause.

## 2026-08-25 - Categorical registry-readback refusal telemetry

**Confirmed implementation:** the registry-query validator now exposes only
bounded statuses for empty/oversize input, decode/format failure, row-count
mismatch, name/type mismatch, exact-value mismatch, and traversal. The setup
helper maps those statuses to allowlisted artifact reasons and maps unknown
statuses to the generic refusal. Query bytes, decoded values, and validator
error text are not persisted or emitted through telemetry.

**Confirmed evidence boundary:** the retained setup-02 artifact predates this
status taxonomy and remains the generic `registry-readback-failed` result. Its
raw query stream is not retained, so the categorical cause remains **Unknown**.
No runtime retry was performed.

**Confirmed hardening:** the full query producer stderr is suppressed at the
pipeline boundary. External status 125 is mapped to null/
`child-status-unavailable`; it is never treated as a wrapper proof. Empty
status 3 requires producer status 0; oversize status 9 may take precedence
with producer status 0 or 141, while other simultaneous failures remain
conservative. Focused adversarial tests cover these paths.

## 2026-08-25 - Post-hardening collision setup-only verification

**Confirmed:** exactly one fresh post-hardening
`--prelaunch-setup-only` run was performed. It reached the registry query
stage, as shown by the bounded Proton log and the stage-specific artifact,
but the bounded exact-row validator rejected the stream; category **Unknown**.
The artifact is a valid
owner-only schema-1 failure record:
`stage=registry-readback`, `status=failed`, `child_status=null`,
`reason=registry-readback-failed`.

**Confirmed boundary:** the runtime contains only the dedicated Proton prefix
and an empty game overlay. No plugin or Address Library staging, Gamescope,
Skyrim, or native capture occurred. No cleanup-failure marker was emitted and
no project-owned user unit was present during post-run inspection. The fresh
runtime/capture remain ignored failure evidence; absence of a marker is not
promoted to a final retention proof for this failed prelaunch result.

**Unknown:** the raw query stream is intentionally not retained, so the exact
category cannot be narrowed from this artifact. No second
verification or retry was made.

## 2026-08-25 - Collision prelaunch setup telemetry and setup-only boundary

**Confirmed implementation:** the isolated collision runner now has a shared
bounded prelaunch helper for dedicated Proton prefix initialization, registry
add/readback, and full-mode staging preconditions. Its owner-only
`PrelaunchSetup.json` artifact is created exclusively through a held capture
directory descriptor, is mode 0600, and contains no paths, argv, registry
contents, or raw child output. External setup/staging children close the
registered sensitive descriptors before execution.

**Confirmed historical bounded run:** the earlier pre-hardening
`--prelaunch-setup-only` diagnostic's `reg.exe query` returned zero. The
pre-hardening artifact recorded `stage=registry-readback`, `status=success`,
`child_status=0`, and `reason=setup-only-complete`, but the query value was not
retained or validated, so this is not accepted readback evidence under the
repaired contract. It created only the dedicated prefix and empty overlay,
then exited nonzero because the runner called retention before the required
exact-prefix cleanup. The retained owner-only marker records
`runtime-retain-precondition` / `retain-precondition` with cleanup status 0,
retention status 1, and scoped ownership. No plugin or Address Library was
staged; Gamescope, Skyrim, and native capture were not started. This is a
runner lifecycle defect; it is not evidence that the registry value was
validated.

**Confirmed repair/static boundary:** setup-only now validates a bounded pipe
containing exactly one case-sensitive `installed path REG_SZ` row equal to the
expected overlay before publishing success, and invokes the same
`observer_runner_cleanup 0` lifecycle step before attempting retention. The
source-order plus executable helper/lifecycle/validator tests cover these
boundaries.
The writer also performs canonical framing, exclusive 0600 creation, fsync,
two exact readbacks, and final file/directory identity checks; adversarial
same-inode mutation, namespace substitution, and crossed enum combinations
are rejected. The full mode matrix rejects incompatible diagnostics before
any prefix/capture setup.
The retained failed root/capture are preserved. A later post-hardening
setup-only run failed earlier at registry readback, so successful
cleanup-before-retention has not received live confirmation. The existing
cgroup discoverability residual remains: a descendant that migrates before
the first membership snapshot or deliberately enters another user-systemd
unit is outside the scanner's proof.

## 2026-08-25 - Schema-21 SetRotation constant/MXCSR evidence gate

**Confirmed implementation:** the private SetRotation experiment now binds
three exact same-image 16-byte reads at RVAs `0x193B300`, `0x193AF40`, and
`0x193B310` to a read-only image rdata range. Each read is overflow-checked,
held within the module, read twice, and rejected if the two bounded reads
differ. The schema stores only the three RVAs, lowercase SHA-256 values, and
12 little-endian words; raw bytes are private-mode log lines only.

**Confirmed implementation:** schema-21 also records `_mm_getcsr()` on the
owner thread immediately before/after the initial identity reset, initial
original restore, final original restore, each of 13 per-sample identity
resets, and each of 13 corpus calls. The validator rejects reserved bits,
within-call mutation, and state disagreement across the sequence. The
audited helper uses SSE/XMM instructions and contains no x87 instruction, so
no x87 evidence is asserted.

**Confirmed:** C++ and Python validators cross-bind the words to SHA-256,
require the exact three ordered RVAs and evidence kinds, reject schema-20
records, and compare all normalized fields for the exact-three run
comparator. A dedicated pine05 absence-control validator rejects any
SetRotation evidence. Focused contract and Python tests pass.

**Confirmed bounded attempts:** two fresh isolated pine04 preflights emitted
schema-21 `ready` records whose retained native logs pass normalized validation
for the exact three operand and MXCSR groups. Neither became an accepted
artifact: both were refused during exact-prefix cleanup before transactional
publication. The first refusal has no durable cleanup marker. The second has
an owner-only marker with stage `cleanup-prefix-scan`, reason `scan-failed`,
and cleanup/retention statuses `1/1`.

**Confirmed repair boundary:** the same unscoped scanner, run read-only against
the second exact prefix after the refusal, reproduced `cannot read environ:
[Errno 13] Permission denied` for an unrelated `/proc` entry. This identifies
the scanner/environment failure mechanism but does not retroactively assert
that exact PID was the runner's failing observation. The collision runner now
uses the existing transient cgroup scope and held cgroup identity, preserving
fail-closed refusal for unreadable owned processes while avoiding unrelated
process inspection. **Unknown residual:** a descendant that leaves the cgroup
before the first membership snapshot, or deliberately enters another
user-systemd unit, is not discoverable by this bounded scanner; membership
revalidation, pidfd checks, unit collection, and zero in-scope survivor proof
do not establish impossible containment. The separately authorized
post-repair preflight-03 attempt stopped before native capture, so no
post-repair schema-21 validation was accepted.

**Unknown:** no three-run agreement, pine05 absence control, or B run exists.
The constant semantic associations, external entry ownership, and whether the
observed MXCSR state is a sufficient FTZ/DAZ/rounding/exception precondition
remain unresolved. No candidate or production/provider/CGID integration is
authorized by this evidence.

**Confirmed post-repair attempt:** the one separately authorized fresh
`preflight-03` runner attempt reached dedicated Proton prefix/registry setup
and exited with status 1 before plugin or Address Library staging,
Gamescope/Skyrim launch, or native capture. The ignored capture contains only
the bounded Proton log; no schema-21 record, private constants, validator
acceptance, or cleanup-failure marker was produced. The runner retained the
fresh runtime root under the failure-evidence policy; no separate
retention-status artifact was emitted, so this attempt is not promoted as
final containment proof. The inner failure stage was not durably reported, so
the cause remains Unknown beyond this artifact boundary. No further runtime
launch was made.

## 2026-08-25 - SetRotation helper static ABI promotion audit

**Confirmed:** the initial audit's normalized evidence pins the SetRotation
direct call at `0xBE65FE`, helper RVA `0xA89B70`, and reachable range
`[0xA89B70,0xA89C07)` for the pinned Skyrim AE 1.6.1170 / pine04 evidence.
Review then inspected three existing ignored in-process windows. Their bounded
parser verifies the first 151 helper bytes against
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885` and the
139-byte implementation at target-window `+0x20` against
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` in all
available records. Decoding covers all bytes: 40 helper instructions and 37
implementation instructions, with the expected call/post boundaries.

**Confirmed conclusion:** the private windows establish path-local helper
workspace/source/result-column ownership and the normalized operation sequence
for this image, correcting the initial incomplete inventory. They do not
establish a generalized external ABI. No new runtime was run and no arithmetic
implementation or production path was added.

**Unknown/blocker at this pre-schema-21 checkpoint:** helper RIP-relative
constants at `0x193B300`, `0x193AF40`, and `0x193B310` had no authenticated
data windows in the inspected logs. Later schema-21 evidence authenticated
the ordered same-image operands privately; their mathematical associations,
external entry ownership, and MXCSR/FTZ/DAZ/rounding/exception/safe-domain
preconditions remain unresolved. ADR-0048
promotion is refused. The smallest next step is same-image authenticated
read-only capture of those constants plus state/entry evidence; no runtime run
was required or performed here.

## 2026-08-25 - In-memory collision logical-CGID assembly preflight

**Confirmed:** the new opt-in collision CGID assembly mode is subordinate to
the explicit legacy-ray placement mode and cannot be combined with generation,
publication, replacement/resume, or output-path policy flags. It reruns one
cell's collision-aware placement while its owned normalized provider remains
alive, checks the planned counters and accepted-instance delta, then uses the
existing geometry catalog, logical assembler, encoder, strict decoder,
measurement, and byte-exact re-encode paths entirely in memory.

**Confirmed synthetic result:** the project-authored fixture produced one
grass type, three patches, 125 accepted instances, and 4,148 measured/encoded
bytes. Strict validation and round-trip passed, with encoded-byte SHA-256
8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
Two runs matched after normalizing only elapsed time. The empty fixture
produced a four-byte canonical zero-type document, but the event explicitly
sets native_empty_policy_established=false. Missing geometry and the bounded
4097-reference operational case return nonzero and omit completion; no
CGID/private/output/staging artifact is created.

**Unknown:** the encoded bytes and digest are project-only deterministic
diagnostic evidence. They do not establish native cache compatibility, native
empty-cell publication, collision equivalence, or permission to publish
collision-modified CGIDs. No runtime/game process was used.

**Confirmed repair:** assembly-mode geometry requests now include only
collision-ray-ready cells. The project-owned integration test removes both
the collision mesh and grass mesh from a semantic blocked cell; it exits
successfully as blocked/not-run, emits no grass-geometry event, and creates no
output. This prevents semantic non-readiness from being misreported as a
geometry operational failure.

## 2026-08-25 - Project-normalized legacy-ray placement checkpoint

**Confirmed:** the new opt-in `--collision-ray-placement-preflight` parser
requires `--collision-scene-preflight` plus explicit finite depth, positive
height, and nonzero layer-mask inputs. The production cell bridge retains the
terrain-only baseline and invokes `CompileBaseLandCell` with
`GrassSceneQueryPolicy::requireQuery` over the same ready owned provider and
cell identity. It reports separate tested-candidate and scene-query counts,
accepted-unchanged queries, accepted instances, rejected/relocated/
unsupported/error outcomes, and the accepted-instance delta. Semantic
provider non-readiness is blocked; operational scene/reference/query failures
are failed and return nonzero without a completion event.

**Confirmed synthetic result:** the project-owned scanned plugin plus
in-memory NIF fixture produced 256 baseline accepted instances and, with
depth `5`, height `7.5`, and mask `18446744073709551615`, 256 scene queries,
125 accepted-unchanged query outcomes, 125 final accepted instances, and 131
rejected candidates. The per-cell and summary events also bind the 256-instance
baseline and signed delta over ready cells. Two CLI runs
matched after normalizing only elapsed time and created no CGID/private output.

**Confirmed source context, not equivalence:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` shows serialized ray height/depth
and collision-layer settings at `src/Config.cpp:142-156`, masks and body/base
filtering at `src/RaycastHelper.cpp:49-95`, and CELL-world ray construction
at `src/RaycastHelper.cpp:521-620` and `169-214`. The project uses only an
explicit normalized legacy-ray policy over its own provider; these lines do
not establish native scene membership, settings defaults, Havok behavior, or
NGIO equivalence. No runtime/game process was used.

## 2026-08-25 - Owned normalized collision provider bridge

**Confirmed:** every ready real compile-plan collision cell now passes through
one factory-only, move-only owned snapshot. It owns the transformed direct
slice and a normalized provider built from the same scene definition. The
provider build is transactional and checks readiness, exactly one matching
FormKey/coordinate identity, body and triangle counts, and the configured
bounded query workspace. Failed provider construction produces no usable
snapshot and is classified as invalid, resource, or allocation failure.

**Confirmed:** the project-owned synthetic path reaches `CheckScene` and a
deterministic `QueryRay` hit, with stable body/triangle association and a
known-empty scene returning no-hit. The compatibility counter API projects the
same owned construction path. CLI events now expose
`project-normalized-direct-slice-provider`, provider readiness, one-scene
evidence, and the configured workspace; no CGID/private output is created.

**Boundary:** the provider is a project-normalized, ray-only diagnostic seam.
It does not establish native scene membership, RNAM merge, Havok/MOPP or
primitive/filter/neighborhood semantics, collector ordering, query
equivalence, or collision-filtered CGID readiness. No runtime/game execution
was used.

## 2026-08-24 - Current-schema Fixture A fail-closed live checkpoint and artifact gate

**Confirmed:** the bounded attempt sequence comprised two actual launches and
two prelaunch failures: `live01` was an actual stale-schema launch rejected by
current validation; `live02` and `live03` failed before live runtime evidence
was produced, and their exact causes are not retained in durable artifacts;
`live04` was the only current-schema launch. It reached the native admission
gate; its schema-3 admission was accepted by the independent validator with
the exact eight-plugin order, three Fixture A cells,
`main-module-selected-proton-mapped-image-attested`, and
`native_mapped_image_status=0x00000000`. No Fixture B attempt occurred.

**Confirmed blocker:** the dedicated census refused with
`status=refused-empty-argument` and
`empty_argument_classification=suffix-empty`. Consequently no release ACK,
native graph/process-memory read, or Fixture B attempt occurred. This is a
fail-closed structural launch-identity result, not evidence of WRLD/RNAM merge,
attachment, filtering, ordering, or generation. The fresh ignored capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04` and its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`.

**Confirmed repair:** the initial attempt exposed that the default ignored
`build/GrassOracle.dll` was a stale schema-2/path-only binary. The runner now
uses the canonical Windows Release DLL only after a held `O_NOFOLLOW` descriptor
streams and rechecks the reviewed SHA-256
`b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c` before any
scope, capture, or runtime setup. A source override requires an explicit
reviewed lowercase SHA-256. Required schema-3 markers remain compatibility /
stale-build diagnostics, never identity proof; staged-copy/native checks and
the pathname-to-exec TOCTOU residual remain. The final fresh runtime root is
retained as bounded failure evidence; the exact project unit and checked
process-name inventory are empty after cleanup. No unrelated process state or
modlist was inspected.

**Confirmed hardening:** the reviewed plugin digest remains the sole authority
through later source rechecks, direct staged-overlay hashing, the
`GRASS_ORACLE_PLUGIN_SHA256` override forwarding is solely for repeated host
attestation; native code does not consume it as self-module identity. The
staged overlay is rechecked against the reviewed digest immediately before
each bounded Proton-use boundary and actual gamescope launch. A replacement
after initial attestation and during staging is detected by the source/overlay
checks and refuses before Proton/Skyrim launch. This does not claim an atomic
or immutable source-to-staging copy; pathname-to-exec and concurrent-write
residuals remain explicit.

## 2026-08-24 - Collision preflight snapshot and CLI outcome repair

**Confirmed:** the successful `ScanPluginSnapshot` factory now owns each
plugin's moved bytes, scanned `PluginIndex`, decoded header, and private
lowercase SHA-256 behind const-only accessors. Failed scan or header decode
returns no snapshot. `BuildCollisionScenePreflight` accepts only ordered
snapshot references and derives all headers, resolver, and winners internally,
removing the prior independently supplied byte/index/winner/resolver boundary.

**Confirmed:** collision preflight emits ordered `asset-source` events for
every consumed source. Semantic missing/incomplete/unsupported cell results
complete as non-ready diagnostics. Invalid-input, resource-limit, and
allocation outcomes instead produce failed summary/final outcome records,
omit the collision completion event, and return a nonzero CLI status.

**Confirmed:** the project-owned grouped-plugin/NIF fixture reaches a ready
direct slice through the actual compile-plan event stream, with mapped
FormKey/coordinates, normalized counters, retained-byte evidence, and
`native_scene_complete=false`. The CTest driver repeats the CLI and compares
all output after normalizing only elapsed time; it also exercises a bounded
4097-reference resource failure and recursively verifies no CGID/private
output. Fresh offline and offline-lz4 matrices passed 32/32 with four-job
parallelism, the integration passed twice consecutively, and full Python
discovery passed 349 tests with one opt-in skip. No proprietary, game,
runtime, or private input was used.

**Confirmed:** same-length payload mutation cannot affect an existing snapshot;
a new mutated snapshot has independent bytes/index/digest, and snapshot pointer
ordering is the sole supported load-order input. Existing lower-level manual
`PluginIndex` consumers remain unchanged and are outside this opaque boundary.

## 2026-08-24 - Compile-plan collision-scene preflight bridge

**Confirmed:** `offline_compile_plan --collision-scene-preflight` is an
explicit diagnostic mode. It requires at least one explicit asset source,
implies base-LAND planning, rejects `--generate-grass`, replacement/resume,
and empty-CGID publication policy flags, and does not create cache or private
manifest output.

**Confirmed:** the mode builds one reusable preflight context from the exact
compile-plan plugin bytes, ordered indexes, winning records, and resolver. It
joins the existing physical-reference index, collision asset selector/catalog,
authoring inventory, and owner attachment index once. A per-job lookup uses
the same worldspace/CELL FormKeys and coordinates as the compile job, then
calls the existing transactional direct-cell builder on demand. Transformed
world-space triangles are not retained across cell calls.

**Confirmed:** the event stream exposes a mode label, prerequisite counts,
per-cell status/error/reference status/counters/blocker mask/triangle/body
counts, and a deterministic summary. Ready output is explicitly
`project-normalized-direct-slice` with `native_scene_complete=false`. Missing
physical cells, physical/asset/owner unavailability, unsupported identity or
layer, resource, and allocation results remain non-ready evidence; no status
clears RNAM/large-reference, membership, shape, filter, neighborhood, MOPP,
primitive, or query-equivalence blockers.

**Confirmed:** synthetic empty-snapshot and mismatched-resolver tests cover
the reusable seam; existing direct-CELL tests retain ready, excluded-only,
physical, asset, owner, identity, layer, and resource classifications. This
is a static/offline integration checkpoint, not authorization to publish
collision-modified CGIDs or claim native collision completeness. See
[ADR-0066](decisions/0066-compile-plan-collision-scene-preflight.md) and
[the experiment](experiments/compile-plan-collision-scene-preflight.md).

This historical 2026-08-24 result is superseded/extended by current F-179,
which adds the owned normalized provider without changing the native-boundary
claims.

## 2026-08-24 - Static mapped-image/profile race hardening

**Confirmed:** native success now requires a complete bounded SHA-256
revalidation from the same held file handle after the mapped comparison,
including identity, final path, and expected size. `FILE_SHARE_WRITE` remains
because selected-Proton image reopen compatibility is not independently
proven without it; the residual concurrent-write window is explicitly not
claimed atomic.

**Confirmed:** the selected-Proton wrapper opens all five profile inputs with
`O_NOFOLLOW`, applies 512 MiB per-input and 1 GiB aggregate caps, streams
hashes from held descriptors, rechecks device/inode/mode/size and pathname
identity, and retains descriptors through each wrapped Proton exec. It
re-attests immediately before each Proton use. The final pathname-based exec
has a residual TOCTOU window and is not immutable loaded-runtime provenance.

**Confirmed:** root-trigger metadata now requires exact profile identifier and
digest environment fields, with adversarial missing/wrong-field refusal
coverage. Microsoft API/PE evidence is pinned to immutable
`MicrosoftDocs/sdk-api` commit `4502fff176b3b56beddb6a63c9f980377b11ba9b` and
`MicrosoftDocs/win32` commit `47e64c189dcb1c1a42c221380ccf0ec81cc82d4b`, with
file/line locations in `docs/SOURCES.md`. No live execution occurred.

## 2026-08-24 - Static selected-Proton schema-3 mapped-image contract

**Confirmed:** the current native gate retains exact reported-path/current-file
identity, size, path, and CNG hash checks, then separately requires a `MEM_IMAGE`
main-module mapping, bounded `GetMappedFileNameW` path evidence, and exact
`0x00000000` from dynamically resolved `NtAreMappedFilesTheSame` when comparing
the loaded module with a read-only `SEC_IMAGE` view from the held file handle.
Missing export, map/view failure, changed identity/path/size/hash, unexpected
status, or cleanup failure refuses.

**Confirmed:** schema 3 is now required for admission, refusal,
rendezvous, release ACK, root-trigger, runner extraction, and census. The
success relation, profile identifier/digest, and mapped-image status are
cross-bound across every listed record. Schema 1/2 and false-success records
are rejected; failure records cannot carry the success relation.

**Confirmed:** before any launch the host independently verifies the exact
canonical non-symlink regular Proton script, wineserver, wine64,
x86_64-unix `ntdll.so`, and x86_64-windows `ntdll.dll` hashes. No global raw
argv scan is used. This milestone had no live execution. The existing private
synthetic artifact predates the hardening; its exact observations/hashes remain
bounded evidence, but final-run containment is not inferred retroactively.
Focused large-reference/profile tests passed 130/130 and full Python discovery
passed 349 tests with one opt-in skip. Offline/offline-lz4 CTest passed 30/30 each;
the pinned Debug/Release plugin builds completed with four-job limits and
each validation tree's six applicable Python CTests passed 6/6. No PE was
launched. See [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md)
and the reproducible hashes in `docs/build-report.md`.

## 2026-08-24 - Post-run validator and runner hardening

**Confirmed:** the private mapped-image artifact now has one strict pair
validator that holds `MappedImageIdentity.json` and its sibling
`MappedImageIdentity.json.sha256`, checks canonical non-symlink 0600 regular
files, exact lowercase one-line digest framing, bounded sizes, and final
device/inode/size/mode namespace rechecks for both descriptors. Observation
hashes and sizes cross-bind independently to the Fixture A/B records.

**Confirmed:** the runner no longer scans global `/proc` process argv or other
unrelated private process state. The dedicated transient service/cgroup is the
only ownership scope. Outer raw Proton/PE arguments are rejected when they
are symlinks or noncanonical, before fresh private roots or the inner command
are created. Cleanup transitions to `runtime_root_state=removed` only after
deletion of the exact validated fresh root succeeds; deletion failure leaves
and publishes `retained` evidence and returns failure.

**Confirmed:** CNG object/hash property result sizes and the required 32-byte
SHA-256 length are checked before allocation/finalization, and `open_image`
closes all partially acquired file/mapping/view handles on post-open failure.
These are static/source-contract changes only. The existing selected-Proton
artifact predates this post-run hardening; its mapping observations and input
hashes remain bounded evidence, but final-run containment is not retroactively
claimed. See [ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md)
and [F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).

## 2026-08-24 - Synthetic mapped-image identity under selected Proton

**Confirmed:** the project-owned A/B PEs compile in pinned Windows Debug and
Release validation trees with four-job limits. Release Fixture A is 28,160
bytes (`32fef57db021da95aa9fce5822d3cdd52694bf3b19717a9f86d3333a8141afe6`)
and Release Fixture B is 27,648 bytes
(`3b9576c9fe30829818436fbbd6bf1b0d1b1d201a44b00c51d878f7111053105e`); the
embedded markers are distinct and no proprietary input is involved.

**Confirmed:** exactly one fresh selected-Proton run used unit
`ogc-mapped-image-identity-20260825T010535Z-1857376-763897.service`, a fresh
owner-only ignored prefix, and no game executable. The artifact is
`captures/private/mapped-image-identity-20260825T010535Z-1857376-763897/`;
`MappedImageIdentity.json` is 2,357 bytes, mode `0600`, and SHA-256
`fcdfb7c595d00d61d7c7567097f4ab7c1c6e62553228589d80e8d0ce071e5582`.
Validation confirms `status=confirmed-selected-proton`, `MEM_IMAGE=true`,
mapped filename available, current path/hash/marker B, retained A hash/marker
A, replacement B hash/marker B, and exact controls:
`module_vs_retained_a=0x00000000/same`,
`module_vs_replacement_b=0xc00000d4/different`, and
`retained_a_vs_replacement_b=0xc00000d4/different`.

**Confirmed:** the runner independently verified same-directory rename source
and destination hashes, source absence, destination A/B inode transition, the
fresh tagged service's collection, zero tagged survivors, and removal of only
the fresh probe-owned runtime root. The exact selected Proton input hashes are
recorded in `docs/build-report.md`; no runtime path is serialized in the
artifact.

**Confirmed validation repair:** the first post-run validator invocation
correctly rejected an internal predicate that had mislabeled the source B
inode transferred by `rename` as required to differ from the destination B
inode. The recorded source-before inode equals destination-after (the expected
rename transfer), while destination A-before differs from destination B-after.
The runner predicate and the same already-captured artifact were corrected and
revalidated offline; the Proton experiment was not retried.

After this run, the final static source additionally binds the child result's
nonce to the host invocation and adds direct inner-service cgroup identity
holding checks. (The earlier preflight wording is historical; the repaired
runner does not inspect global raw argv.) Both Debug and Release PE pairs
rebuilt successfully after that repair; the captured artifact remains
explicitly bound to the pre-repair Release PE hashes above, and no second live
run was made.

**Inference:** on this exact selected Proton 10.0 runtime, the undocumented
Wine diagnostic compares these three image mappings by the backing mapping
identity observed by the runtime. This does not establish native Windows
portability, a documented API contract, full byte equality, a Windows file
object ID, Linux image provenance, or Windows/Linux PID equivalence.

**Unknown:** behavior on any other Proton/Wine build, native Windows, other
filesystem/mount semantics, or non-PE images remains unestablished. This
diagnostic does not authorize GrassOracle schema-2 promotion or live Skyrim A/B
integration.

## 2026-08-24 - Static native main-module attestation prerequisite

**Confirmed:** the current native plugin now refuses before loaded-plugin
admission unless `GetModuleFileNameW(GetModuleHandleW(nullptr))` is complete,
the current file at that reported path is held by a bounded `CreateFileW`
handle, its final DOS path matches the runner-provided canonical staged `Z:`
path under documented case-insensitive Windows comparison, its positive size
matches the runner's decimal overlay stat, and Windows CNG SHA-256 matches the
runner's independently derived/path-rechecked lowercase digest. The handle's
volume/file-index identity and size/path are rechecked after streaming, with
all CNG/file handles closed on every path.

**Unknown:** this path/current-file check does not bind the already loaded
image's backing object or content if the reported pathname is replaced after
process load. No process-memory hash or loaded-image API claim is made.

**Historical/superseded:** the pre-schema-3 admission, refusal, root-rendezvous,
release-ACK, and root-trigger records were schema 2. Success carried only
`native_module_relation=main-module-reported-path-current-file-attested` and
`main_module_size`; no raw expected/current path, handle, file ID, argv, or
environment is serialized. Native attestation failure is an explicit
`native-module-attestation-failed` refusal and cannot reach root hold/release.

**Historical/superseded:** the held Linux census cross-bound the schema-2 rendezvous native
relation and size into `RootTriggerIdentity.json`. The trigger therefore names
the native relation truthfully while retaining
`executable_provenance=linux-image-provenance-not-established`,
`windows_linux_pid_equivalence=not-established`, and no Linux inode/file-map
claim.

**Historical/superseded future-gate wording:** Wine/Proton's exact `GetFinalPathNameByHandleW` DOS namespace and
reparse behavior for the selected environment have not been observed. The
contract accepts only a normalized drive-letter DOS path and refuses every
other namespace; the selected-Proton synthetic capability is now recorded in
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md), and the
current schema-3 contract is recorded in [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).
The static schema-3 milestone still does not authorize a live A, release, ACK,
graph read, or Fixture B.

**Confirmed (historical validator evidence retained):** current admission/refusal validators reject duplicate JSON keys
at every object level, including overwritten schema/event/identity/relation
fields and nested objects. The adversarial native source contract test records
that a reported-path replacement cannot be promoted to loaded-image identity.

**Confirmed upstream evidence:** Wine commit
`77d5ded5b0a8efdfab741856d4b51876c46ca1b8`,
`dlls/kernelbase/file.c:1818-1820`, proves only slash-to-backslash conversion
for a `\\??\\unix` path in `GetFinalPathNameByHandleW`; it is not evidence of
the selected Proton build's complete final-path or reparse semantics.

**Historical build evidence (pre-mapped-image CMake registration):** pinned image
`localhost/grass-oracle-builder:latest` (image ID
`f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5`) rebuilt
the established Windows Debug and Release trees with four-job limits. The
then-current registration had ten CTests: five Python/source-contract tests
passed, while five PE tests were not executed because Wine was unavailable.
Offline and pinned-LZ4 CTest matrices each passed 30/30.

**Confirmed current CMake registration:** each Windows validation tree now
registers 11 tests: six Python contract tests, including mapped-image, plus
five native PE launcher-level tests. The applicable mapped-image Python CTest
passes 1/1 in both trees. Invoking full cross-built CTest on Linux passes all
six Python tests, while the five unrelated PE executables fail with the host
error `Exec format error` because Linux cannot execute them directly. This is a host
cross-build limitation, not a product regression; those PE runtime tests were
not run under Windows or Wine by that invocation.

**Confirmed repair validation:** focused large-reference Python tests passed
95/95 and full discovery passed 314 tests with one opt-in skip. The rebuilt
Debug/Release DLL hashes are recorded in `docs/build-report.md`; no live
runtime was launched.

## 2026-08-24 - Synthetic root-trigger identity binding

**Confirmed:** the strict empty-argument refusal now carries the identity of
the member whose first maps read contains the complete native root range. A
separate schema-2 `RootTriggerIdentity.json` is published only after a fresh
two-read byte-identical maps comparison, full held-cgroup member
UID/starttime revalidation, and final exact cgroup revalidation. Synthetic
Fixture A-shaped fixtures identify PID 200 at canonical ordinal 1 while
preserving the existing refusal and producing no release or ACK.

**Confirmed:** the root-trigger validator holds and validates both primary
artifacts and both SHA-256 sidecars as one descriptor-relative pair, cross-binds
all event/cgroup/member/cmdline structural fields, and final-rechecks every
primary and sidecar by private mode and exact device/inode/size. Structural
cmdline positions and allowlisted relation enums are accepted;
malformed/raced metadata, wrong or duplicate trigger bindings,
missing/mismatched native attestation, namespace changes, partial output, and
sensitive raw fields fail closed. The native module relation is now the exact
schema-2 attested enum; Linux executable provenance remains explicitly
`linux-image-provenance-not-established`.

**Inference:** this is the smallest safe static identity slice that can name
the root-trigger member without normalizing empty argv fields. It still does
not prove Linux image mapping, Windows/Linux PID equivalence, or executable
provenance. The earlier wording naming a synthetic PE mapped-image/path-
replacement experiment as the next gate is historical and superseded by the
completed separately authorized result in
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md) and
[F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).
Current reported-path/current-file evidence and that diagnostic do not
authorize Fixture A or any release/ACK interpretation.

## 2026-08-24 - One controlled Fixture A structural refusal artifact

**Confirmed:** after the static/build/CTest gates, exactly one new direct-child
Fixture A invocation used the current runner:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/evidence-cmdline-shape-a-20260824T230000Z a`. It used unit
`ogc-large-ref-merge-20260824T224613Z-1735660-21274.service`, runtime root
`runtime/private/large-ref-merge-20260824T224613Z-1735668`, and returned status
3. The admission record and held schema-1 root event validated; the unchanged
census refusal remained `proc cmdline contains an empty argument`.

**Confirmed:** the current validator accepted private
`RootCmdlineShapeRefusal.json`, mode `0600`, 9,848 bytes, SHA-256
`9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`. Its
normalized schema-1 fields are diagnostic-only status
`refused-empty-argument`, Fixture A/worldspace `05000800`, cgroup device/inode
`30/168790`, and 18 canonical members. Eleven members reported empty indices
(ordinals 5, 7-16; each set is sorted/unique, bounded, and a contiguous
suffix), while seven reported none. All 18 argv0 relations were `other`; none
was `exact-staged-path` or `unavailable`. The artifact contains no raw argv bytes/text, per-argument
lengths, argument hashes, environment, comm/cwd, or path fields.

**Confirmed:** no `RootRendezvous.json`, `RootReleaseAck.json`, or nonce-bound
`root-release-*` file exists in the new capture. The unit ended with
`status=3/NOTIMPLEMENTED`, its cgroup was absent, and no matching process
survived. The runtime root remains mode `0700` and retained for the bounded
failure diagnostics. Fixture B was not run and no retry was performed.

**Inference:** the observed held-cgroup member command-line framing exposed
bounded empty positions; this is a structural observation only. It does not
establish which launcher component
created them, executable provenance, Windows/Linux PID equivalence, native root
ownership, or merge behavior. The live result remains diagnostic-only.

## 2026-08-24 - Structural cmdline-shape refusal boundary

**Confirmed by reproducible synthetic tests:** the existing strict census
parser still refuses `<staged-path>\0\0` as `proc cmdline contains an empty
argument`. The refusal path now collects a separate diagnostic-only artifact
through the held capture descriptor. Its exact schema binds the current
nonce/case/worldspace/input hashes and held cgroup device/inode, and contains
canonical member ordinal plus private PID/starttime/UID, total cmdline byte
length, argument count, sorted unique empty-argument indices, and only the
`exact-staged-path`/`other`/`unavailable` argv0 relation enum.

**Confirmed by synthetic adversarial tests:** every canonical held-cgroup
member is read under the injected deadline and revalidated for UID/starttime
and membership before and after collection. Oversize, malformed framing,
invalid UTF-8, disappearance, identity/membership races, pre-existing output,
symlink output, and invalid schema fields fail closed. The artifact is
exclusive regular mode `0600`, fsynced, read back, reopened, re-stat'ed, and
has a separate artifact SHA-256 sidecar. External validator tests bind the
sidecar's final device/inode/size to its opened descriptor; writer fault tests
retain incomplete/deadline/replacement residue and prove it cannot promote.
No pathname rollback is attempted because stat-then-unlink is not atomic. Raw argv bytes/text, paths,
per-argument lengths, argument hashes, environment, comm/cwd, release names,
RootRendezvous acceptance, and ACK are absent from this path.

**Inference:** a validated artifact can identify the structural offender(s)
without establishing launch provenance or native root ownership. It is not a
promotion or acceptance record. The one authorized direct-child controlled
Fixture A run is recorded above; B remains prohibited.

## 2026-08-24 - Final tracked-helper probe succeeds; Fixture A census refuses (historical pre-cmdline-shape artifact)

**Confirmed:** Preflight was clean at source `d1d841d` (parent
`692e2e9`), with both private roots git-ignored, no active `ogc-*` unit, and
no matching Wine/Proton/Skyrim process. The probe source statically asserts
that it writes only fresh children of `runtime/private` and
`captures/private`, invokes only `Proton run cmd.exe /c exit`, and contains no
modlist, launcher, Gamescope, or Skyrim executable path.

**Confirmed:** One and only one fresh post-repair probe was executed through
unit `ogc-large-ref-merge-20260824T221053Z-1708499-20247.service`. Capture
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
runtime `runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`
were created with mode `0700`; runtime-root retention reported device `54`,
inode `50150600`. Current source
`tools/write_large_ref_prefix_initialization.py` strictly validated the
exclusive mode-`0600` 847-byte artifact (SHA-256
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116`) as
`schema=1`, `outcome=success`, `helper_status=0`, `timed_out=false`,
`identity=verified`, with both bounded streams captured. The fresh prefix
canonical path stayed below the fresh runtime root and contained normal
`system.reg`, `user.reg`, and `userdef.reg` hives. The final unit state was
`LoadState=not-found,ActiveState=inactive,SubState=dead`; its cgroup
directory was absent and the matching process inventory was empty. No Skyrim,
Gamescope, SKSE, modlist, stock, or Fixture A/B path ran during this probe.

**Confirmed (historical pre-artifact run):** Only after the probe gate passed,
one controlled Fixture A run was executed:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-controlled-a-20260824T221053Z a
```

It exited `1` under unit
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service`, with runtime
root `runtime/private/large-ref-merge-20260824T221457Z-1710500`. The current
admission validator accepted exactly one mode-`0600` normalized artifact
(`status=blocked`, `reason=map-stability-unproven`); the current census event
validator accepted the exclusive mode-`0600` `RootRendezvousEvent.json` and
its SHA-256 sidecar. The held event published root `0x00000000860C9420` and
nonce `64e070cb2bf0ca1ee18bd85596284a2fc8d779f37f43a36221ac2f14de2bfaf1`,
but the bounded census refused with `proc cmdline contains an empty argument`.
No accepted `RootRendezvous.json`, `RootReleaseAck.json`, or
`root-release-*` file exists. The fixture parser/resolver validator accepted
the retained synthetic manifest, but A is not a fully accepted identity
experiment. The final unit was `LoadState=not-found,ActiveState=inactive,
SubState=dead`, its cgroup directory was absent, and the matching process
inventory was empty. Fixture B was not run and no live retry is authorized by
this result.

**Historical inference at that checkpoint:** The final repair establishes harmless prefix bootstrap for the
developer probe, but not live Fixture A root ownership. The empty argument in
the bounded `cmdline` record is a fail-closed census input defect or runtime
shape requiring a static/synthetic diagnosis; it must not be weakened into an
approximation or used to infer native merge policy. The offline compiler and
CLI remain independent of Wine/Proton/Skyrim.

**Confirmed static diagnosis:** The current parser maps a bounded payload of
`<staged-path>\0\0` to the existing `proc cmdline contains an empty argument`
refusal. A deterministic synthetic census test now exercises that exact byte
shape. This establishes the observed refusal boundary, but not whether the
runtime-generated empty argument is an expected launcher argument or an
unexpected process shape; that distinction remains **Unknown**. No parser
weakening, project-code repair, or additional live attempt is justified by
the retained evidence.

## 2026-08-24 - Prefix bootstrap diagnostic boundary (historical pre-final-repair checkpoint)

**Confirmed:** The latest retained live root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` contained a
complete dedicated Proton prefix (`system.reg`, `user.reg`, `userdef.reg`,
`tracked_files`, `pfx.lock`, and the Wine directory tree), while the caller
had no registry, Skyrim, or capture artifacts. Its unit
`ogc-large-ref-merge-20260824T204623Z-1623326-31414.service` was absent after
bounded cleanup and no project Wine process survived. The earlier runner had
discarded tagged-helper stdout/stderr and did not publish the helper status,
so the pre-launch cause was **Unknown**.

**Confirmed:** The new ignored probe artifacts
`captures/private/prefix-initialization-probe-20260824T213529Z-1666472`,
`...T213738Z-1668771`, and `...T213827Z-1670227` are private diagnostics only.
The first recorded Proton `OSError: [Errno 27] File too large` because the
initial diagnostic implementation incorrectly applied `ulimit -f 16` to the
Proton process; no future implementation may use that limit. The corrected
bounded-pipe capture then recorded full 3.9 MB prefixes and successful Proton
status `0`, but the lifecycle verifier rejected the tracked shell/wrapper
identity before the final `exec` repair. Each attempt exited before registry
setup or game launch; B was not run. The transient units were collected and
read-only process checks found no `wineserver`, `winedevice`, or Wine survivor.

Here, “no registry setup” means that the runner-installed Skyrim installed-path
and `reg.exe` stage did not run; it does not mean Proton created no registry.
The corrected prefix initializations created normal Wine hives
(`system.reg`, `user.reg`, and `userdef.reg`).

**Confirmed implementation boundary:** `tools/run_bounded_helper.py` caps
only captured streams, `tools/write_large_ref_prefix_initialization.py`
reopens runtime output through held descriptors and creates one exclusive
0600 artifact, and `scripts/observer-process-lifecycle.sh` retains the exact
helper status/timeout/identity outcome. The production runner now explicitly
refuses a nonzero, timeout, identity, or diagnostic-preservation failure.

**Historical checkpoint:** Whether the final `exec`-based tracked-helper
identity repair produced one stable successful live bootstrap remained
**Unknown** because the three-live-attempt limit had been reached. That
pre-final-repair conclusion is superseded by the successful fresh probe in the
newest entry above; the smallest next experiment stated at that time was
completed there. No evidence from this historical record is removed.

## 2026-08-24 - Confirmed bounded root-owner correlation and native release ACK; live identity pending

The existing schema-1 `large-ref-merge-admission` event remains byte/schema
unchanged and remains blocked with `reason=map-stability-unproven`. After its
current validations and a complete readable `0x90` `BGSLargeRefData` range, the
native fixture path can emit one separate schema-1
`large-ref-root-rendezvous` event. The event binds a runner-generated 64-hex
nonce, fixed-width root address, `VirtualQuery` region, Windows PID, and exact
Fixture A/B/hash identity. It explicitly emits
`linux_pid_binding=not-established` and no map/ready/generation data.

`tools/large_ref_root_census.py` is a dedicated, testable Linux module. It
reads only the exact held cgroup descriptor and private descriptor-attested
inputs, bounds all cgroup/proc reads, rejects malformed/oversized/racing data
and PID/UID/membership changes, and requires exactly one readable map
containing the root plus nonce-correlated staged launch metadata: staged path
in documented `argv[0]`, `SkyrimSE.exe` `comm`, overlay `cwd`, and
nonce/mode/case/worldspace/hash/release environment fields. These fields are
self-reported correlation under the trusted cgroup, not immutable executable
authentication. The staged image hash/device/inode is attested separately. A
live Wine maps census showed `staged_image_mapping=not-observed`, so the result
records `executable_provenance=not-established` and never claims a file
mapping that was not seen. The accepted private result contains complete
member inventory and target PID/starttime/UID and mapping facts. The runner
creates the native release only before one monotonic deadline, then requires
one strict `large-ref-root-release-ack` repeating nonce/root/case/hashes and
the bounded-hold marker.

This implementation evidence is **Confirmed** by the synthetic root-census
tests and the existing admission/refusal suite. Controlled A attempts reached
the native event but did not complete root-owner correlation: early attempts
exposed and fixed malformed JSON; later attempts found transient Wine helper
`/proc` churn and no staged-image map, while the final setup attempt hit prefix
registry/cleanup failure. B was not run because A never
produced decisive evidence. No live ownership claim is made; map coherence,
allocator lifetime, Windows/Linux PID equivalence, and later freezer
applicability remain **Unknown**. The census is validation infrastructure only;
the offline core and production CLI retain no Wine, Proton, or Skyrim
dependency.

**Confirmed follow-up diagnostic:** The first post-repair controlled A command
was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-a-root-rendezvous-20260824 a
```

It exited 1 before registry/Skyrim logs or any rendezvous/admission artifact.
The retained ignored runtime root is
`runtime/private/large-ref-merge-20260824T203645Z-1611567`; it contains only
the bounded prefix/overlay setup. Unit
`ogc-large-ref-merge-20260824T203645Z-1611559-17822.service` exited at
15:36:56 CDT. Systemd then reported only `winedevice.exe` remaining during
the control-group stop: `stop-sigterm` timed out at 15:37:26, the process was
SIGABRTed, and the stop-watchdog timed out at 15:37:56 before SIGKILL and
unit collection. A post-run process/unit check found no project survivor and
an empty unit inventory. This is **Confirmed** lifecycle/setup failure, not
identity evidence; the reason that setup exited before its registry step is
**Unknown**. No B command was started.

**Confirmed lead-controlled follow-up:** The next controlled A command was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-a-root-rendezvous-20260824-lead1 a
```

It exited 1 before registry/Skyrim startup or any capture artifact. The
retained ignored runtime root was
`runtime/private/large-ref-merge-20260824T204623Z-1623326`; unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` stopped with one
`winedevice.exe` boundedly collected by SIGABRT/SIGKILL. The final unit was
absent with an empty inventory and no project survivor. Together with final12
and the earlier `evidence-a-root-rendezvous-20260824` attempt, this is the
third consecutive post-repair setup/lifecycle failure. Retries are stopped;
B was not run. The setup cause remains **Unknown** and requires prefix
initialization/cleanup diagnosis before any future A authorization.

**Confirmed repair boundary:** strict maps permissions, zero-size proc
pseudo-file handling, typed candidate outcomes, canonical cgroup ordering,
injected monotonic deadlines, and native ACK extraction/artifacts are covered
by the warning-clean synthetic/source tests. The lead1 prefix-setup failure is
the third consecutive post-repair lifecycle failure: no artifacts or Skyrim
launch were produced, systemd bounded the stop and collected the unit, and no
project survivor remained. Further live retries are stopped. The smallest next
experiment is prefix initialization/cleanup diagnosis, followed by one A only;
B remains gated.

## 2026-08-24 - Confirmed dynamic graph, raw replay, and final17 harness attestation

The schema-2 diagnostic fixture is project-owned and synthetic-only. Rendezvous
publishes only authenticated operation/fixture identity, case, worldspace,
layout, and root address/size; it does not publish child ranges. During one
held freeze the helper reads the root first, derives all three headers and one
common sentinel, then discovers entry arrays and count-prefixed FormID arrays
by pointer chasing. Aggregate accounting includes both count prefixes and
exact payload reads, with target identity, cgroup device/inode/membership, and
frozen-state revalidation around every stage. The harness rejects a pre-existing
`graph-harness.json` before any unit launch and exclusively publishes,
reopens, and re-hashes one mandatory report after cleanup; that report binds
nested result/recovery/accepted evidence and exact final unit states.

The pinned evidence is CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`.
Padding-zero and exact count-prefixed array framing remain synthetic
fail-closed assumptions. The capture retains exact bytes in exclusive private
no-follow `graph-snapshot.bin`; artifact acceptance reopens/re-stats/
re-hashes it, validates contiguous non-overlapping descriptors, reconstructs
sections, re-decodes, and reruns the existing semantic validator. Focused
coverage is 41/41 (19 graph plus 22 schema-1); full discovery is 260
collected, 259 passed, one opt-in skip. Direct mocked tests invoke
`graph_recovery_main_from_env()` for missing/forged/mutated lease, work/cgroup/
target identity, malformed pre-thaw, write/post-thaw failure, existing receipt,
and thaw/already-thawed success paths. Fresh final17 order-A/B success,
declared failure, forced termination, and pre-frozen live roots were run under
ignored `captures/private/`: success roots are
`captures/private/rnam-graph-final17-a-H5XVsf` and
`captures/private/rnam-graph-final17-b-tsaFNz`, with 716-byte raw hashes
`c5ebb2ed8f4c4fa408eded77da05c0b2bc57cf1266fde7c334da87afa8b2801a` and
`dfc6e9f1ceec7a3d43b8ba6545a974983264c3e3c8988c1a47db82725935710`.
The declared-failure, forced-termination, and pre-frozen roots are
`rnam-graph-final17-failure-sgSPsF`, `rnam-graph-final17-forced-bUsqBh`, and
`rnam-graph-final17-prefrozen-RBsOrp`; all five mandatory harness reports
attest exact cleanup. Both success roots replayed successfully and semantic
validation passed; full artifact/report hashes are in `docs/build-report.md`.

This is **Confirmed** synthetic layout/transport/decoder/replay/harness evidence only.
Live Skyrim/Wine traversal, allocator ownership, merge/filter/winner policy,
attachment timing, collision, CGID, generation, and production acceptance
remain **Unknown**. No proprietary data or game process was accessed.

## 2026-08-24 - Confirmed synthetic multi-range RNAM graph snapshot

> Superseded by the dynamic no-child-manifest/raw-replay entry above; retained
> as historical checkpoint context.

The new schema-2 diagnostic fixture is project-owned and synthetic-only. It
allocates 11 independent x86-64 buffers (root, sentinel, three entry arrays,
and six count-prefixed FormID arrays) and publishes an authenticated metadata
manifest under the existing private rendezvous policy. The graph root is
`BGSLargeRefData` `0x90`; each map header is `0x30`; and map entries use the
CommonLib `BSTScatterTable` field positions and iterator occupancy rules.

The pinned header evidence is CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`. Those
lines establish `CellID`'s four-byte `(y,x)` representation, the three
`BGSLargeRefData` members and root size, entry `next`/`has_value` semantics,
physical iterator walk, header field offsets, allocator entry pointer, CRC
home bucket, the `BSTHashMap` alias, and the `DE AD BE EF` sentinel
declaration. The fixture's exact padding-zero and count-prefixed-array checks
are synthetic fail-closed assumptions, not claims about live engine contents.

Focused graph tests are 10/10. Fresh harmless live schema-2 roots under ignored
`captures/private/` for the final source identity (including the content-only
canonical digest) were:

```text
success A: captures/private/rnam-graph-final3-success-a-UzIrMV
  graph-accepted.json 33dcc46eb73d2cd856d9cfdac7f48438bd7b60d09717b05eb90bec720163ade2
  graph-artifact.json 41abdd2282bcf1e8a872b23e1374e80475800f4ac9ec66f4a4ff629f5e7d3398
  graph-semantic.jsonl 04113befe821a9356c13862cf3b0181bf83822976e9d38a56603814a1cab1c29
  canonical_content_sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
success B: captures/private/rnam-graph-final3-success-b-kUkqox
  graph-accepted.json 1a9f92f2bdb8fc7102d488bac514457993c50663ca9265a2a7471fb75bee9cf2
  graph-artifact.json 5dbb61ae707e264d22677a26079edf54dc4318b1aff284c8f8ce13972965f990
  graph-semantic.jsonl e6af67cfb543e0c3c898bfc3c18097d9ac510fbcbaf6617b2b47d01485632120
  canonical_content_sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
declared failure: captures/private/rnam-graph-final3-failure-yKpV1Z
  graph-result.json 72342c132839ab96576abc360c56ea618d95ef68002af074cdd098e139f09cd2
  graph-recovery.json 90b39aafca79a52b2caf58f7d78a12747e9a95b5d0a6fb7f0c06cc82ace9ffd6
forced reader termination: captures/private/rnam-graph-final3-forced-LMbDpU
  graph-recovery.json a200ab217ae56f964260f6b04233bf5cbd6dffeeb50ad2f251a57fa043cb220f
pre-frozen refusal: captures/private/rnam-graph-final3-prefrozen-fp53uY
  graph-recovery.json d388c5d0096ac3a23ab5180d5d83ef3cb258096c83bfd02e8bd5496bc84de391
```

All five scenarios exited 0 at the harness boundary; each armed run
thawed/recovered, and pre-frozen preserved the pre-existing freeze until
harness cleanup. The existing summarizer accepted both semantic records;
content-only canonical hashes matched while raw iteration hashes differed.
These roots are
ignored private evidence and contain no proprietary bytes.

No Skyrim/Proton/Wine/Gamescope process, modlist, proprietary binary, or live
map was accessed. Applicability of this transport and layout to Skyrim runtime
memory remains **Inference/Unknown**; this milestone does not clear
`map-stability-unproven`.

## 2026-08-24 - Confirmed repaired cgroup-freeze immutable fixture transport

**Confirmed fresh repaired evidence:** The required harness scenarios were each
run once under user systemd `259.8-1.fc44` on kernel
`7.2.0-ogc4.1.fc44.x86_64`, with cgroup filesystem type `cgroup2fs`.

The decisive success root is
`captures/private/rnam-freeze-final4-success-65U6Dh`. Target
`ogc-rnam-freeze-target-20260824T165625Z-419738.service` had cgroup
device/inode `30/97978`, PID/starttime `1419744/17183999`, one member, and
`state_frozen={freeze:1,frozen:1,populated:1}`. The sibling reader copied 49
bytes; snapshot device/inode/size was `54/49946360/49`, SHA-256 was
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`, and
helper thaw was `0/0/1`. Recovery was status 0 `already-thawed`, retained
lease device/inode/size `54/49946359/1226`, SHA-256
`8abb6adea5bfb39afe4847197ba2fe82c54081b13174d7b7f3875961e2404290`; the
fixture resumed. The exclusive, re-attested `harness.json` records this exact
nested result/recovery/snapshot evidence and cleanup proof.

The declared-failure root
`captures/private/rnam-freeze-final4-declared-failure-TipTPI` reported
`error=declared-failure`, helper thaw `0/0/1`, and status-0 recovery with
retained lease device/inode/size `54/49946369/1226`, SHA-256
`32cd182e45fbe14fc514a7146d4e418c592e43b7228ea060e1255c704ba101f6`. The
forced-kill root
`captures/private/rnam-freeze-final4-forced-kill-rRhF5R` killed the reader
after proven freeze; actual manager recovery reported status 0,
`action=thawed`, `after=0/0/1`, retained lease device/inode/size
`54/49946377/1226`, SHA-256
`e6dd902ed785564ce16fed6d59473556fbe829c3a08c9c1a98d01f5e28c79718`. The
pre-frozen root
`captures/private/rnam-freeze-final4-pre-frozen-cHNY17` refused before
arming with no lease; recovery refused `lease-missing` and the pre-existing
freeze was preserved until harness cleanup. All four roots proved both units
`not-found/inactive/dead` with empty member lists and no surviving fixture.

Exact remaining operation identities and artifact objects were:

```text
declared: target=ogc-rnam-freeze-target-20260824T165633Z-419815.service reader=ogc-rnam-freeze-reader-20260824T165633Z-419816.service PID/starttime=1419831/17184736 target-cgroup=30/98102 work=54/49946366 helper-status=1,error=declared-failure recovery-status=0,action=already-thawed recovery-file=54/49946371 lease=54/49946369/1226,32cd182e45fbe14fc514a7146d4e418c592e43b7228ea060e1255c704ba101f6 harness=54/49946372
forced: target=ogc-rnam-freeze-target-20260824T165639Z-419885.service reader=ogc-rnam-freeze-reader-20260824T165639Z-419886.service PID/starttime=1419891/17185372 target-cgroup=30/98226 work=54/49946374 reader-status=SIGKILL manager_recovery=confirmed recovery-status=0,action=thawed recovery-file=54/49946378 lease=54/49946377/1226,e6dd902ed785564ce16fed6d59473556fbe829c3a08c9c1a98d01f5e28c79718 harness=54/49946379
pre-frozen: target=ogc-rnam-freeze-target-20260824T165647Z-419955.service reader=ogc-rnam-freeze-reader-20260824T165647Z-419956.service PID/starttime=1419961/17186110 target-cgroup=30/98350 work=54/49946384 helper-status=1,error=pre-frozen recovery-status=1,error=lease-missing recovery-file=54/49946388 no-lease harness=54/49946389 prefrozen_preserved=true
success: recovery-file=54/49946362 harness=54/49946365 lease=54/49946359/1226,8abb6adea5bfb39afe4847197ba2fe82c54081b13174d7b7f3875961e2404290 snapshot=54/49946360/49,3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d
```

The preceding `final3-*` roots are retained superseded evidence because the
strict persisted-report/nested-identity validator and post-thaw lease
re-attestation were added afterward; only the `final4-*` roots above are
decisive for the current source identity.

Implementation/test evidence is pinned to
`tools/rnam_freeze_snapshot.py:1-1190`,
`scripts/rnam-freeze-thaw-recovery.py:1-24`,
`scripts/run-rnam-freeze-snapshot.sh:1-10`, and
`tests/test_rnam_freeze_snapshot.py:1-415`. Focused validation was 22/22;
full discovery was 241 collected (240 passed, one opt-in skip). The focused
adversarial additions execute real fail-closed branches for unit cgroup
path/device/inode substitution, target membership revalidation, recovery FD
substitution, and pre/post-thaw freezer state. This is
**Confirmed** transport
evidence only; no Skyrim launch, game heap read, `BSTHashMap` decode, map
event, or `largeReferenceMergeUnknown` change occurred. Reuse for
`BGSLargeRefData` is **Inference/Unknown**.

One throwaway setup attempt, `captures/private/rnam-freeze-final3-success-WN2Dqi`,
was intentionally not evidence: the command used the lexical `/home/luke`
alias while the delegated work-root policy permits the canonical
`/var/home/luke` project prefix, so it failed closed with `work-policy` before
launching a fixture. It is retained as failed/debug evidence; the decisive
success was rerun with the canonical absolute path above.

An isolated `/tmp/ogc-rnam-debug-prefrozen-GaOAwp` pre-frozen run was also
diagnostic-only: it reproduced the expected status-0 harness cleanup proof
while investigating one transient focused-test invocation failure. It is not
milestone evidence; the final focused rerun and full discovery both passed.

### Superseded pre-repair evidence

The following earlier run is retained as historical evidence only; it must not
be read as proof of the repaired implementation.

**Confirmed harmless host evidence:** The bounded harness was run three times
under user systemd `259 (259.8-1.fc44)` on kernel
`7.2.0-ogc4.1.fc44.x86_64`, with cgroup filesystem type `cgroup2fs`.
Preserved ignored evidence roots are
`captures/private/rnam-freeze-success-final2-QYHtZX`,
`captures/private/rnam-freeze-failure-final2-0T4WSa`, and
`captures/private/rnam-freeze-kill-final2-nQQ1NM`.

The normal command returned 0. Target
`ogc-rnam-freeze-target-20260824T153955Z-380703.service` had cgroup device
30/inode 83656, one member PID 1380707/starttime 16724950, and
`state_frozen={freeze:1,frozen:1,populated:1}`. Sibling reader
`ogc-rnam-freeze-reader-20260824T153955Z-380704.service` copied exactly 49
bytes, snapshot device 54/inode 49945648/size 49, SHA-256
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`. Helper
and post-service thaw evidence both reported `freeze=0,frozen=0,populated=1`;
the fixture resumed and both units became `not-found/inactive/dead`.

The declared post-freeze error returned harness status 0 with bounded
`status=1,error=declared-failure`, no snapshot, and thaw `0/0/1`. The forced
termination command SIGKILLed the reader after freeze; its manager-owned
`ExecStopPost` reported `manager_recovery=confirmed` and target thaw `0/0/1`.
No target/reader unit or fixture process survived.

This historical run is **Confirmed** transport evidence only for the then
superseded implementation; its old source ranges are intentionally not
current-file citations. No Skyrim launch, game heap read, `BSTHashMap` decode,
map event, or `largeReferenceMergeUnknown` change occurred. Reuse for
`BGSLargeRefData` is **Inference/Unknown**.

## 2026-08-24 - Confirmed base-master-aware Fixture A/B admission

**Confirmed runtime evidence:** The approved Fixture A command was run exactly
once and returned exit 0. Its capture
`captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01`
contains exactly one validator-accepted schema-1 admission event with
`status=blocked`, `reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `fixture-order-a`, WRLD
`05000800`, and hashes `executable_sha256=`
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`,
`address_library_sha256=`
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`, and
`target_input_sha256=`
`0b76a2079d4b952f0062840c936a8c00919d5badfaac15416e3a95d2330ad42c`.
The exact eight-plugin order is the five canonical masters, `MergeMaster.esm`,
`MergeSiblingA.esp`, and `MergeSiblingB.esp`; cells are `06000A08` at (5,0),
`07000A09` at (7,0), and `07000A0A` at (8,0), all with WRLD `05000800`.

Only after A passed, the approved Fixture B command was run exactly once and
returned exit 0. Its capture
`captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01`
contains exactly one validator-accepted event with the same runtime/phase/WRLD
and hashes `executable_sha256=`
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`,
`address_library_sha256=`
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`, and
`target_input_sha256=`
`19340ef2408f1b5bcc12fe5ea1edd09ae61ff0db1339f6bdca41e9f268a9c8bc`.
Its order is the same five, `MergeMaster.esm`, `MergeSiblingB.esp`,
`MergeSiblingA.esp`; cells are `07000A08` at (5,0), `06000A09` at (7,0),
and `06000A0A` at (8,0), all with WRLD `05000800`.

Both events were produced by the reviewed implementation/runtime package at
commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

The native admission gate accepted zero light plugins for both events. Each
capture contains `GrassOracle.log`, `admission.jsonl`, `Summary.json`, and an
empty `gamescope.log`; there is no refusal, map, ready, or forbidden evidence.
A's
unit `ogc-large-ref-merge-20260824T145755Z-1358459-22023.service` completed
`Result=success`, inactive/dead, empty cgroup, with 16.203 seconds wall,
13.473 seconds CPU, and 1.4G peak. Its retained root
`runtime/private/large-ref-merge-20260824T145755Z-1358467` is device 54/inode
49936548. B's unit
`ogc-large-ref-merge-20260824T145912Z-1360488-9462.service` likewise completed
success, inactive/dead, empty cgroup, with 16.304 seconds wall, 13.518 seconds
CPU, and 1.4G peak. Its retained root
`runtime/private/large-ref-merge-20260824T145912Z-1360496` is device 54/inode
49940885. Post-run process scans found no project-owned Skyrim/SKSE/Wine/
wineserver survivor. These admissions confirm order-dependent runtime FormID
identities, not RNAM/map traversal or grass generation; the next gate is a
synchronized RNAM map snapshot.

## 2026-08-24 - Fixture A/B case-binding hardening

**Confirmed static/synthetic evidence:** The isolated runner now attests the
requested fixture case as a closed tuple: A requires `fixture-order-a` and the
canonical five masters followed by `MergeMaster.esm`, `MergeSiblingA.esp`,
`MergeSiblingB.esp`; B requires the same base followed by the reversed sibling
order. It checks the matching runtime indices, local WRLD `00000800`, runtime
WRLD `05000800`, reversal flag, and synthetic plugin entries before the
manifest hash is used as `target_input_sha256`. A/B-swapped and corrupted
manifest regressions reject for both requested cases.

Native `InstallLargeReferenceRuntimeCapture` and `RunCapture` now bind case to
worldspace before listener registration or `BuildAdmissionPlan`: stock accepts
only `00037EDF`, while both fixtures accept only `05000800`. Crossed pairs
therefore fail at the environment/runtime identity gate. These are static and
synthetic protections, not live runtime evidence.

**Confirmed validation:** The combined focused admission/refusal/runtime suite
passes 51/51 after the added manifest and native gate regressions (the
admission module itself is 27/27). Full Python discovery passes 219 collected
(218 passed, one opt-in skip); Bash syntax, Python compileall, and
`git diff --check` also pass. Synthetic production parser A/B runs and the
offline Release, pinned-LZ4 Release, and Debug CTest matrices each pass 30/30.
The package rebuild passed with four
parallel jobs and produced DLL SHA-256
`888151abeed8bf8c8ed54059ce5810b7fffdbb52fc0c3745ff0eb3d1dab06ac4`
(1,374,720 bytes) and ZIP SHA-256
`abfded36e21405ef33b66281c4d754f39a05f162e9ce50b43534cdc6e02bb717`
(471,141 bytes). No Skyrim process, profile, modlist, or private capture was
accessed or created.

## 2026-08-24 - Fixture A load-order refusal

**Confirmed runtime evidence:** Exactly one separately approved Fixture A
command was run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-fixture-a-20260824T-retain01 a
```

It exited 3 after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB peak).
The runner and refusal validator accepted exactly one schema-1
`large-ref-merge-refusal` record with `case_id=fixture-order-a`, WRLD
`02000800`, reason `full-plugin-count-mismatch`, expected full-plugin count 5,
and observed count 8. No admission, map, ready, or forbidden event was
accepted. The private capture remains ignored/preserved.

The transient unit
`ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is
`not-found/inactive/dead`, `Result=success`, and has an empty `ControlGroup`.
The retained runtime root
`runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact;
read-only identity matched device 54/inode 49929013. No project-owned
Skyrim/SKSE/Wine/wineserver process survived. This establishes only a fixture
load-order/plugin-count refusal; it does not establish CELL identity, RNAM/map
stability, merge/attachment, collision, or generation semantics. At this
historical pre-live checkpoint, Fixture B was not run and the next decisive
experiment was a separately reviewed diagnosis of why the fixture load order
presents eight full plugins instead of five. The later approved A/B admissions
at the top of this log supersede that pending boundary for bounded admission
identity.

## 2026-08-24 - Base-master-aware Fixture A/B contract repair

**Confirmed static/synthetic evidence:** The retained failed-A refusal proves
only that the old five-plugin fixture plan rejected an observed count of eight;
it does not prove the exact order. The repaired plan therefore follows the
architectural decision to keep the five canonical masters visible and expects
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`,
`Dragonborn.esm`, `MergeMaster.esm`, then A/B sibling order, with zero light
plugins. The reviewed implementation is pinned to commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`), with source locations
`src/LargeReferenceRuntimeCapture.cpp:18-22,42-48,211-220,250-287,686-724,800-824`,
`tools/generate_large_ref_fixture.py:20-28,375-394`,
`tools/validate_large_ref_admission.py:109-120,173-220`,
`tools/validate_large_ref_refusal.py:27-35,65-67,158-196`, and
`scripts/run-oracle-large-ref-merge-isolated.sh:27-30,274-331,346-428`.
The earlier `0d9da086052aa9d944b88e9acbb4afefc9b3e6f0` revision is historical
baseline context only; it does not contain the reviewed implementation.
The runtime API surface remains pinned to CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESDataHandler.h:53-62,115-145`, which exposes loaded full/light
count and indexed-name APIs; these declarations do not prove engine loading.

**Inference/Hypothesis:** MergeMaster runtime index 5 yields WRLD `05000800`.
The expected A cells are `06000A08`, `07000A09`, `07000A0A`; B is
`07000A08`, `06000A09`, `06000A0A`, all at the listed coordinates in that
WRLD. Generator/parser/validator tests and both synthetic parser runs pass,
but no live Skyrim event was produced, so these identities remain unproven.
The pre-launch Plugins.txt readback attests the intended input only; the future
runtime admission event remains authoritative.

**Confirmed validation:** Focused Python 49/49; full discovery 217 collected
(216 passed, one opt-in skip); standard Release, pinned-LZ4 Release, and Debug
offline CTest 30/30 each; fixture parser A/B; Bash syntax, Python compileall,
and `git diff --check` passed. The package build used four jobs and produced
DLL SHA-256 `63544acf0dba43b4c6dfc058b2067f93e9aac1bedaa5dddd555a432529525927`
(1,374,720 bytes) and ZIP SHA-256
`cd9c5d19eebeb409b104f1d3e64e9cd93c06551682545802b029664ff58bb6c8`
(470,974 bytes). No Skyrim process, profile, modlist, or private capture was
accessed or created.

## 2026-08-24 - Confirmed stock admission and retained cleanup

**Confirmed runtime evidence:** Exactly one separately approved command was
run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-stock-20260824T-retain01 stock
```

It returned exit 0 in 16.133 seconds. The transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported 16.264
seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory. The private,
ignored capture contains exactly one validator-accepted schema-1
`large-ref-merge-admission` record: `status=blocked`,
`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the canonical five-plugin order at indices 0–4. No forbidden
map/ready event was accepted. Raw hashes remain in ignored capture evidence;
no proprietary payload was copied into tracked files.

The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` remains
intentionally retained after exact cleanup and retention finalization; the
read-only root identity matched device 54/inode 49924587. The unit was
`not-found/inactive/dead`, `Result=success`, with an empty `ControlGroup`, and
no scoped, Skyrim, SKSE, Wine, or wineserver process survived. This confirms
admission and exact cleanup/retention transport only. The blocked event and
empty `cells[]` do not establish RNAM/map stability, merge/filter/order,
attachment, grass generation, or compiler throughput. Fixture A/B remains the
next separately gated base-master-aware map-integration/validation milestone
and was not run.

## 2026-08-24 - Descriptor-bound runtime-root retention repair

**Confirmed preserved-run evidence:** The single authorized dummy attempt at
`ogc-large-ref-merge-20260824T123420Z-1234002-2470.service` returned status 1
after approximately 2.45 seconds with closed
`root-removal/root-removal-command/remove-command-failed`. Read-only checks
showed `LoadState=not-found`, inactive/dead, empty `ControlGroup`, and no
matching process. The preserved evidence root is
`/tmp/ogc-scope-probe-tjuc6zoq`; there was no retry. Because the service
suppressed the removal command's stderr, the exact cause of that historical
failure remains **Unknown**.

**Confirmed static repair:** Automatic runtime-root deletion is removed. The
lifecycle calls `observer_finalize_runtime_root_retained` after cleanup and a
fresh exact zero-process scan, validates root plus held FD/device/inode
identity, reports the canonical retained path, and performs no filesystem
mutation. This avoids the unprovable same-UID replacement race at a final
name-based `rmdir`; parent-owned garbage collection is a separate unsupported
boundary. Tests cover retained nested content/symlink sentinels,
identity/path substitution, missing/ambiguous roots, idempotence, and the
renamed `retain_status` marker field. No additional probe was run during this
implementation phase before the later approved probe documented above.

The retention boundary is intentionally separate from prefix-process
signaling: the scanner remains the only process-ownership termination path,
and retaining the root still requires the prior exact zero-process proof.

The opt-in harness now creates and holds the dummy runtime directory in the
parent, proves exact transient-unit collection (`not-found/inactive/dead` and
empty cgroup) after every normal client completion, and re-attests retained
root type, device/inode, and sentinel content before status 0. Synthetic
coverage includes malformed/active units, manager query errors,
replacement/symlink roots, and intermediate aliases. At that earlier
implementation checkpoint the real probe had not yet been rerun; the later
approved retained-root result is documented above.

The parent-generated unit identity is now the sole cleanup authority: the
child publishes it exclusively, timeout handling stops it only after exact
publication matches, and normal completion queries that expected value rather
than trusting a file-provided name. The validation marker is compared against
the same exact value. Synthetic wrong-but-valid unit replacement is rejected.

**Confirmed retained-root probe:** Exactly one approved command was run:
`OGC_REAL_SCOPE_PROBE=1 python3 -m unittest
tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe -v`.
It passed first try (unittest 2.468 seconds; tool 2.396 seconds) under unit
`ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service`. The exact
diagnostic was schema 1, event `ogc-large-ref-merge-scope-probe`, status 0,
phase `complete`, stage `none`, reason `none`; the validation marker named the
same unit and said `root-retained=yes`. Read-only state was
`not-found/inactive/dead`, `Result=success`, with an empty cgroup and no
surviving scoped process. The retained root is
`/tmp/ogc-scope-probe-iuzfg5yc`; its dummy runtime/evidence tree remains in
place by design. This confirms only harmless exact cleanup, collection, and
retention transport; Proton, Skyrim, stock-plugin, and map behavior remain
unestablished.

Current validation after this repair: cleanup-evidence 13/13; combined focused
106 tests (105 passed, one opt-in skip); full discovery 216 tests (215 passed,
one opt-in skip). Scanner/lifecycle/prefix-cleanup shell suites, compileall,
Bash syntax, and `git diff --check` passed.

During diagnosis I accidentally removed and recreated only the empty
`dummy-runtime` subtree inside `/tmp/ogc-scope-probe-tjuc6zoq`; the parent and
other evidence files were untouched, but that preserved root is no longer
pristine filesystem-state evidence. The historical exact removal cause remains
**Unknown**; missing Homebrew `cmake` is only an **Inference** from earlier
environment inspection.

## 2026-08-24 - Bounded capture-helper refusal protocol

**Confirmed controlled-run boundary:** One dummy scope run under
`ogc-large-ref-merge-20260824T115250Z-1192414-4718.service` returned status 1
after approximately 2.189 seconds at
`cleanup-prefix-scan/scan-failed`. The authenticated detail was
`status=2`, `descriptor-bound scanner capture failed`. The unit was collected,
no matching process remained, and `/tmp/ogc-scope-probe-ft927p9y` remains
preserved. A safe anonymous-open check on the earlier preserved filesystem
confirmed regular `O_TMPFILE`/`nlink=0` capability there; the precise helper
failure remains **Unknown**. No additional helper-diagnostic probe was run
for that historical repair checkpoint.

**Confirmed static repair:** `tools/capture_observer_prefix_scan.py` emits
only a bounded single-line ASCII/backslash-escaped `error_size`/hex refusal
protocol for caught capture errors; it never forwards raw exception text to
stderr. The lifecycle reads it from a named direct-child coprocess, preserves
the terminating newline, performs a second EOF check, and accepts a nonzero
helper only when that protocol is exact, canonical, bounded, nonempty,
hex/byte-count consistent, and allowed-ASCII. Malformed, extra-record,
non-ASCII, or oversize records remain generic fail-closed errors. Success
protocol behavior is unchanged. Synthetic coverage includes non-ASCII
backslash escaping, newline/control/path text, all caught exception classes,
oversize, leading-zero fields, and malformed/duplicate/trailing records.
Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
passed, one opt-in skip), 110 combined focused tests (109 passed, one opt-in
skip), and 208 full Python tests (207 passed, one opt-in skip).

## 2026-08-24 - Authenticated scoped capture-helper membership

**Confirmed controlled-run boundary:** One dummy scope run under
`ogc-large-ref-merge-20260824T112433Z-1169017-28712.service` returned status 1
after approximately 2.210 seconds with
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Authenticated detail was
`status=3` with
`observer prefix scan refused: /proc/1169127/environ has no scoped prefix identity`.
Read-only checks showed the unit was collected (`not-found/inactive/dead`,
empty cgroup), no matching process remained, and the preserved root was
`/tmp/ogc-scope-probe-4bk4b8h7`. The capture-helper attribution is an
**Inference** from the new descriptor helper; the historical 2.176-second
scanner cause remains **Unknown**. No additional membership-diagnostic probe
was run for that historical repair checkpoint.

**Confirmed static repair:** `scripts/observer-prefix-process-scan.py` now
accepts a helper identity only in scoped scan mode and validates its exact
PID/starttime, expected UID, held-cgroup membership, and direct parentage to
the authenticated runner PID/starttime. The capture helper derives and
revalidates its own identity before spawning the scanner, then passes the
pair; the scanner additionally proves it is the helper's direct child before
the census. Verify/signal paths reject helper-trust arguments; an unrelated
environment-less cgroup member still fails closed. Focused coverage is in
  `tests/test_observer_cgroup_scope.py` and scanner children still receive only
  the cgroup FD. The counts in this historical membership entry predate the
  coprocess framing repair; current counts are recorded above.

## 2026-08-24 - Dummy scope harness runtime-directory capability repair

**Confirmed controlled-run boundary:** One dummy scope run under
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service` returned status 1
after 2.156 seconds with the closed cleanup event
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Its authenticated scanner
detail was `status=2` with the reason `descriptor-bound runtime directory
identity is missing`. Read-only checks showed the unit was collected
(`not-found/inactive/dead`, empty cgroup), no matching process remained, and
the preserved test root was `/tmp/ogc-scope-probe-vexk6tce`. This is a
confirmed opt-in harness omission, not a scanner or game-runtime conclusion;
no additional probe was run for that historical repair checkpoint.

**Confirmed static repair:** After dummy setup, the opt-in harness now opens
the runtime directory, records device/inode identity, registers both the
authenticated cgroup and runtime descriptors with the lifecycle close list,
exports runtime identity, and launches its tracked child only through
`observer_close_sensitive_fds_in_child`. The parent retains both descriptors;
the trusted capture helper receives its explicit runtime/cgroup inputs, while
the scanner child receives only cgroup. `tests/test_observer_cgroup_scope.py`
covers the ordering, parent retention, external-child absence, and scanner
capability boundary. The source-order assertion is at
`tests/test_observer_cgroup_scope.py:709-725`, the behavioral descriptor
boundary is at `tests/test_observer_cgroup_scope.py:1001-1040`, and the
generated opt-in child path is at `tests/test_observer_cgroup_scope.py:1720-1737`.
At that earlier implementation checkpoint no real probe had yet been run; the
later approved retained-root result is documented above.

## 2026-08-24 - Descriptor-bound scanner output and authenticated detail

**Confirmed implementation:**
`tools/capture_observer_prefix_scan.py:1-476` creates the scanner capture as
an anonymous `O_TMPFILE` relative to the held runtime-directory FD, checks
unlinked regular-file/device/inode identity, and bounds scanner output to
65,536+1 bytes before exact held-FD readback. The lifecycle
`scripts/observer-process-lifecycle.sh:190-360` requires that FD identity and
has no pathname-based capture fallback. Missing identity fails closed.
Scanner child execution uses `close_fds=True`, passing only the authenticated
cgroup FD in scoped mode and none in unscoped mode; the helper retains the
held runtime FD only for its own anonymous capture.

The exact-prefix shell suite uses a bounded synthetic `/proc` view for owned
test processes, so unrelated host metadata cannot affect its deterministic
cleanup assertions. A held runtime-directory FD remains required in every
scan path.

**Confirmed synthetic evidence:**
`tests/test_observer_cgroup_scope.py:720-1100,1410-1450` covers held-FD
success, runtime-path replacement, unsupported/nonregular anonymous capture,
missing-FD refusal, trailing-newline and scanner-status limits, scoped cgroup
FD routing, and direct scanner-child reap. The previous authenticated
scanner-detail marker and byte-cap tests remain in the same suite. No probe or
runtime was launched for this synthetic boundary; the later approved harmless
retained-root probe is documented above.

**Confirmed validation hygiene:** A stale chain from an earlier incorrect
`bash tests/test_observer_prefix_process_scan.py` invocation was verified as
the project test command and its ImageMagick `import` child, not Wine/Proton
or a runtime descendant. Only that exact parent/child chain was terminated;
the intended `python3 tests/test_observer_prefix_process_scan.py` invocation
then passed 15/15. This is test-process cleanup evidence, not a Wine leak or
runtime observation.

## 2026-08-24 - Scope-probe failure evidence and diagnostic-preserving harness

**Confirmed runtime evidence:** Exactly one command ran at 2026-08-24
04:00:46 CDT:
`OGC_REAL_SCOPE_PROBE=1 python3 -m unittest
tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe -v`.
The transient unit was
`ogc-large-ref-merge-20260824T090046Z-1086123-10274.service`; it returned
status 1 in 2.177 seconds. Unittest stderr was empty. Journal evidence only
showed start, started, main exited status 1, and failed. Read-only postchecks
confirmed collection, no matching process, and no surviving temporary
artifact. This was a harmless dummy probe, not Proton/Skyrim evidence.

**Evidence limitation:** The failure stage is **Unknown**. The pre-repair test
asserted subprocess success before reading its test-owned diagnostic, and the
`TemporaryDirectory` cleanup erased that file when the assertion surfaced.
The result does not establish cleanup success or failure cause and was not
retried.

**Confirmed static repair:** The opt-in child now installs its EXIT diagnostic
immediately after entering the inner service and before sourcing helpers or
scope validation. The outer bootstrap path has no diagnostic trap and cannot
overwrite the inner record. The parent reads bounded no-follow regular-file
data with identity reattestation and strictly parses it before checking
subprocess status or leaving the temporary-directory context. Missing output
remains an explicit Unknown outer-bootstrap-versus-inner-writer boundary; it
is not synthesized as a bootstrap event. Phase/stage pairs are correlated.
Synthetic coverage includes scope-validation, cleanup, runtime-retain,
malformed/missing, replacement/oversize/nonregular, complete records, and
bounded exact-unit timeout cleanup. At that earlier repair checkpoint no real
probe had yet been run; the later approved retained-root result is documented
above.

**Confirmed separate prelaunch failure:** A later approved invocation failed
in 0.001 seconds before `Popen` could start anything because the harness passed
unsupported `capture_output` to `subprocess.Popen`. Read-only checks found no
child, transient unit, or process; the preserved `/tmp/ogc-scope-probe-zcsv2frg`
root contains only prelaunch artifacts and remains intentionally retained.
This is not runtime or cleanup evidence. The harness now uses explicit pipe
kwargs with a mocked regression; the corrected opt-in probe was subsequently
run under separate approval and is documented in the latest repair section.

**Confirmed separate dummy cleanup evidence:** One later approved experiment
reached the inner cleanup path under unit
`ogc-large-ref-merge-20260824T095316Z-1121275-8032.service` and returned status
1 after 2.176 seconds. Its closed diagnostic was exactly
`phase=runner-cleanup, stage=cleanup-prefix-scan, reason=scan-failed`; stderr
was empty. Read-only checks proved `LoadState=not-found`, inactive/dead state,
empty cgroup, and no remaining matching process. The preserved
`/tmp/ogc-scope-probe-e70zeezu` root contains only the test diagnostics and
dummy runtime. The precise scanner cause remains Unknown; this is not runtime
map evidence.

## 2026-08-24 - Cleanup ordering and external-FD capability repair

**Confirmed implementation:** `scripts/observer-process-lifecycle.sh:1-1277`
now reaps only tracked direct children already proven gone/zombie, using the
captured starttime and existing safe-reap boundary, before each exact prefix
scan. Live children are left for exact-prefix scanner ownership; changed or
unreadable identities fail closed. This prevents a just-signaled tracked
zombie with missing environment metadata from poisoning the final scan without
weakening arbitrary-process scanner rules.

**Confirmed capability boundary:** The runner registers a capped, unique list
of held directory FDs after each open and closes only those numeric FDs in
external tagged helpers, wineserver helpers, and the Gamescope/launcher child
immediately before exec. The trusted registry Python retains only its required
descriptor inputs; its Proton subprocesses explicitly use
`close_fds=True, pass_fds=()`. `tests/test_observer_cleanup_evidence.py:1-287`
proves a child cannot see a registered FD while its parent retains it and
checks the external-launch source contract.

**Confirmed schema repair:**
`tools/write_observer_cleanup_failure.py:1-225` now validates exact
`ALLOWED_REASONS_BY_STAGE` pairs; cross-stage reason combinations fail closed.

**Probe status:** The opt-in real cgroup probe was redesigned but deliberately
not executed in this repair turn. Its previous status-1 result remains
preserved evidence; the suspected zombie ordering cause is an **Inference**
until a separately approved probe with diagnostics passes. No runtime,
Proton, Skyrim, preserved-root removal, or unrelated process action occurred.

## 2026-08-24 - 0.3.67 cleanup-stage evidence checkpoint

**Confirmed implementation:** `scripts/observer-process-lifecycle.sh:650-783`
now records the first closed cleanup/runtime-retain stage and reason. The
runner's EXIT path at `scripts/run-oracle-large-ref-merge-isolated.sh:176-230`
reports that closed code and, only after a semantic admission succeeds but
cleanup/runtime retention fails, invokes
`tools/write_observer_cleanup_failure.py:1-225`. The marker uses the held
capture directory descriptor, exclusive no-follow creation, fsync, complete
readback, and directory-entry/held-directory identity re-attestation.

**Confirmed synthetic evidence:**
`tests/test_observer_cleanup_evidence.py:1-287` supplied the deterministic
marker, zombie-before-scan ordering, parent-retained/child-closed FD, and
preexisting-object/unlink/replacement/symlink coverage. That pre-coprocess
checkpoint collected 109 tests (108 passed, one opt-in skip); current
post-repair counts are recorded in the latest section. No package rebuild was
needed:
only shell/Python/tests/docs changed, so the existing 0.3.67 DLL/package
hashes remain the prior source-build attestations.

**Historical host-probe boundary:** One opt-in
`test_real_bootstrap_validate_and_hold_probe` invocation in this earlier
checkpoint created a temporary
non-Proton dummy child under one transient user-systemd service. It returned
status 1 with no captured stderr diagnostic, so it did not prove the complete
exact-env scan/cleanup/runtime-retain success path and was not retried. Read-only
post-checks found no matching transient unit/process. This does not classify
the prior stock admission run's status-1 cleanup failure; its runtime root
remains preserved and no runtime/modlist/fixture action followed.

## 2026-08-24 - 0.3.67 canonical stock-master contract

**Confirmed implementation:** The stock admission plan now requires five
exact full-plugin entries at indices 0 through 4:
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm`, plus zero loaded light mods. The admission validator and
stock `Plugins.txt` use the same sequence. Fixture A/B now uses the repaired
eight-plugin order (the same five masters plus `MergeMaster.esm` and the
ordered siblings), zero lights, and expected WRLD `05000800`; runtime
sibling-index recomputation remains explicitly gated to fixture cases and is
unproven until a live event.

**Evidence status before runtime:** The prior controlled refusal established a
loaded full plugin count of five, but not the names/order. The canonical
mapping was an **Inference/Hypothesis** before the separately approved runs
recorded below. The runner's
`target_input_sha256` remains the Skyrim.esm attestation only; it does not
attest all five base-master files. No runtime was launched for this
implementation milestone.

**Verification:** Focused admission/refusal/runtime-capture tests passed 47/47;
full Python discovery passed 167 tests (166 passed, one opt-in skip). Offline
Release, pinned-LZ4 Release, and Debug CTest matrices each passed 30/30. The
capped Windows package build used the four-job environment and
`cmake --build /work/build --target package_mod --parallel 4`; the fresh DLL
is 1,374,208 bytes with SHA-256
`c4be02371b1d1770153a2df3cf8dc2be1b2cef225f12dbd182f5fb9ea9a1a804` and the
0.3.67 package is 470,868 bytes with SHA-256
`a71ab08c8256eb75c0d4a0b456fbb935118c6a0493fd37fef051fd57c6a1f6f3`.
Shell syntax, compileall, focused lifecycle suites, and diff-check also
passed. These are source/build tests only; no runtime was launched.

**Earlier Confirmed runtime result:** One separately approved stock command,
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-fivebase01 stock`,
returned status 1 after 16 seconds. The preserved capture contains exactly one
validator-accepted `large-ref-merge-admission` record with status `blocked`,
reason `map-stability-unproven`, runtime `1.6.1170.0`, WRLD `00037EDF`, and
plugins at indices 0–4 equal to the canonical five. `admission.jsonl` SHA-256
is `a2a5e8d4a98b40abdeae2c529cdf66461d680a85d6e9324302de1f48bfa0ec75` and
`Summary.json` SHA-256 is
`7d65048b213f0b18fbae54b5d1b4fada0909b0206d1579d9fded10287972b3cf`.
The historical runtime root
`runtime/private/large-ref-merge-20260824T075628Z-1061771` remains preserved
because exact-prefix cleanup did not prove zero ownership. Registry setup
produced an exact installed-path row; its diagnostic SHA-256 is
`ceb204d3d4a6d43ba2546785522de5cb81d44467a8ef1b06ca9590af8e76d301`.
This confirms the stock five-plugin admission mapping only; it does not prove
map stability or any merge/attachment behavior. A later status-0 run with
retained-root finalization is recorded in the latest research entry; no
fixture run followed either stock attempt.

## 2026-08-24 - 0.3.66 controlled stock refusal run

**Confirmed runtime evidence:** Exactly one approved command was executed:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-refusal01 stock`. It
returned status 3 in 15 seconds. The runner found and the separate refusal
validator accepted exactly one `large-ref-merge-refusal` record with reason
`full-plugin-count-mismatch`, expected full-plugin count 2 and observed count
5. The record attests runtime `1.6.1170.0`, case `stock-solitude`, and WRLD
`00037EDF`; no admission, map, ready, or forbidden event was present.

The private capture preserved one normalized refusal and a deterministic valid
`RefusalSummary.json`; the successful `Summary.json` was absent. The exact
runtime root `runtime/private/large-ref-merge-20260824T073553Z-1049714` remains
preserved with raw GrassOracle/Gamescope, registry, and SKSE diagnostics. The
transient service was collected and the post-run audit found no project-owned
runtime process. This confirms the plugin-count refusal gate and observability
only. Five-plugin load-order identity, later gates, live map stability,
merge/filter/order, attachment, collision, and generation remain Unknown; no
fixture run was attempted. The smallest next experiment is a separately
approved load-order identity diagnosis.

## 2026-08-24 - 0.3.66 structured kDataLoaded refusal diagnostic

**Confirmed implementation:** `src/LargeReferenceRuntimeCapture.cpp:1-820` now
returns a bounded `ValidationFailure` from each normal pre-map gate and emits
one separate schema-1 `large-ref-merge-refusal` record at info level. The
closed reasons distinguish runtime/environment identity, data-handler and
plugin count/entry/name/index gates, WRLD/CELL availability/readability/form
identity, and large-reference storage readability. A refusal includes the full
runtime/hash/case/worldspace attestation only after those values have passed
their own checks; an `environment-runtime-identity` refusal must omit every
identity field, while every other structured reason requires the complete
identity set. Allocation and unknown-exception paths are literal fallback-only
diagnostics, not structured refusal reasons. The map-stability gate still emits only
the existing blocked admission event and does not call the refusal emitter.

**Confirmed validator/runner boundary:**
`tools/validate_large_ref_refusal.py:1-286` accepts exactly one prefixed or held-FD
refusal record, schema 1, exact keys/types, closed reason/detail combinations,
bounded count/index values, and expected identities. It rejects admission,
ready/map/capture content, duplicate/mixed events, booleans as integers, and
unknown fields. `tests/test_large_ref_refusal.py:1-389` covers these cases,
including valid deterministic summary JSON and unlink/replacement rejection.
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` validates a
refusal with the separate tool, writes only `refusal.jsonl` plus deterministic
valid non-success `RefusalSummary.json`, re-attests both held objects after
summary creation, preserves raw diagnostics, and returns
status 3 instead of waiting for the outer polling cap. This path does not
create the admission `Summary.json` and does not promote a refusal to map
evidence.

**Confirmed safety boundary:** `RunCapture`/listener installation remain
`noexcept`; allocation/unknown exception paths use only the existing literal
`OutputDebugStringA` fallback. Structured logger construction is confined to
the normal caught path. No Skyrim/Proton runtime was launched for this source
and test milestone; the prior no-event stock result remains launcher/plugin-
start evidence and is not retroactively classified as a refusal.

**Confirmed verification:** Focused refusal/admission/runtime-capture coverage
passed 45/45; full Python discovery passed 165 tests (164 passed and one
opt-in skip); offline Release, pinned-LZ4 Release, and Debug CTest matrices
each passed 30/30; compileall, tracked shell syntax, and diff-check passed.
The capped Windows Release package build produced the fresh 0.3.66 artifacts
recorded in `docs/build-report.md`. An existing BUILD_TESTING Windows cache
could not compile its tests because its imported configuration lacked the C++
standard include path; a fresh pinned-toolchain BUILD_TESTING configure then
compiled all 34 Windows targets, including hook/observer and fixture test
executables. Cross-built PE tests were not executed on Linux. The changed
plugin/package target compiled and linked successfully. No runtime was
launched.

## 2026-08-24 - Scoped transient launcher ownership boundary

**Confirmed implementation:** Before any capture/runtime directory creation or
Proton invocation, `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`
re-execs through a unique user-systemd transient exec service. On the pinned
systemd host, `--scope --wait` is rejected as an invalid combination; the
tested equivalent is `--service-type=exec --wait --collect` with
`KillMode=control-group` and a finite stop timeout. The inner process proves a
single unified cgroup at the exact generated unit path below the current
user's `app.slice`; malformed, nested, Steam/Faugus/terminal, or unavailable
manager state fails before Proton. The cgroup validator and component-safe
held-directory path are in `scripts/observer-cgroup-scope.py:1-171` and
`scripts/observer-cgroup-scope.sh:1-103`.

**Confirmed cleanup boundary:** The runner holds the cgroup directory's
device/inode and passes its descriptor identity to
`scripts/observer-process-lifecycle.sh:1-1277` and
`scripts/observer-prefix-process-scan.py:1-843`. Scoped scan/verify/signal
enumerates only bounded unique PIDs from the held `cgroup.procs`, proves
membership before and after pidfd opening and exact UID/starttime/two-variable
prefix identity, and signals only through the already-held pidfd. Global
scanner behavior remains available to legacy runners; scoped mode has no
external-partial heuristic and treats inside-cgroup foreign-UID,
malformed/partial data as an error. Prefix initialization and registry setup use
finite tagged-helper
observation; timeout leaves exact evidence/root state for scanner cleanup.

**Confirmed synthetic evidence:** `tests/test_observer_cgroup_scope.py:1-2651`
proves outside-cgroup unreadable processes are not inspected, inside-cgroup
missing/partial/foreign-UID identity and membership migration fail closed, bounded
short-read accumulation, unit/path validation, inherited-scope rejection,
timeout-helper suppression, and bootstrap ordering. The one opt-in host probe
returned status 1 without preserving its test-owned marker because the
pre-repair parent asserted before reading it; the failure stage remains
Unknown and no additional probe was run for that historical repair checkpoint.
No Skyrim/fixture runtime was launched,
no preserved root was removed, and no unrelated process was signaled. The
previous no-game result remains a no-admission/launcher-start unknown; this
checkpoint does not promote it to runtime evidence.

The pre-coprocess full Python discovery collected 207 tests (206 passed, one
opt-in real-probe skip); at that pre-probe checkpoint the redesigned transient
cgroup probe had not yet been rerun after diagnostic repair. An earlier
non-runtime discovery attempt initially had one
existing deadline-sensitive ownership-test error; its immediate rerun passed
190 tests (189 passed, one opt-in skip). That is separate from the
2.177-second real probe, whose stage remains Unknown and is not classified as
deadline-sensitive.

**Confirmed timeout-proof repair:** The test-only service cleanup accepts
`is-active` rc=4 only when a successful exact multi-property query returns the
allowlisted collected state (`LoadState=not-found`, inactive/dead, empty
cgroup), followed by an exact load-state query. Delayed collection is
boundedly retried; transport, manager, malformed, and unexpected-state results
fail closed. The direct `systemd-run` client is independently reaped with
bounded communicate/terminate/kill steps. Client termination is not treated
as proof of service collection.
Existing global
collision-prefix cleanup remains intentionally fail-closed; its host-side
real-`/proc` test can be blocked by an unrelated unreadable process metadata
entry, and no process action is permitted to bypass that boundary. The scoped
runner does not inspect such outside-cgroup entries.

## 2026-08-24 - 0.3.65 admission-only runtime proof

**Confirmed implementation:** `src/LargeReferenceRuntimeCapture.cpp:1-820`
still refuses every live `BGSLargeRefData`/`BSTHashMap` traversal. After exact
runtime/hash/WRLD validation it now verifies loaded plugin identities and
indices through the pinned CommonLib data-handler APIs and requires zero loaded
light mods. The historical 0.3.65 stock assumption was exactly Skyrim.esm and
Update.esm; 0.3.67 supersedes it with the canonical five-master hypothesis.
Fixture A/B requires the repaired exact eight-plugin order: five canonical
masters plus `MergeMaster.esm` and the ordered sibling pair, with zero lights
and expected WRLD `05000800`; these fixture identities remain unproven until a
live admission event.
Fixture admission derives order-specific runtime IDs for all three
sibling-created exterior cells and validates XCLC coordinates and worldspace
provenance only after full object/runtime-data/exterior-pointer readability
checks.

**Confirmed schema boundary:** A separate
`large-ref-merge-admission` event is emitted only on the validated path with
`status=blocked`, `reason=map-stability-unproven`, runtime/case/worldspace,
hash identities including runner-attested `target_input_sha256`, and
fixture-cell identities. It has no `maps`
field. `tools/validate_large_ref_admission.py:1-347` and
`tests/test_large_ref_admission.py:1-1028` reject duplicate/multiple events,
ready/map events, wrong case/order/hash/worldspace, and malformed fixture
cells. The event is admission evidence only; map stability, merge, attachment,
collision membership, and generation remain **Unknown**.

**Confirmed harness-parity repair:** The admission runner now validates the
explicit Steam client root (default
`/var/home/luke/.local/share/Steam`), holds its device/inode identity, and
passes `STEAM_COMPAT_CLIENT_INSTALL_PATH` with that root to every Proton call.
The selected Proton root and both binaries are separately real-file and hash
checked. After fresh-prefix containment and process-ownership scope proof, a
descriptor-confined `reg.exe add` sets the dedicated prefix's Skyrim
`installed path` to the Windows overlay and a bounded `reg.exe query`
readback must contain that exact path before Gamescope launch. The normal
Steam Skyrim compatdata path is only overlap-guard scope and is never a write
target. Readback parses exactly one value row named `installed path` with type
`REG_SZ`; value name, type, and payload are compared case-sensitively, with no
traversal, prefix/suffix, duplicate, or alternate-case payload accepted.
Focused source/behavior tests cover client-root propagation, registry ordering,
confined output, exact-row parsing, and add-failure short-circuit. The divergence from
the previously used admission harness is **Confirmed** by source comparison;
whether it caused the prior no-event result remains **Unknown** and is not
claimed.

**Confirmed registry observability repair:**
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` now creates exact
constant bytes for `query-installed-path.cmd` under the held
`C:\ogc-registry` directory and invokes it through
`cmd.exe /d /s /c call`. The script preserves the full key/value operands and
redirects both streams to the fixed `C:\ogc-registry\installed-path-query.txt`
path; the expected overlay is not interpolated into Windows command text. The
Unix side opens all prefix components with `O_DIRECTORY|O_NOFOLLOW`, holds the
pre-created script/output objects, validates their device/inode/regular-file/
size/content state, decodes and checks one exact case-sensitive row, then
copies only validated bytes to the held runtime diagnostic. Outer Proton
stdout/stderr is not parsed. Focused behavior tests in
`tests/test_large_ref_admission.py:1-1028` cover UTF-16 success, fixed argv and
script bytes, query nonzero, preexisting script symlink, missing output,
symlink replacement, malformed rows, and path mismatch.

**Confirmed cleanup-classification narrowing:**
`scripts/observer-prefix-process-scan.py:1-843` still requires exact normalized
`WINEPREFIX` plus `STEAM_COMPAT_DATA_PATH` before any signal and still uses
pidfd-only dispatch. It now ignores a single normalized ownership variable
only when the process is clearly non-Wine, its cwd is definitely outside the
owned runtime, and that value is outside the runtime. Likely-Wine, runtime-cwd,
in-scope, malformed, unreadable, duplicate, and uncertain metadata remain
fail-closed. Synthetic coverage is
`tests/test_observer_prefix_process_scan.py:1-348`; admission coverage is
`tests/test_large_ref_admission.py:1-1028`.

**Confirmed host cleanup boundary:** A read-only scan of the already-preserved
failed stock root still refused cleanup on unrelated unreadable
`/proc/3089/environ` and returned status 3. No process was signaled or removed.
This is the intended fail-closed unreadable-metadata behavior; the new
external-partial exemption is established only by deterministic synthetic
fixtures, and no runtime causality is claimed.

**Confirmed runner boundary:**
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` polls the exact fresh
prefix for one validated admission while the launcher is still active. It then
uses the existing bounded pidfd cleanup state machine rather than waiting for
Skyrim to exit naturally. Stock is the only first runtime candidate; A/B is
gated on stock event and cleanup success.

**Confirmed runtime outcome (inconclusive launch/plugin-start evidence):** The
approved effective command was
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-runtime-final stock`.
It returned status 1 and produced no admission event: the preserved capture
has no `admission.jsonl`, `Summary.json`, or `GrassOracle.log`; the preserved
root's `skse64.log` is empty and `skse64_loader.log` reaches only
`launching`. Exact-prefix cleanup refused an ambiguous process identity while
scanning `/proc`, so the root and capture were retained. An unrelated
Faugus/Proton process and Proton `wineserver`/`winedevice` processes were
observed and left untouched. No fixture A/B run was started. A prior
polling-error defect had invoked the non-executable validator and reported
`Permission denied`, but the current runner uses `python3` and propagates
extraction/validation failures. The later parity-gated attempt is recorded
below; runtime admission therefore remains **Unknown**.

**Confirmed output binding repair:** The poll keeps the newly-created
`admission.jsonl` descriptor open and passes it to
`tools/validate_large_ref_admission.py` via `--admission-fd`; the validator
reads that object directly rather than reopening the pathname. The poll
re-attests the directory entry's device/inode before and after exclusive
summary creation. An adversarial unlink test rejects the run and creates no
summary; this output-binding repair itself required no runtime launch.

**Confirmed fresh parity-gated outcome:** Exactly one new stock command was
run after the Steam-client/registry parity repair:
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T044924Z-parity stock`.
It returned status 1 during dedicated-prefix registry setup, before
Gamescope/Skyrim launch. The preserved bounded registry output contained only
Proton diagnostic text and no accepted exact `installed path` row. No admission,
map, ready, or game log event was emitted. Exact-prefix cleanup refused
ambiguous process metadata (`/proc/954022/environ`), so the exact fresh root
`runtime/private/large-ref-merge-20260824T044924Z-969631` and capture remain
preserved. This is **Confirmed** harness failure and **Unknown** as to its
relation to the earlier no-event attempt; it is not evidence about Skyrim
plugin admission. No fixture A/B run or retry was made.

**Confirmed single approved current-run outcome:** The exactly-once command
was
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-approved01 stock`.
It returned status 1 after dedicated-prefix setup, before any validated
Gamescope/Skyrim launch. The capture has only an empty `proton-logs`
directory; there is no `admission.jsonl`, `Summary.json`, `GrassOracle.log`,
`skse64.log`, or `gamescope.log`. The preserved runtime root is
`runtime/private/large-ref-merge-20260824T061012Z-1010861`; its only bounded
registry query artifact is 25 bytes with SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`, and it
decodes as `reg: Invalid system key.\r\n`. That direct Windows-side
diagnostic is **Confirmed**; the precise cmd/Wine parsing mechanism remains
**Unknown**. No accepted registry row exists. The run therefore establishes a
pre-launch registry/readback failure boundary only; it does not establish
plugin admission, map stability, or any map/merge behavior. No retry or
fixture A/B run was made. The transient observer unit was collected and a
read-only post-run process audit found no matching project-owned
Skyrim/Proton/Wine process; the preserved root was not removed.

**Confirmed fixed-batch stock outcome:** Exactly one new command was run with
default runner settings:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-registrycmd01 stock`.
It returned status 1 after the default 1200-tick admission poll in
1,229.559 seconds. The descriptor-created
`query-installed-path.cmd` was 187 bytes with SHA-256
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`. Its
253-byte query output and copied `registry-installed-path.txt` matched with
SHA-256 `4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558`;
the bytes decoded to exactly one `installed path`/`REG_SZ` row whose payload
matched the expected overlay. This is **Confirmed** evidence that the fixed
registry setup cleared. The launch then produced bounded SKSE, GrassOracle,
and Gamescope logs but no admission or summary output; no validator result
exists because no admission record was extracted. The runtime root
`runtime/private/large-ref-merge-20260824T062951Z-1019787` and capture
`captures/private/large-ref-admission-stock-20260824T-registrycmd01` remain
preserved. No fixture/retry or map evidence was obtained; no matching
project-owned process or transient unit remained in the read-only audit.

## 2026-08-23 - 0.3.64 WRLD RNAM runtime-map capture implementation

**Confirmed synthetic contract:** `offline/src/LargeReferenceRuntimeCapture.cpp:1-413`
serializes three bounded map views with both raw iteration order and canonical
sorted content. It rejects identity mismatch, unreadable entries, impossible
duplicate keys, non-contiguous iteration, cap overflow, malformed hashes, and
oversized output before publishing JSON. The phase label is explicitly
`kDataLoaded-read-only-before-cell-attachment`; it records the intended mode
boundary, not proof of engine-wide attachment timing.

**Confirmed runtime admission boundary:** `src/LargeReferenceRuntimeCapture.cpp:448-583`
validates module/runtime/worldspace identity and the complete WRLD object before
any member access, then returns the allocation-safe
`map-stability-unproven` refusal. No live `BSTHashMap` iterator is used: current
source evidence does not prove node lifetime or kDataLoaded thread ownership.
The runtime environment hash fields are shape-validated only; source and
overlay hashes are attested by the isolated runner, not computed by the plugin.
Failure paths use only preselected literals and `OutputDebugStringA`.

**Confirmed fixture/parser contract:** `tools/generate_large_ref_fixture.py:1-459`
generates byte-deterministic TES4/WRLD/CELL/REFR records for seven cases and
two legal sibling load orders, with top-level STAT/WRLD type-0 groups, type-1
world children, type-4/5 exterior blocks, CELL followed by sibling type-6
children, XCLC coordinates, and persistent/temporary type-8/9 reference
groups. Sibling WRLD overrides use raw master-slot ID `00000800` and resolve to
`MergeMaster.esm`; newly-created sibling CELLs use their current-plugin slots.
`offline/tests/LargeReferenceFixtureParserTests.cpp:1-314` re-parses every
generated plugin through the production PluginScanner, TES4 decoder,
FormIdResolver, and winning-record resolver for both A/B orders. The
independent hierarchy validator at
`tests/test_large_ref_runtime_capture.py:24-225` checks labels, nesting,
XCLC-derived group coordinates, TES4 HEDR/master fields, and WRLD DATA. The
generator's pre-write bounds walker is not the semantic legality oracle, and
engine acceptance remains Unknown.

**Confirmed pinned schema evidence:** Mutagen commit
`0188012c607ce8bb283d2704400d37737f089134` defines the Skyrim master flag in
`SkyrimModHeader.cs:1-19`, TES4 HEDR version/count/next-ID fields in
`SkyrimModHeader.xml:23-29`, the one-byte non-nullable WRLD DATA Flags field in
`Worldspace.xml:3-29`, and signed floor-derived exterior block/sub-block
coordinates in `Extensions/WorldspaceExt.cs:26-74` (URLs are pinned in
`docs/SOURCES.md`). These support the synthetic bytes; optional WRLD defaults
and engine load acceptance remain Unknown.

**Confirmed offline validation:** the focused C++ contract passed under strict
g++, the production parser/resolver validator passed both A/B fixture orders,
the offline Release build passed all 30 registered CTests, and the focused
Python suite passed 9/9; full Python discovery passed 103/103. The pinned
Windows package was rebuilt with
`CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
`cmake --build ... --parallel 4`.

**Inconclusive historical diagnostics:** two fresh stock Solitude runs used a
pre-repair direct-loader harness under Proton 10.0. Both prefixes initialized
and the launcher exited without a ready `large-ref-merge` event; no fixture A/B
order run was attempted. The second private
diagnostic directory is
`captures/private/large-ref-stock-failure-20260824T020004Z` and retains only
the bounded Proton startup text. The exact runtime roots were each scanned by
the pidfd cleanup path, proved zero matching processes, and removed. Native
runtime map contents, merge precedence, and attachment effects remain
**Unknown**; this is launcher-environment non-evidence, not proof of an empty
map or native loader failure. At this 0.3.63 checkpoint the repaired headless
runner had not been launched.

## 2026-08-23 - 0.3.63 fixture-first owner-thread VEH implementation

**Confirmed synthetic/native build result:** The new fixed-capacity observer
core is implemented in `src/OwnerThreadVehObserver.h:1-315` and
`src/OwnerThreadVehObserver.cpp:1-676`. It plans exactly two free local
execute slots, restores the full DR0-DR3/DR6/DR7 state (DR4/DR5 are
intentionally not represented as Windows `CONTEXT` values), preserves
unrelated DR7 controls and unowned DR6 status while armed, and captures a
bounded 13-pair corpus. Owned duplicate,
out-of-order, capacity, invalid-context, and reentrant traps are normalized by
clearing only the assigned DR6 bit and setting RF; no sample is published for
those rejections. Retained-disabled/fault state uses the same no-sample
normalization so an unproven stale breakpoint cannot escape as an unhandled
exception.

**Confirmed Windows-target build:** `src/OwnerThreadVehObserverWindows.h:13-116`
and `src/OwnerThreadVehObserverWindows.cpp:11-649` provide the controller
thread, finite request completion/acknowledgement, exact owner TID checks,
preliminary snapshot/resume for `Prepare`, controller-owned suspend/context
transactions, singleton CAS-before-VEH registration, and bounded early-entry
drain after removal. `tests/OwnerThreadVehFixture.asm:1-31` is an ordinary
unwind-described MASM fixture; `tests/OwnerThreadVehFixtureTests.cpp:1-336`
and the static request protocol contract at
`tests/test_owner_thread_veh_request_contract.py:1-87` check controller/owner
separation, singleton rejection, exact two-site RIP
and RSP relationship, repeated samples, unarmed worker isolation, unrelated
single-step pass-through, and disarm restoration. The pinned clang-cl
BUILD_TESTING target compiles and links with no more than four jobs. A fresh
exact-prefix Proton 10.0 diagnostic reached all 13 calls and disarmed cleanly,
but the instrumented fixture exited status 1 (expected fail-closed
assertions): its fixture-only lower-priority fallback saw 26 exact
entry/post traps whose delivered DR0-DR3/DR6/DR7 values were all zero, so the
strict observer correctly rejected them and published no samples. This is a
Proton compatibility blocker, not native-Windows proof. The single approved
pidfd cleanup invocation returned `cleanup=0`, proved zero exact-prefix
processes, and removed only that root; unrelated process identities were not
signaled.

**Confirmed host tests:** `tests/OwnerThreadVehObserverTests.cpp:1-659`
passes strict normal and NDEBUG builds, including slot planning, DR7/DR6
preservation, operation-specific rollback injection, retained handler
normalization, capacity, duplicate, and out-of-order cases.

The armed image clears only the two selected sticky DR6 status bits, preserves
unowned DR6 status, and disarm readback proves the complete original DR6 is
restored. Windows builds also statically reject a `CONTEXT` larger than the
fixed raw capture storage or `uint16_t` size field. Disarm first verifies the
exact armed image; an external debug-register change retains the handler and
fails closed as `context_changed_before_disarm`. The disarming transition
counts handler entry before admission, then rechecks that count while the
owner is suspended before restoring debug state; an active entry causes a
bounded resume/drain/suspend retry. Exact owned traps arriving during the
transition are consumed without samples, while wrong-thread/status events
continue search. A pre-write arm mismatch never writes the stale prepared
context, and rollback/disarm diagnostics preserve the first concrete
write/readback/resume failure. Zero-timeout requests are rejected before
publication; after `SignalObjectAndWait` publishes a request, timeout or wait
failure terminates rather than canceling a Boolean request that could be
reused by a retry.

**Confirmed primary-source diagnosis:** The Proton release page identifies tag
`proton-10.0-4b` with abbreviated release commit `e91ca2b`; the exact installed
binary patchlevel and embedded Wine revision remain **Unknown**. At Valve Wine
revision `b8fdff8e1f855b5276ec4ddca0f31b2792554322`,
`dlls/ntdll/unix/signal_x86_64.c:400-430,810-850,940-970,1030-1060,1140-1165,1365-1395,2255-2285`
separates cached debug-register state from signal RIP/RSP and exception
address construction. `server/ptrace.c:450-530` reads/writes host debug
registers, while `server/thread.c:1900-2020` handles remote context requests;
Wine's exception test expects DR6 B0 for a hardware breakpoint and BS for TF
(`dlls/ntdll/tests/exception.c:2875-2920`). `WINEDEBUG` is logging config,
not a register-delivery contract (`dlls/ntdll/unix/debug.c:165-195`). This is
consistent with, but does not uniquely prove, a remote-arm/owner-cache split
behind the zeroed Proton VEH fields. No owner-TID/RIP/armed-state predicate can
safely disambiguate TF/debugger/other-DR causes. The next decisive experiment
is native Windows versus the exact installed Proton binary, with one-site
remote-arm/self-arm and TF controls under WINEDEBUG unset/+seh.

**Unknown/prohibited:** This fixture-first observer is not wired into
CollisionProbe or Skyrim and no helper ABI, arithmetic, or exact-three runtime
capture is accepted. Debug-register virtualization, debugger/anti-cheat
interaction, general/other Proton versions, production-context behavior, and
Skyrim task-thread ownership remain Unknown.

## 2026-08-23 - 0.3.62 runtime observer admission checkpoint

**Confirmed:** The generated Windows context cave is not runtime-admitted.
`ValidateRuntimeObserverAdmission` returns the distinct
`unwind-metadata-unproven` reason, and the platform-neutral
`RuntimeObserverInstallGate` used by `WindowsContextObserver::Install` rejects
before cave allocation, thread suspension/quiescence, patch writes, callback
publication, and sampling. The narrow CollisionProbe ABI path invokes the same
gate before publishing observer state. Focused tests pass a mutation callback
and prove it is never reached on rejection.

The existing bounded RIP-relative relocator and transactional restore behavior
remain **Confirmed synthetic groundwork**, not runtime helper ABI evidence.
Schema 20 exact-three capture and arithmetic promotion remain prohibited. The
replacement architecture is a **Hypothesis**: two owner-thread execute
hardware breakpoints handled by a minimal allocation-free VEH, installed and
restored by a controller thread while the owner waits at a lock-free event
handshake. It must save/restore Windows-exposed DR0-DR3/DR6/DR7, require two
free slots, pass unrelated
exceptions through, and retain an atomically disabled process-lifetime state
after failed handler removal. No implementation or runtime launch was done.

Lifecycle evidence remains bounded: `SKSEPluginLoad` registers the message
listener, but the observer is not installed at plugin load;
`kDataLoaded` queues `RunDemand`/`RunCapture`; `CaptureModel` contains the
retained design-only observer install/sample/disarm sequence on the task
stack. “Main thread” and single-task-thread exclusivity are
**Inference/Unknown**.
Microsoft's SetThreadContext/GetThreadContext documentation makes self-targeted
thread context mutation invalid or unpredictable, so the replacement requires
a controller thread. Pinned upstream sources are recorded in `docs/SOURCES.md`:
SKSE commit `6498c52871859c92ab584ab97112f798b409698d`,
`Hooks_Threads.cpp:313-360`, and CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `Interfaces.cpp:1149-1169`.

**Confirmed cleanup smoke:** One clean Proton 10.0 `cmd.exe /c exit` run used
fresh root `runtime/private/abi-observer-smoke-clean-814627`; ownership
variables were confined to the Proton/tracked helper children. The single
cleanup invocation accepted an idle `wineserver -k` advisory nonzero after its
exact scanner proved zero owned processes, and guarded removal removed only the
fresh root. Unrelated WINEPREFIX/compatdata identities were unchanged. The
earlier parent-export harness attempt is non-evidence. This is bounded lifecycle
evidence, not universal Proton behavior and not runtime ABI evidence.

## 2026-08-23 - Exact-prefix Wine cleanup state machine

**Confirmed incident:** An isolated collision-runner cleanup left 44 long-lived
`winedevice.exe` descendants associated with project-owned
`runtime/private/collision-loader-*/compatdata` prefixes. Several had deleted
working directories. No Skyrim or GrassOracle process was active when the
incident was audited; the verified project-owned PIDs were terminated with
TERM/KILL and the current matching-process count is zero. The prior fire-and-
forget `wineserver -k` plus unconditional runtime-root deletion was not a safe
cleanup proof.

**Confirmed implementation:** `observer-process-lifecycle.sh` now validates
the exact runtime/data/prefix scope, tags the launcher, external observers, and
exact configured Proton `wineserver -k`/`-w` helpers with both canonical
ownership variables, and observes each direct child only for a bounded period.
No direct lifecycle wait sends TERM/KILL. The scanner scans `/proc` for
same-UID processes whose normalized `WINEPREFIX` and
`STEAM_COMPAT_DATA_PATH` both match the saved dedicated paths. Every TERM/KILL
signal invokes the helper's pidfd mode, which opens a pidfd before final
PID/starttime and exact environment revalidation and sends only through that
held descriptor. A PID
reuse cannot retarget the signal; pidfd absence or any ambiguity returns
nonzero. Remaining exact matches escalate from TERM to KILL within fixed
deadlines. The runner's trap and normal paths are idempotent, preserve
evidence on cleanup failure, and call a second exact zero-process proof before
removing `runtime_root`. A same-UID runtime-cwd candidate with mismatched or
missing ownership variables is an ambiguity that blocks the scan; a complete
different-prefix process whose cwd is outside the runtime remains unrelated.
All post-KILL observations are bounded and call `wait` only after a gone or
zombie proof, so a D-state/nonexiting child cannot stall cleanup indefinitely.

**Confirmed validation:** Project-owned shell tests pass for successful `-k`/
`-w`, delayed service exit, TERM-ignoring bounded observation, no-signal
helper/observer/launcher regressions, deleted-cwd residue,
unrelated-prefix survival, bounded wineserver failure, runner pre/post-prefix
state, idempotence/reentry, abnormal cleanup, and existing collision-mode/
ownership guards. Scanner tests cover exact matches, unrelated paths, deleted
prefix paths, duplicate variables, unreadable data, pidfd ordering, starttime
mismatch, ESRCH-after-validation, unsupported pidfds, and unrelated-prefix
non-signaling. One fresh project-owned Proton prefix ran only `cmd.exe /c
exit`; bounded cleanup removed that exact runtime root and left no matching
Wine descendants. This smoke does not establish universal Proton or Wine
behavior and does not authorize a Skyrim/runtime ABI experiment.

**Unknown/remaining boundary:** Processes with unreadable `/proc` metadata are
never signaled unless exact ownership is established; Wine-like or runtime-cwd
ambiguous candidates fail closed. Unrelated protected user processes are not
name-killed. Universal cleanup behavior across Proton versions and host proc
policies remains Unknown.

Implementation references are pinned in `docs/SOURCES.md` under version 0.3.62.

## 2026-08-23 - Bounded RIP-relative helper-entry relocation

**Confirmed synthetic result:** The context observer now admits only complete
straight-line x64 instructions and a fixed-capacity RIP-relative data
relocation plan. Each supported operand must expose one normal encoded signed
disp32 field, use 64-bit RIP addressing without an index or FS/GS segment,
resolve with their complete operand byte range inside the caller's audited
module, and retain the same absolute target after relocation. Relative
calls/branches, returns, truncated
decodes, unsupported address forms, outside-module targets, and new disp32
overflow fail closed. The prepared-site contract re-decodes the original and
compares the concrete plan and relocated bytes at the actual copied address;
the Windows cave rechecks the actual written bytes and flushes the complete
generated cave. No caller boolean can bypass these checks.

**Confirmed synthetic integration:** A stack-adjustment plus RIP-relative-load
boundary is admitted only at its first complete instruction boundary, while a
relative call selector admits no candidate. The helper/post site selector now
calls `AnalyzeDisplacement` before `ValidateSnapshot`; no raw helper bytes or
runtime capture were added. The Zydis 4.1.1 category audit found the
documented non-NONE branch types are CALL/COND_BR/RET/UNCOND_BR; explicit
INTERRUPT, UINTR, SGX, VTX, SYSCALL/SYSRET, and SYSTEM rejection remains
defense in depth, including UIRET whose branch metadata is NONE. The
fail-closed policy also mirrors `RefrTransformControlFlow.cpp:112-139,366-376`:
CET is rejected except ENDBR32/64, as are UD0/UD1/UD2, IRET/IRETD/IRETQ,
RSM, and XBEGIN/XEND/XABORT. IP/EIP-relative address-size forms are
rejected before the RIP-only path. Synthetic UD2, CET INCSSPD, XEND, and
XABORT tests pass; the other explicitly enumerated mnemonics remain covered
by policy but are not claimed as separate fixtures.

**Hypothesis/Unknown:** The pinned helper's relocated constant-load semantics
are not runtime-observed here. ABI ownership, arithmetic, SIMD association,
and production behavior remain Unknown; no Skyrim process was launched.

Implementation references are pinned in `docs/SOURCES.md` under version 0.3.62.

## 2026-08-23 - Schema-20 helper observer design boundary

**Confirmed diagnostic boundary:** The first schema-20 ABI run was rejected
before installation and is **non-evidence**; its private log reports that no
relocation-safe boundary was available and retains no ABI fields. The new
normalized diagnostic classification maps the helper-entry failure to pinned
RVA `0xA89B70`, reason `displaced-instruction-unsafe`. A separate window-only
pine04 diagnostic captured exactly 16 lines for each of the SetRotation
implementation, target/post window, and quaternion-helper window. Private
inspection establishes that helper entry begins with a stack adjustment
followed by a RIP-relative SIMD load, which the relocation validator must not
copy. The post-call RVA `0xBE6603` begins on a 7-byte straight-line SIMD
boundary. This identifies the current safe hook boundary without publishing
runtime bytes.

**Confirmed:** The schema-20 contract adds bounded, normalized helper entry and
post-call fields for exactly 13 controlled SetRotation samples. C++ and Python
validators require the existing exact pine04 SetRotation/helper identity,
accepted entry/exit counts, exact normalized RVAs, bounded role masks, and
complete finite arrays; absent fields remain zero and other fixtures fail
closed. Focused tests cover wrong return identity, unknown role bits, partial
presence, and malformed schema fields.

**Hypothesis:** Through an exact helper-entry observer and verified post-call
site, register/XMM snapshots could identify ABI ownership.

**Unknown/blocker:** No schema-20 ABI runtime capture has been accepted.
Windows Release compilation is **Confirmed** by the pinned container build,
including the post-restore patch-range scope fix. Independent review of
quiescence/thread-set stability, readable `[RSP]` return validation, full-range
source snapshot binding, and failed-restore lifetime safety remains required
before any runtime launch. ABI, arithmetic, and production behavior remain
unsupported.

Implementation references are pinned in `docs/SOURCES.md` under schema 20.

## 2026-08-23 - Schema-19 finite SetRotation discriminator corpus

**Confirmed design:** The development-only observer calls only the already
verified SetRotation target, resets to identity before each sample, records
complete 3x4 matrix columns plus separate translation, and restores the
original matrix exactly. The ordered corpus has 13 finite inputs: the six
schema-18 controls plus reviewed Z-negative, negative-W, sign/component
permutation, norm/layout, W=0, and norm-above-one controls. C++ and Python
contracts use the same input bits and reject malformed, partial, nonfinite,
unstable, or unrestored records.

**Confirmed exact-three result:** Three fresh final-source pine04 processes
agree on semantic digest
6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0 and
normalized-summary SHA-256
23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78. The
final-source DLL is 1,302,016 bytes with SHA-256
022a76b11f113ff2190a288d36295b206ec7b14ff3f734407f459a9d0e4946ae; the
444,488-byte package has SHA-256
90a5c1abca4fe43a2c5c2b98dcee2dd237da91de27cf064d6f912d0c1ae63fd3. The
three accepted log SHA-256 values are
4f381990e5668d1f596b5640a2fc82c683a7ce0caba0dc97d91a5c93185ca19b,
211485e02cc739296f3b4a45ee59cbd9de34a1e042f8dc91e94cd56ae2e6ff92, and
0b4977ffc533716561e650a0843956b9df97eefc2ed461cfeeea2eeb6a380cf3. A
separate pine05 process has the experiment absent, with log SHA-256
7c88e176872960b1d4a6a87396cf2936b95aa34cc2ae38028c2a0333791f2c9c,
confirming fixture gating.

**Confirmed bounded comparison:** Private normalized-field comparisons keep
named aggregate candidates separate. Separate-rounded conventional diagonal,
normalize-first, transpose, and normalize-first-transpose candidates match
124/156, 84/156, 72/156, and 67/156 matrix lanes respectively. These are
candidate-output separation results only; no result attributes arithmetic to
helper RVA 0xA89B70. For example, separate-rounded sample 1/lane 3 predicts
00000000 versus observed BF7FFFFF, while normalize-first sample 5/lane 0
predicts 3E2FD6A0 versus observed 3E3851EA.

**Unknown boundary:** Helper ABI, register ownership, SIMD lane association,
hidden branches, FTZ/DAZ state, normalization policy, operation ordering, and
general domain remain Unknown. No standalone routine or production provider,
collision, or CGID behavior is promoted. The smallest next experiment is a
restorable helper-entry/exit observer with explicit ownership proof.

## 2026-08-23 - Native SetRotation quaternion helper identity

## 2026-08-23 - Schema-18 SetRotation through-path helper experiment

**Confirmed design boundary:** The safe observer uses only the already verified
`hkpMotion::SetRotation` target and its established ABI. It does not directly
call RVA `0xA89B70` or install an entry hook. Six fixed binary32 quaternion
inputs are applied to the unattached pine04 body, with identity reapplied before
each sample. Each sample records the complete 12 lanes of the three
column-major `hkMatrix3` vectors and separately records translation bits.

**Confirmed safety contract:** The observer requires the pinned original
quaternion, checks translation/body/shape/user-data invariants after every
sample, restores the original motion state unconditionally, and requires exact
final rotation/quaternion restoration. Public schema-18 evidence includes only
normalized input/output bits and bounded provenance; private code windows remain
ignored.

**Unknown boundary:** This through-path output does not prove helper ABI,
register ownership, SIMD lane association, normalization, operation ordering,
or general quaternion arithmetic. No provider or production collision/CGID
behavior is promoted. Exact-three fresh isolated runs with final-source hashes
are required before classifying the corpus output as reproducible evidence.

**Confirmed exact-three result:** Three fresh isolated final-source processes
accepted the six-input corpus and agree on semantic digest
`294de386125cac5f31829fc0623620ca7171606004f066c53bb0f7e50bde630e` and
normalized-summary SHA-256
`a40e324b17b6235389c6e2aa4297f1ed02e644370787b0b048205b77a9290149`.
The accepted log SHA-256s are
`2901e35cd88e86ae098d80cfde057d8c634f1a95e17c1e9f4e3f02e7623ccfd5`,
`1b76cecc92806186697176dff871438007cedbf363e65d10d35b586b80ce0d50`, and
`b8415cc800cc1fb5c57a2ad82410e09f9dea6b741183f72454d2b3151ed69f40`.
The final-source DLL is
`2c457246f7c0607aa42121b9edb82a4c1a04e1ebe3bba085afb9f34b6735fcc5`; the
444,399-byte package is
`84f58a854582479c0f416d3251574f52819fb608acc0e05fe51eff7878abccf7`.

**Confirmed bounded comparison:** A private clean-room comparison against the
three final normalized summaries fits `216/216` matrix lanes (six inputs × 12
lanes × three processes). A conventional diagonal-order candidate misses 9
lanes, while a normalize-first candidate misses 96; observed W/padded lanes
are nonzero. This is a through-path output fit only (**Inference** about any
formula); helper ABI ownership, subterms, association, branches, and general
domain remain **Unknown**, so no arithmetic implementation is promoted.

**Confirmed control-flow boundary:** GrassOracle `0.3.57`/schema 17 requires
the exact direct call instruction at RVA `0xBE65FE` inside the verified
SetRotation range `[0xBE65D0,0xBE665B)` to target pinned RVA `0xA89B70`.
Windows unwind lookup resolves `0xA89B70` to the unique executable range
`[0xA89B70,0xA89C07)` (151 bytes). The range is readable, executable, fully
reachable under the existing Zydis analysis, and contains no direct calls or
external tail jumps, so its bounded closure contains exactly one target. The
public schema retains only normalized RVAs, size, SHA-256, call-site RVA, and
closure RVAs; raw helper bytes remain ignored private data.

**Confirmed reproducibility:** Three fresh isolated pine04 processes agree on
semantic digest
`15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
normalized-summary SHA-256
`3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a`.
Every process used DLL SHA-256
`586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`, and
the final package SHA-256 is
`94551119bfaab5c487951b4d3598490781aabf5ebb5e078603595a82ae0d28ac`.
The helper range digest is
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`.

**Conclusion and boundary:** The helper's loaded identity and complete
control-flow closure are Confirmed for Skyrim 1.6.1170 and the pine04 fixture.
This does not establish its ABI, input/output ownership beyond the verified
SetRotation call edge, SIMD instruction association, or general quaternion
arithmetic. The smallest decisive next experiment is a fresh controlled helper
ABI probe with multiple exact quaternion inputs and all 12 output matrix bits;
until then no arithmetic or production path is promoted. A pine05 run remains
ready with helper fields absent, confirming fixture gating.

## 2026-08-23 - Native SetRotation target closure

**Confirmed boundary:** GrassOracle 0.3.56/schema 16 retains the normalized
`hkpMotion::SetRotation` vtable-slot RVA, a maximum-eight direct-tail closure,
the final normalized target, and SHA-256/size/RVA metadata for every executed
adapter and the final runtime-function range. It rejects cycles, overflow,
unreadable/non-executable targets, indirect/far transfers, changed pinned leaf
ranges, missing `INT3` boundaries, incomplete control flow, and missing final
unwind metadata. Raw loaded bytes exist only in ignored private diagnostics.

Two initial preflights failed before mutation because the slot was neither an
unwind-described function nor a jump at instruction zero. A bounded private
window then established a 15-byte adapter at `[0xB32870,0xB3287F)` that
tail-jumps to an 18-byte adapter at `[0xBE65B0,0xBE65C2)`, which tail-jumps to
the uniquely unwind-described `[0xBE65D0,0xBE665B)` implementation. Their
SHA-256 values are respectively
`bb1e504d0bb3013b4dbc5493786c3acae4e309c63ea08fc771f0c838bb441435`,
`6c84bed1cf8f62cf7005ee667e0c08cbec36c688c71bc4766e1ee47d13401b78`,
and `6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54`.

**Confirmed reproducibility:** Three fresh isolated processes agree on
semantic digest
`369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
and normalized-summary SHA-256
`4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.
They used DLL SHA-256
`52966c39f6a8c909bc85764923c8f92c2b78d836f815f3c4b9f7fba11da0a931`.
Identity/reset results remain identical to schema 15.

**Conclusion and boundary:** The complete vtable-to-implementation identity is
now Confirmed for this pinned runtime and fixture. Private disassembly shows
the final range directly calls RVA `0xA89B70`; identifying and reproducing
that helper's SIMD quaternion-to-matrix behavior is the next experiment.
That callee, other branches, general owner conversion, attachment, scene
queries, and CGID collision remain **Unknown**. See F-134 and ADR-0045.

## 2026-08-23 - Native same-quaternion motion reset

**Confirmed probe boundary:** GrassOracle 0.3.55/schema 15 runs only for the
named pine04 capsule after exact `hkpRigidBody`, unattached-world, capsule, and
vtable checks. It resolves pinned `hkpMotion` vtable slot `0x0D`, requires an
in-module executable target, forces project-owned identity, captures the
result, reapplies the original captured quaternion, and captures again. It
fails if translation, attachment, shape identity, or restored quaternion bits
change. Other fixtures require the reset fields absent and zero.

One initial diagnostic was rejected before mutation because the thunk had no
unique unwind range and remains non-evidence. After removing only that
unrelated range requirement, three fresh isolated processes agree on semantic
digest
`4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
and normalized-summary SHA-256
`70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
All used DLL SHA-256
`3bbaf548f9e226bf4814f6f7e823a3af6033b550529ad805d9c4296304ed639a`.

**Confirmed result:** The identity intermediate is exact in both swept
quaternions and the motion matrix. Reapplying quaternion
`[0x3EFFEE83,0xBEFFDDB4,0x3F001030,0x3F0009B1]` restores both quaternion
copies and motion columns
`[0x37F3C000,0x3A4F1600,0x3F7FFFFA,0xBF7FFFFE,0xB96E5800,
0x37F50000,0x396E6800,0xBF7FFFFA,0x3A4F1600]` exactly, equal to the
pre-reset loaded state.

**Conclusion and boundary:** The pine04 matrix residuals are reproducible
through native `SetRotation`; they are not merely a separate loader-retained
owner matrix. A private clean-room comparator also finds that a reciprocal-
based trace formula matches the complete five-fixture matrix-to-quaternion
corpus, but no tested scalar quaternion-to-matrix association matches pine04's
three diagonals. That comparator remains ignored and diagnostic. Native SIMD/
association details, other quaternion branches, owner composition, attachment,
scene queries, and CGID collision remain **Unknown**. See F-133 and ADR-0044.

## 2026-08-23 - Exact positive-Z quarter-turn owner conversion

**Confirmed controlled input:** A bounded private patcher verified the exact
stock pine05 size and nine original owner-rotation words, then changed only
that 36-byte matrix to row-major
`[0,-1,0,1,0,0,0,0,1]`. The derivative SHA-256 is
`a9807d960c5455996195489f1aaccd31230778ece230b542c4ba4a3df9ea0f79`;
the unchanged source SHA-256 is
`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`.
The serialized rigid quaternion, shape, and all other asset bytes remain
unchanged. Both assets and the patcher are ignored.

**Confirmed native result:** Three fresh isolated schema-14 processes agree
on semantic digest
`23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
and normalized-summary SHA-256
`1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.
Runtime owner local/world matrices preserve the exact input. Both swept
quaternions are `[0,0,0x3F3504F3,0x3F3504F3]`; the native Havok column array
is `[0x33800000,0x3F7FFFFF,0,0xBF7FFFFF,0x33800000,0,0,0,0x3F800000]`.
All three used GrassOracle DLL SHA-256
`5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
Skyrim is closed and the controlled loose override was removed after capture.

**Conclusion and boundary:** Direct row-to-column copying is disproven even
for this exact signed-permutation input: the native matrix has two positive
`0x33800000` residuals and one-ULP-below-unit off-diagonals. Identity and the
positive-Z quarter turn are now separate exact lookup cases in the isolated
placement candidate. A general quaternion conversion, other signed
permutations, nested owner composition, attachment, filtering, scene queries,
and CGID collision remain **Unknown**. See F-132 and ADR-0043.

## 2026-08-23 - Controlled capsule rotation-source selection

**Confirmed controlled inputs:** The exact stock pine05 bytes were extracted
privately from the already audited test installation. A bounded patcher first
verified the expected block/type and exact source words. One ignored derivative
changes only the four serialized `bhkRigidBody` quaternion words to exact
identity; a second changes only the nine collision-owner Ni rotation words to
exact identity. Their SHA-256 values are respectively
`a290e22b96a522f197fd9b980024514af872d6f55f852cc3e75f94761ec2169f`
and
`65624589ee12061ef13c537d5f1a2145653920d39f8cbd347f98bea9096f3e4e`.
The original private extraction matches the catalog asset SHA-256
`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`.
No asset is committed.

**Confirmed rigid-quaternion negative control:** With only the serialized
rigid quaternion replaced by identity, three fresh isolated schema-14 runs
retain the original owner rotation and reproduce every captured native field
exactly. Their semantic digest is
`959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
and normalized-summary SHA-256 is
`a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
This is the same semantic result as the unmodified exact-three pine05 group.

**Confirmed owner-rotation positive control:** With only the owner Ni rotation
replaced by identity and the original rotated rigid quaternion retained, three
fresh isolated runs agree on semantic digest
`bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
and normalized-summary SHA-256
`c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
Runtime owner local/world matrices, both native motion quaternions, and the
native motion matrix are exact identity. The motion AABB equals the prior
identity AABB exactly; local shape/ray results remain unchanged.

**Conclusion and boundary:** Runtime owner rotation is the causal source for
this bounded capsule; serialized rigid quaternion is not. Paired with F-130's
translation discriminator, native capsule placement uses owner rotation plus
serialized rigid translation. The isolated placement candidate now encodes
that mixed-source boundary and accepts only exact identity owner rotation.
General Ni serialized-to-runtime rotation conversion, nonidentity/nested owner
composition, reference/CELL transforms, attachment, filters, scene queries,
and CGID behavior remain **Unknown**. See F-131 and ADR-0042.

## 2026-08-23 - Source-distinguishing rigid translation

**Confirmed selection and contract:** A bounded offline comparison composed
every retained owner path in the five-master capsule catalog and ranked its
predicted transform against serialized rigid placement. The strongest stock
candidate survives `BSModelDB::Demand` with one capsule owner. One schema-13
preflight was rejected before its local-ray classes were known and is
diagnostic/non-evidence. GrassOracle 0.3.54 schema 14 binds that fixture's hit
bits `[1,0,1,1,0,0,0,0,0]` and hit types
`[body,none,body,body,none,none,none,none,none]`; unknown paths and result
mismatches continue to fail closed.

Three fresh isolated processes agree on semantic digest
`b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
and normalized-summary SHA-256
`25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.
All retained link, owner, rigid, capsule, AABB, quaternion, and nine-ray fields
repeat exactly.

**Confirmed one-ULP discriminator:** Serialized rigid translation and native
motion translation are both
`[0x00000000,0x40AEA6A1,0x3F666DC5]`. Runtime owner-world translation is
`[0x00000000,0x43BF0023,0x427BFFFF]`. Multiplying each component once in
binary32 by captured world scale `0x3C6A161E` produces Y `0x40AEA6A0` and Z
`0x3F666DC5`. Y therefore differs by one ULP from native, while direct
serialized copy matches. This **disproves** component-wise binary32 owner-
world-times-captured-scale as a general translation rule and **confirms**
direct serialized rigid translation for the bounded corpus. It does not rule
out every unobserved higher-precision owner-derived algorithm as causal.

The zero-XYZ serialized quaternion with W `0x3F7FFFFF` yields exact identity
motion rotation. The isolated placement candidate matches its capsule-local
fields and motion transform. The x86 SSE local-ray candidate matches all nine
fractions, normals, types, and sentinels, increasing controlled exact coverage
to 36 comparisons.

**Boundary:** Direct serialized translation is **Confirmed for this bounded
identity-rotation capsule corpus**. General quaternion normalization/matrix
arithmetic, rotated/scaled bodies, parent/owner/reference/CELL composition,
attachment, filters/materials, broadphase, ordering, scene membership, CPU-
independent normal arithmetic, and NGIO equivalence remain **Unknown**. Neither
placement nor ray candidate is connected to provider, compile-plan, or CGID
generation behavior. See F-130 and ADR-0041.

## 2026-08-23 - Native rigid quaternion and source-equivalence boundary

**Confirmed schema-12 capture boundary:** GrassOracle 0.3.52 reads both
declared `hkSweptTransform::rotation0` and `rotation1` values directly after
the existing exact unattached `hkpRigidBody` identity. The fields are finite,
nonzero, included in semantic hashing, and required by the runner and private
summarizer. No virtual call, graph mutation, attachment, or scene query is
added. Three fresh isolated processes per existing capsule fixture agree:

- pine05 semantic digest
  `959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`,
  normalized-summary SHA-256
  `a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`;
- pine04 semantic digest
  `08f11548b26d21a1d992cccfbca1db32447a76e7d7de9043a10319c8306b2768`,
  normalized-summary SHA-256
  `c8853cd89c4dc2dfba1289c60edaa8e1f3ec4038071cda0af655ab7bf8295bb6`;
- translated branch semantic digest
  `f21082e864c10d522c994b19e70bf178ef83cf4ea8cc333204a4fc6e2d12217e`,
  normalized-summary SHA-256
  `62eaafd3d576c03932bf1fd392fe97c3822cb3bc4fead70ee20c6d57954edd90`.

Quaternion0 equals quaternion1 within every fixture. The translated serialized
W `0x3F7FFFFF` becomes exact native one. Pine05 serialized/native components
move by two or three ULP; pine04 components move by one ULP. A straightforward
binary32 quaternion-to-column-matrix expression matches every captured matrix
component except three pine04 diagonals, so it is diagnostic rather than an
exact candidate.

**Confirmed schema-13 source-equivalence result:** The schema-3 five-master
manifest selected a stock capsule with a multi-node owner path and a materially
different local owner matrix. One schema-12 preflight was rejected before its
ray classes were known and remains non-evidence. Schema 13 explicitly binds the
new fixture's hit bits `[1,0,1,1,0,0,0,0,0]` and hit types
`[body,none,capB,capA,none,none,none,none,none]`. Three fresh isolated
processes agree on semantic digest
`1dcae327f91bb601df229eac67e1997b555787bf02b8ac67c39098a09959bf5c`
and normalized-summary SHA-256
`65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.

Its serialized rigid quaternion
`[0x3EFFFFFF,0xBEFFFFFF,0xBEFFFFFF,0x3EFFFFFF]` maps to identical native
quaternion0/quaternion1 values
`[0x3F000000,0xBF000000,0xBF000000,0x3F000000]`. Native motion rotation is
`[0,-1,0, 0,0,1, -1,0,0]` in captured Havok-column order. Transposing the
composed runtime Ni owner-world row layout produces those same bits exactly.
Serialized rigid translation
`[0xA36A161E,0,0xBD5E469C]` equals native motion translation directly; owner-
world translation `[0xA6800000,0,0xC0731574]` multiplied once per component by
captured world scale `0x3C6A161E` also yields the same native bits.

**Boundary:** These results are **Confirmed** for four stock/DLC capsule
fixtures on the controlled host. They establish exact native quaternion
intermediates but do not distinguish serialized-rigid fields from composed
owner transforms as the causal loader source. General normalization, three
pine04 matrix diagonal bits, source selection, parent/reference/CELL
composition, body attachment, filters/materials, broadphase, ordering, scene
membership, and NGIO-equivalent queries remain **Unknown**. The smallest
decisive experiment is a Demand-surviving capsule whose serialized rigid and
composed owner transforms predict different native output, or a controlled
project asset constructed to do so. See F-129 and ADR-0040.

## 2026-08-23 - Exact translated-capsule placement slice

**Confirmed catalog census:** A read-only five-master stock catalog over
Skyrim, Update, Dawnguard, HearthFires, and Dragonborn classified 1,168,667
winning records, 871,985 placed-reference entries, 15,031 selected/decoded
models, 9,947 distinct assets, 2,432 primitive owners, and 252 capsule owners.
It found six capsule assets with nonzero serialized owner translation and none
with non-unit owner scale. The ignored manifest remains under
`captures/private/20260823-five-master-capsule-selector/`; no asset bytes or
private paths are published.

**Confirmed disambiguating catalog evidence:** Private manifest schema 3 adds
the already parsed four serialized rigid-body translation and quaternion
components (`offline/tools/NifCollisionAssetSelect.cpp:596-637`). A fresh
five-master run emitted 15,031 rows; all 4,832 binding-level primitive
transform rows have exactly four bounded lowercase-hex components in each
array and zero malformed rows. Its ignored manifest SHA-256 is
`1a32c46a4635d4c6e41d08d71108ee18aee9f90758dd5ff38b81b043fbc1130d`.
Binding rows may repeat a distinct asset and are not substituted for the
aggregate 2,432-owner count.

**Confirmed contract and controlled result:** GrassOracle 0.3.51 schema 11
selects exact ray-result contracts by one of three canonical fixture paths
(`src/CollisionProbeContract.h:13-81`,
`src/CollisionProbeContract.cpp:696-798`). Unknown capsule paths and result-
class mismatches fail closed. The independent summarizer applies the same
fixture gates without publishing the private model path
(`tools/summarize_collision_capture.py:19-77,477-527`). The earlier schema-10
preflight was rejected by its pine-only gate and is diagnostic/non-evidence.

Three fresh isolated demands of the translated DLC1 fallen-branch fixture
agree on semantic digest
`8f1754b708ce5fb929eac009f73172443140e74c90ed22649c955cb37cfc166b`
and normalized-summary SHA-256
`d0f6bdd805c14129f80f1d14e98b2e62609a8575799e0cc74dd72ece96622600`.
They used plugin SHA-256
`1ab956ccab9bb0eb7842a77fa2c720fea7233c10f70531d27b1141af1ecb6059`.
All retained fields agree exactly. Hit bits are
`[1,0,1,1,0,0,1,1,1]` and hit types are
`[capA,none,body,body,none,none,body,capA,capA]`. The isolated SSE candidate
matches all nine exact fractions, normals, types, and miss sentinels on the
controlled host, expanding its corpus to 27 fixture/ray comparisons.

**Confirmed bounded placement mapping:** The serialized capsule radius and
endpoint XYZ bits equal the native capsule fields exactly. More decisively,
the serialized rigid translation XYZ bits are already
`[0xBF60120A,0xBFAC6E16,0x3F4E695C]` and equal native rigid-motion translation
bit-for-bit. Its serialized quaternion is
`[0x00000000,0x00000000,0x00000000,0x3F7FFFFF]`; native motion rotation is
exact identity. The owner translation multiplied component-wise in binary32 by
captured world scale happens to yield the same translation bits, but the new
direct serialized evidence means that equality does **not** establish a loader
derivation from owner translation.

The corrected standalone contract
`ae-1.6.1170-capsule-serialized-rigid-identity-rotation-placement-candidate-v1`
copies serialized rigid translation and supports only exact zero quaternion XYZ
with positive W, which produced identity motion rotation in this fixture
(`offline/include/ogc/NativeCapsulePlacement.h:9-53`,
`offline/src/NativeCapsulePlacement.cpp:29-70`).

**Boundary:** These results are **Confirmed only for one nonzero-translation,
zero-XYZ rigid quaternion on the controlled host**. The two pine serialized
quaternions are nontrivial and their exact quaternion-to-native-matrix
arithmetic remains **Unknown**. Schema 13 later shows that owner and serialized-
rigid transforms are both correlated evidence, with neither selected as the
general source. General quaternion conversion, parent/owner/reference
composition, body attachment,
filters/materials, broadphase, multiple-body order, CELL/world membership,
CPU-independent `RSQRTSS`, and NGIO-equivalent queries remain **Unknown**. The
candidate is not connected to catalog, provider, CLI generation, or CGID
output.

## 2026-08-23 - Distinguishing nine-ray local capsule corpus

**Confirmed implementation:** GrassOracle 0.3.50 schema 10 preserves the
schema-9 exact identity, hidden-return ABI, complete code-range, sentinel/key,
unattached-body, and post-call mutation checks. Nine fixed project-owned rays
and nine initial fraction bits are declared at
`src/CollisionProbeContract.h:24-64`; capture is at
`src/CollisionProbe.cpp:1609-1720`; validation, semantic hashing, and JSON are
at `src/CollisionProbeContract.cpp:713-790,1141-1165,1374-1404`. The private
summarizer independently requires the same fixed inputs, bounded classes,
fractions, normals, and keys (`tools/summarize_collision_capture.py:20-67,
456-540`).

**Confirmed controlled result:** Three fresh pine05 processes agree on semantic
digest `6814961950f8f6649ea7239717f0930b012cf9f440f251b32e8a780d5b7e5832`
and normalized-summary SHA-256
`cf4a9160623e35d8eb19f2a629507ae15a2533630c97e43278180c322b8a07d9`.
Three fresh pine04 processes agree on semantic digest
`2dd94cdbda1c3d24988a6f9b81b57d0ebe4bd688407fe3f604b9023ed37482f1`
and summary SHA-256
`098a2b91eaa4c6835c7c496867659e74ed858f66020a416a3feb52a926c47c20`.
All six used plugin SHA-256
`a09860a9575306e2b6fd67c3c5044027a2fc9a2a3bebe3deececb42e343c0123`
and the unchanged complete native range digest from F-125.

Both fixtures return hit bits `[1,0,1,1,0,1,1,0,0]`. Their added rays confirm
cap A, inside-start miss, oblique body, clipped miss retaining
initial fraction `0.25f`, and shortened-end miss. The near-axis ray selects
body for pine05 and cap A for pine04. Every hit fraction/normal and every miss
sentinel repeats exactly. The standalone x86 SSE candidate exact-bit tests now
match all 18 outcomes (`offline/tests/NativeCapsuleRayTests.cpp:30-250`).

**Conclusion:** The expanded exact agreement is **Confirmed on the controlled
x86-64 host**. The conventional analytic comparator still matches hit classes
but differs by as much as 169,739 ULP on pine05's near-axis hit; it remains
non-native. True tangency, the exact parallel threshold, degenerate geometry,
arbitrary capsule/ray coverage, processor-independent `RSQRTSS`, filters,
transforms, attachment, broadphase, hit ordering, scene membership, and NGIO
equivalence remain **Unknown**. No modlist validation or CGID output occurred.

## 2026-08-23 - Native local capsule-ray arithmetic candidate

**Confirmed semantic evidence:** A bounded private audit covered the complete
schema-9 main function range already pinned by SHA-256 and each reached local
geometry helper needed by the six observed calls. It identified the closest-
segment start-inside rejection, relative parallel-line threshold
`0x35800000`, capsule-axis threshold `0x34000000`, strict body/cap branch
comparisons, the cap-sphere discriminant path and factor `100.0f`, scalar
`SQRTSS`, and the `RSQRTSS` estimate plus one Newton refinement used for axis
and body-normal normalization. The temporary diagnostic retained no raw code
and was removed before the clean package rebuild.

**Confirmed project implementation:** The standalone contract
`ae-1.6.1170-local-capsule-ray-x86-sse-candidate-v1` explicitly sequences the
observed x86 SSE scalar/vector operations and rejects malformed inputs and
unsupported architectures (`offline/include/ogc/NativeCapsuleRay.h:9-64`,
`offline/src/NativeCapsuleRay.cpp:19-390`). Exact-bit tests use the two
schema-9 capsule inputs and all three fixed rays. On the controlled x86-64 host
the candidate matches every captured hit bit, hit type, fraction, normal, and
miss sentinel for pine05 and pine04
(`offline/tests/NativeCapsuleRayTests.cpp:30-134`). Synthetic validation covers
non-finite input, radius/fraction gates, inside-start rejection, miss sentinels,
and the hardware-arithmetic flag
(`offline/tests/NativeCapsuleRayTests.cpp:137-189`).

**Conclusion:** Exact agreement is **Confirmed for the six existing outcomes
on the controlled host**. The transcription is a research candidate and is not
connected to generation. A CPU-independent model for `RSQRTSS`, broader
boundary/degenerate inputs, filters, transforms, attachment, broadphase,
multiple-hit ordering, CELL/world membership, and NGIO equivalence remain
**Unknown**. The smallest next experiment is a project-owned distinguishing
local-ray corpus that exercises every unresolved branch and records processor
identity without adding any proprietary fixture.

## 2026-08-23 - Exact local direct-capsule ray boundary

**Confirmed source and ABI boundary:** CommonLibSSE-NG commit
`e5c8fe320ff65df5af5ddb697e77d12f17cc5a8d` defines the complete 0x30-byte
`hkpShapeRayCastInput` at `include/RE/H/hkpShapeRayCastInput.h:8-18`: `from`
at 0x00, `to` at 0x10, collision filter information at 0x20, padding at 0x24,
and the collection-filter pointer at 0x28. The project's pinned commit
`b93280e832f263dbef44e44cbe2936622a02f91a` defines the 0x20-byte collector
output and 0x50-byte shape output at
`include/RE/H/hkpShapeRayCastCollectorOutput.h:8-27` and
`include/RE/H/hkpShapeRayCastOutput.h:8-37`, and declares the capsule virtual
boundary at `include/RE/H/hkpShape.h:103-120` and
`include/RE/H/hkpCapsuleShape.h:8-33`.

A private, temporary complete loaded-function-range audit established that the
slot-8 function uses RCX for the shape, RDX for a hidden one-byte `hkBool`
return buffer, R8 for input, and R9 for output; all audited exits write zero or
one to that buffer. The complete unwind range begins at RVA `0xB1F0E0`, is
1,391 bytes, and has SHA-256
`2e4c509daa06a941d414ddae12800c333a3b429c5649e3b75d0c082b8ba511d0`.
No raw code was retained. This evidence rejects a direct call through the
pinned header's ordinary C++ `bool` declaration, which shifts the remaining
arguments under the observed Skyrim ABI.

**Confirmed controlled result:** Schema 9 uses three fixed project-owned local
rays with zero filter information and no collection filter: transverse
`(0,4,0)->(0,-4,0)`, offset `z=4` over the same Y span, and axial
`(-4,0,0)->(30,0,0)`. Output begins with fraction one, NaN normal, invalid
extra/key sentinels, and zero hierarchy index. The capsule remains unattached;
the shape identity, fields, body world pointer, and body shape pointer are read
again after all calls and any change fails closed.

Three final `treepineforest05.nif` runs agree on semantic digest
`32616fc39b32729a18cfeb0a58893f04b29d9b1dfef7b07fd84a7f0b0cee2b2c`
and normalized summary SHA-256
`2d86c07f75631e771268334e23da44567cb13a52630af2b7e058938560a2f33f`.
Three `treepineforest04.nif` runs agree on digest
`cf025c6b315743ce467eab0b850927716184b13a1fc5da20541beba0b1baf9a0`
and summary SHA-256
`2c104f3c07d37e1348f9e41f6a072d72c0b95b97adbaa5f1ac50887c85d9b88f`.
All six used plugin SHA-256
`c59378950e917a6850dde7068ca7d94e0189d1c9ff0e9c7c049c225d5a5592c3`.
Both fixtures return hit bits `[1,0,1]` and extra-info values
`[2,UINT32_MAX,1]`, identifying body, unchanged miss sentinel, and cap 1.
Every shape and hierarchy key remains invalid and every hierarchy index is
zero. Fractions, finite hit normals, and NaN miss normals are bit-identical
within each exact-three group.

**Inference and boundary:** The project-authored conventional analytic
binary32 comparator matches all observed hit/miss and hit-type classes. Its hit
fraction signed-ULP deltas are `[-227,-7]` for pine05 and `[274,0]` for pine04.
It is therefore useful as a distinguishing candidate but is not native-exact.
Exact native fraction/normal arithmetic, degenerate and boundary cases, filter
semantics, transforms, world scale, body attachment, broadphase behavior,
multiple-body ordering, reference/world placement, and NGIO query equivalence
remain **Unknown**. No final modlist or cache output was accessed.

## 2026-08-23 - Distinguishing native capsule transform arithmetic

**Confirmed call boundary:** GrassOracle 0.3.48 schema 8 constructs an
orthonormal `hkTransform` exclusively from fixed project-owned binary32 bits:
columns `(0.36,0.48,-0.8)`, `(-0.8,0.6,0)`, `(0.48,0.64,0.6)` and translation
`(123.25,-55.5,0.03125)`. It calls the already identity-gated capsule's const
`GetAabbImpl` at positive-zero tolerance without changing the shape, body, or
scene attachment. Output starts as NaN; validation requires the exact input
bits and finite, non-inverted XYZ output. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` pins the transform and call layouts
at `include/RE/H/hkTransform.h:8-14`, `include/RE/H/hkpShape.h:103-120`, and
`include/RE/H/hkpCapsuleShape.h:8-33`.

**Confirmed controlled results:** Three fresh isolated
`treepineforest05.nif` runs agree on semantic digest
`e17bf99a0be11a706d28fdac28970f4d4a1e2fd29c5f5934b032020a1eef7b8f`
and normalized summary SHA-256
`aae283f86667c27a77788936dcb0cdbef86e9c60c23b24242f4242c756ff3ff5`.
Three `treepineforest04.nif` runs agree on semantic digest
`8ef21af69c180446c58b1019fea6d3989bdf7a86898df9bd5472c26553c857bf`
and summary SHA-256
`e1acfa848945a8dae5c27d7fbf43df965d1968301549a62c06f6e02e07492122`.
All six used plugin SHA-256
`f8cf5519142a29d3e442cc29285531c57224a753ae68116bb83b63d15afec482`.

The clean-room classifier enumerates all 15 commutative binary addition trees
over translation and three products, rounds each product and addition to
binary32, then performs the already confirmed endpoint min/max and radius
expansion. Pine05 matches two trees and pine04 matches five. Their intersection
is exactly one tree:
`((product0 + product1) + (product2 + translation))`. This association is
**Confirmed for the separate-rounded-multiply/add candidate family and these
two fixtures**.

**Boundary:** The output experiment does not independently exclude a fused
multiply-add implementation that happens to yield the same bounds. The pinned
headers only forward-declare `hkpShapeRayCastInput` and
`hkpShapeRayCastOutput`; they do not authorize constructing either object.
Local ray ABI/behavior, attachment, filters, reference/world transforms,
world-scale use, contacts, normals/fractions, and result ordering remain
**Unknown**. No final modlist was accessed.

## 2026-08-23 - Exact native direct-capsule AABB mapping

**Confirmed source/call boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares
`hkpCapsuleShape::GetAabbImpl` at
`include/RE/H/hkpCapsuleShape.h:8-33`, its inherited virtual slot at
`include/RE/H/hkpShape.h:103-120`, and the two-vector `hkAabb` output at
`include/RE/H/hkAabb.h:7-14`. Schema 7 calls that already identity-gated const
virtual twice on the unattached capsule: once with an explicit identity
`hkTransform`, once with the exact captured rigid-motion transform, both at
positive-zero tolerance. Output starts as NaN and only the declared XYZ min/max
lanes are retained after finite/non-inverted validation.

**Confirmed controlled results:** Three fresh isolated runs of
`treepineforest05.nif` agree on semantic digest
`a030bd09656e48e2900b11ef95232cb60cad07cfe395c6b729448d9cf7a93550`
and final normalized summary SHA-256
`0fe36462ad9d8e2021335ca75c053935145087fe3da5462befc3e82a7a6063c1`.
Three runs of the distinguishing `treepineforest04.nif` input agree on semantic
digest `28d40619b1161cdd468d169dfb112a54dacabbf01c608ce68f477b2b6af7c0f4`
and normalized summary SHA-256
`bc6c258933a50ef53ca16f72653722972ec5c7bb61f14e90a6888ee76d2c874f`.
All six runs used the same plugin binary hash
`c91058a22b11a59a0869f0f2bcf1159d0f7bb99b2541b9a030eacbfb625120c6`.

For both inputs, the native identity bounds equal binary32
`min(endpointA, endpointB) - radius` and
`max(endpointA, endpointB) + radius` on every axis. Their motion bounds also
equal the project comparator that transforms each endpoint by the three
captured Havok XYZ columns with a binary32 barrier after each product/add,
then applies the same min/max radius expansion. Every one of the 24 bound
components matches bit-for-bit. This mapping is **Confirmed for the two
fixtures**. Their numeric values do not distinguish all valid addition orders,
so the exact native accumulation association remains **Unknown** and the
project comparator keeps its explicit `project_f32_v1` label.

**Boundary:** The call proves local/rigid-motion bounds only. It does not prove
the owner-to-Havok conversion algorithm, game-unit/world-scale direction,
reference transform composition, body attachment, filter/layer conversion,
ray or phantom contact behavior, normals/fractions, or hit ordering. No final
modlist was accessed.

## 2026-08-23 - Direct-capsule owner and rigid-motion transforms

**Confirmed source boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares `NiAVObject::local` and
`world` at `include/RE/N/NiAVObject.h:155-156`, the exact 0x34-byte
`NiTransform` fields at `include/RE/N/NiTransform.h:8-29`, `hkpEntity::motion`
at `include/RE/H/hkpEntity.h:98-107`, `hkpMotion::motionState` at
`include/RE/H/hkpMotion.h:72-84`, and its `hkTransform` at
`include/RE/H/hkMotionState.h:10-27`. `hkTransform` contains three
`hkVector4` matrix columns and one translation vector
(`include/RE/H/hkTransform.h:8-14`, `include/RE/H/hkMatrix3.h:7-14`). The
fourth SIMD lanes are not declared 3-by-3 matrix or XYZ translation fields and
are deliberately not captured.

**Confirmed controlled pine result:** GrassOracle 0.3.46 schema 6 traverses
null runtime child slots as absent edges and captures only the declared
transform components after the existing exact owner/body identities pass.
Three fresh isolated demands of
`meshes/landscape/trees/treepineforest05.nif` (private runs
`20260823-capsule-transform-pine-04` through `-06`) agree on semantic digest
`545b38c7cc9c77c0d5d1a9f7467a6dd11a118c694fe2eb815b0f6fa39daa6604`;
their normalized summary SHA-256 is
`b3ea6460c8be17c20a24ed8d534848a061ccc53282205c65cd30149fe1c62f8e`.
The runtime Ni owner local and world rotation, zero translation, and unit scale
bits equal the ignored serialized owner-path fields exactly. Native capsule
radius/endpoints also equal the serialized bits, independently repeating the
F-121 mapping on a second asset.

The meaningful native Havok rotation columns correspond to the runtime Ni
world-matrix columns, but are not bit-identical. Across this fixture the
largest component difference is `2.384185791015625e-7` (`2^-22`); translation
is exactly zero in both representations. This observation is **Confirmed** for
the fixture. The conversion/normalization algorithm and its rounding are
**Unknown**, so the project does not reproduce or label it exact.

**Confirmed negative fixture:** Three final schema-6 demands of the richer
serialized non-identity-translation asset
`meshes/landscape/trees/treeaspen01.nif` (private runs
`20260823-capsule-transform-aspen-07` through `-09`) agree on diagnostic digest
`61476ac44df8cbb88d4e78bd482025811a5718307b9e29e929126af8abf8cf3c` and
normalized summary SHA-256
`7229f7daf9ebcb9990e501f62c7ed13a2051b793fe29ad00772006425db430e4`.
Demand returns seven traversed objects but no collision owner. Its serialized
capsule therefore supplies no runtime transform evidence.

**Boundary:** Owner-to-Havok conversion, nonzero translation and scale,
reference composition, native attachment/membership, filtering, query
behavior, and order remain **Unknown**. No final modlist was accessed.

## 2026-08-23 - Exact direct-capsule loader field mapping

**Confirmed source boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares
`hkpCapsuleShape` as an 0x50-byte object with inherited radius at 0x20 and
`vertexA`/`vertexB` at 0x30/0x40
(`include/RE/H/hkpConvexShape.h:7-28`,
`include/RE/H/hkpCapsuleShape.h:8-34`). The exact AE vtable is Address Library
ID 227306 (`include/RE/Offsets_VTABLE.h:4960`). The same commit exposes world
scale/inverse relocations 188105/187407
(`include/RE/B/bhkWorld.h:40-51`). Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes the serialized
capsule field order already decoded by the project.

**Confirmed controlled result:** Schema 5 admitted reads only after exact
`hkpCapsuleShape` vtable identity and bounded RTTI parsing. Three fresh isolated
`BSModelDB::Demand` processes over the stock
`meshes/traps/trapdartportsingle01.nif` input agree on semantic digest
`2f531007e5d6ee6a288e4b65a4df6e4f7a1ae1387ec987b157455a3520c14545`;
the private normalized summary SHA-256 is
`7e7787f93bd65419785da35abb5eec44a8c837fffee6588174c20f455d9f5d34`.
Native runtime type is 5, radius bits are `0x3da75ce1`, vertex A is
`[0x0,0x3b9905b1,0xb1ea161d,0x3da75ce1]`, and vertex B is
`[0x0,0xbd057295,0xb1ea161d,0x3da75ce1]`. These XYZ/radius bits exactly match
the ignored serialized manifest; W equals radius. World-scale bits are
`0x3c6a161e` (0.0142875f) and inverse bits are `0x428bfb85`
(69.991249f). All three captures are unattached (`bodyWorldNull=true`).

**Confirmed diagnostic scope:** The cell census classifies 2,813 of 4,966
first owner-unavailable cells as exact serialized primitive-ready: 211 box, 1
sphere, 1,842 capsule, and 759 convex-vertices. The remaining 2,153 are not
primitive-ready. Two complete census outputs agree at SHA-256
`76be4b7478988b3193ac20de19314caca0eebb605ab86a8167b75474e61935cb`.
The private selector manifest now retains capsule scalar and
endpoint bits for exact offline/runtime comparison. Only the nine declared
`bhkNiCollisionObject::Flag` bits are retained; undeclared storage bits varied
between otherwise identical fresh processes and are not semantic evidence.

**Boundary:** The single identity-owner fixture confirms loader field mapping,
not owner transform composition, game-space conversion, collision filtering,
CELL attachment, overlap/raycast behavior, ordering, or native scene
membership. Those remain **Unknown**. No final modlist was accessed.

## 2026-08-23 - Bounded direct-CELL collision-slice census

**Confirmed project implementation:** A stable project body namespace now maps
each winning reference ID to `uint64(id)+1`; placed triangle keys use that body
while retaining the owner triangle ordinal. Owner attachment retains the exact
serialized rigid-body collision-filter layer byte. The new cell-local builder
validates physical/authoring/owner snapshots and exact content provenance,
requires a complete eligible direct slice, transforms and canonically sorts its
bodies/triangles, and returns empty geometry on semantic, structural, layer, or
resource failure. Synthetic tests feed a two-reference exterior slice into the
normalized BVH provider and cover unrelated provenance, unsupported layer, and
narrowed aggregate limits.

The diagnostic demand flag permits geometry work when the sole effective
blocker is `largeReferenceMergeUnknown`, but default demand remains unchanged
and neither CELL/reference blocker nor `blockedCell` membership is cleared.
Every successful result retains its unresolved blocker and
`nativeSceneComplete=false`. Public collision-selection output is schema 7 and
names the body-identity contract; `--cell-scene-census` creates no cache or
private manifest.

**Controlled stock result:** The explicit pinned-LZ4 Skyrim.esm, Update.esm,
Meshes1.bsa, then Meshes0.bsa census examined 7,844 referenced cells. Ready
output comprised 1,336 candidate-bearing exterior slices plus one excluded-only
slice, 2,866 placed bodies, and 1,859,729 transformed triangles. All 1,337
successful slices retained native-merge-unknown; native-complete count was
zero. First failures were 1,266 physical-blocked, 236 asset-unavailable, 4,966
owner-unavailable, 38 unsupported identities, and one resource-limited cell;
unsupported-layer, placement-failure, and allocation-failure counts were zero.
Opt-in demand decoded 1,918 of 3,257 demanded asset ordinals once, retaining
635,090 asset-local triangles from 4,535,636 input elements / 10,148,692 bytes.

The full 712,929-row private placement diagnostic also completed twice at its
unchanged 531,567,023-byte size. Stable reference body keys changed only ready
geometry digests, yielding repeat SHA-256
`6f396b5510bf31cb551193670ef71d1ded73a4ee4a53d51ab93cf1c0bf764aa1`;
the prior output remains a distinct historical diagnostic. Both captures are
ignored under `captures/private/`.

**Boundary:** This is real bounded per-cell geometry and provider plumbing, not
native Skyrim collision. RNAM merge/membership, missing shapes, primitive and
filter conversion, MOPP/Havok behavior, neighborhood scope, and query
equivalence remain **Unknown**. No Skyrim process or final modlist was accessed.
See ADR-0030 and `docs/research/nif-collision-direct-cell-scene.md`.

## 2026-08-23 - Compact stock reference-placement closure

**Confirmed project implementation:** Reference-placement summary rows now
retain a finite diagnostic code, optional fixed 32-byte SHA-256, and no dynamic
error/digest buffers. JSON reconstructs the same exact lowercase digest and
human-readable error strings. Unknown placement messages, malformed digests,
row-cap overflow, and JSON-cap overflow remain transactional. Synthetic tests
confirm a total unique diagnostic vocabulary, zero summary string/digest bytes,
unchanged JSON details, deterministic ready digests, and retained-cap failure.
The GNU/Linux row size is 216 bytes, down from 272; 712,929 rows require
153,992,664 rather than 193,916,688 fixed row bytes.

**Controlled stock result:** Two pinned-LZ4 runs over the same explicit
Skyrim.esm, Update.esm, Meshes1.bsa, then Meshes0.bsa inputs completed and
produced byte-identical private placement JSONL: 712,929 lines / 531,567,023
bytes / SHA-256
`53bf7f320c02c0d4af1548eeb33700f9b593704aa3510fde68a9feb08d8fb310`.
All rows carry the v2 normalized placement convention and exact bounded native
rotation contract. Statuses are 634 normalized-ready, 332 owner-unavailable,
50 asset-unavailable, 661,741 physical-blocked, and 50,172 unsupported-
membership. Ready rows total 143,971 transformed triangles. Error counts match
those statuses exactly, non-ready geometry fields are null, and ready rows have
valid AABBs/digests. The disposable repeat was removed after byte comparison;
the first output remains ignored under `captures/private/`.

**Boundary:** This closes the measured summary-retention prerequisite without
raising limits or dropping rows. It does not establish native placement, scene
membership, MOPP execution, collision queries, or CGID effects. The private
JSON is only 5,303,889 bytes below its unchanged 512 MiB cap, so production
cell-scene integration must consume compact rows directly rather than require a
corpus-wide private serialization. No Skyrim process or final modlist was
accessed.

## 2026-08-23 - Normalized CMSD chunk-transform diagnostic

**Confirmed serialized evidence:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` retains a CMSD transform table of
translation plus XYZW quaternion and a 16-bit transform index on each chunk
(`include/bhk.hpp:288-338,1113-1145`; serialized order at
`src/bhk.cpp:629-655`). xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` independently identifies the
translation/quaternion transform record and its table before chunks
(`Core/wbDataFormatNifTypes.pas:1714-1719`,
`Core/wbDataFormatNif.pas:6772-6795`). CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares corresponding runtime
`hkQsTransform` and chunk-index arrays, but supplies no conversion arithmetic.

**Confirmed project implementation:** The local decoder now resolves valid
non-sentinel indices under convention
`normalized-cmsd-chunk-transform-v1-xyzw`. It algebraically normalizes finite,
nonzero quaternions in binary64 without host trig, applies transform translation
after the existing binary32 chunk translation/quantization expression, checks
final binary32 range, counts every serialized transform in input budgets, and
keeps invalid/zero/non-finite/linked input transactional. Synthetic identity,
non-unit 90-degree, ordering, index, non-finite, zero-quaternion, budget, and
repeatability tests pass.

**Controlled stock result:** Two explicit pinned-LZ4 runs over Skyrim.esm,
Update.esm, Meshes1.bsa, then Meshes0.bsa produced byte-identical 3,058-byte
schema-6 output (SHA-256
`eafc325a182e16d0cc5772163e91caf50afb1aad54bbce675932e5a5ca43f8e6`).
All 205 demanded decode attempts are normalized-local ready, with zero geometry
failures/unsupported transforms/references and 41,162 triangles. Input work is
307,583 elements / 679,092 bytes, including 307 newly charged transform
records; the 5,085 viable undemanded assets remain skipped.
Schema 6 names the exact project transform convention in the public event;
catalog-only remains schema 3.

An opt-in private placement-summary attempt failed transactionally at the
existing retained/string storage policy (`cell 11362`, `reference 2219`); no
manifest was published. This is a compact-summary follow-up, not permission to
raise limits or omit rows. No Skyrim process or final modlist was accessed.

**Boundary:** Quaternion interpretation, operation order, and numeric policy
are explicitly project-normalized. Native loader mapping, shape scaling,
rigid/NIF/REFR composition, MOPP execution, materials/filters, triangle order,
scene membership, and query equivalence remain **Unknown**.

## 2026-08-23 - Bounded native REFR rotation offline integration

**Confirmed project implementation evidence:**
`offline/src/NativeRefrRotation.cpp` ports only the promoted clean-room
`native-refr-transform-f32-v1` contract into the C++ core. It uses explicit
binary32 operation barriers, deterministic nearest-even integer selection in
the bounded reduction range, signed-zero-preserving bit operations, the exact
captured constants, and right-associated matrix construction. Direct C++
tests reproduce the Python oracle's signed-zero, tiny-threshold, normal-path,
noncommuting fixture, and association-discriminator output bits exactly.
Non-finite input and the unimplemented large/table argument domain return
distinct non-ready statuses. A disposable deterministic cross-language harness
also matched C++ status/matrix output to the Python oracle for 4,101/4,101
cases (4,096 random bounded triples plus five boundary cases).

`PlaceNifCollisionReference` now retains the exact nine native matrix bits and
uses their transpose for the pre-existing active column-vector diagnostic.
The remaining multiplication by normalized owner vertices, XSCL, and DATA
translation remains project-owned binary64 staging behavior. JSONL labels both
the v2 placement convention and exact rotation contract. Focused placement and
authoring-inventory tests pass without accessing Skyrim, a final modlist, or
private captures.

**Boundary:** This confirms parity between the independently tested C++ port
and the already promoted bounded comparator. It adds no evidence for NiAV/NIF
owner composition, point-application convention, scale/translation order,
Havok conversion, collision-body identity, CELL attachment, scene membership,
or CGID collision behavior.

## 2026-08-23 - Exact six-reference runtime fixture closure

**Confirmed runtime evidence:** The initial exact-Tamriel run completed its
private manifest and all seven code ranges but sampled only persistent REFR
`0x000FF3F8`; queuing capture immediately after the asynchronous load was too
early. Waiting for `TESCellFullyLoadedEvent` proved the exact CELL loaded, and
the per-reference `TESCellAttachDetachEvent` stream proved all six allowlisted
IDs were instantiated even though five temporary objects were absent from the
global form table and retained cell list by the later task. Capturing each
exact event object immediately, with full object-span, parent CELL, type,
angle-bit, finite-output, and duplicate checks, closes that lifetime gap.
Repeated attach notifications are idempotent by unique FormID; unrelated
runtime occupants are outside the exact allowlist and never enter samples.

Three fresh final-source captures using Release plugin SHA-256
`fb7aaf6a007e1945beeead8a2b7b3675d2f23103aeb39c837604a30e21bc70a0`
each completed with an exact owner-only manifest, cleanup, status `ready`, six
sorted samples, identity/X/Y/Z/noncommuting coverage, and seven complete code
ranges. The bounded native comparator found one mathematical convention class,
54/54 exact matrix bits, and two bit-exact representation aliases. Normalized
semantic SHA-256 is
`e1161b701c316a2aef5885ea2ca4f1cc3bf52badb979cec3dd00c0b4faa726e1`.
All normalized semantics agree at that same SHA-256, process tokens are
distinct, and the strict analyzer reports `promotion_gate=true`. The bounded
normal-domain convention is therefore **Confirmed/promoted**. The unimplemented
large/table trig path and REFR-to-NiAV/collision-body composition remain
outside this conclusion.

## 2026-08-23 - Clean-room binary32 native transform comparator

**Confirmed implementation/test evidence:** The summarizer now provides the
bounded `native-refr-transform-f32-v1` comparator. Its f32 conversion uses
explicit IEEE binary32 pack/unpack barriers after every documented arithmetic
operation; it implements the tiny path, split-pi reduction, nearest-even
integer reduction, and the four-coefficient Horner chain with the audited bit
constants. The matrix candidate is the exact right-associated
`Rx(-x) * (Ry(-y) * Rz(-z))` convention with left-associated binary32 sums
inside each matrix element. It never calls host `sin`/`cos` for promotion.

The comparator supports only finite lanes with `abs(v) < 10000.0f`, including
the cosine lane `f32(abs(x) + pi/2_f32)`. Unsupported/non-finite lanes produce
an explicit domain reason and no promotion result. The prior host-float64
epsilon comparison remains a named diagnostic and is permanently
non-promotable. Promotion requires all supported samples, exact 9-lane
matrix bits, one canonical mathematical equivalence class, an explicitly
identified best bit-exact representation, complete sample/code gates, and
three-run semantic agreement.

**Confirmed aggregate validation:** Existing approved archived runs 7--9 were
consumed through the explicit schema-1 migration/tooling boundary only. The
normalized aggregate had 295 samples and `2655/2655` exact native matrix bits
with `max_abs_error=0.0`; it remained `inconclusive`/non-promotable because
the archived migration forces partial code evidence. No raw values or private
paths were emitted. The later three exact six-reference runs agree at 54/54
bits for their bounded inputs. Native all-finite-domain coverage remains
**Unknown**.

## 2026-08-21 - Exact six-reference Tamriel transform fixture

**Confirmed offline stock evidence:** The controlled fixture is now Tamriel
worldspace `0x0000003C`, exterior cell coordinates `(5,35)`, and exact CELL
FormID `0x0000392C`. The audited stock cell has exactly six group-9 children,
all static REFR records. The deterministic sorted set is
`0x000FF3E0` (X-only), `0x000FF3E1` (identity), `0x000FF3F7` (Y-only),
`0x000FF3F8` (noncommuting XYZ), `0x000FF402` (Z-only), and `0x00100591`
(Z-only), with the exact input angle bits recorded in the fixture contract.

**Confirmed implementation, revised 2026-08-23:** The plugin resolves the exact
worldspace and coordinates, requires the resolver's CELL FormID to equal
`0x0000392C`, and selects only those six FormIDs from bounded attachment events
with parent CELL and Reference form-type checks. Duplicate, missing,
wrong-cell, unreadable, non-finite, and changed expected samples make selection
incomplete; unrelated runtime occupants never enter output. The schema-2
fixture identity is
`tamriel-cell-0000392c-transform-set-v1`. The default summarizer requires the
new identity and cell plus the exact six-ID/angle-bit set; the old Riverwood
identity remains only in the explicit schema-1 partial migration boundary.

**Confirmed prior capture context:** The prior post-tail controlled capture
was operationally `ready` with 295 samples, seven complete ranges, and all
three completeness flags true, but its sample shape lacked X-only input and it
had zero exact matrix classes. Its normalized semantic SHA-256 was
`acf8f61e8ebf46efbc9238919fc158c517ed1959adee6ddcbaedadf8a9590023`. It is
not relabeled as the new fixture and no repeat or promotion was performed.
Runtime resolution/loading of this exact stock cell and bit-exact native
sin/cos equivalence remain **Inference** until a later authorized capture; no
private path, token, raw bytes, or modlist was accessed.

## 2026-08-21 - Direct tail-transfer closure correction

**Confirmed capture evidence:** One post-edit isolated schema-2 capture
completed operationally with owner-only artifacts and an exact manifest in 19
seconds. Its normalized result is `partial-code` with 295 samples, six code
ranges, complete sample selection, and incomplete direct-callee/control-flow
completeness. Both prior exact leaf fallbacks were accepted. The
`0x153B7A0..0x153B7F8` range still failed `branch_out_of_range` because
reachable E9 tail jumps at site RVAs `0x153B7C8` and `0x153B7F1` both target
`0x153C450`; no third range appeared. The observation remains non-promotable:
the X-only input was false and the exact matrix-class count was zero. No repeat
was justified.

**Confirmed PE metadata:** Read-only bounded exception-directory analysis of
the already pinned controlled executable identifies exactly one x64
`RUNTIME_FUNCTION` interval covering RVA `0x153C450`, exactly
`[0x153C450,0x153CD10)`, length `0x8C0`. This is unwind-backed metadata, not a
third unwind-less leaf. The project PE checker now optionally verifies an
exact expected covering interval while emitting only aggregate metadata.

**Confirmed implementation:** Reachable direct unconditional near/short JMPs
that leave their current range now produce structured tail-transfer edges
without local fallthrough. The bounded closure resolves each through primary
`RtlLookupFunctionEntry`, requires the exact unwind begin, deduplicates exact
intervals, rejects overlap/cap/overflow/unresolved edges, and preserves the
two-entry no-unwind leaf fallback only for its original targets. Direct
conditional branches remain conservative: an out-of-range target is partial.
The legacy schema-2 `direct_callee_complete` field now covers bounded direct
CALL and unconditional tail-transfer closure.

**Inference status:** Matching loaded `RtlLookupFunctionEntry` behavior and
post-edit tail-closure runtime success remain **Inference** until a future
authorized capture. No private raw bytes, paths, final modlist, or promotion
were accessed.

## 2026-08-21 - Demand-filtered CMSD authoring materialization

**Confirmed:** `BuildCollisionAuthoringInventory` now performs a bounded,
deterministic demand prepass over the immutable `PhysicalReferenceIndex`.
Only a bound reference classified as `directCellCandidate` marks its asset for
CMSD local-geometry work. NPC rows, blocked cells, persistent group 8,
visible-distant group 10, unsupported groups, and missing bindings never create
demand. A shared asset is still decoded at most once when any eligible row
demands it. Asset demand is retained directly from that prepass even when a
catalog/owner structural failure prevents decoding; each reference instead
reports raw demand only when it is itself an eligible bound direct candidate.

**Confirmed:** Structural asset diagnostics are retained regardless of demand.
Only an otherwise decoded, sole-owner, serialized-ready MOPP/CMSD chain can be
skipped, and it receives explicit `notDemanded` status. Skipped assets add zero
CMSD input elements/bytes, triangles, or retained geometry capacity. A direct
candidate cannot observe `notDemanded`; an internal mismatch is transactional
`invalidInput`. Existing caller input/triangle/retained-byte caps remain
unchanged, and a demanded over-cap chain still fails at the prior limit.

**Confirmed CLI contract:** The full `collision-asset-selection` diagnostic is
now schema 5 and distinguishes raw demanded asset ordinals from
`authoring_assets_geometry_decode_attempted` and
`authoring_assets_geometry_decode_skipped_not_demanded` counts for otherwise
decodable sole-owner assets, alongside requested CMSD input-work totals. The
aggregate `--catalog-only` event remains schema 3.
Private reference output exposes reference demand and prefixed asset demand/
status fields. These facts describe only bounded offline authoring work; they
do not establish units, native MOPP execution, transforms, runtime membership,
queries, or collision generation.

**Confirmed stock evidence:** The authorized pinned-LZ4 two-master selection
(`Skyrim.esm`, `Update.esm`, `Meshes1.bsa`, and `Meshes0.bsa`) completed twice
with byte-identical schema-5 public output (SHA-256
`a3c7c50acbf72df610a2d7785cb191e5afd9b7232d6cbabe25ff8f8f1321a03e`; 2,986
bytes). It reported 8,141 distinct assets, 8,135 decoded assets, 7,917
collision owners, 5,722 serialized-ready MOPP owners, and the unchanged exact
primitive catalog totals of 1,896 owners / 1,719 serialized-ready owners
(362 box, 18 sphere, 214 capsule, 1,302 convex-vertices). Of 5,290 otherwise
valid sole-owner CMSD assets, 311 asset ordinals were raw-demanded, 205 decode
attempts were made, and 5,085 were skipped as `notDemanded`. Structurally
failed bound direct candidates remain raw-demanded but are not decode attempts;
reference demand is independently true only for bound direct candidates. The
attempted set requested 307,276 input elements / 669,268 bytes. All 205
attempted assets then retained the existing `unsupportedTransform` blocker, so
the authoring result had zero materialized triangles and zero ready assets.
Primitive serialized authoring asset statuses were ready 1,161, catalog
unavailable 6, zero owners 1,084, multiple owners 417, and owner-not-ready
5,473. Primitive serialized reference statuses were ready 155,850, catalog
unavailable 11, zero owners 152,305, multiple owners 23,273, owner-not-ready
331,581, and missing binding 49,909; typed reference kinds were 14,974 box,
618 sphere, 40,310 capsule, and 99,948 convex-vertices.
This demonstrates work filtering and deterministic output, not native
collision or query readiness. The final two runs took 2.64 s and 2.62 s; no private
manifest or runtime process was used.

## 2026-08-21 - Initial exact cfg01 leaf-range fallback boundary

**Confirmed earlier cfg01 evidence:** The final instruction-aware decoder
proved the target and all four then-captured code ranges individually
complete. That earlier transitive closure had two unresolved direct-call
destinations because Windows unwind lookup returned no entry: REL `24374` resolves the expected
start RVA `0x3A8DF0` and REL `24375` supplies expected exclusive envelope end
RVA `0x3A8E10`; REL `109629` resolves `0x153B7A0` and REL `109630` supplies
`0x153B7F8`. The observed call-site RVAs are `0xD198ED`, `0xD19930`,
`0xD1998E`, and `0x3BF521`. These are normalized private-capture facts; raw
bytes and private paths are not retained here.

**Historical implementation contract:** `RefrTransformLeafRange` then
contained the initial exact allowlist and a pure validator. Runtime fallback resolution
uses both CommonLib `REL::ID` endpoints, requires the direct target to equal
the resolved and expected start, checks exact expected RVAs and ordering,
bounded module/readable/executable state, and rejects any address in the
envelope covered by a Windows unwind entry. The next-ID endpoint is treated
only as a bounded envelope. Accepted envelopes are then analyzed from their
exact start by the existing Zydis CFG; any escape, decode failure, or cap stays
partial. The general `RtlLookupFunctionEntry` path remains primary.

**Historical inference/design status:** The fallback was intentionally scoped to the
controlled pinned executable/Address Library/plugin identity gates; its
allowlist is not a generic nearest-ID or arbitrary unwind-less fallback. Pure
tests covered those exact specs, every validator rejection, and CFG
escape/failure.
At that historical design boundary, the design was not native-capture-confirmed;
no follow-up capture, final modlist validation, or promotion had yet occurred.

## 2026-08-21 - Instruction-aware REFR review corrections

**Confirmed implementation:** Undefined Zydis mnemonics `UD0` and `UD1` now
fail closed with the existing privileged/undefined reason alongside `UD2`.
Transaction instructions are explicit conservative edges: `XBEGIN` and
`XEND` report unsupported control flow and `XABORT` reports an unresolved
transfer. Zydis 4.1.1 classifies `JRCXZ`, `LOOP`, `LOOPE`, and `LOOPNE` as
`ZYDIS_CATEGORY_COND_BR` with short branch type; the analyzer explicitly
covers these forms as conditional target-plus-fallthrough paths.

**Confirmed entry invariant:** The native probe now rejects the Address
Library target unless it equals the exact `RtlLookupFunctionEntry` begin. Each
resolved out-of-range direct call must likewise resolve to the unwind begin;
an interior/funclet target marks both completeness flags false and is not
queued. The pending closure copies its work item before possible vector growth,
eliminating the prior reference-invalidation hazard. No arbitrary interior
entry coverage is claimed.

**Confirmed validation:** Added non-elidable UD0/UD1, transaction, JRCXZ/LOOP,
and reverse worklist-order middle-target tests. Fresh pinned-container Debug
and Release/NDEBUG `BUILD_TESTING=ON` trees built the plugin and all four
registered CTest targets (Windows test execution is unavailable without Wine).
The final native strict-Werror Zydis test passed; Python discovery passed
67/67, compileall, shell syntax, and `git diff --check` passed. Existing
private retry bytes were not reread; no Skyrim process, capture, final modlist,
or promotion was used.

## 2026-08-21 - Instruction-boundary-aware native REFR control-flow analysis

**Confirmed implementation:** `src/RefrTransformControlFlow.cpp` now decodes
reachable x86-64 long-mode instructions with Zydis 4.1.1, claims exact byte
boundaries, and explores a bounded worklist from range offset zero. Conditional
relative branches enqueue both in-range target and fallthrough; unconditional
relative branches enqueue only the target; near relative calls are returned
with call-site offset/length/displacement/destination and enqueue both the
in-range callee entry and fallthrough. A relative destination must remain in
the exact range and land on a decoded boundary. Near `RET` is terminal.

**Confirmed fail-closed behavior:** Decode failure/truncation, branch overflow
or outside-range destinations, middle-of-instruction targets, overlapping
claims, instruction/worklist/range caps, indirect or far calls/jumps, far or
privileged returns, interrupt/syscall/system/undefined transfers, and
unclassified branch categories report deterministic `FailureReason` evidence
and cannot complete. Loops are bounded by boundary ownership and queue
deduplication. Only reachable instructions are decoded; unreachable padding is
not treated as execution evidence.

**Confirmed integration:** `RefrTransform.cpp` no longer scans raw bytes for
`E8`/`FF`. It processes each exact unwind range through the analyzer and
recursively resolves decoded out-of-range direct calls through a bounded
64-callee closure. Exact `(entry,begin,end)` duplicates are deduplicated;
inconsistent overlaps, unresolved calls, caps, and unsafe analyzed ranges
fail both closure and control-flow completeness. Schema 2, sample selection,
capture runner, promotion requirements, and offline placement/collision/CGID
behavior remain unchanged.

**Confirmed evidence and validation:** The vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` selects Zydis port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138`, version 4.1.1 port-version 1.
Official Zydis tag commit `a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`
defines `ZydisDecoderDecodeFull` at `include/Zydis/Decoder.h:257-259`,
branch types and instruction metadata at `include/Zydis/DecoderTypes.h:416-438`
and `:1066-1088`, and operand kinds at `include/Zydis/SharedTypes.h:203-234`.
The pinned container installed/link-checked `zycore` and Zydis, built the
plugin package, and standalone strict-Werror control-flow tests passed against
the same official API. No Skyrim process, profile, final modlist, or runtime
capture was accessed.

## 2026-08-21 - REFR runner finalization hardening correction

**Confirmed implementation:** The post-capture state machine now bounds the
dedicated wineserver shutdown, launcher graceful/TERM/KILL windows, and child
reaping. It removes a runtime child only after exact owned-process cleanup is
observed; otherwise it retains residue and returns nonzero. Normal and
abnormal/signal exits use the same bounded finalization path where initialized.
Preflight refusals write a truthful `not-launched` record when the capture child
and identity snapshot are available.

**Confirmed security contract:** Metadata and `SHA256SUMS` are secure-written,
readback identity/hash verified, and the manifest is checked against exactly
the existing expected top-level artifacts (the manifest itself excluded).
`proton-logs` remains optional diagnostic output and is intentionally outside
the success manifest. A success status requires the completion/schema gates,
required artifact preservation, cleanup, verified metadata, and verified exact
manifest; write/readback failure is explicit non-success.

**Confirmed executable validation:** Synthetic fixtures cover missing artifacts,
metadata and manifest write failures, TERM/abnormal exits, a hanging
wineserver/launcher path with a finite deadline, and exact manifest checks.
Discovery tests cover historical/standard candidates, unsafe modes, bounds,
hardlinks, oversize files, and the rule that any observed symlink prevents a
valid result even if another candidate exists. A hostile same-UID namespace
replacement between path checks remains outside the portable path API
guarantee; identity revalidation still rejects ordinary replacement.

## 2026-08-21 - REFR runner finalization recovery and one valid retry

**Historical implementation note:** The isolated REFR runner now redirects Gamescope
output to its dedicated runtime child and waits through a bounded graceful
shutdown window before TERM/KILL escalation. Its finalizer runs best-effort,
discovers exactly one owner-only regular `GrassOracle.log` under the isolated
Documents root without following symlinks, attempts to preserve safe
Oracle/Gamescope/INI artifacts, writes explicit outcome/boolean metadata when
initialized, and hashes exactly the existing expected top-level artifacts.
Missing, multiple, symlink, hardlink,
oversize, unsafe, and changed log candidates are explicit failure statuses.

The earlier validation counts in this historical entry predate the finalization
fixture correction. The earlier completed schema-1 runs' shared
Proton/GStreamer warnings are not assigned causal significance; they were
present in successful bounded captures as well.

**Confirmed retry sequence:** The first post-hardening invocation was refused
by the runner after an unrelated Skyrim process appeared between read-only
checks. No game launch occurred: a disposable owner-only runtime child had
already been created and cleanup removed it, leaving only the empty owner-only
capture directory as retained no-launch, non-evidence. After that process exited
naturally, the next new child was the
only actual game launch in this recovery and completed with
`capture_complete=true`, `failure_stage=complete`, and true launch, Oracle-log
discovery/preservation, completion-marker, schema-record, Gamescope, INI,
required-artifact, and cleanup booleans. Its exact expected artifact hash list
verified successfully with owner-only regular files and no symlinks; no runtime
child remained after cleanup.

**Normalized single-run result:** The valid retry's schema-2 record has
`status=partial-code`, 295 samples, three code ranges,
`direct_callee_complete=true`, `sample_selection_complete=true`, and
`control_flow_complete=false`; the target range is incomplete while both
direct-callee ranges are complete. This is valid partial evidence for the
runner/capture boundary, not a promotion input. The strict three-run analyzer
was not run across this single record, and no semantic digest, candidate class,
or native promotion is claimed.

## 2026-08-21 - Corrected-schema native REFR capture safe-failure boundary

**Confirmed preflight:** The tracked tree was clean at commit
`32c7da4f8543a1fdd649a189ab812badbc7863a8`; the pinned Skyrim executable and
Address Library hashes matched the runner contract, the project container
rebuild produced the current `GrassOracle` 0.3.43 plugin, and the focused
summarizer/runner-containment tests passed 12/12. The runner's pre-existing
Skyrim-process refusal guard was clear before launch.

**Confirmed private diagnostic:** One fresh isolated launch copied only the
authorized executable/plugin/Address Library inputs into a new owner-only
runtime child. The private Proton diagnostic shows SkyrimSE and the rebuilt
plugin loaded, but the controlled fixture did not emit a schema-2 capture
record or completion marker within the runner's bounded 120-second wait. The
runner cleaned the dedicated runtime/process and then failed closed while
trying to snapshot the absent `gamescope.log` artifact.

**Invalid/non-evidence:** This attempt has no valid capture record, so it was
not passed to the default three-run analyzer. No schema-2 metrics, semantic
digest, observation shape, candidate class, or promotion result can be
claimed. No second or third launch was attempted after the runner failure.

**Unknown/blocked:** The native transform convention remains Unknown and
`normalized-reference-space-v1-rz-ry-rx`, owner/reference placement,
collision, and CGID behavior remain unchanged. The smallest decisive next
step is to correct or independently validate the runner's incomplete-capture
artifact path (including bounded UI/fixture startup diagnostics), then repeat
three fresh sequential schema-2 launches under the same refusal and cleanup
guards. No game process was touched outside the dedicated child, and no
private path, raw log, or raw code is promoted into public evidence.

## 2026-08-21 - Exact direct primitive collision-shape catalog

**Confirmed:** The pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes base-first serialized
layouts for `bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
`bhkConvexVerticesShape` at `include/bhk.hpp:531-578,610-642,684-698` and
`src/bhk.cpp:111-117,151-163,196-202`, with Vector3/Vector4 and NiVector details at
`include/Object3d.hpp:89-106` and `include/BasicTypes.hpp:606-649`.

**Implementation confirmed:** A parallel exact primitive chain decodes the
existing collision-object/rigid-body prefix and direct leaves only. It retains
material/radius, opaque padding/property bits, finite vectors, independently
bounded convex vertex/normal vectors, and exact block EOF. Null/range/cycle/
wrong references, wrappers, truncation, trailing bytes, non-finite values,
invalid counts, caller-narrowed caps, and aggregate storage failures remain
fail-closed. The catalog joins optional typed primitive results and counters
without changing MOPP/CMSD statuses, triangle readiness, or CGID inputs.

**CLI contract confirmed:** Aggregate-only catalog mode is mutually exclusive
with `--private-manifest`, `--private-reference-manifest`, and
`--private-reference-placement-manifest`. The parser reports a stable
nonzero error immediately after argument parsing, before required plugin or
asset-source checks, private-path validation, or plugin/catalog work. Focused
CTest coverage exercises both separated and `=` option forms for all three
private outputs, standalone catalog-only help parsing, and the absence of
private output files.

**Unknown:** Havok/native units, filter/material conversion, primitive shape
conversion, owner/world/body composition, scene membership/order, overlap/ray
semantics, and native numeric equivalence. No runtime or proprietary capture
was needed; stock aggregate validation remains a separate offline-only census.

**Confirmed stock census:** The pinned-LZ4, read-only `--catalog-only` command
over the documented project `Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`,
and `Skyrim - Meshes0.bsa` sources decoded 8,135 of 8,141 distinct selected
assets and found 7,917 collision owners. Existing MOPP decoding yielded 5,722
serialized-ready owners. The primitive catalog retained 1,896 direct owners:
362 boxes, 18 spheres, 214 capsules, and 1,302 convex-vertices; 1,719 were
serialized-ready and 177 were exact payloads with semantic-unsupported status.
This is serialized coverage only and does not promote native collision,
triangle, scene, query, or CGID behavior.

## 2026-08-21 - Primitive serialized catalog in authoring inventory

**Confirmed:** `BuildCollisionAuthoringInventory` now carries the catalog's
direct-primitive result as a parallel, typed serialized-catalog dimension.
Each owner retains only primitive status, chain presence, semantic blocker
bits, typed leaf kind, and bounded error text; primitive shape arrays and
serialized payloads remain owned solely by the immutable catalog. Each asset
reports an aggregate primitive serialized status, ORed blocker mask, and sole
owner kind when unambiguous. Bound references receive the asset status, while
missing bindings remain a separate explicit counter.

**Confirmed:** The primitive decoder has one intentional semantic failure that
retains a fully decoded typed chain: `unsupportedConstraints`. The authoring
owner now preserves that raw chain status separately from its aggregate
`ownerNotReady` serialized-catalog status, including exact blockers, kind, and
error. Ready and constrained chains count toward typed shape/kind totals, but
only `serializedReady` counts toward serialized-ready totals. Every other
primitive decoder failure is chainless; CMSD-only statuses such as
`unsupportedNamedMaterials` and `unsupportedConvexPieces` fail catalog
accounting validation rather than being silently accepted.

**Confirmed:** Before any inventory output is produced, the join recomputes
primitive owner/ready/kind/unsupported totals from the source catalog and
compares them with every catalog counter. Unknown primitive statuses, chain
status/chain mismatches, missing serialized-ready chains, counter disagreement,
and kind-accounting overflow return transactional `invalidInput`. Existing
MOPP/CMSD statuses, triangles, input-work counters, and authoring behavior are
unchanged for the same inputs. Focused fixtures dynamically exercise box,
sphere, capsule, and convex-vertices propagation, MOPP-only and all explicit
non-ready classes, retained error-string capacity, deterministic repeats, and
malformed catalog cases. The same fixture invokes the production private
reference serializer and asserts both raw and aggregate primitive status fields.

**Confirmed CLI contract:** The public `collision-asset-selection` event is
now diagnostic schema 5 and adds only aggregate fields with explicit
`primitive_serialized_*` names. The aggregate-only `collision-asset-catalog`
event remains schema 3. The opt-in private reference manifest includes
per-reference, asset, and owner primitive status/blocker/kind/error metadata;
neither boundary claims conversion, units, transforms, scene membership,
query semantics, or generation readiness.

## 2026-08-21 - Corrected native REFR evidence boundary

**Confirmed:** Review corrections now project only approved nested sample
fields, report candidate aliases by the canonical reverse/sign/transpose
equivalence class, and keep X-only as an independent observation-shape gate.
Target and direct-callee ranges carry conservative control-flow completeness;
unsafe/truncated relative transfers and `FF /2`, `FF /3`, `FF /4`, or `FF /5`
forms are partial rather than silently complete. The pure classifier is in the
plugin build and CTest, whose checks are explicit under Release/NDEBUG.

**Confirmed:** The opt-in `--legacy-schema-1-partial` summarizer command
accepts only the known bounded schema-1 shape, rejects unknown nested/private
fields, migrates in memory with `control_flow_complete:false` and
`status:partial-code`, and reproduces the archived runs' corrected semantic
SHA-256 `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`:

```text
python3 tools/summarize_refr_transform_capture.py --legacy-schema-1-partial \
  captures/private/refr-transform-run7/GrassOracle.log \
  captures/private/refr-transform-run8/GrassOracle.log \
  captures/private/refr-transform-run9/GrassOracle.log
```

The command writes only normalized public output; it does not rewrite the
private records.

**Confirmed:** The runner uses `umask 077`, owner-only roots, held no-follow
descriptors or identity snapshots at private input-copy/write/launch/cleanup
boundaries, and randomized quarantine cleanup. A detected basename or
quarantine identity replacement fails closed and leaves residue; this is
scoped to a fresh owner-only private root and does not claim protection from
an adversarial same-UID process racing the namespace. Existing capture
permissions were already `0700` directories/`0600` regular files. Five
existing private Address Library files under `runtime/private` changed from
`0644` to `0600`; executable bits in the rest of runtime/private were not
recursively changed.

**Unknown/blocked:** Archived runs 7-9 are schema-1 records lacking corrected
control-flow metadata. In-memory migration is deliberately `partial-code` and
inconclusive (one admissible class, two aliases, no exact class, no X-only).
An unrelated Skyrim process was observed during recovery, so no fresh runtime
capture was attempted or touched.

## 2026-08-20 - Bounded native TESObjectREFR transform probe

**Question:** Can Skyrim 1.6.1170's native `TESObjectREFR::GetTransform`
rotation behavior be observed safely enough to decide whether the current
project-normalized REFR placement convention is native?

**Confirmed source boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares REFR angle/location and
`GetTransform` at `include/RE/T/TESObjectREFR.h:73-81,428`; its implementation
resolves Address Library ID 19753 at `src/RE/T/TESObjectREFR.cpp:496-500`.
`NiMatrix3::SetEulerAnglesXYZ` at `src/RE/N/NiMatrix3.cpp:85-109` remains a
candidate formula only. The private audited Address Library maps ID 19753 to
RVA `0x2E8890`; ID 19754 is deliberately not used as an end bound.

**Implementation (Confirmed):** `src/RefrTransform.cpp` adds an opt-in mode
that validates the exact loaded function interval with
`RtlLookupFunctionEntry`, checks executable/readable ranges, hashes the target
and bounded in-module direct callees, and marks unsafe/truncated relative
transfers and indirect `CALL`/`JMP`/far `JMP` forms incomplete at range level.
It calls `GetTransform` only for loaded
static REFR records with parent CELL identity after the archived controlled
Riverwood fixture load. It restricted samples to that CELL and kept the lowest
FormID
set under a bounded visited-reference cap, avoiding traversal-order selection;
dynamic ACHR records are excluded because actor movement changed repeated
locations.
It emits fixed-width input/output float bits and no public raw code.
`scripts/run-oracle-refr-transform-isolated.sh` pins the executable and
private Address Library hashes and creates a fresh runtime/private Proton
prefix. `tools/summarize_refr_transform_capture.py` requires exactly three
distinct runs, rejects malformed/duplicate/inconsistent/partial evidence for
promotion, and tests Euler order/sign/transpose candidates.

**Synthetic validation (Confirmed):**
`tests/test_summarize_refr_transform_capture.py` covers three-run agreement,
axis/noncommuting discrimination, wrong runtime/identity, malformed bounds,
truncated samples, duplicate ranges/tokens, partial status, and raw-code
rejection. The matrix candidate set exposes an intentional transpose plus
all-axis-sign symmetry; it is retained as ambiguity rather than promoted.

**Native repeat result (Confirmed as capture evidence, not promotion):**
Private runs `refr-transform-run7`, `refr-transform-run8`, and
`refr-transform-run9` are archived schema-1 records with a distinct process
token, 295 samples, and three ranges each. Their legacy normalized semantics
agree at SHA-256
`515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
The stable normalized code-range digests are target RVAs `0x2E8890`:
`728bf839a3572a75e65268fa5a459f73e1847d48c7adc55f635cb38d0909e301`,
`0x3BF500`: `f717ad0a09b1fba4f7eb6b27a9375888034371355384684b853221118c33bcad`,
and `0xD198C0`:
`35ccf95db216c0cddd1689ca8d6813af698071231a0702b7c7ae5854ab5e4d65`.
The fixture supplies identity, Y-only, Z-only, and finite noncommuting XYZ
inputs but no X-only input. Conservative in-memory migration adds the corrected
control-flow field as false and classifies all three as `partial-code`; the
schema-2 normalized semantic SHA-256 is
`1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`.
The corrected analyzer reports one admissible equivalence class with two
aliases and no exact class, so `gate_satisfied=false`. X-only remains an
independent shape requirement and cannot resolve the alias. Translation equals
the recorded location bits and output scale equals input scale in these
records, but these observations do not establish root, scene, Havok, or
collision-body behavior. A live corrected-schema repeat is blocked while an
unrelated Skyrim process is running; it was not touched.

**Conclusion (Unknown):** The bounded native capture is repeatable, but no
native runtime transform convention has been promoted. The existing
`normalized-reference-space-v1-rz-ry-rx` convention stays diagnostic.
REFR-to-NiAV/root and collision-body composition require separate fixtures
and remain Unknown. Raw runtime artifacts belong only under ignored
`captures/private/`.

## 2026-08-20 - Exact Soul Cairn missing-VHGT initializer

**Question:** Can the four Dawnguard Soul Cairn primary-LAND placement failures
be completed from an exact loaded initializer contract without neighbor data,
allocator assumptions, or a WRLD-only approximation?

**Evidence (Confirmed):** `GrassOracle 0.3.42` admitted only Skyrim
`1.6.1170.0`, used the private Address Library copy at
`runtime/private/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin`
(SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`), and
captured the exact ID 18788 range `0x2ACF00..0x2AD0E0` (`0x1E0` bytes). The
second controlled log is private run
`captures/private/20260821T022739Z/`, with log SHA-256
`4a6db8aca3ed4694b945a1c9e055d100f0d5acaa4ad4124412c2c73384834768` and
summary SHA-256
`5737ca685cee3f5a97d43e44937152a9a3a47027ef3029cb1a3ffe07f153a1fe`.
Raw code bytes are ignored private artifacts and are not committed.

Only direct callees with exact complete bounds were followed: ID 18802
`0x2AEC50..0x2AEF00`, ID 18960 `0x2B69F0..0x2B6A20`, ID 20483
`0x3077A0..0x3077F0`, and the six-byte ID 109694 thunk
`0x153CF48..0x153CF4E`. The allocation body explicitly writes the `0x49D0`
size's `+0x4888/+0x488C` extents, `+0x49B8` storage, and `+0x49C0=0`; the
coordinate callee copies or zeros the two CELL XCLC dwords; the default-height
callee returns the audited WRLD default path. ID 18788 then writes all four
289-float planes from that default, all four packed-normal planes as
`[0,0,127]`, all four color planes as `[255,255,255]`, and clears all four
percent planes through the exact thunk. This closes the relevant loaded fields
without claiming allocator zero-fill or neighbor borrowing. The pinned
CommonLibSSE-NG checkout at commit
`b93280e832f263dbef44e44cbe2936622a02f91a` defines the corresponding
`LoadedLandData` offsets at
`research/upstream/commonlibsse-ng/include/RE/T/TESObjectLAND.h:62-82` and
WRLD default-land-height at
`research/upstream/commonlibsse-ng/include/RE/T/TESWorldSpace.h:200-221`.

**Implementation (Confirmed):** `offline/src/LandscapeRecords.cpp:158-277`
adds one immutable approval context for the exact four-record/state guard and
initializes the represented primary height, normal, and color planes. The
context carries winning LAND/CELL/WRLD source plugin/index provenance and the
effective WRLD contract: DNAM land-height bits `0x00000000`, raw WNAM
`0x0000003C`, resolved parent `Skyrim.esm:00003C`, and PNAM `0x0004`.
`offline/tools/CompilePlan.cpp:1173-1253` builds and applies the same context
at planning, retaining only a checked compact index in each job and the full
contexts in a four-entry immutable plan-local snapshot; the assembly seam
rebuilds and compares that context against the indexed snapshot before
applying it. The guard handles source-plugin
encoded IDs passed by `PluginScanner` by comparing local 24-bit IDs only after
all provenance/state/key guards pass. Four positive tuples and provenance,
WRLD-state, coordinate/plugin, and no-mutation rejection cases are covered by
`offline/tests/PackedInstanceTests.cpp:1355-1494`. `src/Plugin.cpp:85-180`
keeps all capture bounds explicit, and
`scripts/run-oracle-isolated.sh:34-68` constrains the Address Library source
to the private runtime overlay while preserving strict hashing.

**Validation (Confirmed):** Standard and pinned-LZ4 builds and CTest matrices
passed 28/28 with no more than four build jobs. The standard five-master
compile used only project `Skyrim Special Edition/Data/*.esm` copies and
produced 52,183 ready cells, zero placement failures, 110,357,625 candidates,
19,517,021 instances, and 624,544,672 payload bytes. The four formerly failed
cells are ready with instances `4645, 2436, 14726, 3238` respectively. A
field-by-field placement comparison found no changed placement field among the
other 52,179 cells; the pinned-LZ4 five-master summary matched the standard
summary. The controlled isolated stock Skyrim process was used only for the
loaded-code capture. No user modlist process or final mod-manager/Steam/
Fluorine profile was accessed or altered; no runtime LAND behavioral probe,
cache generation, NGIO, or collision mode was used.

**Conclusion:** The exact initializer is **Confirmed** for the four pinned
records and implemented narrowly. Generalization to other records remains
**Unknown** and is tracked in `docs/UNKNOWNS.md`; unsupported variants retain
the safe `missing-height-data` result. The experiment is complete in
`docs/experiments/soul-cairn-missing-vhgt-initialization.md`.

## 2026-08-20 - CMSD-local compressed-mesh geometry boundary

The pinned Nifly, OpenMW, and PyNifly sources establish a clean-room local
decoder fact set: big triangles use big-vertex XYZ values; chunk vertices use
`translation.xyz + float(u16) / 1000.0f`; strip lengths consume their full
index runs with alternating winding; remaining indices are flat triples; and
chunk vertex bases advance by prior vertex-triplet counts. **Inference (tool
convention):** PyNifly's pinned writer uses `65535` for an untransformed and
unlinked chunk; NifXML confirms the `u16` transform-index/reference fields but
does not prove native no-transform or linkage semantics. These facts are cited
line-by-line in `docs/SOURCES.md` and the focused note
`docs/research/nif-compressed-mesh-local-geometry.md`.

The new `DecodeNifCompressedMeshLocalGeometry` API is **Confirmed** only as a
bounded normalized local-space adapter through project-authored synthetic
tests. It performs checked preflight, finite/index/strip/remainder validation,
non-degenerate `CollisionTriangle` validation, deterministic stable keys, and
all-or-nothing output. Non-sentinel transforms and chunk references are
explicit unsupported results; no NifSkope transform formula is applied. The
adapter also caps aggregate input elements/bytes before deep scans. Native scaling,
rigid-body/world transforms, materials/filters,
shape keys, MOPP execution, scene membership, native ordering, and query
equivalence remain **Unknown**. The decoder is deliberately not wired to
providers, generation, or the CLI; ADR-0019 records this boundary.

Validation for this isolated change is recorded in `docs/build-report.md`.

## 2026-08-20 - Metadata-only isolated process ownership census

**Question:** Why does the exact isolated Skyrim image not appear in the
runner-owned descendant tree, and can a bounded kernel-visible relation be
recorded without weakening the loaded-memory observer?

**Implementation (Confirmed):** The explicit
`--diagnose-process-ownership` runner mode uses
`tools/diagnose_process_ownership.py` and is mutually exclusive with
`--capture-loaded-window`. It hashes and holds the exact overlay executable,
requires the exact device/major/minor/inode and one offset-zero image mapping,
checks the target RVA against the PE/image mapping without reading it, requires
canonical `STEAM_COMPAT_DATA_PATH` and `WINEPREFIX`, and binds launcher
UID/start-time with a retained pidfd. It globally samples only bounded numeric
same-UID `/proc` entries, walks every bounded process thread's children, and
  records only normalized session, process-group, cgroup, parent-chain, and
  descendant relation fields in a held-directory create-new private metadata
  transaction. Its current implementation streams and caps aggregate
  PID/thread/child/map/metadata work, checks deadlines during enumeration,
  resets stability across zero-match samples, and revalidates launcher and
  candidate identities. It contains no process-memory, ptrace, code-window,
  cmdline, or raw-map output path (`tools/diagnose_process_ownership.py:1-1057`,
  `tests/test_diagnose_process_ownership.py:1-502`).

The bounded read path preflights remaining aggregate byte budget before every
read, counts map lines and child tokens before invoking their parsers, reserves
thread/tree capacity before append, incrementally queues child identities, and
checks deadlines inside map matching. The runner keeps observer-ready metadata
provisional until final validation, hashing, and runtime cleanup; abnormal
traps remove it. These boundaries are synthetic-test validated only.

**Controlled evidence (Confirmed):** Two pre-fix disposable launches
(`ownership-census-01` and `ownership-census-02`) reached the isolated
collision completion marker but failed before producing a census result: the
first treated an unrelated deleted map as fatal, and the second rejected an
unrelated map with an out-of-range (>uint32) offset outside the per-process
churn boundary. They are retained as invalid implementation diagnostics, not
ownership observations. The post-fix launch (`ownership-census-03`) completed
the metadata-only census and wrote a private `ProcessOwnership.json`. It
sampled 173 times with `scan_capped:false`, observed no file-backed exact image
inode match (zero exact image observations), zero exact-prefix observations,
zero candidates, and 4,157 bounded churn skips; no process-memory read or code
artifact was attempted.

The aggregate streaming/deadline hardening and stability regressions below
were added after that historical run. The 173-sample result is preserved as
evidence from its exact implementation and was not rerun or retroactively
attributed to the newer caps.

**Conclusion:** **Confirmed:** the global metadata census did not observe an
exact image/prefix match during this run and therefore recorded no descendant,
session, process-group, cgroup, or parent relation. **Unknown:** whether the
Wine image is too short-lived, mapped under a transient/deleted identity, or
environment-inaccessible to this global observer. The smallest next experiment
is a runner-created ownership primitive or pre-launch supervisor/cgroup scope
that can bind the exact process without global name matching. Existing
descendant, image, prefix, and no-memory gates remain mandatory.

## 2026-08-20 - Deterministic normalized collision geometry and BVH

**Question:** Can the standalone compiler provide a deterministic, bounded
triangle query primitive without guessing native NIF/Havok/MOPP conversion or
Skyrim ray semantics?

**Implementation (Confirmed):** `CollisionTriangle` validates finite binary32
vertices, enclosing AABBs, exact nonzero area, and stable `(body, triangle)`
identities (`offline/src/CollisionGeometry.cpp:35-114`). `CollisionBvh`
canonicalizes by identity, chooses the largest centroid extent with fixed
X/Y/Z tie order, stable-sorts ties by identity, and emits deterministic
pre-order leaves (`offline/src/CollisionBvh.cpp:522-667`). Internal geometry,
centroid, intersection, and normal arithmetic is explicit binary64, guarded by
compile-time IEEE binary32/binary64 checks
(`offline/include/ogc/CollisionGeometry.h:11-21`).

**Fail-closed boundary (Confirmed):** Queries require a completed successful
build; default-constructed, empty-build, and failed-build instances return
`unsupported` rather than treating missing geometry as empty space
(`offline/src/CollisionBvh.cpp:457-485,698-709`). Endpoint and backface options
default to `unknown`; callers must select
`MakeNormalizedCollisionRayQueryOptions()` or another explicit policy. Unknown
and out-of-range enum values fail closed through exhaustive validation
(`offline/include/ogc/CollisionBvh.h:66-83`,
`offline/src/CollisionBvh.cpp:102-158`).

**Validation (Confirmed):** Deterministic repeated/shuffled builds, endpoint and
backface policies, malformed/degenerate/extreme geometry, state gating, invalid
enum casts, and output bounds are covered by
`offline/tests/CollisionBvhTests.cpp:80-350`. The fixed-seed differential corpus
deliberately includes 32 broad stacked interior triangles and requires at least
4,096 actual ordered hits while comparing BVH and brute-force results
(`offline/tests/CollisionBvhTests.cpp:353-417`). The focused test and complete
offline CTest suite pass under the four-job build.

**Evidence boundary (Confirmed/Unknown):** NGIO source commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` records minimum-fraction versus
independent maximum-Z behavior and separate scene ownership, while pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` supplies
runtime declarations; neither establishes this primitive's endpoint,
backface, or coplanar rules. Native NIF/Havok/MOPP conversion, scene
membership, filters, phantom overlap, and engine numeric/ordering equivalence
remain Unknown. The dedicated boundary is pinned in
`docs/research/offline-collision-bvh.md:9-60`.

## 2026-08-20 - Synthetic NGIO collision/cliff scene-query adapter

**Question:** Can the pinned NGIO ordinary-collision and cliff-relocation
state machine be represented as a deterministic offline `GrassSceneQuery`
without inventing native scene extraction or Havok primitive behavior?

**Source evidence (Confirmed):** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` supplies the source-visible
ordinary/cliff ordering, owner-versus-active CELL roles, strict fraction and
height reductions, visual-shape branches, 600-unit upward ray, immediate
higher-cliff slope checks, and four support rays
(`src/Hooks.cpp:237-305`, `src/RaycastHelper.cpp:49-143,169-489,521-855`,
`src/Util.cpp:54-252`). CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` is runtime declaration evidence,
not native conversion proof.

**Adapter behavior (Confirmed by implementation/tests):**
`NgioCollisionSceneQuery` consumes only explicit synthetic provider results.
It owns settings spans and visual names, requires sorted stable body metadata,
preserves collector order, bounds provider/settings work, and rejects unknown
or malformed policies and provider facts. It distinguishes owner phantom
queries from active legacy/upward/support rays, preserves independent ray
minimum-fraction and maximum-Z selections, handles phantom cliff priority and
legacy visual `hitCliff` source-undefined control flow, and retains
fit-to-slope state through support/recheck failure. Source useful bounds,
floating phantom dimensions, integer-truncated support offsets, absent visual
objects, and missing-base false-cliff behavior are regression-tested in
`offline/src/NgioCollisionSceneQuery.cpp:735-1494` and
`offline/tests/NgioCollisionSceneQueryTests.cpp:218-895`.

**Validation (Confirmed):** `cmake --build build/offline --parallel 4`, the
focused scene-query executable, and the complete 18-test offline CTest suite
pass. The dedicated design note is
`docs/research/ngio-offline-scene-query.md:8-166`.

**Boundary (Unknown):** This is a normalized state-machine/provider seam only.
Native NIF/Havok/MOPP extraction and conversion, scene membership, filters,
phantom cache behavior, endpoint/backface/
coplanar semantics, and engine primitive, numeric, collector, or NGIO
equivalence remain unknown. The adapter is not wired as the production default;
future providers must resolve those boundaries explicitly.

## 2026-08-20 - Normalized collision scene provider ray adapter

**Question:** Can the normalized triangle/BVH core provide a bounded,
deterministic ray path to the accepted NGIO state machine without conflating
unknown scenes with empty collision?

**Implementation (Confirmed):** `NormalizedCollisionSceneProvider` deep-owns
scene identities, triangle data, optional FormKeys, and body metadata. Builds
are all-or-nothing: identities are canonically ordered, bodies are sorted and
validated, every triangle body has metadata, orphan metadata is rejected, and
one `CollisionBvh` is built per nonempty scene. A successful build with a
zero-triangle scene reports that identity as ready/no-hit; an unbuilt provider
or unknown identity reports unsupported. Checked scene/input/query limits,
stable hit/body ordering, and one preallocated bounded hit workspace are
implemented in `offline/include/ogc/NormalizedCollisionSceneProvider.h:20-163`
and `offline/src/NormalizedCollisionSceneProvider.cpp:1-715`.

**Adapter boundary (Confirmed):** Ray requests must be finite, explicitly
ray-shaped, zero-extents, distinct endpoints, and carry a positive finite
vertical span; endpoints are authoritative rather than being compared against
a recomputed difference at large float coordinates. Hits use
the explicit project normalized inclusive/two-sided policy from
`MakeNormalizedCollisionRayQueryOptions()`; this is not a claim about
Skyrim/Havok endpoint or backface behavior. Provider-owned identity pointers
and returned spans are borrowed until the next provider operation, including
Build/rebuild, and the provider is intentionally not reentrant or thread-safe.
Texture sampling, phantom overlap, and visual-shape
classification return explicit unsupported results with known/unknown scene
identity preserved.

**Validation (Confirmed):** Project-authored tests cover rollback, deep
ownership, shuffled-input determinism, duplicate/missing/orphan metadata,
malformed geometry and requests, resource caps, unknown versus explicit empty
scenes, hit/body/collector ordering, unsupported operations, owner/active
scene routing through `NgioCollisionSceneQuery`, and 2,000 repeated queries
without workspace growth (`offline/tests/NormalizedCollisionSceneProviderTests.cpp:1-536`).
The provider does not wire NIF/Havok/MOPP extraction, asset catalogs,
production scene construction, BaseLand compilation, or the CLI.

**Evidence boundary (Unknown):** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` (`src/Hooks.cpp:237-305`,
`src/RaycastHelper.cpp:49-143,169-489,521-855`) and CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` support the surrounding source
contract and declaration pin only. Native scene membership/filtering,
collector order, primitive overlap, endpoint/backface/coplanar behavior,
world transforms, and numeric or engine equivalence remain unknown.

## 2026-08-20 - External loaded-memory window attempt

**Question:** Can a separately controlled runner capture a bounded loaded-code
window for the exact scaled `GetContainer` leaf without restoring plugin raw
code output?

**Implementation (Confirmed):** `tools/capture_process_window.py` is an
external, opt-in helper. The runner records and passes the launcher's expected
UID/start time immediately after spawn. The helper binds that identity before
filesystem/image work, retains a root pidfd where available, and revalidates
the same root identity before, during, and after every bounded same-user
descendant/thread traversal. It requires both matching Proton prefix variables
when a prefix is supplied, and one canonical overlay `SkyrimSE.exe` mapping at
offset zero with matching device/minor/inode identity. It derives the loaded PE
base from that mapping, requires the target window to fit wholly inside one
readable/executable image mapping and PE image bound, reads at most 4096 bytes
through read-only `/proc/<pid>/mem`, and revalidates process/map/image identity
after the read. Private output is a transaction through held no-follow
directory descriptors with fixed create-new, mode-0600 files, fsync,
post-write validation, and rollback.
`tools/analyze_loaded_window.py` provides a bounded private reachability
analysis. It uses a positive allowlist of ordinary data/control instructions,
strict direct branches and near returns, and rejects unknown, privileged,
trap, system, far-return, indirect, truncated, or out-of-window flow. Neither
helper gives the plugin an output path or writes public/raw code. The runner's
observer lifecycle escalates TERM to KILL after a bounded grace period before
waiting for the child.

**Controlled result (Confirmed):** The three sequential `final7-0-01` through
`final7-0-03` attempts predate these hardening changes and are explicitly
invalid/non-evidence. One fresh post-hardening retry (`final7-hardened-01`)
reached the collision completion marker but failed closed before a memory read;
it retained the explicit diagnostic `expected one descendant image process,
found 0`, no loaded-window binary, and no metadata. The explicit disposable
process/runtime target was cleaned after the run; no global process was
matched by name.

**Conclusion:** **Confirmed:** the hardened observer and decoder fail closed
before retaining an unverified process/window, and synthetic tests cover maps,
thread-complete bounded process trees, identity gates, safe transactional
output, branch reachability, trap/system rejection, truncation, indirect
control flow, and digesting. **Unknown:** loaded GetContainer bytes and
complete leaf semantics remain unavailable; no code range, child, ownership,
MOPP, or compressed-mesh result is promoted. The smallest decisive next
experiment is a runner-owned PID handoff or supervision change that keeps the
process a verified descendant and canonical overlay image. Weakening the gate
to a name/global process match would be unsafe.

## 2026-08-20 - Loaded-code range boundary for the scaled/container probe

**Question:** Can the exact scaled-root GetContainer path and the returned
unknown container be captured as bounded loaded executable code suitable for
two-path layout analysis?

**Implementation (Confirmed):** Development probe `GrassOracle 0.3.41` uses
capture schema 4. It records only module-relative target/begin/end/size and a
SHA-256 for a target whose loaded address is inside audited executable memory
and whose exact range is returned by Windows x64 `RtlLookupFunctionEntry`.
Ranges are capped at 64 entries/256 KiB each/4 MiB aggregate, checked for
overflow/readability, and hashed in memory only. The schema retains
`raw_dump_written` solely as a compatibility field and the probe rejects or
emits no `true` value; neither the plugin nor runner writes loaded code. The
probe still calls only the already established typed
`hkpShape::GetContainer` accessor; it does not invoke an unknown container
method, cast the container, or read a child field. The runner rechecks
source/overlay plugin and Address Library hashes.

**Loaded result (Confirmed):** Six sequential fresh isolated processes (three
per selected private serialized-ready input) completed through the hardened
runner. The exact scaled root remained runtime type `10`, vtable RVA
`0x19F2438`, candidate `hkScaledMoppBvTreeShape` (AE `240701`), with the prior
15-target/RTTI identity. No run produced a bounded code range: the proven
GetContainer target at RVA `0x0B21760` has no matching runtime-function entry,
and the accessor result in these runs did not yield an in-module container
vtable. The records therefore remain `unsupported-type`, with an empty code
range list and no child/layout read. The audited on-disk PE `.pdata` has no
entry covering RVA `0x0B21760`; the bounded PE32+ checker reports 120080
runtime-function entries and zero coverage for that RVA. Packed on-disk bytes
remain unsuitable as a function-boundary substitute.

The exact-three groups were selected from fresh runs `final6-0-02/04/05` and
`final6-1-01/03/04`. Their normalized-summary SHA-256 values are
`9de8d5986e64b06f981fc6097ff4e39db7784fca47546ed9fcc1398f1d3c840a` and
`85450e129992e2d2eadf64fe6204571e43f8d4229aa310c9b9232522f216f3d0`.
Other fresh repeats differed in the diagnostic `collision_flags` field and
were excluded from exact-three agreement, as required by the summarizer. The
nine final6 attempts are fully accounted for: six selected exact-three records,
two completed divergent-flag exclusions, and one earlier unselected group-0
diagnostic that failed before producing a manifest.

**Conclusion:** **Confirmed:** the bounded capture refuses to invent a code
range when runtime unwind metadata is absent, and the six records remain
non-ready. **Unknown:** the loaded function extent, unknown container
implementation, child ownership, and any constructor/destructor/accessor
relationship. The smallest decisive next experiment is a read-only controlled
capture or audited runtime source that supplies exact function boundaries for
the GetContainer target (and then two independent loaded-code paths); no
fixed-length scan, `ret` heuristic, child read, unknown virtual call, or cast is
safe.

## 2026-08-20 - Static PE packet for the scaled-MOPP vtable

**Question:** Does the audited on-disk Skyrim image expose enough exact code
and data-flow evidence to prove the `hkScaledMoppBvTreeShape` object size,
base relationship, immediate child offset, or ownership boundary?

**Confirmed image mapping:** The explicit `Skyrim Special Edition/SkyrimSE.exe`
has SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
Its PE image base is `0x140000000`; RVA `0x19f2438` lies in `.rdata` and maps
to file offset `0x19f1238`. The 15 pointer entries are, in order:
`0x0EED7A0`, `0x0A88860`, `0x0B24AE0`, `0x0B1A060`, `0x0B21760`,
`0x02F5DD0`, `0x0B24B40`, `0x0B246E0`, `0x0B24700`, `0x0B24840`,
`0x0B24970`, `0x0B244F0`, `0x0B24550`, `0x0B244B0`, and `0x1BC85F8`.
Entries 0-13 map to the PE `.text` section; entry 14 maps to `.rdata` and is
the same non-executable terminator observed by the identity capture. The
0x80-byte on-disk vtable window SHA-256 is
`8f0b5711bf1d25a8f6685ce92b09f9117c4488c95512ac1229a4a666a46a5199`.

**Confirmed RTTI:** The vtable's preceding complete-object-locator pointer is
at RVA `0x19f2430` and resolves to COL RVA `0x1BC8550`. The COL has x64
signature `1`, `offset=0`, `cdOffset=0`, type-descriptor RVA `0x20CA3D8`,
class-hierarchy RVA `0x1BC8578`, and self RVA `0x1BC8550`. The type descriptor
is `.?AVhkScaledMoppBvTreeShape@@`. The seven bounded hierarchy entries are
`hkScaledMoppBvTreeShape`, `hkpMoppBvTreeShape`, `hkMoppBvTreeShapeBase`,
`hkpBvTreeShape`, `hkpShape`, `hkReferencedObject`, and `hkBaseObject`, each
with observed `mdisp=0`, `pdisp=-1`, and `vdisp=0`. This independently matches
the runtime RTTI result, but RTTI inheritance still does not establish member
layout or safe base-compatible access.

**Static limitation:** Read-only `objdump` inspection of the on-disk target
windows at RVAs `0x0A88860` and `0x0B24AE0` does not produce trustworthy x64
function bodies and yields invalid/implausible instruction streams. The
image's packed on-disk code therefore cannot support constructor,
destructor, allocation-size, child-pointer, scale-field, or ownership claims.
No code-range XREF or second independent write/read path can be established
from this image. **Unknown:** the exact scaled-object size and every immediate
child/ownership offset. **Next decisive experiment:** capture bounded loaded
code windows for at least two independent constructor/destructor/accessor paths
in an isolated process, with module-relative RVAs and hashes, before promoting
any runtime field read.

## 2026-08-20 - Direct-Demand scaled-shape container boundary

**Question:** Does the exact scaled native root expose a proven immediate
container and owned child through the inherited runtime ABI, without requiring
an unproven headerless scaled-object layout?

**Implementation:** `GrassOracle 0.3.40` raises the development capture schema
to 3. After the exact `hkScaledMoppBvTreeShape` identity check, the probe reads
the inherited `hkpShape::GetContainer` virtual slot (slot `04`) through a
checked vtable read and calls only an in-module target. It requires a readable
`hkpShapeContainer` prefix, normalizes the returned container vtable to a
module-relative RVA, and compares it against the pinned
`hkpSingleShapeContainer` and `hkpShapeContainer` vtable candidates. The pinned
single-container declaration identifies the only candidate that could
authorize a future `+0x8` child read and later compressed-shape/wrapper checks,
but this milestone stops at container identity. An unmatched container is
retained as partial diagnostic evidence and remains non-ready; no scaled-class
cast, container child offset, MOPP field, or compressed-shape field is read.

**Pinned evidence:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares `hkpShape::GetContainer`
at `include/RE/H/hkpShape.h:103-110`, the base container ABI and size at
`include/RE/H/hkpShapeContainer.h:5-29`, the exact single-container child at
`include/RE/H/hkpSingleShapeContainer.h:9-24`, and the exact `hkpShape` prefix
at `include/RE/H/hkpShape.h:104-118`. Its candidate vtable IDs are
`hkpShapeContainer` AE `227227` and `hkpSingleShapeContainer` AE `227229` at
`include/RE/Offsets_VTABLE.h:4950-4951`; the compressed-shape candidates are
AE `241470`/`241472` at `include/RE/Offsets_VTABLE.h:6025` and the Skyrim
wrapper is AE `240660` at `include/RE/Offsets_VTABLE.h:5933`.

**Controlled result:** Six sequential fresh isolated processes, three per
private selected input, completed through the hardened runner. All six
reproduced root type `10` (`kMOPP`), exact root vtable RVA `0x19F2438`,
`hkScaledMoppBvTreeShape`/AE `240701`, the same bounded vtable-target digest
`e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`, and the
same root RTTI type. The inherited call returned a readable container, but its
observed vtable RVA was `0xEE6360`, matching neither pinned container
candidate. The container was therefore recorded as `present:true` and
`unmatched`, and no child was read. Exact-three independent summaries agree;
the group normalized-summary SHA-256 values are
`05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` and
`2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791`.

**Conclusion:** **Confirmed:** the inherited slot is callable in these fresh
processes and produces a stable readable container pointer whose vtable is not
one of the pinned single/base container identities. **Inference:** the
returned object is likely a Skyrim-specific or otherwise unrepresented
container implementation, but no class name or layout is inferred from the
RVA alone. **Unknown:** the concrete container layout, immediate child
ownership, scaled-object size, serialized-wrapper/post-processing path, and
all MOPP/compressed-mesh mappings. The smallest next experiment is bounded
loaded-code capture covering two independent constructor/destructor/accessor
paths for the scaled/container objects, with module-relative RVAs and hashes;
until those paths agree, no child offset or field cast is safe.

## 2026-08-20 - Direct-Demand native MOPP identity capture

**Question:** What exact runtime class produces the stable native root that
reported `hkpShapeType::kMOPP`, and can its immediate layout be promoted safely?

**Implementation:** Development-only `GrassOracle 0.3.39` extends the collision
capture schema to version 2. Before any concrete MOPP field access, it validates
the Skyrim module range, records the root vtable as a module-relative RVA,
matches all four pinned MOPP candidates through a parser-neutral exact-RVA
matcher that rejects ambiguous aliases, bounds a virtual-target prefix with an
explicit termination flag (never a complete-vtable claim), and parses strict
MSVC x64 RTTI locator/type/class-hierarchy records (absolute in-module locator,
signature 1, self-RVA, and hierarchy signature checks). RTTI records are capped
at 128-byte names and 16 bases; PMD offsets and attributes are copied as fixed
width values. Headerless `hkScaledMoppBvTreeShape` and `bhkMoppBvTreeShape`
matches remain unsupported because the pinned checkout provides no concrete
layout headers for them. Old schema-1 records are rejected by the summarizer.

**Pinned evidence:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` defines
`hkMoppBvTreeShapeBase` and `hkpMoppBvTreeShape` layouts at
`include/RE/H/hkMoppBvTreeShapeBase.h:12-35` and
`include/RE/H/hkpMoppBvTreeShape.h:8-31`. Its AE vtable IDs are 227765,
227767, 240701, and 240703 at `include/RE/Offsets_VTABLE.h:4974-4975,5944-5945`;
RTTI IDs are 397682, 397683, 398708, and 398709 at
`include/RE/Offsets_RTTI.h:5454-5455,6481-6482`; and
`NiRTTI_bhkMoppBvTreeShape` is 411693 at
`include/RE/Offsets_NiRTTI.h:372`. The headerless Skyrim-specific candidates
remain identity-only evidence.

**Controlled result:** After the strict-RTTI and prefix-digest rebuild, the
final groups `20260820-nif-collision-identity-final4-0-01..03` and
`20260820-nif-collision-identity-final4-1-01..03` each passed the independent
exact-three summarizer. Every run was `unsupported-type` with an unattached
one-owner graph and runtime type 10 (`kMOPP`). An earlier post-hardening
group-0 repeat (`final2-0-03`) was retained as an invalid diagnostic because
its `collision_flags` differed; its exact vtable/RTTI identity still matched,
but the full normalized record did not, so it is excluded from mapping claims.
The final4 groups repeated the exact Skyrim
module-relative vtable RVA `0x19f2438`, vtable identity
`hkScaledMoppBvTreeShape`, AE ID `240701`, vtable-target digest
`e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`, RTTI
type `.?AVhkScaledMoppBvTreeShape@@`, 15 bounded targets, and seven RTTI base
descriptors. Their diagnostic digests are respectively
`838e928ed6d688293766d830b7e8cbebaf59df44e2ccaa058c9eb28b6448a880` and
`8f4e0a417ace1b00ec77ebe86c20f17bd7479522343d90ba4bfc5d3a12020397`; the
normalized-summary digests are
`229895ac1b423dbdf6b940420868da891a39e49b45c975d0d38354a50432cb3b` and
`a1318e927fc99ebfacc00de70b2b5c467b7096fb2593da6e80b592713b3bf989`.

**Conclusion:** **Confirmed:** the unidentified root is the exact
`hkScaledMoppBvTreeShape` identity in all six valid fresh processes, and its RTTI
hierarchy names `hkpMoppBvTreeShape` and `hkMoppBvTreeShapeBase` as bases.
**Inference:** the runtime object is related to the pinned MOPP hierarchy;
RTTI inheritance does not prove the missing scaled-object member layout or
safe base compatibility. **Unknown:** the immediate serialized-wrapper to
scaled-native construction/post-processing boundary and child ownership.
No concrete MOPP fields, MOPP bytes, triangles, queries, attachment, or Havok
semantics were accessed or claimed.

## 2026-08-20 - Direct production Demand collision-loader capture

**Question:** Does the exact production `RE::BSModelDB::Demand` entry point
return a link-complete native collision chain for the two private
serialized-ready dominant-chain selections from the selector/catalog pass?

**Implementation:** `GrassOracle 0.3.38` adds an opt-in collision-only mode.
It validates one private relative `meshes/*.nif` input, skips all existing
grass instrumentation and fixture work, schedules the direct call after
`kDataLoaded`, retains the returned `NiPointer<NiNode>`, and defers capture by
one game task. The call wrapper uses the pinned CommonLibSSE-NG
`b93280e832f263dbef44e44cbe2936622a02f91a` `DBTraits::ArgsType` contract and
`RELOCATION_ID(74040,75782)`. Bounded capture validates concrete vtables before
casts, checks root/owner/body links, requires an unattached root/body, copies
MOPP bytes only into bounded private process memory for hashing, and emits
fixed-width counts/field bits with no native addresses or raw bytes. Incomplete
captures retain a diagnostic digest distinct from the ready semantic digest.

**Controlled result:** The historical 0.3.38 captures used the fail-closed
runner with exact stock `SkyrimSE.exe` and Address Library hashes and a fresh
dedicated Proton prefix and overlay for each process. The final 0.3.39 captures
use the hardened runner, which also verifies source/overlay `GrassOracle.dll`
hashes and accepts only non-ready partial evidence statuses. The historical
runner revision predates those plugin/status gates; the distinction does not
change probe semantics. The operator supplied the two model
paths selected by the existing private ignored manifest; the runner does not
independently bind model paths to that manifest or archive contents. Three
sequential fresh processes per input all exited zero at the runner level and
emitted valid schema-1 JSON with
`status:"unsupported-type"`. For selected A, all three normalized diagnostic
digests agree at
`29bad40cdfeefafba9123101b219b3e1e16e71493836379a4e85cad37ebfbc25` and the
summary digest is
`58b866e24c4dcbcf983e6a31bf462b80b1ff3fe7f8df43aeeceb3cf8b46a5db7`. For
selected B, all three agree at
`09b8cf076da24a8d53b5c74199ba00c510b10e082c8d7597e2951f98f34c7031` and the
summary digest is
`aa6fe1acec289827b8f87df3c965da3de52594433acaf0899a2294540cb67368`.
Each returned a root with `root_parent_null:true`, one scene object, one
collision owner, the expected `bhkCollisionObject`/selected rigid wrapper, an
exact `hkpRigidBody` vtable, and `body_world_null:true`. Each native root shape
was present and reported runtime `hkpShapeType::kMOPP` (`10`), but its vtable
matched neither the pinned `hkpMoppBvTreeShape` nor
`hkMoppBvTreeShapeBase`; no MOPP-child or compressed-mesh link was promoted.

**Conclusion:** **Confirmed:** the exact direct production entry point is
callable in the isolated lifecycle and returns a stable unattached partial
graph for both selected inputs. **Unknown/blocked:** this capture does not
establish the concrete runtime shape class or link-complete serialized-MOPP to
compressed-mesh conversion. The probe deliberately does not guess a vtable,
execute MOPP, reconstruct triangles, attach a scene, run queries, or claim a
field mapping. The smallest decisive next step is an exact runtime identity or
loader post-processing boundary for the `kMOPP` root, not a guessed cast or
hook. Private logs remain under ignored `captures/private/`; no raw bytes were
published or committed.

## 2026-08-20 - Explicit collision asset selector and native seam audit

**Question:** Can the bounded collision catalog consume a reproducible winning
generic-base/model inventory from the explicit Skyrim.esm-plus-Update.esm
corpus, and is an exact native post-link collision-loader seam established
well enough to begin a passive runtime probe?

**Implementation:** Added `BuildNifCollisionAssetRequests` as a parser-neutral,
immutable selector boundary and `offline_nif_collision_asset_select` as an
explicit-input diagnostic. The selector preserves first-reference inventory
order, requires positive reference counts and strictly increasing first-
reference ordinals, selects only decoded generic models with live winning
records, rejects duplicate bases, malformed decoded rows, and
snapshot/provenance/type disagreement, and applies checked per-path, aggregate
path-byte, request-count, and inventory-count limits. The
diagnostic reuses the existing winning-record, placed-reference, base-object,
ordered-source, catalog, directory, graph, and serialized-chain boundaries.
Its stdout is aggregate diagnostic NDJSON; model paths, source locations, hashes,
and field summaries require an explicit private manifest path.

**Controlled stock result:** Using only explicit `Skyrim.esm`, `Update.esm`,
`Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa` inputs, with the archives in
highest-to-lowest order, the pinned-LZ4 selector reported 880,125 winning
records, 713,023 placed-reference entries, 15,970 base entries, 12,185 decoded
models/requests, 8,141 distinct assets, 8,135 decoded assets, six missing
assets, zero provider read failures, 49,175 reachable AV objects, 7,917
collision owners, and 5,722 serialized-ready owner results. A private,
ignored manifest records two distinguishing serialized-ready dominant-chain
inputs: their asset sizes/hashes, MOPP opaque sizes/hashes/offset bits, rigid
wrapper names, compressed counts, and source provenance. The selected pair
differs in rigid wrapper (`bhkRigidBodyT` versus `bhkRigidBody`), MOPP opaque
size/hash, and compressed transform/chunk counts; one selected chain also
contains 1,271 big vertices and 1,901 big triangles. No raw bytes were
published. The public non-sensitive summaries for the pair are: selected A,
616,411 asset bytes
(`f0530c8f64bb68dd75a70f95d16cc7b7302ed170ac39e72e5f59b9d51bdb711c`),
66,558 opaque MOPP bytes
(`6ba76089edcda953a4d746c404a29957646bfa1e841fce075d5d8a7e6ec13baf`), one
transform, 44 chunks, 1,271 big vertices, and 1,901 big triangles; selected B,
77,543 asset bytes
(`d7cbb1c68a8a5a4d04611f5b3d35451838dc84633d9ad41f1e95337dfbeeed99`),
6,049 opaque MOPP bytes
(`62845621d7867ea6a7efa8da1258b775ab8db33328f66018169c0a5f513590b5`), three
transforms, three chunks, and chunk transform indices `0,1,2`. Both have zero
serialized material-width arrays, zero named/convex pieces, and the canonical
serialized-ready blocker mask.

**Seam audit at the selector-only stage:** **Unknown:** no exact runtime call
site or passive post-load/link, pre-attachment ownership seam was established.
CommonLib's
pinned declarations expose virtual `LoadBinary`/`LinkObject` methods and
runtime links/fields, but do not identify a proven loader capture callback in
the audited loaded image (`include/RE/B/bhkCollisionObject.h:15-37`,
`include/RE/B/bhkCompressedMeshShape.h:18-38`, and
`include/RE/B/bhkCompressedMeshShapeData.h:15-51` at CommonLib commit
`b93280e832f263dbef44e44cbe2936622a02f91a`). `NiAVObject::GetCollisionObject`
is a post-load accessor (`src/RE/N/NiAVObject.cpp:54-59`), and NGIO's
`GetAVObject` helper resolves a query body to an AV object
(`src/Util.cpp:54-58` at NGIO commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`); neither is a loader seam.
Existing GrassOracle ranges covered grass placement and the direct cell
fixture only at this stage. No collision hook, probe version, runtime launch,
Address Library file read, or native mapping claim was made in this selector
pass; the following log entry records the later direct-Demand capture.

**Conclusion at that stage:** **Confirmed** for the selector/catalog
prerequisite and the bounded stock inventory result. The smallest decisive next step is an exact
runtime link-complete loader seam (or a direct production loader call path)
with type/ownership evidence. Until that exists, the loader-conversion
experiment remained unrun at that historical checkpoint; all runtime
conversion, triangles, Havok, attachment, MOPP, filters, and query-order
questions remained Unknown.

## 2026-08-20 - Controlled stock CLI validation of exact resume

**Question:** Does the pinned-LZ4 `offline_compile_plan` preserve the exact
resume policy through a real Skyrim.esm-plus-Update.esm corpus, including
all-existing reuse, mismatch refusal, and one-missing-leaf publication?

**Inputs and boundary:** The run used only the explicit stock inputs already
identified in `SOURCES.md`: `Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`,
and `Skyrim - Meshes0.bsa`, in highest-to-lowest archive order, with
`Skyrim.esm` followed by `Update.esm`. It supplied
`--allow-unverified-empty-cgid`; no runtime, NGIO, mod-manager/profile state,
reserved modded-game path, or collision scene was accessed. Output and logs
were disposable files under `/tmp` and were removed after validation.

**Validation:** Create-new exited zero in 19.03 seconds and produced 15,648
regular `.cgid` leaves totaling 438,678,257 bytes. A deterministic sorted
relative-leaf/SHA-256 manifest had digest
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`. The exact
same command with `--resume-identical` exited zero in 23.48 seconds with
15,648 preflight-identical/reused files, 438,678,257 reused bytes, zero
attempted/published/failed writes, and an unchanged manifest. Replacing
`AlftandWorldx-001y-001.cgid` with the bytes of
`AlftandWorldx-001y-002.cgid` caused exit 1 in 17.11 seconds with a localized
`resume-preflight-mismatch`, zero publication attempts, and no change during
the failed run. After restoring the saved original, moving
`AlftandWorldx-001y0000.cgid` out of `Grass` caused a successful mixed resume
in 23.50 seconds: 15,647 reused files, exactly one attempted/published file,
45,679 published bytes, 438,632,578 reused bytes, and the baseline manifest
digest restored. `jq` validated every generator stream.

An existing four-worker strict inspection then exited zero in 2.52 seconds;
all 15,648 inspector complete events reported exact semantic byte round trips,
438,678,257 bytes, 21,465 types, 62,174 patches, and 13,600,394 instances,
with zero failures.

**Conclusion:** **Confirmed** for this exact pinned-LZ4 offline corpus and
explicit source order: the implemented resume policy behaves as designed for
create-new, all-identical, mismatch refusal, and one-missing-leaf mixed runs.
This does not establish native Skyrim cache reuse, collision behavior, scene
membership, loader conversion, or hostile-race-proof filesystem handles.

## 2026-08-20 - Fail-closed exact resume policy

**Question:** Can generation reuse existing planned CGIDs safely without
weakening whole-run preflight, no-clobber publication, or deterministic repeat
assembly?

**Implementation:** Added the explicit `--resume-identical` generation-only
policy, mutually exclusive with `--replace-existing`. `CompareExistingCgidFile`
requires an existing regular non-symlink leaf and compares canonical bytes in
fixed-size chunks only after checking the reported size; missing, mismatch,
unsafe, and read-error outcomes remain distinct. Resume preflight classifies
every exact-spelling planned existing leaf and rejects any mismatch/read or
inventory conflict before preparing publication. Missing planned leaves use the
existing `CgidWriteMode::createNew` atomic primitive. Every preflight-identical
leaf is encoded again and revalidated after repeat assembly; a changed or
disappeared leaf fails the cell and blocks the remaining publication pass.

The output-run policy reports attempted/published/failed-write counters
separately from reused-identical files/bytes and emits additive schema-1
preflight, per-cell, progress, output, and completion fields. No resume hash
shortcut, overwrite-on-mismatch, stale cleanup, journal, rollback, native
resume behavior, or hostile-race-proof handle claim was added.

**Validation:** Project-authored temporary-directory tests cover missing,
exact, same-size changed, malformed, truncated, extended, nonregular, symlink,
mixed reused/new, no-overwrite, policy misuse, and preflight-to-final
disappearance cases. Parser tests cover generation-only resume and mutual
exclusion. The standard and pinned-LZ4 Release matrices pass with the expanded
synthetic coverage (15/15 each).

**Conclusion:** Priority-2 unknown 9 is closed as a deliberate offline policy:
only byte-identical canonical leaves are reusable. Native Skyrim resume behavior
remains unknown, and ADR-0013's ordinary path revalidation/hostile-race
limitation remains in force.

## 2026-08-20 - Testable compile-plan CLI control boundary

**Question:** Can the standalone `offline_compile_plan` control plane expose
deterministic help/version behavior and a directly testable execution parser
without changing plugin, settings, asset, generation, or schema-1 semantics?

**Implementation:** Added `CompilePlanCli` as a parser-only boundary. It retains
the explicit option-before-plugin grammar, generation-implies-base-LAND rule,
generation-only policy/source guards, required plugin/source inputs, strict
int32/finite-float parsing, and exact command-line provenance. The correctly
spelled `--max-grass-types-per-texture` and historical
`--max-grass-types-per-texure` aliases share one typed setting while preserving
the caller's spelling. `--help`/`-h` and `--version` are successful human-readable
control results tied to the configured `OGC_VERSION`; they do no plugin,
settings, asset, or output-directory work. The executable now delegates only
control parsing to this boundary and retains all later I/O and generation
behavior.

**Validation:** `CompilePlanCliTests` uses only project-authored argument values
and covers control output, every option and missing/invalid value, option order
and plugin boundary, generation constraints, alias provenance, nonfinite
threshold rejection, and empty execution input. Process probes show successful
help/version output without schema-1 framing and one schema-1 error object with
nonzero status for an unknown execution option. The standard and pinned-LZ4
Release matrices pass with the new dedicated target (15/15 each).

**Conclusion:** CLI control behavior is now reusable and diagnosable without
claiming automatic discovery, collision readiness, scene construction, loader
conversion, triangles, or GUI integration. Schema-1 NDJSON remains the
execution/error-run contract; successful help/version are explicit control
output.

## 2026-08-20 - Bounded NIF collision-asset catalog

**Question:** Can caller-selected winning base/model requests be joined to
ordered virtual assets and exact serialized collision-owner chains while
keeping failures local, output bounded, and runtime collision semantics out of
the standalone core?

**Implementation:** Completed `BuildNifCollisionAssetCatalog` over the existing
ADR-0010 source boundary and F-084/F-085/F-086/F-087 directory, graph, and chain
boundaries. Requests are validated for unique winning IDs, canonicalized with
the shared virtual-path policy, retained in first-request order, and bound once
per base. Canonical duplicate paths share one asset entry. The first successful
caller-ordered provider wins, and each distinct path is resolved once. The
catalog retains stable provenance, byte count, SHA-256, directory/graph status,
roots, reachable AV counts, and an owned result for every reachable AV object
with a collision reference. Asset and owner errors remain enumerable, while
unrelated incomplete graph branches retain exact local owners. Empty provider
lists report requested paths as not found and are valid for an empty request
set; both raw and canonical path sizes are bounded.

The shared resolver also treats an unknown provider status as a terminal read
error, preserving the source-precedence fail-closed rule.

**Validation:** Project-authored in-memory bytes cover canonical deduplication,
binding and request ordering, source priority and read-once behavior, child
owner discovery, owner-local wrong-chain and semantic-unsupported statuses,
unrelated incomplete graph retention, missing/read/malformed outcomes,
duplicate/unsafe requests, empty providers, canonical path limits,
deterministic counters/storage, and aggregate resource limits. The dedicated
target and complete standard Release matrix pass with warning-as-error. The
existing pinned-LZ4 Release tree remains usable for the 14-target matrix after
its generated files refreshed; it is reported separately without an explicit
reconfiguration.

**Conclusion:** The ordered winning-base/model-to-serialized-collision-chain
join is now a reusable, diagnosable, bounded prerequisite. This does not claim
loader conversion, triangle reconstruction, scene membership, physical
attachment, MOPP execution, collision filtering, query behavior, or CLI/GUI
collision readiness. The focused boundary note is
[sse-nif-collision-asset-catalog](research/sse-nif-collision-asset-catalog.md).

## 2026-08-16 - Initial grass-placement audit

### Question

What should be reverse-engineered first to reproduce accurate grass placement
without starting Skyrim?

### Inputs

- NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`.
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Current NGIO, DynDOLOD, Mutagen, Nifly, Embree, and Jolt documentation.

### Work performed

- Traced precache startup, world/cell scheduling, engine task submission,
  completion tracking, file extension interception, and raycast filtering.
- Cataloged the exposed `TESGrass`, `TESLandTexture`, `TESObjectLAND`,
  `GrassParam`, and `BGSGrassManager` structures.
- Separated base Skyrim candidate generation from NGIO-added collision and cliff
  behavior.
- Enumerated the first set of unknown algorithms that require runtime capture or
  static analysis.

### Result

NGIO is a valuable map of engine seams, but it is not a source implementation of
Skyrim's base grass candidate generator. The first reverse-engineering target is
the engine routine around relocation `15212/15381`, where NGIO observes an
already-created candidate position and `GrassParam`. The safest research sequence
is therefore:

1. Instrument candidate inputs and outputs.
2. Create controlled fixture cells.
3. Vary one input at a time.
4. Derive deterministic rules.
5. Use static analysis to explain remaining observations.

See [the detailed call-path audit](research/ngio-call-path.md) and
[oracle plan](experiments/grass-placement-oracle.md).

### Runtime target follow-up

The locally installed Skyrim executable was identified as `1.6.1170.0` and
matched an existing validation copy by SHA-256. A local Address Library database
resolved the primary candidate injection point to RVA `0x203E74`. Plain on-disk
disassembly at that RVA was not meaningful, so loaded-process instrumentation is
now the preferred next method. Exact targets are recorded in
[the runtime target note](research/runtime-1.6.1170-targets.md).

The NGIO-NG README/license mismatch was also reconfirmed at the pinned commit:
the README says MIT, while `LICENSE` contains GPLv3. This is now recorded as a
project risk and reinforces keeping behavioral research separate from replacement
implementation.

## 2026-08-16 - Stock-content test installation inventory

The offered local test installation was inventoried without modification or
launching. Its executable matches the audited `1.6.1170.0` runtime. The Data
directory is clean of user plugins, loose meshes/textures, grass output, and SKSE
plugins, while retaining official Anniversary content. Existing root proxy and
instrumentation files mean a dedicated prefix/module baseline is required before
the first oracle run. See [the installation note](research/test-installation.md).

## 2026-08-16 - GrassOracle stage-0 probe

Implemented and successfully cross-built `GrassOracle 0.1.0`, an exact-runtime,
read-only loaded-code probe. It captures the entry of Address Library target
`15381` and a bounded window around NGIO's `15381 + 0x664` seam, after validating
the entire ranges as committed executable memory. It also records the loaded
state of the two known root proxy/instrumentation modules.

The generated plugin metadata admits only Skyrim `1.6.1170.0`. Build parallelism
is fixed at four jobs. The artifact was inspected and hashed, but had not yet been
installed or run at this point. See
[the implementation note](research/grass-oracle-implementation.md) and
[build report](build-report.md).

### First-load correction

The first isolated load reached SKSE and selected `GrassOracle.dll`, then
CommonLibSSE aborted with `failed to open address library file`. Although the
probe uses fixed RVAs and its metadata is exact-runtime, CommonLibSSE initializes
its relocation database during `SKSE::Init`. The runtime harness now copies the
modlist's `versionlib-1-6-1170-0.bin` into the private overlay after verifying
SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
The deployed modlist file is byte-identical to the previously audited CommonLib
test database.

### Successful isolated captures

`GrassOracle 0.1.1` completed a bounded capture with full module provenance. The
separate INIs remained windowed at `854x480`; the game-root `d3dx9_42.dll` proxy
was absent, Proton's builtin resolved as `C:\windows\system32\d3dx9_42.dll`, and
`flowchartx64.dll` was not loaded. The harness detected completion and terminated
only the dedicated prefix.

Address Library IDs `15381` and `15382` were then resolved as exact function
boundaries. `GrassOracle 0.2.0` captured the resulting `0xB40` bytes in run
`20260817T022530Z`. Initial disassembly confirms nested candidate loops, a
bilinear scalar/density gate, terrain queries, a six-way constraint switch,
slope rejection, NGIO's seam, and a 16-word packed output per accepted instance.
Detailed confirmed facts and labeled inferences are in
[the function analysis](research/grass-function-1.6.1170.md).

## 2026-08-16 - GrassOracle stage-1 placement capture

### Trigger investigation

Several input and startup routes reached the same failure before placement:
synthetic console input, script-command submission, `sStartingCell`, and a direct
call modeled on NGIO's cell scheduler. Loading the locally installed NGIO-NG
`1.6.3` binary as a comparative runtime oracle also failed at the same address.
That binary was identified by SHA-256
`bd7d09cc7da841fd793a3e9bdc123e9198c0885226ccdebeea22b6dd0554bb65`;
it is not claimed to correspond exactly to the pinned `1.6.8` source checkout.

Runtime capture resolved the leaf to Address Library ID `70187`, RVA
`0xD17E90`, where `RE::NiAVObject::Clone` dereferenced a null receiver. Its
caller at RVA `0x5193B0` loaded that receiver from an object at offset `0x2040`.
A one-shot prerequisite hook showed the field was null in every failing run.

The isolated `Skyrim.ini` was then compared with a stock-generated configuration.
It lacked the `[Archive]` BSA lists. Restoring the base `sResourceArchiveList`,
`sResourceArchiveList2`, and animation archive caused the same hook to observe a
valid scene-template pointer and allowed placement to proceed. The runtime effect
is Confirmed; the exact mesh/resource that initializes the template remains
Unknown. The object's identity as `BGSGrassManager` is an Inference based on its
static address adjoining the Address Library grass-manager singleton.

### NGIO-free controlled capture

`GrassOracle 0.3.17` now resolves Tamriel through form `0000003C`, resolves
exterior CELL `(4, -12)` through Address Library ID `20460`, and calls the native
cell-load seam at ID `40744`. These contracts match the pinned NGIO-NG source at
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:633-650` and `657-714`. The active overlay contains only
`GrassOracle.dll` and the hash-verified Address Library database; it contains no
NGIO DLL or NGIO configuration.

Private captures `20260817T032455Z`, `20260817T032538Z`, and
`20260817T033055Z` were made from a clean
private `Data/Grass` directory with cache loading disabled. Each logged 16 entry
records, 128 candidate records, and 64 committed records before bounded cleanup.
Their raw logs differ because timestamps, pointers, and thread identifiers differ,
but `tools/summarize_capture.py` produced the same canonical SHA-256 for all three:

`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`

This confirms deterministic ordering and packed output for the captured prefix
of this stock Riverwood fixture. It does not yet establish the seed contract for
arbitrary cells, processes, modlists, or grass settings.

The harness used Gamescope's headless backend at `854x480`, project-owned Proton
10 prefix `runtime/private/compatdata-proton10`, and a proxy-free symlink overlay.
After each run, only the user's pre-existing stock-game Skyrim process remained;
the harness did not use or terminate the Fluorine/Steam Skyrim process or prefix.

## 2026-08-16 - Packed-instance seam and first offline core

### Exact packing capture

`GrassOracle 0.3.18` captured both conversion helpers and two additional bounded
seams: the four floats immediately before packing and the finalized nine-float
orientation matrix. Private run `20260817T033531Z` produced 64 pack-input,
orientation, and commit triples. Its raw log SHA-256 is
`3a120ea20bbe50cbf349bb95018789e3fb5508f679970c4254980b59822cc836`;
the existing candidate/commit canonical digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

For every record, standard IEEE binary16 encoding of the four pack inputs and
nine orientation floats reproduced words 0-12 exactly. Word 13 is the signed
height variation and stayed within the captured GRAS range `[-0.25, +0.25]`;
words 14 and 15 were zero. The captured helper at RVA `0xE19360` confirms
round-to-nearest-even binary16 conversion and canonical NaN `0x7FFF`.

### Standalone plugin and terrain path

Pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8` was used as
independent schema evidence for GRAS, LTEX, and LAND. A newly written C++20 core
then indexed the complete stock master and decoded every selected record without
loading game code. The 249,753,412-byte input contained 869,688 major records,
50,494 groups, 27 GRAS records, 68 LTEX records, and 15,564 LAND records. The
selected-record pass completed in about 0.4 seconds with about 288 MiB maximum
RSS; the current benchmark includes a full-file vector read.

VHGT reconstruction was cross-checked with an engine capture. Candidate
`(8416, -57172, 1459.25)` resolves to Tamriel CELL `(2, -14)` and LAND
`0000A772`; the first standalone sampler returned exactly `1459.25`. An
initial mismatch selected a same-coordinate CELL from another worldspace,
confirming that worldspace identity must be part of the exterior-cell key.

The first point's four heights happened to be coplanar, so it did not distinguish
bilinear interpolation from actual mesh sampling. Four more captured candidates
missed the bilinear result by `0.09375` to `2.8125` units. The LAND mesh alternates
its diagonal by vertex-square parity. Piecewise planar sampling with that
checkerboard rule reproduced all five captured Z values exactly.

The entry capture and disassembly also identify `GrassParam` offsets
`0x28..0x48` as a row-major 3x3 grid bilinearly sampled by the candidate density
gate. Captured values are zero or a fixed per-form scalar: `0.4` for
RockGrass01, `0.74` for FernGrass01, and `0.3` for SnowGrass01Forest. Those masks
correlate with LAND texture presence, but the caller-side formula that derives
the nonzero scalar is not yet confirmed.

The confirmed row-major bilinear interpolation itself is now implemented and
tested in `offline/src/GrassPlacement.cpp`. At this point weight construction
remained an explicit unknown; the later caller/builder capture below resolves
the formula without promoting the initial observed constants into an assumption.

xEdit was pinned at commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`.
`Core/wbDefinitionsCommon.pas:4350-4367` confirms VTXT positions map by
`position/17` and `position%17` with valid range `0..288`; lines `8716-8763`
confirm quadrant/layer headers and sparse position/opacity entries.

The standalone instance decoder benchmark processed 20 million varied records
at approximately 61.79 million records per second on one thread. This is a codec
microbenchmark, not an end-to-end generation claim.

## 2026-08-16 - GrassParam caller and builder capture

`GrassOracle 0.3.19` recorded the return address above the existing candidate
entry hook. Every bounded event returned to RVA `0x201B14`, placing the caller in
Address Library ID `15372`, bounded by IDs `15372` and `15373` at RVAs
`0x201610` and `0x202240`. Disassembly shows a sixteen-entry, `0x50`-byte
GrassParam array on the caller's stack. It calls ID `18758` at `0x2A9F90` to
populate that array, then passes each returned entry to ID `15381`.

`GrassOracle 0.3.20` captured IDs `18756`, `18757`, and `18758` as read-only
executable ranges in private run `20260817T041504Z`. The raw log SHA-256 is
`b7b9d4f9b186325b7caa2f95a1771daf798a8f5b49cf0dbc8dfab3c359c8e4c4`;
the extracted ID `18758` bytes have SHA-256
`03c1d733e24ed4304541356a07786f26740943f26a96e759e94a297008c9f519`.
The candidate/commit canonical digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

ID `18758` constructs each nine-float grid by calling virtual
`TESGrass::GetDensity`, converting its byte to float, and multiplying by the
captured executable constant `0.01f`. It writes that scalar or zero according to
nine strict texture-coverage comparisons. The normalized path compares helper
results directly with the normalized threshold. The byte path first requires at
least one of the nine samples to exceed `25`, then compares each byte against
`trunc(threshold*255.0f)`. Both paths average the nine results using `1/9` and
clear the full grid when that mean is below the threshold. The threshold is
clamped to at least zero; an input above one is replaced by `0.9f`.

The captured per-form scalars initially disagreed with their `Skyrim.esm` DATA
bytes. Scanning later official masters resolved this without an engine-only
transformation: `Update.esm` overrides RockGrass01 from `10` to `40`,
FernGrass01 from `37` to `74`, and SnowGrass01Forest from `6` to `30`. The
winning values multiplied by `0.01f` reproduce all three raw captured scalars.
This is direct evidence that the offline pipeline needs real winning-override
resolution rather than independent plugin decoding.

The normalized and byte builder paths are implemented in
`offline/src/GrassPlacement.cpp`. Tests cover the captured Rock mask, threshold
normalization, the hard alpha gate, strict byte comparison, and nine-value mean
clearing. `./scripts/build-offline.sh` completed with exactly four build jobs and
the full CTest suite passed.

### First winning-record index

Pinned Mutagen's separated-master implementation confirms Skyrim's on-disk
full and light FormID masks and the rule that an index outside the applicable
master list identifies the current plugin for record headers. The standalone
core now decodes TES4 MAST entries and the `0x200` small-master flag, constructs
origin plugin/local-ID FormKeys, separates full and light master indices, and
lets the later record for a FormKey win. Master-name matching is ASCII
case-insensitive to reflect the target filesystem semantics.

`offline_load_order_scan Skyrim.esm Update.esm` indexed 886,074 non-TES4 source
records and resolved 880,125 winners, meaning 5,949 earlier records were
overridden. It completed in approximately 0.21 seconds with about 445 MiB peak
RSS in the current whole-file diagnostic. All 27 winning GRAS records remained,
and the three probes resolved to Skyrim-origin FormKeys supplied by `Update.esm`
at densities `40`, `74`, and `30`. This validates record-header identity and
winning selection; linked FormIDs inside record payloads are not yet remapped.

A second diagnostic added Dawnguard, HearthFires, Dragonborn, and official light
plugin `ccbgssse002-exoticarrows.esl`. All 1,178,630 source record headers
resolved to 1,168,750 winners without error, directly exercising an on-disk
`0xFE` plugin in addition to the synthetic light-master fixtures. The all-record,
whole-file pass took about 0.29 seconds and about 598 MiB peak RSS.

## 2026-08-16 - Default texture remainder helper

Address Library maps the density builder's normalized sample helper exactly to
ID `18723`, RVA `0x2A5590`; ID `18724` at `0x2A5650` bounds the `0xC0` range.
`GrassOracle 0.3.21` captured it read-only in private run
`20260817T043020Z`. The log SHA-256 is
`76173404d3aa81c739ca98d242c542599743b5032ade633407449234ada2a1a9` and
the helper byte-range SHA-256 is
`b384a4b1e77157c97db9b75f42c8dae0bcf1290bfc9d575655b5b32ed6f89b33`.
The canonical candidate/commit digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Only the pre-existing user Skyrim PID `44359` remained after harness cleanup.

The helper accepts the LAND runtime object, quadrant, and vertex position. It
returns zero when the loaded-data pointer is null, quadrant is at least four, or
position is at least 289. Otherwise it computes the flattened
`quadrant*289+position` index, reads five consecutive alpha bytes from the
six-byte-per-vertex runtime plane, converts and sums them, multiplies by the
captured `1/255` float constant, and subtracts the result from `1.0f`. It does
not clamp the result in this function.

`ComputeDefaultTextureCoverage` now reproduces that arithmetic in the standalone
core, with a regression test. The unresolved layer work is narrower: reproduce
Skyrim's conversion of sparse VTXT float opacities into the five runtime bytes,
including ordering, quantization, missing values, and cell boundaries.

## 2026-08-16 - Complete LAND runtime alpha plane

`GrassOracle 0.3.22` added a one-shot bounded read of
`TESObjectLAND::LoadedLandData::percents` at offset `0x1230`. The exact four-job
cross-build produced package SHA-256
`4af640e5381662745607f982cc5be2d231abcd0c6215a07f7b9ab666f08647d6`
and DLL SHA-256
`cc940caa9aaed5b5dc1d20d119d0504063e867b3a586165189b532b4c435dd5a`.

Private isolated run `20260817T043735Z` captured LAND `0000A772`, log SHA-256
`51d9c5f7fa460088f2f30ca4f4ddbb99751b7ea469ba45f1bed77d49c34be6f2`,
and the same canonical candidate/commit digest as prior runs. The harness cleaned
its project-private process while the user's separate Skyrim PID `44359`
remained running.

The 6,936 captured bytes hash to
`84917746b125d88a797da2dd6c89f8198e6be90a081989897dca98c69adcd2b5`.
The standalone decoder found 1,288 sparse VTXT entries. Direct placement at
`quadrant*289*6 + position*6 + layerNumber`, zero initialization, and truncating
conversion `uint8(opacity*255.0f)` matched every sparse entry and every byte in
the full plane. `ExpandLandscapeAlphaPlane` implements that supported-domain
behavior and rejects out-of-range quadrants, positions, layers, and opacities;
the exact four-job CTest run passes.

## 2026-08-16 - Grass-relevant payload FormIDs and deleted winners

Pinned Mutagen's `SeparatedMasterPackage.GetFormKey` at commit
`8c353751dfe442d5bfa943f142543a2416b624e8`, lines `296-370`, confirms
that reference FormIDs use separated full/small lists in the containing plugin's
context. Unlike a record ID, raw zero is a null reference. An encoded index past
the relevant master list maps to the current plugin.

The standalone `FormIdResolver` now builds each normalized source context once
and exposes separate record/reference operations. Synthetic tests cover full,
small, self, case-insensitive, null, and invalid-source cases. Winning-record
resolution also carries the deleted flag; a synthetic later deleted override
suppresses the earlier record.

The `Skyrim.esm` plus `Update.esm` diagnostic resolved 158,987 non-null LTEX/LAND
payload references, identified 97 deleted winners and 10,930 null LAND texture
links, and found zero target-type mismatches. The six-plugin pass through the
three DLC masters and `ccbgssse002-exoticarrows.esl` resolved 257,630 non-null
links, 279 deleted winners, and 13,089 null links with zero type mismatches. It
completed in about 0.90 seconds with 634,128 KiB peak RSS.

Both passes reported exactly 101 dangling LAND BTXT/ATXT references. Every one
resolves to absent base key `skyrim.esm:000844`; no GNAM, VTEX, CELL, WRLD, or
other texture target was dangling. The diagnostic reports these malformed
official links explicitly. No fallback behavior is yet claimed.

## 2026-08-17 - Coordinate-seeded grass RNG

Address Library IDs `14774`, `68272`, `68275`, and `68276` map to RVAs
`0x1E5190`, `0xCCA270`, `0xCCA2D0`, and `0xCCA350`. Read-only captures in the
`0.3.23`/`0.3.24` sequence produced SHA-256 values
`d0acbc11c8757b12fb444231f91b68feddab67cb7e0457d748d28b0418647728`
for the accessor, `366e5e1b557b6abcda27895037686300412848337c76279399954972bb1efd93`
for constructor/seed, and
`e05d6c3ffacc9790f3c1696a351a739747199098861a1f26aadf704076218c3b`
for the bounded draw.

The object is one process-global static with 624 state words, an index, and a
seeded byte. Its lazy path uses imported `_time64`, while its seed function uses
a non-standard MT-like recurrence and also calls imported `srand`. Caller ID
`15372` multiplies the two signed generation-context coordinates at RVAs
`0x201782..0x201786` and explicitly reseeds at `0x201795`. Runtime context
`(2,-14)` logged unsigned seed `4294967268` (`0xFFFFFFE4`).

`0.3.25` attempted a density-result hook that displaced a conditional branch and
failed after its first log. `0.3.27` completed but its common-return hook shifted
the canonical sequence by one draw. Both runs are rejected as placement
evidence and both hook designs were removed.

Final private `0.3.28` run `20260817T050802Z` used only the seed and safe
straight-line draw seams. Its log SHA-256 is
`4a81f10c21d330a46329615d547ebb67a181f9eb73fc50b1ec94f4cc3990d2dc`
and its canonical placement digest returned to
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

The new standalone `GrassRandom` matches the captured seed recurrence, in-place
twist, tempering, zero-bound behavior, ordinary modulo bounds, and special mask
bounds. A regression vector reproduces the 14 density outputs before the first
accepted XY pair and then the exact XY, lighting, rotation, and height draws.
The exact four-job offline build and CTest suite pass.

## 2026-08-17 - Candidate-grid dimensions and iMinGrassSize

`GrassOracle 0.3.29` added a read-only live-memory capture of Address Library ID
`15372`, RVA `0x201610..0x20223F`. The 3,120-byte range hashes to
`8c2c707f7674b522fcc625b21a46a2386a856faf281f29068ffa2c3038b9a0fc`.
This replaces an earlier manual caller-window extraction from the packed
on-disk executable, which is rejected for instruction evidence.

The live caller constructs sixteen `0x50`-byte GrassParam objects and a
`0x48`-byte candidate context. The candidate function reads manager offset
`0x78`, GrassParam position range at `+0x0C`, and the integer at RVA
`0x1FD6430`. Address Library maps ID `359421` to `0x1FD6428`; pinned NGIO-NG
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/DistantGrass.cpp:970-980`, identifies `ID 359421 + 8` as
`iMinGrassSize`, while `src/Hooks.cpp:448-458` uses the public
`iMinGrassSize:Grass` setting.

`0.3.30` extended only the existing bounded loop-entry log. Default private run
`20260817T051719Z` logged half-extent 128, `iMinGrassSize=20`, and dimensions
`8/8/6` for position ranges `32/30/40`; log SHA-256 is
`b021bedc4c135207dc992b54e4e13c366fe2310b1fee24656e86f138a27e0c6d`
and canonical placement remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

One isolated INI sweep set `iMinGrassSize=50`. Run `20260817T051814Z` logged
dimension five for all three forms and placement digest
`5af889c99d32822f2681df8aa815e544b5a91a613e9edb356373d50d26b92529`;
log SHA-256 is
`0df59a0510a8da21fa5acd4f844be0381f354a6a318c549d98e9785319ae923c`.
The test INI was restored. Both isolated sessions cleaned their own project
prefix without interacting with any separate Skyrim process.

`BuildGrassCandidateGrid` now implements the confirmed positive-input formula,
half-cell width, and full-cell width. Exact four-job CTest coverage reproduces
the default and sweep dimensions plus float rounding for the six-wide grid.

## 2026-08-17 - Twelve-cell packed-coordinate origin

Reanalysis of the complete loaded ID `15381` capture resolved the coordinate
math at RVAs `0x203985..0x2039CD` and `0x203B91..0x203C16`. Each signed context
coordinate is divided by 12 with truncation toward zero, multiplied back by 12,
and scaled by 4096 world units. Local XY is binary16-round-tripped before the
origin is restored for world-space terrain queries; the local values are the
ones committed to the 32-byte instance.

All 16 logged entries use context `(2,-14)`, yielding block cell `(0,-12)` and
origin `(0,-49152)`. An independent extraction of all 64 pack-input lines found
one unique `candidate-packed` difference with count 64: `(0,-49152)`. The first
pair is world `(8416,-57172)` and local `(8416,-8020)`.

The offline core now exposes `ComputeGrassBlockCell`,
`ComputeGrassBlockOrigin`, and `RebaseGrassCandidate`. Tests cover positive and
negative coordinates, the toward-zero partial negative block, the captured
origin, and the first exact rebase. The exact four-job build and CTest pass; no
additional Skyrim run was required.

## 2026-08-17 - LAND patch bases and cell traversal

The loaded ID `18756` helper (RVA `0x2A9AA0`, 288 captured bytes, SHA-256
`4464a33a605c3ca81b0d30bc5cc492266d7030dd3ef9cc5ae64d6a78dbaf1f40`)
maps a quadrant and VTXT position to world XY. It uses `position/17` and
`position%17`, 128-unit vertex spacing, 2048-unit quadrant offsets, and the
LAND cell's 4096-unit origin. Loaded caller ID `15372` enumerates both indices
from manager `+0x70` to less than 16 in steps of twice `+0x70`, then subtracts
manager half-extent `+0x78` from the helper result.

`GrassOracle 0.3.31` extended only the existing bounded entry log with those
manager and context values. Isolated run `20260817T053045Z` directly recorded
`vertex-inset=1`, `half-extent=128`, first bases `(8192,-57344)`,
`(8192,-57088)`, and the next X-column base `(8448,-57344)`. Raw log SHA-256 is
`4802b3818d53663bdf9c67049c08b2f74a7d96561a2b5258e414ab0d8eef9eec`;
summary SHA-256 is
`b6babf1692024401b3c244e8f5b9ff679c82873cb51009570c59afd0f0465174`.
The canonical placement digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
The harness cleaned only its dedicated Proton prefix; the separate Fluorine
Skyrim process remained running.

The offline core now implements `ComputeLandscapeAlphaVertexWorldPosition` and
`BuildGrassPatchAnchors`. Exact four-job tests cover invalid quadrant/position
and inset values, the first runtime vertex/base, Y-inner/X-outer order, all 256
patches, and the final quadrant corner.

## 2026-08-17 - Surface-query boundaries and neighboring cells

Address Library lookup fixed exact 1.6.1170 ranges for LAND query IDs `18754`
(`0x2A9390..0x2A98BF`) and `18772` (`0x2AB450..0x2ABF5F`), plus fallback
wrappers `13344` (`0x19FFC0..0x1A00FF`), `13345`
(`0x1A0100..0x1A023F`), and `13346` (`0x1A0240..0x1A034F`).
`GrassOracle 0.3.32` captured all five as read-only executable ranges in private
run `20260817T053916Z`. Their byte counts and SHA-256 values are:

| Range | Bytes | SHA-256 |
|---|---:|---|
| LAND candidate query | 1,328 | `a72b090d83079f7ae3c09c46a89ecb7a553949656432e2a0587e23a3027a5a57` |
| LAND surface query | 2,832 | `88cda5d63330d90c9fb43be43a772793465358bbeb78be34f330bd30f63717d4` |
| Fallback surface test | 320 | `ae9545f79f624e6497893ecdf9c74499a1fed7e8eb5409cc95891f27c0bab3cb` |
| Fallback surface point | 320 | `bda900c6d1ec9078d84bdcbd426de8f236862b8ed7e5c0dab1d0d79f8324aec1` |
| Fallback surface normal | 272 | `b758b4d6b6a3e7d9e5205ebae533579c166d92b84cca14edec67c75a59b13121` |

The raw log hashes to
`41c2e060e8423fe532576fd2f80310797168a00cf0d474b185a08c42dc7868d8`;
its summary hashes to
`a207885548cef536af655d0f7b3e8f4108e64018201c7639dbc0bd42d4d0173c`.
Canonical placement remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

Static analysis confirms ID `18754` first bounds-checks candidate XY against
the LAND cell's inclusive 4096-unit extent and builds a local grid/triangle
descriptor. If that path is unavailable, all three fallback wrappers floor
world XY to signed 4096-unit CELL coordinates before cell lookup. Exact tests
now cover `(8416,-57172)->(2,-14)`, both sides of positive and negative cell
boundaries, and explicit rejection of nonfinite input. Deeper surface calls are
still marked Unknown pending their own exact contract analysis.

## 2026-08-17 - Rejected surface-normal approximation and hook

Static data-flow analysis of the captured ID `18772` body identified its height,
two normal, and four-float surface-output buffers. A provisional standalone
sampler decoded signed VNML bytes and applied the already-confirmed checkerboard
terrain interpolation. Against stock Tamriel LAND `0000A772`, it produced
`(-0.0215286,0.0785256,0.99668)` for the first accepted candidate, while the
engine had captured `(-0.0396202,0.0396202,0.998429)`. The approximation was
therefore rejected and removed from the API, implementation, scanner, and tests.

To identify the true relationship, `GrassOracle 0.3.33` temporarily installed a
bounded post-call diagnostic at candidate-function RVA `0x203CBC`. Private run
`20260817T054850Z` recorded 16 calls. Both normal output buffers were identical
for every logged call and matched the normalized signed VNML vector addressed by
the descriptor-selected index at `+0x3C`. The first selected index is 19; raw
VNML `(-5,5,126)` normalizes to the observed first normal. This relationship is
Confirmed for the diagnostic prefix, while the full descriptor selection,
flags, borders, and fallback paths remain Unknown.

The diagnostic was not placement-neutral. Its canonical digest was
`0246f53ecd5fca6794bdfe067ec77cf8c86a9207abe6ebaf1ddcf494afdd4cb0`
rather than the established
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 was
`40cbbedecddd39e66a77a370e406a2f9fb08f9f797de26636dc16c54922a5408`;
summary SHA-256 was
`15bf263595eba62f9f1c2f75c542fc4f586f19fa9942ce6afe389c1255368a4f`.
The hook was removed rather than retained as instrumentation evidence.

`GrassOracle 0.3.34` restores the accepted hook set and retains only the
read-only surface ranges. Isolated run `20260817T055210Z` completed 64 commits
and restored canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Its raw log SHA-256 is
`9eb8e5b6db13f1f09b5398f6f7eb413a1deac22b7e6e0ca1fe078b464fe50f63`;
summary SHA-256 is
`58ca72c7e6276dc4de2830e4d03fe23e17fc2c5c90408160158e5dadcaef1b66`.
The private harness cleaned only its own prefix; the user's separate Skyrim
process remained running.

## 2026-08-17 - Primary LAND triangle and normal selection

Complete loaded ID `18754` was re-disassembled from the private `0.3.32` code
capture. RVAs `0x2A9437..0x2A946C` enforce an inclusive 4096-unit LAND extent.
The helper then assigns exact integer boundaries to the lower 2048-unit
quadrant and lower 128-unit grid interval. RVAs `0x2A966D..0x2A96E5` build the
checkerboard triangle's three ordered 17x17 quadrant positions.

Caller flag bit `4`, tested at RVA `0x2A96E8`, enables selected-normal behavior.
Exact 128-unit world vertices use the direct path at
`0x2A970C..0x2A9746`. Otherwise, the loop at `0x2A9770..0x2A97C2` obtains each
triangle vertex position, compares squared XY distance, and retains the earlier
position when distances tie. RVA `0x2A97D4` writes the chosen quadrant position
to descriptor `+0x3C`.

`OfflineGrassCore 0.1.1` implements this path in
`BuildLandscapeGrassDescriptor`, including the even/odd diagonals, inclusive
maximum, direct-vertex shortcut, and tie order. `ResolveLandscapeVertexIndex`
maps the overlapping quadrant position into the 33x33 LAND grid, and
`SampleLandscapeGrassNormal` decodes and normalizes signed VNML bytes.

The exact four-job native build and CTest pass. A stock `Skyrim.esm` scan then
compared five positions against previously captured engine normals:

| World XY | Maximum component delta |
|---|---:|
| `(8416,-57172)` | `0` |
| `(8264,-57020)` | `5.96046e-08` |
| `(8368,-56836)` | `0` |
| `(8272,-56772)` | `0` |
| `(8232,-56420)` | `5.96046e-08` |

The nonzero differences are one float ULP at the printed magnitude. No Skyrim
launch was required. This closes the primary in-cell LAND normal-selection path
while leaving ID `18772`'s other outputs and fallback dispatches Unknown.

## 2026-08-17 - Selected LAND color output

Address Library inversion resolved the three adjacent callees used by ID
`18772`: ID `18793` at RVA `0x2ADCF0`, ID `18794` at `0x2ADDD0`, and ID
`18795` at `0x2ADE70`, ending at ID `18796` RVA `0x2ADF3A`.
`GrassOracle 0.3.35` captured their combined 586-byte loaded range read-only in
private run `20260817T060708Z`. The range SHA-256 is
`26a7ed1ebf7541fbcd049f9a01ff7264b3940a9e825323695ade1a5606fffc41`.

ID `18795` indexes loaded VCLR by `quadrant*289 + selectedPosition`, reads three
unsigned bytes, multiplies each by the single-precision constant `1/255`, and
writes a literal `1.0` fourth channel. Its Address Library range is 202 bytes
with SHA-256
`660613c38a7c41d13889ce1a7155db9cb6a687690daa452e32d6f5d86c1e17fd`.
If the loaded LAND object is null, it copies an engine static default vector;
the value and missing-record policy are kept separate from the confirmed loaded
VCLR path.

The isolated run completed 64 commits and retained canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 is
`933beeb7f2e7bf5366228c6af7de3134084129a2974eee959486a8ca8b7850fd`;
summary SHA-256 is
`a78fd256c185848d282a9191e8cbda5652372a6900b79ed815077f134f0d7562`.
The harness cleaned its isolated session and left the user's Skyrim running.

`OfflineGrassCore 0.1.2` adds `SampleLandscapeGrassColor`. Exact four-job tests
cover selected unsigned bytes, multiplication order, and opaque alpha. Stock
LAND `0000A772` comparisons at `(8416,-57172)`, `(8264,-57020)`,
`(8368,-56836)`, and `(8272,-56772)` reproduce the captured four-float outputs
exactly. Byte 254 demonstrates why multiplication order matters: the engine
result is float bits `0x3F7EFF00`, one ULP above direct float division.

## 2026-08-17 - Exact VNML normalizer order and restored oracle

ID `18794` pre-scales signed VNML components by the stored `1/127` float and
tail-calls common vector normalizer ID `18829` at RVA `0x2B08D0`.
`GrassOracle 0.3.36` captured that complete 128-byte body in private run
`20260817T061359Z`; its SHA-256 is
`2cc56ba783bbdff3f087711769cca64019e0a976d411807a1cc114dbbc9879f6`.

ID `18829` squares X, Y, then Z, takes the square root, divides literal `1.0`
once by the length, and multiplies all three components by that reciprocal. It
zeros all components when the length does not exceed its epsilon. Reproducing
this exact order in `OfflineGrassCore 0.1.3` changes only the previously
one-ULP components; all five stock/captured normal comparisons now have zero
delta.

The added read-only logging was nevertheless not placement-neutral:
`0.3.36` produced canonical digest
`da1df6d94de3fa6d0006e5efb70868ac1fd8c965f4117c2386edcdff6e0dbf0f`.
Its raw log SHA-256 is
`1c332dd40c15604576b0a40a24a6d61cec3e2ed1c18b3a20f48508925139827b`;
summary SHA-256 is
`9f9c4fdafe5e88f1ff1be197f8ae2f8e61ed64a991fc2187b9806cd467903708`.
The range was removed after capture.

Restored `GrassOracle 0.3.37` private run `20260817T061531Z` returned the
established canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 is
`52581caccfcd7464755856a78a84591e430c1721ce0f3251fbb03598dab1b989`;
summary SHA-256 is
`49ed10587712551520e50db6f3939d2cb74862041e28e48dbd21063ed1ea7591`.
Both isolated sessions cleaned only their own prefix; the user's separate
Skyrim process remained running.

## 2026-08-17 - Missing-VCLR fallback and stock inventory

`offline_plugin_scan` now inventories LAND VNML/VCLR presence. The official
masters contain many records with normals but no colors: 9,355 in `Skyrim.esm`,
98 in `Update.esm`, 1,624 in `Dawnguard.esm`, and 33,580 in `Dragonborn.esm`.
Within `Skyrim.esm`, 988 LAND records without VCLR reference an LTEX defined in
the same plugin that has at least one GNAM grass link. This disproves any model
that requires VCLR for grass-bearing LAND.

Vanilla Tamriel LAND `00009FD1` at `(2,16)` was selected as a controlled record
with VNML, grass-linked textures, and no VCLR. Because the engine begins the
fixture batch two cells southwest of its requested center, temporary diagnostic
`GrassOracle 0.3.38` requested cell `(4,18)`. Private run
`20260817T063326Z` loaded LAND `00009FD1` with flags `0x1D`; all 3,468 bytes at
`LoadedLandData+0x2D48` were `0xFF`. The plane SHA-256 is
`95dde94ea1c9460b070e59d95cb90e17d8fa0daf78a70c79f0595cc03ae76cd4`.
Raw log SHA-256 is
`9bfa085b4e282d2e1590fa266b88b6c2e518ef0e64147ca1a4f0d1c7c2e9679c`;
summary SHA-256 is
`68a14c4edc2fcc2ef8182c8b6d62f68f7d1d4f08841fd3fced7ae20bab4d4794`.

The temporary color-plane logging and fixture change were removed.
`GrassOracle 0.3.37` was rebuilt and private run `20260817T063453Z` restored
canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Its raw log SHA-256 is
`d1113793683d37373070af94d2f3102645a91c7bb64c8ab40456f391b222cc6b`;
summary SHA-256 is
`d21dcd3fd858a3746f0ff978ed165f81a73b6f016303a6210291e01e07bad493`.

`OfflineGrassCore 0.1.4` adds a `LandscapeRecord` color sampler overload.
Missing VCLR returns `(1,1,1,1)` after normal LAND extent validation; present
VCLR still follows the exact selected-byte multiplication path. The exact
four-job build and CTest pass.

## 2026-08-17 - CLI-first compile plan

`offline_compile_plan` establishes the non-GUI product status interface. It
scans plugins in explicit load order, resolves winning records, joins effective
LAND context to winning exterior CELL coordinates, sorts jobs by worldspace and
cell, and emits NDJSON start/progress/worldspace/cell/complete events. ETA is
derived from actual completed work. Output-size estimation is explicitly null
until accurate placement supplies exact instance counts.

The stock `Skyrim.esm` plus `Update.esm` run parsed every event as JSON and
reported 880,125 winning records, 15,648 LAND/cell jobs across 34 worldspaces,
zero missing CELL-coordinate joins, and zero missing LAND context references in
about 0.50 seconds. Tamriel contributed 11,186 planned cells. ADR-0006 records
that this CLI must be completed and validated before a GUI wraps the event
stream.

## 2026-08-17 - Exact candidate XY, slope table, and water constraints

Complete candidate/caller reanalysis connected decoded LAND data to the first
accepted XY. `SampleLandscapeAlphaGrid` and `SampleLandscapeBaseGrid` now read
the actual row-major 3x3 bytes around a patch anchor. For stock LAND `0000A772`,
the first RockGrass grid has only its lower-right value nonzero at `0.4`.
Composed with seed `0xFFFFFFE4`, the exact density gate and two position draws
produce accepted grid coordinate `(7,5)`, packed XY `(8416,-8020)`, and world
XY `(8416,-57172)`. ID `15381`'s loaded body establishes the previously
ambiguous acceptance multiplier as exact `32768.0f`.

Temporary diagnostic `GrassOracle 0.3.39` captured the initialized 512-float
slope table and constants in private run `20260817T064920Z`. Table SHA-256 is
`6f418438721519dc0f3a994f4410bb96425834cffe044a8be54ab949f91119d7`;
raw log SHA-256 is
`02c022da14b768086aa75af86693309e00f815f44bd1a7ce9b46b2318e16881d`.
The table differed slightly from host `cosf`, so no approximation was accepted.

A temporary page-local write watch in `0.3.40` identified initializer RVA
`0xD2E2A0`; private run `20260817T065619Z` raw log SHA-256 is
`c21ce35c0cc671f708cbd2c254e86bfb3c8972bdeea219e9667a39e7c249abd6`.
The loop accumulates float step `0x3C490FDB`, invokes the executable's paired
sine/cosine math, and stores its second lane. Diagnostic `0.3.41` then captured
that bounded routine and constants; run `20260817T065718Z` raw log SHA-256 is
`f1d9dfa31d7aee45f56238e887a3f19c54505128a2a8e82439e9a5b8eb9b7c39`.
Reimplementing the observed range reduction and polynomial reproduces all 512
table entries bit-for-bit without storing captured bytes.

Caller ID `15372` directly copies GRAS distance, water state, minimum slope,
and maximum slope into context offsets `+0x30`, `+0x34`, `+0x3C`, and `+0x40`.
Candidate ID `15381` handles public states 0 through 5 with its six interval
branches; states 6 and 7 bypass the height filter because values above 5 jump
straight to slope evaluation. Slope normal Z is compared inclusively against
the generated maximum/minimum-degree cosine values.

`OfflineGrassCore 0.1.5` implements and tests these confirmed paths with
floating-point contraction disabled. All temporary diagnostics were removed.
Rebuilt `GrassOracle 0.3.37` private run `20260817T070154Z` retained canonical
digest `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`;
raw log SHA-256 is
`9d7e32a2ffbd4acd59fcc37fdac032c7f1b203cd92042fd5bdc1c04384def194`.

## 2026-08-17 - Exact CGID framing and standalone codec

An isolated fixture-only run loaded NGIO solely to repair Skyrim SE's native
save call and generated one real file,
`Tamrielx0002y-014.cgid`, in the project-owned 854-by-480 headless prefix. The
Steam and Fluorine prefixes were not used. The private file is 250,410 bytes,
SHA-256
`f0e1d1cefd6357074e1c9f95404e0c685ecfa941d8e4992eaf384437b8fbfa1c`,
and contains 7 types, 29 patches, and 7,781 instances.

Loaded native reader/writer IDs `76324`, `76327`, `76329`, `76351`, and `76352`
established the packed field order documented in
`docs/research/cgid-format.md`. NGIO's two physical writes are the serializer's
36-byte inline buffer followed by dynamic backing storage, not a semantic file
header. A new strict `OfflineGrassCore 0.1.6` codec parses the private artifact
to exact EOF and reproduces every byte after semantic decode/encode.

The independent GTS Black Book `Misc` release asset, SHA-256
`329da133cdfc81d27a68c266de53da89a21a1b53d2eeb2c7c219bf1acfb3d918`,
provided 142 additional files. The strict reader accepted 128; the remaining 14
are two complete documents concatenated. A diagnostic prefix pass consumed all
156 constituent documents with no framing failure. ADR-0007 therefore keeps
production decoding strict and preserves the still-opaque patch auxiliary.

## 2026-08-17 - CLI input-order preservation

A compile-pipeline audit found that `offline_compile_plan` decoded complete
GRAS records and ordered repeated LTEX GNAM subrecords but retained only GRAS
keys and set-deduplicated links. That was sufficient for counts, not for an
accurate generator: data/model fields and repeated order can affect parameter,
RNG, type-table, and instance order. The planner now retains complete winning
GRAS values plus one ordered GNAM vector for every LAND layer. Its distinct
`grass_types` value remains explicitly a summary, while `grass_links` reports
the ordered link count. The stock `Skyrim.esm` plus `Update.esm` rerun emitted
15,902 valid NDJSON events and the same 34-worldspace/15,648-cell totals.

Winning WRLD EDIDs and raw water inputs were then joined into the same jobs.
The two-plugin plan contains 38 winning WRLD definitions and names all 34
planned worldspaces. CELL XCLW is present on all 15,648 jobs but commonly uses
maximum float as a sentinel, so the event stream reports the raw CELL and WRLD
values separately and keeps effective water null pending the inheritance
experiment.

## 2026-08-17 - Final oracle restoration after CGID fixture

The temporary fixture-only oracle, NGIO DLL/configuration, and
`PrecacheGrass.txt` marker were removed from the isolated overlay. The normal
`GrassOracle 0.3.37` hook set was rebuilt with exactly four jobs and run without
NGIO in the project-owned headless prefix. Private run `20260817T072845Z`
completed 64 commits and retained canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 is
`f4a7e2ffcdec31429eb851020ca68c5bab43016de8f20e1037aa4741478f6df6`;
summary SHA-256 is
`682aea7c703469d671f079741a96e1f8dbcdd7f2dbf9055c2eb2cf3dcf8d4a3c`.

## 2026-08-17 - Exact accepted-instance tail

Reanalysis of the loaded Skyrim `1.6.1170.0` candidate body completed RVAs
`0x203E74..0x204321`. The complete 2,880-byte function capture has SHA-256
`04da906915164c4c9b201cf378cb9b699e8e1fd3c695123291f6206dc0d90c33`;
the 1,198-byte accepted tail has SHA-256
`e0442360c7b0de427b0e760be34c8e9e6ceb714931c8ee4ec7e52d779f97da35`.

The tail proves exact weighted VCLR lighting and color-range variation, the
asymmetric `[0,0.99]` clamp, linear-sine/positive-root-cosine rotation, both
default and fit-to-slope serialized matrices, and signed height-range variation.
Lighting, rotation, and height always consume three consecutive full-width RNG
draws; fit-to-slope consumes no extra draw. Only the fit flag branches in this
candidate body.

`OfflineGrassCore 0.1.7` implements the arithmetic with contraction disabled.
Starting from the already-matched first accepted XY, the standalone composition
draws `3329281601`, `1865719170`, and `3461362447`, then reproduces committed
word 3, words 4-12, and word 13 exactly. Words 14-15 remain literal zero.

## 2026-08-17 - Raw WRLD water/default decoding

Pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`
defines WRLD water FormIDs NAM2/NAM3, float LOD-water height NAM4, and DNAM's
ordered default-land/default-water floats at
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:3-17,99-104`.
Its parent structure at lines 93-97 pairs WNAM with a two-byte PNAM. Pinned
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7` independently names PNAM
bit 3 `Use Water Data` and defines the same water/default layouts at
`Core/wbDefinitionsTES5.pas:10645-10680` and
`Core/wbDefinitionsCommon.pas:9714-9734`.

The new standalone decoder preserves these raw fields plus EDID, validates
their exact payload sizes, and requires WNAM/PNAM as a pair. Synthetic tests
cover all decoded fields, optional absence, an incomplete parent, and a short
DNAM. The exact four-job build passed CTest 1/1.

`offline_plugin_scan Skyrim.esm` then decoded all 37 stock WRLD records. Of
those, 34 have parent data, 31 have NAM2 water, 30 have NAM3, 30 have NAM4, and
30 have DNAM. This confirms the schema-backed decoder accepts the official
master; it does not prove effective water inheritance. CELL default-water
representation, winning-override behavior, parent traversal, and fallback for
missing values remain the explicit experiment boundary.

## 2026-08-17 - Exact effective exterior-cell water resolution

Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` closes that boundary directly.
`src/RE/T/TESObjectCELL.cpp:102-114` returns negative `NI_INFINITY` (negative
FLT_MAX per `include/RE/N/NiMath.h:5`) when CELL DATA lacks `HasWater` or marks
an interior. Otherwise XCLW is literal only when strictly less than float
`2147483600.0f`; values failing the comparison select the owning WRLD default.

`src/RE/T/TESWorldSpace.cpp:17-24` implements that default as a loop: while the
current world has a parent and PNAM bit 0 `kUseLandData`, move to the parent;
then return its DNAM water height. This deliberately differs from the intuitive
bit 3 `kUseWaterData`. Pinned Mutagen names both flags independently in
`WorldspaceParent.cs:3-15`. Pinned xEdit
`Core/wbDefinitionsTES5.pas:1703-1719` confirms both legacy one-byte CELL DATA
and maximum-float XCLW `Default` input.

The standalone implementation mirrors the valid path and terminates malformed
graphs with explicit missing/cycle statuses. Tests cover one- and two-byte CELL
DATA, multi-level bit-0 traversal, non-traversing bit 3, finite/threshold/
absent/maximum/NaN XCLW, no-water/interior output, missing components, and a
cycle.

The `Skyrim.esm` plus `Update.esm` plan resolved all 15,648 jobs: 689
`resolved-cell`, 14,955 `resolved-worldspace`, and 4 `no-water`; every missing,
cycle, and interior count was zero. Each cell event now preserves raw DATA,
XCLW, DNAM, parent FormID/flags, resolved parent FormKey, effective water,
resolution status, and effective source worldspace.

The five-base-master plan also completed all 52,183 jobs: 754
`resolved-cell`, 51,425 `resolved-worldspace`, and 4 `no-water`, with zero
unsupported statuses.

## 2026-08-17 - CGID triangle-total constructor omission

Loaded Skyrim 1.6.1170 code establishes the construction chain for the CGID
type auxiliary word. Address Library ID 15383/RVA `0x204420` allocates the
`0x1A0`-byte grass shape and calls ID 76314/RVA `0xE1CF60`. That conversion
constructor copies the source `BSTriShape` triangle and vertex counts through
ID 70649/RVA `0xD2D1A0`, initializes the instance-array fields, and writes
`+0x17C`, but never writes `+0x178`. By contrast, ID 76313/RVA `0xE1CED0`
explicitly zeros the qword beginning at `+0x178` in the ordinary constructor.

The project-pinned CommonLib layout names `+0x178` only `unk178`. Newer
CommonLib commit `c995197d85a2d91547548978e91c79913264077a` labels the same
field `meshTriCount`, labels `InstanceGroup +0x48` `triCount`, and labels the
third serialized group-header word `triCount`; those names are corroborating
semantics, not a replacement for the pinned evidence. Native AddGroup code at
RVA `0xE1D7D0` multiplies `+0x178` by the group instance count and stores the
result at group `+0x48`. The visible-triangle virtual at RVA `0xE1D260` sums
that group field. Instance-buffer allocation instead uses instance count and
stride, not this triangle total. The available reader and layout evidence does
not yet establish whether the value changes draw submission or cache
acceptance after load.

Pinned xEdit GRAS definitions expose no triangle-count field. The inspected
stock `RockGrass01` NIF has one `BSTriShape`, 54 triangles, and 47 vertices;
its bytes do not contain the observed CGID factor `0x029D029C`. Together with
the omitted constructor write, this makes that factor allocator-provided
uninitialized state rather than an asset-derived prerequisite. Byte-identical
reproduction of such bytes is nondeterministic and must not depend on emulating
heap history. The shipping policy remains open between canonical zero and the
apparent intended `NIF triangleCount * instanceCount`, pending a bounded native
load/render comparison of otherwise-identical caches.

## 2026-08-17 - Safe exact CGID leaf filenames

**Confirmed:** the isolated native fixture uses
`Tamrielx0002y-014.cgid`. Pinned NGIO commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` independently formats its
cache-related fail key as `{}x{:04}y{:04}` at
`src/GidFileCache.cpp:657-663` and intercepts native `.gid` as `.cgid` at
`include/GrassControl/GidFileCache.h:132-159`. Coordinate width is a minimum
including the sign, not truncation.

The isolated pure builder reproduces that leaf name without touching a
filesystem. Focused tests cover positive/negative padding, zero, wider values,
both int32 extremes, and a safe embedded dot. Empty/all-dot EDIDs, both path
separators, drive/path syntax, NUL, newline, and DEL are rejected with explicit
errors. The strict EDID policy is a safety boundary layered on the confirmed
format, not a claim that Skyrim performs equivalent validation.

## 2026-08-17 - Validated atomic CGID delivery

The standalone core now keeps an encoded CGID in a uniquely and exclusively
created sibling temporary file until it has been flushed, closed, reopened, and
read completely. Validation requires the reread bytes to match the staged
bytes, strict decoding to exact EOF, `MeasureCgid` to match the file size, a
byte-exact decode/encode round trip, and an independently encoded expected
semantic document to match.

Only after those checks does delivery publish the file. Create mode is the
default and atomically refuses an existing name; explicit replace mode uses an
atomic same-filesystem replacement. Existing non-regular destinations and
unsafe filename forms are rejected without removal. Focused temporary-directory
tests confirm new creation, overwrite refusal with preservation, explicit
replacement, directory rejection, and cleanup with no final or temporary file
after validation failure.

This is a filesystem-safety result, not evidence that arbitrary plugin lists
can yet be compiled into production-accurate grass placement. The remaining
generator boundary is unchanged.

## 2026-08-17 - Exact grass texture-threshold setting identity

The existing loaded ID `18758` capture reads RVA `0x1FD88C0` at `0x2A9FBF`,
clamps it against zero, compares it with `1.0f`, and substitutes `0.9f` above
that range. Read-only inspection of the stock executable places the RVA at
`+0x8` in the setting object beginning at `0x1FD88B8`. Its initial qword is
zero, its name pointer resolves to `fTexturePctThreshold:Grass`, and its vtable
is RVA `0x1775178`.

The pinned 1.6.1170 Address Library maps ID `187079` to `0x1775178`. Pinned
CommonLib identifies ID `187079` as the `SettingT<INISettingCollection>`
vtable, while the preference-setting specialization maps elsewhere at
`0x1777928`. The exact public route is therefore the ordinary INI key
`[Grass] fTexturePctThreshold`, compiled default `0.0f`; it is not a GMST or
SkyrimPrefs setting.

The stock default and isolated INIs omit the key. Available static evidence does
not establish precedence when `Skyrim.ini` and `SkyrimCustom.ini` both contain
it. A one-run, three-sentinel isolated experiment now bounds that remaining
question. The offline core exposes only the confirmed key, section, and default
and deliberately implements no file-precedence policy.

## 2026-08-17 - Exact primary owning-LAND flags-5 surface composition

Reanalysis of complete loaded ID `18772` corrects the descriptor interpretation:
offsets `+0x40`, `+0x44`, and `+0x48` are all ordered triangle vertex positions.
ID `18793` consumes each one for triangle height. They are not separate
height/normal/color selectors. Offset `+0x3C` is the selected vertex consumed by
both ID `18794` for VNML and ID `18795` for VCLR. The grass caller passes flags
`5`; bit `4` selects the nearest vertex, while bit `1` materializes that selected
vertex's world XY at `+0x30/+0x34`. Those XY values match the reconstructed
`+0x3C` vertex in all 16 recorded descriptors, including descriptors where
`+0x3C` differs from `+0x40`.

**Confirmed:** the primary output is the checkerboard triangle height, the
normalized selected VNML copied to both smooth- and face-normal outputs, and the
selected VCLR. A decoded LAND without VCLR uses the previously captured opaque
white plane. ID `18754` continues to own the inclusive maximum
`cell minimum + 4096`; it assigns that boundary to the lower grid interval.
Focused standalone tests reproduce the first captured result at
`(8416,-57172)`—height `1459.25` and both normals
`(-0.0396201983,0.0396201983,0.998429)`—and cover the exact maximum border,
missing VHGT, missing VNML, present VCLR, and missing-VCLR white.

Private no-NGIO run `20260817T080647Z` retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`;
its log SHA-256 is
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.
Its complete neighbor-height range at `0x2AA920..0x2AAADF` independently
confirms the exact triangle operation order. Follow-up no-NGIO run
`20260817T080922Z` captured complete ID `18774` at
`0x2ABFD0..0x2AC94F`; its log SHA-256 is
`eca319534afebb303e982b8cbdd1f9924e43b725517658b621705c4ca3b15be5`
and its canonical digest was unchanged. On flags `5`, ID `18754` writes the
selected `+0x3C` vertex XY at `+0x30/+0x34`. ID `18774` compares those values,
calls ID `18794` for selected VNML, and copies the result to both normal outputs
before its generic interpolation branches. The owning-first normal resolver now
preserves the inclusive maximum, then floor-selects an explicitly supplied
neighbor LAND only when outside; a missing neighbor is reported explicitly.
The primary height/color composition remains deliberately owning-only rather
than silently crossing records.

Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` corroborates the loaded height,
color, and normal arrays at `include/RE/T/TESObjectLAND.h:62-82`, and maps the
public land-height wrapper to runtime ID `13344` at
`src/RE/T/TES.cpp:111-115`. The executable captures, rather than those layout
declarations, establish selection and float operation order.

## 2026-08-17 - Combined batching and neighboring-surface capture

Temporary read-only oracle `0.3.43` added exact loaded ranges for the full
`0x204350..0x204EEF` grass batching family, LTEX/LAND load functions, neighboring
height/color/normal wrappers, LAND lookup/guard helpers, and the live renderer
dispatch. It installed no new hook and ran without NGIO in the existing
project-owned headless prefix. Private run `20260817T080647Z` retained canonical
digest `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`;
its raw log SHA-256 is
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.

That run resolved the renderer slot to Address Library ID `108538`, a thunk to
RVA `0xE48150`. Address Library inversion identified exact ID `77298`
`0xE48150..0xE4818F`. The neighboring-normal wrapper likewise required exact ID
`18774`, `0x2ABFD0..0x2AC94F`. Temporary read-only `0.3.44` captured both in run
`20260817T080922Z`, raw log SHA-256
`eca319534afebb303e982b8cbdd1f9924e43b725517658b621705c4ca3b15be5`,
again with the canonical digest.

Both temporary range sets were removed. `GrassOracle 0.3.37` was rebuilt with
exactly four jobs and rerun without NGIO as `20260817T081009Z`; it retained the
canonical digest. The restored DLL, package, and raw-log SHA-256 values are
`d0d8ba086035b9314938cea96b0d49830b3bfa41a85d80aba08472ff3e265129`,
`b04d8996b2b44491662bf4e0d2b6011bbc4600c1b4354c1540d745728894163a`, and
`902db0d8c75f17c7a78ee5c106cac0ea516cdea5b3bd2b23242cba1e626a83dd`.

## 2026-08-17 - Exact CGID type ordering and group aggregation

Disassembly of the pristine `0x204350..0x204EEF` capture corrected an Address
Library attribution: ID `15382` is the `0xD0`-byte density/interpolation
predicate at `0x204350..0x20441F`. The caller's instruction at RVA `0x201905`
targets ID `15383`, `0x204420..0x204CFF`, which performs shape lookup/loading,
allocates the 0x1A0-byte multistream shape at `0x20487C..0x204893`, and calls
conversion constructor ID `76314` at `0x2048A6`. The extracted batching-family
bytes have SHA-256
`c9c13c726d7b6cfdc1acc9f9198806ee117698ed2d17b521c3e9279a38e30aa1`.

The caller's exact flow establishes the aggregation boundary. It supplies 16
GrassParam slots to ID `18758`, visits quadrants `0..3`, and visits each
quadrant's 64 spatial patches Y-inner/X-outer. A returned shape is entered into
the dynamic type vector before ID `15381` attempts candidates. Accepted packed
records are appended in call order. Only after finishing a quadrant does RVA
`0x201BBE..0x201BF8` call `DoneAddingInstances` for each type, passing that
type's persistent group-index vector.

Loaded BSMulti functions complete the path. ID `76318` begins a stride-16
staging buffer; ID `76319` appends complete accepted batches in order and has a
strict `<0x40000` byte bound. ID `76320` emits sequential chunks no larger than
shape `+0x17C`, calls ID `76323` with constant `30.0f`, appends returned group
indices, and emits no group for count zero. ID `76323` restores shape
`+0x6C/+0x70` on packed X/Y, scans XYZ, expands both sides by 30, computes center
then half extent, and stores the chunk count and wrapping auxiliary.

Exact ID `77298` has extracted SHA-256
`bf697b488a20acb9692b0f179f773936278710bd8fb1e7e0ac5362487602fc21`.
It reads `BSTriShape` triangle and vertex halfwords at `+0x158/+0x15A` and
returns `min(floor(65535/(triangles*3)), floor(65535/vertices))`. The stock Rock
mesh therefore yields 404. The real fixture confirms quadrant-preserving splits
`923 -> 404,404,115`, `942 -> 404,404,134`, `775 -> 404,371`, and `67 -> 67`.
Decoded minima/maxima from all 29 groups reproduce every stored center/extent
after the block-origin restoration and 30-unit expansion.

Pinned NGIO commit `cae68b63291b221dc79d36dc2751da35735c3ed6` explains dense
duplicate types at `src/Hooks.cpp:340-382`: patched ID `15383 + 0x129` reuses a
matching shape only below 128 KiB of staged records, while NOP6 at ID
`15385 + 0x68` disables the stock equal-key replacement branch so another shape
can occupy the hash chain. The new shape pointer is appended as a later CGID
type; native group capacity remains mesh-derived.

The pure standalone helpers now implement the closed portion: exact mesh group
capacity plus one-quadrant flushed-batch splitting, block-origin bounds,
30-unit padding, ordered packed-word copying, empty-flush behavior, and
per-chunk wrapping auxiliary. Focused tests include Rock's captured capacity and
`404/404/115` split. No private capture or oracle source is part of the core.

## 2026-08-17 - Exact effective LAND grass-parameter selection

**Question:** Which LAND texture declarations survive loading, in what order
does a patch consume their LTEX GNAM entries, and where do the local and total
limits apply?

**Runtime evidence:** Private no-NGIO run `20260817T080647Z`, raw log SHA-256
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`,
contains complete loaded IDs `18842`, `18845`, `18703`, and `18758`. ID `18842`
appends each non-null GNAM at list tail and ID `18845` returns that list.
ID `18703` stores BTXT by quadrant and ATXT by quadrant/slot, so later writes to
the same fixed slot replace earlier pointers. The runtime clamps an ATXT slot
above five and marks the record bad. ID `18758` visits base then alpha slots
`0..5`, requires at least one 3x3 alpha byte strictly above 25, and uses one
16-entry parameter array. Its local comparison occurs after the total-cap check
and stops only when the zero-based local count is greater than the setting;
setting two therefore admits three non-null entries. Caller ID `15372` confirms
quadrants `0..3` and Y-inner/X-outer traversal of 64 anchors per quadrant.

**Fixture reconciliation:** LAND `Skyrim.esm:000A772` resolves its first
effective parameters as Rock, Fern, and Snow, consistent with the private cache
type discovery order. Raw LAND declaration order or sorted FormKey order is not
the placement order. The evidence does not establish native cross-cell job
interleaving, so the CLI retains and labels only deterministic offline
worldspace/Y/X scheduling.

**Implementation:** `BuildEffectiveLandscapeTextureLayout` keeps the last BTXT
per quadrant and last ATXT per quadrant/slot and rejects malformed standalone
ATXT slots above five. `SelectLandscapeGrassLinksForAnchor` preserves duplicate
GNAM occurrences and returns each FormKey with base/alpha provenance and source
ordinal, applies the strict alpha activation test, then reproduces the inclusive
local and hard total stop order. Compile-plan cell and complete events expose
effective/overwritten declarations, inactive links, selected occurrences, and
both cap categories without calling them candidates or instances.

**Offline validation:** Focused tests cover last-write replacement, all six
alpha slots, malformed slot rejection, byte 25 versus 26, duplicate GNAM
ordinals, setting-plus-one behavior, negative local settings, the shared
16-entry stop, and malformed sampling input. The stock `Skyrim.esm` plus
`Update.esm` plan emitted 15,648 cells across 34 worldspaces, selected 2,008,007
parameter occurrences, rejected 2,548,025 inactive-alpha link occurrences, and
hit neither cap. This was offline parsing only; Skyrim was not launched.

**Confidence:** High for the fixed effective layout, per-anchor texture/GNAM
order, strict activation gate, and both cap semantics on Skyrim `1.6.1170.0`.
Native cross-job scheduling and RNG interleaving remain open.

## 2026-08-17 - Parser-neutral winning-asset boundary

**Question:** What is the smallest safe asset seam that can precede NIF and BSA
metadata decoding without embedding mod-manager assumptions in the core?

**Evidence:** Winning GRAS decoding already retains MODL verbatim. The stock
content audit established that base grass meshes are archived, while plugin
load order alone cannot express loose-file and archive overlay priority. Host
filesystem case behavior is also not a portable substitute for Skyrim's
case-insensitive virtual resource names.

**Implementation:** `NormalizeGrassModelVirtualPath` converts slash variants to
one ASCII-folded `meshes/...` key and rejects absolute, drive, traversal, empty,
control-byte, and root-only forms. `ResolveGrassModelAsset` queries an explicit
ordered source list and distinguishes found, clean miss, and terminal source
error. The in-memory provider supports proprietary-free fixtures. The loose
provider snapshots a Data-style direct `meshes` tree, ignores symlinks, exposes
source-relative provenance, and rejects keys that collide after folding.

**Validation:** Focused temporary-directory tests cover mixed separators and
case, already-prefixed paths, all unsafe path classes, source priority, exact
provenance, clean misses, memory collisions, Linux loose-file case folding and
collisions, non-mesh exclusion, and missing roots. The standalone core and its
tests build with exactly four jobs and pass without reading stock, Steam, or
mod-manager assets.

**Confidence:** High for the parser-neutral normalization, ordering, and loose
index behavior as specified and regression-tested. Archive ordering and BSA/NIF
decoding are deliberately unresolved by this slice.

## 2026-08-17 - Exact unresolved LAND-texture placement policy

**Question:** Do the 101 official LAND references to nonexistent
`skyrim.esm:000844` abort placement, select a default texture, or behave as an
absent fixed slot?

**Evidence:** Existing loaded capture
`20260817T080647Z/GrassOracle.log` has SHA-256
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.
Its complete ID `18703` range hashes to
`7f5cbf4b0ed62f92ab2c7b769c8f701c96f472a5e3b283459d4a120e0af01d54`;
ID `18758` independently hashes to
`03c1d733e24ed4304541356a07786f26740943f26a96e759e94a297008c9f519`.

BTXT resolves and unconditionally stores its result at `0x2A4637..0x2A4647`;
null is diagnosed at `0x2A4651..0x2A465F` and parsing advances. ATXT uses the
global default only for literal FormID zero at `0x2A472B/0x2A4778`. A missing
nonzero reference retains null through `0x2A473A..0x2A476F` and stores it in
the fixed slot at `0x2A477F..0x2A479C`. ID `18758` tests the base pointer at
`0x2AA032` and every alpha pointer at `0x2AA338`; null jumps past list traversal
and parameter accounting. ID `18703` ultimately returns success at `0x2A485D`
while retaining its bad-record diagnostic.

**Conclusion:** Offline placement must preserve the unresolved declaration as a
last-write null slot, then skip it before GNAM and cap accounting. It must not
abort the cell, revive an earlier overwritten texture, or substitute the
literal-zero ATXT default. The stock diagnostics remain reported. ID `18726`,
called during final bad-record handling, is not captured, but the stored null
and downstream placement skip are direct and high-confidence.

## 2026-08-17 - Strict SSE-v105 BSA provider

**Question:** Can archived winning grass-model bytes enter the parser-neutral
asset boundary without extraction, proprietary fixtures, or an unpinned host
compression library?

**Evidence:** Pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` establishes the version-105 header,
24-byte SSE folder record, ordered filename association, bit-30 compression
flip, embedded-name prefix, decoded-size word, and LZ4-frame payload. Pinned
xEdit independently confirms the sequential folder/file/name layout and XOR
compression rule. The vcpkg baseline already used by the project resolves LZ4
`1.10.0` with an exact upstream archive hash.

**Implementation:** `CreateSseBsaAssetSource` validates complete named metadata,
checked count arithmetic, name totals and terminators, file data offsets and
sizes, folded mesh-key uniqueness, and an immutable archive size before
publishing a source. Reads validate and skip embedded names, enforce a decoded
size ceiling, copy uncompressed bytes exactly, and decode one strict LZ4 frame
when the pinned target is present. Without it, compressed selection is an
explicit terminal error rather than an unverified fallback.

**Validation:** Runtime-generated project-authored v105 fixtures cover mixed-case
lookup, BSA provenance, default-compressed plus flipped-uncompressed semantics,
embedded names, optional LZ4 decode/unsupported behavior, bad version, file
offset beyond EOF, and case-fold collisions. Both offline test executables pass
after an exactly four-job build. No stock, Steam, Fluorine, or mod asset was
read.

**Confidence:** High for the named v105 table, bounds, uncompressed, embedded,
and compression-selection behavior. LZ4 frame code is enabled only in a pinned
dependency build; archive discovery/priority and NIF interpretation remain
separate.

**Private stock cross-check:** A temporary read-only harness indexed the local
stock `Skyrim - Meshes0.bsa` (SHA-256
`3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d`) in
8.138 ms and returned a clean miss for the canonical RockGrass path. It indexed
`Skyrim - Meshes1.bsa` (SHA-256
`49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880`) in
4.474 ms, matched the named entry, validated/read its stored compressed framing,
and then returned the designed `compressed unsupported` error in 0.008 ms
because this build lacks the pinned LZ4 target. It returned zero decoded bytes.
The temporary harness was deleted; no archive was extracted and Skyrim was not
launched.

A second bounded private check enabled the same provider against the installed
Fedora `lz4-libs 1.10.0-4.fc44` runtime using the exact matching `lz4-devel` RPM
downloaded only to a temporary directory. `rpm -Kv` verified its Fedora OpenPGP
signature; the headers identify LZ4 `1.10.0` and frame API version `100`. The
provider decoded `meshes/landscape/grass/rockgrass01.nif` entirely in memory to
2,501 bytes with SHA-256
`7a3c9f28107847aac4491299d6b28771944d5b8062bbeac9d907eab0c0a2af6c`,
exactly matching the previously documented independent NIF hash. Process exit
released the bytes; the RPM, header tree, harness, and binary were deleted and
their absence verified. No Fluorine component or game process was used.

## 2026-08-17 - First lossless offline whole-cell placement pass

**Question:** Can the now-standalone parser, density, RNG, surface, water,
slope, and packed-instance primitives reproduce a complete real cell without
Skyrim, and can they scale across the base masters?

**Implementation:** Added `BaseLandCompiler` as a logical placement boundary.
It prepares alpha, anchors, slope data, block origin, and one cell RNG; lazily
reconstructs VHGT once when a candidate first needs a surface; retains selected
parameter provenance and empty runs; and returns first-encounter GRAS metadata
plus lossless packed batches. It requires the captured inset-one/half-extent-128
policy and applies an explicit per-parameter work safety limit. Stock 256 KiB
drop behavior and NGIO's 128 KiB duplicate-shape behavior are intentionally
deferred to asset-resolved assembly.

`offline_compile_plan --compile-base-land` now reports per-cell logical types,
parameter batches, candidate and rejection counts, accepted instances, exact
packed payload bytes, quadrant totals, and packed-word diagnostics. The CLI
also accepts only explicitly supplied settings files and typed overrides, with
compiled-default/file/flag provenance and deterministic caller precedence.

**Validation:** The exact four-job build passes both core and settings test
targets. Skyrim plus Update produced all 15,648 cells ready while retaining
diagnostics for 101 unresolved effective LTEX slots across 37 cells. It produced
88,939,406 candidates, 13,600,394 accepted instances, and
435,212,608 logical payload bytes in about five seconds. The target cell
produced 7,781 instances. Its
seven runtime FormIDs, type order, per-type and per-quadrant counts, and defined
packed-word FNV-1a values are identical to `offline_cgid_inspect` over the
250,410-byte private CGID fixture. No Skyrim process or NGIO was used.

The five-base-master pass produced 52,179 ready and four missing-height cells in
about 7.4 seconds. Each missing-height cell is a Soul
Cairn LAND with an active density-passing candidate but no VHGT. The compiler
does not invent a surface default. Its command
returns nonzero when any requested placement cell is unsupported.

**Confidence:** High/exact for the successful primary owning-LAND path and its
packed payload order. NIF/BSA resolution, NGIO shape duplication, non-LAND
collision/cliff relocation, missing-VHGT fallback, and final CGID publication
remain separate gates.

**Assembly follow-up:** Added `AssembleNgioLogicalCgid` as a pure post-placement
stage. It requires nonzero resolved triangle/vertex counts for every encountered
GRAS, chooses the first created matching type whose current quadrant staging is
below NGIO's 128 KiB threshold, creates a duplicate otherwise, rejects a whole
parameter batch if even the selected type would reach 256 KiB, flushes at
quadrant boundaries, and delegates exact group chunks/bounds to the closed CGID
helpers. Tests cover the Rock `404/404/115` split, a two-type 128 KiB duplicate,
oversized-batch failure, and missing geometry. Canonical-zero triangle totals
must be requested explicitly; loader/render compatibility remains unclaimed.

## 2026-08-17 - Soul Cairn missing-VHGT boundary audit

**Question:** Can the four five-base-master Soul Cairn failures be completed
exactly from neighboring LAND or WRLD default data without another runtime
capture?

**Offline record audit:** A filtered five-base-master
`offline_compile_plan --compile-base-land` run reproduced exactly four
`missing-height-data` events. All are in winning Dawnguard WRLD `001408`
`DLC01SoulCairn`: CELL/LAND pairs `0127C4/00C0D9` at `(7,8)`,
`0127C3/00C143` at `(8,8)`, `01270E/00C0CD` at `(9,8)`, and
`012706/00C0CE` at `(9,9)`. Each reaches an active density pass for GRAS
`Dawnguard.esm:0078AE` before height reconstruction stops.

A bounded raw-record parser independently checked each winner. All four LANDs
have `DATA=0x1C` and texture-layer subrecords but omit VHGT, VNML, and VCLR.
Pinned xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbDefinitionsTES5.pas:7888-7902`, identifies `0x1C` as layers, unknown
bit `0x008`, and auto-calc normals, with the height/normal-present bit clear.
The winning WRLD contains WNAM raw FormID `0000003C`, PNAM `0x0004`, and DNAM
floats `0.0f/-10000.0f`. Its parent-land-data bit is clear. The two later base
masters cannot override Dawnguard records because neither TES4 header lists
Dawnguard as a master.

Neighbor inventory ruled out a unique adjacent source. LANDs `00C0CB` at
`(6,7)`, `00C0CC` at `(6,8)`, `00C0DA` at `(7,9)`, and `00C148` at `(8,9)`
also omit VHGT/VNML, while other surrounding cells contain independent height
maps.

**Loaded-code audit:** The complete ID `13344` capture floor-selects a CELL
from world XY, validates an exterior loaded CELL, obtains its LAND through ID
`18970`, and tail-dispatches to ID `18763`. Complete ID `18754` constructs an
in-bounds descriptor whenever `TESObjectLAND+0x40 loadedData` is non-null; it
does not inspect OBJ_LAND's height-map bit. Complete ID `18763` therefore uses
the owning `LoadedLandData` success path for these positions: it reads three
relative heights, interpolates, adds `+0x49C0`, and returns true. Its explicit
WRLD-default accessor ID `20483` is reached only after descriptor failure.

Complete ID `18703` shows that ID `18788` at RVA `0x2ACF00` initializes or
allocates loaded LAND data before the DATA/VHGT parse. No later write fills the
height plane when VHGT is absent. Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESObjectLAND.h:62-82`, confirms the inline height, color, normal,
and base-data layout. Existing private capture `20260817T080647Z` has raw
SHA-256
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`
and contains the complete queried wrapper/loader bodies except ID `18788`.

**Conclusion:** Neighbor fallback is disproved for an in-bounds owning query.
Using the WRLD's `0.0f` directly is a strong inference because an initialized
flat loaded plane would produce that result, but the exact height-base and
auto-normal values remain unobserved. Production continues to return explicit
`missing-height-data` rather than inventing a flat surface.

**Next capture:** Designed
`docs/experiments/soul-cairn-missing-vhgt-initialization.md`. The smallest
static range is complete ID `18788`, RVA `0x2ACF00..0x2AD0E0`, exactly
`0x1E0` bytes, plus only direct initialization callees. A single post-load
height/normal/base probe on LAND `00C0D9` is an acceptable behavioral
alternative. No Skyrim process was launched and no private fixture was
modified during this audit.

## 2026-08-17 - Immutable explicit-settings provenance

**Question:** Can a caller reproduce the exact explicit INI bytes used by a
compile without introducing a path-inspection/read race?

**Implementation:** `LoadExplicitGrassSettingsFiles` now opens each caller path
once with the file position at end, obtains the bound from that handle, seeks
that same handle to the beginning, and performs one read of `bound+1` bytes.
It rejects bounds over 1 MiB, short reads, and a sentinel byte beyond the
measured end. The owned result bytes feed both parsing and an internal SHA-256
implementation. `LoadedGrassSettings` retains ordered path/byte-count/digest
metadata; schema-1 `settings-input` events emit all three fields.

**Validation:** Focused tests match the standard SHA-256 empty and `abc`
vectors, verify exact ordered metadata for temporary INIs, rewrite a path after
load and confirm its returned settings/digest remain the original snapshot,
and reject a 1 MiB-plus-one file. On Linux, `/proc/self/cmdline` deterministically
reports an end position of zero while yielding content, exercising the
growth/trailing-byte rejection without a concurrent writer. The exact
four-job build and all three CTest targets pass. A plan-only stock invocation
with `/dev/null` emitted `bytes:0` and SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.

**Confidence:** High for byte identity and ordered offline provenance. This
does not claim or discover native Skyrim INI-file precedence.

## 2026-08-17 - Clean-room SSE NIF grass geometry metadata

**Question:** What is the smallest safe NIF parser that supplies the exact mesh
counts already required by logical CGID assembly?

**Pinned evidence:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes SSE's fixed
version tuple, modern block type/size/string tables, `NiNode`/`BSFadeNode`
serialization,
and the inline `BSTriShape` family. The block table makes full object-model
decoding unnecessary: only exact block zero and its exact first child need
interpretation.

**Implementation:** Added `DecodeSseGrassNifGeometry`, an independent
byte-span decoder. It requires canonical little-endian SSE framing, selects
only block-zero `NiNode` or serialization-identical `BSFadeNode`
`childRefs[0]`, accepts the four proven inline shape types, validates common
data and subtype sizes, and exposes explicit status, error, root type, block
index, child type, triangle count, and vertex count. Unknown unselected blocks
remain opaque. Nifly is neither linked nor copied.

**Validation:** A dedicated project-authored fixture builder covers the four
positive layouts, both root types, and the strict malformed-input matrix,
including every prefix truncation. The warning-as-error release build completed
with exactly four jobs and all three CTest targets passed.

A later bounded private integration pass supplied the installed stock BSAs
explicitly. It found all 25 distinct winning Skyrim.esm-plus-Update.esm GRAS
models in `Meshes1`; all 25 parsed ready as `BSFadeNode` plus direct child-zero
`BSTriShape`. RockGrass returned the independently known 54/47 count pair from
its 2,501-byte decoded asset. No asset was extracted or retained, and no game,
profile, or mod-manager process was accessed.

**Confidence:** High for the pinned SSE layouts, bounded parser behavior, and
the stock two-master corpus. Other modlists may use unsupported layouts and
remain fail-closed.

## 2026-08-17 - Ordered grass geometry catalog

**Question:** Can winning GRAS models flow from ordered assets to logical CGID
assembly without binding archive precedence to the NIF parser?

**Implementation:** Added `ResolveGrassGeometryCatalog`. It validates unique
GRAS FormKeys, canonicalizes each model path, resolves caller-ordered asset
sources, invokes the strict metadata parser, preserves request order, and emits
assembler counts plus asset/root/child provenance. It distinguishes unsafe
paths, not-found assets, provider failures, unsupported NIFs, and invalid input.

**Validation:** Synthetic NiNode and BSFadeNode assets in ordered memory
providers verify priority/provenance, exact counts and types, missing assets,
duplicate FormKeys, and malformed NIF propagation. The exact four-job build and
all three CTest targets pass.

**Conclusion:** asset-order discovery remains a caller responsibility, but the
complete count-resolution seam is now shared by loose and BSA providers and is
ready for generator CLI wiring.

## 2026-08-17 - Safe streaming CGID output-run boundary

**Question:** What is the smallest filesystem policy that lets a generation
CLI stream validated cells without inferring a game path or destroying an
existing cache?

**Implementation:** `PrepareCgidOutputRun` accepts only an explicit absolute
path ending in exact `Grass`. It rejects dot components, control bytes,
symlinked components, non-directory components, and missing parents. It may
create only the final directory and never enumerates or deletes existing cache
contents. `CgidOutputRun::Publish` revalidates the directory, derives the safe
cell filename, and delegates default no-clobber or explicit replacement to the
existing validated atomic CGID publisher. Every result carries the cumulative
attempted, published, failed, and byte counters used by progress events.

**Validation:** Project-authored temporary-directory tests cover final-directory
creation, reuse without content removal, safe filename composition, default
overwrite refusal and byte preservation, explicit replacement, counter
snapshots, missing-parent refusal without recursive creation, dot traversal,
regular-file destinations, non-directory parents, and both final and parent
directory symlinks. The focused warning-as-error target builds with exactly
four jobs and passes.

**Confidence:** High for bounded single-process policy and atomic per-file
delivery. Portable path revalidation is not represented as protection against a
hostile concurrent filesystem actor; such hardening would require native
directory-handle-relative operations.

## 2026-08-17 - Explicit ordered loose/BSA source configuration

**Question:** How can generator CLI wiring accept asset priority without
embedding Steam or mod-manager discovery in the standalone core?

**Implementation:** Added `ParseExplicitAssetSourceSpecs` for repeatable exact
`loose=<Data directory>` and `bsa=<SSE v105 archive>` values, listed highest
priority first. It preserves input indices, paths, and deterministic provenance
names. `CreateExplicitAssetSources` preflights every supplied path before
constructing the existing loose/BSA providers, returns no partial list on
failure, and preserves the specification order used by first-found resolution.
The parser bounds source count and path length and accepts an empty list without
discovering anything.

**Validation:** Focused temporary tests reverse two loose roots and prove caller
order alone selects the bytes, resolve a lower-priority project-authored v105
BSA after a loose miss, retain provider provenance, reject malformed and
oversized tokens, stop on a missing later path without publishing the earlier
provider, and propagate existing folded-path collision errors. The dedicated
target builds and passes without reading stock/profile data.

**Confidence:** High for explicit parsing, provider construction, ordering, and
provenance. Translating MO2/Vortex state into the authoritative ordered token
list remains outside the core and unimplemented.

## 2026-08-17 - First full offline stock CGID generation

**Question:** Can the completed primary-LAND, asset, NIF, assembly, and atomic
delivery seams produce and validate a complete stock cache without Skyrim or
NGIO?

**Implementation:** `offline_compile_plan --generate-grass` now requires an
absolute explicit output path ending in `Grass` and at least one repeatable
`--asset-source loose=...|bsa=...` in highest-to-lowest order. Initial placement
discovers only actually encountered GRAS models. The CLI resolves their
geometry, repeats placement/assembly to validate every semantic result and
exact file size, preflights all safe leaf names and collisions, and only then
prepares output. Publication repeats assembly again, checks exact totals, and
uses the validated atomic output-run API. No-clobber is default.

**Pinned build:** A temporary vcpkg checkout at baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` supplied LZ4 1.10.0 and zlib
1.3.2. The release build used exactly four parallel jobs and all five CTest
targets passed.

**Stock result:** With `Meshes1` before `Meshes0`, Skyrim.esm plus Update.esm
resolved 27 encountered GRAS records across 25 distinct model paths and
generated 15,648 files totaling exactly
438,678,257 bytes. It tested the known 88,939,406 candidates and accepted
13,600,394 instances. The run finished in 16.06 seconds with 462,664 KiB peak
RSS, zero semantic failures, zero write failures, and valid schema-1 NDJSON.
An independent four-process inspection decoded and byte-round-tripped all
15,648 outputs: 21,465 serialized types, 62,174 patches, and the same
13,600,394 instances. Of those files, 9,854 are the explicitly reported
four-byte zero-type policy case.

**Oracle comparison:** Generated `Tamrielx0002y-014.cgid` is exactly 250,410
bytes with seven types, 29 patches, and 7,781 instances. Type metadata/order,
patch/instance counts, and every packed-word digest match the private fixture.
There are exactly 36 differing bytes. A structural comparison proved they are
only the four-byte `instanceAux` fields of the nine Rock patches; after clearing
that field in both inputs, every byte is equal. The fixture values are the
previously proven constructor-uninitialized triangle-total residue, while the
offline output uses deterministic canonical zero.

**No-clobber result:** A second run against the populated directory completed
semantic preflight, found 15,648 existing destinations, attempted zero writes,
returned nonzero, and left the controlled file SHA-256 unchanged.

**Conclusion:** Complete primary-LAND CGID generation no longer requires a
Skyrim launch or NGIO. The remaining accuracy claims are deliberately bounded
by collision/cliff scene filtering, non-primary/missing-height surfaces, native
zero-type file policy, asset-order discovery, and triangle-total loader/render
compatibility.

## 2026-08-17 - Generator fail-closed and provenance audit

**Question:** Can a generation run publish a partial or unreproducible corpus
after a known semantic, destination, or repeat-assembly discrepancy?

**Implementation:** Generation now treats omitted winning LANDs as preflight
failures, checks destination collisions in an ASCII-folded Windows-compatible
namespace, validates every planned leaf in both create and replacement modes,
and rejects stale unplanned `.cgid` leaves in either mode. Direct failures
and cells blocked by a run-level failure are reported separately. Exact output
bytes become unavailable when semantic preflight is incomplete. Each plugin and
resolved NIF event identifies the exact in-memory snapshot by byte count and
SHA-256. The repeat pass compares a SHA-256 of every complete canonical CGID
encoding in addition to semantic totals. Native-unverified zero-type cells now
fail closed unless `--allow-unverified-empty-cgid` is supplied explicitly.

**Validation:** Both the normal and pinned-LZ4 trees built with exactly four
jobs and passed five of five CTest targets. The final explicit-opt-in 0.2.0
replacement run published 15,648 files and 438,678,257 bytes in 19.70 seconds
at 462,128 KiB peak RSS. A fresh four-process strict inspection decoded and
byte-round-tripped every file: 21,465 types, 62,174 patches, 13,600,394
instances, zero round-trip failures, and 9,854 zero-type documents. A current
no-clobber run reported all 15,648 destination conflicts, attempted zero
writes, returned nonzero in 11.94 seconds, and preserved controlled output
SHA-256 `782b2e6b682a11c5107695427415de63360f46bec2c14dbeb81018e4491a285e`.
The default empty policy separately reported 9,854 direct failures, blocked the
other 5,794 cells, and did not create its requested `Grass` directory. A
replacement run against a directory containing only a synthetic `Stale.cgid`
sentinel returned a terminal stale-leaf error before output preparation or any
publication and preserved sentinel SHA-256
`e57de0c4f4177ff4746188c5c0f66e4ac361c8c796b36d9c19b9ac5a4f39e4c0`.

**Conclusion:** Known semantic, filename, destination, repeatability, and empty
policy failures are fail-closed before publication. Per-file atomicity still
cannot make a replacement run directory-transactional after an unexpected
mid-write host I/O failure; that narrower hybrid-directory risk remains
explicit.

## 2026-08-17 - NGIO collision and cliff-relocation boundary audit

**Question:** Where must an offline collision implementation enter the proven
candidate pipeline, what scene and mutable state does pinned NGIO consume, and
how do its branches affect the captured global RNG?

**Evidence:** Read-only analysis combined the pristine Skyrim `1.6.1170.0`
candidate capture with NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, primarily
`src/Hooks.cpp:11-47,212-328`, `src/RaycastHelper.cpp:49-857`,
`src/Util.cpp:54-252`, and `src/ObjectHandler.cpp:5-134`. The existing private
NGIO fixture was not treated as collision evidence because its explicit INI
disabled both ray casting and cliffs; the installed `1.6.3` DLL also has no
claimed source identity with the audited checkout.

**Result:** The AE hook is exactly RVA `0x203E74`, after native slope checks at
`0x203E5E..0x203E6E` and before lighting, rotation, and height draws. A false
ordinary result jumps to `0x203D1E`; accepted or relocated candidates resume at
`0x203E79`. NGIO makes no grass-RNG call, so a collision rejection retains the
already-consumed density and two XY draws but skips the three accepted-tail
draws, changing all later candidates.

Default phantom overlap uses the LAND save-parent CELL; legacy rays and every
cliff ray use the player's active CELL. Collector inputs include collision
layers, reference/base-form identity, configured ignore/cliff lists, and
rendered nearest-vertex shape names. Cliff relocation casts upward 600 units,
applies slope and configured shape rules, and validates four offset support
rays. An unchanged result reruns ordinary filtering with cliff bodies ignored.
The source also mutates the shared `GrassParam::fitsToSlope` before support
validation and does not roll it back on later failure.

The pinned Address Library resolved the smallest companion wrapper ranges:
IDs `60938` at `0xB31690..0xB3174F`, `60941` at
`0xB317E0..0xB319CF`, `60949` at `0xB32220..0xB3224F`, `78799` at
`0xEC2D30..0xEC2ECF`, `78820` at `0xEC3BD0..0xEC3C2F`, `61535` at
`0xB45840..0xB4589F`, and `77988` at `0xE8C250..0xE8C2AF`.

**Decision:** ADR-0015 places a pure scene-query seam after base slope
acceptance and before any accepted-tail draw. It keeps owner and active scenes
distinct, retains mutable fit state for the parameter run, and fails closed when
requested scene data or query behavior is unsupported. A bounded three-object
runtime fixture is designed but was not launched during this audit.

## 2026-08-17 - Scene-query core contract and output-inventory correction

**Question:** Does the landed core preserve the audited collision boundary
without overstating the capabilities of the current generator CLI, and are
output inventory rules identical in both write modes?

**Implementation evidence:** `GrassRecords.cpp:58-72` decodes one 12-byte GRAS
`OBND` into signed 16-bit minima then maxima. `GrassSceneQuery.h:13-62` defines
the five results, candidate inputs, and terrain-only/required policies.
`BaseLandCompiler.cpp:156-170,448-570` enforces policy, invokes the query after
slope and before the accepted tail, updates the six counters, persists fit
state, and validates relocation. `CompilePlan.cpp:648-656` labels the CLI
`primary-terrain-only`; `CompilePlan.cpp:1600-1661` applies unsafe, case-fold,
case-spelling, and stale inventory rejection outside the write-mode branch.

**Validation evidence:** `PackedInstanceTests.cpp:635-659` covers signed and
duplicate OBND. The scene-query block beginning at line 3063 covers missing
required providers, unchanged acceptance, pre-tail rejection, relocation,
unsupported and query-error distinction, nonfinite/unchanged/non-unit
relocation failures, and persistent fit state. These are project-authored
fixtures; no runtime collision oracle was launched. A disposable CLI regression
also confirmed `primary-terrain-only` plus six zero scene counters in plan and
base-LAND output. Synthetic stale and case-mismatched leaves both produced
nonzero exits with zero attempts/publications and unchanged fixture hashes.

**Conclusion:** The reusable core seam is implemented and fail-closed, but the
CLI truthfully remains a no-query primary-terrain-only mode with zero scene
counters. Create-new and replace-existing both reject stale and case-conflicting
CGID inventories before publication; only exact planned-leaf replacement
differs between them. Stale inventory is a terminal `error`, while a planned
case conflict remains a per-cell failure followed by `complete`.

## 2026-08-17 - Placed-reference inventory and 0.2.1 stock regression

**Question:** Can collision-scene construction begin from resolved, lossless
winning REFR/ACHR data without confusing physical plugin grouping with runtime
attachment, and did adding that input or the scene-query seam change current
terrain-only output?

**Implementation:** Plugin scanning now preserves CELL child groups 8/9/10.
The placed-reference decoder validates finite transforms/scale and nonzero base
links while preserving flags, radians, optional data, and deleted tombstones.
The winning inventory resolves base, WRLD, CELL, XESP, and XOWN FormKeys,
validates base winners/types, and reports explicit failure categories. GRAS
signed OBND is also available to the already-landed post-slope/pre-tail query.
The later physical-index prerequisite pass now resolves and live-type validates
WRLD/CELL before classifying NAME. This gives missing/deleted/invalid-base
entries a trustworthy normalized physical owner, with owner faults taking
fail-closed precedence. Inventory entries also retain the opaque dense winner
identity from their shared compact snapshot.

**Validation:** The stock two-master inventory produced 713,023 entries:
712,929 decoded, 93 deleted, and one explicit REFR-to-SPEL invalid-base-type
exception; every malformed, unresolved, missing-base, and deleted-base counter
was zero. The ordinary and pinned-LZ4 0.2.1 builds each used four jobs and
passed all five CTest targets.

A fresh LZ4-enabled terrain-only generation published 15,648 files totaling
438,678,257 bytes in 19.06 seconds at 462,268 KiB peak RSS. Strict parallel
inspection found 21,465 types, 62,174 patches, 13,600,394 instances, and zero
round-trip failures. Its sorted per-file SHA-256 manifest is byte-identical to
the prior 0.2.0 corpus (manifest SHA-256
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`).

**Conclusion:** 0.2.1 adds collision prerequisites without changing a single
current primary-terrain-only CGID byte. Runtime enabled/attachment/large-ref
and Havok scene semantics remain explicitly unresolved.

## 2026-08-17 - Raw per-definition WRLD RNAM decoding

**Question:** Can large-reference declarations be preserved exactly, including
source and duplicate structure, without prematurely modeling Skyrim's runtime
merge and CELL attachment behavior?

**Pinned evidence:** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Worldspace.xml:74-84`, specifies one coordinate pair, a 32-bit count, and
eight-byte FormID/coordinate entries. xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsCommon.pas:9737-9762`, confirms serialized Y/X order and signed
16-bit coordinates. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`TESWorldSpace.h:100-110`, distinguishes full runtime-merged maps from the
duplicate/grid-filtered attach map. xEdit `wbLOD.pas:2386-2442` is corroborating
tool behavior over masters and overrides, not proof of runtime merge order.

**Implementation:** `DecodeWorldspaceLargeReferenceDefinition` accepts exactly
one WRLD payload plus explicit plugin and record indices. It records raw WRLD
FormID/flags, full subrecord and RNAM ordinals, signed outer and containing-cell
coordinates, raw reference FormIDs, and entry ordinals. Framing smaller than
eight bytes, a nonintegral eight-byte tail, or any count/exact-size mismatch is
rejected before allocation. Duplicate grids, FormIDs, and exact tuples remain
ordered data and are flagged/counted on later occurrences.

**Validation:** Project-authored synthetic records cover negative coordinates,
source provenance, zero-entry blocks, repeated grids, repeated FormIDs with
distinct positions, repeated exact tuples, wrong record type, short framing,
count mismatch, and trailing bytes. The exact four-job Release build passed all
five CTest targets. A disposable read-only scanner then decoded every source
WRLD in Skyrim.esm and Update.esm: 50 definitions, 40 with RNAM, 11,333 blocks,
193,930 entries, zero repeated grid blocks, 153,097 later repeated FormIDs, and
24,683 later repeated exact tuples.

**Conclusion:** Raw per-definition RNAM is closed. No CompilePlan path consumes
it. Runtime override merging, filtering, moved references, enabled state, and
owner/active CELL scene attachment remain the subject of the bounded follow-up
experiment.

## 2026-08-17 - Cell-bound query and stock base-definition inventory

**Question:** Can the scene-query seam distinguish overlapping worldspaces,
and can referenced base definitions be classified without guessing every
record's model layout?

**Implementation:** The query now exposes an immutable WRLD/CELL/coordinate
identity and `CompileBaseLandCell` separately receives the expected identity;
the two must match exactly before candidate work. Grass FormKeys are passed
nonowningly on the hot path. Payload FormIDs reject indices outside their
source context while the separately evidenced record-header fallback remains.
The new base-object inventory requires signed `OBND`, decodes `MODL` only for
the exact 23 generic schemas, and labels ARMO/no-model/NPC_/unsupported cases.
Diagnostic callers reuse one winner/resolver snapshot and reserve only placed
winners.

**Validation:** Both ordinary and pinned-LZ4 builds used exactly four jobs and
passed all six CTest targets. The two-master base-LAND run remained exact at
88,939,406 candidates and 13,600,394 instances with six zero scene counters.
The read-only reference/base diagnostic retained 712,929 decoded references,
93 tombstones, and the one REFR-to-SPEL exception. It produced 15,970 unique
bases: 12,185 decoded models, 822 absent generic models, 233 ARMO, 262 no-model,
2,467 NPC_, and one unsupported SPEL; all malformed/missing/deleted base
counters were zero. Peak RSS was 725,080 KiB in 0.93 seconds, down from the
earlier approximately 819 MiB diagnostic. Skyrim was not launched and no
BSA/NIF/profile/prefix was read.

**Conclusion:** plugin-data identity and ordinary base-model metadata are now
fail-closed inputs. Runtime large-reference merge/attachment, enabled state,
ARMO/NPC composition, NIF collision bodies, and deterministic Havok queries
remain explicit before collision-aware CLI generation can be enabled.

## 2026-08-17 - Winning base-object definition inventory

**Question:** After REFR/ACHR base resolution, which winning definitions may use
a common model-path decoder without confusing incompatible `MODL` schemas?

**Pinned evidence:** xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsTES5.pas:9623-9625`, supplies the exact REFR base set. Its generic
model helper at lines 873-886 is optional by default; ARMO lines 4049-4090 use
sex-specific world models and armature FormIDs; ASPC/TXST/SOUN and NPC_ have
separate schemas. `wbDefinitionsCommon.pas:6434-6448,9074-9090` confirms a
required `OBND` of two signed 16-bit vectors. Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` independently corroborates those
common records.

**Implementation:** Added an exact 23-type generic-model gate, explicit ARMO,
no-model, NPC, and unsupported classes, required signed bounds, and strict
optional generic model decoding. `BuildWinningBaseObjectInventory` deduplicates
resolved base FormKeys in first-reference order and retains use count plus
winning plugin/record provenance. All special and failure states have distinct
statuses and counters. No scene or CompilePlan path consumes the API yet.

**Validation:** Synthetic fixtures cover every type class, signed `int16`
extrema, missing/duplicate/wrong-sized bounds, absent/duplicate/empty/control-
containing models, malformed framing, binary special-schema `MODL`, missing and
deleted winners, an upstream invalid-base entry, later override selection, and
reference deduplication. The exact four-job Release build passed all six CTest
targets. No game, plugin, BSA, profile, or proprietary asset was read.

**Conclusion:** The generic base-model metadata boundary is closed at the
plugin layer. ARMO model selection, NPC composition, NIF collision extraction,
and runtime scene membership remain separate fail-closed blockers.

## 2026-08-17 - Compact winning-record index

**Question:** Can future physical-scene code query winner liveness and type
without owning another plugin-name string for every record?

**Implementation:** Added an immutable sorted index built from the existing
`ResolvedRecord` and `PluginIndex` snapshots. Plugin names are interned once;
each winner is a compile-time-checked 20-byte integer row retaining local ID,
type, source indices, and deletion state. Construction rejects empty keys,
out-of-range or unrepresentable source indices, duplicate FormKeys, and source/
snapshot deletion disagreement. Lookup distinguishes missing, live, and deleted
records; live-type lookup and deterministic read-only iteration are explicit.

**Validation:** Dedicated synthetic tests cover ordering, provenance, every
lookup state, exact-case identity, type matching, plugin interning, validation
failures, and empty snapshots. A 100,000-entry/ten-plugin benchmark measured
2,000,672 estimated owned bytes, 7 ms construction, and 3 ms for 100,000
successful lookups. Those timings are observations rather than thresholds. The
exact four-job Release build passed all eight CTest targets; no proprietary
input or runtime launch was used.

**Follow-up integration:** The diagnostic placed-reference and base-object
inventories now share one completed index, while the wide winner vector is
released before the 713,023-entry reference view is materialized. Stock counts
were unchanged and final two-master peak RSS was 725,080 KiB in 0.93 seconds.
Both ordinary and pinned-LZ4 exact four-job builds pass all eight tests.
The final coherence hardening binds the compact index to the resolver's exact
normalized context descriptor and verifies every winner against its source
record FormID; a same-count unrelated resolver is rejected in focused tests.
The index now also exposes an opaque `WinningRecordId` backed by the canonical
sorted row ordinal. Tests verify live/deleted identities, missing-without-ID,
reverse lookup, and out-of-range rejection.

**Conclusion:** compact immutable winner lookup is now proven in the diagnostic
inventory path and ready as an input to later scene construction. CompilePlan
is not wired to it, and it does not settle runtime membership or collision
behavior.

## 2026-08-17 - RNAM membership and XESP collision boundary

**Question:** Which plugin reference structures can already determine CELL
collision membership without inventing Skyrim runtime state?

**Evidence:** CommonLib `TESWorldSpace.h:100-110` confirms full/reverse/filtered
large-reference maps and filtered-map CELL attachment. SolitudeWorld's master
436-entry RNAM plus Update's 16 duplicate occurrences provide a bounded stock
cross-definition case: only REFR `00037EF1` at `(-14,25)` has matching outer
and containing cells. CommonLib enable-parent/children extras and pinned
Mutagen/xEdit XESP schemas confirm the authoring/runtime graph structures. NGIO
`RaycastHelper.cpp:299-319,599-616` checks only already-attached Havok bodies.

**Result:** large-reference membership accumulates contributing definitions,
then collapses duplicates and filters mismatched containing cells before CELL
attachment; normal winning-WRLD replacement is incorrect. Exact traversal and
conflict order remain unknown. XESP bit `0x01` is opposite-parent and `0x02` is
Pop In, but plugin-only parent XOR is xEdit tool inference rather than proof of
runtime body state. XLKR is separate and must not be treated as an enable edge.

**Conclusion:** raw RNAM and an authoring enable graph may be built losslessly,
but moved/deleted conflict handling, enable propagation, 3D/Havok timing, and
owner/active CELL attachment remain fail-closed runtime experiments. No game
was launched and no repository code changed for this research audit.

## 2026-08-17 - Immutable XESP authoring-graph inventory

**Question:** Can the confirmed XESP authoring structure be made available to
later physical-scene work without exposing an inferred runtime-enabled result?

**Implementation:** Added `EnableStateAuthoringGraph`, consuming the existing
placed-reference inventory and `WinningRecordIndex`. Construction admits only
active `DecodedRecord()` entries, validates every node against its winning type
and source record, preserves initial-disable and all raw XESP bytes, and
classifies graph-node, external, missing, deleted, invalid-type, and unavailable
placed-reference targets. Iterative traversal handles unbounded input depth
without C++ recursion and records root/terminal status, decoded-parent hops,
cycle representative, and cycle length.

**Validation:** A dedicated synthetic graph covers initially clear/set roots,
same-parent chains, opposite plus Pop-In, unknown bits and nonzero trailing
bytes, all six parent-target states, a two-node cycle, a node leading into that
cycle, skipped deleted/malformed inventory entries, and inconsistent inputs.
The exact four-job Release build passes all eight CTest targets. No plugin,
asset, profile, runtime, or private capture was read.

**Conclusion:** XESP structure is now a bounded immutable input. The API has no
XOR evaluator, `runtimeEnabled`, collision-membership, or CompilePlan/BaseLand
integration. The already-designed runtime fixture remains necessary before a
physical scene can include or omit any active reference on enable-state grounds.

## 2026-08-17 - Stock generic-base collision NIF inventory

**Question:** Which collision block families occur behind the now-resolved
generic base-model paths, and what bounded parser slice has meaningful stock
coverage?

**Inputs:** Read-only Skyrim.esm and Update.esm plus explicit
`Skyrim - Meshes1.bsa` then `Skyrim - Meshes0.bsa`; exact sizes and SHA-256
values are recorded in the focused note and Sources. Pinned LZ4 1.10.0 was
active. No game, profile, prefix, or mod-manager state was accessed.

**Method:** Reused the winning placed/base inventories and ordered BSA provider.
A disposable `/tmp` reader validated canonical SSE NIF header, type/index/size,
string/group, extent, footer, and root framing and counted block names without
interpreting or extracting proprietary payloads. Bytes and harness were deleted
after the audit.

**Result:** 12,185 decoded generic bases normalized to 8,141 distinct paths;
8,135 resolved, six were absent, and all found files passed structural framing.
7,051 files contained collision blocks. The inventory found 22 `bhk*` types and
86 exact type-set signatures. All 5,540 compressed-mesh files co-occur with
their data block and MOPP wrapper; the two dominant standard collision/body
chains alone cover 5,372 files. Total internal time was 674 ms and peak RSS was
730,316 KiB.

**Conclusion:** a clean-room block directory plus the two dominant compressed-
MOPP body chains is the smallest high-value parser slice. This is a prevalence-
based implementation priority, not evidence for attachment, filtering, MOPP
traversal, or hit-order semantics. All other signatures must remain explicit
unsupported results.

## 2026-08-17 - Duplicate CELL singleton hardening

**Question:** Should repeated DATA, XCLC, or XCLW subrecords overwrite earlier
values in the standalone CELL decoder?

**Evidence:** Pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Cell.xml:21-32,71-75`, models each field once rather than as a list. Pinned
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsTES5.pas:4193-4266`, likewise declares one required DATA, one
cell grid, and one water height. The existing GRAS decoder already rejects
duplicate singleton DATA and OBND fields.

**Implementation:** `DecodeCellRecord` now tracks each recognized singleton
and rejects a second occurrence before replacing decoded state. Valid one- and
two-byte DATA, eight- and twelve-byte XCLC, and four-byte XCLW behavior remains
unchanged.

**Validation:** Focused synthetic records with two valid DATA, XCLC, or XCLW
subrecords are all rejected. `cmake --build build/offline --parallel 4`
succeeded and the complete eight-test CTest suite passed. No plugin, game,
profile, runtime, or private capture was read.

## 2026-08-17 - Canonical SSE NIF block-directory core

**Question:** Can later collision parsers receive exact typed block slices
without duplicating NIF framing or inheriting the grass parser's one-root and
root-child assumptions?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
`include/BasicTypes.hpp:135-169`, `src/BasicTypes.cpp:572-695`, and
`src/NifFile.cpp:206-227,1478-1501`, establishes the canonical SSE tuple,
header tables, block-size traversal, and trailing root footer. No upstream code
was linked or copied.

**Implementation:** Added `DecodeSseNifBlockDirectory`, a parser-neutral,
bounded reader that owns type/string/group/root metadata and retains exact
absolute block extents over caller-owned immutable bytes. It preserves zero,
multiple, ordered, and repeated roots, treats group values as opaque framing,
and does not parse any object or collision payload.

**Validation:** Project-authored fixtures cover exact and zero-size spans,
empty directories, multi/repeated/zero roots, every strict prefix truncation,
all table/status families, invalid extents and roots, and exact-footer trailing-
byte rejection. The exact four-job build succeeded and all 11 CTest targets
passed. No Skyrim process, plugin, archive, NIF asset, profile, prefix, or
private capture was read.

**Private stock cross-check:** A later disposable read-only run used the exact
F-077 input hashes and explicit Meshes1-then-Meshes0 order. All 8,135 found NIFs
returned `ready`; 228,762 block views and 92,943 type declarations had zero
extent, type-index, unused-declaration, or root-view discrepancy. Every file
had one root and the four root-type counts exactly matched F-077. The run took
0.71 seconds at 715,332 KiB peak RSS; decoded bytes and the temporary harness
were removed without accessing a game process, profile, prefix, or Fluorine.

**Conclusion:** later collision decoders now have a strict reusable directory
seam. Object graphs, transforms, collision attachment, body/shape payloads,
MOPP data, filters, and query behavior remain unsupported and fail-closed work.

## 2026-08-17 - Immutable physical-reference authoring index

**Question:** Can exact CELL ownership declarations and compact placed-reference
rows be prepared without inventing Skyrim's runtime scene membership?

**Implementation:** Added `PhysicalReferenceIndex` over caller-supplied plugin
bytes/indexes, a resolver-bound `WinningRecordIndex`, the exact complete
`PlacedReferenceInventory`, and an optional matching
`EnableStateAuthoringGraph`. Construction validates snapshot and inventory
completeness, winning/source provenance, CELL singleton fields and identity,
raw-to-normalized WRLD/CELL/NAME links, finite transforms, and the centralized
pinned-xEdit REFR/ACHR base-type predicate. Rows use dense reference/base IDs,
occupy exactly 44 bytes, and are deterministically ordered independently of
inventory traversal.

**Failure policy:** Malformed and coordinate-ambiguous CELLs remain explicit
blocked buckets. Nondecoded/rejected entries block only a trustworthy owner
CELL when available and otherwise become global. Group 8, group 10, XESP, and
initial-disable declarations are preserved without attachment/enable
inference. RNAM is not consumed, so every exterior bucket with WRLD/XCLC
identity unconditionally carries `largeReferenceMergeUnknown`.

**Validation:** Dedicated project-authored fixtures cover exact rows/lookups,
permuted input, malformed and duplicate-coordinate CELLs, local/global
failures, deleted tombstones, graph mismatch, omitted/duplicate inventory,
nonfinite transforms, and forged invalid base types. The exact four-job build
succeeded and all 11 CTest targets passed. No stock content, asset, profile,
prefix, runtime, or private capture was read.

**Conclusion:** compact physical authoring facts are ready as an immutable
prerequisite, but no bucket or row states collision-scene inclusion. RNAM merge,
attachment, runtime enable state, collision graph/body decoding, filters, and
query order remain fail-closed future layers.

## 2026-08-17 - Compact immutable RNAM occurrence index

**Question:** Can every raw large-reference occurrence be resolved to compact
winning identities without prematurely implementing Skyrim's unknown merge and
attachment policy?

**Implementation:** Added `LargeReferenceOccurrenceIndex` over a span of raw
`WorldspaceLargeReferenceDefinition` values, a `FormIdResolver`, and a
`WinningRecordIndex` that must share the same nonempty snapshot descriptor.
The immutable index stores 40-byte definition, 28-byte block, and 36-byte
occurrence rows. It retains input order, all raw IDs and record flags, every
source plugin/record/subrecord/RNAM/entry ordinal, signed outer and containing
coordinates, and all decoder duplicate flags. Live and deleted WRLD/REFR
targets carry dense `WinningRecordId` values; missing, deleted, wrong-type, and
invalid-context outcomes remain distinct counters and statuses.

**Policy boundary:** An outer/containing coordinate mismatch is marked as the
confirmed runtime filter candidate but the row remains present. The API does
not merge definitions, infer cross-definition duplicates, choose a winner,
reorder occurrences, attach a CELL, or claim collision-scene membership.
Snapshot mismatch and every stored ordinal/count outside the 32-bit compact
range fail construction.

**Validation:** A synthetic Solitude-like fixture preserves master and override
occurrences separately while resolving both through their correct source
contexts. It covers repeated cross-definition FormIDs, local duplicate flags,
signed coordinate mismatch, live/missing/deleted/wrong-type/null/out-of-context
references, live/missing/deleted/wrong-type worldspaces, snapshot mismatch, and
wide source ordinals. `cmake --build build/offline --parallel 4` succeeded and
all 11 CTest targets passed. No plugin, asset, profile, runtime, or private
capture was read.

## 2026-08-17 - Diagnostic authoring-index integration

**Question:** Do the completed enable, direct-reference, and raw-RNAM indexes
construct together over the stock Skyrim.esm-plus-Update.esm snapshot while
retaining every fail-closed boundary?

**Implementation:** `offline_load_order_scan` now builds the
`EnableStateAuthoringGraph` and `PhysicalReferenceIndex` immediately after the
complete placed-reference inventory. It separately decodes every source WRLD
definition in plugin/record order and builds `LargeReferenceOccurrenceIndex`.
Any decoder or constructor error terminates the diagnostic. Summaries are copied
and the immutable indexes released before later diagnostic inventories, so the
tool does not retain them as an inferred scene or feed CompilePlan.

**Confirmed stock result:** All 713,023 winning references were represented;
712,929 became compact direct rows, 93 were deleted tombstones, and the one
official invalid-base entry became a CELL-local incomplete blocker. There were
17,682 live CELL buckets: 621 interior, 17,061 exterior, zero malformed, and 68
coordinate-ambiguous. Global blocker bits were zero; every exterior bucket
still carried its per-bucket unknown-RNAM blocker. The enable graph retained
712,929 nodes and 23,268 relations with zero cycles or unresolved parent-target
statuses.

Effective masks blocked 17,644 buckets: one incomplete-direct, 618 persistent-
attachment, zero visible-distant, 935 enable-state, and 17,061 RNAM-merge
unknown cells, with overlapping categories. Thirty-eight interior buckets had
none of these authoring blockers, but no collision-body readiness is implied.

All 50 source WRLD definitions produced 11,333 blocks and 193,930 occurrences.
Target resolution classified 193,913 live and 17 deleted REFR winners, with no
missing, invalid-type, or invalid-FormID target. Source-local flags counted
153,097 later duplicate FormIDs and 24,683 later duplicate exact tuples; 152,282
occurrences had differing outer/containing coordinates. These values are an
occurrence inventory, not a runtime merge.

**Validation:** The exact four-job build and all 11 CTest targets passed. The
final read-only diagnostic exited zero in 1.30 seconds at 972,644 KiB peak RSS. It
read the two stock masters in place, wrote only disposable `/tmp` logs, and did
not launch Skyrim or access a profile, prefix, BSA, NIF, or private capture.

**Conclusion:** the compact authoring prerequisites compose over stock data,
but the diagnostic establishes no scene-ready CELL. RNAM merge/attachment,
group-8/group-10 ownership, mutable XESP state, collision bodies, and query
ordering remain separate blockers.

## 2026-08-17 - Canonical SSE NIF relational scene graph

**Question:** Can collision parsing begin from validated local transforms and
object parentage without guessing subtype payloads or treating every reference
as a scene edge?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes the common canonical-
SSE NiObjectNET/NiAVObject prefix, NiNode child/effect arrays, five exact node
layouts, the closed 43-type AV factory set, and transform validity invariants.
Pinned CommonLib corroborates runtime inheritance and field roles only.

**Implementation:** Added `NifSceneGraph` over `NifBlockDirectory`. It decodes
the common prefix for all 43 AV descendants and child/effect arrays for all 19
nodes. Only child arrays create parent/reachability edges. It validates all
references, finite transforms, nonzero scale, exactly nonsingular rotation,
root uniqueness/parentage, single parents, and acyclic topology. Unknown
reachable targets and opaque known-node suffixes return explicit incomplete
status. `RelationallyComplete()` expressly makes no full-payload or scene claim.

**Synthetic validation:** The exact four-job build succeeded and all 12 CTest
targets passed. Dedicated fixtures classify all 43 AV types and cover every
reference family, strict truncation, invalid/default directory, leaf roots and
children, opaque node suffixes, orphans, cycles, parent conflicts, roots, and
transform failures. An unknown `bhk`-prefixed type remains unresolved rather
than being rejected by a name heuristic.

**Private stock cross-check:** Reusing the exact F-077/F-079 input hashes,
ordered Meshes1/Meshes0 sources, and pinned LZ4 1.10.0 found the same 8,135 of
8,141 paths with zero read/directory error. All 8,135 sole roots decoded
exactly. Results were 7,504 ready and 631 relationally incomplete files; the
latter reached 1,189 opaque node suffixes across seven types. There were 15,691
exact nodes, 32,295 prefix-decoded AV leaves, and 179,587 fully opaque blocks,
with no malformed graph status. The asset/parse loop took 269 ms; total process
time was 1.12 seconds at 735,840 KiB peak RSS. No asset bytes were extracted or
retained, and the temporary harness was deleted.

**Conclusion:** exact transform and child topology are now available as a
bounded prerequisite. Node suffixes, collision payloads, world transforms,
attachment, filters, and deterministic query order remain separate blockers.

## 2026-08-17 - Stock coordinate-ambiguous CELL audit

**Question:** Do the 68 ambiguous physical buckets represent malformed CELL
ownership, scanner-context errors, or valid duplicate exterior declarations?

**Method:** A disposable harness iterated the production physical index through
`CellAt`, re-decoded every affected winning CELL, re-resolved its source WRLD
context, joined winning LAND records by exact dense CELL identity, and counted
the retained direct-reference group and XESP fields. It read only the pinned
Skyrim.esm and Update.esm inputs and was deleted after the audit.

**Confirmed result:** The 68 buckets are 34 `(WRLD,0,0)` pairs. Every pair has
exactly one persistent-major CELL and one ordinary CELL. All CELL DATA values
are `0x2`, all are exterior, scanner WRLD resolution matches 68/68, and no
malformed-CELL blocker occurs. Persistent buckets contain all 18,551 group-8
references; ordinary buckets contain all 2,237 group-9 references; group 10 is
zero and total XESP is 1,281. Fourteen winning LANDs point to ordinary CELLs by
exact FormKey and all fourteen form valid current plan jobs.

**Policy:** Both dense CELL identities remain preserved. Coordinate-only lookup
stays fail-closed; an explicit LAND-to-CELL link may schedule its exact job but
does not choose a general coordinate winner. Persistent group-8 attachment and
collision membership remain unknown. The focused note records all 34 pairs,
input/harness/core hashes, commands, and the smallest runtime capture.

## 2026-08-17 - Canonical SSE compressed-MOPP serialization

**Question:** What is the smallest exact serialized collision-chain boundary
that can follow the relational NIF graph without inventing Havok runtime
semantics?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` supplies base-first transfer,
reference encoding, version gates, and every field/count in the dominant
`bhkCollisionObject` through `bhkCompressedMeshShapeData` chain. Pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`
corroborates only the corresponding loaded runtime layouts.

**Confirmed result:** The five block formats and reference roles are exact for
canonical SSE. The fixed/leading sizes are 10 bytes, `250 + 4*N`,
`41 + dataSize`, 56 bytes, and 54 bytes before the compressed-data variable
sequences. Material tables, transforms, big vertices, big triangles, and chunk
records have exact serialized widths and count framing.

**Runtime boundary:** CommonLib's narrower material arrays, scaled 48-byte
transforms, 16-byte big triangles, and rearranged filter/material fields differ
from those serialized records. This proves conversion is required but does not
prove narrowing, inserted values, MOPP interpretation, chunk reconstruction,
filter packing, body transforms, or native query behavior.

**Next step:** A designed isolated experiment compares two distinguishing
inputs across repeated fresh processes, captures pre/post hashes and exact
loaded type links, and labels every mapping independently. No parser was
implemented, no proprietary asset was read, and Skyrim was not launched.

**Conclusion:** serialization is closed enough for a strict record-only
decoder; geometry, collision, and scene readiness remain fail-closed.

## 2026-08-17 - Dominant serialized collision-chain core

**Question:** Can the exact F-084 chain be decoded and owned without allowing a
caller to mix graph snapshots or misread serialized readiness as collision
readiness?

**Implementation:** Added `NifCollisionChain`. Its public entry point accepts a
directory and owner index and internally derives the relational graph from that
same directory. It validates owner reachability, local attachment and child
types, nonnull pointer target AV types, distinct reference roles, block EOF,
checked bounded counts and aggregate storage, finite scene-use floats, and
strict Boolean encoding. It owns all fixed records, opaque MOPP bytes, and raw
CMSD tables/chunks. An unrelated incomplete graph branch does not reject an
exact local owner. Semantic blockers remain mandatory; constraints, named
materials, and convex pieces have precise unsupported statuses preserving the
parsed chain.

**Correction from stock evidence:** Seven mushroom-family compressed shapes use
raw `0xFFFFFFFF` in the serialized unknown field. Treating that opaque field as
a finite float falsely rejected valid assets. The final API retains its `u32`
bits while validating radius, scaling, and other scene-use floats.

**Validation:** Project-authored fixtures cover both rigid names, nonadjacent
blocks, distinct/null pointer targets, an unrelated incomplete branch, raw-
width traps, all strict prefixes/trailing bytes, references/types/cycles,
float/Boolean failures, independent/nested/aggregate allocation caps, and
semantic-unsupported counts. The exact four-job build and all 13 CTest targets
pass.

**Private stock cross-check:** Exact F-077 hashes and ordered Meshes1/Meshes0
sources yielded 8,135 ready post-F-086 graphs. Sole-root decoding produced
5,108 serialized-ready dominant chains, 1,844 absent root attachments, and
1,183 alternative-type results: 52 collision-object, 1,084 rigid-shape/MOPP,
and 47 MOPP-child/compressed-shape. No malformed, allocation-cap, constraint,
named-material, or convex-piece result occurred. Maximum MOPP size was 123,867
bytes; all maximum vector counts were below 2,000 and the largest per-chunk
count was 765. The run took 1.14 seconds at 735,680 KiB peak RSS. No asset bytes
or temporary harness were retained.

**Conclusion:** exact serialized ownership is implemented. Loader conversion,
triangle reconstruction, runtime filters/bodies, target/body association, world
transforms, attachment, MOPP execution, and deterministic queries remain
explicitly unsupported.

## 2026-08-17 - Exact stock-reached SSE node suffixes

**Question:** Can the seven suffix families behind every F-082 stock graph
incomplete result be decoded without inventing runtime visibility or culling?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` gives fixed canonical-SSE layouts:
three range bytes for `BSBlastNode`/`BSDamageStage`, eight multibound bytes,
seventeen ordered-node bytes, five value-node bytes, two billboard bytes, and
six switch bytes. Only multibound culling has a subtype gate, user `>=12`.

**Implementation:** Added typed raw suffix alternatives to `NifSceneGraph`.
Every layout requires exact EOF; ordered floats must be finite and multibound
references null or in range. Unknown flag/enum values, the raw ordered Boolean
byte, and switch index remain preserved. Neither multibound reference nor
switch index contributes parentage or reachability.

**Validation:** Dedicated synthetic fixtures cover all fields, strict prefixes,
trailing bytes, non-finite floats, reference framing, and topology neutrality.
The exact four-job build passes all 13 tests. The F-085 disposable stock harness
then reported 8,135 graph-ready, zero incomplete, and zero malformed files,
clearing the previous 631 files and 1,189 reached suffix occurrences.

**Conclusion:** the seven serialized layouts and relational topology are exact.
Range/switch selection, billboarding, value/ordering behavior, multibound
culling, world transforms, attachment, and collision-scene meaning remain
explicitly unverified.

## 2026-08-17 - Aggregate relational-graph allocation hardening

**Question:** Does F-085's bounded collision payload still admit unbounded
allocation while constructing its required F-082/F-086 relational graph?

**Finding:** Yes. Each counted AV-object or node reference array had a separate
one-million-entry cap, but there was no graph-wide total. The chain decoder
constructs this graph before its own four-MiB payload budget, so several valid
large arrays could amplify memory independently.

**Implementation:** Added a conservative eight-MiB scene-graph budget covering
copied strings/types, blocks, roots, persistent graph arrays, every decoded
reference vector, incomplete-reference records, and bounded traversal scratch.
Over-budget input returns `decodedStorageLimit` before allocation; allocation
failure returns `allocationFailure` instead of escaping the result API.

**Validation:** A project-authored node with three individually under-cap
reference arrays but an over-budget aggregate now fails at the shared budget.
The focused scene-graph and collision-chain targets pass together. The standard
and pinned-LZ4 release trees had already passed 13/13 before this hardening; the
follow-up full matrices are closed by the 2026-08-20 F-088 validation with
14/14 passing in both trees.

**Conclusion:** the relational prerequisite and serialized chain now both have
aggregate memory bounds. These are defensive implementation policies, not
serialized-format or runtime-engine limits.

## 2026-08-20 - Conservative collision authoring/local inventory

**Question:** Can the offline pipeline join placed-reference membership
provenance to decoded NIF collision assets without implying native scene
readiness?

**Evidence and implementation:** Project-authored synthetic tests establish a
transactional, bounded `CollisionAuthoringInventory` join. Distinct catalog
assets are evaluated once in catalog order; local readiness requires exactly
one serialized-ready owner chain and successful CMSD-local decoding. Group 9
direct-cell candidacy is independent of local geometry and requires an empty
effective physical blocker set. NPC/ACHR, group 8, group 10, unknown groups,
missing bindings, unavailable assets, and blockers remain explicit diagnostics.

**Conclusion:** The join is a confirmed authoring/local-geometry boundary.
World transforms, attachment, MOPP/Havok conversion, runtime enable state,
scene membership, and query equivalence remain **Unknown** and are not wired.
See ADR-0021 and `docs/research/collision-authoring-inventory.md`.

## 2026-08-20 - Collision-authoring correction hardening

**Evidence:** Review of the first implementation found that the decoder was
given a full aggregate input budget before each asset and that the CLI JSON
helper copied arbitrary high bytes into strings. The corrected implementation
passes the pre-asset remaining triangle/input/retained-byte budgets at
`offline/src/CollisionAuthoringInventory.cpp:718-740`, then accounts measured
input at `:741-747`; project-authored two-ready-asset tests at
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-704` prove the second
asset fails closed at the remaining triangle, input-element, input-byte, and
retained-byte budgets. The exact JSON policy and malformed UTF-8 coverage are
at `offline/src/Json.cpp:9-88` and `offline/tests/JsonTests.cpp:17-47`.

**Evidence:** Both opt-in private manifests now share
`offline/src/PrivateOutput.cpp:18-380`: lexical and weak-canonical aliases,
existing symlink/hardlink equivalence, exclusive sibling temporary creation,
write/flush/close checks, and atomic replacement. Synthetic coverage is at
`offline/tests/PrivateOutputTests.cpp:39-160`. These are filesystem and
serializer guarantees under a caller-controlled target-directory trust
precondition, not defenses against concurrent untrusted namespace mutation.

**Conclusion:** The correction is **Confirmed** for the bounded offline
diagnostic boundary. Native collision attachment, world transforms, MOPP/
Havok behavior, and query readiness remain **Unknown**; no approximation or
scene-provider wiring was added.

## 2026-08-20 - Collision-authoring storage and exclusive-delivery hardening

**Evidence:** The inventory now measures actual retained capacities after
construction: top-level, owner, and triangle vectors use `.capacity()` and
strings use their resulting byte capacities. The storage categories and
all-or-nothing cap check are implemented at
`offline/src/CollisionAuthoringInventory.cpp:261-329` and `:948-960`, with
synthetic category assertions at
`offline/tests/CollisionAuthoringInventoryTests.cpp:507-540`. The CMSD decoder
checks the actual post-`reserve` triangle capacity before filling it at
`offline/src/NifCompressedMeshGeometry.cpp:658-669`; the residual empty-CMSD
case is at `offline/tests/CollisionAuthoringInventoryTests.cpp:706-735`.

**Evidence:** Private output temporary files are created with an exclusive
retained descriptor/handle, checked partial writes, file flush, close, and
same-directory atomic replacement. POSIX uses `O_EXCL|O_NOFOLLOW`, mode 0600,
and `fsync`; Windows uses `CREATE_NEW`, the process default/inherited DACL,
`FlushFileBuffers`, and `MOVEFILE_WRITE_THROUGH`. Under the caller-controlled
target-directory trust precondition, pre-existing candidate collisions and
symlinks are not opened. The implementation and durability/race non-claims
are documented at `offline/include/ogc/PrivateOutput.h:18-29` and implemented
at `offline/src/PrivateOutput.cpp:324-380`. Deterministic existing-file and
symlink collision tests leave colliding targets unchanged at
`offline/tests/PrivateOutputTests.cpp:93-145`; the tests do not simulate an
attacker race.

**Conclusion:** These are **Confirmed** local storage and file-delivery
properties. They do not establish filesystem directory-entry durability on a
crash, native collision attachment, transforms, MOPP/Havok behavior, or
scene/query readiness.

## 2026-08-20 - Large-reference authoring audit without native merge selection

**Question:** Can serialized RNAM occurrences be joined to final winning
REFR/direct-CELL metadata for deterministic authoring diagnostics while
refusing to select native merge winners or attach collision scenes?

**Confirmed implementation evidence:** `LargeReferenceAuditIndex` preserves one
row per occurrence in source order and groups only live resolved pairs. It
retains raw definition/block/source provenance, final direct link statuses,
placed status, physical raw/effective blockers, RNAM/XCLC and position-floor
comparisons, and independent group/state flags
(`offline/src/LargeReferenceAudit.cpp:245-560,590-1144`; API rows at
`offline/include/ogc/LargeReferenceAudit.h:171-295`). Synthetic coverage is
`offline/tests/LargeReferenceAuditTests.cpp:103-551`; parser/help/version
coverage is `offline/tests/LoadOrderScanCliTests.cpp:1-115`; bounded,
transactional numeric JSONL serialization is
`offline/include/ogc/LargeReferenceAuditJson.h:1-48` and
`offline/src/LargeReferenceAuditJson.cpp:1-172`.

**Confirmed correction coverage:** worldspace-not-live and reference-not-live
are independent facts even when both are present; serialized RNAM worldspace
must agree separately with direct and physical worldspace identities before a
unique authoring label; retained output capacities are preflighted before
reservation; simultaneous scratch-vector capacities are included in the
caller work-byte cap; and JSON serialization returns no partial document when
its 512 MiB logical-byte cap is narrowed. Allocation/length catch paths in the
serializer, audit builder, CLI parser, and bounded `ReadFile` return empty
owned errors without assigning new strings; callers use fixed fallback
messages. `ReadFile` catches bounded resize/read allocation and length
failures and reports them as CLI errors.

**Confirmed public-source evidence:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:100-112,228` (BSD-3-Clause), distinguishes full,
reverse, and filtered map declarations and CELL-attach filtering comments.
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbLOD.pas:2386-2422,2432-2442,2730-2732` (MPL-2.0), shows a
tool-local master/override walk and moved/duplicate checks. Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84`
(GPL-3.0), records RNAM layout. These facts do not establish native merge
precedence, reverse-map ordering, moved-override choice, attach timing, or
runtime collision membership.

**Conclusion:** The bounded serialized-to-final authoring comparison is
**Confirmed** by synthetic tests. Native merge winner selection,
parent-worldspace inheritance, enable-state evaluation, neighborhood behavior,
collision-body creation, and scene/query readiness remain **Unknown** and are
not wired. See ADR-0022 and `docs/research/large-reference-audit.md`.
## 2026-08-20 - Project-normalized NIF owner-space diagnostic

**Confirmed:** `NifCollisionAssetCatalog` retains a bounded exact AV
root-to-owner path (block, parent, serialized transform) reconstructed from
validated scene-graph parent indices. `AttachNifCollisionOwnerSpace` applies
the explicitly project-normalized row-major parent*local convention with
binary64 intermediates and final finite binary32 conversion, preserves ordered
keys/AABBs, and rejects non-finite, range-overflow, and post-conversion
degenerate output. The owner-attachment index evaluates each catalog asset
once over the existing local inventory and retains actual vector/string/digest
capacities. Synthetic evidence is at
`offline/src/NifCollisionAssetCatalog.cpp:157-762`,
`offline/src/NifCollisionOwnerAttachment.cpp:1-746`,
`offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

**Confirmed serialized evidence:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` documents serialized transform
order/local-to-parent semantics at `include/Objects.hpp:33-50` and
`src/Objects.cpp:43-67`, row-major matrix operations at
`include/Object3d.hpp:488-563`, point application at `:1093-1098`, and
composition application order at `:1121-1124` and
`src/Object3d.cpp:323-328`.

**Inference:** parent*local graph aggregation follows those serialized local
semantics. The binary64 policy is project-normalized and not a claim that
Nifly/CommonLib float arithmetic or runtime collision application is
numerically equivalent.

**Unknown:** native owner/root collision transform use, rigid-body/MOPP/Havok
behavior, body association, world/CELL/scene membership, and query readiness.
The private manifest is opt-in; public schema-2 output and compiler/CGID
behavior remain unchanged.

## 2026-08-20 - Normalized REFR collision placement diagnostic

**Confirmed project evidence:** `PlaceNifCollisionReference` consumes the
existing `PhysicalReferenceRow` raw DATA/XSCL bits and normalized owner-space
attachment, applies the explicitly project-owned active right-handed
`Rz * Ry * Rx` convention with binary64 intermediates, validates final finite
binary32 coordinates, recomputes exact AABBs, preserves triangle keys/order,
and emits a canonical digest. `BuildNifCollisionReferencePlacementIndex`
joins CELL/reference/base/asset identity, checks an opt-in exact raw DATA/XSCL
provenance snapshot aligned to each reference, preserves raw/effective
physical and NIF semantic blockers, and
retains summaries only. Evidence is at
`offline/src/NifCollisionReferencePlacement.cpp` and
`offline/tests/NifCollisionReferencePlacementTests.cpp`.

**Confirmed serialized evidence:** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/PlacedObject.xml:3-80` and
`Common Subrecords/Placement.xml:3-7`, provides the serialized DATA/XSCL
layout; xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbInterface.pas:8104-8112,8145-8152`,
`Core/wbDefinitionsCommon.pas:6501-6515` and
`Core/wbDefinitionsTES5.pas:4193-4225` (rotation/CELL schema), plus
`Core/wbInterface.pas:300,5339-5348` (4096-unit/floor position-to-grid
mapping), provides the pinned angle-display and authoring-cell facts.
The existing Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce` remains
limited to NIF owner-space algebra.

**Inference:** radians are retained as serialized/project inputs, and
`Rz * Ry * Rx` is a deterministic project convention. **Unknown:** native
Euler order/handedness, REFR-to-body and world/CELL attachment, RNAM merge,
enable/parent semantics, rigid/MOPP/CMSD transforms, body identity,
filters/materials, scene/query readiness, and native numeric equivalence.
See ADR-0024 and `docs/research/nif-collision-reference-placement.md`.
