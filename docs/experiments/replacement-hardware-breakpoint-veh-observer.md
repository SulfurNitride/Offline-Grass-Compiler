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

## Proposed fixture-first architecture

1. A controller thread owns installation and restoration. It identifies the
   owner thread through an explicit handle/token, saves all DR0-DR7 state, and
   proves two free debug-register slots before changing anything.
2. The owner thread reaches a lock-free event handshake and deliberately waits
   while the controller writes the two execute breakpoints and enables only the
   required local bits. The controller then releases the owner. No self
   `SetThreadContext`/`GetThreadContext` path is used.
3. A minimal allocation-free VEH checks exception code, debug status, thread
   identity, generation, and the two expected instruction addresses. Matching
   events copy the `CONTEXT` into a fixed-capacity record and return the
   appropriate continue status; unrelated exceptions pass through.
4. The owner processes the records after SetRotation, outside the handler, and
   then reaches a second handshake. The controller atomically disables the
   generation, restores the complete saved DR0-DR7 image, removes the VEH, and
   verifies disabled state. If removal or restoration cannot be proven, the
   handler remains installed but atomically disabled for process lifetime.

The fixture must cover two free slots, occupied slots, DR6/DR7 preservation,
generation races, repeated entry/exit, unrelated exceptions, owner mismatch,
handler reentrancy, controller timeout, restore failure, and process-lifetime
failed removal. Only after those tests pass can a separate review decide
whether a private runtime fixture is authorized.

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

**Confirmed:** The source gate and synthetic transaction tests reject the
current cave before mutation. No replacement VEH, hardware-breakpoint state,
runtime capture, Skyrim launch, or private byte record exists.

**Unknown:** Windows debug-register behavior under a debugger/anti-cheat,
VEH ordering with other handlers, exact instruction-boundary exception
semantics, task scheduling, and ABI ownership remain Unknown.

## Pinned sources

- SKSE commit `6498c52871859c92ab584ab97112f798b409698d`,
  `Hooks_Threads.cpp:313-360` (thread/context lifecycle precedent).
- CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `Interfaces.cpp:1149-1169` (task/interface lifecycle precedent).
- Official Microsoft APIs were retrieved 2026-08-23; exact URLs and their
  limitations are listed in `docs/SOURCES.md`.

Implementation references: `src/Plugin.cpp:379-435`,
`src/CollisionProbe.cpp:3038-3050,3670-3721,3791-3867`,
`src/RestorableContextHook.cpp:445-466,1661-1691`, and ADR-0052.
