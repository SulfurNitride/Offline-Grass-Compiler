# ADR-0035: Exact local capsule-ray capture boundary

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0034 closed a bounded capsule AABB arithmetic family but could not
authorize ray construction because the pinned CommonLibSSE-NG dependency only
forward-declared the ray input. A later official commit defines that layout.
Separately, an ordinary C++ call through the pinned `bool` declaration returned
an invalid value and left sentinel output unchanged, demonstrating that the
native ABI could not be assumed from the wrapper.

## Decision

Schema 9 may call only slot 8 of an exact identity-gated, unattached
`hkpCapsuleShape` after all of these gates pass:

- the complete input and output layouts are pinned to upstream commits;
- the target lies in an audited executable module range and the complete
  function range metadata/digest is captured without retaining raw code;
- the call uses the observed Skyrim ABI with a one-byte hidden result buffer;
- input filter information is zero and the collection filter is null;
- output is initialized to explicit fraction/normal/key sentinels;
- the result byte is exactly zero or one; and
- shape/body identity and capsule fields are unchanged afterward.

Only the three fixed project-owned local rays and their exact returned fields
are evidence. The independent conventional analytic comparator is labelled
`project_analytic_v1` and cannot be compiler behavior while its fractions
differ from native output.

## Consequences

- Two distinct capsule fixtures and three fresh processes per fixture are
  required before reporting repeat output.
- Exact local hit/miss/type/fraction/normal/sentinel evidence is separated from
  any offline arithmetic claim.
- The boundary does not authorize transforms, world scale, nonzero filters,
  attachment, broadphase, scene membership, multiple-hit ordering, or NGIO
  equivalence.
- Raw runtime code, proprietary assets, and private captures remain untracked.
