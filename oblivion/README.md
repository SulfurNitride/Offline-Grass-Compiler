# Oblivion

*Then Pay With Your Sod - Dense, Distant, and Out of Objects*: a grass cache for
Oblivion (2006, version 1.2.0.416 with xOBSE), built with a Mod Organizer button
([mo2-plugin](../mo2-plugin/README.md#oblivion)). Optional and work in progress:
distant land, objects and trees.

This is an early release, so expect bugs. It was tested on Linux with one small mod
list ([test](../docs/experiments/E-oblivion-grass-cache.md)); the Windows compiler
passes its tests on Windows, but the Mod Organizer button and the game were not
tried there. The text of its Nexus page is [NEXUS.md](NEXUS.md).

| Folder | What it is |
|---|---|
| `compiler/` | `oblivion_grass_compiler` builds a cache file from a load order. |
| `plugin/` | `GrassCacheOB.dll`: gives the game the grass of `Data/Grass/*.obgrass`, and can show distant trees as far as other distant objects. Settings: `GrassCacheOB.ini`. Both go in `Data/OBSE/Plugins`. |
| `oracle/` | `GrassOracleOB.dll`: plays steps in the real game. Research only. |

The two plugins are `core/include/ogc/gamebryo/GrassPlugin.h` and
`OraclePlugin.h`, shared with New Vegas; `Engine.h` has this game's addresses.

It works as the [New Vegas](../fallout-nv/README.md) compiler does, with the same
options. How the game differs: [oblivion-grass](../docs/research/oblivion-grass.md).

    scripts/mo2_inputs.py --instance DIR --profile NAME > inputs.txt
    build/linux/oblivion_grass_compiler --out Grass --arguments inputs.txt --density 2
    scripts/build-game-plugins.sh
    fallout-nv/oracle/steps/distant.py Tamriel -8 5 3900 WeyeTheWawnetInn > steps.txt
    scripts/run-in-game.py --instance DIR --from PROFILE --steps steps.txt --out DIR \
        --cache Grass/Tamriel.obgrass [--shots]

| Base game with DLC, Tamriel | Plants | File |
|---|---|---|
| density 1, as the game | 14 million | 157 MB |
| density 4 | 56 million | 581 MB |

`--lod FOLDER` also makes what is seen in the distance, below `FOLDER`; `--lod-parts
land,objects,trees` chooses from it. This is work in progress. The land, meshes and textures:
the game's own are above much of the ground and hide distant grass
([measured](../docs/experiments/E-oblivion-land-lod.md)). The objects: the big rocks and
buildings the game leaves out, and trees where they grow ([how](../docs/experiments/E-oblivion-object-lod.md)); for these, build all
worldspaces at once. What is not chosen stays the game's own. Install the folder as a mod
that wins over the Unofficial Oblivion Patch, which is required. Build again when the
load order changes: a mod's worldspace has its position in the load order in the file name.

Density 2 is the recommended setting; 4 is very dense in this game.

Not read: SpeedTree trees, so grass grows through trunks.
