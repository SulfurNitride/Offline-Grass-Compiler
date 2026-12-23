# Fallout 4: is distant land and object generation worth making?

- Status: first look, 2026-12-23. No code.
- Source: `Fallout4.esm` 1.11.240 without mods; a [guide](https://themidnightride.moddinglinked.com/lod.html) as read that day.

## What there is

- The guide builds object and terrain LOD with xLODGen, and calls terrain slow. No DynDOLOD for Fallout 4 was
  found, but the search was short.
- **Unknown:** how long xLODGen takes, and how its result looks beside the game's own. Not measured.

## What the game leaves out

**Confirmed:** a base object names its distant models (`MNAM`). Enabled objects of the Commonwealth, by their largest side:

| Size in units | Objects | With a distant model |
|---|---|---|
| 256 to 512 | 228,796 | 26% |
| 512 to 1024 | 102,900 | 35% |
| 1024 to 2048 | 44,519 | 62% |
| over 2048 | 7,002 | 67% |

Of those over 1024 units, by editor name (roughly): 14% of the trees have none, 62% of the rocks and cliffs, 92% of the
road pieces. Merged objects count as having one if a part has. Some need none, such as roads lying on the land.

## Conclusion

**Inference:** the gap is in models, not only in the tool: a generator that uses only `MNAM`
leaves these objects out. Our Oblivion generator already makes models for objects without one.
First step: time xLODGen on a real load order, and compare pictures.
