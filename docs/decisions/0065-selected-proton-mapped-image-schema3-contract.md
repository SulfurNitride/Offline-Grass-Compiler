# ADR-0065: Selected-Proton mapped-image schema-3 admission contract

## Status

Accepted for the 2026-08-24 static/build-only prerequisite milestone.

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

Failure records never carry the success relation. Environment/profile mismatch
is a prelaunch refusal. Linux executable provenance and Windows/Linux PID
equivalence remain `not-established`; no release/ACK, graph, process-memory,
or live Skyrim Fixture A/B authorization follows from static evidence.

## Rationale and evidence boundary

The synthetic A/B capability in [ADR-0064](0064-selected-proton-mapped-image-identity.md)
is the prerequisite evidence, not a native-Windows or Win32 portability claim.
This milestone changes only the developer diagnostic contract and preserves
the prior exact path/current-file checks. No live run was performed for this
schema-3 integration; the existing private synthetic artifact predates later
hardening and remains bounded evidence only.

## Evidence

Implementation is in `src/LargeReferenceRuntimeCapture.cpp`,
`scripts/run-oracle-large-ref-merge-isolated.sh`, and the strict validators in
`tools/`. Static/source tests are in the large-reference test modules and the
synthetic PE contract tests. Upstream API and Wine implementation context is
pinned in `docs/SOURCES.md` to immutable source locations.
