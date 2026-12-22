# Roadmap

The order is by how much each game gains. Evidence is in the
[research log](RESEARCH_LOG.md), 2026-12-22.

## 1. Oblivion

No grass files in the engine; collision nearly as in New Vegas. The engine's
grass code can be read in `surdno/tes4decomp-public` at
`56de3ba927dd75906d71ccd655642c3d5af9066f`
(`src/TESShared/TESTerrainLODManager.cpp:623`, `TESWorldSpace.cpp:955`,
`TESGrass.cpp`), for our game version, 1.2.0.416. It has no licence: read it for
facts, write our own code, copy nothing.

1. Read its plugins (20-byte record headers), BSA v103 and NIF 10.x and 20.0.0.x.
2. Compiler for the base game, then for a modded list.
3. SpeedTree trunks: 20% of outdoor objects are `.spt`, which we cannot read.
4. OBSE plugin that loads the cache, after New Vegas's. Oblivion Remastered is a
   different engine and not covered.

## 2. Fallout 4

The engine has a reader for grass files, off by default.

1. **Does it load them?** [E-fo4-grass-files](experiments/E-fo4-grass-files.md).
   Decides how much game plugin is needed, so it comes first.
2. Match the game's own placement, checked against recordings from the game.
3. Collision reader. The [format](research/fo4-collision.md) is known for 96.6%
   of the objects; left are the NIF node positions, one variant in merged objects,
   and five rare shapes.
4. Object check. Use the placed references; precombined meshes are not needed.
5. BA2 archives, Mod Organizer button, release.
6. **Settlements:** in the same F4SE plugin, so users install one mod.
   - The compiler cannot know where a player will build. It can prepare every
     buildable item's shape, mods included, so that placing one is a lookup: no
     collision check in game, and no work until the player changes something.
     **Confirmed:** in a 76-plugin load order, 2,266 of 2,375 buildable items
     have collision the trial decoder reads fully, 91 more in part.
   - Grass comes back when the item is moved or scrapped.
   - Save files are not read: decided 2026-12-22.
   - Needs an experiment: how to change the grass of a loaded cell. The mod
     Dynamic Grass 2.1.1 shows it can be done, from the workshop's item placed,
     moved and destroyed events. By its own log text it does not filter grass
     loaded from files, so the two would not work together.
7. Grass beyond the loaded cells, as for New Vegas. The game's own fade stops at
   `uGridsToLoad` cells.

An unfinished decompilation, <https://f4decomp.com>, targets 1.10.163. No
published source was found on 2026-12-22. It would help with steps 1, 2 and 6;
nothing waits for it. The Address Library covers 1.10.130 to 1.11.240.

## 3. Tale of Two Wastelands

The New Vegas compiler builds it already (39 maps). To do: show the button for
Mod Organizer's "TTW" game, test in game, say so on the mod page.

## 4. Fallout 3

The New Vegas compiler builds it already (21 maps). To do: the game plugin for
FOSE, and grass in `rockcanyon12` and `rockcanyon19`, two rocks without collision
placed 66,996 times.

## Later

LOD generation, Seasons of Skyrim, cheaper far grass, Improved mode out of beta.
