# ADR-0062: Stable root-trigger identity diagnostic

## Status

Accepted for the 2026-08-24 static milestone. Diagnostic-only, private, and
non-promoting.

## Decision

Keep the schema-1 strict cmdline parser and historical
`RootCmdlineShapeRefusal.json` unchanged. When its empty-argument refusal comes
from the member whose first maps read contains the complete native root range,
write a separate versioned `RootTriggerIdentity.json` only after:

1. an exact canonical held-cgroup member snapshot;
2. trigger and all-member UID/starttime revalidation;
3. two byte-identical maps reads proving one readable mapping contains the full
   `0x90` root range; and
4. final member/cgroup revalidation after bounded metadata reads.

The artifact includes only event/cgroup identities, the trigger's private
ordinal/PID/starttime/UID, bounded mapping identity, structural cmdline
positions/enums, relation enums for comm/cwd/nonce-bound environment, and
explicit `ancestry=not-observed`, `native_module_relation=not-established`,
and `executable_provenance=not-established` labels. It contains no raw argv,
environment, path, process memory, or module hash. The external validator
attests both this artifact and the historical cmdline-shape artifact plus both
sidecars as one held descriptor-relative pair. It cross-binds their complete
canonical member identities and trigger cmdline structure, then final-rechecks
each primary and sidecar by private mode and exact device/inode/size. In runner
mode it independently attests the root address against the held rendezvous log
descriptor.

The environment relation enum `expected-fields` means every allowlisted
nonce/case/worldspace/hash/release field matched. Unrelated environment keys
are not serialized and are not silently treated as an exact full-environment
match.

## Consequences

The trigger member can be named deterministically under synthetic held-cgroup
fixtures without normalizing empty arguments. Any map, identity, metadata,
cgroup, artifact, sidecar, or deadline race fails closed and may leave only
validator-rejected private residue. The pair validator is required before the
runner retains status 3; no release, ACK, root acceptance, or graph
read follows. The design does not prove that the loaded native module is the
independently staged executable, so it does not promote executable provenance
or authorize a live A/B run.

## Evidence

Repository-authored implementation and tests:
`tools/large_ref_root_census.py`,
`tools/validate_large_ref_root_trigger_identity.py`,
`scripts/run-oracle-large-ref-merge-isolated.sh`, and
`tests/test_large_ref_cmdline_shape_refusal.py`.

No upstream commit establishes this diagnostic contract. Native module
attestation remains an explicit accuracy/provenance blocker.
