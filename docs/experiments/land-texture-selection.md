# Experiment: offline LAND texture-selection semantics

Date: 2026-08-28

Status: bounded offline fixture and held-analysis contract; no native/runtime
observation executed

## Question

Which coordinate, alpha, tie, boundary, duplicate, null, base, and neighboring
CELL rules does Skyrim's `TES::GetLandTexture` use when NGIO asks for one center
point or the ordered five-point cross?

## Pinned evidence

**Confirmed upstream:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
[`src/RaycastHelper.cpp:521-597`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/RaycastHelper.cpp)
uses the center only for nonpositive width and otherwise requests center,
`+X`, `-X`, `+Y`, `-Y`; it ignores null results and compares exact runtime
FormIDs. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` provides only the declaration and
relocation wrapper at `include/RE/T/TES.h:67-76` and `src/RE/T/TES.cpp:118-123`.
The LAND layout is data shape, not selection semantics.

## Offline method

`tools/land_texture_selection_experiment_spec.json` is a project-authored
structured manifest, not a plugin or game-asset fixture. It names synthetic
LTEX labels K0, K1, and K2 and fixes 13 bounded cases: base-only zero alpha,
full and single-vertex alpha, equal-layer forward/reversed serialization,
quadrant boundary, 128-unit alpha-grid boundary, adjacent CELL boundary,
duplicate BTXT/ATXT, duplicate VTXT, missing LAND, null texture reference, and
no base reference. Requests are either center-only or the exact ordered
center/`+X`/`-X`/`+Y`/`-Y` vector; boundary crosses are explicit in the manifest.
No native expected result is encoded. The canonical payload hash is
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`.

The analyzer defines a versioned normalized envelope with only a runtime
target label, manifest hash, safe run/repetition identifiers, case/point
identity, exact project-position strings, and K0/K1/K2/null. It requires three
complete canonical repetitions, stable results, exact line order, and no
duplicates or unexpected labels. It emits bounded classifications or
`ambiguous`; it never maps arbitrary runtime FormIDs or invents a native
answer.

## Result

**Confirmed (offline):** the manifest validates and repeats deterministically;
the positive synthetic observation set has 75 records and covers every case
and point three times. Focused tests cover malformed JSON, duplicate keys,
wrong version/hash/case/point/order/label, missing coverage, duplicate and
nonstable observations, mixed runs, oversized input, tampered/symlinked held
files, ambiguous classifications, and the no-runtime-access boundary.

**Unknown:** no native selection result was collected. The project has not
implemented a LAND sampler, changed config admission, launched a runtime, or
published output.

## Next authorized action

Only after explicit lead/user authorization, build a separately reviewed
native emitter/staging path that uses synthetic project inputs and maps any
returned runtime FormIDs privately to K0/K1/K2/null. Hold raw mappings and
validate the normalized envelope before any aggregate is considered. That
future action must not be inferred from this offline contract.
