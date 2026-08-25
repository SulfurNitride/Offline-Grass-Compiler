# Compile-plan collision-scene preflight

Date: 2026-08-24

## Question

Can the real offline compile-plan cell jobs consume the bounded normalized
direct-CELL collision pipeline without creating a second model or implying
native collision completeness?

## Method

The new `--collision-scene-preflight` mode requires explicit asset sources and
the same ordered plugin inputs used for planning. It builds one reusable
preflight context, indexes collision authoring cells by worldspace/CELL identity
and coordinates, and calls `BuildNifCollisionDirectCellScene` only for one
compile job at a time. Its input is an ordered list of successful opaque
`ScannedPluginSnapshot` objects; each owns its bytes, scanned index, decoded
header, and private digest, and the preflight derives resolver/winners
internally. The mode rejects all CGID publication options and writes no cache
or private manifest.

**Current extension (2026-08-25 / F-179):** the per-cell construction now uses
a move-only owned snapshot. The snapshot owns the one-cell transformed
triangles/body metadata and a normalized provider built from those exact spans;
the provider is destroyed with the cell result,
so transformed geometry is not retained corpus-wide. The factory refuses
partial results and checks one matching scene identity, body/triangle counts,
and bounded query workspace before exposing a provider.

## Result

**Confirmed:** parser tests enforce the mode's requirements and incompatibilities.
The synthetic preflight test covers empty/null snapshot refusal, missing cells,
same-length payload replacement, independent mutated snapshots, reordered
snapshot pointers, malformed scans, and failed header decode.
Existing direct-slice tests cover ready two-reference, excluded-only, physical,
asset, owner, identity, layer, and resource outcomes. The production CLI driver
uses a project-owned grouped plugin and NIF to prove a ready mapped cell,
ordered asset-source/start/prerequisite/cell events, deterministic repeated
output (ignoring only elapsed time), no publication, and a 4097-reference
resource-limit failure with nonzero exit and no completion event. Ready output
is `project-normalized-direct-slice` and always has
`native_scene_complete=false`; operational failures are explicitly failed
outcomes rather than completed diagnostics. This is the original 2026-08-24
counter-only result recorded by commit `834fd97`. The current F-179 extension
then adds a project-owned scanned-plugin and in-memory NIF fixture that reaches
the production owned snapshot, passes
`CheckScene`, and returns a deterministic `QueryRay` hit with the expected
stable body/triangle association. Repeated queries and a known empty provider
scene are covered. CLI cell events expose provider readiness, one scene, and
the bounded query workspace; repeated output remains deterministic apart from
elapsed time.

## Boundary

This is not a Skyrim runtime experiment. It does not prove native scene
membership, RNAM merge, missing shape behavior, primitive/filter semantics,
neighborhood scope, MOPP/Havok execution, query equivalence, or permission to
publish collision-modified CGIDs. Those remain **Unknown**.
