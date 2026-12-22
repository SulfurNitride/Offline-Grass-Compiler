# Oblivion

`oblivion_grass_compiler` builds a grass cache for Oblivion (2006), with grass
kept out of objects. **It is not usable in game yet:** the OBSE plugin that loads
the files is still to be written. What is planned is in the
[roadmap](../docs/ROADMAP.md).

It works as the [New Vegas](../fallout-nv/README.md) compiler does, with the same
options. How the game differs: [oblivion-grass](../docs/research/oblivion-grass.md).

    scripts/mo2_inputs.py --instance DIR --profile NAME > inputs.txt
    build/linux/oblivion_grass_compiler --out Grass --arguments inputs.txt

| Base game with DLC, Tamriel | Plants | File |
|---|---|---|
| density 1, as the game | 14 million | 157 MB |
| density 4 | 56 million | 581 MB |

Not read: SpeedTree trees, so grass grows through trunks.
