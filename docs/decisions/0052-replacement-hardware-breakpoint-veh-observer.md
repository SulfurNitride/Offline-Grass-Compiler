# ADR-0052: Replacement owner-thread hardware-breakpoint observer

Date: 2026-08-23

Status: Proposed for development work only

## Decision

The current generated context-cave observer is not runtime-admitted. Its
conditional RSP frame, `RtlCaptureContext` call, nested callback call, and
process-lifetime cave have no project-proven Windows unwind metadata. The
admission gate therefore returns the distinct
`unwind-metadata-unproven` failure before cave allocation, thread
quiescence, patch writes, callback publication, or sample execution.

The next observer architecture is a fixture-first, two-slot x64 hardware
breakpoint observer. A separate controller thread installs and restores DR0
through DR7 for the owner thread while that owner deliberately waits at a
lock-free event handshake. A minimal allocation-free vectored exception
handler captures only the `CONTEXT` and breakpoint identity; the owner thread
processes the fixed-capacity record after SetRotation. The controller must
save and restore all debug registers, prove two free slots, use a generation
and state protocol, and keep failed removal atomically disabled for process
lifetime. Unrelated exceptions pass through.

No implementation or runtime integration is included in this checkpoint.
Exact-three ABI capture remains prohibited until the replacement is tested
with synthetic fixtures and independently reviewed.

## Evidence classification

**Confirmed:** The current observer admission gate is tested as a zero-mutation
failure, and the existing relocation/transaction groundwork remains synthetic
only.

**Confirmed from official documentation:** A controller thread is required for
the debug-register protocol because self `SetThreadContext`/`GetThreadContext`
is invalid or unpredictable under the documented thread-context restrictions.
This does not establish which Skyrim task thread owns the SetRotation call.

**Unknown:** VEH ordering, debug-register virtualization, debugger interaction,
thread/task exclusivity, and whether the owner task is the process main thread
remain unproven. No implementation may infer those properties from the
current SKSE callback lifecycle.

Implementation references and upstream/API pins are recorded in
`docs/SOURCES.md` and `docs/experiments/replacement-hardware-breakpoint-veh-observer.md`.
