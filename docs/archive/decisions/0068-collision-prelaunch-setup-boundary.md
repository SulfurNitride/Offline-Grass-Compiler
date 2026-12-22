# ADR-0068: Collision prelaunch setup and telemetry boundary

Status: Accepted for developer-only diagnostics

Date: 2026-08-25

## Native terminal outcome extension (static)

The post-prelaunch full-mode lifecycle now publishes a separate strict
`NativeRunOutcome.json` artifact through the held capture descriptor. It is
not a native summary and does not attest native constants, ABI boundaries, or
engine reads. The record contains only allowlisted stage/reason values and
bounded runner-body, cleanup, and retention statuses, with exclusive
owner-only creation, fsync/readback, and descriptor identity checks. Cleanup
and retention are attempted before publication; a publication failure is
fail-closed. Setup-only continues to publish only its existing setup artifact.

This is an observability refinement within the accepted prelaunch boundary,
not a new runtime architecture. The retained preflight-05 predates the
artifact. Its refusal remains the confirmed fail-closed
`unwind_metadata_unproven` observer-admission gate; numeric outer status and
authoritative cleanup/retention remain **Unknown**.

## Full-mode pine04 preflight-05 evidence

One approved fresh full-mode run reached the accepted setup transaction but
refused native publication: the private schema-21 record was bounded-reader
valid for pine04 and had status `unreadable`, while normalized validation did
not accept the ABI-observer/reset contract. This is refusal evidence only;
native constants, ABI boundaries, loaded-runtime provenance, and cleanup-before-
retention are not promoted. No retry was performed.

## Full staging transaction and large-reference profile extension (static)

The accepted boundary now consolidates every full-mode setup mutation in a
bounded descriptor-relative transaction. Held runtime and prefix directory
descriptors are the only mutation authority; every component uses
`O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC`, fixed owner-safe modes, identity
revalidation, exclusive file creation, and bounded hash/readback checks.
Fresh-root construction excludes prohibited entries and never recursively
cleans a pathname. The large-reference runner reuses the authenticated
in-memory profile loader for verify-only, tagged prefix initialization, and
registry commands, and accepts only the pinned profile-attestor digest. This
remains a safety refinement of the prelaunch boundary, not a runtime
architecture change.

## Descriptor-relative plugin staging extension (static)

The existing bounded staging boundary now copies GrassOracle.dll and Address
Library bytes through a held runtime-root descriptor rather than pathname
`cmake` copies. The copier authenticates bounded canonical source bytes and
expected hashes, opens the runtime/game-overlay/Data/SKSE/Plugins chain with
`O_NOFOLLOW|O_CLOEXEC`, creates destinations exclusively with owner-safe mode,
and requires file/directory fsync and identity/readback checks. Directory
dev/inode/mode snapshots are revalidated before, during, and after copying.

The staging child retains only the runtime-root FD needed by this operation;
the existing sensitive-FD registry closes capture/cgroup/profile/tool FDs and
the copier rejects any registered descriptor that remains visible. Failure
categories remain bounded and separate for plugin copy, Address Library copy,
and staged identity. This is a safety refinement within the accepted
prelaunch boundary, not a new runtime architecture. Validation is static and
offline; preflight-04 remains **Unknown**.

## Typed staging failure categories and parent-owned destinations (static)

The full-mode staging boundary now uses a bounded numeric substage result,
mapped in the parent to allowlisted schema-1 reasons for root/Data link
enumeration/link failure, plugin/Address Library copy failure, staged
identity/hash mismatch, sanitization, config/directory creation, and log
reset. These reasons are accepted only as failed
`staging-preconditions` records with a null child status. Untyped nonzero and
unavailable statuses remain fail-closed. Staging stdout/stderr is suppressed;
no raw paths, argv, or private command output becomes telemetry.

The runner parent defines and validates canonical plugin and Address Library
overlay destinations after overlay canonicalization. The staging subshell
uses those parent values and never publishes them as a child-side assignment,
so post-stage hash consumers remain defined under `set -u`. Failure returns
before the Gamescope handoff, while the existing cleanup/retention boundary
continues to preserve partial refusal evidence. This is a bounded hardening
of the existing boundary, not a new runtime architecture. Validation is
static/offline; the preflight-04 generic status remains **Unknown**.

## Full-mode preflight-04 refusal evidence

One approved full-mode pine04 command exited 1 before native capture and
published a typed schema-1 `staging-preconditions` failure with child status
1. The private runtime root is retained as refusal evidence with zero
dedicated-prefix survivors and no cleanup-failure marker. No native log or
schema-21 record exists; no plugin/Address Library destination identity can
be claimed because those files were not present after the failed staging
attempt. This result does not broaden the profile/setup architecture or
authorize native evidence.

## Fresh setup-06 evidence (one approved setup-only run)

Exactly one approved `pine04 --prelaunch-setup-only` command produced a
current typed success artifact: `registry-readback/success`, child status 0,
reason `setup-only-complete`, artifact SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`.
Cleanup completed before runtime-root retention; no cleanup marker,
dedicated-prefix survivor, or fixed registry transport object remained. The
private Proton diagnostic log was not read or published. This is live
setup-only evidence under the existing boundary, not proof of native capture,
immutable runtime provenance, or candidate validity. Setup-05 remains
Unknown.

## Mandatory profile proof extension (static)

Once a parent configures the profile diagnostic descriptor, the protocol is a
required authentication witness rather than optional telemetry. Verify-only
accepts exactly one `profile-status=attested` line; executable profile wrapper
calls accept exactly one `profile-status=profile-attested` line. The attestor
must complete descriptor setup, bounded write, and close before Proton exec;
any failure returns without launching Proton. A caller that does not configure
the descriptor retains the legacy optional behavior for compatibility.

Empty, duplicate, malformed, oversized, unknown, or mode-mismatched protocol
data maps to `profile-status-unavailable` and cannot authorize prefix success,
child-status attribution, or registry validation. Concrete allowlisted source
refusal categories remain separate. Registry bytes are not read or passed to
the validator until the positive wrapper marker is proved. This extends the
existing privacy boundary without changing the exact five read-only profile
witness FDs or the full-launch in-memory loader. The extension is static-only;
no Proton/Wine/Gamescope/Skyrim/native runtime command was run.

## Typed profile diagnostics and full-launch source boundary (static)

The profile-attestor boundary emits one fixed ASCII status line through a
caller-owned descriptor capped at 512 bytes. Only the allowlisted source path,
open, identity, hash, selected-profile, and loader-compile refusal categories,
plus `attested`/`profile-attested` markers, are representable. The attestor
closes this descriptor before Proton exec. Child stdout/stderr, paths, argv,
registry data, Proton output, and arbitrary exception text are never protocol
data. The parent accepts `profile-attested` as proof that a later nonzero
status belongs to the Proton command; profile categories publish only a
null-status `profile-attestation` failure.

`PrelaunchSetup.json` therefore has a separate strict profile-stage table:
prefix-missing, registry/staging reasons, and success are impossible there.
The final setup artifact is emitted only by the prefix/registry setup stages;
profile success has no publication path.

Full-mode headless launch receives the pinned profile-attestor digest and
fixed bounded arguments. It authenticates the canonical source with the same
`O_NOFOLLOW|O_CLOEXEC` bounded read/hash/identity/close-before-compile loader,
then invokes the in-memory code. No direct attestor pathname exec remains.
The exact five read-only selected-Proton witness descriptors remain the sole
intentional profile descriptors crossing Proton exec. This is static-only;
no Proton/Wine/Gamescope/Skyrim/native runtime command was run.

## Authenticated-byte loader correction (static)

Production transport, validator, and profile-attestor source execution uses
a fixed child-boundary loader. It receives a canonical source path, expected
SHA-256, and bounded arguments; opens with `O_NOFOLLOW|O_CLOEXEC`, checks a
bounded regular file and pathname/descriptor identity, reads and hashes the
exact bytes, rechecks identity, closes the source descriptor, and only then
compiles the verified bytes in memory. The profile loader uses `__main__`
semantics, while the transport loads the validator into a non-main namespace
from the same verified bytes before calling its validator function. Production
Bash no longer obtains transport or validator source descriptors by
redirection. The selected five-input Proton profile gate and sensitive-FD
closure remain required; no source descriptor reaches Proton.

This guarantees authenticated source bytes at loader acquisition and before
top-level execution. It does not guarantee the exact bytes Wine reads from a
fixed `.cmd` pathname, nor eliminate selected Proton's final executable
pathname lookup race. Those are explicit same-UID/pathname TOCTOU residuals;
no immutable loaded-runtime provenance is claimed. This repair was static-only.

## Held-source authentication extension (static)

This is the historical held-source checkpoint superseded by the authenticated
loader correction above. It records the earlier descriptor-bound source
attestation and the same selected five-input profile/FD-closure gate; current
source execution uses the fixed authenticated-byte loader.

This does not eliminate the same-UID fixed-command residual: a writer may
mutate the pathname between final descriptor re-attestation and Wine's
pathname lookup. Pre/post re-attestation proves descriptor-created and
rechecked state, not the exact bytes executed. No immutable loaded-runtime
provenance is claimed. These changes were static-only; no runtime command was
run.

## Hardened transport extension (static)

The fixed command-file transport is strengthened with exact identity-bound
cleanup. It checks the held registry directory and each fixed entry through
the held parent before every unlink/rmdir, and leaves any replacement or
renamed/replaced directory untouched when ownership is not provable. A
cleanup refusal therefore makes no claim that raw query output was deleted.

The transport/validator sources are canonical, bounded, non-symlink regular
files loaded through the authenticated-byte loader, with SHA-256 and identity
checks before top-level execution. The validator executes from those verified
in-memory bytes. The status protocol is capped at 512 bytes, and over-cap query output is never read;
status 9 is valid only with producer status 0 or 141. Prefix initialization,
registry add, and query production invoke the selected-Proton attestor bound
to the exact five-input profile ID/digest. This does not eliminate the final
pathname-to-exec TOCTOU or establish immutable loaded-runtime provenance.

The collision runner no longer performs a global raw-argv process preflight;
the dedicated cgroup/lifecycle boundary is the only ownership scope. This
static extension ran no runtime command and does not authorize a setup-only or
native retry.

## Fresh setup-04 evidence

Exactly one approved fresh setup-only run reached registry readback and failed
closed with the current empty-stream reason `registry-query-empty` (validator
status 3, normalized `child_status=null`). The artifact SHA-256 is
`b684f686467664cac62f43c316f599b184cfe9e1b1a3a1b5f5bb9752bb6a20c5`.
No staging or game/native component occurred. No cleanup marker or exact
project-owned unit remained; the ignored runtime root is retained as bounded
failure evidence. This does not establish successful readback or retention.

## Static split repair

Status 3 now means only empty input and status 9 means only over-bound input.
The corresponding new artifact reasons are `registry-query-empty` and
`registry-query-oversize`; empty requires producer 0, while oversize accepts
producer 0 or 141. Historical combined artifacts remain readable only through
the explicit legacy validator and are not newly emitted by descriptor-bound
publication. This repair was static-only; no runtime command was run.

## Decision

The isolated collision runner owns prefix initialization, registry add/readback,
and full-mode staging preconditions in one bounded helper. Each external child
is reached through the sensitive-descriptor-closing boundary. A held capture
directory descriptor is the only publication authority for the owner-only
`PrelaunchSetup.json`; the record contains only an allowlisted stage, status,
child status, and reason. It contains no paths, argv, registry values, or raw
child output.

The developer-only `--prelaunch-setup-only` mode executes the exact prefix and
registry setup, emits the setup result, performs exact-prefix cleanup, and
then attempts the existing runtime-root retention proof. It cannot stage the
plugin or Address Library and cannot launch Gamescope or Skyrim. Retention is
therefore a post-cleanup proof; a setup artifact is never treated as accepted
runtime evidence by itself.

The registry query boundary uses seven private, bounded validator statuses for
empty, oversize, decode/format, row-count, name/type, exact-value, and
traversal refusals. The shell maps only these known statuses to artifact
reasons and maps all unknown statuses to the generic refusal. No query bytes,
decoded values, or validator error text may enter telemetry.

The query producer's entire stderr is suppressed at the pipeline boundary.
External status 125 is ambiguous without an independent control channel and
therefore maps to null/`child-status-unavailable` for prefix, registry, query,
and staging failures. Validator status 3 (empty) is accepted only with
producer status 0; status 9 (oversize) may take precedence with producer
status 0 or 141. All other simultaneous failures remain conservative. The
pre-split combined reason remains readable only through the explicit legacy
validator; descriptor-bound publication rejects it before file creation.

### Fixed transport extension

The registry query uses an ephemeral fixed command/output transport rather
than a producer stdout pipe. A held prefix FD anchors a fresh owner-only
`drive_c/ogc-registry` directory; fixed script/output names are created with
`O_NOFOLLOW|O_EXCL`, bounded to 65,536 bytes, and checked by held
device/inode/mode/size identities. The producer invokes only the fixed command
with stdout/stderr suppressed. The helper emits only an allowlisted numeric
protocol, then unlinks both files, fsyncs, removes the directory, and proves
absence. A cleanup failure is never reported as registry success.

This is an internal adaptation of the existing descriptor-bound pattern in
`scripts/run-oracle-large-ref-merge-isolated.sh` (`write_registry_and_verify`,
around lines 643-900), not evidence about Wine or native registry semantics.
No runtime command was run for this extension. A fresh live setup-only run is
still required before any successful readback or retention claim. The selected
Proton script and fixed command retain final pathname lookup races; the
collision validator executes from authenticated in-memory source bytes.
Immediate identity
rechecks do not eliminate the selected Proton script's pathname-to-exec race or
the same-UID fixed-command mutation window, so immutable executable provenance
is not claimed.

## Evidence

**Confirmed historical evidence:** setup-03's `pine04` setup-only run reached
registry readback and failed closed with the pre-split
`registry-query-empty-or-oversize`, `child_status=null`. Its independently
readable artifact SHA-256 is
`51b135650139955a78122d4cea8d55b2b8be22cc203417ad9628f4faf9f3781e`.
No staging, game/native launch, cleanup-failure marker, or project-owned unit
was observed. The ignored runtime/capture remain failure evidence, not final
retention proof. This is not a current split-category result; empty versus
over-cap is **Unknown**.

**Confirmed static prefix state:** the retained `system.reg` has one target key
section and one well-formed string value row matching the intended overlay
identity. This does not bind the `reg.exe query` stream; raw registry/log text
remains excluded from tracked/public evidence. Empty versus over-cap remains
**Unknown**.

**Confirmed post-hardening verification:** exactly one fresh setup-only run
reached the registry query stage; the bounded exact-row validator rejected the
stream; category **Unknown**. Its artifact records
`registry-readback` / `failed` / `child_status=null` /
`registry-readback-failed`; the raw pipe is not retained. No staging or game
launch occurred, and no retry was made.

**Confirmed historical result:** the earlier pre-hardening setup-only attempt's registry query returned
zero and its pre-hardening artifact recorded readback success, but the query
value was not retained or validated. It then refused at retention because the
runner had attempted retention before cleanup. The retained marker records
`runtime-retain-precondition` / `retain-precondition` with cleanup status 0,
retention status 1, and scoped ownership. The runner now performs cleanup
before retention. A later post-hardening verification is recorded above and
failed closed at registry readback; no accepted setup-only or native run
exists.

**Confirmed repair:** the runner now requires an exact bounded query row before
publishing readback success and performs cleanup before retention. The
post-hardening refusal confirms fail-closed behavior, but not successful
readback or final retention.

**Unknown residual:** the held cgroup/process boundary does not prove that a
descendant migrating before the first membership snapshot, or deliberately
entering another user-systemd unit, is discoverable. Existing membership
revalidation, pidfd checks, unit collection, and zero in-scope survivor proof
remain required.

## Consequences

Setup failures are durably distinguishable from registry/readback/staging
failures without exposing private process state. A retained setup root is
failure evidence unless cleanup and retention both pass. This diagnostic
contract remains unrelated to Skyrim correctness, native SetRotation proof,
collision equivalence, or product publication.
