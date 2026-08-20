# ADR-0003: Direct engine oracle, offline product

- Status: Accepted
- Date: 2026-08-16

## Context

NGIO source identifies the engine seams used to resolve an exterior CELL and
submit its center for grass generation. Loading NGIO's installed DLL can validate
that interpretation, but its whole-world scheduler, cache patches, configuration,
and progress state add variables unrelated to a single controlled fixture. The
final product must also work without NGIO and without launching Skyrim.

## Decision

GrassOracle will invoke the audited native seams directly for small,
explicitly selected development fixtures. NGIO binaries may be used only for
separately labeled comparative experiments and are not part of the active oracle
harness. Runtime captures define behavioral tests and evidence; they do not
supply code or a runtime backend for the shipping compiler.

The active Linux harness will use a project-private Proton prefix and headless
Gamescope session. It will recreate its private grass-output directory before
each run and will never use the user's Steam/Fluorine Skyrim prefix.

## Consequences

- A controlled cell can be captured without running NGIO's world scheduler.
- Engine-oracle development still temporarily requires Skyrim, SKSE, Address
  Library, Proton, and Gamescope.
- The final compiler must independently parse plugins/assets, reproduce placement
  and collision behavior, and write compatible cache files.
- Observations derived from NGIO source must remain pinned and labeled; the local
  `1.6.3` binary and pinned `1.6.8` source cannot be treated as identical builds.
- Supporting additional Skyrim runtimes requires separate signatures and evidence.
