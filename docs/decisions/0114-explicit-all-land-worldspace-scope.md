# ADR-0114: Label all-LAND scope separately from NGIO scheduling

- Status: Accepted
- Date: 2026-09-12

## Context

The compiler resolves winning primary-LAND records from an explicit plugin
load order and constructs jobs from records with valid context. Pinned
NGIO-NG source applies case-insensitive `skip`/`only`
worldspace lists before per-world pregeneration and creates direct cell tasks
only inside an inclusive `[-64,64]` square. Under its compiled defaults,
one two-master and 460 five-master project jobs are in skipped worlds;
another 17,742 five-master Solstheim jobs lie outside the direct task square.
Those outside-grid jobs are zero-type under the project assembly. The
[bounded experiment](../experiments/ngio-worldspace-generation-scope.md)
pins the source and conditional counts. The actual user's `GrassControl.ini`
may override those lists, and neither list proves per-cell native writes.

## Decision

Keep all constructible winning primary-LAND jobs in the compiler's project
census and generation plan. Do not silently import NGIO's built-in default
filter or claim that the all-LAND corpus is the actual NGIO schedule. Add
`worldspace_scope:"all-winning-primary-land-jobs"`,
`ngio_worldspace_filter_status:"not-applied"`, and
`ngio_direct_task_grid_status:"not-applied"` to execution start, generation
preflight, and complete events. Document that native comparison
requires an exact supplied NGIO configuration, runtime grid setting, and
selected-world/task trace, with the prior progress and `.fail` state.
The existing `landscape-failure` event continues to report a winning LAND
whose required context cannot be made into a cell job; the scope label does
not hide or override that structural failure.
This is a scope label; it does not authorize unsupported CGIDs or relax any
publication gate.

## Consequences

Historical project corpus counts remain reproducible, while machine readers
can distinguish all-LAND arithmetic from native pregeneration selection.
A future explicit NGIO scheduling mode must parse a supplied configuration,
report exact source provenance and resolved lists, and validate its selected
world/task mapping before claiming native equivalence.
