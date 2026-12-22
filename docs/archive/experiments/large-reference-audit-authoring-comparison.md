# Experiment: large-reference authoring comparison (synthetic only)

## Question

Can serialized RNAM occurrences be compared deterministically with final
winning REFR/direct-CELL metadata without claiming the native RNAM merge?

## Method

Project-authored synthetic winning records, occurrence rows, placed entries,
and physical buckets are passed to `BuildLargeReferenceAuditIndex`. Tests keep
source occurrence order, exercise same-definition and cross-definition pair
groups, direct-CELL/moved-position comparisons, missing/deleted/type-invalid
targets, groups 8/9/10/unknown, raw/effective blockers, negative floor
boundaries, and caller limits. The private CLI serializer is tested as numeric
JSONL; no game or mod assets are used.

Implementation: `offline/include/ogc/LargeReferenceAudit.h:1-370`,
`offline/src/LargeReferenceAudit.cpp:245-1144`, with bounded JSONL at
`offline/include/ogc/LargeReferenceAuditJson.h:1-48` and
`offline/src/LargeReferenceAuditJson.cpp:1-172`.

## Result

**Confirmed:** rows are retained one-for-one in occurrence order; only live
resolved pairs receive groups; duplicate and coordinate/state facts remain
independent; and every row retains runtime/native unknown bits. A
`uniqueAuthoringMatch` is never a scene-membership result.

Focused synthetic coverage: `offline/tests/LargeReferenceAuditTests.cpp:1-551`.
CLI parser/help/version coverage:
`offline/tests/LoadOrderScanCliTests.cpp:1-115`.

The correction fixtures prove that both independently non-live targets retain
both status flags, that a second live WRLD identity mismatch blocks the local
label even when direct and physical worldspaces agree with each other, and
that a narrow JSON byte limit fails without a partial document. The retained
and scratch storage reports cover vector capacities; allocator bookkeeping,
stack use, and concurrent filesystem namespace mutation remain outside scope.

## Non-claims

This experiment does not observe Skyrim's TESWorldSpace maps, native merge
precedence, attach timing, reverse-map ordering, parent-worldspace inheritance,
enable-state runtime, neighborhood behavior, Havok/MOPP, or collision query
results. Those behaviors remain **Unknown** and require a separately designed,
read-only native experiment.
