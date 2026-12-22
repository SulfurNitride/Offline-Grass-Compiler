# ADR-0038: Bounded translated-capsule placement candidate

- Status: Superseded by ADR-0039
- Date: 2026-08-23

## Context

This decision records the initial interpretation of schema-11 evidence. The
later schema-3 serialized-rigid catalog disambiguation showed that the native
motion translation was already present verbatim in the rigid-body record.
ADR-0039 therefore supersedes the source choice below; owner translation times
world scale is retained only as historical correlated evidence.

ADR-0037 expanded exact local capsule-ray coverage but both pine fixtures had
zero owner translation. The two-master catalog's translated aspen candidate
lost its collision owner during `BSModelDB::Demand`, leaving native placement
unobserved. A five-master stock/DLC census found six capsule assets with
nonzero owner translation and selected a DLC1 fallen branch whose owner
survives Demand.

One schema-10 preflight reached the full capsule record but correctly failed
its pine-only ray contract. Treating arbitrary capsule result classes as valid
would have weakened the oracle boundary.

## Decision

Schema 11 assigns exact fixed result contracts to three canonical fixture
paths: pine04, pine05, and the translated DLC1 branch. Unknown capsule paths,
path/result mismatches, malformed outputs, and changed sentinels fail closed.
Three fresh processes are required before translated results enter the exact
standalone regression corpus.

Add the isolated standalone contract
`ae-1.6.1170-capsule-identity-owner-placement-candidate-v1`. It accepts only
finite positive capsule/world-scale inputs, exact identity owner rotation, and
exact unit owner scale. Within that observed domain it preserves serialized
capsule-local fields and multiplies each owner-world translation component by
the Havok world scale in binary32. Every unobserved owner rotation or scale is
an explicit unsupported status.

Neither placement nor ray candidate is connected to the asset catalog, scene
provider, compile plan, or CGID generator.

## Consequences

- The controlled exact local-ray corpus grows from 18 to 27 comparisons.
- Nonzero owner translation and its Havok unit scaling are closed for one
  identity-rotation/unit-scale stock-DLC fixture.
- The schema no longer accepts the pine04/pine05 near-axis class variation
  without binding it to the corresponding named fixture.
- Rotated/scaled owners, parent/reference composition, body attachment,
  filters/materials, broadphase, ordering, world membership, CPU-independent
  normal arithmetic, and NGIO-equivalent collision remain unsupported.
