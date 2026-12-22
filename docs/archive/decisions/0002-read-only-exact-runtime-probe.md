# ADR-0002: Read-only, exact-runtime first probe

- Status: Accepted
- Date: 2026-08-16

## Context

The on-disk Skyrim `1.6.1170.0` image is unsuitable for direct analysis at the
resolved grass target, while loaded-process harvesting has already succeeded in
a separate local project. Installing an interception hook before verifying the
live instructions would make the first result depend on an unverified signature
and calling convention.

## Decision

The first `GrassOracle` release will only capture two bounded executable-code
windows on exact runtime `1.6.1170.0`. Runtime metadata will not claim Address
Library independence or compatibility with any other executable. Candidate-data
hooks are deferred until the captured code has been disassembled and its
instruction boundaries and data flow documented.

## Consequences

- The first runtime launch cannot generate grass or capture placements.
- Incorrect runtime/address combinations fail before reads are attempted.
- The probe requires the matching Address Library database at runtime because
  CommonLibSSE initializes it during `SKSE::Init`, even though the probe's own
  targets are fixed RVAs and its metadata admits only one executable.
- Supporting another executable requires a separately evidenced runtime profile.
