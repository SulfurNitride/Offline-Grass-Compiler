# Experiment: F-267 LAND native-observation runner readiness

## F-272 retained v6 run and refusal finalization repair (2026-08-29)

**Confirmed (retained runtime):** exactly one authorized v6 `run-01` reached
the v6 nested provenance terminal at case/point `2/2` and refused with zero
observations. The bounded raw log is mode `0600`, size `1143`, SHA-256
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; Proton
is mode `0600`, size `344652`, SHA-256
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
Prelaunch is mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
NativeRunOutcome is mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`.
The retained outcome is stale `admission`/`staged-surface-failed`; no typed
terminal or envelope exists in that private capture. Cleanup/retention were
clean, no in-scope process survived, and no retry occurred.

**Confirmed (bounded diagnosis):** offline terminal validation recovers the
closed categories `other`, `zero-form-id`, and `no-or-empty-source` for the
nested texture set. This rejects controlled nested record/pointer/source
provenance for this fixture/run only. It does not prove cloning, synthesis,
content values/assets, or a LAND selection rule; those remain **Unknown**.

**Confirmed (offline repair):** v6 finalization is terminal-first. Complete
logs are normalized through the complete path; an exact nested diagnostic
refusal uses the dedicated strict `--refusal-envelope` operation. The runner
publishes valid refused terminal and envelope artifacts individually with
owner-only exclusive writes, then records `terminal` /
`valid-terminal-refused` / `failed` with zero observations and a nonzero body.
Malformed, cross-version, generic, or otherwise unnormalizable logs publish
neither typed artifact and remain `native-log`/`native-log-refused`. The two
files are individually atomic/exclusive, not one claimed transaction. The
v2-v5 runner finalization contracts remain unchanged.

**Design only:** the next candidate is a v7 content-fingerprint diagnostic,
not an implementation in this checkpoint. Pinned xEdit/Mutagen/CommonLib
schemas establish TXST texture slots and LTEX TNAM, but runtime loadability of
an asset-free project-owned TXST and persistence of its content are **Unknown**.
Only a source-backed safe field, preferably a synthetic project-owned TX00
string with no redistributed asset, should be considered. A match would prove
at most nested TXST-content provenance and never the LAND selection rule.

## F-272 v0.3.75 v6 nested texture-set provenance (offline implementation)

**Confirmed (retained evidence):** the v0.3.74 v5 run reached fixture
admission and refused at case/point `2/2` with zero observations after an
anonymous result's nested texture-set pointer did not match a controlled TXST
pointer. Bounded raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; bounded
Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.

**Confirmed (offline):** the v0.3.75 v6 runner, schema, normalizer, and probe
reuse the exact v5 fixture (size `121242`, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`) and
manifest SHA-256
`67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.
The shared compiled classifier emits only nested pointer (`T0/T1/T2/other`),
FormID, and source categories, with the pointer-to-matching-ID/fixture-source
invariant. No raw identity fields are serializable. The v6 runner retains the
hermetic Steam-client/Gamescope/FD/fresh-root/no-retry boundaries and the
global `.land-v2-native.lock`; the retained v6 run is documented above and no
additional retry was performed.

**Interpretation:** a controlled nested relation would establish only bounded
record-reference provenance, not pointer identity, cloning, or engine LAND
selection. The single retained v6 run and finalization repair are documented
above; no additional v6 retry is authorized.

## F-271 retained v0.3.74 v5 diagnostic run (2026-08-29)

**Confirmed (retained runtime):** exactly one authorized v5 `run-01` reached
the lifecycle, main-menu, and v5 fixture/plugin admission gates, then failed
closed at case/point `2/2` with schema-5 terminal status `refused`,
`observation_count=0`, and
`unexpected-texture-provenance-anonymous-texture-set-refused`. Capture
`captures/private/land-v5-run-01-20260829T043047Z` and matching private
runtime are retained. Command exit was `1` after approximately 24.4 seconds;
cleanup and retention statuses were `0`; no in-scope process survived; no
run-02 or run-03 was performed. Prelaunch is mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`;
NativeRunOutcome is mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
the raw plugin log is mode `0600`, size `991`, SHA-256
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; and
the Proton log is mode `0600`, size `345297`, SHA-256
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.

**Confirmed (bounded result):** v5 WRLD/LTEX/TXST/CELL/LAND admission
succeeded. The case/point `2/2` `GetLandTexture` result was a zero-FormID,
no/empty-source anonymous `TESLandTexture`; its `textureSet` pointer was
non-null but did not uniquely equal any controlled fixture TXST pointer. This
rejects direct controlled TXST-pointer identity for these fixtures/runs. In
combination with the prior v4 scalar mismatch, direct SNAM-copy provenance is
also rejected for these fixtures/runs. The nested texture-set source and
identity, general clone behavior, and engine selection remain **Unknown**;
this run does not prove a zero scalar or any asset identity.

**Implemented (offline):** the v0.3.75 v6 runner reuses the frozen v5 fixture
and the nested-provenance contract classifies FormID, source, and pointer
relations only. It preserves hermetic staging, the shared global lock,
no-retry behavior, and zero-observation refusal on incomplete evidence. It
does not emit raw identities or claim original pointer identity or engine
selection. Its retained run and finalization closeout are documented above;
the next possible milestone is design-only v7 content provenance.

## F-268 v3 historical differential checkpoint (2026-08-28)

**Confirmed:** the retained v0.3.70 v2 run reached lifecycle, then its
untyped WRLD lookup for local ID `0x000001` returned null and emitted
`fixture-worldspace-lookup-refused` with zero observations. The omission cause
is **Unknown** and a low-ID explanation is only a **Hypothesis**.

The historical no-launch runner is
`scripts/run-oracle-land-texture-v3-isolated.sh`. It stages only the v3 plugin
and uses schema-3 v3 mode/contract/event identities. The v3 fixture maps only
WRLD to `0x000800` and K0/K1/K2 to `0x000801`/`0x000802`/`0x000803`; all v2
CELL/LAND records and query points are retained. The v2 runner remains
historical, but both versions use the shared global
`runtime/private/.land-v2-native.lock`; a held-lock test rejects v3 before
capture/runtime creation. No runtime was launched; independent review is
required before exactly one future v3 `run-01`.

Date: 2026-08-28

Status: superseded by F-269 provenance diagnostic, built as project/plugin
`0.3.71`; the retained run produced no accepted LAND observation. The current
provenance runner and one future run-01 require independent review.

## v0.3.69 worldspace refusal and v0.3.70 diagnostic artifact (2026-08-28)

**Confirmed (retained run):** the reviewed v0.3.69 run reached the lifecycle
and main-menu wait, then refused before its first query with zero observations
and `fixture-worldspace-refused`. Its bounded `NativeRunOutcome.json` is mode
`0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; the
private plugin log is mode `0600`, size `958`, SHA-256
`1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11`.

**Confirmed/Unknown (offline diagnosis):** CommonLib's typed lookup collapses
missing and wrong-type records; pinned xEdit marks WRLD NAMA required/default
1 while pinned Mutagen parses it optionally. The project fixture emits WRLD
EDID/DNAM/DATA and local ID `0x000001`. These facts do not prove which Skyrim
runtime condition failed, so no fixture identity or payload was guessed or
weakened.

**Confirmed (new boundary):** v0.3.70's probe uses untyped lookup and fixed
identity-free refusal branches for lookup absence, wrong type, local-ID
mismatch, first-source ownership, and additional-source/override presence for
each admitted record family. The normalizer's current producer vocabulary is
exactly 204 codes; index-11 missing-LAND branches are excluded. The default
live path rejects `fixture-admission-refused` and
`fixture-worldspace-refused`; a separate trusted-digest API handles only the
two documented retained historical logs. No raw runtime identity is emitted.

**Confirmed (offline build):** the dedicated ignored PE64 artifact is version
`0.3.70`, mode `0755`, size `1479168`, SHA-256
`b4e3183bcb5dec2b65c6b57ae4765f77ffb8161bb54b6dc44ebccae1d49af46a`; its
package is size `507241`, SHA-256
`5b6efc8e1832e4d3c10229e47006bcfa5bae3db14edf47ff638ee79904406b58`. The
earlier provisional v0.3.70 hashes
(`18173bb3fb8f1617bc97a581b577ee5050be48c06c013ac715f1609b1f820ea6` and
`d0ab2152a730647a480c55c801d601448efa54142360ddece1f2e9a49e34d07d`) were
superseded by the source-array correction. No
runtime was launched. Exactly one future diagnostic `run-01` requires
independent safety review.

## v0.3.68 fixture-admission refusal and v0.3.69 diagnostic artifact (2026-08-28)

**Confirmed:** the single retained v0.3.68 run reached the plugin lifecycle
gate and main-menu wait, then refused before the first query with
`observation_count=0` and the umbrella `fixture-admission-refused`. Its typed
native outcome is `admission` / `staged-surface-failed`, body `1`, cleanup `0`,
retention `0`; no observation or terminal semantic result was accepted. The
private bounded logs confirm RADV and Gamescope WSI swapchain creation, while
the empty Gamescope log provides no causal marker. Display-bridge causality is
**Inference**, not Confirmed.

Offline inspection of the generated fixture bytes, v2 spec/parser contract,
and CommonLib-bound source did not identify a single proven failing engine
condition. The probe therefore keeps every admission check fail-closed and now
maps each plugin/worldspace/texture/cell/LAND admission branch to a bounded
identity-free refusal code. The normalizer accepts only the closed native
refusal vocabulary and rejects arbitrary regex-shaped values.

The dedicated ignored artifact is now project/plugin version `0.3.69`:
`build/validation-win-land-v2/GrassOracle.dll`, PE64, mode `0755`, size
`1472512`, SHA-256
`48ded1a4fa63d5c2364cb82302adc84006123220088208772852c103238d6ea5`, mtime
`2026-08-28 19:28:48 -0500`; package size `505871`, SHA-256
`58fb99b20f9f424de0e7c03725af314bf513bf989ea6e5e5b9f9f3ea0bfc8b12`.
The historical collision artifact and v0.3.68 evidence remain intact. No
runtime was launched for this repair.

## Versioned artifact and Gamescope child bridge (2026-08-28)

**Confirmed (offline build):** project/plugin version is `0.3.68`. The
dedicated ignored artifact `build/validation-win-land-v2/GrassOracle.dll` is
PE64, mode `0755`, size `1468928`, SHA-256
`7739bff0d2efb8f1fddcb682c90e49464edb329f704449d538bc08eeaecf914b`, mtime
`2026-08-28 19:05:33 -0500`; its package is size `505003`, SHA-256
`787595bb1026f526876732f33ac25b4640e402f994d8f40117c5bae3babfc6c8`.
The historical collision artifact was not overwritten. The new artifact
contains the current version and v2 dispatch strings and was built without
launching any runtime.

**Confirmed (offline environment harness):** the runner's Gamescope child
uses one leading `env -i` allowlist by reusing the exact `proton_env` array and
invokes `/usr/bin/bash` directly after `--`. The fake-Gamescope/fake-child
harness proves generated display/session variables survive, required
Proton/profile/LAND bindings survive, hostile outer state is absent, and
sensitive FDs are closed. No host environment is copied and no display value
is guessed.

**Inference/Unknown:** the prior graphics failure is consistent with the
removed nested reset, but only a separately reviewed future run can establish
causality. This experiment does not authorize that run.

## Authorized fresh run-01 result (2026-08-28)

**Confirmed:** exactly one reviewer-authorized sanitized `run-01` command was
invoked, exited `1`, and was not retried; roles `02` and `03` were not run.
The capture and runtime roots were retained at
`captures/private/land-v2-run-01-steamclient-20260828T235024Z` and
`runtime/private/land-v2-run-01-steamclient-20260828T235024Z`. Prefix setup
completed with child status `0`, and both staged private-HOME Steam clients
were present with mode `0600` and the exact pinned identities: linux64
`46520512` bytes /
`abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`; linux32
`48880896` bytes /
`79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.

The runtime's 188-byte, mode-`0600` `GrassOracle.log` (SHA-256
`5cd1042e0bb430d1b5aa9afc97999a88acb2990c3caccdac6e1ee593a36be129`) records
the installed plugin `v0.3.67` refusing unsupported
`GRASS_ORACLE_MODE=land-texture-v2` on runtime `1.6.1170.0`. This confirms
Skyrim/SKSE reached plugin startup, but not v2 scheduler execution. The
runner's `NativeRunOutcome.json` is typed `native-log` /
`native-log-missing`; strict terminal normalization exits `2` with
`bounded-contract-failure`. No terminal, observations, raw held log,
`LandTerminal.json`, or `LandEnvelope.json` was accepted or published. The
post-run census found no matching process or user unit.

**Inference/Unknown:** this is a plugin-version/mode compatibility refusal
after the Steam-client staging repair, not evidence about LAND selection. The
smallest next step is an offline authenticated plugin compatibility check or a
reviewed rebuild that implements v2; no further native run should occur before
independent safety review.

The final Proton log's command header is `['./skse64_loader.exe']`; it records
the SKSE loader, SkyrimSE.exe, `steam_api64.dll`, the SKSE DLL, Steam client,
and GrassOracle.dll loading, followed by GrassOracle.dll unloading. It also
records no graphics driver, D3D11 swap-chain creation failure, and a Skyrim
access violation at RVA `0xE4CC81`; Gamescope's log is empty.

**Confirmed (executed revision; provenance boundary):** the runner revision
used by this retained run started Gamescope with an allowlist and then put
`${proton_env[@]}` (starting with `env -i`) at the head of the child argv. The
repository does not retain an immutable snapshot or digest of that executed
revision, so this historical fact is intentionally not cited to current
mutable source lines. **Hypothesis/Unknown (causal effect):** the inner reset
may discard display variables supplied by Gamescope, consistent with the
graphics failure but not proven by the empty Gamescope log. The current
versioned-artifact checkpoint above records the subsequent authenticated
allowlisted bridge repair; broad inheritance remains unjustified.

## Hermetic Steam-client staging checkpoint (2026-08-28)

**Confirmed:** the retained run-01 rerun stopped during prefix initialization
with child status `3` and selected-Proton native lsteamclient load failure;
cleanup completed and no native output was accepted. The cause is bounded to
the private HOME lacking the native Steam-client files required by the local
lsteamclient modules. It does not prove that this is the only cause of the
status-3 Wine startup result.

The pinned Valve Proton tag `proton-10.0-4b` resolves to commit
`e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6`; its `proton:1898-1900` setup
branch and `proton:1949-1973,2005-2013` normal `run` path are retained. Local
module strings expose the two required paths:
`$HOME/.steam/sdk64/steamclient.so` and `$HOME/.steam/sdk32/steamclient.so`.
The canonical source pins are linux64 size `46520512`, SHA-256
`abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`, and
linux32 size `48880896`, SHA-256
`79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.

**Confirmed (offline experiment):** synthetic source files stage into exact
private HOME paths with held parent descriptors, no-follow and exclusive
owner-only operations, bounded copy, fsync, and post-copy source/destination
identity/hash checks. Failure retains partial owner-only files/directories; no
pathname rollback is attempted because identity-check-then-delete is racy.
The shell runner revalidates this surface before prefix initialization, before
registry add/query, immediately before Gamescope/launch, and after cleanup.
The normal Proton `run` verb remains in use; no `runinprefix` substitution or
status masking was added. Focused adversarial tests cover source absence,
wrong size/hash, symlinks, mutation during copy, destination collision and
namespace/root substitution, post-stage mutation, and no-runtime ordering.

Failure-residue tests replace each newly-created `.steam`, `sdk64`, and `sdk32`
directory at the failure point; all replacements survive because staging
performs no pathname unlink/rmdir. Partial owner-only files/directories remain
as retained failure residue: identity-check-then-delete is not atomic. There
is no destructive normal rollback.

The shared prefix probe also uses the explicit six-argument request
`run cmd.exe /d /s /c 'exit /b 0'`. This is a separate command-status
determinism hardening (AutoRun and stale `ERRORLEVEL` are excluded), not a
replacement explanation for the native Steam-client lookup failure.

**Inference/Unknown:** the descriptor/path checks detect observed mutation but
cannot establish atomic path-to-dlopen provenance across every concurrent
same-UID replacement. No live runtime was run in this checkpoint. See
[ADR-0095](../decisions/0095-hermetic-steamclient-boundary.md).

## Authorized run-01 rerun result (2026-08-28)

**Confirmed (controlled run):** the one authorized fresh rerun exited `1`
before Skyrim during prefix initialization. `PrelaunchSetup.json` records
child status `3` / `child-nonzero`; `NativeRunOutcome.json` records
`admission-failed`; cleanup status was `0`, and no cleanup marker was created.
The selected Proton log records Wine headless-window/RPC startup failures
after the bounded `cmd.exe /c exit` request. Exact process and transient-unit
census was empty; no LAND terminal, GrassOracle log, observation, or
normalized output was accepted.

**Inference/Unknown:** the concrete status `3` is consistent with the repaired
profile diagnostic handoff surfacing the selected Proton child result, but the
bounded records do not isolate the complete cause. Keep the fresh runtime
retained and perform an offline deterministic prefix-boundary probe before any
additional native run. Do not reinterpret the original generic cleanup marker.

## Controlled run-01 result and diagnostic-FD repair

**Confirmed (controlled run):** the one authorized absolute-path `run-01`
invocation reached private Proton prefix initialization/profile attestation
and failed closed before Gamescope/Skyrim launch. Retained private artifacts
record `profile-attestation` / `child-status-unavailable`,
`NativeRunOutcome` `cleanup-failed`, and cleanup `signal-failed`. The Proton
log contains the bounded `cmd.exe /c exit` prefix command, but no LAND
terminal, GrassOracle log, observations, or normalized output was accepted.
The private runtime was retained; the post-run exact process census was empty
for Skyrim, SKSE, Proton, Wine, wineserver, and Gamescope.

**Confirmed (source diagnosis and offline repair):** the profile coprocess
provided its diagnostic FD as an outer shell assignment while the selected
profile array began with `env -i`, so the assignment was discarded before the
authenticated attestor. The helper now injects the bounded assignment inside
leading `env -i`/`/usr/bin/env -i` arrays and preserves the fallback for
non-hermetic callers. A synthetic profile-marker test passes. The cleanup
signal failure remains a bounded fail-closed result; its exact identity or
cgroup cause is Unknown, and the run was not repeated after repair.

## Hash-chain maintenance (2026-08-28)

The shared typed-outcome writer change was propagated through all active
offline authentication dependencies before validation. The current hashes are
listed in `docs/SOURCES.md`; no historical hash was rewritten and no runtime
was launched. Full Python discovery passed **698 tests** with **7 skipped**.

## Question

Can a future controlled v2 LAND observation run one role at a time with exact
input identity, dedicated plugin activation, private capture, and reusable
exact-prefix cleanup while keeping the offline path incapable of launching a
runtime?

## Method

`run-oracle-land-texture-v2-isolated.sh` requires one of `run-01`, `run-02`,
or `run-03` and an explicit `--preflight`, `--stage-only`, or `--launch` mode.
Offline preflight holds and rehashes the audited SkyrimSE.exe, SKSE loader,
Release DLL, and exact Address Library. Stage-only writes the generated v2
ESP and DLL with exclusive owner-only operations into a caller-created direct
overlay below the project `runtime/private/land-v2-*` root and can independently write the exact dedicated-prefix `Plugins.txt`
activation list. The explicit launch branch uses the reviewed shared cgroup,
prelaunch registry/staging, and exact-prefix lifecycle helpers.

After a future launch, the runner will hold the raw GrassOracle log in the
private capture root, prove exact-prefix cleanup/retention, validate one
complete or typed-refused terminal, and normalize only a complete 25-row run.
The normalizer's output is path-free and terminal refusal is not coerced into
an observation.

The launch boundary serializes all roles with an owner-only private lock and
rehashes every held source identity before private-root creation, before a
future process start, and before normalization. Stage-only requires a
canonical owner-only `runtime/private/land-v2-*` direct overlay; the selected
Proton script, wineserver, wine64, and ntdll inputs are individually pinned.
The future launch rejects all caller identity/path overrides. Its pre-launch
surface validator rechecks source-resolved overlay executables, no-follow
staged files, exact activation content/location, profile/launcher files, and
the root-owned canonical Gamescope SHA-256
`b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082`; the
same source/staged checks run after cleanup. The lock compares pre-open and
held-descriptor/path identities. These checks document bounded descriptor/path
stability, not atomic pathname-to-exec against every same-UID race.

An explicit `--launch --admission-test` was added as a process-free shell
boundary. It reaches launch identity admission and canonical prefix-scanner
initialization, overwrites hostile inherited scanner variables, and exits
before cgroup, prefix, or runtime setup. It does not establish cleanup or
native behavior.

The outcome-contract repair adds the two admission-only staging reasons to the
authenticated writer and exercises their lifecycle EXIT publication. The
runner now marks post-launch log-hold, staged-surface, terminal-normalization,
and final-publication failures with explicit bounded reasons. This remains
offline evidence only; no live cleanup or native outcome was observed.

The final classification repair validates terminal/full evidence to canonical
stdout before a separate exclusive publication step. Thus malformed or
out-of-order complete evidence is a native-log refusal, while an existing or
unwritable output is a publication failure. Root/lock identities are held and
rechecked, and the shared scope child receives only a derived `env -i`
allowlist including the canonical user runtime bus. Hostile environment and
synthetic root/lock rejection tests pass; no runtime was launched.

## Result

**Confirmed (offline tests):** the runner/staging suites' focused tests pass.
Synthetic shell harnesses cover launch override refusal, lock serialization,
staged replacement refusal, hostile environment admission, lifecycle ordering,
and no-runtime preflight. Preflight
and stage-only paths perform no subprocess launch beyond their bounded Python
contract tools, do not create or mutate a prefix, and do not read mod-manager
state. Input identity/path alias, exclusive stage/activation, exact
environment, terminal, and static broad-signal checks are covered.

**Inference:** the activation list path and `*` load-order convention are the
same as the existing controlled runner's implementation at
`scripts/run-oracle-large-ref-merge-isolated.sh:550-601`; this is not runtime
proof that Skyrim will activate the synthetic plugin.

**Unknown/refused:** no Skyrim, SKSE, Wine, Proton, Gamescope, registry,
private runtime capture, or normal prefix was accessed or launched. Synthetic
plugin acceptance, actual activation, runtime FormID mapping, lifecycle timing,
cleanup under a live process, and LAND selection semantics remain Unknown.

## Gate

Independent reviewer approval is required before invoking `--launch` for any
role. The first authorized run must retain its private diagnostics and remain
one process at a time; only complete, cleaned, normalized envelopes can feed
the existing v2 analyzer.
