# ADR-0054: Admission-only WRLD runtime proof

Date: 2026-08-24

## Status

Accepted for development version 0.3.65/schema 20. This milestone proves
only validated `kDataLoaded` target/load-order admission. It does not read,
iterate, merge, attach, or summarize live `BGSLargeRefData` maps.

## Decision

The `large-ref-merge` mode emits a separate
`large-ref-merge-admission` JSON event only after exact runtime, hash, target,
loaded-plugin, and fixture-cell checks pass. The event is `status=blocked` with
`reason=map-stability-unproven` and contains no map arrays or map content.
Stock admission requires exactly Skyrim.esm and Update.esm at indices 0 and 1.
It also requires zero loaded light mods and compares bounded, NUL-terminated
TESFile names before any WRLD lookup. The runner's `target_input_sha256`
identifies the attested Skyrim.esm or fixture manifest input; it is not a DLL
identity.
Fixture A/B admission requires the exact five-plugin order, derives the
master-slot WRLD runtime ID `02000800`, and validates the three sibling-created
exterior CELL IDs, XCLC coordinates, and worldspace provenance through
readability-checked CommonLib objects.

The runner polls for exactly one validated admission event while the launcher
is still active. Once found, it finalizes through the existing exact-prefix
pidfd cleanup path; it never waits for Skyrim to exit naturally. Stock is the
only permitted first smoke. Fixture A and reversed-order B are attempted only
after stock admission and cleanup succeed. Any missing, duplicate, malformed,
or mismatched event preserves private diagnostics and stops the sequence.

The approved effective stock smoke returned status 1 and was inconclusive
launch/plugin-start evidence: its preserved capture had no admission event
(`admission.jsonl`/`Summary.json`/`GrassOracle.log`), while the preserved root
had an empty `skse64.log` and `skse64_loader.log` only through `launching`.
Exact-prefix cleanup refused ambiguous process metadata, so the root and
capture remain preserved. A prior error-propagation defect had invoked the
non-executable validator and reported `Permission denied`, obscuring the
primary no-event result. The runner now uses `python3`, propagates
extraction/validation failure, rejects legacy ready/map events, and securely
preserves raw logs through held descriptors. No fixture A/B run or second
runtime launch was made; unrelated user Faugus/Proton processes were left
untouched.

The poll keeps `admission.jsonl` open while invoking the validator with
`--admission-fd`; it never validates by reopening the mutable pathname. It
re-attests the entry's device/inode before and after exclusive summary
creation. Unlink/replace attempts are rejected without summary output.

## Evidence boundary

**Confirmed:** CommonLib-SSE-NG's pinned `TESDataHandler` APIs expose loaded
plugin count/index/name lookup, and its pinned `TESWorldSpace`/`TESObjectCELL`
declarations expose the WRLD/CELL runtime identity fields used by the narrow
admission check. The implementation is in
`src/LargeReferenceRuntimeCapture.cpp:1-583`; schema validation is in
`tools/validate_large_ref_admission.py:1-341`; runner polling and bounded raw
diagnostic preservation are in
`scripts/run-oracle-large-ref-merge-isolated.sh:1-525`.

**Unknown:** whether the generated minimal fixture is accepted by Skyrim's
engine, any live map node/value layout or synchronization guarantee, merge or
duplicate policy, CELL attachment behavior, collision membership, and Havok
order. The stock attempt did not establish kDataLoaded admission; its private
root/capture were preserved for diagnosis. The event is admission evidence only and never clears
`largeReferenceMergeUnknown`.
