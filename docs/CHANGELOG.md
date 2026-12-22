# Change log

## 2026-12-21 - MO2 plugin split into window, runner and log text

- `dialog.py` (866 lines) is now the window and installing the result (686).
  `runner.py` holds the compiler's command line and process, and
  `log_text.py` the wording of the log, without Qt. The window is built by one
  method per box. Settings keys are unchanged.
- New tests: `mo2-plugin/tests/test_log_text.py` covers the log's wording and
  the command line for each mode; it runs without MO2.
- **Confirmed:** the end-to-end plugin test has 0 failures, and offscreen
  renderings of the window in each mode, with the ray-cast override off and
  on, are identical to the previous version's.

## 2026-12-21 - The compile run is a class with one file per stage

- `compiler/tools/CompilePlan.cpp` was 4,036 lines, most of them one `main`.
  It is now a 40-line `main`; the work is `CompileRun` in
  `compiler/src/app/`, with one file per stage: inputs, records, plan,
  schedule, objects, place, assemble, write, summary. The statements moved
  unchanged and the members keep their old names.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows. A
  `--improved --self-check --improved-audit` run, which the lock does not
  cover, gives the same files, events and audit as before the split.

## 2026-12-21 - New layout: `compiler/`, `research/oracle/`

Nothing in the output changes. Older entries and evidence keep the old paths;
this is the map:

| Before | Now |
|---|---|
| `offline/src/X.cpp`, `offline/include/ogc/X.h` | `compiler/src/<group>/X.cpp`, `compiler/include/ogc/<group>/X.h`; groups: `records`, `settings`, `assets`, `nif`, `grass`, `collision`, `cgid`, `app` |
| `offline/tests/XTests.cpp` | `compiler/tests/<group>/XTests.cpp` |
| `offline/tools/` | `compiler/tools/` |
| top-level `CMakeLists.txt`, `src/`, `tests/`, `config/`, `vcpkg*.json` | `research/oracle/` (the GrassOracle SKSE plugin and the land supplier probe) |
| `scripts/run-engine-*.sh`, `build-mo2-data-overlay.py`, `dump-decrypted-text.py` | `research/oracle/scripts/` |
| `scripts/build.sh` | `research/oracle/build.sh` |
| `tools/*land_supplier*`, `addresslib_lookup.py`, `cgid_docs.py` | `research/oracle/tools/` |
| `tools/*land_texture_selection*` | `compiler/tests/fixtures/` (they generate a test plugin) |
| `scripts/build-offline-linux.sh`, `build-offline-windows.sh` | `scripts/build-compiler-linux.sh`, `build-compiler-windows.sh` |
| `build/offline-sep12`, `build/offline-win`, `build/offline-linux-release` | `build/linux`, `build/windows`, `build/linux-release` |

- `scripts/build-offline.sh` is gone: README has the three CMake commands.
- `scripts/build-container.sh` only makes the builder image;
  `research/oracle/build.sh` builds GrassOracle in it.
- The compiler's build file is a quarter of its length. It finds LZ4 without a
  CMake package, and warns when there is none: such a build refuses the game's
  own compressed BSAs, which used to show only as an error during a run.
- The program names (`offline_compile_plan` and the others) are unchanged.

## 2026-12-21 - Removed NIF and collision code nothing used

- A linker report of the shipped programs showed which files none of them
  reach. Removed: `NgioCollisionConfig` and `NgioCollisionSceneQuery` (the
  first Match NGIO design, replaced by `NgioCollisionWorld`), `NifSceneGraph`,
  and the collision chain and primitive shape decoders.
- `NifCollisionChain` is now `NifCompressedMeshData` and holds the one decoder
  in use, for `bhkCompressedMeshShapeData` blocks. Its tests cover that block:
  every field, every truncated length, and each limit.
- NGIO's default grass cliff list moved to `NgioFormList.h`, and
  `kNifNoReference` to `NifBlockDirectory.h`.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows.

## 2026-12-21 - `--mode` is required; the separate research options are gone

- A build now always takes `--mode`, `--generate-grass` and at least one
  `--asset-source`. Both modes always do what these options turned on one by
  one, so the options are removed: `--ngio-task-grid`,
  `--ngio-append-regenerations`, `--duplicate-land-last-loaded`,
  `--skip-duplicate-destinations`, `--allow-unverified-missing-ltex`.
- Also removed: the runs without generation (`--compile-base-land` and
  planning only), `--allow-unverified-empty-cgid` and
  `--allow-unverified-no-grass-worldspace` (the engine writes no such files),
  `--resume-identical` (never worked with `--mode`) and
  `--ngio-capsule-radius` (the radius is always derived from the first
  check). `--ngio-restart-after` stays: it reproduces a reference sweep in
  which the game restarted.
- The event schema is unchanged; fields only those options filled keep the
  fixed value they had in both modes.
- The publication gate test now runs builds as the plugin does, and also
  covers existing output with and without `--replace-existing`.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows.

## 2026-12-21 - Removed the `OGC_*` research switches

- The compiler no longer reads research environment variables. The branch each
  one took by default is now the only one: NGIO's phantom order for capsule
  and ray hits, Havok's float decoding of compressed mesh chunks, and Havok's
  triangle normal for grass on cliffs (now `HavokTriangleNormal`). The dumps,
  traces, normal oracle and per-launch radius tables are gone with
  `MinimumClearance` and the transposed rotation options. The code is at
  `research-archive-2026-12`.
- Kept: `OGC_SHA256_PORTABLE`, which selects the portable SHA-256.
- **Confirmed:** the output lock matches 21 of 21 on Linux and Windows.

## 2026-12-21 - Improved audit is now an option: `--improved-audit FILE`

- `--improved-audit FILE` (with `--improved`) replaces `OGC_IMPROVED_AUDIT`:
  counts of why grass was kept or removed compared with Match NGIO, and the
  objects that decided it, as JSON. The file is opened before the build
  starts, so a bad path fails at once.
- Removed the Match NGIO half of the audit with its extra scene of object
  boxes, the mesh winding counts and `OGC_IMPROVED_SAMPLES`. Its results are
  in `docs/experiments/E-improved-mode-audit.md`; the code is at
  `research-archive-2026-12`.
- **Confirmed:** counts and objects equal the previous build's on all three
  load orders (90 million checks), and the output lock matches 21 of 21.

## 2026-12-21 - Removed the collision preflights and the old collision pipeline

- Removed command-line options: `--collision-scene-preflight`,
  `--collision-ray-placement-preflight`, `--collision-cgid-assembly-preflight`,
  `--collision-ray-depth`, `--collision-ray-height`, `--collision-layer-mask`,
  `--grass-control-ini` (it only worked with the ray preflight; the MO2 plugin
  passes `--ngio-*` values), `--replay-ngio-rejections` and
  `--ngio-check-eval`.
- Removed the code only they and the research tools reached: the normalized
  collision scene pipeline, the native capsule and rotation candidates, the
  large-reference audit, their benchmarks, probes, tools and tests, and
  `scripts/ngio-raycast-log-to-replay.py`. The code is at
  `research-archive-2026-12`.
- `CompilePlan.cpp` went from 6,037 to about 4,360 lines. The event schema is
  unchanged: the four fields the preflights filled keep their fixed values.

## 2026-12-21 - Removed the finished top-level research sets

- Removed 168 files (89,879 lines) from `src/`, `tests/`, `tools/` and
  `scripts/`: the rotation proofs, large-reference and RNAM snapshots, REFR
  transform, GetLandTexture static analysis, collision capture tools and the
  process/observer harness. Results stay in `docs/FINDINGS.md` and
  `docs/experiments/`; the code is at `research-archive-2026-12`.
- Kept: GrassOracle's grass-loop capture, the engine reference sweep, the
  cell trace, the executable text dump, and the land supplier probe, whose
  native capture never completed (**Unknown:** actual LAND suppliers).
- **Confirmed:** the Linux `offline_compile_plan` is byte for byte the same
  binary; 54 of 54 tests pass; GrassOracle still builds.

## 2026-12-21 - Removed the superseded land-texture probes and F284b

- Removed 111 files: the numbered `LandTextureSelectionProbe` versions with
  their runners, normalizers, fixtures and tests, and the F-284B/loaded-code
  attestation harness (`F284bBootstrap`, schema 8 tools, its observer
  scripts). Their experiment write-ups stay in `docs/experiments/`; the code
  is at the tag `research-archive-2026-12`. Older documents cite these
  paths as they were at that tag.
- Kept: the v3 fixture generator with its two dependencies and parser test,
  because the product test `CompilePlanPublicationGateIntegration.py` builds
  its plugins with it.
- The compiler build no longer needs OpenSSL or hashes research scripts at
  configure time. **Confirmed:** the Linux `offline_compile_plan` is byte
  for byte the same binary as before; 60 of 60 tests pass (the
  host-pinned F-284B test that always failed is gone).

## 2026-12-21 - Refactor started: stricter output lock

- Work happens on the `refactor` branch from 1.2.2 (`7668cfd`). The tag
  `research-archive-2026-12` marks the repository before any removal.
- `scripts/hash-lock.sh` now fails when a load order is missing instead of
  skipping it, checks three more rows per load order (stock grass-type
  limits, changed ray-cast and grass settings, changed Improved options),
  and fingerprints the NDJSON events the MO2 plugin reads. 21 rows; the 12
  earlier fingerprints are unchanged. Rows run in a small pool (81 s).

## 2026-12-21 - Version 1.2.2

- MO2 plugin: pack the cache into a BSA with an ESL plugin, and enabling
  of the output mod under Fluorine, as below. Compiler output unchanged.

## 2026-12-21 - MO2 plugin: pack the cache into a BSA with an ESL plugin

- After a successful build the plugin can pack `Grass/*.cgid` into
  `<mod>.bsa` with an empty light plugin `<mod>.esp` (one TES4 header, ESL
  flag, no records or masters) and enable the plugin. *After building*:
  Ask (default, with *Remember my choice*), Pack, or Keep loose files.
- The packer is bsa-ba2-tool 0.0.4 (MIT), the command-line builds of its
  release, pinned by hash in `scripts/package-mo2-plugin.sh` and bundled
  with its licence. Every archive is verified (file count and decoded
  bytes against the loose build) before the loose files are removed; on
  any failure the loose files stay installed.
- A note file stays in `Grass/` so NGIO does not report missing caches at
  the main menu; the plugin finds a packed mod through it as an existing
  grass-cache mod. A rebuild removes the previous archive and plugin.
  Over 2 GiB the cache splits into `<mod> Part N.bsa` + `.esp` pairs.
  See [the experiment](experiments/E-grass-cache-in-bsa.md).
- Fix (same day, third try): *Enable the mod* did nothing when the plugin
  had just made the mod: Fluorine's `createMod` does not update its mod
  index until a refresh (comment in its `OrganizerCore::createMod`). The
  plugin now enables the mod, its top priority and the packed plugin once
  MO2 lists them (retrying for up to 15 s), and a failed build into a new
  mod removes the folder even when MO2 has not indexed it yet.
- Fix (same day, second in-game try): NGIO 2.3 checks for loose
  `<world>x<X>y<Y>.cgid` files, not a non-empty folder, so the packed mod
  keeps an empty marker `OfflineGrassCompilerPackedx0000y0000.cgid` (a
  worldspace that does not exist; never loaded). With NGIO's
  `Only-load-from-cache` off the plugin asks with a warning (default No),
  even when packing is the remembered choice: NGIO 2.3 then uses only
  loose caches.
- Fix (same day, first in-game try): the plugin was enabled before Fluorine
  listed it ("Plugin not found"); it now waits until the plugin list has
  it (up to 15 s, then says to tick it). A rebuild no longer reads the
  output mod's own empty plugin and archive as inputs.

## 2026-12-21 - Version 1.2.1

- Hotfix release: unreadable grass models (named in the error, skippable)
  and the MO2 plugin's *Copy log* button, as below.

## 2026-12-21 - Unreadable grass models: clearer error, option to skip

- A grass model the compiler cannot read now names the check that failed
  (too few blocks, implausible block count, header cut short), the file
  size and the mod folder or archive that supplied it. Before, the error
  gave only the GRAS FormKey.
- `--skip-unreadable-grass-models` skips such a model like a missing one
  and reports an `unreadable-grass-model` event (`"evidence":"inference"`).
  Without it the build stops, as before. Output is unchanged when every
  model reads.
- MO2 plugin: *Skip grass models the compiler cannot read* (on by default),
  log lines asking for a report with the mod's name, and a *Copy log*
  button. See [the experiment](experiments/E-unreadable-grass-model.md).

## 2026-12-21 - Refactor plan and output lock

- `docs/REFACTOR_PLAN.md`: the handoff for the refactor (inventory of
  research code in the product, target layout, steps, verification, open
  decisions), with [ADR 0129](decisions/0129-refactor-separate-product-and-research.md).
- `scripts/hash-lock.sh` with `scripts/hash-lock.tsv`: builds Match
  Vanilla, Match NGIO, grass cliffs and Improved on three private load
  orders and compares Grass-folder fingerprints. Baseline recorded from
  v1.2.0 on Linux, and matched by the Windows build under Wine.

## 2026-12-21 - Note on slow writing on Windows

- A Windows report (11 plugins, Match Vanilla) spent 12.1 of 16.8 s writing
  files: 8.2 s writing and checking, 3.1 s publishing, one 1–2 KB file
  taking 0.46 s; every other step ran at Linux speed. **Inference:**
  antivirus real-time scanning of each new file. The README and the MO2
  plugin's README suggest excluding the MO2 `mods` folder, and on Windows
  the plugin's log says so when writing takes over half the build.

## 2026-12-20 - Time and slowest item of each step; clearer missing-model note

- The one missing grass model in the base game (Dragonborn.esm names
  `dlc02volcanicashrocks01.nif`, which is in no game archive) is reported as
  harmless; other missing models say the game skips them too and name the
  plugin.
- The log ends with the time of each step: how many items it handled
  (plugins, landscapes, worldspaces, cells, files) and how fast, the slowest
  item, and the longest step. The write step is split into writing and
  checking versus publishing. The compiler's `phase-times` event carries
  the new `items`, `slowest` and `parts` fields; cache output is unchanged
  in every mode on Linux and Windows.

## 2026-12-20 - Faster writing under Wine; version 1.2.0

- Staged cache files are written to one staging folder inside the output
  folder (`.ogc-staging-*`, removed when writing ends), and in create-new
  mode the destination is checked only by the atomic no-replace rename
  (`renameat2 RENAME_NOREPLACE` / `MoveFileExW` without replace), which
  also refuses a destination that appears after staging. Replace mode keeps
  its checks. Under Wine, writing the 1,135-plugin list's 16,066 files: 62.7
  s to 20.5 s (whole run 84 s to 42 s); Frostbound 14.9 s to 5.6 s. Output
  unchanged in every mode on Linux and Windows.
- Version 1.2.0 (compiler and MO2 plugin).

## 2026-12-20 - Same Improved output on Windows and Linux

- A ray through an edge shared by two triangles of one model hit both at
  the same fraction; the kept hit depended on the order the model's tree
  visits its pieces, which `std::nth_element` sets differently in libstdc++
  and the MSVC STL. Equal fractions now go to the lower piece. Improved's
  output changed in 11 of 7,371 Frostbound caches; Match Vanilla, Match NGIO
  and grass cliffs are unchanged. Unit test `RayTiesGoToLowestPiece`.

## 2026-12-20 - MO2 plugin: Improved mode

- The plugin has a third mode, **Improved (beta)**, with its settings:
  footprint share (0-100%, default 25%), tree trunks and objects without
  collision (both on by default). They are remembered per instance. Grass
  cliffs are hidden in Improved (the compiler refuses the combination); the
  ray-cast override applies. With NGIO's ray cast off, Improved still
  checks objects.
- `tests/test_plugin.py` checks that Improved builds with default and
  changed settings equal direct compiler runs and differ from Match NGIO,
  and that the settings are remembered (Frostbound: 0 failures).

## 2026-12-20 - `--improved` visual meshes (#7)

- With `--improved`, models without usable collision add the triangles of
  their solid-looking shapes: lit (`BSLightingShaderProperty`), opaque (no
  alpha blend or test), no decal, no tree animation, no LOD or cloud shader
  type, not skinned. Effect, water and sky shapes and shapes without a
  shader are left out. Closed meshes wound outward (layer 62) count for
  touching the grass and for "inside a solid"; open ones (layer 61: planes,
  LOD terrain sheets) only for touching. Visual instances come after every
  collision instance; Match NGIO output unchanged. `--improved-no-visual`
  leaves them out.
- New `ExtractNgioVisualSolids` (`offline/src/NgioVisualMesh.cpp`),
  `offline_visual_shape_report` (research), the nifly cross-check
  `research/tools/nifly-shape-report`, and `OGC_VISUAL_DUMP=DIR` (research:
  writes the NIFs of models without usable collision).
- `object-scene` event: `visual_models`, `visual_triangles`,
  `visual_instances`, `visual_shapes` (shapes by verdict);
  `object-settings`: `improved_visual`. Audit cause
  `improved/removed-visual-mesh` (by own space, footprint, inside).
- Unit tests `offline_ngio_visual_mesh_tests` and `ImprovedVisualLayers`.

## 2026-12-20 - Faster cache writing

- Cache files are staged in parallel (temporary file written, read back,
  decoded and re-encoded as before) a batch ahead, then published one by one
  in the same order. A failure still stops at the same file; the batch's
  other temporary files are removed. The destination and the output folder
  are now checked at both staging and publishing. Writing 16,066 files on
  the 1,135-plugin list: 2.4 s to 0.8 s. Caches unchanged.
- New `StageEncodedCgidFile` / `CommitStagedCgidFile` and
  `CgidOutputRun::Stage` / `Commit`; unit test `TestStageAndCommit`.

## 2026-12-20 - Phase timers

- `offline_compile_plan` ends with a `phase-times` event: wall time of each
  phase in order, the object scene's background build time, and the total.
  Output caches unchanged.
- The collision preflight integration test drops the `phase-times` event
  (and zeroes `elapsed_seconds`, as before) before comparing two runs.
- `--improved`'s solid-above ray uses `NgioCollisionWorld::NearestRay`:
  the same nearest hit as `CastRay` (unit test `NearestRayMatchesCastRay`),
  skipping objects that begin beyond the best hit. Caches unchanged.

## 2026-12-20 - `--improved` changes 2 and 3: footprint and tree trunks

- `--improved` also removes grass whose footprint (a quarter of its width,
  `--improved-footprint F`) clips an object above the ground, and grass
  inside tree trunks (layer 9; `--improved-no-trunks`). Match NGIO output
  unchanged. Unit test `ImprovedFootprintAndTrunks`.

## 2026-12-20 - `--improved` (Improved mode, change 1)

- New `offline_compile_plan --mode object-aware --improved` (research,
  unpublished; not in the MO2 plugin yet): grass is kept when its own space
  is clear and it is not inside a solid; every object counts. Refuses
  `--ngio-grass-cliffs`. Match NGIO output unchanged.
- Research switch `OGC_IMPROVED_SAMPLES=N`: sampled changed checks with
  vertical mesh slices.
- ADR 0125 amended with the Improved rules; unit test `ImprovedDecision`.

## 2026-12-20 - Improved mode audit (research)

- New research switch `OGC_IMPROVED_AUDIT=FILE` for `--mode object-aware`:
  classifies every NGIO check by what an Improved rule would change, with the
  objects involved, and builds an OBND box scene for references without usable
  collision. Match NGIO output is unchanged (verified on three load orders).
- New experiment `E-improved-mode-audit`; FINDINGS and RESEARCH_LOG updated.

## 2026-12-20 - Seasons of Skyrim reviewed

- RESEARCH_LOG: Seasons of Skyrim swaps grass lists and object models at
  runtime; NGIO's cache has one file per cell, with no season.

## 2026-12-19 - Improved mode's overhead rule decided

- ADR 0125: under bridges, arches and canopies the Improved mode keeps grass
  when there is room for it under the object (no height threshold).

## 2026-12-19 - NGIO confirmed required in game

- Recorded an in-game test: without NGIO, `bAllowLoadGrass=1` does not load
  the compiler's caches (no grass). FINDINGS and RESEARCH_LOG updated.

## 2026-12-19 - v1.1.0

- Compiler version 1.1.0: Match NGIO (`--mode object-aware`) with NGIO's
  settings, grass cliffs (beta), the MO2 plugin, and the lower peak memory
  below. README status updated for both modes.
- **Timing (Frostbound, 16 threads):** Match Vanilla 3.7 s / 1.4 GB, Match
  NGIO with cliffs 4.3 s / 2.2 GB; NGIO-NG's in-game precache of the same
  list (engine run C, two crash restarts) took 13.5 minutes.
- The compiler now exits straight after its final `complete` event instead
  of freeing every allocation first: under Wine, Match NGIO spent minutes
  after finishing in heap teardown. Output is unchanged.
- README shortened; details stay in `docs/`.
- **Verification:** the Linux release build and the Windows build (under
  Wine) are byte-identical to the development build on Frostbound in all
  three modes (Match Vanilla, Match NGIO, Match NGIO with cliffs; 7,371 files
  each). Under Wine each mode takes about 24 s: per-file filesystem calls
  dominate. Portable CTest 66/66.
- All v1.1.0 testing ran on Linux (native build, and the Windows build under
  Wine/Proton); nothing has been run on real Windows yet. The README and the
  release notes say so.

## 2026-12-19 - Lower peak memory between placement and assembly

- Each cell's placement result is packed as soon as the cell is placed
  (`ogc/CompactPlacement.h`: one word buffer per cell, 24-byte batch headers,
  each grass key stored once) and expanded only to assemble that cell. On the
  1,135-plugin test load order peak memory falls from 6.6 to 4.1 GB (Match
  Vanilla) and from 6.9-7.0 to 4.8 GB (Match NGIO, with or without cliffs);
  all 16,066 caches are byte-identical in every mode, and Frostbound and the
  Windows build are unchanged. Unit test `offline_compact_placement_tests`.

## 2026-12-19 - Match NGIO out of beta; large-load-order benchmark

- MO2 plugin: "Match NGIO" is no longer marked beta (about 97% of stable
  cells on the test load order; 95% with grass cliffs, which stay beta).
  README states the measured figures.
- Benchmark on a 1,135-plugin test load order (16 threads): all three modes
  compile all 16,066 caches with no failed files. Match Vanilla 13.5 s,
  Match NGIO 13.5 s, Match NGIO with cliffs 16.3 s; peak memory 6.6-7.0 GB.

## 2026-12-19 - Cliffs mode reaches 95%: Havok body order and float normals

- Match NGIO (grass cliffs): when a capsule touches a cliff and another
  object, the reported body now follows a model of Havok's phantom overlap
  list. Cliff normals are computed as Havok does in float: compressed-mesh
  vertices decoded as Havok decodes them, `rsqrtss` normalization, Havok's
  strip triangle order, and the body rotation from the engine's sin/cos
  through a quaternion. Cliffs mode matches 4,686 of the 4,921 leaves runs
  C and C2 agree on (95.22%, was 92.99%).
- Compressed-mesh chunks now decode in Havok's float arithmetic everywhere
  (`OGC_CMS_HAVOK=0` restores the double path). Cliffs-off output changes
  in 3 Frostbound leaves.
- `offline_cgid_inspect --instances` prints orientation, lighting and height.

## 2026-12-19 - Restart radius from the bottom-left cell

- Match NGIO: with `--ngio-restart-after`, a launch's radius now comes from
  the first check in the bottom-left cell of NGIO's first loaded grid, as
  NGIO does, instead of the centre cell. Cliffs mode now matches 92.99% of
  the leaves two cliffs runs agree on (was 87.3% and 81.8%).

## 2026-12-19 - NGIO grass cliffs (beta); Extend-grass-count run

- Match NGIO: `--ngio-grass-cliffs` and `--ngio-grass-cliff-forms LIST`
  model NGIO-NG's grass cliffs: grass whose capsule check touches a cliff
  object is moved up onto it after NGIO's ray, slope and support-ray tests,
  and checked again ignoring cliffs when they fail. New ray casts against
  the collision scene (`NgioCollisionRay.cpp`: triangles, and GJK for
  convex pieces) with hit normals; unit tests `RayPieces`, `RayWorld`.
  `object-settings` reports `grass_cliffs`, `cliff_forms` and
  `cliff_instances`; `object-aware-summary` reports `cliff_relocations`.
  Output without the flag is unchanged.
- MO2 plugin: "Grass cliffs (beta)" toggle, preset from
  `Grass-cliffs-enabled`, and `Grass-cliffs-forms` among the overridable
  settings.
- Game run C (cliffs on) scored, not yet conclusive
  ([experiment](experiments/ngio-grass-cliffs.md)). Game run E
  (Extend-grass-count on): Match Vanilla matches all 6,561 leaves three
  engine runs agree on.

## 2026-12-19 - NGIO ray-cast settings

- Match NGIO takes NGIO's `[RayCastConfig]` values: `--ngio-ray-height`,
  `--ngio-ray-depth`, `--ngio-ray-width`, `--ngio-ray-width-multiplier`,
  `--ngio-collision-layers`, `--ngio-ignore-forms`,
  `--ngio-ignore-grass-forms`, applied with NGIO-NG's own parsing
  ([ADR 0128](decisions/0128-ngio-ray-cast-settings.md)). A new
  `object-settings` event reports the values and skipped list entries.
  Defaults give the same bytes as before.
- MO2 plugin: reads these from `GrassControl.ini` as NGIO's SimpleIni does,
  shows them in an "Override NGIO's ray-cast settings" section, and builds
  Match Vanilla's output when NGIO's ray cast is off. Warns that
  `Ray-cast-texture-forms`, `*_NGIO.ini` object configs and grass cliffs are
  not applied yet. Plugin test: 22 checks.
- `FormIdResolver::RuntimePlugin`; new `offline_ngio_form_list_tests`.

## 2026-12-19 - MO2 plugin

- New `mo2-plugin/offline_grass_compiler`, a Tools-menu plugin for MO2
  (Windows, and Linux MO2 builds with Python plugins): Match Vanilla or
  Match NGIO, a progress bar, and the result installed into a mod that is
  enabled at top priority. Optionally disables other grass-cache mods. Reads
  NGIO's `Extend-grass-count` and warns about NGIO settings the compiler does
  not follow ([ADR 0127](decisions/0127-mo2-plugin.md)).
- `scripts/package-mo2-plugin.sh` bundles it with the Linux and Windows
  compilers into `dist/OfflineGrassCompiler-MO2.zip`.
- `mo2-plugin/tests/test_plugin.py`: end-to-end test against a read-only mock
  organizer (15 checks, including byte-identical Match Vanilla output).

## 2026-12-19 - Segment-triangle pierce test fixed

- `NgioSegmentTriangleDistanceSquared` decides whether the segment pierces
  the triangle by the signs of three triple products instead of checking the
  computed crossing point against an absolute tolerance, which missed axes
  through large triangles. New unit test `LargeTrianglePierce`.
- Object-aware output is now identical on Linux and Windows (7,371 of 7,371
  Frostbound leaves). Three-run match 96.88% to 97.22%. Stage 1 output
  unchanged.
- Research switches `OGC_NGIO_TRACE_CELL=X,Y` (every check in a cell, hex
  inputs, clearance) and `OGC_NGIO_TRACE_INSTANCE=N`.

## 2026-12-19 - Faster compiles: object-aware 8.0 s to 4.8 s

Frostbound, 16 threads, same output (Frostbound and vanilla Stage 1 leaves
byte-identical; object-aware leaves identical to the previous build):

- The object-aware scene decoded its 5,804 collision models on one thread:
  `NgioWorldBuildOptions::threads` 0 meant one worker, not one per hardware
  thread. Fixed; decode 1.48 s to 0.13 s.
- The object-aware scene is built on a background thread from the moment the
  plugins are scanned, alongside cell planning.
- Plugins are read, indexed and hashed in parallel; events stay in load
  order.
- SHA-256 uses the x86 SHA extensions when the CPU has them (runtime check;
  the portable code stays the fallback, `OGC_SHA256_PORTABLE` forces it).
  Skyrim.esm hashes in 0.10 s instead of 0.62 s. New multi-block test
  vectors; lengths 0-1,100 checked against Python's hashlib.
- Placement summaries (a per-instance FNV-1a digest) are computed in the
  placement workers instead of afterwards; 0.40 s to nothing.
- The research `getenv` switches in the scene build are read once.
- Match Vanilla on Frostbound 5.3 s to 4.2 s; object-aware 8.0 s to 4.8 s.
  The Windows cross-build compiles and gives the same 190 plugin hashes.

## 2026-12-19 - Stage 2: NGIO restarts in object-aware mode

- New repeatable `--ngio-restart-after WORLD:X,Y`: NGIO's game process
  restarted after generating that load centre, and the next process derives
  its own first-check radius. One `object-capsule-radius` event per process.
- Frostbound with the two observed restarts (Tamriel -16,-36 and 14,-36)
  derives 7.425, 10.65 and 8.775, the per-launch fits, and matches 96.88% of
  the 4,424 leaves all three engine runs (A, A2, B1) agree on.
- CLI tests for the option. Stage 1 output unchanged (Frostbound 7,371 and
  vanilla 7,610 leaves byte-identical).

## 2026-12-19 - Stage 2: object-aware derives NGIO's capsule radius

- `--mode object-aware` no longer needs `--ngio-capsule-radius`. Before
  placement it finds NGIO's first check: worlds in reverse WRLD form-array
  order, load centres in schedule order, the centre cell first, then the
  visit's other new cells from the bottom-left row. The radius is reported in
  a new `object-capsule-radius` event (radius, source, deciding cell).
- New `NgioCapsuleRadiusForBounds` (NGIO's formula) and
  `NgioWorldSceneQuery::FirstCandidateRadius`, with unit tests.
- The deferred-placement LAND decode is shared with the pre-pass; Stage 1
  output unchanged (Frostbound 7,371 and vanilla 7,610 leaves byte-identical).
- Frostbound derives 7.425 at DLC2SolstheimWorld(-2,-2), the reference run's
  first-launch radius; leaves of worlds generated wholly in that launch match
  1,306 of 1,319 (99.0%). Vanilla derives 7.95 in the same cell.

## 2026-12-19 - Stage 2: large-reference presence and a GJK fix

- `NgioCollisionWorld` marks large references: every plugin's WRLD RNAM is
  accumulated and an entry counts where its grid cell is the reference's own
  (F-074). Instances also carry `large`.
- Object-aware mode keeps objects outside the visit's 5×5 grid only when
  persistent, or a large reference within 5 cells (`NgioCapsuleSettings`
  `loadCentre`, `gridHalf`, `largeHalf`). `OGC_NGIO_PRESENCE=all` turns it off
  (research).
- Fixed `NgioSegmentHullDistance`: a flat GJK tetrahedron (coplanar or
  near-repeated hull points) was reported as contact. New unit test
  `FlatHullWithRepeatedPoints` fails on the old code.
- Research switches: `OGC_NGIO_PRESENCE`, `OGC_NGIO_LARGE_HALF`,
  `OGC_NGIO_DEPTH`, `OGC_NGIO_HEIGHT`, `OGC_NGIO_ROT`, `OGC_NGIO_DUMP_MODEL`.
  The eval's clearance column now uses the check's launch radius.
- Frostbound: 95.98% of engine-stable leaves match both NGIO runs (was
  91.25%); check accuracy 99.995%. Stage 1 output unchanged (7,371 leaves
  byte-identical).

## 2026-12-19 - Stage 2: object-aware mode and tri-strip collision

- New `offline_compile_plan --mode object-aware` (Match NGIO, research): the
  engine-matching compile plus NGIO's capsule check against `NgioCollisionWorld`,
  through the new `NgioWorldSceneQuery`. The capsule radius is given with
  `--ngio-capsule-radius R` for now; deriving NGIO's first-check radius is not
  wired yet and the mode refuses to run without it. A run reports its checks
  and rejections in an `object-aware-summary` event.
- `NgioCollisionWorld` decodes `bhkNiTriStripsShape` (NiTriStripsData in game
  units). Instances record whether their reference is persistent.
- Frostbound: 91.25% of the 5,073 leaves both engine runs agree on are
  matched (both runs), in about 10 s. Check accuracy 99.965%.
  Stage 1 output unchanged (7,371 leaves byte-identical).

## 2026-12-19 - Stage 2: tolerant collision scene and per-check evaluation

- New `NgioCollisionWorld` (`offline/include/ogc/NgioCollisionWorld.h`): a
  collision scene that places every exterior reference with a model at its
  authored enable state and decodes boxes, spheres, capsules, cylinders,
  convex vertices, list/transform/MOPP wrappers, compressed meshes and packed
  tri-strips. Unsupported shapes and models are counted by type. Capsule
  queries use a 1,024-unit grid and a per-model BVH (ADR-0126).
- `DecodeSkyrimNifBlockDirectory` accepts stream 83 as an option;
  `DecodeSseCompressedMeshDataBlock` is public. The SSE-only decoder is
  unchanged.
- New research option `offline_compile_plan --ngio-check-eval LABELS`, with
  `OGC_NGIO_*` switches for radius, rotation convention, launch radii and
  diagnostics. Unit tests: `offline_ngio_collision_world_tests`.
- Finding: NGIO's capsule keeps its first radius for the whole process.
  Per-check accuracy on 7.75 million engine-stable Frostbound checks: 99.958%.
  ADR-0125 amended. Stage 1 output unchanged (7,371 leaves byte-identical).

## 2026-12-18 - Stage 2: near-cell TES surface for corrupted candidates

- A candidate moved off its LAND by NGIO's reject bug is placed on the LAND of
  a neighbour that the same NGIO visit loaded, with the TES height, the flags-5
  normal and the new `ComposeTesLandscapeColor` (`0x1402AAE30`). Unit tests
  cover the negative-coordinate weights and the no-VCLR white.
- NGIO's schedule is now simulated before placement; jobs carry their load
  centre (`NgioWorldTaskSchedule::firstLoadCenter`).
- The rejection replay falls back to the cell of a sequence's first
  rejection, for runtime-created and child-worldspace cells.
- Replay status lines gain neighbour-surface counters;
  `OGC_NEIGHBOR_SURFACE=0` turns the path off (research).
- Replay agreement on engine-stable Frostbound leaves: 99.8% for both runs.
  Stage 1 output is unchanged (Frostbound 7,371 and vanilla 7,610 leaves
  byte-identical).

## 2026-12-18 - Stage 2: engine loop register model and NGIO replay oracle

- The base-LAND candidate loop now runs through `GrassEngineLoopState`, a
  register-level model of ID 15381's loop that includes NGIO-NG 1.6.4's reject
  bug (stale `xmm7`/`xmm8`/`xmm11`, leftover `edx`). With no rejects it is
  byte-identical to stage 1 (Frostbound 7,371, vanilla 7,610 leaves; unit test
  against `EvaluateGrassCandidate2D`).
- New research option `offline_compile_plan --replay-ngio-rejections FILE`
  and `scripts/ngio-raycast-log-to-replay.py`: replay the rejections an NGIO
  run logged, per worldspace pass and cell. `OGC_REPLAY_STATUS_FILE`,
  `OGC_REPLAY_CHECKS_FILE`, `OGC_REPLAY_DUMP_CELL` and `OGC_TRACE_CELL` print
  research detail. Two runs' check dumps give 7.5 million accepted and 466,403
  rejected checks that both runs agree on, for scoring the collision model.
- `offline_cgid_inspect --instances` lists each instance's block coordinates.
- GrassOracle: `GRASS_ORACLE_SKIP_SEAM=1` leaves `0x140203E74` to NGIO and adds
  a row-advance hook at `0x140203D1E`. The position-draw log now includes the loop
  registers.
- Two engine ray-cast runs (A, A2): engine-to-engine agreement is 68.8%; the
  replay matches 96.2–96.3% of the leaves the runs agree on. ADR-0125 amended
  with how Match NGIO is measured.
- Dates of the stage 2 audit entries corrected to 2026-12-18.

## 2026-12-18 - Stage 2 started

- New branch `stage2-object-aware`. Recorded the mode plan in
  [ADR-0125](decisions/0125-stage2-object-aware-modes.md): Match Vanilla
  (`engine-matching`), Match NGIO (`object-aware`, 95–99% target), and an
  improved variant built last.
- `scripts/run-engine-reference-sweep.sh` accepts `OGC_SWEEP_RAYCAST_CONFIG`,
  a file of `[RayCastConfig]` lines for the generated GrassControl.ini. The
  default is unchanged (ray cast and cliffs off).
- New experiment [E-ngio-raycast-reference](experiments/E-ngio-raycast-reference.md):
  NGIO 1.6.4 source pin, ray-cast source behaviour, and the Frostbound
  ray-cast engine reference runs.

## 2026-12-18 - Fix: engine-matching wrote nothing on stock load orders

- `--mode engine-matching` now also sets `--allow-unverified-missing-ltex`.
  Skyrim.esm's 37 zero-type CWTestHold LAND records link the absent LTEX
  `skyrim.esm:000844`; that gate failed them, which blocked publication of
  every cell. The README command for v1.0.1 therefore wrote no files on
  vanilla or Frostbound. The engine leaves these cells empty, and with the
  opt-in they are omitted.
- **Verification:** vanilla (7,610 leaves) is byte-identical to the verified
  candidate `20261217-candidate-resolver`; Frostbound gives the 7,371 leaves
  of the stage 1 runs. Portable CTest 63/63.

## 2026-12-18 - v1.0.1

- Compiler version 1.0.1, with the three engine-verified fixes below: LE grass
  models, grass types whose model is missing, and LAND without height data.
- `scripts/build-offline-linux.sh` makes the Linux release build (zlib, lz4
  and OpenSSL libcrypto linked statically; needs glibc 2.38).
- **Verification:** the Linux binary is byte-identical to the verified
  Frostbound (7,371 leaves) and vanilla (7,610 leaves) candidates; the Windows
  binary, run under Wine, is byte-identical on Frostbound.

## 2026-12-18 - LAND without height data

- LAND records with grass textures but no height data (DATA bit `0x1` clear,
  no VHGT/VNML/VCLR) are placed on a flat surface at the worldspace default
  land height, as the engine does
  ([experiment](experiments/E-missing-height-land.md)). Previously only four
  pinned Soul Cairn records were handled.
- New `missing-height-land-worldspace` and `missing-height-land` events.
- `scripts/run-engine-cell-trace.sh` accepts `OGC_CELL_TRACE_WORLD`.
- Frostbound and vanilla output are byte-identical to before.

## 2026-12-18 - Missing grass models

- A grass record whose model is in no asset source no longer stops the
  compile. The parameter is skipped as the engine does, and a
  `missing-grass-model` event names the record and model path
  ([experiment](experiments/E-missing-grass-model.md)).
- Frostbound output is byte-identical to before; it has two such records,
  neither used by any cell.

## 2026-12-18 - LE grass models

- Grass models in the Skyrim LE NIF format (stream 83, `NiTriShape` or
  `BSLODTriShape` with `NiTriShapeData`) are now supported, using counts
  verified against the engine
  ([experiment](experiments/E-LE-grass-geometry-counts.md)).
- `BSLeafAnimNode` is accepted as a grass model root.
- GrassOracle logs each grass shape's type and counts (hook at `0x2047E3`).
- Frostbound and vanilla output are byte-identical to before.



## 2026-12-18 - v1.0.0

- First release: Engine Matching mode for Windows and Linux x64.
- The README is now a short description; the previous README moved to
  `docs/RESEARCH_HISTORY.md`.
- License: GPL-3.0.
- Compiler version 1.0.0.
- `scripts/mo2-compile-args.py` prints one argument per line by default (for
  `@FILE`); `--json` keeps the JSON list.
- **Linux build:** made in the Ubuntu 24.04 builder image, with zlib and lz4
  from vcpkg and libstdc++ linked statically. It needs glibc 2.38.
- **Verification:** both release binaries are byte-identical to the verified
  Frostbound candidate (7,371 leaves). The Windows binary was run under Wine.
  The Linux binary is also byte-identical to the vanilla candidate (7,610
  leaves).

## 2026-12-18 - Windows build

- `scripts/build-offline-windows.sh` cross-builds `offline_compile_plan.exe`,
  `offline_cgid_corpus_compare.exe` and `offline_cgid_inspect.exe` for
  Windows x64 ([ADR 0124](decisions/0124-windows-build-and-response-files.md)).
- `@FILE` response files, needed because Windows limits a command line to
  32,767 characters.
- An embedded UTF-8 manifest on Windows.
- The output-directory check accepts a junction above the `Grass` directory.
- Portability fixes: two unused constants removed and a missing `<stdexcept>`
  include added.
- **Result:** under Wine, the Windows build's Frostbound output is
  byte-identical to the Linux output.

## 2026-12-18 - Large load-order compile test (1,135 plugins)

- New `scripts/mo2-compile-args.py INSTANCE PROFILE` prints
  `offline_compile_plan` inputs for an MO2 profile without building a symlink
  view. It reads only the top level of each source folder, which takes 0.2 s
  for a 1,135-plugin load order. On Frostbound it produces the same plugin list and the
  same grass output as the hand-built command.
- `FormIdResolver::ResolveReference` takes an `OutOfRangeMasterPolicy`.
  `offline_compile_plan` uses `resolveToSource`: a reference whose master
  index is past the plugin's masters resolves to the plugin itself, as record
  FormIDs already did. Each plugin's count is reported in an
  `out-of-range-master-references` event. Research tools keep the strict
  default.
- A WRLD parent that cannot be resolved is reported
  (`worldspace-parent-unresolved`) and ignored when its PNAM flags are 0; it
  is still fatal otherwise.
- **Result:** the 1,135-plugin load order reaches grass-geometry resolution in 10.8 s and
  then stops on Folkvangr's LE-format (stream 83) grass NIFs. The compiler
  supports only SSE stream 100 (see FINDINGS).

## 2026-12-18 - Compile in parallel, place each cell once

- `offline_compile_plan` places each cell's grass once instead of three times,
  and runs placement, assembly and the NGIO schedule simulation on every
  hardware thread ([ADR 0123](decisions/0123-single-placement-parallel-cells.md)).
- New options: `--threads N` and `--self-check` (the old
  recompute-and-compare path).
- **Frostbound:** 23.7 s → 4.9 s, with identical output on 7,371 leaves.
- **Vanilla:** 5.3 s, with identical output on 7,610 leaves.

## 2026-12-18 - Engine Matching mode

- `offline_compile_plan --mode engine-matching` sets `--ngio-task-grid`,
  `--ngio-append-regenerations`, `--duplicate-land-last-loaded` and
  `--skip-duplicate-destinations`, the flags the engine-parity results were
  measured with. A Frostbound rerun through the mode (23.4 s) is identical to
  the verified candidate on all 7,371 files.

## 2026-12-18 - Engine-side cell trace

- GrassOracle Stage 1 instrumentation gains four environment variables: a
  fixture cell, a hooks-only mode for NGIO runs, a seed filter and a log
  limit.
- New `scripts/run-engine-cell-trace.sh` traces one Tamriel cell, through the
  fixture or through NGIO resumed from a given `PrecacheGrass.txt`.
- **Result:** Tamriel (13,23) is engine run variation, not a compiler
  difference. With three engine runs, every stable Frostbound leaf matches.

## 2026-12-18 - Frostbound engine parity

- `run-engine-reference-sweep.sh`:
  - deletes every case variant of `Plugins.txt` before writing it;
  - copies extra SKSE plugin folders from `OGC_SWEEP_EXTRA_SKSE`;
  - hashes every loaded DLL;
  - restarts as soon as a crash log appears.
- `build-mo2-data-overlay.py` gains `--exclude-interface`,
  `--exclude-mod-assets` (keeps the plugins) and `--exclude-mod`.
- **Frostbound result:** 6,745 of 6,746 stable single-document leaves match,
  every multi-document leaf matches at least one engine run, and the leaf set
  is exact (7,371).

## 2026-12-18 - Frostbound compiles: FormID master indexes, lenient BSA names, MO2 view

- **File FormIDs:** these now resolve against one combined master list (MAST
  order, then the plugin itself), whatever the light (ESL) status. The earlier
  separated light-master lists failed on `Merethic Grasslands.esp`, a light
  plugin with four full masters, and would have misresolved any plugin with a
  light master. Runtime FormID encoding (`0xFE`) is unchanged.
- **BSA reader:** accepts unused trailing bytes in the file-name block, as the
  engine does (Frostbound `UHDAP - MusicHQ.bsa`).
- **Soul Cairn missing-VHGT initializer:** still applies when a later plugin
  overrides the CELL or WRLD. The LAND must still be Dawnguard's, and the WRLD
  values are still checked.
- **New `scripts/build-mo2-data-overlay.py`:** builds a symlink view of an MO2
  profile's Data folder, with its load order and loose-mesh sources.
- **`run-engine-reference-sweep.sh`:** accepts `OGC_SWEEP_DATA_VIEW`,
  `OGC_SWEEP_CCC` and `OGC_SWEEP_EXTRA_INI`.
- **Result:** the Frostbound profile (190 plugins) compiles in about 24 s, to
  7,371 leaves. Five-master output is byte-identical to before.

## 2026-12-18 - Fixed Dimensions grid, regenerated documents, duplicate LAND

- **`--ngio-task-grid`:** Fixed Dimensions worlds (WRLD DATA `0x40`) now
  load the uGridsToLoad square around `WCTR`. After the first visit, the cells
  of that square count as existing for NGIO's cell lookup. The simulator now
  reproduces every NGIO-logged centre, in order, for all 49 worldspaces.
- **New `--ngio-append-regenerations`:** writes one document per generation
  of a cell, back to back, as the engine's appending writer does.
- **New `--duplicate-land-last-loaded`:** keeps the LAND from the
  latest-loaded plugin when two LANDs map to one leaf.
- **WRLD decoding:** now reads `WCTR`.
- **`CgidOutputRun::Publish` and `WriteCgidFileAtomically`:** accept a
  document count.
- **Result:** with all three options, the leaf set equals the engine's
  (7,610, with nothing missing or extra). Every leaf on which the two engine
  runs agree matches: 6,748 single-document and 169 multi-document leaves.

## 2026-12-18 - Engine corner-weight order for grass density samples

`SampleGrassDensity` now weights the 3x3 density corners the way the engine
does at `0x203A66-0x203B22`, instead of using `std::lerp`. The order is
`(1 - fx) * a + b * fx` per row, then `row0 * (1 - fy) + row1 * fy`.
Stable-leaf parity is now 6,747 / 6,747 (100 %), and Tamriel is
5,078 / 5,078.

## 2026-12-18 - Child-world default water for absent child CELLs

Under `--ngio-task-grid`, a parent-LAND clone with no child CELL now uses the
child world's default water, following UseWaterData, instead of the parent
CELL's water level. Stable-leaf parity is now 6,744 / 6,747 (99.96 %).

## 2026-12-18 - Engine float order for candidate grid positions

Candidate sample centres now use the engine's order:
- X is `(h + h) × (i + 0.5)`;
- Y is `2 × ((j + 0.5) × h)`;
- the patch base is added before the jitter.

The previous `i × cw + h` rounded differently for non-power-of-two widths and
moved some stored half-floats by one unit, mostly next to the negative axes.
Stable-leaf parity is now 6,727 / 6,747 (99.70 %), and Tamriel is
5,076 / 5,078.

## 2026-12-18 - Engine face-normal branch at world X = 0

Primary LAND surfaces now use the triangle face normal when the selected
vertex is at world X = 0 and the cell's Y is at least 1, as the engine does.
Stable-leaf parity rose from 97.66 % to 99.36 % (Tamriel from 98.88 % to
99.86 %).

## 2026-12-18 - Decrypted code dump

Added `scripts/dump-decrypted-text.py`. It dumps the decrypted 1.6.1170 code
section from a running game into `captures/private/`, so engine functions no
longer have to be captured one at a time.

## 2026-12-18 - x-edge normal analysis

Recorded a disassembly of the captured surface-query bodies. The x-edge normal
difference does not come from the query's decision code or from its neighbour
fallback. It is now attributed to the edge normal data the engine reads
(Hypothesis).

## 2026-12-17 - Repeat sweep, layer-5 alpha, NGIO task grid

A second native sweep shows that about 9 % of stock leaves differ between
identical runs, so parity is now scored on leaves that agree across both runs.
ATXT layer-5 alpha now stays zero, as the native setter leaves it. The new
`--ngio-task-grid` option ports NGIO's scheduler to choose which leaves exist,
and builds UseLandData child worlds from parent LAND
([ADR-0122](decisions/0122-ngio-task-grid-publication.md)). On stable leaves
the compiler matches 6,587 of 6,747 (97.6 %; Tamriel 98.9 %). The leaf sets
differ by only 62 leaves. See the
[experiment](experiments/engine-reference-sweep.md).

## 2026-12-17 - Engine reference sweep and stock type rule

Added `scripts/run-engine-reference-sweep.sh`, an isolated, restartable
five-master `PrecacheGrass` sweep driven by NGIO-NG 1.6.4 with every key set
explicitly. Added `offline_cgid_corpus_compare`, which compares whole corpora
leaf by leaf with aux-tolerant classes, and `tools/cgid_docs.py`, which splits
multi-document leaves. Added the diagnostic
`--skip-duplicate-destinations`. The assembler now defaults to the stock
engine's one-type-per-shape rule, and `--ngio-extend-grass-count` restores the
NGIO rule ([ADR-0121](decisions/0121-stock-engine-type-duplication-default.md)).
Of the 6,960 leaves both sides wrote as a single document, 6,420 now match the
native corpus (92.2 %; Tamriel 94.0 %). See the
[experiment](experiments/engine-reference-sweep.md).
By default the compiler now writes no leaf for empty cells or for NoGrass
worldspaces. Both were confirmed against the native corpus. The two
`--allow-unverified-*` options still force a file.

## 2026-10-09 - Build a native LAND supplier experiment

Added the separate `land-supplier-v1` probe, typed reader/seek/payload wrappers,
and paired-capture validator with exact private plugin payload comparison.
REA established successful zero-byte reads and truncation semantics needed
for correct capture hashes. The Windows cross-build and fifteen synthetic
validator tests pass; isolated display smoke passed. Original-game attempts
confirm the loaded supplier code and five-master order, then fail in Steam IPC
before target observations. The runner is being adapted to Valve's normal
transport requirements. Added a reviewed shared-PID runner with descriptor-bound
cgroup cleanup; an inert forced-cleanup smoke passes. A fourth game attempt
survives the Steam boundary but reaches the probe's lifecycle timeout with no
target reads. Added exact loaded-height midpoint capture and a
reproducible four-record height/alpha input-domain audit. See the
[experiment](experiments/land-supplier-probe-v1.md) and
[ADR-0119](decisions/0119-observe-land-suppliers-with-typed-call-wrappers.md).
Frozen texture probes and compiler publication policies remain intact.
Added a separate bounded loaded-array reference, twenty synthetic controls,
terminal lifecycle diagnostics, reader MXCSR and explicit initial-alpha and
repair-path capture conditions. Native array comparison is still pending.
A fifth diagnostic identifies the global exterior-CELL lookup miss. Added a
once-only, code-attested native coordinate resolver under the TES lock.

## 2026-10-09 - Recover and exercise loaded LAND query arithmetic

REA established the mixed query-buffer layout, truncated-integer boundary
bands, ordered XY-distance ties and flags-6 recursive quadrant reassignment.
The [report](research/rea-land-coordinate-query.md) separates final indices
from the first selected vertex's retained height. Added
[ADR-0118](decisions/0118-bounded-instruction-emulation-evidence.md) and a
[bounded instruction experiment](experiments/land-coordinate-query-emulation.md).
The private Unicorn run executes 20,663 synthetic cases with zero execution
errors; the independent arithmetic reference matches every case's complete
buffer, query snapshots and helper returns with zero mismatches. Full details
and reproducibility pins are retained with the experiment. No game launch,
production query replacement or publication-policy change occurred.

## 2026-10-09 - Fix ignored overrides and resolve native admission/index rules

REA established ordinary Ignored-record skipping, initialized header tags,
TES4 ONAM ownership admission, WRLD per-file OFST construction and indexed
miss behavior. Independent audits cover 1,178,548 stock records and both
disputed coordinates; later DLC indexes miss both targets. Actual loaded
LAND suppliers remain unobserved. See the
[report](research/rea-record-admission-and-world-index.md).

The compiler now preserves earlier winners when an ordinary override is
Ignored and explicitly reports unsupported TOFT control records. Raw scanner
provenance and deletion behavior remain intact. Added
[ADR-0117](decisions/0117-ignore-record-admission-and-toft-refusal.md) and
[synthetic/native controls](experiments/ignored-record-admission.md).
Release build and 61/61 portable tests pass; all 52,533 five-master planning
events match the prior run apart from elapsed/ETA fields. No publication
policy changed and no game was launched.

## 2026-10-09 - Trace native LAND suppliers and add planning diagnostics

REA/Ghidra established the real LAND loader, mutable attached-object identity,
source-list deduplication/master filtering, and separate ordinary FormID-based
and inherited coordinate-based terrain reads. Documented admission gates and
successful-return paths that read no terrain; actual stock supplier outcomes
remain unresolved. Added the [report](research/rea-land-source-selection.md)
and [native discriminator](experiments/land-source-file-selection.md).

The compiler now emits `land-supplier-conflict` in ordinary planning with
exact source provenance for distinct LAND winners under one CELL.
[ADR-0116](decisions/0116-observational-land-supplier-diagnostics.md) keeps it
observational. Rebuilt Release and passed 61/61 portable tests. The five-master
plan reports two conflicts among 52,183 jobs; independent raw-header metadata
matches every candidate and winning CELL source. Publication gates remain
unchanged. No game was launched; proprietary evidence is private and ignored.

## 2026-10-09 - Recover Skyrim static code and investigate with REA

Recovered a private analysis-only code section from the pinned executable;
all 29 address-bound retained runtime ranges match (28,264 bytes). REA/Ghidra
identified GetLandTexture's coordinate cache, five-read-slot selector and
floating-point tie rules, the zero-type save guard, the transition-driven
NoGrass manager state, and the CELL-associated LAND loader path. Kept the
separate writer-window mismatch explicit. No production algorithm or output
gate changed; duplicate LAND precedence and native collision parity remain
unresolved. Existing portable Release CTest passed 61/61.

Added the [research report](research/rea-skyrim-static-recovery.md),
[follow-up experiment](experiments/rea-derived-texture-and-publication.md),
and [ADR-0115](decisions/0115-derived-static-image-evidence.md). Updated the
checkpoint and historical decoder boundaries to distinguish encrypted input,
derived static evidence and actual runtime observations. No game was launched;
all proprietary evidence remains ignored under `captures/private/`.

## 2026-09-12 - Refresh current compiler source pins

The [child-LAND](experiments/cgid-child-world-land-selection.md) and
[duplicate-destination](experiments/five-master-land-destination-collisions.md)
experiments now cite the current compiler source hash and line locations for
their claims. The measured project results are unchanged.

## 2026-09-12 - Record measured offline stage times

Pinned private event streams show 18.75 seconds for fresh two-master project
publication before the later gates, 22.69 seconds for exact two-master reuse,
and 16.70 seconds for the blocked five-master preflight on this host. The
[checkpoint](STATUS.md) distinguishes those measurements from an unsupported
total project ETA.

## 2026-09-12 - Align compiler examples with the build script

The README and generator guide now use the `build/offline-native` binary
created by the documented `scripts/build-offline.sh` default. This removes a
stale path from the copyable commands.

## 2026-09-12 - Check the retained native-control configuration

The August 17 private nonempty-control archive contains an INI with
`Updating-Cache = false` and no worldspace `skip`/`only` overrides; its
archived NGIO log reports a successful read. Pinned both private hashes in
the [empty-cell experiment](experiments/cgid-empty-cell-publication.md).
The historical files do not establish current scheduling or empty-cell
publication.

## 2026-09-12 - Pin an unconfounded Tamriel empty-CGID native target

Selected Tamriel `(2,-9)` CELL `skyrim.esm:0096D7` / LAND
`skyrim.esm:00A6D7` beside the retained nonempty `(2,-14)` native control.
It is the nearest clean zero-link Tamriel project LAND to that control under
the pinned two-master stream, without implying joint native scheduling.
The project target has 12 effective LTEX slots, zero grass links, no
unresolved texture references, clear WRLD NoGrass, and a four-byte project
assembly only under the explicit empty policy. An independent production-core
audit found four present winning LTEX records, each with zero GNAM
occurrences. Updated the
[native empty-cell experiment](experiments/cgid-empty-cell-publication.md)
with exact source/asset pins and scheduler-state controls. No native run
occurred; actual empty-leaf behavior remains unknown.

## 2026-09-12 - Label project scope separately from NGIO scheduling

Pinned NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`:
its default worldspace skips conditionally exclude one two-master and 460
five-master project LAND jobs; its direct `[-64,64]` task grid excludes a
disjoint 17,742 five-master zero-type Solstheim jobs. The actual INI,
progress/`.fail` state, neighborhood evaluation, and native saves remain
unknown. Added the [scope experiment](experiments/ngio-worldspace-generation-scope.md)
and [ADR-0114](decisions/0114-explicit-all-land-worldspace-scope.md).

Start, generation-preflight, and complete events now label the all-LAND scope
and both unapplied NGIO scheduling constraints. Synthetic tests retain a
nonempty default-skipped `WindhelmPitWorldspace` job and an out-of-grid
`(65,0)` job. Two-master resume revalidated all 15,648 project files /
438,678,257 bytes without writes; five-master preflight still refused two
duplicate destinations. Release/current-host/ASan suites passed
61/61, 62/62, and 61/61.

A production-core join put 28 two-master and 10,458 five-master bounded
no-LAND candidates in default-skipped worlds, leaving 1,325 and 10,071 in
conditionally selected worlds. Updated the native experiments to require
actual scheduler/progress state, added central source citations, and corrected
the README's older missing-LTEX fallback claim.

## 2026-09-12 - Bound LAND-present child-world inheritance ambiguity

Joined stock LAND-present child jobs whose WRLD PNAM requests parent land
data to their same-coordinate parent project assemblies. Both stock orders
have the same 43 child jobs: 25 nonempty, 20 of those different from parent,
including 13 divergent nonempty jobs without NoGrass. Added a
[native selection experiment](experiments/cgid-child-world-land-selection.md)
and [ADR-0113](decisions/0113-keep-child-land-selection-observational.md).
The project retains authored-child output and reports parent flags; no
native loaded LAND association or parent substitution is claimed.

## 2026-09-12 - Pin the stock CWTestHold missing-texture input

Traced all 101 unresolved texture-layer counts in both stock load orders to
37 zero-type CWTestHold LAND jobs and the same absent LTEX FormKey
`skyrim.esm:000844`. A production-core winner/effective-layer harness
reproduced the counts and found no winning record of any type for that key.
Added a [native fallback experiment](experiments/cwtesthold-missing-ltex-000844.md).
The project reports these unsupported inputs; the native LTEX fallback and
empty-file decision remain unknown. No game was launched.
Added a default all-or-nothing publication refusal for unresolved effective
LTEX layers, with a separate explicit opt-in to retain historical project
bytes for comparison ([ADR-0112](decisions/0112-gate-unresolved-land-texture-output.md)).
The two-master default preflight now reports 37 missing-LTEX and eight
NoGrass failures with no writes; all three explicit policy opt-ins revalidate
all 15,648 prior project files. Five-master publication remains blocked by
two duplicate destinations. Release/current-host/sanitizer suites pass
60/60, 61/61, and 60/60.
Cell events now list distinct unresolved LTEX FormKeys alongside slot counts;
the stock refusal shows `skyrim.esm:000844` in every affected cell, and a
repeat all-opt-ins resume still validates the full prior corpus.
Refreshed the resume checkpoint and generator guide to distinguish historical
project-byte reproducibility from native per-cell parity and to identify all
three current opt-ins. The README generation example now creates its output
under ignored `captures/private/` and prepares the required parent directory.
Added a portable synthetic end-to-end publication test for a missing LTEX,
its explicit opt-in, and missing WRLD DATA with all opt-ins. It checks the
cell diagnostics, all-or-nothing no-write refusal, and exact empty project
bytes. Extended it with a nonempty synthetic GRAS/NIF control: WRLD NoGrass
refuses before output, while the explicit opt-in reproduces the control's
bytes exactly. The Release/current-host/sanitizer suites pass 61/61, 62/62,
and 61/61; native behavior remains unverified.

## 2026-09-12 - Gate nonempty output in NoGrass worldspaces

Decoded and reported one-byte WRLD DATA flags, then found eight nonempty
primary-LAND jobs in flagged worldspaces in both stock load orders (18,010
project instances, 579,696 encoded bytes). Default generation now refuses
these unverified outputs before creating the Grass directory; a distinct
explicit opt-in retains the historical project bytes for comparison. The
two-master default gate refused eight jobs and the five-master run refused
those eight plus its two duplicate destinations. With the then-available two
opt-ins, the two-master existing corpus resumed all 15,648 files byte-for-byte;
the five-master run still refused the two duplicate destinations. Added
[ADR-0111](decisions/0111-gate-unverified-no-grass-worldspace-output.md)
and a [native experiment](experiments/cgid-no-grass-worldspace-publication.md).
Missing winning WRLD DATA now also refuses publication; a private
single-subrecord-tag test in the actual Update.esm winner found seven affected
WhiterunWorld jobs and no writes, even with those two opt-ins. Fresh stock reruns
preserved all earlier gate and resume counts.
The portable Release suite passed 60/60, the opt-in current-host suite 61/61,
and the ASan/UBSan portable suite 60/60. No native game run occurred.

## 2026-09-12 - Identify no-LAND CELL candidates for native publication research

A bounded two-master metadata audit found 1,353 unique ordinary exterior CELL
coordinates within NGIO's grid that have no active LAND child. Paired an
Update-supplied RiftenWorld no-LAND CELL with an adjacent project-nonempty
LAND control, and a parentless CWTestHold target for a separate null-LAND
test. Runtime LAND inheritance,
target evaluation, and file behavior remain unknown; no game was launched.
An independent C++ check through the production scanner/resolver/decoder
reproduced the 1,353 count, 35 worldspaces, and both targets exactly.
A five-master repeat found 20,529 such unique no-LAND coordinates across 43
worldspaces; the selected Riften target's winning CELL supplier changes to
HearthFires.esm under that order.
Partitioned the candidates by decoded WRLD parent flags, preserving separate
parentless, parent-UseLandData, and parent-without-UseLandData native questions.
An independent DATA-flag scan found 10,540 five-master candidates in
worldspaces flagged NoGrass and 10,441 flagged NoLandscape; these authored
flags narrow the experiment cohort but do not prove writer behavior.

## 2026-09-12 - Separate NGIO grid progress from native per-cell output

Pinned NGIO's world-task source showing that one selected cell can mark a
whole `uGrids` neighborhood done. A progress entry does not prove that the
coordinate's own task, save call, or CGID ran. ADR-0110 and the empty-cell /
duplicate-LAND experiments now require target-cell evaluation, writer, and
file evidence before promoting native claims.

## 2026-09-12 - Quantify conditional five-master output and empty leaves

Summed the 52,183 assembled five-master cell rows without publishing files.
The two distinct LAND choices for one Tamriel leaf change the hypothetical
unique-output total by 1,711 bytes; the other pair's bytes are identical.
Depending on that unresolved choice, 45,094 or 45,095 of 52,181 unique leaves
would be four-byte empty documents. Native LAND selection and empty-cell
publication remain unverified.

## 2026-09-12 - Name supplying plugins in duplicate-LAND errors

The five-master generation refusal now identifies each conflicting LAND's
supplying plugin as well as its FormKey. A repeated full preflight still
refused two destinations and wrote no files; all 52,183 cell rows were
otherwise identical to the prior run. The Release portable suite passed
60/60 after the diagnostic change. A sanitized repeat produced identical
52,183 cell rows, the same no-write refusal, and no sanitizer report. A
two-master all-existing resume also reused all 15,648 files without changing
their metadata. The rebuilt current-host profile passed all 61 CTests,
including the pinned-host namespace test.

## 2026-09-12 - Pass the portable suite under address and undefined-behavior sanitizers

Built a separate Debug configuration with AddressSanitizer and
UndefinedBehaviorSanitizer and ran the complete 60-test portable CTest set.
All tests passed with leak detection and halt-on-error enabled. This checks
the synthetic paths exercised by the suite; native scene equivalence is
still open.

## 2026-09-12 - Identify the overridden CELLs behind LAND conflicts

A bounded raw-record scan found Dawnguard.esm overrides both conflicting
Tamriel CELL FormIDs and places the newly identified LANDs in their child
groups. Skyrim.esm supplies the earlier CELL/LAND pairs; Update.esm also
overrides one CELL. This establishes source provenance but not Skyrim's active
LAND pointer, so five-master publication remains refused.

## 2026-09-12 - Inventory the remaining full staging inputs

A read-only audit found the exact historical Address Library bytes and three
fixed project files still available. The current local Proton and Steam
candidates fail seven retained fixed-size identities, and gamescope is not
installed. The missing private source map is therefore only one of the full
F-284C blockers; transport-only remains the supported current-host proof.

## 2026-09-12 - Recheck portable loaded-code tests on the current helper profile

Made the two Python loaded-code test modules accept an explicit native test
executable path while retaining their historical default. All 58 tests passed
against the current-profile bootstrap. This exercises the Python fixture and
refusal contracts; it does not run Proton, Skyrim, or the native attestation.

## 2026-09-12 - Re-establish inert observer proofs on the current host

Added an explicit compile-time `cachyos-2026-09-12` exact-helper profile while
retaining the former pins as the default. The current profile passed the
byte-pinned inert namespace test and all 61 CTests. A synthetic opt-in
transport-only proof passed on the authenticated user manager, with 12
transient units collected and no game launch. The full F-284C proof lacked
its private source map; its test now refuses before starting any unit and
offers a separate transport-only mode. ADR-0109 records the profile boundary.

## 2026-09-12 - Authenticate the running user-manager executable file

A read-only noninteractive root hash of the existing `systemd --user` process's
`/proc/PID/exe` matches `/usr/lib/systemd/systemd` by digest and inode and
matches the cached signed `261.3-1` package member. The process started after
package installation and reports version `261.3-1-arch`. This closes the
executable-file identity question, while inert namespace/transport behavior
and the native launch gate remain unchanged.

## 2026-09-12 - Verify all-existing CGID resume on the new host

Reran the two-master private corpus with `--resume-identical`: 15,648 files
and 438,678,257 bytes were reused, with zero writes, failures, or revalidation
errors. The sorted content manifest and a device/inode/size/mtime/ctime
metadata digest were unchanged. A separate private reflink-copy run with the
target CGID omitted reused 15,647 files unchanged and published that one
missing 250,410-byte file; the complete manifest still matched. These verify
all-existing and one-missing offline paths, not native resume behavior.

## 2026-09-12 - Refuse ambiguous five-master CGID destinations explicitly

A five-master generation preflight found two pairs of winning LANDs attached
to the same Tamriel CELL/CGID name; one pair differs by 46 grass instances.
The existing no-write preflight refused all 52,183 outputs, and all 30 GRAS
models resolved. Improved the CLI error to name both conflicting LAND FormKeys
instead of describing them as two cells. Rebuilt and passed 60/60 portable
tests; a repeat stock preflight again attempted zero files. The active native
LAND association remains unknown and is recorded as an experiment.

## 2026-09-12 - Repeat five-master logical placement on the new host

Two current-host passes over the five base masters emitted 52,183 identical
cell rows and reproduced the August 20 post-initializer totals: all cells
ready, 110,357,625 candidates, and 19,517,021 accepted instances. The four
guarded Soul Cairn cells retain their exact 4,645/2,436/14,726/3,238 counts.
This diagnostic published no files and launched no game process.

## 2026-09-12 - Design a controlled native empty-cell discriminator

Counted 9,854 four-byte zero-type leaves in the fresh project-generated stock
corpus and pinned NGIO's save-call repair and filename hook to its audited
commit. Those hooks do not establish whether a native empty cell reaches the
writer. Added a two-cell, fresh-root experiment with completion and save-call
controls; it remains unexecuted behind the current host's native gate.

## 2026-09-12 - Reproduce primary-terrain CGID publication on the new host

Generated the stock two-master CGID corpus in a fresh ignored private directory
with the explicit unverified-empty policy. All 15,648 files reopened with the
strict inspector and re-encoded byte-for-byte; their 438,678,257-byte sorted
file-hash manifest exactly matches the historical project-generated corpus.
A fresh comparison of the target file with the retained private native fixture
found only 36 differing bytes in nine `instanceAux` fields; clearing those
fields makes the entire 250,410-byte file identical. No native game run was
repeated, and collision-modified/empty-cell behavior remains unverified.

## 2026-09-12 - Reproduce stock logical grass placement on the new host

Ran the LZ4-enabled current Release compiler twice over Skyrim.esm plus
Update.esm with `--compile-base-land` only. All 15,648 cell-event lines match
byte-for-byte between runs, including the target cell's 7,781 instances and
seven types. The aggregate 88,939,406 candidates and 13,600,394 accepted
instances match the historical logical census; this diagnostic run assembled
or published no CGID and launched no game process. A later generation and
retained native-fixture comparison are recorded above.

## 2026-09-12 - Trace exact fallback inside multi-body provider queries

Added a test-only GDB trace for the pinned 770-case multi-body corpus. It
observed 1,899 provider classifier calls under each rounding mode and
1,175/1,175/1,176/1,176 exact fallback calls under nearest/downward/upward/
toward-zero. One case changes interval certainty but never the independently
verified body set. The trace is a synthetic path count, not a native workload
or timing estimate; no provider behavior or runtime gate changed.

## 2026-09-12 - Report physical blockers before direct-CELL reference limits

The stock cell formerly counted as resource-limited has 15,172 references but
also has physical attachment blockers. Moved blocker and exterior-identity
classification ahead of the unchanged 4,096-reference cap, while keeping the
cap ahead of eligible per-reference geometry work. Synthetic tests cover
blocked, identity-ineligible, and eligible oversized cells. Repeated stock
census changes only three first-failure counters: physical-blocked 1,266 to
1,267, incomplete 6,468 to 6,469, and resource-limited 1 to 0. Ready geometry
is unchanged; the portable suite passes 60/60.

## 2026-09-12 - Reconstruct the cached Bubblewrap recipe hash

The cached CachyOS Bubblewrap archive's recorded PKGBUILD digest exactly
matches pinned Arch packaging commit
`de3ede1da96bc18e87fe7f6f54ff08b38f814bcf` after changing only
`pkgrel=1` to `pkgrel=1.1`. Recorded the hash-equivalent recipe candidate and
kept the host observer and native launch gates closed; loaded manager bytes
and current-host inert behavior remain unverified.

## 2026-09-12 - Check multi-body capsule scenes against an exact oracle

Extended the bounded probe with a separate four-triangle, three-body mode.
A pinned 770-case fixed/mixed-coordinate corpus compares exact rational body
sets with provider results under four host rounding modes. All 3,080 queries
build and return the expected body IDs with no mismatches or refusals. The
default one-triangle mode remains compatible and passes its prior reference.
The LZ4-enabled portable suite passes 60/60. This is normalized-scene evidence,
not native collision equivalence.

## 2026-09-12 - Recheck the stock direct-CELL census and identify its limit

Enabled the existing local LZ4 package in the fresh Release build and repeated
the two-master direct-CELL census byte-for-byte. All previously recorded scene
counts match. A bounded debugger check established that the one resource-limited
cell has 15,172 direct references and is refused by the 4,096-reference cap;
corrected the earlier decision record's mistaken triangle-limit description.
The LZ4-enabled build passes 59/59 portable tests. Native scene completeness
remains unverified.

## 2026-09-12 - Refresh read-only host observer prerequisites

Rechecked the three public helper binaries after the systemd 261.3 package
update. Cached package members match the installed executable bytes. Pinned
the matching Arch systemd PKGBUILD commit and recorded the unresolved CachyOS
bubblewrap recipe and inaccessible loaded-manager bytes. No observer service,
namespace, pin change, or game launch occurred.

## 2026-09-12 - Verify mixed-coordinate capsules through the provider

Added a bounded one-triangle scene probe and independent rational driver for
3,846 fixed and seeded binary32 capsule cases. The probe reports scene build,
candidate selection, direct filter result, provider class, and body identity;
the driver pins the input digest and rejects any class mismatch or unsupported
result. All cases pass under four host rounding modes, and the portable suite
is 59/59. The experiment keeps
native scene and cache equivalence unknown.

## 2026-09-12 - Check difficult capsule predicates through the provider

Added a second correctness-gated synthetic benchmark for the retained thin
crossing, exact face tangent, one-ULP miss, and ordinary controls. A rational
reference confirms all five classes. The diagnostic distinguishes direct
filter results from whether the provider reaches the filter. Five repeated
timing processes show run-to-run spread; the portable suite passes 58/58.

## 2026-09-12 - Measure normalized scene misses and overlap density

Added a correctness-gated synthetic provider benchmark for interior hits,
triangle-bounds misses, above-scene misses, and outside-scene misses at 1, 4,
and 16 overlapping layers. Added an independent rational subset reference and
two portable CTests. A fresh Makefiles Release build passed 56/56 portable
tests at this checkpoint. The timing experiment records the observed per-class
costs and keeps native workload throughput and collision-cache equivalence
unknown.

## 2026-09-07 - Record the new host's runtime prerequisite boundary

Inventoried the public bwrap/systemd helper identities without executing an
observer experiment. All three retained byte pins differ on this host. Added
a reproducible metadata checkpoint and staged migration experiment while
preserving exact identity refusal and the closed native launch gate.
The restart notes also retain the exact validated build command and a designed
scene-timing follow-up for misses, overlap density, and difficult predicates.

## 2026-09-07 - Bound ray contact diagnostics at finite coordinate extremes

Reproduced valid ray hits refused during approximate contact publication near
the largest binary32 coordinate under directed host rounding. Exact segment
endpoints now retain their input positions, and interior position diagnostics
are bounded by the segment coordinates before conversion. Fixed regressions
cover both query APIs, both coordinate signs, endpoint reversal, interior hits,
and all four host modes. The ray probe/reference now accepts explicit rounding
and seeded maximum-coordinate samples. Geometric predicates and certified
fraction rounding are unchanged; native contact-bit equivalence remains unknown.
See the [ray experiment](experiments/normalized-ray-exact-classification.md).

## 2026-09-07 - Strict arithmetic build contract and bounded scene timing

Propagated strict floating-point compilation to core consumers and disabled
fast-math startup behavior at GCC/Clang executable linkage. A separate build
given global `-ffast-math` passes all four focused collision tests, 4,102
mixed-scale capsule cases, and 29,632 ray policy comparisons. The normal build
helper still passes 54/54 portable tests; spaced paths, explicit generators,
retained `VCPKG_ROOT` routing, job bounds, and label selection also pass.

Added a runtime-free 2,048-triangle/1,024-body provider benchmark. Its 50,000
queries per shape have zero misses/errors, with approximately 0.193 seconds
for rays and 0.358 seconds for capsules on this host. See the
[timing experiment](experiments/normalized-collision-scene-timing.md); these are
synthetic costs, not native workload performance or publication readiness.

## 2026-09-07 - Exact ray boundaries, fraction rounding, and shared area admission

**Confirmed:** an independent ray audit exposed lost inclusive endpoint hits
and accepted excluded-end hits in both existing query implementations. Added
conservative interval slab traversal and exact integer plane/edge/endpoint
predicates. Published fractions use exact midpoint-certified binary32
round-to-nearest/ties-to-even; an interior hit that cannot express an excluded
endpoint returns explicit unsupported. Position and normal remain approximate
diagnostics, and the project coplanar rule and published fraction/key order
remain explicit.

Shared triangle area now uses interval certificates plus exact fallback. This
retires the vertex-order-sensitive rejection of valid mixed-scale triangles,
including the 21 refusals found during the earlier capsule audit. Added exact
reference/probe coverage, provider integration and rounding-mode regressions.
Current validation is 54/54 portable CTests, 103,846 capsule reference cases,
and 506,560 ray policy comparisons with zero mismatches. See
[ADR 0108](decisions/0108-exact-ray-boundaries-and-triangle-area.md) and the
[ray experiment](experiments/normalized-ray-exact-classification.md).

**Boundary:** these are project-normalized geometric repairs. No native
Havok equivalence, loaded-code attestation, or production collision-cache
publication is established.

## 2026-09-07 - Exact normalized capsule overlap and certified fast classification

**Confirmed:** independent rational reference tests exposed false misses for
nearly parallel coplanar crossings and nonintegral face tangencies. Replaced
rounded feature selection and final radius comparison with bounded exact
integer predicates, and versioned the project-normalized policy to v2.
Minimum distance remains an explicitly approximate binary64 diagnostic.

Added a classification-only API with outward-rounded interval certificates and
mandatory exact fallback for uncertainty; the normalized scene provider now
uses it. Added fixed kernel/provider regressions, a deterministic `Fraction`
oracle and batch probe, mixed-exponent/rounding tests, and a synthetic benchmark.
The initial 100,402-case sample has no class mismatches; portable CTest passes
53/53. Clang ASan/UBSan passes the focused kernel and 2,834 reference cases.

See the [experiment](experiments/normalized-capsule-exact-distance.md) and
[ADR 0107](decisions/0107-exact-normalized-capsule-predicates.md) for witnesses,
the integer bound, reproduction, timing cost, and the shared validator limit.
Native Havok equivalence and production collision-cache publication remain
unestablished.

## 2026-09-07 - Portable restart and host-prerequisite test repair

Added `docs/STATUS.md` as the concise restart checkpoint and extended
`scripts/build-offline.sh` for a separate standalone Release build and portable
CTest run capped at four jobs. Preserved all preexisting work and historical
build trees after the move from Fedora `/var/home` to CachyOS `/home`.
The script retains automatic `VCPKG_ROOT` toolchain selection and prefers
Ninja for a fresh build, while respecting existing build generators.

**Confirmed:** the fresh GCC 16.2.1/Python 3.14.7 build succeeds. Initial CTest
was 51/52; the F-284B test segfaulted by reading an empty namespace command after
the current Bubblewrap failed the former host's fixed identity. The test now
reports that unmet prerequisite before fixture creation and guards both command
dereferences. Sealed-snapshot/construction tests are separately registered and
portable; the host integration test has the explicit `pinned-host` label and a
60-second timeout. Rebuilt portable CTest is 52/52 including optional Zydis.

**Boundary:** host helper identities, native launch gates, source pins, and
production compiler semantics are unchanged. The separately invoked Python
F-284B/runner/v8 baseline ran 58 tests with six native-entry failed assertions
at the changed host helper boundary. The previous machine's live integration
evidence is historical; no user-manager or game experiment ran.

## 2026-09-01 - F-284C production-shaped sealed staging boundary

**Confirmed (explicit opt-in live proof):** added the test-linked F-284C
production-shaped staging boundary. Native code authenticates the fixed
12-label private/artifact set, transports it with the accepted 23 joined
descriptors through the local systemd 259 user manager and held bwrap, enters
the actual service cgroup and descriptor-broker lock, creates fresh
descriptor-rooted runtime/capture leaves under exact private parents, and
stages/re-verifies the fixed surface. The shared exact-prefix scanner and
`f284b_cleanup_owned_processes` then prove zero survivors for an inert child.
Two distinct exact units passed with `runtime_launched:false`,
`staging_integration:true`, `retry_performed:false`, EOF/reap, exact
collection, and exact leaf removal. A missing local input and full 35-slot
map attacks refused before manager I/O; retained hostile startup fixtures and
post-snapshot public-tree mutation produced no marker.

**Boundary / Unknown:** Gamescope and Proton are authenticated but not staged
or executed. The proof is test-linked, explicitly opt-in, and absent from
default CTest. It does not validate modlists or private captures and does not
establish production runtime cgroup ownership, Proton/Wine prefix cleanup,
loaded-code attestation, or production wiring. Broad host interpreter,
systemd, and bwrap surfaces are trusted read-only execution inputs, not
sealed/confidential. Native `--launch` remains gate `0`/status `3`; wrapper
public actions remain typed refusals/fixture-only.

Current Release artifact: 77,624 bytes, mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`, no ELF
Build ID; current manifest SHA-256
`12be71ea304f469591ad43eb6089700523ceace687e89261d0006b608fa9ba3f`.
Current lifecycle and descriptor-I/O pins are
`aeebc310b8ddaebec5295388d0904650407dc09aafff2a18d0857ef6335a21be` and
`080a1978d189fa93461291609e5de007a388d356a14de617612fd7fd36fea401`; the
fixture-only wrapper is
`d20b2f207698c7bb81001ca864384ac28b727ba5bad145c9d82c757d04b862a4`.

## Historical/superseded - 2026-08-31 - F-284B joined manager-to-bwrap sealed lifecycle proof

**Confirmed (explicit opt-in synthetic proof):** the test-linked native
executor now joins the native sealed snapshot barrier, local systemd 259
user-manager admission, and the authenticated held `/usr/bin/bwrap` helper.
The service receives exactly 23 fixed descriptors (`manifest`, 20 component
labels, `verifier`, `bwrap`) with name-set digest
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`, verifies
project seals and identities plus exact held bwrap bytes, and executes the
sealed `f284b_fixture_lifecycle` in the private inert namespace.

**Confirmed (joined lifecycle/barriers/cleanup):** the lifecycle executes its
sealed packet, runner, descriptor broker, fixture-safe root helper, fake child,
normalizer, writers, and scanner/capture roles while sourcing the sealed
observer shells. It creates a private synthetic `/prefix/data/prefix`, writes
and scans a fixed marker, observes a short-lived prefix-identity process, and
then proves zero survivors. Public-tree mutation/replacement and retained
hostile startup fixtures leave exact output and no markers. Two normal units,
one fork-completion unit, and one outliving output-holder timeout unit prove
manager admission, output EOF, direct client reap, and exact collection; the
completion/timeout markers are emitted inside the joined sealed lifecycle.
Four additional joined prefix failure modes (child-before-ready,
stall-before-release, no-done, and scanner-failure) cross the same 23-descriptor
manager/bwrap/sealed-lifecycle chain and each returns a typed refusal with
client EOF/reap, exact unit collection, no final lifecycle terminal, and no
FIFO residue. They are distinct from the service-level output-holder timeout.
Joined malformed maps refuse before manager I/O. The service is explicitly
opt-in and test-linked; native `--launch` remains gate `0` and no runtime or
unrelated user unit was accessed.

**Confirmed (correction evidence):** joined cases now use a joined-specific
mutation callback with actual Bash startup, exported-function, and Python
`sitecustomize.py` marker fixtures retained through exact unit collection.
Every normal/completion/timeout and four prefix-failure case asserts those
markers are absent. The synthetic prefix process uses private `/runtime`
ready/release/done FIFOs and initial environment assignment: scanning begins
only after readiness, and the zero-survivor scan follows release, done
acknowledgement, and direct reap, with no arbitrary sleep timing assumption.
All three FIFO endpoints are opened read/write before child creation, so the
bounded protocol never starts its deadline after a blocking FIFO open; only
held descriptors are used for I/O and the scanner receives none. Failure
cleanup TERM-polls the exact direct child, escalates to KILL, then waits once
exit/zombie is established (the unreaped child prevents PID reuse), closes
all endpoint descriptors, and verifies every FIFO is unlinked.

**Boundary / Unknown:** `/usr`, `/bin`, `/lib*`, `/etc`, Python, systemd, and
bwrap remain broad trusted-host execution surfaces, not sealed or confidential.
Production runtime lifecycle wiring, cgroup/prefix cleanup, loaded bytes,
runtime descendants, and other-manager portability remain **Unknown**.

Historical/superseded checkpoint Release bootstrap was 73,528 bytes, mode
`0755`, SHA-256
`aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`, with no
ELF Build ID. Current joined verifier source is 7,767 bytes /
`e3fb73e193bb3f26d19a37ab980a7e5605461fa3f65f4791bb3c657630d1ec32` and its
launcher is 1,345 bytes /
`74c2309b92ef319338b4e9c1c0b78d47f614fd0103df7cf1028a2540cfc8a48b`.
Current manifest is 9,976 bytes /
`46e8f6e87246c3aca9e3611c8d63b5ab99f30cb1d09a93df0784d0b8b34936cd`;
the lifecycle and shell-runner pins are respectively
`8a69df289a114ef1dc64d033f4da7b9e5423e5aa00e7b59ab8e7b56fa0c163e7` and
`2a7ec76a35d155658271902fbd8770b91efffc27df77a627c0b26f04551fd9e2`.

## Historical/superseded - 2026-08-31 - F-284B live-but-inert user-manager sealed-descriptor transport

**Confirmed (opt-in synthetic live proof):** added a native/test-linked
transport seam that snapshots the fixed manifest and all 20 components, holds
the sealed descriptors until manager admission completes, and creates one
collision-resistant transient user service through authenticated held
`/usr/bin/systemd-run` and `/usr/bin/systemctl` descriptors. Repeated
`OpenFile=/proc/<caller-pid>/fd/N:<fixed-name>:read-only` properties arrive as
the exact ordered `LISTEN_PID`/`LISTEN_FDS`/`LISTEN_FDNAMES` contract. An
embedded sealed Python verifier checks the 22 descriptor names, fixed-name-set
digest `a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`,
all four memfd seals, UID/mode/size/SHA identities, clean environment, and
`runtime_launched=false`.

**Confirmed (attacks/cleanup):** the synthetic public tree is mutated after
snapshot and real hostile Bash/Python startup fixtures remain present through
both service executions; sealed bytes remain original and markers never run.
Missing, duplicate, reordered, swapped, extra, unsealed, wrong-size,
wrong-digest, valid-sealed-unregistered, stale source, and invalid unit maps
refuse before unit creation. Each live run used a new unit, bounded
`Type=exec`/`KillMode=control-group`/`--collect` cleanup, output EOF, direct
client reap, and exact post-run `not-found` proof. This is a test-only inert
transport boundary; public native `--launch` remains gate `0`, wrapper actions
remain `2/2/3`, and production lifecycle/runtime wiring is not enabled.
Fixed verifier fixtures additionally fork a short-lived child and an
outliving child that holds service output: the former completes normally, and
the latter reaches the bounded timeout path, exact-unit kill/stop/collect, and
pipe EOF without leaving a child or marker.

The live executable is intentionally absent from default CTest and requires
`OGC_F284B_ENABLE_LIVE_USER_MANAGER=1`. Default offline CTest remains `52/52`
and focused F-284B/runner/v8 remains `58/58`. The canonical native Release
historical artifact was 73,528 bytes, mode `0755`, SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`, with no
ELF Build ID. No runtime, Steam, Proton, Wine, Gamescope, Skyrim, Fluorine,
private input, private run root, or unrelated user unit was accessed.

## Historical/superseded - 2026-08-31 - F-284B sealed fixture lifecycle migration

**Confirmed (offline/process-free):** the native test-only namespace executor
now runs the existing `f284b_fixture_lifecycle` entry from the authenticated
20-component sealed map. The sealed entry sources the observer/cgroup,
process-lifecycle, and LAND shell roles, executes the packet, runner,
descriptor-I/O broker, fixture-safe root helper, fake child, normalizer and
sealed contract/spec dependency, outcome/lifecycle writers, and scanner
capture. It uses fixed `/sealed/<label>` destinations and has no public-root
or sibling fallback after the native barrier. Source/data-only roles are
reported `validated-only`; the public shell runner remains fixture-only and
its admission actions refuse.

**Confirmed (attacks):** mutation/replacement of every public component after
snapshot leaves the sealed lifecycle output and role ordering unchanged;
missing, duplicate, swapped, wrong-size/hash, unsealed, and unregistered
descriptor maps refuse before execution. Hostile startup/import fixtures stay
present during the proof and leave no markers. The private namespace is an
inert proof only: no runtime, systemd, Steam, Proton, Wine, Gamescope,
Skyrim, or private run root was launched or inspected. Production lifecycle
wiring and cgroup/prefix cleanup remain **Unknown**; gate `0` remains literal.

Historical checkpoint artifact identity was `build/offline/ogc_f284b_bootstrap`,
73,528 bytes,
mode `0755`, SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`, no ELF
Build ID. Historical checkpoint source pins were runner 4,868 /
`1e927f5fbb70b9822d6f63bcf7c5dc8f6e669f62e13836b77300b7ac80c1afee`, packet
22,850 /
`bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13`, lifecycle
104,270 /
`7a4684c0f4bcc71a2557780a417e3abe29a190f13f456f3f503266df5bd19b84`, and
manifest 9,976 /
`e7a7c72b26e240896bc3cadf8c3cddc771754f7802b75dd83087a6bd7e3cc966`.

## Historical/superseded - 2026-08-31 F-284B Phase 2 authenticated inert namespace proof

**Confirmed (offline/process-free):** the test-linked native core now runs an
inert verifier through the authenticated `/usr/bin/bwrap` descriptor. The
namespace starts from a tmpfs root, uses new-session/parent-death cleanup and
private tmpfs `/home`, `/prefix`, and `/runtime`, and restores the broad
trusted-host read-only execution surfaces needed by `/usr/bin/python3`. Those
`/usr`, `/bin`, `/lib`, `/lib64`, and `/etc` surfaces are not sealed and are
not a confidentiality sandbox. Manifest plus all 20 project components are
passed as sealed `--ro-bind-data` descriptors; the project root is never
mounted or passed to the verifier. The sealed, isolated Python verifier checks
declared identities, read-only mount behavior, private writable roots,
project-path/arbitrary-FD absence, and hostile environment/startup absence,
then returns a deterministic inert result.
The authenticated command builder itself accepts only the closed
`/sealed/<single-safe-name>` destination grammar; nested, traversal,
host/runtime, duplicate, and unsealed destinations are refused before command
construction.

**Confirmed (barriers/attacks):** the full synthetic native tree mutates all
20 public helper leaves after snapshot and replaces packet, manifest, and
lifecycle leaves; sealed packet and verifier evidence remain original. High
FDs are closed before the namespace boundary; duplicate/traversal/missing and
unsealed mounts, substituted/wrong-mode bwrap descriptors, hostile startup
environment, and bounded timeout paths refuse or terminate with typed status.
Normal and forced-timeout verifier fixtures spawn descendants that retain the
output pipe; success requires pipe EOF and an empty proof process group, while
timeout kills only that group and proves closure/reap. This is not production
cgroup/prefix cleanup evidence.
The native public `--launch` still snapshots and returns gate-0 status `3`
without creating a namespace/root/runtime; the shell public actions remain
typed refusals `2/2/3` and fixture-only.

The historical checkpoint deterministic Release artifact was 73,528 bytes, mode `0755`,
SHA-256
`14ad73698feb95eb936c321383dc6663eb577df5e01e89a7cdf91c87588e8010`, with no
ELF Build ID. Native/configured CTest are `1/1` and `52/52`; focused
F-284B/runner/v8 remains `58/58`. This proof is process-free and does not
authorize runtime integration or claim production helper migration. Production
helper execution beyond the native sealed packet and the test-only namespace
seam, manager transport,
Proton/Wine/Gamescope behavior, loaded bytes, and Phase-2 production wiring
remain **Unknown**; gate `0` remains literal.

## Historical/superseded - 2026-08-31 F-284B Phase 1 immutable native launch boundary correction

**Confirmed (offline/process-free):** the Linux `ogc_f284b_bootstrap` target is
the sole reviewed native entry for `--preflight`, `--print-command`, and the
literal gate-0 `--launch` refusal. It calls `clearenv`, sets only the explicit
`PATH`/`LC_ALL` allowlist, snapshots the manifest and all 20 manifest-bound
project helper sources into bounded SHA-256 memfds, applies
`F_SEAL_WRITE|F_SEAL_GROW|F_SEAL_SHRINK|F_SEAL_SEAL`, and executes only the
sealed packet through `/usr/bin/python3 -I /proc/self/fd/N`. The packet's
immutable mode authenticates components from sealed descriptors and has no
production sibling-path fallback. The convenience shell runner is fixture-
only: public actions immediately return typed refusal and never probe or
execute a native artifact; only explicit fake-child and fixture-lifecycle
actions retain the legacy path.

The native target was deterministic at this historical checkpoint
(`--build-id=none`, fixed `SOURCE_DATE_EPOCH`, compiler path mapping); the
historical/superseded Release artifact
at `build/offline/ogc_f284b_bootstrap` measures 72,952 bytes, mode `0755`,
with historical/superseded SHA-256
`70baa88b410c59bc0dd1a9b44097263b904909e9ab11b6a88e6759eb27866a14`.
Focused native CTest is `1/1`; configured offline CTest is `52/52`; focused
F-284B/runner/v8 is `58/58`.
No runtime, user-systemd service, Steam, Proton, Wine, Gamescope, Skyrim, or
private run root was launched or inspected. The shell wrapper's hosted
`/usr/bin/bash -p` boundary clears startup variables and uses absolute tools.

**Confirmed (barrier tests):** same-inode source mutation leaves the sealed
snapshot unchanged; public-leaf replacement cannot alter it; high-FD,
oversize, digest, identity, seal, and strict descriptor-mount refusal paths
are covered. The native CTest copies the full 20-component project tree and
manifest, mutates the public packet/manifest after snapshot, confirms original
sealed packet output, and records zero unlisted descriptors after closure.
The wrapper's typed public refusal is covered even when its canonical-looking
path is missing, symlinked, malicious, or replaced; no legacy marker executes.
At that historical Phase-1 checkpoint, the authenticated namespace command
builder was construction-only and did not execute bwrap.

**Historical Phase-1 blocker:** the old held-FD behavior remained
replacement-resistant but is not immutable. Migration of the lifecycle,
broker continuation, observer/scanner/capture, writers, normalizer dependency,
and final synthetic-child source execution to this native sealed-FD packet,
plus the private bubblewrap static launch namespace, was still required at
that checkpoint. The current process-free proof is recorded above; gate `0`
remains literal.

## Historical/superseded - 2026-08-31 F-284B native clean bootstrap and sealed snapshots

**Confirmed (offline/process-free):** added the standalone Linux native
`ogc_f284b_bootstrap` boundary. It clears `BASH_ENV`/`ENV`/PATH influence by
using a native entry point, accepts only fixed preflight/print/closed-launch
modes, and provides bounded authenticated memfd snapshots with full seals.
Native preflight authenticates the pinned, root-owned `/usr/bin/bwrap`; the
separate future namespace command builder emits only bounded descriptor-backed
read-only static mounts plus private tmpfs locations. It is never executed and
the launch gate remains literal `0`.

Native bootstrap CTest is `1/1`; configured offline CTest is `52/52`.
Focused F-284B/runner/v8 is `56/56`; shared observer is `99/99` with one
opt-in skip; synthetic-only broad Python is `820/820` with six ordinary skips.
No runtime, user-systemd harness, or private root was launched. The existing
Windows/plugin DLL and ZIP identities are unchanged.

## Historical/superseded - 2026-08-31 F-284B consolidated held-surface correction

**Confirmed (offline/process-free):** the dormant F-284B boundary now invokes
the packet and all project Python helpers only through manifest-authenticated
held descriptors, with point-of-use size/hash/device/inode checks. Proton and
Gamescope are revalidated immediately before their future execution boundary,
and the descriptor-relative staged overlay is checked completely at the
pre-child and post-child checkpoints. The literal launch gate remains `0`;
there was no runtime, user-systemd harness, private-root creation, or retry.

Focused F-284B/runner/v8 tests pass `56/56`; shared observer tests pass
`99/99` with one opt-in real-scope skip; offline CTest passes `51/51`.
The synthetic-only broad selection passes `820/820` with six ordinary skips.
It additionally excludes `tests.test_get_land_texture_static_ir`,
`tests.test_get_land_texture_zydis_ir`,
`tests.test_get_land_texture_pe_correspondence`, and
`tests.test_land_texture_selection_v7`, whose broader discovery surface can
exercise private-path LAND validation, plus these five prohibited live test
IDs: `tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe`,
`tests.test_rnam_freeze_snapshot.RnamFreezeSnapshotTests.test_user_systemd_success_snapshot_cleanup`,
`tests.test_rnam_freeze_snapshot.RnamFreezeSnapshotTests.test_user_systemd_declared_failure_cleanup`,
`tests.test_rnam_freeze_snapshot.RnamFreezeSnapshotTests.test_user_systemd_forced_sigkill_recovery_cleanup`,
and `tests.test_rnam_freeze_snapshot.RnamFreezeSnapshotTests.test_user_systemd_prefrozen_refusal_cleanup`.
Earlier generic discovery counts are superseded. Historical packet/lifecycle/
runner pins from that checkpoint are recorded in SOURCES. A prior broad selection was observed to read a
private versionlib path read-only; it made no mutation and is excluded from
the current evidence.

## Historical/superseded - 2026-08-31 F-284B registered descriptor-I/O broker continuation

**Confirmed (offline/process-free):** the inner F-284B lock continuation now
reuses the manifest-authenticated `F284B_DESCRIPTOR_IO_FD` already present in
`F284B_HELD_FDS`. It revalidates that held descriptor immediately before
`lock-exec`; no redundant unregistered re-hold can be closed by broker FD
sanitization before the continuation runs. A production-shaped regression
proves an unregistered duplicate is refused while the registered descriptor
survives broker re-exec and runs `directory-identity`; an unrelated inherited
descriptor is closed.

Focused F-284B is `34/34`; the combined F-284B/F-284/v8/observer/LAND suite
is `187/187` with one opt-in real-scope test skipped. Safe repository Python
discovery is `880/880` with 15 skips; five prohibited live user-systemd RNAM
tests were explicitly excluded. Existing offline CTest remains `51/51`.
No runtime, user-systemd service, private root, or retry was performed.

**Confirmed identities:** descriptor broker `24516` bytes,
`1cfbe376323825e919d36bc9600bdbd31b912481fc06cb93e56a00d8c0866759`;
source-only lifecycle `71629` bytes,
`fa74c440f9a68ef5886a7d03485677094e2e9c5c54dcb7cf1c540f4c2bf3b434`;
shell runner `6887` bytes,
`423e69b14cbe27700c1c7e30c3332d4b12126f1070faa42b74384781eb462d6c`; and
manifest `9975` bytes,
`5bdfc59105bdabc75aa355dfc6373f64f47b9392268a2416a722ebf827fb8082`.
The launch gate remains literal `0`; live manager, Proton, descendant
cleanup, loader compatibility, and loaded bytes remain **Unknown**.

## Historical/superseded - 2026-08-31 F-284B held-FD prefix scan and child-boundary validation

**Confirmed (offline/process-free):** repeated validation of an inherited
scanner descriptor now hashes with bounded `pread`, so validation does not
consume the shared file offset. The actual descriptor-mode prefix scanner
accepts both held scanner helpers on an owner-only temporary root. The
production-shaped `env -i` child test sources the held observer lifecycle
after replacing its public leaf, keeps only capture/runtime/overlay and
Gamescope/Proton descriptors, and proves the complete sensitive set (including
the held lifecycle) is closed.

Focused F-284B is `33/33`; the combined F-284B/F-284/v8/observer/LAND suite
is `186/186` with one opt-in real-scope test skipped. Safe repository Python
discovery is `879/879` with 15 skips; five prohibited live user-systemd RNAM
tests were explicitly excluded. Existing offline CTest is `51/51`; shell
syntax, Python compilation, `compileall`, and `git diff --check` pass.

The current process-free identities are: descriptor broker 24516 bytes,
SHA-256 `1cfbe376323825e919d36bc9600bdbd31b912481fc06cb93e56a00d8c0866759`;
prefix capture helper 20951 bytes, SHA-256
`b4767e041566fbfbb1b4e3660747279def5520a32c92d24bb54183d8a4590409`;
source-only lifecycle 71083 bytes, SHA-256
`a909d749e1cd6ac2a34104654f46cb0779906772de741ce5f46d992aea32b570`;
shell runner 6887 bytes, SHA-256
`0b324e8208f87806173a74b436a8c8cf299824dad3eb60e0e9d6e62f99b7261a`; and
manifest 9975 bytes, SHA-256
`1b77702461cc168ca045732ce6bb8fc45613c496fe8328e47989ec1ed94f8f76`.
The existing DLL and ZIP identities are unchanged. The launch gate remains
literal `0`; no runtime, user-systemd service, private root, or retry was
performed.

## Historical/superseded - 2026-08-31 F-284B final descriptor-helper identity refresh

**Confirmed (offline/process-free):** the lock continuation now propagates the
explicit real-gate marker only inside the authenticated descriptor broker;
the public launch gate remains `0`. The final descriptor broker is 16533
bytes, SHA-256
`c9041d64f119c1ca58e4d8208d7845499d76d48116e7345b6aa42035651665e9`; the
source-only lifecycle is 58257 bytes, SHA-256
`3a0cbb46d2fe1fa096db886501c622b066bb3f92c286e3d2863709b4932883cf`; and
the shell runner is 6887 bytes, SHA-256
`3590b214c9ca412da133521bde1660a96a06151704df68e737023ad461afc315`.
The 9720-byte manifest binds those identities and preflight reports 19
components and 11 private inputs. Focused F-284B/F-284/v8 remains `43/43`;
safe Python discovery is `870/870` with 15 skips after excluding the same
five prohibited live user-systemd/real-scope tests. Offline CTest is `51/51`.
No runtime, user-systemd harness, or private capture was launched or changed.

## Historical/superseded - 2026-08-31 F-284B held-source and runner-identity repair

**Confirmed (offline/process-free):** observer source files are now admitted
only through authenticated retained descriptors; the lifecycle no longer has
a pathname fallback for cgroup, process-lifecycle, or prefix-scanner source.
The service bootstrap authenticates the public runner with the runner digest
reported by the already-held packet/manifest, so a same-size post-preflight
replacement is refused rather than blessed from its current pathname. The
lock continuation retains its parent/lock descriptors and the exact
Gamescope/Proton keep-list remains enforced. Focused F-284B coverage is now
`24/24`, including held-source replacement, continuation descriptor liveness,
descriptor-relative staging, lock contention/symlink refusal, and the actual
prefix scanner on held `/proc/self/fd` roots.

The launch gate remains closed (`0`); no runtime, user-systemd service,
Steam, Proton, Wine, Gamescope, or Skyrim process was launched. The manifest
has 19 components and 11 private input identities. Current helper identities
are recorded in the packet manifest; DLL and ZIP identities remain unchanged.

## Historical/superseded - 2026-08-31 F-284 separate schema-8 loaded-code attestation boundary

**Confirmed (offline/process-free):** schema 8 is a separate
`loaded-code-attestation-v8` mode with role `loaded-code-01`, repetition `1`,
and an exact 349-byte target contract (`RVA 0x1A0450`, disk digest
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`). The
native probe is admitted only by its dedicated contract and, at `kDataLoaded`,
uses `GetModuleHandleW`, bounded PE64 header checks, `VirtualQuery`, a fixed
349-byte self-read, and in-process BCrypt SHA-256. It emits only a digest and
closed region/result labels; it does not emit module addresses, paths, bytes,
or selector observations.

**Historical/superseded (process-free):** the separate normalizer requires complete LF or
CRLF spdlog records, exact active/admitted lines, one schema-8 terminal, and
rejects JSON-only, schema-7, duplicate, reordered, identity, and namespace
mutations. The historical isolated shell boundary had process-free preflight/command
printing, role-bound fresh owner-only roots, the canonical v2/v6 shared lock,
descriptor-rooted private staging, exact environment allowlisting, terminal-
first fake lifecycle output, and no retry. Fake records are never published
under native terminal/envelope names. The nominal real launch is currently
closed before root creation pending cgroup/prefix lifecycle integration; it
was not executed. The current reviewed Phase-1 admission entry is the direct
`build/offline/ogc_f284b_bootstrap` ELF; the convenience wrapper's public
actions are typed refusals and it never validates or executes that artifact.

**Unknown:** live loaded bytes and whether they match the disk digest remain
unknown until one newly reviewed controlled run. This is a loaded-byte
attestation only; selection remains `not-admitted` and production integration
remains false. No runtime, run-03, systemd, Steam, Proton, Wine, or Gamescope
was launched.

**Confirmed (offline hardening):** the native page gate requires the target
span to remain in committed executable `MEM_IMAGE` pages allocated by the main
module. The future runner binds the canonical stock-image and plugin hashes
before creating roots. Helper stdout/stderr use owner-only, unlinked temporary
files with a 16 KiB cap and ten-second timeout, rather than unbounded pipes.
These checks strengthen admission only; they do not observe live bytes or
establish loader compatibility.

**Confirmed (identity/lifecycle correction):** the native record now carries a
stable nonrecursive artifact-contract digest, while the runner authenticates
the rebuilt DLL externally and adds its exact digest only to the authenticated
envelope. The runner stages the loader beside `SkyrimSE.exe`, stages the
Address Library in the private SKSE plugin directory, collects the established
private SKSE log into the held capture descriptor, and measures an owned
process-group cleanup/survivor result before lifecycle publication. No binary
file hash is embedded in itself.

**Correction (process-free boundary):** the schema-8 nominal `--launch` action
is now explicitly refused before creating roots. The Python process-group
helper is not sufficient to account for Proton/wineserver reparenting; schema
8 must first reuse the reviewed cgroup plus dedicated-prefix scanner and
cleanup sequence already used by the LAND runners. The overlay/dependency/log
layout and survivor claims above are design inputs only, not launch evidence.
Preflight, command printing, fake-child tests, and all native observations
remain process-free; no runtime was launched or retried.

**Confirmed (fake-evidence boundary repair):** every fake mode now writes only
the separate schema-1 `LoadedCodeFake.json` (or no fake file for `missing`) and
sets `native_execution=false`/`production_evidence=false`. The fake child does
not import or call the production schema-8 contract validator and never writes
`GrassOracle.raw.log`, `LoadedCodeTerminal.json`, or
`LoadedCodeEnvelope.json`. The full runner regression executes all five fake
modes, enumerates every regular capture artifact (fake record, runner outcome,
and lifecycle), and feeds each artifact to both production validation and
publication; all `18/18` focused tests pass and every attempt refuses without
native publication. This is process-free lifecycle evidence only.

## Historical/superseded - 2026-08-31 F-284B process-free launch-readiness packet

**Historical/superseded (offline/process-free):** the earlier schema-8
boundary had a shell-owned F-284B admission packet and authenticated manifest.
The packet
binds 19 project-owned components, 11 private runtime dependency identities,
the exact image/Address Library/349-byte target contract, descriptor-rooted
overlay layout, terminal-first publication names, and the reviewed observer
cgroup plus exact-prefix/pidfd ownership architecture. That checkpoint's
manifest was 9720 bytes with SHA-256
`3056d4b84c9c748af8f3b2d5aabd31a852fd28bc913abd7d33f6a10cb3334f05`.

**Historical/superseded (closed launch gate):** the earlier
`run-oracle-loaded-code-attestation-isolated.sh` design validated the packet
before any launch consideration; its `--preflight` and `--print-command`
created no roots, and `--launch` refused with the F-284B cgroup/prefix review
token before any root or runtime child. The current reviewed Phase-1 admission
entry is the direct `build/offline/ogc_f284b_bootstrap` ELF. Its convenience
wrapper's public actions are typed refusals and never validate or execute a
native artifact; only explicit fake-child and fixture-lifecycle actions remain.
The former Python process-group real path has been removed; Python is
preflight/fake-only. No systemd, Proton, Wine, Gamescope, Steam, or Skyrim
process was started.

**Unknown:** the cgroup bootstrap, dedicated-prefix census, pidfd cleanup,
Proton dependency resolution, and loader compatibility are not runtime
evidence in this packet. They remain subject to a later independent review
and explicit one-shot enablement. Loaded bytes, selection semantics, and
production integration remain Unknown/false.

**Confirmed (process-free F-284B lifecycle boundary):** the source-only
`observer-loaded-code-attestation-f284b-lifecycle.sh` is now the concrete
future shell state machine. It re-executes the authenticated public runner
through `observer_scope_bootstrap`, then validates/holds the cgroup, creates
both fresh capture/runtime roots through held parent descriptors, stages and
hashes all manifest dependencies into the private overlay, projects the full
schema-8 `env -i` contract, collects the bounded SKSE log through descriptors,
uses the shared exact-prefix/pidfd cleanup and measured zero-survivor scan,
and publishes native terminal/envelope before runner outcome/lifecycle. A
read-only fixture injects inert callbacks through these same functions and
covers success, cleanup/reparent refusal, and publication failure. The
readonly gate remains zero, so none of this branch creates roots or children
in F-284B; no runtime claim is made.

**Confirmed (process-free admission correction):** before any future cgroup
bootstrap, the shell validates exact absolute helper paths, canonical
non-symlink source paths, fixed manifest SHA-256/size/mode identities, and
owner classes (user-owned private inputs; root-owned Gamescope). The inner
public-runner re-exec repeats this 34-value validation before roots and carries
the exact review token as an argv field across the shared `env -i` boundary;
the token is installed only after the authenticated inner marker. Descriptor
copy uses shell mode strings (`644`/`755`/`555`) and rechecks destination
identity after copying. No runtime was launched.

**Confirmed (process-free post-capture failure finalizer):** after the future
child boundary, cleanup is measured exactly once before publication. Missing or
invalid native output and setup failures publish a descriptor-rooted malformed
runner outcome plus malformed lifecycle record. If a native terminal is already
durable and envelope/publication fails, only a typed runner failure is retained;
no lifecycle record is synthesized. The same state machine is covered for
setup-refused, native-log-missing, native-log-invalid, terminal-publication,
and envelope-publication failures, with terminal-first ordering and no retry.
Current focused F-284B/F-284/v8 tests are `43/43`; safe Python discovery is
`868/868` with 16 skips after explicitly excluding five prohibited
user-systemd/real-scope harness tests. Existing offline CTest is `51/51` and
the fresh schema-8 CTest subset is `3/3`; no runtime or user-systemd harness
was launched.

## 2026-08-31 - F-283 bounded PE correspondence audit

**Confirmed (explicit inputs, process-free):** the new
`tools/get_land_texture_pe_correspondence.py` analyzer authenticates the
stock AE `1.6.1170.0` image, Address Library mapping, and `.pdata` interval
before parsing only bounded PE metadata. The target RVA `0x1A0450` is raw
backed by one executable section; preferred-base section mapping produces the
same authenticated interval digest
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e` with
zero fill. The x64 base-relocation directory contains `967` blocks and
`169714` records (`169254` `DIR64`, `460` `ABSOLUTE`); zero relocation spans
intersect the 349-byte interval. The inventoried import, base-relocation,
load-config, IAT, and delay-import ranges do not overlap it.

**Conclusion:** the canonical result is
`standard-section-mapping-preserves-interval`. Within this explicitly
bounded section-mapping and base-relocation scope, ordinary nonpreferred-base
relocations cannot explain the invalid x64 sequence at offset `4`. This does
not attest live loaded bytes and does not claim all loader or transformation
mechanisms are absent. Selection remains `not-admitted` and production
integration remains false.

The canonical spec is
`tools/get_land_texture_pe_correspondence_spec.json`, size `3820` bytes,
SHA-256 `022e1d8ba52efa410f622ce35c19fe0bb5ccee53f5c7787cf6e8318981764459`.
Focused F-283 tests pass `9/9`; offline CTest passes `51/51`; safe full
Python discovery passes `832/832` with 11 environment-gated skips; no runtime,
run-03, private-root mutation,
or proprietary input tracking occurred. The retained evidence set has no
qualifying loaded-module/RVA byte attestation. **Unknown:** live loaded
correspondence, DRM/packing/transformation, and unresolved Address Library
meaning. The next step is one newly reviewed minimal loaded-code byte
attestation; it is recommended for review only and was not executed.

## 2026-08-31 - F-282A authenticated descriptor hash and representation boundary

**Confirmed (native boundary repair):** production `DecodeDescriptor` now
computes SHA-256 over all bytes read from the sealed 349-byte descriptor and
requires the computed digest to equal both the caller assertion and the
canonical interval digest. An asserted canonical digest over project-authored
noncanonical bytes is refused as `expected-hash` with zero semantic facts.
The unbound `Decode` worker remains explicitly test-only for project-authored
vectors.

**Confirmed (real input, process-free):** the authenticated Zydis result is
still deterministic `decode-failed` at offset `4`, with zero instructions,
edges, direct calls, terminals, and byte-ownership facts. The exact
authenticated on-disk interval is not a valid contiguous x64 function body at
offset `4`; this is a categorical representation finding, not a decoder
coverage bug. **Unknown:** whether the discrepancy is an on-disk/loaded-code
representation gap, DRM/packing/transformation, or unresolved Address Library
meaning. No cause is asserted, and the correspondence audit has not started.

The current helper is mode `0755`, size `429176`, SHA-256
`94d3cccdc39810200e3d1ae8c4e7ca4b24ac812bfef30af5757e092fd22c2831`; it is a
generated ignored artifact. The canonical spec is 3009 bytes with SHA-256
`5e497fb020115a026fd0c868d625c5ac3409016202d409a39a6851fa254cbe1d`.
Focused F-282 tests pass `9/9`, the F-282 CTest boundary remains `2/2`, the
existing offline CTest remains `48/48`, and safe full Python discovery is
`823/823` with 11 prohibited user-systemd skips. No Windows/plugin rebuild is
needed because release plugin inputs are unchanged. No runtime, run-03, or
correspondence audit was performed. Independent re-review is required before
the next audit.

## 2026-08-31 - F-282 initial sealed-input Zydis recovery (superseded by F-282A)

**Confirmed (offline static evidence):** the new descriptor-only native helper
uses pinned Zydis `4.1.1` (upstream commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`, vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4`, port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138`) with
`ZydisDecoderDecodeFull` in `LONG_64`/`STACK_WIDTH_64`. The Python supervisor
re-authenticates the exact F-281 image, Address Library mapping, `.pdata`
interval, and interval digest, copies only that 349-byte interval into a
sealed memfd, and invokes an authenticated held helper descriptor. No helper
pathname is passed to the native boundary, and stdout/stderr, timeout, and
child cleanup are bounded.

**Confirmed (real input, process-free):** the helper result is deterministic
and refuses at the first Zydis failure, offset `4`, with category
`decode-failed`; it emits zero instructions, edges, direct calls, terminals,
and byte-ownership facts. This is a precise decoder failure, not a recovered
CFG. The project-built helper used for this result is mode `0755`, size
`424880`, SHA-256
`52ca369a52b55320b5435c80f7677166721b72db0fcd764344340fa829820e82`; it is a
generated build artifact and is not tracked. The canonical privacy-safe spec
is `tools/get_land_texture_zydis_ir_spec.json`, size `2998`, SHA-256
`d9da2604a153d7405d8ac15d0104a8f37d104dab1fdfb6cdbca4edac7390def5`.

**Confirmed (boundary):** `tools/validate_get_land_texture_zydis_ir.py` and
`tools/evaluate_get_land_texture_zydis.py` reject identity, schema, duplicate,
CFG, fact, helper, and source-pin mutations. Evaluation remains
`selection=not-admitted` with `production_integration=false`; no v7 content
label is promoted to selector behavior. The initial F-282 result is retained
as historical evidence. The current interpretation is that the authenticated
on-disk interval is not a valid contiguous x64 function body at offset `4`;
the smallest next question, after independent review, is an
on-disk-to-loaded-code correspondence audit. Coordinate transforms, neighbor
lookup, interpolation, weighting, ties, and general LAND behavior remain
Unknown.

No runtime, systemd harness, Steam/Proton/Wine/Gamescope process, run-03, or
modlist enumeration was launched. No game executable, Address Library data,
private capture, helper binary, or raw bytes were added to tracking.

Focused F-282 tests pass `8/8`; the F-282 CTest boundary passes `2/2`, the
existing offline CTest remains `48/48`, and safe full Python discovery passes
`822/822` with `11` skips. No Windows/plugin rebuild was needed because the
release DLL/ZIP inputs are unchanged.

## 2026-08-31 - F-281A authenticated GetLandTexture decoder boundary

**Confirmed (offline static evidence):** the new
`tools/get_land_texture_static_ir.py` analyzer authenticates the explicitly
supplied stock Skyrim AE image (37,157,144 bytes, SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`) and
Address Library file (795,129 bytes, SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`). It
reproduces runtime `1.6.1170.0`, IDs `13348 -> 0x1A0450` and
`13349 -> 0x1A05C0`, and one exact `.pdata` interval
`0x1A0450..0x1A05AD` of 349 bytes with interval SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.
CommonLibSSE-NG is pinned to commit
`b93280e832f263dbef44e44cbe2936622a02f91a` (`TES.h:67-76`,
`TES.cpp:118-123`).

**Confirmed (process-free analyzer boundary):** the analyzer authenticates
`/usr/bin/objdump` by path, root ownership, mode `0755`, size, and SHA-256,
then executes its held descriptor against an owner-only sealed memfd containing
the already authenticated image; strict no-follow input admission and
post-child seal, identity, and digest revalidation close the input boundary.
The bounded listing contains an undecodable
instruction before CFG analysis. The canonical spec therefore emits
`decoder-undecodable-instruction` with zero semantic facts. The bounded
runner separates invocation, output-overflow, timeout, undecodable-instruction,
listing-malformed, and control-flow refusals. `tools/validate_get_land_texture_static_ir.py` checks
exact identities, source pins, bounded schema, gap-free instruction coverage,
CFG containment, call/memory/predicate/return categories, duplicate JSON
fields, and mutation cases. `tools/evaluate_get_land_texture_static.py`
returns only a typed structural refusal. Its v7 bridge accepts K0/K1/K2 only
as provenance labels after the observed anonymous nested/other-pointer,
zero-form-ID, no-source gates; it never admits a selected texture.

**Conclusion:** no GetLandTexture selector rule is admitted and production
integration remains false. The next smallest decisive milestone is an
independently reviewed instruction decoder for this exact authenticated window;
only after instruction/control-flow evidence exists can a direct helper be
ranked. Coordinate transforms, neighbor lookup, interpolation, ties, and
general selection remain Unknown.
No runtime was launched, no run-03 was attempted, and no executable bytes,
Address Library records, private paths, or game assets were added to tracking.

Focused static tests pass `21/21`; safe process-free Python discovery passes
`814/814` with 11 skips: prohibited user-systemd harnesses were disabled and
existing environment-gated tests remained skipped.
Existing native CTest remains `48/48`. The existing v7 DLL remains mode
`0755`, size `1516032`, SHA-256
`e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360`; its ZIP
remains mode `0644`, size `518116`, SHA-256
`d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b`, with
the matching embedded DLL. No native or Windows rebuild is needed.

## 2026-08-31 - F-280 run-02 v7 refusal and production log-framing repair

**Confirmed (retained private evidence):** exactly one reviewed `run-02`
command completed with exit `1` after `25.479` seconds; no retry occurred.
The owner-only native raw log is 1173 bytes with SHA-256
`8f79d93bb691e6a9ee68c4e32ace83331a0d4574b1de2b63a3db8882ef7b0718`.
The retained setup telemetry is 151 bytes, mode `0600`, SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`;
the Proton log is mode `0600`, size `338876`, SHA-256
`d931af1c7267739e3130ff8ad3d60c17b9dde64e3ca913868316cc101cebb91c`;
the Gamescope log is mode `0600`, size `0`, SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
No matching Skyrim/Proton/Wine/wineserver/Gamescope survivor was observed;
private log bytes are not reproduced or tracked.

**Confirmed (retained native terminal):** the v7 probe loaded and reached its
exact active/admitted gate. The terminal is schema `7`, `run-02`, repetition
`2`, status `refused`, with zero observations at case `2`/point `2` and
`nested_pointer_relation=other`, `nested_id_relation=zero-form-id`,
`nested_source_relation=no-or-empty-source`, `content_relation=other-content`,
and failure
`unexpected-texture-provenance-anonymous-content-other-refused`. No
`LandTerminal.json`, `LandEnvelope.json`, or `LandLifecycle.json` was
published by that run.

**Confirmed (offline repair):** production v7 normalization now accepts only
the exact bounded spdlog startup, active-contract, and admitted-gate framing,
in the required order before the terminal. It validates the runtime,
contract, artifact, size, and role fields, rejects duplicate/missing/reordered
or mutated namespace lines, malformed timestamp/level, and v7 JSON/event
injection, while retaining the prior behavior for unrelated logger text.
Complete LF/CRLF records are accepted only when the payload ends in LF;
unterminated, lone-CR, and truncated records refuse. JSON-only synthetic
input is restricted to an explicit terminal/validate-only `--json-only-test`
parser check. The runner's ordinary `--finalize` path never enables it, and
there is no synthetic path that can publish native terminal or envelope
evidence.

**Conclusion (bounded fixture provenance):** the final inexpensive TX00
content-fingerprint route did not survive into the anonymous nested
`BGSTextureSet` for this fixture: `other-content` means no exact K0/K1/K2
slot-0 content match under the bounded classifier. This does not establish
general LAND selection, DDS nonloading, or absence of all texture content.
No `run-03` repetition is recommended absent a new hypothesis; the next
highest-value milestone is function-level reconstruction with newly reviewed
static/controlled evidence.

**Unknown:** anonymous content bytes/source, `GetLandTexture` weighting,
interpolation and tie behavior, and general modlist behavior remain unknown.
The raw parser repair and this conclusion do not authorize another runtime.

Focused v7 coverage is `24/24`; the combined v6/v7 parser regression is
`35/35`; native CTest remains `48/48`. The safe Python suite passed `771/771`
with seven skips; only the prohibited user-systemd harness tests were
excluded. No native inputs changed, so the existing DLL/ZIP identities remain
unchanged.

## 2026-08-31 - F-279 v7 descriptor-rooted child boundary and finalizer status repair

**Confirmed (process-free):** after fresh-root authentication, v7 now derives
all runtime/capture operations from the supervisor-held descriptors: overlay,
prefix, HOME/WINEPREFIX/CompatData, activation, raw/Proton/Gamescope logs,
child working directory and loader, cleanup scope, and publication. The public
leaf remains an identity checkpoint, but it is not the child or writer target.
Descriptor swap hooks during staging, before child admission, and before
publication fail closed without redirecting evidence to a replacement leaf.
This is a bounded descriptor-rooted boundary for the tested supervisor
lifetime; Proton/Skyrim compatibility is not inferred.

**Confirmed (process-free):** v7 finalization reserves rc `0` for a validated
complete native pair and rc `1` for a validated native refusal pair only. rc
`2` denotes terminal validation/publication failure, rc `3` denotes envelope
publication failure, and rc `4` denotes failure to publish a fallback runner
outcome. Publication-integrity failures never create lifecycle evidence; a
durable terminal may remain when envelope publication fails, but is not a
refused result. Collision, malformed-log, descriptor-swap, and writer fault
tests cover these branches with no retry. The malformed-native fallback
branch preserves the caller's `errexit` state and maps an outcome-writer
failure to rc `4` exactly; it does not leak the writer's rc or publish
lifecycle evidence.

**Confirmed (process-free):** the staged-overlay validator accepts the exact
descriptor-rooted prefix/activation pair used by the real launch composition.
Its activation containment check is lexical for descriptor paths and requires
one exact `/proc/<supervisor>/fd/<fd>` anchor plus the closed Plugins.txt
relative suffix; public/descriptor mixtures, alternate anchors, traversal,
symlink leaves, and wrong names fail closed.

Focused v7 is `23/23`; full Python discovery is `792/792` with seven skips.
No native inputs changed, so the existing DLL/ZIP identities remain unchanged.
No runtime or retained private root was touched.

**Unknown:** the descriptor-rooted paths have not been exercised by a new
Skyrim/Proton run. Overlay compatibility, plugin activation, TX00/DDS loading,
native output, and sampler behavior remain Unknown; another independent review
is required and this repair is not launch authorization.

## 2026-08-31 - F-278 v7 role-bound roots and descriptor-authenticated publication

**Confirmed (process-free):** v7 now binds both fresh capture/runtime leaves to
the selected role and requires the exact same basename under the authenticated
`captures/private` and `runtime/private` parents. Cross-role, generic, empty,
malformed, mismatched, existing, wrong-mode, non-empty, and symlink roots are
rejected before staging or a child launch. Creation uses `mkdir` relative to a
held parent descriptor, records the child identity immediately, then opens and
rechecks the same child through the parent descriptor before staging. A
test-only replacement hook proves a replacement is rejected rather than
silently rebound; this is a bounded detect-and-refuse protocol, not a claim of
kernel-level create/open atomicity across an adversarial scheduler.

**Confirmed (process-free):** v7 runner outcome, lifecycle, and finalizer
publication now use the held capture directory descriptor plus device/inode
facts on the real path. Before and after every publication, the shell compares
canonical non-symlink pathname identity with the held descriptor; the Python
writers use descriptor-relative `O_NOFOLLOW|O_EXCL` creation and repeat the
identity check. The v7 normalizer likewise rejects pathname-only output unless
its explicit `--path-only-test` switch is supplied. Pathname-only writer calls
are available only with explicit test-only mode. Terminal publication is
mandatory and terminal-first: writer failure, collision, missing output,
malformed payload, identity mismatch, or
post-write replacement prevents lifecycle publication and never overwrites an
existing record. A lifecycle failure leaves a durable terminal/envelope and no
retry.

**Confirmed (offline):** focused v7 tests cover role/root refusal and
replacement-window cases, descriptor/device/inode mismatches, symlink and
same-UID leaf swaps, terminal collisions, outcome-writer failure, lifecycle
writer failure, and terminal-first ordering. No runtime was launched or
retained private root modified. Existing artifact identities are unchanged.

Focused v7 was `21/21`; full Python discovery is `790/790` with seven skips,
and existing native CTest is `48/48`. Bash syntax, Python compilation,
`git diff --check`, and tracked-private/proprietary audits pass.

**Unknown:** this process-free repair does not establish Proton, Skyrim,
Plugins.txt, TX00/DDS, native terminal, or sampler behavior. One future run
still requires independent review and explicit authorization.

## 2026-08-31 - F-277 v7 one-shot aftermath and typed early-failure repair

**Confirmed (retained private run):** exactly one authorized v7 `run-01`
command was launched on 2026-08-31, exited `1` after `8.87` seconds, and was
not retried. The retained capture root was mode `0700`; its setup-only
registry readback was mode `0600`, size `151`, SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`.
The retained Proton log was mode `0600`, size `276995`, SHA-256
`7747deec94b02365a7d58e44d9000764bb7ca8adf582b41a5feab6924aace919`;
Gamescope output was an empty mode-`0600` file (SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`).
No native raw log, typed terminal, or lifecycle file was present. No matching
survivor was found and unrelated Steam was not altered.

**Confirmed (static/process-free repair):** v7 now applies the same bounded
canonical owner-only `XDG_RUNTIME_DIR` admission and env projection as frozen
v2-v6, to both Proton/Gamescope and the real-child environment. Its early
child-exit, missing-native-log, and invalid-native-log paths publish a strict
schema-7 runner terminal first, then a lifecycle record containing only typed
stage/status, child exit, cleanup, retention, survivor, and no-retry facts.
The project-owned fake child and finalizer tests exercise these paths without
starting a runtime or retrying.

**Confirmed static defect / Inference:** the previous v7 runner omitted the
safe XDG bridge. That omission is confirmed by source differential; it is only
an inference that it caused the early child exit because the retained Proton
log contains no game/loader command. **Unknown:** TX00/DDS loadability,
activation inside Skyrim, native output, and content behavior remain
unobserved. One newly reviewed controlled run is the smallest decisive future
experiment; this repair is not launch authorization.

**Confirmed (process-free follow-up):** the real-child polling boundary now
clears any prior wait status before launch and, when the authenticated launcher
exits, calls the identity-aware `observer_reap_child_if_safe` with its captured
starttime. Only a successful exact-child reap/wait populates
`child_exit_status`; unavailable identity remains JSON `null`. Successful reap
clears launcher identity before shared descendant cleanup, preventing a second
reap/signal. A real-equivalent fake harness proves a pre-seeded stale `0` is
replaced by exit `42`, while unavailable identity fails closed. No runtime was
launched.

## 2026-08-31 - F-276 v7 shared LAND lock and setup telemetry repair (offline)

**Confirmed (process-free):** v7 now uses the exact frozen v2/v6 lock
pathname, `${project_root}/runtime/private/.land-v2-native.lock`, after the
same canonical private-root, owner, mode, descriptor, and inode checks. The
former project-root lock is no longer accepted or created. A contention
regression proves both directions of the shared `flock` boundary and verifies
that v7 refuses before creating capture/runtime roots; no runtime is launched.

**Confirmed (process-free):** v7 now sources the reviewed collision-runner
lifecycle bridge before its setup-only registry/readback call and aliases its
held capture descriptor as `capture_directory_fd` with independently checked
device/inode facts. A focused harness proves the authenticated prelaunch
writer succeeds through the held descriptor and refuses missing or mismatched
descriptor/device/inode facts. v2/v6 bridge behavior is unchanged.

**Unknown:** no Skyrim/Proton/Wine/Steam/Gamescope child was launched. Runtime
acceptance, plugin activation, TX00/DDS loading, native terminal output, and
runtime survivor behavior remain Unknown; another independent review is
required before one future controlled run.

## 2026-08-31 - F-275 v7 authenticated overlay and owned lifecycle repair (offline)

**Confirmed (process-free):** the future v7 real-child boundary now derives
its complete LAND environment from `environment_contract("run-01")`, including
the artifact ID that was previously omitted. It stages the fixture, three DDS
files, DLL, Address Library, private Proton HOME/CompatData, and a dedicated
`Plugins.txt` into a fresh private game overlay; the authenticated loader is
the overlay loader, never the source-game loader with detached Data. Source
game files remain read-only and are checked by device/inode, mode, size, and
SHA-256 at each launch-surface checkpoint; staged files require exact
owner-only modes.

**Confirmed (process-free):** the real branch reuses the reviewed v6
Gamescope/headless launcher, Proton profile attestation, bounded prefix
scanner, pidfd cleanup, and survivor scan. The fake v7 child exercises normal
completion, an outliving descendant, and a bounded timeout. Lifecycle status
is derived from observed cleanup and survivor scans; an unscoped fallback
fails closed rather than synthesizing a zero-survivor result. Unrelated
lookalike processes are outside the authenticated prefix and are not signaled. No
Skyrim, Proton, Wine, Steam, Gamescope, or runtime process was launched.

**Confirmed (process-free):** before v7 overlay files are admitted, the real
branch invokes v6's authenticated private-prefix registry add/readback in
setup-only mode, binding the Windows-installed path to the same overlay that
will contain the fixture. No shared v6 staging is enabled by this reuse.
The pinned Proton/Gamescope/profile/launcher/Wine inputs are revalidated by
exact byte size, SHA-256, canonical path, and observed mode at each real
launch-surface checkpoint; Proton's generated prefix itself retains the v6
owner-only (no group/other write) invariant rather than assuming one mode.

**Unknown:** runtime acceptance of the synthetic TX00/DDS records, actual
plugin activation, native terminal production, and content preservation remain
unobserved. One future real v7 run still requires another independent review
and explicit authorization; this repair is not a launch authorization.

## 2026-08-31 - F-274 v7 launch-review blocker repair

**Confirmed (fake path only):** the v7 shell runner's prior blocker repair
created fresh owner-only roots and exercised terminal-first complete/refused/
malformed finalization with a project-owned fake child. At that point the real
invocation, overlay activation, and owned-survivor lifecycle were not
implemented; no real-child claim is carried by this entry.

**Confirmed (offline):** controlled nested TXST pointer matches can no longer
be emitted as K-content. The native and Python paths refuse that relation and
reserve `anonymous-nested-content` for pointer-other, zero-ID, no-source
objects whose bounded TX00 classifier succeeds. Complete, typed refusal, and
malformed fake-child paths are terminal-first and never retried. Lifecycle
evidence is a strict privacy-bounded owner-only record with zero survivors.

The prior native source build had DLL SHA-256
`18b88c984771e35ba3db7d7cc8a3ebf877eb20be7f700f1657c2bfb7fee19907` and ZIP
SHA-256 `33c3086277a9575cfd997c9ca2a958b41acfa580f325b699ea016dad9c51c8a2`.
The current v7 rebuild is DLL mode `0755`, size `1516032`, SHA-256
`e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360`; ZIP mode
`0644`, size `518116`, SHA-256
`d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b`, with
the embedded DLL hash matching. Independent review is still required before
one future real v7 run.

## 2026-08-31 - F-273 v0.3.76 v7 synthetic TX00 content-fingerprint boundary

**Confirmed (offline):** completed the standalone schema-7 v7 LAND content
provenance milestone. The new fixture is a mechanically checked v5→v7
differential with exactly three same-length project-owned `TX00` paths;
WRLD/CELL/LAND/BTXT/ATXT/VTXT bytes and record order remain unchanged. The
artifact is 121344 bytes, SHA-256
`833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953`, and the
manifest SHA-256 is
`7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57`.

**Confirmed (offline):** three generated 4x4 BC1/DXT1 DDS files are parsed,
authenticated, and staged under exact relative paths. Each is 136 bytes;
their hashes are recorded in the v7 experiment. The files are build/stage
products and no game/private asset is tracked. The native probe now emits
schema-7 identity, admits empty slots 1-7 correctly, and calls the shared
bounded content helper after the v6 gate. Prefix/suffix/case/NUL/oversize and
nonunique values fail closed.

**Confirmed (offline):** v7 has dedicated fixture/parser/normalizer/runner,
terminal-first finalization, and CTest/Python coverage. No Skyrim, Proton,
Wine, Steam, Gamescope, or runtime process was launched. A future v7 run
requires independent review; content matches are provenance only and are not
selection or production sampler behavior.

The pinned Windows build produced `GrassOracle.dll` mode `0755`, size `1516032`,
SHA-256 `18b88c984771e35ba3db7d7cc8a3ebf877eb20be7f700f1657c2bfb7fee19907`,
and `GrassOracle-0.3.76.zip` mode `0644`, size `518116`, SHA-256
`33c3086277a9575cfd997c9ca2a958b41acfa580f325b699ea016dad9c51c8a2`. The ZIP
embedded DLL hash matches exactly.

## 2026-08-29 - F-272 v0.3.75 v6 retained-run closeout and refusal publication repair

**Confirmed (retained runtime):** exactly one reviewed v6 `run-01` reached the
v6 fixture/probe boundary and emitted a schema-6 zero-observation refusal at
case/point `2/2`. The bounded terminal categories were pointer `other`, nested
FormID `zero-form-id`, and nested source `no-or-empty-source`; the nested
texture-set refusal was therefore not a controlled T0/T1/T2 relation. The
private raw log is mode `0600`, size `1143`, SHA-256
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; the
Proton log is mode `0600`, size `344652`, SHA-256
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
Prelaunch is mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
NativeRunOutcome is mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`.
The retained outcome is stale `admission`/`staged-surface-failed`; no typed
terminal or envelope was published by that run. Cleanup and retention both
succeeded, no in-scope process survived, and no retry was performed. Private
capture/runtime bytes remain untouched and untracked.

**Confirmed (bounded interpretation):** the returned anonymous nested
`BGSTextureSet` was not proven to be a controlled record, source, pointer, or
selection result. This run rejects controlled nested TXST pointer/reference
and fixture-source provenance for this fixture/run only. It does not establish
cloning, synthesis, values/assets, or the engine's `GetLandTexture` rule;
those remain **Unknown**.

**Confirmed (offline repair):** the v6 finalizer now validates the terminal
projection first, then validates either the complete log or the dedicated
strict `--refusal-envelope` operation. Only the exact v6 nested diagnostic
refusal can enter that refusal-envelope path; current generic refusals remain
unpublishable there. Valid diagnostic refusals are individually published as
owner-only typed `LandTerminal.json` and `LandEnvelope.json` and return a
truthful nonzero `terminal`/`valid-terminal-refused`/`failed` lifecycle result
with zero observations. Malformed, cross-version, or otherwise invalid logs
remain `native-log`/`native-log-refused` and publish no typed output. The two
files are individually exclusive/atomic; this is not claimed as one
multi-file transaction. Complete-observation handling and v2-v5 runners are
unchanged.

**Design only (next experiment):** a possible v7 would classify bounded
content provenance of the already-observed nested texture set using only
project-owned, asset-free fields that are first proven safe from the pinned
xEdit/Mutagen/CommonLib schemas. No v7 fixture, asset, runtime, or semantics
claim is introduced here. Independent review is required before any future
v7 `run-01`.

## 2026-08-29 - F-272 v0.3.75 v6 nested texture-set provenance diagnostic

**Confirmed (retained runtime):** the single reviewed v0.3.74 v5 run reached
fixture admission and refused at case/point `2/2` with schema-5 failure
`unexpected-texture-provenance-anonymous-texture-set-refused` and zero
observations. The private raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; its
Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.
Cleanup and retention succeeded and no retry was performed.

**Confirmed (offline):** v0.3.75 adds a schema-6 v6 diagnostic that classifies
only the already-returned nested texture-set pointer, FormID relation, and
source ownership through closed privacy-safe categories. A compiled C++
classifier is shared by the native probe and executable host tests. The v6
probe reuses the exact frozen v5 fixture (size `121242`, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`) and
manifest (SHA-256
`67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`). No
runtime was launched for this implementation.

The dedicated PE64 DLL is mode `0755`, size `1485312`, SHA-256
`568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a`; the
package is mode `0644`, size `509952`, SHA-256
`e6042b880e754beab94244f4dd223d3a0e43e7644add1bbd36839aedaffd6443`.
The retained v6 run and its required independent-review closeout are recorded
in the newer section above; no additional v6 retry is authorized here.

**Confirmed (offline repair):** a valid v6 schema-6 diagnostic refusal is now
published as both owner-only typed `LandTerminal.json` and `LandEnvelope.json`
before the runner returns its truthful nonzero body status. Its lifecycle
outcome uses the v6-only `valid-terminal-refused` reason with status `failed`
and observation count zero; `native-log-refused` remains reserved for
malformed, identity-invalid, or unnormalizable logs. The v6-specific outcome
writer is authenticated by SHA-256
`4bfde7a48d8470d94e411583af9189c279561bbab9c4652683e0a2c729557651`.
The native source classifier now treats a one-entry TESFile source array whose
sole pointer is null as `no-or-empty-source`, covered by the shared compiled
helper and Python model. The dedicated artifact was rebuilt after this native
source correction; historical v2-v5 runners and artifacts were not changed.

## 2026-08-29 - F-271 retained v0.3.74 v5 diagnostic run

**Confirmed (retained runtime):** exactly one authorized v5 `run-01` reached
the v5 lifecycle, main-menu, and fixture/plugin admission gates, then failed
closed at case/point `2/2` with schema-5 terminal status `refused`,
`observation_count=0`, and failure
`unexpected-texture-provenance-anonymous-texture-set-refused`. The bounded
capture is `captures/private/land-v5-run-01-20260829T043047Z` with matching
private runtime root; command exit was `1` after approximately 24.4 seconds,
cleanup and retention statuses were `0`, and no in-scope process survived.
Prelaunch (mode `0600`, size `150`) SHA-256 is
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`;
NativeRunOutcome (mode `0600`, size `182`) SHA-256 is
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
private raw-log (mode `0600`, size `991`) SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; and
private Proton log (mode `0600`, size `345297`) SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.
No run-02 or run-03 was performed.

**Confirmed (bounded interpretation):** the v5 WRLD/LTEX/TXST/CELL/LAND
surface was admitted and `GetLandTexture` again returned a zero-FormID,
no/empty-source anonymous `TESLandTexture` whose non-null `textureSet` did not
uniquely match any controlled fixture TXST pointer. Direct controlled TXST
pointer identity did not survive for this returned object. The direct SNAM-copy
and direct TXST-pointer hypotheses are rejected for these fixtures/runs;
general cloning, nested provenance, and engine selection remain **Unknown**.
This result does not establish a zero scalar, nested source identity, or a
general `GetLandTexture` rule. Private bytes remain untracked.

## 2026-08-28 - F-271 v0.3.74 LAND texture-set provenance differential

**Confirmed (retained run):** the reviewed v0.3.73 v4 run reached native
admission and refused `unexpected-texture-provenance-anonymous-fingerprint-refused`
with zero observations. Capture `captures/private/land-v4-run-01-20260828T223200Z`
and matching runtime are retained privately; outcome SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, raw log
SHA-256 `56113a8aebba9f33b9fc18eff555524631f684d65e67b8e7878e07b8283e5b95`,
Proton SHA-256 `acf1969030c4021e42a61c06d40be9f762eb1b3fbcea71d3d735ab98158f41cc`,
and empty Gamescope SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` are
bounded identities only; raw bytes are not tracked.

**Confirmed (offline schema evidence):** pinned xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` at
`Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`, Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` at `TextureSet.xml:3-16` and
`LandscapeTexture.xml:3-19`, and CommonLib
`b93280e832f263dbef44e44cbe2936622a02f91a` at `TESLandTexture.h:16-50` and
`BGSTextureSet.h:13-56` support asset-free TXST OBND, optional texture slots,
LTEX TNAM, and runtime textureSet. This is format evidence, not engine
acceptance.

**Confirmed (offline implementation):** v0.3.74 adds three synthetic TXST
records and LTEX TNAM links while preserving v4 WRLD/CELL/LAND bytes and land
payloads. Fixture size `121242`, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`; manifest
SHA-256 `67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.
No runtime was launched during construction; the separately authorized
retained run above is the only v5 runtime evidence. Texture-set matching is
bounded provenance evidence only and cannot be treated as engine selection.

The dedicated v0.3.74 PE64 DLL is mode `0755`, size `1482240`, SHA-256
`10da5bc08250e91ac0e47a47fcd93cf17ef143306e3814bfc953994cc340c003`; package
mode `0644`, size `508733`, SHA-256
`ad2c9ecf533b21093f273a885537a714e836e72d4882fdb4a3d1b1fec97d1e3a`.

The rebuild adds explicit native null and ambiguous texture-set refusal
branches; the prior v5 artifact hashes are superseded and are not current
pins.

All material project changes are recorded here. This is a research history, not
yet a release-version changelog.

## 2026-08-28 - F-270 v0.3.73 LAND scalar-fingerprint differential

**Confirmed (retained run):** the reviewed v0.3.72 v3-provenance run reached
all v3 admission and `PointReady` gates, then observed a zero-FormID,
no/empty-source, non-null texture pointer in the definition array. Its typed
terminal refused with zero observations and
`unexpected-texture-provenance`; case/point were `2/2`, definition and layer
fixture masks were `0/0`, and definition/layer counts were
`null=0,fixture=0,unexpected=4` and `null=24,fixture=0,unexpected=0`.
Bounded private identities are capture
`captures/private/land-v3-provenance-run-01-20260828T214200Z`, outcome SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`, raw
plugin-log SHA-256
`004090f870bcd34532bb76db2e70271205bf3a75716c15ccf6f032108234b811`, Proton
log SHA-256
`06ef1c9a5a32f13d205257bbea01496b43757e94d34bc4a04baf45e1d825606a`, and
empty gamescope-log SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
These are **Confirmed** bounded facts; engine clone/substitution is a
**Hypothesis**, low-ID causality an **Inference**, and general texture
selection remains **Unknown**. No private bytes are tracked.

**Confirmed (offline):** pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` (`Core/wbDefinitionsTES5.pas:8000-8015`),
Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`
(`LandscapeTexture.xml:3-19`), and CommonLibSSE-NG commit
`274b463677936660797b6ada518258fe5e235f3a`
(`include/RE/T/TESLandTexture.h:40-50`) establish SNAM as a one-byte
`TextureSpecularExponent` field. The v4 experiment uses only deterministic,
distinct scalar values K0/K1/K2 = `17/34/51`; this supports a bounded
fingerprint comparison but does not establish engine semantics.

**Confirmed (offline implementation/build):** the frozen v3 fixture and
artifact remain unchanged. Current version `0.3.73` uses the distinct v4
contract, fixture, probe, normalizer, and isolated runner. The v4 fixture is
120999 bytes, SHA-256
`a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81`, and its
canonical manifest SHA-256 is
`0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179`. The
dedicated PE64 DLL is mode `0755`, size `1480704`, SHA-256
`720cc1cb40da59315824770ff6b8237a32d7463c8f28076745671461c0d9d4aa`; package
mode `0644`, size `507944`, SHA-256
`be4d07efae6fecab28a40518f665269b42b122b61ef38eb100046515b4c73375`.
The v4 differential changes only TES4/WRLD/LTEX version-label bytes, the three
LTEX SNAM subrecords, and the LTEX group-size and three LTEX record-size fields
required by those insertions; the
full record/group headers and all CELL/LAND/WRLD/BTXT/ATXT/VTXT payloads are
byte-identical under the alignment-aware proof. Independent negative
mutations of each header/payload surface are refused. No runtime was launched;
independent review is required before exactly one new v4 diagnostic `run-01`.

## 2026-08-28 - F-269 v0.3.72 LAND texture provenance diagnostic

**Confirmed (retained run):** the single reviewed v0.3.71 v3 run reached
plugin/contract admission, all worldspace/LTEX/CELL/LAND ownership and loaded
data gates, and `PointReady`, then received a non-null texture pointer unequal
to K0/K1/K2. It failed closed with zero observations and typed terminal
`unexpected-texture-pointer`. The bounded outcome is mode `0600`, size `182`,
from capture `captures/private/land-v3-run-01-20260828T210000Z` (matching
retained runtime root under `runtime/private/`),
SHA-256 `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
the private plugin log is mode `0600`, size `958`, SHA-256
`13bc27b3958b2437bb156dbaf9634eff65dc1f2416bd00e0ad5eabb44bc10656`; the
private Proton log is mode `0600`, size `344878`, SHA-256
`10459adc1c36cf188dd9c7f4c4d42c56a176d0f9b0aef53dfc64559257ca35ae`. The
low-ID explanation remains **Inference**, and pointer provenance/engine
selection remain **Unknown**. No private log bytes are tracked.

**Confirmed (offline implementation):** current project/plugin version is
`0.3.72`. The dedicated provenance probe reads only public CommonLib
`TESForm` identity/source fields and `TESObjectLAND::LoadedLandData` texture
arrays, and emits fixed case/point, ID/source/loaded relations, masks, and
4/24 aggregate counts. Raw pointers, unknown FormIDs, source names/paths, and
private paths cannot cross the terminal contract. The current normalizer is
strict and rejects v2/prior-v3 event namespaces and unbounded identity fields.

**Confirmed (offline build):** the frozen v3 fixture remains unchanged at
120978 bytes, SHA-256
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`, with
semantic SHA-256
`975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`. The
provenance PE64 DLL in `build/validation-win-land-v3-provenance` is mode
`0755`, size `1490944`, SHA-256
`a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3`; its
package is mode `0644`, size `511061`, SHA-256
`cc9a229e966d3b22ed7a0e50295de96bfbea822a1dff0b251cccd07fef33eabb`.
The existing v3 artifact/pin remains historical and untouched. No runtime was
launched; independent review is required before exactly one new provenance
`run-01`.

## 2026-08-28 - F-268 versioned LAND v3 differential (historical)

The current LAND experiment is now the frozen v3 differential. It maps only
project-owned new records (WRLD `0x000800`, LTEX K0/K1/K2
`0x000801`/`0x000802`/`0x000803`) while preserving v2 CELL/LAND IDs, payloads,
hierarchy, cases, points, nulls, duplicates, and missing-LAND structure. The
v2 identities remain historical and untouched. The v3 semantic SHA-256 is
`975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`; the
120978-byte fixture SHA-256 is
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`.

Historical project/plugin version was `0.3.71`. The dedicated ignored PE64 DLL was
size `1479168`, SHA-256
`255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843`; package
size `507255`, SHA-256
`8e0bc4ef0a8da3eabf0273b8b9b90b0f2a15e2a2e03a3f964cbb9c7d730729dd`.
**Confirmed (offline):** v3 now uses the shared historical/global
`runtime/private/.land-v2-native.lock`, matching the frozen v2 runner; a
contended lock is rejected before capture/runtime creation. No v3 runtime was
launched.
The differential regression now derives structural offsets and requires exactly
54 approved byte changes; an unapproved CELL payload mutation is rejected.
**Confirmed:** v0.3.70's v2 WRLD lookup at `0x000001` was absent. **Unknown:**
the engine omission cause. **Hypothesis:** the ID differential changes
discoverability. No runtime was launched; independent review is required
before exactly one future v3 run-01.

## 2026-08-28 - F-267 worldspace admission diagnostics and v0.3.70 artifact

- **Confirmed (retained run):** the reviewed v0.3.69 run reached the LAND
  lifecycle/main-menu gate and then failed closed with zero observations and
  `fixture-worldspace-refused`. Its bounded `NativeRunOutcome.json` is mode
  `0600`, size `182`, SHA-256
  `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
  the private plugin log is mode `0600`, size `958`, SHA-256
  `1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11`.
  No LAND query or observation was accepted.
- **Confirmed (offline diagnosis):** pinned CommonLib's typed lookup folds
  missing and wrong-type records together, while the v2 fixture/parser and
  pinned xEdit/Mutagen records do not prove that local worldspace `0x000001`
  or the minimal WRLD payload is invalid. The exact runtime sub-branch is
  therefore **Unknown**; no fixture mutation or admission weakening was made.
- **Confirmed (diagnostic boundary):** the probe now performs untyped lookup,
  explicit runtime type/local-ID/first-source/additional-source checks, and
  maps each result to a fixed identity-free refusal vocabulary. It remains
  fail-closed and emits no raw IDs, pointers, paths, indexes beyond the
  bounded public case labels, or addresses. The normalizer accepts exactly
  the reachable current vocabulary only. A separate digest-bound
  `detect_historical_terminal` API accepts the two documented retained
  v0.3.68/v0.3.69 logs; the live CLI and runner never use that path.
- **Confirmed (offline build):** bumped only the dedicated LAND artifact to
  project/plugin version `0.3.70`. The ignored PE64
  `build/validation-win-land-v2/GrassOracle.dll` is mode `0755`, size
  `1479168`, SHA-256
  `b4e3183bcb5dec2b65c6b57ae4765f77ffb8161bb54b6dc44ebccae1d49af46a`, mtime
  `2026-08-28 20:08:35 -0500`; package size `507241`, SHA-256
  `5b6efc8e1832e4d3c10229e47006bcfa5bae3db14edf47ff638ee79904406b58`.
  The earlier provisional v0.3.70 build
  (`18173bb3fb8f1617bc97a581b577ee5050be48c06c013ac715f1609b1f820ea6`,
  package `d0ab2152a730647a480c55c801d601448efa54142360ddece1f2e9a49e34d07d`)
  was superseded by the source-array correction and is not
  a current pin.
  Historical v0.3.68/v0.3.69 and collision artifact pins remain unchanged.
- No Proton, Wine, Gamescope, Skyrim, or SKSE runtime was launched for this
  milestone. Independent safety review is required before exactly one future
  diagnostic `run-01`.

## 2026-08-28 - F-267 bounded fixture-admission diagnosis and v0.3.69 artifact

- The exact fresh v0.3.68 run reached the lifecycle gate and main-menu wait,
  then refused before its first `GetLandTexture` query with
  `observation_count=0` and the umbrella `fixture-admission-refused`. Offline
  inspection of the generated v2 fixture, pinned parser contract, and
  CommonLib-bound source did not prove which plugin/worldspace/texture/cell/
  LAND condition failed. Admission remains fail-closed; no condition was
  weakened or guessed.
- Refactored `src/LandTextureSelectionProbe.cpp` to emit a closed,
  privacy-safe branch vocabulary covering plugin lookup/identity/list/index,
  worldspace, each texture, each indexed cell lookup/coordinates/exterior,
  and each indexed LAND lookup/parent check. The output contains only bounded
  public branch labels, never FormIDs, pointers, paths, or runtime addresses.
- The v2 normalizer's default live path accepts only its closed native refusal
  vocabulary, while a separate exact-digest historical API handles the
  retained legacy records; arbitrary regex-matching strings remain refused.
- Corrected that vocabulary to the exact reachable producer set: 80 current
  admission codes, with LAND lookup/parent branches for indexes
  `0-10,12-13`; the intentional missing-LAND index `11` is no longer accepted.
- Bumped the dedicated project/plugin identity to `0.3.69` and rebuilt only
  `build/validation-win-land-v2/GrassOracle.dll` (PE64, mode `0755`, size
  `1472512`, SHA-256
  `48ded1a4fa63d5c2364cb82302adc84006123220088208772852c103238d6ea5`,
  mtime `2026-08-28 19:28:48 -0500`). Its package is size `505871`, SHA-256
  `58fb99b20f9f424de0e7c03725af314bf513bf989ea6e5e5b9f9f3ea0bfc8b12`.
  The historical collision artifact and v0.3.68 evidence remain unchanged.
- The retained run's RADV detection and Gamescope WSI swapchain are Confirmed
  private diagnostics; any causal attribution to the repaired display bridge
  is only Inference. No runtime was launched for this repair.

## 2026-08-28 - F-267 versioned LAND artifact and Gamescope child boundary

- Bumped the project/plugin version from `0.3.67` to `0.3.68` and built a
  distinct ignored LAND artifact at
  `build/validation-win-land-v2/GrassOracle.dll` (PE64, mode `0755`, size
  `1468928`, SHA-256
  `7739bff0d2efb8f1fddcb682c90e49464edb329f704449d538bc08eeaecf914b`, mtime
  `2026-08-28 19:05:33 -0500`). Its package is `GrassOracle-0.3.68.zip`, size
  `505003`, SHA-256
  `787595bb1026f526876732f33ac25b4640e402f994d8f40117c5bae3babfc6c8`.
  The historical `validation-win-release/GrassOracle.dll` remains unchanged
  at its prior `d0a601...` pin; no generated bytes are tracked.
- The LAND runner now pins only the dedicated artifact. Its Gamescope launch
  has one explicit `env -i` allowlist by reusing `proton_env`; after `--` it
  invokes `/usr/bin/bash` directly, so Gamescope-generated display/session
  variables are not erased by a second reset. Host environment state is not
  inherited and sensitive-FD closure remains active.
- Added a fake-Gamescope/fake-child harness proving generated
  `DISPLAY`, `WAYLAND_DISPLAY`, and `GAMESCOPE_WAYLAND_DISPLAY`, required
  Proton/profile/LAND variables, and sensitive-FD closure while rejecting an
  outer hostile sentinel. This is offline evidence only; no runtime was
  launched or rerun.

## 2026-08-28 - F-267 authorized run-01 typed native startup refusal

- Performed exactly one reviewer-authorized sanitized `run-01` launch with no
  retry and no roles `02`/`03`. The command exited `1`; the retained capture
  root is `captures/private/land-v2-run-01-steamclient-20260828T235024Z` and
  the retained runtime root is
  `runtime/private/land-v2-run-01-steamclient-20260828T235024Z`.
- **Confirmed:** prefix setup completed (`PrelaunchSetup.json`, child status
  `0`, `staging-preconditions` / `setup-complete`; mode `0600`, SHA-256
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`). Both
  staged private-HOME clients survived with owner-only mode `0600`: linux64
  size `46520512`, SHA-256
  `abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`; linux32
  size `48880896`, SHA-256
  `79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.
- **Confirmed:** Skyrim/SKSE reached the plugin-load boundary, but the
  retained private `GrassOracle.log` (188 bytes, mode `0600`, SHA-256
  `5cd1042e0bb430d1b5aa9afc97999a88acb2990c3caccdac6e1ee593a36be129`) records
  the installed plugin `v0.3.67` refusing unsupported
  `GRASS_ORACLE_MODE=land-texture-v2`. No LAND probe terminal or observations
  were emitted. `NativeRunOutcome.json` is mode `0600`, SHA-256
  `2a3cac07fa7a242eb45096e7ad150c415c0d85c5111d13616f0d6b9690f5c848`, typed
  `native-log` / `native-log-missing`; `gamescope.log` is empty (mode `0600`).
  Strict terminal normalization refused the bounded log with exit `2` and
  `bounded-contract-failure`; no terminal/envelope was published.
- **Confirmed:** post-run census found zero matching user units and zero
  runner/Skyrim/SKSE/Gamescope/Wine/Proton processes. This result is a native
  plugin-version/mode compatibility boundary, not evidence about LAND texture
  selection. The smallest next step is an offline authenticated compatibility
  check or a reviewed plugin rebuild that explicitly implements v2; do not
  rerun until independently reviewed.
- **Confirmed (bounded Proton log):** the final command was
  `['./skse64_loader.exe']`; the log records SkyrimSE.exe, the SKSE loader and
  DLL, steam_api64.dll, the Steam client, and GrassOracle.dll loading, followed
  by GrassOracle.dll unloading. It also records no graphics driver, D3D11
  swap-chain creation failure, and a Skyrim access violation at RVA
  `0xE4CC81`; `gamescope.log` is empty. These are retained private diagnostics,
  not accepted LAND observations.
- **Confirmed (executed revision; provenance boundary):** the runner revision
  used by this retained run started Gamescope with a minimal environment and
  then launched the child with another `${proton_env[@]}` whose first element
  was `env -i`. The repository does not retain an immutable snapshot or digest
  of that executed revision, so this historical fact is intentionally not
  cited to current mutable source lines. **Hypothesis/Unknown (causal
  effect):** that inner reset may have discarded display variables Gamescope
  provided to its child, consistent with the no-driver/swap-chain failure but
  not proven by the empty Gamescope log. The current checkpoint above records
  the subsequent authenticated allowlisted bridge repair. No rerun is
  authorized by this historical result.

## 2026-08-28 - F-267 hermetic Steam-client staging boundary

- Reconfirmed the retained run-01 diagnosis: the selected Proton `run` verb
  performs prefix setup and launches Wine's 64-bit `steam.exe`, while the
  installed lsteamclient modules resolve native clients from
  `$HOME/.steam/sdk64/steamclient.so` and `$HOME/.steam/sdk32/steamclient.so`.
- Pinned the current canonical Steam inputs by path, SHA-256, and exact size:
  linux64 `46520512` bytes /
  `abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7` and
  linux32 `48880896` bytes /
  `79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`. No
  Steam bytes enter the repository.
- Hardened the private HOME staging boundary to use held parent descriptors,
  O_NOFOLLOW, exclusive owner-only files/directories, bounded streaming,
  fsync, source/destination path identity, and exact post-copy digests.
  Revalidation now gates prefix init, registry work, launch, and post-cleanup
  normalization. Staging failure performs no pathname unlink/rmdir; partial
  owner-only residue is retained in the ignored private runtime root because
  identity-check-then-delete remains racy. Proton's normal `run` semantics
  remain unchanged.
- Separately hardened the prefix probe payload to the explicit argv
  `run cmd.exe /d /s /c 'exit /b 0'`, which disables AutoRun and stale
  `ERRORLEVEL` effects. This is command-status determinism, not the native
  Steam-client load diagnosis; both boundaries remain fail-closed.
- Added synthetic missing/hash/size/symlink/mutation/collision/namespace/root
  identity tests. No live Proton/Wine/Gamescope/Skyrim process was launched.

## 2026-08-28 - F-267 bounded cleanup-signal refusal taxonomy

- Added a closed scanner status-2 vocabulary for cgroup membership/held
  identity, pidfd open/send/close, exact identity revalidation, and protocol
  refusal. Status 0 (signed) and status 1 (gone) remain unchanged; the
  post-pidfd cgroup migration path is explicitly a refusal, never `gone`.
- Lifecycle parsing now discards scanner diagnostics and publishes only the
  allowlisted path/PID-free token through `CleanupFailure.json`. The
  authenticated cleanup writer accepts these tokens while retaining the
  historical `signal-failed` reason for old collision artifacts.
- Added synthetic scanner, lifecycle-EXIT writer, and unrecognized-protocol
  tests. No runtime was launched; retained run-01 artifacts remain
  immutable and this change adds no native evidence.

## 2026-08-28 - F-267 run-01 typed prelaunch refusal and diagnostic-FD repair

- The single authorized absolute-path `run-01` attempt reached the private
  Proton prefix/profile boundary but failed closed before Skyrim/Gamescope
  launch: `PrelaunchSetup.json` records `profile-attestation` /
  `child-status-unavailable`. No LAND observations, normalized envelope, or
  native terminal were produced. Private runtime diagnostics were retained;
  post-run census found no matching Skyrim/Proton/Wine/Gamescope process.
- Confirmed the hermetic `env -i` profile array discarded the diagnostic-FD
  assignment made outside the array. The shared prelaunch helper now injects
  the bounded descriptor inside leading `env -i`/`/usr/bin/env -i` arrays while
  retaining the legacy fallback, and a synthetic marker test covers this
  boundary. No runtime rerun was performed after the repair.

## 2026-08-28 - F-267 evidence/publication classification and scope hardening

- Split LAND terminal/full-log validation from exclusive result publication:
  malformed or out-of-order complete evidence is `native-log-refused`, while
  output collision/write failure is `publication-failed`.
- Hardened LAND private-root/lock admission and the shared transient-scope
  re-exec with derived canonical account/runtime-bus values and `env -i`.
  Full discovery now passes **701 tests** (**7 skipped**); no runtime launched.

## 2026-08-28 - F-267 typed native-outcome integration repair

- Extended the authenticated native-outcome writer with the two F-267
  admission-only reasons, `staging-failed` and `staged-surface-failed`, while
  preserving the existing collision stage/reason contract.
- Added truthful LAND failure transitions for missing/unreadable logs,
  post-cleanup staged-surface revalidation, terminal refusal, and final
  publication failure. Updated every active writer hash pin and added
  lifecycle-EXIT publication tests for each bounded reason. No runtime was
  launched.

## 2026-08-28 - F-267 launch admission regression repair

- Canonicalized the prefix-process scanner before publishing its uppercase
  lifecycle binding, so inherited lowercase/uppercase scanner variables cannot
  alter cleanup. Added an explicit process-free `--launch --admission-test`
  boundary that exercises this valid launch branch without cgroup, prefix, or
  runtime setup, plus hostile-environment coverage.

## 2026-08-28 - F-267 offline launch-readiness review repairs

- Pinned future `--launch` admission to the compiled controlled game, DLL,
  Address Library, and audited hashes; all identity/path overrides remain
  available only to offline synthetic preflight/stage paths.
- Reordered private-root/lifecycle setup so the shared cleanup traps are
  installed only after every capture/runtime descriptor and outcome variable is
  initialized, and before dedicated-prefix profile initialization. Prefix and
  Gamescope children now use explicit `env -i` allowlists; Gamescope is the
  canonical root-owned `/usr/bin/gamescope` at the audited SHA-256.
- Added descriptor/path/hash revalidation for the staged overlay, activation
  list, profile/launcher, and Gamescope immediately before a future launch and
  again after cleanup. Strengthened the persistent LAND lock with pre/post-open
  inode identity comparison and added bounded admission/staging outcome
  progression.
- Added synthetic shell/Python harnesses for override refusal, hostile
  environments, lock serialization, staged replacement refusal, lifecycle
  ordering, and process-free preflight. No runtime was launched.

## 2026-08-28 - F-267 offline LAND native-observation runner

- Added `scripts/run-oracle-land-texture-v2-isolated.sh`, a dedicated one-role
  (`run-01`/`run-02`/`run-03`) runner. Its `--preflight` and `--stage-only`
  modes are process-free; the future native path is explicit `--launch` and
  reuses the reviewed cgroup, prelaunch, and exact-prefix lifecycle helpers.
- Extended `tools/run_land_texture_selection_v2.py` with held canonical input
  identity checks for SkyrimSE.exe, skse64_loader.exe, GrassOracle.dll, and the
  exact private Address Library hash; exact path-free environment bindings;
  transactional fixture/activation staging; and private log holding.
- Extended the normalizer with strict complete/refused terminal detection.
  Refused native outcomes remain typed and are never coerced into observations.
- Launch admission now revalidates the complete held input set before private
  runtime creation, before any future process start, and before output
  normalization; it serializes all LAND roles with an owner-only private lock.
  Stage-only destinations are restricted to canonical owner-only
  `runtime/private/land-v2-*` overlays, and the five selected Proton inputs are
  individually hash-pinned.
- Added offline admission/activation/terminal/static-boundary tests. No
  Skyrim, SKSE, Wine, Proton, Gamescope, registry, prefix, modlist, or private
  runtime input was accessed or launched in this phase.

## 2026-08-28 - Opt-in v2 LAND native probe boundary

- Added the separately gated `GRASS_ORACLE_MODE=land-texture-v2` probe in
  `src/LandTextureSelectionProbe.{h,cpp}`. It requires exact caller-bound v2
  manifest, artifact, plugin, and role identity values after the global
  actual-module `1.6.1170.0` gate, schedules a bounded main-thread
  `CenterOnCell`/`GetLandTexture` state machine,
  and publishes either all 25 ordered rows plus one terminal event or one
  typed refusal with no rows. The default GrassOracle instrumentation and
  offline compiler are unchanged.
- Added `tools/normalize_land_texture_selection_v2.py` for bounded owner-only
  private-log normalization from ordinary mixed SKSE text/JSON streams and
  exact three-run combination. Unrelated lines are discarded; malformed or
  wrong-version probe-looking lines refuse. The v2 analyzer now distinguishes
  native-held evidence from offline analyzer input and emits bounded
  per-case/per-group observed-label classifications without inferring an
  engine rule.
- Added `tools/run_land_texture_selection_v2.py` with offline `--preflight` and
  exclusive transactional `--stage-only` paths. It stages only the synthetic
  v2 ESP and an explicitly hashed DLL input into a pre-created direct `Data/`
  overlay (`Data/<ESP>` and `Data/SKSE/Plugins/GrassOracle.dll`); it never
  launches Skyrim/Wine/Proton/Steam or reads game/profile/modlist/private
  capture inputs. The native probe's artifact hash values are caller-bound
  assertions; the runner is the external generated-byte hash binding.
- The native scheduler's 600-operation limit is a task budget, not a claimed
  one-task-per-frame timing guarantee; lifecycle timing remains Unknown.
- `kDataLoaded` now starts a bounded lifecycle-await task and checks the public
  `UI::IsMenuOpen` state, so an already-open or never-emitted menu event cannot
  silently leave the probe without a terminal outcome; duplicate events are
  idempotent.
- Added focused native-contract/normalizer/staging tests. Native execution was
  not performed; Skyrim acceptance, runtime FormID mapping, and selection
  semantics remain Unknown.

## 2026-08-28 - Versioned v2 LAND staging-candidate fixture

- Added the independent v2 manifest/contract and generator
  (`tools/land_texture_selection_experiment_v2_spec.json`,
  `tools/land_texture_selection_experiment_v2.py`, and
  `tools/generate_land_texture_selection_fixture_v2.py`). V2 freezes explicit
  BTXT/ATXT/VTXT declarations, nullable selection-relevant references, raw
  declaration order, translated query points, artifact identity, and three
  observation repetitions without embedding an engine result.
- V2 emits a deterministic uncompressed 120,978-byte project-authored plugin
  with one top-level LTEX group, canonical WRLD/type-1/type-4/type-5/CELL/
  type-6 nesting, 13 unique case CELL coordinates, one explicit adjacent
  neighbor CELL, 13 LAND records, and deterministic flat VNML/VHGT/VCLR data.
  Full-alpha and equal-layer tie cases carry all 289 VTXT positions; boundary
  queries use an interior Y coordinate. Flat signed VNML bytes are `[0,0,127]`,
  as required by project findings F-043/F-044.
  Artifact SHA-256 is
  `220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`; v2
  manifest SHA-256 is
  `e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`.
- Added production-parser and raw-hierarchy tests, translated-point and v2
  envelope binding, tamper/refusal coverage, and exact v1 replay checks. V1
  manifest/artifact identities and behavior remain unchanged; v2 supersedes
  only v1's staging suitability.
- V2 remains an offline/static staging candidate, not a native-valid plugin.
  No runtime emitter, sampler, Skyrim/Wine/Proton/Steam launch, modlist,
  private input, generated binary tracking, CGID, or publication path was added.

## 2026-08-28 - Deterministic offline LAND parser fixture

- Added `tools/generate_land_texture_selection_fixture.py`, a bounded
  project-authored generator bound to the accepted F-263 manifest digest. It
  emits an uncompressed synthetic TES4 plugin with one WRLD, 13 case CELLs,
  adjacent-boundary support CELLs, K0/K1/K2 LTEX records, 14 LAND records,
  literal alpha profiles, and duplicate BTXT/ATXT/VTXT declarations.
- Two fresh generations are byte-identical at 3,432 bytes with artifact
  SHA-256 `76e9b1ae63ec038c36a946349e434c2c679491d247ddb0386b32e67727852f97`.
  The generator refuses a changed semantic manifest digest, unsafe or
  existing output targets, final symlinks, and oversized output.
- Added production-parser round-trip coverage through `ScanPlugin`, TES4,
  CELL, WRLD, LTEX, LAND, and raw subrecord sequence decoding. No expected
  GetLandTexture result, native sampler, runtime launch, private input,
  generated binary, or publication path was added to tracking.
- The manifest's `texture_reference` field is carried as a parser-only VTEX
  declaration (the null case is VTEX=0 alongside BTXT=K0). The manifest does
  not identify VTEX as the native GetLandTexture source, so this artifact does
  not claim a native null-selection case; a future manifest revision is
  required before that mapping can be tested.

## 2026-08-28 - Offline LAND texture-selection experiment contract

- Added the bounded project-authored LAND selection specification at
  `tools/land_texture_selection_experiment_spec.json`: 13 deterministic cases
  cover zero/full/single-vertex alpha, serialized tie reversal, quadrant/
  alpha-grid/CELL boundaries, duplicate BTXT/ATXT and VTXT, missing LAND,
  null texture, and no-base inputs with center-only and ordered five-point
  requests. Its canonical payload hash is
  `c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`.
- Added `tools/land_texture_selection_experiment.py`, a held bounded
  validator/analyzer for three-repetition normalized observations. It accepts
  only K0/K1/K2/null labels, exact canonical positions/order, complete stable
  coverage, and emits bounded aggregate classifications or explicit
  ambiguity/refusal. No LAND sampler, runtime emitter, launch path, or
  publication behavior was added.
- Added adversarial privacy, duplicate-key, ordering, coverage, identity,
  nonstability, size, symlink, and no-runtime-access tests. Native
  `GetLandTexture` behavior remains unobserved and Unknown.

## 2026-08-28 - Load-order-bound NGIO FormID lists

- Added a two-stage project boundary: canonical GrassControl text/scalars are
  resolved before load order, while FormID lists bind only after explicit
  plugin headers, the FormIdResolver, and the winning-record index exist.
- Added an owning, move-safe bound-settings result with deterministic exact
  FormKey sorting/dedup and fail-closed malformed, missing-plugin,
  missing/deleted-record, style, and resource-limit blockers. Base, grass, and
  cliff lists now populate the typed normalized query settings; an empty
  texture list leaves the source's nonzero texture width inert.
- Kept nonempty texture lists refused as
  `landscape-texture-sampling-unsupported`, box/visual/native semantics and
  publication refused, and the pinned mode-assignment defect unchanged.
- Added bound-list unit coverage and a repeated synthetic CLI fixture with
  NDJSON binding provenance; canonical empty-list capsule placement/assembly
  remains unchanged.
- Closed a snapshot-integrity gap: binding now reconstructs the supplied
  headers and requires exact nonempty descriptor equality for both the
  `FormIdResolver` and `WinningRecordIndex`; same-count reordered, altered,
  or cross-snapshot inputs fail before lookup. Added exact 4,096-entry
  admission and transactional 4,097-entry refusal coverage, including the
  bound-settings-to-query move/lifetime path.

## 2026-08-28 - Endpoint-authoritative capsule repair and evidence review

- Removed the over-strict exact endpoint-Z versus redundant `verticalSpan`
  comparison from normalized mode-one capsule validation. Endpoints remain
  authoritative; finite positive span and coherent half-extents remain
  required, without introducing an unverified native epsilon.
- Added an end-to-end binary32 regression using the independently rounded
  `z=4.4666357`, `depth=6.4542613`, and `height=5.5946178` values, plus
  near-parallel, coplanar, feature-tangency, large-finite, multi-node BVH,
  invalid-AABB, shuffled-order, and pair-only first-body routing coverage.
- Verified the supplied research report's NGIO claims against the pinned
  primary source. The project continues to label hkpScale/raw-shape caching,
  Havok narrowphase tolerances, native ordering/membership, and publication as
  Unknown or refused.

## 2026-08-28 - Project-normalized NGIO mode-one capsule phantom

- Added a bounded binary64 segment/triangle capsule overlap kernel with an
  explicitly project-normalized inclusive-tangency policy and finite,
  degenerate, arithmetic, and transactional failure checks.
- Extended the deterministic collision BVH with AABB broad-phase candidates;
  normalized capsule phantoms now deduplicate intersected bodies in stable
  identity order and return truthful pair-only hits. Box phantoms remain
  fail-closed unsupported, and no phantom contact fraction/normal/position is
  invented. Successful normalized phantom batches expose their bounded
  narrow-phase candidate count as diagnostic work evidence.
- Added explicit ray-contact versus phantom-pair hit provenance validation;
  scene-query reduction consumes pair-only data only where body identity is
  source-supported.
- Admitted the strict effective NGIO mode-one canonical config subset,
  dynamically labeled capsule diagnostics, and added a repeated synthetic
  `GrassControl.ini` placement/assembly fixture with JSON validation and no
  publication/artifacts. Mode-one fallback capsules also reject a zero width
  multiplier before geometry work.
- Added ADR-0088, the normalized capsule phantom experiment, focused geometry,
  provider, query, config, and deterministic CLI coverage. Havok narrowphase,
  native scene equivalence, and collision-CGID publication remain Unknown or
  refused.

## 2026-08-28 - Explicit fail-closed NGIO collision settings

- Added a bounded pure/text and explicit-file GrassControl/NGIO collision
  settings resolver with deterministic metadata, strict canonical parsing,
  layer-mask tokenization, UTF-8/NUL/cap checks, and declared versus
  pinned-source-effective provenance.
- Added `--grass-control-ini` for collision-ray placement. It is one explicit
  path, mutually exclusive with manual ray settings, and refuses before any
  scene/plugin processing when the pinned mode defect, default cliffs, form
  lists, texture width, or other unsupported semantics would be used.
- Preserved manual normalized legacy-ray settings and added focused resolver,
  conversion, CLI-boundary, file, cap, and deterministic-failure tests.
- Routed start, per-job, and final collision diagnostics through resolved
  settings (with an explicit unresolved-mask representation), and made the
  refusal integration repeat and byte-compare both output streams while
  checking for unexpected fixture artifacts.
- Added Python-stdlib structural parsing of every line in the successful
  manual collision-ray NDJSON fixture, covering start, per-cell job, summary,
  and outcome records.

## 2026-08-26 - Capsule target-owner identity contract

- Added one shared allocation-free primitive-chain owner/block identity
  validator for the direct and nested capsule diagnostics. Null targets and
  exact selected-owner targets are admitted; non-null different AV targets
  receive the typed `target-owner-mismatch` refusal, while all block/edge
  mismatches remain `invalid-block-identity`.
- Versioned the affected aggregate diagnostic contracts and outputs as direct
  schema 10 and nested schema 11. Catalog-only schema 3 is unchanged.
- Added parser-backed null/exact-owner/different-target fixtures, identity
  mutation coverage, serialized target-relation census counters, deterministic
  stock two-master replays, and the associated research/decision records.

## 2026-08-26 - Nested compatibility and typed-refusal counter repairs

- Restored the established owner-attachment v2 status, error text, and
  failing-path sentinel when adapting shared composition failures; the richer
  composition status remains available to the v3 nested diagnostic.
- Added exact regressions for finite-composition overflow and non-finite path
  input, plus parser-owned synthetic lanes covering each constructible v3
  refusal status and aggregate counter partition.
- Strengthened main, repeated, and path-limited nested diagnostic invariants:
  assets partition into ready/refused, typed refusals sum exactly, ready rows
  retain blockers, and refusal rows retain zero placement/no composition.

## 2026-08-26 - Nested project-normalized capsule composition diagnostic

- Extracted one bounded binary64 parent*local owner-path composition seam and
  routed both owner attachment and the new nested diagnostic through it.
- Added versioned v3 nested capsule placement diagnostics. They admit only
  parser-backed direct capsule chains with exact positive-zero translations,
  +1 scales, and signed-permutation SO(3) path matrices; all unsupported
  cases retain typed refusals, blocker masks, and zero derived output.
- Added deterministic parser-backed identity-cancellation and positive-Z
  quarter-turn nested fixtures, order/domain gates, an opt-in aggregate-only
  CLI schema 9, and repeated-output integration coverage. Native/body,
  provider, scene/query, and CGID behavior remain unclaimed.

## 2026-08-26 - Schema-25 evidence review repairs

- Closed the branch-triad analyzer's repetition gate over all three quaternion
  observations. Quaternion and motion disagreement now report stable branch
  refusal reasons and cannot produce aggregate uniqueness.
- Split compact offline replay from raw native validation with an explicit
  `require_native_envelope` gate. Held schema-25 experimental and control
  validation now rejects absent, partial, and mixed native envelopes while
  preserving the offline compact summarizer path and historical schemas.
- Added adversarial regressions for quaternion/motion drift and compact,
  partial, and mixed raw envelope substitutions; repinned the schema-25
  reader, held validator, analyzer, runner, and focused test source hashes.

## 2026-08-26 - Schema-25 native branch-triad source chain (offline/static)

- Added the separately versioned schema-25 native capture envelope to the
  collision probe contract. It carries the closed `m00`/`m11`/`m22` branch,
  exact role, marker, and nine public matrix words; the final stock pine05
  control carries the envelope with all branch observations absent.
- Added authenticated schema-25 reader/held-capture validation, including
  exact fixture/role/matrix pairing, native quaternion/motion lane extraction,
  cross-mode refusal, and historical schema-24 body checks through an
  in-memory compatibility adapter. Existing schema-22/23/24 readers remain
  unchanged.
- Enabled the private derivative patcher only for the authenticated retained
  pine05 base image. It verifies the exact 57,395-byte source, source hash,
  original nine words, destination absence, no-follow ownership, atomic
  exclusive creation, changed-byte bounds, and final readback identity.
- Extended the isolated runner with one mutually exclusive schema-25 branch
  mode, closed role/order validation, private derivative staging, environment
  scrubbing, and descriptor-bound schema-25 validation. No native runtime was
  launched in this offline implementation pass; production integration stays
  false.
- Canonicalized the explicit runner `control` selector to the schema-25
  envelope's absent branch marker, rebuilt the pinned plugin, and rebound only
  schema-25 publication/validation to the resulting ignored artifact identity.

## 2026-08-26 - Schema-25 branch-triad offline selector and contract

- Added an independently authored Fraction/integer binary32 selector for
  strict trace-nonpositive `m00`, `m11`, and `m22` largest-diagonal branches.
  The bounded public search selected one distinct finite scale-one rotation
  per branch after 12,636 attempts, with 2,204/2,048/2,160 admitted branch
  samples.
- Added the versioned schema-25 role/marker contract for exactly three runs per
  branch followed by one pine05 control. The contract is diagnostic-only and
  keeps production integration false; no native run or private input was used.
- Added separate schema25 candidate-admission, aggregate summarizer, exact
  three-per-branch analyzer, and closed bytes-only derivative patcher seams.
  File creation remains refused until a reviewed native emitter/reader exists.
- The selector's closed family includes reciprocal-largest-diagonal,
  inverse-scale, standard divide, final-only, transpose, global-negation, and
  reassociated-term competitors. Each selected branch has six semantic classes
  with the reciprocal/inverse-scale pair sharing class 0; the minimum
  competing distance is one ULP.

## 2026-08-26 - Schema-24 m00 binary32 equivalence certificate

- Added the separately versioned, authenticated `schema24_m00_equivalence_certificate.py`
  and clean-room integer/rational math dependency/spec. The certificate proves
  the two exact m00 expressions have equal scalar and reciprocal exact values
  over the explicit common positive-normal root domain, under RN-ties-even with
  MXCSR rounding control `00`, FTZ off, and DAZ off.
- Exhaustive significand rounding classification found 1 exact, 4,194,554
  lower, 4,194,053 upper, and zero tie cases across all 8,388,608 significands;
  the admitted root-word count is 2,097,152,001. The canonical result digest
  is `9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.
- The claim is limited to arithmetic/output equivalence in this domain. Native
  internal order remains **Unknown** but output-irrelevant there; no runtime,
  provider, collision, CGID, production, private, or proprietary input was
  accessed.

## 2026-08-26 - Bounded offline m00 sequence-order search

- Added a separate fixed-seed, integer-binary32 search over public
  project-authored strict-m00 rotation matrices. It checks the reviewed
  operation association and all finite/rotation/candidate safety gates,
  rejects malformed/domain-edge inputs, and emits aggregate statistics and
  public separator words only.
- The bounded run admitted 512 safe matrices: all 512 reciprocal-m00 and
  inverse-rounded-scale-multiply outputs were equivalent, with zero
  separators. Corpus digest:
  `dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f`.
  The direct held/no-follow spec loader now authenticates the canonical spec
  bytes before parsing; same-owner bound replacements and held-file
  replacement/tamper are refused. Runtime is zero; schema24 capture evidence
  and production paths are unchanged.

## 2026-08-26 - Schema-24 m00 exact-three/control candidate refusal

- Completed the rebuilt-plugin m00 role tuple and pine05 absence control with
  held validation and clean terminal/cleanup/retention results.
- Added a versioned schema-24 candidate source that authenticates the frozen
  legacy candidate bytes and evaluates two explicit strict-m00 operation-order
  expressions. The 36-candidate analyzer returned
  `sequence-order-ambiguous` (two exact m00 sequences, one output class, and
  no sequence admission), so no native operation order or general converter is
  promoted.
- The bounded result digest is
  `8ea671c449ad637ad4c4a61559830bdae6c6373ede37d165aa43478644a93f53`.
  Collision, provider, compile-plan, CLI, CGID, and production behavior are
  unchanged.

## 2026-08-26 - Schema-24 plugin rebuild after m00 role-01 refusal (historical; F-250 supersedes)

- Rebuilt the Windows plugin/package in the existing pinned builder after the
  first m00 role proved that the prior schema-23 artifact was stale for the
  schema-24 emitter. The new ignored DLL is 1,431,040 bytes with SHA-256
  `400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766`.
- Rebound only the schema-24 runner, held validator, and m00 analyzer to the
  rebuilt identity. The failed `m00-typed-phase-01` root remains retained and
  excluded; a fresh `m00-rebuild-typed-phase-01..03` series and control are
  required. No replacement or retry was made after the rebuild.
- Offline CTest remains 38/38 and Python discovery remains 604 tests with 7
  skips and no failures. Native branch selection and candidate agreement are
  still **Unknown/refused**; no provider, compile-plan, CLI, CGID, GUI, or
  production behavior changed.

## 2026-08-26 - Schema-24 m00 run stopped on stale plugin artifact (historical)

- The single authorized m00 staging-only preflight completed with canonical
  setup publication, controlled-model staging, cleanup, and retention. The
  first m00 capture role then exited 1 and was retained without retry.
- Held validation classified the blocker as missing schema-24/m00 support: the
  captured DLL emitted schema 23 and no m00 marker/SetRotation target, so no
  native branch or candidate result is admitted. Roles 02/03 and the control
  remain unrun. The pinned artifact and source contract must be rebuilt and
  independently reviewed before a fresh role series.
- No provider, compile-plan, CLI, CGID, GUI, or production behavior changed;
  private captures remain ignored and untracked.

## 2026-08-26 - Schema-24 largest-diagonal-m00 discriminator (offline preflight; superseded by F-250)

- Added the separate schema-24 `controlled-owner-rotation-m00-discriminator`
  contract and a closed exact role series for one public finite row-major
  matrix whose `m00` diagonal is strictly largest and whose trace is
  non-positive. Schema 22 remains byte-for-byte frozen and schema 23 remains
  on its prior analyzer/summarizer pins.
- Added held-root/schema24 validation, an aggregate-only m00 analyzer, and a
  no-follow private derivative patcher. Public partition tests cover the
  bounded 34-candidate family, exact matrix identity, all 288 one-bit matrix
  mutations, negative-zero mutations, control-marker absence, role closure,
  and transactional patch output. The synthetic candidate partition digest is
  `147e2ab073ee74623c4d2ffe7fd44f0c4f2cdcd0f0f7cff3df11031a42d1157a`.
- The new m00 roots are absent and no runtime, staging, capture, or private
  evidence was created by this checkpoint. Native branch selection and
  candidate uniqueness therefore remain **Unknown/refused** pending the
  separately reviewed schema-24 controlled run. No provider, compile-plan,
  CLI, CGID, or GUI path is changed.


## 2026-08-26 - Catalog-derived direct-capsule placement diagnostic (offline)

- Added the bounded `nif-catalog-to-native-capsule-placement-diagnostic-v2`
  index. It evaluates decoded catalog assets once in catalog order, requires a
  single coherent direct capsule chain and an exact no-composition owner path,
  and routes ready values through the existing owned owner-rotation/capsule
  placement seams. Primitive semantic-blocker masks are retained on every
  diagnostic chain entry; ready candidates must retain a nonzero mask.
- Full collision-selection output is now diagnostic schema 8 with aggregate
  bounded-candidate counters and semantic-blocker aggregates;
  `--catalog-only` schema 3 remains unchanged. No native-readiness claim is
  made by the new fields.
  Synthetic parser-backed tests cover identity, positive-Z, trace-positive,
  capsule/radius, path, and unsupported-rotation gates. No runtime or
  production/provider/collision/CGID integration was performed.
- General owner conversion, nested composition, native scene semantics, and
  production equivalence remain **Unknown/refused**. See ADR-0079.
- The parser-backed catalog test now covers all 288 trace-matrix bit flips,
  negative-zero/transpose/nonfinite rotations, owner/path/chain gates,
  capsule radius and translation-padding refusals, and zero derived output.
  The collision-preflight CTest invokes the real selector twice and checks
  deterministic schema-8 aggregate output plus the unchanged schema-3
  catalog-only output.
- Added a source-level reachability guard proving that this adapter is called
  only by the aggregate selector and its own parser-backed tests; production
  providers, compile plans, CGID/generation, runtime plugin, and GUI remain
  disconnected.

## 2026-08-26 - Exact trace-positive owner-matrix bridge seam (offline)

- Extended the isolated `NativeOwnerRotationBridge` with one exact public
  trace-positive row-major matrix. Its reciprocal binary32 operation order is
  evaluated through shared integer primitives and then the existing owned
  SetRotation v2 bridge; identity and positive-Z quarter-turn paths are
  unchanged.
- Added exhaustive 288 single-bit refusal coverage, primitive boundary tests,
  and a test-only C++/Python aggregate parity probe. The bounded probe hashes
  its actual accepted result; the controller authenticates the pinned
  candidate-tool bytes before compilation, derives the reciprocal reference,
  and checks a distinct divide-by-rounded-scale competitor. The result is 4
  quaternion lanes and 9 motion lanes with digest
  `1c9c058ff46d6c4f`. No runtime/capture command or production/provider/
  collision/CGID integration was performed.
- The seam remains exact-matrix-only; arbitrary conversion, native ownership,
  composition, collision semantics, and production equivalence remain
  **Unknown/refused**. See ADR-0078.

## 2026-08-26 - Typed-phase exact-three/control candidate result (one bounded unique candidate)

- Exactly three fresh typed-phase controlled trace runs and one fresh pine05
  control completed sequentially after held validation. All exited 0; setup
  and terminal outcome artifacts used the canonical SHA-256 identities
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
  `a8f183e08a8efa5e328f5dbf8cf5e02693fe57152183973a335b0f6449200e8e`.
- The bounded analyzer result is
  `trace-positive-owner-rotation-candidate-unique`: the reciprocal trace
  candidate matched 12/12 quaternion and 27/27 motion lanes, while the
  divide-by-rounded-scale candidate matched 9/12 and 15/27. Result digest:
  `107e38659e873b7630a1873aeeb9d47c9f186d61d6920de98e06df825146fa7a`;
  source identity digest:
  `49952af5ee00a6c4363c06a8aa537136df3fe584eb84f7cc1881fc7d7617460f`.
- Cleanup was clean after every run, with no `CleanupFailure`, owned survivor,
  or `ogc` unit. This is Confirmed only for the pinned runtime/plugin and one
  public trace-positive matrix; production integration remains false. General
  conversion, ownership/composition, collision, and CGID semantics remain
  unproven. No additional runtime is authorized by this entry.

## 2026-08-26 - Preceding controlled-model staging-only live confirmation and typed-phase role reset

- Exactly one fresh `--prelaunch-staging-only --stage-controlled-owner-model`
  run completed selected-Proton setup/profile, fresh-prefix initialization,
  registry add/readback, controlled-model staging, authenticated setup
  publication, and cleanup-before-retention, then exited before a Proton game
  launch or Skyrim. Its canonical 150-byte setup artifact has SHA-256
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
- The controlled model, plugin, and Address Library identities matched
  `2ca6649a02b1e3edb4a8075c449a176ae08d983f482199e106741b32d4df40b1`,
  `8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0`, and
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
  No native/capture artifact, `NativeRunOutcome`, `CleanupFailure`, or game
  launch was produced; no owned runner/launcher/game process or unit
  remained. The prior post-staging-01 publisher phase remains Unknown.
- The trace analyzer now accepts only the fresh exact role series
  `20260826-owner-rotation-trace-typed-phase-01`, `-02`, `-03`, and
  `20260826-owner-rotation-trace-typed-phase-pine05-control-01`; original,
  retry, and post-staging names are rejected before evaluation. The next
  reviewed action was exactly one typed-phase-01 trace, with later roles
  conditional on predecessor success and cleanup. The subsequent exact-three/
  control result is recorded in the current entry above.

## 2026-08-26 - Typed setup-publisher phases and controlled-model staging-only path (offline/static)

- The shared authenticated telemetry loader now exposes only three bounded
  internal failure statuses: sensitive-FD boundary (`120`), source
  authentication/loader (`121`), and publisher execution/write (`122`). The
  prelaunch helper maps them to the corresponding allowlisted launch reasons
  `telemetry-sensitive-fd-boundary-failed`,
  `telemetry-source-authentication-failed`, and
  `telemetry-publisher-execution-failed`; unexpected failures retain the
  generic `telemetry-publication-failed` fallback.
- Authenticated publishers now execute in a child and require an exact private
  completion token plus a clean zero wait status. Low-level exits, signals,
  arbitrary `SystemExit` values, and exceptions cannot select phases `120` or
  `121`; this is an exact-source trust boundary, not a sandbox for malicious
  pinned source bytes.
- Added `--stage-controlled-owner-model`, valid only with
  `--prelaunch-staging-only` and the pinned pine05 model. The existing
  descriptor-bound controlled-model staging child is now exercised by an
  offline full-shaped fixture through authenticated setup publication. It
  does not enable trace capture or reach Gamescope, the headless launcher, a
  Proton game launch, or Skyrim; selected-Proton setup operations still run
  inside the fresh isolated prefix, including selected-Proton verify-only/
  profile, prefix initialization, and registry add/readback setup operations.
- Current writer pins are setup
  `86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
  native
  `2358d8abbd235e233185579888054b4b6540eb626cf37809b0d7c2899d45b2dc`.
  Focused prelaunch/native coverage ran 84 tests and the collision-mode shell
  harness passed. No runtime or capture command was run for this repair; the
  separate post-staging-01 failure remains the retained Unknown described
  below. That controlled-model staging-only run is recorded in the current
  entry above; F-244 subsequently records the completed typed-phase
  exact-three/control sequence.
- The dependent static readers were re-pinned once through the authenticated
  chain after the writer update: corpus validator
  `c3186fb8b703847b09ee3aed0b5c3328a05cb85e725fa4e82bfc447d9b3733a6`, static
  IR `bcc081c9df5770f640bae8fcb848d48be6a772dc9747d0874f091fb1ccb84752`,
  static spec `b312315ca5eb2555caa4506fc239f0f6029f8b4beca1dc17223e3832106dd409`,
  admission `d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8`,
  candidate `b4892a2c49842b40d95abd4023edf8ad46c2c4b82fce2dd2b1ba715fb56023c0`,
  and numeric source `0db9e21635b8ebffe96d9aebb5007c537785691e19d1d6059644030fea6f0797`.

## 2026-08-26 - Historical post-staging schema-23 trace-role migration (superseded)

- Rebound the controlled trace analyzer to the new closed role series
  `20260826-owner-rotation-trace-post-staging-01`, `-02`, and `-03`, plus
  `20260826-owner-rotation-trace-post-staging-pine05-control-01`.
- The previously retained original and `retry-*` roots remain historical
  failure evidence and are rejected by the analyzer; no existing private root
  was reused. Schema 23, emitter/plugin, validator semantics, candidate
  formulas, and exact-three/control ordering are unchanged.
- This was an offline identity-only repair; no runtime or capture command was
  run. The post-staging names are now retired because the first role became
  retained failure evidence; the current typed-phase role reset and next
  action are recorded in the entry above.

## 2026-08-26 - Live staging-only boundary confirmation (one approved run)

- One fresh `--prelaunch-staging-only` run exited 0 after the full normal
  prelaunch path published the canonical owner-only setup artifact:
  `staging-preconditions/success/child_status=0/reason=setup-complete`.
- The retained setup artifact is 150 bytes with SHA-256
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
  Cleanup completed before retention, with no owned runner/game survivor or
  `CleanupFailure` artifact. The isolated private prefix contained one
  registry match; this is not a claim that registry state was absent, and no
  user Steam/Skyrim prefix was touched.
- No `NativeRunOutcome`, native capture, `SHA256SUMS`, Gamescope, Proton game,
  or Skyrim launch occurred. The prior full-mode-only telemetry-publication
  cause remains **Unknown**. This removed the staging-only handoff blocker;
  F-244 subsequently records the completed typed-phase exact-three/control
  sequence.
- The offline signal-finalizer regression now covers both status 130 and 143;
  focused prelaunch/native coverage is 80 tests.

## 2026-08-26 - Full prelaunch staging-only diagnostic boundary (offline/static)

- Added mutually exclusive `--prelaunch-staging-only` routing through the
  full fresh-prefix, registry, asset/config staging, and authenticated setup
  publication path, with an explicit exit before Gamescope/headless launch.
- Successful staging-only setup disables native terminal publication, then
  proves cleanup before retention and emits no `NativeRunOutcome` success.
  Setup-writer failures retain the bounded
  `launch/telemetry-publication-failed` classification.
- Offline mode, lifecycle, sentinel, cleanup/retention, publisher-failure,
  and signal-finalizer tests pass. The live boundary result is recorded above;
  this static entry does not promote native, schema23, collision, or CGID
  behavior.

## 2026-08-26 - Authenticated telemetry publisher boundary (offline/static)

- Prelaunch setup and native terminal outcome publication now execute only
  verified in-memory bytes through one shared O_NOFOLLOW/CLOEXEC loader. The
  loader bounds source size at 4 MiB, checks owner/mode/hash and held/path
  identity before and after the read, closes the source descriptor before
  compile/exec, and preserves only the capture-directory descriptor across
  the publisher boundary.
- The runner pins `write_collision_prelaunch_setup.py` at
  `86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
  `write_collision_native_outcome.py` at
  `121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`.
  Loader/precondition/write failures remain fail-closed and retain the
  allowlisted `telemetry-publication-failed` classification.
- Offline publisher, mutation, namespace, FD-closure, lifecycle, and signal
  tests pass (75 focused tests; full Python discovery 580 ran, 6 skipped). No runtime or capture command was run; the prior setup-only
  success and one typed retry refusal remain the only current live evidence.

## 2026-08-26 - Setup-only pass and truthful controlled-trace refusal

- Exactly one fresh setup-only diagnostic passed with bounded
  `registry-readback/success/setup-only-complete` status and child status 0;
  it produced no native/capture artifact or registry residue.
- Exactly one fresh retry-series controlled trace then exited 125. Its
  terminal artifact now truthfully records
  `launch/telemetry-publication-failed`, with body/cleanup/retention
  `125/0/0`; no trace or stock-control run followed. The precise child cause
  remains Unknown by the privacy boundary.

## 2026-08-26 - Authenticated static-tool pin-chain repair (offline/static)

- Rebound the numeric-domain and semantic readers to the current static-IR
  specification and admission-source digests after the telemetry contract
  update. The focused numeric/evidence packet now passes 170 tests with 5
  skips; no runtime retry was made.
- The retained schema-22 evidence and schema-23 runtime boundary remain
  unchanged. This is provenance hardening, not new native evidence.

## 2026-08-26 - Exit-125 prelaunch telemetry distinction (offline/static)

- Traced the prior controlled-trace refusal: the runner enabled native
  terminal telemetry before setup, and a setup-publication failure could leave
  no `PrelaunchSetup.json` while the EXIT trap retained the generic
  `launch-failed` reason. The retained runtime state shows the transaction had
  reached staged state, but the exact writer failure is not recoverable from
  the privacy-safe artifact.
- Setup writer/prelaunch helper failures now set an allowlisted
  `telemetry-publication-failed` native outcome instead of being conflated with
  game launch failure. A temporary failing-writer regression proves the
  distinction without retaining paths, commands, or streams.
- Updated authenticated source pins transitively. No runtime retry has been
  made; schema22 remains frozen and schema23 evidence remains Unknown.
- The retained failed trace root is not reusable; the analyzer now requires a
  fresh explicitly named retry series for any later exact-three/control run.

## 2026-08-26 - Controlled trace run 01 refused before evidence publication

- The first authorized schema-23 controlled owner-rotation trace attempt
  terminated with outer status 125 and bounded native outcome
  `body=125/cleanup=0/retention=0`, reason `launch-failed`.
- No setup, trace, or stock-control evidence was admitted; the failure root
  remains ignored/private, no retry was made, and the remaining two trace
  attempts plus stock control were not run. No owned Skyrim/Wine/Proton
  process or runner unit remained after cleanup.
- The schema-23 candidate discriminator therefore remains **Unknown/refused**;
  schema-22 historical evidence and its frozen digest are unchanged.

## 2026-08-26 - F-133 reciprocal-trace candidate (offline)

## 2026-08-26 - Schema-23 controlled trace boundary (offline/static)

- Kept collision evidence schema 22 frozen as the historical SetRotation
  experiment/control grammar and preserved its validator, aggregate digest,
  and admission pins.
- The new controlled trace discriminator and fresh stock-control output now
  use schema 23. Readers accept schema 22 only without the trace marker and
  require the marker fields for schema-23 trace roles; mixed or malformed
  records fail closed.
- Rebuilt the pinned Windows plugin for the schema-23 emitter
  (`8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0`,
  1,428,992 bytes). At that static checkpoint no controlled runtime run had
  occurred; the later first attempt is recorded above as launch-refused and
  produced no valid evidence. Trace-candidate agreement remains **Unknown**.

## 2026-08-26 - F-133 reciprocal-trace candidate (offline)

- Added exactly one closed row-major trace-positive candidate using the
  historical reciprocal expression: binary32 barriers for trace, `trace+1`,
  square root, `0.5/root`, skew-times-reciprocal, and `root*0.5`.
- The retained authenticated 7-role/21-root corpus now has 34 candidates,
  zero exact candidates, and summary digest
  `bece91caa5dc57b0b7c6fc9bfd069b7aeaf828b2d7c029c9f1281dcf2c2a6d2d`.
  The reciprocal candidate is exact for 5/7 roles with 23/24 quaternion and
  54/54 motion lanes, but one trace-ineligible record refuses; it is not
  promoted or wired to production.

## 2026-08-26 - Pre-F-133 exact rational owner-rotation competitors (offline)

- Replaced the two previously refused candidate slots with exact integer/
  rational evaluators: final-only-rounding textbook branches and direct
  component-sqrt/copysign. Rational square-root rounding uses midpoint-square
  comparisons, ties-to-even, signed-zero policy, and explicit nonzero-
  subnormal/nonfinite/negative-radicand refusal.
- Direct copysign now preserves the sign bit of each exact binary32 skew
  subtraction, including negative zero; final-only exact-rational zero is
  explicitly canonical positive zero. Added all-three-skew signed-zero and
  deterministic randomized ratio differential coverage.
- The unchanged authenticated 7-role/21-root corpus remains fail-closed:
  candidate family 33, zero exact candidates, and `no-exact-candidate`.
  The focused suite also covers both signs of public quarter turns, strict
  branch ties, and zero/one/multiple exact-result taxonomy. No generalized
  converter or production/native integration was promoted.

## 2026-08-26 - Pre-F-133 owner-rotation discriminator duplicate-root hardening

- Tightened the owner-rotation candidate admission gate to require each role's
  exact canonical `-01/-02/-03` suffix set once and all 21 held root
  identities to be globally distinct before any record or candidate
  evaluation. Duplicate paths, missing/repeated suffixes, and cross-role inode
  aliases now fail closed.
- Added focused duplicate-root and held-inode regression tests. The canonical
  retained result is unchanged: seven groups, 33 candidates, zero exact
  candidates, and `no-exact-candidate`.

## 2026-08-26 - Bounded owner-rotation candidate discriminator (offline)

- Added the descriptor-bound `tools/admit_owner_rotation_candidates.py` and
  closed `tools/owner_rotation_candidate_spec.json` for the retained three-run
  schema-12/13/14 owner-world rotation groups. It authenticates exact role,
  fixture, schema, legacy manifest, owner/mode/identity, duplicate-key, finite
  matrix, quaternion, and native-motion fields before evaluating candidates in
  memory.
- The capped family contains 33 deterministic row-major/transposed,
  trace/diagonal, sign, normalization, exact final-only, and exact
  component-sqrt competitors. Its retained diagnostic result is fail-closed:
  seven admitted groups, three runs each, q0/q1 agreement 7/7, zero exact
  candidates, and refusal `no-exact-candidate`.
- No generalized converter or production/native bridge behavior was added.
  Serialized rigid quaternion input remains excluded; engine ownership,
  nested composition, and collision/provider/compile-plan/CLI/CGID semantics
  remain Unknown/refused.

## 2026-08-26 - Bounded owner-rotation bridge for capsule placement (offline; historical baseline)

- Added the isolated `NativeOwnerRotationBridge` seam. Exact identity and
  exact positive-Z quarter-turn owner matrices now name their documented XYZW
  quaternion words and route through the owned SetRotation numeric v2 bridge.
- Removed the capsule diagnostic's hard-coded motion-matrix outputs. It now
  checks padded-column positive-zero lanes and fails closed on lookup or
  arithmetic refusal; local fields and serialized rigid translation behavior
  remain unchanged.
- This was the two-input diagnostic lookup baseline; the exact trace-positive
  extension is recorded at the top of this changelog. General matrix conversion,
  native ownership, collision/provider/compile-plan/CGID behavior, and
  production integration remain refused.

## 2026-08-26 - Numeric bridge v2 and authenticated 468/468 mapping (offline)

- Corrected the earlier compare diagnosis: the three repeated refusals were
  `inputComponentOutOfSupportedDomain`, not intermediate-subnormal results.
  The bridge contract is now v2 with exact finite-normal-or-zero input
  `abs(component) <= 2`, one-ULP-outside refusal, proven graph envelope `17`,
  and conservative ceiling `32`.
- Pinned the reviewed compare-probe binary internally instead of trusting a
  caller-supplied digest, removed the parent-visible inheritable-FD window, and
  added closed per-status refusal tokens to the compare protocol.
- Added a malicious-valid-protocol probe regression: a temporary executable
  that emits a syntactically valid matched stream is rejected by the internal
  binary pin before execution, even when it supplies its own digest.
- The retained read-only schema-22 comparison now succeeds with `468/468`
  lanes, zero refusals, zero mismatches, and comparison digest
  `6d973808c8f698f48e1b284367dbf3032d9438348633ae2b74ece22a9b938053`.
  This remains source-to-bridge numeric evidence only; native ownership,
  engine semantics, collision behavior, and production integration remain
  outside the claim.

## 2026-08-26 - Superseded v1 schema-22 C++ bridge comparison seam (offline)

- Added the development-only `offline_set_rotation_numeric_bridge_compare_probe`
  and `tools/compare_set_rotation_bridge.py`. The controller authenticates the
  exact four-role schema-22 admission, keeps 39 source/output records in
  memory, and sends them through a held, hash-pinned C++ bridge descriptor.
  The protocol is fixed-width, ASCII-only, capped, index-checked, and emits no
  words, addresses, paths, or private capture content.
- Historical v1 result: the retained diagnostic failed closed at `432/468`
  lanes with one `inputComponentOutOfSupportedDomain` refusal in each pine04
  run. The v2 contract corrected the bound to `abs(component) <= 2` and now
  supersedes this result. No runtime or capture command was run.

## 2026-08-26 - Tracked C++/Python numeric bridge parity harness (offline)

- Replaced the ad-hoc parity probe with the tracked
  `offline_set_rotation_numeric_bridge_probe` and bounded Python harness.
  CTest now reproduces exactly 500 public vectors from seed `0x13579bdf`,
  including explicit boundary/refusal records, and compares accepted words
  bit-for-bit through the authenticated numeric-domain seam.
- Added closed parser/comparator negative tests for malformed, truncated,
  oversize, too-many-record, invalid-word, and unexpected-status output. The
  core bridge and all native/production boundaries are unchanged.

## 2026-08-26 - Superseded v1 owned-buffer C++ SetRotation numeric bridge (offline)

- Added `ogc::EvaluateSetRotationNumericBridge`, a production-language,
  numeric-only foundation with a copied four-word input and distinct owned
  twelve-word output returned by value. The bridge is allocation-free,
  word-oriented, and exposes only bounded refusal statuses or exact output
  words.
- Ported the authenticated helper graph with fixed-width integer binary32
  nearest-even operations, exact shuffle/sign-XOR/scalar-lane/store order,
  finite-normal-or-zero intermediate checks, and the component/envelope
  bounds from the approved numeric certificate. Added CMake/CTest parity and
  refusal coverage using public vectors independently generated by the
  Fraction oracle. No collision, provider, CGID, native-object, or runtime
  behavior changed.

## 2026-08-26 - Superseded v1 numeric safe-domain reference (offline)

- Corrected the independent Fraction oracle at the largest-subnormal to
  least-normal boundary: exact ties-to-even and values above the midpoint now
  accept the least normal, while values below that round to a nonzero
  subnormal and refuse. Added both-sign boundary cases and bit-exact signed-
  zero output comparisons.
- Added temporary-fixture tests for the generic authenticated loader's
  admission-source symlink, writable-mode, oversize, and post-open namespace
  replacement refusal. The numeric tool/spec/certificate and admitted scope
  are unchanged; no runtime or capture command was run.

## 2026-08-26 - Superseded v1 general numeric SetRotation safe-domain certificate (offline)

- Added the authenticated `tools/set_rotation_numeric_domain.py` certificate
  and its tracked numeric-domain artifact. It machine-checks the complete
  40-instruction helper order, named zero/one/sign-mask constants, and a
  conservative magnitude envelope of `5` below the `2^3` ceiling.
- The disconnected numeric seam accepts finite binary32 inputs with signed
  zero and `abs(component) <= 1`, while refusing nonfinite/nonzero-subnormal
  inputs and any non-normal intermediate or output. Every arithmetic operation
  remains explicitly binary32 nearest-even with no FMA or reassociation.
- This is numeric-only diagnostic evidence. The existing exact-corpus
  evaluator remains exact-corpus-only; native ownership, engine semantics,
  collision/provider/CLI/CGID integration, and production reachability remain
  refused. No runtime or capture command was run.

## 2026-08-26 - Corpus-admission interface and loader test hardening

- Clarified that authenticated historical adapter evidence is required for
  successful corpus-bounded admission; omission remains a bounded refusal.
- Added descriptor-loader adversarial tests for source hash/content mutation,
  writable mode, symlink, and post-open entry replacement. The exact-corpus
  evaluator test now compares all 13 returned output tuples directly against
  the held expected slices. No evidence scope or runtime behavior changed.

## 2026-08-26 - Schema-22 corpus-bounded SetRotation admission (offline)

- **Confirmed by one read-only authenticated admission:** the exact schema-22
  set (three pine04 experiment roots plus the pine05 absence control) passes
  the static/helper, adapter/layout, constant/MXCSR, candidate, and observed
  caller-local range gates. The bounded result is
  `semantic-admission-corpus-bounded`, `evaluator_admissible=true`, with
  `468/468` model lanes and range proof digest
  `6d06357058aa08f00a984805ce7d5095b048847df0adfe9d015aeeaac4dbcad8`.
- The disconnected evaluator now authenticates admission and accepts only
  exact membership in the declared 13-sample schema-22 corpus. Forged proof
  flags, one-bit mutations, arbitrary inputs, and missing adapter evidence
  remain refused. No production/provider/collision/CGID path imports or
  invokes it.
- This promotes only the exact controlled corpus diagnostic seam. General
  quaternion inputs, native ownership, complete SetRotation/engine semantics,
  and production collision/CGID equivalence remain **Unknown/refused**.

## 2026-08-26 - Schema-22 exact-three pine04 plus pine05 control accepted

- **Confirmed:** the exact-four held validator accepted three distinct
  experiment-only pine04 roots and one distinct pine05 absence-control root:
  schema 22, `agreement=true`, `absence_verified=true`, and
  `pine04_runs=3`.
- The bounded normalized-summary digest is
  `4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154`; the
  common source-identity digest is
  `67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f`.
  Each accepted run has canonical setup and terminal outcome `0/0/0`, exact
  schema-22 range evidence, and clean cleanup/retention with no owned
  survivors or cleanup-failure artifact.
- The initial sequential collection accidentally reached the control before
  A3; no control was repeated. A3 was then collected once in the fresh leaf
  and the exact-four validator accepted all four distinct roots. This is
  recorded as operational history, not as additional evidence.
- The accepted claim remains narrow: repeatable normalized schema-22
  SetRotation experiment evidence for pine04 plus pine05 absence. Native
  ownership, complete engine semantics, evaluator promotion, and production
  collision/CGID equivalence remain **Unknown/refused**.

## 2026-08-26 - First schema-22 Phase-B pine04 experiment run (one-run evidence)

- **Confirmed:** exactly one fresh experiment-only pine04 run using the
  rebuilt schema-22 DLL exited 0. Held validation accepted the ready
  `treepineforest04.nif` record, the fixed caller-local range observation kind,
  13 samples, source/destination sizes 16/48, 13/13 pre/post checks, and zero
  overlap/overflow/refusal counts. Constants/MXCSR evidence was present and
  every ABI-observer field was absent.
- The bounded one-run semantic digest is
  `30b25c565b0f05e13c04ecde2245f2d73805c7b62c7b50d7d9744bdc04fde188`; log,
  manifest, setup, and terminal-outcome digests are recorded in the build
  report. Setup and outcome are canonical successes (`0/0/0`), cleanup and
  retention are zero, no `CleanupFailure` or registry transport remnant
  remains, and no owned Skyrim/oracle process or `ogc-*` unit remains.
- This is one-run supporting evidence only. Exact-three pine04 agreement and
  the pine05 absence control remain **Unknown/pending**; evaluator and
  production collision/CGID paths remain refused.

## 2026-08-26 - Schema-22 Windows plugin rebuild and pin preflight (offline)

- **Confirmed:** the pinned `localhost/grass-oracle-builder:latest` image
  (`f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5`,
  digest `sha256:55e7e2d5a87947428d369ef1608962ac7736b13e3d9af767ffcb3b19cdc8120a`)
  rebuilt the Windows plugin target containing `src/CollisionProbe.cpp` with
  `VCPKG_MAX_CONCURRENCY=4` and build parallelism 4.
- The ignored build output is a 1,427,456-byte `GrassOracle.dll` with SHA-256
  `f2aed6201be7ea15c12984f96b0e4871c9040efb1138b554e2bda15e27dac47b`; the
  package is 489,449 bytes with SHA-256
  `4ace83b5dae872992cfb6eb50e32897477d4357a674361b8ed30536efb64ed2a`.
  Collision schema-22 runner, manifest, capture-validator, and evidence-set
  pins now accept only the rebuilt DLL identity; the historical `65ae...` DLL
  identity is rejected.
- This was a build/package and offline pin-propagation checkpoint only. No
  deployment, profile mutation, runtime launch, capture, or native observation
  occurred; runtime schema-22 range evidence remains **Unknown/pending**.

## 2026-08-26 - Schema-22 Phase-A caller-local range non-alias contract (offline/static)

- Bumped collision evidence to schema 22. Experiment-only records now carry
  the fixed kind `verified-caller-source-destination-range-nonalias`, 13
  samples, source/destination sizes 16/48, exact pre/post accepted counts,
  and bounded overlap/overflow/refusal counters; no address-derived value is
  serialized.
- C++ derives checked integer half-open ranges immediately around each of the
  13 synchronous SetRotation calls. C++/Python serializers, digests,
  validators, evidence-set checks, and tests require the same exact contract;
  pine05 and non-experiment records require the group absent/zero/empty.
- This is a Confirmed implementation/test contract only. No schema-22 runtime
  capture was run, schema-21 private evidence was not relabeled, and the
  evaluator remains refused. A reviewed Phase-B run must collect fresh
  schema-22 pine04 experiment records plus the pine05 absence control.

## 2026-08-26 - Independent binary32 sqrt/division validation (offline/static)

- Replaced the prior structurally similar sqrt/division test oracle with an
  exact rational reference that brackets the significand independently and
  decides ties by comparing against the adjacent midpoint. Square-root tests
  use the exact squared-midpoint predicate `4*S` versus `D*(2*q+1)^2`;
  division tests use direct adjacent-binary32 midpoint comparison.
- Added explicit midpoint-parity, carry/exponent-boundary, signed-zero,
  normal-limit, refusal, and deterministic random-normal coverage. Production
  tools were unchanged; the four-root result remains `468/468` with evaluator
  refusal at the native non-alias boundary.
- Removed no runtime evidence and performed no Skyrim, Proton, Wine,
  Gamescope, capture, or production-path work.

## 2026-08-26 - Authenticated adapter/layout and exact numeric-boundary hardening (offline/static)

- Reworked the retained SetRotation adapter analyzer to read the historical
  log and its six-entry manifest through held no-follow descriptors, with
  owner/mode/size/identity/readback checks and exact historical pins
  `cf772b3f140ce0ae7b45f0593ea5895c162b5972c8b96a239913599ac9101cea` and
  `772b4db1ccbf7248a9ddf746cc7915af60dd5db8fbb233811ecc9a955a25fd01`.
- Replaced the decoder's mutable named temporary with a sealed Linux memfd
  passed only as `/proc/self/fd/N`; decoder output is streamed with a hard cap
  and timeout. The analyzer now authenticates five CommonLib header files by
  exact SHA-256 and derives the layout binding from parsed field/static-assert
  evidence. No unauthenticated CommonLib commit claim is emitted.
- Kept adapter attribution limited to the authenticated controlled path and
  the evaluator refused at `source-destination-nonalias-unproven`. The exact
  binary32 normalize-first and transposed competitors remain bounded
  diagnostics with stable `80/80/80` and `91/91/91` mismatches.
- Added sealed-descriptor mutation/oversize decoder tests, exact binary32
  square-root/division differential tests, and an MXCSR regression proving
  bit 7 is the invalid-operation exception mask (not a reserved bit).
- Offline only: no Skyrim, Proton, Wine, Gamescope, native runner, capture
  mutation, hook, proprietary artifact, or production/provider/collision/
  CGID linkage.

## 2026-08-26 - Bounded SetRotation adapter attribution and normalize-first rejection (offline/static)

- Added `tools/analyze_set_rotation_adapter.py`, a no-follow, owner-checked,
  bounded private-window analyzer. It authenticates the retained two leaf
  ranges, decodes only normalized instruction semantics, verifies the direct
  tail chain and INT3 boundaries, and binds the source call/capture contract
  to the pinned CommonLib declaration layout. It emits no raw bytes or private
  paths and is loaded by the admission tool only after its source hash is
  authenticated.
- The exact adapter graph is now bounded evidence for the controlled path:
  entry `RCX=hkpMotion*`, `RDX=caller quaternion address`; implementation
  `R8=hkpMotion*+0x20`, `RCX=hkpMotion*+0x50`; helper stores remain the three
  transform-column offsets. External capture attribution is closed only for
  this source/layout-bound path. Source/workspace pointer non-alias remains an
  inference and the diagnostic evaluator remains refused.
- Implemented explicit integer-significand binary32 normalize-first and
  normalize-first-transposed competitors with per-operation nearest-even
  rounding, bounded finite-domain refusal, and stable private mismatches of
  `80/80/80` and `91/91/91` lanes. The complete candidate inventory is now
  evaluated and unique on the approved corpus; this is rejection evidence,
  not semantic or production promotion.
- Added adapter/parser/source-pin and semantic-admission tests. No runtime,
  capture mutation, hook, proprietary artifact, or production/provider/
  collision/CGID linkage was used.

## 2026-08-26 - SetRotation ownership and candidate uniqueness remain refused (offline/static)

- Added a machine-checked path-local caller/helper provenance pass. It binds
  caller-supplied `RDX` forwarding, the helper destination to `RCX=R8`, the
  `RDI=R8` workspace alias used by later stores, all three helper store
  offsets, and the absence of caller overwrites after the call. Adapter origin
  remains unproven; no controlled-input label is accepted without that proof.
- Added a bounded named competitor inventory covering normalization, layout,
  lane and constant-slot association, arithmetic ordering, MOVHLPS direction,
  SHUFPS direction, and sign-mask variants. The exact private set has stable
  nonzero mismatches for every implemented competitor; normalize-first remains
  unsupported until a safe bit-level model exists, so uniqueness is not
  admitted.
- The descriptor-bound result remains evaluator-inadmissible and disconnected
  from collision/provider/compile-plan/CLI/CGID paths. No runtime, capture
  mutation, private value, or proprietary artifact was used.

## 2026-08-26 - SetRotation semantic admission remains disconnected and refused (offline)

- Added `tools/admit_set_rotation_semantics.py` and focused tests. The tool
  authenticates the exact three held pine04 roots plus the pine05 absence
  control, reuses the held evidence-set boundary, and keeps native words in
  memory. Its bounded result classifies the authenticated constant vectors and
  stable ambient MXCSR state without publishing words, samples, raw MXCSR, or
  private paths.
- The clean-room bit-oriented candidate executes the pinned SSE operation graph
  with explicit binary32 rounding and matches all `468/468` lanes across the
  three private experiment records. This is a diagnostic corpus result only;
  the candidate remains refused because caller ownership is path-local and
  competing candidate rejection is not yet proven. The existing public
  evaluator therefore remains unconditionally fail-closed.
- No collision/provider/compile-plan/CLI/CGID linkage, native run, capture
  mutation, proprietary artifact, or raw private value was added.

## 2026-08-26 - SetRotation semantic admission requires exact constant bits (offline)

- Tightened named constant patterns so every nominal-zero lane is exactly
  positive zero. Negative zero is refused rather than canonicalized because
  XORPS observes the sign bit. Added structured trace checks for all six
  SHUFPS immediates, MOVHLPS source-high-to-destination-low behavior, scalar
  lane operations, and the three output stores.
- Added synthetic source/root refusal and one-bit model-mismatch tests. The
  approved held set still produces `468/468`; evaluator promotion remains
  refused at caller ownership and competing-candidate gates.

## 2026-08-26 - Static SetRotation helper IR remains fail-closed (offline)

- Added the bounded normalized helper/caller specification
  `tools/set_rotation_static_ir_spec.json` and verifier
  `tools/set_rotation_static_ir.py`. It binds the approved evidence digests,
  helper/implementation byte hashes, RVAs, complete normalized instruction
  order, shuffle masks, constant-read order, result stores, direct call, and
  post-call boundary. It authenticates the canonical decoder and corpus
  validator sources through held no-follow descriptors. The caller record
  accounts for the reviewed 37-entry bounded instruction inventory without
  retaining code bytes.
- Added `tools/set_rotation_internal_evaluator.py` and focused tests. The
  binary32 input seam accepts signed zero, rejects non-finite/nonzero-subnormal
  inputs, then refuses evaluation because constant semantic association and
  MXCSR/safe-domain proof remain Unknown. No arithmetic candidate is promoted
  and no production/provider/collision/CGID path is reachable.
- This was an offline static change only. No Skyrim, Wine, Proton, Gamescope,
  native runner, new capture, private raw constant, or proprietary artifact
  was used or added.

## 2026-08-26 - Static-proof provenance hardening (offline)

- Corrected the decoder pin to the canonical
  `tools/analyze_loaded_window.py` SHA-256 and bound both named source pins to
  held `O_NOFOLLOW|O_CLOEXEC` descriptor reads with owner, size, identity,
  readback, and hash checks. Duplicate JSON keys now refuse at every nesting
  level, and evaluator input consumption is capped at five iterable items.
- The schema-21 constant operands remain authenticated only within the private
  same-image evidence boundary; their words/digests are not tracked and their
  mathematical semantic association remains Unknown. The evaluator remains
  refused even if an inadmissible caller requests it.

## 2026-08-26 - Approved schema-21 SetRotation evidence set (bounded checkpoint)

- Independent review approved three distinct pine04 experiment roots and one
  distinct pine05 absence-control root through the existing held-descriptor
  validator. The read-only result is schema 1,
  `collision-loader-set-rotation-evidence-set`, `agreement=true`,
  `absence_verified=true`, with normalized-summary digest
  `4153dd9f93b77dab7ebcd22acc52ce9a9d9e469ac2c60a4549a55a3d776fbee8` and
  source-identity digest
  `be6b7abfc487047b660cebc21ed46abec2026cc3bf5099057bca15e14a1b9e9e`.
- The narrow confirmed claim is repeatable normalized schema-21 SetRotation
  experiment evidence for the stated controlled pine04 fixture and absence of
  SetRotation evidence in the pine05 control. This does not prove external
  `hkpMotion`, rigid-body, collision, CGID, engine ownership, complete
  SetRotation semantics, or general semantic equivalence.
- The next admitted milestone is a normalized static-helper IR plus a
  disconnected clean-room bit-level internal quaternion-to-three-column-matrix
  evaluator. Private captures, raw constants, proprietary binaries, and
  Address Library data remain untracked.

## 2026-08-26 - Explicit experiment-only ABI exclusion (offline/static)

- The held schema-21 capture validator now rejects every normalized
  SetRotation ABI-observer field unless it is false/zero/empty, including
  arrays and site metadata; a populated held record cannot reach success.
- The collision runner constructs its Proton environment with
  `env -u GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER`, so a caller's
  inherited observer enable cannot activate the rejected hook. Offline tests
  cover the scrub and populated-observer refusal. No runtime command ran and
  At this earlier static checkpoint the exact-three gate was still **Unknown**;
  F-210 records its later narrow approval.

## 2026-08-26 - Held-capture semantic validation and audited plugin binding (offline/static)

- Moved schema-21 semantic admission after the descriptor-bound publisher.
  `tools/validate_collision_capture.py` now reads the already-published
  `GrassOracle.log` only through the held capture FD, authenticates the
  existing summarizer source from bounded bytes, and preserves the capsule,
  pine04 target/helper, experiment/constants/MXCSR, and motion-window checks.
- Full-mode publication now receives the actual source, staged plugin, and
  Address Library hashes and refuses any mismatch against the audited plugin
  (`65ae0ae6...`) or Address Library (`c4093c56...`) identities before
  publication. A changed-but-equal source/overlay pair cannot satisfy the
  manifest's fixed identity labels.
- Missing, malformed, replaced, and semantically invalid held logs fail before
  `runner_final_success` or successful `NativeRunOutcome.json`. No runtime
  command was executed at that earlier static checkpoint; F-210 records the
  later narrow evidence-set approval.

## 2026-08-26 - Descriptor-bound final capture publication (offline/static)

- Replaced the collision runner's pathname-based final artifact and
  `SHA256SUMS` publication with the authenticated bounded
  `tools/write_collision_capture_manifest.py` helper. It reads
  `GrassOracle.log`, `Skyrim.ini`, and `SkyrimPrefs.ini` from the held runtime
  directory descriptor and creates all three capture files plus the closed
  six-entry manifest under the held capture descriptor using no-follow,
  exclusive owner-only files, fsync, readback, and post-close identity checks.
- Existing destination files, symlinks, root replacement, source mutation,
  oversize input, and manifest-entry substitution fail closed without touching
  outside sentinels. Optional diagnostic files remain outside this six-entry
  evidence manifest. A publication failure is recorded as a failed terminal
  stage and cannot reach successful `NativeRunOutcome.json` publication.
- Offline adversarial tests cover held-root replacement, independent-FD
  truncation/growth, final-entry replacement, malformed/oversize native
  outcomes, same-inode mutation, signal statuses 130/143, and telemetry
  failure override. No Proton, Wine, Gamescope, Skyrim, native runner, or
  private capture command was executed; the exact-three/control gate was still
  pending at that earlier static checkpoint and is superseded by F-210.

## 2026-08-26 - Schema-21 experiment-only evidence-set admission (offline/static)

- The isolated collision runner now rejects
  `--capture-motion-set-rotation-abi-observer` before setup or runtime with
  the stable `unwind_metadata_unproven` reason and directs operators to the
  experiment-only SetRotation route. The rejected C++ observer remains
  fail-closed and unchanged.
- Added `tools/validate_collision_evidence_set.py`, which admits exactly three
  distinct pine04 experiment captures and one distinct pine05 absence control.
  It authenticates the project validator modules from bounded in-memory source
  bytes, holds all capture roots by no-follow descriptors, validates canonical
  setup/outcome artifacts, and checks the exact six-entry SHA256SUMS grammar
  including the three non-file identity labels emitted by the runner.
- The validator requires schema-21 ready experiment/constants/MXCSR evidence,
  explicitly zero/absent ABI fields, exact-three normalized agreement, and a
  leakage-free pine05 control. It emits only bounded role identities and
  digests. No native run, arithmetic promotion, or private capture was added;
  the required exact-three/control evidence set was still pending at that
  earlier static checkpoint; F-210 records its later narrow approval.
- The runner's three real `SHA256SUMS` entries are now emitted relative to the
  held capture root, matching the validator's closed basename grammar; the
  three source/overlay labels remain identity-only entries.
- Admission pins the reviewed GrassOracle build and Address Library hashes and
  reports a bounded aggregate source-identity digest without exposing paths or
  private bytes.
- The shell runner no longer exports or validates the historical ABI-observer
  environment after parser refusal; only experiment-only static evidence can
  proceed through the runner.

## 2026-08-25 - Native terminal outcome telemetry and scoped cleanup audit (static)

- Added the owner-only descriptor-bound `NativeRunOutcome.json` artifact for
  post-prelaunch full-mode terminal paths. It records only bounded body,
  cleanup, and retention statuses plus fixed stage/reason categories; exclusive
  creation, fsync, inode/mode/owner checks, canonical readback, and held-FD
  identity checks are required. Raw native logs, paths, argv, and child output
  are not copied into this artifact.
- Collision lifecycle traps now attempt cleanup and retention before publishing
  the outcome, preserve the exact body status, and fail closed on telemetry
  publication failure. Cleanup failures retain their existing
  `CleanupFailure.json` evidence with the actual retention status. Setup-only
  continues to publish no native outcome.
- The native refusal in retained preflight-05 is confirmed statically as the
  existing `RuntimeObserverInstallGate` `unwind_metadata_unproven` gate in
  `src/RestorableContextHook.cpp`/`src/CollisionProbe.cpp`, before ABI range
  instrumentation; no C++ approximation or runtime retry was made. Scoped
  cleanup scans use held cgroup membership and never fall back to global
  `/proc`; the previously observed permission denial came from a separate
  manual unscoped scan.
- Offline tests cover success, body failure, cleanup/retention failure,
  impossible combinations, exclusive/symlink publication, private-sentinel
  absence, numeric outer status, and scoped unrelated-process exclusion.

## 2026-08-26 - Full-mode pine04 preflight-05 refused native publication

- Executed exactly one approved fresh pine04
  `--capture-motion-set-rotation-abi-observer` run. The setup artifact was
  accepted as schema 1 `staging-preconditions/success`, `child_status=0`,
  `reason=setup-complete`, 150 bytes, SHA-256
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
- The retained private schema-21 record identifies the exact pine04 fixture but
  has status `unreadable`; the existing bounded validator rejects normalized
  native evidence because the requested ABI-observer and pine04 reset contract
  were not accepted. No public native summary, `SHA256SUMS`, or capture log was
  published.
- Staged plugin and Address Library identities matched their reviewed source
  hashes. No `CleanupFailure.json`, registry transport object, CGID output, or
  exact-prefix command survivor was observed after the run; authoritative
  cleanup publication and the numeric outer status were not returned by the
  terminal session and remain **Unknown**. No retry was performed.

## 2026-08-25 - Full prelaunch staging transaction and large-reference profile hardening (static)

- Consolidated full-mode overlay, fresh Grass, prefix Documents/INI/log
  construction, configuration copies, and log reset into one bounded
  descriptor-relative transaction. Every destination component is opened with
  `O_NOFOLLOW|O_CLOEXEC`, identities are revalidated, prohibited entries are
  required absent, and fresh-root setup performs no recursive or pathname
  cleanup.
- Pinned the large-reference profile-attestor source to the reviewed
  `d165c78f...` digest, including canonical override paths, and routed its
  verify-only, tagged prefix-init, and registry command handoffs through the
  collision loader's bounded in-memory source/marker protocol. No runtime
  command ran; preflight-04 remains generic **Unknown**.

## 2026-08-25 - Descriptor-relative plugin staging hardening (static)

- Replaced the two plugin/Address Library pathname copies with a bounded
  descriptor-relative inline copier. It authenticates source bytes and hashes,
  opens the held runtime directory chain with `O_NOFOLLOW|O_CLOEXEC`, creates
  destinations with `O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC`, and
  fsyncs/revalidates file and directory identities before acceptance.
- The staging child retains only the exact runtime-root descriptor needed for
  the copier; all registered capture/cgroup/profile/tool descriptors are
  closed and checked for non-inheritance. Existing typed plugin-copy,
  Address-Library-copy, and staged-identity outcomes remain distinct.
- Added source symlink/hash mutation, destination symlink/regular-file,
  plugins-directory substitution, source mutation, identity mismatch, exact
  copy, and sensitive-FD closure tests. No runtime command ran; preflight-04
  remains generic **Unknown** at substage level.

## 2026-08-25 - Typed full-mode staging diagnostics and parent-scope repair (static)

- Repaired the full-mode overlay destination scope: canonical plugin and
  Address Library destinations are defined and validated in the runner parent
  before staging, remain available to post-stage hash consumers under
  `set -u`, and are no longer assigned only inside the staging subshell.
- Replaced generic staging status leakage with bounded allowlisted substage
  categories for root/Data enumeration and links, plugin/Address Library
  copies, staged identity/hash mismatch, sanitization, config/directory
  creation, and log reset. The staging child suppresses raw command streams;
  unknown statuses fail closed and never reach Gamescope.
- Added offline exact-copy, parent-consumer, failure-injection, malformed
  status, and private-sentinel tests. The retained preflight-04 artifact stays
  `staging-preconditions/failed/child_status=1` and its earliest substage is
  **Unknown**; no runtime command was run for this repair.

## 2026-08-26 - Full-mode pine04 preflight-04 refused before native capture

- Executed exactly one approved full-mode command with the new capture leaf;
  it exited 1 and published a bounded schema-1
  `staging-preconditions/failed/child_status=1` artifact. The artifact is 163
  bytes, mode `0600`, SHA-256
  `bc61815c9f77d323cadbcd36f3781d118efea67f0146e7bdc88ae4b818cc1502`.
- The runner-created runtime root was preserved as failure evidence. Cleanup
  left zero dedicated-prefix survivors and emitted no `CleanupFailure.json`;
  no native log/summary/schema, Gamescope, Skyrim, process-ownership, or
  loaded-window output exists. Overlay game links were created before the
  refusal, but no GrassOracle or Address Library destination file exists, so
  no plugin/AL staging identity is claimed.
- No retry, pine05, comparator, candidate, GUI, or normal Steam/mod-manager
  state was accessed. Constants/RVAs/words, MXCSR boundaries, ABI/helper/
  target contracts, and exact native fixture evidence remain **Unknown** for
  this refusal.

## 2026-08-26 - Fresh setup-06 prelaunch success (one approved run)

- Executed exactly one approved
  `--prelaunch-setup-only` collision command. The current schema-1
  `PrelaunchSetup.json` records `registry-readback/success`,
  `child_status=0`, and `setup-only-complete`; its bounded artifact SHA-256 is
  `14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`.
- Cleanup completed before retention: the fresh dedicated runtime root was
  retained after zero dedicated-prefix survivors were observed, no
  `CleanupFailure.json` was emitted, and the temporary `ogc-registry`
  directory/script/output are absent. The capture contains only the typed
  setup artifact and private Proton diagnostics; no native capture, schema,
  Skyrim, Gamescope, plugin, Address Library, or overlay staging evidence was
  produced.
- No retry, full-mode launch, native capture, pine05, comparator, or candidate
  work was performed. Setup-05 remains **Unknown**; setup-06 is a confirmed
  setup-only checkpoint, not native/runtime evidence.

## 2026-08-25 - Mandatory profile-attestation proof and fail-closed outcomes (static)

- Made the configured profile diagnostic descriptor mandatory: verify-only
  accepts exactly one `profile-status=attested` line, while executable wrapper
  paths accept exactly one `profile-status=profile-attested` line before
  attributing Proton child status. Empty, duplicate, malformed, oversized, or
  mode-mismatched payloads become `profile-status-unavailable` and cannot
  authorize prefix success or registry validation.
- The selected-Proton attestor now propagates diagnostic FD inheritable/write/
  close failures and does not exec Proton after a failed positive-marker
  emission. The no-FD legacy path remains optional. Registry output is not
  consumed by the validator until profile proof exists.
- Added adversarial no-marker status, duplicate/mismatch/oversize protocol,
  diagnostic-FD failure, and no-validator-consumption tests. Updated source
  pins. No Proton, Wine, Gamescope, Skyrim, or native runtime command ran;
  setup-05 remains **Unknown**.

## 2026-08-25 - Typed profile diagnostics and authenticated full launcher (static)

- Added a bounded fixed-line profile diagnostic protocol over an inherited
  close-before-exec pipe. It reports only allowlisted source/profile refusal
  categories; raw profile, Proton, registry, paths, argv, and exception text
  are not retained. A `profile-attested` marker separates a later Proton
  child failure from profile attestation failure while preserving the exact
  five read-only selected-Proton witness descriptors.
- Tightened `PrelaunchSetup.json` so profile-attestation accepts only protocol
  categories or truthful unavailable/nonzero statuses; prefix-missing and
  registry/staging reasons are rejected at that stage. Profile success never
  publishes a setup artifact.
- Full-mode headless launch now loads the pinned attestor source with the same
  bounded `O_NOFOLLOW|O_CLOEXEC` read/hash/identity/close-before-compile
  boundary and passes the exact digest and bounded loader argv. No Proton,
  Wine, Gamescope, Skyrim, or native runtime command was executed.

## 2026-08-25 - Remove redundant pre-capture profile re-exec (static)

- Removed the whole-runner pre-cgroup profile-source re-exec, inherited
  `OGC_COLLISION_PROFILE_*` protocol, and parent profile descriptor
  registration. Profile verification, prefix initialization, registry add,
  and query production now all use the existing just-in-time authenticated
  in-memory loader after the capture/cgroup boundary exists.
- Added typed `profile-attestation` refusal publication for post-capture
  loader failures, while preserving the five-input selected-Proton gate and
  sensitive-FD closure. The setup-05 early refusal remains **Unknown**; this
  repair does not retroactively identify its stage. No runtime command was run
  for this repair.
- Focused collision tests pass 48/48 and full Python discovery passes 416 with
  one skip. The fixed-command and selected-Proton final pathname TOCTOU
  residuals remain unchanged.

## 2026-08-25 - Fresh setup-05 prelaunch refusal

- Ran exactly one approved `pine04 --prelaunch-setup-only` command through the
  isolated collision runner. It exited 1 before a fresh capture artifact or
  fresh runtime root was observed; no `PrelaunchSetup.json`, category, digest,
  or raw query output was published. The exact prelaunch stage is **Unknown**
  because the refusal was not durably categorized.
- No plugin/Address Library/overlay staging, Gamescope, Skyrim, native
  capture, pine05, comparator, or candidate work was reached. No exact
  project-owned unit remained. No retry was performed. This does not establish
  registry readback or cleanup/retention success.

## 2026-08-25 - Authenticated-byte source loaders for collision preflight (static)

- Replaced production transport/validator/profile source execution through
  held-source path descriptors with fixed child-boundary loaders. Each loader
  opens the canonical source using `O_NOFOLLOW|O_CLOEXEC`, bounds and hashes
  the bytes, rechecks descriptor/path identity, closes the source descriptor,
  and only then compiles the verified in-memory bytes with `__main__` semantics
  where required. Validator execution uses the same verified-byte boundary.
- Removed production Bash redirection acquisition of transport and validator
  source descriptors. The selected five-input Proton profile gate and all
  producer/validator FD-closure boundaries remain in force. Added behavioral
  replacement, symlink, `O_NOFOLLOW`, and no-payload-execution tests. No
  runtime command was run.
- A same-UID writer can still race the fixed `.cmd` pathname after its final
  re-attestation and before Wine lookup, and selected Proton's final executable
  pathname lookup remains a TOCTOU boundary. These loaders do not claim
  immutable loaded-runtime provenance.

## 2026-08-25 - Held-source authentication for collision preflight (historical checkpoint)

- This earlier checkpoint bound the collision runner's transport, validator,
  and selected-Proton profile-attestor inputs to canonical regular files,
  held descriptors, bounded SHA-256 rechecks, and runner-pinned source
  digests. The later authenticated-byte-loader checkpoint above supersedes
  the transport/validator execution detail while retaining the same profile
  and FD-closure gates.
- Added executable descriptor-inheritance tests and runner source-pin tests.
  Prefix initialization, registry add, and registry-query production retain the
  exact five-input selected-Proton profile gate. No runtime command was run.
- The fixed command remains subject to a same-UID mutation between final
  re-attestation and Wine pathname lookup; pre/post re-attestation does not
  prove the exact bytes executed. This residual is not promoted to immutable
  loaded-runtime provenance.

## 2026-08-25 - Hardened fixed-command collision transport (static)

- Strengthened descriptor-bound cleanup: every fixed script/output unlink and
  registry-directory removal rechecks the exact object identity created by
  this invocation. Replacements or renamed/replaced directories are retained
  rather than deleted, and cleanup failure makes no claim that raw query data
  was removed.
- Added held-descriptor SHA-256 and size gates for the transport and validator,
  plus a 512-byte allowlisted protocol boundary. Over-cap output is never
  read; status 9 is limited to producer status 0 or 141, while nonzero,
  ambiguous, and timeout outcomes remain conservative.
- Prefix initialization, registry add, and query production now invoke only
  the exact selected-Proton profile attestor. The global raw-argv Skyrim
  preflight was removed; the dedicated scoped lifecycle remains the ownership
  gate. No runtime command was run.

## 2026-08-25 - Fixed command-file registry transport (static)

- Replaced the collision setup registry-readback stdout pipe with an ephemeral,
  descriptor-bound fixed command/output transport. The held Proton prefix and
  `drive_c/ogc-registry` directory are identity-checked before and after the
  producer; the fixed script and output are bounded, owner-only, and removed
  descriptor-relatively before the numeric-only result protocol is emitted.
- Producer stdout/stderr and validator output are suppressed at the child
  boundary. Query bytes never enter `PrelaunchSetup.json` or public output;
  transport cleanup failure, timeout, unavailable status, and validator
  categories remain distinct fail-closed outcomes. No runtime command was run
  for this implementation change.
- The selected Proton script still has a final pathname-to-exec race despite
  immediate profile rechecks; the collision validator executes from held
  source bytes. The fixed command has a same-UID pathname mutation residual,
  and no immutable executable provenance is claimed.
- Added fake-Proton behavioral coverage for output/script replacement, cleanup,
  over-cap precedence, ambiguous status 125, producer stderr and sensitive-FD
  containment, plus direct timeout protocol coverage.

## 2026-08-25 - Fresh setup-04 empty-stream discriminator

- Ran exactly one approved fresh `pine04 --prelaunch-setup-only` command. It
  exited 1 at registry readback and published the current bounded
  `registry-query-empty` reason (validator status 3, `child_status=null`).
  The owner-only artifact SHA-256 is
  `b684f686467664cac62f43c316f599b184cfe9e1b1a3a1b5f5bb9752bb6a20c5`.
- No plugin or Address Library staging, overlay `Data`, Gamescope, Skyrim, or
  native capture occurred. No `CleanupFailure.json` or project-owned unit
  remained; the exact ignored runtime root is retained as failure evidence.
  No retry or broader runtime experiment was performed.

## 2026-08-25 - Split empty and oversize registry telemetry

- Split new validator output into `registry-query-empty` (status 3) and
  `registry-query-oversize` (status 9), preserving statuses 4-8. Empty is
  accepted only with producer status 0; oversize is accepted with producer
  status 0 or SIGPIPE-style 141. Ambiguous combinations remain fail-closed.
- Retained schema-1 combined `registry-query-empty-or-oversize` artifacts
  remain readable only through the explicit legacy validator; the new
  descriptor-bound writer rejects that pre-split reason before creating a
  file. No runtime command was run for this split.
- Added an adversarial descriptor-bound publication test proving a combined
  legacy reason is rejected before `PrelaunchSetup.json` creation, while the
  legacy validator still accepts the retained artifact shape.

## 2026-08-25 - Historical setup-03 categorical verification

- The historical setup-03 `pine04 --prelaunch-setup-only` verification
  reached registry readback and failed closed with the pre-split combined
  reason `registry-query-empty-or-oversize`, `child_status=null`. The artifact
  is independently readable through the legacy validator; it is not a new
  bounded empty/oversize result and does not distinguish the subcause.
- No plugin or Address Library staging, overlay `Data`, Gamescope, Skyrim, or
  native capture occurred. The ignored runtime/capture failure evidence is
  retained; no retry or broader runtime experiment was performed.
- Read-only inspection of the retained prefix found exactly one target key
  section and one well-formed string value row matching the intended overlay;
  this is prefix-state evidence only and does not promote the failed query.

## 2026-08-25 - Categorical registry-readback refusal telemetry

- Added bounded private validator statuses for empty/oversize input,
  decode/format failure, row-count mismatch, name/type mismatch, exact-value
  mismatch, and traversal. The shell maps only these statuses to allowlisted
  `PrelaunchSetup.json` reasons; unknown statuses remain generic failure.
- Validator stderr no longer echoes stream-derived text. Query output and
  values never enter telemetry. The retained setup-02 artifact predates this
  taxonomy and remains the historical generic refusal; no runtime retry was
  performed for this static repair.
- The producer stderr is suppressed at the query pipeline boundary. External
  status 125 is now conservatively recorded as `child-status-unavailable`,
  never as a forgeable wrapper-cause claim. Empty status 3 is accepted only
  with producer status 0; oversize status 9 has explicit precedence for
  producer status 0 or SIGPIPE-style 141. Other simultaneous failures remain
  conservative.

## 2026-08-25 - Post-hardening collision setup-only verification

- The one approved fresh post-hardening setup-only run reached the bounded
  registry query stage; the bounded exact-row validator rejected the stream;
  category **Unknown**.
  The owner-only artifact records `registry-readback` / `failed`,
  `child_status=null`, and `registry-readback-failed`. The raw pipe is not
  retained by contract, so no narrower parser cause is claimed.
- The dedicated prefix and empty overlay were retained as ignored failure
  evidence. No `CleanupFailure.json` was emitted; no plugin or Address Library
  was staged, and Gamescope, Skyrim, and native capture were not started. No
  second verification, retry, or other experiment was run.

## 2026-08-25 - Collision prelaunch setup telemetry and setup-only boundary

- Added a bounded owner-only `PrelaunchSetup.json` contract for the isolated
  collision runner. It records only an allowlisted setup stage, status, child
  exit status, and reason, and is published through the held capture-directory
  descriptor with exclusive 0600 creation and identity rechecks.
- Prefix initialization, registry add/readback, and full-mode staging now use
  one shared child boundary that closes authenticated sensitive descriptors
  before external execution. The developer-only `--prelaunch-setup-only`
  mode stops after registry readback and never stages the plugin, Address
  Library, Gamescope, or Skyrim.
- The earlier pre-hardening setup-only diagnostic's `reg.exe query` returned zero
  and the pre-hardening artifact recorded registry-readback success, but the
  query value was not retained or validated. It then refused because the
  runner attempted retention before exact-prefix cleanup. Its retained
  `CleanupFailure.json` truthfully records `runtime-retain-precondition` /
  `retain-precondition`, cleanup status 0, retention status 1, and scoped
  ownership. The runner now requires bounded exact-value validation before
  success and performs cleanup before retention; static tests pass, but no
  second setup-only run was made.
- Registry readback now travels through a bounded FD-safe pipe to an
  allowlisted parser requiring exactly one case-sensitive `installed path`
  `REG_SZ` row equal to the expected overlay. Artifact publication enforces
  exact stage/status/reason/child-status combinations and two readback passes
  with descriptor-relative identity checks. The mode matrix explicitly rejects
  loaded-window plus ownership and every setup-only plus diagnostic pairing.

## 2026-08-25 - Schema-21 SetRotation constant/MXCSR evidence gate

- Extended the private pine04 SetRotation experiment to schema 21. Before
  sampling, it reads exactly three aligned 16-byte operands from the same
  attested main image at RVAs `0x193B300`, `0x193AF40`, and `0x193B310`,
  requiring bounded read-only `MEM_IMAGE`/rdata ranges and two-phase equality.
  Only lowercase SHA-256 values and normalized little-endian words enter the
  public record; raw bytes are emitted only to the ignored private log mode.
- Captured owner-thread MXCSR immediately before and after the three reset/
  restoration boundaries and all 13 identity/input calls. Validation requires
  valid reserved bits, pair stability, and one value across the complete
  sequence. The helper is SSE-only in the audited window, so no x87 state is
  claimed.
- Added strict C++/Python schema parity, exact-three agreement/bit-mutation
  tests, and a pine05 absence-control validator. Two fresh isolated pine04
  preflights emitted schema-21 `ready` records whose retained native logs pass
  normalized validation for the three operand and MXCSR groups, but both were
  refused during exact-prefix cleanup before transactional publication. The
  first refusal predates durable cleanup telemetry; the second carries an
  owner-only `CleanupFailure.json` identifying
  `cleanup-prefix-scan`/`scan-failed` with statuses 1/1. Reproducing the
  unscoped scanner against the exact prefix showed refusal on an unrelated
  unreadable `/proc` environment; the runner now enters the existing transient
  cgroup scope before cleanup, so future scans use only the held membership
  snapshot and revalidation boundary. **Unknown residual:** a descendant that
  migrates before the first `cgroup.procs` snapshot, or deliberately launches
  into another user-systemd unit, is outside this scanner's discoverability
  proof; no impossible-containment claim is made.
  No three-run agreement, pine05 absence control, or B run exists; no
  arithmetic candidate or production/provider/compile-plan/CGID wiring was
  added. External entry ownership, constant semantic association, and safe
  MXCSR/domain proof remain Unknown.
- Repaired the collision-runner lifecycle so cleanup and retention statuses
  are computed once, successful retention cannot fabricate a failure marker,
  signal/EXIT paths are single-publication and writer failures remain
  fail-closed. Added the shared child boundary that closes authenticated
  cgroup/capture/runtime descriptors before Proton, registry, Gamescope, and
  diagnostic descendants. Executable trap, marker, inherited-FD, and scoped
  scanner tests cover these boundaries. The one separately authorized
  post-repair `preflight-03` runner attempt reached dedicated Proton prefix
  and registry setup, then exited with status 1 before plugin or Address
  Library staging, Gamescope/Skyrim launch, or native capture. Its fresh
  capture contains only the bounded Proton log; no schema-21 record, private
  constants, accepted artifact, or cleanup-failure marker exists. The fresh
  runtime root remains retained by the failure-evidence policy; no separate
  retention-status artifact was emitted, so this attempt is not promoted as
  final containment proof. The runner's inner failure stage was not durably
  reported, so the cause is not narrowed beyond that artifact boundary. No
  further runtime launch was made.

## 2026-08-25 - SetRotation helper static ABI promotion audit

- The initial audit's private-evidence inventory was corrected by inspecting
  the three existing ignored in-process code-window logs. The first 151 helper
  bytes hash to
  `09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`; the
  139-byte implementation at target-window `+0x20` hashes to
  `6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` in all
  available records.
- Complete bounded decoding confirms 40 helper instructions and 37
  implementation instructions, the direct call at `0xBE65FE`, post-call
  boundary `0xBE6603`, and path-local workspace/source/result-column roles.
  This materially strengthens static evidence without claiming a generalized
  ABI or arithmetic provider.
- Three RIP-relative helper constants resolve to `0x193B300`, `0x193AF40`,
  and `0x193B310`. At this pre-schema-21 checkpoint, no authenticated data
  windows for them were present in the inspected logs; later schema-21
  evidence authenticated the ordered same-image operands privately, while
  their semantic association remains Unknown. MXCSR/FTZ/DAZ/rounding/
  exception preconditions and external entry ownership therefore remain
  Unknown. No helper arithmetic or production/provider/CGID wiring was added;
  the historical blocker is recorded in F-183 and the corrected
  experiment/ADR-0048.

## 2026-08-25 - In-memory collision logical-CGID assembly preflight

- Added the opt-in --collision-cgid-assembly-preflight bridge, subordinate
  to explicit collision ray placement and incompatible with generation or
  publication. It reconstructs one ready cell's collision-aware placement,
  binds it to the planned counters, and reuses the production geometry,
  logical assembler, encoder, strict decoder, measurement, and byte-exact
  round-trip paths entirely in memory.
- The project-owned fixture now proves deterministic one-type/three-patch
  output with 125 accepted instances, 4,148 measured/encoded bytes, and
  encoded-byte SHA-256
  8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
  Empty-cell output remains explicitly unverified for native publication.
- No .cgid, private manifest, output directory, or staging artifact is
  created. Ready evidence remains project-normalized and diagnostic only;
  collision-modified CGID publication remains prohibited.
- Geometry catalog requests in assembly mode are limited to cells with a
  ready collision-ray result. A semantic blocked/not-run cell therefore
  cannot turn a missing grass mesh into an unrelated operational failure;
  the project-owned integration fixture covers this boundary.

## 2026-08-25 - Collision-ray placement preflight bridge

- Added the opt-in `--collision-ray-placement-preflight` mode. It requires
  explicit finite `--collision-ray-depth`, `--collision-ray-height`, and
  nonzero `--collision-layer-mask` values and remains subordinate to
  `--collision-scene-preflight`; generation, publication, and cache output are
  still refused.
- Ready cells now run the existing `CompileBaseLandCell` candidate flow with a
  bounded `NgioCollisionSceneQuery` over the exact owned normalized provider,
  while retaining the terrain-only baseline. Events report separate tested
  candidates, scene queries, accepted-unchanged queries, accepted instances,
  rejected/relocated/unsupported/error counts, and the accepted-instance delta.
- The project-owned scanned-plugin/NIF fixture demonstrates a deterministic
  collision effect (256 baseline instances versus 125 ray-aware instances,
  131 rejected) through the real CLI event stream. This is only
  `project-normalized-legacy-ray-placement`, always
  `native_scene_complete=false`, and never authorizes collision-filtered CGIDs.
- Per-cell and summary events include the terrain-only baseline accepted count
  and signed accepted-instance delta over ready cells; operational scene and
  reference statuses are classified before semantic blocking.

## 2026-08-25 - Owned normalized collision provider bridge

- The real `--collision-scene-preflight` cell path now builds one move-only,
  all-or-nothing owned cell snapshot containing the bounded transformed
  `NifCollisionCellSceneResult` and a `NormalizedCollisionSceneProvider`
  built from that exact scene. The compatibility counter API shares this
  construction path, so it cannot diverge from provider assembly.
- Added const-only identity/counter/provider accessors, moved-from refusal,
  exact one-scene/body/triangle consistency checks, and deterministic provider
  readiness/scene/workspace evidence to per-cell and summary events.
- Project-owned tests now execute a real snapshot/provider ray query against a
  scanned synthetic plugin and in-memory NIF, repeat it deterministically,
  cover a known empty scene, and retain `native_scene_complete=false`. This
  remains `project-normalized-direct-slice-provider` diagnostic evidence only;
  no native membership, query equivalence, or collision-filtered CGID claim is
  made.

## 2026-08-24 - Current-schema Fixture A fail-closed live checkpoint and artifact gate

- The bounded attempt sequence is exact: `live01` was an actual stale-schema
  live launch rejected by current validation; `live02` and `live03` were
  prelaunch failures with no live runtime evidence (their exact causes are not
  retained in durable artifacts); `live04` was the only current-schema live
  launch and refused `refused-empty-argument` / `suffix-empty`. Thus there were
  two actual launches, two prelaunch failures, zero Fixture B attempts, and no
  release ACK, graph read, or process-memory read.
- The current-schema Fixture A attempt reached a validator-accepted schema-3
  admission with `main-module-selected-proton-mapped-image-attested`, exact
  selected-Proton profile binding, `native_mapped_image_status=0x00000000`, and
  the expected eight-plugin/three-cell Fixture A contract.
- The bounded root rendezvous and trigger identity were accepted, but the
  ownership census refused `refused-empty-argument` with a bounded
  `suffix-empty` shape. No release ACK, graph read, process-memory read, or
  Fixture B attempt was made; WRLD/RNAM merge behavior remains Unknown.
- Repaired the isolated runner to canonicalize its project root, default to
  the reviewed Windows Release schema-3 DLL SHA-256
  `b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c`, and
  authenticate it with a held `O_NOFOLLOW` descriptor and bounded streaming
  hash before scope, capture, or runtime setup. An override requires an
  explicit reviewed lowercase SHA-256. Marker checks remain compatibility /
  stale-build diagnostics only; later staged-copy/native validations and the
  documented pathname-to-exec TOCTOU residual remain mandatory. The earlier
  stale-binary capture is retained as a diagnosed pre-repair failure, not
  current evidence.
- The reviewed digest remains authoritative through source rechecks, staged
  overlay hashing only; the override variable is forwarded solely for the
  runner's repeated host attestation and is not consumed by native code. The
  staged overlay is rechecked immediately before each bounded Proton-use
  boundary and actual gamescope launch. A source replacement during or after
  the copy is refused before Proton/Skyrim launch; this is not an atomic or
  immutable copy claim, and the final pathname-to-exec/concurrent-write
  residuals remain.

## 2026-08-24 - Collision preflight snapshot/outcome and CLI integration repair

- Replaced independently mutable collision inputs with an opaque movable
  `ScannedPluginSnapshot` that owns the plugin bytes, scanned index, decoded
  header, and private digest. The successful factory is the only production
  join point; failed scan/header decode yields no snapshot.
- Collision preflight now accepts only ordered snapshot references and derives
  headers, resolver, and winners internally. Same-length payload replacement
  cannot alter an existing snapshot, and snapshot pointer ordering is the only
  load-order input.
- Emit ordered `asset-source` events when either generation or collision
  preflight consumes sources. Distinguish semantic non-readiness from
  operational failure: the latter emits a failed outcome, omits completion,
  and exits nonzero.
- Added a project-owned nonempty grouped-plugin/NIF fixture and an actual
  `offline_compile_plan` CTest driver. It proves a ready normalized slice,
  deterministic repeated event output, no publication, and a bounded
  4097-reference resource-limit failure path.

## 2026-08-24 - Compile-plan collision-scene preflight bridge

- Added `offline_compile_plan --collision-scene-preflight`, which requires
  explicit asset sources, implies base-LAND planning, rejects CGID generation
  and publication-only flags, and writes no cache or private manifest.
- Added a reusable bounded preflight core that binds the compile plan's exact
  winning load-order snapshot to the existing physical-reference, asset
  catalog, authoring, owner-attachment, and one-cell direct-slice builders.
- Added deterministic per-cell and aggregate collision diagnostics. Ready
  results are labeled `project-normalized-direct-slice` and always retain
  `native_scene_complete=false`; unresolved blockers and unavailable/resource
  statuses remain visible.
- Added parser and synthetic empty/mismatched-snapshot coverage. No Skyrim,
  game, private asset, or runtime execution was used.
- This 2026-08-24 counter-only checkpoint is superseded/extended by the
  current 2026-08-25 F-179 owned normalized-provider bridge documented above.

## 2026-08-24 - Static mapped-image/profile gate race hardening

- Added a complete final native hash/path/identity/size revalidation after the
  mapped-image comparison; `FILE_SHARE_WRITE` remains for selected-Proton
  compatibility and the residual concurrent-write window is documented.
- Added the descriptor-held selected-Proton profile wrapper with bounded
  `O_NOFOLLOW` hashing, namespace rechecks, five-input retention through exec,
  explicit PEP-446 inheritable descriptors, immediate pre-use verification,
  and explicit path-to-exec TOCTOU limits.
- Cross-bound selected-Proton profile environment fields in root-trigger
  metadata and added adversarial profile, mutation, size, symlink, digest, and
  namespace-replacement tests.
- Pinned Microsoft API/PE evidence to immutable MicrosoftDocs commits and
  labeled the former schema-2 path-only contract historical/superseded.

## 2026-08-24 - Static selected-Proton schema-3 mapped-image contract

- Added the developer-only schema-3 mapped-image identity relation and exact
  profile/status cross-binding through native admission, refusal, rendezvous,
  release ACK, root-trigger, runner extraction, and census validators.
- Added the native `MEM_IMAGE`/mapped-filename/`SEC_IMAGE` plus dynamically
  resolved `NtAreMappedFilesTheSame` gate and exact five-file selected-Proton
  prelaunch hash gate. This was static/build-only; no live runtime was run.
- Added ADR-0065, the schema-3 experiment, adversarial profile/status/schema
  tests, and documented that the pre-existing private artifact predates this
  hardening while its exact mapping observations/hashes remain bounded.

## 2026-08-24 - Post-run mapped-image diagnostic hardening

- Hardened the independent artifact validator to hold the primary JSON and
  exact sibling SHA-256 sidecar together, enforce canonical non-symlink 0600
  regular files, exact lowercase one-line framing, cross-pair identity/size/
  mode rechecks, and observation-size binding to Fixture A/B.
- Removed global `/proc/*/cmdline` inspection from the dedicated runner. Its
  transient service/cgroup is the ownership boundary; unrelated process argv
  and private state are not inspected.
- Outer input handling now rejects raw symlink/noncanonical Proton and PE
  arguments before private run creation. Cleanup publishes `removed` only
  after exact fresh-root deletion succeeds; failed deletion publishes a
  truthful retained state and fails closed.
- Added adversarial sidecar, input-containment, cleanup-failure, CNG property,
  and transactional image-open contract coverage. The one existing live
  artifact predates this hardening; its exact mapping observations and hashes
  remain bounded evidence, but no final-run containment claim is retroactively
  extended.
- Reconciled the current Windows validation registration: 11 CTests per tree
  (six Python contract tests and five native PE launcher-level tests). The
  mapped-image Python test passes 1/1 in Debug and Release; full cross-built
  CTest on Linux passes the six Python tests but cannot execute the five PE
  launchers (`Exec format error`). This is not a product regression or a PE
  runtime result under Windows/Wine.

## 2026-08-24 - Synthetic mapped-image identity capability experiment

- Added two deterministic, project-owned Windows PE fixtures and a bounded
  child handshake that retains Fixture A's `SEC_IMAGE` view, replaces the
  same-directory pathname with byte-distinct Fixture B, and records current
  file/hash/marker, `MEM_IMAGE`, mapped-filename path evidence, and exact
  dynamically resolved `NtAreMappedFilesTheSame` return statuses.
- Added a strict private `MappedImageIdentity.json` schema-1 validator and an
  owner-only Proton runner. The runner hashes the exact selected Proton
  script, wineserver, loader, and ntdll inputs; uses a fresh prefix and tagged
  systemd service; bounds the handshake/output/deadline; and proves cleanup.
- The one authorized Skyrim-free selected-Proton run confirmed
  `module==retained-A` (`0x00000000`) and both negative controls as
  `0xc00000d4` (`STATUS_NOT_SAME_DEVICE`). This is a selected-Proton
  diagnostic only; it does not promote a native-Windows relation, full content
  equality, file-object identity, PID equivalence, or any Skyrim capability.
- No Skyrim, game, modlist, Gamescope, release/ACK, process-memory, or graph
  input was used. Private runtime state was removed after the artifact was
  revalidated; the ignored artifact and sidecar remain for evidence.

## 2026-08-24 - Native main-module path/content attestation

- Added the fail-closed native prerequisite for the current file at the
  reported Windows main-module path: bounded final DOS-path normalization and
  comparison to the runner's exact staged `Z:` path, positive exact size,
  Windows CNG streaming SHA-256, and held-handle file identity/size/path
  rechecks. Basename-only identity is no longer accepted. The already loaded
  image's backing identity/content remains **Unknown** if the pathname is
  replaced after load.
- Added runner-only expected module path/size environment inputs derived from
  independently path/stat/hash-rechecked staged-overlay expectations. The path
  is never serialized into diagnostic JSON or logs; the runner does not hold
  that executable for the native process.
- Versioned current admission, refusal, root-rendezvous, release-ACK, and
  root-trigger contracts to schema 2. Successful records carry only the exact
  native relation enum and bounded module size; Linux image mapping and
  Windows/Linux PID provenance remain explicitly unestablished. Historical
  schema-1 artifacts remain non-current.
- Added strict validator/cross-binding coverage and documented Wine final-path
  behavior as Unknown pending a controlled diagnostic. No Skyrim/Proton/Wine/
  Gamescope or Fixture A/B run was performed for this milestone.
- Installation-time native attestation failures now emit the same strict
  schema-2 refusal event before listener registration can reach any root hold.
- Repair review narrowed the success enum to
  `main-module-reported-path-current-file-attested`: loaded-image backing
  identity/content is **Unknown**, and runner expectations are only
  independently path/stat/hash-rechecked (the runner holds no overlay handle).
  Admission/refusal JSON parsing now rejects duplicate keys recursively, with
  adversarial coverage and a pinned, narrow Wine source citation.

## 2026-08-24 - Diagnostic root-trigger identity binding (historical schema-1 artifact)

- Added versioned, private `RootTriggerIdentity.json` plus a descriptor-attested
  SHA-256 sidecar. It is emitted only when the strict cmdline parser refuses
  the particular held-cgroup member whose full native root range is present in
  two identical maps reads, with complete member UID/starttime and cgroup
  revalidation before and after metadata reads.
- The artifact records only the trigger ordinal/PID/starttime/UID, bounded root
  mapping identity, structural cmdline enums, comm/cwd/environment relation
  enums, and explicit `native_module_relation=not-established` /
  `executable_provenance=not-established` labels. Its environment relation is
  only `expected-fields` for the allowlisted nonce/case/worldspace/hash/release
  values; unrelated keys are not serialized. It contains no argv, environment,
  raw paths, memory, or module provenance and cannot create a
  root rendezvous, release, or ACK.
- Added strict synthetic/adversarial coverage and runner validation through
  the held prefix descriptor. The root-trigger validator independently holds,
  validates, cross-binds, and final-rechecks both the trigger and historical
  cmdline-shape artifacts plus both sidecars as one descriptor-relative pair.
  This is a static milestone; no Skyrim, Proton, Wine, Gamescope, Fixture A,
  or Fixture B process was launched.

## 2026-08-24 - Documentation consistency correction

- Marked pre-artifact Fixture A passages as historical/superseded after the
  completed structural refusal diagnostic. Current unknowns now point to the
  static trusted structural launch-identity/provenance prerequisite; no live
  retry or Fixture B authorization changed.

## 2026-08-24 - One controlled Fixture A cmdline-shape refusal diagnostic

- After the static/build/CTest gates, ran exactly one new direct-child Fixture A
  through the current runner: capture
  `captures/private/evidence-cmdline-shape-a-20260824T230000Z`, runtime
  `runtime/private/large-ref-merge-20260824T224613Z-1735668`, unit
  `ogc-large-ref-merge-20260824T224613Z-1735660-21274.service`.
- The runner returned status 3 after validating
  `RootCmdlineShapeRefusal.json` (9,848 bytes, mode `0600`, SHA-256
  `9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`). The
  artifact is schema 1, `refused-empty-argument`, diagnostic-only, bound to
  Fixture A/worldspace `05000800`, cgroup device/inode `30/168790`, and 18
  canonical members. Eleven members carried bounded empty-index sets, each a
  contiguous suffix; seven had none. All argv0 relations were `other` (none
  `exact-staged-path`); no argv text, paths, argument
  hashes, environment, comm/cwd, release, or ACK data was serialized.
- No `RootRendezvous.json`, `RootReleaseAck.json`, or `root-release-*` file was
  created. The native event remained held, the runtime root was retained for
  diagnostics, the transient unit/cgroup disappeared, and no matching
  Wine/Proton/Skyrim/Gamescope process survived. Fixture B was not run.

## 2026-08-24 - Diagnostic-only cmdline-shape refusal artifact

- Added the descriptor-attested, private `RootCmdlineShapeRefusal.json`
  artifact for the existing strict empty-argument census refusal. It records
  only canonical member ordinal/private PID-starttime-UID identity, bounded
  total cmdline bytes, argument count, sorted empty indices, and an enum for
  the staged `argv[0]` relation. It contains no argv bytes/text, per-argument
  lengths, argument hashes, environment, comm/cwd, or paths.
- Revalidated held cgroup identity/membership and every member identity around
  bounded proc reads; malformed, oversized, unterminated, invalid-UTF-8, race,
  UID, starttime, and membership inputs fail closed. The artifact is exclusive,
  regular mode `0600`, fsynced, read back, reopened, re-stat'ed, and sidecar
  hashed. Write/deadline/readback failures may retain incomplete private output,
  but the validator rejects it; no pathname rollback is attempted. It is
  diagnostic-only and never promotes root rendezvous, release, or ACK.
- Added synthetic structural/refusal/serialization and runner-validator tests.
  The completed post-gate Fixture A diagnostic is recorded above; no further
  live retry or Fixture B run is authorized.

## 2026-08-24 - Final bounded Proton probe and controlled Fixture A result (historical pre-cmdline-shape artifact)

- Executed exactly one fresh post-repair harmless probe through the existing
  authenticated transient service: `Proton run cmd.exe /c exit` only. Capture
  `captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
  runtime `runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`
  are ignored, mode `0700`; the descriptor-attested
  `PrefixInitialization.json` is mode `0600`, SHA-256
  `1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116`, and
  records `outcome=success`, `helper_status=0`, `timed_out=false`, and
  `identity=verified`. The fresh prefix and normal Wine hives remained within
  the fresh runtime root. Unit
  `ogc-large-ref-merge-20260824T221053Z-1708499-20247.service` ended
  `LoadState=not-found,ActiveState=inactive,SubState=dead`; its cgroup was
  absent and the matching process inventory was empty.
- After that successful gate, executed exactly one controlled Fixture A run
  with capture `captures/private/evidence-controlled-a-20260824T221053Z`.
  The admission artifact was accepted by the current validator as the
  expected blocked `map-stability-unproven` event, and the strict native root
  event was preserved. The Linux census failed closed with
  `proc cmdline contains an empty argument`; no `RootRendezvous.json`,
  `RootReleaseAck.json`, or nonce-bound release was published, so Fixture A
  was not accepted and Fixture B was not started. Unit
  `ogc-large-ref-merge-20260824T221457Z-1710492-5010.service` ended
  `LoadState=not-found,ActiveState=inactive,SubState=dead`; no matching Wine,
  Proton, Skyrim, or Gamescope process survived. This is developer-oracle
  evidence only and does not add a Wine/Proton/Skyrim dependency to the
  offline compiler.
- Added deterministic synthetic coverage for the exact bounded A refusal
  shape: a command line containing an empty argument (consecutive NULs) is
  still rejected by the census parser. No acceptance weakening or live retry
  was made; whether the runtime-generated shape is expected remains
  **Unknown**.

## 2026-08-24 - Bounded Proton-prefix initialization diagnostics (historical pre-final-repair checkpoint)

- Added a descriptor-attested, exclusive `PrefixInitialization.json` artifact
  for the isolated prefix bootstrap. It records the exact bounded helper exit
  status, timeout, identity outcome, and capped stdout/stderr (or an explicit
  oversized-output refusal) without recording an environment dump.
- Reworked tagged-helper capture to use bounded output pipes. The cap is no
  longer imposed with `ulimit`, so Proton's registry/prefix files are not
  subject to the diagnostic stream limit. The tracked wrapper is `exec`'d so
  its inherited scoped prefix identity can be checked by the existing scanner.
- Added the harmless authenticated `run-prefix-initialization-probe-isolated.sh`
  harness. It runs only `Proton run cmd.exe /c exit`, preserves private
  diagnostics, and uses the existing exact-prefix cleanup/no-survivor proof.
- The first three probes in this historical pre-final-repair checkpoint were
  bounded and private. The first exposed a diagnostic implementation defect
  (`ulimit -f` caused Proton `OSError: [Errno 27] File too large`); that unsafe
  approach was removed. The next two created complete prefixes but still
  refused on tracked-helper identity before the final `exec` repair could be
  live-proven; all three transient units were collected and no Wine survivor
  remained. At that historical checkpoint, stable post-repair live bootstrap
  remained **Unknown**. It is superseded by the successful final-repair probe
  recorded above, without removing this earlier evidence.
- Here, “no registry setup” means the runner-installed Skyrim installed-path /
  `reg.exe` stage did not run. Proton prefix initialization did create its
  normal Wine registry hives (`system.reg`, `user.reg`, and `userdef.reg`) in
  the corrected attempts.

## 2026-08-24 - Bounded Fixture A/B root-owner census and release acknowledgement

- Added a distinct nonce-bound `large-ref-root-rendezvous` event after the
  unchanged schema-1 admission event and complete `BGSLargeRefData` `0x90`
  readability check. The event publishes only fixed-width root/VirtualQuery
  identity and explicitly does not claim Windows/Linux PID equivalence.
- Added the descriptor-attested, bounded Linux census in
  `tools/large_ref_root_census.py`. It inventories the held cgroup, re-attests
  UID/starttime/membership/mappings, and requires one readable root mapping plus
  nonce-correlated `cmdline`/`comm`/`cwd`/environment metadata under the
  trusted cgroup. This metadata is self-reported correlation, not executable
  authentication. The staged image hash/device/inode is retained as a
  separate input fact; live Wine maps did not expose that image mapping, so
  artifacts say `staged_image_mapping=not-observed` and
  `executable_provenance=not-established`. It writes only private `0600`
  artifacts.
- Added a strict native `large-ref-root-release-ack` event. Census success
  creates the nonce-bound release only before its monotonic deadline; the
  runner accepts the operation only after the native ACK repeats the root,
  case, hashes, and bounded-hold marker. Deadline checks cover hashing,
  member/proc reads, artifacts, and release with a conservative 18-second
  runner window under the native 45-second hold.
- Renamed the accepted census status to `correlated-match`; executable
  provenance remains explicitly `not-established`. Mirrored the native
  six-base readable `VirtualQuery` protection allow-list in Python and added
  execute-only/no-access/guard/unknown-modifier refusal tests.
- Integrated nonce generation, event polling, census acceptance, nonce-bound
  release, and existing cleanup into the isolated large-reference runner.
  Added a bounded log-append retry and fixture-only launch-settle interval;
  membership changes during census remain refusal. Synthetic adversarial
  coverage includes procfs pseudo-size, launch-correlation races/forgeries,
  malformed data, duplicates, permissions, and release handling. Offline
  core/CLI paths remain independent of Wine/Proton/Skyrim.
- Controlled A attempts were recorded as diagnostics only: initial/rerun/
  rerun2 rejected malformed rendezvous JSON (fixed native quote); fixed/final2
  rejected disappearing helper maps; final3/final4 rejected helper map
  deletion races; final5 rejected valid `(deleted)` helper paths; final6
  timed out with no candidate; final7-final10 showed the root-bearing member
  had no staged-image map; final11 hit prefix registry setup failure; final12
  hit bounded cleanup timeout. The lead1 prefix-setup failure is the third
  consecutive post-repair lifecycle failure and had no artifacts or Skyrim
  launch; systemd bounded the stop, collected the unit, and left no survivor.
  The first post-repair run,
  `captures/private/evidence-a-root-rendezvous-20260824`, exited before
  registry/Skyrim logs and reproduced the same bounded `winedevice.exe`
  stop-timeout; its transient unit was then SIGABRT/SIGKILL collected with no
  survivor. A subsequent lead-controlled run at
  `captures/private/evidence-a-root-rendezvous-20260824-lead1` exited before
  registry/Skyrim/capture artifacts; runtime root
  `runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
  `ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` ended with one
  bounded SIGABRT/SIGKILL `winedevice.exe`, an absent/empty unit, and no
  survivor. Alongside final12 and the earlier post-repair A attempt, this is
  the third consecutive post-repair setup/lifecycle failure. No A/B ownership
  evidence was claimed and B was not started. Further live retries are
  stopped; prefix initialization/cleanup diagnosis precedes one A only.

## 2026-08-24 - Dynamic synthetic BGSLargeRefData graph snapshot transport

- Closed the final graph-harness review boundary: the actual
  `graph-harness.json` name is now forbidden before launch, publication is
  mandatory and exclusive after cleanup, and the report is re-opened,
  re-stated, re-hashed, and validated for operation identity, nested
  result/recovery/accepted evidence, exact unit states, and cleanup errors.
- Added direct mocked coverage that invokes production
  `graph_recovery_main_from_env()` across forged/missing/replaced lease,
  work/cgroup/target identity, malformed pre-thaw, cgroup-write/post-thaw,
  existing receipt, thaw, and already-thawed paths. The pre-frozen harness
  setup now waits for cgroup.events to report the exact frozen state.
- Fresh final17 harmless roots supersede final12/final13/final14/final15/final16 as current evidence;
  focused validation is 41/41 and full discovery is 260 collected (259
  passed, one opt-in skip).
- Reworked schema-2 graph capture to publish only authenticated fixture
  identity and root metadata. While frozen, the helper reads root `0x90`
  first, derives and validates all three headers and their common sentinel,
  then follows entry pointers and count-prefixed FormID-array pointers. No
  child section address/size/hash manifest is accepted or needed; every read
  remains bounded and identity/freeze state is revalidated around it.
- Enforced the section-count cap before each dynamic remote read, with focused
  coverage proving an over-cap graph cannot trigger the next pointer read.
- Added the exclusive private no-follow `graph-snapshot.bin` raw image. Its
  exact concatenated bytes, device/inode/size/SHA-256, section offsets and
  remote addresses are bound by the artifact/result. Acceptance reopens and
  re-stats the raw file, verifies every descriptor/hash/range, reconstructs
  sections, re-decodes the graph, and re-runs the existing semantic validator.
- Added `scripts/rnam-graph-thaw-recovery.py` for graph-only manager recovery;
  schema-1 `scripts/rnam-freeze-thaw-recovery.py` is restored byte-for-byte to
  commit `457ce46` (SHA-256
  `fd2bb0cfe9c13a15d67d38ff9e92de259aa624b9854deef071536c204e219cea`).
- **Confirmed** evidence is limited to the project-owned synthetic fixture,
  pinned CommonLib layout, bounded decoder, raw replay, and same-UID
  freeze/recovery lifecycle. Order-A/B content-only canonical SHA-256 is
  `7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a`, while
  raw iterator hashes differ. Live Skyrim/Wine traversal, merge/filter/
  attachment semantics, map stability, collision, CGID, and production
  acceptance remain **Unknown**. No production C++ map gate changed.

## 2026-08-24 - Confirmed harmless RNAM freeze/read/thaw transport

- Repaired the harmless transport after review: all freezer mutations now use
  descriptor-relative writes to the authenticated cgroup object, with no
  `systemctl freeze/thaw`; a durable descriptor-attested lease is fsynced
  before the first `cgroup.freeze=1` write and authorizes only restoration of
  baseline state 0 for that nonce/target/reader operation.
- Added component-by-component no-follow private work-directory handling,
  strict lease/result/recovery framing, bounded immutable-by-copy snapshot
  acceptance, target revalidation immediately before `process_vm_readv`, safe
  replacement-preserving output errors, and structured cleanup failures.
  `ExecStopPost` recovery reopens and reattests the cgroup and reports its
  actual recovery artifact; it refuses without the exact lease and never
  thaws a pre-existing freeze.
- **Confirmed by fresh harmless evidence** on Fedora user systemd
  `259.8-1.fc44` and kernel `7.2.0-ogc4.1.fc44.x86_64`: the decisive success
  root `captures/private/rnam-freeze-final4-success-65U6Dh` froze target
  unit `ogc-rnam-freeze-target-20260824T165625Z-419738.service`, PID
  `1419744`/starttime `17183999`, cgroup device/inode `30/97978`, observed
  `freeze=1,frozen=1,populated=1`, copied exactly 49 bytes with SHA-256
  `3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`,
  snapshot device/inode/size `54/49946360/49`, then observed thaw `0/0/1`
  and target resume. The declared-failure root
  `captures/private/rnam-freeze-final4-declared-failure-TipTPI` proved
  helper `finally` thaw; forced SIGKILL root
  `captures/private/rnam-freeze-final4-forced-kill-rRhF5R` proved actual
  manager recovery (`lease_retained=true`, lease device/inode `54/49946377`,
  recovery thaw `0/0/1`); pre-frozen root
  `captures/private/rnam-freeze-final4-pre-frozen-cHNY17` proved refusal
  with no lease and preserved freeze until harness cleanup. Each root also
  contains the exclusive, re-attested `harness.json` cleanup report.
- All four decisive final4 roots report both exact units collected as
  `LoadState=not-found,ActiveState=inactive,SubState=dead` with empty member
  lists. Earlier `final-*`, pre-correction `final2`, and
  `rnam-freeze-repaired-*` roots, plus the relative-path setup attempts, are
  retained ignored historical/superseded/debug evidence, not proof of this
  final source identity. The lease is intentionally retained as an immutable
  operation record; the exclusive `recovery.json` is the authenticated
  one-shot tombstone, so no stat-then-unlink claim is made.
- Focused validation is 22/22; full Python discovery is 241 collected (240
  passed, one opt-in skip), including adversarial cgroup identity, membership,
  recovery-FD, and pre/post-thaw state regressions.
- No Skyrim/Proton/Wine/Gamescope process, profile, modlist, game address, or
  live `BSTHashMap` was accessed. Applicability to Skyrim and
  `BGSLargeRefData` remains **Inference/Unknown**; this transport is a
  synchronization prerequisite only.

## 2026-08-24 - Confirmed base-master-aware Fixture A/B admission

- Executed exactly one approved Fixture A command and, only after its exact
  success, exactly one approved Fixture B command. Both exited 0 with one
  validator-accepted blocked `large-ref-merge-admission` event and successful
  cleanup/retained-root finalization.
- Fixture A Confirmed the eight full-plugin order
  `Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`,
  `Dragonborn.esm`, `MergeMaster.esm`, `MergeSiblingA.esp`,
  `MergeSiblingB.esp`, WRLD `05000800`, and cells `06000A08`, `07000A09`,
  `07000A0A` at the contracted coordinates. Fixture B Confirmed the same base
  with reversed siblings and cells `07000A08`, `06000A09`, `06000A0A`.
- Both events were `status=blocked` / `reason=map-stability-unproven`, with
  zero light plugins admitted by the native runtime gate and no map, ready, or
  forbidden event. Live RNAM/map traversal, merge/attachment, collision,
  CGID, generation, accuracy, and throughput remain unproven.
- The reviewed implementation/runtime package used for both captures is pinned
  to commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
  base-master aware`).

## 2026-08-24 - Fixture A/B case-binding hardening

- Made the isolated runner's fixture manifest attestation exact and case-bound:
  requested A requires `fixture-order-a` and its canonical eight-plugin runtime
  order, while requested B requires the reversed `fixture-order-b` order. The
  attestation also checks runtime indices, local/runtime WRLD IDs, sibling
  flag, and synthetic plugin entries before launch; `target_input_sha256`
  remains the hash of the attested manifest.
- Added native case-to-WRLD binding at both installation and `RunCapture`
  environment gates. `stock-solitude` accepts only `00037EDF`; both fixture
  cases accept only `05000800`, and crossed pairs refuse before admission-plan
  construction or listener registration.
- Added behavioral A/B-swapped manifest regressions and crossed stock/fixture
  WRLD source/validator coverage. No Skyrim launch or live Fixture A/B run was
  performed.

## 2026-08-24 - Fixture A load-order refusal

- Executed exactly one separately approved Fixture A command. It exited 3
  after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB peak) with one
  validator-accepted `large-ref-merge-refusal` record for
  `fixture-order-a`, WRLD `02000800`, reason
  `full-plugin-count-mismatch`, expected 5 full plugins, observed 8.
- No admission, map, ready, or forbidden event was accepted. The ignored
  capture remains preserved. Its transient unit
  `ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is collected
  with an empty cgroup, and retained root
  `runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact
  (device 54/inode 49929013). No project-owned runtime process survived.
- At this historical pre-live refusal checkpoint, Fixture B was not run. This
  identified only a fixture load-order/plugin-count boundary; CELL/RNAM/map,
  merge, attachment, generation, and throughput remained unproven. The next
  step was a separately reviewed load-order diagnosis, later superseded for
  bounded admission identity by the confirmed A/B evidence above.

## 2026-08-24 - Base-master-aware Fixture A/B contract repair

- Repaired the synthetic Fixture A/B contract to retain all five canonical
  full masters followed by `MergeMaster.esm` and the ordered sibling pair,
  for eight full plugins and zero light plugins. Stock behavior remains the
  unchanged five-master contract.
- Updated the generator manifest, runtime admission plan, admission/refusal
  validators, production parser fixture, isolated runner allowlists, and
  pre-launch `Plugins.txt` readback. Fixture WRLD runtime ID is now
  `05000800`; expected CELL IDs are A: `06000A08`, `07000A09`, `07000A0A`
  and B: `07000A08`, `06000A09`, `06000A0A`.
- The prior Fixture A refusal is **Confirmed** evidence only. The repaired
  eight-plugin order, zero-light runtime load, WRLD, and CELL IDs are
  **Inference/Hypothesis** pending a separately authorized live admission;
  no Skyrim launch was performed in this checkpoint.
- Synthetic validation passed: focused Python 49/49; full discovery 217
  collected (216 passed, one opt-in skip); offline Release, pinned-LZ4
  Release, and Debug CTest 30/30 each; production parser A/B; shell syntax,
  compileall, and diff-check. The rebuilt DLL is 1,374,720 bytes,
  SHA-256 `63544acf0dba43b4c6dfc058b2067f93e9aac1bedaa5dddd555a432529525927`;
  ZIP is 470,974 bytes, SHA-256
  `cd9c5d19eebeb409b104f1d3e64e9cd93c06551682545802b029664ff58bb6c8`.

## 2026-08-24 - Confirmed stock admission and retained cleanup

- Executed exactly one separately approved stock-solitude command with the
  current runner and received exit 0 in 16.133 seconds. The transient unit
  `ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported
  16.264 seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory.
- The ignored private capture contains exactly one validator-accepted schema-1
  `large-ref-merge-admission` record with `status=blocked`,
  `reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
  `kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
  `00037EDF`, and the canonical five-plugin order at indices 0–4. No forbidden
  map/ready event was accepted.
- Exact cleanup and retained-root finalization passed. The retained root is
  `runtime/private/large-ref-merge-20260824T140507Z-1309461`, whose read-only
  identity matched device 54/inode 49924587. The unit was collected with an
  empty cgroup and no project-owned Skyrim/SKSE/Wine process survived. This
  proves admission and cleanup/retention transport only; no RNAM/map, merge,
  attachment, grass-generation, or throughput claim follows. At this earlier
  stock-only checkpoint, Fixture A/B was not run; the later A/B evidence above
  supersedes that pending boundary for bounded admission identity.

## 2026-08-24 - Descriptor-bound runtime-root retention repair

- Preserved failed evidence from the one authorized dummy attempt at
  `ogc-large-ref-merge-20260824T123420Z-1234002-2470.service`: status 1 after
  approximately 2.45 seconds at
  `root-removal/root-removal-command/remove-command-failed`; the unit was
  collected (`not-found/inactive/dead`, empty cgroup), no matching process
  remained, and `/tmp/ogc-scope-probe-tjuc6zoq` remains preserved. The exact
  failed command cause is not present in the suppressed service output and is
  therefore **Unknown**.
- Automatic runtime-root deletion is removed. The lifecycle now calls
  `observer_finalize_runtime_root_retained` after exact cleanup and zero-process
  proof; it validates the root and held FD/device/inode identity, reports the
  canonical retained root, and performs no filesystem mutation. Garbage
  collection/deletion is a separately unsupported parent-owned boundary.
- Coverage includes retained nested content and symlink sentinels, identity/path
  substitution, missing/ambiguous roots, idempotent finalization, and the
  renamed `retain_status` evidence field. No additional probe was run during
  the implementation phase before the later approved host probe. No
  game/runtime or package rebuild was run during implementation. During diagnosis I
  accidentally removed and recreated only the empty `dummy-runtime` subtree
  inside the preserved evidence root while testing removal semantics; the
  parent/evidence files and all other preserved roots were left untouched; that
  root is no longer pristine filesystem-state evidence. Current non-runtime
  validation: cleanup-evidence 13/13, combined focused 106 tests (105 passed,
  one opt-in skip), full discovery 216 tests (215 passed, one opt-in skip),
  scanner/lifecycle shell suites, compileall, Bash syntax, and diff-check
  passed.
- The opt-in scope harness now creates and holds the dummy runtime directory
  in the parent, proves exact transient-unit collection after every normal
  client completion, and verifies retained-root type, device/inode, and
  sentinel identity before accepting status 0.
- The parent now generates the exact allowlisted transient unit identity
  before launch. Outer/inner systemd arguments, exclusive unit publication,
  timeout cleanup, and the retained validation marker all use and recheck that
  exact value; a valid-but-wrong unit cannot redirect cleanup proof.
- One subsequently approved harmless retained-root probe passed first try:
  unit `ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service`,
  status 0, exact complete diagnostic, exact retained marker, collected
  `not-found/inactive/dead` unit with empty cgroup, and no surviving scoped
  process. The root `/tmp/ogc-scope-probe-iuzfg5yc` remains intentionally
  preserved. This confirms cleanup/collection/retention transport only; it
  does not establish Proton, Skyrim, stock, or map semantics.

## 2026-08-24 - Bounded capture-helper refusal protocol

- Confirmed one dummy run reached cleanup but the descriptor-bound capture
  helper refused before producing the success protocol: status 1 after
  approximately 2.189 seconds under unit
  `ogc-large-ref-merge-20260824T115250Z-1192414-4718.service`, with closed
  stage `cleanup-prefix-scan/scan-failed` and authenticated detail
  `status=2`, `descriptor-bound scanner capture failed`. The unit was
  collected, no matching process remained, and
  `/tmp/ogc-scope-probe-ft927p9y` remains preserved. The precise helper
  failure cause is **Unknown**; no additional helper-diagnostic probe was run
  for that historical repair checkpoint.
- Capture-helper failures now emit one bounded ASCII/backslash-escaped hex
  refusal record; lifecycle reads one newline-terminated record through a
  direct-child coprocess, performs a second EOF check, and accepts only exact
  canonical decimal/hex fields and allowed ASCII payload bytes. Success
  protocol and scanner output bounds are unchanged.
- Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
  passed, one opt-in skip), 110 combined focused tests (109 passed, one
  opt-in skip), and 208 full Python tests (207 passed, one opt-in skip).

## 2026-08-24 - Authenticated scoped capture-helper membership

- Confirmed one dummy run reached cleanup but rejected an environment-less
  in-cgroup process (PID 1169127) because it had no scoped prefix identity
  (`status=3`). Read-only process topology makes attribution to the
  descriptor capture helper an **Inference**, not direct retained proof; the
  historical 2.176-second scanner cause remains **Unknown**. The unit was
  collected and `/tmp/ogc-scope-probe-4bk4b8h7` remains preserved; no
  additional membership-diagnostic probe was run for that historical repair
  checkpoint.
- Scoped scan now excludes only a capture helper whose PID/starttime, UID,
  held-cgroup membership, and direct parent runner identity all revalidate;
  the scanner additionally proves it is that helper's direct child. Scanner/
  verify/signal CLI trust cannot be forged or broadened. The pre-repair
  focused counts remain historical; post-repair counts are recorded in the
  latest section above. New
  tests cover wrong starttime, parent, UID, membership, duplicates, forged
  sibling chains, and unrelated environment-less cgroup members.

## 2026-08-24 - Dummy scope harness runtime-directory capability repair

- Confirmed one controlled dummy harness run reached cleanup but failed at the
  descriptor-bound prefix scan because the opt-in harness had omitted its
  held runtime-directory FD (`status=2`, identity missing). The unit was
  collected and the preserved `/tmp/ogc-scope-probe-vexk6tce` root was not
  removed; no additional probe was run for that historical repair checkpoint.
- The harness now opens and identity-attests its dummy runtime directory,
  registers both cgroup/runtime descriptors after opening them, exports the
  runtime identity, and closes both capabilities in the external child while
  retaining them in the parent/trusted capture path. Synthetic coverage
  proves the boundary without launching Proton or Skyrim.

## 2026-08-24 - Descriptor-bound scanner capture

- Replaced lifecycle pathname-based scanner temporaries with anonymous
  `O_TMPFILE` capture against the held runtime directory descriptor. The
  trusted helper bounds scanner output and reads it back from the anonymous
  file descriptor; there is no namespace entry, replacement race, or unlink
  cleanup path.
- Callers without a validated runtime-directory FD now fail closed; the
  admission and collision runners export the held descriptor identity. The
  helper closes all inherited descriptors except the authenticated runtime
  and, in scoped mode, cgroup descriptors; the scanner child uses
  `close_fds=True` with only the cgroup FD passed when required.
- Synthetic coverage includes missing-FD, anonymous-capture unsupported and
  nonregular rejection, runtime-path replacement, output-size, newline,
  scanner-status, scoped-FD routing, and direct-child reap cases. No runtime,
  probe, or package rebuild was performed.
- The exact-prefix shell suite uses a bounded synthetic `/proc` view for its
  owned test processes, avoiding unrelated host metadata while retaining real
  pidfd cleanup assertions; it passes without a runtime launch.
- Confirmed and cleared one stale project-owned validation chain left by an
  earlier mis-invocation of `bash tests/test_observer_prefix_process_scan.py`;
  it invoked ImageMagick's `import` helper and was terminated only by its
  exact verified PIDs. The intended scanner test was rerun with `python3`.
- Documented the sole direct-child cleanup exception: after capture failure,
  the helper may use its live `subprocess.Popen` handle for bounded
  terminate/kill and wait/reap. Prefix identities remain scanner-held-pidfd
  only; no arbitrary numeric/process-group/name signaling is authorized.

## 2026-08-24 - Bounded scanner capture and detail authentication

- Reworked lifecycle scanner capture to measure the bounded temporary file in
  bytes before reading it, preserving trailing newlines and rejecting
  limit-plus-one output without silent truncation. The configured limit is
  validated before arithmetic and capped at 65,536 bytes.
- Scanner-detail diagnostics now use an exclusive current-run creation marker,
  an exact byte cap under the C locale, and bounded no-follow parent reads;
  stale/preexisting detail files cannot stand in for a failed writer.
- At that pre-coprocess checkpoint, focused validation collected 109 tests
  (108 passed, one opt-in skip); the later framing repair's current counts are
  recorded in the latest section. No additional runtime/probe was launched
  during this pre-probe repair and no package rebuild was needed.

## 2026-08-24 - Opt-in scope-probe diagnostic preservation

- Confirmed exactly one harmless probe attempt at 2026-08-24 04:00:46 CDT:
  unit `ogc-large-ref-merge-20260824T090046Z-1086123-10274.service` returned
  status 1 after 2.177 seconds. The unit was collected; no matching process
  or temporary artifact remained. No Proton, Skyrim, modlist, or preserved
  runtime root was touched.
- The failure stage remains **Unknown**: the old test asserted subprocess
  success before reading its test-owned diagnostic, and `TemporaryDirectory`
  cleanup erased that file when the assertion failed. Journal output only
  establishes start/started/main-exited-status-1/failed.
- The opt-in harness now installs an early inner-service EXIT diagnostic with
  closed phases, exact stage/reason pairs, bounded status, and strict parent
  parsing before any assertion. The outer bootstrap path cannot overwrite an
  inner record; missing output remains explicitly Unknown. Parent reads are
  bounded no-follow regular-file reads with identity re-attestation, and
  phase/stage pairs are correlated. Synthetic tests cover scope, cleanup,
  runtime retention, malformed/missing, replacement/oversize/nonregular, and
  success records. No real probe was retried at that historical checkpoint.

## 2026-08-24 - 0.3.67 cleanup-stage evidence checkpoint

- Added closed cleanup/runtime-retain stage and reason tracking across the
  isolated lifecycle. Dynamic scanner text remains diagnostic only; a
  validated admission whose cleanup or guarded runtime retention fails remains
  status 1 and preserves its runtime root.
- Added descriptor-bound, deterministic `CleanupFailure.json` evidence for
  that semantic-success/cleanup-failure path. It is exclusive, no-follow,
  fsynced, fully read back, and directory-entry re-attested; it cannot permit
  destructive mutation.
- Synthetic cleanup-evidence coverage passed 9/9. The latest focused
  cleanup/scoped/admission/refusal/runtime-capture run collected 107 tests (106
  passed, one opt-in skip), and full Python discovery collected 205 tests (204
  passed, one opt-in skip). The one opt-in harmless
  transient-cgroup dummy-child probe returned status 1 without a diagnostic,
  so it did not prove the full success path and was not retried. No Proton,
  Skyrim, modlist, preserved root, or unrelated process was touched.
- An earlier non-runtime full-discovery attempt initially hit one existing
  deadline-sensitive ownership-test error; its immediate rerun passed 190
  tests (189 passed, one opt-in skip). This is separate from the
  2.177-second real probe: that probe's stage remains Unknown and is not
  classified as deadline-sensitive.
- A later approved opt-in invocation failed **before launch** in 0.001 seconds
  because the Python harness passed unsupported `capture_output` to
  `subprocess.Popen`. No Popen child, transient unit, or process existed; the
  preserved `/tmp/ogc-scope-probe-zcsv2frg` root contains only prelaunch
  harness artifacts and is intentionally retained. This is not runtime or
  cleanup evidence.
- Replaced that call with explicit `stdout=PIPE`/`stderr=PIPE` kwargs and a
  mocked regression. At that historical turn the corrected harness had not
  yet been rerun; it was subsequently run under separate approval and the
  retained-root result is recorded in the latest section.
- A separate approved dummy experiment later reached the harness cleanup
  stage once: unit `ogc-large-ref-merge-20260824T095316Z-1121275-8032.service`
  returned status 1 after 2.176 seconds with the closed event
  `runner-cleanup/cleanup-prefix-scan/scan-failed`. The unit was collected,
  no matching process remained, and `/tmp/ogc-scope-probe-e70zeezu` was
  preserved with its diagnostics. The precise scanner cause remains Unknown;
  this is not map/runtime evidence.
- Tightened test-only timeout cleanup: `is-active` rc=4 is accepted only
  after a successful exact state query proves `LoadState=not-found` and a
  separate load-state query agrees. Delayed collection is polled within the
  cap; manager/query errors and unexpected states fail closed. The direct
  `systemd-run` client is independently reaped with bounded
  communicate/terminate/kill steps after the service-proof attempt.

### Reviewer repair: child quiescence and FD capability boundary

- Added parent-only bounded reaping of tracked direct-child zombies/gone
  processes immediately before exact prefix scans. Live children remain for
  the scanner; identity changes fail closed. Added a zombie-order regression.
- Registered held directory FDs in a capped unique close list and close them
  in external Proton/Gamescope/wineserver child shells immediately before
  exec. Registry helper Proton subprocesses now state `close_fds=True` with an
  empty `pass_fds` tuple. Parent-held FDs remain available.
- Replaced independent cleanup stage/reason sets with exact allowed
  reason-per-stage pairs and adversarial cross-pair tests. The opt-in real
  probe was redesigned with test-owned EXIT diagnostics and actual tracked
  launcher cleanup ordering, but was not executed in this repair pass.
- Corrected startup ordering so every sensitive FD is registered only after
  its authenticated open (including the cgroup descriptor); added a source
  order regression. The probe assertion now requires its explicit
  `root-retained=yes` marker.

## 2026-08-24 - 0.3.67 canonical stock-master admission contract

- Updated only the stock admission plan from the prior two-master assumption
  to the exact five-name/index hypothesis: `Skyrim.esm`, `Update.esm`,
  `Dawnguard.esm`, `HearthFires.esm`, and `Dragonborn.esm`, with zero light
  plugins still required.
- Updated stock `Plugins.txt`, admission validation, and permutation tests.
  Fixture A/B is repaired to the five-master base followed by three synthetic
  full plugins; sibling index recomputation remains explicitly fixture-case-only.
- The earlier observed count of five is **Confirmed**; mapping those entries
  to this canonical base-master order was an **Inference/Hypothesis** during
  implementation. Target-input attestation still covers Skyrim.esm only and
  does not claim hashes for all five masters. No runtime was launched during
  implementation.
- Verification passed: focused admission/refusal/runtime-capture tests 47/47,
  full Python discovery 167 (166 passed, one opt-in skip), and offline Release,
  pinned-LZ4 Release, and Debug CTest matrices 30/30 each. The fresh capped
  0.3.67 package contains a 1,374,208-byte DLL (SHA-256
  `c4be02371b1d1770153a2df3cf8dc2be1b2cef225f12dbd182f5fb9ea9a1a804`) and a
  470,868-byte ZIP (SHA-256
  `a71ab08c8256eb75c0d4a0b456fbb935118c6a0493fd37fef051fd57c6a1f6f3`).
- An earlier approved stock run then emitted exactly one validator-accepted
  blocked admission with the canonical five-plugin order and returned status 1
  after 16 seconds because exact-prefix cleanup did not prove zero ownership.
  Its runtime root remains preserved at
  `runtime/private/large-ref-merge-20260824T075628Z-1061771`; no fixture,
  map, modlist, or unrelated-process action followed.

## 2026-08-24 - 0.3.66 controlled stock refusal run

- Executed exactly one approved stock-solitude run with the current 0.3.66
  package. It returned status 3 in 15 seconds and produced exactly one
  validator-accepted `large-ref-merge-refusal` event:
  `full-plugin-count-mismatch`, expected full-plugin count 2, observed count 5.
  The record attests runtime `1.6.1170.0`, case `stock-solitude`, and WRLD
  `00037EDF`; no admission, map, ready, or forbidden event was present.
- The runner preserved the exact private capture and runtime root after the
  prompt refusal path. `refusal.jsonl` and deterministic `RefusalSummary.json`
  were parsed and hashed; no fixture run or map interpretation was authorized.
  The plugin reached SKSE/DataLoaded refusal, so the smallest next experiment
  is a separately approved load-order/plugin-admission diagnosis, not map
  traversal.

## 2026-08-24 - 0.3.66 structured large-reference refusal boundary

- Added schema-1 `large-ref-merge-refusal` records for bounded kDataLoaded
  validation failures. Reasons are closed and granular (plugin counts/entry
  identity, WRLD/CELL readability/identity, and large-reference storage); only
  identities already validated at the failing gate are included. Allocation or
  unknown-exception paths remain literal fallback diagnostics and cannot emit
  a structured refusal record. No live map is traversed.
- Added `tools/validate_large_ref_refusal.py` and adversarial coverage for
  strict keys/types, identity, detail fields, prefixed logger decoding,
  duplicate/cross-event/map rejection, and held descriptors.
- The isolated runner now classifies exactly one refusal separately from an
  admission, writes held-and-re-attested `refusal.jsonl` and a deterministic,
  valid non-success `RefusalSummary.json`, preserves raw diagnostics, and exits
  promptly with status 3. The refusal summary is not `Summary.json` and no
  successful summary is written for refusal. Admission remains the only
  successful path; mixed, duplicate, malformed, or forbidden events fail
  closed. No runtime was launched for this implementation.

## 2026-08-24 - 0.3.65 WRLD RNAM admission-only runtime proof

### Scoped launcher ownership safety checkpoint

- Added a mandatory, unique transient user-systemd boundary before the
  admission runner creates capture/runtime state or starts Proton. The pinned
  host rejects `--scope --wait` together, so the runner uses the tested
  `--service-type=exec --wait --collect` equivalent with
  `KillMode=control-group`, then proves the exact unified cgroup path under
  the current user's `app.slice` before continuing. It holds the cgroup
  directory device/inode and bounded `cgroup.procs` identity for the complete
  cleanup lifetime; unavailable/mismatched user managers fail closed.
- Added opt-in scoped process scanning. The admission runner enumerates only
  PIDs from its held cgroup, rechecks membership around pidfd opening and
  exact UID/starttime/two-variable prefix identity, and never falls back to a
  global `/proc` census or numeric signal. Inside-cgroup malformed/partial
  metadata remains a cleanup error; unrelated outside-cgroup processes are
  not inspected.
- Scoped mode is now explicitly disabled when the lifecycle is sourced and is
  enabled only after a held cgroup device/inode/path revalidation plus an
  authenticated runner PID/starttime capture. Inherited cgroup variables or
  descriptors cannot opt a legacy runner into scoped enumeration. Both
  `cgroup.procs` readers consume bounded short reads through actual EOF and
  reject cap overflow; an inside-cgroup member without both ownership
  variables, or with a foreign UID, fails closed unless it is the authenticated
  runner/scanner infrastructure.
- Prefix initialization and registry setup are now tagged background helpers
  with finite observation windows and exact ownership tracking. A timeout
  leaves evidence/root state for the existing scanner's held-pidfd cleanup;
  no `timeout`, process-name kill, or numeric TERM/KILL path was added. A
  harmless `/bin/true` bootstrap/validate-and-hold systemd probe and synthetic
  cgroup/scanner tests passed; a tagged-helper timeout test confirms no second
  wineserver helper is launched after timeout/identity failure;
  no Skyrim/runtime experiment was launched for this checkpoint.

- Bumped the development package to 0.3.65 while retaining schema 20. The
  `large-ref-merge` mode now emits a separate
  `large-ref-merge-admission` event only after exact runtime, hash, target,
  loaded-plugin, and fixture-CELL identity checks. The event is explicitly
  `status=blocked`, `reason=map-stability-unproven`, and contains no live map
  arrays or content. Live `BGSLargeRefData`/`BSTHashMap` traversal and CELL
  attachment remain refused.
- Added exact stock and fixture A/B loaded-plugin admission checks. Fixture
  events derive order-specific runtime FormIDs and validate all three
  sibling-created exterior CELL coordinates and WRLD provenance after
  readability checks. Added a separate strict event validator and adversarial
  tests for duplicate/malformed/ready/map-containing/wrong-identity events.
- Repaired the isolated runner to poll exactly one validated admission event
  while the launcher is active, then finalize with the existing bounded
  exact-prefix pidfd cleanup path. It does not wait for Skyrim to exit
  naturally. Stock remains the mandatory first smoke; fixture A/B are gated on
  stock success. The approved effective stock smoke returned status 1 without
  an admission event: `skse64_loader.log` reached `launching`, while
  `skse64.log` was empty and no `GrassOracle.log` or `admission.jsonl` was
  produced. The exact runtime root
  `runtime/private/large-ref-merge-20260824T041442Z-956390` and capture
  `captures/private/large-ref-admission-stock-20260824T-runtime-final` remain
  preserved because exact-prefix cleanup refused ambiguous process metadata;
  no A/B run was started. A prior polling error-propagation defect had also
  invoked the non-executable validator and reported `Permission denied`; the
  runner now uses `python3`, propagates extraction/validation failure, rejects
  legacy ready/map events, and preserves raw logs securely. No runtime
  admission is claimed.
- Closed the admission-output TOCTOU window: the poll keeps the exclusive
  `admission.jsonl` descriptor open, passes that exact descriptor to the
  validator, and re-attests its directory entry by device/inode before and
  after the summary write. Focused tests cover unlink/replace attempts and
  require rejection without a summary.
- Post-review hardening holds the fresh capture/runtime/prefix directory
  descriptors and traverses candidate logs only through descriptor-relative
  no-follow opens. Normalized admission, summary, and preserved raw
  diagnostics are exclusive bounded writes through the held capture
  descriptor. Real spdlog prefixes are decoded strictly, forbidden legacy map
  events are rejected, and extraction failure cannot invoke the validator.
  This is static/test evidence only; the preserved stock no-event attempt was
  not repeated.
- Added launcher-harness parity with the validated isolated REFR/collision
  prerequisites: the admission runner now validates and holds the explicit
  Steam client root, passes that root (not the selected Proton directory) to
  prefix initialization, registry setup, and launch, and rechecks the pinned
  Proton binaries. After dedicated-prefix containment is proven, it writes and
  reads back the overlay `installed path` registry value using the same
  isolated Proton environment before launch. Readback requires one exact
  case-sensitive `installed path`/`REG_SZ` row and exact decoded overlay
  payload equality (UTF-8/UTF-16 accepted);
  duplicates, traversal, and prefix/suffix variants fail closed. Normal Steam
  compatdata remains read-only guard scope. This is a source/test-confirmed harness correction;
  its causal relationship to the prior no-event smoke remains **Unknown**.
- Executed exactly one fresh stock-solitude attempt with the parity runner at
  `captures/private/large-ref-admission-stock-20260824T044924Z-parity`. It
  reached dedicated-prefix initialization but failed closed during the exact
  registry setup before Gamescope/Skyrim launch; bounded query output did not
  contain one accepted `installed path` row. No admission, map, ready, or game
  log event was produced. Exact-prefix cleanup refused ambiguous process
  metadata (`/proc/954022/environ`), so the fresh root
  `runtime/private/large-ref-merge-20260824T044924Z-969631` and capture remain
  preserved. This is a confirmed parity-harness failure, not evidence about
  Skyrim plugin admission; no fixture A/B run was attempted.
- Hardened the next launcher prerequisite without launching runtime: registry
  query output is now produced by a descriptor-created fixed ASCII
  `query-installed-path.cmd` under `C:\ogc-registry`, invoked through
  `cmd.exe /d /s /c call`, rather than relying on a fragile inline command or
  Unix-side Proton stdout. The script's key, value, and output path are fixed;
  the script bytes/inode and output bytes/inode are re-attested, while the
  expected overlay is compared only after bounded descriptor-relative
  readback. Added query nonzero, script symlink, missing-output, symlinked,
  malformed, and outer-diagnostic synthetic coverage.
- Narrowed cleanup classification only for a clearly external non-Wine process
  whose cwd is outside the owned runtime and whose single normalized ownership
  variable is also outside it. Likely-Wine, runtime-cwd, in-scope, malformed,
  unreadable, duplicate, and uncertain metadata still fail closed; exact
  two-variable ownership and pidfd-only signaling are unchanged. Added
  synthetic external-partial and likely-Wine-partial regressions.
- Executed the one approved fresh `stock` admission attempt with capture
  `captures/private/large-ref-admission-stock-20260824T-approved01`. It
  returned status 1 after dedicated-prefix setup; the preserved root
  `runtime/private/large-ref-merge-20260824T061012Z-1010861` contains no
  admission, GrassOracle, SKSE, or Gamescope log. Its only bounded registry
  query artifact is 25 bytes with SHA-256
  `efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`;
  it decodes as `reg: Invalid system key.\r\n`. That direct Windows-side
  diagnostic is Confirmed; the precise cmd/Wine parsing mechanism remains
  Unknown. No accepted registry row or runtime event exists. The root/capture
  remain preserved, no fixture run was started, and no map evidence is claimed.
- Executed exactly one new fixed-batch `stock` attempt with capture
  `captures/private/large-ref-admission-stock-20260824T-registrycmd01`. It
  returned status 1 after the default 1200-tick admission poll
  (1,229.559 seconds). The descriptor-created query script was 187 bytes
  (SHA-256 `f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`);
  its 253-byte output and copied registry diagnostic matched
  (SHA-256 `4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558`)
  and contained one exact decoded `installed path`/`REG_SZ` row matching the
  overlay. Registry setup therefore cleared. The launcher produced bounded
  `skse64.log`, `GrassOracle.log`, and `gamescope.log` files but no admission,
  summary, or forbidden map/ready event; the validator was not invoked because
  no admission record was extracted. The exact runtime root and capture remain
  preserved, no fixture/retry was made, and no map evidence is claimed.

## 2026-08-23 - 0.3.64 WRLD RNAM runtime-map admission boundary

- Added the explicit `large-ref-merge` mode for Skyrim 1.6.1170.0. At
  `kDataLoaded`, before any deliberate cell attachment by this mode, it
  validates one allowlisted WRLD and then stops at an explicit
  `map-stability-unproven` gate. It does not iterate live
  `TESWorldSpace::BGSLargeRefData` maps or emit runtime map content until a
  synchronized snapshot seam is proven. No map is wired into collision or
  generation code.
- Added deterministic project-owned master/sibling fixture generation for
  duplicate, mismatch, moved, deleted, and initially-disabled RNAM/REFR cases,
  plus a strict capture summarizer/comparator and focused C++/Python tests.
  Fixture bytes are created only under ignored private runtime/capture paths.
- Added an isolated headless runner that reuses the validated Gamescope,
  INI/archive overlay, plugin-list, and pure `launch-headless-fixture.sh`
  boundary. It keeps exact project-private prefix ownership, lifecycle cleanup
  through the existing pidfd scanner, immutable overlay checks, and guarded
  root removal. Earlier direct-loader stock attempts are retained only as
  inconclusive private diagnostics; no new runtime launch is permitted until
  parser/resolver and all build gates pass. The final modlist, GUI, collision
  integration, and generation remain untouched.
- Reviewer repair: fixture validation now runs through the production parser /
  resolver (`offline/tests/LargeReferenceFixtureParserTests.cpp`), runtime
  WRLD overrides retain raw master-slot ID `00000800` (while newly-created
  sibling CELLs retain their current-plugin slot), and runtime IDs are derived
  from the complete load order. The runtime listener is noexcept-safe with a
  literal `OutputDebugStringA` fallback (no SKSE/fmt sink in catch paths) and
  a pre-traversal `map-stability-unproven` admission gate.
  Canonical JSON validation rejects forged iteration, duplicate keys, and
  non-contiguous raw order. No post-repair runtime launch was performed.
- Final fixture-validity repair: generated TES files now use FourCC-labelled
  top-level STAT/WRLD groups, legal type-1 -> type-4 -> type-5 nesting, CELL
  records followed by sibling type-6 Cell Children groups, and type-8/9 REFR
  children. TES4 HEDR version/count/next IDs, master flags, WRLD DATA, XCLC
  coordinates, and signed block/sub-block labels are checked by the
  independent project hierarchy validator; production PluginScanner behavior
  remains generic and unchanged. The generator's pre-write walk is only a
  bounds check, and external parser/Skyrim engine acceptance remains Unknown.
  Focused Python validation is 9/9 and full discovery is 103/103. No runtime
  launch was performed.

## 2026-08-23 - 0.3.63 fixture-first owner-thread VEH observer

- Bumped the development package to 0.3.63 while retaining schema 20. Added a
  platform-neutral fixed-capacity two-site observer core that plans two free
  x64 execute slots, restores the full exposed DR0-DR3/DR6/DR7 state and
  preserves unowned DR6 status while armed, filters
  owner/generation/site/debug-status identity, captures at most 13 pairs, and
  handles owned duplicate/capacity/out-of-order traps without leaving an
  owned breakpoint exception unhandled.
- Added the Windows controller boundary and an unwind-described MASM fixture.
  Only the controller thread calls OpenThread/SuspendThread/GetThreadContext/
  SetThreadContext/ResumeThread; the owner uses finite event handshakes. VEH
  registration is singleton-CAS protected, allocation-free, and guarded by a
  process-static early-entry drain. Failed restore/removal remains
  retained-disabled and fail-stop protected; no CollisionProbe or Skyrim
  integration was added.
- Strict host core tests pass in normal and NDEBUG modes. The pinned Windows
  BUILD_TESTING fixture target compiles and links with llvm-ml-18/clang-cl and
  registers as CTest. A fresh exact-prefix Proton 10.0 diagnostic reached all
  13 calls and disarmed cleanly, but the instrumented fixture exited status 1
  (expected fail-closed assertions) because normal Proton
  delivered zeroed DR0-DR3/DR6/DR7 fields to the VEH; the fixture-only fallback
  observed 26 exact entry/post traps and the strict observer correctly published
  no samples. The single pidfd cleanup invocation proved zero exact processes
  and removed only that root. This is a bounded Proton compatibility blocker,
  not native-Windows proof. Runtime ABI and exact-three promotion remain
  prohibited.
- Corrected armed DR6 setup to clear only the two newly owned sticky status
  bits while preserving unowned status and restoring the complete original
  DR6 on disarm. Added regression assertions and compile-time Windows
  `CONTEXT` size bounds for the fixed sample storage.
- Added an exact armed-context readback gate before disarm writes: external
  debug-register changes now retain the handler and report
  `context_changed_before_disarm` instead of being silently overwritten.
- Added pinned Proton/Wine source diagnosis for the zeroed Proton VEH fields.
  The remote-arm/owner-cache explanation is labeled Inference, the installed
  embedded Wine revision remains Unknown, and the next one-site native-versus-
  exact-Proton remote/self-arm plus TF-control experiment is recorded without
  weakening DR6 authentication.
- Closed the disarm admission window: every core exception entry is counted
  before state/identity admission, disarming owned traps clear only their DR6
  bit and set RF without sampling, and mismatched events still continue search.
  Arm pre-write context changes now resume without writing stale state, while
  rollback failures retain their exact write/readback/resume reason. The
  Windows owner handshake uses `SignalObjectAndWait` on the request event so
  the controller cannot suspend or mutate context until the owner is parked;
  timeout zero is rejected before publication, and a post-publication timeout
  or wait failure is fail-stop rather than cancel/retry. Disarm rechecks the
  admission counter under owner suspension and boundedly resumes and retries
  if an entry was already active.
- Added a static request-handshake contract test covering the no-pending-state
  invariant, zero-timeout pre-publication rejection, one kernel request wait
  per operation, and fail-stop handling after publication.

## 2026-08-23 - 0.3.62 safety checkpoint

- Bumped the development package to 0.3.62 while retaining schema 20. The
  generated Windows context cave is now unconditionally rejected with the
  explicit `unwind-metadata-unproven` admission reason before allocation,
  quiescence, patching, callback publication, or sampling. The actual install
  seam and the narrow ABI path share this pre-mutation gate; focused tests
  prove a rejected install performs no synthetic mutation. Relocation and
  transaction tests remain synthetic safety groundwork only.
- Recorded the replacement architecture as a hypothesis: two owner-thread
  execute hardware breakpoints observed by a minimal allocation-free VEH,
  installed/restored by a controller thread with saved Windows-exposed
  DR0-DR3/DR6/DR7 state and a
  lock-free owner handshake. No replacement observer or runtime ABI capture
  was implemented, and exact-three promotion remains prohibited.
- Strict native and capped Windows/package validation passed; cross-built
  Windows tests were compiled and registered but not executed because Wine is
  unavailable. One clean bounded non-Skyrim `cmd.exe /c exit` Proton smoke
  created a fresh exact project prefix, reached a zero-process proof with
  ownership variables confined to tracked children, and removed only that
  root. No Skyrim or ABI runtime was launched. An earlier parent-export harness
  attempt is retained only as non-evidence.

## 2026-08-23

- Corrected isolated collision cleanup so the launcher, external observer, and
  wineserver helpers carry the exact canonical prefix variables and are only
  observed by bounded read-only waits. Numeric TERM/KILL was removed from all
  lifecycle paths; the exact-prefix scanner's held-pidfd operation is now the
  sole process-termination route. Timed-out helpers are tracked, a second
  helper is not started, and failures preserve the runtime root. Focused shell
  regressions cover simulated live/reused PIDs, no unproven waits/signals,
  exact environment propagation, and scanner-only cleanup. No runtime was
  launched for this correction.

- Closed the confirmed isolated collision-runner Wine descendant cleanup gap:
  cleanup now addresses only same-UID processes whose normalized
  `WINEPREFIX` and `STEAM_COMPAT_DATA_PATH` exactly match the validated fresh
  runtime prefix. It performs bounded Proton `wineserver -k` and `-w`, opens a
  pidfd before final identity revalidation, and signals only through that
  retained pidfd; there is no numeric-PID fallback. Runtime-root removal still
  requires a fresh zero-process proof, while cleanup failure preserves runtime
  evidence and cannot claim success. Synthetic tests cover delayed/
  TERM-ignoring services, deleted-cwd residue, unrelated-prefix survival,
  ambiguous `/proc`, PID reuse, pidfd ordering/ESRCH/unsupported-kernel paths,
  idempotence, runtime-cwd ambiguity, signal cleanup, and bounded
  post-KILL/reap waits that never wait on an unproven live child. One controlled Proton
  `cmd.exe /c exit` non-Skyrim smoke passed; no Skyrim launch or ABI capture
  occurred.

- Bumped the development oracle to 0.3.61 while retaining schema 20. Added a
  fixed-capacity, independently verifiable RIP-relative disp32 relocator for
  the helper-entry observer: only complete straight-line normal memory operands
  whose absolute targets remain inside the audited module are admitted. The
  prepared cave copy re-decodes the original, proves exact target equivalence,
  verifies the actual cave bytes, flushes the complete generated cave, rejects
  tampering and unrepresentable new displacements, and preserves the existing
  transactional install/restore gates. Synthetic strict tests cover
  positive/negative and multiple relocations, operand-width module bounds,
  unsupported control flow, malformed plans, and copied-byte tampering.
  The helper/post site selector now performs this analysis before admission.
  The decoder also requires no branch metadata, rejects interrupt and UINTR
  categories (including SGX/VTX transitions), and rejects IP/EIP-relative
  address-size forms; synthetic INT3, software-interrupt, UIRET, virtualization,
  enclave, and EIP-relative regressions are covered. The fail-closed policy now
  mirrors the REFR control-flow safety precedent for CET (except ENDBR32/64),
  UD0/UD1/UD2, IRET/IRETD/IRETQ, RSM, and XBEGIN/XEND/XABORT; synthetic UD2,
  CET INCSSPD, XEND, and XABORT regressions are covered.
  Runtime ABI capture, arithmetic promotion, and Skyrim launch remain absent.

- Extended the ignored private SetRotation window diagnostic to capture the
  pinned quaternion-helper range as well as the implementation and post-call
  windows. One fresh window-only pine04 run produced all three bounded 16-line
  windows. The prior schema-20 ABI attempt is explicitly non-evidence. The
  new normalized diagnostic classification identifies the helper entry as
  blocked by its RIP-relative displaced instruction, while the post-call site
  has a safe straight-line boundary. No relocation rule was weakened and no
  alternate hook architecture or ABI behavior was promoted.

- Bumped the development oracle to 0.3.60 and schema 20 for a fail-closed,
  development-only SetRotation helper entry/exit observer design. The public
  contract retains only bounded normalized context roles and exact numeric
  lanes; no runtime ABI capture or arithmetic/provider promotion is claimed.
  The pinned Windows container now builds the Release plugin/package after
  retaining validated patch ranges for post-restore re-attestation. Runtime
  launch remains blocked pending transactional Windows-hook review and
  exact-three capture. Added ADR-0049 and the schema-20 observer experiment.

- Bumped the development oracle to 0.3.59 and schema 19. Expanded the
  pine04-only SetRotation through-path observer to 13 reviewed finite
  discriminator inputs, including sign, negative-W, W=0, layout, and norm
  controls. Three fresh final-source processes agree on all normalized output
  fields; a separate pine05 process retains the experiment absent. Named
  clean-room aggregate candidates remain diagnostic only: helper ABI,
  register ownership, SIMD association, and general arithmetic remain
  Unknown. Added ADR-0048 and updated the experiment entry.

- Bumped the development oracle to `0.3.58` and schema 18. Added an isolated
  pine04-only SetRotation through-path experiment with six fixed binary32
  quaternion inputs, complete 12-lane matrix-column outputs, per-sample
  translation invariants, common identity reset, and unconditional original
  motion restoration. The record explicitly identifies verified SetRotation
  output rather than claiming a direct helper ABI; helper ABI and arithmetic
  remain Unknown. Added ADR-0047 and the schema-18 experiment entry.
  A private clean-room comparison fits all `216/216` complete matrix lanes;
  conventional diagonal ordering misses 9 and normalize-first misses 96.
  This bounded through-path fit does not promote helper arithmetic or ABI
  attribution.
- Bumped the development oracle to `0.3.57` and schema 17. Three fresh
  isolated pine04 processes resolve the final `SetRotation` call at
  `0xBE65FE` to the unique unwind-described quaternion helper at
  `0xA89B70`, range `[0xA89B70,0xA89C07)`, with complete reachable control
  flow and no helper callees/tail jumps. Added bounded helper identity and
  closure fields, F-135, and ADR-0046. The helper ABI, SIMD association, and
  general quaternion arithmetic remain Unknown; no standalone provider or
  production collision/CGID behavior is wired.
- Bumped the development oracle to `0.3.56` and schema 16, resolving
  `hkpMotion::SetRotation` through two exact pinned leaf adapters into one
  unwind-described implementation range. Three fresh isolated pine04
  processes agree on the complete normalized chain and exact hashed ranges.
  Added fail-closed direct-jump decoding, hop/cycle/bounds validation, a
  private fixed-window diagnostic mode, F-134, and ADR-0045. No raw runtime
  bytes are retained publicly, and general quaternion arithmetic, production
  collision, provider/generator, and CGID paths remain unsupported.
- Bumped the development oracle to `0.3.55` and schema 15 for a bounded
  pine04-only `hkpMotion::SetRotation` reset. After exact identity was forced,
  reapplying the captured quaternion restored both swept quaternions and all
  nine original motion-matrix bits across three fresh processes. This proves
  the pine04 diagonal residuals are reproduced by the native quaternion-to-
  matrix path rather than retained independently by the loader. Added F-133
  and ADR-0044. General SIMD arithmetic and production collision/CGID wiring
  remain unsupported.
- Added the first exact nonidentity owner-rotation placement slice. A private
  owner-only derivative changes pine05's Ni matrix to an exact positive-Z
  quarter turn while retaining the original rigid body. Three isolated schema-
  14 processes agree exactly and show nonzero/one-ULP native motion residuals
  rather than an exact matrix transpose. Added F-132 and
  ADR-0043. The isolated candidate now accepts only exact identity or this one
  captured quarter turn; all other rotations, production collision wiring,
  and CGID behavior still fail closed or remain unchanged.
- Completed two complementary private controlled-asset exact-three groups for
  capsule rotation causality. Replacing only pine05's serialized rigid
  quaternion with identity leaves every captured native output unchanged;
  replacing only its owner Ni rotation with identity makes both native swept
  quaternions and the motion matrix exact identity despite the unchanged
  rotated rigid quaternion. Added F-131 and ADR-0042. The isolated placement
  candidate now uses the evidence-backed mixed source—owner-world rotation and
  serialized rigid translation—and still fails closed outside exact identity
  owner rotation. General owner-path conversion and production collision/CGID
  wiring remain unsupported.
- Bumped the development oracle to `0.3.54` and schema 14, binding the first
  source-distinguishing translated capsule after one rejected preflight. Three
  fresh processes agree exactly. Native motion translation equals serialized
  rigid translation directly, while component-wise binary32 owner-world Y
  times captured scale is one ULP lower. Added F-130 and ADR-0041, retained the
  exact fixture in the standalone placement/ray regression corpus, and
  expanded exact local-ray coverage from 27 to 36 outcomes. General rotation,
  composition, provider wiring, and CGID collision remain unsupported.
- Bumped the development oracle to `0.3.53` and capture schema 13 after schema
  12 added exact direct reads of both declared native swept-transform
  quaternions. Exact-three groups for pine05, pine04, the translated branch,
  and a newly bound multi-node pond-fish capsule agree; both native
  quaternions are identical within each fixture. Pond fish maps serialized
  quaternion components one ULP below signed half to exact signed halves, but
  its composed owner rotation/translation predicts the same native motion
  transform as its serialized rigid fields. Superseded ADR-0039 with ADR-0040:
  neither correlated source is promoted, general matrix arithmetic remains
  unsupported, and provider/generation behavior stays unchanged.
- Bumped the ignored collision-selector manifest to schema 3 and added exact
  serialized primitive rigid-body translation/quaternion bits. A fresh five-
  master census validated all 4,832 emitted transform rows. It revealed that
  the translated DLC1 fixture's serialized rigid translation already equals
  native motion translation exactly; owner translation times world scale is a
  matching correlation, not a proven derivation. Corrected F-128 and
  superseded ADR-0038's placement choice with ADR-0039. The standalone
  candidate now copies only the proven serialized rigid translation and
  accepts only zero-XYZ/positive-W quaternions that produced identity rotation;
  general quaternion conversion and owner/reference composition remain
  unsupported.
- Bumped the development oracle to `0.3.51` and made capsule-ready validation
  fixture-specific for pine04, pine05, and one translated DLC1 branch; unknown
  capsule paths and path/result mismatches fail closed. Three fresh isolated
  translated-fixture runs agree exactly on schema-11 semantic digest, owner
  and rigid-motion transforms, capsule fields, AABBs, and nine ray results.
  Serialized capsule fields survive bit-for-bit. The captured owner/world-
  scale arithmetic numerically reproduces motion translation, pending the
  serialized-rigid disambiguation recorded above. Added a deliberately
  bounded standalone placement candidate and expanded exact local-
  ray coverage from 18 to 27 outcomes. No catalog/provider/generation path is
  promoted; rotated/scaled owners, filters, attachment, broadphase, scene
  membership, CPU-independent normals, and CGID collision remain unsupported.
- Bumped the development oracle to `0.3.50` and expanded the exact local
  capsule-ray corpus from three to nine project-owned rays with per-call
  initial fractions. Six fresh isolated runs across the same two stock
  capsules agree exactly on reverse-cap, inside-start, oblique-body, near-axis,
  clipped-fraction, and shortened-end additions. The near-axis ray
  selects body on pine05 and cap A on pine04; the clipped ray misses and
  preserves `0.25f`. The standalone x86 SSE candidate matches all 18 exact
  fractions, normals, types, and sentinels on the controlled host. Added schema-
  10 validation/summarization, expanded exact-bit tests, and ADR-0037. Catalog,
  scene-provider, CLI-generation, and CGID behavior remain unchanged.
- Added the isolated x86 SSE native capsule-ray arithmetic candidate to the
  standalone core. Its clean-room operation order matches all body/miss/cap
  fraction and normal bits from both schema-9 stock fixtures on the controlled
  host, closing the previous 274-ULP discrepancy for those six comparisons.
  The API fails closed on malformed inputs and non-x86-64 hosts, preserves miss
  sentinels, and exposes hardware reciprocal-square-root use. Added exact-bit
  and validation tests plus ADR-0036. The candidate is not wired to the
  collision catalog, scene provider, CLI generation, or CGID output because
  broader ray coverage and CPU-independent normal arithmetic remain Unknown.
- Bumped the development oracle to `0.3.49` and added schema-9 exact local
  `hkpCapsuleShape::CastRayImpl` evidence. A later official CommonLibSSE-NG
  commit supplies the complete 0x30-byte input layout, while a private complete
  loaded-function-range audit established Skyrim's hidden one-byte `hkBool`
  return buffer ABI. Six fresh isolated runs across two stock capsules agree
  exactly on transverse-body hit, offset miss, and axial-cap hit outputs,
  including fractions, normals, hit types, invalid key sentinels, and unchanged
  shape/body state. A separately labelled conventional binary32 analytic
  comparator matches hit classes but differs from native hit fractions by up
  to 274 ULP, so exact offline ray arithmetic, attachment, filtering, and world
  queries remain unpromoted.
- Bumped the development oracle to `0.3.48` and added schema-8 exact capsule
  AABBs under a fixed project-owned orthonormal transform with nonzero
  translation. Six fresh isolated captures across two stock capsule fixtures
  agree exactly. Their intersection uniquely selects
  `(translation + product2) + (product0 + product1)` among all 15 commutative
  binary32 addition trees with separately rounded products. The private
  summarizer now enumerates and reports that bounded candidate family. Fused
  arithmetic, local ray ABI/behavior, attachment, filtering, and world-query
  semantics remain explicit unknowns.
- Bumped the development oracle to `0.3.47` and added schema-7 exact zero-
  tolerance native capsule AABBs under identity and captured rigid-motion
  transforms. Only declared XYZ bounds are retained. Two distinguishing stock
  pine assets each agree across three fresh processes, and both identity and
  motion bounds match the independent sequential-column binary32 comparator
  bit-for-bit. This confirms the bounded mapping for those fixtures without
  claiming the still-undistinguished native accumulation order, attachment,
  filter, ray, overlap, or hit-order behavior.
- Bumped the development oracle to `0.3.46` and added schema-6 exact collision-
  owner local/world transform plus native rigid-motion transform capture. Only
  the nine declared Havok matrix components and three translation components
  are semantic; SIMD padding lanes are excluded. Runtime traversal now skips
  null `NiNode` child slots as non-edges, and the private summarizer accepts
  bounded pre-identity diagnostic records. Three stock pine runs agree exactly:
  serialized owner bits equal runtime Ni local/world bits, while the native
  Havok columns differ from the corresponding Ni columns by at most `2^-22` in
  the observed fixture. Three aspen runs agree that Demand omits its serialized
  collision owner. No conversion algorithm, placement, attachment, or query
  behavior is promoted.
- Bumped the development oracle to `0.3.45` and added the bounded schema-5
  direct-capsule capture. Exact pinned `hkpCapsuleShape` identity gates reads
  of radius and two vector fields; the record also retains Skyrim's two world-
  scale globals as float bits. Three fresh isolated stock captures agree
  exactly and show serialized radius/XYZ copied bit-for-bit to native radius/
  XYZ, with native W equal to radius. Collision flags are restricted to the
  nine bits declared by pinned CommonLibSSE-NG because other loader storage
  bits varied across fresh processes. Added exact capsule field bits to the
  ignored private catalog and classified 2,813 owner-unavailable cells as
  serialized-primitive-ready, led by 1,842 capsules. No attachment, query, or
  native scene-completeness claim is made.
- Added bounded normalized direct-CELL collision slices with stable nonzero
  reference body identities, preserved serialized rigid-body layer metadata,
  exact input/content provenance checks, canonical per-cell geometry, and
  transactional limits. Explicit direct-slice demand does not clear the native
  RNAM-merge blocker or change default demand. The schema-7
  `--cell-scene-census` writes no cache/private manifest and reports 1,336
  candidate-bearing stock exterior slices ready (2,866 bodies / 1,859,729
  transformed triangles), while all ready slices remain native-incomplete.
  Added ADR-0030, focused research/experiment notes, blocker classifications,
  and synthetic provider/provenance/layer/resource coverage.
- Replaced per-reference placement-summary error/digest allocations with a
  finite diagnostic code and optional fixed 32-byte SHA-256. JSON preserves the
  exact error and digest text, unknown diagnostics and malformed digests fail
  transactionally, every reference row remains present, and no cap was raised.
  The stock row is 216 rather than 272 bytes. Two full stock placement runs are
  byte-identical across 712,929 rows and classify 634 ready references with
  143,971 transformed triangles. Added ADR-0029 and compact-storage coverage.
- Added the explicitly project-normalized CMSD chunk-transform convention.
  Valid transform indices now resolve serialized translation/XYZW quaternion
  records, algebraically normalize nonzero quaternions in binary64, apply the
  labeled chunk-local formula, and fail closed on invalid indices, non-finite
  values, zero quaternions, range failure, or linked chunk references.
  Transform records are included in aggregate input budgets. The deterministic
  Skyrim.esm-plus-Update.esm census moves all 205 demanded decode attempts from
  `unsupportedTransform` to normalized-local ready and materializes 41,162
  triangles from 307 charged transform records; native Havok semantics and
  compiler use remain blocked. The full public selection event is now schema 6
  and names the convention; catalog-only remains schema 3. Added ADR-0028 and
  expanded synthetic coverage.
- Integrated the promoted bounded native REFR rotation into the offline C++
  placement diagnostic. The new allocation-free component preserves signed
  zero, applies explicit binary32 barriers, reproduces the captured tiny and
  split-pi normal trig paths, and constructs the exact right-associated
  `Rx(-x) * (Ry(-y) * Rz(-z))` bits. Placement retains those nine bits,
  transposes the matrix only for its existing active column-vector diagnostic,
  reports the exact contract in private JSONL, and fails explicitly outside
  the proven angle domain. Synthetic association/fixture tests match the
  Python promotion oracle exactly; NIF-owner, Havok, scale/translation, and
  scene semantics remain unpromoted.
- Closed the exact Tamriel fixture's asynchronous runtime-selection boundary.
  The probe now waits for the exact CELL fully-loaded event, samples the six
  allowlisted REFRs from their attach events before temporary objects stream
  out, treats repeated notifications idempotently, and ignores unrelated
  runtime occupants. Three owner-only isolated captures are `ready` and agree
  exactly: all six IDs, all five observation-shape gates, seven complete code
  ranges, and 54/54 native comparator bits passed. The bounded normal-domain
  `Rx(-x) * (Ry(-y) * Rz(-z))` convention is now promoted for offline
  integration; the large/table trig domain and later placement composition
  remain explicit blockers.
- Added the clean-room `native-refr-transform-f32-v1` comparator to the
  bounded transform summarizer. It rounds every documented intermediate to
  IEEE binary32, implements the tiny path, split-pi normal reduction, and
  exact `Rx(-x) * (Ry(-y) * Rz(-z))` matrix multiplication without host libm.
  The comparator explicitly rejects non-finite or `abs(v) >= 10000.0f` lanes;
  the historical host-float64 epsilon comparator remains diagnostic-only.
  Promotion now requires supported-domain coverage, all 9 matrix bits exact,
  one canonical candidate class, complete six-reference samples, complete
  code closure, and exact three-run agreement. Synthetic tests confirm the
  clean-room contract and the archived runs remain non-promotable.

## 2026-08-21

- Replaced the Riverwood transform fixture with the exact stock Tamriel
  `Skyrim.esm` CELL `0x0000392C` at exterior coordinates `(5,35)`. The
  controlled fixture now selects exactly six sorted static REFR FormIDs with
  exact input angle-bit contracts, requiring identity, X-only, Y-only, Z-only,
  and noncommuting XYZ coverage before `sample_selection_complete` can be
  true. Schema-2 identity is now
  `tamriel-cell-0000392c-transform-set-v1`; old Riverwood records fail default
  validation and remain available only through the explicit archived schema-1
  partial migration. The offline stock parse is Confirmed, but unchanged
  runtime loading and bit-exact native sin/cos behavior remain Inference; no
  capture, repeat, or promotion was performed.
- Corrected the mistaken third unwind-less leaf interpretation. The bounded
  PE exception metadata confirms RVA `0x153C450` is covered by the exact
  unwind-backed interval `0x153C450..0x153CD10`; it is not added to the leaf
  allowlist. Reachable external direct unconditional relative JMPs now emit
  structured tail-transfer edges and enter the same bounded exact unwind
  closure as direct CALLs, while external conditional branches remain partial.
  The controlled capture remains `partial-code` with six ranges and incomplete
  direct-callee/control-flow evidence because the second range still has two
  E9 tail jumps to that target. No promotion or repeat was justified.
- Added demand-filtered CMSD local-geometry materialization to the collision
  authoring inventory. A bounded physical-reference prepass now marks an asset
  demanded only when a bound reference is an eligible direct CELL candidate;
  valid sole-owner MOPP/CMSD assets otherwise receive explicit
  `notDemanded` status and consume no CMSD input, triangle, or geometry
  retention budget. Structural catalog/owner diagnostics remain unchanged,
  shared assets decode once, and direct candidates fail closed if an internal
  demand/status inconsistency appears. Schema-5 selection output now
  distinguishes raw `authoring_assets_geometry_demanded` ordinals from
  viable-asset `authoring_assets_geometry_decode_attempted` and
  `authoring_assets_geometry_decode_skipped_not_demanded` counts; catalog-only
  remains schema 3. Reference demand is independent of the bound asset's
  aggregate demand. Synthetic tests cover structural direct candidates,
  shared ineligible references, missing bindings, all membership blockers,
  over-cap skipped/demanded chains, and deterministic storage. No limits were
  raised and no native/query/generation behavior was enabled.
- Added the exact, hash-scoped initial leaf-range fallback needed for the two
  unresolved cfg01 direct-call targets: IDs `24374→24375` at RVAs
  `0x3A8DF0..0x3A8E10` and `109629→109630` at `0x153B7A0..0x153B7F8`.
  The next-ID values are bounded read envelopes only, never inferred function
  ends. Runtime acceptance requires exact target/RVA matches, safe module
  bounds, readable/executable bytes, and no Windows unwind overlap before the
  existing Zydis CFG proof runs. The fallback is designed and synthetic-test
  validated; no new capture, modlist access, or promotion occurred.
- Closed independent review gaps in the instruction-aware REFR analyzer:
  UD0/UD1 now fail closed like UD2; transaction instructions are explicit
  unresolved edges while JRCXZ/LOOP follow both paths; branch-order coverage
  now rejects a later target into an already decoded multi-byte instruction.
  The native probe requires the Address Library target and every queued direct
  callee to equal its exact unwind-range begin, and copies pending work items
  before vector growth. Fresh Debug/Release/NDEBUG Zydis builds and strict
  native tests passed; no private bytes, capture, modlist, or promotion was
  used.
- Replaced the native REFR transform byte-prefix control-flow scan with a
  pinned Zydis 4.1.1 x86-64 instruction-boundary CFG. Reachable direct
  branches now require in-range decoded boundaries, near returns are terminal,
  unsafe/indirect/far/system edges fail closed, and direct relative calls feed
  a bounded recursively analyzed unwind-range closure. Added deterministic
  cap/reason APIs and synthetic coverage for the observed `EB 0A`, loops,
  conditional paths, call extraction, data-byte false positives, and unsafe
  transfers. Schema 2 and promotion gates remain unchanged; no capture,
  modlist, runtime, placement, collision, or CGID behavior was promoted.
- Tightened the post-capture runner contract after the valid retry: cleanup now
  has finite wineserver/graceful/TERM/KILL/reap deadlines and never removes a
  still-owned runtime child. Metadata and `SHA256SUMS` writes are secure,
  readback-verified, exact-set checked, and independently required for
  success; any failure returns nonzero and leaves the outcome non-success.
  Preflight refusals can retain a truthful `not-launched` record when the
  capture child is initialized. `proton-logs` is an optional diagnostic tree
  outside the success manifest. Executable fixtures cover missing artifacts,
  metadata/hash write failures, signals, abnormal exit, hanging cleanup, and
  bounded Oracle discovery. A same-UID namespace race between path checks is
  explicitly outside the portable path API guarantee.
- Hardened native REFR isolated-capture finalization: Gamescope output now
  drains through a bounded graceful shutdown window, Oracle logs are discovered
  with bounded no-follow validation under the dedicated Documents root, and
  incomplete outcomes attempt to preserve safe diagnostics with explicit
  metadata and an exact existing-artifact hash list. One fresh corrected-schema retry completed
  with a valid schema-2 record and complete cleanup/artifact metadata. The
  record is `partial-code` (295 samples, three ranges, complete direct-callee
  and sample-selection flags but incomplete control-flow/target-range data),
  so it was intentionally not promoted or sent to the strict three-run
  analyzer. A separate guard-refused invocation launched no game: it had
  already created a disposable owner-only runtime child, which cleanup removed;
  only the empty owner-only capture directory remains.
- Attempted one fresh corrected-schema native `TESObjectREFR::GetTransform`
  capture after the pre-existing-process guard was clear. The isolated
  executable/plugin launch was contained, but no completion record arrived
  within the bounded run; the runner failed closed while handling its missing
  `gamescope.log` artifact. The retained private diagnostic is explicitly
  invalid/non-evidence, no analyzer comparison or native promotion was made,
  and offline placement/collision/CGID behavior remains unchanged pending a
  runner failure-path correction.
- Added the exact serialized direct-primitive collision catalog slice for
  `bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
  `bhkConvexVerticesShape` behind a parallel per-owner result. The catalog
  retains base-first fields, opaque words, bounded independent convex arrays,
  typed blockers, aggregate kind/status counters, and retained-capacity
  accounting while leaving MOPP/CMSD readiness, authoring, and CGID behavior
  unchanged. Schema-3 public diagnostics expose aggregate counts only; wrappers,
  units, transforms, Havok queries, scene membership, and native equivalence
  remain explicit Unknown/unsupported boundaries. Added bounded
  `--catalog-only` output for the documented stock census: 1,896 direct
  primitive owners (1,719 serialized-ready) across 362 boxes, 18 spheres, 214
  capsules, and 1,302 convex-vertices records. See ADR-0026 and the pinned
  Nifly evidence note. Catalog-only parsing now rejects all three private
  output options before plugin requirements, private-path validation, or heavy
  work; CLI regression coverage exercises separated and `=` forms with no
  private output creation.
- Carried the exact primitive catalog through the immutable collision-authoring
  inventory as a separate serialized-catalog status dimension. Assets,
  owners, and references now retain bounded raw chain-status plus separate
  serialized-catalog status/blocker/error/kind metadata and aggregate
  ready/non-ready/kind counters without copying primitive payloads or changing
  CMSD/MOPP behavior. The intentional `unsupportedConstraints` decoder result
  retains its typed chain and counts as typed but not serialized-ready; all
  other primitive failures are chainless, and CMSD-only statuses are rejected
  transactionally. At that checkpoint the public selection event was schema 4
  (superseded by schema 5 for demand-filtered authoring below), while
  catalog-only remains schema 3. Focused fixtures cover all four kinds,
  constrained-chain
  propagation, missing/ambiguous/unavailable cases, deterministic storage,
  malformed catalog accounting, and production private-manifest serialization.
  No conversion, transform, scene, query, or generation readiness is implied.
- Closed the native REFR review boundary: public summarization now projects
  only the approved nested sample schema, canonicalizes the
  `(order,signs,transpose)~(reverse(order),-signs,!transpose)` aliases, and
  requires exact matrix bits plus independent X-only shape evidence.
- Added conservative range-level control-flow completeness for target and
  direct-callee code (`E9`/`EB`, `FF /2`, `FF /3`, `FF /4`, `FF /5`, and
  truncation), wired its pure classifier into the plugin and CTest with
  non-elidable Release checks, and hardened the isolated runner with
  descriptor-backed no-follow private copies/writes, launch-boundary identity
  revalidation, and randomized quarantine cleanup.
- Added the explicit `--legacy-schema-1-partial` summarizer import. It accepts
  only the bounded archived schema-1 shape, projects it in memory to
  `partial-code`, and reproduces the corrected archived digest without
  opening a promotion path. Cleanup now leaves residue on detected namespace
  replacement; adversarial same-UID concurrent mutation remains outside the
  guarantee.
- Tightened existing private Address Library files from `0644` to `0600`;
  capture roots/files were already `0700`/`0600`, and unrelated runtime
  executable bits were preserved. Archived runs 7-9 can only be migrated as
  partial evidence; no live capture was attempted while an unrelated Skyrim
  process was running.

## 2026-08-20

- Bumped `GrassOracle` to `0.3.43` and added the opt-in
  `GRASS_ORACLE_MODE=refr-transform` capture. It resolves CommonLibSSE-NG
  `TESObjectREFR::GetTransform` Address Library ID 19753 only at audited
  Skyrim 1.6.1170 RVA `0x2E8890`, requires an exact loaded unwind interval,
  and records bounded native transform float bits from loaded references
  without retaining raw code publicly.
- Added the private isolated transform runner and strict three-run analyzer.
  The analyzer rejects wrong runtime/hash, bad bounds, missing/duplicate or
  inconsistent runs, incomplete samples, and raw-code fields; it tests Euler
  order/sign/transpose candidates and leaves the diagnostic placement
  convention unchanged until a unique native gate is satisfied. The bounded
  code scan also fails the completeness gate for unresolved direct or indirect
  calls. Samples are restricted to the fixture CELL and selected by lowest
  FormID; dynamic ACHR records are excluded so actor movement cannot change
  repeated samples. Focused
  parser/summarizer tests pass; no native transform evidence is promoted yet.
  Private runs 7-9 are archived schema-1 repeats with normalized semantic
  SHA-256 `515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
  Conservative migration to the corrected schema marks control-flow evidence
  partial (normalized SHA-256
  `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`). The
  corrected comparator reports one admissible equivalence class with two
  aliases, no X-only input, and no exact class. The promotion gate remains
  closed; an unrelated live Skyrim process blocked fresh corrected captures
  and was not touched.

## 2026-08-20

- Bumped `GrassOracle` to `0.3.42` and captured the exact Skyrim `1.6.1170.0`
  Soul Cairn LAND initializer range (Address Library ID 18788,
  `0x2ACF00..0x2AD0E0`) plus only direct callees with complete audited bounds.
  The capture proves default-height writes to all four relative-height planes,
  `[0,0,127]` packed normals, white colors, zero percent planes, explicit
  allocation extents, CELL coordinates, and base-height initialization. Raw
  bytes remain only under ignored `captures/private/`.
- Added a strict, exact-contract primary-LAND initializer for the four pinned
  Dawnguard Soul Cairn LAND/CELL pairs. It accepts source-plugin encoded IDs
  only when winning LAND/CELL/WRLD provenance is canonical Dawnguard and the
  effective WRLD DNAM/WNAM/PNAM state is exactly `+0.0f`/`0x0000003C`/
  resolved `Skyrim.esm:00003C`/`0x0004`, in addition to the exact key,
  coordinate, layer, flag, and absent-plane guards. Winning overrides and
  unsupported variants fail closed. Focused tests cover all four tuples,
  provenance/WRLD-state/near-miss rejection, and no-mutation failures.
- The private Address Library source override is constrained to the project
  runtime/private overlay with canonical-path and SHA-256 gates; the isolated
  runner does not read or modify the user's final modlist path.
- Standard and pinned-LZ4 offline builds/tests pass (28/28 each). The five-base
  master compile moves the four former `missing-height-data` cells to ready
  output: 52,183 ready, zero failed; non-target placement fields are unchanged
  against the pre-fix baseline.

## 2026-08-20

- Added the bounded `NifCollisionOwnerAttachment` diagnostic. The catalog now
  retains validated root-to-owner AV paths with per-owner/catalog path caps;
  the separate index evaluates each local CMSD asset once in catalog order
  under an explicitly project-normalized binary64-composition/binary32-output
  convention. It preserves keys, ordered triangles, exact output AABBs,
  semantic blockers, deterministic geometry digests, and actual retained
  capacities. The opt-in private collision-asset manifest reports path and
  normalized status metadata; public schema-2 aggregate JSON and membership,
  provider, compiler, and CGID behavior remain unchanged. See ADR-0023 and
  the owner-space research note/experiment. Native/world/scene/query
  equivalence remains Unknown.
- Verified the owner-space correction with the focused catalog/inventory/
  attachment tests and both standard and pinned-LZ4 26-test CTest matrices;
  CLI help/version and missing-plugin private-output safety smokes passed.
- Final hardening preserves the OR of semantic blockers across ambiguous owner
  failures, validates inventory/catalog asset identity before attachment joins,
  reports complete path status on ready rows, accounts defensive path-error
  string capacity, and gates owner-space evaluation behind the opt-in private
  asset manifest. The default public execution boundary is unchanged.

- Added the bounded clean-room CMSD-local geometry decoder. It deterministically
  expands parsed `bigTriangles`, quantized chunk vertices, alternating strips,
  and flat remainder triples into normalized local-space triangles with stable
  caller-supplied body identities. Checked counts/indices/finite values,
  non-degenerate validation, aggregate input-element/byte caps before deep
  scans, all-or-nothing preflight, explicit non-sentinel transform/reference
  rejection, and allocation/resource failures are covered by a new focused C++
  target. This is not native Havok/MOPP/world/query readiness and
  is not wired to the CLI or asset providers; see F-101, the local-geometry
  research note, and ADR-0019.
- Added the explicit metadata-only `--diagnose-process-ownership` runner mode
  and bounded `tools/diagnose_process_ownership.py` census. It verifies the
  held/hash-checked overlay image, exact device/inode and offset-zero mapping,
  canonical Proton prefix variables, launcher UID/start-time/pidfd identity,
  and bounded global `/proc` process/thread/session/process-group/cgroup/parent
  relations without reading process memory or code bytes. Its private
  `ProcessOwnership.json` result is transactionally create-new and records
  `no-exact-match` rather than weakening the capture observer to a name match.
  Two pre-fix launches failed before producing a census result due bounded
  parser defects: one rejected an unrelated deleted mapping and one rejected an
  unrelated map with an out-of-range (>uint32) offset. The post-fix run
  completed with 173 samples, no file-backed exact image inode match, zero
  exact image observations, zero candidates, and 4,157 bounded churn skips. No loaded bytes
  or ownership relation was promoted; the smallest next design remains a
  runner-owned kernel ownership primitive. Synthetic census and mode tests pass.
- Hardened the census boundary after review: `/proc` enumeration and reads are
  streamed with limit+1 checks, sample-wide PID/thread/child/map/metadata and
  deadline budgets, explicit capped/inconclusive status, full launcher and
  candidate identity revalidation, and actual intermittent-match sample
  indices. Added synthetic cap/race/stability coverage and a signal-after-
  metadata cleanup lifecycle regression (`tools/diagnose_process_ownership.py:1-1057`,
  `tests/test_diagnose_process_ownership.py:1-502`,
  `tests/test_oracle_ownership_cleanup.sh:1-55`). Observer-ready metadata is
  retained only after final runner success; abnormal exits remove it. This
  hardening was not used to rewrite the historical ownership-census-03 evidence.
- Added the deterministic normalized-triangle collision geometry/BVH milestone:
  finite binary32 inputs, explicit AABBs and stable identities, deterministic
  split/tie/leaf ordering, binary64 internal arithmetic, bounded fail-closed
  build/query state, unknown-by-default endpoint/backface policies with an
  explicit normalized factory, invalid-policy rejection, and hit-heavy BVH vs
  brute-force differential tests. This is a reusable geometry primitive only;
  it makes no native NIF/Havok/MOPP, scene-membership, filter, phantom,
  endpoint/backface/coplanar, or NGIO-equivalence claim. See
  `docs/research/offline-collision-bvh.md` and pinned NGIO commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6` / CommonLib commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Added the synthetic, runtime-independent NGIO collision/cliff scene-query
  adapter. Confirmed source control flow is encoded against explicit provider
  facts: owner CELL phantom queries versus active CELL ray/support queries,
  ordinary filtering, strict min-fraction/max-Z reduction, cliff relocation,
  false-cliff recheck, visual-shape rules, and persistent fit-to-slope state.
  Settings collections are owned, provider/body work is bounded and sorted, and
  unknown endpoint/backface/native scene semantics remain fail-closed. The
  adapter is not wired as a production default and makes no native
  NIF/Havok/MOPP or engine-equivalence claim. See
  `docs/research/ngio-offline-scene-query.md` and ADR-0018, pinned to NGIO
  `cae68b63291b221dc79d36dc2751da35735c3ed6` and CommonLib
  `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Added the deterministic `NormalizedCollisionSceneProvider` ray adapter. It
  deep-owns canonical scene identities, normalized triangles, and sorted body
  metadata; distinguishes unbuilt/unknown scenes from explicit empty scenes;
  builds bounded CollisionBvh instances all-or-nothing; preallocates one
  bounded query workspace; and maps stable hit/body records into the accepted
  NGIO scene-query seam. Phantom, texture, visual-shape, native scene
  membership, endpoint/backface equivalence, and NIF/Havok/MOPP conversion
  remain explicit unsupported boundaries. See the dedicated provider note and
  ADR-0020, with source pins to NGIO
  `cae68b63291b221dc79d36dc2751da35735c3ed6` and CommonLib
  `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Added a runner-controlled, opt-in external loaded-memory observer for the
  exact scaled `GetContainer` target at RVA `0x0B21760`. The runner passes the
  launcher's expected UID/start-time immediately after spawn; the observer
  retains a root pidfd where available and revalidates that identity across
  every bounded process/thread traversal. It also validates both canonical
  Proton-prefix variables when supplied, candidate PID identity, executable
  SHA-256/device/inode identity, one wholly contained readable/executable
  mapping, and a fixed read-only `/proc/<pid>/mem` window. Private artifacts are
  published only through held no-follow directory FDs using create-new mode-0600
  files, post-write checks, fsync, and exact rollback; they are never emitted by
  the plugin. Decoder control flow now uses a positive ordinary-instruction
  allowlist with strict branches/near returns, and observer termination is
  bounded TERM-then-KILL. The three earlier `final7-0-*` attempts predate these
  hardening changes and remain invalid/non-evidence. One post-hardening retry
  still failed closed with an explicit zero-candidate diagnostic and no window
  artifacts. No loaded bytes, complete leaf semantics, constructor/destructor
  path, child, ownership, MOPP, or compressed-mesh claim is made. A runner-owned
  PID handoff/supervision change that preserves these gates remains the smallest
  safe next step; matching a process by name alone is prohibited.
- Bumped the development probe to `GrassOracle 0.3.41` and added a schema-4,
  collision-only loaded-code evidence boundary. For the exact scaled root and
  returned container vtable, the probe records only ASLR-normalized bounded
  ranges when Windows x64 runtime-function metadata (`RtlLookupFunctionEntry`)
  supplies an exact executable span; it never guesses a function end, calls an
  unknown container virtual, or reads a child/layout field. The probe never
  writes loaded code: `raw_dump_written` is permanently `false`, and the
  runner has no dump-directory or dump-hash plumbing. In six
  fresh isolated runs (three per selected private input), the GetContainer
  target had no runtime-function range and the returned container was not
  retained as an in-module identity, so no code range was promoted. Exact-three
  summaries remain unsupported/non-ready and document this blocker; no loaded
  bytes, constructor/destructor path, child offset, ownership, MOPP, or
  compressed-mesh claim is made. Synthetic C++/Python tests cover bounded range
  and schema-prefix validation. Added a synthetic-testable bounded PE32+
  exception-directory checker; it reproduces `pdata_entries=120080` and zero
  coverage for accessor RVA `0x0B21760` without retaining executable bytes.
- Added a bounded static PE evidence packet for the exact native
  `hkScaledMoppBvTreeShape` vtable. The audited `SkyrimSE.exe` hash remains
  `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`;
  on-disk RVA `0x19f2438` maps to the 15 target RVAs already reproduced by
  runtime captures, and its strict MSVC x64 complete-object-locator/RTTI
  hierarchy names the scaled type and six bases. The executable's target
  windows are packed and do not provide trustworthy function bodies on disk, so
  no constructor, object size, child offset, scale field, or ownership relation
  is promoted. The smallest
  decisive next evidence is a bounded loaded-code capture of the relevant
  constructor/destructor/accessor path in a controlled process.
- Bumped the development probe to `GrassOracle 0.3.40` and extended the
  direct-Demand collision boundary to invoke the pinned inherited
  `hkpShape::GetContainer` slot only after exact scaled-MOPP identity. The
  returned container pointer is retained as bounded partial evidence, with
  checked module-relative vtable normalization and no scaled-object cast or
  child-layout read. Six fresh isolated runs (three per selected private
  input) reproduced the same `hkScaledMoppBvTreeShape` root and the same
  unmatched container vtable RVA `0xEE6360`; both groups remain
  `unsupported-type`. The concrete container type/child ownership and
  post-processing boundary remain Unknown. Collision capture schema is now 3,
  and synthetic C++/Python tests cover the new boundary and partial-record
  validation.
- Bumped the development probe to `GrassOracle 0.3.39` and added bounded
  identity-only capture for the previously unidentified native `kMOPP` root.
  Across two selected inputs and three fresh processes each, the exact vtable
  matched headerless Skyrim-specific `hkScaledMoppBvTreeShape` (AE Address
  Library ID `240701`), with module-relative target summaries and bounded MSVC
  RTTI type/base metadata. No headerless layout cast was added; all captures
  remain `unsupported-type` and non-ready. Collision schema 2 rejects old
  schema-1 groups rather than comparing incomplete identity fields. A fourth
  group-0 repetition with a differing diagnostic `collision_flags` was retained
  as an invalid private diagnostic and excluded from mapping claims.
- Added a parser-neutral exact vtable-RVA matcher with project-authored
  exact/miss/invalid-candidate tests; runtime identity selection now uses that
  bounded helper after module-range normalization.
- Hardened identity capture to require strict MSVC x64 RTTI locator/class-
  hierarchy signatures, absolute in-module locator pointers, self-RVA
  agreement, non-ambiguous candidate matches, and explicit bounded-prefix
  termination. The Python summarizer independently recomputes the canonical
  target-prefix digest and rejects forged or non-lowercase values.
- Hardened the direct-Demand evidence boundary: the isolated runner now
  requires a new canonical `captures/private` child, verifies fresh-prefix,
  overlay, and Documents containment, hashes source/overlay plugin and Address
  Library copies before and after capture, and rejects a `ready` status. The
  summarizer requires exactly three logs, independently compares bounded
  normalized fields, and has project-authored Python coverage for malformed,
  truncated, forged-digest, status, and agreement cases. Ready capture
  validation now requires native rigid-body vtable evidence and full typed
  object-span readability; `body_user_data_null` remains diagnostic rather than
  an attachment gate.
- Added an opt-in `GrassOracle 0.3.38` collision-loader probe and isolated
  runner. The probe accepts exactly one validated private relative mesh path,
  calls the pinned production `RE::BSModelDB::Demand` relocation
  `RELOCATION_ID(74040,75782)` after `kDataLoaded`, retains the returned root,
  and records bounded type/link/count/digest evidence without attaching the
  graph or executing Havok/MOPP queries. Six final sequential fresh-process
  runs (three per selected private serialized-ready asset) reached an
  unattached root, one collision owner, and an `hkpRigidBody`, but both
  reported runtime shape type `kMOPP` without a matching pinned concrete/base
  vtable and therefore failed closed as `unsupported-type`. Repetitions agree
  per input; no native field mapping is promoted. The default grass probe path
  is unchanged and no proprietary bytes or paths were added.
- Added the explicit `offline_nif_collision_asset_select` diagnostic and
  parser-neutral `BuildNifCollisionAssetRequests` boundary. It joins the
  first-reference-ordered winning generic-model inventory to live winning
  records with duplicate/provenance checks and bounded request storage, then
  feeds the existing ordered NIF collision catalog. Public output is aggregate
  NDJSON; detailed paths, provenance, hashes, and serialized field summaries
  are emitted only to an explicitly requested ignored private manifest. The
  selector now fails closed on missing decoded model data or provenance and
  requires positive reference counts with strictly increasing first-reference
  ordinals. Project-authored selector tests cover ordering, status filtering,
  empty and aggregate limits, duplicate bases, missing winners, malformed
  snapshots, reference invariants, and provenance/type disagreement. A
  read-only pinned-LZ4 stock pass found 12,185 model requests,
  8,141 distinct assets, 8,135 decoded assets, six missing assets, 7,917
  collision owners, and 5,722 serialized-ready owner chains. At this
  selector-only stage no native loader seam was established or runtime
  launched; the later direct-Demand capture is recorded in the first entry.
  Conversion, triangles, Havok, scene membership, attachment, MOPP execution,
  and query behavior remain unknown.
- Completed a controlled pinned-LZ4 stock two-master end-to-end validation of
  `--resume-identical` using only explicit `Skyrim.esm`, `Update.esm`,
  `Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa` inputs. Create-new produced
  15,648 files and 438,678,257 bytes; all-existing resume reused every file
  with zero writes; a byte-mismatch run failed before publication; and a
  one-missing-leaf run published exactly one file and restored the baseline
  manifest. Complete four-worker inspection byte-round-tripped all 15,648
  files. This validates the offline CLI policy only, not native resume or
  collision behavior.
- Added the explicit `--resume-identical` generation policy. Resume preflight
  compares every existing planned CGID against the canonical bytes with bounded
  exact-file comparison, rejects mismatches and unsafe/stale/case-conflicting
  inventory before any write, and revalidates reused leaves after deterministic
  repeat assembly. Missing leaves use the existing create-new atomic primitive;
  reused files have separate progress/counter fields. This is a deliberate
  offline safety policy, not a claim about native Skyrim resume behavior or
  hostile-race-proof filesystem handles.
- Extracted a testable, parser-only control boundary for `offline_compile_plan`.
  Successful `--help`/`-h` and `--version` are human-readable no-I/O control
  paths using the configured `OfflineGrassCore` version; execution parsing still
  emits one schema-1 error object on failure. The boundary preserves option
  ordering, generation/source constraints, strict numeric validation, and exact
  provenance for both the corrected and historical max-grass CLI spellings.
  Project-authored direct contract tests cover the complete option surface and
  plugin boundary. This changes no generation, collision, scene, or GUI claim.
- Completed the bounded immutable NIF collision-asset catalog. It canonicalizes
  and deduplicates caller-supplied winning base/model requests in first-request
  order, honors explicit asset-source precedence with one read per distinct
  path, retains provenance/digest/directory/graph/root/reachable metadata, and
  enumerates every reachable AV collision owner with its localized serialized
  chain outcome. Empty provider lists, canonical path limits, duplicate and
  unsafe requests, incomplete unrelated graph branches, malformed/missing/read
  failures, semantic blockers, deterministic counters, and aggregate output
  limits are covered by project-authored synthetic tests. This remains a
  serialized catalog prerequisite only: no triangles, Havok conversion, scene
  attachment, MOPP execution, query, CLI, or GUI readiness is claimed.
- Hardened the shared ordered asset resolver so an unknown provider status is a
  terminal read error instead of an implicit miss to a lower-priority source.

## 2026-08-17

- Hardened the relational NIF graph with an eight-MiB aggregate decoded-
  metadata budget covering fixed graph state, every counted reference array,
  traversal scratch space, and incomplete-reference rows. Allocation failure
  is now an explicit result, and a synthetic multi-array fixture proves that
  individually valid counts cannot amplify memory across the graph.
- Added exact bounded raw decoding for all seven stock-reached opaque SSE node
  suffix families. Strict truncation/trailing/finite-float/reference tests pass;
  auxiliary multibound and switch-selector fields remain outside topology. A
  bounded stock pass made all 8,135 found NIF graphs relationally ready while
  retaining explicit runtime node, collision, and scene-semantic boundaries.
- Added an exact owned serialized decoder for the dominant root-attached SSE
  collision-object/rigid-body/MOPP/compressed-mesh chain. It internally binds
  the owner to the same relational directory, retains pointer-versus-child
  roles and all raw CMSD/MOPP data, enforces strict bounds/types/extents and
  aggregate storage policy, and exposes mandatory semantic blockers rather
  than triangles or query claims. Synthetic tests and a read-only 8,135-file
  stock pass completed; 5,108 root chains were serialized-ready.
- Confirmed the exact canonical-SSE serialized layouts, version gates, and
  reference roles for the dominant compressed-MOPP collision chain. Documented
  the serialized-versus-runtime width/layout mismatches, kept loader conversion
  and Havok interpretation explicitly unknown, and designed a bounded isolated
  loader-conversion capture. No parser, asset read, or runtime launch occurred.
- Audited all 68 coordinate-ambiguous physical CELL buckets. They form 34
  valid `(WRLD,0,0)` pairs, each with one persistent/group-8 CELL and one
  ordinary/group-9 CELL; all scanner contexts and ownership validate. Fourteen
  LANDs name ordinary CELLs exactly, but coordinate-only selection and
  persistent runtime attachment remain blocked pending a focused capture.
- Added a bounded immutable NIF relational scene graph over the validated block
  directory. It decodes the common prefix for all 43 registered NiAVObject
  descendants, child/effect arrays for all 19 registered node types, and five
  exact node suffixes including `NiBone`. Parent/reachability edges derive only
  from child arrays; strict root, parent, cycle, transform, reference, and
  incomplete-layout statuses fail closed. The initial 8,135-file stock pass found
  7,504 relationally complete files and 631 explicitly incomplete files behind
  1,189 reachable opaque node suffixes; no collision payload is interpreted.
- Integrated the enable-state graph, physical-reference index, and raw RNAM
  occurrence index into the read-only load-order diagnostic. It now fails on
  construction/decode errors and prints exact authoring counters, storage, and
  blocker/status totals without wiring CompilePlan or claiming scene readiness.
  The two-master stock run completed successfully with all unresolved
  attachment, enable-state, coordinate, and RNAM boundaries still explicit.
- Added an immutable compact RNAM occurrence index over resolver-bound raw WRLD
  definitions and winning-record identities. Fixed-width rows preserve every
  definition, block, occurrence, signed coordinate, source ordinal, and source
  duplicate flag in input order while reporting explicit target failures and
  coordinate-mismatch filter candidates without merging or attaching them.
- Added an immutable physical-reference authoring index with exact bound-
  snapshot and complete-inventory guards, strict dense CELL/WRLD/coordinate
  identity, deterministic 44-byte direct-reference rows, exact storage/counter
  reporting, and explicit local/global uncertainty blockers. Exterior RNAM,
  group-8/group-10 attachment, and XESP runtime state remain unconditionally
  fail-closed; the index makes no collision-scene membership claim.
- Added deterministic read-only CELL-bucket iteration and effective per-CELL
  blocker counters to the physical index, allowing diagnostics and future GUI
  progress to inspect exact blocked-cell coverage without weakening lookup
  identity or scene-readiness policy.
- Added a clean-room parser-neutral directory for canonical SSE NIF
  `20.2.0.7`/user `12`/stream `100`. It validates bounded header, type/index,
  size, string, group, block-extent, and exact multi-root footer framing and
  returns immutable metadata plus exact non-owning block spans without decoding
  node or collision payloads. Project-authored malformed/truncation fixtures
  pass in the complete exact four-job build. A later read-only check decoded all
  8,135 found F-077 stock NIFs with zero directory error or inventory mismatch.
- Hardened CELL decoding to reject duplicate singleton DATA, XCLC, and XCLW
  subrecords instead of silently selecting the final value. Focused synthetic
  tests cover all three duplicates; the exact four-job build passes all tests.
- Completed a read-only collision-block inventory over all 8,141 distinct model
  paths selected by the 12,185 decoded stock generic bases. Explicit Meshes1/
  Meshes0 resolution found 8,135 paths, retained six misses, structurally
  validated every found NIF, counted 22 `bhk*` block types and 86 co-occurrence
  signatures, and identified the dominant compressed-mesh chains. Added only
  evidence documentation; no collision parser, asset extraction, or runtime
  launch occurred.
- Added an immutable XESP authoring-graph inventory over decoded active placed
  references and the compact winning-record index. It preserves raw initial-
  disable and XESP declarations, classifies every parent target, and resolves
  arbitrarily deep chains/cycles iteratively without exposing runtime-enabled
  or collision-inclusion state.
- Confirmed that runtime large-reference membership accumulates WRLD RNAM across
  definitions before duplicate/containing-cell filtering, with SolitudeWorld as
  a bounded stock check; exact merge order and attachment remain experimental.
  Audited XESP as a distinct runtime enable graph and documented why NGIO's
  already-attached Havok query cannot be replaced by a plugin-only XOR filter.
- Added an immutable compact winning-record index for physical-scene lookups.
  It interns plugin names once, stores each sorted winner in a validated 20-byte
  row, distinguishes missing/live/deleted records, retains type and source
  provenance, rejects duplicate keys or invalid snapshots, and exposes storage
  metrics. A 100,000-entry synthetic benchmark and dedicated tests were added;
  diagnostic reference/base lookup now shares the index, while scene and
  CompilePlan integration remain unchanged.
- Bound shared winner indexes to the exact normalized resolver context and
  verified every winner FormKey against its source record. Same-sized indexes
  and resolvers from different load orders now fail as a snapshot mismatch.
- Added an opaque 32-bit `WinningRecordId` for allocation-free identities in
  later physical-scene rows. Successful lookups return the deterministic dense
  ID, missing lookups return none, and unrepresentable entry counts fail.
- Added a winner-deduplicated base-object definition inventory with first-use
  and winning-record provenance, required signed `OBND`, a strict optional
  `MODL` decoder for the exact 23 generic-model REFR base types, explicit
  ARMO/no-model/NPC categories, and fail-closed malformed, unsupported,
  missing, and deleted statuses. Dedicated synthetic tests cover all type
  gates and override/dedup behavior; no scene or generator wiring was added.
- Reused the existing winner/resolver snapshot in the diagnostic reference and
  base-object inventories and reserved only actual placed winners. The stock
  two-master scan retained identical reference results while reducing peak RSS
  from about 819 MiB to 725,080 KiB, and now reports 15,970 unique bases with
  explicit model/schema outcomes.
- Split payload FormID handling from the pinned injected-record fallback:
  payload links now reject indices outside their full/small source context,
  while record headers retain current-plugin fallback. Scene queries are bound
  to explicit WRLD+CELL+coordinates and pass grass FormKeys non-owningly in the
  candidate hot path.
- Added a strict raw per-definition WRLD `RNAM` decoder with plugin/record and
  subrecord provenance, signed grid coordinates, exact count/size validation,
  and lossless duplicate occurrence flags. A read-only Skyrim.esm-plus-
  Update.esm audit decoded all 50 source WRLD definitions and retained their
  11,333 blocks and 193,930 entries without assigning runtime merge,
  filtering, or attachment semantics.
- Advanced `OfflineGrassCore` to `0.2.1` for the fail-closed scene-query and
  placed-reference inventory prerequisites; the collision CLI itself remains
  intentionally unavailable until a complete immutable scene provider exists.
- Added lossless REFR/ACHR decoding, CELL child-group provenance, and a resolved
  winning placed-reference inventory with explicit tombstone, malformed,
  unresolved, missing/deleted-base, and invalid-base statuses. The stock
  two-master audit resolved 712,929 active entries, retained 93 deletions, and
  surfaced one official REFR-to-SPEL schema exception.
- Hardened placed-reference indexing order so WRLD/CELL ownership is resolved
  and type-validated before NAME base classification. Missing, deleted, or
  invalid bases now retain trustworthy normalized physical-owner provenance,
  and every inventory entry carries its compact winning-record identity.
- Landed the fail-closed post-slope/pre-tail scene-query core seam. GRAS `OBND`
  now decodes signed minima/maxima into each candidate; the core distinguishes
  unchanged, rejected, relocated, unsupported, and failed queries with exact
  counters, validates changed-Z/finite-unit-normal relocations, and makes every
  successful relocation intrinsically fit to slope. The CLI remains explicitly
  `primary-terrain-only`. Documentation also corrects output policy: stale and
  case-conflicting CGIDs are rejected in both create and replacement modes.
- Mapped the pinned NGIO collision/cliff state machine at Skyrim RVA
  `0x203E74`, including owner-versus-active CELL scene selection, collision
  layers and form/shape filters, false-cliff recheck, support-ray rules,
  persistent `GrassParam::fitsToSlope` mutation, and the exact global-RNG
  consequence of rejecting before the three-draw accepted tail. Added a focused
  research note, bounded runtime experiment, and ADR-0015 requiring a
  fail-closed post-slope/pre-tail scene-query seam.
- Advanced `OfflineGrassCore` to `0.2.0` and exposed complete primary-LAND
  generation through `offline_compile_plan --generate-grass`: explicit ordered
  loose/BSA assets, encountered-model geometry resolution, whole-run semantic/
  filename/size preflight, deterministic reassembly cross-checks, exact
  progress/ETA/size events, and validated atomic no-clobber publication.
- Hardened generation review findings before handoff: omitted LANDs now block
  output; both write modes reject unsafe, stale, and case-conflicting leaves
  before any write;
  collisions use a Windows-compatible ASCII-folded namespace; repeat assembly
  compares canonical encoded-file digests; direct failures and blocked cells
  are separate; incomplete estimates become null; plugin and resolved-NIF
  snapshots emit SHA-256 provenance; and zero-type files require explicit
  `--allow-unverified-empty-cgid` opt-in.
- Completed the final audited Skyrim-free 0.2.0 stock run. Skyrim.esm plus
  Update.esm produced 15,648 strict CGIDs totaling 438,678,257 bytes in 19.70
  seconds;
  all files independently decoded and round-tripped. The controlled Tamriel
  file matches every oracle byte except 36 bytes in nine native-uninitialized
  Rock triangle-total words, which the offline writer sets to canonical zero.
- Verified whole-run no-clobber preflight: rerunning into the populated output
  refused all 15,648 destinations, attempted zero writes, returned nonzero, and
  preserved the controlled file hash.
- Added a bounded parser/factory for repeatable explicit `loose=<Data>` and
  `bsa=<SSE v105 archive>` asset sources in caller-defined highest-to-lowest
  order, with stable provenance names, whole-list path preflight, no automatic
  profile discovery, and temporary synthetic loose/BSA tests.
- Added an explicit safe `Grass` output-run boundary: absolute exact-name path
  validation, symlink/non-directory rejection, final-directory-only creation,
  default no-clobber or explicit per-file replacement, and cumulative
  attempted/published/failed/byte counters. Focused temporary-directory tests
  prove unrelated existing cache content is never recursively deleted.
- Added a clean-room, metadata-only SSE NIF parser for block-zero `NiNode` or
  serialization-identical stock `BSFadeNode` roots and their exact
  `childRefs[0]` inline `BSTriShape` geometry. It returns explicit root/type/
  block/count metadata, rejects malformed or unsupported layouts, and links no
  NIF library.
- Added an ordered grass-geometry catalog that resolves winning GRAS model
  paths through caller-supplied asset sources, retains source provenance, and
  feeds exact triangle/vertex counts into logical CGID assembly metadata.
- Privately validated the complete BSA/LZ4/NIF seam over Skyrim.esm plus
  Update.esm: all 25 distinct winning model paths resolved from `Meshes1`, all
  25 parsed as `BSFadeNode` root plus first-child `BSTriShape`, and RockGrass
  returned the independently known 54-triangle/47-vertex pair. No assets were
  extracted or retained.
- Made explicit grass-settings inputs reproducible from one bounded file-handle
  read: shrink/growth detection, exact parsed byte counts, dependency-free
  SHA-256, ordered load metadata, and `settings-input` NDJSON byte/digest
  fields. Standard vectors, immutable-snapshot, size-limit, and deterministic
  trailing-byte tests pass.
- Audited the four Soul Cairn missing-VHGT placement failures to their exact
  winning CELL/LAND/WRLD records. Captured IDs `13344`, `18754`, and `18763`
  rule out arbitrary neighbor and descriptor-failure fallback for in-bounds
  queries; exact loaded height/base/auto-normal initialization remains bounded
  behind ID `18788`, with a minimal capture experiment documented. The
  compiler continues to report `missing-height-data` explicitly.
- Added a strict read-only Skyrim SE BSA-v105 asset source for named mesh
  entries: bounded header/folder/file/name tables, default/XOR-flipped
  compression, embedded names, exact uncompressed reads, optional pinned
  LZ4-frame decode, archive provenance, and malformed/collision tests using
  only project-authored synthetic archives.
- Privately validated the BSA index against the project-owned stock archives:
  RockGrass is absent from `Meshes0`, resolves by name in `Meshes1`, and the
  no-LZ4 build stops with an explicit compressed-entry error without extracting
  or returning partial bytes.
- Exercised the LZ4-enabled BSA branch privately with signature-verified Fedora
  1.10.0 headers and the matching runtime. RockGrass decoded entirely in memory
  to 2,501 bytes and exactly matched its previously recorded SHA-256; all
  temporary packages, headers, harness files, and decoded bytes were removed.
- Advanced `OfflineGrassCore` to `0.1.9` with a lossless base-LAND cell
  compiler. It preserves exact anchor/parameter/candidate/RNG order, caches
  reconstructed VHGT once per active cell, applies surface/water/slope gates,
  and emits every ordered parameter batch without applying stock Skyrim's
  lossy staging overflow behavior.
- Added opt-in `offline_compile_plan --compile-base-land` placement events and
  exact logical payload counts. Skyrim plus Update compiled 88,939,406
  candidates into 13,600,394 instances in about five seconds with all 15,648
  cells ready. Loaded IDs `18703`/`18758` prove the 101 malformed official LTEX
  references are last-write null slots skipped before parameter capacity, so
  they remain diagnostics without becoming false failures. The controlled Tamriel
  cell produced 7,781 instances; all seven
  type IDs, order, quadrant totals, and packed-word digests match the captured
  CGID exactly.
- Hardened the NDJSON CLI boundary: option/settings preflight failures now emit
  terminal `error` events, missing LAND context/coordinates emit explicit
  `landscape-failure` events and force a nonzero compile result, plan-only mode
  does not apply placement-only setting ranges, compile-stage ETA stays `null`
  until representative work exists, and completion aggregates unresolved
  texture cells/layers and omitted landscapes.
- Closed the unresolved LAND-texture placement policy from loaded code: a
  missing nonzero LTEX writes null, never the literal-zero ATXT default; base
  and alpha null slots are skipped before GNAM traversal or parameter counts,
  while LAND loading continues with its bad-record diagnostic.
- Added explicit-only grass settings parsing and CLI overrides for the exact
  `[Grass]` keys, including Skyrim's `iMaxGrassTypesPerTexure` typo. Inputs use
  deterministic caller order with per-setting provenance and never discover or
  modify Steam, Proton, Fluorine, or mod-manager profiles.
- Added a canonical little-endian FNV-1a diagnostic over packed instance words
  to both logical placement summaries and the strict CGID inspector, enabling
  direct payload-order comparison without exposing private fixture bytes.
- Added a pure logical-to-CGID assembler that requires resolved per-GRAS mesh
  counts, applies NGIO's 128 KiB duplicate-type threshold, rejects rather than
  dropping any batch that cannot fit the native 256 KiB staging buffer, uses
  exact mesh capacity/quadrant grouping/bounds, and requires an explicit
  canonical-zero triangle-total policy.
- Added the parser-neutral asset boundary: secure ASCII-folded GRAS MODL
  normalization below `meshes/`, ordered first-wins sources with explicit
  provenance, in-memory fixtures, and a case-insensitive Data-style loose-file
  index that rejects folded collisions and ignores symlinks. NIF decoding
  remains explicitly outside this slice; the separate BSA-v105 source now
  supplies archived bytes through the same boundary.
- Added the exact effective LAND grass-texture layout and ordered per-anchor
  parameter selection: last BTXT/ATXT slot assignment, fixed quadrant/base/alpha
  traversal, ordered duplicate GNAM links with source provenance, the alpha-byte
  activation gate, inclusive per-texture cap, and hard 16-parameter cap.
  Compile-plan events now expose overwrite, inactive, selected, and capped
  counts while labeling their sort as deterministic offline scheduling.
- Corrected the grass loader from Address Library ID `15382` to `15383` and
  completed exact CGID aggregation: first-shape type order, 16-parameter patch
  cap, quadrant flushes, mesh-derived group capacity, sequential splits,
  universal 30-unit bounds, empty-group behavior, and NGIO duplicate-shape
  handling. Added pure capacity/batching helpers and focused RockGrass tests.
- Ran temporary read-only `GrassOracle 0.3.43`/`0.3.44` captures for exact
  batching, LTEX/LAND load, neighboring-surface, and capacity leaf bodies; both
  retained the canonical placement digest. Restored `0.3.37`, rebuilt it with
  exactly four jobs, reran it without NGIO, and reconfirmed the digest.
- Added exact primary owning-LAND flags-5 surface composition: triangle height,
  selected VNML for both normal outputs, selected VCLR or confirmed opaque
  white, inclusive maximum borders, and an owning-first exact neighboring-LAND
  flags-5 normal resolver with explicit missing-data statuses (ADR-0009).
- Identified RVA `0x1FD88C0` exactly as ordinary INI setting
  `[Grass] fTexturePctThreshold`, compiled default `0.0`; exposed only those
  proven constants and added a bounded experiment for main/custom INI
  precedence.
- Advanced `OfflineGrassCore` to `0.1.8`: exact full-instance composition,
  full/light runtime FormID encoding, GRAS-to-CGID type metadata, effective
  CELL/WRLD water resolution, safe cache filenames, and validated atomic CGID
  delivery are now standalone CLI prerequisites.
- Versioned every compile-plan NDJSON event with `schema_version:1` and exposed
  the core version on the start event for a stable future GUI/automation seam.
- Documented every current schema-1 event, its stable purpose, null/estimate
  semantics, forward-compatible consumer rule, and thin-GUI boundary.
- Joined the safe filename builder into cell inventory events and report both
  per-cell readiness/error text and an aggregate invalid-filename count.
- Added validated CGID filesystem delivery: same-directory exclusive staging,
  flush/close and strict reread/codec verification, atomic publication, default
  no-clobber behavior, explicit replacement, and failure cleanup tests.
- Added a pure, result-returning safe CGID filename builder reproducing the
  observed `{EDID}x{X:04}y{Y:04}.cgid` signed minimum-width format, including
  full int32 extremes and strict rejection of unsafe EDIDs.
- Added a bounded, hash-verified native validation protocol and explicit
  decision rule for choosing canonical zero versus intended CGID group triangle
  totals without treating allocator bytes as a reproducibility target.
- Confirmed the CGID group triangle-total construction chain: Skyrim's grass
  conversion constructor omits initialization of the source field, making the
  captured nonzero RockGrass factor allocator state rather than asset data.
  Canonical-zero versus intended triangle-count output remains pending a
  bounded native load/render comparison.
- Implemented exact effective exterior-cell water resolution: CELL DATA
  interior/has-water flags, CommonLib's PNAM `kUseLandData` parent loop,
  `2147483600.0f` XCLW fallback threshold, negative-FLT_MAX no-water result,
  explicit missing/cycle statuses, and resolved provenance in CLI events.
- Advanced `OfflineGrassCore` to `0.1.7` with exact post-accept lighting,
  default/fit-to-slope orientation, height variation, and invariant three-draw
  RNG composition; the first captured instance's words 3-13 match exactly.
- Added a schema-pinned WRLD decoder for EDID, raw WNAM/PNAM parent data, NAM2
  water, NAM3/NAM4 LOD water, and DNAM land/water defaults. All 37 stock
  `Skyrim.esm` worldspaces decode; inheritance remains explicitly unresolved.
- Hardened candidate-grid construction so malformed positive GRAS position
  ranges that produce nonfinite or out-of-`uint32_t` dimensions return an
  unsupported empty grid instead of invoking an out-of-range float conversion.
- Advanced `OfflineGrassCore` to `0.1.6` with a strict, lossless CGID reader,
  writer, inspector CLI, malformed-input tests, and byte-exact stock-fixture
  round trip.
- Added checked exact CGID byte measurement from semantic type, path, patch,
  stride, and instance counts; the inspector verifies it against real file size.
- Recovered the packed CGID grammar from native reader/writer bodies and a real
  isolated stock cache; validated 7 types, 29 patches, and 7,781 instances in
  the 250,410-byte fixture plus 128 exact external files.
- Corrected the CLI planning model to retain complete winning GRAS records and
  repeated LTEX GNAM links in source order per LAND layer instead of collapsing
  them into sets; cell events now expose total ordered grass-link count.
- Integrated winning WRLD EDIDs and raw CELL/WRLD water heights into compile
  jobs while leaving `effective_water_level` explicitly null until parent and
  sentinel inheritance are confirmed.
- Removed the temporary NGIO fixture from the isolated overlay, rebuilt normal
  `GrassOracle 0.3.37`, and revalidated canonical placement digest
  `bb12c239...8665` in private run `20260817T072845Z`.
- Extended CELL decoding with the optional four-byte `XCLW` water-level float,
  retained coordinate-only and water-only records, and rejected malformed
  `XCLW` lengths in focused offline tests.
- Advanced `OfflineGrassCore` to `0.1.5`; exact 3x3 LAND texture sampling,
  candidate density/RNG/XY generation, the 512-entry slope table, inclusive
  slope filtering, and all eight public water-state branches are standalone.
- Corrected the candidate acceptance scale to the runtime's exact `32768.0f`.
- Located the runtime slope-table initializer and reproduced its float angle
  accumulation, range reduction, and polynomial bit-for-bit without embedding
  the captured table or any game data.
- Removed temporary `GrassOracle 0.3.39`-`0.3.41` diagnostics and restored
  `0.3.37`; isolated run `20260817T070154Z` retained canonical digest
  `bb12c239...8665`.
- Advanced `OfflineGrassCore` to `0.1.4`; a missing-VCLR LAND overload now
  returns the engine-confirmed opaque-white fallback and retains extent checks.
- Added LAND VNML/VCLR presence and locally grass-linked texture inventories to
  `offline_plugin_scan`.
- Added `offline_compile_plan`, a CLI-first NDJSON load-order planner reporting
  real scan/planning progress, ETA inputs, resolved worldspaces, and exterior
  cell jobs while explicitly withholding output-size estimates until placement
  is implemented.
- Probed vanilla LAND `00009FD1`, whose record has VNML and grass-linked textures
  but no VCLR: all 3,468 loaded RGB bytes were `0xFF`.
- Removed the temporary `0.3.38` color-plane probe and restored canonical
  `GrassOracle 0.3.37` with digest `bb12c239...8665`.
- Added ADR-0006: finish and validate the standalone CLI before a thin GUI.
- Captured common vector normalizer ID `18829` with rejected `GrassOracle
  0.3.36`, removed the sequence-perturbing range, and restored the canonical
  placement digest in `0.3.37`.
- Advanced `OfflineGrassCore` to `0.1.3`; signed VNML pre-scaling and a single
  reciprocal-length multiply now reproduce all five captured normals exactly.
- Advanced `GrassOracle` to `0.3.35` and placement-neutrally captured complete
  LAND output helpers IDs `18793`-`18795` as a read-only range.
- Advanced `OfflineGrassCore` to `0.1.2` with selected VCLR-to-RGBA sampling;
  four stock/captured color comparisons match exactly.
- Preserved the engine's byte-times-`1/255` float operation order, including
  the one-ULP distinction from direct `254/255` division.
- Advanced `OfflineGrassCore` to `0.1.1` with the exact primary LAND grass
  triangle descriptor, closest-vertex selection, quadrant/global VNML mapping,
  and signed-vector normalization from loaded helper ID `18754`.
- Matched five stock LAND normal samples to captured engine outputs within one
  float ULP and added boundary, diagonal-tie, index-mapping, and zero-vector
  regression tests.
- Advanced `GrassOracle` to `0.3.34` after rejecting the `0.3.33` post-surface
  hook: the hook changed the canonical placement sequence and is not retained.
- Recorded the bounded diagnostic relationship between ID `18772`'s two normal
  outputs and the normalized signed VNML vector selected at descriptor `+0x3C`.
- Rejected and removed a provisional checkerboard-interpolated VNML sampler
  after it disagreed with the stock engine's first accepted normal.
- Revalidated the restored hook set in an isolated run; `0.3.34` returned the
  established canonical placement digest without touching the user's Skyrim.
- Advanced `GrassOracle` to `0.3.32` and captured complete loaded bodies for
  LAND query IDs `18754`/`18772` and fallback IDs `13344`-`13346` with exact
  Address Library extents.
- Confirmed that all three fallback wrappers floor world XY into signed
  4096-unit exterior CELL coordinates before neighboring-cell lookup.
- Added standalone finite-domain exterior-cell coordinate helpers with captured,
  positive-boundary, negative-boundary, and invalid-input tests.
- Confirmed the caller's LAND patch traversal from loaded IDs `15372`/`18756`:
  inset one visits 256 256-by-256 patches per exterior cell in quadrant/X/Y
  order, beginning at the cell minimum.
- Advanced `GrassOracle` to `0.3.31` and directly logged the fixture's
  `vertex-inset=1` and patch bases `(8192,-57344)`, `(8192,-57088)`, then
  `(8448,-57344)` without changing the canonical placement digest.
- Added standalone LAND alpha-vertex coordinate and ordered grass-patch anchor
  helpers with captured values, complete-cell traversal, and invalid-domain
  regression tests.
- Resolved packed XY as coordinates relative to a signed 12-by-12-cell block;
  context `(2,-14)` selects origin `(0,-49152)` by truncation toward zero.
- Verified the same origin across all 64 captured world/packed XY pairs.
- Added standalone block-cell, block-origin, and candidate-rebase helpers with
  exact negative-coordinate and captured-record tests.
- Added a complete read-only live-memory capture of caller ID `15372`, replacing
  an unusable extraction from Skyrim's packed on-disk executable.
- Confirmed the candidate dimension formula from manager half-extent, GRAS
  position range, and `iMinGrassSize`; default ranges `32/30/40` yield `8/8/6`.
- Ran an isolated `iMinGrassSize=50` sweep that capped all three forms at
  dimension five, then restored the test INI.
- Added standalone `BuildGrassCandidateGrid` with exact dimension, half-cell,
  cell-width, invalid-input, and setting-cap regression tests.
- Advanced `GrassOracle` to `0.3.30`; its four-job package and both
  default/sweep isolated captures completed successfully.
- Captured Address Library IDs `14774`, `68272`, `68275`, and `68276`, resolving
  the process-global 624-word random object, constructor, seed, twist/temper,
  and bounded-draw behavior.
- Confirmed caller ID `15372` reseeds grass generation with the product of two
  signed generation-context coordinates; `(2,-14)` becomes `0xFFFFFFE4`.
- Added standalone `GrassRandom` with the engine's non-standard seed/twist
  recurrences and special `0x7FFF`/`0xFFFFFFFF` bound behavior.
- Matched 14 density draws and the first XY, lighting, rotation, and height draws
  exactly in four-job CTest validation.
- Rejected and removed the unsafe `0.3.25` conditional-branch hook and the
  sequence-perturbing `0.3.27` common-return hook; final `GrassOracle 0.3.28`
  restored the established canonical placement digest.

## 2026-08-16

- Created the Offline Grass Compiler research workspace and initialized local Git tracking.
- Added the living documentation structure, evidence labels, source index, and project scope.
- Pinned NGIO-NG at `cae68b63291b221dc79d36dc2751da35735c3ed6`.
- Pinned CommonLibSSE-NG at `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Completed the first source-level NGIO call-path audit.
- Identified Skyrim relocation `15212/15381` as NGIO's candidate acceptance/cliff injection region.
- Documented the initial runtime oracle and controlled-fixture experiment plan.
- Added `tools/addresslib_lookup.py` to resolve research targets against a local
  Address Library database without storing that database in the repository.
- Identified and hashed the local Skyrim `1.6.1170.0` runtime, resolved nine NGIO
  hook/patch targets, and documented the on-disk static-analysis limitation.
- Recorded the NGIO-NG README/LICENSE mismatch and the resulting separation rule
  for behavioral research and replacement implementation.
- Excluded the local stock `Skyrim Special Edition/` test installation from Git
  before inventorying it for oracle development.
- Inventoried the stock-content test installation and documented its runtime,
  official content, clean Data characteristics, existing root instrumentation,
  and test-isolation requirements.
- Added the `GrassOracle 0.1.0` read-only loaded-code probe, exact-runtime SKSE
  metadata, reproducible cross-build container, and pinned vcpkg registries.
- Capped both project and vcpkg build concurrency at four jobs.
- Built and hashed the first MO2-ready probe archive without installing it or
  launching Skyrim.
- Documented probe safety boundaries, capture ranges, isolation prerequisites,
  artifact verification, and the decision to defer all hooks until disassembly.
- Added a dedicated non-Fluorine Proton prefix, proxy-free symlink game overlay,
  isolated 854x480 INIs, and an automated capture/cleanup harness.
- Corrected the stage-0 runtime requirements after the first load demonstrated
  that CommonLibSSE initializes Address Library even for this fixed-RVA probe;
  the harness now copies and verifies the modlist's 1.6.1170 database.
- Captured the first complete decrypted grass-target windows, corrected the
  harness for CommonLib's observed `Skyrim.INI/SKSE` log directory, and bumped
  the probe to `0.1.1` so module provenance is logged by full path.
- Resolved Address Library IDs `15381` and `15382` as exact function boundaries,
  expanded `GrassOracle 0.2.0` to a complete `0xB40` read-only capture, and
  validated the full capture in the isolated 854x480 environment.
- Documented the first full-function disassembly: nested candidate loops,
  density gate, sampling/constraint sequence, NGIO seam context, GrassParam field
  reads, RNG calls, and 16-word packed instance structure.
- Iterated GrassOracle through controlled trigger experiments and diagnosed the
  recurring null clone at Address Library ID `70187`.
- Confirmed that the minimal test INI omitted required stock archive lists; the
  grass manager's scene-template prerequisite was null until the stock BSA lists
  were restored.
- Runtime-validated the audited NGIO scheduler path once as a comparative oracle,
  then removed NGIO from the active harness.
- Added a direct Tamriel-coordinate fixture using Address Library IDs `20460` and
  `40744`; `GrassOracle 0.3.17` now captures Riverwood CELL `00009732` without an
  NGIO DLL or progress marker.
- Added three bounded instrumentation hooks for entry, candidate, and committed
  16-word records, plus a diagnostic scene-template prerequisite hook.
- Made the private harness recreate its grass-output directory for every run,
  disable grass cache loading, and run in headless Gamescope at `854x480`.
- Added `tools/summarize_capture.py` for pointer/timestamp-independent canonical
  capture digests.
- Repeated the clean direct fixture three times and obtained canonical SHA-256
  `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`
  in all three runs.
- Removed obsolete virtual-input fixture code and the now-unused NGIO test config.
- Added `GrassOracle 0.3.18` hooks for the four pre-pack floats and nine finalized
  orientation floats, plus loaded-code capture of binary16 helpers IDs `76217`
  and `76218`.
- Confirmed all 64 captured records map words 0-13 to standard IEEE binary16
  encoding of position/lighting, orientation, and height variation; words 14-15
  are zero.
- Pinned Mutagen at commit `8c353751dfe442d5bfa943f142543a2416b624e8`
  as independent plugin-schema evidence.
- Added `OfflineGrassCore 0.1.0`, a Skyrim-free C++20 library and four-job build
  for binary16/instance codecs, TES4 group and subrecord scanning, zlib record
  decompression, and GRAS/LTEX/CELL/LAND decoding.
- Added a 256 MiB decompressed-record safety limit and synthetic tests for bounds,
  compression, extended records, schema decoding, all finite half values, terrain
  reconstruction, and world-to-grid sampling.
- Scanned the 249,753,412-byte stock `Skyrim.esm`: indexed 869,688 records and
  decoded all 27 GRAS, 68 LTEX, and 15,564 LAND records in about 0.4 seconds.
- Reconstructed Tamriel LAND `0000A772` offline and matched the captured grass
  candidate height exactly at `Z=1459.25`, without launching Skyrim.
- Rejected the initial bilinear terrain approximation after four additional
  captured points differed by up to 2.8125 units; implemented Skyrim's alternating
  checkerboard triangle diagonals and matched all five points exactly.
- Confirmed from the function data flow and captured `GrassParam` bytes that
  offsets `0x28..0x48` are a 3x3 effective-density grid; construction of its
  per-form nonzero weights remains under investigation.
- Added and tested the standalone row-major 3x3 density-grid interpolator while
  keeping the unproven caller-side weight formula outside the implementation.
- Pinned xEdit at commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
  and confirmed VTXT positions are a sparse 17x17 quadrant grid (`0..288`).
- Added ADR-0004 and the standalone-core research note to keep the production
  parser/generator independent from the development engine oracle.
- Added `GrassOracle 0.3.19` caller-return capture and mapped the candidate
  function's caller to Address Library ID `15372` at RVA `0x201610`.
- Added `GrassOracle 0.3.20` read-only captures for IDs `18756` through `18758`,
  including the complete GrassParam builder at RVA `0x2A9F90`.
- Confirmed the builder's two 3x3 density-mask paths, strict texture threshold,
  alpha-byte prefilter, nine-sample mean gate, and constants `0.01`, `1/9`,
  `0.9`, and `255.0`.
- Resolved the captured `0.4`, `0.74`, and `0.3` scalars to winning
  `Update.esm` GRAS densities `40`, `74`, and `30` multiplied by `0.01`.
- Added tested standalone density-grid builders for normalized and byte texture
  coverage; the exact four-job offline build and CTest suite pass.
- Added TES4 MAST/small-master header decoding, stable FormKeys, Skyrim full and
  light separated-index resolution, injected-record fallback, and later-wins
  record indexing to the standalone core.
- Added `offline_load_order_scan`; the real `Skyrim.esm` plus `Update.esm` pass
  resolves 886,074 source records to 880,125 winners in about 0.21 seconds and
  selects the three captured `Update.esm` GRAS overrides correctly.
- Extended the real validation through the three DLC masters and an official
  light plugin; all 1,178,630 source record headers resolved successfully.
- Added ADR-0005 to require origin-based record identity throughout the offline
  pipeline.
- Mapped normalized texture helper RVA `0x2A5590` to Address Library ID `18723`
  and added its exact `0xC0` range to `GrassOracle 0.3.21`.
- Completed an isolated `0.3.21` read-only capture without changing the canonical
  placement digest or touching the user's existing Skyrim process.
- Confirmed the default LAND texture coverage formula as
  `1 - sum(five alpha bytes) / 255` for one quadrant/vertex and added its tested
  pure standalone implementation.
- Corrected the cross-build packaging script to copy the versioned `0.3.21`
  artifact instead of its previous hard-coded filename.
- Added a staged future-LOD feasibility roadmap that preserves the standalone
  grass milestone while defining reusable world, asset, spatial, and artifact
  layers for later grass, object, tree, terrain, water, and dynamic LOD research.
- Added `GrassOracle 0.3.22` one-shot capture of the loaded LAND texture plane
  and completed an isolated headless run without touching the user's Skyrim.
- Proved all 1,288 VTXT samples and all 6,936 runtime bytes for LAND `0000A772`:
  direct six-channel layer order, zero fill, and truncating `opacity*255`
  quantization.
- Added the validated sparse-VTXT alpha-plane expansion and regression tests to
  the standalone core; the exact four-job build and CTest suite pass.
- Added a reusable `FormIdResolver` with cached full/light source contexts and a
  distinct raw-zero-null rule for payload references.
- Propagated deleted winning records so they suppress earlier FormKeys before
  downstream decoding; added full, light, self, null, invalid-source, and
  deleted-override regression tests.
- Resolved and target-type-checked 257,630 grass-relevant payload links across
  the base game, Update, three DLC masters, and an official light plugin with
  zero type mismatches; documented the 101 malformed vanilla `000844` links.

## 2026-08-20

- Added the bounded, opt-in-ready normalized REFR placement diagnostic. The
  project-owned `normalized-reference-space-v1-rz-ry-rx` adapter preserves raw
  DATA/XSCL bits, applies binary64 placement with final binary32 validation,
  exact AABBs, stable keys/order/digests, semantic blockers, and transactional
  limits. The summary index joins CELL/reference/base/asset identity with an
  exact opt-in raw DATA/XSCL snapshot, evaluates direct candidates one at a time, and
  retains no placed triangles. Added ADR-0024, the placement research note,
  and synthetic experiment; native/world/scene equivalence remains unknown.
  Added the separately opt-in `--private-reference-placement-manifest` JSONL
  output (512 MiB logical cap, ready-only geometry metadata, trusted atomic
  delivery), three-output alias preflight, and help/version/missing-input
  safety tests. Existing public schema-2 and two older private outputs remain
  unchanged; owner content provenance is retained only in placement mode.

- Added the bounded `LargeReferenceAuditIndex` and the opt-in
  `--private-large-reference-audit` load-order diagnostic. It preserves one
  row per serialized RNAM occurrence, groups only canonical live pairs, and
  compares direct REFR/CELL, physical blockers, RNAM coordinates, and
  position-derived cells without selecting native merge winners or claiming
  runtime/scene membership. Plugin reads are bounded to 512 MiB per file and
  1 GiB aggregate. Added ADR-0022, the focused research note/experiment,
  synthetic audit tests, and parser/help/version coverage.
- Hardened the large-reference audit correction boundary: independently retain
  worldspace-not-live and reference-not-live facts; compare serialized RNAM
  worldspace separately with final direct and physical worldspaces before
  permitting the local `uniqueAuthoringMatch` label; preflight retained output
  and simultaneous scratch-vector capacities against caller caps; and expose
  actual scratch-storage diagnostics. The private numeric JSONL serializer is
  now transactional with a hard 512 MiB logical-byte cap and the CLI refuses
  to invoke its writer after serialization or bounded plugin-read failure.
  Allocation/length catch paths return empty owned errors and fixed caller
  fallbacks, avoiding error-string allocation while handling resource failure.
- Added the bounded `CollisionAuthoringInventory` join between physical placed
  references and the NIF collision-asset catalog. It evaluates each distinct
  asset once, preserves CMSD-local geometry/semantic blockers, and classifies
  direct-reference membership fail-closed with raw/effective blocker bits.
- Added caller-narrowable asset, cell, reference, input-work, triangle, and
  retained-byte caps with transactional failure behavior and synthetic focused
  tests. `offline_nif_collision_asset_select` now reports aggregate authoring
  diagnostics (schema 2) and supports opt-in
  `--private-reference-manifest` JSONL output; no private inventory is emitted
  by default.
- Added ADR-0021, the inventory research boundary, and the unverified native
  collision-authoring experiment.
- Hardened the inventory correction boundary: aggregate triangle, CMSD input,
  and retained-byte budgets are narrowed before every decoder allocation;
  shared JSON escaping now preserves valid UTF-8 and byte-escapes malformed
  sequences; and both opt-in private manifests use alias rejection plus
  flush/close-checked sibling temporary files and atomic replacement. Expanded
  synthetic tests cover two-ready-asset aggregate failures, the required local
  decoder statuses, global/raw blocker propagation, JSON malformed UTF-8, and
  lexical/symlink/hardlink/output-failure cases.
- Completed the follow-up storage-delivery hardening: private temporary names
  are created atomically with exclusive handles (POSIX no-follow mode 0600;
  Windows process-default/inherited DACL), actual retained vector/string
  capacities are measured before inventory success, the CMSD decoder rejects
  overallocated retained capacity, and a genuinely empty later asset succeeds
  with zero remaining triangle/retained budget. The path-based writer requires
  a caller-controlled trusted target directory and does not claim protection
  against post-create namespace races. Standard and pinned-LZ4 matrices remain
  23/23.
## 2026-08-28 - F-267 authentication-chain propagation

- Propagated the current authenticated outcome-writer hash through the
  collision evidence validator and the disconnected SetRotation/static-IR,
  numeric-domain, adapter, owner-candidate, and bridge tools. Historical hash
  records were retained unchanged; current pins are listed in `SOURCES.md`.
- Full Python discovery is clean at **698 tests** (**7 skipped**). No runtime
  was launched.
