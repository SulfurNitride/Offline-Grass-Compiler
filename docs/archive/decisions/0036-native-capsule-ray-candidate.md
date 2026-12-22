# ADR-0036: Isolated native capsule-ray arithmetic candidate

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0035 established exact local capsule-ray inputs and outputs for two stock
capsules and three fixed rays, but the conventional analytic comparator missed
native fractions by as much as 274 ULP. A bounded private semantic audit of the
complete captured main routine and its reached local helpers identified the
instruction-level branch structure, scalar operation association, constants,
and normal normalization path. The observed normal path begins with the x86
`RSQRTSS` approximation and applies one Newton refinement.

That hardware approximation is not a CPU-independent arithmetic contract. The
six existing outcomes also do not cover tangency, parallel rays, degenerate
capsules, start-on-surface behavior, clipped fractions, or arbitrary geometry.

## Decision

Add the clean-room contract
`ae-1.6.1170-local-capsule-ray-x86-sse-candidate-v1` to the standalone core as
an isolated research candidate. It:

- transcribes the observed x86 SSE operation order and strict comparisons;
- rejects non-finite inputs, non-positive radii, invalid maximum fractions, and
  non-x86-64 hosts explicitly;
- preserves fraction-one/NaN/type sentinels on a ready miss;
- reports whether the hardware reciprocal-square-root path executed; and
- is tested against the exact binary32 input/output bits from both schema-9
  fixtures.

The candidate must not be connected to the collision catalog, normalized scene
provider, compile plan, or CGID generator. Exact agreement on the controlled
host is evidence about the transcription, not authorization for general native
equivalence.

## Consequences

- The earlier 274-ULP discrepancy is closed for all six existing comparisons
  on the controlled host.
- Normal output remains processor-sensitive until a CPU-independent `RSQRTSS`
  model or an explicitly supported processor contract is established.
- A broader project-owned local-ray corpus must distinguish boundary branches
  and verify arithmetic before any catalog promotion.
- Filters, transforms, world scale, body attachment, broadphase, hit ordering,
  scene membership, NGIO equivalence, and compiler collision use remain
  unsupported.
