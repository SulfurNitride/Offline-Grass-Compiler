# ADR-0085: Nested project-normalized capsule composition diagnostic

Date: 2026-08-26

## Status

Accepted for a separate bounded offline diagnostic. It does not change ADR-0079
v2 behavior and does not authorize native attachment, a provider, scene query,
compile plan, CGID output, or production integration.

## Decision

Extract `ComposeNifNormalizedOwnerTransform` as the only implementation of
the project-normalized root-to-owner path convention. It validates the ordered
path, caller element limit, contiguous parent links, unique block identities,
and finite/nonzero scales, then composes row-major parent * local transforms
with binary64 intermediates. No normalization, epsilon, orthogonalization,
native conversion, or fallback is permitted. Existing owner-attachment output
and statuses remain unchanged.

Add the versioned
`nif-catalog-to-native-capsule-placement-diagnostic-v3-nested-project-normalized-signed-permutation`
contract. It evaluates each decoded catalog asset once in immutable order and
admits only one serialized-ready direct primitive capsule chain with coherent
identities, nonzero primitive semantic blockers, a complete path of at least
two elements, exact positive-zero translations, exact +1 scales, and exact
signed-permutation SO(3) path rotations. At least one nonidentity ancestor is
required. The exact composed matrix is passed to the existing capsule
placement candidate; the bridge is not generalized. Refusal entries preserve
blocker masks and have no composed or placement output.

The opt-in `--nested-capsule-placement-diagnostic` CLI mode emits schema 9
aggregate counts, blocker masks, contract, and bounded storage only. Default
selection, schema 8, and catalog-only schema 3 remain unchanged.

## Evidence boundary

**Confirmed:** parser-backed tests establish the nested public paths
`Rz(+90) * Rz(-90) = I` and
`Rx(+90) * (Rx(-90) * Rz(+90)) = Rz(+90)`, plus deterministic refusal of
reversed order, identity-only paths, negative zero, reflections, translation,
and non-unit scale. Existing attachment and new diagnostic call the shared
composition function.

**Confirmed (upstream transform evidence):** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` pins serialized local-to-parent
transform meaning and composition order at `include/Objects.hpp:33-50`,
`src/Objects.cpp:43-67`, `include/Object3d.hpp:488-563,1093-1098,1121-1124`,
and `src/Object3d.cpp:323-328`, as recorded in ADR-0023.

**Inference:** this exact closed signed-permutation domain is auditable
project-normalized evidence for synthetic catalog metadata.

**Unknown/refused:** owner translation/scale effects outside the admitted
domain, general matrices, native Skyrim/Havok body attachment/composition,
scene/filter/query semantics, provider behavior, and CGID equivalence.

## Pins

```text
offline/include/ogc/NifNormalizedOwnerTransformComposition.h cacdb407bb49a15ebb28a89b03cb94301ebdbb7ae6a34dc370d7dd876a07e0a7
offline/src/NifNormalizedOwnerTransformComposition.cpp       89a3f5ee831593abbb798e34010ce544743e0cca0c95a15e4166e334ee5b739f
offline/include/ogc/NifNestedCapsulePlacementDiagnostic.h    fdb4aea75b9b22e5140470d79ea5910d9e9a6155c5d6b91ddb21ff82da92565f
offline/src/NifNestedCapsulePlacementDiagnostic.cpp          94d1f41717e14b2b196d7ab40b336efac114607e7f7cd26014d2b8223660a762
offline/src/NifCollisionOwnerAttachment.cpp                  e98f483aa8430ded47ccee507c91fa26934b9f6107451d9ce5bff56f3a490416
offline/tests/NifCollisionOwnerAttachmentTests.cpp            0c1dbd104888662043b8bbeda8854deb2eb10c8efaf74d90c3dc55d4d6293728
offline/tests/NifCollisionAssetCatalogTests.cpp              609765196e8500dc1392ad4248930678628867fd18d7cadb6355e1a88e25b3d3
```
