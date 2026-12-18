# Native-run outcome telemetry experiment

Date: 2026-08-25

## Question

Can the full collision runner expose a truthful terminal body/cleanup/
retention result after prelaunch setup without retaining raw Proton, native,
path, or command output?

## Static design and result

**Confirmed by offline behavioral tests:** `tools/write_collision_native_outcome.py`
publishes schema-1 `NativeRunOutcome.json` through the held capture-directory
FD. Exclusive `O_NOFOLLOW|O_CLOEXEC` creation, owner-only mode, bounded
allowlisted JSON, fsync, descriptor readback, entry inode, and directory
identity checks are required. The only statuses are bounded numeric runner
body, cleanup, and retention results. Fixed categories distinguish launch,
admission, native-log missing/unreadable/refused, publication, cleanup,
retention, and terminal outcomes.

**Confirmed by lifecycle tests:** cleanup and retention run before terminal
publication; body failure preserves its numeric status, cleanup failure is
also represented by the existing `CleanupFailure.json`, and a duplicate or
unwritable outcome cannot fabricate success. Setup-only remains outside the
native outcome boundary and publishes no outcome artifact.

**Confirmed by source audit:** when cgroup scope is enabled,
`observer_prefix_scan` passes the held cgroup descriptor and the scanner
enumerates `cgroup.procs`, not global `/proc`. The earlier permission-denied
observation was a separate manual unscoped check.

## Live status

The retained preflight-05 predates this artifact. Its native observer refusal
is the existing fail-closed `unwind_metadata_unproven` admission gate; its
numeric outer status and authoritative cleanup/retention remain **Unknown**.
No runtime or retry was performed for this experiment.
