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
waits are read-only and bounded; any remaining exact matches are signaled only
by the scanner, with escalation within fixed deadlines. A nonzero idle
`wineserver -k/-w` status is advisory when the subsequent exact scan proves
zero owned processes; scan, identity, pidfd, signal, and remaining-process
failures return failure.

Runtime-root removal is separate and allowed only after cleanup success and a
fresh exact zero-process scan. Normal and signal/trap cleanup is idempotent.
Failure preserves the runtime root and capture evidence. Process names,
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

Implementation references: `scripts/observer-process-lifecycle.sh:1-744`,
`scripts/observer-prefix-process-scan.py:1-650`,
`scripts/observer-cgroup-scope.sh:1-103`,
`scripts/observer-cgroup-scope.py:1-171`,
`scripts/run-oracle-collision-isolated.sh:100-297,350-679`, and tests under
`tests/test_observer_prefix_*` plus `tests/test_observer_cgroup_scope.py:1-509`.
