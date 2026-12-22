# Experiment: one-shot loaded-code attestation (F-284)

Date: 2026-08-31

## Question

Does the actual loaded main-module span corresponding to Address Library ID
13348 (`RVA 0x1A0450`, 349 bytes) match the authenticated on-disk interval?

## Contract

One role (`loaded-code-01`), repetition `1`, runtime `1.6.1170.0`, adjacent
ID 13349 at `0x1A05C0`, and disk interval SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`. The
native output is schema 8 and contains only contract identities, target
metadata, observed digest (when safe), region classification, result, and a
closed failure. It does not contain bytes, operands, base addresses, paths,
or selector observations.

## Process-free validation

**Confirmed:** `tools/normalize_loaded_code_attestation_v8.py` requires complete
ASCII LF/CRLF spdlog records, exact active/admitted lines, one schema-8 JSON
terminal, and rejects JSON-only, schema-7, duplicate, reordered, malformed,
and foreign namespace records. Native gate tests cover PE range and page
state; runner tests cover preflight, fresh role-bound roots, canonical shared
lock contention, descriptor-rooted fake child paths, no retry, and suppression
of native publication for fake records. Each fake mode is exercised through
the complete runner, and every regular capture artifact is submitted to both
production validation and publication; all refuse and no native terminal or
envelope is created. Fake records use a separate schema-1 namespace,
`native_execution=false`, and are not passed to the production contract
validator. The launch command is printed but not executed.

The native terminal uses a stable nonrecursive artifact-contract digest. The
future runner authenticates the rebuilt plugin file separately and adds that
exact digest only to the envelope. The private overlay keeps the loader beside
`SkyrimSE.exe`, stages `versionlib-1-6-1170-0.bin` in the SKSE plugin
directory, and copies the established private SKSE log into the held capture
descriptor. The uninvoked draft child uses a new process group, but that is
not an accepted Proton ownership boundary because wineserver descendants may
reparent. Schema 8 must first reuse the reviewed cgroup plus dedicated-prefix
scanner/cleanup sequence used by the LAND runners. These checks remain
process-free; loader compatibility is **Unknown**.

The native page checks also require `MEM_IMAGE` allocation ownership by the
main module. Before root creation, a future launch must supply the canonical
stock-image and plugin digests; normalizer/writer helper output is routed to
unlinked owner-only files with a bounded timeout/cap. This confirms the
process-free admission boundary only and does not attest loader compatibility.

The draft real command would require the shell entry point with `--launch`,
`--review-approved`, the exact review token, fresh role-bound capture/runtime
roots, and authenticated hashes for the project DLL, stock game executable,
Proton, and Gamescope. It is currently refused before root creation. The
draft layout (loader beside `SkyrimSE.exe`, private Address Library and Steam
clients, and private SKSE-log collection) is design-only; compatibility and
dependency sufficiency remain **Unknown**. No ESP or Plugins.txt activation is
used because this mode is an SKSE-DLL-only probe.

## Expected interpretation

**Confirmed:** preflight, command printing, fake lifecycle tests, and native
memory-gate tests are process-free. The nominal `--launch` action remains
closed. **Unknown:** live module bytes and whether a digest match says anything
about the loaded code's provenance beyond the bounded span. Either result is
correspondence evidence only; it does not prove LAND selection, weighting,
interpolation, ties, or texture semantics. No run-03 or blind repetition is
justified.
