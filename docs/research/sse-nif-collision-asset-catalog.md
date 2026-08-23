# Bounded SSE NIF collision-asset catalog

- Findings: **F-088**, **F-091**, and **F-108**
- Status: Catalog and selector **Confirmed** by project-authored synthetic
  fixtures, the warning-as-error Release matrices, and a read-only pinned-LZ4
  stock diagnostic; native loader conversion remains **Unknown**
- Runtime launch: none
- Proprietary asset access: controlled stock inputs only; selected paths and
  detailed fields remain in ignored private captures

## Boundary

`BuildNifCollisionAssetCatalog` is the immutable composition boundary between
caller-resolved winning base/model requests and the existing parser-neutral
NIF directory, relational graph, and serialized collision-chain boundaries. It
does not discover a load order, profile, archive priority, mod manager, or
scene. The caller supplies the ordered `AssetSource` list; an empty list is
valid and makes requested assets explicit `assetNotFound` results.

For each request, the catalog validates one unique `WinningRecordId`, applies
the canonical virtual-path policy from ADR-0010, and preserves first-request
order. Canonical duplicate paths share one asset entry while each winning base
retains exactly one binding. Each distinct path is resolved once through the
caller's source precedence. Found entries retain source provenance, byte count,
SHA-256, directory status, graph status, root/reachable counts, and one owned
owner result for every root-reachable AV object with a serialized collision
reference.

`BuildNifCollisionAssetRequests` is the preceding parser-neutral selector. It
consumes the caller's first-reference-ordered `BaseObjectInventoryEntry` rows
and the same immutable `WinningRecordIndex`; only decoded generic models with
live winners become requests. Every entry must have a positive `referenceCount`
and strictly increasing `firstReferenceEntry` values. It preserves dense
winning IDs and order, rejects duplicate bases, missing decoded model data,
incomplete provenance, and inventory/index provenance or type disagreement,
and bounds inventory, request, per-path, and aggregate retained path bytes. It
does not canonicalize or read paths and does not infer collision membership.

## Confirmed result behavior

Missing assets, provider errors, malformed directories, invalid graphs, and
owner-local chain failures remain enumerable per asset/owner. An unrelated
incomplete graph branch does not discard a valid local owner result. Semantic
chain statuses such as unsupported constraints, named materials, or convex
pieces retain the exact parsed chain and its mandatory semantic blockers. The
catalog reports deterministic counters and an aggregate owned-output budget;
source bytes and intermediate directory/graph objects are not retained.

Raw and canonical model paths are bounded independently. Duplicate winning
base IDs, unsafe paths, null providers, and disabled resource policies fail at
the catalog result boundary. Allocation failure is translated to an explicit
catalog status. These are defensive policies, not Skyrim format limits.

The parallel primitive diagnostic retains exact direct
`bhkBoxShape`/`bhkSphereShape`/`bhkCapsuleShape`/`bhkConvexVerticesShape`
records beside each owner result. Primitive-only owners do not change existing
MOPP fields/counters and are not accepted by CMSD triangle authoring or CGID.
Its direct layout and explicit unsupported wrappers are documented in the
[primitive catalog note](sse-nif-primitive-shape-catalog.md), with source
evidence pinned to Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`.

The decoder may retain one typed semantic-failure chain for a non-empty
rigid-body constraint vector (`unsupportedConstraints`); it contributes to
typed shape/kind counts but not serialized-ready counts. The authoring join
preserves this raw status separately from aggregate `ownerNotReady`. All other
primitive failures are chainless, and CMSD-only statuses are rejected by the
authoring accounting boundary.

The API and storage/counter contract are in
`offline/include/ogc/NifCollisionAssetCatalog.h:13-201`; the ordered join,
deduplication, bounded paths, per-asset decode, owner enumeration, checked
accounting, and failure localization are implemented in
`offline/src/NifCollisionAssetCatalog.cpp:16-762`. Synthetic builders and
assertions for ordering, priority/read-once behavior, child owners, incomplete
branches, malformed/missing/read failures, semantic blockers, duplicate and
unsafe input, empty providers, canonical path limits, counters, storage, and
aggregate limits are in
`offline/tests/NifCollisionAssetCatalogTests.cpp:20-572`.

The selector contract is declared in
`offline/include/ogc/NifCollisionAssetSelector.h:14-67`, implemented in
`offline/src/NifCollisionAssetSelector.cpp:13-226`, and exercised with
project-authored synthetic winning indexes and inventories in
`offline/tests/NifCollisionAssetSelectorTests.cpp:29-394`. The explicit
aggregate/private-manifest diagnostic is
`offline/tools/NifCollisionAssetSelect.cpp:28-970`; it accepts only ordered
`--asset-source` specifications and explicit plugin paths.

The pinned-LZ4 stock run used two explicit masters and Meshes1 before Meshes0.
It reported 12,185 decoded model requests, 8,141 distinct assets, 8,135
decoded assets, six missing assets, 49,175 reachable AV objects, 7,917
collision owners, and 5,722 serialized-ready owners. The additive primitive
catalog reported 1,896 direct owners (362 box, 18 sphere, 214 capsule, 1,302
convex-vertices), with 1,719 serialized-ready direct results and 177 exact
payloads carrying semantic-unsupported status. A private ignored
manifest records two serialized-ready dominant-chain inputs with distinct
rigid wrapper names, MOPP opaque sizes/hashes/offset bits, and compressed
transform/chunk counts. Public evidence retains only aggregate/property
summaries and non-sensitive hashes. Selected A is 616,411 asset bytes with
SHA-256
`f0530c8f64bb68dd75a70f95d16cc7b7302ed170ac39e72e5f59b9d51bdb711c`, 66,558
opaque MOPP bytes with SHA-256
`6ba76089edcda953a4d746c404a29957646bfa1e841fce075d5d8a7e6ec13baf`, one
transform, 44 chunks, 1,271 big vertices, and 1,901 big triangles. Selected B
is 77,543 asset bytes with SHA-256
`d7cbb1c68a8a5a4d04611f5b3d35451838dc84633d9ad41f1e95337dfbeeed99`, 6,049
opaque MOPP bytes with SHA-256
`62845621d7867ea6a7efa8da1258b775ab8db33328f66018169c0a5f513590b5`, three
transforms, three chunks, and chunk transform indices `0,1,2`. The pair has
zero serialized material-width arrays, named materials, and convex pieces;
these summaries do not establish runtime conversion.

## Collision authoring inventory and CLI schemas 3/5

`BuildCollisionAuthoringInventory` is the next bounded, parser-neutral join.
It consumes the physical placed-reference index and this catalog, evaluates
each distinct catalog asset once, and keeps local CMSD geometry readiness
separate from direct-reference membership. The focused synthetic contract is
in `offline/include/ogc/CollisionAuthoringInventory.h` and
`offline/tests/CollisionAuthoringInventoryTests.cpp`.

`offline_nif_collision_asset_select` now emits diagnostic schema `6` for the
full collision-selection event, retaining
all prior catalog counters and adding `authoring_*` aggregate counts for local
asset statuses, membership classifications, CMSD triangles/input work, and
the inventory retained-byte estimate. It also reports aggregate direct
primitive counts with explicit `primitive_serialized_*` names while keeping
primitive-only owners out of CMSD geometry. `--catalog-only` continues to emit
the bounded catalog aggregate as schema `3` before authoring limits can obscure
stock coverage.

The immutable authoring join carries each catalog owner's primitive serialized
status, chain-presence bit, blocker mask, typed kind, and bounded error text;
assets aggregate those facts and references receive the bound asset status.
The join recomputes and validates all catalog primitive owner/ready/kind/
unsupported counters before retaining output, so malformed constructed
catalogs fail transactionally. Primitive numeric arrays are not duplicated.
The opt-in
`--private-reference-manifest <path>` writes deterministic JSONL, one line per
physical cell in index order, with raw/effective blockers and direct-reference
membership plus asset-local status details, including the parallel primitive
serialized status for references, assets, and owners. No reference inventory
is emitted without that option. The opt-in `--private-manifest` now writes
`manifest_schema:3` entries and bounded typed primitive status/kind/count and
blocker fields. Primitive-chain rows also expose exact serialized rigid-body
translation/quaternion component bits already retained by the parser. They do
not write raw primitive bytes or claim any native transform, scene, or query
readiness.

The authoring inventory performs a demand prepass before CMSD-local geometry
materialization. Only a bound `directCellCandidate` demands work; the asset
retains that raw prepass bit even when catalog/owner structure prevents
decoding, while references independently report their own eligible-bound
demand. Valid sole-owner serialized-ready assets without such demand report
`notDemanded` and consume no input, triangle, or local-geometry capacity.
Structural catalog and owner failures remain explicit. Schema 5 distinguishes
raw demanded ordinals from decode-attempted and decode-skipped-not-demanded
viable assets; the catalog-only aggregate remains schema 3.

## Explicit non-claims

This catalog does not decode triangles, execute MOPP data, convert serialized
records into Havok runtime layouts, select active node children, compose world
transforms, evaluate enable state, attach references to a CELL scene, merge
RNAM large references, filter bodies, answer collision queries, or guarantee
query order. Those remain the F-084/F-085/F-086/F-087 and ADR-0015 follow-on
boundaries. It is not wired into `CompilePlan`, generation, physical
attachment, RNAM merging, or the GUI.

## Evidence and next step

The serialized inputs consumed here are bounded by the pinned Nifly evidence
and the existing directory/graph/chain notes. The new implementation evidence
is project-authored tests plus the explicit pinned-LZ4 stock selector run. The
next useful work is the loader-conversion experiment using these explicitly
isolated inputs. A direct production `RE::BSModelDB::Demand` probe now runs
after data load and defers capture by one game task. Across three fresh
processes per selected input it retained an unattached root and one local
collision owner, but the native root reported `hkpShapeType::kMOPP` while its
vtable matched neither pinned concrete/base MOPP type. The probe therefore
retained an `unsupported-type` diagnostic and did not claim a link-complete
MOPP or compressed-mesh chain. The exact wrapper and capture boundary are
documented in `src/BSModelDBDemand.h:21-27`, `src/BSModelDBDemand.cpp:5-14`,
and `src/CollisionProbe.cpp`; this is direct-loader evidence, not a proven
post-load/link-complete mapping or a permission to guess a hook. CommonLib's
declared `LoadBinary`/`LinkObject` methods and runtime links remain layout
references, not a call-site proof
(`include/RE/B/bhkCollisionObject.h:15-37`,
`include/RE/B/bhkCompressedMeshShape.h:18-38`, and
`include/RE/B/bhkCompressedMeshShapeData.h:15-51` at commit
`b93280e832f263dbef44e44cbe2936622a02f91a`), while `NiAVObject::GetCollisionObject`
is an accessor (`src/RE/N/NiAVObject.cpp:54-59`) and NGIO's `GetAVObject` is a
query-body helper (`src/Util.cpp:54-58` at commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`).
