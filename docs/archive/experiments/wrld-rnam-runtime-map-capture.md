# WRLD RNAM runtime-map capture experiment

- Status: Implemented synthetic contract; runtime admission blocked before map traversal
- Target: Skyrim SE `1.6.1170.0`
- Runtime phase: `kDataLoaded-read-only-before-cell-attachment`

## Procedure

The `large-ref-merge` mode validates exact runtime/module/input identity, then
looks up one allowlisted WRLD and validates the complete object before any
member access. It stops at `map-stability-unproven`: no live
`BSTHashMap` is traversed because current evidence does not prove node lifetime
or kDataLoaded thread ownership. The offline contract still models full,
reverse, and filtered maps with raw iterator order and canonical sorted content.
No cell is deliberately attached and no output is sent to offline collision or
generation code.

The fixture generator emits a master plus sibling A/B overrides and performs a
bounds-checked pre-write walk of each generated TES record/group. The focused
independent hierarchy validator and production parser/resolver then validate
the semantic structure after generation. The cases are master-only
unique, duplicate within/across definitions, same FormID at different outer
grids, outer/containing mismatch, moved winning REFR, deleted winner, and
initially-disabled winner. Reversing sibling order is legal and deterministic.

The independent fixture validator confirms the project-owned TES shape:
top-level STAT/WRLD type-0 groups use FourCC labels; WRLD type-1 children are
followed by type-4 block and type-5 sub-block groups; each type-5 contains a
CELL record followed by its type-6 Cell Children group, whose type-8/9 groups
contain REFR records. Exterior XCLC coordinates agree with signed
coordinate-derived labels. TES4 HEDR version/count/next-form-ID and the
master flag, plus the one-byte WRLD DATA field, are checked. This is
project-owned parser evidence only; no external TES parser or engine load has
established acceptance, and optional WRLD fields remain unproven.

## Acceptance and boundary

Repeated captures must pass the summarizer's identity and canonical-equality
checks. The A/B comparison may distinguish raw iteration order while requiring
canonical content equality when the engine's set is unchanged. A ready record
does not prove winner selection, filtering semantics beyond the observed map,
cell attachment, neighboring cells, collision membership, or order of Havok
objects. Until a fresh exact-prefix run passes all gates, the runtime portion
is **Unknown** and `largeReferenceMergeUnknown` remains blocking.

The JSON hash fields are runner attestations: the plugin checks only lowercase
SHA-256-shaped environment values, while the runner verifies source and
overlay identities before launch.

## 0.3.64 checkpoint result

The C++ contract, production-parser fixture validator, generator, summarizer,
and private runner all pass focused synthetic validation. The offline Release
matrix passed 30/30 CTests and the capped Windows package rebuilt. Two earlier
direct-loader stock Solitude attempts initialized fresh prefixes but produced
no ready event; they are inconclusive launch-environment diagnostics, not
empty-map evidence. At this 0.3.64 checkpoint the repaired
Gamescope/INI/archive runner had not been launched. The final modlist and GUI
were not accessed.
