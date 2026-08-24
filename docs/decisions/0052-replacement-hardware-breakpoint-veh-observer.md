# ADR-0052: Replacement owner-thread hardware-breakpoint observer

Date: 2026-08-23

Status: Implemented as a fixture-first development component; runtime
integration remains prohibited

## Decision

The current generated context-cave observer is not runtime-admitted. Its
conditional RSP frame, `RtlCaptureContext` call, nested callback call, and
process-lifetime cave have no project-proven Windows unwind metadata. The
admission gate therefore returns the distinct
`unwind-metadata-unproven` failure before cave allocation, thread
quiescence, patch writes, callback publication, or sample execution.

The fixture-first observer is now implemented as a two-slot x64 hardware
breakpoint component. A separate controller thread installs and restores the
Windows-exposed DR0-DR3, DR6, and DR7 values for the owner thread while that
owner uses a finite event handshake. DR4/DR5 are not exposed by the Windows
`CONTEXT` contract and are not claimed. A minimal allocation-free vectored
exception handler captures only fixed-capacity `CONTEXT`/breakpoint records;
the owner processes them after the fixture call. The controller proves two
free local execute slots, uses state filtering (the Windows frame labels the
active core generation; independent stale-event generation rejection remains
platform-neutral core coverage), and preserves unrelated DR7 controls and
unowned DR6 status while armed, and restores the
complete original state on disarm. Singleton VEH registration is reserved
with CAS, and a process-static early-entry counter is drained after OS handler
removal. Failed restoration/removal remains retained-disabled and
fail-stop-protected for the object lifetime. Core entries are counted before
state/identity admission and disarm rechecks that admission under owner
suspension before mutating debug state; an active entry causes a bounded
resume/drain/suspend retry. An exact owned trap during disarming is consumed
without a sample. The owner signals the request and waits through
`SignalObjectAndWait`, so the consumed request itself proves the owner is
parked. A zero-timeout request is rejected before publication; once
`SignalObjectAndWait` publishes a request, timeout or wait failure is
fail-stop, with no Boolean cancellation/retry generation that could admit an
ABA race. Unrelated exceptions pass through.

The project-owned MASM fixture compiles and the host core tests pass in normal
and NDEBUG modes. A fresh exact-prefix Proton 10.0 diagnostic reached all 13
fixture calls and disarmed cleanly, but the instrumented fixture exited status
1 (expected fail-closed assertions) because normal Proton
delivered zeroed DR0-DR3/DR6/DR7 fields to the VEH. A fixture-only fallback saw
26 exact entry/post traps, while the strict observer published no samples.
This is a Proton compatibility boundary, not native-Windows evidence. No
CollisionProbe/Skyrim runtime integration is included, and exact-three ABI
capture remains prohibited until native fixture evidence and an independent
review authorize a later integration.

## Evidence classification

**Confirmed:** The current observer admission gate is tested as a zero-mutation
failure, the relocation/transaction groundwork remains synthetic only, and
the replacement core plus Windows fixture target compile under the pinned
toolchain. Strict host tests cover rollback, retained-disabled normalization,
capacity, duplicate, and out-of-order owned traps.

**Confirmed from official documentation:** A controller thread is required for
the debug-register protocol because self `SetThreadContext`/`GetThreadContext`
is invalid or unpredictable under the documented thread-context restrictions.
This does not establish which Skyrim task thread owns the SetRotation call.

**Confirmed compatibility boundary:** A controlled Proton diagnostic reached
all fixture calls and disarmed, but normal Proton delivered zeroed debug
register fields to the VEH; a fixture-only fallback observed the exact traps
while the strict observer published no samples.

**Confirmed source / Inference boundary:** Valve Wine revision
`b8fdff8e1f855b5276ec4ddca0f31b2792554322` separates cached debug-register
state from signal RIP/RSP and exception-address construction, while server
ptrace and remote context paths are distinct
(`signal_x86_64.c:400-430,810-850,940-970,1030-1060,1140-1165,1365-1395,2255-2285`;
`server/ptrace.c:450-530`; `server/thread.c:1900-2020`). This is consistent with a remote-arm/
owner-cache split, not proof of it; Wine's tests distinguish hardware DR6 B0
from TF BS (`dlls/ntdll/tests/exception.c:2875-2920`), and `WINEDEBUG` is only
logging configuration. The installed Proton tag is `proton-10.0-4b` (release
commit abbreviated `e91ca2b`), but its exact embedded Wine revision is
**Unknown**. The next experiment is native Windows versus exact installed
Proton one-site remote/self-arm with TF controls and WINEDEBUG unset/+seh.

**Unknown:** Native-Windows fixture behavior, VEH ordering with other handlers,
debug-register virtualization outside this Proton result, debugger
interaction, thread/task exclusivity, and whether the owner task is the
process main thread remain unproven. No implementation may infer those
properties from the current SKSE callback lifecycle.

Implementation references and upstream/API pins are recorded in
`docs/SOURCES.md` and
`docs/experiments/replacement-hardware-breakpoint-veh-observer.md`.
