# ADR-0056: Closed cleanup failure stages and evidence

Date: 2026-08-24

Status: Accepted for development work only

## Decision

The cleanup transaction also reaps tracked direct-child zombies immediately
before exact scans. The bounded helper at
`scripts/observer-process-lifecycle.sh:1-1277` never signals or waits on a live
or identity-unproven PID; it only clears a tracked variable after safe reap.
This ordering protects final scans from zombie metadata without changing the
scanner's strict missing-environment policy for arbitrary processes.

The runner maintains a capped unique sensitive-FD list. External child shells
close only registered FDs before Proton/Gamescope/wineserver exec, while the
parent and trusted descriptor validators retain required handles.

The isolated runner treats a validated admission and cleanup as separate
transactions. `observer-process-lifecycle.sh:1-1277` records the first closed
cleanup/runtime-retain stage and reason from an allowlisted table. Dynamic
`OBSERVER_PREFIX_SCAN_ERROR` text remains private diagnostic context and is
never used as a success decision. A semantic admission that reaches the EXIT
trap but cannot prove cleanup and runtime-root retention returns status 1 and preserves
the runtime root.

For that failure-only path,
`run-oracle-large-ref-merge-isolated.sh:176-230` invokes
`tools/write_observer_cleanup_failure.py:1-225` with the already held capture
directory descriptor and identity. The writer creates an exclusive,
descriptor-relative, no-follow `CleanupFailure.json`, fsyncs and fully reads it
back, and re-attests the directory entry and held directory identity. The
record is schema 1, deterministic, bounded, and contains only the event,
status, closed stage/reason, cleanup/retain statuses, and scoped-mode bit. A
marker-write failure does not authorize a success claim.

Automatic runtime-root deletion is removed. The
`observer_finalize_runtime_root_retained` boundary at
`scripts/observer-process-lifecycle.sh:1172-1237` requires cleanup success,
scope safety, a fresh exact zero-process scan, and held FD/device/inode
identity agreement. It reports the canonical retained root and performs no
directory mutation. Garbage collection/deletion is a separately unsupported
parent-owned design boundary; the historical suppressed-command cause remains
**Unknown**. The old removal helper and all automatic deletion paths are
absent rather than unsupported fallbacks.

## Evidence classification

**Confirmed:** Synthetic marker tests cover deterministic content, preexisting
objects, unlink/replacement/symlink attacks, and closed-code rejection. The
prior stock admission run returned status 1 with its runtime root preserved,
but predates this stage marker and therefore has no retroactive marker or
closed failure reason. A later separately approved harmless dummy probe under
`ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service` returned
status 0 with the exact complete diagnostic and retained marker; read-only
checks proved the unit collected with an empty cgroup and no surviving scoped
process. This confirms cleanup/collection/retention transport only.

**Unknown:** The earlier opt-in probe reached the transient service boundary
but returned status 1 without diagnostics, so its exact production failure
remains unclassified. It created no Proton/Skyrim process and its temporary
test directory was owned by the test harness. The later successful harmless
probe does not classify that historical failure, prove Proton/Skyrim/stock
behavior, or establish map semantics. Automatic deletion remains unsupported
and no further runtime probe is implied by this evidence.

**Safety boundary:** No recursive directory descent or deletion occurs in the
current process, so bind-mount traversal is eliminated by design. The
preserved historical root also contains an accidentally removed/recreated
empty `dummy-runtime` subtree from diagnosis and is no longer pristine
filesystem-state evidence; parent/evidence files were not removed.

Implementation references: `scripts/observer-process-lifecycle.sh:595-877`,
`scripts/run-oracle-large-ref-merge-isolated.sh:176-207`,
`tools/write_observer_cleanup_failure.py:1-225`,
`tests/test_observer_cleanup_evidence.py:1-287`, and
`tests/test_observer_cgroup_scope.py:459-538`.
