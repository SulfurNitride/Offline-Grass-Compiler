# Start here

For anyone about to read or change the code. What the tool does and how to use
it is in the [README](../README.md); what works today is in
[STATUS](STATUS.md).

## The parts

| Folder | What it is |
|---|---|
| `core/` | What every game shares, C++20: plugins, settings, archives, models, collision. `gamebryo/` is the whole compiler for the games without grass files of their own; `Game.h` lists how they differ. |
| `skyrim/` | Skyrim: `offline_compile_plan` writes `Grass/*.cgid`. In `oracle/`, an SKSE plugin and scripts that record what the real game does; the compiler does not need it. |
| `mo2-plugin/` | The Mod Organizer 2 windows, one per game, that run a compiler and install the result. Python, PyQt6. |
| `vortex-extension/` | The same for Vortex, smaller, in JavaScript. See its [README](../vortex-extension/README.md). |
| `scripts/` | Builds, packaging, and the output lock. |
| `fallout-nv/` | Fallout: New Vegas: compiler, game plugin and research plugin. See its [README](../fallout-nv/README.md). |
| `oblivion/` | Oblivion: compiler, game plugin and research plugin. See its [README](../oblivion/README.md). |
| `fallout4/` | Fallout 4, in progress: the compiler, the game plugin and a research plugin. |
| `docs/` | See the [index](INDEX.md). |

A new game gets its own folder beside `skyrim/`, a line in the top
`CMakeLists.txt`, `scripts/version.sh`, `scripts/package-mo2-plugin.sh`, `scripts/package-vortex-extension.sh` and
`.github/workflows/build.yml`. Move code into `core/` when a second game needs it.

## How a Skyrim build runs

`skyrim/tools/CompilePlan.cpp` parses the options and calls
`CompileRun::Generate()`, then `Summarize()`. `Generate()` in
[`skyrim/src/app/CompileRun.cpp`](../skyrim/src/app/CompileRun.cpp) reads
as the list of stages; each stage has its own file beside it:

1. **Inputs:** read settings, plugins and archives, and resolve the load order.
2. **Records:** the winning grass, texture, worldspace and cell records.
3. **Plan:** one `CellJob` per cell with land.
4. **Schedule:** which cells NGIO would load, and in what order.
5. **Objects:** (object-aware modes) the collision scene and NGIO's settings.
6. **Place:** the grass positions of each cell, in parallel.
7. **Assemble:** each cell's file, in memory.
8. **Write:** check everything first, then write. A cell that cannot be built
   is left out and reported; the others are written.
9. **Summary:** the totals the MO2 plugin and the tests read.

## Where to look

Sources are grouped by job, in `src/<group>` of `core/` or `skyrim/`, with the
headers in `include/ogc/<group>` and the tests in `tests/<group>`:

| Group | Job | Start with |
|---|---|---|
| **`core/`** | | |
| `records` | plugins, load order, winning records | `PluginScanner`, `WinningRecordIndex` |
| `settings` | the game's grass settings | `GrassSettings` |
| `assets` | loose files and BSAs | `AssetProvider` |
| `nif` | mesh and collision data from NIFs | `NifGeometry` |
| `collision` | NGIO's object check, grass cliffs, Improved | `NgioSceneQuery`, `NgioImproved` |
| **`skyrim/`** | | |
| `grass` | the engine's placement: anchors, random numbers, slope, water | `GrassPlacement`, `BaseLandCompiler` |
| `cgid` | the cache file format and writing it | `CgidFile`, `LogicalCgidAssembler` |
| `app` | options, the stages above, events | `CompileRun` |

## Two rules that explain the code

**The output is byte-exact.** Match Vanilla equals the game's own files, and
Linux and Windows builds equal each other. The order of float operations,
odd-looking roundings and the order of random draws are all part of the
result. Do not tidy arithmetic without running the lock.

**Nothing is guessed silently.** A record, mesh or setting the compiler cannot
handle is reported as an event. Comments name the evidence: `ADR 0125` is a
decision, `E-…` an experiment. Decisions up to 0120 are in
[the archive](archive/README.md).

## Build and test

```sh
cmake -S . -B build/linux && cmake --build build/linux -j
(cd build/linux && ctest -j8)
python3 mo2-plugin/tests/test_log_text.py
OGC_BIN=build/linux node --test vortex-extension/tests/build.test.js
```

**The output lock** builds every mode on three load orders and compares
fingerprints of the files and events with `scripts/hash-lock.tsv`:

```sh
scripts/hash-lock.sh                 # Linux, about 1.5 minutes
scripts/build-compiler-windows.sh    # cross-build in docker
scripts/hash-lock.sh --windows       # the same files under Wine, about 3 minutes
```

It needs load orders from the maintainer's machine, so it does not run
elsewhere. Without them, build a load order you have with the old and the new
compiler and compare the two Grass folders (`diff -rq`), once per mode.

A change that should not alter the output must match every row. When a change
should alter it, say so in the changelog with the measured effect, and only
then run `--update`.

**The MO2 plugin's** end-to-end test needs MO2's Python and a real instance;
the command is in [its README](../mo2-plugin/README.md#test).

**Release binaries** come from `scripts/build-compiler-linux.sh` (runs on older
systems) and `scripts/build-compiler-windows.sh`; `scripts/package-mo2-plugin.sh`
and `scripts/package-vortex-extension.sh` make the zips. A local build is not fit for release.

## Adding things

- **An option:** `CompilePlanCli.{h,cpp}` (with its help text and test), then
  the stage that uses it. The MO2 plugin's side is `runner.py`, Vortex' is
  `build.js`.
- **A mode or a rule for objects:** `collision/`, and a row in
  `scripts/hash-lock.sh`.
- **New engine behaviour:** measure it in the game first, with
  `skyrim/oracle/`, and record it as [AGENTS.md](../AGENTS.md) describes.

## Releases

GitHub builds and tests every push (`.github/workflows/build.yml`), also on real
Windows. A tag makes a draft release for one game, with only that game's files:

| Tag | Game | Version in |
|---|---|---|
| `skyrim-v1.2.5` | Skyrim | `skyrim/CMakeLists.txt` |
| `fnv-v1.0.0` | New Vegas | `fallout-nv/compiler/CMakeLists.txt` |

The tag must repeat the version there; the Mod Organizer tool shows its own copy,
in `mo2-plugin/offline_grass_compiler/__init__.py`. Run the output lock first: it
needs game files, so GitHub cannot. Tags before `skyrim-v` are `v1.2.3` and lower.
