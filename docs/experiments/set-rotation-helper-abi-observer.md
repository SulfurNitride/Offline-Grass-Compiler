# Schema-20 helper entry/exit observer (helper-entry boundary found)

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
RIP-relative displaced instructions, and restore every patch before returning
public evidence. A failed restoration is non-evidence and must retain callback
state safely until the process can terminate; it must never leave a dangling
stack callback target. No rejection count is claimed unless the observer
actually records it.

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
  The raw windows remain ignored and are not part of the public schema.
- **Hypothesis:** A complete accepted entry/exit sequence can identify the
  helper's input/output register ownership.
- **Unknown:** The observer has no accepted ABI runtime capture yet. ABI ownership,
  memory operands, helper arithmetic, SIMD association, hidden branches, and
  general input domain remain unresolved. Through-path output must not be
  promoted as helper behavior.

## Smallest decisive next experiment

Do not weaken relocation safety or launch a new hook architecture from this
diagnostic. The smallest architecture-changing experiment is a separately
reviewed return-hook/thunk design that preserves the real helper return address
and does not replay the RIP-relative entry instruction. If that design is
approved and implemented, it must first pass the existing transactional and
restoration tests, then exactly three fresh isolated pine04 processes plus the
pine05 absence run must agree on normalized evidence. Failed or partially
restored runs are rejected and are not evidence.

Implementation references: `src/CollisionProbeContract.h:13-39,424-456`,
`src/CollisionProbe.cpp:68-111,459-642,3143-3180,3703-3759`,
`src/RestorableContextHook.h:23-51,153-190,242-339`,
`src/RestorableContextHook.cpp:981-1055,1098-1172,1322-1348`,
`src/CollisionProbeContract.cpp:632-975,1658-1735,2058-2142`,
`tools/summarize_collision_capture.py:19-29,150-245,430-480,647-748,1910-1988`,
`scripts/run-oracle-collision-isolated.sh:1-35,195-209,519-583`,
`tests/CollisionProbeContractTests.cpp:398-458`, and
`tests/test_summarize_collision_capture.py:539-624`.
