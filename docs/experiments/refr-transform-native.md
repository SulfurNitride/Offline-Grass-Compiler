# Native REFR transform experiment

## 2026-08-23 offline integration check

**Confirmed project result:** The promoted comparator was independently ported
to `offline/src/NativeRefrRotation.cpp`. C++ exact-bit tests reproduce the
Python oracle for signed zero, the tiny boundary, normal reduction, the exact
noncommuting Tamriel fixture, and the right-association discriminator.
Out-of-domain inputs fail explicitly. `PlaceNifCollisionReference` retains the
native matrix bits and uses only their transpose inside its separately labeled
v2 normalized diagnostic. This closes the bounded offline matrix-construction
experiment; it does not test or infer NIF/Havok/world composition.

## 2026-08-23 exact six-reference ready run

**Confirmed runtime result:** The asynchronous cell seam requires two bounded
signals: the exact CELL fully-loaded event and attachment events for all six
allowlisted FormIDs. Immediate capture and later global/cell lookup retained
only persistent `0x000FF3F8`; five temporary REFRs were available on the
attachment stream. The final probe captures normalized transform values at
that event, validates the complete object/parent/type/input/output contract,
treats repeated notifications idempotently, and excludes unrelated runtime
occupants from the exact allowlist.

Three final-source isolated captures have exact private manifests and `ready`
schema-2 records. Each contains six sorted samples, seven complete code ranges,
complete sample/direct-callee/control-flow gates, identity/X/Y/Z/noncommuting
coverage, one mathematical convention class, and 54/54 exact comparator bits.
Its semantic SHA-256 is
`e1161b701c316a2aef5885ea2ca4f1cc3bf52badb979cec3dd00c0b4faa726e1`.
All three have distinct process tokens and identical normalized semantics. The
strict analyzer reports one class, 54/54 exact bits, and
`promotion_gate=true`; the bounded convention is promoted for offline
integration.

## 2026-08-23 clean-room binary32 comparator

**Confirmed implementation/test result:** The offline analyzer now has a
`native-refr-transform-f32-v1` comparator that applies explicit binary32
rounding after every documented reduction and matrix operation. It models the
tiny path, split-pi normal path, nearest-even reduction, signed Horner
polynomial, and the right-associated `Rx(-x) * (Ry(-y) * Rz(-z))` product
with left-associated binary32 sums inside each matrix element.
It uses no host `sin`/`cos` for promotion. Both logical lanes must be finite
and below `abs(v) < 10000.0f`; unsupported values produce an explicit
inconclusive domain result. The former host-float64 epsilon path is retained
only as a non-promotable diagnostic.

The report exposes supported-domain state, exact matrix-bit counts, canonical
mathematical candidate classes, per-alias metrics, and the best exact
representation. Promotion requires every supported
sample to match all nine matrix lanes exactly, plus the existing exact
fixture/code/three-run gates. Synthetic tests cover signed zero, threshold and
normal reduction bits, matrix ordering, domain rejection, mismatches,
unsupported samples, aliases, and legacy partial status. Existing approved
run7--run9 tooling validation reached 2655/2655 exact matrix bits with
`max_abs_error=0.0`, but remains historical/inconclusive under schema-1
migration. The later six-reference run confirms its bounded inputs exactly;
repeat stability and the large/table domain remain **Unknown**.

## 2026-08-21 exact six-reference Tamriel fixture

**Confirmed offline design boundary:** The fixture now loads Tamriel worldspace
`0x0000003C`, exterior coordinates `(5,35)`, and exact CELL `0x0000392C`.
Only the six sorted static REFR IDs `0x000FF3E0`, `0x000FF3E1`, `0x000FF3F7`,
`0x000FF3F8`, `0x000FF402`, and `0x00100591` are eligible, with exact input
angle bits for X-only, identity, Y-only, noncommuting XYZ, and two Z-only
cases. Missing, duplicate, changed, wrong-cell, unreadable, non-finite, or
rejected expected selection is explicitly incomplete; unrelated runtime
occupants never enter the exact allowlist. The
schema-2 fixture identity is `tamriel-cell-0000392c-transform-set-v1`.

The prior post-tail capture was ready with seven complete ranges but lacked
X-only input and had zero exact matrix classes. It remains historical and is
not relabelled. Runtime loading and bit-exact native sin/cos behavior remain
**Inference/design** pending a later authorized capture; no repeat or
promotion is implied.

## 2026-08-21 controlled capture and direct-tail closure correction

**Confirmed capture evidence:** One isolated schema-2 capture completed
operationally with owner-only artifacts and an exact manifest. It was
`partial-code` with 295 samples, six code ranges, complete sample selection,
and incomplete direct-callee/control-flow completeness. Both existing exact
fallbacks were accepted. `0x3A8DF0..0x3A8E10` was CFG-complete, while
`0x153B7A0..0x153B7F8` failed `branch_out_of_range` at reachable E9 tail sites
`0x153B7C8` and `0x153B7F1`, both targeting `0x153C450`. It lacked X-only
input and had zero exact matrix classes, so it is not promotable and no repeat
was justified.

**Confirmed PE metadata / Inference runtime behavior:** Bounded exception
metadata identifies exactly one x64 unwind interval
`0x153C450..0x153CD10` (length `0x8C0`) covering the observed E9 tail target;
it is not a third leaf and is not added to the allowlist. The implementation
now emits reachable external direct unconditional JMPs as structured tail
edges, resolves them through the existing exact unwind closure, and requires
exact unwind-begin, module, overlap, cap, and arithmetic checks. External
conditional branches remain partial when out of range. Matching loaded unwind
lookup and post-edit runtime closure remain **Inference/design** until a future
capture.

## 2026-08-21 initial cfg01 leaf-range fallback design (historical)

**Historical status:** The cfg01 unresolved-target facts were **Confirmed**
from existing normalized evidence. At that initial design boundary, fallback
acceptance was **Inference/design** because no post-change capture had yet
occurred; no launch, private-byte reread, final modlist validation, or
promotion had occurred then.

The initial two supported unwind-less leaves were REL `24374→24375`, bounded
by `0x3A8DF0..0x3A8E10`, and REL `109629→109630`, bounded by
`0x153B7A0..0x153B7F8`. The endpoint IDs provide bounded read envelopes only.
The runtime path resolved both IDs with CommonLib, required exact target/start
and start/end RVA matches, checked module/readable/executable bounds, and
scanned every envelope address for a Windows unwind overlap. Only an accepted
exact leaf entered the existing Zydis CFG at its exact start; CFG escape,
decode failure, unsafe transfer, or cap remained partial. The general unwind
lookup stayed primary and no nearest-ID fallback was permitted.

## 2026-08-21 instruction-boundary-aware control-flow milestone

**Status:** Synthetic/offline implementation evidence only. No Skyrim launch,
private capture reread, final modlist validation, or native promotion occurred.

The former raw byte-prefix classifier was replaced by a pinned Zydis 4.1.1
decoder. It explores only instructions reachable from unwind-range entry zero,
claims non-overlapping exact boundaries, requires every resolved relative
branch destination to remain inside the range and land on a boundary, follows
conditional target plus fallthrough, follows unconditional target only, and
treats near `RET` as terminal. Near relative calls are structured edges with
call offset/length/displacement/destination; in-range calls are modeled in the
same graph and out-of-range calls enter the bounded recursive unwind-range
closure.

The concrete reachable `EB 0A` pattern is now complete when its destination is
the decoded return boundary. Unsafe/truncated/invalid, outside or overflowing
branches, middle/overlapping targets, indirect/far calls or jumps,
far/privileged/system/interrupt/syscall/undefined transfers, unclassified
control-flow categories, and deterministic range/instruction/worklist/direct-
call caps remain incomplete. Unreachable bytes are deliberately outside the proof
boundary, so opcode-like bytes in padding/immediates do not create edges.
The closure deduplicates exact `(entry,begin,end)` ranges and marks
unresolved/capped/unsafe/overlapping closure edges incomplete. Schema 2,
capture isolation, sample selection, strict three-run analyzer, promotion
requirements, and offline placement/collision/CGID behavior are unchanged.

The review correction requires the target and every queued direct callee to
equal its exact unwind-range begin; interior/funclet entries are partial and
are not analyzed. Pending work items are copied before closure-vector growth.
UD0/UD1 now fail closed alongside UD2. XBEGIN/XEND/XABORT remain unresolved;
Zydis 4.1.1 classifies JRCXZ/LOOP/LOOPE/LOOPNE as short
`ZYDIS_CATEGORY_COND_BR` forms, and both conditional paths are explored. A
reverse worklist-order fixture proves
that a later path cannot branch into a previously decoded multi-byte
instruction.

**Evidence:** Zydis tag commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc` provides the full decoder at
`include/Zydis/Decoder.h:257-259`, branch metadata at
`include/Zydis/DecoderTypes.h:416-438,1066-1088`, and operand metadata at
`include/Zydis/SharedTypes.h:203-234`. vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` selects port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138` (Zydis 4.1.1 port-version 1).
The pinned container package/link build and strict-Werror synthetic C++ test
passed. Native target completeness is still Unknown until a future authorized
capture supplies decoded bytes; this milestone did not require or perform one.

## 2026-08-21 pre-hardening safe-failure update

**Status:** No native evidence was produced by the pre-hardening attempt. One
fresh corrected-schema isolated launch passed the pre-existing-process guard
and loaded the pinned Skyrim executable/plugin inputs, but it did not emit the
fixture completion marker or a schema-2 record within the bounded wait. The runner then failed
closed while snapshotting its missing `gamescope.log` failure artifact and
cleaned the dedicated runtime child. The private diagnostic is retained as
invalid/non-evidence; no analyzer result or promotion claim is made. Further
launches wait for a runner failure-path/startup correction.

## 2026-08-21 finalization recovery and one valid retry

**Confirmed:** The private runner now performs bounded, no-follow discovery of
exactly one owner-only `GrassOracle.log` below the dedicated Documents root,
accepting both the historical and standard Skyrim candidate locations. It
redirects Gamescope output to the dedicated runtime child, allows graceful
output completion after prefix shutdown, and attempts metadata and hash-list
finalization for incomplete outcomes when the initialized state permits it.
Missing, multiple, symlink,
hardlink, oversize, and unsafe candidates are explicit failure statuses. Any
observed symlink anywhere below the root blocks a valid candidate, while a
same-UID namespace race between path checks remains outside the portable API
guarantee. Incomplete outcomes only *attempt* to preserve safe diagnostics:
metadata and `SHA256SUMS` are readback-verified, exact-set checked, and any
write failure is non-success. `proton-logs` is optional and outside the success
manifest; a live owned child is retained if bounded cleanup cannot prove it is
gone.

The first post-hardening invocation was refused after an unrelated Skyrim
process appeared between read-only checks. It launched no game: the disposable
owner-only runtime child created before refusal was removed by cleanup, leaving
only the empty retained capture directory. After that process exited naturally,
one new child was the sole actual game launch and completed with
`capture_complete=true`, `failure_stage=complete`, and all diagnostic booleans
true: launch observed, Oracle log found and preserved, completion marker and
schema-2 record found, Gamescope and both INI artifacts preserved, required
artifacts valid, and cleanup complete. Its normalized record is `partial-code`
with 295 samples and three code ranges; direct-callee and sample-selection
completeness are true, while control-flow completeness is false because the
target range is incomplete (both direct-callee ranges are complete). The one
valid record is not sent to the three-run analyzer and cannot promote the
native convention; further repeats await Sol review and a classifier-boundary
decision.

Status: bounded opt-in runtime experiment; native evidence is not yet
promoted.

The experiment uses the project-authored exact Tamriel CELL `0x0000392C` load
path at `(5,35)` and no final modlist or user profile. Each fresh process
validates Skyrim 1.6.1170 and the private Address Library hash, resolves ID
19753, obtains its exact unwind range, and records native `GetTransform`
outputs only for the six allowlisted static REFR IDs. Dynamic and unrelated
runtime occupants are excluded; missing, duplicate, changed, or unsafe
expected records make selection incomplete. The fully-loaded CELL and six
reference-attachment gates bound selection; output is sorted by FormID.
The records retain only raw float bit patterns, stable FormIDs, parent CELL
IDs, code-range RVAs, and SHA-256 values in the public summary; raw code and
logs remain ignored private artifacts.

The analyzer consumes exactly three fresh captures. It rejects malformed,
truncated, wrong-runtime, wrong-bounds, duplicate, missing, inconsistent, and
raw-code-bearing records. It explicitly handles partial status as
inconclusive. The clean-room comparator covers six Euler orders, sign variants,
and transpose variants with exact native-f32 matrix bits; an unsupported lane
is explicit inconclusive evidence. The former bounded numeric fallback is
diagnostic-only and cannot promote. The runtime scanner
marks unresolved direct calls and unsafe/truncated relative or indirect/far
control transfers (`E9`/`EB`, `FF /2`, `FF /3`, `FF /4`, and `FF /5`) partial,
and emits range-level `complete` from that same conservative classifier, so
this mode cannot silently treat incomplete data flow as complete.

The default analyzer rejects schema 1. For the archived runs only, the
explicit `--legacy-schema-1-partial` command accepts their bounded old shape,
projects approved fields in memory, forces `control_flow_complete:false` and
`partial-code`, and produces no promotion result. The command and digest are
recorded in the research log.

The decisive gate requires an identity case, all three individual axis cases,
one genuinely noncommuting finite XYZ case, stable repeated corrected-schema
results, complete direct-callee/control-flow coverage, supported comparator
domain, one unique candidate equivalence class, and exact matrix-bit coverage.
Runs 7-9 are archived schema-1 records; conservative migration sets
control-flow completeness false. They have no X-only sample, produce one
canonical class with two aliases, and the clean-room comparator confirms
2655/2655 exact matrix bits with zero reported error. Until that gate passes,
`normalized-reference-space-v1-rz-ry-rx` stays a project diagnostic and no
REFR-to-NiAV or collision-body semantics are inferred.

The private runner's cleanup first renames the fresh child to a randomized
quarantine name under the held root descriptor, revalidates device/inode and
owner-only state, and then removes only the verified quarantine tree. A
detected basename/quarantine replacement is left as residue and fails closed.
Portable Python filesystem APIs do not guarantee safety against an adversarial
same-UID process racing the namespace; that threat is explicitly Unknown.
