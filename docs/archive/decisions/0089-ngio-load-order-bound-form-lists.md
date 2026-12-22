# ADR-0089: Load-order-bound NGIO Form-list ownership

Date: 2026-08-28

Status: Accepted for the project-normalized offline path

## Decision

Keep canonical GrassControl text and scalar resolution independent from plugin
loading, then bind the four supported form-list settings only after an explicit
plugin-header snapshot, `FormIdResolver`, and live `WinningRecordIndex` exist.
Return an owning bound-settings object. Its `FormKey` vectors are exact-sorted
and deduplicated under a project policy, and its settings spans are rebound
after moves. The CLI keeps that owner alive while each scene query snapshots
the view.

The supported mappings are `Ray-cast-ignore-forms` to ignored bases,
`Ray-cast-ignore-grass-forms` to ignored grass, and `Grass-cliffs-forms` to
cliff bases. A nonzero texture width is inert if the texture list is empty;
any nonempty texture list remains refused because no normalized LAND sampler
exists. Missing/malformed/deleted/unrepresentable entries and resource limits
fail closed with list/entry provenance.

The binding boundary also reconstructs the resolver descriptor from the
supplied headers and requires an exact nonempty `SnapshotDescriptor()` match
for both the resolver and winning-record index. Plugin-count equality alone is
not sufficient: same-count reorder/name/master/style changes and indexes from
another snapshot are rejected before lookup or partial publication. The
project input-entry budget is 4,096, with overflow refused transactionally.

## Evidence and boundary

**Confirmed upstream:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
[`src/Config.cpp:64-70,147-152`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Config.cpp),
[`src/Hooks.cpp:82-116`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Hooks.cpp),
and [`src/Util.cpp:255-432`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Util.cpp)
establishes list declarations, menu-time parse/drop, `fe` handling, masking,
plugin/live lookup, and source runtime-ID dedup behavior.

**Confirmed project:** `offline/src/NgioCollisionConfig.cpp:747-1110` applies
the stricter owned origin-`FormKey` policy and
`offline/tools/CompilePlan.cpp:947-985,1254-1292` defers typed binding until
load-order resolution. The strict policy deliberately does not imitate source
warning/drop, collision-prone runtime-ID dedup, or unordered callback order.

**Unknown:** native filter timing, list multiplicity/order, type coercion,
runtime-ID cache equivalence, native scene membership, Havok behavior,
landscape texture sampling, and collision-CGID publication.

## Consequences

The CLI can admit realistic effective mode-one files with base/grass/cliff
lists when every referenced winning record is available. A valid syntax-only
file may still fail after load-order binding; this is intentional and is
reported as a typed post-load-order blocker. No private load-order discovery,
runtime execution, native scene claim, or publication path is introduced.
