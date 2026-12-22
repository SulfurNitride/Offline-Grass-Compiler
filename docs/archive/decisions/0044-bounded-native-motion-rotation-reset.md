# ADR-0044: Bounded native motion-rotation reset

- Status: Accepted
- Date: 2026-08-23

## Context

F-129 found that a straightforward scalar binary32 quaternion-to-matrix
expression misses three pine04 diagonals. F-132 confirms nonzero residuals for
an exact positive-Z quarter turn, but neither result distinguishes a separate
loader matrix from native quaternion conversion.

Pinned CommonLibSSE-NG declares `hkpMotion::SetRotation` at vtable slot `0x0D`
and the complete motion-state layout. The selected pine04 body is already
confirmed exact and unattached, allowing a bounded reversible rotation reset
without querying or mutating a world.

## Decision

For schema 15, only the exact pine04 fixture may resolve the checked executable
slot, force identity, and reapply its original captured quaternion. Retain both
states and fail closed on changed translation, attachment, shape identity, or
restored quaternion bits. Require all reset fields absent and zero elsewhere.

Treat exact restoration of the original matrix as evidence that native
`SetRotation` reproduces loader motion output. Do not infer or implement a
general arithmetic sequence until the target's SIMD behavior is independently
established. Keep the probe out of offline catalog, provider, compile-plan, and
CGID paths.

## Consequences

- A separate loader-only pine04 matrix is ruled out.
- The remaining arithmetic target is narrowed to native quaternion-to-matrix
  conversion, while the matrix-to-quaternion trace candidate remains
  diagnostic rather than promoted.
- The runtime probe remains development-only and mutates only one verified
  unattached object inside a disposable process.
