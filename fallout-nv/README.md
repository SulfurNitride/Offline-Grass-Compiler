# Fallout: New Vegas

*Ain't That a Blade in the Grass - Dense, Distant, and Out of Objects*: a grass
cache for New Vegas (1.4.0.525 with the 4 GB patch and xNVSE), built with a Mod
Organizer button ([mo2-plugin](../mo2-plugin/README.md#fallout-new-vegas)).

This is a first release, so expect bugs. It was tested on Linux with the Viva
New Vegas list; the Windows compiler passes its tests on Windows, but the Mod
Organizer button and the game were not tried there. The text of its Nexus
page is [NEXUS.md](NEXUS.md).

| Folder | What it is |
|---|---|
| `compiler/` | Builds a cache file from the plugins, archives and loose files of a load order. Uses `core/`. |
| `plugin/` | `GrassCacheFNV.dll`: gives the game the grass of `Data/Grass/*.fnvgrass`, also on cells that are not loaded. Settings: `GrassCacheFNV.ini`. |
| `oracle/` | `GrassOracleFNV.dll` and a runner: plays steps in the real game unattended and records its grass. Research only. |
| `shared/` | The xNVSE interface. |

## Build and run

    cmake -S . -B build/linux && cmake --build build/linux
    build/linux/fnv_grass_tests
    scripts/build-game-plugins.sh        # needs the fnv-display-tweaks-builder image
    scripts/build-compiler-windows.sh   # -> build/windows/

    scripts/mo2_inputs.py --instance DIR --profile NAME > inputs.txt
    build/linux/fnv_grass_compiler --out Grass \
        --arguments inputs.txt [--density 4]

    scripts/run-in-game.py --instance DIR --from PROFILE --out DIR \
        --steps fallout-nv/oracle/steps/far.txt [--cache Grass/WastelandNV.fnvgrass]

`--lod FOLDER` also makes the distant land, objects and trees, below `FOLDER`: a mod to load after other
distant land, objects and trees. Large object files need the plugin [LOD Fixes](https://github.com/WallSoGB/Fallout-LOD-Fixes)
([objects](../docs/experiments/E-fnv-object-lod.md)); `--lod-parts land,objects,trees` chooses. Trees need a plugin that marks them and two settings ([trees](../docs/experiments/E-fnv-tree-lod.md)). `--lod-detail` is `high`, `medium` (the default) or `low`, for land and objects; `--lod-textures 512` makes it smaller, and `--lod-archive Grass/Distance` packs it ([archives](../docs/experiments/E-fnv-lod-archives.md)). Seen in game, not yet with distant grass ([measured](../docs/experiments/E-fnv-land-lod.md)).

Density 4 is the recommended dense setting: at 4K about 1 ms a frame cheaper than 6.

`run-in-game.py` runs the game on a hidden screen (it needs KWin; else `--visible`), works on a copy of the profile and undoes everything afterwards. The
game needs the 4 GB patch. Steps are one per line: `cmd` (a console command),
`frames`, `ms`, `label`, `replace 1`, `far CELLS SPACING`, `dump`, `exit`.
`dump` writes the game's code: keep it and all captures under
`captures/private/`.

`fnv_capture_check` compares the compiler's reading of the land with a capture.

## Damaged data

A damaged record or archive is skipped and named (`skipped [FILE] WHAT: WHY`);
everything else is built. A plugin that cannot be read at all ends the build.

## Not supported yet

- Cells whose land has no heights get no grass where there is a cache.
- SpeedTree shrubs (`.spt`) and models without collision do not stop grass.
- Distant grass uses the height of the real land, not of the distant land.
- A stale cache is noticed only when a grass type changed, not moved land or
  objects.

Evidence: [grass injection](../docs/experiments/E-fnv-grass-injection.md),
[cache](../docs/experiments/E-fnv-grass-cache.md),
[distant grass](../docs/experiments/E-fnv-distant-grass.md).
