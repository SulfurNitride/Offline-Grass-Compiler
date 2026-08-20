# ADR-0018: Normalized NGIO scene-provider state machine

- Status: Accepted
- Date: 2026-08-20

## Context

The pinned NGIO-NG source exposes ordinary collision, cliff relocation, and
false-cliff recheck control flow, but the project does not yet have a proven
offline conversion from NIF/Havok/MOPP assets to native scene primitives.
Treating absent native data as empty space would silently change placement
decisions. Guessing endpoint, backface, coplanar, filter, phantom, or scene
membership semantics would make an apparently deterministic adapter claim more
than the evidence supports.

## Decision

Implement the state machine as a concrete `GrassSceneQuery` over an explicit,
runtime-independent synthetic provider contract. The provider supplies bounded
scene availability, landscape-texture samples, raw hits, sorted body metadata,
and exact nearest-visual-shape facts. The query owns caller settings
collections and visual names for its lifetime.

The owner CELL and active scheduler/player CELL remain separate identities:

- mode 1+ phantom and landscape-texture operations use the owner CELL;
- legacy ordinary rays, the upward cliff ray, and all four support rays use the
  active CELL.

Provider body identities must be nonzero and strictly sorted; hit records retain
strictly increasing provider collector order. Reduction uses strict minimum
fraction for the selected ray body and an independently strict maximum world-Z
point. Equal ties preserve the first provider record. Bounded caps and sorted
binary-search indexes prevent unbounded or quadratic hit/body/settings work.

The public settings default to unknown endpoint/backface policies and require
explicit resolved width-multiplier and collision-layer-mask values for enabled
queries. The normalized policy factory acknowledges only the provider boundary;
it does not resolve the effective ray mode or native engine semantics. Both
features disabled is an explicit no-op. Unsupported or ambiguous provider
facts fail closed.

Scene-result identities are borrowed pointers rather than copied FormKey
values; a null pointer is unknown and a non-null pointer is consumed before
the next provider operation. Build/rebuild and destruction invalidate these
borrowed results. This keeps the provider result seam allocation-free
for owned normalized records while retaining the immediate identity check.

## Consequences

- Source-visible ordinary filtering, phantom cliff priority, upward relocation,
  support checks, false-cliff rechecking, and fit-to-slope persistence can be
  tested deterministically without Skyrim or proprietary assets.
- Settings spans and visual names cannot dangle after construction, and stable
  ordering is independent of pointer addresses or unordered iteration.
- Native NIF/Havok/MOPP extraction/conversion, scene membership, native filters,
  phantom cache behavior, endpoint/backface/coplanar behavior, and engine or
  full NGIO equivalence remain explicit Unknown boundaries.
- The adapter is not wired as the production default and does not connect to
  the collision catalog, CLI output, or live game.
- A future native provider must map its evidence into this contract and resolve
  each unknown policy before production integration.

## Evidence

- NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`: `src/Hooks.cpp:237-305`,
  `src/RaycastHelper.cpp:49-143,169-489,521-855`, and
  `src/Util.cpp:54-252`.
- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` supplies corroborating runtime
  declarations only.
- Provider/query contract and implementation:
  `offline/include/ogc/NgioCollisionSceneQuery.h:15-226` and
  `offline/src/NgioCollisionSceneQuery.cpp:735-1494`.
- Deterministic synthetic coverage:
  `offline/tests/NgioCollisionSceneQueryTests.cpp:218-895`.
- Design boundary:
  `docs/research/ngio-offline-scene-query.md:8-166`.
