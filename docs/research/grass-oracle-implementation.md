# GrassOracle implementation

- Status: Stage-1 runtime-validated for controlled placement capture
- Version: `0.3.37`
- Target: Skyrim `1.6.1170.0` only

## Purpose

The local Steam executable's packed on-disk code cannot be used as the primary
static-analysis image. `GrassOracle` is a development-only SKSE probe that first
captures selected loaded-code regions, then instruments the candidate and commit
seams for one controlled exterior cell.

The implementation borrows only the already-proven diagnostic pattern from the
local Preloader project: validate a bounded mapped range, read it without changing
protection, and log fixed-size hexadecimal lines. It does not reuse Preloader's
engine hooks or operational modules.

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

The 2026-08-20 offline selector/catalog milestone did not modify or version
`GrassOracle`. `offline_nif_collision_asset_select` now supplies a reproducible
private-input prerequisite, but the existing oracle still installs only the
grass-placement ranges and the direct cell-load fixture described above. No
collision-loader hook or passive post-load/link-complete callback has been
proven from the pinned runtime evidence. CommonLib's collision accessors and
declared virtual load/link methods are useful type/layout references, not a
safe hook target; NGIO's AV-object helper is a query path. Therefore no
collision probe version, native launch, or loader-conversion mapping is claimed
here. The next oracle change requires an exact production loader seam and must
retain the existing bounded, read-only, hash-verified isolation protocol.
