# Fallout 4

In progress. What is planned: [ROADMAP](../docs/ROADMAP.md), section 2.

| Folder | What it is |
|---|---|
| `compiler/` | The placement function, and `fo4_replay`, which checks it against a recording. |
| `oracle/` | A research F4SE plugin for 1.11.240 that records the grass the game makes. Not a mod. |

To record and check:

```sh
scripts/build-fo4-plugins.sh
python3 scripts/run-in-game.py --instance INSTANCE --from PROFILE --steps fallout4/oracle/steps/places.txt --out OUT
build/linux/fo4_replay OUT/grass.bin OUT/random-table.bin OUT/cosine-table.bin PLUGIN...
```

`PLUGIN...` are the masters and plugins that change land, in load order.
