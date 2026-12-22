# ADR-0042: Bounded mixed capsule transform sources

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0041 selected direct serialized rigid translation with a one-ULP native
discriminator, but capsule rotation source remained ambiguous. Stock assets
encode nearly equivalent owner matrices and rigid quaternions, so correlation
could not select causality.

Two private controlled derivatives of one exact stock capsule change only one
source at a time. Replacing the serialized rigid quaternion with identity
leaves every captured native output unchanged across three processes.
Replacing the owner Ni rotation with identity while retaining the original
rotated rigid quaternion makes the runtime owner rotation, both native swept
quaternions, and the native motion matrix exact identity across three more
processes.

## Decision

Treat runtime owner-world rotation as the capsule motion-rotation source and
serialized rigid translation as the motion-translation source within the
bounded established corpus.

Revise the isolated placement candidate to accept owner-world rotation instead
of serialized rigid quaternion. Support exact identity owner rotation only,
copy serialized rigid translation XYZ directly, preserve local capsule fields,
and fail closed on every nonidentity owner rotation. Do not connect the
candidate to catalog, provider, compile-plan, or CGID generation paths.

## Consequences

- ADR-0040's transform-source ambiguity is superseded; ADR-0041 remains the
  translation decision and this ADR supplies the complementary rotation rule.
- Serialized rigid quaternion is no longer a placement-candidate input. The
  controlled result does not imply that malformed rigid-body records load.
- General Ni serialized-to-runtime rotation conversion, nonidentity and nested
  owner composition, reference/CELL transforms, attachment, filters/materials,
  broadphase, ordering, scene membership, and NGIO-equivalent queries remain
  unsupported.
