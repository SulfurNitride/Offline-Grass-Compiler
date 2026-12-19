# Experiment: NGIO ray-cast engine reference (stage 2)

Status: in progress (2026-12-19). Feeds [ADR-0125](../decisions/0125-stage2-object-aware-modes.md).

## Question

What caches does the engine write for Frostbound when NGIO-NG 1.6.4's ray
cast is on? How much do they vary between runs? This is the reference for
`--mode object-aware` (Match NGIO).

## NGIO source pin

**Inference (strong):** the NGIO-NG 1.6.4 DLL used for every engine sweep
(SHA-256 `c63bc41f…a7c1`) was built from NGIO-NG commit
`0173e228ca76dce5a50b23fabb8d8eb8721696a3` (2026-05-15), or a build with the
same ray-cast source.
- The DLL's version resource is 1.6.4.0. `CMakeLists.txt` is at 1.6.4 from
  `dfe8d34` up to, not including, `036c73e`.
- The DLL contains the strings `_NGIO suffix`, `CliffObjects` and
  `IgnoredShapes` (three uses), added by `5000c3b`. It does not contain
  `RayCastShapes`, which `0173e22` renamed to `IgnoredShapes`.
- It lacks `setting phantom position`, which `036c73e` added.

The project's older pin `cae68b6` is 1.6.8. Its ray-cast logic is the same
as `0173e22` apart from exception handling: in 1.6.4 an exception in the
line cast returns no hits (`git diff 0173e22 cae68b6 -- src/RaycastHelper.cpp`).
Stage 2 cites `0173e22`.

## Source behaviour (Confirmed from source at `0173e22`)

- `src/Config.cpp:70` reads `Ray-cast-mode` into
  `EnsureMaxGrassTypesPerTextureSetting`; `[GrassConfig]` is read later
  (line 82) and overwrites it. The ray-cast mode therefore stays at its
  default 1 (capsule), whatever the INI says.
- The capsule runs from `z - depth` to `z + height` (defaults 5 and 150). Its
  radius is `max(|OBND x span|, |OBND y span|) / 4 * 0.3` of the grass
  type. A single capsule is reused and only resized when the radius changes by
  more than 1 unit, so its size depends on the previous check.
- Cells that are not attached are not checked (`RaycastHelper.cpp:539`).
- A hit counts if the body's collision layer is in the mask (default
  `1 2 13 20 31`) and its base form is not in the ignore list.
- **Inference:** with `Grass-cliffs-enabled = false` but a non-empty
  `Grass-cliffs-forms`, a hit on a listed cliff object sets `hitCliff`. The
  hook then calls the cliff helper, which returns `z` unchanged. The check is
  repeated with cliffs ignored, so grass inside listed cliffs is kept. The
  reference configs below keep the two features separate.

## Engine placement interaction (Confirmed)

NGIO patches the engine's grass placement function (ID 15381 at
`0x140203810` in 1.6.1170) at `+0x664` = `0x140203E74`, after the engine's
height-range checks (`Hooks.cpp:216` and the `Patch` arguments at
`Hooks.cpp:320-327`, both at `0173e22`). A rejected instance jumps to `0x140203E74 - 0x156` =
`0x140203D1E`, the loop increment. The engine's scale draw at
`0x140203EA3/0x140203EB0` comes after the patch point. A rejected instance
therefore skips that draw.

The stage 1 compiler, verified against the engine, uses one random generator
per cell (`BaseLandCompiler.cpp:243-246`). It draws the scale after the
collision check site (`BaseLandCompiler.cpp:601-609`). So every rejection
shifts the random sequence for the rest of that cell. One wrong decision
changes every later instance in the cell, and cache-level agreement is a
harsh measure. Decision accuracy must also be measured per check, against an
engine trace of each check's input point and result.

## Reference configs

Engine inputs are the same as the stage 1 Frostbound sweeps (Skyrim.ini
SHA-256 `ef5c628c…6109` matches run 2), except `[RayCastConfig]`:

| Run | Config file (private) | Ray cast | Cliffs | Cliff list |
| --- | --- | --- | --- | --- |
| A | `captures/private/stage2/raycast-objects-only.ini` | on, Frostbound values | off | empty |
| B | `captures/private/stage2/raycast-frostbound-cliffs.ini` | on, Frostbound values | on | Frostbound's 90 forms |

Frostbound values: height 150, depth 5, layers `1 2 13 20 31`, mode 1,
width 0, multiplier 0.3. `Ray-cast-error-message` is set to false so that no
message box blocks an unattended run; it does not affect placement.

Reproduce with `captures/private/stage2/run-frostbound-sweep.sh CONFIG RUN_ID`.
The script sets the stage 1 environment and the new
`OGC_SWEEP_RAYCAST_CONFIG` variable of `scripts/run-engine-reference-sweep.sh`.

## Results

Run A (`20261219-engine-sweep-frostbound-raycast-a`): pending.
