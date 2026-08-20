# Bounded SSE NIF collision-asset catalog

- Finding: **F-088**
- Status: **Confirmed** by project-authored synthetic fixtures and the
  warning-as-error Release matrix
- Runtime launch: none
- Proprietary asset access: none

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

The API and storage/counter contract are in
`offline/include/ogc/NifCollisionAssetCatalog.h:13-168`; the ordered join,
deduplication, bounded paths, per-asset decode, owner enumeration, checked
accounting, and failure localization are implemented in
`offline/src/NifCollisionAssetCatalog.cpp:16-562`. Synthetic builders and
assertions for ordering, priority/read-once behavior, child owners, incomplete
branches, malformed/missing/read failures, semantic blockers, duplicate and
unsafe input, empty providers, canonical path limits, counters, storage, and
aggregate limits are in
`offline/tests/NifCollisionAssetCatalogTests.cpp:20-536`.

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
and the existing directory/graph/chain notes. The new evidence is limited to
project-authored bytes and Release CTest results. The next useful work is a
separate loader-conversion experiment using explicitly isolated inputs; this
catalog does not close that experiment's unknowns.
