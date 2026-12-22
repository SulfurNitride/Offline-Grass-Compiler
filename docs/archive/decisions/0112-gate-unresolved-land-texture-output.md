# ADR-0112: Gate CGIDs with unresolved LAND texture links

- Status: Accepted pending native texture resolution evidence
- Date: 2026-09-12

## Context

The full stock planner reports 101 unresolved effective LAND texture slots
in 37 CWTestHold jobs. A production-core audit identifies the same missing
LTEX FormKey, `skyrim.esm:000844`, for all 101 slots and finds no winning
record for it in either stock load order. The project produces zero grass
types in those cells, but no native loaded-texture fallback or grass-type
selection has been observed. The
[bounded experiment](../experiments/cwtesthold-missing-ltex-000844.md) pins
the source and output evidence. The existing
[empty-CGID experiment](../experiments/cgid-empty-cell-publication.md)
addresses file versus omission after zero types are known; it does not
establish that missing LTEX means zero native types.

## Decision

During all-or-nothing generation preflight, any job with an unresolved
effective LTEX layer refuses publication by default. The caller may opt
into the current project interpretation with
`--allow-unverified-missing-ltex`, which records that policy in NDJSON and
retains the prior project bytes for controlled comparison. Each cell event
also lists the distinct unresolved LTEX FormKeys alongside its layer-slot
count, so callers can identify the unsupported source input. The opt-in does
not claim native texture resolution or CGID parity. Missing winning WRLD
DATA still refuses regardless of this flag. NoGrass and zero-type document
policies remain separate. A duplicate destination still refuses regardless
of any policy opt-in.

## Consequences

With only the unverified-empty-CGID opt-in, the two-master stock generation
preflight refuses 37 missing-LTEX jobs and eight distinct NoGrass jobs. All
three explicit unverified-policy opt-ins permit exact revalidation of the
existing 15,648-file two-master project corpus. Five-master generation
continues to refuse two duplicate destinations even with all three opt-ins.
To replace this gate, observe the target LAND's loaded LTEX pointer or
fallback and native grass-type/writer outcome under a pinned runtime.
