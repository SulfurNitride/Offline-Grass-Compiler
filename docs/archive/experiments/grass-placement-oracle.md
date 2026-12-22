# Experiment: grass placement oracle

- Status: Stage 1.1 primary LAND terrain outputs, packing, patch/grid traversal,
  controlled-context RNG, candidate XY, slope, and water constraints complete
- Priority: P0

## 2026-09-12 current-host logical placement regression

**Confirmed (controlled offline stock inputs):** the fresh CachyOS Release
`offline_compile_plan --compile-base-land` binary processed the ordered
`Skyrim.esm`, `Update.esm` pair twice with no `--generate-grass` option. Each
run emitted 15,648 ready cell events across 34 worldspaces, tested 88,939,406
candidates, accepted 13,600,394 instances, and reported 435,212,608 logical
payload bytes. The target Tamriel LAND `skyrim.esm:00A772` again reported
42,452 candidates, 7,781 accepted instances, seven types, and 248,992 logical
payload bytes. Both runs reported `files_published=0`; target assembly and
publication statuses were `not-requested`. No game process was launched.

The 15,648 complete `cell` NDJSON lines are byte-identical between runs,
SHA-256 `bc13c484d17bb796b735ce45d1ef84d7ab375036e8e08e2a0b66cb7a1580a3c7`.
The target subset consisting of `landscape`, placement status/candidates/
instances/types/type summaries/payload bytes, assembly status, and publication
status has canonical sorted-key compact-JSON SHA-256
`dfb1dca559061acb5f5438a63a0573ee7b7e623a52d7aa7642c91164223a1088`.
The complete summaries differ only in `elapsed_seconds`. This reproduces the
historical logical counts. The separate target-CGID comparison below tests
serialized output against the retained native fixture.

The local input SHA-256 values are `Skyrim.esm` =
`2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107`
and `Update.esm` =
`c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`.
The Release CLI SHA-256 is
`2f0ac6881451f5314fa248be89bd0d3e5e7f0e37e9676a1e6d2a8a9691519ed9`;
the uncommitted working tree is based on commit
`af4543d997b5d1cf996e8ee5d3aa5c6adb3887a0`. Raw game-derived NDJSON
remains only under ignored `captures/private/`.

Reproduce from the repository root with those local inputs:

```bash
build/offline-sep12/offline_compile_plan --compile-base-land \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  > captures/private/sep12-base-land-two-master.ndjson
```

The `--compile-base-land` diagnostic path is selected in
`offline/src/CompilePlanCli.cpp:128-135`; generation requires the separate
`--generate-grass` option at lines 226-233 and is not part of this check.

### Current-host primary-terrain CGID publication check

**Confirmed (controlled offline stock inputs and private output):** a
create-new run with the same ordered ESMs, `Skyrim - Meshes1.bsa` before
`Skyrim - Meshes0.bsa`, and explicit `--allow-unverified-empty-cgid` published
15,648 regular CGID leaves in a fresh ignored `captures/private/` Grass
directory. The complete event reports 15,648 attempted/published files,
zero failures, 438,678,257 published bytes, and 13,600,394 placement
instances. The target LAND output is 250,410 bytes with seven grass types,
29 patches, and 7,781 instances.
Of the published leaves, 9,854 are four-byte zero-type documents; their
native publication policy is the separate
[empty-cell experiment](cgid-empty-cell-publication.md).

An eight-worker read-only pass reopened every published leaf using
`offline_cgid_inspect`. All 15,648 decoded, measured to their file size,
and re-encoded byte-for-byte. Their aggregate is 21,465 grass types,
62,174 patches, 13,600,394 instances, and 438,678,257 bytes. The sorted
`sha256 + two spaces + relative leaf name + newline` manifest is SHA-256
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`,
exactly the historical 0.2.0/0.2.1 project-output manifest recorded in
`docs/build-report.md:8484-8486,8947-8950`. This establishes current-host
byte identity with that project-generated corpus. It does not repeat a
native writer run or independently validate empty-cell behavior.

The Release `offline_compile_plan` used for that run has SHA-256
`2f0ac6881451f5314fa248be89bd0d3e5e7f0e37e9676a1e6d2a8a9691519ed9`;
the strict inspector binary SHA-256 is
`149209cd3fa89bbb73a5deadd71e62700f06e6148ccb55a03e9ca17d24f41a5e`.
The mesh input SHA-256 values are `Skyrim - Meshes1.bsa` =
`49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880`
and `Skyrim - Meshes0.bsa` =
`3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d`;
the ESM hashes are recorded above. Only the `captures/private/` output
contains game-derived CGIDs. No Skyrim, NGIO, or other game process ran.

Reproduce from the repository root using a fresh absolute private directory:

```bash
build/offline-sep12/offline_compile_plan \
  --generate-grass "$PWD/captures/private/sep12-base-land-generated/Grass" \
  --allow-unverified-empty-cgid \
  --allow-unverified-no-grass-worldspace \
  --allow-unverified-missing-ltex \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes1.bsa' \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes0.bsa' \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  > captures/private/sep12-base-land-generated/generation.ndjson
```

The output root must not already contain those leaves; create-new policy
will refuse rather than overwrite. The current compiler also requires the
separate NoGrass-worldspace opt-in for eight nonempty jobs and the separate
missing-LTEX opt-in for 37 CWTestHold jobs; the original publication predates
both gates. These opt-ins make no claim about native
empty cache documents, NoGrass writer behavior, or
collision-modified output. The previous native fixture's allocator-derived
triangle-total exception remains a separate historical comparison boundary.

### Current-host target comparison with the retained native fixture

**Confirmed (private fixture and newly published target):** the August 17
native `Tamrielx0002y-014.cgid` has SHA-256
`f0e1d1cefd6357074e1c9f95404e0c685ecfa941d8e4992eaf384437b8fbfa1c`;
the September 12 project output has SHA-256
`782b2e6b682a11c5107695427415de63360f46bec2c14dbeb81018e4491a285e`.
Both are 250,410 bytes with seven types, 29 patches, and 7,781 instances.
A fresh structural pass over both encodings locates all patch `instanceAux`
fields by the framing in `offline/src/Cgid.cpp:93-184,340-415` (local source
SHA-256 `482686e386b60616ba5464fdad3145aacd626eb662962db8082495fe847877c2`).
Exactly 36 bytes differ, occupying the entire four-byte `instanceAux` field
of nine patches; the new output has canonical zero in those fields. Clearing
all 29 `instanceAux` fields in both files makes them byte-identical, with
normalized SHA-256
`782b2e6b682a11c5107695427415de63360f46bec2c14dbeb81018e4491a285e`.
No type metadata, bounds, instance counts, strides, or packed instance words
differ. This independently repeats the earlier target structural comparison
using newly generated bytes and the retained native capture, not a new game
run. The constructor-uninitialized nature and unresolved load/render policy
of native triangle-total residue are documented in the August 17
`CGID triangle-total constructor omission` research-log entry. The native
fixture and new CGID remain only under ignored `captures/private/`.

### Current-host all-existing resume check

**Confirmed (read-only reuse of the private project corpus):** after the
create-new publication above, a current Release run over the same ordered
ESMs/BSAs and output root with `--resume-identical` and explicit
`--allow-unverified-empty-cgid` reported 15,648 preflight-identical files,
zero missing files, 438,678,257 identical bytes, and zero preflight failures.
Every cell ended `reused-identical`; the complete event reports 15,648 reused,
zero attempted/published/failed files, zero revalidation failures, and
438,678,257 reused bytes. The sorted filename/file-hash manifest remained
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`.
A sorted metadata digest over each filename, device, inode, size, nanosecond
mtime, and nanosecond ctime was
`ac50b2e55046cf2fbdc58ff972b92927c3930530ad556316fb8af3cb2aa911c9`
both before and after. This establishes no observed replacement or metadata
mutation during the all-existing current-host run. It does not test hostile
concurrent writes or native Skyrim resume semantics.

**Confirmed (one-missing mixed resume):** a fresh ignored private Grass
directory received reflink copies of the 15,648 project-generated leaves.
After removing only its copy of `Tamrielx0002y-014.cgid`, preflight found
15,647 exact existing files (438,427,847 bytes) and one missing file, with
438,678,257 exact planned bytes and zero failures. Completion reported
15,647 reused, one attempted/published, zero failed/revalidation-failed,
438,427,847 reused bytes, and 250,410 published bytes. The new target SHA-256
is `782b2e6b682a11c5107695427415de63360f46bec2c14dbeb81018e4491a285e`,
identical to the original project output. The full sorted content manifest is
again `f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`.
For the 15,647 reused files, the sorted
filename/device/inode/size/mtime/ctime digest was
`e3dd09e21b713f2beed03b3572bbbc09fbcaacaee191d873f3a9b3994cdf4df2`
both before and after. Reflinks gave this experiment independent destination
inodes without copying game-derived output into tracked files. This verifies
one controlled missing-file path, not concurrent-race or native resume rules.

**Confirmed (post-diagnostic-change all-existing regression):** after changing
only the duplicate-destination error to include source-plugin names, the
Release CLI SHA-256 at that diagnostic revision
`432ee120d6cd87a2c50584947e32154d0cd23f1ae91d131ab4b805640e0c71b9`
again found 15,648 identical existing destinations, zero missing or failed
preflight files, and 438,678,257 identical bytes. It reused all 15,648,
attempted/published/failed zero, and had no revalidation failures. A sorted
filename/device/inode/size/mtime_ns/ctime_ns SHA-256 using tab-separated rows
was `92e49e3c4e8a9725731d7aff829a2bc45dd03bb5889c73782d04593ceeea9697`
immediately before and after; this is a fresh row encoding, separate from the
earlier metadata digest above. The private NDJSON SHA-256 is
`7774b0c1878df66a70506a448fe03e40600c1cb1f20643c763e9a96fa1c21e48`.
This confirms the provenance diagnostic did not alter the all-existing
offline resume path. It adds no native resume evidence.

The earlier rebuilt Release CLI SHA-256 for the first two resume runs is
`18010e25a0b97c5cbd8467cd867172ebc3f07b0e99417b354f0e55a495c9e919`.
The input hashes are pinned above. Reproduce on a previously completed
identical private output root:

```bash
build/offline-sep12/offline_compile_plan \
  --generate-grass "$PWD/captures/private/sep12-base-land-generated/Grass" \
  --resume-identical --allow-unverified-empty-cgid \
  --allow-unverified-no-grass-worldspace \
  --allow-unverified-missing-ltex \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes1.bsa' \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes0.bsa' \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  > captures/private/sep12-base-land-generated/resume-identical.ndjson
```

For the mixed case, copy the completed private `Grass` directory to a fresh
private sibling with `cp -a --reflink=always`, remove only that sibling's
`Tamrielx0002y-014.cgid`, and run the same command with the sibling as output
root. The original corpus is left intact. The retained experiment output is
`captures/private/sep12-base-land-mixed-resume/resume-identical.ndjson`.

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
