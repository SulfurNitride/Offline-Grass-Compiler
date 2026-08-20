# Skyrim 1.6.1170 grass candidate function

- Status: Complete function mapped; grid, RNG, packing, and five terrain samples validated
- Runtime: `1.6.1170.0`
- Address Library function: ID `15381`
- Function range: RVA `0x203810` through `0x20434F` (`0xB40` bytes including
  the terminal jump table and alignment padding)
- Private capture run: `20260817T022530Z`
- Raw function SHA-256:
  `04da906915164c4c9b201cf378cb9b699e8e1fd3c695123291f6206dc0d90c33`

Raw executable bytes and generated disassembly remain under ignored
`captures/private/`; they are not part of the repository.

## Confirmed runtime facts

Address Library IDs `15381` and `15382` resolve to RVAs `0x203810` and
`0x204350`, respectively. The captured function has one normal return at
`0x203DED`; executable logic continues after that return through branch targets
used by a six-entry jump table. The last executed backward branch is at
`0x20431D`; `0x204322` begins the embedded table/alignment tail.

NGIO's AE injection is at `15381 + 0x664`, RVA `0x203E74`. The live instruction
there is:

```text
movss xmm6, dword ptr [rbp-0x68]
```

This exactly matches the instruction NGIO replays after an accepted candidate.
NGIO's pinned source supplies the AE calling context:

- LAND: `rdi`
- candidate `x`: `[rsp+0x50]`
- candidate `y`: `[rsp+0x54]`
- candidate `z`: `xmm7`
- terrain normal output: `[rsp+0x40..+0x48]`
- `GrassParam*`: `rbx`

Evidence: NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, `src/Hooks.cpp:212-328`,
combined with the private live capture.

Immediately before the seam, Skyrim copies a three-float normal into
`[rsp+0x40..+0x48]` and rejects the candidate when its Z component lies outside
two precomputed limits. Therefore NGIO's object/cliff acceptance seam is after
base terrain sampling and base slope rejection, not at the beginning of
candidate generation.

## Candidate loop and acceptance pipeline

The function itself contains nested candidate-grid loops. The observed order is:

```text
derive grid dimensions and spacing
  -> interpolate a scalar from a four-corner input field
  -> probabilistic density gate using random(0x7FFF)
  -> randomize candidate X/Y inside the grid sample
  -> query terrain/surface data for position and normal
  -> apply a six-way constraint switch and slope-normal-Z limits
  -> NGIO acceptance/cliff seam
  -> derive per-instance color/lighting variation
  -> pack position/color values
  -> optionally build and pack slope-fitting orientation
  -> pack height variation and two zero values
```

The four-corner scalar is loaded from a 3x3 row-major float grid at
`GrassParam+0x28`, bilinearly interpolated, and converted to a threshold before
the random comparison. The field's role as the effective per-form density grid is
Confirmed. Its caller-side construction is described below.

Calls at RVAs `0x2A9390`, `0x2AB450`, `0x19FFC0`, `0x1A0100`, and `0x1A0240`
participate in candidate surface/terrain sampling. Their complete loaded bodies
are captured. ID `18754` builds a LAND-local grid/triangle descriptor after an
inclusive cell-extent check; fallback IDs `13344`-`13346` floor world XY into
signed 4096-unit exterior CELL coordinates before lookup. The exact output
contracts of the wrappers' deeper dispatches remain unknown. A bounded
diagnostic found both observed ID `18772` normal outputs equal the
normalized signed VNML vector selected by descriptor index `+0x3C`; the first
raw vector `(-5,5,126)` exactly reproduces the accepted normal. This disproves
ordinary checkerboard VNML interpolation. Complete ID `18754` analysis now
confirms that caller flag bit `4` chooses the nearest of the three ordered
checkerboard-triangle vertices, preserves descriptor order on ties, and directly
addresses exact 128-unit vertices. The standalone primary LAND sampler matches
five captured normals exactly using ID `18829`'s single reciprocal-length
multiply order. Complete ID `18795` further proves
the four-float output is selected unsigned VCLR multiplied by `1/255`, with
literal alpha `1.0`; four captured comparisons match exactly. Missing VCLR is
now confirmed as an opaque-white loaded plane. Non-primary flags and deeper
fallback behavior remain Unknown.

## Candidate-grid dimensions and spacing

The function reads `halfExtent=128` from the grass manager, the current GRAS
position range from `GrassParam+0x0C`, and `iMinGrassSize` from RVA `0x1FD6430`.
For positive inputs it computes:

```text
dimension = min(trunc(2*halfExtent / positionRange),
                trunc(2*halfExtent / iMinGrassSize))
halfCellWidth = (2*halfExtent) * (1/dimension) * 0.5
```

The two nested loops each execute `dimension` times. Cell centers are spaced by
`2*halfCellWidth`, XY jitter spans one half-cell in either direction, and the
3x3 density plane is sampled at normalized cell-center coordinates. Default
`iMinGrassSize=20` produced dimensions `8`, `8`, and `6` for position ranges
`32`, `30`, and `40`. An isolated `iMinGrassSize=50` sweep capped all three at
five. Exact evidence and the standalone helper are documented in
[the candidate-grid note](grass-grid-layout-1.6.1170.md).

The caller's `+0x18` base pointer is also resolved. Helper ID `18756` maps a
quadrant and 17-by-17 LAND alpha position to world XY with 128-unit vertex
spacing and 2048-unit quadrant offsets. The caller subtracts half-extent 128,
then visits eight Y bases inside eight X bases for each of four quadrants.
`GrassOracle 0.3.31` directly confirmed inset one and the first bases
`(8192,-57344)`, `(8192,-57088)`, and `(8448,-57344)` for cell `(2,-14)`.
This produces 256 ordered 256-by-256 patches per exterior cell.

## GrassParam fields confirmed in this function

The runtime `GrassParam*` is read directly at only three offsets:

| Offset | CommonLib name | Observed use |
|---:|---|---|
| `0x10` | `heightRange` | Scales a final signed random value before packing. |
| `0x14` | `colorRange` | Scales a random color/lighting variation before packing. |
| `0x22` | `fitsToSlope` | Selects computed slope-fitting orientation versus the default orientation path. |
| `0x28..0x48` | unnamed | Row-major 3x3 effective-density grid sampled by the candidate gate. |

The containing input context also supplies the `GrassParam*`, base position,
density field, and surface-query object. Offsets `+0x30`, `+0x34`, `+0x38`,
`+0x3C`, and `+0x40` are respectively water distance, public water state,
water level, minimum slope degrees, and maximum slope degrees.

The gate threshold is exact `trunc(sampledDensity*32768.0f)`. Public water
states zero through five select the decoded height intervals, while states six
and seven bypass height rejection in this function. Slope degrees index the
runtime-generated 512-entry table through
`trunc(float(degrees)*1.422222137451171875)&511`; normal Z is then compared
inclusively between maximum- and minimum-slope cosine values. The standalone
initializer reproduces every runtime table bit pattern.

## Caller and effective-density construction

`GrassOracle 0.3.19` captured candidate-entry return RVA `0x201B14`, within
Address Library ID `15372` (`0x201610..0x20223F`). The caller allocates up to
sixteen `0x50`-byte GrassParam objects, calls ID `18758` at RVA `0x2A9F90` to
build them, and dispatches each returned object to ID `15381`.

The complete ID `18758` range captured by `0.3.20` confirms:

- `TESGrass::GetDensity()` is converted to float and multiplied by `0.01f`;
- the normalized path samples nine positions through helper RVA `0x2A5590` and
  retains the density scalar only when `sample > threshold`;
- the byte-alpha path skips a layer unless at least one sample is `>25`, then
  retains the scalar only when `byte > trunc(threshold*255.0f)`;
- either grid is cleared if its ordered nine-value mean is below the threshold;
- negative thresholds become zero, while an input above `1.0f` becomes `0.9f`.

The runtime constants read by this function are `0.01f`, `1/9`, `0.9f`,
`1.0f`, and `255.0f`. The captured nonzero values are explained by winning
`Update.esm` GRAS records: densities `40`, `74`, and `30` become the observed
Rock, Fern, and Snow scalars. The public name/source of the threshold global and
the VTXT-to-runtime-byte expansion remain Unknown.

`GrassOracle 0.3.21` captured normalized helper ID `18723` at RVA `0x2A5590`.
It returns `1 - sum(five alpha bytes)/255` for the selected quadrant and one of
289 vertices, or zero for a null loaded-data pointer/upper-bound failure. This is
the default texture's remainder after the five alpha layers.

`GrassOracle 0.3.22` captured the complete six-channel runtime byte plane for
LAND `0000A772`. Comparing it with the standalone decoder proves direct ATXT
layer ordering, zero fill, and truncating `opacity*255.0f` quantization for all
1,288 VTXT entries in that LAND; the complete 6,936-byte planes are identical.

## Packed per-instance representation

Address Library ID `76217` at RVA `0xE19360` is called before every 16-bit output
store. ID `76218` at `0xE19410` is called immediately after two early conversions
to round-trip those values back to float. `GrassOracle 0.3.18` captured both
complete helper bodies. They are standard IEEE binary16 float-to-half and
half-to-float routines; the encoder rounds ties to even and canonicalizes NaN as
`0x7FFF`.

Every accepted candidate advances the output index by exactly 16 16-bit words,
or 32 bytes:

- Words 0-2: block-local/rebased candidate X, Y, Z.
- Word 3: exact weighted terrain-color and color-range variation scalar.
- Words 4-12: nine orientation matrix values, from either the `fitsToSlope` or
  default path.
- Word 13: signed `heightRange`-scaled variation.
- Words 14-15: literal zero.

All 64 triples in private run `20260817T033531Z` match the standalone binary16
encoder exactly for words 0-13. The first pre-pack record was
`(8416,-8020,1459.25,0.91375792)` and the first committed prefix was
`701C EFD5 65B3 3B4F`.

The context cell coordinate is grouped into 12-cell blocks using signed division
truncated toward zero. The block origin is
`trunc(cell/12)*12*4096`. Context `(2,-14)` therefore produces origin
`(0,-49152)`, the exact world-to-packed difference across all 64 captured pairs.
The word-3 derivation is now exact: ordered `0.31R + 0.37G + 0.32B`, multiplied
by the decoded color-range random factor and clamped to `[0,0.99]`.

## RNG behavior

Address Library ID `14774` (RVA `0x1E5190`) returns one process-global 624-word
random object, and ID `68276` (`0xCCA350`) advances and tempers it. The containing
caller explicitly reseeds it through ID `68275` with the product of the two
signed generation-context coordinates before entering the candidate work. The
density gate uses bound `0x7FFF`; XY, lighting/color, rotation, and height use
`0xFFFFFFFF`.

The exact non-standard seed/twist recurrences and first 19 matched outputs are
documented in [the focused RNG note](grass-rng-1.6.1170.md) and implemented by
the standalone `GrassRandom` class. Cross-job interleaving remains unknown, but
the single controlled context is no longer blocked on RNG reconstruction.

## Next instrumentation target

The next hook should not replace candidate generation. It should observe:

1. Non-primary surface flags and neighboring/non-LAND fallbacks.
2. Malformed GRAS position-range behavior if real enabled plugins contain it.

All instrumentation must be optional, exact-runtime, bounded, and written to
private captures. The shipped offline compiler remains independent of Skyrim.
