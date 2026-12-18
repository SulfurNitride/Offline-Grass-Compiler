# ADR 0122: opt-in NGIO task-grid publication

Date: 2026-12-17. Status: accepted.

## Context

The compiler publishes one leaf per winning LAND. The engine, driven by NGIO's
`PrecacheGrass` scheduler, writes leaves only for the cells it loads. For
UseLandData child worldspaces those leaves hold parent-LAND grass, including
for coordinates where the child has no CELL. The five-master reference sweep
confirms both rules (see
[engine-reference-sweep](../experiments/engine-reference-sweep.md)). A port of
NGIO's scheduler reproduces every logged tile centre in order.

## Decision

Add `SimulateNgioWorldTaskSchedule` (a pure function of the existing,
non-persistent CELL coordinates and `uGridsToLoad`) and the
`offline_compile_plan --ngio-task-grid` option. When the option is set:

- jobs outside the scheduled squares are dropped;
- a worldspace whose parent chain uses UseLandData drops its own LAND jobs.
  For every loaded cell it gets a clone of the land owner's job at the same
  coordinates, carrying the child's editor ID (the leaf name) and WRLD flags;
- each worldspace emits an `ngio-task-grid` event with its centres, loaded
  cells, kept and omitted jobs, and parent-LAND jobs;
- `ngio_direct_task_grid_status` reports `applied`.

Without the option, behaviour is unchanged: every winning LAND job is
published. `uGridsToLoad` is fixed at 5, the value used in the reference
configuration.

## Consequences

Matching the engine's leaf set now depends on modelling NGIO, which is a
property of the user's pipeline, so the mode is opt-in. A cloned child job
takes its CELL flags and water from the child's own CELL when one exists, and
otherwise from the parent cell. This change removed the stable RiftenWorld
type-count differences (stable matches rose to 6,589 of 6,747). Where no child
CELL exists, the clone uses the child world's default water, following
UseWaterData, as the engine does (17 corpus leaves confirm it). Fixed Dimensions
worlds (`0x40`) load the square around `WCTR`, which removed 61 over-published
leaves. `--ngio-append-regenerations` is a separate opt-in. It repeats each
document once per generation, which only matters for byte comparison with
NGIO output, because the reader uses the first document. Plain
`--ngio-task-grid` still writes one document per leaf.
