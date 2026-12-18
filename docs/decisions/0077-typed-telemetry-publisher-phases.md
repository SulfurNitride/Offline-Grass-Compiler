# ADR-0077: Bounded setup-publisher failure phases

## Status

Accepted for the isolated runner's prelaunch telemetry boundary. The later
controlled-model staging-only run is recorded in F-243. This ADR records an
observability taxonomy only; it does not authorize a runtime retry, native
capture, or production behavior.

## Context

The runner suppresses raw publisher streams and arbitrary exceptions. That
privacy contract made a failed setup publication observable only as a generic
outer status, even when staged runtime state was retained. A phase label is
useful only if it is produced by the trusted loader boundary and cannot be
selected by the publisher or raw child output.

## Decision

The shared inline authenticated Python loader uses three private internal
statuses: `120` for a sensitive descriptor-boundary failure before publisher
execution, `121` for source path/open/identity/hash/compile/invocation
authentication failure, and `122` for publisher execution or bounded write
failure after source authentication.

The prelaunch helper maps only these exact statuses to the corresponding
allowlisted `NativeRunOutcome` launch reasons:
`telemetry-sensitive-fd-boundary-failed`,
`telemetry-source-authentication-failed`, and
`telemetry-publisher-execution-failed`. Any other nonzero status maps to the
historical generic `telemetry-publication-failed`. A publisher's `SystemExit`,
low-level exit, signal, exception, stdout, stderr, path, argv, or errno cannot
select a private phase. After source authentication and compilation, the
publisher runs in a child and the loader requires an exact private completion
token together with a clean zero wait status, so `os._exit(0)` cannot become
false success.
The outer fail-closed status remains 125; schema-1 outcome grammar is extended
only by these enum values.

The runner's `--stage-controlled-owner-model` subordinate flag is accepted
only with `--prelaunch-staging-only` and the fixed pine05 model. Selected-Proton
verify-only/profile, fresh-prefix initialization, and registry add/readback
still run inside the fresh isolated prefix. It runs the existing
descriptor-bound controlled-model staging transaction and authenticated setup
publication without trace capture, Gamescope, a Proton game launch, or Skyrim.
A successful staging-only branch disables native outcome publication before
cleanup/retention, so it cannot fabricate native success.

## Evidence and boundaries

**Confirmed:** offline tests cover phase mapping, generic fallback,
authenticated source/hash/descriptor failure, publisher failure, controlled
model staging plus setup publication, mode incompatibility, no-launch
sentinels, cleanup/retention ordering, low-level exits, signals, and refusal.
Current writer
source pins are setup
`86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
native
`2358d8abbd235e233185579888054b4b6540eb626cf37809b0d7c2899d45b2dc`.

This is an authenticated exact-source trust boundary rather than a sandbox:
a deliberately malicious pinned source could inspect inherited descriptors or
attack its loader process. The guarantee is limited to preventing publisher
termination behavior from selecting internal phase 120 or 121.

**Unknown:** the retained post-staging-01 live outcome is still the generic
`telemetry-publication-failed` result; its suppressed child phase cannot be
recovered from privacy-safe artifacts. F-243 confirms the separate
controlled-model staging-only path but does not identify that historical
phase. F-244 later records the separate exact-three/control trace result; it
does not reclassify the old failure or change this telemetry decision.
Schema22/23 payloads, native conversion, collision, CGID, and production
behavior remain outside the decision.
