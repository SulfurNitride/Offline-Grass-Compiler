# ADR-0051: Exact-prefix bounded observer process cleanup

Date: 2026-08-23

Status: Accepted for development work only

## Decision

The isolated collision runner must treat Proton/Wine cleanup as a bounded
transaction. It tags the launcher, external observers, and configured
dedicated-prefix wineserver helpers with the exact canonical ownership
variables, invokes the helper with `-k` and then bounded `-w`, and scans `/proc`
for same-UID processes whose
normalized `WINEPREFIX` and `STEAM_COMPAT_DATA_PATH` exactly match the
validated runtime paths. For each TERM/KILL, the scanner opens a pidfd before
final starttime/environment revalidation and sends only through that retained
descriptor; there is no numeric-PID fallback. Direct helper/observer/launcher
waits are read-only and bounded during normal cleanup; any remaining exact
matches are signaled only by the scanner, with escalation within fixed
deadlines. A narrow exception is allowed after the descriptor-bound capture
helper itself fails: its still-live direct `subprocess.Popen` child may be
targeted through that sole Popen handle with bounded `.terminate()`/`.kill()`
followed by bounded `.wait()`/reap. The handle is the ownership boundary, so
that child PID cannot be reused before its sole owner waits; this exception is
not prefix-identity signaling and does not authorize arbitrary numeric PID,
process-group, or process-name signaling. A nonzero idle
`wineserver -k/-w` status is advisory when the subsequent exact scan proves
zero owned processes; scan, identity, pidfd, signal, and remaining-process
failures return failure.

Runtime-root deletion is not part of this boundary. After cleanup success and
a fresh exact zero-process scan, the lifecycle verifies the real root and its
held directory FD/device/inode identity, reports the canonical retained root,
and performs no directory mutation. Linux has no identity-bound `rmdir` and a
name race could delete a same-UID replacement; a parent-owned GC primitive
must be designed and proven separately.
Normal and signal/trap cleanup is idempotent. Failure preserves the runtime
root and capture evidence. Process names,
normal Steam/Proton state, broad `pgrep`, and PID-only ownership are not valid
cleanup authorities. A same-UID runtime-cwd candidate with mismatched or
partial ownership metadata blocks cleanup; complete unrelated-prefix metadata
with cwd outside the runtime is ignored. Post-KILL observation is bounded and
`wait` is called only after gone/zombie proof.

For the large-reference admission runner, this policy is strengthened by a
mandatory transient user-systemd ownership boundary before any Proton child
or prefix mutation. The pinned host rejects `--scope --wait` together, so
`--service-type=exec --wait --collect` with `KillMode=control-group` is the
tested equivalent. The inner process validates the exact generated unit below
the current user's unified `app.slice`, holds its cgroup directory
device/inode and bounded `cgroup.procs`, and passes that descriptor to the
lifecycle/scanner. Scoped scan/verify/signal enumerates only held-cgroup PIDs
and rechecks membership around pidfd opening and exact ownership validation.
It never falls back to a global process census or numeric signal; malformed or
partial metadata or a foreign UID for an inside-cgroup candidate fails closed.

Scanner output capture is likewise descriptor-bound. The admission and
collision runners hold the fresh runtime-directory descriptor and export its
device/inode identity to the lifecycle. The trusted capture helper creates a
bounded anonymous `O_TMPFILE` against that descriptor and reads only from its
held descriptor; no namespace entry can be replaced or requires unlinking.
Scoped scanner children inherit only the authenticated cgroup descriptor;
unscoped children inherit none. Lifecycle callers without runtime identity
fail closed; pathname temporary capture is not an accepted fallback.

## Rationale

`wineserver -k` alone does not establish that service children have exited.
Deleting a prefix while its `winedevice.exe` descendants retain deleted cwd
paths creates long-lived process leaks and destroys the evidence needed to
diagnose them. Exact environment identity plus starttime revalidation bounds
ownership, while the held pidfd prevents PID reuse from widening a signal
operation.

## Evidence classification

**Confirmed:** Focused project-owned lifecycle/scanner tests and one bounded
non-Skyrim Proton `cmd.exe /c exit` smoke passed; the smoke removed its fresh
runtime root and left no matching Wine process. The earlier 44-process
incident is confirmed from the project-owned prefix audit. No Skyrim process,
normal Steam prefix, private modlist, runtime capture, or ABI promotion was
used.

**Unknown:** This does not prove cleanup behavior for every Proton release,
host `/proc` policy, or unreadable stale descendant. Such ambiguity remains a
fail-closed condition and must not be silently converted into success.

**Confirmed synthetic:** Scoped helper trust is a complete process chain:
the capture helper is directly parented by the authenticated runner, and the
scanner is directly parented by that helper. The scanner revalidates its own
UID, starttime-bearing `/proc` metadata, and held-cgroup membership before the
census; a real subprocess sibling-forgery regression fails closed.

**Confirmed synthetic:** The descriptor-bound capture helper has a separate
bounded refusal protocol (`error_size` plus ASCII/backslash-escaped hex
payload). Lifecycle reads exactly one newline-terminated record through a
direct-child coprocess, performs a second EOF check, and retains the generic
fail-closed result for malformed or trailing helper output; success scanner
protocol is unchanged. The exact operation behind the preserved dummy refusal
remains Unknown.

Implementation references: `scripts/observer-process-lifecycle.sh:1-1277`,
`scripts/observer-prefix-process-scan.py:1-843`,
`scripts/observer-cgroup-scope.sh:1-103`,
`scripts/observer-cgroup-scope.py:1-171`,
`scripts/run-oracle-collision-isolated.sh:100-297,350-679`, and tests under
`tests/test_observer_prefix_*` plus `tests/test_observer_cgroup_scope.py:1-2651`.
