# Nexus page draft

**Name:** Ain't That a Blade in the Grass - Dense Distant and Out of Objects
(Nexus allows no commas in a name.)

**Summary:** Denser grass that you can see much farther away, and that no longer
grows through roads, rocks and buildings. Works with your grass mods: it uses
the grass you already have, built for your load order in seconds.

**Description (BBCode):**

```
[size=5][b]Ain't That a Blade in the Grass[/b][/size]
[i]Dense, Distant, and Out of Objects[/i]

[b]Works with your grass mods. It does not replace them.[/b] It takes the grass your load order already has and places it better.

[size=4][b]What it does[/b][/size]
[list]
[*][b]Dense:[/b] up to 10 times as much grass as the game places. 4 times is recommended.
[*][b]Distant:[/b] grass up to 12 cells away instead of 2, and up to 20 if you like.
[*][b]Out of objects:[/b] no more grass through roads, rocks, floors and water troughs, or hidden inside closed buildings.
[*][b]Prebuilt:[/b] the grass is worked out once, before you play. The game loads it instead of making it while you walk.
[*][b]Light:[/b] grass behind hills is not drawn, and there is less of it the farther away it is.
[/list]
Every map with grass is built, the DLC maps included. No ESP, no plugin slot, and nothing is stored in your save.

[size=4][b]Requirements[/b][/size]
[list]
[*]Fallout: New Vegas 1.4.0.525 with the 4 GB patch
[*]xNVSE (tested with 6.4.7)
[*]Mod Organizer 2
[/list]

[size=4][b]Installation[/b][/size]
[list=1]
[*]Close Mod Organizer 2 and unzip the download into its [b]plugins[/b] folder (not through the mod installer).
[*]Start Mod Organizer 2 and open [b]Tools > Offline Grass Compiler (New Vegas)[/b].
[*]Choose your settings and press [b]Build[/b]. It takes a few seconds, then installs and enables the mod for you.
[/list]
[b]Build again whenever you change mods that touch land, grass or objects.[/b]

To uninstall, remove the mod it made. To remove the tool as well, delete [b]offline_grass_compiler[/b] from the plugins folder.

[size=4][b]Performance[/b][/size]
More grass costs frame rate, most of all at high resolutions. Measured at 4K with the frame rate uncapped, at two open places with a lot of grass and [b]6 times[/b] the grass (more than recommended):
[list]
[*]The game's own grass: 6.1 to 6.5 ms a frame
[*]6 times the grass, 10 cells away: 8.1 to 8.4 ms a frame
[/list]
Too slow? Lower the density first, then the distance. The distance is also in [b]GrassCacheFNV.ini[/b] ([b]Cells=[/b]) and can be changed without building again.

[size=4][b]Compatibility[/b][/size]
[list]
[*]Works with mods that add or change grass. Build after installing them.
[*]Grass that is not in the build, such as from a mod you added later, is made by the game as usual.
[*]Tale of Two Wastelands is not supported yet.
[/list]

[size=4][b]Known limits[/b][/size]
[list]
[*]Shrubs made with SpeedTree, and objects without collision, do not keep grass away.
[*]Far away, the game shows simpler land, so distant grass can float or sink a little.
[*]Moved land or objects are not noticed by themselves. Build again.
[/list]

[size=4][b]Something wrong?[/b][/size]
Press [b]Copy log[/b] in the tool and post it here, with [b]GrassCacheFNV.log[/b] (from NVSE\Plugins in your Overwrite folder) if the problem is in game.

[size=4][b]Credits[/b][/size]
[list]
[*]The xNVSE team
[*]No Grass In Objects for Skyrim, for the idea
[*]momusdigital for fnv_decomp
[/list]
Source code: [url=https://github.com/SulfurNitride/Offline-Grass-Compiler]GitHub[/url]
```

**Pictures**, as before and after pairs (all at 6 times the grass; say so):
`objects-road`, `objects-road-long`, `objects-road-curve`, `tower-high`.

**Before publishing**

- Try the button on Windows.
- Push the source, or the GitHub link shows no New Vegas code.
