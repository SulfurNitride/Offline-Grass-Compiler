# Change log

## Unreleased

- Fallout 4's grass plugin knows version 1.10.163, which came from another compiler and needed patterns of its own. Seen in game.
  The log names the addresses found. [Addresses](research/fo4-distant-grass.md#other-versions).
- New for Fallout 4, in work: `fo4_grass_compiler --lod` makes the distant objects, trees and land of a map from the game's own files. It needs
  no mod's models and no `.esp`. [How it compares](experiments/E-fo4-object-lod.md).
- Fallout 4's distant view: far trees are pictures of the real ones, also on hills where the game shows none; near ones keep more twigs, so
  that Far Harbor's conifers are no longer bare. Kelp is left out. Maps without a distant view are skipped, and textures with `#` in their name
  are found. [Measured](experiments/E-fo4-object-lod.md#measured).
- Cars, signs, pavement and other man-made things of 450 units or more no longer vanish some 8 cells away: each has a model of some 40
  triangles there. Near conifers have real branches again; pictures of them looked like dark cut-outs up close.
- Fallout 4's distant trees are closer to the real ones: thin twigs keep their width in smaller textures, near trees as much surface of twigs
  as the real ones and thicker trunks, and pictures of trees are no longer drawn twice, dark on one side. No slower.
- Fallout 4's distant objects have the colours of the real ones. The game's own textures for afar often differ from them, such as a grey building that
  is striped red: where they do, the texture is painted anew from the real object. Paints of several colours in one model are read right.
- They no longer stay blurred: all textures of distant objects are in one atlas with the name the game knows. Others it may leave at an eighth of
  their size. [Why](experiments/E-fo4-object-lod.md#one-atlas).
- Making Fallout 4's distant view needs half the memory: 5.3 GB for the Commonwealth, 10.3 before. The output is the same.
  [Where it went](experiments/E-fo4-object-lod.md#memory).
- Lamps such as Diamond City's stadium lights glow in Fallout 4's distance, in the shade too. What mirrors has its colour: the State House's
  dome is gold. The rims of round towers are no longer black.
- Objects no longer miss in Fallout 4's distance because a plugin gives them a material that does not exist, as the game's own do for 3,529 of them, such
  as roofs in Nuka-World. Ruins, bottles and other things with holes are no longer closed from afar. Fences with recoloured paint have holes of the right size.
- Fallout 4's distant bushes are pictures and trees have a third fewer triangles: 0.1 ms less a frame, and they look the same.
- Fallout 4's distant houses and walls are as sharp as the real ones from there; many were blurred. Courtyards keep their paving, castles their
  chimneys, and hedges are no dark crosses from above. Its Medium quality needs more video memory for this, and some 0.1 ms a frame.
- Fallout 4's distant woods are as dense as the real ones: vines hang on the trees, which keep more branches. Smaller objects have their
  holes, such as the bottles of Nuka-World. Some 0.1 ms more a frame.
- Fallout 4's distant view has under 10 million triangles near by on the Commonwealth, not 35: simpler models farther out, trunks of three
  sides, thin poles as sticks, fewer small rocks. Frames are 0.1 to 0.5 ms shorter. Each model is compared with the real one, so that walls and fences do not get lost. [Measured](experiments/E-fo4-object-lod.md#fewer-triangles).
- Fixed in Fallout 4's distance, seen with a large mod list: pale pink windows and blotchy panels where mods save textures in other ways, and
  posters and murals that were missing.
- Fallout 4's plugin for tests makes pictures and measures in version 1.10.163 too, and can press a key to close a message.
- Ponds and creeks have water in Fallout 4's distance. The game and the ready-made packs show most of them dry.
- Fallout 4's distant land and objects are in the order a graphics card draws fastest: 0.1 ms less a frame, the same picture.
- Its Low quality shows trees as pictures at all distances, in place of the game's own clumps, with a fifth fewer triangles.
- New: a Mod Organizer window for it, `scripts/package-mo2-plugin.sh fallout4`, and `scripts/mo2_inputs.py` reads Fallout 4 profiles. The
  Windows program writes the same bytes. The window shares more code with those of New Vegas and Oblivion, which work as before.
- The parts of New Vegas' distant objects that Fallout 4 also uses moved to `LodParts`; New Vegas' output is the same. Textures of
  Fallout 4 (BC4, BC5, BC7, and archives of textures) are read, with [bcdec](../third_party/bcdec).
- Fixed for New Vegas: the distant view of a crowded land, such as Fallout 3's in Tale of Two Wastelands, filled the game's memory and
  crashed it. Far objects are coarser, and each map has a limit. [Measured](experiments/E-ttw.md#too-many-points).
- Far grass in New Vegas is thinned without steps and is now so by default: fewer plants the farther away, and wider ones. At 4K 0.1 to 2.4 ms a
  frame less in Tale of Two Wastelands, next to nothing in the Mojave. Off with "Fewer plants far away" or `ThinWithDistance=0`; Oblivion's
  default stays off. [Measured](experiments/E-fnv-instancing.md#thinning-without-steps).
- Fixed: Mod Organizer was not told of that setting of the New Vegas window.
- The Mod Organizer tool also shows for its game "TTW". Tested with a real mod list, not in Mod Organizer itself yet.
- New Vegas' distant view shows what was missing: where a mod's model for afar lacks 15 % or more of what one sees of the real one, we make one
  from the real one. In the `Wasteland` of Tale of Two Wastelands that is 41 models, such as the Citadel's roofs, a train station's hall and a
  wing of Tenpenny Tower. [How](experiments/E-fnv-object-lod.md#models-that-lack-parts).
- Fixed for New Vegas: masts, fences and other thin things with holes in their texture faded away with distance.
- Fixed for New Vegas: archives of the older version 103, which the game reads, were skipped as damaged.
- New: `scripts/new-vegas-profile.py` names what New Vegas' main thread did in long frames. The recorder of both games shares the sampler,
  which follows the stack's frames in New Vegas. [What Tale of Two Wastelands spends its time on](experiments/E-ttw.md#stutter-and-frame-time).
- `scripts/run-in-game.py` puts large files of the game's folder back too, when the manager was stopped before it could.

## 2026-12-25 - New Vegas 1.1.0

- Releases all entries for New Vegas since 1.0.0: the distant view, distant grass drawn with instancing, and two repaired crashes. The Vortex zip was added the same day; its distant view is not tested in Vortex.
- Fixed before the release: the game crashed when the camera moved fast over our distant view. It used a loading task that a thread
  had just freed; the plugin holds it. [Cause](experiments/E-fnv-block-crash.md).

## 2026-12-25 - New Vegas: brighter match and smaller files. Oblivion: better distant objects

- The game brightens or darkens distant land by a noise texture that mods replace. We now read it and make up for it.
  [Measured](experiments/E-fnv-land-lod.md#as-bright-as-the-ground-near-the-player).
- Oblivion: distant rocks and buildings keep their shape and smooth shading, made with meshoptimizer as in New Vegas, at the same
  size. Not in a release yet. [Compared](experiments/E-oblivion-object-lod.md#with-meshoptimizer).
- New Vegas: the distant view is one switch and a quality (Low, Medium, High) in the Mod Organizer window and in Vortex, off by default. Low has
  smaller land textures (`--lod-textures` 512). The command line can still choose the parts.
- Building the distant view of the Mojave takes 55 s in place of 99, with the same bytes; Oblivion's shares some of it. Painting the land
  and finding the nearest surface did the same work many times. [Profile](RESEARCH_LOG.md).
- New Vegas: grass more than two cells away is drawn without MSAA (`SmoothCells`): up to 1.2 ms a frame less at 4K with 8x.
  [Measured](experiments/E-fnv-instancing.md#multisampling).
- `scripts/run-in-game.py` runs Tale of Two Wastelands. Our grass and distant view load in it; not offered yet. [So far](experiments/E-ttw.md).
- New: `--lod-archive PATH` packs the distant view into two archives, which the game plugin opens from `Data\Grass`. No `.esp`.
  The Mojave takes 1.1 GB in place of 2.7. The Mod Organizer window and the Vortex extension use it; a build removes the loose
  files of an earlier one. [Results](experiments/E-fnv-lod-archives.md).
- Fixed before any release: our archives did not have each texture's path before it, as the game's own do. The game then loaded the same
  45 MB texture about 66 times at a jump and stood still for up to 19 s. [Measured](experiments/E-fnv-lod-archives.md#textures-need-their-path).
- New Vegas: the game plugin repairs a crash of the game itself while it loads many textures, as after a fast travel.
  [Found](experiments/E-fnv-texture-list-crash.md).

## 2026-12-24 - Skyrim 1.2.5 and Oblivion 1.0.3

- Release the Vortex extension and `--game` below. The grass itself is as in 1.2.4 and 1.0.2.

## 2026-12-24 - Vortex, and an easier command line

- New: a [Vortex extension](../vortex-extension/README.md) for each game, asked for by users. It builds from the Mods page and installs the result
  as a mod. In Vortex 2.12.0 on Linux its grass was byte for byte that of the command line; not tested on Windows.
- New: `--game FOLDER` in all compilers reads an installed game: its active plugins in order, archives, loose files and INI files, on Windows
  and in Proton. With mods in the Data folder it gave the same files as the Mod Organizer arguments on one list for each game.
- New: [a guide to the command line](COMMAND_LINE.md), also in the downloads.
- Fixed: loose files and archives that are symbolic links were skipped or refused. They are read now, as Vortex can deploy mods this way.

## 2026-12-24 - Oblivion 1.0.2

- Releases all entries for Oblivion since 1.0.1: the crash while loading, the blinking grass and the garbled plants.

## 2026-12-24 - New Vegas: all distant grass, drawn with instancing

- `ThinWithDistance=0` and `Instancing=1` are the defaults, decided by the user after playing with them. At 4K the frame rate stays about the
  same, though the heaviest view goes from 116 to 102. [Results](experiments/E-fnv-instancing.md#with-the-default-settings).
- The window for New Vegas has the choice "Fewer plants far away (more FPS)" too. A build writes it into the ini, also into one from before.

## 2026-12-24 - Instanced grass no longer blinks while the player moves

- Every 30 frames or so of walking, all instanced grass was missing for one frame, in New Vegas and in Oblivion 1.0.1. Seen by the user in New
  Vegas. [Cause](experiments/E-fnv-instancing.md#blinking).

## 2026-12-24 - Oblivion: a crash while loading, fixed

- The game could free a loading task twice and crash, most often in travel between far places and with distant files installed. The fault is the
  game's own; the plugin now fixes it (`[Fixes] LoadingCrash=1` in `GrassCacheOB.ini`).
  [How it was found](experiments/E-oblivion-travel-crash.md).

## 2026-12-24 - New Vegas: grass drawn with instancing, off by default

- `[Performance] Instancing=1` in `GrassCacheFNV.ini` draws far grass from the graphics card's memory, with Oblivion's code, which moved to
  `core/`. All far grass then costs at 4K about what the thinned one costs now. [Results](experiments/E-fnv-instancing.md).
- Fixed in both games: models made of triangle strips were read as lists, so some of Oblivion's instanced plants were garbled in 1.0.1.
- Fixed in New Vegas: after starting the game, distant grass stayed hidden until the player moved.
- New in both: `[Performance] LogLongFrames` writes what long frames were busy with into the plugin's log.

## 2026-12-24 - New Vegas: one detail setting, and far trees with the colour of the real ones

- `--lod-detail` is for objects too: low is a fifth smaller and has flat trees, high has sharper walls and fuller trees. Medium is as before.
  [Compared](experiments/E-fnv-object-lod.md#detail). In the Mod Organizer window it is now "Detail".
- The crossed pictures of far trees are painted from the real trees, from two sides, in place of those of a LOD pack.
  [How](experiments/E-fnv-object-lod.md#far-trees).

## 2026-12-24 - Oblivion 1.0.1

- Instanced grass is on by default (`[Performance] Instancing=1`, before `[Experimental]`), decided by the user. With distant grass no longer
  thinned, the slowest view measured goes from 117 to 269 frames a second at 4K. [Results](experiments/E-oblivion-instancing.md).
- It can use a Direct3D 9Ex device, and gives the grass back to the game if a buffer cannot be made. Before, that grass would have been missing.
- Releases all entries for Oblivion since 1.0.0.

## 2026-12-24 - Oblivion: distant grass is as dense as near grass

- `ThinWithDistance` is off by default in Oblivion, decided by the user after playing without it: about 190 to 210 frames a second in the Gold
  Coast at 2560x1440, 12 cells, density 2, with distant land, objects and trees, on a fast computer (9800X3D, RX 9070 series). Slower ones: not
  tested. New Vegas still thins.
- The window for Oblivion has the choice "Fewer plants far away (more FPS)". A build writes it into the ini, also into one from before.

## 2026-12-24 - Oblivion's instanced grass with Oblivion Reloaded

- Plants' cards are now cut with Oblivion Reloaded Combined too: its textures can only be read through the graphics card. Gold Coast at 4K: 9 %
  shorter frames than the release. [Results](experiments/E-oblivion-instancing.md).
- Measured what limits the game with it: the graphics card, first of all shadows. [Results](experiments/E-oblivion-frame-time.md).

## 2026-12-24 - Oblivion: people's faces

- Found: the game sends every face to the graphics card again at each draw. Sending it only when it has
  changed gave 8 % shorter frames in a view with five people, 12 % with more. Documented, not in the plugin: it is not about grass. [Results](experiments/E-oblivion-faces.md).
- The test plugin's step `census` lists what the game draws, and `scripts/oblivion-census.py` sums it up.

## 2026-12-24 - Oblivion's instanced grass: fewer pixels

- Still a test, off by default. With `Instancing=1`, plants' cards are cut to the part of the texture that shows something (`FitCards`), plants two cells
  away and more have half of their cards (`SimpleFarPlants`), and the hill check works. Gold Coast at 4K: 14 to 21 % shorter frames than the
  release; elsewhere little; no clear gain with ORC. [Results](experiments/E-oblivion-instancing.md).
- If a mod's shader is not understood, the game draws the grass; before, far grass was missing.
- `scripts/benchmark-oblivion.py survey --places` measures only some places.

## 2026-12-24 - A benchmark for Oblivion

- `scripts/benchmark-oblivion.py` and `scripts/oblivion-profile.py` show what limits the frame rate in a view, and which functions of the game
  take the time. [Results](experiments/E-oblivion-frame-time.md).

## 2026-12-24 - Oblivion: a test of instanced grass

- `[Experimental] Instancing=1` keeps the plugin's plants on the graphics card, as Fallout 4 does. Off by default. It takes off about 60 % of
  what distant grass costs the processor, and gains nothing where the graphics card is the limit.
  [Results](experiments/E-oblivion-instancing.md).
- Corrected: [the comparison with Fallout 4](research/grass-drawing-cost.md) blamed the processor alone.

## 2026-12-24 - Oblivion: no more sorting of plants, and Heart of the Dead's archive

- The plugin no longer sorts plants by distance (`NearestFirst`): a player saw tufts flicker with it and not without. We could not
  reproduce it. New Vegas keeps the setting. [Evidence](experiments/E-oblivion-grass-flicker.md).
- Fixed: archives whose header declares more bytes of folder names than there are were skipped as a whole, with "BSA file data offset
  or size is out of bounds", so grass grew through that mod's objects. Found with Heart of the Dead 6.5; WAC's was not at hand.
- [Why Fallout 4 draws more grass for less](research/grass-drawing-cost.md), and what Oblivion could do.

## 2026-12-24 - Skyrim 1.2.4

- The release with the worldspace chooser below.

## 2026-12-23 - Skyrim: choose the worldspaces

- The Mod Organizer window follows NGIO's `Only-pregenerate-world-spaces` and `Skip-pregenerate-world-spaces`. **This changes the default
  output:** NGIO skips Apocrypha, the Boneyard and the Windhelm pit unless told otherwise, and so do we now (99 fewer files on the five base-game masters).
- *Choose…* scans the load order and shows a toggle for each worldspace with grass; the choice is saved.
- Compiler: `--only-worldspaces`, `--skip-worldspaces`, and `--list-worldspaces`, which lists what is there and writes nothing. Without them every
  worldspace is built, as before (output lock unchanged). A choice that leaves nothing is an error, not an empty cache.
- Fixed: the release build and GitHub's Linux build failed on a false warning of g++ 13 in the New Vegas code.
- City worlds are built from Tamriel's land also when Tamriel itself is off.
  [Evidence](RESEARCH_LOG.md#2026-12-23---ngios-worldspace-lists).

## 2026-12-23 - New Vegas: glowing signs, and a Strip that is not stretched

- Painted distant models have the glow of the real ones: the letters of HELIOS One were brown from afar, and are blue-white now.
  [How](experiments/E-fnv-object-lod.md#glow).
- Trees have a trunk and branches from afar, made from the real ones, in place of two crossed pictures. The far range keeps the pictures.
- Trees that are crossed pictures are shown in the far range from 300 units: the hills around Jacobstown were half bare.
- Windmills that turn and signs that shine from afar are on the [roadmap](ROADMAP.md#new-vegas-lod): the game's own way needs an `.esp`, which we do not make.
- What stands on the Strip keeps its shape from outside. It was half as wide as it should be; now only the streets are.

## 2026-12-23 - New Vegas: lakes stay, and no distant walls beside real ones

- Fixed: small lakes above the world's water, such as the one at Spring Mountain Ranch, disappeared when one moved away. The game loses them, with its
  own files too; ours now have water under them. [How](experiments/E-fnv-object-lod.md#water).
- Fixed: a pond whose corners are in the ground around it was left out.
- Fixed: a blurry wall stood beside the real one near Camp McCarran: the inside of the city has another variant of it.
- Freeside's houses no longer stand in or outside its walls.

## 2026-12-23 - New Vegas: bumps on distant objects

- Painted distant models keep the bumps and the shine of the real ones. Shine shows only with `bUseSpecular = 1` in `LOD Fixes.ini`.
  [How](experiments/E-fnv-object-lod.md#bumps).
- Fixed: models without directions of their own got them the wrong way around, so the sun lit their bumps from a wrong side.
- Distant textures are encoded with [rgbcx](https://github.com/richgel999/bc7enc_rdo) (now in `third_party/`): 38.1 dB, before 37.7.
  Smaller levels of a normal map no longer mix in its shine, and keep their strength.

## 2026-12-23 - New Vegas: the Strip, Freeside and Crimson Caravan from outside

- The insides of the Strip, Freeside and Crimson Caravan are seen from the Mojave, and those of all cities no longer go when one comes near. The Strip
  and Freeside are squeezed into their gaps. This needs the new `GrassCacheFNV.dll`. [How](experiments/E-fnv-object-lod.md#cities).
- Fixed: a gap in Camp McCarran's wall at the control tower, and patches on the runway beside the camp.

## 2026-12-23 - New Vegas: distant models closer to the real shape

- The models we make are simplified with [meshoptimizer](https://github.com/zeux/meshoptimizer) (MIT, now in `third_party/`) instead of our own
  grid: typically 0.3 units off instead of 5.5. Scaffolds no longer melt. [Measured](experiments/E-fnv-object-lod.md#fewer-triangles).

## 2026-12-23 - New Vegas: walls, ponds and the inside of Camp McCarran from afar

- Fixed: Camp McCarran's walls were gone from afar, and a casino in Primm was see-through. Painting cut holes where it found nothing
  real, and it read models with a turn that the game ignores. [Both rules](experiments/E-fnv-object-lod.md#painted-anew).
- New from afar: placed ponds, objects from 400 units (before: 1,000), and what is inside Camp McCarran, the Fort and Boulder City.
  Not yet the Strip and Freeside.

## 2026-12-23 - New Vegas: distant objects look like the real ones

- Each distant model gets a texture painted from the real one, with the user's own texture mods. Before, a house could have another
  roof from afar than from near, and rails looked orange. Models we make had only a colour for each point; now they have textures.
  [How, and limits](experiments/E-fnv-object-lod.md#painted-anew).

## 2026-12-23 - New Vegas: objects change from distant to real without flicker

- The plugin ends the game's 1.2 s of showing both versions: `ChangeAtOnce=1` in `GrassCacheFNV.ini`.
  [How](experiments/E-fnv-object-lod.md#the-change-to-the-real-object). It should do the same for xLODGen's files (not tried).
- `run-in-game.py` runs the game silently on a screen of its own that is not shown (`scripts/hidden-screen.sh`, a second
  KWin): it no longer takes the focus. `--visible` for the old way; `--play` is always visible.
- The highest quality of distant land costs 0.1 ms a frame, but [no difference was seen](experiments/E-fnv-land-lod.md#is-the-highest-quality-worth-it).

## 2026-12-23 - New Vegas: distant objects as bright as the real ones

- Rail tracks were nearly black from afar: their LOD textures are about a third darker than the real models. Each distant
  texture now gets the brightness of the objects that use it. [Rule and limits](experiments/E-fnv-object-lod.md#painted-anew).
- Found why objects flicker when a cell loads: the game draws both versions for 1.2 s.
  [Why](experiments/E-fnv-object-lod.md#the-change-to-the-real-object).

## 2026-12-23 - New Vegas: lighter distant land

- `--lod-detail high|medium|low`, also in the Mod Organizer window. The default is now medium: half the triangles of before
  (high), 219 MB of meshes for the Mojave instead of 371, and 0.1 ms a frame faster. Even low is
  [closer to the real land](experiments/E-fnv-land-lod.md#how-much-detail) than xLODGen's.
- All maps with everything: 3.9 GB, or 2.2 GB with textures of 512.
- Distant objects cost as much per frame as xLODGen's ([measured](experiments/E-fnv-object-lod.md#compared)).

## 2026-12-23 - New Vegas: the distant view in the Mod Organizer window

- The New Vegas window can also build distant land, objects and trees, and choose the size of the land's textures.
  Off by default, as in Oblivion's. It says when LOD Fixes is missing or the profile has distant trees switched off.
- All of it for every map: 4.2 GB and 105 s, or 2.5 GB and 38 s with textures of 512.
- The atlas of the trees went into a second folder, `Textures/Landscape`, beside the land's `landscape` on Linux. Now one.

## 2026-12-23 - New Vegas: distant trees

- `--lod` also makes New Vegas' distant trees and their atlas; `--lod-parts trees` only them. From the same mods
  all 19,028 trees are xLODGen's: same place, size and FormID. Trees without a pack's picture get the game's own.
- They need a plugin that marks trees "Has Tree LOD", and `bUseDistantTrees=1` with a `fTreeLoadDistance`; the
  compiler says when no plugin marks them. [Format, rules and limits](experiments/E-fnv-tree-lod.md).

## 2026-12-23 - New Vegas: distant objects as far as xLODGen's

- Objects from 1,000 units are also shown in the far range. Before, only the few that a plugin marks were: the city
  around the Strip and the rocks across the river were missing where xLODGen shows them.
- Up to three atlases at full size, solid and see-through apart, instead of one at half size. With many models from
  mods, most files now need LOD Fixes. The game's own models still fit in one.
- Solid textures are written without transparency; those with holes keep them.
- [Compared with xLODGen](experiments/E-fnv-object-lod.md#compared) from the same mods, in eight views.

## 2026-12-23 - New Vegas: distant objects

- `--lod` also makes New Vegas' distant objects and one atlas of their textures from the load order; `--lod-parts land,objects`
  chooses. Objects are chosen by xLODGen's rules; those from 1,000 units that have no `_lod.nif` get a model of ours.
- Faces under the land or the water are left out. The Mojave: 22,302 objects, 4,704 with a model of ours, in 1.5 s.
- Some files hold more points than the game reads, and need the plugin LOD Fixes: 6 of 295 in the Mojave.
  The compiler says how many. [Format, rules and limits](experiments/E-fnv-object-lod.md).
- Oblivion's output is unchanged (Shivering Isles, land and objects).
- The new ground textures are seen in game: nothing wrong, 2 to 5 MB more memory.

## 2026-12-23 - New Vegas: distant ground with its real pattern

- The colours of distant land show the pattern of the ground's textures, not only their mean colour, at 1024 pixels
  a tile (was 512). `--lod-textures 512|1024|2048`. The Mojave's textures take 977 MB (was 297), its build 54 s (was 13).
- The [roadmap](ROADMAP.md#new-vegas-lod) lists what is left to match xLODGen and to do better. Not seen in game yet.

## 2026-12-23 - New Vegas: distant land

- `fnv_grass_compiler --lod FOLDER` makes the distant land: meshes, colours and normals.
  [Measured](experiments/E-fnv-land-lod.md) closer to the ground than the game's and xLODGen's;
  in game 0.2 ms a frame slower at 4K on a flight across the Mojave, with no more jumps.
- Oblivion's output is unchanged (Shivering Isles compared byte for byte).
- `mo2_inputs.py` lists folders with textures for New Vegas too.

## 2026-12-23 - Fallout 4 is paused

- The [roadmap](ROADMAP.md) lists what is left.
- It also names the finished decompilation of 1.10.163, and what it is good for here.

## 2026-12-23 - Fallout 4: no grass under raised floors

- Grass goes under built items that are less than 128 units above it, not only where it touches them.
- The plugin's log tells where an item is and how many plants were hidden.
- `run-in-game.py --play` keeps the saves.
- Noted: grass clumps that the game places as objects [stay](research/fo4-settlements.md#not-covered).

## 2026-12-23 - Fallout 4: a first look at LOD

- [Which big objects have no distant model](research/fo4-lod.md).

## 2026-12-23 - Fallout 4: no grass in settlements

- The compiler writes the shapes of all items players can build, and the plugin hides the grass in
  those that are placed. [How](research/fo4-settlements.md).
- The recorder works beside the plugin, and `$LAST` in a step is the newest object in the cell.

## 2026-12-23 - Fallout 4: distant grass

- `GrassCacheFO4.dll`, an F4SE plugin: turns on the game's reader of grass files and shows them up to
  12 cells away (setting `Cells`). [How](research/fo4-distant-grass.md). Tested with 1.11.240 only.
- The recorder has the steps `count` and `speed`, for milliseconds a frame.

## 2026-12-23 - Fallout 4: a compiler, and no grass in objects

- `fo4_grass_compiler` writes the game's own grass files for all worldspaces, and leaves out what
  would stand in an object. A 34-plugin load order takes 5 seconds. Not released.
- New readers: BA2 archives, Fallout 4 NIFs, and the collision in them. Every model of
  `Fallout4 - Meshes.ba2` that has collision can be read, except skeletons.
- The recorder's `settle` also waits for grass from files; before, it stopped a run that had only those.

## 2026-12-23 - Fallout 4: the placement is exact, and the game loads our files

- `fallout4/`: the placement function, a recorder for the game (`scripts/build-fo4-plugins.sh`) and
  `fo4_replay`, which compares the two. No compiler to use yet.
- `run-in-game.py` runs Fallout 4.
- What the game passes to its placement function now comes from the plugins, also exact. For this
  the shared loader keeps the LAND record and reads twelve-byte owners (`XOWN`).

## 2026-12-23 - No more hitch at Oblivion's cell borders with distant objects or trees

- With them, the game stood still for 130 to 160 ms at every border, under Wine. The plugin now
  reads the list of distant files once at the start: 12 to 25 ms, close to a game without our files.
  [The experiment](experiments/E-oblivion-cell-border.md). Not released yet.

## 2026-12-23 - Oblivion 1.0.0, replaced

- Releases the entry below for Oblivion, still as 1.0.0. It was up as 1.0.1 for a while. New Vegas has it on `main` only.

## 2026-12-23 - Less grass through the edges of objects (Oblivion, New Vegas)

- A plant is checked at the largest size the game can give it, and with half its width, not a
  quarter. Seen by a player at a ruin's stone rim. **Build the grass again** to get it.

## 2026-12-23 - Oblivion's distant files can crash the game (open)

- Found while taking pictures: see [the experiment](experiments/E-oblivion-travel-crash.md). The
  release and the mod page warn about it.
- `run-in-game.py` clears its old log first; with one, it ended a new run at once.

## 2026-12-23 - Oblivion 1.0.0

- First release for Oblivion, *Then Pay With Your Sod*. A tag `oblivion-vVERSION` makes the draft
  release. The text of its Nexus page: [NEXUS.md](../oblivion/NEXUS.md).

## 2026-12-23 - Oblivion builds in half the time

- A full build of Oblivion takes 14 s, not 30 (16 threads); New Vegas 1.5 s, not 2.8. The files are
  the same. Measured on one list each.
  - A plant is checked against the one rock it may be in, with rays that stop at the first hit.
  - Records are sorted by worldspace once, not searched again for each.
  - Small worldspaces are built four at a time, then the big ones with all threads. This needs more
    memory: at most 3.7 GB for Oblivion, and 2.7 instead of 1.8 GB for New Vegas.
- All worldspaces but the big ones print their lines together, when they are done.
- On Linux the distant land went into `Meshes/Landscape` and some distant objects into
  `Meshes/landscape`, two folders. It is one now: **build the distant view again** there.

## 2026-12-23 - A Mod Organizer window for Oblivion

- *Tools > Offline Grass Compiler (Oblivion)* builds the grass and installs it as a mod. Distant
  land, objects and trees are optional, off by default and marked work in progress.
  `package-mo2-plugin.sh oblivion` makes the package; not released yet.
- `--lod FOLDER` and `--lod-parts land,objects,trees` replace `--land-lod`. The game keeps trees and
  other objects in the same lists: what is not chosen is copied from its own.
- `AsFarAsObjects` is off until distant trees are chosen in the window.
- `mo2_inputs.py`: for Oblivion, mods with only textures or distant lists are read as well.

## 2026-12-22 - Oblivion's forests go on into the distance

- `GrassCacheOB.dll` shows distant trees as far as distant rocks and buildings, 25 cells and
  not 15; the hills behind were bare. Setting: `AsFarAsObjects`. No new build is needed
  ([measured](experiments/E-oblivion-object-lod.md#trees)).
- `run-in-game.py --ini SECTION:KEY=VALUE` changes a setting of the game for one test.

## 2026-12-22 - Cities in Oblivion's distance

- The distant cities have their real houses, pavements, statues and trees; the Imperial
  City was empty. Plain houses in their place are left out
  ([how](experiments/E-oblivion-object-lod.md#cities)).
- The distant ground of a city no longer comes through its pavements.
- Shores flicker less, and the water no longer reflects what lies in it.
- `run-in-game.py --off MOD` leaves an installed mod out of a test.
- **Build again**, all worldspaces at once.

## 2026-12-22 - Rocks and buildings in Oblivion's distance

- `--land-lod` also makes the distant objects: every rock and building from 1,000 units
  across, such as Anvil's chapel and lighthouse. They are merged by cell to stay fast
  ([measured](experiments/E-oblivion-object-lod.md)). No plugin is needed.
- Distant trees stand where they grow, not on the game's rough distant land.
- **Build again**, all worldspaces at once.

## 2026-12-22 - No black dots on Oblivion's distant land

- `--land-lod` also makes `Textures/Effects/TerrainNoise.dds`. The game lays that noise
  over all distant land, and its own has hard black dots, seen from near. Ours is soft.

## 2026-12-22 - Oblivion's distant land has its real colours

- `--land-lod` also makes the textures of the distant land: colours from the ground
  textures, vertex colours and the grass that stands there, and normals from the land.
  [In game](experiments/E-oblivion-land-lod.md) roads go on into the distance and hills
  match the grass in front of them. **Build again.**
- The asset reader can read textures too; only Oblivion's compiler asks for them.

## 2026-12-22 - No holes at the edge of the loaded land in Oblivion

- `--land-lod`: a player saw through the world where the loaded cells end. The game
  sinks the distant land inside them, and triangles that crossed a cell border were
  pulled down with it. Now none does. **Build the meshes again.**
- Plain triangles instead of one strip: 65,535 in a full mesh, was about 42,000. In
  Tamriel 0.00% of the plants are more than 32 units under the distant land.
- [tes4ll and slowLODGen](experiments/E-oblivion-land-lod.md) are reviewed.

## 2026-12-22 - Oblivion's distant land, made from the real land

- `oblivion_grass_compiler --land-lod FOLDER` also makes the distant land meshes, from
  the load order's own land. In Tamriel 0.02% of the plants are more than 32 units
  under them, against 27% with the Unofficial Oblivion Patch and 36% with the base game.
  [Seen in game](experiments/E-oblivion-land-lod.md): the bare patches are gone.
- The Unofficial Oblivion Patch is now required for Oblivion.
- Grass files are the same bytes as before. The Windows build makes the same meshes
  (tried on the Shivering Isles).
- `run-in-game.py --data FOLDER` adds files to the game for one run.

## 2026-12-22 - Oblivion's distant land buries grass

- [E-oblivion-land-lod](experiments/E-oblivion-land-lod.md): what was measured, how
  the game loads its distant land, and the plan for making our own.

## 2026-12-22 - The plugins decide all grass where there is a cache

- Oblivion and New Vegas: the game no longer adds or removes grass in a worldspace
  that has a cache. It removed what was behind the camera at every turn, which a free
  camera shows. The plugin now keeps whole cells, near and far.
- Grass or cells the cache lacks are no longer made by the game there. The log names
  grass that is missing from the cache; build the cache again after adding grass mods.
- `Cells` can no longer go below the game's own reach.
- Seen in Oblivion: grass behind the camera stays. New Vegas is built, **not yet run**.
- Oblivion: density 2 is the recommended setting.
- `run-in-game.py --play` also starts in the first `cow`'s cell.

## 2026-12-22 - Oblivion's grass in game

- [oblivion/](../oblivion/README.md): `GrassCacheOB.dll`, an xOBSE plugin, shows
  the compiled grass, also far away.
  [Tested in the game](experiments/E-oblivion-grass-cache.md).
- The New Vegas plugins moved to `core/include/ogc/gamebryo` and both games use
  them; each `Engine.h` holds a game's addresses. New Vegas was run in game
  again after the move: all grass from the cache, distant grass shows.
- `scripts/run-in-game.py` (was `fallout-nv/oracle/scripts/run.py`) runs both games.
  It now also puts back the game's folder, its documents, and what is
  rewritten inside mods and `overwrite`, and takes pictures.
- `scripts/build-game-plugins.sh` (was in `fallout-nv/scripts`) builds all four.

## 2026-12-22 - Oblivion's compiler

- [oblivion/](../oblivion/README.md): `oblivion_grass_compiler` writes
  `Grass/*.obgrass` for the base game and modded lists. No game plugin loads them
  yet, and nothing has been seen in game.
- The New Vegas compiler moved to `core/` (`ogc/gamebryo`), and both games use it.
  `Game.h` lists the differences. New Vegas and Skyrim output is unchanged.
- `fallout-nv/scripts/mo2_inputs.py` is now `scripts/mo2_inputs.py`.
- [oblivion-grass](research/oblivion-grass.md): the engine's rules and the models.
- Roadmap: corrected what is measured and what is not.

## 2026-12-22 - Fallout 4's collision format

- [fo4-collision](research/fo4-collision.md): how it is stored, and what is left
  to read. The roadmap's Fallout 4 steps follow from it.
- Roadmap: where Oblivion's grass code can be read; save files are not used.
- Roadmap: settlement items are prepared by the compiler, so the game only looks
  them up.

## 2026-12-22 - Roadmap, and Fallout 4's grass files

- [Roadmap](ROADMAP.md): the next games in order, with the steps of each.
- [E-fo4-grass-files](experiments/E-fo4-grass-files.md): what the game's code
  does with grass files, and the test that is still to do.

## 2026-12-22 - Survey of the next games

- [Research log](RESEARCH_LOG.md): models, collision and precombined objects of
  Fallout 3, Oblivion and Fallout 4.

## 2026-12-21 - A folder for each game, and builds on GitHub

- `compiler/` is now `core/` (what games share) and `skyrim/`; `fnv/` is
  `fallout-nv/`, `research/oracle` is `skyrim/oracle`. The top `CMakeLists.txt`
  builds and tests everything in one folder. Output is unchanged. Older entries
  here and in the research log keep the old paths.
- One Mod Organizer package for each game; both can be unzipped into the same
  folder. The plugin offers the games whose compiler it has.
- GitHub builds and tests every push, on Linux and on Windows, where all tests
  pass. Its compilers make the same New Vegas grass as the local builds. The tags
  `skyrim-vVERSION` and `fnv-vVERSION` make a draft release of that game.

## 2026-12-21 - New Vegas joins the main branch

- The front page lists both games.

## 2026-12-21 - Shorter New Vegas page

- `fnv/NEXUS.md` is simpler, and says that this is a first release tested on
  Linux with the Viva New Vegas list.

## 2026-12-21 - Damaged data no longer stops a New Vegas build

- A record or archive that cannot be read is left out, named in the log with its
  plugin (`skipped [FILE] WHAT: WHY`), and the rest is built, as for Skyrim. The
  Mod Organizer window then names the files and asks for the log. Before, one
  damaged land, grass or texture record ended the build. The game makes the
  grass of a cell that was left out.
- A plugin that cannot be read at all still ends the build, with its name.
- Output for undamaged load orders is unchanged.

## 2026-12-21 - The New Vegas mod has a name

- *Ain't That a Blade in the Grass - Dense, Distant, and Out of Objects*: also the
  default output mod in Mod Organizer. Files keep their names. A draft of its
  Nexus page is in [fallout-nv/NEXUS.md](../fallout-nv/NEXUS.md). Its name there has no
  commas, which Nexus does not allow.

## 2026-12-21 - New Vegas grass reaches 12 cells by default

- `Cells` is 12 instead of 6, in the game plugin's ini and in Mod Organizer: about
  0.1 ms a frame more on a 4K walk
  ([E-fnv-distant-grass](experiments/E-fnv-distant-grass.md)). It is also as far
  as the plugin looks for hills that hide grass.
- The New Vegas button was pressed in a real Mod Organizer (Fluorine), not only
  in the test's stand-in: it built, installed and enabled the mod.

## 2026-12-21 - No New Vegas grass inside closed buildings

- Grass in the middle of a closed building touches nothing, so the object check
  kept it: never seen, but drawn. A plant with a roof above and walls of the same
  object in seven of eight directions is now left out: 15,779 of 6.46 million
  plants on the main map at density 6. Build caches again to get this
  ([E-fnv-grass-cache](experiments/E-fnv-grass-cache.md)).
- Distant grass measured up to 20 cells
  ([E-fnv-distant-grass](experiments/E-fnv-distant-grass.md)).

## 2026-12-21 - A Mod Organizer button for New Vegas

- The Mod Organizer plugin builds New Vegas grass when it manages New Vegas:
  density (4 recommended), distant grass and the object check, into a mod with
  `GrassCacheFNV.dll` and its ini. A rebuild keeps ini changes. What both games'
  windows need moved to `window.py`; the Skyrim window works as before.
- `mo2-plugin/tests/test_new_vegas.py` builds a real load order through the window
  and compares it with a direct compiler run.
- The release scripts build and package the New Vegas compiler for Linux and
  Windows. The Windows one, run in Wine, writes the same bytes.
- `run.py` refuses steps without `exit` and stops a game in which nothing happens:
  a broken step list left it standing until the time limit.

## 2026-12-21 - No extra pause at cell borders in New Vegas

- Distant cells that are complete stay when the player reaches them, so the game
  does not make them again: 10 to 11 ms for a grass update became 4 ms.
- The plugin waits for a grass model that is still loading; its plants were lost
  before ([E-fnv-grass-performance](experiments/E-fnv-grass-performance.md)).

## 2026-12-21 - New Vegas grass behind hills is not drawn

- The plugin hides grass that the land hides and draws near plants first: 10.7 to
  9.6 ms at 4K and density 6
  ([E-fnv-grass-performance](experiments/E-fnv-grass-performance.md)). Both can be
  turned off in `GrassCacheFNV.ini`.
- The cache file (version 3) holds the lowest land; build caches again.
- `run.py --set KEY=VALUE` changes a setting of the plugin for a run.

## 2026-12-21 - What New Vegas grass costs

- Measured near and distant grass at 4K and how much of it land hides
  ([E-fnv-grass-performance](experiments/E-fnv-grass-performance.md)): the dense
  near grass costs most, not the distant grass.

## 2026-12-21 - All maps of New Vegas in one run

- `fnv_grass_compiler` builds every worldspace that has grass into a folder;
  `--worldspace` still builds one.
- The plugin adds and removes distant grass in slices: dense cells took up to
  18.8 ms in one frame, now 1.5 ms.
- `fnv/oracle/steps/tour.py`: a tour of the grassiest cells of every map.

## 2026-12-21 - Distant grass for New Vegas

- The New Vegas plugin shows cached grass up to 6 cells away, thinner with
  distance; settings are in `GrassCacheFNV.ini`
  ([E-fnv-distant-grass](experiments/E-fnv-distant-grass.md)).
- The cache file (version 2) holds the grass parameters; build caches again.
- `run.py --play` starts the game for a person, with the profile's own display
  settings.
- `run.py` stops when Mod Organizer is open: it would take the launch command
  and show an error.

## 2026-12-21 - A grass cache for New Vegas

- `fnv/compiler` builds a New Vegas worldspace's grass offline by the game's
  rules, without grass in objects and with a density setting; `fnv/plugin`
  shows it in the game ([E-fnv-grass-cache](experiments/E-fnv-grass-cache.md)).
- The shared core also reads Fallout's models (NIF user 11) and archives (BSA
  104). Skyrim output is unchanged: hash lock 21 of 21.
- `fnv/oracle/scripts/build.sh` is now `fnv/scripts/build-plugins.sh` and builds
  both plugins into `build/fnv`.

## 2026-12-21 - A first look at Fallout: New Vegas

- `fnv/oracle` (branch `fnv`): an xNVSE research plugin and a runner that play
  the game unattended, record its grass and can supply grass of their own.
- The game draws our grass, also beyond the loaded cells
  ([E-fnv-grass-injection](experiments/E-fnv-grass-injection.md)).
- User decision: all games stay in this repository. When the work settles, each
  gets its own folder (Skyrim SE, Oblivion, FNV, FO3, FO4).

## 2026-12-21 - Version 1.2.3

- One bad cell no longer stops a build, and the reorganised code: the entries
  below, down to 1.2.2.

## 2026-12-21 - One bad cell no longer stops a build

- A user's build of a 959-plugin list ended with only "exit code 1": one cell
  that could not be built stopped everything, and the reason was only in the
  per-cell events, which the MO2 plugin skips.
- Such a cell is now left out and the rest is written (user decision). This
  covers cells whose water, land, normals, flags or grass data cannot be used,
  and LAND records that cannot be read. Only a run where no cell can be built
  fails. Problems with the output folder still stop a run before it writes.
- Cells where no grass is selected have no file in the game either, so bad data
  there is no longer a failure.
- `failed-cells` (new) and `landscape-failure` events give the reason and, for
  each record that decides the cell, the plugin that changed it last. The MO2
  plugin logs them, and after the build warns with the plugins' names and asks
  for the log on the Nexus page or GitHub.
- **Unknown:** the cause on that list. **Confirmed (test):** a worldspace
  without flags or without a default water height gave the same symptom.
- `scripts/mo2-compile-args.py` finds the game folder from `ModOrganizer.ini`
  when it is not called `Stock Game`.

## 2026-12-21 - Short entry docs, and an archive for the rest

- New: `docs/START_HERE.md` (layout, stages, tests). `docs/STATUS.md` and
  `docs/INDEX.md` are one page each.
- 256 documents from before the first working compiler moved to
  `docs/archive/`, with the entries of the changelog, findings and research
  log from 2026-08 to 2026-10. Their text is unchanged apart from link paths.
- `docs/research/cli-event-schema.md` is rewritten from the compiler's current
  events: 12 were missing and options that no longer exist were described.
- `AGENTS.md`: ordinary code changes need a changelog entry and the tests.
  Research log, findings and experiments are for new knowledge about the game.
  Closed experiments delete their switches and tools.
- The compiler's CMake build is optimised (Release) unless told otherwise. The
  README's command used to give an unoptimised build.

## 2026-12-21 - The collision world is six files

- `NgioCollisionWorld.cpp` (1,854 lines) is split by job: the scene
  (`NgioCollisionWorld`), reading a NIF's shapes (`NgioModelExtract`),
  distances (`NgioGeometry`), a cell's checks (`NgioSceneQuery`), grass cliffs
  (`NgioGrassCliff`) and Improved with its audit (`NgioImproved`). Code moved
  unchanged.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows. An
  Improved build of the 190-plugin list takes 4.3 s, as before.

## 2026-12-21 - MO2 plugin split into window, runner and log text

- `dialog.py` (866 lines) is now the window and installing the result (686).
  `runner.py` holds the compiler's command line and process, and
  `log_text.py` the wording of the log, without Qt. The window is built by one
  method per box. Settings keys are unchanged.
- New tests: `mo2-plugin/tests/test_log_text.py` covers the log's wording and
  the command line for each mode; it runs without MO2.
- **Confirmed:** the end-to-end plugin test has 0 failures, and offscreen
  renderings of the window in each mode, with the ray-cast override off and
  on, are identical to the previous version's.

## 2026-12-21 - The compile run is a class with one file per stage

- `compiler/tools/CompilePlan.cpp` was 4,036 lines, most of them one `main`.
  It is now a 40-line `main`; the work is `CompileRun` in
  `compiler/src/app/`, with one file per stage: inputs, records, plan,
  schedule, objects, place, assemble, write, summary. The statements moved
  unchanged and the members keep their old names.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows. A
  `--improved --self-check --improved-audit` run, which the lock does not
  cover, gives the same files, events and audit as before the split.

## 2026-12-21 - New layout: `compiler/`, `research/oracle/`

Nothing in the output changes. Older entries and evidence keep the old paths;
this is the map:

| Before | Now |
|---|---|
| `offline/src/X.cpp`, `offline/include/ogc/X.h` | `compiler/src/<group>/X.cpp`, `compiler/include/ogc/<group>/X.h`; groups: `records`, `settings`, `assets`, `nif`, `grass`, `collision`, `cgid`, `app` |
| `offline/tests/XTests.cpp` | `compiler/tests/<group>/XTests.cpp` |
| `offline/tools/` | `compiler/tools/` |
| top-level `CMakeLists.txt`, `src/`, `tests/`, `config/`, `vcpkg*.json` | `research/oracle/` (the GrassOracle SKSE plugin and the land supplier probe) |
| `scripts/run-engine-*.sh`, `build-mo2-data-overlay.py`, `dump-decrypted-text.py` | `research/oracle/scripts/` |
| `scripts/build.sh` | `research/oracle/build.sh` |
| `tools/*land_supplier*`, `addresslib_lookup.py`, `cgid_docs.py` | `research/oracle/tools/` |
| `tools/*land_texture_selection*` | `compiler/tests/fixtures/` (they generate a test plugin) |
| `scripts/build-offline-linux.sh`, `build-offline-windows.sh` | `scripts/build-compiler-linux.sh`, `build-compiler-windows.sh` |
| `build/offline-sep12`, `build/offline-win`, `build/offline-linux-release` | `build/linux`, `build/windows`, `build/linux-release` |

- `scripts/build-offline.sh` is gone: README has the three CMake commands.
- `scripts/build-container.sh` only makes the builder image;
  `research/oracle/build.sh` builds GrassOracle in it.
- The compiler's build file is a quarter of its length. It finds LZ4 without a
  CMake package, and warns when there is none: such a build refuses the game's
  own compressed BSAs, which used to show only as an error during a run.
- The program names (`offline_compile_plan` and the others) are unchanged.

## 2026-12-21 - Removed NIF and collision code nothing used

- A linker report of the shipped programs showed which files none of them
  reach. Removed: `NgioCollisionConfig` and `NgioCollisionSceneQuery` (the
  first Match NGIO design, replaced by `NgioCollisionWorld`), `NifSceneGraph`,
  and the collision chain and primitive shape decoders.
- `NifCollisionChain` is now `NifCompressedMeshData` and holds the one decoder
  in use, for `bhkCompressedMeshShapeData` blocks. Its tests cover that block:
  every field, every truncated length, and each limit.
- NGIO's default grass cliff list moved to `NgioFormList.h`, and
  `kNifNoReference` to `NifBlockDirectory.h`.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows.

## 2026-12-21 - `--mode` is required; the separate research options are gone

- A build now always takes `--mode`, `--generate-grass` and at least one
  `--asset-source`. Both modes always do what these options turned on one by
  one, so the options are removed: `--ngio-task-grid`,
  `--ngio-append-regenerations`, `--duplicate-land-last-loaded`,
  `--skip-duplicate-destinations`, `--allow-unverified-missing-ltex`.
- Also removed: the runs without generation (`--compile-base-land` and
  planning only), `--allow-unverified-empty-cgid` and
  `--allow-unverified-no-grass-worldspace` (the engine writes no such files),
  `--resume-identical` (never worked with `--mode`) and
  `--ngio-capsule-radius` (the radius is always derived from the first
  check). `--ngio-restart-after` stays: it reproduces a reference sweep in
  which the game restarted.
- The event schema is unchanged; fields only those options filled keep the
  fixed value they had in both modes.
- The publication gate test now runs builds as the plugin does, and also
  covers existing output with and without `--replace-existing`.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows.

## 2026-12-21 - Removed the `OGC_*` research switches

- The compiler no longer reads research environment variables. The branch each
  one took by default is now the only one: NGIO's phantom order for capsule
  and ray hits, Havok's float decoding of compressed mesh chunks, and Havok's
  triangle normal for grass on cliffs (now `HavokTriangleNormal`). The dumps,
  traces, normal oracle and per-launch radius tables are gone with
  `MinimumClearance` and the transposed rotation options. The code is at
  `research-archive-2026-12`.
- Kept: `OGC_SHA256_PORTABLE`, which selects the portable SHA-256.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows.

## 2026-12-21 - Improved audit is now an option: `--improved-audit FILE`

- `--improved-audit FILE` (with `--improved`) replaces `OGC_IMPROVED_AUDIT`:
  counts of why grass was kept or removed compared with Match NGIO, and the
  objects that decided it, as JSON. The file is opened before the build
  starts, so a bad path fails at once.
- Removed the Match NGIO half of the audit with its extra scene of object
  boxes, the mesh winding counts and `OGC_IMPROVED_SAMPLES`. Its results are
  in `docs/experiments/E-improved-mode-audit.md`; the code is at
  `research-archive-2026-12`.
- **Confirmed:** counts and objects equal the previous build's on all three
  load orders (90 million checks), and the output lock matches 21 of 21.

## 2026-12-21 - Removed the collision preflights and the old collision pipeline

- Removed command-line options: `--collision-scene-preflight`,
  `--collision-ray-placement-preflight`, `--collision-cgid-assembly-preflight`,
  `--collision-ray-depth`, `--collision-ray-height`, `--collision-layer-mask`,
  `--grass-control-ini` (it only worked with the ray preflight; the MO2 plugin
  passes `--ngio-*` values), `--replay-ngio-rejections` and
  `--ngio-check-eval`.
- Removed the code only they and the research tools reached: the normalized
  collision scene pipeline, the native capsule and rotation candidates, the
  large-reference audit, their benchmarks, probes, tools and tests, and
  `scripts/ngio-raycast-log-to-replay.py`. The code is at
  `research-archive-2026-12`.
- `CompilePlan.cpp` went from 6,037 to about 4,360 lines. The event schema is
  unchanged: the four fields the preflights filled keep their fixed values.

## 2026-12-21 - Removed the finished top-level research sets

- Removed 168 files (89,879 lines) from `src/`, `tests/`, `tools/` and
  `scripts/`: the rotation proofs, large-reference and RNAM snapshots, REFR
  transform, GetLandTexture static analysis, collision capture tools and the
  process/observer harness. Results stay in `docs/FINDINGS.md` and
  `docs/experiments/`; the code is at `research-archive-2026-12`.
- Kept: GrassOracle's grass-loop capture, the engine reference sweep, the
  cell trace, the executable text dump, and the land supplier probe, whose
  native capture never completed (**Unknown:** actual LAND suppliers).
- **Confirmed:** the Linux `offline_compile_plan` is byte for byte the same
  binary; 54 of 54 tests pass; GrassOracle still builds.

## 2026-12-21 - Removed the superseded land-texture probes and F284b

- Removed 111 files: the numbered `LandTextureSelectionProbe` versions with
  their runners, normalizers, fixtures and tests, and the F-284B/loaded-code
  attestation harness (`F284bBootstrap`, schema 8 tools, its observer
  scripts). Their experiment write-ups stay in `docs/experiments/`; the code
  is at the tag `research-archive-2026-12`. Older documents cite these
  paths as they were at that tag.
- Kept: the v3 fixture generator with its two dependencies and parser test,
  because the product test `CompilePlanPublicationGateIntegration.py` builds
  its plugins with it.
- The compiler build no longer needs OpenSSL or hashes research scripts at
  configure time. **Confirmed:** the Linux `offline_compile_plan` is byte
  for byte the same binary as before; 60 of 60 tests pass (the
  host-pinned F-284B test that always failed is gone).

## 2026-12-21 - Refactor started: stricter output lock

- Work happens on the `refactor` branch from 1.2.2 (`7668cfd`). The tag
  `research-archive-2026-12` marks the repository before any removal.
- `scripts/hash-lock.sh` now fails when a load order is missing instead of
  skipping it, checks three more rows per load order (stock grass-type
  limits, changed ray-cast and grass settings, changed Improved options),
  and fingerprints the NDJSON events the MO2 plugin reads. 21 rows; the 12
  earlier fingerprints are unchanged. Rows run in a small pool (81 s).

## 2026-12-21 - Version 1.2.2

- MO2 plugin: pack the cache into a BSA with an ESL plugin, and enabling
  of the output mod under Fluorine, as below. Compiler output unchanged.

## 2026-12-21 - MO2 plugin: pack the cache into a BSA with an ESL plugin

- After a successful build the plugin can pack `Grass/*.cgid` into
  `<mod>.bsa` with an empty light plugin `<mod>.esp` (one TES4 header, ESL
  flag, no records or masters) and enable the plugin. *After building*:
  Ask (default, with *Remember my choice*), Pack, or Keep loose files.
- The packer is bsa-ba2-tool 0.0.4 (MIT), the command-line builds of its
  release, pinned by hash in `scripts/package-mo2-plugin.sh` and bundled
  with its licence. Every archive is verified (file count and decoded
  bytes against the loose build) before the loose files are removed; on
  any failure the loose files stay installed.
- A note file stays in `Grass/` so NGIO does not report missing caches at
  the main menu; the plugin finds a packed mod through it as an existing
  grass-cache mod. A rebuild removes the previous archive and plugin.
  Over 2 GiB the cache splits into `<mod> Part N.bsa` + `.esp` pairs.
  See [the experiment](experiments/E-grass-cache-in-bsa.md).
- Fix (same day, third try): *Enable the mod* did nothing when the plugin
  had just made the mod: Fluorine's `createMod` does not update its mod
  index until a refresh (comment in its `OrganizerCore::createMod`). The
  plugin now enables the mod, its top priority and the packed plugin once
  MO2 lists them (retrying for up to 15 s), and a failed build into a new
  mod removes the folder even when MO2 has not indexed it yet.
- Fix (same day, second in-game try): NGIO 2.3 checks for loose
  `<world>x<X>y<Y>.cgid` files, not a non-empty folder, so the packed mod
  keeps an empty marker `OfflineGrassCompilerPackedx0000y0000.cgid` (a
  worldspace that does not exist; never loaded). With NGIO's
  `Only-load-from-cache` off the plugin asks with a warning (default No),
  even when packing is the remembered choice: NGIO 2.3 then uses only
  loose caches.
- Fix (same day, first in-game try): the plugin was enabled before Fluorine
  listed it ("Plugin not found"); it now waits until the plugin list has
  it (up to 15 s, then says to tick it). A rebuild no longer reads the
  output mod's own empty plugin and archive as inputs.

## 2026-12-21 - Version 1.2.1

- Hotfix release: unreadable grass models (named in the error, skippable)
  and the MO2 plugin's *Copy log* button, as below.

## 2026-12-21 - Unreadable grass models: clearer error, option to skip

- A grass model the compiler cannot read now names the check that failed
  (too few blocks, implausible block count, header cut short), the file
  size and the mod folder or archive that supplied it. Before, the error
  gave only the GRAS FormKey.
- `--skip-unreadable-grass-models` skips such a model like a missing one
  and reports an `unreadable-grass-model` event (`"evidence":"inference"`).
  Without it the build stops, as before. Output is unchanged when every
  model reads.
- MO2 plugin: *Skip grass models the compiler cannot read* (on by default),
  log lines asking for a report with the mod's name, and a *Copy log*
  button. See [the experiment](experiments/E-unreadable-grass-model.md).

## 2026-12-21 - Refactor plan and output lock

- `docs/REFACTOR_PLAN.md`: the handoff for the refactor (inventory of
  research code in the product, target layout, steps, verification, open
  decisions), with [ADR 0129](decisions/0129-refactor-separate-product-and-research.md).
- `scripts/hash-lock.sh` with `scripts/hash-lock.tsv`: builds Match
  Vanilla, Match NGIO, grass cliffs and Improved on three private load
  orders and compares Grass-folder fingerprints. Baseline recorded from
  v1.2.0 on Linux, and matched by the Windows build under Wine.

## 2026-12-21 - Note on slow writing on Windows

- A Windows report (11 plugins, Match Vanilla) spent 12.1 of 16.8 s writing
  files: 8.2 s writing and checking, 3.1 s publishing, one 1–2 KB file
  taking 0.46 s; every other step ran at Linux speed. **Inference:**
  antivirus real-time scanning of each new file. The README and the MO2
  plugin's README suggest excluding the MO2 `mods` folder, and on Windows
  the plugin's log says so when writing takes over half the build.

## 2026-12-20 - Time and slowest item of each step; clearer missing-model note

- The one missing grass model in the base game (Dragonborn.esm names
  `dlc02volcanicashrocks01.nif`, which is in no game archive) is reported as
  harmless; other missing models say the game skips them too and name the
  plugin.
- The log ends with the time of each step: how many items it handled
  (plugins, landscapes, worldspaces, cells, files) and how fast, the slowest
  item, and the longest step. The write step is split into writing and
  checking versus publishing. The compiler's `phase-times` event carries
  the new `items`, `slowest` and `parts` fields; cache output is unchanged
  in every mode on Linux and Windows.

## 2026-12-20 - Faster writing under Wine; version 1.2.0

- Staged cache files are written to one staging folder inside the output
  folder (`.ogc-staging-*`, removed when writing ends), and in create-new
  mode the destination is checked only by the atomic no-replace rename
  (`renameat2 RENAME_NOREPLACE` / `MoveFileExW` without replace), which
  also refuses a destination that appears after staging. Replace mode keeps
  its checks. Under Wine, writing the 1,135-plugin list's 16,066 files: 62.7
  s to 20.5 s (whole run 84 s to 42 s); Frostbound 14.9 s to 5.6 s. Output
  unchanged in every mode on Linux and Windows.
- Version 1.2.0 (compiler and MO2 plugin).

## 2026-12-20 - Same Improved output on Windows and Linux

- A ray through an edge shared by two triangles of one model hit both at
  the same fraction; the kept hit depended on the order the model's tree
  visits its pieces, which `std::nth_element` sets differently in libstdc++
  and the MSVC STL. Equal fractions now go to the lower piece. Improved's
  output changed in 11 of 7,371 Frostbound caches; Match Vanilla, Match NGIO
  and grass cliffs are unchanged. Unit test `RayTiesGoToLowestPiece`.

## 2026-12-20 - MO2 plugin: Improved mode

- The plugin has a third mode, **Improved (beta)**, with its settings:
  footprint share (0-100%, default 25%), tree trunks and objects without
  collision (both on by default). They are remembered per instance. Grass
  cliffs are hidden in Improved (the compiler refuses the combination); the
  ray-cast override applies. With NGIO's ray cast off, Improved still
  checks objects.
- `tests/test_plugin.py` checks that Improved builds with default and
  changed settings equal direct compiler runs and differ from Match NGIO,
  and that the settings are remembered (Frostbound: 0 failures).

## 2026-12-20 - `--improved` visual meshes (#7)

- With `--improved`, models without usable collision add the triangles of
  their solid-looking shapes: lit (`BSLightingShaderProperty`), opaque (no
  alpha blend or test), no decal, no tree animation, no LOD or cloud shader
  type, not skinned. Effect, water and sky shapes and shapes without a
  shader are left out. Closed meshes wound outward (layer 62) count for
  touching the grass and for "inside a solid"; open ones (layer 61: planes,
  LOD terrain sheets) only for touching. Visual instances come after every
  collision instance; Match NGIO output unchanged. `--improved-no-visual`
  leaves them out.
- New `ExtractNgioVisualSolids` (`offline/src/NgioVisualMesh.cpp`),
  `offline_visual_shape_report` (research), the nifly cross-check
  `research/tools/nifly-shape-report`, and `OGC_VISUAL_DUMP=DIR` (research:
  writes the NIFs of models without usable collision).
- `object-scene` event: `visual_models`, `visual_triangles`,
  `visual_instances`, `visual_shapes` (shapes by verdict);
  `object-settings`: `improved_visual`. Audit cause
  `improved/removed-visual-mesh` (by own space, footprint, inside).
- Unit tests `offline_ngio_visual_mesh_tests` and `ImprovedVisualLayers`.

## 2026-12-20 - Faster cache writing

- Cache files are staged in parallel (temporary file written, read back,
  decoded and re-encoded as before) a batch ahead, then published one by one
  in the same order. A failure still stops at the same file; the batch's
  other temporary files are removed. The destination and the output folder
  are now checked at both staging and publishing. Writing 16,066 files on
  the 1,135-plugin list: 2.4 s to 0.8 s. Caches unchanged.
- New `StageEncodedCgidFile` / `CommitStagedCgidFile` and
  `CgidOutputRun::Stage` / `Commit`; unit test `TestStageAndCommit`.

## 2026-12-20 - Phase timers

- `offline_compile_plan` ends with a `phase-times` event: wall time of each
  phase in order, the object scene's background build time, and the total.
  Output caches unchanged.
- The collision preflight integration test drops the `phase-times` event
  (and zeroes `elapsed_seconds`, as before) before comparing two runs.
- `--improved`'s solid-above ray uses `NgioCollisionWorld::NearestRay`:
  the same nearest hit as `CastRay` (unit test `NearestRayMatchesCastRay`),
  skipping objects that begin beyond the best hit. Caches unchanged.

## 2026-12-20 - `--improved` changes 2 and 3: footprint and tree trunks

- `--improved` also removes grass whose footprint (a quarter of its width,
  `--improved-footprint F`) clips an object above the ground, and grass
  inside tree trunks (layer 9; `--improved-no-trunks`). Match NGIO output
  unchanged. Unit test `ImprovedFootprintAndTrunks`.

## 2026-12-20 - `--improved` (Improved mode, change 1)

- New `offline_compile_plan --mode object-aware --improved` (research,
  unpublished; not in the MO2 plugin yet): grass is kept when its own space
  is clear and it is not inside a solid; every object counts. Refuses
  `--ngio-grass-cliffs`. Match NGIO output unchanged.
- Research switch `OGC_IMPROVED_SAMPLES=N`: sampled changed checks with
  vertical mesh slices.
- ADR 0125 amended with the Improved rules; unit test `ImprovedDecision`.

## 2026-12-20 - Improved mode audit (research)

- New research switch `OGC_IMPROVED_AUDIT=FILE` for `--mode object-aware`:
  classifies every NGIO check by what an Improved rule would change, with the
  objects involved, and builds an OBND box scene for references without usable
  collision. Match NGIO output is unchanged (verified on three load orders).
- New experiment `E-improved-mode-audit`; FINDINGS and RESEARCH_LOG updated.

## 2026-12-20 - Seasons of Skyrim reviewed

- RESEARCH_LOG: Seasons of Skyrim swaps grass lists and object models at
  runtime; NGIO's cache has one file per cell, with no season.

## 2026-12-19 - Improved mode's overhead rule decided

- ADR 0125: under bridges, arches and canopies the Improved mode keeps grass
  when there is room for it under the object (no height threshold).

## 2026-12-19 - NGIO confirmed required in game

- Recorded an in-game test: without NGIO, `bAllowLoadGrass=1` does not load
  the compiler's caches (no grass). FINDINGS and RESEARCH_LOG updated.

## 2026-12-19 - v1.1.0

- Compiler version 1.1.0: Match NGIO (`--mode object-aware`) with NGIO's
  settings, grass cliffs (beta), the MO2 plugin, and the lower peak memory
  below. README status updated for both modes.
- **Timing (Frostbound, 16 threads):** Match Vanilla 3.7 s / 1.4 GB, Match
  NGIO with cliffs 4.3 s / 2.2 GB; NGIO-NG's in-game precache of the same
  list (engine run C, two crash restarts) took 13.5 minutes.
- The compiler now exits straight after its final `complete` event instead
  of freeing every allocation first: under Wine, Match NGIO spent minutes
  after finishing in heap teardown. Output is unchanged.
- README shortened; details stay in `docs/`.
- **Verification:** the Linux release build and the Windows build (under
  Wine) are byte-identical to the development build on Frostbound in all
  three modes (Match Vanilla, Match NGIO, Match NGIO with cliffs; 7,371 files
  each). Under Wine each mode takes about 24 s: per-file filesystem calls
  dominate. Portable CTest 66/66.
- All v1.1.0 testing ran on Linux (native build, and the Windows build under
  Wine/Proton); nothing has been run on real Windows yet. The README and the
  release notes say so.

## 2026-12-19 - Lower peak memory between placement and assembly

- Each cell's placement result is packed as soon as the cell is placed
  (`ogc/CompactPlacement.h`: one word buffer per cell, 24-byte batch headers,
  each grass key stored once) and expanded only to assemble that cell. On the
  1,135-plugin test load order peak memory falls from 6.6 to 4.1 GB (Match
  Vanilla) and from 6.9-7.0 to 4.8 GB (Match NGIO, with or without cliffs);
  all 16,066 caches are byte-identical in every mode, and Frostbound and the
  Windows build are unchanged. Unit test `offline_compact_placement_tests`.

## 2026-12-19 - Match NGIO out of beta; large-load-order benchmark

- MO2 plugin: "Match NGIO" is no longer marked beta (about 97% of stable
  cells on the test load order; 95% with grass cliffs, which stay beta).
  README states the measured figures.
- Benchmark on a 1,135-plugin test load order (16 threads): all three modes
  compile all 16,066 caches with no failed files. Match Vanilla 13.5 s,
  Match NGIO 13.5 s, Match NGIO with cliffs 16.3 s; peak memory 6.6-7.0 GB.

## 2026-12-19 - Cliffs mode reaches 95%: Havok body order and float normals

- Match NGIO (grass cliffs): when a capsule touches a cliff and another
  object, the reported body now follows a model of Havok's phantom overlap
  list. Cliff normals are computed as Havok does in float: compressed-mesh
  vertices decoded as Havok decodes them, `rsqrtss` normalization, Havok's
  strip triangle order, and the body rotation from the engine's sin/cos
  through a quaternion. Cliffs mode matches 4,686 of the 4,921 leaves runs
  C and C2 agree on (95.22%, was 92.99%).
- Compressed-mesh chunks now decode in Havok's float arithmetic everywhere
  (`OGC_CMS_HAVOK=0` restores the double path). Cliffs-off output changes
  in 3 Frostbound leaves.
- `offline_cgid_inspect --instances` prints orientation, lighting and height.

## 2026-12-19 - Restart radius from the bottom-left cell

- Match NGIO: with `--ngio-restart-after`, a launch's radius now comes from
  the first check in the bottom-left cell of NGIO's first loaded grid, as
  NGIO does, instead of the centre cell. Cliffs mode now matches 92.99% of
  the leaves two cliffs runs agree on (was 87.3% and 81.8%).

## 2026-12-19 - NGIO grass cliffs (beta); Extend-grass-count run

- Match NGIO: `--ngio-grass-cliffs` and `--ngio-grass-cliff-forms LIST`
  model NGIO-NG's grass cliffs: grass whose capsule check touches a cliff
  object is moved up onto it after NGIO's ray, slope and support-ray tests,
  and checked again ignoring cliffs when they fail. New ray casts against
  the collision scene (`NgioCollisionRay.cpp`: triangles, and GJK for
  convex pieces) with hit normals; unit tests `RayPieces`, `RayWorld`.
  `object-settings` reports `grass_cliffs`, `cliff_forms` and
  `cliff_instances`; `object-aware-summary` reports `cliff_relocations`.
  Output without the flag is unchanged.
- MO2 plugin: "Grass cliffs (beta)" toggle, preset from
  `Grass-cliffs-enabled`, and `Grass-cliffs-forms` among the overridable
  settings.
- Game run C (cliffs on) scored, not yet conclusive
  ([experiment](experiments/ngio-grass-cliffs.md)). Game run E
  (Extend-grass-count on): Match Vanilla matches all 6,561 leaves three
  engine runs agree on.

## 2026-12-19 - NGIO ray-cast settings

- Match NGIO takes NGIO's `[RayCastConfig]` values: `--ngio-ray-height`,
  `--ngio-ray-depth`, `--ngio-ray-width`, `--ngio-ray-width-multiplier`,
  `--ngio-collision-layers`, `--ngio-ignore-forms`,
  `--ngio-ignore-grass-forms`, applied with NGIO-NG's own parsing
  ([ADR 0128](decisions/0128-ngio-ray-cast-settings.md)). A new
  `object-settings` event reports the values and skipped list entries.
  Defaults give the same bytes as before.
- MO2 plugin: reads these from `GrassControl.ini` as NGIO's SimpleIni does,
  shows them in an "Override NGIO's ray-cast settings" section, and builds
  Match Vanilla's output when NGIO's ray cast is off. Warns that
  `Ray-cast-texture-forms`, `*_NGIO.ini` object configs and grass cliffs are
  not applied yet. Plugin test: 22 checks.
- `FormIdResolver::RuntimePlugin`; new `offline_ngio_form_list_tests`.

## 2026-12-19 - MO2 plugin

- New `mo2-plugin/offline_grass_compiler`, a Tools-menu plugin for MO2
  (Windows, and Linux MO2 builds with Python plugins): Match Vanilla or
  Match NGIO, a progress bar, and the result installed into a mod that is
  enabled at top priority. Optionally disables other grass-cache mods. Reads
  NGIO's `Extend-grass-count` and warns about NGIO settings the compiler does
  not follow ([ADR 0127](decisions/0127-mo2-plugin.md)).
- `scripts/package-mo2-plugin.sh` bundles it with the Linux and Windows
  compilers into `dist/OfflineGrassCompiler-MO2.zip`.
- `mo2-plugin/tests/test_plugin.py`: end-to-end test against a read-only mock
  organizer (15 checks, including byte-identical Match Vanilla output).

## 2026-12-19 - Segment-triangle pierce test fixed

- `NgioSegmentTriangleDistanceSquared` decides whether the segment pierces
  the triangle by the signs of three triple products instead of checking the
  computed crossing point against an absolute tolerance, which missed axes
  through large triangles. New unit test `LargeTrianglePierce`.
- Object-aware output is now identical on Linux and Windows (7,371 of 7,371
  Frostbound leaves). Three-run match 96.88% to 97.22%. Stage 1 output
  unchanged.
- Research switches `OGC_NGIO_TRACE_CELL=X,Y` (every check in a cell, hex
  inputs, clearance) and `OGC_NGIO_TRACE_INSTANCE=N`.

## 2026-12-19 - Faster compiles: object-aware 8.0 s to 4.8 s

Frostbound, 16 threads, same output (Frostbound and vanilla Stage 1 leaves
byte-identical; object-aware leaves identical to the previous build):

- The object-aware scene decoded its 5,804 collision models on one thread:
  `NgioWorldBuildOptions::threads` 0 meant one worker, not one per hardware
  thread. Fixed; decode 1.48 s to 0.13 s.
- The object-aware scene is built on a background thread from the moment the
  plugins are scanned, alongside cell planning.
- Plugins are read, indexed and hashed in parallel; events stay in load
  order.
- SHA-256 uses the x86 SHA extensions when the CPU has them (runtime check;
  the portable code stays the fallback, `OGC_SHA256_PORTABLE` forces it).
  Skyrim.esm hashes in 0.10 s instead of 0.62 s. New multi-block test
  vectors; lengths 0-1,100 checked against Python's hashlib.
- Placement summaries (a per-instance FNV-1a digest) are computed in the
  placement workers instead of afterwards; 0.40 s to nothing.
- The research `getenv` switches in the scene build are read once.
- Match Vanilla on Frostbound 5.3 s to 4.2 s; object-aware 8.0 s to 4.8 s.
  The Windows cross-build compiles and gives the same 190 plugin hashes.

## 2026-12-19 - Stage 2: NGIO restarts in object-aware mode

- New repeatable `--ngio-restart-after WORLD:X,Y`: NGIO's game process
  restarted after generating that load centre, and the next process derives
  its own first-check radius. One `object-capsule-radius` event per process.
- Frostbound with the two observed restarts (Tamriel -16,-36 and 14,-36)
  derives 7.425, 10.65 and 8.775, the per-launch fits, and matches 96.88% of
  the 4,424 leaves all three engine runs (A, A2, B1) agree on.
- CLI tests for the option. Stage 1 output unchanged (Frostbound 7,371 and
  vanilla 7,610 leaves byte-identical).

## 2026-12-19 - Stage 2: object-aware derives NGIO's capsule radius

- `--mode object-aware` no longer needs `--ngio-capsule-radius`. Before
  placement it finds NGIO's first check: worlds in reverse WRLD form-array
  order, load centres in schedule order, the centre cell first, then the
  visit's other new cells from the bottom-left row. The radius is reported in
  a new `object-capsule-radius` event (radius, source, deciding cell).
- New `NgioCapsuleRadiusForBounds` (NGIO's formula) and
  `NgioWorldSceneQuery::FirstCandidateRadius`, with unit tests.
- The deferred-placement LAND decode is shared with the pre-pass; Stage 1
  output unchanged (Frostbound 7,371 and vanilla 7,610 leaves byte-identical).
- Frostbound derives 7.425 at DLC2SolstheimWorld(-2,-2), the reference run's
  first-launch radius; leaves of worlds generated wholly in that launch match
  1,306 of 1,319 (99.0%). Vanilla derives 7.95 in the same cell.

## 2026-12-19 - Stage 2: large-reference presence and a GJK fix

- `NgioCollisionWorld` marks large references: every plugin's WRLD RNAM is
  accumulated and an entry counts where its grid cell is the reference's own
  (F-074). Instances also carry `large`.
- Object-aware mode keeps objects outside the visit's 5×5 grid only when
  persistent, or a large reference within 5 cells (`NgioCapsuleSettings`
  `loadCentre`, `gridHalf`, `largeHalf`). `OGC_NGIO_PRESENCE=all` turns it off
  (research).
- Fixed `NgioSegmentHullDistance`: a flat GJK tetrahedron (coplanar or
  near-repeated hull points) was reported as contact. New unit test
  `FlatHullWithRepeatedPoints` fails on the old code.
- Research switches: `OGC_NGIO_PRESENCE`, `OGC_NGIO_LARGE_HALF`,
  `OGC_NGIO_DEPTH`, `OGC_NGIO_HEIGHT`, `OGC_NGIO_ROT`, `OGC_NGIO_DUMP_MODEL`.
  The eval's clearance column now uses the check's launch radius.
- Frostbound: 95.98% of engine-stable leaves match both NGIO runs (was
  91.25%); check accuracy 99.995%. Stage 1 output unchanged (7,371 leaves
  byte-identical).

## 2026-12-19 - Stage 2: object-aware mode and tri-strip collision

- New `offline_compile_plan --mode object-aware` (Match NGIO, research): the
  engine-matching compile plus NGIO's capsule check against `NgioCollisionWorld`,
  through the new `NgioWorldSceneQuery`. The capsule radius is given with
  `--ngio-capsule-radius R` for now; deriving NGIO's first-check radius is not
  wired yet and the mode refuses to run without it. A run reports its checks
  and rejections in an `object-aware-summary` event.
- `NgioCollisionWorld` decodes `bhkNiTriStripsShape` (NiTriStripsData in game
  units). Instances record whether their reference is persistent.
- Frostbound: 91.25% of the 5,073 leaves both engine runs agree on are
  matched (both runs), in about 10 s. Check accuracy 99.965%.
  Stage 1 output unchanged (7,371 leaves byte-identical).

## 2026-12-19 - Stage 2: tolerant collision scene and per-check evaluation

- New `NgioCollisionWorld` (`offline/include/ogc/NgioCollisionWorld.h`): a
  collision scene that places every exterior reference with a model at its
  authored enable state and decodes boxes, spheres, capsules, cylinders,
  convex vertices, list/transform/MOPP wrappers, compressed meshes and packed
  tri-strips. Unsupported shapes and models are counted by type. Capsule
  queries use a 1,024-unit grid and a per-model BVH (ADR-0126).
- `DecodeSkyrimNifBlockDirectory` accepts stream 83 as an option;
  `DecodeSseCompressedMeshDataBlock` is public. The SSE-only decoder is
  unchanged.
- New research option `offline_compile_plan --ngio-check-eval LABELS`, with
  `OGC_NGIO_*` switches for radius, rotation convention, launch radii and
  diagnostics. Unit tests: `offline_ngio_collision_world_tests`.
- Finding: NGIO's capsule keeps its first radius for the whole process.
  Per-check accuracy on 7.75 million engine-stable Frostbound checks: 99.958%.
  ADR-0125 amended. Stage 1 output unchanged (7,371 leaves byte-identical).

## 2026-12-18 - Stage 2: near-cell TES surface for corrupted candidates

- A candidate moved off its LAND by NGIO's reject bug is placed on the LAND of
  a neighbour that the same NGIO visit loaded, with the TES height, the flags-5
  normal and the new `ComposeTesLandscapeColor` (`0x1402AAE30`). Unit tests
  cover the negative-coordinate weights and the no-VCLR white.
- NGIO's schedule is now simulated before placement; jobs carry their load
  centre (`NgioWorldTaskSchedule::firstLoadCenter`).
- The rejection replay falls back to the cell of a sequence's first
  rejection, for runtime-created and child-worldspace cells.
- Replay status lines gain neighbour-surface counters;
  `OGC_NEIGHBOR_SURFACE=0` turns the path off (research).
- Replay agreement on engine-stable Frostbound leaves: 99.8% for both runs.
  Stage 1 output is unchanged (Frostbound 7,371 and vanilla 7,610 leaves
  byte-identical).

## 2026-12-18 - Stage 2: engine loop register model and NGIO replay oracle

- The base-LAND candidate loop now runs through `GrassEngineLoopState`, a
  register-level model of ID 15381's loop that includes NGIO-NG 1.6.4's reject
  bug (stale `xmm7`/`xmm8`/`xmm11`, leftover `edx`). With no rejects it is
  byte-identical to stage 1 (Frostbound 7,371, vanilla 7,610 leaves; unit test
  against `EvaluateGrassCandidate2D`).
- New research option `offline_compile_plan --replay-ngio-rejections FILE`
  and `scripts/ngio-raycast-log-to-replay.py`: replay the rejections an NGIO
  run logged, per worldspace pass and cell. `OGC_REPLAY_STATUS_FILE`,
  `OGC_REPLAY_CHECKS_FILE`, `OGC_REPLAY_DUMP_CELL` and `OGC_TRACE_CELL` print
  research detail. Two runs' check dumps give 7.5 million accepted and 466,403
  rejected checks that both runs agree on, for scoring the collision model.
- `offline_cgid_inspect --instances` lists each instance's block coordinates.
- GrassOracle: `GRASS_ORACLE_SKIP_SEAM=1` leaves `0x140203E74` to NGIO and adds
  a row-advance hook at `0x140203D1E`. The position-draw log now includes the loop
  registers.
- Two engine ray-cast runs (A, A2): engine-to-engine agreement is 68.8%; the
  replay matches 96.2–96.3% of the leaves the runs agree on. ADR-0125 amended
  with how Match NGIO is measured.
- Dates of the stage 2 audit entries corrected to 2026-12-18.

## 2026-12-18 - Stage 2 started

- New branch `stage2-object-aware`. Recorded the mode plan in
  [ADR-0125](decisions/0125-stage2-object-aware-modes.md): Match Vanilla
  (`engine-matching`), Match NGIO (`object-aware`, 95–99% target), and an
  improved variant built last.
- `scripts/run-engine-reference-sweep.sh` accepts `OGC_SWEEP_RAYCAST_CONFIG`,
  a file of `[RayCastConfig]` lines for the generated GrassControl.ini. The
  default is unchanged (ray cast and cliffs off).
- New experiment [E-ngio-raycast-reference](experiments/E-ngio-raycast-reference.md):
  NGIO 1.6.4 source pin, ray-cast source behaviour, and the Frostbound
  ray-cast engine reference runs.

## 2026-12-18 - Fix: engine-matching wrote nothing on stock load orders

- `--mode engine-matching` now also sets `--allow-unverified-missing-ltex`.
  Skyrim.esm's 37 zero-type CWTestHold LAND records link the absent LTEX
  `skyrim.esm:000844`; that gate failed them, which blocked publication of
  every cell. The README command for v1.0.1 therefore wrote no files on
  vanilla or Frostbound. The engine leaves these cells empty, and with the
  opt-in they are omitted.
- **Verification:** vanilla (7,610 leaves) is byte-identical to the verified
  candidate `20261217-candidate-resolver`; Frostbound gives the 7,371 leaves
  of the stage 1 runs. Portable CTest 63/63.

## 2026-12-18 - v1.0.1

- Compiler version 1.0.1, with the three engine-verified fixes below: LE grass
  models, grass types whose model is missing, and LAND without height data.
- `scripts/build-offline-linux.sh` makes the Linux release build (zlib, lz4
  and OpenSSL libcrypto linked statically; needs glibc 2.38).
- **Verification:** the Linux binary is byte-identical to the verified
  Frostbound (7,371 leaves) and vanilla (7,610 leaves) candidates; the Windows
  binary, run under Wine, is byte-identical on Frostbound.

## 2026-12-18 - LAND without height data

- LAND records with grass textures but no height data (DATA bit `0x1` clear,
  no VHGT/VNML/VCLR) are placed on a flat surface at the worldspace default
  land height, as the engine does
  ([experiment](experiments/E-missing-height-land.md)). Previously only four
  pinned Soul Cairn records were handled.
- New `missing-height-land-worldspace` and `missing-height-land` events.
- `scripts/run-engine-cell-trace.sh` accepts `OGC_CELL_TRACE_WORLD`.
- Frostbound and vanilla output are byte-identical to before.

## 2026-12-18 - Missing grass models

- A grass record whose model is in no asset source no longer stops the
  compile. The parameter is skipped as the engine does, and a
  `missing-grass-model` event names the record and model path
  ([experiment](experiments/E-missing-grass-model.md)).
- Frostbound output is byte-identical to before; it has two such records,
  neither used by any cell.

## 2026-12-18 - LE grass models

- Grass models in the Skyrim LE NIF format (stream 83, `NiTriShape` or
  `BSLODTriShape` with `NiTriShapeData`) are now supported, using counts
  verified against the engine
  ([experiment](experiments/E-LE-grass-geometry-counts.md)).
- `BSLeafAnimNode` is accepted as a grass model root.
- GrassOracle logs each grass shape's type and counts (hook at `0x2047E3`).
- Frostbound and vanilla output are byte-identical to before.



## 2026-12-18 - v1.0.0

- First release: Engine Matching mode for Windows and Linux x64.
- The README is now a short description; the previous README moved to
  `docs/RESEARCH_HISTORY.md`.
- License: GPL-3.0.
- Compiler version 1.0.0.
- `scripts/mo2-compile-args.py` prints one argument per line by default (for
  `@FILE`); `--json` keeps the JSON list.
- **Linux build:** made in the Ubuntu 24.04 builder image, with zlib and lz4
  from vcpkg and libstdc++ linked statically. It needs glibc 2.38.
- **Verification:** both release binaries are byte-identical to the verified
  Frostbound candidate (7,371 leaves). The Windows binary was run under Wine.
  The Linux binary is also byte-identical to the vanilla candidate (7,610
  leaves).

## 2026-12-18 - Windows build

- `scripts/build-offline-windows.sh` cross-builds `offline_compile_plan.exe`,
  `offline_cgid_corpus_compare.exe` and `offline_cgid_inspect.exe` for
  Windows x64 ([ADR 0124](decisions/0124-windows-build-and-response-files.md)).
- `@FILE` response files, needed because Windows limits a command line to
  32,767 characters.
- An embedded UTF-8 manifest on Windows.
- The output-directory check accepts a junction above the `Grass` directory.
- Portability fixes: two unused constants removed and a missing `<stdexcept>`
  include added.
- **Result:** under Wine, the Windows build's Frostbound output is
  byte-identical to the Linux output.

## 2026-12-18 - Large load-order compile test (1,135 plugins)

- New `scripts/mo2-compile-args.py INSTANCE PROFILE` prints
  `offline_compile_plan` inputs for an MO2 profile without building a symlink
  view. It reads only the top level of each source folder, which takes 0.2 s
  for a 1,135-plugin load order. On Frostbound it produces the same plugin list and the
  same grass output as the hand-built command.
- `FormIdResolver::ResolveReference` takes an `OutOfRangeMasterPolicy`.
  `offline_compile_plan` uses `resolveToSource`: a reference whose master
  index is past the plugin's masters resolves to the plugin itself, as record
  FormIDs already did. Each plugin's count is reported in an
  `out-of-range-master-references` event. Research tools keep the strict
  default.
- A WRLD parent that cannot be resolved is reported
  (`worldspace-parent-unresolved`) and ignored when its PNAM flags are 0; it
  is still fatal otherwise.
- **Result:** the 1,135-plugin load order reaches grass-geometry resolution in 10.8 s and
  then stops on Folkvangr's LE-format (stream 83) grass NIFs. The compiler
  supports only SSE stream 100 (see FINDINGS).

## 2026-12-18 - Compile in parallel, place each cell once

- `offline_compile_plan` places each cell's grass once instead of three times,
  and runs placement, assembly and the NGIO schedule simulation on every
  hardware thread ([ADR 0123](decisions/0123-single-placement-parallel-cells.md)).
- New options: `--threads N` and `--self-check` (the old
  recompute-and-compare path).
- **Frostbound:** 23.7 s → 4.9 s, with identical output on 7,371 leaves.
- **Vanilla:** 5.3 s, with identical output on 7,610 leaves.

## 2026-12-18 - Engine Matching mode

- `offline_compile_plan --mode engine-matching` sets `--ngio-task-grid`,
  `--ngio-append-regenerations`, `--duplicate-land-last-loaded` and
  `--skip-duplicate-destinations`, the flags the engine-parity results were
  measured with. A Frostbound rerun through the mode (23.4 s) is identical to
  the verified candidate on all 7,371 files.

## 2026-12-18 - Engine-side cell trace

- GrassOracle Stage 1 instrumentation gains four environment variables: a
  fixture cell, a hooks-only mode for NGIO runs, a seed filter and a log
  limit.
- New `scripts/run-engine-cell-trace.sh` traces one Tamriel cell, through the
  fixture or through NGIO resumed from a given `PrecacheGrass.txt`.
- **Result:** Tamriel (13,23) is engine run variation, not a compiler
  difference. With three engine runs, every stable Frostbound leaf matches.

## 2026-12-18 - Frostbound engine parity

- `run-engine-reference-sweep.sh`:
  - deletes every case variant of `Plugins.txt` before writing it;
  - copies extra SKSE plugin folders from `OGC_SWEEP_EXTRA_SKSE`;
  - hashes every loaded DLL;
  - restarts as soon as a crash log appears.
- `build-mo2-data-overlay.py` gains `--exclude-interface`,
  `--exclude-mod-assets` (keeps the plugins) and `--exclude-mod`.
- **Frostbound result:** 6,745 of 6,746 stable single-document leaves match,
  every multi-document leaf matches at least one engine run, and the leaf set
  is exact (7,371).

## 2026-12-18 - Frostbound compiles: FormID master indexes, lenient BSA names, MO2 view

- **File FormIDs:** these now resolve against one combined master list (MAST
  order, then the plugin itself), whatever the light (ESL) status. The earlier
  separated light-master lists failed on `Merethic Grasslands.esp`, a light
  plugin with four full masters, and would have misresolved any plugin with a
  light master. Runtime FormID encoding (`0xFE`) is unchanged.
- **BSA reader:** accepts unused trailing bytes in the file-name block, as the
  engine does (Frostbound `UHDAP - MusicHQ.bsa`).
- **Soul Cairn missing-VHGT initializer:** still applies when a later plugin
  overrides the CELL or WRLD. The LAND must still be Dawnguard's, and the WRLD
  values are still checked.
- **New `scripts/build-mo2-data-overlay.py`:** builds a symlink view of an MO2
  profile's Data folder, with its load order and loose-mesh sources.
- **`run-engine-reference-sweep.sh`:** accepts `OGC_SWEEP_DATA_VIEW`,
  `OGC_SWEEP_CCC` and `OGC_SWEEP_EXTRA_INI`.
- **Result:** the Frostbound profile (190 plugins) compiles in about 24 s, to
  7,371 leaves. Five-master output is byte-identical to before.

## 2026-12-18 - Fixed Dimensions grid, regenerated documents, duplicate LAND

- **`--ngio-task-grid`:** Fixed Dimensions worlds (WRLD DATA `0x40`) now
  load the uGridsToLoad square around `WCTR`. After the first visit, the cells
  of that square count as existing for NGIO's cell lookup. The simulator now
  reproduces every NGIO-logged centre, in order, for all 49 worldspaces.
- **New `--ngio-append-regenerations`:** writes one document per generation
  of a cell, back to back, as the engine's appending writer does.
- **New `--duplicate-land-last-loaded`:** keeps the LAND from the
  latest-loaded plugin when two LANDs map to one leaf.
- **WRLD decoding:** now reads `WCTR`.
- **`CgidOutputRun::Publish` and `WriteCgidFileAtomically`:** accept a
  document count.
- **Result:** with all three options, the leaf set equals the engine's
  (7,610, with nothing missing or extra). Every leaf on which the two engine
  runs agree matches: 6,748 single-document and 169 multi-document leaves.

## 2026-12-18 - Engine corner-weight order for grass density samples

`SampleGrassDensity` now weights the 3x3 density corners the way the engine
does at `0x203A66-0x203B22`, instead of using `std::lerp`. The order is
`(1 - fx) * a + b * fx` per row, then `row0 * (1 - fy) + row1 * fy`.
Stable-leaf parity is now 6,747 / 6,747 (100 %), and Tamriel is
5,078 / 5,078.

## 2026-12-18 - Child-world default water for absent child CELLs

Under `--ngio-task-grid`, a parent-LAND clone with no child CELL now uses the
child world's default water, following UseWaterData, instead of the parent
CELL's water level. Stable-leaf parity is now 6,744 / 6,747 (99.96 %).

## 2026-12-18 - Engine float order for candidate grid positions

Candidate sample centres now use the engine's order:
- X is `(h + h) × (i + 0.5)`;
- Y is `2 × ((j + 0.5) × h)`;
- the patch base is added before the jitter.

The previous `i × cw + h` rounded differently for non-power-of-two widths and
moved some stored half-floats by one unit, mostly next to the negative axes.
Stable-leaf parity is now 6,727 / 6,747 (99.70 %), and Tamriel is
5,076 / 5,078.

## 2026-12-18 - Engine face-normal branch at world X = 0

Primary LAND surfaces now use the triangle face normal when the selected
vertex is at world X = 0 and the cell's Y is at least 1, as the engine does.
Stable-leaf parity rose from 97.66 % to 99.36 % (Tamriel from 98.88 % to
99.86 %).

## 2026-12-18 - Decrypted code dump

Added `scripts/dump-decrypted-text.py`. It dumps the decrypted 1.6.1170 code
section from a running game into `captures/private/`, so engine functions no
longer have to be captured one at a time.

## 2026-12-18 - x-edge normal analysis

Recorded a disassembly of the captured surface-query bodies. The x-edge normal
difference does not come from the query's decision code or from its neighbour
fallback. It is now attributed to the edge normal data the engine reads
(Hypothesis).

## 2026-12-17 - Repeat sweep, layer-5 alpha, NGIO task grid

A second native sweep shows that about 9 % of stock leaves differ between
identical runs, so parity is now scored on leaves that agree across both runs.
ATXT layer-5 alpha now stays zero, as the native setter leaves it. The new
`--ngio-task-grid` option ports NGIO's scheduler to choose which leaves exist,
and builds UseLandData child worlds from parent LAND
([ADR-0122](decisions/0122-ngio-task-grid-publication.md)). On stable leaves
the compiler matches 6,587 of 6,747 (97.6 %; Tamriel 98.9 %). The leaf sets
differ by only 62 leaves. See the
[experiment](experiments/engine-reference-sweep.md).

## 2026-12-17 - Engine reference sweep and stock type rule

Added `scripts/run-engine-reference-sweep.sh`, an isolated, restartable
five-master `PrecacheGrass` sweep driven by NGIO-NG 1.6.4 with every key set
explicitly. Added `offline_cgid_corpus_compare`, which compares whole corpora
leaf by leaf with aux-tolerant classes, and `tools/cgid_docs.py`, which splits
multi-document leaves. Added the diagnostic
`--skip-duplicate-destinations`. The assembler now defaults to the stock
engine's one-type-per-shape rule, and `--ngio-extend-grass-count` restores the
NGIO rule ([ADR-0121](decisions/0121-stock-engine-type-duplication-default.md)).
Of the 6,960 leaves both sides wrote as a single document, 6,420 now match the
native corpus (92.2 %; Tamriel 94.0 %). See the
[experiment](experiments/engine-reference-sweep.md).
By default the compiler now writes no leaf for empty cells or for NoGrass
worldspaces. Both were confirmed against the native corpus. The two
`--allow-unverified-*` options still force a file.

---

Entries from 2026-08 to 2026-10: [archive/CHANGELOG-2026-08-to-10.md](archive/CHANGELOG-2026-08-to-10.md).
