# ADR 0119: observe LAND suppliers with typed call wrappers

Date: 2026-10-09. Status: accepted for the bounded runtime experiment.

## Context

The retained V7 texture fixture rejects multi-source forms and uses authored
single-LAND assumptions. Those constraints exclude the two stock Tamriel
conflicts. REA now identifies the initializer's deferred-reader call, the
shared selected-file seek, and eight payload-read calls with ordinary x64
argument/return conventions. A successful native return alone does not prove
that a record or any payload bytes were read.

## Decision

Add a separate `land-supplier-v1` research mode for Skyrim 1.6.1170.0. Keep
the frozen V7/V8 modes intact. Authenticate four complete loaded-code windows
against the pinned derived image and verify all ten direct-call targets
before installing typed five-byte call wrappers. Forward the original
arguments and return values. Keep wrappers resident until process exit;
do not remove them while game worker threads can execute them.

After the controlled diagnostic established a global exterior-CELL lookup
miss with 2,317 executed tasks, allow one typed coordinate-resolution call
under `TES::lock`. Pin Address Library ID 20460 and its complete 629-byte
loaded-code window before use; emit that pin separately. Require the returned
CELL ID, coordinates and world to match before the existing CenterOnCell seam.
Cache the result instead of repeatedly invoking resolution. A resolved CELL
is not evidence of attached LAND or completed terrain reads.

Use a stack-local thread-local reader context to associate nested seek/read
operations with the target LAND. Trace all threads that enter these specific
calls, with bounded event/payload budgets and explicit capture failures. Select
one of the two stock conflict CELLs per fresh process and isolated prefix.
Record object/source state, selected file/header/offset, exact copied-byte
hashes, and loaded height/alpha hashes. Preserve successful zero-byte reads
as such. Never hash an uninitialized remainder of a requested buffer.

Validate paired events, code/load-order identity, thread association, counters
and terminal integrity separately from the runner's actual process/input
identity. Optionally join each successful nonempty copy to the decompressed
subrecord at its exact physical LAND header and subrecord offsets. A log alone
is not authentication of its producer.

The current-host runner is a new, separately identified experiment. It uses
the original executable, an allowlisted private game tree, a fresh profile and
private headless compositor. It does not alter old launcher identities or
claim that earlier F-284/V7 runtime profiles have been revalidated. Keep
all game data, full runtime logs and capture manifests private and ignored.

Normal Steam IPC requires a shared writable `/dev/shm` and shared SysV IPC,
as documented in
[Valve commit be8ef5f](https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/be8ef5fae5ce14e13c18b255a793a2be8ab03ee5/docs/pressure-vessel.md#L139-143).
Declare that host shared-memory transport as an explicit exception to private
writes and verify its mount/namespace identity inside the case. Do not describe
this as a fully isolated host IPC sandbox. Keep persistent original assets
read-only. Share the host PID namespace as motivated by
[Valve's private-PID warning, wrap.c:647–660](https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/be8ef5fae5ce14e13c18b255a793a2be8ab03ee5/pressure-vessel/wrap.c#L647-660).
Contain the case in a dedicated transient user-service cgroup, authenticated
before Wine is allowed to start. Retain directory-relative cgroup events/kill
descriptors after checking service, process and directory identities. Forced
cleanup writes only that retained kill descriptor, then observes the same
cgroup becoming empty or removed within a bounded wait. Do not use a later
unit-name lookup to select signal targets. Keep prefix-specific Wine cleanup
and outer supervisor reaping separate; never restart host Steam or use broad
process-name kills.

## Consequences

This can establish the selected file and copied terrain bytes for the
observed target/run. It does not trace earlier record admission, ONAM ownership
or save-map decisions; cover every possible reader caller; establish general
different-ID precedence; or prove grass generation and CGID publication.
Keep the production supplier/publication rules unchanged until their own
acceptance criteria are met. See the
[probe experiment](../experiments/land-supplier-probe-v1.md) and the broader
[supplier experiment](../experiments/land-source-file-selection.md).
