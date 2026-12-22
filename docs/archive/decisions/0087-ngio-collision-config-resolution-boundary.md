# ADR-0087: Explicit, fail-closed NGIO collision-config resolution

## Status

Accepted for the bounded offline configuration milestone.

ADR-0088 supersedes this decision's effective-mode-one refusal: the strict
canonical subset may now admit effective mode 1 when the normalized capsule
phantom provider/query supports every required setting. The declared-mode-0
assignment defect and all unsupported settings remain fail-closed.

## Decision

`offline_compile_plan` may accept one caller-selected `--grass-control-ini`
path only with collision-ray placement. The core resolves a strict,
project-owned canonical subset of `[RayCastConfig]` and retains declared and
pinned-source-effective values plus path/line provenance. It does not search
`Data/SKSE/Plugins`, inspect a mod manager, or claim full SimpleIni behavior.

The resolver starts from the pinned NGIO-NG `Config.h` defaults and models the
audited `Config.cpp:70` defect: `Ray-cast-mode` is read into
`EnsureMaxGrassTypesPerTextureSetting`, so the effective `RayCastMode` remains
the default `1`. Conversion admits this effective mode only for the
project-normalized capsule phantom path and refuses all unsupported cliff,
form-list, texture-width, shape-width, disabled-ray, empty-mask, or unresolved
semantics. Effective mode 0 remains the manual normalized legacy-ray path;
declared mode 0 still reports the pinned assignment-defect blocker.

## Evidence boundary

**Confirmed:** the parser and conversion behavior are covered by synthetic
unit tests. Upstream source evidence is NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, `include/GrassControl/Config.h:17-30`,
`src/Config.cpp:60-73`, and `src/RaycastHelper.cpp:493-505`.

**Unknown/refused:** full SimpleIni edge behavior, form-list FormID loading,
native defaults/effective binary behavior, capsule/box/Havok/native query
equivalence, and collision CGID publication remain unresolved.
