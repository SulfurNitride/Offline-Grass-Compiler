# Offline Grass Compiler: research history

This was the project README until v1.0.0. It is kept unchanged, apart from
link paths, as a record of earlier research checkpoints.


For the current build instructions, supported compiler behavior, and next work,
start with the [project checkpoint](STATUS-2026-10.md). The research entries below
include historical checkpoints from the previous development machine.

## F-284C production-shaped sealed staging boundary (2026-09-01)

**Confirmed (explicit opt-in live synthetic evidence):** the test-linked
F-284C executor authenticates the fixed 12-label private/artifact set and
carries all 35 descriptors (the accepted 23 joined descriptors plus those
12 labels) through the local systemd 259 user manager and authenticated held
`/usr/bin/bwrap`. The service observes its actual cgroup, acquires the real
descriptor-broker lock, creates fresh descriptor-rooted runtime and capture
leaves under the exact private parents, stages and re-attests the fixed
production-shaped overlay/runtime surface, and runs the shared exact-prefix
scanner/cleanup boundary against an inert synthetic child. Two distinct exact
units completed with `runtime_launched:false`, `staging_integration:true`,
`retry_performed:false`, zero survivors, client EOF/reap, exact unit
collection, and removal of both fresh parent leaves. Gamescope and Proton are
authenticated fixed inputs but are not staged or executed; the public tree is
mutated after snapshot and retained hostile startup fixtures leave no marker.

**Boundary:** this is a test-linked, opt-in, runtime-free staging proof. The
host `/usr`, `/bin`, `/lib*`, `/etc`, Python, systemd, and bwrap surfaces are
broad trusted-host read-only execution surfaces, not sealed or confidential.
The accepted result proves only this inert service cgroup/lock/root/surface/
synthetic-prefix cleanup path. Real runtime cgroup ownership, production
Proton/Wine prefix cleanup, loaded-code attestation, modlist/private-input
compatibility, and production launch wiring remain **Unknown**. Native
`--launch` remains gate `0` (status `3`), and the shell wrapper remains
typed-refusal/fixture-only.

Current canonical Release artifact is 77,624 bytes, mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`, with no
ELF Build ID; two clean path-distinct Release builds are byte-identical. The
current manifest is 9,976 bytes / SHA-256
`12be71ea304f469591ad43eb6089700523ceace687e89261d0006b608fa9ba3f`.
Current lifecycle and descriptor-I/O pins are respectively
`aeebc310b8ddaebec5295388d0904650407dc09aafff2a18d0857ef6335a21be` and
`080a1978d189fa93461291609e5de007a388d356a14de617612fd7fd36fea401`; the
fixture-only shell wrapper is
`d20b2f207698c7bb81001ca864384ac28b727ba5bad145c9d82c757d04b862a4`.

## Historical/superseded - F-284B joined live-but-inert sealed lifecycle proof (2026-08-31)

**Confirmed (explicit opt-in synthetic evidence):** the test-linked native
executor snapshots the manifest and all 20 fixed project components, then
crosses the local systemd 259 per-user manager with those sealed descriptors,
an embedded sealed verifier, and one natively authenticated held
`/usr/bin/bwrap` descriptor. The service receives exactly 23 ordered names
(`manifest`, the 20 generated component labels, `verifier`, `bwrap`) with
name-set SHA-256
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`.
It validates all project seals/UID/modes/sizes/digests, validates the held
bwrap bytes/mode/size/digest, clears hostile environment influence, and
executes bwrap only through `/proc/self/fd/N`.

Bubblewrap creates the established private tmpfs `/home`, `/prefix`, and
`/runtime` roots and read-only `/sealed/<fixed-label>` mounts, then runs the
existing sealed `f284b_fixture_lifecycle`. The deterministic terminal reports
`runtime_launched:false` and the exact executed/sourced/validated-only/refused
role sets. The service uses `Type=exec`, `KillMode=control-group`, bounded
timeouts, `--collect`, `PrivateTmp`, `ProtectHome`, `ProtectSystem=strict`,
`PrivateNetwork`, `NoNewPrivileges`, and restrictive umask. `/usr`, `/bin`,
`/lib*`, `/etc`, Python, systemd clients, and bwrap are broad trusted-host
execution surfaces, not sealed inputs or a confidentiality sandbox.

**Confirmed (barrier/cleanup):** public component and manifest mutation after
snapshot does not alter lifecycle output; retained hostile Bash/Python startup
fixtures leave no marker. Two normal repetitions, one fork-completion case,
and one outliving output-holder timeout case use distinct exact-scoped units
and prove manager admission, sealed lifecycle execution, output EOF, direct
client reap, and post-run `not-found` collection. Inside the joined bwrap
namespace, the sealed lifecycle creates a private `/prefix/data/prefix`,
writes a fixed marker through descriptor I/O, starts a synthetic process
carrying the fixed prefix identities, and the sealed scanner observes it before
a second scan proves zero survivors. Completion and timeout markers prove
these descendant cases occur after the joined lifecycle barrier; timeout is
bounded-killed and collected. Four additional joined prefix failure modes
(child-before-ready, stall-before-release, no-done, and scanner-failure) cross
the same 23-descriptor manager/bwrap/sealed-lifecycle chain and each returns a
typed refusal with client EOF/reap, exact unit collection, no final lifecycle
terminal, and no FIFO residue. These failures are distinct from the generic
service output-holder timeout. Malformed joined maps (missing, duplicate,
reordered, swapped, wrong verifier size/digest, invalid bwrap,
high-FD) refuse before manager I/O. No runtime, Steam, Proton, Wine,
Gamescope, Skyrim, Fluorine, private input, private run root, or unrelated
user unit was launched, inspected, or modified. Production `--launch` remains
gate `0` (status `3`); this joined executor is absent from default CTest.

The joined mutation callback creates real `BASH_ENV`/`ENV`, exported-function,
and `sitecustomize.py` fixtures whose joined-specific marker paths remain
present through exact unit collection; all normal, completion, timeout, and
four prefix-failure cases assert those markers remain absent. Prefix observation uses private
`/runtime` ready/release/done FIFOs: the parent opens every endpoint read/write
before creating the child, then uses only held descriptors for bounded
reads/writes; the scanner receives no handshake descriptors. On every failure
the exact direct child is TERM-polled, KILL-escalated if needed, and waited
once exit/zombie is established (the unreaped direct child prevents PID reuse),
then all FIFO descriptors are closed and paths are unlinked and checked. The
child signals only after establishing its exact cwd and initial prefix
environment, and the second scan runs only after release, done acknowledgement,
and direct reap. No sleep duration is used to order the prefix scan.

**Unknown / boundary:** this retires only the process-free joined transport
and sealed-helper prerequisite on this host. Production runtime wiring,
real cgroup/prefix cleanup, loaded-code attestation, runtime descendants,
other-manager portability, and private-input compatibility remain **Unknown**.

Historical/superseded checkpoint Release artifact was 73,528 bytes, mode
`0755`, SHA-256
`aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`, with no
ELF Build ID; two clean path-distinct Release builds are byte-identical. The
current manifest is 9,976 bytes / SHA-256
`46e8f6e87246c3aca9e3611c8d63b5ab99f30cb1d09a93df0784d0b8b34936cd`, and
the fixed lifecycle and shell-runner pins are respectively
`8a69df289a114ef1dc64d033f4da7b9e5423e5aa00e7b59ab8e7b56fa0c163e7` and
`2a7ec76a35d155658271902fbd8770b91efffc27df77a627c0b26f04551fd9e2`.

## Historical/superseded - F-284B live-but-inert user-manager sealed-descriptor transport (2026-08-31)

**Confirmed (opt-in synthetic live proof):** the native test-linked transport
snapshots the manifest and all 20 fixed project components, then crosses the
actual systemd 259 per-user manager boundary through one uniquely named
transient `Type=exec` service. Each `OpenFile=/proc/<caller-pid>/fd/N:name:read-only`
entry is opened by the manager and arrives as the exact ordered
`LISTEN_PID`/`LISTEN_FDS`/`LISTEN_FDNAMES` descriptor contract. The service
verifier runs from an embedded sealed snapshot and confirms 22 descriptors,
fixed name-set digest
`a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`, all
four memfd seals, exact UID/mode/size/SHA identities, clean environment,
absence of project-root arguments, and `runtime_launched=false`.

The proof uses a fixed clean client/service environment, `/usr/bin/python3 -I`,
`PrivateTmp`, `ProtectHome`, `ProtectSystem=strict`, `PrivateNetwork`,
`NoNewPrivileges`, `UMask=0077`, `KillMode=control-group`, bounded timeouts,
and `--collect`. Pre-creation collision checks and post-run `not-found` checks
target only the generated unit. Public-tree mutation/replacement and hostile
`PATH`, `BASH_ENV`, `ENV`, `CDPATH`, `SHELLOPTS`, `BASHOPTS`, `PYTHONPATH`,
`PYTHONHOME`, and exported-function state leave no marker and do not alter the
sealed bytes. Missing, duplicate, reordered, extra, swapped, unsealed,
wrong-size, wrong-digest, unregistered, stale-FD-source, and invalid-unit
maps refuse in the test-only validator without creating a unit. The live proof
completed twice with distinct units; output EOF, direct client reap, and exact
unit collection were confirmed. Fixed test-only verifier fixtures also fork a
short-lived child and an outliving output-holder; the normal case completes,
while the bounded timeout kills and collects only the exact unit and observes
pipe closure. This is a controlled inert transport proof,
not production lifecycle wiring, cgroup/prefix cleanup, or runtime launch.

The manager client binaries are pinned root-owned host tools for this proof:
`/usr/bin/systemd-run` is 103,128 bytes with SHA-256
`19ec11bf309a5df0a38328f03947f024937f2b22d09bcff0bfe7512eded37b02`, and
`/usr/bin/systemctl` is 326,512 bytes with SHA-256
`1829004af3ea13fff8146b8accef95156f9c81902b60c42a51f5a9c8d143a8b6`.
These are trusted host execution surfaces, not sealed project inputs.
Default offline CTest remains `52/52`; focused F-284B/runner/v8 remains
`58/58`; the live executable is opt-in and not registered with default CTest.
Native public `--launch` remains gate `0` and the shell wrapper remains a
typed refusal/fixture-only convenience. No Steam, Proton, Wine, Gamescope,
Skyrim, Fluorine, private input, or private run root was launched or inspected.
Production runtime namespace wiring and live runtime behavior remain
**Unknown**.

The historical canonical Release artifact was 73,528 bytes, mode `0755`,
SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`, with no
ELF Build ID. The embedded verifier is 4,625 bytes /
`cc0fa59ed05f6d087e93cb59eaa93d7f05fd932036a24bf22f4c21838118f466`; its
native launcher is 1,480 bytes /
`20e2bc68dfabe9d1828568971134033811a3524daafbc9fd0fda41ccfb8a7789`.

## Historical/superseded - F-284B Phase 2 process-free static namespace proof (2026-08-31)

**Confirmed (offline/process-free):** the test-linked native core executes
the existing `f284b_fixture_lifecycle` entry from the fixed sealed component
map inside the authenticated root-owned `/usr/bin/bwrap` descriptor. Sealed
mode sources the cgroup/observer/lifecycle/LAND shells and executes the
packet, runner, descriptor broker, fixture-safe root helper, fake child,
normalizer plus its sealed contract/spec dependency, outcome/lifecycle
writers, and prefix scanner/capture from fixed `/sealed/<label>` mounts. It
never reopens or derives authority from the public project root after the
native barrier. Source/data-only roles are reported `validated-only`; the
fixture-only shell runner's public actions remain intentionally refused.
The namespace has an empty tmpfs root, private tmpfs `/home`, `/prefix`, and
`/runtime`, and broad trusted-host read-only execution surfaces `/usr`,
`/bin`, `/lib`, `/lib64`, and `/etc`. Those trusted host paths are not sealed
or a confidentiality sandbox; namespace-provided `/proc` and `/dev` are
plumbing, not project sources. Only the manifest and 20 project components
are sealed descriptor mounts. The builder accepts only
`/sealed/<single-safe-name>` destinations and rejects traversal, nested,
host/runtime, duplicate, and unsealed overlays. The project root is not
mounted or passed to the namespace.

The synthetic native barrier mutates/replaces every public component after
snapshot, including packet, manifest, lifecycle, broker, observer, scanner,
capture, root helper, writers, normalizer dependency, and final fixture
sources; sealed lifecycle output remains deterministic and malicious markers
never run. Missing, duplicate, swapped, wrong-size/hash, unsealed, and
unregistered descriptor maps refuse before fixture execution. Normal and
forced-timeout descendants hold the output pipe; success requires EOF, direct
reap, and an empty proof process group. This proves inert proof-tree cleanup
only, not production cgroup/prefix cleanup. Native public `--launch` remains
gate-0 refusal (`3`) and does not invoke the namespace; the shell wrapper
remains fixture-only typed refusal. This test-only seam proves process-free
sealed helper/lifecycle migration, not runtime integration. No runtime, user-systemd,
Steam, Proton, Wine, Gamescope, Skyrim, or private run root was launched or
inspected; live runtime behavior and production namespace wiring remain
**Unknown**.

Historical checkpoint canonical Release artifact: 73,528 bytes, mode
`0755`, SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`; no ELF
Build ID. Two clean path-distinct Release builds are byte-identical. Historical
checkpoint source pins were runner 4,868 bytes /
`1e927f5fbb70b9822d6f63bcf7c5dc8f6e669f62e13836b77300b7ac80c1afee`, packet
22,850 bytes /
`bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13`, lifecycle
104,270 bytes /
`7a4684c0f4bcc71a2557780a417e3abe29a190f13f456f3f503266df5bd19b84`, and
manifest 9,976 bytes /
`e7a7c72b26e240896bc3cadf8c3cddc771754f7802b75dd83087a6bd7e3cc966`.

## Historical/superseded - F-284B native clean bootstrap and sealed snapshots (2026-08-31)

**Confirmed (offline/process-free):** the Linux-only standalone
`build/offline/ogc_f284b_bootstrap` ELF is the sole reviewed admission entry
for `--preflight`, `--print-command`, and gate-0 `--launch`. It clears hostile
environment influence before interpreted code, snapshots the manifest and all
20 project helpers into bounded SHA-256 memfds sealed with
`F_SEAL_WRITE|F_SEAL_GROW|F_SEAL_SHRINK|F_SEAL_SEAL`, and executes the packet
only as `/usr/bin/python3 -I /proc/self/fd/N`. The shell runner is
convenience-only: its three public actions immediately emit a typed refusal
(2, 2, and 3 respectively) and never probe or execute a native candidate;
only explicit `--fake-child` and `--fixture-lifecycle` fixtures remain.

Native bootstrap CTest is `1/1`; the configured offline CTest is `52/52`;
focused F-284B/runner/v8 is `58/58`.
No runtime, user-systemd harness, Steam, Proton, Wine, Gamescope, Skyrim, or
private run root was launched or inspected. Runtime loaded bytes and private
namespace compatibility remain **Unknown**; gate `0` remains literal.

Historical/superseded canonical Release artifact at that Phase-1 checkpoint:
72,952 bytes, mode
`0755`, SHA-256
`70baa88b410c59bc0dd1a9b44097263b904909e9ab11b6a88e6759eb27866a14`;
no ELF Build ID. Historical source pins at that checkpoint were shell runner 4,867 bytes /
`11da5a7bd5bd9c224ef0447f832d6e9972125ca59ab334b3c6843fd806d71fcc`, packet
20,825 bytes /
`d2dd2c72198e8339ff6424d7d775d980b0ca3d2d502004b37fd514bcd71fdd54`, held
lifecycle 95,336 bytes /
`b98acfd2f886a27f7cf225b5a9929b9a63743c06cc73f24d7959fa34ed1cb714`, and
manifest 9,975 bytes /
`28c418ce9d1b4f88169dfefc893663f2867b6c365980fbbfa0e1017e80679499`.

All older same-day F-284B artifact/source identities and counts below are
historical/superseded; they are not current packet authority.

## Historical/superseded - F-284B consolidated held-surface correction (2026-08-31)

**Confirmed (offline/process-free):** the dormant F-284B branch now routes
packet execution and project-helper use through held, identity-bound
descriptors, revalidates Proton/Gamescope at the execution boundary, and
attests the complete staged surface before and after the child boundary. The
literal real-launch gate remains `0`; no runtime, user-systemd harness, or
private root was launched.

Focused F-284B/runner/v8 coverage is `56/56`; shared observer regressions are
`99/99` with one opt-in real-scope skip; existing offline CTest is `51/51`.
The synthetic-only broad selection is `820/820` with six ordinary skips. It
omits the four real-input GetLandTexture modules and the v7 module because
their broader discovery surface can exercise private-path LAND validation;
the five prohibited live user-systemd test IDs were also excluded. The prior
generic discovery counts are superseded and are not evidence for this packet.

Current process-free identities are lifecycle `95314` bytes,
`9a206951bb662ff87735258443fd8fc61f03a44cd65e7a2b51267f7f46d6f311`; shell
runner `6966` bytes,
`267fc8d7ecab42b36bb7e8931c8118637285e699a31ba82c1bb330e0afe3b281`; packet
`17476` bytes,
`bb17879f5997c7915aac0f23d4784bcc3eef7f4628c70aae5e1221927724cc44`; and
manifest `9975` bytes,
`c094a054b032464efc26e439ff2f6925768d88465627118cac9f4544a1639ed9`.
Live manager transport, Proton descendants, and loaded bytes remain
**Unknown**.

## Historical/superseded - F-284B broker continuation correction (2026-08-31)

**Confirmed (offline/process-free):** the inner lock continuation now reuses
the already registered authenticated descriptor-I/O FD; an unregistered
duplicate cannot survive broker sanitization. Focused F-284B is `34/34`, the
combined observer/LAND/F-284B/v8 suite is `187/187` with one opt-in real-scope
skip, safe Python discovery is `880/880` with 15 skips after five prohibited
live user-systemd RNAM tests were excluded, and offline CTest is `51/51`.
The launch gate remains literal `0`; no runtime or user-systemd harness was
launched. Live manager transport, Proton descendants, and loaded bytes are
**Unknown**.

## Historical/superseded - F-284B held-descriptor validation (2026-08-31)

**Confirmed (offline/process-free):** F-284B now validates the descriptor-mode
prefix scanner through both held scanner helpers using offset-independent
bounded hashing. Its production-shaped `env -i` child sources the held
observer lifecycle after a public-leaf replacement, closes the complete
sensitive descriptor set, and retains only capture/runtime/overlay and
Gamescope/Proton descriptors. Focused F-284B is `33/33`; the combined suite is
`186/186` with one opt-in real-scope skip; safe Python discovery is `879/879`
with 15 skips after explicitly excluding five prohibited live user-systemd
RNAM tests; offline CTest is `51/51`.

The launch gate remains literal `0`; no runtime or user-systemd harness was
launched. Live service re-exec, Proton/wineserver descendants, overlay
compatibility, and loaded bytes remain **Unknown**.

## Historical/superseded - Loaded-code attestation boundary (2026-08-31, F-284)

The standalone CLI now contains a separate schema-8, one-shot loaded-code
attestation mode. It authenticates role `loaded-code-01`, repetition `1`, the
AE `1.6.1170.0` target RVA `0x1A0450`, and exactly 349 in-memory bytes, then
publishes only a digest and closed match/mismatch/readability result. The
normalizer requires complete authenticated logger framing and rejects JSON-
only or v7 records. The former wrapper preflight/fake lifecycle was
process-free, and its nominal `--launch` was refused before root creation;
those wrapper-mode claims are historical. The current reviewed Phase-1 entry
is the direct `build/offline/ogc_f284b_bootstrap` ELF; the convenience wrapper's
public actions are typed refusals and only explicit fake-child and
fixture-lifecycle actions remain. The native direct entry's preflight and
print modes are the current process-free path and create no roots; its launch
mode remains closed before root creation. No real launch was executed.

Loaded-byte correspondence remains **Unknown** until that one reviewed run
after the lifecycle boundary is integrated and independently reviewed.
This mode does not claim or implement LAND selection; production integration
remains false.

## Historical/superseded - F-284B launch-readiness packet (2026-08-31)

**Confirmed (process-free repair):** future observer sources are retained
authenticated descriptors rather than mutable project-path fallbacks. The
service runner digest is bound to held packet/manifest output, and lock
continuation descriptors survive the actual broker exec. Focused repair
coverage is `24/24`; the launch gate remains closed and no runtime or
user-systemd harness was launched.

The earlier shell-owned F-284B packet validated the exact helper/dependency
manifest and declared the reviewed cgroup plus dedicated-prefix/pidfd
ownership boundary. This retained shell-admission description is
historical/superseded. The current reviewed Phase-1 entry is the direct
`build/offline/ogc_f284b_bootstrap` ELF; the convenience wrapper's public
actions are typed refusals and only explicit fixtures remain. This packet is
process-free readiness evidence only; it does not establish loader
compatibility, live bytes, or LAND selection.

The native record binds a stable contract digest rather than a self-referential
plugin file hash. The pinned Windows builder produced a process-free
`GrassOracle.dll` (mode `0755`, size `1527296`, SHA-256
`3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b`) and
matching package (mode `0644`, size `522312`, SHA-256
`6c9b2be34d6ebad1e4eccb93f945f6568b4d1fc90933b76636fbcecc5b7cbdba`). A
future reviewed boundary may record the external DLL digest in the envelope;
the current nominal launch remains closed.

**Confirmed (process-free admission correction):** the future shell vector now
requires canonical non-symlink source paths, exact fixed manifest hashes,
sizes, modes, and owner classes before scope bootstrap and repeats the same
34-value validation inside the cgroup boundary. The inner public re-exec
receives the exact review token as a bounded argv field across `env -i` and
sets it only after marker validation. The former Python direct-real/process
group path is removed; no runtime was launched.

The future shell state machine has a guarded post-capture finalizer: after
exactly-once measured cleanup, setup/native-log failures publish malformed
runner and lifecycle records, while later envelope/publication failure after a
durable native terminal publishes runner-only typed failure. Focused F-284B/
F-284/v8 coverage is `43/43`; safe discovery is `870/870` with 15 skips after
five prohibited user-systemd/real-scope tests were excluded. Existing offline
CTest is `51/51`, and the fresh schema-8 subset is `3/3`. This remains
process-free launch-readiness evidence; the gate is closed.

## Current LAND content-provenance boundary (2026-08-31, F-280)

The standalone CLI now includes the offline-only v0.3.76/schema-7 v7
synthetic TX00 content-fingerprint experiment. It mechanically derives a
121344-byte fixture from v5, adds three project-owned relative paths, and
generates three authenticated 136-byte BC1/DXT1 DDS inputs. This is bounded
provenance evidence only; it is not a sampler or selection rule. The v7 shell
runner can exercise its full lifecycle with a project-owned fake child while
fresh private roots and terminal evidence are checked. One independently
authorized real run exited before producing native output; its private
metadata is retained and documented as a bounded failure. The v7 runner now
projects the frozen v2-v6 owner-only XDG bridge and publishes typed
terminal-first failure evidence for early/missing/invalid native output. Fresh
roots are role-bound to one identical capture/runtime basename. After root
authentication, child-facing overlay/prefix, activation, environment, log,
cleanup, and publication paths are rooted at supervisor-held descriptors;
public leaves are identity checkpoints only. Finalizer rc `0` is complete, rc
`1` is validated native refusal, and rc `2`/`3`/`4` are publication-integrity
failures that suppress lifecycle output; malformed fallback outcome-writer
failure is specifically rc `4`. Descriptor activation containment uses one
exact lexical `/proc/<supervisor>/fd/<fd>` anchor and the closed Plugins.txt
suffix. The Bash create/hold sequence is a
bounded detect-and-refuse protocol, not an adversarial-scheduler atomicity
claim. Descriptor-rooted runtime compatibility remains Unknown; a new real
run still requires independent review and explicit authorization.

The reviewed run-02 reached the v7 native gate and produced a schema-7
`other-content` refusal with zero observations. The production normalizer
authenticates the exact bounded logger framing and validates that raw log
read-only. This closes the inexpensive TX00 content-provenance route for this
fixture only; anonymous content/source and general LAND selection behavior
remain Unknown. No run-03 repetition is recommended without a new hypothesis.
The safe Python suite passed `771/771` with seven skips; only the prohibited
user-systemd harness tests were excluded.

## Static GetLandTexture recovery (2026-08-31, F-282)

The descriptor-only Zydis 4.1.1 helper and authenticated Python supervisor
now attempt reachable decoding of the exact 349-byte AE function interval.
The sealed-input, held-helper result is deterministic but refuses at offset
`4` with `decode-failed`; it contains no instruction or CFG facts. The
production descriptor now hashes the actual sealed 349-byte payload before
semantic decoding, so an asserted canonical digest cannot authenticate
different bytes. The canonical result is [the F-282 spec](../tools/get_land_texture_zydis_ir_spec.json),
and evaluation remains `selection=not-admitted` with production integration
false. **Confirmed:** the authenticated on-disk interval is not a valid
contiguous x64 function body at offset `4`. **Unknown:** whether this is an
on-disk/loaded-code representation gap, DRM/packing/transformation, or an
unresolved Address Library meaning; no cause is asserted. This advances
static investigation only: no helper target, selector rule, or runtime
behavior is inferred. The subsequent bounded on-disk-to-loaded-code
correspondence audit is documented in the F-283 section below.
The focused F-282 suite is `9/9`; safe full Python discovery is `823/823`
with 11 prohibited user-systemd harness skips. No release/plugin/runtime
artifact was changed; only the ignored F-282 helper was rebuilt.

## On-disk PE correspondence (2026-08-31, F-283)

The bounded offline PE audit authenticates the same AE image, Address Library
mapping, and `.pdata` interval used by F-281/F-282. The target is raw-backed
by one executable section; preferred-base section mapping preserves the exact
349-byte interval digest, and none of the counted x64 base-relocation spans
overlaps it. The bounded import, base-relocation, load-config, IAT, and
delay-import directory inventory also finds no target overlap.

**Confirmed:** ordinary PE section mapping and base relocations cannot explain
the invalid target sequence within this stated scope. **Unknown:** actual
live loaded bytes, other loader/transformation mechanisms, and the
on-disk/loaded correspondence. The evaluator remains
`selection=not-admitted` with production integration false; this is not a
general LAND sampler claim. No runtime or run-03 was performed. The next
smallest question is one newly reviewed minimal loaded-code byte attestation,
not a blind repetition.

## Function reconstruction boundary (2026-08-31, F-281A)

The first offline static milestone authenticates Skyrim AE `1.6.1170.0`
`TES::GetLandTexture` through the pinned CommonLib declaration/relocation,
Address Library IDs `13348`/`13349`, and the exact `.pdata` interval
`0x1A0450..0x1A05AD` (349 bytes). The tracked semantic IR contains only
bounded categories and the canonical validator rejects identity, coverage,
control-flow, and effect mutations. The authenticated `/usr/bin/objdump`
invocation runs against an owner-only sealed memfd containing the already
authenticated image; the sealed descriptor is revalidated after the child
boundary. It returns a bounded listing in which the target begins
with an undecodable instruction. The evaluator is therefore deliberately
structural-only and production integration remains false; no texture is
selected. The next decisive action is an independently reviewed instruction
decoder that can authenticate this exact target window, not a guessed helper
or selector rule.
This is static evidence, not a runtime or general LAND-selection claim.

The focused static suite is `21/21` (including analyzer, validator, decoder
boundary, and v7 bridge regressions); the safe process-free Python discovery
run is `814/814` with 11 skips: prohibited user-systemd harnesses were
disabled and existing environment-gated tests remained skipped.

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
without starting Skyrim. All 15,648 primary-LAND jobs reached logical
placement readiness in that controlled run. A later input audit found 101
unresolved effective LTEX slots across 37 CWTestHold jobs, all pointing to
absent `skyrim.esm:000844`. Generation now refuses those jobs by default; the
project's grassless interpretation requires an explicit comparison opt-in.
Native texture fallback remains unknown.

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
`dist/GrassOracle-0.3.76.zip`.

The current development LAND diagnostic is v0.3.76 schema-7 v7. It derives a
mechanically checked v5 fixture with three project-authored TX00 paths and
stages three authenticated synthetic BC1/DXT1 inputs. It classifies only
bounded anonymous nested-content provenance; it does not claim or implement
Skyrim's LAND selection semantics. The single retained real attempt produced
no native terminal or observation; TX00/DDS runtime behavior remains Unknown.
The v7 launch gate remains review- and authorization-controlled for one future
run; fake-child lifecycle tests never start a runtime process.

The development-only `large-ref-merge` mode (0.3.73) is a separately gated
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
not runtime/map evidence. **Unknown residual:** a descendant that leaves the
held cgroup before its first membership snapshot or deliberately launches into
another user-systemd unit is outside the scanner's discoverability proof;
membership revalidation, pidfd checks, unit collection, and zero in-scope
survivor proof do not claim impossible containment.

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
The full selector's versioned schema-10 output additionally reports only
bounded direct diagnostic-candidate counters, including serialized capsule
target-relation counts and retained primitive semantic-blocker aggregates;
the opt-in nested diagnostic is schema 11. A null target or exact selected
owner target is admitted, while a different AV target is a typed refusal. No
target relation is treated as native ownership, and neither mode reports
derived per-asset words. The `--catalog-only` schema-3 contract remains
unchanged.
The `--catalog-only` schema-3 contract remains unchanged.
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

The schema-24 m00 discriminator is a separate, exact public-matrix diagnostic.
The stale first role is retained/excluded; three rebuilt-plugin m00 roles and a
pine05 absence control subsequently passed held validation and clean teardown.
Its versioned 36-candidate family returned no exact candidate, so native m00
operation order remains **Unknown/refused**. This does not generalize matrix
conversion or connect to providers, compile plans, CGID, or GUI generation.

The historical development-only
`--capture-motion-set-rotation-abi-observer` option is now rejected before
setup/runtime with `unwind_metadata_unproven`; operators must use the
experiment-only `--capture-motion-set-rotation-experiment` route. The current
private constant/MXCSR evidence uses schema 21 and remains **Hypothesis/Unknown**.
The bounded
RIP-relative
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
translation, and the isolated diagnostic now also accepts one separately
named public trace-positive matrix through its exact reciprocal binary32
bridge. General Ni conversion/composition arithmetic remains unsupported, and
the seam remains disconnected from production collision and CGID generation.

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
Run its primary-terrain placement stage with:

```bash
./build/offline-native/offline_compile_plan --compile-base-land \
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

mkdir -p captures/private/example-grass
./build/offline-native/offline_compile_plan \
  --generate-grass "$PWD/captures/private/example-grass/Grass" \
  --allow-unverified-empty-cgid \
  --allow-unverified-no-grass-worldspace \
  --allow-unverified-missing-ltex \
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
four-byte CGIDs and reports that policy in the event stream. The compiler
also refuses nonempty CGIDs in worldspaces whose
winning WRLD DATA carries `NoGrass`. The separate
`--allow-unverified-no-grass-worldspace` option retains the project bytes for
controlled comparison; native cache-writer behavior is still unverified.
Missing winning WRLD DATA refuses generation regardless of policy opt-ins.
Unresolved effective LAND texture links separately block publication unless
`--allow-unverified-missing-ltex` is supplied; that option retains the project
interpretation for comparison without certifying a native fallback.
The per-cell event lists the unresolved LTEX FormKeys so the unsupported
source input is identifiable.
The current stock job census includes every winning primary-LAND job, including
worldspaces that NGIO-NG's compiled pregeneration defaults would skip. Its
NDJSON reports `worldspace_scope:"all-winning-primary-land-jobs"`,
`ngio_worldspace_filter_status:"not-applied"`, and
`ngio_direct_task_grid_status:"not-applied"`; an explicit
`--grass-control-ini` supplies collision settings but does not apply
pregeneration worldspace filters or the direct task grid. Native scheduling
and save behavior require
the actual user INI and runtime evidence. See the
[scope experiment](experiments/ngio-worldspace-generation-scope.md).
For an interrupted offline run, `--resume-identical` is mutually exclusive with
`--replace-existing` and reuses only exact canonical existing CGIDs after full
preflight and final revalidation; missing leaves use create-new semantics.
Mismatches are never overwritten, and native Skyrim resume behavior remains
unknown.

For a collision-scene integration checkpoint without publishing files, use the
explicit preflight mode with at least one asset source:

```bash
./build/offline-native/offline_compile_plan \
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
./build/offline-native/offline_compile_plan \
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

Start with [the documentation index](INDEX-2026-10.md) and the
[NGIO call-path audit](../research/ngio-call-path.md).

The core is intentionally being shaped so a later grass-LOD exporter—and,
farther out, broader offline LOD generation—can reuse the same resolved world
and assets. That deferred direction and its scope gates are documented in the
[future LOD platform feasibility note](research/future-lod-platform.md).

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
