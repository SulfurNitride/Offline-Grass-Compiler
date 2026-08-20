# SSE NIF collision loader-conversion experiment

- Status: **Designed, not run**
- Evidence basis: **F-084, F-085, F-086, F-087, F-088**
- Runtime target: Skyrim SE `1.6.1170.0`

## Objective

Determine how Skyrim's native NIF loader converts the exact serialized
compressed-MOPP chain documented in
[Canonical SSE compressed-MOPP collision chain](../research/sse-nif-compressed-mopp-collision.md)
into the runtime layouts corroborated by pinned CommonLibSSE-NG.

This experiment must distinguish conversion evidence from Havok behavior. It
may close field-to-field loader mappings; it cannot by itself prove MOPP opcode
semantics, compressed-triangle reconstruction, hit ordering, material collision
behavior, or rendering/collision equivalence.

## Entering evidence

**Confirmed serialized facts:** pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` supplies exact block order, field
widths, version gates, counted arrays, and reference roles.

**Confirmed runtime layouts:** pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` exposes:

- MOPP code/data pointers, data size, code-info copy, and child shape;
- compressed-mesh material arrays with runtime `u32`, `u16`, and `u8` widths;
- 48-byte transforms with scale;
- 16-byte big triangles with transform index; and
- packed runtime mesh-filter information followed by material ID.

**Unknown:** the native loader operations connecting those two representations.

## Prerequisites

Before running, the selected winning base/model requests must pass the bounded
[collision-asset catalog](../research/sse-nif-collision-asset-catalog.md).
That catalog proves only ordered asset selection, exact serialized ownership,
and localized diagnostics; it does not make a NIF scene-ready or validate the
native loader.

The experiment itself still requires:

1. the canonical block-directory and relational NiAV graph must validate the
   selected input and identify the exact collision owner;
2. the serialized collision-chain decoder must consume every selected block to
   exact EOF and report only conversion blockers;
3. a bounded native probe must identify the corresponding loaded wrapper,
   MOPP, compressed shape, and shape-data objects without changing their
   construction; and
4. all capture structures must be fixed-width, count-bounded, and copied before
   the source objects can be released.

Do not infer object identity from allocation adjacency or vtable similarity.
Resolve the native chain through the loaded collision object's actual links and
verify the expected runtime types.

## Safety and isolation

Run only in the existing isolated test installation, isolated Proton prefix,
and headless Gamescope session. Do not use the Steam or Fluorine prefix. Do not
edit a BSA, plugin, game executable, stock NIF, or shared configuration.

Keep all selected asset identifiers, decoded bytes, native memory dumps, and
probe logs under a new timestamped ignored `captures/private/` directory. Do
not commit or redistribute proprietary bytes. Record SHA-256 and size for the
game executable, loaded DLLs, INIs, plugin list, selected NIF, probe binary,
and manifest before launch, and verify the same values after cleanup.

Prefer passive observation of one unchanged input. A controlled NIF variant is
permitted only if it is project-authored or separately licensed, passes the
strict decoder, differs at an explicitly listed field, and is installed only
inside the isolated tree. Never mutate opaque MOPP bytecode merely to obtain a
different sentinel.

## Input selection

Select at least two privately held inputs that independently satisfy the exact
dominant chain and have different nontrivial serialized values. The selection
pass may record only hashes, type/count summaries, and the fields required to
distinguish mappings. It must not publish paths or bytes.

The pair should collectively contain, where naturally available:

- nonempty MOPP data and distinct scale/offset values;
- at least one nonempty compressed chunk;
- more than one material-table width or material record;
- a nonidentity serialized transform or chunk transform index; and
- at least one big triangle if the private inventory contains one.

Absence of a distinguishing value leaves that mapping unresolved; it is not
permission to fabricate opaque data.

## Capture points and fields

For each selected NIF, capture once after native load/link completion and before
world attachment, then again after the collision body is constructed but before
it enters a live simulation. Record exact object/type identities so the two
phases cannot be confused.

### Wrapper and reference chain

Record the loaded scene owner, `bhkCollisionObject`, rigid-body wrapper, MOPP
shape, compressed-mesh wrapper, and compressed data object. Compare resolved
native links to every serialized child and pointer ref. This can establish
loader link resolution; it does not establish ownership or lifetime policy.

### Rigid-body conversion

Compare serialized translation, quaternion, center, inertia, mass, damping,
friction, response, quality, filter, and shape link to the corresponding
constructed values when an exact native field is available. Capture the native
world-scale and inverse globals in the same run. Report raw float bits and any
observed arithmetic relation separately; do not label a scale or unit rule
confirmed from a single coincidental value.

### MOPP conversion

Record runtime MOPP byte count and hash of its byte span, `codeInfoCopy`, child
shape identity, and any separately addressable code metadata. Compare them to
serialized `code`, scale, offset, build type, byte count, and byte hash.

Do not execute or decode MOPP instructions in this experiment. A matching byte
hash proves copying/preservation only.

### Compressed-mesh conversion

Capture exact counts, element widths, and raw integer/float bits for:

- runtime `materials`, `materials16`, and `materials8`;
- mesh/named material records and packed filter information;
- runtime transforms, including their scale vector;
- big vertices and 16-byte big triangles;
- chunks and their vertex/index/strip/welding arrays;
- convex-piece and named-material arrays;
- bounds, radius, error, masks, and default filter information; and
- the compressed shape's child/data and target identities.

For every array, require count agreement with the live container before
copying, checked byte multiplication, a conservative global byte cap, and a
second unchanged count read after copying. Abort the observation if the object
mutates during capture.

## Required comparisons

Produce a field-by-field table with one of these labels only:

- `bitIdentical`;
- `exactNarrowing`;
- `exactReordering`;
- `constantInserted`;
- `derivedByObservedFormula`;
- `notRepresented`;
- `ambiguous`; or
- `unavailable`.

The decisive conversions are:

1. whether serialized `mat16`/`mat8` `u32` values are narrowed, indexed, or
   ignored;
2. how `{materialID, layer, flagsAndParts, group}` becomes runtime material and
   packed filter information;
3. what scale is inserted into each 32-byte serialized transform;
4. how the runtime big-triangle transform index is selected when the serialized
   12-byte record has no such field;
5. how `numNamedMat` and `numConvexPieceA` relate to constructed runtime arrays;
6. whether chunk arrays are copied, repacked, or decompressed during load;
7. how MOPP scale/offset/code/data become `codeInfoCopy` and runtime data; and
8. how rigid and compressed-shape transforms/scales relate to the native world
   scale.

Hash equality alone is insufficient for structured arrays if element width or
order differs. Preserve both the raw serialized field table and the normalized
runtime table in the private manifest.

## Repetition and controls

Load each unchanged input in three fresh processes. Alternate input order and
require identical serialized hashes, runtime type chain, counts, field values,
and array hashes across all repetitions. A capture is invalid if:

- any pre-run input hash differs;
- the expected native type chain is absent;
- an array count changes during copying;
- the probe causes an additional construction/link pass;
- an object is captured before link completion; or
- the process reports a native loader error.

Preserve invalid-run diagnostics privately, but do not use them to select a
conversion rule.

## Decision rules

A loader conversion may become **Confirmed** only when:

1. both serialized and runtime sides are identified by exact type and owner;
2. at least two distinguishing inputs and all valid repetitions agree;
3. the proposed mapping accounts for every compared element, not only counts;
4. no alternative mapping fits the observed values; and
5. pre/post hashes prove that the probe did not alter the inputs.

Keep a field **Unknown** if the inputs lack distinguishing values, an inserted
value could come from allocator state, a runtime field changes across fresh
processes, or only an aggregate/hash can be observed.

Even a fully confirmed loader mapping does not authorize scene queries. MOPP
instruction interpretation, compressed primitive reconstruction, filter
behavior, transform composition, native hit ordering, and collision equivalence
require separate bounded validation.

## Cleanup

After every run, terminate the isolated process, remove only probe-created
files from the explicit isolated paths, restore any preexisting private capture
configuration byte-for-byte, and recompute all manifest hashes. A restoration
mismatch blocks promotion of every result from that run.

Only the evidence-labelled mapping summary, exact commit citations, aggregate
counts, and non-sensitive hashes may enter the public record. All proprietary
asset bytes and native memory remain private and ignored.
