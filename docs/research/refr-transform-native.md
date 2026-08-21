# Native TESObjectREFR transform boundary

## 2026-08-21 controlled capture tail-envelope update

**Confirmed normalized capture:** One isolated schema-2 capture completed with
owner-only artifacts and an exact manifest. It was `partial-code` with 295
samples, six normalized code ranges, complete sample selection, and incomplete
direct-callee/control-flow completeness. Both existing exact leaf fallbacks
were accepted. The `0x3A8DF0..0x3A8E10` range was CFG-complete; the
`0x153B7A0..0x153B7F8` range failed `branch_out_of_range` because reachable E9
tail sites `0x153B7C8` and `0x153B7F1` both target `0x153C450`.

**Confirmed PE metadata / Inference runtime behavior:** Bounded exception
metadata identifies exactly one x64 unwind interval
`0x153C450..0x153CD10` (length `0x8C0`) covering the observed E9 tail target;
this is not a third leaf and is not added to the no-unwind allowlist. The
scanner now emits reachable external direct unconditional JMPs as structured
tail edges, and the plugin resolves them through the same exact unwind closure
as direct CALLs. Exact unwind-begin, module, overlap, cap, and arithmetic
checks remain mandatory; external conditional branches remain partial when
out of range. Matching loaded unwind lookup and post-edit closure runtime
success remain **Inference** until a future capture. The capture lacked X-only
input and exact matrix classes, so it cannot promote and no repeat was
justified.

## 2026-08-21 instruction-boundary-aware control-flow update

**Confirmed implementation:** Native code-range completeness now uses the
pinned Zydis 4.1.1 x86-64 long-mode decoder. It starts at unwind-range entry
zero, decodes only reachable instructions, claims non-overlapping exact
boundaries, follows both paths of direct conditional branches, follows only
the target of direct unconditional branches, and treats ordinary near `RET`
as terminal. Direct near relative calls are emitted with structured
call-site/length/displacement/destination data; in-range destinations are
modeled in the graph and out-of-range destinations feed the bounded recursive
direct-callee closure.

The resolved target of every in-range relative branch must remain inside the
exact range and land on a valid boundary. Overflow, outside-range or
middle-of-instruction targets, invalid/truncated/overlapping decode,
indirect/far calls or jumps, far/privileged/system/interrupt/syscall/undefined
transfers, unclassified control-flow categories, and deterministic range,
instruction, worklist, and direct-call caps fail closed. Unreachable bytes in
the unwind range are not execution evidence, so
the observed legitimate `EB 0A` no longer causes a false partial when it lands
on a reachable boundary. The analyzer returns deterministic failure reasons;
schema 2 and aggregate completeness fields remain unchanged.

The runtime integration enforces the same entry boundary: the Address Library
target must be the exact unwind begin, and each out-of-range direct callee must
resolve to its unwind begin before it can enter the closure. Interior/funclet
entries fail partial and are not queued. UD0/UD1, transaction instructions,
and both worklist orders for middle targets are covered by synthetic tests;
Zydis 4.1.1 classifies JRCXZ/LOOP/LOOPE/LOOPNE as short
`ZYDIS_CATEGORY_COND_BR` forms, explicitly modeled as conditional relative
transfers. Pending closure items are copied before vector growth.

This is synthetic/offline evidence only. The existing private corrected retry
was not reread, no Skyrim process or new capture was used, no final modlist was
validated, and native transform/placement/collision/CGID promotion remains
**Unknown**. Upstream evidence is pinned to Zydis tag commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`,
`include/Zydis/Decoder.h:257-259`,
`include/Zydis/DecoderTypes.h:416-438,1066-1088`, and
`include/Zydis/SharedTypes.h:203-234`; vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` selects port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138` (4.1.1 port-version 1).

## Scope

This note defines the smallest safe runtime observation needed before the
project-normalized REFR placement convention can be compared with Skyrim
1.6.1170. It does not cover NIF root transforms, collision bodies, Havok/MOPP,
CELL/world attachment, or enable/parent state.

## Pinned source facts

**Confirmed:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` declares `OBJ_REFR::angle` and
`OBJ_REFR::location` as three-component fields at
`include/RE/T/TESObjectREFR.h:73-81`, and declares
`TESObjectREFR::GetTransform(NiTransform&)` at
`include/RE/T/TESObjectREFR.h:428`. Its implementation resolves Address
Library ID 19753 at `src/RE/T/TESObjectREFR.cpp:496-500`. The same source's
`NiMatrix3::SetEulerAnglesXYZ` at `src/RE/N/NiMatrix3.cpp:85-109` is a
candidate formula only; it is not native proof.

**Confirmed project target:** the audited private 1.6.1170 Address Library
maps ID 19753 to RVA `0x2E8890`; neighboring ID 19754 is not used as an end
bound. The capture obtains the exact loaded interval through
`RtlLookupFunctionEntry`, requires the target and complete interval to be in
committed executable/readable memory, and fails closed if any check fails.

## Capture contract

The opt-in `GRASS_ORACLE_MODE=refr-transform` plugin mode loads only the
project's controlled Riverwood cell fixture, then enumerates loaded REFR
static REFR objects restricted to that fixture CELL. It calls `GetTransform` without
changing reference data and records fixed-width input/output float bits,
stable FormID, form type, and parent CELL identity. The bounded sample set is
the lowest FormID set up to its cap, rather than traversal-order dependent; a
visited-reference bound is reported and causes a partial status if reached.
The target function and any bounded in-module direct-callee ranges are
hashed; each range carries the result of the instruction-boundary-aware Zydis
control-flow proof, and raw bytes remain private. The general unwind lookup is
primary. For cfg01's two established unwind-less leaf targets only, the exact
REL start/end pairs are resolved into bounded envelopes and accepted only
after target/RVA, module, readable/executable, and per-address unwind-overlap
checks. An accepted envelope is still required to pass Zydis from its exact
start; any unresolved fallback, unsafe/truncated relative transfer, indirect/
far `CALL`/`JMP`, envelope escape, or cap marks capture partial. The fallback
does not infer a function end from the next Address Library ID.

`scripts/run-oracle-refr-transform-isolated.sh` requires the audited executable
and Address Library hashes, creates a fresh `runtime/private` Proton prefix and
overlay, refuses a pre-existing Skyrim process, and quarantines its exact fresh
runtime child before removal. It revalidates the quarantine identity and leaves
residue on a detected replacement; adversarial concurrent same-UID namespace
mutation is outside the guarantee. The runner writes only private logs and
metadata. `tools/summarize_refr_transform_capture.py` requires exactly three
distinct process tokens and identical normalized semantics. Its explicit
`--legacy-schema-1-partial` switch imports only the bounded archived schema-1
shape in memory and forces partial evidence; default schema-2 validation still
rejects schema 1.

## Promotion gate

The comparator classifies observations independently of code order and requires
an identity case, individual X, Y, and Z axis cases, plus a finite noncommuting
XYZ case. It tests
all six Euler multiplication orders, independent sign choices, and transpose
variants using native matrix float bits. Candidate uniqueness is by the
equivalence class `(order, signs, transpose) ~ (reverse(order), -signs,
!transpose)`; all aliases are reported. Exact matrix-bit equality is reported
when it occurs; otherwise the bounded 2e-5 comparison is explicitly weaker and
cannot promote a convention. The archived runs 7-9 agree at normalized
semantic SHA-256
`515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`, but
lack X-only input and have no exact candidate. Conservative migration of their
older schema-1 records (which lack corrected control-flow metadata) leaves
them `partial-code`/`inconclusive`, not ready evidence. The corrected
comparator reports one admissible equivalence class with two aliases; X-only
is an independent shape requirement and cannot resolve that alias. Promotion
requires three fresh corrected-schema runs, complete direct-callee and
control-flow evidence, complete observation shape (including X-only), one
admissible equivalence class, and exact matrix bits. REFR-to-NiAV/root and
body composition require separate fixtures and remain Unknown.

## Current conclusion

**Unknown:** No native runtime observation is promoted by this milestone. In
particular, the existing `normalized-reference-space-v1-rz-ry-rx` placement
adapter remains a project diagnostic even if a future native matrix matches
its candidate. A noncommuting-root fixture and exact collision-body identity
are the smallest follow-up for later layers.

## Pre-hardening corrected-schema attempt

**Confirmed safe failure:** After clean-tree and hash preflight with no
pre-existing Skyrim process, one fresh isolated launch loaded SkyrimSE and the
rebuilt 0.3.43 plugin according to private diagnostics, but emitted no
schema-2 record or completion marker within the bounded wait. The runner
cleaned the child and failed closed while snapshotting a missing
`gamescope.log`. This is invalid/non-evidence and was not sent to the
analyzer; no native or offline behavior changed. The smallest follow-up is to
repair and independently exercise the incomplete-capture artifact path, then
repeat three fresh sequential runs.

## Latest corrected-schema retry

**Confirmed:** The runner finalization contract now attempts to preserve safe
existing diagnostics for incomplete outcomes, records an explicit bounded
failure stage and artifact booleans, hashes exactly the existing expected
top-level artifacts, and discovers one validated owner-only Oracle log under
the dedicated Documents root without following symlinks. Metadata and manifest
writes are readback-verified; failure cannot claim success. `proton-logs` is
optional diagnostic output outside the success manifest. The first post-hardening
invocation was refused when an unrelated Skyrim process appeared between
read-only checks. It launched no game: the disposable owner-only runtime child
created before refusal was removed by cleanup, leaving only the empty capture
directory. After that process exited naturally, one new child was the sole actual game launch and
completed with `capture_complete=true`, complete metadata/artifact validation,
a schema-2 record, and dedicated runtime cleanup. Its normalized record is
`partial-code` with 295 samples and three ranges,
`direct_callee_complete=true`, `sample_selection_complete=true`, and
`control_flow_complete=false`; the target range is incomplete while both
direct-callee ranges are complete. This is one valid record only; the strict
three-run analyzer and native promotion gate remain intentionally unrun.
