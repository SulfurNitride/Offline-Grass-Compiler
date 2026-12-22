# ADR-0046: Bounded native SetRotation quaternion-helper identity

- Status: Accepted
- Date: 2026-08-23

## Context

F-134 established the pinned Skyrim 1.6.1170 `hkpMotion::SetRotation`
vtable-to-implementation closure and identified a direct call from the exact
implementation range to RVA `0xA89B70`. The helper's loaded function boundary,
ABI, and arithmetic were still Unknown. A private byte window cannot establish
an auditable function boundary and is not suitable as public evidence.

## Decision

Schema 17 records the helper only when all gates pass:

- the verified final implementation range contains exactly one direct call to
  the expected helper target, at the expected call-site RVA `0xBE65FE`;
- Windows unwind metadata supplies the helper's executable function range;
- the range has complete, safe reachable Zydis control flow;
- external direct calls and tail jumps are followed only through an
  eight-member, cycle-, overflow-, and executable-region-checked closure; and
- public output contains only normalized RVAs, sizes, closure metadata, and
  SHA-256 digests, never raw runtime bytes.

The helper's identity/control-flow result is diagnostic evidence only. Do not
implement quaternion arithmetic, add a standalone provider, or wire collision,
CGID, or generator behavior until a separate controlled ABI experiment gives
decisive exact input/output evidence.

## Consequences

Three fresh isolated pine04 processes now confirm the unique helper range
`[0xA89B70,0xA89C07)` and one-member closure. The pine05 control fixture stays
ready without helper fields, so fixture gating remains fail-closed. The helper
ABI, register ownership, SIMD association, branch behavior, quaternion
normalization, matrix layout, and general arithmetic remain **Unknown**. The
smallest next experiment is a bounded helper ABI probe using multiple exact
quaternions and complete output-matrix bit capture.
