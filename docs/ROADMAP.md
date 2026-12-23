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
   To do: a heavily modded list. The hitch at cell borders is [fixed](experiments/E-oblivion-cell-border.md). **Released** as 1.0.0 on 2026-12-23.

Oblivion Remastered is a different engine and not covered.

## 2. Fallout 4

The engine has a reader for grass files, off by default.

1. **Done:** it loads and draws them ([test](experiments/E-fo4-grass-files.md)).
   To do: from a BA2.
2. **Done:** the [placement](research/fo4-grass-placement.md) is exact for the same random draws.
   The game's draws start from the clock, so there is no vanilla layout to match. To do: the
   compiler around it.
3. Collision reader. The [format](research/fo4-collision.md) is known: 96.6%
   of the objects with collision can be decoded. That does not say it is in the right
   place: the NIF node positions are not applied, and 89% of the models with one body
   are within 10 units of their bounds. Left are those positions, one variant in merged objects,
   and five rare shapes.
4. Object check. Use the placed references; precombined meshes are not needed.
5. BA2 archives, Mod Organizer button, release. Steps 3 and 4 need the archives for
   whole load orders; until then, extracted files.
6. **Settlements:** in the same F4SE plugin, so users install one mod.
   - The compiler cannot know where a player will build. It can prepare every
     buildable item's shape, mods included, so that placing one is a lookup: no
     collision check in game, and no work until the player changes something.
     Measured in a 76-plugin load order, but the
     measurement is not in the research log and has to be repeated: 2,266 of 2,375 buildable items
     have collision the trial decoder reads fully, 91 more in part.
   - Grass comes back when the item is moved or scrapped.
   - Save files are not read: decided 2026-12-22.
   - Needs an experiment: how to change the grass of a loaded cell. The mod
     Dynamic Grass 2.1.1 shows it can be done (evidence not in the research log yet), from the workshop's item placed,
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
FOSE (the addresses known are for 1.7.0.3, the Steam game is 1.7.0.4), and grass in `rockcanyon12` and `rockcanyon19`, two rocks without collision
placed 66,996 times.

## Later

LOD generation (Oblivion's [land](experiments/E-oblivion-land-lod.md) and [objects](experiments/E-oblivion-object-lod.md) are
done, trees too; next other games), Seasons of Skyrim, cheaper far grass, Improved mode out of beta.
