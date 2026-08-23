# SSE NIF collision loader-conversion experiment

- Status: **Phase A selector/catalog complete; direct Demand capture through
  schema-13 primitive quaternion/source equivalence complete; inherited-
  container and metadata ownership boundaries retained; general conversion
  remains blocked on source-divergent evidence**
- Evidence basis: **F-084, F-085, F-086, F-087, F-088, F-091, F-092, F-093,
  F-094, F-095, F-096, F-097, F-099, F-121 through F-129**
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

## Direct production Demand capture result

**Confirmed:** The opt-in `GrassOracle 0.3.39` collision mode accepts one
strict private relative `meshes/*.nif` path, skips the ordinary grass hooks and
fixture, and calls the pinned `RE::BSModelDB::Demand` production entry point
(`RELOCATION_ID(74040,75782)`) after `kDataLoaded`. It retains the returned
`NiPointer<NiNode>`, defers one game task before traversal, and never attaches
or mutates the graph. The final 0.3.39 captures used the hardened isolated
runner, which verifies the audited Skyrim, source/overlay `GrassOracle.dll`,
and Address Library hashes, accepts only non-ready evidence statuses, and uses
a fresh dedicated Proton prefix/overlay for each process. The historical
0.3.38 captures used the earlier runner revision before those plugin/status
gates; that distinction does not change probe semantics.

**Controlled result:** Three valid sequential fresh processes were retained for
each of the two operator-supplied private serialized-ready selections from
Phase A; the runner does not independently bind model paths to the private
manifest. One additional group-0 repeat was retained privately but excluded
because its diagnostic `collision_flags` differed, so the independent
exact-three summarizer did not treat that four-run set as agreement. The six
valid runs returned a root with `root_parent_null:true`, one scene object, one
collision owner, the
selected `bhkRigidBody`/`bhkRigidBodyT` wrapper, an exact `hkpRigidBody` vtable,
and `body_world_null:true`. Every native root shape was present and reported
runtime `hkpShapeType::kMOPP` (`10`). Identity-only capture matched the exact
headerless `hkScaledMoppBvTreeShape` vtable at Skyrim module RVA `0x19f2438`
and AE Address Library ID `240701`; bounded RTTI reported
`.?AVhkScaledMoppBvTreeShape@@` with seven base descriptors. The pinned
checkout has no concrete scaled-shape layout, so the capture remains
`unsupported-type` with no MOPP-child or compressed-mesh link. The runner
accepts only non-ready partial evidence statuses and rejects a `ready` status
in this experiment. The three runs per input agree on all bounded identity
fields and diagnostic digests; private logs are the only records containing
explicit model paths.

**Interpretation:** This confirms a callable direct production entry point and
a repeatable partial unattached graph, not a link-complete native conversion.
No serialized-to-native field mapping is promoted. The smallest decisive next
step is an exact runtime identity or loader post-processing boundary for this
`kMOPP` root. A guessed vtable cast/hook, MOPP execution, triangle
reconstruction, scene attachment, collision query, or query-order claim is
explicitly out of scope.

## Immediate scaled-root container boundary

**Confirmed:** `GrassOracle 0.3.40` extends the identity-only record with a
bounded inherited-container probe. After exact `hkScaledMoppBvTreeShape`
identity, it reads virtual slot `04` (`hkpShape::GetContainer`), requires the
target to be in audited Skyrim code, calls it without attaching or mutating the
returned graph, and checks a readable `hkpShapeContainer` prefix. It compares
the returned module-relative vtable against the pinned
`hkpSingleShapeContainer` (AE `227229`) and `hkpShapeContainer` (AE `227227`)
candidates. The pinned single-container declaration identifies the only
candidate that could authorize a future `+0x8` child read and later
compressed-wrapper checks; this milestone stops at container identity.

**Controlled result:** Six sequential fresh processes (three per selected
private serialized-ready input) agree on root identity and return a readable
container pointer with container vtable RVA `0xEE6360`. That vtable matches
neither pinned candidate. The probe records `container_present:true` with an
`unmatched` type/match, emits `unsupported-type`, and does not read a child,
scaled fields, MOPP bytes, or compressed-shape fields. The exact-three
normalized-summary SHA-256 values are
`05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` and
`2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791`.

**Conclusion:** **Confirmed:** the inherited accessor is callable and its
returned container identity is stable across the six fresh processes.
**Unknown:** the concrete class/layout behind RVA `0xEE6360`, child ownership,
scaled-object size, and the serialized-wrapper/post-processing boundary. The
smallest decisive next step is bounded loaded-code capture covering two
independent constructor/destructor/accessor paths for the scaled/container
objects, with module-relative RVAs and hashes; no vtable proximity or
base-layout assumption is safe. This result does not establish Havok semantics,
triangles, scene membership, attachment, or query behavior.

## Static scaled-shape image packet

**Confirmed:** The audited `SkyrimSE.exe` hash is
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`. PE RVA
`0x19F2438` is the exact `.rdata` vtable whose 15 entries match the runtime
target prefix. Its preceding strict x64 COL at RVA `0x1BC8550` names
`.?AVhkScaledMoppBvTreeShape@@` and seven bases through `hkpShape`, with
`mdisp=0`, `pdisp=-1`, and `vdisp=0` for every listed descriptor.

**Unknown:** The 14 on-disk `.text` target windows are packed and do not yield
trustworthy x64 instruction streams, so no constructor/destructor, allocation
size, child offset, scale field, or ownership relation is promoted. The exact
static evidence requirement remains open: capture two independent loaded-code
paths with module-relative RVAs/hashes and matching field semantics before any
runtime layout read. This packet does not establish conversion, MOPP semantics,
triangles, scene membership, attachment, or queries.

## Schema-4 loaded-code boundary result

**Confirmed:** `GrassOracle 0.3.41` adds a collision-only schema-4 record for
loaded code ranges. A range is retained only when the target is inside the
audited executable image and Windows x64 `RtlLookupFunctionEntry` returns an
exact checked runtime-function interval. Each interval is bounded at 256 KiB,
the aggregate is bounded at 4 MiB, and the digest is computed from a bounded
in-memory copy. The compatibility `raw_dump_written` field is permanently
`false`; neither plugin nor runner writes raw code. The probe continues to call only the exact inherited GetContainer
accessor; it does not invoke an unknown container virtual or read any child.

**Controlled result:** Six sequential fresh processes, three per selected
private serialized-ready input, reached the exact scaled root identity but
produced no bounded code range. The GetContainer target at RVA `0x0B21760`
has no matching entry in the audited PE `.pdata`, and the returned container
vtable was not retained as an in-module identity in these runs. The captures
remain `unsupported-type` with no loaded bytes, child data, or ready result.
The bounded project-authored PE32+ checker reports 120080 exception-directory
entries and zero coverage for that target; it emits aggregate metadata only.
Exact-three groups from fresh runs `final6-0-02/04/05` and
`final6-1-01/03/04` independently agree; their normalized-summary digests are
`9de8d5986e64b06f981fc6097ff4e39db7784fca47546ed9fcc1398f1d3c840a` and
`85450e129992e2d2eadf64fe6204571e43f8d4229aa310c9b9232522f216f3d0`.
Other fresh repetitions differed in diagnostic `collision_flags` and were not
used as agreement groups.

**Conclusion:** **Confirmed:** the range boundary fails closed when unwind
metadata is absent; the loaded function extent, concrete container, child
ownership, and two-path relationship remain **Unknown**. The smallest next
experiment is an audited loaded-code source that provides an exact range for
the accessor, followed by a second independent loaded-code path. Fixed-length
scans, `ret` heuristics, packed on-disk bytes, unknown virtual calls, casts,
child reads, MOPP execution, triangle reconstruction, and collision queries
remain out of scope.

## External loaded-memory window attempt

**Confirmed:** The runner now has a separate opt-in observer,
`tools/capture_process_window.py`, for the exact GetContainer target at RVA
`0x0B21760`. It is not a plugin dump path. Immediately after spawn the runner
passes the launcher's expected UID/start time; the observer binds that root
identity, retains a root pidfd where available, and revalidates the root across
every bounded same-user descendant/thread traversal. It requires both matching
Proton prefix variables when a prefix is supplied, verifies the canonical
overlay image and audited executable device/inode plus SHA-256, derives the
loaded PE base from one offset-zero image mapping, requires the complete fixed
window to fit inside one readable/executable image mapping, and reads at most
4096 bytes through read-only `/proc/<pid>/mem`. It rechecks the process/map/image
identity before creating a mode-0600, no-follow, create-new private artifact
through held directory descriptors with fsync and rollback. The private
decoder uses a positive ordinary-instruction allowlist and accepts a complete
leaf only when all reachable direct branches are decoded in-window and
terminate at a near return; unknown, privileged, trap/system, far-return,
indirect, or truncated flow fails closed. Observer termination escalates from
TERM to KILL after a bounded grace period before waiting.

**Controlled result:** The three sequential `final7-0-01` through `final7-0-03`
attempts predate this hardening and remain invalid/non-evidence. One fresh
post-hardening retry (`final7-hardened-01`) reached the collision completion
marker but failed closed before any memory read, retaining only the diagnostic
`expected one descendant image process, found 0`. It produced no loaded-window
binary or metadata; no bytes, window hash, leaf semantics, or function boundary
are claimed. The explicit disposable process/runtime target was cleaned after
the run, and the observer did not match an unrelated global process by name.
**Unknown:** the loaded accessor
bytes, complete leaf semantics, concrete container, child ownership, and
conversion mapping remain unestablished.

The smallest decisive next experiment is a runner-owned PID handoff or
supervision arrangement that preserves the descendant and canonical-overlay
identity gates. A process-name/global scan is not an acceptable substitute.
This remains an offline/native-loader evidence boundary only; it does not
establish MOPP execution, triangles, scene membership, attachment, or queries.

## Metadata-only process ownership census

**Confirmed implementation:** The explicit
`--diagnose-process-ownership` runner mode is separate from and mutually
exclusive with `--capture-loaded-window`. It verifies the held/hash-checked
overlay executable, exact map device/major/minor/inode identity, one
offset-zero image base, PE/image target containment, canonical Proton prefix
variables, and launcher UID/start-time/pidfd identity. It samples bounded
same-UID global `/proc` entries and complete bounded process-thread child lists,
then records only normalized descendant, process-group, session, cgroup, and
parent-chain relations. It does not read process memory, disassemble, invoke
unknown code, or emit raw mapping/environment/cmdline data.

**Controlled result:** Two pre-fix disposable launches reached the collision
completion marker but failed before producing census metadata: one treated an
unrelated deleted map as fatal and the other rejected an unrelated map with an
out-of-range (>uint32) offset outside per-process churn handling. These are
retained as invalid implementation diagnostics. The one post-fix run completed
with schema-1 `no-exact-match`, 173 samples, no file-backed exact image inode
match (zero exact image observations), zero exact-prefix observations, zero
candidates, `scan_capped:false`, and 4,157 bounded churn skips. Its private `ProcessOwnership.json` contains no raw paths,
environment, command line, or memory bytes. No kernel ownership relation was
observed.

The current diagnostic implementation additionally streams `/proc` entries and
charges aggregate PID/thread/child/map/metadata/deadline budgets, resets
stability after zero-match samples, verifies the full launcher record in parent
chains, and rechecks candidate identity after collecting relation fields. A
resource/deadline cap is explicitly inconclusive rather than a complete
`no-exact-match`. These hardening changes postdate the 173-sample run; that
historical private result remains unchanged and was not rerun. Remaining byte
budgets are preflighted before reads, map/child counts are charged before
parser materialization, and the runner removes observer-ready metadata on an
abnormal trap until final validation and cleanup establish success.

**Conclusion:** **Confirmed:** global metadata sampling did not find the exact
fresh-prefix/overlay image in this run, and no process-name match was used.
**Unknown:** whether the image was too short-lived, mapped under transient or
deleted identity, or inaccessible through required metadata files. The smallest
next experiment is a runner-created ownership primitive or pre-launch
supervisor/cgroup scope that binds the exact process while preserving all image,
prefix, UID/start-time, and no-memory gates. This census does not establish
loaded code, container child/layout, native ownership, MOPP, compressed mesh,
triangles, queries, or loader equivalence.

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

## Phase-A selector result

**Confirmed:** `BuildNifCollisionAssetRequests` now joins the exact
first-reference-ordered winning generic-model inventory to the resolver-bound
live `WinningRecordIndex`, with duplicate/provenance/type validation and
bounded request storage. The explicit
`offline_nif_collision_asset_select` diagnostic then passes those requests to
the ordered asset providers and existing directory/graph/chain catalog. Its
public output is aggregate diagnostic NDJSON; an explicit ignored private
manifest is required for model paths, source locations, hashes, and serialized
field summaries. The diagnostic stream is separate from the compile-plan
schema-1 execution event contract.

The pinned-LZ4 read-only Skyrim.esm-plus-Update.esm run, with Meshes1 before
Meshes0, produced 12,185 selected model requests, 8,141 distinct assets, 8,135
decoded assets, six missing assets, 49,175 reachable AV objects, 7,917
collision owners, and 5,722 serialized-ready owner results. Two private
serialized-ready dominant-chain inputs were retained only as path/FormKey,
hash, and bounded field summaries. They differ in rigid wrapper name, MOPP
opaque size/hash/offset bits, and compressed transform/chunk counts. No raw
asset bytes enter public documentation. One selected chain has 1,271 big
vertices and 1,901 big triangles; the other has three chunk transform indices
(`0,1,2`). Both expose zero serialized material-width arrays, named materials,
and convex pieces, so those mappings remain unresolved rather than inferred.

## Phase-B seam audit

The exact direct production entry point is now established as a callable
diagnostic path, but the returned graph is not link-complete for the selected
collision chains. The pinned CommonLib declarations expose the relevant
`LoadBinary`/`LinkObject` methods and runtime chain fields
(`include/RE/B/bhkCollisionObject.h:15-37`,
`include/RE/B/bhkCompressedMeshShape.h:18-38`,
`include/RE/B/bhkCompressedMeshShapeData.h:15-51`, and
`include/RE/B/BSModelDB.h:11-14` at commit
`b93280e832f263dbef44e44cbe2936622a02f91a`). The project wrapper records the
exact relocation from the pinned source at `src/BSModelDBDemand.cpp:5-15`.
The remaining blocker is concrete runtime identity/post-processing after
Demand, not permission to guess a hook.

Do not infer object identity from allocation adjacency or vtable similarity.
Resolve the native chain through the loaded collision object's actual links and
verify the expected runtime types.

## Safety and isolation

Run only in the existing isolated test installation, isolated Proton prefix,
and headless Gamescope session. Do not use the Steam or Fluorine prefix. Do not
edit a BSA, plugin, game executable, stock NIF, or shared configuration.

Keep selected asset identifiers, decoded bytes, any separately designed future
raw artifacts, and probe logs under a new timestamped ignored
`captures/private/` directory. The 0.3.41 probe itself writes no native code
bytes; a future raw capture requires a separate contained mechanism. Do not
commit or redistribute proprietary bytes. The operator must record SHA-256
and size for the game executable, loaded DLLs, INIs, plugin list, selected NIF,
probe binary, and serialized manifest before launch and verify the same values
after cleanup. The generic runner independently gates only the audited
executable, source/overlay probe DLL, Address Library, and isolated filesystem;
it cannot observe the archive bytes behind a relative model path, so the
selected-NIF/manifest correspondence remains an operator-controlled private
assertion rather than a runner-enforced hash claim.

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
## 2026-08-23 schema-5 direct-capsule field result

**Confirmed:** `GrassOracle 0.3.45` adds a separate exact direct-capsule path.
The root must match the pinned AE `hkpCapsuleShape` vtable (Address Library ID
227306); the probe captures only the declared 18-slot vtable prefix, bounded
RTTI, inherited radius, two declared vector fields, and the relocated world-
scale globals. It performs no attachment, mutation, or query. Ready capsule
records require empty MOPP fields and arrays, so the representations cannot be
silently mixed.

The ignored private selector manifest selected the stock identity-owner input
`meshes/traps/trapdartportsingle01.nif` and retained its exact serialized bits.
Three fresh isolated runs (`20260823-capsule-runtime-07` through `-09`) agree on
semantic digest
`2f531007e5d6ee6a288e4b65a4df6e4f7a1ae1387ec987b157455a3520c14545`.
Serialized radius/XYZ equal native radius/XYZ bit-for-bit, native W equals the
radius, and world scale/inverse are `0x3c6a161e`/`0x428bfb85`.

**Unknown:** This fixture has an identity root-to-owner path. It therefore does
not establish non-identity owner transforms, reference placement, the direction
in which world scale participates in offline game-space geometry, filter
mapping, overlap/raycast behavior, hit ordering, or scene membership. The
smallest next experiment uses a non-identity capsule owner fixture plus bounded
native query evidence; offline work before that gate must retain an explicit
project-normalized label.

## 2026-08-23 schema-6 owner/native-motion transform result

**Confirmed:** GrassOracle 0.3.46 captures exact runtime Ni owner local/world
rotation, translation, and scale bits plus the declared nine rotation and three
translation components from the unattached native rigid body's motion state.
It excludes the fourth lanes of Havok SIMD vectors because pinned declarations
do not make them part of the 3-by-3 matrix or XYZ translation. Ready records
require both transform groups, finite floats, nonzero Ni scales, exact typed
owner/body/shape identity, and the existing capsule/MOPP separation.

The first `treeaspen01.nif` attempt exposed null runtime child slots. The final
traversal treats those serialized-null-equivalent slots as no edge. Three final
aspen runs then agree on `unsupported-type`: the demanded seven-object graph has
no collision owner despite the serialized capsule chain. This is a negative
membership result, not permission to attach the serialized shape offline.

Three final `treepineforest05.nif` runs are ready and agree exactly. The
runtime Ni local/world owner bits and native capsule fields equal their ignored
serialized counterparts. Interpreting the pinned Havok storage as three XYZ
columns, those columns correspond to the Ni world-matrix columns, with maximum
observed absolute component delta `2^-22`. The exact conversion arithmetic,
nonzero translation/scale behavior, later REFR composition, and every native
query/filter/order behavior remain **Unknown**. The smallest decisive follow-up
is a demanded capsule fixture with a nonzero owner translation or scale, then a
bounded native overlap/raycast comparison; no epsilon-based approximation is
promoted by this result.

## 2026-08-23 schema-7 native capsule AABB result

**Confirmed:** After exact shape identity, GrassOracle 0.3.47 calls the pinned
const `hkpCapsuleShape::GetAabbImpl` at positive-zero tolerance with an explicit
identity transform and the exact captured unattached rigid-motion transform.
Both outputs begin as NaN; the record retains only finite, non-inverted XYZ
min/max lanes. AABB fields are mandatory for capsule readiness and forbidden
on MOPP-ready records.

Two distinguishing stock inputs each completed three fresh isolated processes.
`treepineforest05.nif` agrees on semantic digest
`a030bd09656e48e2900b11ef95232cb60cad07cfe395c6b729448d9cf7a93550`;
`treepineforest04.nif` agrees on
`28d40619b1161cdd468d169dfb112a54dacabbf01c608ce68f477b2b6af7c0f4`.
For both groups the native identity bounds exactly match endpoint component
min/max expanded by radius in binary32. Native motion bounds exactly match the
independent `project_f32_v1` sequential-column transform followed by the same
radius expansion. All 24 bound components match per input group.

**Unknown:** These input values do not distinguish every possible binary32
addition association, so the comparator remains project-labelled rather than
asserted as Skyrim's general intermediate algorithm. The experiment does not
establish world-scale direction, nonzero translation/scale, reference
composition, attachment/membership, collision filters, ray or phantom
contacts, returned fractions/normals, or hit order. The smallest next query
experiment uses a project-owned distinguishing capsule/ray fixture or a safe
native local `CastRayImpl` call with exact input/output structures; it must not
attach the body or infer Havok-world semantics.

## 2026-08-23 schema-8 distinguishing capsule-transform result

**Confirmed:** GrassOracle 0.3.48 calls the same exact identity-gated const
capsule AABB virtual with a project-owned orthonormal matrix and nonzero
translation whose input bits are part of the schema. The call remains local,
zero-tolerance, unattached, and non-mutating; output is NaN-initialized and
only finite, non-inverted XYZ min/max bits are retained.

Three fresh `treepineforest05.nif` captures agree on semantic digest
`e17bf99a0be11a706d28fdac28970f4d4a1e2fd29c5f5934b032020a1eef7b8f`;
three `treepineforest04.nif` captures agree on
`8ef21af69c180446c58b1019fea6d3989bdf7a86898df9bd5472c26553c857bf`.
The bounded summarizer enumerates all 15 commutative binary32 addition trees
over translation and three separately rounded column/endpoint products.
Pine05 matches two candidates, pine04 five, and their only common candidate is
`((product0 + product1) + (product2 + translation))`.

**Unknown:** This result is scoped to the enumerated separate-multiply/add
family; it does not independently rule out coincident fused arithmetic. The
pinned CommonLibSSE-NG headers forward-declare but do not define the local
CastRay input/output structures. A query call, attachment, filter conversion,
world membership, reference composition, world-scale behavior, contacts,
fractions/normals, and hit ordering remain unauthorized without new evidence.

## 2026-08-23 schema-9 exact local capsule-ray result

**Confirmed:** A later official CommonLibSSE-NG commit supplies the exact
0x30-byte input layout missing from the pinned dependency, while the pinned
output layouts cover every retained field. A private complete loaded-function-
range audit established the Skyrim slot-8 ABI: shape in RCX, hidden one-byte
`hkBool` result buffer in RDX, input in R8, and output in R9. The raw diagnostic
was removed; only its RVA, size, and SHA-256 are retained. Schema 9 rejects
malformed result bytes and any post-call change to the capsule/body identity or
fields.

Three fixed local rays distinguish a transverse body hit, an offset miss, and
an axial cap hit. Three fresh processes for each of `treepineforest05.nif` and
`treepineforest04.nif` agree exactly on all retained inputs and outputs. Both
return hit/type classes `[body,miss,cap1]`; per-fixture hit fractions and finite
normals repeat exactly, while miss fraction/normal/key sentinels remain
unchanged.

**Inference:** A conventional project-authored binary32 analytic capsule
candidate matches the observed classes. It is not exact: hit-fraction deltas
reach 274 ULP. It must remain diagnostic until native arithmetic is resolved.

**Unknown:** exact fraction and normal arithmetic, tangencies and degeneracies,
nonzero filters, shape transforms and world scale, attached rigid bodies,
broadphase, multiple-hit order, reference/CELL/world membership, and NGIO
equivalence. The smallest decisive follow-up is a bounded distinguishing local
ray corpus that isolates fraction arithmetic; scene integration must remain a
separate experiment.

## 2026-08-23 clean-room local capsule-ray transcription

**Confirmed:** A bounded private semantic audit covered the complete schema-9
main range and its reached local helpers. The resulting clean-room x86 SSE
candidate matches all exact hit/type/fraction/normal/sentinel bits from the two
capsules and three fixed rays on the controlled host. No raw native code was
retained, and the temporary diagnostic was removed before rebuilding the clean
oracle package. Project tests also confirm malformed-input gates, inside-start
miss behavior, sentinel preservation, and explicit reporting of hardware
reciprocal-square-root use.

**Boundary:** The candidate remains outside the catalog, scene provider, CLI,
and CGID paths. The approximate `RSQRTSS` instruction makes normal arithmetic
processor-sensitive, and the existing corpus does not distinguish tangency,
parallel/degenerate, surface-start, maximum-fraction, or arbitrary-input
branches. These behaviors, plus filters, transforms, attachment, broadphase,
multiple-hit order, world membership, and NGIO equivalence remain **Unknown**.
The next experiment is a project-owned schema-10 local-ray corpus spanning
those branches and recording a non-sensitive processor contract.

## 2026-08-23 schema-10 distinguishing local-ray corpus

**Confirmed:** Schema 10 extends the fixed corpus to nine rays and retains each
call's initial output fraction. Three fresh processes per pine fixture agree
exactly. Added outcomes include cap A, inside-start miss, oblique body hit,
a near-axis case, a clipped miss preserving `0.25f`, and a shortened-end
miss. The near-axis case selects the body for pine05 and cap A for pine04. The
standalone x86 SSE candidate matches all 18 exact fractions, normals, types,
and sentinels on the controlled host; the conventional analytic comparator
reaches 169,739 ULP error while retaining the observed classes.

**Boundary:** This closes only the expanded local corpus. A true tangent, the
relative parallel threshold, surface-start construction, zero-length and
degenerate geometry, arbitrary inputs, CPU-independent `RSQRTSS`, nonzero
filters, transforms/world scale, attached bodies, broadphase, multiple-hit
ordering, CELL/world membership, and NGIO equivalence remain **Unknown**. No
catalog, provider, CLI, or CGID path consumes these results.

## 2026-08-23 schema-11 translated-capsule placement slice

**Confirmed selection:** A bounded five-master stock catalog found 252 capsule
owners. Six assets retain a nonzero serialized owner translation and none has
non-unit owner scale. The selected DLC1 fallen branch has one serialized-ready
capsule owner with identity rotation, unit scale, and nonzero translation. The
ignored catalog manifest and private asset inputs are not redistributed.

**Invalid preflight:** One schema-10 launch loaded the selected asset and
showed that its ray result classes differ from the pine-only contract, so the
runner rejected storage. That launch is diagnostic/non-evidence and is not one
of the exact-three group.

**Confirmed controlled result:** Schema 11 makes pine04, pine05, and the
translated branch explicit fixture contracts and rejects every other capsule
path. Three fresh isolated translated-fixture runs agree exactly on semantic
digest `8f1754b708ce5fb929eac009f73172443140e74c90ed22649c955cb37cfc166b`
and normalized-summary SHA-256
`d0f6bdd805c14129f80f1d14e98b2e62609a8575799e0cc74dd72ece96622600`.
The serialized radius/endpoints equal native local fields bit-for-bit. Runtime
Ni owner local/world transforms equal serialized identity/unit/nonzero-
translation fields. The local SSE candidate also matches all nine ray results
exactly on the controlled host.

**Confirmed disambiguation:** Private selector manifest schema 3 exposes the
serialized rigid transform already retained by the parser. A fresh five-master
manifest contains 15,031 rows; all 4,832 binding-level primitive transform rows
have two valid four-component bit arrays and none is malformed. The translated
fixture's serialized rigid translation equals native motion translation
bit-for-bit. Its serialized quaternion has zero XYZ and positive W; native
motion rotation is exact identity. Multiplying owner translation by world
scale happens to produce the same translation bits, but direct serialized-
rigid equality means this is correlation rather than evidence that owner
translation is the loader source.

**Boundary and next experiment:** The new standalone placement candidate
copies serialized rigid translation and accepts only a zero-XYZ, positive-W
serialized quaternion, producing identity rotation. It is not a scene backend.
The smallest next placement experiment captures the exact native rigid-motion
rotation corresponding to an already cataloged nontrivial serialized rigid
quaternion, then distinguishes normalization, sign, layout, and matrix
arithmetic. Until exact repeats establish that domain, general quaternion and
owner/reference composition, body attachment, filter/material mapping,
broadphase, multiple-body order, CELL/world membership, and NGIO equivalence
remain **Unknown**.

## 2026-08-23 schemas 12-13 native quaternion/source boundary

**Confirmed capture boundary:** Schema 12 directly copies the two declared
`hkSweptTransform` rotation quaternions from the already identity-checked,
unattached `hkpRigidBody`. Both arrays are finite/nonzero, enter semantic
hashing, and are mandatory for ready retention. The probe adds no call,
attachment, mutation, or world query. Three fresh runs for each prior capsule
fixture agree exactly; quaternion0 equals quaternion1 within every fixture.
The translated serialized W one ULP below `1.0f` becomes exact native `1.0f`,
while the nontrivial pines move by one to three ULP per component.

**Rejected preflight and exact schema-13 result:** The five-master catalog
selected a stock multi-node capsule with a stronger owner/rigid transform
relationship. One schema-12 preflight was rejected because its ray-result
classes were not yet named and is diagnostic/non-evidence. Schema 13 binds its
fixed result classes; three fresh isolated processes agree on semantic digest
`1dcae327f91bb601df229eac67e1997b555787bf02b8ac67c39098a09959bf5c`
and normalized-summary SHA-256
`65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.
Serialized rigid quaternion components one ULP below signed half become exact
signed halves in both native quaternions. The native motion matrix is the exact
signed-half result.

**Confirmed equivalence, not causality:** Transposing the composed runtime Ni
owner-world matrix into Havok column order also equals the native matrix
exactly. Serialized rigid translation equals native motion translation
directly, while composed owner-world translation multiplied by captured world
scale independently produces the same bits. The experiment therefore cannot
select rigid or owner data as the loader's causal source. A straightforward
binary32 native-quaternion matrix comparator matches all components for three
fixtures but misses three pine04 diagonals, so it is not promoted.

**Boundary and smallest decisive experiment:** General transform-source
selection, quaternion normalization/matrix arithmetic, reference/CELL
composition, attachment, filters/materials, broadphase, ordering, scene
membership, and NGIO equivalence remain **Unknown**. The smallest decisive
experiment requires a Demand-surviving capsule—or controlled project asset—
whose composed owner and serialized rigid transforms predict different native
output. No production path may choose between them beforehand.

## 2026-08-23 schema-14 rigid-translation discriminator

**Confirmed selection:** A bounded full-path comparison of the five-master
capsule catalog ranked a translated stock candidate whose serialized rigid and
composed owner predictions differ. One schema-13 preflight survived Demand but
was rejected before its local-ray classes were named; it remains diagnostic/
non-evidence. Schema 14 explicitly binds the observed hit/type classes and
retains no unknown path.

**Confirmed controlled result:** Three fresh isolated processes agree on
semantic digest
`b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
and normalized-summary SHA-256
`25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.
Serialized rigid translation equals native motion translation directly:
`[0x00000000,0x40AEA6A1,0x3F666DC5]`. Runtime owner-world translation is
`[0x00000000,0x43BF0023,0x427BFFFF]`; multiplying once per component in
binary32 by captured scale `0x3C6A161E` yields Y `0x40AEA6A0` and Z
`0x3F666DC5`. The Y result is the required one-ULP discriminator.

**Conclusion and boundary:** Direct serialized rigid translation is
**Confirmed for the bounded identity-rotation capsule corpus**, and the prior
general component-wise binary32 owner-times-captured-scale rule is disproven.
The exact zero-XYZ quaternion still produces identity rotation, and the local
SSE ray candidate matches all nine new outcomes. General quaternion and
rotation-source conversion, higher-precision causal alternatives, parent/
owner/reference/CELL composition, attachment, filters/materials, broadphase,
ordering, scene membership, and NGIO equivalence remain **Unknown**. No
provider, compile-plan, or CGID behavior is promoted.

## 2026-08-23 controlled rotation-source discriminator

**Confirmed controlled construction:** A private extraction of the exact
pine05 stock asset matches the catalog SHA-256. A bounded patcher verifies the
expected NIF block/type and source words before producing two ignored
derivatives. One changes only the serialized rigid quaternion to identity; the
other changes only the collision-owner Ni rotation to identity. No private or
proprietary asset is committed.

**Confirmed rigid negative control:** Three schema-14 processes using the
identity rigid quaternion and unchanged owner rotation reproduce the original
pine05 semantic digest
`959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
and normalized-summary SHA-256
`a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
Native quaternions, motion rotation/translation, AABBs, shape fields, and all
nine local rays remain bit-for-bit unchanged.

**Confirmed owner positive control:** Three processes using identity owner
rotation and the original rotated rigid quaternion agree on semantic digest
`bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
and normalized-summary SHA-256
`c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
Runtime owner local/world rotation, both native swept quaternions, and native
motion rotation all become exact identity. Motion AABB becomes the previously
confirmed identity AABB; local shape/ray results remain unchanged.

**Conclusion and boundary:** Owner rotation is causal and serialized rigid
quaternion is not for this bounded capsule. Combined with the independent
translation discriminator, the supported placement rule is mixed-source:
owner rotation plus serialized rigid translation. General serialized-Ni-to-
runtime conversion, nonidentity/nested owner composition, reference/CELL
transforms, attachment, filtering, scene membership, and NGIO equivalence
remain **Unknown**. Production paths remain unchanged.

## 2026-08-23 controlled positive-Z quarter turn

**Confirmed construction:** A bounded ignored patcher verified the exact
57,395-byte pine05 source and all nine expected owner-matrix words before
changing only that matrix to row-major `[0,-1,0,1,0,0,0,0,1]`. Source and
derivative SHA-256 values are
`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`
and
`a9807d960c5455996195489f1aaccd31230778ece230b542c4ba4a3df9ea0f79`.
No proprietary bytes or patcher are committed.

**Confirmed result:** Three isolated schema-14 runs agree on semantic digest
`23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
and normalized-summary SHA-256
`1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.
The exact owner matrix survives as runtime Ni local/world rotation. Both native
quaternions are `[0,0,0x3F3504F3,0x3F3504F3]`; native motion columns are
`[0x33800000,0x3F7FFFFF,0,0xBF7FFFFF,0x33800000,0,0,0,0x3F800000]`.

**Conclusion and boundary:** Direct owner-matrix transposition/copying is
disproved for this exact nonidentity input. The isolated placement candidate
may encode this one input/output pair, but other signed permutations, general
conversion arithmetic, nested composition, attachment, scene membership, and
NGIO equivalence remain **Unknown**.

## 2026-08-23 schema-15 same-quaternion motion reset

**Confirmed boundary:** The named pine04 exact capsule resolves the checked
executable `hkpMotion::SetRotation` vtable slot only while unattached. Schema
15 forces exact identity, captures it, reapplies the original captured
quaternion, and captures again. Translation, attachment, shape identity, and
restored quaternion bits are invariant gates. One unwind-range diagnostic was
rejected before mutation and is non-evidence.

**Confirmed exact-three result:** Three corrected runs agree on semantic
digest
`4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
and normalized-summary SHA-256
`70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
Identity produces exact identity. Reapplying the original quaternion restores
both swept quaternions and all nine original motion-matrix bits exactly.

**Conclusion and boundary:** Pine04's three distinguishing diagonal bits are
reproduced by native quaternion setting and are not a separate retained loader
matrix. The native SIMD/operation association, other branches, general owner
conversion, attachment, and scene/query equivalence remain **Unknown**. No
offline production path is promoted.

## 2026-08-23 schema-16 SetRotation target closure

**Confirmed boundary:** The pine04-only reset now requires a bounded closure
from vtable slot `0x0D` to one unwind-described implementation. Two exact
pinned leaf adapters must pass complete reachable Zydis analysis, terminate in
one external direct tail, and be followed under an eight-hop/cycle/overflow/
executable-region cap. Only normalized RVAs and range SHA-256 metadata enter
the schema. A fixed private window was retained only under ignored
`captures/private/` to establish the initial leaf ranges.

**Confirmed exact-three result:** The slot is RVA `0xB32870`; adapter ranges
are `[0xB32870,0xB3287F)` and `[0xBE65B0,0xBE65C2)`; the final function is
`[0xBE65D0,0xBE665B)`. Three fresh runs agree on semantic digest
`369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
and normalized-summary SHA-256
`4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.

**Conclusion and boundary:** The vtable-to-implementation chain is exact for
the pinned runtime. The final function's direct call to RVA `0xA89B70` is the
smallest next experiment. Its range, ABI, and SIMD arithmetic, general owner
conversion, attachment, and production collision/CGID use remain **Unknown**.

## 2026-08-23 schema-17 SetRotation quaternion-helper identity

**Confirmed identity:** The exact pinned SetRotation implementation range
`[0xBE65D0,0xBE665B)` contains one direct call at RVA `0xBE65FE` to the pinned
quaternion helper RVA `0xA89B70`. Windows unwind metadata resolves that target
to the unique executable/readable range `[0xA89B70,0xA89C07)` (151 bytes).
Complete reachable Zydis analysis reports no direct calls or external tail
jumps, so the bounded helper closure has exactly one member. Public capture
records retain normalized ranges, sizes, closure RVAs, and SHA-256 digests;
raw runtime bytes remain private and ignored.

**Confirmed reproducibility:** Three fresh isolated pine04 processes agree on
semantic digest
`15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
normalized-summary SHA-256
`3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a`.
The helper-range digest is
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`; all
three runs used DLL SHA-256
`586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`.

**Boundary:** This establishes loaded identity and control flow only. The
helper ABI, register ownership, SIMD association, quaternion normalization,
matrix layout, and general arithmetic remain **Unknown**. The smallest
decisive next experiment is a bounded helper ABI probe with multiple exact
quaternion inputs and all 12 output matrix bits. No approximation or
production provider/generator/CGID wiring is permitted by this result.
