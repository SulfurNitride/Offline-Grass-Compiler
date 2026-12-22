# CMSD-local compressed-mesh geometry

- Findings: **F-101, F-118**
- Boundary status: **Confirmed** for bounded, normalized CMSD-local triangle
  extraction including the project-normalized chunk-transform convention;
  native conversion remains **Unknown**.

## Scope

`DecodeNifCompressedMeshLocalGeometry` consumes the already parsed
`NifCompressedMeshDataRecord` and a caller-owned, nonzero stable body identity.
It returns an all-or-nothing vector of normalized `CollisionTriangle` values.
The result is local to `bhkCompressedMeshShapeData`; `ready` does not mean
native Havok, MOPP, world-space, scene, material/filter, or query readiness.
The API is not connected to the compiler, an asset provider, NGIO, or the
CLI in this milestone.

The retained order is deterministic: serialized `bigTriangles` first, then
chunks in supplied order. Within each chunk, each strip expands in its source
order, followed by flat remainder triples. Keys are `{stableBodyIdentity,
ordinal}` and therefore do not depend on addresses or container layout.

## Clean-room decoding boundary

The following formulas are **Confirmed** by pinned public source and reproduced
by project-authored synthetic tests:

* A big triangle directly indexes the `bigVertices` XYZ values.
* A chunk vertex is the binary32 expression
  `chunk.translation.xyz + float(chunkVertexU16) / 1000.0f`.
* A strip of length `N` consumes `N` indices and emits `max(N-2, 0)` triangles.
  For strip step `k`, the order is `(a,b,c)` when `k` is even and
  `(a,c,b)` when `k` is odd.
* Remaining chunk indices are consumed as independent triples.
* Chunk vertex bases are `bigVertices.size()` plus the vertex-triplet counts
  of preceding chunks. The implementation checks this arithmetic and every
  derived global index even though it retains only decoded local coordinates.
* **Inference (tool convention):** `transformIndex == 0xFFFF` is accepted as
  the no-transform convention emitted by the pinned PyNifly writer.
* **Confirmed project convention:** a valid non-sentinel index selects the
  serialized translation/XYZW quaternion record and uses
  `normalized-cmsd-chunk-transform-v1-xyzw`:
  `transform.translation + R(normalized(q)) *
  (chunk.translation + float(u16_xyz)/1000.0f)`. Quaternion normalization,
  transform order, binary64 arithmetic, and final binary32 conversion are
  explicitly project-owned; they are not native-loader claims. Invalid
  indices, zero/non-finite selected transforms, and output range failure are
  transactional.
* **Inference (tool convention):** `reference == 0xFFFF` is accepted as the
  unlinked chunk convention. A non-sentinel chunk reference is an explicit
  `unsupportedReference` result; the decoder never follows or interprets the
  linkage. NifXML describes the field as an index to another chunk, so the
  linkage effect remains outside this local boundary.

The implementation validates finite XYZ/selected-transform values, quaternion
norm, indices, strip accounting, flat remainder shape, checked counts and
storage bytes, finite triangle bounds,
and nonzero-area triangles through `ValidateCollisionTriangle`. Before any
deep index/strip scan, it applies caller-configurable aggregate caps of at most
8 million input elements and 64 MiB of geometry-relevant vector/object storage
(with the same hard ceilings), including transforms, short strips, and welding
arrays that emit no triangles. It reserves output only after a complete
count/size preflight and catches `std::bad_alloc` without allocating an error
message. Any later malformed chunk leaves the returned triangle vector empty.

## Explicit non-claims

This boundary does not establish native quaternion conversion or numeric
arithmetic, the meaning of `scaling`/`scaling2`, rigid-body transforms/units,
owner/world composition, chunk-reference linkage,
material/filter arrays, shape keys, MOPP execution, native chunk conversion,
native triangle order, Havok query behavior, scene membership, or collision
equivalence. Those remain
**Unknown** and are not cleared by a successful local decode. Degenerate
triangles are rejected rather than silently dropped because no pinned Skyrim
native omission rule has been established.

## Evidence and provenance

The project adapter is at
`offline/include/ogc/NifCompressedMeshGeometry.h` and
`offline/src/NifCompressedMeshGeometry.cpp`; focused synthetic coverage
is at `offline/tests/NifCompressedMeshGeometryTests.cpp`. The parser
record fields and serialized order are pinned to Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
`include/bhk.hpp:288-338,1113-1145` and `src/bhk.cpp:629-655`.

The strip parity and chunk-field facts are independently visible in OpenMW
commit `ae6eb37184683b33e7c951b2fcaecab3273123fe`,
`components/nif/node.cpp:36-58`, `components/nif/physics.hpp:127-148`, and
`components/nif/physics.cpp:101-110,776-797`. PyNifly commit
`f2ad861587850f8d77b4acdc039bd79230baa3f9` exposes the quantization, global
vertex-base, strip/remainder order, and `65535` writer sentinel in
`NiflyDLL/NiflyWrapper.cpp:4454-4565,4764-4768`. NifXML commit
`970a6238218a106daaeb89a61bcda0eeaf9d08c4`, `nif.xml:2622-2635`, independently
describes the `u16` transform-index field and quantized chunk vertex units but
does not establish a no-transform sentinel. NifSkope commit
`3a85ac55e65cc60abc3434cc4aaca2a5cc712eef` was consulted only for its
independent stripification context (`lib/NvTriStrip/NvTriStrip.cpp:267-326`),
not copied or treated as a Skyrim CMSD decoder; its transform formula is not
used as native evidence. OpenMW and PyNifly are GPLv3; NifSkope's `LICENSE.md`
is BSD-style. This project copied no source code from those repositories and
implements only the recorded format facts.

xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbDataFormatNifTypes.pas:1714-1719` and
`Core/wbDataFormatNif.pas:6772-6795`, independently labels the transform table
as translation plus Havok quaternion. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/H/hkpCompressedMeshShape.h:30-112` and
`include/RE/H/hkQsTransform.h:8-16`, declares analogous runtime arrays but does
not establish serialized conversion or application. ADR-0028 records why the
implemented formula remains a normalized diagnostic.
