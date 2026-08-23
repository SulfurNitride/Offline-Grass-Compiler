# ADR-0032: Exact capsule transform-capture boundary

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0031 proved exact direct-capsule field copying only for an identity-owner
fixture. Offline capsule placement needs evidence for the runtime collision
owner transform and the native rigid body's motion transform before it can
claim Skyrim-equivalent coordinates. A serialized collision chain alone also
does not prove that `BSModelDB::Demand` retains the collision owner.

## Decision

GrassOracle schema 6 may capture `NiAVObject::local`, `NiAVObject::world`, and
the unattached native rigid-body motion transform only after the existing exact
owner/body identities pass. Ni transforms retain all declared 3-by-3 rotation,
XYZ translation, and scale bits. Havok transforms retain only the three XYZ
components of each declared matrix column and XYZ translation; fourth SIMD
lanes are padding for this contract and are excluded.

A ready record requires both transform groups, finite components, and nonzero
Ni scales. Transform fields participate in the semantic digest and exact-three
agreement. Null `NiNode` child slots are absent edges and are skipped without
counting as scene objects. Pre-identity failures remain bounded diagnostic
records and do not need a fabricated vtable digest.

Observed closeness between Ni and Havok matrices is evidence, not an algorithm.
No tolerance, normalization method, translation/scale rule, attachment rule,
or query behavior may be promoted without a separate decisive experiment.

## Consequences

- The pine fixture proves exact serialized-to-runtime Ni owner bits and exposes
  deterministic native Havok columns without treating padding as semantic.
- The aspen fixture proves that serialized collision availability does not
  guarantee runtime Demand membership.
- Offline capsules remain explicitly project-normalized/unavailable for exact
  native queries until owner-to-Havok conversion, nonzero translation/scale,
  reference composition, filtering, membership, and query ordering are closed.
- Raw runtime records remain ignored under `captures/private/`; no proprietary
  asset or Address Library data enters the repository.
