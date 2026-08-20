# NGIO collision and cliff-relocation boundary

- Status: Pinned-source control flow mapped; runtime collision fixtures pending
- NGIO-NG commit: `cae68b63291b221dc79d36dc2751da35735c3ed6`
- Skyrim runtime: `1.6.1170.0`
- Native candidate function: Address Library ID `15381`, RVA
  `0x203810..0x20434F`

## Evidence boundary

The native seam and surrounding Skyrim instructions are **Confirmed** by the
private pristine loaded-code capture with SHA-256
`04da906915164c4c9b201cf378cb9b699e8e1fd3c695123291f6206dc0d90c33`.
NGIO control flow is **Confirmed for the pinned source commit** by
`src/Hooks.cpp:11-47,212-328`, `src/RaycastHelper.cpp:49-489,491-857`,
`src/Util.cpp:54-100,103-252`, and `src/ObjectHandler.cpp:5-134`.

The installed NGIO-NG `1.6.3` DLL used for the earlier comparative cache has no
matching source checkout. Its fixture explicitly set both `Ray-cast-enabled`
and `Grass-cliffs-enabled` false. This note therefore does not claim that the
pinned source behavior has already been observed in that binary at runtime.

## Exact caller and continuation chain

Skyrim has completed terrain sampling, water-mode selection, and base slope
rejection before NGIO's AE injection at `15381 + 0x664`, RVA `0x203E74`.
The pristine instruction at the seam is `movss xmm6,[rbp-0x68]`. NGIO replays
that instruction only on an accepted path.

```text
Skyrim ID 15381
  slope limits at 0x203E5E..0x203E6E
  -> NGIO seam 0x203E74
       -> CanPlaceGrassWrapper
            -> RaycastHelper::CanPlaceGrass
                 -> optional landscape-texture rejection
                 -> hkpPhantomCast, normally
                    or hkpCastRay, legacy mode
       -> when hitCliff, GrassCliffHelper
            -> RaycastHelper::CreateGrassCliff
                 -> upward hkpCastRay
                 -> four support hkpCastRay calls
       -> reject continuation 0x203D1E
       -> accepted continuation 0x203E79
  lighting draw call at 0x203EA3..0x203EB4
  rotation draw result at 0x203F64
  height draw call at 0x2042A8..0x2042B9
  committed record at 0x204303
```

The injected state machine in `src/Hooks.cpp:237-305` initializes a
`falseCliff` byte, calls `CanPlaceGrassWrapper`, and tests the returned
`hitCliff` output before it tests the ordinary boolean result. A cliff hit thus
takes priority over the collision rejection that reported it.

`GrassCliffHelper` receives separate normal storage. When it returns a Z unequal
to the original candidate Z, including the unordered comparison case, the hook
copies the new Z and normal into Skyrim's live candidate and accepts. When the
returned Z equals the original, the hook sets `falseCliff`, calls ordinary
filtering again, and makes its collectors ignore cliff bodies. The original
terrain candidate may then be accepted if no non-cliff collision remains.

There is a second **Confirmed pinned-source defect** in the asymmetric setting
case. The hook is installed when either ray casting or cliffs are enabled, but
it initializes only `falseCliff`. When ray casting is disabled,
`CanPlaceGrassWrapper` returns true without writing `hitCliff`, after which the
trampoline reads that uninitialized byte. Runtime behavior for
ray-disabled/cliffs-enabled must remain unsupported until a controlled fixture
characterizes the exact shipped binary; it must not be guessed from this
undefined source state.

## Ordinary candidate filtering

`RaycastHelper::CanPlaceGrass` in `src/RaycastHelper.cpp:521-691` executes this
order:

1. A missing LAND save-parent CELL is accepted and clears both cliff flags.
2. Interior or unattached cells are accepted and clear both flags.
3. A GRAS in the configured grass-ignore list is accepted and clears both flags.
4. A configured landscape texture rejects the candidate. With positive
   `RayCastTextureWidth`, the query samples the center and four X/Y offsets;
   otherwise it samples only the center.
5. The vertical query spans `z-RayDepth` through `z+RayHeight`.
6. Mode one or greater uses a shape phantom in the LAND save-parent CELL's
   `bhkWorld`; mode zero uses a ray in the player's current parent CELL.
7. Collectors walk each `hkpCdBody` to its root, apply the configured 64-bit
   collision-layer mask, ignore configured base forms, and mark configured
   cliff base forms unless this is the false-cliff recheck.
8. An optional per-base-form visual-shape rule can accept the selected hit.
9. Any remaining collected body rejects the candidate.

The collector-to-form route is `src/RaycastHelper.cpp:49-143` followed by
`src/Util.cpp:54-100`: Address Library ID `77988` converts the root collision
body to `NiAVObject`, `NiAVObject::GetUserData` supplies the placed reference,
and the reference supplies its base form.

### Phantom dimensions and caching

`hkpPhantomCast` at `src/RaycastHelper.cpp:299-489` scales positions by exactly
`0.0142875f`. Without an explicit width, useful nonzero GRAS X bounds produce
X/Y half-spans. Capsule radius is then half the larger half-span multiplied by
`RayCastWidthMult`; box half extents use the X/Y half-spans directly. An
explicit `RayCastWidth` instead supplies half that value for X, Y, and radius.
Without useful bounds, the initial X/Y values are 20 and capsule radius is
`20*RayCastWidthMult`. The vertical local span is `RayDepth+RayHeight`.

The cached shape is rewritten only when `abs(oldRadius-radius)>1.0f`. This is
observable compatibility behavior, including for a box whose X/Y proportions
change without changing the maximum-derived radius.

At the pinned commit, `src/Config.cpp:70` reads `Ray-cast-mode` into
`EnsureMaxGrassTypesPerTextureSetting`, not `RayCastMode`. The latter therefore
retains its default value one unless another component writes it. This is a
**Confirmed pinned-source defect**, not a claim about the unmatched installed
binary.

### Visual-shape selection

Per-shape ignore and cliff overrides do not identify a Havok subshape.
`src/Util.cpp:103-252` walks the rendered NiNode tree, retains NiTriShape and
BSTriShape vertices, inverse-transforms the test point into each shape, and
selects the shape containing the nearest vertex. The cache is keyed by the root
object pointer and opportunistically reused by root name.

## Cliff relocation

`CreateGrassCliff` at `src/RaycastHelper.cpp:693-855`:

1. Uses the player's current parent CELL, not the candidate LAND's save-parent
   CELL.
2. Returns the original Z for a missing, interior, or unattached cell, a null
   cliff form list, or GRAS water modes `kBelowOnlyAtLeast` and
   `kBelowOnlyAtMost`.
3. Casts upward exactly 600 game units.
4. Requires the ray's selected reference base form to be a configured cliff;
   otherwise it sets `falseCliff` and returns the original Z.
5. Iterates collected hits, keeps a higher configured-cliff position, negates
   its hit normal, and applies `acos(normal.z)` against the GRAS min/max slope
   values in radians. An invalid higher hit returns the original Z immediately.
6. Applies optional allowed and blocked rendered-shape names. Multiple allowed
   names are effectively conjunctive because each nonmatching entry returns.
7. Selects a support tolerance of 30 units, or 80 for an object configured
   `Steep`.
8. Sets `GrassParam::fitsToSlope=true`.
9. Casts four vertical support rays at X and Y offsets. The offset is the larger
   GRAS X/Y half-span plus 40, or 80 when useful bounds are unavailable.
10. A support result fails when it has no base form. A configured cliff hit
    passes regardless of height difference; a non-cliff hit passes only when
    its height is within 20 units of the selected cliff height.

Ray result association has a source-visible quirk. `hkpCastRay` selects
`hitObject` through the minimum hit fraction, while it updates `hitPos`
independently to the greatest hit Z. Those fields can therefore describe
different collected hits and must not be silently made internally consistent in
a compatibility mode.

## Stateful fit-to-slope behavior

`CreateGrassCliff` mutates the shared `GrassParam::fitsToSlope` before the four
support rays. It does not restore the byte if a later support ray fails.

The persistent effect on later candidates is an **Inference** from the confirmed
source mutation and the confirmed caller reuse of one `GrassParam` across its
candidate grid. It needs one runtime fixture, but an offline seam must preserve
the possibility: the fit flag belongs to mutable parameter-run state, not an
immutable copy of the GRAS record. A failed relocation can also leave the flag
set before the false-cliff recheck accepts the original terrain position.

## RNG coupling

NGIO's audited collision and cliff code makes no grass-RNG call. The collision
seam nevertheless changes the global stream:

- Density and the two XY draws have already occurred before RVA `0x203E74`.
- A collision rejection skips the accepted tail's lighting, rotation, and
  height draws.
- Ordinary acceptance and successful cliff relocation consume the same three
  full-width tail draws.
- False-cliff queries consume no additional grass RNG.

This is **Confirmed** by combining the pinned source with the captured native
draw sites. Generating every base instance and removing collisions afterward
would shift all later candidates and is not compatible.

## Scene inputs required offline

The smallest faithful interface needs distinct owner and active scenes:

- The owner CELL scene supplies default phantom overlap.
- The active scheduler/player CELL scene supplies legacy rays and all cliff
  rays.

The scene provider must eventually resolve winning placed references, reference
enable/deletion/persistence and transforms, base-object models, NIF `bhk*`
shapes and filters, body hierarchy and reference association, and rendered node
names/vertices for the visual-shape rules. Candidate inputs additionally need
GRAS object bounds, the resolved NGIO form lists and `_NGIO.ini` overrides, and
a world-aware landscape-texture sampler for the five-point cross.

Which reference categories enter either runtime Havok world, especially across
parent worldspaces, persistent cells, large references, moved references, and
the scheduler's loaded neighborhood, remains **Unknown**.

## Additional Skyrim wrapper capture ranges

The pinned Address Library database, SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`,
maps the smallest useful loaded-code captures as follows:

| Role | ID | Exact RVA range |
|---|---:|---:|
| Create AABB phantom | `60938` | `0xB31690..0xB3174F` |
| AABB ray query | `60941` | `0xB317E0..0xB319CF` |
| Set AABB | `60949` | `0xB32220..0xB3224F` |
| Create capsule | `78799` | `0xEC2D30..0xEC2ECF` |
| Create box | `78820` | `0xEC3BD0..0xEC3C2F` |
| Create simple-shape phantom | `61535` | `0xB45840..0xB4589F` |
| Collision body to `NiAVObject` | `77988` | `0xE8C250..0xE8C2AF` |

These bodies can confirm wrapper units and association calls. They cannot by
themselves prove scene membership, Havok traversal order, or primitive overlap
equivalence.

## Implementation boundary

The pure query belongs after base water/slope acceptance and before any
accepted-tail draw or packed-word construction:

```text
FilterOrRelocateCandidate(
    ownerCellScene,
    activeGenerationCellScene,
    worldTextureSampler,
    candidateXYZ,
    terrainNormal,
    grassBoundsAndModes,
    mutableParameterFitsToSlope,
    collisionSettings)
 -> reject
 -> accept original position/normal
 -> accept relocated Z/normal
```

This interface is now **Confirmed implemented in the standalone core** as
`GrassSceneQuery` and the `CompileBaseLandCell` post-slope seam. The core
passes the decoded optional GRAS `OBND` as signed `minX,minY,minZ` and
`maxX,maxY,maxZ`, tracks accepted/rejected/relocated/unsupported/error outcomes
separately, and fails closed on an unsupported or failed query. Relocation must
change Z and supply a finite unit normal (`abs(lengthSquared-1) <= 0.001`), and
a successful relocation intrinsically persists fit-to-slope for the remainder
of the parameter run.

No Havok/reference backend is implemented yet. The current CLI deliberately
selects `scene_query_mode:"primary-terrain-only"`, supplies no query, and
reports zero scene-query counters. The implemented seam is therefore not a
claim that current generated caches include NGIO collision behavior.

When collision/cliff behavior is requested, an absent or unsupported scene must
fail the cell before publication. A distinct explicit mode may retain today's
bounded primary-LAND behavior with scene filtering disabled; it must not be
reported as collision-compatible.

The smallest decisive runtime design is recorded in
[the collision/cliff oracle experiment](../experiments/ngio-collision-cliff-oracle.md).
