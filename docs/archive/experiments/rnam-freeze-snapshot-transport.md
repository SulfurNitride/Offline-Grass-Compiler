# Harmless cgroup-freeze RNAM snapshot transport

## Question

Can a project-owned process be frozen as one exact user-systemd cgroup, read
from a sibling transient service with a bounded Linux primitive, and thawed
even when the reader fails or is forcibly terminated?

## Boundary

This experiment uses no Skyrim, Proton, Wine, Gamescope, modlist, game binary,
Address Library, heap address, or live `BSTHashMap`. The target is the fixed
sentinel allocated and published by `tools/rnam_freeze_snapshot.py:1134-1141`. Its rendezvous
publishes exact identity and a nonce; the reader is a separate sibling unit and
reads only that address/length.

## Procedure and fresh evidence

On 2026-08-24, systemd `259.8-1.fc44` and kernel `7.2.0-ogc4.1.fc44.x86_64`
were used with cgroup v2. The repaired implementation performed no
`systemctl freeze/thaw`; it fsynced the exact lease before a held-FD
`cgroup.freeze=1` write and verified `cgroup.events:frozen=1`.

The required fresh commands used four unique 0700 roots; each includes an
exclusive, re-attested `harness.json` cleanup report:

```text
bash scripts/run-rnam-freeze-snapshot.sh success /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-success-65U6Dh
bash scripts/run-rnam-freeze-snapshot.sh fail-after-freeze /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-declared-failure-TipTPI
bash scripts/run-rnam-freeze-snapshot.sh forced-termination /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-forced-kill-rRhF5R
bash scripts/run-rnam-freeze-snapshot.sh pre-frozen /var/home/luke/Documents/Skyrim\ Mods/Offline\ Grass\ Compiler/captures/private/rnam-freeze-final4-pre-frozen-cHNY17
```

Success target `ogc-rnam-freeze-target-20260824T165625Z-419738.service` was
PID/starttime `1419744/17183999`, cgroup device/inode `30/97978`, and one
member. It reported `freeze=1,frozen=1,populated=1` before the sibling reader
copied 49 bytes. Snapshot device/inode/size was `54/49946360/49`, SHA-256
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`; helper
thaw was `0/0/1`, recovery was status 0 `already-thawed` with retained lease
device/inode/size `54/49946359/1226`, SHA-256
`8abb6adea5bfb39afe4847197ba2fe82c54081b13174d7b7f3875961e2404290`, and the
fixture resumed.

The declared failure produced `error=declared-failure`, helper thaw `0/0/1`,
and status-0 recovery with retained lease device/inode/size `54/49946369/1226`,
SHA-256 `32cd182e45fbe14fc514a7146d4e418c592e43b7228ea060e1255c704ba101f6`.
Forced reader
SIGKILL produced manager-owned recovery status 0 `action=thawed`,
`after=0/0/1`, retained lease device/inode/size `54/49946377/1226`, SHA-256
`e6dd902ed785564ce16fed6d59473556fbe829c3a08c9c1a98d01f5e28c79718`; the
harness reported `manager_recovery=confirmed`. The lease remains immutable;
the exclusive `recovery.json` is the consumed/tombstone receipt, and no
pathname unlink is attempted.
The pre-frozen helper refused before arming with no lease, and recovery
refused `lease-missing`, preserving the freeze until harness cleanup. Every
scenario collected both units as `not-found/inactive/dead` with empty cgroups;
no fixture process survived.

The throwaway root `captures/private/rnam-freeze-final3-success-WN2Dqi` is
retained failed/debug evidence only: its command used the lexical `/home/luke`
alias and was rejected by the canonical project-private work-root policy
before fixture launch. The decisive success used the canonical `/var/home`
absolute path above.

## Expected failure matrix

The focused suite (22/22) rejects wrong/foreign units, cgroup path/device/inode
substitution through `validate_unit_cgroup`, PID/starttime/UID/executable and
outside-membership failures through `target_revalidate`, recovery target-FD
identity substitution, pre-thaw freezer-state and post-thaw thaw-state
failures, address overflow, length cap overflow, unreadable or partial reads,
private/control symlinks and existing files, pre-frozen refusal, duplicate
keys, trailing frames, strict snapshot/recovery schema violations, and cleanup
stop/query/timeout/survivor failures, plus exact operation binding, work-root
policy, systemd timeout regressions, and a direct short-positive
`process_vm_readv` result regression (`read-partial`). Full discovery was 241
collected (240 passed, one opt-in skip); no
production map gate was touched.

## Interpretation

Transport and recovery are **Confirmed** for this same-UID user-systemd
fixture, including descriptor-relative lease/recovery after forced reader
termination. The earlier `final3-*`, `final-*`, pre-correction `final2`, and
`rnam-freeze-repaired-*` roots and relative-path setup refusals are superseded
historical/debug/non-evidence. Reuse for a Wine/Skyrim process is
**Inference/Unknown**. A frozen cgroup is a synchronization prerequisite, not
evidence that any Skyrim object layout, `BGSLargeRefData` map, RNAM semantics,
or heap address is known.
