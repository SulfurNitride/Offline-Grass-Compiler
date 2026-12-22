# ADR-0076: Full prelaunch staging-only diagnostic boundary

## Status

Accepted; two approved staging-only live diagnostics passed the normal and
controlled-model staging/setup/no-launch boundaries. The prior full-mode-only
telemetry child cause remains Unknown.

## Decision

Add the mutually exclusive developer option
`--prelaunch-staging-only` to the isolated collision runner. It follows the
full prelaunch path through selected-Proton verify-only/profile operations,
fresh-prefix initialization, registry add/readback, descriptor-bound
asset/config/controlled-model staging when selected, and authenticated
`PrelaunchSetup.json` publication, then exits before Gamescope, the headless
launcher, Proton game launch, or Skyrim.

The existing `--prelaunch-setup-only` mode remains unchanged and stops after
prefix and registry setup. Staging-only accepts no capture, trace, ownership,
or setup-only mode combination. Its successful setup artifact is
`staging-preconditions/success/child_status=0/reason=setup-complete`.

The subordinate `--stage-controlled-owner-model` flag is accepted only with
staging-only and the pinned pine05 controlled-model fixture. It invokes the
existing descriptor-bound model staging transaction with trace capture still
disabled. Selected-Proton verify-only/profile, fresh-prefix initialization,
and registry add/readback operations remain part of this isolated prelaunch
path. The flag is a staging precondition only; it does not authorize a trace
role, native capture, Gamescope, the headless launcher, a Proton game launch,
or Skyrim execution.

Before setup publication succeeds, the existing native terminal-outcome path
remains enabled so an authenticated publisher failure is classified as one of
the fixed phase reasons (`telemetry-sensitive-fd-boundary-failed`,
`telemetry-source-authentication-failed`, or
`telemetry-publisher-execution-failed`) when proven, otherwise the historical
`launch/telemetry-publication-failed`; an ordinary staging failure remains a
typed failed setup plus `launch-failed` terminal classification. After a
successful setup artifact, the staging-only finalizer disables native outcome
publication, proves cleanup before retention, sets final success, removes the
traps, and emits only a bounded completion message. It cannot publish a
native success artifact.

## Evidence

**Confirmed:** the runner branch is before the Gamescope/headless-launcher
exec path. Focused offline fixtures prove setup publication, cleanup-before-
retention ordering, cleanup/retention refusal, missing-success refusal,
Gamescope/headless sentinel non-execution, and authenticated publisher failure
classification. A deterministic signal-finalizer fixture also proves that
status 130/143 during cleanup cannot reach launch or fabricate staging/native
success. Existing setup-only, native-outcome, descriptor, profile, and
staging contracts remain unchanged.

**Confirmed live boundary:** one fresh approved normal staging-only command and
one fresh approved controlled-model staging-only command exited 0 with the
canonical setup success artifact, proved cleanup before retention, and left no
owned process/unit or cleanup-failure marker. Selected-Proton setup/profile,
prefix initialization, and registry add/readback ran inside the fresh isolated
prefix. Neither command produced native outcome/capture evidence or reached
Gamescope, a Proton game launch, or Skyrim. One registry match was confined to
the retained isolated private prefix.

The controlled-model run matched the reviewed model, plugin, and Address
Library identities recorded in F-243. This confirms the controlled staging and
setup publication path only; it does not recover the suppressed phase of the
retained post-staging-01 failure.

**Unknown:** the suppressed child cause behind the earlier full-mode-only
`telemetry-publication-failed` outcome. These staging-only results do not
validate schema23/native conversion, collision, CGID, or production behavior.
F-244 subsequently records the completed typed-phase exact-three/control
sequence under the exact-role/fresh-root rules; this ADR does not promote that
candidate beyond the bounded evidence scope.

## Boundary

This option is observability and prelaunch-lifecycle tooling only. It does not
create native capture evidence, alter schema 22/23, promote SetRotation or
owner-conversion semantics, or change collision/provider/compile-plan/CLI/CGID
behavior.
