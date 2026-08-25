# ADR-0063: Versioned native reported-path/current-file attestation contract

## Status

Accepted for the 2026-08-24 static prerequisite milestone.

## Decision

Current large-reference admission, refusal, root-rendezvous, release-ACK, and
root-trigger records use schema 2. Schema 1 records remain historical private
artifacts and are not promoted by current validators or the runner.

Before native admission, the plugin must attest the current file at the path
reported for the process main module, not a basename and not process memory.
It obtains the complete `GetModuleFileNameW(GetModuleHandleW(nullptr))` path,
opens that exact path by bounded read handle, finalizes its DOS path, and
compares it with the runner's expected staged Windows path using ordinal
case-insensitive Windows semantics. Only a leading extended-length
drive-letter prefix is normalized. UNC/device, traversal, ambiguous, invalid,
or truncated forms refuse.

This is intentionally not a loaded-image binding. If the reported pathname is
replaced after process load, the handle can attest the replacement file at
attestation time; the relationship between that file and the already loaded
image's backing object or bytes is **Unknown**.

The held regular file must have a positive size within the 512 MiB cap and
match the runner's decimal overlay size. Windows CNG streams SHA-256 in
bounded 64 KiB reads and compares lowercase output with the runner's
independently derived/path-rechecked digest expectation. File volume/file-index
identity, size, and final path are rechecked after hashing. Native CNG/file
handles close on every path.

The runner passes the expected path and size only in the process environment;
they are never written to current logs or private JSON. Successful current
records expose only:

- `native_module_relation=main-module-reported-path-current-file-attested`;
- `main_module_size` within the fixed cap; and
- the existing independently expected lowercase `executable_sha256`.

Native failure emits the explicit `native-module-attestation-failed` refusal
and cannot enter root hold/release. Root-trigger identity carries the exact
relation and size through held rendezvous extraction, while
`executable_provenance=linux-image-provenance-not-established` and
`windows_linux_pid_equivalence=not-established` remain explicit.

## Rationale and boundary

This closes the reported-path current-file versus runner-expectation
prerequisite without claiming loaded-image backing identity, Linux
inode/file-map provenance, or Windows/Linux PID equivalence. A native API or
Wine behavior that cannot establish the exact contract refuses and is recorded
as Unknown for a future controlled experiment. The smallest next gate is a
Skyrim-free synthetic PE mapped-image/path-replacement experiment under the
selected Proton runtime, or documented loaded-image backing identity evidence;
static evidence does not authorize a Skyrim/Fixture A, release, ACK, graph
read, or Fixture B.

## Evidence

Repository implementation and tests: `src/LargeReferenceRuntimeCapture.cpp`,
`scripts/run-oracle-large-ref-merge-isolated.sh`,
`tools/large_ref_root_census.py`, and the focused large-reference test files.
Wine's upstream path conversion work is pinned in
`docs/SOURCES.md`; it is compatibility context only and does not establish
behavior of the selected Proton build.
