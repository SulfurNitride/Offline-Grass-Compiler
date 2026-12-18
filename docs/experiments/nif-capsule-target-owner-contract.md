# Capsule target-owner contract census

Date: 2026-08-26

This experiment characterizes the serialized `bhkCollisionObject` target
pointer used by the direct and nested capsule placement diagnostics. It does
not observe Skyrim, Havok, native attachment, or collision queries.

## Evidence

**Confirmed (upstream):** at Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
`NiCollisionObject::targetRef` is an `NiBlockPtr<NiAVObject>`
(`include/bhk.hpp:340-345`). `bhkNiCollisionObject::bodyRef` is a separate
block reference (`include/bhk.hpp:441-449`), and `src/bhk.cpp:11-18,46-60`
serializes and enumerates the two references independently.

**Confirmed (implementation):**
`ValidateNifPrimitiveChainOwnerIdentity` requires pairwise-distinct owner,
collision-object, rigid-body, and shape indices; exact owner and child edges;
and either a null target or a target equal to the selected owner block. A
different non-null AV target is a typed `target-owner-mismatch`. The helper is
allocation-free and `noexcept`, and both direct and nested diagnostics use it.

**Confirmed (parser-backed synthetic tests):** null and exact-owner targets
reach ready entries in both paths. A valid different root-reachable AV target
refuses with the typed status and zero placement/composition output. All six
pairwise block aliases and the collision-body / rigid-shape edge mismatches
refuse with `invalid-block-identity`.

## Stock two-master census

The LZ4 offline selector was run twice for each mode over repository-local
`Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa`.
The selector examined 8,141 distinct assets and 48 sole-owner capsule assets.
For those 48 assets, the serialized target relation was:

```text
target null                         0
target exact selected owner        48
target other root-reachable AV      0
target other decoded AV             0
target-owner mismatch               0
```

Before the gate change, direct schema 8 classified the 48 capsule assets as
`invalid_block_identity`; nested schema 9 classified 27 as
`invalid_block_identity` and 21 as `non_nested_path`. After the explicit
version boundary, direct schema 10 produced 15 ready and 33
`unsupported_owner_rotation`; nested schema 11 produced 27
`unsupported_path_transform` and 21 `non_nested_path`.

Repeated full stdout was byte-identical. The direct schema-10 digest is
`252b525594b6546c3b08bfbcc81f8260589e75dac599b629842898671a621ed6`, and the
nested schema-11 digest is
`e113692a85fe42a53638cc60967a346b5ec3acc784540c9d42969ace7a501d01`.
Reconstructed old-gate schema-8/schema-9 digests are direct
`66c499a58d1948697b226975af7ef823e8aed4d6dd28abf5d925c45a099b6362` and
nested `8f60ab1005e4989e1b7ac2ab66ad993e5ddc86bbeec581ec6d5252186a72849b`.
They restore the old gate and remove the new fields from the normalized new
records; no old private/raw output is retained.

## Boundary

**Inference:** exact-owner admission is supported for this stock serialized
corpus and the pinned source model. **Unknown/refused:** whether the target
back-reference means native ownership, runtime attachment, body association,
scene membership, or collision equivalence. Catalog-only schema 3 remains
unchanged; no provider, CGID, runtime, or modlist behavior is admitted.
