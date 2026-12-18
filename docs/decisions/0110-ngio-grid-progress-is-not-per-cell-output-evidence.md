# ADR-0110: NGIO grid progress is not per-cell output evidence

- Status: Accepted for native evidence design
- Date: 2026-09-12

## Context

At NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:479-497` enqueues coordinates in a 129-by-129
worldspace grid, skipping those already in its progress file. The world task
selects one pending coordinate, calls that cell task's `RunOne`, and, when it
succeeds, removes and records progress for every pending coordinate in the
configured `uGrids` neighborhood (`src/GidFileCache.cpp:515-590`). It does
not call each neighbor's `RunOne` in that success branch. The selected cell
task looks up one loaded CELL by worldspace and coordinates and calls engine
ID `40744` with that CELL (`src/GidFileCache.cpp:633-650,657-737`). This
source file has local SHA-256
`966be2c6b9fe831c93a854d25c9952b9ad773ac4f0709cf1452cb96a94f1e8d2`.

**Confirmed (source):** a coordinate can receive a progress entry as a
neighbor of a selected task without its own NGIO `Process()` invocation.
The source does not establish whether engine ID `40744` writes one, several,
or no CGIDs for that neighborhood. Native empty-cell publication and active
LAND association remain **Unknown**.

## Decision

Native evidence contracts for CGID output and LAND association distinguish
five events: coordinate queued, coordinate selected for NGIO `Process`,
engine generation call, per-leaf save-call entry/return, and final leaf bytes.
A progress-file entry alone proves only scheduler bookkeeping. It must not be
used as proof that the native writer ran for that coordinate or that a cache
file was published.

For an empty-cell discriminator, record the configured `uGrids`, selected
task coordinates, positive-control completion, save-call branch and pathname,
and final file state in a fresh private root. For a duplicate-LAND
discriminator, bind the loaded CELL's `cellLand` identity to the actual
generation call or save event for that coordinate. Require repeat captures
under the same exact runtime and load order. Store game-derived captures only
under ignored `captures/private/`.

## Consequences

The existing offline logical and CGID corpus counts remain valid for the
project's own planner and writer. They are not reclassified as native writer
evidence. Progress-only native captures are insufficient to promote the
four-byte empty policy, select a LAND for the two five-master destination
collisions, or open production cache publication. The
[empty-cell experiment](../experiments/cgid-empty-cell-publication.md),
[no-LAND experiment](../experiments/cgid-no-land-cell-publication.md), and
[five-master collision experiment](../experiments/five-master-land-destination-collisions.md)
apply this distinction.
