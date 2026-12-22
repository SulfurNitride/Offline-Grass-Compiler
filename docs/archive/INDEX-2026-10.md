# Documentation index

**Refactor in progress:** start with [the refactor plan](REFACTOR_PLAN.md).

Start with the [current project checkpoint](STATUS.md) for build instructions,
the development-machine migration, and remaining compiler boundaries.
The [native supplier probe](experiments/land-supplier-probe-v1.md) and
[ADR-0119](decisions/0119-observe-land-suppliers-with-typed-call-wrappers.md)
define selected-file and copied-payload observation for both stock conflicts,
with separate build, synthetic validation and runtime outcomes.
[ADR-0120](decisions/0120-bounded-loaded-land-array-reference.md) defines the
separate source-derived loaded-array comparison and its explicit input domain.
The [REA coordinate-query report](research/rea-land-coordinate-query.md)
establishes truncation bands, distance ties and recursive seam selection.
Its [instruction experiment](experiments/land-coordinate-query-emulation.md)
and [ADR-0118](decisions/0118-bounded-instruction-emulation-evidence.md)
keep synthetic machine-code execution distinct from game-runtime evidence.
The [REA admission/index report](research/rea-record-admission-and-world-index.md)
binds ONAM ownership and OFST lookup to stock inputs, and documents the ignored
override fix. [ADR-0117](decisions/0117-ignore-record-admission-and-toft-refusal.md)
and its [experiment](experiments/ignored-record-admission.md) define ordinary
record admission and explicit unsupported TOFT handling.
The latest [REA LAND source report](research/rea-land-source-selection.md)
traces ordinary/inherited loading and documents the new planning diagnostic.
Its [experiment](experiments/land-source-file-selection.md) specifies native
state/payload checks, and
[ADR-0116](decisions/0116-observational-land-supplier-diagnostics.md) keeps
serialized supplier provenance separate from native selection.
The October 9 [REA Skyrim review](research/rea-skyrim-static-recovery.md)
records the recovered code representation, texture cache/selector, native
save predicates and CELL/LAND trace. Its
[experiment](experiments/rea-derived-texture-and-publication.md) separates
static findings from remaining runtime questions, and
[ADR-0115](decisions/0115-derived-static-image-evidence.md) defines the
original/derived/capture evidence boundary.
The [current host prerequisite audit](experiments/cachyos-runtime-prerequisite-audit.md)
records the refreshed public helper/package identities and bounded inert
runtime migration results.
The [compile-time host-profile decision](decisions/0109-compile-time-f284b-host-helper-profiles.md)
records the opt-in current-host inert observer profile and its fixed pins.
The [NGIO grid-progress decision](decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md)
requires native save-call and file evidence for per-cell publication claims.
The [NoGrass publication decision](decisions/0111-gate-unverified-no-grass-worldspace-output.md)
gates nonempty project output in flagged worldspaces pending that evidence.
The [missing-LTEX publication decision](decisions/0112-gate-unresolved-land-texture-output.md)
gates unresolved effective texture layers pending native fallback evidence.
The [child-LAND selection decision](decisions/0113-keep-child-land-selection-observational.md)
keeps parent-worldspace LAND substitution observational pending a loaded-CELL
probe; its [experiment](experiments/cgid-child-world-land-selection.md)
compares the bounded stock child/parent project assemblies.
The [worldspace-scope decision](decisions/0114-explicit-all-land-worldspace-scope.md)
labels the compiler's all-LAND job census separately from NGIO's configurable
pregeneration filters and direct task square; the
[conditional scope experiment](experiments/ngio-worldspace-generation-scope.md)
pins the source and stock job counts.

Latest compiler arithmetic work: [exact capsule reference experiment](experiments/normalized-capsule-exact-distance.md)
and [ADR 0107](decisions/0107-exact-normalized-capsule-predicates.md).
The follow-up [ray/area experiment](experiments/normalized-ray-exact-classification.md)
and [ADR 0108](decisions/0108-exact-ray-boundaries-and-triangle-area.md) retire
the shared validator limitation and repair ray boundary/fraction rounding.
The [bounded scene timing experiment](experiments/normalized-collision-scene-timing.md)
records full provider costs on synthetic geometry.
The [mixed-coordinate provider reference](experiments/normalized-mixed-scene-provider-reference.md)
checks 3,846 exact capsule classes through the complete normalized provider
under all four host rounding modes.
The [multi-body provider reference](experiments/normalized-multi-body-scene-reference.md)
checks exact body sets for 770 four-triangle scenes under the same four modes.

## 2026-09-01 - F-284C production-shaped sealed staging boundary

**Confirmed (explicit opt-in live synthetic):** the native test-linked proof
authenticates 12 fixed private/artifact labels, adds them to the accepted 23
descriptor joined map, crosses the actual systemd 259 user manager and held
bwrap boundary, and enters the actual service-cgroup/descriptor-broker lock
path. It creates fresh descriptor-rooted runtime/capture leaves under the
exact private parents, stages and re-verifies the fixed production-shaped
surface, then runs shared exact-prefix scanner/cleanup against an inert child.
Two distinct exact units passed with deterministic `runtime_launched:false`,
`staging_integration:true`, `retry_performed:false`, zero survivors,
EOF/reap, exact unit collection, and exact leaf removal. Missing input and
the full 35-slot malformed-map matrix refused before manager I/O; mutation and
retained hostile startup files left no marker.

**Unknown:** this does not execute Gamescope, Proton, Wine, Skyrim, or any
runtime and does not validate modlists. Production runtime cgroup/prefix cleanup,
loaded-code attestation, production wiring, and private-input compatibility
remain Unknown. Broad `/usr`, `/bin`, `/lib*`, `/etc`, Python, systemd, and
bwrap surfaces are trusted-host read-only execution surfaces, not sealed or a
confidentiality boundary. Native launch remains gate 0/status 3 and the shell
wrapper remains typed-refusal/fixture-only.

Current canonical Release is 77,624 bytes, mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`, no Build
ID; manifest SHA-256 is
`12be71ea304f469591ad43eb6089700523ceace687e89261d0006b608fa9ba3f`.

## Historical/superseded - 2026-08-31 - F-284B joined manager-to-bwrap sealed lifecycle proof

The explicit opt-in native/test-linked proof now joins native immutable
snapshots, the local systemd 259 per-user manager, authenticated held bwrap,
and the existing sealed `f284b_fixture_lifecycle`. The service receives 23
fixed descriptors (`manifest`, 20 components, `verifier`, `bwrap`) with
name-set digest
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`, then
executes the sealed lifecycle in private tmpfs roots with deterministic
`runtime_launched:false` role output. Two normal units plus joined
completion and output-holder timeout cases passed mutation, hostile-startup,
high-FD, EOF/reap, and exact collection checks. Four additional prefix
failure modes (child-before-ready, stall-before-release, no-done,
scanner-failure) crossed the same 23-descriptor chain and typed-refused with
no final terminal or FIFO residue. The lifecycle creates a fixed synthetic
`/prefix/data/prefix`, the sealed scanner observes its identity process, and a
second scan proves zero survivors; malformed joined maps refuse before manager
I/O. Default CTest remains `52/52`, focused
F-284B/runner/v8 remains `58/58`, and production direct `--launch` stays gate
`0`/status `3`; wrapper statuses remain `2/2/3`.
Joined hostile markers are asserted against real retained Bash/Python startup
fixtures in all normal, descendant, and prefix-failure joined modes. Private
ready/release/done FIFOs and direct reap order the synthetic prefix scan; no
arbitrary sleep is used. All endpoints are pre-opened read/write before child
creation, scanner helpers receive no handshake descriptors, and exact-child
failure cleanup waits/reaps only after exit/zombie state so the unreaped child
prevents PID reuse. The four fixed prefix-failure modes all typed-refuse with
bounded exact-child cleanup and no FIFO residue.
Historical/superseded checkpoint Release bootstrap was 73,528 bytes, mode
`0755`, SHA-256
`aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`, with no
ELF Build ID and byte-identical path-distinct Release builds.

The broad `/usr`, `/bin`, `/lib*`, `/etc`, Python, systemd, and bwrap surfaces
are trusted host inputs, not sealed or confidential. Production runtime
wiring, real cgroup/prefix cleanup, runtime descendants, loaded bytes, and
other-manager/private-input behavior remain **Unknown**. No runtime or
unrelated user unit was accessed. See the [F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
[findings](FINDINGS.md), [unknowns](UNKNOWNS.md), and [sources](SOURCES.md).

## Historical/superseded - 2026-08-31 - F-284B live-but-inert user-manager transport

The opt-in native/test-linked proof now crosses this host's systemd 259
per-user manager boundary with the manifest and all 20 fixed sealed memfds.
It uses unique transient `Type=exec` services, manager-opened named
`OpenFile=` descriptors, exact 22-entry LISTEN validation, clean service
environment, hostile startup fixtures, public-tree mutation barriers, and
exact unit collection. Two repetitions passed with deterministic terminal
`f284b-user-manager-transport-v1`, fixed name-set digest
`a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`, all
seals, exact identities, and `runtime_launched=false`. Negative map/source/unit
cases refuse without manager I/O. The executable is opt-in and not registered
with default CTest (`52/52`); focused F-284B/runner/v8 remains `58/58`.
Fixed verifier fixtures additionally cover forked-child completion and a
bounded timeout with an output-holding descendant; exact-unit collection and
pipe EOF are required in both paths.
Production helper/runtime wiring, runtime cleanup, and all game/runtime
behavior remain **Unknown**. Gate `0`, native direct statuses `0/0/3`, wrapper
statuses `2/2/3`, and no-runtime/private-input boundary are unchanged. See
the [F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
[findings](FINDINGS.md), [unknowns](UNKNOWNS.md), and [sources](SOURCES.md).

## Historical/superseded - 2026-08-31 - F-284B sealed fixture lifecycle migration

Current process-free evidence now includes actual execution of the existing
`f284b_fixture_lifecycle` entry inside authenticated bwrap from the native
20-component sealed map. The sealed terminal identifies executed, sourced,
validated-only, and intentionally refused roles; all public-root mutation,
replacement, descriptor-map, hostile startup, EOF/reap, and survivor checks
remain synthetic. The direct native ELF is the sole reviewed admission entry,
launch gate `0` remains closed, and the shell wrapper is typed-refusal/
fixture-only. Production helper/lifecycle wiring and cgroup/prefix runtime
cleanup remain **Unknown**. Historical checkpoint artifact was 73,528 bytes, mode `0755`,
SHA-256 `e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`,
without a Build ID.

See the [F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
[findings](FINDINGS.md), [unknowns](UNKNOWNS.md), and [sources](SOURCES.md).

## Historical/superseded - 2026-08-31 F-284B Phase 2 inert namespace proof

The current process-free evidence includes an actual authenticated-FD
bubblewrap namespace execution and sealed verifier barrier in the native
test-linked core. It covers the manifest/all-20 helper map, read-only
descriptor mounts, private tmpfs roots, broad trusted-host read-only runtime
surfaces (not sealed or a confidentiality sandbox), hostile startup state,
high-FD and mutation/replacement attacks, typed failures, bounded wait,
output-pipe EOF, descendant process-group cleanup, and child reap.
The authenticated builder itself permits only `/sealed/<single-safe-name>`
destinations and refuses nested/traversal, host/runtime, duplicate, or
unsealed overlays.
The direct native ELF remains the sole reviewed public entry; its launch gate
is `0`, and the shell wrapper remains typed-refusal/fixture-only. Production
production helper/lifecycle migration, runtime namespace wiring, and live
helper behavior remain **Unknown**; the proof is not production cgroup/prefix
cleanup evidence. See the
[F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
and [sources](SOURCES.md).

## Historical/superseded - 2026-08-31 F-284B native clean bootstrap and sealed snapshots

The Linux-only standalone native bootstrap, bounded sealed-memfd snapshot
primitive, and construction-only private bwrap command builder are documented in the current
F-284B [experiment](experiments/loaded-code-attestation-v8-f284b.md) and
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md).
The direct ELF is the sole reviewed Phase-1 admission entry; the shell wrapper
is fixture-only and its public actions are typed refusals. Native bootstrap
CTest is `1/1`; configured offline CTest is `52/52`; focused F-284B/runner/v8
is `58/58`. The entry remains launch-closed and no runtime was launched.

## Historical/superseded - 2026-08-31 F-284B consolidated held-surface correction

The dormant F-284B boundary now authenticates packet/helpers and staged
launch-surface inputs through held descriptors at point of use. Focused
F-284B/runner/v8 is `56/56`, shared observer coverage is `99/99` with one
opt-in real-scope skip, synthetic-only broad selection is `820/820` with six
ordinary skips, and offline CTest is `51/51`. The omitted modules are
`tests.test_get_land_texture_static_ir`,
`tests.test_get_land_texture_zydis_ir`,
`tests.test_get_land_texture_pe_correspondence`, and
`tests.test_land_texture_selection_v7`, to prevent private-path LAND
validation; the five prohibited live systemd IDs were omitted as well. See the [F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
and [sources](SOURCES.md). The gate remains closed; no runtime ran.
These are the current counts; older same-day F-284B entries below are
historical and superseded.

## Historical/superseded - 2026-08-31 F-284B registered descriptor-I/O broker continuation

The inner lock continuation now reuses the authenticated descriptor-I/O FD
already held in the closed descriptor registry; duplicate unregistered FDs
are refused by broker sanitization. Focused F-284B is `34/34`, combined
observer/LAND/F-284B/v8 is `187/187` with one opt-in real-scope skip, safe
discovery is `880/880` with 15 skips and five prohibited live user-systemd
RNAM tests excluded, and offline CTest is `51/51`. See the
[F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
and [sources](SOURCES.md). The launch gate remains closed; no runtime ran.

## Historical/superseded - 2026-08-31 F-284B held-FD scanner and child-boundary validation

The process-free F-284B boundary now passes the actual held-descriptor prefix
scanner and a production-shaped held-lifecycle child closer after public-leaf
replacement. Focused coverage is `33/33`; the combined suite is `186/186`
with one opt-in real-scope skip; safe discovery is `879/879` with 15 skips
and five prohibited live user-systemd tests excluded; offline CTest is
`51/51`. Current broker/capture/lifecycle/runner/manifest identities are
recorded in the [F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md)
and [sources](SOURCES.md). The launch gate remains closed and no runtime was
launched.

## Historical/superseded - 2026-08-31 F-284B final packet identities

The final process-free packet binds the descriptor broker, lifecycle, and
shell-runner identities after the authenticated lock continuation refresh.
Focused F-284B/F-284/v8 is `43/43`; safe discovery is `870/870` with 15 skips
and five prohibited live tests excluded; offline CTest is `51/51`. The
launch gate remains closed. See the [F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
and [sources](SOURCES.md).

## Historical/superseded - 2026-08-31 F-284B held-source repair

The F-284B lifecycle now requires retained descriptor sources and binds the
service runner to the held packet/manifest identity. Process-free tests cover
replacement refusal, lock/continuation descriptor liveness, descriptor-rooted
staging, and the shared prefix scanner. Current focused F-284B/F-284/v8
coverage is `24/24`; the launch gate remains closed. See the
[F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md),
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md),
and [sources](SOURCES.md).

## 2026-08-31 - F-284 schema-8 loaded-code attestation

The separate [schema-8 contract](../tools/loaded_code_attestation_experiment.py)
and [normalizer](../tools/normalize_loaded_code_attestation_v8.py) remain
launch-closed: the direct native Phase-1 entry
`build/offline/ogc_f284b_bootstrap` refuses `--launch` before root creation
until the reviewed cgroup plus dedicated-prefix lifecycle machinery is
integrated. The linked [isolated runner](../scripts/run-oracle-loaded-code-attestation-isolated.sh)
is fixture-only convenience; its public actions are typed refusals. Native
preflight/print and fixture tests are process-free; live bytes remain Unknown. See
[experiment](experiments/loaded-code-attestation-v8.md) and
[ADR-0105](decisions/0105-loaded-code-attestation-v8.md).
The native record uses a nonrecursive contract digest; the future runner
authenticates the rebuilt DLL externally and records its exact SHA-256 in the
envelope. The pinned process-free builder produced the current DLL/package
identities, but no launch is enabled until the cgroup/prefix boundary is
integrated and reviewed.

## Historical/superseded - 2026-08-31 F-284B launch-readiness packet

The [F-284B packet](../tools/loaded_code_attestation_launch_packet_f284b.py)
and [manifest](../tools/loaded_code_attestation_launch_manifest_f284b.json)
bind the schema-8 helper/dependency identities and the reviewed cgroup plus
dedicated-prefix/pidfd lifecycle design. This retained entry describes the
earlier shell-owned admission design and is historical/superseded. The current
reviewed Phase-1 admission entry is the direct
`build/offline/ogc_f284b_bootstrap` ELF. The convenience wrapper's public
`--preflight`, `--print-command`, and `--launch` actions are typed refusals;
only explicit fake-child and fixture-lifecycle actions remain. See the
[F-284B experiment](experiments/loaded-code-attestation-v8-f284b.md) and
[ADR-0106](decisions/0106-loaded-code-attestation-f284b-lifecycle-packet.md).

**Confirmed (process-free correction):** future admission rejects noncanonical
or symlinked source paths, helper-path drift, manifest-hash drift, wrong
owner classes, and wrong shell modes before observer bootstrap, then repeats
the complete vector inside the inner cgroup boundary. The review token crosses
the shared `env -i` re-exec only as a bounded argv field. The former Python
direct-real path is removed; the launch gate remains closed.

**Confirmed (process-free post-capture finalization):** the held capture
descriptor is the only publication authority. After exactly-once measured
cleanup, setup/native-log failures publish malformed runner and lifecycle
records; if a native terminal is already durable, later envelope/publication
failure publishes only a typed runner failure and suppresses lifecycle. Focused
F-284B/F-284/v8 tests are `36/36`; safe discovery is `868/868` with 16 skips
and five prohibited user-systemd/real-scope tests excluded. Existing offline
CTest is `51/51` and fresh schema-8 CTest is `3/3`; no runtime was launched.

## 2026-08-31 - F-283 bounded PE correspondence audit

F-283 adds the offline [PE correspondence analyzer](../tools/get_land_texture_pe_correspondence.py),
[canonical spec](../tools/get_land_texture_pe_correspondence_spec.json),
[validator](../tools/validate_get_land_texture_pe_correspondence.py), and
[structural evaluator](../tools/evaluate_get_land_texture_pe_correspondence.py).
The authenticated target is raw-backed by one executable section; preferred
mapping preserves the exact interval digest and no counted x64 relocation
overlaps it. The result therefore concludes
`standard-section-mapping-preserves-interval` only within the section-mapping
and base-relocation scope. Live loaded bytes, other loader/transformation
mechanisms, and selector semantics remain Unknown; evaluation is
`selection=not-admitted`, `production_integration=false`.

See the [F-283 experiment](experiments/get-land-texture-pe-correspondence.md),
[ADR-0104](decisions/0104-get-land-texture-pe-correspondence.md), and
[sources](SOURCES.md). Focused F-283 tests pass `9/9`; two real static outputs
are byte-identical. No runtime or run-03 was performed. The next step is one
newly reviewed minimal loaded-code byte attestation, not a blind repetition.

## 2026-08-31 - F-282A sealed-byte hash and representation finding

The production descriptor boundary now hashes the actual sealed 349-byte
payload and refuses an asserted-canonical but noncanonical synthetic vector
with zero semantic facts. The real pinned Zydis result remains
`decode-failed` at offset `4` and zero CFG facts. **Confirmed:** the
authenticated on-disk interval is not a valid contiguous x64 function body at
that offset. **Unknown:** on-disk/loaded-code representation, DRM/packing/
transformation, or Address Library meaning. The next bounded action, only
after independent review, is `on-disk-to-loaded-code-correspondence-audit`;
production integration remains false and no runtime/audit was performed.
The helper is generated/ignored (mode `0755`, size `429176`, SHA-256
`94d3cccdc39810200e3d1ae8c4e7ca4b24ac812bfef30af5757e092fd22c2831`), and
the canonical spec is 3009 bytes, SHA-256
`5e497fb020115a026fd0c868d625c5ac3409016202d409a39a6851fa254cbe1d`.
Focused F-282 is `9/9`; F-282 CTest is `2/2`; existing offline CTest is
`48/48`.

## 2026-08-31 - F-282 initial sealed-input Zydis recovery (superseded by F-282A)

F-282 adds the descriptor-only native helper
[GetLandTextureZydis.h](../offline/include/ogc/GetLandTextureZydis.h), its
implementation and CLI, and the authenticated Python supervisor/spec:
[get_land_texture_zydis_ir.py](../tools/get_land_texture_zydis_ir.py),
[canonical spec](../tools/get_land_texture_zydis_ir_spec.json),
[validator](../tools/validate_get_land_texture_zydis_ir.py), and
[evaluator](../tools/evaluate_get_land_texture_zydis.py). The exact
authenticated interval reaches no complete CFG: pinned Zydis 4.1.1 reports
`decode-failed` at offset 4. Evaluation remains structural-only and production
integration is false; the initial result is historical evidence superseded in
interpretation by F-282A above. See the [F-282 experiment](experiments/get-land-texture-zydis-recovery.md),
[ADR-0103](decisions/0103-get-land-texture-zydis-recovery.md), and
[F-282 sources](SOURCES.md). Focused F-282 tests are `9/9`, the new CTest
boundary is `2/2`, existing offline CTest is `48/48`, and safe full Python
discovery is `822/822` with 11 prohibited user-systemd skips.

## 2026-08-31 - F-281A authenticated GetLandTexture static decoder

The first function-level milestone authenticates the AE `1.6.1170.0`
`TES::GetLandTexture` boundary (Address Library IDs `13348`/`13349`, exact
349-byte `.pdata` interval) using only explicit offline inputs. The canonical
semantic IR and validator are [get_land_texture_static_ir_spec.json](../tools/get_land_texture_static_ir_spec.json),
[analyzer](../tools/get_land_texture_static_ir.py), and
[validator](../tools/validate_get_land_texture_static_ir.py). The local
decoder returns a bounded listing with an undecodable target instruction, so
evaluation is structural-only and production integration is false; no selector
claim follows. See the [static
reconstruction experiment](experiments/get-land-texture-static-reconstruction.md),
[ADR-0102](decisions/0102-get-land-texture-static-reconstruction.md), and
[sources](SOURCES.md).
Focused static tests pass `21/21`; safe process-free Python discovery is
`814/814` with 11 skips: prohibited user-systemd harnesses were disabled and
existing environment-gated tests remained skipped. No runtime was launched
and no native artifact changed.

The latest v7 checkpoint is F-280: the single reviewed run-02 reached the
authenticated plugin gate and emitted a bounded schema-7 `other-content`
refusal with zero observations. Production raw normalization now accepts the
exact captured v7 logger framing, requires a complete final LF, and validates
that retained log read-only. JSON-only parser checks cannot publish native
evidence.
The final inexpensive content-fingerprint route is closed for this fixture;
general LAND selection remains Unknown. No run-03 repetition is recommended
without a new hypothesis. Focused v7 is `24/24`; the combined v6/v7 parser
regression is `35/35`. The safe Python suite passed `771/771` with seven
skips; only the prohibited user-systemd harness tests were excluded. See the
F-280 entries below.

The latest v7 checkpoint is F-279: after fresh roots are bound to the selected role,
all child-facing operations use retained supervisor descriptors and finalizer
publication has closed status codes; public leaves are identity checkpoints.
Descriptor activation containment is strict lexical same-anchor validation,
and fallback outcome publication failure maps to rc 4. Publication-integrity
failures suppress lifecycle evidence. Runtime compatibility remains Unknown
and no new run was launched. See the F-279 entries below.

The previous v7 checkpoint is F-278: fresh roots are bound to the selected role
and one identical capture/runtime basename, with creation identity retained
through authenticated parent descriptors. Runner outcome, lifecycle, and
finalizer publication is descriptor-relative and terminal-first; path/FD
replacement, collision, and writer failures fail closed without lifecycle
publication. The creation/hold sequence is explicitly detect-and-refuse, not
an adversarial-scheduler atomicity claim. Focused v7 tests were 21/21 at that
checkpoint. No
runtime was launched or retained private root modified; TX00/DDS and native
behavior remain Unknown. See the F-278 entries in [CHANGELOG](CHANGELOG.md),
[RESEARCH_LOG](RESEARCH_LOG.md), [FINDINGS](FINDINGS.md), [UNKNOWNS](UNKNOWNS.md),
the [v7 experiment](experiments/land-texture-selection-v7-content-fingerprint.md),
and [ADR-0101](decisions/0101-land-texture-selection-v7-content-fingerprint.md).

The latest v7 checkpoint is F-277: one authorized run is retained as a
bounded failure with no native log, terminal, or lifecycle. The XDG omission
and silent post-cleanup publication gap are repaired offline. Fake tests now
publish terminal-first typed runner failure evidence and lifecycle child/
cleanup/survivor facts; no runtime retry or new launch occurred. Runtime
TX00/DDS acceptance and native content remain Unknown, and a fresh independent
review is required before one future controlled run. See the F-277 entries in
[CHANGELOG](CHANGELOG.md), [RESEARCH_LOG](RESEARCH_LOG.md), [FINDINGS](FINDINGS.md),
[UNKNOWNS](UNKNOWNS.md), and the [v7 experiment](experiments/land-texture-selection-v7-content-fingerprint.md).

The follow-up status repair also proves, process-free, that stale wait state
cannot populate a real-child outcome: only the authenticated reap helper's
exact status is recorded, with unavailable identity represented as `null`.

The current v7 repair checkpoint is F-276: process-free checks now serialize
v7 with frozen v2/v6 through the canonical runtime-private lock and authenticate
setup telemetry through the held capture descriptor. It retains F-275's
environment, overlay/activation, and owned-prefix lifecycle checks. No runtime
was launched; another independent review remains required.

The prior v7 repair checkpoint is F-275: process-free checks now authenticate
the future real-child environment, private overlay/Plugins.txt activation
surface, v6 Gamescope boundary, and owned-prefix lifecycle. Complete/refused/
malformed, descendant, and timeout fake-child tests remain process-free; a real
child still requires independent review and was not launched. The native
controlled-pointer bypass is closed. The setup-only real branch reuses v6's
authenticated private-prefix registry add/readback without enabling v6's
shared overlay rewrite.

The current LAND checkpoint is F-273: v0.3.76 now contains the offline-only
schema-7 v7 synthetic TX00 content-fingerprint boundary. Its 121344-byte
fixture and three generated 136-byte BC1/DXT1 assets are authenticated by the
v5 differential, production parser, C++ helper, Python contract, and staged
asset checks. No Skyrim/Proton/Wine/Steam/Gamescope process was launched;
`--launch` remains an independent-review gate. See the [v7 experiment](experiments/land-texture-selection-v7-content-fingerprint.md),
[FINDINGS](FINDINGS.md), [SOURCES](SOURCES.md), and
[ADR-0101](decisions/0101-land-texture-selection-v7-content-fingerprint.md).

The prior F-272 checkpoint was v0.3.75 and provided a schema-6 v6
nested texture-set provenance diagnostic while preserving the v5 fixture.
Exactly one reviewed v6 `run-01` is retained at
`captures/private/land-v6-run-01-20260829T053602Z`; it reached case/point `2/2`
and refused with zero observations. Its bounded raw-log SHA-256 is
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872` and
Proton-log SHA-256 is
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
The retained NativeRunOutcome is stale `admission`/`staged-surface-failed`;
no typed terminal/envelope was published, and the private capture was left
untouched. No retry occurred. The v6 refusal-finalization repair is offline
only; the current v7 boundary is documented above and one future v7 run
requires independent review.
Pinned CommonLib sources support the public form/source surface used by the
shared v6 classifier, but nested provenance, runtime preservation, and texture
selection remain **Unknown/Hypothesis**. The historical project/plugin version
was `0.3.75`, with the distinct v6 diagnostic bound to the frozen v5 fixture. See
[FINDINGS](FINDINGS.md), [SOURCES](SOURCES.md), the [v6 experiment](experiments/land-texture-selection-v6-nested-provenance.md),
and [ADR-0100](decisions/0100-land-texture-selection-v6-nested-provenance.md).

The former F-270 checkpoint is historical: the retained v0.3.72 v3-provenance run
reached `PointReady` and then failed closed on a bounded
`unexpected-texture-provenance` result with zero published observations. The
it used project/plugin version `0.3.73`, with a distinct v4 scalar-
fingerprint fixture, contract, probe, normalizer, and runner. Pinned xEdit,
Mutagen, and CommonLib evidence supports only the one-byte SNAM scalar
fingerprint fields; anonymous clone provenance and engine selection remain
**Hypothesis/Unknown**. The frozen v3 fixture/artifact remain historical and
unchanged. Independent review is required before exactly one new v4
diagnostic `run-01`; no runtime was launched for this slice. See [FINDINGS](FINDINGS.md),
[SOURCES](SOURCES.md), the [v4 experiment](experiments/land-texture-selection-v4-fingerprint.md),
and [ADR-0098](decisions/0098-land-texture-selection-v4-scalar-fingerprint.md).

The former F-269 v3-provenance checkpoint is historical: its retained v0.3.71
run and `unexpected-texture-pointer` result remain documented below, along
with ADR-0097 and the v3-provenance experiment.

The F-267 hermetic Steam-client checkpoint now pins both native Steam SDK
sources by exact path, size, and SHA-256, stages them into the private Proton
HOME with descriptor-relative authenticated writes, and revalidates them at
each Proton-backed phase. The normal Proton `run` flow remains unchanged;
atomic pathname-to-dlopen provenance and live recovery remain **Unknown**.
See [ADR-0095](decisions/0095-hermetic-steamclient-boundary.md), the [runner
experiment](experiments/land-texture-selection-native-runner.md), and the
[research log](RESEARCH_LOG.md).

The prior offline LAND checkpoints used project/plugin versions `0.3.68` through
`0.3.75` and are retained historical material. Their reviewed runs and exact
artifact pins remain documented below; the current `0.3.76` v7 contract and
artifact are documented above, bound to the v5-derived fixture.

The prior project-version `0.3.68`, `0.3.69`, `0.3.70`, and `0.3.71` LAND artifacts and
their exact hashes are retained as superseded historical run material. The
historical v6 runner pinned the distinct project-version `0.3.75` PE64 artifact
built in the pinned container/toolchain; the historical collision and v3-v5
artifacts remain unchanged. The current v7 runner pins its separate `0.3.76`
artifact and uses a process-free launch gate sharing the global project
`.land-v2-native.lock` with the frozen v2 runner, and no additional runtime
retry was performed after the single retained v6 run.

The authorized fresh F-267 `run-01` rerun failed closed during prefix
initialization with typed child status `3`; no Skyrim/LAND evidence was
produced. Its private runtime is retained for bounded diagnosis, and a
deterministic offline Proton-boundary probe is required before another native
attempt. See [FINDINGS](FINDINGS.md) and the [runner
experiment](experiments/land-texture-selection-native-runner.md).

The first authorized F-267 `run-01` attempt was a typed prelaunch refusal:
profile attestation lacked its diagnostic marker after the hermetic `env -i`
boundary, and cleanup remained fail-closed. The shared helper now injects that
descriptor inside hermetic profile arrays; the repair is covered offline and
has not yet been runtime-rerun. See [FINDINGS](FINDINGS.md) and the [runner
experiment](experiments/land-texture-selection-native-runner.md). No native
LAND evidence was produced.

The latest F-267 repair separates native-log validation refusal from result
publication failure, hardens private-root/lock identity, and hermeticizes the
shared scope re-exec. These are offline controls only; see [FINDINGS](FINDINGS.md)
and [ADR-0094](decisions/0094-land-native-observation-runner.md).

The 2026-08-28 F-267 authentication-chain repair propagated the current
outcome-writer hash through all active offline diagnostic dependencies. The
current hash table is in [SOURCES](SOURCES.md); historical evidence hashes are
preserved as historical records.

The historical LAND runner checkpoint is [F-267](FINDINGS.md#f-267---confirmed-offline-land-runner-launch-readiness-boundary):
the dedicated one-role runner has process-free held identity preflight and
direct-overlay stage-only paths, exact `Plugins.txt` activation staging, and
typed complete/refused terminal classification. Its explicit `--launch`
boundary reuses the reviewed scoped prelaunch/lifecycle helpers, but was not
executed; plugin activation, Skyrim acceptance, cleanup, and LAND selection
remain **Unknown/refused**. See [ADR-0094](decisions/0094-land-native-observation-runner.md)
and the [runner experiment](experiments/land-texture-selection-native-runner.md).

The typed-outcome repair constrains the two F-267 staging reasons to the
`admission` writer stage and classifies post-launch log, staged-surface,
terminal, and publication failures explicitly. It changes no native evidence
status and updates the active writer pin.

The launch-path regression repair adds a process-free `--launch
--admission-test` harness. It canonicalizes the prefix scanner before lifecycle
binding and rejects that test boundary with offline modes; it provides no
native or cleanup evidence.

The F-267 review repair pins launch inputs to the controlled experiment,
installs lifecycle traps only after fresh-root state is initialized, uses
hermetic child environments and canonical audited Gamescope, and revalidates
the staged launch surface before launch and after cleanup. These remain
offline readiness controls; no atomic pathname-to-exec or native behavior is
claimed.

The historical v2 native-probe checkpoint is [F-266](FINDINGS.md#f-266---confirmed-separately-gated-v2-native-probe-and-no-launch-staging-boundary); its exact identities, bounded task budget, and no-launch staging remain preserved for evidence. The current v3 provenance path is documented above; native acceptance and selection remain **Unknown/refused**.

The historical v2 staging-candidate checkpoint is [F-265](FINDINGS.md#f-265---confirmed-v2-land-staging-candidate-structure-and-identity): its independent contract and generator emit the frozen 120,978-byte candidate with manifest SHA-256 `e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671` and artifact SHA-256 `220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`. V2 remains historical; runtime selection is **Unknown/refused**.

The current LAND fixture checkpoint is [F-264](FINDINGS.md#f-264---confirmed-deterministic-offline-land-plugin-fixture-round-trip): the accepted F-263 manifest now materializes as a deterministic 3,432-byte synthetic TES4 plugin whose exact bytes round-trip through the repository's production scanner and LAND/CELL/WRLD/LTEX decoders. Artifact SHA-256 is `76e9b1ae63ec038c36a946349e434c2c679491d247ddb0386b32e67727852f97`; native acceptance/selection and runtime mapping remain **Unknown/refused**. See [ADR-0091](decisions/0091-deterministic-land-plugin-fixture.md) and the [LAND fixture experiment](experiments/land-texture-selection-fixture.md).

The null `texture_reference` case is parser-structural only: it carries
VTEX=0 with BTXT=K0, and F-263 does not establish VTEX as the native
`GetLandTexture` source. A new manifest revision is required before native
null-selection mapping can be tested.

The current LAND semantics checkpoint is [F-263](FINDINGS.md#f-263---confirmed-offline-land-texture-selection-experiment-boundary): a bounded
project-authored K0/K1/K2 fixture manifest and held normalized observation
analyzer define future GetLandTexture evidence without implementing a sampler
or executing a runtime. Native coordinate, alpha, tie, boundary, duplicate,
null, and neighbor behavior remains **Unknown**. See [ADR-0090](decisions/0090-land-texture-selection-experiment-contract.md)
and the [LAND selection experiment](experiments/land-texture-selection.md).

The current collision-settings checkpoint is [F-262](FINDINGS.md#f-262---confirmed-strict-load-order-bound-ngio-formid-admission): strict
post-load-order binding now admits canonical base/grass/cliff FormID lists
into owning normalized query settings with exact FormKey sorting/dedup,
move-safe spans, and typed fail-closed provenance. Empty texture lists leave
nonzero width inert; texture sampling, native/Havok equivalence, and
publication remain **Unknown/refused**. Binding also requires exact nonempty
load-order snapshot descriptors (not merely matching plugin counts), with a
transactional 4,096-entry resource boundary. See [ADR-0089](decisions/0089-ngio-load-order-bound-form-lists.md)
and the [FormID-list binding experiment](experiments/ngio-form-list-binding.md).

The current collision repair milestone is [F-261](FINDINGS.md#f-261---confirmed-endpoint-authoritative-normalized-capsule-repair): normalized mode-one capsule endpoints are authoritative despite redundant binary32 span rounding, with expanded numeric/BVH/provider and pair-only routing coverage. The preceding collision milestone is [F-260](FINDINGS.md#f-260---confirmed-project-normalized-ngio-capsule-phantom-boundary): a bounded binary64
project-normalized capsule/triangle overlap kernel, BVH-pruned deterministic
phantom body-pair provider, truthful pair-only query semantics, and a strict
effective-mode-one canonical fixture reaching in-memory logical assembly.
Havok/native scene equivalence and collision-CGID publication remain
**Unknown/refused**. See [ADR-0088](decisions/0088-normalized-capsule-phantom-pair-boundary.md)
and the [capsule phantom experiment](experiments/ngio-normalized-capsule-phantom.md).

The current collision-settings checkpoint is [F-259](FINDINGS.md#f-259---confirmed-explicit-ngio-collision-config-refusal-boundary): one explicit
`--grass-control-ini` path is resolved through a strict canonical subset with
hash/provenance and declared/effective mode reporting. The pinned NGIO mode
assignment defect, default cliffs/form list, and normalized-provider limits
produce fail-closed refusal; manual explicit legacy-ray settings remain
unchanged. See [ADR-0087](decisions/0087-ngio-collision-config-resolution-boundary.md)
and the [canonical-subset experiment](experiments/ngio-collision-config-canonical-subset.md).
F-260 supersedes the file-only refusal described in this historical checkpoint
for the strictly supported effective mode-one capsule subset; the mode
assignment defect and unsupported settings remain fail-closed.

The current capsule identity checkpoint is [F-258](FINDINGS.md#f-258---confirmed-serialized-capsule-target-owner-contract-offline): direct and nested diagnostics share a strict serialized owner/block validator, admit null or exact selected-owner targets, and type different AV targets as refusals. Direct schema 10 and nested schema 11 are explicit versioned aggregate boundaries; catalog-only schema 3 is unchanged. Stock evidence found 48/48 exact-owner capsule targets. Native/runtime ownership, scene membership, provider/query behavior, and CGID equivalence remain **Unknown/refused**. See [ADR-0086](decisions/0086-serialized-capsule-target-owner-contract.md) and the [capsule target-owner experiment](experiments/nif-capsule-target-owner-contract.md).

The current offline nested-composition checkpoint is [F-256](FINDINGS.md#f-256---confirmed-nested-project-normalized-capsule-composition-offline): a separate v3 diagnostic composes only exact signed-permutation SO(3) owner paths through the shared binary64 project-normalized seam, reaching identity and positive-Z quarter-turn synthetic candidates. Native/body, scene/query/provider, and CGID equivalence remain **Unknown/refused**. See [ADR-0085](decisions/0085-nested-project-normalized-capsule-composition.md) and the [nested capsule experiment](experiments/nif-nested-capsule-placement.md).

The current branch-coverage implementation checkpoint is [F-255](FINDINGS.md#f-255---confirmed-schema-25-review-repairs-offlineheld-validation): the independent schema-25 native envelope, held reader/validator, fail-closed private derivative writer, and isolated runner branch mode are implemented and covered offline. The closed contract still defines exactly three runs per branch (`m00`, `m11`, `m22`) and a final pine05 control; no native runtime was launched in this implementation pass, so branch agreement and production integration remain **Unknown/refused**. See [ADR-0083](decisions/0083-schema25-owner-rotation-branch-triad.md), the [branch-triad experiment](experiments/schema25-owner-rotation-branch-triad.md), and [SOURCES](SOURCES.md).

The current arithmetic checkpoint is [F-252](FINDINGS.md#f-252---confirmed-schema-24-m00-in-domain-binary32-equivalence-certificate): the authenticated standalone certificate proves exact scalar/reciprocal and final numerator-lane output equivalence for the explicit 2,097,152,001-word positive-normal root domain under RN-ties-even, with zero reciprocal ties. Native internal order remains **Unknown** but output-irrelevant in-domain; no runtime or production integration occurred. See [ADR-0082](decisions/0082-schema24-m00-equivalence-certificate.md) and the [certificate experiment](experiments/schema24-m00-equivalence-certificate.md).

The current m00 discriminator checkpoint is [F-251](FINDINGS.md#f-251---confirmed-bounded-offline-m00-sequence-order-search): the separate fixed-seed public search admitted 512 safe strict-m00 rotations, with all 512 reciprocal-m00 and inverse-rounded-scale-multiply pairs equivalent and zero separators. Runtime is zero and no operation order is promoted. See [ADR-0081](decisions/0081-bounded-m00-sequence-search-boundary.md), the [offline search experiment](experiments/owner-rotation-m00-sequence-search.md), and the completed [schema-24 m00 experiment](experiments/controlled-owner-rotation-m00.md).

The preceding offline catalog/placement checkpoint is [F-246](FINDINGS.md#f-246---confirmed-catalog-derived-direct-capsule-placement-diagnostic-offline): the immutable
catalog adapter evaluates each decoded asset once, recognizes only a coherent
direct capsule and exact no-composition owner path, and routes ready values
through the existing three-input owner bridge and owned capsule placement
candidate. Full selection output is bounded-candidate schema 8 with retained
semantic-blocker aggregates; catalog-only schema 3 is frozen.
General composition, native scene semantics, collision/provider behavior, and
production/CGID equivalence remain **Unknown/refused**. The decision is
[ADR-0079](decisions/0079-catalog-derived-capsule-placement-diagnostic.md),
with the [catalog placement experiment](experiments/nif-catalog-native-capsule-placement.md).

The current offline implementation checkpoint is [F-245](FINDINGS.md#f-245---confirmed-exact-trace-positive-owner-bridge-seam-offline): the isolated
capsule diagnostic admits one exact public trace-positive owner matrix, runs
the observed reciprocal binary32 order through the owned SetRotation v2
bridge, and retains production integration false. General conversion, native
ownership/composition, collision, and CGID semantics remain **Unknown/refused**.
The decision and bounded parity seam are documented in [ADR-0078](decisions/0078-bounded-trace-positive-owner-rotation-bridge.md)
and the [owned-buffer bridge experiment](experiments/set-rotation-owned-buffer-cpp-bridge.md).

The current live checkpoint is [F-244](FINDINGS.md#f-244---confirmed-typed-phase-exact-threecontrol-candidate-result-three-live-runs-plus-control): three fresh typed-phase controlled traces and one fresh pine05 control completed sequentially with held validation, cleanup-before-retention, and zero owned survivors. The bounded analyzer uniquely selected `reciprocal-trace-positive` (12/12 quaternion and 27/27 motion lanes) over `divide-by-rounded-scale-trace` (9/12 and 15/27). This is evidence for the pinned runtime/plugin and one public trace-positive matrix only; production integration remains false.

The preceding live checkpoint is [F-243](FINDINGS.md#f-243---confirmed-controlled-model-staging-only-boundary-and-typed-phase-role-reset-one-live-run-superseded-by-f-244): one fresh `--prelaunch-staging-only --stage-controlled-owner-model` run completed selected-Proton setup/profile, fresh-prefix initialization, registry add/readback, controlled-model staging, authenticated setup publication, and cleanup-before-retention. F-244 is the subsequent exact-three/control result.

The preceding offline implementation checkpoint is [F-242](FINDINGS.md#f-242---confirmed-typed-publisher-phases-and-controlled-model-staging-only-path-offlinestatic): the authenticated setup publisher exposes three bounded failure phases and the staging-only subordinate option. Its offline fixture and publisher tests remain valid.

The preceding retained failure checkpoint is [F-241](FINDINGS.md#f-241---confirmed-post-staging-trace-stopped-at-typed-telemetry-refusal): exactly one post-staging-01 trace ended with `launch/failed/telemetry-publication-failed` and body/cleanup/retention `125/0/0` after controlled-model staging content completed. Its suppressed setup-publication phase remains **Unknown**; that old role series is halted and F-244 records the later typed-phase exact-three/control result.

The preceding controlled-trace role repair is [F-240](FINDINGS.md#f-240---historical-fresh-post-staging-schema-23-role-migration-superseded-by-f-243): it documented the now-retired `post-staging-*` names. F-243 replaces them with the closed `typed-phase-01`, `-02`, `-03`, and pine05-control names because the former first role is retained failure evidence.

The preceding live staging diagnostic boundary is [F-239](FINDINGS.md#f-239---confirmed-live-full-stagingsetup-publication-and-no-launch-boundary): one approved fresh normal `--prelaunch-staging-only` run completed staging/setup publication, cleanup-before-retention, and no-launch exit with canonical setup success. F-243 separately confirms the controlled-model staging variant, and F-244 records the subsequent typed-phase exact-three/control result. The prior full-mode-only telemetry child cause remains **Unknown**. [F-238](FINDINGS.md#f-238---confirmed-full-prelaunch-staging-only-boundary-offlinestatic) remains the preceding offline/static implementation boundary.

The current static repair is [F-237](FINDINGS.md#f-237---confirmed-authenticated-telemetry-publisher-boundary-offlinestatic): setup and native outcome publishers execute only exact authenticated in-memory writer bytes through a shared O_NOFOLLOW/CLOEXEC boundary. The two writer identities are pinned, mutation/FD/lifecycle tests pass, and the prior setup-only success plus one typed retry refusal remain unchanged. The runner and sourced shell helpers are reviewed local code rather than immutable same-UID authentication; no runtime was run.

The latest live checkpoint is [F-236](FINDINGS.md#f-236---confirmed-setup-only-pass-and-typed-retry-refusal): one setup-only diagnostic passed, then one fresh controlled retry was truthfully classified as `telemetry-publication-failed` with 125/0/0 terminal statuses. No further trace/control run was made; native conversion remains **Unknown/refused**.

The preceding static checkpoint is [F-235](FINDINGS.md#f-235---confirmed-authenticated-static-pin-chain-repair-offlinestatic): the telemetry change's dependent numeric, admission, candidate, and comparator source pins were transitively consistent. It is historical; F-236 supersedes its pending setup-only status and F-237 is the current authenticated publisher repair. The current next step is offline/full-mode cause diagnosis and a reviewed decision.

The preceding static checkpoint is [F-234](FINDINGS.md#f-234---confirmed-bounded-prelaunch-telemetry-distinction-offlinestatic): a setup telemetry publication failure now has a distinct bounded native outcome. Its pending setup-only next action is historical; F-236 records the pass and one typed retry, and F-237 supersedes the sequencing text. Schema23 candidate agreement remains **Unknown/refused**; the current next step is offline/full-mode cause diagnosis and a reviewed decision.

The latest live checkpoint is [F-233](FINDINGS.md#f-233---confirmed-schema-23-trace-attempt-refused-before-capture): the first authorized schema-23 controlled trace attempt ended with bounded `launch-failed` status 125 before valid evidence publication. No retry, later trace, or stock control was run; candidate agreement remains **Unknown/refused**.

The current controlled-trace boundary checkpoint is [F-232](FINDINGS.md#f-232---confirmed-schema-23-trace-discriminator-boundary-offlinestatic): schema 22 remains frozen historical evidence, while the new controlled trace and fresh stock control are schema 23. Native candidate agreement and all production semantics remain **Unknown/refused**.

The preceding capsule source-to-arithmetic checkpoint is [F-227](FINDINGS.md#f-227---confirmed-bounded-owner-rotation-to-owned-bridge-seam-offlinestatic): the isolated diagnostic routes exactly identity and positive-Z quarter-turn owner matrices through the owned SetRotation v2 bridge. General owner conversion, native semantics, collision behavior, and production integration remain **Unknown/refused**.

The current owner-conversion discriminator checkpoint is [F-231](FINDINGS.md#f-231---confirmed-f-133-reciprocal-trace-candidate-evaluation-no-admission): seven retained schema-12/13/14 role groups pass held exact-three/global-identity authentication, and all 34 bounded candidates—including the exact F-133 reciprocal-trace evaluator—produce zero exact candidates and refuse `no-exact-candidate`. No generalized converter or production integration is admitted.

The current numeric/source-mapping checkpoint is [F-226](FINDINGS.md#f-226---confirmed-numeric-bridge-v2-and-exact-schema-22-mapping-offlinestatic): the authenticated v2 owned bridge proves the `abs(component)<=2`/envelope-17 numeric contract and compares the retained schema-22 source/output corpus at 468/468 with zero refusals or mismatches. Native ownership, engine semantics, collision behavior, and production integration remain **Unknown/refused**.

The preceding v1 compare-only checkpoint is [F-225](FINDINGS.md#f-225---superseded-v1-authenticated-bridge-comparison-offlinestatic): its 432/468 result was caused by the superseded `abs<=1` input policy; v2 corrects this component-bound refusal.

The current C++ parity checkpoint is [F-224](FINDINGS.md#f-224---confirmed-tracked-cpython-numeric-bridge-parity-v2-offlinestatic): the tracked probe and authenticated Python harness reproduce exactly 500 synthetic records with stable aggregate digests. This is cross-language numeric parity only; native source mapping, engine semantics, and production collision/CGID behavior remain **Unknown/refused**.

The current C++ numeric checkpoint is [F-223](FINDINGS.md#f-223---superseded-v1-owned-buffer-c-setrotation-numeric-bridge-offlinestatic): the disconnected owned-buffer bridge has exact integer binary32 parity and construction-based input/output non-aliasing. Native source mapping, engine semantics, and production collision/CGID behavior remain **Unknown/refused**. The focused contract is recorded in the [owned-buffer bridge experiment](experiments/set-rotation-owned-buffer-cpp-bridge.md) and [ADR-0070](decisions/0070-set-rotation-owned-buffer-cpp-bridge.md).

The superseded v1 numeric checkpoint is [F-222](FINDINGS.md#f-222---superseded-v1-general-numeric-setrotation-domain-certificate-offlinestatic). The current v2 contract is recorded in the new numeric-domain decision and experiment entries below.

The current implementation checkpoint is [F-221](FINDINGS.md#f-221---confirmed-schema-22-corpus-bounded-setrotation-admission-offline): the authenticated schema-22 exact-four set passes the bounded static/adapter/range/semantic gates, and the disconnected evaluator is admissible only for exact membership in the declared 13-sample corpus. General/native/production semantics remain **Unknown/refused**.

The current evidence checkpoint is [F-220](FINDINGS.md#f-220---confirmed-schema-22-exact-threecontrol-evidence-set): the exact-four held validator accepts three distinct schema-22 pine04 experiment roots plus one pine05 absence control, with normalized agreement and verified absence. The claim remains narrowly bounded; native ownership and production collision/CGID equivalence remain **Unknown/refused**.

The preceding one-run checkpoint is [F-219](FINDINGS.md#f-219---confirmed-first-schema-22-pine04-range-observation-one-run): one fresh experiment-only pine04 run passed the schema-22 caller-local range validator. F-220 supersedes its pending exact-three/pine05 status; the accepted evidence-set claim remains narrowly bounded and evaluator/production paths remain refused.

The preceding build checkpoint is [F-218](FINDINGS.md#f-218---confirmed-schema-22-plugin-rebuild-and-audited-identity-closure-offline): the pinned Windows builder rebuilt the schema-22 plugin, and the runner plus descriptor-bound evidence tools now require the new DLL digest. F-220 supersedes its pending runtime-range status.

The preceding implementation checkpoint is [F-217](FINDINGS.md#f-217---confirmed-schema-22-caller-local-range-contract-offlinestatic): schema 22 defined the privacy-safe, fail-closed caller-local source/destination range contract for the experiment-only SetRotation path. F-220 supersedes its no-runtime status; production collision/CGID paths remain refused. The prior approved schema-21 set is historical and is not relabeled.

The latest static hardening checkpoint is [F-215](FINDINGS.md#f-215---confirmed-authenticated-adapterlayout-and-numeric-boundary-hardening-offlinestatic): the retained adapter log/manifest and five CommonLib headers are authenticated through held descriptors, decoder input is a sealed descriptor with bounded output, and exact binary32/MXCSR boundary tests are in place. The controlled-path adapter/layout join remains bounded; native non-alias, general ownership, and evaluator promotion remain **Unknown/refused**. No production collision/CGID path changed.

The latest static helper checkpoint is [F-214](FINDINGS.md#f-214---confirmed-bounded-adapter-attribution-and-complete-candidate-rejection-offlinestatic): the descriptor-bound tools authenticate the two retained leaf adapters, join their normalized register roles to the pinned source/layout capture contract, and evaluate the complete named candidate inventory. Normalize-first and normalize-first-transposed have stable nonzero mismatches across all three records. Source/workspace native pointer non-alias and general engine ownership remain Unknown, so promotion remains refused. No production collision/CGID path changed.

The latest evidence checkpoint is [F-210](FINDINGS.md#f-210---confirmed-approved-schema-21-experimentcontrol-evidence-set): independent review and the held-descriptor validator accepted three distinct pine04 experiment roots plus one distinct pine05 absence control. The bounded result has normalized agreement and verified absence; the narrow claim is limited to repeatable normalized schema-21 SetRotation experiment evidence and pine05 absence. Broader engine, collision, CGID, ownership, complete-semantics, and equivalence claims remain **Unknown**.

The preceding static checkpoint [F-209](FINDINGS.md#f-209---confirmed-experiment-only-abi-exclusion-and-environment-scrub-static) is historical: it established the ABI-observer refusal and environment scrub before the approved evidence set was collected. F-210 supersedes its exact-three/control **Unknown** status.

The preceding static checkpoint [F-208](FINDINGS.md#f-208---confirmed-publish-then-validate-held-capture-boundary-static) is historical: it established publish-then-validate ordering and audited identities before the approved evidence set existed.

The preceding static checkpoint [F-207](FINDINGS.md#f-207---confirmed-descriptor-bound-final-capture-publication-static) is historical: it established the held publication boundary before the approved evidence set existed.

The preceding static checkpoint [F-206](FINDINGS.md#f-206---confirmed-experiment-only-schema-21-evidence-set-boundary-static) is historical: it defined the exact-three/pine05 admission gate before the approved set was collected.

The latest static checkpoint is [F-205](FINDINGS.md#f-205---confirmed-native-refusal-gate-and-bounded-terminal-outcome-telemetry-static): the retained preflight-05 native refusal maps to the existing fail-closed observer-admission gate, and future post-prelaunch full runs now publish a bounded descriptor-bound body/cleanup/retention outcome. The retained run predates this artifact; its outer status and authoritative cleanup/retention remain **Unknown**. No retry was run.

The latest live checkpoint is [F-204](FINDINGS.md#f-204---confirmed-setup-success-but-refused-native-pine04-preflight-05): one approved full-mode pine04 run reached setup success but published no native capture; the private schema-21 record was `unreadable`, and exact outer status/authoritative cleanup remain **Unknown**. No retry was performed.

The latest static repair is [F-203](FINDINGS.md#f-203---confirmed-descriptor-relative-full-staging-and-large-reference-profile-boundary-static): full staging uses a held-descriptor transaction and the large-reference profile paths use the pinned shared in-memory loader, including registry commands. No retry or runtime command was run; preflight-04 remains **Unknown** at substage level.

The latest static repair is [F-201](FINDINGS.md#f-201---confirmed-typed-staging-diagnostics-and-parent-scope-repair-static): full-mode staging now has bounded allowlisted substage reasons, parent-owned canonical overlay destinations, private-stream suppression, and fail-closed return before Gamescope. The retained preflight-04 generic refusal remains **Unknown** at substage level; no retry or runtime command was run.

The latest full-mode checkpoint is [F-200](FINDINGS.md#f-200---confirmed-full-mode-pine04-preflight-04-refusal-before-native-capture): the sole approved pine04 preflight refused at typed staging preconditions before native capture; no schema-21 evidence exists, and the runtime is preserved failure evidence. Setup-06 remains the prior setup-only success checkpoint.

The latest live checkpoint is [F-199](FINDINGS.md#f-199---confirmed-fresh-setup-06-prelaunch-setup-only-checkpoint): exactly one approved fresh setup-only run produced a typed `registry-readback/success` artifact, passed cleanup-before-retention, and retained no dedicated-prefix survivors or registry transport remnants. No native/runtime evidence was produced; setup-05 remains Unknown.

The latest static repair is [F-198](FINDINGS.md#f-198---confirmed-mandatory-profile-proof-and-registry-privacy-gate-static): configured profile diagnostic pipes require one exact mode-specific positive marker before child status attribution or registry validation, diagnostic FD failures block Proton exec, and malformed protocols fail closed. No runtime command was run; setup-05 remains Unknown.

The latest static repair is [F-197](FINDINGS.md#f-197---confirmed-typed-profile-failure-and-full-launch-authentication-boundary-static): bounded allowlisted profile diagnostics distinguish attestation refusal from later Proton child status, the setup writer has a strict profile-stage table, and full-mode launch authenticates the pinned attestor source in memory. No runtime command was run; setup-05 remains Unknown.

The latest static repair is [F-196](FINDINGS.md#f-196---confirmed-post-capture-profile-loader-boundary-static): the redundant pre-capture
profile-source re-exec and inherited descriptor protocol are removed;
post-capture profile failures now receive typed telemetry. Setup-05's exact
early refusal remains Unknown and was not retried. No runtime command was run
for this repair.

The latest live checkpoint is [F-195](FINDINGS.md#f-195---confirmed-setup-05-fail-closed-prelaunch-boundary): one approved fresh setup-only
invocation refused before producing a bounded artifact, with its exact early
stage still **Unknown**. It reached no staging or game/native work and was not
retried. The preceding static source-loader checkpoint is [F-194](FINDINGS.md#f-194---confirmed-authenticated-byte-collision-source-loaders-static).

The latest static collision transport checkpoint is [F-194](FINDINGS.md#f-194---confirmed-authenticated-byte-collision-source-loaders-static).
It authenticates transport, validator, and selected-Proton profile-attestor
source bytes with fixed `O_NOFOLLOW|O_CLOEXEC` loaders before top-level
execution, closes source descriptors before Proton, and proves replacement,
symlink, loader-flag, validator, and sensitive-FD boundaries with behavioral
tests. No runtime command was run. The same-UID fixed-command pathname
mutation and selected Proton final pathname-exec residuals remain Unknown.

The preceding source-boundary checkpoint is [F-193](FINDINGS.md#f-193---confirmed-held-source-collision-preflight-authentication-historical-checkpoint); F-194 supersedes its held-source execution detail while retaining its selected-Proton and FD-closure gates.

The latest static collision transport repair is [F-192](FINDINGS.md#f-192---confirmed-hardened-collision-transport-boundary).
It binds the exact selected-Proton five-input profile through the attestor,
uses held/hash-checked transport and validator sources, caps the status
protocol at 512 bytes, and refuses deletion of replaced cleanup objects. No
runtime command was run; live readback and cleanup/retention remain Unknown.

The current static setup transport checkpoint is [F-191](FINDINGS.md#f-191---confirmed-fixed-command-file-registry-transport-boundary),
which replaces the collision registry stdout pipe with an ephemeral held-FD
command/output transport and status-only protocol. Local adversarial tests
pass; no runtime command was run for this repair, so live readback and
retention remain Unknown.

The latest setup-only result is [F-190](FINDINGS.md#f-190---confirmed-fresh-setup-04-empty-stream-refusal).
One approved fresh setup-only run established the current bounded empty
discriminator (status 3) and refused before any staging or game/native work;
no successful readback or retention result exists.
The prior split implementation is [F-189](FINDINGS.md#f-189---confirmed-split-emptyoversize-registry-refusal-contract).
The static repair splits new empty and oversize statuses while preserving
setup-03's historical combined artifact unchanged; that pre-split reason is
readable only through the explicit legacy validator and is rejected by new
descriptor-bound publication.
The historical setup-03 verification produced the pre-split
`registry-query-empty-or-oversize` refusal; it is not a current bounded
category and empty versus over-cap remains Unknown because query output is not
retained.
The static repair adds bounded categorical validator statuses, but the
retained setup-02 artifact predates them and remains generically refused.
Exactly one post-hardening verification reached the registry query stage; the
bounded exact-row validator rejected the stream; category **Unknown**.
Its dedicated prefix/empty overlay remain ignored failure evidence; no plugin,
Address Library, Gamescope, Skyrim, or native capture was used. The raw query
pipe is not retained, and no retry was made.

The latest setup-only lifecycle checkpoint is [F-185](FINDINGS.md#f-185---confirmed-collision-prelaunch-setup-boundary-and-retained-refusal),
with the [setup telemetry experiment](experiments/collision-prelaunch-setup-telemetry.md)
and [ADR-0068](decisions/0068-collision-prelaunch-setup-boundary.md).
The isolated collision runner now emits a descriptor-bound
`PrelaunchSetup.json` for prefix/registry setup and closes sensitive
descriptors across child boundaries. The earlier pre-hardening setup-only
attempt had a zero-exit registry query but did not retain or validate its
value, and was refused during retention because cleanup had not yet run. The
runner now requires exact bounded value validation and performs cleanup before
retention. The one post-hardening verification is recorded in F-186 and also
refused at registry readback; no accepted setup-only or native launch
evidence exists.

The current SetRotation evidence checkpoint is [F-184](FINDINGS.md#f-184---confirmed-schema-21-setrotation-constantmxcsr-evidence-contract),
with the [schema-21 experiment](experiments/set-rotation-constant-mxcsr-evidence.md)
and [ADR-0067](decisions/0067-set-rotation-constant-mxcsr-evidence.md). It
adds a private same-image read-only constant gate, owner-thread MXCSR
sampling, exact-three normalized comparison, and a pine05 absence control.
Two fresh isolated pine04 preflights emitted schema-21 ready records whose
retained private runtime logs pass normalized validation, but both runner
cleanups refused publication. The second refusal has a durable
`cleanup-prefix-scan` / `scan-failed` marker; the first predates telemetry.
The runner now scopes cleanup scanning through the existing transient project
cgroup and held identity. The one separately authorized post-repair
`preflight-03` attempt reached only dedicated Proton prefix/registry setup and
exited status 1 before staging or native capture; its fresh runtime root was
left retained by the failure-evidence policy, with no cleanup marker written
and no separate retention-status artifact emitted. This attempt is not
promoted as final containment proof. The records are not accepted artifacts or
exact-three inputs. No
helper candidate was promoted, and no production/provider/compile-plan/CGID
path is authorized.
The held scope has an **Unknown residual** for descendants that leave before
the first membership snapshot or deliberately launch into another
user-systemd unit; it does not claim impossible containment.

The current bounded live checkpoint is [F-178](FINDINGS.md#f-178---confirmed-current-schema-fixture-a-fail-closed-checkpoint),
which follows the schema-3 selected-Proton mapped-image contract in
[F-175](FINDINGS.md#f-175---confirmed-static-selected-proton-schema-3-mapped-image-contract),
[the experiment](experiments/large-reference-selected-proton-mapped-image-schema3.md),
and [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).
The exact bounded sequence was two actual launches and two prelaunch failures:
`live01` was an actual stale-schema launch rejected by current validation;
`live02` and `live03` failed before live runtime evidence with causes not
retained in durable artifacts; `live04` reached validator-accepted mapped-image
admission and root rendezvous, then the bounded census refused
`refused-empty-argument` / `suffix-empty`. No release ACK, graph/process-memory
access, or Fixture B run followed; WRLD/RNAM merge behavior remains
**Unknown**. The older synthetic artifact predates hardening and remains
bounded evidence only.

The current offline collision checkpoint is the production
`--collision-scene-preflight` bridge in [F-177](FINDINGS.md#f-177---confirmed-collision-preflight-snapshot-and-outcome-binding),
[the experiment](experiments/compile-plan-collision-scene-preflight.md), and
[ADR-0066](decisions/0066-compile-plan-collision-scene-preflight.md). It binds
opaque scanner-owned plugin snapshots, emits ordered asset provenance,
distinguishes semantic non-readiness from operational failure, and never
publishes collision-modified CGIDs. Ready slices remain
`project-normalized-direct-slice-provider` with `native_scene_complete=false`.

The current in-memory logical-CGID extension is recorded in
[F-181](FINDINGS.md#f-181---confirmed-in-memory-collision-logical-cgid-assembly-preflight)
and the compile-plan collision-scene experiment. Its explicit assembly mode
reuses the production logical assembler and strict codec validation for one
collision-aware cell at a time, reports deterministic project-only
bytes/digests, and creates no output. It remains
project-normalized-collision-logical-cgid diagnostic evidence with
publication_authorized=false; native cache compatibility and collision
equivalence remain **Unknown**.
Assembly geometry is requested only for collision-ray-ready cells, so semantic
blocked/not-run cells cannot be converted into geometry failures.

The opt-in placement extension is recorded in
[F-180](FINDINGS.md#f-180---confirmed-project-normalized-legacy-ray-placement-preflight),
the [compile-plan experiment](experiments/compile-plan-collision-scene-preflight.md),
and [ADR-0066](decisions/0066-compile-plan-collision-scene-preflight.md). It
requires explicit normalized ray inputs and routes ready cells through the
real base-LAND candidate compiler. Results are labeled only
`project-normalized-legacy-ray-placement`; native/equivalence claims remain
false and collision-modified CGID publication remains prohibited.

**Historical/superseded schema-2 record:** the 2026-08-24 native
reported-path/current-file attestation prerequisite is
recorded in [F-173](FINDINGS.md#f-173---confirmed-historical-schema-2-native-main-module-path-attestation),
[its research log](RESEARCH_LOG.md#2026-08-24---static-native-main-module-attestation-prerequisite),
[the attestation experiment](experiments/large-reference-native-module-attestation.md),
and [ADR-0063](decisions/0063-native-module-attestation-contract.md). It
attests only the current file at the reported Windows main-module path against
runner-derived path/size/hash expectations; loaded-image backing identity,
Linux image provenance, and Windows/Linux PID equivalence remain **Unknown**.
Static evidence authorizes no live A/B, release, ACK, graph read, or memory
inspection.

The selected-Proton mapped-image diagnostic and its post-run static hardening
are recorded in [F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic),
[the experiment](experiments/mapped-image-identity-selected-proton.md), and
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md). Its
synthetic artifact predates hardening; exact mapping observations and hashes
remain bounded evidence without a retroactive final-run containment claim.
The current live result and its precise pre-ACK blocker are recorded in F-178.

The initial SetRotation helper promotion audit is preserved as historical
[F-182](FINDINGS.md#f-182---confirmed-setrotation-helper-static-abi-audit-remains-blocked).
The corrected private-window audit is [F-183](FINDINGS.md#f-183---confirmed-private-setrotation-windows-still-do-not-close-static-promotion),
[the audit experiment](experiments/set-rotation-helper-static-abi-audit.md),
and [ADR-0048](decisions/0048-finite-set-rotation-discriminator-boundary.md).
It confirms complete bounded code-window identity, instruction coverage, and
path-local ownership, while the three external constants, MXCSR state, and
generalized ABI/domain remain **Unknown**; no arithmetic or production path is
promoted.

The 2026-08-24 synthetic root-trigger identity prerequisite is recorded in
[F-172](FINDINGS.md#f-172---confirmed-synthetic-root-trigger-identity-binding),
[the research log](RESEARCH_LOG.md#2026-08-24---synthetic-root-trigger-identity-binding),
[its experiment](experiments/large-reference-root-trigger-identity.md), and
[ADR-0062](decisions/0062-root-trigger-identity-diagnostic.md). It identifies
the exact stable root-mapping trigger member in a held synthetic cgroup while
keeping empty argv fields refused and Linux image/module provenance explicitly
bounded. The root-trigger validator independently holds and validates
both primary artifacts and both sidecars, cross-binds their canonical member
and cmdline fields, and final-rechecks their namespaces before the existing
status-3 refusal; no release/ACK or live A/B run is authorized.

The one authorized live Fixture A run for the cmdline-shape diagnostic is
recorded in [F-171](FINDINGS.md#f-171---confirmed-one-live-structural-fixture-a-refusal-artifact)
and [the research log](RESEARCH_LOG.md#2026-08-24---one-controlled-fixture-a-structural-refusal-artifact).
It produced a strictly validated private artifact, no release/ACK, and no
Fixture B run; native ownership and merge behavior remain **Unknown**.

The 2026-08-24 bounded cmdline-shape refusal diagnostic is recorded in
[F-170](FINDINGS.md#f-170---confirmed-diagnostic-only-cmdline-shape-refusal-boundary),
[the cmdline-shape experiment](experiments/large-reference-cmdline-shape-refusal.md),
and [ADR-0061](decisions/0061-cmdline-shape-refusal-diagnostic.md). It keeps
the existing empty-argument refusal, emits only bounded structural metadata in
a private ignored artifact, and never promotes root ownership or creates
release/ACK files. Incomplete failure residue is retained only as private,
validator-rejected diagnostics. The one direct-child Fixture A diagnostic is
complete and recorded above; no further blind live retry or Fixture B run is
authorized. The next safe prerequisite is a static trusted structural
launch-identity/provenance design.

The 2026-08-24 bounded prefix-bootstrap diagnostic is recorded in
[F-169](FINDINGS.md#f-169---confirmed-bounded-dedicated-prefix-bootstrap-fixture-a-remains-gated),
[the prefix-initialization experiment](experiments/prefix-initialization-diagnostic.md),
and [ADR-0060](decisions/0060-bounded-prefix-initialization-diagnostic.md).
It is developer-only infrastructure; one harmless final-repair bootstrap is
**Confirmed**, while Fixture A root ownership remains **Unknown**; the offline
compiler has no Wine/Proton/Skyrim dependency. “No registry
setup” means no runner-installed Skyrim installed-path / `reg.exe` stage;
Proton prefix initialization itself creates normal Wine registry hives.

Current development checkpoint: 0.3.68/schema 20. The bounded WRLD RNAM
runtime-map capture mode is synthetic/build-proven and remains separate from
offline collision generation. The fixture-first
owner-thread observer is build-proven with a documented normal-Proton
debug-register compatibility boundary; native/general execution and
CollisionProbe integration remain unproven. Runtime ABI capture and
exact-three promotion remain prohibited. The prior controlled 0.3.66 stock
run confirmed the structured plugin-count refusal path; the 0.3.67 contract
now has a controlled admission confirming the canonical five-master order and
one later stock run that exited 0 after exact cleanup/retention finalization.
The blocked admission does not establish map stability or merge behavior. Its
runtime root remains intentionally retained under the non-destructive
finalization boundary; no runtime root is deleted until a parent-owned GC
primitive is separately designed and proven. The first Fixture A attempt then
failed closed on a five-versus-eight full-plugin load-order refusal. The later
approved base-master-aware Fixture A and B admissions each confirmed the
eight-full/zero-light contract, WRLD `05000800`, and order-specific CELL IDs.
The blocked admissions remain separate from synchronized RNAM/map traversal;
no grass generation or downstream accuracy claim follows.

The next identity-only boundary is recorded in [F-168](FINDINGS.md#f-168---confirmed-bounded-large-reference-root-identity-boundary),
[the root-rendezvous experiment](experiments/large-reference-root-rendezvous.md),
and [ADR-0059](decisions/0059-large-reference-root-rendezvous.md). It adds a
nonce-bound root event and private held-cgroup census for Fixture A/B only;
acceptance requires a unique readable root owner plus nonce-correlated
self-reported launch metadata under the trusted cgroup. It labels
`staged_image_mapping=not-observed` and `executable_provenance=not-established`
when Wine maps do not expose the file. A native nonce/root/case/hash-bound
release acknowledgement is required before success. Address-to-process
ownership remains unproven: the earlier one-shot root-rendezvous Fixture A
reached the held event but census refused on an empty `cmdline` argument, so no
root/ACK was accepted, and the later cmdline-shape diagnostic did not promote
ownership. No full identity A/B run is authorized. No live graph read, map traversal, freeze, or
`process_vm_readv` is authorized, and offline core/CLI paths remain
independent of Wine/Proton/Skyrim.

The historical/superseded schema-2 path-only prerequisite is recorded in
[F-173](FINDINGS.md#f-173---confirmed-historical-schema-2-native-main-module-path-attestation),
[the native-module attestation experiment](experiments/large-reference-native-module-attestation.md),
and [ADR-0063](decisions/0063-native-module-attestation-contract.md). It
attested only the current file at the reported Windows main-module path by
bounded size and CNG SHA-256 content. Current schema-3 records use the
separate selected-Proton mapped-image relation at the top of this index;
Linux image provenance and Windows/Linux PID equivalence remain explicitly
unestablished. Historical schema-1/2 private records are rejected by current
validators.

The 2026-08-24 harmless cgroup-freeze/process_vm_readv transport milestone is
recorded in [F-165](FINDINGS.md#f-165---confirmed-kernel-freeze-immutable-snapshot-transport-fixture)
and [its experiment](experiments/rnam-freeze-snapshot-transport.md), with the
architecture in [ADR-0057](decisions/0057-kernel-freeze-immutable-snapshot-transport.md)
and immutable primary source pins in [Sources](SOURCES.md). The repaired
descriptor-relative lease/recovery transport is confirmed only for the four
fresh `final4-*` fixture roots listed in the research log; all `final3-*`,
`final2-*`, `final-*`, and `rnam-freeze-repaired-*` roots are superseded
historical/debug evidence. It is a project-owned
fixture-only synchronization prerequisite. No Skyrim/Wine memory,
`BGSLargeRefData`, or `BSTHashMap` traversal was performed.

The follow-on synthetic multi-range graph snapshot is recorded in
[F-166](FINDINGS.md#f-166---confirmed-synthetic-bgslargerefdata-multi-range-graph-snapshot),
[its experiment](experiments/rnam-graph-snapshot.md), and
[ADR-0058](decisions/0058-synthetic-rnam-graph-snapshot.md). It proves only
the dynamic/raw-replay update in [F-167](FINDINGS.md#f-167---confirmed-dynamic-graph-discovery-and-raw-replay-boundary),
and [ADR-0058](decisions/0058-synthetic-rnam-graph-snapshot.md). It proves
only the pinned CommonLib shape, root-first pointer chasing, raw replay, and
bounded same-UID fixture decoder; it does not clear the live
`map-stability-unproven` gate. The current final17 roots in the research log
also prove mandatory graph-harness publication/attestation and direct
graph-recovery entry-point coverage; final12/final13/final14/final15/final16 roots are superseded.

## Living documents

- [Findings](FINDINGS.md): current evidence-backed conclusions.
- [Unknowns](UNKNOWNS.md): prioritized research questions.
- [Research log](RESEARCH_LOG.md): chronological investigation record.
- [Change log](CHANGELOG.md): every material documentation or code change.
- [Sources](SOURCES.md): pinned upstream and external references.

## Focused research

- [NGIO-to-Skyrim grass call path](research/ngio-call-path.md)
- [NGIO collision and cliff-relocation boundary](research/ngio-collision-cliff-boundary.md)
- [Offline normalized collision geometry and BVH](research/offline-collision-bvh.md)
- [NGIO offline scene-query adapter](research/ngio-offline-scene-query.md)
- [Normalized collision scene provider](research/normalized-collision-scene-provider.md)
- [Winning placed-reference inventory](research/placed-reference-inventory.md)
- [Winning base-object definition inventory](research/base-object-definition-inventory.md)
- [Compact winning-record index](research/winning-record-index.md)
- [Immutable physical-reference authoring index](research/physical-reference-index.md)
- [Stock persistent/ordinary exterior CELL pairs](research/ambiguous-exterior-cell-pairs.md)
- [Stock generic-base collision NIF inventory](research/stock-collision-nif-inventory.md)
- [Canonical SSE NIF block directory](research/sse-nif-block-directory.md)
- [Bounded SSE NIF scene-graph metadata](research/sse-nif-scene-graph.md)
- [Canonical SSE stock-reached node suffixes](research/sse-nif-node-suffixes.md)
- [Canonical SSE compressed-MOPP collision chain](research/sse-nif-compressed-mopp-collision.md)
- [CMSD-local compressed-mesh geometry](research/nif-compressed-mesh-local-geometry.md)
- [Serialized SSE compressed-MOPP chain core](research/sse-nif-collision-chain-core.md)
- [Bounded SSE NIF collision-asset catalog](research/sse-nif-collision-asset-catalog.md)
- [Exact SSE direct primitive collision-shape catalog](research/sse-nif-primitive-shape-catalog.md)
- [Collision authoring/local-geometry inventory](research/collision-authoring-inventory.md)
- [Large-reference authoring audit](research/large-reference-audit.md)
- [Normalized NIF owner-space attachment diagnostic](research/nif-collision-owner-space-attachment.md)
- [Normalized REFR collision placement diagnostic](research/nif-collision-reference-placement.md)
- [Normalized direct-CELL collision slices](research/nif-collision-direct-cell-scene.md)
- [Compile-plan collision-scene preflight](experiments/compile-plan-collision-scene-preflight.md)
- [Native REFR transform capture boundary](research/refr-transform-native.md)
- [Enable-parent scene boundary](research/enable-parent-scene-boundary.md)
- [WRLD RNAM large-reference definitions](research/wrld-rnam-large-references.md)
- [Bounded large-reference root rendezvous](experiments/large-reference-root-rendezvous.md)
- [Bounded Proton-prefix initialization diagnostic](experiments/prefix-initialization-diagnostic.md)
- [Skyrim 1.6.1170 runtime targets](research/runtime-1.6.1170-targets.md)
- [Local stock-content test installation](research/test-installation.md)
- [GrassOracle implementation](research/grass-oracle-implementation.md)
- [Skyrim 1.6.1170 grass candidate function](research/grass-function-1.6.1170.md)
- [Skyrim 1.6.1170 grass RNG](research/grass-rng-1.6.1170.md)
- [Skyrim 1.6.1170 grass candidate grid](research/grass-grid-layout-1.6.1170.md)
- [Explicit grass-settings input](research/grass-settings-input.md)
- [Standalone offline core](research/offline-core.md)
- [Primary-LAND generator CLI](research/generator-cli.md)
- [Skyrim SE v105 BSA asset provider](research/sse-bsa-provider.md)
- [Explicit ordered asset-source input](research/explicit-asset-sources.md)
- [Skyrim SE grass NIF geometry metadata](research/sse-nif-geometry.md)
- [Compile-plan NDJSON schema 1](research/cli-event-schema.md)
- [Skyrim SE CGID format](research/cgid-format.md)
- [Future LOD platform feasibility](research/future-lod-platform.md)
- [Reproducible build report](build-report.md)

## Experiments

- [Offline m00 sequence-order search](experiments/owner-rotation-m00-sequence-search.md)
- [Synthetic mapped-image identity under selected Proton](experiments/mapped-image-identity-selected-proton.md)

- [Grass placement oracle plan](experiments/grass-placement-oracle.md)
- [Payload FormID resolution](experiments/payload-formid-resolution.md)
- [CGID framing and round trip](experiments/cgid-framing.md)
- [CGID triangle-total writer policy](experiments/cgid-triangle-total-policy.md)
- [Native empty-cell CGID publication](experiments/cgid-empty-cell-publication.md)
- [Native CGID behavior for a CELL without LAND](experiments/cgid-no-land-cell-publication.md)
- [CWTestHold missing LTEX 000844](experiments/cwtesthold-missing-ltex-000844.md)
- [Native CGID behavior in a NoGrass worldspace](experiments/cgid-no-grass-worldspace-publication.md)
- [Five-master LAND-to-CGID destination collisions](experiments/five-master-land-destination-collisions.md)
- [Grass texture-threshold INI precedence](experiments/grass-texture-threshold-ini-precedence.md)
- [Soul Cairn missing-VHGT initialization](experiments/soul-cairn-missing-vhgt-initialization.md)
- [NGIO collision and cliff oracle](experiments/ngio-collision-cliff-oracle.md)
- [WRLD RNAM runtime merge](experiments/wrld-rnam-runtime-merge.md)
- [WRLD RNAM runtime-map capture](experiments/wrld-rnam-runtime-map-capture.md)
- [WRLD RNAM runtime admission](experiments/wrld-rnam-runtime-admission.md)
- [Structured WRLD RNAM refusal diagnostic](experiments/wrld-rnam-runtime-admission.md#0366-refusal-fast-fail-procedure)
- [Enable-parent collision state](experiments/enable-parent-collision-state.md)
- [Persistent/ordinary CELL runtime selection](experiments/exterior-cell-role-lookup.md)
- [SSE NIF collision loader conversion](experiments/sse-nif-collision-loader-conversion.md)
- [SSE NIF node runtime semantics](experiments/sse-nif-node-runtime-semantics.md)
- [Native existing-CGID resume behavior](experiments/offline-resume-native-behavior.md)
- [Collision authoring/local boundary](experiments/collision-authoring-local-boundary.md)
- [Large-reference authoring comparison](experiments/large-reference-audit-authoring-comparison.md)
- [Normalized NIF owner-space convention](experiments/nif-collision-owner-space-normalization.md)
- [Native REFR transform](experiments/refr-transform-native.md)
- [SSE direct primitive leaf framing](experiments/sse-nif-primitive-shape-catalog.md)
- [Normalized direct-CELL collision slice](experiments/nif-collision-direct-cell-scene.md)
- [Schema-19 SetRotation finite discriminator experiment](experiments/native-set-rotation-helper-abi-probe.md)
- [Schema-20 helper entry/exit observer](experiments/set-rotation-helper-abi-observer.md)
- [Exact-prefix observer process cleanup](experiments/observer-process-cleanup.md)
- [Replacement owner-thread hardware-breakpoint/VEH observer](experiments/replacement-hardware-breakpoint-veh-observer.md)
- [Exact-prefix cleanup/runtime-retain proof](experiments/observer-cleanup-root-removal.md)
- [Harmless cgroup-freeze RNAM snapshot transport](experiments/rnam-freeze-snapshot-transport.md)
- [Synthetic RNAM graph snapshot](experiments/rnam-graph-snapshot.md)
- [Static native main-module attestation](experiments/large-reference-native-module-attestation.md)

## Decisions

- [ADR-0084: Separately versioned schema-25 native branch-triad source chain](decisions/0084-schema25-native-source-chain.md)
- [ADR-0083: Schema-25 owner-rotation branch-triad prerequisite](decisions/0083-schema25-owner-rotation-branch-triad.md)

- [ADR-0081: Bounded offline m00 sequence-search boundary](decisions/0081-bounded-m00-sequence-search-boundary.md)
- [ADR-0064: Selected-Proton synthetic mapped-image identity diagnostic](decisions/0064-selected-proton-mapped-image-identity.md)

- [ADR-0001: Oracle-first reverse engineering](decisions/0001-oracle-first-research.md)
- [ADR-0002: Read-only, exact-runtime first probe](decisions/0002-read-only-exact-runtime-probe.md)
- [ADR-0003: Direct engine oracle, offline product](decisions/0003-direct-engine-oracle.md)
- [ADR-0004: Small standalone C++ core](decisions/0004-standalone-core.md)
- [ADR-0005: Origin FormKeys for record identity](decisions/0005-origin-formkeys.md)
- [ADR-0006: CLI-first product boundary](decisions/0006-cli-first-product.md)
- [ADR-0007: Strict, lossless CGID codec](decisions/0007-strict-lossless-cgid-codec.md)
- [ADR-0008: Validated atomic CGID delivery](decisions/0008-validated-atomic-cgid-delivery.md)
- [ADR-0009: Primary LAND surface boundary](decisions/0009-primary-land-surface-boundary.md)
- [ADR-0010: Canonical virtual paths and ordered asset providers](decisions/0010-ordered-asset-provider-boundary.md)
- [ADR-0011: Lossless logical placement before shape assembly](decisions/0011-lossless-logical-placement-boundary.md)
- [ADR-0012: Minimal SSE grass NIF geometry parser](decisions/0012-minimal-sse-nif-geometry.md)
- [ADR-0013: Safe CGID output run](decisions/0013-safe-output-run.md)
- [ADR-0014: Preflight before CGID publication](decisions/0014-preflight-before-cgid-publication.md)
- [ADR-0015: Fail-closed post-slope collision scene query](decisions/0015-fail-closed-collision-scene-query.md)
- [ADR-0016: Exact resume policy](decisions/0016-exact-resume-policy.md)
- [ADR-0017: Opt-in direct `BSModelDB::Demand` collision probe](decisions/0017-direct-demand-collision-probe-boundary.md)
- [ADR-0018: Normalized NGIO scene-provider state machine](decisions/0018-normalized-ngio-scene-provider.md)
- [ADR-0019: CMSD-local geometry/native collision boundary](decisions/0019-cmsd-local-geometry-native-boundary.md)
- [ADR-0020: Normalized collision scene-provider lifetime and ray policy](decisions/0020-normalized-collision-scene-provider.md)
- [ADR-0021: Conservative collision authoring inventory boundary](decisions/0021-collision-authoring-inventory-boundary.md)
- [ADR-0022: Large-reference authoring audit without native merge selection](decisions/0022-large-reference-audit-no-merge.md)
- [ADR-0054: Admission-only WRLD runtime proof](decisions/0054-large-reference-admission-only-runtime-proof.md)
- [ADR-0055: Structured large-reference validation refusal](decisions/0055-large-reference-refusal-diagnostic.md)
- [ADR-0056: Closed cleanup failure stages and evidence](decisions/0056-cleanup-failure-stage-evidence.md)
- [ADR-0023: Project-normalized NIF owner-space diagnostic](decisions/0023-normalized-nif-owner-space-diagnostic.md)
- [ADR-0024: Project-normalized REFR collision placement diagnostic](decisions/0024-normalized-reference-placement-diagnostic.md)
- [ADR-0025: Bounded native REFR transform probe](decisions/0025-native-refr-transform-probe.md)
- [ADR-0026: Exact direct primitive collision catalog boundary](decisions/0026-exact-direct-primitive-catalog-boundary.md)
- [ADR-0027: Bounded native REFR rotation convention](decisions/0027-bounded-native-refr-rotation.md)
- [ADR-0028: Project-normalized CMSD chunk transforms](decisions/0028-normalized-cmsd-chunk-transform.md)
- [ADR-0029: Compact reference-placement summaries](decisions/0029-compact-reference-placement-summary.md)
- [ADR-0030: Bounded normalized direct-CELL collision slices](decisions/0030-bounded-direct-cell-collision-slices.md)
- [ADR-0066: Compile-plan collision-scene preflight](decisions/0066-compile-plan-collision-scene-preflight.md)
- [ADR-0031: Exact direct-capsule capture boundary](decisions/0031-exact-direct-capsule-capture.md)
- [ADR-0032: Exact capsule transform-capture boundary](decisions/0032-exact-capsule-transform-capture.md)
- [ADR-0033: Exact native capsule-AABB capture boundary](decisions/0033-exact-native-capsule-aabb.md)
- [ADR-0034: Distinguishing capsule-transform arithmetic boundary](decisions/0034-distinguishing-capsule-transform-arithmetic.md)
- [ADR-0035: Exact local capsule-ray capture boundary](decisions/0035-exact-local-capsule-ray-capture.md)
- [ADR-0036: Isolated native capsule-ray arithmetic candidate](decisions/0036-native-capsule-ray-candidate.md)
- [ADR-0037: Distinguishing local capsule-ray corpus](decisions/0037-distinguishing-local-capsule-ray-corpus.md)
- [ADR-0038: Bounded translated-capsule placement candidate](decisions/0038-translated-capsule-placement-candidate.md)
- [ADR-0039: Serialized rigid capsule placement source](decisions/0039-serialized-rigid-capsule-placement.md)
- [ADR-0040: Preserve rigid/owner transform equivalence as unresolved](decisions/0040-preserve-rigid-owner-transform-equivalence.md)
- [ADR-0041: Bounded serialized rigid translation source](decisions/0041-bounded-serialized-rigid-translation.md)
- [ADR-0042: Bounded mixed capsule transform sources](decisions/0042-bounded-mixed-capsule-transform-sources.md)
- [ADR-0043: Exact positive-Z quarter-turn capsule placement](decisions/0043-exact-positive-z-quarter-turn-placement.md)
- [ADR-0044: Bounded native motion-rotation reset](decisions/0044-bounded-native-motion-rotation-reset.md)
- [ADR-0045: Bounded native motion SetRotation target](decisions/0045-bounded-motion-set-rotation-target.md)
- [ADR-0046: Bounded native SetRotation quaternion-helper identity](decisions/0046-bounded-motion-set-rotation-quaternion-helper.md)
- [ADR-0047: Observe the quaternion helper through the verified SetRotation path](decisions/0047-set-rotation-through-path-observation.md)
- [ADR-0048: Keep finite SetRotation discrimination aggregate and fail-closed](decisions/0048-finite-set-rotation-discriminator-boundary.md)
- [ADR-0049: Keep the helper observer isolated until transactional proof](decisions/0049-restorable-helper-observer-boundary.md)
- [ADR-0050: Bound RIP-relative helper-entry relocation](decisions/0050-bounded-rip-relative-helper-entry-relocation.md)
- [ADR-0051: Exact-prefix bounded observer process cleanup](decisions/0051-exact-prefix-observer-process-cleanup.md)
- [ADR-0052: Replacement owner-thread hardware-breakpoint observer](decisions/0052-replacement-hardware-breakpoint-veh-observer.md)
- [ADR-0053: Bounded WRLD RNAM runtime-map capture](decisions/0053-bounded-wrld-rnam-runtime-map-capture.md)
- [ADR-0057: Kernel-freeze immutable snapshot transport](decisions/0057-kernel-freeze-immutable-snapshot-transport.md)
- [ADR-0058: Synthetic RNAM graph snapshot](decisions/0058-synthetic-rnam-graph-snapshot.md)
- [ADR-0063: Versioned native main-module attestation contract](decisions/0063-native-module-attestation-contract.md)
- [ADR-0065: Selected-Proton schema-3 mapped-image contract](decisions/0065-selected-proton-mapped-image-schema3-contract.md)

## Evidence policy

Every technical conclusion should be labeled Confirmed, Inference, Hypothesis,
or Unknown as defined in the repository `AGENTS.md`. A finding is promoted only
when its supporting evidence is cited and reproducible.
# 2026-08-25 static hardening index

- Full descriptor-relative staging and large-reference profile loader: see
  [F-203](FINDINGS.md#f-203---confirmed-descriptor-relative-full-staging-and-large-reference-profile-boundary-static),
  [ADR-0068](decisions/0068-collision-prelaunch-setup-boundary.md), and the
  [staging experiment](experiments/collision-prelaunch-setup-telemetry.md).
# Current F-284 boundary

The separate schema-8 loaded-code attestation is documented in
`docs/experiments/loaded-code-attestation-v8.md` and
`docs/decisions/0105-loaded-code-attestation-v8.md`. Its preflight and fake
lifecycle are process-free; one future real run requires independent review.
Live bytes and selection semantics remain Unknown.
