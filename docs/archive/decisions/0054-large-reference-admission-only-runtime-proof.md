# ADR-0054: Admission-only WRLD runtime proof

Date: 2026-08-24

## Status

Accepted for development version 0.3.65/schema 20; the stock plugin-order
assumption is superseded for 0.3.67. This milestone proves
only validated `kDataLoaded` target/load-order admission. It does not read,
iterate, merge, attach, or summarize live `BGSLargeRefData` maps.

## Decision

The `large-ref-merge` mode emits a separate
`large-ref-merge-admission` JSON event only after exact runtime, hash, target,
loaded-plugin, and fixture-cell checks pass. The event is `status=blocked` with
`reason=map-stability-unproven` and contains no map arrays or map content.
The superseding 0.3.67 stock admission contract requires exactly
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm` at indices 0 through 4. It also requires zero loaded light
mods and compares bounded, NUL-terminated
TESFile names before any WRLD lookup. The runner's `target_input_sha256`
identifies the attested Skyrim.esm or fixture manifest input; it is not a DLL
identity.
Fixture A/B admission requires the exact eight-plugin order: the canonical five
full masters, `MergeMaster.esm`, and the ordered sibling pair. It derives the
master-slot WRLD runtime ID `05000800` and validates the three sibling-created
exterior CELL IDs, XCLC coordinates, and worldspace provenance through
readability-checked CommonLib objects. Zero loaded light plugins remains
required. The expected A/B IDs were a static contract until the fresh live
admissions recorded below; those exact order/WRLD/CELL identities are now
Confirmed for the two bounded cases. Map/RNAM traversal and all downstream
semantics remain outside this decision.

The runner polls for exactly one validated admission event while the launcher
is still active. Once found, it finalizes through the existing exact-prefix
pidfd cleanup path; it never waits for Skyrim to exit naturally. Stock is the
only permitted first smoke. Fixture A and reversed-order B are attempted only
after stock admission and cleanup succeed. Any missing, duplicate, malformed,
or mismatched event preserves private diagnostics and stops the sequence.

The approved effective stock smoke returned status 1 and was inconclusive
launch/plugin-start evidence: its preserved capture had no admission event
(`admission.jsonl`/`Summary.json`/`GrassOracle.log`), while the preserved root
had an empty `skse64.log` and `skse64_loader.log` only through `launching`.
Exact-prefix cleanup refused ambiguous process metadata, so the root and
capture remain preserved. A prior error-propagation defect had invoked the
non-executable validator and reported `Permission denied`, obscuring the
primary no-event result. The runner now uses `python3`, propagates
extraction/validation failure, rejects legacy ready/map events, and securely
preserves raw logs through held descriptors. No fixture A/B run was made; the
later parity-gated pre-launch failure is recorded below. Unrelated user
Faugus/Proton processes were left untouched.

The poll keeps `admission.jsonl` open while invoking the validator with
`--admission-fd`; it never validates by reopening the mutable pathname. It
re-attests the entry's device/inode before and after exclusive summary
creation. Unlink/replace attempts are rejected without summary output.

## 0.3.67 stock evidence

An earlier approved stock run validated the canonical five-plugin sequence and
emitted exactly one blocked admission event, but returned status 1 because
the exact-prefix cleanup path did not prove zero ownership. Its preserved root
is historical evidence at
`runtime/private/large-ref-merge-20260824T075628Z-1061771`.

A later separately approved stock run used
`captures/private/large-ref-admission-stock-20260824T-retain01` and returned
exit 0 in 16.133 seconds. It emitted exactly one validator-accepted schema-1
admission with `status=blocked`, `reason=map-stability-unproven`, runtime
`1.6.1170.0`, phase `kDataLoaded-read-only-before-cell-attachment`, case
`stock-solitude`, WRLD `00037EDF`, and the canonical five-plugin order. The
transient unit was collected with `Result=success` and an empty cgroup; the
retained root `runtime/private/large-ref-merge-20260824T140507Z-1309461`
matched device 54/inode 49924587. This confirms admission and exact
cleanup/retention transport only; it does not alter the prohibition on live
map traversal or authorize fixture A/B.

## 0.3.67 confirmed base-master-aware Fixture A/B evidence

Exactly one approved Fixture A command and, only after its exact success, one
approved Fixture B command returned exit 0. Each emitted exactly one
validator-accepted `large-ref-merge-admission` event with
`status=blocked`, `reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, eight full plugins, zero light
plugins accepted by the native gate, and no map/ready/forbidden event.

Fixture A's retained capture
`captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01`
confirmed the five canonical masters, `MergeMaster.esm`, A then B siblings,
WRLD `05000800`, and cells `06000A08` at (5,0), `07000A09` at (7,0), and
`07000A0A` at (8,0). Fixture B's retained capture
`captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01`
confirmed the same base, B then A siblings, WRLD `05000800`, and cells
`07000A08` at (5,0), `06000A09` at (7,0), and `06000A0A` at (8,0). Every
reported cell carried WRLD `05000800`.

The A unit `ogc-large-ref-merge-20260824T145755Z-1358459-22023.service`
finished `Result=success`, inactive/dead, empty cgroup, 16.203 seconds wall,
13.473 seconds CPU, 1.4G peak; retained root
`runtime/private/large-ref-merge-20260824T145755Z-1358467` was device 54/inode
49936548. B's unit
`ogc-large-ref-merge-20260824T145912Z-1360488-9462.service` finished with the
same final state, 16.304 seconds wall, 13.518 seconds CPU, 1.4G peak; retained
root `runtime/private/large-ref-merge-20260824T145912Z-1360496` was device
54/inode 49940885. This confirms admission/order/FormID identity only. The
next separately reviewed gate is a synchronized RNAM map snapshot; merge,
attachment, collision, CGID, grass generation, accuracy, and throughput remain
unproven.

Both events were produced by the reviewed implementation/runtime package at
commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

## Fixture A evidence boundary

One separately approved Fixture A attempt then returned status 3 with exactly
one validated `large-ref-merge-refusal` record for `fixture-order-a`, WRLD
`02000800`, reason `full-plugin-count-mismatch`, expected 5 full plugins and
observed 8. Its unit was collected with an empty cgroup and its retained root
remains intact. At this historical pre-live checkpoint, this was a
load-order/plugin-count refusal, not CELL/RNAM/map evidence; Fixture B was
then gated pending a separately reviewed diagnosis of the eight-plugin
fixture load order. The later approved A/B admissions in the section above
supersede that pending boundary for the bounded admission contract; map/RNAM
semantics remain outside this decision.

## Base-master-aware Fixture A/B repair

The failed A event is **Confirmed** evidence that the prior fixture plan was
too narrow: it expected five full plugins while runtime reported eight and
failed closed before any WRLD/CELL lookup. The repair preserves the five
canonical masters and models the three synthetic full plugins explicitly. The
static/synthetic contract is **Inference/Hypothesis**, not live confirmation:

- A order: `Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`,
  `Dragonborn.esm`, `MergeMaster.esm`, `MergeSiblingA.esp`,
  `MergeSiblingB.esp`.
- B order: the same five, then `MergeMaster.esm`, `MergeSiblingB.esp`,
  `MergeSiblingA.esp`.
- Both require eight full plugins, zero light plugins, and WRLD `05000800`.
  A expects `06000A08`, `07000A09`, `07000A0A`; B expects `07000A08`,
  `06000A09`, `06000A0A`, at the generated coordinates.

The generator manifest, C++ admission plan, validators, runner allowlist and
pre-launch Plugins.txt readback, and production parser test are pinned to the
reviewed implementation commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`) at the source locations listed in `docs/SOURCES.md`. The
earlier `0d9da086052aa9d944b88e9acbb4afefc9b3e6f0` revision is historical
baseline context only and does not contain this reviewed implementation. The
approved A/B runtime events are recorded above and remain authoritative over
Plugins.txt.

## Fixture A/B case-binding hardening

The runner must attest the requested fixture case, not merely accept either
allowlisted order. Its pre-launch manifest check requires the exact case ID,
eight-plugin runtime order and indices, local/runtime WRLD IDs, sibling-order
flag, and synthetic plugin entries for the requested A or B case. The manifest
hash remains the runner's `target_input_sha256` input attestation; the future
runtime event remains authoritative.

Native installation and `RunCapture` apply the same closed case-to-worldspace
binding before listener registration or admission-plan construction:
`stock-solitude`→`00037EDF`, and `fixture-order-a`/`fixture-order-b`→
`05000800`. Crossed pairs fail with the environment/runtime identity refusal.
Source/contract regressions cover both native gates and both A/B-swapped
manifest requests. This hardening is Confirmed statically/synthetically only;
it does not prove Skyrim's runtime load order.

## Launcher and cleanup prerequisite boundary

The registry query is executed through exact constant bytes for a
descriptor-created `query-installed-path.cmd` under the held dedicated
prefix's `C:\ogc-registry` directory, invoked by `cmd.exe /d /s /c call`. Its
fixed key/value operands and redirection path
`C:\ogc-registry\installed-path-query.txt` are never assembled from the
expected overlay. The Unix side re-attests the script and output objects,
decodes one exact case-sensitive row, and copies validated bytes to the runtime
diagnostic only afterward. Proton wrapper stdout/stderr is not parsed. Missing,
symlinked, replaced, duplicate, malformed, traversal, mismatched, or nonzero
query output remains a pre-launch failure.

Cleanup still requires both exact normalized ownership variables and pidfd-only
signaling. The sole narrow exception is a clearly external non-Wine process
with a cwd outside the owned runtime and one normalized ownership variable
also outside it; likely-Wine, runtime-cwd, in-scope, malformed, unreadable,
duplicate, and uncertain metadata fail closed. This exception does not alter
the exact-prefix signal target set.

The admission runner additionally requires a unique transient user-systemd
ownership boundary before any Proton child or prefix mutation. Because the
pinned systemd rejects `--scope --wait` together, it uses the tested
`--service-type=exec --wait --collect` equivalent with
`KillMode=control-group`. It proves the exact unified cgroup below the
current user's `app.slice`, holds the cgroup directory device/inode and
bounded `cgroup.procs`, and passes that descriptor to scoped cleanup. Scoped
scan/verify/signal enumerates only held-cgroup PIDs, rechecks membership around
pidfd open and exact identity, and never falls back to global `/proc` or a
numeric signal. Inside-cgroup partial/malformed metadata fails closed.

## Evidence boundary

**Confirmed:** CommonLib-SSE-NG's pinned `TESDataHandler` APIs expose loaded
plugin count/index/name lookup, and its pinned `TESWorldSpace`/`TESObjectCELL`
declarations expose the WRLD/CELL runtime identity fields used by the narrow
admission check. The implementation is in
`src/LargeReferenceRuntimeCapture.cpp:1-820`; schema validation is in
`tools/validate_large_ref_admission.py:1-347`; runner polling and bounded raw
diagnostic preservation are in
`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007`,
`scripts/observer-process-lifecycle.sh:1-1277`,
`scripts/observer-prefix-process-scan.py:1-843`,
`scripts/observer-cgroup-scope.sh:1-103`, and
`scripts/observer-cgroup-scope.py:1-171`.

**Unknown:** whether the generated minimal fixture is accepted by Skyrim's
engine, any live map node/value layout or synchronization guarantee, merge or
duplicate policy, CELL attachment behavior, collision membership, and Havok
order. The stock attempt did not establish kDataLoaded admission; its private
root/capture were preserved for diagnosis. The event is admission evidence only and never clears
`largeReferenceMergeUnknown`.

The one fresh parity-gated stock attempt after harness repair failed closed in
dedicated-prefix registry setup before Gamescope/Skyrim launch and produced no
runtime event. Exact-prefix cleanup refused ambiguous process metadata, so its
root and capture remain preserved. This is harness evidence only; it does not
change the admission/map boundary or authorize fixture A/B.

The single approved current stock attempt used
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-approved01 stock` and
returned status 1 in approximately 5.6 seconds. Its fresh capture contained
only an empty `proton-logs/` directory. The preserved root
`runtime/private/large-ref-merge-20260824T061012Z-1010861` contains a bounded
25-byte registry query file (SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6` that
decodes as `reg: Invalid system key.\r\n`, but no accepted registry row,
admission event, or game log. The direct Windows-side diagnostic is Confirmed;
the precise cmd/Wine parsing mechanism remains Unknown. This confirms a
pre-launch registry/readback boundary; it is not engine admission or map
evidence. The transient
service was collected, no project-owned descendants remained in the read-only
audit, and the root/capture were deliberately preserved. No retry or fixture
run occurred.

The next fixed-batch stock attempt used default settings and exactly one
command:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-registrycmd01 stock`.
It returned status 1 after 1,229.559 seconds at the default poll bound. The
187-byte fixed query script and its 253-byte output/copy proved one exact
decoded overlay `installed path`/`REG_SZ` row, with SHA-256 values
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165` and
`4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558`.
Registry setup therefore cleared. SKSE, GrassOracle, and Gamescope logs were
produced, but no admission or summary file was extracted and the validator had
no event to validate. The exact root/capture remain preserved; no fixture,
retry, or map evidence resulted. This does not change the blocked
`map-stability-unproven` contract.
