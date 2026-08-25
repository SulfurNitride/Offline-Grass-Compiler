# WRLD RNAM runtime admission experiment

## 2026-08-24 current-schema Fixture A checkpoint

The current schema-3 follow-up supersedes the older schema-1/2 admission
entries below for live interpretation. The bounded attempt sequence comprised
two actual launches and two prelaunch failures: `live01` was an actual
stale-schema launch rejected by current validation; `live02` and `live03`
failed before live runtime evidence, with their exact causes not retained in
durable artifacts; `live04` was the only current-schema Fixture A launch. It
produced a validator-accepted admission with
`main-module-selected-proton-mapped-image-attested`, exact selected-Proton
profile/status, mapped-image status `0x00000000`, the expected eight-plugin
order, and the three Fixture A cells. The bounded root rendezvous and trigger
identity were accepted.

The bounded ownership census then refused with
`status=refused-empty-argument` and `empty_argument_classification=suffix-empty`.
No release ACK, native graph/process-memory read, or Fixture B attempt
followed. WRLD/RNAM merge, attachment, filtering, ordering, and generation
therefore remain **Unknown**. The current ignored capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04`; its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`.

The runner now binds its approved canonical Windows Release plugin by reviewed
SHA-256 from a held bounded descriptor before private setup; marker checks are
compatibility diagnostics only. The base-master-aware A/B admission in the historical section below used an
older schema and must not be retroactively promoted to current-schema evidence.

## 0.3.67 confirmed base-master-aware Fixture A/B admission

Exactly one approved Fixture A command returned exit 0 with one
validator-accepted blocked admission event. It confirmed the five canonical
masters followed by `MergeMaster.esm`, `MergeSiblingA.esp`,
`MergeSiblingB.esp`, zero light plugins at the native gate, WRLD `05000800`,
and cells `06000A08`, `07000A09`, `07000A0A` at (5,0), (7,0), and (8,0).

Only after A passed, exactly one approved Fixture B command returned exit 0
with one equivalent blocked admission event. It confirmed the same base,
`MergeSiblingB.esp`, `MergeSiblingA.esp`, zero light plugins, WRLD `05000800`,
and cells `07000A08`, `06000A09`, `06000A0A` at the same coordinates. Both
captures contained no map payload or ready/forbidden event. Their exact event
hashes, unit/root identities, timings, and cleanup states are recorded in the
research log. The A/B order-dependent runtime FormID identities are now
**Confirmed**; synchronized RNAM map snapshot is the next gate. This does not
promote map traversal, merge/attachment, collision, CGID, generation,
accuracy, or throughput.

The reviewed implementation/runtime package used for both captures is commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

## 0.3.67 case-bound Fixture A/B preflight

The isolated runner now rejects a fixture manifest unless the requested case
matches its exact case ID, five-master-plus-three-fixture runtime order and
indices, local/runtime WRLD values, sibling-order flag, and synthetic plugin
entries. Synthetic regressions invoke this extracted preflight for both A and
B, accept each matching manifest, and reject each swapped/corrupted manifest.

The native installation and `RunCapture` gates independently bind
`stock-solitude` to `00037EDF` and both fixture cases to `05000800` before
listener registration or admission-plan construction. Crossed case/WRLD pairs
are rejected at environment/runtime identity. These checks are **Confirmed**
source/contract behavior only; they do not establish what Skyrim loads. No
Skyrim launch was performed.

## 0.3.67 canonical stock-master experiment

The stock experiment required exactly five full plugins in this order:
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm`, with zero light plugins. This is the smallest test that can
distinguish the observed count-five refusal from the canonical base-master
hypothesis. A wrong, missing, or swapped entry must yield a granular refusal;
the event must not reach map access. Fixture A/B remains unchanged and is not
authorized by this experiment.

The runner's `target_input_sha256` still hashes Skyrim.esm for stock. It is an
input attestation, not a combined hash of all five masters. The canonical
mapping was **Inference/Hypothesis** before the run and is now **Confirmed** by
the single validated event below.

The implementation checkpoint passed 47/47 focused admission/refusal/runtime
tests, 167-test Python discovery (one opt-in skip), and 30/30 in each offline
Release, pinned-LZ4 Release, and Debug matrix. The capped 0.3.67 package is
recorded in the build report; no runtime was launched for this source change.

An earlier approved stock run used
`captures/private/large-ref-admission-stock-20260824T-fivebase01` and returned
status 1 after 16 seconds. It emitted one validator-accepted blocked admission
with the canonical five-plugin order and no forbidden map/ready event, but its
cleanup did not prove zero exact-prefix ownership. Its preserved root
`runtime/private/large-ref-merge-20260824T075628Z-1061771` remains historical
evidence only; at that earlier pre-live checkpoint, fixtures were not run.

## 0.3.67 confirmed stock admission and retained cleanup

Exactly one separately approved command was run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-stock-20260824T-retain01 stock
```

It returned exit 0 in 16.133 seconds. The transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported 16.264
seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory. The ignored
private capture contains exactly one validator-accepted schema-1 admission:
`status=blocked`, `reason=map-stability-unproven`, runtime `1.6.1170.0`,
phase `kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`,
WRLD `00037EDF`, and the canonical five-plugin order at indices 0–4. No
forbidden map/ready event was accepted.

The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` remains intentionally
retained after exact cleanup/retention finalization; read-only identity matched
device 54/inode 49924587. The unit was `not-found/inactive/dead`,
`Result=success`, with an empty `ControlGroup`, and no project-owned runtime
process survived. This confirms admission and cleanup/retention transport only;
the blocked event and empty `cells[]` do not establish RNAM/map stability,
merge/filter/order, attachment, grass generation, or compiler throughput.
Fixture A/B remains the next separately gated base-master-aware map-integration
and validation milestone and was not run.

## 0.3.67 Fixture A refusal checkpoint

Exactly one separately approved Fixture A command was run:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-fixture-a-20260824T-retain01 a
```

It exited 3 after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB
peak). The runner and refusal validator accepted exactly one schema-1
`large-ref-merge-refusal` record with `case_id=fixture-order-a`, WRLD
`02000800`, reason `full-plugin-count-mismatch`, expected full-plugin count 5,
and observed count 8. No admission, map, ready, or forbidden event was
accepted. The private capture remains preserved.

The transient unit
`ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is collected
(`not-found/inactive/dead`, `Result=success`, empty `ControlGroup`). The
retained root
`runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact;
read-only identity matched device 54/inode 49929013, and no project-owned
runtime process survived. This is a fixture load-order/plugin-count refusal
only. At this historical pre-live checkpoint, it did not establish fixture
CELL identity, RNAM/map stability, merge/attachment, collision, generation,
or throughput. Fixture B was not run then; the next decisive experiment was a
separately reviewed diagnosis of the eight-plugin fixture load order. The
later approved A/B admissions at the top of this experiment supersede that
pending boundary for bounded admission identity; map/RNAM semantics remain
unproven.

## 0.3.66 controlled stock refusal run

Exactly one fresh stock-solitude run was executed after the refusal validator
and bounded summary gates passed. The command returned status 3 in 15 seconds.
The preserved capture was
`captures/private/large-ref-admission-stock-20260824T-refusal01`; the runner
found exactly one valid `large-ref-merge-refusal` record with
`full-plugin-count-mismatch`, expected full-plugin count 2 and observed count
5. Runtime/case/worldspace identity was `1.6.1170.0` / `stock-solitude` /
`00037EDF`; the separate validator accepted the record. The log contained no
admission, map, ready, or forbidden event. The deterministic refusal summary
was valid JSON and the successful `Summary.json` was absent.

The exact runtime root and private capture remain preserved by policy after
status 3. Raw GrassOracle/Gamescope diagnostics and registry/SKSE evidence
were retained. This is **Confirmed** plugin-count refusal evidence only; it does
not establish map stability, merge/filter/order, attachment, collision, or
generation. No fixture A/B run was started. The smallest next experiment is a
separately approved diagnosis of the five-plugin load-order identity.

## 0.3.66 refusal fast-fail procedure

The normal `kDataLoaded` validation path now has a separate structured
`large-ref-merge-refusal` record. It is schema 1, `status=blocked`, and uses
only the closed reasons listed by `tools/validate_large_ref_refusal.py`.
Identity fields are emitted only after their corresponding environment/runtime
checks pass. The refusal identity rule is exact: an
`environment-runtime-identity` record contains none of the five identity keys;
every other structured reason contains the complete identity set. Count/index
details are bounded integers. Allocation and unexpected-capture failures are
literal fallback-only diagnostics and are not valid refusal reasons. The event
contains no map arrays and is never accepted by the admission validator.

The isolated runner must observe exactly one valid admission or exactly one
valid refusal. A refusal is written through the held capture descriptor as
`refusal.jsonl`, validated by the separate refusal tool, accompanied by
deterministic valid non-success `RefusalSummary.json`, with both objects
re-attested by held descriptor plus directory-entry identity checks after
summary creation, and followed by bounded raw-diagnostic preservation and
status-3 exit. Mixed/duplicate/malformed/legacy map events
remain hard failures. This source/test checkpoint has no new runtime launch;
the prior no-event stock result does not identify a refusal reason.

## 0.3.65 procedure

After all offline/native/package gates pass, run exactly one fresh stock
SolitudeWorld smoke through the validated Gamescope/INI/archive launcher. The
runner searches the exact fresh prefix for one `large-ref-merge-admission`
event, validates schema 1, runtime/hash/case/worldspace identity, and requires
`status=blocked`, `reason=map-stability-unproven`, no `maps` key, and the
historical Skyrim.esm/Update.esm order. The 0.3.67 procedure supersedes that
stock assumption with the canonical five-master order. It polls while the launcher is active and then
uses bounded exact-prefix pidfd cleanup; no natural Skyrim exit wait is used.
Candidate logs are read only from a held fresh-prefix descriptor through
component-by-component `O_DIRECTORY|O_NOFOLLOW` opens. Admission, summary, and
raw diagnostic outputs are exclusive bounded writes through the held capture
descriptor. The validator accepts only the exact project spdlog prefix and
requires zero loaded light mods in the runtime admission.

Only if that stock event and cleanup both succeed may the runner execute one
fresh fixture-order-a root and then one fresh reversed fixture-order-b root.
Each fixture event must prove the eight-plugin order (five canonical masters
plus three synthetic full plugins), zero lights, WRLD `05000800`, and the three
order-specific sibling CELL runtime IDs/coordinates/worldspace pointers. The
events remain blocked admission evidence; they do not establish RNAM map
contents, merge order, attachment, collision membership, or generation.

## 0.3.67 base-master-aware fixture contract repair

The earlier Fixture A refusal is **Confirmed** to have failed closed before
admission with expected full-plugin count 5 and observed count 8. The repaired
contract was **Inference/Hypothesis** pending a fresh live admission at that
pre-live checkpoint: it kept the five canonical full masters visible, added
`MergeMaster.esm`, then ordered
the two siblings A/B, with zero light plugins. MergeMaster is therefore
expected at runtime index 5 and the WRLD is expected to be `05000800`.

Synthetic expected identity is A: `06000A08`, `07000A09`, `07000A0A`; B:
`07000A08`, `06000A09`, `06000A0A`, with A coordinates (5,0), (7,0), (8,0)
and the same B coordinates. Generator/parser/validator tests pass for both
orders, and the runner performs a deterministic pre-launch Plugins.txt
readback. That readback is input attestation only; a future runtime event was
authoritative for that pre-live checkpoint. No live run was performed in that
checkpoint; the later A/B admission evidence is recorded at the top of this
experiment.

Before this procedure can mutate a capture/runtime root or invoke Proton, the
runner now enters a unique transient user-systemd unit. Because the pinned
systemd rejects `--scope --wait`, the tested `--service-type=exec --wait
--collect` equivalent with `KillMode=control-group` is used; the inner process
proves the exact unified cgroup beneath the current user's `app.slice` and
holds its device/inode plus bounded `cgroup.procs`. Cleanup then enumerates
only that held PID set, rechecks membership around pidfd opening and exact
prefix identity, and fails closed rather than scanning global `/proc`.
Initialization and registry Proton helpers have finite tagged-child windows.
This safety checkpoint has synthetic evidence only; no new game runtime was
launched.

## Failure boundary

Missing or duplicate events, a ready/map event, wrong hashes/order/worldspace,
missing fixture cells, unreadable pointers, or cleanup ambiguity are failures
or inconclusive launcher evidence. Preserve the exact private capture and stop
the sequence. Do not reinterpret a blocked admission event as runtime map
evidence. No stock or fixture launch is authorized before the static/build
gates are complete.

## Harness-parity repair

The runner now validates the explicit Steam client root and holds its identity
before any Proton call. Every prefix, registry, and launch invocation receives
`STEAM_COMPAT_CLIENT_INSTALL_PATH` set to that root; the separately selected
Proton root and binaries are independently revalidated. After the dedicated
prefix is proven contained under the fresh runtime root and admitted to the
exact process-ownership scope, the runner writes the overlay Windows path to
that prefix's Skyrim registry key and requires a bounded query/readback of the
same value before Gamescope launch. The normal Steam compatdata path is
overlap-guard scope only. The readback accepts exactly one `installed path`
`REG_SZ` row and compares its decoded payload case-sensitively and exactly
(UTF-8/UTF-16 accepted); duplicates, alternate case, prefixes/suffixes, and
traversal components fail closed. These are static/source and synthetic behavioral guarantees; causality
for the prior no-event smoke remains Unknown.

The follow-on attestation boundary creates exact constant bytes for
`query-installed-path.cmd` under the held `C:\ogc-registry` directory and
invokes it with `cmd.exe /d /s /c call`. The script preserves the complete
registry key/value operands and redirects both streams to
`C:\ogc-registry\installed-path-query.txt` inside the held dedicated prefix.
The Unix wrapper suppresses and ignores Proton stdout/stderr, then opens the
fixed prefix components with `O_DIRECTORY|O_NOFOLLOW`, validates the held
script/output regular-file identity, bytes, and bounded contents, and copies
only accepted bytes to the runtime diagnostic. Missing, symlinked,
replacement, duplicate, malformed, traversal, and mismatched outputs, plus a
nonzero query, fail closed. This behavior is **Confirmed** by synthetic
fake-Proton tests.

Cleanup classification is correspondingly narrow: a single normalized
ownership variable is ignored only for a clearly external non-Wine process with
an external cwd and external value. Likely-Wine, runtime-cwd, in-scope,
malformed, unreadable, duplicate, or uncertain metadata remains a cleanup
failure; exact two-variable pidfd signaling is unchanged.

## 0.3.65 execution result

The static/build gates passed, then exactly one fresh stock attempt was made
with the approved runner command. It returned status 1. The preserved capture
contains no `admission.jsonl`, `Summary.json`, or `GrassOracle.log`; the
preserved root has an empty `skse64.log` and `skse64_loader.log` ending at
`launching`. Exact-prefix cleanup refused ambiguous process metadata, so the
root and capture were preserved. No admission event was observed and fixture
A/B was not attempted. A prior polling error-propagation defect had invoked
the non-executable validator and reported `Permission denied`, obscuring the
primary no-event result; the current runner uses `python3`, propagates
extraction/validation failure, rejects legacy ready/map events, and preserves
raw logs securely through held descriptors. Since the approved effective stock
attempt was consumed, the later parity-gated attempt is recorded below.
This is inconclusive launcher/plugin-start evidence, not Skyrim admission or
map evidence. An earlier direct `./scripts/run-oracle-large-ref-merge-isolated.sh`
invocation was rejected by the shell before script execution because the
tracked script is not executable; it is not counted as a runtime attempt.
Unrelated user Faugus/Proton processes were observed and left untouched.

## Fresh parity-gated stock attempt

Exactly one additional fresh stock attempt was authorized after the parity
repair, using
`OBSERVER_ADMISSION_POLL_TICKS=300 OBSERVER_ADMISSION_POLL_INTERVAL_SECONDS=1
bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T044924Z-parity stock`.
It returned status 1 during dedicated-prefix registry setup, before the
Gamescope/Skyrim launch. The preserved bounded registry output contained only
Proton diagnostic text and no accepted exact `installed path` row. No
`admission.jsonl`, `Summary.json`, `GrassOracle.log`, map, ready, or game event
was produced. The exact-prefix scanner refused cleanup on ambiguous process
metadata (`/proc/954022/environ`), so
`runtime/private/large-ref-merge-20260824T044924Z-969631` and the capture were
preserved. This is **Confirmed** pre-launch parity-harness failure and not
Skyrim admission or map evidence. Fixture A/B was not attempted and no retry
was made.

## Approved current stock attempt

After the static gates and parity repairs, exactly one fresh stock command was
run:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-approved01 stock`.
It returned status 1 in approximately 5.6 seconds. The capture contains only
an empty `proton-logs/` directory and no admission, summary, GrassOracle,
Skyrim, or Gamescope log. The preserved runtime root is
`runtime/private/large-ref-merge-20260824T061012Z-1010861`; its bounded query
file is 25 bytes with SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`,
decoding as `reg: Invalid system key.\r\n`. That direct Windows-side
diagnostic is **Confirmed**; the precise cmd/Wine parsing mechanism remains
**Unknown**. The observed boundary is **Confirmed** pre-launch
dedicated-prefix registry/readback failure. The transient service was
collected and the read-only process audit found no project-owned descendants.
The root/capture remain preserved. No fixture A/B run, retry, map traversal,
or admission claim is authorized by this result.

## Fixed-batch registry-query stock attempt

Exactly one new default-settings command was run:
`bash scripts/run-oracle-large-ref-merge-isolated.sh
captures/private/large-ref-admission-stock-20260824T-registrycmd01 stock`.
It returned status 1 after 1,229.559 seconds, exhausting the default
1200-tick admission poll. The fixed 187-byte query script has SHA-256
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`; its
253-byte output and copied registry diagnostic match at SHA-256
`4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558` and
contain one exact decoded overlay row. This **Confirmed** that registry setup
cleared. The launch produced bounded SKSE, GrassOracle, and Gamescope logs,
but no admission or summary record; no validator result exists because no
admission record was extracted. The exact root and capture remain preserved,
no fixture/retry was made, and no map evidence is promoted. The transient
unit was collected and no project-owned process remained in the read-only
post-run audit.
