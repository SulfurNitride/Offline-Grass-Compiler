# ADR-0009: Keep primary surface composition owning-LAND scoped

- Status: Accepted
- Date: 2026-08-17

## Context

The grass caller's owning-LAND flags-5 path is exact, including triangle
height, selected VNML for both normals, VCLR, missing-VCLR white, and inclusive
maximum borders. Cross-cell flags-5 normal selection is also exact when the
neighbor decoded LAND is supplied, but record lookup and broader surface
fallback orchestration are separate concerns.

## Decision

Provide a pure structured primary-surface helper over one decoded LAND record.
Return explicit statuses for nonfinite/out-of-owning positions and missing VHGT
or VNML. Do not clamp or reuse the owning LAND beyond its extent.

Provide cross-cell flags-5 normal resolution as a separate owning-first helper
over explicit decoded cell views. It preserves the owning inclusive maximum,
then applies the confirmed 4096-unit floor selection. Missing neighbor LAND is
an explicit failure.

## Consequences

- Confirmed in-cell grass composition is available to later CLI placement code.
- Exact `cell minimum + 4096` samples remain assigned to the owning record.
- The normal resolver can cross cells without approximating height/color or
  hiding missing plugin data.
- Later compile orchestration remains responsible for supplying decoded neighbor
  records and reporting unsupported non-flags-5 consumers.
