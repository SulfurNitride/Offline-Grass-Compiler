# Standalone offline core

- Status: Lossless primary-LAND logical placement implemented and validated
- Version: `OfflineGrassCore 0.2.1`
- Language: C++20
- Runtime dependencies: zlib; optional pinned LZ4-frame support for compressed
  SSE BSA entries

## Implemented path

The `offline/` library currently provides:

- bounds-checked TES4 plugin/group indexing with worldspace and CELL context;
- compressed-record decoding with a 256 MiB decompression safety limit;
- normal and `XXXX` extended-size subrecord traversal;
- TES4 master-list/small-plugin decoding, stable FormKeys, full/light FormID
  resolution and inverse runtime-ID encoding, cached payload-reference contexts,
  deleted-winner propagation, and later-wins record indexing;
- REFR/ACHR transform, flags, scale, enable-parent, gameplay-owner, and physical
  CELL child-group decoding plus resolved winning-reference inventory statuses;
- an immutable physical-reference authoring index with resolver-bound snapshot
  and complete-inventory guards, dense CELL/WRLD identity, deterministic exact
  44-byte direct rows, full counters/storage reporting, and explicit blockers
  instead of inferred runtime scene membership;
- GRAS DATA and signed OBND minima/maxima, LTEX GNAM, CELL XCLC/XCLW, WRLD
  EDID/WNAM/PNAM/NAM2/NAM3/
  NAM4/DNAM, and LAND DATA/VNML/VHGT/VCLR/BTXT/ATXT/VTXT/VTEX decoding;
- Skyrim-compatible IEEE binary16 encode/decode;
- decode/encode of the captured 16-word grass instance payload;
- strict packed CGID decode/encode with type tables, patch metadata,
  variable halfword stride, error offsets, and byte-exact round trips;
- checked exact CGID size measurement from the same semantic structure;
- validated same-directory CGID staging and atomic publication, with default
  no-clobber and explicit replacement modes;
- safe, result-returning CGID leaf-name construction with exact signed
  minimum-width cell coordinates and path-escape rejection;
- exact GRAS model/wave/flag to CGID type-metadata construction;
- exact mesh-derived CGID group capacity and pure flushed-batch construction:
  sequential capacity chunks, block-origin bounds, universal 30-unit padding,
  empty-flush omission, packed-order preservation, and per-chunk auxiliary;
- pure logical-to-CGID assembly over caller-resolved mesh counts, including
  NGIO's 128 KiB duplicate-type threshold, strict lossless handling of the
  native 256 KiB staging bound, quadrant flushing, exact size measurement, and
  an explicitly selected deterministic triangle-total policy;
- strict metadata-only SSE NIF decoding of block-zero `NiNode` or stock
  `BSFadeNode` `childRefs[0]` for inline `BSTriShape`, `BSSubIndexTriShape`,
  `BSMeshLODTriShape`, and `BSDynamicTriShape` triangle/vertex counts;
- immutable canonical-SSE block-directory and relational AV-object graph
  decoding with exact stock node suffixes, child-only parent/reachability,
  strict transform/reference/topology checks, and one eight-MiB aggregate
  decoded-metadata budget with explicit allocation failures;
- exact owned decoding of the dominant collision-object/rigid-body/MOPP/
  compressed-mesh serialized chain under mandatory association, conversion,
  transform, and execution blockers rather than a collision-ready claim;
- parser-neutral first-reference-ordered winning generic-model selection for
  the collision catalog, with resolver/provenance/type validation, duplicate
  rejection, bounded request/path storage, and the explicit
  `offline_nif_collision_asset_select` aggregate/private-manifest diagnostic;
- ordered winning-GRAS geometry catalog resolution across caller-prioritized
  asset sources, with normalized paths and archive/root/child provenance;
- bounded explicit `loose=<Data>`/`bsa=<SSE v105 archive>` source parsing and
  provider construction in caller-defined highest-to-lowest order, with stable
  input-index provenance and no profile discovery;
- preservation of the CGID triangle-total word and its native wrapping
  construction, with Skyrim's uninitialized grass-constructor source bug
  documented and deterministic writer policy still gated by compatibility tests;
- VHGT delta reconstruction and checkerboard-triangle terrain sampling;
- primary LAND grass-triangle descriptors, nearest-vertex selection, and signed
  VNML normalization;
- selected LAND VCLR conversion to normalized opaque RGBA, including the
  confirmed opaque-white missing-VCLR fallback;
- row-major 3x3 effective grass-density interpolation;
- normalized and byte-coverage density-grid construction with Skyrim's strict
  thresholds, alpha prefilter, and mean gate;
- default-texture coverage from the remainder of five runtime alpha bytes.
- sparse VTXT expansion into the four-quadrant, 289-vertex, six-channel runtime
  alpha plane.
- the coordinate-seeded 624-word grass RNG, including exact seed/twist/temper
  recurrences and bounded-draw behavior.
- candidate-grid dimensions, signed 12-cell packed-coordinate origins, LAND
  alpha-vertex world coordinates, and the ordered 256-patch cell traversal.
- finite world-XY to signed exterior-CELL conversion matching the surface
  fallback's 4096-unit floor-division rule.
- lossless whole-cell primary-LAND orchestration with exact parameter and RNG
  order, cached per-cell heights, explicit surface/water/data failures, and
  every empty or populated parameter-call boundary retained for later
  NGIO-style shape assembly;
- an injectable post-slope/pre-tail scene-query seam with distinct unchanged,
  rejected, relocated, unsupported, and query-error outcomes, exact counters,
  fail-closed relocation validation, and parameter-run fit-state persistence;
- explicit-only `[Grass]` settings parsing and typed overrides with strict
  values, caller-defined precedence, exact engine key spellings, and source
  provenance without automatic profile discovery;
- accepted-instance VCLR lighting/color variation and clamp, linear-sine
  rotation, default and fit-to-slope orientation matrices, height variation,
  invariant lighting/rotation/height RNG draw order, and one-call composition of
  the complete captured 16-word instance.

The `offline_compile_plan` CLI emits newline-delimited progress events and
resolves effective winning LAND records into worldspace/cell jobs. Its opt-in
`--compile-base-land` mode performs lossless logical placement and reports real
candidate, rejection, type, instance, and packed-byte totals. Its
`--generate-grass` mode accepts explicit ordered loose/BSA sources, resolves
only encountered winning GRAS models, preflights every placement/assembly/
filename and the exact total size, then repeats and cross-checks assembly while
atomically publishing each CGID. The
`offline_cgid_inspect` CLI reports decoded type/patch/instance totals and
requires a byte-exact semantic round trip. Compile-plan events carry schema
version 1, and its start event reports the compiler version. Mesh-backed type
generator defaults to no-clobber; replacement is an explicit option.

The standalone offline core remains independent of the development-only
GrassOracle direct-loader probe. The probe's six controlled captures establish
only a repeatable partial native graph and an explicit unsupported MOPP type;
they do not make the serialized catalog collision-ready or wire runtime
conversion, scene attachment, MOPP execution, or queries into offline
generation.

Compile planning retains each complete winning GRAS record (DATA, model, flags,
and identifiers) and each LTEX's repeated GNAM links in decoded order. Winning
LAND declarations are reduced to Skyrim's fixed effective layout: the last BTXT
per quadrant and last ATXT per quadrant/slot survive, while an ATXT slot above
five is rejected. Each of the 256 anchors visits its quadrant's base texture and
then alpha slots zero through five. Alpha is active only when its 3x3 sample has
a byte above 25; duplicate GNAM occurrences retain source slot and ordinal.
The local stop admits setting plus one entries and the shared parameter array
stops at 16. A distinct set is used only for the human-facing `grass_types`
summary.

The stock two-plugin rerun retained 34 worldspaces and 15,648 cells and emitted
valid NDJSON. It selected 2,008,007 anchor parameter occurrences, rejected
2,548,025 inactive-alpha occurrences, and hit neither cap. These are ordered
parameter-selection counts, not accepted grass instances. The planner's
worldspace/Y/X job order is explicitly a deterministic offline scheduling
policy rather than a reconstruction of native multi-job ordering.

With `--compile-base-land`, the same two-plugin corpus produced all 15,648 cells
ready, tested 88,939,406 candidates, and accepted 13,600,394 instances in about
five seconds. The 101 missing official LTEX references remain diagnostics across
37 cells but follow the confirmed native null-slot skip. Target Tamriel LAND
`00A772` produced the captured 7,781
instances. All seven type IDs, order, quadrant totals, and defined packed-word
digests match the strict private-fixture decode. Across the five base masters,
52,179 of 52,183 cells are ready; four stop on Soul Cairn missing-VHGT rather
than inventing flat surfaces.

The final pinned-LZ4 0.2.0 generator run over Skyrim.esm plus Update.esm
published all 15,648 planned cells as strict CGIDs. Exact output was
438,678,257 bytes in 19.70 seconds at 462,128 KiB peak RSS. Independent
inspection decoded and byte-round-tripped every file, totaling 21,465 types,
62,174 patches, and the same 13,600,394 instances. The controlled Tamriel
output is byte-identical to the native fixture after normalizing only the nine
Rock `instanceAux` words that native code sourced from uninitialized allocator
state. A current no-clobber preflight against the populated directory reported
all 15,648 destinations before publication, attempted zero writes, and
preserved existing bytes.

The planner joins winning WRLD EDIDs, raw CELL DATA/XCLW, WRLD DNAM and parent
fields into each cell event. It also reports the exact effective water level,
resolution status, resolved parent FormKey, and source-worldspace provenance.
Raw maximum-float XCLW is retained in output but correctly selects WRLD
fallback instead of becoming a literal water surface.

CELL decoding preserves `XCLW` and the one- or two-byte DATA flags independently
of exterior `XCLC` coordinates. The one-byte form is the legacy representation
xEdit expands to U16. Other DATA sizes and every XCLW size other than four bytes
are rejected. DATA, XCLC, and XCLW are singleton schema fields; repeated copies
are rejected instead of silently selecting a last value.

The physical-reference index builds one bucket for every live winning CELL and
requires exact `(optional WRLD, CELL, optional XCLC)` identity at lookup. It
rejects incomplete/duplicate winning-reference inventories and mismatched
resolver snapshots. Malformed or coordinate-ambiguous CELLs, owner-local or
global inventory failures, group-8/group-10 attachment, and XESP/initial-
disable runtime state remain explicit blockers. Because no runtime-equivalent
RNAM merge is consumed, every exterior bucket is also blocked as
`largeReferenceMergeUnknown`. These authoring rows are not a scene provider and
are not wired into CompilePlan.

The read-only `offline_load_order_scan` diagnostic now exercises this complete
authoring boundary: it builds the enable and physical indexes, decodes every
source WRLD RNAM definition in plugin/record order, builds the compact occurrence
index, and reports exact counters/storage/statuses. The two-master stock run
created 712,929 direct rows and 193,930 RNAM occurrence rows without a global
physical blocker. Of 17,682 CELL buckets, 17,644 carried at least one effective
blocker: one incomplete-direct, 618 persistent-attachment unknown, zero
visible-distant unknown, 935 enable-state unknown, and all 17,061 exterior
unknown-RNAM. It also retained 68 coordinate-ambiguous CELLs and 17 deleted
RNAM targets. This is diagnostic integration only; CompilePlan and the
generator do not consume any of these indexes.

The separate `offline_nif_collision_asset_select` diagnostic consumes the same
explicit plugin order and ordered asset providers, converts the winning
generic-model inventory into catalog requests, and reports aggregate
serialized-collision ownership. It does not discover profiles, expose
proprietary paths publicly, build scenes, or feed generation. Its pinned-LZ4
two-master stock pass selected 12,185 requests over 8,141 distinct assets and
retained 5,722 serialized-ready owner results; native loader conversion remains
an unrun experiment prerequisite.

WRLD decoding retains the editor ID, paired raw parent FormID/flags, ordinary
and LOD water FormIDs, LOD-water height, and DNAM's land/water floats. Effective
default-water resolution follows CommonLib's actual loop: continue to the
parent only while a parent exists and the current WRLD has PNAM bit 0
`kUseLandData`. Bit 3 `kUseWaterData` does not drive this function.

The CELL resolver returns negative FLT_MAX when the cell lacks `HasWater` or is
interior. Otherwise raw XCLW wins only when it is less than float
`2147483600.0f` (represented as `0x4F000000`); absent, maximum-float, NaN, and
other non-less values use the resolved WRLD default. Missing flags/worlds/
defaults/parents and cycles have distinct unsupported statuses rather than
invented values.

## Stock-master validation

Command:

```bash
./build/offline/offline_plugin_scan \
  "Skyrim Special Edition/Data/Skyrim.esm"
```

Observed on the local official-content fixture:

| Measurement | Result |
|---|---:|
| File size | 249,753,412 bytes |
| Major records | 869,688 |
| Groups | 50,494 |
| Maximum group depth | 6 |
| GRAS decoded | 27/27 |
| LTEX decoded | 68/68 |
| WRLD decoded | 37/37 |
| WRLD with parent data | 34 |
| WRLD with NAM2 water | 31 |
| WRLD with NAM3/NAM4 LOD water | 30/30 |
| WRLD with DNAM defaults | 30 |
| LAND decoded | 15,564/15,564 |
| LAND with VHGT | 15,410 |
| Exterior CELL coordinates | 16,978 |
| LAND texture layers | 138,251 |
| Index-only time | about 0.024 seconds |
| Read, scan, and selected-record decode | about 0.4 seconds |
| Maximum resident set | about 288 MiB |

The current CLI reads the complete plugin into a vector. Memory mapping and
non-owning uncompressed payload views are straightforward later optimizations;
they are not required to establish the format behavior.

## Cross-check against the engine oracle

The captured accepted candidate at world position
`(8416, -57172, 1459.25)` belongs to Tamriel (`0000003C`), exterior CELL
`(2, -14)`, LAND `0000A772`. Offline VHGT reconstruction and triangle sampling
returns exactly `1459.25`.

Four additional engine-captured positions initially disproved a bilinear
implementation by up to `2.8125` units. Skyrim alternates the terrain diagonal
by grid-square parity; the corrected planar-triangle sampler matches all five
positions exactly.

This test also exposed an important lookup rule: CELL coordinates are not unique
without worldspace identity. Several worldspaces can contain `(2, -14)`, so LAND
selection must use the pair `(worldspace, cell coordinates)`.

The caller-side density builder is also reproduced as a pure function. Runtime
code uses `GRAS.GetDensity() * 0.01f` as the nonzero grid value and thresholds
nine texture samples into a binary mask. The byte-coverage path skips layers
whose nine samples are all `<=25`, compares the remainder against
`trunc(threshold*255)`, then clears a mask whose mean is below the threshold.
The threshold is the ordinary INI setting `[Grass] fTexturePctThreshold`: its
exact key, section, and compiled default `0.0f` are public core constants. File
precedence between `Skyrim.ini` and `SkyrimCustom.ini` remains outside the core
until the isolated sentinel experiment resolves it; the code does not invent a
precedence rule.
The stock master alone appeared inconsistent with the captures because
`Update.esm` wins the three relevant GRAS records: densities `40`, `74`, and
`30` exactly explain the captured scalars.

## First load-order validation

The new `offline_load_order_scan` accepts plugins in explicit load order. It
decodes each TES4 MAST list and small-master flag, resolves record headers to
origin plugin/local-ID FormKeys, and retains the last record for each key. Skyrim
SE's full and `0xFE` light FormID layouts are supported, including the record-
header fallback that treats an out-of-range master index as originating in the
current plugin.

Running the tool over `Skyrim.esm` followed by `Update.esm` produced 880,125
winning records from 886,074 sources in about 0.21 seconds. All three captured
GRAS probes are Skyrim-origin keys whose winners are supplied by `Update.esm`.
The tool currently keeps whole plugin files and a general all-record winner map
in memory (about 445 MiB peak for this diagnostic); streaming and type-filtered
indexes are straightforward later performance work.

`FormIdResolver` now reuses one normalized full/small master context per source
plugin and distinguishes payload references from record identities: raw zero is
null only for a reference. `offline_load_order_scan` resolves LTEX GNAM, LAND
BTXT/ATXT/VTEX, and LAND's WRLD/CELL group context, then verifies the target
record type. Deleted winning records suppress their earlier FormKey before
downstream decoding.

The two-plugin pass resolves 158,987 non-null payload references with zero type
mismatches. The six-plugin pass resolves 257,630, including references decoded
in a load order containing a real `0xFE` plugin, also with zero type mismatches.
It reports 279 deleted winners, 13,089 null LAND texture links, and 101 dangling
LAND links; every dangling link is the same nonexistent vanilla FormKey,
`skyrim.esm:000844`. This malformed official input is reported rather than
silently replaced.

The default/base-texture helper is now also standalone: it returns
`1.0f - sum(alpha[0..4])*(1/255.0f)` using float arithmetic and no local clamp.
The `0.3.22` LAND capture closes the input side for the observed record as well:
ATXT layer number selects byte channel `0..5`, missing VTXT samples are zero,
and each supported opacity becomes `uint8(opacity*255.0f)`, truncating toward
zero. `ExpandLandscapeAlphaPlane` validates the quadrant, position, layer, and
opacity domains before building that plane.

For stock Tamriel LAND `0000A772`, every one of 1,288 sparse samples and every
byte in the complete 6,936-byte standalone plane matches the engine capture.
This does not yet prove duplicate-entry behavior or how neighboring LAND records
affect boundary sampling.

The caller-side spatial scaffold is now standalone too. For cell `(2,-14)`,
VTXT position 18 in quadrant zero maps to world vertex `(8320,-57216)`; manager
inset one and half-extent 128 turn that into first patch base
`(8192,-57344)`. `BuildGrassPatchAnchors` reproduces the engine's Y-inner,
X-outer, quadrant-outer order across all 256 patches. The first three observed
bases and the complete traversal are covered by exact regression tests.

## Performance baseline

The varied-input release benchmark decoded 20,000,000 packed instances in
`0.323696` seconds, approximately 61.79 million records per second on one thread.
This measures only the 32-byte instance codec, not plugin resolution, candidate
generation, collision, or cache output.

## Random sequence validation

`GrassRandom` implements the captured engine recurrence rather than
`std::mt19937`. Caller ID `15372` reseeds the shared object with the signed
generation-coordinate product; context `(2,-14)` becomes `0xFFFFFFE4`. From
that seed, tests reproduce all 14 density results before the first accepted XY
pair, followed by the exact captured X, Y, lighting, rotation, and height draws.
This closes deterministic RNG state for the controlled single-job prefix while
leaving multi-job interleaving as an explicit unknown.

## Candidate-grid validation

`BuildGrassCandidateGrid` implements the positive-input subdivision formula
from candidate function ID `15381`. With the captured 128-unit half-extent and
default `iMinGrassSize=20`, GRAS position ranges `32`, `30`, and `40` yield
dimensions `8`, `8`, and `6`; a runtime setting sweep to 50 yields `5` for all
three. Tests also preserve the engine's float operation order for half-cell and
full-cell widths. Malformed positive inputs whose division result is nonfinite
or cannot be represented as a 32-bit dimension return an unsupported empty grid;
no unverified runtime fallback is substituted.

The packed-coordinate rebase is also standalone. Signed cell coordinates are
truncated toward zero into 12-cell blocks and multiplied by 4096 world units.
`ComputeGrassBlockOrigin({2,-14})` returns `(0,-49152)`, and rebasing the first
world candidate produces the captured packed-local `(8416,-8020)` exactly.

LAND alpha vertices and caller patch traversal are standalone as well. The
captured manager inset one selects odd 17-by-17 quadrant vertices; subtracting
half-extent 128 yields 256 ordered 256-by-256 bases covering the exterior cell.
The fixture's first Y-inner and X-outer transitions match the runtime log.

Cross-cell selection is now explicit: `ComputeExteriorCellCoordinates` maps the
first accepted candidate `(8416,-57172)` to `(2,-14)` and handles negative
boundaries with floor semantics rather than toward-zero division. Unsupported
nonfinite and out-of-32-bit-domain floats return no coordinate.

The primary LAND terrain-normal path is now standalone. ID `18754` constructs
the checkerboard triangle, chooses the nearest of its three quadrant-local
vertices for caller flag `4`, preserves descriptor order on equal distances,
and stores that position at `+0x3C`. `SampleLandscapeGrassNormal` maps the
selected 17x17 quadrant position into the overlapping 33x33 VNML grid, decodes
the signed bytes, pre-scales by `1/127`, computes one reciprocal length, and
multiplies all components in the order used by ID `18829`. Five stock LAND
positions now match captured engine normals exactly. The provisional
interpolated-normal model remains rejected; neighboring-cell and non-LAND
fallback output contracts are still incomplete.

The primary color output is standalone too. `SampleLandscapeGrassColor` reads
the three unsigned VCLR bytes at the same selected vertex, multiplies each by
the captured single-precision `1/255` constant, and emits alpha `1.0`. Four
stock/captured comparisons match exactly, including the operation-order-sensitive
`254 * (1/255)` value `0.9960784912109375`. For a missing-VCLR record, the
record-level overload emits opaque white after the same extent validation. This
is based on vanilla LAND `00009FD1`'s captured loaded plane, which contained
`0xFF` in all 3,468 RGB bytes.

The candidate-density prefix now consumes real LAND bytes rather than a test
mask. Numbered layers select one of six interleaved alpha channels in a
row-major 3x3 neighborhood; the base layer uses the first-five-channel
remainder. `EvaluateGrassCandidate2D` performs the exact bilinear sample,
`trunc(density*32768)`, bounded density draw, two full-width position draws,
jitter, block rebase, and binary16 coordinate round trip. The first decoded
RockGrass candidate matches the captured grid coordinate, draws, packed XY,
and world XY exactly.

Water and slope filtering are now standalone. The public eight-value GRAS
water state maps directly into the candidate context: states zero through five
select the decoded inclusive interval branches and states six/seven bypass
that height filter. Skyrim's slope values are not host `cosf`; the core
recreates the engine's 512-entry float table from its step, range reduction,
and polynomial. Selected values and the complete private comparison match
bit-for-bit. Normal Z uses inclusive maximum/minimum-slope cosine bounds.

GRAS object bounds are now retained for scene queries. `DecodeGrassRecord`
accepts at most one 12-byte `OBND` and decodes its six little-endian signed
16-bit values as `minX,minY,minZ,maxX,maxY,maxZ`; absence remains explicit.
The signed representation matters for grass models whose lower extent is below
their origin. Duplicate or wrong-sized OBND data fails the GRAS record instead
of supplying guessed collision dimensions.

## Scene-query core boundary

`CompileBaseLandCell` can now require an injected `GrassSceneQuery`. It invokes
the query only after density, water, and slope acceptance and before the
lighting/rotation/height RNG tail. The candidate contains GRAS identity and
runtime FormID, terrain XYZ/normal, slope/water modes,
optional signed object bounds, and the current parameter-run fit state.

The five result statuses are handled distinctly: `accepted` continues at the
terrain position, `rejected` skips the accepted tail, `relocated` replaces Z
and normal, `unsupported` terminates the cell as `unsupportedScene`, and
`queryError` terminates it as `sceneQueryFailed`. Counters separately expose
queries, unchanged accepts, rejects, relocations, unsupported results, and
errors. Unknown enum values also fail as scene-query errors.

A relocation is accepted only when its height is finite and differs from the
terrain height, every normal component is finite, and the double-precision
squared normal length is finite and within `0.001` of one. Invalid relocation
data fails the cell. Every successful relocation intrinsically sets the shared
parameter-run fit-to-slope state; `forceFitToSlope` can set the same persistent
state on any status, matching the audited false-cliff mutation boundary.

Every query exposes one immutable WRLD FormKey, CELL FormKey, and coordinate
pair. The caller separately supplies the expected resolved identity;
compilation requires exact equality with the query binding and with the LAND
coordinates before the first query. Overlapping coordinates in different
worldspaces therefore cannot select a global scene accidentally. Candidate
grass identity is a non-owning FormKey pointer valid for the compile call,
avoiding plugin-name allocations in the per-candidate hot path.

Payload FormIDs use a strict source-context policy: zero remains null, but a
nonzero full/small index outside the corresponding master/current array is an
error. The separately pinned injected-record-header behavior still maps an
out-of-range header index to the current plugin. Payload strictness is a
conservative malformed-input policy rather than a claim about every malformed
record Skyrim might tolerate. Stock placement/inventory totals are unchanged.

The CLI does not yet inject a collision backend. Both logical placement and
generation emit `scene_query_mode:"primary-terrain-only"`, pass no query, and
therefore report all six scene counters as zero. This names a bounded mode; it
does not assert an empty collision scene or NGIO collision compatibility.

The placed-reference inventory resolves and validates physical WRLD/CELL
ownership before it classifies NAME base failures. Missing, deleted, or
invalid-base entries therefore retain normalized owner provenance for localized
fail-closed scene indexing, while an owner fault takes precedence. Every entry
also carries its opaque dense winning-record identity; neither fact implies
runtime attachment or enabled state.

## Winning base-definition boundary

The placed-reference output can now feed a distinct base-definition inventory.
It resolves later winners, deduplicates resolved FormKeys in first-reference
order, and retains first-use, use-count, plugin, record, type, and status
provenance. Supported definitions require one signed 12-byte `OBND`.

Only the exact 23 generic-model REFR base types decode optional `MODL` strings.
ARMO is labeled as a distinct world-model schema, ASPC/SOUN/TXST as no-model
schemas, and NPC_ as a composite actor. Malformed, unsupported, missing, and
deleted records remain explicit. This is plugin metadata for later scene work;
it does not choose armor/actor models or create collision bodies.

## Compact winner lookup boundary

`WinningRecordIndex` converts an existing resolved-winner snapshot into sorted
20-byte rows while interning each plugin name once. It provides immutable
missing/live/deleted, type, and source-provenance lookup plus deterministic
iteration. Successful lookups also expose an opaque dense 32-bit identity for
compact downstream rows, with reverse lookup only through the owning index.
Invalid source indices, duplicate FormKeys, and deletion-state
disagreement reject construction. This is a memory/lookup prerequisite for a
later scene builder, not a new record-resolution or runtime-membership rule.

A stock Skyrim.esm-plus-Update.esm diagnostic requested 713,023 reference
entries, skipped the 93 tombstones without resolved bases, and deduplicated the
rest to 15,970 base FormKeys. Outcomes were 12,185 decoded generic models, 822
generic bases without `MODL`, 233 ARMO schemas, 262 no-model schemas, 2,467 NPC_
schemas, and the one known unsupported SPEL base. Every missing/deleted winner,
missing/malformed OBND, malformed model, and malformed payload counter was zero.

## CLI compile planning boundary

`offline_compile_plan Skyrim.esm Update.esm` scans real inputs, resolves winning
records, joins LAND context to winning exterior CELL coordinates, and emits
NDJSON progress plus sorted worldspace/cell jobs. The local stock two-plugin run
resolved 15,648 LAND jobs across 34 worldspaces with zero missing coordinate or
context joins in about 0.50 seconds. It reports `estimated_output_bytes: null`
until accurate placement supplies exact counts; presenting a fabricated size
estimate would violate the evidence policy.

Its control plane is parser-only and directly testable. `--help`/`-h` and
`--version` return zero with human-readable output tied to `OGC_VERSION` and do
not inspect plugins, settings, assets, or output directories. These successful
control responses are not schema-1 NDJSON; execution and execution-error runs
retain the one-object-per-line schema-1 contract. Options must precede the
explicit plugin order, `--generate-grass` implies base-LAND compilation, and
generation still requires both an explicit asset source and at least one plugin.
The preferred max-grass flag is `--max-grass-types-per-texture`; the historical
`--max-grass-types-per-texure` alias remains accepted with exact spelling
provenance for Skyrim's `iMaxGrassTypesPerTexure` setting.

Generation also accepts the explicit `--resume-identical` policy, mutually
exclusive with `--replace-existing`. It reuses an existing planned CGID only
when bounded exact-byte comparison matches the canonical encoding after
whole-run preflight; missing leaves use create-new atomic publication. Any
mismatch, read/unsafe/case/stale conflict fails before writes, and every reused
leaf is revalidated after repeat assembly. Schema-1 output distinguishes
`reused-identical` cells and reused file/byte counters from actual publication
attempts. This is a deliberate offline safety policy, not native Skyrim resume
evidence; ADR-0013's ordinary path-race limitation remains.

## Generator boundary

`offline_compile_plan --generate-grass` now resolves caller-ordered loose/BSA
assets into the geometry catalog, assembles every ready logical cell, performs
whole-run semantic/filename/destination preflight, and publishes validated
CGIDs atomically with exact size, progress, ETA, and per-cell status. The final
Skyrim-plus-Update run produced and strictly round-tripped all 15,648 planned
files. Default publication is no-clobber and replacement is explicit. Both
modes reject case-mismatched or duplicate case-folded CGID names and stale
unplanned CGIDs before output preparation; the unverified four-byte zero-type
document requires a separate explicit opt-in.

The controlled pinned-LZ4 stock validation used only explicit Skyrim.esm and
Update.esm inputs plus `Skyrim - Meshes1.bsa` before `Skyrim - Meshes0.bsa`.
Create-new produced 15,648 files and 438,678,257 bytes; all-existing
`--resume-identical` reused all files with zero writes; a same-size mismatch
failed before publication; and a one-missing-leaf run published exactly one
file while restoring the create-new manifest. The complete final corpus passed
the existing strict inspector with four workers and exact byte round trips for
all 15,648 files. This confirms the offline control/output path only and does
not add native resume or collision/scene accuracy evidence.

The next accuracy boundary is not container or CLI wiring. It is the loaded
reference/Havok collision and cliff-relocation scene, followed by the Soul
Cairn missing-VHGT initializer and broader mod-list asset/profile discovery.
Those stay explicit blockers rather than guessed data.
