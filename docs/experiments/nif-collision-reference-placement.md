# Experiment: normalized REFR placement convention

Status: synthetic offline experiment only; no Skyrim process or game assets.

`offline_nif_collision_reference_placement_tests` feeds one normalized
owner-space triangle through identity, translation, individual X/Y/Z, and
noncommuting Euler placements. It also checks negative scale, exact AABB/key
preservation, raw float-bit retention, canonical digest repeatability,
nonfinite/zero/range failures, unavailable owner geometry, and transactional
resource failure.

The synthetic index extension checks canonical ordering and independent
summaries for two group-9 references sharing one owner asset, preserves the
owner attachment, and charges a zero-scale semantic row's attempted work
before a following ready row. It also checks aggregate/per-reference/summary
caps, exact raw/content provenance rejection, deterministic bounded JSONL,
three-output alias validation, and missing-plugin no-output safety.

**Confirmed:** the implementation produces deterministic output under the
named `normalized-reference-space-v1-rz-ry-rx` project convention and retains
owner semantic blockers. The result is a diagnostic summary, never a native
world-space or scene-ready collision result.

**Unknown:** native Euler composition, REFR-to-body transform, CELL/world
attachment, persistent/visible-distant behavior, enable/parent semantics,
MOPP/Havok conversion, body association, filtering, scene order, query
readiness, and native numeric equivalence. A follow-up oracle experiment would
be required before any native claim.
