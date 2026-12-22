# ADR-0015: Fail-closed post-slope collision scene query

- Status: Accepted
- Date: 2026-08-17

## Context

NGIO intercepts a Skyrim grass candidate only after terrain, water, and slope
acceptance. Its collision decision occurs before the three accepted-instance
RNG draws. Cliff processing may replace Z and normal and mutates the shared
`GrassParam::fitsToSlope` state. Default overlap uses the candidate LAND's CELL
scene, while cliff rays use the active player/generation CELL scene.

A post-generation deletion pass would consume RNG for instances NGIO rejects
and change every later candidate. A single-cell triangle list would also erase
the owner-versus-active scene distinction and the source-visible object, layer,
and visual-shape rules. Silently treating absent collision data as a clear scene
would produce apparently successful but incompatible caches.

## Decision

Collision and cliff compatibility will use a pure scene-query interface located
after base water/slope acceptance and before lighting, rotation, height RNG, or
packing. The interface receives distinct owner and active-generation scenes,
world-space candidate position and terrain normal, GRAS bounds/modes, resolved
NGIO settings, and mutable parameter-run fit-to-slope state. It returns reject,
accept-original, or accept-relocated with an exact output normal and diagnostics.

The scene provider owns reference selection, transforms, collision shapes and
layers, body/reference identity, and rendered-node data used by configured
shape rules. Placement owns candidate order and RNG. Scene queries do not draw
from the grass RNG.

When collision or cliffs are requested, missing references, unsupported NIF
collision, unavailable owner/active scene context, or an unsupported query mode
fails the affected cell before assembly/publication. The implementation may
offer an explicit scene-filter-disabled mode matching the current bounded
primary-LAND compiler, but its results remain labeled as such.

Mutable cliff state lives for the full GrassParam-equivalent parameter run. It
is not reconstructed from immutable GRAS flags per candidate, and it is not
rolled back merely because a later cliff support query returns the original Z.

## Consequences

- Collision rejection occurs early enough to preserve the captured global RNG
  sequence.
- A backend can be tested with project-authored primitive scenes independently
  from plugin and NIF ingestion.
- Cell compilation may require both its owning scene and the scheduler center's
  active scene, so exact cliff work cannot yet assume complete cell independence.
- Unsupported collision fails visibly rather than being treated as empty space.
- Scene construction and query acceleration can later be shared with LOD work,
  but the grass compiler does not need a full dynamic physics simulation.
- The existing primary-LAND generator remains useful as an explicitly bounded
  mode while this scene provider is developed.

## Implemented boundary

The core now exposes the decided seam through `GrassSceneQueryPolicy` and
`GrassSceneQuery`. `requireQuery` without a provider fails as
`unsupportedScene`; `primaryTerrainOnly` rejects an accidentally supplied
provider. The result statuses are unchanged accept, reject, relocate,
unsupported, and query error, with separate counters for each outcome.

Relocation is fail-closed unless Z is finite and changed and the supplied
normal is finite with squared length within `0.001` of one. Every successful
relocation intrinsically enables fit-to-slope for the shared parameter run;
the provider can also request that mutation explicitly before a later reject.
The production CLI currently chooses and emits
`scene_query_mode:"primary-terrain-only"`; implementing this interface does not
claim the reference/Havok scene provider is complete.
