# ADR-0090: Offline LAND texture-selection experiment contract

Date: 2026-08-28

Status: Accepted for offline evidence planning; native execution not
authorized by this decision

## Decision

Define LAND texture-selection evidence with one bounded, deterministic,
project-authored structured manifest and a strict normalized observation
envelope. The manifest uses synthetic LTEX labels K0/K1/K2, explicit case
metadata, exact decimal-string query positions, and the source-requested
center-only or ordered five-point cross. It contains no Bethesda masters, game
assets, runtime FormIDs, or generated plugin bytes. The analyzer requires
three complete stable repetitions and emits only bounded aggregate
classifications or ambiguity.

No compiler LAND sampler, provider/config admission, runtime emitter, launch
path, native execution, or publication is part of this milestone. Any future
native observation must be separately authorized, privately map runtime IDs to
the synthetic labels, and pass this held contract before analysis.

## Evidence and boundary

**Confirmed upstream:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
[`src/RaycastHelper.cpp:521-597`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/RaycastHelper.cpp)
establishes center-only versus ordered five-point request behavior, null
skipping, and exact runtime-ID membership. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` supplies only declaration and
relocation context; LAND layout does not establish selection semantics.

**Confirmed project:** the manifest payload hash is
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180` and the
held analyzer refuses malformed, reordered, incomplete, duplicated,
nonstable, oversized, or privacy-unsafe normalized observations.

**Unknown:** coordinate/quadrant/interpolation/tie, alpha-grid ownership,
duplicate record/VTXT, null/base, neighboring CELL behavior, runtime mapping,
and all native/compiler/publication equivalence.
