# ADR-0065: Selected-Proton mapped-image schema-3 admission contract

## Status

Accepted for the 2026-08-24 static/build prerequisite and the separately
authorized bounded Fixture A checkpoint. The current-schema A reached mapped
admission and root rendezvous, then refused at the bounded empty-argument
census; no release ACK or Fixture B run followed.

The exact attempt sequence was two actual launches and two prelaunch failures:
`live01` was an actual stale-schema launch rejected by current validation;
`live02` and `live03` failed before live runtime evidence, with their exact
causes not retained in durable artifacts; `live04` was the only current-schema
launch. No Fixture B attempt occurred.

## Decision

Keep the offline compiler independent of Skyrim, Wine, Proton, and process
access. The developer-only large-reference path now uses schema 3 for its
admission, refusal, root-rendezvous, release-ACK, and root-trigger records.
Schema 1 and schema 2 records are historical and are rejected by current
validators.

Success records carry the exact relation
`main-module-selected-proton-mapped-image-attested`, profile identifier
`ogc.selected-proton-10.0-5-input-v1`, profile digest
`e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7`, and
`native_mapped_image_status=0x00000000`. Native code separately requires a
`MEM_IMAGE` main-module mapping, a bounded `GetMappedFileNameW` path
observation, and a dynamically resolved `NtAreMappedFilesTheSame` comparison
between the loaded module and a read-only `SEC_IMAGE` view made from the held
current-file handle. Only exact status zero succeeds; missing export, mapping,
view, identity/path/hash/size recheck, comparison, or cleanup failure refuses.

The host runner independently hashes and rechecks exactly five canonical,
non-symlink regular inputs before launch: Proton script, wineserver, wine64,
x86_64-unix `ntdll.so`, and x86_64-windows `ntdll.dll`. The deterministic
profile digest is SHA-256 of the documented newline-delimited profile
construction in the selected-Proton experiment. The profile wrapper opens
each input with `O_NOFOLLOW`, applies per-file and aggregate caps, streams from
held descriptors, rechecks device/inode/mode/size and pathname identity, and
retains the descriptors through each Proton exec. It re-attests immediately
before every Proton use. The final path-based exec has a residual TOCTOU
window and is not immutable loaded-runtime provenance. A child environment
token is not runtime proof; host file attestation is the gate.

Before that profile or any private scope/capture/runtime setup, the runner
authenticates the approved canonical Windows Release `GrassOracle.dll` with a
held `O_NOFOLLOW` descriptor, bounded streaming SHA-256, and pre/post
device/inode/mode/size checks. Its reviewed digest is
`b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c`; an
overridden source requires an explicit reviewed lowercase digest. Schema/event
markers are only compatibility diagnostics and never the identity proof.
Later staged-copy/native checks remain mandatory, and pathname-to-exec retains
the documented TOCTOU residual.

The same reviewed digest remains authoritative for every later source
recheck and staged-overlay hash. The override environment is forwarded solely
for repeated host attestation; native code does not consume it as self-module
identity. The staged overlay is rechecked against the reviewed digest
immediately before each bounded Proton-use boundary and actual gamescope
launch. Replacement during source-to-overlay staging must refuse before
Proton/Skyrim launch; this is not an atomic or immutable-copy guarantee, and
concurrent-write residuals remain explicit.

Failure records never carry the success relation. Environment/profile mismatch
is a prelaunch refusal. Linux executable provenance and Windows/Linux PID
equivalence remain `not-established`. The live A result does not authorize a
release ACK, graph/process-memory read, or Fixture B after the bounded census
refusal; the standalone compiler remains independent.

## Rationale and evidence boundary

The synthetic A/B capability in [ADR-0064](0064-selected-proton-mapped-image-identity.md)
is the prerequisite evidence, not a native-Windows or Win32 portability claim.
This decision changes only the developer diagnostic contract and preserves the
prior exact path/current-file checks. The separately authorized A follow-up
reached current-schema admission but refused before release/ACK; the existing
private synthetic artifact predates later hardening and remains bounded
evidence only.

## Evidence

Implementation is in `src/LargeReferenceRuntimeCapture.cpp`,
`scripts/run-oracle-large-ref-merge-isolated.sh`, and the strict validators in
`tools/`. Static/source tests are in the large-reference test modules and the
synthetic PE contract tests. Upstream API and Wine implementation context is
pinned in `docs/SOURCES.md` to immutable source locations.
