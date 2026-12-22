# ADR-0021: Conservative collision authoring inventory boundary

Date: 2026-08-20

## Status

Accepted for the bounded offline authoring diagnostic. This boundary is not a
native collision-scene provider and does not authorize runtime membership or
world-space conversion.

## Decision

Join the immutable `PhysicalReferenceIndex` to the immutable
`NifCollisionAssetCatalog` in a transactional `CollisionAuthoringInventory`.
Evaluate each distinct catalog asset once, in catalog order. A local asset is
ready only when its catalog record is `decoded`, it has exactly one collision
owner, that owner has a `serializedReady` chain, and the bounded CMSD-local
decoder succeeds. The decoder receives the deterministic diagnostic identity
`asset ordinal + 1`; this identity is local to the inventory.

Keep local geometry and reference membership as independent dimensions. Group
9 references are direct-cell candidates only when the effective physical-cell
blocker set is empty. NPC/ACHR rows, group 8, group 10, unknown groups, and
blocked cells remain explicit non-ready classifications. Catalog bindings are
validated fail-closed before output is retained. The inventory preserves raw
and effective physical blockers, owner/chain diagnostics, decoder status and
error, semantic blockers, and local triangles without applying REFR, NIF,
rigid-body, CMSD, or unit transforms.

Before materializing CMSD-local geometry, perform one deterministic demand
prepass over the physical rows. Only a bound `directCellCandidate` sets the
asset's raw demand bit; NPC, blocked, persistent, visible-distant,
unsupported-group, and missing-binding rows do not. Each reference reports its
own raw demand independently, so an ineligible reference sharing a demanded
asset remains false and a structurally failed bound direct candidate remains
true. A valid sole-owner serialized-ready chain with no asset demand is
explicitly `notDemanded` and consumes no input, triangle, or local geometry
retention budget. Existing caller caps remain unchanged, and a demanded
over-cap chain fails transactionally. A direct candidate observing
`notDemanded` is an internal `invalidInput` inconsistency.

Keep exact direct-primitive serialized coverage as a third, parallel
diagnostic dimension. Each owner copies only primitive status, chain presence,
semantic blockers, typed leaf kind, and bounded error text from the immutable
catalog, while preserving the raw primitive decoder chain status separately;
each asset aggregates that status and each bound reference receives the asset
status. The intentional `unsupportedConstraints` typed chain is aggregate
`ownerNotReady`; primitive serialized readiness never upgrades local geometry,
native conversion, scene membership, query semantics, or generation. Before
retaining output, the join recomputes the catalog's primitive owner/ready/kind/
unsupported counters and rejects inconsistent status, chain, or kind accounting
transactionally.

All asset, cell, reference, CMSD input, triangle, and retained-byte limits are
caller-narrowable defensive policies. Invalid input, overflow, resource, and
allocation failure produce no partial inventory. Borrowed views are valid only
while the returned immutable inventory remains alive and unmodified.

The two opt-in private manifests use a path-based atomic writer with an
explicit caller trust precondition: each target must be in a
caller-controlled directory that untrusted concurrent actors cannot write or
namespace-mutate. POSIX candidate creation uses exclusive no-follow mode 0600;
Windows uses `CREATE_NEW` with the process default/inherited DACL. Under the
directory-trust precondition, same-directory rename provides atomic replacement
and pre-existing candidate collisions/symlinks cannot be opened. The writer
does not claim protection against post-create namespace replacement or
directory-entry crash durability, and the CLI does not attempt an unverifiable
trust heuristic.

## Consequences

- The CLI can report deterministic local-geometry and membership blockers and
  can emit them only through the explicit private reference-manifest option.
- A ready local triangle set does not establish MOPP/Havok behavior, target
  body association, scene membership, world transforms, or query readiness.
- Persistent and visible-distant attachment semantics, enable-parent runtime
  state, and unknown group provenance remain unsupported or unknown.
- Private output callers own the target-directory trust boundary; path-based
  atomic replacement is not a concurrent-untrusted-writer defense.
- CMSD-local materialization is demand-filtered for scale, but this does not
  infer native scene membership or collision use.
- Local triangles are intentionally not wired into
  `NormalizedCollisionSceneProvider` or CGID generation.
