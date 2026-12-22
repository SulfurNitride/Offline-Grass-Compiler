# ADR-0037: Distinguishing local capsule-ray corpus

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0036 isolated an x86 SSE arithmetic candidate that matched the schema-9
three-ray corpus, but that corpus covered only one body hit, one miss, and one
cap-B hit per fixture. It did not exercise the opposite cap, an inside start,
an oblique body ray, a fixture-dependent near-axis body/cap boundary, an output
fraction below the first hit, or a shortened segment.

Promoting the candidate from six observations directly into collision catalog
or generation behavior would conceal those missing cases and its unresolved
processor dependence.

## Decision

Schema 10 retains the exact schema-9 shape, ABI, code-range, sentinel, key,
unattached-body, and post-call mutation gates while expanding the fixed project-
owned corpus from three to nine rays. It also records the initial output
fraction for every call. Ready validation requires the designed hit/miss class,
strict fraction bound, finite hit normals, unchanged miss normal/fraction/key
sentinels, and the fixture-dependent near-axis result to be either cap A or the
body.

Three fresh processes per each of the two existing stock fixtures are required.
The exact returned bits are added to the standalone candidate regression only
after within-fixture agreement. The candidate remains disconnected from every
compiler collision and CGID path.

## Consequences

- The controlled corpus expands from six to eighteen exact native/candidate
  comparisons.
- The near-axis ray distinguishes the fixtures: pine05 selects the body while
  pine04 selects cap A.
- A clipped ray confirms a miss preserves an initial fraction of `0.25f` for
  these fixtures; this is not a general maximum-fraction proof.
- Exact candidate agreement is still host-scoped because normal calculation
  uses the approximate x86 `RSQRTSS` operation.
- True tangent, parallel-threshold, zero-length/degenerate, arbitrary-capsule,
  filter, transform, attachment, broadphase, ordering, world-scene, and NGIO
  behavior remain unsupported.
