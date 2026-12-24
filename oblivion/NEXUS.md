# Nexus page draft

**Name:** Then Pay With Your Sod - Dense Distant and Out of Objects
(Nexus allows no commas in a name.)

**Summary:** Denser grass you can see much farther away, and no more grass
growing through roads, rocks and buildings. Works with the grass mods you
already have. Optional: better distant land, cities and forests.

**Description (BBCode):**

```
[size=5][b]Then Pay With Your Sod[/b][/size]
[i]Dense, distant, and out of objects.[/i]

Builds better grass for [b]your[/b] load order in seconds, without launching the game. It works with the grass mods you already have and does not replace them.

[size=4][b]Features[/b][/size]
[list]
[*][b]Denser grass:[/b] choose from 1x to 10x. 2x is recommended.
[*][b]Distant grass:[/b] choose how far you see it, up to 20 cells. The default is 12, the game's own is 1.
[*][b]Out of objects:[/b] keeps grass from growing through roads, rocks and buildings.
[*][b]Fast:[/b] all maps, Shivering Isles included, took under 10 seconds on my PC.
[*][b]No ESP:[/b] it does not use a plugin slot.
[/list]

[size=4][b]Optional: a better distance (work in progress)[/b][/size]
Off by default. Tick what you want:
[list]
[*][b]Land:[/b] distant land with its real shape and colours, roads included.
[*][b]Objects:[/b] rocks, ruins and whole cities the game leaves out.
[*][b]Trees:[/b] forests that go on much farther.
[/list]
They work best together and take about 800 MB.
[b]The game can crash while travelling with these on.[/b] Save before fast travel, or use only the grass, which did not crash in the same test.

[size=4][b]Requirements[/b][/size]
[list]
[*]Oblivion 1.2.0.416 (the 2006 game, not Remastered), best with the 4GB patch
[*]xOBSE
[*]Mod Organizer 2
[*]Unofficial Oblivion Patch, only for the optional distance
[/list]

[size=4][b]How to use[/b][/size]
[list=1]
[*]Close MO2 and unzip the download into MO2's own [b]plugins[/b] folder. Do not install it like a normal mod.
[*]Open MO2 and go to [b]Tools > Offline Grass Compiler (Oblivion)[/b].
[*]Pick your settings, then press [b]Build[/b].
[*]Play. The result is added to your mod list and enabled for you.
[/list]
[b]Press Build again after changing mods that affect land, grass or objects.[/b]

To uninstall, remove the mod it made and delete [b]offline_grass_compiler[/b] from MO2's plugins folder.

[size=4][b]Performance[/b][/size]
More grass costs more FPS, especially at 4K. If it runs slowly, tick [b]Fewer plants far away[/b] first, then lower the density or the distance.
If grass is missing or looks wrong, set [b]Instancing=0[/b] in Data\OBSE\Plugins\GrassCacheOB.ini and please report it.

[size=4][b]Early release: expect bugs[/b][/size]
This was tested on [b]Linux[/b] with a small mod list. The Windows version passes its automatic tests on Windows, but nobody has used it in Mod Organizer or in the game there yet, so reports are very welcome. So are reports from big mod lists.

If something goes wrong, press [b]Copy log[/b] in the tool and post it here with your mod list. For problems in game, please add [b]GrassCacheOB.log[/b] from Data\OBSE\Plugins (or your MO2 Overwrite folder).

[size=4][b]Known issues[/b][/size]
[list]
[*]Grass can still grow through tree trunks and objects that have no collision.
[*]Without the optional Land, the game's rough distant land hides some of the distant grass.
[*]Distant city houses look rough up close.
[/list]

[size=4][b]Credits[/b][/size]
[list]
[*]The xOBSE team
[*]The Unofficial Oblivion Patch team
[*]No Grass In Objects for Skyrim, for the idea
[*]The tes4decomp project
[/list]
[url=https://github.com/SulfurNitride/Offline-Grass-Compiler]Source code on GitHub[/url]
```

**Pictures**, as before and after pairs. Distance, everything on (grass 2x, 12 cells):
`imperial-city`, `gold-coast`, `great-forest`, `lake-rumare`. Grass in objects, both at
2x: `ruin-walkway`, `fort-floor`, `ruin-circle`.
