# Serialized SSE compressed-MOPP chain core

- Finding: **F-085**
- Input: validated `NifBlockDirectory` plus explicit owner block index
- Output: owned serialized records plus mandatory semantic blockers
- Runtime launch: none

## Contract

`DecodeSseSerializedCollisionChain(directory, ownerBlockIndex)` internally
derives `NifSceneGraph` from that exact directory. It requires a decoded,
root-reachable NiAVObject owner prefix and this exact local chain:

```text
bhkCollisionObject
  -> bhkRigidBody or bhkRigidBodyT
    -> bhkMoppBvTreeShape
      -> bhkCompressedMeshShape
        -> bhkCompressedMeshShapeData
```

Internal graph construction makes cross-snapshot graph mixing impossible. An
unrelated incomplete graph branch does not reject a locally exact owner chain.
Pointer/back-references and child references remain separately named. Nonnull
collision and compressed-shape target pointers must name decoded NiAVObject
prefixes, but nullable pointers are accepted and pointer equality with the
owner is deliberately not required because F-084 did not prove it.

## Exact owned data

The decoder retains both rigid-body type names, every fixed field, constraint
references, opaque MOPP bytes, all three serialized `u32` material-index arrays,
eight-byte material/filter records, 32-byte transforms, 16-byte big vertices,
12-byte big triangles, and variable chunks with four independent counted `u16`
vectors.

All five block extents must be consumed exactly. Required child references are
checked for null, range, chain reuse/cycles, and exact type. Count products and
aggregate owned storage are checked before allocation. Scene-use floats must be
finite and the rigid-body Boolean byte must be zero or one. The compressed-
shape unknown field is retained as raw `u32` bits: stock uses `0xFFFFFFFF` as
an opaque sentinel, so treating it as a finite float would reject valid data.

Nonzero constraints, named-material count, and convex-piece count return their
own unsupported status while preserving the parsed chain. A serialized-ready
result still carries blockers for target/body association, filter conversion,
rigid-body units, MOPP execution, compressed-mesh/chunk/material conversion,
and world-transform composition. It returns no triangles, runtime filters,
bodies, bounds, hits, or scene-ready claim.

## Conservative allocation policy

These are defensive implementation policies, not NIF-format maxima:

- 1,048,576 elements per top-level counted array;
- 262,144 elements per nested chunk vector;
- 1,048,576 opaque MOPP bytes; and
- 4 MiB aggregate decoded owned storage per chain.

Over-cap inputs return `excessiveCount` or `decodedStorageLimit` before their
allocation.

## Synthetic validation

Project-authored fixtures cover both rigid names and nonadjacent chain indices;
distinct and null pointer targets; an unrelated incomplete graph branch; raw
material-width, transform, big-triangle, chunk, sentinel, and MOPP traps; every
strict block prefix; trailing bytes on each block; null/range/cycle/type
failures; nonfinite values in each scene-use record family; invalid Boolean
encoding; independent and aggregate allocation caps; and all three semantic-
unsupported counts. The exact four-job build passes all 13 CTest targets.

Implementation evidence is
`offline/include/ogc/NifCollisionChain.h:13-234`,
`offline/src/NifCollisionChain.cpp:14-683`, and
`offline/tests/NifCollisionChainTests.cpp:20-590`.

## Bounded stock cross-check

The disposable read-only check reused the exact F-077 four-file hashes,
explicit Meshes1-then-Meshes0 order, and pinned LZ4 1.10.0. The post-F-086 graph
decoder returned ready for all 8,135 found paths, with zero incomplete or
malformed graph. Calling the chain decoder on each sole root reported:

| Status/stage | Files |
| --- | ---: |
| `serializedReady` | 5,108 |
| `absentCollisionAttachment` | 1,844 |
| wrong collision-object type | 52 |
| wrong rigid-body shape/MOPP type | 1,084 |
| wrong MOPP child/compressed-shape type | 47 |

There were zero malformed, allocation-cap, constraint, named-material, or
convex-piece statuses. The largest MOPP payload was 123,867 bytes. Maximum
top-level counts were 11 materials, 11 transforms, 1,271 big vertices, 1,901
big triangles, and 80 chunks; `mat32`, `mat16`, and `mat8` were zero in every
serialized-ready chain. Maximum per-chunk counts were 765 vertices, 605
indices, 85 strips, and 605 welding entries. Even the sum of these independent
maxima is below the aggregate policy, so no stock chain approaches either cap.

The bounded asset/parse loop measured 258 ms; the complete process took 1.14
seconds at 735,680 KiB peak RSS. These are host observations, not guarantees.
No asset was extracted or retained; the harness, pinned-source checkout, and
decoded bytes were deleted afterward.

## Remaining boundary

F-085 closes only serialized ownership for the dominant root-attached chain.
The 1,183 wrong-type results are explicit alternative collision layouts, not
malformed assets. Child-attached owners beyond the sole root were not enumerated
by this bounded check. Loader conversion, triangle reconstruction, MOPP
interpretation, filter packing, transform composition, target/body association,
attachment, and query order remain future work.
