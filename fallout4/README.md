# Fallout 4

In progress. What is planned: [ROADMAP](../docs/ROADMAP.md), section 2.

| Folder | What it is |
|---|---|
| `plugin/` | `GrassCacheFO4.dll`, for F4SE: shows the grass files, also on [distant cells](../docs/research/fo4-distant-grass.md), and hides those in [what players build](../docs/research/fo4-settlements.md). |
| `compiler/` | `fo4_grass_compiler`, which writes the grass files, and `fo4_replay`, which checks it against a recording. |
| `oracle/` | A research F4SE plugin for 1.11.240 that records the grass the game makes. Not a mod. |

To build grass, with the plugins in load order and the winning asset source first:

```sh
build/linux/fo4_grass_compiler --out DATA --grasses-per-texture GRASSES --loose DATA --ba2 FILE... PLUGIN...
```

`GrassCacheFO4.dll` and its ini go in `Data/F4SE/Plugins`; it makes the game read `Data/Grass`,
and shows that grass farther away too. Build the grass again when the load order changes: the files
hold FormIDs.

To record and check:

```sh
scripts/build-fo4-plugins.sh
python3 scripts/run-in-game.py --instance INSTANCE --from PROFILE --steps fallout4/oracle/steps/places.txt --out OUT
build/linux/fo4_replay OUT Commonwealth GRASSES PLUGIN...
```

`GRASSES` is `iMaxGrassTypesPerTexure` of the recorded game; `PLUGIN...` its whole load order.
