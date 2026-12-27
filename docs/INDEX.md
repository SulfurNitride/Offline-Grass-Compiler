# Documentation

| Read | For |
|---|---|
| [START_HERE](START_HERE.md) | how the code is laid out, building, testing |
| [COMMAND_LINE](COMMAND_LINE.md) | using the compilers without a mod manager |
| [STATUS](STATUS.md) | what works, what does not, open questions |
| [ROADMAP](ROADMAP.md) | the next games and their steps |
| [CHANGELOG](CHANGELOG.md) | what changed and when |
| [FINDINGS](FINDINGS.md) | what is known about the game and NGIO, newest first |
| [RESEARCH_LOG](RESEARCH_LOG.md) | how it was found out |
| [decisions/](decisions/) | why the product is built this way (ADR 0121 on) |
| [experiments/](experiments/) | the measurements behind the current modes |
| [archive/](archive/README.md) | everything from before the first working compiler |

Reference, in [research/](research/):

- [The CGID file format](research/cgid-format.md)
- [Oblivion's grass and models](research/oblivion-grass.md), and
  [the cache in game](experiments/E-oblivion-grass-cache.md),
  [land LOD](experiments/E-oblivion-land-lod.md), [object LOD](experiments/E-oblivion-object-lod.md)
- New Vegas' [distant land](experiments/E-fnv-land-lod.md), [objects](experiments/E-fnv-object-lod.md) and [trees](experiments/E-fnv-tree-lod.md), beside xLODGen's
- [Fallout 4 placement](research/fo4-grass-placement.md)
- [Fallout 4 collision](research/fo4-collision.md)
- [Fallout 4's distant view](research/fo4-lod.md), and [how ours compares](experiments/E-fo4-object-lod.md)
- [The compiler's event stream](research/cli-event-schema.md)
- The engine's placement in Skyrim 1.6.1170: [the candidate function](research/grass-function-1.6.1170.md),
  [the grid](research/grass-grid-layout-1.6.1170.md),
  [random numbers](research/grass-rng-1.6.1170.md),
  [land height queries](research/rea-land-coordinate-query.md),
  [object rotation](research/refr-transform-native.md) and
  [addresses](research/runtime-1.6.1170-targets.md)
- [How NGIO calls it](research/ngio-call-path.md)
