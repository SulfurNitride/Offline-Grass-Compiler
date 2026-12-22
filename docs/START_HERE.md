# Start here

For anyone about to read or change the code. What the tool does and how to use
it is in the [README](../README.md); what works today is in
[STATUS](STATUS.md).

## The parts

| Folder | What it is |
|---|---|
| `compiler/` | The product: `offline_compile_plan`, C++20. Plugins, settings and assets in, `Grass/*.cgid` out. |
| `mo2-plugin/` | The Mod Organizer 2 window that runs it and installs the result. Python, PyQt6. |
| `scripts/` | Builds, packaging, and the output lock. |
| `fnv/` | The start of the same for Fallout: New Vegas: compiler, game plugin and research plugin. |
| `research/oracle/` | An SKSE plugin and scripts that record what the real game does. The compiler does not need it. |
| `docs/` | See the [index](INDEX.md). |

## How a build runs

`compiler/tools/CompilePlan.cpp` parses the options and calls
`CompileRun::Generate()`, then `Summarize()`. `Generate()` in
[`compiler/src/app/CompileRun.cpp`](../compiler/src/app/CompileRun.cpp) reads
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

Sources are grouped by job, in `compiler/src/<group>`, with the headers in
`compiler/include/ogc/<group>` and the tests in `compiler/tests/<group>`:

| Group | Job | Start with |
|---|---|---|
| `records` | plugins, load order, winning records | `PluginScanner`, `WinningRecordIndex` |
| `settings` | the game's grass settings | `GrassSettings` |
| `assets` | loose files and BSAs | `AssetProvider` |
| `nif` | mesh and collision data from NIFs | `NifGeometry` |
| `grass` | the engine's placement: anchors, random numbers, slope, water | `GrassPlacement`, `BaseLandCompiler` |
| `collision` | NGIO's object check, grass cliffs, Improved | `NgioSceneQuery`, `NgioImproved` |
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
cmake -S compiler -B build/linux && cmake --build build/linux -j
(cd build/linux && ctest -j8)
python3 mo2-plugin/tests/test_log_text.py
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
makes the zip. A local build is not fit for release.

## Adding things

- **An option:** `CompilePlanCli.{h,cpp}` (with its help text and test), then
  the stage that uses it. The MO2 plugin's side is `runner.py`.
- **A mode or a rule for objects:** `collision/`, and a row in
  `scripts/hash-lock.sh`.
- **New engine behaviour:** measure it in the game first, with
  `research/oracle/`, and record it as [AGENTS.md](../AGENTS.md) describes.
