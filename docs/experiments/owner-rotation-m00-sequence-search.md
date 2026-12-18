# Offline m00 sequence-order search

Date: 2026-08-26

This is the follow-up bounded offline experiment for the completed schema-24
m00 role. It does not redefine schema 24, read private captures, launch a
runtime, or authorize a native or production path.

**Confirmed:** `tools/owner_rotation_m00_sequence_search.py:59-116,173-179,201-223,259-318`
generated public row-major matrices from binary32-normalized quaternions using
the project integer binary32 arithmetic. The authenticated implementation
source SHA-256 is
`3d138ae9c614c3b96df64616ae592d9c22001d7590396b0cfb89fa4d7a54d6c5`. The
fixed specification is
`tools/owner_rotation_m00_sequence_search_spec.json` (SHA-256
`b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4`). It uses
seed `1592639717`, at most 8,192 attempts, and stops at 512 admitted matrices.
Every matrix passed finite, scale-one, orthogonality, determinant-one, strict
`m00`-largest, and trace-non-positive gates. Both candidate sequences apply
the exact association `1 + ((m00-m11)-m22)` and per-operation binary32
rounding. The arithmetic source is pinned to
`d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8`;
its finite-word/domain gates are at
`tools/admit_set_rotation_semantics.py:190-202,205-234,237-262,323-365`.

**Confirmed (bounded result, implementation at
`tools/owner_rotation_m00_sequence_search.py:369-451`):** 3,513 attempts
produced 2,657 valid rotation
matrices; the first 512 also passed the strict m00 branch and both sequence
safety gates. All 512 pairs were equivalent, with zero domain refusals and
zero separated pairs. The public corpus digest is
`dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f`; the
canonical JSON result digest (without a trailing newline) is
`4385daa3b32ddcc2a10d1808c39ff0479f11c8d1ddbc51c7e187007b0560e4ae`.
The command reports `no-bounded-separator` and emits no matrix separator.

**Confirmed (test boundary):** focused tests cover exact operation
association versus reassociation, deterministic seed/bounds/digests,
malformed specification and duplicate-key refusal, signed zero, nonzero
subnormal, nonfinite, negative-radicand/domain refusal, equivalent and
synthetic separated output relations, strict branch construction, and the
absence of private-capture access. They also exercise the direct held/no-follow
spec loader with canonical success, same-owner bound replacements, held path
replacement, and in-place tamper refusal. The implementation and tests are
project-authored; no upstream binary or runtime artifact was used.

**Inference:** within this finite public search boundary, no controlled matrix
can distinguish `0.5 / sqrt(term)` from `1 / rounded(2*sqrt(term))` when both
sequences remain in the admitted finite normal binary32 domain. This is not a
proof for arbitrary matrices, hardware modes, native helper association, or
the Skyrim runtime.

**Unknown/refused:** native operation order remains unresolved and no runtime
series is authorized. No schema, candidate analyzer, patcher, provider,
collision, CGID, or production integration is changed by this experiment.
