# Immutable physical-reference authoring index

- Status: implemented and **Confirmed** by project-authored synthetic tests
- Version: `OfflineGrassCore 0.2.1`
- Runtime launch: none
- Scene-ready claim: none

## Purpose and boundary

`PhysicalReferenceIndex` is the first compact immutable join between live CELL
records and the complete winning REFR/ACHR inventory. It records only authoring
facts that the inputs prove: exact CELL identity and a decoded winning
reference's direct CELL declaration. It does not infer runtime CELL attachment,
enabled state, large-reference merging, collision-body creation, or Havok query
membership.

Construction consumes caller-supplied plugin byte spans, matching
`PluginIndex` values, a `FormIdResolver`, its bound `WinningRecordIndex`, the
complete `PlacedReferenceInventory`, and optionally a read-only
`EnableStateAuthoringGraph`. It performs no profile discovery, asset lookup,
RNAM merge, game launch, or CompilePlan integration.

## Snapshot and inventory guards

The following behavior is **Confirmed** by implementation and focused tests:

- plugin bytes, plugin indexes, and resolver plugin counts must agree;
- the winner index must carry the same nonempty normalized snapshot descriptor
  as the resolver;
- dense winner identities must fit the 32-bit `WinningRecordId` domain;
- the inventory entry count must exactly equal all winning REFR/ACHR records,
  including deleted winners;
- every winning reference must appear exactly once with matching FormKey,
  dense ID, source plugin, source record, type, and deletion state;
- deleted winners must be represented by tombstones and never become rows; and
- an optional enable graph must describe the exact same decoded inventory nodes
  and source provenance.

An active decoded row is admitted only after its raw and normalized WRLD, CELL,
and NAME links agree under the supplied resolver. The decoded type, flags,
physical group provenance, finite transform, declared scale, and initial-state
bits must agree with the source `PluginRecord`. The resolved NAME winner must
be live, match the inventory's type, and pass the shared
`IsValidPlacedReferenceBaseType` predicate derived from the pinned xEdit base
set. A forged `decoded` status therefore cannot bypass the existing REFR/ACHR
schema gate.

## CELL identities and lookup

Every live winning CELL receives a bucket keyed by its dense CELL identity and,
when applicable, dense WRLD identity and signed XCLC pair. CELL payloads are
decoded from their winning source bytes. DATA must occur exactly once; XCLC and
XCLW may occur at most once. Interior cells must have neither worldspace nor
coordinates. Exterior cells must have both. Invalid combinations and malformed
payloads retain a bucket with `malformedCell` rather than becoming silently
usable.

Valid exterior coordinate tuples are sorted by `(worldspace, x, y)`. Every
CELL participating in a duplicate tuple receives `ambiguousCoordinates`.
`LookupCell` first resolves the dense CELL bucket and then requires the supplied
optional WRLD and coordinate identities to match exactly, returning `found`,
`missingCell`, or `identityMismatch`. Coordinates alone are never treated as a
globally unique CELL identity.

`CellCount` plus checked `CellAt` provide deterministic dense-winner-order
iteration over the same immutable views for diagnostic inventory and progress.
This does not add coordinate-only lookup or relax any identity check.

## Compact direct-reference rows

Each admitted declaration is exactly 44 bytes:

| Field | Bytes |
|---|---:|
| Dense reference and base IDs | 8 |
| Position and radian rotation | 24 |
| Declared scale and raw record flags | 8 |
| Child group, compact kind, XESP-present, initially-disabled | 4 |

The size is compile-time asserted. Rows are sorted by bucket and dense reference
ID, so caller inventory order cannot change the immutable per-CELL result.
Returned row spans remain owned by the index. Storage reporting includes exact
row/bucket counts, element widths, vector capacities, dense lookup storage, and
their total estimated owned bytes.

## Fail-closed blockers

Blockers are status, not inferred scene decisions:

| Blocker | Meaning |
|---|---|
| `malformedCell` | Winning CELL identity or singleton payload fields are invalid. |
| `ambiguousCoordinates` | More than one live CELL claims the same WRLD/XCLC tuple. |
| `incompleteDirectInventory` | A winning reference cannot safely become a compact direct row. |
| `persistentAttachmentUnknown` | Group 8 is preserved, but runtime persistent attachment is not proven. |
| `visibleDistantAttachmentUnknown` | Group 10 is preserved, but visible-distant attachment is not proven. |
| `enableStateRuntimeUnknown` | XESP or initial-disable authoring state requires runtime evaluation. |
| `largeReferenceMergeUnknown` | No proven runtime-equivalent RNAM merge was supplied. |
| `unsupportedChildGroup` | A direct declaration has group provenance outside the known 8/9/10 groups; the row is retained for downstream explicit classification. |

A nondecoded or rejected reference with a trustworthy live CELL owner adds
`incompleteDirectInventory` only to that bucket. If no owner can be established,
the same blocker becomes global and is ORed into every returned bucket view.
Group-8, group-10, and previously unknown child-group declarations remain rows
but block their CELL; XESP and
initial-disable declarations likewise remain rows without an enable-state
decision.

This first slice consumes no RNAM API. Every bucket retaining exterior WRLD and
XCLC identity unconditionally receives `largeReferenceMergeUnknown`; there is
no Boolean escape hatch. Only a future typed input proving the still-unknown
runtime-equivalent large-reference merge may remove that blocker.

## Evidence and validation

The public layout and blocker API are in
`offline/include/ogc/PhysicalReferenceIndex.h:16-174`. Snapshot, CELL,
inventory, link, base-type, blocker, deterministic compaction, and exact lookup
logic are in `offline/src/PhysicalReferenceIndex.cpp:64-677`. The centralized
base-type predicate is declared at
`offline/include/ogc/PlacedReferenceRecords.h:132-136` and implemented at
`offline/src/PlacedReferenceRecords.cpp:136-143`.

Project-authored tests in
`offline/tests/PhysicalReferenceIndexTests.cpp:195-512` cover direct rows,
permuted input order, exact lookup identities, storage reporting, malformed and
duplicate-coordinate CELLs, local/global failures, deleted tombstones, optional
graph mismatch, omitted and duplicate inventory IDs, nonfinite transforms, and
forged invalid base types, plus bounded deterministic CELL iteration. The exact
four-job build succeeded and all 11 CTest
targets passed. No stock plugin, BSA, NIF, profile, prefix, private capture, or
Skyrim process was read for this implementation validation.

## Stock diagnostic integration

**Confirmed for the explicit Skyrim.esm-plus-Update.esm snapshot:** the
read-only `offline_load_order_scan` diagnostic built the complete enable graph
and physical index without a constructor error. It reported 17,682 live CELL
buckets: 621 interior, 17,061 exterior, zero malformed, and 68 participating in
duplicate `(WRLD,x,y)` identities.

Of 713,023 winning REFR/ACHR entries, 712,929 decoded declarations became
44-byte direct rows and 93 deleted winners remained excluded tombstones. The
one official nondecoded invalid-base entry retained its trustworthy CELL owner,
so it produced one local incomplete blocker and no global blocker. Decoded rows
comprised 41,449 group-8 and 671,480 group-9 declarations; group 10 remained
zero. All 23,268 XESP and 4,074 initial-disable declarations remained explicit
runtime-state blockers. Every one of the 17,061 exterior buckets retained
`largeReferenceMergeUnknown`.

Counting effective per-CELL masks, 17,644 buckets were blocked: one by
incomplete direct inventory, 618 by persistent attachment, none by visible-
distant attachment, 935 by enable-state uncertainty, and all 17,061 exteriors
by unknown RNAM merge. These categories overlap. The remaining 38 interior
buckets have no blocker represented by this authoring index, but still do not
have decoded collision bodies or a scene-ready claim.

The persistent index storage report was 35,596,656 bytes: 707,280 bucket bytes,
31,368,876 direct-row bytes, and 3,520,500 dense-lookup bytes. These are exact
capacity-based values for this run, not a scene or general memory bound.

## Remaining boundary

This index is not a `GrassSceneQuery` implementation. Runtime-equivalent RNAM
merge/filter/attachment, persistent and visible-distant attachment, XESP state
propagation, active CELL ownership, NIF collision graphs, body transforms and
filters, and Havok query ordering remain separate fail-closed prerequisites.
