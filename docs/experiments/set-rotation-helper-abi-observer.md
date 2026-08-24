# Schema-20 helper entry/exit observer (bounded helper-entry relocation)

Date: 2026-08-23

## Question

Can the pinned helper at RVA `0xA89B70` be observed through the already
verified SetRotation call without guessing its ABI or publishing proprietary
runtime bytes?

## Design boundary

The development-only mode is admitted only for pine04 and only after the
existing exact final SetRotation range, direct call at `0xBE65FE`, helper
range, closure, and SHA-256 evidence have passed. It observes helper entry and
the straight-line post-call site at `0xBE6603`; it never calls the helper
directly. Entry callbacks accept a sample only when a safely readable stack
return slot equals the normalized post-call address. Context snapshots and
readability-checked motion/quaternion memory candidates are kept in bounded
private storage while the public record retains only normalized RIP/return
RVAs, MXCSR, register-role masks, and exact XMM bits.

The observer must validate instruction boundaries before mutation, use a
caller-owned quiescence state, install transactionally, reject relative or
unsupported RIP-relative displaced instructions, and restore every patch
before returning public evidence. A failed restoration is non-evidence and must retain callback
state safely until the process can terminate; it must never leave a dangling
stack callback target. No rejection count is claimed unless the observer
actually records it.

## 0.3.61 relocation groundwork and 0.3.62 admission boundary

The implementation now admits one narrowly bounded exception to the earlier
relocation-free copy rule. A `SiteSnapshot` is first decoded into a fixed
`DisplacementPlan`; each record identifies a complete instruction, its encoded
disp32 field, and the resolved absolute target. Only ordinary 64-bit RIP-based
memory operands with no index or FS/GS segment are supported. The complete
operand byte range must be inside the audited module. Any non-NONE branch
metadata, interrupt/UINTR, SGX/VTX transition or system category, CET
non-ENDBR instruction, explicitly listed undefined/interrupt-return/TSX
mnemonics, and IP/EIP-relative form is rejected. At cave construction time,
the concrete copy address is known, and only the recorded four-byte
displacement is rewritten.

`ValidatePreparedSite` independently re-decodes the snapshot, compares every
plan record, reconstructs each target from the relocated instruction end, and
compares all copied bytes. The cave then validates the actual written copy and
flushes the complete generated cave. A missing/tampered plan, copied
opcode/displacement, wrong copy address/size, unsupported control flow,
outside-module target, or unrepresentable new displacement fails before
transactional patching.

Project-owned synthetic tests cover relocation-free bytes, one and multiple
positive/negative loads, first-complete-boundary selection, target bounds,
disp32 overflow, branch metadata, INT3/software-interrupt/UIRET, SGX/VTX,
EIP-relative, relative call/branch/return rejection, truncated decoding, and
prepared-copy tampering. Representative synthetic cases cover UD2, CET
INCSSPD, XEND, and XABORT; the full explicit mnemonic policy remains
fail-closed. The pinned helper's runtime capture remains
**Hypothesis/Unknown** even though the site selector now calls
`AnalyzeDisplacement` for each candidate; an exact-three capture is still
required for any ABI conclusion. The relocation analyzer is synthetic safety
groundwork only. In 0.3.62/0.3.63 the shared runtime admission gate rejects
the generated context cave with `unwind-metadata-unproven` before allocation,
quiescence, patching, callback publication, or sampling. The replacement
observer is implemented as a fixture-first core/Windows target, but its fresh
Proton diagnostic's instrumented fixture exited status 1 because the delivered
debug-register fields were zeroed; exact-three capture remains prohibited and the observer is not
integrated.

## Evidence classification

- **Confirmed:** Schema 20 C++/Python field shapes, bounded corpus count, exact
  entry/post RVAs, accepted-sample gates, role-mask bounds, and absent-on-other-
  fixture fail-closed behavior are covered by focused tests. The observer's
  fixed-capacity rejection counters (return mismatch/unreadable, reentrant,
  thread, and overflow) are retained only when read from the hook transaction;
  nonzero counters fail the ready contract. The first ABI run failed closed
  before installation and is non-evidence; its private log reports no
  relocation-safe boundary and no ABI fields were retained. The typed source
  diagnostic classifies `helper-entry` at `0xA89B70` as
  `displaced-instruction-unsafe`. One separate private window-only pine04 run
  produced exactly 16 lines for each of the implementation, target/post, and
  helper windows. Private inspection shows
  the helper's first safe boundary is followed by a RIP-relative SIMD load,
  while post-call `0xBE6603` begins on a safe 7-byte straight-line boundary.
- The raw windows remain ignored and are not part of the public schema. The
  relocator's synthetic proof is not a runtime observation of those bytes.
- **Hypothesis:** A complete accepted entry/exit sequence can identify the
  helper's input/output register ownership.
- **Unknown:** The observer has no accepted ABI runtime capture yet. ABI ownership,
  memory operands, helper arithmetic, SIMD association, hidden branches, and
  general input domain remain unresolved. Through-path output must not be
  promoted as helper behavior.

## Smallest decisive next experiment

The next experiment is live native execution of the implemented fixture-first
owner-thread hardware-breakpoint/VEH target: two execute slots, a controller
thread, a lock-free owner handshake, saved/restored DR0-DR3/DR6/DR7,
unrelated-exception pass-through, early-entry drain, and retained disable on
failed handler removal. Only after that implementation is independently
reviewed and passes live fixture diagnostics may three fresh isolated pine04
processes plus the pine05 absence control be considered. All accepted records
would need normalized agreement, zero rejection counters, and exact
motion/code restoration; even then they would establish only helper
input/output ownership hypotheses, not arithmetic or a production provider.

Implementation references: `src/CollisionProbeContract.h:13-39,424-456`,
`src/CollisionProbe.cpp:77-88,471-548,3038-3224,3732-3789`,
`src/RestorableContextHook.h:239-339,422-474`,
`src/RestorableContextHook.cpp:445-466,468-618,715-1092,1458-1637,1661-1691`,
`src/CollisionProbeContract.cpp:632-975,1658-1735,2058-2142`,
`tools/summarize_collision_capture.py:19-29,150-245,430-480,647-748,1910-1988`,
`scripts/run-oracle-collision-isolated.sh:1-35,195-209,519-583`,
`tests/CollisionProbeContractTests.cpp:398-458`, and
`tests/test_summarize_collision_capture.py:539-624`.
