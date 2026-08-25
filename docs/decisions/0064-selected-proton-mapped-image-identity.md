# ADR-0064: Selected-Proton synthetic mapped-image identity diagnostic

## Status

Accepted for the 2026-08-24 bounded synthetic capability milestone.

## Decision

Keep the standalone compiler independent of Wine, Proton, Skyrim, and runtime
process access. Add a private, diagnostic-only synthetic PE experiment whose
only runtime capability claim is `confirmed-selected-proton` for the exact
hash-attested Proton inputs used by one run. The probe must dynamically resolve
the undocumented `NtAreMappedFilesTheSame` export and record exact return
statuses; absent/different semantics are explicit `unsupported-selected-proton`
and never approximated.

The A child retains an original `SEC_IMAGE` mapping before the host performs a
same-directory A-to-B pathname replacement. Required controls are module/A
positive equality and module/B plus A/B negative inequality, with independent
current-path B hash/marker and path-only `MEM_IMAGE`/mapped-filename evidence.
The private schema-1 artifact and validator are diagnostic-only and cannot
alter schema 2, native relation enums, admission, release/ACK, graph access,
or any Skyrim runner.

## Rationale and boundary

The existing reported-path/current-file relation cannot bind an already loaded
image after replacement. Wine's implementation compares mapping file identity
through its server mapping layer, but that is not documented Win32 behavior.
This experiment measures the selected runtime without importing a Wine-specific
approximation into the compiler. A future Proton-scoped integration requires a
separate authorization and must retain exact runtime/source attestation.

## Evidence

The project-owned source is `tests/mapped_image_identity_probe.cpp`; runner and
validator are `tools/run_mapped_image_identity.py` and
`tools/validate_mapped_image_identity.py`. Primary upstream context is pinned
in `docs/SOURCES.md` to Wine commit
`111e5197390aa008789b002222024229fa2b82cf`; it establishes implementation
context only, not native portability or selected-build equivalence.
