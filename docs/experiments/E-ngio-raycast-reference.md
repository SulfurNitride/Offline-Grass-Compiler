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
  type. A single capsule is reused and the source resizes it when the radius
  changes by more than 1 unit. **Superseded (2026-12-19, disassembly):** the
  resize writes `hkpCapsuleShape+0x28`, but `m_radius` is at `+0x20`, so the
  capsule keeps the radius of the process's first check. See "Check-level
  scene model" below.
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

A corrupted candidate that lands in another loaded cell takes the engine's
TES fallback (`0x140203C78`): height `0x14019FFC0`, normal `0x1401A0100`,
colour `0x1401A0240`. The compiler models it; see "Near-cell model" under
Results. In cell 17,12 a candidate at x = 76096 (cell 18,12) was placed this
way.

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

## Check-level scene model (2026-12-19)

Research option `offline_compile_plan --ngio-check-eval LABELS` builds a
collision scene and predicts every labelled check, then exits
(ADR-0126). The scene is tolerant: every exterior reference whose base has a
model is placed by its position, rotation and scale, every collision shape
that decodes is used, and anything not decoded is counted by type.

**Scene on Frostbound:** 363,994 references; 229,098 instances from 5,804
models (1,344,297 convex pieces or triangles). Every model decodes. Skyrim LE
stream-83 NIFs share the node layout up to the collision reference, and are
read too. 76 `bhkSPCollisionObject` blocks are reported as unsupported
(`bhkNiTriStripsShape` was until the tri-strip section below). The build takes about 2 s.

**Labels refreshed.** The check dumps behind the first label set predated the
replay's coordinate fallback, so child worldspaces that borrow their parent's
LAND (WhiterunDragonsreachWorld, SolitudeWorld and others) had no rejections.
Relabelled with the current replay: 7,800,055 checks accepted in both runs,
518,264 rejected in both and 235 unstable
(`captures/private/stage2/labels/checks-a-a2-v2.tsv`).

**NoGrass worlds are not scored.** WhiterunWorld (DATA `0x89`, NoGrass) has
569,599 dumped checks and no NGIO hit in either run. NoGrass worlds publish no
leaf (engine-reference-sweep), so these checks never reach output. The
evaluator skips them.

**The capsule radius is fixed per process (Confirmed).** The hkpCapsuleShape
constructor `0x140B1EED0` (called from the bhk capsule constructor
`0x140EC2D30`, ID 78799 in 1.6.1170) stores `m_radius` at `+0x20`, vertex A at
`+0x30` and vertex B at `+0x40`, and copies the radius into each vertex's w
(`+0x3C`, `+0x4C`). NGIO's resize (`RaycastHelper.cpp:345-356` at `0173e22`)
writes the radius to `+0x28`, which is padding, and rewrites vertex B with
w = 1. The globals `currentShape`, `createdShape` and `oldRadius`
(`include/GrassControl/RaycastHelper.h:114-118`) live for the whole process.
Fitting one radius per launch to the distance between each check and the
nearest piece gives sharp optima, each an exact value of NGIO's formula:

| Launch | Fitted | Formula value (bound width) | Errors at fit |
| --- | --- | --- | --- |
| 1 | 7.43 | 7.425 (99) | 2,126 |
| 2 | 10.65 | 10.65 (142) | 2,435 |
| 3 | 8.78 | 8.775 (117) | 1,165 |

**Inference (3 of 3 launches):** the radius is the first check's grass type
in the first load centre of the launch that has checks, taking the centre
cell first. Launch 1 decides at DLC2SolstheimWorld(-2,-2), whose centre cell
starts with radius 7.425 while 8 of the other 9 new cells start with 7.95.
Launch 2 decides at Tamriel(-16,-31), where all three new cells with checks
start with 10.65. Launch 3 decides at Tamriel(14,-21), centre cell 8.775.
`captures/private/stage2/first-radius.py` prints this. Where NGIO restarts the
game (launch boundaries) is set by runtime crashes, so it is **Unknown**
offline. One radius for a whole run costs 15,650 extra misses (all launches
at 7.425).

**Enable state.** References are placed by authored enable state: with an
enable parent, the parent's state, inverted by the Opposite flag; otherwise
the reference's own initially-disabled flag. External, missing and cyclic
parents count as enabled (Hypothesis). This removed 1,009 false hits and no
true ones. 8 false hits on enable-parented references remain.

**Results (all labelled checks, both runs agree, NoGrass worlds skipped):**

| Model | Accepted, predicted hit | Rejected, predicted clear | Check accuracy |
| --- | --- | --- | --- |
| Per-check radius with hysteresis | 13,204 | 18,189 | 99.59% |
| Per-launch radius | 3,492 | 755 | 99.945% |
| Plus authored enable state | **2,483** | **755** | **99.958%** |

Out of 7,748,404 scored checks (7,230,140 accepted, 518,264 rejected).
Recall of rejects: 99.85%, precision: 99.52%.

**Rotation convention (Confirmed by measurement):** CommonLib's
`SetEulerAnglesXYZ` matrix applied as `M * p` scores far better than its
transpose (sample: 1,489 vs 14,893 false hits). NIF node rotations as stored
row-major and as transposed score the same, because nearly all collision sits
at the root.

**Which objects are in the physics world (partly Unknown).** Limiting objects
to the 5×5 grid of the visit that first loaded the checked cell loses 18,194
true hits; a 7×7 grid loses 598. Objects one ring outside the grid are
present for about 90% of their checks, whether their cell was loaded before
or after. The remaining false hits are mostly such cases. The largest:
reference `Skyrim.esm:0614C7` (MountainTrim01, cell (-8,-14)) is missing for
730 checks in (-9,-14), generated at centre (-11,-16), but is present for the
checks of its own cell. **Hypothesis:** generation runs while later cells are
still loading, so ring-3 presence depends on timing.


### Tri-strip shapes and the object-aware compile (2026-12-19)

`bhkNiTriStripsShape` (radius at byte 4, part count at 48, NiTriStripsData
references from 52) is decoded. Its NiTriStripsData vertices are in game
units: scale 1 fits best of the scales tried (`OGC_NGIO_TRISTRIP_SCALE`;
**Confirmed** by measurement). `TreePineForestUprooted01` alone accounted for 548 of the 576
misses more than one unit from the capsule.

| Model | Accepted, predicted hit | Rejected, predicted clear | Check accuracy |
| --- | --- | --- | --- |
| Previous best | 2,483 | 755 | 99.958% |
| Plus `bhkNiTriStripsShape` | 2,483 | **197** | **99.965%** |

`offline_compile_plan --mode object-aware --ngio-capsule-radius R` runs the
same scene inside the engine-matching compile (`NgioWorldSceneQuery`, capsule
from z-5 to z+150, layers 1, 2, 13, 20, 31). With run A's launch radii
(research switches `OGC_NGIO_LAUNCH_CENTRES` and `OGC_NGIO_LAUNCH_RADII`) a
Frostbound compile takes about 10 s and makes 11,233,284 checks and 796,998
rejections.

| Leaves | vs run A | vs run A2 |
| --- | --- | --- |
| 5,073 that A and A2 agree on | 4,629 (91.25%) | 4,629 (91.25%) |
| All 7,371 (A vs A2: 68.8%) | 70.10% | 70.55% |

455 of the 462 missed stable leaves contain a mispredicted labelled check.
Before the tri-strip fix the check errors were: about 1,700 false hits on
objects one ring outside the grid, about 577 false hits inside it, 155 false
hits and 125 misses within 0.5 units of the capsule, and 576 far misses.

**Ring-3 presence (Unknown rule).** Grouped by (visit, object cell): 990
groups always present, 92 always absent, 95 mixed (largest: `0614C7`, 773
present, 7 absent). Cells that newly enter the 7×7 in that visit are present
84% of the time; cells already in an earlier visit's 7×7, 95-97%. Presence
does not depend on the checked cell's rank in the visit's generation order.

### Large references and the GJK fix (2026-12-19)

**Presence rule (Confirmed by measurement).** Splitting ring-3 hits by whether
the object is a large reference (any plugin's WRLD RNAM, entry in its own
cell; F-074):

| Ring-3 object | Present (R, hit) | Absent (A, hit) |
| --- | --- | --- |
| Large reference | 17,296 | 17 |
| Other | 1,108 | 1,700 |

Persistent references further out are also present (812 vs 12 at ring 9+).
Rule: outside the 5×5 grid, keep persistent objects and large references
within `largeHalf` cells. Window sweep: 3 → 784/218 (false hits/misses),
4 → 784/203, 5 → 785/198, 7 → 785/198.

**Ruled out.** Capsule depth (0, -5, -10 below the default 5 add 38k-110k
misses) and rotation convention (`OGC_NGIO_ROT`; every other axis order or
sign gives over 150,000 errors).

**GJK degeneracy (Confirmed).** 605 of the 785 remaining false hits were more
than 3 units deep. Reference `Skyrim.esm:0EA543` (`GiantCampfire01Off`, a
550-unit hull with a sloped rim) showed interleaved hits and misses at our
reported depth. An exact convex-hull distance in Python reproduced NGIO's 45
labels with 1 error; ours had 17. The tetrahedron step treated a flat
simplex (repeated points 0.07 apart) as containing the origin. The fix
(closest face for a flat tetrahedron, stop on a repeated support point or no
progress) is covered by `FlatHullWithRepeatedPoints`.

| Model | Accepted, predicted hit | Rejected, predicted clear | Check accuracy |
| --- | --- | --- | --- |
| Tri-strips (previous) | 2,483 | 197 | 99.965% |
| Plus large-reference presence | 785 | 198 | 99.987% |
| Plus GJK fix | **218** | **200** | **99.995%** |

| Object-aware leaves | vs run A | vs run A2 |
| --- | --- | --- |
| 5,073 that A and A2 agree on | 4,869 (95.98%) | 4,869 (95.98%) |
| All 7,371 (A vs A2: 68.8%) | 74.52% | 74.68% |

198 of the 204 missed stable leaves hold a mispredicted labelled check.
The run uses run A's per-launch radii; the radius rule is still open.

### Deriving the radius (2026-12-19)

Object-aware mode without `--ngio-capsule-radius` places cells in NGIO's
order until one has a candidate, and uses that candidate's radius. Order:
worlds in reverse WRLD form-array order (`0173e22`
`src/GidFileCache.cpp:388-409, 435-440`; matches run A's log), load centres
in `SimulateNgioWorldTaskSchedule` order, the centre cell first, then the
visit's other newly generated cells row by row from the bottom left
(Inference). A cell's first candidate does not depend on the radius.

| Load order | Derived | Deciding cell |
| --- | --- | --- |
| Frostbound | 7.425 | DLC2SolstheimWorld(-2,-2) (= launch-1 fit) |
| Five masters | 7.95 | DLC2SolstheimWorld(-2,-2) |

Frostbound with the derived radius only: 3,852 of 5,073 stable leaves
(75.93%) against both runs. By world: 1,306 of 1,319 (99.0%) for worlds run
A generated wholly in launch 1; 2,546 of 3,754 for worlds that span launches
2 and 3, which used 10.65 and 8.775. The comparison needs a single-launch
reference run to score the whole mode.

### Restarts and a third run (2026-12-19)

Run B1 (same settings as A, lodlite LOD left out) crashed at the same two
centres. A plugin bisection from the launch-2 progress state reproduced the
second crash with no mod plugins, without lodlite, and without SSE Engine
Fixes; the five-master sweeps of 2026-12-17 restarted at the same centres.
The crash is an engine render-culling fault during NGIO's long jumps, not
load-order content.

| Object-aware | Three-run stable (4,424) | A/A2 stable (5,073) | All leaves A / A2 / B1 |
| --- | --- | --- | --- |
| One process (no restarts) | 79.07% | 75.93% | 57.7 / 57.4 / 56.8% |
| `--ngio-restart-after Tamriel:-16,-36 --ngio-restart-after Tamriel:14,-36` | **96.88%** | **95.96%** | 74.5 / 74.7 / 73.3% |

Derived radii: launch 1 7.425 at DLC2SolstheimWorld(-2,-2), launch 2 10.65 at
Tamriel(-18,-29) (visit -16,-31), launch 3 8.775 at Tamriel(14,-21).

### Linux and Windows builds (2026-12-19)

Resolved. The two builds differed in one object-aware leaf, Tamriel(-9,4),
by two instances. Tracing the cell's checks (`OGC_NGIO_TRACE_CELL=X,Y`,
`OGC_NGIO_TRACE_INSTANCE=N` prints one instance's transform and pieces)
showed one ulp of sin/cos tipping `NgioSegmentTriangleDistanceSquared`, whose
pierce test used an absolute tolerance on the computed crossing point and
missed axes through large triangles. With a sign-based test (unit test
`LargeTrianglePierce`, fails on the old code) the builds agree on all 7,371
leaves.

| Object-aware, with restarts | Three-run stable (4,424) | A/A2 stable (5,073) | All leaves A / A2 / B1 |
| --- | --- | --- | --- |
| Before the fix | 96.88% | 95.96% | 74.5 / 74.7 / 73.3% |
| Sign-based pierce test | **97.22%** | **96.43%** | 74.9 / 75.1 / 73.7% |
