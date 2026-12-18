# ADR-0074: Keep historical schema 22 separate from the controlled trace schema 23

## Status

Accepted for the controlled trace experiment boundary. The exact-three
typed-phase trace set and pine05 control are now recorded in F-244; this ADR
does not promote general conversion or production behavior.

## Decision

Collision evidence schema 22 is frozen. It remains the grammar for the
retained SetRotation exact-four evidence and its historical plugin/validator
pins. The trace-discriminator marker was not part of that record and must not
be retrofitted into it.

The rebuilt current emitter uses schema 23. Schema-23 controlled trace records
carry the fixed trace-positive owner-matrix marker; the fresh stock pine05
control also uses schema 23 and must prove complete absence of that group.
Readers accept schema 22 only without the new marker and accept schema 23 only
with the current field contract. No mixed-version evidence is admitted.

The failed original, `retry-*`, and `post-staging-*` role names are retained
historical evidence and are excluded from new admission. After the first
post-staging role became retained failure evidence, the analyzer's current
closed names became `20260826-owner-rotation-trace-typed-phase-01`, `-02`,
`-03`, and
`20260826-owner-rotation-trace-typed-phase-pine05-control-01`, in exact
sequence. This identity migration does not alter schema or emitter semantics.

## Evidence

The C++ emitter and contract tests use `kCaptureSchemaVersion=23`, with an
explicit `kLegacyCaptureSchemaVersion=22`. The Python summarizer, held capture
validator, and trace analyzer enforce the same split. The retained schema-22
validator remains reproducible at normalized digest
`4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154`.

## Boundary

The schema split proves only contract compatibility and privacy-safe field
versioning. It does not prove native owner-matrix conversion, source
ownership, hkpMotion semantics, collision behavior, or production equivalence.

The first authorized schema-23 controlled trace attempt ended with bounded
outer status 125 and `body=125/cleanup=0/retention=0`, reason
`launch-failed`. It produced no admitted trace record; no retry or later
control run was made. This does not establish a native cause or candidate
result. The later controlled-model staging-only run is recorded in F-243 and
did not launch the game. F-244 subsequently records three successful
typed-phase controlled traces plus the stock control. The bounded analyzer
selected `reciprocal-trace-positive` (12/12 quaternion and 27/27 motion lanes)
over `divide-by-rounded-scale-trace` (9/12 and 15/27). This confirms only the
pinned runtime/plugin and one public trace-positive matrix; general matrix
branches, native ownership/composition, collision, CGID, and production
equivalence remain Unknown/refused.
