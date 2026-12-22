# Experiment: synthetic root-trigger identity binding (historical schema-1 boundary)

The schema-1 artifact described here is historical. The former schema-2 native
relation is also historical; current records use the schema-3 selected-Proton
relation/profile/status in [ADR-0065](../decisions/0065-selected-proton-mapped-image-schema3-contract.md)
and the Linux provenance labels documented in
`large-reference-native-module-attestation.md`.
That native relation attests only the current file at the reported Windows
main-module path; loaded-image backing identity/content remains **Unknown**.

## Scope

This static experiment tests the smallest diagnostic slice that can identify
the held-cgroup member whose stable readable maps contain the native
`largeRefData` root after the strict cmdline parser encounters an empty
argument. It never normalizes or accepts empty argv fields, reads process
memory, launches Skyrim/Proton/Wine/Gamescope, creates release/ACK files, or
authorizes Fixture A/B.

## Synthetic procedure

Construct a descriptor-attested cgroup/proc fixture with one root-mapping
candidate and noncandidates. Make the candidate cmdline contain a bounded
empty element. Run the census and require `RootTriggerIdentity.json` to bind
the candidate's canonical ordinal/PID/starttime/UID, event hashes, and exact
cgroup identity. Require two byte-identical maps reads containing the full
`0x90` root range, complete member identity revalidation, strict relation
enums, a private SHA-256 sidecar, and no `RootRendezvous.json`, release, or
ACK. Validate the same artifact and the historical shape artifact together
through a held prefix log descriptor; the pair validator must hold and
final-recheck all four files.

Mutate the trigger ordinal/identity, maps bytes, any member UID/starttime,
cgroup membership, cmdline framing, comm/cwd/environment, native relation,
artifact/sidecar mode or namespace, and output timing. Every malformed,
partial, raced, missing, or overclaimed input must fail closed.

## Evidence status

**Confirmed:** synthetic tests identify the unique root trigger and reject
wrong/duplicate bindings, mapping and identity races, malformed metadata,
descriptor/sidecar replacement, partial output, sensitive raw fields, and
native/module provenance overclaims. Pair cross-binding rejects mismatched
member identities, trigger ordinals, cmdline lengths, empty indices, argv0
relations, and shared event/cgroup fields. Empty argv elements remain refused;
the artifact records only their structural positions and classification. The
`expected-fields` environment enum means all allowlisted nonce/case/worldspace/
hash/release values matched; it is not a claim that unrelated environment keys
were absent.

**Inference:** the record is a stronger diagnostic identity than the prior
all-member shape artifact, but it is still not executable provenance or native
module authentication. The historical schema-1 proposal to run the current
runner after both validators passed remains a recorded proposal only; this
checkpoint does not authorize that run, release, ACK, or Fixture B. The former
wording naming the synthetic PE experiment as the next decisive gate is
superseded by the completed, separately bounded result in
[ADR-0064](../decisions/0064-selected-proton-mapped-image-identity.md) and
[F-174](../../FINDINGS.md#f-174---confirmed-selected-proton-mapped-image-identity-diagnostic).
