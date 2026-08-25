# ADR-0066: Compile-plan collision-scene preflight

Date: 2026-08-24

## Status

Accepted as an offline integration checkpoint. Not accepted as native scene
membership, collision equivalence, or permission to publish collision-filtered
CGIDs.

## Context

ADR-0030 established bounded normalized direct-CELL slices and a transactional
one-cell builder, but the real `offline_compile_plan` jobs did not consume or
report those slices. A second collision model would risk diverging from the
existing physical/reference and load-order contracts.

## Decision

- Add `--collision-scene-preflight` to `offline_compile_plan`.
- Require explicit asset sources and imply base-LAND planning. Reject CGID
  generation, replacement/resume, and empty-CGID publication flags.
- Build one `CollisionScenePreflightContext` from the exact compile-plan
  ordered opaque `ScannedPluginSnapshot` references. Derive the headers,
  resolver, and winners internally, then reuse the existing
  placed-reference inventory, base-object selector, asset catalog, physical
  index, authoring inventory, owner attachment index, and direct-cell builder.
- The successful snapshot factory owns moved bytes, the scanned index, decoded
  header, and private digest behind const-only accessors. Failed scan/header
  decode yields no snapshot. Same-length payload mutation cannot affect an
  existing snapshot, and pointer ordering is the only load-order input.
  Manually constructed indexes remain available only to lower-level APIs
  outside this production snapshot boundary.
- Index authoring cells by the same worldspace/CELL FormKeys and coordinates
  used by the compile jobs. Assemble each matched cell on demand and retain
  only bounded counters/status evidence after the compatibility projection.
- The authoritative cell path first creates a move-only, factory-only owned
  snapshot containing the direct-slice `NifCollisionCellSceneResult` and a
  `NormalizedCollisionSceneProvider` built from that exact scene. Construction
  is all-or-nothing and validates one matching identity plus body/triangle
  counts and bounded query workspace. The provider is retained only for the
  current cell event/query and is never retained corpus-wide. The old
  counter-only API projects this same result, avoiding a second scene build.
- Provider-ready evidence is labeled
  `project-normalized-direct-slice-provider`; it remains diagnostic and always
  reports `native_scene_complete=false`. It does not establish native scene
  membership, Havok/NGIO equivalence, or collision-filtered CGID readiness.
- Emit the normal ordered `asset-source` events when sources are consumed.
  Semantic cell non-readiness completes as diagnostic evidence; invalid-input,
  resource-limit, and allocation failures produce a failed summary/outcome,
  omit completion, and return nonzero.
- Emit `project-normalized-direct-slice-provider` only for the builder's ready
  provider result;
  every result retains `native_scene_complete=false` and its unresolved blocker
  mask. No output run or private manifest is created in this mode.
- Add the separately acknowledged
  `--collision-ray-placement-preflight` extension. It is valid only with the
  scene preflight and requires one each of explicit finite bounded ray depth,
  positive bounded ray height, and nonzero collision-layer mask. Construct
  `NgioCollisionSettings::WithNormalizedProviderPolicies()` with legacy ray,
  ray enabled, cliffs disabled, empty texture/ignore/visual lists, and those
  exact values; no native defaults are inferred.
- For each provider-ready cell, retain the terrain-only baseline and run the
  same `CompileBaseLandCell` candidate flow with `requireQuery` while the
  move-only snapshot and query remain alive. Emit separate query/effect
  counters and the accepted-instance delta. Non-ready cells are blocked and
  unsupported/query-error outcomes fail closed with nonzero exit; no result
  is a collision-filtered CGID candidate or native-equivalence claim.

## Current assembly extension (2026-08-25)

Add the separately acknowledged --collision-cgid-assembly-preflight
extension. It requires collision ray placement and all of its explicit
settings, rejects generation/publication/output flags, and reruns one ready
cell's collision-aware placement while its provider remains alive. Bind the
recomputed counters to the earlier plan, then reuse the existing geometry
catalog, logical assembler, encoder, strict decoder, measurement, and
byte-exact round-trip validator entirely in memory. Report per-cell and
aggregate sizes, logical counters, and encoded-byte SHA-256, but never write
a CGID or retain bytes across cells.

Label this result project-normalized-collision-logical-cgid; keep
native_scene_complete=false, equivalence_established=false,
publication_authorized=false, output_written=false, and
native_empty_policy_established=false. Semantic non-readiness is
blocked/not-run; geometry, counter, codec, resource, and other operational
failures return nonzero and omit completion. This proves only deterministic
project bytes; native cache compatibility, empty-cell publication, collision
equivalence, and collision-aware publication remain unresolved and
prohibited.

Assembly geometry resolution is performed only for cells whose planned
collision-ray result is ready. A semantic blocked/not-run cell therefore does
not request or resolve its grass mesh, and missing grass geometry cannot be
promoted into an unrelated operational failure. This is a diagnostic ordering
and outcome rule, not evidence about native collision behavior.

## Consequences

The compiler's real plan stream now shows collision readiness and failure
classes without changing terrain-only planning or generation publication.
The context still relies on project-normalized owner-space and direct-slice
components. Native RNAM membership, shape families, primitive conversion,
filter semantics, neighborhood scope, MOPP/Havok execution, and query
equivalence remain unresolved. The placement policy is project-normalized
legacy-ray evidence only and does not connect capsule/phantom, texture,
visual, cliff, or native runtime paths.

## Evidence

- `offline/include/ogc/CollisionScenePreflight.h`
- `offline/src/CollisionScenePreflight.cpp`
- `offline/tools/CompilePlan.cpp`
- `offline/tests/CollisionScenePreflightTests.cpp`
- `offline/tests/CollisionScenePreflightIntegration.cmake`
- Existing direct-slice tests in `offline/tests/CollisionAuthoringInventoryTests.cpp`

## Source context

NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6` is cited at
`src/Config.cpp:142-156` for source-visible ray settings, and
`src/RaycastHelper.cpp:49-95,169-214,521-620` for collision masks, hit
filtering, and ray construction. These are upstream source observations only;
the project-normalized provider and explicit CLI values do not establish
native settings, scene membership, Havok behavior, or equivalence.
