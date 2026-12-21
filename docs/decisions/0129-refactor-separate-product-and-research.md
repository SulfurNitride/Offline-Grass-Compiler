# ADR 0129: separate the product from the research, behind an output lock

Date: 2026-12-21. Status: accepted (the user agreed the direction after
v1.2.0; the open questions are listed in the plan).

## Context

After v1.2.0, about 42,000 of the repository's 327,000 tracked lines ship:
the compiler linked into `offline_compile_plan` and the MO2 plugin
(**Confirmed:** linker map of the compiler, 2026-12-21). The rest is the
research that made byte-exact output possible: the GrassOracle SKSE
plugin and its harness, research-only C++ in the compiler's library,
probes, benchmarks, research flags and 52 `OGC_*` environment switches.
It is mixed into the product's folders. The compiler's sources sit in one
flat folder, and `CompilePlan.cpp`'s `main` is 4,815 lines long. The next
work (seasons, other games) needs a product that is easy to read and
change.

## Decision

- Move research out of the product's folders into `research/`, keeping it
  buildable, instead of deleting it. Seasons and other games will need the
  in-game oracle again.
- Rename `offline/` to `compiler/` and group its sources by job.
- Remove research-only flags and switches from the shipped compiler, and
  split the oversized units.
- Lock the output: every refactor commit must reproduce the fingerprints
  in `scripts/hash-lock.tsv` (all four modes on three load orders, on Linux
  and on the Windows build under Wine). A refactor step never changes
  output.

The steps, inventory and verification are in
[the refactor plan](../REFACTOR_PLAN.md).

## Consequences

- Research tools and tests build from their own CMake projects that link
  the compiler's core library. The product's `ctest` contains product
  tests only.
- Historical docs keep their old file paths, as evidence pinned to those
  paths. The CHANGELOG maps old paths to new ones.
- Any output change found necessary during the refactor is a separate,
  documented change outside the refactor, never folded into a move.
