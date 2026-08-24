# Exact-prefix collision observer process cleanup

Date: 2026-08-23

## 0.3.67 bounded capture-helper refusal

One controlled dummy run under unit
`ogc-large-ref-merge-20260824T115250Z-1192414-4718.service` returned status 1
after approximately 2.189 seconds at `cleanup-prefix-scan/scan-failed`, with
authenticated detail `status=2`, `descriptor-bound scanner capture failed`.
The unit was collected, no matching process remained, and
`/tmp/ogc-scope-probe-ft927p9y` remains preserved. An anonymous-open check
confirmed regular `O_TMPFILE`/`nlink=0` support on the earlier preserved
filesystem; the exact helper operation that failed remains **Unknown**. No
additional helper-diagnostic probe was run for that historical checkpoint.

The capture helper now reports caught refusal exceptions through a single
bounded ASCII/backslash-escaped hex line. Lifecycle consumes exactly one
newline-terminated record over a direct-child coprocess, performs a second EOF
check, and accepts only canonical nonzero byte-count, lowercase hex/cap, and
allowed-ASCII records; malformed or extra records remain generic fail-closed
errors. Success scanner output remains unchanged. Focused tests cover
non-ASCII backslash escaping, newline/control/path messages, caught exception
classes, oversize, malformed, duplicate, leading-zero, and trailing records.

## Question

Can the isolated collision runner stop all of its own Proton/Wine descendants
without killing unrelated Steam/Proton processes or deleting a prefix before
its service children exit?

## Confirmed incident boundary

The prior cleanup issued `wineserver -k` without waiting for service shutdown,
then removed the fresh runtime root. A later audit found 44 long-lived
`winedevice.exe` processes whose environment identified project-owned
`runtime/private/collision-loader-*/compatdata` prefixes; several cwd links
pointed at deleted directories. No Skyrim or GrassOracle process was active at
the audit. Root terminated only the verified project-owned identities with bounded
TERM/KILL cleanup, and no matching process remains. Raw game output and
private modlist data are not retained by this experiment.

## 0.3.61 cleanup design

The runner creates a fresh runtime root and retains its canonical runtime,
`STEAM_COMPAT_DATA_PATH`, and `WINEPREFIX` paths. Cleanup invokes the exact
configured Proton wineserver with `-k`, then bounded `-w`; these helpers are
tagged with the exact ownership variables and observed only for bounded
completion. They are never signaled by numeric PID. A bounded `/proc` scanner considers only same-UID processes
whose two environment variables normalize exactly to the saved paths under
the validated runtime root. Before every TERM or KILL, it opens a pidfd, then
rereads the process environment and `/proc/<pid>/stat` starttime while holding
that descriptor, and signals only through the pidfd. A changed/reused PID,
unavailable pidfd, unreadable Wine-like/runtime-cwd candidate, duplicate
ownership variable, or scan error fails closed. Unrelated prefixes are never
signaled by numeric PID or process name.

After the bounded observation window, exact remaining identities receive TERM
and then KILL only through the scanner's held-pidfd signal path. A same-UID runtime-cwd process with mismatched/partial ownership
variables blocks that scan; a complete different-prefix process with cwd
outside the runtime remains unrelated. Post-KILL observation is bounded and
`wait` runs only after a gone/zombie proof. The runner's normal, EXIT, INT, and
TERM paths are idempotent. It copies or preserves capture evidence before
deciding success. Runtime-root deletion is a separate operation gated by
cleanup success and a fresh exact zero-process scan; any failure leaves the
runtime root for diagnosis.

The capture helper has one deliberately narrower failure-only exception:
when its descriptor-bound scanner capture fails, the helper retains the direct
`subprocess.Popen` object and may call that object's `.terminate()`/`.kill()`
followed by bounded `.wait()`/reap. That child is owned solely by the live
Popen handle, so its PID cannot be reused before this owner waits. This is not
authority to signal arbitrary or prefix-identity processes; prefix cleanup
remains scanner-held-pidfd-only. The direct-child exception is covered by
`tests/test_observer_cgroup_scope.py` alongside the parent-retained/child-
closed FD boundary.

A configured `wineserver -k/-w` helper returning nonzero is advisory if the
subsequent exact scan proves zero owned processes; identity, scanner, pidfd
signal, and remaining-process failures remain fail-closed.

## 0.3.65 scoped ownership boundary

The large-reference admission runner adds a mandatory transient user-systemd
boundary before capture/runtime mutation. The pinned systemd rejects
`--scope --wait` together, so the implementation uses the tested
`--service-type=exec --wait --collect` service equivalent with
`KillMode=control-group`; the inner process proves the exact unique unit path
under the current user's unified `app.slice`. It holds the cgroup directory
device/inode and bounded `cgroup.procs` interface for cleanup.

In scoped mode the scanner enumerates only that held process list and proves
membership before and after pidfd opening and exact UID/starttime/two-variable
prefix revalidation. It does not inspect global `/proc`, use process names as
ownership proof, or signal numerically. Inside-cgroup foreign-UID, unreadable,
malformed, or partial identity blocks cleanup; outside-cgroup unreadable
processes are not inspected. Prefix initialization and registry Proton helpers are tagged
background children with finite observation windows; timeout preserves exact
evidence/root state for the scanner.

One later dummy run returned status 1 after approximately 2.210 seconds under
unit `ogc-large-ref-merge-20260824T112433Z-1169017-28712.service`, with
`runner-cleanup/cleanup-prefix-scan/scan-failed` and authenticated detail
`status=3`, `observer prefix scan refused: /proc/1169127/environ has no scoped
prefix identity`. The unit collected, no matching process remained, and
`/tmp/ogc-scope-probe-4bk4b8h7` remains preserved. The PID's capture-helper
attribution is an Inference; the repair authenticates the helper rather than
relaxing scoped census rules. No additional membership-diagnostic probe was
run for that historical checkpoint.

The repaired chain is **Confirmed synthetically**: the helper proves direct
runner parentage before spawning the scanner, and the scanner proves its own
direct helper parentage, UID, `/proc` metadata, and held-cgroup membership.
A real subprocess sibling-forgery test is rejected before census; this does
not change the unrelated-member veto or prefix signaling boundary.

One controlled dummy run later reached cleanup and returned status 1 after
2.156 seconds under unit
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service`. Its closed
scanner detail was `status=2` with
`descriptor-bound runtime directory identity is missing`; the unit collected
and no matching process remained. This was a harness omission: the pre-repair
dummy path had not opened/registered its runtime-directory FD. The preserved
`/tmp/ogc-scope-probe-vexk6tce` root remains intentionally retained, and no
additional probe was run for that historical repair checkpoint. The exact
scanner cause from the prior 2.176-second run remains Unknown; the later
retained-root transport result is recorded in the current repair experiment.

The lifecycle resets scoped mode when sourced. `observer_enable_cgroup_scope`
is the only enable path: it revalidates the held descriptor device/inode and
exact unit path, confirms the current shell is a member, and captures that
shell's PID/starttime as the authenticated runner infrastructure. The scanner
itself is the only other no-environment exception. Both cgroup-procs readers
accumulate bounded short reads until EOF and reject cap overflow. A single
approved harmless bootstrap/validate-and-hold/enable probe returned status 1
with no diagnostic preserved by the pre-repair test; its failure stage remains
Unknown. It was not rerun after the diagnostic-preserving harness repair at
that historical checkpoint, and no Proton or game process was started by that
probe. A later approved retained-root probe is recorded in the dedicated
retention experiment; it did not establish game-runtime behavior.

## Evidence classification

- **Confirmed:** Shell tests cover `-k`/`-w`, delayed shutdown,
  TERM-ignoring escalation, deleted-cwd residue, unrelated-prefix survival,
  bounded wineserver failure, nonzero-idle-helper exact-zero success, abnormal
  traps, and cleanup idempotence.
- **Confirmed:** Shell lifecycle tests cover bounded no-signal waits for helper,
  external-observer, and launcher paths, including simulated live/reused PID
  state; the scanner is the sole termination path. Scanner tests cover exact matches, unrelated environments,
  deleted prefix paths, duplicate variables, unreadable metadata, pidfd
  ordering, PID starttime mismatch, ESRCH-after-validation, unsupported
  pidfds, runtime-cwd mismatch blocking, unrelated-prefix non-signaling, and
  pidfd-only signaling. Scoped tests additionally cover inherited-scope
  rejection, trusted runner/scanner infrastructure, short-read and cap
  overflow handling, membership migration, and timeout suppression of a
  second wineserver helper. Bounded non-reaping after simulated KILL resistance is
  asserted by the shell lifecycle tests, not by scanner tests.
- **Confirmed:** One fresh project-owned Proton prefix ran only
  `cmd.exe /c exit` with a 60-second deadline. Exact cleanup removed the fresh
  runtime root and left no matching Wine descendants. This is not a universal
  Wine/Proton guarantee.
- **Unknown:** Other Proton versions, host proc visibility policies, and stale
  descendants whose ownership metadata cannot be read remain outside the
  portable guarantee. No Skyrim launch or runtime ABI capture is authorized by
  this experiment.

Implementation references: the bounded lifecycle state machine and direct-child
observation are in `scripts/observer-process-lifecycle.sh:43-741`; exact
identity scanning and held-pidfd signaling are in
`scripts/observer-prefix-process-scan.py:37-650,752-843`; cgroup admission is in
`scripts/observer-cgroup-scope.sh:1-103` and
`scripts/observer-cgroup-scope.py:1-171`; runner trap/state and
retained-root finalization are in `scripts/run-oracle-collision-isolated.sh:144-690`.
Focused coverage is in `tests/test_observer_prefix_cleanup.sh:1-344` and
`tests/test_observer_prefix_process_scan.py:1-348` plus
`tests/test_observer_cgroup_scope.py:1-2651`.
