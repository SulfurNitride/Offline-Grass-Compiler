# ADR-0017: Opt-in direct `BSModelDB::Demand` collision probe

- Status: Accepted
- Date: 2026-08-20

## Context

The bounded serialized collision catalog identifies reproducible stock inputs,
but it cannot establish how Skyrim links those records into native Havok
objects. A guessed loader hook, vtable cast, or allocation-adjacency heuristic
would not provide reliable conversion evidence. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares the production
`RE::BSModelDB::Demand` call and its runtime relocation pair
`RELOCATION_ID(74040,75782)`.

## Decision

Use an explicitly opt-in, development-only direct-loader probe as the next
runtime evidence boundary:

1. Require exactly one bounded, canonical relative `meshes/*.nif` input through
   `GRASS_ORACLE_COLLISION_MODEL`. Do not discover profiles, scan modlists, or
   accept absolute/traversal/control-byte paths.
2. Activate only with `GRASS_ORACLE_MODE=collision-loader`. At `kDataLoaded`,
   invoke the exact `BSModelDB::Demand` relocation with the pinned argument
   layout, retain the returned `NiPointer<NiNode>`, and defer capture by one
   game task.
3. Keep the returned graph unattached and unmodified. Do not install the
   ordinary grass instrumentation or fixture, execute Havok/MOPP queries,
   reconstruct triangles, or infer world/scene membership.
4. Traverse only within fixed graph/depth/count/byte bounds. Require declared
   runtime vtable identities before reading typed collision links, and emit an
   explicit unsupported or unreadable status when a type/link is not proven.
   Hash bounded opaque MOPP data rather than emitting its bytes.
5. Run through the isolated hash-verified runner with a fresh dedicated
   prefix/overlay per process. Verify source/overlay plugin and Address Library
   hashes, keep model paths and raw runtime logs under ignored private captures,
   and publish only aggregate fields and digests. The correspondence between a
   supplied model path and a private serialized selector-manifest member is an
   operator-controlled assertion, not a claim enforced by this generic runner.

The normal GrassOracle path and standalone offline compiler remain unchanged
when collision mode is absent.

## Consequences

This boundary makes direct production-loader reachability and repeatability
testable without claiming that the returned graph is link-complete. The
2026-08-20 captures reproducibly reached an unattached owner/body/root shape,
but the root reported `kMOPP` without matching the pinned concrete/base MOPP
vtable, so `unsupported-type` remains the correct result and no serialized to
native field mapping is promoted. Future work must establish the exact runtime
identity or post-processing boundary before adding compressed-mesh field
mapping. Scene attachment, MOPP execution, triangle reconstruction, collision
queries, and compiler integration remain separate decisions.

The direct call is a production entry point, not a hostile-race-proof or
post-load callback guarantee. The deferred task reduces ordinary incomplete
post-processing risk but does not prove every loader lifecycle condition. The
isolated runner's explicit executable/plugin/Address Library hashes and dedicated
prefix are required for repeatability; it must not touch the user's live
profiles or reserved large modlist target.

## Evidence

- `src/BSModelDBDemand.h:21-27` and `src/BSModelDBDemand.cpp:5-14` implement
  the pinned call boundary.
- `src/CollisionProbeContract.h:11-140` and
  `src/CollisionProbeContract.cpp:342-650` define bounded validation,
  normalization, digest, and redacted capture output.
- `src/CollisionProbe.cpp:39-843` implements deferred bounded traversal and
  fail-closed runtime type gates.
- `scripts/run-oracle-collision-isolated.sh:1-359` provides the dedicated
  isolated runner; `tools/summarize_collision_capture.py:1-389` compares
  exactly three normalized private captures.
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/B/BSModelDB.h:11-14` and `src/RE/B/BSModelDB.cpp:5-11`,
  supplies the declaration and relocation evidence.
