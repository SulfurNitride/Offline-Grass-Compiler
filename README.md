# Offline Grass Compiler

Research and development workspace for a faster, smoother, and cleaner
replacement for No Grass In Objects (NGIO) cache generation.

## Product goal

Given an arbitrary supported Skyrim modlist, generate accurate grass cache files
without starting Skyrim and without requiring NGIO or a prebuilt cache on the
user's machine.

The intended pipeline is:

```text
load order + winning assets + settings
                  |
                  v
       effective exterior world
                  |
                  v
    grass candidate generation
                  |
                  v
       collision/cliff filtering
                  |
                  v
        validated CGID output
```

Accuracy includes terrain-derived placement, deterministic grass selection,
rotation/scale, water and slope rules, NGIO-equivalent collision rejection, cell
boundary behavior, and cache compatibility with Skyrim loaders and DynDOLOD.

## Current phase

Stage 1.1 has crossed the first Skyrim-free boundary. `GrassOracle 0.3.41`
confirmed the exact 16-word instance mapping, binary16 codec, terrain sampling,
caller-side 3x3 effective-density construction, and default-texture remainder.
`OfflineGrassCore 0.2.1` now scans the stock `Skyrim.esm`, decompresses records,
decodes GRAS/LTEX/CELL/WRLD/LAND data, reconstructs the 33x33 terrain height grid, and
reproduces captured terrain heights and density masks without starting Skyrim or
loading NGIO. The density work also proved that winning load-order overrides are
required: `Update.esm`, not `Skyrim.esm`, supplies the three captured GRAS
densities. Full/light FormID resolution, payload-link resolution, deleted-winner
suppression, and later-wins record indexing are now in the standalone core as
the first arbitrary-load-order layer.

The latest isolated oracle run also captured LAND `0000A772`'s complete runtime
texture plane. The standalone sparse-VTXT expansion reproduces all 6,936 bytes
exactly, including channel order, zero fill, and opacity quantization.

The coordinate-seeded 624-word grass RNG is now standalone as well. Its first
14 density results and the first XY, lighting, rotation, and height draws match
the engine oracle exactly.

The first full 2D candidate is standalone too. LAND layer bytes produce its
actual 3x3 density field; the exact `trunc(density*32768)` gate, RNG draws,
jitter, block rebase, and binary16 round trip reproduce candidate `(7,5)` at
world XY `(8416,-57172)`. Skyrim's generated 512-entry slope table is recreated
bit-for-bit from its mathematical initializer, and all eight GRAS water states
now follow the decoded candidate branches without a runtime lookup table.

The nested candidate grid is now standalone too. Skyrim uses a 128-unit
half-extent and computes each form's subdivision count from its position range,
capped by `iMinGrassSize`; the default fixture produces dimensions `8/8/6`, and
an isolated setting sweep to 50 produces `5/5/5` exactly.

Packed XY coordinates are now reproduced as well: Skyrim groups signed cell
coordinates into 12-by-12 blocks, with toward-zero handling for negative cells,
and stores instance XY relative to that block's 4096-unit cell origin.

The candidate patch scaffold is now reproduced without Skyrim. LAND's 17-by-17
quadrant positions map through 128-unit vertices, and the caller visits 256
ordered 256-by-256 patches covering each exterior cell. The isolated oracle
directly confirmed inset one and the first Y-then-X patch bases.

The surface fallback's neighboring-cell rule is standalone too: world XY uses
signed floor division by 4096, so negative boundary cells are selected exactly
instead of truncated toward zero. The deeper surface-object contracts are still
being decoded and are not approximated. A temporary diagnostic showed the
observed engine normal comes from the VNML index selected in the LAND triangle
descriptor, while a conventional interpolated-normal approximation was wrong;
the core now reproduces the exact primary grass descriptor, closest-vertex
selection, quadrant-to-33x33 mapping, and signed-VNML normalization. Five stock
LAND positions match captured engine normals exactly. Selected
VCLR RGB is standalone as well: four stock comparisons reproduce the captured
normalized RGBA values exactly, and a vanilla missing-VCLR LAND capture confirms
the record fallback is opaque white.

The complete packed CGID container is now standalone too. A strict reader and
lossless writer decode type tables, patch bounds, metadata, and variable-stride
instance payloads. The isolated stock Tamriel fixture contains 7 types, 29
patches, and 7,781 instances; semantic decode/encode reproduces all 250,410
bytes exactly. `offline_cgid_inspect` exposes the same validation as NDJSON.

The accepted-instance tail is also complete for the primary surface path.
Weighted VCLR lighting, color-range variation and clamps, linear-sine rotation,
default and fit-to-slope orientation matrices, height-range variation, and the
invariant three-draw RNG order reproduce the first captured record's remaining
11 non-position words exactly.

The CLI delivery prerequisites now map origin FormKeys back to full/light
runtime FormIDs, build CGID type metadata from winning GRAS records, generate
safe signed-coordinate filenames, and publish only after same-directory staging
and strict byte/semantic validation. Existing files are not overwritten unless
replacement is explicitly requested. Whole-cell primary-LAND placement is now
available as an opt-in logical compile mode. It retains every ordered parameter
batch losslessly so later NIF-backed assembly can reproduce NGIO's duplicate
type behavior instead of silently using Skyrim's staging drop.

The controlled Tamriel cell is exact at the complete packed-instance layer:
all 7,781 records, seven type IDs/order, quadrant totals, and per-type packed
digests match the captured CGID. Skyrim plus Update compiles 88.9 million
candidates into 13.6 million instances in about five seconds on this machine,
without starting Skyrim. All 15,648 cells are ready. The 101 malformed official
LTEX references across 37 cells remain visible diagnostics but are represented
as the null fixed-slot writes Skyrim itself skips.

The mesh-backed primary-LAND generator is now operational. With explicit stock
BSA inputs it resolved all 27 encountered GRAS records across 25 distinct model
paths, preflighted and atomically
published 15,648 CGIDs totaling 438,678,257 bytes in 19.70 seconds. Every file
strictly decodes and round-trips. The controlled Tamriel output matches the
250,410-byte native fixture in every byte except the nine Rock patch
triangle-total words, where the native writer serialized allocator residue and
the offline writer deliberately uses canonical zero. Collision/cliff scene
filtering, non-primary surface behavior, and that compatibility policy still
bound the claim: this is a working base-LAND generator, not yet a full arbitrary
NGIO replacement.

The 0.2.1 core also exposes the exact post-slope, pre-tail collision-query seam
without pretending that an absent scene is empty. Required scene mode fails
closed; collision rejection skips accepted-tail RNG; cliff relocation replaces
only Z/normal and persists fit-to-slope state. Queries are bound to an explicit
resolved WRLD/CELL identity rather than ambiguous coordinates. GRAS object
bounds, winning REFR/ACHR transform/group provenance, raw WRLD large-reference
blocks, and schema-gated referenced base-object models are now retained as
inputs for the still-unfinished immutable collision-scene builder.

This engine-backed oracle is development instrumentation, not the product. The
shipping compiler remains a standalone parser/generator that must not start
Skyrim or require NGIO, SKSE, Proton, Gamescope, or Address Library.

On Linux, build the probe with:

```bash
./scripts/build-container.sh
```

The build is capped at four parallel jobs and writes the ignored package to
`dist/GrassOracle-0.3.67.zip`.

The development-only `large-ref-merge` mode (0.3.67) is a separately gated
Skyrim 1.6.1170.0 diagnostic. At `kDataLoaded` it validates exact runtime,
hash, WRLD, loaded-plugin, and fixture-CELL identities, then emits one
`large-ref-merge-admission` event with `status=blocked` and
`reason=map-stability-unproven`. The event contains no map arrays or content;
the mode never iterates live large-reference maps or attaches cells. Its
offline fixture generator, production parser/resolver validator, strict
admission/refusal event validators, and Gamescope/INI/archive exact-prefix runner remain research
tooling; runtime merge/winner/attachment, collision, generation, modlist, and
GUI semantics are not claimed.

For stock admission the current exact loaded-plugin hypothesis is
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm` at indices 0–4, with zero light plugins. The stock
`target_input_sha256` still attests Skyrim.esm only; it is not a combined hash
of all five masters. The prior observed count of five is confirmed, while the
name/order mapping was confirmed by one controlled blocked-admission run. That
run's exact-prefix cleanup returned nonzero and preserved its runtime root;
this does not promote map stability or merge behavior.

When a validated `kDataLoaded` prerequisite fails, the mode emits a separate
`large-ref-merge-refusal` record with schema 1, `status=blocked`, a closed
reason, and only the identities already validated at that gate. The isolated
runner validates this refusal separately, writes `refusal.jsonl` and a
deterministic valid non-success `RefusalSummary.json` after held-descriptor and
directory-entry re-attestation, preserves diagnostics, and exits promptly;
it never treats refusal as admission or emits map content.

The isolated admission runner requires a unique transient user-systemd
boundary before any Proton/prefix mutation. On the pinned host this is the
tested `--service-type=exec --wait --collect` equivalent because
`--scope --wait` is rejected; the runner holds and rechecks its exact unified
cgroup with pidfd-only cleanup and no global process fallback. Scoped cleanup
is disabled by default when the lifecycle is sourced and is enabled only after
held cgroup identity plus runner PID/starttime revalidation; inherited cgroup
variables cannot opt legacy runners in. This is a launcher safety boundary,
not runtime/map evidence.

Build and test the standalone core with:

```bash
./scripts/build-offline.sh
```

That build is also capped at exactly four jobs. The current scanner indexes the
249,753,412-byte stock master and validates all GRAS, LTEX, CELL, and LAND
records in about 0.4 seconds on this machine. The wider two-file reference/base
diagnostic resolves `Skyrim.esm` plus `Update.esm` winners and inventories
713,023 placed records in about 0.93 seconds at 725,080 KiB peak RSS; it is a
research diagnostic, not the compact scene-index representation planned for
generation.

The pinned-LZ4 `offline_nif_collision_asset_select` diagnostic accepts only
explicit plugin paths and ordered `--asset-source` values. It joins the
winning generic-model inventory to the bounded serialized collision catalog
without profile discovery or generation integration. Its stdout is aggregate
NDJSON; detailed model paths, source provenance, hashes, and serialized field
summaries require an explicitly named ignored private manifest. The controlled
two-master stock pass selected 12,185 model requests across 8,141 distinct
assets, decoded 8,135 assets, and retained 5,722 serialized-ready owner
results. This is a serialized catalog prerequisite only: native loader
conversion, triangles, Havok semantics, scene membership, attachment, MOPP
execution, filters, queries, and query order remain unverified.
The separate development-only `GrassOracle 0.3.63` collision mode calls the
pinned production `BSModelDB::Demand` entry point for two private selected
inputs in six valid fresh processes. One additional group-0 repetition was
retained privately but excluded because its diagnostic `collision_flags`
differed; the valid runs agree on an unattached owner/body partial graph. The
native root now has a reproducible exact
`hkScaledMoppBvTreeShape` vtable identity (AE Address Library ID `240701`) and
bounded RTTI base metadata. Its inherited container accessor returns a stable
readable object in the earlier 0.3.40 boundary captures, whose vtable RVA
`0xEE6360` matched neither pinned container candidate. The 0.3.41 loaded-code
packet fails closed because the GetContainer target has no audited unwind range
and the six fresh runs did not retain an in-module container identity. No
loaded bytes, child/layout read, or ownership claim is promoted. This is
direct-loader identity evidence only. Schema 5 separately admits an exact
direct `hkpCapsuleShape` root and retains only its pinned radius/endpoints plus
the two world-scale globals. Three fresh stock identity-owner captures agree
bit-exactly: serialized XYZ/radius copy to native XYZ/radius and native W equals
radius. This loader-field evidence is not wired into the offline compiler
and does not establish native conversion, MOPP execution, triangles,
attachment, or queries.

The isolated `--capture-motion-set-rotation-experiment` mode is a
development-only schema-19 observation for pine04. It calls only the already
verified `hkpMotion::SetRotation` target, records 13 fixed finite binary32
quaternion inputs (including reviewed sign, negative-W, W=0, norm, and layout
controls), complete 12-lane `hkMatrix3` column output, and per-sample
translation invariants, then restores the original motion state. Three fresh
final-source processes agree on the bounded through-path record. This proves
no direct helper ABI or general quaternion arithmetic; those remain Unknown,
and the experiment is not wired into the standalone provider or generator.

The optional development-only `--capture-motion-set-rotation-abi-observer`
mode is schema 20 and remains **Hypothesis/Unknown**. The bounded RIP-relative
relocation analyzer is confirmed synthetic groundwork, but the generated
context cave is not runtime-admitted: installation fails closed with the
distinct `unwind-metadata-unproven` reason before cave allocation, quiescence,
patching, callback publication, or sampling. No exact-three ABI capture is
claimed, and no ABI or arithmetic behavior is promoted. The replacement
owner-thread hardware-breakpoint/VEH observer is now a fixture-first,
build-proven component recorded in ADR-0052, but it has not been integrated
into CollisionProbe or executed under native Windows. A fresh Proton
diagnostic reached the fixture calls but delivered zeroed DR0-DR3, DR6, and
DR7 fields to the VEH, so the strict observer published no samples; this
compatibility boundary does not establish helper ABI or arithmetic behavior.
Pinned Wine source review is consistent with a remote-arm/owner-cache
explanation but does not uniquely prove it; the exact installed Proton Wine
revision remains unknown. The next one-site native-versus-Proton experiment
must retain strict DR6 authentication.

Schema 6 additionally retains declared runtime Ni owner local/world and native
rigid-motion transform components. Three non-identity-rotation pine captures
agree exactly: runtime Ni owner bits equal serialized bits, while the
corresponding Havok rotation columns differ by at most `2^-22`. A richer
translated aspen serializes a capsule but its demanded runtime graph omits the
collision owner in three agreeing runs. Exact owner-to-Havok conversion,
translated/scaled placement, scene membership, and query behavior were
therefore left unsupported at that checkpoint rather than approximated.

Schema 7 calls the exact identity-gated capsule's const native AABB method at
zero tolerance under both identity and captured rigid-motion transforms. Two
different pine assets each agree across three fresh runs. Every identity and
motion bound component matches an independently implemented, explicitly
project-labelled binary32 endpoint/column/radius comparator. This closes the
bounded AABB mapping for those fixtures, not game-unit scaling, reference
placement, attachment, filtering, ray/phantom contacts, or hit ordering.

Schema 8 repeats that const local AABB call with a project-owned, exactly
specified nonzero-translation transform. Across two pine capsule fixtures and
three fresh runs per fixture, the only common match among all 15 commutative
addition trees over separately rounded binary32 translation/products is
`(translation + z-product) + (x-product + y-product)`. This closes that scoped
association family; it does not prove fused arithmetic, ray input/output ABI,
or any attached-world collision behavior.

Schema 9 adds three fixed local `hkpCapsuleShape::CastRayImpl` calls after a
complete upstream input-layout citation and a private loaded-function-range
audit established Skyrim's hidden one-byte return-buffer ABI. Two stock
capsules each repeat exactly across three fresh processes for a body hit, miss,
and cap hit, including fractions, normals, hit types, key sentinels, and
unchanged unattached shape/body state. A conventional project analytic
candidate matches hit classes but differs from native fractions by up to 274
ULP. It therefore remains diagnostic only; exact offline ray arithmetic,
filters, attachment, world queries, and ordering are still unsupported.

Schema 10 expands that project-owned local corpus to nine rays. It adds the
reverse cap, inside-start, oblique body, near-axis, clipped-fraction, and
shortened-end cases while retaining exact input/output bits and unchanged
shape/body checks. This is a distinguishing research corpus only; no result is
wired to the collision catalog, compile plan, or CGID generation path.

Schema 11 binds the exact nine-ray result classes to pine04, pine05, and one
translated DLC1 capsule fixture; unknown paths or path/result mismatches fail
closed. Three fresh translated-fixture processes agree exactly. Private
catalog manifest schema 3 shows that the fixture's serialized rigid-body
translation already equals native rigid-motion translation bit-for-bit. Its
zero-XYZ, positive-W serialized quaternion produces exact identity motion
rotation. Owner translation times world scale reaches the same bits, but is
only correlated evidence rather than a proven loader derivation. An isolated
standalone candidate copies only the confirmed rigid translation and rejects
all nonzero quaternion XYZ values. General quaternion conversion remains
unsupported, and nothing is connected to scene-provider, compile-plan, or
CGID behavior.

Schemas 12 and 13 additionally retain both declared native swept-transform
quaternions. Exact-three groups cover the two pines, the translated branch, and
one explicitly bound multi-node stock capsule. The native quaternion pairs are
identical within every fixture and expose one-to-three-ULP serialized/native
conversion. The multi-node fixture by itself left source causality unresolved:
its composed owner transform and serialized rigid transform independently
predict the same native motion transform. General conversion arithmetic remains
unsupported; no result is wired to provider, compile-plan, or CGID generation
behavior.

Schema 14 binds a fifth capsule whose translated owner and rigid predictions
differ by one ULP. Three fresh runs establish that native motion translation
copies the serialized rigid value exactly; component-wise binary32 owner-world
translation times captured scale is one ULP lower on the distinguishing axis.
The isolated identity-owner placement candidate and local SSE ray
candidate now cover this fixture, bringing exact local-ray coverage to 36
outcomes. General rotation/composition and all production collision generation
remain fail-closed.

Two complementary private controlled-asset exact-three groups now select the
rotation source. Replacing only a pine capsule's serialized rigid quaternion
with identity leaves all native output unchanged; replacing only its owner Ni
rotation with identity makes both native quaternions and the motion matrix
identity despite the unchanged rotated rigid quaternion. The isolated
placement candidate therefore uses owner-world rotation plus serialized rigid
translation, but accepts only exact identity owner rotation until general Ni
conversion/composition arithmetic is established. It remains disconnected
from production collision and CGID generation.

An additional opt-in runner observer attempts a bounded external read of the
`0x0B21760` GetContainer window without giving the plugin a raw-output path.
The observer now binds the launcher's expected UID/start-time immediately after
spawn, retains a root pidfd where available, revalidates that root across every
bounded process/thread traversal, and also checks prefix environment,
candidate PID start-time/UID, executable device/inode/digest, and transactional
private output. Its decoder allows only classified ordinary data/branch/near-
return instructions; unknown or privileged/trap/system instructions fail
closed. Direct observer/launcher waits are read-only and bounded; any
termination is deferred to the exact-prefix scanner's held-pidfd path.
The three earlier `final7-0-*` attempts predate these hardening changes and
remain invalid/non-evidence; one post-hardening retry failed closed before
memory access with no artifact or metadata. No loaded bytes or leaf semantics
were retained. The safe next step is a runner-owned PID handoff/supervision
change, not a global process-name match.

The separate `--diagnose-process-ownership` runner mode is metadata-only and
mutually exclusive with the memory observer. It verifies the exact hashed
overlay image, map device/inode and offset-zero identity, PE target containment,
canonical Proton prefix variables, launcher UID/start-time/pidfd, and bounded
process/thread/session/process-group/cgroup/parent relations without reading
process memory or code bytes. Its one post-fix run sampled 173 times and found
no file-backed exact image inode match or exact prefix match (`no-exact-match`,
zero candidates, 4,157 bounded churn skips); no ownership relation is
promoted. Two earlier parser-failure launches are retained as invalid
implementation diagnostics. The smallest next
step remains a runner-created ownership primitive or pre-launch supervisor/
cgroup scope, not a name-based process match.

The isolated collision runner's cleanup tags its launcher, external observer,
and wineserver helpers with the exact canonical `WINEPREFIX` and
`STEAM_COMPAT_DATA_PATH`. No production lifecycle code sends TERM/KILL to a
numeric PID; only the exact-prefix scanner may signal after held-pidfd
identity revalidation. Cleanup failure preserves the private runtime evidence.

The current census implementation streams numeric `/proc` entries and applies
aggregate PID/thread/child/map/metadata/deadline budgets. It resets stability
after a complete zero-match sample, binds parent chains to the full launcher
identity, and rechecks candidate identity after relation collection. A capped
or deadline-incomplete scan fails closed rather than being reported as a
complete no-match; the historical 173-sample result predates this hardening
and was not rerun. Remaining byte budgets are checked before reads and map/
child counts before parser materialization. Observer-ready metadata remains
provisional until final runner validation, hashing, and runtime cleanup; an
abnormal trap removes it.
The CLI-first `offline_compile_plan` turns those winners into 34 worldspace and
15,648 exterior-cell jobs for the same stock pair while emitting NDJSON progress
and ETA inputs. Its CELL events now report raw and effective water levels,
CommonLib-exact parent/default resolution status, and source FormKey provenance.
Run its lossless primary-terrain placement stage with:

```bash
./build/offline/offline_compile_plan --compile-base-land \
  "Skyrim Special Edition/Data/Skyrim.esm" \
  "Skyrim Special Edition/Data/Update.esm"
```

The command accepts repeatable explicit `--settings-ini` inputs and typed
`--min-grass-size`, `--max-grass-types-per-texture`, and
`--texture-pct-threshold` overrides. The historical
`--max-grass-types-per-texure` spelling remains accepted for Skyrim's
`iMaxGrassTypesPerTexure` key, with the exact spelling retained in provenance.
`--help`/`-h` and `--version` return successful human-readable control output
without plugin, settings, asset, or output-directory I/O; schema-1 NDJSON is
the execution and execution-error contract. It never auto-discovers or edits a Steam,
Proton, Fluorine, or mod-manager profile. Logical payload size is exact after
placement. Generate validated files with explicit highest-to-lowest asset
priority and an absolute output path ending in exact `Grass`:

```bash
VCPKG_ROOT=/path/to/vcpkg ./scripts/build-offline.sh

./build/offline/offline_compile_plan \
  --generate-grass "$PWD/output/Grass" \
  --allow-unverified-empty-cgid \
  --asset-source "loose=/highest/priority/Data" \
  --asset-source "bsa=$PWD/Skyrim Special Edition/Data/Skyrim - Meshes1.bsa" \
  --asset-source "bsa=$PWD/Skyrim Special Edition/Data/Skyrim - Meshes0.bsa" \
  "Skyrim Special Edition/Data/Skyrim.esm" \
  "Skyrim Special Edition/Data/Update.esm"
```

Compressed stock BSA entries require the pinned LZ4 dependency supplied by the
offline vcpkg manifest. Sources are never discovered automatically. Generation
preflights every semantic result, filename namespace collision, and exact byte
total before publication. Existing CGIDs are refused by default; use
`--replace-existing` only when replacement is intentional. Generation also
refuses zero-type cells because native omission-versus-empty-file behavior
remains unverified. `--allow-unverified-empty-cgid` explicitly opts into valid
four-byte CGIDs and reports that policy in the event stream. For an interrupted
offline run, `--resume-identical` is mutually exclusive with
`--replace-existing` and reuses only exact canonical existing CGIDs after full
preflight and final revalidation; missing leaves use create-new semantics.
Mismatches are never overwritten, and native Skyrim resume behavior remains
unknown.

For a collision-scene integration checkpoint without publishing files, use the
explicit preflight mode with at least one asset source:

```bash
./build/offline/offline_compile_plan \
  --collision-scene-preflight \
  --asset-source "loose=/explicit/priority/Data" \
  "Skyrim Special Edition/Data/Skyrim.esm" \
  "Skyrim Special Edition/Data/Update.esm"
```

This mode implies base-LAND planning, emits deterministic per-cell and summary
diagnostics, and writes no cache or private manifest. A ready result is only
`project-normalized-direct-slice-provider` with `native_scene_complete=false`;
the one-cell provider owns the exact transformed direct slice only for the
bounded query lifetime. Unresolved
membership, shape, filter, neighborhood, primitive, MOPP, and query-equivalence
blockers remain visible. It rejects `--generate-grass`, replacement/resume, and
empty-CGID publication flags, so it cannot publish collision-modified CGIDs.
Its production bridge consumes only successful opaque scanned-plugin snapshots
that keep bytes, indexes, and decoded headers together; snapshot construction
or header decoding failure refuses before collision prerequisites.

For the separate candidate-effect checkpoint, add the explicit normalized
ray-placement acknowledgement and all three typed settings:

```bash
./build/offline/offline_compile_plan \
  --collision-scene-preflight \
  --collision-ray-placement-preflight \
  --collision-ray-depth 5 \
  --collision-ray-height 150 \
  --collision-layer-mask 18446744073709551615 \
  --asset-source "loose=/explicit/priority/Data" \
  "Skyrim Special Edition/Data/Skyrim.esm"
```

This reports terrain-only versus project-normalized legacy-ray candidate
effects for ready cells only. It is diagnostic evidence, keeps
`native_scene_complete=false`, and cannot publish collision-modified CGIDs;
the explicit values are not native NGIO defaults or an equivalence claim.

For the in-memory logical-CGID assembly checkpoint, add
--collision-cgid-assembly-preflight to that command. It reruns each ready
cell's collision-aware placement, binds the counters to the plan, assembles
and strictly round-trips the logical CGID bytes, and reports deterministic
project-only sizes and SHA-256 values. It retains all bytes in memory and
creates no output directory, private manifest, staging tree, or .cgid file.
The result is project-normalized-collision-logical-cgid only;
publication_authorized=false, output_written=false, and
native_empty_policy_established=false remain explicit. It does not establish
native cache compatibility or authorize collision-modified publication.
Only cells with a ready collision-ray result request grass geometry; semantic
blocked/not-run cells do not turn missing grass assets into assembly failures.

Start with [the documentation index](docs/INDEX.md) and the
[NGIO call-path audit](docs/research/ngio-call-path.md).

The core is intentionally being shaped so a later grass-LOD exporter—and,
farther out, broader offline LOD generation—can reuse the same resolved world
and assets. That deferred direction and its scope gates are documented in the
[future LOD platform feasibility note](docs/research/future-lod-platform.md).

## Repository layout

```text
docs/decisions/       Architectural decision records
docs/experiments/     Reproducible experiment specifications
docs/research/        Focused technical investigations
research/upstream/    Ignored, pinned upstream source checkouts
schemas/              Future machine-readable schemas
tools/                Research and capture-validation utilities
src/                  Development-only runtime oracle source
offline/              Standalone C++20 parser, codec, tests, and benchmarks
```

This repository does not contain or redistribute Skyrim binaries or assets.
