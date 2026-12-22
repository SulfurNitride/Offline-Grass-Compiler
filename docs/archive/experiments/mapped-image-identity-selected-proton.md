# Experiment: synthetic mapped-image identity under selected Proton

## Scope and authorization

This experiment is a Skyrim-free diagnostic. It uses only two project-owned
PEs produced from `tests/mapped_image_identity_probe.cpp`, one compiled as A
and one as byte-distinct B. The runner never launches Skyrim, Gamescope, a
launcher, SKSE, or a mod-manager process; it does not read process memory or
GrassOracle graph/release/ACK state. Its result is not an offline compiler
input and is not a native-Windows contract.

## Deterministic procedure

1. Build A and B in isolated Windows Debug and Release validation trees with
   no more than four jobs. Independently hash and size both PEs.
2. Create a fresh `runtime/private/mapped-image-identity-*` root, fresh
   `compatdata/pfx`, and ignored `captures/private/mapped-image-identity-*`
   directory. Hash the exact selected Proton `proton`, `wineserver`, `wine64`,
   x86_64 Unix `ntdll.so`, and x86_64 Windows `ntdll.dll` inputs.
3. Launch only A through that Proton script. A opens and hashes its own file,
   creates a retained `CreateFileMappingW(..., SEC_IMAGE)` view, proves its
   module is `MEM_IMAGE`, and records non-empty `GetMappedFileNameW` path
   evidence. It then writes one bounded ready marker.
4. The host rechecks A/B hashes and performs one same-directory atomic rename:
   B becomes the original pathname, source B disappears, and destination inode
   changes. The host writes one bounded continue marker.
5. A opens/maps current-path B, hashes bounded A/B markers, dynamically
   resolves `NtAreMappedFilesTheSame`, and records exact return codes for
   module/A, module/B, and A/B. Any absent export or unexpected status is
   `unsupported-selected-proton`; it is never approximated.
6. The strict validator checks the complete artifact and sidecar. The tagged
   service is collected, zero tagged survivors are required, and only the
   fresh probe-owned runtime root is removed after final validation.

## Artifact contract

`MappedImageIdentity.json` is schema `ogc.mapped-image-identity`, version 1,
mode `0600`, and contains no raw paths, argv, environment, PIDs, process
memory, game/modlist data, or proprietary bytes. It binds a nonce, exact
runtime hashes, fixture hashes/sizes/markers, replacement source/destination
hash/inode observations, path-only module evidence, all three exact return
codes/classifications, and cleanup proof. The independent validator rejects
duplicate keys recursively, missing/extra fields, boolean-as-integer values,
wrong hashes/nonces/statuses/controls, malformed or partial output, raw path
fields, and namespace replacement.
The dedicated entry point is
`scripts/run-mapped-image-identity-isolated.sh`; its implementation is
`tools/run_mapped_image_identity.py`.

## Evidence status

**Confirmed:** the one authorized run at
`captures/private/mapped-image-identity-20260825T010535Z-1857376-763897`
returned `confirmed-selected-proton`: module/A was `0x00000000`/`same`, while
module/B and A/B were `0xc00000d4`/`different`. The artifact SHA-256 is
`fcdfb7c595d00d61d7c7567097f4ab7c1c6e62553228589d80e8d0ce071e5582`; the
artifact and sidecar are private and ignored. The selected runtime and PE
hashes are pinned in `docs/build-report.md`.

The first post-run validator exposed and refused a runner bookkeeping mistake:
the B source inode is expected to equal the B destination inode after an
atomic rename. The destination A-before/B-after inode transition was then
revalidated against the same captured artifact; the live experiment was not
retried.

The final static runner then added child-result nonce binding and direct
inner-service cgroup identity checks. Debug and Release PE targets rebuilt
after that change; the captured result remains bound to the pre-repair Release
hashes and was not replayed. Any earlier preflight wording is historical; the
repaired runner does not inspect global raw argv.

The strict pair validator, outer canonical-input rejection, no-global-process-
argv policy, observation-size cross-binding, CNG property checks, transactional
image-open cleanup, and deletion-publication ordering were repaired after the
run. The artifact therefore predates post-run hardening: its exact mapping
observations and hashes remain the bounded result, but the final-run evidence
does not receive a retroactive containment claim. No Proton rerun is authorized
by these repairs.

**Inference:** this exact Wine/Proton runtime compares these image mappings by
its backing mapping identity, including identity retained across pathname
replacement. That inference is bounded to the selected runtime and controls.

**Unknown:** native Windows behavior, documented portability, full content
equality, Windows file-object IDs, Linux inode/file-map provenance,
Windows/Linux PID equivalence, other filesystems, and other Wine/Proton builds.
No later Skyrim or schema-2 integration is authorized by this result.
