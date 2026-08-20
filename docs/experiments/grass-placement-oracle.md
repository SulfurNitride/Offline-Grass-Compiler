# Experiment: grass placement oracle

- Status: Stage 1.1 primary LAND terrain outputs, packing, patch/grid traversal,
  controlled-context RNG, candidate XY, slope, and water constraints complete
- Priority: P0

## Stage 0 - loaded-code capture

`GrassOracle` version `0.2.0` implements a non-invasive prerequisite probe for
Skyrim `1.6.1170.0`. It validates committed executable memory and records:

- The complete `0xB40`-byte candidate function from Address Library ID `15381`
  at RVA `0x203810` up to ID `15382` at RVA `0x204350`.
- NGIO's candidate seam RVA `0x203E74`, offset `0x664` within that function.
- Loaded paths for `d3dx9_42.dll` and `flowchartx64.dll`, distinguishing Proton's
  builtin DLL from a game-root proxy with the same module name.

It performs no writes to engine memory and installs no hook. The initial bounded
captures and complete-function capture are runtime-validated.

## Stage 1 - controlled placement and commit capture

`GrassOracle 0.3.37` installs signature-validated context hooks at these exact
Skyrim `1.6.1170.0` RVAs:

| Point | RVA | Captured evidence |
|---|---:|---|
| Candidate-loop entry | `0x2039EE` | Input context, GrassParam bytes, grid, manager inset/half-extent, patch base |
| Accepted candidate | `0x203E74` | GRAS FormID, XYZ, normal, ranges, flags |
| Pre-pack values | `0x203F03` | Three block-local coordinates and lighting/color scalar |
| Final orientation | `0x2041E9` | Nine orientation-matrix floats |
| Committed record | `0x204303` | GRAS FormID, output index, 16 packed words |
| Clone prerequisite diagnostic | `0x519419` | Owner and scene-template pointer |
| Candidate caller return | `0x2039EE` | Return RVA within caller ID `15372` |
| RNG seed | `0xCCA2D0` | Seed value and shared object identity |
| RNG draw results | five candidate call sites | XY, lighting, rotation, and height raw draws |

It also read-only captures ID `18758` at RVA `0x2A9F90`, the complete
GrassParam builder, plus its two adjacent LAND helpers IDs `18756` and `18757`.
ID `18723` at `0x2A5590` captures the normalized/default-texture sample helper.
The complete ID `15372` caller range at `0x201610..0x20223F` is captured from
live executable memory; the resulting 3,120 bytes hash to
`8c2c707f7674b522fcc625b21a46a2386a856faf281f29068ffa2c3038b9a0fc`.

The fixture resolves Tamriel CELL `00009732` at `(4, -12)` and submits the cell
through Address Library ID `40744`. It does not load NGIO. The automated harness
uses a clean private grass directory, disables cache loading, enables native
creation/generation, and terminates after 64 committed records.

### Observed result

Private runs `20260817T032455Z`, `20260817T032538Z`, and `20260817T033055Z`
each recorded 128 candidate events and 64 commit events. Their canonical
candidate-plus-commit digest is identical:

`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`

This confirms repeatability only for the captured prefix of this fixture. The raw
logs remain ignored private evidence.

Private run `20260817T033531Z` added 64 pre-pack and 64 orientation records. For
all 64 triples, the standalone binary16 encoder reproduced committed words 0-12
exactly; word 13 was bounded by the GRAS height range and words 14-15 were zero.
Captured helper code confirms round-to-nearest-even IEEE binary16 behavior.

The first offline terrain cross-check also passed: the captured candidate
`(8416,-57172,1459.25)` resolves to Tamriel LAND `0000A772`. Five captured
positions prove that height sampling uses the checkerboard-triangulated LAND mesh,
not bilinear interpolation; the standalone implementation matches all five.

The builder capture confirms the nine values are a strict-threshold binary mask
scaled by `GRAS.GetDensity()*0.01f`, followed by a nine-value mean gate. The
byte-alpha path has an additional `>25` prefilter. Winning `Update.esm` GRAS
overrides explain all three captured nonzero scalars, and both builder paths now
have standalone regression tests.

The ID `18723` capture further proves default coverage is one minus the sum of
five runtime alpha bytes divided by 255. Private `0.3.22` run
`20260817T043735Z` captured all 6,936 bytes of LAND `0000A772`'s runtime alpha
plane. Expanding the decoded VTXT entries offline with direct layer channels,
zero fill, and truncating `opacity*255` quantization matched all 1,288 sparse
entries and the entire plane byte-for-byte. The runtime and reconstructed plane
SHA-256 is `84917746b125d88a797da2dd6c89f8198e6be90a081989897dca98c69adcd2b5`.

The RNG capture additionally proves coordinate-product reseeding. Context
`(2,-14)` produces seed `0xFFFFFFE4`; the standalone implementation matches 14
density results and the following first XY/lighting/rotation/height sequence.
Final `0.3.28` instrumentation retained the established canonical placement
digest. Two intervening hook designs that faulted or perturbed the sequence are
explicitly rejected in the focused RNG research note.

Default-setting `0.3.30` run `20260817T051719Z` logged half-extent 128,
`iMinGrassSize=20`, and candidate dimensions `8/8/6` for GRAS position ranges
`32/30/40`; it retained the canonical digest. A single-variable sweep set
`iMinGrassSize=50` in the isolated INI. Run `20260817T051814Z` logged dimension
five for all three forms, exactly confirming the static cap formula. Its changed
placement digest was
`5af889c99d32822f2681df8aa815e544b5a91a613e9edb356373d50d26b92529`.
The test INI was restored immediately after the sweep.

Reanalysis of the same loaded function and all 64 pack-input pairs resolves the
packed XY origin without another launch. Skyrim groups signed context cell
coordinates into 12-cell blocks using truncation toward zero and scales the
block cell by 4096. Context `(2,-14)` selects origin `(0,-49152)`; all 64
world/packed pairs have exactly that difference.

Loaded helper ID `18756` and caller ID `15372` resolve the `+0x18` patch base.
Run `20260817T053045Z` directly logged `vertex-inset=1`, half-extent 128, and
the expected 256-unit Y-then-X base progression beginning at the cell minimum.
The resulting 256 ordered patches cover the entire 4096-unit exterior cell;
the canonical candidate/commit digest remained unchanged.

Version `0.3.32` also captures the five complete LAND/fallback surface-query
bodies without adding hooks. Run `20260817T053916Z` retained the canonical
digest and proved the three fallback wrappers use signed floor division by 4096
for neighboring exterior CELL selection. Their deeper dispatch targets remain
an active experiment rather than an assumed offline implementation.

A bounded `0.3.33` post-call diagnostic found that both observed ID `18772`
normal outputs equal the normalized signed VNML vector selected by descriptor
index `+0x3C`; the first is raw `(-5,5,126)`. This directly disproved a
provisional checkerboard-interpolated VNML sampler. However, the diagnostic hook
changed the canonical placement digest to
`0246f53ecd5fca6794bdfe067ec77cf8c86a9207abe6ebaf1ddcf494afdd4cb0`,
so both hook and approximation were removed. Restored `0.3.34` run
`20260817T055210Z` returned the established
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`
digest.

Subsequent complete-body analysis resolved the primary caller configuration
without another runtime hook. ID `18754` builds the checkerboard triangle and,
for caller flag bit `4`, selects the nearest ordered vertex into descriptor
`+0x3C`; exact 128-unit vertices use a direct shortcut and distance ties keep
the earlier descriptor entry. `OfflineGrassCore 0.1.1` reproduces this path and
matches five stock LAND samples to captured normals within one float ULP. The
remaining experiment is narrowed to ID `18772`'s non-normal outputs and the
neighboring/non-LAND fallback dispatches.

`GrassOracle 0.3.35` then captured adjacent output helpers IDs `18793`-`18795`
without a new hook and retained the canonical placement digest. ID `18795`
proves the captured four-float buffer is selected unsigned VCLR RGB multiplied
by the stored `1/255` float plus literal alpha `1.0`. The standalone path matches
four captured colors exactly.

A temporary `0.3.38` diagnostic moved the isolated cell request so the first
processed surface was vanilla LAND `00009FD1`, a grass-linked record without
VCLR. Its loaded 3,468-byte color plane was entirely `0xFF`, confirming opaque
white as the missing-record fallback. The probe was removed and final `0.3.37`
was rebuilt and rerun with its canonical Riverwood fixture. The active surface
experiment is now limited to non-primary descriptor flags and deeper fallbacks.

Temporary diagnostics `0.3.39` through `0.3.41` resolved the candidate's exact
`32768.0f` density multiplier and the engine-generated 512-entry slope table.
The initialized table was first captured, then a page-local write watch located
its initializer, and finally the bounded paired sine/cosine routine and constants
were captured. The standalone range-reduction polynomial reproduces all 512
float bit patterns; no captured table is embedded in the product.

The complete caller also proves direct GRAS field mapping: distance from water,
underwater state, minimum slope, and maximum slope become context offsets
`+0x30..+0x40`. Candidate states zero through five implement the six decoded
height intervals, while public states six and seven skip the height switch and
continue at slope testing. The temporary diagnostics were removed, and restored
`0.3.37` run `20260817T070154Z` retained the canonical digest.

A temporary `0.3.36` read-only range captured vector normalizer ID `18829` and
resolved the remaining one-ULP normal arithmetic, but its extra startup logging
changed the placement digest. Final `0.3.37` removes that range and restores the
canonical digest. With the captured `1/127` pre-scale and reciprocal-length
multiply order, all five standalone normal comparisons are now exact.

## Objective

Capture enough authoritative runtime data to derive Skyrim's deterministic grass
candidate and instance-generation rules without requiring Skyrim in the final tool.

## Instrumentation points

### Point A - candidate acceptance seam

Use NGIO's documented injection region inside relocation `15212/15381` to record:

- Runtime and plugin versions.
- Worldspace and cell FormKeys/coordinates.
- LAND and sampled LTEX identity.
- GRAS FormKey and model.
- Candidate `x/y/z`.
- Terrain normal.
- Full `GrassParam` bytes.
- Relevant grass INI settings.
- Base-engine acceptance; later experiments will add independently implemented
  collision and cliff results.

### Point B - committed instance seam

The complete disassembly locates the 16-word instance packing span at RVAs
`0x203EFA` through `0x204303`. The current hooks record all source floats and all
16 raw words. The binary16 mapping is now confirmed; the remaining representation
questions concern patch construction/order and the patch auxiliary's source.
The fourth scalar and both orientation branches are now exact; CGID container
framing is resolved separately in `cgid-framing.md`.

### Point C - cache output

Record touched files, hashes, sizes, and a semantic decode plus byte-exact
round trip of every generated CGID with the standalone strict reader.

## Controlled fixtures

Each fixture changes exactly one independent variable:

1. Flat single-texture LAND with one GRAS form.
2. Same cell at different coordinates.
3. Same content in a different worldspace.
4. GRAS density sweep.
5. `iMinGrassSize` sweep. (Initial 20-to-50 cap behavior complete.)
6. Position-range sweep. (Stock values 30, 32, and 40 complete.)
7. Height-range and uniform-scaling combinations.
8. Minimum/maximum slope sweep on a known plane.
9. Water-state and water-distance matrix.
10. Two GRAS forms on one LTEX.
11. Two LTEX layers with controlled alpha percentages.
12. Cell-boundary and neighboring-LAND cases.
13. One primitive collision object per supported shape.
14. Rotated/scaled/negative-coordinate reference cases.
15. NGIO cliff placement and false-cliff cases.

## Repetition protocol

For every fixture:

1. Run the same input at least three times from a clean cache.
2. Compare candidate sequence, accepted set, and final instance set.
3. Change one input only.
4. Store metadata and hashes with the capture.
5. Record whether output is byte-identical and semantically identical.

## Initial acceptance criteria

- Identical inputs yield a characterized deterministic or nondeterministic result.
- Every candidate can be associated with worldspace, cell, LTEX, and GRAS.
- Candidate generation can be separated from NGIO filtering.
- Unknown `GrassParam` fields have change correlations recorded.
- A simple flat fixture can be reproduced offline with exact semantic placement.

## Safety and repository policy

Instrumentation source may be committed. Proprietary executable bytes, game
assets, and raw captures containing redistributable game content must remain in
`captures/private/` and must not be committed.

## Neighbor flags-5 boundary closure

No-NGIO captures `20260817T080647Z` and `20260817T080922Z` close the flags-5
neighbor normal route. The wrapper first invokes ID `18754` with flags `5`.
Complete ID `18774` then recognizes the selected vertex XY materialized at
descriptor `+0x30/+0x34`, samples `+0x3C` through ID `18794`, and copies that
VNML to both normal outputs. Missing cell/LAND lookup returns failure rather
than authorizing an owning-edge clamp.

The standalone owning-first regression uses an exact `cell minimum + 4096`
position to prove that the inclusive maximum does not switch cells, then a
position just beyond it to prove 4096-unit floor selection of an explicitly
provided neighbor. Missing neighbor input must remain an explicit failure.

**Unknown:** ID `18774`'s generic non-flags-5 interpolation branches are outside
the grass caller's confirmed contract. Any future consumer of other flag
combinations needs separate vector-output fixtures before those branches are
implemented.
