# Roadmap

The order is by how much each game gains. Evidence is in the
[research log](RESEARCH_LOG.md), 2026-12-22.

## 1. Oblivion

No grass files in the engine; collision nearly as in New Vegas.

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
3. Collision reader for `bhkPhysicsSystem` (Havok `hk_2014.1.0-r1`):
   `hknpCompressedMeshShape`, then `hknpConvexPolytopeShape` and
   `hknpDynamicCompoundShape`, then the rarer shapes.
4. Object check. Use the placed references; precombined meshes are not needed.
5. BA2 archives, Mod Organizer button, release.
6. **Settlements:** an F4SE plugin that hides cached grass under what the player
   builds and brings it back when it is scrapped. Only what changed is checked,
   so the rest of the world costs nothing. Needs its own experiment: how to
   change the grass of a loaded cell, and which events report building.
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
