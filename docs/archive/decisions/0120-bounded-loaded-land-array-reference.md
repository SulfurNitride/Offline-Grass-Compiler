# ADR 0120: compare loaded LAND arrays within an explicit domain

Date: 2026-10-09. Status: accepted for the supplier experiment.

## Context

Native loaded LAND heights are four overlapping 17 by 17 planes centered on
a separately stored midpoint, while the compiler stores an absolute 33 by 33
grid. Native alpha initialization can be skipped for existing loaded data,
the setter accepts five numbered layers within six-byte slots, and a later
repair path can rewrite alpha. A successful reader return does not establish
these initialization and repair conditions.

## Decision

Keep a separate portable research reference in
`tools/land_supplier_loaded_reference_v1.py`. Do not substitute it for the
production reconstruction. Admit only bounded integral VHGT arithmetic and
canonical texture declarations with layers 0–4. Preserve native operation
order, duplicated seams, ordered minimum/maximum updates, centering and exact
binary32 alpha quantization. Report unsupported domains explicitly.

Freeze source-derived predictions before inspecting successful native arrays.
Compare only a complete, source-bound ordinary reader capture with the same
LAND, loaded-data and CELL identities. Require the captured initial alpha
hash to be the complete zero plane, supported reader-thread MXCSR, all required
plane-affecting payload reads, and evidence that the reader-tail alpha repair
was not called. Compare both complete array hashes and exact midpoint bits.

Add read-only entry alpha hashing and a typed wrapper for the reader's existing
repair call. Record a TLS repair flag on the corresponding reader return;
forward the native call without changing terrain. Existing captures lacking
the new conditions remain useful supplier evidence but cannot satisfy this
array-reference contract.

## Consequences

A match establishes equality for the observed input/run and admitted domain.
It does not establish arbitrary fractional-height arithmetic, malformed or
duplicate texture semantics, repair behavior, other native callers, general
supplier precedence or grass-cache publication. See the
[supplier experiment](../experiments/land-supplier-probe-v1.md).
