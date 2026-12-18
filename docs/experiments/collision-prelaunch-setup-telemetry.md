# Collision prelaunch setup telemetry experiment

Date: 2026-08-25

## Typed publisher phases and controlled-model staging-only path (offline/static, 2026-08-26)

**Confirmed:** the shared authenticated setup/native publisher boundary now
returns only the fixed internal phase statuses 120 (sensitive-FD boundary),
121 (source authentication/loader), and 122 (publisher execution/write).
The prelaunch helper emits only the corresponding allowlisted launch reasons;
all other outcomes remain the generic fail-closed publication refusal.

**Confirmed:** `--stage-controlled-owner-model` is accepted only with
`--prelaunch-staging-only` and the pinned pine05 model. An offline full-shaped
fixture invokes the existing controlled-model staging child, then the
authenticated setup writer, and verifies the destination, held descriptors,
setup-success tuple, and absent launch sentinel. Selected-Proton verify-only/
profile, prefix initialization, and registry add/readback still run inside
the fresh isolated prefix; no trace capture, Gamescope, headless launcher,
Proton game launch, or Skyrim execution occurs.

**Unknown:** the retained post-staging-01 live failure remains generic
`telemetry-publication-failed`; this offline repair does not reclassify its
suppressed phase. F-243 subsequently confirms the controlled-model
staging-only/setup chain in one fresh live run. The next reviewed diagnostic
is exactly one fresh typed-phase-01 trace.

## Live full staging/setup boundary (one approved run, 2026-08-26)

**Confirmed:** exactly one fresh `--prelaunch-staging-only` command exited 0
after full normal prefix/registry/asset/config staging and authenticated setup
publication. The 150-byte owner-only setup artifact has SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
validates as
`staging-preconditions/success/child_status=0/reason=setup-complete`.
Cleanup preceded retention; no owned runner/game process, unit, or
`CleanupFailure` artifact remained. One registry match existed inside the
retained isolated private prefix; registry absence is not claimed.

No native outcome/capture, `SHA256SUMS`, Gamescope, Proton game, or Skyrim
launch occurred. The command produced no terminal text; canonical exit,
artifact, and cleanup evidence is authoritative. This confirms only the full
normal staging/setup/no-launch boundary. The earlier telemetry-publication
child cause remains **Unknown**. The next reviewed action is exactly one fresh
`typed-phase-01` trace, with later trace roots and control conditional on
predecessor success.

## Live controlled-model staging/setup boundary (one approved run, 2026-08-26)

**Confirmed:** exactly one fresh
`--prelaunch-staging-only --stage-controlled-owner-model` command for the
pine05 fixture exited 0 after selected-Proton setup/profile, fresh-prefix
initialization, registry add/readback, controlled-model staging, authenticated
setup publication, and cleanup-before-retention. The owner-only 150-byte setup
artifact has SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
validates as
`staging-preconditions/success/child_status=0/reason=setup-complete`.

No `NativeRunOutcome`, `CleanupFailure`, Gamescope, Proton game launch,
Skyrim, native capture, manifest, or capture artifact was produced; no owned
runner/launcher/game process or unit remained. The controlled-model, plugin,
and Address Library identities matched the reviewed hashes in F-243. This
confirms the controlled staging/setup/no-game boundary only and does not
identify the suppressed phase of the retained post-staging-01 failure.

## Full prelaunch staging-only diagnostic boundary (offline/static, 2026-08-26)

**Confirmed:** the isolated runner's mutually exclusive
`--prelaunch-staging-only` mode follows the full prelaunch path through
fresh-prefix setup, registry add/readback, descriptor-bound asset/config
staging, and authenticated `staging-preconditions/success/setup-complete`
publication. It exits before Gamescope/headless launch. Native terminal
publication stays enabled until setup success; after success, the finalizer
disables native publication, proves cleanup before retention, and cannot emit
native success.

Offline tests cover mode incompatibility, setup success, missing-success
refusal, cleanup/retention ordering and refusal, Gamescope/headless sentinel
non-execution, setup publisher failure classification, and signal 130/143
finalizer refusal. The live result is recorded above. The prior full-mode-only
`telemetry-publication-failed` child cause remains **Unknown**.

## Publisher authentication repair (offline/static, 2026-08-26)

**Confirmed:** setup and native outcome publication use the same shared
in-memory source loader. It authenticates canonical owner-safe bytes with
O_NOFOLLOW/CLOEXEC, a 4 MiB cap, exact source hash, and pre-open/held/path
identity checks, then closes the source descriptor before compile/exec. The
source pathname is never executed directly; only the capture-directory FD is
retained across this publication child. The two pinned writer hashes are
`86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
`121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`.

Offline tests prove wrong-hash, symlink, writable-mode, oversize, same-inode
mutation, pathname replacement, source-FD closure, and capture-only-FD
refusals/successes. The runner and sourced shell helpers remain reviewed
local code rather than immutable same-UID authentication. This is static
hardening only; the prior setup-only pass and typed retry refusal are not
relabeled and no runtime was run.

## Fresh setup-only and retry-series result (one each)

**Confirmed:** one fresh setup-only diagnostic passed with
`registry-readback/success/setup-only-complete`, child status 0, no native or
capture artifact, and no registry remnant. A fresh retry-series controlled
trace was then attempted exactly once and exited 125. Its bounded terminal
outcome was `launch/telemetry-publication-failed` with body/cleanup/retention
`125/0/0`; no setup artifact survived. No later trace/control run was made.

**Unknown:** the suppressed child/writer cause. This experiment retains no raw
streams, command lines, paths, or private records.

## Full-mode pine04 preflight-05 (one approved run)

**Confirmed:** setup reached typed success and descriptor staging produced
reviewed plugin/Address Library identities. The private schema-21 record was
bounded-reader-valid for pine04 but status `unreadable`; normalized validation
refused the ABI-observer/reset contract, so no native capture was published.
No exact-prefix command survivor, cleanup marker, registry transport object,
CGID output, or `ogc-*` systemd unit was observed. The terminal did not return
the numeric outer status or cleanup artifact, so those remain **Unknown**.
No retry was performed.

## Large-reference profile handoff (static follow-up)

**Confirmed static result:** the large-reference verify-only, tagged prefix
initialization, and registry command paths all invoke the shared bounded
in-memory profile loader with the pinned source digest. The registry helper
passes only fixed argv elements plus the source/hash pair to an exported shell
function; it does not execute the attestor pathname from Python. No runtime
retry was performed; preflight-04 remains generic **Unknown**.

## Descriptor-relative plugin staging (static follow-up)

**Hypothesis:** a held runtime-root descriptor and exclusive relative opens
can prevent plugin/Address Library pathname substitution while preserving the
bounded staging telemetry boundary.

**Confirmed static result:** source files are read and hashed through bounded
canonical descriptors before destination creation. The copier opens each
`game-overlay/Data/SKSE/Plugins` component with `O_NOFOLLOW|O_CLOEXEC`, checks
owner-safe directory identity, creates each destination exclusively with
`O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC`, and fsyncs/revalidates the
result. Existing names, symlinked directories, source symlinks/mutations, and
identity mismatches fail without accepted staging. Raw paths/errors remain
outside telemetry.

**Confirmed static result:** the staging child closes all registered sensitive
descriptors except the runtime-root FD and verifies no other registered FD is
visible to the copier. No new authenticated tool or pin was added. No runtime
retry was performed; preflight-04 remains generic **Unknown**.

## Typed staging substage protocol (static follow-up)

**Hypothesis:** a bounded numeric child status mapped to an allowlisted
category can distinguish staging failure classes without retaining private
paths, command lines, or stderr, while preserving the existing setup artifact
boundary.

**Confirmed static result:** root/Data enumeration and link failures,
plugin/Address Library copy failures, staged identity/hash mismatch,
sanitization, config/directory creation, and log reset each have a bounded
category. The descriptor-bound writer accepts only exact failed
`staging-preconditions` combinations for these categories. A successful
offline reproduction copied the exact sources, verified both hashes, and
consumed the parent destinations under `set -u`; an injected private sentinel
was absent from stdout/stderr. Unknown statuses remain generic fail-closed,
and a staging failure returns before Gamescope.

**Unknown:** the earlier live preflight-04 generic status 1 cannot be
retroactively attributed to one substage. No runtime retry was performed.

## Parent/subshell destination scope repair

**Confirmed static result:** canonical overlay destination paths are now
defined and validated in the runner parent after overlay canonicalization.
The staging subshell consumes those paths without reassigning them, so later
hash attestations cannot encounter an unset variable under `set -u`.

## Full-mode pine04 preflight-04 refusal (one approved run)

**Confirmed:** exactly one approved full-mode command exited 1 with a typed
schema-1 artifact: `staging-preconditions/failed`, `child_status=1`, reason
`staging-preconditions-failed`. The 163-byte artifact SHA-256 is
`bc61815c9f77d323cadbcd36f3781d118efea67f0146e7bdc88ae4b818cc1502`.

**Confirmed:** no native log or schema-21 record exists. The runtime root is
preserved, zero dedicated-prefix survivors were observed, and no cleanup
failure marker exists. Overlay source links were created, but plugin and
Address Library destination files are absent. The private Proton diagnostic
log was not read.

**Unknown:** no constants/RVAs/digests/words, MXCSR boundaries, ABI/helper/
target contract, native pine04 fixture, plugin/AL staging identity, or native
retention result can be promoted. No retry or other mode was run.

## Fresh setup-06 discriminator (one approved run)

**Confirmed:** exactly one approved `pine04 --prelaunch-setup-only` command
completed. The current typed artifact is schema 1, 151 bytes, mode 0600,
SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`, with
`registry-readback/success`, `child_status=0`, and `setup-only-complete`.
Writer readback validation passed.

**Confirmed:** cleanup preceded retention. The fresh runtime root was retained
after zero dedicated-prefix survivors; `CleanupFailure.json` and all
`ogc-registry` transport objects are absent. The fresh overlay has no `Data`.
No plugin, Address Library, Gamescope, Skyrim/native capture/log/schema,
full-mode, pine05, comparator, or candidate work occurred. The capture's
private Proton log was not read or published.

**Unknown:** the raw positive marker is not retained, so its semantics are
represented only through the typed success state under the mandatory protocol
contract. The tool session did not expose a separate final shell exit field;
state is consistent with normal success. This is setup-only evidence, not
native/runtime evidence, and setup-05 remains Unknown.

## Mandatory profile proof protocol (static follow-up)

**Hypothesis:** requiring one mode-specific positive marker before retaining
any child outcome closes the remaining ambiguity between profile refusal and a
later Proton command failure without retaining raw streams.

**Confirmed static result:** configured diagnostic pipes now require exactly
one `profile-status=attested` marker for verify-only and exactly one
`profile-status=profile-attested` marker for executable wrapper paths. Empty,
duplicate, malformed, oversized, unknown, and mismatched payloads become
`profile-status-unavailable`; concrete fixed profile-loader refusal categories
remain separately allowlisted. Diagnostic FD setup/write/close failure blocks
Proton exec.

**Confirmed privacy result:** registry query bytes are not consumed or passed
to the validator unless the exact executable-mode marker was proved. Raw
Proton/profile/query stdout and stderr remain suppressed. The five reviewed
read-only selected-Proton witness descriptors remain unchanged.

**Confirmed static validation:** profile sources returning 0, 17, or 125 with
no marker, duplicate/mismatched/oversized payloads, FD failures, and no-exec/
no-validator behavior are covered. No Proton/Wine/Gamescope/Skyrim/native
runtime command ran. Setup-05 remains **Unknown**.

## Typed profile diagnostic protocol and full launcher authentication

**Hypothesis:** a bounded authenticated status descriptor can preserve the
profile failure category without retaining private Proton or registry output,
while proving when a later nonzero status belongs to the Proton command.

**Confirmed static result:** the profile attestor and both production source
loader boundaries accept only fixed ASCII status categories and a 512-byte
maximum. Source path/open/identity/hash, selected-profile, and compile refusal
categories are published only as `profile-attestation` with a null child
status. A `profile-attested` marker is emitted and its descriptor is closed
before Proton exec; later command status therefore remains separate. The
exact five read-only selected-Proton witness descriptors remain intentional.
Malformed, oversized, private-sentinel, wrong-hash, symlink, and descriptor
inheritance tests pass without retaining raw child streams.

**Confirmed static result:** full-mode launch receives the pinned attestor
digest and fixed bounded argv, reads/hash-checks the canonical source with
`O_NOFOLLOW|O_CLOEXEC`, closes the source descriptor, and compiles verified
bytes in memory. Direct pathname execution is absent. No Proton/Wine/
Gamescope/Skyrim/native runtime command was run.

**Unknown:** this experiment does not establish live Proton behavior, native
runtime provenance, or registry readback/cleanup/retention. Setup-05 remains
Unknown and is not attributed to this static repair.

## Remove redundant pre-capture profile re-exec (static)

**Confirmed:** the runner no longer performs a profile-source Python/Bash
whole-runner re-exec before cgroup and capture bootstrap. It no longer carries
the `OGC_COLLISION_PROFILE_SOURCE_HELD`/`OGC_COLLISION_PROFILE_FD` protocol.
The existing authenticated-byte loader is used directly after the capture
boundary for profile verification, prefix initialization, registry add, and
query production; sensitive FDs are closed at each child boundary.

Profile-loader failures after capture publish a strict `profile-attestation`
refusal. Static coverage passes 48 focused tests and 416 full Python tests
(one skipped). No runtime command was run, and setup-05's exact early refusal
remains Unknown rather than being attributed to this removed surface.

## Fresh setup-05 discriminator

**Confirmed:** exactly one approved fresh `pine04 --prelaunch-setup-only`
invocation exited 1. The requested capture directory remained absent and no
new runtime root was observed, so the run produced no current-schema artifact,
SHA-256, validator category, or retained query text. No staging or game/native
component was reached, and no project-owned unit remained.

**Unknown:** the early runner refusal did not durably identify its stage or
child status. It is not evidence for an empty/oversize/value-mismatch result,
successful registry readback, or cleanup/retention success. The run was not
retried; a future retry requires separately observable early-stage telemetry.

## Authenticated-byte loader correction (static)

**Confirmed:** production transport, validator, and selected-Proton profile
source execution uses a fixed child-boundary loader. It accepts only a
canonical bounded source path and expected digest, opens with
`O_NOFOLLOW|O_CLOEXEC`, checks descriptor/path identity before and after a
bounded SHA-256 read, closes the descriptor, and only then compiles verified
bytes in memory. The profile loader uses `__main__` semantics; the transport
loads the validator from verified bytes before calling it. Production Bash no
longer obtains transport/validator source FDs by redirection.

**Confirmed static validation:** 47 focused collision tests and 415 full
Python tests (one skipped) pass. Replacement-before-acquisition, symlink,
loader-flag, validator top-level, and profile-child FD-closure tests pass. No
runtime command was run.

**Unknown/residual:** this does not prove exact fixed `.cmd` bytes consumed by
Wine after final re-attestation, or eliminate selected Proton's final
pathname-to-exec race. No immutable loaded-runtime provenance is claimed.

## Held-source authentication extension (static)

**Historical checkpoint:** the earlier collision runner used canonical
regular-file checks and held descriptors for source attestation. The
authenticated-byte-loader correction above supersedes source execution while
retaining the profile digest and sensitive-FD closure gates. No runtime
command was run for this checkpoint.

**Unknown/residual:** a same-UID writer can mutate the fixed `.cmd` pathname
between final re-attestation and Wine pathname execution. The pre/post checks
do not prove the exact bytes executed, and this experiment does not establish
immutable loaded-runtime provenance or a successful live registry readback.

## Hardened fixed transport extension

**Confirmed static result:** the fixed command/output transport now retains
exact registry-directory, script, and output identities through cleanup.
Before each unlink it checks the held parent namespace and deletes only the
object created by this invocation. Directory rename/replacement and file
replacement tests prove the replacement remains untouched and cleanup fails
closed. A query output above 65,536 bytes is never read. The numeric transport
protocol is separately capped at 512 bytes; malformed or oversized framing is
generic failure and cannot carry query text.

The transport and validator are canonical non-symlink, bounded inputs loaded
through the authenticated-byte loader. Their SHA-256 values and identities
are checked before top-level execution; the validator executes from verified
in-memory bytes and is source-rechecked afterward. Prefix
initialization, registry add, and query production use the selected-Proton
attestor with the exact five-input profile contract. This host check does not
prove immutable loaded-runtime provenance, and the final pathname-to-exec
TOCTOU remains **Unknown**. The runner's global raw-argv preflight was removed;
the dedicated scoped lifecycle remains the ownership boundary.

**Confirmed static validation:** 40 focused collision tests pass. No runtime
command was run for this extension. A fresh setup-only transport verification
would be a separate lead-authorized action; this change does not authorize it.

## Static fixed command-file transport extension

**Confirmed implementation:** the registry-readback producer no longer relies
on a direct stdout pipe. It creates a fixed command and fixed output file in a
fresh `drive_c/ogc-registry` directory through the held prefix descriptor,
invokes only the fixed command, and reads the same output inode through its
held descriptor. The transport is bounded to 65,536 bytes and rechecks
prefix/drive/transport-directory/script/output identities before publishing a
numeric-only result. It unlinks both files, fsyncs, removes the directory, and
proves absence before completion; inability to prove cleanup is a distinct
failure. This adapts the internal descriptor-bound pattern in
`scripts/run-oracle-large-ref-merge-isolated.sh` (`write_registry_and_verify`,
around lines 643-900), not a new native or upstream claim.

**Confirmed privacy boundary:** producer stdout/stderr and validator output
are suppressed. Query bytes are transient transport data only and do not enter
the artifact, logs, or normalized output. Fake/local tests cover valid and
replacement paths, missing/symlink output, script mutation, over-cap/SIGPIPE,
ambiguous 125, timeout, producer stderr, and sensitive-FD closure. No runtime
command was run for this extension.

**Unknown:** the extension has not been exercised by a fresh Proton
setup-only run. Successful live readback and cleanup/retention remain
unestablished; the existing setup-04 result predates this transport. The
selected Proton script and fixed command retain final pathname lookup races
despite immediate identity rechecks; the collision validator executes from
verified in-memory source bytes.

## Fresh setup-04 discriminator

**Confirmed:** exactly one approved fresh `pine04 --prelaunch-setup-only`
command reached registry readback and exited 1. The current artifact records
`registry-query-empty` with validator status 3 and `child_status=null`; its
SHA-256 is
`b684f686467664cac62f43c316f599b184cfe9e1b1a3a1b5f5bb9752bb6a20c5`.
No plugin, Address Library, overlay `Data`, Gamescope, Skyrim, native capture,
pine05, comparator, or candidate work occurred. No cleanup marker or exact
project-owned unit remained; the ignored runtime root is retained as failure
evidence. No raw query text was retained or published. Successful readback and
retention remain Unknown; no retry was made.

## Static split repair

**Confirmed:** new status 3/reason `registry-query-empty` is accepted only
with producer status 0. New status 9/reason `registry-query-oversize` is
accepted with producer status 0 or 141. Existing statuses 4-8 are unchanged;
other simultaneous failures remain conservative. The retained setup-03
combined artifact is not rewritten and remains compatibility evidence. No
runtime command was run for this split.

## Question

Can the isolated collision runner make prefix initialization and registry
readback observable without staging the game/plugin or launching Skyrim, while
keeping setup children outside the authenticated parent descriptor boundary?

## Contract

The runner's `--prelaunch-setup-only` mode uses the same dedicated Proton
prefix setup helper as the full path. It publishes one owner-only,
descriptor-bound `PrelaunchSetup.json` with exact stage/status/child-status/
reason fields. It stops after registry readback. Full-mode staging is a later
stage and Gamescope/Skyrim are unreachable in this mode.

### Categorical refusal repair

**Confirmed static contract:** the validator now maps only seven bounded stream
conditions to private process statuses: empty, oversize, decode/format,
row-count, name/type, exact-value, and traversal. The setup helper maps those
statuses to allowlisted artifact reasons and keeps unknown statuses generic.
Validator stderr and query bytes are suppressed; no raw value enters the
artifact. The retained setup-02 artifact predates this contract, so its exact
category remains **Unknown** and no runtime retry was performed.

External status 125 is deliberately treated as ambiguous and recorded only as
null/`child-status-unavailable`; no wrapper-cause claim is made. Validator
status 3 (empty) is accepted only when the producer status is 0. Status 9
(oversize) takes precedence when the producer status is 0 or 141, making an
over-cap stream stable across pipe timing. Other simultaneous failures map
conservatively to producer failure or generic unavailable status.

The pre-split `registry-query-empty-or-oversize` reason is retained only for
reading historical schema-1 artifacts through the legacy validator. The new
descriptor-bound writer rejects it before creating `PrelaunchSetup.json`.

## Result

### Historical setup-03 pre-split verification

**Confirmed historical evidence:** setup-03 reached registry readback and
failed closed with the pre-split `registry-query-empty-or-oversize`,
`child_status=null`. Its independently readable artifact SHA-256 is
`51b135650139955a78122d4cea8d55b2b8be22cc203417ad9628f4faf9f3781e`.
No staging or game/native component occurred, and no cleanup-failure marker or
project-owned unit was observed. The ignored runtime/capture remain failure
evidence; this is not a current split-category result. Empty versus over-cap
is **Unknown**.

Read-only inspection of the retained prefix is **Confirmed** to find one
target key section and one well-formed string value row whose decoded value
matches the intended overlay identity. This establishes stored prefix state
only. Bounded log mention counts were recorded without retaining or publishing
raw registry/query text; the query subcause remains **Unknown**.

### Post-hardening verification

**Confirmed:** exactly one approved fresh post-hardening run reached the
registry query stage; the bounded exact-row validator rejected the stream;
category **Unknown**. Its independently validated artifact records
`stage=registry-readback status=failed child_status=null
reason=registry-readback-failed` and has SHA-256
`e75aa97736135cc2ebd9200f72b47309736b83aa055e573f84b3fc76d65ad6d8`.
The raw pipe is not retained. The prefix and empty overlay remain ignored failure evidence;
there was no plugin or Address Library staging, Gamescope, Skyrim, native
capture, cleanup marker, or project-owned user unit. No retry was made.

**Confirmed historical result:** the earlier pre-hardening run's registry query returned zero and the
pre-hardening runner wrote:

```text
stage=registry-readback status=success child_status=0 reason=setup-only-complete
```

The query value was not retained or validated, so this historical artifact is
not accepted readback evidence under the repaired contract. It exited 1
afterward because retention was attempted before exact-prefix cleanup. The
retained `CleanupFailure.json` truthfully reports
`runtime-retain-precondition` / `retain-precondition`, cleanup status 0,
retention status 1, and scoped ownership. The runtime root and capture remain
ignored private failure evidence. No plugin or Address Library was staged;
Gamescope, Skyrim, and native capture were not started.

**Confirmed repair:** the runner now validates one exact bounded query row
before success and invokes exact-prefix cleanup before retention. Static
helper, writer, child-FD, lifecycle, syntax, and full Python tests pass.
**Unknown:** the repair did not produce an accepted live setup-only result;
the later post-hardening refusal is recorded above. No native run was made.

This experiment establishes only setup sequencing/telemetry. It does not
establish native runtime identity, SetRotation semantics, Skyrim behavior,
collision equivalence, or publication authorization.
# Descriptor-relative full staging and profile-loader follow-up (2026-08-25)

**Status:** Static/offline validation only.

The active staging function now performs all overlay and fresh-prefix
mutations through held runtime/prefix descriptors. The test matrix substitutes
overlay/Data/Plugins and prefix Documents/INI/log entries, injects existing
prohibited names and source mutations, and verifies bounded typed refusal with
unchanged outside sentinels. Large-reference verify-only and tagged profile
initialization use the same in-memory source loader and pinned attestor digest.

No runtime command was run. A live full-mode retry is a separate gate; the
retained preflight-04 generic refusal remains **Unknown**.
# Prelaunch setup telemetry boundary

## 2026-08-26 diagnosis and repair

**Confirmed:** the setup writer is the only publisher of `PrelaunchSetup.json`.
When it cannot publish after the full prelaunch transaction, the helper now
records an internal bounded telemetry failure and the lifecycle publishes
`launch/telemetry-publication-failed` in `NativeRunOutcome.json`. No command,
path, registry value, stream, exception, or private child output is retained.

An offline failing-writer fixture proves that no setup artifact plus a native
outcome is classified as telemetry-publication-failed rather than generic
launch-failed. A successful writer remains exclusive/canonical and preserves
the existing schema1 setup grammar.

**Unknown:** the precise child condition behind the earlier retained
launch-failed root cannot be recovered from its intentionally bounded output.
One fresh setup-only diagnostic is the next decisive check.
