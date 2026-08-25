# Research log

## 2026-08-25 - SetRotation helper static ABI promotion audit

**Confirmed:** the initial audit's normalized evidence pins the SetRotation
direct call at `0xBE65FE`, helper RVA `0xA89B70`, and reachable range
`[0xA89B70,0xA89C07)` for the pinned Skyrim AE 1.6.1170 / pine04 evidence.
Review then inspected three existing ignored in-process windows. Their bounded
parser verifies the first 151 helper bytes against
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885` and the
139-byte implementation at target-window `+0x20` against
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` in all
available records. Decoding covers all bytes: 40 helper instructions and 37
implementation instructions, with the expected call/post boundaries.

**Confirmed conclusion:** the private windows establish path-local helper
workspace/source/result-column ownership and the normalized operation sequence
for this image, correcting the initial incomplete inventory. They do not
establish a generalized external ABI. No new runtime was run and no arithmetic
implementation or production path was added.

**Unknown/blocker:** helper RIP-relative constants at `0x193B300`, `0x193AF40`,
and `0x193B310` have no authenticated data windows in the inspected logs.
Their values/associations, external entry ownership, and MXCSR/FTZ/DAZ/
rounding/exception/safe-domain preconditions remain unresolved. ADR-0048
promotion is refused. The smallest next step is same-image authenticated
read-only capture of those constants plus state/entry evidence; no runtime run
was required or performed here.

## 2026-08-25 - In-memory collision logical-CGID assembly preflight

**Confirmed:** the new opt-in collision CGID assembly mode is subordinate to
the explicit legacy-ray placement mode and cannot be combined with generation,
publication, replacement/resume, or output-path policy flags. It reruns one
cell's collision-aware placement while its owned normalized provider remains
alive, checks the planned counters and accepted-instance delta, then uses the
existing geometry catalog, logical assembler, encoder, strict decoder,
measurement, and byte-exact re-encode paths entirely in memory.

**Confirmed synthetic result:** the project-authored fixture produced one
grass type, three patches, 125 accepted instances, and 4,148 measured/encoded
bytes. Strict validation and round-trip passed, with encoded-byte SHA-256
8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
Two runs matched after normalizing only elapsed time. The empty fixture
produced a four-byte canonical zero-type document, but the event explicitly
sets native_empty_policy_established=false. Missing geometry and the bounded
4097-reference operational case return nonzero and omit completion; no
CGID/private/output/staging artifact is created.

**Unknown:** the encoded bytes and digest are project-only deterministic
diagnostic evidence. They do not establish native cache compatibility, native
empty-cell publication, collision equivalence, or permission to publish
collision-modified CGIDs. No runtime/game process was used.

**Confirmed repair:** assembly-mode geometry requests now include only
collision-ray-ready cells. The project-owned integration test removes both
the collision mesh and grass mesh from a semantic blocked cell; it exits
successfully as blocked/not-run, emits no grass-geometry event, and creates no
output. This prevents semantic non-readiness from being misreported as a
geometry operational failure.

## 2026-08-25 - Project-normalized legacy-ray placement checkpoint

**Confirmed:** the new opt-in `--collision-ray-placement-preflight` parser
requires `--collision-scene-preflight` plus explicit finite depth, positive
height, and nonzero layer-mask inputs. The production cell bridge retains the
terrain-only baseline and invokes `CompileBaseLandCell` with
`GrassSceneQueryPolicy::requireQuery` over the same ready owned provider and
cell identity. It reports separate tested-candidate and scene-query counts,
accepted-unchanged queries, accepted instances, rejected/relocated/
unsupported/error outcomes, and the accepted-instance delta. Semantic
provider non-readiness is blocked; operational scene/reference/query failures
are failed and return nonzero without a completion event.

**Confirmed synthetic result:** the project-owned scanned plugin plus
in-memory NIF fixture produced 256 baseline accepted instances and, with
depth `5`, height `7.5`, and mask `18446744073709551615`, 256 scene queries,
125 accepted-unchanged query outcomes, 125 final accepted instances, and 131
rejected candidates. The per-cell and summary events also bind the 256-instance
baseline and signed delta over ready cells. Two CLI runs
matched after normalizing only elapsed time and created no CGID/private output.

**Confirmed source context, not equivalence:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` shows serialized ray height/depth
and collision-layer settings at `src/Config.cpp:142-156`, masks and body/base
filtering at `src/RaycastHelper.cpp:49-95`, and CELL-world ray construction
at `src/RaycastHelper.cpp:521-620` and `169-214`. The project uses only an
explicit normalized legacy-ray policy over its own provider; these lines do
not establish native scene membership, settings defaults, Havok behavior, or
NGIO equivalence. No runtime/game process was used.

## 2026-08-25 - Owned normalized collision provider bridge

**Confirmed:** every ready real compile-plan collision cell now passes through
one factory-only, move-only owned snapshot. It owns the transformed direct
slice and a normalized provider built from the same scene definition. The
provider build is transactional and checks readiness, exactly one matching
FormKey/coordinate identity, body and triangle counts, and the configured
bounded query workspace. Failed provider construction produces no usable
snapshot and is classified as invalid, resource, or allocation failure.

**Confirmed:** the project-owned synthetic path reaches `CheckScene` and a
deterministic `QueryRay` hit, with stable body/triangle association and a
known-empty scene returning no-hit. The compatibility counter API projects the
same owned construction path. CLI events now expose
`project-normalized-direct-slice-provider`, provider readiness, one-scene
evidence, and the configured workspace; no CGID/private output is created.

**Boundary:** the provider is a project-normalized, ray-only diagnostic seam.
It does not establish native scene membership, RNAM merge, Havok/MOPP or
primitive/filter/neighborhood semantics, collector ordering, query
equivalence, or collision-filtered CGID readiness. No runtime/game execution
was used.

## 2026-08-24 - Current-schema Fixture A fail-closed live checkpoint and artifact gate

**Confirmed:** the bounded attempt sequence comprised two actual launches and
two prelaunch failures: `live01` was an actual stale-schema launch rejected by
current validation; `live02` and `live03` failed before live runtime evidence
was produced, and their exact causes are not retained in durable artifacts;
`live04` was the only current-schema launch. It reached the native admission
gate; its schema-3 admission was accepted by the independent validator with
the exact eight-plugin order, three Fixture A cells,
`main-module-selected-proton-mapped-image-attested`, and
`native_mapped_image_status=0x00000000`. No Fixture B attempt occurred.

**Confirmed blocker:** the dedicated census refused with
`status=refused-empty-argument` and
`empty_argument_classification=suffix-empty`. Consequently no release ACK,
native graph/process-memory read, or Fixture B attempt occurred. This is a
fail-closed structural launch-identity result, not evidence of WRLD/RNAM merge,
attachment, filtering, ordering, or generation. The fresh ignored capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04` and its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`.

**Confirmed repair:** the initial attempt exposed that the default ignored
`build/GrassOracle.dll` was a stale schema-2/path-only binary. The runner now
uses the canonical Windows Release DLL only after a held `O_NOFOLLOW` descriptor
streams and rechecks the reviewed SHA-256
`b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c` before any
scope, capture, or runtime setup. A source override requires an explicit
reviewed lowercase SHA-256. Required schema-3 markers remain compatibility /
stale-build diagnostics, never identity proof; staged-copy/native checks and
the pathname-to-exec TOCTOU residual remain. The final fresh runtime root is
retained as bounded failure evidence; the exact project unit and checked
process-name inventory are empty after cleanup. No unrelated process state or
modlist was inspected.

**Confirmed hardening:** the reviewed plugin digest remains the sole authority
through later source rechecks, direct staged-overlay hashing, the
`GRASS_ORACLE_PLUGIN_SHA256` override forwarding is solely for repeated host
attestation; native code does not consume it as self-module identity. The
staged overlay is rechecked against the reviewed digest immediately before
each bounded Proton-use boundary and actual gamescope launch. A replacement
after initial attestation and during staging is detected by the source/overlay
checks and refuses before Proton/Skyrim launch. This does not claim an atomic
or immutable source-to-staging copy; pathname-to-exec and concurrent-write
residuals remain explicit.

## 2026-08-24 - Collision preflight snapshot and CLI outcome repair

**Confirmed:** the successful `ScanPluginSnapshot` factory now owns each
plugin's moved bytes, scanned `PluginIndex`, decoded header, and private
lowercase SHA-256 behind const-only accessors. Failed scan or header decode
returns no snapshot. `BuildCollisionScenePreflight` accepts only ordered
snapshot references and derives all headers, resolver, and winners internally,
removing the prior independently supplied byte/index/winner/resolver boundary.

**Confirmed:** collision preflight emits ordered `asset-source` events for
every consumed source. Semantic missing/incomplete/unsupported cell results
complete as non-ready diagnostics. Invalid-input, resource-limit, and
allocation outcomes instead produce failed summary/final outcome records,
omit the collision completion event, and return a nonzero CLI status.

**Confirmed:** the project-owned grouped-plugin/NIF fixture reaches a ready
direct slice through the actual compile-plan event stream, with mapped
FormKey/coordinates, normalized counters, retained-byte evidence, and
`native_scene_complete=false`. The CTest driver repeats the CLI and compares
all output after normalizing only elapsed time; it also exercises a bounded
4097-reference resource failure and recursively verifies no CGID/private
output. Fresh offline and offline-lz4 matrices passed 32/32 with four-job
parallelism, the integration passed twice consecutively, and full Python
discovery passed 349 tests with one opt-in skip. No proprietary, game,
runtime, or private input was used.

**Confirmed:** same-length payload mutation cannot affect an existing snapshot;
a new mutated snapshot has independent bytes/index/digest, and snapshot pointer
ordering is the sole supported load-order input. Existing lower-level manual
`PluginIndex` consumers remain unchanged and are outside this opaque boundary.

## 2026-08-24 - Compile-plan collision-scene preflight bridge

**Confirmed:** `offline_compile_plan --collision-scene-preflight` is an
explicit diagnostic mode. It requires at least one explicit asset source,
implies base-LAND planning, rejects `--generate-grass`, replacement/resume,
and empty-CGID publication policy flags, and does not create cache or private
manifest output.

**Confirmed:** the mode builds one reusable preflight context from the exact
compile-plan plugin bytes, ordered indexes, winning records, and resolver. It
joins the existing physical-reference index, collision asset selector/catalog,
authoring inventory, and owner attachment index once. A per-job lookup uses
the same worldspace/CELL FormKeys and coordinates as the compile job, then
calls the existing transactional direct-cell builder on demand. Transformed
world-space triangles are not retained across cell calls.

**Confirmed:** the event stream exposes a mode label, prerequisite counts,
per-cell status/error/reference status/counters/blocker mask/triangle/body
counts, and a deterministic summary. Ready output is explicitly
`project-normalized-direct-slice` with `native_scene_complete=false`. Missing
physical cells, physical/asset/owner unavailability, unsupported identity or
layer, resource, and allocation results remain non-ready evidence; no status
clears RNAM/large-reference, membership, shape, filter, neighborhood, MOPP,
primitive, or query-equivalence blockers.

**Confirmed:** synthetic empty-snapshot and mismatched-resolver tests cover
the reusable seam; existing direct-CELL tests retain ready, excluded-only,
physical, asset, owner, identity, layer, and resource classifications. This
is a static/offline integration checkpoint, not authorization to publish
collision-modified CGIDs or claim native collision completeness. See
[ADR-0066](decisions/0066-compile-plan-collision-scene-preflight.md) and
[the experiment](experiments/compile-plan-collision-scene-preflight.md).

This historical 2026-08-24 result is superseded/extended by current F-179,
which adds the owned normalized provider without changing the native-boundary
claims.

## 2026-08-24 - Static mapped-image/profile race hardening

**Confirmed:** native success now requires a complete bounded SHA-256
revalidation from the same held file handle after the mapped comparison,
including identity, final path, and expected size. `FILE_SHARE_WRITE` remains
because selected-Proton image reopen compatibility is not independently
proven without it; the residual concurrent-write window is explicitly not
claimed atomic.

**Confirmed:** the selected-Proton wrapper opens all five profile inputs with
`O_NOFOLLOW`, applies 512 MiB per-input and 1 GiB aggregate caps, streams
hashes from held descriptors, rechecks device/inode/mode/size and pathname
identity, and retains descriptors through each wrapped Proton exec. It
re-attests immediately before each Proton use. The final pathname-based exec
has a residual TOCTOU window and is not immutable loaded-runtime provenance.

**Confirmed:** root-trigger metadata now requires exact profile identifier and
digest environment fields, with adversarial missing/wrong-field refusal
coverage. Microsoft API/PE evidence is pinned to immutable
`MicrosoftDocs/sdk-api` commit `4502fff176b3b56beddb6a63c9f980377b11ba9b` and
`MicrosoftDocs/win32` commit `47e64c189dcb1c1a42c221380ccf0ec81cc82d4b`, with
file/line locations in `docs/SOURCES.md`. No live execution occurred.

## 2026-08-24 - Static selected-Proton schema-3 mapped-image contract

**Confirmed:** the current native gate retains exact reported-path/current-file
identity, size, path, and CNG hash checks, then separately requires a `MEM_IMAGE`
main-module mapping, bounded `GetMappedFileNameW` path evidence, and exact
`0x00000000` from dynamically resolved `NtAreMappedFilesTheSame` when comparing
the loaded module with a read-only `SEC_IMAGE` view from the held file handle.
Missing export, map/view failure, changed identity/path/size/hash, unexpected
status, or cleanup failure refuses.

**Confirmed:** schema 3 is now required for admission, refusal,
rendezvous, release ACK, root-trigger, runner extraction, and census. The
success relation, profile identifier/digest, and mapped-image status are
cross-bound across every listed record. Schema 1/2 and false-success records
are rejected; failure records cannot carry the success relation.

**Confirmed:** before any launch the host independently verifies the exact
canonical non-symlink regular Proton script, wineserver, wine64,
x86_64-unix `ntdll.so`, and x86_64-windows `ntdll.dll` hashes. No global raw
argv scan is used. This milestone had no live execution. The existing private
synthetic artifact predates the hardening; its exact observations/hashes remain
bounded evidence, but final-run containment is not inferred retroactively.
Focused large-reference/profile tests passed 130/130 and full Python discovery
passed 349 tests with one opt-in skip. Offline/offline-lz4 CTest passed 30/30 each;
the pinned Debug/Release plugin builds completed with four-job limits and
each validation tree's six applicable Python CTests passed 6/6. No PE was
launched. See [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md)
and the reproducible hashes in `docs/build-report.md`.

## 2026-08-24 - Post-run validator and runner hardening

**Confirmed:** the private mapped-image artifact now has one strict pair
validator that holds `MappedImageIdentity.json` and its sibling
`MappedImageIdentity.json.sha256`, checks canonical non-symlink 0600 regular
files, exact lowercase one-line digest framing, bounded sizes, and final
device/inode/size/mode namespace rechecks for both descriptors. Observation
hashes and sizes cross-bind independently to the Fixture A/B records.

**Confirmed:** the runner no longer scans global `/proc` process argv or other
unrelated private process state. The dedicated transient service/cgroup is the
only ownership scope. Outer raw Proton/PE arguments are rejected when they
are symlinks or noncanonical, before fresh private roots or the inner command
are created. Cleanup transitions to `runtime_root_state=removed` only after
deletion of the exact validated fresh root succeeds; deletion failure leaves
and publishes `retained` evidence and returns failure.

**Confirmed:** CNG object/hash property result sizes and the required 32-byte
SHA-256 length are checked before allocation/finalization, and `open_image`
closes all partially acquired file/mapping/view handles on post-open failure.
These are static/source-contract changes only. The existing selected-Proton
artifact predates this post-run hardening; its mapping observations and input
hashes remain bounded evidence, but final-run containment is not retroactively
claimed. See [ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md)
and [F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).

## 2026-08-24 - Synthetic mapped-image identity under selected Proton

**Confirmed:** the project-owned A/B PEs compile in pinned Windows Debug and
Release validation trees with four-job limits. Release Fixture A is 28,160
bytes (`32fef57db021da95aa9fce5822d3cdd52694bf3b19717a9f86d3333a8141afe6`)
and Release Fixture B is 27,648 bytes
(`3b9576c9fe30829818436fbbd6bf1b0d1b1d201a44b00c51d878f7111053105e`); the
embedded markers are distinct and no proprietary input is involved.

**Confirmed:** exactly one fresh selected-Proton run used unit
`ogc-mapped-image-identity-20260825T010535Z-1857376-763897.service`, a fresh
owner-only ignored prefix, and no game executable. The artifact is
`captures/private/mapped-image-identity-20260825T010535Z-1857376-763897/`;
`MappedImageIdentity.json` is 2,357 bytes, mode `0600`, and SHA-256
`fcdfb7c595d00d61d7c7567097f4ab7c1c6e62553228589d80e8d0ce071e5582`.
Validation confirms `status=confirmed-selected-proton`, `MEM_IMAGE=true`,
mapped filename available, current path/hash/marker B, retained A hash/marker
A, replacement B hash/marker B, and exact controls:
`module_vs_retained_a=0x00000000/same`,
`module_vs_replacement_b=0xc00000d4/different`, and
`retained_a_vs_replacement_b=0xc00000d4/different`.

**Confirmed:** the runner independently verified same-directory rename source
and destination hashes, source absence, destination A/B inode transition, the
fresh tagged service's collection, zero tagged survivors, and removal of only
the fresh probe-owned runtime root. The exact selected Proton input hashes are
recorded in `docs/build-report.md`; no runtime path is serialized in the
artifact.

**Confirmed validation repair:** the first post-run validator invocation
correctly rejected an internal predicate that had mislabeled the source B
inode transferred by `rename` as required to differ from the destination B
inode. The recorded source-before inode equals destination-after (the expected
rename transfer), while destination A-before differs from destination B-after.
The runner predicate and the same already-captured artifact were corrected and
revalidated offline; the Proton experiment was not retried.

After this run, the final static source additionally binds the child result's
nonce to the host invocation and adds direct inner-service cgroup identity
holding checks. (The earlier preflight wording is historical; the repaired
runner does not inspect global raw argv.) Both Debug and Release PE pairs
rebuilt successfully after that repair; the captured artifact remains
explicitly bound to the pre-repair Release PE hashes above, and no second live
run was made.

**Inference:** on this exact selected Proton 10.0 runtime, the undocumented
Wine diagnostic compares these three image mappings by the backing mapping
identity observed by the runtime. This does not establish native Windows
portability, a documented API contract, full byte equality, a Windows file
object ID, Linux image provenance, or Windows/Linux PID equivalence.

**Unknown:** behavior on any other Proton/Wine build, native Windows, other
filesystem/mount semantics, or non-PE images remains unestablished. This
diagnostic does not authorize GrassOracle schema-2 promotion or live Skyrim A/B
integration.

## 2026-08-24 - Static native main-module attestation prerequisite

**Confirmed:** the current native plugin now refuses before loaded-plugin
admission unless `GetModuleFileNameW(GetModuleHandleW(nullptr))` is complete,
the current file at that reported path is held by a bounded `CreateFileW`
handle, its final DOS path matches the runner-provided canonical staged `Z:`
path under documented case-insensitive Windows comparison, its positive size
matches the runner's decimal overlay stat, and Windows CNG SHA-256 matches the
runner's independently derived/path-rechecked lowercase digest. The handle's
volume/file-index identity and size/path are rechecked after streaming, with
all CNG/file handles closed on every path.

**Unknown:** this path/current-file check does not bind the already loaded
image's backing object or content if the reported pathname is replaced after
process load. No process-memory hash or loaded-image API claim is made.

**Historical/superseded:** the pre-schema-3 admission, refusal, root-rendezvous,
release-ACK, and root-trigger records were schema 2. Success carried only
`native_module_relation=main-module-reported-path-current-file-attested` and
`main_module_size`; no raw expected/current path, handle, file ID, argv, or
environment is serialized. Native attestation failure is an explicit
`native-module-attestation-failed` refusal and cannot reach root hold/release.

**Historical/superseded:** the held Linux census cross-bound the schema-2 rendezvous native
relation and size into `RootTriggerIdentity.json`. The trigger therefore names
the native relation truthfully while retaining
`executable_provenance=linux-image-provenance-not-established`,
`windows_linux_pid_equivalence=not-established`, and no Linux inode/file-map
claim.

**Historical/superseded future-gate wording:** Wine/Proton's exact `GetFinalPathNameByHandleW` DOS namespace and
reparse behavior for the selected environment have not been observed. The
contract accepts only a normalized drive-letter DOS path and refuses every
other namespace; the selected-Proton synthetic capability is now recorded in
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md), and the
current schema-3 contract is recorded in [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).
The static schema-3 milestone still does not authorize a live A, release, ACK,
graph read, or Fixture B.

**Confirmed (historical validator evidence retained):** current admission/refusal validators reject duplicate JSON keys
at every object level, including overwritten schema/event/identity/relation
fields and nested objects. The adversarial native source contract test records
that a reported-path replacement cannot be promoted to loaded-image identity.

**Confirmed upstream evidence:** Wine commit
`77d5ded5b0a8efdfab741856d4b51876c46ca1b8`,
`dlls/kernelbase/file.c:1818-1820`, proves only slash-to-backslash conversion
for a `\\??\\unix` path in `GetFinalPathNameByHandleW`; it is not evidence of
the selected Proton build's complete final-path or reparse semantics.

**Historical build evidence (pre-mapped-image CMake registration):** pinned image
`localhost/grass-oracle-builder:latest` (image ID
`f0aba35807e4393777aa1ecd017b3a59f011b057a4eb08963328496d280669d5`) rebuilt
the established Windows Debug and Release trees with four-job limits. The
then-current registration had ten CTests: five Python/source-contract tests
passed, while five PE tests were not executed because Wine was unavailable.
Offline and pinned-LZ4 CTest matrices each passed 30/30.

**Confirmed current CMake registration:** each Windows validation tree now
registers 11 tests: six Python contract tests, including mapped-image, plus
five native PE launcher-level tests. The applicable mapped-image Python CTest
passes 1/1 in both trees. Invoking full cross-built CTest on Linux passes all
six Python tests, while the five unrelated PE executables fail with the host
error `Exec format error` because Linux cannot execute them directly. This is a host
cross-build limitation, not a product regression; those PE runtime tests were
not run under Windows or Wine by that invocation.

**Confirmed repair validation:** focused large-reference Python tests passed
95/95 and full discovery passed 314 tests with one opt-in skip. The rebuilt
Debug/Release DLL hashes are recorded in `docs/build-report.md`; no live
runtime was launched.

## 2026-08-24 - Synthetic root-trigger identity binding

**Confirmed:** the strict empty-argument refusal now carries the identity of
the member whose first maps read contains the complete native root range. A
separate schema-2 `RootTriggerIdentity.json` is published only after a fresh
two-read byte-identical maps comparison, full held-cgroup member
UID/starttime revalidation, and final exact cgroup revalidation. Synthetic
Fixture A-shaped fixtures identify PID 200 at canonical ordinal 1 while
preserving the existing refusal and producing no release or ACK.

**Confirmed:** the root-trigger validator holds and validates both primary
artifacts and both SHA-256 sidecars as one descriptor-relative pair, cross-binds
all event/cgroup/member/cmdline structural fields, and final-rechecks every
primary and sidecar by private mode and exact device/inode/size. Structural
cmdline positions and allowlisted relation enums are accepted;
malformed/raced metadata, wrong or duplicate trigger bindings,
missing/mismatched native attestation, namespace changes, partial output, and
sensitive raw fields fail closed. The native module relation is now the exact
schema-2 attested enum; Linux executable provenance remains explicitly
`linux-image-provenance-not-established`.

**Inference:** this is the smallest safe static identity slice that can name
the root-trigger member without normalizing empty argv fields. It still does
not prove Linux image mapping, Windows/Linux PID equivalence, or executable
provenance. The earlier wording naming a synthetic PE mapped-image/path-
replacement experiment as the next gate is historical and superseded by the
completed separately authorized result in
[ADR-0064](decisions/0064-selected-proton-mapped-image-identity.md) and
[F-174](FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).
Current reported-path/current-file evidence and that diagnostic do not
authorize Fixture A or any release/ACK interpretation.

## 2026-08-24 - One controlled Fixture A structural refusal artifact

**Confirmed:** after the static/build/CTest gates, exactly one new direct-child
Fixture A invocation used the current runner:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/evidence-cmdline-shape-a-20260824T230000Z a`. It used unit
`ogc-large-ref-merge-20260824T224613Z-1735660-21274.service`, runtime root
`runtime/private/large-ref-merge-20260824T224613Z-1735668`, and returned status
3. The admission record and held schema-1 root event validated; the unchanged
census refusal remained `proc cmdline contains an empty argument`.

**Confirmed:** the current validator accepted private
`RootCmdlineShapeRefusal.json`, mode `0600`, 9,848 bytes, SHA-256
`9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`. Its
normalized schema-1 fields are diagnostic-only status
`refused-empty-argument`, Fixture A/worldspace `05000800`, cgroup device/inode
`30/168790`, and 18 canonical members. Eleven members reported empty indices
(ordinals 5, 7-16; each set is sorted/unique, bounded, and a contiguous
suffix), while seven reported none. All 18 argv0 relations were `other`; none
was `exact-staged-path` or `unavailable`. The artifact contains no raw argv bytes/text, per-argument
lengths, argument hashes, environment, comm/cwd, or path fields.

**Confirmed:** no `RootRendezvous.json`, `RootReleaseAck.json`, or nonce-bound
`root-release-*` file exists in the new capture. The unit ended with
`status=3/NOTIMPLEMENTED`, its cgroup was absent, and no matching process
survived. The runtime root remains mode `0700` and retained for the bounded
failure diagnostics. Fixture B was not run and no retry was performed.

**Inference:** the observed held-cgroup member command-line framing exposed
bounded empty positions; this is a structural observation only. It does not
establish which launcher component
created them, executable provenance, Windows/Linux PID equivalence, native root
ownership, or merge behavior. The live result remains diagnostic-only.

## 2026-08-24 - Structural cmdline-shape refusal boundary

**Confirmed by reproducible synthetic tests:** the existing strict census
parser still refuses `<staged-path>\0\0` as `proc cmdline contains an empty
argument`. The refusal path now collects a separate diagnostic-only artifact
through the held capture descriptor. Its exact schema binds the current
nonce/case/worldspace/input hashes and held cgroup device/inode, and contains
canonical member ordinal plus private PID/starttime/UID, total cmdline byte
length, argument count, sorted unique empty-argument indices, and only the
`exact-staged-path`/`other`/`unavailable` argv0 relation enum.

**Confirmed by synthetic adversarial tests:** every canonical held-cgroup
member is read under the injected deadline and revalidated for UID/starttime
and membership before and after collection. Oversize, malformed framing,
invalid UTF-8, disappearance, identity/membership races, pre-existing output,
symlink output, and invalid schema fields fail closed. The artifact is
exclusive regular mode `0600`, fsynced, read back, reopened, re-stat'ed, and
has a separate artifact SHA-256 sidecar. External validator tests bind the
sidecar's final device/inode/size to its opened descriptor; writer fault tests
retain incomplete/deadline/replacement residue and prove it cannot promote.
No pathname rollback is attempted because stat-then-unlink is not atomic. Raw argv bytes/text, paths,
per-argument lengths, argument hashes, environment, comm/cwd, release names,
RootRendezvous acceptance, and ACK are absent from this path.

**Inference:** a validated artifact can identify the structural offender(s)
without establishing launch provenance or native root ownership. It is not a
promotion or acceptance record. The one authorized direct-child controlled
Fixture A run is recorded above; B remains prohibited.

## 2026-08-24 - Final tracked-helper probe succeeds; Fixture A census refuses (historical pre-cmdline-shape artifact)

**Confirmed:** Preflight was clean at source `d1d841d` (parent
`692e2e9`), with both private roots git-ignored, no active `ogc-*` unit, and
no matching Wine/Proton/Skyrim process. The probe source statically asserts
that it writes only fresh children of `runtime/private` and
`captures/private`, invokes only `Proton run cmd.exe /c exit`, and contains no
modlist, launcher, Gamescope, or Skyrim executable path.

**Confirmed:** One and only one fresh post-repair probe was executed through
unit `ogc-large-ref-merge-20260824T221053Z-1708499-20247.service`. Capture
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
runtime `runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`
were created with mode `0700`; runtime-root retention reported device `54`,
inode `50150600`. Current source
`tools/write_large_ref_prefix_initialization.py` strictly validated the
exclusive mode-`0600` 847-byte artifact (SHA-256
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116`) as
`schema=1`, `outcome=success`, `helper_status=0`, `timed_out=false`,
`identity=verified`, with both bounded streams captured. The fresh prefix
canonical path stayed below the fresh runtime root and contained normal
`system.reg`, `user.reg`, and `userdef.reg` hives. The final unit state was
`LoadState=not-found,ActiveState=inactive,SubState=dead`; its cgroup
directory was absent and the matching process inventory was empty. No Skyrim,
Gamescope, SKSE, modlist, stock, or Fixture A/B path ran during this probe.

**Confirmed (historical pre-artifact run):** Only after the probe gate passed,
one controlled Fixture A run was executed:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-controlled-a-20260824T221053Z a
```

It exited `1` under unit
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service`, with runtime
root `runtime/private/large-ref-merge-20260824T221457Z-1710500`. The current
admission validator accepted exactly one mode-`0600` normalized artifact
(`status=blocked`, `reason=map-stability-unproven`); the current census event
validator accepted the exclusive mode-`0600` `RootRendezvousEvent.json` and
its SHA-256 sidecar. The held event published root `0x00000000860C9420` and
nonce `64e070cb2bf0ca1ee18bd85596284a2fc8d779f37f43a36221ac2f14de2bfaf1`,
but the bounded census refused with `proc cmdline contains an empty argument`.
No accepted `RootRendezvous.json`, `RootReleaseAck.json`, or
`root-release-*` file exists. The fixture parser/resolver validator accepted
the retained synthetic manifest, but A is not a fully accepted identity
experiment. The final unit was `LoadState=not-found,ActiveState=inactive,
SubState=dead`, its cgroup directory was absent, and the matching process
inventory was empty. Fixture B was not run and no live retry is authorized by
this result.

**Historical inference at that checkpoint:** The final repair establishes harmless prefix bootstrap for the
developer probe, but not live Fixture A root ownership. The empty argument in
the bounded `cmdline` record is a fail-closed census input defect or runtime
shape requiring a static/synthetic diagnosis; it must not be weakened into an
approximation or used to infer native merge policy. The offline compiler and
CLI remain independent of Wine/Proton/Skyrim.

**Confirmed static diagnosis:** The current parser maps a bounded payload of
`<staged-path>\0\0` to the existing `proc cmdline contains an empty argument`
refusal. A deterministic synthetic census test now exercises that exact byte
shape. This establishes the observed refusal boundary, but not whether the
runtime-generated empty argument is an expected launcher argument or an
unexpected process shape; that distinction remains **Unknown**. No parser
weakening, project-code repair, or additional live attempt is justified by
the retained evidence.

## 2026-08-24 - Prefix bootstrap diagnostic boundary (historical pre-final-repair checkpoint)

**Confirmed:** The latest retained live root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` contained a
complete dedicated Proton prefix (`system.reg`, `user.reg`, `userdef.reg`,
`tracked_files`, `pfx.lock`, and the Wine directory tree), while the caller
had no registry, Skyrim, or capture artifacts. Its unit
`ogc-large-ref-merge-20260824T204623Z-1623326-31414.service` was absent after
bounded cleanup and no project Wine process survived. The earlier runner had
discarded tagged-helper stdout/stderr and did not publish the helper status,
so the pre-launch cause was **Unknown**.

**Confirmed:** The new ignored probe artifacts
`captures/private/prefix-initialization-probe-20260824T213529Z-1666472`,
`...T213738Z-1668771`, and `...T213827Z-1670227` are private diagnostics only.
The first recorded Proton `OSError: [Errno 27] File too large` because the
initial diagnostic implementation incorrectly applied `ulimit -f 16` to the
Proton process; no future implementation may use that limit. The corrected
bounded-pipe capture then recorded full 3.9 MB prefixes and successful Proton
status `0`, but the lifecycle verifier rejected the tracked shell/wrapper
identity before the final `exec` repair. Each attempt exited before registry
setup or game launch; B was not run. The transient units were collected and
read-only process checks found no `wineserver`, `winedevice`, or Wine survivor.

Here, “no registry setup” means that the runner-installed Skyrim installed-path
and `reg.exe` stage did not run; it does not mean Proton created no registry.
The corrected prefix initializations created normal Wine hives
(`system.reg`, `user.reg`, and `userdef.reg`).

**Confirmed implementation boundary:** `tools/run_bounded_helper.py` caps
only captured streams, `tools/write_large_ref_prefix_initialization.py`
reopens runtime output through held descriptors and creates one exclusive
0600 artifact, and `scripts/observer-process-lifecycle.sh` retains the exact
helper status/timeout/identity outcome. The production runner now explicitly
refuses a nonzero, timeout, identity, or diagnostic-preservation failure.

**Historical checkpoint:** Whether the final `exec`-based tracked-helper
identity repair produced one stable successful live bootstrap remained
**Unknown** because the three-live-attempt limit had been reached. That
pre-final-repair conclusion is superseded by the successful fresh probe in the
newest entry above; the smallest next experiment stated at that time was
completed there. No evidence from this historical record is removed.

## 2026-08-24 - Confirmed bounded root-owner correlation and native release ACK; live identity pending

The existing schema-1 `large-ref-merge-admission` event remains byte/schema
unchanged and remains blocked with `reason=map-stability-unproven`. After its
current validations and a complete readable `0x90` `BGSLargeRefData` range, the
native fixture path can emit one separate schema-1
`large-ref-root-rendezvous` event. The event binds a runner-generated 64-hex
nonce, fixed-width root address, `VirtualQuery` region, Windows PID, and exact
Fixture A/B/hash identity. It explicitly emits
`linux_pid_binding=not-established` and no map/ready/generation data.

`tools/large_ref_root_census.py` is a dedicated, testable Linux module. It
reads only the exact held cgroup descriptor and private descriptor-attested
inputs, bounds all cgroup/proc reads, rejects malformed/oversized/racing data
and PID/UID/membership changes, and requires exactly one readable map
containing the root plus nonce-correlated staged launch metadata: staged path
in documented `argv[0]`, `SkyrimSE.exe` `comm`, overlay `cwd`, and
nonce/mode/case/worldspace/hash/release environment fields. These fields are
self-reported correlation under the trusted cgroup, not immutable executable
authentication. The staged image hash/device/inode is attested separately. A
live Wine maps census showed `staged_image_mapping=not-observed`, so the result
records `executable_provenance=not-established` and never claims a file
mapping that was not seen. The accepted private result contains complete
member inventory and target PID/starttime/UID and mapping facts. The runner
creates the native release only before one monotonic deadline, then requires
one strict `large-ref-root-release-ack` repeating nonce/root/case/hashes and
the bounded-hold marker.

This implementation evidence is **Confirmed** by the synthetic root-census
tests and the existing admission/refusal suite. Controlled A attempts reached
the native event but did not complete root-owner correlation: early attempts
exposed and fixed malformed JSON; later attempts found transient Wine helper
`/proc` churn and no staged-image map, while the final setup attempt hit prefix
registry/cleanup failure. B was not run because A never
produced decisive evidence. No live ownership claim is made; map coherence,
allocator lifetime, Windows/Linux PID equivalence, and later freezer
applicability remain **Unknown**. The census is validation infrastructure only;
the offline core and production CLI retain no Wine, Proton, or Skyrim
dependency.

**Confirmed follow-up diagnostic:** The first post-repair controlled A command
was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-a-root-rendezvous-20260824 a
```

It exited 1 before registry/Skyrim logs or any rendezvous/admission artifact.
The retained ignored runtime root is
`runtime/private/large-ref-merge-20260824T203645Z-1611567`; it contains only
the bounded prefix/overlay setup. Unit
`ogc-large-ref-merge-20260824T203645Z-1611559-17822.service` exited at
15:36:56 CDT. Systemd then reported only `winedevice.exe` remaining during
the control-group stop: `stop-sigterm` timed out at 15:37:26, the process was
SIGABRTed, and the stop-watchdog timed out at 15:37:56 before SIGKILL and
unit collection. A post-run process/unit check found no project survivor and
an empty unit inventory. This is **Confirmed** lifecycle/setup failure, not
identity evidence; the reason that setup exited before its registry step is
**Unknown**. No B command was started.

**Confirmed lead-controlled follow-up:** The next controlled A command was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/evidence-a-root-rendezvous-20260824-lead1 a
```

It exited 1 before registry/Skyrim startup or any capture artifact. The
retained ignored runtime root was
`runtime/private/large-ref-merge-20260824T204623Z-1623326`; unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` stopped with one
`winedevice.exe` boundedly collected by SIGABRT/SIGKILL. The final unit was
absent with an empty inventory and no project survivor. Together with final12
and the earlier `evidence-a-root-rendezvous-20260824` attempt, this is the
third consecutive post-repair setup/lifecycle failure. Retries are stopped;
B was not run. The setup cause remains **Unknown** and requires prefix
initialization/cleanup diagnosis before any future A authorization.

**Confirmed repair boundary:** strict maps permissions, zero-size proc
pseudo-file handling, typed candidate outcomes, canonical cgroup ordering,
injected monotonic deadlines, and native ACK extraction/artifacts are covered
by the warning-clean synthetic/source tests. The lead1 prefix-setup failure is
the third consecutive post-repair lifecycle failure: no artifacts or Skyrim
launch were produced, systemd bounded the stop and collected the unit, and no
project survivor remained. Further live retries are stopped. The smallest next
experiment is prefix initialization/cleanup diagnosis, followed by one A only;
B remains gated.

## 2026-08-24 - Confirmed dynamic graph, raw replay, and final17 harness attestation

The schema-2 diagnostic fixture is project-owned and synthetic-only. Rendezvous
publishes only authenticated operation/fixture identity, case, worldspace,
layout, and root address/size; it does not publish child ranges. During one
held freeze the helper reads the root first, derives all three headers and one
common sentinel, then discovers entry arrays and count-prefixed FormID arrays
by pointer chasing. Aggregate accounting includes both count prefixes and
exact payload reads, with target identity, cgroup device/inode/membership, and
frozen-state revalidation around every stage. The harness rejects a pre-existing
`graph-harness.json` before any unit launch and exclusively publishes,
reopens, and re-hashes one mandatory report after cleanup; that report binds
nested result/recovery/accepted evidence and exact final unit states.

The pinned evidence is CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`.
Padding-zero and exact count-prefixed array framing remain synthetic
fail-closed assumptions. The capture retains exact bytes in exclusive private
no-follow `graph-snapshot.bin`; artifact acceptance reopens/re-stats/
re-hashes it, validates contiguous non-overlapping descriptors, reconstructs
sections, re-decodes, and reruns the existing semantic validator. Focused
coverage is 41/41 (19 graph plus 22 schema-1); full discovery is 260
collected, 259 passed, one opt-in skip. Direct mocked tests invoke
`graph_recovery_main_from_env()` for missing/forged/mutated lease, work/cgroup/
target identity, malformed pre-thaw, write/post-thaw failure, existing receipt,
and thaw/already-thawed success paths. Fresh final17 order-A/B success,
declared failure, forced termination, and pre-frozen live roots were run under
ignored `captures/private/`: success roots are
`captures/private/rnam-graph-final17-a-H5XVsf` and
`captures/private/rnam-graph-final17-b-tsaFNz`, with 716-byte raw hashes
`c5ebb2ed8f4c4fa408eded77da05c0b2bc57cf1266fde7c334da87afa8b2801a` and
`dfc6e9f1ceec7a3d43b8ba6545a974983264c3e3c8988c1a47db82725935710`.
The declared-failure, forced-termination, and pre-frozen roots are
`rnam-graph-final17-failure-sgSPsF`, `rnam-graph-final17-forced-bUsqBh`, and
`rnam-graph-final17-prefrozen-RBsOrp`; all five mandatory harness reports
attest exact cleanup. Both success roots replayed successfully and semantic
validation passed; full artifact/report hashes are in `docs/build-report.md`.

This is **Confirmed** synthetic layout/transport/decoder/replay/harness evidence only.
Live Skyrim/Wine traversal, allocator ownership, merge/filter/winner policy,
attachment timing, collision, CGID, generation, and production acceptance
remain **Unknown**. No proprietary data or game process was accessed.

## 2026-08-24 - Confirmed synthetic multi-range RNAM graph snapshot

> Superseded by the dynamic no-child-manifest/raw-replay entry above; retained
> as historical checkpoint context.

The new schema-2 diagnostic fixture is project-owned and synthetic-only. It
allocates 11 independent x86-64 buffers (root, sentinel, three entry arrays,
and six count-prefixed FormID arrays) and publishes an authenticated metadata
manifest under the existing private rendezvous policy. The graph root is
`BGSLargeRefData` `0x90`; each map header is `0x30`; and map entries use the
CommonLib `BSTScatterTable` field positions and iterator occupancy rules.

The pinned header evidence is CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`. Those
lines establish `CellID`'s four-byte `(y,x)` representation, the three
`BGSLargeRefData` members and root size, entry `next`/`has_value` semantics,
physical iterator walk, header field offsets, allocator entry pointer, CRC
home bucket, the `BSTHashMap` alias, and the `DE AD BE EF` sentinel
declaration. The fixture's exact padding-zero and count-prefixed-array checks
are synthetic fail-closed assumptions, not claims about live engine contents.

Focused graph tests are 10/10. Fresh harmless live schema-2 roots under ignored
`captures/private/` for the final source identity (including the content-only
canonical digest) were:

```text
success A: captures/private/rnam-graph-final3-success-a-UzIrMV
  graph-accepted.json 33dcc46eb73d2cd856d9cfdac7f48438bd7b60d09717b05eb90bec720163ade2
  graph-artifact.json 41abdd2282bcf1e8a872b23e1374e80475800f4ac9ec66f4a4ff629f5e7d3398
  graph-semantic.jsonl 04113befe821a9356c13862cf3b0181bf83822976e9d38a56603814a1cab1c29
  canonical_content_sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
success B: captures/private/rnam-graph-final3-success-b-kUkqox
  graph-accepted.json 1a9f92f2bdb8fc7102d488bac514457993c50663ca9265a2a7471fb75bee9cf2
  graph-artifact.json 5dbb61ae707e264d22677a26079edf54dc4318b1aff284c8f8ce13972965f990
  graph-semantic.jsonl e6af67cfb543e0c3c898bfc3c18097d9ac510fbcbaf6617b2b47d01485632120
  canonical_content_sha256 7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a
declared failure: captures/private/rnam-graph-final3-failure-yKpV1Z
  graph-result.json 72342c132839ab96576abc360c56ea618d95ef68002af074cdd098e139f09cd2
  graph-recovery.json 90b39aafca79a52b2caf58f7d78a12747e9a95b5d0a6fb7f0c06cc82ace9ffd6
forced reader termination: captures/private/rnam-graph-final3-forced-LMbDpU
  graph-recovery.json a200ab217ae56f964260f6b04233bf5cbd6dffeeb50ad2f251a57fa043cb220f
pre-frozen refusal: captures/private/rnam-graph-final3-prefrozen-fp53uY
  graph-recovery.json d388c5d0096ac3a23ab5180d5d83ef3cb258096c83bfd02e8bd5496bc84de391
```

All five scenarios exited 0 at the harness boundary; each armed run
thawed/recovered, and pre-frozen preserved the pre-existing freeze until
harness cleanup. The existing summarizer accepted both semantic records;
content-only canonical hashes matched while raw iteration hashes differed.
These roots are
ignored private evidence and contain no proprietary bytes.

No Skyrim/Proton/Wine/Gamescope process, modlist, proprietary binary, or live
map was accessed. Applicability of this transport and layout to Skyrim runtime
memory remains **Inference/Unknown**; this milestone does not clear
`map-stability-unproven`.

## 2026-08-24 - Confirmed repaired cgroup-freeze immutable fixture transport

**Confirmed fresh repaired evidence:** The required harness scenarios were each
run once under user systemd `259.8-1.fc44` on kernel
`7.2.0-ogc4.1.fc44.x86_64`, with cgroup filesystem type `cgroup2fs`.

The decisive success root is
`captures/private/rnam-freeze-final4-success-65U6Dh`. Target
`ogc-rnam-freeze-target-20260824T165625Z-419738.service` had cgroup
device/inode `30/97978`, PID/starttime `1419744/17183999`, one member, and
`state_frozen={freeze:1,frozen:1,populated:1}`. The sibling reader copied 49
bytes; snapshot device/inode/size was `54/49946360/49`, SHA-256 was
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`, and
helper thaw was `0/0/1`. Recovery was status 0 `already-thawed`, retained
lease device/inode/size `54/49946359/1226`, SHA-256
`8abb6adea5bfb39afe4847197ba2fe82c54081b13174d7b7f3875961e2404290`; the
fixture resumed. The exclusive, re-attested `harness.json` records this exact
nested result/recovery/snapshot evidence and cleanup proof.

The declared-failure root
`captures/private/rnam-freeze-final4-declared-failure-TipTPI` reported
`error=declared-failure`, helper thaw `0/0/1`, and status-0 recovery with
retained lease device/inode/size `54/49946369/1226`, SHA-256
`32cd182e45fbe14fc514a7146d4e418c592e43b7228ea060e1255c704ba101f6`. The
forced-kill root
`captures/private/rnam-freeze-final4-forced-kill-rRhF5R` killed the reader
after proven freeze; actual manager recovery reported status 0,
`action=thawed`, `after=0/0/1`, retained lease device/inode/size
`54/49946377/1226`, SHA-256
`e6dd902ed785564ce16fed6d59473556fbe829c3a08c9c1a98d01f5e28c79718`. The
pre-frozen root
`captures/private/rnam-freeze-final4-pre-frozen-cHNY17` refused before
arming with no lease; recovery refused `lease-missing` and the pre-existing
freeze was preserved until harness cleanup. All four roots proved both units
`not-found/inactive/dead` with empty member lists and no surviving fixture.

Exact remaining operation identities and artifact objects were:

```text
declared: target=ogc-rnam-freeze-target-20260824T165633Z-419815.service reader=ogc-rnam-freeze-reader-20260824T165633Z-419816.service PID/starttime=1419831/17184736 target-cgroup=30/98102 work=54/49946366 helper-status=1,error=declared-failure recovery-status=0,action=already-thawed recovery-file=54/49946371 lease=54/49946369/1226,32cd182e45fbe14fc514a7146d4e418c592e43b7228ea060e1255c704ba101f6 harness=54/49946372
forced: target=ogc-rnam-freeze-target-20260824T165639Z-419885.service reader=ogc-rnam-freeze-reader-20260824T165639Z-419886.service PID/starttime=1419891/17185372 target-cgroup=30/98226 work=54/49946374 reader-status=SIGKILL manager_recovery=confirmed recovery-status=0,action=thawed recovery-file=54/49946378 lease=54/49946377/1226,e6dd902ed785564ce16fed6d59473556fbe829c3a08c9c1a98d01f5e28c79718 harness=54/49946379
pre-frozen: target=ogc-rnam-freeze-target-20260824T165647Z-419955.service reader=ogc-rnam-freeze-reader-20260824T165647Z-419956.service PID/starttime=1419961/17186110 target-cgroup=30/98350 work=54/49946384 helper-status=1,error=pre-frozen recovery-status=1,error=lease-missing recovery-file=54/49946388 no-lease harness=54/49946389 prefrozen_preserved=true
success: recovery-file=54/49946362 harness=54/49946365 lease=54/49946359/1226,8abb6adea5bfb39afe4847197ba2fe82c54081b13174d7b7f3875961e2404290 snapshot=54/49946360/49,3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d
```

The preceding `final3-*` roots are retained superseded evidence because the
strict persisted-report/nested-identity validator and post-thaw lease
re-attestation were added afterward; only the `final4-*` roots above are
decisive for the current source identity.

Implementation/test evidence is pinned to
`tools/rnam_freeze_snapshot.py:1-1190`,
`scripts/rnam-freeze-thaw-recovery.py:1-24`,
`scripts/run-rnam-freeze-snapshot.sh:1-10`, and
`tests/test_rnam_freeze_snapshot.py:1-415`. Focused validation was 22/22;
full discovery was 241 collected (240 passed, one opt-in skip). The focused
adversarial additions execute real fail-closed branches for unit cgroup
path/device/inode substitution, target membership revalidation, recovery FD
substitution, and pre/post-thaw freezer state. This is
**Confirmed** transport
evidence only; no Skyrim launch, game heap read, `BSTHashMap` decode, map
event, or `largeReferenceMergeUnknown` change occurred. Reuse for
`BGSLargeRefData` is **Inference/Unknown**.

One throwaway setup attempt, `captures/private/rnam-freeze-final3-success-WN2Dqi`,
was intentionally not evidence: the command used the lexical `/home/luke`
alias while the delegated work-root policy permits the canonical
`/var/home/luke` project prefix, so it failed closed with `work-policy` before
launching a fixture. It is retained as failed/debug evidence; the decisive
success was rerun with the canonical absolute path above.

An isolated `/tmp/ogc-rnam-debug-prefrozen-GaOAwp` pre-frozen run was also
diagnostic-only: it reproduced the expected status-0 harness cleanup proof
while investigating one transient focused-test invocation failure. It is not
milestone evidence; the final focused rerun and full discovery both passed.

### Superseded pre-repair evidence

The following earlier run is retained as historical evidence only; it must not
be read as proof of the repaired implementation.

**Confirmed harmless host evidence:** The bounded harness was run three times
under user systemd `259 (259.8-1.fc44)` on kernel
`7.2.0-ogc4.1.fc44.x86_64`, with cgroup filesystem type `cgroup2fs`.
Preserved ignored evidence roots are
`captures/private/rnam-freeze-success-final2-QYHtZX`,
`captures/private/rnam-freeze-failure-final2-0T4WSa`, and
`captures/private/rnam-freeze-kill-final2-nQQ1NM`.

The normal command returned 0. Target
`ogc-rnam-freeze-target-20260824T153955Z-380703.service` had cgroup device
30/inode 83656, one member PID 1380707/starttime 16724950, and
`state_frozen={freeze:1,frozen:1,populated:1}`. Sibling reader
`ogc-rnam-freeze-reader-20260824T153955Z-380704.service` copied exactly 49
bytes, snapshot device 54/inode 49945648/size 49, SHA-256
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`. Helper
and post-service thaw evidence both reported `freeze=0,frozen=0,populated=1`;
the fixture resumed and both units became `not-found/inactive/dead`.

The declared post-freeze error returned harness status 0 with bounded
`status=1,error=declared-failure`, no snapshot, and thaw `0/0/1`. The forced
termination command SIGKILLed the reader after freeze; its manager-owned
`ExecStopPost` reported `manager_recovery=confirmed` and target thaw `0/0/1`.
No target/reader unit or fixture process survived.

This historical run is **Confirmed** transport evidence only for the then
superseded implementation; its old source ranges are intentionally not
current-file citations. No Skyrim launch, game heap read, `BSTHashMap` decode,
map event, or `largeReferenceMergeUnknown` change occurred. Reuse for
`BGSLargeRefData` is **Inference/Unknown**.

## 2026-08-24 - Confirmed base-master-aware Fixture A/B admission

**Confirmed runtime evidence:** The approved Fixture A command was run exactly
once and returned exit 0. Its capture
`captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01`
contains exactly one validator-accepted schema-1 admission event with
`status=blocked`, `reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `fixture-order-a`, WRLD
`05000800`, and hashes `executable_sha256=`
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`,
`address_library_sha256=`
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`, and
`target_input_sha256=`
`0b76a2079d4b952f0062840c936a8c00919d5badfaac15416e3a95d2330ad42c`.
The exact eight-plugin order is the five canonical masters, `MergeMaster.esm`,
`MergeSiblingA.esp`, and `MergeSiblingB.esp`; cells are `06000A08` at (5,0),
`07000A09` at (7,0), and `07000A0A` at (8,0), all with WRLD `05000800`.

Only after A passed, the approved Fixture B command was run exactly once and
returned exit 0. Its capture
`captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01`
contains exactly one validator-accepted event with the same runtime/phase/WRLD
and hashes `executable_sha256=`
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`,
`address_library_sha256=`
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`, and
`target_input_sha256=`
`19340ef2408f1b5bcc12fe5ea1edd09ae61ff0db1339f6bdca41e9f268a9c8bc`.
Its order is the same five, `MergeMaster.esm`, `MergeSiblingB.esp`,
`MergeSiblingA.esp`; cells are `07000A08` at (5,0), `06000A09` at (7,0),
and `06000A0A` at (8,0), all with WRLD `05000800`.

Both events were produced by the reviewed implementation/runtime package at
commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

The native admission gate accepted zero light plugins for both events. Each
capture contains `GrassOracle.log`, `admission.jsonl`, `Summary.json`, and an
empty `gamescope.log`; there is no refusal, map, ready, or forbidden evidence.
A's
unit `ogc-large-ref-merge-20260824T145755Z-1358459-22023.service` completed
`Result=success`, inactive/dead, empty cgroup, with 16.203 seconds wall,
13.473 seconds CPU, and 1.4G peak. Its retained root
`runtime/private/large-ref-merge-20260824T145755Z-1358467` is device 54/inode
49936548. B's unit
`ogc-large-ref-merge-20260824T145912Z-1360488-9462.service` likewise completed
success, inactive/dead, empty cgroup, with 16.304 seconds wall, 13.518 seconds
CPU, and 1.4G peak. Its retained root
`runtime/private/large-ref-merge-20260824T145912Z-1360496` is device 54/inode
49940885. Post-run process scans found no project-owned Skyrim/SKSE/Wine/
wineserver survivor. These admissions confirm order-dependent runtime FormID
identities, not RNAM/map traversal or grass generation; the next gate is a
synchronized RNAM map snapshot.

## 2026-08-24 - Fixture A/B case-binding hardening

**Confirmed static/synthetic evidence:** The isolated runner now attests the
requested fixture case as a closed tuple: A requires `fixture-order-a` and the
canonical five masters followed by `MergeMaster.esm`, `MergeSiblingA.esp`,
`MergeSiblingB.esp`; B requires the same base followed by the reversed sibling
order. It checks the matching runtime indices, local WRLD `00000800`, runtime
WRLD `05000800`, reversal flag, and synthetic plugin entries before the
manifest hash is used as `target_input_sha256`. A/B-swapped and corrupted
manifest regressions reject for both requested cases.

Native `InstallLargeReferenceRuntimeCapture` and `RunCapture` now bind case to
worldspace before listener registration or `BuildAdmissionPlan`: stock accepts
only `00037EDF`, while both fixtures accept only `05000800`. Crossed pairs
therefore fail at the environment/runtime identity gate. These are static and
synthetic protections, not live runtime evidence.

**Confirmed validation:** The combined focused admission/refusal/runtime suite
passes 51/51 after the added manifest and native gate regressions (the
admission module itself is 27/27). Full Python discovery passes 219 collected
(218 passed, one opt-in skip); Bash syntax, Python compileall, and
`git diff --check` also pass. Synthetic production parser A/B runs and the
offline Release, pinned-LZ4 Release, and Debug CTest matrices each pass 30/30.
The package rebuild passed with four
parallel jobs and produced DLL SHA-256
`888151abeed8bf8c8ed54059ce5810b7fffdbb52fc0c3745ff0eb3d1dab06ac4`
(1,374,720 bytes) and ZIP SHA-256
`abfded36e21405ef33b66281c4d754f39a05f162e9ce50b43534cdc6e02bb717`
(471,141 bytes). No Skyrim process, profile, modlist, or private capture was
accessed or created.

## 2026-08-24 - Fixture A load-order refusal

**Confirmed runtime evidence:** Exactly one separately approved Fixture A
command was run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-fixture-a-20260824T-retain01 a
```

It exited 3 after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB peak).
The runner and refusal validator accepted exactly one schema-1
`large-ref-merge-refusal` record with `case_id=fixture-order-a`, WRLD
`02000800`, reason `full-plugin-count-mismatch`, expected full-plugin count 5,
and observed count 8. No admission, map, ready, or forbidden event was
accepted. The private capture remains ignored/preserved.

The transient unit
`ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is
`not-found/inactive/dead`, `Result=success`, and has an empty `ControlGroup`.
The retained runtime root
`runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact;
read-only identity matched device 54/inode 49929013. No project-owned
Skyrim/SKSE/Wine/wineserver process survived. This establishes only a fixture
load-order/plugin-count refusal; it does not establish CELL identity, RNAM/map
stability, merge/attachment, collision, or generation semantics. At this
historical pre-live checkpoint, Fixture B was not run and the next decisive
experiment was a separately reviewed diagnosis of why the fixture load order
presents eight full plugins instead of five. The later approved A/B admissions
at the top of this log supersede that pending boundary for bounded admission
identity.

## 2026-08-24 - Base-master-aware Fixture A/B contract repair

**Confirmed static/synthetic evidence:** The retained failed-A refusal proves
only that the old five-plugin fixture plan rejected an observed count of eight;
it does not prove the exact order. The repaired plan therefore follows the
architectural decision to keep the five canonical masters visible and expects
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`,
`Dragonborn.esm`, `MergeMaster.esm`, then A/B sibling order, with zero light
plugins. The reviewed implementation is pinned to commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`), with source locations
`src/LargeReferenceRuntimeCapture.cpp:18-22,42-48,211-220,250-287,686-724,800-824`,
`tools/generate_large_ref_fixture.py:20-28,375-394`,
`tools/validate_large_ref_admission.py:109-120,173-220`,
`tools/validate_large_ref_refusal.py:27-35,65-67,158-196`, and
`scripts/run-oracle-large-ref-merge-isolated.sh:27-30,274-331,346-428`.
The earlier `0d9da086052aa9d944b88e9acbb4afefc9b3e6f0` revision is historical
baseline context only; it does not contain the reviewed implementation.
The runtime API surface remains pinned to CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESDataHandler.h:53-62,115-145`, which exposes loaded full/light
count and indexed-name APIs; these declarations do not prove engine loading.

**Inference/Hypothesis:** MergeMaster runtime index 5 yields WRLD `05000800`.
The expected A cells are `06000A08`, `07000A09`, `07000A0A`; B is
`07000A08`, `06000A09`, `06000A0A`, all at the listed coordinates in that
WRLD. Generator/parser/validator tests and both synthetic parser runs pass,
but no live Skyrim event was produced, so these identities remain unproven.
The pre-launch Plugins.txt readback attests the intended input only; the future
runtime admission event remains authoritative.

**Confirmed validation:** Focused Python 49/49; full discovery 217 collected
(216 passed, one opt-in skip); standard Release, pinned-LZ4 Release, and Debug
offline CTest 30/30 each; fixture parser A/B; Bash syntax, Python compileall,
and `git diff --check` passed. The package build used four jobs and produced
DLL SHA-256 `63544acf0dba43b4c6dfc058b2067f93e9aac1bedaa5dddd555a432529525927`
(1,374,720 bytes) and ZIP SHA-256
`cd9c5d19eebeb409b104f1d3e64e9cd93c06551682545802b029664ff58bb6c8`
(470,974 bytes). No Skyrim process, profile, modlist, or private capture was
accessed or created.

## 2026-08-24 - Confirmed stock admission and retained cleanup

**Confirmed runtime evidence:** Exactly one separately approved command was
run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-stock-20260824T-retain01 stock
```

It returned exit 0 in 16.133 seconds. The transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported 16.264
seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory. The private,
ignored capture contains exactly one validator-accepted schema-1
`large-ref-merge-admission` record: `status=blocked`,
`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the canonical five-plugin order at indices 0–4. No forbidden
map/ready event was accepted. Raw hashes remain in ignored capture evidence;
no proprietary payload was copied into tracked files.

The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` remains
intentionally retained after exact cleanup and retention finalization; the
read-only root identity matched device 54/inode 49924587. The unit was
`not-found/inactive/dead`, `Result=success`, with an empty `ControlGroup`, and
no scoped, Skyrim, SKSE, Wine, or wineserver process survived. This confirms
admission and exact cleanup/retention transport only. The blocked event and
empty `cells[]` do not establish RNAM/map stability, merge/filter/order,
attachment, grass generation, or compiler throughput. Fixture A/B remains the
next separately gated base-master-aware map-integration/validation milestone
and was not run.

## 2026-08-24 - Descriptor-bound runtime-root retention repair

**Confirmed preserved-run evidence:** The single authorized dummy attempt at
`ogc-large-ref-merge-20260824T123420Z-1234002-2470.service` returned status 1
after approximately 2.45 seconds with closed
`root-removal/root-removal-command/remove-command-failed`. Read-only checks
showed `LoadState=not-found`, inactive/dead, empty `ControlGroup`, and no
matching process. The preserved evidence root is
`/tmp/ogc-scope-probe-tjuc6zoq`; there was no retry. Because the service
suppressed the removal command's stderr, the exact cause of that historical
failure remains **Unknown**.

**Confirmed static repair:** Automatic runtime-root deletion is removed. The
lifecycle calls `observer_finalize_runtime_root_retained` after cleanup and a
fresh exact zero-process scan, validates root plus held FD/device/inode
identity, reports the canonical retained path, and performs no filesystem
mutation. This avoids the unprovable same-UID replacement race at a final
name-based `rmdir`; parent-owned garbage collection is a separate unsupported
boundary. Tests cover retained nested content/symlink sentinels,
identity/path substitution, missing/ambiguous roots, idempotence, and the
renamed `retain_status` marker field. No additional probe was run during this
implementation phase before the later approved probe documented above.

The retention boundary is intentionally separate from prefix-process
signaling: the scanner remains the only process-ownership termination path,
and retaining the root still requires the prior exact zero-process proof.

The opt-in harness now creates and holds the dummy runtime directory in the
parent, proves exact transient-unit collection (`not-found/inactive/dead` and
empty cgroup) after every normal client completion, and re-attests retained
root type, device/inode, and sentinel content before status 0. Synthetic
coverage includes malformed/active units, manager query errors,
replacement/symlink roots, and intermediate aliases. At that earlier
implementation checkpoint the real probe had not yet been rerun; the later
approved retained-root result is documented above.

The parent-generated unit identity is now the sole cleanup authority: the
child publishes it exclusively, timeout handling stops it only after exact
publication matches, and normal completion queries that expected value rather
than trusting a file-provided name. The validation marker is compared against
the same exact value. Synthetic wrong-but-valid unit replacement is rejected.

**Confirmed retained-root probe:** Exactly one approved command was run:
`OGC_REAL_SCOPE_PROBE=1 python3 -m unittest
tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe -v`.
It passed first try (unittest 2.468 seconds; tool 2.396 seconds) under unit
`ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service`. The exact
diagnostic was schema 1, event `ogc-large-ref-merge-scope-probe`, status 0,
phase `complete`, stage `none`, reason `none`; the validation marker named the
same unit and said `root-retained=yes`. Read-only state was
`not-found/inactive/dead`, `Result=success`, with an empty cgroup and no
surviving scoped process. The retained root is
`/tmp/ogc-scope-probe-iuzfg5yc`; its dummy runtime/evidence tree remains in
place by design. This confirms only harmless exact cleanup, collection, and
retention transport; Proton, Skyrim, stock-plugin, and map behavior remain
unestablished.

Current validation after this repair: cleanup-evidence 13/13; combined focused
106 tests (105 passed, one opt-in skip); full discovery 216 tests (215 passed,
one opt-in skip). Scanner/lifecycle/prefix-cleanup shell suites, compileall,
Bash syntax, and `git diff --check` passed.

During diagnosis I accidentally removed and recreated only the empty
`dummy-runtime` subtree inside `/tmp/ogc-scope-probe-tjuc6zoq`; the parent and
other evidence files were untouched, but that preserved root is no longer
pristine filesystem-state evidence. The historical exact removal cause remains
**Unknown**; missing Homebrew `cmake` is only an **Inference** from earlier
environment inspection.

## 2026-08-24 - Bounded capture-helper refusal protocol

**Confirmed controlled-run boundary:** One dummy scope run under
`ogc-large-ref-merge-20260824T115250Z-1192414-4718.service` returned status 1
after approximately 2.189 seconds at
`cleanup-prefix-scan/scan-failed`. The authenticated detail was
`status=2`, `descriptor-bound scanner capture failed`. The unit was collected,
no matching process remained, and `/tmp/ogc-scope-probe-ft927p9y` remains
preserved. A safe anonymous-open check on the earlier preserved filesystem
confirmed regular `O_TMPFILE`/`nlink=0` capability there; the precise helper
failure remains **Unknown**. No additional helper-diagnostic probe was run
for that historical repair checkpoint.

**Confirmed static repair:** `tools/capture_observer_prefix_scan.py` emits
only a bounded single-line ASCII/backslash-escaped `error_size`/hex refusal
protocol for caught capture errors; it never forwards raw exception text to
stderr. The lifecycle reads it from a named direct-child coprocess, preserves
the terminating newline, performs a second EOF check, and accepts a nonzero
helper only when that protocol is exact, canonical, bounded, nonempty,
hex/byte-count consistent, and allowed-ASCII. Malformed, extra-record,
non-ASCII, or oversize records remain generic fail-closed errors. Success
protocol behavior is unchanged. Synthetic coverage includes non-ASCII
backslash escaping, newline/control/path text, all caught exception classes,
oversize, leading-zero fields, and malformed/duplicate/trailing records.
Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
passed, one opt-in skip), 110 combined focused tests (109 passed, one opt-in
skip), and 208 full Python tests (207 passed, one opt-in skip).

## 2026-08-24 - Authenticated scoped capture-helper membership

**Confirmed controlled-run boundary:** One dummy scope run under
`ogc-large-ref-merge-20260824T112433Z-1169017-28712.service` returned status 1
after approximately 2.210 seconds with
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Authenticated detail was
`status=3` with
`observer prefix scan refused: /proc/1169127/environ has no scoped prefix identity`.
Read-only checks showed the unit was collected (`not-found/inactive/dead`,
empty cgroup), no matching process remained, and the preserved root was
`/tmp/ogc-scope-probe-4bk4b8h7`. The capture-helper attribution is an
**Inference** from the new descriptor helper; the historical 2.176-second
scanner cause remains **Unknown**. No additional membership-diagnostic probe
was run for that historical repair checkpoint.

**Confirmed static repair:** `scripts/observer-prefix-process-scan.py` now
accepts a helper identity only in scoped scan mode and validates its exact
PID/starttime, expected UID, held-cgroup membership, and direct parentage to
the authenticated runner PID/starttime. The capture helper derives and
revalidates its own identity before spawning the scanner, then passes the
pair; the scanner additionally proves it is the helper's direct child before
the census. Verify/signal paths reject helper-trust arguments; an unrelated
environment-less cgroup member still fails closed. Focused coverage is in
  `tests/test_observer_cgroup_scope.py` and scanner children still receive only
  the cgroup FD. The counts in this historical membership entry predate the
  coprocess framing repair; current counts are recorded above.

## 2026-08-24 - Dummy scope harness runtime-directory capability repair

**Confirmed controlled-run boundary:** One dummy scope run under
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service` returned status 1
after 2.156 seconds with the closed cleanup event
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Its authenticated scanner
detail was `status=2` with the reason `descriptor-bound runtime directory
identity is missing`. Read-only checks showed the unit was collected
(`not-found/inactive/dead`, empty cgroup), no matching process remained, and
the preserved test root was `/tmp/ogc-scope-probe-vexk6tce`. This is a
confirmed opt-in harness omission, not a scanner or game-runtime conclusion;
no additional probe was run for that historical repair checkpoint.

**Confirmed static repair:** After dummy setup, the opt-in harness now opens
the runtime directory, records device/inode identity, registers both the
authenticated cgroup and runtime descriptors with the lifecycle close list,
exports runtime identity, and launches its tracked child only through
`observer_close_sensitive_fds_in_child`. The parent retains both descriptors;
the trusted capture helper receives its explicit runtime/cgroup inputs, while
the scanner child receives only cgroup. `tests/test_observer_cgroup_scope.py`
covers the ordering, parent retention, external-child absence, and scanner
capability boundary. The source-order assertion is at
`tests/test_observer_cgroup_scope.py:709-725`, the behavioral descriptor
boundary is at `tests/test_observer_cgroup_scope.py:1001-1040`, and the
generated opt-in child path is at `tests/test_observer_cgroup_scope.py:1720-1737`.
At that earlier implementation checkpoint no real probe had yet been run; the
later approved retained-root result is documented above.

## 2026-08-24 - Descriptor-bound scanner output and authenticated detail

**Confirmed implementation:**
`tools/capture_observer_prefix_scan.py:1-476` creates the scanner capture as
an anonymous `O_TMPFILE` relative to the held runtime-directory FD, checks
unlinked regular-file/device/inode identity, and bounds scanner output to
65,536+1 bytes before exact held-FD readback. The lifecycle
`scripts/observer-process-lifecycle.sh:190-360` requires that FD identity and
has no pathname-based capture fallback. Missing identity fails closed.
Scanner child execution uses `close_fds=True`, passing only the authenticated
cgroup FD in scoped mode and none in unscoped mode; the helper retains the
held runtime FD only for its own anonymous capture.

The exact-prefix shell suite uses a bounded synthetic `/proc` view for owned
test processes, so unrelated host metadata cannot affect its deterministic
cleanup assertions. A held runtime-directory FD remains required in every
scan path.

**Confirmed synthetic evidence:**
`tests/test_observer_cgroup_scope.py:720-1100,1410-1450` covers held-FD
success, runtime-path replacement, unsupported/nonregular anonymous capture,
missing-FD refusal, trailing-newline and scanner-status limits, scoped cgroup
FD routing, and direct scanner-child reap. The previous authenticated
scanner-detail marker and byte-cap tests remain in the same suite. No probe or
runtime was launched for this synthetic boundary; the later approved harmless
retained-root probe is documented above.

**Confirmed validation hygiene:** A stale chain from an earlier incorrect
`bash tests/test_observer_prefix_process_scan.py` invocation was verified as
the project test command and its ImageMagick `import` child, not Wine/Proton
or a runtime descendant. Only that exact parent/child chain was terminated;
the intended `python3 tests/test_observer_prefix_process_scan.py` invocation
then passed 15/15. This is test-process cleanup evidence, not a Wine leak or
runtime observation.

## 2026-08-24 - Scope-probe failure evidence and diagnostic-preserving harness

**Confirmed runtime evidence:** Exactly one command ran at 2026-08-24
04:00:46 CDT:
`OGC_REAL_SCOPE_PROBE=1 python3 -m unittest
tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe -v`.
The transient unit was
`ogc-large-ref-merge-20260824T090046Z-1086123-10274.service`; it returned
status 1 in 2.177 seconds. Unittest stderr was empty. Journal evidence only
showed start, started, main exited status 1, and failed. Read-only postchecks
confirmed collection, no matching process, and no surviving temporary
artifact. This was a harmless dummy probe, not Proton/Skyrim evidence.

**Evidence limitation:** The failure stage is **Unknown**. The pre-repair test
asserted subprocess success before reading its test-owned diagnostic, and the
`TemporaryDirectory` cleanup erased that file when the assertion surfaced.
The result does not establish cleanup success or failure cause and was not
retried.

**Confirmed static repair:** The opt-in child now installs its EXIT diagnostic
immediately after entering the inner service and before sourcing helpers or
scope validation. The outer bootstrap path has no diagnostic trap and cannot
overwrite the inner record. The parent reads bounded no-follow regular-file
data with identity reattestation and strictly parses it before checking
subprocess status or leaving the temporary-directory context. Missing output
remains an explicit Unknown outer-bootstrap-versus-inner-writer boundary; it
is not synthesized as a bootstrap event. Phase/stage pairs are correlated.
Synthetic coverage includes scope-validation, cleanup, runtime-retain,
malformed/missing, replacement/oversize/nonregular, complete records, and
bounded exact-unit timeout cleanup. At that earlier repair checkpoint no real
probe had yet been run; the later approved retained-root result is documented
above.

**Confirmed separate prelaunch failure:** A later approved invocation failed
in 0.001 seconds before `Popen` could start anything because the harness passed
unsupported `capture_output` to `subprocess.Popen`. Read-only checks found no
child, transient unit, or process; the preserved `/tmp/ogc-scope-probe-zcsv2frg`
root contains only prelaunch artifacts and remains intentionally retained.
This is not runtime or cleanup evidence. The harness now uses explicit pipe
kwargs with a mocked regression; the corrected opt-in probe was subsequently
run under separate approval and is documented in the latest repair section.

**Confirmed separate dummy cleanup evidence:** One later approved experiment
reached the inner cleanup path under unit
`ogc-large-ref-merge-20260824T095316Z-1121275-8032.service` and returned status
1 after 2.176 seconds. Its closed diagnostic was exactly
`phase=runner-cleanup, stage=cleanup-prefix-scan, reason=scan-failed`; stderr
was empty. Read-only checks proved `LoadState=not-found`, inactive/dead state,
empty cgroup, and no remaining matching process. The preserved
`/tmp/ogc-scope-probe-e70zeezu` root contains only the test diagnostics and
dummy runtime. The precise scanner cause remains Unknown; this is not runtime
map evidence.

## 2026-08-24 - Cleanup ordering and external-FD capability repair

**Confirmed implementation:** `scripts/observer-process-lifecycle.sh:1-1277`
now reaps only tracked direct children already proven gone/zombie, using the
captured starttime and existing safe-reap boundary, before each exact prefix
scan. Live children are left for exact-prefix scanner ownership; changed or
unreadable identities fail closed. This prevents a just-signaled tracked
zombie with missing environment metadata from poisoning the final scan without
weakening arbitrary-process scanner rules.

**Confirmed capability boundary:** The runner registers a capped, unique list
of held directory FDs after each open and closes only those numeric FDs in
external tagged helpers, wineserver helpers, and the Gamescope/launcher child
immediately before exec. The trusted registry Python retains only its required
descriptor inputs; its Proton subprocesses explicitly use
`close_fds=True, pass_fds=()`. `tests/test_observer_cleanup_evidence.py:1-287`
proves a child cannot see a registered FD while its parent retains it and
checks the external-launch source contract.

**Confirmed schema repair:**
`tools/write_observer_cleanup_failure.py:1-225` now validates exact
`ALLOWED_REASONS_BY_STAGE` pairs; cross-stage reason combinations fail closed.

**Probe status:** The opt-in real cgroup probe was redesigned but deliberately
not executed in this repair turn. Its previous status-1 result remains
preserved evidence; the suspected zombie ordering cause is an **Inference**
until a separately approved probe with diagnostics passes. No runtime,
Proton, Skyrim, preserved-root removal, or unrelated process action occurred.

## 2026-08-24 - 0.3.67 cleanup-stage evidence checkpoint

**Confirmed implementation:** `scripts/observer-process-lifecycle.sh:650-783`
now records the first closed cleanup/runtime-retain stage and reason. The
runner's EXIT path at `scripts/run-oracle-large-ref-merge-isolated.sh:176-230`
reports that closed code and, only after a semantic admission succeeds but
cleanup/runtime retention fails, invokes
`tools/write_observer_cleanup_failure.py:1-225`. The marker uses the held
capture directory descriptor, exclusive no-follow creation, fsync, complete
readback, and directory-entry/held-directory identity re-attestation.

**Confirmed synthetic evidence:**
`tests/test_observer_cleanup_evidence.py:1-287` supplied the deterministic
marker, zombie-before-scan ordering, parent-retained/child-closed FD, and
preexisting-object/unlink/replacement/symlink coverage. That pre-coprocess
checkpoint collected 109 tests (108 passed, one opt-in skip); current
post-repair counts are recorded in the latest section. No package rebuild was
needed:
only shell/Python/tests/docs changed, so the existing 0.3.67 DLL/package
hashes remain the prior source-build attestations.

**Historical host-probe boundary:** One opt-in
`test_real_bootstrap_validate_and_hold_probe` invocation in this earlier
checkpoint created a temporary
non-Proton dummy child under one transient user-systemd service. It returned
status 1 with no captured stderr diagnostic, so it did not prove the complete
exact-env scan/cleanup/runtime-retain success path and was not retried. Read-only
post-checks found no matching transient unit/process. This does not classify
the prior stock admission run's status-1 cleanup failure; its runtime root
remains preserved and no runtime/modlist/fixture action followed.

## 2026-08-24 - 0.3.67 canonical stock-master contract

**Confirmed implementation:** The stock admission plan now requires five
exact full-plugin entries at indices 0 through 4:
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm`, plus zero loaded light mods. The admission validator and
stock `Plugins.txt` use the same sequence. Fixture A/B now uses the repaired
eight-plugin order (the same five masters plus `MergeMaster.esm` and the
ordered siblings), zero lights, and expected WRLD `05000800`; runtime
sibling-index recomputation remains explicitly gated to fixture cases and is
unproven until a live event.

**Evidence status before runtime:** The prior controlled refusal established a
loaded full plugin count of five, but not the names/order. The canonical
mapping was an **Inference/Hypothesis** before the separately approved runs
recorded below. The runner's
`target_input_sha256` remains the Skyrim.esm attestation only; it does not
attest all five base-master files. No runtime was launched for this
implementation milestone.

**Verification:** Focused admission/refusal/runtime-capture tests passed 47/47;
full Python discovery passed 167 tests (166 passed, one opt-in skip). Offline
Release, pinned-LZ4 Release, and Debug CTest matrices each passed 30/30. The
capped Windows package build used the four-job environment and
`cmake --build /work/build --target package_mod --parallel 4`; the fresh DLL
is 1,374,208 bytes with SHA-256
`c4be02371b1d1770153a2df3cf8dc2be1b2cef225f12dbd182f5fb9ea9a1a804` and the
0.3.67 package is 470,868 bytes with SHA-256
`a71ab08c8256eb75c0d4a0b456fbb935118c6a0493fd37fef051fd57c6a1f6f3`.
Shell syntax, compileall, focused lifecycle suites, and diff-check also
passed. These are source/build tests only; no runtime was launched.

**Earlier Confirmed runtime result:** One separately approved stock command,
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-fivebase01 stock`,
returned status 1 after 16 seconds. The preserved capture contains exactly one
validator-accepted `large-ref-merge-admission` record with status `blocked`,
reason `map-stability-unproven`, runtime `1.6.1170.0`, WRLD `00037EDF`, and
plugins at indices 0–4 equal to the canonical five. `admission.jsonl` SHA-256
is `a2a5e8d4a98b40abdeae2c529cdf66461d680a85d6e9324302de1f48bfa0ec75` and
`Summary.json` SHA-256 is
`7d65048b213f0b18fbae54b5d1b4fada0909b0206d1579d9fded10287972b3cf`.
The historical runtime root
`runtime/private/large-ref-merge-20260824T075628Z-1061771` remains preserved
because exact-prefix cleanup did not prove zero ownership. Registry setup
produced an exact installed-path row; its diagnostic SHA-256 is
`ceb204d3d4a6d43ba2546785522de5cb81d44467a8ef1b06ca9590af8e76d301`.
This confirms the stock five-plugin admission mapping only; it does not prove
map stability or any merge/attachment behavior. A later status-0 run with
retained-root finalization is recorded in the latest research entry; no
fixture run followed either stock attempt.

## 2026-08-24 - 0.3.66 controlled stock refusal run

**Confirmed runtime evidence:** Exactly one approved command was executed:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-refusal01 stock`. It
returned status 3 in 15 seconds. The runner found and the separate refusal
validator accepted exactly one `large-ref-merge-refusal` record with reason
`full-plugin-count-mismatch`, expected full-plugin count 2 and observed count
5. The record attests runtime `1.6.1170.0`, case `stock-solitude`, and WRLD
`00037EDF`; no admission, map, ready, or forbidden event was present.

The private capture preserved one normalized refusal and a deterministic valid
`RefusalSummary.json`; the successful `Summary.json` was absent. The exact
runtime root `runtime/private/large-ref-merge-20260824T073553Z-1049714` remains
preserved with raw GrassOracle/Gamescope, registry, and SKSE diagnostics. The
transient service was collected and the post-run audit found no project-owned
runtime process. This confirms the plugin-count refusal gate and observability
only. Five-plugin load-order identity, later gates, live map stability,
merge/filter/order, attachment, collision, and generation remain Unknown; no
fixture run was attempted. The smallest next experiment is a separately
approved load-order identity diagnosis.

## 2026-08-24 - 0.3.66 structured kDataLoaded refusal diagnostic

**Confirmed implementation:** `src/LargeReferenceRuntimeCapture.cpp:1-820` now
returns a bounded `ValidationFailure` from each normal pre-map gate and emits
one separate schema-1 `large-ref-merge-refusal` record at info level. The
closed reasons distinguish runtime/environment identity, data-handler and
plugin count/entry/name/index gates, WRLD/CELL availability/readability/form
identity, and large-reference storage readability. A refusal includes the full
runtime/hash/case/worldspace attestation only after those values have passed
their own checks; an `environment-runtime-identity` refusal must omit every
identity field, while every other structured reason requires the complete
identity set. Allocation and unknown-exception paths are literal fallback-only
diagnostics, not structured refusal reasons. The map-stability gate still emits only
the existing blocked admission event and does not call the refusal emitter.

**Confirmed validator/runner boundary:**
`tools/validate_large_ref_refusal.py:1-286` accepts exactly one prefixed or held-FD
refusal record, schema 1, exact keys/types, closed reason/detail combinations,
bounded count/index values, and expected identities. It rejects admission,
ready/map/capture content, duplicate/mixed events, booleans as integers, and
unknown fields. `tests/test_large_ref_refusal.py:1-389` covers these cases,
including valid deterministic summary JSON and unlink/replacement rejection.
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` validates a
refusal with the separate tool, writes only `refusal.jsonl` plus deterministic
valid non-success `RefusalSummary.json`, re-attests both held objects after
summary creation, preserves raw diagnostics, and returns
status 3 instead of waiting for the outer polling cap. This path does not
create the admission `Summary.json` and does not promote a refusal to map
evidence.

**Confirmed safety boundary:** `RunCapture`/listener installation remain
`noexcept`; allocation/unknown exception paths use only the existing literal
`OutputDebugStringA` fallback. Structured logger construction is confined to
the normal caught path. No Skyrim/Proton runtime was launched for this source
and test milestone; the prior no-event stock result remains launcher/plugin-
start evidence and is not retroactively classified as a refusal.

**Confirmed verification:** Focused refusal/admission/runtime-capture coverage
passed 45/45; full Python discovery passed 165 tests (164 passed and one
opt-in skip); offline Release, pinned-LZ4 Release, and Debug CTest matrices
each passed 30/30; compileall, tracked shell syntax, and diff-check passed.
The capped Windows Release package build produced the fresh 0.3.66 artifacts
recorded in `docs/build-report.md`. An existing BUILD_TESTING Windows cache
could not compile its tests because its imported configuration lacked the C++
standard include path; a fresh pinned-toolchain BUILD_TESTING configure then
compiled all 34 Windows targets, including hook/observer and fixture test
executables. Cross-built PE tests were not executed on Linux. The changed
plugin/package target compiled and linked successfully. No runtime was
launched.

## 2026-08-24 - Scoped transient launcher ownership boundary

**Confirmed implementation:** Before any capture/runtime directory creation or
Proton invocation, `scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`
re-execs through a unique user-systemd transient exec service. On the pinned
systemd host, `--scope --wait` is rejected as an invalid combination; the
tested equivalent is `--service-type=exec --wait --collect` with
`KillMode=control-group` and a finite stop timeout. The inner process proves a
single unified cgroup at the exact generated unit path below the current
user's `app.slice`; malformed, nested, Steam/Faugus/terminal, or unavailable
manager state fails before Proton. The cgroup validator and component-safe
held-directory path are in `scripts/observer-cgroup-scope.py:1-171` and
`scripts/observer-cgroup-scope.sh:1-103`.

**Confirmed cleanup boundary:** The runner holds the cgroup directory's
device/inode and passes its descriptor identity to
`scripts/observer-process-lifecycle.sh:1-1277` and
`scripts/observer-prefix-process-scan.py:1-843`. Scoped scan/verify/signal
enumerates only bounded unique PIDs from the held `cgroup.procs`, proves
membership before and after pidfd opening and exact UID/starttime/two-variable
prefix identity, and signals only through the already-held pidfd. Global
scanner behavior remains available to legacy runners; scoped mode has no
external-partial heuristic and treats inside-cgroup foreign-UID,
malformed/partial data as an error. Prefix initialization and registry setup use
finite tagged-helper
observation; timeout leaves exact evidence/root state for scanner cleanup.

**Confirmed synthetic evidence:** `tests/test_observer_cgroup_scope.py:1-2651`
proves outside-cgroup unreadable processes are not inspected, inside-cgroup
missing/partial/foreign-UID identity and membership migration fail closed, bounded
short-read accumulation, unit/path validation, inherited-scope rejection,
timeout-helper suppression, and bootstrap ordering. The one opt-in host probe
returned status 1 without preserving its test-owned marker because the
pre-repair parent asserted before reading it; the failure stage remains
Unknown and no additional probe was run for that historical repair checkpoint.
No Skyrim/fixture runtime was launched,
no preserved root was removed, and no unrelated process was signaled. The
previous no-game result remains a no-admission/launcher-start unknown; this
checkpoint does not promote it to runtime evidence.

The pre-coprocess full Python discovery collected 207 tests (206 passed, one
opt-in real-probe skip); at that pre-probe checkpoint the redesigned transient
cgroup probe had not yet been rerun after diagnostic repair. An earlier
non-runtime discovery attempt initially had one
existing deadline-sensitive ownership-test error; its immediate rerun passed
190 tests (189 passed, one opt-in skip). That is separate from the
2.177-second real probe, whose stage remains Unknown and is not classified as
deadline-sensitive.

**Confirmed timeout-proof repair:** The test-only service cleanup accepts
`is-active` rc=4 only when a successful exact multi-property query returns the
allowlisted collected state (`LoadState=not-found`, inactive/dead, empty
cgroup), followed by an exact load-state query. Delayed collection is
boundedly retried; transport, manager, malformed, and unexpected-state results
fail closed. The direct `systemd-run` client is independently reaped with
bounded communicate/terminate/kill steps. Client termination is not treated
as proof of service collection.
Existing global
collision-prefix cleanup remains intentionally fail-closed; its host-side
real-`/proc` test can be blocked by an unrelated unreadable process metadata
entry, and no process action is permitted to bypass that boundary. The scoped
runner does not inspect such outside-cgroup entries.

## 2026-08-24 - 0.3.65 admission-only runtime proof

**Confirmed implementation:** `src/LargeReferenceRuntimeCapture.cpp:1-820`
still refuses every live `BGSLargeRefData`/`BSTHashMap` traversal. After exact
runtime/hash/WRLD validation it now verifies loaded plugin identities and
indices through the pinned CommonLib data-handler APIs and requires zero loaded
light mods. The historical 0.3.65 stock assumption was exactly Skyrim.esm and
Update.esm; 0.3.67 supersedes it with the canonical five-master hypothesis.
Fixture A/B requires the repaired exact eight-plugin order: five canonical
masters plus `MergeMaster.esm` and the ordered sibling pair, with zero lights
and expected WRLD `05000800`; these fixture identities remain unproven until a
live admission event.
Fixture admission derives order-specific runtime IDs for all three
sibling-created exterior cells and validates XCLC coordinates and worldspace
provenance only after full object/runtime-data/exterior-pointer readability
checks.

**Confirmed schema boundary:** A separate
`large-ref-merge-admission` event is emitted only on the validated path with
`status=blocked`, `reason=map-stability-unproven`, runtime/case/worldspace,
hash identities including runner-attested `target_input_sha256`, and
fixture-cell identities. It has no `maps`
field. `tools/validate_large_ref_admission.py:1-347` and
`tests/test_large_ref_admission.py:1-1028` reject duplicate/multiple events,
ready/map events, wrong case/order/hash/worldspace, and malformed fixture
cells. The event is admission evidence only; map stability, merge, attachment,
collision membership, and generation remain **Unknown**.

**Confirmed harness-parity repair:** The admission runner now validates the
explicit Steam client root (default
`/var/home/luke/.local/share/Steam`), holds its device/inode identity, and
passes `STEAM_COMPAT_CLIENT_INSTALL_PATH` with that root to every Proton call.
The selected Proton root and both binaries are separately real-file and hash
checked. After fresh-prefix containment and process-ownership scope proof, a
descriptor-confined `reg.exe add` sets the dedicated prefix's Skyrim
`installed path` to the Windows overlay and a bounded `reg.exe query`
readback must contain that exact path before Gamescope launch. The normal
Steam Skyrim compatdata path is only overlap-guard scope and is never a write
target. Readback parses exactly one value row named `installed path` with type
`REG_SZ`; value name, type, and payload are compared case-sensitively, with no
traversal, prefix/suffix, duplicate, or alternate-case payload accepted.
Focused source/behavior tests cover client-root propagation, registry ordering,
confined output, exact-row parsing, and add-failure short-circuit. The divergence from
the previously used admission harness is **Confirmed** by source comparison;
whether it caused the prior no-event result remains **Unknown** and is not
claimed.

**Confirmed registry observability repair:**
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` now creates exact
constant bytes for `query-installed-path.cmd` under the held
`C:\ogc-registry` directory and invokes it through
`cmd.exe /d /s /c call`. The script preserves the full key/value operands and
redirects both streams to the fixed `C:\ogc-registry\installed-path-query.txt`
path; the expected overlay is not interpolated into Windows command text. The
Unix side opens all prefix components with `O_DIRECTORY|O_NOFOLLOW`, holds the
pre-created script/output objects, validates their device/inode/regular-file/
size/content state, decodes and checks one exact case-sensitive row, then
copies only validated bytes to the held runtime diagnostic. Outer Proton
stdout/stderr is not parsed. Focused behavior tests in
`tests/test_large_ref_admission.py:1-1028` cover UTF-16 success, fixed argv and
script bytes, query nonzero, preexisting script symlink, missing output,
symlink replacement, malformed rows, and path mismatch.

**Confirmed cleanup-classification narrowing:**
`scripts/observer-prefix-process-scan.py:1-843` still requires exact normalized
`WINEPREFIX` plus `STEAM_COMPAT_DATA_PATH` before any signal and still uses
pidfd-only dispatch. It now ignores a single normalized ownership variable
only when the process is clearly non-Wine, its cwd is definitely outside the
owned runtime, and that value is outside the runtime. Likely-Wine, runtime-cwd,
in-scope, malformed, unreadable, duplicate, and uncertain metadata remain
fail-closed. Synthetic coverage is
`tests/test_observer_prefix_process_scan.py:1-348`; admission coverage is
`tests/test_large_ref_admission.py:1-1028`.

**Confirmed host cleanup boundary:** A read-only scan of the already-preserved
failed stock root still refused cleanup on unrelated unreadable
`/proc/3089/environ` and returned status 3. No process was signaled or removed.
This is the intended fail-closed unreadable-metadata behavior; the new
external-partial exemption is established only by deterministic synthetic
fixtures, and no runtime causality is claimed.

**Confirmed runner boundary:**
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` polls the exact fresh
prefix for one validated admission while the launcher is still active. It then
uses the existing bounded pidfd cleanup state machine rather than waiting for
Skyrim to exit naturally. Stock is the only first runtime candidate; A/B is
gated on stock event and cleanup success.

**Confirmed runtime outcome (inconclusive launch/plugin-start evidence):** The
approved effective command was
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-runtime-final stock`.
It returned status 1 and produced no admission event: the preserved capture
has no `admission.jsonl`, `Summary.json`, or `GrassOracle.log`; the preserved
root's `skse64.log` is empty and `skse64_loader.log` reaches only
`launching`. Exact-prefix cleanup refused an ambiguous process identity while
scanning `/proc`, so the root and capture were retained. An unrelated
Faugus/Proton process and Proton `wineserver`/`winedevice` processes were
observed and left untouched. No fixture A/B run was started. A prior
polling-error defect had invoked the non-executable validator and reported
`Permission denied`, but the current runner uses `python3` and propagates
extraction/validation failures. The later parity-gated attempt is recorded
below; runtime admission therefore remains **Unknown**.

**Confirmed output binding repair:** The poll keeps the newly-created
`admission.jsonl` descriptor open and passes it to
`tools/validate_large_ref_admission.py` via `--admission-fd`; the validator
reads that object directly rather than reopening the pathname. The poll
re-attests the directory entry's device/inode before and after exclusive
summary creation. An adversarial unlink test rejects the run and creates no
summary; this output-binding repair itself required no runtime launch.

**Confirmed fresh parity-gated outcome:** Exactly one new stock command was
run after the Steam-client/registry parity repair:
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T044924Z-parity stock`.
It returned status 1 during dedicated-prefix registry setup, before
Gamescope/Skyrim launch. The preserved bounded registry output contained only
Proton diagnostic text and no accepted exact `installed path` row. No admission,
map, ready, or game log event was emitted. Exact-prefix cleanup refused
ambiguous process metadata (`/proc/954022/environ`), so the exact fresh root
`runtime/private/large-ref-merge-20260824T044924Z-969631` and capture remain
preserved. This is **Confirmed** harness failure and **Unknown** as to its
relation to the earlier no-event attempt; it is not evidence about Skyrim
plugin admission. No fixture A/B run or retry was made.

**Confirmed single approved current-run outcome:** The exactly-once command
was
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-approved01 stock`.
It returned status 1 after dedicated-prefix setup, before any validated
Gamescope/Skyrim launch. The capture has only an empty `proton-logs`
directory; there is no `admission.jsonl`, `Summary.json`, `GrassOracle.log`,
`skse64.log`, or `gamescope.log`. The preserved runtime root is
`runtime/private/large-ref-merge-20260824T061012Z-1010861`; its only bounded
registry query artifact is 25 bytes with SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`, and it
decodes as `reg: Invalid system key.\r\n`. That direct Windows-side
diagnostic is **Confirmed**; the precise cmd/Wine parsing mechanism remains
**Unknown**. No accepted registry row exists. The run therefore establishes a
pre-launch registry/readback failure boundary only; it does not establish
plugin admission, map stability, or any map/merge behavior. No retry or
fixture A/B run was made. The transient observer unit was collected and a
read-only post-run process audit found no matching project-owned
Skyrim/Proton/Wine process; the preserved root was not removed.

**Confirmed fixed-batch stock outcome:** Exactly one new command was run with
default runner settings:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-registrycmd01 stock`.
It returned status 1 after the default 1200-tick admission poll in
1,229.559 seconds. The descriptor-created
`query-installed-path.cmd` was 187 bytes with SHA-256
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`. Its
253-byte query output and copied `registry-installed-path.txt` matched with
SHA-256 `4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558`;
the bytes decoded to exactly one `installed path`/`REG_SZ` row whose payload
matched the expected overlay. This is **Confirmed** evidence that the fixed
registry setup cleared. The launch then produced bounded SKSE, GrassOracle,
and Gamescope logs but no admission or summary output; no validator result
exists because no admission record was extracted. The runtime root
`runtime/private/large-ref-merge-20260824T062951Z-1019787` and capture
`captures/private/large-ref-admission-stock-20260824T-registrycmd01` remain
preserved. No fixture/retry or map evidence was obtained; no matching
project-owned process or transient unit remained in the read-only audit.

## 2026-08-23 - 0.3.64 WRLD RNAM runtime-map capture implementation

**Confirmed synthetic contract:** `offline/src/LargeReferenceRuntimeCapture.cpp:1-413`
serializes three bounded map views with both raw iteration order and canonical
sorted content. It rejects identity mismatch, unreadable entries, impossible
duplicate keys, non-contiguous iteration, cap overflow, malformed hashes, and
oversized output before publishing JSON. The phase label is explicitly
`kDataLoaded-read-only-before-cell-attachment`; it records the intended mode
boundary, not proof of engine-wide attachment timing.

**Confirmed runtime admission boundary:** `src/LargeReferenceRuntimeCapture.cpp:448-583`
validates module/runtime/worldspace identity and the complete WRLD object before
any member access, then returns the allocation-safe
`map-stability-unproven` refusal. No live `BSTHashMap` iterator is used: current
source evidence does not prove node lifetime or kDataLoaded thread ownership.
The runtime environment hash fields are shape-validated only; source and
overlay hashes are attested by the isolated runner, not computed by the plugin.
Failure paths use only preselected literals and `OutputDebugStringA`.

**Confirmed fixture/parser contract:** `tools/generate_large_ref_fixture.py:1-459`
generates byte-deterministic TES4/WRLD/CELL/REFR records for seven cases and
two legal sibling load orders, with top-level STAT/WRLD type-0 groups, type-1
world children, type-4/5 exterior blocks, CELL followed by sibling type-6
children, XCLC coordinates, and persistent/temporary type-8/9 reference
groups. Sibling WRLD overrides use raw master-slot ID `00000800` and resolve to
`MergeMaster.esm`; newly-created sibling CELLs use their current-plugin slots.
`offline/tests/LargeReferenceFixtureParserTests.cpp:1-314` re-parses every
generated plugin through the production PluginScanner, TES4 decoder,
FormIdResolver, and winning-record resolver for both A/B orders. The
independent hierarchy validator at
`tests/test_large_ref_runtime_capture.py:24-225` checks labels, nesting,
XCLC-derived group coordinates, TES4 HEDR/master fields, and WRLD DATA. The
generator's pre-write bounds walker is not the semantic legality oracle, and
engine acceptance remains Unknown.

**Confirmed pinned schema evidence:** Mutagen commit
`0188012c607ce8bb283d2704400d37737f089134` defines the Skyrim master flag in
`SkyrimModHeader.cs:1-19`, TES4 HEDR version/count/next-ID fields in
`SkyrimModHeader.xml:23-29`, the one-byte non-nullable WRLD DATA Flags field in
`Worldspace.xml:3-29`, and signed floor-derived exterior block/sub-block
coordinates in `Extensions/WorldspaceExt.cs:26-74` (URLs are pinned in
`docs/SOURCES.md`). These support the synthetic bytes; optional WRLD defaults
and engine load acceptance remain Unknown.

**Confirmed offline validation:** the focused C++ contract passed under strict
g++, the production parser/resolver validator passed both A/B fixture orders,
the offline Release build passed all 30 registered CTests, and the focused
Python suite passed 9/9; full Python discovery passed 103/103. The pinned
Windows package was rebuilt with
`CMAKE_BUILD_PARALLEL_LEVEL=4`, `VCPKG_MAX_CONCURRENCY=4`, and
`cmake --build ... --parallel 4`.

**Inconclusive historical diagnostics:** two fresh stock Solitude runs used a
pre-repair direct-loader harness under Proton 10.0. Both prefixes initialized
and the launcher exited without a ready `large-ref-merge` event; no fixture A/B
order run was attempted. The second private
diagnostic directory is
`captures/private/large-ref-stock-failure-20260824T020004Z` and retains only
the bounded Proton startup text. The exact runtime roots were each scanned by
the pidfd cleanup path, proved zero matching processes, and removed. Native
runtime map contents, merge precedence, and attachment effects remain
**Unknown**; this is launcher-environment non-evidence, not proof of an empty
map or native loader failure. At this 0.3.63 checkpoint the repaired headless
runner had not been launched.

## 2026-08-23 - 0.3.63 fixture-first owner-thread VEH implementation

**Confirmed synthetic/native build result:** The new fixed-capacity observer
core is implemented in `src/OwnerThreadVehObserver.h:1-315` and
`src/OwnerThreadVehObserver.cpp:1-676`. It plans exactly two free local
execute slots, restores the full DR0-DR3/DR6/DR7 state (DR4/DR5 are
intentionally not represented as Windows `CONTEXT` values), preserves
unrelated DR7 controls and unowned DR6 status while armed, and captures a
bounded 13-pair corpus. Owned duplicate,
out-of-order, capacity, invalid-context, and reentrant traps are normalized by
clearing only the assigned DR6 bit and setting RF; no sample is published for
those rejections. Retained-disabled/fault state uses the same no-sample
normalization so an unproven stale breakpoint cannot escape as an unhandled
exception.

**Confirmed Windows-target build:** `src/OwnerThreadVehObserverWindows.h:13-116`
and `src/OwnerThreadVehObserverWindows.cpp:11-649` provide the controller
thread, finite request completion/acknowledgement, exact owner TID checks,
preliminary snapshot/resume for `Prepare`, controller-owned suspend/context
transactions, singleton CAS-before-VEH registration, and bounded early-entry
drain after removal. `tests/OwnerThreadVehFixture.asm:1-31` is an ordinary
unwind-described MASM fixture; `tests/OwnerThreadVehFixtureTests.cpp:1-336`
and the static request protocol contract at
`tests/test_owner_thread_veh_request_contract.py:1-87` check controller/owner
separation, singleton rejection, exact two-site RIP
and RSP relationship, repeated samples, unarmed worker isolation, unrelated
single-step pass-through, and disarm restoration. The pinned clang-cl
BUILD_TESTING target compiles and links with no more than four jobs. A fresh
exact-prefix Proton 10.0 diagnostic reached all 13 calls and disarmed cleanly,
but the instrumented fixture exited status 1 (expected fail-closed
assertions): its fixture-only lower-priority fallback saw 26 exact
entry/post traps whose delivered DR0-DR3/DR6/DR7 values were all zero, so the
strict observer correctly rejected them and published no samples. This is a
Proton compatibility blocker, not native-Windows proof. The single approved
pidfd cleanup invocation returned `cleanup=0`, proved zero exact-prefix
processes, and removed only that root; unrelated process identities were not
signaled.

**Confirmed host tests:** `tests/OwnerThreadVehObserverTests.cpp:1-659`
passes strict normal and NDEBUG builds, including slot planning, DR7/DR6
preservation, operation-specific rollback injection, retained handler
normalization, capacity, duplicate, and out-of-order cases.

The armed image clears only the two selected sticky DR6 status bits, preserves
unowned DR6 status, and disarm readback proves the complete original DR6 is
restored. Windows builds also statically reject a `CONTEXT` larger than the
fixed raw capture storage or `uint16_t` size field. Disarm first verifies the
exact armed image; an external debug-register change retains the handler and
fails closed as `context_changed_before_disarm`. The disarming transition
counts handler entry before admission, then rechecks that count while the
owner is suspended before restoring debug state; an active entry causes a
bounded resume/drain/suspend retry. Exact owned traps arriving during the
transition are consumed without samples, while wrong-thread/status events
continue search. A pre-write arm mismatch never writes the stale prepared
context, and rollback/disarm diagnostics preserve the first concrete
write/readback/resume failure. Zero-timeout requests are rejected before
publication; after `SignalObjectAndWait` publishes a request, timeout or wait
failure terminates rather than canceling a Boolean request that could be
reused by a retry.

**Confirmed primary-source diagnosis:** The Proton release page identifies tag
`proton-10.0-4b` with abbreviated release commit `e91ca2b`; the exact installed
binary patchlevel and embedded Wine revision remain **Unknown**. At Valve Wine
revision `b8fdff8e1f855b5276ec4ddca0f31b2792554322`,
`dlls/ntdll/unix/signal_x86_64.c:400-430,810-850,940-970,1030-1060,1140-1165,1365-1395,2255-2285`
separates cached debug-register state from signal RIP/RSP and exception
address construction. `server/ptrace.c:450-530` reads/writes host debug
registers, while `server/thread.c:1900-2020` handles remote context requests;
Wine's exception test expects DR6 B0 for a hardware breakpoint and BS for TF
(`dlls/ntdll/tests/exception.c:2875-2920`). `WINEDEBUG` is logging config,
not a register-delivery contract (`dlls/ntdll/unix/debug.c:165-195`). This is
consistent with, but does not uniquely prove, a remote-arm/owner-cache split
behind the zeroed Proton VEH fields. No owner-TID/RIP/armed-state predicate can
safely disambiguate TF/debugger/other-DR causes. The next decisive experiment
is native Windows versus the exact installed Proton binary, with one-site
remote-arm/self-arm and TF controls under WINEDEBUG unset/+seh.

**Unknown/prohibited:** This fixture-first observer is not wired into
CollisionProbe or Skyrim and no helper ABI, arithmetic, or exact-three runtime
capture is accepted. Debug-register virtualization, debugger/anti-cheat
interaction, general/other Proton versions, production-context behavior, and
Skyrim task-thread ownership remain Unknown.

## 2026-08-23 - 0.3.62 runtime observer admission checkpoint

**Confirmed:** The generated Windows context cave is not runtime-admitted.
`ValidateRuntimeObserverAdmission` returns the distinct
`unwind-metadata-unproven` reason, and the platform-neutral
`RuntimeObserverInstallGate` used by `WindowsContextObserver::Install` rejects
before cave allocation, thread suspension/quiescence, patch writes, callback
publication, and sampling. The narrow CollisionProbe ABI path invokes the same
gate before publishing observer state. Focused tests pass a mutation callback
and prove it is never reached on rejection.

The existing bounded RIP-relative relocator and transactional restore behavior
remain **Confirmed synthetic groundwork**, not runtime helper ABI evidence.
Schema 20 exact-three capture and arithmetic promotion remain prohibited. The
replacement architecture is a **Hypothesis**: two owner-thread execute
hardware breakpoints handled by a minimal allocation-free VEH, installed and
restored by a controller thread while the owner waits at a lock-free event
handshake. It must save/restore Windows-exposed DR0-DR3/DR6/DR7, require two
free slots, pass unrelated
exceptions through, and retain an atomically disabled process-lifetime state
after failed handler removal. No implementation or runtime launch was done.

Lifecycle evidence remains bounded: `SKSEPluginLoad` registers the message
listener, but the observer is not installed at plugin load;
`kDataLoaded` queues `RunDemand`/`RunCapture`; `CaptureModel` contains the
retained design-only observer install/sample/disarm sequence on the task
stack. “Main thread” and single-task-thread exclusivity are
**Inference/Unknown**.
Microsoft's SetThreadContext/GetThreadContext documentation makes self-targeted
thread context mutation invalid or unpredictable, so the replacement requires
a controller thread. Pinned upstream sources are recorded in `docs/SOURCES.md`:
SKSE commit `6498c52871859c92ab584ab97112f798b409698d`,
`Hooks_Threads.cpp:313-360`, and CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `Interfaces.cpp:1149-1169`.

**Confirmed cleanup smoke:** One clean Proton 10.0 `cmd.exe /c exit` run used
fresh root `runtime/private/abi-observer-smoke-clean-814627`; ownership
variables were confined to the Proton/tracked helper children. The single
cleanup invocation accepted an idle `wineserver -k` advisory nonzero after its
exact scanner proved zero owned processes, and guarded removal removed only the
fresh root. Unrelated WINEPREFIX/compatdata identities were unchanged. The
earlier parent-export harness attempt is non-evidence. This is bounded lifecycle
evidence, not universal Proton behavior and not runtime ABI evidence.

## 2026-08-23 - Exact-prefix Wine cleanup state machine

**Confirmed incident:** An isolated collision-runner cleanup left 44 long-lived
`winedevice.exe` descendants associated with project-owned
`runtime/private/collision-loader-*/compatdata` prefixes. Several had deleted
working directories. No Skyrim or GrassOracle process was active when the
incident was audited; the verified project-owned PIDs were terminated with
TERM/KILL and the current matching-process count is zero. The prior fire-and-
forget `wineserver -k` plus unconditional runtime-root deletion was not a safe
cleanup proof.

**Confirmed implementation:** `observer-process-lifecycle.sh` now validates
the exact runtime/data/prefix scope, tags the launcher, external observers, and
exact configured Proton `wineserver -k`/`-w` helpers with both canonical
ownership variables, and observes each direct child only for a bounded period.
No direct lifecycle wait sends TERM/KILL. The scanner scans `/proc` for
same-UID processes whose normalized `WINEPREFIX` and
`STEAM_COMPAT_DATA_PATH` both match the saved dedicated paths. Every TERM/KILL
signal invokes the helper's pidfd mode, which opens a pidfd before final
PID/starttime and exact environment revalidation and sends only through that
held descriptor. A PID
reuse cannot retarget the signal; pidfd absence or any ambiguity returns
nonzero. Remaining exact matches escalate from TERM to KILL within fixed
deadlines. The runner's trap and normal paths are idempotent, preserve
evidence on cleanup failure, and call a second exact zero-process proof before
removing `runtime_root`. A same-UID runtime-cwd candidate with mismatched or
missing ownership variables is an ambiguity that blocks the scan; a complete
different-prefix process whose cwd is outside the runtime remains unrelated.
All post-KILL observations are bounded and call `wait` only after a gone or
zombie proof, so a D-state/nonexiting child cannot stall cleanup indefinitely.

**Confirmed validation:** Project-owned shell tests pass for successful `-k`/
`-w`, delayed service exit, TERM-ignoring bounded observation, no-signal
helper/observer/launcher regressions, deleted-cwd residue,
unrelated-prefix survival, bounded wineserver failure, runner pre/post-prefix
state, idempotence/reentry, abnormal cleanup, and existing collision-mode/
ownership guards. Scanner tests cover exact matches, unrelated paths, deleted
prefix paths, duplicate variables, unreadable data, pidfd ordering, starttime
mismatch, ESRCH-after-validation, unsupported pidfds, and unrelated-prefix
non-signaling. One fresh project-owned Proton prefix ran only `cmd.exe /c
exit`; bounded cleanup removed that exact runtime root and left no matching
Wine descendants. This smoke does not establish universal Proton or Wine
behavior and does not authorize a Skyrim/runtime ABI experiment.

**Unknown/remaining boundary:** Processes with unreadable `/proc` metadata are
never signaled unless exact ownership is established; Wine-like or runtime-cwd
ambiguous candidates fail closed. Unrelated protected user processes are not
name-killed. Universal cleanup behavior across Proton versions and host proc
policies remains Unknown.

Implementation references are pinned in `docs/SOURCES.md` under version 0.3.62.

## 2026-08-23 - Bounded RIP-relative helper-entry relocation

**Confirmed synthetic result:** The context observer now admits only complete
straight-line x64 instructions and a fixed-capacity RIP-relative data
relocation plan. Each supported operand must expose one normal encoded signed
disp32 field, use 64-bit RIP addressing without an index or FS/GS segment,
resolve with their complete operand byte range inside the caller's audited
module, and retain the same absolute target after relocation. Relative
calls/branches, returns, truncated
decodes, unsupported address forms, outside-module targets, and new disp32
overflow fail closed. The prepared-site contract re-decodes the original and
compares the concrete plan and relocated bytes at the actual copied address;
the Windows cave rechecks the actual written bytes and flushes the complete
generated cave. No caller boolean can bypass these checks.

**Confirmed synthetic integration:** A stack-adjustment plus RIP-relative-load
boundary is admitted only at its first complete instruction boundary, while a
relative call selector admits no candidate. The helper/post site selector now
calls `AnalyzeDisplacement` before `ValidateSnapshot`; no raw helper bytes or
runtime capture were added. The Zydis 4.1.1 category audit found the
documented non-NONE branch types are CALL/COND_BR/RET/UNCOND_BR; explicit
INTERRUPT, UINTR, SGX, VTX, SYSCALL/SYSRET, and SYSTEM rejection remains
defense in depth, including UIRET whose branch metadata is NONE. The
fail-closed policy also mirrors `RefrTransformControlFlow.cpp:112-139,366-376`:
CET is rejected except ENDBR32/64, as are UD0/UD1/UD2, IRET/IRETD/IRETQ,
RSM, and XBEGIN/XEND/XABORT. IP/EIP-relative address-size forms are
rejected before the RIP-only path. Synthetic UD2, CET INCSSPD, XEND, and
XABORT tests pass; the other explicitly enumerated mnemonics remain covered
by policy but are not claimed as separate fixtures.

**Hypothesis/Unknown:** The pinned helper's relocated constant-load semantics
are not runtime-observed here. ABI ownership, arithmetic, SIMD association,
and production behavior remain Unknown; no Skyrim process was launched.

Implementation references are pinned in `docs/SOURCES.md` under version 0.3.62.

## 2026-08-23 - Schema-20 helper observer design boundary

**Confirmed diagnostic boundary:** The first schema-20 ABI run was rejected
before installation and is **non-evidence**; its private log reports that no
relocation-safe boundary was available and retains no ABI fields. The new
normalized diagnostic classification maps the helper-entry failure to pinned
RVA `0xA89B70`, reason `displaced-instruction-unsafe`. A separate window-only
pine04 diagnostic captured exactly 16 lines for each of the SetRotation
implementation, target/post window, and quaternion-helper window. Private
inspection establishes that helper entry begins with a stack adjustment
followed by a RIP-relative SIMD load, which the relocation validator must not
copy. The post-call RVA `0xBE6603` begins on a 7-byte straight-line SIMD
boundary. This identifies the current safe hook boundary without publishing
runtime bytes.

**Confirmed:** The schema-20 contract adds bounded, normalized helper entry and
post-call fields for exactly 13 controlled SetRotation samples. C++ and Python
validators require the existing exact pine04 SetRotation/helper identity,
accepted entry/exit counts, exact normalized RVAs, bounded role masks, and
complete finite arrays; absent fields remain zero and other fixtures fail
closed. Focused tests cover wrong return identity, unknown role bits, partial
presence, and malformed schema fields.

**Hypothesis:** Through an exact helper-entry observer and verified post-call
site, register/XMM snapshots could identify ABI ownership.

**Unknown/blocker:** No schema-20 ABI runtime capture has been accepted.
Windows Release compilation is **Confirmed** by the pinned container build,
including the post-restore patch-range scope fix. Independent review of
quiescence/thread-set stability, readable `[RSP]` return validation, full-range
source snapshot binding, and failed-restore lifetime safety remains required
before any runtime launch. ABI, arithmetic, and production behavior remain
unsupported.

Implementation references are pinned in `docs/SOURCES.md` under schema 20.

## 2026-08-23 - Schema-19 finite SetRotation discriminator corpus

**Confirmed design:** The development-only observer calls only the already
verified SetRotation target, resets to identity before each sample, records
complete 3x4 matrix columns plus separate translation, and restores the
original matrix exactly. The ordered corpus has 13 finite inputs: the six
schema-18 controls plus reviewed Z-negative, negative-W, sign/component
permutation, norm/layout, W=0, and norm-above-one controls. C++ and Python
contracts use the same input bits and reject malformed, partial, nonfinite,
unstable, or unrestored records.

**Confirmed exact-three result:** Three fresh final-source pine04 processes
agree on semantic digest
6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0 and
normalized-summary SHA-256
23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78. The
final-source DLL is 1,302,016 bytes with SHA-256
022a76b11f113ff2190a288d36295b206ec7b14ff3f734407f459a9d0e4946ae; the
444,488-byte package has SHA-256
90a5c1abca4fe43a2c5c2b98dcee2dd237da91de27cf064d6f912d0c1ae63fd3. The
three accepted log SHA-256 values are
4f381990e5668d1f596b5640a2fc82c683a7ce0caba0dc97d91a5c93185ca19b,
211485e02cc739296f3b4a45ee59cbd9de34a1e042f8dc91e94cd56ae2e6ff92, and
0b4977ffc533716561e650a0843956b9df97eefc2ed461cfeeea2eeb6a380cf3. A
separate pine05 process has the experiment absent, with log SHA-256
7c88e176872960b1d4a6a87396cf2936b95aa34cc2ae38028c2a0333791f2c9c,
confirming fixture gating.

**Confirmed bounded comparison:** Private normalized-field comparisons keep
named aggregate candidates separate. Separate-rounded conventional diagonal,
normalize-first, transpose, and normalize-first-transpose candidates match
124/156, 84/156, 72/156, and 67/156 matrix lanes respectively. These are
candidate-output separation results only; no result attributes arithmetic to
helper RVA 0xA89B70. For example, separate-rounded sample 1/lane 3 predicts
00000000 versus observed BF7FFFFF, while normalize-first sample 5/lane 0
predicts 3E2FD6A0 versus observed 3E3851EA.

**Unknown boundary:** Helper ABI, register ownership, SIMD lane association,
hidden branches, FTZ/DAZ state, normalization policy, operation ordering, and
general domain remain Unknown. No standalone routine or production provider,
collision, or CGID behavior is promoted. The smallest next experiment is a
restorable helper-entry/exit observer with explicit ownership proof.

## 2026-08-23 - Native SetRotation quaternion helper identity

## 2026-08-23 - Schema-18 SetRotation through-path helper experiment

**Confirmed design boundary:** The safe observer uses only the already verified
`hkpMotion::SetRotation` target and its established ABI. It does not directly
call RVA `0xA89B70` or install an entry hook. Six fixed binary32 quaternion
inputs are applied to the unattached pine04 body, with identity reapplied before
each sample. Each sample records the complete 12 lanes of the three
column-major `hkMatrix3` vectors and separately records translation bits.

**Confirmed safety contract:** The observer requires the pinned original
quaternion, checks translation/body/shape/user-data invariants after every
sample, restores the original motion state unconditionally, and requires exact
final rotation/quaternion restoration. Public schema-18 evidence includes only
normalized input/output bits and bounded provenance; private code windows remain
ignored.

**Unknown boundary:** This through-path output does not prove helper ABI,
register ownership, SIMD lane association, normalization, operation ordering,
or general quaternion arithmetic. No provider or production collision/CGID
behavior is promoted. Exact-three fresh isolated runs with final-source hashes
are required before classifying the corpus output as reproducible evidence.

**Confirmed exact-three result:** Three fresh isolated final-source processes
accepted the six-input corpus and agree on semantic digest
`294de386125cac5f31829fc0623620ca7171606004f066c53bb0f7e50bde630e` and
normalized-summary SHA-256
`a40e324b17b6235389c6e2aa4297f1ed02e644370787b0b048205b77a9290149`.
The accepted log SHA-256s are
`2901e35cd88e86ae098d80cfde057d8c634f1a95e17c1e9f4e3f02e7623ccfd5`,
`1b76cecc92806186697176dff871438007cedbf363e65d10d35b586b80ce0d50`, and
`b8415cc800cc1fb5c57a2ad82410e09f9dea6b741183f72454d2b3151ed69f40`.
The final-source DLL is
`2c457246f7c0607aa42121b9edb82a4c1a04e1ebe3bba085afb9f34b6735fcc5`; the
444,399-byte package is
`84f58a854582479c0f416d3251574f52819fb608acc0e05fe51eff7878abccf7`.

**Confirmed bounded comparison:** A private clean-room comparison against the
three final normalized summaries fits `216/216` matrix lanes (six inputs × 12
lanes × three processes). A conventional diagonal-order candidate misses 9
lanes, while a normalize-first candidate misses 96; observed W/padded lanes
are nonzero. This is a through-path output fit only (**Inference** about any
formula); helper ABI ownership, subterms, association, branches, and general
domain remain **Unknown**, so no arithmetic implementation is promoted.

**Confirmed control-flow boundary:** GrassOracle `0.3.57`/schema 17 requires
the exact direct call instruction at RVA `0xBE65FE` inside the verified
SetRotation range `[0xBE65D0,0xBE665B)` to target pinned RVA `0xA89B70`.
Windows unwind lookup resolves `0xA89B70` to the unique executable range
`[0xA89B70,0xA89C07)` (151 bytes). The range is readable, executable, fully
reachable under the existing Zydis analysis, and contains no direct calls or
external tail jumps, so its bounded closure contains exactly one target. The
public schema retains only normalized RVAs, size, SHA-256, call-site RVA, and
closure RVAs; raw helper bytes remain ignored private data.

**Confirmed reproducibility:** Three fresh isolated pine04 processes agree on
semantic digest
`15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
normalized-summary SHA-256
`3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a`.
Every process used DLL SHA-256
`586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`, and
the final package SHA-256 is
`94551119bfaab5c487951b4d3598490781aabf5ebb5e078603595a82ae0d28ac`.
The helper range digest is
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`.

**Conclusion and boundary:** The helper's loaded identity and complete
control-flow closure are Confirmed for Skyrim 1.6.1170 and the pine04 fixture.
This does not establish its ABI, input/output ownership beyond the verified
SetRotation call edge, SIMD instruction association, or general quaternion
arithmetic. The smallest decisive next experiment is a fresh controlled helper
ABI probe with multiple exact quaternion inputs and all 12 output matrix bits;
until then no arithmetic or production path is promoted. A pine05 run remains
ready with helper fields absent, confirming fixture gating.

## 2026-08-23 - Native SetRotation target closure

**Confirmed boundary:** GrassOracle 0.3.56/schema 16 retains the normalized
`hkpMotion::SetRotation` vtable-slot RVA, a maximum-eight direct-tail closure,
the final normalized target, and SHA-256/size/RVA metadata for every executed
adapter and the final runtime-function range. It rejects cycles, overflow,
unreadable/non-executable targets, indirect/far transfers, changed pinned leaf
ranges, missing `INT3` boundaries, incomplete control flow, and missing final
unwind metadata. Raw loaded bytes exist only in ignored private diagnostics.

Two initial preflights failed before mutation because the slot was neither an
unwind-described function nor a jump at instruction zero. A bounded private
window then established a 15-byte adapter at `[0xB32870,0xB3287F)` that
tail-jumps to an 18-byte adapter at `[0xBE65B0,0xBE65C2)`, which tail-jumps to
the uniquely unwind-described `[0xBE65D0,0xBE665B)` implementation. Their
SHA-256 values are respectively
`bb1e504d0bb3013b4dbc5493786c3acae4e309c63ea08fc771f0c838bb441435`,
`6c84bed1cf8f62cf7005ee667e0c08cbec36c688c71bc4766e1ee47d13401b78`,
and `6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54`.

**Confirmed reproducibility:** Three fresh isolated processes agree on
semantic digest
`369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
and normalized-summary SHA-256
`4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.
They used DLL SHA-256
`52966c39f6a8c909bc85764923c8f92c2b78d836f815f3c4b9f7fba11da0a931`.
Identity/reset results remain identical to schema 15.

**Conclusion and boundary:** The complete vtable-to-implementation identity is
now Confirmed for this pinned runtime and fixture. Private disassembly shows
the final range directly calls RVA `0xA89B70`; identifying and reproducing
that helper's SIMD quaternion-to-matrix behavior is the next experiment.
That callee, other branches, general owner conversion, attachment, scene
queries, and CGID collision remain **Unknown**. See F-134 and ADR-0045.

## 2026-08-23 - Native same-quaternion motion reset

**Confirmed probe boundary:** GrassOracle 0.3.55/schema 15 runs only for the
named pine04 capsule after exact `hkpRigidBody`, unattached-world, capsule, and
vtable checks. It resolves pinned `hkpMotion` vtable slot `0x0D`, requires an
in-module executable target, forces project-owned identity, captures the
result, reapplies the original captured quaternion, and captures again. It
fails if translation, attachment, shape identity, or restored quaternion bits
change. Other fixtures require the reset fields absent and zero.

One initial diagnostic was rejected before mutation because the thunk had no
unique unwind range and remains non-evidence. After removing only that
unrelated range requirement, three fresh isolated processes agree on semantic
digest
`4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
and normalized-summary SHA-256
`70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
All used DLL SHA-256
`3bbaf548f9e226bf4814f6f7e823a3af6033b550529ad805d9c4296304ed639a`.

**Confirmed result:** The identity intermediate is exact in both swept
quaternions and the motion matrix. Reapplying quaternion
`[0x3EFFEE83,0xBEFFDDB4,0x3F001030,0x3F0009B1]` restores both quaternion
copies and motion columns
`[0x37F3C000,0x3A4F1600,0x3F7FFFFA,0xBF7FFFFE,0xB96E5800,
0x37F50000,0x396E6800,0xBF7FFFFA,0x3A4F1600]` exactly, equal to the
pre-reset loaded state.

**Conclusion and boundary:** The pine04 matrix residuals are reproducible
through native `SetRotation`; they are not merely a separate loader-retained
owner matrix. A private clean-room comparator also finds that a reciprocal-
based trace formula matches the complete five-fixture matrix-to-quaternion
corpus, but no tested scalar quaternion-to-matrix association matches pine04's
three diagonals. That comparator remains ignored and diagnostic. Native SIMD/
association details, other quaternion branches, owner composition, attachment,
scene queries, and CGID collision remain **Unknown**. See F-133 and ADR-0044.

## 2026-08-23 - Exact positive-Z quarter-turn owner conversion

**Confirmed controlled input:** A bounded private patcher verified the exact
stock pine05 size and nine original owner-rotation words, then changed only
that 36-byte matrix to row-major
`[0,-1,0,1,0,0,0,0,1]`. The derivative SHA-256 is
`a9807d960c5455996195489f1aaccd31230778ece230b542c4ba4a3df9ea0f79`;
the unchanged source SHA-256 is
`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`.
The serialized rigid quaternion, shape, and all other asset bytes remain
unchanged. Both assets and the patcher are ignored.

**Confirmed native result:** Three fresh isolated schema-14 processes agree
on semantic digest
`23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
and normalized-summary SHA-256
`1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.
Runtime owner local/world matrices preserve the exact input. Both swept
quaternions are `[0,0,0x3F3504F3,0x3F3504F3]`; the native Havok column array
is `[0x33800000,0x3F7FFFFF,0,0xBF7FFFFF,0x33800000,0,0,0,0x3F800000]`.
All three used GrassOracle DLL SHA-256
`5325dcbd188513052687051928fcb123a65388ec01061f5d05d2045a08604dd7`.
Skyrim is closed and the controlled loose override was removed after capture.

**Conclusion and boundary:** Direct row-to-column copying is disproven even
for this exact signed-permutation input: the native matrix has two positive
`0x33800000` residuals and one-ULP-below-unit off-diagonals. Identity and the
positive-Z quarter turn are now separate exact lookup cases in the isolated
placement candidate. A general quaternion conversion, other signed
permutations, nested owner composition, attachment, filtering, scene queries,
and CGID collision remain **Unknown**. See F-132 and ADR-0043.

## 2026-08-23 - Controlled capsule rotation-source selection

**Confirmed controlled inputs:** The exact stock pine05 bytes were extracted
privately from the already audited test installation. A bounded patcher first
verified the expected block/type and exact source words. One ignored derivative
changes only the four serialized `bhkRigidBody` quaternion words to exact
identity; a second changes only the nine collision-owner Ni rotation words to
exact identity. Their SHA-256 values are respectively
`a290e22b96a522f197fd9b980024514af872d6f55f852cc3e75f94761ec2169f`
and
`65624589ee12061ef13c537d5f1a2145653920d39f8cbd347f98bea9096f3e4e`.
The original private extraction matches the catalog asset SHA-256
`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3`.
No asset is committed.

**Confirmed rigid-quaternion negative control:** With only the serialized
rigid quaternion replaced by identity, three fresh isolated schema-14 runs
retain the original owner rotation and reproduce every captured native field
exactly. Their semantic digest is
`959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
and normalized-summary SHA-256 is
`a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
This is the same semantic result as the unmodified exact-three pine05 group.

**Confirmed owner-rotation positive control:** With only the owner Ni rotation
replaced by identity and the original rotated rigid quaternion retained, three
fresh isolated runs agree on semantic digest
`bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
and normalized-summary SHA-256
`c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
Runtime owner local/world matrices, both native motion quaternions, and the
native motion matrix are exact identity. The motion AABB equals the prior
identity AABB exactly; local shape/ray results remain unchanged.

**Conclusion and boundary:** Runtime owner rotation is the causal source for
this bounded capsule; serialized rigid quaternion is not. Paired with F-130's
translation discriminator, native capsule placement uses owner rotation plus
serialized rigid translation. The isolated placement candidate now encodes
that mixed-source boundary and accepts only exact identity owner rotation.
General Ni serialized-to-runtime rotation conversion, nonidentity/nested owner
composition, reference/CELL transforms, attachment, filters, scene queries,
and CGID behavior remain **Unknown**. See F-131 and ADR-0042.

## 2026-08-23 - Source-distinguishing rigid translation

**Confirmed selection and contract:** A bounded offline comparison composed
every retained owner path in the five-master capsule catalog and ranked its
predicted transform against serialized rigid placement. The strongest stock
candidate survives `BSModelDB::Demand` with one capsule owner. One schema-13
preflight was rejected before its local-ray classes were known and is
diagnostic/non-evidence. GrassOracle 0.3.54 schema 14 binds that fixture's hit
bits `[1,0,1,1,0,0,0,0,0]` and hit types
`[body,none,body,body,none,none,none,none,none]`; unknown paths and result
mismatches continue to fail closed.

Three fresh isolated processes agree on semantic digest
`b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
and normalized-summary SHA-256
`25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.
All retained link, owner, rigid, capsule, AABB, quaternion, and nine-ray fields
repeat exactly.

**Confirmed one-ULP discriminator:** Serialized rigid translation and native
motion translation are both
`[0x00000000,0x40AEA6A1,0x3F666DC5]`. Runtime owner-world translation is
`[0x00000000,0x43BF0023,0x427BFFFF]`. Multiplying each component once in
binary32 by captured world scale `0x3C6A161E` produces Y `0x40AEA6A0` and Z
`0x3F666DC5`. Y therefore differs by one ULP from native, while direct
serialized copy matches. This **disproves** component-wise binary32 owner-
world-times-captured-scale as a general translation rule and **confirms**
direct serialized rigid translation for the bounded corpus. It does not rule
out every unobserved higher-precision owner-derived algorithm as causal.

The zero-XYZ serialized quaternion with W `0x3F7FFFFF` yields exact identity
motion rotation. The isolated placement candidate matches its capsule-local
fields and motion transform. The x86 SSE local-ray candidate matches all nine
fractions, normals, types, and sentinels, increasing controlled exact coverage
to 36 comparisons.

**Boundary:** Direct serialized translation is **Confirmed for this bounded
identity-rotation capsule corpus**. General quaternion normalization/matrix
arithmetic, rotated/scaled bodies, parent/owner/reference/CELL composition,
attachment, filters/materials, broadphase, ordering, scene membership, CPU-
independent normal arithmetic, and NGIO equivalence remain **Unknown**. Neither
placement nor ray candidate is connected to provider, compile-plan, or CGID
generation behavior. See F-130 and ADR-0041.

## 2026-08-23 - Native rigid quaternion and source-equivalence boundary

**Confirmed schema-12 capture boundary:** GrassOracle 0.3.52 reads both
declared `hkSweptTransform::rotation0` and `rotation1` values directly after
the existing exact unattached `hkpRigidBody` identity. The fields are finite,
nonzero, included in semantic hashing, and required by the runner and private
summarizer. No virtual call, graph mutation, attachment, or scene query is
added. Three fresh isolated processes per existing capsule fixture agree:

- pine05 semantic digest
  `959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`,
  normalized-summary SHA-256
  `a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`;
- pine04 semantic digest
  `08f11548b26d21a1d992cccfbca1db32447a76e7d7de9043a10319c8306b2768`,
  normalized-summary SHA-256
  `c8853cd89c4dc2dfba1289c60edaa8e1f3ec4038071cda0af655ab7bf8295bb6`;
- translated branch semantic digest
  `f21082e864c10d522c994b19e70bf178ef83cf4ea8cc333204a4fc6e2d12217e`,
  normalized-summary SHA-256
  `62eaafd3d576c03932bf1fd392fe97c3822cb3bc4fead70ee20c6d57954edd90`.

Quaternion0 equals quaternion1 within every fixture. The translated serialized
W `0x3F7FFFFF` becomes exact native one. Pine05 serialized/native components
move by two or three ULP; pine04 components move by one ULP. A straightforward
binary32 quaternion-to-column-matrix expression matches every captured matrix
component except three pine04 diagonals, so it is diagnostic rather than an
exact candidate.

**Confirmed schema-13 source-equivalence result:** The schema-3 five-master
manifest selected a stock capsule with a multi-node owner path and a materially
different local owner matrix. One schema-12 preflight was rejected before its
ray classes were known and remains non-evidence. Schema 13 explicitly binds the
new fixture's hit bits `[1,0,1,1,0,0,0,0,0]` and hit types
`[body,none,capB,capA,none,none,none,none,none]`. Three fresh isolated
processes agree on semantic digest
`1dcae327f91bb601df229eac67e1997b555787bf02b8ac67c39098a09959bf5c`
and normalized-summary SHA-256
`65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.

Its serialized rigid quaternion
`[0x3EFFFFFF,0xBEFFFFFF,0xBEFFFFFF,0x3EFFFFFF]` maps to identical native
quaternion0/quaternion1 values
`[0x3F000000,0xBF000000,0xBF000000,0x3F000000]`. Native motion rotation is
`[0,-1,0, 0,0,1, -1,0,0]` in captured Havok-column order. Transposing the
composed runtime Ni owner-world row layout produces those same bits exactly.
Serialized rigid translation
`[0xA36A161E,0,0xBD5E469C]` equals native motion translation directly; owner-
world translation `[0xA6800000,0,0xC0731574]` multiplied once per component by
captured world scale `0x3C6A161E` also yields the same native bits.

**Boundary:** These results are **Confirmed** for four stock/DLC capsule
fixtures on the controlled host. They establish exact native quaternion
intermediates but do not distinguish serialized-rigid fields from composed
owner transforms as the causal loader source. General normalization, three
pine04 matrix diagonal bits, source selection, parent/reference/CELL
composition, body attachment, filters/materials, broadphase, ordering, scene
membership, and NGIO-equivalent queries remain **Unknown**. The smallest
decisive experiment is a Demand-surviving capsule whose serialized rigid and
composed owner transforms predict different native output, or a controlled
project asset constructed to do so. See F-129 and ADR-0040.

## 2026-08-23 - Exact translated-capsule placement slice

**Confirmed catalog census:** A read-only five-master stock catalog over
Skyrim, Update, Dawnguard, HearthFires, and Dragonborn classified 1,168,667
winning records, 871,985 placed-reference entries, 15,031 selected/decoded
models, 9,947 distinct assets, 2,432 primitive owners, and 252 capsule owners.
It found six capsule assets with nonzero serialized owner translation and none
with non-unit owner scale. The ignored manifest remains under
`captures/private/20260823-five-master-capsule-selector/`; no asset bytes or
private paths are published.

**Confirmed disambiguating catalog evidence:** Private manifest schema 3 adds
the already parsed four serialized rigid-body translation and quaternion
components (`offline/tools/NifCollisionAssetSelect.cpp:596-637`). A fresh
five-master run emitted 15,031 rows; all 4,832 binding-level primitive
transform rows have exactly four bounded lowercase-hex components in each
array and zero malformed rows. Its ignored manifest SHA-256 is
`1a32c46a4635d4c6e41d08d71108ee18aee9f90758dd5ff38b81b043fbc1130d`.
Binding rows may repeat a distinct asset and are not substituted for the
aggregate 2,432-owner count.

**Confirmed contract and controlled result:** GrassOracle 0.3.51 schema 11
selects exact ray-result contracts by one of three canonical fixture paths
(`src/CollisionProbeContract.h:13-81`,
`src/CollisionProbeContract.cpp:696-798`). Unknown capsule paths and result-
class mismatches fail closed. The independent summarizer applies the same
fixture gates without publishing the private model path
(`tools/summarize_collision_capture.py:19-77,477-527`). The earlier schema-10
preflight was rejected by its pine-only gate and is diagnostic/non-evidence.

Three fresh isolated demands of the translated DLC1 fallen-branch fixture
agree on semantic digest
`8f1754b708ce5fb929eac009f73172443140e74c90ed22649c955cb37cfc166b`
and normalized-summary SHA-256
`d0f6bdd805c14129f80f1d14e98b2e62609a8575799e0cc74dd72ece96622600`.
They used plugin SHA-256
`1ab956ccab9bb0eb7842a77fa2c720fea7233c10f70531d27b1141af1ecb6059`.
All retained fields agree exactly. Hit bits are
`[1,0,1,1,0,0,1,1,1]` and hit types are
`[capA,none,body,body,none,none,body,capA,capA]`. The isolated SSE candidate
matches all nine exact fractions, normals, types, and miss sentinels on the
controlled host, expanding its corpus to 27 fixture/ray comparisons.

**Confirmed bounded placement mapping:** The serialized capsule radius and
endpoint XYZ bits equal the native capsule fields exactly. More decisively,
the serialized rigid translation XYZ bits are already
`[0xBF60120A,0xBFAC6E16,0x3F4E695C]` and equal native rigid-motion translation
bit-for-bit. Its serialized quaternion is
`[0x00000000,0x00000000,0x00000000,0x3F7FFFFF]`; native motion rotation is
exact identity. The owner translation multiplied component-wise in binary32 by
captured world scale happens to yield the same translation bits, but the new
direct serialized evidence means that equality does **not** establish a loader
derivation from owner translation.

The corrected standalone contract
`ae-1.6.1170-capsule-serialized-rigid-identity-rotation-placement-candidate-v1`
copies serialized rigid translation and supports only exact zero quaternion XYZ
with positive W, which produced identity motion rotation in this fixture
(`offline/include/ogc/NativeCapsulePlacement.h:9-53`,
`offline/src/NativeCapsulePlacement.cpp:29-70`).

**Boundary:** These results are **Confirmed only for one nonzero-translation,
zero-XYZ rigid quaternion on the controlled host**. The two pine serialized
quaternions are nontrivial and their exact quaternion-to-native-matrix
arithmetic remains **Unknown**. Schema 13 later shows that owner and serialized-
rigid transforms are both correlated evidence, with neither selected as the
general source. General quaternion conversion, parent/owner/reference
composition, body attachment,
filters/materials, broadphase, multiple-body order, CELL/world membership,
CPU-independent `RSQRTSS`, and NGIO-equivalent queries remain **Unknown**. The
candidate is not connected to catalog, provider, CLI generation, or CGID
output.

## 2026-08-23 - Distinguishing nine-ray local capsule corpus

**Confirmed implementation:** GrassOracle 0.3.50 schema 10 preserves the
schema-9 exact identity, hidden-return ABI, complete code-range, sentinel/key,
unattached-body, and post-call mutation checks. Nine fixed project-owned rays
and nine initial fraction bits are declared at
`src/CollisionProbeContract.h:24-64`; capture is at
`src/CollisionProbe.cpp:1609-1720`; validation, semantic hashing, and JSON are
at `src/CollisionProbeContract.cpp:713-790,1141-1165,1374-1404`. The private
summarizer independently requires the same fixed inputs, bounded classes,
fractions, normals, and keys (`tools/summarize_collision_capture.py:20-67,
456-540`).

**Confirmed controlled result:** Three fresh pine05 processes agree on semantic
digest `6814961950f8f6649ea7239717f0930b012cf9f440f251b32e8a780d5b7e5832`
and normalized-summary SHA-256
`cf4a9160623e35d8eb19f2a629507ae15a2533630c97e43278180c322b8a07d9`.
Three fresh pine04 processes agree on semantic digest
`2dd94cdbda1c3d24988a6f9b81b57d0ebe4bd688407fe3f604b9023ed37482f1`
and summary SHA-256
`098a2b91eaa4c6835c7c496867659e74ed858f66020a416a3feb52a926c47c20`.
All six used plugin SHA-256
`a09860a9575306e2b6fd67c3c5044027a2fc9a2a3bebe3deececb42e343c0123`
and the unchanged complete native range digest from F-125.

Both fixtures return hit bits `[1,0,1,1,0,1,1,0,0]`. Their added rays confirm
cap A, inside-start miss, oblique body, clipped miss retaining
initial fraction `0.25f`, and shortened-end miss. The near-axis ray selects
body for pine05 and cap A for pine04. Every hit fraction/normal and every miss
sentinel repeats exactly. The standalone x86 SSE candidate exact-bit tests now
match all 18 outcomes (`offline/tests/NativeCapsuleRayTests.cpp:30-250`).

**Conclusion:** The expanded exact agreement is **Confirmed on the controlled
x86-64 host**. The conventional analytic comparator still matches hit classes
but differs by as much as 169,739 ULP on pine05's near-axis hit; it remains
non-native. True tangency, the exact parallel threshold, degenerate geometry,
arbitrary capsule/ray coverage, processor-independent `RSQRTSS`, filters,
transforms, attachment, broadphase, hit ordering, scene membership, and NGIO
equivalence remain **Unknown**. No modlist validation or CGID output occurred.

## 2026-08-23 - Native local capsule-ray arithmetic candidate

**Confirmed semantic evidence:** A bounded private audit covered the complete
schema-9 main function range already pinned by SHA-256 and each reached local
geometry helper needed by the six observed calls. It identified the closest-
segment start-inside rejection, relative parallel-line threshold
`0x35800000`, capsule-axis threshold `0x34000000`, strict body/cap branch
comparisons, the cap-sphere discriminant path and factor `100.0f`, scalar
`SQRTSS`, and the `RSQRTSS` estimate plus one Newton refinement used for axis
and body-normal normalization. The temporary diagnostic retained no raw code
and was removed before the clean package rebuild.

**Confirmed project implementation:** The standalone contract
`ae-1.6.1170-local-capsule-ray-x86-sse-candidate-v1` explicitly sequences the
observed x86 SSE scalar/vector operations and rejects malformed inputs and
unsupported architectures (`offline/include/ogc/NativeCapsuleRay.h:9-64`,
`offline/src/NativeCapsuleRay.cpp:19-390`). Exact-bit tests use the two
schema-9 capsule inputs and all three fixed rays. On the controlled x86-64 host
the candidate matches every captured hit bit, hit type, fraction, normal, and
miss sentinel for pine05 and pine04
(`offline/tests/NativeCapsuleRayTests.cpp:30-134`). Synthetic validation covers
non-finite input, radius/fraction gates, inside-start rejection, miss sentinels,
and the hardware-arithmetic flag
(`offline/tests/NativeCapsuleRayTests.cpp:137-189`).

**Conclusion:** Exact agreement is **Confirmed for the six existing outcomes
on the controlled host**. The transcription is a research candidate and is not
connected to generation. A CPU-independent model for `RSQRTSS`, broader
boundary/degenerate inputs, filters, transforms, attachment, broadphase,
multiple-hit ordering, CELL/world membership, and NGIO equivalence remain
**Unknown**. The smallest next experiment is a project-owned distinguishing
local-ray corpus that exercises every unresolved branch and records processor
identity without adding any proprietary fixture.

## 2026-08-23 - Exact local direct-capsule ray boundary

**Confirmed source and ABI boundary:** CommonLibSSE-NG commit
`e5c8fe320ff65df5af5ddb697e77d12f17cc5a8d` defines the complete 0x30-byte
`hkpShapeRayCastInput` at `include/RE/H/hkpShapeRayCastInput.h:8-18`: `from`
at 0x00, `to` at 0x10, collision filter information at 0x20, padding at 0x24,
and the collection-filter pointer at 0x28. The project's pinned commit
`b93280e832f263dbef44e44cbe2936622a02f91a` defines the 0x20-byte collector
output and 0x50-byte shape output at
`include/RE/H/hkpShapeRayCastCollectorOutput.h:8-27` and
`include/RE/H/hkpShapeRayCastOutput.h:8-37`, and declares the capsule virtual
boundary at `include/RE/H/hkpShape.h:103-120` and
`include/RE/H/hkpCapsuleShape.h:8-33`.

A private, temporary complete loaded-function-range audit established that the
slot-8 function uses RCX for the shape, RDX for a hidden one-byte `hkBool`
return buffer, R8 for input, and R9 for output; all audited exits write zero or
one to that buffer. The complete unwind range begins at RVA `0xB1F0E0`, is
1,391 bytes, and has SHA-256
`2e4c509daa06a941d414ddae12800c333a3b429c5649e3b75d0c082b8ba511d0`.
No raw code was retained. This evidence rejects a direct call through the
pinned header's ordinary C++ `bool` declaration, which shifts the remaining
arguments under the observed Skyrim ABI.

**Confirmed controlled result:** Schema 9 uses three fixed project-owned local
rays with zero filter information and no collection filter: transverse
`(0,4,0)->(0,-4,0)`, offset `z=4` over the same Y span, and axial
`(-4,0,0)->(30,0,0)`. Output begins with fraction one, NaN normal, invalid
extra/key sentinels, and zero hierarchy index. The capsule remains unattached;
the shape identity, fields, body world pointer, and body shape pointer are read
again after all calls and any change fails closed.

Three final `treepineforest05.nif` runs agree on semantic digest
`32616fc39b32729a18cfeb0a58893f04b29d9b1dfef7b07fd84a7f0b0cee2b2c`
and normalized summary SHA-256
`2d86c07f75631e771268334e23da44567cb13a52630af2b7e058938560a2f33f`.
Three `treepineforest04.nif` runs agree on digest
`cf025c6b315743ce467eab0b850927716184b13a1fc5da20541beba0b1baf9a0`
and summary SHA-256
`2c104f3c07d37e1348f9e41f6a072d72c0b95b97adbaa5f1ac50887c85d9b88f`.
All six used plugin SHA-256
`c59378950e917a6850dde7068ca7d94e0189d1c9ff0e9c7c049c225d5a5592c3`.
Both fixtures return hit bits `[1,0,1]` and extra-info values
`[2,UINT32_MAX,1]`, identifying body, unchanged miss sentinel, and cap 1.
Every shape and hierarchy key remains invalid and every hierarchy index is
zero. Fractions, finite hit normals, and NaN miss normals are bit-identical
within each exact-three group.

**Inference and boundary:** The project-authored conventional analytic
binary32 comparator matches all observed hit/miss and hit-type classes. Its hit
fraction signed-ULP deltas are `[-227,-7]` for pine05 and `[274,0]` for pine04.
It is therefore useful as a distinguishing candidate but is not native-exact.
Exact native fraction/normal arithmetic, degenerate and boundary cases, filter
semantics, transforms, world scale, body attachment, broadphase behavior,
multiple-body ordering, reference/world placement, and NGIO query equivalence
remain **Unknown**. No final modlist or cache output was accessed.

## 2026-08-23 - Distinguishing native capsule transform arithmetic

**Confirmed call boundary:** GrassOracle 0.3.48 schema 8 constructs an
orthonormal `hkTransform` exclusively from fixed project-owned binary32 bits:
columns `(0.36,0.48,-0.8)`, `(-0.8,0.6,0)`, `(0.48,0.64,0.6)` and translation
`(123.25,-55.5,0.03125)`. It calls the already identity-gated capsule's const
`GetAabbImpl` at positive-zero tolerance without changing the shape, body, or
scene attachment. Output starts as NaN; validation requires the exact input
bits and finite, non-inverted XYZ output. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` pins the transform and call layouts
at `include/RE/H/hkTransform.h:8-14`, `include/RE/H/hkpShape.h:103-120`, and
`include/RE/H/hkpCapsuleShape.h:8-33`.

**Confirmed controlled results:** Three fresh isolated
`treepineforest05.nif` runs agree on semantic digest
`e17bf99a0be11a706d28fdac28970f4d4a1e2fd29c5f5934b032020a1eef7b8f`
and normalized summary SHA-256
`aae283f86667c27a77788936dcb0cdbef86e9c60c23b24242f4242c756ff3ff5`.
Three `treepineforest04.nif` runs agree on semantic digest
`8ef21af69c180446c58b1019fea6d3989bdf7a86898df9bd5472c26553c857bf`
and summary SHA-256
`e1acfa848945a8dae5c27d7fbf43df965d1968301549a62c06f6e02e07492122`.
All six used plugin SHA-256
`f8cf5519142a29d3e442cc29285531c57224a753ae68116bb83b63d15afec482`.

The clean-room classifier enumerates all 15 commutative binary addition trees
over translation and three products, rounds each product and addition to
binary32, then performs the already confirmed endpoint min/max and radius
expansion. Pine05 matches two trees and pine04 matches five. Their intersection
is exactly one tree:
`((product0 + product1) + (product2 + translation))`. This association is
**Confirmed for the separate-rounded-multiply/add candidate family and these
two fixtures**.

**Boundary:** The output experiment does not independently exclude a fused
multiply-add implementation that happens to yield the same bounds. The pinned
headers only forward-declare `hkpShapeRayCastInput` and
`hkpShapeRayCastOutput`; they do not authorize constructing either object.
Local ray ABI/behavior, attachment, filters, reference/world transforms,
world-scale use, contacts, normals/fractions, and result ordering remain
**Unknown**. No final modlist was accessed.

## 2026-08-23 - Exact native direct-capsule AABB mapping

**Confirmed source/call boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares
`hkpCapsuleShape::GetAabbImpl` at
`include/RE/H/hkpCapsuleShape.h:8-33`, its inherited virtual slot at
`include/RE/H/hkpShape.h:103-120`, and the two-vector `hkAabb` output at
`include/RE/H/hkAabb.h:7-14`. Schema 7 calls that already identity-gated const
virtual twice on the unattached capsule: once with an explicit identity
`hkTransform`, once with the exact captured rigid-motion transform, both at
positive-zero tolerance. Output starts as NaN and only the declared XYZ min/max
lanes are retained after finite/non-inverted validation.

**Confirmed controlled results:** Three fresh isolated runs of
`treepineforest05.nif` agree on semantic digest
`a030bd09656e48e2900b11ef95232cb60cad07cfe395c6b729448d9cf7a93550`
and final normalized summary SHA-256
`0fe36462ad9d8e2021335ca75c053935145087fe3da5462befc3e82a7a6063c1`.
Three runs of the distinguishing `treepineforest04.nif` input agree on semantic
digest `28d40619b1161cdd468d169dfb112a54dacabbf01c608ce68f477b2b6af7c0f4`
and normalized summary SHA-256
`bc6c258933a50ef53ca16f72653722972ec5c7bb61f14e90a6888ee76d2c874f`.
All six runs used the same plugin binary hash
`c91058a22b11a59a0869f0f2bcf1159d0f7bb99b2541b9a030eacbfb625120c6`.

For both inputs, the native identity bounds equal binary32
`min(endpointA, endpointB) - radius` and
`max(endpointA, endpointB) + radius` on every axis. Their motion bounds also
equal the project comparator that transforms each endpoint by the three
captured Havok XYZ columns with a binary32 barrier after each product/add,
then applies the same min/max radius expansion. Every one of the 24 bound
components matches bit-for-bit. This mapping is **Confirmed for the two
fixtures**. Their numeric values do not distinguish all valid addition orders,
so the exact native accumulation association remains **Unknown** and the
project comparator keeps its explicit `project_f32_v1` label.

**Boundary:** The call proves local/rigid-motion bounds only. It does not prove
the owner-to-Havok conversion algorithm, game-unit/world-scale direction,
reference transform composition, body attachment, filter/layer conversion,
ray or phantom contact behavior, normals/fractions, or hit ordering. No final
modlist was accessed.

## 2026-08-23 - Direct-capsule owner and rigid-motion transforms

**Confirmed source boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares `NiAVObject::local` and
`world` at `include/RE/N/NiAVObject.h:155-156`, the exact 0x34-byte
`NiTransform` fields at `include/RE/N/NiTransform.h:8-29`, `hkpEntity::motion`
at `include/RE/H/hkpEntity.h:98-107`, `hkpMotion::motionState` at
`include/RE/H/hkpMotion.h:72-84`, and its `hkTransform` at
`include/RE/H/hkMotionState.h:10-27`. `hkTransform` contains three
`hkVector4` matrix columns and one translation vector
(`include/RE/H/hkTransform.h:8-14`, `include/RE/H/hkMatrix3.h:7-14`). The
fourth SIMD lanes are not declared 3-by-3 matrix or XYZ translation fields and
are deliberately not captured.

**Confirmed controlled pine result:** GrassOracle 0.3.46 schema 6 traverses
null runtime child slots as absent edges and captures only the declared
transform components after the existing exact owner/body identities pass.
Three fresh isolated demands of
`meshes/landscape/trees/treepineforest05.nif` (private runs
`20260823-capsule-transform-pine-04` through `-06`) agree on semantic digest
`545b38c7cc9c77c0d5d1a9f7467a6dd11a118c694fe2eb815b0f6fa39daa6604`;
their normalized summary SHA-256 is
`b3ea6460c8be17c20a24ed8d534848a061ccc53282205c65cd30149fe1c62f8e`.
The runtime Ni owner local and world rotation, zero translation, and unit scale
bits equal the ignored serialized owner-path fields exactly. Native capsule
radius/endpoints also equal the serialized bits, independently repeating the
F-121 mapping on a second asset.

The meaningful native Havok rotation columns correspond to the runtime Ni
world-matrix columns, but are not bit-identical. Across this fixture the
largest component difference is `2.384185791015625e-7` (`2^-22`); translation
is exactly zero in both representations. This observation is **Confirmed** for
the fixture. The conversion/normalization algorithm and its rounding are
**Unknown**, so the project does not reproduce or label it exact.

**Confirmed negative fixture:** Three final schema-6 demands of the richer
serialized non-identity-translation asset
`meshes/landscape/trees/treeaspen01.nif` (private runs
`20260823-capsule-transform-aspen-07` through `-09`) agree on diagnostic digest
`61476ac44df8cbb88d4e78bd482025811a5718307b9e29e929126af8abf8cf3c` and
normalized summary SHA-256
`7229f7daf9ebcb9990e501f62c7ed13a2051b793fe29ad00772006425db430e4`.
Demand returns seven traversed objects but no collision owner. Its serialized
capsule therefore supplies no runtime transform evidence.

**Boundary:** Owner-to-Havok conversion, nonzero translation and scale,
reference composition, native attachment/membership, filtering, query
behavior, and order remain **Unknown**. No final modlist was accessed.

## 2026-08-23 - Exact direct-capsule loader field mapping

**Confirmed source boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares
`hkpCapsuleShape` as an 0x50-byte object with inherited radius at 0x20 and
`vertexA`/`vertexB` at 0x30/0x40
(`include/RE/H/hkpConvexShape.h:7-28`,
`include/RE/H/hkpCapsuleShape.h:8-34`). The exact AE vtable is Address Library
ID 227306 (`include/RE/Offsets_VTABLE.h:4960`). The same commit exposes world
scale/inverse relocations 188105/187407
(`include/RE/B/bhkWorld.h:40-51`). Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes the serialized
capsule field order already decoded by the project.

**Confirmed controlled result:** Schema 5 admitted reads only after exact
`hkpCapsuleShape` vtable identity and bounded RTTI parsing. Three fresh isolated
`BSModelDB::Demand` processes over the stock
`meshes/traps/trapdartportsingle01.nif` input agree on semantic digest
`2f531007e5d6ee6a288e4b65a4df6e4f7a1ae1387ec987b157455a3520c14545`;
the private normalized summary SHA-256 is
`7e7787f93bd65419785da35abb5eec44a8c837fffee6588174c20f455d9f5d34`.
Native runtime type is 5, radius bits are `0x3da75ce1`, vertex A is
`[0x0,0x3b9905b1,0xb1ea161d,0x3da75ce1]`, and vertex B is
`[0x0,0xbd057295,0xb1ea161d,0x3da75ce1]`. These XYZ/radius bits exactly match
the ignored serialized manifest; W equals radius. World-scale bits are
`0x3c6a161e` (0.0142875f) and inverse bits are `0x428bfb85`
(69.991249f). All three captures are unattached (`bodyWorldNull=true`).

**Confirmed diagnostic scope:** The cell census classifies 2,813 of 4,966
first owner-unavailable cells as exact serialized primitive-ready: 211 box, 1
sphere, 1,842 capsule, and 759 convex-vertices. The remaining 2,153 are not
primitive-ready. Two complete census outputs agree at SHA-256
`76be4b7478988b3193ac20de19314caca0eebb605ab86a8167b75474e61935cb`.
The private selector manifest now retains capsule scalar and
endpoint bits for exact offline/runtime comparison. Only the nine declared
`bhkNiCollisionObject::Flag` bits are retained; undeclared storage bits varied
between otherwise identical fresh processes and are not semantic evidence.

**Boundary:** The single identity-owner fixture confirms loader field mapping,
not owner transform composition, game-space conversion, collision filtering,
CELL attachment, overlap/raycast behavior, ordering, or native scene
membership. Those remain **Unknown**. No final modlist was accessed.

## 2026-08-23 - Bounded direct-CELL collision-slice census

**Confirmed project implementation:** A stable project body namespace now maps
each winning reference ID to `uint64(id)+1`; placed triangle keys use that body
while retaining the owner triangle ordinal. Owner attachment retains the exact
serialized rigid-body collision-filter layer byte. The new cell-local builder
validates physical/authoring/owner snapshots and exact content provenance,
requires a complete eligible direct slice, transforms and canonically sorts its
bodies/triangles, and returns empty geometry on semantic, structural, layer, or
resource failure. Synthetic tests feed a two-reference exterior slice into the
normalized BVH provider and cover unrelated provenance, unsupported layer, and
narrowed aggregate limits.

The diagnostic demand flag permits geometry work when the sole effective
blocker is `largeReferenceMergeUnknown`, but default demand remains unchanged
and neither CELL/reference blocker nor `blockedCell` membership is cleared.
Every successful result retains its unresolved blocker and
`nativeSceneComplete=false`. Public collision-selection output is schema 7 and
names the body-identity contract; `--cell-scene-census` creates no cache or
private manifest.

**Controlled stock result:** The explicit pinned-LZ4 Skyrim.esm, Update.esm,
Meshes1.bsa, then Meshes0.bsa census examined 7,844 referenced cells. Ready
output comprised 1,336 candidate-bearing exterior slices plus one excluded-only
slice, 2,866 placed bodies, and 1,859,729 transformed triangles. All 1,337
successful slices retained native-merge-unknown; native-complete count was
zero. First failures were 1,266 physical-blocked, 236 asset-unavailable, 4,966
owner-unavailable, 38 unsupported identities, and one resource-limited cell;
unsupported-layer, placement-failure, and allocation-failure counts were zero.
Opt-in demand decoded 1,918 of 3,257 demanded asset ordinals once, retaining
635,090 asset-local triangles from 4,535,636 input elements / 10,148,692 bytes.

The full 712,929-row private placement diagnostic also completed twice at its
unchanged 531,567,023-byte size. Stable reference body keys changed only ready
geometry digests, yielding repeat SHA-256
`6f396b5510bf31cb551193670ef71d1ded73a4ee4a53d51ab93cf1c0bf764aa1`;
the prior output remains a distinct historical diagnostic. Both captures are
ignored under `captures/private/`.

**Boundary:** This is real bounded per-cell geometry and provider plumbing, not
native Skyrim collision. RNAM merge/membership, missing shapes, primitive and
filter conversion, MOPP/Havok behavior, neighborhood scope, and query
equivalence remain **Unknown**. No Skyrim process or final modlist was accessed.
See ADR-0030 and `docs/research/nif-collision-direct-cell-scene.md`.

## 2026-08-23 - Compact stock reference-placement closure

**Confirmed project implementation:** Reference-placement summary rows now
retain a finite diagnostic code, optional fixed 32-byte SHA-256, and no dynamic
error/digest buffers. JSON reconstructs the same exact lowercase digest and
human-readable error strings. Unknown placement messages, malformed digests,
row-cap overflow, and JSON-cap overflow remain transactional. Synthetic tests
confirm a total unique diagnostic vocabulary, zero summary string/digest bytes,
unchanged JSON details, deterministic ready digests, and retained-cap failure.
The GNU/Linux row size is 216 bytes, down from 272; 712,929 rows require
153,992,664 rather than 193,916,688 fixed row bytes.

**Controlled stock result:** Two pinned-LZ4 runs over the same explicit
Skyrim.esm, Update.esm, Meshes1.bsa, then Meshes0.bsa inputs completed and
produced byte-identical private placement JSONL: 712,929 lines / 531,567,023
bytes / SHA-256
`53bf7f320c02c0d4af1548eeb33700f9b593704aa3510fde68a9feb08d8fb310`.
All rows carry the v2 normalized placement convention and exact bounded native
rotation contract. Statuses are 634 normalized-ready, 332 owner-unavailable,
50 asset-unavailable, 661,741 physical-blocked, and 50,172 unsupported-
membership. Ready rows total 143,971 transformed triangles. Error counts match
those statuses exactly, non-ready geometry fields are null, and ready rows have
valid AABBs/digests. The disposable repeat was removed after byte comparison;
the first output remains ignored under `captures/private/`.

**Boundary:** This closes the measured summary-retention prerequisite without
raising limits or dropping rows. It does not establish native placement, scene
membership, MOPP execution, collision queries, or CGID effects. The private
JSON is only 5,303,889 bytes below its unchanged 512 MiB cap, so production
cell-scene integration must consume compact rows directly rather than require a
corpus-wide private serialization. No Skyrim process or final modlist was
accessed.

## 2026-08-23 - Normalized CMSD chunk-transform diagnostic

**Confirmed serialized evidence:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` retains a CMSD transform table of
translation plus XYZW quaternion and a 16-bit transform index on each chunk
(`include/bhk.hpp:288-338,1113-1145`; serialized order at
`src/bhk.cpp:629-655`). xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` independently identifies the
translation/quaternion transform record and its table before chunks
(`Core/wbDataFormatNifTypes.pas:1714-1719`,
`Core/wbDataFormatNif.pas:6772-6795`). CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares corresponding runtime
`hkQsTransform` and chunk-index arrays, but supplies no conversion arithmetic.

**Confirmed project implementation:** The local decoder now resolves valid
non-sentinel indices under convention
`normalized-cmsd-chunk-transform-v1-xyzw`. It algebraically normalizes finite,
nonzero quaternions in binary64 without host trig, applies transform translation
after the existing binary32 chunk translation/quantization expression, checks
final binary32 range, counts every serialized transform in input budgets, and
keeps invalid/zero/non-finite/linked input transactional. Synthetic identity,
non-unit 90-degree, ordering, index, non-finite, zero-quaternion, budget, and
repeatability tests pass.

**Controlled stock result:** Two explicit pinned-LZ4 runs over Skyrim.esm,
Update.esm, Meshes1.bsa, then Meshes0.bsa produced byte-identical 3,058-byte
schema-6 output (SHA-256
`eafc325a182e16d0cc5772163e91caf50afb1aad54bbce675932e5a5ca43f8e6`).
All 205 demanded decode attempts are normalized-local ready, with zero geometry
failures/unsupported transforms/references and 41,162 triangles. Input work is
307,583 elements / 679,092 bytes, including 307 newly charged transform
records; the 5,085 viable undemanded assets remain skipped.
Schema 6 names the exact project transform convention in the public event;
catalog-only remains schema 3.

An opt-in private placement-summary attempt failed transactionally at the
existing retained/string storage policy (`cell 11362`, `reference 2219`); no
manifest was published. This is a compact-summary follow-up, not permission to
raise limits or omit rows. No Skyrim process or final modlist was accessed.

**Boundary:** Quaternion interpretation, operation order, and numeric policy
are explicitly project-normalized. Native loader mapping, shape scaling,
rigid/NIF/REFR composition, MOPP execution, materials/filters, triangle order,
scene membership, and query equivalence remain **Unknown**.

## 2026-08-23 - Bounded native REFR rotation offline integration

**Confirmed project implementation evidence:**
`offline/src/NativeRefrRotation.cpp` ports only the promoted clean-room
`native-refr-transform-f32-v1` contract into the C++ core. It uses explicit
binary32 operation barriers, deterministic nearest-even integer selection in
the bounded reduction range, signed-zero-preserving bit operations, the exact
captured constants, and right-associated matrix construction. Direct C++
tests reproduce the Python oracle's signed-zero, tiny-threshold, normal-path,
noncommuting fixture, and association-discriminator output bits exactly.
Non-finite input and the unimplemented large/table argument domain return
distinct non-ready statuses. A disposable deterministic cross-language harness
also matched C++ status/matrix output to the Python oracle for 4,101/4,101
cases (4,096 random bounded triples plus five boundary cases).

`PlaceNifCollisionReference` now retains the exact nine native matrix bits and
uses their transpose for the pre-existing active column-vector diagnostic.
The remaining multiplication by normalized owner vertices, XSCL, and DATA
translation remains project-owned binary64 staging behavior. JSONL labels both
the v2 placement convention and exact rotation contract. Focused placement and
authoring-inventory tests pass without accessing Skyrim, a final modlist, or
private captures.

**Boundary:** This confirms parity between the independently tested C++ port
and the already promoted bounded comparator. It adds no evidence for NiAV/NIF
owner composition, point-application convention, scale/translation order,
Havok conversion, collision-body identity, CELL attachment, scene membership,
or CGID collision behavior.

## 2026-08-23 - Exact six-reference runtime fixture closure

**Confirmed runtime evidence:** The initial exact-Tamriel run completed its
private manifest and all seven code ranges but sampled only persistent REFR
`0x000FF3F8`; queuing capture immediately after the asynchronous load was too
early. Waiting for `TESCellFullyLoadedEvent` proved the exact CELL loaded, and
the per-reference `TESCellAttachDetachEvent` stream proved all six allowlisted
IDs were instantiated even though five temporary objects were absent from the
global form table and retained cell list by the later task. Capturing each
exact event object immediately, with full object-span, parent CELL, type,
angle-bit, finite-output, and duplicate checks, closes that lifetime gap.
Repeated attach notifications are idempotent by unique FormID; unrelated
runtime occupants are outside the exact allowlist and never enter samples.

Three fresh final-source captures using Release plugin SHA-256
`fb7aaf6a007e1945beeead8a2b7b3675d2f23103aeb39c837604a30e21bc70a0`
each completed with an exact owner-only manifest, cleanup, status `ready`, six
sorted samples, identity/X/Y/Z/noncommuting coverage, and seven complete code
ranges. The bounded native comparator found one mathematical convention class,
54/54 exact matrix bits, and two bit-exact representation aliases. Normalized
semantic SHA-256 is
`e1161b701c316a2aef5885ea2ca4f1cc3bf52badb979cec3dd00c0b4faa726e1`.
All normalized semantics agree at that same SHA-256, process tokens are
distinct, and the strict analyzer reports `promotion_gate=true`. The bounded
normal-domain convention is therefore **Confirmed/promoted**. The unimplemented
large/table trig path and REFR-to-NiAV/collision-body composition remain
outside this conclusion.

## 2026-08-23 - Clean-room binary32 native transform comparator

**Confirmed implementation/test evidence:** The summarizer now provides the
bounded `native-refr-transform-f32-v1` comparator. Its f32 conversion uses
explicit IEEE binary32 pack/unpack barriers after every documented arithmetic
operation; it implements the tiny path, split-pi reduction, nearest-even
integer reduction, and the four-coefficient Horner chain with the audited bit
constants. The matrix candidate is the exact right-associated
`Rx(-x) * (Ry(-y) * Rz(-z))` convention with left-associated binary32 sums
inside each matrix element. It never calls host `sin`/`cos` for promotion.

The comparator supports only finite lanes with `abs(v) < 10000.0f`, including
the cosine lane `f32(abs(x) + pi/2_f32)`. Unsupported/non-finite lanes produce
an explicit domain reason and no promotion result. The prior host-float64
epsilon comparison remains a named diagnostic and is permanently
non-promotable. Promotion requires all supported samples, exact 9-lane
matrix bits, one canonical mathematical equivalence class, an explicitly
identified best bit-exact representation, complete sample/code gates, and
three-run semantic agreement.

**Confirmed aggregate validation:** Existing approved archived runs 7--9 were
consumed through the explicit schema-1 migration/tooling boundary only. The
normalized aggregate had 295 samples and `2655/2655` exact native matrix bits
with `max_abs_error=0.0`; it remained `inconclusive`/non-promotable because
the archived migration forces partial code evidence. No raw values or private
paths were emitted. The later three exact six-reference runs agree at 54/54
bits for their bounded inputs. Native all-finite-domain coverage remains
**Unknown**.

## 2026-08-21 - Exact six-reference Tamriel transform fixture

**Confirmed offline stock evidence:** The controlled fixture is now Tamriel
worldspace `0x0000003C`, exterior cell coordinates `(5,35)`, and exact CELL
FormID `0x0000392C`. The audited stock cell has exactly six group-9 children,
all static REFR records. The deterministic sorted set is
`0x000FF3E0` (X-only), `0x000FF3E1` (identity), `0x000FF3F7` (Y-only),
`0x000FF3F8` (noncommuting XYZ), `0x000FF402` (Z-only), and `0x00100591`
(Z-only), with the exact input angle bits recorded in the fixture contract.

**Confirmed implementation, revised 2026-08-23:** The plugin resolves the exact
worldspace and coordinates, requires the resolver's CELL FormID to equal
`0x0000392C`, and selects only those six FormIDs from bounded attachment events
with parent CELL and Reference form-type checks. Duplicate, missing,
wrong-cell, unreadable, non-finite, and changed expected samples make selection
incomplete; unrelated runtime occupants never enter output. The schema-2
fixture identity is
`tamriel-cell-0000392c-transform-set-v1`. The default summarizer requires the
new identity and cell plus the exact six-ID/angle-bit set; the old Riverwood
identity remains only in the explicit schema-1 partial migration boundary.

**Confirmed prior capture context:** The prior post-tail controlled capture
was operationally `ready` with 295 samples, seven complete ranges, and all
three completeness flags true, but its sample shape lacked X-only input and it
had zero exact matrix classes. Its normalized semantic SHA-256 was
`acf8f61e8ebf46efbc9238919fc158c517ed1959adee6ddcbaedadf8a9590023`. It is
not relabeled as the new fixture and no repeat or promotion was performed.
Runtime resolution/loading of this exact stock cell and bit-exact native
sin/cos equivalence remain **Inference** until a later authorized capture; no
private path, token, raw bytes, or modlist was accessed.

## 2026-08-21 - Direct tail-transfer closure correction

**Confirmed capture evidence:** One post-edit isolated schema-2 capture
completed operationally with owner-only artifacts and an exact manifest in 19
seconds. Its normalized result is `partial-code` with 295 samples, six code
ranges, complete sample selection, and incomplete direct-callee/control-flow
completeness. Both prior exact leaf fallbacks were accepted. The
`0x153B7A0..0x153B7F8` range still failed `branch_out_of_range` because
reachable E9 tail jumps at site RVAs `0x153B7C8` and `0x153B7F1` both target
`0x153C450`; no third range appeared. The observation remains non-promotable:
the X-only input was false and the exact matrix-class count was zero. No repeat
was justified.

**Confirmed PE metadata:** Read-only bounded exception-directory analysis of
the already pinned controlled executable identifies exactly one x64
`RUNTIME_FUNCTION` interval covering RVA `0x153C450`, exactly
`[0x153C450,0x153CD10)`, length `0x8C0`. This is unwind-backed metadata, not a
third unwind-less leaf. The project PE checker now optionally verifies an
exact expected covering interval while emitting only aggregate metadata.

**Confirmed implementation:** Reachable direct unconditional near/short JMPs
that leave their current range now produce structured tail-transfer edges
without local fallthrough. The bounded closure resolves each through primary
`RtlLookupFunctionEntry`, requires the exact unwind begin, deduplicates exact
intervals, rejects overlap/cap/overflow/unresolved edges, and preserves the
two-entry no-unwind leaf fallback only for its original targets. Direct
conditional branches remain conservative: an out-of-range target is partial.
The legacy schema-2 `direct_callee_complete` field now covers bounded direct
CALL and unconditional tail-transfer closure.

**Inference status:** Matching loaded `RtlLookupFunctionEntry` behavior and
post-edit tail-closure runtime success remain **Inference** until a future
authorized capture. No private raw bytes, paths, final modlist, or promotion
were accessed.

## 2026-08-21 - Demand-filtered CMSD authoring materialization

**Confirmed:** `BuildCollisionAuthoringInventory` now performs a bounded,
deterministic demand prepass over the immutable `PhysicalReferenceIndex`.
Only a bound reference classified as `directCellCandidate` marks its asset for
CMSD local-geometry work. NPC rows, blocked cells, persistent group 8,
visible-distant group 10, unsupported groups, and missing bindings never create
demand. A shared asset is still decoded at most once when any eligible row
demands it. Asset demand is retained directly from that prepass even when a
catalog/owner structural failure prevents decoding; each reference instead
reports raw demand only when it is itself an eligible bound direct candidate.

**Confirmed:** Structural asset diagnostics are retained regardless of demand.
Only an otherwise decoded, sole-owner, serialized-ready MOPP/CMSD chain can be
skipped, and it receives explicit `notDemanded` status. Skipped assets add zero
CMSD input elements/bytes, triangles, or retained geometry capacity. A direct
candidate cannot observe `notDemanded`; an internal mismatch is transactional
`invalidInput`. Existing caller input/triangle/retained-byte caps remain
unchanged, and a demanded over-cap chain still fails at the prior limit.

**Confirmed CLI contract:** The full `collision-asset-selection` diagnostic is
now schema 5 and distinguishes raw demanded asset ordinals from
`authoring_assets_geometry_decode_attempted` and
`authoring_assets_geometry_decode_skipped_not_demanded` counts for otherwise
decodable sole-owner assets, alongside requested CMSD input-work totals. The
aggregate `--catalog-only` event remains schema 3.
Private reference output exposes reference demand and prefixed asset demand/
status fields. These facts describe only bounded offline authoring work; they
do not establish units, native MOPP execution, transforms, runtime membership,
queries, or collision generation.

**Confirmed stock evidence:** The authorized pinned-LZ4 two-master selection
(`Skyrim.esm`, `Update.esm`, `Meshes1.bsa`, and `Meshes0.bsa`) completed twice
with byte-identical schema-5 public output (SHA-256
`a3c7c50acbf72df610a2d7785cb191e5afd9b7232d6cbabe25ff8f8f1321a03e`; 2,986
bytes). It reported 8,141 distinct assets, 8,135 decoded assets, 7,917
collision owners, 5,722 serialized-ready MOPP owners, and the unchanged exact
primitive catalog totals of 1,896 owners / 1,719 serialized-ready owners
(362 box, 18 sphere, 214 capsule, 1,302 convex-vertices). Of 5,290 otherwise
valid sole-owner CMSD assets, 311 asset ordinals were raw-demanded, 205 decode
attempts were made, and 5,085 were skipped as `notDemanded`. Structurally
failed bound direct candidates remain raw-demanded but are not decode attempts;
reference demand is independently true only for bound direct candidates. The
attempted set requested 307,276 input elements / 669,268 bytes. All 205
attempted assets then retained the existing `unsupportedTransform` blocker, so
the authoring result had zero materialized triangles and zero ready assets.
Primitive serialized authoring asset statuses were ready 1,161, catalog
unavailable 6, zero owners 1,084, multiple owners 417, and owner-not-ready
5,473. Primitive serialized reference statuses were ready 155,850, catalog
unavailable 11, zero owners 152,305, multiple owners 23,273, owner-not-ready
331,581, and missing binding 49,909; typed reference kinds were 14,974 box,
618 sphere, 40,310 capsule, and 99,948 convex-vertices.
This demonstrates work filtering and deterministic output, not native
collision or query readiness. The final two runs took 2.64 s and 2.62 s; no private
manifest or runtime process was used.

## 2026-08-21 - Initial exact cfg01 leaf-range fallback boundary

**Confirmed earlier cfg01 evidence:** The final instruction-aware decoder
proved the target and all four then-captured code ranges individually
complete. That earlier transitive closure had two unresolved direct-call
destinations because Windows unwind lookup returned no entry: REL `24374` resolves the expected
start RVA `0x3A8DF0` and REL `24375` supplies expected exclusive envelope end
RVA `0x3A8E10`; REL `109629` resolves `0x153B7A0` and REL `109630` supplies
`0x153B7F8`. The observed call-site RVAs are `0xD198ED`, `0xD19930`,
`0xD1998E`, and `0x3BF521`. These are normalized private-capture facts; raw
bytes and private paths are not retained here.

**Historical implementation contract:** `RefrTransformLeafRange` then
contained the initial exact allowlist and a pure validator. Runtime fallback resolution
uses both CommonLib `REL::ID` endpoints, requires the direct target to equal
the resolved and expected start, checks exact expected RVAs and ordering,
bounded module/readable/executable state, and rejects any address in the
envelope covered by a Windows unwind entry. The next-ID endpoint is treated
only as a bounded envelope. Accepted envelopes are then analyzed from their
exact start by the existing Zydis CFG; any escape, decode failure, or cap stays
partial. The general `RtlLookupFunctionEntry` path remains primary.

**Historical inference/design status:** The fallback was intentionally scoped to the
controlled pinned executable/Address Library/plugin identity gates; its
allowlist is not a generic nearest-ID or arbitrary unwind-less fallback. Pure
tests covered those exact specs, every validator rejection, and CFG
escape/failure.
At that historical design boundary, the design was not native-capture-confirmed;
no follow-up capture, final modlist validation, or promotion had yet occurred.

## 2026-08-21 - Instruction-aware REFR review corrections

**Confirmed implementation:** Undefined Zydis mnemonics `UD0` and `UD1` now
fail closed with the existing privileged/undefined reason alongside `UD2`.
Transaction instructions are explicit conservative edges: `XBEGIN` and
`XEND` report unsupported control flow and `XABORT` reports an unresolved
transfer. Zydis 4.1.1 classifies `JRCXZ`, `LOOP`, `LOOPE`, and `LOOPNE` as
`ZYDIS_CATEGORY_COND_BR` with short branch type; the analyzer explicitly
covers these forms as conditional target-plus-fallthrough paths.

**Confirmed entry invariant:** The native probe now rejects the Address
Library target unless it equals the exact `RtlLookupFunctionEntry` begin. Each
resolved out-of-range direct call must likewise resolve to the unwind begin;
an interior/funclet target marks both completeness flags false and is not
queued. The pending closure copies its work item before possible vector growth,
eliminating the prior reference-invalidation hazard. No arbitrary interior
entry coverage is claimed.

**Confirmed validation:** Added non-elidable UD0/UD1, transaction, JRCXZ/LOOP,
and reverse worklist-order middle-target tests. Fresh pinned-container Debug
and Release/NDEBUG `BUILD_TESTING=ON` trees built the plugin and all four
registered CTest targets (Windows test execution is unavailable without Wine).
The final native strict-Werror Zydis test passed; Python discovery passed
67/67, compileall, shell syntax, and `git diff --check` passed. Existing
private retry bytes were not reread; no Skyrim process, capture, final modlist,
or promotion was used.

## 2026-08-21 - Instruction-boundary-aware native REFR control-flow analysis

**Confirmed implementation:** `src/RefrTransformControlFlow.cpp` now decodes
reachable x86-64 long-mode instructions with Zydis 4.1.1, claims exact byte
boundaries, and explores a bounded worklist from range offset zero. Conditional
relative branches enqueue both in-range target and fallthrough; unconditional
relative branches enqueue only the target; near relative calls are returned
with call-site offset/length/displacement/destination and enqueue both the
in-range callee entry and fallthrough. A relative destination must remain in
the exact range and land on a decoded boundary. Near `RET` is terminal.

**Confirmed fail-closed behavior:** Decode failure/truncation, branch overflow
or outside-range destinations, middle-of-instruction targets, overlapping
claims, instruction/worklist/range caps, indirect or far calls/jumps, far or
privileged returns, interrupt/syscall/system/undefined transfers, and
unclassified branch categories report deterministic `FailureReason` evidence
and cannot complete. Loops are bounded by boundary ownership and queue
deduplication. Only reachable instructions are decoded; unreachable padding is
not treated as execution evidence.

**Confirmed integration:** `RefrTransform.cpp` no longer scans raw bytes for
`E8`/`FF`. It processes each exact unwind range through the analyzer and
recursively resolves decoded out-of-range direct calls through a bounded
64-callee closure. Exact `(entry,begin,end)` duplicates are deduplicated;
inconsistent overlaps, unresolved calls, caps, and unsafe analyzed ranges
fail both closure and control-flow completeness. Schema 2, sample selection,
capture runner, promotion requirements, and offline placement/collision/CGID
behavior remain unchanged.

**Confirmed evidence and validation:** The vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` selects Zydis port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138`, version 4.1.1 port-version 1.
Official Zydis tag commit `a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`
defines `ZydisDecoderDecodeFull` at `include/Zydis/Decoder.h:257-259`,
branch types and instruction metadata at `include/Zydis/DecoderTypes.h:416-438`
and `:1066-1088`, and operand kinds at `include/Zydis/SharedTypes.h:203-234`.
The pinned container installed/link-checked `zycore` and Zydis, built the
plugin package, and standalone strict-Werror control-flow tests passed against
the same official API. No Skyrim process, profile, final modlist, or runtime
capture was accessed.

## 2026-08-21 - REFR runner finalization hardening correction

**Confirmed implementation:** The post-capture state machine now bounds the
dedicated wineserver shutdown, launcher graceful/TERM/KILL windows, and child
reaping. It removes a runtime child only after exact owned-process cleanup is
observed; otherwise it retains residue and returns nonzero. Normal and
abnormal/signal exits use the same bounded finalization path where initialized.
Preflight refusals write a truthful `not-launched` record when the capture child
and identity snapshot are available.

**Confirmed security contract:** Metadata and `SHA256SUMS` are secure-written,
readback identity/hash verified, and the manifest is checked against exactly
the existing expected top-level artifacts (the manifest itself excluded).
`proton-logs` remains optional diagnostic output and is intentionally outside
the success manifest. A success status requires the completion/schema gates,
required artifact preservation, cleanup, verified metadata, and verified exact
manifest; write/readback failure is explicit non-success.

**Confirmed executable validation:** Synthetic fixtures cover missing artifacts,
metadata and manifest write failures, TERM/abnormal exits, a hanging
wineserver/launcher path with a finite deadline, and exact manifest checks.
Discovery tests cover historical/standard candidates, unsafe modes, bounds,
hardlinks, oversize files, and the rule that any observed symlink prevents a
valid result even if another candidate exists. A hostile same-UID namespace
replacement between path checks remains outside the portable path API
guarantee; identity revalidation still rejects ordinary replacement.

## 2026-08-21 - REFR runner finalization recovery and one valid retry

**Historical implementation note:** The isolated REFR runner now redirects Gamescope
output to its dedicated runtime child and waits through a bounded graceful
shutdown window before TERM/KILL escalation. Its finalizer runs best-effort,
discovers exactly one owner-only regular `GrassOracle.log` under the isolated
Documents root without following symlinks, attempts to preserve safe
Oracle/Gamescope/INI artifacts, writes explicit outcome/boolean metadata when
initialized, and hashes exactly the existing expected top-level artifacts.
Missing, multiple, symlink, hardlink,
oversize, unsafe, and changed log candidates are explicit failure statuses.

The earlier validation counts in this historical entry predate the finalization
fixture correction. The earlier completed schema-1 runs' shared
Proton/GStreamer warnings are not assigned causal significance; they were
present in successful bounded captures as well.

**Confirmed retry sequence:** The first post-hardening invocation was refused
by the runner after an unrelated Skyrim process appeared between read-only
checks. No game launch occurred: a disposable owner-only runtime child had
already been created and cleanup removed it, leaving only the empty owner-only
capture directory as retained no-launch, non-evidence. After that process exited
naturally, the next new child was the
only actual game launch in this recovery and completed with
`capture_complete=true`, `failure_stage=complete`, and true launch, Oracle-log
discovery/preservation, completion-marker, schema-record, Gamescope, INI,
required-artifact, and cleanup booleans. Its exact expected artifact hash list
verified successfully with owner-only regular files and no symlinks; no runtime
child remained after cleanup.

**Normalized single-run result:** The valid retry's schema-2 record has
`status=partial-code`, 295 samples, three code ranges,
`direct_callee_complete=true`, `sample_selection_complete=true`, and
`control_flow_complete=false`; the target range is incomplete while both
direct-callee ranges are complete. This is valid partial evidence for the
runner/capture boundary, not a promotion input. The strict three-run analyzer
was not run across this single record, and no semantic digest, candidate class,
or native promotion is claimed.

## 2026-08-21 - Corrected-schema native REFR capture safe-failure boundary

**Confirmed preflight:** The tracked tree was clean at commit
`32c7da4f8543a1fdd649a189ab812badbc7863a8`; the pinned Skyrim executable and
Address Library hashes matched the runner contract, the project container
rebuild produced the current `GrassOracle` 0.3.43 plugin, and the focused
summarizer/runner-containment tests passed 12/12. The runner's pre-existing
Skyrim-process refusal guard was clear before launch.

**Confirmed private diagnostic:** One fresh isolated launch copied only the
authorized executable/plugin/Address Library inputs into a new owner-only
runtime child. The private Proton diagnostic shows SkyrimSE and the rebuilt
plugin loaded, but the controlled fixture did not emit a schema-2 capture
record or completion marker within the runner's bounded 120-second wait. The
runner cleaned the dedicated runtime/process and then failed closed while
trying to snapshot the absent `gamescope.log` artifact.

**Invalid/non-evidence:** This attempt has no valid capture record, so it was
not passed to the default three-run analyzer. No schema-2 metrics, semantic
digest, observation shape, candidate class, or promotion result can be
claimed. No second or third launch was attempted after the runner failure.

**Unknown/blocked:** The native transform convention remains Unknown and
`normalized-reference-space-v1-rz-ry-rx`, owner/reference placement,
collision, and CGID behavior remain unchanged. The smallest decisive next
step is to correct or independently validate the runner's incomplete-capture
artifact path (including bounded UI/fixture startup diagnostics), then repeat
three fresh sequential schema-2 launches under the same refusal and cleanup
guards. No game process was touched outside the dedicated child, and no
private path, raw log, or raw code is promoted into public evidence.

## 2026-08-21 - Exact direct primitive collision-shape catalog

**Confirmed:** The pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes base-first serialized
layouts for `bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
`bhkConvexVerticesShape` at `include/bhk.hpp:531-578,610-642,684-698` and
`src/bhk.cpp:111-117,151-163,196-202`, with Vector3/Vector4 and NiVector details at
`include/Object3d.hpp:89-106` and `include/BasicTypes.hpp:606-649`.

**Implementation confirmed:** A parallel exact primitive chain decodes the
existing collision-object/rigid-body prefix and direct leaves only. It retains
material/radius, opaque padding/property bits, finite vectors, independently
bounded convex vertex/normal vectors, and exact block EOF. Null/range/cycle/
wrong references, wrappers, truncation, trailing bytes, non-finite values,
invalid counts, caller-narrowed caps, and aggregate storage failures remain
fail-closed. The catalog joins optional typed primitive results and counters
without changing MOPP/CMSD statuses, triangle readiness, or CGID inputs.

**CLI contract confirmed:** Aggregate-only catalog mode is mutually exclusive
with `--private-manifest`, `--private-reference-manifest`, and
`--private-reference-placement-manifest`. The parser reports a stable
nonzero error immediately after argument parsing, before required plugin or
asset-source checks, private-path validation, or plugin/catalog work. Focused
CTest coverage exercises both separated and `=` option forms for all three
private outputs, standalone catalog-only help parsing, and the absence of
private output files.

**Unknown:** Havok/native units, filter/material conversion, primitive shape
conversion, owner/world/body composition, scene membership/order, overlap/ray
semantics, and native numeric equivalence. No runtime or proprietary capture
was needed; stock aggregate validation remains a separate offline-only census.

**Confirmed stock census:** The pinned-LZ4, read-only `--catalog-only` command
over the documented project `Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`,
and `Skyrim - Meshes0.bsa` sources decoded 8,135 of 8,141 distinct selected
assets and found 7,917 collision owners. Existing MOPP decoding yielded 5,722
serialized-ready owners. The primitive catalog retained 1,896 direct owners:
362 boxes, 18 spheres, 214 capsules, and 1,302 convex-vertices; 1,719 were
serialized-ready and 177 were exact payloads with semantic-unsupported status.
This is serialized coverage only and does not promote native collision,
triangle, scene, query, or CGID behavior.

## 2026-08-21 - Primitive serialized catalog in authoring inventory

**Confirmed:** `BuildCollisionAuthoringInventory` now carries the catalog's
direct-primitive result as a parallel, typed serialized-catalog dimension.
Each owner retains only primitive status, chain presence, semantic blocker
bits, typed leaf kind, and bounded error text; primitive shape arrays and
serialized payloads remain owned solely by the immutable catalog. Each asset
reports an aggregate primitive serialized status, ORed blocker mask, and sole
owner kind when unambiguous. Bound references receive the asset status, while
missing bindings remain a separate explicit counter.

**Confirmed:** The primitive decoder has one intentional semantic failure that
retains a fully decoded typed chain: `unsupportedConstraints`. The authoring
owner now preserves that raw chain status separately from its aggregate
`ownerNotReady` serialized-catalog status, including exact blockers, kind, and
error. Ready and constrained chains count toward typed shape/kind totals, but
only `serializedReady` counts toward serialized-ready totals. Every other
primitive decoder failure is chainless; CMSD-only statuses such as
`unsupportedNamedMaterials` and `unsupportedConvexPieces` fail catalog
accounting validation rather than being silently accepted.

**Confirmed:** Before any inventory output is produced, the join recomputes
primitive owner/ready/kind/unsupported totals from the source catalog and
compares them with every catalog counter. Unknown primitive statuses, chain
status/chain mismatches, missing serialized-ready chains, counter disagreement,
and kind-accounting overflow return transactional `invalidInput`. Existing
MOPP/CMSD statuses, triangles, input-work counters, and authoring behavior are
unchanged for the same inputs. Focused fixtures dynamically exercise box,
sphere, capsule, and convex-vertices propagation, MOPP-only and all explicit
non-ready classes, retained error-string capacity, deterministic repeats, and
malformed catalog cases. The same fixture invokes the production private
reference serializer and asserts both raw and aggregate primitive status fields.

**Confirmed CLI contract:** The public `collision-asset-selection` event is
now diagnostic schema 5 and adds only aggregate fields with explicit
`primitive_serialized_*` names. The aggregate-only `collision-asset-catalog`
event remains schema 3. The opt-in private reference manifest includes
per-reference, asset, and owner primitive status/blocker/kind/error metadata;
neither boundary claims conversion, units, transforms, scene membership,
query semantics, or generation readiness.

## 2026-08-21 - Corrected native REFR evidence boundary

**Confirmed:** Review corrections now project only approved nested sample
fields, report candidate aliases by the canonical reverse/sign/transpose
equivalence class, and keep X-only as an independent observation-shape gate.
Target and direct-callee ranges carry conservative control-flow completeness;
unsafe/truncated relative transfers and `FF /2`, `FF /3`, `FF /4`, or `FF /5`
forms are partial rather than silently complete. The pure classifier is in the
plugin build and CTest, whose checks are explicit under Release/NDEBUG.

**Confirmed:** The opt-in `--legacy-schema-1-partial` summarizer command
accepts only the known bounded schema-1 shape, rejects unknown nested/private
fields, migrates in memory with `control_flow_complete:false` and
`status:partial-code`, and reproduces the archived runs' corrected semantic
SHA-256 `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`:

```text
python3 tools/summarize_refr_transform_capture.py --legacy-schema-1-partial \
  captures/private/refr-transform-run7/GrassOracle.log \
  captures/private/refr-transform-run8/GrassOracle.log \
  captures/private/refr-transform-run9/GrassOracle.log
```

The command writes only normalized public output; it does not rewrite the
private records.

**Confirmed:** The runner uses `umask 077`, owner-only roots, held no-follow
descriptors or identity snapshots at private input-copy/write/launch/cleanup
boundaries, and randomized quarantine cleanup. A detected basename or
quarantine identity replacement fails closed and leaves residue; this is
scoped to a fresh owner-only private root and does not claim protection from
an adversarial same-UID process racing the namespace. Existing capture
permissions were already `0700` directories/`0600` regular files. Five
existing private Address Library files under `runtime/private` changed from
`0644` to `0600`; executable bits in the rest of runtime/private were not
recursively changed.

**Unknown/blocked:** Archived runs 7-9 are schema-1 records lacking corrected
control-flow metadata. In-memory migration is deliberately `partial-code` and
inconclusive (one admissible class, two aliases, no exact class, no X-only).
An unrelated Skyrim process was observed during recovery, so no fresh runtime
capture was attempted or touched.

## 2026-08-20 - Bounded native TESObjectREFR transform probe

**Question:** Can Skyrim 1.6.1170's native `TESObjectREFR::GetTransform`
rotation behavior be observed safely enough to decide whether the current
project-normalized REFR placement convention is native?

**Confirmed source boundary:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares REFR angle/location and
`GetTransform` at `include/RE/T/TESObjectREFR.h:73-81,428`; its implementation
resolves Address Library ID 19753 at `src/RE/T/TESObjectREFR.cpp:496-500`.
`NiMatrix3::SetEulerAnglesXYZ` at `src/RE/N/NiMatrix3.cpp:85-109` remains a
candidate formula only. The private audited Address Library maps ID 19753 to
RVA `0x2E8890`; ID 19754 is deliberately not used as an end bound.

**Implementation (Confirmed):** `src/RefrTransform.cpp` adds an opt-in mode
that validates the exact loaded function interval with
`RtlLookupFunctionEntry`, checks executable/readable ranges, hashes the target
and bounded in-module direct callees, and marks unsafe/truncated relative
transfers and indirect `CALL`/`JMP`/far `JMP` forms incomplete at range level.
It calls `GetTransform` only for loaded
static REFR records with parent CELL identity after the archived controlled
Riverwood fixture load. It restricted samples to that CELL and kept the lowest
FormID
set under a bounded visited-reference cap, avoiding traversal-order selection;
dynamic ACHR records are excluded because actor movement changed repeated
locations.
It emits fixed-width input/output float bits and no public raw code.
`scripts/run-oracle-refr-transform-isolated.sh` pins the executable and
private Address Library hashes and creates a fresh runtime/private Proton
prefix. `tools/summarize_refr_transform_capture.py` requires exactly three
distinct runs, rejects malformed/duplicate/inconsistent/partial evidence for
promotion, and tests Euler order/sign/transpose candidates.

**Synthetic validation (Confirmed):**
`tests/test_summarize_refr_transform_capture.py` covers three-run agreement,
axis/noncommuting discrimination, wrong runtime/identity, malformed bounds,
truncated samples, duplicate ranges/tokens, partial status, and raw-code
rejection. The matrix candidate set exposes an intentional transpose plus
all-axis-sign symmetry; it is retained as ambiguity rather than promoted.

**Native repeat result (Confirmed as capture evidence, not promotion):**
Private runs `refr-transform-run7`, `refr-transform-run8`, and
`refr-transform-run9` are archived schema-1 records with a distinct process
token, 295 samples, and three ranges each. Their legacy normalized semantics
agree at SHA-256
`515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
The stable normalized code-range digests are target RVAs `0x2E8890`:
`728bf839a3572a75e65268fa5a459f73e1847d48c7adc55f635cb38d0909e301`,
`0x3BF500`: `f717ad0a09b1fba4f7eb6b27a9375888034371355384684b853221118c33bcad`,
and `0xD198C0`:
`35ccf95db216c0cddd1689ca8d6813af698071231a0702b7c7ae5854ab5e4d65`.
The fixture supplies identity, Y-only, Z-only, and finite noncommuting XYZ
inputs but no X-only input. Conservative in-memory migration adds the corrected
control-flow field as false and classifies all three as `partial-code`; the
schema-2 normalized semantic SHA-256 is
`1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`.
The corrected analyzer reports one admissible equivalence class with two
aliases and no exact class, so `gate_satisfied=false`. X-only remains an
independent shape requirement and cannot resolve the alias. Translation equals
the recorded location bits and output scale equals input scale in these
records, but these observations do not establish root, scene, Havok, or
collision-body behavior. A live corrected-schema repeat is blocked while an
unrelated Skyrim process is running; it was not touched.

**Conclusion (Unknown):** The bounded native capture is repeatable, but no
native runtime transform convention has been promoted. The existing
`normalized-reference-space-v1-rz-ry-rx` convention stays diagnostic.
REFR-to-NiAV/root and collision-body composition require separate fixtures
and remain Unknown. Raw runtime artifacts belong only under ignored
`captures/private/`.

## 2026-08-20 - Exact Soul Cairn missing-VHGT initializer

**Question:** Can the four Dawnguard Soul Cairn primary-LAND placement failures
be completed from an exact loaded initializer contract without neighbor data,
allocator assumptions, or a WRLD-only approximation?

**Evidence (Confirmed):** `GrassOracle 0.3.42` admitted only Skyrim
`1.6.1170.0`, used the private Address Library copy at
`runtime/private/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin`
(SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`), and
captured the exact ID 18788 range `0x2ACF00..0x2AD0E0` (`0x1E0` bytes). The
second controlled log is private run
`captures/private/20260821T022739Z/`, with log SHA-256
`4a6db8aca3ed4694b945a1c9e055d100f0d5acaa4ad4124412c2c73384834768` and
summary SHA-256
`5737ca685cee3f5a97d43e44937152a9a3a47027ef3029cb1a3ffe07f153a1fe`.
Raw code bytes are ignored private artifacts and are not committed.

Only direct callees with exact complete bounds were followed: ID 18802
`0x2AEC50..0x2AEF00`, ID 18960 `0x2B69F0..0x2B6A20`, ID 20483
`0x3077A0..0x3077F0`, and the six-byte ID 109694 thunk
`0x153CF48..0x153CF4E`. The allocation body explicitly writes the `0x49D0`
size's `+0x4888/+0x488C` extents, `+0x49B8` storage, and `+0x49C0=0`; the
coordinate callee copies or zeros the two CELL XCLC dwords; the default-height
callee returns the audited WRLD default path. ID 18788 then writes all four
289-float planes from that default, all four packed-normal planes as
`[0,0,127]`, all four color planes as `[255,255,255]`, and clears all four
percent planes through the exact thunk. This closes the relevant loaded fields
without claiming allocator zero-fill or neighbor borrowing. The pinned
CommonLibSSE-NG checkout at commit
`b93280e832f263dbef44e44cbe2936622a02f91a` defines the corresponding
`LoadedLandData` offsets at
`research/upstream/commonlibsse-ng/include/RE/T/TESObjectLAND.h:62-82` and
WRLD default-land-height at
`research/upstream/commonlibsse-ng/include/RE/T/TESWorldSpace.h:200-221`.

**Implementation (Confirmed):** `offline/src/LandscapeRecords.cpp:158-277`
adds one immutable approval context for the exact four-record/state guard and
initializes the represented primary height, normal, and color planes. The
context carries winning LAND/CELL/WRLD source plugin/index provenance and the
effective WRLD contract: DNAM land-height bits `0x00000000`, raw WNAM
`0x0000003C`, resolved parent `Skyrim.esm:00003C`, and PNAM `0x0004`.
`offline/tools/CompilePlan.cpp:1173-1253` builds and applies the same context
at planning, retaining only a checked compact index in each job and the full
contexts in a four-entry immutable plan-local snapshot; the assembly seam
rebuilds and compares that context against the indexed snapshot before
applying it. The guard handles source-plugin
encoded IDs passed by `PluginScanner` by comparing local 24-bit IDs only after
all provenance/state/key guards pass. Four positive tuples and provenance,
WRLD-state, coordinate/plugin, and no-mutation rejection cases are covered by
`offline/tests/PackedInstanceTests.cpp:1355-1494`. `src/Plugin.cpp:85-180`
keeps all capture bounds explicit, and
`scripts/run-oracle-isolated.sh:34-68` constrains the Address Library source
to the private runtime overlay while preserving strict hashing.

**Validation (Confirmed):** Standard and pinned-LZ4 builds and CTest matrices
passed 28/28 with no more than four build jobs. The standard five-master
compile used only project `Skyrim Special Edition/Data/*.esm` copies and
produced 52,183 ready cells, zero placement failures, 110,357,625 candidates,
19,517,021 instances, and 624,544,672 payload bytes. The four formerly failed
cells are ready with instances `4645, 2436, 14726, 3238` respectively. A
field-by-field placement comparison found no changed placement field among the
other 52,179 cells; the pinned-LZ4 five-master summary matched the standard
summary. The controlled isolated stock Skyrim process was used only for the
loaded-code capture. No user modlist process or final mod-manager/Steam/
Fluorine profile was accessed or altered; no runtime LAND behavioral probe,
cache generation, NGIO, or collision mode was used.

**Conclusion:** The exact initializer is **Confirmed** for the four pinned
records and implemented narrowly. Generalization to other records remains
**Unknown** and is tracked in `docs/UNKNOWNS.md`; unsupported variants retain
the safe `missing-height-data` result. The experiment is complete in
`docs/experiments/soul-cairn-missing-vhgt-initialization.md`.

## 2026-08-20 - CMSD-local compressed-mesh geometry boundary

The pinned Nifly, OpenMW, and PyNifly sources establish a clean-room local
decoder fact set: big triangles use big-vertex XYZ values; chunk vertices use
`translation.xyz + float(u16) / 1000.0f`; strip lengths consume their full
index runs with alternating winding; remaining indices are flat triples; and
chunk vertex bases advance by prior vertex-triplet counts. **Inference (tool
convention):** PyNifly's pinned writer uses `65535` for an untransformed and
unlinked chunk; NifXML confirms the `u16` transform-index/reference fields but
does not prove native no-transform or linkage semantics. These facts are cited
line-by-line in `docs/SOURCES.md` and the focused note
`docs/research/nif-compressed-mesh-local-geometry.md`.

The new `DecodeNifCompressedMeshLocalGeometry` API is **Confirmed** only as a
bounded normalized local-space adapter through project-authored synthetic
tests. It performs checked preflight, finite/index/strip/remainder validation,
non-degenerate `CollisionTriangle` validation, deterministic stable keys, and
all-or-nothing output. Non-sentinel transforms and chunk references are
explicit unsupported results; no NifSkope transform formula is applied. The
adapter also caps aggregate input elements/bytes before deep scans. Native scaling,
rigid-body/world transforms, materials/filters,
shape keys, MOPP execution, scene membership, native ordering, and query
equivalence remain **Unknown**. The decoder is deliberately not wired to
providers, generation, or the CLI; ADR-0019 records this boundary.

Validation for this isolated change is recorded in `docs/build-report.md`.

## 2026-08-20 - Metadata-only isolated process ownership census

**Question:** Why does the exact isolated Skyrim image not appear in the
runner-owned descendant tree, and can a bounded kernel-visible relation be
recorded without weakening the loaded-memory observer?

**Implementation (Confirmed):** The explicit
`--diagnose-process-ownership` runner mode uses
`tools/diagnose_process_ownership.py` and is mutually exclusive with
`--capture-loaded-window`. It hashes and holds the exact overlay executable,
requires the exact device/major/minor/inode and one offset-zero image mapping,
checks the target RVA against the PE/image mapping without reading it, requires
canonical `STEAM_COMPAT_DATA_PATH` and `WINEPREFIX`, and binds launcher
UID/start-time with a retained pidfd. It globally samples only bounded numeric
same-UID `/proc` entries, walks every bounded process thread's children, and
  records only normalized session, process-group, cgroup, parent-chain, and
  descendant relation fields in a held-directory create-new private metadata
  transaction. Its current implementation streams and caps aggregate
  PID/thread/child/map/metadata work, checks deadlines during enumeration,
  resets stability across zero-match samples, and revalidates launcher and
  candidate identities. It contains no process-memory, ptrace, code-window,
  cmdline, or raw-map output path (`tools/diagnose_process_ownership.py:1-1057`,
  `tests/test_diagnose_process_ownership.py:1-502`).

The bounded read path preflights remaining aggregate byte budget before every
read, counts map lines and child tokens before invoking their parsers, reserves
thread/tree capacity before append, incrementally queues child identities, and
checks deadlines inside map matching. The runner keeps observer-ready metadata
provisional until final validation, hashing, and runtime cleanup; abnormal
traps remove it. These boundaries are synthetic-test validated only.

**Controlled evidence (Confirmed):** Two pre-fix disposable launches
(`ownership-census-01` and `ownership-census-02`) reached the isolated
collision completion marker but failed before producing a census result: the
first treated an unrelated deleted map as fatal, and the second rejected an
unrelated map with an out-of-range (>uint32) offset outside the per-process
churn boundary. They are retained as invalid implementation diagnostics, not
ownership observations. The post-fix launch (`ownership-census-03`) completed
the metadata-only census and wrote a private `ProcessOwnership.json`. It
sampled 173 times with `scan_capped:false`, observed no file-backed exact image
inode match (zero exact image observations), zero exact-prefix observations,
zero candidates, and 4,157 bounded churn skips; no process-memory read or code
artifact was attempted.

The aggregate streaming/deadline hardening and stability regressions below
were added after that historical run. The 173-sample result is preserved as
evidence from its exact implementation and was not rerun or retroactively
attributed to the newer caps.

**Conclusion:** **Confirmed:** the global metadata census did not observe an
exact image/prefix match during this run and therefore recorded no descendant,
session, process-group, cgroup, or parent relation. **Unknown:** whether the
Wine image is too short-lived, mapped under a transient/deleted identity, or
environment-inaccessible to this global observer. The smallest next experiment
is a runner-created ownership primitive or pre-launch supervisor/cgroup scope
that can bind the exact process without global name matching. Existing
descendant, image, prefix, and no-memory gates remain mandatory.

## 2026-08-20 - Deterministic normalized collision geometry and BVH

**Question:** Can the standalone compiler provide a deterministic, bounded
triangle query primitive without guessing native NIF/Havok/MOPP conversion or
Skyrim ray semantics?

**Implementation (Confirmed):** `CollisionTriangle` validates finite binary32
vertices, enclosing AABBs, exact nonzero area, and stable `(body, triangle)`
identities (`offline/src/CollisionGeometry.cpp:35-114`). `CollisionBvh`
canonicalizes by identity, chooses the largest centroid extent with fixed
X/Y/Z tie order, stable-sorts ties by identity, and emits deterministic
pre-order leaves (`offline/src/CollisionBvh.cpp:522-667`). Internal geometry,
centroid, intersection, and normal arithmetic is explicit binary64, guarded by
compile-time IEEE binary32/binary64 checks
(`offline/include/ogc/CollisionGeometry.h:11-21`).

**Fail-closed boundary (Confirmed):** Queries require a completed successful
build; default-constructed, empty-build, and failed-build instances return
`unsupported` rather than treating missing geometry as empty space
(`offline/src/CollisionBvh.cpp:457-485,698-709`). Endpoint and backface options
default to `unknown`; callers must select
`MakeNormalizedCollisionRayQueryOptions()` or another explicit policy. Unknown
and out-of-range enum values fail closed through exhaustive validation
(`offline/include/ogc/CollisionBvh.h:66-83`,
`offline/src/CollisionBvh.cpp:102-158`).

**Validation (Confirmed):** Deterministic repeated/shuffled builds, endpoint and
backface policies, malformed/degenerate/extreme geometry, state gating, invalid
enum casts, and output bounds are covered by
`offline/tests/CollisionBvhTests.cpp:80-350`. The fixed-seed differential corpus
deliberately includes 32 broad stacked interior triangles and requires at least
4,096 actual ordered hits while comparing BVH and brute-force results
(`offline/tests/CollisionBvhTests.cpp:353-417`). The focused test and complete
offline CTest suite pass under the four-job build.

**Evidence boundary (Confirmed/Unknown):** NGIO source commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` records minimum-fraction versus
independent maximum-Z behavior and separate scene ownership, while pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` supplies
runtime declarations; neither establishes this primitive's endpoint,
backface, or coplanar rules. Native NIF/Havok/MOPP conversion, scene
membership, filters, phantom overlap, and engine numeric/ordering equivalence
remain Unknown. The dedicated boundary is pinned in
`docs/research/offline-collision-bvh.md:9-60`.

## 2026-08-20 - Synthetic NGIO collision/cliff scene-query adapter

**Question:** Can the pinned NGIO ordinary-collision and cliff-relocation
state machine be represented as a deterministic offline `GrassSceneQuery`
without inventing native scene extraction or Havok primitive behavior?

**Source evidence (Confirmed):** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` supplies the source-visible
ordinary/cliff ordering, owner-versus-active CELL roles, strict fraction and
height reductions, visual-shape branches, 600-unit upward ray, immediate
higher-cliff slope checks, and four support rays
(`src/Hooks.cpp:237-305`, `src/RaycastHelper.cpp:49-143,169-489,521-855`,
`src/Util.cpp:54-252`). CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` is runtime declaration evidence,
not native conversion proof.

**Adapter behavior (Confirmed by implementation/tests):**
`NgioCollisionSceneQuery` consumes only explicit synthetic provider results.
It owns settings spans and visual names, requires sorted stable body metadata,
preserves collector order, bounds provider/settings work, and rejects unknown
or malformed policies and provider facts. It distinguishes owner phantom
queries from active legacy/upward/support rays, preserves independent ray
minimum-fraction and maximum-Z selections, handles phantom cliff priority and
legacy visual `hitCliff` source-undefined control flow, and retains
fit-to-slope state through support/recheck failure. Source useful bounds,
floating phantom dimensions, integer-truncated support offsets, absent visual
objects, and missing-base false-cliff behavior are regression-tested in
`offline/src/NgioCollisionSceneQuery.cpp:735-1494` and
`offline/tests/NgioCollisionSceneQueryTests.cpp:218-895`.

**Validation (Confirmed):** `cmake --build build/offline --parallel 4`, the
focused scene-query executable, and the complete 18-test offline CTest suite
pass. The dedicated design note is
`docs/research/ngio-offline-scene-query.md:8-166`.

**Boundary (Unknown):** This is a normalized state-machine/provider seam only.
Native NIF/Havok/MOPP extraction and conversion, scene membership, filters,
phantom cache behavior, endpoint/backface/
coplanar semantics, and engine primitive, numeric, collector, or NGIO
equivalence remain unknown. The adapter is not wired as the production default;
future providers must resolve those boundaries explicitly.

## 2026-08-20 - Normalized collision scene provider ray adapter

**Question:** Can the normalized triangle/BVH core provide a bounded,
deterministic ray path to the accepted NGIO state machine without conflating
unknown scenes with empty collision?

**Implementation (Confirmed):** `NormalizedCollisionSceneProvider` deep-owns
scene identities, triangle data, optional FormKeys, and body metadata. Builds
are all-or-nothing: identities are canonically ordered, bodies are sorted and
validated, every triangle body has metadata, orphan metadata is rejected, and
one `CollisionBvh` is built per nonempty scene. A successful build with a
zero-triangle scene reports that identity as ready/no-hit; an unbuilt provider
or unknown identity reports unsupported. Checked scene/input/query limits,
stable hit/body ordering, and one preallocated bounded hit workspace are
implemented in `offline/include/ogc/NormalizedCollisionSceneProvider.h:20-163`
and `offline/src/NormalizedCollisionSceneProvider.cpp:1-715`.

**Adapter boundary (Confirmed):** Ray requests must be finite, explicitly
ray-shaped, zero-extents, distinct endpoints, and carry a positive finite
vertical span; endpoints are authoritative rather than being compared against
a recomputed difference at large float coordinates. Hits use
the explicit project normalized inclusive/two-sided policy from
`MakeNormalizedCollisionRayQueryOptions()`; this is not a claim about
Skyrim/Havok endpoint or backface behavior. Provider-owned identity pointers
and returned spans are borrowed until the next provider operation, including
Build/rebuild, and the provider is intentionally not reentrant or thread-safe.
Texture sampling, phantom overlap, and visual-shape
classification return explicit unsupported results with known/unknown scene
identity preserved.

**Validation (Confirmed):** Project-authored tests cover rollback, deep
ownership, shuffled-input determinism, duplicate/missing/orphan metadata,
malformed geometry and requests, resource caps, unknown versus explicit empty
scenes, hit/body/collector ordering, unsupported operations, owner/active
scene routing through `NgioCollisionSceneQuery`, and 2,000 repeated queries
without workspace growth (`offline/tests/NormalizedCollisionSceneProviderTests.cpp:1-536`).
The provider does not wire NIF/Havok/MOPP extraction, asset catalogs,
production scene construction, BaseLand compilation, or the CLI.

**Evidence boundary (Unknown):** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` (`src/Hooks.cpp:237-305`,
`src/RaycastHelper.cpp:49-143,169-489,521-855`) and CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` support the surrounding source
contract and declaration pin only. Native scene membership/filtering,
collector order, primitive overlap, endpoint/backface/coplanar behavior,
world transforms, and numeric or engine equivalence remain unknown.

## 2026-08-20 - External loaded-memory window attempt

**Question:** Can a separately controlled runner capture a bounded loaded-code
window for the exact scaled `GetContainer` leaf without restoring plugin raw
code output?

**Implementation (Confirmed):** `tools/capture_process_window.py` is an
external, opt-in helper. The runner records and passes the launcher's expected
UID/start time immediately after spawn. The helper binds that identity before
filesystem/image work, retains a root pidfd where available, and revalidates
the same root identity before, during, and after every bounded same-user
descendant/thread traversal. It requires both matching Proton prefix variables
when a prefix is supplied, and one canonical overlay `SkyrimSE.exe` mapping at
offset zero with matching device/minor/inode identity. It derives the loaded PE
base from that mapping, requires the target window to fit wholly inside one
readable/executable image mapping and PE image bound, reads at most 4096 bytes
through read-only `/proc/<pid>/mem`, and revalidates process/map/image identity
after the read. Private output is a transaction through held no-follow
directory descriptors with fixed create-new, mode-0600 files, fsync,
post-write validation, and rollback.
`tools/analyze_loaded_window.py` provides a bounded private reachability
analysis. It uses a positive allowlist of ordinary data/control instructions,
strict direct branches and near returns, and rejects unknown, privileged,
trap, system, far-return, indirect, truncated, or out-of-window flow. Neither
helper gives the plugin an output path or writes public/raw code. The runner's
observer lifecycle escalates TERM to KILL after a bounded grace period before
waiting for the child.

**Controlled result (Confirmed):** The three sequential `final7-0-01` through
`final7-0-03` attempts predate these hardening changes and are explicitly
invalid/non-evidence. One fresh post-hardening retry (`final7-hardened-01`)
reached the collision completion marker but failed closed before a memory read;
it retained the explicit diagnostic `expected one descendant image process,
found 0`, no loaded-window binary, and no metadata. The explicit disposable
process/runtime target was cleaned after the run; no global process was
matched by name.

**Conclusion:** **Confirmed:** the hardened observer and decoder fail closed
before retaining an unverified process/window, and synthetic tests cover maps,
thread-complete bounded process trees, identity gates, safe transactional
output, branch reachability, trap/system rejection, truncation, indirect
control flow, and digesting. **Unknown:** loaded GetContainer bytes and
complete leaf semantics remain unavailable; no code range, child, ownership,
MOPP, or compressed-mesh result is promoted. The smallest decisive next
experiment is a runner-owned PID handoff or supervision change that keeps the
process a verified descendant and canonical overlay image. Weakening the gate
to a name/global process match would be unsafe.

## 2026-08-20 - Loaded-code range boundary for the scaled/container probe

**Question:** Can the exact scaled-root GetContainer path and the returned
unknown container be captured as bounded loaded executable code suitable for
two-path layout analysis?

**Implementation (Confirmed):** Development probe `GrassOracle 0.3.41` uses
capture schema 4. It records only module-relative target/begin/end/size and a
SHA-256 for a target whose loaded address is inside audited executable memory
and whose exact range is returned by Windows x64 `RtlLookupFunctionEntry`.
Ranges are capped at 64 entries/256 KiB each/4 MiB aggregate, checked for
overflow/readability, and hashed in memory only. The schema retains
`raw_dump_written` solely as a compatibility field and the probe rejects or
emits no `true` value; neither the plugin nor runner writes loaded code. The
probe still calls only the already established typed
`hkpShape::GetContainer` accessor; it does not invoke an unknown container
method, cast the container, or read a child field. The runner rechecks
source/overlay plugin and Address Library hashes.

**Loaded result (Confirmed):** Six sequential fresh isolated processes (three
per selected private serialized-ready input) completed through the hardened
runner. The exact scaled root remained runtime type `10`, vtable RVA
`0x19F2438`, candidate `hkScaledMoppBvTreeShape` (AE `240701`), with the prior
15-target/RTTI identity. No run produced a bounded code range: the proven
GetContainer target at RVA `0x0B21760` has no matching runtime-function entry,
and the accessor result in these runs did not yield an in-module container
vtable. The records therefore remain `unsupported-type`, with an empty code
range list and no child/layout read. The audited on-disk PE `.pdata` has no
entry covering RVA `0x0B21760`; the bounded PE32+ checker reports 120080
runtime-function entries and zero coverage for that RVA. Packed on-disk bytes
remain unsuitable as a function-boundary substitute.

The exact-three groups were selected from fresh runs `final6-0-02/04/05` and
`final6-1-01/03/04`. Their normalized-summary SHA-256 values are
`9de8d5986e64b06f981fc6097ff4e39db7784fca47546ed9fcc1398f1d3c840a` and
`85450e129992e2d2eadf64fe6204571e43f8d4229aa310c9b9232522f216f3d0`.
Other fresh repeats differed in the diagnostic `collision_flags` field and
were excluded from exact-three agreement, as required by the summarizer. The
nine final6 attempts are fully accounted for: six selected exact-three records,
two completed divergent-flag exclusions, and one earlier unselected group-0
diagnostic that failed before producing a manifest.

**Conclusion:** **Confirmed:** the bounded capture refuses to invent a code
range when runtime unwind metadata is absent, and the six records remain
non-ready. **Unknown:** the loaded function extent, unknown container
implementation, child ownership, and any constructor/destructor/accessor
relationship. The smallest decisive next experiment is a read-only controlled
capture or audited runtime source that supplies exact function boundaries for
the GetContainer target (and then two independent loaded-code paths); no
fixed-length scan, `ret` heuristic, child read, unknown virtual call, or cast is
safe.

## 2026-08-20 - Static PE packet for the scaled-MOPP vtable

**Question:** Does the audited on-disk Skyrim image expose enough exact code
and data-flow evidence to prove the `hkScaledMoppBvTreeShape` object size,
base relationship, immediate child offset, or ownership boundary?

**Confirmed image mapping:** The explicit `Skyrim Special Edition/SkyrimSE.exe`
has SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
Its PE image base is `0x140000000`; RVA `0x19f2438` lies in `.rdata` and maps
to file offset `0x19f1238`. The 15 pointer entries are, in order:
`0x0EED7A0`, `0x0A88860`, `0x0B24AE0`, `0x0B1A060`, `0x0B21760`,
`0x02F5DD0`, `0x0B24B40`, `0x0B246E0`, `0x0B24700`, `0x0B24840`,
`0x0B24970`, `0x0B244F0`, `0x0B24550`, `0x0B244B0`, and `0x1BC85F8`.
Entries 0-13 map to the PE `.text` section; entry 14 maps to `.rdata` and is
the same non-executable terminator observed by the identity capture. The
0x80-byte on-disk vtable window SHA-256 is
`8f0b5711bf1d25a8f6685ce92b09f9117c4488c95512ac1229a4a666a46a5199`.

**Confirmed RTTI:** The vtable's preceding complete-object-locator pointer is
at RVA `0x19f2430` and resolves to COL RVA `0x1BC8550`. The COL has x64
signature `1`, `offset=0`, `cdOffset=0`, type-descriptor RVA `0x20CA3D8`,
class-hierarchy RVA `0x1BC8578`, and self RVA `0x1BC8550`. The type descriptor
is `.?AVhkScaledMoppBvTreeShape@@`. The seven bounded hierarchy entries are
`hkScaledMoppBvTreeShape`, `hkpMoppBvTreeShape`, `hkMoppBvTreeShapeBase`,
`hkpBvTreeShape`, `hkpShape`, `hkReferencedObject`, and `hkBaseObject`, each
with observed `mdisp=0`, `pdisp=-1`, and `vdisp=0`. This independently matches
the runtime RTTI result, but RTTI inheritance still does not establish member
layout or safe base-compatible access.

**Static limitation:** Read-only `objdump` inspection of the on-disk target
windows at RVAs `0x0A88860` and `0x0B24AE0` does not produce trustworthy x64
function bodies and yields invalid/implausible instruction streams. The
image's packed on-disk code therefore cannot support constructor,
destructor, allocation-size, child-pointer, scale-field, or ownership claims.
No code-range XREF or second independent write/read path can be established
from this image. **Unknown:** the exact scaled-object size and every immediate
child/ownership offset. **Next decisive experiment:** capture bounded loaded
code windows for at least two independent constructor/destructor/accessor paths
in an isolated process, with module-relative RVAs and hashes, before promoting
any runtime field read.

## 2026-08-20 - Direct-Demand scaled-shape container boundary

**Question:** Does the exact scaled native root expose a proven immediate
container and owned child through the inherited runtime ABI, without requiring
an unproven headerless scaled-object layout?

**Implementation:** `GrassOracle 0.3.40` raises the development capture schema
to 3. After the exact `hkScaledMoppBvTreeShape` identity check, the probe reads
the inherited `hkpShape::GetContainer` virtual slot (slot `04`) through a
checked vtable read and calls only an in-module target. It requires a readable
`hkpShapeContainer` prefix, normalizes the returned container vtable to a
module-relative RVA, and compares it against the pinned
`hkpSingleShapeContainer` and `hkpShapeContainer` vtable candidates. The pinned
single-container declaration identifies the only candidate that could
authorize a future `+0x8` child read and later compressed-shape/wrapper checks,
but this milestone stops at container identity. An unmatched container is
retained as partial diagnostic evidence and remains non-ready; no scaled-class
cast, container child offset, MOPP field, or compressed-shape field is read.

**Pinned evidence:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares `hkpShape::GetContainer`
at `include/RE/H/hkpShape.h:103-110`, the base container ABI and size at
`include/RE/H/hkpShapeContainer.h:5-29`, the exact single-container child at
`include/RE/H/hkpSingleShapeContainer.h:9-24`, and the exact `hkpShape` prefix
at `include/RE/H/hkpShape.h:104-118`. Its candidate vtable IDs are
`hkpShapeContainer` AE `227227` and `hkpSingleShapeContainer` AE `227229` at
`include/RE/Offsets_VTABLE.h:4950-4951`; the compressed-shape candidates are
AE `241470`/`241472` at `include/RE/Offsets_VTABLE.h:6025` and the Skyrim
wrapper is AE `240660` at `include/RE/Offsets_VTABLE.h:5933`.

**Controlled result:** Six sequential fresh isolated processes, three per
private selected input, completed through the hardened runner. All six
reproduced root type `10` (`kMOPP`), exact root vtable RVA `0x19F2438`,
`hkScaledMoppBvTreeShape`/AE `240701`, the same bounded vtable-target digest
`e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`, and the
same root RTTI type. The inherited call returned a readable container, but its
observed vtable RVA was `0xEE6360`, matching neither pinned container
candidate. The container was therefore recorded as `present:true` and
`unmatched`, and no child was read. Exact-three independent summaries agree;
the group normalized-summary SHA-256 values are
`05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` and
`2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791`.

**Conclusion:** **Confirmed:** the inherited slot is callable in these fresh
processes and produces a stable readable container pointer whose vtable is not
one of the pinned single/base container identities. **Inference:** the
returned object is likely a Skyrim-specific or otherwise unrepresented
container implementation, but no class name or layout is inferred from the
RVA alone. **Unknown:** the concrete container layout, immediate child
ownership, scaled-object size, serialized-wrapper/post-processing path, and
all MOPP/compressed-mesh mappings. The smallest next experiment is bounded
loaded-code capture covering two independent constructor/destructor/accessor
paths for the scaled/container objects, with module-relative RVAs and hashes;
until those paths agree, no child offset or field cast is safe.

## 2026-08-20 - Direct-Demand native MOPP identity capture

**Question:** What exact runtime class produces the stable native root that
reported `hkpShapeType::kMOPP`, and can its immediate layout be promoted safely?

**Implementation:** Development-only `GrassOracle 0.3.39` extends the collision
capture schema to version 2. Before any concrete MOPP field access, it validates
the Skyrim module range, records the root vtable as a module-relative RVA,
matches all four pinned MOPP candidates through a parser-neutral exact-RVA
matcher that rejects ambiguous aliases, bounds a virtual-target prefix with an
explicit termination flag (never a complete-vtable claim), and parses strict
MSVC x64 RTTI locator/type/class-hierarchy records (absolute in-module locator,
signature 1, self-RVA, and hierarchy signature checks). RTTI records are capped
at 128-byte names and 16 bases; PMD offsets and attributes are copied as fixed
width values. Headerless `hkScaledMoppBvTreeShape` and `bhkMoppBvTreeShape`
matches remain unsupported because the pinned checkout provides no concrete
layout headers for them. Old schema-1 records are rejected by the summarizer.

**Pinned evidence:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` defines
`hkMoppBvTreeShapeBase` and `hkpMoppBvTreeShape` layouts at
`include/RE/H/hkMoppBvTreeShapeBase.h:12-35` and
`include/RE/H/hkpMoppBvTreeShape.h:8-31`. Its AE vtable IDs are 227765,
227767, 240701, and 240703 at `include/RE/Offsets_VTABLE.h:4974-4975,5944-5945`;
RTTI IDs are 397682, 397683, 398708, and 398709 at
`include/RE/Offsets_RTTI.h:5454-5455,6481-6482`; and
`NiRTTI_bhkMoppBvTreeShape` is 411693 at
`include/RE/Offsets_NiRTTI.h:372`. The headerless Skyrim-specific candidates
remain identity-only evidence.

**Controlled result:** After the strict-RTTI and prefix-digest rebuild, the
final groups `20260820-nif-collision-identity-final4-0-01..03` and
`20260820-nif-collision-identity-final4-1-01..03` each passed the independent
exact-three summarizer. Every run was `unsupported-type` with an unattached
one-owner graph and runtime type 10 (`kMOPP`). An earlier post-hardening
group-0 repeat (`final2-0-03`) was retained as an invalid diagnostic because
its `collision_flags` differed; its exact vtable/RTTI identity still matched,
but the full normalized record did not, so it is excluded from mapping claims.
The final4 groups repeated the exact Skyrim
module-relative vtable RVA `0x19f2438`, vtable identity
`hkScaledMoppBvTreeShape`, AE ID `240701`, vtable-target digest
`e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`, RTTI
type `.?AVhkScaledMoppBvTreeShape@@`, 15 bounded targets, and seven RTTI base
descriptors. Their diagnostic digests are respectively
`838e928ed6d688293766d830b7e8cbebaf59df44e2ccaa058c9eb28b6448a880` and
`8f4e0a417ace1b00ec77ebe86c20f17bd7479522343d90ba4bfc5d3a12020397`; the
normalized-summary digests are
`229895ac1b423dbdf6b940420868da891a39e49b45c975d0d38354a50432cb3b` and
`a1318e927fc99ebfacc00de70b2b5c467b7096fb2593da6e80b592713b3bf989`.

**Conclusion:** **Confirmed:** the unidentified root is the exact
`hkScaledMoppBvTreeShape` identity in all six valid fresh processes, and its RTTI
hierarchy names `hkpMoppBvTreeShape` and `hkMoppBvTreeShapeBase` as bases.
**Inference:** the runtime object is related to the pinned MOPP hierarchy;
RTTI inheritance does not prove the missing scaled-object member layout or
safe base compatibility. **Unknown:** the immediate serialized-wrapper to
scaled-native construction/post-processing boundary and child ownership.
No concrete MOPP fields, MOPP bytes, triangles, queries, attachment, or Havok
semantics were accessed or claimed.

## 2026-08-20 - Direct production Demand collision-loader capture

**Question:** Does the exact production `RE::BSModelDB::Demand` entry point
return a link-complete native collision chain for the two private
serialized-ready dominant-chain selections from the selector/catalog pass?

**Implementation:** `GrassOracle 0.3.38` adds an opt-in collision-only mode.
It validates one private relative `meshes/*.nif` input, skips all existing
grass instrumentation and fixture work, schedules the direct call after
`kDataLoaded`, retains the returned `NiPointer<NiNode>`, and defers capture by
one game task. The call wrapper uses the pinned CommonLibSSE-NG
`b93280e832f263dbef44e44cbe2936622a02f91a` `DBTraits::ArgsType` contract and
`RELOCATION_ID(74040,75782)`. Bounded capture validates concrete vtables before
casts, checks root/owner/body links, requires an unattached root/body, copies
MOPP bytes only into bounded private process memory for hashing, and emits
fixed-width counts/field bits with no native addresses or raw bytes. Incomplete
captures retain a diagnostic digest distinct from the ready semantic digest.

**Controlled result:** The historical 0.3.38 captures used the fail-closed
runner with exact stock `SkyrimSE.exe` and Address Library hashes and a fresh
dedicated Proton prefix and overlay for each process. The final 0.3.39 captures
use the hardened runner, which also verifies source/overlay `GrassOracle.dll`
hashes and accepts only non-ready partial evidence statuses. The historical
runner revision predates those plugin/status gates; the distinction does not
change probe semantics. The operator supplied the two model
paths selected by the existing private ignored manifest; the runner does not
independently bind model paths to that manifest or archive contents. Three
sequential fresh processes per input all exited zero at the runner level and
emitted valid schema-1 JSON with
`status:"unsupported-type"`. For selected A, all three normalized diagnostic
digests agree at
`29bad40cdfeefafba9123101b219b3e1e16e71493836379a4e85cad37ebfbc25` and the
summary digest is
`58b866e24c4dcbcf983e6a31bf462b80b1ff3fe7f8df43aeeceb3cf8b46a5db7`. For
selected B, all three agree at
`09b8cf076da24a8d53b5c74199ba00c510b10e082c8d7597e2951f98f34c7031` and the
summary digest is
`aa6fe1acec289827b8f87df3c965da3de52594433acaf0899a2294540cb67368`.
Each returned a root with `root_parent_null:true`, one scene object, one
collision owner, the expected `bhkCollisionObject`/selected rigid wrapper, an
exact `hkpRigidBody` vtable, and `body_world_null:true`. Each native root shape
was present and reported runtime `hkpShapeType::kMOPP` (`10`), but its vtable
matched neither the pinned `hkpMoppBvTreeShape` nor
`hkMoppBvTreeShapeBase`; no MOPP-child or compressed-mesh link was promoted.

**Conclusion:** **Confirmed:** the exact direct production entry point is
callable in the isolated lifecycle and returns a stable unattached partial
graph for both selected inputs. **Unknown/blocked:** this capture does not
establish the concrete runtime shape class or link-complete serialized-MOPP to
compressed-mesh conversion. The probe deliberately does not guess a vtable,
execute MOPP, reconstruct triangles, attach a scene, run queries, or claim a
field mapping. The smallest decisive next step is an exact runtime identity or
loader post-processing boundary for the `kMOPP` root, not a guessed cast or
hook. Private logs remain under ignored `captures/private/`; no raw bytes were
published or committed.

## 2026-08-20 - Explicit collision asset selector and native seam audit

**Question:** Can the bounded collision catalog consume a reproducible winning
generic-base/model inventory from the explicit Skyrim.esm-plus-Update.esm
corpus, and is an exact native post-link collision-loader seam established
well enough to begin a passive runtime probe?

**Implementation:** Added `BuildNifCollisionAssetRequests` as a parser-neutral,
immutable selector boundary and `offline_nif_collision_asset_select` as an
explicit-input diagnostic. The selector preserves first-reference inventory
order, requires positive reference counts and strictly increasing first-
reference ordinals, selects only decoded generic models with live winning
records, rejects duplicate bases, malformed decoded rows, and
snapshot/provenance/type disagreement, and applies checked per-path, aggregate
path-byte, request-count, and inventory-count limits. The
diagnostic reuses the existing winning-record, placed-reference, base-object,
ordered-source, catalog, directory, graph, and serialized-chain boundaries.
Its stdout is aggregate diagnostic NDJSON; model paths, source locations, hashes,
and field summaries require an explicit private manifest path.

**Controlled stock result:** Using only explicit `Skyrim.esm`, `Update.esm`,
`Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa` inputs, with the archives in
highest-to-lowest order, the pinned-LZ4 selector reported 880,125 winning
records, 713,023 placed-reference entries, 15,970 base entries, 12,185 decoded
models/requests, 8,141 distinct assets, 8,135 decoded assets, six missing
assets, zero provider read failures, 49,175 reachable AV objects, 7,917
collision owners, and 5,722 serialized-ready owner results. A private,
ignored manifest records two distinguishing serialized-ready dominant-chain
inputs: their asset sizes/hashes, MOPP opaque sizes/hashes/offset bits, rigid
wrapper names, compressed counts, and source provenance. The selected pair
differs in rigid wrapper (`bhkRigidBodyT` versus `bhkRigidBody`), MOPP opaque
size/hash, and compressed transform/chunk counts; one selected chain also
contains 1,271 big vertices and 1,901 big triangles. No raw bytes were
published. The public non-sensitive summaries for the pair are: selected A,
616,411 asset bytes
(`f0530c8f64bb68dd75a70f95d16cc7b7302ed170ac39e72e5f59b9d51bdb711c`),
66,558 opaque MOPP bytes
(`6ba76089edcda953a4d746c404a29957646bfa1e841fce075d5d8a7e6ec13baf`), one
transform, 44 chunks, 1,271 big vertices, and 1,901 big triangles; selected B,
77,543 asset bytes
(`d7cbb1c68a8a5a4d04611f5b3d35451838dc84633d9ad41f1e95337dfbeeed99`),
6,049 opaque MOPP bytes
(`62845621d7867ea6a7efa8da1258b775ab8db33328f66018169c0a5f513590b5`), three
transforms, three chunks, and chunk transform indices `0,1,2`. Both have zero
serialized material-width arrays, zero named/convex pieces, and the canonical
serialized-ready blocker mask.

**Seam audit at the selector-only stage:** **Unknown:** no exact runtime call
site or passive post-load/link, pre-attachment ownership seam was established.
CommonLib's
pinned declarations expose virtual `LoadBinary`/`LinkObject` methods and
runtime links/fields, but do not identify a proven loader capture callback in
the audited loaded image (`include/RE/B/bhkCollisionObject.h:15-37`,
`include/RE/B/bhkCompressedMeshShape.h:18-38`, and
`include/RE/B/bhkCompressedMeshShapeData.h:15-51` at CommonLib commit
`b93280e832f263dbef44e44cbe2936622a02f91a`). `NiAVObject::GetCollisionObject`
is a post-load accessor (`src/RE/N/NiAVObject.cpp:54-59`), and NGIO's
`GetAVObject` helper resolves a query body to an AV object
(`src/Util.cpp:54-58` at NGIO commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`); neither is a loader seam.
Existing GrassOracle ranges covered grass placement and the direct cell
fixture only at this stage. No collision hook, probe version, runtime launch,
Address Library file read, or native mapping claim was made in this selector
pass; the following log entry records the later direct-Demand capture.

**Conclusion at that stage:** **Confirmed** for the selector/catalog
prerequisite and the bounded stock inventory result. The smallest decisive next step is an exact
runtime link-complete loader seam (or a direct production loader call path)
with type/ownership evidence. Until that exists, the loader-conversion
experiment remained unrun at that historical checkpoint; all runtime
conversion, triangles, Havok, attachment, MOPP, filters, and query-order
questions remained Unknown.

## 2026-08-20 - Controlled stock CLI validation of exact resume

**Question:** Does the pinned-LZ4 `offline_compile_plan` preserve the exact
resume policy through a real Skyrim.esm-plus-Update.esm corpus, including
all-existing reuse, mismatch refusal, and one-missing-leaf publication?

**Inputs and boundary:** The run used only the explicit stock inputs already
identified in `SOURCES.md`: `Skyrim.esm`, `Update.esm`, `Skyrim - Meshes1.bsa`,
and `Skyrim - Meshes0.bsa`, in highest-to-lowest archive order, with
`Skyrim.esm` followed by `Update.esm`. It supplied
`--allow-unverified-empty-cgid`; no runtime, NGIO, mod-manager/profile state,
reserved modded-game path, or collision scene was accessed. Output and logs
were disposable files under `/tmp` and were removed after validation.

**Validation:** Create-new exited zero in 19.03 seconds and produced 15,648
regular `.cgid` leaves totaling 438,678,257 bytes. A deterministic sorted
relative-leaf/SHA-256 manifest had digest
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`. The exact
same command with `--resume-identical` exited zero in 23.48 seconds with
15,648 preflight-identical/reused files, 438,678,257 reused bytes, zero
attempted/published/failed writes, and an unchanged manifest. Replacing
`AlftandWorldx-001y-001.cgid` with the bytes of
`AlftandWorldx-001y-002.cgid` caused exit 1 in 17.11 seconds with a localized
`resume-preflight-mismatch`, zero publication attempts, and no change during
the failed run. After restoring the saved original, moving
`AlftandWorldx-001y0000.cgid` out of `Grass` caused a successful mixed resume
in 23.50 seconds: 15,647 reused files, exactly one attempted/published file,
45,679 published bytes, 438,632,578 reused bytes, and the baseline manifest
digest restored. `jq` validated every generator stream.

An existing four-worker strict inspection then exited zero in 2.52 seconds;
all 15,648 inspector complete events reported exact semantic byte round trips,
438,678,257 bytes, 21,465 types, 62,174 patches, and 13,600,394 instances,
with zero failures.

**Conclusion:** **Confirmed** for this exact pinned-LZ4 offline corpus and
explicit source order: the implemented resume policy behaves as designed for
create-new, all-identical, mismatch refusal, and one-missing-leaf mixed runs.
This does not establish native Skyrim cache reuse, collision behavior, scene
membership, loader conversion, or hostile-race-proof filesystem handles.

## 2026-08-20 - Fail-closed exact resume policy

**Question:** Can generation reuse existing planned CGIDs safely without
weakening whole-run preflight, no-clobber publication, or deterministic repeat
assembly?

**Implementation:** Added the explicit `--resume-identical` generation-only
policy, mutually exclusive with `--replace-existing`. `CompareExistingCgidFile`
requires an existing regular non-symlink leaf and compares canonical bytes in
fixed-size chunks only after checking the reported size; missing, mismatch,
unsafe, and read-error outcomes remain distinct. Resume preflight classifies
every exact-spelling planned existing leaf and rejects any mismatch/read or
inventory conflict before preparing publication. Missing planned leaves use the
existing `CgidWriteMode::createNew` atomic primitive. Every preflight-identical
leaf is encoded again and revalidated after repeat assembly; a changed or
disappeared leaf fails the cell and blocks the remaining publication pass.

The output-run policy reports attempted/published/failed-write counters
separately from reused-identical files/bytes and emits additive schema-1
preflight, per-cell, progress, output, and completion fields. No resume hash
shortcut, overwrite-on-mismatch, stale cleanup, journal, rollback, native
resume behavior, or hostile-race-proof handle claim was added.

**Validation:** Project-authored temporary-directory tests cover missing,
exact, same-size changed, malformed, truncated, extended, nonregular, symlink,
mixed reused/new, no-overwrite, policy misuse, and preflight-to-final
disappearance cases. Parser tests cover generation-only resume and mutual
exclusion. The standard and pinned-LZ4 Release matrices pass with the expanded
synthetic coverage (15/15 each).

**Conclusion:** Priority-2 unknown 9 is closed as a deliberate offline policy:
only byte-identical canonical leaves are reusable. Native Skyrim resume behavior
remains unknown, and ADR-0013's ordinary path revalidation/hostile-race
limitation remains in force.

## 2026-08-20 - Testable compile-plan CLI control boundary

**Question:** Can the standalone `offline_compile_plan` control plane expose
deterministic help/version behavior and a directly testable execution parser
without changing plugin, settings, asset, generation, or schema-1 semantics?

**Implementation:** Added `CompilePlanCli` as a parser-only boundary. It retains
the explicit option-before-plugin grammar, generation-implies-base-LAND rule,
generation-only policy/source guards, required plugin/source inputs, strict
int32/finite-float parsing, and exact command-line provenance. The correctly
spelled `--max-grass-types-per-texture` and historical
`--max-grass-types-per-texure` aliases share one typed setting while preserving
the caller's spelling. `--help`/`-h` and `--version` are successful human-readable
control results tied to the configured `OGC_VERSION`; they do no plugin,
settings, asset, or output-directory work. The executable now delegates only
control parsing to this boundary and retains all later I/O and generation
behavior.

**Validation:** `CompilePlanCliTests` uses only project-authored argument values
and covers control output, every option and missing/invalid value, option order
and plugin boundary, generation constraints, alias provenance, nonfinite
threshold rejection, and empty execution input. Process probes show successful
help/version output without schema-1 framing and one schema-1 error object with
nonzero status for an unknown execution option. The standard and pinned-LZ4
Release matrices pass with the new dedicated target (15/15 each).

**Conclusion:** CLI control behavior is now reusable and diagnosable without
claiming automatic discovery, collision readiness, scene construction, loader
conversion, triangles, or GUI integration. Schema-1 NDJSON remains the
execution/error-run contract; successful help/version are explicit control
output.

## 2026-08-20 - Bounded NIF collision-asset catalog

**Question:** Can caller-selected winning base/model requests be joined to
ordered virtual assets and exact serialized collision-owner chains while
keeping failures local, output bounded, and runtime collision semantics out of
the standalone core?

**Implementation:** Completed `BuildNifCollisionAssetCatalog` over the existing
ADR-0010 source boundary and F-084/F-085/F-086/F-087 directory, graph, and chain
boundaries. Requests are validated for unique winning IDs, canonicalized with
the shared virtual-path policy, retained in first-request order, and bound once
per base. Canonical duplicate paths share one asset entry. The first successful
caller-ordered provider wins, and each distinct path is resolved once. The
catalog retains stable provenance, byte count, SHA-256, directory/graph status,
roots, reachable AV counts, and an owned result for every reachable AV object
with a collision reference. Asset and owner errors remain enumerable, while
unrelated incomplete graph branches retain exact local owners. Empty provider
lists report requested paths as not found and are valid for an empty request
set; both raw and canonical path sizes are bounded.

The shared resolver also treats an unknown provider status as a terminal read
error, preserving the source-precedence fail-closed rule.

**Validation:** Project-authored in-memory bytes cover canonical deduplication,
binding and request ordering, source priority and read-once behavior, child
owner discovery, owner-local wrong-chain and semantic-unsupported statuses,
unrelated incomplete graph retention, missing/read/malformed outcomes,
duplicate/unsafe requests, empty providers, canonical path limits,
deterministic counters/storage, and aggregate resource limits. The dedicated
target and complete standard Release matrix pass with warning-as-error. The
existing pinned-LZ4 Release tree remains usable for the 14-target matrix after
its generated files refreshed; it is reported separately without an explicit
reconfiguration.

**Conclusion:** The ordered winning-base/model-to-serialized-collision-chain
join is now a reusable, diagnosable, bounded prerequisite. This does not claim
loader conversion, triangle reconstruction, scene membership, physical
attachment, MOPP execution, collision filtering, query behavior, or CLI/GUI
collision readiness. The focused boundary note is
[sse-nif-collision-asset-catalog](research/sse-nif-collision-asset-catalog.md).

## 2026-08-16 - Initial grass-placement audit

### Question

What should be reverse-engineered first to reproduce accurate grass placement
without starting Skyrim?

### Inputs

- NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`.
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Current NGIO, DynDOLOD, Mutagen, Nifly, Embree, and Jolt documentation.

### Work performed

- Traced precache startup, world/cell scheduling, engine task submission,
  completion tracking, file extension interception, and raycast filtering.
- Cataloged the exposed `TESGrass`, `TESLandTexture`, `TESObjectLAND`,
  `GrassParam`, and `BGSGrassManager` structures.
- Separated base Skyrim candidate generation from NGIO-added collision and cliff
  behavior.
- Enumerated the first set of unknown algorithms that require runtime capture or
  static analysis.

### Result

NGIO is a valuable map of engine seams, but it is not a source implementation of
Skyrim's base grass candidate generator. The first reverse-engineering target is
the engine routine around relocation `15212/15381`, where NGIO observes an
already-created candidate position and `GrassParam`. The safest research sequence
is therefore:

1. Instrument candidate inputs and outputs.
2. Create controlled fixture cells.
3. Vary one input at a time.
4. Derive deterministic rules.
5. Use static analysis to explain remaining observations.

See [the detailed call-path audit](research/ngio-call-path.md) and
[oracle plan](experiments/grass-placement-oracle.md).

### Runtime target follow-up

The locally installed Skyrim executable was identified as `1.6.1170.0` and
matched an existing validation copy by SHA-256. A local Address Library database
resolved the primary candidate injection point to RVA `0x203E74`. Plain on-disk
disassembly at that RVA was not meaningful, so loaded-process instrumentation is
now the preferred next method. Exact targets are recorded in
[the runtime target note](research/runtime-1.6.1170-targets.md).

The NGIO-NG README/license mismatch was also reconfirmed at the pinned commit:
the README says MIT, while `LICENSE` contains GPLv3. This is now recorded as a
project risk and reinforces keeping behavioral research separate from replacement
implementation.

## 2026-08-16 - Stock-content test installation inventory

The offered local test installation was inventoried without modification or
launching. Its executable matches the audited `1.6.1170.0` runtime. The Data
directory is clean of user plugins, loose meshes/textures, grass output, and SKSE
plugins, while retaining official Anniversary content. Existing root proxy and
instrumentation files mean a dedicated prefix/module baseline is required before
the first oracle run. See [the installation note](research/test-installation.md).

## 2026-08-16 - GrassOracle stage-0 probe

Implemented and successfully cross-built `GrassOracle 0.1.0`, an exact-runtime,
read-only loaded-code probe. It captures the entry of Address Library target
`15381` and a bounded window around NGIO's `15381 + 0x664` seam, after validating
the entire ranges as committed executable memory. It also records the loaded
state of the two known root proxy/instrumentation modules.

The generated plugin metadata admits only Skyrim `1.6.1170.0`. Build parallelism
is fixed at four jobs. The artifact was inspected and hashed, but had not yet been
installed or run at this point. See
[the implementation note](research/grass-oracle-implementation.md) and
[build report](build-report.md).

### First-load correction

The first isolated load reached SKSE and selected `GrassOracle.dll`, then
CommonLibSSE aborted with `failed to open address library file`. Although the
probe uses fixed RVAs and its metadata is exact-runtime, CommonLibSSE initializes
its relocation database during `SKSE::Init`. The runtime harness now copies the
modlist's `versionlib-1-6-1170-0.bin` into the private overlay after verifying
SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
The deployed modlist file is byte-identical to the previously audited CommonLib
test database.

### Successful isolated captures

`GrassOracle 0.1.1` completed a bounded capture with full module provenance. The
separate INIs remained windowed at `854x480`; the game-root `d3dx9_42.dll` proxy
was absent, Proton's builtin resolved as `C:\windows\system32\d3dx9_42.dll`, and
`flowchartx64.dll` was not loaded. The harness detected completion and terminated
only the dedicated prefix.

Address Library IDs `15381` and `15382` were then resolved as exact function
boundaries. `GrassOracle 0.2.0` captured the resulting `0xB40` bytes in run
`20260817T022530Z`. Initial disassembly confirms nested candidate loops, a
bilinear scalar/density gate, terrain queries, a six-way constraint switch,
slope rejection, NGIO's seam, and a 16-word packed output per accepted instance.
Detailed confirmed facts and labeled inferences are in
[the function analysis](research/grass-function-1.6.1170.md).

## 2026-08-16 - GrassOracle stage-1 placement capture

### Trigger investigation

Several input and startup routes reached the same failure before placement:
synthetic console input, script-command submission, `sStartingCell`, and a direct
call modeled on NGIO's cell scheduler. Loading the locally installed NGIO-NG
`1.6.3` binary as a comparative runtime oracle also failed at the same address.
That binary was identified by SHA-256
`bd7d09cc7da841fd793a3e9bdc123e9198c0885226ccdebeea22b6dd0554bb65`;
it is not claimed to correspond exactly to the pinned `1.6.8` source checkout.

Runtime capture resolved the leaf to Address Library ID `70187`, RVA
`0xD17E90`, where `RE::NiAVObject::Clone` dereferenced a null receiver. Its
caller at RVA `0x5193B0` loaded that receiver from an object at offset `0x2040`.
A one-shot prerequisite hook showed the field was null in every failing run.

The isolated `Skyrim.ini` was then compared with a stock-generated configuration.
It lacked the `[Archive]` BSA lists. Restoring the base `sResourceArchiveList`,
`sResourceArchiveList2`, and animation archive caused the same hook to observe a
valid scene-template pointer and allowed placement to proceed. The runtime effect
is Confirmed; the exact mesh/resource that initializes the template remains
Unknown. The object's identity as `BGSGrassManager` is an Inference based on its
static address adjoining the Address Library grass-manager singleton.

### NGIO-free controlled capture

`GrassOracle 0.3.17` now resolves Tamriel through form `0000003C`, resolves
exterior CELL `(4, -12)` through Address Library ID `20460`, and calls the native
cell-load seam at ID `40744`. These contracts match the pinned NGIO-NG source at
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:633-650` and `657-714`. The active overlay contains only
`GrassOracle.dll` and the hash-verified Address Library database; it contains no
NGIO DLL or NGIO configuration.

Private captures `20260817T032455Z`, `20260817T032538Z`, and
`20260817T033055Z` were made from a clean
private `Data/Grass` directory with cache loading disabled. Each logged 16 entry
records, 128 candidate records, and 64 committed records before bounded cleanup.
Their raw logs differ because timestamps, pointers, and thread identifiers differ,
but `tools/summarize_capture.py` produced the same canonical SHA-256 for all three:

`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`

This confirms deterministic ordering and packed output for the captured prefix
of this stock Riverwood fixture. It does not yet establish the seed contract for
arbitrary cells, processes, modlists, or grass settings.

The harness used Gamescope's headless backend at `854x480`, project-owned Proton
10 prefix `runtime/private/compatdata-proton10`, and a proxy-free symlink overlay.
After each run, only the user's pre-existing stock-game Skyrim process remained;
the harness did not use or terminate the Fluorine/Steam Skyrim process or prefix.

## 2026-08-16 - Packed-instance seam and first offline core

### Exact packing capture

`GrassOracle 0.3.18` captured both conversion helpers and two additional bounded
seams: the four floats immediately before packing and the finalized nine-float
orientation matrix. Private run `20260817T033531Z` produced 64 pack-input,
orientation, and commit triples. Its raw log SHA-256 is
`3a120ea20bbe50cbf349bb95018789e3fb5508f679970c4254980b59822cc836`;
the existing candidate/commit canonical digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

For every record, standard IEEE binary16 encoding of the four pack inputs and
nine orientation floats reproduced words 0-12 exactly. Word 13 is the signed
height variation and stayed within the captured GRAS range `[-0.25, +0.25]`;
words 14 and 15 were zero. The captured helper at RVA `0xE19360` confirms
round-to-nearest-even binary16 conversion and canonical NaN `0x7FFF`.

### Standalone plugin and terrain path

Pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8` was used as
independent schema evidence for GRAS, LTEX, and LAND. A newly written C++20 core
then indexed the complete stock master and decoded every selected record without
loading game code. The 249,753,412-byte input contained 869,688 major records,
50,494 groups, 27 GRAS records, 68 LTEX records, and 15,564 LAND records. The
selected-record pass completed in about 0.4 seconds with about 288 MiB maximum
RSS; the current benchmark includes a full-file vector read.

VHGT reconstruction was cross-checked with an engine capture. Candidate
`(8416, -57172, 1459.25)` resolves to Tamriel CELL `(2, -14)` and LAND
`0000A772`; the first standalone sampler returned exactly `1459.25`. An
initial mismatch selected a same-coordinate CELL from another worldspace,
confirming that worldspace identity must be part of the exterior-cell key.

The first point's four heights happened to be coplanar, so it did not distinguish
bilinear interpolation from actual mesh sampling. Four more captured candidates
missed the bilinear result by `0.09375` to `2.8125` units. The LAND mesh alternates
its diagonal by vertex-square parity. Piecewise planar sampling with that
checkerboard rule reproduced all five captured Z values exactly.

The entry capture and disassembly also identify `GrassParam` offsets
`0x28..0x48` as a row-major 3x3 grid bilinearly sampled by the candidate density
gate. Captured values are zero or a fixed per-form scalar: `0.4` for
RockGrass01, `0.74` for FernGrass01, and `0.3` for SnowGrass01Forest. Those masks
correlate with LAND texture presence, but the caller-side formula that derives
the nonzero scalar is not yet confirmed.

The confirmed row-major bilinear interpolation itself is now implemented and
tested in `offline/src/GrassPlacement.cpp`. At this point weight construction
remained an explicit unknown; the later caller/builder capture below resolves
the formula without promoting the initial observed constants into an assumption.

xEdit was pinned at commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`.
`Core/wbDefinitionsCommon.pas:4350-4367` confirms VTXT positions map by
`position/17` and `position%17` with valid range `0..288`; lines `8716-8763`
confirm quadrant/layer headers and sparse position/opacity entries.

The standalone instance decoder benchmark processed 20 million varied records
at approximately 61.79 million records per second on one thread. This is a codec
microbenchmark, not an end-to-end generation claim.

## 2026-08-16 - GrassParam caller and builder capture

`GrassOracle 0.3.19` recorded the return address above the existing candidate
entry hook. Every bounded event returned to RVA `0x201B14`, placing the caller in
Address Library ID `15372`, bounded by IDs `15372` and `15373` at RVAs
`0x201610` and `0x202240`. Disassembly shows a sixteen-entry, `0x50`-byte
GrassParam array on the caller's stack. It calls ID `18758` at `0x2A9F90` to
populate that array, then passes each returned entry to ID `15381`.

`GrassOracle 0.3.20` captured IDs `18756`, `18757`, and `18758` as read-only
executable ranges in private run `20260817T041504Z`. The raw log SHA-256 is
`b7b9d4f9b186325b7caa2f95a1771daf798a8f5b49cf0dbc8dfab3c359c8e4c4`;
the extracted ID `18758` bytes have SHA-256
`03c1d733e24ed4304541356a07786f26740943f26a96e759e94a297008c9f519`.
The candidate/commit canonical digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

ID `18758` constructs each nine-float grid by calling virtual
`TESGrass::GetDensity`, converting its byte to float, and multiplying by the
captured executable constant `0.01f`. It writes that scalar or zero according to
nine strict texture-coverage comparisons. The normalized path compares helper
results directly with the normalized threshold. The byte path first requires at
least one of the nine samples to exceed `25`, then compares each byte against
`trunc(threshold*255.0f)`. Both paths average the nine results using `1/9` and
clear the full grid when that mean is below the threshold. The threshold is
clamped to at least zero; an input above one is replaced by `0.9f`.

The captured per-form scalars initially disagreed with their `Skyrim.esm` DATA
bytes. Scanning later official masters resolved this without an engine-only
transformation: `Update.esm` overrides RockGrass01 from `10` to `40`,
FernGrass01 from `37` to `74`, and SnowGrass01Forest from `6` to `30`. The
winning values multiplied by `0.01f` reproduce all three raw captured scalars.
This is direct evidence that the offline pipeline needs real winning-override
resolution rather than independent plugin decoding.

The normalized and byte builder paths are implemented in
`offline/src/GrassPlacement.cpp`. Tests cover the captured Rock mask, threshold
normalization, the hard alpha gate, strict byte comparison, and nine-value mean
clearing. `./scripts/build-offline.sh` completed with exactly four build jobs and
the full CTest suite passed.

### First winning-record index

Pinned Mutagen's separated-master implementation confirms Skyrim's on-disk
full and light FormID masks and the rule that an index outside the applicable
master list identifies the current plugin for record headers. The standalone
core now decodes TES4 MAST entries and the `0x200` small-master flag, constructs
origin plugin/local-ID FormKeys, separates full and light master indices, and
lets the later record for a FormKey win. Master-name matching is ASCII
case-insensitive to reflect the target filesystem semantics.

`offline_load_order_scan Skyrim.esm Update.esm` indexed 886,074 non-TES4 source
records and resolved 880,125 winners, meaning 5,949 earlier records were
overridden. It completed in approximately 0.21 seconds with about 445 MiB peak
RSS in the current whole-file diagnostic. All 27 winning GRAS records remained,
and the three probes resolved to Skyrim-origin FormKeys supplied by `Update.esm`
at densities `40`, `74`, and `30`. This validates record-header identity and
winning selection; linked FormIDs inside record payloads are not yet remapped.

A second diagnostic added Dawnguard, HearthFires, Dragonborn, and official light
plugin `ccbgssse002-exoticarrows.esl`. All 1,178,630 source record headers
resolved to 1,168,750 winners without error, directly exercising an on-disk
`0xFE` plugin in addition to the synthetic light-master fixtures. The all-record,
whole-file pass took about 0.29 seconds and about 598 MiB peak RSS.

## 2026-08-16 - Default texture remainder helper

Address Library maps the density builder's normalized sample helper exactly to
ID `18723`, RVA `0x2A5590`; ID `18724` at `0x2A5650` bounds the `0xC0` range.
`GrassOracle 0.3.21` captured it read-only in private run
`20260817T043020Z`. The log SHA-256 is
`76173404d3aa81c739ca98d242c542599743b5032ade633407449234ada2a1a9` and
the helper byte-range SHA-256 is
`b384a4b1e77157c97db9b75f42c8dae0bcf1290bfc9d575655b5b32ed6f89b33`.
The canonical candidate/commit digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Only the pre-existing user Skyrim PID `44359` remained after harness cleanup.

The helper accepts the LAND runtime object, quadrant, and vertex position. It
returns zero when the loaded-data pointer is null, quadrant is at least four, or
position is at least 289. Otherwise it computes the flattened
`quadrant*289+position` index, reads five consecutive alpha bytes from the
six-byte-per-vertex runtime plane, converts and sums them, multiplies by the
captured `1/255` float constant, and subtracts the result from `1.0f`. It does
not clamp the result in this function.

`ComputeDefaultTextureCoverage` now reproduces that arithmetic in the standalone
core, with a regression test. The unresolved layer work is narrower: reproduce
Skyrim's conversion of sparse VTXT float opacities into the five runtime bytes,
including ordering, quantization, missing values, and cell boundaries.

## 2026-08-16 - Complete LAND runtime alpha plane

`GrassOracle 0.3.22` added a one-shot bounded read of
`TESObjectLAND::LoadedLandData::percents` at offset `0x1230`. The exact four-job
cross-build produced package SHA-256
`4af640e5381662745607f982cc5be2d231abcd0c6215a07f7b9ab666f08647d6`
and DLL SHA-256
`cc940caa9aaed5b5dc1d20d119d0504063e867b3a586165189b532b4c435dd5a`.

Private isolated run `20260817T043735Z` captured LAND `0000A772`, log SHA-256
`51d9c5f7fa460088f2f30ca4f4ddbb99751b7ea469ba45f1bed77d49c34be6f2`,
and the same canonical candidate/commit digest as prior runs. The harness cleaned
its project-private process while the user's separate Skyrim PID `44359`
remained running.

The 6,936 captured bytes hash to
`84917746b125d88a797da2dd6c89f8198e6be90a081989897dca98c69adcd2b5`.
The standalone decoder found 1,288 sparse VTXT entries. Direct placement at
`quadrant*289*6 + position*6 + layerNumber`, zero initialization, and truncating
conversion `uint8(opacity*255.0f)` matched every sparse entry and every byte in
the full plane. `ExpandLandscapeAlphaPlane` implements that supported-domain
behavior and rejects out-of-range quadrants, positions, layers, and opacities;
the exact four-job CTest run passes.

## 2026-08-16 - Grass-relevant payload FormIDs and deleted winners

Pinned Mutagen's `SeparatedMasterPackage.GetFormKey` at commit
`8c353751dfe442d5bfa943f142543a2416b624e8`, lines `296-370`, confirms
that reference FormIDs use separated full/small lists in the containing plugin's
context. Unlike a record ID, raw zero is a null reference. An encoded index past
the relevant master list maps to the current plugin.

The standalone `FormIdResolver` now builds each normalized source context once
and exposes separate record/reference operations. Synthetic tests cover full,
small, self, case-insensitive, null, and invalid-source cases. Winning-record
resolution also carries the deleted flag; a synthetic later deleted override
suppresses the earlier record.

The `Skyrim.esm` plus `Update.esm` diagnostic resolved 158,987 non-null LTEX/LAND
payload references, identified 97 deleted winners and 10,930 null LAND texture
links, and found zero target-type mismatches. The six-plugin pass through the
three DLC masters and `ccbgssse002-exoticarrows.esl` resolved 257,630 non-null
links, 279 deleted winners, and 13,089 null links with zero type mismatches. It
completed in about 0.90 seconds with 634,128 KiB peak RSS.

Both passes reported exactly 101 dangling LAND BTXT/ATXT references. Every one
resolves to absent base key `skyrim.esm:000844`; no GNAM, VTEX, CELL, WRLD, or
other texture target was dangling. The diagnostic reports these malformed
official links explicitly. No fallback behavior is yet claimed.

## 2026-08-17 - Coordinate-seeded grass RNG

Address Library IDs `14774`, `68272`, `68275`, and `68276` map to RVAs
`0x1E5190`, `0xCCA270`, `0xCCA2D0`, and `0xCCA350`. Read-only captures in the
`0.3.23`/`0.3.24` sequence produced SHA-256 values
`d0acbc11c8757b12fb444231f91b68feddab67cb7e0457d748d28b0418647728`
for the accessor, `366e5e1b557b6abcda27895037686300412848337c76279399954972bb1efd93`
for constructor/seed, and
`e05d6c3ffacc9790f3c1696a351a739747199098861a1f26aadf704076218c3b`
for the bounded draw.

The object is one process-global static with 624 state words, an index, and a
seeded byte. Its lazy path uses imported `_time64`, while its seed function uses
a non-standard MT-like recurrence and also calls imported `srand`. Caller ID
`15372` multiplies the two signed generation-context coordinates at RVAs
`0x201782..0x201786` and explicitly reseeds at `0x201795`. Runtime context
`(2,-14)` logged unsigned seed `4294967268` (`0xFFFFFFE4`).

`0.3.25` attempted a density-result hook that displaced a conditional branch and
failed after its first log. `0.3.27` completed but its common-return hook shifted
the canonical sequence by one draw. Both runs are rejected as placement
evidence and both hook designs were removed.

Final private `0.3.28` run `20260817T050802Z` used only the seed and safe
straight-line draw seams. Its log SHA-256 is
`4a81f10c21d330a46329615d547ebb67a181f9eb73fc50b1ec94f4cc3990d2dc`
and its canonical placement digest returned to
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

The new standalone `GrassRandom` matches the captured seed recurrence, in-place
twist, tempering, zero-bound behavior, ordinary modulo bounds, and special mask
bounds. A regression vector reproduces the 14 density outputs before the first
accepted XY pair and then the exact XY, lighting, rotation, and height draws.
The exact four-job offline build and CTest suite pass.

## 2026-08-17 - Candidate-grid dimensions and iMinGrassSize

`GrassOracle 0.3.29` added a read-only live-memory capture of Address Library ID
`15372`, RVA `0x201610..0x20223F`. The 3,120-byte range hashes to
`8c2c707f7674b522fcc625b21a46a2386a856faf281f29068ffa2c3038b9a0fc`.
This replaces an earlier manual caller-window extraction from the packed
on-disk executable, which is rejected for instruction evidence.

The live caller constructs sixteen `0x50`-byte GrassParam objects and a
`0x48`-byte candidate context. The candidate function reads manager offset
`0x78`, GrassParam position range at `+0x0C`, and the integer at RVA
`0x1FD6430`. Address Library maps ID `359421` to `0x1FD6428`; pinned NGIO-NG
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/DistantGrass.cpp:970-980`, identifies `ID 359421 + 8` as
`iMinGrassSize`, while `src/Hooks.cpp:448-458` uses the public
`iMinGrassSize:Grass` setting.

`0.3.30` extended only the existing bounded loop-entry log. Default private run
`20260817T051719Z` logged half-extent 128, `iMinGrassSize=20`, and dimensions
`8/8/6` for position ranges `32/30/40`; log SHA-256 is
`b021bedc4c135207dc992b54e4e13c366fe2310b1fee24656e86f138a27e0c6d`
and canonical placement remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

One isolated INI sweep set `iMinGrassSize=50`. Run `20260817T051814Z` logged
dimension five for all three forms and placement digest
`5af889c99d32822f2681df8aa815e544b5a91a613e9edb356373d50d26b92529`;
log SHA-256 is
`0df59a0510a8da21fa5acd4f844be0381f354a6a318c549d98e9785319ae923c`.
The test INI was restored. Both isolated sessions cleaned their own project
prefix without interacting with any separate Skyrim process.

`BuildGrassCandidateGrid` now implements the confirmed positive-input formula,
half-cell width, and full-cell width. Exact four-job CTest coverage reproduces
the default and sweep dimensions plus float rounding for the six-wide grid.

## 2026-08-17 - Twelve-cell packed-coordinate origin

Reanalysis of the complete loaded ID `15381` capture resolved the coordinate
math at RVAs `0x203985..0x2039CD` and `0x203B91..0x203C16`. Each signed context
coordinate is divided by 12 with truncation toward zero, multiplied back by 12,
and scaled by 4096 world units. Local XY is binary16-round-tripped before the
origin is restored for world-space terrain queries; the local values are the
ones committed to the 32-byte instance.

All 16 logged entries use context `(2,-14)`, yielding block cell `(0,-12)` and
origin `(0,-49152)`. An independent extraction of all 64 pack-input lines found
one unique `candidate-packed` difference with count 64: `(0,-49152)`. The first
pair is world `(8416,-57172)` and local `(8416,-8020)`.

The offline core now exposes `ComputeGrassBlockCell`,
`ComputeGrassBlockOrigin`, and `RebaseGrassCandidate`. Tests cover positive and
negative coordinates, the toward-zero partial negative block, the captured
origin, and the first exact rebase. The exact four-job build and CTest pass; no
additional Skyrim run was required.

## 2026-08-17 - LAND patch bases and cell traversal

The loaded ID `18756` helper (RVA `0x2A9AA0`, 288 captured bytes, SHA-256
`4464a33a605c3ca81b0d30bc5cc492266d7030dd3ef9cc5ae64d6a78dbaf1f40`)
maps a quadrant and VTXT position to world XY. It uses `position/17` and
`position%17`, 128-unit vertex spacing, 2048-unit quadrant offsets, and the
LAND cell's 4096-unit origin. Loaded caller ID `15372` enumerates both indices
from manager `+0x70` to less than 16 in steps of twice `+0x70`, then subtracts
manager half-extent `+0x78` from the helper result.

`GrassOracle 0.3.31` extended only the existing bounded entry log with those
manager and context values. Isolated run `20260817T053045Z` directly recorded
`vertex-inset=1`, `half-extent=128`, first bases `(8192,-57344)`,
`(8192,-57088)`, and the next X-column base `(8448,-57344)`. Raw log SHA-256 is
`4802b3818d53663bdf9c67049c08b2f74a7d96561a2b5258e414ab0d8eef9eec`;
summary SHA-256 is
`b6babf1692024401b3c244e8f5b9ff679c82873cb51009570c59afd0f0465174`.
The canonical placement digest remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
The harness cleaned only its dedicated Proton prefix; the separate Fluorine
Skyrim process remained running.

The offline core now implements `ComputeLandscapeAlphaVertexWorldPosition` and
`BuildGrassPatchAnchors`. Exact four-job tests cover invalid quadrant/position
and inset values, the first runtime vertex/base, Y-inner/X-outer order, all 256
patches, and the final quadrant corner.

## 2026-08-17 - Surface-query boundaries and neighboring cells

Address Library lookup fixed exact 1.6.1170 ranges for LAND query IDs `18754`
(`0x2A9390..0x2A98BF`) and `18772` (`0x2AB450..0x2ABF5F`), plus fallback
wrappers `13344` (`0x19FFC0..0x1A00FF`), `13345`
(`0x1A0100..0x1A023F`), and `13346` (`0x1A0240..0x1A034F`).
`GrassOracle 0.3.32` captured all five as read-only executable ranges in private
run `20260817T053916Z`. Their byte counts and SHA-256 values are:

| Range | Bytes | SHA-256 |
|---|---:|---|
| LAND candidate query | 1,328 | `a72b090d83079f7ae3c09c46a89ecb7a553949656432e2a0587e23a3027a5a57` |
| LAND surface query | 2,832 | `88cda5d63330d90c9fb43be43a772793465358bbeb78be34f330bd30f63717d4` |
| Fallback surface test | 320 | `ae9545f79f624e6497893ecdf9c74499a1fed7e8eb5409cc95891f27c0bab3cb` |
| Fallback surface point | 320 | `bda900c6d1ec9078d84bdcbd426de8f236862b8ed7e5c0dab1d0d79f8324aec1` |
| Fallback surface normal | 272 | `b758b4d6b6a3e7d9e5205ebae533579c166d92b84cca14edec67c75a59b13121` |

The raw log hashes to
`41c2e060e8423fe532576fd2f80310797168a00cf0d474b185a08c42dc7868d8`;
its summary hashes to
`a207885548cef536af655d0f7b3e8f4108e64018201c7639dbc0bd42d4d0173c`.
Canonical placement remained
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

Static analysis confirms ID `18754` first bounds-checks candidate XY against
the LAND cell's inclusive 4096-unit extent and builds a local grid/triangle
descriptor. If that path is unavailable, all three fallback wrappers floor
world XY to signed 4096-unit CELL coordinates before cell lookup. Exact tests
now cover `(8416,-57172)->(2,-14)`, both sides of positive and negative cell
boundaries, and explicit rejection of nonfinite input. Deeper surface calls are
still marked Unknown pending their own exact contract analysis.

## 2026-08-17 - Rejected surface-normal approximation and hook

Static data-flow analysis of the captured ID `18772` body identified its height,
two normal, and four-float surface-output buffers. A provisional standalone
sampler decoded signed VNML bytes and applied the already-confirmed checkerboard
terrain interpolation. Against stock Tamriel LAND `0000A772`, it produced
`(-0.0215286,0.0785256,0.99668)` for the first accepted candidate, while the
engine had captured `(-0.0396202,0.0396202,0.998429)`. The approximation was
therefore rejected and removed from the API, implementation, scanner, and tests.

To identify the true relationship, `GrassOracle 0.3.33` temporarily installed a
bounded post-call diagnostic at candidate-function RVA `0x203CBC`. Private run
`20260817T054850Z` recorded 16 calls. Both normal output buffers were identical
for every logged call and matched the normalized signed VNML vector addressed by
the descriptor-selected index at `+0x3C`. The first selected index is 19; raw
VNML `(-5,5,126)` normalizes to the observed first normal. This relationship is
Confirmed for the diagnostic prefix, while the full descriptor selection,
flags, borders, and fallback paths remain Unknown.

The diagnostic was not placement-neutral. Its canonical digest was
`0246f53ecd5fca6794bdfe067ec77cf8c86a9207abe6ebaf1ddcf494afdd4cb0`
rather than the established
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 was
`40cbbedecddd39e66a77a370e406a2f9fb08f9f797de26636dc16c54922a5408`;
summary SHA-256 was
`15bf263595eba62f9f1c2f75c542fc4f586f19fa9942ce6afe389c1255368a4f`.
The hook was removed rather than retained as instrumentation evidence.

`GrassOracle 0.3.34` restores the accepted hook set and retains only the
read-only surface ranges. Isolated run `20260817T055210Z` completed 64 commits
and restored canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Its raw log SHA-256 is
`9eb8e5b6db13f1f09b5398f6f7eb413a1deac22b7e6e0ca1fe078b464fe50f63`;
summary SHA-256 is
`58ca72c7e6276dc4de2830e4d03fe23e17fc2c5c90408160158e5dadcaef1b66`.
The private harness cleaned only its own prefix; the user's separate Skyrim
process remained running.

## 2026-08-17 - Primary LAND triangle and normal selection

Complete loaded ID `18754` was re-disassembled from the private `0.3.32` code
capture. RVAs `0x2A9437..0x2A946C` enforce an inclusive 4096-unit LAND extent.
The helper then assigns exact integer boundaries to the lower 2048-unit
quadrant and lower 128-unit grid interval. RVAs `0x2A966D..0x2A96E5` build the
checkerboard triangle's three ordered 17x17 quadrant positions.

Caller flag bit `4`, tested at RVA `0x2A96E8`, enables selected-normal behavior.
Exact 128-unit world vertices use the direct path at
`0x2A970C..0x2A9746`. Otherwise, the loop at `0x2A9770..0x2A97C2` obtains each
triangle vertex position, compares squared XY distance, and retains the earlier
position when distances tie. RVA `0x2A97D4` writes the chosen quadrant position
to descriptor `+0x3C`.

`OfflineGrassCore 0.1.1` implements this path in
`BuildLandscapeGrassDescriptor`, including the even/odd diagonals, inclusive
maximum, direct-vertex shortcut, and tie order. `ResolveLandscapeVertexIndex`
maps the overlapping quadrant position into the 33x33 LAND grid, and
`SampleLandscapeGrassNormal` decodes and normalizes signed VNML bytes.

The exact four-job native build and CTest pass. A stock `Skyrim.esm` scan then
compared five positions against previously captured engine normals:

| World XY | Maximum component delta |
|---|---:|
| `(8416,-57172)` | `0` |
| `(8264,-57020)` | `5.96046e-08` |
| `(8368,-56836)` | `0` |
| `(8272,-56772)` | `0` |
| `(8232,-56420)` | `5.96046e-08` |

The nonzero differences are one float ULP at the printed magnitude. No Skyrim
launch was required. This closes the primary in-cell LAND normal-selection path
while leaving ID `18772`'s other outputs and fallback dispatches Unknown.

## 2026-08-17 - Selected LAND color output

Address Library inversion resolved the three adjacent callees used by ID
`18772`: ID `18793` at RVA `0x2ADCF0`, ID `18794` at `0x2ADDD0`, and ID
`18795` at `0x2ADE70`, ending at ID `18796` RVA `0x2ADF3A`.
`GrassOracle 0.3.35` captured their combined 586-byte loaded range read-only in
private run `20260817T060708Z`. The range SHA-256 is
`26a7ed1ebf7541fbcd049f9a01ff7264b3940a9e825323695ade1a5606fffc41`.

ID `18795` indexes loaded VCLR by `quadrant*289 + selectedPosition`, reads three
unsigned bytes, multiplies each by the single-precision constant `1/255`, and
writes a literal `1.0` fourth channel. Its Address Library range is 202 bytes
with SHA-256
`660613c38a7c41d13889ce1a7155db9cb6a687690daa452e32d6f5d86c1e17fd`.
If the loaded LAND object is null, it copies an engine static default vector;
the value and missing-record policy are kept separate from the confirmed loaded
VCLR path.

The isolated run completed 64 commits and retained canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 is
`933beeb7f2e7bf5366228c6af7de3134084129a2974eee959486a8ca8b7850fd`;
summary SHA-256 is
`a78fd256c185848d282a9191e8cbda5652372a6900b79ed815077f134f0d7562`.
The harness cleaned its isolated session and left the user's Skyrim running.

`OfflineGrassCore 0.1.2` adds `SampleLandscapeGrassColor`. Exact four-job tests
cover selected unsigned bytes, multiplication order, and opaque alpha. Stock
LAND `0000A772` comparisons at `(8416,-57172)`, `(8264,-57020)`,
`(8368,-56836)`, and `(8272,-56772)` reproduce the captured four-float outputs
exactly. Byte 254 demonstrates why multiplication order matters: the engine
result is float bits `0x3F7EFF00`, one ULP above direct float division.

## 2026-08-17 - Exact VNML normalizer order and restored oracle

ID `18794` pre-scales signed VNML components by the stored `1/127` float and
tail-calls common vector normalizer ID `18829` at RVA `0x2B08D0`.
`GrassOracle 0.3.36` captured that complete 128-byte body in private run
`20260817T061359Z`; its SHA-256 is
`2cc56ba783bbdff3f087711769cca64019e0a976d411807a1cc114dbbc9879f6`.

ID `18829` squares X, Y, then Z, takes the square root, divides literal `1.0`
once by the length, and multiplies all three components by that reciprocal. It
zeros all components when the length does not exceed its epsilon. Reproducing
this exact order in `OfflineGrassCore 0.1.3` changes only the previously
one-ULP components; all five stock/captured normal comparisons now have zero
delta.

The added read-only logging was nevertheless not placement-neutral:
`0.3.36` produced canonical digest
`da1df6d94de3fa6d0006e5efb70868ac1fd8c965f4117c2386edcdff6e0dbf0f`.
Its raw log SHA-256 is
`1c332dd40c15604576b0a40a24a6d61cec3e2ed1c18b3a20f48508925139827b`;
summary SHA-256 is
`9f9c4fdafe5e88f1ff1be197f8ae2f8e61ed64a991fc2187b9806cd467903708`.
The range was removed after capture.

Restored `GrassOracle 0.3.37` private run `20260817T061531Z` returned the
established canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 is
`52581caccfcd7464755856a78a84591e430c1721ce0f3251fbb03598dab1b989`;
summary SHA-256 is
`49ed10587712551520e50db6f3939d2cb74862041e28e48dbd21063ed1ea7591`.
Both isolated sessions cleaned only their own prefix; the user's separate
Skyrim process remained running.

## 2026-08-17 - Missing-VCLR fallback and stock inventory

`offline_plugin_scan` now inventories LAND VNML/VCLR presence. The official
masters contain many records with normals but no colors: 9,355 in `Skyrim.esm`,
98 in `Update.esm`, 1,624 in `Dawnguard.esm`, and 33,580 in `Dragonborn.esm`.
Within `Skyrim.esm`, 988 LAND records without VCLR reference an LTEX defined in
the same plugin that has at least one GNAM grass link. This disproves any model
that requires VCLR for grass-bearing LAND.

Vanilla Tamriel LAND `00009FD1` at `(2,16)` was selected as a controlled record
with VNML, grass-linked textures, and no VCLR. Because the engine begins the
fixture batch two cells southwest of its requested center, temporary diagnostic
`GrassOracle 0.3.38` requested cell `(4,18)`. Private run
`20260817T063326Z` loaded LAND `00009FD1` with flags `0x1D`; all 3,468 bytes at
`LoadedLandData+0x2D48` were `0xFF`. The plane SHA-256 is
`95dde94ea1c9460b070e59d95cb90e17d8fa0daf78a70c79f0595cc03ae76cd4`.
Raw log SHA-256 is
`9bfa085b4e282d2e1590fa266b88b6c2e518ef0e64147ca1a4f0d1c7c2e9679c`;
summary SHA-256 is
`68a14c4edc2fcc2ef8182c8b6d62f68f7d1d4f08841fd3fced7ae20bab4d4794`.

The temporary color-plane logging and fixture change were removed.
`GrassOracle 0.3.37` was rebuilt and private run `20260817T063453Z` restored
canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Its raw log SHA-256 is
`d1113793683d37373070af94d2f3102645a91c7bb64c8ab40456f391b222cc6b`;
summary SHA-256 is
`d21dcd3fd858a3746f0ff978ed165f81a73b6f016303a6210291e01e07bad493`.

`OfflineGrassCore 0.1.4` adds a `LandscapeRecord` color sampler overload.
Missing VCLR returns `(1,1,1,1)` after normal LAND extent validation; present
VCLR still follows the exact selected-byte multiplication path. The exact
four-job build and CTest pass.

## 2026-08-17 - CLI-first compile plan

`offline_compile_plan` establishes the non-GUI product status interface. It
scans plugins in explicit load order, resolves winning records, joins effective
LAND context to winning exterior CELL coordinates, sorts jobs by worldspace and
cell, and emits NDJSON start/progress/worldspace/cell/complete events. ETA is
derived from actual completed work. Output-size estimation is explicitly null
until accurate placement supplies exact instance counts.

The stock `Skyrim.esm` plus `Update.esm` run parsed every event as JSON and
reported 880,125 winning records, 15,648 LAND/cell jobs across 34 worldspaces,
zero missing CELL-coordinate joins, and zero missing LAND context references in
about 0.50 seconds. Tamriel contributed 11,186 planned cells. ADR-0006 records
that this CLI must be completed and validated before a GUI wraps the event
stream.

## 2026-08-17 - Exact candidate XY, slope table, and water constraints

Complete candidate/caller reanalysis connected decoded LAND data to the first
accepted XY. `SampleLandscapeAlphaGrid` and `SampleLandscapeBaseGrid` now read
the actual row-major 3x3 bytes around a patch anchor. For stock LAND `0000A772`,
the first RockGrass grid has only its lower-right value nonzero at `0.4`.
Composed with seed `0xFFFFFFE4`, the exact density gate and two position draws
produce accepted grid coordinate `(7,5)`, packed XY `(8416,-8020)`, and world
XY `(8416,-57172)`. ID `15381`'s loaded body establishes the previously
ambiguous acceptance multiplier as exact `32768.0f`.

Temporary diagnostic `GrassOracle 0.3.39` captured the initialized 512-float
slope table and constants in private run `20260817T064920Z`. Table SHA-256 is
`6f418438721519dc0f3a994f4410bb96425834cffe044a8be54ab949f91119d7`;
raw log SHA-256 is
`02c022da14b768086aa75af86693309e00f815f44bd1a7ce9b46b2318e16881d`.
The table differed slightly from host `cosf`, so no approximation was accepted.

A temporary page-local write watch in `0.3.40` identified initializer RVA
`0xD2E2A0`; private run `20260817T065619Z` raw log SHA-256 is
`c21ce35c0cc671f708cbd2c254e86bfb3c8972bdeea219e9667a39e7c249abd6`.
The loop accumulates float step `0x3C490FDB`, invokes the executable's paired
sine/cosine math, and stores its second lane. Diagnostic `0.3.41` then captured
that bounded routine and constants; run `20260817T065718Z` raw log SHA-256 is
`f1d9dfa31d7aee45f56238e887a3f19c54505128a2a8e82439e9a5b8eb9b7c39`.
Reimplementing the observed range reduction and polynomial reproduces all 512
table entries bit-for-bit without storing captured bytes.

Caller ID `15372` directly copies GRAS distance, water state, minimum slope,
and maximum slope into context offsets `+0x30`, `+0x34`, `+0x3C`, and `+0x40`.
Candidate ID `15381` handles public states 0 through 5 with its six interval
branches; states 6 and 7 bypass the height filter because values above 5 jump
straight to slope evaluation. Slope normal Z is compared inclusively against
the generated maximum/minimum-degree cosine values.

`OfflineGrassCore 0.1.5` implements and tests these confirmed paths with
floating-point contraction disabled. All temporary diagnostics were removed.
Rebuilt `GrassOracle 0.3.37` private run `20260817T070154Z` retained canonical
digest `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`;
raw log SHA-256 is
`9d7e32a2ffbd4acd59fcc37fdac032c7f1b203cd92042fd5bdc1c04384def194`.

## 2026-08-17 - Exact CGID framing and standalone codec

An isolated fixture-only run loaded NGIO solely to repair Skyrim SE's native
save call and generated one real file,
`Tamrielx0002y-014.cgid`, in the project-owned 854-by-480 headless prefix. The
Steam and Fluorine prefixes were not used. The private file is 250,410 bytes,
SHA-256
`f0e1d1cefd6357074e1c9f95404e0c685ecfa941d8e4992eaf384437b8fbfa1c`,
and contains 7 types, 29 patches, and 7,781 instances.

Loaded native reader/writer IDs `76324`, `76327`, `76329`, `76351`, and `76352`
established the packed field order documented in
`docs/research/cgid-format.md`. NGIO's two physical writes are the serializer's
36-byte inline buffer followed by dynamic backing storage, not a semantic file
header. A new strict `OfflineGrassCore 0.1.6` codec parses the private artifact
to exact EOF and reproduces every byte after semantic decode/encode.

The independent GTS Black Book `Misc` release asset, SHA-256
`329da133cdfc81d27a68c266de53da89a21a1b53d2eeb2c7c219bf1acfb3d918`,
provided 142 additional files. The strict reader accepted 128; the remaining 14
are two complete documents concatenated. A diagnostic prefix pass consumed all
156 constituent documents with no framing failure. ADR-0007 therefore keeps
production decoding strict and preserves the still-opaque patch auxiliary.

## 2026-08-17 - CLI input-order preservation

A compile-pipeline audit found that `offline_compile_plan` decoded complete
GRAS records and ordered repeated LTEX GNAM subrecords but retained only GRAS
keys and set-deduplicated links. That was sufficient for counts, not for an
accurate generator: data/model fields and repeated order can affect parameter,
RNG, type-table, and instance order. The planner now retains complete winning
GRAS values plus one ordered GNAM vector for every LAND layer. Its distinct
`grass_types` value remains explicitly a summary, while `grass_links` reports
the ordered link count. The stock `Skyrim.esm` plus `Update.esm` rerun emitted
15,902 valid NDJSON events and the same 34-worldspace/15,648-cell totals.

Winning WRLD EDIDs and raw water inputs were then joined into the same jobs.
The two-plugin plan contains 38 winning WRLD definitions and names all 34
planned worldspaces. CELL XCLW is present on all 15,648 jobs but commonly uses
maximum float as a sentinel, so the event stream reports the raw CELL and WRLD
values separately and keeps effective water null pending the inheritance
experiment.

## 2026-08-17 - Final oracle restoration after CGID fixture

The temporary fixture-only oracle, NGIO DLL/configuration, and
`PrecacheGrass.txt` marker were removed from the isolated overlay. The normal
`GrassOracle 0.3.37` hook set was rebuilt with exactly four jobs and run without
NGIO in the project-owned headless prefix. Private run `20260817T072845Z`
completed 64 commits and retained canonical digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.
Raw log SHA-256 is
`f4a7e2ffcdec31429eb851020ca68c5bab43016de8f20e1037aa4741478f6df6`;
summary SHA-256 is
`682aea7c703469d671f079741a96e1f8dbcdd7f2dbf9055c2eb2cf3dcf8d4a3c`.

## 2026-08-17 - Exact accepted-instance tail

Reanalysis of the loaded Skyrim `1.6.1170.0` candidate body completed RVAs
`0x203E74..0x204321`. The complete 2,880-byte function capture has SHA-256
`04da906915164c4c9b201cf378cb9b699e8e1fd3c695123291f6206dc0d90c33`;
the 1,198-byte accepted tail has SHA-256
`e0442360c7b0de427b0e760be34c8e9e6ceb714931c8ee4ec7e52d779f97da35`.

The tail proves exact weighted VCLR lighting and color-range variation, the
asymmetric `[0,0.99]` clamp, linear-sine/positive-root-cosine rotation, both
default and fit-to-slope serialized matrices, and signed height-range variation.
Lighting, rotation, and height always consume three consecutive full-width RNG
draws; fit-to-slope consumes no extra draw. Only the fit flag branches in this
candidate body.

`OfflineGrassCore 0.1.7` implements the arithmetic with contraction disabled.
Starting from the already-matched first accepted XY, the standalone composition
draws `3329281601`, `1865719170`, and `3461362447`, then reproduces committed
word 3, words 4-12, and word 13 exactly. Words 14-15 remain literal zero.

## 2026-08-17 - Raw WRLD water/default decoding

Pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`
defines WRLD water FormIDs NAM2/NAM3, float LOD-water height NAM4, and DNAM's
ordered default-land/default-water floats at
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:3-17,99-104`.
Its parent structure at lines 93-97 pairs WNAM with a two-byte PNAM. Pinned
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7` independently names PNAM
bit 3 `Use Water Data` and defines the same water/default layouts at
`Core/wbDefinitionsTES5.pas:10645-10680` and
`Core/wbDefinitionsCommon.pas:9714-9734`.

The new standalone decoder preserves these raw fields plus EDID, validates
their exact payload sizes, and requires WNAM/PNAM as a pair. Synthetic tests
cover all decoded fields, optional absence, an incomplete parent, and a short
DNAM. The exact four-job build passed CTest 1/1.

`offline_plugin_scan Skyrim.esm` then decoded all 37 stock WRLD records. Of
those, 34 have parent data, 31 have NAM2 water, 30 have NAM3, 30 have NAM4, and
30 have DNAM. This confirms the schema-backed decoder accepts the official
master; it does not prove effective water inheritance. CELL default-water
representation, winning-override behavior, parent traversal, and fallback for
missing values remain the explicit experiment boundary.

## 2026-08-17 - Exact effective exterior-cell water resolution

Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` closes that boundary directly.
`src/RE/T/TESObjectCELL.cpp:102-114` returns negative `NI_INFINITY` (negative
FLT_MAX per `include/RE/N/NiMath.h:5`) when CELL DATA lacks `HasWater` or marks
an interior. Otherwise XCLW is literal only when strictly less than float
`2147483600.0f`; values failing the comparison select the owning WRLD default.

`src/RE/T/TESWorldSpace.cpp:17-24` implements that default as a loop: while the
current world has a parent and PNAM bit 0 `kUseLandData`, move to the parent;
then return its DNAM water height. This deliberately differs from the intuitive
bit 3 `kUseWaterData`. Pinned Mutagen names both flags independently in
`WorldspaceParent.cs:3-15`. Pinned xEdit
`Core/wbDefinitionsTES5.pas:1703-1719` confirms both legacy one-byte CELL DATA
and maximum-float XCLW `Default` input.

The standalone implementation mirrors the valid path and terminates malformed
graphs with explicit missing/cycle statuses. Tests cover one- and two-byte CELL
DATA, multi-level bit-0 traversal, non-traversing bit 3, finite/threshold/
absent/maximum/NaN XCLW, no-water/interior output, missing components, and a
cycle.

The `Skyrim.esm` plus `Update.esm` plan resolved all 15,648 jobs: 689
`resolved-cell`, 14,955 `resolved-worldspace`, and 4 `no-water`; every missing,
cycle, and interior count was zero. Each cell event now preserves raw DATA,
XCLW, DNAM, parent FormID/flags, resolved parent FormKey, effective water,
resolution status, and effective source worldspace.

The five-base-master plan also completed all 52,183 jobs: 754
`resolved-cell`, 51,425 `resolved-worldspace`, and 4 `no-water`, with zero
unsupported statuses.

## 2026-08-17 - CGID triangle-total constructor omission

Loaded Skyrim 1.6.1170 code establishes the construction chain for the CGID
type auxiliary word. Address Library ID 15383/RVA `0x204420` allocates the
`0x1A0`-byte grass shape and calls ID 76314/RVA `0xE1CF60`. That conversion
constructor copies the source `BSTriShape` triangle and vertex counts through
ID 70649/RVA `0xD2D1A0`, initializes the instance-array fields, and writes
`+0x17C`, but never writes `+0x178`. By contrast, ID 76313/RVA `0xE1CED0`
explicitly zeros the qword beginning at `+0x178` in the ordinary constructor.

The project-pinned CommonLib layout names `+0x178` only `unk178`. Newer
CommonLib commit `c995197d85a2d91547548978e91c79913264077a` labels the same
field `meshTriCount`, labels `InstanceGroup +0x48` `triCount`, and labels the
third serialized group-header word `triCount`; those names are corroborating
semantics, not a replacement for the pinned evidence. Native AddGroup code at
RVA `0xE1D7D0` multiplies `+0x178` by the group instance count and stores the
result at group `+0x48`. The visible-triangle virtual at RVA `0xE1D260` sums
that group field. Instance-buffer allocation instead uses instance count and
stride, not this triangle total. The available reader and layout evidence does
not yet establish whether the value changes draw submission or cache
acceptance after load.

Pinned xEdit GRAS definitions expose no triangle-count field. The inspected
stock `RockGrass01` NIF has one `BSTriShape`, 54 triangles, and 47 vertices;
its bytes do not contain the observed CGID factor `0x029D029C`. Together with
the omitted constructor write, this makes that factor allocator-provided
uninitialized state rather than an asset-derived prerequisite. Byte-identical
reproduction of such bytes is nondeterministic and must not depend on emulating
heap history. The shipping policy remains open between canonical zero and the
apparent intended `NIF triangleCount * instanceCount`, pending a bounded native
load/render comparison of otherwise-identical caches.

## 2026-08-17 - Safe exact CGID leaf filenames

**Confirmed:** the isolated native fixture uses
`Tamrielx0002y-014.cgid`. Pinned NGIO commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` independently formats its
cache-related fail key as `{}x{:04}y{:04}` at
`src/GidFileCache.cpp:657-663` and intercepts native `.gid` as `.cgid` at
`include/GrassControl/GidFileCache.h:132-159`. Coordinate width is a minimum
including the sign, not truncation.

The isolated pure builder reproduces that leaf name without touching a
filesystem. Focused tests cover positive/negative padding, zero, wider values,
both int32 extremes, and a safe embedded dot. Empty/all-dot EDIDs, both path
separators, drive/path syntax, NUL, newline, and DEL are rejected with explicit
errors. The strict EDID policy is a safety boundary layered on the confirmed
format, not a claim that Skyrim performs equivalent validation.

## 2026-08-17 - Validated atomic CGID delivery

The standalone core now keeps an encoded CGID in a uniquely and exclusively
created sibling temporary file until it has been flushed, closed, reopened, and
read completely. Validation requires the reread bytes to match the staged
bytes, strict decoding to exact EOF, `MeasureCgid` to match the file size, a
byte-exact decode/encode round trip, and an independently encoded expected
semantic document to match.

Only after those checks does delivery publish the file. Create mode is the
default and atomically refuses an existing name; explicit replace mode uses an
atomic same-filesystem replacement. Existing non-regular destinations and
unsafe filename forms are rejected without removal. Focused temporary-directory
tests confirm new creation, overwrite refusal with preservation, explicit
replacement, directory rejection, and cleanup with no final or temporary file
after validation failure.

This is a filesystem-safety result, not evidence that arbitrary plugin lists
can yet be compiled into production-accurate grass placement. The remaining
generator boundary is unchanged.

## 2026-08-17 - Exact grass texture-threshold setting identity

The existing loaded ID `18758` capture reads RVA `0x1FD88C0` at `0x2A9FBF`,
clamps it against zero, compares it with `1.0f`, and substitutes `0.9f` above
that range. Read-only inspection of the stock executable places the RVA at
`+0x8` in the setting object beginning at `0x1FD88B8`. Its initial qword is
zero, its name pointer resolves to `fTexturePctThreshold:Grass`, and its vtable
is RVA `0x1775178`.

The pinned 1.6.1170 Address Library maps ID `187079` to `0x1775178`. Pinned
CommonLib identifies ID `187079` as the `SettingT<INISettingCollection>`
vtable, while the preference-setting specialization maps elsewhere at
`0x1777928`. The exact public route is therefore the ordinary INI key
`[Grass] fTexturePctThreshold`, compiled default `0.0f`; it is not a GMST or
SkyrimPrefs setting.

The stock default and isolated INIs omit the key. Available static evidence does
not establish precedence when `Skyrim.ini` and `SkyrimCustom.ini` both contain
it. A one-run, three-sentinel isolated experiment now bounds that remaining
question. The offline core exposes only the confirmed key, section, and default
and deliberately implements no file-precedence policy.

## 2026-08-17 - Exact primary owning-LAND flags-5 surface composition

Reanalysis of complete loaded ID `18772` corrects the descriptor interpretation:
offsets `+0x40`, `+0x44`, and `+0x48` are all ordered triangle vertex positions.
ID `18793` consumes each one for triangle height. They are not separate
height/normal/color selectors. Offset `+0x3C` is the selected vertex consumed by
both ID `18794` for VNML and ID `18795` for VCLR. The grass caller passes flags
`5`; bit `4` selects the nearest vertex, while bit `1` materializes that selected
vertex's world XY at `+0x30/+0x34`. Those XY values match the reconstructed
`+0x3C` vertex in all 16 recorded descriptors, including descriptors where
`+0x3C` differs from `+0x40`.

**Confirmed:** the primary output is the checkerboard triangle height, the
normalized selected VNML copied to both smooth- and face-normal outputs, and the
selected VCLR. A decoded LAND without VCLR uses the previously captured opaque
white plane. ID `18754` continues to own the inclusive maximum
`cell minimum + 4096`; it assigns that boundary to the lower grid interval.
Focused standalone tests reproduce the first captured result at
`(8416,-57172)`—height `1459.25` and both normals
`(-0.0396201983,0.0396201983,0.998429)`—and cover the exact maximum border,
missing VHGT, missing VNML, present VCLR, and missing-VCLR white.

Private no-NGIO run `20260817T080647Z` retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`;
its log SHA-256 is
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.
Its complete neighbor-height range at `0x2AA920..0x2AAADF` independently
confirms the exact triangle operation order. Follow-up no-NGIO run
`20260817T080922Z` captured complete ID `18774` at
`0x2ABFD0..0x2AC94F`; its log SHA-256 is
`eca319534afebb303e982b8cbdd1f9924e43b725517658b621705c4ca3b15be5`
and its canonical digest was unchanged. On flags `5`, ID `18754` writes the
selected `+0x3C` vertex XY at `+0x30/+0x34`. ID `18774` compares those values,
calls ID `18794` for selected VNML, and copies the result to both normal outputs
before its generic interpolation branches. The owning-first normal resolver now
preserves the inclusive maximum, then floor-selects an explicitly supplied
neighbor LAND only when outside; a missing neighbor is reported explicitly.
The primary height/color composition remains deliberately owning-only rather
than silently crossing records.

Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` corroborates the loaded height,
color, and normal arrays at `include/RE/T/TESObjectLAND.h:62-82`, and maps the
public land-height wrapper to runtime ID `13344` at
`src/RE/T/TES.cpp:111-115`. The executable captures, rather than those layout
declarations, establish selection and float operation order.

## 2026-08-17 - Combined batching and neighboring-surface capture

Temporary read-only oracle `0.3.43` added exact loaded ranges for the full
`0x204350..0x204EEF` grass batching family, LTEX/LAND load functions, neighboring
height/color/normal wrappers, LAND lookup/guard helpers, and the live renderer
dispatch. It installed no new hook and ran without NGIO in the existing
project-owned headless prefix. Private run `20260817T080647Z` retained canonical
digest `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`;
its raw log SHA-256 is
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.

That run resolved the renderer slot to Address Library ID `108538`, a thunk to
RVA `0xE48150`. Address Library inversion identified exact ID `77298`
`0xE48150..0xE4818F`. The neighboring-normal wrapper likewise required exact ID
`18774`, `0x2ABFD0..0x2AC94F`. Temporary read-only `0.3.44` captured both in run
`20260817T080922Z`, raw log SHA-256
`eca319534afebb303e982b8cbdd1f9924e43b725517658b621705c4ca3b15be5`,
again with the canonical digest.

Both temporary range sets were removed. `GrassOracle 0.3.37` was rebuilt with
exactly four jobs and rerun without NGIO as `20260817T081009Z`; it retained the
canonical digest. The restored DLL, package, and raw-log SHA-256 values are
`d0d8ba086035b9314938cea96b0d49830b3bfa41a85d80aba08472ff3e265129`,
`b04d8996b2b44491662bf4e0d2b6011bbc4600c1b4354c1540d745728894163a`, and
`902db0d8c75f17c7a78ee5c106cac0ea516cdea5b3bd2b23242cba1e626a83dd`.

## 2026-08-17 - Exact CGID type ordering and group aggregation

Disassembly of the pristine `0x204350..0x204EEF` capture corrected an Address
Library attribution: ID `15382` is the `0xD0`-byte density/interpolation
predicate at `0x204350..0x20441F`. The caller's instruction at RVA `0x201905`
targets ID `15383`, `0x204420..0x204CFF`, which performs shape lookup/loading,
allocates the 0x1A0-byte multistream shape at `0x20487C..0x204893`, and calls
conversion constructor ID `76314` at `0x2048A6`. The extracted batching-family
bytes have SHA-256
`c9c13c726d7b6cfdc1acc9f9198806ee117698ed2d17b521c3e9279a38e30aa1`.

The caller's exact flow establishes the aggregation boundary. It supplies 16
GrassParam slots to ID `18758`, visits quadrants `0..3`, and visits each
quadrant's 64 spatial patches Y-inner/X-outer. A returned shape is entered into
the dynamic type vector before ID `15381` attempts candidates. Accepted packed
records are appended in call order. Only after finishing a quadrant does RVA
`0x201BBE..0x201BF8` call `DoneAddingInstances` for each type, passing that
type's persistent group-index vector.

Loaded BSMulti functions complete the path. ID `76318` begins a stride-16
staging buffer; ID `76319` appends complete accepted batches in order and has a
strict `<0x40000` byte bound. ID `76320` emits sequential chunks no larger than
shape `+0x17C`, calls ID `76323` with constant `30.0f`, appends returned group
indices, and emits no group for count zero. ID `76323` restores shape
`+0x6C/+0x70` on packed X/Y, scans XYZ, expands both sides by 30, computes center
then half extent, and stores the chunk count and wrapping auxiliary.

Exact ID `77298` has extracted SHA-256
`bf697b488a20acb9692b0f179f773936278710bd8fb1e7e0ac5362487602fc21`.
It reads `BSTriShape` triangle and vertex halfwords at `+0x158/+0x15A` and
returns `min(floor(65535/(triangles*3)), floor(65535/vertices))`. The stock Rock
mesh therefore yields 404. The real fixture confirms quadrant-preserving splits
`923 -> 404,404,115`, `942 -> 404,404,134`, `775 -> 404,371`, and `67 -> 67`.
Decoded minima/maxima from all 29 groups reproduce every stored center/extent
after the block-origin restoration and 30-unit expansion.

Pinned NGIO commit `cae68b63291b221dc79d36dc2751da35735c3ed6` explains dense
duplicate types at `src/Hooks.cpp:340-382`: patched ID `15383 + 0x129` reuses a
matching shape only below 128 KiB of staged records, while NOP6 at ID
`15385 + 0x68` disables the stock equal-key replacement branch so another shape
can occupy the hash chain. The new shape pointer is appended as a later CGID
type; native group capacity remains mesh-derived.

The pure standalone helpers now implement the closed portion: exact mesh group
capacity plus one-quadrant flushed-batch splitting, block-origin bounds,
30-unit padding, ordered packed-word copying, empty-flush behavior, and
per-chunk wrapping auxiliary. Focused tests include Rock's captured capacity and
`404/404/115` split. No private capture or oracle source is part of the core.

## 2026-08-17 - Exact effective LAND grass-parameter selection

**Question:** Which LAND texture declarations survive loading, in what order
does a patch consume their LTEX GNAM entries, and where do the local and total
limits apply?

**Runtime evidence:** Private no-NGIO run `20260817T080647Z`, raw log SHA-256
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`,
contains complete loaded IDs `18842`, `18845`, `18703`, and `18758`. ID `18842`
appends each non-null GNAM at list tail and ID `18845` returns that list.
ID `18703` stores BTXT by quadrant and ATXT by quadrant/slot, so later writes to
the same fixed slot replace earlier pointers. The runtime clamps an ATXT slot
above five and marks the record bad. ID `18758` visits base then alpha slots
`0..5`, requires at least one 3x3 alpha byte strictly above 25, and uses one
16-entry parameter array. Its local comparison occurs after the total-cap check
and stops only when the zero-based local count is greater than the setting;
setting two therefore admits three non-null entries. Caller ID `15372` confirms
quadrants `0..3` and Y-inner/X-outer traversal of 64 anchors per quadrant.

**Fixture reconciliation:** LAND `Skyrim.esm:000A772` resolves its first
effective parameters as Rock, Fern, and Snow, consistent with the private cache
type discovery order. Raw LAND declaration order or sorted FormKey order is not
the placement order. The evidence does not establish native cross-cell job
interleaving, so the CLI retains and labels only deterministic offline
worldspace/Y/X scheduling.

**Implementation:** `BuildEffectiveLandscapeTextureLayout` keeps the last BTXT
per quadrant and last ATXT per quadrant/slot and rejects malformed standalone
ATXT slots above five. `SelectLandscapeGrassLinksForAnchor` preserves duplicate
GNAM occurrences and returns each FormKey with base/alpha provenance and source
ordinal, applies the strict alpha activation test, then reproduces the inclusive
local and hard total stop order. Compile-plan cell and complete events expose
effective/overwritten declarations, inactive links, selected occurrences, and
both cap categories without calling them candidates or instances.

**Offline validation:** Focused tests cover last-write replacement, all six
alpha slots, malformed slot rejection, byte 25 versus 26, duplicate GNAM
ordinals, setting-plus-one behavior, negative local settings, the shared
16-entry stop, and malformed sampling input. The stock `Skyrim.esm` plus
`Update.esm` plan emitted 15,648 cells across 34 worldspaces, selected 2,008,007
parameter occurrences, rejected 2,548,025 inactive-alpha link occurrences, and
hit neither cap. This was offline parsing only; Skyrim was not launched.

**Confidence:** High for the fixed effective layout, per-anchor texture/GNAM
order, strict activation gate, and both cap semantics on Skyrim `1.6.1170.0`.
Native cross-job scheduling and RNG interleaving remain open.

## 2026-08-17 - Parser-neutral winning-asset boundary

**Question:** What is the smallest safe asset seam that can precede NIF and BSA
metadata decoding without embedding mod-manager assumptions in the core?

**Evidence:** Winning GRAS decoding already retains MODL verbatim. The stock
content audit established that base grass meshes are archived, while plugin
load order alone cannot express loose-file and archive overlay priority. Host
filesystem case behavior is also not a portable substitute for Skyrim's
case-insensitive virtual resource names.

**Implementation:** `NormalizeGrassModelVirtualPath` converts slash variants to
one ASCII-folded `meshes/...` key and rejects absolute, drive, traversal, empty,
control-byte, and root-only forms. `ResolveGrassModelAsset` queries an explicit
ordered source list and distinguishes found, clean miss, and terminal source
error. The in-memory provider supports proprietary-free fixtures. The loose
provider snapshots a Data-style direct `meshes` tree, ignores symlinks, exposes
source-relative provenance, and rejects keys that collide after folding.

**Validation:** Focused temporary-directory tests cover mixed separators and
case, already-prefixed paths, all unsafe path classes, source priority, exact
provenance, clean misses, memory collisions, Linux loose-file case folding and
collisions, non-mesh exclusion, and missing roots. The standalone core and its
tests build with exactly four jobs and pass without reading stock, Steam, or
mod-manager assets.

**Confidence:** High for the parser-neutral normalization, ordering, and loose
index behavior as specified and regression-tested. Archive ordering and BSA/NIF
decoding are deliberately unresolved by this slice.

## 2026-08-17 - Exact unresolved LAND-texture placement policy

**Question:** Do the 101 official LAND references to nonexistent
`skyrim.esm:000844` abort placement, select a default texture, or behave as an
absent fixed slot?

**Evidence:** Existing loaded capture
`20260817T080647Z/GrassOracle.log` has SHA-256
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.
Its complete ID `18703` range hashes to
`7f5cbf4b0ed62f92ab2c7b769c8f701c96f472a5e3b283459d4a120e0af01d54`;
ID `18758` independently hashes to
`03c1d733e24ed4304541356a07786f26740943f26a96e759e94a297008c9f519`.

BTXT resolves and unconditionally stores its result at `0x2A4637..0x2A4647`;
null is diagnosed at `0x2A4651..0x2A465F` and parsing advances. ATXT uses the
global default only for literal FormID zero at `0x2A472B/0x2A4778`. A missing
nonzero reference retains null through `0x2A473A..0x2A476F` and stores it in
the fixed slot at `0x2A477F..0x2A479C`. ID `18758` tests the base pointer at
`0x2AA032` and every alpha pointer at `0x2AA338`; null jumps past list traversal
and parameter accounting. ID `18703` ultimately returns success at `0x2A485D`
while retaining its bad-record diagnostic.

**Conclusion:** Offline placement must preserve the unresolved declaration as a
last-write null slot, then skip it before GNAM and cap accounting. It must not
abort the cell, revive an earlier overwritten texture, or substitute the
literal-zero ATXT default. The stock diagnostics remain reported. ID `18726`,
called during final bad-record handling, is not captured, but the stored null
and downstream placement skip are direct and high-confidence.

## 2026-08-17 - Strict SSE-v105 BSA provider

**Question:** Can archived winning grass-model bytes enter the parser-neutral
asset boundary without extraction, proprietary fixtures, or an unpinned host
compression library?

**Evidence:** Pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` establishes the version-105 header,
24-byte SSE folder record, ordered filename association, bit-30 compression
flip, embedded-name prefix, decoded-size word, and LZ4-frame payload. Pinned
xEdit independently confirms the sequential folder/file/name layout and XOR
compression rule. The vcpkg baseline already used by the project resolves LZ4
`1.10.0` with an exact upstream archive hash.

**Implementation:** `CreateSseBsaAssetSource` validates complete named metadata,
checked count arithmetic, name totals and terminators, file data offsets and
sizes, folded mesh-key uniqueness, and an immutable archive size before
publishing a source. Reads validate and skip embedded names, enforce a decoded
size ceiling, copy uncompressed bytes exactly, and decode one strict LZ4 frame
when the pinned target is present. Without it, compressed selection is an
explicit terminal error rather than an unverified fallback.

**Validation:** Runtime-generated project-authored v105 fixtures cover mixed-case
lookup, BSA provenance, default-compressed plus flipped-uncompressed semantics,
embedded names, optional LZ4 decode/unsupported behavior, bad version, file
offset beyond EOF, and case-fold collisions. Both offline test executables pass
after an exactly four-job build. No stock, Steam, Fluorine, or mod asset was
read.

**Confidence:** High for the named v105 table, bounds, uncompressed, embedded,
and compression-selection behavior. LZ4 frame code is enabled only in a pinned
dependency build; archive discovery/priority and NIF interpretation remain
separate.

**Private stock cross-check:** A temporary read-only harness indexed the local
stock `Skyrim - Meshes0.bsa` (SHA-256
`3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d`) in
8.138 ms and returned a clean miss for the canonical RockGrass path. It indexed
`Skyrim - Meshes1.bsa` (SHA-256
`49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880`) in
4.474 ms, matched the named entry, validated/read its stored compressed framing,
and then returned the designed `compressed unsupported` error in 0.008 ms
because this build lacks the pinned LZ4 target. It returned zero decoded bytes.
The temporary harness was deleted; no archive was extracted and Skyrim was not
launched.

A second bounded private check enabled the same provider against the installed
Fedora `lz4-libs 1.10.0-4.fc44` runtime using the exact matching `lz4-devel` RPM
downloaded only to a temporary directory. `rpm -Kv` verified its Fedora OpenPGP
signature; the headers identify LZ4 `1.10.0` and frame API version `100`. The
provider decoded `meshes/landscape/grass/rockgrass01.nif` entirely in memory to
2,501 bytes with SHA-256
`7a3c9f28107847aac4491299d6b28771944d5b8062bbeac9d907eab0c0a2af6c`,
exactly matching the previously documented independent NIF hash. Process exit
released the bytes; the RPM, header tree, harness, and binary were deleted and
their absence verified. No Fluorine component or game process was used.

## 2026-08-17 - First lossless offline whole-cell placement pass

**Question:** Can the now-standalone parser, density, RNG, surface, water,
slope, and packed-instance primitives reproduce a complete real cell without
Skyrim, and can they scale across the base masters?

**Implementation:** Added `BaseLandCompiler` as a logical placement boundary.
It prepares alpha, anchors, slope data, block origin, and one cell RNG; lazily
reconstructs VHGT once when a candidate first needs a surface; retains selected
parameter provenance and empty runs; and returns first-encounter GRAS metadata
plus lossless packed batches. It requires the captured inset-one/half-extent-128
policy and applies an explicit per-parameter work safety limit. Stock 256 KiB
drop behavior and NGIO's 128 KiB duplicate-shape behavior are intentionally
deferred to asset-resolved assembly.

`offline_compile_plan --compile-base-land` now reports per-cell logical types,
parameter batches, candidate and rejection counts, accepted instances, exact
packed payload bytes, quadrant totals, and packed-word diagnostics. The CLI
also accepts only explicitly supplied settings files and typed overrides, with
compiled-default/file/flag provenance and deterministic caller precedence.

**Validation:** The exact four-job build passes both core and settings test
targets. Skyrim plus Update produced all 15,648 cells ready while retaining
diagnostics for 101 unresolved effective LTEX slots across 37 cells. It produced
88,939,406 candidates, 13,600,394 accepted instances, and
435,212,608 logical payload bytes in about five seconds. The target cell
produced 7,781 instances. Its
seven runtime FormIDs, type order, per-type and per-quadrant counts, and defined
packed-word FNV-1a values are identical to `offline_cgid_inspect` over the
250,410-byte private CGID fixture. No Skyrim process or NGIO was used.

The five-base-master pass produced 52,179 ready and four missing-height cells in
about 7.4 seconds. Each missing-height cell is a Soul
Cairn LAND with an active density-passing candidate but no VHGT. The compiler
does not invent a surface default. Its command
returns nonzero when any requested placement cell is unsupported.

**Confidence:** High/exact for the successful primary owning-LAND path and its
packed payload order. NIF/BSA resolution, NGIO shape duplication, non-LAND
collision/cliff relocation, missing-VHGT fallback, and final CGID publication
remain separate gates.

**Assembly follow-up:** Added `AssembleNgioLogicalCgid` as a pure post-placement
stage. It requires nonzero resolved triangle/vertex counts for every encountered
GRAS, chooses the first created matching type whose current quadrant staging is
below NGIO's 128 KiB threshold, creates a duplicate otherwise, rejects a whole
parameter batch if even the selected type would reach 256 KiB, flushes at
quadrant boundaries, and delegates exact group chunks/bounds to the closed CGID
helpers. Tests cover the Rock `404/404/115` split, a two-type 128 KiB duplicate,
oversized-batch failure, and missing geometry. Canonical-zero triangle totals
must be requested explicitly; loader/render compatibility remains unclaimed.

## 2026-08-17 - Soul Cairn missing-VHGT boundary audit

**Question:** Can the four five-base-master Soul Cairn failures be completed
exactly from neighboring LAND or WRLD default data without another runtime
capture?

**Offline record audit:** A filtered five-base-master
`offline_compile_plan --compile-base-land` run reproduced exactly four
`missing-height-data` events. All are in winning Dawnguard WRLD `001408`
`DLC01SoulCairn`: CELL/LAND pairs `0127C4/00C0D9` at `(7,8)`,
`0127C3/00C143` at `(8,8)`, `01270E/00C0CD` at `(9,8)`, and
`012706/00C0CE` at `(9,9)`. Each reaches an active density pass for GRAS
`Dawnguard.esm:0078AE` before height reconstruction stops.

A bounded raw-record parser independently checked each winner. All four LANDs
have `DATA=0x1C` and texture-layer subrecords but omit VHGT, VNML, and VCLR.
Pinned xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbDefinitionsTES5.pas:7888-7902`, identifies `0x1C` as layers, unknown
bit `0x008`, and auto-calc normals, with the height/normal-present bit clear.
The winning WRLD contains WNAM raw FormID `0000003C`, PNAM `0x0004`, and DNAM
floats `0.0f/-10000.0f`. Its parent-land-data bit is clear. The two later base
masters cannot override Dawnguard records because neither TES4 header lists
Dawnguard as a master.

Neighbor inventory ruled out a unique adjacent source. LANDs `00C0CB` at
`(6,7)`, `00C0CC` at `(6,8)`, `00C0DA` at `(7,9)`, and `00C148` at `(8,9)`
also omit VHGT/VNML, while other surrounding cells contain independent height
maps.

**Loaded-code audit:** The complete ID `13344` capture floor-selects a CELL
from world XY, validates an exterior loaded CELL, obtains its LAND through ID
`18970`, and tail-dispatches to ID `18763`. Complete ID `18754` constructs an
in-bounds descriptor whenever `TESObjectLAND+0x40 loadedData` is non-null; it
does not inspect OBJ_LAND's height-map bit. Complete ID `18763` therefore uses
the owning `LoadedLandData` success path for these positions: it reads three
relative heights, interpolates, adds `+0x49C0`, and returns true. Its explicit
WRLD-default accessor ID `20483` is reached only after descriptor failure.

Complete ID `18703` shows that ID `18788` at RVA `0x2ACF00` initializes or
allocates loaded LAND data before the DATA/VHGT parse. No later write fills the
height plane when VHGT is absent. Pinned CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESObjectLAND.h:62-82`, confirms the inline height, color, normal,
and base-data layout. Existing private capture `20260817T080647Z` has raw
SHA-256
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`
and contains the complete queried wrapper/loader bodies except ID `18788`.

**Conclusion:** Neighbor fallback is disproved for an in-bounds owning query.
Using the WRLD's `0.0f` directly is a strong inference because an initialized
flat loaded plane would produce that result, but the exact height-base and
auto-normal values remain unobserved. Production continues to return explicit
`missing-height-data` rather than inventing a flat surface.

**Next capture:** Designed
`docs/experiments/soul-cairn-missing-vhgt-initialization.md`. The smallest
static range is complete ID `18788`, RVA `0x2ACF00..0x2AD0E0`, exactly
`0x1E0` bytes, plus only direct initialization callees. A single post-load
height/normal/base probe on LAND `00C0D9` is an acceptable behavioral
alternative. No Skyrim process was launched and no private fixture was
modified during this audit.

## 2026-08-17 - Immutable explicit-settings provenance

**Question:** Can a caller reproduce the exact explicit INI bytes used by a
compile without introducing a path-inspection/read race?

**Implementation:** `LoadExplicitGrassSettingsFiles` now opens each caller path
once with the file position at end, obtains the bound from that handle, seeks
that same handle to the beginning, and performs one read of `bound+1` bytes.
It rejects bounds over 1 MiB, short reads, and a sentinel byte beyond the
measured end. The owned result bytes feed both parsing and an internal SHA-256
implementation. `LoadedGrassSettings` retains ordered path/byte-count/digest
metadata; schema-1 `settings-input` events emit all three fields.

**Validation:** Focused tests match the standard SHA-256 empty and `abc`
vectors, verify exact ordered metadata for temporary INIs, rewrite a path after
load and confirm its returned settings/digest remain the original snapshot,
and reject a 1 MiB-plus-one file. On Linux, `/proc/self/cmdline` deterministically
reports an end position of zero while yielding content, exercising the
growth/trailing-byte rejection without a concurrent writer. The exact
four-job build and all three CTest targets pass. A plan-only stock invocation
with `/dev/null` emitted `bytes:0` and SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.

**Confidence:** High for byte identity and ordered offline provenance. This
does not claim or discover native Skyrim INI-file precedence.

## 2026-08-17 - Clean-room SSE NIF grass geometry metadata

**Question:** What is the smallest safe NIF parser that supplies the exact mesh
counts already required by logical CGID assembly?

**Pinned evidence:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes SSE's fixed
version tuple, modern block type/size/string tables, `NiNode`/`BSFadeNode`
serialization,
and the inline `BSTriShape` family. The block table makes full object-model
decoding unnecessary: only exact block zero and its exact first child need
interpretation.

**Implementation:** Added `DecodeSseGrassNifGeometry`, an independent
byte-span decoder. It requires canonical little-endian SSE framing, selects
only block-zero `NiNode` or serialization-identical `BSFadeNode`
`childRefs[0]`, accepts the four proven inline shape types, validates common
data and subtype sizes, and exposes explicit status, error, root type, block
index, child type, triangle count, and vertex count. Unknown unselected blocks
remain opaque. Nifly is neither linked nor copied.

**Validation:** A dedicated project-authored fixture builder covers the four
positive layouts, both root types, and the strict malformed-input matrix,
including every prefix truncation. The warning-as-error release build completed
with exactly four jobs and all three CTest targets passed.

A later bounded private integration pass supplied the installed stock BSAs
explicitly. It found all 25 distinct winning Skyrim.esm-plus-Update.esm GRAS
models in `Meshes1`; all 25 parsed ready as `BSFadeNode` plus direct child-zero
`BSTriShape`. RockGrass returned the independently known 54/47 count pair from
its 2,501-byte decoded asset. No asset was extracted or retained, and no game,
profile, or mod-manager process was accessed.

**Confidence:** High for the pinned SSE layouts, bounded parser behavior, and
the stock two-master corpus. Other modlists may use unsupported layouts and
remain fail-closed.

## 2026-08-17 - Ordered grass geometry catalog

**Question:** Can winning GRAS models flow from ordered assets to logical CGID
assembly without binding archive precedence to the NIF parser?

**Implementation:** Added `ResolveGrassGeometryCatalog`. It validates unique
GRAS FormKeys, canonicalizes each model path, resolves caller-ordered asset
sources, invokes the strict metadata parser, preserves request order, and emits
assembler counts plus asset/root/child provenance. It distinguishes unsafe
paths, not-found assets, provider failures, unsupported NIFs, and invalid input.

**Validation:** Synthetic NiNode and BSFadeNode assets in ordered memory
providers verify priority/provenance, exact counts and types, missing assets,
duplicate FormKeys, and malformed NIF propagation. The exact four-job build and
all three CTest targets pass.

**Conclusion:** asset-order discovery remains a caller responsibility, but the
complete count-resolution seam is now shared by loose and BSA providers and is
ready for generator CLI wiring.

## 2026-08-17 - Safe streaming CGID output-run boundary

**Question:** What is the smallest filesystem policy that lets a generation
CLI stream validated cells without inferring a game path or destroying an
existing cache?

**Implementation:** `PrepareCgidOutputRun` accepts only an explicit absolute
path ending in exact `Grass`. It rejects dot components, control bytes,
symlinked components, non-directory components, and missing parents. It may
create only the final directory and never enumerates or deletes existing cache
contents. `CgidOutputRun::Publish` revalidates the directory, derives the safe
cell filename, and delegates default no-clobber or explicit replacement to the
existing validated atomic CGID publisher. Every result carries the cumulative
attempted, published, failed, and byte counters used by progress events.

**Validation:** Project-authored temporary-directory tests cover final-directory
creation, reuse without content removal, safe filename composition, default
overwrite refusal and byte preservation, explicit replacement, counter
snapshots, missing-parent refusal without recursive creation, dot traversal,
regular-file destinations, non-directory parents, and both final and parent
directory symlinks. The focused warning-as-error target builds with exactly
four jobs and passes.

**Confidence:** High for bounded single-process policy and atomic per-file
delivery. Portable path revalidation is not represented as protection against a
hostile concurrent filesystem actor; such hardening would require native
directory-handle-relative operations.

## 2026-08-17 - Explicit ordered loose/BSA source configuration

**Question:** How can generator CLI wiring accept asset priority without
embedding Steam or mod-manager discovery in the standalone core?

**Implementation:** Added `ParseExplicitAssetSourceSpecs` for repeatable exact
`loose=<Data directory>` and `bsa=<SSE v105 archive>` values, listed highest
priority first. It preserves input indices, paths, and deterministic provenance
names. `CreateExplicitAssetSources` preflights every supplied path before
constructing the existing loose/BSA providers, returns no partial list on
failure, and preserves the specification order used by first-found resolution.
The parser bounds source count and path length and accepts an empty list without
discovering anything.

**Validation:** Focused temporary tests reverse two loose roots and prove caller
order alone selects the bytes, resolve a lower-priority project-authored v105
BSA after a loose miss, retain provider provenance, reject malformed and
oversized tokens, stop on a missing later path without publishing the earlier
provider, and propagate existing folded-path collision errors. The dedicated
target builds and passes without reading stock/profile data.

**Confidence:** High for explicit parsing, provider construction, ordering, and
provenance. Translating MO2/Vortex state into the authoritative ordered token
list remains outside the core and unimplemented.

## 2026-08-17 - First full offline stock CGID generation

**Question:** Can the completed primary-LAND, asset, NIF, assembly, and atomic
delivery seams produce and validate a complete stock cache without Skyrim or
NGIO?

**Implementation:** `offline_compile_plan --generate-grass` now requires an
absolute explicit output path ending in `Grass` and at least one repeatable
`--asset-source loose=...|bsa=...` in highest-to-lowest order. Initial placement
discovers only actually encountered GRAS models. The CLI resolves their
geometry, repeats placement/assembly to validate every semantic result and
exact file size, preflights all safe leaf names and collisions, and only then
prepares output. Publication repeats assembly again, checks exact totals, and
uses the validated atomic output-run API. No-clobber is default.

**Pinned build:** A temporary vcpkg checkout at baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` supplied LZ4 1.10.0 and zlib
1.3.2. The release build used exactly four parallel jobs and all five CTest
targets passed.

**Stock result:** With `Meshes1` before `Meshes0`, Skyrim.esm plus Update.esm
resolved 27 encountered GRAS records across 25 distinct model paths and
generated 15,648 files totaling exactly
438,678,257 bytes. It tested the known 88,939,406 candidates and accepted
13,600,394 instances. The run finished in 16.06 seconds with 462,664 KiB peak
RSS, zero semantic failures, zero write failures, and valid schema-1 NDJSON.
An independent four-process inspection decoded and byte-round-tripped all
15,648 outputs: 21,465 serialized types, 62,174 patches, and the same
13,600,394 instances. Of those files, 9,854 are the explicitly reported
four-byte zero-type policy case.

**Oracle comparison:** Generated `Tamrielx0002y-014.cgid` is exactly 250,410
bytes with seven types, 29 patches, and 7,781 instances. Type metadata/order,
patch/instance counts, and every packed-word digest match the private fixture.
There are exactly 36 differing bytes. A structural comparison proved they are
only the four-byte `instanceAux` fields of the nine Rock patches; after clearing
that field in both inputs, every byte is equal. The fixture values are the
previously proven constructor-uninitialized triangle-total residue, while the
offline output uses deterministic canonical zero.

**No-clobber result:** A second run against the populated directory completed
semantic preflight, found 15,648 existing destinations, attempted zero writes,
returned nonzero, and left the controlled file SHA-256 unchanged.

**Conclusion:** Complete primary-LAND CGID generation no longer requires a
Skyrim launch or NGIO. The remaining accuracy claims are deliberately bounded
by collision/cliff scene filtering, non-primary/missing-height surfaces, native
zero-type file policy, asset-order discovery, and triangle-total loader/render
compatibility.

## 2026-08-17 - Generator fail-closed and provenance audit

**Question:** Can a generation run publish a partial or unreproducible corpus
after a known semantic, destination, or repeat-assembly discrepancy?

**Implementation:** Generation now treats omitted winning LANDs as preflight
failures, checks destination collisions in an ASCII-folded Windows-compatible
namespace, validates every planned leaf in both create and replacement modes,
and rejects stale unplanned `.cgid` leaves in either mode. Direct failures
and cells blocked by a run-level failure are reported separately. Exact output
bytes become unavailable when semantic preflight is incomplete. Each plugin and
resolved NIF event identifies the exact in-memory snapshot by byte count and
SHA-256. The repeat pass compares a SHA-256 of every complete canonical CGID
encoding in addition to semantic totals. Native-unverified zero-type cells now
fail closed unless `--allow-unverified-empty-cgid` is supplied explicitly.

**Validation:** Both the normal and pinned-LZ4 trees built with exactly four
jobs and passed five of five CTest targets. The final explicit-opt-in 0.2.0
replacement run published 15,648 files and 438,678,257 bytes in 19.70 seconds
at 462,128 KiB peak RSS. A fresh four-process strict inspection decoded and
byte-round-tripped every file: 21,465 types, 62,174 patches, 13,600,394
instances, zero round-trip failures, and 9,854 zero-type documents. A current
no-clobber run reported all 15,648 destination conflicts, attempted zero
writes, returned nonzero in 11.94 seconds, and preserved controlled output
SHA-256 `782b2e6b682a11c5107695427415de63360f46bec2c14dbeb81018e4491a285e`.
The default empty policy separately reported 9,854 direct failures, blocked the
other 5,794 cells, and did not create its requested `Grass` directory. A
replacement run against a directory containing only a synthetic `Stale.cgid`
sentinel returned a terminal stale-leaf error before output preparation or any
publication and preserved sentinel SHA-256
`e57de0c4f4177ff4746188c5c0f66e4ac361c8c796b36d9c19b9ac5a4f39e4c0`.

**Conclusion:** Known semantic, filename, destination, repeatability, and empty
policy failures are fail-closed before publication. Per-file atomicity still
cannot make a replacement run directory-transactional after an unexpected
mid-write host I/O failure; that narrower hybrid-directory risk remains
explicit.

## 2026-08-17 - NGIO collision and cliff-relocation boundary audit

**Question:** Where must an offline collision implementation enter the proven
candidate pipeline, what scene and mutable state does pinned NGIO consume, and
how do its branches affect the captured global RNG?

**Evidence:** Read-only analysis combined the pristine Skyrim `1.6.1170.0`
candidate capture with NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, primarily
`src/Hooks.cpp:11-47,212-328`, `src/RaycastHelper.cpp:49-857`,
`src/Util.cpp:54-252`, and `src/ObjectHandler.cpp:5-134`. The existing private
NGIO fixture was not treated as collision evidence because its explicit INI
disabled both ray casting and cliffs; the installed `1.6.3` DLL also has no
claimed source identity with the audited checkout.

**Result:** The AE hook is exactly RVA `0x203E74`, after native slope checks at
`0x203E5E..0x203E6E` and before lighting, rotation, and height draws. A false
ordinary result jumps to `0x203D1E`; accepted or relocated candidates resume at
`0x203E79`. NGIO makes no grass-RNG call, so a collision rejection retains the
already-consumed density and two XY draws but skips the three accepted-tail
draws, changing all later candidates.

Default phantom overlap uses the LAND save-parent CELL; legacy rays and every
cliff ray use the player's active CELL. Collector inputs include collision
layers, reference/base-form identity, configured ignore/cliff lists, and
rendered nearest-vertex shape names. Cliff relocation casts upward 600 units,
applies slope and configured shape rules, and validates four offset support
rays. An unchanged result reruns ordinary filtering with cliff bodies ignored.
The source also mutates the shared `GrassParam::fitsToSlope` before support
validation and does not roll it back on later failure.

The pinned Address Library resolved the smallest companion wrapper ranges:
IDs `60938` at `0xB31690..0xB3174F`, `60941` at
`0xB317E0..0xB319CF`, `60949` at `0xB32220..0xB3224F`, `78799` at
`0xEC2D30..0xEC2ECF`, `78820` at `0xEC3BD0..0xEC3C2F`, `61535` at
`0xB45840..0xB4589F`, and `77988` at `0xE8C250..0xE8C2AF`.

**Decision:** ADR-0015 places a pure scene-query seam after base slope
acceptance and before any accepted-tail draw. It keeps owner and active scenes
distinct, retains mutable fit state for the parameter run, and fails closed when
requested scene data or query behavior is unsupported. A bounded three-object
runtime fixture is designed but was not launched during this audit.

## 2026-08-17 - Scene-query core contract and output-inventory correction

**Question:** Does the landed core preserve the audited collision boundary
without overstating the capabilities of the current generator CLI, and are
output inventory rules identical in both write modes?

**Implementation evidence:** `GrassRecords.cpp:58-72` decodes one 12-byte GRAS
`OBND` into signed 16-bit minima then maxima. `GrassSceneQuery.h:13-62` defines
the five results, candidate inputs, and terrain-only/required policies.
`BaseLandCompiler.cpp:156-170,448-570` enforces policy, invokes the query after
slope and before the accepted tail, updates the six counters, persists fit
state, and validates relocation. `CompilePlan.cpp:648-656` labels the CLI
`primary-terrain-only`; `CompilePlan.cpp:1600-1661` applies unsafe, case-fold,
case-spelling, and stale inventory rejection outside the write-mode branch.

**Validation evidence:** `PackedInstanceTests.cpp:635-659` covers signed and
duplicate OBND. The scene-query block beginning at line 3063 covers missing
required providers, unchanged acceptance, pre-tail rejection, relocation,
unsupported and query-error distinction, nonfinite/unchanged/non-unit
relocation failures, and persistent fit state. These are project-authored
fixtures; no runtime collision oracle was launched. A disposable CLI regression
also confirmed `primary-terrain-only` plus six zero scene counters in plan and
base-LAND output. Synthetic stale and case-mismatched leaves both produced
nonzero exits with zero attempts/publications and unchanged fixture hashes.

**Conclusion:** The reusable core seam is implemented and fail-closed, but the
CLI truthfully remains a no-query primary-terrain-only mode with zero scene
counters. Create-new and replace-existing both reject stale and case-conflicting
CGID inventories before publication; only exact planned-leaf replacement
differs between them. Stale inventory is a terminal `error`, while a planned
case conflict remains a per-cell failure followed by `complete`.

## 2026-08-17 - Placed-reference inventory and 0.2.1 stock regression

**Question:** Can collision-scene construction begin from resolved, lossless
winning REFR/ACHR data without confusing physical plugin grouping with runtime
attachment, and did adding that input or the scene-query seam change current
terrain-only output?

**Implementation:** Plugin scanning now preserves CELL child groups 8/9/10.
The placed-reference decoder validates finite transforms/scale and nonzero base
links while preserving flags, radians, optional data, and deleted tombstones.
The winning inventory resolves base, WRLD, CELL, XESP, and XOWN FormKeys,
validates base winners/types, and reports explicit failure categories. GRAS
signed OBND is also available to the already-landed post-slope/pre-tail query.
The later physical-index prerequisite pass now resolves and live-type validates
WRLD/CELL before classifying NAME. This gives missing/deleted/invalid-base
entries a trustworthy normalized physical owner, with owner faults taking
fail-closed precedence. Inventory entries also retain the opaque dense winner
identity from their shared compact snapshot.

**Validation:** The stock two-master inventory produced 713,023 entries:
712,929 decoded, 93 deleted, and one explicit REFR-to-SPEL invalid-base-type
exception; every malformed, unresolved, missing-base, and deleted-base counter
was zero. The ordinary and pinned-LZ4 0.2.1 builds each used four jobs and
passed all five CTest targets.

A fresh LZ4-enabled terrain-only generation published 15,648 files totaling
438,678,257 bytes in 19.06 seconds at 462,268 KiB peak RSS. Strict parallel
inspection found 21,465 types, 62,174 patches, 13,600,394 instances, and zero
round-trip failures. Its sorted per-file SHA-256 manifest is byte-identical to
the prior 0.2.0 corpus (manifest SHA-256
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`).

**Conclusion:** 0.2.1 adds collision prerequisites without changing a single
current primary-terrain-only CGID byte. Runtime enabled/attachment/large-ref
and Havok scene semantics remain explicitly unresolved.

## 2026-08-17 - Raw per-definition WRLD RNAM decoding

**Question:** Can large-reference declarations be preserved exactly, including
source and duplicate structure, without prematurely modeling Skyrim's runtime
merge and CELL attachment behavior?

**Pinned evidence:** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Worldspace.xml:74-84`, specifies one coordinate pair, a 32-bit count, and
eight-byte FormID/coordinate entries. xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsCommon.pas:9737-9762`, confirms serialized Y/X order and signed
16-bit coordinates. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`TESWorldSpace.h:100-110`, distinguishes full runtime-merged maps from the
duplicate/grid-filtered attach map. xEdit `wbLOD.pas:2386-2442` is corroborating
tool behavior over masters and overrides, not proof of runtime merge order.

**Implementation:** `DecodeWorldspaceLargeReferenceDefinition` accepts exactly
one WRLD payload plus explicit plugin and record indices. It records raw WRLD
FormID/flags, full subrecord and RNAM ordinals, signed outer and containing-cell
coordinates, raw reference FormIDs, and entry ordinals. Framing smaller than
eight bytes, a nonintegral eight-byte tail, or any count/exact-size mismatch is
rejected before allocation. Duplicate grids, FormIDs, and exact tuples remain
ordered data and are flagged/counted on later occurrences.

**Validation:** Project-authored synthetic records cover negative coordinates,
source provenance, zero-entry blocks, repeated grids, repeated FormIDs with
distinct positions, repeated exact tuples, wrong record type, short framing,
count mismatch, and trailing bytes. The exact four-job Release build passed all
five CTest targets. A disposable read-only scanner then decoded every source
WRLD in Skyrim.esm and Update.esm: 50 definitions, 40 with RNAM, 11,333 blocks,
193,930 entries, zero repeated grid blocks, 153,097 later repeated FormIDs, and
24,683 later repeated exact tuples.

**Conclusion:** Raw per-definition RNAM is closed. No CompilePlan path consumes
it. Runtime override merging, filtering, moved references, enabled state, and
owner/active CELL scene attachment remain the subject of the bounded follow-up
experiment.

## 2026-08-17 - Cell-bound query and stock base-definition inventory

**Question:** Can the scene-query seam distinguish overlapping worldspaces,
and can referenced base definitions be classified without guessing every
record's model layout?

**Implementation:** The query now exposes an immutable WRLD/CELL/coordinate
identity and `CompileBaseLandCell` separately receives the expected identity;
the two must match exactly before candidate work. Grass FormKeys are passed
nonowningly on the hot path. Payload FormIDs reject indices outside their
source context while the separately evidenced record-header fallback remains.
The new base-object inventory requires signed `OBND`, decodes `MODL` only for
the exact 23 generic schemas, and labels ARMO/no-model/NPC_/unsupported cases.
Diagnostic callers reuse one winner/resolver snapshot and reserve only placed
winners.

**Validation:** Both ordinary and pinned-LZ4 builds used exactly four jobs and
passed all six CTest targets. The two-master base-LAND run remained exact at
88,939,406 candidates and 13,600,394 instances with six zero scene counters.
The read-only reference/base diagnostic retained 712,929 decoded references,
93 tombstones, and the one REFR-to-SPEL exception. It produced 15,970 unique
bases: 12,185 decoded models, 822 absent generic models, 233 ARMO, 262 no-model,
2,467 NPC_, and one unsupported SPEL; all malformed/missing/deleted base
counters were zero. Peak RSS was 725,080 KiB in 0.93 seconds, down from the
earlier approximately 819 MiB diagnostic. Skyrim was not launched and no
BSA/NIF/profile/prefix was read.

**Conclusion:** plugin-data identity and ordinary base-model metadata are now
fail-closed inputs. Runtime large-reference merge/attachment, enabled state,
ARMO/NPC composition, NIF collision bodies, and deterministic Havok queries
remain explicit before collision-aware CLI generation can be enabled.

## 2026-08-17 - Winning base-object definition inventory

**Question:** After REFR/ACHR base resolution, which winning definitions may use
a common model-path decoder without confusing incompatible `MODL` schemas?

**Pinned evidence:** xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsTES5.pas:9623-9625`, supplies the exact REFR base set. Its generic
model helper at lines 873-886 is optional by default; ARMO lines 4049-4090 use
sex-specific world models and armature FormIDs; ASPC/TXST/SOUN and NPC_ have
separate schemas. `wbDefinitionsCommon.pas:6434-6448,9074-9090` confirms a
required `OBND` of two signed 16-bit vectors. Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` independently corroborates those
common records.

**Implementation:** Added an exact 23-type generic-model gate, explicit ARMO,
no-model, NPC, and unsupported classes, required signed bounds, and strict
optional generic model decoding. `BuildWinningBaseObjectInventory` deduplicates
resolved base FormKeys in first-reference order and retains use count plus
winning plugin/record provenance. All special and failure states have distinct
statuses and counters. No scene or CompilePlan path consumes the API yet.

**Validation:** Synthetic fixtures cover every type class, signed `int16`
extrema, missing/duplicate/wrong-sized bounds, absent/duplicate/empty/control-
containing models, malformed framing, binary special-schema `MODL`, missing and
deleted winners, an upstream invalid-base entry, later override selection, and
reference deduplication. The exact four-job Release build passed all six CTest
targets. No game, plugin, BSA, profile, or proprietary asset was read.

**Conclusion:** The generic base-model metadata boundary is closed at the
plugin layer. ARMO model selection, NPC composition, NIF collision extraction,
and runtime scene membership remain separate fail-closed blockers.

## 2026-08-17 - Compact winning-record index

**Question:** Can future physical-scene code query winner liveness and type
without owning another plugin-name string for every record?

**Implementation:** Added an immutable sorted index built from the existing
`ResolvedRecord` and `PluginIndex` snapshots. Plugin names are interned once;
each winner is a compile-time-checked 20-byte integer row retaining local ID,
type, source indices, and deletion state. Construction rejects empty keys,
out-of-range or unrepresentable source indices, duplicate FormKeys, and source/
snapshot deletion disagreement. Lookup distinguishes missing, live, and deleted
records; live-type lookup and deterministic read-only iteration are explicit.

**Validation:** Dedicated synthetic tests cover ordering, provenance, every
lookup state, exact-case identity, type matching, plugin interning, validation
failures, and empty snapshots. A 100,000-entry/ten-plugin benchmark measured
2,000,672 estimated owned bytes, 7 ms construction, and 3 ms for 100,000
successful lookups. Those timings are observations rather than thresholds. The
exact four-job Release build passed all eight CTest targets; no proprietary
input or runtime launch was used.

**Follow-up integration:** The diagnostic placed-reference and base-object
inventories now share one completed index, while the wide winner vector is
released before the 713,023-entry reference view is materialized. Stock counts
were unchanged and final two-master peak RSS was 725,080 KiB in 0.93 seconds.
Both ordinary and pinned-LZ4 exact four-job builds pass all eight tests.
The final coherence hardening binds the compact index to the resolver's exact
normalized context descriptor and verifies every winner against its source
record FormID; a same-count unrelated resolver is rejected in focused tests.
The index now also exposes an opaque `WinningRecordId` backed by the canonical
sorted row ordinal. Tests verify live/deleted identities, missing-without-ID,
reverse lookup, and out-of-range rejection.

**Conclusion:** compact immutable winner lookup is now proven in the diagnostic
inventory path and ready as an input to later scene construction. CompilePlan
is not wired to it, and it does not settle runtime membership or collision
behavior.

## 2026-08-17 - RNAM membership and XESP collision boundary

**Question:** Which plugin reference structures can already determine CELL
collision membership without inventing Skyrim runtime state?

**Evidence:** CommonLib `TESWorldSpace.h:100-110` confirms full/reverse/filtered
large-reference maps and filtered-map CELL attachment. SolitudeWorld's master
436-entry RNAM plus Update's 16 duplicate occurrences provide a bounded stock
cross-definition case: only REFR `00037EF1` at `(-14,25)` has matching outer
and containing cells. CommonLib enable-parent/children extras and pinned
Mutagen/xEdit XESP schemas confirm the authoring/runtime graph structures. NGIO
`RaycastHelper.cpp:299-319,599-616` checks only already-attached Havok bodies.

**Result:** large-reference membership accumulates contributing definitions,
then collapses duplicates and filters mismatched containing cells before CELL
attachment; normal winning-WRLD replacement is incorrect. Exact traversal and
conflict order remain unknown. XESP bit `0x01` is opposite-parent and `0x02` is
Pop In, but plugin-only parent XOR is xEdit tool inference rather than proof of
runtime body state. XLKR is separate and must not be treated as an enable edge.

**Conclusion:** raw RNAM and an authoring enable graph may be built losslessly,
but moved/deleted conflict handling, enable propagation, 3D/Havok timing, and
owner/active CELL attachment remain fail-closed runtime experiments. No game
was launched and no repository code changed for this research audit.

## 2026-08-17 - Immutable XESP authoring-graph inventory

**Question:** Can the confirmed XESP authoring structure be made available to
later physical-scene work without exposing an inferred runtime-enabled result?

**Implementation:** Added `EnableStateAuthoringGraph`, consuming the existing
placed-reference inventory and `WinningRecordIndex`. Construction admits only
active `DecodedRecord()` entries, validates every node against its winning type
and source record, preserves initial-disable and all raw XESP bytes, and
classifies graph-node, external, missing, deleted, invalid-type, and unavailable
placed-reference targets. Iterative traversal handles unbounded input depth
without C++ recursion and records root/terminal status, decoded-parent hops,
cycle representative, and cycle length.

**Validation:** A dedicated synthetic graph covers initially clear/set roots,
same-parent chains, opposite plus Pop-In, unknown bits and nonzero trailing
bytes, all six parent-target states, a two-node cycle, a node leading into that
cycle, skipped deleted/malformed inventory entries, and inconsistent inputs.
The exact four-job Release build passes all eight CTest targets. No plugin,
asset, profile, runtime, or private capture was read.

**Conclusion:** XESP structure is now a bounded immutable input. The API has no
XOR evaluator, `runtimeEnabled`, collision-membership, or CompilePlan/BaseLand
integration. The already-designed runtime fixture remains necessary before a
physical scene can include or omit any active reference on enable-state grounds.

## 2026-08-17 - Stock generic-base collision NIF inventory

**Question:** Which collision block families occur behind the now-resolved
generic base-model paths, and what bounded parser slice has meaningful stock
coverage?

**Inputs:** Read-only Skyrim.esm and Update.esm plus explicit
`Skyrim - Meshes1.bsa` then `Skyrim - Meshes0.bsa`; exact sizes and SHA-256
values are recorded in the focused note and Sources. Pinned LZ4 1.10.0 was
active. No game, profile, prefix, or mod-manager state was accessed.

**Method:** Reused the winning placed/base inventories and ordered BSA provider.
A disposable `/tmp` reader validated canonical SSE NIF header, type/index/size,
string/group, extent, footer, and root framing and counted block names without
interpreting or extracting proprietary payloads. Bytes and harness were deleted
after the audit.

**Result:** 12,185 decoded generic bases normalized to 8,141 distinct paths;
8,135 resolved, six were absent, and all found files passed structural framing.
7,051 files contained collision blocks. The inventory found 22 `bhk*` types and
86 exact type-set signatures. All 5,540 compressed-mesh files co-occur with
their data block and MOPP wrapper; the two dominant standard collision/body
chains alone cover 5,372 files. Total internal time was 674 ms and peak RSS was
730,316 KiB.

**Conclusion:** a clean-room block directory plus the two dominant compressed-
MOPP body chains is the smallest high-value parser slice. This is a prevalence-
based implementation priority, not evidence for attachment, filtering, MOPP
traversal, or hit-order semantics. All other signatures must remain explicit
unsupported results.

## 2026-08-17 - Duplicate CELL singleton hardening

**Question:** Should repeated DATA, XCLC, or XCLW subrecords overwrite earlier
values in the standalone CELL decoder?

**Evidence:** Pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Cell.xml:21-32,71-75`, models each field once rather than as a list. Pinned
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsTES5.pas:4193-4266`, likewise declares one required DATA, one
cell grid, and one water height. The existing GRAS decoder already rejects
duplicate singleton DATA and OBND fields.

**Implementation:** `DecodeCellRecord` now tracks each recognized singleton
and rejects a second occurrence before replacing decoded state. Valid one- and
two-byte DATA, eight- and twelve-byte XCLC, and four-byte XCLW behavior remains
unchanged.

**Validation:** Focused synthetic records with two valid DATA, XCLC, or XCLW
subrecords are all rejected. `cmake --build build/offline --parallel 4`
succeeded and the complete eight-test CTest suite passed. No plugin, game,
profile, runtime, or private capture was read.

## 2026-08-17 - Canonical SSE NIF block-directory core

**Question:** Can later collision parsers receive exact typed block slices
without duplicating NIF framing or inheriting the grass parser's one-root and
root-child assumptions?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
`include/BasicTypes.hpp:135-169`, `src/BasicTypes.cpp:572-695`, and
`src/NifFile.cpp:206-227,1478-1501`, establishes the canonical SSE tuple,
header tables, block-size traversal, and trailing root footer. No upstream code
was linked or copied.

**Implementation:** Added `DecodeSseNifBlockDirectory`, a parser-neutral,
bounded reader that owns type/string/group/root metadata and retains exact
absolute block extents over caller-owned immutable bytes. It preserves zero,
multiple, ordered, and repeated roots, treats group values as opaque framing,
and does not parse any object or collision payload.

**Validation:** Project-authored fixtures cover exact and zero-size spans,
empty directories, multi/repeated/zero roots, every strict prefix truncation,
all table/status families, invalid extents and roots, and exact-footer trailing-
byte rejection. The exact four-job build succeeded and all 11 CTest targets
passed. No Skyrim process, plugin, archive, NIF asset, profile, prefix, or
private capture was read.

**Private stock cross-check:** A later disposable read-only run used the exact
F-077 input hashes and explicit Meshes1-then-Meshes0 order. All 8,135 found NIFs
returned `ready`; 228,762 block views and 92,943 type declarations had zero
extent, type-index, unused-declaration, or root-view discrepancy. Every file
had one root and the four root-type counts exactly matched F-077. The run took
0.71 seconds at 715,332 KiB peak RSS; decoded bytes and the temporary harness
were removed without accessing a game process, profile, prefix, or Fluorine.

**Conclusion:** later collision decoders now have a strict reusable directory
seam. Object graphs, transforms, collision attachment, body/shape payloads,
MOPP data, filters, and query behavior remain unsupported and fail-closed work.

## 2026-08-17 - Immutable physical-reference authoring index

**Question:** Can exact CELL ownership declarations and compact placed-reference
rows be prepared without inventing Skyrim's runtime scene membership?

**Implementation:** Added `PhysicalReferenceIndex` over caller-supplied plugin
bytes/indexes, a resolver-bound `WinningRecordIndex`, the exact complete
`PlacedReferenceInventory`, and an optional matching
`EnableStateAuthoringGraph`. Construction validates snapshot and inventory
completeness, winning/source provenance, CELL singleton fields and identity,
raw-to-normalized WRLD/CELL/NAME links, finite transforms, and the centralized
pinned-xEdit REFR/ACHR base-type predicate. Rows use dense reference/base IDs,
occupy exactly 44 bytes, and are deterministically ordered independently of
inventory traversal.

**Failure policy:** Malformed and coordinate-ambiguous CELLs remain explicit
blocked buckets. Nondecoded/rejected entries block only a trustworthy owner
CELL when available and otherwise become global. Group 8, group 10, XESP, and
initial-disable declarations are preserved without attachment/enable
inference. RNAM is not consumed, so every exterior bucket with WRLD/XCLC
identity unconditionally carries `largeReferenceMergeUnknown`.

**Validation:** Dedicated project-authored fixtures cover exact rows/lookups,
permuted input, malformed and duplicate-coordinate CELLs, local/global
failures, deleted tombstones, graph mismatch, omitted/duplicate inventory,
nonfinite transforms, and forged invalid base types. The exact four-job build
succeeded and all 11 CTest targets passed. No stock content, asset, profile,
prefix, runtime, or private capture was read.

**Conclusion:** compact physical authoring facts are ready as an immutable
prerequisite, but no bucket or row states collision-scene inclusion. RNAM merge,
attachment, runtime enable state, collision graph/body decoding, filters, and
query order remain fail-closed future layers.

## 2026-08-17 - Compact immutable RNAM occurrence index

**Question:** Can every raw large-reference occurrence be resolved to compact
winning identities without prematurely implementing Skyrim's unknown merge and
attachment policy?

**Implementation:** Added `LargeReferenceOccurrenceIndex` over a span of raw
`WorldspaceLargeReferenceDefinition` values, a `FormIdResolver`, and a
`WinningRecordIndex` that must share the same nonempty snapshot descriptor.
The immutable index stores 40-byte definition, 28-byte block, and 36-byte
occurrence rows. It retains input order, all raw IDs and record flags, every
source plugin/record/subrecord/RNAM/entry ordinal, signed outer and containing
coordinates, and all decoder duplicate flags. Live and deleted WRLD/REFR
targets carry dense `WinningRecordId` values; missing, deleted, wrong-type, and
invalid-context outcomes remain distinct counters and statuses.

**Policy boundary:** An outer/containing coordinate mismatch is marked as the
confirmed runtime filter candidate but the row remains present. The API does
not merge definitions, infer cross-definition duplicates, choose a winner,
reorder occurrences, attach a CELL, or claim collision-scene membership.
Snapshot mismatch and every stored ordinal/count outside the 32-bit compact
range fail construction.

**Validation:** A synthetic Solitude-like fixture preserves master and override
occurrences separately while resolving both through their correct source
contexts. It covers repeated cross-definition FormIDs, local duplicate flags,
signed coordinate mismatch, live/missing/deleted/wrong-type/null/out-of-context
references, live/missing/deleted/wrong-type worldspaces, snapshot mismatch, and
wide source ordinals. `cmake --build build/offline --parallel 4` succeeded and
all 11 CTest targets passed. No plugin, asset, profile, runtime, or private
capture was read.

## 2026-08-17 - Diagnostic authoring-index integration

**Question:** Do the completed enable, direct-reference, and raw-RNAM indexes
construct together over the stock Skyrim.esm-plus-Update.esm snapshot while
retaining every fail-closed boundary?

**Implementation:** `offline_load_order_scan` now builds the
`EnableStateAuthoringGraph` and `PhysicalReferenceIndex` immediately after the
complete placed-reference inventory. It separately decodes every source WRLD
definition in plugin/record order and builds `LargeReferenceOccurrenceIndex`.
Any decoder or constructor error terminates the diagnostic. Summaries are copied
and the immutable indexes released before later diagnostic inventories, so the
tool does not retain them as an inferred scene or feed CompilePlan.

**Confirmed stock result:** All 713,023 winning references were represented;
712,929 became compact direct rows, 93 were deleted tombstones, and the one
official invalid-base entry became a CELL-local incomplete blocker. There were
17,682 live CELL buckets: 621 interior, 17,061 exterior, zero malformed, and 68
coordinate-ambiguous. Global blocker bits were zero; every exterior bucket
still carried its per-bucket unknown-RNAM blocker. The enable graph retained
712,929 nodes and 23,268 relations with zero cycles or unresolved parent-target
statuses.

Effective masks blocked 17,644 buckets: one incomplete-direct, 618 persistent-
attachment, zero visible-distant, 935 enable-state, and 17,061 RNAM-merge
unknown cells, with overlapping categories. Thirty-eight interior buckets had
none of these authoring blockers, but no collision-body readiness is implied.

All 50 source WRLD definitions produced 11,333 blocks and 193,930 occurrences.
Target resolution classified 193,913 live and 17 deleted REFR winners, with no
missing, invalid-type, or invalid-FormID target. Source-local flags counted
153,097 later duplicate FormIDs and 24,683 later duplicate exact tuples; 152,282
occurrences had differing outer/containing coordinates. These values are an
occurrence inventory, not a runtime merge.

**Validation:** The exact four-job build and all 11 CTest targets passed. The
final read-only diagnostic exited zero in 1.30 seconds at 972,644 KiB peak RSS. It
read the two stock masters in place, wrote only disposable `/tmp` logs, and did
not launch Skyrim or access a profile, prefix, BSA, NIF, or private capture.

**Conclusion:** the compact authoring prerequisites compose over stock data,
but the diagnostic establishes no scene-ready CELL. RNAM merge/attachment,
group-8/group-10 ownership, mutable XESP state, collision bodies, and query
ordering remain separate blockers.

## 2026-08-17 - Canonical SSE NIF relational scene graph

**Question:** Can collision parsing begin from validated local transforms and
object parentage without guessing subtype payloads or treating every reference
as a scene edge?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` establishes the common canonical-
SSE NiObjectNET/NiAVObject prefix, NiNode child/effect arrays, five exact node
layouts, the closed 43-type AV factory set, and transform validity invariants.
Pinned CommonLib corroborates runtime inheritance and field roles only.

**Implementation:** Added `NifSceneGraph` over `NifBlockDirectory`. It decodes
the common prefix for all 43 AV descendants and child/effect arrays for all 19
nodes. Only child arrays create parent/reachability edges. It validates all
references, finite transforms, nonzero scale, exactly nonsingular rotation,
root uniqueness/parentage, single parents, and acyclic topology. Unknown
reachable targets and opaque known-node suffixes return explicit incomplete
status. `RelationallyComplete()` expressly makes no full-payload or scene claim.

**Synthetic validation:** The exact four-job build succeeded and all 12 CTest
targets passed. Dedicated fixtures classify all 43 AV types and cover every
reference family, strict truncation, invalid/default directory, leaf roots and
children, opaque node suffixes, orphans, cycles, parent conflicts, roots, and
transform failures. An unknown `bhk`-prefixed type remains unresolved rather
than being rejected by a name heuristic.

**Private stock cross-check:** Reusing the exact F-077/F-079 input hashes,
ordered Meshes1/Meshes0 sources, and pinned LZ4 1.10.0 found the same 8,135 of
8,141 paths with zero read/directory error. All 8,135 sole roots decoded
exactly. Results were 7,504 ready and 631 relationally incomplete files; the
latter reached 1,189 opaque node suffixes across seven types. There were 15,691
exact nodes, 32,295 prefix-decoded AV leaves, and 179,587 fully opaque blocks,
with no malformed graph status. The asset/parse loop took 269 ms; total process
time was 1.12 seconds at 735,840 KiB peak RSS. No asset bytes were extracted or
retained, and the temporary harness was deleted.

**Conclusion:** exact transform and child topology are now available as a
bounded prerequisite. Node suffixes, collision payloads, world transforms,
attachment, filters, and deterministic query order remain separate blockers.

## 2026-08-17 - Stock coordinate-ambiguous CELL audit

**Question:** Do the 68 ambiguous physical buckets represent malformed CELL
ownership, scanner-context errors, or valid duplicate exterior declarations?

**Method:** A disposable harness iterated the production physical index through
`CellAt`, re-decoded every affected winning CELL, re-resolved its source WRLD
context, joined winning LAND records by exact dense CELL identity, and counted
the retained direct-reference group and XESP fields. It read only the pinned
Skyrim.esm and Update.esm inputs and was deleted after the audit.

**Confirmed result:** The 68 buckets are 34 `(WRLD,0,0)` pairs. Every pair has
exactly one persistent-major CELL and one ordinary CELL. All CELL DATA values
are `0x2`, all are exterior, scanner WRLD resolution matches 68/68, and no
malformed-CELL blocker occurs. Persistent buckets contain all 18,551 group-8
references; ordinary buckets contain all 2,237 group-9 references; group 10 is
zero and total XESP is 1,281. Fourteen winning LANDs point to ordinary CELLs by
exact FormKey and all fourteen form valid current plan jobs.

**Policy:** Both dense CELL identities remain preserved. Coordinate-only lookup
stays fail-closed; an explicit LAND-to-CELL link may schedule its exact job but
does not choose a general coordinate winner. Persistent group-8 attachment and
collision membership remain unknown. The focused note records all 34 pairs,
input/harness/core hashes, commands, and the smallest runtime capture.

## 2026-08-17 - Canonical SSE compressed-MOPP serialization

**Question:** What is the smallest exact serialized collision-chain boundary
that can follow the relational NIF graph without inventing Havok runtime
semantics?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` supplies base-first transfer,
reference encoding, version gates, and every field/count in the dominant
`bhkCollisionObject` through `bhkCompressedMeshShapeData` chain. Pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`
corroborates only the corresponding loaded runtime layouts.

**Confirmed result:** The five block formats and reference roles are exact for
canonical SSE. The fixed/leading sizes are 10 bytes, `250 + 4*N`,
`41 + dataSize`, 56 bytes, and 54 bytes before the compressed-data variable
sequences. Material tables, transforms, big vertices, big triangles, and chunk
records have exact serialized widths and count framing.

**Runtime boundary:** CommonLib's narrower material arrays, scaled 48-byte
transforms, 16-byte big triangles, and rearranged filter/material fields differ
from those serialized records. This proves conversion is required but does not
prove narrowing, inserted values, MOPP interpretation, chunk reconstruction,
filter packing, body transforms, or native query behavior.

**Next step:** A designed isolated experiment compares two distinguishing
inputs across repeated fresh processes, captures pre/post hashes and exact
loaded type links, and labels every mapping independently. No parser was
implemented, no proprietary asset was read, and Skyrim was not launched.

**Conclusion:** serialization is closed enough for a strict record-only
decoder; geometry, collision, and scene readiness remain fail-closed.

## 2026-08-17 - Dominant serialized collision-chain core

**Question:** Can the exact F-084 chain be decoded and owned without allowing a
caller to mix graph snapshots or misread serialized readiness as collision
readiness?

**Implementation:** Added `NifCollisionChain`. Its public entry point accepts a
directory and owner index and internally derives the relational graph from that
same directory. It validates owner reachability, local attachment and child
types, nonnull pointer target AV types, distinct reference roles, block EOF,
checked bounded counts and aggregate storage, finite scene-use floats, and
strict Boolean encoding. It owns all fixed records, opaque MOPP bytes, and raw
CMSD tables/chunks. An unrelated incomplete graph branch does not reject an
exact local owner. Semantic blockers remain mandatory; constraints, named
materials, and convex pieces have precise unsupported statuses preserving the
parsed chain.

**Correction from stock evidence:** Seven mushroom-family compressed shapes use
raw `0xFFFFFFFF` in the serialized unknown field. Treating that opaque field as
a finite float falsely rejected valid assets. The final API retains its `u32`
bits while validating radius, scaling, and other scene-use floats.

**Validation:** Project-authored fixtures cover both rigid names, nonadjacent
blocks, distinct/null pointer targets, an unrelated incomplete branch, raw-
width traps, all strict prefixes/trailing bytes, references/types/cycles,
float/Boolean failures, independent/nested/aggregate allocation caps, and
semantic-unsupported counts. The exact four-job build and all 13 CTest targets
pass.

**Private stock cross-check:** Exact F-077 hashes and ordered Meshes1/Meshes0
sources yielded 8,135 ready post-F-086 graphs. Sole-root decoding produced
5,108 serialized-ready dominant chains, 1,844 absent root attachments, and
1,183 alternative-type results: 52 collision-object, 1,084 rigid-shape/MOPP,
and 47 MOPP-child/compressed-shape. No malformed, allocation-cap, constraint,
named-material, or convex-piece result occurred. Maximum MOPP size was 123,867
bytes; all maximum vector counts were below 2,000 and the largest per-chunk
count was 765. The run took 1.14 seconds at 735,680 KiB peak RSS. No asset bytes
or temporary harness were retained.

**Conclusion:** exact serialized ownership is implemented. Loader conversion,
triangle reconstruction, runtime filters/bodies, target/body association, world
transforms, attachment, MOPP execution, and deterministic queries remain
explicitly unsupported.

## 2026-08-17 - Exact stock-reached SSE node suffixes

**Question:** Can the seven suffix families behind every F-082 stock graph
incomplete result be decoded without inventing runtime visibility or culling?

**Evidence:** Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` gives fixed canonical-SSE layouts:
three range bytes for `BSBlastNode`/`BSDamageStage`, eight multibound bytes,
seventeen ordered-node bytes, five value-node bytes, two billboard bytes, and
six switch bytes. Only multibound culling has a subtype gate, user `>=12`.

**Implementation:** Added typed raw suffix alternatives to `NifSceneGraph`.
Every layout requires exact EOF; ordered floats must be finite and multibound
references null or in range. Unknown flag/enum values, the raw ordered Boolean
byte, and switch index remain preserved. Neither multibound reference nor
switch index contributes parentage or reachability.

**Validation:** Dedicated synthetic fixtures cover all fields, strict prefixes,
trailing bytes, non-finite floats, reference framing, and topology neutrality.
The exact four-job build passes all 13 tests. The F-085 disposable stock harness
then reported 8,135 graph-ready, zero incomplete, and zero malformed files,
clearing the previous 631 files and 1,189 reached suffix occurrences.

**Conclusion:** the seven serialized layouts and relational topology are exact.
Range/switch selection, billboarding, value/ordering behavior, multibound
culling, world transforms, attachment, and collision-scene meaning remain
explicitly unverified.

## 2026-08-17 - Aggregate relational-graph allocation hardening

**Question:** Does F-085's bounded collision payload still admit unbounded
allocation while constructing its required F-082/F-086 relational graph?

**Finding:** Yes. Each counted AV-object or node reference array had a separate
one-million-entry cap, but there was no graph-wide total. The chain decoder
constructs this graph before its own four-MiB payload budget, so several valid
large arrays could amplify memory independently.

**Implementation:** Added a conservative eight-MiB scene-graph budget covering
copied strings/types, blocks, roots, persistent graph arrays, every decoded
reference vector, incomplete-reference records, and bounded traversal scratch.
Over-budget input returns `decodedStorageLimit` before allocation; allocation
failure returns `allocationFailure` instead of escaping the result API.

**Validation:** A project-authored node with three individually under-cap
reference arrays but an over-budget aggregate now fails at the shared budget.
The focused scene-graph and collision-chain targets pass together. The standard
and pinned-LZ4 release trees had already passed 13/13 before this hardening; the
follow-up full matrices are closed by the 2026-08-20 F-088 validation with
14/14 passing in both trees.

**Conclusion:** the relational prerequisite and serialized chain now both have
aggregate memory bounds. These are defensive implementation policies, not
serialized-format or runtime-engine limits.

## 2026-08-20 - Conservative collision authoring/local inventory

**Question:** Can the offline pipeline join placed-reference membership
provenance to decoded NIF collision assets without implying native scene
readiness?

**Evidence and implementation:** Project-authored synthetic tests establish a
transactional, bounded `CollisionAuthoringInventory` join. Distinct catalog
assets are evaluated once in catalog order; local readiness requires exactly
one serialized-ready owner chain and successful CMSD-local decoding. Group 9
direct-cell candidacy is independent of local geometry and requires an empty
effective physical blocker set. NPC/ACHR, group 8, group 10, unknown groups,
missing bindings, unavailable assets, and blockers remain explicit diagnostics.

**Conclusion:** The join is a confirmed authoring/local-geometry boundary.
World transforms, attachment, MOPP/Havok conversion, runtime enable state,
scene membership, and query equivalence remain **Unknown** and are not wired.
See ADR-0021 and `docs/research/collision-authoring-inventory.md`.

## 2026-08-20 - Collision-authoring correction hardening

**Evidence:** Review of the first implementation found that the decoder was
given a full aggregate input budget before each asset and that the CLI JSON
helper copied arbitrary high bytes into strings. The corrected implementation
passes the pre-asset remaining triangle/input/retained-byte budgets at
`offline/src/CollisionAuthoringInventory.cpp:718-740`, then accounts measured
input at `:741-747`; project-authored two-ready-asset tests at
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-704` prove the second
asset fails closed at the remaining triangle, input-element, input-byte, and
retained-byte budgets. The exact JSON policy and malformed UTF-8 coverage are
at `offline/src/Json.cpp:9-88` and `offline/tests/JsonTests.cpp:17-47`.

**Evidence:** Both opt-in private manifests now share
`offline/src/PrivateOutput.cpp:18-380`: lexical and weak-canonical aliases,
existing symlink/hardlink equivalence, exclusive sibling temporary creation,
write/flush/close checks, and atomic replacement. Synthetic coverage is at
`offline/tests/PrivateOutputTests.cpp:39-160`. These are filesystem and
serializer guarantees under a caller-controlled target-directory trust
precondition, not defenses against concurrent untrusted namespace mutation.

**Conclusion:** The correction is **Confirmed** for the bounded offline
diagnostic boundary. Native collision attachment, world transforms, MOPP/
Havok behavior, and query readiness remain **Unknown**; no approximation or
scene-provider wiring was added.

## 2026-08-20 - Collision-authoring storage and exclusive-delivery hardening

**Evidence:** The inventory now measures actual retained capacities after
construction: top-level, owner, and triangle vectors use `.capacity()` and
strings use their resulting byte capacities. The storage categories and
all-or-nothing cap check are implemented at
`offline/src/CollisionAuthoringInventory.cpp:261-329` and `:948-960`, with
synthetic category assertions at
`offline/tests/CollisionAuthoringInventoryTests.cpp:507-540`. The CMSD decoder
checks the actual post-`reserve` triangle capacity before filling it at
`offline/src/NifCompressedMeshGeometry.cpp:658-669`; the residual empty-CMSD
case is at `offline/tests/CollisionAuthoringInventoryTests.cpp:706-735`.

**Evidence:** Private output temporary files are created with an exclusive
retained descriptor/handle, checked partial writes, file flush, close, and
same-directory atomic replacement. POSIX uses `O_EXCL|O_NOFOLLOW`, mode 0600,
and `fsync`; Windows uses `CREATE_NEW`, the process default/inherited DACL,
`FlushFileBuffers`, and `MOVEFILE_WRITE_THROUGH`. Under the caller-controlled
target-directory trust precondition, pre-existing candidate collisions and
symlinks are not opened. The implementation and durability/race non-claims
are documented at `offline/include/ogc/PrivateOutput.h:18-29` and implemented
at `offline/src/PrivateOutput.cpp:324-380`. Deterministic existing-file and
symlink collision tests leave colliding targets unchanged at
`offline/tests/PrivateOutputTests.cpp:93-145`; the tests do not simulate an
attacker race.

**Conclusion:** These are **Confirmed** local storage and file-delivery
properties. They do not establish filesystem directory-entry durability on a
crash, native collision attachment, transforms, MOPP/Havok behavior, or
scene/query readiness.

## 2026-08-20 - Large-reference authoring audit without native merge selection

**Question:** Can serialized RNAM occurrences be joined to final winning
REFR/direct-CELL metadata for deterministic authoring diagnostics while
refusing to select native merge winners or attach collision scenes?

**Confirmed implementation evidence:** `LargeReferenceAuditIndex` preserves one
row per occurrence in source order and groups only live resolved pairs. It
retains raw definition/block/source provenance, final direct link statuses,
placed status, physical raw/effective blockers, RNAM/XCLC and position-floor
comparisons, and independent group/state flags
(`offline/src/LargeReferenceAudit.cpp:245-560,590-1144`; API rows at
`offline/include/ogc/LargeReferenceAudit.h:171-295`). Synthetic coverage is
`offline/tests/LargeReferenceAuditTests.cpp:103-551`; parser/help/version
coverage is `offline/tests/LoadOrderScanCliTests.cpp:1-115`; bounded,
transactional numeric JSONL serialization is
`offline/include/ogc/LargeReferenceAuditJson.h:1-48` and
`offline/src/LargeReferenceAuditJson.cpp:1-172`.

**Confirmed correction coverage:** worldspace-not-live and reference-not-live
are independent facts even when both are present; serialized RNAM worldspace
must agree separately with direct and physical worldspace identities before a
unique authoring label; retained output capacities are preflighted before
reservation; simultaneous scratch-vector capacities are included in the
caller work-byte cap; and JSON serialization returns no partial document when
its 512 MiB logical-byte cap is narrowed. Allocation/length catch paths in the
serializer, audit builder, CLI parser, and bounded `ReadFile` return empty
owned errors without assigning new strings; callers use fixed fallback
messages. `ReadFile` catches bounded resize/read allocation and length
failures and reports them as CLI errors.

**Confirmed public-source evidence:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:100-112,228` (BSD-3-Clause), distinguishes full,
reverse, and filtered map declarations and CELL-attach filtering comments.
xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbLOD.pas:2386-2422,2432-2442,2730-2732` (MPL-2.0), shows a
tool-local master/override walk and moved/duplicate checks. Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84`
(GPL-3.0), records RNAM layout. These facts do not establish native merge
precedence, reverse-map ordering, moved-override choice, attach timing, or
runtime collision membership.

**Conclusion:** The bounded serialized-to-final authoring comparison is
**Confirmed** by synthetic tests. Native merge winner selection,
parent-worldspace inheritance, enable-state evaluation, neighborhood behavior,
collision-body creation, and scene/query readiness remain **Unknown** and are
not wired. See ADR-0022 and `docs/research/large-reference-audit.md`.
## 2026-08-20 - Project-normalized NIF owner-space diagnostic

**Confirmed:** `NifCollisionAssetCatalog` retains a bounded exact AV
root-to-owner path (block, parent, serialized transform) reconstructed from
validated scene-graph parent indices. `AttachNifCollisionOwnerSpace` applies
the explicitly project-normalized row-major parent*local convention with
binary64 intermediates and final finite binary32 conversion, preserves ordered
keys/AABBs, and rejects non-finite, range-overflow, and post-conversion
degenerate output. The owner-attachment index evaluates each catalog asset
once over the existing local inventory and retains actual vector/string/digest
capacities. Synthetic evidence is at
`offline/src/NifCollisionAssetCatalog.cpp:157-762`,
`offline/src/NifCollisionOwnerAttachment.cpp:1-746`,
`offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

**Confirmed serialized evidence:** Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` documents serialized transform
order/local-to-parent semantics at `include/Objects.hpp:33-50` and
`src/Objects.cpp:43-67`, row-major matrix operations at
`include/Object3d.hpp:488-563`, point application at `:1093-1098`, and
composition application order at `:1121-1124` and
`src/Object3d.cpp:323-328`.

**Inference:** parent*local graph aggregation follows those serialized local
semantics. The binary64 policy is project-normalized and not a claim that
Nifly/CommonLib float arithmetic or runtime collision application is
numerically equivalent.

**Unknown:** native owner/root collision transform use, rigid-body/MOPP/Havok
behavior, body association, world/CELL/scene membership, and query readiness.
The private manifest is opt-in; public schema-2 output and compiler/CGID
behavior remain unchanged.

## 2026-08-20 - Normalized REFR collision placement diagnostic

**Confirmed project evidence:** `PlaceNifCollisionReference` consumes the
existing `PhysicalReferenceRow` raw DATA/XSCL bits and normalized owner-space
attachment, applies the explicitly project-owned active right-handed
`Rz * Ry * Rx` convention with binary64 intermediates, validates final finite
binary32 coordinates, recomputes exact AABBs, preserves triangle keys/order,
and emits a canonical digest. `BuildNifCollisionReferencePlacementIndex`
joins CELL/reference/base/asset identity, checks an opt-in exact raw DATA/XSCL
provenance snapshot aligned to each reference, preserves raw/effective
physical and NIF semantic blockers, and
retains summaries only. Evidence is at
`offline/src/NifCollisionReferencePlacement.cpp` and
`offline/tests/NifCollisionReferencePlacementTests.cpp`.

**Confirmed serialized evidence:** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/PlacedObject.xml:3-80` and
`Common Subrecords/Placement.xml:3-7`, provides the serialized DATA/XSCL
layout; xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbInterface.pas:8104-8112,8145-8152`,
`Core/wbDefinitionsCommon.pas:6501-6515` and
`Core/wbDefinitionsTES5.pas:4193-4225` (rotation/CELL schema), plus
`Core/wbInterface.pas:300,5339-5348` (4096-unit/floor position-to-grid
mapping), provides the pinned angle-display and authoring-cell facts.
The existing Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce` remains
limited to NIF owner-space algebra.

**Inference:** radians are retained as serialized/project inputs, and
`Rz * Ry * Rx` is a deterministic project convention. **Unknown:** native
Euler order/handedness, REFR-to-body and world/CELL attachment, RNAM merge,
enable/parent semantics, rigid/MOPP/CMSD transforms, body identity,
filters/materials, scene/query readiness, and native numeric equivalence.
See ADR-0024 and `docs/research/nif-collision-reference-placement.md`.
