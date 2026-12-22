# ADR-0057: Kernel-freeze immutable snapshot transport

- **Date:** 2026-08-24
- **Status:** Accepted for the harmless fixture boundary only

## Decision

When a future runtime snapshot needs synchronization, use an exact
project-owned transient user-systemd target unit and a separate sibling reader
unit. The reader must bind unit name, cgroup path/device/inode, UID,
PID/starttime, executable/fixture identity, address range, nonce, and byte cap
before asking the cgroup v2 freezer to stop the target. It opens the original
private work directory component-by-component with `O_NOFOLLOW`, then creates
and fsyncs an exclusive lease before the first `cgroup.freeze=1` write. The
lease authorizes this operation's reader/target/nonce to restore baseline
freeze state 0; it does not claim that the freeze has completed. The held
target FD is the only helper mutation capability. Verify both
`cgroup.freeze=1` and `cgroup.events frozen=1`, revalidate target identity and
membership while frozen, read through a bounded explicit Linux primitive,
create an exclusive no-follow regular snapshot, and thaw in a `finally` path.
The reader service also gets a manager-owned `ExecStopPost` recovery action
that requires the exact lease, freshly reopens and reattests the cgroup
device/inode, writes the thaw descriptor-relatively, emits a strict recovery
artifact, and retains the lease as an immutable operation record. The exclusive
`recovery.json` is the one-shot authenticated tombstone, published only after
thaw and lease reattestation; a second recovery refuses because the receipt
already exists. It refuses without the exact lease and therefore cannot thaw a
pre-existing freeze.

## Rationale

Lockless `BSTHashMap` reads, SEH, repeated hashes, and guessed engine phases do
not synchronize a live map. A kernel freezer gives one process/cgroup state
boundary while allowing a sibling reader to remain runnable. Descriptor and
identity checks prevent path, PID, unit, or output replacement from silently
redirecting the operation. Immutable-by-copy output avoids passing large data
through shell command substitution. No `systemctl freeze/thaw` mutation is
used; systemd is consulted only for exact unit identity and stop/collection.

## Evidence and limits

Implementation is `tools/rnam_freeze_snapshot.py:1-1190`; recovery is
`scripts/rnam-freeze-thaw-recovery.py:1-24`; focused/live tests are
`tests/test_rnam_freeze_snapshot.py:1-415`. The decisive 2026-08-24 roots
`rnam-freeze-final4-success-65U6Dh`,
`rnam-freeze-final4-declared-failure-TipTPI`,
`rnam-freeze-final4-forced-kill-rRhF5R`, and
`rnam-freeze-final4-pre-frozen-cHNY17` confirmed normal read/thaw, declared
failure thaw, manager recovery after reader SIGKILL, pre-frozen refusal, and
exact unit collection plus retained lease/tombstone and `harness.json` cleanup
evidence for a 49-byte harmless sentinel. Earlier `final-*`, pre-correction
`final2`, and `rnam-freeze-repaired-*` roots are superseded historical/debug
evidence. The `final3-*`, `final2-*`, `final-*`, and
`rnam-freeze-repaired-*` roots are superseded historical/debug/non-evidence;
the lexical-alias setup root is failed/debug evidence only. This ADR
does not authorize Skyrim/Proton/Wine/Gamescope,
game memory, `BGSLargeRefData` decoding, production map-gate changes, or
ready-map events. Applicability to that runtime is **Inference/Unknown**.
