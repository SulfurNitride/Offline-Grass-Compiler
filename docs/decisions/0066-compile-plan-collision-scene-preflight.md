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
  only bounded counters/status evidence after the call.
- Emit the normal ordered `asset-source` events when sources are consumed.
  Semantic cell non-readiness completes as diagnostic evidence; invalid-input,
  resource-limit, and allocation failures produce a failed summary/outcome,
  omit completion, and return nonzero.
- Emit `project-normalized-direct-slice` only for the builder's ready result;
  every result retains `native_scene_complete=false` and its unresolved blocker
  mask. No output run or private manifest is created in this mode.

## Consequences

The compiler's real plan stream now shows collision readiness and failure
classes without changing terrain-only planning or generation publication.
The context still relies on project-normalized owner-space and direct-slice
components. Native RNAM membership, shape families, primitive conversion,
filter semantics, neighborhood scope, MOPP/Havok execution, and query
equivalence remain unresolved.

## Evidence

- `offline/include/ogc/CollisionScenePreflight.h`
- `offline/src/CollisionScenePreflight.cpp`
- `offline/tools/CompilePlan.cpp`
- `offline/tests/CollisionScenePreflightTests.cpp`
- `offline/tests/CollisionScenePreflightIntegration.cmake`
- Existing direct-slice tests in `offline/tests/CollisionAuthoringInventoryTests.cpp`
