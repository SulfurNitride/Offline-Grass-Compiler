# ADR-0031: Exact direct-capsule capture boundary

Date: 2026-08-23

## Status

Accepted for exact loader-field evidence. Not accepted for native placement,
scene membership, collision filtering, or query equivalence.

## Context

The direct-CELL census first fails on owner/shape availability for 4,966 stock
cells. A bounded classifier finds exact serialized primitive leaves for 2,813
of them, led by 1,842 capsule first failures. ADR-0026 correctly prohibited
turning serialized primitive values into query geometry without native loader
evidence.

## Decision

- Schema 5 recognizes a direct root only by the pinned AE
  `hkpCapsuleShape` vtable (Address Library ID 227306) and bounded MSVC RTTI.
- The probe reads only the pinned 0x50-byte declaration: inherited radius and
  the two four-float vertices. It also records the relocated world scale and
  inverse as exact bits.
- The capsule vtable prefix stops after the 18 declared virtual slots. Adjacent
  read-only data is never interpreted as another target.
- A capsule-ready record must contain no MOPP/compressed fields or arrays.
  Existing MOPP readiness remains a disjoint validation branch.
- Collision flags retain only the nine bits declared by pinned
  `bhkNiCollisionObject::Flag`; other storage bits changed across otherwise
  identical fresh processes and are not assigned semantics.
- The isolated runner may retain a ready record only when the schema-5 capsule
  gate and a 64-character semantic digest are present.

## Consequences

Three fresh stock captures prove exact serialized-to-native radius/XYZ copying
for one identity-owner capsule and show native W equal to radius. They do not
prove owner/reference transforms or query behavior. Offline capsule work may
consume the exact field relation but must label any unproven game-space
composition as project-normalized and must not claim native scene completeness.

## Evidence

- Pinned CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`:
  `include/RE/H/hkpConvexShape.h:7-28`,
  `include/RE/H/hkpCapsuleShape.h:8-34`,
  `include/RE/B/bhkWorld.h:40-51`, and
  `include/RE/Offsets_VTABLE.h:4960`.
- Pinned Nifly commit
  `965a1da1be7bff145b7b3435def5c04d6e8c8cce` and the project decoder/private
  manifest establish serialized field order and exact input bits.
- Private runs `20260823-capsule-runtime-07` through `-09` and their ignored
  normalized summary.
