# Prioritized unknowns

## 2026-10-09 - Query arithmetic is bounded; loaded runtime inputs remain open

The [loaded-LAND query report](../research/rea-land-coordinate-query.md) establishes
flags-6 truncation, triangle ties and recursive reassignment, with bounded
instruction emulation under MXCSR `0x1F80`. The earlier general request to
recover those static rules is answered for this domain.

**Unknown:** live GetLandTexture cache state, initial CELL selection, loaded
alpha/texture inputs, active patches and generalized FP/extreme-coordinate
behavior. Compare a new versioned probe against the documented fractional,
negative and seam cases on confirmed cache misses. Emulator agreement is
not proof that a particular historical game sample traversed the query.

## 2026-10-09 - Remaining LAND uncertainty is actual admitted runtime state

The [admission/index follow-up](research/rea-record-admission-and-world-index.md)
now establishes initialized header tags, ordinary Ignored filtering, ONAM
ownership admission, WRLD source association and per-file OFST coordinate
lookup. The stock audit binds the ONAM entries and exact indexed CELL offsets
for both duplicate destinations, including later-DLC indexed misses.

**Unknown:** actual source arrays, map/registry contents, HasTempData state,
admitted dispatches and successful terrain reads for the target load sequence.
The report's Dawnguard prediction is conditional. Keep the
[native discriminator](experiments/land-source-file-selection.md) and existing
publication refusal until file/record and decoded payload evidence agree.
Synthetic native Ignored/TOFT edge cases remain unexecuted; their bounded
[experiment](experiments/ignored-record-admission.md) separates compiler
fixtures from full native load-sequence parity.

## 2026-10-09 - LAND source rules now need admitted-state and payload evidence

**Confirmed (derived static):** ordinary deferred terrain loading seeks the
attached LAND's current ID in its last source-list file; inherited loading
recurses through parent policy and then searches source files backward by
CELL coordinates. See the [follow-up](research/rea-land-source-selection.md).
The earlier request to discover these branch rules is now answered within
the pinned static scope.

**Unknown / next steps:** establish actual child-record admission, attached
object identity/source-list changes, world source-list construction and CELL
coordinate-index rules, then bind the chosen native file/record and loaded
payload for the stock duplicate and child-world targets. Source order alone
cannot choose the supplier; true reader return and set state mask cannot
prove terrain was read. The [experiment](experiments/land-source-file-selection.md)
defines the necessary controls. The new compiler event supplies exact input
provenance while keeping native choice unresolved. Collision and native
publication questions remain open.

## 2026-10-09 - Remaining questions after REA static recovery

**Confirmed:** a separate derived static image is now readable, with 29
captured ranges / 28,264 bytes matching. The earlier encrypted-input decoder
failure remains correct, but no longer requires another game launch before
static tracing. See the [report](research/rea-skyrim-static-recovery.md).

**Unknown / next steps:** observe actual GetLandTexture cache hits/resets and
loaded vertex inputs; finish flags-6 coordinate-query arithmetic; bind
the newly traced CELL-associated LAND paths to actual runtime state; and measure
zero-type and NoGrass generation/save outcomes under actual NGIO patches.
The NoGrass predicate sets global manager state during a transition, so its
effect cannot be assigned from each generation job's WRLD flag alone. The
stock zero-type guard supports omission only when that unchanged path is
reached with a truly zero-type array. Collision scene fidelity is unchanged.

The [designed discriminators](experiments/rea-derived-texture-and-publication.md)
record these variables. Historical F-281–F-283 sections below describe the
then-current encrypted representation; their decoder and provenance results
remain intact, while their static-recovery next steps are superseded by this
new evidence. No canonical input hash or production output rule is relaxed.

## 2026-09-12 - Native empty-CGID publication for an unconfounded target

**Confirmed (offline):** Tamriel `(2,-9)` has a winning LAND, 12 resolved
effective LTEX slots, zero GNAM occurrences, no WRLD NoGrass, and a
four-byte *project* assembly under explicit opt-in. The retained native
nonempty `(2,-14)` fixture is a paired positive control. See the
[empty-cell experiment](experiments/cgid-empty-cell-publication.md).

**Unknown / next step:** once the runtime gate is reopened, capture active
worldspace filters, grid/progress/failure state, target-cell evaluation,
save-call entry/return, and the final leaf for both coordinates in fresh
isolated roots. A progress entry or offline four-byte file is not native
publication evidence.

## 2026-09-12 - Actual NGIO worldspace task selection

**Confirmed (conditional source/default comparison):** pinned NGIO-NG
compiled defaults would omit worlds containing one two-master and 460
five-master project LAND jobs. Another 17,742 five-master zero-type Solstheim
jobs lie outside its direct `[-64,64]` task square; the current compiler
applies neither NGIO scheduling constraint. See the
[scope experiment](experiments/ngio-worldspace-generation-scope.md).

**Unknown / next step:** capture the actual `GrassControl.ini` and resolved
skip/only lists, `MaxFailures` and updating values, prior progress/`.fail`
state, runtime grid value, admitted world/direct-cell tasks, target
CELL evaluations, save calls, and resulting leaves. Probe adjacent Solstheim
in-grid/out-of-grid CELLs to separate task origin from neighborhood effects.
Do not use default-world membership or global grid
progress as a proxy for native per-cell output.
The same default filter conditionally leaves 1,325 two-master and 10,071
five-master bounded no-LAND candidates in selected worlds, including the
RiftenWorld and CWTestHold probe targets. Their loaded LAND pointer and
publication outcomes remain unknown; see the
[no-LAND experiment](experiments/cgid-no-land-cell-publication.md).

## 2026-09-12 - Native LAND selection in a LAND-present child world

**Confirmed (offline):** 43 stock child-world LAND jobs request parent land
data in WRLD PNAM, and 20 nonempty child project assemblies differ from the
same-coordinate parent assembly. Thirteen of those do not have the separate
NoGrass flag. See the
[experiment](experiments/cgid-child-world-land-selection.md).

**Unknown / next step:** capture the loaded RiftenWorld `(41,-24)` CELL's
actual `cellLand` identity, its generation/save path, and fresh leaf state
beside the same-coordinate Tamriel and adjacent no-LAND controls. Do not
substitute the parent LAND from the flag name alone.

## 2026-09-12 - Native fallback for CWTestHold LTEX 000844

**Confirmed (offline):** 101 unresolved layer slots in 37 zero-type
CWTestHold jobs all reference absent `skyrim.esm:000844`. See the
[experiment](experiments/cwtesthold-missing-ltex-000844.md). Default
publication refuses these jobs; the project interpretation requires the
separate explicit opt-in in
[ADR-0112](decisions/0112-gate-unresolved-land-texture-output.md).

**Unknown / next step:** capture loaded texture pointer/fallback, grass-type
selection, and target save/file outcome for a bounded CELL; do not equate
the project zero-type result with a native empty cache document.

## 2026-09-12 - Native writer policy for NoGrass worldspaces

**Confirmed (offline):** eight nonempty primary-LAND jobs in both stock load
orders carry winning WRLD DATA bit 7; the project would encode 18,010 grass
instances / 579,696 bytes. Default publication now refuses them. See the
[NoGrass experiment](experiments/cgid-no-grass-worldspace-publication.md).

**Unknown / next step:** capture the chosen CELL's loaded WRLD flags and
LAND pointer, its own engine-generation and save-call path, and fresh final
leaf state for WhiterunWorld `skyrim.esm:01A27E`, paired with a native-positive
control. Do not infer the writer decision from the flag name or a neighbor
progress entry.

## 2026-09-12 - Native output for an exterior CELL without authored LAND

**Confirmed (bounded two-master audit):** 1,353 unambiguous ordinary exterior
CELL coordinates in NGIO's grid have no active authored LAND child. The
primary-LAND planner does not create a job for them. See the
[no-LAND experiment](experiments/cgid-no-land-cell-publication.md).
The five-master extension finds 20,529 such bounded, unambiguous coordinates
across 43 worldspaces. Neither count states that the native writer should
produce the same number of leaves.
The five-master group splits into 252 parentless, 307 with decoded
`UseLandData` set, and 19,970 with a parent but that flag clear. This helps
choose distinct native probes; it does not establish loaded LAND pointers.
Of those same five-master candidates, 10,540 carry the WRLD NoGrass flag
and 10,441 NoLandscape; 10,425 carry both. A clear NoGrass flag still does
not prove the writer runs or publishes a CGID.

**Unknown / next step:** observe loaded `cellLand` (including possible
inheritance), actual target evaluation, and per-leaf save/file behavior under
the exact native runtime. Keep this separate from LAND-present zero-type
CGIDs and progress-only bookkeeping.

## 2026-09-12 - NGIO progress does not identify native CGID writes

**Confirmed (pinned source):** one selected NGIO task can mark its whole
`uGrids` neighborhood done without calling each neighbor's own task. See
[ADR-0110](decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md).

**Unknown / next step:** observe target-cell evaluation and per-leaf native
save/file outcomes directly in the empty-cell and duplicate-LAND experiments.
Do not promote progress-only captures to per-cell publication evidence.

## 2026-09-12 - Active LAND among duplicate records is not established

**Confirmed (offline five-master preflight):** two pairs of winning Skyrim.esm
LAND records share their parent Tamriel CELL and CGID filename. One pair
encodes 46 instances versus a four-byte empty document; the compiler refuses
the complete generation run before writing. See the
[collision experiment](experiments/five-master-land-destination-collisions.md).
**Confirmed follow-up:** Dawnguard.esm overrides both affected CELL IDs and
supplies a new LAND in each override's child group. This establishes authoring
provenance, not the runtime `cellLand` selection.
The two unresolved one-file choices differ by 1,711 encoded bytes. A
one-per-destination corpus would also contain at least 45,094 proposed
four-byte empty leaves, whose native publication policy is separately unknown.

**Unknown / next step:** which LAND the native loaded CELL uses at those
coordinates. Obtain a repeatable loaded CELL-to-LAND association before
selecting a winner or publishing the five-master corpus. The current host's
native observer gate remains closed.

## 2026-09-12 - Host observer migration still needs F-284C and native evidence

**Confirmed (read-only):** installed systemd is now `261.3-1`; its public
helpers and bubblewrap match locally cached package members but not the
project's retained exact pins. The systemd archive's PKGBUILD hash matches a
pinned Arch packaging commit. The current user manager reports the new
version. See the [host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Confirmed follow-up:** the cached Bubblewrap archive's PKGBUILD hash matches
a pinned Arch recipe after the single `pkgrel=1` to `pkgrel=1.1` change. See
the [host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Confirmed follow-up:** a read-only `/proc/PID/exe` digest and inode check
authenticates the current user manager's executable file against the installed
and cached signed systemd `261.3-1` package. See the host audit.

**Confirmed follow-up:** the explicit compile-time current-host helper profile
passed the inert namespace CTest and a synthetic transport-only user-manager
proof. It collected all 12 transient units and launched no game. The former
pins remain the default. See the host audit and
[ADR-0109](decisions/0109-compile-time-f284b-host-helper-profiles.md).

**Unknown / next step:** the full F-284C staging/real-parent proof needs its
private source-map fixture and a separately reviewed exact input set. Seven
inspected current Steam/Proton inputs differ in size from the retained pins,
and gamescope is uninstalled. Native Proton/Wine lifecycle, loaded-code
attestation, and scene evidence are still separate gates. The production
`--launch` path remains closed.

## 2026-09-12 - Native scene distribution remains the principal gap

**Confirmed (bounded synthetic corpus):** 3,846 fixed and mixed-coordinate
capsules match an exact rational reference through the normalized provider in
all four host rounding modes (15,384 comparisons).
All scenes build and all queries have the expected class and body identity;
the portable suite passes 59/59 at that checkpoint. A later 770-case
four-triangle/three-body corpus also matches exact body sets in all four modes
(3,080 queries). The
[experiment](experiments/normalized-mixed-scene-provider-reference.md)
records single-triangle candidate and direct-filter counts; the
[multi-body experiment](experiments/normalized-multi-body-scene-reference.md)
records the new body-set distribution.

**Unknown / next step:** obtain native scene membership, transforms, collision
shape/margin behavior, and collector evidence before assigning frequency
weights to these synthetic classes or publishing collision-modified caches.
The current host's changed runtime-helper identities still require separate
review before native observation can resume.

## 2026-09-12 - Predicate timing still lacks scene frequency

**Confirmed (bounded synthetic witnesses):** retained thin crossing,
nonintegral tangent, one-ULP miss, and ordinary controls now have exact
reference classes and separate provider timings. The below-tangent miss has
zero candidates despite a direct filter certificate; three one-candidate
witnesses have an ambiguous direct filter. The suite passes 58/58.

**Unknown / next step at that checkpoint:** measure how often exact fallbacks
occur in a broader mixed-coordinate normalized scene using counters outside
the timed run. The subsequent one-triangle reference checks direct filter
outcomes but has no internal provider counters. A later
[multi-body debugger trace](experiments/normalized-multi-body-scene-reference.md)
now directly counts 1,175 or 1,176 exact fallbacks among 1,899 provider
classifications on its separate 770-case fixture. Native
scene distributions, membership, transforms, and collector behavior are still
unknown; no production collision-modified cache publication is supported by
these synthetic measurements.

## 2026-09-12 - What the additional scene timings do not establish

**Confirmed (bounded synthetic scene):** 1/4/16-layer workloads now separately
measure interior hits, triangle-bounds misses, and above/outside broad-phase
misses. The independent subset reference and 56 portable CTests passed at this
checkpoint; see the [timing experiment](experiments/normalized-collision-scene-timing.md).

**Unknown / next step at that checkpoint:** measure difficult thin-triangle
and mixed-coordinate predicates through the provider with separately measured
exact-fallback counts. Obtain native scene membership, transforms, and collector behavior
before estimating representative workload throughput or enabling production
collision-modified cache publication. The current host still needs reviewed
runtime-helper identities and fresh native evidence.

## 2026-09-07 - Exact normalized geometry; remaining native and performance work

**Confirmed:** exact normalized capsule and ray predicates repair the observed
crossing, tangency, endpoint, slab, fraction-rounding, and triangle-area
admission defects. Independent references pass 103,846 capsule cases and
506,560 ray policy comparisons; fixed provider tests cover newly admitted
mixed-scale geometry. See the [ray experiment](experiments/normalized-ray-exact-classification.md).

**Confirmed (bounded timing only):** a synthetic 2,048-triangle sloped tile
measured about 3.9 microseconds per ray and 7.2 microseconds per capsule query
through the provider. This is not a measured Skyrim workload; see the
[timing experiment](experiments/normalized-collision-scene-timing.md).

**Unknown / next step:** extend scene measurements to varied overlap density
and poorly conditioned triangles, and continue native scene-membership,
transform, and collector research before production collision-cache
publication. Published ray position and normal and capsule minimum-distance
diagnostics remain approximate. The new host also needs separately reviewed
runtime-helper identities and fresh runtime evidence before any native launch
gate can change.
The [host prerequisite audit](experiments/cachyos-runtime-prerequisite-audit.md)
records the three differing public tools and the staged follow-up experiment.

## 2026-09-01 - F-284C production-shaped sealed staging boundary

**Confirmed:** an explicitly opt-in native/test-linked proof authenticates 12
fixed private/artifact identities, transports them with the accepted 23
sealed descriptors through the local systemd manager and held bwrap, observes
the actual service cgroup, acquires the descriptor-broker lock, creates fresh
descriptor-rooted runtime/capture leaves under the exact private parents,
stages and re-verifies the fixed surface, and runs shared exact-prefix scan /
cleanup against one inert child. Two distinct exact units were collected with
`runtime_launched:false`, `staging_integration:true`, and
`retry_performed:false`; both fresh leaves were removed. Missing input and
the 35-slot malformed-map matrix refused before manager I/O. No private bytes
are stored in repository evidence.

**Unknown / residual:** this is not a production Proton/Wine prefix or a
runtime launch. Production runtime cgroup ownership, production prefix
cleanup beyond this inert shared boundary, loaded-code attestation, modlist
validation, private-input compatibility, other-manager behavior, and
production wiring remain unobserved. Gamescope and Proton are authenticated
but not staged or executed. Broad host `/usr`, `/bin`, `/lib*`, `/etc`,
Python, systemd, and bwrap surfaces are trusted read-only inputs, not sealed
or confidential. Gate 0 remains closed.

## Historical/superseded - 2026-08-31 - F-284B joined sealed lifecycle boundary

**Confirmed (explicit opt-in synthetic live evidence):** native sealed
snapshots cross the local user-manager boundary as 23 fixed descriptors,
including an authenticated held bwrap host-tool descriptor. The service
executes the existing sealed `f284b_fixture_lifecycle` inside bwrap and
reports deterministic role execution with `runtime_launched:false`; two normal
units plus fixed joined completion and output-holder timeout units were
admitted and exactly collected after output EOF and direct client reap. Inside
the joined lifecycle, a sealed scanner observes a synthetic process carrying
the fixed `/prefix/data/prefix` identities and a second scan proves zero
survivors. Public-tree mutation, hostile startup fixtures, high-FD, and
joined malformed-map cases were covered without markers or runtime access.
The fixed child-before-ready, stall-before-release, no-done, and
scanner-failure modes also cross the same 23-descriptor chain and typed-refuse
with bounded exact-child termination/reap and no FIFO residue. The parent
pre-opens all three FIFO endpoints before the child, uses held-descriptor I/O,
and gives the scanner no handshake descriptors; failure cleanup waits/reaps
only after exact-child exit/zombie state, so the unreaped direct child prevents
PID reuse before wait.

**Unknown / residual:** the synthetic `/prefix` scan/zero-survivor and exact
joined descendant cleanup do not establish production prefix ownership or
cgroup cleanup. This is not a sealed or confidential `/usr`, `/bin`,
`/lib*`, `/etc`, Python, systemd, or bwrap surface; those are trusted-host
execution inputs. It does not prove production runtime wiring, real cgroup or
prefix cleanup, runtime descendant handling, loaded-code attestation, other
user-manager portability, or private-input compatibility. Gate `0` remains
literal and no runtime or unrelated user unit was accessed.

## Historical/superseded - 2026-08-31 - F-284B live user-manager transport boundary

**Confirmed (opt-in synthetic live evidence):** the native test-linked proof
crosses this host's systemd `259.8-1.fc44` per-user manager boundary with a
unique transient `Type=exec` service. The manager opens the native-held
`/proc/<caller-pid>/fd/N` sources via `OpenFile=...:fixed-name:read-only` and
the service receives exactly 22 ordered `LISTEN_*` descriptors. The embedded
sealed verifier confirms the fixed name-set digest
`a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`, all
four seals, exact identities, clean environment, and
`runtime_launched=false`. Two unique repetitions reached deterministic
success and exact post-run unit `not-found` cleanup.
The test-only verifier also forks a short-lived child and an output-holding
child; bounded normal completion and timeout cleanup both leave no proof child
or output holder.

**Unknown / residual:** this is host-specific inert transport evidence, not a
general user-manager guarantee. Production lifecycle/helper wiring, runtime
cgroup/prefix cleanup, service behavior on other managers, runtime
descendants, loader/Proton/Wine/Gamescope/Skyrim behavior, private inputs, and
loaded bytes remain **Unknown**. The host `/usr`, `/bin`, `/lib*`, `/etc`,
`/usr/bin/systemd-run`, `/usr/bin/systemctl`, and Python surfaces are trusted
read-only execution inputs, not sealed project descriptors or a confidentiality
sandbox. The transport executable is opt-in and not a public launch bypass;
gate `0` remains literal. No runtime, Fluorine, private run root, or unrelated
user unit was accessed.

## Historical/superseded - 2026-08-31 - F-284B sealed fixture migration boundary

**Confirmed (offline/process-free):** the native test-only bwrap seam runs the
existing fixture lifecycle from authenticated sealed project mounts. Packet,
runner, descriptor I/O, fixture-safe root helper, fake child, normalizer
dependency, writers, and scanner/capture execute from fixed labels; observer,
cgroup, lifecycle, and LAND shells are sourced from fixed labels. Native
descriptor validation rejects missing, duplicate, swapped, size/hash,
unsealed, and unregistered maps before execution. Source/data-only and unsafe
roles are explicitly `validated-only` or refused.

**Unknown:** this does not wire the migrated roles into production lifecycle
or real launch. Manager/systemd transport, production cgroup/prefix cleanup,
runtime descendant behavior, loader/Proton/Wine/Gamescope/Skyrim behavior,
loaded bytes, and private-input compatibility remain unknown. Broad host
interpreter surfaces used by the inert namespace are read-only but not sealed
or confidential. The namespace seam is test-only; public native launch stays
gate `0`, and no runtime/private root was launched or inspected.

## Historical/superseded - 2026-08-31 F-284B Phase 2 process-free namespace boundary

**Confirmed:** the installed root-owned bwrap helper executes through an
authenticated descriptor in the test-linked native core. The inert namespace
and sealed verifier pass identity, read-only mount, private tmpfs, hostile
environment, descriptor-closure, mutation/replacement, substitution, and
bounded cleanup barriers; no project root or runtime path is exposed. The
`/usr`, `/bin`, `/lib`, `/lib64`, `/etc`, `/proc`, and `/dev` surfaces used to
run Python are broad trusted-host read-only surfaces, not sealed or a
confidentiality sandbox. The authenticated builder itself accepts only
`/sealed/<single-safe-name>` destinations; nested/traversal, host/runtime,
duplicate, and unsealed overlays are refused before command construction.

**Unknown:** the executor is intentionally test-only and verifies sealed
snapshots; it does not claim production helper/lifecycle migration. No
production runtime namespace wiring, user-systemd manager transport,
Proton/Wine/Gamescope compatibility, Skyrim process, loader activation, or
loaded bytes has been tested. The normal/forced descendant fixtures prove
EOF, direct-child reap, and empty proof process-group cleanup only; they are
not production cgroup/prefix cleanup evidence. Gate `0` remains literal.

## Historical/superseded - 2026-08-31 F-284B native clean bootstrap and sealed snapshots

**Confirmed (process-free):** the native bootstrap passes hostile-environment,
sealed-snapshot, digest/identity mutation, and namespace-command-shape tests.
Native bootstrap CTest is `1/1` and configured offline CTest is `52/52`; the
real-launch gate remains `0`.

**Unknown:** bwrap namespace execution, manager transport, Proton/Gamescope
compatibility, descendant cleanup, loader activation, and loaded bytes. The
native command builder has not been used to launch anything, and migration of
the existing helper chain to sealed snapshots is deferred to Phase 2.

## Historical/superseded - 2026-08-31 F-284B consolidated held-surface correction

**Confirmed (process-free):** held helper point-of-use authentication and
descriptor-relative staged-surface checks pass the focused `56/56` suite;
shared observer tests are `99/99` with one opt-in skip, synthetic-only broad
selection is `820/820` with six ordinary skips, and offline CTest is `51/51`.
The gate remains `0`; no runtime or user-systemd harness ran.

**Scope note:** the broad selection omitted
`tests.test_get_land_texture_static_ir`,
`tests.test_get_land_texture_zydis_ir`,
`tests.test_get_land_texture_pe_correspondence`, and
`tests.test_land_texture_selection_v7` because their discovery surface can
reach private-path LAND validation. It also omitted exactly the five fully
qualified prohibited live systemd test IDs listed in CHANGELOG. A prior broad
selection read a private versionlib path read-only and made no mutation; that
result is superseded.

**Unknown:** actual manager FD transport, Proton/Gamescope compatibility,
descendant cleanup, loader activation, and loaded Skyrim bytes remain unknown.
Older same-day F-284B validation counts below are historical and superseded.

## Historical/superseded - 2026-08-31 F-284B registered descriptor-I/O continuation

**Confirmed (offline/process-free):** the broker continuation now consumes
the authenticated descriptor-I/O FD already registered in `F284B_HELD_FDS`;
the focused broker regression is `34/34`, combined process-free coverage is
`187/187` with one opt-in real-scope skip, safe discovery is `880/880` with
15 skips, and offline CTest is `51/51`. Exactly five prohibited live
user-systemd RNAM tests were excluded. The launch gate remains `0`.

**Unknown:** live user-manager FD transport and lock continuation behavior,
Proton/wineserver reparenting, prefix cleanup, loader compatibility, and
loaded bytes remain unobserved. No runtime or user-systemd harness was run.

## Historical/superseded - 2026-08-31 F-284B descriptor-mode validation boundary

**Confirmed (offline/process-free):** repeated held-file validation is stable
because scanner helper hashes use bounded `pread`; both scanner helpers work
through the actual descriptor-mode shared scan on an inert temporary root. A
production-shaped `env -i` child sources the held lifecycle after public-leaf
replacement and proves sensitive-FD closure plus the Gamescope/Proton
keep-list. Focused F-284B is `33/33`, combined is `186/186` with one opt-in
real-scope skip, safe Python is `879/879` with 15 skips after excluding five
prohibited live RNAM tests, and offline CTest is `51/51`.

**Unknown:** no user-systemd/Proton/Wine/Gamescope/Skyrim process was started.
Descriptor transport across a live manager, reparented runtime descendants,
prefix cleanup, overlay compatibility, SKSE log production, and loaded bytes
remain unknown. The readonly launch gate remains `0`; independent review is
still required before any future one-shot run.

## Historical/superseded - 2026-08-31 F-284B final packet identity refresh

**Confirmed (process-free):** the settled 9720-byte manifest binds 19
components and 11 private inputs, including the descriptor broker, lifecycle
library, and shell runner identities. Focused F-284B/F-284/v8 is `43/43`, safe
discovery is `870/870` with 15 skips and five prohibited live tests excluded,
and offline CTest is `51/51`.

**Unknown:** these checks do not establish user-systemd re-exec, Proton/
wineserver reparenting, prefix cleanup, loader compatibility, or live loaded
bytes. The gate remains closed and no runtime/private root was launched or
modified.

## Historical/superseded - 2026-08-31 F-284B held-source repair boundary

**Confirmed (process-free):** observer scripts and future helper tools are
used through retained authenticated descriptors; the service-side runner
digest is bound to held packet/manifest output, and replacement tests refuse
before scope/roots. Descriptor-relative staging and the actual prefix scanner
accept held temporary roots and reject identity mutation.

**Unknown:** descriptor behavior across a live user-manager re-exec,
Proton/wineserver reparenting, and runtime overlay compatibility remain
untested. No runtime or user-systemd harness was launched; the gate remains
closed and no loaded-code result exists.

## 2026-08-31 - F-284 live loaded-code digest

**Confirmed:** the disk interval and target contract are fixed and the native
schema-8 probe has a bounded module/header/page/read/hash boundary. The
process-free runner has no retry and fake records are not native evidence.

**Confirmed (fake boundary):** all five fake modes run through the complete
process-free runner but emit only a distinct schema-1 fake record (or none for
the missing mode), plus typed lifecycle files. Production validation and
publication refuse every enumerated fake artifact and create no native
terminal/envelope. This does not provide any live-byte evidence.

**Unknown:** the actual loaded 349-byte digest, whether the loader has a
descriptor-compatible executable overlay, and whether the loaded module is
the authenticated stock image remain unobserved. The native probe does not
claim a disk-image identity merely from the RVA.

**Next bounded question:** first integrate and independently review the
schema-8 cgroup plus dedicated-prefix scanner/cleanup boundary; only then may
one `loaded-code-01` attestation be considered. It must publish only the
digest/result pair. Do not repeat blindly, infer selector semantics, or run
this milestone's command now.

The runner's canonical stock-image/plugin identity checks and native
`MEM_IMAGE` allocation-base checks are **Confirmed** offline. Whether the
descriptor-rooted overlay, Proton/Gamescope invocation, and page protections
work under a real loader remains **Unknown**. The schema-8 nominal `--launch`
is explicitly closed until the reviewed cgroup/prefix ownership boundary is
integrated; its current process-group draft cannot provide runtime survivor
evidence.

The plugin file's exact post-build digest is **Unknown** until the pinned
Windows build; it is intentionally authenticated by the runner and recorded
in the envelope rather than embedded in the plugin's own native terminal.
Whether the private log path is populated by the loader and whether the
staged Address Library is sufficient remain **Unknown**.

## Historical/superseded - 2026-08-31 F-284B launch-readiness boundary

**Confirmed (process-free):** the F-284B packet binds the exact dependency
identity set and declares the reviewed cgroup plus dedicated-prefix/pidfd
ownership protocol, while its shell gate refuses before root or child creation.
The old Python process-group real path is closed.

**Confirmed (process-free correction):** the old Python process-group launch
symbols are removed. The future shell path rejects noncanonical or symlinked
source paths, helper-path drift, supplied hashes that differ from the fixed
manifest, wrong owner classes, and wrong shell modes before creating roots;
the same packet is revalidated after the cgroup boundary. The review token is
carried as a bounded internal argv value across `env -i`, not inherited from
the environment. These are admission checks, not runtime evidence.

**Confirmed (process-free post-capture finalization):** setup refusal,
missing/invalid native logs, and publication failures now use one guarded,
descriptor-rooted fallback after exactly-once measured cleanup. No durable
native terminal yields malformed runner plus malformed lifecycle evidence; a
durable native terminal with a later envelope/publication failure yields only
the typed runner failure and no lifecycle. This proves publication ordering
and failure classification only; it does not establish runtime compatibility.
Focused F-284B/F-284/v8 coverage is `43/43`; safe discovery is `868/868` with
16 skips and five prohibited user-systemd/real-scope tests excluded.

**Unknown:** the packet does not establish that user-systemd can bootstrap the
future transient service, that cgroup membership survives Proton/wineserver
reparenting, that prefix census/cleanup can prove zero survivors, or that the
descriptor-rooted overlay and dependency set will load Skyrim/SKSE. No live
loaded-code digest or runtime log is produced. Independent review and explicit
one-shot enablement remain required; no retry or run-03 is justified.

## 2026-08-31 - F-283 PE-to-loaded correspondence boundary

**Confirmed:** the authenticated target RVA is raw-backed by one PE section;
preferred-base ordinary section mapping preserves the exact 349-byte digest,
and no x64 base-relocation patch span intersects it. The bounded inventory of
import, base-relocation, load-config, IAT, and delay-import directories also
finds no target overlap. The conclusion is limited to section mapping and
base relocations.

**Unknown:** live loaded bytes, whether the discrepancy reflects an
on-disk/loaded representation gap, DRM/packing/transformation, Address
Library/runtime correspondence, or another loader/self-modification path.
The retained run evidence contains no qualifying loaded-module/RVA byte
attestation. No claim is made about general PE loader writes or Skyrim
runtime behavior.

**Next bounded question:** after independent review, can one minimal,
authenticated loaded-code byte attestation bind module identity, target RVA,
and interval digest? No runtime, run-03, or production integration is
authorized by the F-283 result; selection remains `not-admitted`.

## 2026-08-31 - F-282A representation correspondence boundary

**Confirmed:** the production descriptor helper hashes the actual sealed
349-byte payload before decoding; canonical digest assertions cannot bind
noncanonical bytes. Real Zydis analysis remains `decode-failed` at offset `4`
with zero semantic facts. The authenticated on-disk interval is not a valid
contiguous x64 function body at that offset.

**Unknown:** whether this is an on-disk/loaded-code representation gap,
DRM/packing/transformation, or unresolved Address Library meaning. The
correspondence audit is not started and must await independent review. No
runtime, run-03, or production integration is authorized by this evidence.

## 2026-08-31 - F-282 initial Zydis recovery boundary (superseded by F-282A)

**Confirmed:** authenticated Zydis 4.1.1 decoding of the exact 349-byte
GetLandTexture interval fails at offset `4` with `decode-failed`. No CFG,
instruction ownership, direct helper target, or terminal is admitted. The
sealed descriptor and helper identity are checked before and after the bounded
child boundary; production integration is false.

**Unknown:** any loaded-code correspondence, subsequent reachable control
flow, direct helper roles, object field ownership, coordinate and neighbor
transforms, interpolation/weighting/ties, anonymous texture content, and
general LAND selection behavior. No runtime, run-03, or approximate selector
is authorized by this result.

**Next bounded question:** after independent review, can a bounded
on-disk-to-loaded-code correspondence audit explain the authenticated
interval's non-contiguous x64 representation without weakening immutable-input,
output, or privacy boundaries? Only then should CFG/helper ranking proceed.

## 2026-08-31 - F-281A static GetLandTexture boundary

**Confirmed:** the exact AE `1.6.1170.0` function interval and its Address
Library/PE/ABI provenance are authenticated by the bounded analyzer and
validator, including the exact `/usr/bin/objdump` identity and sealed-memfd
decoder input boundary. The supplied
target listing reports an undecodable instruction before CFG analysis, so no
semantic branch or call target is admitted. Production integration is false.

**Unknown:** the target's actual decoded instructions/control flow, object
field ownership, coordinate transform, neighbor lookup, interpolation,
weighting, tie behavior, anonymous nested texture content/source, and general
modlist semantics. `other-content` from the prior v7 run remains only a
bounded provenance result and is unrelated to this static refusal.

**Next bounded question:** can a newly reviewed instruction decoder recover
boundaries for this exact authenticated window? Until that evidence exists,
the evaluator must refuse and no helper, run-03, or runtime experiment is
justified.

The process-free static tests pass `21/21`; the safe Python discovery pass is
`814/814` with 11 skips (only prohibited user-systemd harnesses were
disabled). This changes no native artifact or runtime evidence.

## 2026-08-31 - F-280 run-02 bounded refusal

**Confirmed (retained private evidence):** one reviewed `run-02` command
exited `1` after `25.479` seconds with no retry. The probe reached its exact
active/admitted gate and emitted schema-7 refusal at case 2/point 2 with zero
observations: nested pointer `other`, nested ID `zero-form-id`, nested source
`no-or-empty-source`, content `other-content`, failure
`unexpected-texture-provenance-anonymous-content-other-refused`. Raw,
setup, Proton, and empty Gamescope file identities are recorded in the
F-280 changelog; no relevant survivor was observed and no private bytes are
tracked.

**Confirmed (offline):** production raw validation accepts only the exact
bounded v7 spdlog framing and now validates the retained raw read-only. The
JSON-only parser mode is explicit test-only input. This closes the final
inexpensive TX00 content-provenance route for this fixture under the bounded
classifier. Complete LF/CRLF records require a final LF; JSON-only input is
limited to explicit terminal/validate-only parser tests, and ordinary
`--finalize` cannot enable it or publish native evidence from synthetic JSON.
Focused v7 tests pass `24/24`; the combined v6/v7 parser regression passes
`35/35`; native offline CTest remains `48/48`. The safe Python suite passed
`771/771` with seven skips; only the prohibited user-systemd harness tests
were excluded.

**Unknown:** `other-content` does not reveal anonymous content bytes/source,
DDS loading state, or general `GetLandTexture` weighting, interpolation, tie,
or modlist behavior. No run-03 repetition is recommended without a new
hypothesis. The next milestone is function-level reconstruction with a newly
reviewed bounded experiment.

## 2026-08-31 - F-279 descriptor-rooted child and finalizer repair

**Confirmed (offline only):** after fresh-root authentication, v7's child,
cleanup, log, and publication paths are rooted at held supervisor FDs. Public
leaf swaps fail closed in process-free staging/child/publication hooks. The
finalizer has distinct rc values for complete (`0`), validated native refusal
(`1`), terminal integrity failure (`2`), envelope integrity failure (`3`),
and fallback-outcome publication failure (`4`); lifecycle is never emitted
for integrity failures. The descriptor activation validator's exact lexical
same-anchor gate and the fallback rc-4 mapping are covered by 23 focused v7
tests and 792 full Python tests (seven skips).

**Unknown:** descriptor-rooted compatibility with Proton/Gamescope/Skyrim has
not been runtime-tested. Data resolution, Plugins.txt activation, TX00/DDS
loading, native terminal/content output, and sampler behavior remain Unknown.
No new run or retry is authorized by this entry; independent review remains
required.

## 2026-08-31 - F-278 role-bound publication repair

**Confirmed (offline only):** v7 now requires the selected-role root shape and
one identical basename for fresh capture/runtime roots. It retains the child
identity established through the authenticated parent descriptor and refuses
replacement before staging or launch. Descriptor-relative, owner-only,
terminal-first writers reject path replacement, collisions, and identity
mismatches; the normalizer's pathname-only output is also explicit
`--path-only-test` surface only. The bounded Bash create/hold sequence is not claimed to be
kernel-atomic against an adversarial scheduler.

**Unknown:** no runtime evidence was collected by this repair. Proton/Steam/
Wine/Gamescope invocation, overlay/Data resolution, Plugins.txt activation,
TX00/DDS acceptance, native content output, and production sampler behavior
remain Unknown. The retained one-shot run is unchanged; no retry is authorized.

## 2026-08-31 - F-277 one-shot v7 aftermath

**Confirmed:** the only authorized v7 run exited `1` after `8.87` seconds,
without retry, and produced setup metadata plus Proton/Gamescope files but no
native raw log, terminal, or lifecycle. The Proton log has no game/loader
command, and no matching survivor remains.

**Confirmed (offline):** the old v7 XDG omission and early-failure publication
gap are repaired. A bounded owner-only XDG value is projected exactly as in
v2-v6; typed runner failure evidence is terminal-first and includes child exit,
stage, cleanup, retention, survivor, and no-retry facts.

**Inference:** XDG omission may explain the early exit, but causality remains
unproven. **Unknown:** TX00/DDS loadability, Skyrim activation, native terminal
production, content preservation, and selection semantics. One future run
requires a fresh independent review and explicit authorization; no retry is
authorized by this entry.

**Confirmed (process-free follow-up):** the real poll status path now uses the
captured launcher identity and exact wait helper; stale status cannot leak from
registry/profile setup. **Unknown:** the repaired status path has not been
exercised with a new Skyrim/Proton runtime, and therefore does not change the
runtime Unknowns above.

## 2026-08-31 - F-276 shared lock/telemetry boundary

**Confirmed (process-free):** v7 shares the frozen v2/v6 runtime-private lock
and authenticates setup telemetry through the held capture descriptor.

**Unknown:** no real child was launched. Runtime lock behavior under Proton,
registry acceptance, plugin activation, TX00/DDS loadability, native terminal
output, and runtime survivor behavior remain unobserved.

## 2026-08-31 - F-275 v7 real-child boundary (process-free)

**Confirmed (process-free):** v7 authenticates the exact contract-derived
environment, private overlay loader/Data binding, dedicated Plugins.txt,
Gamescope/headless launcher, and shared bounded owned-prefix cleanup. Fake
descendant/timeout tests produce observed survivor evidence without touching
unrelated lookalikes.

**Unknown:** no real child was launched. Proton/Skyrim acceptance, actual
plugin activation, TX00/DDS loading, native terminal output, content
preservation, and runtime survivor behavior remain unknown. Another independent
review and explicit authorization are required for one future run.

## 2026-08-31 - F-274 v7 lifecycle boundary

**Confirmed (fake path only):** the earlier v7 runner exercised complete,
refusal, and malformed terminal finalization with a project-owned fake child.
Its real invocation, overlay activation, and owned-survivor lifecycle were not
implemented at that checkpoint.

**Unknown:** whether the real Skyrim/Proton environment accepts the synthetic
TXST/TX00/DDS records, preserves slot-0 content, or produces any useful
selection provenance. The lifecycle proof does not answer those runtime
questions and no retry is authorized.

## 2026-08-31 - F-273 v7 content-fingerprint boundary

**Confirmed (offline only):** v7 can generate, parse, authenticate, and stage
three project-owned 4x4 BC1/DXT1 DDS files and a v5-derived ESP containing
three exact TX00 paths. The native admission and normalizer are closed and
privacy-safe. No runtime was launched.

**Unknown:** whether Skyrim accepts the synthetic DDS/TXST records, whether
the returned anonymous nested texture set preserves slot-0 content, and
whether any content match correlates with `GetLandTexture` selection. A match
would remain provenance only. One future v7 run requires independent review;
the review-only launch gate must not be bypassed or retried.

## 2026-08-29 - F-272 retained v6 refusal-publication closeout

**Confirmed (retained runtime):** exactly one v6 `run-01` reached the nested
provenance diagnostic at case/point `2/2` and refused with zero observations.
The bounded raw log SHA-256 is
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; the
bounded Proton log SHA-256 is
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
The categories were pointer `other`, nested ID `zero-form-id`, and nested
source `no-or-empty-source`. No retry occurred; cleanup/retention were clean.

**Confirmed:** controlled nested TXST pointer/reference and fixture-source
provenance did not survive for this returned anonymous object in this fixture
and run. This does not establish cloning, synthesis, content values/assets,
or the engine selection rule, which remain **Unknown**.

**Confirmed (offline repair):** the v6 finalizer now has a terminal-first,
dedicated strict refusal-envelope path. Valid nested diagnostic refusals are
published as individually owner-exclusive typed artifacts and retain zero
observations with a failed nonzero body. Generic or malformed refusals remain
unpublishable and are classified `native-log-refused`; complete observation
handling remains unchanged. Individual file publication is atomic/exclusive,
not a claimed multi-file transaction.

**Historical design boundary (superseded by F-273):** before implementation,
pinned xEdit/Mutagen/CommonLib schemas exposed TXST texture slots and LTEX
TNAM but did not prove that a missing-path project-owned TXST loads into an
anonymous runtime object or that content remains observable. F-273 now
implements the bounded synthetic TX00 experiment offline; runtime loadability
and content preservation remain **Unknown**. Any future match would establish
only nested TXST-content provenance, not pointer/FormID identity or selection.

## 2026-08-29 - F-272 v6 nested texture-set provenance

**Confirmed (retained runtime):** the v0.3.74 v5 run reached admission and
failed closed at case/point `2/2` with
`unexpected-texture-provenance-anonymous-texture-set-refused`, zero
observations, and no surviving process. The bounded raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; the
bounded Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.

Direct SNAM-copy and direct controlled TXST-pointer hypotheses are rejected
for the retained fixtures/runs. The nested texture-set's actual source,
identity, and whether it reflects engine cloning or synthesis remain
**Unknown**; LAND selection semantics remain **Unknown**.

**Confirmed (offline design):** v0.3.75 schema-6 v6 records only closed
pointer/ID/source categories and enforces the pointer-to-matching-ID/fixture-
source invariant. This is provenance evidence only and cannot become a
production sampler result. The single retained v6 run and offline finalization
repair are recorded above; no additional v6 retry is authorized.

## 2026-08-28 - F-271 v5 texture-set provenance

**Confirmed:** v0.3.73 v4 refused an anonymous scalar mismatch before publishing
observations. Pinned format/layout evidence supports a minimal asset-free TXST
with optional path fields and LTEX TNAM links; v5 preserves all LAND bytes.

**Confirmed (retained run):** one authorized v5 `run-01` reached v5 admission
and failed closed at case/point `2/2` with
`unexpected-texture-provenance-anonymous-texture-set-refused` and zero
observations. The returned object was zero-FormID/no-source, had a non-null
textureSet pointer, and did not uniquely match a controlled fixture TXST
pointer. The direct SNAM-copy and direct TXST-pointer hypotheses are rejected
for these fixtures/runs. The retained capture is
`captures/private/land-v5-run-01-20260829T043047Z`; its raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d` and its
NativeRunOutcome SHA-256 is
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`.

**Unknown:** the nested texture-set FormID/source relation, whether the object
is a runtime clone or another engine-owned value, and the general
`GetLandTexture` selection rule. The run does not prove a zero scalar or any
asset identity. No run-02 or run-03 was performed.

**Implemented (offline):** the v0.3.75 v6 diagnostic reuses the frozen v5
fixture and classifies only the returned nested `textureSet` through closed
FormID, source, and pointer categories. It preserves no-retry and
zero-observation refusal semantics, never emits raw identities, and does not
mutate the LAND. A controlled nested relation would support only
record-reference provenance; none of these outcomes alone establishes engine
selection. See the [v6 experiment](experiments/land-texture-selection-v6-nested-provenance.md).

## 2026-08-28 - F-270 v4 scalar fingerprint

**Confirmed:** the reviewed v0.3.72 run reached v3 admission and `PointReady`,
then returned a non-null zero-FormID/no-source texture in the definition array
and refused with zero published observations. The v4 offline differential adds
only schema-supported LTEX SNAM scalar fingerprints (`17/34/51`) and preserves
all v3 LAND/CELL bytes.

**Hypothesis:** if the engine returned an anonymous runtime clone whose public
scalar matches exactly one K record, v4 can label that result
`anonymous-fingerprint`. This would identify only bounded scalar provenance;
it would not establish pointer identity, FormID identity, or the general LAND
selection algorithm.

**Unknown:** no v4 runtime has been launched. Whether the returned object is a
clone, how the engine chose it, and whether the scalar survives runtime loading
remain unobserved. Independent review must authorize exactly one v4
diagnostic `run-01`; no runtime was launched during implementation.

## 2026-08-28 - F-269 unexpected LAND texture provenance

**Confirmed:** the retained v0.3.71 v3 run passed all fixture admission and
loaded-data gates, then returned a non-null pointer not equal to K0/K1/K2 and
failed closed before recording an observation. **Inference:** the v2/v3 ID
differential remains a plausible explanation for the earlier v2 lookup
absence, but it does not explain this pointer result directly.

**Unknown:** the pointer's FormID relation, source-file relation, membership in
the current LAND definition/layer arrays, and the engine branch that selected
it have not been observed in a privacy-safe terminal. The v0.3.72 diagnostic
records those bounded categories and aggregate masks/counts in one distinct
provenance run. It does not claim a semantic LAND result or mutate the LAND.
Independent review must authorize exactly one new sanitized provenance
`run-01`; no runtime was launched during this implementation.

## 2026-08-28 - F-268 v3 ID differential

**Confirmed:** the retained v0.3.70 run's v2 WRLD lookup at local ID `0x000001`
returned null with a typed zero-observation refusal. **Unknown:** why the
engine omitted it. **Hypothesis:** moving only project-owned new-record IDs to
WRLD `0x000800` and LTEX `0x000801`/`0x000802`/`0x000803` may change lookup.
The v3 fixture is offline evidence only; runtime acceptance and all LAND
selection results remain unknown. One independently reviewed v3 run-01 is
required; no run was launched here.

## 2026-08-28 - F-267 worldspace refusal sub-branch

**Confirmed:** the reviewed v0.3.69 run reached the LAND lifecycle/main-menu
wait and failed closed with `fixture-worldspace-refused` and zero observations.
The new v0.3.70 artifact has a diagnostic resolver that will distinguish
lookup absence, wrong runtime type, local-ID mismatch, first-source ownership,
and additional-source/override presence without exposing runtime identities.

**Unknown:** the current evidence cannot distinguish those cases. Pinned
CommonLib, xEdit, and Mutagen sources establish lookup/type and WRLD schema
differences but do not establish which condition Skyrim rejected. In
particular, local ID `0x000001`, the optional/required NAMA difference, and the
minimal WRLD payload remain unproven runtime causes. No fixture change or live
rerun is authorized until independent review.

## 2026-08-28 - F-267 run-01 rerun prefix-initialization refusal

**Confirmed:** the fresh authorized rerun failed closed before Skyrim with
typed child status `3`; cleanup succeeded and exact process/unit census was
empty. The private Proton log includes headless-window/RPC startup failures.

**Unknown:** whether status `3` is solely the selected Proton/Wine headless
startup result or reflects another profile-boundary condition. No native LAND
evidence exists. The retained fresh runtime and the original failed run-01
runtime must not be deleted or rerun without a deterministic offline probe.

## 2026-08-28 - F-267 run-01 prelaunch refusal

**Confirmed:** the single authorized run reached only private Proton prefix
initialization/profile attestation and failed closed with typed
`child-status-unavailable`; no native LAND evidence was accepted. The
diagnostic-FD loss across the hermetic `env -i` boundary was reproduced from
source and covered by an offline test; the helper repair has not yet been
exercised by a second runtime run.

**Unknown:** the retained `cleanup-signal` / `signal-failed` artifact does not
distinguish an already-exiting exact-prefix identity race from another
pidfd/cgroup revalidation failure. The private runtime is intentionally
retained for bounded diagnosis. Skyrim acceptance, fixture activation,
terminal behavior, and LAND selection remain unobserved.

## 2026-08-28 - F-267 evidence/publication split and scope hardening

**Confirmed:** offline validation/publication failure classes are distinct;
private-root and lock identity gates reject writable/foreign synthetic inputs;
the transient scope strips hostile BASH_ENV, Python, and LD_* values. **Unknown:**
these controls have not been exercised around a live Skyrim/Proton process.

## 2026-08-28 - F-267 authenticated hash-chain propagation

**Confirmed:** active offline authentication pins were updated bottom-up after
the typed-outcome writer change, and full discovery passes **698 tests** with
**7 skipped**. **Unknown:** no runtime was launched and no native behavior is
  inferred from this source-chain repair.

## 2026-08-28 - F-267 typed native-outcome integration repair

**Confirmed:** F-267 admission/staged-surface and post-launch log,
normalization, and publication failures map to writer-accepted bounded
reasons, including lifecycle EXIT publication. Existing collision stage/reason
combinations remain constrained. **Unknown:** no runtime was launched, so
these transitions have not been observed around a real Skyrim process or
cleanup race.

## 2026-08-28 - F-267 launch admission regression repair

**Confirmed:** the process-free launch-admission boundary cannot inherit a
prefix scanner selection and does not create a runtime or invoke cgroup,
prefix, Proton, Wine, Gamescope, or Skyrim setup. **Unknown:** this test does
not exercise shared cleanup traps, prefix initialization, or runtime process
behavior; those remain pending independent launch authorization.

## 2026-08-28 - F-267 runner launch-readiness, no native execution

**Confirmed:** the dedicated LAND runner now has process-free identity
preflight and direct-overlay stage-only paths, exact one-role admission,
exclusive generated-ESP/DLL/activation writes, and typed complete/refused
terminal detection. The native path is explicit `--launch` and uses the
reviewed scoped lifecycle/cleanup helpers.

Launch preparation also serializes roles with one owner-only private lock,
rehashes the complete source/profile input set around staging and cleanup,
and restricts stage-only output to canonical owner-only
`runtime/private/land-v2-*` overlays. These are offline controls, not runtime
evidence. The future launch path rejects identity/path overrides, builds
hermetic `env -i` child environments, and revalidates the staged launch
surface; these checks do not establish an atomic pathname-to-exec guarantee
against every same-UID race.

**Unknown/refused:** no runtime was launched in this phase. The runner has no
runtime evidence for whether Skyrim honors the staged `Plugins.txt`, accepts
the synthetic ESP, resolves runtime FormIDs, reaches the expected cells, or
returns any particular `GetLandTexture` result. Cleanup, timeout behavior,
native refusal logs, and post-cleanup normalization remain unobserved until
independent review authorizes the first run. No modlist or normal Steam prefix
state was inspected.

## 2026-08-28 - V2 native probe and no-launch staging gate

**Confirmed:** the exact v2 probe is separately opt-in, passes the global
actual module-version gate for `1.6.1170.0`, identity-bound, main
thread/task scheduled, finite, and all-or-nothing. At `kDataLoaded` it queues
a lifecycle-await task that checks `UI::IsMenuOpen`, covering an already-open
menu; duplicate callbacks are idempotent and missing readiness ends in typed
task-budget refusal. Its offline normalizer extracts exact events from mixed
SKSE text/JSON logs, discarding unrelated lines while refusing malformed
probe-looking content. The analyzer accepts only complete exact v2 rows and distinguishes native-held
evidence from offline analyzer input. The offline runner can preflight and
stage the synthetic ESP plus an explicitly hashed DLL with exclusive
transactional writes into a pre-created direct `Data/` overlay (`Data/<ESP>`
and `Data/SKSE/Plugins/GrassOracle.dll`) with no launch. The native probe's
artifact hash environment values are caller assertions; it cannot read and
cryptographically verify loaded ESP bytes. External stage hashing supplies
that byte binding, while runtime admission checks only loaded plugin
structure and ownership.

**Unknown/refused:** no native probe was executed. Skyrim acceptance, native
FormID resolution/mapping, plugin override handling, `CenterOnCell` readiness,
CELL/LAND attachment, boundary ownership, missing/null behavior, and
`TES::GetLandTexture` selection semantics remain Unknown. The analyzer's
stable/ordered labels are observations only and do not establish a rule. No
runtime log, modlist, game/profile tree, proprietary asset, or private capture
was read in this milestone.

**Remaining gate:** review and explicitly authorize one isolated first run
with a dedicated overlay, exact built GrassOracle DLL hash, the three closed
roles, private result mapping, and post-run normalization. The probe does not
auto-exit Skyrim; launch/termination/cleanup ownership remains with that
future reviewed runner.

## 2026-08-28 - V2 LAND staging candidate versus native validity

**Confirmed:** the versioned v2 contract/generator emits a deterministic
120,978-byte parser-backed candidate with unique exterior CELL identities,
canonical WRLD block/sub-block/CELL-child grouping, explicit nullable BTXT and
ATXT fields, exact VTXT declarations, flat LAND geometry arrays, and translated
query points. V2 omits VTEX so no VTEX-as-GetLandTexture assumption remains.
Existing pinned xEdit/Mutagen format descriptions justify these serialized
fields only; they do not establish native selection semantics.
V2's parser validation additionally requires complete 289-position alpha
coverage for full/tie cases and decodes flat VNML as signed `[0,0,127]`;
these remain structural facts, not engine-selection evidence.

**Historical:** v1 remains immutable and reproducible as parser-only evidence;
v2 supersedes only its staging suitability. V1's VTEX-only null carrier and
duplicate CELL coordinates are not used by v2.

**Unknown/refused:** Skyrim acceptance/execution, GetLandTexture coordinate,
quadrant, alpha, tie, duplicate, null/base, neighbor, and runtime FormID
semantics remain Unknown. V2 is not native-valid or stage-ready. The next
smallest gate is explicit authorization for a separately reviewed native
emitter and private runtime FormID-to-label mapping; no emitter, runtime,
modlist, private capture, sampler, or publication path exists here.

## 2026-08-28 - LAND parser fixture versus native validity

**Confirmed:** the F-264 generator emits a deterministic, bounded,
project-authored uncompressed TES4 byte fixture bound to the accepted F-263
manifest digest. The repository's scanner and LAND/CELL/WRLD/LTEX decoders
round-trip exact ownership, coordinates, alpha positions/values, null/base
references, serialized order, duplicate declarations, and the missing-LAND
case. This confirms only offline parser behavior.

**Unknown/refused:** whether Skyrim accepts or executes the synthetic plugin,
how `TES::GetLandTexture` selects coordinates/quadrants/layers, how the engine
handles duplicate BTXT/ATXT/VTXT or duplicate CELL coordinates, and how
runtime FormIDs map to K0/K1/K2/null. No native staging, emitter, runtime,
private capture, compiler sampler, or publication path is authorized.
The F-263 `texture_reference` field is currently carried only as a parser
structural VTEX field (null case: VTEX=0 with BTXT=K0); the manifest does not
establish that VTEX is the native selection source. A new manifest revision is
required to make a native null/base field mapping testable.

## 2026-08-28 - LAND texture-selection semantics

**Confirmed:** the pinned NGIO source requests center-only or ordered
center/`+X`/`-X`/`+Y`/`-Y` samples according to width and compares configured
runtime FormIDs, while CommonLib only supplies a declaration/relocation
wrapper. The new project fixture and analyzer are offline-only and make no
native result assertion.

**Inference:** paired synthetic boundary, tie, alpha, duplicate, null, and
neighbor cases can distinguish candidate policies if a future authorized
observation is complete and stable.

**Unknown/refused:** GetLandTexture coordinate/quadrant/interpolation/tie/
base/null/neighbor semantics, alpha-grid ownership, duplicate record behavior,
runtime FormID mapping, native emitter/staging, and any compiler LAND sampler
or publication behavior. No runtime or private input was accessed.

## 2026-08-28 - Load-order-bound FormID list boundary

**Confirmed:** the project binder requires explicit plugin headers, a resolver,
and a live winning-record snapshot. It owns deterministic exact `FormKey`
lists for ignored bases/grass and cliffs, and preserves an empty texture list
as no-sampling even when texture width is nonzero.

**Inference:** canonical origin-key binding is the safest offline identity for
the typed query consumers; it is not a claim that NGIO's runtime-ID cache or
unordered callback sequence has the same identity/order behavior.

**Unknown/refused:** native `CachedFormList` warning/drop details as an output
contract, runtime-ID collision behavior, native filter timing, list
multiplicity/order, type coercion, load-order membership beyond the explicit
snapshot, landscape texture sampling, Havok/native scene equivalence, and
production collision-CGID publication.

## 2026-08-28 - Endpoint-authoritative capsule repair review

**Confirmed:** the pinned NGIO-NG source uses `hkpScale=0.0142875f`, places
the phantom at the scaled lower endpoint, and gives mode-one capsules local
height `end-start` (`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:279-305`). Its `abs(oldRadius-radius)>1.0f` gate can
leave cached height/box extents stale (`src/RaycastHelper.cpp:325-335`), and
its pair collector root-filters, appends accepted pairs, sets `earlyOut`,
selects the first returned body, and ORs cliffs (`src/RaycastHelper.cpp:89-131,437-452`).

**Confirmed:** the offline mode-one provider treats endpoints as authoritative
and keeps `verticalSpan` as redundant finite request metadata. Its static
segment/triangle overlap, inclusive tangency, dedup/order, and pair-only
semantics are project-normalized tests, not native behavior.

**Unknown/refused:** Havok tangency epsilon, welding/backface behavior,
simple-phantom order, callback multiplicity, early-out polling, native
filtering timing, CELL membership/order, hkpScale/raw-shape-cache equivalence,
native scene equivalence, and collision-CGID publication remain Unknown or
refused. No arbitrary tolerance is promoted to close these gaps.

## 2026-08-28 - Capsule phantom remains project-normalized

**Confirmed:** normalized segment/triangle distance, inclusive tangency,
BVH AABB pruning, stable body dedup/order, and pair-only hit validation are
project code and synthetic-test facts. The canonical effective-mode-one
fixture reaches deterministic placement and in-memory assembly while keeping
publication false.

**Unknown/refused:** Havok narrowphase/tolerance and collector order, native
scene membership/transforms, native phantom/cache behavior, and production
collision-CGID publication. The normalized overlap kernel must not be called
Havok-equivalent until controlled evidence establishes those semantics.

## 2026-08-28 - Explicit NGIO collision-config boundary

**Confirmed:** the strict project parser and explicit-file loader model the
pinned collision settings and report the source mode-assignment defect. The
CLI admits only the strict effective mode-one project-normalized capsule
subset, and refuses cliffs, form lists, texture width, shape width,
disabled-ray behavior, or another unsupported semantic.

**Unknown/refused:** complete SimpleIni syntax/case/duplicate/comment
behavior, form-list FormID resolution, installed NGIO effective behavior,
capsule/box/Havok/native collision queries, and collision CGID publication.
The normalized mode-one success is project code only; native mode behavior,
legacy declared/effective mismatch repair, and production publication remain
refused. Manual explicit legacy settings remain a separate admitted CLI path.

## 2026-08-26 - Serialized capsule target relation boundary

**Confirmed (offline):** the pinned Nifly model separates a nullable
`NiAVObject` collision target pointer from the rigid-body child reference.
Across 48 repository-local stock sole-owner capsule assets, all 48 target the
selected owner; null and other-AV categories are both zero. Synthetic parser
fixtures still prove null acceptance and fail-closed different-target refusal.

**Unknown/refused:** this serialized back-reference does not establish native
ownership, runtime attachment, body association, scene membership, filtering,
or collision/query equivalence. Malformed target pointers are refused by the
low-level parser before the capsule-chain diagnostic and are not reinterpreted
as ownership evidence. General transform conversion and production/CGID
integration remain refused.

## 2026-08-26 - Nested capsule composition boundary

**Confirmed (offline):** only exact signed-permutation SO(3) owner-path
elements with positive-zero translations and +1 scales are composed through
the project-normalized binary64 parent*local seam. Two parser-backed nested
paths reach exact identity and positive-Z quarter-turn placement candidates.
The preceding pre-target-owner boundary reported aggregate-only schema 9;
the current target-owner contract is the explicit schema 11 boundary.

**Unknown/refused:** owner translation and scale effects, general matrices,
native Skyrim/Havok body attachment/composition, scene membership, filters,
materials, query semantics, provider behavior, and CGID equivalence. No
runtime, modlist, private capture, or production wiring was used.

## 2026-08-26 - Schema-25 review-repair boundary

**Confirmed (offline/held validation):** schema-25 analyzer repetition
agreement and native-envelope provenance gates are covered by adversarial
tests. Compact records are accepted only by the explicit offline summarizer
default; held experimental and control paths require the native envelope and
reject absent, partial, or mixed representations.

**Unknown:** these repairs do not establish native branch selection, runtime
quaternion/motion agreement, converter operation order, ownership/composition,
provider/collision/CGID behavior, or production equivalence. No runtime was
launched and no private/proprietary capture was used.

## 2026-08-26 - Schema-25 source chain completed; native result pending

**Confirmed:** schema 25 now has an independent native envelope, exact
branch/role/matrix contract, held reader/validator, and fail-closed private
derivative writer. The runner has one mutually exclusive branch-triad mode
with environment scrub and descriptor-bound validation. Offline focused
validation is complete; production integration remains false.

**Unknown:** native branch selection and whether each of the three selected
matrices yields stable quaternion/motion lanes across exactly three sequential
runs. Native arithmetic order, ownership/composition, collision/provider
behavior, and CGID equivalence also remain unknown. No runtime is authorized
until the full <=4-job build and selected-Proton staging gates pass.

**Next:** run the prelaunch/setup/staging diagnostics, then the exact role
order (m00 01-03, m11 01-03, m22 01-03, final pine05 control), stopping at the
first failure and retaining only bounded private diagnostics.

## 2026-08-26 - Schema-25 branch-triad native prerequisite boundary

**Confirmed:** an offline clean-room selector chose distinct public matrices
for strict trace-nonpositive `m00`, `m11`, and `m22` branches. The fixed
schema-25 contract defines nine exact experiment roles and one final pine05
absence-control role with branch-specific markers and matrix identities. The
selector is aggregate/public-only; runtime, staging, capture, private input,
and production integration counts are zero.

**Unknown/refused:** the current pinned runtime/plugin source and readers only
define schema 24/m00 fields. The new schema-25 candidate/summarizer/analyzer
and bytes-only patcher seams are static only; no native emitter/reader or
file-writing derivative path was introduced here. Branch selection therefore
cannot yet be validated against native quaternion/motion lanes. The next
milestone must add and independently review that schema-25 source chain, then
rebuild and run exactly three sequential repetitions per branch plus the final
control.

## 2026-08-26 - Schema-24 m00 arithmetic/output equivalence boundary

**Confirmed:** the standalone certificate proves the two reviewed m00
expressions produce equal scalar and reciprocal results, and therefore equal
final numerator `mul32` lanes, over exactly 2,097,152,001 positive finite
normal root words. It assumes RN-ties-even, MXCSR rounding control `00`,
FTZ=false, DAZ=false; it refuses zeros, subnormals, nonfinites,
overflow/underflow, external rounding modes, and reassociation. The complete
significand scan has 0 ties and canonical result digest
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.

**Unknown/refused:** native internal instruction order is not identified, but
is output-irrelevant over this domain. No claim extends to arbitrary matrices,
term generation, hardware modes or FTZ/DAZ variants, subnormal/nonfinite
behavior, general native conversion, ownership/composition, runtime,
provider/collision/CGID semantics, or production integration. The next
milestone, if needed, is a separately reviewed proof or experiment for a
domain outside this certificate; no approximation is authorized.

## 2026-08-26 - Bounded offline m00 sequence search

**Confirmed:** the fixed public binary32 rotation corpus admitted 512 safe
strict-m00/trace-nonpositive matrices. Both exact schema-24 operation orders
were equivalent on all 512; no domain refusal or separator occurred. The
search digest is
`dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f` and its
specification digest is
`b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4`.
The normal search now refuses any noncanonical specification bytes before
parsing or use, including same-owner bound changes and held-file replacement
or tamper.

**Inference/unknown:** no separator was found within this explicit bounded
search. This does not prove arbitrary-matrix or native equivalence. Native
operation order remains unknown, runtime remains zero, and no promotion is
authorized. A future discriminator needs a separately reviewed public
separator or controlled runtime input.

## 2026-08-26 - Schema-24 m00 exact-three/control result

**Confirmed:** three rebuilt-plugin schema-24 m00 roles and one schema-23
pine05 absence control passed held validation, terminal/cleanup/retention
checks, and distinct-root checks. The bounded analyzer evaluated 36 candidates,
including two m00-specific reciprocal/inverse-scale expressions, and returned
`owner-rotation-m00-candidate-refused` with `sequence-order-ambiguous`: two
exact sequences collapse to one exact output class
(`candidate_semantic_unique=true`, `candidate_unique=false`). Its result digest
is `8ea671c449ad637ad4c4a61559830bdae6c6373ede37d165aa43478644a93f53`.

**Unknown/next:** no closed candidate explains the m00 native quaternion/motion
outputs. General matrix conversion, native ownership/composition, collision,
CGID, and production equivalence remain refused. A new formula or controlled
discriminator requires separate review; this role series is complete and is
not repeated.

## 2026-08-26 - Schema-24 rebuilt-plugin m00 boundary (superseded)

**Confirmed:** the schema-24 plugin was rebuilt in the pinned builder after the
first m00 role used a stale schema-23 artifact. The failed role is retained and
excluded. F-250 subsequently completed the replacement role tuple and control.

**Historical next:** whether the rebuilt plugin emitted the m00 marker and
supported held validation was resolved by F-250. No old failed root was reused.
General matrix conversion, native ownership/composition, collision, CGID, and
production equivalence remain refused.

## 2026-08-26 - Schema-24 m00 runtime blocker (historical)

**Confirmed:** the m00 staging-only preflight completed and the first capture
role was attempted once. It failed held validation because the pinned plugin
emitted schema 23 without the m00 marker/SetRotation target. Cleanup and
retention were successful; no later role was run.

**Historical next:** the pinned rebuild and fresh role series subsequently
resolved the stale-artifact boundary; F-250 records their bounded no-exact-
candidate result. No retry was made against the retained failed root. General
matrix conversion, native ownership, composition, collision, CGID, and
production equivalence remain refused.

## 2026-08-26 - Schema-24 m00 discriminator boundary (superseded)

**Confirmed (offline):** schema 24 and the closed m00 analyzer admit only one
public finite row-major matrix with a strict largest `m00` diagonal and
non-positive trace. The 36-candidate family is bounded and the synthetic
identity/refusal/partition tests are deterministic.

**Historical next:** native branch selection, exact quaternion/motion agreement,
and candidate uniqueness were subsequently tested by F-250. The family
returned no exact candidate. This does not generalize matrix conversion or
establish native ownership, composition, collision, CGID, or production
equivalence.

## 2026-08-26 - Catalog-to-capsule diagnostic boundary

**Confirmed:** an offline catalog-derived adapter now routes only exact direct
capsule entries with a no-composition owner path through the existing bounded
owner-rotation and owned placement seams. It reports aggregate statuses only
in full diagnostic schema 8, retaining primitive semantic-blocker counts and
mask aggregates as diagnostic obligations; catalog-only schema 3 remains
unchanged.

**Unknown/refused:** this does not establish generalized Ni owner transform
composition, arbitrary matrix conversion, serialized quaternion causality,
native body attachment or scene membership, filter/material/query semantics,
collision-provider behavior, or production collision/CGID equivalence. The
smallest next milestone is a separately reviewed source/layout/evidence step
for nonidentity nested composition; no fallback approximation is allowed.

## 2026-08-26 - Exact-matrix owner bridge boundary

**Confirmed:** the isolated capsule diagnostic has an exact, integer
binary32, reciprocal trace-positive bridge path for one public owner matrix;
the two prior identity/positive-Z lookup paths remain unchanged. The path is
covered by exhaustive single-bit refusal tests and an aggregate C++/Python
parity probe.

**Unknown/refused:** no generalized Ni owner-matrix-to-quaternion conversion,
diagonal or transpose branch, nested owner/reference/CELL composition, native
pointer ownership, `hkpMotion` side effects, collision/provider semantics, or
production/CLI/CGID equivalence is established. The shortest next milestone
is separately reviewed evidence for a broader conversion domain; this exact
matrix seam must not be treated as a fallback converter.

## 2026-08-26 - Typed-phase exact-three/control result and remaining conversion unknowns

**Confirmed:** three fresh typed-phase controlled trace runs and one fresh
typed-phase pine05 control passed sequential held validation. The bounded
analyzer selected the `reciprocal-trace-positive` candidate uniquely from its
two-candidate family: 12/12 quaternion and 27/27 motion lanes, versus 9/12
and 15/27 for `divide-by-rounded-scale-trace`. Cleanup was clean after every
run and no owned survivor or unit remained.

**Unknown/refused:** this repeated controlled matrix result is not a general
owner-matrix converter. General diagonal/largest-branch conversion,
source-provenance from collision assets, native ownership/composition,
`hkpMotion` behavior, collision, CGID, and production equivalence remain
unproven. The next smallest safe step is a reviewed admission-only decision
about any additional explicitly named controlled matrix; no generalized
bridge promotion is implied.

## 2026-08-26 - Publisher phase and controlled-model staging boundary (historical; superseded by F-244)

**Confirmed:** offline tests now distinguish the three bounded setup-writer
failure phases (sensitive-FD boundary, source authentication/loader, and
publisher execution/write), with a generic fail-closed fallback. The
controlled-model subordinate option is accepted only with staging-only and
the pinned pine05 input; selected-Proton verify-only/profile, prefix
initialization, and registry add/readback still run inside the fresh isolated
prefix. The real staging child can reach authenticated setup publication
without trace capture, Gamescope, the headless launcher, a Proton game launch,
or Skyrim. F-243 subsequently confirmed this same controlled-model
staging/setup chain in one fresh live run.

**Unknown:** this does not identify the suppressed phase of the retained
post-staging-01 live `telemetry-publication-failed` outcome. F-243 confirms the
controlled staging transaction is not a deterministic explanation for that
failure, but does not identify its historical publisher phase. F-244 records
the subsequent typed-phase trace/control result; general conversion,
collision, CGID, and production behavior remain unproven.

## 2026-08-26 - Historical schema-23 typed-phase trace series before F-244

**Confirmed:** the analyzer now rejects the retained original, `retry-*`, and
`post-staging-*` failure-role names and accepts only the fresh exact series
`typed-phase-01`, `typed-phase-02`, `typed-phase-03`, followed by the
`typed-phase-pine05-control-01` role. All four target names were absent at the
read-only audit; no runtime or capture command was run for this identity
migration.

**Unknown at that checkpoint:** no valid schema-23 trace/control record
existed. F-244 supersedes that pending status with the completed exact-three/
control result. General native conversion and production semantics remain
refused.

## 2026-08-26 - Live staging-only child cause remains Unknown after boundary confirmation (updated by F-244)

**Confirmed:** the developer-only `--prelaunch-staging-only` path and its
authenticated setup publication, cleanup-before-retention finalizer, and
fail-closed no-launch boundary passed one fresh approved live run. The typed
setup record was `staging-preconditions/success/child_status=0/reason=setup-complete`;
no native outcome/capture or game launch was produced. One registry match
existed inside the retained isolated private prefix, so registry absence is
not claimed.

**Unknown:** whether the prior full-mode-only
`telemetry-publication-failed` child cause can be attributed to a specific
stage; the normal staging-only boundary is live-confirmed by F-239 and the
controlled-model variant by F-243. Neither validates schema23/native
conversion, collision, CGID, or production behavior. The earlier next action
was exactly one fresh `typed-phase-01` trace under the new role contract;
F-244 now records that all four roles completed successfully.

## 2026-08-26 - Publisher authentication boundary residual

**Confirmed:** setup and native terminal publishers now authenticate bounded
in-memory source bytes, exact writer hashes, held/path identities, and the
capture-only descriptor boundary before publication. Offline mutation and FD
tests pass.

**Unknown:** the top-level runner and sourced shell helpers are reviewed local
launch code and are not immutable/self-authenticating against same-UID source
mutation. The exact suppressed child condition behind the prior
`telemetry-publication-failed` retry remains Unknown. No new runtime or
capture is authorized by this static repair.

## 2026-08-26 - Exact setup-publication child cause after typed retry refusal

**Historical sequencing note; superseded as current next-action guidance by
F-236 and F-237.**

**Confirmed:** a fresh setup-only check passed, while one fresh controlled
retry ended with `launch/telemetry-publication-failed`, body/cleanup/retention
`125/0/0`, and no setup artifact. Cleanup left zero owned survivors and no
cleanup-failure artifact; no later run was made.

**Unknown:** the suppressed writer/descriptor boundary that caused setup
publication failure. The existing privacy contract intentionally retains no
raw streams, command lines, paths, or arbitrary exception text. Native trace
conversion and exact-three/control evidence remain refused. F-236 records
that setup-only subsequently passed and one typed retry occurred; F-237 makes
offline/full-mode cause diagnosis and a reviewed decision the current next
step.

## 2026-08-26 - Static pin repair does not resolve the runtime blocker

**Historical sequencing note; superseded as current next-action guidance by
F-236 and F-237.**

**Confirmed:** the current authenticated source chain is internally
consistent after the telemetry repair.

**Unknown:** the exact child cause of the retained exit-125 run and all
schema-23 native trace/control evidence remain unknown. At the time of this
entry, one fresh setup-only diagnostic was the smallest next runtime check;
F-236 records that it passed and one typed retry followed. F-237 now makes
offline/full-mode cause diagnosis and a reviewed decision the current next
step.

## 2026-08-26 - Exact child cause of prior setup telemetry failure

**Historical sequencing note; superseded as current next-action guidance by
F-236 and F-237.**

**Confirmed:** the offline control-flow regression now emits a distinct
`telemetry-publication-failed` native outcome when setup telemetry cannot be
published. The prior failure root has not been modified or retried.

**Unknown:** whether the retained run's setup publication failed from a
writer/descriptor/namespace condition or an earlier unobservable boundary;
the private streams were intentionally not retained. At the time of this
entry, one fresh setup-only diagnostic was required before another trace run;
F-236 records its pass and one typed retry. F-237 now makes offline/full-mode
cause diagnosis and a reviewed decision the current next step.

## 2026-08-26 - Historical schema-23 controlled trace state after launch refusal (superseded by F-244)

**Confirmed:** the first authorized schema-23 controlled trace attempt ended
with bounded outer status 125 and terminal `body=125/cleanup=0/retention=0`,
reason `launch-failed`, before setup/native evidence publication. No retry,
second trace, or stock-control run occurred; no owned runner/game process
survived.

**Historical Unknown/refused:** at that checkpoint the native conversion
candidate and exact-three/control agreement remained unobserved. The failure
category did not prove a root cause. F-244 subsequently records the bounded
exact-three/control result; schema 22 remains a separately frozen historical
grammar and evidence set.

## 2026-08-26 - Historical schema-23 controlled trace pending (superseded by F-244)

**Confirmed:** schema 22 is preserved as a historical exact-four contract;
new trace-positive and fresh stock-control captures are required to be schema
23. The schema split, bounded readers, source pins, and schema-23 plugin build
are offline/static validated.

**Historical Unknown:** the refused attempt established no schema-23 record and
therefore did not establish whether native owner-matrix conversion matches the
reciprocal or divide candidate. F-244 subsequently records the bounded
exact-three/control result. Production integration remains refused.

## 2026-08-26 - F-133 reciprocal candidate remains non-unique

**Confirmed:** the single closed F-133 reciprocal-trace candidate is evaluated
with integer binary32 barriers and remains bounded to trace-positive row-major
inputs. It matches 5/7 retained roles completely and does not produce a
unique exact candidate across the 7-role/21-root corpus. The overall family is
34 with zero exact candidates.

**Unknown/refused:** whether native code uses this reciprocal order, the
unobserved diagonal branches, generalized matrix conversion, native ownership,
and production collision/provider/compile-plan/CLI/CGID behavior remain
unproven.

## 2026-08-26 - Pre-F-133 exact competitor gate remains zero-exact

**Confirmed:** final-only-rounding and direct component-sqrt/copysign are now
evaluated with exact rational arithmetic and explicit model refusal boundaries.
Direct copysign preserves the exact binary32 subtraction sign, including
negative zero; final-only exact-rational zero is canonical positive zero.
The retained corpus still has zero exact candidates, so no generalized
conversion is admitted.

**Unknown/refused:** native conversion semantics, external ownership, nested
composition, and production collision/provider/compile-plan/CLI/CGID behavior
remain outside the evidence.

## 2026-08-26 - Candidate evidence root identity is fail-closed

**Confirmed:** the owner-world candidate discriminator rejects duplicate,
missing, repeated-suffix, and globally aliased held roots before evaluation.
This repairs the prior duplicate-root admission defect; it does not alter the
zero-exact-candidate conclusion.

## 2026-08-26 - Owner-world matrix conversion remains refused

**Confirmed:** all seven retained schema-12/13/14 role groups passed the
descriptor-bound exact-three evidence gates and the 33-entry candidate tool
returned zero exact candidates. The analyzer is diagnostic only and does not
read serialized rigid-body quaternion data as the causal source.

**Unknown/refused:** a unique generalized owner-world row-major 3x3 to native
XYZW quaternion interpretation is not established. The final-only-rounding and
direct-component-sqrt/copysign candidates are exact bounded competitors and
were rejected along with the rest of the closed family by this retained
corpus; that does not establish native semantics. The next decisive work is a
controlled rotation/source input that distinguishes the remaining candidates.
Native ownership, nested composition, complete engine behavior, and production
collision/provider/compile-plan/CLI/CGID equivalence remain refused.

## 2026-08-26 - Owner rotation bridge remains two-input bounded (historical; superseded by F-245)

**Confirmed:** identity and positive-Z quarter-turn owner matrices are routed
through the owned v2 numeric bridge with exact documented quaternion and
motion-word outputs. The isolated capsule candidate no longer hard-codes the
derived motion matrix.

This was the two-input baseline. F-245 now records one additional exact
trace-positive public matrix while retaining the same fail-closed boundary.

**Unknown/refused:** generalized Ni owner-matrix-to-quaternion conversion,
negative/other rotations, nested owner/reference/CELL composition, native
`hkpMotion` semantics, scene membership, collision query parity, and
production provider/compile-plan/CLI/CGID equivalence. The next experiment
must establish a broader conversion/source contract before adding inputs.

## 2026-08-26 - Numeric v2 mapping accepted; native semantics remain refused

**Confirmed:** the v2 bridge contract admits finite binary32 normal-or-signed-
zero inputs with exact component bound `abs<=2`, rejects the next ULP outside
the boundary and all nonzero-subnormal intermediates, and proves envelope 17
below ceiling 32. The authenticated retained schema-22 comparison is
`468/468`, with zero refusals and zero mismatches.

**Correction:** the prior `432/468` result was caused by the superseded
`abs<=1` input-bound policy; its three refusals were
`inputComponentOutOfSupportedDomain`, not intermediate-subnormal values.

**Unknown/refused:** native quaternion provenance beyond the authenticated
caller words, external pointer/object ownership, general `hkpMotion`/engine
semantics, complete SetRotation side effects, collision/provider/compile-plan/
CLI/CGID behavior, and production equivalence remain unproven.

## 2026-08-26 - Superseded v1 schema-22 native-to-C++ bridge comparison

**Confirmed:** the descriptor-bound v1 compare-only controller authenticated
the schema-22 exact-four admission and fed exactly 39 in-memory records to the
owned C++ bridge without printing private values. Its historical result was
`432/468` matched lanes, `3` bounded `inputComponentOutOfSupportedDomain`
refusals under the then-current `abs<=1` policy, and `0` mismatches. The v2
numeric decision supersedes that checkpoint and admits the same records under
`abs<=2`.

**Unknown/refused:** native quaternion provenance, general `hkpMotion`/engine
semantics, collision, provider, compile-plan, CLI, CGID, and production
equivalence remain refused.

## 2026-08-26 - C++ parity is tracked; native mapping remains refused

**Confirmed:** the named CTest harness reproduces 500 bounded synthetic
records with explicit boundary/refusal cases and compares the C++ bridge to
the authenticated Python numeric seam. This is cross-language parity only;
the independent Fraction fixtures remain the separate oracle evidence.

**Unknown/refused:** native source provenance, pointer/object ownership,
external `hkpMotion` behavior, complete SetRotation side effects, and all
collision/provider/compile-plan/CLI/CGID production use remain unproven.

## 2026-08-26 - Superseded v1 C++ numeric storage bridge; native mapping remains refused

**Confirmed:** the owned-buffer C++ bridge has exact four-word input and
twelve-word output sizes, by-value lifetime/non-alias construction, integer
binary32 nearest-even arithmetic, and public independent parity/refusal
coverage. It is a numeric-only seam and does not consume native pointers or
runtime records.

**Unknown/refused:** source quaternion provenance, native destination/object
ownership, external `hkpMotion` semantics, complete SetRotation side effects,
and any collision/provider/compile-plan/CLI/CGID integration remain outside
the bridge. The next milestone must authenticate source mapping and compare-
only integration before any behavior-changing path is considered.

## 2026-08-26 - Superseded v1 numeric domain; native and production gates remain refused

**Confirmed:** the tracked helper graph now has an authenticated numeric
certificate for finite binary32 four-word inputs with `abs(component) <= 1`,
signed zero allowed, and nearest-even binary32 operations. The certificate
derives an envelope of `5` and requires every intermediate/output to be finite,
normal, or zero.

**Unknown/refused:** an input in the component box that produces a nonzero
subnormal intermediate is refused; the box is not an unconditional execution
guarantee. Native pointer ownership, external `hkpMotion` identity, complete
SetRotation/engine side effects, all other images/fixtures, and production
collision/provider/CLI/CGID equivalence remain refused. The existing corpus
evaluator is not broadened; the new seam is diagnostic numeric-only.

## 2026-08-26 - Schema-22 diagnostic admission is corpus-bounded

**Confirmed:** the exact-four schema-22 evidence set now passes the
authenticated disconnected admission gate and the evaluator is admissible
only for `schema22-exact-13-corpus-only`. The evaluator requires authenticated
roots and adapter evidence, exact input membership in the thirteen captured
tuples, and returns only the bounded diagnostic result; forged proof flags and
out-of-corpus inputs refuse.

**Unknown/refused:** arbitrary quaternion inputs and any generalized safe
domain remain unproven. The observed range group is a controlled-corpus
non-overlap observation joined to the adapter/layout proof, not a general
native pointer-ownership proof. General `hkpMotion`/engine semantics,
complete SetRotation side effects, and production collision/provider/CLI/CGID
equivalence remain refused.

## 2026-08-26 - Exact-three schema-22 experiment/control gate accepted

**Confirmed:** the exact-four held validator accepts three distinct pine04
experiment records and one distinct pine05 absence control with schema 22,
normalized agreement, and verified absence. The accepted set has normalized
summary digest
`4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154` and
source-identity digest
`67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f`.

**Unknown/refused:** the narrow repeatable normalized experiment/control
claim does not prove external/native ownership, complete SetRotation or
engine semantics, general equivalence, evaluator admission, or production
collision/CGID behavior. Those remain the next separate proof gates.

## 2026-08-26 - One schema-22 pine04 observation accepted; four-run gate pending

**Confirmed:** one fresh experiment-only pine04 run passed held schema-22
validation with the exact 13-sample caller-local range contract: sizes 16/48,
pre/post 13/13, zero overlap/overflow/refusal, constants/MXCSR present, and
ABI observer absent. Cleanup and retention were zero and no cleanup failure or
owned test process remained.

**Unknown/pending:** exact-three pine04 normalized agreement and one pine05
absence-control run remain unobserved. The evaluator remains refused and no
production/provider/collision/CGID path may consume this one-run evidence.

## 2026-08-26 - Schema-22 plugin identity is rebuilt; runtime remains pending

**Confirmed:** the pinned Windows builder produced the schema-22 plugin and
the current collision preflight accepts only its audited DLL digest
`f2aed6201be7ea15c12984f96b0e4871c9040efb1138b554e2bda15e27dac47b`.

**Unknown:** no runtime command was authorized or run in this checkpoint, so
the 13 pre/post range checks, native capture, cleanup outcome, and any native
SetRotation behavior remain unobserved. The next action requires independent
review of the rebuilt identity and a fresh approved experiment-only command.

## 2026-08-26 - Schema-22 range observation is implementation-complete; runtime pending

**Confirmed:** schema-22 Phase A implements and tests a privacy-safe,
fail-closed observation contract for the 16-byte caller-local quaternion range
versus the 48-byte native motion-state rotation range. Exact sizes/counts,
overlap/overflow/refusal handling, digest participation, and pine05 absence
rules are shared by C++ and Python. Current schema-21 captures remain
historical and are intentionally refused by the current validator.

**Unknown:** whether a fresh controlled run will produce 13 pre-call and 13
post-call non-overlap successes is not observed. No runtime command was run in
Phase A. The next safe experiment is a reviewed experiment-only schema-22
pine04 run with no ABI hook, followed by the exact-three/pine05 evidence gate.
Native ownership, external hkpMotion semantics, evaluator promotion, and
production collision/CGID equivalence remain Unknown/refused.

## 2026-08-26 - Adapter provenance and normalize-first status correction

**Confirmed:** the retained historical adapter log and its closed manifest are
authenticated by full-file SHA through held descriptors; CommonLib layout is
derived from exact authenticated header files, and the decoder uses a sealed
descriptor with bounded output. The normalize-first and transposed competitors
are no longer unsupported: their exact integer-rational binary32 diagnostics
have stable `80/80/80` and `91/91/91` mismatches across the approved runs.

**Unknown/blocking:** these improvements do not prove native source/workspace
pointer non-alias, external object ownership, or complete SetRotation
semantics. The evaluator remains refused at
`source-destination-nonalias-unproven`; no production/provider/collision/CGID
path may consume the model. Earlier entries describing normalize-first as
unsupported are historical and superseded by this bounded exact reference.

## 2026-08-26 - Adapter source/layout attribution is bounded; native non-alias remains refused

**Confirmed by offline static analysis:** the authenticated historical
adapter windows establish the bounded external entry and implementation
register roles, the `hkpMotion*+0x20` workspace derivation, the direct tail
chain, and the three transform-column store offsets. The project source and
pinned CommonLib declaration/layout evidence agree for the controlled capture
path. The complete named candidate inventory is evaluated; normalize-first and
normalize-first-transposed have stable nonzero mismatches across all three
records.

**Unknown/blocking:** source/local-quaternion versus native motion-workspace
pointer inequality is not a native observation and is not promoted by a
source-role distinction. General hkpMotion ownership and full SetRotation
semantics remain Unknown. The smallest decisive follow-up is a separately
authenticated high-level source/runtime role proof that reports only a
bounded non-alias boolean/range result, without a hook or raw addresses. Until
then, `evaluator_admissible=false` and no production/provider/collision/CGID
path may consume the diagnostic model.

## 2026-08-26 - Ownership and candidate uniqueness remain refused

**Confirmed by offline static analysis:** the path-local caller/helper proof
forwards caller-supplied `RDX`, binds the helper destination as `RCX=R8`,
authenticates the later `RDI=R8` workspace alias, accounts for helper stores at
offsets `0/16/32`, and proves that post-call caller stores do not overwrite
those offsets. Adapter origin is explicitly classified
`caller-supplied-rdx-adapter-origin-unproven`.

**Unknown:** source/workspace non-alias at external entry, adapter branch
ownership, and identity between the caller-local workspace/helper stores and
the native external motion-object capture. The latter is the current
smallest ownership blocker; no external `hkpMotion` or engine claim is made.

**Confirmed within the approved private set:** every implemented noncanonical
candidate has stable nonzero per-run mismatches. **Unknown:** normalize-first
remains unevaluated because its safe exact binary32 normalization model is not
authenticated. The candidate gate therefore remains refused, as does the
diagnostic evaluator. A future experiment must close the external capture
attribution and provide an independently justified normalization model (or
prove it unnecessary for the declared candidate inventory).

## 2026-08-26 - Semantic candidate corpus match does not close promotion

**Confirmed within the authenticated private evidence boundary:** the new
descriptor-bound semantic-admission tool classifies the three constant vectors
against a closed general IEEE/SIMD allowlist with exact positive-zero bits in
all nominal-zero lanes, observes a stable named MXCSR
mode (nearest, FTZ off, DAZ off), and obtains exact `468/468` lane agreement
from the disconnected clean-room helper interpreter across the three pine04
records. Structured trace validation binds all six SHUFPS immediates, the
MOVHLPS direction, scalar lane preservation, and three stores. The pine05
absence control remains valid. Only aggregate digests are
public; raw words, samples, and MXCSR values remain ignored/private.

**Unknown/blocking:** path-local caller ownership is not a complete external
object/entry alias proof; and normalize-first, transpose/layout, alternate
lane/constant association, and alternate arithmetic-tree candidates have not
been independently rejected. The interpreter is therefore not promoted and
the existing public evaluator still refuses. The smallest next milestone is a
static caller ownership/alias proof plus a bounded competing-candidate corpus
rejection design, without wiring collision or CGID behavior.

## 2026-08-26 - Static helper proof boundary remains refused

**Confirmed:** the normalized helper/caller specification and fail-closed
verifier bind the approved evidence identity, helper/implementation hashes,
RVA boundaries, complete normalized operation order, three result stores,
direct call/post-call boundary, and the reviewed path-local workspace/source
roles. The diagnostic input seam is explicitly binary32-word based and does
not normalize or silently widen values.

**Confirmed within the private evidence boundary:** schema-21 authenticated
the ordered same-image 16-byte operands at `0x193B300`, `0x193AF40`, and
`0x193B310`; their words/digests are not retained in the tracked IR.
**Unknown/blocking:** their mathematical/operation semantic association,
external object ownership/aliases and complete caller ABI remain unproven;
and no owner-thread MXCSR/FTZ/DAZ/rounding/exception state establishes a safe
intermediate domain. The evaluator therefore refuses with
`helper-semantics-unproven`; no candidate, approximation, or production path
was added. The smallest decisive follow-up is a separately authenticated
same-image read-only constant/semantic-association proof plus entry ownership
and MXCSR/domain evidence, followed by exact corpus and competing-candidate
rejection.

## 2026-08-26 - Exact-three/control gate resolved only for the narrow static claim

**Confirmed:** independent review and the held-descriptor validator accepted
three distinct pine04 schema-21 experiment records plus one distinct pine05
absence control. Their normalized agreement, canonical setup/outcome records,
manifest identities, cleanup/transport/unit absence, and ABI absence are
confirmed by the bounded result digests recorded in the current build report.

**Unknown and still blocking broader promotion:** external `hkpMotion`, rigid-
body/collision/CGID behavior, engine ownership, complete SetRotation semantics,
and general semantic equivalence. The next smallest proof boundary is a
normalized static-helper instruction/data-flow IR and a disconnected clean-room
bit-level internal quaternion-to-three-column-matrix evaluator, followed by
constant association, caller ownership/alias, binary32/MXCSR, safe-domain,
corpus, and competing-candidate proofs. Earlier “exact-three missing” entries
below are historical checkpoints superseded by this narrow evidence approval.

## Historical 2026-08-26 - Experiment-only ABI route before evidence approval

**Confirmed statically:** the held capture validator rejects any populated
normalized ABI-observer field, and the runner scrubs inherited observer-enable
environment before constructing the experiment-only launch environment.

This earlier repair did not establish arithmetic, ABI, or engine behavior.
F-210 records the later narrow evidence approval; setup-05 and retained
preflight labels remain unchanged.

## Historical 2026-08-26 - Held semantic validation and plugin identity

**Confirmed statically:** semantic checks consume the descriptor-published log
after publication, and actual source/staged plugin plus Address Library hashes
are bound to audited values before publication. Invalid or replaced held logs
fail closed before success telemetry.

At this earlier checkpoint exact-three evidence and runtime provenance were
unestablished. F-210 records the later narrow evidence approval; native
arithmetic behavior and setup-05/preflight labels remain unchanged.

## Historical 2026-08-26 - Final capture publication before live set approval

**Confirmed statically:** the final three-artifact and six-entry manifest
transaction is held-descriptor, no-follow, exclusive, fsynced, reread, and
identity-attested. The helper is covered by offline substitution and mutation
tests, but this does not establish any native capture result.

At this earlier checkpoint no exact-three captures or pine05 control had been
approved. F-210 records the later narrow evidence result; no arithmetic
promotion follows, and setup-05/preflight labels remain independent.

## Historical 2026-08-26 - Exact-three experiment/control gate before approval

**Confirmed statically:** the unsafe ABI-observer shell option is rejected
before setup/runtime with `unwind_metadata_unproven`. A descriptor-bound
validator now requires three distinct successful pine04 experiment captures
and one distinct successful pine05 absence control, with canonical setup,
native outcome, manifest, schema-21, and no-ABI evidence.

At this earlier checkpoint no live exact-three pine04 experiment set or pine05
control had been collected. The later F-210 entry records the approved narrow
set; the validator still does not promote arithmetic, native ABI, or engine
behavior.

The capture-relative manifest writer and validator were then offline-verified;
F-210 now records the later bounded evidence result.
The reviewed plugin and Address Library hashes are pinned in the static
admission contract; native execution remains unobserved.

## 2026-08-25 - Native admission and terminal cleanup finality remain unknown

**Confirmed statically:** retained preflight-05's `unreadable` native record
stops at the fail-closed `unwind_metadata_unproven` observer-admission gate;
the later ABI range/read contract was not reached. A new bounded
`NativeRunOutcome.json` will record body, cleanup, and retention status for
future post-prelaunch full runs, without retaining private native output.

**Unknown:** the retained preflight-05 predates this artifact, so its numeric
outer status and authoritative cleanup-before-retention result cannot be
reconstructed. The separate manual unscoped `/proc` permission denial is not
evidence of runner-scoped cleanup failure. No native retry is authorized by
this static change; setup-05 remains **Unknown**.

## 2026-08-26 - Pine04 preflight-05 native and cleanup acceptance remain unknown

**Confirmed:** setup-only staging completed with a valid typed success artifact
and reviewed plugin/Address Library identities. The private schema-21 log was
read by the bounded record validator for the exact pine04 fixture, but status
was `unreadable` and normalized native validation refused the ABI-observer/
reset contract. No public native summary or capture manifest exists.

**Unknown:** numeric outer exit, authoritative cleanup-before-retention result,
native constants/RVAs/words, MXCSR arrays, ABI/helper/target acceptance, and
loaded-runtime provenance. No retry is authorized by this evidence; setup-05
and preflight-04 remain independently **Unknown**.

## 2026-08-25 - Live full staging and large-reference loader remain unobserved

**Confirmed:** offline tests cover the descriptor-relative full staging
transaction, prefix/source/destination substitutions, prohibited-entry
refusals, exact configuration copies, owned log reset, sensitive-FD closure,
and pinned large-reference profile loader handoff. No Proton/Wine/Gamescope/
Skyrim/native runtime command ran.

**Unknown:** the retained preflight-04 generic `child_status=1` artifact
predates this transaction and profile handoff; it cannot be attributed to a
new staging substage. One fresh full pine04 retry may be considered only after
lead approval. Setup-05 remains **Unknown**.

## 2026-08-25 - Live descriptor-relative staging remains unobserved

**Confirmed:** offline tests cover exact descriptor-relative copies, source
and destination substitution/refusal, source mutation/hash refusal,
post-copy identity mismatch, directory identity checks, and sensitive-FD
closure. No Proton/Wine/Gamescope/Skyrim/native runtime command ran.

**Unknown:** the retained preflight-04 generic `child_status=1` artifact
predates this copier and cannot be attributed to pathname-copy failure,
descriptor staging, or another typed substage. One fresh full pine04 retry
may be considered only after lead approval; no retry occurred. Setup-05
remains **Unknown**.

## 2026-08-25 - Full-mode staging substage and live retry remain unknown

**Confirmed:** offline staging tests prove the new bounded categories,
source/destination hash checks, parent variable propagation, private-stream
suppression, and fail-closed return before Gamescope. No Proton/Wine/
Gamescope/Skyrim/native runtime command ran in this repair.

**Unknown:** the retained preflight-04 `child_status=1` artifact predates
these typed substage categories and cannot be attributed to root/Data links,
copy, identity, sanitization, config, or log reset. One fresh full pine04
preflight may be considered only after lead review; no retry was performed.
Setup-05 remains **Unknown**.

## 2026-08-26 - Full-mode preflight-04 native evidence remains unavailable

**Confirmed:** one approved full-mode pine04 preflight refused at typed
`staging-preconditions` with child status 1 before native capture. The fresh
runtime is retained failure evidence; dedicated-prefix survivor count is zero
and no cleanup-failure marker exists. No native log or schema-21 record exists.

**Unknown:** constants/RVAs/digests/words, MXCSR reset/restore/call boundaries,
ABI/helper/target contracts, exact native fixture behavior, plugin/AL staging
identity, and native cleanup/retention success remain unestablished. The
overlay contains source links from the failed staging attempt, but no plugin
or Address Library destination file. No retry was performed.

## 2026-08-26 - Setup-06 native/runtime gate remains open

**Confirmed:** exactly one fresh setup-only run produced a valid typed
`registry-readback/success` artifact and passed cleanup-before-retention with
no dedicated-prefix survivors or transport remnants. No native capture or
full-mode launch occurred.

**Unknown:** setup-only success does not establish native Skyrim capture,
collision evidence, immutable loaded-runtime provenance, or later candidate
validity. The positive profile marker is not retained independently of the
typed state. The tool session did not expose a separate final shell exit field;
the artifact and lifecycle state are consistent with normal success. Setup-05
remains Unknown and is not attributed to setup-06.

## 2026-08-25 - Mandatory profile proof remains static-only

**Confirmed:** configured diagnostic pipes now require one exact mode-specific
positive marker before child status attribution; malformed or absent proof
fails closed, and registry output is not consumed without proof. Static tests,
source pins, shell syntax, and full Python discovery pass.

**Unknown:** no Proton/Wine/Gamescope/Skyrim/native runtime command was run.
Live profile behavior, registry readback, cleanup/retention, and immutable
loaded-runtime provenance remain unestablished. Setup-05 remains Unknown and
is not attributed to this repair; setup-06 requires separate lead approval.

## 2026-08-25 - Typed profile protocol and full-launch loader remain static-only

**Confirmed:** profile source/selected-input refusals now have bounded
allowlisted categories, and a closed-before-Proton `profile-attested` marker
separates attestation from later Proton child status. Full-mode launch loads
the pinned attestor source in memory through the authenticated loader. Focused
tests cover protocol bounds, malformed combinations, FD closure, and launcher
pathname replacement resistance.

**Unknown:** no runtime command was executed in this repair. This does not
prove live Proton command behavior, native runtime acceptance, immutable
loaded-runtime provenance, or successful registry readback/cleanup/retention.
Setup-05's earlier refusal remains Unknown and is not retroactively attributed
to this protocol or launcher repair.

## 2026-08-25 - Setup-05 early refusal after static bootstrap repair

**Confirmed:** the redundant pre-capture profile-source re-exec and inherited
descriptor protocol were removed. Post-capture profile loader failures now
have typed telemetry, and static tests pass.

**Unknown:** setup-05 created no capture/runtime evidence and did not expose
its exact early stage, so this repair cannot attribute that refusal to the
removed re-exec. No runtime retry was performed. The fixed-command pathname
and selected-Proton final pathname-to-exec races remain separate Unknowns.

## 2026-08-25 - Setup-05 prelaunch stage remains unknown

**Confirmed:** exactly one approved fresh setup-only command exited 1. The
requested capture directory and a new runtime root were absent after the
invocation; no artifact, digest, category, raw query output, staging, game,
or native evidence was produced. No project-owned unit remained.

**Unknown:** the exact prelaunch stage and child status were not durably
reported. Do not reinterpret this refusal as empty, oversize, wrong value,
transport cleanup failure, or success. A future retry would require a separate
lead-authorized run after making that early failure observable; no retry was
performed here.

## 2026-08-25 - Authenticated-byte loader residual (static)

**Confirmed:** transport, validator, and selected-Proton profile-attestor
sources are bounded canonical regular files loaded through fixed
`O_NOFOLLOW|O_CLOEXEC` loaders with runner-pinned SHA-256 and identity checks;
the loaders close source/tool descriptors before Proton use. Static
child-boundary tests pass.

**Unknown:** no runtime command was required or performed for this repair.
Same-UID mutation between final fixed-command re-attestation and Wine pathname
lookup remains outside the source-loader contract; the loader does not prove
the exact fixed-command bytes consumed by Wine. The profile's final
pathname-to-exec race and immutable loaded-runtime provenance remain
unestablished.

## 2026-08-25 - Hardened fixed-command transport remains static-only

**Confirmed:** static tests now cover exact cleanup namespace ownership,
authenticated tool SHA-256 and size gates, 512-byte protocol framing, over-cap status
precedence, selected-Proton attestor use, and absence of a global raw-argv
preflight. Replacement objects are not deleted when ownership cannot be
proved.

**Unknown:** no runtime command was required or performed for this repair.
The transport has not established successful live registry readback or
cleanup/retention. The selected-Proton attestor retains a final pathname-
to-exec TOCTOU residual and does not establish immutable loaded-runtime
provenance. The existing scoped-cgroup discoverability residual is unchanged.

## 2026-08-25 - Fixed command-file transport not live-verified

**Confirmed:** the static collision setup transport now uses held
descriptor-relative prefix/drive/transport identities, fixed owner-only
command/output files, bounded status-only IPC, and cleanup/absence proof.
Producer and validator output is suppressed, and local adversarial tests cover
replacement, over-cap, timeout, ambiguous status, and sensitive-FD cases.

**Unknown:** no runtime command was required or performed for this transport
repair. It has not yet established successful live registry readback or
cleanup/retention; setup-04 remains prior `registry-query-empty` failure
evidence. The existing cgroup discoverability residual is unchanged.

## 2026-08-25 - Setup-04 empty discriminator

**Confirmed:** one approved fresh setup-only run produced the current
`registry-query-empty` refusal with validator status 3 and producer status 0
(`child_status=null` in the normalized artifact). No staging or game/native
component occurred; no cleanup marker or exact project-owned unit remained.

**Unknown:** no current oversize runtime stream has been tested, and no
successful exact registry readback/retention result exists. The historical
setup-03 combined artifact remains a separate legacy-only result.

## 2026-08-25 - Split telemetry current status

**Confirmed:** new status 3/reason `registry-query-empty` requires producer
status 0; new status 9/reason `registry-query-oversize` accepts producer 0 or
141. Setup-04 established the empty path under the current contract.
Historical combined artifacts remain readable only through the explicit legacy
validator and cannot be newly published.

**Unknown:** setup-03's existing combined artifact cannot be retrospectively
split, and no current oversize runtime stream has been tested against the new
numeric split.

## 2026-08-25 - Setup-only category subcause remains unknown

**Confirmed:** the retained setup-03 artifact is a valid pre-split
`registry-query-empty-or-oversize` refusal with `child_status=null`; it is
readable only through the legacy validator. No query output was retained.

**Unknown:** the historical category intentionally does not distinguish an
empty stream from an over-cap stream. No fresh split-category run or accepted
setup-only retention result exists.

**Confirmed static prefix state:** the retained `system.reg` has exactly one
target key section and one well-formed string value row matching the intended
overlay identity. This is not query-stream evidence; the raw registry/log text
remains unretained. The empty-versus-over-cap query subcause therefore remains
**Unknown**.

## 2026-08-25 - Registry-readback categorical cause remains unknown

**Confirmed:** future setup-only validator refusals can distinguish bounded
empty/oversize, decode/format, row-count, name/type, exact-value, and traversal
categories without retaining query output. Unknown validator statuses fail
closed as the generic refusal.

**Unknown:** the retained setup-02 artifact predates this contract and records
only `registry-readback-failed`; its raw query stream was intentionally not
retained. No category can be inferred from that artifact, and no retry was
performed.

**Confirmed hardening:** producer stderr is suppressed at the pipeline
boundary; external status 125 is not attributed to a wrapper and is recorded
as `child-status-unavailable`. Empty status 3 requires producer status 0;
oversize status 9 has deterministic precedence with producer status 0 or 141;
other simultaneous failures remain conservative.

## 2026-08-25 - Post-hardening setup-only query refusal

**Confirmed:** exactly one approved fresh post-hardening setup-only run reached
the bounded registry query stage; the bounded exact-row validator rejected the
stream; category **Unknown**. The owner-only artifact records
`registry-readback` / `failed` with `child_status=null` and
`registry-readback-failed`. No plugin or Address Library staging, Gamescope,
Skyrim, or native capture occurred. The fresh runtime/capture remain ignored
failure evidence; no cleanup-failure marker was emitted and no project-owned
user unit was present during post-run inspection.

**Unknown:** raw query output is intentionally not retained, so the exact
category cannot be narrowed. The setup-only contract
has not produced an accepted validated readback. No second verification or
retry was made.

## 2026-08-25 - Collision prelaunch setup live confirmation

**Confirmed historical result:** the earlier pre-hardening setup-only attempt reached dedicated
Proton prefix initialization and its `reg.exe query` returned zero. Its
pre-hardening `PrelaunchSetup.json` reports success at `registry-readback`,
but no query value was retained or validated; it is not accepted readback
evidence under the repaired contract. The retained `CleanupFailure.json`
reports the later
`runtime-retain-precondition` / `retain-precondition` refusal with cleanup
status 0 and retention status 1. No plugin or Address Library staging,
Gamescope, Skyrim, or native capture occurred.

**Confirmed repair:** the runner now runs exact-prefix cleanup before trying
retention. A later post-hardening setup-only run failed earlier at registry
readback, so successful cleanup-before-retention remains **Unknown**. The
retained root/capture remain failure evidence, not accepted runtime evidence.
The cgroup boundary also does not prove discovery of a descendant that
migrates before the first membership snapshot or deliberately launches into
another user-systemd unit.

## 2026-08-25 - Schema-21 SetRotation evidence remains a gate

**Confirmed:** the schema-21 private experiment and strict validators now
bind exactly three same-image constant operands and owner-thread MXCSR state
to the already pinned helper/implementation identities. The exact-three
comparator requires byte-independent normalized agreement; the pine05 control
must contain no SetRotation evidence.

**Confirmed bounded attempts:** two fresh isolated pine04 preflights emitted
schema-21 `ready` records whose retained native logs pass normalized
validation, but both were refused during exact-prefix cleanup before
publication. The second refusal has a strict owner-only cleanup marker naming
`cleanup-prefix-scan`/`scan-failed` and statuses `1/1`; neither record is an
accepted artifact or exact-three input.

**Confirmed repair boundary:** the unscoped scanner reproduced a permission
failure reading an unrelated `/proc` environment while checking the exact
retained prefix. The runner now uses the existing transient cgroup scope and
held identity for cleanup scans. The one authorized retry was already
consumed, so post-repair runtime behavior remains **Unknown**. **Unknown
residual:** a descendant that leaves the cgroup before the first membership
snapshot, or deliberately launches into another user-systemd unit, is outside
the scanner's discoverability proof. Membership revalidation, pidfd checks,
unit collection, and zero in-scope survivor proof do not establish impossible
containment.

**Unknown:** no three-run agreement, pine05 absence control, or B run exists.
The constant values' semantic associations, external entry ownership, and
whether one stable observed MXCSR value proves FTZ/DAZ/rounding/exception
preconditions and a safe finite domain remain unresolved. These gaps continue
to block ADR-0048 promotion and all provider/compile-plan/CGID use.

**Confirmed post-repair attempt:** the one separately authorized fresh
`preflight-03` runner attempt reached dedicated Proton prefix/registry setup
but exited status 1 before plugin or Address Library staging,
Gamescope/Skyrim launch, or native capture. Only a bounded Proton log was
retained; no schema-21 record, private constants, accepted artifact, or
cleanup-failure marker exists. The fresh runtime root remains retained by the
failure-evidence policy; no separate retention-status artifact was emitted,
so this attempt is not promoted as final containment proof. The inner failure
stage was not durably reported, so its cause remains **Unknown** beyond this
boundary. No further runtime launch was made.

## 2026-08-25 - SetRotation helper ABI and operation-order promotion gate

**Confirmed:** the pinned helper identity, complete byte-window digests, and
bounded instruction coverage remain established only for the Skyrim AE 1.6.1170
/ pine04 evidence. The existing ignored in-process windows cover all 151 helper
bytes and all 139 implementation bytes, including the direct call at
`0xBE65FE` and post-call boundary `0xBE6603`. Static code establishes
path-local `RCX` workspace/`RDX` source ownership and three result-column
stores; schema-18/19 still observe only through-path outputs, and the schema-20
observer has no accepted runtime record.

**Unknown at this pre-schema-21 checkpoint:** the three helper RIP-relative
16-byte constants at resolved RVAs `0x193B300`, `0x193AF40`, and `0x193B310`
were not authenticated by the inspected logs. Later schema-21 evidence
authenticated the ordered same-image operands privately, but their mathematical
associations, external entry ownership, SIMD operation generalization,
MXCSR/FTZ/DAZ/rounding/exception preconditions, and a safe generalized finite
domain remain unresolved. These unknowns block ADR-0048
promotion and all production collision/CGID use. The smallest next step is a
same-image authenticated read-only capture of those constants plus state/entry
evidence sufficient to establish MXCSR preconditions; no runtime run was
required or performed here.

## 2026-08-25 - In-memory collision logical-CGID assembly boundary

**Confirmed:** a ready project-normalized collision-ray cell now reaches the
real logical CGID assembler and strict in-memory byte validator. The fixture
produces deterministic encoded bytes and a digest, while success and failure
paths create no publication/output artifacts.

**Unknown:** the project-only encoded bytes are not proof of Skyrim cache
compatibility, native collision filtering, native triangle totals, or native
empty-cell publication. Native scene membership, RNAM/large-reference
semantics, Havok/MOPP behavior, filters, neighborhood rules, and query
equivalence remain unresolved. No collision-aware CGID may be published from
this diagnostic. The blocked-cell geometry-suppression check establishes only
the local diagnostic outcome contract; it does not resolve any native
collision or publication semantics.

## 2026-08-25 - Project-normalized legacy-ray placement boundary

**Confirmed:** the opt-in collision-ray placement preflight routes ready
compile-plan candidates through the owned normalized provider and the real
`CompileBaseLandCell` query path. A project-authored fixture produced a
deterministic rejection delta while preserving the terrain-only baseline.
Explicit ray inputs and separate query/effect counters are emitted, and the
mode cannot publish CGIDs.

**Unknown:** the result does not establish native Skyrim/NGIO/Havok behavior,
runtime body attachment or scene membership, collision-layer/filter meaning,
primitive or MOPP behavior, cliff/phantom/texture/visual/neighborhood rules,
collector ordering, or query equivalence. `native_scene_complete` and
equivalence remain false. Any future collision-filtered generation requires a
separate evidence milestone.

## 2026-08-25 - Project-normalized provider boundary

**Confirmed:** a real compile-plan cell can now own a bounded normalized
ray-only provider and return deterministic synthetic hits. This proves the
production ownership/lifetime and query plumbing only.

**Unknown:** native RNAM/large-reference membership, runtime body attachment,
primitive conversion, collision-layer/filter interpretation, neighborhood
scope, MOPP/Havok execution, collector order, phantom/texture/visual query
semantics, and equivalence to Skyrim/NGIO remain unestablished. The provider
cannot authorize collision-modified CGID publication or accurate
collision-aware generation. No runtime/game process was used.

## 2026-08-24 - Current-schema Fixture A census blocker

**Confirmed:** the exact attempt sequence comprised two actual launches and
two prelaunch failures. `live01` was an actual stale-schema launch rejected by
current validation; `live02` and `live03` failed before live runtime evidence,
and their exact causes are not retained in durable artifacts; `live04` was the
only current-schema Fixture A launch. It passed the native selected-Proton
mapped-image admission and bounded root rendezvous, whose records carried the
expected schema-3 relation/profile/status and Fixture A identities.

**Confirmed blocker:** the bounded ownership census refused with
`refused-empty-argument` and `suffix-empty` structural classification. No
release ACK, graph/process-memory read, or Fixture B attempt followed. The
private failure evidence is retained under
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04`; the
smallest next experiment is a separately reviewed structural launch-identity
design that preserves the current empty-argument refusal and does not infer
Linux image provenance.

**Confirmed repair boundary:** the runner now authenticates the default
canonical Windows Release DLL against reviewed SHA-256
`b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c` from a
held bounded descriptor before creating scope, capture, or runtime state. A
plugin source override requires an explicit reviewed lowercase digest. Marker
checks are compatibility diagnostics only; they are not identity proof, and
the later staged-copy/native checks plus pathname-to-exec TOCTOU residual
remain.

**Confirmed hardening:** the reviewed digest is reused as the sole expected
value for later source and staged-overlay checks. The override environment is
forwarded solely for repeated host attestation; native code does not consume
it as self-module identity. The staged overlay is rechecked immediately before
each bounded Proton-use boundary and actual gamescope launch. Replacement
during source-to-staging is refused before Proton/Skyrim launch;
atomic/immutable copy and final pathname-to-exec/concurrent-write guarantees
remain **Unknown**.

**Unknown:** the native WRLD/RNAM merge result, root ownership equivalence,
release/ACK safety after a trusted structural identity, graph contents,
attachment/filtering/order semantics, and any generation consequence remain
unestablished. The compiler has no runtime dependency on this diagnostic.

## 2026-08-24 - Collision preflight snapshot and operational boundary

**Confirmed:** the production preflight now consumes only successful opaque
scanned-plugin snapshots that own bytes, index, header, and private digest;
headers, resolver, and winners are derived internally from the ordered
snapshot references. The CLI distinguishes completed semantic non-readiness
from failed operational input/resource/allocation outcomes.

**Unknown:** this source identity does not establish native scene semantics,
file provenance, Havok/NGIO equivalence, or safe collision-filtered CGID
publication. A ready project-normalized slice remains diagnostic only and
continues to report `native_scene_complete=false` with unresolved blockers.

## 2026-08-24 - Compile-plan collision preflight boundary

**Confirmed:** the compile-plan preflight can now assemble and report the
existing project-normalized direct-CELL slice for each real compile job while
retaining exact unresolved blocker masks. This does not make a ready slice a
native scene.

**Unknown:** native RNAM/large-reference membership, missing-shape behavior,
primitive conversion, serialized collision-filter interpretation, neighborhood
scope, MOPP/Havok execution, collector ordering, and query equivalence remain
unestablished. The mode therefore cannot authorize collision-modified CGID
publication or accurate collision-aware generation.

## 2026-08-24 - Remaining race and runtime-provenance unknowns

**Confirmed:** native mapped-image success performs a complete post-comparison
held-handle rehash and identity/path/size recheck. `FILE_SHARE_WRITE` remains
for selected-Proton compatibility, so a writer can still race between the
final verification and later use; atomic concurrent-write equality is
**Unknown** and is not claimed.

**Confirmed:** the five-input profile wrapper rechecks bounded held
descriptors immediately before every Proton use and retains them through exec.
The final path-based exec lookup cannot be made atomic with those checks, so
path-to-exec replacement and immutable loaded-runtime provenance remain
**Unknown** at this static checkpoint. The later separately authorized live A
follow-up is recorded at the top of this document and stopped before ACK.

## 2026-08-24 - Schema-3 integration remains static-only (historical checkpoint)

The selected-Proton synthetic capability is **Confirmed** for the exact
profile in [ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md),
and the schema-3 admission contract is **Confirmed** by static/source tests.
The existing artifact predates the contract hardening; its exact mapping
observations and hashes remain bounded evidence without a retroactive final-run
containment claim.

At that static checkpoint it remained **Unknown** whether a fresh
Skyrim/Fixture A process could satisfy the native and Linux gates. The later
separately authorized attempt is recorded above: native admission and root
rendezvous passed, then the bounded census refused before release/ACK. No
Fixture B or graph/process-memory action was authorized after that blocker;
any next integration must retain the exact host five-file profile gate.

## 2026-08-24 - Selected-Proton mapped-image diagnostic boundary

The exact selected Proton 10.0 run **Confirmed** one synthetic capability:
`NtAreMappedFilesTheSame` returned `STATUS_SUCCESS` for the loaded module and
retained A mapping and `STATUS_NOT_SAME_DEVICE` for module/B and A/B after
same-path replacement. It remains **Unknown** whether any other Proton/Wine
build, native Windows, filesystem, mount, PE shape, or mapping type behaves
the same. No documented Win32/PSAPI API, native file-object identity, full
content comparison, Linux image provenance, or PID equivalence is inferred.

This artifact is diagnostic-only and did not itself authorize a
Skyrim Fixture A/B run, release/ACK, graph access, process-memory read, or
GrassOracle integration. The later separately authorized A checkpoint is
recorded at the top of this document. The current schema-3 static contract is recorded in
[ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md),
and the current A blocker is recorded at the top of this document. Any future
integration must remain a separately authorized, exact Proton-scoped experiment
with independent source/runtime attestation.

## 2026-08-24 - Reported-path current-file relation; loaded-image/Linux provenance remains Unknown

**Historical/superseded:** the prior schema-2 native prerequisite was
**Confirmed** to compare the current file
opened from the reported main-module path by canonical drive-letter DOS path,
positive exact size, and streamed SHA-256 with runner expectations. The
relation is bounded to those same expected bytes/path/size and is not a claim
about the already loaded image's backing object/content, Linux mappings, or
process equivalence. `RootTriggerIdentity.json` therefore records
`native_module_relation=main-module-reported-path-current-file-attested`, but
`executable_provenance=linux-image-provenance-not-established` and keeps
Windows/Linux PID equivalence unestablished.

The selected Wine/Proton `GetFinalPathNameByHandleW` namespace and reparse
behavior remain **Unknown**. Unsupported, truncated, UNC/device, traversal,
and ambiguous paths refuse; no API approximation is accepted. The earlier
wording that named a synthetic PE experiment as the next gate is historical
and superseded by the completed, separately bounded experiment in
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md) and
[F-174](../FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).
That result still authorizes no Skyrim/Fixture A/B, release, ACK, graph read,
or process-memory access; any integration remains a separately authorized
Proton-scoped milestone.

## 2026-08-24 - Root-trigger identity is not Linux executable provenance

The synthetic root-trigger artifact is **Confirmed** to identify one held
cgroup member whose complete native root range is stable across two maps reads,
with full UID/starttime and cgroup revalidation. Its launch facts are bounded
correlation enums; the native relation is now attested by the schema-2 held
rendezvous, while `executable_provenance=linux-image-provenance-not-established`
remains explicit. It remains **Unknown** whether that Linux process is backed
by the path/stat/hash-rechecked staged Skyrim expectation or is the native root
owner in a live run; the runner does not hold the overlay executable for this
purpose. Static tests do not authorize a live run, release, ACK, graph read, or
Fixture B.

## 2026-08-24 - Live member-shape interpretation remains Unknown

The one authorized Fixture A diagnostic is **Confirmed** to produce a valid
structural refusal artifact, with 11 of 18 members carrying empty positions
and all argv0 relations classified `other`. It remains **Unknown** which
launcher/runtime component creates those shapes, whether any member is the
intended Skyrim owner, and whether a trusted structural launch-identity /
provenance design can establish unique ownership without parser relaxation. No
live result authorizes release, ACK, graph reads, native merge claims, retry,
or Fixture B.

## 2026-08-24 - Cmdline-shape live interpretation remains Unknown

The strict parser refusal and structural diagnostic schema are **Confirmed** by
synthetic evidence and one completed direct-child Fixture A diagnostic. That
run collected and validated the complete 18-member private artifact: 11
suffix-empty offenders and seven without empty positions; every argv0 relation
was `other`. It remains **Unknown** whether the runtime-generated empty
argument is an expected Proton/launcher shape or an unexpected process input,
and whether the observed structural shape is repeatable under future races or
deadline expiry. The artifact cannot establish executable provenance,
Windows/Linux PID equivalence, root ownership, native merge behavior, or graph
applicability. Static failure tests confirm that incomplete output residue is
rejected. No further live diagnostic or Fixture B run is authorized; the next
safe prerequisite is a static trusted structural launch-identity/provenance
design, not a blind retry.

## 2026-08-24 - Harmless final tracked-helper probe is live-confirmed

The bounded prefix-initialization artifact and explicit production refusal
boundary are **Confirmed** by synthetic tests and one final-repair live probe.
A first live probe was invalid
as bootstrap evidence because the diagnostic implementation applied a file
size limit to Proton itself; its private artifact records the resulting
`OSError: [Errno 27] File too large`. That limit was removed. Two corrected
live probes created complete fresh prefixes and recorded Proton status `0`,
but the existing verifier rejected the shell/wrapper identity before the
final `exec`-replacement repair. All three exact units were collected and no
Wine survivor remained.

The final-repair probe is now **Confirmed** once: capture
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516`, runtime
`runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`, and unit
`ogc-large-ref-merge-20260824T221053Z-1708499-20247.service` produced a strict
success artifact (SHA-256
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116`) and
ended `not-found/inactive/dead` with an absent cgroup and empty matching
process inventory. Here “no registry setup” means no runner-installed Skyrim
installed-path / `reg.exe` stage; Proton prefix initialization did create
normal Wine hives (`system.reg`, `user.reg`, and `userdef.reg`).

**Historical/superseded checkpoint:** The one post-probe controlled Fixture A
run is separately **Confirmed** as a bounded failure: admission and the held
root event validated, but census refused `proc cmdline contains an empty
argument`; no root census artifact, release ACK, or Fixture B result exists.
No further live retry was authorized from that result.
A deterministic `<staged-path>\0\0` synthetic payload reproduces this strict
refusal. Whether the runtime-generated empty argument is expected or
unexpected remains **Unknown**. The later completed cmdline-shape diagnostic
supersedes its “next experiment” wording; the current safe prerequisite is a
static trusted structural launch-identity/provenance design, not another prefix
or blind A/B run. The offline compiler remains cross-platform and
runtime-independent.

## 2026-08-24 - Root rendezvous does not establish graph applicability

The schema-1 root rendezvous and bounded cgroup census are **Confirmed** only
for the native contract and synthetic proc/cgroup fixtures. Controlled A
attempts reached the event but did not establish a candidate: Wine helper
maps raced/disappeared and no staged image mapping was observed. The
acceptance contract therefore requires a unique readable root owner plus
nonce-correlated launch metadata (`cmdline`, `comm`, `cwd`, and
nonce/mode/case/worldspace/hash/release env) under the trusted cgroup; these
self-reported fields do not establish executable provenance. Artifacts record
`staged_image_mapping=not-observed` and `executable_provenance=not-established`;
the staged image hash/device/inode remains separately attested. Until a
controlled A and then B run complete, live ownership is **Unknown**. The one
post-repair A run
`evidence-a-root-rendezvous-20260824` exited before registry/Skyrim logs and
reproduced a bounded `winedevice.exe` stop-timeout. The later lead-controlled
`captures/private/evidence-a-root-rendezvous-20260824-lead1` run also exited
before registry/Skyrim/capture artifacts, using runtime root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service`; one
`winedevice.exe` was boundedly SIGABRT/SIGKILL collected, and the final unit
was absent/empty with no survivor. This is the third consecutive post-repair
setup/lifecycle failure with final12 and the earlier A attempt; its cause is
**Unknown** and does not justify a B run. The completed cmdline-shape A is
diagnostic-only and does not satisfy this full ownership boundary; no full
identity A/B run is authorized.

The native `large-ref-root-release-ack` remains a required success boundary:
one monotonic deadline covers the bounded census and release, and a late or
missing nonce/root/case/hash-bound acknowledgement refuses. The smallest next
decisive experiment wording below is historical: prefix initialization and the
one cmdline-shape Fixture A diagnostic have completed. B remains gated and
further live retries are stopped; the next safe prerequisite is a static trusted
structural launch-identity/provenance design.

Even after identity, map coherence, allocator lifetime, Windows/Linux PID
equivalence, synchronization/lock state, freezer applicability, map iteration,
winner/merge/filter semantics, collision, CGID, grass generation, and output
accuracy remain **Unknown**. The rendezvous cannot authorize
`process_vm_readv`, `cgroup.freeze`, map traversal, or production use. The
Linux module is private oracle infrastructure; no offline CLI or core path may
depend on Wine, Proton, or Skyrim.

**Historical/superseded post-probe Fixture A attempt:** This earlier bounded
live result was the latest result at the time:
`captures/private/evidence-controlled-a-20260824T221053Z` and runtime
`runtime/private/large-ref-merge-20260824T221457Z-1710500` under unit
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service`. Admission and the
held root event validated, but the census refused `proc cmdline contains an
empty argument`; no accepted root/ACK artifact exists. Its unit ended
`not-found/inactive/dead` with no matching survivor. It is superseded by the
completed cmdline-shape Fixture A artifact recorded in F-171. The current next
safe prerequisite is a static trusted structural launch-identity/provenance
design, not a live retry.

## 2026-08-24 - Dynamic synthetic graph does not establish live applicability

The schema-2 fixture's root-first pointer chasing, raw replay, mandatory
graph-harness report, and direct graph recovery entry-point behavior are
**Confirmed** only for project-owned same-UID memory under the approved
transport (fresh final17 roots). Whether a live Skyrim/Wine process can be
authenticated, frozen as one coherent cgroup, and safely expose the same
allocator-owned graph remains **Unknown**. Windows PID versus Linux PID, Wine
multi-process membership, allocator lifetime, lock/synchronization,
merge/filter/attachment semantics, collision membership, CGID, generation,
and production acceptance remain **Unknown**. Final12/final13/final14/final15/final16 roots are
historical/superseded, not current evidence.

The exact padding-zero and count-prefixed-array framing rules are synthetic
fail-closed assumptions, not engine claims. The smallest next decisive
experiment is a separately authorized harmless non-proprietary target with
equivalent ownership/layout evidence and dynamically discovered frozen ranges;
this milestone does not authorize Skyrim, Wine, Gamescope, or modlist access.

## 2026-08-24 - Synthetic graph boundary and live applicability

> Superseded by the dynamic-discovery/raw-replay clarification above; retained
> for historical context.

The schema-2 graph fixture/decoder is **Confirmed** only as a project-owned
same-UID synthetic experiment. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` pins the declaration and container
field evidence cited in `docs/SOURCES.md`; it does not prove that a live
Skyrim/Wine allocation has identical allocator contents, map ownership,
lock/synchronization behavior, or safe process-memory permissions. Whether a
complete Skyrim process can be bound to this exact cgroup lease remains
**Unknown**.

The decoder's exact padding-zero and count-prefixed-array section framing are
synthetic fail-closed assumptions. Runtime array allocation size, duplicate
winner policy, merge/filter order, reverse-map policy, attachment timing,
neighborhood scope, collision membership, CGID, and grass generation remain
**Unknown**. The semantic output is diagnostic input to the existing runtime
map validator only; it does not clear `map-stability-unproven` or authorize a
ready/live event.

The smallest next decisive experiment is a separately authorized harmless
non-proprietary target that publishes an equivalent layout manifest and proves
one frozen multi-range capture while retaining all existing identity,
ownership, and no-production-gate boundaries. No Skyrim launch or modlist
access is implied by this synthetic milestone.

## 2026-08-24 - Applicability of harmless freeze transport to Skyrim

The exact fixture transport is **Confirmed** only for a same-UID project-owned
process under user systemd 259.8/cgroup v2. Whether the same exact target-unit
identity, freezer state, `process_vm_readv` permission, and manager-owned thaw
fallback remain available for a future Wine/Skyrim process is **Unknown**.
The repaired protocol's durable pre-freeze lease, descriptor-relative cgroup
writes, retained-lease/recovery-tombstone ordering,
strict snapshot/recovery revalidation, and forced-reader-SIGKILL recovery are
confirmed only by the four fresh `final4-*` roots recorded in the research
log. Earlier `final3-*`, `final2-*`, `final-*`, and
`rnam-freeze-repaired-*` roots are superseded/non-evidence. The relative-path
setup refusals are invocation evidence, not transport evidence.
Whether freezing the complete process/cgroup is sufficient to make all
`BGSLargeRefData` `BSTHashMap` members a coherent snapshot is **Unknown** until
a separately authorized non-proprietary target experiment exists. No game
address, map traversal, decoder, ready event, or production gate was changed.

## 0.3.67 synchronized RNAM/map snapshot after confirmed Fixture A/B admission

Fixture A and B each now have one **Confirmed** exact blocked admission with
the repaired eight-plugin order, zero light plugins, WRLD `05000800`, and the
order-dependent CELL FormIDs. The next decisive gate is a separately reviewed
synchronized RNAM/map snapshot. Live map stability, RNAM decoding/attachment,
merge/filter semantics, collision membership, CGID generation, grass
generation, accuracy, and throughput remain **Unknown**. A blocked admission
is not grass generation.

## 0.3.67 repaired Fixture A/B runtime identity

This entry records the pre-live **Inference/Hypothesis** checkpoint. The later
approved A/B admissions in F-164 promote the exact eight-plugin order, zero
light gate, WRLD `05000800`, and derived A/B CELL IDs to **Confirmed** runtime
evidence. The runtime event, not pre-launch Plugins.txt readback, remains
authoritative.

The engine-side load-order cause is no longer Unknown for these bounded cases:
the runtime events directly observed the repaired order. Broader launcher,
overlay, and map/RNAM behavior outside this admission-only contract remains
Unknown.

## 0.3.67 Fixture A load-order boundary (pre-live checkpoint)

One separately approved Fixture A attempt is **Confirmed** to reach the
structured refusal path but not admission. It reported
`full-plugin-count-mismatch` for `fixture-order-a`, expected 5 full plugins,
observed 8, and no map/ready/forbidden event. The exact unit was collected
with an empty cgroup, the retained root and ignored capture remain preserved,
and no project-owned process survived. Fixture B was not run at this pre-live
checkpoint. The exact runtime order and its launcher/overlay cause were then
unproven and **Unknown**. The confirmed count-eight observation and overlay
audit supported the bounded **Inference** that the eight full plugins were the
five canonical masters plus the three synthetic fixture plugins. F-164 records
the later bounded A/B runtime confirmation; map/RNAM semantics remain Unknown.

## 0.3.67 confirmed stock admission and retention

One separately approved stock-solitude run is **Confirmed** to emit exactly
one validator-accepted schema-1 admission record and complete exact cleanup
with exit 0. The record was `status=blocked` with
`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the canonical five full-plugin order; no forbidden map/ready
event was accepted. The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` remains intentionally
retained after device/inode-attested finalization. The transient unit was
collected with an empty cgroup and no project-owned process survived.

This confirms stock admission and harmless cleanup/retention transport only.
The blocked event and empty `cells[]` do not establish live RNAM map stability,
merge/filter/order, attachment, collision membership, grass generation, or
compiler throughput. Fixture A/B is the next separately gated base-master-aware
map-integration/validation milestone; no fixture or modlist was accessed.

## 0.3.67 historical root-retention command cause

The one authorized dummy attempt returned
`root-removal-command/remove-command-failed` after exact cleanup and zero
processes, but its service output suppressed the command diagnostic. The exact
historical cause is **Unknown**. Automatic root deletion is now removed: the
lifecycle validates exact cleanup and retained-root identity, then reports the
root without mutation. A same-UID replacement race at final name-based
deletion remains an unresolved parent-owned-GC design boundary; no unsafe
fallback is admitted.
At that earlier failed checkpoint no real retry was authorized. A later
separately approved probe is recorded below; no further probe is implied by
the historical failure evidence.

The opt-in harness now has both synthetic proof and one Confirmed harmless
host probe for exact unit collection and retained-root identity. The probe
does not establish Proton, Skyrim, stock-plugin, or map semantics; parent-owned
garbage collection remains unsupported. The retained root is intentionally
preserved for audit.

The expected transient-unit identity is now parent-authenticated in the
harness. A later separately approved probe exercised this boundary and
confirmed exact harmless unit collection and retained-root identity; it did
not establish Proton, Skyrim, stock-plugin, or map behavior. Any future
probe must still preserve all evidence on publication or collection mismatch.

## 0.3.67 capture-helper refusal cause

One controlled dummy run reached the descriptor-bound capture helper and
returned the closed `descriptor-bound scanner capture failed` refusal after
2.189 seconds. The unit was collected and its preserved root remains. A safe
anonymous-open capability check ruled out unsupported `O_TMPFILE` on the
earlier preserved filesystem, but the precise failing operation remains
**Unknown**. The new bounded ASCII/backslash-escaped refusal protocol travels
over a direct-child coprocess and improves diagnosis without
weakening cleanup or admitting live-map traversal. No additional
capture-helper diagnostic run was made in that earlier repair checkpoint.

## 0.3.67 capture-helper membership boundary

One later dummy run failed closed because an environment-less process in the
held cgroup was not yet authenticated as the capture helper. The exact PID
attribution is an **Inference**; the unit was collected and the preserved
`/tmp/ogc-scope-probe-4bk4b8h7` root remains. The repair authenticates helper
PID/starttime, UID, direct runner parentage, and cgroup membership before
scanner spawn. The old 2.176-second scanner cause and any general Proton
behavior remain **Unknown**; no additional membership-diagnostic run was made
in that earlier repair checkpoint.

## 0.3.67 dummy scope runtime-directory capability boundary

The one dummy scope run at unit
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service` failed at the
descriptor-bound cleanup scan because the pre-repair opt-in harness omitted
the runtime-directory FD (`status=2`, identity missing). That harness defect
is now repaired and synthetically covered. A later approved retained-root
probe is recorded in the first section above; it did not exercise this
production capture-helper failure path. The
previous 2.176-second scanner-cause result remains **Unknown**, and no game,
map, or Proton behavior is promoted from either result.

## 0.3.67 scanner-refusal detail boundary

One later approved dummy experiment **Confirmed** the closed cleanup refusal
`runner-cleanup/cleanup-prefix-scan/scan-failed` after 2.176 seconds. The
exact scanner cause remains **Unknown**; the unit was collected and no matching
process remained. Its preserved test root contains only diagnostics and the
dummy runtime. The bounded scanner-detail artifact and no-follow parent reader
are synthetic repairs. The later approved retained-root probe is recorded in
the first section above; it did not establish production scanner/map
semantics. No further runtime launch is implied by this evidence.

## 0.3.67 opt-in harness prelaunch boundary

One approved invocation failed before launch in 0.001 seconds with a confirmed
Python `Popen` keyword incompatibility (`capture_output` unsupported). No child,
transient unit, or process was created; the preserved prelaunch test root is
not runtime or cleanup evidence. The explicit-pipe fix is covered by a mocked
test. The corrected opt-in probe was subsequently run under separate
approval; its status-0 retained-root transport result is recorded in the
first section above. This does not establish game-runtime behavior.

## 0.3.67 scope-probe failure stage

One harmless transient-service probe failure is **Confirmed** at status 1,
but the failing phase and cleanup cause are **Unknown** because the pre-repair
test reported the subprocess assertion before reading its diagnostic and
temporary-directory cleanup erased that file. Journal and postchecks prove
only unit collection and absence of a surviving process/artifact. The
diagnostic-preserving harness repair was synthetic before the later probe.
The later separately approved probe is recorded in the first section above
and confirmed only harmless cleanup/collection/retention transport. Its
production scanner/map semantics remain **Unknown**; no further retry is
implied by this checkpoint.

The repaired harness does not attribute missing inner output to either outer
bootstrap or inner writer failure. It preserves original status/stderr and
refuses exact-unit cleanup without an authenticated allowlisted unit identity.
The later retained-root probe confirmed the harmless collection/retention
transport boundary; missing-diagnostic attribution remains **Unknown**.

## 0.3.67 cleanup ordering and FD boundary

The bounded tracked-child zombie reaper, external close-list boundary, and
exact stage/reason-pair schema are **Confirmed** by source and synthetic tests.
Whether the prior status-1 stock cleanup was caused by a just-signaled zombie
is only an **Inference**. The later retained-root probe confirmed the
harmless exact-prefix cleanup/collection/retention transport path, while
production Proton behavior and the historical scanner cause remain
**Unknown**. Preserved-root removal and parent-owned garbage collection are
not supported.

## 0.3.67 cleanup/runtime-retain stage

Closed cleanup-stage telemetry and descriptor-bound failure evidence are
**Confirmed** by source/tests. The prior validated stock admission returned
status 1 and preserved its runtime root, but it predates the telemetry and
cannot be assigned a closed failure code. One authorized harmless transient
cgroup dummy-child probe returned status 1 without a captured diagnostic, so
the exact historical failure stage remains **Unknown**. A later approved
retained-root probe **Confirmed** harmless cleanup, collection, and retention
transport, but did not classify that old failure or establish production
Proton behavior. Destructive root operation remains unsupported pending a
separately designed parent-owned GC boundary.
Admission/map/fixture semantics are unchanged; successful cleanup now reports
the exact retained root instead.

## 0.3.67 canonical stock-master order and cleanup

An earlier controlled stock run **Confirmed** indices 0–4 as exactly
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm`, with zero light plugins, through one validated blocked
admission event. The target-input hash still covers Skyrim.esm only, not all
five master files. That earlier runner returned status 1 because exact-prefix
cleanup did not prove zero ownership and preserved its runtime root. The later
confirmed stock run at the top completed exact cleanup/retention with exit 0.
Live map stability, merge/filter/order, attachment, collision membership, and
generation remain **Unknown**; Fixture A/B remains gated.

## 0.3.66 controlled stock refusal result

One approved stock run is now **Confirmed** to reach the structured refusal
path. It returned status 3 after exactly one validated
`full-plugin-count-mismatch` record (expected 2 full plugins, observed 5),
with no admission or map event. This proves the refusal instrumentation and
the narrow plugin-count gate only. It does not establish why five full plugins
are loaded, whether the test overlay/load-order is the intended one, or any
RNAM map behavior. The next experiment is a separately approved load-order
identity diagnosis; fixture A/B remains gated.

## 0.3.66 refusal-event boundary

The structured refusal schema, granular source gates, and separate runner
fast-fail path are **Confirmed** by synthetic tests and one controlled stock
run. Which other gate a real Skyrim 1.6.1170 process would report remains
**Unknown**. A validated refusal is not a successful admission and contains
no map content. Live map lifetime/synchronization, merge/filter/order,
attachment, collision membership, and generation remain **Unknown**.

The refusal identity shape is exact: `environment-runtime-identity` omits all
identity keys, every other structured reason requires the complete attestation,
and allocation/unknown-exception paths are literal fallback-only diagnostics.
They cannot produce a status-3 structured refusal record.

The existing allocation-free literal fallback is **Confirmed** for exception
paths by source-contract tests; allocation behavior of external SKSE logging
sinks is not independently proven, so structured emission remains inside the
normal `noexcept` containment boundary and failure to build it does not claim a
refusal. Following the observed count refusal, the smallest next runtime
experiment is a separately approved load-order/plugin-identity diagnosis,
stopping before any map access.

## 0.3.65 admission-only runtime boundary

The new mandatory launcher ownership boundary is **Confirmed** by synthetic
tests and a harmless `/bin/true` probe only. The pinned host rejects
`systemd-run --scope --wait` as an option combination, so the runner uses the
tested transient `--service-type=exec --wait --collect` equivalent and proves
the exact unique unified cgroup under the current user's `app.slice`. Whether
other user managers expose equivalent service/cgroup semantics remains
**Unknown**; unavailable or mismatched managers must fail closed rather than
fall back to global `/proc` scanning. The lifecycle resets scoped mode on
source and enables it only after held device/inode/path plus runner
PID/starttime revalidation; inherited cgroup variables cannot opt a legacy
runner in. Both scoped `cgroup.procs` readers consume bounded short reads to
EOF, and missing identity for an inside-cgroup member fails closed except for
the authenticated runner/scanner infrastructure. A real harmless bootstrap-
to-validate-and-hold probe recorded one collected transient unit. No new
Skyrim run was made for this checkpoint, so prior no-event/plugin-start
evidence is unchanged.

The new structured `large-ref-merge-admission` event and its exact stock/
fixture A/B identity checks are **Confirmed by source and synthetic tests**;
they do not yet establish that Skyrim emits the event from the real kDataLoaded
path. The approved effective stock smoke returned status 1 with no admission
event: its preserved capture has no `admission.jsonl`, `Summary.json`, or
`GrassOracle.log`, and its preserved root has an empty `skse64.log` while
`skse64_loader.log` reaches only `launching`. Exact-prefix cleanup refused
ambiguous process metadata, so both private root and capture remain. A prior
polling error-propagation defect then obscured the no-event result with a
direct-validator `Permission denied`; the invocation and failure propagation
are repaired to use `python3`. No fixture A/B run was authorized after this
failure. Even after admission,
live `BSTHashMap` node lifetime,
snapshot synchronization, merge/order, duplicate winners, CELL attachment,
collision membership, and Havok order remain **Unknown**. A blocked admission
event is not map evidence and must not clear `largeReferenceMergeUnknown`.

The runner's prior divergence from the validated REFR/collision launch
prerequisites is now corrected in source: Steam client-root propagation and a
dedicated-prefix registry-path readback are required before launch. The
correction uses one exact case-sensitive `installed path`/`REG_SZ` row and
decoded-value matching (UTF-8/UTF-16 accepted), and is **Confirmed** by focused
static/behavioral tests, but whether it caused the previous stock no-event
result is **Unknown**. The parity-gated follow-up also failed before launch;
fixtures remain gated on a validated stock event and exact cleanup.

The single fresh parity-gated stock attempt then failed before the
Gamescope/Skyrim launch during dedicated-prefix registry setup, with no
accepted exact `installed path` row and no runtime event. Exact-prefix cleanup
refused ambiguous process metadata and preserved the fresh root/capture. The
cause of that registry failure, and whether the parity harness can reach
Skyrim's plugin startup after a narrowly repaired registry boundary, remain
**Unknown**. No retry or fixture run is authorized by this evidence; the
smallest next step is a bounded registry-helper diagnosis followed by the
same one-stock gate, without weakening exact decoded-value or cleanup checks.

The earlier approved run on the scoped-ownership tree returned status 1 at
the pre-launch boundary. It produced no admission or game logs; its preserved
25-byte registry query artifact has SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6` and
decodes as `reg: Invalid system key.\r\n`. The direct Windows-side error is
**Confirmed**; the cmd/Wine parsing mechanism that produced it remains
**Unknown**. That earlier root and capture are preserved, while the later
fixed-batch run below confirms the repaired helper can produce the exact row
under a fresh Proton prefix. Fixture A/B remains gated.

The next fixed-batch stock attempt is **Confirmed** to clear registry setup:
the 187-byte fixed query script and 253-byte query/registry diagnostic produced
one exact decoded overlay row. It returned status 1 after 1,229.559 seconds
with SKSE, GrassOracle, and Gamescope logs present but no admission or summary
record. The validator therefore had no event to validate. Whether the plugin
reaches a valid admission emission under this launch environment remains
**Unknown**; the preserved root/capture remain available for diagnosis, and no
fixture/retry or map evidence is authorized.

A current read-only scan of the preserved root still encounters unrelated
unreadable `/proc/3089/environ` metadata and refuses cleanup. Whether future
hosts expose enough bounded metadata to classify all unrelated launchers
without blocking remains **Unknown**; no signal or removal is permitted.

The registry-helper diagnosis is now constrained to the Windows-side output
boundary: a fixed descriptor-created `query-installed-path.cmd` preserves the
full key/value operands and redirects both streams to a held output object
inside the dedicated prefix. It must produce one exact decoded row before any
runtime diagnostic is published. The preserved prior `reg: Invalid system
key.` response is direct **Confirmed** Windows-side evidence; the cmd/Wine
parsing mechanism remains **Unknown**. Outer Proton stdout is not evidence.
Cleanup remains **Unknown**
for any partial environment outside the tested synthetic cases; only a
clearly external non-Wine process with an external cwd and external sole value
may be ignored, while likely-Wine or ambiguous metadata still blocks cleanup.

## 0.3.64 WRLD RNAM runtime merge

The bounded `large-ref-merge` mode and seven-case fixture are **Confirmed
synthetic groundwork**. The mode validates the WRLD target at `kDataLoaded` but
stops at the explicit `map-stability-unproven` gate: it does not traverse live
`BGSLargeRefData` maps or emit runtime map content. CommonLib's declaration does
not prove node lifetime or thread ownership for a synchronized snapshot. The
engine's exact master/override traversal, duplicate winner, reverse-map order,
moved/deleted/disabled evaluation, or instant before native CELL attachment
therefore remain **Unknown**, as do fixture acceptance under Skyrim,
attachment membership/order, neighboring-cell scope, and collision-body
creation. Two earlier direct-loader Proton attempts are inconclusive launcher
diagnostics; the 0.3.65 effective Gamescope/INI/archive runner attempt is
documented above and produced no event.
The mode is not connected to offline physical-reference indexing or generation;
`largeReferenceMergeUnknown` remains a blocker. The smallest decisive next step
is a source-pinned synchronized snapshot/timing seam, followed by exactly one
stock smoke and then fixture A/B only after all gates pass.

The independent project hierarchy validator and production parser/resolver
confirm the generated fixture's type-0/1/4/5/6/8/9 nesting, signed XCLC-derived
labels, TES4 HEDR/master fields, and one-byte WRLD DATA. No external TES parser
or Skyrim load has accepted the intentionally minimal WRLD; optional EDID/FULL
and other defaults, and engine acceptance, remain **Unknown**. The generator's
pre-write bounds walk is not semantic legality evidence.

## 0.3.63 fixture-first observer boundary

The platform-neutral observer core and pinned Windows fixture compilation are
**Confirmed**. The core models only the values exposed through the Windows
`CONTEXT` debug-register contract: DR0-DR3, DR6, and DR7; DR4/DR5 are not
claimed. Controller-thread ownership, singleton VEH registration, bounded
request cancellation, early-entry drain, retained-disabled normalization, and
operation-specific rollback are covered by source and strict synthetic tests.
A fresh exact-prefix Proton 10.0 fixture diagnostic reached all 13 calls and
disarmed cleanly, but the instrumented fixture exited status 1 (expected
fail-closed assertions): a fixture-only lower-priority fallback
observed 26 exact entry/post traps with all delivered DR0-DR3/DR6/DR7 fields
zero, so the strict observer correctly rejected them and published no samples.
The exact-prefix cleanup still proved zero processes and removed only that
root. This is **Confirmed Proton compatibility-boundary evidence**, not native
Windows proof. Native Windows debug-register virtualization, VEH ordering,
debugger interaction, and general/production-context trap behavior remain
**Unknown**; the tested Proton fixture did confirm its exact RIP/RSP
relationships. The observer is not integrated into CollisionProbe; exact-three
ABI capture and arithmetic promotion remain prohibited. Skyrim task-thread
ownership remains **Unknown**.

The Proton/Wine delivery cause is not fully identified. Valve Wine revision
`b8fdff8e1f855b5276ec4ddca0f31b2792554322` separates cached debug-register
state from signal RIP/RSP and distinguishes remote context requests from host
ptrace operations, which is consistent with a remote-arm/owner-cache split;
the exact installed Proton embedded Wine revision remains **Unknown**. TF,
debugger, and other-DR causes cannot be excluded from owner TID/RIP/armed-state
alone, and `WINEDEBUG=+seh` is not a semantic contract. The next bounded test
is a native-Windows versus exact-installed-Proton one-site fixture comparing
remote-arm/self-arm with TF controls and WINEDEBUG unset/+seh. Strict DR6
authentication remains mandatory until that comparison.

## 0.3.62 runtime observer admission

The synthetic RIP-relative relocation contract is **Confirmed**, but the
generated context cave is deliberately not runtime-admitted. Its shared
install gate fails closed with `unwind-metadata-unproven` before allocation,
quiescence, patching, callback publication, or sampling because unwind metadata
for the RSP-changing/nested-call frame is not proven. Exact-three helper ABI
capture and arithmetic promotion therefore remain **Unknown** and prohibited.
The proposed owner-thread hardware-breakpoint plus allocation-free VEH design
in ADR-0052 is a **Hypothesis**; slot ownership, controller synchronization,
exception filtering, and failed-removal behavior require fixture-first proof.

## Isolated collision-runner Wine cleanup

The confirmed 44-process cleanup incident is addressed by an exact-prefix,
bounded `/proc` state machine and pidfd-only signaling after final identity
revalidation, plus earlier non-Skyrim lifecycle evidence. Process ownership
and zero-process proof are **Confirmed** for the tested host; identity-bound
runtime-root deletion is not. The current verifier refuses final `rmdir` and
retains the root because same-UID replacement cannot be ruled out by
descriptor/st_dev checks alone. Behavior for other Proton releases, proc
visibility policies, unreadable Wine descendants, and stale prefixes from
unrelated launches remains **Unknown**. No process-name or numeric-PID kill,
or normal Steam prefix cleanup, is permitted.

## Schema-20 helper ABI observer

The pinned helper identity and SetRotation call closure remain **Confirmed** by
the earlier static/runtime boundary. The corrected private-window audit now
confirms path-local helper input/output roles from the implementation, but
accepted runtime entry/exit ownership remains **Unknown**. The first ABI
attempt failed closed before installation. The typed
source diagnostic identifies helper entry `0xA89B70` as a RIP-relative
displaced instruction; the observer now has a bounded synthetic relocation
proof for that class, while the post-call site `0xBE6603` has a safe 7-byte
boundary. Relocation does not enable exact-three capture: the current context
cave is unconditionally rejected with `unwind-metadata-unproven` before any
runtime mutation.
The decoder's synthetic safety proof now also rejects CET protected-state
instructions except ENDBR landing markers, undefined/interrupt-return forms,
and TSX transaction instructions, matching the repository's conservative CFG
policy; this changes no runtime evidence.
The pinned Windows Release build and one window-only three-site diagnostic are
historical design evidence only; no accepted runtime capture exists. Before
promotion, implement and fixture-test ADR-0052's two free execute slots,
controller-thread install/restore, complete Windows-exposed DR0-DR3/DR6/DR7
save/restore, lock-free owner handshake, generation/reentrancy rules,
unrelated-exception pass-through,
and process-lifetime disabled state after failed handler removal. Actual
Skyrim task-thread exclusivity remains Unknown. The official Microsoft
SetThreadContext/GetThreadContext restrictions on self-targeting are
**Confirmed from documentation** and motivate the controller-thread boundary.
SIMD association, operation ordering, normalization, branches, FTZ/DAZ
behavior, and general domain remain **Unknown**. See
`docs/experiments/set-rotation-helper-abi-observer.md` and ADR-0049.

## Priority 0 - Blocks the full-accuracy replacement claim

1. Which other `DATA=0x1C` LAND records outside the four pinned Dawnguard Soul
   Cairn keys use the same initializer contract, and which records have
   parent-land-data or non-default WRLD conditions? ID `18788` is now
   **Confirmed** for the four exact records through its complete range and
   bounded direct callees (F-061); no generalization to arbitrary records is
   permitted without another exact record/state contract.
2. Within the confirmed ordinary INI setting route for
   `[Grass] fTexturePctThreshold`, does `SkyrimCustom.ini` override
   `Skyrim.ini` when both supply the key?
3. How do duplicate VTXT entries, quadrant borders, and neighboring LAND data
   affect the now-confirmed six-channel runtime alpha plane and 3x3 samples?
4. What are the non-primary ID `18754`/`18772` flag variants and deeper
   neighboring/non-LAND contracts behind wrappers `13344`-`13346`, now that the
   captured grass normal/color outputs, missing-VCLR fallback, and common
   normalizer ID `18829` are standalone?
5. Which unsupported legacy, nested-root, or noncanonical grass NIF layouts
   occur in real modlists beyond the now-closed 25-model Skyrim-plus-Update
   corpus?
6. When several NGIO duplicate shapes share one hash key, does native lookup
   reuse them in first-created order across quadrant resets, as the current
   deterministic assembler policy assumes?

## Priority 1 - Blocks arbitrary modlists

### Direct primitive collision semantics

The exact serialized catalog now covers four direct primitive leaves, but the
following remain **Unknown** and block any native collision/CGID promotion:

The authoring inventory now propagates this exact serialized coverage to
assets and placed references, but `serializedReady` in that parallel dimension
still means only that the bounded direct chain was retained. It does not make
the owner/reference locally convertible or query-ready.
The decoder's retained `unsupportedConstraints` chain is typed evidence with
an explicit non-ready aggregate status, not an exception to that boundary.

CMSD local geometry is now materialized only for assets demanded by an eligible
`directCellCandidate`; asset demand retains the raw prepass bit even for
structurally unavailable/non-ready assets, while each reference reports its
own eligible-bound demand. Valid sole-owner chains without asset demand are
explicitly `notDemanded` and consume no local geometry work. This is an
offline authoring workload policy, not evidence about which references Skyrim
actually attaches to a native scene. Native membership, MOPP execution,
transforms, and query behavior remain **Unknown**.

ADR-0030 additionally permits an explicit diagnostic-only demand for temporary
objects when `largeReferenceMergeUnknown` is the sole CELL blocker. The stock
census proves that 1,336 candidate-bearing exterior slices can be assembled,
but every successful slice retains that blocker and reports native completeness
false. Before exact generation can consume them, the project still needs the
native RNAM merge/attachment result, neighborhood scope, runtime filter-layer
mapping, missing owner/shape conversions (the first blocker in 4,966 stock
cells), and a bounded policy for the one over-limit stock cell.

- Skyrim/Havok unit conversion beyond F-128's one exact identity-rotation,
  unit-scale translated-capsule owner, and general primitive conversion/query
  semantics;
- filter and material mapping, rigid-body ownership, and owner/world transform
  composition;
- scene membership/order, wrapper/nested shape traversal, and overlap/ray
  behavior; and
- native numeric equivalence for primitive values and transforms.

List, transform, convex-transform, phantom, nested, and MOPP layouts remain
explicit unsupported in this bounded slice. The project must first obtain
primary runtime/source evidence for each missing layer; serialized Nifly field
order alone is insufficient.

0. Does Skyrim 1.6.1170's `TESObjectREFR::GetTransform` use one uniquely
   identifiable Euler order/handedness convention for collision placement?
   The opt-in ID-19753 probe and strict three-run comparator are implemented.
   One fresh corrected-schema launch was attempted after the runner's
   pre-existing-process guard was clear, but startup produced no completion
   record within the bounded wait and the runner failed closed while handling
   a missing `gamescope.log` failure artifact. That attempt is invalid/non-
   evidence; the default analyzer was not run and no second/third launch was
   attempted. The next step is a runner failure-path/startup correction before
   repeating three sequential fresh runs.
   The runner finalization contract was subsequently corrected and one fresh
   retry completed with a valid schema-2 record plus complete artifact and
   cleanup metadata. Its normalized status is `partial-code` with 295 samples,
   three ranges, complete direct-callee/sample-selection flags, but incomplete
   control-flow and target-range data. This is only one run, so the strict
   three-run analyzer and native promotion gate remain unrun; the conservative
   classifier boundary requires review before any further repeats.
   The archived three repeats have a genuinely noncommuting XYZ case but lack
   an X-only case. Their older records lack corrected control-flow metadata;
   conservative migration therefore leaves them partial/inconclusive. The
   corrected comparator reports one admissible matrix-equivalence class with
   two aliases and no exact class. X-only is an independent shape requirement
   and cannot resolve that alias. REFR-to-NiAV/root composition and
   collision-body transform identity remain separate Unknown layers. The
   runner detects identity/symlink replacement at its held-copy/write/launch
   and quarantine boundaries and leaves residue on a detected cleanup
   replacement; protection against an adversarial same-UID namespace race
   between path checks is explicitly Unknown. Oracle discovery conservatively
   rejects any observed symlink below its root. `proton-logs` is optional
   diagnostic output and is not part of the success hash manifest; only the
   required top-level artifacts are covered by that exact set.

   At the earlier instruction-boundary analyzer milestone, the existing
   private retry had not been reread and no follow-up runtime capture had yet
   been made. The Zydis analyzer removes the prior false partial caused solely
   by a reachable in-range `EB 0A` when its destination is a proven boundary,
   but this is **not** native evidence. Its reachable entry-only policy,
   fail-closed system/indirect/far edges, bounded direct-call closure, and
   treatment of unreachable range bytes are synthetic-test confirmed. Native
   Euler/REFR-to-body semantics remain **Unknown**.

   One post-edit 2026-08-21 controlled schema-2 capture is **Confirmed** as
   operational `partial-code` evidence: 295 samples, six normalized ranges,
   complete sample selection, and incomplete direct-callee/control-flow
   completeness. Both prior exact fallbacks were accepted; the
   `0x153B7A0..0x153B7F8` range still failed `branch_out_of_range` at reachable
   E9 tails targeting `0x153C450`, and no third range appeared. Bounded PE
   metadata confirms that target is covered by the exact unwind interval
   `0x153C450..0x153CD10`; it is not a leaf fallback. Loaded unwind lookup and
   post-edit tail closure remain **Unknown** until a future capture. External
   conditional branches remain conservative partial edges. Missing X-only
   input and zero exact matrix classes keep promotion blocked; no repeat was
   justified.

   The next fixture boundary is **Confirmed** offline: Tamriel worldspace
   `0x0000003C`, cell `(5,35)`, exact CELL `0x0000392C`, and exactly six
   allowlisted static REFR IDs with exact angle-bit inputs. The plugin and
   summarizer fail closed on missing, duplicate, changed, unreadable, or
   wrong-cell expected samples; unrelated runtime occupants never enter the
   allowlist. They use identity
   `tamriel-cell-0000392c-transform-set-v1`. The prior ready capture is not
   relabeled as this fixture. One final-source isolated capture now confirms
   exact runtime loading, all six samples, the complete five-part shape, seven
   complete code ranges, and 54/54 bounded native comparator bits. Two
   same-source repeats agree exactly, so the strict promotion gate is now true.

   The clean-room `native-refr-transform-f32-v1` comparator is synthetic-test
   **Confirmed** for its documented tiny/normal binary32 paths and exact
   matrix sequencing. Its finite normal-domain limit (`abs(v) < 10000.0f` for
   both logical lanes) is an intentional unsupported boundary, not evidence
   that Skyrim uses the same helper for every finite input. Archived run7--9
   tooling validation reached 2655/2655 exact matrix bits with zero reported
   error, but schema-1 migration keeps that historical result
   non-promotable. Three exact six-reference live runs now agree completely;
   the unimplemented large/table domain remains **Unknown**.

   The bounded normal-domain matrix construction is now independently ported
   to C++ and exact-bit tested against the promotion oracle (F-117). Placement
   retains those bits and fails closed outside the domain. This closes only
   REFR-local matrix construction: transpose/point application, NiAV and NIF
   owner composition, XSCL/translation order, collision-body/Havok conversion,
   CELL attachment, and scene/query membership remain **Unknown**.

1. How do the now-exact range/damage, switch, billboard, value, ordered, and
   multibound node fields affect active children, world transforms, culling,
   and collision-scene membership at runtime? Serialized layout and child-only
   relational topology are closed by F-086.
2. Which NIF `bhk*` shapes can appear in relevant exterior collision, and which
   project-authored primitive fixtures reproduce Havok capsule/box overlap and
   ray hit ordering closely enough for NGIO compatibility? F-121 confirms one
   identity-owner stock capsule's serialized-to-native field copying and the
   two runtime world-scale values. F-122 additionally confirms one non-identity
   owner rotation survives into runtime Ni local/world bits and observes the
   corresponding Havok columns within `2^-22`, but does not establish the
   conversion algorithm. The richer translated aspen fixture loses its
   collision owner during Demand. F-128 now confirms that one translated
   fixture's serialized rigid translation maps directly and bit-for-bit to
   native rigid-motion translation. Its owner translation times world scale
   produces the same bits but is only a correlation. The fixture's zero-XYZ,
   positive-W serialized rigid quaternion produces identity motion rotation.
   F-129 directly captures both native swept quaternions for four fixtures and
   confirms exact-three agreement, including signed-half output for a multi-
   node pond-fish owner. That fixture's composed owner transform and serialized
   rigid transform still predict the same native matrix/translation, while a
   straightforward matrix expression misses three pine04 diagonals. F-131's
   complementary controlled mutations now select owner rotation causally and
   disprove serialized rigid quaternion as the rotation source for the bounded
   pine fixture. F-132 confirms one exact positive-Z quarter-turn conversion
   and disproves direct row-to-column copying because the native motion matrix
   contains nonzero and one-ULP residuals. Every other nonidentity matrix,
   the general conversion arithmetic, and nested owner composition remain
   Unknown. F-133 proves pine04's residual matrix is reproduced exactly by
   native `hkpMotion::SetRotation` with the same captured quaternion, ruling
   out a separate loader-only matrix. F-134 resolves the exact two-adapter
   vtable closure and final implementation range. F-135 now confirms that
   the direct callee at RVA `0xA89B70` has one unwind-described range and a
   one-member complete reachable-flow closure, bound to call site `0xBE65FE`.
   The helper ABI, register ownership, SIMD/association sequence, and
   arithmetic remain unresolved. F-136 adds a schema-18 six-input through-path
   SetRotation observation with complete 12-lane matrix columns and explicit
   translation/restoration checks, but intentionally does not claim direct
   helper input/output ownership. A restorable helper-entry observer, helper
   ABI, register ownership, SIMD/association sequence, and general arithmetic
   remain unresolved. A private clean-room comparison fits 216/216 declared
   through-path matrix lanes, but conventional diagonal ordering and
   normalize-first variants miss 9 and 96 lanes respectively; this does not
   attribute the fit to the helper. F-137 extends the observer to 13 reviewed
   finite inputs and separates four named aggregate output candidates
   (124/156, 84/156, 72/156, and 67/156 matches). This remains through-path
   output discrimination only: helper ownership, ABI, hidden branches,
   FTZ/DAZ state, and general arithmetic remain Unknown. ADR-0048 therefore
   keeps all arithmetic and production wiring fail-closed. F-130 supplies a
   one-ULP
   translation discriminator: direct
   serialized rigid Y matches native, while component-wise binary32 owner Y
   times captured scale does not. Higher-precision causal alternatives,
   owner/reference composition, and all attached capsule filter/order behavior
   remain Unknown.
   F-123 confirms zero-tolerance native identity and rigid-
   motion AABB outputs for two pine fixtures. F-124's nonzero-translation
   transform uniquely selects `(translation + product2) + (product0 +
   product1)` among all 15 separate-rounded-multiply/add trees across those
   fixtures. Fused arithmetic is not independently excluded, and bounds are
   not contact/query evidence. The pinned dependency still does not define the
   local capsule CastRay input structure. F-125 uses a later pinned upstream
   layout to confirm it, the hidden-return Skyrim ABI, and exact local results
   for body-hit,
   miss, and cap-hit rays on two stock capsules. The conventional project
   analytic comparator matches their hit classes but differs by as much as 274
   ULP in hit fraction. F-126's isolated x86 SSE transcription closes that
   difference for all six controlled-host outcomes, including normals, but its
   hardware `RSQRTSS` estimate is not a CPU-independent contract. F-127 expands
   the exact controlled-host agreement to 18 outcomes and covers reverse cap,
   inside-start, oblique body, fixture-dependent near-axis body/cap selection,
   a clipped `0.25f` miss, and shortened-segment miss. Constructed tangencies,
   the exact parallel threshold, surface starts, zero-length/degenerate inputs,
   arbitrary capsules/rays, filtering, attachment, rotated/scaled world
   transforms, multiple-
   hit ordering, and scene equivalence remain Unknown.
3. How does Skyrim convert the now-exact serialized compressed-MOPP records
   into narrowed material arrays, inserted transform/big-triangle fields,
   runtime chunks, filters, and body links? How are MOPP instructions,
   compounds, nested transforms, nonuniform or negative scaling, and native
   query ordering then interpreted? The bounded loader-conversion experiment
   separates field mapping from those later Havok questions. F-092 now supplies
   two private serialized-ready dominant-chain inputs with differing rigid,
   MOPP, transform, and chunk summaries, and six direct `BSModelDB::Demand`
   captures agree on an unattached root/owner/rigid-body partial graph; one
   additional repeat differed in a diagnostic collision flag and is excluded.
   Each valid root reports runtime `hkpShapeType::kMOPP` and the exact
   headerless
   `hkScaledMoppBvTreeShape` vtable/RTTI identity (AE ID `240701`). The
   inherited `GetContainer` slot is callable and returns a stable readable
   container whose vtable RVA is `0xEE6360`, but that RVA matches neither the
   pinned `hkpShapeContainer` nor `hkpSingleShapeContainer` candidate. No
   child offset or scaled layout is therefore proven. The link-complete
   conversion, child ownership, post-processing path, and all field mappings
   remain Unknown; no guessed hook or cast is promoted. The subsequent 0.3.41
   loaded-code boundary found no audited runtime-function range for the exact
   GetContainer target (`0x0B21760`) and retained no in-module container
   identity in six fresh runs. The smallest next step is an exact loaded-code
   range source followed by two independent constructor/destructor/accessor
   paths; fixed-length scans and unknown virtual calls remain prohibited.
   A separate runner-controlled 4096-byte external observer then failed closed
   in three pre-hardening fresh opt-in attempts; those records are explicitly
   invalid/non-evidence. After held-directory transactions, launch-root
   UID/start-time binding with pidfd retention, complete process/thread
   descendant enumeration, prefix-variable, candidate PID, and executable
   device/inode gates were added, one fresh retry still failed closed before
   memory access with `expected one descendant image process, found 0` and no
   artifacts. Its decoder now rejects unknown/privileged/trap/system/far-return
   flow, and observer TERM handling has bounded KILL escalation. It did not
   match a global process by name. The smallest safe follow-up is a
   runner-owned PID handoff/supervision change that preserves all identity and
   canonical-overlay checks. Loaded bytes and complete leaf semantics remain
   Unknown.
   A separate metadata-only ownership census is now implemented and gated, but
   its one post-fix run sampled 173 times without an exact overlay-image map or
   prefix match (`no-exact-match`, zero candidates, 4,157 bounded churn skips;
   F-099). It therefore established no descendant, process-group, session,
   cgroup, or parent-chain relation. Whether the image is too short-lived,
   transiently/deleted-mapped, or metadata-inaccessible remains Unknown. A
   runner-created ownership primitive or pre-launch supervisor/cgroup scope is
   the smallest next experiment; global name matching remains prohibited.
   The scanner's later aggregate-budget, deadline, identity-race, and
   intermittent-stability hardening is synthetic-test validated but was not used
   for the recorded 173-sample result; that result remains historical diagnostic
   evidence only.
   F-101/F-118 close only the parser-neutral CMSD-local geometry formula
   boundary. The decoder preserves the explicit `0xFFFF` tool conventions and
   now resolves valid transform-table indices through a separately labeled
   project-normalized XYZW quaternion/translation formula. The controlled
   demand-filtered two-master census produces 41,162 local triangles from all
   205 attempted assets. Native quaternion conversion/arithmetic, shape scaling,
   rigid/NIF/REFR/world composition, materials/filters, shape keys, MOPP
   execution and ordering, scene membership, native triangle order, and query
   equivalence are still Unknown; `compressedMeshReconstructionUnknown`
   remains appropriate for those runtime semantics. F-119 subsequently closes
   the compact placement-summary storage prerequisite without raising limits:
   634 rows are project-normalized ready with 143,971 transformed triangles.
   Joining only eligible ready rows to their owning CELL's bounded collision
   scene, with correct cell/neighbor scope and ordering, is the next compiler
   prerequisite. The corpus-wide private JSON remains diagnostic and near its
   unchanged 512 MiB cap; generation must not depend on publishing it.
4. Which sex/race/equipment/template state selects ARMO and NPC_ world models,
   and which resulting bodies are present in the owning and active CELL scenes?
5. Which winning placed-reference types and enable/deletion states enter a
   LAND save-parent CELL's Havok world, and in what deterministic order?
6. In what exact order does Skyrim accumulate the now-losslessly decoded WRLD
   RNAM definitions, which occurrence wins reverse-map/duplicate conflicts, and
   how are moved/deleted references handled before the confirmed duplicate and
   outer-versus-containing-cell filter? How do parent worldspaces, persistent
   references, and the loaded neighborhood affect owner versus active CELL
   attachment and Havok availability?
7. Does a controlled runtime false-cliff fixture confirm that setting
   `GrassParam::fitsToSlope` before a later support failure persists through the
   recheck and subsequent candidates, as pinned source implies?
8. What runtime hit/body order is observed for the pinned NGIO capsule path,
   especially where its selected `hitObject` and highest-Z `hitPos` differ?
9. Does the installed NGIO-NG `1.6.3` binary reproduce the audited commit's
   behavior, including the source defect that leaves `RayCastMode` at default
   one after reading the INI value into another setting?
10. What does the installed binary do for ray-disabled/cliffs-enabled settings,
   where pinned source leaves the hook's `hitCliff` output uninitialized?
11. What asset precedence rules must be reconstructed outside MO2/Vortex?
12. How do Seasons of Skyrim substitutions alter LAND, LTEX, GRAS, references,
   and collision assets?

## Priority 2 - Performance and compatibility

1. Can cells be processed fully independently after boundary dependencies are known?
2. Can simultaneous grass jobs interleave the now-confirmed process-global RNG,
   and does every generation context use the same coordinate-product reseed?
3. Which intermediate terrain and mesh data are safe to cache by content hash?
4. Is the now-implemented normalized triangle/BVH backend and its ray-only
   scene-provider seam semantically sufficient, or are exact primitive overlap
   behaviors required? F-098/F-102 cover deterministic geometry/query and
   synthetic provider behavior only; native scene membership, primitive
   overlap, collector ordering, endpoint/backface rules, and engine
   equivalence remain Unknown. The provider intentionally returns unsupported
   for phantom, texture, and visual-shape operations.
5. Beyond the confirmed effective texture/GNAM/type insertion and quadrant-group
   order, which cross-cell/file ordering constraints matter to Skyrim and
   DynDOLOD consumers?
6. What should happen when a mod supplies malformed or unsupported collision?
7. For the CGID per-group triangle total, does native cache loading/rendering
   behave identically with canonical zero and with the apparent intended
   `NIF triangleCount * instanceCount` value? The observed stock nonzero factor
   is constructor-uninitialized allocator state and must not be emulated.
8. Does native generation publish a four-byte zero-type CGID for a cell with no
   selected grass parameters, or omit the leaf? The current offline generator
   writes the valid four-byte document and labels that policy unverified. The
   [controlled native discriminator](experiments/cgid-empty-cell-publication.md)
   is designed but has not run under the current host's closed launch gate.
The former Priority-2 item 9 is resolved only as a deliberate offline policy by
F-090 and ADR-0016: `--resume-identical` reuses a planned leaf only after exact
canonical-byte preflight and final revalidation, while missing leaves use
create-new publication. Native Skyrim resume behavior remains unknown, as do
hostile-race-proof path handles and any native cache reuse semantics.
