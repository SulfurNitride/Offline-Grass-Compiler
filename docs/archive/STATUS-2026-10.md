# Project checkpoint

Updated: 2026-10-09. Start here when resuming; the longer research logs preserve
historical evidence and superseded checkpoints.

The [native supplier probe](experiments/land-supplier-probe-v1.md) now builds
and passes fifteen synthetic tests plus its registered CTest. The isolated
display smoke passed. A fresh REA-supervised original-game run loaded the
probe, observed the exact five masters and matched all four supplier code
windows at `kDataLoaded`, then exited on a fatal Steam IPC disconnect before
target observations. The missing terminal is correctly refused by validation.
A reviewed shared-PID runner then kept Skyrim alive through the probe's own
two-minute limit, with no Steam disconnect and successful owned-process cleanup.
That run emitted a refused lifecycle timeout with zero target reads. The next
diagnostic ran 2,317 tasks and identified a null global CELL lookup after the
menu gate. A pinned native coordinate-resolver fallback is now being exercised;
native supplier results remain pending
and no compiler publication policy has changed.

The [REA coordinate-query follow-up](research/rea-land-coordinate-query.md)
now establishes loaded-LAND boundary arithmetic, distance ties and recursive
quadrant selection. A bounded 20,663-case instruction-emulation run matches
the independent exact-binary32 reference with zero mismatches in complete
buffers, query snapshots and helper returns. The
[experiment](experiments/land-coordinate-query-emulation.md) records the scope
and identities. Actual cache state and loaded texture inputs
remain runtime questions. No production sampler was substituted.

The [REA admission/index investigation](research/rea-record-admission-and-world-index.md)
establishes Ignored-record skipping, ONAM ownership admission and WRLD OFST
coordinate lookup. An all-type 1,178,548-record stock audit binds both disputed
CELLs to exact indexed offsets, including later-DLC misses. The compiler now
preserves earlier winners when an override is Ignored and explicitly reports
unsupported TOFT control records. The complete existing Release build passes
61/61 portable tests; all five-master planning events still match apart from
timing, with two supplier conflicts among 52,183 jobs.

The [preceding LAND investigation](research/rea-land-source-selection.md)
established ordinary/inherited source paths, mutable attached-LAND metadata,
no-read success paths and the observational supplier-provenance diagnostic.
Actual native suppliers remain unobserved; publication gates are unchanged.

This builds on the [first REA pass](research/rea-skyrim-static-recovery.md),
which recovered a private static image corroborated by 29 retained runtime
ranges / 28,264 bytes, and identified texture cache/selector and save rules.
These remain static findings; the
[LAND experiment](experiments/land-source-file-selection.md) still needs
actual admission, object state, selected file/record and loaded payload.
Cache timing, patched per-leaf outcomes and native collision fidelity remain
open. Those preceding static/emulation investigations did not launch the
game; the subsequent supplier-probe runtime attempt is described above.

## Compiler publication checkpoint

Beyond the existing empty-cell refusal, the current compiler has two
additional independent default publication gates: eight
nonempty CGID jobs in worldspaces whose WRLD DATA carries `NoGrass` (18,010
project instances, 579,696 encoded bytes) and 37 zero-type CWTestHold jobs
with unresolved LTEX links (101 effective layer slots, all to absent
`skyrim.esm:000844`). Native behavior is unknown for both. All three explicit
unverified-policy opt-ins revalidate the complete existing two-master project
corpus; the five-master destination conflicts remain fail-closed. See
[ADR-0111](decisions/0111-gate-unverified-no-grass-worldspace-output.md),
[ADR-0112](decisions/0112-gate-unresolved-land-texture-output.md), and their
[NoGrass](experiments/cgid-no-grass-worldspace-publication.md) and
[missing-LTEX](experiments/cwtesthold-missing-ltex-000844.md) experiments.
An independent core audit selected an unconfounded zero-type native target:
Tamriel `(2,-9)` LAND `skyrim.esm:00A6D7` has 12 resolved effective LTEX
slots and no GNAM links. Its four-byte project assembly remains an explicit
unverified policy; the retained nonempty `(2,-14)` fixture is the native
positive control. See the
[empty-cell experiment](experiments/cgid-empty-cell-publication.md).
After the portable synthetic publication-gate regression, the Release and
sanitized suites each pass 61/61; the opt-in current-host profile passes 62/62.
A separate private test removed the winning Update.esm WhiterunWorld DATA
tag without altering source inputs. Seven associated jobs then reported
missing flags and the compiler wrote nothing, even with the then-available
two opt-ins; the later missing-LTEX opt-in does not override missing WRLD DATA.

## What works

The standalone C++20 compiler parses explicit load orders and assets, resolves
winning records, generates primary-LAND grass, and validates and publishes CGID
files. The historical strict native comparison found 7,781 packed grass
instances in target LAND `00A772`; the native writer's uninitialized
triangle-total words remain an explicit output-policy exception. A new
current-host logical-placement rerun reproduces those 7,781 instances and the
full two-master aggregate counts. A fresh current-host generation then
published 15,648 strict CGIDs totaling 438,678,257 bytes; all reopened and
re-encoded byte-for-byte, and their sorted hash manifest exactly matches the
historical project-generated corpus. A fresh comparison of the target output
with the retained native fixture found only 36 differing bytes in nine patch
`instanceAux` fields; clearing those fields makes all 250,410 bytes equal.
No native game run was repeated, and generation used the explicit unverified
empty-cell policy. See the
[grass-placement experiment](experiments/grass-placement-oracle.md).
The recorded fresh two-master project publication, before the later NoGrass
and missing-LTEX gates, took 18.75 seconds on this host. The latest
all-existing two-master resume took 22.69 seconds, and the
five-master all-opt-ins preflight reached its duplicate-destination refusal
in 16.70 seconds. These measured offline stages do not estimate the remaining
native research or total project time; their private event streams are pinned
in the [research log](RESEARCH_LOG.md).
An all-existing `--resume-identical` run reused the 15,648 private two-master
CGIDs with zero writes or revalidation errors; content and file metadata
digests were unchanged. A one-missing private-copy run reused 15,647 leaves
unchanged and published the missing 250,410-byte target exactly. Other
partial/native resume semantics remain separate.
The current-host five-master logical pass also reproduces the August 20
post-initializer checkpoint: 52,183 ready cells, 19,517,021 instances, and
the four guarded Soul Cairn counts, with identical cell rows across two runs.
See the [Soul Cairn experiment](experiments/soul-cairn-missing-vhgt-initialization.md).
Five-master CGID generation is a separate open boundary: two Tamriel CELLs
each have two winning LAND records for one output filename, and one pair has
different instance payloads. The compiler names both LANDs and refuses all
publication before creating the output directory. The publication diagnostic
also names Dawnguard.esm and Skyrim.esm as the respective suppliers. The new
ordinary planning event adds exact physical provenance without requiring
generation; its synthetic regression preserves the no-write refusal. See the
[five-master collision experiment](experiments/five-master-land-destination-collisions.md).
Conditional one-file-per-destination arithmetic gives 52,181 leaves and a
1,711-byte range between the two candidate totals; at least 45,094 of those
would be empty under the project writer. The native active LAND and empty-cell
policy remain open, so neither conditional corpus is published.
The two-master metadata audit separately found 1,353 unambiguous ordinary
exterior CELL coordinates in NGIO's grid without an authored LAND child; the
primary-LAND planner has no job for these. Runtime inheritance and CGID
behavior are still unknown. See the
[no-LAND experiment](experiments/cgid-no-land-cell-publication.md).
The five-master authored-input extension finds 20,529 such bounded unique
coordinates. Of those, 252 are parentless, 307 request parent LAND data, and
19,970 have a parent without that flag. This is a candidate census, not a
missing-file count or loaded-pointer observation.
The WRLD DATA audit finds 10,540 candidates in worlds flagged NoGrass and
10,441 flagged NoLandscape (10,425 both); neither flag is treated as a
captured native save decision.
For LAND-present child worlds whose parent flags request land data, 43 stock
jobs have same-coordinate parent project controls. Twenty-five child jobs are
nonempty; 20 differ from the parent project assembly. The current planner
keeps its authored-child result and reports the flags, while native loaded
LAND selection remains open. See the
[child-LAND experiment](experiments/cgid-child-world-land-selection.md)
and [ADR-0113](decisions/0113-keep-child-land-selection-observational.md).
All 101 unresolved effective LTEX layer slots in the stock planner are
concentrated in 37 zero-type CWTestHold LAND jobs and resolve to the same
absent FormKey `skyrim.esm:000844`. Native texture fallback and empty-leaf
behavior remain unknown. See the
[CWTestHold experiment](experiments/cwtesthold-missing-ltex-000844.md).
The latest generator gates those 37 jobs by default, independently of the
eight NoGrass jobs. The complete two-master project corpus resumes exactly
with all three explicit unverified-policy opt-ins; the five-master duplicate
destination refusal remains. See
[ADR-0112](decisions/0112-gate-unresolved-land-texture-output.md).
The project census covers all winning primary-LAND jobs. Under pinned NGIO-NG
compiled worldspace defaults, one of 15,648 two-master jobs and 460 of 52,183
five-master jobs are in skipped worlds. The current compiler does not apply
those filters. A disjoint 17,742 five-master zero-type Solstheim jobs lie
outside NGIO-NG's pinned direct `[-64,64]` task square; the remaining 33,981
five-master jobs lie in default-selected worlds and inside that square. The
compiler applies neither scheduling constraint and labels both as not applied
in NDJSON. Actual user INI settings, native neighborhood evaluation, and
per-leaf save calls are still unknown; these conditional job counts are not
missing-CGID counts. See the
[worldspace-scope experiment](experiments/ngio-worldspace-generation-scope.md)
and [ADR-0114](decisions/0114-explicit-all-land-worldspace-scope.md).
The same pinned default worldspace filter conditionally removes 28 of the
1,353 two-master in-grid no-LAND candidates and 10,458 of the 20,529
five-master candidates from direct world-task consideration. RiftenWorld
and CWTestHold native probe targets remain in default-selected worlds. See
the [no-LAND experiment](experiments/cgid-no-land-cell-publication.md).

The diagnostic collision path constructs bounded project-normalized direct-CELL
triangle scenes. Ray and capsule overlap queries can drive candidate placement
and in-memory CGID assembly. These results do not establish Skyrim/Havok scene
membership, query order, transforms, or collision-cache equivalence. Production
collision-modified cache publication remains disabled.

Shared triangle area, capsule overlap, and ray edge/endpoint decisions now use
exact integer predicates with conservative interval acceleration. This repairs
thin-triangle crossings, nonintegral capsule tangencies, ray endpoint errors,
and vertex-order-dependent triangle rejection. Published ray fractions use
exactly certified binary32 rounding; contact positions/normals and capsule
minimum-distance diagnostics remain approximate.
Exact ray endpoints retain their input positions; interior contact diagnostics
are bounded by the segment before conversion, including finite float extremes.

Independent references pass **103,846 capsule cases** and **506,560 ray policy
comparisons**, including 3,000 mixed-coordinate inputs. Fixed tests cover
provider integration and all four host rounding modes. See the
[capsule experiment](experiments/normalized-capsule-exact-distance.md) and
[ray experiment](experiments/normalized-ray-exact-classification.md) for
reproduction, costs, and remaining native-engine boundaries.
The contact-diagnostic follow-up adds 246,528 passing ray policy comparisons
across all four host rounding modes, including maximum-coordinate inputs.

A synthetic 2,048-triangle scene measures approximately 3.9 microseconds per
ray and 7.2 microseconds per capsule query through the complete provider.
These are bounded local timings, not a Skyrim workload estimate; see the
[timing experiment](experiments/normalized-collision-scene-timing.md).
A newer synthetic 1/4/16-layer fixture separates interior hits, triangle-bounds
misses, and above/outside misses. At 16 layers, median capsule cost ranges
from about 0.026 microseconds for a zero-candidate broad-phase miss to
91.318 microseconds for a 16-candidate triangle-bounds miss. These timings
cannot predict a real Skyrim scene mix or total compile time.
The retained thin coplanar crossing and exact face tangent now also pass
through one-triangle provider scenes with independently checked exact classes.
Direct filter checks indicate exact fallback for three one-candidate witnesses;
a one-ULP-below-tangent miss has zero candidates and never reaches that filter.
Five-process timing ranges are in the [timing experiment](experiments/normalized-collision-scene-timing.md).
A pinned 3,846-case fixed/mixed-coordinate corpus now also passes through
fresh one-triangle normalized scenes in all four host rounding modes, for
15,384 exact-reference provider comparisons. Each mode has 1,625 overlaps,
2,221 misses, and zero refusals or mismatches. See the
[mixed-scene experiment](experiments/normalized-mixed-scene-provider-reference.md).
A separate 770-case four-triangle/three-body corpus passes exact rational
body-set comparisons under those four modes (3,080 queries), including shared
body identity and reversed triangle winding. See the
[multi-body experiment](experiments/normalized-multi-body-scene-reference.md).
A test-only debugger trace directly counts 1,899 processed triangles and
1,175 or 1,176 exact fallbacks in those scenes, depending on host rounding.
The one-call difference does not change any verified body set. These are
synthetic path counts, not a native workload or throughput estimate.

## Current development environment

The repository moved from `/var/home/luke/...` on Fedora to `/home/luke/...`
on CachyOS. Old CMake caches and the byte-pinned runtime observer binaries are
historical artifacts. Use a new build directory when resuming.

The September 12 standalone Release build succeeds with GCC 16.2.1, Python
3.14.7, host CMake 4.4.3, Unix Makefiles, and the optional local Zydis and LZ4
installs. LZ4 is required to repeat the stock BSA collision-asset census;
without it, the CLI reports asset read failures and the scene counts are not
comparable to the earlier census.
Ninja is absent on this host, so the older Ninja-configured
`build/offline-cachyos` tree cannot rebuild. A fresh `build/offline-sep12`
tree passes **61/61 portable CTests** with `-LE pinned-host`, including the
synthetic publication-gate regression. To reproduce that build and suite:

```bash
cmake -S offline -B build/offline-sep12 -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DCMAKE_PREFIX_PATH="$PWD/build/native-zydis/x64-linux;$PWD/build/offline-vcpkg/vcpkg_installed/x64-linux"
cmake --build build/offline-sep12 --parallel 4
ctest --test-dir build/offline-sep12 -LE pinned-host \
  --output-on-failure --parallel 4 --no-tests=error
```

A separate AddressSanitizer/UndefinedBehaviorSanitizer Debug build also passed
the same **61/61 portable CTests** with leak detection and halt-on-error
enabled. Its scope is the exercised synthetic paths, not native behavior; the
[multi-body experiment](experiments/normalized-multi-body-scene-reference.md)
records the exact sanitizer command.

The September 7 initial unchanged-tree CTest run passed 51/52 tests. Its
remaining F-284B test required the former host's exact Bubblewrap identity
and dereferenced an empty command after that
authentication failed. The test now checks this prerequisite before creating
fixtures and retains a distinct portable sealed-snapshot test.
The September 7 rebuilt portable suite, including the optional Zydis checks,
passed **54/54** with `ctest -LE pinned-host`.

Build and run the portable tests:

```bash
./scripts/build-offline.sh
```

If CMake is not installed on the host, a project-local installation can be used:

```bash
python3 -m venv .cache/ogc-tooling
.cache/ogc-tooling/bin/python -m pip install cmake==3.31.6
./scripts/build-offline.sh --cmake .cache/ogc-tooling/bin/cmake
```

The script uses a fresh `build/offline-native` tree and up to four jobs. Pass
`--build-dir` to select another tree. Zydis is optional and can be supplied with
`-- -DCMAKE_PREFIX_PATH=/explicit/install/prefix`; the core compiler does not
require it. Builds and tests use synthetic fixtures and need no Skyrim data.

The September 7 configured tree previously validated the two optional Zydis
tests with this command; it cannot rebuild until Ninja is restored:

```bash
./scripts/build-offline.sh --cmake .cache/ogc-tooling/bin/cmake \
  --build-dir build/offline-cachyos \
  -- -DCMAKE_PREFIX_PATH="$PWD/build/native-zydis/x64-linux"
```

`--host-tests` explicitly includes the inert namespace test labeled
`pinned-host`. It requires the reviewed root-owned Bubblewrap bytes and reports
an unmet prerequisite on this machine; it does not repin them automatically.
The separate live user-manager transport executable is not registered in CTest.

## Latest runtime research checkpoint

F-284C (2026-09-01) proved sealed staging, descriptor transport, and synthetic
prefix cleanup through the former host's systemd user manager. It launched no
game. Real Proton/Wine lifecycle behavior and loaded-code attestation remain
unknown; the native `--launch` gate is still closed. The new host's different
Bubblewrap and systemd binaries do not inherit the former host's evidence.
The [host prerequisite audit](experiments/cachyos-runtime-prerequisite-audit.md)
records a September 12 read-only refresh: systemd updated to `261.3-1`, all
three installed public helpers match their cached package members, and the
systemd package's PKGBUILD hash matches a pinned Arch packaging commit. The
user manager reports version `261.3-1-arch`; a read-only `/proc/PID/exe`
digest/inode comparison now authenticates its executable file against the
installed executable and cached package member. The cached CachyOS
Bubblewrap package's PKGBUILD hash also matches the pinned Arch recipe after
changing only `pkgrel=1` to `pkgrel=1.1`. These findings do not establish
inert observer behavior by themselves. A distinct opt-in
`cachyos-2026-09-12` compile-time profile then passed the exact-helper
namespace test and all 61 CTests. Its synthetic live user-manager
`--transport-only` proof passed with 12 transient units collected and no
runtime launch. The default historical profile still refuses this host; the
full F-284C staging test now preflights and refuses the missing ignored
`runtime/private/f284c-source-map.json`. A read-only inventory also found
seven current Steam/Proton candidate sizes differ from the retained identities
and gamescope is uninstalled, so the map alone would not restore full staging.
See
[ADR-0109](decisions/0109-compile-time-f284b-host-helper-profiles.md).

The earlier separate Python F-284B/runner/v8 baseline ran 58 tests with six
failed assertions, all in native-entry expectations rejected by the new host
helper identity. Those tests now accept an explicit native test executable
path while retaining the historical default; the full 58-test suite passed
against the new opt-in host-profile build. The synthetic transport proof above
also ran the current user manager. Neither run started a game process or
established native loaded-code attestation.

## Current work and next evidence gates

The 2026-09-12 work added and ran correctness-gated normalized scene
workloads, a retained-predicate benchmark, and a mixed-coordinate provider
reference. Each timed class checks result totals against a per-query preflight;
rational references cover 168 selected layered-scene cases, all five predicate
witnesses, and 3,846 fixed/mixed-coordinate provider cases. The
[experiment](experiments/normalized-collision-scene-timing.md) records fixture
hashes, all measurements, counts, and reproduction. Those synthetic checks
used no proprietary assets or game runtime. This work did not stage or commit
the extensive preexisting worktree changes.

The LZ4-enabled controlled stock direct-CELL census again reports 1,336
candidate-bearing ready slices, 2,866 normalized bodies, 1,859,729 triangles,
and zero native-complete scenes. The earlier resource-limit result for one
15,172-reference cell masked existing physical attachment blockers. The
corrected refusal order reports 1,267 physical-blocked and zero
resource-limited cells; ready geometry is unchanged. The
[direct-CELL experiment](experiments/nif-collision-direct-cell-scene.md)
records the exact input hashes and before/after classification. No diagnostic
cap changed.

For collision-modified cache parity, the next research gate is native scene
membership, transforms, and collector behavior. For base-LAND publication
parity, the bounded Tamriel empty target and Riften no-LAND/child-LAND targets
need per-cell native evaluation and save-call captures. The current host's
runtime-helper identities differ from the pinned
historical environment. Cached package-byte consistency, the hash-matching
Bubblewrap recipe, and the loaded manager executable identity narrow
provenance. Exact-profile inert namespace and synthetic transport behavior now
pass; the full F-284C private staging and native Proton/Wine/loaded-code
behavior remain unverified. The native launch gate stays closed. A total
project ETA or percentage is not
defensible from the offline and synthetic timings. Track completed milestones
and the remaining evidence gates instead.

The pinned NGIO scheduler also records progress for a whole `uGrids`
neighborhood after one selected task, so a progress entry cannot establish a
per-cell writer event. [ADR-0110](decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md)
requires target-cell and save/file observations for native empty-cell and
duplicate-LAND conclusions.

## 2026-09-12 session boundary

This authorized continuation ends at **2026-09-12 19:30 America/Chicago**
(2026-09-13 00:30 UTC), as requested. The worktree remains uncommitted and
unstaged, including extensive changes that predated this continuation. No
Skyrim, Proton, or native game process was launched; private game-derived
outputs remain under ignored `captures/private/`.

The final Release, opt-in current-host, and ASan/UBSan CTest suites passed
61/61, 62/62, and 61/61. The latest two-master all-opt-ins resume reused
15,648 exact project CGIDs / 438,678,257 bytes without writes. The
five-master preflight still refused two duplicate destinations before any
write. The next native step requires the separately documented host-runtime
prerequisites, then the paired Tamriel empty/nonempty capture with actual
configuration, task/progress, cell-evaluation, save-call, and final-file
evidence. The [empty-cell experiment](experiments/cgid-empty-cell-publication.md)
and [host prerequisite audit](experiments/cachyos-runtime-prerequisite-audit.md)
give the exact controls. No total project ETA is established.

## Historical 2026-09-07 session boundary

That session's authorized continuation ended at **2026-09-07 19:30 America/Chicago**
(2026-09-08 00:30 UTC). Preserve the extensive preexisting uncommitted work.

Completed work restores the standalone build on the current host, separates
portable checks from the pinned observer prerequisite, repairs the normalized
collision arithmetic, adds independent references and synthetic benchmarks,
and records the evidence and architectural decisions. Strict arithmetic flags
propagate through the core's CMake usage requirements; focused tests also pass
with an explicitly supplied global fast-math option overridden by that policy.

This session did not stage or commit changes. The worktree already contained extensive
collision and observer work; `git status` includes that earlier work as well
as this session's changes. Local baseline snapshots, test outputs, and the
session file list are retained under ignored `.cache/session-2026-09-07/`.
The experiment documents above contain the reproducible
inputs and commands needed without relying on those local logs.

At that checkpoint, the next proposed step was varied overlap density and
poorly conditioned geometry; the September 12 workload completed the overlap
part. Native scene membership and transform evidence remains the prerequisite
for production collision-cache publication. No game or live user-manager
experiment ran in the September 7 session.

See [prioritized unknowns](UNKNOWNS.md), [compiler architecture](research/offline-core.md),
[CLI behavior](research/generator-cli.md), and [working instructions](../AGENTS.md).
