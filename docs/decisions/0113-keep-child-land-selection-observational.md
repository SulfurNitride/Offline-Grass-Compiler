# ADR-0113: Keep LAND-present child selection observational

- Status: Accepted pending native loaded-CELL evidence
- Date: 2026-09-12

## Context

The winning WRLD PNAM `UseLandData` bit is set for 43 stock child-world
primary-LAND jobs in both load orders. Twenty-five child project assemblies
are nonempty, and 20 differ from same-coordinate parent project assemblies.
The [bounded experiment](../experiments/cgid-child-world-land-selection.md)
pins those comparisons. The pinned CommonLibSSE-NG flag name identifies
serialized intent, but no captured loaded child CELL-to-LAND pointer or
native CGID writer outcome establishes how a LAND-present child is handled.
The separate [no-LAND experiment](../experiments/cgid-no-land-cell-publication.md)
addresses fallback when the child has no authored LAND.

## Decision

Do not replace an authored child LAND with a parent LAND solely because
PNAM has `UseLandData` set. Keep the current primary-LAND planner's selected
authored record as an explicitly project-scoped result, report the raw parent
flags and resolved parent FormKey in every cell event, and treat native
selection for those coordinates as unknown. A future parent-selection rule
must be supported by repeatable loaded CELL/LAND and per-leaf native evidence,
not a flag name or project-byte comparison. This decision does not relax the
independent NoGrass, missing-LTEX, empty-CGID, or duplicate-destination
publication gates.

## Consequences

The two- and five-master project assemblies remain comparable to their
earlier checkpoints. Consumers must not claim that the 43 child jobs follow
native parent inheritance; the current event stream exposes the candidate
flags and parent for inspection. The RiftenWorld `(41,-24)` child/parent
contrast is the first native discriminator. If it shows parent substitution
or another selection path, revise the planner and publication policy before
asserting parity.
