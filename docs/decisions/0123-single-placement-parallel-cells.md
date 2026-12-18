# ADR 0123: compute each cell's placement once, in parallel

Date: 2026-12-18. Status: accepted.

## Context

`offline_compile_plan --generate-grass` ran on one thread and placed every
cell's grass three times: in the plan loop, again in the assemble stage, and a
third time before writing, where it compared the result with the assemble
stage. Frostbound (190 plugins) took 23.7 s at 99% of one core on a 16-thread
machine.

A cell's placement depends only on its own inputs: the decoded LAND, any
planned Soul Cairn initialization, the effective grass links, the resolved
water and the compile settings. Its random generator is seeded from the cell
coordinates. The placement, assembly and encoding code holds no shared mutable
state.

## Decision

- **Plan stage:** without collision preflight, placement is deferred from the
  plan loop to a parallel pass over the jobs. That pass decodes the same LAND
  and applies the same Soul Cairn context.
- **Reuse:** the placement is kept for assembly. A UseLandData clone whose
  water is re-resolved for the child world drops the kept placement and is
  placed again.
- **Assemble stage:** assembly and encoding run in parallel, unless collision
  CGID assembly preflight is set. Event emission, counters and job status
  stay serial and in the original order.
- **Write stage:** publication writes the file assembled in the assemble
  stage. The writer's own checks (read back, decode, re-encode) are kept.
- **Simulated NGIO schedules:** each world's schedule is simulated in
  parallel.
- **`--threads N`:** sets the worker count. The default is one per hardware
  thread; 1 is serial.
- **`--self-check`:** restores the old recompute-and-compare behaviour in
  every stage.

## Consequences

**Confirmed:**
- Frostbound output is byte-identical to the verified candidate on all 7,371
  leaves. This holds for the default, `--threads 1` and `--self-check` runs.
- The NDJSON report is identical apart from timings.
- Vanilla five-master output is identical to the verified candidate on all
  7,610 leaves.

Frostbound takes 4.9 s at a peak of 2.0 GB (from 0.9 GB): the grass output is
held in memory until generation preflight passes, before anything is written.
Collision preflight paths keep their serial behaviour.
