# Sources


## 2026-12-17 - Engine reference sweep and external tool review

- NGIO-NG `cae68b63291b221dc79d36dc2751da35735c3ed6`
  [src/Hooks.cpp:340-382](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Hooks.cpp#L340-L382):
  the duplicate-shape patch is gated by `Config::ExtendGrassCount`
  ([ADR-0121](../decisions/0121-stock-engine-type-duplication-default.md)).
  The repository head reviewed is `d73491475a811bdf500a871c9b7d8d41d5560c37`.
  Commit `e750671` (2026-10-15) replaces engine placement, so later NGIO
  versions cannot serve as an engine oracle.
- The reference DLL is NGIO-NG 1.6.4, sha256
  `c63bc41fbf9c74ee11e2992fb5ea01890ad922d0e760301479a300f70d00a7c1`.
  It is private and is not redistributed.
- FasterNGIO `5a1bff6ad3e44b5b9c4b5acdd0663ae20860ca40` and TESWorld
  `763aee7622b336e05bf33893a372e3382b2431a4`: a fast reimplementation that
  is not engine-exact. Its Mersenne twist indexing diverges from the engine
  from draw 624.
- skyrim_decomp `62ae7fa987befdd18863dc1ec9f9a707c8db49a3` (game 1.7.104):
  confirms the grass constants and the NoGrass gate. Its G06 full-width
  modulo claim conflicts with runtime evidence in
  [grass-rng-1.6.1170](../research/grass-rng-1.6.1170.md).
- lodlite `eaeb72c640a7b73a662972252753c2e35876606f`: LOD tooling. It
  supplies no grass placement evidence.

## 2026-10-09 - Supplier probe and file-read semantics

The [probe experiment](experiments/land-supplier-probe-v1.md) binds six new
REA observations and a 116-record bundle/closed snapshot. It pins
CommonLibSSE-NG `b93280e832f263dbef44e44cbe2936622a02f91a` file/FORM/LAND
layouts, all ten call sites and four full loaded-code window hashes. Source
declarations provide structural context; recovered instructions establish
zero-copy, truncation, seek and compressed-subrecord behavior.

Current-host runtime transport uses pinned
[KWin ab7df7c socket-directory checks](https://github.com/KDE/kwin/blob/ab7df7ccb7c6af20f4b279cd6220f7cd3d2267d7/src/xwayland/lib/xwaylandsocket.cpp#L135-L170)
and [GE-Proton 721dd76 Linux Steam SDK lookup](https://github.com/GloriousEggroll/proton-ge-custom/blob/721dd76896b434fe3c1328ea533e0b25b4af04d5/lsteamclient/unixlib.cpp#L728-L750).
The experiment separately retains installed-component hashes, an inert display
smoke and REA-supervised process outcomes. Upstream source, installed byte
identity and observed runtime behavior are distinct evidence.
Normal Steam shared-memory requirements are pinned to
[steam-runtime-tools be8ef5f, pressure-vessel.md:139–143](https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/be8ef5fae5ce14e13c18b255a793a2be8ab03ee5/docs/pressure-vessel.md#L139-143).
Meeting these documented transport requirements is not evidence that a
particular game launch completed.
The same commit's
[wrap.c:647–660](https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/be8ef5fae5ce14e13c18b255a793a2be8ab03ee5/pressure-vessel/wrap.c#L647-660)
warns against unsharing PID namespaces. The separately identified runner now
tests shared PID transport with authenticated cgroup-descriptor cleanup;
its exact forced-cleanup smoke identities are in the experiment.

## 2026-10-09 - LAND query arithmetic and instruction-emulation evidence

The [query report](../research/rea-land-coordinate-query.md) binds 14 new REA
observations, a final 110-observation bundle and closed snapshot. CommonLib
`b93280e832f263dbef44e44cbe2936622a02f91a`, `TESObjectLAND.h:62-103`,
supplies structural context; the binary establishes previously unnamed
coordinate/height fields and mixed output types. The
[experiment](experiments/land-coordinate-query-emulation.md) pins private
Unicorn 2.1.4 package/harness/input/output identities and the independent
arithmetic reference. These are synthetic instruction results, separate from
game-runtime captures under ADR-0118.

## 2026-10-09 - Record admission and worldspace coordinate indexing

The [admission/index report](research/rea-record-admission-and-world-index.md)
pins a 96-observation REA checkpoint (42 imported, 54 new unique), the separate
raw-input identity/ONAM/Ignored/OFST audits and current implementation/tests.
CommonLibSSE-NG `b93280e832f263dbef44e44cbe2936622a02f91a` supplies file,
CELL and save-manager layouts. Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` supplies raw-header/flag meanings;
ADR-0117 adds pinned xEdit PartialForm corroboration. Exact file/line links
are in those documents. Native rules, serialized inputs, project regressions
and conditional runtime predictions remain separate evidence categories.

## 2026-10-09 - LAND source-selection evidence and provenance validation

The [REA follow-up](research/rea-land-source-selection.md) binds the same
original/derived executable hashes, 42 new REA/Ghidra observations and the
closed snapshot. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` supplies field/slot names from
`TESObjectLAND.h:62-103`, `TESForm.h:129-179,273-285,352`,
`TESFile.h:37-49,71-116`, and `TESWorldSpace.h:136-146,186-205`, with direct
commit links in the report. The binary contradicts the LAND Load stub comment
at `TESObjectLAND.h:87`; that annotation is not behavioral evidence here.

The report also pins a complete five-master raw-header scan, the new compiler
source/test/binary identities, exact planning events and independent fieldwise
validation. Raw native instructions and private plugin evidence remain under
ignored `captures/private/20261009-rea-land-loading/`. Static branch rules,
serialized record provenance and actual native supplier outcomes remain
separate evidence categories.

## 2026-10-09 - Skyrim code recovery and REA evidence

**Confirmed (pinned primary source and private artifact comparison):**
Steamless commit `cd770bf9749d3e4f438d23ac643917ad1a804257` describes the
SteamStub 3.1 x64 protocol used for the local image's analysis-only recovery:
[`Main.cs:103-133,205-241`](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Main.cs#L103-L133)
for recognition/header extraction,
[`SteamStubHelpers.cs:42-62`](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Classes/SteamStubHelpers.cs#L42-L62)
for chained XOR,
[`AesHelper.cs:105-115`](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.API/Crypto/AesHelper.cs#L105-L115)
for IV recovery, and
[`Main.cs:406-421`](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Main.cs#L406-L421)
for code-section decryption. The upstream runnable-output writer is not used.

The [research report](research/rea-skyrim-static-recovery.md) binds original
and derived image identities, a known-answer-checked private helper, 29
matching captured ranges / 28,264 bytes, REA 6.2.0/Ghidra 12.1.4 Evidence IDs,
and the additional historical writer mismatch. It also cites CommonLibSSE-NG
`b93280e832f263dbef44e44cbe2936622a02f91a` and NGIO-NG
`cae68b63291b221dc79d36dc2751da35735c3ed6` by file/line for field names,
relocations and patches. Derived pseudocode is recovered static evidence,
not original game source or a new runtime observation. Raw proprietary
artifacts remain ignored under `captures/private/20261009-rea-skyrim/`.

## 2026-09-12 - Current-host package source bounds

**Confirmed (local archive and pinned primary packaging source):** the cached
systemd `261.3-1` archive's `.BUILDINFO` PKGBUILD SHA-256
`fd919cdfe147d814bb0ed24d6adac377884e261c2e93f1c013ca40ef9d8af2ce`
matches [Arch packaging commit `11924369f62a091abdb6adc1283c930ceb0173b1`,
`PKGBUILD:21-22,41-42,145-147`](https://gitlab.archlinux.org/archlinux/packaging/packages/systemd/-/blob/11924369f62a091abdb6adc1283c930ceb0173b1/PKGBUILD#L21-42).
The cached archive's public `systemd-run` and `systemctl` members also match
their installed bytes. This establishes local package/source-file consistency,
not loaded manager identity or behavioral equivalence.

**Confirmed recipe-hash reconstruction:** the cached CachyOS bubblewrap
`0.12.0-1.1` archive's `.BUILDINFO` PKGBUILD digest
`d77e18da8f56934e9ae9127ddea5c776acdc13744383262ac8db18fc4a2864be`
does not match the unmodified [Arch `0.12.0-1` packaging commit
`de3ede1da96bc18e87fe7f6f54ff08b38f814bcf`,
`PKGBUILD:5-7,24-25,35-44`](https://gitlab.archlinux.org/archlinux/packaging/packages/bubblewrap/-/blob/de3ede1da96bc18e87fe7f6f54ff08b38f814bcf/PKGBUILD#L5-44),
whose PKGBUILD SHA-256 is
`7df6166e1a207355d8d9a7b230929ace15cea6edc52b3987658ae2b734648a6c`.
Changing only its `pkgrel=1` line to `pkgrel=1.1` yields the exact recorded
digest. This is a hash-equivalent recipe candidate, not an independent
reproduction of the build or its behavior. The archive's `bwrap` member
matches the installed bytes. See the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md).

## 2026-09-01 - F-284C production-shaped sealed staging boundary

**Confirmed (repository source/test evidence):** the test-linked native
executor extends the accepted 23-name joined descriptor map with 12 fixed
private/artifact labels, authenticates each source before snapshot, and keeps
the sealed descriptors through the local systemd 259 manager and held bwrap.
The service enters the actual cgroup/descriptor-broker lock boundary, creates
fresh descriptor-rooted runtime/capture leaves under the exact private
parents, stages and re-verifies the fixed production-shaped surface, then runs
the shared exact-prefix scanner and cleanup against one inert child. The
opt-in live proof passed twice with distinct exact units and deterministic
terminal fields `runtime_launched=false`, `staging_integration=true`, and
`retry_performed=false`; both leaves were removed and units collected. A
missing local staging source and the full 35-slot malformed-map matrix refused
before manager I/O. No runtime binary is executed.

The current source pins are lifecycle (141,264 bytes)
`aeebc310b8ddaebec5295388d0904650407dc09aafff2a18d0857ef6335a21be`,
descriptor-I/O (27,187 bytes)
`080a1978d189fa93461291609e5de007a388d356a14de617612fd7fd36fea401`, and
manifest (9,976 bytes)
`df5f3497b3e42d9a9ba0beca7770698751de760f452a99615b4263fee3fe1236`.
The fixture-only shell wrapper is 4,868 bytes /
`d20b2f207698c7bb81001ca864384ac28b727ba5bad145c9d82c757d04b862a4`.
The canonical Release bootstrap is 77,624 bytes, mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`, with no
Build ID and byte-identical path-distinct Release builds.

The fixed private inputs are authenticated identities only; their bytes are
not copied into the repository or evidence. Gamescope and Proton remain
authenticated-but-not-executed. `/usr`, `/bin`, `/lib*`, `/etc`, Python,
systemd, and bwrap are broad trusted-host read-only surfaces, not sealed or
confidential. Production runtime cgroup/prefix cleanup, loaded-code
attestation, modlist validation, private-input compatibility, and production
wiring remain Unknown.

## Historical/superseded - 2026-08-31 - F-284B joined manager-to-bwrap sealed lifecycle proof

**Confirmed (repository source/test evidence):** `offline/src/F284bBootstrap.cpp`
now provides a test-linked opt-in joined executor and 23-name closed map. It
retains native sealed snapshots through systemd manager admission, transports
an authenticated held `/usr/bin/bwrap`, and invokes the existing sealed
`f284b_fixture_lifecycle` inside the private inert namespace. The embedded
joined verifier is 7,767 bytes / SHA-256
`e3fb73e193bb3f26d19a37ab980a7e5605461fa3f65f4791bb3c657630d1ec32`; its
launcher is 1,345 bytes /
`74c2309b92ef319338b4e9c1c0b78d47f614fd0103df7cf1028a2540cfc8a48b`.
The fixed name-set digest is
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`.
The joined lifecycle test evidence also covers a private tmpfs
`/prefix/data/prefix`: descriptor-I/O creates the synthetic marker, the
sealed prefix scanner observes a short-lived process with the fixed prefix
identities, and a second scan returns zero survivors. Fixed completion and
outliving-output-holder timeout modes run after this same sealed lifecycle
barrier.

The joined mutation callback is distinct from the older transport callback:
it creates the exact hostile Bash/Python startup and exported-function marker
fixtures asserted by every joined mode and retains them until exact unit
collection. Prefix scan ordering is established by private ready/release/done
FIFOs and direct child reap; no arbitrary process sleep is used. The parent
pre-opens every FIFO read/write endpoint and the scanner receives no handshake
descriptors. Exact-child failure cleanup TERM-polls, KILL-escalates, and waits
only after exit/zombie state (the unreaped child prevents PID reuse), then
closes and verifies removal of every FIFO. The four bounded prefix-failure
modes use the same chain and typed-refuse without a final lifecycle terminal
or FIFO residue.

**Confirmed host evidence:** `/usr/bin/bwrap` is root-owned mode `0755`,
size `86552`, SHA-256
`139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc` and is
authenticated before transport; manager-side descriptor ownership projection
is accepted only in the observed root/current/nobody forms while bytes,
mode, size, and digest remain exact. The systemd `OpenFile=` semantics remain
pinned to commit
[`9ca433482f2281d71718718705ca8cd3bf562ad6`](https://github.com/systemd/systemd/blob/9ca433482f2281d71718718705ca8cd3bf562ad6/man/systemd.service.xml#L1314-L1342),
`man/systemd.service.xml:1314-1342`. `/usr`, `/bin`, `/lib*`, `/etc`, Python,
systemd, and bwrap are broad trusted-host execution surfaces, not sealed or
confidential. No runtime or unrelated user unit was accessed.

Current source identities include lifecycle 114,664 bytes /
`8a69df289a114ef1dc64d033f4da7b9e5423e5aa00e7b59ab8e7b56fa0c163e7`, shell
runner 4,868 bytes /
`2a7ec76a35d155658271902fbd8770b91efffc27df77a627c0b26f04551fd9e2`, runner
26,877 bytes /
`18e91dcbd29b2a751fa55684bd3c9c79c4e8d8bb325eb528c976932b7cabcfa4`,
normalizer 12,222 bytes /
`75f46a66fff1a57d351a06673b5d1cbf41c554b32626ee41f99b052ab8222654`, packet
22,850 bytes /
`bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13`, and
manifest 9,976 bytes /
`46e8f6e87246c3aca9e3611c8d63b5ab99f30cb1d09a93df0784d0b8b34936cd`.
The historical/superseded checkpoint Release bootstrap was 73,528 bytes, mode
`0755`,
SHA-256 `aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`,
with no ELF Build ID.

## Historical/superseded - 2026-08-31 - F-284B live user-manager descriptor transport

**Confirmed (repository source/test evidence):**
`offline/src/F284bBootstrap.cpp` implements the opt-in native/test-linked
transport barrier, fixed 22-name contract, held systemd client execution,
bounded output/reap/cleanup, embedded verifier snapshot, and exact unit
precheck/post-collection. `offline/tests/F284bUserManagerTransportTests.cpp`
copies the synthetic 20-component tree, mutates every public component after
snapshot, retains hostile Bash/Python startup fixtures, exercises the negative
map/source/unit matrix, and runs the real proof twice. The transport target is
declared in `offline/CMakeLists.txt` but is intentionally not registered with
default CTest.

**Pinned primary systemd evidence:** systemd v259 peeled tag commit
[`9ca433482f2281d71718718705ca8cd3bf562ad6`](https://github.com/systemd/systemd/blob/9ca433482f2281d71718718705ca8cd3bf562ad6/man/systemd.service.xml#L1314-L1342),
`man/systemd.service.xml:1314-1342`, specifies `OpenFile=` as
`path[:fd-name:options]`, states that the service manager opens each path and
passes the descriptors to the service, and permits repeated entries with
`read-only` access. The local host reports systemd `259.8-1.fc44`; local
`systemd.service(5)` matches these semantics. The service's LISTEN protocol
is therefore a bounded host-specific confirmation, not a cross-host claim.

**Confirmed host identities (trusted host, not sealed project inputs):**
`/usr/bin/systemd-run` is root-owned mode `0755`, size `103128`, SHA-256
`19ec11bf309a5df0a38328f03947f024937f2b22d09bcff0bfe7512eded37b02`;
`/usr/bin/systemctl` is root-owned mode `0755`, size `326512`, SHA-256
`1829004af3ea13fff8146b8accef95156f9c81902b60c42a51f5a9c8d143a8b6`.
The embedded verifier is 4,625 bytes / SHA-256
`cc0fa59ed05f6d087e93cb59eaa93d7f05fd932036a24bf22f4c21838118f466` and
the embedded clean-environment launcher is 1,480 bytes / SHA-256
`20e2bc68dfabe9d1828568971134033811a3524daafbc9fd0fda41ccfb8a7789`.
Default CTest remains `52/52`; focused Python remains `58/58`; no runtime,
private input, private run root, or unrelated user unit was accessed.

## Historical/superseded - 2026-08-31 - F-284B sealed fixture lifecycle evidence

**Confirmed (repository source/test evidence):** `offline/src/F284bBootstrap.cpp`
and `offline/include/ogc/F284bBootstrap.h` define the test-only closed sealed
lifecycle contract. `offline/tests/F284bBootstrapTests.cpp` exercises the
actual `f284b_fixture_lifecycle` entry inside authenticated bwrap after
mutating/replacing the public 20-component tree. The lifecycle source and
safe helper roles are mounted only at fixed `/sealed/<label>` destinations;
the packet, runner, descriptor I/O, fixture-safe root helper, fake child,
normalizer/contract/spec, writers, and scanner capture execute there, while
observer/cgroup/lifecycle/LAND shells are sourced there. Native labels and
identities are generated by `offline/CMakeLists.txt`; missing, duplicate,
swapped, wrong-size/hash, unsealed, and unregistered descriptors refuse.

**Confirmed (host source evidence):** the installed `/usr/bin/bwrap` remains
the root-owned pinned helper recorded below. Its broad `/usr`, `/bin`, `/lib`,
`/lib64`, and `/etc` read-only execution surfaces are trusted host inputs, not
sealed or confidential; namespace-provided `/proc` and `/dev` are plumbing,
not project sources. The namespace seam is test-only and
does not migrate production lifecycle wiring or enable launch; gate `0`
remains closed. Historical checkpoint artifact was 73,528 bytes, mode `0755`, SHA-256
`e1c4798e61a697e02757f8f852de610edec76c6acf50cf983f56be050f068cb5`, no ELF
Build ID. Historical checkpoint source pins were runner 4,868 /
`1e927f5fbb70b9822d6f63bcf7c5dc8f6e669f62e13836b77300b7ac80c1afee`, packet
22,850 / `bdc70035f37b4823258d26bdeff97e6f311a5d1b81c05a4b3ad3537d4dee2d13`,
lifecycle 104,270 /
`7a4684c0f4bcc71a2557780a417e3abe29a190f13f456f3f503266df5bd19b84`, and
manifest 9,976 /
`e7a7c72b26e240896bc3cadf8c3cddc771754f7802b75dd83087a6bd7e3cc966`.

## Historical/superseded - 2026-08-31 F-284B authenticated bwrap namespace evidence

**Confirmed (host/source evidence):** the installed `/usr/bin/bwrap` is
bubblewrap 0.11.0, root-owned mode `0755`, size `86552`, SHA-256
`139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc`. The
native test-linked executor passes this authenticated descriptor through
`/proc/self/fd/N`, never reopens the public path, and executes the sealed
verifier in the inert private namespace. CTest captures the verifier's
deterministic identity/private-root/read-only/clean-environment result and
the parent EOF/process-group/reap/timeout status, including descendants that
retain the output pipe. The broad trusted-host `/usr`, `/bin`, `/lib`,
`/lib64`, and `/etc` surfaces are explicit read-only Python dependencies, not
sealed and not a confidentiality sandbox; namespace-provided `/proc` and
`/dev` are plumbing, not project sources; project
components, manifest, and the verifier are the sealed mounts; the
authenticated builder accepts only `/sealed/<single-safe-name>` destinations.
This is not production
cgroup/prefix cleanup evidence, and no production helper/lifecycle migration
is claimed. No built binary or host helper is repository material.

The source identities recorded here are superseded pins from that checkpoint,
not current native authority: runner 4,867 bytes /
`11da5a7bd5bd9c224ef0447f832d6e9972125ca59ab334b3c6843fd806d71fcc`, packet
20,825 bytes /
`d2dd2c72198e8339ff6424d7d775d980b0ca3d2d502004b37fd514bcd71fdd54`, lifecycle
95,336 bytes /
`b98acfd2f886a27f7cf225b5a9929b9a63743c06cc73f24d7959fa34ed1cb714`, and
manifest 9,975 bytes /
`28c418ce9d1b4f88169dfefc893663f2867b6c365980fbbfa0e1017e80679499`. The
historical checkpoint native Release artifact was 73,528 bytes, mode `0755`, SHA-256
`14ad73698feb95eb936c321383dc6663eb577df5e01e89a7cdf91c87588e8010`, with no
ELF Build ID. Two clean path-distinct builds are byte-identical. The
namespace executor is compiled only into the test-linked core; public native
`--launch` remains gate-0 closed, and the shell wrapper remains fixture-only.

## Historical/superseded - 2026-08-31 F-284B canonical native bootstrap identity

**Historical/superseded (offline/process-free):** the canonical Release artifact
`build/offline/ogc_f284b_bootstrap` is 72,952 bytes, mode `0755`, SHA-256
`70baa88b410c59bc0dd1a9b44097263b904909e9ab11b6a88e6759eb27866a14`, with no
ELF Build ID. Its native CTest target passes `1/1`, configured offline CTest
passes `52/52`, and two clean path-distinct Release builds are byte-identical.
The pinned host namespace
helper is `/usr/bin/bwrap`, root-owned mode `0755`, size `86552`, SHA-256
`139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc`.
The artifact is ignored build output and is not committed. The shell wrapper
is fixture-only; public actions typed-refuse without probing this artifact.
Historical source pins at that checkpoint were runner 4,867 bytes /
`11da5a7bd5bd9c224ef0447f832d6e9972125ca59ab334b3c6843fd806d71fcc`, packet
20,825 bytes /
`d2dd2c72198e8339ff6424d7d775d980b0ca3d2d502004b37fd514bcd71fdd54`, lifecycle
95,336 bytes /
`b98acfd2f886a27f7cf225b5a9929b9a63743c06cc73f24d7959fa34ed1cb714`, and
manifest 9,975 bytes /
`28c418ce9d1b4f88169dfefc893663f2867b6c365980fbbfa0e1017e80679499`.

All subsequent same-day F-284B identity entries are retained as
historical/superseded evidence; they are not current packet authority.

## Historical/superseded - F-284B native bootstrap identity

**Historical/superseded evidence (process-free):** `build/offline/ogc_f284b_bootstrap` was
Linux-only native entry, 37,792 bytes, mode `0755`, SHA-256
`dd9311e0e387400e6047e6ff64e2e44ed59b500be1b3e06e92f2b09bacae091f`, Build ID
`63e44d0fe2b76f9f4e722e32650424c6def9f818`. Its test target passes `1/1`.
The pinned host namespace helper is `/usr/bin/bwrap`, root-owned mode `0755`,
size `86552`, SHA-256
`139bf12775025adf5c8523d119c5ad2950281335573708fd839c60181a3886dc`.
No host helper binary is copied into the repository. The command builder is
construction-only; it does not execute bwrap or claim that the current
shell/Python helper chain has migrated to sealed snapshots.
The then-current historical shell runner was 7,319 bytes, SHA-256
`0ee8945867f4e029630301b069957eaf2b7ace994814e40cc349bb0bf02b730a`; the
packet is 17,476 bytes, SHA-256
`bb17879f5997c7915aac0f23d4784bcc3eef7f4628c70aae5e1221927724cc44`; and
the manifest is 9,975 bytes, SHA-256
`13bb4a71b9363428c8a799e063dfc7dad9204c638eb4889093141364e1baff93`.
The held lifecycle is 95,336 bytes, SHA-256
`23e773eee3f7c7b75498fc0b0d1bb112a51b6d7f667738da5d65c3befbb37c46`; the
descriptor broker is 26,867 bytes, SHA-256
`6363de9b59a7a7f0d31422cea44c66d7d1b25598b6012ee2380164ec03e1285c`.

## Historical/superseded - 2026-08-31 F-284B consolidated held-surface identities

**Historical/superseded evidence (process-free):** then-current source identities were lifecycle
`95314` bytes, SHA-256
`9a206951bb662ff87735258443fd8fc61f03a44cd65e7a2b51267f7f46d6f311`, shell
runner `6966` bytes, SHA-256
`267fc8d7ecab42b36bb7e8931c8118637285e699a31ba82c1bb330e0afe3b281`, packet
`17476` bytes, SHA-256
`bb17879f5997c7915aac0f23d4784bcc3eef7f4628c70aae5e1221927724cc44`, and
manifest `9975` bytes, SHA-256
`c094a054b032464efc26e439ff2f6925768d88465627118cac9f4544a1639ed9`.
The descriptor-I/O helper is `26867` bytes, SHA-256
`6363de9b59a7a7f0d31422cea44c66d7d1b25598b6012ee2380164ec03e1285c`.
Focused F-284B/runner/v8 is `56/56`; shared observer is `99/99` with one
opt-in skip; synthetic-only broad selection is `820/820` with six ordinary
skips; and offline CTest is `51/51`. The excluded modules are
`tests.test_get_land_texture_static_ir`,
`tests.test_get_land_texture_zydis_ir`,
`tests.test_get_land_texture_pe_correspondence`, and
`tests.test_land_texture_selection_v7`; five prohibited live systemd IDs
were also excluded. No runtime was launched. An earlier broad selection read
a private versionlib path read-only with no mutation and is superseded.
Older same-day F-284B identity/count entries below are historical, not
current packet authority.

## Historical/superseded - 2026-08-31 F-284B registered descriptor-I/O broker continuation

**Confirmed (project sources/process-free tests):** the descriptor broker is
`tools/f284b_descriptor_io.py`, `24516` bytes, SHA-256
`1cfbe376323825e919d36bc9600bdbd31b912481fc06cb93e56a00d8c0866759`; the
source-only lifecycle is `71629` bytes,
`fa74c440f9a68ef5886a7d03485677094e2e9c5c54dcb7cf1c540f4c2bf3b434`; the
shell runner is `6887` bytes,
`423e69b14cbe27700c1c7e30c3332d4b12126f1070faa42b74384781eb462d6c`; and
the manifest is `9975` bytes,
`5bdfc59105bdabc75aa355dfc6373f64f47b9392268a2416a722ebf827fb8082`.
Focused F-284B is `34/34`, combined process-free coverage is `187/187` with
one opt-in real-scope skip, safe discovery is `880/880` with 15 skips after
excluding five prohibited live tests, and offline CTest is `51/51`. These
facts are process-free only; live runtime behavior remains **Unknown**.

## Historical/superseded - 2026-08-31 F-284B held-descriptor validation identities

**Confirmed (project sources):** the descriptor broker is 24516 bytes,
SHA-256 `1cfbe376323825e919d36bc9600bdbd31b912481fc06cb93e56a00d8c0866759`;
the prefix capture helper is 20951 bytes,
SHA-256 `b4767e041566fbfbb1b4e3660747279def5520a32c92d24bb54183d8a4590409`;
the source-only lifecycle is 71083 bytes,
SHA-256 `a909d749e1cd6ac2a34104654f46cb0779906772de741ce5f46d992aea32b570`;
the shell runner is 6887 bytes,
SHA-256 `0b324e8208f87806173a74b436a8c8cf299824dad3eb60e0e9d6e62f99b7261a`;
and the manifest is 9975 bytes,
SHA-256 `1b77702461cc168ca045732ce6bb8fc45613c496fe8328e47989ec1ed94f8f76`.
The packet reports 20 components and 11 fixed private inputs. The bounded
scanner integration and held-lifecycle child test are process-free evidence;
no runtime or user-systemd harness was launched. The pinned DLL and ZIP
identities remain the existing external build facts.

**Unknown:** live manager descriptor transport and runtime descendant cleanup
remain unobserved; no claim of loader compatibility or loaded-code evidence is
made.

## Historical/superseded - 2026-08-31 F-284B final packet identities

**Confirmed (process-free):** the final descriptor broker is 16533 bytes,
SHA-256 `c9041d64f119c1ca58e4d8208d7845499d76d48116e7345b6aa42035651665e9`;
the source-only lifecycle is 58257 bytes, SHA-256
`3a0cbb46d2fe1fa096db886501c622b066bb3f92c286e3d2863709b4932883cf`; and
the shell runner is 6887 bytes, SHA-256
`3590b214c9ca412da133521bde1660a96a06151704df68e737023ad461afc315`.
The manifest is 9720 bytes, SHA-256
`aa217cfe413ddd96d381d003eb71aae3fa0f39460b4a3848786d3632991c3664`.
Packet preflight reports 19 components and 11 private inputs. No runtime,
user-systemd harness, or private capture was launched.

## Historical/superseded - 2026-08-31 F-284B held-source repair identities

**Confirmed (project sources):** the descriptor broker is
`tools/f284b_descriptor_io.py`, 16533 bytes, SHA-256
`c9041d64f119c1ca58e4d8208d7845499d76d48116e7345b6aa42035651665e9`.
The source-only lifecycle is 58245 bytes, SHA-256
`e704bf0648e10d4e9bd1e6d1b9d342123509f3d46570657bd4a9344ec883bc2c`; the
public runner is 6887 bytes, SHA-256
`0d04e942b5d0c7261d25d319e05205e77601b704019e96e54ff152d966947d5b`.
The packet is 15797 bytes, SHA-256
`5f370df522747f4fadadee1c363dff4a3cc8e1b81e3ba5f628c7049d0b3e0c62`.
The manifest has 19 components and its current SHA-256 is
`3056d4b84c9c748af8f3b2d5aabd31a852fd28bc913abd7d33f6a10cb3334f05`.

The shared lifecycle source pins remain the project-owned observer shell,
Python scope validator, and exact-prefix scanner used by the earlier v6/v7
work. No private runtime input or proprietary binary is tracked. No runtime
or user-systemd harness was launched.

## Historical/superseded - 2026-08-31 F-284 loaded-code attestation

**Confirmed (pinned project/ABI evidence):** the schema-8 native mode is
implemented in `src/LandTextureSelectionProbeV8.cpp` and is dispatched by
`src/Plugin.cpp` only for `loaded-code-attestation-v8`. Its CommonLibSSE-NG ABI
pin is commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TES.h:67-76` and `src/RE/T/TES.cpp:118-123`. The bounded Windows
API boundary is `GetModuleHandleW`, `VirtualQuery`, and PE32+ header records;
in-process SHA-256 uses the existing `bcrypt` link in `CMakeLists.txt:47-48`.

The tracked schema is
`tools/loaded_code_attestation_experiment_v8_spec.json`; the process-free
launch manifest is `tools/loaded_code_attestation_launch_manifest_v8.json`.
External image and Address Library identities are inherited from the reviewed
F-283 evidence and no proprietary bytes or paths are tracked.

The fixed input identities are image SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9` and
Address Library SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
The runner requires these values for the future source-image contract before
root creation; they do not establish that a live module has the same file
identity.

**Confirmed (process-free launch boundary):** the schema-8 nominal `--launch`
action is currently refused before root creation. The Python process-group
draft is not an accepted ownership proof for Proton/wineserver descendants;
future integration must reuse the reviewed cgroup and dedicated-prefix
scanner/cleanup sequence in `scripts/observer-cgroup-scope.sh` and
`scripts/observer-process-lifecycle.sh`. The draft overlay/dependency/log
paths are implementation notes, not runtime evidence.

The native terminal binds stable artifact-contract digest
`959ef846e388f9c4424778fa80856dc075540fb4ad6687dfdaaaa7cdf384bf1d`, not a
plugin-file digest. The future runner records the externally verified
post-build DLL SHA-256 only in the authenticated envelope.

**Confirmed (source identities at this revision):**
`src/LandTextureSelectionProbeV8.cpp` is 14,887 bytes,
`a33e8118353d647304579664a88807cfd9a8f5305629ac75f19c3da464c603a7`;
`src/LoadedCodeAttestationContract.cpp` is 1,010 bytes,
`e5acdd5eaa75212a89b897bd75d37ef8d74d84351579b880b527a7971a24c986`;
the schema module is 9,712 bytes,
`b6a1879690987a66a2795cd0aea5b2b1b49341c71704fcea060051ae4c58b502`;
the normalizer is 11,878 bytes,
`ae474fb588e90286c73f47fcedaf686d8be528ec462099090c2f70f06c89ef5d`;
and the runner is 51,115 bytes,
`b3f16ec8aa0ea8299cbea3857967e7c9f387ce8e4dc269051e8bd0881bed48e6`.

**Confirmed (pinned Windows builder, process-free):** using the repository's
`localhost/grass-oracle-builder:latest` image, with the workspace mounted as
`/work` and CMake/VCPKG parallelism capped at four, `scripts/build.sh` built
`build/validation-win-f284`. The resulting plugin is mode `0755`, size
`1527296`, SHA-256
`3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b`; the
package is mode `0644`, size `522312`, SHA-256
`6c9b2be34d6ebad1e4eccb93f945f6568b4d1fc90933b76636fbcecc5b7cbdba`.
The ZIP's `SKSE/Plugins/GrassOracle.dll` bytes match the plugin exactly. This
is a build identity only; no runtime or Wine execution was performed.
These are tracked source/spec identities, not live/runtime results.

## 2026-08-31 - F-283 PE section/relocation correspondence

**Confirmed (project sources):**
`tools/get_land_texture_pe_correspondence.py` reuses the authenticated
F-281 image/Address Library reader and `.pdata` checker, then strictly parses
only bounded PE headers, sections, selected directories, and base-relocation
blocks. Its canonical spec is validated by
`tools/validate_get_land_texture_pe_correspondence.py`; the evaluator remains
structural-only. The tools emit normalized metadata/digests and no image
bytes, paths, section names, operands, pointers, or relocation addresses.
The final analyzer source is 24,052 bytes, SHA-256
`8ddb73f2f039c787f047f815f771c9e3aee375a6affa8007ba1ee400ce644dd9`; its
validator is 8,567 bytes, SHA-256
`89db086d264debe3fd3b0630ad5561fa9eaa33475c98dbe37353e3bcaefcc53e`; and
the structural evaluator is 2,178 bytes, SHA-256
`69e132835fd61b6055afffbf221f3deb26f21c5383da2208d890cd137c0a20af`.

**Confirmed (pinned primary PE source):** MicrosoftDocs/win32 `docs` commit
[`47e64c189dcb1c1a42c221380ccf0ec81cc82d4b`](https://github.com/MicrosoftDocs/win32/tree/47e64c189dcb1c1a42c221380ccf0ec81cc82d4b)
pins [`desktop-src/Debug/pe-format.md:9-11,38-48,91-101`](https://github.com/MicrosoftDocs/win32/blob/47e64c189dcb1c1a42c221380ccf0ec81cc82d4b/desktop-src/Debug/pe-format.md#L9-L11)
for the PE signature, image layout, section mapping, and data-directory
format used by this bounded audit. The existing F-281 CommonLibSSE-NG,
Address Library, and `.pdata` pins remain authoritative for the target.

**Confirmed (read-only result):** preferred section mapping preserves the
authenticated target digest and the base-relocation parser counts zero
overlapping patch spans. The canonical spec is 3820 bytes, SHA-256
`022e1d8ba52efa410f622ce35c19fe0bb5ccee53f5c7787cf6e8318981764459`.
The explicit image and Address Library remain external untracked inputs. No
qualifying loaded-module/RVA byte attestation was found in retained evidence;
this audit therefore cannot speak for live memory. A newly reviewed minimal
loaded-code attestation is the next bounded source of evidence.

## 2026-08-31 - F-282A descriptor hash and representation finding

**Confirmed (project source):** `offline/src/GetLandTextureZydis.cpp` contains
the bounded in-process SHA-256 used by production `DecodeDescriptor`. It hashes
the exact sealed descriptor payload before calling the deliberately unbound
synthetic-vector worker; no pathname or external digest process is involved.
The current generated helper identity is mode `0755`, size `429176`, SHA-256
`94d3cccdc39810200e3d1ae8c4e7ca4b24ac812bfef30af5757e092fd22c2831` and is
not tracked. The canonical spec is 3009 bytes, SHA-256
`5e497fb020115a026fd0c868d625c5ac3409016202d409a39a6851fa254cbe1d`.

**Confirmed (pinned upstream):** the decoder remains Zydis `4.1.1`, upstream
commit `a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`, through the pinned vcpkg
baseline and port tree recorded below. **Confirmed (real input):** offset `4`
still refuses with zero facts. The exact authenticated on-disk interval is
not a valid contiguous x64 function body at that offset. **Unknown:** the
on-disk/loaded-code correspondence, DRM/packing/transformation, or Address
Library meaning. No correspondence audit has begun.

## 2026-08-31 - F-282 sealed-input Zydis recovery

**Confirmed (pinned primary source):** Zydis `4.1.1`, upstream commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`, is consumed through the repository's
vcpkg baseline `ec62869cdd9f80413abb5e4c1d8b68688df932f4` and port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138` (port-version 1). The helper uses
`include/Zydis/Decoder.h:257-259` for decoder initialization/entry,
`include/Zydis/DecoderTypes.h:416-438,1066-1088` for instruction metadata,
and `include/Zydis/SharedTypes.h:203-234` for operand kinds. These are pinned
upstream source locations; no third-party bytes are tracked.

**Confirmed (project evidence):** the F-282 source pin set is emitted by
`tools/get_land_texture_zydis_ir.py` and binds the F-281 authenticator plus
`offline/include/ogc/GetLandTextureZydis.h`,
`offline/src/GetLandTextureZydis.cpp`, and
`offline/tools/GetLandTextureZydis.cpp`. The canonical interval remains the
F-281 `.pdata` range and SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.
The initial generated helper identity was mode `0755`, size `424880`, SHA-256
`52ca369a52b55320b5435c80f7677166721b72db0fcd764344340fa829820e82`; the
binary is ignored and not tracked. The canonical spec is 2998 bytes with SHA
`d9da2604a153d7405d8ac15d0104a8f37d104dab1fdfb6cdbca4edac7390def5`.

The CommonLibSSE-NG ABI pin remains commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `include/RE/T/TES.h:67-76`,
`src/RE/T/TES.cpp:118-123`, as recorded by F-281A. Static input identities and
the Address Library mapping are intentionally repeated only as normalized
metadata; executable/Address Library bytes and private paths are not tracked.

## F-281A authenticated GetLandTexture static decoder (2026-08-31)

- **Confirmed (explicit local inputs):** stock `SkyrimSE.exe` is authenticated
  by size `37157144` and SHA-256
  `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`;
  Address Library `versionlib-1-6-1170-0.bin` is authenticated by size
  `795129` and SHA-256
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
  They are read-only external inputs and are not tracked.
- **Confirmed (Address Library/PE):** runtime `1.6.1170.0` maps ID `13348` to
  RVA `0x1A0450` and ID `13349` to `0x1A05C0`. The bounded PE checker finds
  one `.pdata` interval `0x1A0450..0x1A05AD`, 349 bytes, interval SHA-256
  `5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.
  The canonical target records the PE `SizeOfImage` separately as
  `59179008`; this is distinct from the authenticated file length above.
- **Confirmed (pinned public ABI):** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`; declaration
  `include/RE/T/TES.h:67-76` (file SHA-256
  `3891c79d8b8dbdb96c965c00aa92449306072e5fa759a3387bfffa49f34b1015`) and
  relocation `src/RE/T/TES.cpp:118-123` (file SHA-256
  `47ed326b19a6faa5863157a6b1f8424389f06e1a49bf59f0e3dc2c116536fd7f`).
- **Confirmed (project tools):**
  `tools/get_land_texture_static_ir.py` authenticates and emits only bounded
  semantic categories; `tools/get_land_texture_static_ir_spec.json` is the
  canonical result; `tools/validate_get_land_texture_static_ir.py` validates
  it; and `tools/evaluate_get_land_texture_static.py` is the fail-closed
  boundary. The Address Library adapter is
  `tools/addresslib_lookup.py` (SHA-256
  `bbaa34027e5f6e3d2579776edc5abd2c00ed74ffd2bdbd7289031c02bca89ff9`).
  The analyzer, validator, evaluator, canonical spec, and focused test hashes
  are respectively
  `7172a08dca4f1deadcb4e5c2454adb371bf4cf74ab762c7310545350c3cd2dbe`,
  `9f98353518926f9293cdf525ba1f382df6d54961360bc4f3d0ff9ca1f9cdc310`,
  `ff02252e41a49dd210d1b23f3b2900d3933c787ce1b4d75af360c9b03581e703`,
  `d0f4267954785a3776050614122d15b86cba744ceaeadb881138671c2578d617`,
  and `eda99b81bc9c982d625323279f5187fff6db47fdd93282c40beeb4d56edb88ef`.
  The decoder executable is `/usr/bin/objdump`, authenticated as root-owned
  mode `0755`, size `469808`, SHA-256
  `b947cc7fae5e951ca6009bbc72889a35d2af7a832416de0489c607c7598472b2`;
  decoding executes its held descriptor against the sealed image memfd, not a
  mutable caller pathname.
  Existing PE checker and decoder pins are recorded in the canonical source
  pins. No executable bytes, private paths, or raw disassembly are emitted or
  tracked.
- **Inference/Unknown:** the static identity authenticates the function
  boundary, not selector semantics. The target's post-undecodable-instruction
  control flow and all helper/data-flow semantics remain Unknown; a newly
  reviewed decoder capable of recovering the exact target instruction stream
  is the next bounded question.

## F-280 v7 run-02 refusal and framing repair (2026-08-31)

- **Confirmed (retained private evidence):** one reviewed `run-02` command
  exited `1` after `25.479` seconds without retry. The native raw/setup/
  Proton/Gamescope identities and native refusal fields are recorded in the
  F-280 changelog. No relevant survivor was observed; private log contents
  are not copied into tracked files.
- **Confirmed (project implementation):**
  `tools/normalize_land_texture_selection_v7.py` recognizes only the exact
  bounded v7 spdlog startup, active-contract, and admitted-gate lines before
  the JSON stream. It validates timestamp/level, runtime, contract, artifact,
  size, role, uniqueness, order, complete LF/CRLF framing, and a final LF.
  JSON-only input requires the explicit terminal/validate-only
  `--json-only-test` validation switch; ordinary `--finalize` never enables it.
- **Confirmed (tests):** `tests/test_land_texture_selection_v7.py` covers
  sanitized run-01/02/03 framing, identity and order mutations, namespace
  injection, malformed prefixes, CRLF, and explicit JSON-only test mode.
  The retained raw was validated read-only through both normalizer CLI modes,
  producing refusal with zero observations. Focused v7 is `24/24`; the
  combined v6/v7 parser regression is `35/35`, and native offline CTest
  remains `48/48`. The safe Python suite passed `771/771` with seven skips;
  only the prohibited user-systemd harness tests were excluded.
- **Conclusion (bounded):** the final inexpensive TX00 content-fingerprint
  route is rejected for this fixture; no general LAND selection conclusion
  follows.
- **Unknown:** anonymous nested content/source and production selection
  weighting/interpolation/tie behavior remain unobserved.

## F-279 v7 descriptor-rooted child boundary and finalizer status repair (2026-08-31)

- **Confirmed (project implementation):**
  `scripts/run-oracle-land-texture-v7-isolated.sh` retains runtime/capture
  descriptors and uses their bounded `/proc/<supervisor>/fd/<fd>` descendants
  for child-facing overlay, prefix, activation, environment, log, cleanup,
  and publication paths. Public root identity is checked before and after
  each publication; swap hooks are test-only.
- **Confirmed (project implementation):**
  `scripts/observer-land-v7-finalization.sh` reserves rc `0` for complete and
  rc `1` for validated native refusal; rc `2`, `3`, and `4` are integrity
  failures. `tools/normalize_land_texture_selection_v7.py` and the v7 outcome /
  lifecycle writers use descriptor-relative owner-only exclusive writes when
  supplied expected FD/device/inode facts.
- **Confirmed (tests):** `tests/test_land_texture_selection_v7.py` passes
  `23/23`, including public-leaf swaps, exact descriptor activation
  containment, terminal/envelope collisions, and terminal-first fault
  injection. No runtime was launched and no retained private root was
  modified.
- **Confirmed (process-free follow-up):**
  `tools/run_land_texture_selection_v7.py` performs lexical same-anchor
  containment for descriptor-rooted activation paths;
  `scripts/run-oracle-land-texture-v7-isolated.sh` maps an injected malformed
  fallback outcome-writer failure to rc `4` without lifecycle publication.
- **Unknown:** no upstream source or new runtime observation establishes
  Proton/Skyrim compatibility with descriptor-rooted paths or synthetic
  TX00/DDS content; no sampler claim follows.

## F-278 v7 role-bound roots and descriptor-relative publication (2026-08-31)

- **Confirmed (project implementation):**
  `scripts/run-oracle-land-texture-v7-isolated.sh` validates the selected-role
  fresh-root shape, directs `mkdir` through authenticated parent descriptors,
  retains child identities, and rejects replacement before staging. The same
  script checks capture pathname/FD identity before and after each publication.
- **Confirmed (project implementation):**
  `tools/write_land_texture_selection_v7_runner_outcome.py`,
  `tools/write_land_texture_selection_v7_lifecycle.py`, and
  `tools/normalize_land_texture_selection_v7.py` use descriptor-relative
  owner-only exclusive writes when supplied with expected directory FD/device/
  inode facts. `scripts/observer-land-v7-finalization.sh` supplies those facts
  for both terminal and envelope writes. The explicit `--path-only-test`
  switch is limited to offline unit coverage and is not used by the shell
  runner.
- **Confirmed (tests):** `tests/test_land_texture_selection_v7.py` exercises
  role/cross-role and basename refusals, creation replacement windows,
  symlink/leaf swaps, identity mismatches, terminal collisions, and injected
  outcome/lifecycle writer failures. No private capture or proprietary input
  is published.
- **Unknown:** no upstream evidence or runtime observation establishes
  adversarial scheduler behavior, Skyrim/Proton activation, TX00/DDS loading,
  or native selection semantics. The bounded Bash creation sequence makes no
  atomicity claim.

## F-277 retained v7 run and failure-boundary repair (2026-08-31)

- **Confirmed (retained private evidence):** the one-shot run metadata and
  bounded file identities are recorded in the F-277 changelog/research entry;
  private capture/runtime bytes remain ignored and untracked. The retained
  setup writer is `tools/write_collision_prelaunch_setup.py`; no raw Proton or
  native output is reproduced here.
- **Confirmed (project differential):** the bounded XDG admission is copied
  from frozen `scripts/run-oracle-land-texture-v6-isolated.sh:275-286` and is
  now present in `scripts/run-oracle-land-texture-v7-isolated.sh` for both
  Proton/Gamescope and real-child env arrays.
- **Confirmed (project implementation):**
  `tools/write_land_texture_selection_v7_runner_outcome.py` defines the strict
  schema-7 runner terminal/envelope allowlist and terminal-first owner-
  exclusive publication; `tools/write_land_texture_selection_v7_lifecycle.py`
  records the typed child exit/stage/no-retry fields.
- **Unknown:** no upstream source establishes the cause of the early exit or
  any runtime TX00/DDS behavior. The retained Proton log is treated only as a
  bounded absence/metadata source, not as publication material.
- **Confirmed (project differential):** the real poll follows the established
  identity-aware `observer_reap_child_if_safe` contract in
  `scripts/observer-process-lifecycle.sh:814-832`, including direct-child
  `wait` status and starttime validation. The v7 caller clears stale status and
  clears launcher identity only after successful reap.

## F-276 v7 shared lock and setup telemetry (2026-08-31)

- **Confirmed (project evidence):** v7 adopts the exact lock pathname and
  identity protocol in frozen `scripts/run-oracle-land-texture-v2-isolated.sh`
  and `scripts/run-oracle-land-texture-v6-isolated.sh`: canonical
  `runtime/private/.land-v2-native.lock`, owner/no-group-or-other-write checks,
  held descriptor, path/device/inode comparison, and nonblocking `flock`.
- **Confirmed (project evidence):** v7 now sources
  `scripts/observer-collision-runner-lifecycle.sh` and passes its held capture
  descriptor facts to `tools/write_collision_prelaunch_setup.py`; process-free
  tests cover successful descriptor publication and missing/mismatched facts.

## F-275 v7 authenticated overlay and lifecycle repair (2026-08-31)

- **Confirmed (project evidence):** the v7 shell consumes the exact
  `tools/run_land_texture_selection_v7.py` environment-contract projection,
  including the artifact ID, and launches the overlay loader through the
  v6-shaped Gamescope/headless boundary. `tools/stage_land_texture_selection_v7_overlay.py`
  validates read-only source links, private Data, exact DDS/DLL/Address
  Library identities, and the dedicated five-master-plus-fixture
  `Plugins.txt`.
- **Confirmed (process-free):** the shared
  `scripts/observer-process-lifecycle.sh` and
  `scripts/observer-prefix-process-scan.py` provide bounded waits, exact
  prefix pidfd cleanup, and observed post-cleanup survivor counts. Tests use
  only project-owned fake children; no runtime behavior is claimed.
- **Confirmed (process-free):** the real setup-only branch reuses the v6
  authenticated private-prefix registry add/readback with the canonical v7
  overlay path, then performs v7-specific staging without enabling v6's
  shared overlay rewrite.
- **Pinned dependencies:** Proton 10.0 script SHA-256
  `f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e`,
  Gamescope `/usr/bin/gamescope` SHA-256
  `b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082`,
  and project headless launcher SHA-256
  `560b5830001eb70f5b0c9a0d8f1addbcb3050d39732966d6899711dfb1510075`.
  Their pinned sizes/modes are respectively 88099/0755,
  3396272/0755 (root-owned), and 3284/0644. The selected Wine inputs are
  pinned at 729712/0755, 16904/0755, 725048/0555, and 1121318/0555 for
  wineserver, wine64, unix ntdll, and Windows ntdll. These identities
  authenticate inputs only; no child was started.

## F-274 v7 lifecycle and pointer-match repair (2026-08-31)

- **Confirmed (project evidence):** `scripts/run-oracle-land-texture-v7-isolated.sh`
  holds the shared `.land-v2-native.lock`, creates fresh `land-v7-*` roots
  with owner-only mode and descriptor identity checks, and invokes the v7
  runner/finalizer only after authenticated staging. The fake-child tests are
  process-free; real launch remains review-gated. `tools/fake_land_texture_selection_v7_child.py`
  is a contract-shaped test child, not a Skyrim implementation.
- **Confirmed (native source):** `src/LandTextureSelectionProbeV7.cpp` refuses
  a controlled nested pointer match before the content helper. The only
  content path remains the v6 pointer-other/zero-ID/no-source gate followed by
  `NestedLandTextureContentProvenance`; no production sampler consumes it.
- **Confirmed (build identity):** the current rebuild is DLL mode `0755`, size
  `1516032`, SHA-256
  `e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360`; ZIP
  mode `0644`, size `518116`, SHA-256
  `d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b`, with
  an embedded DLL hash match. No private/proprietary/runtime bytes are tracked.

## F-273 v7 content-fingerprint implementation (2026-08-31)

- **Confirmed (pinned schemas):** xEdit commit
  `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `Core/wbDefinitionsTES5.pas:5258-5277`; Mutagen commit
  `8c353751dfe442d5bfa943f142543a2416b624e8`,
  `TextureSet.xml:3-16`; CommonLib commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/T/TESTexture.h:9-29` and
  `include/RE/B/BSFixedString.h:107-152`. These sources establish the
  bounded TXST texture slots and public runtime field shapes; they do not
  establish runtime loadability or selection semantics.
- **Confirmed (project-authored):** `tools/generate_land_texture_selection_assets_v7.py`
  constructs three 4x4 BC1/DXT1 files from fixed endpoint/block bytes. The
  outputs are build/stage products, not game assets: all are 136 bytes and
  hashes are recorded in
  `docs/experiments/land-texture-selection-v7-content-fingerprint.md`.
- **Confirmed (reproducible):** the v7 manifest SHA-256 is
  `7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57` and
  plugin artifact SHA-256 is
  `833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953`
  (121344 bytes). No runtime capture, proprietary binary, or generated DDS is
  tracked.

## Current F-272 v6 nested texture-set provenance and v0.3.75 artifact (2026-08-29)

- **Confirmed (retained runtime):** exactly one reviewed v6 `run-01` reached
  the nested diagnostic and refused at case/point `2/2` with zero
  observations. Its raw log is mode `0600`, size `1143`, SHA-256
  `f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; the
  Proton log is mode `0600`, size `344652`, SHA-256
  `913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
  The bounded terminal categories were pointer `other`, nested ID
  `zero-form-id`, and nested source `no-or-empty-source`. Cleanup/retention
  were clean, no retry occurred, and private bytes are not tracked.
- **Confirmed (pinned source):** CommonLibSSE-NG
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/T/TESForm.h:273-301,352-360` and
  `include/RE/B/BGSTextureSet.h:13-56`, provides the public form ID/source
  surface used by the shared v6 classifier.
- **Confirmed (frozen input):** v6 binds exactly to the v5 plugin
  `OgcLandTextureSelectionFixtureV5.esp`, size `121242`, SHA-256
  `0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`, and
  manifest SHA-256
  `67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.
- **Confirmed (offline build):** current v0.3.75 DLL mode `0755`, size
  `1485312`, SHA-256
  `568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a`;
  package mode `0644`, size `509952`, SHA-256
  `e6042b880e754beab94244f4dd223d3a0e43e7644add1bbd36839aedaffd6443`.
  No runtime was launched for this build.
- **Confirmed (offline finalization repair):** the v6 runner now validates the
  terminal projection before the complete-log or dedicated strict
  `--refusal-envelope` path. Only the exact nested diagnostic refusal is
  envelope-publishable; generic/malformed/cross-version refusals remain
  `native-log-refused` with no typed publication. Valid refused terminal and
  envelope files use individual owner-only exclusive writes and retain zero
  observations with a nonzero failed body. This does not claim a transaction
  spanning both files, and v2-v5 finalization is unchanged.
- **Historical design boundary (superseded by F-273):** xEdit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
  (`Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`), Mutagen
  `8c353751dfe442d5bfa943f142543a2416b624e8` (`TextureSet.xml:3-16`,
  `LandscapeTexture.xml:3-19`), and CommonLib
  `b93280e832f263dbef44e44cbe2936622a02f91a` (`BGSTextureSet.h:13-56`,
  `TESLandTexture.h:16-50`) establish public TXST/TNAM fields but not
  loadability or content preservation of a missing-path synthetic TXST. A
  future project-owned content fingerprint must first prove that boundary;
  any match would establish only nested content provenance, not selection.

## Historical F-271 v5 texture-set provenance differential and v0.3.74 artifact (2026-08-28)

- **Confirmed (format):** xEdit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`; Mutagen
  `8c353751dfe442d5bfa943f142543a2416b624e8`, `TextureSet.xml:3-16` and
  `LandscapeTexture.xml:3-19`; CommonLib
  `b93280e832f263dbef44e44cbe2936622a02f91a`, `TESLandTexture.h:16-50` and
  `BGSTextureSet.h:13-56`. Together they support required TXST OBND,
  nullable texture paths, optional LTEX TNAM, and the runtime textureSet field.
- **Confirmed (offline):** fixture SHA-256
  `0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`, size
  `121242`; manifest SHA-256
  `67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.
  It contains no texture paths/assets and keeps v4 WRLD/CELL/LAND bytes.
- **Unknown/Hypothesis:** no v5 runtime has been launched; a future pointer
  match would be provenance evidence only, not a selection result.
- **Confirmed (offline build):** v0.3.74 PE64 DLL mode `0755`, size `1482240`,
  SHA-256 `10da5bc08250e91ac0e47a47fcd93cf17ef143306e3814bfc953994cc340c003`;
  package mode `0644`, size `508733`, SHA-256
  `ad2c9ecf533b21093f273a885537a714e836e72d4882fdb4a3d1b1fec97d1e3a`.

## Historical F-270 v4 scalar-fingerprint diagnostic and v0.3.73 artifact (2026-08-28)

- **Confirmed (retained run):** the reviewed v0.3.72 v3-provenance run
  reached `PointReady`, then failed closed on
  `unexpected-texture-provenance` with zero observations. Bounded outcome
  SHA-256 is `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
  raw plugin-log SHA-256 is
  `004090f870bcd34532bb76db2e70271205bf3a75716c15ccf6f032108234b811`;
  Proton-log SHA-256 is
  `06ef1c9a5a32f13d205257bbea01496b43757e94d34bc4a04baf45e1d825606a`.
  Private bytes are not tracked.
- **Confirmed (format evidence):** xEdit commit
  `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `research/upstream/xedit/Core/wbDefinitionsTES5.pas:8000-8015`, and Mutagen
  commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
  `research/upstream/mutagen/Mutagen.Bethesda.Skyrim/Records/Major Records/LandscapeTexture.xml:3-19`,
  define the LTEX SNAM one-byte scalar. CommonLibSSE-NG commit
  `274b463677936660797b6ada518258fe5e235f3a`,
  `research/upstream/commonlibsse-ng/include/RE/T/TESLandTexture.h:40-50`,
  exposes it as `specularExponent`; this establishes a public scalar surface,
  not engine selection semantics.
- **Confirmed (historical offline build):** superseded `0.3.73` v4 fixture SHA-256 is
  `a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81`, size
  `120999`; manifest SHA-256 is
  `0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179`.
  The dedicated PE64 DLL is mode `0755`, size `1480704`, SHA-256
  `720cc1cb40da59315824770ff6b8237a32d7463c8f28076745671461c0d9d4aa`;
  package is mode `0644`, size `507944`, SHA-256
  `be4d07efae6fecab28a40518f665269b42b122b61ef38eb100046515b4c73375`.
- **Confirmed (differential boundary):** v4 keeps the v3 WRLD/CELL/LAND
  hierarchy and all complete record/group headers and payload bytes unchanged
  except the LTEX group-size byte and three LTEX record-size bytes required by
  three seven-byte SNAM insertions; TES4, WRLD, and LTEX version-label edits
  are the other six of nine exact byte replacements. It adds one SNAM scalar
  to each K LTEX plus version labels. The v3 artifact SHA-256
  `587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2` and
  semantic SHA-256 `975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`
  remain historical pins.

## Historical F-269 v3 provenance diagnostic and v0.3.72 artifact (2026-08-28)

- **Confirmed (retained run):** the reviewed v0.3.71 v3 run passed all
  admission/`PointReady` gates, then returned an unexpected non-null texture
  pointer and failed closed with zero observations. Bounded NativeRunOutcome
  SHA-256 is
  `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
  private raw plugin-log SHA-256 is
  `13bc27b3958b2437bb156dbaf9634eff65dc1f2416bd00e0ad5eabb44bc10656`;
  private Proton-log SHA-256 is
  `10459adc1c36cf188dd9c7f4c4d42c56a176d0f9b0aef53dfc64559257ca35ae`.
  These identities are retained evidence only; private bytes are not tracked.
- **Confirmed (offline):** the frozen v3 fixture remains 120978 bytes, SHA-256
  `587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`, with
  semantic SHA-256
  `975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`.
- **Confirmed (historical offline build):** project/plugin version `0.3.72`
  uses the dedicated `build/validation-win-land-v3-provenance/GrassOracle.dll`,
  mode `0755`, size `1490944`, SHA-256
  `a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3`;
  package mode `0644`, size `511061`, SHA-256
  `cc9a229e966d3b22ed7a0e50295de96bfbea822a1dff0b251cccd07fef33eabb`.
- **Confirmed (source pin):** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` exposes
  `TESObjectLAND::LoadedLandData::defQuadTextures[4]`,
  `quadTextures[4][6]`, and `loadedData` at
  `research/upstream/commonlibsse-ng/include/RE/T/TESObjectLAND.h:62-101`;
  `TESForm::GetFormID()` and `sourceFiles` are at
  `research/upstream/commonlibsse-ng/include/RE/T/TESForm.h:273-301,352-360`.
  This establishes the public diagnostic surface, not engine selection
  semantics. Pointer provenance and the engine rule remain **Unknown**.

## Historical F-268 v3 differential and artifact (2026-08-28)

- **Confirmed (retained run):** v0.3.70's v2 untyped WRLD lookup at local ID
  `0x000001` returned null; bounded outcome SHA-256
  `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8` and
  private plugin-log SHA-256
  `b3ab06010000f245d451183a685c543b9a1991dc88aa3e1ebbdd85d720e9d5bf`.
- **Confirmed (offline):** v3 maps only WRLD `0x000800` and LTEX
  `0x000801`/`0x000802`/`0x000803`; semantic SHA-256
  `975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`,
  fixture size `120978`, SHA-256
  `587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`.
  v2 remains frozen historical material.
- **Confirmed (historical offline build):** `0.3.71` v3 PE64 artifact size `1479168`,
  SHA-256 `255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843`;
  package size `507255`, SHA-256
  `8e0bc4ef0a8da3eabf0273b8b9b90b0f2a15e2a2e03a3f964cbb9c7d730729dd`.
- **Confirmed (offline runner boundary):** v3 and frozen v2 both bind the
  native launch lock to `runtime/private/.land-v2-native.lock`; the v3
  contention regression is synthetic and no live containment is claimed.
- **Source pins:** CommonLibSSE-NG `b93280e832f263dbef44e44cbe2936622a02f91a`
  (`TESDataHandler.cpp:28-55`, `TESDataHandler.h:199-208`,
  `TESForm.h:273-301,352-360`), xEdit
  `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
  (`wbDefinitionsTES5.pas:10645-10702`), and Mutagen
  `8c353751dfe442d5bfa943f142543a2416b624e8`
  (`Worldspace_Generated.cs:5218-5521`). These establish format/lookup
  context only; v3 runtime acceptance remains **Unknown**.

## Superseded F-267 worldspace-admission diagnostic and v0.3.70 artifact (2026-08-28)

- **Confirmed retained evidence:** the reviewed v0.3.69 run reached the LAND
  lifecycle/main-menu wait and emitted zero observations with
  `fixture-worldspace-refused`. The bounded `NativeRunOutcome.json` is mode
  `0600`, size `182`, SHA-256
  `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
  the private plugin log is mode `0600`, size `958`, SHA-256
  `1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11`.
- **Confirmed implementation:** current `src/LandTextureSelectionProbe.cpp`
  uses untyped CommonLib lookup followed by fixed type, local-ID, first-source,
  and bounded additional-source checks, mapping each record family to
  identity-free branch codes (`src/LandTextureSelectionProbe.cpp:148-367,605-649`).
  `tools/normalize_land_texture_selection_v2.py:66-129` admits exactly the
  204 reachable current producer codes; the intentional index-11 missing-LAND
  case has no lookup/parent/resolution codes. Generic
  `fixture-admission-refused` and `fixture-worldspace-refused` are rejected by
  the live path and are accepted only through the separate trusted-digest
  historical API for their documented retained logs.
- **Confirmed historical artifact:** project/plugin version was `0.3.70` in
  `CMakeLists.txt:3-7`; the historical v2 runner pin at
  `scripts/run-oracle-land-texture-v2-isolated.sh:14-26` targets the ignored
  PE64 `build/validation-win-land-v2/GrassOracle.dll`, mode `0755`, size
  `1479168`, SHA-256
  `b4e3183bcb5dec2b65c6b57ae4765f77ffb8161bb54b6dc44ebccae1d49af46a`, mtime
  `2026-08-28 20:08:35 -0500`. The package is size `507241`, SHA-256
  `5b6efc8e1832e4d3c10229e47006bcfa5bae3db14edf47ff638ee79904406b58`.
  The earlier provisional v0.3.70 build
  (`18173bb3fb8f1617bc97a581b577ee5050be48c06c013ac715f1609b1f820ea6`, package
  `d0ab2152a730647a480c55c801d601448efa54142360ddece1f2e9a49e34d07d`) was
  superseded by the source-array correction.
  Historical v0.3.68/v0.3.69 material and the collision artifact pin remain
  unchanged.
- **Confirmed upstream pins:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` (`TESDataHandler.cpp:28-55`,
  `TESDataHandler.h:199-208`, `TESForm.h:273-301,352-360`), xEdit commit
  `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
  (`wbDefinitionsTES5.pas:10645-10702`), and Mutagen commit
  `8c353751dfe442d5bfa943f142543a2416b624e8`
  (`Worldspace_Generated.cs:5218-5521`) are the offline source basis. They
  do not establish the runtime cause of the worldspace refusal.

## Superseded F-267 fixture-admission branch diagnostics and v0.3.69 artifact (2026-08-28)

The following v0.3.69 artifact and hashes are retained historical material;
they are not the current LAND runner pin.

- **Confirmed retained evidence:** the v0.3.68 run's bounded terminal carried
  `fixture-admission-refused` with zero observations; the native outcome was
  `admission` / `staged-surface-failed` with body `1`, cleanup `0`, retention
  `0`. Private raw-log and Proton-log identities are recorded in the current
  build report without reproducing their contents.
- **Confirmed implementation:**
  `src/LandTextureSelectionProbe.cpp:148-280,492-625` defines the closed
  admission result categories and maps plugin, worldspace, texture, cell, and
  LAND branches to bounded public labels. No runtime identity is serialized.
  `tools/normalize_land_texture_selection_v2.py:65-105,245-260` binds the
  accepted native refusal vocabulary and rejects arbitrary strings.
- **Confirmed dedicated artifact:** project/plugin version `0.3.69` is pinned
  by `CMakeLists.txt:3-7,44-52`; the ignored PE64
  `build/validation-win-land-v2/GrassOracle.dll` is mode `0755`, size
  `1472512`, SHA-256
  `48ded1a4fa63d5c2364cb82302adc84006123220088208772852c103238d6ea5`, mtime
  `2026-08-28 19:28:48 -0500`. Its package is size `505871`, SHA-256
  `58fb99b20f9f424de0e7c03725af314bf513bf989ea6e5e5b9f9f3ea0bfc8b12`.
  The historical collision artifact and prior v0.3.68 artifact remain
  unchanged.
- **Unknown:** the exact runtime admission branch is not established by the
  umbrella historical refusal. A future reviewed run is required; this source
  record authorizes no runtime.

## Current offline authentication hash table (2026-08-28)

These are current active source/spec pins after the F-267 typed-outcome
writer change. They are not native evidence and do not replace historical
hashes recorded in older entries.

| Boundary | SHA-256 |
| --- | --- |
| `tools/write_collision_native_outcome.py` | `4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b` |
| `tools/validate_collision_evidence_set.py` | `07426a24bb61401e180feb1a32e7784c21de3e9500fc59192fc22fa23b4ce00b` |
| `tools/set_rotation_static_ir_spec.json` | `68247b2184b5456552536f0d9165554946123a88c6342360509cdfb811400954` |
| `tools/set_rotation_static_ir.py` | `9acf38d1a32785ae273ea7a032f66d291e6d4d0fea33a0e4a75f15f8617a0ddf` |
| `tools/set_rotation_numeric_domain_spec.json` | `f59ca23c8fd7f521349842ba582d01c48d28deaa3f4e23468b7a7eb70eab33de` |
| `tools/analyze_set_rotation_adapter.py` | `58bbb219ff85c0446d9d2eb39749af73c35ce2dc4970e16fd0ebab05742db373` |
| `tools/admit_set_rotation_semantics.py` | `406a9bc227faa63a8f918943240b54a2e5e966290c953d95e09b7557a922c78d` |
| `tools/set_rotation_numeric_domain.py` | `2e7d98f0bd82d20d5b1ffa38c4574a1d758e2a7a975474b1a94206576e336bc0` |
| `tools/compare_set_rotation_bridge.py` | `10caa78c2970039d9d0a904c14d4ff76fde20946d4ef2c22f19e8c90f8092624` |
| `tools/admit_owner_rotation_candidates.py` | `1771ac785d12bd4d51a88687f6fb2349419a859b0f8d15a209a71c8566bc5638` |
| `tools/owner_rotation_m00_sequence_search.py` | `195debcb7f01b8ac45598984d21463ecbed2d00f70563e74dfe69e4921b70797` |
| `tools/set_rotation_internal_evaluator.py` | `4a5c873bf7c154880fd08097c7e04feeeffea992c071bbf3a5c23a52a3093889` |
| `tools/admit_owner_rotation_candidates_schema24.py` | `17f1661ef0a5c9c079603643c1d375d527c92d9e895faf8f3712349b5524a410` |
| `tools/analyze_controlled_owner_rotation_trace.py` | `d4ab539e12b3964b3575cfdc17b5a90e0022a2fa63f37561e5326628811e57c8` |
| `tools/analyze_controlled_owner_rotation_m00.py` | `b705edd242521e45a196ff6c0ae041fc77df7035f42f5e67e0406355fe2d971d` |

## F-267 superseded v0.3.68 LAND artifact and Gamescope environment boundary (2026-08-28)

- **Confirmed (historical project version/source):** the superseded dedicated
  LAND artifact was built from project version `0.3.68`; the `land-texture-v2`
  dispatch is in `src/Plugin.cpp:27-36` and the v2 event/mode contract is in
  `src/LandTextureSelectionProbe.cpp:16-36`.
- **Confirmed (pinned local build):** the ignored PE64 artifact
  `build/validation-win-land-v2/GrassOracle.dll` was built in the existing
  `grass-oracle-builder` toolchain using `Containerfile:1-30`, the pinned
  vcpkg commit `ec62869cdd9f80413abb5e4c1d8b68688df932f4`, and the existing
  compatible `/work/build/vcpkg_installed` prefix. It is mode `0755`, size
  `1468928`, SHA-256
  `7739bff0d2efb8f1fddcb682c90e49464edb329f704449d538bc08eeaecf914b`, with
  mtime `2026-08-28 19:05:33 -0500`; it contains the `0.3.68` version and v2
  probe strings. The package is `GrassOracle-0.3.68.zip`, size `505003`, SHA-256
  `787595bb1026f526876732f33ac25b4640e402f994d8f40117c5bae3babfc6c8`.
  The historical `build/validation-win-release/GrassOracle.dll` remains
  unchanged at SHA-256
  `d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be`.
- **Confirmed (runner boundary):** the LAND runner pins only this dedicated
  artifact at `scripts/run-oracle-land-texture-v2-isolated.sh:14-26`. The
  current pin is project/plugin version `0.3.69`, SHA-256
  `48ded1a4fa63d5c2364cb82302adc84006123220088208772852c103238d6ea5`;
  the v0.3.68 hashes above are retained historical material. At `:385-390`,
  one `env -i` allowlist reuses the authenticated Proton/profile/LAND array
  for Gamescope and invokes `/usr/bin/bash` directly after `--`; no second
  child `env -i` can erase Gamescope-generated display variables. Sensitive
  descriptors remain closed by the existing lifecycle helper.
- **Confirmed (offline tests):**
  `tests/test_land_texture_selection_v2_runner.py:795-917` statically binds
  the dedicated path/hash and version, and a fake Gamescope/child harness
  proves generated `DISPLAY`, `WAYLAND_DISPLAY`, and
  `GAMESCOPE_WAYLAND_DISPLAY` survive while the hostile sentinel is absent,
  required Proton/LAND variables survive, and sensitive FDs are closed.
  This harness never starts the real Gamescope or runtime.
- **Inference/Unknown:** the prior live graphics failure is consistent with
  the removed nested reset, but only a separately reviewed future run can
  establish whether this was causal. No live runtime was launched in this
  milestone and no generated/proprietary artifact is tracked.

## F-267 hermetic Steam-client staging boundary (2026-08-28)

- **Confirmed upstream source pin:** Valve Proton tag `proton-10.0-4b` resolves
  to commit `e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6`. The normal `run`
  implementation selects Wine's 64-bit `steam.exe` and appends the requested
  command at [`proton:1949-1973`](https://github.com/ValveSoftware/Proton/blob/e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6/proton#L1949-L1973);
  prefix setup is invoked at [`proton:1898-1900`](https://github.com/ValveSoftware/Proton/blob/e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6/proton#L1898-L1900)
  and normal `run` dispatch is at [`proton:2005-2013`](https://github.com/ValveSoftware/Proton/blob/e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6/proton#L2005-L2013).
- **Confirmed local binary evidence:** installed Proton's
  `files/lib/wine/x86_64-unix/lsteamclient.so` contains
  `%s/.steam/sdk64/steamclient.so` (SHA-256
  `2b7baae9b87ce195ec11ac8488c22b5085b1384a6e72cc70fa88b6b2f6413c7b`),
  while `files/lib/wine/i386-unix/lsteamclient.so` contains
  `%s/.steam/sdk32/steamclient.so` (SHA-256
  `4d0a96a09d3714f858d853f21e80a5489179bd0e66fadf7f7dcbf2ca6640f6a6`).
  These strings are local installed-binary evidence, not a cross-version
  contract.
- **Confirmed source identity:**
  `/var/home/luke/.local/share/Steam/linux64/steamclient.so` is a regular
  non-symlink file of size `46520512` with SHA-256
  `abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`;
  `/var/home/luke/.local/share/Steam/linux32/steamclient.so` is a regular
  non-symlink file of size `48880896` with SHA-256
  `79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.
- **Confirmed project implementation:** descriptor-relative source and
  private-HOME staging are in
  `tools/run_land_texture_selection_v2.py:233-637,841-960`; CLI size/hash
  binding is at `:1446-1549`; shell phase revalidation is in
  `scripts/run-oracle-land-texture-v2-isolated.sh:237-383,410-448`.
  Focused synthetic adversarial tests are in
  `tests/test_land_texture_selection_v2_runner.py:38-183,650-713`.
- **Inference/Unknown:** descriptor/path checks provide bounded provenance but
  not an atomic pathname-to-dlopen proof against every same-UID race. No
  native runtime or proprietary Steam bytes are tracked.

## Offline LAND texture-selection experiment (2026-08-28)

- **Confirmed upstream source pin:** NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`, [`src/RaycastHelper.cpp:521-597`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/RaycastHelper.cpp)
  establishes center-only versus ordered five-point requests, null skipping,
  and exact runtime-ID membership. CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`, [`include/RE/T/TES.h:67-76`](https://github.com/TESReloaded/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TES.h)
  and [`src/RE/T/TES.cpp:118-123`](https://github.com/TESReloaded/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/src/RE/T/TES.cpp),
  supplies only declaration/relocation context. `TESObjectLAND` layout at
  `include/RE/T/TESObjectLAND.h:62-75` is not selection evidence.
- **Confirmed project implementation:** the manifest and held analyzer are
  `tools/land_texture_selection_experiment_spec.json` and
  `tools/land_texture_selection_experiment.py`; tests are in
  `tests/test_land_texture_selection_experiment.py`. The canonical manifest
  payload hash is
  `c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`.
- **Unknown/refused:** no runtime result, coordinate/interpolation/tie or
  boundary policy, LAND sampler, emitter, provider/config change, or
  publication is established here.

## Strict load-order-bound NGIO FormID lists (offline, 2026-08-28)

- **Confirmed upstream source pin:** NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`,
  [`src/Config.cpp:64-70,147-152`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Config.cpp),
  declares the four semicolon form-list settings and descriptions;
  [`src/Hooks.cpp:82-116`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Hooks.cpp)
  parses them at main-menu open and turns empty resolved lists into null;
  [`src/Util.cpp:255-432`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Util.cpp)
  establishes empty-entry removal, first-colon parsing, hexadecimal IDs,
  source-visible `fe` removal, 24-/12-bit masking, plugin/live lookup,
  base/origin adjustment, and runtime-ID dedup/load-order behavior.
- **Confirmed project implementation:** strict binding is declared in
  `offline/include/ogc/NgioCollisionConfig.h:160-278` and implemented in
  `offline/src/NgioCollisionConfig.cpp:811-1125`; CLI deferral and the
  binding event are in `offline/tools/CompilePlan.cpp:947-985,1254-1292`.
  Exact descriptor refusal, resource-boundary, and unit coverage are in
  `offline/tests/NgioCollisionConfigTests.cpp:316-530`;
  the repeated public fixture is in
  `offline/tests/CollisionScenePreflightIntegration.cmake:540-625`.
- **Unknown/refused:** native list order/multiplicity/filter timing, native
  scene membership, texture sampling, Havok equivalence, and publication.

## Endpoint-authoritative capsule repair and NGIO source review (offline, 2026-08-28)

- **Confirmed upstream source pin:** [NGIO-NG `RaycastHelper.cpp` at
  `cae68b63291b221dc79d36dc2751da35735c3ed6`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/RaycastHelper.cpp)
  uses `hkpScale=0.0142875f`, scales the lower endpoint, and creates the
  capsule from local bottom zero to local `end-start` at lines 279-305. Lines
  325-335 confirm the `abs(oldRadius-radius)>1.0f` shape rewrite gate and its
  stale cached-height/extent consequence. Lines 89-131 confirm root-body
  filtering, no NGIO-side body dedup loop, accepted-pair append, and
  `earlyOut=true`; lines 437-452 confirm first returned body selection and
  cliff OR.
- **Confirmed project repair:** `offline/src/NormalizedCollisionSceneProvider.cpp`
  validates finite positive redundant span metadata without exact endpoint-Z
  equality. `offline/tests/NormalizedCollisionSceneProviderTests.cpp` now
  drives the actual query/provider path with independently rounded binary32
  endpoints; `offline/tests/CollisionCapsuleTests.cpp` and
  `offline/tests/CollisionBvhTests.cpp` add bounded numeric and traversal
  coverage; `offline/tests/NgioCollisionSceneQueryTests.cpp` covers repeated
  pair-only first-body visual routing.
- **Unknown/refused:** the source does not establish Havok tolerance,
  welding/backface behavior, simple-phantom order, callback multiplicity,
  early-out polling, native filtering timing, CELL membership/order, or
  hkpScale/raw-shape-cache equivalence. The project makes no native-scene or
  collision-CGID publication claim.

## Project-normalized NGIO mode-one capsule phantom (offline, 2026-08-28)

- **Confirmed upstream source pin:** NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`,
  `src/RaycastHelper.cpp:299-489` for capsule/box phantom construction and
  penetration-pair collection, `src/RaycastHelper.cpp:49-143` for body/layer
  filtering, and `src/RaycastHelper.cpp:521-691` for ordinary decision
  context. Pair entries do not establish ray contact geometry.
- **Confirmed project implementation:** normalized overlap and policy are at
  `offline/include/ogc/CollisionCapsule.h:1-55` and
  `offline/src/CollisionCapsule.cpp:1-380`; BVH broad phase is at
  `offline/include/ogc/CollisionBvh.h:105-125` and
  `offline/src/CollisionBvh.cpp:820-945`; pair provenance/provider mapping is
  at `offline/include/ogc/NgioCollisionSceneQuery.h:30-65` and
  `offline/src/NormalizedCollisionSceneProvider.cpp:645-845` (including its
  bounded narrow-phase candidate work count); pair-only
  validation/reduction is at `offline/src/NgioCollisionSceneQuery.cpp:600-870`.
- **Confirmed tests/fixture:** geometry/provider/query/config tests are at
  `offline/tests/CollisionCapsuleTests.cpp:1-160`,
  `offline/tests/NormalizedCollisionSceneProviderTests.cpp:390-470`, and
  `offline/tests/NgioCollisionSceneQueryTests.cpp:515-560`; deterministic
  mode-one fixture validation is at
  `offline/tests/CollisionScenePreflightIntegration.cmake:442-565` and
  `tests/validate_ngio_mode1_ndjson.py:1-75`.

CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` and Nifly
commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce` are pinned context sources;
this milestone adds no native narrowphase or transform-equivalence claim.

## Serialized capsule target-owner contract (offline, 2026-08-26)

- **Confirmed (upstream pin):** Nifly commit
  `965a1da1be7bff145b7b3435def5c04d6e8c8cce` declares
  `NiCollisionObject::targetRef` as `NiBlockPtr<NiAVObject>` at
  `include/bhk.hpp:340-345`; `bhkNiCollisionObject::bodyRef` is separate at
  `include/bhk.hpp:441-449`; serialization and child-index collection are at
  `src/bhk.cpp:11-18,46-60`.
- **Confirmed (project implementation):** the shared validator and target
  classifier are at
  `offline/include/ogc/NifPrimitiveChainOwnerIdentity.h:1-45` and
  `offline/src/NifPrimitiveChainOwnerIdentity.cpp:1-44`; direct/nested use,
  typed statuses/counters, and target census fields are at
  `offline/src/NifNativeCapsulePlacementDiagnostic.cpp:1-452`,
  `offline/src/NifNestedCapsulePlacementDiagnostic.cpp:1-498`, and their
  headers. CLI schema serialization is at
  `offline/tools/NifCollisionAssetSelect.cpp:1190-1265,1460-1725`.
- **Confirmed (tests):** parser-backed target fixtures and all identity/edge
  mutation lanes are at `offline/tests/NifCollisionAssetCatalogTests.cpp:1-80,864-1055`;
  schema/repeated-output integration is at
  `offline/tests/CollisionScenePreflightIntegration.cmake:50-180`.

```text
upstream_nifly_commit                  965a1da1be7bff145b7b3435def5c04d6e8c8cce
identity_header_sha256                  f1b744b762412d6137345a4f3beb7d9a8ccef07cd77da948945c49d2922b6810
identity_source_sha256                  c28cffa97cab376e5b6c5fd3afb85cc7931019ba582375d0c777d15416b77be6
collision_chain_header_sha256           41606ea6d33342bc6df6806b2ff278e26eb3a165200c2078935dc168255bcd26
collision_chain_source_sha256           0087cd7351553e8e40047abe8b664a4a49c51a54e0084d2fb4277185a82aec32
direct_diagnostic_header_sha256         b838428ca0e7e25db74b4b773dd5195920170aebf6df15221b171bac90df08a8
direct_diagnostic_source_sha256         8da7aad4a2bb554206f205fb18be0ad10bb9d59baddc0d324724abe33539eb93
nested_diagnostic_header_sha256         3de71667bb41f65a69d45dcc709b7ba7d91c67e8d16f15d296dd06625e6ac9c5
nested_diagnostic_source_sha256         03243ddd0d46f4f889d49084fa6342dc3e7b0762c00f58528a98510c7cc1b642
catalog_diagnostic_test_sha256          4c60735ff62d7c320ef7f6038c0192f96485411142c0ce2e7bda78aea93e449e
selector_source_sha256                 3b049b6df873131847e37a0a95cd131fb81eefa06bf0e4def61281705c47c93f
offline_cmake_sha256                   141be12a8632b454afbe2e26b31ce1a1c47086404da516b5c09c9c00989277c1
integration_test_sha256                13bba00e2fbcc588f8775816d937aab59cfca544b32732dfa7799cf2ce300b21
direct_schema10_stdout_sha256           252b525594b6546c3b08bfbcc81f8260589e75dac599b629842898671a621ed6
nested_schema11_stdout_sha256           e113692a85fe42a53638cc60967a346b5ec3acc784540c9d42969ace7a501d01
```

## Nested compatibility and typed-refusal counter repairs (offline, 2026-08-26)

- **Confirmed (project source):** the shared-composition adapter preserves the
  legacy owner-attachment failure mapping at
  `offline/src/NifCollisionOwnerAttachment.cpp:267-327`, with exact overflow
  sentinel/error and non-finite-input status/index/error regressions at
  `offline/tests/NifCollisionOwnerAttachmentTests.cpp:256-284`.
- **Confirmed (project test metadata):** parser-owned typed catalog lanes and
  aggregate ready/refusal, blocker, and zero-output invariants are at
  `offline/tests/NifCollisionAssetCatalogTests.cpp:1109-1263`. The strict
  signed-permutation gate leaves `sharedCompositionFailure` defensive and
  unreachable for admitted inputs; no gate is weakened to manufacture it.
- **Confirmed (upstream evidence pin):** the normalized parent*local order
  remains the Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`, cited
  at `include/Objects.hpp:33-50`, `src/Objects.cpp:43-67`, and the object
  transform references in ADR-0023. No new native-equivalence evidence is
  claimed.

```text
offline/src/NifCollisionOwnerAttachment.cpp       e98f483aa8430ded47ccee507c91fa26934b9f6107451d9ce5bff56f3a490416
offline/tests/NifCollisionOwnerAttachmentTests.cpp 0c1dbd104888662043b8bbeda8854deb2eb10c8efaf74d90c3dc55d4d6293728
offline/tests/NifCollisionAssetCatalogTests.cpp    609765196e8500dc1392ad4248930678628867fd18d7cadb6355e1a88e25b3d3
```

## Nested project-normalized capsule composition diagnostic (2026-08-26)

- **Confirmed (project source):** the shared composition declaration and
  contract are at `offline/include/ogc/NifNormalizedOwnerTransformComposition.h:13-61`,
  with validation and binary64 parent*local implementation at
  `offline/src/NifNormalizedOwnerTransformComposition.cpp:1-160`.
  The v3 nested diagnostic contract/statuses are at
  `offline/include/ogc/NifNestedCapsulePlacementDiagnostic.h:17-157`, with
  closed signed-permutation gates, placement routing, counters, and bounded
  transactional output at
  `offline/src/NifNestedCapsulePlacementDiagnostic.cpp:1-475`.
- **Confirmed (parser/test):** parser-backed fixture generation and nested
  composition/refusal assertions are at
  `offline/tests/NifCollisionAssetCatalogTests.cpp:64-287,859-1107`.
  Existing owner attachment behavior remains covered at
  `offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-329`.
- **Confirmed (CLI, historical pre-target-owner boundary):** the opt-in
  schema-9 aggregate branch was at
  `offline/tools/NifCollisionAssetSelect.cpp:1202-1255`; deterministic
  integration coverage was at
  `offline/tests/CollisionScenePreflightIntegration.cmake:128-180`.
  The current target-owner contract is the versioned schema-11 branch pinned
  above.
- **Confirmed (upstream evidence pin):** serialized local-to-parent transform
  meaning and composition order remain pinned to Nifly commit
  `965a1da1be7bff145b7b3435def5c04d6e8c8cce`, specifically
  `include/Objects.hpp:33-50`, `src/Objects.cpp:43-67`,
  `include/Object3d.hpp:488-563,1093-1098,1121-1124`, and
  `src/Object3d.cpp:323-328`, as recorded by ADR-0023. This milestone adds
  no native equivalence claim.

## Schema-25 public branch-triad selector and role contract (2026-08-26)

- **Confirmed:** `tools/owner_rotation_branch_triad_search.py:20-287` uses
  held owner/no-follow reads, hash-before-parse, and race checks for its
  versioned spec and clean-room math source. Its SHA-256 is
  `d16446d8ccb4ec4f48c82b69784e0ca1bec7e980dc7a537deeabbef30b6db567`;
  `tools/owner_rotation_branch_triad_math.py:1-333` is independently authored
  integer/Fraction binary32 arithmetic with SHA-256
  `9eccef39836ba533c7ac0c5e237ecce7784324a4dd62ed0f04aa305ae53ee20e`;
  the selector specification has SHA-256
  `99b25d859bd83048e98974ec5c90bab50d1d012d3e6fc783912fea3859867e9a`.
- **Confirmed:** quaternion generation, exact matrix construction, finite /
  rotation gates, strict branch terms, complete candidate-family comparison,
  deterministic ranking, and aggregate result assembly are at
  `tools/owner_rotation_branch_triad_search.py:148-287`. The bounded result
  has result digest
  `a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b` and
  reuses the authenticated schema-24 certificate result
  `9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.
- **Confirmed:** the schema-25 role/marker/fixture contract is
  `tools/schema25_owner_rotation_branch_contract.py:20-148` (SHA-256
  `beb2d24fbbdbcf50d937308f90cb20eab6e0a54f65d77e1e3ff5a028121de632`) and
  its specification is SHA-256
  `095cc0a4d5d1ccb4a7f5d12eed2a29df6c0c1bf117d59343ad553629a94a2084`.
  It authenticates exact role order, branch markers, selected matrices, and
  public-only diagnostic status. Focused tests are
  `tests/test_owner_rotation_branch_triad_search.py` (SHA-256
  `3ee0070a54c7fc9773fc3ed1e1c7bbb875bed2c44d4732f710b4a85a8332783f`) and
  `tests/test_schema25_owner_rotation_branch_contract.py` (SHA-256
  `0d9e2fc7792be6afb67a221612b57dd7f47e20108bac42eca4fb3697c551e102`).
- **Confirmed (native source chain, offline/static):** the schema-25 native
  envelope, strict branch/role/matrix checks, and schema dispatch are in
  `src/CollisionProbe.cpp:3019-3255,3971-3991,4255-4366` (SHA-256
  `b6cc1bd2e0ae2eb6ff093f34f45bbb67d92d204850617015c5286fc51b35be35`),
  `src/CollisionProbeContract.h:17-40,468-477` (SHA-256
  `163e18503906b582a230feddc09b307049b323f0eb30d5ea78174d54a7317598`), and
  `src/CollisionProbeContract.cpp:723-826,1915-1950,2240-2253,2415-2459`
  (SHA-256 `461f376734fce0c8819d7acb0e0be536c58af627b483b5eadd42492802955e41`).
- **Confirmed (compatibility pin):**
  `tools/analyze_set_rotation_adapter.py:36,750-764` remains the historical
  adapter's authenticated source join and is rebound to the current probe
  source hash (SHA-256
  `22516ffa3a4473392ea0110531853b08cca228c04a4c7773025ad0ddc083ceb4`).
- **Confirmed (held reader/validator):**
  `tools/summarize_collision_capture_schema25.py:16-375` (SHA-256
  `6f9bcf573187b8a4307be296bf9e652f96c0b5472741fd2a43df5a62c7c9d9ff`)
  accepts only schema 25, exact pine05 fixture/role/marker/matrix identity,
  and complete native quaternion/motion lanes. It refuses mixed schema-23 or
  schema-24 fields and validates the historical body through an in-memory
  schema-24 adapter. Held validator dispatch is at
  `tools/validate_collision_capture.py:310-400` (SHA-256
  `3552b32e17a3bda40e9a5460c7c96d09d5ab49d0638e1ef088f41b178319a28d`),
  and schema-25 manifest publication accepts only the current plugin identity
  `d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be` while
  preserving the historical default. Its source is
  `tools/write_collision_capture_manifest.py:20-31,309-347` (SHA-256
  `9e8c87f0c0d6371044a2cf1fc437ba30407180f5132305ea813a965423c1bad5`).
- **Confirmed (aggregate compatibility):**
  `tools/analyze_controlled_owner_rotation_branch_triad.py:37-175` (SHA-256
  `31c3f8e64b860300a22df2cc6393f7775e1033f332c71714a9dd12795d377e76`)
  accepts the exact ten-role public records and the additional bounded
  metadata emitted by the schema-25 summarizer, while rechecking lane digests.
- **Confirmed (isolated runner):** the closed schema-25 branch mode, explicit
  role/order contract, environment scrubbing, private derivative staging, and
  descriptor-bound publication/validation gates are in
  `scripts/run-oracle-collision-isolated.sh:5-195,347-405,430-595,1024-1042`
  (SHA-256
  `c2d946bf2be6608d7e3f21a2dce9cb365b72c92ea650c8b04c7c3381d409b6df`).
- **Confirmed (private patch):**
  `tools/patch_controlled_branch_triad_rotation.py:16-315` (SHA-256
  `5aa2d135e3ccd4fa2c02a304ebb846fb993a88e119c7d7f6c927d49e402f0442`)
  authenticates the retained 57,395-byte source and exact original words,
  creates one ignored 0600 destination with exclusive/no-follow descriptors,
  writes only the selected nine words, and verifies changed offsets/readback.
  The runner's closed mode and role/staging/validation gates are at
  `scripts/run-oracle-collision-isolated.sh:5-195,347-405,430-585,1024-1042`.
- **Confirmed:** candidate, summarizer, analyzer, patcher, held validator,
  and C++ contract tests pass in the current offline tree. No game, modlist,
  runtime, provider, collision, CGID, or production source was read; no native
  schema-25 capture is claimed. Private source/derivative identities are
  recorded only as ignored hashes in the research log.
  Focused test sources are `tests/test_schema25_branch_evidence_tools.py:1-327`
  (SHA-256 `0b6e2effae6045494c68065ca0845acdb3beb24a689bccffbc0d67c6e8c6eb26`),
  `tests/test_collision_capture_validation.py:1-401` (SHA-256
  `7b67abee12b038fc92ffcf20aa111e72c9d85b4458426cc44c4c5719febd367c`), and
  `tests/CollisionProbeContractTests.cpp:440-540` (SHA-256
  `71271795805800fc56d8b7b6d6ecc5f2632f31f01f859297f41189334ee9e5d4`).

## Schema-24 m00 binary32 equivalence certificate (2026-08-26)

- **Confirmed:** `tools/schema24_m00_equivalence_certificate.py:39-162,170-275`
  implements held owner/no-follow reads, race revalidation, hash-before-parse,
  closed spec validation, and authenticated dependency loading. Its SHA-256 is
  `c8c9854c883ac3f48257bbe88c8be0d17d7fdd5ff94f8a82bf5e196dc71afaa1`.
  The clean-room integer/rational dependency at
  `tools/schema24_m00_equivalence_math.py:21-165,167-235` has SHA-256
  `1247e50b9360ff38f5c5a7293c237f7c457fd76181c9b0aa9c071f87c8d2cf73`.
- **Confirmed:** proof construction, complete exponent-domain/boundary checks,
  exhaustive significand tie accounting, numerator-lane implication, and
  aggregate result assembly are at
  `tools/schema24_m00_equivalence_certificate.py:286-372,376-452,457-520,524-613`.
  The fixed specification
  `tools/schema24_m00_equivalence_certificate_spec.json` has SHA-256
  `599c1db92c6efa343aef45cd9aba2624f532eb09a6b5c547e71937b6615ec82a`.
- **Confirmed:** the focused tests in
  `tests/test_schema24_m00_equivalence_certificate.py:49-225` cover the
  independent Fraction identities, exponent/significand boundaries, RN-even
  tie handling, relaxed-domain refusal, spec/dependency tamper and held-file
  replacement, no private/runtime access, deterministic digests, and frozen
  schema24 search/spec hashes. Test source SHA-256 is
  `0012bb4dcf15448b97d99d419b634567635cdc1eb56ffd031fa20fb0d2dfcfaf`.

The certificate's canonical result digest is
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.
No upstream binary, private capture, game/modlist, runtime, provider,
collision, CGID, or production source was read.

## Bounded offline m00 sequence-order search (2026-08-26)

- **Confirmed:** the project-authored implementation
  `tools/owner_rotation_m00_sequence_search.py:59-116,173-179,201-223,259-318,369-451`
  generates row-major matrices from binary32-normalized quaternions, applies
  the finite scale-one rotation and strict m00/trace gates, compares both
  exact sequence orders, and emits aggregate-only output. Its fixed
  specification is `tools/owner_rotation_m00_sequence_search_spec.json`
  (SHA-256
  `b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4`).
  The implementation source SHA-256 is
  `3d138ae9c614c3b96df64616ae592d9c22001d7590396b0cfb89fa4d7a54d6c5`.
- **Confirmed:** the integer binary32 implementation used by this experiment
  is the project source `tools/admit_set_rotation_semantics.py` (SHA-256
  `d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8`),
  with finite-word/domain and correctly rounded arithmetic at
  `:190-202,205-234,237-262,323-365`. No upstream binary, private capture,
  game, modlist, or runtime source was read for this search.

## Schema-24 largest-diagonal-m00 discriminator and rebuild recovery (2026-08-26)

- **Confirmed:** `tools/analyze_controlled_owner_rotation_m00.py`,
  `tools/summarize_collision_capture_schema24.py`, and the versioned
  `tools/admit_owner_rotation_candidates_schema24.py`
  (which authenticates the frozen legacy candidate source), and
  `tools/validate_collision_capture.py` define the separate schema-24 marker,
  exact public matrix/fixture gate, held-root checks, and bounded aggregate
  candidate result. The m00 analyzer authenticates its candidate and
  versioned summarizer source bytes before compiling them and emits no private
  paths, addresses, or capture words.
- **Confirmed:** `tools/patch_controlled_m00_rotation.py` authenticates the
  retained source bytes and exact original matrix, then writes only an ignored
  `captures/private` derivative through held no-follow directory descriptors,
  exclusive 0600 creation, fsync, and descriptor-bound readback. The public
  tests cover the source hash/mode, destination reuse, symlink parent, and
  changed-byte shape refusals.
- **Confirmed:** `tests/test_controlled_owner_rotation_m00.py` and the direct
  C++ contract test cover schema24 marker identity, control absence, role
  closure, 288 one-bit matrix refusals, the m00 radicand association, and the
  bounded synthetic candidate partition. The 36-candidate partition digest is
  `b22b03a1f33b8fd6a67a6972186cc360f24c5a4296dc0489227a9bf3d4e3fb8a`.
- **Confirmed:** the staging-only m00 preflight completed, then the first
  original m00 role stopped with held `native-log-set-rotation-target-refused`:
  the old plugin emitted schema 23 without the m00 marker. That failed root is
  retained and excluded; no later original role was run.
- **Confirmed (offline):** the existing pinned builder rebuilt the plugin and
  package with four-way concurrency. The ignored replacement DLL is 1,431,040
  bytes with SHA-256
  `400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766`.
  Schema24 runner/validator/analyzer pins require this identity; schema22/23
  retained evidence remains on its historical identities.
- **Confirmed (bounded retained evidence):** the replacement m00 roles and
  pine05 control completed held validation with terminal success and clean
  cleanup/retention. The schema24 analyzer returns two exact m00 candidate
  sequences that collapse to one exact output class, and therefore refuses
  `sequence-order-ambiguous` rather than selecting one operation order.
- **Unknown:** which of the same-corpus m00 expressions corresponds to native
  operation order. No provider, compile-plan, CLI, CGID, GUI, or production
  path is authorized by this diagnostic.

The completed retained result is path-free in its public projection:

```text
candidate_family_count   36
candidate_exact_count    2
candidate_exact_semantic_classes 1
candidate_result         owner-rotation-m00-candidate-refused / sequence-order-ambiguous
candidate_results_sha256 8ea671c449ad637ad4c4a61559830bdae6c6373ede37d165aa43478644a93f53
source_identity_sha256   e70b543a9cd20ad59da2148989fa0ac8c16a408532f38854b0235aaa4e59c5ab
manifest_identity_sha256 10b81a8596a442e7b076f4393dd6021461cb5c0bc0ceb1f629988c37a3eb8f28
log_identity_sha256      7087b6a510f58371ab4acf3a405c6e87f45fea6d9186c2c83877fed3413859f3
```

Current m00 source identities:

```text
tools/analyze_controlled_owner_rotation_m00.py d11babca032487214763f6e26d3b724ae4db52d25e11a4a3ed7a08c11a2badb6
tools/admit_owner_rotation_candidates_schema24.py 93bf441ed59c302c46a57a4ccd89c9b52858ecb8b35b00dc989cdbaf76307e7c
tools/summarize_collision_capture_schema24.py   da54de106b29845408f08d998b71d18cb3d1d1bdeef92f80a5283e7fe7113bff
tools/validate_collision_capture.py             e0b23713f29b7c46f9ce2408aa856d26ea6990c0e80a8dbd66d269669ab77a70
tools/patch_controlled_m00_rotation.py         040b03aeb5956333be11bfb7b9bec0228a6b93c94951fbc41a27165c559f0c58
scripts/run-oracle-collision-isolated.sh        62767eece21016037c58a56bb84d74d6461ab19c4756be52c6f66b5d013bcf0a

The post-build identities are recorded without private capture content:

```text
GrassOracle.dll                                  400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766
src/CollisionProbe.cpp                            b6cc1bd2e0ae2eb6ff093f34f45bbb67d92d204850617015c5286fc51b35be35
tools/analyze_set_rotation_adapter.py             924e459ed0f40a32251a5c13ee3521de0d4f38ff1bf2bd47eb602cc643431fbc
```
```

## Catalog-derived direct-capsule placement diagnostic (offline, 2026-08-26)

- **Confirmed:** `offline/include/ogc/NifNativeCapsulePlacementDiagnostic.h`
  and `offline/src/NifNativeCapsulePlacementDiagnostic.cpp` define the
  catalog-order adapter, exact path/radius/translation gates, bounded typed
  statuses, and transactional aggregate storage. The adapter calls only the
  existing `EvaluateNativeCapsulePlacementCandidate` seam and emits no raw
  asset data.
- **Confirmed:** `offline/tests/NifCollisionAssetCatalogTests.cpp` builds
  synthetic NIF bytes through `BuildNifCollisionAssetCatalog` before testing
  identity, positive-Z, trace-positive, and refusal cases. The full diagnostic
  serializer in `offline/tools/NifCollisionAssetSelect.cpp` reports schema 8
  bounded candidate counters and primitive semantic-blocker aggregates after
  the unchanged catalog-only schema-3 branch.
- **Confirmed:** `tests/test_nif_catalog_placement_reachability.py` guards the
  only source-level callers of the adapter: its own implementation, the
  aggregate selector, and the parser-backed adapter test. No provider,
  compile-plan, CGID, generation, runtime-plugin, or GUI module references
  the builder.
- **Boundary:** this is an offline diagnostic join. It does not clear the
  semantic blockers retained by the catalog, compose arbitrary transforms, or
  reach providers, compile plans, CGID, or GUI behavior.

```text
offline/include/ogc/NifNativeCapsulePlacementDiagnostic.h  3f7fd0126fcb5c83fd9a57a70ba85b1ad9ccda8c04371f435836cd607e81ba24
offline/src/NifNativeCapsulePlacementDiagnostic.cpp        74504f9e6b740049153b45492db71e4c0232569cec85a3512cd5d4abfc6b9320
offline/tests/NifCollisionAssetCatalogTests.cpp             609765196e8500dc1392ad4248930678628867fd18d7cadb6355e1a88e25b3d3
offline/tools/NifCollisionAssetSelect.cpp                   862de38084d50f5b5db95714ac9ec49803fdd093067c56698e5d4f4b851c2617
offline/CMakeLists.txt                                      4a4ac786f2f81ed66c63f81ab92a51b19dd456cf0a2c81e4a6bbbdc21a808af5
offline/tests/CollisionScenePreflightIntegration.cmake      aeacfece92a8f44c03f68bf3d5a48eddfff0ea41ceb05874c6c436b2495a2cbe
tests/test_nif_catalog_placement_reachability.py             6a2f32c3f23f2c866f3988df9f9616abe73451091b9eebdff488e14bd32bec3f
```

## Exact trace-positive owner bridge seam (offline, 2026-08-26)

- **Confirmed:** `offline/include/ogc/NativeOwnerRotationBridge.h` and
  `offline/src/NativeOwnerRotationBridge.cpp` define the v2 isolated owner
  seam. It recognizes one exact public trace-positive row-major matrix in
  addition to the unchanged identity and positive-Z quarter-turn inputs, then
  calls the integer binary32 primitives and the owned SetRotation v2 bridge.
  No generalized conversion or production caller is added.
- **Confirmed:** `offline/tests/NativeCapsuleRayTests.cpp` exercises the
  exact-matrix status, owned-bridge routing, positive-zero padding, capsule
  routing, and all 288 one-bit refusals. `offline/tests/NativeOwnerRotationBridgeProbe.cpp`
  is a CTest-only aggregate probe; `tests/test_native_owner_rotation_bridge_parity.py`
  checks its actual-result digest against authenticated public reciprocal
  arithmetic and a distinct divide-by-rounded-scale competitor. The aggregate
  digest is `1c9c058ff46d6c4f` (4 quaternion lanes, 9 motion lanes). The
  controller authenticates `tools/admit_owner_rotation_candidates.py` by
  held no-follow descriptor, owner/mode/identity checks, bounded readback, and
  SHA-256 `b4892a2c49842b40d95abd4023edf8ad46c2c4b82fce2dd2b1ba715fb56023c`
  before compiling its bytes; it does not import that pathname.
- **Boundary:** the shared `offline/src/SetRotationNumericBridge.cpp` integer
  add/sub/mul/div/sqrt primitives have no host floating-point dependency and
  are used only by the disconnected numeric/owner diagnostic seams. Native
  owner semantics, collision/provider behavior, and production/CLI/CGID
  equivalence remain **Unknown/refused**.

Current source identities for this extension are:

```text
offline/include/ogc/NativeOwnerRotationBridge.h f15b9a14837e10328fe7a66ec4762d2422110bdb4ec7946551bbbda8614f58d4
offline/src/NativeOwnerRotationBridge.cpp       09b02be8265534f2770ccedd600cac87bcce7d44db0b9af79acedcd734db5776
offline/include/ogc/SetRotationNumericBridge.h  d7500c5cbea5df89f0f8eb5f320c91e03611aaffd57ac31e7721b95fe5d1c024
offline/src/SetRotationNumericBridge.cpp        50c2d31da6241fb810adcc43bdd3d2fafb8dc26295d17f0e1c13f06abb305762
offline/tests/NativeCapsuleRayTests.cpp         d07df82a4afc19b6e1596e580572db19ab24f4869a1a672919a64df1155012da
offline/tests/SetRotationNumericBridgeTests.cpp ec67d8fdd1bf6915d89208c60af5a02cd898b9b48cb485f4bf8caeadae9521af
offline/tests/NativeOwnerRotationBridgeProbe.cpp 8e4ba31327c7e1f8e58cc5449b4cd993d00197cc6d0551445db10e4a7d315717
tests/test_native_owner_rotation_bridge_parity.py 50179a0473150dda42123bb6b62e948d875fcdb470c952f221180cff45d4ceed
tools/admit_owner_rotation_candidates.py          b4892a2c49842b40d95abd4023edf8ad46c2c4b82fce2dd2b1ba715fb56023c0
```

## Typed-phase exact-three/control candidate result (2026-08-26)

- **Confirmed:** exactly three fresh typed-phase controlled trace roots and
  one fresh typed-phase pine05 control completed sequentially after held
  validation. The bounded analyzer selected
  `reciprocal-trace-positive` uniquely from the two-candidate family, with
  12/12 quaternion and 27/27 motion lane matches; the
  `divide-by-rounded-scale-trace` candidate matched 9/12 and 15/27. Both
  candidates had zero refused records.
- The result digest is
  `107e38659e873b7630a1873aeeb9d47c9f186d61d6920de98e06df825146fa7a` and
  source-identity digest is
  `49952af5ee00a6c4363c06a8aa537136df3fe584eb84f7cc1881fc7d7617460f`.
  The analyzer source is
  `73cac9bbf524a595e90f5b2da14b36398619de6e12160a96a0a1d9011a6827f0`.
  Setup/outcome artifact identities remain the canonical
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
  `a8f183e08a8efa5e328f5dbf8cf5e02693fe57152183973a335b0f6449200e8e`.
- **Boundary:** no raw private logs or captured values are published. The
  result is bounded to the pinned runtime/plugin and one public
  trace-positive matrix; general conversion, native ownership/composition,
  collision, CGID, and production equivalence remain **Unknown/refused**.

## Historical controlled-model staging-only live confirmation and typed-phase role reset (superseded by the exact-three/control result)

- **Confirmed:** one fresh
  `--prelaunch-staging-only --stage-controlled-owner-model` invocation for the
  pine05 fixture completed selected-Proton setup/profile, fresh-prefix
  initialization, registry add/readback, controlled-model staging,
  authenticated setup publication, and cleanup-before-retention, then exited
  before a Proton game launch or Skyrim. The canonical setup artifact is the
  owner-only 150-byte record with SHA-256
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`.
- **Confirmed:** the analyzer now accepts only the exact fresh role names
  `20260826-owner-rotation-trace-typed-phase-01`, `-02`, `-03`, and
  `20260826-owner-rotation-trace-typed-phase-pine05-control-01`; original,
  `retry-*`, and `post-staging-*` names are rejected before evidence
  evaluation. Its reviewed source identity is
  `73cac9bbf524a595e90f5b2da14b36398619de6e12160a96a0a1d9011a6827f0`.
- **Historical Unknown:** no valid schema-23 trace/control evidence existed at
  that preceding checkpoint. The
  controlled staging-only result does not identify the suppressed phase of
  the retained post-staging-01 failure or establish native conversion,
  collision, CGID, or production behavior. F-244 subsequently records the
  completed exact-three/control result.

## Typed setup publisher phases and controlled-model staging-only path (offline/static, 2026-08-26)

- **Confirmed:** `scripts/observer-collision-runner-lifecycle.sh` maps
  authenticated loader outcomes to the fixed internal statuses `120`, `121`,
  and `122`, while
  `scripts/observer-collision-prelaunch-setup.sh` maps only their allowlisted
  phase names to launch-stage reasons. The outer fail-closed status remains
  125 and the historical generic reason remains available for unknown errors.
- **Confirmed:** the runner accepts `--stage-controlled-owner-model` only
  with `--prelaunch-staging-only`; the controlled-model child uses the pinned
  source/hash transaction and does not enable trace capture or reach Gamescope,
  the headless launcher, a Proton game launch, or Skyrim. Selected-Proton
  verify-only/profile, prefix initialization, and registry add/readback remain
  setup operations inside the fresh isolated prefix.
  The offline full-shaped test invokes this real child and the authenticated
  setup writer, checking destination bytes, held descriptors, setup success,
  and no launch sentinel.
- Current reviewed source identities are lifecycle
  `bf62356bb6498513a5332d728ba4ec9c38741a70c30cdeb83ffa92ec730ba53f`,
  prelaunch helper
  `1c51a927c455b2ade2ebd920fa46cadf6bae3a43a11dbb22d52a989d1aafaee6`,
  runner `19238b9ba0a114ed05cfcb30ed6bc24d844db317ad11052229345c2d4defa719`,
  native writer
  `2358d8abbd235e233185579888054b4b6540eb626cf37809b0d7c2899d45b2dc`,
  and setup writer
  `86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39`.
  These are local source-audit identities, not immutable same-UID shell
  authentication.
- The current dependent static-reader identities are validator
  `c3186fb8b703847b09ee3aed0b5c3328a05cb85e725fa4e82bfc447d9b3733a6`, static
  IR `bcc081c9df5770f640bae8fcb848d48be6a772dc9747d0874f091fb1ccb84752`,
  static spec `b312315ca5eb2555caa4506fc239f0f6029f8b4beca1dc17223e3832106dd409`,
  admission `d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8`,
  candidate `b4892a2c49842b40d95abd4023edf8ad46c2c4b82fce2dd2b1ba715fb56023c0`,
  numeric source
  `0db9e21635b8ebffe96d9aebb5007c537785691e19d1d6059644030fea6f0797`.
  The numeric spec is
  `f0adb84b977187d508745f663d24246df9a2100dd95c8fad576d3597aaabd352`.
  The historical controlled-trace analyzer was
  `9300de16289e1028faf709141977b414e95b85d57c8f656d783cb5b16ff8cd8b`; the
  current analyzer identity is recorded in the typed-phase entry above.
- **Unknown:** the exact suppressed phase of the retained post-staging-01
  failure is unchanged. No runtime/capture command was run for this repair.

## Historical post-staging schema-23 trace-role migration (superseded by typed-phase reset, 2026-08-26)

- **Historical confirmed checkpoint:** `tools/analyze_controlled_owner_rotation_trace.py`
  then accepted only the exact fresh `post-staging-*` role names and rejected
  the retained original and `retry-*` failure roles before evidence
  evaluation. Those names are now retired because post-staging-01 is retained
  failure evidence; the current analyzer accepts the typed-phase names in the
  current entry above.
- The historical source identity was
  `c498dbd75080000cd5f6d24ceefe720062417ce2b2dc40e36ee997bb1898c38d`.
  Schema 23, emitter/plugin, validator, candidate, and exact-three/control
  semantics are unchanged.
- **Unknown:** no runtime or capture command was run for this historical
  migration. The next action at that checkpoint was exactly one fresh
  typed-phase-01 trace; F-244 subsequently records the completed typed-phase
  exact-three/control sequence.

## Live staging-only boundary confirmation (one approved run, 2026-08-26)

- **Confirmed:** one fresh approved `--prelaunch-staging-only` invocation
  completed normal full staging and authenticated setup publication, then
  proved cleanup before retention and exited before Gamescope/headless/Proton
  game launch. Its schema-1 setup record is 150 bytes with SHA-256
  `6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
  the exact success tuple
  `staging-preconditions/success/child_status=0/reason=setup-complete`.
- **Confirmed:** the staged plugin, Address Library, Skyrim.ini, and
  SkyrimPrefs.ini identities were respectively
  `8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0`,
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`,
  `f768ae9431893d7e06d1f40a627b649e4d2450d1a31a8341755fbcd7ef2ed6cf`, and
  `a28875337fa5fec511d99a325fef97c5081af874de059fde468597ae9b307a03`.
  No native/capture artifact, `SHA256SUMS`, or `CleanupFailure` artifact
  remained; one registry match was confined to the retained isolated private
  prefix. No user Steam/Skyrim prefix was used.
- **Unknown:** the prior full-mode-only telemetry-publication child cause
  remains unproven. F-243 separately confirms the controlled-model staging
  variant. Schema23/native conversion, collision, and CGID behavior remain
  unproven. F-244 subsequently records the completed typed-phase
  exact-three/control sequence. No further runtime command was run in this
  preceding checkpoint.

## Full prelaunch staging-only boundary (offline/static, 2026-08-26)

- **Confirmed:** the reviewed local runner source
  `scripts/run-oracle-collision-isolated.sh` now routes
  `--prelaunch-staging-only` through the existing descriptor-bound prelaunch
  helper and exits before the Gamescope/headless launcher. The lifecycle
  finalizer is in `scripts/observer-collision-runner-lifecycle.sh`; the
  prelaunch writer/helper contracts are unchanged.
- Current audit digests are runner
  `d91a391232b5a4438da60dc6d8175c71e59cf64437bffebe5ba36e29fd7f434c`,
  lifecycle
  `2f8cb98914468c559b9d49f1c6f14eb54a0500e9c922e586c0100721071d6d8c`,
  and prelaunch helper
  `7ef20c8d80a8387b07e91e2424f52e46d8ad1aa5180912a7ef887dd14abb30e6`.
  These are reviewed local-source audit identities, not immutable same-UID
  runtime authentication.
- The live boundary is confirmed narrowly in the entry above. The prior
  full-mode-only telemetry-publication cause remains unresolved.

## Authenticated telemetry publishers (offline/static, 2026-08-26)

- **Confirmed:** `scripts/observer-collision-runner-lifecycle.sh` provides the
  shared inline source-loader boundary used by the prelaunch and native
  outcome helpers. It authenticates canonical owner-safe bytes with
  O_NOFOLLOW/CLOEXEC, a bounded 4 MiB read, held/path identity revalidation,
  exact SHA-256, and source-FD closure before compile/exec. The runner and
  sourced shell helpers remain reviewed local code, not immutable same-UID
  self-authentication.
- The runner pins
  `tools/write_collision_prelaunch_setup.py` at
  `86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
  `tools/write_collision_native_outcome.py` at
  `121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`.
  Offline tests cover source hash/symlink/mode/size, deterministic post-read
  identity mutations, source-FD closure, and capture-only descriptor
  inheritance. No runtime/capture command was run for this repair.
- Current reviewed shell source identities are lifecycle
  `6ca19bd138cf91863385b83467f07aeb6be3eaacf65efb3bb064f3d012db1da1` and
  prelaunch helper
  `a65cdb7b6f9d5d5aaba3bf126fb3c9b14e0c5bf1b05aeafb1606417fa3d2211f`.
  These are audit digests, not immutable same-UID runtime pins.
- Validation: focused publisher/prelaunch/native tests — 75 passed; full
  Python discovery — 580 ran, 6 skipped; CTest — 35/35; four relevant shell
  harnesses and local documentation-link checks passed.

## Historical schema-23 controlled trace boundary (offline/static; superseded by the exact-three/control result, 2026-08-26)

- **Confirmed:** `src/CollisionProbeContract.h` pins the emitted capture
  schema at 23 and names legacy schema 22 explicitly; the C++ serializer,
  summarizer, held validator, and controlled trace analyzer preserve the same
  split. Schema 22 remains the frozen historical grammar and digest; the new
  trace marker is not accepted in schema 22.
- Current source pins are `tools/summarize_collision_capture.py`
  `00ffd88d19f1c0e9d774431c2660b394c2e24715bbe320b939d3842acc139c4a`,
  `tools/validate_collision_evidence_set.py`
  `6c6bab854dc1442947618b3faaa02e092d777c279d1b35a7cd4ca2b40fb9a93b`,
  and `tools/analyze_controlled_owner_rotation_trace.py`
  `73cac9bbf524a595e90f5b2da14b36398619de6e12160a96a0a1d9011a6827f0`.
  The telemetry writer is pinned by dependent readers at
  `121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`.
  The rebuilt schema-23 plugin is identified only by digest
  `8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0` and
  size 1,428,992 bytes.
- **Confirmed:** exactly one authorized first trace attempt reached the
  runner's bounded terminal outcome `body=125/cleanup=0/retention=0` with
  `launch-failed` before valid capture publication; no later trace/control
  run was made.
- **Historical Unknown:** no valid schema-23 controlled trace/control runtime
  evidence existed at that preceding checkpoint. F-244 subsequently records
  the bounded exact-three/control result; native conversion and production
  semantics remain outside scope.

## Current authenticated static pin chain (offline/static, 2026-08-26)

- **Confirmed:** the telemetry-writer change is transitively authenticated by
  the current schema22 validator, schema23 trace analyzer, static semantic
  admission reader, owner-candidate reader, and numeric bridge readers. The
  current hashes are writer `121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`,
  validator `6c6bab854dc1442947618b3faaa02e092d777c279d1b35a7cd4ca2b40fb9a93b`,
  admission `f9e601171d3e91dd0b52bb927e516bd0c9f334ba0a0e33fc47043ac1f095abbb`,
  numeric source `b85b6ba8a4505cd1b482bfc5485e7213a1518aa15d4c69f85fc62611858eeee2`,
  numeric artifact `77f56e1a08414739696b434c08e152294ab6362d5d25e2c94970a31f16428ddd`,
  and static-IR specification `6bbdda1dfc81b916f53bbf77bd8789de20ef8a4f84ab4a685df892cf91acc28a`.
- **Confirmed:** the numeric certificate recomputes to
  `f406691ab8035ff047512258832040b274ed215e994ea9fb9636adf86605374e`;
  the bridge comparator source is
  `4988c698460ca9af97d8074ad2087146df91fa2d23d0c142ee615e23405a39c4`.
  These are provenance changes only; schema22 evidence and schema23 runtime
  status are unchanged.

## Fresh setup-only and retry-series runtime boundary (2026-08-26)

- **Confirmed:** one fresh setup-only diagnostic passed the bounded
  `registry-readback/success/setup-only-complete` contract with child status 0;
  it intentionally published no native capture. One fresh retry-series trace
  then ended with `launch/telemetry-publication-failed` and
  `body/cleanup/retention=125/0/0`; no setup/native record or stock-control
  result exists.
- **Unknown:** the suppressed setup-publication child cause and all native
  owner-conversion semantics. The failed first series was not reused, and no
  further runtime command was made.

## F-133 reciprocal-trace candidate (offline, 2026-08-26)

- **Confirmed:** the retained historical clean-room comparator identity is
  pinned by SHA-256
  `745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189`.
  This source was not executed, copied, or included in the public result.
  F-133 in `docs/FINDINGS.md` and the corresponding F-133 research entry
  document the historical reciprocal expression.
- **Confirmed:** the project candidate implementation uses only the
  authenticated integer binary32 helpers already pinned by the tool. Current
  candidate tool/spec hashes and the bounded aggregate are recorded below in
  the exact current section.

## Current exact rational owner-rotation competitors (offline, 2026-08-26)

- **Confirmed:** `tools/admit_owner_rotation_candidates.py` now evaluates the
  final-only textbook and direct component-sqrt/copysign candidates using
  exact integer/rational arithmetic. Its square-root rounding compares the
  exact squared value against representable midpoints and applies ties-to-even;
  it does not call host `sqrt`, float, or Decimal approximation. Final-only
  exact-rational zero is positive zero; direct copysign uses the sign bit of
  exact binary32 skew subtraction, including negative zero. Spec hash is
  `858d4a0cecafc025aa3fc0eacd14e490bb44689d86dc605d51a1539c5e80db56`.
- Updated tool hash is
  `15a3fdac0655a11ede7c08db21162e7468115c2f32ac89100cb0beaec6a38286`.
  The unchanged retained result is 7 groups/21 runs, q0/q1 7/7, candidate
  family 34, exact candidates 0, and `no-exact-candidate`; summary digest
  `bece91caa5dc57b0b7c6fc9bfd069b7aeaf828b2d7c029c9f1281dcf2c2a6d2d`.
  The family includes the pinned F-133 reciprocal-trace candidate; this
  section supersedes the earlier pre-candidate wording above.
- **Unknown/refused:** no generalized converter, native ownership, engine
  semantics, or production collision/provider/compile-plan/CLI/CGID behavior
  is established.

## Superseded bounded owner-world rotation candidate checkpoint (offline, 2026-08-26)

- **Confirmed:** `tools/admit_owner_rotation_candidates.py` authenticates the
  exact retained role names, schemas, fixtures, owner-only file identities,
  legacy six-entry manifests, duplicate-key-free capture JSON, finite
  owner-world matrices, native motion fields, and q0/q1 agreement before
  evaluating words in memory. `tools/owner_rotation_candidate_spec.json`
  closes the 33-entry diagnostic inventory and records
  `production_integration=false`.
- Historical hashes at the pre-exact-competitor checkpoint are tool
  `e610dc0ec7c01d3110cdc7080403078cc96f5176c7b24f7bfaa2ae21a6264772` and
  spec `f2175e5543c51093b3c7af9a613d12fc28bb6a342053f21f3df273959d00d141`.
  The tool authenticates the exact arithmetic source at the current pinned
  v2 comparison checkpoint (`tools/admit_set_rotation_semantics.py`,
  `37f93b6940652532e21b3cf402983e7c48ebb9348bbda192ffe4fdbeb9c3b1ac`).
- Diagnostic aggregate: seven groups, three runs per group, q0/q1 agreement
  7/7, candidate family 33, exact candidates 0, refusal
  `no-exact-candidate`; candidate summary digest
  `48c0355edbbfe45c02bf84f237114c8701a4a7d986c1e7ff1db56645d437c659`;
  manifest aggregate `7c33efd6a9a94bd3009448423c08aaad84d6b8ed43936ade392a98f3aa59be66`.
  Final-only-rounding and direct-component-sqrt/copysign were not yet
  implemented at this historical checkpoint. F-230 above supersedes this
  section and records their exact rational evaluation and zero-exact result.
- **Unknown/refused:** no generalized converter, serialized rigid quaternion
  causality, native ownership, nested composition, engine semantics, or
  production collision/provider/compile-plan/CLI/CGID behavior is established.

## Bounded owner rotation to owned SetRotation bridge (offline/static, 2026-08-26; superseded by ADR-0078)

- **Historical confirmed:** `offline/include/ogc/NativeOwnerRotationBridge.h` and
  `offline/src/NativeOwnerRotationBridge.cpp` define the isolated by-value
  owner-matrix lookup. It recognizes only documented identity and positive-Z
  quarter-turn row-major bit arrays, names their exact XYZW quaternion words,
  calls `EvaluateSetRotationNumericBridge`, verifies padding lanes `[3,7,11]`
  are positive zero, and exposes only the first three lanes of each padded
  column. `offline/src/NativeCapsulePlacement.cpp` has no fallback hard-coded
  motion matrix.
- Source hashes are header
  `4533ff8de480fdbb06c864b18bc40efad5690c24dd5b531db3f24097c2143c62`, source
  `6fb1440183fafc5b40ac34f14ca5ef490861405d0c80c62f81510d1c8c72d8c2`,
  placement
  `3f560ee82763279278800cdbaee6bc64b4bc1f9d17ff594238e4fe5dbb151aea`, and
  test
  `5e0deece21db7b9929785d0837c7450ef9eeccaa6aa78c306a68652cd8a109f8`.
- **Unknown/refused:** this is a two-input diagnostic join only. General Ni
  conversion, nested composition, native `hkpMotion`, scene membership,
  collision/provider/compile-plan/CLI/CGID behavior, and production
  equivalence remain outside the contract.

The current three-input extension and its current source hashes are recorded
in the `Exact trace-positive owner bridge seam` section above and ADR-0078.

## Authenticated schema-22 C++ bridge comparison (offline/static, 2026-08-26)

- **Confirmed:** `offline/tests/SetRotationNumericBridgeCompareProbe.cpp`
  implements a fixed 39-record, 17-token ASCII stdin protocol and emits only
  bounded statuses/counts. `tools/compare_set_rotation_bridge.py` authenticates
  the schema-22 admission source/context, bridge header/source, numeric source
  and spec/certificate, probe source, and expected probe binary digest through
  held owner-only no-follow descriptors before comparison. The CTest
  `offline_set_rotation_numeric_bridge_compare` covers synthetic success,
  mismatch/refusal, malformed protocol, and probe identity/hash boundaries.
- Source hashes are probe
  `d096509b7be955f05677ce56d80c05555568903ce156f8672258351f65d70428`,
  controller
  `4988c698460ca9af97d8074ad2087146df91fa2d23d0c142ee615e23405a39c4`,
  tests
  `24c27f17ff0a88a2f7748c130b810f7b223472457935b91524fcbdc8634e0398`,
  and CMake
  `6be37cea813d41dc0c8d19c00e459129437c37043f992a5f246b25bafb91656b`.
  The reviewed build executable is pinned for the diagnostic run by
  SHA-256
  `29a50d2cb22e14ff05bf9c50aaf19aeacd7bfc427e6b9114a4f8eb58b24e8858`.
- **Confirmed diagnostic result:** the retained exact-four set is
  `compare-only-mapped`, with 468/468 matched lanes, zero refusals, zero
  mismatches, and aggregate comparison digest
  `6d973808c8f698f48e1b284367dbf3032d9438348633ae2b74ece22a9b938053`.
  The v2 bridge accepts the exact captured inputs under `abs<=2`; no private
  values or paths are emitted. This remains numeric source-to-owned-bridge
  evidence only.
- **Unknown/refused:** native quaternion provenance, general `hkpMotion`
  semantics, collision/provider/compile-plan/CLI/CGID behavior, and production
  integration remain separate refused proof gates; no production path imports
  this seam.

## Tracked C++/Python numeric bridge parity (offline/static, 2026-08-26)

- **Confirmed:** `offline/tests/SetRotationNumericBridgeProbe.cpp` (fixed
  seed/boundary generator and bounded status protocol) and
  `tests/test_set_rotation_numeric_bridge_parity.py` (authenticated expected
  side, no-follow source load, bounded parser/comparator, and negative tests)
  are wired into `offline/CMakeLists.txt` as the named CTest
  `offline_set_rotation_numeric_bridge_parity`.
- Current source hashes are probe
  `119e16ecff2be4adc52fea4285c802dbdd5dd177173d6b790dfb36863e727c1e`,
  harness
  `e120217d6332362069af8bbd2f2918d7ff3fe54f8c46c46a09d9083f0c2cdb55`, and
  CMake `272ef85116d7a203d054028f2762c52f61892bc431e826051e6d8b56236f99e5`.
  The exact run reports seed/count/totals and three aggregate digests in the
  build report. No corpus is tracked or printed.
- **Boundary:** this is cross-language parity, not an independent Python
  proof. The independent Fraction fixtures in the C++ bridge test remain the
  separate oracle evidence; native and production claims remain refused.

## Owned-buffer C++ SetRotation numeric bridge (offline/static, 2026-08-26)

- **Confirmed:** `offline/include/ogc/SetRotationNumericBridge.h` (contract,
  status, size, and by-value API at lines 12-63) and
  `offline/src/SetRotationNumericBridge.cpp` (fixed-limb arithmetic and
  owned evaluation at lines 19-602) implement the disconnected
  four-word/twelve-word word-oriented bridge. The public input/output storage
  sizes are 16/48 bytes; the API has no output pointer and returns output by
  value. The implementation uses fixed integer limbs and does not import the
  Python evaluator or any private artifact.
- **Confirmed contract pins:** numeric artifact
  `tools/set_rotation_numeric_domain_spec.json` is
  `77f56e1a08414739696b434c08e152294ab6362d5d25e2c94970a31f16428ddd`; its
  certificate is
  `f406691ab8035ff047512258832040b274ed215e994ea9fb9636adf86605374e`.
  Current bridge/test source hashes and CTest commands are recorded in the
  build report. The C++ tests use public vectors independently generated by
  the exact Fraction oracle and do not contain captured/private words.
- **Unknown/refused:** this source set proves numeric storage and graph
  parity only. Native source mapping, object ownership, SetRotation side
  effects, collision/provider/compile-plan/CLI/CGID semantics, and production
  integration remain outside the contract.

## General numeric SetRotation domain certificate (offline/static, 2026-08-26)

- **Confirmed:** `tools/set_rotation_numeric_domain.py` authenticates
  `tools/set_rotation_numeric_domain_spec.json`,
  `tools/set_rotation_static_ir_spec.json`, and the authenticated admission
  source through held `O_NOFOLLOW|O_CLOEXEC` owner-only descriptors. The
  numeric artifact binds the complete 40-instruction helper order, named
  constant roles, exact operation offsets, and the `2 -> 4 -> 8 -> 9 -> 17`
  bound derivation for v2. Current hashes are in the build report.
- Current hashes are `tools/set_rotation_numeric_domain.py`
  `b85b6ba8a4505cd1b482bfc5485e7213a1518aa15d4c69f85fc62611858eeee2`,
  `tools/set_rotation_numeric_domain_spec.json`
  `77f56e1a08414739696b434c08e152294ab6362d5d25e2c94970a31f16428ddd`, and
  `tests/test_set_rotation_numeric_domain.py`
  `7c9788c5c914f55e551c418644d2d7e89863da3ff6c58d7585258f1b1e5248cb`.
- **Confirmed test boundary:**
  `tests/test_set_rotation_numeric_domain.py` uses a structurally independent
  exact Fraction midpoint oracle and covers domain edges, mutation/symlink/
  mode refusal, admission-source symlink/mode/oversize/replacement attacks,
  the largest-subnormal/least-normal midpoint for both signs, signed-zero
  output words, nonzero-subnormal intermediates, bounded iterables, and
  deterministic normal inputs. No private values, captures, addresses, or
  proprietary artifacts are tracked.
- **Unknown/refused:** this source set establishes numeric behavior only. The
  existing evaluator remains exact-corpus-only and no production code imports
  the new numeric seam; native ownership, engine semantics, and collision/CGID
  equivalence remain outside the boundary.

## Schema-22 exact-three pine04 plus pine05 control evidence (2026-08-26)

- **Confirmed:** the closed evidence-set validator accepts three distinct
  pine04 experiment roots and one distinct pine05 absence-control root. The
  bounded result has `capture_schema=22`, `agreement=true`,
  `absence_verified=true`, and `pine04_runs=3`.
- **Public aggregate digests:** normalized summary
  `4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154` and
  source identity
  `67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f`.
  All setup/outcome and cleanup/retention statuses are zero; no raw records,
  constants, addresses, or private paths are published.
- **Unknown/refused:** this supports only the normalized experiment/control
  claim. Native ownership, complete engine semantics, evaluator promotion,
  and production collision/CGID equivalence remain separate gates.

## Schema-22 Phase-B pine04 observation (one run, 2026-08-26)

- **Confirmed:** one fresh experiment-only pine04 record passed the current
  held capture validator with schema 22 and the exact caller-local range
  contract. It reports only normalized counts/sizes/kind; no address or raw
  native value is published.
- **Bounded evidence digests:** semantic record
  `30b25c565b0f05e13c04ecde2245f2d73805c7b62c7b50d7d9744bdc04fde188`, log
  `94690a78ec666897e318bab36d5c6e943411a33137a8d944998a3d22da901b15`, and
  manifest `e957815753dc01a3ddca2faa56da53fa7b2aaea0d893206a94358c536daf3b4d`.
- **Unknown:** one run is supporting evidence only. Exact-three agreement,
  pine05 absence, native ownership, and semantic/evaluator promotion remain
  pending or refused.

## Schema-22 Windows plugin rebuild (offline, 2026-08-26)

- **Confirmed build identity:** the existing pinned builder image ID is
  `f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5` and
  its image digest is
  `sha256:55e7e2d5a87947428d369ef1608962ac7736b13e3d9af767ffcb3b19cdc8120a`.
  The target containing `src/CollisionProbe.cpp` was built with four-way
  parallelism and packaged without deployment.
- **Confirmed artifact pins:** the ignored DLL is 1,427,456 bytes,
  SHA-256 `f2aed6201be7ea15c12984f96b0e4871c9040efb1138b554e2bda15e27dac47b`;
  the ignored package is 489,449 bytes, SHA-256
  `4ace83b5dae872992cfb6eb50e32897477d4357a674361b8ed30536efb64ed2a`.
  Current schema-22 collision tools bind the DLL digest; the Address Library
  pin is unchanged.
- **Unknown:** this is compilation and pin evidence only. No runtime,
  capture, or native range observation was performed.

## Schema-22 caller-local range contract (offline/static, 2026-08-26)

- **Confirmed implementation pins:** `src/CollisionProbeContract.h` and
  `src/CollisionProbeContract.cpp` define/serialize schema 22 and the fixed
  range group; `src/CollisionProbe.cpp` performs checked integer half-open
  interval checks around the experiment-only calls. Current hashes are in the
  build report.
- **Confirmed validator boundary:**
  `tools/summarize_collision_capture.py`,
  `tools/validate_collision_capture.py`,
  and `tools/validate_collision_evidence_set.py` require the exact schema-22
  group and reject stale schema-21 records. Authenticated source pins move together;
  no private capture or address-derived value is tracked.
- **Confirmed bounded admission boundary:**
  `tools/admit_set_rotation_semantics.py` is now rebound to the accepted
  schema-22 aggregate and requires the exact range group for each pine04 role,
  strict pine05 absence, authenticated adapter/layout evidence, and the full
  candidate/model gates. Its current SHA-256 is
  `37f93b6940652532e21b3cf402983e7c48ebb9348bbda192ffe4fdbeb9c3b1ac`.
  The result is corpus-bounded only; the observed range proof is joined to,
  not inferred from, the adapter/layout result.
- **Confirmed diagnostic seam:**
  `tools/set_rotation_internal_evaluator.py` (SHA-256
  `8461d14816803b3052294baa5cc3ce7b624e2552ac92b0a8fe72e9dfea28b176`)
  authenticates the admission source and accepts only exact membership in the
  declared thirteen schema-22 inputs. It is not imported by production code.
- **Confirmed within the accepted evidence set:** the exact-four held result
  establishes the bounded observed non-overlap claim for three schema-22
  pine04 records and the pine05 absence control. Semantic admission is now
  confirmed only within the exact schema-22 corpus; broader native semantics
  remain separate gates, and the historical schema-21 set is not evidence for
  this field group.

## SetRotation adapter attribution and normalize-first gate (offline/static, 2026-08-26)

### Current provenance correction

- **Confirmed:** sqrt/division validation is independently structured around
  exact adjacent-midpoint predicates; its current focused test source hash is
  `dab06fd549c08fc247983098db8a1481db748dfdeb70c137b4fe242c8a7484c8`.

- **Confirmed:** the historical adapter log is admitted only at full-log SHA
  `cf772b3f140ce0ae7b45f0593ea5895c162b5972c8b96a239913599ac9101cea` and
  manifest SHA
  `772b4db1ccbf7248a9ddf746cc7915af60dd5db8fbb233811ecc9a955a25fd01`.
  Both are read through held no-follow descriptors; the manifest has a closed
  six-entry grammar and binds the log entry.
- **Confirmed:** CommonLib field/layout evidence is authenticated from exact
  header pins, rather than a hard-coded checkout commit: `hkpMotion.h`
  `af0e21f226d789e74972a957b513687203aad5350d065aeb86a985040c8c4132`,
  `hkMotionState.h`
  `1745535fe76e240eea12ae7c42e43d367dae16718c2ad8a794ce307228934fe6`,
  `hkTransform.h`
  `17b28407bdbdf9b9efef6816619f2d5563892d311a264829332370a96c7b99eb`,
  `hkRotation.h`
  `a4c689d6a6d795af4a36f5939c5a8b4e8c082fcb982e77971b5815fba2e0b4ce`, and
  `hkMatrix3.h`
  `8b0c5e242622a7d84ffde4aa515440e144aca7291d53a546c2bfdcca6b915096`.
- **Confirmed:** adapter decoding uses a sealed descriptor and capped,
  timeout-bounded output streaming. No named temporary or mutable pathname is
  reopened. The derived adapter/layout join is still only a controlled-path
  attribution; native source/workspace non-alias and general engine ownership
  remain **Unknown**.

- **Confirmed by authenticated offline tests and the retained historical
  window:** `tools/analyze_set_rotation_adapter.py` reads only an owner-safe,
  bounded private log, authenticates the entry adapter
  `[0xB32870,0xB3287F)` at SHA-256
  `bb1e504d0bb3013b4dbc5493786c3acae4e309c63ea08fc771f0c838bb441435` and
  target adapter `[0xBE65B0,0xBE65C2)` at SHA-256
  `6c84bed1cf8f62cf7005ee667e0c08cbec36c688c71bc4766e1ee47d13401b78`, and
  verifies their normalized tail-jump semantics and INT3 boundaries. The
  analyzer source is pinned in the build report and authenticates
  `tools/analyze_loaded_window.py` at
  `a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25` before
  decoding.
- **Confirmed as bounded controlled-path attribution:** the adapter register
  roles and the project capture source agree on `hkpMotion*+0x20` as the
  motion-state workspace and matrix-column offsets `0/16/32` as the helper
  stores. The exact header pins above are declaration/layout evidence only;
  they are not runtime behavior evidence or a general ownership claim.
- **Confirmed within the approved private set:** integer-significand
  normalize-first and transposed competitors miss `80/80/80` and `91/91/91`
  lanes respectively. All named candidates are evaluated and report a unique
  canonical match. The model remains diagnostic-only because source-role
  distinction does not prove native pointer non-alias.
- **Unknown:** general external hkpMotion ownership, native source/workspace
  pointer inequality, and complete SetRotation semantics. No production,
  provider, collision, CGID, runtime, or hook path imports this analyzer.

## SetRotation caller provenance and candidate gate (offline/static, 2026-08-26)

- **Confirmed by deterministic tests and one read-only held-set validation:**
  `tools/admit_set_rotation_semantics.py` checks the authenticated normalized
  caller/helper windows for the `RDX` input, `RCX=R8` workspace argument,
  helper offsets `0/16/32`, and post-call non-overwrite. It reports the
  path-local proof digest and a bounded candidate inventory without exposing
  private words, paths, or runtime bytes.
- **Confirmed within the private evidence boundary:** the canonical candidate
  matches `468/468`; layout, lane, constant-slot, arithmetic, MOVHLPS,
  SHUFPS, sign-mask, normalize-first, and normalize-first-transposed
  alternatives have stable nonzero mismatches on all three roots. The
  complete inventory is evaluated and unique for this corpus.
- **Unknown:** source/workspace native pointer non-alias, general external
  object ownership, and complete engine semantics. The evaluator remains
  refused and no production/provider/collision/CGID path imports this tool.
  Current tool/test hashes are recorded in the build report.

## SetRotation semantic admission candidate (project sources, 2026-08-26)

- **Confirmed by offline tests and one read-only private validation:**
  `tools/admit_set_rotation_semantics.py` authenticates the held evidence-set
  validator, summarizer, setup/outcome validators, static IR, and exact static
  specification before reading the four role roots. It keeps native words in
  memory and emits only bounded role metadata, named classifications, and
  aggregate SHA-256 values. The caller provenance pass is at lines 471-645,
  candidate comparison at lines 646-709, and admission wiring at lines
  833-918. It records caller-supplied `RDX` forwarding and the authenticated
  `RCX=R8`/`RDI=R8` aliases without asserting adapter origin. Its current
  source hash is recorded in the build report.
- **Confirmed by structured synthetic tests:** nominal-zero lanes require
  exact positive-zero bits; negative-zero alternatives fail closed because
  XORPS is bitwise. The operation trace binds SHUFPS immediates
  `41,fe,a5,1a,b1,8d`, MOVHLPS source-high-to-destination-low, scalar lane
  preservation, and the three output stores.
- **Confirmed within the private evidence boundary:** the closed constant
  classification digest is
  `421eef8a1a87931240d9e76cc8fc304c79dd89a3834d927d88d9b192f8bcd1bf`, the
  MXCSR classification digest is
  `d8c09684f882d1f2cdd1cdffae699d9a55abdd2facc09990f2057aea93c00f6`, and
  the integer binary32 candidate agrees with `468/468` lanes. The candidate
  output digest is
  `d19a312ab55dc675253ae9df5e5e155a91952d737936ec3beab58f2e616e72d9`.
- **Historical/superseded:** the preceding candidate checkpoint reported
  `semantic-admission-refused` before the schema-22 exact-four range group was
  joined. The current admission result is recorded in the schema-22 section
  above; it remains corpus-bounded and does not admit production/provider/
  collision/CGID paths.

## Normalized SetRotation static-helper IR checkpoint (project sources, 2026-08-26)

- **Confirmed by offline tests:** `tools/set_rotation_static_ir.py` validates
  `tools/set_rotation_static_ir_spec.json` against the approved normalized
  summary/source identity digests, helper RVA/range/hash, 139-byte caller
  hash, three operand RVAs, normalized shuffle/arithmetic order, all three
  helper result stores, direct call `0xBE65FE`, and post-call `0xBE6603`.
  The verifier authenticates the canonical decoder
  `tools/analyze_loaded_window.py` at SHA-256
  `a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25` and
  corpus validator `tools/validate_collision_evidence_set.py` at SHA-256
  `dbbcff72cb2c37892a564d0b0de258a94c436fda569fe88ba3fef43b6fe76339`
  through held no-follow source descriptors. The normalized record contains
  no code bytes, raw constant words, private paths, or proprietary assets.
  The project-owned verifier source is the reproducible pin for this
  checkpoint; its final SHA-256 is recorded in the build report.
- **Confirmed by adversarial tests:** digest/count/RVA/order drift,
  unsupported instructions, constant-association promotion, candidate
  ambiguity, symlink/namespace/oversize spec input, and nondeterministic
  output refuse. `tools/set_rotation_internal_evaluator.py` is a disconnected
  input-domain seam only; it accepts signed zero, rejects non-finite and
  nonzero-subnormal words, and refuses before arithmetic.
- **Confirmed within the private evidence boundary:** schema-21 authenticates
  the ordered same-image constant operands. Their words/digests are not
  retained in the tracked IR. **Unknown:** their mathematical/operation
  semantic association, complete external ownership/aliases, MXCSR state and
  safe intermediate domain. No evaluator or production/provider/collision/
  CGID integration is admitted. No runtime command or new private capture was
  used.

## Approved schema-21 evidence set (project evidence, 2026-08-26)

- **Confirmed by independent review and read-only validation:** the four
  role-labeled ignored capture roots contain three distinct pine04 experiment
  records and one distinct pine05 absence control. The validator result is
  schema 1, event `collision-loader-set-rotation-evidence-set`, with
  `pine04_runs=3`, `agreement=true`, `absence_verified=true`, normalized
  summary digest
  `4153dd9f93b77dab7ebcd22acc52ce9a9d9e469ac2c60a4549a55a3d776fbee8`, and
  source-identity digest
  `be6b7abfc487047b660cebc21ed46abec2026cc3bf5099057bca15e14a1b9e9e`.
- **Confirmed by the same bounded result:** setup/outcome records are
  canonical successes, held identities and manifests are valid, audited
  source identities agree, cleanup/transport/unit remnants are absent,
  pine04 passes flags `0/1`, pine05 passes `0/0`, and ABI-observer evidence is
  absent. This supports only normalized schema-21 experiment evidence and
  pine05 absence; external engine/collision/CGID/ownership/complete-semantics
  equivalence remains unproven.
- **Next admitted boundary:** normalized static-helper instruction/data-flow
  IR plus a disconnected clean-room bit-level internal
  quaternion-to-three-column-matrix evaluator. The validator source is pinned
  at `tools/validate_collision_evidence_set.py` SHA-256
  `dbbcff72cb2c37892a564d0b0de258a94c436fda569fe88ba3fef43b6fe76339`.

## Experiment-only ABI absence and environment scrub (project sources)

- **Confirmed by offline tests:** `tools/validate_collision_capture.py:35-82,287-345`
  checks the complete normalized ABI-observer field set on the held published
  record; non-empty values fail before semantic success.
- **Confirmed by offline tests:**
  `scripts/run-oracle-collision-isolated.sh:307-323` constructs the launch
  environment with `env -u GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER`,
  and `tests/test_oracle_collision_modes.sh:53-67` verifies both no assignment
  and inherited-variable removal. No runtime command ran.

## Schema-21 experiment-only evidence-set boundary (project sources)

- **Confirmed by offline tests:**
  `tools/validate_collision_capture.py:1-340` reads the already-published
  `GrassOracle.log` through a held capture descriptor, authenticates the
  bounded summarizer source, and retains the capsule/SetRotation/motion-window
  semantic checks without pathname rereads. The validator source hash and
  summarizer pin are in the reproducible build report.
- **Confirmed by offline tests:**
  `scripts/run-oracle-collision-isolated.sh:698-775` checks actual audited
  source/staged identities, publishes through the held descriptor, then runs
  held-capture validation before retention and successful native outcome.

- **Confirmed by offline tests:**
  `tools/write_collision_capture_manifest.py:1-376` is the authenticated
  bounded final publisher. It consumes held runtime/capture descriptors,
  opens source chains no-follow, creates exclusive owner-only capture files,
  and fsyncs/readbacks the exact six-entry manifest with post-close identity
  checks. Its current source hash is pinned in the reproducible build report.
- **Confirmed by offline tests:**
  `scripts/run-oracle-collision-isolated.sh:798-821` invokes that publisher
  only after native-log and source identity checks and before retention and
  successful `NativeRunOutcome.json`; no pathname-based final copy or
  manifest redirect remains.

- **Confirmed by offline tests:** `scripts/run-oracle-collision-isolated.sh:1-40`
  rejects the ABI-observer mode before setup with the bounded
  `unwind_metadata_unproven` reason and leaves experiment-only capture as the
  admissible route.
- **Confirmed by offline tests:**
  `tools/validate_collision_evidence_set.py:1-454` holds four no-follow
  capture roots, authenticates the bounded validator modules, checks canonical
  setup/outcome artifacts and manifest labels, and invokes the schema-21
  comparator/absence validators. Current source hashes are recorded in the
  reproducible build report; no private capture or proprietary bytes are
  included.
- **Confirmed by offline tests:** the same publisher writes the three real
  entries from held bytes, while the source/overlay labels remain identity-only
  records.
- **Confirmed by offline tests:**
  `tools/validate_collision_evidence_set.py:37-44,278-283,403-420` pins the
  reviewed plugin/Address Library identities and emits only their aggregate
  digest in the result.

## Synthetic mapped-image identity diagnostic

- **Confirmed upstream implementation context:** Wine mirror commit
  [`111e5197390aa008789b002222024229fa2b82cf`](https://gitlab.winehq.org/wine/wine/-/commit/111e5197390aa008789b002222024229fa2b82cf)
  pins `dlls/ntdll/unix/virtual.c:6880-6918` (`NtAreMappedFilesTheSame`),
  `server/mapping.c:1777-1785` (image mapping comparison), and
  `server/fd.c:2118-2122` (host device/inode identity). The same commit pins
  `dlls/kernelbase/debug.c:1352-1375` (`GetMappedFileNameW` path evidence) and
  `dlls/kernelbase/file.c:1961-1965` (`FILE_NAME_OPENED` unsupported). These
  lines are compatibility context only; they do not establish selected Proton
  source equivalence, native-Windows portability, full content equality, or a
  documented loaded-image identity relation.
- **Confirmed immutable Microsoft API source pins:** the authoritative
  `MicrosoftDocs/sdk-api` `docs` commit
  [`4502fff176b3b56beddb6a63c9f980377b11ba9b`](https://github.com/MicrosoftDocs/sdk-api/tree/4502fff176b3b56beddb6a63c9f980377b11ba9b)
  pins [`sdk-api-src/content/libloaderapi/nf-libloaderapi-getmodulefilenamew.md:59-91`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/libloaderapi/nf-libloaderapi-getmodulefilenamew.md#L59-L91)
  (`GetModuleFileNameW` current-process module path and truncation),
  [`sdk-api-src/content/psapi/nf-psapi-getmappedfilenamew.md:58-87`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/psapi/nf-psapi-getmappedfilenamew.md#L58-L87)
  (`GetMappedFileNameW` mapped-file path observation),
  [`sdk-api-src/content/psapi/nf-psapi-getmoduleinformation.md:54-89`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/psapi/nf-psapi-getmoduleinformation.md#L54-L89)
  (`GetModuleInformation` module-information structure),
  [`sdk-api-src/content/memoryapi/nf-memoryapi-virtualquery.md:62-102`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/memoryapi/nf-memoryapi-virtualquery.md#L62-L102)
  (`VirtualQuery` region/type and `MEM_IMAGE` observations),
  [`sdk-api-src/content/memoryapi/nf-memoryapi-createfilemappingw.md:71-90`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/memoryapi/nf-memoryapi-createfilemappingw.md#L71-L90)
  and [`...:257-271`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/memoryapi/nf-memoryapi-createfilemappingw.md#L257-L271)
  (`CreateFileMappingW` and `SEC_IMAGE`), and
  [`sdk-api-src/content/fileapi/nf-fileapi-createfilew.md:60-77`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/fileapi/nf-fileapi-createfilew.md#L60-L77)
  and [`...:187-200`](https://github.com/MicrosoftDocs/sdk-api/blob/4502fff176b3b56beddb6a63c9f980377b11ba9b/sdk-api-src/content/fileapi/nf-fileapi-createfilew.md#L187-L200)
  (`CreateFileW` and `FILE_SHARE_WRITE`). These pins provide separate
  documented path/module/mapping facts; none documents `NtAreMappedFilesTheSame`
  or a loaded-image backing file handle/ID.
- **Confirmed immutable PE-format source pin:** the authoritative
  `MicrosoftDocs/win32` `docs` commit
  [`47e64c189dcb1c1a42c221380ccf0ec81cc82d4b`](https://github.com/MicrosoftDocs/win32/tree/47e64c189dcb1c1a42c221380ccf0ec81cc82d4b)
  pins [`desktop-src/Debug/pe-format.md:9-11,38-48,91-101`](https://github.com/MicrosoftDocs/win32/blob/47e64c189dcb1c1a42c221380ccf0ec81cc82d4b/desktop-src/Debug/pe-format.md#L9-L11) for the PE/COFF
  image layout and PE signature used by the project-owned fixtures. Current
  Microsoft Learn URLs are mutable navigation only; the immutable commit and
  file/line locations above are the evidence pins.
- **Confirmed repository implementation:** synthetic A/B source and compile
  definitions are in `tests/mapped_image_identity_probe.cpp` and
  `CMakeLists.txt`; the dedicated entry point/private runner/strict artifact
  validator are in `scripts/run-mapped-image-identity-isolated.sh`,
  `tools/run_mapped_image_identity.py`, and
  `tools/validate_mapped_image_identity.py`; focused adversarial tests are in
  `tests/test_mapped_image_identity.py`.
- **Confirmed post-run repair boundary:** the strict validator now holds the
  primary artifact and sibling sidecar as one descriptor-relative pair, while
  the runner uses only its dedicated transient cgroup, rejects raw
  noncanonical inputs before inner-command creation, and publishes cleanup
  removal only after exact deletion. These are repository-owned static
  controls, not external claims; the existing live artifact predates them.

## Native main-module attestation

- **Confirmed API boundary for the schema-3 gate:** the immutable
  `MicrosoftDocs/sdk-api` pin above establishes `VirtualQuery`'s region/type
  observation, `GetMappedFileNameW`'s mapped filename observation, and
  `CreateFileMappingW` with `SEC_IMAGE` for an image section. The corresponding
  [VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery),
  [GetMappedFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getmappedfilenamew),
  and [CreateFileMappingW](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-createfilemappingw)
  Learn pages are unpinned navigation only. These API facts do not document
  the Wine-specific `NtAreMappedFilesTheSame` export or native loaded-image
  backing identity.

- **Confirmed upstream compatibility context:** Wine commit
  [`77d5ded5b0a8efdfab741856d4b51876c46ca1b8`](https://gitlab.winehq.org/wine/wine/-/commit/77d5ded5b0a8efdfab741856d4b51876c46ca1b8)
  (2025-06-23) adds a loop at the exact immutable
  [`dlls/kernelbase/file.c` blob lines 1818-1820](https://gitlab.winehq.org/wine/wine/-/blob/77d5ded5b0a8efdfab741856d4b51876c46ca1b8/dlls/kernelbase/file.c#L1818-1820)
  that converts `/` to `\\` in the `\\??\\unix` path returned by
  `GetFinalPathNameByHandleW`. It proves only that narrow slash conversion in
  that Wine commit; it does not prove the selected Proton build's final DOS
  namespace, reparse behavior, or broader final-path semantics. Those remain
  **Unknown** and unsupported results refuse.
- **Confirmed project implementation:** the reported main-module path
  acquisition, bounded current-file handle identity/size checks, final
  DOS-path normalization, CNG SHA-256 stream, and post-hash rechecks are in
  `src/LargeReferenceRuntimeCapture.cpp:117-560`; runner environment derivation
  and path/stat/hash rechecks are in
  `scripts/run-oracle-large-ref-merge-isolated.sh`; the descriptor-held
  selected-Proton profile gate is in
  `tools/attest_selected_proton_profile.py`. The runner does not hold the
  overlay executable or bind its current file to the loaded image.
- **Historical schema-2 project contract validation:** the former event/root-trigger
  validators and native relation cross-binding are in
  `tools/validate_large_ref_admission.py`,
  `tools/validate_large_ref_refusal.py`,
  `tools/large_ref_root_census.py:24-70,206-282,432-590,1642-1810`, and
  `tools/validate_large_ref_root_trigger_identity.py`. Current schema-3
  relation/profile/status cross-binding is defined by ADR-0065 and the same
  validator family.

## Synthetic root-trigger identity prerequisite (historical schema-1 boundary)

- **Confirmed project implementation:** strict root-trigger identity capture,
  stable two-read mapping check, complete member/cgroup revalidation, bounded
  relation enums, and explicit non-provenance labels are in
  `tools/large_ref_root_census.py`; descriptor-relative pair holding,
  cross-binding, sidecar hashing, and final namespace validation are in
  `tools/validate_large_ref_root_trigger_identity.py`.
- **Confirmed project tests and runner wiring:** synthetic/adversarial coverage
  is in `tests/test_large_ref_cmdline_shape_refusal.py` and
  `tests/test_large_ref_runtime_capture.py`; the refusal gate is in
  `scripts/run-oracle-large-ref-merge-isolated.sh`.
- This section documents the pre-attestation schema-1 boundary. The current
  historical schema-2 relation and Linux provenance labels are documented above under
  Native main-module attestation. No upstream source or live process evidence
  establishes Linux image mapping, Windows/Linux PID equivalence, or
  acceptance.

## Diagnostic-only cmdline-shape refusal

- **Confirmed project implementation:** the strict parser, held-cgroup member
  collection, identity/membership revalidation, structural schema, and
  exclusive private artifact are in
  `tools/large_ref_root_census.py:277-377,902-950,1237-1402`; the
  descriptor-relative validator (including final sidecar device/inode/size
  binding) is in
  `tools/validate_large_ref_cmdline_shape_refusal.py:1-131`.
- **Confirmed project tests and runner wiring:** synthetic structural/refusal
  coverage is in `tests/test_large_ref_cmdline_shape_refusal.py`; CTest wiring
  is in `CMakeLists.txt:117-121`; bounded live-stage/refusal handling is in
  `scripts/run-oracle-large-ref-merge-isolated.sh:45,1096-1135,1285-1287`.
- This is repository-authored diagnostic infrastructure. No upstream source
  establishes this schema, and it does not promote any fact to Skyrim engine
  behavior or offline compiler input. Failed writes may retain incomplete
  private residue; the validator rejects it and the writer performs no
  non-atomic rollback unlink.
- **Confirmed live boundary:** the single authorized Fixture A capture is
  `captures/private/evidence-cmdline-shape-a-20260824T230000Z`; the private
  artifact hash, member counts, no-release/no-ACK result, and cleanup proof are
  recorded in `docs/RESEARCH_LOG.md`. The runtime capture is ignored and no
  proprietary bytes are tracked.

## Project-authored bounded prefix initialization

- **Confirmed implementation:** The tagged-helper capture, held runtime and
  capture descriptor checks, `exec`-tracked wrapper, and explicit refusal
  wiring are in `scripts/observer-process-lifecycle.sh:766-958` and
  `scripts/run-oracle-large-ref-merge-isolated.sh:208-219,362-388`.
- **Confirmed implementation/test:** Stream bounding is isolated to
  `tools/run_bounded_helper.py:1-144`; private exclusive artifact validation
  is in `tools/write_large_ref_prefix_initialization.py:1-348`; synthetic
  coverage is in `tests/test_prefix_initialization_diagnostic.py:1-463`.
- **Evidence boundary:** This is repository-authored diagnostic
  infrastructure, not an upstream engine claim. One final-repair harmless
  live probe is **Confirmed** by the strict private artifact and cleanup proof.
  No external source is needed for the local failure record.

## Bounded root rendezvous and Linux root-owner correlation

- **Confirmed project implementation:** The unchanged admission gate and
  separate native event/ACK are in
  `src/LargeReferenceRuntimeCapture.cpp:31,253-304,773-880,928-941,1018-1096`;
  `IsReadableProtection` is shared by range and rendezvous validation, and
  the release path validator is at `:160-221` and requires the exact nonce
  basename before `CreateFileA`. The held-cgroup runner establishes one
  monotonic deadline, polls the census, and requires the separate ACK before
  success at `scripts/run-oracle-large-ref-merge-isolated.sh:1020-1110`.
- **Confirmed project implementation/test:** The descriptor-relative census,
  procfs zero-size seam, canonical cgroup identity ordering, strict maps
  grammar/root-range check, nonce-correlated argv[0]/comm/cwd/environment
  metadata, deadline seams, strict ACK extraction, private artifact writes,
  and CLI exit contract are in `tools/large_ref_root_census.py:1-1470`;
  synthetic/adversarial coverage is in `tests/test_large_ref_root_census.py:1-750`
  and native/runner source assertions are in
  `tests/test_large_ref_runtime_capture.py:450-500`.
- **Historical root-rendezvous evidence boundary (superseded for
  cmdline-shape diagnosis):** One final-repair harmless prefix probe
  succeeded with a strict descriptor-attested artifact (see
  `docs/RESEARCH_LOG.md`). The one gated Fixture A run then failed closed in
  the current census with `proc cmdline contains an empty argument`; no root
  census/ACK artifact was accepted and Fixture B was not run. Controlled Wine
  diagnostics found valid helper
  `(deleted)` map paths and no staged image mapping. The result contract
  therefore records `staged_image_mapping=not-observed`,
  `launch_correlation=nonce-bound-metadata`, and
  `executable_provenance=not-established`; staged image hash/device/inode is
  independently attested and no image mapping is inferred from self-reported
  launch metadata. The one post-repair A attempt exited before registry/Skyrim
  logs and reproduced bounded `winedevice.exe` stop-timeout collection; no
  accepted live identity artifact exists. This private oracle infrastructure
  is not imported by the offline core or production CLI. The later completed
  cmdline-shape Fixture A diagnostic is the current live evidence boundary for
  this refusal and is recorded at the top of this file and in F-171.

## cgroup v2 freezer and user-systemd transport

- **Confirmed local platform:** `systemctl --version` reported systemd
  `259 (259.8-1.fc44)`; `uname -r` reported
  `7.2.0-ogc4.1.fc44.x86_64`; `stat -fc '%T' /sys/fs/cgroup` reported
  `cgroup2fs`. Live fixture evidence is preserved under the ignored roots in
  `docs/RESEARCH_LOG.md`.
- **Pinned primary kernel evidence:** Linux v6.12 peeled tag commit
  [`adc218676eef25575469234709c2d87185ca223a`](https://github.com/torvalds/linux/blob/adc218676eef25575469234709c2d87185ca223a/Documentation/admin-guide/cgroup-v2.rst#L942-L1014),
  `Documentation/admin-guide/cgroup-v2.rst:942-952,994-1014`, defines the
  read-only `populated`/`frozen` evidence and says that `cgroup.freeze=1`
  stops member processes until an explicit thaw; completion is observed via
  `cgroup.events:frozen=1`, not merely by accepting the write.
- **Pinned primary man-pages evidence:** Linux man-pages 6.18 peeled tag
  commit [`66d786852379759d22c891d70ff9311d9f193fdc`](https://kernel.googlesource.com/pub/scm/docs/man-pages/man-pages/+/66d786852379759d22c891d70ff9311d9f193fdc/man/man2/process_vm_readv.2#45),
  `man/man2/process_vm_readv.2:45-55,161-186,187-206`, defines the remote
  address-vector read, ptrace permission check, partial-return behavior, and
  `-1`/`errno` error contract used by the bounded one-vector reader.
- **Pinned primary systemd evidence:** systemd v259 peeled tag commit
  [`9ca433482f2281d71718718705ca8cd3bf562ad6`](https://github.com/systemd/systemd/blob/9ca433482f2281d71718718705ca8cd3bf562ad6/man/systemd.service.xml#L562-L584),
  `man/systemd.service.xml:562-584`, states that `ExecStopPost=` runs after
  stopping, including unexpected exits and failed starts, and is intended for
  cleanup that must run when the service exits abnormally.
- **Confirmed project implementation/test:**
  `tools/rnam_freeze_snapshot.py:98-136,288-537,565-661,875-1133` opens cgroup directories
  descriptor-relatively, arms a durable lease before the first freezer write,
  verifies `cgroup.events` and `cgroup.freeze`, and uses bounded
  `process_vm_readv`; identity/output/cleanup tests are in
  `tests/test_rnam_freeze_snapshot.py:1-415`.
- **Confirmed recovery implementation:**
  `tools/rnam_freeze_snapshot.py:662-874` and
  `scripts/rnam-freeze-thaw-recovery.py:1-24` revalidate the allowlisted
  target/reader unit paths, descriptor/device/inode identities, lease,
  target PID/starttime/UID/executable/fixture, and thaw state. The four fresh
  `final4-*` captures are listed in `docs/RESEARCH_LOG.md`; all earlier
  `final3-*`, `final2-*`, `final-*`, and `rnam-freeze-repaired-*` captures are
  superseded/non-evidence. Applicability to
  Skyrim/Wine and `BGSLargeRefData` remains **Unknown**.

## Synthetic BGSLargeRefData graph snapshot

- **Confirmed dynamic implementation:** `tools/rnam_graph_snapshot.py:386-499`
  treats rendezvous as root-of-trust metadata only. The frozen helper reads
  root `0x90`, derives the common sentinel, entry ranges, and count-prefix /
  payload ranges; it does not consume a child-range manifest. The immutable
  raw image and replay attestation are implemented at `:849-938`, with the
  single-freeze helper at `:1007-1110`; acceptance reopens/re-stats/re-hashes
  raw bytes before replaying `decode_graph_image` and the existing semantic
  validator.
- **Confirmed harness/recovery implementation:** graph recovery is
  `tools/rnam_graph_snapshot.py:1194-1274`; mandatory report construction,
  validation, exclusive publication, and re-open attestation are at
  `:1306-1543`. `graph-harness.json` is forbidden before launch and cannot be
  replaced. Direct production-entry coverage is in
  `tests/test_rnam_graph_snapshot.py:26-148,479-627`.
- **Confirmed recovery split:** `scripts/rnam-freeze-thaw-recovery.py` is
  restored to the exact schema-1 source from commit `457ce46` (SHA-256
  `fd2bb0cfe9c13a15d67d38ff9e92de259aa624b9854deef071536c204e219cea`).
  Graph services use `scripts/rnam-graph-thaw-recovery.py`; the graph-only
  dispatch has no effect on schema-1 defaults.

- **Pinned upstream declaration:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` provides `CellID`'s two int16
  members, its four-byte size, the three `BGSLargeRefData` map members and
  `0x90` size at
  [`include/RE/T/TESWorldSpace.h:55-112`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L55-L112).
- **Pinned upstream container declaration:** The same commit supplies the
  `DE AD BE EF` sentinel and standard-parent header fields at
  [`include/RE/B/BSTHashMap.h:11-24`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/B/BSTHashMap.h#L11-L24),
  `BSTScatterTable::entry_type` occupancy and `next` fields at
  [`include/RE/B/BSTHashMap.h:40-143`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/B/BSTHashMap.h#L40-L143),
  CRC home-bucket/entry lookup and physical iterator bounds at
  [`include/RE/B/BSTHashMap.h:536-603`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/B/BSTHashMap.h#L536-L603),
  the heap allocator entry pointer at
  [`include/RE/B/BSTHashMap.h:627-670`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/B/BSTHashMap.h#L627-L670),
  and the `BSTHashMap` alias at
  [`include/RE/B/BSTHashMap.h:755-765`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/B/BSTHashMap.h#L755-L765).
  Those lines pin header fields at `0x0c/0x10/0x14/0x18/0x28`.
- **Confirmed project implementation:**
  `tools/rnam_graph_snapshot.py` creates the schema-2 synthetic graph,
  performs bounded single-freeze dynamic multi-range reads, validates chains
  and arrays, and emits raw/section/semantic/accepted artifacts.
  `tests/test_rnam_graph_snapshot.py` covers layout, order, dynamic read
  order, pointers, chains/cycles, caps, raw replay attacks, and mocked remote
  reads. The semantic record is
  passed to `tools/summarize_large_ref_runtime_capture.py:1-363` and the
  existing schema-1 C++ runtime capture contract is not changed.
- **Evidence boundary:** Layout and same-UID synthetic transport are
  **Confirmed**. Padding-zero and exact array-section framing are synthetic
  assumptions. Live allocator ownership, Skyrim/Wine identity and permission,
  runtime merge/filter/order, attachment, collision, CGID, and generation are
  **Unknown**.

## Project-authored descriptor-bound runtime-root retention

- **Confirmed local source/test:**
  `scripts/observer-process-lifecycle.sh:1154-1237` performs the
  `observer_finalize_runtime_root_retained` boundary after exact cleanup and
  zero-process proof. It validates the real runtime directory and held
  descriptor device/inode and reports the canonical retained path without any
  deletion operation. `tests/test_observer_cleanup_evidence.py:1-287` covers
  retained nested content, identity/path substitution, missing/ambiguous
  roots, idempotence, and closed evidence markers. The historical
  `root-removal-command/remove-command-failed` cause remains **Unknown**;
  missing local Homebrew `cmake` is only an **Inference** from earlier
  environment evidence. The old experimental deletion helper is removed.

## Project-authored descriptor-bound scanner capture

- **Confirmed implementation:**
  `tools/capture_observer_prefix_scan.py:1-476` performs bounded scanner
  capture as an anonymous `O_TMPFILE` relative to the held runtime-directory
  FD, with held-FD readback and regular-file/device/inode checks.
  Caught helper refusals use the bounded ASCII/backslash-escaped
  `error_size`/hex protocol in `error_protocol`; lifecycle consumes one exact
  newline-terminated record over a direct-child coprocess, while success
  retains the existing status/overflow/size payload protocol; lifecycle parsing is at
  `scripts/observer-process-lifecycle.sh:201-512`.
  `scripts/observer-process-lifecycle.sh:190-360`
  requires that identity and has no pathname fallback. The admission runner
  and collision runner export the held runtime-directory FD identity.
- **Confirmed tests:**
  `tests/test_observer_cgroup_scope.py:720-1100,1410-1450` covers missing-FD
  refusal, unsupported/nonregular anonymous capture, runtime-path replacement,
  bounded output, scanner status/newline preservation, and scoped cgroup-FD
  routing. The scanner child inherits only the authenticated cgroup FD in
  scoped mode and none in unscoped mode; no proprietary or runtime input was
  added.

## Project-authored cleanup ordering and FD capability repair

- **Confirmed implementation:**
  `scripts/observer-process-lifecycle.sh:1-1277` reaps only tracked
  gone/zombie direct children before scans and keeps live/unverified PIDs away
  from `wait`/signals. `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`
  registers held directory FDs and closes them in external child boundaries;
  trusted registry subprocesses explicitly use `close_fds=True, pass_fds=()`.
- **Confirmed tests:** `tests/test_observer_cleanup_evidence.py:1-287`
  covers zombie-before-scan ordering, parent-retained/child-closed FDs,
  source boundary assertions, and crossed cleanup-code rejection.
- **Evidence label:** No additional probe was run during the static repair
  turn before the later approved retained-root host probe. The prior
  status-1 probe remains evidence with an **Inference** about zombie ordering,
  not a Confirmed cause; the later probe confirms only harmless
  cleanup/collection/retention transport. No external source or proprietary
  runtime material was added.

## Project-authored 0.3.67 cleanup-stage evidence

- **Confirmed project implementation:**
  `scripts/observer-process-lifecycle.sh:650-783` records closed cleanup and
  runtime-retain stage/reason codes; `scripts/run-oracle-large-ref-merge-isolated.sh:176-230`
  invokes the marker only after semantic admission success and cleanup failure.
  `tools/write_observer_cleanup_failure.py:1-225` performs exclusive
  descriptor-relative no-follow creation, fsync/readback, and inode/device
  re-attestation.
- **Confirmed tests:** `tests/test_observer_cleanup_evidence.py:1-287`
  covers deterministic JSON, zombie-before-scan ordering, parent-retained
  child-closed FDs, and replacement/unlink/symlink attacks. The
  real dummy-child systemd probe is explicitly inconclusive (status 1 without
  captured diagnostic); it is not engine or Proton evidence.
- **Scope:** No C++/package source changed in this checkpoint, so prior
  0.3.67 artifact hashes remain the applicable package attestations. No
  private runtime capture or proprietary input is tracked.

## Project-authored 0.3.67 canonical stock-master contract

- **Confirmed implementation:** `src/LargeReferenceRuntimeCapture.cpp` now
  requires the five stock names at indices 0–4 and gates sibling-index
  recomputation on fixture case IDs. `tools/validate_large_ref_admission.py`
  and `scripts/run-oracle-large-ref-merge-isolated.sh` use the same stock
  sequence.
- **Evidence label:** The previous runtime count of five is Confirmed; mapping
  it to the canonical names/order was Inference/Hypothesis before the approved
  run recorded below and is now Confirmed. The
  runner's stock `target_input_sha256` is the Skyrim.esm hash only and is not a
  five-master content attestation.
- **Current source/test extents:** `src/LargeReferenceRuntimeCapture.cpp:1-820`,
  `tools/validate_large_ref_admission.py:1-347`,
  `tests/test_large_ref_admission.py:1-1028`, and
  `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`. The capped 0.3.67
  package build produced the DLL SHA-256
  `c4be02371b1d1770153a2df3cf8dc2be1b2cef225f12dbd182f5fb9ea9a1a804`
  (1,374,208 bytes) and ZIP SHA-256
  `a71ab08c8256eb75c0d4a0b456fbb935118c6a0493fd37fef051fd57c6a1f6f3`
  (470,868 bytes).
- **Earlier Confirmed runtime evidence:** One approved stock run used
  `captures/private/large-ref-admission-stock-20260824T-fivebase01` and
  emitted one validator-accepted blocked admission with the canonical five
  plugins. It returned status 1 after 16 seconds because exact-prefix cleanup
  did not prove zero ownership; runtime root
  `runtime/private/large-ref-merge-20260824T075628Z-1061771` remains
  preserved. `admission.jsonl` SHA-256 is
  `a2a5e8d4a98b40abdeae2c529cdf66461d680a85d6e9324302de1f48bfa0ec75` and
  `Summary.json` SHA-256 is
  `7d65048b213f0b18fbae54b5d1b4fada0909b0206d1579d9fded10287972b3cf`.
  This confirms order/admission only; it is not map evidence.
- **Later Confirmed admission/retention evidence:** Exactly one separately
  approved stock run used
  `captures/private/large-ref-admission-stock-20260824T-retain01` and returned
  exit 0 in 16.133 seconds. Its ignored private capture contains exactly one
  validator-accepted blocked admission with reason
  `map-stability-unproven`, runtime `1.6.1170.0`, phase
  `kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
  `00037EDF`, and the canonical five-plugin order. The transient unit
  `ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` was collected
  (`not-found/inactive/dead`, empty cgroup, `Result=success`). The retained
  root `runtime/private/large-ref-merge-20260824T140507Z-1309461` matched
  device 54/inode 49924587. This confirms admission and cleanup/retention
  transport only; the blocked event/empty `cells[]` is not RNAM/map or grass
  evidence, and no fixture A/B run followed.

## Project-authored 0.3.67 confirmed base-master-aware Fixture A/B evidence

- **Confirmed runtime admissions:** Exactly one approved A command and, only
  after A passed, exactly one approved B command returned exit 0. A's ignored
  capture is
  `captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01`;
  B's is
  `captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01`.
  Each contains exactly one validator-accepted blocked admission event with
  runtime `1.6.1170.0`, phase
  `kDataLoaded-read-only-before-cell-attachment`, eight full plugins, zero
  light plugins accepted by the native gate, WRLD `05000800`, and no map,
  ready, or forbidden event. A confirmed cells `06000A08`, `07000A09`,
  `07000A0A`; B confirmed `07000A08`, `06000A09`, `06000A0A`, at the
  contracted coordinates with WRLD `05000800`.
- **Reviewed implementation/package:** Both captures were produced by commit
  `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
  base-master aware`).
- **Confirmed cleanup/retention:** A's unit
  `ogc-large-ref-merge-20260824T145755Z-1358459-22023.service` completed
  success/inactive/dead with an empty cgroup; its retained root
  `runtime/private/large-ref-merge-20260824T145755Z-1358467` matched device
  54/inode 49936548. B's unit
  `ogc-large-ref-merge-20260824T145912Z-1360488-9462.service` had the same
  state; its root
  `runtime/private/large-ref-merge-20260824T145912Z-1360496` matched device
  54/inode 49940885. A was 16.203 seconds wall/13.473 CPU/1.4G peak; B was
  16.304 seconds wall/13.518 CPU/1.4G peak. No project-owned survivor
  remained. This is admission/order/FormID evidence only; synchronized
  RNAM/map, merge/attachment, collision, CGID, generation, accuracy, and
  throughput remain unproven.

## Project-authored 0.3.67 Fixture A refusal evidence

- **Confirmed runtime event:** Exactly one separately approved Fixture A run
  used `captures/private/large-ref-admission-fixture-a-20260824T-retain01` and
  returned status 3. The refusal validator accepted exactly one record with
  `case_id=fixture-order-a`, WRLD `02000800`, reason
  `full-plugin-count-mismatch`, expected full-plugin count 5, and observed
  count 8. No admission, map, ready, or forbidden event was accepted.
- **Confirmed cleanup boundary:** Unit
  `ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` was collected
  (`not-found/inactive/dead`, `Result=success`, empty cgroup). The retained
  root `runtime/private/large-ref-merge-20260824T141648Z-1319652` matched
  device 54/inode 49929013. Fixture B was not run at this historical pre-live
  checkpoint. The exact runtime order and cause were then not **Confirmed**;
  the bounded **Inference** was that the observed eight full plugins were the
  five canonical masters plus the three synthetic fixture plugins. The later
  A/B admission evidence above confirms the bounded order/FormID contract;
  no CELL/RNAM/map or proprietary payload is promoted.

## Project-authored 0.3.67 base-master-aware Fixture A/B repair

- **Confirmed reviewed implementation:** Commit
  `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
  base-master aware`) records the runtime plan at
  `src/LargeReferenceRuntimeCapture.cpp:18-22,250-287`, generator manifest at
  `tools/generate_large_ref_fixture.py:20-28,375-394`, admission validator at
  `tools/validate_large_ref_admission.py:109-220`, refusal validator at
  `tools/validate_large_ref_refusal.py:65-196`, runner and pre-launch
  Plugins.txt readback at
  `scripts/run-oracle-large-ref-merge-isolated.sh:274-331,382-428`, and production
  parser load-order oracle at
  `offline/tests/LargeReferenceFixtureParserTests.cpp:270-315`. The earlier
  `0d9da086052aa9d944b88e9acbb4afefc9b3e6f0` revision is historical baseline
  context only and does not contain this reviewed implementation.
- **Confirmed case-binding hardening:** The runner's exact case-bound manifest
  attestation is at
  `scripts/run-oracle-large-ref-merge-isolated.sh:274-318,319-331`; native
  case-to-WRLD binding is at
  `src/LargeReferenceRuntimeCapture.cpp:211-220,711-724,817-824`.
  Behavioral regressions for A/B-swapped manifests and crossed stock/fixture
  WRLD pairs are at
  `tests/test_large_ref_admission.py:82-193`. These are static/synthetic
  protections; no live runtime order is promoted.
- **Pinned upstream declaration:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` provides the loaded full/light
  count and indexed-name APIs in
  [`TESDataHandler.h:53-62,115-145`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESDataHandler.h#L53-L62),
  with runtime worldspace/CELL declarations at
  [`TESWorldSpace.h:100-228`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L100-L228)
  and [`TESObjectCELL.h:42-270`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectCELL.h#L42-L270).
- **Pre-live Inference/Hypothesis:** The five canonical masters plus three synthetic
  full plugins imply MergeMaster index 5, WRLD `05000800`, and A/B CELL IDs
  A `06000A08`, `07000A09`, `07000A0A`; B `07000A08`, `06000A09`, `06000A0A`.
  Synthetic tests passed before live admission. The subsequent A/B runtime
  events confirm this bounded order and identity; pre-launch Plugins.txt
  remains input attestation only. No proprietary or private runtime bytes are
  tracked.

## Project-authored 0.3.66 controlled stock refusal evidence

- **Confirmed runtime event:** The single approved command used
  `captures/private/large-ref-admission-stock-20260824T-refusal01` and returned
  status 3 in 15 seconds. Exactly one refusal record was accepted with
  `full-plugin-count-mismatch`, expected count 2, observed count 5, runtime
  `1.6.1170.0`, case `stock-solitude`, and WRLD `00037EDF`.
- **Confirmed outputs:** `refusal.jsonl` SHA-256
  `f9540814bb5f8506a116e2b8d3b89c637bed36e64c31db098f45c964ebe284c3` and
  deterministic `RefusalSummary.json` SHA-256
  `4169bd05e5e3fc89cecf438c5b0d22b2aedea1c8fc6623c1b1b4ff6364bacb91`.
  The preserved raw GrassOracle and Gamescope diagnostics are private ignored
  evidence; no proprietary content is tracked.
- **Boundary:** The matching runtime root remains preserved for audit. No
  admission, map, fixture, attachment, collision, or generation claim follows
  from this refusal.

## Project-authored 0.3.66 refusal diagnostic

- **Confirmed project source:** `src/LargeReferenceRuntimeCapture.cpp:1-820` defines
  the bounded `ValidationFailure`/`FailureText` reason table, separate
  `large-ref-merge-refusal` builder, and normal-vs-exception logging boundary.
  The map gate remains admission-only; no `BSTHashMap` node is read.
- **Confirmed project validator:**
  `tools/validate_large_ref_refusal.py:1-286` and
  `tests/test_large_ref_refusal.py:1-389` define and test schema 1, exact fields,
  closed reasons, bounded count/index details, expected identity checks, and
  held descriptor reads. `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`
  keeps refusal output separate from `Summary.json` and returns status 3 only
  after descriptor validation and raw-diagnostic preservation.
- **Scope:** This is project-owned contract/test evidence, not engine evidence.
  No proprietary runtime bytes, captures, map values, or source pin are added;
  the existing CommonLib/SKSE source pins for the admission boundary remain
  applicable.

## Project-authored 0.3.65 admission-only runtime proof

- The admission implementation is
  `src/LargeReferenceRuntimeCapture.cpp:1-820`. It validates the exact
  Skyrim/runtime/hash identity, loaded plugin count/index/name, zero loaded
  light mods, allowlisted WRLD, and fixture CELL runtime IDs/coordinates/
  worldspace provenance before emitting a blocked event. TESFile names are
  compared with a bounded NUL search. It only checks the address range of
  `BGSLargeRefData`; it never reads or iterates any `BSTHashMap` node/value.
- The separate event validator is
  `tools/validate_large_ref_admission.py:1-347`; focused adversarial coverage
  is `tests/test_large_ref_admission.py:1-1028`. The isolated runner polls one
  admission event while the launcher remains active in
  `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`, then delegates
  bounded exact-prefix cleanup to the existing pidfd lifecycle. The runner
  holds prefix/runtime/capture directory descriptors, uses descriptor-relative
  no-follow reads for mutable logs, and performs exclusive capture writes.
- **Confirmed upstream declaration:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` exposes loaded-mod and TES form
  lookup APIs in
  [`TESDataHandler.h`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESDataHandler.h),
  the `TESWorldSpace::largeRefData` declaration in
  [`TESWorldSpace.h:100-228`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L100-L228),
  and `TESObjectCELL` runtime XCLC/worldspace fields in
  [`TESObjectCELL.h:42-270`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectCELL.h#L42-L270).
  These declarations support the narrow admission proof only; they do not
  prove BSTHashMap node lifetime, synchronization, or engine fixture loading.
- **Unknown:** the generated minimal WRLD's acceptance by Skyrim, map merge or
  attachment behavior, and any collision/generation consequence. No runtime
  event may promote those unknowns.

## Project-authored 0.3.67 root rendezvous identity proof

- **Confirmed contract:** the unchanged admission/readability gate and the
  separate native rendezvous event are implemented at
  `src/LargeReferenceRuntimeCapture.cpp:943-1001`; the fixed-width address,
  `VirtualQuery` facts, nonce, bounded release, and explicit
  `linux_pid_binding=not-established` are constructed at `:749-864`.
- **Confirmed census:** bounded event validation, no-follow proc/cgroup reads,
  exact image/path mapping, complete member inventory, and exclusive private
  artifact/release writes are in
  `tools/large_ref_root_census.py:120-175,214-260,420-735`; synthetic
  adversarial tests are in `tests/test_large_ref_root_census.py:18-158`.
  Runner integration is at
  `scripts/run-oracle-large-ref-merge-isolated.sh:244-263,464-475,1004-1052`;
  CTest registration is in `CMakeLists.txt:108-115`.
- **Pinned declaration:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` provides the existing
  `TESWorldSpace::largeRefData` declaration at
  [`include/RE/T/TESWorldSpace.h:100-228`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L100-L228).
  This milestone uses that declaration only for address publication and a
  readability check; it does not read or iterate any map.
- **Boundary:** the census is private Wine/Proton/Skyrim oracle-validation
  infrastructure. Offline core and production CLI sources contain no import
  or runtime dependency on this tool. Live address ownership, map coherence,
  allocator lifetime, PID equivalence, and graph applicability remain
  **Unknown** until controlled Fixture A/B evidence exists.

- **Confirmed runtime attempt:** The single approved effective stock command
  returned status 1 without an admission event. Its preserved root
  `runtime/private/large-ref-merge-20260824T041442Z-956390` reached
  `skse64_loader.log` `launching` but had an empty `skse64.log`; the preserved
  capture had no `admission.jsonl`, `Summary.json`, or `GrassOracle.log`.
  Exact-prefix cleanup refused ambiguous process metadata, so neither root nor
  capture was removed. This is inconclusive launcher/plugin-start evidence;
  unrelated user Faugus/Proton processes were left untouched. No fixture A/B
  launch or runtime map evidence exists.

- **Confirmed harness-parity source/test boundary:** The current launcher
  additions are in `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` and
  `tests/test_large_ref_admission.py:1-1028`. The runner holds the explicit
  Steam client-root identity, supplies it to every Proton invocation, and
  performs a bounded dedicated-prefix registry write/readback after
  containment proof. The normal Steam compatdata path is overlap-guard scope
  only. These checks are not runtime evidence and make no causal claim about
  the earlier absent event.
- **Confirmed attestation/cleanup prerequisite:** The launcher source at
  `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` creates exact constant
  bytes for `query-installed-path.cmd` under the held dedicated prefix and
  invokes it through `cmd.exe /d /s /c call`; that script redirects both
  streams to the fixed `C:\ogc-registry\installed-path-query.txt` path. It
  performs bounded descriptor-relative no-follow script/output readback and
  copies only validated bytes to the runtime diagnostic. It does not parse
  Unix Proton stdout. The exact-prefix classifier at
  `scripts/observer-prefix-process-scan.py:1-843` still requires both exact
  ownership variables for any signal; its only exemption is a clearly external
  non-Wine one-variable partial environment with external cwd/value. Focused
  synthetic coverage is in `tests/test_large_ref_admission.py:1-1028` and
  `tests/test_observer_prefix_process_scan.py:1-348`.

- **Confirmed current approved run:** Exactly one fresh stock command,
  `bash scripts/run-oracle-large-ref-merge-isolated.sh
  captures/private/large-ref-admission-stock-20260824T-approved01 stock`,
  returned status 1 in approximately 5.6 seconds. The ignored capture had
  only an empty `proton-logs/` directory. The preserved runtime root
  `runtime/private/large-ref-merge-20260824T061012Z-1010861` produced one
  bounded 25-byte registry query file with SHA-256
  `efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`, but
  it decodes as `reg: Invalid system key.\r\n`. The direct Windows-side
  diagnostic is **Confirmed**; the exact cmd/Wine parsing mechanism is
  **Unknown**. This is **Confirmed** pre-launch harness-boundary evidence,
  not admission evidence. The transient service was collected,
  no project-owned process remained in the read-only audit, and the root and
  capture were preserved. No fixture or map evidence was obtained.

- **Confirmed fixed-batch stock run:** Exactly one default-settings command,
  `bash scripts/run-oracle-large-ref-merge-isolated.sh
  captures/private/large-ref-admission-stock-20260824T-registrycmd01 stock`,
  returned status 1 after 1,229.559 seconds. The fixed query script was 187
  bytes (SHA-256
  `f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`); the
  253-byte query output and copied registry diagnostic matched at SHA-256
  `4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558` and
  contained one exact decoded overlay row. Registry setup cleared. SKSE,
  GrassOracle, and Gamescope logs were produced, but no admission or summary
  record was extracted and no validator result exists. The root/capture remain
  preserved, no fixture/retry or map evidence exists, and the post-run audit
  found no project-owned process or transient unit.

## Project-authored 0.3.64 WRLD RNAM runtime-map capture

- The platform-neutral bounded JSON contract is declared in
  `offline/include/ogc/LargeReferenceRuntimeCapture.h:1-125` and implemented
  in `offline/src/LargeReferenceRuntimeCapture.cpp:1-413`. It preserves raw
  map iteration alongside canonical content and rejects identity, readability,
  impossible-key, iteration, cap, allocation, and JSON-size failures before
  publishing.
- The runtime mode is implemented in
  `src/LargeReferenceRuntimeCapture.cpp:448-583`; `InstallLargeReferenceRuntimeCapture`
  registers only after exact identity environment gates, and `MessageHandler`
  validates the target on `kDataLoaded` before the explicit
  `map-stability-unproven` refusal. It does not traverse the live
  `BSTHashMap` members until synchronized ownership is proven. Its failure
  fallback is a literal `OutputDebugStringA` path without an SKSE/fmt sink.
  Hash fields are shape-validated in the plugin; source/overlay identities are
  runner-attested.
- The deterministic fixture generator is
  `tools/generate_large_ref_fixture.py:1-459`; its pre-write walk is only a
  bounds check. Production parser/resolver validation is
  `offline/tests/LargeReferenceFixtureParserTests.cpp:1-314`, and the
  independent semantic hierarchy validator is
  `tests/test_large_ref_runtime_capture.py:24-225`;
  the summarizer/comparator is `tools/summarize_large_ref_runtime_capture.py:1-363`;
  the isolated private runner is
  `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`. The runner reuses the
  headless Gamescope/INI/archive/plugin-list setup and delegates exact prefix
  cleanup to `observer-process-lifecycle.sh` and its pidfd scanner.
- **Confirmed upstream declaration:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  [`include/RE/T/TESWorldSpace.h:100-112`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L100-L112)
  identifies full, reverse, and filtered large-reference maps and documents
  duplicate/outer-cell filtering at attachment. This is declaration evidence,
  not runtime winner/order or node-value-layout evidence. CommonLib's current
  declaration does not prove live BSTHashMap node lifetime or a synchronized
  kDataLoaded owner-thread snapshot; the runtime mode therefore stops at
  `map-stability-unproven`. The serialized RNAM layout remains pinned
  to Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
  [`Worldspace.xml:74-84`](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Skyrim/Records/Major%20Records/Worldspace.xml#L74-L84).

## Scoped launcher ownership evidence

- **Confirmed host behavior:** systemd 259 rejects
  `systemd-run --user --scope --wait` as an invalid option combination. A
  harmless `/bin/true` probe established the tested equivalent transient
  `--service-type=exec --wait --collect` user service with
  `KillMode=control-group`; its inner process validated the exact unified
  path under `user@1000.service/app.slice` and a bounded cgroup-procs list.
  The probe did not invoke Proton or Skyrim and was collected by systemd.
- **Confirmed project boundary:**
  `scripts/observer-cgroup-scope.sh:1-103` and
  `scripts/observer-cgroup-scope.py:1-171` generate/validate the unique unit,
  traverse `/sys/fs/cgroup` component-by-component with no-follow opens, and
  hold device/inode identity. Scoped lifecycle/scanning is in
  `scripts/observer-process-lifecycle.sh:1-1277` and
  `scripts/observer-prefix-process-scan.py:1-843`; synthetic tests are in
  `tests/test_observer_cgroup_scope.py:1-2651`. Scoped mode never enumerates
  global `/proc` and never signals without held-pidfd plus membership and
  exact-prefix revalidation.
- **Unknown:** Other user managers, cgroup delegation policies, and scope/
  service process membership behavior are not generalized beyond the pinned
  host. If the unique boundary cannot be proven, the runner must stop before
  Proton rather than use a relaxed process heuristic.

## Pinned synthetic TES fixture schema evidence

- **Confirmed local schema source:** Mutagen commit
  `0188012c607ce8bb283d2704400d37737f089134` marks the Skyrim master flag in
  [`SkyrimModHeader.cs:1-19`](https://github.com/Mutagen-Modding/Mutagen/blob/0188012c607ce8bb283d2704400d37737f089134/Mutagen.Bethesda.Skyrim/Records/SkyrimModHeader.cs#L1-L19)
  and defines TES4 HEDR version 1.71, record count, and next FormID fields in
  [`SkyrimModHeader.xml:23-29`](https://github.com/Mutagen-Modding/Mutagen/blob/0188012c607ce8bb283d2704400d37737f089134/Mutagen.Bethesda.Skyrim/Records/SkyrimModHeader.xml#L23-L29).
- **Confirmed local schema source:** The same pinned commit requires the
  non-nullable one-byte WRLD DATA Flags field in
  [`Worldspace.xml:3-29`](https://github.com/Mutagen-Modding/Mutagen/blob/0188012c607ce8bb283d2704400d37737f089134/Mutagen.Bethesda.Skyrim/Records/Major%20Records/Worldspace.xml#L3-L29).
  Its worldspace extension derives exterior block and sub-block coordinates
  using signed floor division in
  [`WorldspaceExt.cs:26-74`](https://github.com/Mutagen-Modding/Mutagen/blob/0188012c607ce8bb283d2704400d37737f089134/Mutagen.Bethesda.Skyrim/Extensions/WorldspaceExt.cs#L26-L74).
- **Inference/Unknown:** These schema declarations support the project-owned
  fixture's TES4/HEDR, WRLD DATA, and coordinate-derived group labels. They do
  not prove that its intentionally minimal WRLD (without optional EDID/FULL or
  other defaults) is accepted by the Skyrim engine. No external TES parser was
  available, so semantic hierarchy is reported as project-validator evidence
  and engine acceptance remains Unknown.

## Project-authored 0.3.63 fixture-first observer implementation

- The platform-neutral fixed-capacity observer contract is declared in
  `src/OwnerThreadVehObserver.h:1-315` and implemented in
  `src/OwnerThreadVehObserver.cpp:47-676`. The Windows-exposed debug state is
  DR0-DR3, DR6, and DR7; DR4/DR5 are intentionally not represented. Slot
  planning, DR7 preservation, bounded samples, owned-trap normalization, and
  transactional rollback are covered by
  `tests/OwnerThreadVehObserverTests.cpp:1-659`.
- The controller/VEH boundary is declared in
  `src/OwnerThreadVehObserverWindows.h:13-116` and implemented in
  `src/OwnerThreadVehObserverWindows.cpp:11-649`. It uses a separate
  controller thread, finite event request completion, controller-only
  context APIs, singleton CAS-before-VEH registration, and a process-static
  early-entry counter drained after `RemoveVectoredExceptionHandler` before
  dispatch state is released. The request event itself is signaled and waited
  through `SignalObjectAndWait`; core admission is counted before identity/state
  checks, and disarm rechecks it under owner suspension before context writes.
  Exact owned disarming traps are consumed without samples. A failed
  drain/removal remains fail-stop retained-disabled. Zero-timeout requests are
  rejected before publication; published request timeout/failure has no
  cancel/retry Boolean path.
- The fixture is ordinary unwind-described MASM in
  `tests/OwnerThreadVehFixture.asm:1-31`; Windows assertions are in
  `tests/OwnerThreadVehFixtureTests.cpp:1-336`; the static request protocol
  contract is checked by
  `tests/test_owner_thread_veh_request_contract.py:1-87`. CMake registers the
  host core test at `CMakeLists.txt:205-232` and the Windows fixture/custom llvm-ml
  object target at `CMakeLists.txt:234-285`. The pinned clang-cl target
  compiled and linked. A fresh Proton 10.0 diagnostic reached all 13 calls but
  the instrumented fixture exited status 1 after its fixture-only fallback
  observed 26 traps with zeroed
  delivered debug fields; native Windows execution remains untested.
- This implementation is fixture-first only. CollisionProbe and the existing
  `unwind-metadata-unproven` cave admission gate remain unchanged; no helper
  ABI, arithmetic, or exact-three runtime evidence is claimed.

## Project-authored 0.3.63 Proton/Wine compatibility diagnosis

- **Confirmed source pin:** Proton release tag `proton-10.0-4b` is published
  by Valve with release commit shown as the abbreviated `e91ca2b` at
  [the Proton release page](https://github.com/ValveSoftware/Proton/releases/tag/proton-10.0-4b).
  The locally installed Proton directory was identified as `Proton 10.0`, but
  its exact installed patchlevel/embedded Wine revision was not independently
  resolved; do not treat the release tag as proof of the binary used.
- **Confirmed Wine source:** the pinned Valve Wine revision
  `b8fdff8e1f855b5276ec4ddca0f31b2792554322` documents the relevant split in
  `dlls/ntdll/unix/signal_x86_64.c`: `amd64_thread_data` debug-register cache
  and cached-register `save_context` are at
  [lines 400-430](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L400-L430),
  signal RIP/RSP capture is at
  [lines 810-850](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L810-L850),
  remote context handling is at
  [lines 940-970](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L940-L970),
  current/remote context reads are at
  [lines 1030-1060](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L1030-L1060)
  and [1140-1165](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L1140-L1165),
  the conditional single-step debug-register fetch is at
  [1365-1395](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L1365-L1395),
  and SIGTRAP/exception-address construction is at
  [2255-2285](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/signal_x86_64.c#L2255-L2285).
- **Confirmed source distinction:** server ptrace reads/writes host debug
  registers in
  [`server/ptrace.c:450-530`](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/server/ptrace.c#L450-L530),
  while remote thread-context request/update paths are separate in
  [`server/thread.c:1900-2020`](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/server/thread.c#L1900-L2020).
  Wine's own exception fixture expects a hardware breakpoint DR6 B0 and a
  distinct trap-flag BS condition in
  [`dlls/ntdll/tests/exception.c:2875-2920`](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/tests/exception.c#L2875-L2920).
  `WINEDEBUG` is a logging configuration in
  [`dlls/ntdll/unix/debug.c:165-195`](https://github.com/ValveSoftware/wine/blob/b8fdff8e1f855b5276ec4ddca0f31b2792554322/dlls/ntdll/unix/debug.c#L165-L195),
  not a debug-register semantic contract.
- **Inference/Unknown:** The source split is consistent with the observed
  high-confidence explanation that remote controller arm updates host DRs
  while the owner-side Wine client cache remains zero when the VEH context is
  built. It does not establish that explanation as the only cause: trap flag,
  debugger, or other DR state cannot be distinguished from owner TID/RIP and
  armed-state predicates alone. The smallest decisive follow-up is a native
  Windows fixture versus the exact installed Proton binary, each comparing
  remote-arm and self-arm one-site cases with TF controls and `WINEDEBUG` unset
  versus `+seh`. No production predicate is widened from this diagnosis.

## Project-authored 0.3.62 runtime observer admission checkpoint

- The explicit `unwind-metadata-unproven` reason, platform-neutral admission
  seam, and public contract are declared in
  `src/RestorableContextHook.h:239-259`. The gate is implemented in
  `src/RestorableContextHook.cpp:445-466` and is called by the actual
  `WindowsContextObserver::Install` entry at `:1661-1691`; it rejects the
  generated RSP-changing/nested-call context cave before cave allocation,
  quiescence, patching, callback publication, or sample execution.
- The narrow Windows ABI path invokes the same gate before observer-state
  reset/publication in `src/CollisionProbe.cpp:3038-3050`. The mutation-callback
  test at `tests/RestorableContextHookTests.cpp:292-312` proves the shared gate
  does not reach a caller mutation on rejection. Relocation and transaction
  tests remain synthetic safety groundwork and do not establish runtime ABI
  ownership.
- **Confirmed lifecycle:** `src/Plugin.cpp:379-435` registers the message
  listener at plugin load; the observer is not installed there. The message
  handler and task chain are at `src/Plugin.cpp:379-385` and
  `src/CollisionProbe.cpp:3791-3867`, while the capture routine contains the
  retained design-only observer install/sample/disarm sequence at
  `src/CollisionProbe.cpp:3670-3721,3038-3399`.
  “Main thread” and task-thread exclusivity are **Inference/Unknown**.
- **Confirmed synthetic relocation groundwork:** the fixed-capacity plan and
  prepared-copy contract are declared in `src/RestorableContextHook.h:261-288`
  and implemented in `src/RestorableContextHook.cpp:74-127,129-333,468-618`;
  transactional install/restore and the retained Windows cave are at
  `src/RestorableContextHook.cpp:715-1092,1249-1637`. Synthetic coverage is
  `tests/RestorableContextHookTests.cpp:347-693`; this does not enable runtime
  ABI capture or bypass the admission gate.
- **Confirmed exact-prefix cleanup:** the bounded lifecycle and runner are at
  `scripts/observer-process-lifecycle.sh:43-581` and
  `scripts/run-oracle-collision-isolated.sh:144-679`; exact identity and
  held-pidfd signaling are at `scripts/observer-prefix-process-scan.py:37-472`.
  Focused coverage is in `tests/test_observer_prefix_cleanup.sh:1-344` and
  `tests/test_observer_prefix_process_scan.py:1-348`.

## Historical 0.3.62 replacement observer design (superseded by 0.3.63 build)

- ADR-0052 and `docs/experiments/replacement-hardware-breakpoint-veh-observer.md`
  specify two owner-thread execute hardware breakpoints handled by a minimal
  allocation-free VEH. A controller thread must install/restore the saved
  Windows-exposed DR0-DR3/DR6/DR7 state while the owner waits at a lock-free
  handshake; two free slots are
  required, unrelated exceptions pass through, and failed handler removal
  leaves an atomically disabled process-lifetime state. The 0.3.63 fixture
  implementation now provides this architecture, but no runtime integration
  or live ABI evidence exists.
- Pinned upstream lifecycle references: SKSE commit
  `6498c52871859c92ab584ab97112f798b409698d`,
  `Hooks_Threads.cpp:313-360`,
  `https://github.com/ianpatt/skse64/blob/6498c52871859c92ab584ab97112f798b409698d/skse64_common/Hooks_Threads.cpp#L313-L360`;
  CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `Interfaces.cpp:1149-1169`,
  `https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/src/REL/Interfaces.cpp#L1149-L1169`.
- Official Microsoft documentation retrieved 2026-08-23: [SetThreadContext](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadcontext),
  [GetThreadContext](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadcontext),
  [SuspendThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-suspendthread),
  [ResumeThread](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread),
  [SignalObjectAndWait](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-signalobjectandwait),
  [AddVectoredExceptionHandler](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredexceptionhandler),
  and [RemoveVectoredExceptionHandler](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-removevectoredexceptionhandler).
  The Microsoft thread-context documentation makes self-targeted context
  mutation invalid or unpredictable; this is why the replacement design uses
  a controller thread. These sources do not establish Skyrim helper ABI.

## Project-authored 0.3.61 exact-prefix collision-runner cleanup

- The bounded cleanup state machine, exact scope validation, tagged helper/
  observer/launcher ownership, read-only direct waits, pidfd-only TERM/KILL
  dispatch, escalation, and idempotent normal/trap paths are in
  `scripts/observer-process-lifecycle.sh:1-581`.
- The `/proc` scanner parses same-UID status, environment, cwd, and stat
  starttime with fixed caps, then opens a pidfd before final identity
  revalidation and signals only through that descriptor in
  `scripts/observer-prefix-process-scan.py:1-843`; it emits only exact
  normalized `WINEPREFIX`/`STEAM_COMPAT_DATA_PATH` matches and never signals
  by numeric process ID. Runtime-cwd candidates with mismatched/partial
  ownership metadata fail closed; complete unrelated-prefix identities outside
  the runtime remain unblocked.
- Runner trap installation, prefix initialization, exact ownership-variable
  tagging and cleanup gating are in
  `scripts/run-oracle-collision-isolated.sh:100-297,350-679`. The runtime root
  is retained after cleanup success and a fresh zero-process scan; current
  code performs no runtime-root deletion.
- Project-owned lifecycle coverage is in
  `tests/test_observer_prefix_cleanup.sh` and scanner identity/ambiguity
  coverage is in `tests/test_observer_prefix_process_scan.py`; existing
  abnormal observer and collision-mode guards remain in
  `tests/test_observer_process_lifecycle.sh`,
  `tests/test_oracle_ownership_cleanup.sh`, and
  `tests/test_oracle_collision_modes.sh`.
- **Confirmed/Unknown:** One bounded project-owned Proton `cmd.exe /c exit`
  smoke removed its fresh runtime root with no matching Wine descendant. This
  does not establish universal host/Proton cleanup behavior; unreadable or
  ambiguous likely-owned processes fail closed.

## Project-authored 0.3.61 schema-20 helper entry/exit observer design

- Schema-20 bounded observer constants and public normalized fields are in
  `src/CollisionProbeContract.h:13-39,424-457`. The Windows callback captures
  only normalized role/RVA metadata and exact XMM/MXCSR bits in
  `src/CollisionProbe.cpp:262-368`; exact site snapshot construction and
  normalized role/RVA rejection diagnostics are at
  `src/CollisionProbe.cpp:471-548`, where each candidate is concretely
  analyzed before validation. Fixed-buffer source digest checks and the
  install/disarm memory adapters are at `src/CollisionProbe.cpp:551-725`.
- C++ fail-closed ABI presence/accepted-count/RVA/role validation, canonical
  digest, and JSON serialization are in
  `src/CollisionProbeContract.cpp:632-975,1645-1748,2050-2142`.
  Independent Python schema-20 normalization and parity gates are in
  `tools/summarize_collision_capture.py:19-29,150-245,430-480,647-748,1910-1988`.
- The isolated runner exposes the opt-in mode and requires schema 20 plus the
  complete accepted entry/exit and zero-rejection contract at
  `scripts/run-oracle-collision-isolated.sh:1-35,195-209,519-583`.
  Focused C++ adversarial coverage is in
  `tests/CollisionProbeContractTests.cpp:398-458`; Python coverage is in
  `tests/test_summarize_collision_capture.py:539-624`.
- The retained development-only ABI observer state machine, 13-sample
  common-baseline loop, restoration, rejection-counter export, and failed-
  disarm lifetime handling are at `src/CollisionProbe.cpp:3038-3399`, but the
  shared admission gate at `src/CollisionProbe.cpp:3038-3050` rejects before
  state publication, cave installation, or sampling. This path therefore
  remains non-admitted until the replacement observer is implemented and
  independently reviewed.
- The private-only fixed-window diagnostic emits 16 bounded lines for the
  SetRotation implementation, target/post, and helper ranges at
  `src/CollisionProbe.cpp:3732-3789`; the runner requires all three line sets
  at `scripts/run-oracle-collision-isolated.sh:486-489`. Raw windows remain
  ignored private data. One run is recorded in `docs/build-report.md`; the
  failed ABI attempt is non-evidence.
- The platform-neutral Win64 frame contract, fixed-capacity displacement-plan
  API, and transactional memory API are declared in
  `src/RestorableContextHook.h:24-57,261-339,422-474`; bounded thread-set
  quiescence, shadow-space-safe context-cave construction, actual relocated
  copy verification, cave instruction-cache flushing, and return-slot dispatch
  are implemented in
  `src/RestorableContextHook.cpp:1249-1637`. The framing and
  synthetic relocation contract have focused coverage in
  `tests/RestorableContextHookTests.cpp:248-345,347-625`.
- The displacement decoder's generic branch/category gate and explicit
  CET/undefined/interrupt-return/TSX fail-closed policy are in
  `src/RestorableContextHook.cpp:74-127`, with the repository precedent at
  `src/RefrTransformControlFlow.cpp:112-139,366-376`. Synthetic regressions
  for UD2, CET INCSSPD, XEND, and XABORT are in
  `tests/RestorableContextHookTests.cpp:473-625`.
- **Confirmed diagnostic boundary:** the typed source classification of the
  helper-entry rejection is `displaced-instruction-unsafe`; private inspection
  classifies the helper's second entry instruction as RIP-relative, while
  post-call `0xBE6603` has a safe 7-byte boundary. Synthetic project-owned
  bytes prove bounded RIP-relative disp32 relocation at the copied address,
  but not helper ABI ownership.
- **Unknown/non-evidence:** no schema-20 ABI runtime capture is attested. The
  pinned Windows Release build is complete, but safe code-write quiescence,
  complete source-snapshot binding, and failed-restore lifetime still require
  independent review before exact-three capture. No upstream proprietary bytes
  are tracked.

## Project-authored 2026-08-25 static SetRotation ABI promotion audit

- The audit uses the existing pinned helper identity/control-flow evidence and
  source contracts at `src/CollisionProbe.cpp:507-1205,2414-2517,3038-3399`,
  `src/CollisionProbeContract.h:13-57,403-470`, and
  `tools/summarize_collision_capture.py:509-586,647-748,1737-1760`.
- Existing ADR-0048 promotion gates and their focused tests are at
  `docs/decisions/0048-finite-set-rotation-discriminator-boundary.md`,
  `tests/CollisionProbeContractTests.cpp:366-680`, and
  `tests/test_summarize_collision_capture.py:453-680`. These are project
  contract references, not upstream/native proof.
- No new upstream evidence or private runtime bytes were added. The existing
  CommonLibSSE-NG pin `b93280e832f263dbef44e44cbe2936622a02f91a` remains the
  declaration-only call-site context at `include/RE/H/hkpMotion.h:15-55,76-94`;
  the existing Zydis pin `ec62869cdd9f80413abb5e4c1d8b68688df932f4` remains the
  structural flow-analysis dependency.

## Project-authored 0.3.59 schema-19 finite SetRotation discriminator

- The 13-input finite corpus and schema fields are declared in
  src/CollisionProbeContract.h:13-53, with the observer mutation/capture loop
  in src/CollisionProbe.cpp:2414-2517. The loop uses only the verified
  SetRotation target, captures complete matrix columns and separate
  translation, and restores the original matrix.
- C++ validation, canonical digest, and JSON are implemented in
  src/CollisionProbeContract.cpp:753-834,1490-1570,1820-1858. The independent
  Python validator carries the matching schema/corpus and experiment gates in
  tools/summarize_collision_capture.py:19-45,387-416,509-586,1737-1760.
  Focused adversarial tests are in
  tests/CollisionProbeContractTests.cpp:366-550 and
  tests/test_summarize_collision_capture.py:453-680. The isolated runner
  requires schema 19, the pine04 target/helper contract, sample count 13, and
  independent normalized validation at
  scripts/run-oracle-collision-isolated.sh:526-565.
- Three accepted ignored final-source pine04 logs agree on semantic digest
  6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0 and
  normalized-summary SHA-256
  23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78.
  Log hashes are
  4f381990e5668d1f596b5640a2fc82c683a7ce0caba0dc97d91a5c93185ca19b,
  211485e02cc739296f3b4a45ee59cbd9de34a1e042f8dc91e94cd56ae2e6ff92, and
  0b4977ffc533716561e650a0843956b9df97eefc2ed461cfeeea2eeb6a380cf3.
  Final-source DLL SHA-256 is
  022a76b11f113ff2190a288d36295b206ec7b14ff3f734407f459a9d0e4946ae
  (1,302,016 bytes); package SHA-256 is
  90a5c1abca4fe43a2c5c2b98dcee2dd237da91de27cf064d6f912d0c1ae63fd3
  (444,488 bytes).
- A separate final-source pine05 log retains the experiment absent; its log
  SHA-256 is
  7c88e176872960b1d4a6a87396cf2936b95aa34cc2ae38028c2a0333791f2c9c.
  The private candidate comparison is bounded to normalized fields and does
  not claim helper ABI or native arithmetic attribution.
- CommonLibSSE-NG commit b93280e832f263dbef44e44cbe2936622a02f91a supplies the
  declared hkpMotion layout/signature at
  include/RE/H/hkpMotion.h:15-55,76-94; this supports the verified
  SetRotation call-site observation only. Zydis 4.1.1 remains pinned through
  vcpkg commit ec62869cdd9f80413abb5e4c1d8b68688df932f4 for structural flow
  checks. The helper identity/control-flow evidence remains the schema-17
  record pinned to commit dd3b172.

## Project-authored 0.3.58 schema-18 SetRotation through-path experiment

- `src/CollisionProbe.cpp:50-54,2295-2326,2327-2391,2415-2517` captures the
  existing exact SetRotation/helper closure and runs the isolated six-input
  observer at the native motion mutation block. The observer records complete
  3×`hkVector4` matrix columns and separate translation lanes, resets identity
  before each sample, and restores the original quaternion with invariant
  checks.
- Schema 18 constants and public fields are declared in
  `src/CollisionProbeContract.h:13-36,368-388`; validation, canonical digest,
  and JSON are implemented in `src/CollisionProbeContract.cpp:753-834,
  1490-1570,1820-1858`. The independent bounded validator is
  `tools/summarize_collision_capture.py:19-35,139-211,387-416,509-586,1737-1760`,
  with adversarial C++ and Python coverage in
  `tests/CollisionProbeContractTests.cpp:366-455` and
  `tests/test_summarize_collision_capture.py:453-661`.
- `scripts/run-oracle-collision-isolated.sh:1-28,47-51,526-562` exposes the
  explicit `--capture-motion-set-rotation-experiment` mode, pins it to pine04,
  requires the schema-18 provenance/sample gate, and invokes the independent
  validator before retention. No raw runtime bytes or proprietary assets are
  public.
- Three accepted ignored private logs agree on semantic digest
  `294de386125cac5f31829fc0623620ca7171606004f066c53bb0f7e50bde630e` and
  normalized-summary SHA-256
  `a40e324b17b6235389c6e2aa4297f1ed02e644370787b0b048205b77a9290149`.
  Their log hashes are
  `2901e35cd88e86ae098d80cfde057d8c634f1a95e17c1e9f4e3f02e7623ccfd5`,
  `1b76cecc92806186697176dff871438007cedbf363e65d10d35b586b80ce0d50`, and
  `b8415cc800cc1fb5c57a2ad82410e09f9dea6b741183f72454d2b3151ed69f40`.
  Final-source DLL SHA-256 is
  `2c457246f7c0607aa42121b9edb82a4c1a04e1ebe3bba085afb9f34b6735fcc5`, and
  package SHA-256 is
  `84f58a854582479c0f416d3251574f52819fb608acc0e05fe51eff7878abccf7`
  (444,399 bytes).
- The private clean-room output comparison over the public normalized fields
  fits `216/216` matrix lanes across the six-input, three-process corpus;
  conventional diagonal ordering misses 9 lanes and normalize-first misses
  96. The nonzero W/padded lanes come from the complete-column capture at
  `src/CollisionProbe.cpp:2358-2376,2467-2488`; this comparison is bounded
  through-path evidence only and has no tracked arithmetic implementation.
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` supplies
  the declared `hkpMotion` layout/signature in
  `include/RE/H/hkpMotion.h:15-55,76-94`; this supports the verified
  SetRotation call-site observation only and does not establish helper ABI or
  arithmetic. Zydis 4.1.1 remains pinned through vcpkg commit
  `ec62869cdd9f80413abb5e4c1d8b68688df932f4` for structural flow checks.

## Project-authored 2026-08-25 private SetRotation window audit

- The bounded in-memory parser inspected only these existing ignored logs:
  `captures/private/20260823-set-rotation-window-helper-01/GrassOracle.log`,
  `captures/private/20260823-set-rotation-abi20-postsite-window/GrassOracle.log`,
  and `captures/private/20260823-motion-target-private-window2/GrassOracle.log`.
  It requires contiguous 16-byte offset records and retains no raw bytes or
  disassembly in tracked files.
- The first 151 bytes of the helper window hash to
  `09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`.
  The implementation starts at target-window `+0x20`; its 139-byte digest is
  `6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` in all
  available records. Bounded decoding covers 40 helper instructions and 37
  implementation instructions, including call RVA `0xBE65FE` and post-call
  RVA `0xBE6603`; the surrounding 256-byte adapter window decodes as 157
  instructions with four direct jumps and four returns.
- The helper's three RIP-relative 16-byte operands resolve to RVAs
  `0x193B300`, `0x193AF40`, and `0x193B310`. No authenticated data windows for
  those targets are present in the inspected logs; their values and constant
  associations therefore remain **Unknown**. This is project-authored private
  diagnostic evidence, not upstream source evidence, and does not promote an
  arithmetic candidate or production use.

## Project-authored 0.3.57 native quaternion-helper identity

- `src/CollisionProbe.cpp:507-1205` verifies the exact SetRotation direct-call
  identity at `0xBE65FE`, resolves the pinned `0xA89B70` target through
  Windows unwind metadata, scans its complete reachable flow, and follows a
  bounded cycle/overflow/executable-region closure. `src/CollisionProbe.cpp`
  also retains only normalized range metadata and SHA-256 digests.
- Schema 17 fields/caps are declared in `src/CollisionProbeContract.h:13,
  345-357`; validation, canonical hashing, and JSON are in
  `src/CollisionProbeContract.cpp:790-930,1440-1462,1737-1764`. Focused C++
  contract tests are in `tests/CollisionProbeContractTests.cpp:315-429`.
  Independent normalization and exact-three agreement are implemented in
  `tools/summarize_collision_capture.py:19-31,140-175,522-639,1621-1650` with
  tests in `tests/test_summarize_collision_capture.py:390-556`.
- Three ignored private processes agree on semantic digest
  `15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
  normalized-summary SHA-256
  `3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a`.
  Their helper range is `[0xA89B70,0xA89C07)`, digest
  `09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`,
  and all used DLL SHA-256
  `586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`.
  Package SHA-256 is
  `94551119bfaab5c487951b4d3598490781aabf5ebb5e078603595a82ae0d28ac`.
  Private raw runtime bytes and proprietary assets remain ignored.
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`
  supplies the declared `hkpMotion` slot/layout at
  `include/RE/H/hkpMotion.h:15-55,76-94`; this establishes the call-site
  layout, not helper ABI or arithmetic. Zydis 4.1.1 is pinned through vcpkg
  commit `ec62869cdd9f80413abb5e4c1d8b68688df932f4` and is used only for
  structural reachability.

## Project-authored 0.3.56 native SetRotation target closure

- `src/CollisionProbe.cpp:507-931` validates unwind-described ranges, the two
  exact pinned leaf adapters, direct-tail closure, cycle/hop/address bounds,
  and digest-only retention. `src/RefrTransformControlFlow.h:11-105` and
  `src/RefrTransformControlFlow.cpp` define the reused Zydis reachability and
  entry-jump contracts; strict synthetic cases are in
  `tests/RefrTransformControlFlowTests.cpp`.
- Schema fields and caps are in `src/CollisionProbeContract.h:13,137-144,
  345-350`; validation, hashing, and JSON are in
  `src/CollisionProbeContract.cpp`. The independent private summarizer and
  tests are `tools/summarize_collision_capture.py` and
  `tests/test_summarize_collision_capture.py`.
- Three ignored private processes agree on semantic digest
  `369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
  and normalized-summary SHA-256
  `4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.
  All used DLL SHA-256
  `52966c39f6a8c909bc85764923c8f92c2b78d836f815f3c4b9f7fba11da0a931`.
  Private raw windows and proprietary executable bytes remain ignored.
- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins
  `hkpMotion::SetRotation` at declared vtable slot `0x0D` and the motion-state
  member at `include/RE/H/hkpMotion.h:15-55,76-94`, plus the embedded motion
  placement in `include/RE/H/hkpEntity.h:98-108`. These declarations establish
  the layout/signature only. Zydis 4.1.1 is pinned through project vcpkg commit
  `ec62869cdd9f80413abb5e4c1d8b68688df932f4`; its decoder API is used only to
  establish reachable direct-control-flow structure, not Havok semantics.

## Project-authored 0.3.55 native motion-rotation reset

- `src/CollisionProbe.cpp:1732-1825` defines the pine04-only checked vtable
  call, identity intermediate, original-quaternion reset, exact field copies,
  and invariant gates. Schema/fields are in
  `src/CollisionProbeContract.h:13-23,325-343`; validation, semantic hashing,
  and JSON are in `src/CollisionProbeContract.cpp:690-752,1201-1228,
  1449-1477`. C++ tests cover required/absent reset state.
- `tools/summarize_collision_capture.py:20-29,417-455,1376-1396`
  independently validates and publishes the bounded fields. Python tests cover
  pine04 acceptance, agreement/output, wrong-path rejection, and schema gating.
  `scripts/run-oracle-collision-isolated.sh:498-509` requires the complete
  schema-15 ready record before retention.
- Three ignored private processes agree on semantic digest
  `4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
  and normalized-summary SHA-256
  `70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
  All used DLL SHA-256
  `3bbaf548f9e226bf4814f6f7e823a3af6033b550529ad805d9c4296304ed639a`.
  One preceding rejected unwind-range diagnostic is explicitly non-evidence.
- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins
  `hkpMotion::SetRotation` at declared vtable slot `0x0D` and the motion-state
  member at `include/RE/H/hkpMotion.h:15-55,76-94`, plus the embedded motion
  placement in `include/RE/H/hkpEntity.h:98-108`. It establishes layout and
  call signature, not arithmetic; exact restoration comes from the controlled
  native captures.

## Project-authored exact positive-Z quarter-turn conversion

- `offline/include/ogc/NativeCapsulePlacement.h:9-56` and
  `offline/src/NativeCapsulePlacement.cpp:14-93` define the bounded identity/
  positive-Z-quarter-turn lookup plus direct serialized rigid translation.
  Exact output and fail-closed negative-Z coverage is in
  `offline/tests/NativeCapsuleRayTests.cpp:325-486`.
- One ignored private derivative changes only the exact stock pine05 owner Ni
  matrix to row-major `[0,-1,0,1,0,0,0,0,1]`. Its SHA-256 is
  `a9807d960c5455996195489f1aaccd31230778ece230b542c4ba4a3df9ea0f79`;
  the verified source SHA-256 is
  `971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`.
  A bounded ignored patcher required the exact file size and all nine source
  words before writing the 36-byte replacement. No asset bytes are committed.
- Three private schema-14 processes agree on semantic digest
  `23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
  and normalized-summary SHA-256
  `1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.
  All used GrassOracle DLL SHA-256
  `5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the packed Ni row-major
  storage at `include/RE/N/NiMatrix3.h:7-44`, Havok's padded column storage at
  `include/RE/H/hkMatrix3.h:7-14`, and the enclosing rotation/transform layouts
  at `include/RE/H/hkRotation.h:7-11` and
  `include/RE/H/hkTransform.h:8-14`. These declarations establish layouts,
  not conversion arithmetic; exact residual bits come from the controlled
  captures.

## Project-authored controlled capsule rotation-source discriminator

- `offline/include/ogc/NativeCapsulePlacement.h:9-54` and
  `offline/src/NativeCapsulePlacement.cpp` originally defined the revised
  bounded mixed-source candidate with identity owner-world rotation. F-132 and
  ADR-0043 extend it with one exact nonidentity lookup without changing the
  source selection. Exact-bit and fail-closed coverage remains in
  `offline/tests/NativeCapsuleRayTests.cpp`.
- One exact private stock extraction has SHA-256
  `971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`,
  matching the existing ignored catalog. The private rigid-identity and owner-
  identity derivatives have SHA-256 values
  `a290e22b96a522f197fd9b980024514af872d6f55f852cc3e75f94761ec2169f`
  and
  `65624589ee12061ef13c537d5f1a2145653920d39f8cbd347f98bea9096f3e4e`.
  A bounded local patcher verified the exact source block/type and words before
  changing only the named field. These proprietary assets remain ignored and
  are not project dependencies.
- Three private rigid-identity processes reproduce the original pine05
  semantic digest
  `959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
  and normalized-summary SHA-256
  `a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
  Three owner-identity processes agree on semantic digest
  `bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
  and normalized-summary SHA-256
  `c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
  All six used the already verified GrassOracle DLL SHA-256
  `5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
- Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
  pins Ni local-transform layout/semantics at `include/Objects.hpp:33-50` and
  `src/Objects.cpp:43-67`, and serialized rigid fields/read order at
  `include/bhk.hpp:870-975,1113-1165` and
  `src/bhk.cpp:369-462,629-685`. CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the captured native
  owner and swept-transform layouts at `include/RE/N/NiAVObject.h:155-156`,
  `include/RE/N/NiTransform.h:8-29`, `include/RE/H/hkpEntity.h:98-107`,
  `include/RE/H/hkpMotion.h:76-94`, and
  `include/RE/H/hkSweptTransform.h:8-17`. These
  sources establish layouts, not the causal mapping; the complementary native
  controls establish that mapping.

## Project-authored 0.3.54 rigid-translation discriminator

- `src/CollisionProbeContract.h:13-99` and
  `src/CollisionProbeContract.cpp:729-775` add the fifth exact fixture/result
  gate; `tools/summarize_collision_capture.py:20-91,518-544` independently
  enforces it. C++ and Python tests cover acceptance and path/result mismatch.
  `scripts/run-oracle-collision-isolated.sh:498-509` retains ready output only
  under the complete schema-14 boundary.
- Three ignored private schema-14 runs contain the exact records. Their
  semantic digest is
  `b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
  and normalized-summary SHA-256 is
  `25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.
  The preceding schema-13 preflight failed the named-fixture gate and is not
  evidence. The public fixture identifier is committed as part of the strict
  contract; no asset bytes, Address Library data, or private logs are
  committed.
- `offline/tests/NativeCapsuleRayTests.cpp` retains only bounded exact numeric
  input/output bits from the new fixture and tests the isolated placement and
  x86 SSE ray candidates. No private asset content or runtime code is copied.
- The serialized/runtime layout sources remain the pinned Nifly and
  CommonLibSSE-NG commits cited immediately below. They establish fields, not
  the one-ULP mapping; that mapping comes from the controlled exact-three
  capture and project-authored binary32 comparison.

## Project-authored 0.3.53 native quaternion/source-equivalence slice

- `src/CollisionProbe.cpp:1451-1480` copies the existing declared motion
  matrix/translation and both swept-transform quaternions only after exact
  rigid-body identity. `src/CollisionProbeContract.h:13-90,305-321` defines
  schema 13's four named fixture/result contracts and bounded fields;
  `src/CollisionProbeContract.cpp:625-674,1120-1144,1361-1374` validates,
  hashes, and serializes them. C++ contract tests cover missing, non-finite,
  zero, named-fixture, mismatch, and unknown-path failures.
- `tools/summarize_collision_capture.py:19-83,342-407,498-575` independently
  validates schema 13, finite/nonzero quaternion arrays, and exact fixture ray
  classes. `scripts/run-oracle-collision-isolated.sh:490-513` requires the
  complete schema-13 ready boundary before retaining a capture. Python tests
  cover the new fields and fixture gate.
- Ignored private schema-12 exact-three groups for pine05, pine04, and the
  translated branch have normalized-summary SHA-256 values
  `a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`,
  `c8853cd89c4dc2dfba1289c60edaa8e1f3ec4038071cda0af655ab7bf8295bb6`,
  and `62eaafd3d576c03932bf1fd392fe97c3822cb3bc4fead70ee20c6d57954edd90`.
  The ignored schema-13 multi-node group has normalized-summary SHA-256
  `65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.
  Only bounded numeric results and hashes are published; asset bytes, runtime
  code, Address Library data, and private capture logs remain uncommitted.
- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the runtime field chain at
  `include/RE/H/hkpEntity.h:98-107`, `include/RE/H/hkpMotion.h:76-94`,
  `include/RE/H/hkMotionState.h:10-27`,
  `include/RE/H/hkSweptTransform.h:8-17`, and
  `include/RE/H/hkQuaternion.h:7-12`. These declarations establish layout
  only; exact values and equivalence are established by controlled captures.
- Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
  `include/bhk.hpp:870-975,1113-1165` and `src/bhk.cpp:369-462,629-685`, pins
  serialized rigid transform fields/read order. It does not establish native
  normalization, owner composition, or source selection.

## Project-authored serialized rigid-transform disambiguation

- `offline/tools/NifCollisionAssetSelect.cpp:600-637,682-705` defines private
  manifest schema 3 and emits exact serialized rigid-body translation and
  quaternion component bits. A fresh ignored five-master manifest contains
  15,031 rows and has SHA-256
  `1a32c46a4635d4c6e41d08d71108ee18aee9f90758dd5ff38b81b043fbc1130d`;
  all 4,832 binding-level primitive transform rows passed the bounded array and
  lowercase-hex validation. No private path or asset byte is published.
- At that checkpoint, `offline/include/ogc/NativeCapsulePlacement.h` and
  `offline/src/NativeCapsulePlacement.cpp` defined direct serialized rigid
  translation plus a zero-XYZ/positive-W quaternion gate. The later controlled
  discriminator above replaces that correlated rotation input with causal
  owner rotation under ADR-0042.
- Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
  `include/bhk.hpp:870-975,1113-1165` and `src/bhk.cpp:369-462,629-685`,
  pins the serialized rigid-body fields and base-first read order. CommonLibSSE-
  NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/H/hkpMotion.h:76-94`,
  `include/RE/H/hkMotionState.h:10-27`, and
  `include/RE/H/hkTransform.h:8-14`, pins the analogous motion-transform
  layouts only. Exact native equality comes from the controlled private
  capture, not those declarations.

## Project-authored 0.3.51 translated-capsule placement slice

- `src/CollisionProbeContract.h:13-81` names the three exact fixture paths and
  their fixed nine-ray result classes. `src/CollisionProbeContract.cpp:696-798`
  fails closed on unknown capsules or mismatched classes, while
  `tools/summarize_collision_capture.py:19-77,477-527` independently applies
  the same private-input gate. C++ and Python tests cover all named fixtures,
  mismatch, malformed, and unknown-path behavior.
- Ignored private runs `20260823-translated-capsule-schema11-01` through `-03`
  contain the exact native records; only their normalized digest, bounded
  fields, and aggregate hashes are published. The ignored five-master selector
  manifest identifies the bounded stock candidate census. No game asset bytes,
  native code bytes, Address Library data, or private model source path is
  committed.
- `offline/tests/NativeCapsuleRayTests.cpp` retains only exact numeric result
  bits and covers the corrected bounded placement contract plus all 27
  local-ray comparisons.
- Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
  `include/bhk.hpp:14-26,610-642,870-975,1113-1165` and
  `src/bhk.cpp:11-60,369-462,629-685`, pins the serialized collision-object,
  rigid-body, capsule radius/endpoint, and base-first read order. CommonLibSSE-
  NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/H/hkpCapsuleShape.h:8-33`, pins analogous runtime capsule fields.
  These public declarations establish layouts only; the conversion result is
  established by the controlled private captures.

## Project-authored 0.3.50 distinguishing capsule-ray corpus

- `src/CollisionProbeContract.h:24-64,300-326` defines schema 10's nine exact
  project-ray inputs, initial fractions, and bounded result storage.
  `src/CollisionProbe.cpp:1609-1720` performs the identity-gated calls through
  the established hidden-return ABI. `src/CollisionProbeContract.cpp:713-790,
  1141-1165,1374-1404` validates, hashes, and serializes the records.
- `tools/summarize_collision_capture.py:20-67,456-540` independently validates
  the private schema-10 record and emits bounded aggregate evidence.
  `tests/CollisionProbeContractTests.cpp` and
  `tests/test_summarize_collision_capture.py` cover fixed-input, initial-
  fraction, hit/type, sentinel, malformed, and repeat boundaries.
- `offline/tests/NativeCapsuleRayTests.cpp:30-250` contains only the retained
  numeric fixture/ray result bits and proves controlled-host exact agreement
  for all 18 comparisons. The input/output layouts remain pinned to the two
  CommonLibSSE-NG commits cited by the candidate and schema-9 sections below.

## Project-authored native capsule-ray arithmetic candidate

- `offline/include/ogc/NativeCapsuleRay.h:9-64` defines the explicit
  `ae-1.6.1170-local-capsule-ray-x86-sse-candidate-v1` research contract,
  statuses, exact-bit inputs/results, and hardware-normalization disclosure.
  `offline/src/NativeCapsuleRay.cpp:19-390` is the clean-room x86 SSE
  transcription. `offline/tests/NativeCapsuleRayTests.cpp:31-189` compares all
  six schema-9 outcomes by exact binary32 bits and covers the input/sentinel
  boundary. It is project code and is not derived by copying native bytes.
- CommonLibSSE-NG commit
  `e5c8fe320ff65df5af5ddb697e77d12f17cc5a8d` pins the complete ray input at
  `include/RE/H/hkpShapeRayCastInput.h:8-18`. Commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the output and capsule
  declarations at `include/RE/H/hkpShapeRayCastCollectorOutput.h:8-27`,
  `include/RE/H/hkpShapeRayCastOutput.h:8-37`,
  `include/RE/H/hkpShape.h:103-120`, and
  `include/RE/H/hkpCapsuleShape.h:8-33`. These headers establish layouts, not
  the arithmetic transcription or CPU-independent normal behavior.

## Project-authored CMSD-local geometry decoder

- `offline/include/ogc/NifCompressedMeshGeometry.h` defines the bounded
  parser-neutral result/status contract, the explicit `0xFFFF` transform /
  chunk-reference tool-convention policy, and the separately labeled normalized
  transform convention. `offline/src/NifCompressedMeshGeometry.cpp`
  performs checked aggregate input preflight, chunk/global-index validation,
  binary32 local quantization, bounded transform-index resolution, project-owned
  normalized XYZW quaternion/translation application,
  alternating strip expansion, normalized triangle validation, and
  all-or-nothing bounded output without allocating an error string on
  allocation failure. `offline/tests/NifCompressedMeshGeometryTests.cpp`
  covers direct big triangles, chunk quantization, strips/remainders, source
  order, valid/invalid/zero/non-finite transforms, unsupported references,
  aggregate limits, deterministic keys, and no-partial-output failures.
- Nifly, commit
  `965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
  `include/bhk.hpp:288-338,1113-1145` and `src/bhk.cpp:629-655`, supplies the
  CMSD element fields and serialized read/write order. Repository:
  <https://github.com/ousnius/nifly>
- xEdit, commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `Core/wbDataFormatNifTypes.pas:1714-1719` and
  `Core/wbDataFormatNif.pas:6772-6795`, independently identifies the serialized
  transform table as translation plus Havok quaternion before the chunk table.
  Repository: <https://github.com/TES5Edit/TES5Edit>
- CommonLibSSE-NG, commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/H/hkpCompressedMeshShape.h:30-112` and
  `include/RE/H/hkQsTransform.h:8-16`, supplies analogous runtime table/index
  declarations but no serialized conversion or arithmetic. Repository:
  <https://github.com/CharmedBaryon/CommonLibSSE-NG>
- OpenMW, commit `ae6eb37184683b33e7c951b2fcaecab3273123fe`,
  `components/nif/node.cpp:36-58`,
  `components/nif/physics.hpp:127-148`, and
  `components/nif/physics.cpp:101-110,776-797`, independently supplies strip
  parity and CMSD field/read order. Repository:
  <https://gitlab.com/OpenMW/openmw>
- PyNifly, commit `f2ad861587850f8d77b4acdc039bd79230baa3f9`,
  `NiflyDLL/NiflyWrapper.cpp:4454-4565,4764-4768`, supplies the published
  quantization expression, big-vertex/prior-chunk base progression, strip and
  flat-remainder order, and the `65535` writer sentinel. Repository:
  <https://github.com/BadDogSkyrim/PyNifly>
- NifXML, commit `970a6238218a106daaeb89a61bcda0eeaf9d08c4`,
  `nif.xml:2622-2635`, independently identifies the `u16` transform-index
  field, the default `0xFFFF` chunk-reference convention, chunk vertex triplet
  units, and chunk index/strip fields. It does not establish that either
  `0xFFFF` value has the same meaning in Skyrim's native loader; both values
  are retained here only as explicit PyNifly/tool-convention policies.
  Repository: <https://github.com/niftools/nifxml>
- NifSkope, commit `3a85ac55e65cc60abc3434cc4aaca2a5cc712eef`,
  `lib/NvTriStrip/NvTriStrip.cpp:267-326`, was consulted only for independent
  stripification context; it is not used as a CMSD decoder. Its permissive
  license is stated in `LICENSE.md:1-27`; OpenMW and PyNifly carry GPLv3 text
  at `LICENSE:1-8` in each pinned checkout. No source code was copied from
  these projects; the implementation records clean-room format facts only.

## Project-authored metadata-only process ownership census

- `tools/diagnose_process_ownership.py:1-1057` implements the separate bounded
  ownership census. It verifies exact held image identity, PE target/map
  containment, canonical prefix variables, launcher UID/start-time/pidfd
  identity, bounded global process/thread enumeration, and normalized
  session/process-group/cgroup/parent-chain relations without a process-memory
  or raw-code operation. Its current scanner streams numeric entries and
  charges aggregate PID/thread/child/map/metadata/deadline budgets before
  publishing; incomplete capped scans fail closed. Private output uses the existing held-directory
  create-new transaction and contains no raw map, environment, cmdline, or
  model-path fields.
- `tests/test_diagnose_process_ownership.py:1-502` covers stable exact and
  non-descendant relations, multiple matches, no-match status, malformed stat/
  cgroup/environment input, deleted/wrong-identity maps, caps, transaction
  refusal, aggregate caps, preflight parser/read exhaustion, interrupted stability, identity races, and the
  no-memory-reader boundary using synthetic proc roots only.
- `scripts/run-oracle-collision-isolated.sh:1-547` exposes the explicit
  mutually exclusive `--diagnose-process-ownership` mode and requires its
  `ProcessOwnership.json` metadata artifact; it does not change normal
  loaded-window capture behavior. The post-fix private result is recorded in
  `docs/build-report.md`; two earlier parser-failure directories are explicitly
  invalid implementation diagnostics.
- `scripts/observer-process-lifecycle.sh:1-105` and
  `tests/test_oracle_ownership_cleanup.sh:1-55` cover bounded observer
  TERM/KILL/reap and the runner-level abnormal trap/state that removes
  observer-ready ownership metadata before final success.

## Project-authored external loaded-window observer

- `tools/capture_process_window.py:1-1021` implements the runner-controlled,
  bounded same-user descendant/thread walk, launcher and candidate
  PID start-time/UID plus pidfd gates, canonical overlay/PE and
  SHA-256/device/inode gates, one-mapping executable containment check,
  read-only `/proc/<pid>/mem` read, strict Proton-prefix environment check,
  post-read identity recheck, and held-FD private create-new/no-follow
  transactional artifact writes with rollback.
  It emits no process IDs, absolute addresses, map paths, or raw bytes to the
  public metadata.
- `tools/analyze_loaded_window.py:1-407` bounds private x86-64 decoder input,
  uses a positive ordinary-instruction allowlist, and requires every reachable
  direct branch to remain in-window and reach a near return; unknown,
  privileged, indirect, trap/system/far-return control flow, truncation, and
  external targets fail closed.
- `tests/test_capture_process_window.py:1-271` and
  `tests/test_analyze_loaded_window.py:1-152` are project-authored synthetic
  coverage for maps, complete thread-aware process trees, PID/prefix/image
  identity including launcher reuse, held-directory transactions/rollback,
  unique executable mappings, safe output, branch reachability, trap and
  unknown-instruction rejection, truncation, indirect flow, and private-window
  digesting; no proprietary input is used.
- `scripts/observer-process-lifecycle.sh:1-105` provides bounded TERM/grace/KILL
  observer reaping, with a TERM-ignoring synthetic regression in
  `tests/test_observer_process_lifecycle.sh:1-17`.
- `scripts/run-oracle-collision-isolated.sh:1-547` exposes only the explicit
  `--capture-loaded-window` opt-in, verifies exact overlay inputs, and
  captures the launcher's expected identity before supervising/cleaning the
  external helper; GrassOracle receives no output path and retains no raw-code
  capability.
- The pre-hardening `final7-0-*` attempts and the one post-hardening retry are
  recorded in `docs/build-report.md` under “Runner-contained loaded-window
  attempt”, with interpretation in `docs/RESEARCH_LOG.md`,
  `docs/FINDINGS.md:F-096`/`F-097`, and the loader-conversion experiment. No
  loaded-window hash exists because the retry failed before a unique verified
  descendant image process and produced no artifact or metadata.

## Project-authored 0.3.49 local capsule-ray boundary

- CommonLibSSE-NG commit
  `e5c8fe320ff65df5af5ddb697e77d12f17cc5a8d` pins the complete input layout at
  `include/RE/H/hkpShapeRayCastInput.h:8-18`. The project's pinned commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the output and virtual
  declarations at `include/RE/H/hkpShapeRayCastCollectorOutput.h:8-27`,
  `include/RE/H/hkpShapeRayCastOutput.h:8-37`,
  `include/RE/H/hkpShape.h:103-120`, and
  `include/RE/H/hkpCapsuleShape.h:8-33`.
- `src/CollisionProbe.cpp:12-32,1609-1712` implements the local layout, exact
  fixed inputs, audited hidden-return ABI shim, sentinel initialization, output
  capture, and post-call mutation check. `src/CollisionProbeContract.cpp` and
  `tools/summarize_collision_capture.py` implement schema-9 validation,
  semantic hashing, exact-three comparison, and the explicitly non-native
  analytic candidate.
- Private runs `20260823-capsule-rays-pine05-final01` through `-final03` and
  `20260823-capsule-rays-pine04-final01` through `-final03` contain the ignored
  records. The raw temporary loaded-code diagnostic was removed; only its
  complete range metadata/digest enters the capture contract. Public
  interpretation is F-125, ADR-0035, and the loader-conversion experiment.

## Project-authored 0.3.48 distinguishing capsule-AABB boundary

- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the const capsule call,
  transform storage, and the still-incomplete ray ABI at
  `include/RE/H/hkpCapsuleShape.h:8-33`,
  `include/RE/H/hkpShape.h:8-23,103-120`, and
  `include/RE/H/hkTransform.h:8-14`.
- `src/CollisionProbe.cpp`, `src/CollisionProbeContract.*`, the isolated
  runner, and `tools/summarize_collision_capture.py` implement schema-8 exact
  input/output capture, fail-closed validation, exact-three agreement, and the
  exhaustive 15-tree separate-rounded-multiply/add classifier. Private runs
  `20260823-capsule-distinguishing-pine05-01` through `-03` and
  `20260823-capsule-distinguishing-pine04-01` through `-03` contain the ignored
  raw records. Public interpretation is F-124, ADR-0034, and the loader-
  conversion experiment.

## Project-authored 0.3.47 capsule-AABB boundary

- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins the const native call and
  output layout at `include/RE/H/hkpCapsuleShape.h:8-33`,
  `include/RE/H/hkpShape.h:103-120`, and `include/RE/H/hkAabb.h:7-14`.
- `src/CollisionProbe.cpp`, `src/CollisionProbeContract.*`, the isolated
  runner, and the private summarizer implement schema-7 exact capture,
  validation, two explicit binary32 comparators, and exact-three agreement.
  Private runs `20260823-capsule-aabb-pine-01` through `-03` and
  `20260823-capsule-aabb-pine04-01` through `-03` contain the ignored raw
  records. Public interpretation is F-123, ADR-0033, and the loader-conversion
  experiment.

## Project-authored 0.3.46 capsule-transform boundary

- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins runtime transform storage:
  `include/RE/N/NiAVObject.h:155-156`,
  `include/RE/N/NiTransform.h:8-29`,
  `include/RE/H/hkpEntity.h:98-107`,
  `include/RE/H/hkpMotion.h:72-84`,
  `include/RE/H/hkMotionState.h:10-27`,
  `include/RE/H/hkTransform.h:8-14`, and
  `include/RE/H/hkMatrix3.h:7-14`.
- `src/CollisionProbe.cpp`, `src/CollisionProbeContract.*`,
  `scripts/run-oracle-collision-isolated.sh`, and
  `tools/summarize_collision_capture.py` implement schema-6 capture,
  validation, exact-three comparison, and contained execution. Private pine
  runs `20260823-capsule-transform-pine-04` through `-06` and aspen runs
  `20260823-capsule-transform-aspen-07` through `-09` contain the ignored raw
  records. Public interpretation is F-122, ADR-0032, and the loader-conversion
  experiment.

## Project-authored 0.3.45 direct-capsule boundary

- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` pins capsule layouts and identity:
  `include/RE/H/hkpConvexShape.h:7-28`,
  `include/RE/H/hkpCapsuleShape.h:8-34`,
  `include/RE/B/bhkWorld.h:40-51`,
  `include/RE/B/bhkNiCollisionObject.h:12-54`, and
  `include/RE/Offsets_VTABLE.h:4960`.
- `src/CollisionProbe.cpp`, `src/CollisionProbeContract.*`, and
  `scripts/run-oracle-collision-isolated.sh` implement the exact identity,
  bounded field, schema-5 validation, declared flag-mask, and contained runner
  boundary. `tools/summarize_collision_capture.py` independently requires
  exact-three normalized agreement.
- `offline/tools/NifCollisionAssetSelect.cpp` emits exact serialized capsule
  bits only to an explicitly requested ignored private manifest and reports
  aggregate primitive first-failure classes publicly.
- Private runs `20260823-capsule-runtime-07` through `-09` and their ignored
  summary contain the controlled runtime records. Public interpretation is in
  F-121, ADR-0031, and the loader-conversion experiment.

## Project-authored 0.3.41 loaded-code boundary

- `src/CollisionProbe.cpp:481-760,785-860` implements the audited-module
  `RtlLookupFunctionEntry` range lookup, checked range copying/digesting,
  permanently in-memory-only range digest, bounded container-vtable prefix, and the
  identity-only GetContainer boundary. It does not invoke unknown container
  methods or read a child field.
- `src/CollisionProbeContract.h:12-96,136-155,205-229` and
  `src/CollisionProbeContract.cpp:401-423,495-530,685-720,780-795,920-940`
  define and serialize schema-4 bounded code-range metadata and include it in
  the diagnostic digest.
- `tools/summarize_collision_capture.py:15-110,250-530,560-680` independently
  validates schema-4 vtable-prefix digests, code-range bounds, and exact-three
  normalized-field agreement without emitting model paths.
- `tests/CollisionProbeContractTests.cpp:31-115,340-445` and
  `tests/test_summarize_collision_capture.py:26-135,220-270` are
  project-authored synthetic positive/malformed range and digest tests.
- `scripts/run-oracle-collision-isolated.sh:86-165,350-370` creates the
  contained private capture/runtime directories and verifies runtime input
  hashes; it has no loaded-code dump plumbing. The selected private final6
  capture manifests record source/overlay plugin SHA-256
  `161cddee6ad07bd57087f8e0618204b91afbef0aa53cf105a4fa1d0896c66e57`.
- `tools/check_pe_runtime_functions.py:1-258` and
  `tests/test_check_pe_runtime_functions.py:1-233` provide a bounded,
  synthetic-testable PE32+ exception-directory/runtime-function checker that
  emits only aggregate counts and target coverage, with an optional exact
  expected-interval contract. It does not emit image bytes or file paths.
- The reproducible command/result record is in
  `docs/build-report.md:3-100`; interpretation and remaining Unknowns are in
  `docs/RESEARCH_LOG.md:3-57`, `docs/FINDINGS.md:F-095`, and
  `docs/experiments/sse-nif-collision-loader-conversion.md` under “Schema-4
  loaded-code boundary result”.

## Project-authored normalized collision scene provider

- `offline/include/ogc/NormalizedCollisionSceneProvider.h:20-163` defines the
  owned scene/build contract, bounded limits, explicit ray-only provider
  boundary, and borrowed-result lifetime rule.
- `offline/src/NormalizedCollisionSceneProvider.cpp:1-715` implements
  canonical identity/body ordering, all-or-nothing scene/BVH construction,
  unknown-versus-empty identity handling, bounded binary-search metadata
  lookup, normalized ray mapping, and explicit unsupported operations.
- Ready batches borrow the owned scene identity and sorted body table; the
  `maximumReturnedBodies` cap prevents a provider result from exceeding the
  existing NGIO batch limits without copying optional FormKey strings during
  each query.
- `offline/tests/NormalizedCollisionSceneProviderTests.cpp:1-536` provides
  synthetic rollback, ownership, shuffled-input, malformed/cap, routing,
  ordering, unsupported-operation, and repeated-query coverage. These tests
  confirm only this normalized adapter behavior; they do not establish native
  scene membership or Havok equivalence.
- NGIO-NG commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6`, especially
  `src/Hooks.cpp:237-305` and
  `src/RaycastHelper.cpp:49-143,169-489,521-855`, is the pinned source basis
  for the surrounding state-machine scene roles and hit reduction. CommonLibSSE-NG
  commit `b93280e832f263dbef44e44cbe2936622a02f91a`, including its runtime
  declarations used by the existing adapter, is declaration evidence only;
  neither pin proves native conversion, collector, endpoint/backface, or
  primitive equivalence.

## Project-authored native REFR transform boundary

- `src/RefrTransform.cpp:14-132,488-658,729-1058,1060-1196` implements the opt-in
  ID-19753/RVA-`0x2E8890` target validation, exact unwind-range capture,
  bounded direct-callee range hashing, exact six-reference Tamriel fixture
  attach-event sampling, and corrected schema-2 completeness fields. The fixture requires
  worldspace `0x0000003C`, coordinates `(5,35)`, CELL `0x0000392C`, six sorted
  static REFR IDs, and exact input angle bits. The fully-loaded CELL event and
  six allowlisted reference-attachment events close temporary-object lifetime;
  unrelated runtime occupants cannot enter output. No base-object/vtable
  traversal is inferred. `src/RefrTransformControlFlow.h:1-24`
  and `src/RefrTransformControlFlow.cpp:1-68` provide the intentionally
  conservative transfer classifier; `tests/RefrTransformControlFlowTests.cpp:1-86`
  covers `E8`, `E9`, `EB`, `FF /2`, `FF /3`, `FF /4`, `FF /5`, truncation, and
  range caps with explicit checks that remain active under NDEBUG.
- `tools/summarize_refr_transform_capture.py:1-952` strictly validates and
  projects the public schema, requires the exact Tamriel fixture identity/cell
  and six-ID/angle-bit sample set for default schema-2 records, exposes the
  opt-in `--legacy-schema-1-partial` migration for the bounded archived
  Riverwood schema-1 shape, and implements the clean-room
  `native-refr-transform-f32-v1` comparator with explicit domain/exactness
  reporting. Its old host-float64 epsilon path is diagnostic-only; promotion
  requires exact supported native matrix bits, canonical aliases, and
  exact-three-run agreement. `tests/test_summarize_refr_transform_capture.py:1-509`
  covers the f32 constants/reduction/matrix/domain contract, exact promotion
  and mismatch gates, aliases, fixture identity, and legacy partial boundary.
  `tools/refr_transform_runner_security.py:1-742` and
  `tests/test_refr_transform_runner_containment.py` implement/test
  owner-only no-follow inputs, bounded exact-one Oracle-log discovery,
  hardlink/oversize rejection, held descriptor copies, directory identity
  revalidation, containment, and quarantine cleanup that leaves a detected
  basename replacement untouched. The isolated runner's finalization also
  records incomplete outcomes on a best-effort basis and hashes exactly the
  existing expected artifacts without requiring optional diagnostics to exist.
  `proton-logs` is explicitly outside the success manifest. Metadata and hash
  writes are readback-verified; bounded cleanup retains an owned child when it
  cannot prove termination. Oracle discovery rejects any observed symlink
  anywhere below its root; same-UID namespace races between path checks remain
  outside the portable path API guarantee.
- Three final-source captures have distinct process tokens, exact owner-only
  manifests, identical normalized semantic SHA-256
  `e1161b701c316a2aef5885ea2ca4f1cc3bf52badb979cec3dd00c0b4faa726e1`,
  six samples, seven complete ranges, and 54/54 exact matrix bits. The strict
  analyzer's true promotion gate supports
  [ADR-0027](decisions/0027-bounded-native-refr-rotation.md), which promotes
  only the bounded local REFR rotation formula and preserves every downstream
  composition boundary as separate work.
- The upstream runtime declaration evidence is pinned to CommonLibSSE-NG
  commit `b93280e832f263dbef44e44cbe2936622a02f91a` at
  `include/RE/T/TESObjectREFR.h:73-81,428` and
  `src/RE/T/TESObjectREFR.cpp:496-500`, as listed below. These declarations and
  the project probe do not establish native world/root/body/collision
  composition.

## Pinned source inputs

### NGIO-NG

- Repository: <https://github.com/DwemerEngineer/No-Grass-In-Objects-NG>
- Audited commit: `cae68b63291b221dc79d36dc2751da35735c3ed6`
- Local ignored checkout: `research/upstream/ngio-ng`
- Primary files:
  - `src/Hooks.cpp`
  - `src/GidFileCache.cpp`
  - `include/GrassControl/GidFileCache.h`
  - `src/RaycastHelper.cpp`
  - `src/Util.cpp`
  - `src/ObjectHandler.cpp`
  - `include/GrassControl/RaycastHelper.h`
  - `include/GrassControl/ObjectHandler.h`
  - `include/GrassControl/Main.h`
- Exact pregeneration scheduling citations:
  - `include/GrassControl/Config.h:44-47,50-53` for compiled worldspace
    `skip`/`only`, failure-limit, updating, and INI-path defaults;
    `src/Config.cpp:88-94,119-125` for active INI overrides.
  - `src/GidFileCache.cpp:373-408` for case-insensitive worldspace selection,
    with a nonempty only-list taking precedence over skips.
  - `src/GidFileCache.cpp:479-495` for the inclusive `[-64,64]` direct task
    square; `src/GidFileCache.cpp:553-590` for `uGrids` neighborhood progress.
  - `src/GidFileCache.cpp:252-321,487-490,662-692` for prior progress and
    per-cell `.fail` state affecting a particular run's tasks.
  - `GrassControl.toml:204-227` for the matching example skip/only values;
    the actual user's `GrassControl.ini` remains unobserved. See the
    [conditional scope experiment](experiments/ngio-worldspace-generation-scope.md)
    for local source hashes and stock project-job counts.
- Exact collision/cliff citations:
  - `src/Hooks.cpp:11-47,212-328` for wrapper argument resolution and the
    accept/reject/cliff/false-cliff trampoline state machine.
  - `src/RaycastHelper.cpp:49-143` for collision-layer, ignore-form, and cliff
    collector filtering.
  - `src/RaycastHelper.cpp:169-297` for scaled CELL-world ray queries and ray
    result selection.
  - `src/RaycastHelper.cpp:299-489` for capsule/box phantom construction,
    dimensions, caching, and penetration collection.
  - `src/RaycastHelper.cpp:323-329` for the source-visible useful-bounds
    condition requiring only nonzero X endpoints, and
    `src/RaycastHelper.cpp:798-815` for cliff support-width integer division
    and the four offset rays.
  - `src/RaycastHelper.cpp:521-691` for texture filtering and ordinary candidate
    acceptance.
  - `src/Config.cpp:142-156` for the source-visible ray enabled,
    height/depth, collision-layer, texture-width, mode, width, and
    width-multiplier settings; `src/RaycastHelper.cpp:521-620` for the
    candidate ray span and mode dispatch. The project does not import these
    defaults: its CLI requires explicit normalized values.
  - `src/RaycastHelper.cpp:693-855` for upward cliff relocation, slope and shape
    rules, persistent fit-to-slope mutation, and four support rays.
  - `src/Util.cpp:54-100,103-252` for collision-body/base-form recovery and
    rendered nearest-vertex shape selection.
  - `src/Util.cpp:54-58` for Address Library IDs `76160/77988` mapping a
    Havok query body back to `NiAVObject`; this is query evidence, not a NIF
    loader ownership or link-complete callback.
  - `src/ObjectHandler.cpp:5-134` for `_NGIO.ini` steep/allowed/blocked shape
    parsing.
  - `src/Config.cpp:60-73` and `include/GrassControl/Config.h:17-30` for collision
    settings and the pinned-source `Ray-cast-mode` assignment defect.
  - `include/GrassControl/Config.h:17-30` for the audited defaults and
    `src/Config.cpp:60-73` for the explicit read mapping. In particular,
    `src/Config.cpp:70` reads `Ray-cast-mode` into
    `EnsureMaxGrassTypesPerTextureSetting`, so a file value does not update
    effective `Config::RayCastMode`.
  - `src/RaycastHelper.cpp:493-505` for space/comma/tab/plus layer
    tokenization, `stoi` parsing, and admission of integer layers `0..63`.
- Local audited source hashes at this pin are
  `src/RaycastHelper.cpp` =
  `2b3de99ecfb040c7cd80a1f66349d3691db58d41e5d330c2597e2b346d8c5d5a`,
  `src/Config.cpp` =
  `07db527e9edf070bf3ea2c17bcdc30d1b13c09603106a8abb54f0800b4e4c6d1`, and
  `include/GrassControl/Config.h` =
  `2f72f50900ed4d170b63db6bfa82f57540ac427596c1f28723011e9118edd654`.
- Exact scheduler citations used by the direct fixture:
  - `src/GidFileCache.cpp:633-650` for worldspace-coordinate CELL resolution.
  - `src/GidFileCache.cpp:657-714` for cell-center construction and the native
    load call.
  - `src/Hooks.cpp:49-80` for main-menu scheduling and generation-mode setup.
  - `src/Hooks.cpp:448-458` for the public `iMinGrassSize:Grass` setting.
  - `src/DistantGrass.cpp:970-980` for Address Library ID `359421 + 8` as the
    runtime `iMinGrassSize` value.
  - `src/GidFileCache.cpp:657-663` for NGIO's `{}x{:04}y{:04}` cache-related
    filename formatting.
  - `src/DistantGrass.cpp:1116-1123` for obtaining one LAND pointer from a
    loaded CELL through ID 18970; this does not identify which on-disk LAND
    becomes active when distinct LAND records share the CELL.
  - `include/GrassControl/GidFileCache.h:132-159` for native `.gid` to `.cgid`
    save/load interception.

The installed NGIO-NG `1.6.3` DLL used for one comparative runtime run is pinned
separately by SHA-256
`bd7d09cc7da841fd793a3e9bdc123e9198c0885226ccdebeea22b6dd0554bb65`.
Its source is not present, and this project does not assert that the `1.6.8`
checkout is an exact source match for that binary.

### CommonLibSSE-NG

- Repository: <https://github.com/CharmedBaryon/CommonLibSSE-NG>
- Audited commit: `b93280e832f263dbef44e44cbe2936622a02f91a`
- Local ignored checkout: `research/upstream/commonlibsse-ng`
- Primary files:
  - `include/RE/G/GrassParam.h:8-39` for the runtime grass-parameter
    declaration corroborating the fit-to-slope state boundary.
  - `include/RE/T/TESGrass.h`
  - `include/RE/T/TESLandTexture.h`
  - `include/RE/T/TESObjectLAND.h`
  - `include/RE/B/BGSGrassManager.h`
  - `include/RE/T/TESObjectCELL.h:113-120,222-227,236` for CELL/worldspace
    declarations and the single `cellLand` runtime pointer. These
    declarations do not establish which on-disk LAND populates that pointer,
    native collision-scene membership, or primitive-query semantics.
  - `include/RE/T/TESObjectREFR.h:73-81,428` for OBJ_REFR angle/location
    fields and the `GetTransform(NiTransform&)` declaration.
  - `src/RE/T/TESObjectREFR.cpp:496-500` for the exact Address Library
    relocation ID `19753` used by the native REFR transform probe.
  - `src/RE/N/NiMatrix3.cpp:85-109` is retained only as a candidate
    `SetEulerAnglesXYZ` formula; it is not native runtime proof.
  - `include/RE/B/BSMultiStreamInstanceTriShape.h:13-27,38-55` for the pinned
    `unk178` layout, virtual group API, and SE runtime-data offset.
  - `include/RE/S/Setting.h:23-32,50-54` and
    `include/RE/S/SettingT.h:7-14` for the setting data/name offsets, object
    size, and collection auto-registration.
  - `include/RE/I/INISettingCollection.h:8-26` and
    `include/RE/I/INIPrefSettingCollection.h:7-22` for the distinct ordinary
    and preference collections.
  - `include/RE/Offsets_VTABLE.h:227-229` for Address Library ID `187079` as
    `SettingT<INISettingCollection>`.
  - `src/RE/T/TESObjectCELL.cpp:102-114` for exterior no-water/interior,
    XCLW threshold, and WRLD fallback behavior.
  - `include/RE/N/NiObjectNET.h:12-60`,
    `include/RE/N/NiAVObject.h:49-171`, `include/RE/N/NiNode.h:11-86`, and
    `include/RE/B/BSFadeNode.h:10-80` for runtime name/controller,
    collision/local-transform, child, and node-inheritance corroboration.
  - `include/RE/B/bhkNiCollisionObject.h:53-58`,
    `include/RE/H/hkMoppBvTreeShapeBase.h:28-35`,
    `include/RE/H/hkpMoppBvTreeShape.h:25-31`, and
    `include/RE/H/hkpCompressedMeshShape.h:30-112` for loaded collision-object,
    MOPP, compressed-shape, narrowed-array, and big-triangle runtime layouts.
  - `include/RE/H/hkQsTransform.h:8-16`,
    `include/RE/H/hkpMeshMaterial.h:5-11`, and
    `include/RE/B/bhkMeshMaterial.h:8-14` for the loaded scaled transform and
    material/filter layouts that differ from canonical serialized records.
  - `include/RE/B/bhkCollisionObject.h:15-37`,
    `include/RE/B/bhkCompressedMeshShape.h:18-38`, and
    `include/RE/B/bhkCompressedMeshShapeData.h:15-51` for the declared
    virtual load/link methods, rigid-body accessor, compressed-shape data link,
    and narrowed runtime arrays/fields.
  - `src/RE/N/NiAVObject.cpp:54-59` for `GetCollisionObject` relocation IDs
    `25482/26022`, an accessor after object construction rather than a proven
    NIF loader seam.
  - `src/RE/T/TESWorldSpace.cpp:17-24` and
    `include/RE/T/TESWorldSpace.h:136-146` for the exact parent
    `kUseLandData` loop and flag values.
  - `include/RE/T/TESWorldSpace.h:100-110` for raw RNAM coordinate/FormID
    meaning and the distinct full runtime-merged and duplicate/grid-filtered
    large-reference maps.
  - `include/RE/E/ExtraEnableStateParent.h:9-27`,
    `ExtraEnableStateChildren.h:10-24`, `ExtraLinkedRef.h:12-34`,
    `src/RE/E/ExtraDataList.cpp:223-246`, and
    `src/RE/T/TESObjectREFR.cpp:655-658,699-702,719-722` for runtime enable
    graph handles, XLKR separation, and mutable disabled/deleted flags.

The project pin intentionally remains the primary CommonLib evidence. A newer
CommonLibSSE-NG commit, `c995197d85a2d91547548978e91c79913264077a`, was
inspected only as semantic corroboration. Its
`include/RE/B/BSMultiStreamInstanceTriShape.h:25-76` names instance-group
`+0x48` `triCount`, object `+0x178` `meshTriCount`, and the corresponding
36-byte serialized `GroupHeader` field `triCount`. Those post-pin names do not
replace the loaded `1.6.1170.0` instruction trace.

### Mutagen

- Repository: <https://github.com/Mutagen-Modding/Mutagen>
- Audited commit: `8c353751dfe442d5bfa943f142543a2416b624e8`
- Local ignored checkout: `research/upstream/mutagen`
- Exact schema citations:
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/Grass.xml:3-23` for
    the GRAS DATA field order and widths.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/Grass.cs:5-23` for
    water-state and behavior-flag values.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/LandscapeTexture.xml:3-19`
    for repeated LTEX GNAM grass links.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/Landscape.xml:3-52` for
    LAND 33x33 arrays, VHGT, texture layers, and VTXT entries.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:3-17,93-104`
    for WRLD water links, LOD-water height, parent fields, and DNAM land/water
    defaults.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84` for
    RNAM's outer coordinate, 32-bit reference count, and FormID/coordinate
    entry layout.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/Cell.xml:21-32` and
    `Cell.cs:28-39` for CELL DATA flags and XCLW.
  - `Mutagen.Bethesda.Skyrim/Records/Major Records/PlacedObject.xml:3-80`,
    `PlacedNpc.xml:3-40`, `Common Subrecords/Placement.xml:3-7`, and
    `Common Subrecords/EnableParent.xml:3-11` plus generated
    `EnableParent.cs:5-10` for REFR/ACHR placement, scale, exact XESP flags,
    enable-parent, ownership, and rank fields.
  - `Mutagen.Bethesda.Skyrim/Records/Common Subrecords/ObjectBounds.xml:3-7`
    and `Common Subrecords/Model.xml:3-12` for signed fixed-width `OBND` vectors
    and generic `MODL`/`MODT`/`MODS` structure.
  - `Mutagen.Bethesda.Core/Plugins/FormID.cs:13-75,167-193` for full/light
    markers, masks, shifts, and encoding.
  - `Mutagen.Bethesda.Core/Plugins/Masters/SeparatedMasterPackage.cs:296-370`
    for style-separated decoding, null references, and current-plugin fallback.
  - `Mutagen.Bethesda.Skyrim/Records/SkyrimModHeader.cs:14-19` for the Skyrim
    TES4 small-master flag.
  - `Mutagen.Bethesda.Core/Archives/Bsa/BsaReader.cs:11-49,62-128` for the BSA
    header, named tables, SSE version selection, and folder-table traversal.
  - `Mutagen.Bethesda.Core/Archives/Bsa/BsaFolderRecord.cs:25-80` for SSE's
    24-byte folder records and ordered file records.
  - `Mutagen.Bethesda.Core/Archives/Bsa/BsaFileRecord.cs:21-27,66-177` for
    stored size/offset, default-versus-flipped compression, embedded-name
    skipping, decoded-size prefix, and SSE LZ4-frame handling.

Mutagen is used as pinned format evidence. The standalone parser is newly written
and validates those layouts independently against synthetic records and the local
official master.

### LZ4

- Repository: <https://github.com/lz4/lz4>
- Version: `1.10.0`
- Reproducible registry: vcpkg baseline
  `ec62869cdd9f80413abb5e4c1d8b68688df932f4`
- Exact port citation: `ports/lz4/portfile.cmake:1-9,39-46,58-62`; the port pins
  upstream tag `v1.10.0` with SHA-512
  `8c4ceb217e6dc8e7e0beba99adc736aca8963867bcf9f970d621978ba11ce92855912f8b66138037a1d2ae171e8e17beb7be99281fea840106aa60373c455b28`.

Only the BSD-2-Clause library feature is requested. No CLI/tools feature is
enabled, and no unpinned host-library fallback is accepted by CMake.

### xEdit

- Repository: <https://github.com/TES5Edit/TES5Edit>
- Audited commit: `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
- Local ignored checkout: `research/upstream/xedit`
- Exact citations:
  - `whatsnew.md:2324-2326` for xEdit's one-LAND-per-CELL add-record UI
    assumption, and `Build/Edit Scripts/Worldspace copy landscape.pas:20-34`
    for a tool script's first-LAND lookup in temporary child group 9. These
    do not establish Skyrim's loaded-LAND selection rule.
  - `Core/wbDefinitionsCommon.pas:4350-4367` for VTXT's 17x17 position mapping
    and valid `0..288` range.
  - `Core/wbDefinitionsCommon.pas:8716-8763` for LAND base/alpha layer headers
    and VTXT position/opacity entries.
  - `Core/wbDefinitionsTES5.pas:10645-10680` and
    `Core/wbDefinitionsCommon.pas:9714-9734` for WRLD EDID, the parent
    water-data flag, water links, LOD-water height, and two-float DNAM layout.
  - `Core/wbDefinitionsCommon.pas:9737-9762` for repeatable WRLD RNAM blocks,
    signed serialized Y/X pairs, and REFR FormIDs; and
    `Core/wbLOD.pas:2386-2442` for xEdit LOD tooling's per-definition traversal
    and its explicitly tool-local master/override merge behavior.
  - `Core/wbDefinitionsTES5.pas:1703-1719,4193-4266` for the singleton CELL
    DATA/XCLC/XCLW schema, legacy one-byte DATA expansion, and XCLW's
    Default/Min handling.
  - `Core/wbDefinitionsTES5.pas:873-886,7667-7699` for generic model MODL/MODT
    and the complete GRAS model/DATA schema; it contains no triangle-total
    source field.
  - `Core/wbDefinitionsTES5.pas:3075-3082,3108-3204,9501-9880` for placed
    reference fields, flags, and permitted REFR base types; and
    `Core/wbImplementation.pas:8104-8112,8145-8152,12491-12523` for stored
    radian angles and the absent-XSCL declared default.
  - `Core/wbLOD.pas:3278-3295` for xEdit LOD tooling's parent-state XOR rule;
    this is explicitly tool behavior, not Skyrim runtime enable evidence.
  - `Core/wbDefinitionsTES5.pas:873-886,4049-4090,5258-5277,5325-5331,
    8290-8334,9623-9625,9972-9978` for optional generic models, ARMO's distinct
    world-model/armature fields, no-model and NPC schemas, and the exact REFR
    base-type gate; and `Core/wbDefinitionsCommon.pas:6434-6448,9074-9090` for
    required signed `OBND` minima and maxima.
  - `Core/wbBSArchive.pas:1370-1418,1695-1712,1830-1871,2157-2169` for v105
    folder/file/name ordering, SSE folder widths, compression XOR, embedded
    names, and the decoded-size prefix.

### Nifly

- Repository: <https://github.com/ousnius/nifly>
- Audited commit: `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
- Exact citations:
  - `include/BasicTypes.hpp:135-169` and `src/BasicTypes.cpp:572-695` for the
    SSE version tuple and header/type/size/string/group table framing;
  - `src/NifFile.cpp:206-227,1478-1501` for block-size-based traversal and the
    canonical root footer written after all blocks;
  - `include/Objects.hpp:14-50`, `include/Nodes.hpp:13-68`,
    `src/Objects.cpp:12-80`, `src/Nodes.cpp:11-56`, and
    `include/BasicTypes.hpp:875-887` for exact SSE `NiObjectNET`, `NiAVObject`,
    common `NiNode`, suffix-free `NiBone`/`BSFadeNode`/`BSLeafAnimNode`, exact
    `BSTreeNode`, transform/collision/child, and reference-array layouts;
  - `include/Nodes.hpp:33-79,117-150,198-226,284-315`,
    `src/Nodes.cpp:33-36,59-62,84-118,129-133,185-193`, and
    `include/BasicTypes.hpp:427-466,551-565,792-809` for the exact seven
    stock-reached node suffix layouts, inheritance, user-version gate, and raw
    scalar-versus-auxiliary-reference roles;
  - `include/Object3d.hpp:89-106,488-500,1012-1035` for serialized vector,
    row-major matrix, and translation/rotation/scale field order;
  - `include/Objects.hpp:33-50`, `src/Objects.cpp:43-67`,
    `include/Object3d.hpp:488-563,1093-1098,1121-1124`, and
    `src/Object3d.cpp:323-328` for serialized local-object-to-parent
    transform semantics, row-major point application, and compose application
    order. These direct operations use float arithmetic; the project's
    binary64 normalized-owner convention is not claimed Nifly-equivalent or
    native runtime behavior;
  - `include/Geometry.hpp:266-307,431-528`, `src/Factory.cpp:69-72`, and
    `src/Geometry.cpp:438-600,1197-1247,1518-1547` for the inline
    `BSTriShape` family, count widths, base payload, particle data, and subtype
    suffixes;
  - `include/VertexData.hpp:46-96` and `src/Geometry.cpp:1071-1130` for the
    64-bit vertex descriptor and exact data-size construction.
  - `include/BasicTypes.hpp:282-332,447-466,551-565,792-809` for base-first
    fixed-width transfer and pointer-versus-child reference mechanics;
  - `include/bhk.hpp:14-26,288-338,342-458,531-578,610-642,684-698,700-719,870-975,1113-1165`,
    `include/Object3d.hpp:89-106`, `include/BasicTypes.hpp:551-649`, and
    `src/bhk.cpp:11-60,111-117,151-163,196-202,205-229,369-462,629-685` for exact
    canonical-SSE collision-object, rigid-body, MOPP, compressed-shape,
    compressed-data, and direct primitive `bhkBoxShape`, `bhkSphereShape`,
    `bhkCapsuleShape`, and `bhkConvexVerticesShape` base-first serialization.
    The cited `hkWorldObjCInfoProperty`, `NiVector<Vector4>`, finite-vector,
    opaque-padding, material, radius, endpoint, and property-word fields are
    retained by the project parser without unit conversion or Havok semantics.

The pinned factory registrations plus declared inheritance produce a closed set
of 43 registered NiAVObject descendants: 19 nodes, 20 ordinary leaves, and four
`BSTriShape`-family leaves. The `BSTriShape` serializer manually emits the same
canonical-SSE AV prefix through `collisionRef`; its type-specific payload begins
afterward. This supports only prefix decoding, never leaf-suffix validation.

The production parser is independently written and neither links nor copies
Nifly. Nifly was used read-only to inspect the stock grass NIFs. No game asset is
redistributed. The audited checkout is disposable/ignored under
`research/upstream/nifly/`; its repository `LICENSE` is GPLv3 and no Nifly
source is copied into production. The inspected `RockGrass01.nif`, SHA-256
`7a3c9f28107847aac4491299d6b28771944d5b8062bbeac9d907eab0c0a2af6c`,
contains one `BSTriShape` with 54 triangles and 47 vertices; neither its parsed
fields nor its bytes supply runtime value `0x029D029C`.

## Project-authored reproducible implementation evidence

- `offline/src/AssetProvider.cpp:413-458` preserves caller source precedence
  and now treats an unknown provider read status as a terminal read error
  rather than silently converting it to a miss.
- `offline/include/ogc/NifCollisionAssetCatalog.h:13-201` defines the
  immutable winning-base/model binding, per-asset/per-owner statuses,
  provenance/digest/root counters, aggregate limits, and storage report.
- `offline/src/NifCollisionAssetCatalog.cpp:16-762` implements canonical path
  joining, first-request deduplication, ordered provider resolution, directory/
  graph/chain composition, reachable-owner enumeration, localized outcomes,
  checked accounting, and allocation/resource failure translation.
- `offline/tests/NifCollisionAssetCatalogTests.cpp:20-572` contains only
  project-authored synthetic bytes covering source priority/read-once behavior,
  child owners, incomplete unrelated branches, malformed/missing/read failures,
  semantic blockers, deterministic order, empty providers, path limits,
  counters/storage, duplicate/unsafe input, and aggregate limits.
- `offline/include/ogc/CollisionAuthoringInventory.h:50-226` defines the
  parallel primitive serialized status/blocker/kind fields and asset/reference
  counters; `offline/src/CollisionAuthoringInventory.cpp:192-790,816-950`
  recomputes source primitive accounting, performs demand prepass, joins
  bounded metadata, and rejects inconsistent primitive status/chain/kind data
  transactionally. The shared
  decoder compatibility table is
  `offline/include/ogc/NifCollisionChain.h:330-348` and
  `offline/src/NifCollisionChain.cpp:865-907`.
- `offline/tests/CollisionAuthoringInventoryTests.cpp:479-1121` dynamically
  covers all four primitive kinds through owner/asset/reference propagation,
  constrained-chain raw/aggregate status, explicit non-ready classes,
  deterministic retained strings, production private-manifest serialization,
  forged counter/status/chain failures, raw asset/reference demand semantics,
  structural direct candidates, and demand-filtered CMSD work using a test-only
  private catalog view. Schema-5 selection output distinguishes raw demanded
  ordinals from decode-attempted and decode-skipped-not-demanded viable assets;
  catalog-only remains schema 3.

- `offline/include/ogc/NifCollisionOwnerAttachment.h:1-210` defines the
  bounded normalized-owner-space path/triangle result and once-per-asset index;
  `offline/src/NifCollisionOwnerAttachment.cpp:1-746` implements validated
  parent*local composition, final binary32 conversion, exact AABBs, digest,
  and actual retained-capacity accounting.
- `offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308` and the
  integration assertions in `offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`
  use synthetic inputs for path/transform limits, numeric failure classes,
  blocker preservation, deterministic digest, and catalog-order evaluation.

These citations establish a bounded serialized catalog only. They do not prove
native loader conversion, triangle reconstruction, scene membership, physical
attachment, MOPP execution, collision filtering, or query order.

- `offline/include/ogc/NifCollisionAssetSelector.h:14-67` defines the bounded
  parser-neutral winning generic-model selector, explicit result statuses, and
  positive-reference/strict-first-reference contract.
- `offline/src/NifCollisionAssetSelector.cpp:13-226` implements deterministic
  first-reference selection, duplicate/provenance/type validation, malformed
  decoded-entry rejection, checked request/path limits, and allocation-failure
  translation.
- `offline/tests/NifCollisionAssetSelectorTests.cpp:29-394` contains only
  project-authored synthetic winning indexes/inventories covering order,
  skipped statuses, empty input, limits, duplicate bases, missing winners,
  malformed model/provenance metadata, reference invariants, and snapshot
  disagreement.
- `offline/tools/NifCollisionAssetSelect.cpp:28-970` is the explicit plugin /
  ordered-provider diagnostic. Its public output is aggregate-only; its
  legacy catalog manifest and separate collision-authoring reference manifest
  are opt-in and ignored. `offline/include/ogc/Json.h:1-13` and
  `offline/src/Json.cpp:1-91` provide the shared valid-UTF-8 JSON string
  serializer; `offline/include/ogc/PrivateOutput.h:1-46` and
  `offline/src/PrivateOutput.cpp:1-420` provide alias checks, exclusive
  sibling temporary-file creation, flush/close checks, and atomic replacement
  for both private outputs under a caller-trusted target-directory precondition.

- `offline/include/ogc/CollisionAuthoringInventory.h:1-267` defines the
  separate CMSD-local geometry and physical-cell membership views, explicit
  statuses/counters, raw/effective blockers, and caller-narrowable limits.
  `offline/src/CollisionAuthoringInventory.cpp:1-978` implements catalog-order
  one-pass local decoding, exact-one-owner gating, aggregate input/output/
  retained-byte budgeting, fail-closed binding validation, deterministic cell /
  reference joins, and transactional failure. Its decoder body identity is a
  diagnostic ordinal only; no native transform or scene membership is inferred.
  `offline/tests/CollisionAuthoringInventoryTests.cpp:1-865` uses only
  project-authored synthetic NIF/plugin bytes to cover the required local
  status classes,
  unknown groups, raw/effective global blockers, deterministic ordering,
  missing bindings, empty inputs, caller caps, and two-ready-asset aggregate
  caps, actual retained capacities, and residual empty geometry.
  `offline/tests/JsonTests.cpp:1-49` covers valid and malformed UTF-8,
  controls, and JSON punctuation. `offline/tests/PrivateOutputTests.cpp:1-160`
  covers lexical/symlink/hardlink aliases, exclusive existing-file/symlink
  collisions, normal replacement, and failed replacement cleanup. These tests
  establish only the project-authored diagnostic boundary;
  native Havok/MOPP/query behavior remains Unknown.

- `offline/include/ogc/LargeReferenceAudit.h:1-370` defines the bounded
  occurrence-order audit rows/groups/cells, independent comparison/status
  bits, native/runtime unknown nonclaims, caller limits, and storage report.
  `offline/src/LargeReferenceAudit.cpp:245-1144` validates occurrence,
  winning-record, placed-inventory, and physical-index relationships; groups
  only live resolved pairs; computes independent RNAM/direct/physical
  worldspace and direct-cell/position comparisons; preflights retained output
  and simultaneous scratch-vector work capacities; and fails transactionally
  on invalid input, caps, overflow, or allocation failure.
  `offline/tests/LargeReferenceAuditTests.cpp:1-551` uses only synthetic
  records to cover order, grouping, dual non-live targets, two-live-WRLD
  mismatches, missing physical and placed data, unknown bits, empty inputs,
  caller narrowing, and bounded JSON failure.
- `offline/include/ogc/LoadOrderScanCli.h:1-56` and
  `offline/src/LoadOrderScanCli.cpp:12-186` provide the testable help/version,
  explicit-plugin, `--`, and opt-in private-audit parser. The upgraded
  `offline/tools/LoadOrderScan.cpp:1-807` bounds regular-file
  reads to 512 MiB per plugin/1 GiB aggregate, retains inputs for the audit,
  reports aggregate counters, catches bounded read allocation/length failures,
  and writes deterministic numeric JSONL only after successful bounded,
  transactional serialization on explicit request.
  `offline/tests/LoadOrderScanCliTests.cpp:1-115` covers parser controls,
  errors, option forms, trust/file-bound help text, and failed-serialization
  destination preservation through the factored CLI handoff.
- `offline/include/ogc/LargeReferenceAuditJson.h:1-48` and
  `offline/src/LargeReferenceAuditJson.cpp:1-172` provide the factored numeric
  JSONL serializer used by the CLI and audit tests; it emits no path or asset
  bytes, is deterministic by row order, applies a hard 512 MiB logical byte
  cap, and returns no partial document on resource/allocation failure. Its
  allocation/length catch paths leave owned error text empty; CLI callers use
  fixed literals for those statuses rather than allocating while reporting.

Pinned public-source facts used only for evidence classification:
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:100-112,228` (BSD-3-Clause); xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`, `Core/wbLOD.pas:2386-2422,
2432-2442,2730-2732` (MPL-2.0); and Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84`
(GPL-3.0). These establish declarations/tool behavior/serialized layout only;
native merge winners and attachment remain Unknown.

These selector citations establish reproducible request construction and
diagnostic catalog binding only. The controlled stock aggregate is recorded in
the 2026-08-20 research log; no proprietary paths or bytes are published.

- `src/BSModelDBDemand.h:1-27` declares the pinned CommonLib-compatible
  `RE::BSModelDB::Demand` argument contract and owned-root output boundary.
- `src/BSModelDBDemand.cpp:1-14` binds the call to CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`, `src/RE/B/BSModelDB.cpp:5-11`,
  with runtime relocation IDs `74040/75782`.
- The same CommonLibSSE-NG commit supplies concrete MOPP layouts only for
  `include/RE/H/hkMoppBvTreeShapeBase.h:12-35` and
  `include/RE/H/hkpMoppBvTreeShape.h:8-31`. Its candidate vtable IDs are
  `include/RE/Offsets_VTABLE.h:4974-4975,5944-5945` (227765, 227767,
  240701, 240703); candidate RTTI IDs are
  `include/RE/Offsets_RTTI.h:5454-5455,6481-6482` (397682, 397683,
  398708, 398709); and `NiRTTI_bhkMoppBvTreeShape` is
  `include/RE/Offsets_NiRTTI.h:372` (411693). The latter two Skyrim-specific
  shape candidates are identity-only because their concrete layouts are not
  present in the pinned checkout.
- `src/CollisionProbeContract.h:11-247` defines the bounded path, status,
  fixed-width semantic capture, parser-neutral module-RVA/vtable matcher,
  strict RTTI-header validation, bounded-prefix termination flag, digest, and
  redacted JSON contract;
  `src/CollisionProbeContract.cpp:445-929` implements validation,
  normalization, hashing, and serialization. `tests/CollisionProbeContractTests.cpp:1-368`
  provides only project-authored synthetic coverage for invalid paths,
  malformed/truncated records, bounded arrays, differing semantic/identity
  fields, and repeated normalized-result agreement.
- `src/CollisionProbe.cpp:1-1540` implements the opt-in direct-loader task,
  bounded graph traversal, readability/count checks, exact runtime-vtable
  gates, and localized unsupported-type capture. `src/Plugin.cpp:24-48,371-387`
  selects collision mode before ordinary grass instrumentation and requires
  one normalized model input.
  Its `src/CollisionProbe.cpp:431-445` identity digest encodes the bounded
  target prefix with a little-endian termination bit; the parser-neutral
  mirror at `tools/summarize_collision_capture.py:96-111` recomputes that
  exact encoding before accepting a private record.
- `scripts/run-oracle-collision-isolated.sh:1-547` verifies the audited Skyrim
  executable, source/overlay `GrassOracle.dll`, and Address Library hashes,
  refuses the Steam prefix and existing Skyrim processes, validates canonical
  capture/prefix/Documents containment, rejects `ready` evidence, and runs each
  capture in a dedicated disposable overlay/prefix.
  `tools/summarize_collision_capture.py:1-698` validates exactly three bounded
  private records per input, independently compares normalized fields, and
  emits no model paths. `tests/test_summarize_collision_capture.py:1-299`
  covers malformed/truncated records, forged identical digests, differing
  statuses/digests, and successful three-run agreement.

The static scaled-shape evidence packet uses only the explicit local
`Skyrim Special Edition/SkyrimSE.exe` image. Its SHA-256 is
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`; PE
RVA `0x19f2438` maps to `.rdata` file offset `0x19f1238`, and its 15 target
RVA values are recorded in `docs/RESEARCH_LOG.md` under the 2026-08-20 static
PE packet. The preceding MSVC x64 COL is RVA `0x1bc8550`, its type descriptor
is RVA `0x20ca3d8`, and its class hierarchy is RVA `0x1bc8578`; the bounded
type/base names and PMD values are recorded there. The 0x80-byte vtable window
SHA-256 is
`8f0b5711bf1d25a8f6685ce92b09f9117c4488c95512ac1229a4a666a46a5199`.
Read-only `objdump` output for the packed target windows was not treated as
code evidence; no executable bytes or disassembly are committed.

The six valid controlled 2026-08-20 direct-Demand boundary runs were sequential
fresh processes: three per operator-supplied private serialized-ready input,
using the schema-3 boundary build.
Every valid run exited zero at the runner boundary and returned
`unsupported-type`; one additional group-0 repeat was retained privately but
excluded because its diagnostic `collision_flags` differed. The
path-to-manifest correspondence remains a private operator assertion. Both
valid groups repeated vtable RVA `0x19f2438`, exact identity
`hkScaledMoppBvTreeShape` (AE ID 240701), vtable-target digest
`e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`, RTTI
type `.?AVhkScaledMoppBvTreeShape@@`, 15 bounded targets, and seven RTTI base
descriptors. Their diagnostic digests were respectively
`c0eb0da079623726864dc62305dafe93126a2707d284f489915b2d0f2b4b5d5a` and
`a7995dada0119694709ee0f6b9585f4b7ddfc994e7620396047ef8f6337265e1`; their
normalized-summary digests were
`05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` and
`2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791`.
These aggregate private-runtime results do not establish a serialized-to-native
mapping; raw logs, model paths, and asset bytes are ignored and not published.

- `offline/include/ogc/CompilePlanCli.h:10-60` defines the parser-only CLI
  status, typed options, plugin-boundary result, and no-I/O control contract.
- `offline/src/CompilePlanCli.cpp:14-295` implements deterministic option
  parsing, strict numeric validation, generation/source guards, exact alias
  provenance, allocation-failure translation, and human-readable help/version
  output from `OGC_VERSION`.
- `offline/tools/CompilePlan.cpp:435-485` delegates control parsing while
  retaining output validation, settings/asset/plugin I/O, and all execution
  events after the parser boundary.
- `offline/tests/CompilePlanCliTests.cpp:20-255` provides project-authored
  direct coverage for help/version, every option and boundary, typed failures,
  generation constraints, and corrected/historical alias provenance.

These citations establish CLI control behavior only. They do not establish
automatic discovery, collision-aware generation, loader conversion, triangles,
scene membership, physical attachment, MOPP execution, query behavior, or GUI
integration.

- `offline/include/ogc/CgidFile.h:10-46` defines bounded exact-file identity
  statuses and the canonical-byte comparison boundary.
- `offline/src/CgidFile.cpp:276-406` implements regular non-symlink checks,
  expected-size guards, fixed-chunk comparison, final-size revalidation, and
  explicit missing/mismatch/unsafe/read-error outcomes without allocation from
  an untrusted existing size.
- `offline/include/ogc/CgidOutputRun.h:12-111` defines the separate
  `resumeIdentical` run policy, create-new write primitive mapping, reuse and
  revalidation counters, and additive publication result fields.
- `offline/src/CgidOutputRun.cpp:88-358` implements policy mapping, exact
  reuse/revalidation, bounded progress accounting, and allocation-safe run
  preparation.
- `offline/tools/CompilePlan.cpp:1420-1785` performs whole-run resume inventory,
  canonical exact comparisons, deterministic repeat revalidation, missing-leaf
  create-new publication, and additive schema-1 counters/statuses.
- `offline/tests/CgidOutputRunTests.cpp:114-360` covers project-authored
  temporary-directory exact identity, malformed/size-changing/unsafe leaves,
  mixed reuse/new progress, no-overwrite behavior, policy misuse, and a leaf
  disappearing between preflight and final validation.
- `offline/tests/CompilePlanCliTests.cpp:254-298` covers resume generation-only
  parsing and mutual exclusion with replacement.

These citations establish a deliberate offline resume safety policy only; they
do not establish native Skyrim cache reuse or hostile-race-proof filesystem
handles.

- The controlled 2026-08-20 pinned-LZ4 stock validation used the four explicit
  inputs listed below, with `Skyrim - Meshes1.bsa` before
  `Skyrim - Meshes0.bsa`, and `Skyrim.esm` before `Update.esm`. Aggregate
  commands, exit statuses, timing, manifest digest, mismatch/missing-leaf
  outcomes, and strict-inspector totals are recorded in
  `docs/build-report.md` under “Controlled pinned-LZ4 exact-resume corpus”.
  This is aggregate offline CLI evidence only; generated bytes and logs were
  disposable and were not retained.

- `offline/include/ogc/NifCollisionChain.h:13-234` defines the exact owned
  serialized records, statuses, conservative allocation policies, semantic
  blockers, and directory-plus-owner API.
- `offline/src/NifCollisionChain.cpp:14-683` implements internal relational
  binding, local-owner validation, reference/type traversal, strict record
  decoders, aggregate storage bounds, and unsupported-semantic preservation.
- `offline/tests/NifCollisionChainTests.cpp:20-590` provides only project-
  authored synthetic chain, malformed, raw-width, cap, and blocker coverage.

- `offline/include/ogc/NifSceneGraph.h:17-227` defines explicit transform,
  block, incomplete-reference, topology, and relational-completeness contracts.
- `offline/src/NifSceneGraph.cpp:16-937` implements the closed type gates,
  common-prefix and node-array decoders, exact transform invariants, and strict
  child-only parent/reachability validation.
- `offline/tests/NifSceneGraphTests.cpp:267-1044` uses only project-authored
  fixtures to classify all 43 AV descendants and cover truncation, references,
  transforms, roots, parents, cycles, leaves, unsupported nodes, and orphans.

- `offline/include/ogc/PhysicalReferenceIndex.h:16-174` defines the immutable
  blocker/status API, exact 44-byte direct-reference row, counters, storage
  report, and identity-verifying lookup.
- `offline/src/PhysicalReferenceIndex.cpp:64-677` implements bound-snapshot and
  complete-inventory validation, strict CELL identities, ambiguity detection,
  normalized link/source/base validation, local/global blockers, unconditional
  exterior RNAM uncertainty, and deterministic compaction.
- `offline/include/ogc/PlacedReferenceRecords.h:132-136` and
  `offline/src/PlacedReferenceRecords.cpp:136-143` expose the shared
  `IsValidPlacedReferenceBaseType` predicate from the pinned xEdit schema set.
- `offline/tests/PhysicalReferenceIndexTests.cpp:195-512` provides only
  project-authored synthetic coverage for these implementation claims.

These citations confirm standalone implementation behavior, not Skyrim runtime
attachment, enabled state, collision membership, or Havok ordering.

### GTS Black Book cache corpus

- Repository: <https://github.com/Hexanode0x0/gts-black-book>
- Audited commit: `bec30bb03097e7d8516b8d186ed413719f85fa04`
- Release: <https://github.com/Hexanode0x0/gts-black-book/releases/tag/Misc>
- Asset: `GTS_-_CC_Pre-Generated_Grass.zip`, 2,273,878 bytes, SHA-256
  `329da133cdfc81d27a68c266de53da89a21a1b53d2eeb2c7c219bf1acfb3d918`
- Exact citation: `docs/grass-cache.md:148` links the release asset.

The corpus is used only as ignored external validation input. Its CGID files are
not redistributed by this repository.

## Local stock binary evidence

- Read-only stock collision-NIF inventory inputs:
  - `Skyrim.esm`, 249,753,412 bytes, SHA-256
    `2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107`;
  - `Update.esm`, 18,874,041 bytes, SHA-256
    `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`;
  - `Skyrim - Meshes1.bsa`, 378,762,772 bytes, SHA-256
    `49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880`;
    and
  - `Skyrim - Meshes0.bsa`, 1,153,126,177 bytes, SHA-256
    `3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d`.
  These proprietary inputs were read in place through the existing ordered BSA
  provider. No asset was extracted, copied, or retained in the repository.

- `SkyrimSE.exe` `1.6.1170.0`, SHA-256
  `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`:
  setting object RVA `0x1FD88B8`, zero data RVA `0x1FD88C0`, name pointer RVA
  `0x1FD88C8`, and exact string `fTexturePctThreshold:Grass`.
- Address Library `versionlib-1-6-1170-0.bin`, SHA-256
  `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`:
  ID `187079` maps to RVA `0x1775178`; ID `187302`, the preference-setting
  specialization, maps to RVA `0x1777928`.
- Private loaded ID `18758` capture, SHA-256
  `03c1d733e24ed4304541356a07786f26740943f26a96e759e94a297008c9f519`:
  RVA `0x2A9FBF` reads the setting data before its confirmed normalization.
- Private no-NGIO run `20260817T080647Z`, raw log SHA-256
  `fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`:
  complete loaded ID `18842` at RVA `0x2B0D40` appends non-null LTEX GNAM
  entries at list tail; ID `18845` at RVA `0x2B1320` returns that list at
  `TESLandTexture +0x40`; ID `18703` at RVA `0x2A38F0` writes BTXT and ATXT
  into fixed quadrant/slot storage with later writes replacing earlier ones;
  and ID `18758` at RVA `0x2A9F90` visits base then alpha slots `0..5`, applies
  the strict alpha-byte gate, inclusive local stop, and shared 16-entry cap.

These proprietary/runtime inputs are used read-only and are not redistributed.

## External technical references

### Native REFR control-flow decoder

- Zydis, tag `v4.1.1`, commit
  `a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`:
  `include/Zydis/Decoder.h:257-259` defines the full bounded instruction and
  operand decoder; `include/Zydis/DecoderTypes.h:416-438,1066-1088,1237-1315`
  defines short/near/far branch types, instruction categories, lengths, and
  visible operand counts; and `include/Zydis/SharedTypes.h:203-234` defines
  register, memory, pointer, and immediate operand kinds. The generated
  category/definition tables at
  `include/Zydis/Generated/EnumInstructionCategory.h:27-108` and
  `src/Generated/InstructionDefinitions.inc:178-184,642-650,1549-1552,1804-1812,1843`
  establish the CALL/JMP/RET/system/undefined classifications used by the
  fail-closed analyzer. Repository:
  <https://github.com/zyantific/zydis>
- Microsoft vcpkg baseline commit
  `ec62869cdd9f80413abb5e4c1d8b68688df932f4`,
  `ports/zydis/vcpkg.json:2-14` and `versions/z-/zydis.json:3-8`, selects
  Zydis `4.1.1` port-version `1` from port tree
  `6851f43c4942dfc1a44c43336e8f2febf1775138`. The project links
  `Zydis::Zydis` in both plugin and control-flow test targets. Repository:
  <https://github.com/microsoft/vcpkg>

These sources establish decoder metadata/API behavior, not Skyrim's native
execution paths. The project analyzer's reachable-entry boundary, caps,
closure policy, and failure reasons are project-authored and synthetic-test
validated; no proprietary bytes are tracked.

### Controlled cfg01 leaf-range fallback

- Existing normalized cfg01 evidence identifies the two exact no-unwind leaf
  fallbacks: REL `24374` with endpoint REL `24375` at
  `0x3A8DF0..0x3A8E10`, and REL `109629` with endpoint REL `109630` at
  `0x153B7A0..0x153B7F8`. These IDs/RVAs are controlled project evidence, not
  an upstream source, and no raw code bytes are retained here.
- Read-only bounded PE exception metadata separately confirms exactly one
  x64 `RUNTIME_FUNCTION` covering RVA `0x153C450` at
  `0x153C450..0x153CD10` (length `0x8C0`). This is an unwind-backed target,
  not a leaf fallback or an Address Library adjacency claim.
- `src/RefrTransformLeafRange.cpp` remains the project-authored exact
  two-entry no-unwind contract. `src/RefrTransformControlFlow.{h,cpp}` now
  reports reachable external direct unconditional tail JMPs; the plugin
  resolves them through the same bounded unwind closure as direct CALLs.
  The legacy `direct_callee_complete` field covers both edge types. External
  conditional branches remain partial when their target leaves the range.
- The current capture was `partial-code` with 295 samples and six normalized
  ranges; both prior fallbacks were accepted, the second failed at reachable
  tail branches to `0x153C450`, and no third range appeared. Loaded unwind
  lookup and post-edit tail-closure runtime success remain Inference until a
  future capture; X-only input was false and exact matrix classes were zero.

### REFR placement evidence

- Mutagen.Bethesda.Skyrim, audited commit
  `8c353751dfe442d5bfa943f142543a2416b624e8`:
  `Mutagen.Bethesda.Skyrim/Records/Major Records/PlacedObject.xml:3-80`
  and `Common Subrecords/Placement.xml:3-7` (serialized REFR/ACHR DATA
  position/rotation and optional XSCL layout).
- xEdit, audited commit
  `93cc0bc5a1251936c3c7859eee3150eda12a62d7`:
  `Core/wbInterface.pas:8104-8112,8145-8152` (`wbFloatAngle` scale and
  radians normalizer), `Core/wbDefinitionsCommon.pas:6501-6515`
  (three DATA rotation angles), and `Core/wbDefinitionsTES5.pas:4193-4225`
  plus `Core/wbDefinitionsCommon.pas:8416-8432` (serialized XCLC CELL
  schema). The 4096-unit/floor position-to-grid mapping is
  `Core/wbInterface.pas:300,5339-5348`.
- Nifly, audited commit
  `965a1da1be7bff145b7b3435def5c04d6e8c8cce`:
  `include/Objects.hpp`, `include/Object3d.hpp`, `src/Objects.cpp`, and
  `src/Object3d.cpp` for the existing serialized NIF owner-space algebra only.

These sources do not establish Skyrim's REFR Euler order, handedness,
REFR-to-body composition, world/CELL attachment, runtime scene membership,
or native numeric equivalence. The `Rz * Ry * Rx` placement used by this
repository is a project convention and is labeled as such.

- DynDOLOD grass LOD: <https://dyndolod.info/Help/Grass-LOD>
- DynDOLOD object LOD: <https://dyndolod.info/Help/Object-LOD>
- DynDOLOD tree LOD: <https://dyndolod.info/Help/Tree-LOD>
- DynDOLOD terrain and water LOD: <https://dyndolod.info/Help/Terrain-LOD-and-Water-LOD>
- DynDOLOD LOD overview: <https://dyndolod.info/How-LOD-Works>
- Embree: <https://github.com/RenderKit/embree>
- Jolt Physics: <https://github.com/jrouwe/JoltPhysics>
- Gamescope: <https://github.com/ValveSoftware/gamescope>

External documentation provides context, not proof of Skyrim's internal
candidate algorithm. Engine claims must be confirmed with source seams, captures,
or reproducible experiments.
# F-284 pinned evidence

**Confirmed (pinned ABI):** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `include/RE/T/TES.h:67-76` and
`src/RE/T/TES.cpp:118-123`, remains the public runtime ABI pin. The native
boundary uses Windows `GetModuleHandleW`, `VirtualQuery`, and PE32+ header
structures from the platform SDK; no external decoder or runtime process is
introduced. BCrypt SHA-256 is linked through the existing Windows `bcrypt`
target in `CMakeLists.txt:47-48`.

The tracked schema contract is
`tools/loaded_code_attestation_experiment_v8_spec.json`; the launch manifest
is `tools/loaded_code_attestation_launch_manifest_v8.json` (1485 bytes,
SHA-256 `1bde451e1afe870f83231f9f89e8c959472696cdd91982ba48ed9ae017601a4a`).
It binds the exact process-free plugin/package build identities and the
component source hashes. The pinned
process-free Windows builder produced the current plugin (mode `0755`, size
`1527296`, SHA-256
`3747bfcddc61bdcf8c1fd4010ff8a927f5a46056fb0ad9887514e3d731441f1b`) and
package (mode `0644`, size `522312`, SHA-256
`6c9b2be34d6ebad1e4eccb93f945f6568b4d1fc90933b76636fbcecc5b7cbdba`). The
current process-free component identities and package are build evidence only;
the schema-8 launch remains closed pending the reviewed cgroup/prefix
lifecycle integration.

# Historical/superseded - F-284B packet identities

**Historical/superseded (process-free):** the earlier shell-owned packet is
`tools/loaded_code_attestation_launch_packet_f284b.py` (14801 bytes, mode
`0644`, SHA-256
`3e642f1887d872e13ee742fc52213d9041cee5e2c7d21b5b6506fdcb641e87ab`), and
its manifest is 7064 bytes, mode `0644`, SHA-256
`18d20582dc169d82d66a16f139af00b3774fc7c1459497a41415cb26f7c9f111`. The
former shell authority was
`scripts/run-oracle-loaded-code-attestation-isolated.sh` (2665 bytes, mode
`0755`, SHA-256
`ef7efc03e69dc7e709436e0918ba8fe90a1540cfbfd0a71e67be8f7ec0ae6073`), and
the process-free packet tests are 6924 bytes, mode `0644`, SHA-256
`4856e0e320a89440aab8d8163c684bad08aaeeece9009753c705a983de3cb3cc`.

The manifest's external identities are labels and fixed size/mode/digest
bindings only; no private absolute path, proprietary input, or runtime
capture is tracked. Its component identities include the reviewed observer
cgroup/prefix/lifecycle files and the schema-8 native/parser sources. Common
LibSSE-NG remains pinned to commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `include/RE/T/TES.h:67-76`, and
`src/RE/T/TES.cpp:118-123`.

The F-284 fake-evidence boundary repair is source-only and does not alter the
native/plugin package. The fake child source is
`tools/fake_loaded_code_attestation_v8_child.py` (2468 bytes, SHA-256
`6a9edcf995381556092e304f7f7bed3a2f7e28256714f8d29d5bc131de36c075`); its
runner regression is `tests/test_loaded_code_attestation_runner.py` (16360
bytes, SHA-256
`c4ac19b5dcc15cb67cbcbb59910790740e3556d2ccf4d5ca00318cab53b7762c`).
These identities describe project-owned Python/tests only; no generated or
private capture is tracked.

## Historical/superseded - F-284B admission correction identities

**Historical/superseded (process-free):** the earlier F-284B manifest was 9720 bytes,
mode `0644`, SHA-256
`3056d4b84c9c748af8f3b2d5aabd31a852fd28bc913abd7d33f6a10cb3334f05`.
The former shell authority was 6887 bytes, mode `0755`, SHA-256
`0d04e942b5d0c7261d25d319e05205e77601b704019e96e54ff152d966947d5b`; its
source-only lifecycle library is 58245 bytes, mode `0644`, SHA-256
`e704bf0648e10d4e9bd1e6d1b9d342123509f3d46570657bd4a9344ec883bc2c`.
The runner-outcome writer is mode `0755`, size `3923`, SHA-256
`ddda09975eb43c23d34b8bddfbb4e220e3c6297c27bab39fb975f52daab9482a`.
These identities bind the pre-bootstrap/inner packet checks, argv-bound review
token, and measured terminal-status publication described in ADR-0106. No
private absolute path or runtime capture is tracked.

**Confirmed (process-free post-capture finalizer):** the guarded fallback runs
after exactly-once measured cleanup. It publishes malformed runner/lifecycle
evidence for failures before a durable native terminal, and runner-only typed
failure evidence when a durable terminal is followed by envelope/publication
failure. Focused F-284B/F-284/v8 coverage is `43/43`; safe discovery is
`868/868` with 16 skips after five prohibited user-systemd/real-scope tests
were excluded. No runtime was launched.
