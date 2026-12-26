# Research log

## 2026-12-26 - Tale of Two Wastelands: memory, stutter and frame time

- **Confirmed:** Direct3D's copies of the distant meshes filled the game's 4 GB of addresses; `CreateVertexBuffer` failed and the game crashed at 0x00E8C00D.
- **Confirmed:** the quarter-second stops when flying fast are the game waiting for the player's cell (0x00943964), also without our files.
- **Confirmed:** at 4K far grass costs up to 3.1 ms a frame. [All of it](experiments/E-ttw.md).

## 2026-12-25 - New Vegas frees a distant block's loading task while it drops it

**Confirmed:** 0x0044AC40 waits for the thread that loads a distant block without holding the task; the thread's last release frees it, and
the game goes on with it (0x0044AD6B, 0x0044DD9D). 11 of 11 runs of `dash.py` crashed, 0 of 3 with the task held.
[Experiment](experiments/E-fnv-block-crash.md).

## 2026-12-25 - New Vegas: textures without a name, and freed ones in a list

- **Confirmed:** New Vegas takes the name of a texture in an archive from the path before its data. Without it, it loads the texture again for
  each model. [Measured](experiments/E-fnv-lod-archives.md#textures-need-their-path).
- **Confirmed:** the game leaves freed textures in a list and then crashes (0x00A61A74), also without our files.
  [Found](experiments/E-fnv-texture-list-crash.md).

## 2026-12-25 - What building the distant view spends its time on

`gprofng` on a Mojave build (16 threads, Ryzen 9800X3D). **Confirmed:** 14.3 threads busy on average, so more threads do not help.

| Seconds of processor time | before | after |
|---|---:|---:|
| all | 1,338 | 705 |
| painting the land (`LandColors`) | 456 | 47 |
| compressing textures (`encode_bc1` and what it calls) | 328 | 344 |
| nearest surface of the real model (`Near`) | 284 | in the next |
| painting our models (`BakeModel`) | 141 | 181 |
| simplifying the land | 41 | 40 |

- The time on the clock went from 98.8 to 55.3 s. Mojave: the same bytes on Linux and Windows. Oblivion's Tamriel: the same bytes as before.
- Painting added up all eight texture layers at four corners for each pixel, also those that are not there. Now once for each land point.
- The search for the nearest surface starts at what the pixel before was nearest to. Its limit needs a margin: without one, rounding lost the
  right triangle in 0.3 % of the blocks.
- **Confirmed:** the inner loop of the compressor (`bc1_find_sels4_fasterr`) by hand with SSE2 gives nothing (34.2 and 34.2 s, land only, two
  runs each): the compiler does it already. Left as it was.
- Left: compressing is half of the time. Less effort would be faster but changes the pictures (10 of 18 now).

## 2026-12-25: what New Vegas grass costs with multisampling, and a white patch in the free camera

Black Mountain towards the Strip, 3840x2160, no frame cap, grass to 12 cells, medians, one run each.

- **Confirmed:** density 4 costs 2.62 ms a frame with 8x multisampling, 0.45 ms with none, and 0.35 ms at 1280x720 with none. So here the time
  goes to the graphics card's multisampling, not to the processor or the number of draws.
- **Confirmed**, 8x: density 2 costs 0.93 ms, density 1 0.5 to 0.7 ms (other runs), density 4 with `ThinWithDistance=1` 0.55 ms.
- **Confirmed:** in a play session with a 120 Hz frame cap, frames went from 8.3 to 16.7 ms at such a view, and back when grass was turned off.
- **Confirmed:** with the free camera (`tfc`) far from the player, the loaded cells around the player are drawn in the fog's colour. The game does
  this with neither our plugin nor our distant view. With the player at the camera the ground is complete.
- Followed up the same day: [far grass without multisampling](experiments/E-fnv-instancing.md#multisampling).

## 2026-12-25 - New Vegas: the noise over distant land, and its archives

The running program 1.4.0.525 and `shaderpackage019.sdp`: [land](experiments/E-fnv-land-lod.md#as-bright-as-the-ground-near-the-player),
[archives](experiments/E-fnv-lod-archives.md).

- **Confirmed:** distant land is multiplied by 0.55 + 0.8 times a noise texture that mods replace.
- **Confirmed:** `OpenArchive` (0x00AF4BE0) also opens archives without a plugin; the first archive in the list wins, and loose files win
  over it in a game with mods.

## 2026-12-24 - Oblivion frees loading tasks twice

Oblivion 1.2.0.416, the running game's reference counts recorded, tes4decomp-public `56de3ba`:
[E-oblivion-travel-crash](experiments/E-oblivion-travel-crash.md).

- **Confirmed:** `LockFreeMap::RemoveAt` (0x00433380, 0x004BD780; `IOManager.cpp:503`, `DistantLODLoader.cpp:1243`) releases a task after
  marking its node as removed. A thread in `Find` that meets the mark takes the node out and releases the task too. `Remove`
  (0x004334B0) does not have this first release.
- **Unknown:** whether New Vegas still has it. Its maps were rewritten, and no such crash was seen.

## 2026-12-24 - New Vegas' grass drawing

fnv_decomp `3cbfabe` and the running program 1.4.0.525: [E-fnv-instancing](experiments/E-fnv-instancing.md).

- **Confirmed:** plants are made as in Oblivion; where they are copied to the shader; the second bound of its objects.

## 2026-12-23 - NGIO's worldspace lists

NGIO-NG `0173e22`; the lines are the same in `cae68b6`.

- **Confirmed** (source): `Only-pregenerate-world-spaces` and `Skip-pregenerate-world-spaces` (`src/Config.cpp:88-89`) are split at
  semicolons (`include/GrassControl/Util.h:94-111`), without case and with their spaces kept. If "only" has a name, "skip" is ignored
  (`src/GidFileCache.cpp:371-401`). The defaults are in `include/GrassControl/Config.h:44-45`.
- **Confirmed** (five base-game masters): without object checks, a filtered build has the same bytes as those files of a full build, also
  for city worlds whose land is Tamriel's while Tamriel is off.
- **Confirmed** (same): with object checks, 27 of 197 files differ when only Riften and Dragonsreach are built. NGIO keeps the radius
  of its first check for the whole run, and the first worldspace is another one then: 4.5 in place of 7.95.
- **Inference:** NGIO's own files differ in the same way. No game run with such lists was compared.

## 2026-12-23 - New Vegas' distant trees

xLODGen's files, xEdit `53bfa88`, the game's code, and an atlas painted magenta in game:
[E-fnv-tree-lod](experiments/E-fnv-tree-lod.md).

- **Confirmed:** the format of `TreeTypes.lst` and `.dtl`.
- **Confirmed** in game: a distant picture is hidden under the real tree only if the base object has flag 0x40.
- **Confirmed** in game: the first byte of a tree's FormID is 1 when the plugin that last changed the reference has
  masters. **Refuted:** that the plugin which has it first decides.

## 2026-12-26 - Distant models that lack parts

- **Confirmed:** 43 of the 744 models mods made for afar in a Tale of Two Wastelands list lack 15 % or more of what one sees of the real one.
- **Confirmed** (LOD Fixes `ac3c3b6`, `main.cpp:52-53`): distant objects show pixels with an alpha above 128.

[How it was measured](experiments/E-fnv-object-lod.md#models-that-lack-parts).

## 2026-12-23 - New Vegas' distant objects

The game's and xLODGen's block files, xEdit `53bfa88`, LOD Fixes `ac3c3b6` and 1,296 `_lod.nif` models:
[E-fnv-object-lod](experiments/E-fnv-object-lod.md).

- **Confirmed:** the format of the files, and that segment = y + 4x of the cell in its tile.
- **Confirmed** with the plugins' bounds: the game ignores the place and turn of a model's outermost node.
- **Confirmed** by matching objects: where Camp McCarran's inside, the Fort and Boulder City lie in the Mojave. **Refuted:** that the
  map offset (ONAM) says it, and that the Strip has the layout of its stand-ins.
- **Confirmed** (code of 1.4.0.525, LOD Fixes `ac3c3b6`, in game): a 17th segment is never shown or hidden after loading, which sets each
  to hidden at `0x00A874BF`. **Confirmed** by its gates: Freeside is 0.6 times its size in the Mojave. **Inference** from the casinos: the
  Strip is about 0.51 times as wide and 1.06 times as long.
- **Confirmed** in game: ours load and stand where the game's do.
- **Confirmed** by 119 shapes of real models: the first direction in a NIF ("tangent") is the way v grows, the second ("bitangent") the
  way u grows. **Confirmed** in game with domes painted on all walls: distant objects use normal maps, with these directions.
- **Confirmed**: test flights without `iPresentInterval=0` all took 7.7 ms a frame, for something capped them. With it differences of 0.2 ms show. Earlier flights with the same result do not prove that a change costs nothing.
- **Confirmed** by its model and in game: the letters of HELIOS One are a glow map with the emissive colour 0.41, 0.90, 0.92 over a brown texture.
- **Confirmed** in game, with the game's own land files and with ours: moving away from the lake at Spring Mountain Ranch, its distant water
  is gone when its land changes to the next level (between 15,000 and 19,000 units). After a teleport to the same place it is there. **Unknown:** why.
- **Confirmed** (LOD Fixes `ac3c3b6`): the alpha of a distant normal map counts only with `bUseSpecular = 1`.
- **Confirmed:** `architecture\strip\imposter` holds stand-ins that lie over the real walls and bridges. They must
  not get a distant model.
- **Confirmed:** the flag for vertex colours (0x20 of the second shader flags) is off in all 2,586 shapes looked at,
  also in the 1,803 that have colours: it does not say whether to use them.

## 2026-12-23 - New Vegas' distant land

xEdit, LODGen, `fnv_decomp` 3cbfabe, the game's files and Viva New Vegas' ready-made xLODGen terrain, read and measured:
[E-fnv-land-lod](experiments/E-fnv-land-lod.md).

- **Confirmed:** the file format, the mirrored textures, and how far each set is from the land.
- **Confirmed:** xEdit's source has no land generator, and for Oblivion only lists objects with a `_far.nif`.
- **Confirmed** in game: ours shows without holes in nine views and 19 stops of a
  flight across the Mojave, for 0.2 ms a frame at 4K.
- For unattended runs: the DLCs' start messages stop the game until someone clicks OK. `tm` hides them, not their effect.
  `fw` after loading with `timescale 0` left sky and sun black; before `cow` it works.

## 2026-12-23 - Fallout 4's collision, complete

A survey of `Fallout4 - Meshes.ba2` (1.11.240) with a Python reader, then our C++ against it:
30,998 models, none refused; of 7,750 read by both, piece counts and extents are the same.

- **Confirmed:** the NIF node places a body. Against the visible mesh, 96.5% of the bodies that differ from their
  node fit within 10 units placed by the node, 43% by the body's own position.
- **Confirmed:** the unread variant in merged objects holds spheres, capsules and hulls among the
  triangles. Their points lie in the box of the section: closer to the visible mesh than in the box
  of the whole mesh for 6,759 of 7,370.
- **Confirmed** by disassembly: plants are staged and grouped as in Skyrim; a patch that would reach
  0x40000 bytes is dropped whole (`0x17D6BC0`). The game takes the first child of a grass model
  without looking at its type (`0x33DB55`).
- Triangles, vertices and group size of the 21 grass models in the recordings are the ones we read.

## 2026-12-23 - Fallout 4 recorded and replayed

`GrassOracleFO4.dll` in a copy of a 29-mod profile, `Fallout4.exe` 1.11.240 (sha256 `fdcef37a...`),
three places in the Commonwealth, two starts. Recorded per call of `0x33C900`: the input, each draw at
`0x33CC0A`, the output.

- Runs 1 and 2: 41,413 calls each, 161,850 and 161,484 plants. `fo4_replay` with `Fallout4.esm`
  and `ppf.esm`: all calls exact in both; the random and slope tables too.
- With the whole load order (34 plugins) and `iMaxGrassTypesPerTexure` 4 from the profile's ini, the
  input of all calls in all 75 cells is exact too. Six layers and the cell's plain water level, as in
  Skyrim, are **refuted**.
- **Refuted:** that the layout repeats between starts, which was expected from Skyrim.
- Pictures of the window from outside kept showing an old frame, so the recorder saves the
  game's own back buffer (`shot`).

## 2026-12-23 - What Oblivion does at a cell border

**Confirmed** in `tes4decomp-public` 56de3ba and timed in game: all of the change happens in one
frame, in `TES::UpdateCurrentGridCell` (`TES.cpp:3433`), and for each of the ~55 distant cells
that come into view the main thread asks the disk whether a list exists
(`DistantLODLoader.cpp:983`). [E-oblivion-cell-border](experiments/E-oblivion-cell-border.md).

## 2026-12-22 - Oblivion's distant trees end before its distant objects

**Confirmed** in `tes4decomp-public` 56de3ba (`GridDistant.cpp:25-29, 302, 380-395`), in the code of
`Oblivion.exe` (0x00483DA9) and in game: trees reach 15 cells, other objects 25, and the game reads
both settings again for each worldspace.
[E-oblivion-object-lod](experiments/E-oblivion-object-lod.md#trees).

## 2026-12-22 - Oblivion's lists of distant objects

**Confirmed** in `tes4decomp-public` 56de3ba (`TESObjectCELL.cpp:6390`, `TESModel.cpp:437`,
`TESObject.cpp:445`) and in game: a list may name any base object, and the game draws that
object's `<model>_far.NIF`. So distant meshes can hang on objects of `Oblivion.esm` that
are never seen from afar, without a plugin. The base game's own lists follow from the "visible
when distant" flag and the size of a tree's picture.
[E-oblivion-object-lod](experiments/E-oblivion-object-lod.md).

## 2026-12-22 - How Oblivion colours its distant land

**Confirmed** in the shaders `SLS2001.pso` and `SLS2068.pso` (`shaderpackage019.sdp`): the
colour is texture x light x (0.5 + 0.5 x `terrainnoise.dds`, 20 times along a quad). The
loaded land fades into the same texture over its last 2048 units, with the same light and
noise. [E-oblivion-land-lod](experiments/E-oblivion-land-lod.md).

## 2026-12-22 - Oblivion sinks its distant land inside the loaded cells

**Confirmed** in the game's vertex shader `SLS2001.vso` (`shaderpackage019.sdp`): a point
of the distant land strictly inside the loaded area (`HighDetailRange`) is lowered by
2048 units; one on its border is not. The land is not cut away, as was the
hypothesis. So no triangle may cross a cell border. tes4ll's manual says the same.
[E-oblivion-land-lod](experiments/E-oblivion-land-lod.md).

## 2026-12-22 - Oblivion's distant land: placement, shift and size

**Confirmed** (code of `Oblivion.exe`, 0x004ED4F8): the game moves a land mesh to its
quad's corner only if it is loaded when `BuildMesh` returns. **Inference:** loading is in
the background, so the mesh's own translation counts, which is why the base game's
and the patch's different coordinates both work.

**Corrected:** `fLODLandVerticalBias` is a shift of the distant land in units, not a z
bias. **Confirmed** in game: meshes made from the real land uncover the distant grass.
[E-oblivion-land-lod](experiments/E-oblivion-land-lod.md).

## 2026-12-22 - Both games can skip their own grass cells

**Confirmed** (code of both executables; decompilations `tes4decomp-public` 56de3ba,
`TESTerrainLODManager.cpp:626`, and `fnv_decomp` 091be58, `testerrainlodmanager.cpp:505`):
`UpdateGrassForCell` returns at once when a byte is not 0, at 0x00B360A4 in Oblivion
and 0x011CA534 in New Vegas. Otherwise it removes near grass outside the camera's view.
With the byte set, Oblivion's grass stays; New Vegas is untested: [experiment](experiments/E-oblivion-grass-cache.md).

## 2026-12-22 - Oblivion takes grass from a plugin

**Confirmed** in the running game: the grass functions are at the addresses of the
decompilation, a plugin can supply all grass, and grass shows 12 cells away. New
grass must get its properties before it is drawn, or the game crashes; New Vegas
does not need that.
[E-oblivion-grass-cache](experiments/E-oblivion-grass-cache.md).

## 2026-12-22 - Oblivion's grass rules and models

**Confirmed** in the code of `Oblivion.exe` 1.2.0.416: how it places grass, and
that it differs from New Vegas in eight points. **Refuted:** that grass stands 256
units off its square, as the decompilation has it. The installed program matches
the decompilation's address column `PC1.2.1`, not `PC1.2`.

**Confirmed:** our reader reaches the exact end of 9,595 of the 9,612 models in
the base game's archives (DLC included), which have no block sizes. Collision
lies within 5% of the visible mesh for 506 of 521 rock models. Details and gaps:
[oblivion-grass](research/oblivion-grass.md).

## 2026-12-22 - Fallout 4's collision can be read

**Confirmed:** a trial decoder reads the collision of 96.6% of the base game's
outdoor objects that have any, checked against the objects' bounds. Format, check
and gaps: [fo4-collision](research/fo4-collision.md).

## 2026-12-22 - Fallout 4 still has its grass file reader

**Confirmed** by reading the code of `Fallout4.exe` 1.11.240: the game can load a
grass file per cell, laid out like Skyrim's, and makes grass itself where a file
is missing. Its own writer leaves out the grass positions, so it cannot make
usable files. It also reads grass from a CELL field, `XCGD`, that no plugin seen
so far uses. **Unknown** until tested in game: whether loaded grass is drawn.
Addresses and the test: [E-fo4-grass-files](experiments/E-fo4-grass-files.md).

Fallout 4's collision blobs are Havok packfiles (file version 11, 8-byte
pointers, little-endian, 3 sections) with class names, in all 7,953 models
checked that have one.

## 2026-12-22 - What Fallout 3, Oblivion and Fallout 4 are made of

**Confirmed** by reading the base masters and their archives (Steam copies;
`Fallout3.esm`, `Oblivion.esm`, `Fallout4.esm` without DLC or mods). Placed
objects are the REFR records in worldspaces.

| | Fallout 3 | Oblivion | Fallout 4 |
|---|---|---|---|
| Placed objects | 341,008 | 706,146 | 717,138 |
| their model has collision | 65% | 77% | 75% |
| SpeedTree (`.spt`) | 12% | 20% | none |
| no collision | 22% | 3% | 23% |
| Archives | BSA v104 | BSA v103 | BA2 v1 and v8 |
| Model versions | 20.2.0.7 | 20.0.0.4 and .5, 10.2.0.0, 19 older | 20.2.0.7 |
| Collision | Havok blocks in the NIF | the same blocks | one `bhkPhysicsSystem` blob, Havok `hk_2014.1.0-r1` |

GRAS DATA is 32 bytes and LAND has the same VNML, VHGT, VCLR, BTXT, ATXT and
VTXT fields in all three.

- Fallout 3: the New Vegas compiler builds it as it is. 66,996 of the 73,750
  objects without collision are two rocks, `rockcanyon12` and `rockcanyon19`.
- Oblivion: every shape type is one `NgioModelExtract` knows, except
  `bhkConvexSweepShape` (2 objects). **Unknown:** whether the blocks are laid
  out alike in the older NIF versions. Record headers are 20 bytes, not 24.
- Fallout 4: the blobs hold `hknpCompressedMeshShape` (375,597 objects),
  `hknpConvexPolytopeShape` (129,964), `hknpDynamicCompoundShape` (22,583) and
  four rarer shapes, in the 6,000 most placed models.
- Fallout 4 precombined: 4,287 cells list 599,618 of the placed objects (84%) in
  XCRI. Those references are still in the plugin with their own model and place,
  so a compiler can use them and need not read the precombined meshes.
  **Unknown:** mods that change precombined meshes without the references.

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

---

Entries from 2026-08 to 2026-10: [archive/RESEARCH_LOG-2026-08-to-10.md](archive/RESEARCH_LOG-2026-08-to-10.md).
