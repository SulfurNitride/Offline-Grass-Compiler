# Change log

All material project changes are recorded here. This is a research history, not
yet a release-version changelog.

## 2026-08-25 - SetRotation helper static ABI promotion audit

- The initial audit's private-evidence inventory was corrected by inspecting
  the three existing ignored in-process code-window logs. The first 151 helper
  bytes hash to
  `09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`; the
  139-byte implementation at target-window `+0x20` hashes to
  `6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` in all
  available records.
- Complete bounded decoding confirms 40 helper instructions and 37
  implementation instructions, the direct call at `0xBE65FE`, post-call
  boundary `0xBE6603`, and path-local workspace/source/result-column roles.
  This materially strengthens static evidence without claiming a generalized
  ABI or arithmetic provider.
- Three RIP-relative helper constants resolve to `0x193B300`, `0x193AF40`,
  and `0x193B310`, but no authenticated data windows for them are present.
  MXCSR/FTZ/DAZ/rounding/exception preconditions and external entry ownership
  therefore remain Unknown. No helper arithmetic or production/provider/CGID
  wiring was added; the exact blocker and next private evidence are recorded
  in F-183 and the corrected experiment/ADR-0048.

## 2026-08-25 - In-memory collision logical-CGID assembly preflight

- Added the opt-in --collision-cgid-assembly-preflight bridge, subordinate
  to explicit collision ray placement and incompatible with generation or
  publication. It reconstructs one ready cell's collision-aware placement,
  binds it to the planned counters, and reuses the production geometry,
  logical assembler, encoder, strict decoder, measurement, and byte-exact
  round-trip paths entirely in memory.
- The project-owned fixture now proves deterministic one-type/three-patch
  output with 125 accepted instances, 4,148 measured/encoded bytes, and
  encoded-byte SHA-256
  8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
  Empty-cell output remains explicitly unverified for native publication.
- No .cgid, private manifest, output directory, or staging artifact is
  created. Ready evidence remains project-normalized and diagnostic only;
  collision-modified CGID publication remains prohibited.
- Geometry catalog requests in assembly mode are limited to cells with a
  ready collision-ray result. A semantic blocked/not-run cell therefore
  cannot turn a missing grass mesh into an unrelated operational failure;
  the project-owned integration fixture covers this boundary.

## 2026-08-25 - Collision-ray placement preflight bridge

- Added the opt-in `--collision-ray-placement-preflight` mode. It requires
  explicit finite `--collision-ray-depth`, `--collision-ray-height`, and
  nonzero `--collision-layer-mask` values and remains subordinate to
  `--collision-scene-preflight`; generation, publication, and cache output are
  still refused.
- Ready cells now run the existing `CompileBaseLandCell` candidate flow with a
  bounded `NgioCollisionSceneQuery` over the exact owned normalized provider,
  while retaining the terrain-only baseline. Events report separate tested
  candidates, scene queries, accepted-unchanged queries, accepted instances,
  rejected/relocated/unsupported/error counts, and the accepted-instance delta.
- The project-owned scanned-plugin/NIF fixture demonstrates a deterministic
  collision effect (256 baseline instances versus 125 ray-aware instances,
  131 rejected) through the real CLI event stream. This is only
  `project-normalized-legacy-ray-placement`, always
  `native_scene_complete=false`, and never authorizes collision-filtered CGIDs.
- Per-cell and summary events include the terrain-only baseline accepted count
  and signed accepted-instance delta over ready cells; operational scene and
  reference statuses are classified before semantic blocking.

## 2026-08-25 - Owned normalized collision provider bridge

- The real `--collision-scene-preflight` cell path now builds one move-only,
  all-or-nothing owned cell snapshot containing the bounded transformed
  `NifCollisionCellSceneResult` and a `NormalizedCollisionSceneProvider`
  built from that exact scene. The compatibility counter API shares this
  construction path, so it cannot diverge from provider assembly.
- Added const-only identity/counter/provider accessors, moved-from refusal,
  exact one-scene/body/triangle consistency checks, and deterministic provider
  readiness/scene/workspace evidence to per-cell and summary events.
- Project-owned tests now execute a real snapshot/provider ray query against a
  scanned synthetic plugin and in-memory NIF, repeat it deterministically,
  cover a known empty scene, and retain `native_scene_complete=false`. This
  remains `project-normalized-direct-slice-provider` diagnostic evidence only;
  no native membership, query equivalence, or collision-filtered CGID claim is
  made.

## 2026-08-24 - Current-schema Fixture A fail-closed live checkpoint and artifact gate

- The bounded attempt sequence is exact: `live01` was an actual stale-schema
  live launch rejected by current validation; `live02` and `live03` were
  prelaunch failures with no live runtime evidence (their exact causes are not
  retained in durable artifacts); `live04` was the only current-schema live
  launch and refused `refused-empty-argument` / `suffix-empty`. Thus there were
  two actual launches, two prelaunch failures, zero Fixture B attempts, and no
  release ACK, graph read, or process-memory read.
- The current-schema Fixture A attempt reached a validator-accepted schema-3
  admission with `main-module-selected-proton-mapped-image-attested`, exact
  selected-Proton profile binding, `native_mapped_image_status=0x00000000`, and
  the expected eight-plugin/three-cell Fixture A contract.
- The bounded root rendezvous and trigger identity were accepted, but the
  ownership census refused `refused-empty-argument` with a bounded
  `suffix-empty` shape. No release ACK, graph read, process-memory read, or
  Fixture B attempt was made; WRLD/RNAM merge behavior remains Unknown.
- Repaired the isolated runner to canonicalize its project root, default to
  the reviewed Windows Release schema-3 DLL SHA-256
  `b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c`, and
  authenticate it with a held `O_NOFOLLOW` descriptor and bounded streaming
  hash before scope, capture, or runtime setup. An override requires an
  explicit reviewed lowercase SHA-256. Marker checks remain compatibility /
  stale-build diagnostics only; later staged-copy/native validations and the
  documented pathname-to-exec TOCTOU residual remain mandatory. The earlier
  stale-binary capture is retained as a diagnosed pre-repair failure, not
  current evidence.
- The reviewed digest remains authoritative through source rechecks, staged
  overlay hashing only; the override variable is forwarded solely for the
  runner's repeated host attestation and is not consumed by native code. The
  staged overlay is rechecked immediately before each bounded Proton-use
  boundary and actual gamescope launch. A source replacement during or after
  the copy is refused before Proton/Skyrim launch; this is not an atomic or
  immutable copy claim, and the final pathname-to-exec/concurrent-write
  residuals remain.

## 2026-08-24 - Collision preflight snapshot/outcome and CLI integration repair

- Replaced independently mutable collision inputs with an opaque movable
  `ScannedPluginSnapshot` that owns the plugin bytes, scanned index, decoded
  header, and private digest. The successful factory is the only production
  join point; failed scan/header decode yields no snapshot.
- Collision preflight now accepts only ordered snapshot references and derives
  headers, resolver, and winners internally. Same-length payload replacement
  cannot alter an existing snapshot, and snapshot pointer ordering is the only
  load-order input.
- Emit ordered `asset-source` events when either generation or collision
  preflight consumes sources. Distinguish semantic non-readiness from
  operational failure: the latter emits a failed outcome, omits completion,
  and exits nonzero.
- Added a project-owned nonempty grouped-plugin/NIF fixture and an actual
  `offline_compile_plan` CTest driver. It proves a ready normalized slice,
  deterministic repeated event output, no publication, and a bounded
  4097-reference resource-limit failure path.

## 2026-08-24 - Compile-plan collision-scene preflight bridge

- Added `offline_compile_plan --collision-scene-preflight`, which requires
  explicit asset sources, implies base-LAND planning, rejects CGID generation
  and publication-only flags, and writes no cache or private manifest.
- Added a reusable bounded preflight core that binds the compile plan's exact
  winning load-order snapshot to the existing physical-reference, asset
  catalog, authoring, owner-attachment, and one-cell direct-slice builders.
- Added deterministic per-cell and aggregate collision diagnostics. Ready
  results are labeled `project-normalized-direct-slice` and always retain
  `native_scene_complete=false`; unresolved blockers and unavailable/resource
  statuses remain visible.
- Added parser and synthetic empty/mismatched-snapshot coverage. No Skyrim,
  game, private asset, or runtime execution was used.
- This 2026-08-24 counter-only checkpoint is superseded/extended by the
  current 2026-08-25 F-179 owned normalized-provider bridge documented above.

## 2026-08-24 - Static mapped-image/profile gate race hardening

- Added a complete final native hash/path/identity/size revalidation after the
  mapped-image comparison; `FILE_SHARE_WRITE` remains for selected-Proton
  compatibility and the residual concurrent-write window is documented.
- Added the descriptor-held selected-Proton profile wrapper with bounded
  `O_NOFOLLOW` hashing, namespace rechecks, five-input retention through exec,
  explicit PEP-446 inheritable descriptors, immediate pre-use verification,
  and explicit path-to-exec TOCTOU limits.
- Cross-bound selected-Proton profile environment fields in root-trigger
  metadata and added adversarial profile, mutation, size, symlink, digest, and
  namespace-replacement tests.
- Pinned Microsoft API/PE evidence to immutable MicrosoftDocs commits and
  labeled the former schema-2 path-only contract historical/superseded.

## 2026-08-24 - Static selected-Proton schema-3 mapped-image contract

- Added the developer-only schema-3 mapped-image identity relation and exact
  profile/status cross-binding through native admission, refusal, rendezvous,
  release ACK, root-trigger, runner extraction, and census validators.
- Added the native `MEM_IMAGE`/mapped-filename/`SEC_IMAGE` plus dynamically
  resolved `NtAreMappedFilesTheSame` gate and exact five-file selected-Proton
  prelaunch hash gate. This was static/build-only; no live runtime was run.
- Added ADR-0065, the schema-3 experiment, adversarial profile/status/schema
  tests, and documented that the pre-existing private artifact predates this
  hardening while its exact mapping observations/hashes remain bounded.

## 2026-08-24 - Post-run mapped-image diagnostic hardening

- Hardened the independent artifact validator to hold the primary JSON and
  exact sibling SHA-256 sidecar together, enforce canonical non-symlink 0600
  regular files, exact lowercase one-line framing, cross-pair identity/size/
  mode rechecks, and observation-size binding to Fixture A/B.
- Removed global `/proc/*/cmdline` inspection from the dedicated runner. Its
  transient service/cgroup is the ownership boundary; unrelated process argv
  and private state are not inspected.
- Outer input handling now rejects raw symlink/noncanonical Proton and PE
  arguments before private run creation. Cleanup publishes `removed` only
  after exact fresh-root deletion succeeds; failed deletion publishes a
  truthful retained state and fails closed.
- Added adversarial sidecar, input-containment, cleanup-failure, CNG property,
  and transactional image-open contract coverage. The one existing live
  artifact predates this hardening; its exact mapping observations and hashes
  remain bounded evidence, but no final-run containment claim is retroactively
  extended.
- Reconciled the current Windows validation registration: 11 CTests per tree
  (six Python contract tests and five native PE launcher-level tests). The
  mapped-image Python test passes 1/1 in Debug and Release; full cross-built
  CTest on Linux passes the six Python tests but cannot execute the five PE
  launchers (`Exec format error`). This is not a product regression or a PE
  runtime result under Windows/Wine.

## 2026-08-24 - Synthetic mapped-image identity capability experiment

- Added two deterministic, project-owned Windows PE fixtures and a bounded
  child handshake that retains Fixture A's `SEC_IMAGE` view, replaces the
  same-directory pathname with byte-distinct Fixture B, and records current
  file/hash/marker, `MEM_IMAGE`, mapped-filename path evidence, and exact
  dynamically resolved `NtAreMappedFilesTheSame` return statuses.
- Added a strict private `MappedImageIdentity.json` schema-1 validator and an
  owner-only Proton runner. The runner hashes the exact selected Proton
  script, wineserver, loader, and ntdll inputs; uses a fresh prefix and tagged
  systemd service; bounds the handshake/output/deadline; and proves cleanup.
- The one authorized Skyrim-free selected-Proton run confirmed
  `module==retained-A` (`0x00000000`) and both negative controls as
  `0xc00000d4` (`STATUS_NOT_SAME_DEVICE`). This is a selected-Proton
  diagnostic only; it does not promote a native-Windows relation, full content
  equality, file-object identity, PID equivalence, or any Skyrim capability.
- No Skyrim, game, modlist, Gamescope, release/ACK, process-memory, or graph
  input was used. Private runtime state was removed after the artifact was
  revalidated; the ignored artifact and sidecar remain for evidence.

## 2026-08-24 - Native main-module path/content attestation

- Added the fail-closed native prerequisite for the current file at the
  reported Windows main-module path: bounded final DOS-path normalization and
  comparison to the runner's exact staged `Z:` path, positive exact size,
  Windows CNG streaming SHA-256, and held-handle file identity/size/path
  rechecks. Basename-only identity is no longer accepted. The already loaded
  image's backing identity/content remains **Unknown** if the pathname is
  replaced after load.
- Added runner-only expected module path/size environment inputs derived from
  independently path/stat/hash-rechecked staged-overlay expectations. The path
  is never serialized into diagnostic JSON or logs; the runner does not hold
  that executable for the native process.
- Versioned current admission, refusal, root-rendezvous, release-ACK, and
  root-trigger contracts to schema 2. Successful records carry only the exact
  native relation enum and bounded module size; Linux image mapping and
  Windows/Linux PID provenance remain explicitly unestablished. Historical
  schema-1 artifacts remain non-current.
- Added strict validator/cross-binding coverage and documented Wine final-path
  behavior as Unknown pending a controlled diagnostic. No Skyrim/Proton/Wine/
  Gamescope or Fixture A/B run was performed for this milestone.
- Installation-time native attestation failures now emit the same strict
  schema-2 refusal event before listener registration can reach any root hold.
- Repair review narrowed the success enum to
  `main-module-reported-path-current-file-attested`: loaded-image backing
  identity/content is **Unknown**, and runner expectations are only
  independently path/stat/hash-rechecked (the runner holds no overlay handle).
  Admission/refusal JSON parsing now rejects duplicate keys recursively, with
  adversarial coverage and a pinned, narrow Wine source citation.

## 2026-08-24 - Diagnostic root-trigger identity binding (historical schema-1 artifact)

- Added versioned, private `RootTriggerIdentity.json` plus a descriptor-attested
  SHA-256 sidecar. It is emitted only when the strict cmdline parser refuses
  the particular held-cgroup member whose full native root range is present in
  two identical maps reads, with complete member UID/starttime and cgroup
  revalidation before and after metadata reads.
- The artifact records only the trigger ordinal/PID/starttime/UID, bounded root
  mapping identity, structural cmdline enums, comm/cwd/environment relation
  enums, and explicit `native_module_relation=not-established` /
  `executable_provenance=not-established` labels. Its environment relation is
  only `expected-fields` for the allowlisted nonce/case/worldspace/hash/release
  values; unrelated keys are not serialized. It contains no argv, environment,
  raw paths, memory, or module provenance and cannot create a
  root rendezvous, release, or ACK.
- Added strict synthetic/adversarial coverage and runner validation through
  the held prefix descriptor. The root-trigger validator independently holds,
  validates, cross-binds, and final-rechecks both the trigger and historical
  cmdline-shape artifacts plus both sidecars as one descriptor-relative pair.
  This is a static milestone; no Skyrim, Proton, Wine, Gamescope, Fixture A,
  or Fixture B process was launched.

## 2026-08-24 - Documentation consistency correction

- Marked pre-artifact Fixture A passages as historical/superseded after the
  completed structural refusal diagnostic. Current unknowns now point to the
  static trusted structural launch-identity/provenance prerequisite; no live
  retry or Fixture B authorization changed.

## 2026-08-24 - One controlled Fixture A cmdline-shape refusal diagnostic

- After the static/build/CTest gates, ran exactly one new direct-child Fixture A
  through the current runner: capture
  `captures/private/evidence-cmdline-shape-a-20260824T230000Z`, runtime
  `runtime/private/large-ref-merge-20260824T224613Z-1735668`, unit
  `ogc-large-ref-merge-20260824T224613Z-1735660-21274.service`.
- The runner returned status 3 after validating
  `RootCmdlineShapeRefusal.json` (9,848 bytes, mode `0600`, SHA-256
  `9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`). The
  artifact is schema 1, `refused-empty-argument`, diagnostic-only, bound to
  Fixture A/worldspace `05000800`, cgroup device/inode `30/168790`, and 18
  canonical members. Eleven members carried bounded empty-index sets, each a
  contiguous suffix; seven had none. All argv0 relations were `other` (none
  `exact-staged-path`); no argv text, paths, argument
  hashes, environment, comm/cwd, release, or ACK data was serialized.
- No `RootRendezvous.json`, `RootReleaseAck.json`, or `root-release-*` file was
  created. The native event remained held, the runtime root was retained for
  diagnostics, the transient unit/cgroup disappeared, and no matching
  Wine/Proton/Skyrim/Gamescope process survived. Fixture B was not run.

## 2026-08-24 - Diagnostic-only cmdline-shape refusal artifact

- Added the descriptor-attested, private `RootCmdlineShapeRefusal.json`
  artifact for the existing strict empty-argument census refusal. It records
  only canonical member ordinal/private PID-starttime-UID identity, bounded
  total cmdline bytes, argument count, sorted empty indices, and an enum for
  the staged `argv[0]` relation. It contains no argv bytes/text, per-argument
  lengths, argument hashes, environment, comm/cwd, or paths.
- Revalidated held cgroup identity/membership and every member identity around
  bounded proc reads; malformed, oversized, unterminated, invalid-UTF-8, race,
  UID, starttime, and membership inputs fail closed. The artifact is exclusive,
  regular mode `0600`, fsynced, read back, reopened, re-stat'ed, and sidecar
  hashed. Write/deadline/readback failures may retain incomplete private output,
  but the validator rejects it; no pathname rollback is attempted. It is
  diagnostic-only and never promotes root rendezvous, release, or ACK.
- Added synthetic structural/refusal/serialization and runner-validator tests.
  The completed post-gate Fixture A diagnostic is recorded above; no further
  live retry or Fixture B run is authorized.

## 2026-08-24 - Final bounded Proton probe and controlled Fixture A result (historical pre-cmdline-shape artifact)

- Executed exactly one fresh post-repair harmless probe through the existing
  authenticated transient service: `Proton run cmd.exe /c exit` only. Capture
  `captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
  runtime `runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`
  are ignored, mode `0700`; the descriptor-attested
  `PrefixInitialization.json` is mode `0600`, SHA-256
  `1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116`, and
  records `outcome=success`, `helper_status=0`, `timed_out=false`, and
  `identity=verified`. The fresh prefix and normal Wine hives remained within
  the fresh runtime root. Unit
  `ogc-large-ref-merge-20260824T221053Z-1708499-20247.service` ended
  `LoadState=not-found,ActiveState=inactive,SubState=dead`; its cgroup was
  absent and the matching process inventory was empty.
- After that successful gate, executed exactly one controlled Fixture A run
  with capture `captures/private/evidence-controlled-a-20260824T221053Z`.
  The admission artifact was accepted by the current validator as the
  expected blocked `map-stability-unproven` event, and the strict native root
  event was preserved. The Linux census failed closed with
  `proc cmdline contains an empty argument`; no `RootRendezvous.json`,
  `RootReleaseAck.json`, or nonce-bound release was published, so Fixture A
  was not accepted and Fixture B was not started. Unit
  `ogc-large-ref-merge-20260824T221457Z-1710492-5010.service` ended
  `LoadState=not-found,ActiveState=inactive,SubState=dead`; no matching Wine,
  Proton, Skyrim, or Gamescope process survived. This is developer-oracle
  evidence only and does not add a Wine/Proton/Skyrim dependency to the
  offline compiler.
- Added deterministic synthetic coverage for the exact bounded A refusal
  shape: a command line containing an empty argument (consecutive NULs) is
  still rejected by the census parser. No acceptance weakening or live retry
  was made; whether the runtime-generated shape is expected remains
  **Unknown**.

## 2026-08-24 - Bounded Proton-prefix initialization diagnostics (historical pre-final-repair checkpoint)

- Added a descriptor-attested, exclusive `PrefixInitialization.json` artifact
  for the isolated prefix bootstrap. It records the exact bounded helper exit
  status, timeout, identity outcome, and capped stdout/stderr (or an explicit
  oversized-output refusal) without recording an environment dump.
- Reworked tagged-helper capture to use bounded output pipes. The cap is no
  longer imposed with `ulimit`, so Proton's registry/prefix files are not
  subject to the diagnostic stream limit. The tracked wrapper is `exec`'d so
  its inherited scoped prefix identity can be checked by the existing scanner.
- Added the harmless authenticated `run-prefix-initialization-probe-isolated.sh`
  harness. It runs only `Proton run cmd.exe /c exit`, preserves private
  diagnostics, and uses the existing exact-prefix cleanup/no-survivor proof.
- The first three probes in this historical pre-final-repair checkpoint were
  bounded and private. The first exposed a diagnostic implementation defect
  (`ulimit -f` caused Proton `OSError: [Errno 27] File too large`); that unsafe
  approach was removed. The next two created complete prefixes but still
  refused on tracked-helper identity before the final `exec` repair could be
  live-proven; all three transient units were collected and no Wine survivor
  remained. At that historical checkpoint, stable post-repair live bootstrap
  remained **Unknown**. It is superseded by the successful final-repair probe
  recorded above, without removing this earlier evidence.
- Here, “no registry setup” means the runner-installed Skyrim installed-path /
  `reg.exe` stage did not run. Proton prefix initialization did create its
  normal Wine registry hives (`system.reg`, `user.reg`, and `userdef.reg`) in
  the corrected attempts.

## 2026-08-24 - Bounded Fixture A/B root-owner census and release acknowledgement

- Added a distinct nonce-bound `large-ref-root-rendezvous` event after the
  unchanged schema-1 admission event and complete `BGSLargeRefData` `0x90`
  readability check. The event publishes only fixed-width root/VirtualQuery
  identity and explicitly does not claim Windows/Linux PID equivalence.
- Added the descriptor-attested, bounded Linux census in
  `tools/large_ref_root_census.py`. It inventories the held cgroup, re-attests
  UID/starttime/membership/mappings, and requires one readable root mapping plus
  nonce-correlated `cmdline`/`comm`/`cwd`/environment metadata under the
  trusted cgroup. This metadata is self-reported correlation, not executable
  authentication. The staged image hash/device/inode is retained as a
  separate input fact; live Wine maps did not expose that image mapping, so
  artifacts say `staged_image_mapping=not-observed` and
  `executable_provenance=not-established`. It writes only private `0600`
  artifacts.
- Added a strict native `large-ref-root-release-ack` event. Census success
  creates the nonce-bound release only before its monotonic deadline; the
  runner accepts the operation only after the native ACK repeats the root,
  case, hashes, and bounded-hold marker. Deadline checks cover hashing,
  member/proc reads, artifacts, and release with a conservative 18-second
  runner window under the native 45-second hold.
- Renamed the accepted census status to `correlated-match`; executable
  provenance remains explicitly `not-established`. Mirrored the native
  six-base readable `VirtualQuery` protection allow-list in Python and added
  execute-only/no-access/guard/unknown-modifier refusal tests.
- Integrated nonce generation, event polling, census acceptance, nonce-bound
  release, and existing cleanup into the isolated large-reference runner.
  Added a bounded log-append retry and fixture-only launch-settle interval;
  membership changes during census remain refusal. Synthetic adversarial
  coverage includes procfs pseudo-size, launch-correlation races/forgeries,
  malformed data, duplicates, permissions, and release handling. Offline
  core/CLI paths remain independent of Wine/Proton/Skyrim.
- Controlled A attempts were recorded as diagnostics only: initial/rerun/
  rerun2 rejected malformed rendezvous JSON (fixed native quote); fixed/final2
  rejected disappearing helper maps; final3/final4 rejected helper map
  deletion races; final5 rejected valid `(deleted)` helper paths; final6
  timed out with no candidate; final7-final10 showed the root-bearing member
  had no staged-image map; final11 hit prefix registry setup failure; final12
  hit bounded cleanup timeout. The lead1 prefix-setup failure is the third
  consecutive post-repair lifecycle failure and had no artifacts or Skyrim
  launch; systemd bounded the stop, collected the unit, and left no survivor.
  The first post-repair run,
  `captures/private/evidence-a-root-rendezvous-20260824`, exited before
  registry/Skyrim logs and reproduced the same bounded `winedevice.exe`
  stop-timeout; its transient unit was then SIGABRT/SIGKILL collected with no
  survivor. A subsequent lead-controlled run at
  `captures/private/evidence-a-root-rendezvous-20260824-lead1` exited before
  registry/Skyrim/capture artifacts; runtime root
  `runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
  `ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` ended with one
  bounded SIGABRT/SIGKILL `winedevice.exe`, an absent/empty unit, and no
  survivor. Alongside final12 and the earlier post-repair A attempt, this is
  the third consecutive post-repair setup/lifecycle failure. No A/B ownership
  evidence was claimed and B was not started. Further live retries are
  stopped; prefix initialization/cleanup diagnosis precedes one A only.

## 2026-08-24 - Dynamic synthetic BGSLargeRefData graph snapshot transport

- Closed the final graph-harness review boundary: the actual
  `graph-harness.json` name is now forbidden before launch, publication is
  mandatory and exclusive after cleanup, and the report is re-opened,
  re-stated, re-hashed, and validated for operation identity, nested
  result/recovery/accepted evidence, exact unit states, and cleanup errors.
- Added direct mocked coverage that invokes production
  `graph_recovery_main_from_env()` across forged/missing/replaced lease,
  work/cgroup/target identity, malformed pre-thaw, cgroup-write/post-thaw,
  existing receipt, thaw, and already-thawed paths. The pre-frozen harness
  setup now waits for cgroup.events to report the exact frozen state.
- Fresh final17 harmless roots supersede final12/final13/final14/final15/final16 as current evidence;
  focused validation is 41/41 and full discovery is 260 collected (259
  passed, one opt-in skip).
- Reworked schema-2 graph capture to publish only authenticated fixture
  identity and root metadata. While frozen, the helper reads root `0x90`
  first, derives and validates all three headers and their common sentinel,
  then follows entry pointers and count-prefixed FormID-array pointers. No
  child section address/size/hash manifest is accepted or needed; every read
  remains bounded and identity/freeze state is revalidated around it.
- Enforced the section-count cap before each dynamic remote read, with focused
  coverage proving an over-cap graph cannot trigger the next pointer read.
- Added the exclusive private no-follow `graph-snapshot.bin` raw image. Its
  exact concatenated bytes, device/inode/size/SHA-256, section offsets and
  remote addresses are bound by the artifact/result. Acceptance reopens and
  re-stats the raw file, verifies every descriptor/hash/range, reconstructs
  sections, re-decodes the graph, and re-runs the existing semantic validator.
- Added `scripts/rnam-graph-thaw-recovery.py` for graph-only manager recovery;
  schema-1 `scripts/rnam-freeze-thaw-recovery.py` is restored byte-for-byte to
  commit `457ce46` (SHA-256
  `fd2bb0cfe9c13a15d67d38ff9e92de259aa624b9854deef071536c204e219cea`).
- **Confirmed** evidence is limited to the project-owned synthetic fixture,
  pinned CommonLib layout, bounded decoder, raw replay, and same-UID
  freeze/recovery lifecycle. Order-A/B content-only canonical SHA-256 is
  `7cfd34296e0857cb62875abc88267c5692c7ea9e71d09668872d0e5eea8de82a`, while
  raw iterator hashes differ. Live Skyrim/Wine traversal, merge/filter/
  attachment semantics, map stability, collision, CGID, and production
  acceptance remain **Unknown**. No production C++ map gate changed.

## 2026-08-24 - Confirmed harmless RNAM freeze/read/thaw transport

- Repaired the harmless transport after review: all freezer mutations now use
  descriptor-relative writes to the authenticated cgroup object, with no
  `systemctl freeze/thaw`; a durable descriptor-attested lease is fsynced
  before the first `cgroup.freeze=1` write and authorizes only restoration of
  baseline state 0 for that nonce/target/reader operation.
- Added component-by-component no-follow private work-directory handling,
  strict lease/result/recovery framing, bounded immutable-by-copy snapshot
  acceptance, target revalidation immediately before `process_vm_readv`, safe
  replacement-preserving output errors, and structured cleanup failures.
  `ExecStopPost` recovery reopens and reattests the cgroup and reports its
  actual recovery artifact; it refuses without the exact lease and never
  thaws a pre-existing freeze.
- **Confirmed by fresh harmless evidence** on Fedora user systemd
  `259.8-1.fc44` and kernel `7.2.0-ogc4.1.fc44.x86_64`: the decisive success
  root `captures/private/rnam-freeze-final4-success-65U6Dh` froze target
  unit `ogc-rnam-freeze-target-20260824T165625Z-419738.service`, PID
  `1419744`/starttime `17183999`, cgroup device/inode `30/97978`, observed
  `freeze=1,frozen=1,populated=1`, copied exactly 49 bytes with SHA-256
  `3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`,
  snapshot device/inode/size `54/49946360/49`, then observed thaw `0/0/1`
  and target resume. The declared-failure root
  `captures/private/rnam-freeze-final4-declared-failure-TipTPI` proved
  helper `finally` thaw; forced SIGKILL root
  `captures/private/rnam-freeze-final4-forced-kill-rRhF5R` proved actual
  manager recovery (`lease_retained=true`, lease device/inode `54/49946377`,
  recovery thaw `0/0/1`); pre-frozen root
  `captures/private/rnam-freeze-final4-pre-frozen-cHNY17` proved refusal
  with no lease and preserved freeze until harness cleanup. Each root also
  contains the exclusive, re-attested `harness.json` cleanup report.
- All four decisive final4 roots report both exact units collected as
  `LoadState=not-found,ActiveState=inactive,SubState=dead` with empty member
  lists. Earlier `final-*`, pre-correction `final2`, and
  `rnam-freeze-repaired-*` roots, plus the relative-path setup attempts, are
  retained ignored historical/superseded/debug evidence, not proof of this
  final source identity. The lease is intentionally retained as an immutable
  operation record; the exclusive `recovery.json` is the authenticated
  one-shot tombstone, so no stat-then-unlink claim is made.
- Focused validation is 22/22; full Python discovery is 241 collected (240
  passed, one opt-in skip), including adversarial cgroup identity, membership,
  recovery-FD, and pre/post-thaw state regressions.
- No Skyrim/Proton/Wine/Gamescope process, profile, modlist, game address, or
  live `BSTHashMap` was accessed. Applicability to Skyrim and
  `BGSLargeRefData` remains **Inference/Unknown**; this transport is a
  synchronization prerequisite only.

## 2026-08-24 - Confirmed base-master-aware Fixture A/B admission

- Executed exactly one approved Fixture A command and, only after its exact
  success, exactly one approved Fixture B command. Both exited 0 with one
  validator-accepted blocked `large-ref-merge-admission` event and successful
  cleanup/retained-root finalization.
- Fixture A Confirmed the eight full-plugin order
  `Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`,
  `Dragonborn.esm`, `MergeMaster.esm`, `MergeSiblingA.esp`,
  `MergeSiblingB.esp`, WRLD `05000800`, and cells `06000A08`, `07000A09`,
  `07000A0A` at the contracted coordinates. Fixture B Confirmed the same base
  with reversed siblings and cells `07000A08`, `06000A09`, `06000A0A`.
- Both events were `status=blocked` / `reason=map-stability-unproven`, with
  zero light plugins admitted by the native runtime gate and no map, ready, or
  forbidden event. Live RNAM/map traversal, merge/attachment, collision,
  CGID, generation, accuracy, and throughput remain unproven.
- The reviewed implementation/runtime package used for both captures is pinned
  to commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
  base-master aware`).

## 2026-08-24 - Fixture A/B case-binding hardening

- Made the isolated runner's fixture manifest attestation exact and case-bound:
  requested A requires `fixture-order-a` and its canonical eight-plugin runtime
  order, while requested B requires the reversed `fixture-order-b` order. The
  attestation also checks runtime indices, local/runtime WRLD IDs, sibling
  flag, and synthetic plugin entries before launch; `target_input_sha256`
  remains the hash of the attested manifest.
- Added native case-to-WRLD binding at both installation and `RunCapture`
  environment gates. `stock-solitude` accepts only `00037EDF`; both fixture
  cases accept only `05000800`, and crossed pairs refuse before admission-plan
  construction or listener registration.
- Added behavioral A/B-swapped manifest regressions and crossed stock/fixture
  WRLD source/validator coverage. No Skyrim launch or live Fixture A/B run was
  performed.

## 2026-08-24 - Fixture A load-order refusal

- Executed exactly one separately approved Fixture A command. It exited 3
  after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB peak) with one
  validator-accepted `large-ref-merge-refusal` record for
  `fixture-order-a`, WRLD `02000800`, reason
  `full-plugin-count-mismatch`, expected 5 full plugins, observed 8.
- No admission, map, ready, or forbidden event was accepted. The ignored
  capture remains preserved. Its transient unit
  `ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is collected
  with an empty cgroup, and retained root
  `runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact
  (device 54/inode 49929013). No project-owned runtime process survived.
- At this historical pre-live refusal checkpoint, Fixture B was not run. This
  identified only a fixture load-order/plugin-count boundary; CELL/RNAM/map,
  merge, attachment, generation, and throughput remained unproven. The next
  step was a separately reviewed load-order diagnosis, later superseded for
  bounded admission identity by the confirmed A/B evidence above.

## 2026-08-24 - Base-master-aware Fixture A/B contract repair

- Repaired the synthetic Fixture A/B contract to retain all five canonical
  full masters followed by `MergeMaster.esm` and the ordered sibling pair,
  for eight full plugins and zero light plugins. Stock behavior remains the
  unchanged five-master contract.
- Updated the generator manifest, runtime admission plan, admission/refusal
  validators, production parser fixture, isolated runner allowlists, and
  pre-launch `Plugins.txt` readback. Fixture WRLD runtime ID is now
  `05000800`; expected CELL IDs are A: `06000A08`, `07000A09`, `07000A0A`
  and B: `07000A08`, `06000A09`, `06000A0A`.
- The prior Fixture A refusal is **Confirmed** evidence only. The repaired
  eight-plugin order, zero-light runtime load, WRLD, and CELL IDs are
  **Inference/Hypothesis** pending a separately authorized live admission;
  no Skyrim launch was performed in this checkpoint.
- Synthetic validation passed: focused Python 49/49; full discovery 217
  collected (216 passed, one opt-in skip); offline Release, pinned-LZ4
  Release, and Debug CTest 30/30 each; production parser A/B; shell syntax,
  compileall, and diff-check. The rebuilt DLL is 1,374,720 bytes,
  SHA-256 `63544acf0dba43b4c6dfc058b2067f93e9aac1bedaa5dddd555a432529525927`;
  ZIP is 470,974 bytes, SHA-256
  `cd9c5d19eebeb409b104f1d3e64e9cd93c06551682545802b029664ff58bb6c8`.

## 2026-08-24 - Confirmed stock admission and retained cleanup

- Executed exactly one separately approved stock-solitude command with the
  current runner and received exit 0 in 16.133 seconds. The transient unit
  `ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported
  16.264 seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory.
- The ignored private capture contains exactly one validator-accepted schema-1
  `large-ref-merge-admission` record with `status=blocked`,
  `reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
  `kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
  `00037EDF`, and the canonical five-plugin order at indices 0–4. No forbidden
  map/ready event was accepted.
- Exact cleanup and retained-root finalization passed. The retained root is
  `runtime/private/large-ref-merge-20260824T140507Z-1309461`, whose read-only
  identity matched device 54/inode 49924587. The unit was collected with an
  empty cgroup and no project-owned Skyrim/SKSE/Wine process survived. This
  proves admission and cleanup/retention transport only; no RNAM/map, merge,
  attachment, grass-generation, or throughput claim follows. At this earlier
  stock-only checkpoint, Fixture A/B was not run; the later A/B evidence above
  supersedes that pending boundary for bounded admission identity.

## 2026-08-24 - Descriptor-bound runtime-root retention repair

- Preserved failed evidence from the one authorized dummy attempt at
  `ogc-large-ref-merge-20260824T123420Z-1234002-2470.service`: status 1 after
  approximately 2.45 seconds at
  `root-removal/root-removal-command/remove-command-failed`; the unit was
  collected (`not-found/inactive/dead`, empty cgroup), no matching process
  remained, and `/tmp/ogc-scope-probe-tjuc6zoq` remains preserved. The exact
  failed command cause is not present in the suppressed service output and is
  therefore **Unknown**.
- Automatic runtime-root deletion is removed. The lifecycle now calls
  `observer_finalize_runtime_root_retained` after exact cleanup and zero-process
  proof; it validates the root and held FD/device/inode identity, reports the
  canonical retained root, and performs no filesystem mutation. Garbage
  collection/deletion is a separately unsupported parent-owned boundary.
- Coverage includes retained nested content and symlink sentinels, identity/path
  substitution, missing/ambiguous roots, idempotent finalization, and the
  renamed `retain_status` evidence field. No additional probe was run during
  the implementation phase before the later approved host probe. No
  game/runtime or package rebuild was run during implementation. During diagnosis I
  accidentally removed and recreated only the empty `dummy-runtime` subtree
  inside the preserved evidence root while testing removal semantics; the
  parent/evidence files and all other preserved roots were left untouched; that
  root is no longer pristine filesystem-state evidence. Current non-runtime
  validation: cleanup-evidence 13/13, combined focused 106 tests (105 passed,
  one opt-in skip), full discovery 216 tests (215 passed, one opt-in skip),
  scanner/lifecycle shell suites, compileall, Bash syntax, and diff-check
  passed.
- The opt-in scope harness now creates and holds the dummy runtime directory
  in the parent, proves exact transient-unit collection after every normal
  client completion, and verifies retained-root type, device/inode, and
  sentinel identity before accepting status 0.
- The parent now generates the exact allowlisted transient unit identity
  before launch. Outer/inner systemd arguments, exclusive unit publication,
  timeout cleanup, and the retained validation marker all use and recheck that
  exact value; a valid-but-wrong unit cannot redirect cleanup proof.
- One subsequently approved harmless retained-root probe passed first try:
  unit `ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service`,
  status 0, exact complete diagnostic, exact retained marker, collected
  `not-found/inactive/dead` unit with empty cgroup, and no surviving scoped
  process. The root `/tmp/ogc-scope-probe-iuzfg5yc` remains intentionally
  preserved. This confirms cleanup/collection/retention transport only; it
  does not establish Proton, Skyrim, stock, or map semantics.

## 2026-08-24 - Bounded capture-helper refusal protocol

- Confirmed one dummy run reached cleanup but the descriptor-bound capture
  helper refused before producing the success protocol: status 1 after
  approximately 2.189 seconds under unit
  `ogc-large-ref-merge-20260824T115250Z-1192414-4718.service`, with closed
  stage `cleanup-prefix-scan/scan-failed` and authenticated detail
  `status=2`, `descriptor-bound scanner capture failed`. The unit was
  collected, no matching process remained, and
  `/tmp/ogc-scope-probe-ft927p9y` remains preserved. The precise helper
  failure cause is **Unknown**; no additional helper-diagnostic probe was run
  for that historical repair checkpoint.
- Capture-helper failures now emit one bounded ASCII/backslash-escaped hex
  refusal record; lifecycle reads one newline-terminated record through a
  direct-child coprocess, performs a second EOF check, and accepts only exact
  canonical decimal/hex fields and allowed ASCII payload bytes. Success
  protocol and scanner output bounds are unchanged.
- Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
  passed, one opt-in skip), 110 combined focused tests (109 passed, one
  opt-in skip), and 208 full Python tests (207 passed, one opt-in skip).

## 2026-08-24 - Authenticated scoped capture-helper membership

- Confirmed one dummy run reached cleanup but rejected an environment-less
  in-cgroup process (PID 1169127) because it had no scoped prefix identity
  (`status=3`). Read-only process topology makes attribution to the
  descriptor capture helper an **Inference**, not direct retained proof; the
  historical 2.176-second scanner cause remains **Unknown**. The unit was
  collected and `/tmp/ogc-scope-probe-4bk4b8h7` remains preserved; no
  additional membership-diagnostic probe was run for that historical repair
  checkpoint.
- Scoped scan now excludes only a capture helper whose PID/starttime, UID,
  held-cgroup membership, and direct parent runner identity all revalidate;
  the scanner additionally proves it is that helper's direct child. Scanner/
  verify/signal CLI trust cannot be forged or broadened. The pre-repair
  focused counts remain historical; post-repair counts are recorded in the
  latest section above. New
  tests cover wrong starttime, parent, UID, membership, duplicates, forged
  sibling chains, and unrelated environment-less cgroup members.

## 2026-08-24 - Dummy scope harness runtime-directory capability repair

- Confirmed one controlled dummy harness run reached cleanup but failed at the
  descriptor-bound prefix scan because the opt-in harness had omitted its
  held runtime-directory FD (`status=2`, identity missing). The unit was
  collected and the preserved `/tmp/ogc-scope-probe-vexk6tce` root was not
  removed; no additional probe was run for that historical repair checkpoint.
- The harness now opens and identity-attests its dummy runtime directory,
  registers both cgroup/runtime descriptors after opening them, exports the
  runtime identity, and closes both capabilities in the external child while
  retaining them in the parent/trusted capture path. Synthetic coverage
  proves the boundary without launching Proton or Skyrim.

## 2026-08-24 - Descriptor-bound scanner capture

- Replaced lifecycle pathname-based scanner temporaries with anonymous
  `O_TMPFILE` capture against the held runtime directory descriptor. The
  trusted helper bounds scanner output and reads it back from the anonymous
  file descriptor; there is no namespace entry, replacement race, or unlink
  cleanup path.
- Callers without a validated runtime-directory FD now fail closed; the
  admission and collision runners export the held descriptor identity. The
  helper closes all inherited descriptors except the authenticated runtime
  and, in scoped mode, cgroup descriptors; the scanner child uses
  `close_fds=True` with only the cgroup FD passed when required.
- Synthetic coverage includes missing-FD, anonymous-capture unsupported and
  nonregular rejection, runtime-path replacement, output-size, newline,
  scanner-status, scoped-FD routing, and direct-child reap cases. No runtime,
  probe, or package rebuild was performed.
- The exact-prefix shell suite uses a bounded synthetic `/proc` view for its
  owned test processes, avoiding unrelated host metadata while retaining real
  pidfd cleanup assertions; it passes without a runtime launch.
- Confirmed and cleared one stale project-owned validation chain left by an
  earlier mis-invocation of `bash tests/test_observer_prefix_process_scan.py`;
  it invoked ImageMagick's `import` helper and was terminated only by its
  exact verified PIDs. The intended scanner test was rerun with `python3`.
- Documented the sole direct-child cleanup exception: after capture failure,
  the helper may use its live `subprocess.Popen` handle for bounded
  terminate/kill and wait/reap. Prefix identities remain scanner-held-pidfd
  only; no arbitrary numeric/process-group/name signaling is authorized.

## 2026-08-24 - Bounded scanner capture and detail authentication

- Reworked lifecycle scanner capture to measure the bounded temporary file in
  bytes before reading it, preserving trailing newlines and rejecting
  limit-plus-one output without silent truncation. The configured limit is
  validated before arithmetic and capped at 65,536 bytes.
- Scanner-detail diagnostics now use an exclusive current-run creation marker,
  an exact byte cap under the C locale, and bounded no-follow parent reads;
  stale/preexisting detail files cannot stand in for a failed writer.
- At that pre-coprocess checkpoint, focused validation collected 109 tests
  (108 passed, one opt-in skip); the later framing repair's current counts are
  recorded in the latest section. No additional runtime/probe was launched
  during this pre-probe repair and no package rebuild was needed.

## 2026-08-24 - Opt-in scope-probe diagnostic preservation

- Confirmed exactly one harmless probe attempt at 2026-08-24 04:00:46 CDT:
  unit `ogc-large-ref-merge-20260824T090046Z-1086123-10274.service` returned
  status 1 after 2.177 seconds. The unit was collected; no matching process
  or temporary artifact remained. No Proton, Skyrim, modlist, or preserved
  runtime root was touched.
- The failure stage remains **Unknown**: the old test asserted subprocess
  success before reading its test-owned diagnostic, and `TemporaryDirectory`
  cleanup erased that file when the assertion failed. Journal output only
  establishes start/started/main-exited-status-1/failed.
- The opt-in harness now installs an early inner-service EXIT diagnostic with
  closed phases, exact stage/reason pairs, bounded status, and strict parent
  parsing before any assertion. The outer bootstrap path cannot overwrite an
  inner record; missing output remains explicitly Unknown. Parent reads are
  bounded no-follow regular-file reads with identity re-attestation, and
  phase/stage pairs are correlated. Synthetic tests cover scope, cleanup,
  runtime retention, malformed/missing, replacement/oversize/nonregular, and
  success records. No real probe was retried at that historical checkpoint.

## 2026-08-24 - 0.3.67 cleanup-stage evidence checkpoint

- Added closed cleanup/runtime-retain stage and reason tracking across the
  isolated lifecycle. Dynamic scanner text remains diagnostic only; a
  validated admission whose cleanup or guarded runtime retention fails remains
  status 1 and preserves its runtime root.
- Added descriptor-bound, deterministic `CleanupFailure.json` evidence for
  that semantic-success/cleanup-failure path. It is exclusive, no-follow,
  fsynced, fully read back, and directory-entry re-attested; it cannot permit
  destructive mutation.
- Synthetic cleanup-evidence coverage passed 9/9. The latest focused
  cleanup/scoped/admission/refusal/runtime-capture run collected 107 tests (106
  passed, one opt-in skip), and full Python discovery collected 205 tests (204
  passed, one opt-in skip). The one opt-in harmless
  transient-cgroup dummy-child probe returned status 1 without a diagnostic,
  so it did not prove the full success path and was not retried. No Proton,
  Skyrim, modlist, preserved root, or unrelated process was touched.
- An earlier non-runtime full-discovery attempt initially hit one existing
  deadline-sensitive ownership-test error; its immediate rerun passed 190
  tests (189 passed, one opt-in skip). This is separate from the
  2.177-second real probe: that probe's stage remains Unknown and is not
  classified as deadline-sensitive.
- A later approved opt-in invocation failed **before launch** in 0.001 seconds
  because the Python harness passed unsupported `capture_output` to
  `subprocess.Popen`. No Popen child, transient unit, or process existed; the
  preserved `/tmp/ogc-scope-probe-zcsv2frg` root contains only prelaunch
  harness artifacts and is intentionally retained. This is not runtime or
  cleanup evidence.
- Replaced that call with explicit `stdout=PIPE`/`stderr=PIPE` kwargs and a
  mocked regression. At that historical turn the corrected harness had not
  yet been rerun; it was subsequently run under separate approval and the
  retained-root result is recorded in the latest section.
- A separate approved dummy experiment later reached the harness cleanup
  stage once: unit `ogc-large-ref-merge-20260824T095316Z-1121275-8032.service`
  returned status 1 after 2.176 seconds with the closed event
  `runner-cleanup/cleanup-prefix-scan/scan-failed`. The unit was collected,
  no matching process remained, and `/tmp/ogc-scope-probe-e70zeezu` was
  preserved with its diagnostics. The precise scanner cause remains Unknown;
  this is not map/runtime evidence.
- Tightened test-only timeout cleanup: `is-active` rc=4 is accepted only
  after a successful exact state query proves `LoadState=not-found` and a
  separate load-state query agrees. Delayed collection is polled within the
  cap; manager/query errors and unexpected states fail closed. The direct
  `systemd-run` client is independently reaped with bounded
  communicate/terminate/kill steps after the service-proof attempt.

### Reviewer repair: child quiescence and FD capability boundary

- Added parent-only bounded reaping of tracked direct-child zombies/gone
  processes immediately before exact prefix scans. Live children remain for
  the scanner; identity changes fail closed. Added a zombie-order regression.
- Registered held directory FDs in a capped unique close list and close them
  in external Proton/Gamescope/wineserver child shells immediately before
  exec. Registry helper Proton subprocesses now state `close_fds=True` with an
  empty `pass_fds` tuple. Parent-held FDs remain available.
- Replaced independent cleanup stage/reason sets with exact allowed
  reason-per-stage pairs and adversarial cross-pair tests. The opt-in real
  probe was redesigned with test-owned EXIT diagnostics and actual tracked
  launcher cleanup ordering, but was not executed in this repair pass.
- Corrected startup ordering so every sensitive FD is registered only after
  its authenticated open (including the cgroup descriptor); added a source
  order regression. The probe assertion now requires its explicit
  `root-retained=yes` marker.

## 2026-08-24 - 0.3.67 canonical stock-master admission contract

- Updated only the stock admission plan from the prior two-master assumption
  to the exact five-name/index hypothesis: `Skyrim.esm`, `Update.esm`,
  `Dawnguard.esm`, `HearthFires.esm`, and `Dragonborn.esm`, with zero light
  plugins still required.
- Updated stock `Plugins.txt`, admission validation, and permutation tests.
  Fixture A/B is repaired to the five-master base followed by three synthetic
  full plugins; sibling index recomputation remains explicitly fixture-case-only.
- The earlier observed count of five is **Confirmed**; mapping those entries
  to this canonical base-master order was an **Inference/Hypothesis** during
  implementation. Target-input attestation still covers Skyrim.esm only and
  does not claim hashes for all five masters. No runtime was launched during
  implementation.
- Verification passed: focused admission/refusal/runtime-capture tests 47/47,
  full Python discovery 167 (166 passed, one opt-in skip), and offline Release,
  pinned-LZ4 Release, and Debug CTest matrices 30/30 each. The fresh capped
  0.3.67 package contains a 1,374,208-byte DLL (SHA-256
  `c4be02371b1d1770153a2df3cf8dc2be1b2cef225f12dbd182f5fb9ea9a1a804`) and a
  470,868-byte ZIP (SHA-256
  `a71ab08c8256eb75c0d4a0b456fbb935118c6a0493fd37fef051fd57c6a1f6f3`).
- An earlier approved stock run then emitted exactly one validator-accepted
  blocked admission with the canonical five-plugin order and returned status 1
  after 16 seconds because exact-prefix cleanup did not prove zero ownership.
  Its runtime root remains preserved at
  `runtime/private/large-ref-merge-20260824T075628Z-1061771`; no fixture,
  map, modlist, or unrelated-process action followed.

## 2026-08-24 - 0.3.66 controlled stock refusal run

- Executed exactly one approved stock-solitude run with the current 0.3.66
  package. It returned status 3 in 15 seconds and produced exactly one
  validator-accepted `large-ref-merge-refusal` event:
  `full-plugin-count-mismatch`, expected full-plugin count 2, observed count 5.
  The record attests runtime `1.6.1170.0`, case `stock-solitude`, and WRLD
  `00037EDF`; no admission, map, ready, or forbidden event was present.
- The runner preserved the exact private capture and runtime root after the
  prompt refusal path. `refusal.jsonl` and deterministic `RefusalSummary.json`
  were parsed and hashed; no fixture run or map interpretation was authorized.
  The plugin reached SKSE/DataLoaded refusal, so the smallest next experiment
  is a separately approved load-order/plugin-admission diagnosis, not map
  traversal.

## 2026-08-24 - 0.3.66 structured large-reference refusal boundary

- Added schema-1 `large-ref-merge-refusal` records for bounded kDataLoaded
  validation failures. Reasons are closed and granular (plugin counts/entry
  identity, WRLD/CELL readability/identity, and large-reference storage); only
  identities already validated at the failing gate are included. Allocation or
  unknown-exception paths remain literal fallback diagnostics and cannot emit
  a structured refusal record. No live map is traversed.
- Added `tools/validate_large_ref_refusal.py` and adversarial coverage for
  strict keys/types, identity, detail fields, prefixed logger decoding,
  duplicate/cross-event/map rejection, and held descriptors.
- The isolated runner now classifies exactly one refusal separately from an
  admission, writes held-and-re-attested `refusal.jsonl` and a deterministic,
  valid non-success `RefusalSummary.json`, preserves raw diagnostics, and exits
  promptly with status 3. The refusal summary is not `Summary.json` and no
  successful summary is written for refusal. Admission remains the only
  successful path; mixed, duplicate, malformed, or forbidden events fail
  closed. No runtime was launched for this implementation.

## 2026-08-24 - 0.3.65 WRLD RNAM admission-only runtime proof

### Scoped launcher ownership safety checkpoint

- Added a mandatory, unique transient user-systemd boundary before the
  admission runner creates capture/runtime state or starts Proton. The pinned
  host rejects `--scope --wait` together, so the runner uses the tested
  `--service-type=exec --wait --collect` equivalent with
  `KillMode=control-group`, then proves the exact unified cgroup path under
  the current user's `app.slice` before continuing. It holds the cgroup
  directory device/inode and bounded `cgroup.procs` identity for the complete
  cleanup lifetime; unavailable/mismatched user managers fail closed.
- Added opt-in scoped process scanning. The admission runner enumerates only
  PIDs from its held cgroup, rechecks membership around pidfd opening and
  exact UID/starttime/two-variable prefix identity, and never falls back to a
  global `/proc` census or numeric signal. Inside-cgroup malformed/partial
  metadata remains a cleanup error; unrelated outside-cgroup processes are
  not inspected.
- Scoped mode is now explicitly disabled when the lifecycle is sourced and is
  enabled only after a held cgroup device/inode/path revalidation plus an
  authenticated runner PID/starttime capture. Inherited cgroup variables or
  descriptors cannot opt a legacy runner into scoped enumeration. Both
  `cgroup.procs` readers consume bounded short reads through actual EOF and
  reject cap overflow; an inside-cgroup member without both ownership
  variables, or with a foreign UID, fails closed unless it is the authenticated
  runner/scanner infrastructure.
- Prefix initialization and registry setup are now tagged background helpers
  with finite observation windows and exact ownership tracking. A timeout
  leaves evidence/root state for the existing scanner's held-pidfd cleanup;
  no `timeout`, process-name kill, or numeric TERM/KILL path was added. A
  harmless `/bin/true` bootstrap/validate-and-hold systemd probe and synthetic
  cgroup/scanner tests passed; a tagged-helper timeout test confirms no second
  wineserver helper is launched after timeout/identity failure;
  no Skyrim/runtime experiment was launched for this checkpoint.

- Bumped the development package to 0.3.65 while retaining schema 20. The
  `large-ref-merge` mode now emits a separate
  `large-ref-merge-admission` event only after exact runtime, hash, target,
  loaded-plugin, and fixture-CELL identity checks. The event is explicitly
  `status=blocked`, `reason=map-stability-unproven`, and contains no live map
  arrays or content. Live `BGSLargeRefData`/`BSTHashMap` traversal and CELL
  attachment remain refused.
- Added exact stock and fixture A/B loaded-plugin admission checks. Fixture
  events derive order-specific runtime FormIDs and validate all three
  sibling-created exterior CELL coordinates and WRLD provenance after
  readability checks. Added a separate strict event validator and adversarial
  tests for duplicate/malformed/ready/map-containing/wrong-identity events.
- Repaired the isolated runner to poll exactly one validated admission event
  while the launcher is active, then finalize with the existing bounded
  exact-prefix pidfd cleanup path. It does not wait for Skyrim to exit
  naturally. Stock remains the mandatory first smoke; fixture A/B are gated on
  stock success. The approved effective stock smoke returned status 1 without
  an admission event: `skse64_loader.log` reached `launching`, while
  `skse64.log` was empty and no `GrassOracle.log` or `admission.jsonl` was
  produced. The exact runtime root
  `runtime/private/large-ref-merge-20260824T041442Z-956390` and capture
  `captures/private/large-ref-admission-stock-20260824T-runtime-final` remain
  preserved because exact-prefix cleanup refused ambiguous process metadata;
  no A/B run was started. A prior polling error-propagation defect had also
  invoked the non-executable validator and reported `Permission denied`; the
  runner now uses `python3`, propagates extraction/validation failure, rejects
  legacy ready/map events, and preserves raw logs securely. No runtime
  admission is claimed.
- Closed the admission-output TOCTOU window: the poll keeps the exclusive
  `admission.jsonl` descriptor open, passes that exact descriptor to the
  validator, and re-attests its directory entry by device/inode before and
  after the summary write. Focused tests cover unlink/replace attempts and
  require rejection without a summary.
- Post-review hardening holds the fresh capture/runtime/prefix directory
  descriptors and traverses candidate logs only through descriptor-relative
  no-follow opens. Normalized admission, summary, and preserved raw
  diagnostics are exclusive bounded writes through the held capture
  descriptor. Real spdlog prefixes are decoded strictly, forbidden legacy map
  events are rejected, and extraction failure cannot invoke the validator.
  This is static/test evidence only; the preserved stock no-event attempt was
  not repeated.
- Added launcher-harness parity with the validated isolated REFR/collision
  prerequisites: the admission runner now validates and holds the explicit
  Steam client root, passes that root (not the selected Proton directory) to
  prefix initialization, registry setup, and launch, and rechecks the pinned
  Proton binaries. After dedicated-prefix containment is proven, it writes and
  reads back the overlay `installed path` registry value using the same
  isolated Proton environment before launch. Readback requires one exact
  case-sensitive `installed path`/`REG_SZ` row and exact decoded overlay
  payload equality (UTF-8/UTF-16 accepted);
  duplicates, traversal, and prefix/suffix variants fail closed. Normal Steam
  compatdata remains read-only guard scope. This is a source/test-confirmed harness correction;
  its causal relationship to the prior no-event smoke remains **Unknown**.
- Executed exactly one fresh stock-solitude attempt with the parity runner at
  `captures/private/large-ref-admission-stock-20260824T044924Z-parity`. It
  reached dedicated-prefix initialization but failed closed during the exact
  registry setup before Gamescope/Skyrim launch; bounded query output did not
  contain one accepted `installed path` row. No admission, map, ready, or game
  log event was produced. Exact-prefix cleanup refused ambiguous process
  metadata (`/proc/954022/environ`), so the fresh root
  `runtime/private/large-ref-merge-20260824T044924Z-969631` and capture remain
  preserved. This is a confirmed parity-harness failure, not evidence about
  Skyrim plugin admission; no fixture A/B run was attempted.
- Hardened the next launcher prerequisite without launching runtime: registry
  query output is now produced by a descriptor-created fixed ASCII
  `query-installed-path.cmd` under `C:\ogc-registry`, invoked through
  `cmd.exe /d /s /c call`, rather than relying on a fragile inline command or
  Unix-side Proton stdout. The script's key, value, and output path are fixed;
  the script bytes/inode and output bytes/inode are re-attested, while the
  expected overlay is compared only after bounded descriptor-relative
  readback. Added query nonzero, script symlink, missing-output, symlinked,
  malformed, and outer-diagnostic synthetic coverage.
- Narrowed cleanup classification only for a clearly external non-Wine process
  whose cwd is outside the owned runtime and whose single normalized ownership
  variable is also outside it. Likely-Wine, runtime-cwd, in-scope, malformed,
  unreadable, duplicate, and uncertain metadata still fail closed; exact
  two-variable ownership and pidfd-only signaling are unchanged. Added
  synthetic external-partial and likely-Wine-partial regressions.
- Executed the one approved fresh `stock` admission attempt with capture
  `captures/private/large-ref-admission-stock-20260824T-approved01`. It
  returned status 1 after dedicated-prefix setup; the preserved root
  `runtime/private/large-ref-merge-20260824T061012Z-1010861` contains no
  admission, GrassOracle, SKSE, or Gamescope log. Its only bounded registry
  query artifact is 25 bytes with SHA-256
  `efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`;
  it decodes as `reg: Invalid system key.\r\n`. That direct Windows-side
  diagnostic is Confirmed; the precise cmd/Wine parsing mechanism remains
  Unknown. No accepted registry row or runtime event exists. The root/capture
  remain preserved, no fixture run was started, and no map evidence is claimed.
- Executed exactly one new fixed-batch `stock` attempt with capture
  `captures/private/large-ref-admission-stock-20260824T-registrycmd01`. It
  returned status 1 after the default 1200-tick admission poll
  (1,229.559 seconds). The descriptor-created query script was 187 bytes
  (SHA-256 `f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`);
  its 253-byte output and copied registry diagnostic matched
  (SHA-256 `4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558`)
  and contained one exact decoded `installed path`/`REG_SZ` row matching the
  overlay. Registry setup therefore cleared. The launcher produced bounded
  `skse64.log`, `GrassOracle.log`, and `gamescope.log` files but no admission,
  summary, or forbidden map/ready event; the validator was not invoked because
  no admission record was extracted. The exact runtime root and capture remain
  preserved, no fixture/retry was made, and no map evidence is claimed.

## 2026-08-23 - 0.3.64 WRLD RNAM runtime-map admission boundary

- Added the explicit `large-ref-merge` mode for Skyrim 1.6.1170.0. At
  `kDataLoaded`, before any deliberate cell attachment by this mode, it
  validates one allowlisted WRLD and then stops at an explicit
  `map-stability-unproven` gate. It does not iterate live
  `TESWorldSpace::BGSLargeRefData` maps or emit runtime map content until a
  synchronized snapshot seam is proven. No map is wired into collision or
  generation code.
- Added deterministic project-owned master/sibling fixture generation for
  duplicate, mismatch, moved, deleted, and initially-disabled RNAM/REFR cases,
  plus a strict capture summarizer/comparator and focused C++/Python tests.
  Fixture bytes are created only under ignored private runtime/capture paths.
- Added an isolated headless runner that reuses the validated Gamescope,
  INI/archive overlay, plugin-list, and pure `launch-headless-fixture.sh`
  boundary. It keeps exact project-private prefix ownership, lifecycle cleanup
  through the existing pidfd scanner, immutable overlay checks, and guarded
  root removal. Earlier direct-loader stock attempts are retained only as
  inconclusive private diagnostics; no new runtime launch is permitted until
  parser/resolver and all build gates pass. The final modlist, GUI, collision
  integration, and generation remain untouched.
- Reviewer repair: fixture validation now runs through the production parser /
  resolver (`offline/tests/LargeReferenceFixtureParserTests.cpp`), runtime
  WRLD overrides retain raw master-slot ID `00000800` (while newly-created
  sibling CELLs retain their current-plugin slot), and runtime IDs are derived
  from the complete load order. The runtime listener is noexcept-safe with a
  literal `OutputDebugStringA` fallback (no SKSE/fmt sink in catch paths) and
  a pre-traversal `map-stability-unproven` admission gate.
  Canonical JSON validation rejects forged iteration, duplicate keys, and
  non-contiguous raw order. No post-repair runtime launch was performed.
- Final fixture-validity repair: generated TES files now use FourCC-labelled
  top-level STAT/WRLD groups, legal type-1 -> type-4 -> type-5 nesting, CELL
  records followed by sibling type-6 Cell Children groups, and type-8/9 REFR
  children. TES4 HEDR version/count/next IDs, master flags, WRLD DATA, XCLC
  coordinates, and signed block/sub-block labels are checked by the
  independent project hierarchy validator; production PluginScanner behavior
  remains generic and unchanged. The generator's pre-write walk is only a
  bounds check, and external parser/Skyrim engine acceptance remains Unknown.
  Focused Python validation is 9/9 and full discovery is 103/103. No runtime
  launch was performed.

## 2026-08-23 - 0.3.63 fixture-first owner-thread VEH observer

- Bumped the development package to 0.3.63 while retaining schema 20. Added a
  platform-neutral fixed-capacity two-site observer core that plans two free
  x64 execute slots, restores the full exposed DR0-DR3/DR6/DR7 state and
  preserves unowned DR6 status while armed, filters
  owner/generation/site/debug-status identity, captures at most 13 pairs, and
  handles owned duplicate/capacity/out-of-order traps without leaving an
  owned breakpoint exception unhandled.
- Added the Windows controller boundary and an unwind-described MASM fixture.
  Only the controller thread calls OpenThread/SuspendThread/GetThreadContext/
  SetThreadContext/ResumeThread; the owner uses finite event handshakes. VEH
  registration is singleton-CAS protected, allocation-free, and guarded by a
  process-static early-entry drain. Failed restore/removal remains
  retained-disabled and fail-stop protected; no CollisionProbe or Skyrim
  integration was added.
- Strict host core tests pass in normal and NDEBUG modes. The pinned Windows
  BUILD_TESTING fixture target compiles and links with llvm-ml-18/clang-cl and
  registers as CTest. A fresh exact-prefix Proton 10.0 diagnostic reached all
  13 calls and disarmed cleanly, but the instrumented fixture exited status 1
  (expected fail-closed assertions) because normal Proton
  delivered zeroed DR0-DR3/DR6/DR7 fields to the VEH; the fixture-only fallback
  observed 26 exact entry/post traps and the strict observer correctly published
  no samples. The single pidfd cleanup invocation proved zero exact processes
  and removed only that root. This is a bounded Proton compatibility blocker,
  not native-Windows proof. Runtime ABI and exact-three promotion remain
  prohibited.
- Corrected armed DR6 setup to clear only the two newly owned sticky status
  bits while preserving unowned status and restoring the complete original
  DR6 on disarm. Added regression assertions and compile-time Windows
  `CONTEXT` size bounds for the fixed sample storage.
- Added an exact armed-context readback gate before disarm writes: external
  debug-register changes now retain the handler and report
  `context_changed_before_disarm` instead of being silently overwritten.
- Added pinned Proton/Wine source diagnosis for the zeroed Proton VEH fields.
  The remote-arm/owner-cache explanation is labeled Inference, the installed
  embedded Wine revision remains Unknown, and the next one-site native-versus-
  exact-Proton remote/self-arm plus TF-control experiment is recorded without
  weakening DR6 authentication.
- Closed the disarm admission window: every core exception entry is counted
  before state/identity admission, disarming owned traps clear only their DR6
  bit and set RF without sampling, and mismatched events still continue search.
  Arm pre-write context changes now resume without writing stale state, while
  rollback failures retain their exact write/readback/resume reason. The
  Windows owner handshake uses `SignalObjectAndWait` on the request event so
  the controller cannot suspend or mutate context until the owner is parked;
  timeout zero is rejected before publication, and a post-publication timeout
  or wait failure is fail-stop rather than cancel/retry. Disarm rechecks the
  admission counter under owner suspension and boundedly resumes and retries
  if an entry was already active.
- Added a static request-handshake contract test covering the no-pending-state
  invariant, zero-timeout pre-publication rejection, one kernel request wait
  per operation, and fail-stop handling after publication.

## 2026-08-23 - 0.3.62 safety checkpoint

- Bumped the development package to 0.3.62 while retaining schema 20. The
  generated Windows context cave is now unconditionally rejected with the
  explicit `unwind-metadata-unproven` admission reason before allocation,
  quiescence, patching, callback publication, or sampling. The actual install
  seam and the narrow ABI path share this pre-mutation gate; focused tests
  prove a rejected install performs no synthetic mutation. Relocation and
  transaction tests remain synthetic safety groundwork only.
- Recorded the replacement architecture as a hypothesis: two owner-thread
  execute hardware breakpoints observed by a minimal allocation-free VEH,
  installed/restored by a controller thread with saved Windows-exposed
  DR0-DR3/DR6/DR7 state and a
  lock-free owner handshake. No replacement observer or runtime ABI capture
  was implemented, and exact-three promotion remains prohibited.
- Strict native and capped Windows/package validation passed; cross-built
  Windows tests were compiled and registered but not executed because Wine is
  unavailable. One clean bounded non-Skyrim `cmd.exe /c exit` Proton smoke
  created a fresh exact project prefix, reached a zero-process proof with
  ownership variables confined to tracked children, and removed only that
  root. No Skyrim or ABI runtime was launched. An earlier parent-export harness
  attempt is retained only as non-evidence.

## 2026-08-23

- Corrected isolated collision cleanup so the launcher, external observer, and
  wineserver helpers carry the exact canonical prefix variables and are only
  observed by bounded read-only waits. Numeric TERM/KILL was removed from all
  lifecycle paths; the exact-prefix scanner's held-pidfd operation is now the
  sole process-termination route. Timed-out helpers are tracked, a second
  helper is not started, and failures preserve the runtime root. Focused shell
  regressions cover simulated live/reused PIDs, no unproven waits/signals,
  exact environment propagation, and scanner-only cleanup. No runtime was
  launched for this correction.

- Closed the confirmed isolated collision-runner Wine descendant cleanup gap:
  cleanup now addresses only same-UID processes whose normalized
  `WINEPREFIX` and `STEAM_COMPAT_DATA_PATH` exactly match the validated fresh
  runtime prefix. It performs bounded Proton `wineserver -k` and `-w`, opens a
  pidfd before final identity revalidation, and signals only through that
  retained pidfd; there is no numeric-PID fallback. Runtime-root removal still
  requires a fresh zero-process proof, while cleanup failure preserves runtime
  evidence and cannot claim success. Synthetic tests cover delayed/
  TERM-ignoring services, deleted-cwd residue, unrelated-prefix survival,
  ambiguous `/proc`, PID reuse, pidfd ordering/ESRCH/unsupported-kernel paths,
  idempotence, runtime-cwd ambiguity, signal cleanup, and bounded
  post-KILL/reap waits that never wait on an unproven live child. One controlled Proton
  `cmd.exe /c exit` non-Skyrim smoke passed; no Skyrim launch or ABI capture
  occurred.

- Bumped the development oracle to 0.3.61 while retaining schema 20. Added a
  fixed-capacity, independently verifiable RIP-relative disp32 relocator for
  the helper-entry observer: only complete straight-line normal memory operands
  whose absolute targets remain inside the audited module are admitted. The
  prepared cave copy re-decodes the original, proves exact target equivalence,
  verifies the actual cave bytes, flushes the complete generated cave, rejects
  tampering and unrepresentable new displacements, and preserves the existing
  transactional install/restore gates. Synthetic strict tests cover
  positive/negative and multiple relocations, operand-width module bounds,
  unsupported control flow, malformed plans, and copied-byte tampering.
  The helper/post site selector now performs this analysis before admission.
  The decoder also requires no branch metadata, rejects interrupt and UINTR
  categories (including SGX/VTX transitions), and rejects IP/EIP-relative
  address-size forms; synthetic INT3, software-interrupt, UIRET, virtualization,
  enclave, and EIP-relative regressions are covered. The fail-closed policy now
  mirrors the REFR control-flow safety precedent for CET (except ENDBR32/64),
  UD0/UD1/UD2, IRET/IRETD/IRETQ, RSM, and XBEGIN/XEND/XABORT; synthetic UD2,
  CET INCSSPD, XEND, and XABORT regressions are covered.
  Runtime ABI capture, arithmetic promotion, and Skyrim launch remain absent.

- Extended the ignored private SetRotation window diagnostic to capture the
  pinned quaternion-helper range as well as the implementation and post-call
  windows. One fresh window-only pine04 run produced all three bounded 16-line
  windows. The prior schema-20 ABI attempt is explicitly non-evidence. The
  new normalized diagnostic classification identifies the helper entry as
  blocked by its RIP-relative displaced instruction, while the post-call site
  has a safe straight-line boundary. No relocation rule was weakened and no
  alternate hook architecture or ABI behavior was promoted.

- Bumped the development oracle to 0.3.60 and schema 20 for a fail-closed,
  development-only SetRotation helper entry/exit observer design. The public
  contract retains only bounded normalized context roles and exact numeric
  lanes; no runtime ABI capture or arithmetic/provider promotion is claimed.
  The pinned Windows container now builds the Release plugin/package after
  retaining validated patch ranges for post-restore re-attestation. Runtime
  launch remains blocked pending transactional Windows-hook review and
  exact-three capture. Added ADR-0049 and the schema-20 observer experiment.

- Bumped the development oracle to 0.3.59 and schema 19. Expanded the
  pine04-only SetRotation through-path observer to 13 reviewed finite
  discriminator inputs, including sign, negative-W, W=0, layout, and norm
  controls. Three fresh final-source processes agree on all normalized output
  fields; a separate pine05 process retains the experiment absent. Named
  clean-room aggregate candidates remain diagnostic only: helper ABI,
  register ownership, SIMD association, and general arithmetic remain
  Unknown. Added ADR-0048 and updated the experiment entry.

- Bumped the development oracle to `0.3.58` and schema 18. Added an isolated
  pine04-only SetRotation through-path experiment with six fixed binary32
  quaternion inputs, complete 12-lane matrix-column outputs, per-sample
  translation invariants, common identity reset, and unconditional original
  motion restoration. The record explicitly identifies verified SetRotation
  output rather than claiming a direct helper ABI; helper ABI and arithmetic
  remain Unknown. Added ADR-0047 and the schema-18 experiment entry.
  A private clean-room comparison fits all `216/216` complete matrix lanes;
  conventional diagonal ordering misses 9 and normalize-first misses 96.
  This bounded through-path fit does not promote helper arithmetic or ABI
  attribution.
- Bumped the development oracle to `0.3.57` and schema 17. Three fresh
  isolated pine04 processes resolve the final `SetRotation` call at
  `0xBE65FE` to the unique unwind-described quaternion helper at
  `0xA89B70`, range `[0xA89B70,0xA89C07)`, with complete reachable control
  flow and no helper callees/tail jumps. Added bounded helper identity and
  closure fields, F-135, and ADR-0046. The helper ABI, SIMD association, and
  general quaternion arithmetic remain Unknown; no standalone provider or
  production collision/CGID behavior is wired.
- Bumped the development oracle to `0.3.56` and schema 16, resolving
  `hkpMotion::SetRotation` through two exact pinned leaf adapters into one
  unwind-described implementation range. Three fresh isolated pine04
  processes agree on the complete normalized chain and exact hashed ranges.
  Added fail-closed direct-jump decoding, hop/cycle/bounds validation, a
  private fixed-window diagnostic mode, F-134, and ADR-0045. No raw runtime
  bytes are retained publicly, and general quaternion arithmetic, production
  collision, provider/generator, and CGID paths remain unsupported.
- Bumped the development oracle to `0.3.55` and schema 15 for a bounded
  pine04-only `hkpMotion::SetRotation` reset. After exact identity was forced,
  reapplying the captured quaternion restored both swept quaternions and all
  nine original motion-matrix bits across three fresh processes. This proves
  the pine04 diagonal residuals are reproduced by the native quaternion-to-
  matrix path rather than retained independently by the loader. Added F-133
  and ADR-0044. General SIMD arithmetic and production collision/CGID wiring
  remain unsupported.
- Added the first exact nonidentity owner-rotation placement slice. A private
  owner-only derivative changes pine05's Ni matrix to an exact positive-Z
  quarter turn while retaining the original rigid body. Three isolated schema-
  14 processes agree exactly and show nonzero/one-ULP native motion residuals
  rather than an exact matrix transpose. Added F-132 and
  ADR-0043. The isolated candidate now accepts only exact identity or this one
  captured quarter turn; all other rotations, production collision wiring,
  and CGID behavior still fail closed or remain unchanged.
- Completed two complementary private controlled-asset exact-three groups for
  capsule rotation causality. Replacing only pine05's serialized rigid
  quaternion with identity leaves every captured native output unchanged;
  replacing only its owner Ni rotation with identity makes both native swept
  quaternions and the motion matrix exact identity despite the unchanged
  rotated rigid quaternion. Added F-131 and ADR-0042. The isolated placement
  candidate now uses the evidence-backed mixed source—owner-world rotation and
  serialized rigid translation—and still fails closed outside exact identity
  owner rotation. General owner-path conversion and production collision/CGID
  wiring remain unsupported.
- Bumped the development oracle to `0.3.54` and schema 14, binding the first
  source-distinguishing translated capsule after one rejected preflight. Three
  fresh processes agree exactly. Native motion translation equals serialized
  rigid translation directly, while component-wise binary32 owner-world Y
  times captured scale is one ULP lower. Added F-130 and ADR-0041, retained the
  exact fixture in the standalone placement/ray regression corpus, and
  expanded exact local-ray coverage from 27 to 36 outcomes. General rotation,
  composition, provider wiring, and CGID collision remain unsupported.
- Bumped the development oracle to `0.3.53` and capture schema 13 after schema
  12 added exact direct reads of both declared native swept-transform
  quaternions. Exact-three groups for pine05, pine04, the translated branch,
  and a newly bound multi-node pond-fish capsule agree; both native
  quaternions are identical within each fixture. Pond fish maps serialized
  quaternion components one ULP below signed half to exact signed halves, but
  its composed owner rotation/translation predicts the same native motion
  transform as its serialized rigid fields. Superseded ADR-0039 with ADR-0040:
  neither correlated source is promoted, general matrix arithmetic remains
  unsupported, and provider/generation behavior stays unchanged.
- Bumped the ignored collision-selector manifest to schema 3 and added exact
  serialized primitive rigid-body translation/quaternion bits. A fresh five-
  master census validated all 4,832 emitted transform rows. It revealed that
  the translated DLC1 fixture's serialized rigid translation already equals
  native motion translation exactly; owner translation times world scale is a
  matching correlation, not a proven derivation. Corrected F-128 and
  superseded ADR-0038's placement choice with ADR-0039. The standalone
  candidate now copies only the proven serialized rigid translation and
  accepts only zero-XYZ/positive-W quaternions that produced identity rotation;
  general quaternion conversion and owner/reference composition remain
  unsupported.
- Bumped the development oracle to `0.3.51` and made capsule-ready validation
  fixture-specific for pine04, pine05, and one translated DLC1 branch; unknown
  capsule paths and path/result mismatches fail closed. Three fresh isolated
  translated-fixture runs agree exactly on schema-11 semantic digest, owner
  and rigid-motion transforms, capsule fields, AABBs, and nine ray results.
  Serialized capsule fields survive bit-for-bit. The captured owner/world-
  scale arithmetic numerically reproduces motion translation, pending the
  serialized-rigid disambiguation recorded above. Added a deliberately
  bounded standalone placement candidate and expanded exact local-
  ray coverage from 18 to 27 outcomes. No catalog/provider/generation path is
  promoted; rotated/scaled owners, filters, attachment, broadphase, scene
  membership, CPU-independent normals, and CGID collision remain unsupported.
- Bumped the development oracle to `0.3.50` and expanded the exact local
  capsule-ray corpus from three to nine project-owned rays with per-call
  initial fractions. Six fresh isolated runs across the same two stock
  capsules agree exactly on reverse-cap, inside-start, oblique-body, near-axis,
  clipped-fraction, and shortened-end additions. The near-axis ray
  selects body on pine05 and cap A on pine04; the clipped ray misses and
  preserves `0.25f`. The standalone x86 SSE candidate matches all 18 exact
  fractions, normals, types, and sentinels on the controlled host. Added schema-
  10 validation/summarization, expanded exact-bit tests, and ADR-0037. Catalog,
  scene-provider, CLI-generation, and CGID behavior remain unchanged.
- Added the isolated x86 SSE native capsule-ray arithmetic candidate to the
  standalone core. Its clean-room operation order matches all body/miss/cap
  fraction and normal bits from both schema-9 stock fixtures on the controlled
  host, closing the previous 274-ULP discrepancy for those six comparisons.
  The API fails closed on malformed inputs and non-x86-64 hosts, preserves miss
  sentinels, and exposes hardware reciprocal-square-root use. Added exact-bit
  and validation tests plus ADR-0036. The candidate is not wired to the
  collision catalog, scene provider, CLI generation, or CGID output because
  broader ray coverage and CPU-independent normal arithmetic remain Unknown.
- Bumped the development oracle to `0.3.49` and added schema-9 exact local
  `hkpCapsuleShape::CastRayImpl` evidence. A later official CommonLibSSE-NG
  commit supplies the complete 0x30-byte input layout, while a private complete
  loaded-function-range audit established Skyrim's hidden one-byte `hkBool`
  return buffer ABI. Six fresh isolated runs across two stock capsules agree
  exactly on transverse-body hit, offset miss, and axial-cap hit outputs,
  including fractions, normals, hit types, invalid key sentinels, and unchanged
  shape/body state. A separately labelled conventional binary32 analytic
  comparator matches hit classes but differs from native hit fractions by up
  to 274 ULP, so exact offline ray arithmetic, attachment, filtering, and world
  queries remain unpromoted.
- Bumped the development oracle to `0.3.48` and added schema-8 exact capsule
  AABBs under a fixed project-owned orthonormal transform with nonzero
  translation. Six fresh isolated captures across two stock capsule fixtures
  agree exactly. Their intersection uniquely selects
  `(translation + product2) + (product0 + product1)` among all 15 commutative
  binary32 addition trees with separately rounded products. The private
  summarizer now enumerates and reports that bounded candidate family. Fused
  arithmetic, local ray ABI/behavior, attachment, filtering, and world-query
  semantics remain explicit unknowns.
- Bumped the development oracle to `0.3.47` and added schema-7 exact zero-
  tolerance native capsule AABBs under identity and captured rigid-motion
  transforms. Only declared XYZ bounds are retained. Two distinguishing stock
  pine assets each agree across three fresh processes, and both identity and
  motion bounds match the independent sequential-column binary32 comparator
  bit-for-bit. This confirms the bounded mapping for those fixtures without
  claiming the still-undistinguished native accumulation order, attachment,
  filter, ray, overlap, or hit-order behavior.
- Bumped the development oracle to `0.3.46` and added schema-6 exact collision-
  owner local/world transform plus native rigid-motion transform capture. Only
  the nine declared Havok matrix components and three translation components
  are semantic; SIMD padding lanes are excluded. Runtime traversal now skips
  null `NiNode` child slots as non-edges, and the private summarizer accepts
  bounded pre-identity diagnostic records. Three stock pine runs agree exactly:
  serialized owner bits equal runtime Ni local/world bits, while the native
  Havok columns differ from the corresponding Ni columns by at most `2^-22` in
  the observed fixture. Three aspen runs agree that Demand omits its serialized
  collision owner. No conversion algorithm, placement, attachment, or query
  behavior is promoted.
- Bumped the development oracle to `0.3.45` and added the bounded schema-5
  direct-capsule capture. Exact pinned `hkpCapsuleShape` identity gates reads
  of radius and two vector fields; the record also retains Skyrim's two world-
  scale globals as float bits. Three fresh isolated stock captures agree
  exactly and show serialized radius/XYZ copied bit-for-bit to native radius/
  XYZ, with native W equal to radius. Collision flags are restricted to the
  nine bits declared by pinned CommonLibSSE-NG because other loader storage
  bits varied across fresh processes. Added exact capsule field bits to the
  ignored private catalog and classified 2,813 owner-unavailable cells as
  serialized-primitive-ready, led by 1,842 capsules. No attachment, query, or
  native scene-completeness claim is made.
- Added bounded normalized direct-CELL collision slices with stable nonzero
  reference body identities, preserved serialized rigid-body layer metadata,
  exact input/content provenance checks, canonical per-cell geometry, and
  transactional limits. Explicit direct-slice demand does not clear the native
  RNAM-merge blocker or change default demand. The schema-7
  `--cell-scene-census` writes no cache/private manifest and reports 1,336
  candidate-bearing stock exterior slices ready (2,866 bodies / 1,859,729
  transformed triangles), while all ready slices remain native-incomplete.
  Added ADR-0030, focused research/experiment notes, blocker classifications,
  and synthetic provider/provenance/layer/resource coverage.
- Replaced per-reference placement-summary error/digest allocations with a
  finite diagnostic code and optional fixed 32-byte SHA-256. JSON preserves the
  exact error and digest text, unknown diagnostics and malformed digests fail
  transactionally, every reference row remains present, and no cap was raised.
  The stock row is 216 rather than 272 bytes. Two full stock placement runs are
  byte-identical across 712,929 rows and classify 634 ready references with
  143,971 transformed triangles. Added ADR-0029 and compact-storage coverage.
- Added the explicitly project-normalized CMSD chunk-transform convention.
  Valid transform indices now resolve serialized translation/XYZW quaternion
  records, algebraically normalize nonzero quaternions in binary64, apply the
  labeled chunk-local formula, and fail closed on invalid indices, non-finite
  values, zero quaternions, range failure, or linked chunk references.
  Transform records are included in aggregate input budgets. The deterministic
  Skyrim.esm-plus-Update.esm census moves all 205 demanded decode attempts from
  `unsupportedTransform` to normalized-local ready and materializes 41,162
  triangles from 307 charged transform records; native Havok semantics and
  compiler use remain blocked. The full public selection event is now schema 6
  and names the convention; catalog-only remains schema 3. Added ADR-0028 and
  expanded synthetic coverage.
- Integrated the promoted bounded native REFR rotation into the offline C++
  placement diagnostic. The new allocation-free component preserves signed
  zero, applies explicit binary32 barriers, reproduces the captured tiny and
  split-pi normal trig paths, and constructs the exact right-associated
  `Rx(-x) * (Ry(-y) * Rz(-z))` bits. Placement retains those nine bits,
  transposes the matrix only for its existing active column-vector diagnostic,
  reports the exact contract in private JSONL, and fails explicitly outside
  the proven angle domain. Synthetic association/fixture tests match the
  Python promotion oracle exactly; NIF-owner, Havok, scale/translation, and
  scene semantics remain unpromoted.
- Closed the exact Tamriel fixture's asynchronous runtime-selection boundary.
  The probe now waits for the exact CELL fully-loaded event, samples the six
  allowlisted REFRs from their attach events before temporary objects stream
  out, treats repeated notifications idempotently, and ignores unrelated
  runtime occupants. Three owner-only isolated captures are `ready` and agree
  exactly: all six IDs, all five observation-shape gates, seven complete code
  ranges, and 54/54 native comparator bits passed. The bounded normal-domain
  `Rx(-x) * (Ry(-y) * Rz(-z))` convention is now promoted for offline
  integration; the large/table trig domain and later placement composition
  remain explicit blockers.
- Added the clean-room `native-refr-transform-f32-v1` comparator to the
  bounded transform summarizer. It rounds every documented intermediate to
  IEEE binary32, implements the tiny path, split-pi normal reduction, and
  exact `Rx(-x) * (Ry(-y) * Rz(-z))` matrix multiplication without host libm.
  The comparator explicitly rejects non-finite or `abs(v) >= 10000.0f` lanes;
  the historical host-float64 epsilon comparator remains diagnostic-only.
  Promotion now requires supported-domain coverage, all 9 matrix bits exact,
  one canonical candidate class, complete six-reference samples, complete
  code closure, and exact three-run agreement. Synthetic tests confirm the
  clean-room contract and the archived runs remain non-promotable.

## 2026-08-21

- Replaced the Riverwood transform fixture with the exact stock Tamriel
  `Skyrim.esm` CELL `0x0000392C` at exterior coordinates `(5,35)`. The
  controlled fixture now selects exactly six sorted static REFR FormIDs with
  exact input angle-bit contracts, requiring identity, X-only, Y-only, Z-only,
  and noncommuting XYZ coverage before `sample_selection_complete` can be
  true. Schema-2 identity is now
  `tamriel-cell-0000392c-transform-set-v1`; old Riverwood records fail default
  validation and remain available only through the explicit archived schema-1
  partial migration. The offline stock parse is Confirmed, but unchanged
  runtime loading and bit-exact native sin/cos behavior remain Inference; no
  capture, repeat, or promotion was performed.
- Corrected the mistaken third unwind-less leaf interpretation. The bounded
  PE exception metadata confirms RVA `0x153C450` is covered by the exact
  unwind-backed interval `0x153C450..0x153CD10`; it is not added to the leaf
  allowlist. Reachable external direct unconditional relative JMPs now emit
  structured tail-transfer edges and enter the same bounded exact unwind
  closure as direct CALLs, while external conditional branches remain partial.
  The controlled capture remains `partial-code` with six ranges and incomplete
  direct-callee/control-flow evidence because the second range still has two
  E9 tail jumps to that target. No promotion or repeat was justified.
- Added demand-filtered CMSD local-geometry materialization to the collision
  authoring inventory. A bounded physical-reference prepass now marks an asset
  demanded only when a bound reference is an eligible direct CELL candidate;
  valid sole-owner MOPP/CMSD assets otherwise receive explicit
  `notDemanded` status and consume no CMSD input, triangle, or geometry
  retention budget. Structural catalog/owner diagnostics remain unchanged,
  shared assets decode once, and direct candidates fail closed if an internal
  demand/status inconsistency appears. Schema-5 selection output now
  distinguishes raw `authoring_assets_geometry_demanded` ordinals from
  viable-asset `authoring_assets_geometry_decode_attempted` and
  `authoring_assets_geometry_decode_skipped_not_demanded` counts; catalog-only
  remains schema 3. Reference demand is independent of the bound asset's
  aggregate demand. Synthetic tests cover structural direct candidates,
  shared ineligible references, missing bindings, all membership blockers,
  over-cap skipped/demanded chains, and deterministic storage. No limits were
  raised and no native/query/generation behavior was enabled.
- Added the exact, hash-scoped initial leaf-range fallback needed for the two
  unresolved cfg01 direct-call targets: IDs `24374→24375` at RVAs
  `0x3A8DF0..0x3A8E10` and `109629→109630` at `0x153B7A0..0x153B7F8`.
  The next-ID values are bounded read envelopes only, never inferred function
  ends. Runtime acceptance requires exact target/RVA matches, safe module
  bounds, readable/executable bytes, and no Windows unwind overlap before the
  existing Zydis CFG proof runs. The fallback is designed and synthetic-test
  validated; no new capture, modlist access, or promotion occurred.
- Closed independent review gaps in the instruction-aware REFR analyzer:
  UD0/UD1 now fail closed like UD2; transaction instructions are explicit
  unresolved edges while JRCXZ/LOOP follow both paths; branch-order coverage
  now rejects a later target into an already decoded multi-byte instruction.
  The native probe requires the Address Library target and every queued direct
  callee to equal its exact unwind-range begin, and copies pending work items
  before vector growth. Fresh Debug/Release/NDEBUG Zydis builds and strict
  native tests passed; no private bytes, capture, modlist, or promotion was
  used.
- Replaced the native REFR transform byte-prefix control-flow scan with a
  pinned Zydis 4.1.1 x86-64 instruction-boundary CFG. Reachable direct
  branches now require in-range decoded boundaries, near returns are terminal,
  unsafe/indirect/far/system edges fail closed, and direct relative calls feed
  a bounded recursively analyzed unwind-range closure. Added deterministic
  cap/reason APIs and synthetic coverage for the observed `EB 0A`, loops,
  conditional paths, call extraction, data-byte false positives, and unsafe
  transfers. Schema 2 and promotion gates remain unchanged; no capture,
  modlist, runtime, placement, collision, or CGID behavior was promoted.
- Tightened the post-capture runner contract after the valid retry: cleanup now
  has finite wineserver/graceful/TERM/KILL/reap deadlines and never removes a
  still-owned runtime child. Metadata and `SHA256SUMS` writes are secure,
  readback-verified, exact-set checked, and independently required for
  success; any failure returns nonzero and leaves the outcome non-success.
  Preflight refusals can retain a truthful `not-launched` record when the
  capture child is initialized. `proton-logs` is an optional diagnostic tree
  outside the success manifest. Executable fixtures cover missing artifacts,
  metadata/hash write failures, signals, abnormal exit, hanging cleanup, and
  bounded Oracle discovery. A same-UID namespace race between path checks is
  explicitly outside the portable path API guarantee.
- Hardened native REFR isolated-capture finalization: Gamescope output now
  drains through a bounded graceful shutdown window, Oracle logs are discovered
  with bounded no-follow validation under the dedicated Documents root, and
  incomplete outcomes attempt to preserve safe diagnostics with explicit
  metadata and an exact existing-artifact hash list. One fresh corrected-schema retry completed
  with a valid schema-2 record and complete cleanup/artifact metadata. The
  record is `partial-code` (295 samples, three ranges, complete direct-callee
  and sample-selection flags but incomplete control-flow/target-range data),
  so it was intentionally not promoted or sent to the strict three-run
  analyzer. A separate guard-refused invocation launched no game: it had
  already created a disposable owner-only runtime child, which cleanup removed;
  only the empty owner-only capture directory remains.
- Attempted one fresh corrected-schema native `TESObjectREFR::GetTransform`
  capture after the pre-existing-process guard was clear. The isolated
  executable/plugin launch was contained, but no completion record arrived
  within the bounded run; the runner failed closed while handling its missing
  `gamescope.log` artifact. The retained private diagnostic is explicitly
  invalid/non-evidence, no analyzer comparison or native promotion was made,
  and offline placement/collision/CGID behavior remains unchanged pending a
  runner failure-path correction.
- Added the exact serialized direct-primitive collision catalog slice for
  `bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
  `bhkConvexVerticesShape` behind a parallel per-owner result. The catalog
  retains base-first fields, opaque words, bounded independent convex arrays,
  typed blockers, aggregate kind/status counters, and retained-capacity
  accounting while leaving MOPP/CMSD readiness, authoring, and CGID behavior
  unchanged. Schema-3 public diagnostics expose aggregate counts only; wrappers,
  units, transforms, Havok queries, scene membership, and native equivalence
  remain explicit Unknown/unsupported boundaries. Added bounded
  `--catalog-only` output for the documented stock census: 1,896 direct
  primitive owners (1,719 serialized-ready) across 362 boxes, 18 spheres, 214
  capsules, and 1,302 convex-vertices records. See ADR-0026 and the pinned
  Nifly evidence note. Catalog-only parsing now rejects all three private
  output options before plugin requirements, private-path validation, or heavy
  work; CLI regression coverage exercises separated and `=` forms with no
  private output creation.
- Carried the exact primitive catalog through the immutable collision-authoring
  inventory as a separate serialized-catalog status dimension. Assets,
  owners, and references now retain bounded raw chain-status plus separate
  serialized-catalog status/blocker/error/kind metadata and aggregate
  ready/non-ready/kind counters without copying primitive payloads or changing
  CMSD/MOPP behavior. The intentional `unsupportedConstraints` decoder result
  retains its typed chain and counts as typed but not serialized-ready; all
  other primitive failures are chainless, and CMSD-only statuses are rejected
  transactionally. At that checkpoint the public selection event was schema 4
  (superseded by schema 5 for demand-filtered authoring below), while
  catalog-only remains schema 3. Focused fixtures cover all four kinds,
  constrained-chain
  propagation, missing/ambiguous/unavailable cases, deterministic storage,
  malformed catalog accounting, and production private-manifest serialization.
  No conversion, transform, scene, query, or generation readiness is implied.
- Closed the native REFR review boundary: public summarization now projects
  only the approved nested sample schema, canonicalizes the
  `(order,signs,transpose)~(reverse(order),-signs,!transpose)` aliases, and
  requires exact matrix bits plus independent X-only shape evidence.
- Added conservative range-level control-flow completeness for target and
  direct-callee code (`E9`/`EB`, `FF /2`, `FF /3`, `FF /4`, `FF /5`, and
  truncation), wired its pure classifier into the plugin and CTest with
  non-elidable Release checks, and hardened the isolated runner with
  descriptor-backed no-follow private copies/writes, launch-boundary identity
  revalidation, and randomized quarantine cleanup.
- Added the explicit `--legacy-schema-1-partial` summarizer import. It accepts
  only the bounded archived schema-1 shape, projects it in memory to
  `partial-code`, and reproduces the corrected archived digest without
  opening a promotion path. Cleanup now leaves residue on detected namespace
  replacement; adversarial same-UID concurrent mutation remains outside the
  guarantee.
- Tightened existing private Address Library files from `0644` to `0600`;
  capture roots/files were already `0700`/`0600`, and unrelated runtime
  executable bits were preserved. Archived runs 7-9 can only be migrated as
  partial evidence; no live capture was attempted while an unrelated Skyrim
  process was running.

## 2026-08-20

- Bumped `GrassOracle` to `0.3.43` and added the opt-in
  `GRASS_ORACLE_MODE=refr-transform` capture. It resolves CommonLibSSE-NG
  `TESObjectREFR::GetTransform` Address Library ID 19753 only at audited
  Skyrim 1.6.1170 RVA `0x2E8890`, requires an exact loaded unwind interval,
  and records bounded native transform float bits from loaded references
  without retaining raw code publicly.
- Added the private isolated transform runner and strict three-run analyzer.
  The analyzer rejects wrong runtime/hash, bad bounds, missing/duplicate or
  inconsistent runs, incomplete samples, and raw-code fields; it tests Euler
  order/sign/transpose candidates and leaves the diagnostic placement
  convention unchanged until a unique native gate is satisfied. The bounded
  code scan also fails the completeness gate for unresolved direct or indirect
  calls. Samples are restricted to the fixture CELL and selected by lowest
  FormID; dynamic ACHR records are excluded so actor movement cannot change
  repeated samples. Focused
  parser/summarizer tests pass; no native transform evidence is promoted yet.
  Private runs 7-9 are archived schema-1 repeats with normalized semantic
  SHA-256 `515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
  Conservative migration to the corrected schema marks control-flow evidence
  partial (normalized SHA-256
  `1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`). The
  corrected comparator reports one admissible equivalence class with two
  aliases, no X-only input, and no exact class. The promotion gate remains
  closed; an unrelated live Skyrim process blocked fresh corrected captures
  and was not touched.

## 2026-08-20

- Bumped `GrassOracle` to `0.3.42` and captured the exact Skyrim `1.6.1170.0`
  Soul Cairn LAND initializer range (Address Library ID 18788,
  `0x2ACF00..0x2AD0E0`) plus only direct callees with complete audited bounds.
  The capture proves default-height writes to all four relative-height planes,
  `[0,0,127]` packed normals, white colors, zero percent planes, explicit
  allocation extents, CELL coordinates, and base-height initialization. Raw
  bytes remain only under ignored `captures/private/`.
- Added a strict, exact-contract primary-LAND initializer for the four pinned
  Dawnguard Soul Cairn LAND/CELL pairs. It accepts source-plugin encoded IDs
  only when winning LAND/CELL/WRLD provenance is canonical Dawnguard and the
  effective WRLD DNAM/WNAM/PNAM state is exactly `+0.0f`/`0x0000003C`/
  resolved `Skyrim.esm:00003C`/`0x0004`, in addition to the exact key,
  coordinate, layer, flag, and absent-plane guards. Winning overrides and
  unsupported variants fail closed. Focused tests cover all four tuples,
  provenance/WRLD-state/near-miss rejection, and no-mutation failures.
- The private Address Library source override is constrained to the project
  runtime/private overlay with canonical-path and SHA-256 gates; the isolated
  runner does not read or modify the user's final modlist path.
- Standard and pinned-LZ4 offline builds/tests pass (28/28 each). The five-base
  master compile moves the four former `missing-height-data` cells to ready
  output: 52,183 ready, zero failed; non-target placement fields are unchanged
  against the pre-fix baseline.

## 2026-08-20

- Added the bounded `NifCollisionOwnerAttachment` diagnostic. The catalog now
  retains validated root-to-owner AV paths with per-owner/catalog path caps;
  the separate index evaluates each local CMSD asset once in catalog order
  under an explicitly project-normalized binary64-composition/binary32-output
  convention. It preserves keys, ordered triangles, exact output AABBs,
  semantic blockers, deterministic geometry digests, and actual retained
  capacities. The opt-in private collision-asset manifest reports path and
  normalized status metadata; public schema-2 aggregate JSON and membership,
  provider, compiler, and CGID behavior remain unchanged. See ADR-0023 and
  the owner-space research note/experiment. Native/world/scene/query
  equivalence remains Unknown.
- Verified the owner-space correction with the focused catalog/inventory/
  attachment tests and both standard and pinned-LZ4 26-test CTest matrices;
  CLI help/version and missing-plugin private-output safety smokes passed.
- Final hardening preserves the OR of semantic blockers across ambiguous owner
  failures, validates inventory/catalog asset identity before attachment joins,
  reports complete path status on ready rows, accounts defensive path-error
  string capacity, and gates owner-space evaluation behind the opt-in private
  asset manifest. The default public execution boundary is unchanged.

- Added the bounded clean-room CMSD-local geometry decoder. It deterministically
  expands parsed `bigTriangles`, quantized chunk vertices, alternating strips,
  and flat remainder triples into normalized local-space triangles with stable
  caller-supplied body identities. Checked counts/indices/finite values,
  non-degenerate validation, aggregate input-element/byte caps before deep
  scans, all-or-nothing preflight, explicit non-sentinel transform/reference
  rejection, and allocation/resource failures are covered by a new focused C++
  target. This is not native Havok/MOPP/world/query readiness and
  is not wired to the CLI or asset providers; see F-101, the local-geometry
  research note, and ADR-0019.
- Added the explicit metadata-only `--diagnose-process-ownership` runner mode
  and bounded `tools/diagnose_process_ownership.py` census. It verifies the
  held/hash-checked overlay image, exact device/inode and offset-zero mapping,
  canonical Proton prefix variables, launcher UID/start-time/pidfd identity,
  and bounded global `/proc` process/thread/session/process-group/cgroup/parent
  relations without reading process memory or code bytes. Its private
  `ProcessOwnership.json` result is transactionally create-new and records
  `no-exact-match` rather than weakening the capture observer to a name match.
  Two pre-fix launches failed before producing a census result due bounded
  parser defects: one rejected an unrelated deleted mapping and one rejected an
  unrelated map with an out-of-range (>uint32) offset. The post-fix run
  completed with 173 samples, no file-backed exact image inode match, zero
  exact image observations, zero candidates, and 4,157 bounded churn skips. No loaded bytes
  or ownership relation was promoted; the smallest next design remains a
  runner-owned kernel ownership primitive. Synthetic census and mode tests pass.
- Hardened the census boundary after review: `/proc` enumeration and reads are
  streamed with limit+1 checks, sample-wide PID/thread/child/map/metadata and
  deadline budgets, explicit capped/inconclusive status, full launcher and
  candidate identity revalidation, and actual intermittent-match sample
  indices. Added synthetic cap/race/stability coverage and a signal-after-
  metadata cleanup lifecycle regression (`tools/diagnose_process_ownership.py:1-1057`,
  `tests/test_diagnose_process_ownership.py:1-502`,
  `tests/test_oracle_ownership_cleanup.sh:1-55`). Observer-ready metadata is
  retained only after final runner success; abnormal exits remove it. This
  hardening was not used to rewrite the historical ownership-census-03 evidence.
- Added the deterministic normalized-triangle collision geometry/BVH milestone:
  finite binary32 inputs, explicit AABBs and stable identities, deterministic
  split/tie/leaf ordering, binary64 internal arithmetic, bounded fail-closed
  build/query state, unknown-by-default endpoint/backface policies with an
  explicit normalized factory, invalid-policy rejection, and hit-heavy BVH vs
  brute-force differential tests. This is a reusable geometry primitive only;
  it makes no native NIF/Havok/MOPP, scene-membership, filter, phantom,
  endpoint/backface/coplanar, or NGIO-equivalence claim. See
  `docs/research/offline-collision-bvh.md` and pinned NGIO commit
  `cae68b63291b221dc79d36dc2751da35735c3ed6` / CommonLib commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Added the synthetic, runtime-independent NGIO collision/cliff scene-query
  adapter. Confirmed source control flow is encoded against explicit provider
  facts: owner CELL phantom queries versus active CELL ray/support queries,
  ordinary filtering, strict min-fraction/max-Z reduction, cliff relocation,
  false-cliff recheck, visual-shape rules, and persistent fit-to-slope state.
  Settings collections are owned, provider/body work is bounded and sorted, and
  unknown endpoint/backface/native scene semantics remain fail-closed. The
  adapter is not wired as a production default and makes no native
  NIF/Havok/MOPP or engine-equivalence claim. See
  `docs/research/ngio-offline-scene-query.md` and ADR-0018, pinned to NGIO
  `cae68b63291b221dc79d36dc2751da35735c3ed6` and CommonLib
  `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Added the deterministic `NormalizedCollisionSceneProvider` ray adapter. It
  deep-owns canonical scene identities, normalized triangles, and sorted body
  metadata; distinguishes unbuilt/unknown scenes from explicit empty scenes;
  builds bounded CollisionBvh instances all-or-nothing; preallocates one
  bounded query workspace; and maps stable hit/body records into the accepted
  NGIO scene-query seam. Phantom, texture, visual-shape, native scene
  membership, endpoint/backface equivalence, and NIF/Havok/MOPP conversion
  remain explicit unsupported boundaries. See the dedicated provider note and
  ADR-0020, with source pins to NGIO
  `cae68b63291b221dc79d36dc2751da35735c3ed6` and CommonLib
  `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Added a runner-controlled, opt-in external loaded-memory observer for the
  exact scaled `GetContainer` target at RVA `0x0B21760`. The runner passes the
  launcher's expected UID/start-time immediately after spawn; the observer
  retains a root pidfd where available and revalidates that identity across
  every bounded process/thread traversal. It also validates both canonical
  Proton-prefix variables when supplied, candidate PID identity, executable
  SHA-256/device/inode identity, one wholly contained readable/executable
  mapping, and a fixed read-only `/proc/<pid>/mem` window. Private artifacts are
  published only through held no-follow directory FDs using create-new mode-0600
  files, post-write checks, fsync, and exact rollback; they are never emitted by
  the plugin. Decoder control flow now uses a positive ordinary-instruction
  allowlist with strict branches/near returns, and observer termination is
  bounded TERM-then-KILL. The three earlier `final7-0-*` attempts predate these
  hardening changes and remain invalid/non-evidence. One post-hardening retry
  still failed closed with an explicit zero-candidate diagnostic and no window
  artifacts. No loaded bytes, complete leaf semantics, constructor/destructor
  path, child, ownership, MOPP, or compressed-mesh claim is made. A runner-owned
  PID handoff/supervision change that preserves these gates remains the smallest
  safe next step; matching a process by name alone is prohibited.
- Bumped the development probe to `GrassOracle 0.3.41` and added a schema-4,
  collision-only loaded-code evidence boundary. For the exact scaled root and
  returned container vtable, the probe records only ASLR-normalized bounded
  ranges when Windows x64 runtime-function metadata (`RtlLookupFunctionEntry`)
  supplies an exact executable span; it never guesses a function end, calls an
  unknown container virtual, or reads a child/layout field. The probe never
  writes loaded code: `raw_dump_written` is permanently `false`, and the
  runner has no dump-directory or dump-hash plumbing. In six
  fresh isolated runs (three per selected private input), the GetContainer
  target had no runtime-function range and the returned container was not
  retained as an in-module identity, so no code range was promoted. Exact-three
  summaries remain unsupported/non-ready and document this blocker; no loaded
  bytes, constructor/destructor path, child offset, ownership, MOPP, or
  compressed-mesh claim is made. Synthetic C++/Python tests cover bounded range
  and schema-prefix validation. Added a synthetic-testable bounded PE32+
  exception-directory checker; it reproduces `pdata_entries=120080` and zero
  coverage for accessor RVA `0x0B21760` without retaining executable bytes.
- Added a bounded static PE evidence packet for the exact native
  `hkScaledMoppBvTreeShape` vtable. The audited `SkyrimSE.exe` hash remains
  `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`;
  on-disk RVA `0x19f2438` maps to the 15 target RVAs already reproduced by
  runtime captures, and its strict MSVC x64 complete-object-locator/RTTI
  hierarchy names the scaled type and six bases. The executable's target
  windows are packed and do not provide trustworthy function bodies on disk, so
  no constructor, object size, child offset, scale field, or ownership relation
  is promoted. The smallest
  decisive next evidence is a bounded loaded-code capture of the relevant
  constructor/destructor/accessor path in a controlled process.
- Bumped the development probe to `GrassOracle 0.3.40` and extended the
  direct-Demand collision boundary to invoke the pinned inherited
  `hkpShape::GetContainer` slot only after exact scaled-MOPP identity. The
  returned container pointer is retained as bounded partial evidence, with
  checked module-relative vtable normalization and no scaled-object cast or
  child-layout read. Six fresh isolated runs (three per selected private
  input) reproduced the same `hkScaledMoppBvTreeShape` root and the same
  unmatched container vtable RVA `0xEE6360`; both groups remain
  `unsupported-type`. The concrete container type/child ownership and
  post-processing boundary remain Unknown. Collision capture schema is now 3,
  and synthetic C++/Python tests cover the new boundary and partial-record
  validation.
- Bumped the development probe to `GrassOracle 0.3.39` and added bounded
  identity-only capture for the previously unidentified native `kMOPP` root.
  Across two selected inputs and three fresh processes each, the exact vtable
  matched headerless Skyrim-specific `hkScaledMoppBvTreeShape` (AE Address
  Library ID `240701`), with module-relative target summaries and bounded MSVC
  RTTI type/base metadata. No headerless layout cast was added; all captures
  remain `unsupported-type` and non-ready. Collision schema 2 rejects old
  schema-1 groups rather than comparing incomplete identity fields. A fourth
  group-0 repetition with a differing diagnostic `collision_flags` was retained
  as an invalid private diagnostic and excluded from mapping claims.
- Added a parser-neutral exact vtable-RVA matcher with project-authored
  exact/miss/invalid-candidate tests; runtime identity selection now uses that
  bounded helper after module-range normalization.
- Hardened identity capture to require strict MSVC x64 RTTI locator/class-
  hierarchy signatures, absolute in-module locator pointers, self-RVA
  agreement, non-ambiguous candidate matches, and explicit bounded-prefix
  termination. The Python summarizer independently recomputes the canonical
  target-prefix digest and rejects forged or non-lowercase values.
- Hardened the direct-Demand evidence boundary: the isolated runner now
  requires a new canonical `captures/private` child, verifies fresh-prefix,
  overlay, and Documents containment, hashes source/overlay plugin and Address
  Library copies before and after capture, and rejects a `ready` status. The
  summarizer requires exactly three logs, independently compares bounded
  normalized fields, and has project-authored Python coverage for malformed,
  truncated, forged-digest, status, and agreement cases. Ready capture
  validation now requires native rigid-body vtable evidence and full typed
  object-span readability; `body_user_data_null` remains diagnostic rather than
  an attachment gate.
- Added an opt-in `GrassOracle 0.3.38` collision-loader probe and isolated
  runner. The probe accepts exactly one validated private relative mesh path,
  calls the pinned production `RE::BSModelDB::Demand` relocation
  `RELOCATION_ID(74040,75782)` after `kDataLoaded`, retains the returned root,
  and records bounded type/link/count/digest evidence without attaching the
  graph or executing Havok/MOPP queries. Six final sequential fresh-process
  runs (three per selected private serialized-ready asset) reached an
  unattached root, one collision owner, and an `hkpRigidBody`, but both
  reported runtime shape type `kMOPP` without a matching pinned concrete/base
  vtable and therefore failed closed as `unsupported-type`. Repetitions agree
  per input; no native field mapping is promoted. The default grass probe path
  is unchanged and no proprietary bytes or paths were added.
- Added the explicit `offline_nif_collision_asset_select` diagnostic and
  parser-neutral `BuildNifCollisionAssetRequests` boundary. It joins the
  first-reference-ordered winning generic-model inventory to live winning
  records with duplicate/provenance checks and bounded request storage, then
  feeds the existing ordered NIF collision catalog. Public output is aggregate
  NDJSON; detailed paths, provenance, hashes, and serialized field summaries
  are emitted only to an explicitly requested ignored private manifest. The
  selector now fails closed on missing decoded model data or provenance and
  requires positive reference counts with strictly increasing first-reference
  ordinals. Project-authored selector tests cover ordering, status filtering,
  empty and aggregate limits, duplicate bases, missing winners, malformed
  snapshots, reference invariants, and provenance/type disagreement. A
  read-only pinned-LZ4 stock pass found 12,185 model requests,
  8,141 distinct assets, 8,135 decoded assets, six missing assets, 7,917
  collision owners, and 5,722 serialized-ready owner chains. At this
  selector-only stage no native loader seam was established or runtime
  launched; the later direct-Demand capture is recorded in the first entry.
  Conversion, triangles, Havok, scene membership, attachment, MOPP execution,
  and query behavior remain unknown.
- Completed a controlled pinned-LZ4 stock two-master end-to-end validation of
  `--resume-identical` using only explicit `Skyrim.esm`, `Update.esm`,
  `Skyrim - Meshes1.bsa`, and `Skyrim - Meshes0.bsa` inputs. Create-new produced
  15,648 files and 438,678,257 bytes; all-existing resume reused every file
  with zero writes; a byte-mismatch run failed before publication; and a
  one-missing-leaf run published exactly one file and restored the baseline
  manifest. Complete four-worker inspection byte-round-tripped all 15,648
  files. This validates the offline CLI policy only, not native resume or
  collision behavior.
- Added the explicit `--resume-identical` generation policy. Resume preflight
  compares every existing planned CGID against the canonical bytes with bounded
  exact-file comparison, rejects mismatches and unsafe/stale/case-conflicting
  inventory before any write, and revalidates reused leaves after deterministic
  repeat assembly. Missing leaves use the existing create-new atomic primitive;
  reused files have separate progress/counter fields. This is a deliberate
  offline safety policy, not a claim about native Skyrim resume behavior or
  hostile-race-proof filesystem handles.
- Extracted a testable, parser-only control boundary for `offline_compile_plan`.
  Successful `--help`/`-h` and `--version` are human-readable no-I/O control
  paths using the configured `OfflineGrassCore` version; execution parsing still
  emits one schema-1 error object on failure. The boundary preserves option
  ordering, generation/source constraints, strict numeric validation, and exact
  provenance for both the corrected and historical max-grass CLI spellings.
  Project-authored direct contract tests cover the complete option surface and
  plugin boundary. This changes no generation, collision, scene, or GUI claim.
- Completed the bounded immutable NIF collision-asset catalog. It canonicalizes
  and deduplicates caller-supplied winning base/model requests in first-request
  order, honors explicit asset-source precedence with one read per distinct
  path, retains provenance/digest/directory/graph/root/reachable metadata, and
  enumerates every reachable AV collision owner with its localized serialized
  chain outcome. Empty provider lists, canonical path limits, duplicate and
  unsafe requests, incomplete unrelated graph branches, malformed/missing/read
  failures, semantic blockers, deterministic counters, and aggregate output
  limits are covered by project-authored synthetic tests. This remains a
  serialized catalog prerequisite only: no triangles, Havok conversion, scene
  attachment, MOPP execution, query, CLI, or GUI readiness is claimed.
- Hardened the shared ordered asset resolver so an unknown provider status is a
  terminal read error instead of an implicit miss to a lower-priority source.

## 2026-08-17

- Hardened the relational NIF graph with an eight-MiB aggregate decoded-
  metadata budget covering fixed graph state, every counted reference array,
  traversal scratch space, and incomplete-reference rows. Allocation failure
  is now an explicit result, and a synthetic multi-array fixture proves that
  individually valid counts cannot amplify memory across the graph.
- Added exact bounded raw decoding for all seven stock-reached opaque SSE node
  suffix families. Strict truncation/trailing/finite-float/reference tests pass;
  auxiliary multibound and switch-selector fields remain outside topology. A
  bounded stock pass made all 8,135 found NIF graphs relationally ready while
  retaining explicit runtime node, collision, and scene-semantic boundaries.
- Added an exact owned serialized decoder for the dominant root-attached SSE
  collision-object/rigid-body/MOPP/compressed-mesh chain. It internally binds
  the owner to the same relational directory, retains pointer-versus-child
  roles and all raw CMSD/MOPP data, enforces strict bounds/types/extents and
  aggregate storage policy, and exposes mandatory semantic blockers rather
  than triangles or query claims. Synthetic tests and a read-only 8,135-file
  stock pass completed; 5,108 root chains were serialized-ready.
- Confirmed the exact canonical-SSE serialized layouts, version gates, and
  reference roles for the dominant compressed-MOPP collision chain. Documented
  the serialized-versus-runtime width/layout mismatches, kept loader conversion
  and Havok interpretation explicitly unknown, and designed a bounded isolated
  loader-conversion capture. No parser, asset read, or runtime launch occurred.
- Audited all 68 coordinate-ambiguous physical CELL buckets. They form 34
  valid `(WRLD,0,0)` pairs, each with one persistent/group-8 CELL and one
  ordinary/group-9 CELL; all scanner contexts and ownership validate. Fourteen
  LANDs name ordinary CELLs exactly, but coordinate-only selection and
  persistent runtime attachment remain blocked pending a focused capture.
- Added a bounded immutable NIF relational scene graph over the validated block
  directory. It decodes the common prefix for all 43 registered NiAVObject
  descendants, child/effect arrays for all 19 registered node types, and five
  exact node suffixes including `NiBone`. Parent/reachability edges derive only
  from child arrays; strict root, parent, cycle, transform, reference, and
  incomplete-layout statuses fail closed. The initial 8,135-file stock pass found
  7,504 relationally complete files and 631 explicitly incomplete files behind
  1,189 reachable opaque node suffixes; no collision payload is interpreted.
- Integrated the enable-state graph, physical-reference index, and raw RNAM
  occurrence index into the read-only load-order diagnostic. It now fails on
  construction/decode errors and prints exact authoring counters, storage, and
  blocker/status totals without wiring CompilePlan or claiming scene readiness.
  The two-master stock run completed successfully with all unresolved
  attachment, enable-state, coordinate, and RNAM boundaries still explicit.
- Added an immutable compact RNAM occurrence index over resolver-bound raw WRLD
  definitions and winning-record identities. Fixed-width rows preserve every
  definition, block, occurrence, signed coordinate, source ordinal, and source
  duplicate flag in input order while reporting explicit target failures and
  coordinate-mismatch filter candidates without merging or attaching them.
- Added an immutable physical-reference authoring index with exact bound-
  snapshot and complete-inventory guards, strict dense CELL/WRLD/coordinate
  identity, deterministic 44-byte direct-reference rows, exact storage/counter
  reporting, and explicit local/global uncertainty blockers. Exterior RNAM,
  group-8/group-10 attachment, and XESP runtime state remain unconditionally
  fail-closed; the index makes no collision-scene membership claim.
- Added deterministic read-only CELL-bucket iteration and effective per-CELL
  blocker counters to the physical index, allowing diagnostics and future GUI
  progress to inspect exact blocked-cell coverage without weakening lookup
  identity or scene-readiness policy.
- Added a clean-room parser-neutral directory for canonical SSE NIF
  `20.2.0.7`/user `12`/stream `100`. It validates bounded header, type/index,
  size, string, group, block-extent, and exact multi-root footer framing and
  returns immutable metadata plus exact non-owning block spans without decoding
  node or collision payloads. Project-authored malformed/truncation fixtures
  pass in the complete exact four-job build. A later read-only check decoded all
  8,135 found F-077 stock NIFs with zero directory error or inventory mismatch.
- Hardened CELL decoding to reject duplicate singleton DATA, XCLC, and XCLW
  subrecords instead of silently selecting the final value. Focused synthetic
  tests cover all three duplicates; the exact four-job build passes all tests.
- Completed a read-only collision-block inventory over all 8,141 distinct model
  paths selected by the 12,185 decoded stock generic bases. Explicit Meshes1/
  Meshes0 resolution found 8,135 paths, retained six misses, structurally
  validated every found NIF, counted 22 `bhk*` block types and 86 co-occurrence
  signatures, and identified the dominant compressed-mesh chains. Added only
  evidence documentation; no collision parser, asset extraction, or runtime
  launch occurred.
- Added an immutable XESP authoring-graph inventory over decoded active placed
  references and the compact winning-record index. It preserves raw initial-
  disable and XESP declarations, classifies every parent target, and resolves
  arbitrarily deep chains/cycles iteratively without exposing runtime-enabled
  or collision-inclusion state.
- Confirmed that runtime large-reference membership accumulates WRLD RNAM across
  definitions before duplicate/containing-cell filtering, with SolitudeWorld as
  a bounded stock check; exact merge order and attachment remain experimental.
  Audited XESP as a distinct runtime enable graph and documented why NGIO's
  already-attached Havok query cannot be replaced by a plugin-only XOR filter.
- Added an immutable compact winning-record index for physical-scene lookups.
  It interns plugin names once, stores each sorted winner in a validated 20-byte
  row, distinguishes missing/live/deleted records, retains type and source
  provenance, rejects duplicate keys or invalid snapshots, and exposes storage
  metrics. A 100,000-entry synthetic benchmark and dedicated tests were added;
  diagnostic reference/base lookup now shares the index, while scene and
  CompilePlan integration remain unchanged.
- Bound shared winner indexes to the exact normalized resolver context and
  verified every winner FormKey against its source record. Same-sized indexes
  and resolvers from different load orders now fail as a snapshot mismatch.
- Added an opaque 32-bit `WinningRecordId` for allocation-free identities in
  later physical-scene rows. Successful lookups return the deterministic dense
  ID, missing lookups return none, and unrepresentable entry counts fail.
- Added a winner-deduplicated base-object definition inventory with first-use
  and winning-record provenance, required signed `OBND`, a strict optional
  `MODL` decoder for the exact 23 generic-model REFR base types, explicit
  ARMO/no-model/NPC categories, and fail-closed malformed, unsupported,
  missing, and deleted statuses. Dedicated synthetic tests cover all type
  gates and override/dedup behavior; no scene or generator wiring was added.
- Reused the existing winner/resolver snapshot in the diagnostic reference and
  base-object inventories and reserved only actual placed winners. The stock
  two-master scan retained identical reference results while reducing peak RSS
  from about 819 MiB to 725,080 KiB, and now reports 15,970 unique bases with
  explicit model/schema outcomes.
- Split payload FormID handling from the pinned injected-record fallback:
  payload links now reject indices outside their full/small source context,
  while record headers retain current-plugin fallback. Scene queries are bound
  to explicit WRLD+CELL+coordinates and pass grass FormKeys non-owningly in the
  candidate hot path.
- Added a strict raw per-definition WRLD `RNAM` decoder with plugin/record and
  subrecord provenance, signed grid coordinates, exact count/size validation,
  and lossless duplicate occurrence flags. A read-only Skyrim.esm-plus-
  Update.esm audit decoded all 50 source WRLD definitions and retained their
  11,333 blocks and 193,930 entries without assigning runtime merge,
  filtering, or attachment semantics.
- Advanced `OfflineGrassCore` to `0.2.1` for the fail-closed scene-query and
  placed-reference inventory prerequisites; the collision CLI itself remains
  intentionally unavailable until a complete immutable scene provider exists.
- Added lossless REFR/ACHR decoding, CELL child-group provenance, and a resolved
  winning placed-reference inventory with explicit tombstone, malformed,
  unresolved, missing/deleted-base, and invalid-base statuses. The stock
  two-master audit resolved 712,929 active entries, retained 93 deletions, and
  surfaced one official REFR-to-SPEL schema exception.
- Hardened placed-reference indexing order so WRLD/CELL ownership is resolved
  and type-validated before NAME base classification. Missing, deleted, or
  invalid bases now retain trustworthy normalized physical-owner provenance,
  and every inventory entry carries its compact winning-record identity.
- Landed the fail-closed post-slope/pre-tail scene-query core seam. GRAS `OBND`
  now decodes signed minima/maxima into each candidate; the core distinguishes
  unchanged, rejected, relocated, unsupported, and failed queries with exact
  counters, validates changed-Z/finite-unit-normal relocations, and makes every
  successful relocation intrinsically fit to slope. The CLI remains explicitly
  `primary-terrain-only`. Documentation also corrects output policy: stale and
  case-conflicting CGIDs are rejected in both create and replacement modes.
- Mapped the pinned NGIO collision/cliff state machine at Skyrim RVA
  `0x203E74`, including owner-versus-active CELL scene selection, collision
  layers and form/shape filters, false-cliff recheck, support-ray rules,
  persistent `GrassParam::fitsToSlope` mutation, and the exact global-RNG
  consequence of rejecting before the three-draw accepted tail. Added a focused
  research note, bounded runtime experiment, and ADR-0015 requiring a
  fail-closed post-slope/pre-tail scene-query seam.
- Advanced `OfflineGrassCore` to `0.2.0` and exposed complete primary-LAND
  generation through `offline_compile_plan --generate-grass`: explicit ordered
  loose/BSA assets, encountered-model geometry resolution, whole-run semantic/
  filename/size preflight, deterministic reassembly cross-checks, exact
  progress/ETA/size events, and validated atomic no-clobber publication.
- Hardened generation review findings before handoff: omitted LANDs now block
  output; both write modes reject unsafe, stale, and case-conflicting leaves
  before any write;
  collisions use a Windows-compatible ASCII-folded namespace; repeat assembly
  compares canonical encoded-file digests; direct failures and blocked cells
  are separate; incomplete estimates become null; plugin and resolved-NIF
  snapshots emit SHA-256 provenance; and zero-type files require explicit
  `--allow-unverified-empty-cgid` opt-in.
- Completed the final audited Skyrim-free 0.2.0 stock run. Skyrim.esm plus
  Update.esm produced 15,648 strict CGIDs totaling 438,678,257 bytes in 19.70
  seconds;
  all files independently decoded and round-tripped. The controlled Tamriel
  file matches every oracle byte except 36 bytes in nine native-uninitialized
  Rock triangle-total words, which the offline writer sets to canonical zero.
- Verified whole-run no-clobber preflight: rerunning into the populated output
  refused all 15,648 destinations, attempted zero writes, returned nonzero, and
  preserved the controlled file hash.
- Added a bounded parser/factory for repeatable explicit `loose=<Data>` and
  `bsa=<SSE v105 archive>` asset sources in caller-defined highest-to-lowest
  order, with stable provenance names, whole-list path preflight, no automatic
  profile discovery, and temporary synthetic loose/BSA tests.
- Added an explicit safe `Grass` output-run boundary: absolute exact-name path
  validation, symlink/non-directory rejection, final-directory-only creation,
  default no-clobber or explicit per-file replacement, and cumulative
  attempted/published/failed/byte counters. Focused temporary-directory tests
  prove unrelated existing cache content is never recursively deleted.
- Added a clean-room, metadata-only SSE NIF parser for block-zero `NiNode` or
  serialization-identical stock `BSFadeNode` roots and their exact
  `childRefs[0]` inline `BSTriShape` geometry. It returns explicit root/type/
  block/count metadata, rejects malformed or unsupported layouts, and links no
  NIF library.
- Added an ordered grass-geometry catalog that resolves winning GRAS model
  paths through caller-supplied asset sources, retains source provenance, and
  feeds exact triangle/vertex counts into logical CGID assembly metadata.
- Privately validated the complete BSA/LZ4/NIF seam over Skyrim.esm plus
  Update.esm: all 25 distinct winning model paths resolved from `Meshes1`, all
  25 parsed as `BSFadeNode` root plus first-child `BSTriShape`, and RockGrass
  returned the independently known 54-triangle/47-vertex pair. No assets were
  extracted or retained.
- Made explicit grass-settings inputs reproducible from one bounded file-handle
  read: shrink/growth detection, exact parsed byte counts, dependency-free
  SHA-256, ordered load metadata, and `settings-input` NDJSON byte/digest
  fields. Standard vectors, immutable-snapshot, size-limit, and deterministic
  trailing-byte tests pass.
- Audited the four Soul Cairn missing-VHGT placement failures to their exact
  winning CELL/LAND/WRLD records. Captured IDs `13344`, `18754`, and `18763`
  rule out arbitrary neighbor and descriptor-failure fallback for in-bounds
  queries; exact loaded height/base/auto-normal initialization remains bounded
  behind ID `18788`, with a minimal capture experiment documented. The
  compiler continues to report `missing-height-data` explicitly.
- Added a strict read-only Skyrim SE BSA-v105 asset source for named mesh
  entries: bounded header/folder/file/name tables, default/XOR-flipped
  compression, embedded names, exact uncompressed reads, optional pinned
  LZ4-frame decode, archive provenance, and malformed/collision tests using
  only project-authored synthetic archives.
- Privately validated the BSA index against the project-owned stock archives:
  RockGrass is absent from `Meshes0`, resolves by name in `Meshes1`, and the
  no-LZ4 build stops with an explicit compressed-entry error without extracting
  or returning partial bytes.
- Exercised the LZ4-enabled BSA branch privately with signature-verified Fedora
  1.10.0 headers and the matching runtime. RockGrass decoded entirely in memory
  to 2,501 bytes and exactly matched its previously recorded SHA-256; all
  temporary packages, headers, harness files, and decoded bytes were removed.
- Advanced `OfflineGrassCore` to `0.1.9` with a lossless base-LAND cell
  compiler. It preserves exact anchor/parameter/candidate/RNG order, caches
  reconstructed VHGT once per active cell, applies surface/water/slope gates,
  and emits every ordered parameter batch without applying stock Skyrim's
  lossy staging overflow behavior.
- Added opt-in `offline_compile_plan --compile-base-land` placement events and
  exact logical payload counts. Skyrim plus Update compiled 88,939,406
  candidates into 13,600,394 instances in about five seconds with all 15,648
  cells ready. Loaded IDs `18703`/`18758` prove the 101 malformed official LTEX
  references are last-write null slots skipped before parameter capacity, so
  they remain diagnostics without becoming false failures. The controlled Tamriel
  cell produced 7,781 instances; all seven
  type IDs, order, quadrant totals, and packed-word digests match the captured
  CGID exactly.
- Hardened the NDJSON CLI boundary: option/settings preflight failures now emit
  terminal `error` events, missing LAND context/coordinates emit explicit
  `landscape-failure` events and force a nonzero compile result, plan-only mode
  does not apply placement-only setting ranges, compile-stage ETA stays `null`
  until representative work exists, and completion aggregates unresolved
  texture cells/layers and omitted landscapes.
- Closed the unresolved LAND-texture placement policy from loaded code: a
  missing nonzero LTEX writes null, never the literal-zero ATXT default; base
  and alpha null slots are skipped before GNAM traversal or parameter counts,
  while LAND loading continues with its bad-record diagnostic.
- Added explicit-only grass settings parsing and CLI overrides for the exact
  `[Grass]` keys, including Skyrim's `iMaxGrassTypesPerTexure` typo. Inputs use
  deterministic caller order with per-setting provenance and never discover or
  modify Steam, Proton, Fluorine, or mod-manager profiles.
- Added a canonical little-endian FNV-1a diagnostic over packed instance words
  to both logical placement summaries and the strict CGID inspector, enabling
  direct payload-order comparison without exposing private fixture bytes.
- Added a pure logical-to-CGID assembler that requires resolved per-GRAS mesh
  counts, applies NGIO's 128 KiB duplicate-type threshold, rejects rather than
  dropping any batch that cannot fit the native 256 KiB staging buffer, uses
  exact mesh capacity/quadrant grouping/bounds, and requires an explicit
  canonical-zero triangle-total policy.
- Added the parser-neutral asset boundary: secure ASCII-folded GRAS MODL
  normalization below `meshes/`, ordered first-wins sources with explicit
  provenance, in-memory fixtures, and a case-insensitive Data-style loose-file
  index that rejects folded collisions and ignores symlinks. NIF decoding
  remains explicitly outside this slice; the separate BSA-v105 source now
  supplies archived bytes through the same boundary.
- Added the exact effective LAND grass-texture layout and ordered per-anchor
  parameter selection: last BTXT/ATXT slot assignment, fixed quadrant/base/alpha
  traversal, ordered duplicate GNAM links with source provenance, the alpha-byte
  activation gate, inclusive per-texture cap, and hard 16-parameter cap.
  Compile-plan events now expose overwrite, inactive, selected, and capped
  counts while labeling their sort as deterministic offline scheduling.
- Corrected the grass loader from Address Library ID `15382` to `15383` and
  completed exact CGID aggregation: first-shape type order, 16-parameter patch
  cap, quadrant flushes, mesh-derived group capacity, sequential splits,
  universal 30-unit bounds, empty-group behavior, and NGIO duplicate-shape
  handling. Added pure capacity/batching helpers and focused RockGrass tests.
- Ran temporary read-only `GrassOracle 0.3.43`/`0.3.44` captures for exact
  batching, LTEX/LAND load, neighboring-surface, and capacity leaf bodies; both
  retained the canonical placement digest. Restored `0.3.37`, rebuilt it with
  exactly four jobs, reran it without NGIO, and reconfirmed the digest.
- Added exact primary owning-LAND flags-5 surface composition: triangle height,
  selected VNML for both normal outputs, selected VCLR or confirmed opaque
  white, inclusive maximum borders, and an owning-first exact neighboring-LAND
  flags-5 normal resolver with explicit missing-data statuses (ADR-0009).
- Identified RVA `0x1FD88C0` exactly as ordinary INI setting
  `[Grass] fTexturePctThreshold`, compiled default `0.0`; exposed only those
  proven constants and added a bounded experiment for main/custom INI
  precedence.
- Advanced `OfflineGrassCore` to `0.1.8`: exact full-instance composition,
  full/light runtime FormID encoding, GRAS-to-CGID type metadata, effective
  CELL/WRLD water resolution, safe cache filenames, and validated atomic CGID
  delivery are now standalone CLI prerequisites.
- Versioned every compile-plan NDJSON event with `schema_version:1` and exposed
  the core version on the start event for a stable future GUI/automation seam.
- Documented every current schema-1 event, its stable purpose, null/estimate
  semantics, forward-compatible consumer rule, and thin-GUI boundary.
- Joined the safe filename builder into cell inventory events and report both
  per-cell readiness/error text and an aggregate invalid-filename count.
- Added validated CGID filesystem delivery: same-directory exclusive staging,
  flush/close and strict reread/codec verification, atomic publication, default
  no-clobber behavior, explicit replacement, and failure cleanup tests.
- Added a pure, result-returning safe CGID filename builder reproducing the
  observed `{EDID}x{X:04}y{Y:04}.cgid` signed minimum-width format, including
  full int32 extremes and strict rejection of unsafe EDIDs.
- Added a bounded, hash-verified native validation protocol and explicit
  decision rule for choosing canonical zero versus intended CGID group triangle
  totals without treating allocator bytes as a reproducibility target.
- Confirmed the CGID group triangle-total construction chain: Skyrim's grass
  conversion constructor omits initialization of the source field, making the
  captured nonzero RockGrass factor allocator state rather than asset data.
  Canonical-zero versus intended triangle-count output remains pending a
  bounded native load/render comparison.
- Implemented exact effective exterior-cell water resolution: CELL DATA
  interior/has-water flags, CommonLib's PNAM `kUseLandData` parent loop,
  `2147483600.0f` XCLW fallback threshold, negative-FLT_MAX no-water result,
  explicit missing/cycle statuses, and resolved provenance in CLI events.
- Advanced `OfflineGrassCore` to `0.1.7` with exact post-accept lighting,
  default/fit-to-slope orientation, height variation, and invariant three-draw
  RNG composition; the first captured instance's words 3-13 match exactly.
- Added a schema-pinned WRLD decoder for EDID, raw WNAM/PNAM parent data, NAM2
  water, NAM3/NAM4 LOD water, and DNAM land/water defaults. All 37 stock
  `Skyrim.esm` worldspaces decode; inheritance remains explicitly unresolved.
- Hardened candidate-grid construction so malformed positive GRAS position
  ranges that produce nonfinite or out-of-`uint32_t` dimensions return an
  unsupported empty grid instead of invoking an out-of-range float conversion.
- Advanced `OfflineGrassCore` to `0.1.6` with a strict, lossless CGID reader,
  writer, inspector CLI, malformed-input tests, and byte-exact stock-fixture
  round trip.
- Added checked exact CGID byte measurement from semantic type, path, patch,
  stride, and instance counts; the inspector verifies it against real file size.
- Recovered the packed CGID grammar from native reader/writer bodies and a real
  isolated stock cache; validated 7 types, 29 patches, and 7,781 instances in
  the 250,410-byte fixture plus 128 exact external files.
- Corrected the CLI planning model to retain complete winning GRAS records and
  repeated LTEX GNAM links in source order per LAND layer instead of collapsing
  them into sets; cell events now expose total ordered grass-link count.
- Integrated winning WRLD EDIDs and raw CELL/WRLD water heights into compile
  jobs while leaving `effective_water_level` explicitly null until parent and
  sentinel inheritance are confirmed.
- Removed the temporary NGIO fixture from the isolated overlay, rebuilt normal
  `GrassOracle 0.3.37`, and revalidated canonical placement digest
  `bb12c239...8665` in private run `20260817T072845Z`.
- Extended CELL decoding with the optional four-byte `XCLW` water-level float,
  retained coordinate-only and water-only records, and rejected malformed
  `XCLW` lengths in focused offline tests.
- Advanced `OfflineGrassCore` to `0.1.5`; exact 3x3 LAND texture sampling,
  candidate density/RNG/XY generation, the 512-entry slope table, inclusive
  slope filtering, and all eight public water-state branches are standalone.
- Corrected the candidate acceptance scale to the runtime's exact `32768.0f`.
- Located the runtime slope-table initializer and reproduced its float angle
  accumulation, range reduction, and polynomial bit-for-bit without embedding
  the captured table or any game data.
- Removed temporary `GrassOracle 0.3.39`-`0.3.41` diagnostics and restored
  `0.3.37`; isolated run `20260817T070154Z` retained canonical digest
  `bb12c239...8665`.
- Advanced `OfflineGrassCore` to `0.1.4`; a missing-VCLR LAND overload now
  returns the engine-confirmed opaque-white fallback and retains extent checks.
- Added LAND VNML/VCLR presence and locally grass-linked texture inventories to
  `offline_plugin_scan`.
- Added `offline_compile_plan`, a CLI-first NDJSON load-order planner reporting
  real scan/planning progress, ETA inputs, resolved worldspaces, and exterior
  cell jobs while explicitly withholding output-size estimates until placement
  is implemented.
- Probed vanilla LAND `00009FD1`, whose record has VNML and grass-linked textures
  but no VCLR: all 3,468 loaded RGB bytes were `0xFF`.
- Removed the temporary `0.3.38` color-plane probe and restored canonical
  `GrassOracle 0.3.37` with digest `bb12c239...8665`.
- Added ADR-0006: finish and validate the standalone CLI before a thin GUI.
- Captured common vector normalizer ID `18829` with rejected `GrassOracle
  0.3.36`, removed the sequence-perturbing range, and restored the canonical
  placement digest in `0.3.37`.
- Advanced `OfflineGrassCore` to `0.1.3`; signed VNML pre-scaling and a single
  reciprocal-length multiply now reproduce all five captured normals exactly.
- Advanced `GrassOracle` to `0.3.35` and placement-neutrally captured complete
  LAND output helpers IDs `18793`-`18795` as a read-only range.
- Advanced `OfflineGrassCore` to `0.1.2` with selected VCLR-to-RGBA sampling;
  four stock/captured color comparisons match exactly.
- Preserved the engine's byte-times-`1/255` float operation order, including
  the one-ULP distinction from direct `254/255` division.
- Advanced `OfflineGrassCore` to `0.1.1` with the exact primary LAND grass
  triangle descriptor, closest-vertex selection, quadrant/global VNML mapping,
  and signed-vector normalization from loaded helper ID `18754`.
- Matched five stock LAND normal samples to captured engine outputs within one
  float ULP and added boundary, diagonal-tie, index-mapping, and zero-vector
  regression tests.
- Advanced `GrassOracle` to `0.3.34` after rejecting the `0.3.33` post-surface
  hook: the hook changed the canonical placement sequence and is not retained.
- Recorded the bounded diagnostic relationship between ID `18772`'s two normal
  outputs and the normalized signed VNML vector selected at descriptor `+0x3C`.
- Rejected and removed a provisional checkerboard-interpolated VNML sampler
  after it disagreed with the stock engine's first accepted normal.
- Revalidated the restored hook set in an isolated run; `0.3.34` returned the
  established canonical placement digest without touching the user's Skyrim.
- Advanced `GrassOracle` to `0.3.32` and captured complete loaded bodies for
  LAND query IDs `18754`/`18772` and fallback IDs `13344`-`13346` with exact
  Address Library extents.
- Confirmed that all three fallback wrappers floor world XY into signed
  4096-unit exterior CELL coordinates before neighboring-cell lookup.
- Added standalone finite-domain exterior-cell coordinate helpers with captured,
  positive-boundary, negative-boundary, and invalid-input tests.
- Confirmed the caller's LAND patch traversal from loaded IDs `15372`/`18756`:
  inset one visits 256 256-by-256 patches per exterior cell in quadrant/X/Y
  order, beginning at the cell minimum.
- Advanced `GrassOracle` to `0.3.31` and directly logged the fixture's
  `vertex-inset=1` and patch bases `(8192,-57344)`, `(8192,-57088)`, then
  `(8448,-57344)` without changing the canonical placement digest.
- Added standalone LAND alpha-vertex coordinate and ordered grass-patch anchor
  helpers with captured values, complete-cell traversal, and invalid-domain
  regression tests.
- Resolved packed XY as coordinates relative to a signed 12-by-12-cell block;
  context `(2,-14)` selects origin `(0,-49152)` by truncation toward zero.
- Verified the same origin across all 64 captured world/packed XY pairs.
- Added standalone block-cell, block-origin, and candidate-rebase helpers with
  exact negative-coordinate and captured-record tests.
- Added a complete read-only live-memory capture of caller ID `15372`, replacing
  an unusable extraction from Skyrim's packed on-disk executable.
- Confirmed the candidate dimension formula from manager half-extent, GRAS
  position range, and `iMinGrassSize`; default ranges `32/30/40` yield `8/8/6`.
- Ran an isolated `iMinGrassSize=50` sweep that capped all three forms at
  dimension five, then restored the test INI.
- Added standalone `BuildGrassCandidateGrid` with exact dimension, half-cell,
  cell-width, invalid-input, and setting-cap regression tests.
- Advanced `GrassOracle` to `0.3.30`; its four-job package and both
  default/sweep isolated captures completed successfully.
- Captured Address Library IDs `14774`, `68272`, `68275`, and `68276`, resolving
  the process-global 624-word random object, constructor, seed, twist/temper,
  and bounded-draw behavior.
- Confirmed caller ID `15372` reseeds grass generation with the product of two
  signed generation-context coordinates; `(2,-14)` becomes `0xFFFFFFE4`.
- Added standalone `GrassRandom` with the engine's non-standard seed/twist
  recurrences and special `0x7FFF`/`0xFFFFFFFF` bound behavior.
- Matched 14 density draws and the first XY, lighting, rotation, and height draws
  exactly in four-job CTest validation.
- Rejected and removed the unsafe `0.3.25` conditional-branch hook and the
  sequence-perturbing `0.3.27` common-return hook; final `GrassOracle 0.3.28`
  restored the established canonical placement digest.

## 2026-08-16

- Created the Offline Grass Compiler research workspace and initialized local Git tracking.
- Added the living documentation structure, evidence labels, source index, and project scope.
- Pinned NGIO-NG at `cae68b63291b221dc79d36dc2751da35735c3ed6`.
- Pinned CommonLibSSE-NG at `b93280e832f263dbef44e44cbe2936622a02f91a`.
- Completed the first source-level NGIO call-path audit.
- Identified Skyrim relocation `15212/15381` as NGIO's candidate acceptance/cliff injection region.
- Documented the initial runtime oracle and controlled-fixture experiment plan.
- Added `tools/addresslib_lookup.py` to resolve research targets against a local
  Address Library database without storing that database in the repository.
- Identified and hashed the local Skyrim `1.6.1170.0` runtime, resolved nine NGIO
  hook/patch targets, and documented the on-disk static-analysis limitation.
- Recorded the NGIO-NG README/LICENSE mismatch and the resulting separation rule
  for behavioral research and replacement implementation.
- Excluded the local stock `Skyrim Special Edition/` test installation from Git
  before inventorying it for oracle development.
- Inventoried the stock-content test installation and documented its runtime,
  official content, clean Data characteristics, existing root instrumentation,
  and test-isolation requirements.
- Added the `GrassOracle 0.1.0` read-only loaded-code probe, exact-runtime SKSE
  metadata, reproducible cross-build container, and pinned vcpkg registries.
- Capped both project and vcpkg build concurrency at four jobs.
- Built and hashed the first MO2-ready probe archive without installing it or
  launching Skyrim.
- Documented probe safety boundaries, capture ranges, isolation prerequisites,
  artifact verification, and the decision to defer all hooks until disassembly.
- Added a dedicated non-Fluorine Proton prefix, proxy-free symlink game overlay,
  isolated 854x480 INIs, and an automated capture/cleanup harness.
- Corrected the stage-0 runtime requirements after the first load demonstrated
  that CommonLibSSE initializes Address Library even for this fixed-RVA probe;
  the harness now copies and verifies the modlist's 1.6.1170 database.
- Captured the first complete decrypted grass-target windows, corrected the
  harness for CommonLib's observed `Skyrim.INI/SKSE` log directory, and bumped
  the probe to `0.1.1` so module provenance is logged by full path.
- Resolved Address Library IDs `15381` and `15382` as exact function boundaries,
  expanded `GrassOracle 0.2.0` to a complete `0xB40` read-only capture, and
  validated the full capture in the isolated 854x480 environment.
- Documented the first full-function disassembly: nested candidate loops,
  density gate, sampling/constraint sequence, NGIO seam context, GrassParam field
  reads, RNG calls, and 16-word packed instance structure.
- Iterated GrassOracle through controlled trigger experiments and diagnosed the
  recurring null clone at Address Library ID `70187`.
- Confirmed that the minimal test INI omitted required stock archive lists; the
  grass manager's scene-template prerequisite was null until the stock BSA lists
  were restored.
- Runtime-validated the audited NGIO scheduler path once as a comparative oracle,
  then removed NGIO from the active harness.
- Added a direct Tamriel-coordinate fixture using Address Library IDs `20460` and
  `40744`; `GrassOracle 0.3.17` now captures Riverwood CELL `00009732` without an
  NGIO DLL or progress marker.
- Added three bounded instrumentation hooks for entry, candidate, and committed
  16-word records, plus a diagnostic scene-template prerequisite hook.
- Made the private harness recreate its grass-output directory for every run,
  disable grass cache loading, and run in headless Gamescope at `854x480`.
- Added `tools/summarize_capture.py` for pointer/timestamp-independent canonical
  capture digests.
- Repeated the clean direct fixture three times and obtained canonical SHA-256
  `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`
  in all three runs.
- Removed obsolete virtual-input fixture code and the now-unused NGIO test config.
- Added `GrassOracle 0.3.18` hooks for the four pre-pack floats and nine finalized
  orientation floats, plus loaded-code capture of binary16 helpers IDs `76217`
  and `76218`.
- Confirmed all 64 captured records map words 0-13 to standard IEEE binary16
  encoding of position/lighting, orientation, and height variation; words 14-15
  are zero.
- Pinned Mutagen at commit `8c353751dfe442d5bfa943f142543a2416b624e8`
  as independent plugin-schema evidence.
- Added `OfflineGrassCore 0.1.0`, a Skyrim-free C++20 library and four-job build
  for binary16/instance codecs, TES4 group and subrecord scanning, zlib record
  decompression, and GRAS/LTEX/CELL/LAND decoding.
- Added a 256 MiB decompressed-record safety limit and synthetic tests for bounds,
  compression, extended records, schema decoding, all finite half values, terrain
  reconstruction, and world-to-grid sampling.
- Scanned the 249,753,412-byte stock `Skyrim.esm`: indexed 869,688 records and
  decoded all 27 GRAS, 68 LTEX, and 15,564 LAND records in about 0.4 seconds.
- Reconstructed Tamriel LAND `0000A772` offline and matched the captured grass
  candidate height exactly at `Z=1459.25`, without launching Skyrim.
- Rejected the initial bilinear terrain approximation after four additional
  captured points differed by up to 2.8125 units; implemented Skyrim's alternating
  checkerboard triangle diagonals and matched all five points exactly.
- Confirmed from the function data flow and captured `GrassParam` bytes that
  offsets `0x28..0x48` are a 3x3 effective-density grid; construction of its
  per-form nonzero weights remains under investigation.
- Added and tested the standalone row-major 3x3 density-grid interpolator while
  keeping the unproven caller-side weight formula outside the implementation.
- Pinned xEdit at commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`
  and confirmed VTXT positions are a sparse 17x17 quadrant grid (`0..288`).
- Added ADR-0004 and the standalone-core research note to keep the production
  parser/generator independent from the development engine oracle.
- Added `GrassOracle 0.3.19` caller-return capture and mapped the candidate
  function's caller to Address Library ID `15372` at RVA `0x201610`.
- Added `GrassOracle 0.3.20` read-only captures for IDs `18756` through `18758`,
  including the complete GrassParam builder at RVA `0x2A9F90`.
- Confirmed the builder's two 3x3 density-mask paths, strict texture threshold,
  alpha-byte prefilter, nine-sample mean gate, and constants `0.01`, `1/9`,
  `0.9`, and `255.0`.
- Resolved the captured `0.4`, `0.74`, and `0.3` scalars to winning
  `Update.esm` GRAS densities `40`, `74`, and `30` multiplied by `0.01`.
- Added tested standalone density-grid builders for normalized and byte texture
  coverage; the exact four-job offline build and CTest suite pass.
- Added TES4 MAST/small-master header decoding, stable FormKeys, Skyrim full and
  light separated-index resolution, injected-record fallback, and later-wins
  record indexing to the standalone core.
- Added `offline_load_order_scan`; the real `Skyrim.esm` plus `Update.esm` pass
  resolves 886,074 source records to 880,125 winners in about 0.21 seconds and
  selects the three captured `Update.esm` GRAS overrides correctly.
- Extended the real validation through the three DLC masters and an official
  light plugin; all 1,178,630 source record headers resolved successfully.
- Added ADR-0005 to require origin-based record identity throughout the offline
  pipeline.
- Mapped normalized texture helper RVA `0x2A5590` to Address Library ID `18723`
  and added its exact `0xC0` range to `GrassOracle 0.3.21`.
- Completed an isolated `0.3.21` read-only capture without changing the canonical
  placement digest or touching the user's existing Skyrim process.
- Confirmed the default LAND texture coverage formula as
  `1 - sum(five alpha bytes) / 255` for one quadrant/vertex and added its tested
  pure standalone implementation.
- Corrected the cross-build packaging script to copy the versioned `0.3.21`
  artifact instead of its previous hard-coded filename.
- Added a staged future-LOD feasibility roadmap that preserves the standalone
  grass milestone while defining reusable world, asset, spatial, and artifact
  layers for later grass, object, tree, terrain, water, and dynamic LOD research.
- Added `GrassOracle 0.3.22` one-shot capture of the loaded LAND texture plane
  and completed an isolated headless run without touching the user's Skyrim.
- Proved all 1,288 VTXT samples and all 6,936 runtime bytes for LAND `0000A772`:
  direct six-channel layer order, zero fill, and truncating `opacity*255`
  quantization.
- Added the validated sparse-VTXT alpha-plane expansion and regression tests to
  the standalone core; the exact four-job build and CTest suite pass.
- Added a reusable `FormIdResolver` with cached full/light source contexts and a
  distinct raw-zero-null rule for payload references.
- Propagated deleted winning records so they suppress earlier FormKeys before
  downstream decoding; added full, light, self, null, invalid-source, and
  deleted-override regression tests.
- Resolved and target-type-checked 257,630 grass-relevant payload links across
  the base game, Update, three DLC masters, and an official light plugin with
  zero type mismatches; documented the 101 malformed vanilla `000844` links.

## 2026-08-20

- Added the bounded, opt-in-ready normalized REFR placement diagnostic. The
  project-owned `normalized-reference-space-v1-rz-ry-rx` adapter preserves raw
  DATA/XSCL bits, applies binary64 placement with final binary32 validation,
  exact AABBs, stable keys/order/digests, semantic blockers, and transactional
  limits. The summary index joins CELL/reference/base/asset identity with an
  exact opt-in raw DATA/XSCL snapshot, evaluates direct candidates one at a time, and
  retains no placed triangles. Added ADR-0024, the placement research note,
  and synthetic experiment; native/world/scene equivalence remains unknown.
  Added the separately opt-in `--private-reference-placement-manifest` JSONL
  output (512 MiB logical cap, ready-only geometry metadata, trusted atomic
  delivery), three-output alias preflight, and help/version/missing-input
  safety tests. Existing public schema-2 and two older private outputs remain
  unchanged; owner content provenance is retained only in placement mode.

- Added the bounded `LargeReferenceAuditIndex` and the opt-in
  `--private-large-reference-audit` load-order diagnostic. It preserves one
  row per serialized RNAM occurrence, groups only canonical live pairs, and
  compares direct REFR/CELL, physical blockers, RNAM coordinates, and
  position-derived cells without selecting native merge winners or claiming
  runtime/scene membership. Plugin reads are bounded to 512 MiB per file and
  1 GiB aggregate. Added ADR-0022, the focused research note/experiment,
  synthetic audit tests, and parser/help/version coverage.
- Hardened the large-reference audit correction boundary: independently retain
  worldspace-not-live and reference-not-live facts; compare serialized RNAM
  worldspace separately with final direct and physical worldspaces before
  permitting the local `uniqueAuthoringMatch` label; preflight retained output
  and simultaneous scratch-vector capacities against caller caps; and expose
  actual scratch-storage diagnostics. The private numeric JSONL serializer is
  now transactional with a hard 512 MiB logical-byte cap and the CLI refuses
  to invoke its writer after serialization or bounded plugin-read failure.
  Allocation/length catch paths return empty owned errors and fixed caller
  fallbacks, avoiding error-string allocation while handling resource failure.
- Added the bounded `CollisionAuthoringInventory` join between physical placed
  references and the NIF collision-asset catalog. It evaluates each distinct
  asset once, preserves CMSD-local geometry/semantic blockers, and classifies
  direct-reference membership fail-closed with raw/effective blocker bits.
- Added caller-narrowable asset, cell, reference, input-work, triangle, and
  retained-byte caps with transactional failure behavior and synthetic focused
  tests. `offline_nif_collision_asset_select` now reports aggregate authoring
  diagnostics (schema 2) and supports opt-in
  `--private-reference-manifest` JSONL output; no private inventory is emitted
  by default.
- Added ADR-0021, the inventory research boundary, and the unverified native
  collision-authoring experiment.
- Hardened the inventory correction boundary: aggregate triangle, CMSD input,
  and retained-byte budgets are narrowed before every decoder allocation;
  shared JSON escaping now preserves valid UTF-8 and byte-escapes malformed
  sequences; and both opt-in private manifests use alias rejection plus
  flush/close-checked sibling temporary files and atomic replacement. Expanded
  synthetic tests cover two-ready-asset aggregate failures, the required local
  decoder statuses, global/raw blocker propagation, JSON malformed UTF-8, and
  lexical/symlink/hardlink/output-failure cases.
- Completed the follow-up storage-delivery hardening: private temporary names
  are created atomically with exclusive handles (POSIX no-follow mode 0600;
  Windows process-default/inherited DACL), actual retained vector/string
  capacities are measured before inventory success, the CMSD decoder rejects
  overallocated retained capacity, and a genuinely empty later asset succeeds
  with zero remaining triangle/retained budget. The path-based writer requires
  a caller-controlled trusted target directory and does not claim protection
  against post-create namespace races. Standard and pinned-LZ4 matrices remain
  23/23.
