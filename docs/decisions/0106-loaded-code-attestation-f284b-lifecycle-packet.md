# ADR 0106: native F-284B admission and fixture-only shell wrapper

Date: 2026-08-31

## F-284C production-shaped sealed staging boundary (2026-09-01)

**Decision:** add only an explicitly opt-in, test-linked staging mode after
the accepted native snapshot → user-manager → held-bwrap → sealed-lifecycle
boundary. Native code owns the closed 35-label map: the accepted 23 joined
labels plus 12 fixed private/artifact identities. The service enters the
actual cgroup and descriptor-broker lock path, creates fresh descriptor-
rooted runtime/capture leaves under exact private parents, stages and
re-verifies the fixed surface, and runs shared exact-prefix cleanup against
one inert child. Public native `--launch` remains literal gate 0 and the
shell wrapper remains fixture-only/typed-refusal.

**Confirmed:** two distinct exact units crossed the real local systemd 259
manager and held bwrap, observed their service cgroup, acquired the shared
lock, created and removed fresh parent-root leaves, emitted deterministic
`runtime_launched:false`, `staging_integration:true`,
`retry_performed:false`, proved zero synthetic-prefix survivors, and were
reaped/collected exactly. Missing input and the complete 35-slot malformed
map matrix refused before manager I/O; hostile startup fixtures and
post-snapshot public mutation produced no marker. Gamescope and Proton are
authenticated fixed inputs but deliberately not staged or executed.

**Boundary:** `/usr`, `/bin`, `/lib*`, `/etc`, Python, systemd, and bwrap are
broad trusted-host read-only execution surfaces, not sealed or confidential.
This does not establish production runtime cgroup ownership, real Proton/Wine
prefix cleanup, loaded-code attestation, modlist compatibility, or production
wiring; those remain **Unknown**. The broad `/usr`, `/bin`, `/lib*`, `/etc`,
Python, systemd, and bwrap surfaces are trusted host read-only execution
surfaces, not sealed or confidential. Temporary staging leaves are removed
under the exact private parents; no private bytes are stored in repository
evidence.

Current Release identity is 77,624 bytes, mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`, with
no ELF Build ID. The current manifest SHA-256 is
`12be71ea304f469591ad43eb6089700523ceace687e89261d0006b608fa9ba3f`.

## Historical/superseded - Joined manager-to-bwrap sealed lifecycle boundary (2026-08-31)

**Decision:** retain the native snapshot barrier as the sole authority and
add only a test-linked, explicitly opt-in joined proof. The fixed manifest and
20 component descriptors cross one uniquely named transient user service with
an embedded sealed verifier and an authenticated held `/usr/bin/bwrap`
descriptor. The service accepts exactly 23 ordered names with fixed digest
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`, verifies
project seals and identities, then executes bwrap from `/proc/self/fd/N` and
the existing sealed `f284b_fixture_lifecycle` from read-only `/sealed` mounts.
The lifecycle creates a fixed private `/prefix/data/prefix`, scans a
synthetic prefix-identity process, proves zero survivors, and has joined
completion and output-holder timeout modes after the sealed barrier. Four
fixed prefix-failure modes (child-before-ready, stall-before-release,
no-done, scanner-failure) also cross that barrier and typed-refuse with
bounded exact-child cleanup.

**Rationale:** this joins already accepted boundaries without adding a public
launch path or mutable helper trust root. Private tmpfs roots and the existing
bounded control-group/EOF/collection boundary prove inert service teardown.
The host `/usr`, `/bin`, `/lib*`, `/etc`, Python, systemd, and bwrap surfaces
are broad trusted-host execution inputs, not sealed or confidential. The
native public gate remains literal `0`; runtime lifecycle/cgroup/prefix
cleanup and loaded-code attestation remain deferred.

**Confirmed (opt-in live evidence):** two normal units plus joined completion
and output-holder timeout units crossed the manager, executed the sealed
lifecycle with deterministic role output and `runtime_launched:false`, emitted
their descendant markers from inside that lifecycle, and were exactly
collected after output EOF and direct client reap. The synthetic prefix scanner
observed the fixed identity process and then returned zero survivors. Four
additional joined units (child-before-ready, stall-before-release, no-done,
scanner-failure) crossed the same 23-descriptor chain and returned typed
refusal with no final lifecycle terminal or FIFO residue; these are distinct
from the service-level output-holder timeout.
Public-tree mutation, hostile startup files, high-FD, and malformed joined-map
tests produced no markers and no manager I/O for negative cases.

**Confirmed (correction):** joined cases retain a dedicated hostile fixture
callback through exact unit collection and assert real Bash/Python/exported
function marker paths remain absent in every joined mode. Prefix ownership observation is gated by
private ready/release/done FIFOs and a direct child reap, so the zero-survivor
scan is ordered after an explicit handshake rather than a sleep duration. The
parent pre-opens all endpoints read/write and uses held descriptors for bounded
I/O; scanner helpers receive none. Failure cleanup TERM-polls and, if needed,
KILL-escalates the exact direct child, waits once exit/zombie is established
(the unreaped child prevents PID reuse), then closes and verifies FIFO removal.

**Unknown:** production runtime wiring, real prefix/cgroup ownership cleanup,
runtime descendants, other-manager portability, private inputs, and loaded
bytes remain unobserved. No runtime or unrelated user unit was accessed.
The historical/superseded checkpoint Release bootstrap was 73,528 bytes, mode
`0755`,
SHA-256 `aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`,
with no ELF Build ID.

## Historical/superseded - Live-but-inert user-manager transport contract

**Decision:** add a test-only, explicitly opt-in transport proof after the
native snapshot barrier. Native code owns the fixed descriptor map and sends
the manifest, 20 generated components, and one embedded sealed verifier to a
single collision-resistant transient user service using repeated
`OpenFile=/proc/<caller-pid>/fd/N:<fixed-name>:read-only` properties. The
service must receive exactly the ordered `LISTEN_PID`, `LISTEN_FDS`, and
`LISTEN_FDNAMES` contract and verify all four memfd seals, UID/mode/size/SHA
identities, the fixed name-set digest
`a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`, and the
absence of project-root paths or hostile startup state.

**Rationale:** systemd 259's manager-opened `OpenFile=` descriptors provide a
real user-manager boundary while preserving sealed file descriptions. The
caller retains all descriptors through manager admission, authenticates and
executes the host client from held root-owned descriptors, prechecks the exact
unit as `not-found`, and uses `Type=exec`, `KillMode=control-group`, bounded
timeouts, `--collect`, and exact-unit post-run collection. The service is
inert and hardened (`PrivateTmp`, `ProtectHome`, `ProtectSystem=strict`,
`PrivateNetwork`, `NoNewPrivileges`, restrictive umask); `/usr`, `/bin`,
`/lib*`, `/etc`, systemd clients, and Python remain broad trusted-host
surfaces, not sealed project inputs or confidentiality boundaries.

**Confirmed (opt-in synthetic live evidence):** the public synthetic tree is
mutated after native snapshot; real hostile Bash/Python startup fixtures stay
present through two service executions with no markers. The verifier returns
the deterministic 22-descriptor terminal, the two units are distinct, client
EOF/reap and exact `not-found` collection are observed, and the negative
map/unit/source validator refuses missing, duplicate, reordered, swapped,
extra, unsealed, wrong-size/hash, unregistered, stale-source, and malformed
unit cases without manager I/O.
Fixed test-only service verifier modes cover both a forked child that exits
normally and an outliving child that holds output. The bounded timeout path
kills/stops only the generated unit, requires EOF, and verifies exact
collection before returning typed timeout evidence.

**Unknown / boundary:** this proves only this host's inert descriptor
transport and cleanup. It does not wire production lifecycle/helper sources,
runtime cgroup/prefix cleanup, or any Steam/Proton/Wine/Gamescope/Skyrim
launch. Native public gate `0` and wrapper refusals remain unchanged; no
runtime, Fluorine, private input, private run root, or unrelated user unit was
accessed.

## Historical/superseded - Phase 2 sealed lifecycle contract

**Decision:** extend the test-only authenticated namespace seam with a closed,
versioned F-284B sealed-lifecycle contract. Native code derives all mounts
from the generated 20-component identity table and accepts descriptors only
in that exact order with the fixed mode/size/SHA-256/seal identities. It
invokes the existing `f284b_fixture_lifecycle` entry from the sealed
lifecycle shell; the entry sources the sealed observer/cgroup,
process-lifecycle, and LAND shells and executes the packet, runner,
descriptor-I/O broker, fixture-safe root helper, fake child, normalizer plus
sealed contract/spec dependency, writers, and scanner/capture. No caller
chooses a label, path, role, hash, size, or destination, and no public-tree or
sibling fallback exists after snapshot. Unsafe/source-only roles are
explicitly classified `validated-only` or refused.

**Rationale:** executing the existing fixture through the same sealed map
proves the migration boundary without introducing a second trust root or
enabling production launch. The bwrap namespace remains an inert proof with
private tmpfs roots and broad trusted-host read-only `/usr`, `/bin`, `/lib`,
`/lib64`, and `/etc` surfaces. Those trusted host paths are not sealed or
confidential; namespace-provided `/proc` and `/dev` are plumbing, not project
sources. Native public `--launch` remains literal gate `0`;
wrapper public actions remain typed refusals/fixture-only.

**Confirmed (offline/process-free):** full-tree mutation/replacement and
descriptor-map attacks refuse or preserve exact sealed output; hostile startup
fixtures remain present without markers; packet/runner/broker/root-helper/
fake-child/normalizer/writer/scanner roles execute from sealed mounts and
observer shells are sourced from them. Bounded EOF/reap/group cleanup proves
only the inert proof tree, not production cgroup/prefix cleanup.

**Unknown:** production lifecycle/helper wiring, live manager transport,
runtime cleanup, Proton/Wine/Gamescope/Skyrim behavior, private inputs, and
loaded bytes remain unobserved. Historical checkpoint artifact was 73,528 bytes, mode `0755`,
SHA-256 `e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`,
without an ELF Build ID; native/configured CTest are `1/1` and `52/52`.

## Historical/superseded - Phase 2 process-free authenticated namespace proof

**Decision:** keep the native snapshot barrier one-way and add a test-only
executor that accepts only sealed component/verifier descriptors plus an
authenticated bwrap descriptor. It executes bwrap via `/proc/self/fd/N` with
an empty environment, closes unlisted descriptors, and uses a tmpfs root,
unshared/new-session/parent-death semantics, broad trusted-host read-only
execution surfaces needed by Python, private tmpfs `/home`, `/prefix`, and
`/runtime`, and read-only descriptor-backed mounts for the manifest and all 20
fixed project components. The host `/usr`, `/bin`, `/lib`, `/lib64`, `/etc`,
`/proc`, and `/dev` surfaces are not sealed or a confidentiality sandbox. No
project root is mounted or passed to the verifier. The authenticated builder's
mount grammar is closed at this API boundary to
`/sealed/<single-safe-name>` using ASCII letters, digits, `.`, `_`, and `-`;
it rejects nested/traversal, host/runtime, duplicate, and unsealed overlays.

**Rationale:** an authenticated held descriptor is the sole executable bwrap
identity after native admission; re-opening its public path would reintroduce
a replacement window. The verifier is itself a sealed snapshot run in
isolated Python and checks declared identities, read-only mount behavior,
private roots, clean startup state, project-path absence, and descriptor
closure. Normal and forced-timeout verifier fixtures spawn descendants which
retain the output pipe; the parent requires EOF and an empty proof process
group, reports typed timeout/child refusal, and reaps the child. This proves
only inert proof-tree cleanup, not production cgroup/prefix cleanup. The
initial trusted artifact assumption remains the reviewed native ELF; it does
not self-bless its own bytes.

**Confirmed (offline/process-free):** bubblewrap 0.11.0 executes the inert
proof on the installed host. Full-tree mutation/replacement, high-FD,
substitution/unsealed/duplicate/traversal/missing descriptor, hostile
environment/startup fixtures, and bounded descendant timeout/EOF/reap tests
pass. Native public `--launch` remains gate-0 status `3` and does not call
this seam; shell public actions remain typed refusals/fixture-only. No runtime
or private root was launched.

**Unknown / residual:** this decision verifies sealed snapshots but does not
claim production helper/lifecycle migration or wire production runtime
helpers, user-systemd, Proton/Wine/Gamescope, Skyrim, or loaded-byte
attestation. Those live behaviors and final production namespace integration
remain **Unknown** and require a later reviewed change; gate `0` is unchanged.

The historical checkpoint deterministic Release artifact was 73,528 bytes, mode `0755`,
SHA-256
`14ad73698feb95eb936c321383dc6663eb577df5e01e89a7cdf91c87588e8010`, with no
ELF Build ID. Native/configured CTest are `1/1` and `52/52`; focused
F-284B/runner/v8 is `58/58`; two clean path-distinct Release builds compare
byte-for-byte equal.

## Historical/superseded - Phase 1 immutable bootstrap correction

**Decision:** make the standalone native `ogc_f284b_bootstrap` the reviewed
launch-boundary entry for F-284B admission actions. It clears the inherited
environment before interpreted code, embeds build-generated relative
identities for the manifest and 20 project components, snapshots those files
to bounded SHA-256 memfds, applies all four write/grow/shrink/seal protections,
and passes only sealed descriptors to the packet's
`/usr/bin/python3 -I /proc/self/fd/N` invocation. The packet validates the
sealed descriptor map and has no immutable-mode sibling-path fallback. The
shell runner is fixture-only: its public actions immediately typed-refuse and
never probe or execute the native artifact; only explicit fake-child and
fixture-lifecycle actions retain the legacy path.

**Rationale:** the running reviewed ELF is the initial trust anchor; it does
not self-bless a mutable shell/Python pathname. CMake regenerates the fixed
downstream identities when reviewed inputs change and disables build-id/time
metadata. Native gate-0 launch authenticates the same set, then refuses before
roots or runtime children. The sealed command builder is construction-only and
does not execute bwrap.

**Confirmed (offline/process-free):** native CTest is `1/1`; the focused
F-284B/runner/v8 suite is `58/58`; clean release rebuilds are byte
identical. Snapshot barriers cover same-inode and public-leaf mutation,
bounded size, high descriptors, identity/digest, seal, mount, and hostile
environment cases. The synthetic full-project native test covers all three
project-root actions, public packet/manifest mutation after snapshot, sealed
packet output retention, and zero unlisted descriptors after closure. Wrapper
missing/noncanonical/stale canonical-looking artifact refusal is also covered;
the wrapper never probes those paths. The canonical
native source build identity is recorded in the Phase-1 experiment; built
binaries are not repository material.

**Historical Phase-1 blocker:** the prior held-FD behavior was
replacement-resistant but not immutable. Lifecycle, broker continuation,
observer/cgroup/scanner/capture, root helper, writer, normalizer dependency,
and final synthetic-child execution still require sealed snapshot migration,
followed by the private bubblewrap static launch namespace at that checkpoint.
The current process-free proof is recorded above. Gate `0` remains literal.
No runtime, systemd, Steam, Proton, Wine, Gamescope, Skyrim, or private run
root was launched or inspected.

## Historical/superseded native bootstrap and sealed snapshot boundary

**Historical/superseded decision:** the earlier Linux-only standalone native
bootstrap was kept outside
the cross-platform compiler/plugin dependency graph. The bootstrap is the
future root for fixed admission modes and clears hostile shell environment
influence before any interpreted helper. Authenticated project inputs are
copied to sealed memfds, and the future static surface is represented by a
descriptor-only bwrap command with private tmpfs writable roots. The command
is not executed and the launch gate remains `0`.

**Historical/superseded validation:** native bootstrap CTest `1/1`; configured
offline CTest `52/52`; focused F-284B/runner/v8 `56/56`. Live namespace and runtime
behavior remain **Unknown**.
The then-current historical shell runner was 7,319 bytes /
`0ee8945867f4e029630301b069957eaf2b7ace994814e40cc349bb0bf02b730a`, and the
manifest is 9,975 bytes /
`13bb4a71b9363428c8a799e063dfc7dad9204c638eb4889093141364e1baff93`.
The held lifecycle is 95,336 bytes /
`23e773eee3f7c7b75498fc0b0d1bb112a51b6d7f667738da5d65c3befbb37c46`.

## Consolidated held-surface correction

**Decision:** keep F-284B's future owner boundary closed and bind every
project helper and staged launch input to retained descriptors. A held packet
is the only packet execution surface; point-of-use checks cover helper
size/hash/device/inode identity, direct Proton/Gamescope inputs, and the full
descriptor-relative staged overlay. This avoids a mutable-path fallback while
leaving the literal launch gate at `0`.

**Confirmed (process-free validation):** focused F-284B/runner/v8 is `56/56`,
shared observer tests are `99/99` with one opt-in real-scope skip, synthetic-
only broad selection is `820/820` with six ordinary skips, and offline CTest
is `51/51`. The synthetic selection omitted the four real-input modules
`tests.test_get_land_texture_static_ir`,
`tests.test_get_land_texture_zydis_ir`,
`tests.test_get_land_texture_pe_correspondence`, and
`tests.test_land_texture_selection_v7`, plus the five prohibited live systemd
IDs listed in CHANGELOG. No runtime was launched; an earlier broad selection
read a private versionlib path read-only and made no mutation, so it is not
used as evidence. Older same-day F-284B entries below are historical and
superseded by this current decision record.

**Unknown:** live user-manager transport, Proton descendants, activation,
and loaded bytes remain unverified.

## Registered descriptor-I/O broker continuation

**Confirmed (offline/process-free):** the inner lock continuation reuses the
manifest-authenticated descriptor-I/O FD already registered by the helper
hold pass and revalidates its identity before `lock-exec`. This preserves the
existing narrow FD sanitizer contract; no redundant unregistered hold or
broader allowlist is introduced. The integration regression proves the
registered descriptor executes after broker sanitization while an
unregistered duplicate and unrelated inherited FD close.

Focused F-284B is `34/34`; combined coverage is `187/187` with one opt-in
real-scope skip; safe discovery is `880/880` with 15 skips after excluding
five prohibited live user-systemd RNAM tests; offline CTest is `51/51`.
No runtime was launched and the literal gate remains `0`. Live manager
descriptor transport, Proton descendants, and loaded bytes remain
**Unknown**.

## Validation amendment

**Confirmed (process-free):** repeated scanner-helper authentication uses
bounded `pread` hashing of held descriptors, preventing a first validation
from changing the offset observed by the actual scanner child. The final
child boundary is exercised with `env -i`: after the public observer lifecycle
leaf is replaced, the held lifecycle is sourced, all sensitive helper FDs are
closed, and only the authenticated capture/runtime/overlay and
Gamescope/Proton descriptors remain usable. Focused F-284B is `33/33`, the
combined suite is `186/186` with one opt-in real-scope skip, safe Python is
`879/879` with 15 skips after five prohibited live RNAM tests were excluded,
and offline CTest is `51/51`.

This remains process-free evidence. Live user-manager re-exec, Proton/
wineserver reparenting, prefix cleanup, and loader compatibility are
**Unknown**; the literal launch gate stays `0`.

## Historical/superseded - F-284B repair boundary

The source-authentication boundary is descriptor-only for the future owner:
the packet and observer helpers are held before use, the service-side runner
is checked against the runner component identity reported by held packet
output, and observer sourcing rejects missing held descriptors. The lock
continuation uses the descriptor broker and retains its parent/lock FDs.
This avoids recursive runner/lifecycle hashes and prevents a post-preflight
same-size runner replacement from being accepted by a fresh pathname hash.
These guarantees are process-free only; the launch gate remains zero until
independent review of the live user-manager boundary.

## Historical/superseded - Prior shell-owned decision

**Historical/superseded:** the prior design kept schema-8 launch admission in
the shell boundary and bound it to one authenticated F-284B manifest. The
packet validates project helper identities,
private dependency identities, the fixed loaded-code target, descriptor-rooted
overlay/publication layout, no activation file, exact environment intent, and
the reviewed cgroup plus dedicated-prefix/pidfd ownership protocol.

The current reviewed admission entry is the direct
`build/offline/ogc_f284b_bootstrap` ELF; the convenience wrapper's public
`--preflight`, `--print-command`, and `--launch` actions are typed refusals and
never validate or execute a native candidate. Only explicit fake-child and
fixture-lifecycle actions remain available through that wrapper.

The nominal real action in the prior design remained closed before root or child creation. The
Python runner's former process-group real path has been removed; fake-child
mode is process-free test infrastructure and cannot produce native evidence.
The source-only shell lifecycle contains the future cgroup/prefix orchestration
but its gate remains zero. A later reviewed implementation may enable one run
only after it sources the established observer cgroup bootstrap/validator,
process lifecycle, and exact-prefix scanner, holds their identities, and proves
bounded cleanup and zero survivors.

## Rationale and boundary

Proton and wineserver descendants can reparent outside a Python process-group
boundary. The v6/v7 observer machinery already defines the safer cgroup and
prefix ownership protocol, including authenticated PID/starttime and pidfd
operations. F-284B therefore packages and authenticates that boundary instead
of maintaining a second lifecycle implementation. This milestone proves only
the packet and refusal gates; it does not prove systemd bootstrap, runtime
overlay resolution, loader compatibility, native log production, or loaded
bytes.

The manifest is intentionally nonrecursive: its external DLL/package and
private-input identities are authenticated by the future runner, while the
packet's own source identities and manifest digest are checked independently.
No absolute private path, proprietary binary, or runtime capture is tracked.

## Evidence

**Confirmed (process-free):** packet/manifest validation, deterministic
preflight and command printing, identity-mutation refusal, closed launch
before root creation, existing fake/native publication separation, and
existing observer stub/fixture tests. **Unknown:** all live cgroup, Proton,
prefix, loader, and loaded-module behavior. Production integration remains
false.

**Confirmed (process-free post-capture finalizer):** the shell state machine
performs measured cleanup exactly once before its guarded fallback. A setup or
native-log failure with no durable native terminal publishes malformed runner
and lifecycle records. A durable native terminal followed by envelope or
publication failure publishes only typed runner failure and no lifecycle, so a
partial transaction cannot be normalized as a coherent native result.
