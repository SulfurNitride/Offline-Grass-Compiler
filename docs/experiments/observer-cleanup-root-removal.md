# Exact-prefix cleanup/runtime-retain proof experiment

## Current repair checkpoint

The opening paragraphs below describe the historical pre-retain repair state;
the later Confirmed retained-root probe records the subsequent approved host
run and supersedes any statement that the corrected harness was never run.

The one authorized dummy attempt under
`ogc-large-ref-merge-20260824T123420Z-1234002-2470.service` returned status 1
after approximately 2.45 seconds at
`root-removal/root-removal-command/remove-command-failed`. The unit was
collected (`not-found/inactive/dead`, empty cgroup), no matching process
remained, and `/tmp/ogc-scope-probe-tjuc6zoq` remains preserved. The command
stderr was suppressed by the test service, so the historical exact cause is
**Unknown**; no probe was retried at that earlier checkpoint.

The repair removes automatic runtime-root deletion entirely. The lifecycle's
`observer_finalize_runtime_root_retained` boundary requires cleanup success,
scope safety, a fresh exact zero-process scan, and held FD/device/inode
agreement, then reports the canonical retained root without filesystem
mutation. Linux has no identity-bound `rmdir`; parent-owned garbage collection
is a separately unsupported future boundary. Synthetic coverage includes
retained nested content/symlink sentinels, identity/path substitution,
idempotence, missing/ambiguous roots, and exact marker fields. No additional
probe was run during this implementation phase before the later approved
probe documented below.
During diagnosis I accidentally removed and recreated only the empty
`dummy-runtime` subtree inside the preserved evidence root while testing
removal semantics; the parent/evidence files and all other preserved roots
were left untouched.

The opt-in harness's normal completion now requires parent-held no-follow
runtime identity, exact unit collection (`not-found/inactive/dead`, empty
cgroup), and retained sentinel readback before status 0. Replacement,
symlink, alias, malformed-unit, active-unit, and manager-query failures are
covered synthetically; no additional probe was run during this implementation
phase before the later approved probe documented below.

The parent also generates the exact allowlisted unit identity before launch.
The outer/inner commands and exclusive publication use that value, while
normal and timeout paths query only the expected unit; wrong-but-valid
publication is rejected without stopping another unit.

## Confirmed retained-root probe

Exactly one approved command passed first try:

```text
OGC_REAL_SCOPE_PROBE=1 python3 -m unittest \
  tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe -v
```

The tool elapsed 2.396 seconds and unittest reported 2.468 seconds. Unit
`ogc-large-ref-merge-20260824T135100Z-1301159-457166282.service` was reported
with exact state `not-found/inactive/dead`, `Result=success`, an empty cgroup,
and no surviving scoped process. The diagnostic was exact schema1
`ogc-large-ref-merge-scope-probe` status0/complete/none/none, and the
validation marker named the same unit with `root-retained=yes`. The retained
root `/tmp/ogc-scope-probe-iuzfg5yc` and its dummy runtime/evidence tree
remain intentionally in place. This confirms harmless exact cleanup,
collection, and retention transport only; Proton, Skyrim, stock-plugin, and
map semantics are not established. Automatic parent-owned garbage collection
remains unsupported.

`tests/test_observer_cleanup_evidence.py:1-287` covers the retain boundary and
marker evidence. During diagnosis I accidentally removed and recreated only
the empty `dummy-runtime` subtree inside the preserved evidence root; it is no
longer pristine filesystem-state evidence, although its parent and other
evidence files remain untouched.

## Objective

Determine whether a validated admission can complete the exact scoped
cleanup, final zero-process proof, and guarded runtime-root retention. This is a
lifecycle experiment only; it does not access Skyrim, Proton, RNAM maps, a
modlist, or normal user prefixes.

## Implementation checkpoint

The scanner path now captures output through
`tools/capture_observer_prefix_scan.py:1-476`, using anonymous `O_TMPFILE`
against the held runtime-directory FD. It checks exact size and unlinked
regular-file identity from the held file; there is no namespace entry to
replace or remove. Limits above 65,536 bytes fail before arithmetic; callers
without the held FD fail closed rather than falling back to pathname I/O. The
test-only scanner-detail artifact is written only after an exclusive
current-run token marker can be created; its parent reader is bounded/no-follow
and rejects stale, replaced, or multibyte-over-cap detail. These are synthetic
safety proofs and do not constitute a new runtime probe.

The lifecycle now performs parent-only tracked-child zombie/gone reaping
before each exact scan and the runner closes registered sensitive directory
FDs in every external launch child. These boundaries are synthetic/source
confirmed; they do not permit arbitrary-process signaling or scanner
relaxation. Cleanup failure pairs are checked against an exact per-stage
reason table.

`observer-process-lifecycle.sh:650-783` now records a first closed
stage/reason such as `cleanup-prefix-scan/scan-failed`,
`cleanup-final-zero-proof/processes-remain`, or
`runtime-retain-precondition/identity-failed`. The runner's EXIT trap emits a
bounded deterministic `CleanupFailure.json` only after a semantic admission
success has failed cleanup/runtime retention. The descriptor-bound writer at
`tools/write_observer_cleanup_failure.py:1-225` uses exclusive no-follow
creation, fsync, complete readback, and directory-entry identity
reattestation. A retained-root success has no destructive evidence path.

The opt-in harness uses a test-only bounded service bootstrap: it publishes one
allowlisted unit identity before waiting, applies `RuntimeMaxSec` below the
parent deadline, and on timeout stops/polls only that exact unit until its
service state and cgroup are absent. Production bootstrap semantics are
unchanged; malformed or missing unit identity refuses cleanup. At that earlier
implementation checkpoint no real probe had yet been rerun; the later
approved retained-root probe is recorded above.

## Synthetic evidence

`tests/test_observer_cleanup_evidence.py:1-287` covers 13 retain/marker tests.
The latest combined focused discovery collected 106 tests (105 passed, one
opt-in skip), and full discovery collected 216 tests (215 passed, one opt-in
skip). An earlier non-runtime
full-discovery attempt initially had one existing deadline-sensitive
ownership-test error; its immediate rerun passed 190 tests (189 passed, one
opt-in skip). That is separate from the 2.177-second real probe, whose stage
remains Unknown and is not classified as deadline-sensitive.

The bounded timeout proof accepts an already-collected unit only when rc=4 is
followed by successful exact state and load-state queries proving
`LoadState=not-found`, inactive/dead, and an empty cgroup. Delayed collection
is retried within the cap; query/manager errors fail closed. The direct
`systemd-run` client is reaped separately and cannot substitute for service
collection proof.

## Host probe result

A separate approved dummy experiment reached cleanup under unit
`ogc-large-ref-merge-20260824T095316Z-1121275-8032.service` and returned status
1 after 2.176 seconds. The diagnostic was exactly
`runner-cleanup/cleanup-prefix-scan/scan-failed`; stderr was empty. The unit
was collected and no matching process remained. Its preserved
`/tmp/ogc-scope-probe-e70zeezu` root contains the diagnostics and dummy runtime.
The precise scanner cause remains Unknown. This is lifecycle evidence only.

A later approved invocation failed before any host probe started in 0.001
seconds because the harness passed unsupported `capture_output` to
`subprocess.Popen`. No child or transient unit existed. The preserved
`/tmp/ogc-scope-probe-zcsv2frg` root contains only prelaunch artifacts and was
not removed in this checkpoint; this is not runtime or cleanup evidence. The
explicit-pipe fix has a synthetic regression. The corrected opt-in probe was
subsequently run under separate approval; its successful retained-root result
is recorded in the section above.

The historical diagnostic-loss checkpoint ran one opt-in host probe:

```text
OGC_REAL_SCOPE_PROBE=1 python3 -m unittest \
  tests.test_observer_cgroup_scope.ObserverCgroupScopeTests.test_real_bootstrap_validate_and_hold_probe -v
```

The unit returned status 1 in 2.177 seconds. Unittest stderr was empty and
journal output only recorded start/started/main-exited-status-1/failed.
Read-only postchecks confirmed unit collection, no matching process, and no
surviving temporary artifact. The pre-repair parent asserted subprocess status
before reading the child diagnostic, so `TemporaryDirectory` cleanup erased
that diagnostic; the failure phase and cleanup cause remain **Unknown**. This
does not prove the dummy exact-prefix child cleanup/runtime-retain path or
reproduce the stock failure. That historical probe was not retried; the later
successful retained-root probe is recorded above and has the narrower
transport-only conclusion stated there.

The harness is now redesigned with an early inner-service EXIT diagnostic,
closed phase/status/stage/reason values, and parent parsing before assertion;
synthetic cases cover scope, cleanup, runtime retention, malformed/missing, and
success. Any further real probe requires separate approval; this experiment's
one later retained-root probe does not authorize Proton, Skyrim, stock, or map
experiments.

## Boundary

The earlier approved stock run remains **Confirmed** admission/order evidence
but status 1 cleanup evidence with its exact runtime root preserved. It cannot
be assigned one of the new closed stages retroactively. The next decisive step
is a separately approved controlled run with the stage marker enabled; no
fixture or map experiment may proceed on cleanup ambiguity.
