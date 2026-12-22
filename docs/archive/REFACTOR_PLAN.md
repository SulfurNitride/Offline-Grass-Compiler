# Refactor plan

Written 2026-12-21, after v1.2.0 (`main` at `33568f9`, tag `v1.2.0`).
This is the handoff for the refactor: a new session should be able to start
from this file alone. Update the **Progress** section at the end as steps
land.

## Read first

1. This file.
2. [`AGENTS.md`](../../AGENTS.md): documentation rules (CHANGELOG, RESEARCH_LOG,
   FINDINGS, decisions) and evidence labels.
3. [`README.md`](../../README.md): what the product is and its modes.
4. [ADR 0129](../decisions/0129-refactor-separate-product-and-research.md): the
   decision this plan carries out.

You do not need the rest of `docs/` to do the refactor. It is research
history.

## Goal

Make the shipped product (the compiler and the MO2 plugin) small, sorted and
readable, without changing a single output byte:

- research code moved out of the product into `research/`, still buildable;
- compiler sources grouped into folders by job instead of one flat folder;
- research-only command-line flags and `OGC_*` environment switches
  removed from the shipped compiler;
- the two oversized units (`CompilePlan.cpp`'s `main`,
  `NgioCollisionWorld.cpp`) split into readable pieces;
- docs sorted into current versus archive.

The point is to make it easy to add seasons support and other games next.

**Not in scope:** new features, output changes, or speed work. If something
looks wrong, write it down under *Found during the refactor* and leave it.

## Rules (from the user; not optional)

- **Output must stay byte-identical** in every mode. Every step ends with
  the hash lock passing (see *Verification*). A step that changes a
  fingerprint is wrong, even if the new output looks better.
- **Keep a deterministic CPU path.** No new threading or float behaviour.
- **Measure first, propose before building** anything beyond this plan.
- **Commit on a branch (`refactor`), never push or merge to `main`, never
  publish, without the user's explicit OK.**
- **Ask before launching Skyrim.** The refactor should never need it.
- **Never name the large private modlist** in docs, commits or releases.
  Call it "the 1,135-plugin list" (`large` in the hash lock).
- **Never commit private captures, game files or mod assets.**
  `captures/private/` is ignored; keep it that way.
- **Wine:** send the Windows exe's stdout to a file, never `/dev/null`
  (it hangs). Use bash arrays for option lists: zsh does not split `$var`.
- Small, separately verified commits: one move or one removal per commit,
  each passing the hash lock.

## Current state (measured 2026-12-21)

### Size

The repository tracks about 327,000 lines. Only about 42,000 of them ship
(counted from the linker map of `offline_compile_plan` plus the plugin,
without blank and comment lines):

| Part | Files | Code lines | Ships? |
|---|---:|---:|---|
| Compiler sources linked into `offline_compile_plan` (incl. `CompilePlan.cpp`) | 59 | 35,106 | yes |
| Headers they use | 55 | 6,310 | yes |
| MO2 plugin (`mo2-plugin/offline_grass_compiler/*.py`) | 3 | 916 | yes |
| `offline/src` files **not** linked into the compiler | 16 | ~9,700 | no |
| Other `offline/tools` (scanners, inspectors, benchmarks) | 14 | ~4,500 | 2 ship in release archives* |
| `offline/tests` | 63 | ~32,900 | no (about a third test research code) |
| Top level `src/ tests/ tools/ scripts/` (GrassOracle SKSE plugin and its harness) | ~300 | ~147,000 | no |
| `docs/` | 283 | ~81,000 | no |

\* The release archives also bundle `offline_cgid_inspect` and
`offline_cgid_corpus_compare` (see `dist/` packaging in the v1.1/v1.2
releases), so those two tools stay product.

### Layout problems

- The top-level `src/`, `tests/`, `tools/`, `runtime/`, `config/`,
  `vcpkg.json`, `vcpkg-configuration.json` and the top-level
  `CMakeLists.txt` belong to **GrassOracle**, the in-game SKSE research
  plugin (project `GrassOracle 0.3.77`). They are not the compiler, but
  `src/` at the top suggests they are.
- **Shared build infrastructure, which stays:** `Containerfile` and
  `scripts/build-container.sh` (the `grass-oracle-builder` image both
  release builds use) and `cmake/` (the Windows toolchain and triplets
  `build-offline-windows.sh` uses). The compiler builds with
  `VCPKG_MANIFEST_MODE=OFF`, so it does not use `vcpkg.json`.
- `scripts/` mixes the product scripts with about 35 research harness scripts
  (observers, oracle runners, freeze/thaw recovery). The product scripts are:
  `build-offline-linux.sh`, `build-offline-windows.sh`, `build-container.sh`,
  `package-mo2-plugin.sh`, `mo2-compile-args.py` and `hash-lock.sh`.
- `offline/src` holds 79 files in one flat folder and `offline/include/ogc`
  holds 72. Nothing groups records, NIF, collision, grass and output code.
- `offline/CMakeLists.txt` is 1,437 lines with 68 executables and 68 tests,
  most of them research.
- `docs/INDEX.md` and `docs/STATUS.md` are long research narratives, not
  entry points.

### Research code inside the compiler

**Files compiled into `offline_grass_core` but not linked into the compiler**
(the linker map shows they are used only by research tools and tests):
`LargeReferenceAudit` (1,145 lines), `SetRotationNumericBridge` (870),
`NifNestedCapsulePlacementDiagnostic` (498),
`NifNativeCapsulePlacementDiagnostic` (452), `PrivateOutput` (439),
`LargeReferenceRuntimeCapture` (413), `NativeCapsuleRay` (392),
`NifCollisionReferencePlacementJson` (349), `NativeOwnerRotationBridge` (219),
`LoadOrderScanCli` (186), `LargeReferenceAuditJson` (172), `Json` (91),
`NativeCapsulePlacement` (68), `NifPrimitiveChainOwnerIdentity` (44). Outside
the core library: `F284bBootstrap` (3,569) and `GetLandTextureZydis` (830).
Check each before moving: a research tool may still need it, and the tool
moves with it.

**Linked, but probably reachable only through research flags (Hypothesis,
to check with coverage in step 0):** the older collision pipeline
`CollisionScenePreflight`, `NormalizedCollisionSceneProvider`,
`CollisionAuthoringInventory`, `CollisionBvh`, `CollisionCapsule`,
`CollisionGeometry`, and `SceneRejectionReplay`, plus parts of the
`NifCollision*` chain. The shipped NGIO-based modes use
`NgioCollisionWorld*`, `NgioCollisionRay` and `NgioCollisionSceneQuery`. Some
`NifCollision*` code is shared by both, so decide file by file.

**Command-line flags.** The compiler accepts 48 options. The MO2 plugin and
`mo2-compile-args.py` use only these: `--asset-source`, `--settings-ini`,
`--generate-grass`, `--mode`, `--ngio-extend-grass-count`,
`--ngio-ray-height`, `--ngio-ray-depth`, `--ngio-collision-layers`,
`--ngio-ray-width`, `--ngio-ray-width-multiplier`, `--ngio-ignore-forms`,
`--ngio-ignore-grass-forms`, `--ngio-grass-cliffs`,
`--ngio-grass-cliff-forms`, `--improved`, `--improved-footprint`,
`--improved-no-trunks`, `--improved-no-visual`. Also user-facing (README or
`--help`): `--help`, `--version`, `--threads`, `--replace-existing`,
`--resume-identical`, `--min-grass-size`, `--max-grass-types-per-texture`
(the alias `--max-grass-types-per-texure` is deliberate: it is the
engine's INI spelling), `--texture-pct-threshold`, `--grass-control-ini`.
**Candidates for removal (verify each):**
`--collision-scene-preflight`, `--collision-ray-placement-preflight`,
`--collision-cgid-assembly-preflight`, `--collision-layer-mask`,
`--collision-ray-height`, `--collision-ray-depth`, `--compile-base-land`,
`--replay-ngio-rejections`, `--ngio-check-eval`, `--self-check`,
`--ngio-restart-after`, `--ngio-append-regenerations`,
`--ngio-capsule-radius`, `--ngio-task-grid`, `--skip-duplicate-destinations`,
`--duplicate-land-last-loaded`, `--allow-unverified-*`.
Careful: some of these may be switched on internally by `--mode
object-aware` (for example, `--mode object-aware` refuses to run without the
NGIO task grid). Removing the flag must not remove the behaviour the mode
depends on.

**Environment switches.** 52 distinct `getenv("OGC_…")` research switches:
34 in `tools/CompilePlan.cpp`, 19 in `src/NgioCollisionWorld.cpp`, 4 in
`NgioCollisionWorldBuild.cpp`, 3 in `NifCompressedMeshGeometry.cpp`, 3 in
`SceneRejectionReplay.cpp`, 2 in `NgioCollisionRay.cpp`, and one each in
`BaseLandCompiler.cpp` and `GrassSettings.cpp`. They cover alternative
rotations and ray orders, phantom-object experiments, normal oracles,
dumps, traces and the Improved audit. List them with
`grep -rho 'getenv("OGC_[A-Z0-9_]*' offline/src offline/tools | sort -u`.
With no variable set, every one of them must already be a no-op; that is
what the hash lock proves after each removal. Keep `OGC_SHA256_PORTABLE`
for now: it selects a portable SHA path, not research.
Decide with the user whether to keep `OGC_IMPROVED_AUDIT` as a real
`--audit` option.

**Oversized units.**
- `offline/tools/CompilePlan.cpp`: 5,999 lines, of which `main` is
  **4,815**. It has 18 top-level `if` branches for modes and preflights;
  the largest blocks are grass generation (~580 lines), assembly (~470),
  winner planning (~520) and the summary (~440).
- `offline/src/NgioCollisionWorld.cpp`: 2,555 lines. It mixes BVH building,
  scene queries, grass cliffs (`CreateGrassCliff`, ~340 lines), Improved
  (`EvaluateImproved`), the audit and 19 environment switches.
- `mo2-plugin/offline_grass_compiler/dialog.py`: 866 lines in 1.2.2 (694
  when this plan was written), mixing widgets, settings, process handling,
  log formatting, installing and enabling the result. `bsa_pack.py` (1.2.2,
  BSA + ESL packing through the bundled bsa-ba2-tool) is already separate
  and Qt-free.

### Things that will bite

- **The compiler's CMake reads the top-level research folders.** In
  `offline/CMakeLists.txt` (around lines 25–80), the F284b bootstrap
  takes SHA-256 hashes of files in the top-level `scripts/` and `tools/`
  at configure time. Moving those folders breaks configuring the compiler
  unless F284b moves in the same step or the paths are updated.
- **`offline_f284b_bootstrap_tests` always fails.** It is pinned to a
  particular host (labels `research;pinned-host;inert-namespace`). It
  fails on `main` too. The expected `ctest` result is 67 of 68 passing
  until it moves to research.
- **Integration tests drive the compiler with research flags.**
  `tests/CollisionScenePreflightIntegration.cmake` and similar ones run
  `offline_compile_plan` with preflight flags. They go when the flags go,
  or move with the research code.
- **Release Linux binaries must come from `scripts/build-offline-linux.sh`**
  (glibc 2.38, static libstdc++). The local `build/offline-sep12` binary
  needs glibc 2.43 and must not ship.
- **The gcc `-O1 --coverage` build aborts** with `stack smashing detected`
  in `SampleLandscapeAlphaGrid` (`GrassPlacement.cpp`). The code looks
  correct, and AddressSanitizer plus UBSan builds are clean in all four
  modes. **Unknown** cause, probably that build configuration. For coverage
  use `-O0 --coverage` (not yet tried to completion) or clang's
  `-fprofile-instr-generate -fcoverage-mapping`.
- **Docs cite file paths and line numbers** as evidence (`AGENTS.md` rule
  6). Do not rewrite historical entries after moves. Add one note in
  `docs/FINDINGS.md` and the CHANGELOG mapping old paths to new ones.

## Verification

Run this after every step. The local Linux build:

```sh
cmake --build build/offline-sep12 -j16          # build dir already configured
(cd build/offline-sep12 && ctest -j8)           # expect all pass except offline_f284b_bootstrap_tests
scripts/hash-lock.sh                            # 12 rows, all OK
```

After every step that touches C++, and always before handing back to the user:

```sh
scripts/build-offline-windows.sh                # docker clang-cl cross build, ~15 s incremental
scripts/hash-lock.sh --windows                  # same 12 fingerprints under Wine, ~6 min
```

The MO2 plugin, after any plugin change:

```sh
FB=~/.local/share/fluorine/bin
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH=$FB/qt6plugins \
LD_LIBRARY_PATH=$FB/lib:$FB/python/lib PYTHONHOME=$FB/python PYTHONPATH=$FB/plugins/libs \
OGC_BSA_TOOL=/path/to/bsa-ba2-tool \
$FB/python/bin/python3.12 mo2-plugin/tests/test_plugin.py \
    ~/.local/share/fluorine/Frostbound Frostbound \
    "$PWD/build/offline-sep12/offline_compile_plan" "$PWD/captures/private/plugin-test"
# expect "0 failure(s)"; delete captures/private/plugin-test afterwards.
# OGC_BSA_TOOL runs the BSA tests (without it they are skipped): use the
# bsa-ba2-tool that scripts/package-mo2-plugin.sh downloads into
# dist/mo2-plugin/offline_grass_compiler/bin/. The test's fake MO2 copies
# Fluorine's delays: a new mod and a new plugin are listed only after a
# refresh, so the plugin retries enabling them; keep that.
```

**The hash lock** (`scripts/hash-lock.sh`, expected values in
`scripts/hash-lock.tsv`) builds all four modes on three private load orders
and fingerprints each Grass folder:

- modes: Match Vanilla, Match NGIO, grass cliffs, Improved;
- load orders: `frostbound` (190 plugins), `large` (1,135 plugins),
  `vanilla5` (the five base-game masters).

The argument files live under `captures/private/stage2/` on the user's
machine. The script reports any that are missing. On Linux it takes about
1.5 minutes. Never run `--update` during the refactor: a changed
fingerprint means the step is wrong.

## Target layout

```
compiler/                    the shipped compiler (renamed from offline/)
  CMakeLists.txt             product targets + product tests only
  include/ogc/<group>/...
  src/<group>/...
  tests/<group>/...
  tools/                     CompilePlan (app) + cgid_inspect, cgid_corpus_compare
mo2-plugin/
research/
  oracle/                    GrassOracle SKSE plugin: old top-level CMakeLists.txt,
                             src/, tests/, runtime/, config/, vcpkg*.json
  offline/                   research-only C++ (F284b, audits, probes,
                             benchmarks, scanners) with its own CMakeLists.txt,
                             linking compiler's core library
  scripts/                   harness and observer scripts
  tools/                     Python research tools (old top-level tools/)
  tools/nifly-shape-report/  (already here)
scripts/                     build, build-container, package, hash lock, mo2-compile-args.py
cmake/, Containerfile        shared build toolchain and builder image (unchanged)
docs/                        README-level docs + CHANGELOG/RESEARCH_LOG/FINDINGS
  archive/                   old experiments, decisions, research notes
```

Proposed compiler groups. Adjust after reading the includes; the test is
that the include graph mostly points downward (app → everything; collision
→ nif, records; nif → assets):

| Group | Files (current names) |
|---|---|
| `app` | CompilePlan (tool), CompilePlanCli |
| `records` | PluginScanner, RecordReader, LoadOrder, WinningRecordIndex, EnableStateGraph, BaseObjectRecords, GrassRecords, LandscapeRecords, WorldspaceRecords, PlacedReferenceRecords, PhysicalReferenceIndex, LargeReferenceOccurrences, NativeRefrRotation |
| `settings` | GrassSettings, NgioCollisionConfig, NgioFormList |
| `assets` | AssetProvider, AssetSourceConfig, BsaAssetSource |
| `nif` | NifBlockDirectory, NifSceneGraph, NifGeometry, NifCompressedMeshGeometry, NifCollisionChain, NifCollisionAssetCatalog, NifCollisionAssetSelector, NifCollisionOwnerAttachment, NifCollisionReferencePlacement, NifCollisionCellScene, NifNormalizedOwnerTransformComposition, NgioVisualMesh, GrassGeometryCatalog |
| `grass` | LandscapeSurface, LandscapeGrass, GrassPlacement, GrassRandom, BaseLandCompiler, CompactPlacement, Half |
| `collision` | NgioCollisionWorld, NgioCollisionWorldBuild, NgioCollisionRay, NgioCollisionSceneQuery, NgioTaskSchedule |
| `cgid` | Cgid, CgidFile, CgidOutputRun, GrassCacheFilename, LogicalCgidAssembler, PackedInstance |
| research or delete (decide in step 3) | CollisionScenePreflight, NormalizedCollisionSceneProvider, CollisionAuthoringInventory, CollisionBvh, CollisionCapsule, CollisionGeometry, SceneRejectionReplay |

## Steps

Each step is a series of small commits on the `refactor` branch, each
passing the hash lock.

### Step 0: baseline and coverage map

- Branch `refactor` from `main` (`33568f9`).
- Run the full verification. Record the timings, so later steps can show
  they are not slower.
- Build with coverage (`-O0 --coverage`, or clang source-based coverage)
  into a scratch dir. Run all four modes on `frostbound` and `vanilla5`.
  Record which functions in the linked files never run. This turns the
  "probably research-only" lists above into Confirmed or refuted. Write the
  result to `docs/RESEARCH_LOG.md`.

**Done when:** you have the coverage list, every hash lock row is OK, and
no code has changed.

### Step 1: move research out (moves only, no code changes)

- `git mv` the GrassOracle tree to `research/oracle/`: top-level
  `CMakeLists.txt`, `src/`, `tests/`, `runtime/`, `config/`, `vcpkg.json`,
  `vcpkg-configuration.json`. Leave `Containerfile`, `cmake/` and
  `scripts/build-container.sh` in place, because the release builds use
  them; the oracle build then refers to them by path.
- `git mv` the research scripts to `research/scripts/` and the top-level
  `tools/` to `research/tools/`. Do this in the same commit as fixing the
  F284b paths in `offline/CMakeLists.txt`, or move F284b first.
- Move the research-only C++ (the unlinked file list, F284b, Zydis helper,
  benchmarks, probes, scanners not shipped, and their tests) into
  `research/offline/` with its own `CMakeLists.txt` that links
  `OfflineGrass::Core`. Make it build when asked:
  `cmake -S research/offline -B build/research`.
- Update `README.md` (Building), `docs/STATUS.md` and `docs/INDEX.md` to
  point at the new places. Add one CHANGELOG entry with the old → new
  path map.

**Done when:** the compiler and plugin builds and tests pass, the hash
lock passes on Linux and Windows, `research/offline` and
`research/oracle` still configure, and `offline_f284b_bootstrap_tests` is
no longer in the product's `ctest`.

### Step 2: rename `offline/` to `compiler/` and group the sources

- One `git mv` commit for the rename. Then fix `scripts/build-offline-*.sh`,
  `scripts/package-mo2-plugin.sh` and the docs, and re-create the local
  build dir (`build/offline-sep12` is configured against `offline/`).
- One commit per group: move `src/X.cpp` → `src/<group>/X.cpp` and
  `include/ogc/X.h` → `include/ogc/<group>/X.h`. Rewrite the includes with
  a script (`sed` over `#include "ogc/X.h"`) and move the tests to
  `tests/<group>/`.
- Rename the scripts too: `build-offline-*.sh` → `build-compiler-*.sh`.

**Done when:** each group commit builds on Linux and Windows and passes
the hash lock.

### Step 3: remove research flags and switches

- For each candidate flag above: check the coverage map and the code. If
  the shipped modes never use it, remove the flag, its code path and its
  tests (or move the tests to research when they still matter there). One
  flag, or one tight family such as the three `--collision-*-preflight`,
  per commit.
- For each `OGC_*` switch: remove the `getenv` and keep the default branch
  only. One file per commit.
- Then move or delete the old collision pipeline files that are now
  unreferenced, as the coverage map says.

**Done when:** `offline_compile_plan --help` lists only the product
options, `grep -r 'getenv("OGC_' compiler/` shows only the kept ones, and
the hash lock passes on both platforms.

### Step 4: split the big units

- `CompilePlan.cpp` `main` → `app/` files, one per pipeline stage: inputs
  (scan, resolve, index), plan cells, NGIO schedule and object scene,
  place, assemble, write, summary. Also a small `Events` module for the
  NDJSON output and a `PhaseClock` file. The lambdas capturing everything
  by reference become functions taking a context struct. Do it one stage
  per commit, starting with the write stage, which is the most
  self-contained.
- `NgioCollisionWorld.cpp` → `world` (BVH build), `query` (scene check),
  `cliffs`, `improved`, `audit`.
- Behaviour, thread counts and float operations stay exactly as they are:
  no "while I'm here" fixes.

**Done when:** no function is longer than about 300 lines, there are no
new compiler warnings, the hash lock passes, and timings are within noise
of step 0.

### Step 5: MO2 plugin tidy-up

- Split `dialog.py` into the widgets/layout (`dialog.py`), running the
  compiler and installing the result (`runner.py`, including
  `_decide_pack`, `_install`, `_enable_output`), and log text
  (`log_text.py`: `_phase_lines`, `_missing_model_text`, `_write_tip`).
  Add plain unit tests for the log text functions.
- Keep the settings keys exactly, so users keep their saved settings.

**Done when:** the plugin test shows 0 failures and the dialog looks
unchanged (render it offscreen and compare to a screenshot from before).

### Step 6: docs

- Move `docs/experiments/`, `docs/decisions/` and `docs/research/` entries
  that are historical into `docs/archive/`, and write one
  `docs/archive/README.md` summarising what was established.
- Rewrite `docs/STATUS.md` as a one-page current state, and
  `docs/INDEX.md` as a short map.
- Keep `CHANGELOG.md`, `RESEARCH_LOG.md`, `FINDINGS.md` and `AGENTS.md`.

## Open decisions for the user

Ask before the step that needs the answer:

1. **Step 1:** keep research in this repo under `research/` (this plan's
   default) or in a separate repository?
2. **Step 3:** keep the Improved audit as a real `--audit` option, or
   research only?
3. **Step 3:** keep `--self-check` and `--resume-identical` as user
   options?
4. **Step 2:** is the folder name `compiler/` OK?

## Found during the refactor

Oddities noticed and left alone:

- `--help` still calls `--ngio-grass-cliffs` "research; unverified"; it is beta
  and measured at 95%.
- `complete.estimated_output_bytes` is called exact but is lower than
  `published_bytes` when extended grass count is on (332,781,920 against
  339,607,511 on Frostbound with grass cliffs). **Hypothesis:** it leaves out
  the cells NGIO generates more than once.
- `start.scene_query_mode` says `primary-terrain-only` in object-aware runs
  too.
- `mo2-compile-args.py` takes whichever case variant of a profile INI it lists
  first (`skyrim.ini` or `Skyrim.ini`); the MO2 plugin asks MO2.

Found and fixed, in build files only: CMake said nothing when LZ4 was missing,
and such a build cannot read the game's compressed BSAs. It now warns.

## Outcome (2026-12-21)

All steps are done on the branch `refactor`, from 1.2.2 (`7668cfd`). The text
above is the plan as written and describes the old layout.

Changed from the plan (user decision): finished research was deleted, not
moved; the tag `research-archive-2026-12` keeps it. Step 3 ran before step 2.

- Step 0: a stricter lock (21 rows, events too, a missing row fails). The
  coverage map was not made: the include graph, a linker report of the shipped
  programs and the lock decided what was unused.
- Steps 1 and 2: `compiler/` in groups, `research/oracle/`.
- Step 3: the research options and `OGC_*` switches are gone. `--self-check`
  and `--ngio-restart-after` stayed, `--resume-identical` went, and the
  Improved audit became `--improved-audit FILE`.
- Step 4: `CompilePlan.cpp` is `CompileRun` with a file per stage, and
  `NgioCollisionWorld.cpp` is six files.
- Step 5: `dialog.py`, `runner.py`, `log_text.py`. Installing stayed in
  `dialog.py`, because it reads the window's settings throughout.
- Step 6: this archive, short entry pages, lighter rules in `AGENTS.md`.
