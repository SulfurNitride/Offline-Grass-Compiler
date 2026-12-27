# Offline Grass Compiler for Mod Organizer 2

A Tools-menu plugin that builds Skyrim SE grass caches for the active profile
and installs them as a mod. When Mod Organizer manages Fallout: New Vegas, the
tool is the [New Vegas one](#fallout-new-vegas) instead, for Oblivion [its own](#oblivion), and for
Fallout 4 [one for the distant view](#fallout-4). It works in MO2 on Windows and in Linux builds of
MO2 that load Python plugins (for example Fluorine).

## Install

Build the package with `scripts/package-mo2-plugin.sh`, then unzip
your game's zip (`OfflineGrassCompiler-Skyrim-…`, `-FalloutNV-…`, `-Oblivion-…` or `-Fallout4-…`) into MO2's `plugins` folder, so that
`plugins/offline_grass_compiler/__init__.py` exists. Restart MO2.

## Use

*Tools > Offline Grass Compiler*:

- **Match Vanilla**: the engine's own grass, byte for byte.
- **Match NGIO**: grass kept out of objects, like an NGIO precache. On the
  test load order it matches about 97% of the cells where two game runs
  agree (95% with grass cliffs on).
- **Improved (beta)**: Match NGIO with less clipping (the compiler's
  `--improved`). Grass inside rocks and cliffs is removed wherever they are,
  grass under bridges and overhangs with room above it stays. Its settings:
  - **Clear of objects beside the grass** (default 25%): grass is removed
    when an object beside it comes within this share of the grass's width
    (`--improved-footprint`; 0% turns it off).
  - **Remove grass inside tree trunks** (default on;
    `--improved-no-trunks` when off).
  - **Use the shape of solid objects that have no collision** (default on;
    `--improved-no-visual` when off): driftwood, branch piles and similar
    objects, from their opaque visible mesh.

  Uses NGIO's ray-cast settings (and their override) like Match NGIO; grass
  cliffs are not available with it yet.
- **Extend grass count**: preset from NGIO's `Extend-grass-count` in the
  `GrassControl.ini` MO2 resolves (NGIO's default when there is none).
- **Grass cliffs (beta)** (Match NGIO): preset from NGIO's
  `Grass-cliffs-enabled`. Grass under one of NGIO's cliff objects
  (`Grass-cliffs-forms`) moves up onto the cliff instead of being removed.
  Beta: matches 95% of stable cells; some cells place grass differently
  after a cliff move.
- **Skip grass models the compiler cannot read** (default on): a grass mesh
  the compiler cannot read is left out, as a missing one is, and the log
  names the file, the mod that supplies it and why
  (`--skip-unreadable-grass-models`). Off, the build stops at the first one.
  Please report such files; *Copy log* copies the whole log.
- **Worldspaces**: preset from NGIO's `Only-pregenerate-world-spaces` and
  `Skip-pregenerate-world-spaces`. *Choose…* scans the load order (a few
  seconds) and shows a toggle for each worldspace with grass. *Save* keeps your
  choice in place of NGIO's lists; worldspaces of mods added later are on.
  *Use NGIO's settings* goes back. Every build replaces the whole cache, so a
  worldspace that is off has no cache files.
- **After building**: *Ask* (default), *Pack into a BSA with an ESL plugin*
  or *Keep loose files*. Packing puts the caches into `<mod>.bsa` with an
  empty light plugin `<mod>.esp` that makes the game load it (light plugins
  do not count toward the plugin limit) and enables that plugin. The
  archive is checked against the build before the loose files go; if
  packing fails, the loose files stay. `Grass/` keeps a note and an empty
  marker cache (`OfflineGrassCompilerPackedx0000y0000.cgid`, for a
  worldspace that does not exist) so NGIO does not warn about missing
  caches at the main menu. Needs NGIO's `Only-load-from-cache = true`: NGIO
  2.3 reads caches from an archive only then (tested in game, extended
  grass distance included); with it off, the plugin advises keeping the
  files loose.
  Packing uses [bsa-ba2-tool](https://github.com/SulfurNitride/Rust-BSA-BA2-Handler)
  (MIT, bundled).
- **Enable the mod**: enables the output mod and moves it to top priority.
- **Disable other grass-cache mods**: shown when other active mods supply
  `Grass/*.cgid` files, which would otherwise mix with the new caches.
- **Override NGIO's ray-cast settings** (Match NGIO): shows the height,
  depth, collision layers, width and ignore lists from `GrassControl.ini`.
  Off, the build uses them as NGIO reads them; on, the values typed here. If
  NGIO's ray cast is off, Match NGIO builds Match Vanilla's output, as NGIO
  then checks nothing.

A cell that cannot be built is skipped and the rest is built. A warning then
names the plugins that last changed those cells and asks for the log; the log
lists each reason and record.

The log ends with *Time by step*: each step's time, how many items it
handled, its slowest item and the longest step. On Windows, if *Write files*
takes most of the time, antivirus scanning of each new file is the likely
cause: excluding the MO2 `mods` folder from Windows Defender (*Windows
Security > Virus & threat protection > Manage settings > Exclusions*) speeds
it up. The log says so when writing takes over half the build.

The compiler writes into `<mod>/.ogc-build/` and the result replaces the
mod's `Grass` folder only when the compile succeeds. The plugin only writes
to mods it created (marked in their `meta.ini`). NGIO settings the compiler
does not follow yet (`Ray-cast-texture-forms`, `*_NGIO.ini`
object configs, Super-dense-grass, `Use-grass-cache` off) are listed as
warnings.

## Fallout: New Vegas

*Tools > Offline Grass Compiler (New Vegas)* (beta) builds every map's grass and
installs it with the game plugin that shows it. The game needs xNVSE and the
4 GB patch.

- **Density**: 1x is as much grass as the game has; 4x is recommended.
- **Distant grass**: how many cells away grass is shown (the game's own reach
  is 2). It is written to `NVSE/Plugins/GrassCacheFNV.ini` of the output mod;
  other changes in that file stay.
- **Keep grass out of objects**: roads, rocks, buildings.

**Distant view (LOD)** is one switch, off by default, with a quality: Low, Medium (recommended) or High.
It makes land, buildings, rocks and trees far away from your own mods, in archives beside the grass. For all maps of a large
mod list: Low 1.3 GB, Medium 2.1 GB, High 2.8 GB.

- It needs [LOD Fixes](https://github.com/WallSoGB/Fallout-LOD-Fixes) for buildings and rocks.
- Trees: only those that a plugin marks "Has Tree LOD", as LOD packs do. In the profile's INI files,
  `[TerrainManager]` needs `bUseDistantTrees=1` and `fTreeLoadDistance`, 40000 for example.
- Only some of the parts, or other sizes of the land's textures: [on the command line](../docs/COMMAND_LINE.md).

What another mod has as loose files stays loose here too, because the game prefers those to archives. The window says what is missing. Every build replaces the `Grass`, `Meshes` and `Textures` folders of
the output mod: keep nothing else in them.

Build again after changing mods that touch land, grass or objects. The
`[Grass]` settings of the profile's `Fallout.ini` are used. Limits:
[fallout-nv/README.md](../fallout-nv/README.md#not-supported-yet).

## Oblivion

*Tools > Offline Grass Compiler (Oblivion)* (beta) is the same window. The game
needs xOBSE. Density 2x is recommended; the game's own reach is 1 cell.

**Distant view** is optional, off by default and work in progress. It needs the Unofficial Oblivion
Patch, and about 800 MB for all of it:

- **Land**: the real shape and colours. Without it the game's rough land hides some distant grass.
- **Objects**: rocks, buildings and cities the game leaves out.
- **Trees**: where they really stand, as far as rocks and buildings.

Without Land, some objects and trees float or sink. What is not chosen stays the game's own. Every
build replaces the `Grass`, `DistantLOD`, `Meshes` and `Textures` folders of the output mod: keep
nothing else in them.

## Fallout 4

*Tools > Offline Grass Compiler (Fallout 4)*, in work and not released: builds the distant land,
objects and trees of all maps from the profile's mods, and installs them as the mod “Another
Settlement Needs Your Sod”. It needs no plugin and no LOD mod; the window names those that are on.
Medium takes about 2.3 GB for the Commonwealth. Every build replaces the `Meshes` and `Textures`
folders of the output mod. Grass is not in this window yet.

## Code and tests

`window.py` is what the windows share, `dialog.py` the Skyrim window, `cache_window.py` the one
for New Vegas and Oblivion, whose differences are in `new_vegas.py` and `oblivion.py`; `fallout4.py` has Fallout 4's. `worldspaces.py` is Skyrim's worldspace chooser. `runner.py` builds the
command line and runs the compiler, `log_text.py` words the log, `inputs.py`
reads the profile and NGIO's settings, and `bsa_pack.py` packs the archive.

`python3 mo2-plugin/tests/test_log_text.py` runs anywhere.
`tests/test_plugin.py` drives the window against a mock organizer that reads
a real MO2 instance read-only and creates mods in a scratch folder. Run it
with MO2's Python, for example with Fluorine:

```sh
FB=~/.local/share/fluorine/bin
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH=$FB/qt6plugins \
LD_LIBRARY_PATH=$FB/lib:$FB/python/lib PYTHONHOME=$FB/python PYTHONPATH=$FB/plugins/libs \
$FB/python/bin/python3.12 mo2-plugin/tests/test_plugin.py \
    INSTANCE PROFILE COMPILER SCRATCH [REFERENCE_VANILLA_GRASS]
```

`tests/test_new_vegas.py` does the same for a New Vegas instance, `tests/test_oblivion.py`
for an Oblivion one and `tests/test_fallout4.py` for a Fallout 4 one.
