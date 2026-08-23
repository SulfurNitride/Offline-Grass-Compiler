# ADR-0019: Keep CMSD-local geometry separate from native collision semantics

- Status: accepted for the offline decoder milestone
- Date: 2026-08-20

## Decision

The offline core may expose a bounded, deterministic decoder from parsed
`bhkCompressedMeshShapeData` arrays to normalized local-space
`CollisionTriangle` values. That decoder is a parser-neutral adapter and must
remain separate from asset-provider wiring, native Havok conversion, world
transforms, MOPP execution, scene attachment, and collision queries until each
boundary has independent evidence.

The decoder accepts only the pinned PyNifly/tool-convention no-transform and
unlinked-reference values (`0xFFFF`) and rejects other chunk transforms or
references explicitly. This does not claim that the native loader gives either
value the same meaning. It uses a caller-supplied stable body identity,
deterministic source order, aggregate input-element/byte caps before deep
scans, all-or-nothing preflight, checked resource limits, and the existing
normalized triangle validator. It must not silently discard degenerate,
malformed, or linked geometry.

Revision 2026-08-23: ADR-0028 supersedes only the blanket non-sentinel
transform rejection. Valid transform-table indices may now enter a separately
named project-normalized quaternion/translation diagnostic. Invalid indices,
zero/non-finite transforms, and all non-sentinel chunk references still fail
closed. Native transform conversion remains outside this ADR.

## Rationale

Pinned clean-room source facts establish local quantization, strip winding,
flat remainder handling, and chunk vertex-base ordering, but do not establish
Skyrim's runtime scaling, rigid-body units, native shape keys, materials,
filters, MOPP behavior, world composition, or query order. Keeping this API
local prevents a successful format decode from being mistaken for native
collision accuracy.

## Consequences

The compiler and CLI do not consume this result yet. A later provider may use
it only after independently resolving the unsupported transform/native
semantics and attaching explicit policy for every remaining blocker. Existing
collision-chain semantic blockers remain truthful; this ADR narrows the local
geometry result rather than clearing them.
