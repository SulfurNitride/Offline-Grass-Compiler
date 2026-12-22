# ADR-0011: Preserve logical placement before shape-backed CGID assembly

- Status: Accepted
- Date: 2026-08-17

## Context

The primary LAND candidate path is exact, but final type identity depends on
the winning grass NIF. Stock Skyrim appends one complete parameter result only
while the type's quadrant staging remains below 256 KiB; an overflow silently
drops the whole result. NGIO instead permits duplicate shape-backed types once
the matching shape has accumulated 128 KiB. Applying either rule before asset
resolution would lose data or invent type identity.

## Decision

`CompileBaseLandCell` returns first-encounter GRAS metadata and one ordered
logical batch for every selected parameter call, including empty batches. It
does not aggregate permanently by FormKey, drop stock-overflow batches, claim
that decoded GRAS metadata is a loaded shape, or emit final CGID types.

After the winning asset is resolved, the separate logical assembler reproduces
NGIO's duplicate-shape threshold, computes mesh-derived group capacity, creates
exact patch bounds, requires an explicit deterministic triangle-total policy,
and measures the finished CGID. Publication then uses validated atomic delivery.

## Consequences

- A successful placement result never hides accepted grass.
- Parameter boundaries and RNG consumption remain available for exact NGIO
  splitting.
- Logical payload bytes are exact, while total file bytes remain unknown until
  mesh-backed assembly.
- Dense cells may require more intermediate memory; explicit work limits fail
  visibly instead of changing output.
