# Owner-world rotation candidate discriminator

Date: 2026-08-26

This is an offline diagnostic experiment over the retained schema-12/13/14
capture groups. It does not launch Skyrim or alter captures.

## Contract

The analyzer authenticates three roots for each of these bounded roles:
pine05 schema12, pine04 schema12, translated schema12, fish04 schema13,
kagrumez schema14, controlled identity schema14, and controlled positive-Z
quarter-turn schema14. Each record must be ready, have its expected fixture
and schema, finite owner-world matrix, finite nonzero native quaternion,
matching native motion matrix, q0==q1, and exact repeated bytes across the
three runs. Legacy `SHA256SUMS` entries are checked against the held artifacts;
the exact `-01/-02/-03` suffix set is required once per role and all 21 held
root identities must be globally distinct before any log is read; no mutable
pathname is reopened after admission.

## Result

The retained read-only result had seven groups and 21 runs, q0/q1 agreement
7/7, and a closed family of 34 candidates. No candidate matched every
quaternion and motion lane, so the status is
`owner-rotation-conversion-refused` with `no-exact-candidate`. The candidate
summary digest is
`bece91caa5dc57b0b7c6fc9bfd069b7aeaf828b2d7c029c9f1281dcf2c2a6d2d`.

Per-operation binary32 candidates are evaluated with integer binary32
nearest-even barriers and exact finite-word comparisons. Final-only-rounding
uses exact Fraction expressions for branch/radicand/quotient values and
integer midpoint-square rounding only at the four final components. Direct
component-sqrt/copysign uses its closed radicands and sign differences with
the same exact final rounding; its three signs come from exact binary32
subtraction of the corresponding matrix-word pairs, including signed zero.
Final-only exact-rational zero numerators canonicalize to positive zero.
Neither candidate calls host floating point;
negative radicands and unsupported binary32 results refuse. Both are therefore
actual bounded competitors, and the zero-exact result rejects the complete
33-entry pre-F-133 family under this corpus. The added F-133 reciprocal
candidate is trace-positive row-major only and matches 5/7 complete roles,
23/24 quaternion lanes, and 54/54 motion lanes with one bounded refusal; it
does not establish native use of that historical operation order.

The ignored historical comparator identity is pinned by SHA-256
`745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189` and was
not executed or copied.

## Boundary

Serialized rigid-body quaternion input remains excluded under ADR-0042. The
tool does not modify `NativeOwnerRotationBridge`, `NativeCapsulePlacement`, or
any provider/compile-plan/CLI/CGID path. General Ni conversion, nested
composition, native ownership, engine semantics, and production equivalence
remain Unknown/refused.
