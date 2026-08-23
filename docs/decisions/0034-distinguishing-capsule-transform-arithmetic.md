# ADR-0034: Distinguishing capsule-transform arithmetic boundary

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0033 established exact capsule AABB outputs for two fixtures, but their
captured rigid-motion values did not distinguish every binary32 addition
association. Promoting one arithmetic order from those values would have
silently converted an underdetermined observation into an accuracy claim.

## Decision

Schema 8 may pass one fixed project-owned orthonormal `hkTransform` with
nonzero translation to the already identity-gated const
`hkpCapsuleShape::GetAabbImpl`. The exact nine rotation and three translation
bits are part of the capture contract. The shape and body remain unattached and
unmodified; tolerance is positive zero; output starts as NaN; only declared
finite, non-inverted XYZ bounds are retained.

The private summarizer exhaustively evaluates the 15 commutative binary
addition trees over translation and three separately rounded binary32
products. It reports every tree matching each exact-three fixture group.
Cross-fixture intersection may promote an association only within this named
candidate family. Fused multiply-add behavior is outside that family and must
remain explicit unless separately distinguished.

## Consequences

- At least two distinct capsule fixtures and three fresh processes per fixture
  are required for the association result.
- The unique cross-fixture result is
  `(translation + product2) + (product0 + product1)` within the enumerated
  separate-rounded-multiply/add family.
- The result does not authorize construction of the forward-declared local ray
  input/output types, body attachment, world queries, filtering, reference
  placement, world-scale conversion, or contact/result-order claims.
- Raw captures remain ignored under `captures/private/`; no proprietary bytes
  or private runtime records are tracked.
