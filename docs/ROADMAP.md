# Roadmap

The order is by how much each game gains. Evidence is in the
[research log](RESEARCH_LOG.md), 2026-12-22.

## 1. Oblivion

The engine makes its grass while playing and has no grass files. As for New
Vegas, a compiler writes the cache and our own game plugin loads it. How the
engine works: [oblivion-grass](research/oblivion-grass.md). There is no vanilla
layout to match, because its random numbers start from the clock.

1. **Done:** plugins, BSA v103, NIF 10.0.1.x to 20.0.0.5.
2. **Done:** the [compiler](../oblivion/README.md), for the base game and a
   modded list.
3. **Done:** the OBSE plugin, with distant grass, seen in game
   ([test](experiments/E-oblivion-grass-cache.md)). Density 2 is the
   recommended setting. To do: a test in a heavily modded list.
4. SpeedTree trunks: 20% of outdoor objects are `.spt`, which we cannot read, so
   grass grows through trees.
5. **Done:** the Mod Organizer window; distant land, objects and trees are optional there.
   To do: a heavily modded list. The hitch at cell borders is [fixed](experiments/E-oblivion-cell-border.md). **Released** as 1.0.0 on 2026-12-23, 1.0.1 to 1.0.3 on 2026-12-24.

Oblivion Remastered is a different engine and not covered.

## 2. Fallout 4

Paused on 2026-12-23, not finished and not released. What is left is under "To do", and items 5 and 7.

The engine has a reader for grass files, off by default.

1. **Done:** it loads and draws them, loose or in a BA2 ([test](experiments/E-fo4-grass-files.md)).
2. **Done:** the [placement](research/fo4-grass-placement.md) is exact for the same random draws.
   The game's draws start from the clock, so there is no vanilla layout to match. The compiler
   around it is done too.
3. **Done:** the [collision](research/fo4-collision.md) reader and the object check, seen in game.
   They use the placed references; precombined meshes are not needed.
4. **Done:** [distant grass](research/fo4-distant-grass.md), in a plugin that also turns the reader on.
   To do: longer play, and the versions 1.10.163 and 1.10.984.
5. The Mod Organizer window, the Windows build, release.
6. **Done:** no grass in [what players build](research/fo4-settlements.md), in the same plugin.
   Tried once in the workshop. To do: a longer try, objects of the game that a player scraps or
   moves, and whether to clear the grass clumps that are objects in precombined meshes.
7. **Distant land, objects and trees:** the game shows ours in the Commonwealth
   ([test](experiments/E-fo4-object-lod.md)). Next: the other maps, the three qualities, the window.

A [decompilation of 1.10.163](https://github.com/momusdigital/f4_decomp/tree/ac7151ed0bb37ac342190af869627c2e9fe00e5a)
is out since 2026-12-23; its authors say nearly all functions match. Its grass code has names: `BGSGrassManager`
(`AddCellGrass`, `RemoveCellGrass`, `Clear`, `UpdateGrassRadius`, `ProcessAttachQueue`), in `src/f4staging/f4blk_14018*`
and `f4blk_14019*`. Use it to check the plugin's structure offsets for 1.10.163 and what we read out of 1.11.240.
**Hypothesis:** the plugin's byte patterns do not fit that version, which was built with Visual C++ 2012; it
then changes nothing. Read it for facts and copy no code: its CC0 covers only what its contributors wrote.
The Address Library covers 1.10.130 to 1.11.240.

## 3. Tale of Two Wastelands

The New Vegas compiler builds it already (39 maps). To do: show the button for
Mod Organizer's "TTW" game, test in game, say so on the mod page.

## 4. Fallout 3

The New Vegas compiler builds it already (21 maps). To do: the game plugin for
FOSE (the addresses known are for 1.7.0.3, the Steam game is 1.7.0.4), and grass in `rockcanyon12` and `rockcanyon19`, two rocks without collision
placed 66,996 times.

Tale of Two Wastelands runs in New Vegas and works with its plugin already; what is left is in
[E-ttw](experiments/E-ttw.md).

## New Vegas LOD

The goal: everything xLODGen does for New Vegas, and better. Objects may need the plugin
[LOD Fixes](https://github.com/WallSoGB/Fallout-LOD-Fixes); the land works without it. In the Mojave of `FalloutNV.esm`,
3,911 of 13,741 objects over 1,000 units have no `_lod.nif`, so xLODGen leaves them out.

1. Ground textures. **Done:** sharper, with the pattern of the ground's own textures. As bright as the near ground, with any mod's noise. Seen in game
2. Ground mesh: a lighter setting, compared with xLODGen. **Done.** Left: closer at xLODGen's size; some 25 MB more memory for objects
3. Objects that have a `_lod.nif`: chosen by the same rules, merged by tile, a segment for each cell. **Done**
4. Their textures in one atlas, from the load order. **Done**
5. Landmarks further away (high priority references), also by size. **Done**
6. No faces below land or water. **Done**
7. Objects without a `_lod.nif`: we make the model. **Done**, with plain colours instead of textures
8. Trees and their atlas. **Done.** They need a plugin that marks them; ours could do that in game
9. Settings, the Mod Organizer window, a warning without LOD Fixes. **Done.** In two archives, less than half the size
10. Trees with branches, and further away. **Done.**
11. **Later:** windmills that turn and signs that shine from afar. We make no `.esp`, and the game's own way needs one:
    [what is known](experiments/E-fnv-object-lod.md#things-that-move-or-shine). Without one, our game plugin would have to do it

Each is compared with xLODGen in game. [Land](experiments/E-fnv-land-lod.md), [objects](experiments/E-fnv-object-lod.md) and [trees](experiments/E-fnv-tree-lod.md) so far.

Its land and objects could be put in the order a graphics card draws fastest, as Fallout 4's are (`OrderForDrawing`): not measured there yet.

## Later

LOD generation (Oblivion's [land](experiments/E-oblivion-land-lod.md) and [objects](experiments/E-oblivion-object-lod.md) are
done, trees too; New Vegas' [land](experiments/E-fnv-land-lod.md) and [objects](experiments/E-fnv-object-lod.md) are built and seen in game), Seasons of Skyrim, cheaper far grass, Improved mode out of beta.
