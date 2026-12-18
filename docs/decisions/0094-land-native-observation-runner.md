# ADR-0094: Dedicated LAND native-observation runner boundary

Date: 2026-08-28

Status: Accepted for offline launch-readiness; native execution pending review

## Authorized run-01 rerun boundary (2026-08-28)

The first post-repair fresh `run-01` rerun failed closed during the selected
Proton prefix-initialization probe with child status `3`. The retained
`PrelaunchSetup.json` and `NativeRunOutcome.json` classify this as
`prefix-initialization/child-nonzero` and `admission/admission-failed`; cleanup
returned `0` and no cleanup marker was needed. The bounded Proton log records
Wine headless-window/RPC startup failures after `cmd.exe /c exit`, but does not
prove that they are the sole cause of the return status. No native LAND
evidence was accepted. The fresh private runtime remains retained, and an
offline deterministic profile-boundary probe is required before another
native role; the original failed run-01 artifacts remain immutable.

## Controlled run-01 result and profile-protocol repair (2026-08-28)

The first authorized `run-01` invocation reached only the private Proton
prefix/profile boundary and failed closed. Its retained bounded artifacts
record `profile-attestation` / `child-status-unavailable`, followed by a
fail-closed cleanup signal result. No native LAND terminal or observation was
accepted. Source diagnosis and an offline synthetic test confirmed that the
hermetic `proton_env=(env -i ...)` discarded the diagnostic-FD assignment
supplied outside the array. The prelaunch helper now injects that descriptor
inside leading `env -i` and `/usr/bin/env -i` arrays, while exporting the
legacy fallback for non-hermetic callers. A runtime rerun remains pending
independent approval; the cleanup artifact's more specific signal failure
cause remains Unknown.

## Current authentication maintenance (2026-08-28)

The typed-outcome writer update required bottom-up propagation through shared
offline evidence validators and disconnected SetRotation diagnostics. Current
SHA-256 values are maintained in `docs/SOURCES.md`; historical evidence
hashes remain unchanged. This source-chain repair changes no runner launch
boundary and adds no native evidence.

## Decision

The private Proton HOME has a separate authenticated Steam-client dependency
boundary documented in [ADR-0095](0095-hermetic-steamclient-boundary.md).
Both native SDK clients are staged and revalidated at each Proton-backed phase
using the exact current source sizes (`46520512` bytes for linux64 and
`48880896` bytes for linux32) and pinned SHA-256 values. This does not expand
the selected-Proton five-input profile contract or replace the normal `run`
verb.

Use `scripts/run-oracle-land-texture-v2-isolated.sh` as the sole runner for
the v2 LAND native observation. Every invocation carries exactly one closed
role (`run-01`, `run-02`, or `run-03`) and a caller-selected fresh capture and
runtime identity. `--preflight` and `--stage-only` are process-free and do not
create or mutate a Proton prefix. Native execution requires explicit
`--launch`.

The runner reuses the reviewed cgroup admission, descriptor-bound prelaunch
staging, and exact-prefix pidfd cleanup helpers from the collision runner. It
stages only the required game overlay, generated v2 ESP, Release GrassOracle
DLL, and exact private Address Library. Source Data/SKSE and NGIO are excluded.
Native invocations hold one owner-only private lock across all roles, and
stage-only destinations are restricted to existing canonical owner-only
`runtime/private/land-v2-*` direct overlays. The runner revalidates all held
source identities before private-root creation, before a future process start,
and before output normalization; all five selected Proton profile inputs are
individually hash-pinned.
The synthetic ESP is enabled in the dedicated prefix using an exclusive
`AppData/Local/Skyrim Special Edition/Plugins.txt` containing the five base
masters followed by the fixture plugin. This location and load order are
based on the repository's prior controlled runner implementation
(`scripts/run-oracle-large-ref-merge-isolated.sh:550-601`); actual engine
activation remains unverified.

The future launch path rejects all caller identity/path overrides and therefore
uses only the compiled controlled-game and audited input pins. Immediately
before a runtime process could start, a no-follow descriptor validator checks
the overlay executable/loader resolution, generated ESP, DLL, Address
Library, exact activation file, profile attestor, headless launcher, and
root-owned canonical `/usr/bin/gamescope` (SHA-256
`b08862cc5da88a4b46f4364623f5dbfc67f5250bad622b80aac9b967048e5082`). The
same source and staged checks run after cleanup. This is descriptor/path
stability evidence, not an atomic pathname-to-exec guarantee.

The runner provides an explicit process-free `--launch --admission-test`
boundary for shell regression tests. It runs launch identity admission and
canonical scanner initialization, overwrites inherited scanner variables, and
exits before cgroup, prefix, lifecycle, or runtime setup. It is not a native
launch substitute and is rejected with `--preflight` or `--stage-only`.

The shared authenticated outcome writer preserves the collision vocabulary and
adds only `staging-failed` and `staged-surface-failed` under the `admission`
stage for LAND. LAND post-launch failures explicitly advance to writer-
accepted log, staged-surface, terminal, or publication reasons before EXIT;
they cannot be serialized using a stale prior phase.

The runner initializes fresh roots, descriptors, lifecycle state, outcome
writers, and tool pins before sourcing the shared trap helper. It then builds
explicit `env -i` Gamescope and Proton/profile environments before prefix
initialization. F-267 fixture/activation failures are recorded as bounded
admission/staging progress; they are not native observations. The persistent
role lock compares pre-open, held-descriptor, and post-open path identity.

LAND evidence validation and publication are separate boundaries: validation
emits a bounded canonical payload without creating a path, and an exclusive
publisher writes only that validated payload. Malformed, incomplete, or
out-of-order evidence maps to `native-log-refused`; output collision/write
errors map to `publication-failed`.

The runner holds canonical current-owner, non-group/world-writable
`captures/private` and `runtime/private` directory descriptors across fresh
child creation and validates the persistent lock's owner/mode/type and
descriptor/path identity. The shared transient scope uses `/usr/bin/env -i`
and `/usr/bin/bash` with derived canonical account and `/run/user/<uid>/bus`
values; inherited BASH_ENV, Python, LD_*, and manager environment values are
not forwarded.

All immutable inputs are held and rehashed before launch and before accepting
output. Native logs are copied to a private capture before cleanup and are
normalized only after exact-prefix quiescence and retention proof. A complete
terminal must validate to exactly 25 observations; a refusal remains a typed
zero-observation native outcome.

## Evidence and limits

**Confirmed:** offline tests cover role/environment admission, canonical path
and identity checks, exclusive fixture/DLL/activation writes, staged-surface
replacement refusal, terminal complete and refusal validation, lock
serialization, and static absence of broad process signals. The v2
artifact remains bound to manifest SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`, artifact
SHA-256 `220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`,
and size 120,978 bytes.

**Inference:** `Plugins.txt` is the appropriate dedicated-prefix activation
mechanism because the existing controlled load-order runner writes that exact
path and marks enabled records with `*`.

**Unknown:** this implementation phase did not launch Skyrim, SKSE, Wine,
Proton, Gamescope, or registry operations. Plugin acceptance, actual
activation, runtime FormID mapping, lifecycle readiness, cleanup behavior, and
`TES::GetLandTexture` semantics remain unobserved. No modlist or normal Steam
prefix state was inspected.
