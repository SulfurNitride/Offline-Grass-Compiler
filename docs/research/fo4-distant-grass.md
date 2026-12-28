# Fallout 4: distant grass

- Status: **Confirmed** in game with 1.11.240 (2026-12-23), 12 cells, a 34-plugin load order.
- Source: the program's code (RVAs of 1.11.240) and runs of `fallout4/plugin`.

## How it works

- The game's reader of grass files (`0x33BBA0`) takes four things from a cell: its interior flag (`+0x40`),
  extra data (`+0x48`), position (`+0x50`) and worldspace (`+0xC8`). Given a stand-in with these, it adds
  the grass of a cell that is not loaded. `0x33BFE0` removes it.
- The distance is `manager + 0x58` and the shader's fade (`0x21CD640`: start and end near, start and
  end far). The game caps it at `uGridsToLoad` cells when it starts and when settings change
  (`0x33C850`), so the plugin sets it again.

## What went wrong first

- **`0x33C5B0` drops all shapes** when the player jumps to a far place, and the manager stays. The remover finds
  a shape by its name, so distant grass left from before was removed from a new shape: a crash. The
  plugin removes its grass before that call.
- F4SE runs tasks on a job thread, while other threads load and remove cells. These share shapes, so the
  plugin works only while no such call runs, and else waits for the next frame.

## Measured

| 1280x720, no frame limit | 5 cells (the game) | 12 cells |
|---|---|---|
| above Sanctuary | 1.67 ms a frame | 1.68 ms |
| cell -14,11 looking south | 2.69 ms | 2.72 ms |
| the same, north | 2.49 ms | 2.61 ms |

Loading one distant cell takes up to 6 ms, mostly under 1; right after a jump to a far place up to 29 ms.

A walk over 12 cell borders, Far Harbor, an interior, jumps between far places, and loading
a save (in place and from far away) ran without a fault.

## Unknown

- Hours of play.
- 1.10.984. The plugin finds its addresses by byte patterns, and does nothing if one is missing.

## Other versions

**Confirmed** by disassembly of 1.10.163, whose `.text` is encrypted on disk: the same functions, with the cell, the
grass manager, a cell's list of objects and extra data `0xA7` laid out as in 1.11.240.
In game with a large mod list, 2026-12-28: distant grass around Sanctuary, 306 distant cells beside 25 loaded, the slowest 12.5 ms. Not longer than a few minutes yet.

| | 1.10.163 | 1.11.240 |
|---|---|---|
| reader | `0x191160` | `0x33BBA0` |
| remover | `0x1915B0` | `0x33BFE0` |
| drops all shapes | `0x191B20` | `0x33C5B0` |
| sets the fade | `0x2825830` | `0x21CD640` |
| `fGrassFadeRange` | `0x36D8B50` | `0x2EDD180` |
| `bAllowLoadGrass` | `0x36D8C28` | `0x2EDD258` |

The older one loads `fGrassFadeRange` and adds `fGrassStartFadeDistance`, the newer one the other way round, so one pattern for both would
take the wrong setting.
