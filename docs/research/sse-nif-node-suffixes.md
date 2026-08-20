# Canonical SSE reached node suffixes

- Finding: **F-086**
- Scope: seven stock-reached `NiNode` subtype suffixes
- Runtime launch: none

## Confirmed serialized layouts

Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` defines the following
little-endian suffixes after the common canonical-SSE `NiNode` child/effect
arrays:

| Type | Bytes | Field order |
|---|---:|---|
| `BSBlastNode` | 3 | `u8 min`, `u8 max`, `u8 current` |
| `BSDamageStage` | 3 | inherited `u8 min`, `u8 max`, `u8 current` |
| `BSMultiBoundNode` | 8 | `u32 multiBoundRef`, `u32 cullingMode` |
| `BSOrderedNode` | 17 | four `f32 alphaSortBound`, raw `u8 isStaticBound` |
| `BSValueNode` | 5 | `i32 value`, `u8 valueFlags` |
| `NiBillboardNode` | 2 | `u16 billboardMode` |
| `NiSwitchNode` | 6 | `u16 flags`, `u32 index` |

Nifly's `BSMultiBoundNode` culling mode is gated on user version `>=12`; it is
therefore present in the accepted SSE tuple, user `12` and stream `100`. The
other six suffixes have no subtype-specific version gate. `BSBlastNode` and
`BSDamageStage` add nothing after their inherited `BSRangeNode` serialization.

The exact source seams are `include/Nodes.hpp:33-79,117-150,198-226,284-315`,
`src/Nodes.cpp:33-36,59-62,84-118,129-133,185-193`, and
`include/BasicTypes.hpp:427-466,551-565,792-809` at the pinned commit.

## Implemented boundary

**Confirmed by project-authored tests:** `NifSceneGraph` exposes each suffix as
a typed alternative retaining the raw integer, flag, selector, reference, and
Boolean byte values. It requires exact EOF, rejects every truncated suffix,
requires finite ordered-bound floats, and accepts only null or in-range
multibound references. It does not invent enum domains, range ordering, switch
index bounds, or Boolean normalization.

Only the inherited `childReferences` array contributes parent and reachability
edges. `multiBoundRef` is an auxiliary reference to a non-AV `BSMultiBound`;
the switch index is a scalar. Neither becomes a scene edge. Exact serialized
decoding therefore clears relational incompleteness without claiming the
runtime meaning of selection, range stages, billboarding, value flags,
ordering, or multibound culling.

The API is in `offline/include/ogc/NifSceneGraph.h:20-220`, decoding is in
`offline/src/NifSceneGraph.cpp:178-470`, and synthetic coverage is in
`offline/tests/NifSceneGraphTests.cpp:538-772`.

## Validation

The exact four-job build passed all 13 CTest targets. Dedicated fixtures cover
sentinel raw values, both inherited range-node names, every strict suffix
prefix, trailing bytes, all four non-finite ordered-bound positions, null,
valid, and out-of-range multibound references, and proof that multibound and
switch fields do not affect parentage or reachability.

The disposable F-085 read-only harness then reused the unchanged F-077 input
hashes and Meshes1-before-Meshes0 order. All 8,135 found files were graph-ready,
with zero incomplete or malformed result. This clears the previous 631
incomplete files and all 1,189 reached suffix occurrences. No asset was
extracted or retained.

## Explicit semantic boundary

**Unknown:** Skyrim's child visibility/selection rules for range and switch
nodes, billboard transform, value adjustment, ordered-node behavior, and
multibound culling remain unproven. `RelationallyComplete()` is still only a
serialized prefix/suffix and child-topology statement. It is not collision,
attachment, enabled-state, world-transform, or scene readiness.
