# ADR-0033: Exact native capsule-AABB capture boundary

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0032 retained exact capsule endpoints/radius and native rigid-motion
components, but closeness between Ni and Havok rotations did not prove how the
native capsule consumes its transform. A bounded const AABB call can compare
native results without attaching a body or issuing a physics-world query.

## Decision

After exact `hkpCapsuleShape` identity, schema 7 may call its pinned const
`GetAabbImpl` virtual with positive-zero tolerance under:

1. an explicit identity `hkTransform`; and
2. the exact captured unattached rigid-body motion transform.

Both `hkAabb` outputs begin as NaN. Only the declared XYZ min/max lanes are
retained; SIMD fourth lanes are excluded. Capsule readiness requires both
finite, non-inverted AABBs and exact zero tolerance. These fields participate
in semantic digests and exact-three agreement and are forbidden on MOPP-ready
records.

The private summarizer may report an explicitly named `project_f32_v1`
comparison that transforms endpoints by captured Havok columns with a
binary32 barrier after every multiply/add, then expands component min/max by
radius. A fixture match does not silently promote the comparator to a general
native transform algorithm.

## Consequences

- Two distinguishing stock capsule assets and three fresh processes per asset
  are required before reporting the bounded mapping as confirmed.
- The native const call establishes local/motion AABBs without body attachment,
  filter conversion, or a Havok-world query.
- Exact addition association, nonzero translation/scale, Skyrim-unit
  conversion, reference placement, membership, contacts, fractions/normals,
  and ordering remain separate evidence gates.
- Raw records remain ignored under `captures/private/`; no proprietary asset
  or Address Library data is tracked.
