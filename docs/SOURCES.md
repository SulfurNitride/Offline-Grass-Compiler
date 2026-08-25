# Sources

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
  - `include/RE/T/TESObjectCELL.h:113-120,236` for the CELL/worldspace
    declaration used only as
    upstream declaration evidence. These declarations do not establish
    native collision-scene membership or primitive-query semantics.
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
