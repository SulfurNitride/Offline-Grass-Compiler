# ADR-0029: Compact reference-placement summaries

Date: 2026-08-23

## Status

Accepted for the bounded normalized reference-placement diagnostic.

## Context

The first controlled stock run after ADR-0028 reached 712,929 reference rows
but failed transactionally near the end because each row owned a repeated
`std::string` error. Raising the 16 MiB string cap or dropping non-ready rows
would hide the measured workload instead of correcting its representation.
Ready rows also retained a separately allocated 64-character hexadecimal
geometry digest even though SHA-256 has a fixed binary size.

## Decision

- A summary row stores one finite
  `NifCollisionReferencePlacementSummaryError` code. A total mapping restores
  the existing exact human-readable JSON text. An unrecognized per-placement
  message is a structural `invalidInput`, not a silently discarded detail.
- A ready row stores SHA-256 as an optional fixed 32-byte array. The serializer
  emits the same lowercase 64-character hexadecimal JSON value. Malformed
  internal digest text fails the index build transactionally.
- The repeated convention is emitted from the public constant instead of being
  retained in every row.
- Fixed diagnostics and digests are included in `rowBytes`; placement-summary
  `stringBytes` and `digestBytes` are therefore exactly zero. The existing
  reference, work, retained-byte, and JSON logical-byte caps are not raised.
- Every physical authoring row remains present and in canonical CELL/reference
  order. Semantic failures remain rows; structural and resource failures still
  publish nothing.

## Consequences

On the current GNU/Linux build the row size falls from 272 to 216 bytes. For
712,929 stock rows, fixed row capacity falls from 193,916,688 to 153,992,664
bytes, a reduction of 39,924,024 bytes before eliminated per-row allocations.

Two controlled stock runs completed and produced byte-identical 712,929-line,
531,567,023-byte private JSONL with SHA-256
`53bf7f320c02c0d4af1548eeb33700f9b593704aa3510fde68a9feb08d8fb310`.
The output contains 634 normalized-reference-space-ready rows and 143,971
transformed triangles. This confirms project diagnostic behavior only. It does
not promote native scene membership, collision queries, or CGID decisions.

The private JSON is only 5,303,889 bytes below its unchanged 512 MiB logical
cap. Full compiler integration must consume compact in-memory rows by cell; it
must not require this corpus-wide diagnostic serialization. A larger or more
verbose private diagnostic may still fail closed at that explicit cap.

## Evidence

- Implementation: `offline/include/ogc/NifCollisionReferencePlacement.h`,
  `offline/src/NifCollisionReferencePlacement.cpp`, and
  `offline/src/NifCollisionReferencePlacementJson.cpp`.
- Synthetic coverage:
  `offline/tests/NifCollisionReferencePlacementTests.cpp` and
  `offline/tests/CollisionAuthoringInventoryTests.cpp`.
- Controlled stock result and validation commands are recorded in
  `docs/build-report.md` and `docs/RESEARCH_LOG.md`.
