# Stock generic-base collision NIF inventory

- Status: read-only stock evidence complete; collision parser not implemented
- Scope: winning Skyrim.esm plus Update.esm generic-model bases
- Asset order: `Skyrim - Meshes1.bsa`, then `Skyrim - Meshes0.bsa`
- Runtime launch: none

## Question and boundary

Which serialized NIF block families occur behind the 12,185 decoded generic
base-object models, and what is the smallest evidence-led clean-room collision
parser slice?

This audit reused the implemented load-order, compact winner, placed-reference,
base-object, path-normalization, BSA, and pinned-LZ4 APIs. A disposable `/tmp`
reader validated the canonical SSE header/version tuple, block type/index/size
tables, string/group tables, complete block extent, and footer, then counted
type names. It never interpreted proprietary block payloads, wrote an extracted
asset, or retained NIF bytes. The harness and all decoded bytes were deleted
afterward. Skyrim, Steam/Proton, profiles, and Fluorine were not accessed.

## Inputs and provenance

| Input | Bytes | SHA-256 |
| --- | ---: | --- |
| `Skyrim.esm` | 249,753,412 | `2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107` |
| `Update.esm` | 18,874,041 | `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9` |
| `Skyrim - Meshes1.bsa` | 378,762,772 | `49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880` |
| `Skyrim - Meshes0.bsa` | 1,153,126,177 | `3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d` |

The explicit first-found archive result was 925 distinct paths from Meshes1 and
7,210 from Meshes0. LZ4-frame support was active through the pinned 1.10.0
dependency. These counts are **Confirmed** for only this exact four-file stock
snapshot and explicit source order.

## Model resolution

The inventory began with 713,023 placed winners, 15,970 distinct referenced
bases, and 12,185 generic bases with decoded `MODL`. Case-folded safe
normalization produced 8,141 distinct paths with no normalization or spelling-
collision error. Resolution found 8,135 paths (99.926%) and returned no archive
read or decompression error.

Six paths were absent from both explicit archives:

- `meshes/architecture/farmhouse/farmwall01.nif`
- `meshes/architecture/farmhouse/farmwallentrance02.nif`
- `meshes/effects/testlightingspheres.nif`
- `meshes/effects/testteapot01.nif`
- `meshes/magic/fxfirepillar01.nif`
- `meshes/marker_horse.nif`

They account for six bases and eleven placed-reference uses. Absence is
reported rather than converted to guessed geometry.

## Structural framing and roots

All 8,135 found files passed structural framing; there were zero invalid
headers, versions, type indices, size extents, string/group tables, footers, or
root indices. Each file declared exactly one root.

| Root type | Files | Base definitions | Reference uses |
| --- | ---: | ---: | ---: |
| `BSFadeNode` | 7,985 | 12,025 | 530,315 |
| `BSLeafAnimNode` | 114 | 118 | 90,411 |
| `BSTreeNode` | 35 | 35 | 42,263 |
| `NiNode` | 1 | 1 | 20 |

The existing grass-geometry parser reported 6,248 `ready`, 1,738
`unsupportedGeometryType`, and 149 `invalidRoot`. The last count is exactly the
114 leaf-animation plus 35 tree roots. Those statuses describe the deliberately
narrow grass child-zero contract; they do not mean these structurally valid
base-model NIFs are malformed.

## Collision block inventory

7,051 distinct paths contain at least one `bhk*` block; 1,084 contain none. In
the following table, `files` counts distinct normalized paths, `blocks` counts
serialized occurrences, and `bases`/`references` weight each path by the base
inventory that selected it.

| Block type | Files | Blocks | Bases | References |
| --- | ---: | ---: | ---: | ---: |
| `bhkCollisionObject` | 7,008 | 7,830 | 10,883 | 508,221 |
| `bhkMoppBvTreeShape` | 5,598 | 5,804 | 8,260 | 331,109 |
| `bhkCompressedMeshShape` | 5,540 | 5,723 | 8,177 | 321,908 |
| `bhkCompressedMeshShapeData` | 5,540 | 5,723 | 8,177 | 321,908 |
| `bhkRigidBody` | 5,142 | 5,711 | 7,660 | 386,704 |
| `bhkRigidBodyT` | 1,947 | 2,119 | 3,363 | 123,446 |
| `bhkConvexVerticesShape` | 1,129 | 1,726 | 1,701 | 120,166 |
| `bhkBoxShape` | 431 | 818 | 1,208 | 34,856 |
| `bhkListShape` | 213 | 219 | 320 | 29,534 |
| `bhkCapsuleShape` | 145 | 396 | 176 | 46,042 |
| `bhkConvexTransformShape` | 102 | 407 | 145 | 11,130 |
| `bhkLimitedHingeConstraint` | 90 | 141 | 435 | 6,049 |
| `bhkSPCollisionObject` | 83 | 87 | 124 | 4,365 |
| `bhkSimpleShapePhantom` | 83 | 87 | 124 | 4,365 |
| `bhkTransformShape` | 50 | 58 | 82 | 2,742 |
| `bhkSphereShape` | 31 | 32 | 38 | 1,687 |
| `bhkNiTriStripsShape` | 12 | 19 | 17 | 175 |
| `bhkHingeConstraint` | 3 | 7 | 3 | 232 |
| `bhkRagdollConstraint` | 3 | 4 | 4 | 140 |
| `bhkBreakableConstraint` | 3 | 3 | 3 | 47 |
| `bhkBallSocketConstraintChain` | 5 | 6 | 5 | 261 |
| `bhkBallAndSocketConstraint` | 1 | 19 | 1 | 21 |

## Co-occurrence and dominant chains

There are 86 distinct per-file `bhk*` type sets. All 5,540 files with a
compressed-mesh shape also contain its data block and a MOPP wrapper.
`bhkCollisionObject` and MOPP co-occur in 5,597 files. The union of
`bhkRigidBody` and `bhkRigidBodyT` is exactly the 7,008 files containing the
standard collision object; 81 contain both body types. All 83
`bhkSPCollisionObject` files also contain `bhkSimpleShapePhantom`.

Two exact type sets dominate:

| Exact `bhk*` set | Files | Bases | References |
| --- | ---: | ---: | ---: |
| CollisionObject + CompressedMesh/Data + MOPP + RigidBody | 3,776 | 5,636 | 210,089 |
| CollisionObject + CompressedMesh/Data + MOPP + RigidBodyT | 1,596 | 2,245 | 100,078 |

Together they cover 5,372 files: 76.188% of collision-bearing paths, 7,881
base definitions, and 310,167 placed-reference uses.

## Timing

The second bounded run measured 466 ms for plugin/inventory construction, 4 ms
to index Meshes1, 7 ms to index Meshes0, and 192 ms for all 8,141 asset
resolutions, in-memory decodes, and structural scans. Total internal time was
674 ms; `/usr/bin/time -v` reported 0.71 seconds wall time and 730,316 KiB peak
RSS. These are observed host measurements, not performance guarantees.

## Smallest clean-room implementation slice

The evidence supports this ordered first slice:

1. Land a bounded, parser-neutral SSE NIF block directory returning validated
   type names, block extents, roots, and references.
2. Decode common `NiObjectNET`/`NiAVObject` transforms, collision references,
   children, and only the four observed root/node classes.
3. Decode only the two dominant exact chains:
   `bhkCollisionObject -> bhkRigidBody|bhkRigidBodyT ->
   bhkMoppBvTreeShape -> bhkCompressedMeshShape ->
   bhkCompressedMeshShapeData`.
4. Fail closed with the complete encountered type set for every other shape,
   phantom, compound, primitive, or constraint signature.

This recommendation is an **Inference** from stock prevalence, not proof of
runtime behavior. Serialization details, transforms/materials, compressed-mesh
triangle reconstruction, MOPP traversal, collision filters, body attachment,
scene membership, and deterministic hit order remain unimplemented. Starting
with the dominant exact chain bounds the parser surface while covering 5,372
stock collision files; it does not authorize approximating the remaining 1,679.

## Reproducibility seam

The committed inputs used by the disposable audit are
`BuildWinningPlacedReferenceInventory`, `BuildWinningBaseObjectInventory`,
`NormalizeGrassModelVirtualPath`, `CreateSseBsaAssetSource`,
`ResolveGrassModelAsset`, and `DecodeSseGrassNifGeometry`. The generic directory
reader followed the same clean-room SSE header/table/footer framing already
implemented in `offline/src/NifGeometry.cpp`; it added no proprietary schema or
bytes to the repository. A production collision parser must be independently
implemented and covered only by project-authored synthetic NIF fixtures before
any broader private stock validation.
