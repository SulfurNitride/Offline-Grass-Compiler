# Canonical SSE compressed-MOPP collision chain

- Finding: **F-084**
- Serialized format status: **Confirmed from pinned source**
- Loader conversion and Havok query status: **Unknown**

## Scope

This note defines the smallest clean-room serialized decoder boundary for the
dominant canonical-SSE collision chain:

```text
bhkCollisionObject
  -> bhkRigidBody or bhkRigidBodyT
    -> bhkMoppBvTreeShape
      -> bhkCompressedMeshShape
        -> bhkCompressedMeshShapeData
```

It describes block-local bytes and reference roles. It does not claim that the
serialized records are Havok runtime structures, reconstruct triangles from
compressed chunks, execute MOPP bytecode, pack collision filters, or compose
world-space collision transforms.

The format evidence is Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`. Runtime-layout corroboration is
CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`. The future production parser must
be independently written and neither link nor copy either project.

## Serialization rules

**Confirmed:** canonical SSE is NIF `20.2.0.7`, user version `12`, stream
version `100`; Nifly establishes the tuple in
`include/BasicTypes.hpp:149-169`. `NiCloneableStreamable` reads and writes its
base before its derived `Sync` in `include/BasicTypes.hpp:447-466`.
`NiStreamReversible::Sync` transfers the exact field width in
`include/BasicTypes.hpp:282-332`.

Every `NiBlockRef<T>` and `NiBlockPtr<T>` is one serialized little-endian `u32`;
null is `0xFFFFFFFF`. Their child-versus-pointer distinction is traversal
metadata, not a different byte representation
(`include/BasicTypes.hpp:551-565,792-809`). A counted vector or reference array
starts with a `u32` count. All offsets below are block-local canonical-SSE
offsets and contain no C++ object padding.

## Exact block layouts

### `bhkCollisionObject`

| Offset | Field | Reference role |
| ---: | --- | --- |
| 0 | `u32 targetRef` | pointer/back-reference to `NiAVObject` |
| 4 | `u16 flags` | value |
| 6 | `u32 bodyRef` | child |

Total: 10 bytes. `bhkCollisionObject` adds no fields beyond
`bhkNiCollisionObject`. Evidence:
`include/bhk.hpp:342-458`, `src/bhk.cpp:11-19,46-60`.

### `bhkRigidBody` and `bhkRigidBodyT`

`bhkRigidBodyT` adds no `Sync`, so its payload is byte-identical to
`bhkRigidBody`; the decoder must retain the exact type name. With `N`
constraint references, the canonical-SSE block is `250 + 4*N` bytes.

| Offset | Field |
| ---: | --- |
| 0 | `u32 shapeRef` child |
| 4 | filter: `u8 layer`, `u8 flagsAndParts`, `u16 group` |
| 8 | `i32 unkInt1` |
| 12 | `u8 broadPhaseType`, then three opaque bytes |
| 16 | property: three `u32` values (`data`, `size`, `capacityAndFlags`) |
| 28 | `u8 collisionResponse`, `u8 unusedByte1`, `u16 processContactCallbackDelay` |
| 32 | `u32 unkInt1` |
| 36 | copied four-byte filter |
| 40 | six opaque `u16` values |
| 52 | translation XYZW, four `f32` |
| 68 | rotation quaternion XYZW, four `f32` |
| 84 | linear velocity XYZW |
| 100 | angular velocity XYZW |
| 116 | 12 `f32` inertia values |
| 164 | center XYZW |
| 180 | mass, damping, time/gravity/friction/restitution/velocity/depth fields through offset 223 |
| 224 | eight one-byte motion/quality/contact fields through offset 231 |
| 232 | three opaque `u32` values |
| 244 | `u32 constraintCount` |
| 248 | `constraintCount` child refs |
| `248+4*N` | `u16 bodyFlags` |

The inherited 28-byte prefix is defined by
`include/bhk.hpp:870-882` and `src/bhk.cpp:369-387`. The remaining order and
gates are in `include/bhk.hpp:924-975` and `src/bhk.cpp:404-462`.

For non-SSE streams, time factor exists only for streams 35 through 129;
gravity factor, rolling friction, and the four bytes at 228 through 231 require
stream greater than 34; FO4 uses three opaque bytes where SSE uses three
`u32`; and streams below 76 use a `u32` body-flags field. The bounded decoder
does not generalize across those layouts.

### `bhkMoppBvTreeShape`

| Offset | Field |
| ---: | --- |
| 0 | `u32 shapeRef` child |
| 4 | `u32 userData` |
| 8 | `u32 shapeCollection` |
| 12 | `u32 code` |
| 16 | `f32 scale` |
| 20 | `u32 dataSize` |
| 24 | offset XYZW, four `f32` |
| 40 | `u8 buildType` |
| 41 | `dataSize` opaque MOPP bytes |

Total: `41 + dataSize`. `buildType` exists for user version at least 12;
otherwise the data begins at offset 40. Evidence:
`include/bhk.hpp:700-719`, `src/bhk.cpp:205-229`.

### `bhkCompressedMeshShape`

| Offset | Field | Reference role |
| ---: | --- | --- |
| 0 | `u32 targetRef` | pointer/back-reference |
| 4 | `u32 userData` | value |
| 8 | `f32 radius` | value |
| 12 | `f32 unkFloat` | value |
| 16 | scaling XYZW | value |
| 32 | `f32 radius2` | value |
| 36 | scaling2 XYZW | value |
| 52 | `u32 dataRef` | child |

Total: 56 bytes with no version gate. Evidence:
`include/bhk.hpp:1147-1165`, `src/bhk.cpp:658-685`.

### `bhkCompressedMeshShapeData`

The fixed prefix is 54 bytes:

| Offset | Field |
| ---: | --- |
| 0, 4, 8, 12 | `u32 bitsPerIndex`, `bitsPerWIndex`, `maskWIndex`, `maskIndex` |
| 16 | `f32 error` |
| 20 | AABB minimum XYZW |
| 36 | AABB maximum XYZW |
| 52 | `u8 weldingType` |
| 53 | `u8 materialType` |

The variable sequence beginning at offset 54 is:

1. `mat32`: `u32 count`, then `count * u32`;
2. `mat16`: `u32 count`, then `count * u32`;
3. `mat8`: `u32 count`, then `count * u32`;
4. materials: `u32 count`, then `count * 8` bytes;
5. `u32 numNamedMat`;
6. transforms: `u32 count`, then `count * 32` bytes;
7. big vertices: `u32 count`, then `count * 16` bytes;
8. big triangles: `u32 count`, then `count * 12` bytes;
9. chunks: `u32 count`, then variable chunk records; and
10. final `u32 numConvexPieceA`.

Element layouts are exact:

- material: `u32 material`, then `{u8 layer, u8 flagsAndParts, u16 group}`;
- transform: translation XYZW then quaternion XYZW, 32 bytes total;
- big triangle: three `u16` vertex fields, packed `u32 material`, then
  `u16 weldingInfo`, 12 bytes total; and
- chunk: translation XYZW, `u32 matIndex`, `u16 reference`,
  `u16 transformIndex`, followed by four `u32`-counted `u16` vectors for
  vertices, indices, strips, and welding information. Its size is
  `40 + 2*sum(vectorCounts)`.

Evidence: `include/bhk.hpp:288-338,1113-1145` and
`src/bhk.cpp:629-655`. There are no version gates in that `Sync` path.

## Runtime conversion is not serialized layout

**Confirmed runtime-layout mismatch:** CommonLib does not describe byte-for-
byte serialized records:

- serialized `mat16` and `mat8` contain `u32` elements, while runtime
  `hkpCompressedMeshShape` uses `u16` and `u8` arrays
  (`include/RE/H/hkpCompressedMeshShape.h:83-99`);
- the serialized 12-byte big triangle has no transform index, while the
  runtime 16-byte record has padding and a `u16 transformIndex`
  (`include/RE/H/hkpCompressedMeshShape.h:46-58`);
- a serialized transform is 32 bytes with no scale, while runtime
  `hkQsTransform` is 48 bytes and includes a scale vector
  (`include/RE/H/hkQsTransform.h:8-16`); and
- the serialized material places material ID before its four-byte filter,
  while runtime `bhkMeshMaterial` stores packed filter information before the
  material ID (`include/RE/H/hkpMeshMaterial.h:5-11` and
  `include/RE/B/bhkMeshMaterial.h:8-14`).

CommonLib's MOPP runtime base contains code/data pointers, byte count, and a
`codeInfoCopy`, but does not prove how serialized `code`, scale, offset,
build-type, and data become those members
(`include/RE/H/hkMoppBvTreeShapeBase.h:28-35`). Its loaded MOPP shape exposes a
single child shape (`include/RE/H/hkpMoppBvTreeShape.h:25-31`).

Therefore material narrowing, filter packing, default transform scale,
big-triangle transform-index construction, named/convex material construction,
chunk decompression, MOPP execution, rigid-body units, and transform composition
remain **Unknown**. The designed experiment is
[SSE NIF collision loader conversion](../experiments/sse-nif-collision-loader-conversion.md).

## Smallest safe decoder seam

The parser should consume a validated `NifBlockDirectory` plus an explicit,
relationally validated collision-owner block:

```text
DecodeSseSerializedCollisionChain(directory, collisionOwnerBlock)
    -> SerializedCollisionChainResult
```

A successful result owns exact serialized records and block indices/types for
all five chain blocks. It retains pointer refs separately from child refs and
exposes opaque MOPP bytes and exact compressed-data vectors. It must expose a
separate semantic-blocker set; successful byte decoding must not imply MOPP,
triangle, filter, or scene-query readiness.

Suggested status boundaries are:

- invalid directory or unsupported version;
- absent collision attachment;
- null, out-of-range, self/cyclic, or wrong-type required reference;
- malformed/truncated block, excessive count, arithmetic overflow, or trailing
  bytes;
- nonfinite scene-use float or invalid Boolean encoding;
- unsupported constraint array in the first slice;
- unknown welding/material semantic value;
- named-material or convex-piece conversion unknown; and
- serialized-ready but MOPP/chunk/filter conversion blocked.

Do not require unproved equality between the two serialized `targetRef` values
and the graph owner. Preserve and type-check them; leave equality as a separate
future invariant if the loader experiment proves it.

## Synthetic acceptance matrix

Use project-authored canonical-SSE fixtures only:

1. a complete nonadjacent-index chain for both rigid-body type names;
2. distinct sentinels in every fixed field and reference role;
3. zero and nonzero opaque MOPP byte arrays;
4. `mat16`/`mat8` values above 16/8 bits to prevent accidental narrowing;
5. the packed material/filter, 12-byte big-triangle, and 32-byte transform
   traps;
6. one chunk with distinct counts in every nested vector;
7. truncation at every fixed and variable boundary;
8. null, out-of-range, wrong-type, self, and cyclic chain refs;
9. excessive counts, checked-size overflow, and one trailing byte per block;
10. NaN/infinity scene-use values and invalid Boolean encoding; and
11. nonzero constraints, named-material count, and convex-piece count returning
    precise unsupported rather than guessed results.

The serialized chain decoder closes serialization only. A separate F-101 API
now returns bounded normalized local triangles for the already parsed CMSD
arrays. It preserves the `0xFFFF` transform/unlinked-reference tool conventions;
ADR-0028 additionally allows valid transform indices through an explicitly
project-normalized XYZW quaternion/translation formula. That local result
does not return world-space bounds, ray hits, native normals, runtime
materials/filters, or a scene-ready claim. Native scaling, transforms, MOPP,
shape keys, attachment, and query semantics remain blocked; see the
[CMSD-local geometry note](nif-compressed-mesh-local-geometry.md) and
ADR-0019/ADR-0028.
