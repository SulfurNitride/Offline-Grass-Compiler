# ADR-0005: Use origin FormKeys for record identity

- Status: Accepted
- Date: 2026-08-16

## Context

Raw FormIDs are plugin-context-dependent. The same Skyrim record appears as a
self record in `Skyrim.esm` and as a master-indexed override in `Update.esm`.
Light plugins use a separate `0xFE` index space. Comparing raw integers would
therefore miss overrides and corrupt LTEX/GRAS/LAND relationships.

## Decision

The offline pipeline will identify records by an origin plugin name plus local
ID FormKey. Plugin-name comparison and map keys use ASCII lowercase while user-
facing diagnostics retain source filenames. TES4 master lists and plugin style
translate raw FormIDs at the file boundary. Later enabled records with the same
FormKey win; deletion remains metadata on that winning record and must be
honored by consumers.

## Consequences

- Record-header override resolution is independent of numeric load indices.
- Full and light plugins share one stable in-memory identity model.
- Every payload FormID must be translated with its containing plugin's master
  context before cross-record lookup.
- Load-order discovery and asset precedence remain inputs to, not substitutes
  for, this identity layer.

## Implementation status

`FormIdResolver` now caches normalized separated master lists for every source
plugin. It exposes distinct record and reference operations so raw zero is null
only for payload references. Winning records propagate the deleted flag, and
grass-relevant LTEX/LAND links have passed synthetic and official full/light
validation.
