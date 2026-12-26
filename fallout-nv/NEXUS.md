# Nexus page draft

**Name:** Ain't That a Blade in the Grass - Dense Distant and Out of Objects
(Nexus allows no commas in a name.)

**Summary:** Denser grass you can see much farther away, and no more grass
growing through roads, rocks and buildings. Works with the grass mods you
already have.

**Description (BBCode):**

```
[size=5][b]Ain't That a Blade in the Grass[/b][/size]
[i]Dense, distant, and out of objects.[/i]

Builds better grass for [b]your[/b] load order in seconds, without launching the game. It works with the grass mods you already have and does not replace them.

[size=4][b]Features[/b][/size]
[list]
[*][b]Denser grass:[/b] choose from 1x to 10x. 4x is recommended.
[*][b]Distant grass:[/b] choose how far you see it, up to 20 cells. The default is 12, the game's own is 2.
[*][b]Out of objects:[/b] keeps grass from growing through roads, rocks and buildings.
[*][b]Fast:[/b] all maps, DLC included, took under 5 seconds on my PC.
[*][b]Distant view (optional):[/b] builds distant land, buildings and trees (LOD) from your own mod list, so they match what you see up close.
[*][b]No ESP:[/b] it does not use a plugin slot.
[/list]

[size=4][b]Requirements[/b][/size]
[list]
[*]Fallout: New Vegas 1.4.0.525 with the 4GB patch
[*]xNVSE
[*]Mod Organizer 2
[*]Optional, for the distant view: LOD Fixes
[/list]

[size=4][b]How to use[/b][/size]
[list=1]
[*]Close MO2 and unzip the download into MO2's own [b]plugins[/b] folder. Do not install it like a normal mod.
[*]Open MO2 and go to [b]Tools > Offline Grass Compiler (New Vegas)[/b].
[*]Pick your density and distance, then press [b]Build[/b].
[*]Play. The grass is added to your mod list and enabled for you.
[/list]
[b]Press Build again after changing mods that affect land, grass or objects.[/b]

To uninstall, remove the mod it made and delete [b]offline_grass_compiler[/b] from MO2's plugins folder.

[size=4][b]Distant view[/b][/size]
It is off by default. Tick [b]Build the distant view[/b], pick a quality and press Build. It replaces LOD made with xLODGen or a ready-made LOD pack, so turn those off.
For all maps of my large mod list it took 1.3 GB on Low, 2.1 GB on Medium and 2.8 GB on High.
Distant trees show only if a mod in your list marks them as having LOD. Keep that mod on, and set [b]bUseDistantTrees=1[/b] and [b]fTreeLoadDistance=40000[/b] under [b][nobbc][TerrainManager][/nobbc][/b] in your INI files. The tool tells you if they are missing.

[b]Updating from 1.0.0?[/b] Unzip over the old one and press Build again.

[size=4][b]Performance[/b][/size]
More grass costs more FPS, especially at 4K. Far away, fewer and wider plants are drawn, which hardly shows ([b]Fewer plants far away[/b]). If it still runs slowly, lower the density or the distance.
If grass is missing or looks wrong, set [b]Instancing=0[/b] in Data\NVSE\Plugins\GrassCacheFNV.ini and please report it.

[size=4][b]What was tested[/b][/size]
This was tested on [b]Linux[/b] with the [b]Viva New Vegas[/b] modlist. The Windows version passes its automatic tests on Windows, but nobody has used it in Mod Organizer or in the game there yet, so reports are very welcome.

If something goes wrong, press [b]Copy log[/b] in the tool and post it here with your modlist. For problems in game, please add [b]GrassCacheFNV.log[/b] from NVSE\Plugins in your MO2 Overwrite folder.

[size=4][b]Known issues[/b][/size]
[list]
[*]Grass can still grow through some shrubs and objects that have no collision.
[*]Very distant grass can float or sink slightly.
[*]Tale of Two Wastelands works, but was only tested with one mod list. It needs LOD Fixes for the distant view, and 3.6 GB for all maps on Medium.
[/list]

[size=4][b]Credits[/b][/size]
[list]
[*]The xNVSE team
[*]No Grass In Objects for Skyrim, for the idea
[*]momusdigital for fnv_decomp
[/list]
[url=https://github.com/SulfurNitride/Offline-Grass-Compiler]Source code on GitHub[/url]
```

**Pictures**, as before and after pairs (all at 6 times the grass; say so):
`objects-road`, `objects-road-long`, `objects-road-curve`, `tower-high`.

**Before publishing**

- Try the button on Windows.
- Push the source, or the GitHub link shows no New Vegas code.
