# ADR-0086: Serialized capsule target-owner contract

Date: 2026-08-26

Status: Accepted for diagnostic schemas 10 and 11

## Context

The direct and nested capsule placement diagnostics previously required
`bhkCollisionObject.targetPointerReference == kNifNoReference`. Nifly's pinned
source models this field as a pointer to an `NiAVObject`, independently of the
collision object's rigid-body child reference. A repository-local stock
two-master census found all 48 sole-owner capsule assets use the selected
owner block as this target pointer.

## Decision

Use one shared, allocation-free `noexcept` validator for both diagnostics. It
admits a null target or a non-null target whose block index exactly equals the
selected catalog owner. A different valid AV target is refused with the typed
`target-owner-mismatch` status/counter. Pairwise owner/collision/rigid/shape
aliases and body/shape edge mismatches remain `invalid-block-identity`.

Version the aggregate boundaries explicitly: direct output is schema 10 with
contract `nif-catalog-to-native-capsule-placement-diagnostic-v3-target-owner-contract`;
nested output is schema 11 with contract
`nif-catalog-to-native-capsule-placement-diagnostic-v4-target-owner-contract-nested-project-normalized-signed-permutation`.
Catalog-only schema 3 is unchanged. Refusals retain zero placement and, for
the nested path, no composed transform.

## Consequences

The exact-owner relation is a stricter serialized diagnostic admission fact
and supports additional stock candidates. It is not a claim of native
ownership, runtime attachment, body association, scene membership, collision
filtering, query semantics, or CGID equivalence. Different-target fixtures
remain fail-closed even though the parser accepts their AV pointer structure.

## Evidence

- **Confirmed (upstream):** Nifly commit
  `965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
  `include/bhk.hpp:340-345,441-449`; `src/bhk.cpp:11-18,46-60`.
- **Confirmed (project):** shared validator at
  `offline/include/ogc/NifPrimitiveChainOwnerIdentity.h` and
  `offline/src/NifPrimitiveChainOwnerIdentity.cpp`; diagnostic integration in
  `offline/src/NifNativeCapsulePlacementDiagnostic.cpp` and
  `offline/src/NifNestedCapsulePlacementDiagnostic.cpp`.
- **Confirmed (corpus):** 48 exact-owner, 0 null, 0 other reachable AV, and 0
  other decoded AV relations among sole-owner capsule assets; repeated schema
  10/11 output is byte-identical.
