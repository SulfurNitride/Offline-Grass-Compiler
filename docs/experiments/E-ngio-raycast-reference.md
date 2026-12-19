# Experiment: NGIO ray-cast engine reference (stage 2)

Status: in progress (2026-12-18). Runs A and A2 done; run B pending. Feeds [ADR-0125](../decisions/0125-stage2-object-aware-modes.md).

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
`Hooks.cpp:320-327`, both at `0173e22`). It passes the candidate's world x, y
(`[rsp+0x40/0x44]`) and the terrain height in `xmm7`. A rejected candidate
jumps to `0x140203E74 - 0x156` = `0x140203D1E`, the row advance.

That jump skips more than the scale draw. The engine's candidate loop keeps
state in registers, and every engine path back to the loop restores it:

| Register | Holds | Reloaded at |
| --- | --- | --- |
| `xmm7` | density weight `1 - tx` (set per column at `0x140203A86`) | `0x140203D0B`, `0x14020430C` |
| `xmm8` | block cell x (scaled by 4096 per candidate) | `0x140203D02`, `0x140204314` |
| `xmm11` | half cell width | `0x140203D13`, `0x140204303` |
| `edx` | 0, the next column's starting row (`mov r15d, edx` at `0x140203A30`) | `0x140203D1C`, `0x1402042ED` |

After NGIO's reject, `xmm7` holds the rejected height, `xmm8` the rejected
world x and `xmm11` its local y, until a candidate passes the density test.
That candidate is built from them. Its x is usually beyond binary16 and its
terrain lookup fails, which restores the registers (`0x140203D02`). A column
started in between computes its x centre from the stale `xmm11`
(`0x140203A46`). `edx` holds whatever NGIO's wrapper left. Traces show five
values, all of the form `~(1 << k)`. After a reject on a column's last row,
the next column therefore runs only its first row.

GrassOracle (`GRASS_ORACLE_SKIP_SEAM=1`, which leaves `0x140203E74` to NGIO)
logs these registers at the position draws (`0x140203B7D`) and `edx`/`r15d`
at the row advance (`0x140203D1E`). In cell -43,38 the reject at
(-176048, 157872) on the last row of column 0 is followed by `xmm8 = -176048`,
`xmm11 = 10416` and an x-centre term of `31248 = 2 * 10416 * 1.5`. `r15d`
then starts at `0xFF7FFFFF`.

The compiler's `GrassEngineLoopState` (`GrassPlacement.h`) models this. Without
a reject it equals `EvaluateGrassCandidate2D`, which a unit test checks, and
plain `--mode engine-matching` output is byte-identical to stage 1 (Frostbound
7,371 and vanilla 7,610 leaves).

**Not modelled:** a corrupted candidate that lands in another loaded cell.
The engine's fallback (`0x140203C78`) asks TES for the height
(`0x14019FFC0`, which finds the cell through the grid or the worldspace map
and requires cell state 3–7), normal (`0x1401A0100`) and colour
(`0x1401A0240`). If water, slope and the ray cast pass, it places the
instance. In cell 17,12 a candidate at x = 76096 (cell 18,12) was placed this
way. **Inference:** the height uses the same three vertices and
interpolation as the compiler's flags-5 path, because the descriptor flags
only change the selected vertex (`0x1402A96E8`, `0x1402A97E8`); the normal is
the flags-5 neighbour route of F-055. The colour (`0x1402AAE30`) is not
analysed. Which cells are loaded depends on the cell buffer, so this path is
history-dependent.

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

## Replay oracle

With `Debug-Log-Enable`, NGIO logs one line per hit body of every rejected
check, with the exact binary32 point (`RaycastHelper.cpp:594-603` at `0173e22`).
`scripts/ngio-raycast-log-to-replay.py` turns a run's logs into the sequence
of rejected checks per (worldspace pass, cell). NGIO names the LAND's cell, so
a child worldspace on its parent's LAND (WindhelmWorld on Tamriel) logs under
the parent's cell; the converter takes the pass from the preceding
`Generating grass for WORLD(x, y)` line. `offline_compile_plan
--replay-ngio-rejections FILE` rejects a check exactly when it equals the
next logged rejection of its sequence. It is a research oracle, not a
collision model. It tests everything except the collision decision itself.
`OGC_REPLAY_STATUS_FILE` writes how far each sequence was consumed.

Single-cell engine traces (`captures/private/stage2/trace-cell.sh X Y`, NGIO
plus GrassOracle in skip-seam mode, one fresh launch):

| Cell | Engine position draws | Replay of the same run |
| --- | --- | --- |
| -43,38 | 234 | identical |
| 27,38 | 1,712 | identical; 23 of 24 grid leaves match, the 24th (27,36) has a hit point the compiler never generates (Unknown) |
| 13,35 | 673 | identical |
| 40,17 | 664 | identical |
| 17,12 | 59 | differs at draw 27: the engine places a corrupted candidate in cell 18,12 (see above) |

## Results

Runs A (`20261219-engine-sweep-frostbound-raycast-a`) and A2
(`20261219-engine-sweep-frostbound-raycast-a2`) have identical inputs. Both
finished with 7,371 caches after crashing at the same two points (resume
counts 802,910 and 805,856 progress entries). Both crashes were between tiles:
each relaunch starts at the next tile centre.

**Confirmed: NGIO's ray cast is not repeatable.**

- Engine A vs A2: 723 identical, 4,350 aux-only, 2,140 different,
  158 undecodable (multi-document). 5,073 leaves (68.8%) agree.
- 1,609 of 4,829 hit sequences differ. In 558 of them the first differing
  hit is at a point that A2 also checked, and accepted: the same check at the
  same point gave a hit in one run and none in the other. The objects are
  ordinary statics, one hit per check. In 635 more, A's point is never
  checked in A2, so the runs had already diverged without a logged hit.
- NGIO generates one cell at a time (no hit lines from two cells
  interleave), so the shared capsule is not raced between grass threads.
  **Inference:** an object's collision is sometimes not in the Havok world
  yet when its cell is checked.
- NGIO logged 1,463 "Exception occurred while attempting raycasting" errors
  in run A. `GetPenetrations` is wrapped in `catch (...)`, and the hits
  collected before the exception are kept (`RaycastHelper.cpp:454-468` at `0173e22`).

Replay of each run's own hits, compared with that run's caches:

| Replay | Identical | Aux-only | Different | Undecodable | Agree |
| --- | --- | --- | --- | --- | --- |
| A | 1,079 | 4,466 | 1,672 | 154 | 5,545 (75.2%) |
| A2 | 1,141 | 4,426 | 1,651 | 153 | 5,567 (75.5%) |

On the 5,073 leaves where A and A2 agree (engine-stable), this first replay
matched 4,882 (96.2%) for A and 4,884 (96.3%) for A2. Nearly all misses
involved a corrupted candidate that left its LAND, or a child-worldspace cell
whose sequence the replay did not find. Both are now modelled:

| Step (replay of A / A2, stable leaves) | A | A2 |
| --- | --- | --- |
| Corrupted candidates off the LAND discarded | 96.2% | 96.3% |
| Neighbour LAND surface, every neighbour loaded | 95.8% | — |
| Same, neighbour only if loaded by the same NGIO visit | 96.9% | — |
| Plus the TES colour blend (`0x1402AAE30`) | 97.6% | — |
| Plus coordinate lookup for runtime-created and child cells | 98.1% | — |
| Plus a 9×9 search window (was 5×5) | 99.7% | 99.8% |
| Plus child-worldspace clones finding their own neighbours | **99.8%** (5,063) | **99.8%** (5,065) |

The last two rows use the compiler's simulated NGIO schedule; a cell→tile map
taken from the logs gives the same numbers. Over all 7,371 leaves, including
those the engine runs disagree on, the replay matches 78.7% (A) and 79.1%
(A2). Allowing neighbours from the
previous one or two visits does not help (99.7%, then 99.7% with one more
miss), and allowing every cell of the current 5×5 square loses about 3%.
Remaining misses: A 10 (6 with a near candidate, 4 without), A2 8.

**Near-cell model.** A corrupted candidate whose position is finite and lies
in another cell first loaded by the same NGIO visit (`--ngio-task-grid`
schedule, `NgioWorldTaskSchedule::firstLoadCenter`) is placed on that cell's
LAND:

- Height: the triangle height of `0x1402AA920`, which calls `0x1402A9390` with
  flags 0 and interpolates with the triangle-local position (`+0x1C`,
  `+0x20`), as the primary path does (Confirmed from disassembly).
- Normal: the flags-5 selected VNML (F-055 route). Inference.
- Colour: `0x1402AAE30` (Confirmed from disassembly). It reads the three
  triangle vertices' loaded VCLR at `+0x2D48` (quadrant-major 17×17, ×1/255)
  and blends them with `fx = fmodf(x, 128) / 128`, `fy = fmodf(y, 128) / 128`.
  Out-struct `+0x4C` is `oddSquare`, `+0x4D` is `alternateTriangle`, and
  `+0x40/+0x44/+0x48` are `trianglePositions[0..2]`. Each of the four
  triangle cases has its own formula and operation order. `fmodf` keeps the sign
  of the dividend, so west and south of the origin the weights are negative and the
  colour is extrapolated. No VCLR gives white (`0x142029E30..3C`). This fix
  alone recovered 37 stable leaves whose only difference was the lighting
  word.
- Loaded set: **Inference.** The TES lookup accepts cell states 3–7; with
  CommonLib's numbering an attached cell (8) fails, so a neighbour that an
  earlier visit already attached is not used, while one still loading for
  this visit is. Measured, not traced.

**Replay lookup.** NGIO logs the cell that owns the LAND. Child worldspaces
without a CELL at some coordinates get a runtime cell (`0xFF…` FormID), and
some child cells are logged under another FormID. The replay now falls back
to (worldspace pass, cell of the sequence's first rejection). That check
precedes any corruption, so it lies in the generated cell. This removed the 22
"no replayed rejections" misses.

**Second source of run-to-run variation (Unknown).** On leaves where neither
run logged any hit but A and A2 still differ, the compile equals A in 141,
A2 in 140, and neither in 167. So some engine variation in ray-cast runs leaves no
logged hit. Tiles with caught exceptions have a higher miss rate (12.5% vs
5.3%), but most tiles have exceptions, so this proves nothing. Such leaves
are excluded by the engine-stable measure.

**Labelled checks.** With `OGC_REPLAY_CHECKS_FILE`, a replay writes every
check it makes (point, grass form, object bounds, result).
`captures/private/stage2/label-checks.py` walks the checks of the A and A2
replays together, while both replays are trustworthy (complete, or before their last
matched rejection) and both runs agree. That gives 7,529,891 checks accepted
in both runs and 466,403 rejected in both; 215 checks differ at the first
divergence and are marked unstable; 3,469,588 checks lie past a replay's
trustworthy part and stay unlabelled. 5,767 of 7,527 placements are labelled
completely. This set scores the collision model per check.

Consequence for the gate: a cache-level comparison with one NGIO run cannot
exceed what two NGIO runs agree on (68.8% here). Match NGIO should be
measured on engine-stable leaves and per check against the hits that
repeated runs agree on (see ADR-0125).
