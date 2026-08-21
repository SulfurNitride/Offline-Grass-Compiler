# ADR-0026: Exact direct primitive collision catalog boundary

## Status

Accepted — 2026-08-21.

## Decision

Add a parallel typed result for the exact SSE rigid-body prefix and four direct
primitive leaves (`bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
`bhkConvexVerticesShape`). Preserve opaque serialized words and finite semantic
floats, use checked independent vector/count/storage caps, and require exact
block consumption. Keep MOPP/CMSD decoding and authoring counters unchanged.

Primitive results are diagnostic prerequisites only. They carry an explicit
primitive blocker set and cannot enter local triangle geometry, CGID
generation, scene membership, or native query code. Shape wrappers, transforms,
lists, phantoms, nested chains, and all other shape topology remain explicit
unsupported statuses.

The primitive decoder may return `unsupportedConstraints` with a fully decoded
typed chain. This raw status is retained and counted as typed coverage, but it
is not serialized-ready. Every other primitive decoder failure is chainless;
CMSD-only statuses such as named materials and convex pieces are invalid
primitive result combinations.

## Rationale

Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce` directly establishes the
field order at `include/bhk.hpp:531-578,610-642,684-698` and
`src/bhk.cpp:111-117,151-163,196-202`. The evidence proves serialized framing, not
Skyrim/Havok conversion or runtime query behavior. A separate API prevents
serialized primitive presence from being mistaken for collision readiness.

## Consequences

The catalog gains optional per-owner primitive status/record fields, aggregate
kind/status counters, and separately accounted retained primitive storage. The
immutable collision-authoring join carries only bounded primitive
status/blocker/error/kind metadata to assets and references; it does not copy
the catalog's shape payloads. The full public selection diagnostic is schema 5
and exposes aggregate counts with explicit `primitive_serialized_*` names;
the aggregate-only catalog event remains schema 3. The opt-in private
reference manifest emits bounded typed summaries at reference, asset, and
owner level, including both raw primitive chain status and aggregate
serialized status. Native validation and future conversion/query experiments must
supply the missing semantic evidence before any promotion gate can consume
this result. Because catalog-only is an aggregate-only mode, it is mutually
exclusive with all private-output options; the parser rejects those
combinations before plugin requirements and private path validation.

CMSD-local geometry materialization is separately demand-filtered by eligible
physical references. Asset raw demand is retained for every bound eligible
direct candidate, while reference demand is independent and structural failures
remain explicit. A valid sole-owner chain with no asset demand is `notDemanded`
and consumes no local CMSD work; schema-5 counters distinguish raw demanded
ordinals from decode attempts and decode-skipped-not-demanded viable assets.
This is an offline scale policy, not a native scene-membership or query claim.
