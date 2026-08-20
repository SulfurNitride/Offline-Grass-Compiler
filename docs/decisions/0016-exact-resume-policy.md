# ADR-0016: Resume only exact canonical CGID leaves

- Status: Accepted
- Date: 2026-08-20

## Context

The offline generator already performs whole-run semantic, filename, namespace,
and exact-size preflight before using the validated atomic `CgidFile` publisher.
Users need a way to continue a partially completed output directory without
rewriting files that are already complete. A filename, file size, digest, or
successful decode alone is not the compiler's canonical identity contract, and
silently overwriting a mismatch would weaken the existing no-clobber policy.

## Decision

`--resume-identical` is an explicit generation-only policy and is mutually
exclusive with `--replace-existing`. After deterministic canonical assembly,
resume inventory requires every exact-spelling existing planned `.cgid` leaf to
be a regular non-symlink file whose bytes are exactly equal to the expected
canonical encoding. Comparison checks the known expected size first and reads in
fixed-size chunks, never allocating from an untrusted existing size. Any
mismatch, read failure, unsafe/case-conflicting leaf, or stale unplanned CGID
fails the complete preflight before output preparation or a write attempt.

Missing planned leaves are published through the existing
`CgidWriteMode::createNew` primitive. Resume never rewrites an existing file.
Every preflight-identical leaf is reassembled and compared again immediately
before it is counted as `reused-identical`; a changed, replaced, or disappeared
leaf fails that cell and blocks later publication. Progress and schema-1
counters distinguish actual attempted/published/failed writes from reused files
and bytes. The canonical corpus byte total remains separate from published and
reused byte subtotals.

## Consequences

- All-existing resume succeeds with zero write attempts and zero published files
  when every existing planned leaf is byte-identical.
- Mixed directories publish only missing planned leaves and retain existing
  bytes unchanged.
- Mismatches are never repaired automatically; there is no hash-only shortcut,
  stale cleanup, journal, rollback, or transaction claim.
- This is an offline safety policy and does not establish native Skyrim resume
  or cache-reuse behavior.
- ADR-0013's directory revalidation prevents ordinary accidental path misuse,
  but the portable path-based implementation is not hostile-race-proof. A
  future handle-based service boundary would be needed for that stronger claim.
