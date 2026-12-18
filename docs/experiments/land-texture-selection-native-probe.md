# Experiment: isolated v2 LAND native probe boundary

Date: 2026-08-28

Status: source and no-launch staging implemented; native execution not
authorized or performed

## Question

Can one future controlled run collect exactly the accepted v2 LAND query
points through `RE::TES::GetLandTexture` while preserving strict fixture
identity, loaded-cell preconditions, private-log privacy, and all-or-nothing
evidence publication?

## Method

`src/LandTextureSelectionProbe.cpp` is selected only by the exact
`GRASS_ORACLE_MODE=land-texture-v2` value and exact manifest/artifact/plugin/
role environment bindings, after the global actual-module `1.6.1170.0` check
in `src/Plugin.cpp`. It resolves one project-authored plugin and exact
K0/K1/K2 LTEX, WRLD, CELL, and LAND records, rejects source-file overrides,
waits for `kDataLoaded`, and starts a finite main-thread lifecycle-await state
machine. It checks the public `UI::IsMenuOpen` state in addition to the menu
event, so duplicate, already-open, or never-emitted callbacks are handled
idempotently or end in typed task-budget refusal. Before each query it checks attached worldspace/CELL/LAND
ownership and resolves the adjacent boundary to its explicit neighboring
CELL. Only exact admitted texture object identity or null becomes a label.

The probe's fixed 25-entry buffer is published only after every point in one
run succeeds. It emits exact v2 rows followed by one terminal status event;
failure emits a typed terminal refusal and no rows. The probe does not auto-
exit or kill Skyrim.

`tools/normalize_land_texture_selection_v2.py` extracts only exact probe rows
and a complete terminal event from a bounded owner-only mixed SKSE log,
discarding unrelated text/JSON and logger prefixes. It rejects malformed or
wrong-version probe-looking lines, duplicates, reordered/partial/mixed-role
rows, extra private fields, and cross-version input. It returns a path-free
envelope. Exactly three envelopes combine in role order.
`tools/run_land_texture_selection_v2.py` provides
offline fixture/DLL identity preflight and exclusive no-overwrite stage-only
output in a pre-created direct `Data/` overlay (`Data/<ESP>` and
`Data/SKSE/Plugins/GrassOracle.dll`); it does not launch a process or access a
game tree.

The probe's manifest/artifact digest environment values are caller-bound
identity assertions. The runtime has no staged-file byte reader and therefore
does not cryptographically verify the loaded ESP; runtime admission checks
loaded plugin identity, source ownership, and record structure. The external
stage runner performs the generated-byte hash binding.

## Result

**Confirmed (source/static and offline tests):** the mode is mutually
exclusive with existing opt-in modes, exact v2 identity is required before
native operations, the state machine is bounded and task-scheduled, rows are
all-or-nothing, and unexpected textures are typed refusals. Native envelopes
are distinguished from offline held rows by
`evidence_origin=native-held-observation` and `native_execution=true`.

**Unknown/refused:** no Skyrim/Wine/Proton/Steam process was started. Native
plugin acceptance, loaded-cell timing, runtime FormID mapping, duplicate/null/
neighbor behavior, and `GetLandTexture` selection remain Unknown. The analyzer
reports observed label stability only; it does not claim an engine rule.

## Smallest remaining gate

Review and authorize one process-at-a-time run in a fresh dedicated overlay
with the exact built GrassOracle DLL hash, the generated v2 ESP, private
runtime mapping, and roles `run-01`, `run-02`, and `run-03`. Normalize and
analyze the complete held logs after cleanup. That launch/termination path is
deliberately outside this implementation milestone.
