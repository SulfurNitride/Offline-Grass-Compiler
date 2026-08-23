# ADR-0049: Keep the helper observer isolated until transactional proof

Date: 2026-08-23

Status: Accepted for development work only

## Decision

Schema 20 may retain bounded helper entry/exit fields, but no ABI, arithmetic
routine, provider, collision path, or CGID behavior is promoted. The generated
context-cave observer is not runtime-admitted: its shared install gate returns
`unwind-metadata-unproven` before cave allocation, quiescence, patching,
callback publication, or sampling because the RSP-changing/nested-call frame
has no proven unwind metadata. The bounded disp32-only relocation rule remains
synthetic groundwork in ADR-0050. A replacement owner-thread
hardware-breakpoint/VEH observer is specified, but not implemented, in
ADR-0052.

## Rationale

Through-path matrix output does not establish helper register ownership. A
failed hook installation or restore is not evidence, and a live cave must not
retain a stack callback pointer. Public schema therefore records only bounded
normalized roles and numeric bits; raw contexts and code windows remain
private. Exact-three runtime agreement is necessary but insufficient for
arithmetic promotion without independently decisive ownership and candidate
separation.

## Current status

**Confirmed:** schema/contract parity, focused malformed-field gates, and the
pre-mutation admission rejection. The pinned helper entry has a RIP-relative
displaced instruction and the post-call site has a safe 7-byte boundary, but
the relocation proof is synthetic only. **Unknown:** accepted runtime captures,
ABI ownership, arithmetic attribution, and the replacement VEH/controller
protocol. Do not launch exact-three capture or weaken the admission gate.

Implementation references: `src/CollisionProbe.cpp:77-88,3038-3050,3791-3867`,
`src/RestorableContextHook.h:239-259,422-474`,
`src/RestorableContextHook.cpp:445-466,538-618,715-1092,1661-1691`,
`src/CollisionProbeContract.h:424-456`,
`src/CollisionProbeContract.cpp:632-975`,
`tools/summarize_collision_capture.py:647-748`, and
`tests/CollisionProbeContractTests.cpp:398-458`.
