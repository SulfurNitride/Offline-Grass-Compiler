# GrassOracle implementation

- Status: Stage-1 runtime-validated; opt-in collision-loader capture is
  repeatable but exact loaded-code bounding and link-complete native MOPP
  conversion remain blocked
- Version: `0.3.42`
- Target: Skyrim `1.6.1170.0` only

## Purpose

The local Steam executable's packed on-disk code cannot be used as the primary
static-analysis image. `GrassOracle` is a development-only SKSE probe for one
controlled exterior cell and the separate collision-loader diagnostic. The
probe itself does not write loaded code. A new runner-controlled helper can
attempt one bounded external observation without giving the plugin an output
path.

## Opt-in collision-loader mode

`GRASS_ORACLE_MODE=collision-loader` activates a separate development-only
path. It requires exactly one `GRASS_ORACLE_COLLISION_MODEL` value that is a
bounded canonical relative `meshes/*.nif` path. The mode registers only its
message listener and returns before `CaptureLoadedCode`, grass instrumentation,
or the Riverwood/cell fixture are installed. At `kDataLoaded` it invokes the
pinned `RE::BSModelDB::Demand` entry point through
`RELOCATION_ID(74040,75782)`, retains the returned root, and defers capture by
one game task. The capture walks only bounded graph data and validates exact
runtime vtables before any Havok cast. It never attaches the graph, executes
MOPP, reconstructs triangles, or performs collision queries.

`src/CollisionProbeContract.h:12-247` defines the fixed-width status, path,
array, transform/chunk, bounded MOPP, identity, semantic-digest, and JSON
contract; `src/CollisionProbeContract.cpp:445-929` implements validation,
normalization, strict parser-neutral vtable-RVA matching, bounded-prefix
termination semantics, hashing, and redacted
NDJSON serialization. `src/CollisionProbe.cpp:1-1540`
implements readability/count/cycle bounds, exact vtable/full-object-span and
module-bounded identity/RTTI checks, Demand scheduling, and link-local
diagnostics. Incomplete captures receive a
diagnostic digest but are not treated as ready conversion records. Ready
validation requires the exact native rigid-body vtable gate and every typed
link/attachment invariant. `body_user_data_null` remains diagnostic:
CommonLib's pinned `hkpWorldObject::userData` field is documented as a possible
`bhkWorldObject*` (`research/upstream/commonlibsse-ng/include/RE/H/hkpWorldObject.h:66`),
and selected runtime captures observed non-null values; `body_world_null` is
the actual attachment gate. Project-authored contract tests are in
`tests/CollisionProbeContractTests.cpp:1-368`.

The operator supplied the two private stock paths selected by the catalog
manifest; the runner does not inspect the manifest or archive contents to bind
that correspondence. Nine final6 attempts were accounted for: six valid
repetitions (three per input) were retained from fresh sequential processes
through `scripts/run-oracle-collision-isolated.sh`; one group-0 and one group-1
repeat were excluded because their diagnostic `collision_flags` differed, and
one earlier group-0 attempt failed before producing a manifest. Both valid groups
reached a stable unattached root/owner/rigid-body partial graph and reported
runtime `hkpShapeType::kMOPP`. The root vtable was reproducibly identified as
`hkScaledMoppBvTreeShape` (AE Address Library ID `240701`, module RVA
`0x19f2438`) with RTTI type `.?AVhkScaledMoppBvTreeShape@@` and seven bounded
base descriptors. The pinned checkout has no concrete scaled-shape layout, so
the mode remains `unsupported-type`; no scaled/base field cast is attempted.
This does not establish loader conversion or any Havok/triangle/query behavior.

The 0.3.40 boundary extension invokes only the inherited `hkpShape::GetContainer`
slot after exact scaled-root identity. It checks the in-module call target and
readability of the returned `hkpShapeContainer` prefix, then records its
module-relative vtable. The six fresh boundary runs reproduced container RVA
`0xEE6360`, which matches neither pinned `hkpSingleShapeContainer` nor
`hkpShapeContainer`; the probe therefore records an unmatched partial result
and does not read a child offset or any scaled/MOPP/compressed fields. The
static PE packet independently maps root vtable RVA `0x19f2438` and its 15
targets, but the on-disk target windows are packed and do not prove
constructor/destructor/size/ownership semantics. The next decisive evidence is
two independent loaded-code paths for the concrete container/scaled layout.

`GrassOracle 0.3.41` adds schema-4 loaded-code metadata without changing this
identity-only boundary. It calls `RtlLookupFunctionEntry` for each exact
in-module executable target and retains only the checked runtime-function span,
with 64-range/256-KiB-per-range/4-MiB-aggregate caps. The range bytes are
hashed in memory only: the schema's
compatibility `raw_dump_written` field is permanently `false`, and neither
plugin nor runner writes raw code. Six fresh isolated runs (three per selected private input)
produced no range: GetContainer RVA `0x0B21760` has no audited runtime-function
entry, and the returned container vtable was not retained as an in-module
identity in these runs. All records remain `unsupported-type`; no unknown
container method, child field, cast, MOPP byte, compressed mesh, triangle, or
query operation was added. The smallest next experiment is an exact loaded-code
boundary for that accessor followed by an independent constructor/destructor or
child-access path.

`GrassOracle 0.3.42` adds the exact, opt-in read-only Soul Cairn initializer
capture. It is locked to runtime `1.6.1170.0`, checks executable/readable
memory, and captures ID `18788` from RVA `0x2ACF00` through ID `18789` at
`0x2AD0E0` (`0x1E0` bytes). Only direct callees with complete audited bounds
are included: allocation ID 18802 (`0x2AEC50..0x2AEF00`), coordinate ID 18960
(`0x2B69F0..0x2B6A20`), WRLD default-height ID 20483
(`0x3077A0..0x3077F0`), and the six-byte percent-clear thunk ID 109694
(`0x153CF48..0x153CF4E`). The private Address Library source override is
canonicalized inside the ignored project runtime overlay and remains pinned by
SHA-256. The raw code is not written to the repository. ID 18788's complete
range proves four default-height planes, four packed-normal planes, four white
color planes, and four zeroed percent planes; the allocation callee proves
extents, coordinates storage, and base-height initialization. The offline
compiler applies those values only to the four exact Dawnguard Soul Cairn
record/state tuples when winning LAND/CELL/WRLD source provenance is canonical
Dawnguard and the effective WRLD DNAM/WNAM/PNAM contract is exactly
`+0.0f`/raw `0x0000003C`/resolved `Skyrim.esm:00003C`/`0x0004`;
generalization and override acceptance are not claimed.

## External loaded-window observer

`tools/capture_process_window.py` is an opt-in runner-side helper. The runner
passes the launcher's expected UID/start time immediately after spawn; the
helper binds that root identity, retains a root pidfd where available, and
revalidates it across every bounded same-user descendant/thread traversal. It
requires matching `STEAM_COMPAT_DATA_PATH` and `WINEPREFIX` values when a
prefix is supplied, verifies the canonical overlay `SkyrimSE.exe` digest plus
device/inode identity, requires one offset-zero image mapping and one wholly
contained readable/executable mapping for the `0x0B21760` target, then reads at
most 4096 bytes through read-only `/proc/<pid>/mem`. It revalidates the process
and image identities after the read. Private output is a transaction through
held no-follow directory descriptors with fixed create-new mode-0600 files,
fsync, and rollback; the plugin remains raw-output-free.
`tools/analyze_loaded_window.py` is a bounded private decoder using a positive
ordinary-instruction allowlist. It requires every reachable direct branch to
remain inside the window and reach a near return; unknown, privileged,
indirect, truncation, trap/system/far-return instructions, and fallthrough
beyond the cap fail closed. The runner escalates observer termination from
TERM to KILL after a bounded grace period before waiting.

The three `final7-0-*` attempts predate these hardening changes and remain
invalid/non-evidence. One post-hardening retry also failed closed before any
memory read, retaining only an explicit `expected one descendant image
process, found 0` diagnostic and no artifact or metadata. Consequently no
window hash, complete leaf semantics, or loaded-code range is claimed. The
smallest safe next step is runner-owned PID handoff or supervision that
preserves these descendant, prefix, and canonical-overlay gates; a global
process-name match remains prohibited.

## Metadata-only process ownership census

The runner's explicit `--diagnose-process-ownership` mode is a separate
diagnostic, mutually exclusive with `--capture-loaded-window`. The bounded
`tools/diagnose_process_ownership.py` helper verifies the held/hash-checked
overlay image, exact map device/inode and offset-zero identity, PE target
containment, both canonical Proton prefix variables, and launcher
UID/start-time/pidfd identity. It globally samples only bounded same-UID
process metadata, including every process thread's child list, and records
normalized descendant, process-group, session, cgroup, and parent-chain
relations. It writes only a transactional private `ProcessOwnership.json`; it
has no process-memory, code-byte, disassembly, cmdline, or raw-map output path.

The one post-fix isolated census run returned `no-exact-match` after 173
samples: zero exact image observations, zero exact-prefix observations, zero
candidates, and 4,157 bounded churn skips. Two earlier launches failed before
metadata due implementation parser defects and are invalid diagnostics. No
ownership relation is promoted. The smallest next experiment is a
runner-created ownership primitive or pre-launch supervisor/cgroup scope that
retains the existing image, prefix, identity, and no-memory gates.

The scanner has since been hardened with streaming `proc`/task enumeration,
limit+1 bounded reads, aggregate PID/thread/child/map/metadata/deadline budgets,
launcher/candidate identity rechecks, and consecutive-sample stability that
resets after a complete zero-match scan. Resource-capped scans are explicitly
inconclusive. Remaining byte budgets are preflighted before reads, map/child
counts are charged before parser materialization, and map matching checks its
deadline within the bounded list. The runner removes observer-ready ownership
metadata on abnormal exit until final validation, hashing, and runtime cleanup
have set final success. Thread IDs and descendant children are inserted only
after remaining tree capacity is reserved; child identities are processed
incrementally without a full temporary child set. Those changes postdate the
historical 173-sample result and do not alter it.

## Safety boundaries

- SKSE metadata admits exactly runtime `1.6.1170.0`.
- Runtime version is checked again before any target address is read.
- Targets are module-base-relative RVAs; preferred image base and ASLR placement
  are not assumed.
- Every complete range must be committed, unguarded executable memory according
  to `VirtualQuery`.
- Hook installation validates exact instruction signatures before allocating an
  8192-byte SKSE trampoline or changing a target instruction.
- Hooks are bounded to 16 entry logs, 128 candidate logs, and 64 commit logs.
- A failed signature check aborts all hook installation.
- Any validation failure aborts loading before bytes from an invalid range are read.
- Raw logs/captures remain private and must not be committed.

## Capture range

| Name | RVA | Size | Reason |
|---|---:|---:|---|
| candidate-caller-full | `0x201610` | `0xC30` | Capture Address Library ID `15372` through ID `15373` from live memory. |
| candidate-function-full | `0x203810` | `0xB40` | Capture Address Library ID `15381` through the next resolved function start, ID `15382` at `0x204350`. |
| fixture-crash-leaf | `0xD17E90` | `0xC7` | Diagnose the null `NiAVObject::Clone` prerequisite. |
| fixture-load-seam | `0x74C0D0` | `0x402` | Capture the direct cell-load function used by the fixture. |
| fixture-crash-caller | `0x5193B0` | `0x217` | Identify the scene-template load at offset `0x2040`. |
| float-to-binary16 | `0xE19360` | `0xB0` | Capture Address Library ID `76217` exactly. |
| binary16-to-float | `0xE19410` | `0x80` | Capture Address Library ID `76218` exactly. |
| land-sample-helper | `0x2A9AA0` | `0x120` | Capture Address Library ID `18756`. |
| land-sample-helper-2 | `0x2A9BC0` | `0x3D0` | Capture Address Library ID `18757`. |
| grass-param-builder | `0x2A9F90` | `0x8EE` | Capture Address Library ID `18758` through the resolved next boundary. |
| normalized-texture-sample | `0x2A5590` | `0xC0` | Capture Address Library ID `18723` through ID `18724`. |
| land-candidate-query | `0x2A9390` | `0x530` | Capture Address Library ID `18754` through ID `18755`. |
| land-surface-query | `0x2AB450` | `0xB10` | Capture Address Library ID `18772` through ID `18773`. |
| land-initializer | `0x2ACF00` | `0x1E0` | Capture Address Library ID `18788` through ID `18789`. |
| land-data-allocation | `0x2AEC50` | `0x2B0` | Capture complete Address Library ID `18802` allocation/field initialization body. |
| land-coordinate-initializer | `0x2B69F0` | `0x30` | Capture complete Address Library ID `18960` CELL-coordinate body. |
| worldspace-default-height | `0x3077A0` | `0x50` | Capture complete Address Library ID `20483` WRLD default-height body. |
| land-percent-clear | `0x153CF48` | `0x6` | Capture complete Address Library ID `109694` clear thunk through ID `109695`. |
| land-output-helpers | `0x2ADCF0` | `0x24A` | Capture Address Library IDs `18793` through `18795`, ending at ID `18796`. |
| fallback-surface-test | `0x19FFC0` | `0x140` | Capture Address Library ID `13344` through ID `13345`. |
| fallback-surface-point | `0x1A0100` | `0x140` | Capture Address Library ID `13345` through ID `13346`. |
| fallback-surface-normal | `0x1A0240` | `0x110` | Capture Address Library ID `13346` through ID `13347`. |
| random-singleton | `0x1E5190` | `0x90` | Capture Address Library ID `14774` through ID `14775`. |
| random-constructor-seed | `0xCCA270` | `0xE0` | Capture Address Library IDs `68272` through `68275`. |
| random-bounded | `0xCCA350` | `0x180` | Capture Address Library ID `68276` through ID `68277`. |

The ranges overlap no repository artifact. They are written only to the user's
SKSE log directory as `GrassOracle.log` when the plugin is explicitly installed
and launched.

## Runtime isolation protocol

For every run:

1. Use a dedicated Proton prefix.
2. Ensure the root proxy/instrumentation DLLs listed in
   [the test-installation inventory](test-installation.md) are either proven inert
   or reversibly excluded from that run.
3. Install only the built probe in `Data/SKSE/Plugins` for the test environment.
4. Copy the modlist's matching `versionlib-1-6-1170-0.bin` after verifying its
   pinned hash; CommonLibSSE initializes this database during `SKSE::Init`.
5. Record the loaded-module baseline and hash the resulting private log.
6. Remove the probe or discard the isolated test state after capture.

The automated `scripts/run-oracle-isolated.sh` harness uses a private Proton 10
prefix and symlink overlay, deploys only the probe and verified Address Library
file, supplies separate 854x480 INIs, and nests the process in Gamescope's
headless backend. It recreates the private grass-output directory on every run
and terminates only that prefix after the bounded capture finishes.

The first successful `0.1.0` capture showed that checking only a DLL's module
name cannot distinguish the omitted game-root `d3dx9_42.dll` proxy from Proton's
builtin replacement. Version `0.1.1` records full loaded-module paths instead.
Address Library IDs `15381` and `15382` resolve to RVAs `0x203810` and
`0x204350`, defining a `0xB40`-byte function extent. Version `0.2.0` captures
that complete extent in one executable-range-validated read.

Version `0.3.17` listens for the main menu, sets `bAllowLoadGrass=false`, enables
creation/generation, resolves Tamriel CELL `(4, -12)` with Address Library ID
`20460`, and invokes ID `40744` through an SKSE main-thread task. Restoring the
stock archive lists was required to initialize the scene-template prerequisite.
The active harness contains no NGIO binary or NGIO configuration.

Version `0.3.18` adds bounded pack-input and finalized-orientation hooks at RVAs
`0x203F03` and `0x2041E9`. It also captures both binary16 helper bodies. The
additional seams proved the exact mapping of all nonzero committed words and did
not change the canonical candidate/commit sequence.

Version `0.3.19` records the return address at candidate-loop entry. It located
the caller at RVA `0x201B14` inside Address Library ID `15372`, without adding an
engine call or changing placement behavior. Version `0.3.20` adds read-only
captures for IDs `18756` through `18758`. The last range contains the complete
GrassParam density-grid builder and established the threshold/scaling rules now
implemented in the offline core.

Version `0.3.21` adds only the read-only ID `18723` range used by that builder.
The capture established default-texture remainder arithmetic and left all hook
signatures and runtime behavior unchanged.

Version `0.3.22` logs the first accepted candidate's loaded LAND texture plane:
four quadrants by 289 vertices by six bytes. The read is bounded to the
CommonLib-confirmed `LoadedLandData::percents` extent at offset `0x1230` and
does not alter the LAND object. It is a one-shot diagnostic guarded by an atomic
flag.

Versions `0.3.23` and `0.3.24` add only read-only ranges for the random accessor,
constructor, seed, and bounded-draw functions. Version `0.3.28` adds a seed hook
plus straight-line post-call hooks for XY, lighting, rotation, and height draws.
The intervening `0.3.25` and `0.3.27` hook experiments are rejected as described
in the focused RNG research note; neither design remains installed.

Version `0.3.29` adds the complete ID `15372` caller as a read-only live-memory
range, replacing an unusable manual extraction from the packed on-disk image.
Version `0.3.30` extends the existing bounded loop-entry log with manager
half-extent, GRAS position range, and `iMinGrassSize`; it adds no new hook. The
default and setting-sweep results are documented in the focused candidate-grid
note.
Version `0.3.31` extends that same bounded log with manager vertex inset and the
two floats behind the existing `+0x18` patch-base pointer. It adds no hook and
confirmed the loaded caller/helper model without changing placement output.
Version `0.3.32` adds only complete read-only ranges for LAND query IDs `18754`
and `18772` and fallback wrappers `13344`-`13346`. Exact extents come from the
audited 1.6.1170 Address Library; no new runtime hook is installed.

Version `0.3.33` temporarily added a bounded post-call surface-output hook. Its
observations disproved an interpolated VNML approximation, but its run changed
the canonical placement digest, so the hook is rejected and removed. Version
`0.3.34` retains the `0.3.32` read-only ranges and the previously accepted hook
set only; isolated validation restored the established canonical digest.

Version `0.3.35` adds only the complete read-only range for LAND output helpers
IDs `18793`-`18795`. It installs no new hook. The isolated run retained the
canonical placement digest and resolved the selected VCLR output contract.

Version `0.3.36` temporarily added the 128-byte ID `18829` vector-normalizer
range. The body resolved the last-bit normal arithmetic, but the added logging
changed the canonical placement sequence. The range is rejected and removed.
Version `0.3.37` restores the `0.3.35` range/hook set and the established
canonical digest.

Temporary `0.3.43` added only read-only ranges for IDs `15382`-`15385`, the
LTEX/LAND load paths, and neighboring LAND height/color/normal wrappers. Private
run `20260817T080647Z` retained the canonical digest. Temporary `0.3.44` added
only exact ID `18774` and ID `77298` leaf ranges; private run
`20260817T080922Z` also retained it. Both temporary range sets were removed.
The rebuilt `0.3.37` run `20260817T081009Z` is the restored canonical state.

## Collision-loader boundary audit

`GrassOracle 0.3.40` adds an opt-in direct production probe. It does not install
a collision hook: after `kDataLoaded`, the probe calls the pinned
`RE::BSModelDB::Demand` relocation, retains the returned root, and defers one
game task before bounded traversal. The isolated runner now verifies the exact
audited Skyrim, source/overlay plugin, and Address Library hashes, rejects
`ready` evidence, and uses a dedicated prefix/overlay
for each process. All six captures agree on an unattached one-owner partial
graph. The native root reports runtime `hkpShapeType::kMOPP` and matches the
headerless `hkScaledMoppBvTreeShape` identity/RTTI candidate. Its inherited
container accessor returns a stable readable object at vtable RVA `0xEE6360`,
matching neither pinned container candidate, so its concrete layout is not
pinned. The runner rejects a `ready` record because no complete typed-chain
result is promoted by this experiment. No link-complete conversion or field
mapping is claimed.

CommonLib's collision accessors and declared virtual load/link methods remain
type/layout references, not a safe hook target; NGIO's AV-object helper is a
query path. The identity result narrows the next blocker to the scaled-shape
layout and immediate serialized-wrapper/post-processing link; it does not
establish either. Any next oracle change must retain the existing bounded,
read-only, hash-verified isolation protocol. No MOPP execution, triangle
reconstruction, scene attachment, or collision query is implied.
