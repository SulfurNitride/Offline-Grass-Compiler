# Experiment: bounded cmdline-shape refusal diagnosis

## Scope

This experiment diagnoses the existing strict empty-argument refusal observed
by the held-cgroup large-reference census. It does not relax parsing, read
process memory, infer executable provenance, accept a root rendezvous, release
the native hold, or run Fixture B.

## Synthetic procedure

Construct a descriptor-attested cgroup/proc fixture with multiple canonical
members. Give one candidate a NUL-framed command line containing an empty index
at position 0, interior, or trailing; include members with no empty argument,
host and `Z:` staged argv0 spellings, and an unavailable argv0. Run the current
census under a short injected deadline. Validate the resulting
`RootCmdlineShapeRefusal.json` and SHA-256 sidecar, and assert no release or ACK
file exists. Change one of the member's UID/starttime, cgroup membership,
framing, text encoding, size, or output namespace and require a hard refusal.
Inject deadline, partial-write, and replacement races as well; any resulting
artifact or sidecar is retained only as failed diagnostic residue, and the
external validator must reject it. Replacement bytes must remain untouched.

## Evidence status

**Confirmed:** the synthetic test suite exercises the schema, structural
relations, strict duplicate-key rejection, bounded proc reads, identity and
membership revalidation, private exclusive output, descriptor-relative
validator namespace binding, deadline/partial-write/replacement failure
retention, and the non-release invariant. Failed writes are fail-closed rather
than atomically rolled back: incomplete outputs cannot pass the validator.

**Historical pre-live question (resolved below):** whether the authorized
Fixture A diagnostic would collect the complete member inventory before helper
races or deadline expiry. It collected and validated 18 members; the result
remains private and was not retried. Fixture B is not part of this experiment.

## Live result

**Confirmed:** the single authorized Fixture A run collected 18 members and
published a mode-`0600` 9,848-byte artifact with SHA-256
`9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`. Eleven
canonical ordinals (5, 7-16) carried empty-index sets, each a contiguous
suffix; seven had none. All argv0 relations were `other`, with none
`exact-staged-path`. The current census refusal and runner status 3
were preserved, with no RootRendezvous acceptance, release, ACK, retry, or B.

**Unknown:** whether these live member shapes are expected launcher framing or
an artifact of helper churn. They cannot be promoted to ownership or merge
semantics.
