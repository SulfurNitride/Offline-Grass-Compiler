# ADR-0079: Catalog-derived direct-capsule placement diagnostic

Date: 2026-08-26

## Status

Accepted for a bounded offline diagnostic index. It does not authorize a
collision provider, scene query, compile plan, CGID generator, or GUI path.

## Decision

The public diagnostic contract is
`nif-catalog-to-native-capsule-placement-diagnostic-v2`; the version records
the schema-8 candidate-field rename and retained blocker aggregates.

`BuildNifNativeCapsulePlacementDiagnostic` evaluates each decoded catalog asset
once, in immutable catalog order. A ready entry requires exactly one owner,
the exact direct serialized primitive chain, coherent owner/collision/rigid/
capsule block identities, a contiguous root-to-owner path, finite fields, and
matching positive capsule `radius`, `radius1`, and `radius2` bits. The rigid
translation is copied from serialized XYZ; its fourth lane must be exact
positive zero as a conservative framing predicate.

Each entry carrying a primitive chain also carries the decoder's exact
`NifPrimitiveSemanticBlocker` mask. Ready entries are required to retain a
nonzero mask, and aggregate output reports the number of ready entries with
semantic blockers plus the bitwise OR of all retained primitive masks. This
boundary never clears or interprets those obligations.

The path is deliberately not composed. Every ancestor has exact identity
rotation and unit scale, and the final owner rotation is passed unchanged to
the existing `NativeOwnerRotationBridge`. That bridge recognizes only identity,
positive-Z quarter-turn, and the one public trace-positive matrix. The resulting
owned `NativeCapsulePlacement` value is retained only for ready diagnostic
entries; refusal entries retain zero/empty derived data and a bounded status.

## Evidence and limits

**Confirmed:** the project-authored NIF catalog test builds synthetic NIF bytes
through `BuildNifCollisionAssetCatalog`, then the new adapter produces three
ready entries for the exact supported rotations and typed refusals for a box,
unequal capsule radii, a nonidentity ancestor, and an unsupported final owner
rotation. It checks blocker propagation, exhaustive 288 one-bit rotation
mutations, negative-zero/nonfinite/transpose inputs, owner/path/radius/
translation gates, caller-bounded path/retention limits, and transactional
refusal. Repeated evaluation preserves catalog order, counters, and storage
accounting. The CTest integration invokes the real selector twice on a
parser-backed fixture, checks deterministic aggregate-only schema 8 output and
the unchanged schema-3 `--catalog-only` branch. Schema 8 uses explicitly
bounded candidate counters and blocker aggregates; it does not assert native
readiness.

**Inference:** this joins already implemented parser, direct primitive, owner
rotation, and capsule placement contracts for controlled diagnostic inputs.

**Unknown/refused:** general matrix multiplication or quaternion conversion,
nonidentity/nested composition, arbitrary capsules/assets, serialized quaternion
causality, native attachment/membership/filter/material/query semantics,
collision-provider behavior, and production/CGID equivalence. Semantic blocker
bits remain mandatory and are not cleared by a ready diagnostic entry.

## Pins

```text
offline/include/ogc/NifNativeCapsulePlacementDiagnostic.h  3f7fd0126fcb5c83fd9a57a70ba85b1ad9ccda8c04371f435836cd607e81ba24
offline/src/NifNativeCapsulePlacementDiagnostic.cpp        74504f9e6b740049153b45492db71e4c0232569cec85a3512cd5d4abfc6b9320
offline/tests/NifCollisionAssetCatalogTests.cpp             609765196e8500dc1392ad4248930678628867fd18d7cadb6355e1a88e25b3d3
offline/tools/NifCollisionAssetSelect.cpp                   862de38084d50f5b5db95714ac9ec49803fdd093067c56698e5d4f4b851c2617
offline/CMakeLists.txt                                      4a4ac786f2f81ed66c63f81ab92a51b19dd456cf0a2c81e4a6bbbdc21a808af5
offline/tests/CollisionScenePreflightIntegration.cmake      aeacfece92a8f44c03f68bf3d5a48eddfff0ea41ceb05874c6c436b2495a2cbe
tests/test_nif_catalog_placement_reachability.py             6a2f32c3f23f2c866f3988df9f9616abe73451091b9eebdff488e14bd32bec3f
```

The next decisive milestone is evidence for generalized owner-matrix-to-
quaternion conversion and nested owner/reference composition. No production
caller is added by this decision.
