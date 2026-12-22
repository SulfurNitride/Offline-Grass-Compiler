# Replacement owner-thread hardware-breakpoint/VEH observer

Date: 2026-08-23

## Question

Can the pinned SetRotation helper and post-call boundary be observed without
executing a generated RSP-changing cave whose unwind metadata is unproven?

## Current admission boundary

The generated `WindowsContextObserver` is deliberately rejected with
`unwind-metadata-unproven` before it validates sites, allocates a cave,
suspends a thread, writes a patch, publishes callback state, or executes a
sample. RIP-relative relocation and transaction tests remain **Confirmed
synthetic groundwork** only. The public capture record remains absent; no
exact-three runtime capture is permitted.

## Implemented fixture-first architecture

1. A controller thread owns installation and restoration. It identifies the
   owner thread through an explicit handle/token, saves the Windows-exposed
   DR0-DR3/DR6/DR7 state (DR4/DR5 are not claimed), and proves two free local
   execute slots before changing anything.
2. The owner thread reaches a lock-free event handshake and deliberately waits
   while the controller writes the two execute breakpoints and enables only the
   required local bits. The controller then releases the owner. No self
   `SetThreadContext`/`GetThreadContext` path is used.
3. A minimal allocation-free VEH checks exception code, debug status, thread
   identity, generation, and the two expected instruction addresses. Matching
   events copy the `CONTEXT` into a fixed-capacity record and return the
   appropriate continue status; unrelated exceptions pass through.
4. The owner processes the records outside the handler. Disarm first drains
   active handlers, restores and readback-verifies the complete saved exposed
   debug state, resumes the owner, then removes the VEH. Every VEH entry is
   counted before dispatch; removal clears dispatch first and boundedly drains
   already-entered callbacks. If restoration, removal, or early-entry drain
   cannot be proven, the state remains retained-disabled and the object is
   fail-stop protected rather than destructed. Every core exception entry is
   counted before identity/state admission; disarming exact owned traps are
   consumed without samples while that barrier drains, and mismatched events
   continue search. Disarm rechecks the counter under owner suspension and
   boundedly resumes/retries if an entry was active. The arm/disarm handshake
   uses `SignalObjectAndWait` on the request event itself, so controller
   suspension begins only after the consumed request has parked the owner;
   timeout zero is rejected before publication, and a post-publication timeout
   or wait failure is fail-stop rather than cancel/retry.

The host core tests cover two-free/occupied-slot planning, DR6/DR7
preservation, generation/thread/RIP/status filters, bounded capacity,
duplicate and out-of-order normalization, operation-specific rollback
(including no-write pre-arm context drift and concrete rollback failure
reasons),
retained-disabled handling, exact armed-context disarm TOCTOU rejection, and
idempotent disarm. The Windows fixture target
also checks controller/owner separation, singleton rejection, exact two-site
RIP/RSP relationships, repeated pairs, unarmed worker isolation, unrelated
single-step pass-through, and post-disarm silence. It compiles under the
pinned clang-cl/llvm-ml-18 toolchain. A fresh project-owned Proton 10.0
diagnostic reached all 13 calls and disarmed cleanly, but the instrumented
fixture exited status 1 (expected fail-closed assertions): normal Proton
delivered zeroed DR0-DR3/DR6/DR7 fields to the VEH, so the
strict observer published no samples; a fixture-only fallback observed 26
exact entry/post traps. Exact-prefix cleanup proved zero processes and
removed only its fresh root in one invocation. This is a bounded Proton
compatibility result, not native-Windows proof, and no Skyrim/helper ABI
capture was attempted.

## Lifecycle boundary

**Confirmed:** `SKSEPluginLoad` registers the message listener and does not
install this observer. The collision path queues `RunDemand` at `kDataLoaded`,
and `RunDemand` queues `RunCapture`; `CaptureModel` owns the synchronous
sample/disarm stack in the current source.

**Inference/Unknown:** The task executor is not proven to be the process main
thread, and single-task-thread exclusivity is not established. The replacement
must therefore bind an explicit owner thread and handshake rather than assume
either property.

## Evidence classification

**Confirmed:** The source gate rejects the current cave before mutation; the
replacement core and project-owned fixture target compile, and strict host
tests pass. The controlled Proton diagnostic reached exact fixture RIP/RSP
relationships and disarmed, but normal Proton zeroed the delivered debug
register fields, so no helper/Skyrim ABI sample was accepted. No Skyrim launch
or private byte record exists.

**Unknown:** Native-Windows debug-register behavior, behavior under a
debugger/anti-cheat, VEH ordering with other handlers, task scheduling, and
ABI ownership remain Unknown. The Proton diagnostic is not evidence for
general or production-context behavior.

## Proton source diagnosis and next experiment

**Confirmed source evidence:** Valve Wine revision
`b8fdff8e1f855b5276ec4ddca0f31b2792554322` separates cached debug-register
state from signal RIP/RSP and exception-address construction in
`dlls/ntdll/unix/signal_x86_64.c:400-430,810-850,940-970,1030-1060,1140-1165,1365-1395,2255-2285`;
server ptrace register access is in `server/ptrace.c:450-530`, remote context
requests in `server/thread.c:1900-2020`, and Wine's own hardware-breakpoint/TF
expectations are in `dlls/ntdll/tests/exception.c:2875-2920`. `WINEDEBUG` is
logging configuration, not a register-delivery contract. The Proton release
tag is `proton-10.0-4b` with abbreviated release commit `e91ca2b`; the exact
installed patchlevel/embedded Wine revision is **Unknown**.

**Inference/Unknown:** Those sources are consistent with a remote-arm/owner-
cache split behind the zeroed Proton VEH fields, but TF, debugger, and other
DR causes cannot be distinguished by owner TID, exact RIP, and armed state.
The smallest decisive experiment is native Windows versus the exact installed
Proton binary, each with one-site remote-arm/self-arm and TF controls under
`WINEDEBUG` unset and `+seh`. No production DR6 predicate is widened from this
diagnosis.

## Pinned sources

- SKSE commit `6498c52871859c92ab584ab97112f798b409698d`,
  `Hooks_Threads.cpp:313-360` (thread/context lifecycle precedent).
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `Interfaces.cpp:1149-1169` (task/interface lifecycle precedent).
- Official Microsoft APIs were retrieved 2026-08-23; exact URLs and their
  limitations are listed in `docs/SOURCES.md`.

Implementation references: `src/OwnerThreadVehObserver.h:1-315`,
`src/OwnerThreadVehObserver.cpp:47-676`,
`src/OwnerThreadVehObserverWindows.h:13-116`,
`src/OwnerThreadVehObserverWindows.cpp:11-649`,
`tests/OwnerThreadVehObserverTests.cpp:1-659`,
`tests/OwnerThreadVehFixtureTests.cpp:1-336`,
`tests/test_owner_thread_veh_request_contract.py:1-87`,
`src/Plugin.cpp:379-435`, `src/CollisionProbe.cpp:3038-3050,3670-3721,3791-3867`,
`src/RestorableContextHook.cpp:445-466,1661-1691`, and ADR-0052.
