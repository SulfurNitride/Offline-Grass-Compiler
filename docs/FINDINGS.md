# Current findings

## F-182 - Confirmed SetRotation helper static ABI audit remains blocked

**Historical note:** this finding records the initial 2026-08-25 audit, which
inspected only normalized/schema evidence and did not yet inventory the later
in-process private code-window lines. F-183 supersedes its evidence inventory
while preserving its fail-closed promotion conclusion.

**Confirmed:** the existing bounded evidence pins the verified SetRotation
direct call at RVA `0xBE65FE`, helper RVA `0xA89B70`, and helper range
`[0xA89B70,0xA89C07)` for the pinned Skyrim AE 1.6.1170 / pine04 fixture.
Reachable-flow metadata reports one bounded helper closure without external
calls or tail jumps. The schema-18 and schema-19 through-path corpora capture
all 12 matrix lanes for six and 13 finite inputs respectively and require exact
restoration.

**Confirmed conclusion:** these observations are not a complete clean-room
ABI or operation-order model. No accepted helper entry/exit runtime capture
exists; the path-local static ownership later found in F-183 was not part of
this initial audit. Named through-path candidates remain discriminating rather
than helper-attributed; and no accepted MXCSR/FTZ/DAZ, branch, normalization,
or general-domain evidence exists. The schema-20 observer is not admitted and
its synthetic relocation coverage does not supply runtime ownership evidence.

**Unknown/blocker:** ADR-0048 promotion remains refused. No standalone helper
arithmetic, collision provider, compile-plan, or CGID wiring changed. The
smallest decisive next step was a separately reviewed fixture-first observer
with accepted entry/post samples, complete GPR/XMM/MXCSR state, zero rejection
counters, and exact restoration; the later private-window correction is
recorded in F-183. No runtime experiment was run for this audit.

## F-183 - Confirmed private SetRotation windows still do not close static promotion

**Confirmed:** the three existing ignored in-process logs
(`captures/private/20260823-set-rotation-window-helper-01/GrassOracle.log`,
`captures/private/20260823-set-rotation-abi20-postsite-window/GrassOracle.log`,
and `captures/private/20260823-motion-target-private-window2/GrassOracle.log`)
contain contiguous code-window records. The helper record's first 151 bytes
hash to
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`; the
implementation record begins at the target-window `+0x20` offset and its 139
bytes hash to
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54`.
All three available implementation records agree. This corrects the initial
audit's incomplete private-evidence inventory; no new runtime was launched.

**Confirmed:** bounded x86-64 decoding covers all 151 helper bytes (40
instructions ending at the range's return) and all 139 implementation bytes
(37 instructions ending at the return). The helper has no branch or call; the
implementation has the one direct helper call at `0xBE65FE` and its post-call
instruction begins at `0xBE6603`. On this path, the implementation passes its
workspace in `RCX` and the 16-byte source in `RDX`; the helper stores three
16-byte result columns at the workspace offsets consumed by the post-call
code. The surrounding 256-byte `SetRotation` adapter window also decodes
completely (157 instructions, four direct jumps, and four returns), consistent
with the previously pinned adapter closure. The normalized SIMD/scalar
sequence and all shuffle masks are therefore known for this captured path, but
this is not yet a generalized public ABI.

**Unknown/blocker:** the helper reads three RIP-relative 16-byte operands whose
resolved RVAs are `0x193B300`, `0x193AF40`, and `0x193B310`. None of the three
private logs contains authenticated data windows for those targets, so their
values and the exact sign/constant associations are not established. The
helper does not set MXCSR; FTZ/DAZ, rounding, exception state, and the safe
domain therefore remain Unknown. External entry ownership beyond the observed
implementation-to-helper call path is also not fully proven. ADR-0048
promotion remains refused; no arithmetic candidate or production wiring was
added.

The smallest decisive static follow-up is an authenticated read-only capture
of those three aligned 16-byte constant targets, bound to the same image
identity, plus a state/entry ownership record sufficient to establish MXCSR
preconditions. Until then the private windows support identity, instruction
coverage, and path-local ownership only, not a bit-exact standalone helper.

## F-181 - Confirmed in-memory collision logical-CGID assembly preflight

The opt-in --collision-cgid-assembly-preflight mode requires the
collision-ray placement mode and its explicit typed ray inputs. It rejects
generation, publication, replacement/resume, and output-policy flags. The
mode reuses the real geometry catalog, AssembleNgioLogicalCgid, EncodeCgid,
strict decode, measure, and byte-exact re-encode paths, but retains every
cell's encoded bytes only in memory and never creates an output directory,
private manifest, or .cgid file.

**Confirmed:** a project-authored scanned plugin and NIF geometry fixture
recomputes the ready cell's collision-aware placement, binds its counters to
the earlier ray plan, assembles one type and three patches with 125 accepted
instances, measures and encodes exactly 4,148 bytes, and reports the stable
encoded-byte SHA-256
8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
Strict decode and byte-exact re-encode both pass. Repeated CLI output is
deterministic apart from elapsed timing. A known zero-type cell validates the
four-byte canonical empty encoding while explicitly retaining
native_empty_policy_established=false.

**Confirmed:** the boundary is explicit: ready output is only
project-normalized-collision-logical-cgid; native_scene_complete=false,
equivalence_established=false, publication_authorized=false, and
output_written=false remain explicit. Semantic provider non-readiness is
blocked/not-run; missing geometry, counter mismatch, codec failure, and
operational scene/resource failures are failed and return nonzero without a
terminal complete event. The bytes and SHA are project-only deterministic
diagnostic evidence, not native cache equivalence or permission to publish
collision-modified CGIDs. No runtime/game process was used.

**Confirmed repair:** assembly geometry resolution is restricted to cells whose
planned collision-ray result is `ready`. A project-owned blocked-cell fixture
with both collision and grass meshes absent completes as `blocked`/not-run,
does not emit a grass-geometry event, and does not become an operational
assembly failure.

**Unknown:** native empty-cell publication behavior and all Skyrim/NGIO/Havok
collision semantics remain unresolved.

## F-180 - Confirmed project-normalized legacy-ray placement preflight

The opt-in `--collision-ray-placement-preflight` mode requires
`--collision-scene-preflight` and three explicit typed inputs: finite bounded
ray depth, finite positive bounded ray height, and a nonzero collision-layer
mask. Duplicate, missing, malformed, nonfinite, and out-of-range values are
refused. Generation, publication, replacement/resume, cache, and private
manifest output remain incompatible.

**Confirmed:** for a ready compile-plan cell, the production path keeps the
terrain-only `CompileBaseLandCell` result as a baseline, then constructs
`NgioCollisionSceneQuery` with the same cell identity and the exact owned
normalized provider and invokes `CompileBaseLandCell` again with
`requireQuery` while the provider snapshot remains alive. The event stream
separates candidate tests from actual scene queries and reports accepted
unchanged, accepted instances, rejected, relocated, unsupported, and error
counts plus the accepted-instance delta. Non-ready scenes are blocked rather
than inferred empty; provider/query operational failures are failed outcomes
with nonzero exit and no completion event. Operational scene or reference
statuses are classified before semantic reference non-readiness, so a
resource/allocation failure cannot be downgraded to a misleading blocked
result. The summary also reports baseline accepted instances and the signed
accepted-instance delta over ready cells.

**Confirmed synthetic effect:** the project-owned scanned plugin and
in-memory NIF fixture reaches one ready cell. With explicit depth `5`, height
`7.5`, and layer mask `18446744073709551615`, the baseline has 256 accepted
instances and the normalized legacy-ray run has 256 scene queries, 125
accepted-unchanged query outcomes, 125 final accepted instances, and 131
rejected candidates (delta `-131`).
Repeated CLI output is deterministic apart from elapsed time and no CGID or
private output is created.

**Boundary:** this is only `project-normalized-legacy-ray-placement` over the
project-owned normalized provider. It is not native Skyrim, Havok, or NGIO
equivalence and does not establish texture, capsule/phantom, cliff,
neighborhood, primitive, MOPP, filter, attachment, or RNAM semantics. Both
native/equivalence fields remain false; collision-modified CGID publication
is prohibited. No runtime/game process was used.

## F-179 - Confirmed owned normalized collision provider bridge

The production `--collision-scene-preflight` path now constructs each ready
cell through a factory-only move-only snapshot. The snapshot owns the exact
bounded transformed `NifCollisionCellSceneResult` and a
`NormalizedCollisionSceneProvider` built from that scene; no independently
forgeable geometry, body table, or provider can be joined after construction.
The builder requires provider readiness, one matching identity, matching
body/triangle counts, and the configured bounded query workspace. Any provider
failure returns no snapshot and maps to an explicit invalid, resource, or
allocation preflight result. The existing counter-only API projects the same
construction path and therefore cannot silently diverge.

**Confirmed:** project-authored scanned-plugin/in-memory-NIF tests pass
`CheckScene` and a deterministic `QueryRay` hit with the expected stable body
and triangle association; repeated queries copy and compare borrowed hit
scalars before the next operation. A known empty scene returns provider-ready
no-hit evidence. CLI events expose provider readiness, scene count, and query
workspace, and repeated integration output remains deterministic apart from
elapsed time. Ready output is labeled only
`project-normalized-direct-slice-provider` and retains
`native_scene_complete=false`.

**Boundary:** this provider is project-normalized ray-only diagnostic data. It
does not establish RNAM/large-reference membership, native body attachment,
primitive/filter/neighborhood semantics, MOPP/Havok execution, collector
ordering, query equivalence, or permission to publish collision-modified
CGIDs. Those remain **Unknown**.

## F-178 - Confirmed current-schema Fixture A fail-closed checkpoint

The bounded attempt sequence comprised two actual launches and two prelaunch
failures: `live01` was an actual stale-schema launch rejected by current
validation; `live02` and `live03` failed before live runtime evidence, with
their exact causes not retained in durable artifacts; `live04` was the only
current-schema launch. It reached all gates through native admission and
bounded root rendezvous.
The accepted `admission.jsonl` is schema 3 with
`native_module_relation=main-module-selected-proton-mapped-image-attested`,
the exact selected-Proton profile identifier/digest,
`native_mapped_image_status=0x00000000`, executable size 37,157,144 bytes, the
expected eight-plugin order, and the three allowlisted Fixture A cells. This
is **Confirmed** selected-Proton mapped-image and admission evidence only.

The bounded root-trigger artifact then reported
`status=refused-empty-argument` with `empty_argument_classification=suffix-empty`.
The runner therefore created no release ACK and did not read native graph or
process-memory data. The private capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04`; its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`.
No Fixture B attempt was authorized after this A blocker, so WRLD/RNAM merge,
attachment, filtering, ordering, and generation behavior remain **Unknown**.

The first live invocation used an ignored stale schema-2/path-only
`build/GrassOracle.dll` and was rejected by the current validator. The runner
was repaired to use the pinned Windows Release schema-3 artifact by default,
authenticate its reviewed SHA-256 from a held bounded descriptor before
private setup, and treat marker checks only as compatibility diagnostics. A
source override requires an explicit reviewed lowercase SHA-256; later staged
copy/native checks remain mandatory and pathname-to-exec retains its TOCTOU
residual. The final run had no tagged unit or exact process-name survivor;
its fresh ignored runtime root remains retained under the failure-evidence
policy. The standalone compiler remains Skyrim/Wine/Proton-independent.

The reviewed plugin digest remains authoritative through every later source
recheck and direct staged-overlay hash only. The override environment is
forwarded solely for the runner's repeated host attestation; native code does
not consume it as self-module identity. The staged overlay is rechecked
against the reviewed digest immediately before each bounded Proton-use
boundary and actual gamescope launch. A replacement during source-to-overlay
staging is refused before Proton/Skyrim launch; this is a replacement-
detection property, not an atomic or immutable-copy claim. The pathname-to-
exec and concurrent-write residuals remain.

## F-177 - Confirmed collision preflight snapshot and outcome binding

`BuildCollisionScenePreflight` now accepts only an ordered list of opaque
`ScannedPluginSnapshot` references. Each successful snapshot factory owns the
plugin bytes, scanned `PluginIndex`, decoded header, and private SHA-256; its
public API exposes only const accessors. Failed scan/header decode produces no
snapshot. The preflight derives headers, resolver, and winners internally
before any collision decode, so callers cannot provide independently mutable
bytes/indexes/winners/resolver.

**Confirmed:** collision mode emits the existing ordered `asset-source` events
after mode start and before prerequisites. Semantic cell non-readiness remains
a completed diagnostic, while invalid input, resource-limit, and allocation
outcomes produce a failed summary/outcome, omit collision completion, and
return nonzero. A project-owned grouped plugin and NIF reach a ready
`project-normalized-direct-slice` through the production preflight and actual
CLI event stream; repeated runs are deterministic apart from elapsed time,
and no CGID/private output is created.

This historical 2026-08-24 finding established the counter-only direct-slice
bridge. Current F-179 supersedes/extends it with an owned normalized provider
and query-ready cell lifetime.

**Confirmed:** same-length payload mutation cannot affect an existing snapshot;
a newly created mutated snapshot has its own digest/index, and reordering
snapshot references is the only supported load-order operation. Lower-level
manual `PluginIndex` APIs remain available for their existing non-preflight
tests, but they cannot enter this production boundary.

**Boundary:** the ready slice remains `native_scene_complete=false`; blocker
masks, native membership, shape/filter semantics, neighborhood scope,
primitive/MOPP behavior, and query equivalence remain unresolved. The
snapshot digest is an input-binding identity, not a file provenance or
content-accuracy claim.

## F-176 - Confirmed compile-plan normalized collision-scene preflight bridge

`offline_compile_plan --collision-scene-preflight` now binds the actual
compile-plan jobs to one reusable collision prerequisite context built from
the same ordered plugin/load-order snapshot. The context reuses the existing
physical-reference index, explicit asset selector/catalog, collision authoring
inventory, owner-space attachment index, and transactional one-cell direct
scene builder; it does not create a second collision model or retain
transformed world-space triangles corpus-wide.

**Confirmed:** the mode requires explicit asset sources, implies base-LAND
planning, rejects CGID generation and publication-only flags, and writes no
cache or private manifest. Per-cell and summary NDJSON carry deterministic
status, error, reference status, counters, unresolved physical blocker mask,
triangle/body/retained-byte counts, and `native_scene_complete=false`. Ready
cells are labeled only `project-normalized-direct-slice`; unavailable,
unsupported, resource, and allocation cells cannot appear ready.

**Boundary:** this is an offline preflight checkpoint. It does not clear
large-reference/RNAM membership, missing shapes, primitive conversion,
serialized filter interpretation, neighborhood scope, MOPP execution, or
query equivalence, and it cannot publish collision-modified CGIDs. Native
scene completeness and accurate collision-filtered generation remain
**Unknown**. No Skyrim, game, private asset, or runtime input was used.

## F-175 - Confirmed static selected-Proton schema-3 mapped-image contract

The developer-only large-reference path now has a schema-3 contract for
admission, refusal, rendezvous, release ACK, root-trigger, runner extraction,
and census. Success carries
`main-module-selected-proton-mapped-image-attested`, the exact selected-Proton
profile identifier/digest, and `native_mapped_image_status=0x00000000`.
Native source checks `MEM_IMAGE`, mapped-filename path evidence, and the exact
zero status from dynamically resolved `NtAreMappedFilesTheSame` against a
read-only `SEC_IMAGE` view made from the held current-file handle. Any missing,
different, or cleanup-failing condition refuses. After the mapped comparison,
the same held handle is completely rehashed and its identity, final path, and
expected size are rechecked before success. `FILE_SHARE_WRITE` remains for
selected-Proton compatibility, so this is not an atomic concurrent-write
claim.

**Confirmed:** the host gate independently canonicalizes, rejects symlinks,
hashes bounded held descriptors, rechecks device/inode/mode/size and pathname
identity, and retains those descriptors through the wrapped Proton exec. The
wrapper re-attests immediately before every Proton use; the final path-based
exec retains a documented residual TOCTOU window and is not immutable loaded-
runtime provenance. An environment token alone is not runtime proof. Static
validators reject schema 1/2, duplicates, wrong profile/status/relation, and
false success, while retaining `linux-image-provenance-not-established` and
`windows_linux_pid_equivalence=not-established`.

**Confirmed boundary at the static checkpoint:** this section predates the
separately authorized live checkpoint in F-178. The existing synthetic
selected-Proton artifact predates this contract hardening; its exact mapping
observations and hashes remain bounded evidence without a retroactive
containment claim. F-178 reached admission but refused before release/ACK, so
no merge conclusion follows. See [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md)
and [the experiment](experiments/large-reference-selected-proton-mapped-image-schema3.md).

## F-174 - Confirmed selected-Proton mapped-image identity diagnostic

The project-owned synthetic PE experiment is **Confirmed** for the exact
selected Proton 10.0 inputs recorded in `docs/build-report.md`. After the A
child retained an original-file `SEC_IMAGE` view, the host replaced the same
pathname with byte-distinct B and the child recorded current-file/hash/marker,
`MEM_IMAGE`, mapped-filename path evidence, and dynamically resolved
`NtAreMappedFilesTheSame` statuses. The positive module/A control returned
`0x00000000`; module/B and A/B returned `0xc00000d4`, both classified
`different`.

This is a diagnostic-only Wine/Proton capability result. It is not native
Windows portability, a documented Win32/PSAPI loaded-image identity relation,
full file-content equality, Windows file-object identity, Linux executable
provenance, Windows/Linux PID equivalence, or a native/product relation. It
does not replace the current schema-3 contract in F-175.
The private validator rejects duplicate keys, raw paths, wrong hashes/markers,
wrong controls/statuses, namespace replacement, malformed output, and
boolean-as-integer values. The next integration milestone, if desired, must
remain separately Proton-scoped and must not alter the standalone compiler.

**Post-run hardening boundary:** the strict primary/sidecar validator,
observation-size cross-binding, no-global-argv runner policy, canonical outer
input rejection, transactional image cleanup, and truthful deletion ordering
were repaired after the run. The recorded artifact predates those repairs;
its exact mapping observations and hashes remain bounded evidence, but the
repairs do not justify a retroactive claim about final-run containment.

## F-173 - Confirmed historical schema-2 native main-module path attestation

**Historical/superseded:** the schema-2 native large-reference prerequisite
attested the current file at the
path reported for the process main module by exact held-file path, positive
size, and streamed SHA-256 against runner expectations. The runner's expected
staged Windows path and decimal size are process-environment-only inputs
derived from path/stat/hash rechecks of the overlay; no raw path is emitted in
current records.

That historical path/current-file relation did not bind the already loaded
image's backing object or content if the reported pathname was replaced after
process load. That relationship was **Unknown** under schema 2. Current
schema-3 records use the separate selected-Proton mapped-image capability in
[F-175](#f-175---confirmed-static-selected-proton-schema-3-mapped-image-contract)
and [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).

**Historical/superseded:** the earlier schema-2 admission/rendezvous/ACK
wording required the reported-path relation. Current records use schema 3 and
the selected-Proton mapped-image relation described in F-175. Native failure is an explicit refusal and cannot create a root hold,
release, or ACK. Schema-1 private records remain historical and are rejected
by current validators. Root-trigger identity now carries the same native
relation and size through held rendezvous extraction.

**Confirmed historical boundary:** that former relation established only
equality to the runner's expected path/size/hash bytes through the native file
handle opened from the reported path. It did not establish loaded-image
backing identity, Linux inode/file-map provenance, or Windows/Linux PID
equivalence; the artifact retains
`executable_provenance=linux-image-provenance-not-established`.

**Unknown:** native portability, full content equality, Linux image
provenance, and any live Skyrim process mapping relationship remain
unobserved. Static tests do not authorize a live A/B run.

## F-172 - Confirmed synthetic root-trigger identity binding

The strict empty-argument parser remains unchanged and fail-closed. Synthetic
held-cgroup fixtures now produce a separate schema-2
`RootTriggerIdentity.json` only for the member whose stable readable maps
contain the complete `0x90` root range. The record binds the canonical member
ordinal/PID/starttime/UID to the exact cgroup snapshot and event hashes after
two byte-identical maps reads and full member/cgroup revalidation.

**Confirmed:** the artifact and sidecar are descriptor-attested, private,
exclusive, and validator-rejected on wrong/duplicate trigger identity, map or
identity races, malformed metadata, namespace replacement, partial writes,
missing or overclaimed native relation, or overclaimed Linux provenance. It records only
bounded structural/enumerated facts; no raw argv, environment, paths, memory,
or module hash is present. The runner requires both shape and trigger
validators before returning its existing status 3 and still prohibits release
and ACK. The root-trigger validator itself independently validates and
cross-binds both primary artifacts and both sidecars, including final
namespace identity. The `expected-fields` environment enum covers only allowlisted
nonce/case/worldspace/hash/release values and is not a full-environment claim.

**Inference:** this identifies the root-trigger member under synthetic proc
fixtures and carries the separately attested native relation, but remains
Linux correlation rather than Linux executable provenance. No live Fixture A/B
run is justified by this static slice; native ownership, Windows/Linux PID
equivalence, and staged-image mapping remain **Unknown**.

## F-171 - Confirmed one live structural Fixture A refusal artifact

Exactly one post-static direct-child Fixture A run reached the new diagnostic
path. The unchanged admission and held root event validated, then the census
refused the existing empty-argument shape. The private
`RootCmdlineShapeRefusal.json` is schema 1, mode `0600`, 9,848 bytes, and
SHA-256 `9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`.
It binds Fixture A/worldspace `05000800`, cgroup device/inode `30/168790`, and
18 canonical members. Eleven member ordinals (5, 7-16) have sorted bounded
empty-index sets, each a contiguous suffix; seven do not. All argv0 relations
are `other`, with none `exact-staged-path`.

**Confirmed:** no root census acceptance, nonce release, ACK, graph read, or
Fixture B run occurred. The transient unit and held cgroup disappeared and no
matching process survived. The runtime root was retained under the existing
failure-diagnostic policy. The artifact remains private and non-promoting.

**Inference:** this one run shows the structural refusal can be safely
identified under the live cgroup, but does not explain launcher provenance or
authorize parser relaxation. Native root ownership, merge behavior, and graph
applicability remain **Unknown**.

## F-170 - Confirmed diagnostic-only cmdline-shape refusal boundary

The strict Linux census parser continues to refuse an empty `/proc/<pid>/cmdline`
element. A separate descriptor-attested `RootCmdlineShapeRefusal.json` is now
written only when that exact parser refusal is reached. The schema is bound to
the current rendezvous nonce, case/worldspace, executable/address-library/
target-input hashes, held cgroup device/inode, and complete canonical member
inventory. Per-member data is restricted to ordinal, private PID/starttime/UID,
bounded total cmdline byte length, argument count, sorted empty indices, and
`exact-staged-path`/`other`/`unavailable` argv0 relation.

**Confirmed:** synthetic tests cover empty index 0/interior/trailing, no-empty
members, host/Windows staged argv0 relation, unavailable/other relation,
malformed/oversized/not-NUL/invalid-UTF-8 input, deadline and identity races,
membership/UID/starttime changes, exclusive/symlink/mode output failures,
duplicate/forbidden schema fields, no raw argv/path/hash/environment
serialization, external validator namespace binding, retained partial-write and
replacement residue, and release/ACK absence. Artifact creation failure remains
a hard refusal. Incomplete artifact/sidecar residue is never promoted, and the
writer performs no non-atomic rollback unlink. Runner validation reports only
bounded `stage=cmdline-shape` and `reason=empty-argument`; it never creates
nonce release or ACK files.

**Inference:** the artifact can explain which held-cgroup member positions
caused the current refusal, but it cannot establish executable provenance,
native root ownership, merge behavior, or acceptance. The artifact is private,
ignored, diagnostic-only, and non-promoting. The one controlled Fixture A live
diagnostic is recorded in F-171; Fixture B remains **Unknown** and prohibited.

## F-169 - Confirmed bounded dedicated-prefix bootstrap; Fixture A remains gated

**Status:** The diagnostic boundary, fail-closed refusal wiring, and one live
successful final-repair harmless bootstrap are **Confirmed**. Fixture A root
ownership remains **Unknown**.

The prior large-reference runner suppressed tagged-helper output and exposed
neither its exact exit status nor its identity/timeout result. The latest
retained root nevertheless proves that Proton had created a complete fresh
prefix before the pre-registry failure. The new lifecycle path holds runtime
and capture directory descriptors, creates exclusive output files under the
fresh runtime, caps both streams in a separate pipe wrapper, and writes one
exclusive 0600 `PrefixInitialization.json` containing only bounded output and
allowlisted status fields. The runner refuses nonzero exit, timeout, identity
failure, oversized output, malformed/missing artifact, and artifact-preserve
failure; exact-prefix cleanup and no-survivor proof remain authoritative.

The first controlled harmless probe caught an implementation defect in the
instrumentation itself: `ulimit -f 16` was inherited by Proton and caused
`OSError: [Errno 27] File too large` while copying the prefix. It was removed
and replaced with bounded output pipes. Two corrected probes created full
prefixes and recorded Proton status `0`, but rejected the tracked helper's
identity before the final `exec`-replacement repair could be exercised live.
All three transient units were collected and no Wine process survived. No
runner-installed Skyrim installed-path / `reg.exe` registry stage, Skyrim,
Gamescope, SKSE, modlist, or Fixture B operation was performed. “No registry
setup” here is limited to that runner stage; Proton prefix initialization did
create normal Wine hives (`system.reg`, `user.reg`, and `userdef.reg`).

**Confirmed live result:** Exactly one fresh probe was run after the final
`exec` repair under unit
`ogc-large-ref-merge-20260824T221053Z-1708499-20247.service`. Its private
capture/runtime leaves are
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
`runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`.
The current writer accepted the mode-`0600` 847-byte artifact with SHA-256
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116` and
`outcome=success`, `helper_status=0`, `timed_out=false`,
`identity=verified`. The fresh prefix stayed below its authenticated runtime
root and contained normal Wine hives. The unit ended
`not-found/inactive/dead`, its cgroup was absent, and no matching process
survived. This proves the harmless developer probe only; it does not promote
the runner-installed registry stage, Skyrim, or a production dependency.

**Historical/superseded pre-artifact checkpoint:** The one gated Fixture A run
then reached a strictly validated admission and root event but exited 1 because
the bounded census refused `proc cmdline contains an empty argument`. No root
census acceptance, native release ACK, or Fixture B run exists. Its earlier
“smallest next step” was a bounded static/synthetic diagnosis of that parser /
runtime shape; that diagnosis and one completed structural Fixture A run are
now recorded in F-170/F-171. No blind live retry is authorized.

**Confirmed static diagnosis:** A synthetic `<staged-path>\0\0` proc command
line reproduces the same fail-closed parser refusal. Whether that empty
argument is an expected runtime launcher shape or an unexpected input remains
**Unknown**; no acceptance weakening or live retry follows from this test.

Evidence: `scripts/observer-process-lifecycle.sh:766-958`,
`scripts/run-oracle-large-ref-merge-isolated.sh:208-219,362-388`,
`tools/run_bounded_helper.py:1-144`,
`tools/write_large_ref_prefix_initialization.py:1-348`, and
`tests/test_prefix_initialization_diagnostic.py:1-463`. The offline compiler
and CLI retain no Wine/Proton/Skyrim dependency.

## F-168 - Confirmed bounded large-reference root identity boundary

**Status:** The nonce/event contract and synthetic Linux identity census are
**Confirmed**; live Fixture A/B process ownership remains **Unknown**.

The unchanged schema-1 `large-ref-merge-admission` event still blocks with
`map-stability-unproven`. Only after its complete `0x90` readability check may
the fixture path emit schema-1 `large-ref-root-rendezvous`, carrying a
cryptographically random operation nonce, fixed-width root address,
`VirtualQuery` region facts, Windows PID, and exact fixture/hash identity.
The event explicitly labels Linux PID binding as `not-established` and has no
map content, ready state, generation, freeze, or memory-read result.

The Linux census is descriptor-attested and bounded. It inventories every
unique PID in the held cgroup, rechecks cgroup identity/membership, UID,
starttime, and proc maps, and accepts exactly one process with a readable map
containing the root plus nonce-correlated launch metadata from `cmdline`,
`comm`, `cwd`, and nonce/mode/case/worldspace/hash/release environment. These
fields are self-reported correlation under the trusted cgroup, not immutable
executable authentication. The staged image hash/device/inode is retained
separately. Controlled Wine runs showed no staged image mapping in
`/proc/<pid>/maps`, so artifacts say `staged_image_mapping=not-observed` and
`executable_provenance=not-established`; this is not silently approximated.
It refuses zero/multiple candidates, malformed/oversized/racing inputs,
foreign UID, PID reuse, replacement/symlink/path ambiguity, duplicate or
forbidden events, and nonce/root/hash mismatches. Private artifacts are
exclusive mode `0600` below mode `0700` roots and contain normalized identity,
not game bytes.

The native hold has a separate strict `large-ref-root-release-ack` event. The
runner establishes one monotonic deadline before hashing/census, checks it
around bounded reads and artifact/release writes, and accepts success only
after one nonce/root/case/hash-bound acknowledgement with
`bounded_hold_release_accepted=true`. A late or missing ACK is refusal.

Evidence: `tools/large_ref_root_census.py`,
`tests/test_large_ref_root_census.py`, and
`src/LargeReferenceRuntimeCapture.cpp`; the runner integration is in
`scripts/run-oracle-large-ref-merge-isolated.sh`. The dedicated census is
oracle-validation infrastructure only; offline core and production CLI paths
remain cross-platform and free of Wine/Proton/Skyrim requirements.

**Historical/superseded bounded live failure:** After the one successful harmless prefix
gate, exactly one controlled Fixture A run used capture
`captures/private/evidence-controlled-a-20260824T221053Z` and runtime root
`runtime/private/large-ref-merge-20260824T221457Z-1710500` under unit
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service`. The current
admission validator accepted the blocked `map-stability-unproven` event and
the current census validator accepted the exclusive held root event, but the
bounded census refused `proc cmdline contains an empty argument`. Therefore no
`RootRendezvous.json`, `RootReleaseAck.json`, or nonce-bound release exists;
the unit ended `not-found/inactive/dead`, its cgroup was absent, and the
matching process inventory was empty. Fixture A is not accepted and Fixture B
was not started. No live retry was authorized without a new bounded diagnosis;
the later completed structural refusal diagnostic is recorded in F-170/F-171.

**Confirmed:** early controlled A attempts exposed a malformed native event
serialization defect, which was fixed and rebuilt; subsequent attempts
reached the held event but encountered Wine helper proc churn, valid deleted
map paths, no exact staged-image map, and final prefix registry/cleanup
failures. The one post-repair `evidence-a-root-rendezvous-20260824` run
exited before registry/Skyrim logs; its systemd unit then waited only on
`winedevice.exe` until bounded SIGABRT/SIGKILL collection. No census artifact
was accepted, no Fixture B run was started, and no live ownership evidence is
claimed. The later lead-controlled A attempt
`captures/private/evidence-a-root-rendezvous-20260824-lead1` exited before
registry/Skyrim/capture artifacts; runtime root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` ended after one
bounded SIGABRT/SIGKILL `winedevice.exe` collection, with an absent/empty final
unit and no survivor. With final12 and the earlier post-repair A attempt, this
is the third consecutive post-repair setup/lifecycle failure. Retries are
stopped and B remains gated.

**Unknown:** whether the nonce-correlated launch metadata remains stable long
 enough for a future accepted run, whether the root remains allocator-live/coherent, whether
any Linux PID can be equated to the Windows PID, and whether a future
synchronized graph operation could safely use this identity. No process memory
was read and no live map was traversed.

## F-167 - Confirmed dynamic graph discovery and raw replay boundary

**Status:** Dynamic discovery, bounded replay, semantic-validator feed, and
same-UID freeze/recovery are **Confirmed** for the project-owned synthetic
fixture. Live Skyrim/Wine graph capture and engine semantics remain
**Unknown**.

Schema-2 rendezvous now contains no child section manifest. Under one proven
freeze, `tools/rnam_graph_snapshot.py` reads root `0x90`, derives and validates
all three pinned `BSTHashMap` headers and their common sentinel, reads exact
entry arrays, validates physical occupancy/chains, then reads each array's
four-byte count and exact payload. Read budgets include prefixes and payloads;
pointer ranges are canonical, aligned, bounded, unique, and non-overlapping.

The exact discovered bytes are retained in exclusive private no-follow
`graph-snapshot.bin`. Result/artifact records bind its device/inode/size/hash
and each remote/local section descriptor. Acceptance reopens/re-stats/
re-hashes raw bytes, verifies descriptor offsets/hashes/ranges, re-decodes the
image, and reruns `summarize_large_ref_runtime_capture.py`; tampered,
truncated, appended, replaced, or symlink raw/control files refuse. Physical
iterator order remains separate from sorted semantic content; order-A/B have
different raw iteration digests and equal content-only canonical digest.

The graph harness rejects an existing regular, symlink, or replacement-shaped
`graph-harness.json` before invoking `systemd_run`. After cleanup it publishes
that report exactly once, then reopens/re-stats/re-hashes it and validates the
operation nonce/identity, nested result/recovery/accepted payload, exact final
unit states, and cleanup errors. Direct tests invoke the production graph
recovery entry point for authenticated success, already-thawed, refusal,
mutation, and post-thaw failure paths. Fresh final17 roots supersede final12,
final13, final14, final15, and final16; focused coverage is 41/41 and full discovery is 260 collected
(259 passed, one opt-in skip).

The CommonLib layout evidence is pinned to commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`.
Padding-zero and exact array framing are synthetic assumptions that fail
closed. Schema-1 recovery remains isolated and unchanged; no production C++
map gate or `map-stability-unproven` admission changed.

## F-166 - Confirmed synthetic BGSLargeRefData multi-range graph snapshot

> Superseded by F-167's dynamic discovery/raw replay evidence; retained for
> historical checkpoint context.

**Status:** Synthetic layout, bounded decoder, semantic-validator feed, and
same-UID freeze/recovery harness are **Confirmed**; live Skyrim/Wine graph
capture and engine semantics remain **Inference/Unknown**.

`tools/rnam_graph_snapshot.py` implements a separate schema-2 diagnostic
transport. Its project-owned fixture allocates a non-contiguous root, sentinel,
three chained entry arrays, and six count-prefixed FormID arrays. The pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` establishes
the relevant declarations at `include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`: `CellID` bytes, root/map
sizes and offsets, entry occupancy (`next != nullptr`), physical iterator
order, CRC home bucket, allocator entry pointer, and sentinel bytes.

One authenticated freezer window reads all sections with 64-KiB primitive
chunks and bounded aggregate/map/entry/FormID/JSON budgets. Identity,
membership, and frozen-state checks run before and between section reads and
immediately before thaw. `graph-artifact.json`, `graph-semantic.jsonl`, and
`graph-accepted.json` are exclusive, no-follow, private records binding the
operation nonce/PID/starttime/UID/cgroup, root, each remote section/local
offset/size/hash, aggregate hash, semantic hashes, and thaw/recovery receipt.
The artifact also records a content-only canonical hash, so order-A/B fixtures
have equivalent canonical content and distinct raw iteration; the validator's
canonical view retains iteration markers as provenance, and the existing
`summarize_large_ref_runtime_capture.py` validator accepts both.

Malformed capacities, free/good/occupied mismatch, pointer null/overflow/
misalignment/noncanonical/alias/overlap, bad sentinel/next pointers, chains,
cycles, array truncation/oversize, unreadable sections, and aggregate limits
refuse before acceptance. This does not prove native map allocation contents,
merge/filter/winner policy, attachment timing, collision membership, CGID,
generation, or production readiness. `src/LargeReferenceRuntimeCapture.cpp`
and `largeReferenceMergeUnknown` remain unchanged.

## F-165 - Confirmed kernel-freeze immutable snapshot transport fixture

**Status:** A project-owned dummy process, exact transient target unit, and
sibling transient reader provide **Confirmed** harmless transport evidence.
`tools/rnam_freeze_snapshot.py:1-1190` allocates a fixed 49-byte sentinel and
publishes only nonce/PID/starttime/executable+fixture identity, address,
length, and hash through a descriptor-attested private rendezvous. The helper
authenticates the allowlisted unit, exact user-systemd cgroup path/device/inode,
membership, UID, PID/starttime, executable/script, and bounded range before
`process_vm_readv`; freezer evidence is `cgroup.freeze=1` plus
`cgroup.events frozen=1`, not command completion alone.

The decisive fresh success root
`captures/private/rnam-freeze-final4-success-65U6Dh` froze target unit
`ogc-rnam-freeze-target-20260824T165625Z-419738.service`, PID
`1419744`/starttime `17183999`, cgroup device/inode `30/97978`, read 49 bytes
with SHA-256
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`, and
attested snapshot device/inode/size `54/49946360/49` before thaw/resume.
The fresh declared-failure root
`captures/private/rnam-freeze-final4-declared-failure-TipTPI` proves helper
`finally` thaw. The fresh forced-kill root
`captures/private/rnam-freeze-final4-forced-kill-rRhF5R` proves actual
manager-owned `ExecStopPost` recovery after reader SIGKILL, including recovery
device/inode `54/49946378`, retained lease device/inode `54/49946377`, and thaw
`0/0/1`. The fresh
pre-frozen root `captures/private/rnam-freeze-final4-pre-frozen-cHNY17`
proves helper refusal without a lease and preserves the freeze until
harness-owned cleanup. Each final scenario reports both exact units
`not-found/inactive/dead` with empty membership; no fixture process survived.

The implementation uses no `systemctl freeze/thaw`: the lease is fsynced before
the first descriptor-relative freezer write, and recovery reopens and
reattests the exact cgroup object. Focused tests cover malformed/duplicate/
trailing protocols, work/control symlink and existing-name boundaries,
replacement-preserving output errors, identity/range/PID/UID/executable
failures, unreadable/partial reads, strict snapshot/recovery acceptance, and
cleanup stop/query/timeout/survivor failures. Focused validation is 22/22;
full discovery is 241 collected (240 passed, one opt-in skip). Earlier `final2`, `final-*`, and
`rnam-freeze-repaired-*` roots and relative-path setup attempts are superseded
historical/debug evidence, not proof of this final correction. Armed scenarios
retain the fsynced lease and bind the exclusive `recovery.json` tombstone to
its device/inode/size/hash; no pathname unlink is part of the claim.

This does **not** establish Skyrim, Proton/Wine, `BGSLargeRefData`, RNAM
decoding, live map stability, or any game-memory address. Those remain
**Inference/Unknown** and the production map gate/event is unchanged.

## F-164 - Confirmed base-master-aware Fixture A/B runtime admission

**Status:** One approved A run and, only after exact A success, one approved B
run both **Confirmed** the repaired runtime contract. Each returned exit 0 and
exactly one validator-accepted schema-1 admission with
`status=blocked`/`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, zero light plugins accepted by
the native gate, and no map/ready/forbidden event.

Fixture A's retained capture is
`captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01`.
It observed the exact order `Skyrim.esm`, `Update.esm`, `Dawnguard.esm`,
`HearthFires.esm`, `Dragonborn.esm`, `MergeMaster.esm`, `MergeSiblingA.esp`,
`MergeSiblingB.esp`, WRLD `05000800`, and cells `06000A08` at (5,0),
`07000A09` at (7,0), `07000A0A` at (8,0). Fixture B's retained capture is
`captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01`.
It observed the same base followed by `MergeSiblingB.esp`,
`MergeSiblingA.esp`, with cells `07000A08` at (5,0), `06000A09` at (7,0), and
`06000A0A` at (8,0). Every cell event carries WRLD `05000800`.

Both events were produced by the reviewed implementation/runtime package at
commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

Cleanup and retained-root finalization are **Confirmed** for both runs. The
exact unit/root timings and device/inode identities are recorded in the
research log and build report. Live RNAM/map traversal, synchronized map
snapshot, merge/attachment, collision, CGID generation, grass generation,
accuracy, and compiler throughput remain Unknown/unproven. A blocked admission
is not grass generation.

## F-163 - Fixture A/B case-bound manifest and WRLD gates

**Status:** The runner's exact A/B manifest attestation and native case-to-WRLD
binding are **Confirmed** by source inspection and synthetic regressions. A
request can consume only its matching `case_id`, eight-entry runtime order,
runtime index map, WRLD derivation, sibling flag, and plugin entries. Native
installation and `RunCapture` reject stock/fixture crossed WRLD pairs before
listener registration or admission-plan construction. These checks attest
inputs and fail closed; they do not promote the repaired runtime order or IDs
to live evidence.

The native checks themselves do not establish runtime behavior; the exact
runtime order, WRLD, and derived A/B CELL IDs are now Confirmed by F-164.

## F-162 - Base-master-aware Fixture A/B contract (pre-live checkpoint)

**Status:** This section records the pre-live state. The prior failed-A
refusal is **Confirmed**: the old fixture plan expected five full plugins while
the isolated runtime reported eight and failed closed before admission. Before
the approved runs, the repaired contract was **Inference/Hypothesis**: it
retained the canonical five masters and added `MergeMaster.esm`, then the A/B
sibling order, for eight full plugins and zero lights with expected WRLD
`05000800`. F-164 now records the Confirmed live contract.

Expected A cells are `06000A08` at (5,0), `07000A09` at (7,0), and
`07000A0A` at (8,0). Expected B cells are `07000A08` at (5,0), `06000A09`
at (7,0), and `06000A0A` at (8,0). These IDs were derived from inferred
runtime sibling indices 6/7 and 7/6 in the pre-live checkpoint; F-164 now
confirms them in the bounded admission events, without promoting map/RNAM
semantics.

The generator manifest, production parser, runtime plan, validators, runner
allowlist, and pre-launch Plugins.txt readback agree. The reviewed
implementation is pinned to commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`). Source/test locations in that commit are:
`src/LargeReferenceRuntimeCapture.cpp:18-22,211-220,250-287,686-724,800-824`,
`tools/generate_large_ref_fixture.py:375-394`,
`tools/validate_large_ref_admission.py:109-220`,
`tools/validate_large_ref_refusal.py:65-196`,
`scripts/run-oracle-large-ref-merge-isolated.sh:274-331,382-428`, and
`offline/tests/LargeReferenceFixtureParserTests.cpp:270-315`. The earlier
`0d9da086052aa9d944b88e9acbb4afefc9b3e6f0` revision is historical baseline
context only and does not contain the reviewed implementation. The live
evidence is recorded in F-164; map/RNAM, attachment, collision, and
generation remain Unknown.

## F-161 - Fixture A load-order refusal

**Status:** One separately approved Fixture A command is **Confirmed** to
fail closed before admission with exactly one validator-accepted structured
refusal. The command was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-fixture-a-20260824T-retain01 a
```

It exited 3 after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB peak).
The refusal record reported
`case_id=fixture-order-a`, WRLD `02000800`, reason
`full-plugin-count-mismatch`, expected full-plugin count 5, observed count 8.
No admission, map, ready, or forbidden event was accepted. The private
capture is preserved at
`captures/private/large-ref-admission-fixture-a-20260824T-retain01`.

The exact unit
`ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is collected
(`not-found/inactive/dead`, `Result=success`, empty `ControlGroup`). The
retained runtime root
`runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact
with read-only identity device 54/inode 49929013, and no project-owned
Skyrim/SKSE/Wine/wineserver process survived. This confirms only a fixture
load-order/plugin-count refusal; it does not establish fixture CELL identity,
RNAM/map stability, merge/attachment, collision, or generation semantics. At
this historical pre-live checkpoint, Fixture B was not run and the smallest
next step was a separately reviewed fixture overlay/load-order diagnosis
explaining the eight full plugins. F-164 records the later approved A/B
admissions that supersede that pending boundary for bounded admission
identity; map/RNAM semantics remain unproven.

## F-160 - Confirmed stock admission and retained cleanup

**Status:** One separately approved stock-solitude run is **Confirmed** to
reach and validate the admission-only event, then complete exact cleanup and
retained-root finalization with exit status 0. The command was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-stock-20260824T-retain01 stock
```

It returned exit 0 in 16.133 seconds; the transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported 16.264
seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory. The capture
contains exactly one validator-accepted schema-1
`large-ref-merge-admission` record with `status=blocked`,
`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the confirmed five-plugin order at indices 0–4. No forbidden
map/ready event was accepted.

The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` was intentionally
retained; read-only device/inode identity matched device 54/inode 49924587.
The unit was `not-found/inactive/dead` with `Result=success` and an empty
`ControlGroup`; no scoped, Skyrim, SKSE, Wine, or wineserver process survived.
This confirms admission, exact cleanup, and retained-root transport only. The
blocked event and its empty `cells[]` do not prove RNAM/map contents, merge or
attachment semantics, grass generation, or compiler throughput. Fixture A/B
remains the next separately gated base-master-aware map-integration/validation
milestone and was not run.

## F-159 - Descriptor-bound runtime-root retention repair

**Status:** The one historical removal failure and the safe repair boundary are
**Confirmed** at the stated evidence level. The authorized dummy attempt under
`ogc-large-ref-merge-20260824T123420Z-1234002-2470.service` returned status 1
after approximately 2.45 seconds with
`root-removal-command/remove-command-failed`; the unit was collected and no
matching process remained. The exact suppressed command failure is **Unknown**;
the root remains `/tmp/ogc-scope-probe-tjuc6zoq` and no retry occurred at that
historical checkpoint.

Automatic runtime-root deletion is removed. The lifecycle's
`observer_finalize_runtime_root_retained` boundary requires cleanup success,
scope safety, a fresh exact zero-process scan, and agreement between the real
root and held runtime FD/device/inode identity. It reports the canonical
retained path and performs no filesystem mutation. This eliminates both the
same-filesystem bind-mount traversal concern and the unprovable same-UID
replacement race at final name deletion by design. Parent-owned garbage
collection is a separate unsupported boundary. Missing Homebrew `cmake`
remains only a bounded **Inference** about the historical failure, not a
retroactive **Confirmed** cause.

Focused synthetic coverage is at
`tests/test_observer_cleanup_evidence.py:1-287`; current results are 13/13,
with combined focused 106 tests (105 passed, one opt-in skip) and full Python
216 tests (215 passed, one opt-in skip). No additional runtime or probe was
performed during this implementation phase; the later approved host result
is recorded below. No package build was needed. During diagnosis I
accidentally removed and recreated only the empty `dummy-runtime` subtree
inside the preserved evidence root while testing removal semantics; the
parent/evidence files and all other preserved roots were left untouched, but
that root is no longer pristine filesystem-state evidence.

One later approved harmless retained-root probe is **Confirmed** at the
transport boundary: it passed first try with the exact parent-authenticated
unit, complete diagnostic/marker, collected service state, empty cgroup, and
no surviving scoped process. The retained root
`/tmp/ogc-scope-probe-iuzfg5yc` was intentionally not removed. This does not
establish Proton, Skyrim, stock-plugin, or map semantics.

The test-only normal-success boundary is now **Confirmed** synthetically:
the parent holds a no-follow dummy-runtime descriptor, proves exact transient
unit collection and empty cgroup state, then re-attests retained-root type,
device/inode, and sentinel content before accepting status 0. Replacement,
symlink, alias, malformed-unit, active-unit, and query-error cases fail
closed. No additional probe was run for this synthetic boundary; the later
approved host result is recorded above.

The transient unit identity boundary is also **Confirmed** synthetically: the
parent generates the allowlisted name before launch, embeds it in both outer
and inner commands, requires exclusive publication to match, and queries only
that expected name. Wrong-but-valid publication and marker identities fail
closed; timeout cleanup cannot be redirected by the publication file.

## F-158 - Bounded capture-helper refusal protocol

**Status:** The protocol boundary is **Confirmed** by focused synthetic tests.
One controlled dummy run returned status 1 after approximately 2.189 seconds
under unit `ogc-large-ref-merge-20260824T115250Z-1192414-4718.service`, with
closed stage `cleanup-prefix-scan/scan-failed` and authenticated detail
`status=2`, `descriptor-bound scanner capture failed`. The unit was collected,
no matching process remained, and `/tmp/ogc-scope-probe-ft927p9y` remains
preserved. An anonymous-open capability check confirmed `O_TMPFILE` regular
`nlink=0` support on the earlier preserved filesystem; the exact helper
failure remains **Unknown**. No additional helper-diagnostic probe was run
for this historical boundary.

The helper now emits one bounded ASCII/backslash-escaped hex refusal record
for caught `CaptureError`/`OSError`/`ValueError` failures. Lifecycle parsing
reads exactly one newline-terminated record from a direct-child coprocess,
performs a second EOF check, and requires canonical nonzero decimal size,
matching byte count, fixed cap, even lowercase hex, and allowed ASCII bytes
before decoding; malformed, extra-record, NUL, or non-ASCII records remain
generic refusal. Focused coverage is at
`tests/test_observer_cgroup_scope.py:1034-1305`, with producer implementation
at `tools/capture_observer_prefix_scan.py:1-476` and lifecycle parsing at
`scripts/observer-process-lifecycle.sh:201-512`. This does not change scanner
success output or promote runtime map behavior.
Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
passed, one opt-in skip), 110 combined focused tests (109 passed, one opt-in
skip), and 208 full Python tests (207 passed, one opt-in skip).

## F-157 - Scoped capture-helper identity boundary

**Status:** The helper-trust admission and its fail-closed behavior are
**Confirmed** by synthetic tests. One controlled dummy run returned status 1
after approximately 2.210 seconds under unit
`ogc-large-ref-merge-20260824T112433Z-1169017-28712.service`, with closed
stage `runner-cleanup/cleanup-prefix-scan/scan-failed` and authenticated
detail `status=3`, `observer prefix scan refused: /proc/1169127/environ has no
scoped prefix identity`. The unit was collected, no matching process
remained, and `/tmp/ogc-scope-probe-4bk4b8h7` remains preserved. Attribution
of that PID as the capture helper is an **Inference**, not direct retained
runtime proof; the older 2.176-second scanner cause remains **Unknown**. No
additional membership-diagnostic probe was run for this historical boundary.

The scanner now excludes only the capture helper identity that revalidates
same UID, exact starttime, held-cgroup membership, and direct parentage to the
authenticated runner. The capture helper performs the same proof before
spawning the scanner and passes its PID/starttime. Helper trust is rejected
for verify/signal/unscoped paths; unrelated environment-less cgroup members
remain cleanup blockers. Synthetic identity coverage is at
`tests/test_observer_cgroup_scope.py:578-795`; the capture-helper proof is
implemented at `tools/capture_observer_prefix_scan.py:163-190,289-326`, and
scanner/helper-chain enforcement is at
`scripts/observer-prefix-process-scan.py:452-543,752-784`. A real subprocess
regression proves a cgroup sibling cannot forge the helper chain. This does
not alter prefix signaling or admit map traversal.

## F-156 - Dummy scope harness runtime-directory capability omission

**Status:** The failure and repair boundary are **Confirmed** by one
controlled dummy run and synthetic tests. The run under unit
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service` returned status 1
after 2.156 seconds at
`runner-cleanup/cleanup-prefix-scan/scan-failed`; authenticated detail was
`status=2` with `descriptor-bound runtime directory identity is missing`.
The unit was collected, no matching process remained, and the preserved root
is `/tmp/ogc-scope-probe-vexk6tce`. The prior 2.176-second scanner-cause
boundary remains **Unknown** and is not conflated with this confirmed harness
omission. No additional probe was run for that historical repair checkpoint.

The opt-in harness now opens/identity-attests its dummy runtime directory
after setup, registers both cgroup and runtime FDs after opening them, exports
the runtime identity, and captures launcher PID/starttime. Its external child
closes both sensitive descriptors before exec; the parent/trusted capture path
retains its authenticated descriptors and the scanner child receives only
cgroup. The source-order assertion is at
`tests/test_observer_cgroup_scope.py:709-725`; the behavioral parent/external-
child/scanner capability checks are at `tests/test_observer_cgroup_scope.py:1001-1040`,
and the opt-in generated child path is at `tests/test_observer_cgroup_scope.py:1720-1737`.
This repair does not admit live map traversal or alter production cleanup
policy.

## F-155 - Bounded scanner/detail evidence boundary

**Status:** Scanner byte-boundary and cleanup-detail authentication are
**Confirmed** by synthetic tests. `tools/capture_observer_prefix_scan.py:1-476`
creates an anonymous `O_TMPFILE` scanner capture relative to the held
runtime-directory descriptor, checks the exact unlinked regular-file
device/inode, and reads only from that held descriptor. The lifecycle
`scripts/observer-process-lifecycle.sh:190-513` has no pathname-based fallback;
missing runtime-directory identity fails closed. Trailing-newline output at
limit+1 cannot be mistaken for an exact-limit record; configured limits above
65,536 bytes fail closed before arithmetic.
The opt-in probe detail writer counts bytes under the C locale and must create
an exclusive current-run token marker before the parent accepts its detail.
This does not alter the prior real probe's Unknown scanner cause and no
additional runtime/probe was launched during this repair before the later
approved retained-root probe.

## F-154 - Closed dummy cleanup scanner-refusal boundary

**Status:** One later approved dummy experiment reached cleanup and returned a
**Confirmed** closed refusal: status 1 after 2.176 seconds under unit
`ogc-large-ref-merge-20260824T095316Z-1121275-8032.service`, with
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Read-only postchecks proved
the unit collected, its state was inactive/dead with an empty cgroup, and no
matching process remained. The preserved `/tmp/ogc-scope-probe-e70zeezu` root
contains the test diagnostics and dummy runtime.

The precise scanner cause is **Unknown**. The new bounded UTF-8 raw-detail
artifact records scanner status/detail without changing the closed JSON event;
oversize, malformed, missing, symlinked, or replacement detail fails closed.
This is lifecycle evidence only and does not establish runtime map behavior.

## F-153 - Opt-in harness prelaunch Popen compatibility failure

**Status:** One later approved opt-in invocation failed before launch in 0.001
seconds because the harness passed unsupported `capture_output` to
`subprocess.Popen`. Read-only postchecks found no child, transient unit, or
process. The preserved `/tmp/ogc-scope-probe-zcsv2frg` root contains only
prelaunch harness artifacts and remains intentionally retained; this is not
runtime or cleanup evidence.

The harness now starts the client with explicit `stdout=PIPE` and
`stderr=PIPE` kwargs, with a mocked regression proving `capture_output` is not
used. The corrected opt-in probe was subsequently run under separate
approval; its successful retained-root transport result is recorded in
F-159.

## F-152 - Opt-in scope-probe diagnostic-loss boundary

**Status:** The single harmless probe failure is **Confirmed**; its failure
stage and cleanup cause remain **Unknown**.

At 2026-08-24 04:00:46 CDT, exactly one opt-in dummy probe returned status 1
after 2.177 seconds under transient unit
`ogc-large-ref-merge-20260824T090046Z-1086123-10274.service`. Unittest stderr
was empty; journal evidence only records start/started/main-exited-status-1/
failed. The unit was collected and read-only postchecks found no matching
process or surviving temporary artifact. The old test asserted return status
before reading the test-owned diagnostic, so `TemporaryDirectory` cleanup
erased the diagnostic before the failure was surfaced. No cleanup-success or
failure-stage claim follows.

The static harness repair installs an early inner-service EXIT diagnostic,
uses closed phase/status/stage/reason values, and parses it before reporting
subprocess failure. The outer bootstrap path cannot overwrite an inner record;
missing output is reported as an Unknown outer-bootstrap-versus-inner-writer
boundary, not a fabricated phase. Parent reads are bounded no-follow regular
file reads with identity reattestation, and phase/stage pairs are correlated.
Synthetic records cover scope validation, runner cleanup, root removal,
malformed/missing, replacement/oversize/nonregular output, success, and exact
unit timeout cleanup. A later separately approved harmless probe is recorded
in F-159; it did not establish Proton, Skyrim, modlist, or map behavior.

The test-only timeout proof now accepts `is-active` rc=4 only with a
successful exact state query showing `LoadState=not-found`, inactive/dead,
and an empty cgroup, followed by a separate exact load-state query. Delayed
collection is boundedly retried; manager/query errors fail closed, and the
direct client is reaped independently without treating client termination as
service-collection proof.

## F-151 - Cleanup ordering and external descriptor capability

**Status:** The child-quiescence ordering and FD close boundary are
**Confirmed** by source and synthetic tests. The real cleanup success path
remains **Unknown**.

Tracked direct children are reaped only after gone/zombie and starttime checks,
immediately before exact-prefix scans. Live direct children are not waited on
or signaled by normal lifecycle cleanup; scanner pidfd ownership remains
authoritative for prefix processes. The descriptor-bound capture helper has a
narrow failure-only exception: if its own direct `subprocess.Popen` scanner
child is still live after a capture error, it may use that sole Popen handle's
bounded `.terminate()`/`.kill()` and then `.wait()`/reap. The handle prevents
PID reuse before its owner waits; this does not authorize arbitrary numeric,
process-group, process-name, or prefix-identity signaling.
Every runner-held sensitive directory FD is registered in a capped unique list
and closed in external Proton/Gamescope/wineserver child shells before exec;
the parent and trusted registry validator retain their explicitly required FDs.
Crossed cleanup stage/reason pairs are rejected.

The prior harmless probe's status-1 result had no diagnostic. A zombie-order
cause is therefore an **Inference**, not a runtime fact. At that historical
repair pass the redesigned probe had not yet run; the later approved
retained-root probe is recorded in F-159 and confirms only harmless
cleanup/collection/retention transport. No existing runtime root/capture was
removed and no unrelated process was signaled or modified.

## F-150 - 0.3.67 closed cleanup/runtime-retain evidence

**Status:** The closed lifecycle telemetry and failure-marker contract are
**Confirmed** by source and synthetic tests. A later approved harmless
retained-root probe **Confirmed** exact cleanup, unit collection, and root
retention transport; production Proton/Skyrim behavior remains **Unknown**.

`observer-process-lifecycle.sh:650-783` records the first allowlisted stage and
reason, while `run-oracle-large-ref-merge-isolated.sh:176-230` preserves a
descriptor-bound deterministic `CleanupFailure.json` only when a validated
admission has otherwise succeeded but cleanup/runtime retention fails. The marker
writer at `tools/write_observer_cleanup_failure.py:1-225` uses exclusive
no-follow creation, fsync, complete readback, and entry/held-directory
reattestation. It cannot authorize removal after failure.

The prior stock run's status 1 and preserved runtime root are **Confirmed**,
but that run predates the marker and has no retroactive closed stage/reason.
Exactly one opt-in harmless transient-cgroup dummy-child probe returned status
1 with no captured stderr diagnostic; it did not reproduce the prior failure
actionably and was not retried at that historical checkpoint. A later approved
retained-root probe confirmed only harmless cleanup/collection/retention
transport. No game/runtime/modlist/fixture or unrelated process was touched.
Cleanup ambiguity remains a hard gate before fixture or map work.

## F-149 - 0.3.67 canonical stock-master admission

**Status:** The count-five observation and canonical name/index mapping are
now **Confirmed** by one validated stock admission event. The stock admission
contract requires, in exact order,
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm`, with zero light mods. The validator, runtime plan, and
`Plugins.txt` agree. Fixture sibling-index recomputation is explicitly not
used for stock.

`target_input_sha256` remains a runner attestation of Skyrim.esm only. It must
not be interpreted as a combined five-master content hash. The earlier
fivebase01 run emitted exactly one `large-ref-merge-admission` record with
status `blocked` and reason `map-stability-unproven`, but returned status 1
because cleanup did not prove zero exact-prefix ownership; its runtime root
remains preserved as historical evidence. The later F-160 run confirms the
same admission contract with exit 0 and retained-root finalization. Neither
run promotes map stability, merge/order, attachment, collision, or
generation. Fixture A/B remains gated.

## F-148 - 0.3.66 controlled stock refusal event

**Status:** One live refusal event is **Confirmed** by the isolated runner and
the separate validator. This is not map or merge evidence.

The single approved command used capture
`captures/private/large-ref-admission-stock-20260824T-refusal01` and returned
status 3 in 15 seconds. It produced exactly one
`large-ref-merge-refusal` event with reason
`full-plugin-count-mismatch`, expected count 2 and observed count 5, for
runtime `1.6.1170.0`, case `stock-solitude`, and WRLD `00037EDF`. The event
attested the expected executable, Address Library, and target-input hashes;
the validator accepted the complete record and found no admission, map, ready,
or forbidden event. `RefusalSummary.json` was valid deterministic JSON and
`Summary.json` was absent.

The preserved runtime root is
`runtime/private/large-ref-merge-20260824T073553Z-1049714`; the runner's
bounded lifecycle left it and the capture intact for audit. Preserved raw
GrassOracle and Gamescope diagnostics, registry query evidence, and SKSE logs
show the refusal path; no fixture A/B run occurred. This identifies the next
safe diagnosis as exact loaded-plugin/load-order admission, not live map
traversal. Map stability, merge/filter/order, attachment, collision, and
generation remain **Unknown**.

## F-147 - 0.3.66 structured validation refusal

**Status:** The refusal contract and fast-fail handling are **Confirmed** by
source, synthetic tests, and the controlled stock event recorded in F-148.
Other runtime gates remain **Unknown** until separately observed.

`src/LargeReferenceRuntimeCapture.cpp` reports granular failures after the
validated environment/runtime boundary and before any live
`BGSLargeRefData`/`BSTHashMap` traversal. The separate
`large-ref-merge-refusal` event carries schema 1, `status=blocked`, the
fixed kDataLoaded phase, one closed reason, and only already-validated
identities/details. The existing `large-ref-merge-admission` event remains
the sole map-stability admission path.

`tools/validate_large_ref_refusal.py` and
`tests/test_large_ref_refusal.py` prove strict refusal schema, bounded
details, exact identity shape (environment failures omit all identity keys;
all other structured reasons require all of them), identity/type/key
rejection, held-descriptor validation, and duplicate/cross-event/forbidden-map
rejection. Allocation and unexpected exception names are rejected as forged
structured reasons because they are fallback-only. The isolated runner
classifies one validated refusal separately, writes `refusal.jsonl` and
deterministic valid `RefusalSummary.json`, re-attests both objects after
summary creation, preserves diagnostics, and exits nonzero promptly;
mixed, malformed, duplicate, or forbidden records fail closed without an
admission summary. No refusal may clear `largeReferenceMergeUnknown` or imply
merge, attachment, collision, generation, modlist, or GUI behavior.

## F-146 - 0.3.65 transient cgroup ownership boundary

**Status:** The launcher ownership boundary is **Confirmed** by source and
synthetic tests. The one approved opt-in dummy probe returned status 1, and
its failure stage is **Unknown** because the pre-repair harness erased its
diagnostic before reporting the assertion. It is not runtime Skyrim evidence
and does not alter the **Unknown** admission/map state.

`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` now fails closed before
capture/runtime mutation unless a unique transient user-systemd exec service
has been established. The host's systemd rejects `--scope --wait` together;
the runner therefore uses the tested `--service-type=exec --wait --collect`
equivalent with `KillMode=control-group`, then validates the exact unified
cgroup path under the current user's `app.slice`. It holds the cgroup
directory identity and bounded `cgroup.procs` interface through cleanup.

`scripts/observer-prefix-process-scan.py:1-843` and
`scripts/observer-process-lifecycle.sh:1-1277` use that identity in scoped
mode: only held-cgroup PIDs are enumerated, membership is rechecked around
pidfd open and exact UID/starttime/two-variable prefix identity, and the
scanner remains the sole pidfd signal boundary. Outside-cgroup unreadable
processes cannot veto cleanup; foreign-UID, malformed, or partial metadata for
an inside-cgroup candidate does. Legacy global scanner behavior remains
unchanged for other runners. Initialization and registry Proton helpers are
finite tagged
background children; timeout preserves evidence/root state for exact scanner
cleanup.

`tests/test_observer_cgroup_scope.py:1-2651` covers cgroup unit/path policy,
outside unreadable exclusion, inside missing/partial/foreign-UID metadata
failure, membership migration without signaling, bounded short reads,
inherited-scope rejection, timeout-helper suppression, bootstrap ordering, and one opt-in
transient-service collection probe. This proves the ownership mechanism only;
no Skyrim/fixture runtime was launched and no preserved or unrelated
process/root was touched.

The pre-repair counts in this historical finding are superseded by the latest
post-repair validation: 68 cgroup/scanner tests (67 passed, one opt-in skip),
110 focused admission/cleanup tests (109 passed, one opt-in skip), and 208 full
Python tests (207 passed, one opt-in skip). At that historical checkpoint the
redesigned real transient cgroup probe had not yet been rerun; the later
approved retained-root result is recorded in F-159.
A legacy global
real-`/proc` cleanup test
can remain blocked by an unrelated unreadable process entry; that is retained
as fail-closed evidence rather than bypassed. Scoped mode excludes the entry
before inspection.

## F-145 - 0.3.65 admission-only WRLD runtime proof boundary

**Status:** The admission contract and static validation are **Confirmed**;
live Skyrim admission remains **Unknown** after one inconclusive stock smoke
and one pre-launch parity-harness failure; all map/merge/attachment semantics
remain **Unknown**.

`src/LargeReferenceRuntimeCapture.cpp:1-820` continues to reject live
`BGSLargeRefData`/`BSTHashMap` traversal. On the validated kDataLoaded path it
checks the exact runtime/module/hash identity, loaded plugin order and indices,
requires zero loaded light mods,
the allowlisted WRLD, and (for fixture A/B) all three sibling-created exterior
CELL IDs, XCLC coordinates, and worldspace provenance after readability checks.
It then emits only `large-ref-merge-admission` with `status=blocked` and
`reason=map-stability-unproven`; its `target_input_sha256` is the runner's
Skyrim.esm/fixture-manifest input attestation, while the DLL hash is kept
separate; no map arrays or content are emitted.

`tools/validate_large_ref_admission.py:1-347` and
`tests/test_large_ref_admission.py:1-1028` strictly reject duplicate or
multiple events, ready/map events, wrong identities/order/worldspace, missing
fixture cells, and unexpected fields. The isolated runner polls one validated
event while the launcher is active and finalizes via the exact-prefix pidfd
cleanup path without waiting for natural Skyrim exit. Stock is the mandatory
first smoke; fixture A/B are gated on stock success. This does not clear
`largeReferenceMergeUnknown` or authorize collision, CGID, generation,
modlist, or GUI integration.

The approved effective stock run returned status 1 and was inconclusive
launch/plugin-start evidence: its preserved capture contains no
`admission.jsonl`, `Summary.json`, or `GrassOracle.log`, an empty
`skse64.log`, and only `skse64_loader.log` through `launching`. Exact-prefix
cleanup refused ambiguous process metadata, so
`runtime/private/large-ref-merge-20260824T041442Z-956390` and
`captures/private/large-ref-admission-stock-20260824T-runtime-final` remain
preserved. It accepted no event, did not permit fixture A/B, and no second
runtime launch was made. A prior polling error-propagation defect had invoked
the non-executable validator and reported `Permission denied`, obscuring the
primary no-event result; the current runner invokes the validator through
`python3` and propagates extractor/validator failures. This is launcher/
plugin-start evidence only, not engine-admission evidence. Unrelated user
Faugus/Proton processes were observed and left untouched.

The repaired poll binds validation to the exact open `admission.jsonl` object
and checks its directory entry device/inode before and after summary creation.
Same-UID unlink/replace attempts therefore fail closed without producing a
summary; this was covered by focused synthetic tests.

The admission runner also now matches the validated REFR/collision launcher
prerequisites at the source boundary: it holds and revalidates the explicit
Steam client root, supplies that root to all Proton invocations, and performs a
dedicated-prefix-only Skyrim registry `installed path` write/readback after
containment proof and before Gamescope. The normal Steam compatdata location is
an overlap guard, not a writable target. The readback parser requires exactly
one `installed path`/`REG_SZ` row and case-sensitive exact decoded-value
equality (UTF-8/UTF-16 accepted), rejecting duplicates, alternate case,
prefixes/suffixes, and traversal. This parity change is **Confirmed** by
static/behavioral tests;
whether it explains the earlier absent event is **Unknown**, so no runtime
causality is promoted.

One fresh parity-gated stock attempt is now **Confirmed** to fail closed during
dedicated-prefix registry setup, before Gamescope/Skyrim launch. It returned
status 1, produced no admission/map/ready/game event, and its bounded registry
output contained no accepted exact `installed path` row. Exact-prefix cleanup
also refused ambiguous `/proc` metadata, preserving
`runtime/private/large-ref-merge-20260824T044924Z-969631` and
`captures/private/large-ref-admission-stock-20260824T044924Z-parity`. This
narrow observation is a harness pre-launch failure; it neither confirms nor
refutes Skyrim plugin admission, and fixture A/B remains gated.

The follow-on prerequisite is **Confirmed by source and synthetic tests**:
registry query output is redirected by descriptor-created fixed
`query-installed-path.cmd` bytes into
`C:\ogc-registry\installed-path-query.txt` under the held dedicated prefix.
The script preserves the full key/value operands and both output streams. The
Unix wrapper does not parse Proton stdout; it re-attests the held script/output
objects and only then copies validated bytes to the runtime diagnostic. Cleanup
classification now ignores only clearly external non-Wine one-variable partial
environments with an external cwd and external normalized value. Likely-Wine,
runtime-cwd, malformed, unreadable, duplicate, in-scope, and uncertain metadata
remain fail-closed, with exact two-variable pidfd signaling unchanged.

The single approved run on the repaired scoped-ownership tree is also
**Confirmed** to return status 1 after dedicated-prefix setup. Its fresh
capture contains only an empty `proton-logs` directory, and its preserved root
contains no admission, GrassOracle, SKSE, or Gamescope log. The only bounded
registry artifact is the 25-byte query file with SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`,
decoding as `reg: Invalid system key.\r\n`. The direct Windows-side
diagnostic is **Confirmed**; the exact cmd/Wine parsing mechanism remains
**Unknown**. This narrows the current result to a pre-launch
registry/readback failure without claiming Skyrim plugin-start behavior. No
retry or fixture run was made, and the root/capture remain preserved.

The next exactly-once fixed-batch stock run is **Confirmed** to clear the
registry setup. It used default polling with capture
`captures/private/large-ref-admission-stock-20260824T-registrycmd01` and
returned status 1 after 1,229.559 seconds. Its 187-byte fixed query script
has SHA-256
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`; the
253-byte query output and copied registry diagnostic match at
`4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558` and
contain one exact decoded overlay row. SKSE, GrassOracle, and Gamescope logs
were produced, but no admission or summary record was extracted, so the
validator had no record to validate. The exact root
`runtime/private/large-ref-merge-20260824T062951Z-1019787` and capture remain
preserved; no fixture/retry or map evidence exists. The post-run audit found
no project-owned process or transient unit.

A read-only scan of the preserved failed root remains blocked by unrelated
unreadable `/proc/3089/environ` metadata (status 3); no process action or root
removal was attempted. This confirms the unreadable fail-closed boundary and
limits the external-partial relaxation to its synthetic proof cases.

## F-144 - Bounded WRLD RNAM runtime-map capture boundary

**Status:** The capture contract and fixture/summarizer behavior are
**Confirmed** by strict synthetic tests and offline CTests; native runtime map
contents and merge semantics remain **Unknown**.

The new `large-ref-merge` mode is routed by `src/Plugin.cpp:26-47` and
implemented in `src/LargeReferenceRuntimeCapture.cpp:448-583`. It validates the
exact 1.6.1170.0 runtime, module/readability, allowlisted WRLD, case, and
shape-valid identity hashes before any map member traversal; on `kDataLoaded`
it stops at the explicit `map-stability-unproven` gate and emits no runtime map
JSON. `offline/src/LargeReferenceRuntimeCapture.cpp:1-413` retains each
synthetic map's raw iteration and canonical sorted views while rejecting
unreadable entries, impossible duplicate keys, non-contiguous iteration, and
over-limit structures.

`tools/generate_large_ref_fixture.py:1-459` and
`tools/summarize_large_ref_runtime_capture.py:1-363` provide the private
fixture and comparator boundaries. The seven fixture cases cover unique,
duplicate, outer/containing mismatch, moved, deleted, and initially-disabled
references, with sibling order A/B. These establish input validity and
comparison invariants only; they do not select a native winner or infer
attachment, neighboring-cell scope, collision membership, or Havok order.

`offline/tests/LargeReferenceFixtureParserTests.cpp:1-314` is the production
parser/resolver oracle for generated bytes: it checks XCLC coordinates, group
8/9 provenance, source-context FormIDs, and A/B winning/deleted/disabled
outcomes. The independent raw hierarchy validator in
`tests/test_large_ref_runtime_capture.py:24-225` additionally checks legal
WRLD/CELL nesting, FourCC labels, signed block/sub-block labels, TES4 HEDR
counts/next IDs and master flags, and the one-byte WRLD DATA field. At this
historical pre-repair checkpoint the runtime WRLD FormID was derived as
`02000800` from Skyrim.esm/Update.esm; the base-master-aware repair supersedes
that static mapping with expected `05000800`. The generator itself performs
only a bounds walk before writing; semantic hierarchy remains project-validator
evidence, not engine acceptance.

The fixture WRLD override is raw `00000800` in MergeMaster's master slot and
resolves to `MergeMaster.esm`; newly-created sibling CELL IDs remain
current-plugin-local. The JSON identity fields are runner attestations: the plugin validates only
lowercase SHA-256-shaped environment values, while the runner hashes the stock
executable, private Address Library, DLL overlay, and Skyrim.esm/fixture
manifest before launch. No runtime self-hash or map traversal is claimed.

No output is wired into `PhysicalReferenceIndex`, `NifCollisionCellScene`,
`BaseLandCompiler`, CGID, or generation. At the 0.3.64 checkpoint, two
bounded stock Solitude attempts passed prefix identity/bootstrap and cleanup
gates but produced no ready event;
those runs used the pre-repair direct-loader harness and are retained only as
inconclusive launcher diagnostics, not target/lifecycle evidence. The repaired
runner's 0.3.65 effective smoke is documented in F-145 above. The deferred
modlist was not accessed.

TES4/HEDR and the minimal WRLD DATA field follow the pinned local Mutagen
schema evidence in SOURCES. Optional WRLD fields such as EDID/FULL/defaults,
and actual Skyrim engine acceptance of these project-owned bytes, remain
**Unknown**; no runtime capture or modlist access is claimed.

## F-143 - Fixture-first owner-thread VEH is build-proven with a Proton boundary

**Status:** The bounded observer core and Windows fixture compilation are
**Confirmed**. A controlled Proton compatibility boundary is also
**Confirmed** (the fixture traps are delivered with zeroed debug fields and
the strict observer fails closed); native Windows behavior and Skyrim
integration remain **Unknown**.

`ObserverCore` in `src/OwnerThreadVehObserver.cpp:47-676` plans two free local
execute slots, restores the Windows-exposed DR0-DR3/DR6/DR7 values while
preserving unowned DR6 status during arm, bounds samples to 13 pairs, and
consumes owned traps even when recording rejects a
duplicate, out-of-order, capacity, invalid-context, or reentrant event. Its
retained-disabled/fault path clears only the owned DR6 bit and injects RF,
without recording. The Windows boundary in
`src/OwnerThreadVehObserverWindows.cpp:11-649` confines thread-context
mutation to a separate controller, reserves the singleton before VEH
registration, and drains early VEH entries after OS removal before releasing
dispatch state. A failed restoration/removal remains fail-stop protected for
the object lifetime.

The project-owned MASM fixture and tests in
`tests/OwnerThreadVehFixture.asm:1-31` and
`tests/OwnerThreadVehFixtureTests.cpp:1-336` are compiled and linked by the
pinned Windows target. Strict host tests pass in normal and NDEBUG modes. A
fresh exact-prefix Proton 10.0 diagnostic reached all 13 calls and disarmed
cleanly, but the instrumented fixture exited status 1 (expected fail-closed
assertions): its fixture-only fallback observed 26 exact
entry/post traps while every delivered DR0-DR3/DR6/DR7 field was zero, so the
strict observer correctly published no samples. The approved single cleanup
invocation proved zero exact-prefix processes before removing only its root.
This is a Proton compatibility-boundary result, not native-Windows proof;
VEH ordering under native Windows and any helper ABI ownership remain Unknown.
CollisionProbe remains untouched and the existing `unwind-metadata-unproven`
cave gate remains authoritative.

The primary-source diagnosis is consistent with, but does not uniquely prove,
a remote-arm/owner-cache split in Proton/Wine: Wine's pinned signal path
separates cached DR0-DR3/DR6/DR7 values from signal RIP/RSP, while server ptrace
context operations address host registers. Wine's own exception test expects
DR6 B0 for a hardware breakpoint and BS for TF. The installed Proton's exact
embedded Wine revision is **Unknown**, and `WINEDEBUG=+seh` is only logging
configuration. No safe production predicate can infer authentic DR6 ownership
from owner TID, exact RIP, and armed state alone; strict rejection remains
 required until native-versus-exact-Proton one-site remote/self-arm and TF
 controls are compared.

The disarming transition is also covered by a pre-admission counter and a
second check under owner suspension: exact owned single-step events are
normalized (owned DR6 clear plus RF) without a sample while disarm drains, and
mismatched events continue search. If an active entry is found under
suspension, the owner is resumed and the bounded drain/suspend cycle retries.
Arm pre-write context drift is preserved rather than overwritten, and
rollback/disarm failures retain the concrete write/read/readback/resume reason.
Zero-timeout owner requests are rejected before publication. A published
request has no cancel/retry path: timeout or wait failure is fail-stop, so an
old controller operation cannot overlap a later request.

## F-142 - Runtime context-cave observer is fail-closed pending unwind proof

**Status:** The pre-mutation admission boundary is **Confirmed** by source and
focused synthetic tests; runtime helper ABI ownership remains **Unknown**.

The generated Windows context cave changes RSP, captures a `CONTEXT`, and makes
nested calls without an audited `.pdata`/`.xdata` unwind entry. The shared
platform-neutral install gate therefore returns
`unwind-metadata-unproven` before cave allocation, thread quiescence, patch
writes, callback publication, or sample execution. The real
`WindowsContextObserver::Install` entry and the narrow CollisionProbe ABI path
both use this gate. The RIP-relative relocator and transaction checks remain
synthetic safety groundwork and do not admit runtime capture; exact-three
promotion is prohibited.

The replacement observer was a **Hypothesis** in the 0.3.62 checkpoint and is
now implemented only as the 0.3.63 fixture-first component in ADR-0052 and its
experiment. The Proton diagnostic is not accepted live ABI evidence because
normal Proton zeroed the debug fields needed for strict DR6 authentication;
native Windows execution and runtime integration remain unproven.

## F-141 - Dedicated collision-runner Wine cleanup is exact and bounded

**Status:** The cleanup state machine and controlled non-Skyrim smoke are
**Confirmed**; universal Proton/process-host behavior remains **Unknown**.

The runner tags the launcher, external observers, and helper children with
exact normalized `WINEPREFIX` and `STEAM_COMPAT_DATA_PATH` values, performs
bounded read-only helper/observer/launcher waits, and scans same-UID `/proc`
identities under the validated runtime root. The scanner's signal mode opens a
pidfd before final starttime/environment revalidation and sends TERM/KILL only
through the held pidfd, so PID reuse cannot retarget a signal. No production
lifecycle path sends TERM/KILL by numeric PID, process name, or normal Steam
prefix. A second scan is required before the runtime-root retention decision;
the current lifecycle does not delete that root. A same-UID process with a runtime-root cwd but mismatched
or missing ownership variables is an ambiguity that blocks quiescence; a
complete different-prefix process with cwd outside the runtime remains
unrelated. Post-KILL child observation is bounded and waits only after gone or
zombie proof, so D-state/nonexiting children preserve the root rather than
stalling cleanup. Any unreadable/ambiguous candidate, signaling failure, or
remaining exact match leaves the root and capture evidence in place and returns
failure.
The Proton `wineserver -k/-w` helper exit code is advisory once the exact scan
proves zero owned processes; scan, identity, pidfd-signal, and remaining-process
failures still fail closed.

Focused project-owned tests confirm delayed and TERM-ignoring bounded
observation, no-signal helper/observer/launcher paths, and exact scanner-only
cleanup, deleted-cwd residue, unrelated-prefix survival,
duplicate/unreadable metadata,
pidfd ordering, starttime mismatch rejection, ESRCH-safe handling, unsupported
pidfd failure, runtime-cwd ambiguity, runner state initialization,
idempotence, bounded non-reaping, abnormal traps, finite failure paths, and
nonzero-idle-helper exact-zero cleanup. One fresh project-owned Proton `cmd.exe /c exit` smoke
removed its exact runtime root and left no matching Wine descendants. This is
cleanup evidence only: no Skyrim process, private modlist, runtime ABI
capture, or production behavior was used.

## F-140 - Helper-entry RIP-relative relocation is bounded and independently checked

**Status:** The relocation contract and synthetic behavior are **Confirmed**;
runtime helper ABI ownership and arithmetic remain **Unknown**.

The observer now accepts a concrete fixed-capacity plan only for complete
straight-line x64 instructions with normal encoded RIP-relative signed disp32
memory operands. Every relocated operand retains its original opcode,
registers, instruction length, and absolute target; each complete operand byte
range must remain inside the audited module and the new displacement must fit
signed 32-bit. The prepared-site validator re-decodes the original, compares
the plan, and checks the exact relocated bytes at the actual cave copy address.
Relative control
flow, malformed/truncated instructions, unsupported addressing, plan/copy
tampering, and overflow are rejected before patching.

Project-owned synthetic tests confirm relocation-free copies, positive and
negative displacements, multiple operands, first-complete-boundary selection,
operand-width module bounds, branch metadata, interrupt/UINTR/SGX/VTX
categories, CET non-ENDBR state instructions, UD2, XEND, XABORT,
IP/EIP-relative address-size forms, unsupported control flow, outside-module
targets, actual-copy tampering, and copied-byte/address/size tampering. The
decoder policy explicitly rejects the additional UD0/UD1, IRET/IRETD/IRETQ,
RSM, and XBEGIN forms by mnemonic; representative synthetic coverage is
listed above. This is an observer safety milestone only: no runtime capture, helper ABI claim,
arithmetic provider, or production path is promoted.

## F-139 - Helper-entry relocation boundary blocks the ABI observer

**Status:** The loaded-site classification is **Confirmed** from one bounded
private diagnostic; ABI ownership and runtime observer output remain
**Unknown**.

The first schema-20 ABI attempt failed closed before installation and is
non-evidence; its private log reports no relocation-safe instruction boundary.
The typed diagnostic now classifies the helper-entry site at pinned RVA
`0xA89B70` as `displaced-instruction-unsafe`: after the initial stack
adjustment, the next SIMD load is RIP-relative and cannot be replayed in a
relocation-free context cave. The post-call site at `0xBE6603` has a safe
7-byte straight-line boundary. The private window mode now captures all three
bounded windows with exactly 16 lines each, but raw bytes remain ignored and
unpublished.

The existing strict validator is therefore preserved as synthetic groundwork.
The generated context cave is unconditionally rejected by the 0.3.62 admission
gate; the next architecture is the fixture-first owner-thread
hardware-breakpoint/VEH design in ADR-0052. No new hook architecture, ABI
claim, arithmetic routine, or production path is added.

## F-138 - Schema-20 helper observer remains an unproven design boundary

**Status:** Schema/contract behavior is **Confirmed** by focused tests; helper
ABI and runtime observer output are **Unknown**.

Schema 20 retains a pine04-only, development-only record shape for a future
observer around the exact verified helper entry at `0xA89B70` and post-call
site `0xBE6603`. It records only bounded normalized RVAs, MXCSR, role masks,
and exact XMM bits; direct helper calls, raw contexts, and runtime bytes remain
prohibited. The C++ and Python validators require 13 accepted entry/exit
samples and reject partial, wrong-return, unknown-role, absent-but-nonzero,
and other-fixture records.

No runtime ABI capture has been accepted. The pinned Windows Release build is
Confirmed, including the retained synthetic patch-range and relocation checks.
The generated context cave is not runtime-admitted because unwind metadata for
its RSP-changing/nested-call frame is unproven; the replacement observer must
pass fixture-first review before any exact-three run. No arithmetic routine or
production path is wired.
See ADR-0049 and the schema-20 observer experiment.

## F-001 - Skyrim owns base candidate generation

**Status:** Confirmed

NGIO injects `CanPlaceGrassWrapper` into the engine routine at relocation
`15212/15381`. The injected code receives an existing `TESObjectLAND`, candidate
`x/y/z`, terrain normal storage, and `GrassParam`. It accepts, rejects, or moves
that candidate, but does not create the initial candidate coordinates.

**Consequence:** Reimplementing NGIO's scheduler and raycasts alone cannot produce
an offline cache. The base engine candidate generator must be characterized.

## F-002 - NGIO's precache scheduler is separate from placement

**Status:** Confirmed

The scheduler enumerates every coordinate from `-64` through `64` for each
selected worldspace, resolves a cell through engine relocation `20026/20460`, and
invokes relocation `39657/40744` using the cell center. The engine then queues the
actual grass work.

**Consequence:** The scheduler explains launches and traversal cost, but it is not
the algorithm that selects individual grass instances.

## F-003 - One scheduled center covers a loaded grid neighborhood

**Status:** Confirmed

After one cell task is submitted, the scheduler marks a square based on
`uGridsToLoad` as completed. With radius `(uGridsToLoad - 1) / 2`, one selected
center can account for multiple neighboring cells.

**Consequence:** Any future engine-backed test harness must record every touched
cache file rather than assuming one requested center produces one file.

## F-004 - NGIO uses Skyrim's native GID writer with targeted fixes

**Status:** Confirmed

NGIO enables `bGenerateGrassDataFiles`, patches an SE file-writing defect, and
intercepts `.gid` paths to use `.cgid`. It does not contain a standalone CGID
serializer.

**Consequence:** The cache format remains an independent reverse-engineering and
validation task.

## F-005 - The base record inputs are partially exposed

**Status:** Confirmed

CommonLib exposes:

- `TESLandTexture::textureGrassList` (`LTEX.GNAM`).
- `TESGrass::GRASS_DATA`: density, min/max slope, water distance/state,
  position/height/color ranges, wave period, and behavior flags.
- `TESObjectLAND::LoadedLandData`: per-quadrant heights, texture percentages,
  vertex colors, normals, default textures, and six texture slots per quadrant.
- `GrassParam`: model/FormID, position/height/color/wave ranges, and flags,
  followed by several still-unknown floats.

**Consequence:** Much of the offline input model is readable from plugins, but the
exact transformation from these fields to instances is still unknown.

## F-006 - NGIO collision behavior is reproducible independently

**Status:** Confirmed for the inspected NGIO version

The default overlap path creates a vertical capsule or box around a candidate,
scales coordinates by `0.0142875` for Havok, and queries the attached cell's
physics world. Width normally derives from GRAS object bounds and a multiplier.
Hits are filtered by configured collision layers and ignore lists. A separate
ray path and special cliff path are also present.

**Consequence:** This behavior can be ported after NIF/Havok collision shapes and
reference transforms are supported. It does not require reproducing full dynamic
physics simulation.

## F-007 - Cliff placement is a distinct NGIO extension

**Status:** Confirmed

For configured cliff forms, NGIO casts upward up to 600 game units, checks grass
slope limits, changes the candidate height and normal, and validates four offset
vertical rays around the proposed placement. It also marks `GrassParam::fitsToSlope`.

**Consequence:** Accuracy tests need ordinary terrain placements, rejected object
placements, and NGIO-created cliff placements as separate categories.

## F-008 - Public reverse-engineering coverage is incomplete

**Status:** Confirmed

CommonLib names the major grass records and manager, but most `BGSGrassManager`
fields and the internal generation functions remain unnamed. Public documentation
describes the settings and cache workflow, not the candidate algorithm.

**Consequence:** Controlled dynamic observation and local static analysis are
required; documentation research alone will not recover the algorithm.

## F-009 - Full byte identity is not the initial accuracy criterion

**Status:** Decision-backed inference

File ordering or non-semantic representation may differ while producing the same
loaded placements. The primary oracle should compare semantic instances and
accept/reject decisions. Byte identity remains useful for unchanged round trips.

## F-010 - The local 1.6.1170 target is resolvable but not plainly disassemblable on disk

**Status:** Confirmed for the local Steam executable

The Address Library resolves the candidate hook to RVA `0x203E74`, but the
corresponding on-disk bytes do not decode into the instruction sequence NGIO
expects. Runtime-loaded code capture/instrumentation is required for this build.

**Consequence:** The next research artifact should be a narrow diagnostic SKSE
oracle, not a broad on-disk disassembly project.

## F-011 - NGIO-NG has contradictory license signals

**Status:** Confirmed

At the pinned commit, the README links to the repository `LICENSE` while labeling
it MIT, but that file contains GPL version 3. Until the maintainers clarify this,
the project must not assume MIT permission.

**Consequence:** Behavioral specifications, captured inputs/outputs, and newly
written implementation code should remain clearly separated from copied NGIO
implementation code. This is a project-risk observation, not legal advice.

## F-012 - A controlled official-content test Data directory is available

**Status:** Confirmed

The local test installation uses the audited `1.6.1170.0` executable and contains
official masters/archives with no user ESP, loose mesh/texture tree, grass cache,
or Data/SKSE plugin set. The root does contain existing proxy/instrumentation
files, so process isolation is still required.

**Consequence:** It is a strong fixture baseline, but cannot yet be called a
pristine performance or module-load baseline.

## F-013 - Loaded-code harvesting is locally proven and can precede hooking

**Status:** Confirmed for the local development environment

The existing Preloader project contains and has runtime-validated a bounded,
read-only decrypted-code harvesting pattern against the same byte-identical
Skyrim `1.6.1170.0` executable. `GrassOracle 0.1.0` applies that diagnostic
pattern specifically to the grass candidate function and builds successfully.

**Consequence:** The next unknown can be reduced to captured instruction/data-flow
analysis before any GrassOracle engine mutation is introduced. This capture path
is now confirmed by isolated `0.1.1` and `0.2.0` runs.

## F-014 - The complete 1.6.1170 candidate function is recoverable

**Status:** Confirmed for Skyrim `1.6.1170.0`

Address Library IDs `15381` and `15382` bound a `0xB40`-byte region from RVAs
`0x203810` through `0x20434F`. `GrassOracle 0.2.0` captured the entire committed
executable range through the dedicated Proton prefix without installing a hook
or patch.

**Consequence:** Static data-flow work can now cover the full candidate loop,
acceptance branches, and packing tail instead of extrapolating from NGIO's seam.

## F-015 - NGIO's seam is after Skyrim's base slope rejection

**Status:** Confirmed for Skyrim `1.6.1170.0` and the pinned NGIO-NG source

The live instruction at `15381 + 0x664` is the exact `movss` instruction NGIO
replays. Immediately before it, Skyrim stores the terrain normal and rejects
normal-Z values outside two limits. NGIO's AE patch context identifies LAND in
`rdi`, candidate X/Y at stack offsets `0x50/0x54`, Z in `xmm7`, the normal at
`0x40..0x48`, and `GrassParam*` in `rbx`.

**Consequence:** An offline design must model Skyrim's sampling and slope test
before applying NGIO-equivalent object collision and cliff behavior.

## F-016 - One accepted instance occupies sixteen packed binary16 words

**Status:** Confirmed for the captured 1.6.1170 path

The accepted path makes 14 float-to-binary16 calls, performs two literal zero
stores, and advances the output index by 16 words. Words 0-3 encode the three
block-local coordinates and lighting/color scalar, words 4-12 encode a nine-float
orientation matrix, word 13 encodes signed height variation, and words 14-15 are
zero. All 64 `0.3.18` records reproduce exactly with the standalone codec.

**Consequence:** The engine routine includes candidate generation, acceptance,
per-instance transformation, and record packing. Capturing only the NGIO seam is
insufficient for exact output reproduction; the committed 32-byte record is a
second required oracle seam.

## F-017 - CommonLibSSE initialization requires Address Library here

**Status:** Confirmed by isolated runtime test

The first probe load failed before logging because `SKSE::Init` attempted to open
the Address Library database, despite exact-runtime plugin metadata and fixed-RVA
project code. Copying the modlist's hash-verified
`versionlib-1-6-1170-0.bin` allowed the probe to load.

**Consequence:** Development harnesses using CommonLibSSE must deploy Address
Library. This does not add Address Library or Skyrim to the final offline
compiler's planned runtime dependencies.

## F-018 - Stock archive initialization is a grass-placement prerequisite

**Status:** Confirmed for the isolated Skyrim `1.6.1170.0` fixture

With the minimal test INI, the object field read at RVA `0x519419` from offset
`0x2040` was null and the subsequent `RE::NiAVObject::Clone` at Address Library
ID `70187` crashed. Restoring the stock BSA archive lists made that field non-null
and the same placement path completed.

**Consequence:** Engine-backed oracle INIs must preserve archive initialization.
The exact asset that constructs the scene template remains Unknown.

## F-019 - A single exterior cell can be driven without NGIO

**Status:** Confirmed for Skyrim `1.6.1170.0`

GrassOracle resolves Tamriel CELL `(4, -12)` with Address Library ID `20460` and
calls the native cell-load seam at ID `40744`. Run `20260817T032538Z` reached the
candidate and commit hooks with no NGIO DLL, NGIO configuration, or progress file
in the overlay.

**Consequence:** NGIO is useful source evidence but is not a runtime dependency of
the controlled placement oracle. Cell selection can be made explicit instead of
launching NGIO's whole-world scheduler.

## F-020 - Candidate inputs can be paired with committed packed records

**Status:** Confirmed for the captured prefix

The Riverwood run logged candidate and commit events synchronously on one thread.
For sequences `0` through `63`, each commit immediately followed its candidate
and retained the same GRAS FormID. The commit hook recorded the 16 packed words
after the output index advanced.

**Consequence:** The oracle can now supply direct supervised examples from
candidate position/normal/GrassParam fields to the engine's packed record.

## F-021 - The captured Riverwood prefix is repeatable

**Status:** Confirmed for three clean runs of GrassOracle `0.3.17`

Private runs `20260817T032455Z`, `20260817T032538Z`, and `20260817T033055Z`
each logged 128 candidates and 64 commits. After excluding timestamps, pointers,
and thread IDs, all three have canonical SHA-256
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

**Consequence:** The captured prefix is suitable as the first regression oracle.
Determinism outside this cell and configuration remains Unknown.

## F-022 - Headless process isolation is locally proven

**Status:** Confirmed for the local development environment

The harness completed bounded captures under Gamescope's headless backend at
`854x480`, using a project-private Proton 10 prefix and proxy-free overlay. It
cleaned only that prefix; the user's separately running stock-game process
remained present after each capture.

**Consequence:** Continued engine-oracle research need not take desktop focus or
reuse the user's Fluorine/Steam Skyrim prefix.

## F-023 - The engine oracle and offline product have different dependencies

**Status:** Confirmed design boundary

GrassOracle is development-only instrumentation and currently needs Skyrim,
SKSE, Address Library, Proton, and Gamescope on this Linux host. The intended
compiler must consume modlist files and assets directly and needs none of those
runtime components.

**Consequence:** Runtime observations may define tests and specifications, but
engine calls cannot become the implementation of the final compiler.

## F-024 - Skyrim uses standard binary16 with a canonical NaN

**Status:** Confirmed for Skyrim `1.6.1170.0`

The captured helper at RVA `0xE19360` implements IEEE 754 binary16 conversion
with round-to-nearest-even behavior and emits `0x7FFF` for NaN. ID `76218` at RVA
`0xE19410` performs the inverse conversion. Exhaustive standalone round trips pass
for all finite 16-bit encodings.

**Consequence:** Instance payload conversion is now a small portable function;
neither Skyrim nor a platform-specific half intrinsic is required.

## F-025 - Stock plugin grass inputs are fast to decode offline

**Status:** Confirmed for the local official `Skyrim.esm`

The standalone bounds-checked scanner indexed 869,688 records and decoded all 27
GRAS, 68 LTEX, and 15,564 LAND records. The complete read/scan/selected-decode
pass took about 0.4 seconds on this machine. Captured `RockGrass01` decoded as
density 10, position range 32, height range 0.25, color range 0.1, flags 6.

**Consequence:** Plugin parsing is not a reason to launch Skyrim and is unlikely
to dominate an offline compiler. Load-order conflict resolution is not yet
implemented.

## F-026 - LAND terrain height can be reconstructed without Skyrim

**Status:** Confirmed for the captured Tamriel candidate

VHGT contains a float base plus row-relative signed-byte deltas for a 33x33 grid;
reconstructed units are scaled by eight. Exterior CELL `(x,y)` begins at
`(x*4096,y*4096)` with 128-unit vertex spacing. Skyrim samples planar triangles
whose diagonal alternates by grid-square parity. This rule reproduces all five
tested candidates from LAND `0000A772` exactly; bilinear sampling missed four by
as much as `2.8125` units.

**Consequence:** One critical native terrain query has a validated offline
replacement. Normals, texture percentages, water, and boundary behavior still
need equivalent cross-checks.

## F-027 - Exterior coordinates require worldspace identity

**Status:** Confirmed on the stock master

Multiple worldspaces reuse the same exterior CELL coordinates. Selecting only
CELL `(2,-14)` initially chose LAND `000322F5` and returned `-8`; selecting
Tamriel `0000003C` plus `(2,-14)` chose LAND `0000A772` and returned the exact
captured height.

**Consequence:** All offline cell maps and work keys must include worldspace, not
just integer coordinates.

## F-028 - The packed instance codec is not a performance bottleneck

**Status:** Confirmed microbenchmark on the local host

A release build decoded 20 million varied 32-byte records in `0.323696` seconds,
approximately 61.79 million records per second on one thread.

**Consequence:** Performance work should focus on load-order resolution, texture
weighting, placement, collision, and asset I/O rather than the final half codec.

## F-029 - GrassParam ends with a 3x3 effective-density grid

**Status:** Confirmed for Skyrim `1.6.1170.0`

The candidate function treats `GrassParam` offsets `0x28..0x48` as nine floats,
selects four neighbors from the row-major 3x3 array, bilinearly interpolates them,
and converts the result into the `0x7FFF` density-gate threshold. Captured grids
contain zeros plus one form-specific scalar.

**Consequence:** CommonLib's nine unnamed fields can be modeled as placement
density inputs. Their construction is now mapped in F-032.

## F-030 - VTXT positions index a sparse 17x17 quadrant grid

**Status:** Confirmed by pinned xEdit source and stock-master validation

VTXT position is valid from 0 through 288 and maps to row `position/17`, column
`position%17`. Each ATXT supplies sparse float opacities for one LAND quadrant
and layer.

**Consequence:** Raw LAND alpha layers can be expanded offline, but raw opacity
must be passed through the engine's thresholding rules rather than substituted
directly for the observed binary/scaled 3x3 grass density grid.

## F-031 - The candidate caller builds bounded GrassParam arrays

**Status:** Confirmed for Skyrim `1.6.1170.0`

The return address captured by `GrassOracle 0.3.19` is RVA `0x201B14`, inside
Address Library ID `15372` (`0x201610..0x20223F`). That caller reserves sixteen
`0x50`-byte GrassParam entries, calls ID `18758` at RVA `0x2A9F90` to populate
them, and invokes candidate function ID `15381` for each returned entry.

**Consequence:** Grass selection and effective-density construction are a
separate, bounded stage that can be implemented and tested before the candidate
loop itself.

## F-032 - Skyrim threshold-builds the nine effective-density values

**Status:** Confirmed for Skyrim `1.6.1170.0`

The complete ID `18758` capture shows two construction paths. For normalized
texture samples, each of nine values becomes `GRAS.GetDensity() * 0.01f` only
when its sample is strictly greater than the normalized threshold. For stored
alpha bytes, the comparison is strictly greater than
`trunc(threshold * 255.0f)`; the layer is skipped first if all nine bytes are
`<=25`. Both paths clear the entire grid when its ordered nine-value mean is
below the threshold. Negative thresholds become zero and values above one use
the engine fallback `0.9f`. The captured constants are `0.01f`, `1/9`, `0.9f`,
`1.0f`, and `255.0f`.

**Consequence:** The effective grid is a binary presence mask scaled by runtime
GRAS density, not raw opacity. Both paths are now implemented as standalone pure
functions; the source of the normalized samples and the threshold setting's
public name remain to be mapped.

## F-033 - Winning plugin overrides determine captured grass density

**Status:** Confirmed on the official local load order

`Skyrim.esm` defines RockGrass01, FernGrass01, and SnowGrass01Forest densities as
`10`, `37`, and `6`. `Update.esm` overrides those same FormIDs to `40`, `74`, and
`30`. ID `18758` multiplies the runtime winning values by `0.01f`, exactly
producing the raw captured nonzero values (printed as `0.4`, `0.74`, and `0.3`).

**Consequence:** Scanning plugins independently is insufficient for arbitrary
modlists. The compiler must resolve masters, FormIDs, and winning overrides
before it constructs grass parameters.

## F-034 - Skyrim record identity separates full and light master lists

**Status:** Confirmed by pinned Mutagen source, synthetic tests, and the local
`Skyrim.esm`/`Update.esm` pass

Full FormIDs use the top byte as an index and retain a 24-bit local ID. Light
FormIDs use marker `0xFE`, a 12-bit separated light-master index, and a 12-bit
local ID. TES4 flag `0x200` marks a small plugin. Master filenames are resolved
by style while preserving order, the current plugin follows its masters in its
own style list, and an out-of-range record-header index maps to the current
plugin (supporting injected records). Later records with the same origin
plugin/local-ID FormKey win.

The real two-plugin diagnostic resolved 886,074 source records to 880,125
winners in about 0.21 seconds and selected all three expected Update overrides.
A six-plugin pass including the three DLC masters and official
`ccbgssse002-exoticarrows.esl` resolved all 1,178,630 source headers, providing a
real light-plugin cross-check.

**Consequence:** The compiler now has a Skyrim-aware identity layer for record
headers. F-037 extends it through grass-relevant payload links and deleted
winners; complete enabled-load-order discovery remains a separate required step.

## F-035 - Default texture coverage is the remainder of five alpha bytes

**Status:** Confirmed for Skyrim `1.6.1170.0`

Address Library ID `18723`, RVA `0x2A5590`, bounds-checks a quadrant against four
and a vertex position against 289, then indexes the loaded LAND data at
`quadrant*289+position`. It sums five consecutive bytes from the runtime's
six-byte-per-vertex texture plane and returns
`1.0f - sum * (1.0f/255.0f)`. A null loaded-data pointer or upper-bound failure
returns zero. No clamping occurs inside this helper.

**Consequence:** The density builder's normalized/default-texture path is no
longer unknown and has a standalone implementation. F-036 separately confirms
the sparse VTXT-to-runtime-byte expansion feeding both builder paths.

## F-036 - Sparse VTXT expands directly into six byte channels

**Status:** Confirmed for stock LAND `0000A772` on Skyrim `1.6.1170.0`

Private `GrassOracle 0.3.22` run `20260817T043735Z` captured the loaded LAND
plane at `LoadedLandData+0x1230`: four quadrants by 289 positions by six bytes.
ATXT layer `0..5` selects the byte within a vertex, unlisted VTXT positions are
zero, and listed opacity is converted with truncating
`uint8(opacity*255.0f)`. The offline expansion matches all 1,288 sparse entries
and all 6,936 bytes; both planes hash to
`84917746b125d88a797da2dd6c89f8198e6be90a081989897dca98c69adcd2b5`.

**Consequence:** plugin LAND texture weights can now be constructed without
Skyrim for the observed valid-input domain. Duplicate VTXT entries and
cross-LAND boundary sampling remain explicitly unconfirmed.

## F-037 - Payload references use the containing plugin's separated master context

**Status:** Confirmed by pinned Mutagen source, synthetic tests, and official
full/light load-order diagnostics

Reference FormIDs select the full or small master list from their marker in the
same source-plugin context as record IDs, but raw zero is a null reference. The
standalone `FormIdResolver` caches those contexts, normalizes FormKeys, and
resolves LTEX GNAM, LAND BTXT/ATXT/VTEX, and LAND WRLD/CELL ownership. A later
deleted winner now explicitly suppresses its earlier FormKey.

The six-plugin official pass resolved 257,630 non-null payload links with zero
target-type mismatches. It found 279 deleted winners and 13,089 null LAND texture
links. All 101 dangling links resolve consistently to nonexistent vanilla key
`skyrim.esm:000844`; no other unresolved target occurred.

LTEX GNAM is a repeated ordered field. The compile model therefore retains its
resolved vector, including duplicates, and carries one such vector per ordered
LAND layer. Set-deduplication is used only for a displayed distinct-type count,
not as generator input.

**Consequence:** winning grass and landscape inputs can now be joined by stable
identity without Skyrim runtime load indices. Malformed or missing links remain
visible inputs requiring an explicit policy rather than silent substitution.

## F-038 - Grass reseeds a non-standard 624-word RNG from coordinate product

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded-code capture, caller
disassembly, runtime draw logs, and standalone regression tests

ID `14774` returns one process-global random object. Its state contains 624
32-bit words; IDs `68275` and `68276` implement seeding and bounded draws with
MT-like constants but non-standard seed and twist recurrences. Caller ID `15372`
multiplies the two signed generation-context coordinates and reseeds immediately
before candidate work. Captured `(2,-14)` therefore produces seed
`0xFFFFFFE4` independently of the object's earlier `_time64` seed.

The standalone `GrassRandom` reproduces the 14 density results preceding the
first XY pair and then the captured X, Y, lighting, rotation, and height values
exactly. The validating `0.3.28` run retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

**Consequence:** the controlled cell's random sequence no longer requires
Skyrim. A standard-library Mersenne Twister is not compatible; parallel job
interleaving and nonstandard worldspace contexts still require validation.

## F-039 - Position range and iMinGrassSize determine the candidate grid

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete live caller/function
capture, pinned NGIO-NG address identity, a controlled setting sweep, and
standalone regression tests

Candidate ID `15381` reads half-extent 128, divides its doubled value by both
`GrassParam+0x0C` (GRAS position range) and the integer at RVA `0x1FD6430`, and
uses the smaller truncated quotient as both loop dimensions. Address Library ID
`359421` resolves to `0x1FD6428`; pinned NGIO-NG reads `ID 359421 + 8` as
`iMinGrassSize` and writes the public `iMinGrassSize:Grass` setting.

At the default value 20, captured position ranges `32`, `30`, and `40` produce
dimensions `8`, `8`, and `6`. An isolated change to `iMinGrassSize=50` produces
dimension five for all three, exactly matching `trunc(256/50)`. Each dimension
creates a square nested grid; cell centers are evenly spaced across the
256-unit full width and XY jitter spans one half-cell on each side.

**Consequence:** `iMinGrassSize` is now proven to cap candidate-grid density,
not multiply the later probabilistic density gate. `BuildGrassCandidateGrid`
reproduces the positive-input formula and float widths offline. F-040 and F-041
resolve packed-block and within-cell patch origins; malformed position-range
behavior remains unresolved.

## F-040 - Packed XY is relative to a signed twelve-cell block

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded ID `15381`
instructions, 64 runtime pack pairs, and standalone regression tests

The first two candidate-context integers are cell coordinates. Skyrim divides
each by 12 with signed truncation toward zero, multiplies the quotient by 12,
then converts that block cell to a world origin using 4096 units per cell. It
subtracts this origin before binary16 packing.

Captured context `(2,-14)` therefore selects block cell `(0,-12)` and origin
`(0,-49152)`. Every one of the 64 captured world/packed XY pairs differs by that
exact origin. The first world candidate `(8416,-57172)` becomes block-local
`(8416,-8020)`, matching the first committed record.

**Consequence:** the packed record's previously unexplained Y rebase is now
resolved, including the important negative-coordinate truncation rule.
`ComputeGrassBlockOrigin` and `RebaseGrassCandidate` implement it offline. The
CGID container fields that identify and group these 12-by-12 blocks remain
unknown.

## F-041 - LAND alpha vertices define an ordered 256-patch cell traversal

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded IDs `15372` and `18756`,
bounded runtime values, and standalone regression tests

Helper ID `18756` converts VTXT position `p` into `row=p/17` and
`column=p%17`. It adds 128 units per row/column, plus 2048 units on X for odd
quadrants and on Y for quadrants 2/3, to the LAND cell's 4096-unit origin.
Caller ID `15372` starts both indices at manager offset `+0x70`, advances them
by twice that value while each remains below 16, and subtracts manager
half-extent `+0x78` from the helper's XY result.

Private `GrassOracle 0.3.31` run `20260817T053045Z` directly confirmed
`vertex-inset=1`, `half-extent=128`, and first patch base `(8192,-57344)` for
cell `(2,-14)`. Y advances through eight 256-unit bases before X advances;
four quadrants therefore produce 256 ordered 256-by-256 patches covering the
4096-unit cell. The run retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

**Consequence:** candidate base construction and within-cell patch order no
longer require Skyrim for the confirmed domain. The offline core reproduces
the exact LAND vertex transform and full patch list; the remaining candidate
unknowns are the surface/constraint operations inside each patch.

## F-042 - Surface fallback selects neighboring exterior cells by floor division

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded fallback
wrappers IDs `13344`, `13345`, and `13346`, plus standalone regression tests

Each wrapper converts each finite world XY float to its mathematical floor,
then to a signed exterior CELL coordinate by 4096-unit floor division. This is
not C++ truncation toward zero: world `-1` selects cell `-1`, `-4096` remains
`-1`, and `-4096.5` selects `-2`. The wrappers then look up that cell and accept
only engine cell-state values 3 through 7 before dispatching to the underlying
surface operation; individual wrappers add further loaded-data checks.

The first captured candidate `(8416,-57172)` therefore resolves to exterior
cell `(2,-14)`, matching its LAND ownership. `ComputeExteriorCellCoordinate`
and its XY counterpart reproduce the finite 32-bit input domain and explicitly
reject nonfinite/out-of-range values.

**Consequence:** cross-cell surface fallback can select the correct neighboring
CELL offline, including at negative boundaries. The deeper calls reached after
cell lookup—and the complete output contract of LAND surface helper ID
`18772`—remain unresolved rather than approximated.

## F-043 - The observed LAND normal outputs use the descriptor-selected VNML vector

**Status:** Confirmed for the 16 bounded diagnostic calls observed on Skyrim
`1.6.1170.0`; the complete selection contract remains Unknown

A temporary post-call diagnostic at candidate-function RVA `0x203CBC` recorded
both normal output buffers produced by LAND surface helper ID `18772`. For all
16 logged calls the two buffers were identical, and each matched the normalized
signed three-byte VNML vector addressed by the descriptor's selected index at
`+0x3C`. For the first descriptor that index is 19; its raw vector
`(-5,5,126)` normalizes to
`(-0.0396201986,0.0396201986,0.998429006)`, matching the logged engine output
and the first accepted-candidate normal within float precision.

An ordinary checkerboard interpolation of surrounding VNML vectors instead
produced `(-0.0215286,0.0785256,0.99668)` and was therefore rejected. The
temporary `0.3.33` hook also changed the overall canonical placement digest, so
it and the provisional sampler were removed; `0.3.34` restored the established
digest.

**Consequence:** this diagnostic established that a visually plausible
interpolated normal could not be substituted. F-044 subsequently resolves the
primary grass descriptor/selection path; other flags, surface outputs, borders
outside the owning LAND, and fallbacks remain outside this diagnostic.

## F-044 - The primary grass path selects the nearest triangle VNML vertex

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded IDs `18754`,
`18794`, and `18829`, five exact stock LAND/captured-normal comparisons, and
standalone regression tests

ID `18754` owns exact boundaries on their lower interval. It divides the
inclusive 4096-unit cell into four 2048-unit quadrants, then each quadrant into
16-by-16 checkerboard squares with 128-unit spacing. For lower-left vertex
`v00`, the ordered triangle positions are:

```text
even square: [dx <= dy ? v01 : v10, v00, v11]
odd square:  [dx + dy > 128 ? v11 : v00, v10, v01]
```

The grass caller supplies flag bit `4`. That path selects the nearest of the
three positions by squared XY distance and preserves the earlier descriptor
position on a tie. Exact 128-unit world vertices use a direct-index shortcut.
The selected 17x17 quadrant position is written at descriptor `+0x3C`.

Quadrant positions map into the overlapping 33x33 VNML grid with 16-vertex X/Y
offsets for right/top quadrants. For the first candidate, local triangle
`[19,18,36]` selects 19, which maps to global vertex 35. Signed VNML
`(-5,5,126)` normalizes to the captured engine normal. Four additional captured
positions now match the standalone result exactly. The last-bit rule is to
pre-scale signed bytes by `1/127`, form the squared length in XYZ order, compute
one reciprocal length, and multiply each component by that reciprocal.

**Consequence:** primary in-cell LAND grass normals no longer require Skyrim.
`BuildLandscapeGrassDescriptor`, `ResolveLandscapeVertexIndex`, and
`SampleLandscapeGrassNormal` implement the confirmed path. F-045 subsequently
resolves the captured color output; non-primary flags and the
neighboring/non-LAND fallback paths remain unresolved.

## F-045 - The primary surface color is selected VCLR scaled to opaque RGBA

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded helper ID
`18795`, four stock LAND/captured-output comparisons, one missing-VCLR loaded
plane, and standalone tests

ID `18795` receives the descriptor quadrant and selected position at `+0x3C`.
With loaded LAND data, it indexes the four 289-vertex quadrant copies, reads
three unsigned VCLR bytes, converts them to float, multiplies each by the stored
single-precision `1/255` constant, and writes alpha `1.0`. The helper does not
interpolate colors.

The multiplication order matters. Byte 254 becomes float bits `0x3F7EFF00`, or
`0.9960784912109375`; direct single-precision `254/255` produces the adjacent
lower float. The first captured candidate produces `(1,1,1,1)`, and three more
diagnostic-prefix positions reproduce either that value or the captured
`254/255`-scaled value exactly in all four channels.

**Consequence:** `SampleLandscapeGrassColor` now reproduces the primary VCLR
output without Skyrim. Vanilla LAND `00009FD1` has VNML and grass-linked
textures but no VCLR; its loaded `4*289*3` color plane contained 3,468 bytes of
`0xFF`, SHA-256
`95dde94ea1c9460b070e59d95cb90e17d8fa0daf78a70c79f0595cc03ae76cd4`.
The `LandscapeRecord` overload therefore returns opaque white for missing VCLR
after validating that the sample lies within the LAND extent. The separate
null-loaded-object default remains unnecessary for a decoded offline LAND.

## F-046 - The first accepted candidate composes decoded LAND density and RNG exactly

**Status:** Confirmed for the controlled Skyrim `1.6.1170.0` prefix by complete
loaded IDs `15372`, `15381`, `18723`, and `18758`, captured RNG results, decoded
stock records, and standalone regression tests

The caller samples a row-major 3x3 neighborhood around each interior 17x17 LAND
patch anchor. A numbered ATXT layer selects one of six interleaved runtime alpha
bytes; the base layer is `1 - sum(first five bytes)/255`. The resulting texture
coverage is converted into the already-confirmed density mask and bilinearly
sampled at candidate-grid centers.

ID `15381` multiplies sampled density by exact `32768.0f` and truncates it. A
zero threshold consumes no random number; otherwise an engine draw bounded by
`0x7FFF` must be below that threshold. Passing candidates consume two draws
bounded by `0xFFFFFFFF`, center them around zero, scale by candidate cell width,
add the patch base, subtract the signed 12-cell block origin, and round-trip each
coordinate through binary16 before restoring world XY.

For the first RockGrass patch, decoded LAND `0000A772` has density grid
`[0,0,0; 0,0,0; 0,0,0.4]`. Seed `0xFFFFFFE4` first accepts column 7, row 5 at
density `0.13125`, threshold 4300, density draw 1378, and XY draws 355425332 and
1799048638. The standalone result is packed `(8416,-8020)` and world
`(8416,-57172)`, matching the captured candidate exactly.

**Consequence:** the primary texture-to-accepted-XY prefix no longer requires
Skyrim. Primary LAND height/normal/color, missing-VCLR behavior, slope, water
gates, accepted-tail arithmetic, and complete 16-word composition are also
standalone. Remaining work begins at effective neighbor/fallback surface
selection, unsupported fallbacks, orchestration/order, and production patch
construction rather than an invented candidate distribution. The container
framing itself is resolved in F-048.

## F-047 - Slope and water constraints are deterministic standalone math

**Status:** Confirmed for Skyrim `1.6.1170.0` by the complete candidate and
caller bodies, bounded runtime table/initializer capture, exact 512-value
reconstruction, public `TESGrass` layout, and standalone tests

The caller copies `TESGrass::GetDistanceFromWaterLevel`,
`GetUnderwaterState`, `GetMinSlopeDegrees`, and `GetMaxSlopeDegrees` directly
into candidate-context offsets `+0x30..+0x40`. Public states 0 through 5 select
the six decoded branches below, where `W` is water level and `D` is distance;
states 6 and 7 skip this height filter:

```text
0 AboveOnlyAtLeast: Z >= W-D
1 AboveOnlyAtMost:  W <= Z <= W+D
2 BelowOnlyAtLeast: Z <= W-D
3 BelowOnlyAtMost:  W-D <= Z <= W
4 BothAtLeast:      Z <= W-D or Z >= W+D
5 BothAtMost:       W-D <= Z <= W+D
6/7:                no candidate-height rejection here
```

Slope degrees are multiplied by float `1.422222137451171875`, truncated, and
masked to 512 entries. The table is not a host `std::cos` call: Skyrim builds it
once from a float angle accumulator stepped by `0x3C490FDB`, then uses its
paired sine/cosine range reduction and polynomial. The standalone initializer
reproduces all 512 captured float bit patterns, including accumulated drift.
Normal Z is accepted inclusively between the cosine of maximum slope and the
cosine of minimum slope. The captured 0-to-40-degree form uses lower value
`0x3F45E407`; normal Z `0.998429006` passes.

**Consequence:** the compiler can enforce these constraints without Skyrim and
without embedding the captured table. Strict floating-point contraction is
disabled so the documented operation order remains stable across builds.

## F-048 - CGID is a packed type/patch/instance stream

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded native reader/writer
bodies, a private stock fixture, byte-exact standalone round trip, and an
independent published cache corpus

The file begins with a grass-type count. Each type stores a NUL-inclusive model
path, GRAS wave period, runtime FormID, three grass flag bytes, and patch count.
Each packed patch stores center and half-extents, a raw instance auxiliary,
instance count, halfword stride, and `count*stride` little-endian words. Current
files use stride 16, matching the confirmed 32-byte instance payload.

The private Tamriel fixture is 250,410 bytes with 7 types, 29 patches, and 7,781
instances. `OfflineGrassCore 0.1.6` consumes it to exact EOF and re-encodes every
byte identically. Its strict reader also accepted 128 independent files; the 14
rejections were each two valid documents concatenated and are intentionally
reported as trailing data.

The cache leaf name is independently fixed as
`{WRLD EDID}x{X:04}y{Y:04}.cgid`: the native fixture uses
`Tamrielx0002y-014.cgid`, while NGIO uses the same minimum-width coordinate
format and intercepts `.gid` as `.cgid`. The standalone builder preserves wider
signed int32 values and rejects EDIDs containing traversal/path syntax or
control bytes before a filesystem path can be formed.

The native path constructs `instance_aux` as geometry member `+0x178` times the
patch instance count with wrapping 32-bit arithmetic. F-052 establishes that
this is the instance-group triangle-total slot and that Skyrim's grass
conversion constructor leaves its per-mesh factor uninitialized. The codec
preserves existing bytes losslessly; a new writer policy remains pending.

**Consequence:** cache framing, exact size arithmetic, and full/light runtime
FormID encoding no longer require Skyrim. Production generation remains gated
by complete placement, ordering, and confirmed construction of all patch fields.

## F-050 - The accepted-instance tail is exact standalone float math

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded candidate-tail code,
captured RNG draws, pre-pack floats, committed words, and standalone tests

After acceptance, word 3 begins with ordered terrain color
`(R*0.31 + G*0.37) + B*0.32`. A full-width random draw `d` produces
`((float(d)*2^-33 - 0.25)*colorRange) + (1-colorRange)`. The product is clamped
to zero below and `0.99` at or above one. The first white sample and draw
`3329281601` produce `0.91375792` and half word `0x3B4F` exactly.

Rotation always consumes the next draw. Skyrim uses
`s=float(d)*2^-31-1` and positive `c=sqrt(1-s*s)`, not a uniform random angle.
The default serialized matrix is `[s,-c,0, 0,c,s, 0,1,0]`. Fit-to-slope chooses
a provisional tangent from the least absolute normal component (ties X then Y),
normalizes above epsilon `1e-6`, constructs the second basis as
`-cross(N,U)`, rotates both bases with `s/c`, and writes the engine's confirmed
nine-value permutation. The first captured normal/draw reproduces all nine
committed half words exactly.

Height always consumes the third draw and stores
`(float(d)*2^-31-1)*heightRange`; the first result packs as `0x30E5`. Fit mode
does not consume another draw. Uniform-scale and vertex-lighting flags do not
branch in this candidate body.

**Consequence:** all 16 packed instance words are structurally and
arithmetically known for an accepted primary-LAND candidate. Remaining placement
work is upstream surface/fallback selection, orchestration/order, and CGID patch
assembly rather than per-instance tail approximation.

## F-051 - Effective exterior-cell water follows land-data inheritance

**Status:** Confirmed by pinned CommonLibSSE-NG source, Mutagen/xEdit schemas,
focused standalone tests, and a complete stock two-plugin plan

`TESObjectCELL::GetExteriorWaterHeight` returns negative FLT_MAX when DATA lacks
`HasWater` or contains `IsInteriorCell`. Otherwise it returns XCLW only when the
float is strictly below `2147483600.0f` (`0x4F000000` after float rounding).
Absent XCLW, maximum-float `Default`, NaN, and any other value failing that
comparison fall back to the owning WRLD.
If that pointer is null, the CELL function returns negative FLT_MAX; the
offline result preserves that value while additionally reporting
`missing-worldspace`.

`TESWorldSpace::GetDefaultWaterHeight` then follows `parentWorld` while the
current WRLD has PNAM bit 0 `kUseLandData`, finally returning that WRLD's DNAM
water height. It does not test the separately named bit 3 `kUseWaterData`.
Tests cover both bits independently and a multi-level chain.

The offline graph adds explicit statuses for input states the pointer-based
runtime function cannot safely represent: missing CELL DATA, worldspace,
parent, or DNAM, plus parent cycles. Valid-path arithmetic and comparisons are
unchanged. The `Skyrim.esm` plus `Update.esm` plan resolves 689 literal CELL
heights, 14,955 WRLD/default heights, and 4 no-water cells across all 15,648
jobs, with zero unsupported statuses.

**Consequence:** CELL water-state filtering can now receive the same effective
height selected by the runtime path without launching Skyrim. CLI events retain
raw flags/heights, raw and resolved parent provenance, effective height, status,
and source WRLD so modlist-specific failures remain diagnosable.

## F-052 - Skyrim emits grass group triangle totals from an uninitialized member

**Status:** Confirmed for Skyrim `1.6.1170.0` by the loaded grass-type loader,
conversion constructor, geometry-copy helper, ordinary constructor, group
builder, and visible-triangle virtual; pinned record/NIF schemas independently
exclude an asset field with the captured value

Address Library ID `15383` allocates a 0x1A0-byte
`BSMultiStreamInstanceTriShape` and calls ID `76314` with the loaded stock
`BSTriShape`. ID `76314` constructs the instance-group array and initializes
neighboring derived members but never writes `+0x178`. Its ID `70649` copy helper
copies the NIF-backed `BSTriShape` triangle and vertex counts only between the
base halfwords at `+0x158/+0x15A`. In contrast, ordinary constructor ID `76313`
explicitly zeros the qword beginning at `+0x178`.

ID `76323` later reads the untouched `+0x178` dword, multiplies it by group
instance count with 32-bit wrapping, and stores it at `InstanceGroup +0x48`.
That exactly explains the private RockGrass factor `0x029D029C` and all of its
patch values, including `404 * 0x029D029C = 0x1FC81E30`. The same fixture's
other types retained zero. The stock Rock NIF itself contains one `BSTriShape`
with 54 triangles and 47 vertices, and does not contain the factor bytes.

The pinned CommonLib commit names the source member only `unk178`. A newer
CommonLib commit `c995197d85a2d91547548978e91c79913264077a`, inspected solely as
corroborating reverse-engineering, labels it `meshTriCount`, labels group
`+0x48` as `triCount`, and defines the serialized 36-byte `GroupHeader` field as
`triCount`. Loaded code independently establishes the data flow: the visible
triangle-count virtual sums this group field, while `AddGroup` sizes the
instance buffer from instance count and stride instead.

**Consequence:** Skyrim's emitted bytes cannot be reproduced byte-for-byte from
the modlist or NIF because they depend on allocator-provided object bytes. This
is not an asset prerequisite and does not justify emulating heap history. The
shipping policy remains deliberately unresolved: compare otherwise identical
caches using canonical zero and intended `NIF triangle count * instance count`
through native loading, visible-count accounting, and rendered output before
choosing either value.

## F-053 - CGID publication can be validated before becoming visible

**Status:** Confirmed by standalone filesystem tests

The core writes encoded bytes to an exclusively created sibling temporary file,
flushes and closes it, then rereads it as a regular file. Publication requires
exact staged-byte equality, strict decode to EOF, exact `MeasureCgid`, a
byte-identical semantic round trip, and equality with a fresh encoding of the
expected document. A failure at any step removes the temporary and leaves an
existing final file unchanged or an absent final file absent.

Create mode atomically refuses an existing final path. Explicit replace mode
atomically replaces only a regular destination. Directories, symlinks, and
other non-regular destination types are rejected and never removed.

**Consequence:** completed cache bytes cannot become visible under their final
name before structural and byte-exact validation. Placement accuracy remains a
separate prerequisite; safe delivery does not promote incomplete generation
logic to production status.

## F-054 - The grass texture threshold is an ordinary INI setting with default zero

**Status:** Confirmed for Skyrim `1.6.1170.0` by the loaded density builder,
stock executable data, the pinned Address Library, and pinned CommonLib layout

The loaded ID `18758` builder reads float RVA `0x1FD88C0`, clamps it to at least
zero, and replaces inputs above one with `0.9f`. In the stock executable, that
RVA is the `+0x8` data member of a 0x18-byte setting object beginning at
`0x1FD88B8`. Its compiled data is zero and its `+0x10` name pointer resolves to
the exact string `fTexturePctThreshold:Grass`.

The object's vtable is RVA `0x1775178`. The audited Address Library maps that
address to ID `187079`, which pinned CommonLib names
`SettingT<INISettingCollection>`. The separate
`SettingT<INIPrefSettingCollection>` vtable resolves to `0x1777928`, excluding
the preferences collection. The public setting is therefore exactly
`[Grass] fTexturePctThreshold`, with compiled default `0.0f`, through the
ordinary INI collection rather than a GMST or SkyrimPrefs setting.

**Consequence:** the offline core can expose the exact key, section, and default
without hard-coding an alias or requiring Skyrim. The remaining configuration
unknown is only `Skyrim.ini` versus `SkyrimCustom.ini` precedence; production
input resolution must not guess it before the sentinel experiment.

## F-055 - Primary flags-5 surface composition uses one LAND descriptor

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded IDs `18754`,
`18772`, `18774`, `18793`, `18794`, and `18795`, runtime captures, the
missing-VCLR loaded plane, and standalone regression tests

The grass caller supplies flags `5` to ID `18754`. Descriptor offsets `+0x40`,
`+0x44`, and `+0x48` are the three ordered triangle vertex positions; all three
feed ID `18793` for checkerboard triangle height. This corrects the provisional
interpretation that they selected separate surface outputs. Offset `+0x3C` is
the nearest selected vertex and feeds both ID `18794` for normalized VNML and
ID `18795` for VCLR. ID `18772` copies that selected VNML into both normal
outputs. Missing decoded VCLR is opaque white, as independently established by
the loaded all-`0xFF` color plane.

The pure `ComposePrimaryLandscapeSurface` helper builds one descriptor and
returns a structured result containing height, both normals, color, fallback
provenance, and explicit status. Missing VHGT and VNML are errors. The exact
inclusive maximum remains on the owning LAND. A position beyond that extent is
reported as outside the owning LAND; it is never silently clamped.

Complete ID `18774` confirms the neighboring flags-5 normal path. Flag bit `1`
materializes the selected `+0x3C` vertex XY at `+0x30/+0x34`; ID `18774`
recognizes that exact pair, samples the selected VNML through ID `18794`, and
copies it to both outputs before the generic interpolation branches. The pure
owning-first normal resolver therefore preserves the inclusive maximum and then
floor-selects only an explicitly supplied neighbor LAND. Missing/non-LAND
neighbors remain explicit failures.

**Consequence:** confirmed primary grass composition and cross-cell flags-5
normal selection no longer require Skyrim. The primary height/color helper
remains owning-only, keeping record lookup and broader fallback orchestration
outside this accuracy-critical primitive.

## F-056 - CGID groups are quadrant flushes split by mesh index capacity

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded IDs `15372`, `15383`,
`15385`, `76318`-`76320`, `76323`, and `77298`, the pinned NGIO patch source,
the private stock fixture, and standalone regression tests

Caller ID `15372` calls ID `15383` at RVA `0x201905`; ID `15382` is the
preceding density/interpolation predicate and is only the established end
boundary of candidate ID `15381`. ID `15383` creates or retrieves the grass
shape. The caller appends a dynamic type entry on that shape pointer's first
encounter, before candidate acceptance. ID `18758` supplies at most sixteen
parameters per spatial patch in base-list then numbered-layer `0..5` order.

Accepted records accumulate per type across all 64 Y-inner/X-outer spatial
patches of a quadrant. The caller flushes every active type only after the
quadrant, then advances through quadrants `0..3`. `DoneAddingInstances` splits
the staged records into sequential capacity-sized chunks and appends their
group indices. Thus a CGID patch is a geometry group, not a one-to-one LAND
patch: it can cross spatial-patch boundaries but cannot cross a quadrant flush.
Zero accepted records produce no group, while the already-created type remains
serializable with zero patches.

ID `77298` returns the smaller of `floor(65535/(triangleCount*3))` and
`floor(65535/vertexCount)`, using source `BSTriShape +0x158/+0x15A`. RockGrass's
54 triangles and 47 vertices give 404. The fixture's 923 first-quadrant Rock
instances split exactly `404/404/115`; all four quadrant totals explain all
nine Rock patches.

For every chunk, ID `76323` restores the shape's block origin on X/Y, scans
decoded XYZ, expands each lower/upper bound by the universal `30.0f` passed by
ID `76320`, and stores center plus half extent. Every one of the fixture's 29
groups matches those bounds exactly. The standalone
`BuildCgidPatchesForFlushedBatch` helper preserves input order, performs the
same capacity split and ordered float construction, emits no empty group, and
computes the wrapping auxiliary per chunk. `ComputeCgidGroupCapacity` reproduces
ID `77298` and rejects the engine's divide-by-zero mesh inputs explicitly.

Pinned NGIO-NG `src/Hooks.cpp:340-382` selects a duplicate shape once current
staging reaches 128 KiB and NOPs ID `15385 + 0x68` so the hash map accepts the
duplicate key. Such a new shape becomes another type entry at its first
traversal occurrence; the mesh-derived group capacity itself is unchanged.

**Consequence:** type insertion order, quadrant flush boundaries, sequential
group splitting, bounds, empty-group behavior, and the group-capacity formula
are standalone. Complete surface placement and the deterministic triangle-total
writer policy remain separate production gates.

## F-057 - LAND grass parameters follow fixed effective slots and ordered GNAM links

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded IDs `18703`,
`18758`, `18842`, and `18845`, caller ID `15372`, the private stock fixture, and
standalone regression tests

The LAND loader parses the winning record in subrecord order but does not retain
that order as placement order. BTXT writes `defQuadTextures[quadrant]` and ATXT
writes `quadTextures[quadrant][layer]`; a later subrecord for the same fixed slot
overwrites the earlier pointer. The runtime clamps an ATXT layer above five and
marks the record bad. The standalone effective-layout builder rejects that
malformed input rather than silently changing it.

For every patch anchor, ID `18758` visits the current quadrant's base texture,
then alpha slots zero through five. ID `18842` appends each non-null repeated
LTEX GNAM to the tail of `TESLandTexture::textureGrassList`; ID `18845` returns
that list at offset `+0x40`. Duplicate GNAM links therefore remain in source
order. An alpha slot is skipped unless at least one byte in its 3x3 anchor
sample is greater than `25`; equality is inactive.

The builder uses one 16-entry array across all seven possible texture slots. Its
per-texture counter starts at zero and stops only when `localCount > setting`,
so value two admits three non-null links. The total-cap test runs first and
stops all later links once 16 parameters exist.
`SelectLandscapeGrassLinksForAnchor` reproduces that order and check order. Each
result retains the GRAS FormKey, null-for-base or alpha-slot provenance, and its
original GNAM ordinal, so duplicate occurrences are not collapsed and their
different density-grid sources remain recoverable.

Compile planning now resolves only effective fixed texture slots, composes them
with the confirmed quadrant/X/Y 256-anchor traversal, and reports overwritten
declarations, inactive-alpha links, selected parameter occurrences, and both
cap categories. Its worldspace/Y/X job sort is explicitly labeled a
deterministic offline scheduling policy; it is not claimed as Skyrim's native
multi-job order.

Missing nonzero texture FormIDs are fixed-slot null writes, not load failures or
ATXT defaults. Loaded ID `18703` stores the resolved/cast BTXT or ATXT pointer
even when null, diagnoses it, and continues to a successful LAND return; only a
literal ATXT FormID zero selects the global default pointer. Loaded ID `18758`
tests each base/alpha slot for null before ID `18845`, GNAM traversal, and local
or total parameter counts. Thus the 101 official references to nonexistent
`skyrim.esm:000844` are safely absent for placement while remaining visible
diagnostics. Their declarations still participate in last-write order so an
unresolved later declaration correctly erases an earlier valid slot.

**Consequence:** raw LAND subrecord vectors, sorted maps, and distinct-type sets
must not drive placement. The selector is a generation-ready ordered input seam;
surface composition and native cross-job RNG interleaving remain separate.

## F-058 - Asset resolution uses canonical virtual keys and explicit source order

**Status:** Confirmed as the standalone core boundary by focused cross-platform
normalization, in-memory, and temporary loose-directory tests

GRAS MODL paths are normalized before filesystem access to a slash-separated,
ASCII-case-folded key below `meshes/`. Absolute and drive paths, traversal,
empty components, control bytes, invalid drive syntax, and the bare virtual
root fail before a provider runs. The original GRAS model string remains
unchanged for later CGID metadata; normalization is an asset-lookup operation.

Providers return bytes together with source kind, caller-supplied source name,
and the exact source-relative location. Ordered resolution is first-wins, a
clean miss advances to the next provider, and a provider error stops resolution
instead of silently selecting a lower layer. The loose provider snapshots only
the direct `meshes` tree, does not follow symlinks, and reports host paths that
collide under the canonical case fold.

**Consequence:** BSA, MO2/Vortex, and NIF adapters can be added without changing
path safety or precedence semantics. F-059 now supplies the bounded BSA-v105
reader; the caller still needs an authoritative source order and a NIF metadata
adapter.

## F-059 - Named Skyrim SE BSA entries share the ordered asset boundary

**Status:** Confirmed by pinned BSA format sources and project-authored v105
archive regression fixtures

Skyrim SE version-105 BSAs store a 36-byte header, 24-byte folder records,
byte-length-prefixed folder names, 16-byte file records, and one ordered
NUL-terminated filename per file record. The standalone source validates those
tables and their declared totals before exposing any entry. Only named paths
below `meshes/` enter the canonical case-folded index, and collisions fail the
whole source instead of choosing a host-dependent winner.

Effective compression is the archive default XOR file size bit 30. Stored size
excludes that flag but includes any embedded-name prefix and, for compressed
files, the four-byte decoded-size word. Embedded names are bounded,
NUL-terminated, and skipped. Uncompressed payloads are returned byte-exactly.
Compressed payloads use an LZ4 frame and must decode to the declared size under
the configured allocation ceiling.

LZ4 is optional at compile time but never selected from an unpinned system
fallback. The offline manifest pins vcpkg and LZ4 `1.10.0`; a build without that
target indexes the same archive but returns a terminal unsupported error when a
compressed winning entry is requested.

A bounded private stock check independently exercised both outcomes. The normal
build resolved RockGrass in `Meshes1` and returned the designed unsupported
status with zero bytes. A temporary build using signature-verified matching LZ4
1.10.0 headers/runtime decoded the same entry wholly in memory to 2,501 bytes;
its SHA-256 exactly matches the independently recorded NIF asset. The check
extracted and retained nothing.

**Consequence:** base-game and mod BSA bytes no longer require extraction before
the NIF adapter. The compiler still needs a caller-supplied authoritative loose
and archive order, and exact NIF root-child geometry metadata remains the next
asset gate.

## F-060 - Offline base-LAND placement reproduces the captured CGID payload

**Status:** Confirmed for the primary owning-LAND path by the loaded
Skyrim `1.6.1170.0` call chain, focused standalone tests, the full stock
Skyrim-plus-Update corpus, and a byte-order digest comparison with the private
Tamriel fixture

`CompileBaseLandCell` composes the closed runtime path in its native order:
one wrapping coordinate-product RNG seed; quadrant/X/Y anchor traversal;
base then alpha-slot/GNAM parameter selection; candidate column then row;
density, X, and Y draws; cached primary LAND flags-5 surface composition;
water then slope rejection; and lighting, rotation, then height draws for each
accepted 16-word record. Type encounters and every parameter-call boundary are
retained even when their accepted vector is empty.

The core deliberately returns lossless logical parameter batches rather than
premature CGID types. Stock `AddInstances` would atomically drop a batch that
reaches its strict 256 KiB staging limit, while NGIO creates duplicate
shape-backed types after 128 KiB. Asset resolution and shape identity are
therefore required before choosing the NGIO split; a successful logical result
never hides discarded instances.

The opt-in two-plugin run visited 88,939,406 candidates and accepted 13,600,394
instances across all 15,648 ready cells in about five seconds. The 101 malformed
official LTEX references remain counted across 37 cells but follow Skyrim's
confirmed last-write-null and no-parameter behavior. For Tamriel cell
`(2,-14)`, LAND `Skyrim.esm:00A772`, it produced 7,781 instances in the exact
seven-type order. Per-type totals are `2707,1652,1235,839,265,826,257`, and the
Rock quadrant totals are `923,942,775,67`. A defined little-endian FNV-1a pass
over each logical type's packed words equals the same pass over the decoded
fixture patches for all seven types. This proves packed payload content and
order equality; the digest is a regression diagnostic, not a cryptographic
authenticity claim.

The five-base-master run made 52,179 of 52,183 cells ready. Four Soul Cairn LAND records have
selected grass candidates but no VHGT and stop with explicit
`missing-height-data`; none are flattened or silently skipped. Final CGID
publication remains gated by archived NIF metadata, NGIO duplicate-type
inputs, validation of duplicate hash traversal on a dense fixture, and the
triangle-total compatibility experiment. A pure assembler now covers the
deterministic first-created-shape policy: explicit mesh counts, NGIO's 128 KiB
duplicate threshold, lossless 256 KiB append rejection, exact capacity chunks,
quadrant flushes, bounds, and an explicitly requested canonical-zero total.

## F-061 - Soul Cairn missing-VHGT surface is an initialized-data question

**Status:** Confirmed for the four winning records, the ID `13344`/`18754`/
`18763` control-flow boundary, and the complete ID `18788` initializer plus
its bounded direct initialization callees

The five-base-master placement pass isolates exactly four
`missing-height-data` cells in Dawnguard WRLD `001408`, EDID
`DLC01SoulCairn`:

| Cell coordinates | Winning CELL | Winning LAND | LAND layers |
| --- | --- | --- | ---: |
| `(7,8)` | `Dawnguard.esm:0127C4` | `Dawnguard.esm:00C0D9` | 3 |
| `(8,8)` | `Dawnguard.esm:0127C3` | `Dawnguard.esm:00C143` | 2 |
| `(9,8)` | `Dawnguard.esm:01270E` | `Dawnguard.esm:00C0CD` | 6 |
| `(9,9)` | `Dawnguard.esm:012706` | `Dawnguard.esm:00C0CE` | 2 |

**Confirmed record evidence:** all four LAND records have `DATA=0x1C`, one or
more texture layers, and no VHGT, VNML, or VCLR. Pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` identifies bit `0x001` as
`Has Vertex Normals/Height Map`, bit `0x004` as `Has Layers`, and bit `0x010`
as `Auto-Calc Normals` at `Core/wbDefinitionsTES5.pas:7888-7902`. These are
therefore intentional auto-normal records with the height/normal-present bit
clear, not truncated VHGT data. HearthFires and Dragonborn do not master
Dawnguard, so neither can override these Dawnguard forms.

Soul Cairn's winning WRLD has explicit DNAM `(land=0.0f, water=-10000.0f)`,
WNAM `Skyrim.esm:00003C`, and PNAM `0x0004`. Bit `0x0001` `kUseLandData` is
clear, so the local `0.0f` is its effective land default. Pinned xEdit labels
the two DNAM floats at `Core/wbDefinitionsCommon.pas:9723-9734`; pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`
places `defaultLandHeight` at `TESWorldSpace+0x210` in
`include/RE/T/TESWorldSpace.h:200-221`.

**Confirmed runtime boundary:** complete loaded ID `13344` floor-selects the
exterior CELL at the queried world XY, obtains that CELL's LAND, and tail-calls
ID `18763`. Complete ID `18754`, called by ID `18763`, requires non-null
`loadedData` and inclusive LAND XY extents but never tests OBJ_LAND bit
`0x001`. An in-bounds query on one of these records therefore succeeds the
descriptor. ID `18763` then reads three values from the owning LAND's inline
height plane and adds `LoadedLandData+0x49C0`; it reaches its explicit WRLD
default-land-height branch only when descriptor construction fails. Pinned
CommonLibSSE-NG defines the inline arrays and offsets at
`include/RE/T/TESObjectLAND.h:62-82`.

Consequently, borrowing an arbitrary neighboring LAND is not exact. Several
adjacent Soul Cairn records also omit VHGT/VNML, including LAND `00C0CB`,
`00C0CC`, `00C0DA`, and `00C148`; other surrounding LANDs have their own
height maps. The wrapper selects a neighbor only because the queried XY floors
to that neighbor's CELL, not as a missing-VHGT recovery rule.

**Confirmed initializer:** complete ID `18703` calls ID `18788` at RVA
`0x2ACF00` before it parses DATA or VHGT. The isolated `GrassOracle 0.3.42`
capture used the private Address Library copy with SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452` and
bounded ID `18788` through ID `18789` (`0x2ACF00..0x2AD0E0`, `0x1E0` bytes).
Only direct callees with complete audited bounds were added: ID 18802
(`0x2AEC50..0x2AEF00`), ID 18960 (`0x2B69F0..0x2B6A20`), ID 20483
(`0x3077A0..0x3077F0`), and the six-byte ID 109694 thunk
(`0x153CF48..0x153CF4E`). Raw bytes remain only under ignored
`captures/private/20260821T022421Z/` and `captures/private/20260821T022739Z/`.

ID 18802 explicitly initializes the `0x49D0`-byte LoadedLandData allocation,
including height extents `(+FLT_MAX,-FLT_MAX)`, the `+0x49B8` coordinate storage,
and base height `+0x49C0=0`. ID 18960 copies the parent CELL's XCLC
coordinates to `+0x49B8/+0x49BC` or zeros both. ID 18788 writes the selected
WRLD default land height to all four 289-float planes at `+0x20`, fills all
four packed-normal planes at `+0x3AD4` with `[0,0,127]`, fills all four color
planes at `+0x2D48` with white, and clears all four percent planes. ID 20483's
complete body establishes the audited WRLD default-height input path; the
pinned Soul Cairn WRLD contract supplies `0.0f`. These writes are direct
evidence, not allocator or neighbor inference.

The offline primary-LAND path now applies this exact initialization only when
the winning serialized LAND, CELL, and WRLD definitions all have canonical
Dawnguard source provenance, and only for the four pinned keys/coordinates/
layer counts and `DATA=0x1C` records with no VHGT/VNML/VCLR. The effective WRLD
must have DNAM land-height bits `0x00000000`, raw WNAM `0x0000003C`, resolved
parent `Skyrim.esm:00003C`, and PNAM flags `0x0004`. Source-plugin-encoded IDs
are compared by local ID only after these provenance and effective-state guards
pass. Winning overrides and other variants remain `missing-height-data`.

**Validation consequence:** the five-base-master compile now reports all
52,183 cells ready and zero placement failures. The four former failures
produce evidence-backed ready primary-LAND output. Every placement field for
the other 52,179 cells is unchanged against the pre-fix baseline; standard and
pinned-LZ4 runs agree on the resulting complete summary.

## F-062 - Explicit settings provenance hashes the parsed byte snapshot

**Status:** Confirmed by standalone file/SHA regression tests and emitted
schema-1 CLI output

Every explicit INI is opened once and measured through that open handle. One
bounded read requests the measured bytes plus a sentinel byte; short input and
growth/trailing input are rejected. The resulting owned byte string is both the
only parser source and the only SHA-256 source. Ordered load metadata and
`settings-input` events expose its exact byte count and lowercase digest.

The internal dependency-free SHA-256 implementation matches the standard empty
and `abc` vectors. Temporary-file tests verify caller order, path, count,
digest, the 1 MiB limit, and that rewriting a path after loading cannot change
the resolved setting or returned metadata. On Linux, `/proc/self/cmdline`
provides a deterministic zero-reported-size/nonempty-read case that proves the
sentinel rejects trailing bytes without a timing race. An empty `/dev/null`
input emitted `bytes:0` and the standard empty digest in a real plan-only CLI
run.

**Consequence:** settings provenance now identifies exactly what was parsed;
it no longer depends on a separate path inspection or post-parse reread. Native
Skyrim.ini versus SkyrimCustom.ini precedence remains a separate unverified
question.

## F-063 - SSE grass geometry counts need only a bounded root-child parser

**Status:** Confirmed for pinned serialized layouts, project-authored synthetic
fixtures, and all 25 distinct winning Skyrim-plus-Update grass models

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes the canonical SSE `20.2.0.7`, user `12`, stream `100` header and
block-size tables. Those tables allow every unrelated NIF block to be skipped.
For block-zero `NiNode` and serialization-identical stock `BSFadeNode`, the
serialized child array is reachable after the bounded `NiObjectNET`/
`NiAVObject` prefix. For inline `BSTriShape`,
`BSSubIndexTriShape`, `BSMeshLODTriShape`, and `BSDynamicTriShape`, the triangle
and vertex counts are adjacent little-endian `uint16_t` values after the common
prefix and 64-bit vertex descriptor.

The standalone `DecodeSseGrassNifGeometry` implementation follows only
`childRefs[0]`, validates the complete root and selected shape slices, and
returns explicit block index, type, and counts. It rejects legacy geometry,
alternate versions, bad references and tables, inconsistent data/particle/
subtype sizes, empty geometry, and trailing data. It does not link or copy
Nifly and does not materialize vertices or indices.

Synthetic tests reproduce all four accepted layouts, variable reference-array
offsets, nonadjacent and multiple children, full halfword count range, malformed
framing, both accepted root types, and every prefix truncation without
proprietary bytes. A private read-only BSA/LZ4 integration pass resolved all 25
distinct winning Skyrim.esm-plus-Update.esm models from `Meshes1`; every model
parsed as `BSFadeNode` with direct child-zero `BSTriShape`. RockGrass returned
54 triangles and 47 vertices. No decoded assets were extracted or retained.

**Consequence:** NIF triangle/vertex metadata parsing is no longer an
implementation prerequisite for logical CGID assembly, and the stock two-master
model set is closed. A supplied modlist still fails explicitly on unsupported
winning layouts rather than guessing.

## F-064 - Geometry catalog keeps asset priority outside NIF interpretation

**Status:** Confirmed by standalone ordered-provider integration tests

`ResolveGrassGeometryCatalog` takes unique winning GRAS FormKeys and their raw
MODL paths, then resolves them through asset sources supplied in explicit
highest-to-lowest order. It preserves request order and returns the exact
normalized virtual path, provider/archive provenance, serialized root and
selected child types, child block index, and the triangle/vertex counts needed
by `AssembleNgioLogicalCgid`.

Path rejection, clean absence, provider failure, unsupported NIF layout, and
invalid/duplicate FormKeys remain distinct results. The catalog neither
discovers a mod manager nor changes provider priority, and it never searches a
NIF scene graph after child zero.

**Consequence:** mesh-count resolution now has one parser-neutral composition
seam for loose files and BSAs. The generator CLI can consume this catalog
without coupling cache assembly to archive parsing or silently inventing asset
precedence.

## F-065 - Generation output is explicit, non-recursive, and per-file atomic

**Status:** Confirmed by standalone temporary-directory tests

The output-run boundary accepts only an explicit absolute path ending in exact
`Grass`. Existing components must be real directories, not symbolic links; the
parent must already exist, and only the final directory may be created. Reusing
an existing `Grass` directory never scans or deletes its other files or nested
directories.

Each cell name passes through the safe native filename builder and the existing
validated atomic CGID publisher. No-clobber remains the default and replacement
requires an explicit run mode. Attempted, published, failed, and published-byte
counters are returned after every attempt, allowing the CLI and a later GUI to
report real streaming progress without duplicating filesystem policy.

**Consequence:** `--generate-grass` can stream completed cells immediately into
one caller-selected directory without implicit Steam/Proton/mod-manager access
or recursive cache deletion. Symlink-aware portable validation prevents
accidental redirection; hostile concurrent path replacement remains outside the
claimed boundary.

## F-066 - Primary-LAND stock generation is oracle-exact outside the native residue word

**Status:** Confirmed by a full 15,648-cell stock generation, strict corpus
round trip, and controlled native-fixture comparison

The LZ4-enabled standalone CLI generated every Skyrim.esm-plus-Update.esm LAND
job without launching Skyrim or loading NGIO. All 27 encountered GRAS records
across 25 distinct asset paths resolved through the caller-ordered stock BSAs.
The final 0.2.0 run published 15,648 CGIDs and exactly 438,678,257 bytes in
19.70 seconds, with zero failed cells or files.
Independent strict inspection decoded and byte-round-tripped the whole corpus:
21,465 grass-type documents, 62,174 patches, and 13,600,394 instances.

The controlled Tamriel output and native fixture are both 250,410 bytes with
seven types, 29 patches, and 7,781 instances. They have identical type order and
metadata, patch/instance counts, and every packed instance word. Exactly 36
bytes differ, comprising only the nine Rock patch `instanceAux` fields. Clearing
those fields makes the files byte-identical. This is the expected deterministic
consequence of canonical zero versus Skyrim's already-proven constructor-
uninitialized triangle-total residue; it is not a placement discrepancy.

The generator performs complete semantic/filename/size preflight before output
preparation and repeats assembly before each write, comparing the SHA-256 of
the complete canonical encoding. A current populated-directory rerun reported
all 15,648 destination conflicts, attempted zero writes, and preserved the
controlled file SHA-256.

**Consequence:** the primary owning-LAND pipeline is now a functional offline
cache generator, not only a planner. It must still be labeled a bounded mode:
collision/cliff objects, the Soul Cairn missing-VHGT initializer, deeper surface
fallback, zero-type omission-versus-four-byte-file behavior, and triangle-total
consumer compatibility remain open.

## F-067 - NGIO collision is an inline, stateful pre-tail scene query

**Status:** Confirmed for Skyrim `1.6.1170.0` seam placement and pinned NGIO-NG
commit `cae68b63291b221dc79d36dc2751da35735c3ed6` source control flow; runtime
collision fixture pending

Skyrim has already completed terrain, water, and base slope acceptance at the
NGIO injection RVA `0x203E74`. NGIO then filters configured landscape textures
and collision bodies. Default phantom overlap uses the LAND save-parent CELL's
Havok world, while legacy rays and all cliff rays use the player's active CELL.
A reported cliff takes priority over ordinary collision rejection. A successful
upward relocation replaces Z and normal; an unchanged Z triggers a second query
that ignores cliff bodies.

The audited NGIO path draws no grass randomness. Density and XY draws precede
the seam, while Skyrim's lighting, rotation, and height draws follow it. A
collision rejection must therefore skip those three draws and shift the entire
subsequent global sequence. Post-generation deletion cannot be exact.

Cliff handling sets the shared `GrassParam::fitsToSlope` byte before four
support rays and does not restore it when a later support check returns the
original Z. Persistence into the recheck and later candidates is a strong
source-backed Inference awaiting the designed runtime fixture.

**Consequence:** collision belongs after slope acceptance and before packed-tail
construction. Exact mode needs distinct owner/active scenes and mutable
parameter-run state. Requested collision with missing or unsupported scene data
must fail the cell; the existing no-scene primary-LAND mode remains explicitly
bounded.

## F-068 - The collision boundary is implemented but the CLI remains terrain-only

**Status:** Confirmed by core implementation and project-authored tests

GRAS `OBND` is decoded as signed 16-bit minima followed by signed 16-bit maxima
and passed to the new post-slope/pre-tail `GrassSceneQuery`. Its accepted,
rejected, relocated, unsupported, and query-error outcomes have independent
counters. Unsupported coverage, query failures, unknown statuses, a nonfinite
height or normal, unchanged relocation height, and a normal whose squared
length differs from one by more than `0.001` all fail the cell.

Successful relocation changes height/normal before the accepted tail and
intrinsically persists fit-to-slope for the parameter run. A backend may also
set that state on a rejected result, preserving the audited false-cliff seam.
The CLI deliberately emits `scene_query_mode:"primary-terrain-only"`, supplies
no backend, and emits zero for all six scene counters.

**Consequence:** collision backends can now be added without changing candidate
or RNG orchestration, but current CLI output still makes no NGIO collision
compatibility claim.

## F-069 - Winning placed references are inventory-ready, not scene-ready

**Status:** Confirmed by schema-pinned decoding, project-authored tests, and a
Skyrim.esm-plus-Update.esm inventory

The standalone scanner now preserves CELL child groups 8, 9, and 10, while the
REFR/ACHR decoder retains required base/transform data, optional scale,
enable-parent, gameplay owner/rank, flags, and physical WRLD/CELL provenance.
The winning inventory resolves all FormIDs in source-plugin context and keeps
deleted, malformed, unresolved, missing/deleted-base, and invalid-base cases
distinct.
Physical WRLD/CELL links are now resolved and live-type validated before NAME
base classification. Consequently every missing-, deleted-, or invalid-base
entry has already established normalized physical-owner provenance; an owner
fault takes fail-closed precedence. Each entry also retains its opaque compact
winning-record identity for later index construction.

The stock inventory contains 713,023 winners: 712,929 decoded active entries,
93 deleted tombstones, and one invalid-base-type entry. The lone exception is
Skyrim.esm REFR `000A9D18`, whose base is SPEL `0004D3F8` despite SPEL being
outside xEdit's REFR base set. All other malformed/unresolved/base-failure
counters are zero. Persistent flags and group-8 placement both total 41,488;
group 9 totals 671,535, while group 10 and missing-group both total zero.

**Consequence:** collision work now has a lossless winning plugin-data input,
but it must not treat that vector as the runtime Havok scene. Enable-parent
evaluation, RNAM/large-reference merging, loaded-cell attachment, NIF collision
bodies, and deterministic hit order remain separate blockers.

## F-070 - WRLD RNAM is losslessly decodable before runtime merge

**Status:** Confirmed by pinned schemas, project-authored tests, and a
Skyrim.esm-plus-Update.esm raw-definition inventory

Each `RNAM` begins with signed 16-bit Y then X, followed by a 32-bit reference
count. Each eight-byte entry is a raw REFR FormID followed by signed 16-bit Y
then X for the cell containing that reference. The decoder requires an exact
`8 + count * 8` payload, preserves source plugin/record/subrecord ordinals, and
does not resolve FormIDs. Repeated grid blocks, repeated FormIDs, and repeated
exact tuples are retained in original order and labeled on later occurrences;
none is silently collapsed.

Across raw source definitions, Skyrim.esm has 37 WRLDs, 36 with RNAM, 11,105
blocks, and 193,424 entries. Update.esm has 13 WRLDs, four with RNAM, 228 blocks,
and 506 entries. Neither plugin has a repeated grid block within one definition.
Later repeated FormID occurrences total 152,723 and 374 respectively; repeated
exact `(outer grid, FormID, containing cell)` occurrences total 24,610 and 73.
These deliberately are not merged load-order counts.

**Consequence:** an immutable raw input for future large-reference work is now
available. CommonLib identifies full runtime-merged and filtered maps, but the
winning/override merge order, moved-reference treatment, enable state, and
loaded-cell attachment remain unimplemented and must not be inferred from this
decoder or from xEdit's LOD tooling.

## F-071 - Scene queries are cell-bound and payload FormIDs fail closed

**Status:** Confirmed implementation policy with project-authored tests and an
unchanged stock two-master regression

A collision query now exposes an explicit WRLD FormKey, CELL FormKey, and CELL
coordinates. `CompileBaseLandCell` validates that binding before candidate
work, preventing the same coordinates in 34 overlapping stock worldspaces from
selecting an ambiguous global scene. Candidate grass identity is passed as a
non-owning pointer rather than copying its plugin-name string for every query.

FormID policies are split by role. Record-header resolution retains the pinned
current-plugin fallback used by injected records. Nonzero payload references
instead reject full or small indices outside the source plugin's corresponding
master/current context. This is a conservative malformed-payload policy; exact
Skyrim tolerance of an out-of-range payload link is not claimed. Valid stock
reference inventory and base-LAND counts remain unchanged.

**Consequence:** a future query must be bound once per resolved WRLD/CELL and
cannot infer scene identity from world coordinates. Malformed payload indices
cannot alias an unrelated current-plugin FormKey silently.

## F-072 - Placed bases require schema-gated model decoding

**Status:** Confirmed by pinned schemas, project-authored tests, and a read-only
Skyrim.esm-plus-Update.esm inventory

xEdit permits 27 record types as REFR bases. Exactly 23 of them use the common
optional generic `MODL` schema: `ACTI ADDN ALCH AMMO APPA ARTO BOOK CONT DOOR
FLOR FURN IDLM INGR KEYM LIGH MISC MSTT SCRL SLGM STAT TACT TREE WEAP`.
`ARMO` instead uses `MOD2`/`MOD4` world models and later reuses `MODL` for
four-byte ARMA links; `ASPC`, `SOUN`, and `TXST` have no generic model; `NPC_`
is the separate ACHR composite-actor base. All supported definitions share one
required 12-byte signed `OBND` containing minima then maxima.

The core now classifies these schemas before reading model fields, strictly
decodes only the 23 generic optional paths, and preserves every special,
malformed, unsupported, missing, or deleted outcome. Its base inventory
deduplicates resolved FormKeys in first-reference order while retaining the
winning plugin/record and reference-count provenance.

The stock inventory requested 713,023 reference entries, skipped 93 without a
resolved base, and produced 15,970 unique bases: 12,185 decoded generic models,
822 generic records without `MODL`, 233 ARMO schemas, 262 no-model schemas,
2,467 NPC_ schemas, and the known single unsupported SPEL base. All
missing/deleted winner and malformed payload/bounds/model counters were zero.

Across all five official base masters the same boundary produced 19,684 unique
bases: 15,031 decoded models, 1,014 absent generic models, 300 ARMO, 318
no-model, 3,019 NPC_, one unsupported SPEL, and one deleted winning base. The
deleted FormKey `skyrim.esm:000BD6A5` is referenced once by REFR `0010C5CD` and
is retained as a failure, not silently substituted.

**Consequence:** generic static-like models can proceed to ordered asset lookup
without misreading ARMO armature links as filenames. Armor, actor, no-model,
absent-model, and unsupported definitions remain explicit collision-scene
policy boundaries rather than guessed geometry.

## F-073 - Winning-record lookups do not require a plugin string per entry

**Status:** Confirmed by core layout assertions and project-authored tests

The immutable `WinningRecordIndex` interns each exact canonical plugin name once
and stores a winner as five 32-bit values: plugin-name ordinal, local FormID,
type, source plugin/deleted bit, and source record index. The row is exactly 20
bytes. Construction validates all source indices and deletion flags, rejects
empty plugin names and duplicate FormKeys, then exposes deterministic sorted
iteration plus missing/live/deleted and live-type lookup.

A 100,000-winner, ten-plugin synthetic benchmark owned 2,000,672 estimated bytes
inside the completed index, built in 7 ms, and completed 100,000 lookups in 3
ms on the documented Release host. Timing is informational; exact row width,
one owned string per plugin, validation behavior, and complete lookup coverage
are enforced by tests.

The diagnostic scanner now shares one completed index across placed-reference
and base-object validation and releases its wide winner vector before building
the reference inventory. Stock two-master counts are unchanged; final peak RSS
is 725,080 KiB, down from the earlier approximately 819 MiB diagnostic.
Resolver-bound construction also verifies each source record's resolved FormKey
and carries an exact normalized context descriptor. Shared inventory calls
reject a resolver whose descriptor differs, even when plugin counts match.
Every successful lookup also returns an opaque 32-bit dense identity for its
canonical sorted row; missing lookups return no identity. The identity can be
stored in later compact scene rows without copying a plugin string and resolves
back only through the owning immutable index.

**Consequence:** later physical-scene construction can share the same compact read-only
winner/type oracle rather than allocating another FormKey string per record.
This changes storage and lookup only; it supplies no runtime attachment,
enabled-state, model, collision-body, or Havok-order semantics.

## F-074 - Runtime large-reference membership accumulates then filters RNAM

**Status:** Confirmed membership/filter intent from pinned runtime structures;
exact order and attachment timing remain unknown

Skyrim's `BGSLargeRefData` retains a full outer-cell map, a FormID-to-containing-
cell map, and a filtered map used during CELL attachment. The filtered map
collapses duplicates and removes occurrences whose outer grid differs from the
serialized containing cell. It is therefore incorrect to treat only the normal
winning WRLD definition as the large-reference input.

SolitudeWorld `00037EDF` provides a bounded stock corroboration: Skyrim.esm has
38 RNAM blocks/436 entries, while Update.esm repeats REFR `00037EF1` in 16 outer
cells. All 16 mirror master tuples; only outer/containing `(-14,25)` matches.
Accumulation followed by filtering retains that reference once without losing
the 420 master-only entries. Exact merge traversal, reverse-map first/last
policy, duplicate order, moved/deleted handling, and body attachment remain a
runtime-capture boundary.

**Consequence:** raw per-definition RNAM is necessary scene input, but it must
not be modeled as a later-wins WRLD field or used for offline attachment until
the remaining map/order experiment closes.

## F-075 - XESP describes an enable graph, not collision membership

**Status:** Authoring and runtime graph structures confirmed; runtime body-state
evaluation remains unknown

XESP is an eight-byte parent FormID/flags record. Bit `0x01` means opposite of
parent and `0x02` is Pop In. Skyrim constructs reciprocal runtime parent/child
handle extras, while deletion is flag `0x20` and CommonLib's disabled queries
read mutable flag `0x800`. XLKR is a separate keyword/reference table and is
not an enable edge.

NGIO evaluates none of these fields. It queries bodies already attached to the
CELL Havok world, so reproducing only xEdit's inferred parent-state XOR formula
cannot establish collision membership. Missing/deleted parents, Pop In,
chains/cycles, runtime toggles, 3D timing, and body insertion/removal require the
designed controlled fixture.

**Consequence:** an offline authoring-graph inventory may preserve and classify
XESP safely, and deleted winners may be excluded, but other references cannot
yet receive a truthful `runtimeEnabled` scene status.

## F-076 - XESP authoring topology is inventory-ready, not runtime state

**Status:** Confirmed by core implementation and project-authored tests

The immutable `EnableStateAuthoringGraph` accepts only active
`PlacedReferenceInventoryEntry::DecodedRecord()` values and validates their
kind, source provenance, and initial-disable flag against the shared compact
winning-record index. Non-decoded entries remain counted but cannot become
graph nodes.

Each node preserves its own raw flags and initial-disable declaration. Each
XESP relation retains the raw and resolved parent identities, opposite and
Pop-In bits, unknown flag bits, all three trailing bytes, winning parent type/
source/deletion provenance, and one of six target states: decoded graph node,
valid external placed type, missing, deleted, invalid type, or live REFR/ACHR
without an available decoded node. Arbitrarily deep chains and cycles are
classified iteratively with decoded-parent distance, deterministic cycle
representative, and cycle length.

The graph deliberately contains no inferred XOR result, `runtimeEnabled`, CELL
attachment, or collision inclusion field. A chain ending at a root whose
authoring flag is clear is still only authoring topology; it does not claim a
Havok body exists when NGIO queries the attached CELL.

**Consequence:** later scene indexing can consume complete, status-bearing XESP
structure without re-resolving winners or inventing enable state. Runtime
propagation, Pop-In, deleted-parent fallback, and physics insertion/removal
remain behind the controlled fixture in the focused research note.

## F-077 - Stock generic collision is dominated by compressed MOPP meshes

**Status:** Confirmed by a bounded read-only four-file stock inventory

The 12,185 decoded Skyrim.esm-plus-Update.esm generic bases select 8,141
distinct normalized model paths. Explicit Meshes1-then-Meshes0 lookup found
8,135, missed six named paths, and produced zero normalization, spelling,
archive-read, decompression, or structural NIF-framing errors. Of the found
files, 7,051 contain `bhk*` blocks.

5,540 files contain `bhkCompressedMeshShape`, its data block, and
`bhkMoppBvTreeShape` together. The two exact otherwise-minimal chains using
`bhkCollisionObject` and either `bhkRigidBody` or `bhkRigidBodyT` account for
5,372 files, 7,881 base definitions, and 310,167 placed-reference uses. The
complete inventory still contains 22 collision block types and 86 exact type-
set signatures, including convex/box/capsule/list/transform shapes, phantoms,
legacy triangle strips, and constraints.

**Consequence:** the smallest evidence-led clean-room parser should start with
validated NIF block directories, node transforms/collision references, and the
two dominant compressed-MOPP chains, while failing closed for every other
encountered signature. Prevalence does not prove runtime collision semantics;
compressed triangle decoding, MOPP behavior, filters, scene attachment, and hit
order remain separate blockers.

## F-078 - CELL DATA, XCLC, and XCLW are fail-closed singleton fields

**Status:** Confirmed by pinned schemas and project-authored tests

Pinned Mutagen `Cell.xml:21-32,71-75` represents flags, grid, and water height
as individual CELL fields. Pinned xEdit
`wbDefinitionsTES5.pas:4193-4266` independently declares one required DATA,
one grid, and one water height rather than repeatable arrays. Treating repeated
copies as last-value-wins would therefore invent an unsupported conflict rule
inside one malformed record.

`DecodeCellRecord` now rejects a second DATA, XCLC, or XCLW while preserving all
previously accepted field sizes and optional absence. Synthetic duplicate cases
for all three fields pass under the complete exact four-job build.

**Consequence:** malformed CELL records cannot silently change flags,
coordinates, or water level by subrecord order. Winning-record override behavior
between distinct CELL records remains unchanged.

## F-079 - Collision parsing can share a parser-neutral exact NIF directory

**Status:** Confirmed by pinned format sources and project-authored tests

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes canonical SSE NIF `20.2.0.7`, user `12`, stream `100` header and
table framing plus block-size traversal and the final root list. The standalone
`DecodeSseNifBlockDirectory` implementation validates conservative counts,
indices, declared string lengths, checked block extents, and exact footer
consumption before exposing immutable type/string/group/root metadata and exact
non-owning block spans.

The directory does not assume block zero or exactly one root: empty, multiple,
ordered, and repeated roots are retained. Group values are preserved as opaque
metadata rather than assigned an unverified partition meaning. Synthetic tests
cover every strict truncation prefix and malformed header, table, extent, and
footer families. The complete exact four-job build passes all 11 tests without
reading stock assets.

A separate read-only stock cross-check then passed all 8,135 found F-077 NIFs:
every production decode was `ready`, all 228,762 block views were consistent,
and the root distribution matched the earlier independent inventory exactly.

**Consequence:** node/collision decoders can now consume one validated directory
without repeating framing, but no node graph, transform, collision attachment,
body, shape, filter, compressed-mesh, MOPP, or query semantics are implied.

## F-080 - Direct physical-reference authoring facts can be compact without claiming a scene

**Status:** Confirmed by core implementation and project-authored tests

The immutable `PhysicalReferenceIndex` requires one resolver-bound winner
snapshot and the exact complete winning REFR/ACHR inventory, including deleted
tombstones. It rejects count mismatches, omitted or duplicate dense identities,
source-provenance disagreement, and a mismatched optional enable graph. Active
rows also require finite transforms, exact raw-to-normalized WRLD/CELL/NAME
links, matching source metadata, and the shared pinned-xEdit base-type gate.

Every live winning CELL receives a dense bucket. Strict DATA/XCLC/XCLW decoding
retains malformed CELLs as blockers, and duplicate `(worldspace,x,y)` tuples
block every ambiguous bucket. `LookupCell` verifies dense CELL, optional dense
WRLD, and optional coordinates together. Admitted direct declarations occupy an
exact compile-time-asserted 44-byte row and are sorted by bucket/dense reference
ID independently of inventory order. Checked `CellAt` iteration exposes that
same deterministic bucket order without permitting coordinate-only selection.

Nondecoded or rejected references become CELL-local blockers when their owner
is trustworthy and a global blocker otherwise. Group 8, group 10, XESP, and
initial-disable facts are retained but block unproven attachment or runtime
state. Because this first slice consumes no RNAM merge, every exterior bucket
with retained WRLD/XCLC identity unconditionally carries
`largeReferenceMergeUnknown`; no caller Boolean can clear it.

**Consequence:** later collision work can consume compact exact authoring rows
without repeating wide FormKeys or silently losing malformed input. The index
is not scene-ready and does not establish runtime large-reference merging,
CELL attachment, enabled state, collision bodies, filters, or Havok query order.

## F-081 - Raw RNAM occurrences can be compact without becoming a merge policy

**Status:** Confirmed by pinned schemas and project-authored tests

`LargeReferenceOccurrenceIndex` binds the raw per-definition RNAM decoder to
the same nonempty resolver snapshot as `WinningRecordIndex`. Its fixed 40-byte
definition, 28-byte block, and 36-byte occurrence rows retain every source row
in input order, including raw IDs, record flags, signed outer/containing cells,
all source ordinals, and the decoder's local duplicate flags. Live and deleted
WRLD/REFR targets retain compact dense winner identities; missing, deleted,
wrong-type, null, and out-of-source-context outcomes remain explicit rather
than being dropped.

The confirmed outer-versus-containing coordinate mismatch is a flag and
counter only. Even a marked occurrence remains in the immutable span. Repeated
FormIDs across definitions likewise remain separate; the index neither infers
new duplicate flags nor performs the still-unverified runtime accumulation and
collapse.

**Consequence:** later RNAM merge research now has a compact, snapshot-bound,
lossless occurrence input. It still cannot clear
`PhysicalReferenceBlocker::largeReferenceMergeUnknown`: merge order, duplicate
selection, moved/deleted handling, CELL attachment, and scene membership remain
behind the designed runtime experiment.

## F-082 - A common AV prefix and child-only topology form a safe relational NIF seam

**Status:** Confirmed by pinned format sources, project-authored tests, and a
bounded read-only stock cross-check

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes one canonical-SSE NiObjectNET/NiAVObject prefix for the 43
registered AV descendants and common child/effect arrays for all 19 registered
nodes. Five node layouts are exact through their suffix: `NiNode`, `NiBone`,
`BSFadeNode`, `BSLeafAnimNode`, and `BSTreeNode`. The other 14 known nodes retain
their exact prefix and child edges but report an unsupported suffix; all leaf
suffixes remain opaque.

`NifSceneGraph` derives parents and reachability only from child arrays.
Controller, extra-data, collision, effect, and tree-bone references do not form
scene edges. It rejects invalid references, non-finite/zero-scale/exactly
singular transforms, self or multi-node cycles, multiple parents, duplicate
roots, roots with parents, and known non-AV children. Unknown reachable
children/roots and reachable unsupported-node suffixes remain explicit
incomplete blockers. `RelationallyComplete()` is deliberately narrower than
asset, suffix, collision, attachment, or scene readiness.

Synthetic tests classify all 43 AV types and cover these invariants. A private
read-only run over the same 8,135 found F-077 assets returned 7,504 `ready` and
631 `incompleteUnsupportedTraversal`; all 8,135 roots decoded exactly. The 631
files expose 1,189 reachable unsupported-node suffixes across seven types and
no malformed graph status. No asset was extracted or retained.

**Consequence:** collision work now has exact local transforms and a strict
parent/reachability seam, but the seven encountered suffix families, world
transform composition, collision payloads, attachment, filters, and query order
remain fail-closed prerequisites.

## F-083 - Coordinate-ambiguous stock CELLs are persistent/ordinary role pairs

**Status:** Authoring cause confirmed by a bounded read-only stock audit;
runtime coordinate selection and attachment remain unknown

All 68 ambiguous `PhysicalReferenceIndex` buckets form 34 `(WRLD,0,0)` pairs.
Each pair contains exactly one persistent-major CELL and one ordinary CELL.
Every record strictly decodes as exterior with DATA `0x2`; scanner-derived WRLD
identity agrees with the bucket for all 68, and none is malformed. The
ambiguity is therefore valid role-distinct authoring, not an override,
scanner-context, or malformed-ownership defect.

Persistent CELLs own all 18,551 indexed group-8 declarations. Ordinary CELLs
own all 2,237 group-9 declarations; group 10 is absent. The 1,281 XESP links
remain authoring facts only. Fourteen winning LANDs point exactly to ordinary
CELL FormKeys and produce fourteen current plan jobs, but this does not prove a
general coordinate-selection rule.

**Consequence:** physical indexing must preserve both dense CELL identities and
reject coordinate-only selection for these tuples. Exact LAND ownership may be
used for its own job. Persistent attachment cannot be inferred from the major
flag and remains behind the designed runtime capture.

## F-084 - The dominant compressed-MOPP chain has an exact serialized boundary

**Status:** Confirmed from pinned serialization sources; loader conversion and
Havok runtime interpretation remain unknown

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes exact canonical-SSE block layouts and reference roles for the
dominant `bhkCollisionObject` -> `bhkRigidBody`/`bhkRigidBodyT` ->
`bhkMoppBvTreeShape` -> `bhkCompressedMeshShape` ->
`bhkCompressedMeshShapeData` chain. Their bounded serialized sizes are 10,
`250 + 4*constraintCount`, `41 + dataSize`, 56, and a 54-byte fixed prefix
followed by exact counted material, transform, vertex, triangle, and chunk
sequences. Pointer/back-reference fields and child references are both encoded
as little-endian `u32`, but their traversal roles are distinct.

Several width and layout traps prevent treating those bytes as live Havok
objects. Serialized `mat16` and `mat8` elements are `u32`; the serialized
big-triangle record is 12 bytes and has no transform index; a serialized
transform is 32 bytes and has no scale; and serialized material ID precedes its
four-byte filter. Pinned CommonLib runtime declarations instead expose narrowed
material arrays, a 16-byte big triangle with transform index, a 48-byte scaled
transform, and differently arranged material/filter storage. This mismatch
confirms that native loader conversion exists, but not how it works.

**Consequence:** a clean-room decoder may expose only the exact serialized
chain, opaque MOPP bytes, source records, references, and explicit semantic
blockers. It cannot yet expose reconstructed triangles, runtime filters,
world-space bodies, Havok query results, or a scene-ready claim. The focused
[serialized-layout note](research/sse-nif-compressed-mopp-collision.md) and
[loader-conversion experiment](experiments/sse-nif-collision-loader-conversion.md)
define the bounded next seam.

## F-085 - Exact serialized collision ownership does not imply Havok semantics

**Status:** Confirmed by pinned serialization evidence, project-authored tests,
and a bounded read-only stock cross-check

`DecodeSseSerializedCollisionChain` takes one validated NIF directory and an
explicit owner index, then derives the relational graph internally so caller-
supplied cross-snapshot graph metadata cannot be mixed. The owner must be
root-reachable and its local attachment must follow the exact F-084 collision-
object, rigid-body, MOPP, compressed-shape, and compressed-data types. Pointer
and child roles stay distinct; nonnull targets are AV-type checked but nullable
pointers and target/owner inequality are preserved.

The result owns every exact serialized fixed field, reference, opaque MOPP
byte, material index, material/filter, transform, big vertex, big triangle, and
chunk vector. Strict EOF, count, aggregate storage, finite scene-use float,
Boolean, reference, cycle, and type checks fail closed. Stock proved the
compressed-shape unknown field can contain raw sentinel `0xFFFFFFFF`, so it is
retained as opaque bits instead of incorrectly normalized as a float. Nonzero
constraint, named-material, and convex-piece counts preserve the parsed chain
under precise unsupported statuses.

All serialized-ready results retain mandatory conversion, association, and
query blockers. The one-Mi top-level/MOPP, 256K nested-vector, and four-Mi
aggregate caps are conservative allocation policy, not format claims. Across
all 8,135 post-F-086 ready stock roots, 5,108 exact chains decoded, 1,844 had no
root collision attachment, and 1,183 selected an explicit alternative type at
one of three stages. No malformed, cap, or semantic-unsupported status occurred;
maximum MOPP size was 123,867 bytes.

**Consequence:** the dominant serialized chain is now safe input to a future
loader-conversion layer, but it still supplies no reconstructed triangle,
runtime filter/body, target/body association, world transform, attachment,
MOPP execution, or query.

## F-086 - Seven fixed node suffixes close stock relational NIF traversal

**Status:** Confirmed by pinned serialization evidence, project-authored tests,
and a bounded read-only stock cross-check

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
defines exact canonical-SSE suffixes for every node family reached in F-082:
three bytes for `BSBlastNode` and inherited `BSDamageStage`, eight for
`BSMultiBoundNode`, seventeen for `BSOrderedNode`, five for `BSValueNode`, two
for `NiBillboardNode`, and six for `NiSwitchNode`. Multibound culling is present
for user version `>=12`; all other subtype fields are unconditional.

`NifSceneGraph` retains these raw fields in typed per-block suffix data, rejects
strict prefixes/trailing bytes and non-finite ordered bounds, and validates the
nullable multibound reference. It preserves unknown enum/flag/Boolean/selector
values. The auxiliary multibound reference and switch scalar never become
child, parent, or reachability edges.

Synthetic tests pass under the exact four-job build. Reusing the F-085 bounded
stock harness then made all 8,135 found files graph-ready with zero incomplete
or malformed result, clearing the former 631 files and 1,189 reached suffixes.

**Consequence:** canonical serialized suffix syntax no longer blocks stock
relational traversal. Runtime child selection, range stages, billboard/value/
ordering behavior, multibound culling, world transforms, collision attachment,
and scene membership remain separate unknowns; relational completeness does
not weaken those blockers.

## F-087 - Scene-graph allocation is bounded across the whole decoded graph

**Status:** Confirmed by code inspection and project-authored adversarial tests

The former one-million-entry limit applied independently to every node
reference array. Because `NifCollisionChain` first constructs the shared
relational graph, a file containing several individually valid large arrays
could allocate far beyond the chain decoder's separate four-MiB owned-payload
budget.

`NifSceneGraph` now applies one conservative eight-MiB budget to copied type and
string metadata, block/root state, persistent parent and reachability arrays,
all counted extra/child/effect/tree-bone references, incomplete-reference rows,
and bounded traversal scratch storage. A distinct `decodedStorageLimit` status
fails before the offending allocation, while `std::bad_alloc` is translated to
an explicit `allocationFailure` result. The per-array limit remains an
additional defense and neither value is asserted to be a NIF-format maximum.

A synthetic node with three reference arrays individually below the old cap but
collectively above the graph budget now fails deterministically. The focused
scene-graph and collision-chain tests pass together, including the collision
decoder's internal graph construction.

**Consequence:** exact collision-chain decoding no longer has an unbounded
metadata-allocation path through its relational prerequisite. This is memory
hardening only; it changes no node, collision, transform, or runtime semantic
claim.

## F-088 - Ordered winning-base NIF collision assets are catalog-ready, not scene-ready

**Status:** Confirmed by project-authored synthetic fixtures and the Release
warning-as-error matrix; no proprietary asset or runtime was accessed

`BuildNifCollisionAssetCatalog` consumes caller-supplied unique winning base IDs,
model paths, and explicit ordered `AssetSource` providers. It applies the
shared canonical virtual-path policy, preserves first-request binding order,
deduplicates canonical paths, and resolves each distinct path once with first
successful-source precedence. Empty providers are valid: an empty request set
builds an empty catalog and requested paths become explicit `assetNotFound`
entries.

Each found entry retains source provenance, byte count, SHA-256, directory
status, relational graph status, root/reachable counts, and one owned result for
every root-reachable AV object that declares a serialized collision reference.
Asset and owner failures remain localized and enumerable. An unrelated
incomplete graph branch does not discard an exact local owner result. Semantic
chain blockers remain visible with retained serialized records. Checked path,
counter, storage, and aggregate-output policies fail closed on invalid input,
unsafe paths, resource limits, or allocation failure.

**Consequence:** the catalog is a reusable prerequisite for future collision
loader-conversion work and diagnostics. It does not establish triangles,
runtime Havok conversion, MOPP execution, scene membership, enable state,
physical attachment, RNAM merge, query filters/order, or collision-ready CLI,
generation, or GUI behavior. Those remain explicit unknowns under F-084 through
F-087 and ADR-0015.

See the [focused catalog note](research/sse-nif-collision-asset-catalog.md).

## F-089 - Compile-plan control parsing is reusable, but execution remains explicit

**Status:** Confirmed by project-authored parser tests, process probes, and the
Release warning-as-error matrices

`CompilePlanCli` is a parser-only boundary. It preserves the options-before-
plugin grammar, first non-option plugin boundary, explicit plugin/source
requirements, generation-implies-base-LAND behavior, generation-only policy
guards, strict typed numeric values, and exact command-line provenance. The
correctly spelled `--max-grass-types-per-texture` and compatibility
`--max-grass-types-per-texure` flags resolve to the same typed setting while
retaining the exact caller spelling. It performs no plugin, settings, asset, or
output-directory I/O.

Successful `--help`/`-h` and `--version` return human-readable control output
using the configured `OGC_VERSION`. Actual execution and execution failures
retain the existing schema-1 NDJSON framing; a malformed execution invocation
still yields one `error` object and a nonzero process result. Direct synthetic
tests cover the complete option surface, boundaries, missing/invalid values,
nonfinite threshold rejection, generation constraints, and alias precedence.

**Consequence:** the CLI control plane is directly reusable and diagnosable, but
this does not establish automatic plugin/asset discovery, collision-aware
generation, loader conversion, triangles, scene membership, physical
attachment, MOPP execution, query behavior, or GUI integration. Those remain
explicit boundaries under F-068, F-084--F-088, ADR-0006, and ADR-0015.

## F-090 - Exact resume is a deliberate offline safety policy, not native behavior

**Status:** Confirmed by project-authored temporary-directory tests and the
Release warning-as-error matrices; native Skyrim resume behavior remains unknown

`--resume-identical` is valid only with `--generate-grass` and is mutually
exclusive with `--replace-existing`. Resume preflight scans the complete
planned CGID namespace after canonical assembly and requires every existing
exact-spelling planned leaf to be a regular non-symlink file whose bytes equal
the canonical encoding. Comparison uses the known expected size and fixed-size
reads, so an untrusted existing size does not drive allocation. Missing leaves
are the only candidates for create-new publication; mismatches, read failures,
unsafe leaves, case conflicts, stale unplanned `.cgid` files, and other
preflight failures cause zero publication attempts.

The final pass repeats deterministic placement/assembly and revalidates every
preflight-identical leaf before counting it as `reused-identical`. A changed,
replaced, or disappeared candidate fails that cell and blocks the remaining
publication pass. Resume reports attempted/published/failed-write counters
separately from reused file/byte counters, and exact output bytes remain the
canonical corpus total. Existing create-new and explicit replace behavior are
unchanged.

**Controlled stock CLI evidence:** A pinned-LZ4 run over the explicit
Skyrim.esm-plus-Update.esm corpus, with `Skyrim - Meshes1.bsa` before
`Skyrim - Meshes0.bsa`, produced 15,648 files totaling 438,678,257 bytes and
the sorted-leaf manifest digest
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`. An
all-existing resume reused all 15,648 files with zero publication attempts and
the same digest. A same-size byte mismatch failed in preflight with zero
attempts and preserved the mismatched leaf; removing one leaf then produced a
successful run with 15,647 reused files and exactly one published file. A
four-worker strict inspector byte-round-tripped all 15,648 final files. This
is real offline CLI evidence only and retains the explicit primary-LAND,
canonical-zero, and native-resume-unknown boundaries.

**Consequence:** the offline generator can safely resume only from exact
canonical bytes under ADR-0013's ordinary path revalidation boundary. This does
not claim native Skyrim cache reuse, hash-only identity, overwrite-on-mismatch,
stale cleanup, rollback, transaction journaling, hostile-race-proof handles,
collision-aware generation, scene membership, or GUI behavior.

## F-091 - Direct Demand is reproducible, but the native MOPP chain is not link-complete

**Status:** Selector/catalog prerequisite and direct production entry point
**Confirmed** by project-authored tests, a pinned-LZ4 read-only stock pass, and
six controlled fresh-process captures; concrete runtime MOPP identity and
serialized-to-native conversion remain **Unknown**

`BuildNifCollisionAssetRequests` consumes the existing first-reference-ordered
winning generic-base inventory and the same immutable `WinningRecordIndex`. It
selects only decoded generic models with live winners, preserves opaque dense
winning IDs and inventory order, rejects duplicate base entries, and fails
closed on missing winners, missing decoded model data, incomplete provenance,
or plugin/record/type snapshot disagreement. It also requires every supplied
entry to have a positive reference count and strictly increasing first-
reference ordinals. Checked inventory, request, per-path, and aggregate
model-path-byte limits plus explicit allocation-failure handling bound the
retained request set. It neither canonicalizes or reads assets nor infers
collision membership; the existing catalog owns those later boundaries.

The explicit `offline_nif_collision_asset_select` diagnostic reuses the
load-order, placed-reference, base-inventory, ordered-provider, catalog, graph,
and serialized-chain APIs. Its public output contains aggregate diagnostic
counts only; an explicit ignored private manifest retains proprietary paths,
provenance, hashes, and serialized field summaries. The controlled
Skyrim.esm-plus-Update.esm run, with Meshes1 before Meshes0, produced 12,185
selected requests, 8,141 distinct assets, 8,135 decoded assets, six missing
assets, 49,175 reachable AV objects, 7,917 collision owners, and 5,722
serialized-ready owner results. Two private serialized-ready dominant-chain
inputs had distinguishing rigid-body names, MOPP sizes/hashes/offsets, and
compressed transform/chunk counts; their raw bytes were not retained publicly.

The pinned CommonLib runtime declarations establish useful types, links, and
runtime field layouts, including `bhkCollisionObject::GetRigidBody`, the
compressed-shape `data` link, the MOPP data/code fields, and the
`BSModelDB::Demand` argument/relocation contract
(`include/RE/B/bhkCollisionObject.h:30-37`,
`include/RE/B/bhkCompressedMeshShape.h:35-38`, and
`include/RE/H/hkMoppBvTreeShapeBase.h:28-35`, and
`include/RE/B/BSModelDB.h:11-14`; the relocation wrapper is
`src/RE/B/BSModelDB.cpp:5-11` at commit
`b93280e832f263dbef44e44cbe2936622a02f91a`. The project probe binds this
contract in `src/BSModelDBDemand.cpp:5-15` and schedules it only in the
opt-in collision mode. CommonLib's `NiAVObject::GetCollisionObject`
(`src/RE/N/NiAVObject.cpp:54-59`) and NGIO's query-body `GetAVObject`
(`src/Util.cpp:54-58` at commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`) remain accessor/query paths, not
loader-conversion evidence.

The six final sequential fresh-process captures used the two private
serialized-ready dominant-chain selections, three processes per input. Every
run returned `Demand` success, an unattached root (`root_parent_null`), one
collision owner, the expected wrapper/rigid type, an exact `hkpRigidBody`
vtable, and a null native world. Every root shape was present and reported
runtime `hkpShapeType::kMOPP` (`10`), but neither the pinned concrete
`hkpMoppBvTreeShape` nor its pinned `hkMoppBvTreeShapeBase` vtable matched.
The probe therefore retained no MOPP-child or compressed-mesh result and
reported `unsupported-type`. Each three-run group has an identical bounded
diagnostic digest; this repeatability does not promote a conversion mapping.

**Consequence:** the ordered winning-base/model-to-serialized-collision-chain
join is now a reproducible, diagnosable prerequisite. It does not establish
native serialized-to-runtime conversion, triangles, runtime Havok semantics,
scene membership, physical attachment, MOPP execution, filters, queries, or
query order. The smallest next experiment is an exact runtime identity or
post-processing boundary for the `kMOPP` root; a guessed RVA, vtable cast, or
hook remains prohibited.

## F-092 - The unidentified native MOPP root is an exact scaled-shape identity, not a proven layout

**Status:** Exact vtable/RTTI identity **Confirmed** by pinned source evidence,
project-authored bounded tests, and six valid fresh isolated runtime captures;
one additional repeat differed in a diagnostic flag and was excluded from
agreement. Scaled-shape layout and immediate post-processing remain
**Unknown**.

`GrassOracle 0.3.39` emits capture schema 2 identity fields before any
concrete MOPP field access. The identity boundary validates the audited Skyrim
module range, records module-relative RVAs only, classifies a bounded vtable
target prefix whose termination flag never claims a complete C++ vtable, and
parses strict MSVC x64 RTTI locator/type/class-hierarchy records. It matches
all four pinned MOPP candidates by exact vtable address and rejects ambiguous
duplicate RVAs:
`hkMoppBvTreeShapeBase` (AE ID 227765), `hkpMoppBvTreeShape` (227767),
headerless `hkScaledMoppBvTreeShape` (240701), and headerless
`bhkMoppBvTreeShape` (240703). The pinned checkout supplies concrete layouts
only for the first two (`include/RE/H/hkMoppBvTreeShapeBase.h:12-35` and
`include/RE/H/hkpMoppBvTreeShape.h:8-31` at commit
`b93280e832f263dbef44e44cbe2936622a02f91a`).

Both selected private inputs, across three valid fresh processes each, reported
runtime type `10` (`kMOPP`) and the exact module-relative vtable RVA
`0x19f2438`, candidate `hkScaledMoppBvTreeShape`, AE ID `240701`, vtable-target
digest `e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`,
RTTI type `.?AVhkScaledMoppBvTreeShape@@`, 15 bounded targets, and seven RTTI
base descriptors. A fourth fresh group-0 repeat was retained privately but
excluded because its diagnostic `collision_flags` differed; the identity
fields still matched. Every valid run remained `unsupported-type`; no
headerless scaled object field, child pointer, MOPP bytes, or compressed shape
was read.

**Inference:** RTTI reports the scaled type deriving through
`hkpMoppBvTreeShape` and `hkMoppBvTreeShapeBase`, but that hierarchy does not
prove the scaled object's member layout or safe base-compatible offsets.
**Unknown:** the exact serialized-wrapper-to-scaled-object creation and
post-processing path, including child ownership. The next decisive experiment
must establish that layout and link through pinned runtime code/data-flow before
any field cast; no vtable proximity or RTTI inheritance shortcut is allowed.

## F-093 - The scaled root's inherited container accessor is repeatable but its concrete container is unidentified

**Status:** The inherited accessor result is **Confirmed** by the pinned ABI,
project-authored bounded contract tests, and six valid fresh isolated runtime
captures; the concrete container layout and child ownership remain **Unknown**.

The 0.3.40 development probe calls only the exact `hkpShape::GetContainer`
virtual slot after matching the root's exact `hkScaledMoppBvTreeShape` vtable.
It checks the call target against audited module code, validates a readable
`hkpShapeContainer` prefix, and records only a module-relative returned
container-vtable RVA. An exact pinned `hkpSingleShapeContainer` is the only
identity that could permit a future child read; this probe stops before that
read and never treats RTTI, vtable proximity, or a base-name resemblance as a
substitute for that identity. Schema-3 partial records retain an unmatched
container identity without becoming ready.

The six final boundary captures (three fresh processes per selected private
input) all reproduced root vtable RVA `0x19F2438`, AE ID `240701`, RTTI
`.?AVhkScaledMoppBvTreeShape@@`, and container vtable RVA `0xEE6360`. That RVA
matched neither pinned `hkpSingleShapeContainer` AE ID `227229` nor
`hkpShapeContainer` AE ID `227227`; every run remained `unsupported-type` and
reported no child. The exact-three normalized-summary digests are
`05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` and
`2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791`.

**Inference:** the stable mismatch is evidence of a concrete Skyrim/runtime
container implementation not represented by the pinned candidate headers, not
evidence of an owned child offset. **Unknown:** its class identity, size,
child accessor/ownership, scaled wrapper layout, and serialized conversion
boundary. The next decisive work is bounded loaded-code capture covering two
independent constructor/destructor/accessor paths for the scaled/container
objects, with module-relative RVAs and hashes; no concrete read is promoted
from this result.

## F-094 - Static image confirms scaled RTTI/vtable identity but cannot prove layout

**Status:** Exact PE vtable/RTTI metadata is **Confirmed** by the audited
`SkyrimSE.exe` hash and bounded parser output; constructor/data-flow/layout
evidence remains **Unknown** because the on-disk target windows are packed.

The audited executable (`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`)
maps vtable RVA `0x19F2438` to `.rdata` file offset `0x19F1238`. Its 15
entries exactly match the module-relative target prefix reproduced by the
runtime identity captures: 14 `.text` targets and one `.rdata` terminator.
The preceding COL at RVA `0x1BC8550` has strict x64 signature `1`, exact self
RVA, and the type name `.?AVhkScaledMoppBvTreeShape@@`; its seven hierarchy
descriptors name the scaled class through the expected MOPP/BvTree/shape base
chain, all with zero `mdisp` and `vdisp` and `pdisp=-1`.

**Confirmed:** this independently verifies the identity metadata and target
ordering in the image. **Unknown:** no reliable constructor, destructor,
allocation-size, child-pointer, scale-field, or ownership semantics can be
read from the packed target windows. **Inference:** the exact runtime object
must be analyzed from loaded executable code, not these on-disk bytes. The
smallest next step is a controlled loaded-code capture covering two independent
paths (for example constructor write plus destructor/accessor read); until both
agree, no layout read is safe. F-095 records the first schema-4 attempt at
that loaded-code boundary: the exact accessor had no audited unwind range, so
the implementation correctly stopped without a guessed span or layout read.

## F-095 - Exact loaded-code bounding is currently unavailable at the accessor seam

**Status:** The fail-closed schema-4 range boundary and six-process result are
**Confirmed**; loaded function extent, container identity, layout, and
ownership remain **Unknown**.

`GrassOracle 0.3.41` records a code range only when the target is in audited
executable memory and `RtlLookupFunctionEntry` supplies a checked x64 runtime
function interval. It caps each range at 256 KiB and the aggregate at 4 MiB,
hashes a bounded in-memory copy, and never stores raw bytes. The compatibility
`raw_dump_written` field is permanently `false` and is rejected when `true`.
The C++ contract validates range arithmetic and schema
fields; the Python summarizer independently validates both vtable-prefix
digests and all bounded range metadata (`src/CollisionProbe.cpp:481-760`,
`src/CollisionProbeContract.cpp:685-720`,
`tools/summarize_collision_capture.py:250-530`, and the project-authored tests
at `tests/CollisionProbeContractTests.cpp:340-445` and
`tests/test_summarize_collision_capture.py:220-255`).

Six sequential fresh isolated processes (three per selected private input)
reached the exact scaled root, but none yielded a range for GetContainer RVA
`0x0B21760`; the audited PE `.pdata` has no entry covering that RVA. The
returned container vtable was also not retained as an in-module identity in
these runs. Exact-three groups agree on bounded fields with normalized-summary
digests `9de8d5986e64b06f981fc6097ff4e39db7784fca47546ed9fcc1398f1d3c840a`
and `85450e129992e2d2eadf64fe6204571e43f8d4229aa310c9b9232522f216f3d0`;
other repeats with a differing diagnostic `collision_flags` were excluded. The
nine final6 attempts comprise these six selected records, two completed
divergent-flag exclusions, and one earlier unselected group-0 diagnostic that
failed before producing a manifest.

The project-authored bounded PE32+ checker independently reports 120080
exception-directory entries and zero coverage for the accessor RVA. This
aggregate confirms the no-covering-entry result without retaining image bytes
or function bodies.

**Confirmed:** no guessed function extent, loaded-byte dump, unknown-container
virtual call, cast, child read, or ready status was emitted. **Inference:** the
current boundary needs an exact loaded-code/unwind source beyond the packed
image before any two-path ownership analysis can begin. The smallest decisive
follow-up is to establish a runtime-function range for the exact accessor (or
an equivalently audited loaded-code boundary), then capture a second
independent constructor/destructor/accessor path. MOPP bytes, compressed mesh,
triangles, queries, and loader mapping remain explicitly unverified.

## F-096 - Runner-contained loaded-window capture is blocked at process identity

**Status:** The external observer boundary and failure are **Confirmed**;
loaded bytes and complete leaf semantics remain **Unknown**.

The historical pre-hardening opt-in
`scripts/run-oracle-collision-isolated.sh` path started the separate
`tools/capture_process_window.py` observer immediately after the isolated
launcher and gave it only the launcher PID, canonical overlay root/image,
fresh Proton prefix root, expected executable digest, target RVA `0x0B21760`,
and a 4096-byte cap. The current runner additionally passes the launcher's
expected UID/start-time immediately after spawn and the observer retains a
root pidfd where available; those protections are documented in F-097. The
observer requires a bounded same-user descendant tree, exactly one offset-zero
mapping for the canonical overlay image, PE image-range containment, and one
readable/executable mapping containing the entire window. It performs no name-
only process match, and the plugin remains raw-output-free.

Three pre-hardening fresh opt-in attempts reached the collision completion
marker, but all three failed closed before producing an artifact because no
unique descendant overlay-image process was available. Two retained the
diagnostic
`expected one descendant image process, found 0`; the third error file was
empty during runner teardown. They produced no loaded-window binary or
metadata and therefore no public window hash or instruction semantics. The
bounded private decoder and project-authored tests are present, but have no
proprietary input to analyze.

These three records predate the later transaction, identity, and thread-tree
hardening and are retained only as invalid/non-evidence history.

**Confirmed:** the safety boundary prevents attaching to an unrelated or
reparented process and preserves the no-raw-output policy; the third attempt
did not leave a verified process/window result. **Unknown:** the
loaded target bytes, complete GetContainer semantics, container identity,
child offset, and ownership remain unestablished. The smallest decisive next
step is a runner-owned PID handoff or supervision arrangement that preserves
descendant and canonical-overlay verification; a global process-name match is
not an acceptable substitute. No constructor/destructor, MOPP, compressed
mesh, triangle, query, or ready claim is made.

## F-097 - Hardened external observer remains blocked before memory access

**Status:** The post-hardening transaction/identity boundary and its blocked
controlled retry are **Confirmed**; loaded bytes and complete leaf semantics
remain **Unknown**.

The runner records and passes the launcher's expected UID/start time immediately
after spawn. The observer binds that root identity before filesystem/image
work, retains a root pidfd where available, and revalidates it before, during,
and after every bounded process/thread traversal. It holds the canonical
private-root and exact capture-child directory descriptors, rejects
symlink/escape/replacement linkage, publishes only fixed derived basenames with
`O_NOFOLLOW|O_EXCL` mode `0600`, validates and fsyncs both files/directories,
and removes every partial output on failure. It also rejects deleted or
device/inode-mismatched image mappings, binds each candidate's same-user UID
and `/proc` start time, checks every thread's children within bounded
process/thread/depth limits, and requires both canonical Proton prefix
variables when a prefix is supplied (`tools/capture_process_window.py:1-1021`,
`tests/test_capture_process_window.py:23-271`). The decoder uses a positive
ordinary-instruction allowlist and strict branch/near-return handling, so
unknown, privileged, trap, system, far-return, indirect, and out-of-window
control flow fail closed (`tools/analyze_loaded_window.py:1-407`,
`tests/test_analyze_loaded_window.py:23-152`). The runner escalates observer
termination from TERM to KILL after a bounded grace period before waiting.

The three `final7-0-*` attempts documented by F-096 predate these changes and
remain invalid/non-evidence. One fresh post-hardening retry reached the
collision completion marker but failed closed with the explicit diagnostic
`expected one descendant image process, found 0`; it produced neither the
loaded-window binary nor metadata. The explicit disposable runtime/process
target was cleaned after the run. No memory read, window hash, or instruction
semantics can therefore be claimed.

**Confirmed:** the hardened observer preserves the no-raw-output policy and
does not substitute a global process-name match. **Unknown:** loaded target
bytes, complete GetContainer semantics, container identity, child offset, and
ownership remain unestablished. The smallest decisive next step is a
runner-owned PID handoff/supervision arrangement that preserves all identity
and containment gates. No constructor/destructor, MOPP, compressed mesh,
triangle, query, or ready claim is made.

## F-098 - Normalized triangle BVH is deterministic and fail-closed, not native scene semantics

**Status:** The standalone geometry/query primitive is **Confirmed** by source
inspection, project-authored tests, and the complete offline CTest suite; native
collision conversion and engine equivalence remain **Unknown**.

`CollisionTriangle` accepts only finite binary32 vertices, enclosing AABBs, and
unique stable `(body, triangle)` identities. Exact zero-area triangles,
malformed bounds, duplicate identities, non-finite values, and resource-limit
violations fail closed (`offline/src/CollisionGeometry.cpp:35-114`). The BVH
canonicalizes by identity, selects the largest centroid extent with fixed
X/Y/Z tie order, stable-sorts centroid ties by identity, and emits deterministic
pre-order leaves; internal arithmetic is checked IEEE binary64
(`offline/src/CollisionBvh.cpp:522-667`,
`offline/include/ogc/CollisionGeometry.h:11-21`).

Readiness is explicit: only a completed successful build may query, while a
default-constructed, empty-build, or failed-build BVH returns `unsupported`
instead of silently representing empty space (`offline/src/CollisionBvh.cpp:
457-485,698-709`). Endpoint and backface semantics default to `unknown`; callers
must choose `MakeNormalizedCollisionRayQueryOptions()` or another explicit
policy. Exhaustive validation rejects unknown and out-of-range enum values
(`offline/include/ogc/CollisionBvh.h:66-83`,
`offline/src/CollisionBvh.cpp:102-158`). Fixed-seed tests exercise deterministic
repeated/shuffled layout, endpoint/backface behavior, malformed and extreme
inputs, and a hit-heavy BVH-vs-brute corpus with at least 4,096 actual hits
(`offline/tests/CollisionBvhTests.cpp:80-350,353-417`).

**Consequence:** this is a reusable normalized geometry primitive only. It does
not decode native NIF/Havok/MOPP data or claim scene membership, body/filter
selection, phantom overlap, engine endpoint/backface/coplanar behavior, native
hit association/order, or NGIO equivalence. The pinned NGIO source boundary is
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`; pinned CommonLibSSE-NG is
commit `b93280e832f263dbef44e44cbe2936622a02f91a`; see the dedicated
[normalized collision BVH note](research/offline-collision-bvh.md).

## F-099 - Global metadata ownership census found no exact isolated image

**Status:** The bounded diagnostic implementation and its negative result are
**Confirmed**; the kernel ownership relation that would authorize a future
loaded-memory read remains **Unknown**.

The explicit `--diagnose-process-ownership` runner mode is separate from and
mutually exclusive with `--capture-loaded-window`. Its census verifies the
held/hash-checked overlay executable, exact map device/major/minor/inode,
exactly one offset-zero image mapping, PE/image target containment, canonical
`STEAM_COMPAT_DATA_PATH` and `WINEPREFIX`, and launcher UID/start-time identity
with a retained pidfd. It samples bounded numeric same-UID `/proc` entries and
walks all bounded process-thread child lists. The private metadata transaction
retains only normalized relation booleans/counts and bounded identity metadata;
it does not read process memory, invoke ptrace, disassemble, read cmdline, or
retain raw map/environment text. The current implementation streams and caps
aggregate PID/thread/child/map/metadata/deadline work, resets stability across
zero-match samples, and revalidates launcher/candidate identities
(`tools/diagnose_process_ownership.py:1-1057`,
`tests/test_diagnose_process_ownership.py:1-502`,
`scripts/run-oracle-collision-isolated.sh:1-547`).
Remaining byte budgets are checked before each read, map/child counts are
charged before their parsers materialize entries. Thread IDs reserve both
aggregate and tree capacity before append; descendant child tokens are consumed
incrementally against a persistent queued-identity set with no full child-list
temporary. Map matching checks its deadline within the bounded list.
Observer-ready ownership metadata remains provisional until final runner
success; abnormal traps remove it.

Two pre-fix disposable launches reached the collision completion marker but
produced no census result: `ownership-census-01` failed because an unrelated
deleted map was treated as fatal, and `ownership-census-02` failed because an
unrelated map had an out-of-range (>uint32) offset that escaped the per-process
churn boundary. They are invalid implementation diagnostics, not ownership
evidence. The one post-fix diagnostic, `ownership-census-03`, completed with
schema-1 status `no-exact-match`, 173 samples, `scan_capped:false`, no
file-backed exact image inode match (zero exact image observations), zero
exact-prefix observations, zero candidates, and 4,157 bounded churn skips. No
metadata relation was therefore available to classify as descendant,
process-group, session, cgroup, or parent-chain evidence.

The aggregate-budget and stability hardening was added after this historical
run. It is covered by synthetic tests but was not used to produce or modify
the 173-sample private result; that result remains evidence only from its
recorded implementation.

**Confirmed:** this run did not find an exact fresh-prefix/overlay image by
global metadata observation and did not weaken the observer to a process-name
match. **Inference:** the image may be shorter-lived than the sampling window,
mapped with transient/deleted identity, or inaccessible through one of the
required metadata files; the aggregate does not distinguish those causes.
**Unknown:** the safe kernel ownership relation for a future capture. The
smallest decisive next step is a runner-created ownership primitive or
pre-launch supervisor/cgroup scope that binds the exact process while retaining
all existing image, prefix, UID/start-time, and no-memory gates. No loaded code,
container child, layout, ownership, MOPP, compressed mesh, triangle, query, or
native-equivalence claim is made.

## F-100 - NGIO state machine is implemented only at a normalized synthetic provider seam

**Status:** Synthetic adapter behavior is **Confirmed** by source review and
project-authored tests; native/provider and engine equivalence remain
**Unknown**.

The bounded `NgioCollisionSceneQuery` consumes explicit provider availability,
texture, body, hit, and visual-shape facts. It preserves the pinned owner CELL
phantom versus active CELL ray/support roles, strict collector-order ties,
independent minimum-fraction and maximum-Z ray fields, ordinary filtering,
phantom cliff priority, upward cliff relocation, four support checks, and
false-cliff recheck/fit-to-slope state. Settings collections are owned at
construction; body metadata and rules are sorted for bounded deterministic
lookup. Source useful-bound branching, floating phantom half-spans, integer
support-width truncation, absent visual objects, and missing-base false-cliff
behavior are covered by focused regressions
(`offline/src/NgioCollisionSceneQuery.cpp:735-1494`,
`offline/tests/NgioCollisionSceneQueryTests.cpp:218-895`).

The source basis is NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` (`src/Hooks.cpp:237-305`,
`src/RaycastHelper.cpp:49-143,169-489,521-855`, `src/Util.cpp:54-252`),
with CommonLibSSE-NG declaration evidence pinned to
`b93280e832f263dbef44e44cbe2936622a02f91a`.

**Consequence:** Unknown-by-default endpoint/backface policies, provider
ambiguity, native NIF/Havok/MOPP conversion, scene membership, filter and
phantom semantics, coplanar behavior, and engine/NGIO primitive or numeric
equivalence remain fail-closed. This adapter is not wired as the production
default; see [ADR-0018](decisions/0018-normalized-ngio-scene-provider.md) and
the [dedicated research note](research/ngio-offline-scene-query.md).

## F-101 - CMSD-local compressed-mesh triangles are a bounded normalized boundary

**Status:** The local decoder is **Confirmed** by pinned clean-room source
facts and project-authored tests. Native collision conversion remains
**Unknown**.

The new parser-neutral `DecodeNifCompressedMeshLocalGeometry` API consumes an
already parsed `NifCompressedMeshDataRecord` and a caller-supplied nonzero
stable body identity. It emits deterministic local-space
`CollisionTriangle` values in source order: big triangles, then chunks in
order, each chunk's strip expansion, then flat remainder triples. Big-triangle
indices directly address big-vertex XYZ values. Chunk XYZ values use the
binary32 expression `translation.xyz + float(u16) / 1000.0f`; strip step
parity emits `(a,b,c)` then `(a,c,b)`; and chunk global bases advance by
big-vertex and preceding chunk vertex-triplet counts. **Inference (tool
convention):** the decoder accepts `0xFFFF` as the no-transform sentinel
emitted by the pinned PyNifly writer. ADR-0028 now permits valid transform
indices only through its separately labeled project-normalized formula; this
does not change the native evidence boundary. The same tool convention is used for an
unlinked `reference`; non-sentinel chunk references return
`unsupportedReference` rather than being followed. These values do not
establish native loader transform or linkage semantics. Pinned source lines and
licenses are recorded in the
[focused note](research/nif-compressed-mesh-local-geometry.md) and
`docs/SOURCES.md`.

The implementation performs checked count/index/strip/remainder arithmetic,
finite-coordinate and non-degenerate triangle validation through the existing
normalized geometry contract, caller-configurable aggregate input-element and
input-byte caps before deep scans, bounded retained-byte/output limits, and an
all-or-nothing preflight before allocation. Focused tests cover direct big
triangles, quantized chunks, alternating strips, flat remainders, multiple
chunks and stable keys, malformed indices/accounting, non-finite and
degenerate values, valid/invalid/zero transforms, unsupported references,
aggregate limits, and
later-failure rollback (`offline/src/NifCompressedMeshGeometry.cpp:13-724`,
`offline/tests/NifCompressedMeshGeometryTests.cpp:1-423`).

**Consequence:** `ready` means only CMSD-local normalized geometry. This does
not establish Skyrim's scaling or rigid-body units, native serialized-transform
conversion/composition, shape keys, materials or filters, MOPP execution/order,
scene membership, world-space attachment, native triangle omission/order,
collision queries, or engine equivalence. The decoder is wired to the bounded
authoring diagnostic/CLI but not a scene provider or compiler; ADR-0019 and
ADR-0028 preserve that boundary.

## F-102 - Normalized triangles now have a bounded deterministic ray-provider seam

**Status:** Synthetic provider and integration behavior are **Confirmed** by
project-authored tests. Native scene, primitive, and engine equivalence remain
**Unknown**.

`NormalizedCollisionSceneProvider` deep-owns canonical scene identities,
normalized triangles, optional FormKeys, and sorted body metadata. Its build is
all-or-nothing, rejects duplicate or orphan identities, requires every
triangle body to be described, builds one `CollisionBvh` per nonempty scene,
and preallocates a bounded hit workspace. A successful known empty
scene returns `noHit`; an unbuilt provider or unknown identity returns explicit
`unsupported`. Ray outputs preserve deterministic normalized hit order,
strictly increasing collector order, and the already-owned sorted scene body
table; the per-scene returned-body cap keeps that inherited batch bounded.

This provider uses the project’s explicit normalized inclusive/two-sided ray
policy only. It does not decode native NIF/Havok/MOPP, infer scene membership,
perform phantom overlap, sample landscape textures, classify visual shapes, or
claim Skyrim/Havok endpoint, backface, coplanar, collector, numeric, or filter
equivalence. Borrowed identity pointers and result spans are valid only until
the next provider operation, including Build/rebuild, and the provider is
intentionally single-query-at-a-time. The source
and implementation boundary is recorded in
[`docs/research/normalized-collision-scene-provider.md`](research/normalized-collision-scene-provider.md)
and [ADR-0020](decisions/0020-normalized-collision-scene-provider.md).

## F-103 - Collision authoring/local geometry remains separate from scene membership

**Status:** The bounded join and its classifications are **Confirmed** by
project-authored synthetic tests. Native collision attachment, transforms,
MOPP/Havok behavior, and query readiness remain **Unknown**.

`CollisionAuthoringInventory` evaluates each distinct catalog asset once in
catalog order. CMSD-local readiness requires a decoded catalog graph, exactly
one owner, a serialized-ready owner chain, and successful local decoding. The
inventory preserves owner block/chain statuses, decoder errors, semantic
blockers, and local triangles while assigning only a diagnostic body identity.
Physical membership remains independent: group 9 is a direct-cell candidate
only with no effective physical blockers; NPC/ACHR, groups 8/10, unknown groups,
and blocked cells remain explicit unsupported/unknown statuses. Raw bucket and
effective bucket-plus-global blocker bits are retained.

Hard caller caps bound assets, cells, references, input work, triangles, and
retained bytes. Successful retained-byte diagnostics use actual vector and
string capacities after construction, including the local decoder's actual
post-`reserve` triangle capacity; a later genuinely empty asset can succeed
when no triangle/retained budget remains. Catalog binding/index accounting is
validated before output; invalid, overflow, resource, and allocation failures
return no partial inventory. The CLI exposes aggregate counters in diagnostic
schema 2 and an explicit private JSONL reference manifest. Local triangles are
not wired into `NormalizedCollisionSceneProvider`, and no REFR/NIF/body/CMSD
transform or unit conversion is performed.

Private manifests use per-target exclusive temporary handles and checked
flush/close plus same-directory replacement. This requires caller-controlled
target directories that untrusted concurrent actors cannot write or namespace-
mutate; the writer does not claim post-create attacker-race resistance or
crash-time directory durability. Windows uses its process default/inherited
DACL; the explicit mode 0600 guarantee applies only to POSIX.

See [ADR-0021](decisions/0021-collision-authoring-inventory-boundary.md) and
[the focused research note](research/collision-authoring-inventory.md).

## F-104 - Large-reference occurrences remain an authoring audit, not a merge

**Status:** Serialized-to-final comparison and deterministic grouping are
**Confirmed** by project-authored synthetic tests. Native merge precedence,
attachment, and runtime collision membership remain **Unknown**.

`LargeReferenceAuditIndex` emits one row per occurrence in original order and
groups only live canonical worldspace/reference pairs. It reports total pair
occurrences, distinct source-definition count, same-definition/cross-definition
duplicates, direct worldspace/CELL resolution, physical raw/effective blockers,
RNAM/XCLC and position-floor comparisons, group/state facts, and unconditional
`runtimeMembershipUnknown`/`nativeMergeUnknown` bits
(`offline/include/ogc/LargeReferenceAudit.h:171-295`,
`offline/src/LargeReferenceAudit.cpp:245-1144`). A
`uniqueAuthoringMatch` is only a strict authoring comparison label; it does not
select a native winner or establish attachment, filtering, runtime readiness,
scene membership, or query readiness.

The load-order CLI exposes aggregate counters and writes numeric private JSONL
only with explicit `--private-large-reference-audit`; bounded regular-file
reads and the trusted-directory private-output contract are documented in
`offline/tools/LoadOrderScan.cpp:1-807` and
`offline/src/LoadOrderScanCli.cpp:12-186`. Exact pinned public-source facts
and licenses are recorded in `docs/SOURCES.md` and
`docs/research/large-reference-audit.md`; they distinguish CommonLib
declarations, xEdit tool behavior, Mutagen serialized layout, and Unknown
native merge behavior.

The correction is also **Confirmed** by synthetic tests: worldspace-not-live
and reference-not-live are independent flags/counters; RNAM/definition
worldspace identity is compared separately with direct and physical
worldspaces and all must agree for the local label; retained output vectors
are preflighted before reservation; and the numeric JSONL serializer enforces
a transactional 512 MiB logical-byte cap. `offline/tests/LargeReferenceAuditTests.cpp:103-551`
contains these regressions. The scratch cap counts simultaneous vector element
capacities (locator, physical facts/order, pair members, and group indices),
not allocator metadata or stack frames.
## F-105 - Normalized NIF owner-space remains a project diagnostic

**Status:** The bounded owner-path retention, normalized transform adapter, and
once-per-asset integration are **Confirmed** by project-authored synthetic
tests. Native collision attachment, world/scene/query readiness, and Havok/
MOPP equivalence remain **Unknown**.

`NifCollisionAssetCatalog` retains only validated root-to-owner AV path
elements, with parent identity and exact serialized transforms, under
per-owner/catalog caps. `AttachNifCollisionOwnerSpace` applies an explicitly
project-normalized row-major parent*local convention using binary64
intermediates and final finite binary32 conversion. It preserves keys/order,
recomputes exact output AABBs, rejects malformed/non-finite/overflow/
post-conversion-degenerate results, and never clears
`worldTransformCompositionUnknown` or `targetBodyAssociationUnknown`.
`NifCollisionOwnerAttachmentIndex` evaluates each catalog asset once over the
existing CMSD-local inventory and accounts actual path/triangle/string/digest
capacities. Evidence is at
`offline/include/ogc/NifCollisionOwnerAttachment.h:1-210`,
`offline/src/NifCollisionOwnerAttachment.cpp:1-746`,
`offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` confirms serialized local/object
transform ordering and local-to-parent formulas at
`include/Objects.hpp:33-50`, `src/Objects.cpp:43-67`,
`include/Object3d.hpp:488-563,1093-1098,1121-1124`, and
`src/Object3d.cpp:323-328`. Parent*local graph aggregation is an **Inference**;
the binary64 policy is project-normalized rather than a claim of Nifly/CommonLib
float-equivalent arithmetic. No native runtime application was observed.

See [ADR-0023](decisions/0023-normalized-nif-owner-space-diagnostic.md), the
[research note](research/nif-collision-owner-space-attachment.md), and the
[synthetic experiment](experiments/nif-collision-owner-space-normalization.md).

## F-106 - Normalized REFR placement remains a project diagnostic

Status: The bounded per-reference placement adapter and summary join are
**Confirmed** by synthetic tests. They do not establish native/world/scene
collision equivalence.

The adapter uses raw finite binary32 DATA position/rotation radians and XSCL.
F-117 supersedes its original v1 rotation convention with the bounded native
matrix and labeled v2 transpose/application diagnostic; F-120 supersedes its
asset-local body key with a stable project reference-body key. Binary64
placement intermediates, final binary32 checks, exact AABBs, triangle order,
and canonical digests remain. The summary index emits every authoring reference in
CELL/reference order, transforms only direct candidates, retains blockers, and
releases placed triangles after each row. Placement mode retains an exact raw
DATA/XSCL bit snapshot aligned with each authoring reference, guarding against
joining a different transform snapshot with matching IDs. Fixed asset byte
count/SHA-256/status provenance similarly guards against a same-sized
unrelated owner-attachment index; neither is a native body identity.

This is project-authored behavior. Native Euler order/handedness,
REFR-to-body composition, CELL/world attachment, RNAM merge,
enable/XESP/XATR/parent-worldspace semantics, rigid/MOPP/CMSD native transforms,
native body association, filters/materials, scene membership/order/query readiness,
and native numeric equivalence are **Unknown**. See
[ADR-0024](decisions/0024-normalized-reference-placement-diagnostic.md), the
[research note](research/nif-collision-reference-placement.md), and the
[synthetic experiment](experiments/nif-collision-reference-placement.md).

## F-107 - Native REFR transform capture is bounded but not yet promotable

**Status:** The opt-in capture mode, exact runtime-target validation,
three-run comparator, and repeatability of the archived native fixture are
**Confirmed**. Native Euler promotion remains **Unknown** because archived
schema-1 repeats, conservatively migrated to partial corrected-schema records,
do not satisfy the observation/candidate gate.

`GRASS_ORACLE_MODE=refr-transform` resolves Address Library ID `19753` and
requires RVA `0x2E8890`, an exact `RtlLookupFunctionEntry` interval, executable
and readable bounds, and bounded target/direct-callee hashes. The archived
Riverwood cell load called `TESObjectREFR::GetTransform`
only on loaded static REFR objects with a parent CELL and records raw angle,
location, scale, translation, and 3x3 rotation float bits. Raw code/logs stay
under ignored `captures/private/`; public summaries contain only normalized
RVAs, hashes, and bit patterns.

The latest archived private repeats are `refr-transform-run7`, `run8`, and
`run9`; they have distinct process tokens, 295 samples, three legacy ranges,
and legacy normalized semantic SHA-256
`515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
They contain identity, Y-only, Z-only, and noncommuting XYZ inputs but no
X-only input. Their older schema lacks corrected control-flow metadata;
conservative migration marks all three `partial-code` and yields normalized
semantic SHA-256
`1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`.
The comparator requires exactly three distinct process tokens with identical
runtime/fixture/range/sample semantics, evaluates all six Euler orders with
sign and transpose variants, canonicalizes the
`(order,signs,transpose)~(reverse(order),-signs,!transpose)` aliases, and
requires exact matrix-bit coverage in addition to numeric class uniqueness.
One admissible equivalence class with two aliases remains and exact coverage
is absent, so the project convention `normalized-reference-space-v1-rz-ry-rx`
is not promoted. A corrected live repeat is currently blocked by an unrelated
running Skyrim process; it was not touched.

The default schema-2 summarizer rejects these old records. The explicit
`--legacy-schema-1-partial` command accepts only their bounded known shape,
projects it in memory, and reproduces corrected semantic SHA-256
`1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589` with
`inconclusive` status and a false promotion gate. The runner's fresh-child
cleanup uses randomized quarantine plus identity revalidation and leaves
residue on detected replacement; adversarial same-UID concurrent namespace
mutation is outside this Python API's guarantee.

A fresh corrected-schema launch was attempted after the pre-existing-process
guard was clear. The contained Skyrim/plugin startup reached the private
diagnostic, but no capture completion marker or schema-2 record arrived within
the bounded wait. The runner failed closed while snapshotting a missing
`gamescope.log` failure artifact, then cleaned its dedicated runtime child.
This attempt is invalid/non-evidence; no analyzer output or native promotion
is inferred, and additional launches are held pending correction of that
failure path.

The runner finalization contract was then corrected without changing native
capture semantics: Gamescope output is held in the dedicated runtime child
until graceful shutdown, Oracle-log discovery is bounded and no-follow under
the isolated Documents root, and incomplete outcomes attempt to preserve each
safe existing artifact plus owner-only metadata and an exact existing-artifact
hash list. Metadata/hash write or readback failure is explicit non-success;
`proton-logs` is optional diagnostic output outside that success manifest.
Cleanup deadlines are finite, and a still-owned runtime child is retained.
Any observed symlink below the discovery root blocks a valid candidate; a
same-UID namespace race between path checks remains outside the portable API
guarantee.
The first post-hardening invocation was refused after an unrelated Skyrim
process appeared between read-only checks. It launched no game: the disposable
owner-only runtime child created before refusal was removed by cleanup, leaving
only the empty retained capture directory. After that process exited naturally,
one new child was the sole actual game launch and completed with all metadata
completion/artifact/cleanup booleans true and one valid schema-2 record. That
record is `partial-code` with 295 samples and three ranges,
`direct_callee_complete=true`, `sample_selection_complete=true`, and
`control_flow_complete=false`; the target range is incomplete while both
direct-callee ranges are complete. It is not enough for the strict three-run
analyzer or promotion gate; the native convention and downstream
placement/collision/CGID behavior remain unchanged pending a
classifier-boundary decision and Sol review.

REFR-to-NiAV/root and collision-body composition remain **Unknown**.

## F-108 - Direct primitive collision leaves are serialized prerequisites only

**Status:** Exact direct-leaf framing and catalog retention are **Confirmed**
for project-authored canonical SSE fixtures. Native collision readiness remains
**Unknown**.

The parallel primitive chain retains the exact base-first
`bhkCollisionObject -> bhkRigidBody|bhkRigidBodyT` prefix and four Nifly-pinned
leaves: `bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
`bhkConvexVerticesShape`. Material/radius prefixes, opaque padding/property
words, finite Vector3/Vector4 fields, independent bounded vectors, exact EOF,
and deterministic typed alternatives are tested. The catalog reports typed
primitive counts and actual retained vector capacity separately from existing
MOPP/CMSD accounting.

The aggregate-only `--catalog-only` diagnostic is deliberately incompatible
with every private-output option. This compatibility check runs immediately
after argument parsing, before plugin/asset-source requirements, private-path
validation, or catalog work; focused CLI tests cover both option syntaxes and
verify that no private destination is created.

Primitive-only owners remain unavailable to CMSD triangle/local geometry and
CGID. List/transform/convex-transform/phantom/nested/MOPP layouts are explicit
unsupported topology. Filter/material conversion, rigid-body units, primitive
conversion, owner/world composition, target/body association, scene
membership/order, Havok overlap/ray behavior, and native numeric equivalence
are **Unknown**. Evidence is pinned to Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
`include/bhk.hpp:531-578,610-642,684-698`, and
`src/bhk.cpp:111-117,151-163,196-202`.

See [ADR-0026](decisions/0026-exact-direct-primitive-catalog-boundary.md), the
[research note](research/sse-nif-primitive-shape-catalog.md), and the
[synthetic experiment](experiments/sse-nif-primitive-shape-catalog.md).

## F-110 - Primitive serialized coverage is preserved through authoring joins

**Status:** Typed propagation and fail-closed accounting are **Confirmed** by
project-authored authoring fixtures. Primitive conversion and runtime/query
readiness remain **Unknown**.

`CollisionAuthoringInventory` now retains a parallel primitive serialized
status for each catalog owner, asset, and bound reference, alongside the exact
raw primitive decoder status. It copies only bounded status, blocker, error,
and typed-kind metadata; the catalog remains the sole owner of primitive
numeric arrays and serialized payloads. Asset and reference counters
distinguish serialized-ready, catalog-unavailable, zero-owner, multiple-owner,
owner-not-ready, missing-binding, and each of the four typed leaves. The one
intentional constrained-chain result, `unsupportedConstraints`, retains its
typed chain and kind but maps to aggregate `ownerNotReady`; only raw
`serializedReady` is ready. A serialized-ready primitive owner still has all
native conversion, unit, transform, body, scene, query, and numeric-equivalence
blockers.

The join recomputes the catalog's primitive owner/ready/kind/unsupported
accounting before retaining output. Counter disagreement, impossible primitive
status/chain combinations (including CMSD-only statuses), a serialized-ready
status without a chain, chain/status mismatch, or kind overflow is
transactional `invalidInput`; existing MOPP/CMSD authoring results are
unchanged. At that checkpoint the public selection event was schema 5 with
explicitly prefixed aggregate fields; F-118 subsequently advances that event
to schema 6 to label normalized CMSD transforms, while catalog-only remains
schema 3. The private reference manifest exposes both raw chain status and
aggregate serialized status under its existing opt-in private boundary.

## F-109 - Native REFR control-flow completeness is instruction-boundary-aware

**Status:** The decoder boundary and synthetic CFG behavior are **Confirmed**;
at this earlier analyzer milestone no follow-up capture had been performed, so
native promotion remained **Unknown**.

The target and every recursively captured direct-callee unwind range are now
analyzed from entry offset zero with the official Zydis 4.1.1 x86-64 long-mode
decoder. A reachable instruction must claim a non-overlapping exact boundary.
Direct conditional branches follow both target and fallthrough, direct
unconditional branches follow only their in-range target, and direct near
relative calls are returned as structured call edges while their fallthrough
and in-range entry are modeled. Near `RET` is terminal. The observed internal
short jump pattern containing `EB 0A` is therefore complete when its target
decodes to `RET`, while opcode-like bytes in skipped padding/immediates do not
create edges.

**Confirmed fail-closed boundary:** Outside-range/overflow branches,
middle-of-instruction or overlapping targets, invalid/truncated decode,
indirect/far call/jump, far/interrupt/syscall/system/undefined returns or
transfers, unclassified control-flow categories, and deterministic range,
instruction, or worklist caps mark the range unsafe. Reachability is explicit:
unreachable bytes are not required to decode, but every reachable path must be
resolved. The bounded closure deduplicates exact entry/interval identities and
rejects inconsistent overlaps or unresolved/capped/unsafe edges.

This evidence changes only the diagnostic completeness result. Schema 2,
sample selection, capture isolation, analyzer/promotion gates, normalized
placement, collision, and CGID behavior are unchanged. At that earlier
analyzer milestone, no follow-up capture had yet occurred; the existing
private retry was not reread, and no final modlist was inspected. Evidence is
pinned to Zydis tag commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`,
`include/Zydis/Decoder.h:257-259`,
`include/Zydis/DecoderTypes.h:416-438,1066-1088`,
`include/Zydis/SharedTypes.h:203-234`, and vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` Zydis port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138`.

The controlled pinned-LZ4 stock census is also **Confirmed** as an aggregate
serialized result: 1,896 direct primitive owners (362 box, 18 sphere, 214
capsule, 1,302 convex-vertices), of which 1,719 were serialized-ready, beside
5,722 serialized-ready MOPP owners. This delta is not a native collision,
triangle, scene, query, or CGID coverage claim.

## F-110 - Native REFR entries must be exact unwind begins

**Status:** **Confirmed** by implementation and focused synthetic/build
validation; native promotion remains **Unknown**.

The instruction-aware analyzer proves only offset-zero reachability, and the
native integration now enforces the matching runtime invariant: Address
Library ID 19753 must equal the exact `RtlLookupFunctionEntry` begin, and every
decoded out-of-range direct call must resolve to the callee unwind begin.
Interior/funclet entries are rejected as partial rather than silently scanning
an interval from a different entry. Pending closure items are copied before
vector growth, so transitive closure processing does not retain an invalidated
vector reference.

**Confirmed fail-closed decoder coverage:** UD0/UD1/UD2, transaction
instructions, indirect/far/system transfers, and both worklist orders for
middle-of-instruction targets are covered. Zydis 4.1.1 classifies JRCXZ, LOOP,
LOOPE, and LOOPNE as `ZYDIS_CATEGORY_COND_BR` short branches; these forms are
explicitly validated as conditional target-plus-fallthrough paths. No
arbitrary-entry coverage or native target-completeness claim is made. At this
earlier review correction, existing private retry bytes were not reread and no
follow-up capture had yet occurred; no modlist validation or promotion was
performed.

## F-111 - Initial cfg01 missing unwind leaves (historical boundary)

**Status:** The cfg01 unresolved-target facts and pure contract behavior are
**Confirmed**. At this initial boundary, native fallback acceptance was
**Inference** because no post-change capture had yet exercised it.

At the initial fallback boundary, the two unresolved direct-call destinations
were covered by an exact initial allowlist: REL `24374→24375` bounds
`0x3A8DF0..0x3A8E10`, and REL `109629→109630` bounds
`0x153B7A0..0x153B7F8`. The next IDs are read-envelope endpoints, not inferred
function ends. Runtime acceptance requires exact direct-target/start and
start/end RVA matches, valid ordering, a bounded in-module interval,
readable/executable bytes, and no address in the envelope belonging to a
Windows unwind entry. The general unwind lookup remains primary; no generic
nearest-ID rule exists.

An accepted leaf still passes the existing reachable-entry Zydis CFG from its
exact start. A branch/fallthrough escape, invalid transfer, decode failure, or
cap remains incomplete. Schema 2, sample selection, promotion gates, and
offline placement/collision/CGID behavior were unchanged. At that initial
boundary, no raw cfg01 bytes or private paths were retained, and no post-change
capture, final modlist validation, or promotion had yet occurred.

## F-112 - CMSD local geometry is demand-filtered by eligible references

**Status:** Demand classification, skip accounting, and fail-closed caps are
**Confirmed** by production inventory fixtures. Native scene membership,
collision conversion, and query readiness remain **Unknown**.

The authoring inventory performs one pure prepass over physical CELL rows and
marks an asset demanded only when a bound row is `directCellCandidate`. NPC,
blocked, persistent, visible-distant, unsupported-group, and missing-binding
rows do not create raw asset demand. The raw asset bit survives structural
catalog/owner failure; each reference independently reports demand only for
its own eligible bound membership. A shared asset is materialized once if any
eligible row demands it; ineligible rows retain their independent membership
and bound asset diagnostics.

An otherwise valid sole-owner serialized-ready CMSD asset with no eligible
demand is explicitly `notDemanded`. It contributes no input-work totals,
triangles, or retained local geometry capacity. Catalog-unavailable,
zero-owner, multiple-owner, and owner-not-ready states remain structural
statuses and are never relabeled as skipped geometry. A direct candidate
observing `notDemanded` is an internal invalid-input condition. Existing input,
triangle, and retained-byte policies are unchanged: over-cap work succeeds
when undemanded and fails transactionally when demanded.

The full selection event is diagnostic schema 6 with the named normalized CMSD
transform convention, raw demanded-ordinal,
decode-attempted, and decode-skipped-not-demanded asset counts plus requested
CMSD input-work totals; catalog-only remains schema 3. The private reference
manifest exposes independent reference demand plus prefixed asset demand/status
fields. No units, transforms, native MOPP execution, scene
membership beyond the existing classifier, queries, or collision generation
are inferred.

## F-113 - Direct unconditional tail transfers require bounded closure

**Status:** The normalized capture outcome and PE exception metadata are
**Confirmed**; matching loaded unwind lookup and post-edit tail-closure
runtime success remain **Inference** until a future authorized capture.

One post-edit schema-2 capture completed operationally with owner-only
artifacts and an exact manifest. It was `partial-code` with 295 samples, six
normalized ranges, complete sample selection, and incomplete direct-callee and
control-flow completeness. Both prior exact leaf fallbacks were accepted. The
`0x153B7A0..0x153B7F8` range still failed `branch_out_of_range` because
reachable E9 tail jumps at `0x153B7C8` and `0x153B7F1` both target
`0x153C450`; no third range appeared.

Bounded PE exception metadata identifies exactly one x64 `RUNTIME_FUNCTION`
covering `0x153C450..0x153CD10` (length `0x8C0`). This target is therefore
unwind-backed, not a third leaf and not an Address Library adjacency claim.
The scanner now emits reachable external direct unconditional JMPs as
structured tail-transfer edges without fallthrough. The production closure
resolves them through primary unwind lookup, requires exact begin equality,
checks arithmetic/cap/overlap/unresolved edges, and preserves the two-entry
no-unwind fallback only for its original leaves. External conditional branches
remain partial. The legacy schema-2 `direct_callee_complete` field covers both
direct CALL and unconditional tail-transfer closure. X-only input was false,
exact matrix classes were zero, and no repeat or promotion was justified.

## F-114 - The transform probe uses an exact six-reference Tamriel fixture

**Status:** The stock cell parse, deterministic fixture contract, and exact
three-run isolated runtime agreement are **Confirmed**.

The controlled fixture is Tamriel worldspace `0x0000003C`, exterior coordinates
`(5,35)`, and exact CELL `0x0000392C`. Its six sorted stock group-9 children
are static REFRs `0x000FF3E0` (X-only), `0x000FF3E1` (identity), `0x000FF3F7`
(Y-only), `0x000FF3F8` (noncommuting XYZ), `0x000FF402` (Z-only), and
`0x00100591` (Z-only), each guarded by exact input angle bits. Runtime
selection requires the resolver's exact CELL FormID, Reference form type,
parent CELL, finite input/output values, and one occurrence of every allowlisted
ID. Missing, duplicate, changed, wrong-cell, unreadable, or rejected expected
selection is incomplete. Unrelated runtime occupants are ignored because they
are not authored stock-child evidence and can never enter sorted output.
No speculative base-object or vtable traversal was added.

Schema-2 records now carry fixture identity
`tamriel-cell-0000392c-transform-set-v1` and cell `0x392C`; the default
summarizer rejects old Riverwood records. Its explicit schema-1 migration
preserves the archived Riverwood identity and forces partial evidence. The
prior ready post-tail capture remains historical evidence only: it lacked
X-only input and had zero exact matrix classes, so no repeat or promotion is
justified. Its normalized semantic SHA-256 was
`acf8f61e8ebf46efbc9238919fc158c517ed1959adee6ddcbaedadf8a9590023`.
Three final-source isolated runs loaded the exact cell, observed all six IDs
through attachment events, emitted status `ready`, and agreed exactly at 54/54
native matrix bits in one convention class. The strict promotion gate passed.

## F-115 - Native transform comparison has an explicit bounded f32 contract

**Status:** The clean-room implementation, synthetic tests, archived aggregate,
and exact three-run six-reference evidence are **Confirmed** within the bounded
normal domain; the large/table domain remains **Unknown**.

`tools/summarize_refr_transform_capture.py` now exposes comparator
`native-refr-transform-f32-v1`. It applies explicit binary32 conversion after
each documented operation, including the tiny path, split-pi reduction,
nearest-even quadrant selection, signed four-term Horner polynomial, and the
right-associated `Rx(-x) * (Ry(-y) * Rz(-z))` matrix product with
left-associated binary32 sums inside each element. It
accepts only finite `x` and cosine lanes with `abs(v) < 10000.0f`; unsupported
domain results carry an explicit reason and cannot fall through to host libm.
The previous host-float64 epsilon comparator remains a diagnostic with an
explicitly false promotion-eligibility flag.

The promotion report now requires all comparator lanes supported, all 9 matrix
bits exact, one canonical mathematical equivalence class (with per-alias bit
metrics and the best exact representation reported),
complete six-reference/code gates, and exact three-run semantic agreement.
Synthetic tests cover constants, signed zero, the threshold, normal reduction,
quadrant signs, matrix ordering, domain rejection, unsupported samples, bit
mismatches, aliases, and legacy partial evidence.

The approved archived run7--run9 validation produced 295 samples and
`2655/2655` exact native matrix bits with `max_abs_error=0.0`; it remains
inconclusive and non-promotable because explicit schema-1 migration forces
partial historical code evidence. This aggregate confirms only the bounded
analyzer behavior on archived records, not live native equivalence.

## F-116 - Attach-event sampling closes temporary REFR fixture lifetimes

**Status:** **Confirmed** by the isolated development sequence and three final
ready captures.

The CELL load seam is asynchronous. Immediate capture and later global-form or
retained-cell lookup each found only persistent REFR `0x000FF3F8`. The exact
CELL fully-loaded event was observed, while its reference attach stream carried
all six allowlisted objects before five temporary objects left those later
lookup surfaces. The probe now samples each allowlisted attach-event object
immediately and holds only normalized `Sample` values, not a raw object or
private path. Every sample still passes full object readability, exact parent
CELL, Reference type, exact input bits, finite output, uniqueness, and sorted
six-ID completeness. Repeated notifications are idempotent for the same unique
FormID, and unrelated runtime occupants are ignored.

Each final-source capture is status `ready`, contains six samples and seven
complete code ranges, covers identity plus X/Y/Z and noncommuting XYZ, and
matches the bounded native comparator for 54/54 matrix bits in exactly one
mathematical convention class. All three normalized semantics agree and the
promotion gate is true.

## F-117 - The bounded native REFR matrix is integrated bit-exactly offline

**Status:** **Confirmed** project implementation within ADR-0027's promoted
normal argument domain. Later placement composition remains diagnostic.

The allocation-free C++ `NativeRefrRotation` component consumes raw DATA angle
bits, preserves signed zero, rejects non-finite and unimplemented large/table
inputs, and places a binary32 rounding barrier after each documented helper and
matrix operation. It constructs the captured right-associated
`Rx(-x) * (Ry(-y) * Rz(-z))` result. Synthetic tests match the independent
Python promotion oracle exactly for both the six-reference noncommuting input
and an input that distinguishes right from left association, as well as the
tiny threshold and normal reduction outputs. A deterministic disposable
cross-language harness additionally matched 4,101/4,101 oracle cases.

Reference placement retains the exact nine matrix bits and labels contract
`native-refr-transform-f32-v1`. Its v2 normalized diagnostic transposes that
matrix to preserve the existing active column-vector staging convention; it
does not promote the transpose/application, owner geometry, XSCL/translation,
or final coordinate arithmetic as Skyrim-equivalent. An angle outside the
bounded domain yields `unsupportedRotationDomain` with no triangles rather
than falling back to host libm or an epsilon approximation.

## F-118 - Normalized CMSD transforms unlock every demanded stock decode

**Status:** Serialized field/index relations and bounded project behavior are
**Confirmed**; native transform conversion and collision equivalence remain
**Unknown**.

The CMSD-local decoder now accepts a non-sentinel chunk transform only when it
indexes the parsed transform table. Convention
`normalized-cmsd-chunk-transform-v1-xyzw` normalizes the finite nonzero XYZW
quaternion algebraically in binary64 and applies
`transform.translation + R(q) * (chunk.translation + u16/1000.0f)` before
checked binary32 conversion. Invalid indices, zero/non-finite transforms,
output range failure, and non-sentinel chunk references fail the whole decode.
All transform records are charged to aggregate input budgets, while unused
records are not interpreted. Big triangles remain unchanged.

Two controlled Skyrim.esm-plus-Update.esm pinned-LZ4 runs were byte-identical.
All 205 demanded decode attempts became normalized-local ready, producing
41,162 triangles and zero local geometry failures from 307,583 input elements
/ 679,092 bytes. The increase over the prior census is exactly 307 transform
records / 9,824 bytes. The 5,085 viable undemanded assets remain skipped.

This does not clear `compressedMeshReconstructionUnknown`, promote a Havok
shape, or feed compiler collision decisions. At that checkpoint the opt-in full
placement summary advanced until its existing retained/string storage cap and
published no partial file, exposing the compact summary work closed by F-119.

## F-119 - Compact summaries close the stock reference-placement census

**Status:** Fixed summary representation, complete stock classification, and
repeat output are **Confirmed** project behavior; native placement and scene
semantics remain **Unknown**.

Placement rows now replace owned error strings with a finite diagnostic code
whose total mapping preserves exact JSON text. Ready geometry digests are fixed
32-byte SHA-256 values and serialize to the same lowercase hexadecimal form.
An unknown diagnostic or malformed digest is structural failure. Non-ready
rows, canonical order, exact status detail, and transactionality are preserved;
no reference, work, retained-memory, string, or JSON cap was raised.

The GNU/Linux row is 216 rather than 272 bytes. Two controlled stock runs are
byte-identical across all 712,929 rows (531,567,023 bytes, SHA-256
`53bf7f320c02c0d4af1548eeb33700f9b593704aa3510fde68a9feb08d8fb310`).
They expose 634 project-normalized ready references containing 143,971
transformed triangles, 332 owner-unavailable rows, 50 asset-unavailable rows,
661,741 physical-blocked rows, and 50,172 unsupported-membership rows.

The corpus-wide private JSON remains diagnostic and nearly reaches its 512 MiB
logical cap. The next compiler slice must join compact ready rows into bounded
per-cell scene geometry directly; it must not treat successful private JSON
publication as a generation prerequisite.

## F-134 - SetRotation reaches one bounded implementation through two adapters

**Status:** Exact-three loaded-code identity is **Confirmed for Skyrim
1.6.1170 and the pine04 unattached capsule**; the called quaternion helper and
general arithmetic remain **Unknown**.

Schema 16 proves that `hkpMotion` vtable slot `0x0D` begins at RVA `0xB32870`,
crosses exact direct-tail adapters at `0xB32870` and `0xBE65B0`, and reaches
the unique runtime-function interval `[0xBE65D0,0xBE665B)`. The adapter sizes
are 15 and 18 bytes; the final interval is 139 bytes. Every range is executable,
readable, normalized, bounded, hashed, and raw-byte-free in the public record.

Three fresh isolated processes agree on semantic digest
`369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
and normalized-summary SHA-256
`4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.
The same runs still restore the pine04 matrix and swept quaternions exactly.

Private disassembly identifies a direct call to RVA `0xA89B70` inside the
final range. That is a bounded next target, not yet evidence of its complete
range, ABI, or arithmetic. No general quaternion conversion, attached-scene
behavior, provider/generator integration, or CGID collision behavior is
promoted. See ADR-0045.

## F-137 - Expanded SetRotation discrimination remains aggregate and bounded

**Status:** The schema-19 through-path record is **Confirmed** for the
declared pine04 corpus and exact-three final-source processes; helper ABI and
general quaternion arithmetic remain **Unknown**.

The development-only observer extends the six schema-18 inputs to 13 finite
binary32 inputs. The seven reviewed extensions cover Z-negative, negative-W,
sign/component permutation, norm/layout, W=0, and norm-above-one controls.
Identity is reapplied before each sample, all 12 matrix lanes are recorded,
translation is separate, and original/restored matrix bits are required to
match. Three fresh processes agree on semantic digest
6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0 and
normalized summary
23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78. A
separate pine05 process retains the experiment fields absent.

Private normalized-field comparisons explicitly separate four named aggregate
models: separate-rounded conventional diagonal ordering matches 124/156
matrix lanes, normalize-first matches 84/156, transpose matches 72/156, and
normalize-first transpose matches 67/156. These counts are output
discrimination for the named candidates only (for example, sample 1/lane 3
separate-rounded 00000000 versus observed BF7FFFFF, and sample 5/lane 0
normalize-first 3E2FD6A0 versus observed 3E3851EA); they do not establish helper
register ownership, native branches, or a general formula. No standalone
routine or production path is promoted. This historical through-path statement
does not supersede F-183's later path-local static ownership audit; accepted
runtime entry/exit ownership and generalized ABI remain Unknown. See ADR-0048
and the schema-19 experiment entry.

## F-136 - SetRotation through-path corpus is bounded but helper ABI remains unknown

**Status:** Through-verified SetRotation I/O is **Confirmed** for the declared
pine04 corpus only; direct helper ABI and general arithmetic remain **Unknown**.

Schema 18 adds an explicit isolated experiment that calls only the already
verified SetRotation target. It records six fixed binary32 quaternion inputs,
all four lanes of each of three matrix columns (12 bits per sample), and three
translation bits per sample. Identity is reapplied before every input, and the
captured original quaternion, matrix, translation, body attachment, shape, and
user-data invariants are checked after unconditional restoration. The public
provenance is `verified-set-rotation-output`; it is not a direct helper ABI
claim and is not wired into any standalone provider or generator.

The six inputs are identity, binary32 positive X/Y/Z axis quarter-turn inputs,
the captured pine04 quaternion, and a finite mixed-sign input with norm squared
0.99. Three fresh isolated final-source processes agree on semantic digest
`294de386125cac5f31829fc0623620ca7171606004f066c53bb0f7e50bde630e` and
normalized-summary SHA-256
`a40e324b17b6235389c6e2aa4297f1ed02e644370787b0b048205b77a9290149`.
The accepted log hashes are `2901e35cd88e86ae098d80cfde057d8c634f1a95e17c1e9f4e3f02e7623ccfd5`,
`1b76cecc92806186697176dff871438007cedbf363e65d10d35b586b80ce0d50`, and
`b8415cc800cc1fb5c57a2ad82410e09f9dea6b741183f72454d2b3151ed69f40`.
The final-source DLL hash is
`2c457246f7c0607aa42121b9edb82a4c1a04e1ebe3bba085afb9f34b6735fcc5`; the
package is `444399` bytes with SHA-256
`84f58a854582479c0f416d3251574f52819fb608acc0e05fe51eff7878abccf7`.
This confirms reproducible through-path output for the declared corpus only.
A private clean-room comparison of the three final summaries fits all
`216/216` observed matrix lanes (six inputs × 12 lanes × three processes).
The conventional diagonal-order candidate misses 9 lanes and the
normalize-first candidate misses 96; nonzero W/padded lanes are present in the
observed complete columns. This is **Confirmed** only as a bounded fit to the
through-path output. It is an **Inference**, not attribution to RVA `0xA89B70`:
helper register ownership, subterm/association choices, branch behavior, and
the general quaternion domain remain **Unknown**. No candidate implementation
is retained or wired into production. A direct helper ABI probe remains the
smallest next experiment, but only a restorable fail-closed observer is
allowed.
See ADR-0047 and the schema-18 experiment entry.

## F-135 - SetRotation quaternion helper has one exact leaf range

**Status:** Exact-three loaded-code identity and control flow are **Confirmed
for Skyrim 1.6.1170 and the pine04 unattached capsule**; helper ABI and
quaternion arithmetic remain **Unknown**.

Schema 17 requires the direct call instruction at RVA `0xBE65FE` in the exact
SetRotation implementation `[0xBE65D0,0xBE665B)` to resolve to pinned target
RVA `0xA89B70`. Windows unwind metadata resolves that target to the unique
executable/readable range `[0xA89B70,0xA89C07)` (151 bytes), SHA-256
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`.
Reachable Zydis analysis is complete and reports no direct calls or external
tail jumps, so the bounded helper closure has one member: `0xA89B70`.

Three fresh isolated processes agree on semantic digest
`15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
normalized-summary SHA-256
`3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a` using
DLL SHA-256
`586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`.
The final package SHA-256 is
`94551119bfaab5c487951b4d3598490781aabf5ebb5e078603595a82ae0d28ac`.
A ready pine05 control run contains no helper identity/range fields.

This proves identity and control flow only. It does not prove the helper's
ABI, SIMD association, register ownership, quaternion normalization, output
matrix layout, or behavior for other branches/inputs. No standalone
implementation, collision provider, generator, or CGID path is wired. See
ADR-0046.

## F-133 - Native SetRotation reproduces pine04 motion residuals

**Status:** Exact-three bounded mutation output is **Confirmed for one
unattached capsule on the controlled host**; general quaternion-to-matrix
arithmetic remains **Unknown**.

Schema 15 forces exact identity through the executable target in pinned
`hkpMotion` vtable slot `0x0D`, then reapplies the original captured pine04
quaternion. Three fresh processes agree on semantic digest
`4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
and normalized-summary SHA-256
`70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
The body remains unattached; translation and capsule identity remain unchanged.

The identity intermediate is exact. Reapplying
`[0x3EFFEE83,0xBEFFDDB4,0x3F001030,0x3F0009B1]` restores both swept
quaternions and all nine original motion-column bits exactly, including the
three pine04 diagonals that a straightforward scalar binary32 expression
misses. The loaded matrix is therefore reproducible from the same quaternion
through native `SetRotation`, not an independent loader-only matrix.

A reciprocal-based trace expression matches all captured matrix-to-quaternion
bits across identity, positive-Z quarter turn, pine04, pine05, and pond fish,
but the exact native quaternion-to-matrix SIMD/association sequence is still
unresolved. No general offline conversion or production path is promoted.
Other branches, nested owner composition, reference/CELL transforms,
attachment, filters/materials, broadphase, ordering, scene membership, and
NGIO equivalence remain **Unknown**. See ADR-0044.

## F-132 - Exact quarter turn exposes native conversion residuals

**Status:** Exact-three controlled native output and standalone candidate
agreement are **Confirmed for one nonidentity owner matrix on the controlled
host**; general matrix conversion remains **Unknown**.

A private stock-derived pine05 input changes only its owner Ni rotation to the
exact row-major positive-Z quarter turn
`[0,0xBF800000,0,0x3F800000,0,0,0,0,0x3F800000]`. Runtime owner local/world
rotation preserves those bits. Three fresh isolated processes agree on
semantic digest
`23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
and normalized-summary SHA-256
`1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.

Both native swept quaternions are
`[0,0,0x3F3504F3,0x3F3504F3]`. Native motion columns are
`[0x33800000,0x3F7FFFFF,0,0xBF7FFFFF,0x33800000,0,0,0,0x3F800000]`,
not the exact transpose/copy of the signed-permutation owner matrix. This
disproves direct matrix copying and confirms the exact output only for this
input; it does not establish which internal quaternion normalization or
matrix-construction operations Skyrim uses.

The isolated placement contract now maps exact identity and this exact
quarter turn to their separately captured native outputs while preserving
serialized rigid translation and local capsule fields. Negative-Z quarter
turns, every other signed permutation, arbitrary finite matrices, nested owner
composition, reference/CELL transforms, attachment, filters/materials,
broadphase, ordering, scene membership, and NGIO equivalence remain explicitly
unsupported or **Unknown**. See ADR-0043.

## F-131 - Controlled mutation selects owner rotation, not rigid quaternion

**Status:** Complementary controlled-asset exact-three native output is
**Confirmed for one stock-derived capsule on the controlled host**; general
owner-path conversion and composition arithmetic remain **Unknown**.

A private copy of the exact pine05 input was modified in two independent ways.
The source asset and both derivatives remain ignored. In the first condition,
only the serialized `bhkRigidBody` quaternion changed from
`[0x3EFFCCF3,0xBEFFCE69,0x3F0018C5,0x3F00197E]` to exact identity
`[0,0,0,0x3F800000]`; the Ni owner rotation was unchanged. Three fresh
isolated processes reproduced the unmodified native result exactly: semantic
digest
`959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
and normalized-summary SHA-256
`a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
Both native quaternions, the motion matrix, AABBs, capsule fields, and nine
local rays are bit-for-bit unchanged.

In the complementary condition, only the serialized owner Ni rotation
`[0,0xBF800000,0xB7BAC000,0x3AC92F00,0x37BA8000,0xBF7FFFEC,
0x3F7FFFEC,0x33000000,0x3AC92E00]` changed to exact identity while the
original rotated rigid quaternion remained.
Three fresh processes agree on semantic digest
`bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
and normalized-summary SHA-256
`c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
Runtime owner local/world rotation, both native quaternions, and native motion
rotation all become exact identity. The motion AABB becomes the already
confirmed identity AABB, while local capsule fields and rays remain unchanged.

Together the conditions select the runtime owner transform as the causal
rotation source and disprove serialized rigid quaternion as that source for
the bounded fixture. Combined with F-130, capsule motion uses a mixed source:
owner rotation and serialized rigid translation. The isolated placement
candidate initially accepted exact identity owner-world rotation, copied
serialized rigid translation, omitted rigid quaternion as a placement input,
and otherwise failed closed. F-132 later adds one exact nonidentity lookup
without generalizing the conversion. Other nonidentity owner conversions,
nested owner composition, reference/CELL transforms, attachment,
filters/materials, broadphase, ordering, scene membership, and NGIO
equivalence remain **Unknown**. See ADR-0042.

## F-130 - One-ULP discriminator selects serialized rigid translation

**Status:** Exact three-run native output and standalone candidate agreement
are **Confirmed for one source-distinguishing stock capsule on the controlled
host**; general rotation, composition, and query equivalence remain
**Unknown**.

A bounded full-path catalog comparison ranked stock capsule assets by the
difference between serialized rigid placement and composed owner placement.
One schema-13 preflight reached the strongest Demand-surviving candidate but
was rejected before its ray classes were named and remains non-evidence.
Schema 14 explicitly binds hit bits `[1,0,1,1,0,0,0,0,0]` and hit types
`[body,none,body,body,none,none,none,none,none]`. Three fresh isolated
processes agree on semantic digest
`b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
and normalized-summary SHA-256
`25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.

Native motion translation
`[0x00000000,0x40AEA6A1,0x3F666DC5]` equals serialized rigid translation
directly. Runtime owner-world Y `0x43BF0023` multiplied once in binary32 by
captured world scale `0x3C6A161E` yields `0x40AEA6A0`, one ULP below both the
serialized and native value. This disproves general component-wise binary32
owner-times-captured-scale translation while selecting direct serialized copy
for the bounded corpus. Owner-world Z multiplication remains equal and does
not independently distinguish the candidates.

The fixture's owner rotation is exact identity; its zero-XYZ serialized
quaternion with W `0x3F7FFFFF` accompanies exact identity motion rotation.
F-131 later selects owner rotation causally. The isolated mixed-source
placement candidate matches this fixture's local fields, translation, and
rotation; the x86 SSE ray candidate matches all nine exact local results,
expanding controlled coverage to 36 outcomes. Both remain disconnected from
provider and generation paths. General nonidentity owner conversion,
rotated/scaled bodies, parent/owner/reference/CELL composition,
attachment, filters/materials, broadphase, ordering, scene membership,
processor-independent normals, and NGIO equivalence remain **Unknown**. See
ADR-0041.

## F-129 - Native quaternions narrow arithmetic but preserve source ambiguity

**Status:** Direct swept-quaternion capture and exact-three agreement are
**Confirmed for four stock/DLC capsule fixtures on the controlled host**;
general loader arithmetic and transform-source causality remain **Unknown**.

Schema 12 adds bounded direct reads of both declared
`hkSweptTransform::rotation0` and `rotation1` values after the existing exact
unattached rigid-body identity. Three fresh processes each for pine05, pine04,
and the translated DLC1 branch agree exactly; quaternion0 equals quaternion1
within every fixture. The translated serialized W `0x3F7FFFFF` becomes native
`0x3F800000`. The nontrivial pine serialized/native pairs differ by one to
three ULP per component, establishing a missing conversion intermediate rather
than direct bit copying.

A catalog search selected a stronger multi-node stock capsule. One schema-12
preflight was rejected as non-evidence before its result classes were known.
Schema 13 then binds that fixture's exact classes and three fresh processes
agree on semantic digest
`1dcae327f91bb601df229eac67e1997b555787bf02b8ac67c39098a09959bf5c`
and normalized-summary SHA-256
`65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.
Its serialized rigid quaternion
`[0x3EFFFFFF,0xBEFFFFFF,0xBEFFFFFF,0x3EFFFFFF]` becomes identical native
quaternions
`[0x3F000000,0xBF000000,0xBF000000,0x3F000000]`. The native motion matrix is
exactly the standard signed-half result.

This fixture still does not select a causal source. Its composed runtime owner-
world rotation, transposed from the declared Ni row layout into Havok columns,
equals the native motion matrix exactly. Its serialized rigid translation
equals native motion translation directly, while owner-world translation
multiplied component-wise by captured world scale yields the same bits. Thus
serialized-rigid and composed-owner predictions remain observationally
equivalent. A straightforward binary32 quaternion matrix comparator matches
all nine components for pine05, the translated fixture, and pond fish, but only
six of nine for pine04; no general arithmetic candidate is promoted. ADR-0040
records this historical ambiguity; F-130 and ADR-0041 later resolve only the
bounded translation source.

## F-128 - Serialized rigid transform resolves translated capsule placement

**Status:** Exact three-run native output and standalone candidate agreement
are **Confirmed for one zero-XYZ rigid quaternion and translated stock capsule
on the controlled x86-64 host**; general placement and query equivalence remain
**Unknown**.

A five-master stock catalog found 252 capsule owners, including six assets with
nonzero serialized owner translation and none with non-unit owner scale.
Schema 11 names the two existing pine fixtures plus one DLC1 fallen-branch
fixture explicitly. An unknown capsule path or fixture/result mismatch fails
closed. Three fresh translated-fixture processes agree on semantic digest
`8f1754b708ce5fb929eac009f73172443140e74c90ed22649c955cb37cfc166b`
and normalized-summary SHA-256
`d0f6bdd805c14129f80f1d14e98b2e62609a8575799e0cc74dd72ece96622600`.

Private manifest schema 3 exposes the serialized rigid translation/quaternion
bits already retained by the parser. A fresh five-master run validated 4,832
binding-level primitive transform rows with zero malformed arrays. The
translated fixture's serialized rigid translation is
`[0xBF60120A,0xBFAC6E16,0x3F4E695C]`, exactly equal to native motion
translation. Its serialized quaternion has zero XYZ and W `0x3F7FFFFF`; native
motion rotation is exact identity. Serialized capsule radius/endpoint bits also
equal the native local capsule fields.

Owner translation times captured world scale numerically yields the same
translation bits, but direct serialized-rigid equality means that correlation
does not establish a loader conversion from owner transform. The local-ray
result classes differ from the pine fixtures, but the isolated SSE candidate
matches all nine exact
fractions, normals, types, and sentinels, bringing controlled exact coverage to
27 outcomes.

The corrected standalone placement candidate copies serialized rigid
translation and deliberately accepts only a zero-XYZ, positive-W quaternion,
which produces identity rotation in the exact fixture. It and the ray
candidate remain isolated from all generation paths. No conclusion is promoted
for general quaternion conversion, owner/parent/reference composition,
filters, materials, body attachment, broadphase,
multiple-body ordering, scene membership, processor-independent normals, or
NGIO collision equivalence. Schema 13 later establishes that direct rigid and
composed owner placement remain observationally equivalent; see F-129 and
ADR-0040.

## F-127 - Nine-ray corpus distinguishes cap/body and fraction boundaries

**Status:** Exact repeat output and candidate agreement are **Confirmed for 18
fixture/ray comparisons on the controlled x86-64 host**; general native query
equivalence remains **Unknown**.

Schema 10 expands each fixture with reverse cap A, inside-start, oblique body,
near-axis, clipped-fraction, and shortened-end cases. Three fresh processes
per fixture agree exactly. Both return hit bits `[1,0,1,1,0,1,1,0,0]`; the
near-axis hit is body for pine05 and cap A for pine04. A body ray initialized
with maximum fraction `0.25f` returns miss and preserves that fraction, its NaN
normal, invalid type/key sentinels, and zero hierarchy index.

The isolated x86 SSE candidate matches all returned fractions, normals, hit
types, and sentinels bit-for-bit on this host. The conventional analytic model
still matches classes but reaches 169,739 ULP error on pine05's near-axis hit,
showing why it cannot substitute for native arithmetic. This larger corpus
still does not cover a constructed tangent, the exact parallel threshold,
degenerate inputs, arbitrary shapes/rays, CPU-independent normal arithmetic,
or any attached scene. No compiler path is promoted. See ADR-0037.

## F-126 - Native capsule-ray transcription matches the bounded oracle corpus

**Status:** Bit-exact body/miss/cap results are **Confirmed for six schema-9
comparisons on the controlled x86-64 host**; general and CPU-independent native
equivalence remains **Unknown**.

A bounded semantic audit of the complete captured main range and its reached
helpers resolved the operation association and branch structure that the
conventional analytic comparator lacked. The clean-room standalone candidate
uses the observed closest-segment and closest-line paths, strict body/cap
tests, scalar square root, cap-sphere path, and x86 reciprocal-square-root
estimate plus one Newton refinement. It matches both fixtures' exact hit
classes, fractions, finite normals, and miss sentinels, eliminating the former
274-ULP maximum discrepancy within that corpus.

The contract reports hardware reciprocal-square-root use and is isolated from
all production collision and generation paths. X86 `RSQRTSS` is an approximate
processor operation, and the corpus does not yet cover tangency, parallel or
zero-length inputs, surface starts, clipped fractions, arbitrary capsules, or
scene behavior. The result therefore does not promote the candidate into the
catalog, BVH/provider, CLI, or CGID generator. See ADR-0036 and the loader-
conversion experiment.

## F-125 - Local capsule rays expose exact outputs and a hidden-return ABI

**Status:** Exact local `CastRayImpl` inputs, outputs, and the Skyrim calling
boundary are **Confirmed for two stock capsules and three fixed rays**; an
offline native-equivalent algorithm and all attached-scene behavior remain
**Unknown**.

The complete upstream input layout plus the pinned output layouts authorize
constructing the local ray records. A private complete loaded-function-range
audit shows that Skyrim returns `hkBool` through a one-byte hidden buffer in
RDX, not as the ordinary C++ `bool` declared by the pinned wrapper. Schema 9
therefore uses an explicit ABI shim and rejects a return value outside zero or
one. It records only the audited range metadata and SHA-256; no native code
bytes are retained.

Across both pine fixtures, three repeated fixed rays yield body hit, miss, and
cap-1 hit in that order. Fractions and normals repeat bit-for-bit per fixture;
the miss preserves fraction one, NaN normal, invalid extra info, invalid shape
and hierarchy keys, and hierarchy index zero. Shape identity/fields and the
unattached body relationship remain unchanged after the calls.

A clean-room conventional binary32 analytic capsule comparator reproduces the
three hit classes but not all exact fractions: the maximum observed difference
is 274 ULP. That comparator remains explicitly project-labelled evidence, not
compiler behavior. The result closes the first local native query boundary; it
does not authorize a collision-asset catalog to claim native-exact fractions or
normals, nor does it establish transforms, filters, attachment, broadphase,
multiple-hit ordering, or NGIO scene equivalence.

## F-124 - A distinguishing transform selects one separate-add capsule tree

**Status:** One binary32 association is **Confirmed within the explicitly
bounded separate-rounded-multiply/add family for two stock fixtures**; fused
arithmetic and all collision-query semantics remain **Unknown**.

Schema 8 supplies an exact project-owned orthonormal transform with nonzero
translation to the already authorized const capsule AABB virtual. It neither
mutates nor attaches the body. Two capsule fixtures each agree across three
fresh processes. A clean-room classifier enumerates all 15 commutative
addition trees over the translation and three separately rounded products.
Pine05 admits two candidates and pine04 five; their intersection contains only
`(translation + product2) + (product0 + product1)`.

This removes the schema-7 addition-order ambiguity inside that stated
candidate family. It does not prove that Skyrim's implementation uses separate
multiply and add instructions rather than a fused operation whose selected
outputs coincide. Nor does an AABB call establish ray/overlap behavior,
attachment, filtering, body/world membership, world-scale application,
reference composition, returned fractions/normals, or hit ordering. The
pinned headers still provide no complete local CastRay input/output layout, so
invoking that ABI without new evidence would be an unlabeled guess.

## F-123 - Native capsule AABBs match bounded endpoint/radius arithmetic

**Status:** Exact zero-tolerance identity and rigid-motion AABB results are
**Confirmed for two stock fixtures**; native accumulation association and all
scene/query semantics remain **Unknown**.

After exact capsule and rigid-motion identity, schema 7 calls the capsule's
native const `GetAabbImpl` with an explicit identity transform and with the
captured unattached body transform. Three processes for each of two different
pine capsules agree exactly. In both cases, identity bounds equal endpoint
component min/max expanded by radius in binary32. Motion bounds equal the
explicit `project_f32_v1` comparator: captured Havok columns transform both
endpoints with per-operation binary32 barriers, then radius expands the
component bounds. All 24 min/max components match exact bits.

The two fixtures distinguish endpoints and rotations but do not distinguish
every possible addition order inside the native endpoint transform. The result
therefore authorizes an explicitly project-labelled capsule AABB comparator,
not a claim that its intermediate association is Skyrim's general algorithm.
It also does not authorize game-space scaling, reference placement, native
membership, filtering, ray/phantom contact, or result ordering.

## F-122 - Runtime owner bits survive loading, but Havok rotation is converted

**Status:** Exact owner and rigid-motion field capture plus two stock outcomes
are **Confirmed**; the conversion algorithm and world placement remain
**Unknown**.

Schema 6 retains both runtime `NiAVObject` local/world transforms and the
unattached `hkpRigidBody` motion transform after exact owner/body identity.
Only declared 3-by-3/XYZ lanes are included. Null `NiNode` child slots are
absent graph edges rather than truncated objects.

Three fresh demands of `treepineforest05.nif` agree exactly. Its serialized
owner rotation, zero translation, and unit scale bits equal runtime Ni local
and world bits. Its native capsule fields also exactly repeat the serialized
mapping from F-121. The native Havok rotation contains the corresponding Ni
world columns with observed component differences no larger than `2^-22`;
this is not bit-exact conversion evidence and no rounding algorithm is inferred.

The preferred `treeaspen01.nif` fixture has a richer serialized owner transform,
but three final demands agree that its returned graph contains no collision
owner. This negative result prevents using serialized availability as evidence
of runtime collision membership. Exact offline capsule placement therefore
remains blocked on a demanded fixture with nonzero translation/scale and on the
conversion/query experiments recorded in UNKNOWNS.

## F-121 - Direct capsule loader fields preserve serialized bits

**Status:** Exact identity and one stock loader field mapping are
**Confirmed**; placement, attachment, and query semantics remain **Unknown**.

The schema-5 probe accepts a direct primitive root only after its vtable matches
the pinned AE `hkpCapsuleShape` identity (Address Library ID 227306), its full
0x50-byte declared object is readable, and bounded MSVC RTTI confirms the class
chain. It retains radius, both four-lane vertices, and both Skyrim world-scale
globals only as fixed-width float bits. No world attachment or physics query is
performed.

Three fresh isolated demands of the selected stock identity-owner capsule agree
exactly. Serialized radius and endpoint XYZ bits equal native radius and vertex
XYZ bits; each native W lane equals the same radius. The world-scale globals are
exactly 0.0142875f and 69.991249f in the observed runtime. This closes direct
loader field copying for that fixture but does not prove which scale/owner/
reference composition produces world query coordinates.

The accompanying stock first-failure classifier identifies 2,813 primitive-
ready owner-unavailable cells, including 1,842 whose first failing reference is
a capsule. Capsule is therefore the next evidence-supported offline shape
slice. It must remain explicitly non-native until owner placement and query
semantics are established.

## F-120 - Bounded direct-CELL slices reach the normalized scene provider

**Status:** Per-cell project assembly and stock census are **Confirmed**;
native scene completeness and collision equivalence remain **Unknown**.

Reference placement now assigns each winning REFR a stable nonzero project body
ID (`winning-record-id-plus-one-v1`) and preserves the owner triangle ordinal.
Owner attachment retains the exact serialized rigid-body layer byte. A bounded
one-CELL builder validates all snapshot/content relations, requires every
eligible direct reference to be owner-ready, places and sorts bodies/triangles,
and publishes no partial geometry on failure. Synthetic two-reference output
constructs one normalized BVH provider scene with distinct body keys.

The explicit diagnostic demand mode can decode geometry whose only physical
blocker is unresolved native RNAM merge, without clearing that blocker,
changing `blockedCell` membership, or affecting default demand. Every successful
slice sets `nativeSceneComplete=false`.

The controlled stock census assembles 1,336 candidate-bearing exterior slices,
2,866 bodies, and 1,859,729 transformed triangles. One excluded-only slice also
builds. All 1,337 retain native merge unknown; zero are native-complete. The
remaining first-failure cells classify as 1,266 physical-blocked, 236 asset-
unavailable, 4,966 owner-unavailable, 38 unsupported identities, and one
resource-limit. This closes the bounded per-cell assembly prerequisite but not
the evidence required to use those slices as exact generation collision.
