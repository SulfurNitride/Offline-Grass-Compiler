# NGIO offline scene-query adapter

Date: 2026-08-28 (updated from the 2026-08-20 ray boundary)

Evidence labels below distinguish what is directly established from what this
runtime-independent adapter deliberately leaves unresolved.

## Confirmed source behavior

The adapter follows NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`:

- `src/Hooks.cpp:237-305` gives the ordinary-cliff priority, relocation, and
  false-cliff recheck order. A failed relocation may retain the fit-to-slope
  mutation before the recheck.
- `src/RaycastHelper.cpp:49-143,169-489,521-855` supplies stable decision
  inputs: ordinary texture and collision filtering order, capsule/box/ray
  mode branches, the 600-unit upward cliff ray, strict higher-cliff selection,
  30/80 support tolerance, four support rays, and cliff/non-cliff support
  height rules.
- `src/Util.cpp:54-252` is the source of the nearest rendered-shape
  classification boundary. The provider therefore returns the base-object
  name plus an exact-nearest-shape present/absent fact whenever a configured
  visual rule requires it.
- The source selects the ray object from the strict minimum fraction while
  independently retaining the strict maximum-Z hit position; phantom visual
  selection uses the first retained collector body and the candidate point.
  The adapter does not associate ray fields or reorder equal ties.

At the pinned source, `src/RaycastHelper.cpp:279-305` uses
`hkpScale=0.0142875f`, places the phantom at the lower endpoint, and gives
mode-one capsules local height `end-start`; `:325-335` gates cached shape
rewrites on `abs(oldRadius-radius)>1.0f`, so stale height/extents are possible.
Root filtering, accepted pair append/`earlyOut`, first-body selection, and
cliff OR are source-confirmed at `:89-131,437-452`; narrowphase tolerance and
collector ordering are not.

CommonLib evidence is pinned to
`b93280e832f263dbef44e44cbe2936622a02f91a` as recorded in the repository
source list. It is not used to claim that this adapter performs native Havok
conversion.

The four source form-list declarations and descriptions are pinned at
`src/Config.cpp:64-70,147-152`, menu-time parsing/empty-to-null handling at
`src/Hooks.cpp:82-116`, and `CachedFormList::TryParse` at
`src/Util.cpp:255-432`. The project binds those strings later, against an
explicit load-order snapshot and winning-record index, into owning exact
origin `FormKey` vectors. This deliberately differs from source warning/drop,
runtime-ID collision-prone dedup, and unordered callback order. Missing or
deleted entries fail closed with setting/entry provenance. Empty texture lists
do not request sampling even when width is nonzero; nonempty texture lists
remain refused because this adapter has no LAND sampler.

The project enum mapping is confirmed in `offline/include/ogc/GrassPlacement.h`
(`GrassRuntimeHeightMode`): `belowOnlyAtLeast == 2` and
`belowOnlyAtMost == 3`. `WithProjectWaterModes()` opts into that mapping;
the settings default remains unknown so an unqualified cliff query cannot
silently guess.

## Adapter contract

`offline/include/ogc/NgioCollisionSceneQuery.h` defines a bounded synthetic
provider contract. It accepts finite ray-contact geometry where present,
explicitly geometry-free phantom pairs, nonzero stable body identities,
strictly increasing collector order, collision layers 0--63,
explicit scene identities, and bounded hit/body spans. Provider statuses are
`ready`, `noHit`, `unsupported`, `queryError`, and `invalidInput`. Missing
scene result identities are provider-owned borrowed pointers, with null meaning
unknown; hit, body, and identity results are consumed before the next provider
operation. Build/rebuild and destruction invalidate borrowed results.
metadata required by a configured filter or relocation decision fails closed;
the one source-visible exception is a support ray, where a missing selected
base is a failed support check and preserves the fit flag for rechecking. In
the false-cliff recheck, cliff classification is intentionally disabled; a
retained non-cliff body without a base is therefore a normal collision when
no other base-dependent rule requires that metadata.

The owner identity is used for mode 1+ phantom queries and landscape texture
samples. The independently bound active identity is used for legacy rays and
all upward/support rays. A provider must echo the requested identity; a
mismatch is unsupported. Body metadata must be strictly sorted by stable body
identity; hit collector order remains the provider's strictly increasing
ordering. No pointer address or unordered iteration order is observable.

The normalized mode-one provider returns a distinct `phantomBodyPair` hit
representation. It is a static capsule/triangle overlap result with body
identity only; no fraction, contact position, or normal is available.
Endpoints are authoritative and redundant `verticalSpan` metadata is only
validated as finite/positive/coherent half-extent data; exact endpoint-span
equality is intentionally not required because independently rounded binary32
values can differ.
Validation and reduction may use that identity for the source-supported
layer/base/first-body branches, while relocation, support, cliff
classification, and any other geometry-dependent branch remain ray-only and
fail closed. The provider's inclusive distance, candidate-key, and body-order
rules are project policy, not native collector behavior.

`NgioCollisionSceneQuery` validates settings before every evaluation. In
particular, ray-disabled plus cliffs-enabled is unsupported because the pinned
source reads an uninitialized `hitCliff` in that branch (`Hooks.cpp:237-305`,
also summarized in `docs/research/ngio-collision-cliff-boundary.md`). The
effective ray mode is caller-resolved; this adapter does not infer the
shipped `RayCastMode` assignment defect, and the public mode default is
`unknown` rather than legacy ray. Endpoint and backface policies are also
unknown by default; a caller must explicitly select the normalized provider
policy before rays run. `WithNormalizedProviderPolicies()` is the explicit
factory for that acknowledgement, but still leaves the effective ray mode
unknown. This is a contract choice, not evidence of Skyrim endpoint/backface
equivalence. Provider result caps and malformed or non-finite values fail
closed. The query takes an owning snapshot of all settings collections and
visual-rule names at construction; expired caller spans cannot invalidate a
long-lived query. The snapshot caps each provider/settings collection at
65,536 entries and bounds copied string storage. Body and form lookups use
sorted binary search rather than hit-by-body or body-by-body scans.

Configured ignored GRAS/base/texture sets and the configured cliff-base set
are applied in the ordinary collector path; a false-cliff recheck uses the
source's transient ignore-cliffs behavior. Ordinary visual filtering is
applied once to the source-selected body
(first retained collector body for phantoms, strict minimum-fraction body for
rays), at the candidate point for phantoms or independently highest-Z point
for rays; a matching phantom visual exception accepts the whole cast while
preserving any retained cliff flag. A matching legacy-ray visual exception is
unsupported because the pinned hook reads an uninitialized `hitCliff` byte on
that source early-return path. Exact child names and
`baseObjectName:childName` names are supported. A ready visual result with no
nearest shape is legitimate and cannot match ordinary ignore rules; for cliff
allowed/blocked rules it passes both checks, matching the source's
closest-object guard.

Phantom request coordinates and dimensions are game-space values. Useful
X/Y widths are `abs(max-min)*0.5` only after the source-visible useful-bounds
condition `boundMax.x != 0 && boundMin.x != 0` in
`RaycastHelper.cpp:323-329,798-807` is true. If that condition is
false, the adapter uses the source fallback dimensions. If it is true but a
span is zero, the normalized contract fails closed rather than guessing a
provider dimension. With fallback bounds, capsule radius starts at 20 and is
then multiplied by the explicitly resolved width multiplier; with useful
bounds only, radius is `max(widthX,widthY)*0.5` before that multiplier.
Explicit width supplies half-width/radius directly and bypasses the
multiplier. Box and capsule requests carry the vertical
`RayDepth+RayHeight` span and half extent explicitly. Support rays use one
common `max(widthX,widthY)+40` offset in all four directions, or 80 without
useful bounds. For useful bounds, support offsets use the source's integer
truncation (`spanX/2`, `spanY/2`) before taking the maximum and adding 40;
phantom dimensions retain their floating half-spans. Width multiplier and
collision-layer mask are optional
unresolved settings and must be explicitly supplied for enabled queries. The
provider seam does not reproduce native phantom cache rewrites.

Cliff normals are negated in float32 before slope evaluation. The adapter
requires the negated normal to be finite unit geometry within the existing
`0.001` relocation tolerance, compares `acosf(normal.z)` in radians against
the candidate slope bounds converted to radians, and returns that negated
normal without normalization. A newly higher configured cliff is checked
immediately; an out-of-range slope returns the source unchanged result.

An explicit ready/no-texture result is accepted for texture samples; ready
without required texture metadata remains unsupported. With both ray casting
and cliffs disabled, the adapter is an explicit no-op and does not require a
resolved ray mode or ray numeric policy. `WithProjectWaterModes()` selects
only the confirmed below-only enum mapping; it does not invent ray depth,
height, width, or layer-mask defaults.

## Unsupported and unknown boundaries

This milestone does not parse NIF collision blocks, construct Havok/MOPP
worlds, resolve native scene membership, reproduce phantom cache mutation, or
claim engine primitive, endpoint, backface, coplanar, filter, phantom, or
collector-equivalence. It does not implement CLI output, CGID changes, or live
game access. A future native/provider adapter must make those semantics
explicit before using this seam.

Visual allowed-name matching intentionally preserves the source-visible
conjunctive behavior: when multiple allowed names are configured, one exact
nearest-shape result must equal every entry. The adapter does not reinterpret
that behavior as an OR list. For cliff rules, the selected minimum-fraction
body supplies the rule/object while the independent highest configured-cliff
position supplies the classification point. The phantom cliff flag is assigned
before its ordinary visual early return; the legacy-ray counterpart is
source-undefined and therefore fail-closed, including during false-cliff
recheck.

Focused tests in
`offline/tests/NgioCollisionSceneQueryTests.cpp` cover invalid configuration,
ignored GRAS, five-point texture order, owner/active routing, dimensions and
filters, selected-body whole-cast visual exceptions, qualified visual names,
legitimate texture no-results, strict provider validation, cliff priority and
immediate slope rejection, support rays/offsets, below-only water skipping,
force-fit persistence on the false-cliff path, source bounds/radius branches,
absent cliff visual objects, owned-settings lifetime, sorted-body and cap
validation, and provider/non-finite failures. The provider remains synthetic
and deterministic; it is not a native collision oracle.

Implementation anchors: the provider/settings contract is in
`offline/include/ogc/NgioCollisionSceneQuery.h:15-226`; settings ownership,
validation, and bounded indexes are in
`offline/src/NgioCollisionSceneQuery.cpp:15-800`, ordinary dimensions and
reduction/routing in `offline/src/NgioCollisionSceneQuery.cpp:840-1115`, and
cliff/support transitions in `offline/src/NgioCollisionSceneQuery.cpp:1117-1494`.
The deterministic fixture coverage is in
`offline/tests/NgioCollisionSceneQueryTests.cpp:218-895`.
