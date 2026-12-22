# ADR-0075: Preserve prelaunch telemetry publication failures

## Status

Accepted for the isolated collision runner. The setup-only validation has
since passed and one typed retry has occurred. The current bounded phase
repair is recorded by F-242; the retained retry's exact phase remains
Unknown.

## Decision

The runner's native terminal outcome uses the closed launch-stage reason
`telemetry-publication-failed` when a prelaunch setup artifact cannot be
published. This reason is distinct from `launch-failed`, which remains the
category for an actual launch/admission failure whose telemetry publication
succeeded. New setup publication attempts map the authenticated publisher's
fixed internal statuses 120 (sensitive-FD boundary), 121 (source
authentication/loader), and 122 (publisher execution/write) to the
corresponding allowlisted launch reasons
`telemetry-sensitive-fd-boundary-failed`,
`telemetry-source-authentication-failed`, and
`telemetry-publisher-execution-failed`. Unexpected nonzero results retain the
generic reason. These categories never retain paths, commands, registry data,
streams, exception text, or publisher-selected status values. The authenticated
loader forks the compiled publisher and requires both a clean zero exit and an
exact private completion token; low-level exits and signals therefore cannot
select the sensitive-FD or source-authentication categories. This is not a
sandbox against a deliberately malicious pinned publisher that attacks the
loader process or enumerates its descriptors.

The setup artifact remains exclusive and canonical. A successful prefix,
registry, and staging transaction must publish exactly one `PrelaunchSetup.json`;
if that publication fails, the runner fails closed and publishes the distinct
native outcome through the already-held capture descriptor. Schema22 evidence
and the schema23 record grammar are unchanged.

## Evidence

**Confirmed:** the setup and native outcome writers now pass through one
shared inline in-memory loader. The loader authenticates canonical owner-safe
source bytes with O_NOFOLLOW/CLOEXEC, a 4 MiB cap, exact pinned hashes, and
pre-open/held/path identity revalidation before closing the source descriptor
and compiling the bytes. Existing successful, malformed, mutation, FD, and
signal tests remain green. The current writer pins are setup
`86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
native `2358d8abbd235e233185579888054b4b6540eb626cf37809b0d7c2899d45b2dc`.

**Confirmed:** an authenticated failing-writer fixture still reproduces the
bounded no-setup-artifact path and produces
`launch/telemetry-publication-failed` with body status 125 and clean
cleanup/retention statuses. Publisher precondition/hash/write failures cannot
fabricate success.

**Inference:** the retained prior trace root, which contains staged private
runtime state but no setup artifact and a generic `launch-failed` outcome, is
consistent with this previously unobservable path. Its exact child condition
remains Unknown because raw streams are not retained.

The top-level runner and sourced shell helpers are reviewed local trusted
launch code, not immutable/self-authenticating same-UID inputs. This decision
does not claim shell-source immutability or change schema22/23/native/
production semantics.

## Boundary and next check

This repair improves observability only. It does not authorize a trace retry,
prove native owner-matrix conversion, or change collision/provider/CGID
behavior. The setup-only diagnostic subsequently passed and one fresh retry
ended with the typed `telemetry-publication-failed` result recorded by F-236.
F-237 supersedes the earlier setup-only next-action text: the current next
step is offline/full-mode cause diagnosis and a reviewed decision before any
new runtime command.
