# ADR-0043: Exact positive-Z quarter-turn capsule placement

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0042 establishes owner-world rotation as causal for the bounded capsule
while supporting only identity. The pinned CommonLibSSE-NG declarations expose
Ni row-major and Havok padded-column layouts but no Skyrim loader conversion
implementation. General arithmetic therefore cannot be inferred from layout.

A private controlled derivative changes only pine05's owner Ni rotation to an
exact positive-Z quarter turn. Three isolated native processes agree. Skyrim
preserves the owner matrix but produces quaternion components
`0x3F3504F3` and a motion matrix with `0x33800000` diagonal residuals and
one-ULP-below-unit off-diagonals. Direct matrix copying is false for this input.

## Decision

Extend the isolated `NativeCapsulePlacement` contract with one exact lookup:
accept the exact row-major positive-Z quarter-turn owner matrix and emit its
exact captured native motion-column bits. Continue accepting exact identity
through its separate exact lookup. Continue copying serialized rigid
translation and preserving local capsule fields.

Reject negative-Z quarter turns, other signed permutations, and every other
owner matrix. Do not interpolate, normalize, or apply an inferred general
conversion. Do not connect this candidate to the collision catalog, provider,
compile plan, or CGID generator.

## Consequences

- One nonidentity capsule placement is now bit-exact and regression tested.
- The result proves that layout transposition/copying is insufficient, but it
  does not identify Skyrim's general quaternion/matrix operation sequence.
- Further controlled rotations or a pinned conversion implementation are
  required before broadening the accepted domain.
- Nested owner composition, reference/CELL transforms, attachment, filters,
  scene membership, query ordering, and NGIO equivalence remain unsupported.
