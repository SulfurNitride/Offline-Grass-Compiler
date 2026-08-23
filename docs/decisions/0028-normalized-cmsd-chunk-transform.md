# ADR-0028: Project-normalized CMSD chunk transforms

Date: 2026-08-23

## Status

Accepted for the bounded CMSD-local diagnostic only. Native loader conversion,
Havok units/arithmetic, rigid-body composition, MOPP execution, scene
membership, and collision queries remain unsupported.

## Context

ADR-0019 originally accepted only the PyNifly `0xFFFF` no-transform tool
convention. In the controlled Skyrim.esm-plus-Update.esm demand-filtered stock
census, all 205 attempted CMSD assets stopped at a non-sentinel chunk
`transformIndex`, producing zero local triangles. The parsed record already
retains the transform table as serialized translation XYZW plus quaternion
XYZW values, and the chunk retains its 16-bit index.

Pinned serialization sources establish those field layouts and ordering but
do not establish Skyrim's serialized-to-`hkQsTransform` conversion or point
application. A labelled project normalization can advance the offline
authoring diagnostic without claiming that missing engine boundary.

## Decision

The CMSD-local decoder uses convention
`normalized-cmsd-chunk-transform-v1-xyzw`:

- `0xFFFF` keeps the existing untransformed path bit-for-bit;
- another index must address the parsed transform table or the entire decode
  fails with `invalidIndex`;
- selected translation XYZ and quaternion XYZW must be finite;
- an exact-zero quaternion norm is explicitly `unsupportedTransform`;
- the quaternion is algebraically normalized in binary64 using
  `2 / (x*x + y*y + z*z + w*w)`, then converted to the standard active,
  right-handed, row-major column-vector matrix;
- the project formula is
  `p = transform.translation.xyz + R(q) *
  (chunk.translation.xyz + float(u16_xyz) / 1000.0f)`;
- quantized chunk coordinates retain their existing binary32 expression;
  transform application uses ordered binary64 intermediates followed by
  finite binary32 range/conversion checks;
- transform records count toward aggregate input-element and input-byte caps;
- unreferenced transforms are charged as input but are not interpreted;
- big triangles remain in their existing direct local table, while non-sentinel
  chunk-reference linkage remains unsupported.

No normalization tolerance, host trigonometry, native scale, transform
composition beyond one selected chunk record, or fallback approximation is
introduced. The convention string, public schema-6 selection event, and
documentation make the project-owned boundary explicit. Catalog-only remains
schema 3.

## Consequences

The same controlled two-master census now decodes all 205 attempted assets and
materializes 41,162 normalized local triangles from 307 charged transform
records. This is **Confirmed project behavior**, not evidence that the triangle
positions or ordering are Skyrim/Havok-equivalent. Existing
`compressedMeshReconstructionUnknown` semantic blockers remain attached and
the compiler still does not consume these triangles as a native collision
scene.

At this checkpoint the opt-in placement summary reached substantially more work
but failed its existing retained-string policy near the end of the stock
corpus; no partial manifest was published. ADR-0029 subsequently closes that
separate compact-summary prerequisite and does not widen this transform
decision.

## Evidence

- Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
  `include/bhk.hpp:288-338,1113-1145` and `src/bhk.cpp:629-655`, establishes
  serialized transform/chunk fields and ordering.
- xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `Core/wbDataFormatNifTypes.pas:1714-1719` and
  `Core/wbDataFormatNif.pas:6772-6795`, independently identifies the transform
  table as translation plus Havok quaternion and the chunk table relation.
- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/H/hkpCompressedMeshShape.h:30-112` and
  `include/RE/H/hkQsTransform.h:8-16`, confirms analogous runtime table/index
  layouts only; it does not establish conversion or arithmetic.
- Project behavior is implemented in
  `offline/src/NifCompressedMeshGeometry.cpp` and covered by
  `offline/tests/NifCompressedMeshGeometryTests.cpp` plus the bounded stock
  census recorded in `docs/build-report.md`.
