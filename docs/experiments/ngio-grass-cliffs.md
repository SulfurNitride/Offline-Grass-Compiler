# Experiment: NGIO grass cliffs (Match NGIO)

Date: 2026-12-19. Status: implemented from source; one game run (C) scored, not yet verified.

## Question

Does `--ngio-grass-cliffs` reproduce NGIO-NG `0173e22`'s grass cliffs
(`src/RaycastHelper.cpp:679-826`, `src/Hooks.cpp:215-330`)?

## Model

- Capsule check as before, then: if the capsule touches a cliff form, cast a
  ray from the grass point 600 units up. The closest hit must be a cliff. The
  highest cliff hit in the collector's chain gives the new height; its
  negated normal must lie within the grass's slope limits. Four vertical
  support rays (bounds half-width + 40, or 80; +/-30 units) must each hit a
  cliff or land within 20 units. Then the grass moves to the cliff with its
  normal, and its grass parameter is fit to slope from then on (set before
  the support rays, so also when they fail).
- If the cliff test fails, the capsule check is repeated ignoring cliffs.
- Rays: Moller-Trumbore for triangles (two-sided, no radius), GJK ray cast
  for other pieces (grown by their radius); a ray starting inside a shape
  reports nothing; terrain is not in the scene.

## Assumptions to test

- **Inference:** Havok visits bodies in instance (load) order, which decides
  which hits the early-out collector keeps and which body a capsule touching
  both a cliff and another object reports first. Switch:
  `OGC_NGIO_CLIFF_ORDER=lowest|cliff|object` (default `lowest`).
- **Hypothesis:** triangle rays ignore the convex radius
  (`OGC_NGIO_RAY_TRIANGLE_RADIUS` adds it); hull rays include it
  (`OGC_NGIO_RAY_NO_RADIUS` drops it).
- **Inference:** NGIO's rays do not see terrain, or the up ray from the
  terrain point would never find a cliff first.
- **Unknown:** with `Ray-cast-enabled` off and cliffs on, NGIO tests an
  uninitialised byte; not modelled.
- Not modelled: `*_NGIO.ini` cliff objects (allowed/blocked shapes, steep).

## Offline result

**Confirmed (run, Frostbound):** 93 cliff forms, 1,500 cliff objects;
77,065 placements move onto cliffs and rejections fall from 777,111 to
690,971.

**Confirmed (run):** the Linux build and the Windows build under Wine give
identical cliff output (7,371 of 7,371 leaves, 77,126 moves each).

## Method

Run C: Frostbound, ray cast and grass cliffs on (NGIO's default cliff
list), Extend-grass-count off. Score `--ngio-grass-cliffs` output against it
with `offline_cgid_corpus_compare`, per order switch, and against runs A/A2
(cliffs off) to separate cliff cells from the rest.

## Result of run C (2026-12-19)

Run C: `20261219-engine-sweep-frostbound-cliffs-c`, 3 launches (NGIO
restarted after Tamriel(-16,-11) and Tamriel(14,-36)), 7,371 leaves, no
failed cells. Compiler runs used `--ngio-restart-after` for both restarts.

| Compiler output | All leaves | Leaves stable in A/A2 (5,073) | Of those, A != C (1,204) |
| --- | --- | --- | --- |
| object-aware, cliffs off | 4,631 | 3,904 | 127 |
| cliffs, order `lowest` | 4,735 | 3,963 | 187 |
| cliffs, order `cliff` | 4,737 | 3,964 | 188 |
| cliffs, order `object` | 4,742 | 3,972 | 195 |

**Confirmed (log join):** NGIO logged 74,773 moves (71,059 distinct
positions); the compiler moved 74,059. 39,397 positions moved on both sides,
and 39,163 of those land on the same height (within 0.01). Where both
sides move a grass, the ray, slope and support logic agree.

**Confirmed (runs):** engine output is not stable between runs: A and A2
(same settings) differ in 2,140 of 7,371 leaves. A single cliffs run cannot
separate cliff effects from that variation. Leaves that A and A2 agree on
are not necessarily stable in C, so the last column overstates the misses.
In sampled misses (Tamriel(-1,-17), (-1,-19), (-2,6), (-11,-14)) the
instance positions match up to some point in the cell and then the random
stream shifts for the rest of the cell; NGIO's log shows no cliff hit before
the shift. **Hypothesis:** these are the same run-to-run variation, not
cliffs.

**Not the cause (tested offline, Frostbound):** the engine's row counter
(`edx`) after a reject (values 0 to 64), restoring or zeroing `xmm7`,
`xmm8` or `xmm11` after a reject. All score worse or the same. Disassembly
(`0x140203FB8-0x1402041DB`) shows the fit-to-slope rotation path reloads
the loop registers it overwrites (`xmm10`, `xmm11`, `xmm13`-`xmm15`) and
draws the same three random numbers, so `fitsToSlope` changes rotations
only (**Confirmed**, disassembly).

## Result with run C2 (2026-12-19)

Run C2 repeats C (restarts after Tamriel(-21,-11) and Tamriel(9,-36)). C and
C2 agree on 4,921 of 7,371 leaves; scores below are on those leaves, each
output compiled with its own run's restarts.

**Confirmed (runs C, C2, A, A2):** a restarted process's first check is in
the bottom-left cell of NGIO's first loaded grid, not its centre. With the
centre first, launch 2 of run C took 8.775 (Tamriel(-16,-6)); NGIO kept
7.425 (Tamriel(-18,-8)). The compiler now visits the grid row by row from
the bottom left. Runs A and A2 give the same radii either way.

| Compiler output | vs C | vs C2 |
| --- | --- | --- |
| cliffs off, centre first | 4,214 | 3,960 |
| cliffs (`object`), centre first | 4,295 | 4,025 |
| cliffs (`object`), bottom-left first | 4,576 (92.99%) | 4,576 (92.99%) |
| cliffs (`lowest`, default), bottom-left first | 4,568 | |

Split by NGIO's log (`object` order, bottom-left first): leaves with no
cliff hit match 4,461 of 4,594 (97.1%, the cliffs-off level); leaves with a
cliff hit match 115 of 327. NGIO and the compiler move 52,726 of the same
positions (52,396 to the same height); NGIO makes 17,797 Tamriel moves the
compiler does not.

In sampled misses, a capsule that touches a cliff and another object is a
cliff to NGIO but an object to the `object` order (so neither fixed order
fits), and cells where both sides make the same moves still differ
elsewhere in the cell.

**Open:**
- Havok's body order when a capsule touches a cliff and another object.
- Why leaves differ when both sides make the same moves.
- `fitsToSlope` is written to the shared `GrassParam`; whether it persists
  past the cell (and so changes later rotations) is **Unknown**.
- The `CliffOrder` assumption (best: `object`, by 0.2%).

## Which body NGIO reports (2026-12-19, in progress)

NGIO's collector stops at the first body in the Havok phantom's overlap
list (`GetPenetrations`, `src/RaycastHelper.cpp:97-143,459-470`). In 8,800+
checks where the capsule touches a cliff and another object, fixed rules
(lowest instance, cliff first, object first) agree with NGIO at most 57%.
**Inference (offline model, `OGC_NGIO_CLIFF_ORDER=phantom`):** a per-cell
overlap list, newest body first, swap-removal, new pairs ordered as
hkp3AxisSweep finds them (axes x, y, z; in the order the moving box's edge
passes) and a 14-unit box margin agrees 96.5%
(`OGC_NGIO_PHANTOM_REVERSE=1 OGC_NGIO_PHANTOM_ADD=sweep OGC_NGIO_PHANTOM_TOL=14`).
Leaf score gain is small (4,576 to about 4,600 of 4,921), so the
remaining cliff misses are elsewhere. Example: at Tamriel (181600,-75984)
two grass types are checked at the same point; NGIO moves both, the
compiler moves the first and fails the second's support rays (`support-far`).
