# WRLD RNAM runtime merge and filter experiment

## 0.3.64 implementation boundary

The separately gated `large-ref-merge` runtime mode now implements the
identity/target admission portion of this experiment. It validates the three
`TESWorldSpace::BGSLargeRefData` member range at `kDataLoaded` under the
explicit phase label `kDataLoaded-read-only-before-cell-attachment`, then
stops at `map-stability-unproven` rather than traversing a live map. The
offline contract preserves raw iteration and canonical sorted content. It does
not attach a cell or inspect collision membership. The deterministic
master/sibling fixture, production parser/resolver validator, summarizer, and
exact-prefix runner are documented in
`docs/experiments/wrld-rnam-runtime-map-capture.md` and ADR-0053.

This does **not** close the experiment's acceptance criteria. Native runtime
traversal, duplicate winner, moved/deleted/disabled handling, attachment
timing, neighborhood scope, and Havok order remain **Unknown** until controlled
runtime captures pass the immutable identity and pidfd cleanup gates.

- Status: Synthetic contract implemented; live capture blocked before map traversal
- Target runtime: Skyrim SE `1.6.1170.0`
- Raw decoder and compact occurrence-index prerequisites: Complete

## Unknown

Pinned CommonLib exposes a full runtime-merged cell-to-FormID map, its reverse
FormID-to-cell map, and a filtered cell-to-FormID map used for cell attachment.
It states that the filtered map removes duplicate RNAM entries and entries
whose recorded containing cell differs from the outer grid. It does not
establish exact master/override insertion order, which duplicate wins, how a
moved override is treated, or when enable/deletion state is evaluated.

xEdit's LOD reader walks master plus overrides and rechecks current reference
position, but that is tool behavior and cannot close the runtime questions.

The immutable `LargeReferenceOccurrenceIndex` now supplies every source
definition/block/entry in order with source-context winner resolution and the
confirmed coordinate-mismatch marker. It deliberately performs none of the
merge, duplicate selection, moved-reference handling, or attachment operations
this experiment must determine.

## Smallest controlled fixture

First perform a low-cost stock sanity dump of all three `BGSLargeRefData` maps
for SolitudeWorld `00037EDF` before CELL attachment. It should show accumulated
master-plus-Update data and one filtered `00037EF1` at `(-14,25)`. Because the
16 Update tuples duplicate master tuples, this check cannot determine which
identical occurrence wins.

Create project-owned test plugins defining one exterior worldspace and a small
set of static REFRs with deliberately bounded RNAM cases:

1. one unique entry present only in the master;
2. the same FormID repeated exactly within and across definitions;
3. the same FormID repeated with different outer grids;
4. an entry whose recorded containing cell differs from the outer grid;
5. a REFR moved by an override after the master's RNAM declaration; and
6. deleted and initially-disabled winners for otherwise valid entries.

After normal plugin loading but before cell attach, capture the three
`TESWorldSpace::largeRefData` maps identified at offsets `+0x00`, `+0x30`, and
`+0x60` within the member at `TESWorldSpace +0x250`. Then attach only the
fixture's owner and adjacent cells and log which references acquire collision
bodies and in what order. Record the exact plugin order and fixture hashes.

## Acceptance criteria

- Recover exact full-map contents and reverse-map values for every fixture
  entry, including consequences of source insertion order.
- Determine the duplicate key and winner/insertion policy rather than merely
  observing a smaller filtered count.
- Confirm the containing-grid mismatch filter and moved-reference behavior.
- Separate filtering from deletion, initial-disable, enable-parent, persistent,
  and loaded-neighborhood attachment effects.
- Repeat with reversed override order to distinguish source order from FormID
  or hash iteration order.

Until those criteria are met, any merged or attached large-reference scene is
**Unknown** and must remain unsupported.
