# ADR-0061: Diagnostic-only cmdline-shape refusal artifact

## Status

Accepted for the 2026-08-24 static milestone. The artifact is private,
ignored, diagnostic-only, and non-promoting.

## Decision

Keep the existing strict `/proc/<pid>/cmdline` parser refusal for empty
arguments. When (and only when) that parser reaches an empty-element refusal,
collect a separate `RootCmdlineShapeRefusal.json` through the held capture
descriptor. Bind it to the current rendezvous nonce/case/worldspace/input
hashes and held cgroup device/inode. Include the complete canonical member
inventory, each member's ordinal/private PID-starttime-UID identity, bounded
total cmdline byte length, argument count, sorted empty indices, and one
`argv0_relation` enum (`exact-staged-path`, `other`, `unavailable`).

The collector must read all members under one monotonic deadline and revalidate
UID/starttime and exact held-cgroup membership around collection. Any malformed,
oversized, unterminated, invalid-text, disappearing, identity-raced, or
membership-raced input refuses. A write/deadline/readback failure may leave the
newly exclusive artifact or sidecar incomplete; the external validator requires
both complete bytes and exact descriptor-attested identities, so such output is
never promoted. The successful artifact is regular mode `0600`, fsynced, read
back, reopened, re-stat'ed, and sidecar hashed. No argv bytes/text,
per-argument lengths, hashes, environment, comm/cwd, paths, release, ACK, or
RootRendezvous acceptance may be emitted. The writer performs no pathname
rollback because a stat-then-unlink sequence cannot atomically bind an inode.

## Consequences

The runner preserves the ordinary census refusal status and accepts no release
or acknowledgement on this path. A valid artifact lets a reviewer identify
structural offender positions without treating them as launch provenance. A
missing, incomplete, or invalid artifact is a hard runner failure. One
controlled Fixture A diagnostic tested the boundary and is recorded below; no
further blind live retry or Fixture B run is authorized.

## Evidence

Project-authored implementation and synthetic evidence:
`tools/large_ref_root_census.py`,
`tools/validate_large_ref_cmdline_shape_refusal.py`,
`scripts/run-oracle-large-ref-merge-isolated.sh`, and
`tests/test_large_ref_cmdline_shape_refusal.py`.

No upstream source establishes this diagnostic schema or promotes its facts to
engine behavior.

## Live checkpoint

**Confirmed:** one authorized direct-child Fixture A run produced and strictly
validated the artifact at
`captures/private/evidence-cmdline-shape-a-20260824T230000Z/RootCmdlineShapeRefusal.json`
(mode `0600`, SHA-256
`9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`). It
contained 18 canonical members, 11 with empty positions and seven without;
each observed empty-index set was a contiguous suffix, and all argv0 relations
were `other` (none `exact-staged-path`). No release/ACK artifact or acceptance
was created, and Fixture B was not run. This remains diagnostic evidence only.
