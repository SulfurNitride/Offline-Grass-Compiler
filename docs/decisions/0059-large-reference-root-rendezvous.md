# ADR-0059: Nonce-bound large-reference root rendezvous

Date: 2026-08-24

## Status

Accepted for the bounded Fixture A/B identity milestone. This decision does
not authorize a graph read, map traversal, freezer operation,
`process_vm_readv`, or any production/offline compiler dependency on Wine.

## Decision

After the existing schema-1 `large-ref-merge-admission` event has passed all
current runtime/plugin/worldspace/CELL checks and the complete `0x90`
`BGSLargeRefData` range is readable, the native diagnostic may emit one
separate schema-1 `large-ref-root-rendezvous` event. It is emitted only for
Fixture A/B when the runner supplies a 32-byte lowercase cryptographically
random nonce and a validated Wine `Z:` release path. The event contains the
nonce, lossless fixed-width root address, `VirtualQuery` region facts, the
Windows PID, exact fixture/hash identity, and
`linux_pid_binding=not-established`. It contains no map contents or ready
state and does not change the admission event.

The native side waits at most 45 seconds for a private file containing the
exact nonce plus one newline. The runner creates that file only after the
dedicated Linux census has re-attested the held cgroup and target mapping and
before one conservative monotonic deadline. The native side then emits a
separate `large-ref-root-release-ack` event, repeating the nonce, case,
worldspace, root/size, Windows PID, input hashes, and
`bounded_hold_release_accepted=true` while the held section is still active.
The runner accepts success only after one strict ACK and writes it as an
exclusive private artifact. Missing, malformed, duplicate, or late release/
ACK fails closed; normal cleanup still owns all Wine/process termination.

`tools/large_ref_root_census.py` is the sole Linux census implementation. It
consumes only the held cgroup directory descriptor, descriptor-attested
private output, and the historical separately held/hashed staged
`SkyrimSE.exe` expectation; the current runner provides only independent
path/stat/hash rechecks and does not hold the overlay executable.
It enumerates bounded unique `cgroup.procs`, re-attests cgroup
device/inode/membership, UID, and `/proc/<pid>/stat` starttime around
observations, and requires exactly one candidate whose readable
`/proc/<pid>/maps` range contains the published root address and whose
nonce-correlated launch metadata matches the documented staged `argv[0]`,
`SkyrimSE.exe` `comm`, exact overlay `cwd`, and nonce/mode/case/worldspace/
hash/release environment fields. These proc fields are self-reported
correlation under the trusted cgroup, not immutable executable authentication.
A live maps file mapping is supplemental and is explicitly recorded as
`staged_image_mapping=not-observed` with
`executable_provenance=not-established` when absent.
It rejects malformed/oversized/racing proc data, PID reuse, foreign UID,
membership changes, zero/multiple candidates, changed mappings, symlinks,
duplicate events, forbidden events, and nonce/root/hash mismatches. It never
enumerates global processes or signals a PID.

The private artifacts are exclusive mode `0600` files below mode `0700`
capture/runtime roots. The accepted result records the complete member
inventory and target PID/starttime/UID/mapping identity, while explicitly
stating that Linux/Windows PID equivalence is unestablished.

## Evidence boundary

**Confirmed:** strict native event construction and complete-root gate are in
`src/LargeReferenceRuntimeCapture.cpp`; synthetic fail-closed census coverage
is in `tests/test_large_ref_root_census.py` and the reusable parser/census is
in `tools/large_ref_root_census.py`. The runner integration is in
`scripts/run-oracle-large-ref-merge-isolated.sh`. Existing offline CMake/CLI
paths do not import this tool and remain Wine/Proton/Skyrim independent.

**Confirmed bounded failure:** The one post-prefix-gate Fixture A run
preserved a validator-accepted admission and root event, then refused in the
current census with `proc cmdline contains an empty argument`. Its capture is
`captures/private/evidence-controlled-a-20260824T221053Z`, runtime root is
`runtime/private/large-ref-merge-20260824T221457Z-1710500`, and unit is
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service`. No
`RootRendezvous.json`, `RootReleaseAck.json`, or release file was accepted;
cleanup ended `not-found/inactive/dead` with no matching survivor. Fixture B
was not run.

**Confirmed static diagnosis:** The current strict census parser and a
synthetic `<staged-path>\0\0` proc payload reproduce the observed empty-argument
refusal. Whether that is an expected launcher shape remains **Unknown**; the
acceptance contract is not widened and no live retry is authorized.

**Unknown:** whether the nonce-correlated launch metadata remains stable for a
successful live A/B run. The post-repair `evidence-a-root-rendezvous-20260824` attempt
exited before registry/Skyrim logs and its unit required bounded
`winedevice.exe` SIGABRT/SIGKILL collection. The later lead-controlled
`captures/private/evidence-a-root-rendezvous-20260824-lead1` attempt exited
before registry/Skyrim/capture artifacts; runtime root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` ended after one
bounded `winedevice.exe` SIGABRT/SIGKILL collection, with an absent/empty final
unit and no survivor. No accepted live identity exists.
Whether the published address remains allocator-live, whether any Linux PID
can be equated to the Windows PID, and whether the address's containing
readable mapping is coherent for a later graph operation also remain
**Unknown**. With final12 and the earlier post-repair A attempt, lead1 is the
third consecutive post-repair setup/lifecycle failure. No artifacts or Skyrim
launch were produced. Further live retries are stopped; prefix
initialization/cleanup diagnosis precedes one future A run, and B remains
gated. No map content read or freeze is part of this decision.
