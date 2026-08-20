# Bounded SSE NIF relational scene graph

- Finding: **F-082**
- Scope: common NiAVObject prefix and NiNode child-edge topology only
- Runtime launch: none

## Boundary

This slice consumes a validated
[canonical SSE NIF block directory](sse-nif-block-directory.md). It decodes the
common `NiObjectNET`/`NiAVObject` prefix for the 43 registered NiAVObject
descendants in the pinned Nifly factory: 19 node types, 20 ordinary leaf types,
and four `BSTriShape`-family leaves. For every known node it also decodes the
common `NiNode` child and effect arrays.

Twelve suffix-free or exactly bounded node layouts are fully consumed. The
original five are `NiNode`, `NiBone`, `BSFadeNode`, `BSLeafAnimNode`, and
`BSTreeNode`; the seven F-086 layouts are documented in the
[suffix note](sse-nif-node-suffixes.md). Seven known node suffixes remain
explicit unsupported payload. Leaf suffixes are deliberately opaque. Other
directory blocks retain their exact type and extent.

`RelationallyComplete()` therefore means only that every footer root and every
root-reachable `childReferences` target has a proven NiAVObject prefix and that
the parent graph is valid. It does **not** validate leaf payload suffixes and
does not imply collision, asset, attachment, enabled-state, or query readiness.

## Pinned format evidence

**Confirmed:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes the serialized contract:

- `include/Objects.hpp:14-50` and `src/Objects.cpp:12-80` define
  `NiObjectNET`, then canonical-SSE `NiAVObject` flags, translation, row-major
  3-by-3 rotation, scale, and collision reference;
- `include/Nodes.hpp:13-68` and `src/Nodes.cpp:11-56` define the common
  `NiNode` child/effect arrays, suffix-free `NiBone`/`BSFadeNode`/
  `BSLeafAnimNode`, and `BSTreeNode`'s two bone-reference arrays;
- `include/BasicTypes.hpp:875-887` defines 32-bit counted reference arrays;
- `include/Object3d.hpp:89-106,488-500,1012-1035` defines the vector,
  row-major matrix, transform order, nonzero-scale, and invertible-rotation
  invariants; and
- `src/Factory.cpp` plus the node and geometry inheritance declarations define
  the closed 43-type NiAVObject set. The four `BSTriShape` descendants manually
  serialize the same prefix through `collisionRef`; their layout diverges only
  afterward.

Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` corroborates the runtime inheritance
and field roles in `include/RE/N/NiObjectNET.h:12-60`,
`include/RE/N/NiAVObject.h:49-171`, `include/RE/N/NiNode.h:11-86`, and
`include/RE/B/BSFadeNode.h:10-80`. It is supporting runtime-layout evidence,
not the serialized-byte-order source.

The implementation is independently written and neither links nor copies
Nifly or CommonLib.

## Implemented relational contract

**Confirmed by project-authored tests:** every string or block reference must
be null (`0xFFFFFFFF`) or in range; counted arrays are checked and bounded before
allocation. One conservative eight-MiB graph-wide budget additionally covers
copied type/string metadata, fixed block/root state, every reference array,
parent/reachability data, incomplete rows, and bounded traversal scratch.
`decodedStorageLimit` fails before an over-budget allocation and
`allocationFailure` preserves the result-returning API. These are project
policies, not NIF-format limits. All 13 transform floats must be finite, scale
must be nonzero, and
the serialized rotation matrix must not have an exactly zero determinant. No
invented epsilon is applied.

Only `childReferences` create parent edges and root reachability. Controller,
extra-data, collision, effect, and `BSTreeNode` bone references never do.
Self/multi-node cycles, repeated child parents, duplicate footer roots, roots
with parents, and a child known exactly to be non-NiAVObject are rejected.
Unknown child/root types and root-reachable known nodes with opaque subtype
suffixes return `incompleteUnsupportedTraversal`; unsupported orphan subgraphs
are retained but do not make the root traversal incomplete. Known AV leaves are
valid roots and child targets after their common prefix is validated.

The public API and explicit relational-completeness warning are in
`offline/include/ogc/NifSceneGraph.h:17-227`. The closed type sets, strict prefix
decoder, transform invariants, and topology checks are in
`offline/src/NifSceneGraph.cpp:16-937`. Synthetic classification, malformed,
transform, root, parent, cycle, reference-category, leaf, unsupported-node, and
orphan coverage is in `offline/tests/NifSceneGraphTests.cpp:267-1044`.

## Validation

The final exact four-job build passed all 13 CTest targets. The dedicated target
classifies all 43 registered AV types, proves `NiBone` is handled as an exact
suffix-free node, and proves an unknown name merely beginning with `bhk` remains
unresolved rather than being inferred non-AV. An aggregate hostile-count fixture
also proves that three individually permitted reference arrays cannot bypass the
shared storage budget.

A separate bounded private run reused the exact F-077/F-079 four-file hashes,
explicit Meshes1-then-Meshes0 order, and pinned LZ4 1.10.0. The same 12,185
generic bases produced 8,141 distinct normalized model paths: 8,135 found
(925 Meshes1, 7,210 Meshes0), six known misses, and zero read or directory
error. Every found file had exactly one root; all 8,135 roots decoded exactly
with the F-077 distribution (`BSFadeNode` 7,985, `BSLeafAnimNode` 114,
`BSTreeNode` 35, `NiNode` 1).

Before F-086, the production decoder returned `ready` for 7,504 files and
`incompleteUnsupportedTraversal` for 631. Across all files it classified:

- 15,691 exact node blocks: 7,985 `BSFadeNode`, 114 `BSLeafAnimNode`, 35
  `BSTreeNode`, and 7,557 `NiNode`;
- 32,295 common-prefix AV leaf blocks;
- 1,189 root-reachable known-node prefixes with opaque suffixes, comprising
  `BSBlastNode` 10, `BSDamageStage` 10, `BSMultiBoundNode` 195,
  `BSOrderedNode` 137, `BSValueNode` 147, `NiBillboardNode` 598, and
  `NiSwitchNode` 92; and
- 179,587 fully opaque non-AV/unknown blocks.

There were zero malformed transform, reference, root, parent, or cycle status
results and zero unsupported-node orphans. The measured asset/parse pass was
269 ms; the complete disposable process took 1.12 seconds at 735,840 KiB peak
RSS. These are host observations, not performance guarantees. No asset was
extracted or retained; the temporary source, executable, and decoded bytes were
deleted after the run.

After the seven F-086 suffix decoders landed, the F-085 disposable harness
reused the same inputs and returned all 8,135 files graph-ready, with zero
incomplete or malformed result. The former counts remain above as the
reproducible reason those seven families were selected.

## Consequence

This slice settles transform, twelve node suffix layouts, and child topology
without pretending to settle scene construction. Runtime node behavior,
collision-object/body/shape payload meaning, world-transform composition,
compressed-mesh conversion, MOPP execution, material/filter rules, attachment,
enabled state, and deterministic query order remain separate prerequisites.
