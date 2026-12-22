# NGIO collision and cliff oracle

- Status: Designed; not run
- Target: Skyrim `1.6.1170.0`
- Source behavior target: NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`

## Question

Does the pinned-source collision/cliff state machine reproduce runtime hit
ordering, owner-versus-active CELL selection, false-cliff fallback, persistent
fit-to-slope mutation, and grass-RNG consumption?

## Minimum fixture

Use one isolated exterior generation context containing exactly three
project-controlled placed references:

1. A non-cliff primitive overlapping a known candidate.
2. A configured cliff with four valid support rays and a relocated candidate.
3. A configured cliff whose support validation fails, forcing the false-cliff
   recheck.

The candidate LAND and active generation/player CELL must both be logged. At
least one case should place the candidate in a loaded neighboring CELL so the
two scene identities differ.

## Bounded capture

For only the affected candidates, record:

- candidate sequence, LAND/CELL/worldspace FormKeys, active CELL, GRAS FormKey;
- XYZ, terrain normal, and `fitsToSlope` before and after NGIO;
- texture-query points and returned LTEX FormKeys;
- ray mode, endpoints, phantom dimensions, and owning Havok world;
- each collector result's layer, root body, reference/base FormKeys, hit
  fraction, normal, cliff classification, and selected rendered-node name;
- `CanPlaceGrass` result, `hitCliff`, `falseCliff`, cliff result Z/normal, and
  each support-ray result;
- grass random-object index before the seam and at the next candidate;
- final reject or committed packed record.

Log fixed bounds and hashes only. Do not retain or redistribute game collision
assets or raw executable bytes outside ignored `captures/private/`.

## Static companion capture

Capture the exact loaded ranges listed in
[the collision boundary note](../research/ngio-collision-cliff-boundary.md):
IDs `60938`, `60941`, `60949`, `78799`, `78820`, `61535`, and `77988`.
These establish wrapper units and body association, not scene membership.

## Acceptance criteria

- The non-cliff hit rejects before lighting/rotation/height draws.
- Successful relocation changes only candidate Z/normal before the normal
  three-draw tail.
- Failed relocation reruns with cliff bodies ignored.
- The shared fit flag remains set if source behavior mutates it before a later
  support failure.
- Owner and active CELL worlds match the source-selected query paths.
- Repeated clean runs characterize collector ordering and produce identical
  semantic decisions, or document the exact nondeterminism.

## Safety

Use only the isolated prefix/overlay and headless harness after explicit
authorization. Do not read the user's Steam or Fluorine prefixes, do not attach
to another Skyrim process, and remove the fixture from the isolated overlay
after capture.
