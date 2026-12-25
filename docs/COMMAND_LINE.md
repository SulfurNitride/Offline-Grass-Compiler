# The command line

The compilers are ordinary programs. They do not need Mod Organizer, Vortex or a
running game. This page has one recipe for each game, then the options most
people want. `--help` lists every option.

| Game | Program | Writes |
|---|---|---|
| Skyrim Special Edition | `offline_compile_plan` | `*.cgid`, loaded by [NGIO](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG) |
| Fallout: New Vegas | `fnv_grass_compiler` | `*.fnvgrass`, loaded by `GrassCacheFNV.dll` |
| Oblivion | `oblivion_grass_compiler` | `*.obgrass`, loaded by `GrassCacheOB.dll` |

Download `OfflineGrassCompiler-<game>-<version>-windows-x64.zip` or
`…-linux-x64.tar.gz` from the
[releases](https://github.com/SulfurNitride/Offline-Grass-Compiler/releases),
unpack it, and open a terminal in that folder.

On Windows the examples below are for PowerShell: start the program with `.\` and
keep each command on one line. Put quotes around every path with a space.

## Which mods it reads

- **The mods are in the game's Data folder** (Vortex, or installed by hand): give
  the game's folder with `--game`. It reads the active plugins in their order, the
  archives, the loose files and the game's INI files. **Deploy in Vortex first.**
- **Mod Organizer 2** keeps mods out of the Data folder, so `--game` alone would
  build the unmodded game. [See below](#mod-organizer-2).

`--game` is newer than Skyrim 1.2.4, New Vegas 1.0.0 and Oblivion 1.0.2. If
`--help` does not list it, get a newer version.

## Skyrim Special Edition

Windows:

    .\offline_compile_plan.exe --mode object-aware --ngio-extend-grass-count --skip-unreadable-grass-models --game "C:\Program Files (x86)\Steam\steamapps\common\Skyrim Special Edition" --generate-grass "C:\GrassOutput\Grass"

Linux (Steam):

    ./offline_compile_plan --mode object-aware --ngio-extend-grass-count \
        --skip-unreadable-grass-models \
        --game "$HOME/.local/share/Steam/steamapps/common/Skyrim Special Edition" \
        --generate-grass "$HOME/GrassOutput/Grass"

The output has to be a **full path that ends in `Grass`**, and the folder above it
(`GrassOutput`) has to exist: make it first. Do not use the `Grass` folder in Data. To
build again, delete the old `Grass` folder first: `--replace-existing` overwrites
files, but leaves old ones that are no longer made.

Then install `Grass` as a mod (the zip or folder has to contain the folder
`Grass`), or copy it into Data. In game, NGIO has to be installed with
`Use-grass-cache = True` in `GrassControl.ini`.

| Mode | Options |
|---|---|
| Match Vanilla | `--mode engine-matching` |
| Match NGIO | `--mode object-aware` |
| Match NGIO with grass cliffs (beta) | `--mode object-aware --ngio-grass-cliffs` |
| Improved (beta) | `--mode object-aware --improved` |

The compiler does not read `GrassControl.ini`. Give what you have changed there:

| In `GrassControl.ini` | Option |
|---|---|
| `Extend-grass-count = True` (NGIO's default) | `--ngio-extend-grass-count` |
| `Grass-cliffs-enabled`, `Grass-cliffs-forms` | `--ngio-grass-cliffs`, `--ngio-grass-cliff-forms LIST` |
| `Ray-cast-enabled = False` | `--mode engine-matching` |
| `Ray-cast-height`, `-depth`, `-width`, `-width-multiplier` | `--ngio-ray-height N`, `-depth`, `-width`, `-width-multiplier` |
| `Ray-cast-collision-layers` | `--ngio-collision-layers "1 2 13 20 31"` |
| `Ray-cast-ignore-forms`, `Ray-cast-ignore-grass-forms` | `--ngio-ignore-forms LIST`, `--ngio-ignore-grass-forms LIST` |
| `Only-pregenerate-world-spaces` | `--only-worldspaces "Tamriel;DLC2SolstheimWorld"` |
| `Skip-pregenerate-world-spaces` | `--skip-worldspaces "DLC2ApocryphaWorld;DLC01Boneyard"` |

To see the names of the worldspaces, run it with `--list-worldspaces` and `--game`
only. Progress is written as one JSON object a line; add `> build.log` to keep it.

## Fallout: New Vegas and Oblivion

Windows:

    .\fnv_grass_compiler.exe --density 4 --game "C:\Program Files (x86)\Steam\steamapps\common\Fallout New Vegas" --out "C:\GrassOutput\Grass"
    .\oblivion_grass_compiler.exe --density 2 --game "C:\Program Files (x86)\Steam\steamapps\common\Oblivion" --out "C:\GrassOutput\Grass"

Linux: the same options, with `./fnv_grass_compiler` and paths such as
`"$HOME/.local/share/Steam/steamapps/common/Fallout New Vegas"`.

The mod to install has the cache **and the plugin that shows it**. The plugin and
its INI are in the Vortex download, in `files`, and in the Mod Organizer one:

    Grass\*.fnvgrass                       Grass\*.obgrass
    NVSE\Plugins\GrassCacheFNV.dll         OBSE\Plugins\GrassCacheOB.dll
    NVSE\Plugins\GrassCacheFNV.ini         OBSE\Plugins\GrassCacheOB.ini

New Vegas needs xNVSE and the 4 GB patch, Oblivion needs xOBSE. How far away grass is
shown is `Cells` in the INI file, not an option of the compiler.

| Option | What it does |
|---|---|
| `--density N` | plants per area; 1 is as the game. Recommended: 4 in New Vegas, 2 in Oblivion |
| `--keep-in-objects` | do not keep grass out of roads, rocks and buildings |
| `--worldspace NAME` | only this one; `--out` then names a file, such as `WastelandNV.fnvgrass` |
| `--lod FOLDER` | also make the distant land, objects and trees (work in progress) |
| `--lod-parts LIST` | of those, only `land`, `objects` or `trees`, with commas |
| `--lod-archive PATH` | New Vegas: pack them into `PATH - Meshes.bsa` and `PATH - Textures.bsa`, less than half the size |
| `--lod-detail`, `--lod-textures` | New Vegas: `high`, `medium` or `low`; `512`, `1024` or `2048`, by itself 1024 and with low detail 512 |

What `--lod` writes belongs in the same mod, beside `Grass`. The archives of `--lod-archive`
go **into** `Grass`, where the game plugin finds them: `--lod C:\GrassOutput --lod-archive C:\GrassOutput\Grass\Distance`.
Files that another mod has loose stay loose, because loose files win over archives. What it needs is in the
pages for [New Vegas](https://github.com/SulfurNitride/Offline-Grass-Compiler/blob/main/fallout-nv/README.md) and [Oblivion](https://github.com/SulfurNitride/Offline-Grass-Compiler/blob/main/oblivion/README.md).

## When `--game` does not find everything

The compiler looks for `plugins.txt` and the INI files where the game keeps them:
`AppData\Local` and `Documents\My Games`, or on Linux the game's Proton folder
(`steamapps/compatdata`). It stops when `plugins.txt` is missing, or when there are
several (Steam and GOG). Then name them:

    --plugins-txt "C:\Users\You\AppData\Local\Skyrim Special Edition GOG\plugins.txt"
    --ini-folder "C:\Users\You\Documents\My Games\Skyrim Special Edition GOG"

It says so when an active plugin is missing from Data, and when it uses the game's
default INI because yours was not found.

## Mod Organizer 2

The [Mod Organizer plugin](https://github.com/SulfurNitride/Offline-Grass-Compiler/blob/main/mo2-plugin/README.md) does all of this with a button.
For the command line, a script writes the plugins and mod folders of a profile into a
file, and `@FILE` or `--arguments FILE` reads it. These need Python and
[the repository](https://github.com/SulfurNitride/Offline-Grass-Compiler):

    python3 scripts/mo2-compile-args.py "/path/to/MO2 instance" "Profile" > inputs.txt
    offline_compile_plan --mode object-aware --generate-grass /full/path/Grass @inputs.txt

    python3 scripts/mo2_inputs.py --instance "/path/to/MO2 instance" --profile "Profile" > inputs.txt
    fnv_grass_compiler --density 4 --out Grass --arguments inputs.txt

The second script is for New Vegas and Oblivion. Starting a compiler from within Mod
Organizer, with `--game`, should also work, as programs started there see the mods in
Data. This has not been tested.

## When something goes wrong

- **`error: …`** is the reason, and nothing or only part was built. The exit code is
  then not 0, for use in scripts.
- **`skipped …`**, or `failed-cells` in Skyrim: some data in the named plugin or mesh
  could not be read. Everything else was built. Please
  [report it](https://github.com/SulfurNitride/Offline-Grass-Compiler/issues) with the log.
- **Grass where a mod moved something:** build again after every change of the load order.
- **Writing is slow on Windows:** see [the README](https://github.com/SulfurNitride/Offline-Grass-Compiler/blob/main/README.md#slow-writing-on-windows).
