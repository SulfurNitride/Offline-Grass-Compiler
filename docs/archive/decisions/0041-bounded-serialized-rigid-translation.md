# ADR-0041: Bounded serialized rigid translation source

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0040 required a Demand-surviving capsule whose serialized rigid and
composed owner transforms predict different native output. A five-master
catalog ranking selected a stock identity-rotation capsule with nonzero
translation. Schema 14 binds its exact local-ray classes after one rejected
preflight and retains three agreeing isolated processes.

The fixture's native motion translation equals serialized rigid translation
directly on all XYZ components. For Y, component-wise binary32 multiplication
of runtime owner-world translation `0x43BF0023` by captured world scale
`0x3C6A161E` yields `0x40AEA6A0`, while both serialized rigid and native motion
Y are `0x40AEA6A1`. This one-ULP discriminator rejects the previously viable
owner-times-captured-scale arithmetic for that component. Z remains
observationally equal under both candidates.

## Decision

Use exact serialized rigid translation XYZ as the source in the isolated
zero-XYZ-quaternion capsule placement candidate. Treat direct copying as
Confirmed for the bounded translated capsule corpus and the owner/world-scale
alternative as disproven for general component-wise binary32 use.

ADR-0042 later replaces the candidate's correlated quaternion input with
causal owner-world rotation while leaving this translation decision intact.

Do not promote general rotation, quaternion normalization/matrix arithmetic,
owner/reference/CELL composition, or scene membership. Keep placement and ray
candidates isolated from the production provider, compile plan, and CGID
generator until the remaining domains are separately established.

## Consequences

- ADR-0040 is superseded for bounded capsule translation. ADR-0042 later
  resolves its bounded rotation-source ambiguity.
- Two nonzero-translation, zero-XYZ serialized quaternion fixtures now match
  the standalone placement candidate exactly.
- The controlled local-ray corpus expands from 27 to 36 exact outcomes.
- General nonidentity owner conversion, rotated/scaled bodies, owner/reference/CELL
  composition, attachment, filters/materials, broadphase, ordering, scene
  membership, and NGIO-equivalent queries remain unsupported.
