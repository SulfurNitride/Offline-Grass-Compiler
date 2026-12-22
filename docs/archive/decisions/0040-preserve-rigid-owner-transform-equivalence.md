# ADR-0040: Preserve rigid/owner transform equivalence as unresolved

- Status: Superseded by ADR-0041 and ADR-0042
- Date: 2026-08-23

## Context

Schema 14 later found the required one-ULP translation discriminator, and a
complementary controlled-asset pair selected owner rotation causally. ADR-0041
supersedes this decision for bounded translation; ADR-0042 supersedes it for
bounded rotation while preserving unresolved conversion/composition arithmetic.

ADR-0039 selected the serialized rigid-body transform after one translated
fixture showed exact serialized/native motion-translation equality. The same
fixture's composed owner translation times the native world scale also yielded
the exact value, so source causality was not actually distinguished.

Schemas 12 and 13 directly captured both declared swept-transform quaternions.
Exact-three groups for two pines, the translated branch, and a multi-node pond-
fish capsule show identical quaternion0/quaternion1 values within each fixture.
The pond-fish serialized rigid quaternion rounds from components one ULP below
half to exact signed halves natively, while its composed owner-world rotation,
after the declared row/column layout transpose, also equals the native motion
matrix exactly. Its serialized rigid translation equals native motion
translation directly, while composed owner-world translation times captured
world scale yields those same bits. Both candidate sources therefore remain
observationally equivalent on the controlled corpus.

## Decision

Do not select serialized rigid fields or composed owner transforms as the
general native placement source. Retain both exact serialized inputs and their
path provenance. Keep the existing identity-quaternion placement candidate
isolated and explicitly fixture-bounded; do not wire either transform path to
the scene provider, compile plan, or CGID generator.

Require a source-divergent fixture or controlled asset before promoting general
placement. It must make the composed owner transform and serialized rigid
transform predict different native rotation or translation, survive Demand,
and repeat exactly in three isolated processes. Separately, resolve the three
remaining pine04 diagonal-bit discrepancies before claiming exact general
native quaternion-to-matrix arithmetic.

## Consequences

- ADR-0039 is superseded as a general source-selection decision.
- Exact native quaternion intermediates and one multi-node composed transform
  are retained without inventing causality.
- The production collision provider remains safely fail-closed for primitive
  placement outside the earlier identity-quaternion regression artifact.
- Owner/rigid source selection, general normalization and matrix arithmetic,
  reference/CELL composition, attachment, filters/materials, broadphase,
  ordering, scene membership, and NGIO-equivalent queries remain unsupported.
