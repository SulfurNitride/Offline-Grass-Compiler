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

**Current placement extension (2026-08-25 / F-180):** the opt-in
`--collision-ray-placement-preflight` mode requires explicit depth `5`, height
`7.5`, and layer mask `18446744073709551615` in the project-owned driver.
For the ready synthetic cell, the terrain-only baseline accepted 256 logical
instances. The real collision-aware `CompileBaseLandCell` call queried 256
candidates, recorded 125 accepted-unchanged query outcomes, and finished with
125 accepted instances and 131 rejected candidates, for an accepted-instance
delta of `-131`; the per-cell and summary events also report the baseline 256
accepted instances and signed delta over ready cells. No relocation,
unsupported, or query-error outcomes occurred.
The driver repeats this stream deterministically apart from elapsed time and
checks recursively for no CGID/private output. Operational scene/reference
failures are classified before semantic blocking; the bounded 4097-reference
case therefore reports failed/nonzero rather than blocked. This is labeled only
`project-normalized-legacy-ray-placement`; it is not native/NGIO/Havok
equivalence and does not authorize collision-filtered CGID generation.

## Current assembly extension (2026-08-25 / F-181)

The opt-in collision CGID assembly flag is added to the explicit ray-placement
command. The project-owned fixture reruns the ready cell with the same
provider identity and planned counters, resolves its grass mesh, assembles
one type and three patches with 125 accepted instances, and encodes exactly
4,148 bytes. Strict decode, measurement, and byte-exact re-encode pass, with
SHA-256
8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
Repeated runs match apart from elapsed timing. A zero-type cell validates the
four-byte canonical encoding while reporting
native_empty_policy_established=false.

The integration driver also removes the project-owned grass mesh and proves
a nonzero failed run without a completion event. The bounded 4097-reference
operational fixture remains nonzero/failed. Recursive checks find no CGID,
private manifest, Grass output directory, staging, or temp artifact in these
roots. This is project-only in-memory evidence; no bytes are written and no
native cache, empty-cell publication, collision equivalence, or publication
authorization follows.

The same driver removes both the collision mesh and grass mesh from a
project-owned placement fixture. The cell is semantically blocked, so the
assembly mode reports blocked/not-run and completes the diagnostic without a
grass-geometry event or an operational failure. This verifies request
ordering only; it does not infer any native empty or blocked-cell behavior.

## Boundary

This is not a Skyrim runtime experiment. It does not prove native scene
membership, RNAM merge, missing shape behavior, primitive/filter semantics,
neighborhood scope, MOPP/Havok execution, query equivalence, or permission to
publish collision-modified CGIDs. Those remain **Unknown**. The upstream source
context is NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/Config.cpp:142-156` and `src/RaycastHelper.cpp:49-95,169-214,521-620`;
these lines are not proof of native settings or equivalence.
