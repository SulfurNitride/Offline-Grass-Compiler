
# ADR-0081: Bounded offline m00 sequence-search boundary

Date: 2026-08-26

## Status

Accepted for the completed offline search only. No runtime discriminator is
authorized because the bounded search found no admitted separator.

## Decision

Keep schema 24 and its captured role series frozen. Use the separate
`owner_rotation_m00_sequence_search.py` tool and its versioned JSON
specification to test the two exact m00 operation orders over a finite,
project-authored public rotation corpus. The tool must use integer binary32
rounding, the reviewed `1 + ((m00-m11)-m22)` operation tree, strict finite and
rotation gates, fixed seed/bounds, deterministic ranking, and aggregate-only
output. It must not read `captures/private/`, game/modlist inputs, or native
artifacts, and it must never wire into conversion, collision, provider, CGID,
or production code.

## Evidence boundary

**Confirmed:** seed `1592639717`, attempt bound 8,192, accepted bound 512,
specification digest
`b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4`, and
authenticated search source digest
`3d138ae9c614c3b96df64616ae592d9c22001d7590396b0cfb89fa4d7a54d6c5`, and
project arithmetic source digest
`d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8` are
fixed. The run admitted 512 safe pairs, all equivalent and none separated;
corpus digest is
`dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f`.

**Inference:** this finite public corpus does not contain a sequence-order
separator. The result does not establish equivalence over all valid matrices
or native execution conditions.

**Unknown/refused:** the native operation order remains unknown. The smallest
decisive next experiment is a separately reviewed public matrix or controlled
runtime input that exercises an admitted difference in operation order; no
runtime work is justified by this zero-separator result.
