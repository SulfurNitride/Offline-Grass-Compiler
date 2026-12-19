# ADR 0126: a tolerant collision scene for Match NGIO, scored per check

Date: 2026-12-19. Status: accepted.

## Context

The existing collision stack (F-176…F-262, ADR-0015 and later) is fail-closed.
It admits a reference only when every link from record to shape is proven,
which on Frostbound left 3,109 of 331,780 references (about 1%). Match NGIO
needs NGIO's decision for every check. NGIO itself is not exact either: two
identical runs agree on only 68.8% of leaves (E-ngio-raycast-reference).

## Decision

- Match NGIO uses a separate, tolerant scene (`NgioCollisionWorld`). It places
  every exterior reference whose base has a model, by position, rotation
  (`SetEulerAnglesXYZ` applied as `M * p`) and scale, at its authored enable
  state. It uses every Havok shape that decodes: boxes, spheres, capsules,
  cylinders (24-point hull), convex vertices, list/transform/MOPP wrappers,
  compressed meshes and packed tri-strips, with each shape's convex radius.
- Accuracy is measured, not assumed: every model and shape that does not
  decode is counted by type, and the scene is scored against the labelled
  checks that two engine runs agree on (`--ngio-check-eval`).
- NGIO's capsule is modelled as NGIO actually runs it: one radius per process
  (the first check's), not the per-check radius the source intends.
- The fail-closed preflight stack stays for its own uses; it is not the
  Match NGIO path.

## Consequences

- Approximations are allowed in Match NGIO only with a measured error. Today:
  99.958% of 7,748,404 checks.
- Launch boundaries set the radius and are runtime events. The mode needs a
  documented rule for the radius (first check of the run), with the
  multi-launch case reported as a known difference.
- Which neighbouring objects are in NGIO's physics world when a cell is
  generated is partly timing-dependent and is the largest remaining error.

## Amendment (2026-12-19)

- Object presence is modelled per visit: inside the 5×5 grid every object;
  outside it, persistent objects and large references within 5 cells. Large
  references come from every plugin's WRLD RNAM (own-cell entries), not the
  winning WRLD alone. Measured error with this rule: 99.995% of checks,
  95.98% of engine-stable leaves.
