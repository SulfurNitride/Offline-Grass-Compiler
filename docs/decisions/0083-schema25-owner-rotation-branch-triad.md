# ADR-0083: Schema-25 owner-rotation branch-triad prerequisite

Date: 2026-08-26

## Status

Accepted as an offline diagnostic contract. The native source chain is now
implemented and remains runtime-diagnostic only; native/runtime evidence and
production integration remain pending/refused.

## Decision

Use a separately versioned schema-25 contract for three strict
trace-nonpositive largest-diagonal branches. Each branch receives exactly one
public matrix selected by an independent integer/Fraction binary32 search; the
future evidence order is three repetitions for `m00`, three for `m11`, three
for `m22`, and one stock pine05 control last. Each experimental record must
carry its exact branch marker and matrix identity.

The selector's closed family includes reciprocal-largest-diagonal,
inverse-scale-largest-diagonal, standard divide, final-only, transposed,
global-negation, and reassociated-term candidates. The schema-24 certificate
result is reused as authenticated evidence that reciprocal and inverse-scale
are one output class within its explicit finite-normal domain.

## Evidence boundary

**Confirmed:** the selector produced a deterministic triad from public words
only. The matrices are finite, distinct, scale-one/orthogonal/determinant-one
under the reviewed binary32 gates, strict for their assigned branch, and
non-positive trace. Selector result digest:
`a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b`.

**Confirmed (offline implementation):** `src/CollisionProbe.{cpp, h}` and
`src/CollisionProbeContract.cpp` emit and validate a separate schema-25 native
envelope. `tools/summarize_collision_capture_schema25.py` and
`tools/validate_collision_capture.py` provide held, exact role/marker/matrix
validation without reinterpreting historical records. The isolated runner has
one mutually exclusive branch-triad mode, and
`tools/patch_controlled_branch_triad_rotation.py` creates only authenticated
ignored private derivatives from the retained base source. Focused C++/Python
and shell checks pass; no runtime was launched in the implementation pass.

**Unknown/refused:** native branch behavior, repeated quaternion/motion
agreement, native matrix conversion/operation order, ownership/composition,
provider, collision, CGID, and production equivalence remain unproven. The
runtime protocol is authorized only after the separate build, staging,
selected-Proton, process-ownership, and cleanup gates pass.

## Pinned artifacts

See [SOURCES](../SOURCES.md) for exact source/spec/test hashes and line pins;
the role and matrix identities are in
`tools/schema25_owner_rotation_branch_contract_spec.json`.
