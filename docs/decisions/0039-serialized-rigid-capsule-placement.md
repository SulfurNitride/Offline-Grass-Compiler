# ADR-0039: Serialized rigid capsule placement source

- Status: Superseded by ADR-0040
- Date: 2026-08-23

## Context

This decision selected one side of a correlation that schema 13 later showed
was still unresolved. ADR-0040 supersedes that source selection while retaining
the isolated identity-quaternion candidate as a bounded regression artifact.

Schema 11 established exact native capsule fields, motion translation, motion
rotation, and local-ray results for a translated DLC1 capsule. Its owner
translation multiplied by captured Havok world scale produced the exact native
motion-translation bits, so ADR-0038 initially selected that arithmetic as a
bounded placement source.

The parser already retained a separate serialized rigid-body translation and
quaternion. Private selector manifest schema 3 exposed their exact component
bits without publishing asset bytes. A fresh five-master run validated every
emitted transform row. For the translated fixture, serialized rigid translation
equals native motion translation directly and bit-for-bit. The serialized rigid
quaternion has exact zero XYZ and positive W, while native motion rotation is
exact identity. The owner arithmetic equality is therefore correlated but does
not establish that the loader derives motion placement from the owner node.

## Decision

Select the serialized rigid-body transform as the only confirmed source for
the bounded capsule placement candidate. Copy serialized rigid translation XYZ
directly. Accept a serialized quaternion only when XYZ have the fixture's
exact positive-zero bits and W is finite and positive; emit exact identity
rotation for that observed domain. Reject every other XYZ representation and
every nonpositive W as unsupported rather than approximating conversion.

Keep the candidate isolated from the asset catalog, collision scene provider,
compile plan, and CGID generator. Do not compose owner, parent, reference, or
CELL transforms until separate evidence establishes their roles.

## Consequences

- ADR-0038 is superseded as a source-selection decision. Its exact arithmetic
  observation remains documented as correlation.
- One translated, zero-XYZ/positive-W serialized rigid transform is covered by
  exact private native evidence and standalone regression bits.
- The nontrivial pine serialized quaternions are an immediate distinguishing
  target for exact native quaternion-to-motion-matrix capture and arithmetic.
- General quaternion conversion, sign/normalization policy, owner/reference
  composition, attachment, filters/materials, broadphase, ordering, scene
  membership, and NGIO-equivalent queries remain unsupported.
