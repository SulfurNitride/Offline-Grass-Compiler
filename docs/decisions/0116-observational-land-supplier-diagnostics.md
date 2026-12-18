# ADR 0116: observational LAND supplier diagnostics

Date: 2026-10-09. Status: accepted.

## Context

The project resolves overrides by FormKey. Different LAND FormKeys associated
with one CELL therefore remain separate planned jobs and can target the same
CGID filename. The five-master corpus contains two such CELLs. REA's trace
through CELL-associated LAND objects makes source-record provenance useful,
but neither authored order nor the winning CELL source proves native terrain
supplier selection.

## Decision

Emit a `land-supplier-conflict` event after job formation whenever multiple
distinct current LAND winners share a resolved worldspace/CELL. Make it
available during ordinary planning, independent of generation and asset
resolution. Use immutable snapshot indexes and record metadata already held
by the planner; do not rescan mutable paths.

Include the winning CELL's source and each LAND candidate's raw/resolved
identity, source plugin/record indexes, byte offsets, payload size, header
flags and group context. Join plugin identities to existing hashed
`plugin-input` events. Order candidates by source plugin index then physical
record index; explicitly label that order as input provenance only and native
supplier status as unresolved.

Report current same-FormKey winners only. Do not imply a complete override
history or include records that failed job formation as valid candidates.
Keep existing failures visible through their existing diagnostics.

## Consequences

Users and future probes can identify exact competing serialized inputs
without interpreting sorted job order as native precedence. This adds a
diagnostic event, not a LAND winner rule, placement change or publication
exception. Duplicate destinations still block generation before output is
created. No native behavior is established by a successful diagnostic test.
