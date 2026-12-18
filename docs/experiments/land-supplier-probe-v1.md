# Experiment: native LAND supplier probe v1

Date: 2026-10-09. Status: implementation, synthetic validation and isolated
display smoke complete; native capture in progress.

## Purpose and scope

Observe the actual attached LAND and deferred terrain supplier for Tamriel
CELL `000018DF` at `(-44,37)` and CELL `000018FD` at `(-43,36)`, one target
per fresh process. The expected alternatives and wider acceptance controls
remain in [LAND source selection](land-source-file-selection.md).
[ADR-0119](../decisions/0119-observe-land-suppliers-with-typed-call-wrappers.md)
defines the separate probe and evidence boundary.

## New REA evidence

**Confirmed (derived static):** the original executable SHA-256 is
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`;
the analysis-only derived image is
`d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b`.
All addresses below are RVAs from image base `0x140000000`.

| Function | REA Evidence IDs | Relevant behavior |
| --- | --- | --- |
| Seek `0x1C8190` | pseudo `ev_8e7dc03c57d9eb47d522a9223291ae662ac60374404cd20b368926c348b84adb`; assembly `ev_22c021e97c72c487d63523d077de8dd6913b8a4093d7df1b7745ba36c53a9cfa` | Takes the physical record-header offset, resets current header/subrecord state and decodes the header. It can return true after header decode returns false. |
| ReadData `0x1C8640` | pseudo `ev_87221756f22c9157d32caedda1feefd064e9fe376d76e1f9901d3f5abf8b3bc1`; assembly `ev_bd88fe8a5631618bb3dd5381a8531ba9551bb9a988b25dad72b43a60f585abe1` | Zero-size chunks return true without a copy. Requested size zero or at least chunk size copies the complete chunk. A smaller positive request copies `request-1` bytes and writes a zero terminator. |
| Chunk header `0x1C9C10` | `ev_aeb73ac076762113bae612ee32c6cbb3638963699e384377036940cbcb2c3d0a` | Reads a six-byte header at `formoffset` within decompressed payload; handles XXXX by advancing to the next header and replacing its actual size. |
| Record decompression `0x1C9790` | `ev_1fe1deee749352ab63f6a280e5d397b1de14a48810f5de4a79cb7cc120ae049f` | Uses the compressed record's four-byte uncompressed-size prefix and zlib stream; `decompressedFormBuffer` begins at the decoded subrecord payload. |

For a successful ReadData call, the probe hashes the copied data bytes only,
excluding a truncation terminator. Its output buffer span is separately
recorded. The source of a compressed copy is
`decompressedFormBuffer + formoffset + 6`; an uncompressed reposition uses
`fileOffset + formoffset + 24 + 6`. A nonempty matching hash is stronger
evidence than the helper's boolean result or LAND's initialized bit.

The six new observations extend the retained 110-observation session. Private
bundle `captures/private/20261009-land-supplier-probe/rea-evidence-bundle.json`
contains 116 records, SHA-256
`4e79d83926f75d0af1a0f3bcac1afdbd293bdbc12139ef0fd62d07fdbdea91ef`.
The closed snapshot's SHA-256 is
`940f695a6c20bf5396c33996eb0b89ab9fda46e78f34698f59d4f4d580b95829`.
These are static observations, not captures of execution.

## Source and call bindings

CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` supplies
[TESFile methods/layout](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESFile.h#L55-L130),
[FORM fields](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/F/FORM.h#L5-L20),
[LAND arrays/layout](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectLAND.h#L62-L103),
and [source-file arrays](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESForm.h#L21-L33).
REA establishes the helper behavior; source declarations alone do not.

The reader call is `0x2A7A1E -> 0x2A7A70`, with LAND in RCX and boolean in
AL. The shared selected-file seek is `0x2A7C31 -> 0x1C8190`, with TESFile in
RCX and offset in EDX. ReadData calls at `0x2A7CC1`, `0x2A7D86`, `0x2A7E5F`,
`0x2A7EEF`, `0x2A7F42`, `0x2A874B`, `0x2A87F1`, and `0x2A88F5` pass file,
buffer and requested size in RCX/RDX/R8D. Retained reader/initializer assembly
Evidence IDs are `ev_d12191f88c8e7842558c7ed530f4955922712553510cff23b07d5cb8b637ad4b`
and `ev_a6d17c429e2c40b7ca8ea3563508ed110a5b3e69ded5e4428d41eaa5969a51c1`.

| Loaded code window | Size | Expected SHA-256 before hooks |
| --- | --- | --- |
| `0x2A7960` | `0xFC` | `de1bbcda937df1d52db8da5d4a14f301f483d6a93010d2e1be44a2b753b1beaf` |
| `0x2A7A70` | `0xFFF` | `d750c696f2895a43914ca80eca7ee29358db9899afc91f5b1568e7e0aa2d43ad` |
| `0x1C8190` | `0x199` | `99a0e70594f60f8db507d8bff5f5fe17eb71a3c2b269d627c72c8d38c1688a80` |
| `0x1C8640` | `0x219` | `e8186a397a6b7af0af669b777ddb846585a0b943173f9fb9b16cdd8e544a7fcf` |

## Validation and current outcome

The new validator at `tools/validate_land_supplier_v1.py` checks ordered
identity-bearing events, pairing/thread membership, copied lengths, complete
counters and failure flags. Its optional `--game-root` joins exact physical
header offsets, translated source IDs, decompressed subrecord offsets and
copied-byte hashes. Synthetic tests in `tests/test_land_supplier_v1.py` cover
both targets, malformed/missing/reordered events, false completion, code and
plugin mismatches, zero/truncated/full reads, compressed and XXXX payloads,
and incorrect record/data bindings. Those tests do not launch a game.

**Confirmed (build):** the first Windows package cross-build succeeded in a
new tree using cached container image
`sha256:ab6ea2992da8e20da5c343cb59632a5d14f1eccd685a04d5f6a0936202933522`,
Clang 18.1.3 and retained dependency libraries, with no network/downloads.
The initial completed DLL SHA-256 is
`d88fa89e9fb467c66dba310525e3cf123f81fd72920159b53235fbb27cddbe98`;
the `GrassOracle-0.3.77.zip` package SHA-256 is
`48e2da02c00099e58153d9aee499b47a56f2fc6f8e70bbab8e2f6a423c352dab`.
Fourteen synthetic tests and the registered portable CTest pass. Read-entry
file metadata binds the physical payload; metadata changes during the native
copy are refused. Neither building nor these synthetic tests establish a
native supplier.

## Initial current-host runtime transport

`tools/run_land_supplier_v1.py`, SHA-256
`15938361af2b0c6a9d76e0312c9aee8f98f45ab8fe478bc8ad47ea8e5360b392`,
stages the original executable, exact five-master order, new DLL and matching
Address Library in a fresh private directory. It pins 31 source inputs and 13
host/runtime entry components; this is not exhaustive loaded-image attestation.
The 17 supplied Skyrim BSA files are hashed read-only source links, not sealed
snapshots. This initial revision used a fresh Proton prefix, private PID/mount
namespace and virtual KWin/XWayland display. The later shared-PID revision
below supersedes its process containment. The experiment
uses an 854 by 480 display and a 30 FPS DXVK cap.

**Confirmed (inert runtime smoke):** the exact runner created its private
XWayland display, reached its window manager, refused a write through the
original source alias with `EROFS`, and exited/reaped its sandbox successfully.
No Wine or game ran in this smoke. Private result
`captures/private/land-supplier-v1-headless-smoke-20261009-g/runner-result.json`
has SHA-256 `af78bd4590da7b672ab24aca52365b8c5a2b2244d3651740637c197cd4f6511f`;
its manifest SHA-256 is
`9eef24c56cc01e18e33dea4ce33503cc7335f3b95127a20cddbf7efe7f0016e6`.
The private tmpfs must contain sticky `/tmp/.X11-unix`, consistent with
[KWin commit ab7df7c, socket checks lines 135–170](https://github.com/KDE/kwin/blob/ab7df7ccb7c6af20f4b279cd6220f7cd3d2267d7/src/xwayland/lib/xwaylandsocket.cpp#L135-L170).

The controlled INI transform removes only the exact absent
`, Skyrim - Patch.bsa` entry from a private copy, records original/derived
hashes, and requires the remaining configured archive set to equal the 17-file
allowlist. A newly present Patch archive or other archive mismatch is refused.
The shared test configuration is unchanged. Synthetic tests exercise the
actual stage/verify path and reject substituting the untransformed INI.
This does not establish Skyrim's behavior when an archive is absent.

REA process capture supervises the bounded runner; the runner separately
supplies the isolation. Its exit/cleanup result is transport evidence only.
Native success requires the probe event validator and exact source-payload
comparison described above.

### Attempt 18df-a: prefix startup failure

**Confirmed (controlled runtime):** REA Evidence
`ev_d9cc4a29446ee93498391c59498bd8d37dc5b8c4cfc6dc78f5f7d6801139d3fb`
supervised the first fresh run at
`captures/private/land-supplier-v1-18df-20261009-a/`.
Its stage manifest SHA-256 is
`e274c5de46c656790b8180d9f778cdcee64f0a1edb90b206d1da58725ae2a0b4`.
Prefix initialization hit the 90-second bound before Skyrim launched.
The Wine log reports that its native Steam client library could not be loaded,
followed by an assertion. This supplies no LAND observation.
The runner reports prefix cleanup exit zero, sandbox exit zero/reaped, zero
oracle logs and unchanged source metadata. REA reports command exit one and
verified owned-process-group cleanup; four unrelated processes whose
environment could not be read were left untouched. Process sampling is not
an exhaustive process or loaded-image trace.

The next runner revision, SHA-256
`095073146c191a42b62df9fdf21dfa99a86fd18b93c71fe82b64319f90b234c0`,
adds exact read-only source links under private `HOME/.steam/sdk32` and
`sdk64`, plus pinned x86/x64 lsteamclient bridges (15 host/runtime pins total).
It verifies the complete SDK link inventory and source hashes before launch.
Fifteen synthetic tests pass, including wrong-target links, regular-file
substitution, changed source bytes and duplicate SDK manifest records.
[GE-Proton commit 721dd76, unixlib.cpp lines 728–750](https://github.com/GloriousEggroll/proton-ge-custom/blob/721dd76896b434fe3c1328ea533e0b25b4af04d5/lsteamclient/unixlib.cpp#L728-L750)
specifies this Linux HOME-based lookup; setting the Steam installation-path
environment variable alone does not populate it. The installed x64 bridge
contains the same SDK path and error strings; its SHA-256 is
`4bfc41b0f24ba64f53720cf3afe9567548c77b9d0fe27972709f1f1b35db277f`.
This corroborates the path without claiming reproducible binary/source equality.

### Attempt 18df-b: loaded-code attestation, then Steam IPC exit

**Confirmed (controlled game runtime):** REA Evidence
`ev_ebae4c3cbf81c3c270456fba5d900773cfddea5655f816d50a9e2d81fcd1d3c2`
supervised the fresh SDK-link revision at
`captures/private/land-supplier-v1-18df-20261009-b/`.
Manifest SHA-256:
`b2aae49221df448095319a2b07a0eb5ef67a4a79e6e2f9474ec9e00225876739`.
Prefix initialization, installed-path registration and SKSE startup succeeded.
SKSE loaded GrassOracle 0.3.77, which observed the exact five masters at
`kDataLoaded` and matched all four full loaded-code windows above against the
REA-derived image. Original image path was `Z:\\tmp\\ogc\\game\\SkyrimSE.exe`.
This is a fresh original-image corroboration of those windows, not just a
comparison against older retained runtime bytes.

Immediately afterward, the Proton log records a fatal disconnected cross-thread
Steam pipe and application exit (`logs/steam-489830.log:4199-4213`). The log
SHA-256 is `a159478936404a65e0cc81212caa00928e86192abeb6d87ff54167da768573b0`.
The only probe event is the start record; no target snapshot or payload read
was observed. `GrassOracle.log` SHA-256 is
`de6a9779278bb92aad503b05a327417f2b81cd44f74e8a34388f7c6ab798a58e`.
The capture validator correctly refuses it for a missing final terminal event.
Neither a missing reader event nor the launcher exit code zero establishes
anything about LAND supplier behavior.

The runner reached its 150-second game observation bound, reported one oracle
log, unchanged source metadata, sandbox exit zero/reaped, and prefix cleanup
exit one. REA reports command exit one and verified owned-process-group cleanup;
unrelated processes with unreadable environments were left untouched. The
separate prefix cleanup code is retained rather than reported as a successful
Wine cleanup. **Unknown:** the required normal Steam IPC transport through
this private session and actual target suppliers.

**Confirmed (host/source and inert mount check):** Steam uses host POSIX
shared-memory objects beneath `/dev/shm`, which the first private `/dev`
hid. Valve's
[pressure-vessel requirements at be8ef5f, lines 139–143](https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/be8ef5fae5ce14e13c18b255a793a2be8ab03ee5/docs/pressure-vessel.md#L139-143)
require shared `/dev/shm` and shared SysV IPC. Runner revision SHA-256
`88fbcc38cf08b7bcc92adfa9a6e590c6c55e6dce5877b116f8eae6c7f93f29d0`
therefore adds exactly that writable host shared-memory bind. The manifest
explicitly records this transport exception, its mount device/inode and IPC
namespace; the inner session verifies them. Dynamically changing host IPC
contents are not sealed evidence inputs. Persistent original assets remain
read-only. In that revision HOME, prefix, display and PID namespace remained
private; the later shared-PID revision below supersedes the PID choice.

The exact new runner passed inert smoke H with the shared-memory and IPC
identities verified inside, private display working, original source alias
write refused with `EROFS`, unchanged fixture and sandbox exit zero/reaped.
Private `land-supplier-v1-headless-smoke-20261009-h/runner-result.json` SHA-256
is `5cc4495fbe636abc23dbaca50c7a6d5b92fd2c869ff0a04a444aaefa54057d1a`;
its manifest SHA-256 is
`e1b10437a50bbd9fbe31cda414c3c1c801436f6c0ec96d7b64a260a260868941`.
This is normal Steam transport, not a Steam API replacement. Runtime recovery
still requires the next actual game attempt.

### Attempt 18df-c: shared-memory transport remains insufficient

**Confirmed (controlled game runtime):** REA Evidence
`ev_e422db6377dffcf25e3b7f1d1f29c7729165f5c07bbb9a0d8972db6699edfcfd`
supervised `captures/private/land-supplier-v1-18df-20261009-c/` using the
shared-memory revision. Manifest SHA-256 is
`e68e03909e4c045a1fe0b94551a2639a144a8e68ce06007301157721f96e1da9`.
The inner session verified shared `/dev/shm` and host IPC-namespace identity.
Skyrim again loaded the probe and passed all start identities, but the same
fatal disconnected pipe occurs at Proton log line 4205. Thus the documented
shared-memory requirement alone did not resolve this profile's startup.
It must not be presented as the demonstrated complete cause or fix.

The log SHA-256 is
`27d2ea2b2127e01059ed93a889c737211269248a6f41e14409c13322a102bc84`;
the start-only `GrassOracle.log` SHA-256 is
`ee59b4b8701d7b0afaaa36007576be920c816ec3abcaf22984b9f853937ba57f`.
The runner again ended at its observation bound with unchanged source metadata,
one oracle log, sandbox exit zero/reaped and prefix cleanup exit one. REA's
owned-process-group cleanup is verified; unrelated unreadable processes were
left untouched. No target supplier or terrain read was captured. Further
normal session/PID transport investigation is required.

### Shared PID transport and descriptor-bound cleanup

**Confirmed (upstream source):** Valve's
[pressure-vessel PID option at be8ef5f, wrap.c:647–660](https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/be8ef5fae5ce14e13c18b255a793a2be8ab03ee5/pressure-vessel/wrap.c#L647-660)
warns that a private PID namespace is not expected to work. This motivates a
fresh trial; it does not by itself establish the cause of attempts B and C.
Frozen runner SHA-256
`3063e71932033a0f459402e29f09aae7367b0dc3416dc74441b7c4eeb2e4ea57`
shares host PID, SysV IPC and `/dev/shm` while retaining the private writable
case, prefix, HOME, display and read-only original assets.

Before permitting Wine, the runner verifies a dedicated transient user-service
identity, exact launcher command, InvocationID, MainPID/start time, cgroup
membership and service limits. It retains directory-relative descriptors for
that cgroup's events and kill interfaces, rechecking directory identity around
acquisition. Cleanup writes only the retained `cgroup.kill` descriptor and
waits at most ten seconds for that same cgroup to become empty or removed.
This is immediate forced kernel cleanup, not a graceful StopUnit operation;
unit-name or path reuse cannot redirect the write. The service's RuntimeMaxSec
and TimeoutStopSec are separate systemd backstops. The runner never issues
`systemctl stop` and never restarts or kills the user's Steam session.

**Confirmed (inert forced-cleanup smoke):** the exact frozen runner's smoke B
started a synthetic child in a different process group inside the owned
cgroup. The pinned kill descriptor was used (`signals_sent: true`), its retained
events state became removed, the child and cgroup disappeared, and the
supervisor was reaped. The private display was `:1`; an original source-alias
write failed with `EROFS` and the fixture remained unchanged. No game, Wine or
Proton ran. Private directory
`captures/private/land-supplier-v1-cgroup-smoke-20261009-b/` contains result
SHA-256 `7fe787b5ff1d57b4cc4960156086156eb25b2cddf0d86e6d92e6398b7c2dd646`,
manifest `96b0459d67b032943668728df63fa674b8116f0765faac6d90ca49f733e2a09c`,
ownership record `0a0dde5eae114b0875f37b559a42110bdcdb58fd46c71ff7541348c6398c78b4`
and session result
`07067f8dfcd9cab5eccd7163c8af5b835a2b9a56d53d4c5018c89a10e45ab72d`.
Independent review accepted this frozen runner; all fifteen portable validator
tests pass. REA's outer process-group sampling does not replace this service
and cgroup ownership evidence for systemd-launched descendants.

### Attempt 18df-d: transport survives; target lifecycle remains unobserved

**Confirmed (controlled original-game runtime):** REA Evidence
`ev_564d00d2b121390e0dfcb6c6cdd1499d3a07a100bce3d37aeff12239f8c5f884`
supervised the frozen shared-PID runner with the height-offset DLL below in
`captures/private/land-supplier-v1-18df-20261009-d/`. Its manifest SHA-256 is
`b4981d2384c3164f50345aa68f2c136261292f04a070d671b466848c66ff507c`.
The start identities passed again. This time the game remained alive through
the probe's own 120,021 ms budget and emitted a refused `lifecycle-timeout`
terminal. No fatal Steam pipe disconnect appears in the retained Proton log.
There were zero reader, seek or payload events and no capture failure flags.
The validator correctly refuses the capture for missing completed readers.

The prefix-specific cleanup returned zero, the authenticated cgroup became
removed/verified empty without an outer forced kill, both sandbox and
supervisor were reaped, and source metadata remained unchanged. REA command
exit zero means transport completed and observed a terminal; it does not mean
that the probe succeeded. The runner, session, oracle log and ownership record
SHA-256 values are respectively
`08c22ad1b7af58bb92afa84e0b957df533f48a788658c16f3122b0fc53a645cf`,
`17d1baaa268e3ba878f3b2773c174e8208c1489bf390f97d16969aec50752ac2`,
`a7213c4847f965a133254079c5c1859d1790af7ea50535d0fcc796800a2aa6bf`,
`055c59a8000cacbf5b0cf804f9ca4938da15a52ef6783cdbab0f31a47bfa7c1b`.
The Proton log SHA-256 is
`eebee58bdd8f5985e5405c4bc41e39c46230a8c016714f093eceefcb8d858e17`.
Private export `rea-process-attempt-d.json` contains 126 records / 1,420,101
bytes, SHA-256
`9054f88d5c2ebb0f40b55192d090a2a7eb4d13c9d107c1f83e93d0cd4b391399`.

**Inference:** shared PID transport resolves the observed immediate Steam
disconnect in this trial. **Unknown:** repeatability and which silent lifecycle
gate prevented target visitation. The next diagnostic separates task execution,
main-menu observation, exterior CELL lookup and target-layout matching without
changing supplier selection or treating a timeout as payload evidence.

### Attempt 18df-e: global CELL lookup is the observed gate

**Confirmed (controlled runtime):** terminal-only telemetry from REA Evidence
`ev_2316d4d151386f5f51fa3bc4b79988ecfe9977902af8602ec1400905d021f521`
reported 2,317 queued and executed tasks, `last_gate: lookup-null`, and a null
typed CELL candidate first observed on tick one. The main-menu gate had passed.
The probe reached 120,029 ms with no target reads. This distinguishes the
global form-map miss from a task-queue or menu stall; it does not establish
that the physical CELL is absent from the plugins or world index.

The source SHA-256 was
`b9466a34c8eda6ac1156083e64f70172de22ed647a00e6a016132f5602bde3c0`,
DLL `affcae6f19e207280742ef7d82159953fdf0c13e32a0647b960e64ec31d42bb3`
and package `35b60de85187820c41a05dc2df67221398b822de90e7eaeba6a505f13c9bf615`.
The private run directory is `land-supplier-v1-18df-20261009-e`, manifest
`96566d3c53bd8e6ecead35e691f765ceebaf5bef5c597ffdf31ad20eae0ac4b5`,
runner result `f3e1fd877e74af7fb06c2e0c32d8c4191201e8206d304febf7bf02fde284b88b`,
session result `286ba1d96fb4177904acf352dc3792854b92e7f0777eb0c13da481d39227e9ff`
and oracle log
`4891d74e55c4995144b4778b3d38eca67ebbd1668a3f9fca326588991fec84b0`.
The source metadata was unchanged, prefix cleanup returned zero, the owned
cgroup was removed/verified empty, and the supervisor was reaped. Private REA
export `rea-process-attempt-e.json` has 127 records / 1,512,620 bytes, SHA-256
`c671ffee182bfde1424c16c8686457df1751084e4cc4b3fe6a50499725d235c4`.

**Implementation for the next trial:** use the project's previously exercised
typed coordinate resolver once when the global CELL lookup is null, under
`TES::lock`, then check the returned target identity/coordinates/world before
`CenterOnCell`. The same ABI/lock sequence is pinned in
[NGIO cae68b6, GidFileCache.cpp:632–650](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/GidFileCache.cpp#L632-L650).
Address Library ID 20460 resolves to RVA `0x306A50` on the pinned runtime.
The complete PE exception-directory function window ends at `0x306CC5`
(629 bytes), SHA-256
`cd1d3acd60e6ea6fcd5dfe975e54a2772417a497edd7fe6580c45620603b03f6`.
Preflight checks both the relocation and loaded executable bytes; start and
terminal events carry a separate resolver pin. Private metadata
`cell-resolver-window.json` SHA-256 is
`7063759b99286a376b09284f0dbd1bf15c78eea958fb1d594b8353df2a366284`.
Resolving a CELL does not prove its LAND is loaded: all existing attachment,
reader/payload and stable-snapshot gates remain required.

### Preserve the loaded-height midpoint

**Confirmed (retained derived assembly):** the reader converts accumulated
height to signed integer, scales it by eight, scatters into four 17 by 17
quadrants, then stores a midpoint separately and subtracts it from each
height. See reader assembly Evidence
`ev_d12191f88c8e7842558c7ed530f4955922712553510cff23b07d5cb8b637ad4b`,
RVAs `0x2A820D`, `0x2A851C`, `0x2A858F–0x2A859B` and
`0x2A85CA–0x2A8695`, plus
[CommonLib's height-offset field](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectLAND.h#L79).
A loaded-height hash alone omits this offset. A small probe revision now
captures exact `height_offset_bits` at loaded data `+0x49C0` alongside the
unchanged array hashes. Its source SHA-256 is
`cc3d6a1c715811ed942a1c7a30446c4271b2891c5967716dceda0e211017cd2c`.
The new Windows cross-build passes; DLL SHA-256 is
`147336ba482e6447b0342ad65cd1821bf67c5a517382e1286a7371ab9123717c`
and package SHA-256 is
`221f11f2969fd6f8bc259dd5933437c9b20deed310198f22acf28c636321f70f`.
Both artifacts are retained privately under the experiment's
`build-height-offset/` directory. Attempts A through C used the earlier DLL.

**Confirmed (serialized input-domain audit):** all four disputed physical
LANDs contain exactly one VHGT with integral, exactly representable height
accumulators, and no duplicate or invalid alpha-domain entries. Each VTXT
follows a fresh ATXT. Private reproducible script
`audit_loaded_land_domains.py` SHA-256
`3418e4fc483252353d3c907e925c1f01097a2d5948a314ff31b0c18fead45cec`
and report `loaded-land-domain-audit.json` SHA-256
`7223334be952c310790289a961a1e172c2f8d7aa4657976091613d6f59e72657`
live under `captures/private/20261009-land-supplier-probe/` and pin full
master identities plus exact physical record offsets/hashes. These are input
facts, not observations of native materialization. A centered-height adapter
and native array comparison remain unverified; production reconstruction is
unchanged.

### Bounded loaded-array comparison and additional instruction evidence

**Confirmed (independent disassembly of the REA-derived image):** GNU objdump
2.47, executable SHA-256
`0305569dc1b3f1dbebdd0d3253082301fd15014148fa74ad2cd43a3c2da8cd2e`,
inspected exact byte windows in the already pinned derived image. Private
`loaded-planes-objdump-evidence.json` SHA-256
`396b1c634ed1710bedc81bfbb02459ea1cef91db0bf3b780622249736f813bce`
records tool/image identities and text/byte hashes. This is separate evidence
from the pending REA provider queries, not a newly observed runtime image.

At `0x2AD036–0x2AD049`, the initializer calls `memset` for all 6,936 alpha bytes
at loaded data `+0x1230`. The earlier `0x2ACF53–0x2ACF64` path can skip that
initialization when loaded data already exists. The thunk at `0x153CF48` maps
through IAT RVA `0x174F9F8` to `VCRUNTIME140.dll!memset`; private import report
`alpha-zero-import.json` SHA-256 is
`e2e0f32463427104ad3fd29863f4870c5f06f51094e0dea1e302931e689a1290`.

The setter at `0x2A56C0` rejects quadrant >=4, position >=289 and layer >=5.
It uses the six-byte vertex stride, multiplies positive opacity by binary32
255 (`0x437F0000` at RVA `0x1AD29A8`), truncates to integer and stores the low
byte. Nonpositive admitted opacity writes zero. The reader-tail test at
`0x2A8A1D` can invoke repair via the actual CALL at `0x2A8A25` to `0x2A5730`;
that routine rewrites alpha bytes. Canonical record syntax and a true reader
return alone cannot rule out this path.

The new portable reference therefore admits layers 0–4 and requires fresh
zero alpha, captured reader-thread MXCSR and no reader-tail repair before
comparison. The probe adds initial alpha hashing and a typed transparent
repair-call wrapper with a TLS flag; the original reader code window covers
that call. It also adds terminal-only lifecycle telemetry without changing
event pairing or the target-selection path. See
[ADR-0120](../decisions/0120-bounded-loaded-land-array-reference.md).
These changes do not establish a native array match until a completed capture
satisfies the conditions.
