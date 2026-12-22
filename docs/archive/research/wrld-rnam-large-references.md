# Raw WRLD RNAM large-reference data

## 0.3.64 runtime-map capture boundary

The new diagnostic mode and its synthetic contract are separate from this
offline occurrence inventory. `large-ref-merge` validates one allowlisted WRLD
at `kDataLoaded`, then stops at `map-stability-unproven` rather than reading
live full, reverse, and filtered maps. The offline contract retains raw iterator
order and canonical sorted content. It does not resolve a native winner,
attach a CELL, or clear `largeReferenceMergeUnknown`; exact engine
merge/order/attachment behavior remains **Unknown** until synchronized map
ownership is proven and a controlled run passes.
See `docs/experiments/wrld-rnam-runtime-map-capture.md` and ADR-0053.

- Status: Raw decoding and compact resolved occurrence inventory implemented;
  exact merge order and attachment timing unresolved
- Version: `OfflineGrassCore 0.2.1`
- Stock inputs: Skyrim.esm followed by Update.esm, inventoried separately

## Implemented boundary

`DecodeWorldspaceLargeReferenceDefinition` consumes one decoded WRLD record
payload and caller-supplied source plugin/record indices. Every `RNAM` block is
retained in source order with its full subrecord index and RNAM ordinal.

The serialized layout is:

1. signed 16-bit outer-grid Y;
2. signed 16-bit outer-grid X;
3. unsigned 32-bit entry count; then
4. `count` entries containing raw REFR FormID, signed 16-bit containing-cell Y,
   and signed 16-bit containing-cell X.

The API exposes named X/Y fields while preserving that Y/X wire order. A block
must be exactly `8 + count * 8` bytes. Short headers, partial entries, count
mismatches, and trailing bytes fail rather than producing partial output.

Duplicate structure is data, not a decoder error. Later occurrences of a grid,
reference FormID, or exact `(outer grid, FormID, containing cell)` tuple are
flagged and counted while all occurrences remain ordered. This preserves the
input needed to implement CommonLib's documented runtime filter without
inventing its still-unknown exact merge and attachment order.

The decoder does not resolve raw FormIDs, combine master and override WRLD
definitions, select a winning WRLD, validate an entry against a winning REFR
position, or assign any entry to an owner/active CELL scene. Nothing is wired
to CompilePlan.

`LargeReferenceOccurrenceIndex` is the next lossless boundary. It accepts raw
definitions plus a resolver and winning-record index bound to the same nonempty
snapshot descriptor. Fixed-width definition, block, and occurrence rows retain
the complete input sequence and compact every source ordinal to checked 32-bit
storage. Worldspace and reference FormIDs resolve in their declaring plugin's
context; live and deleted winners retain dense IDs, while missing, deleted,
wrong-type, null, and invalid-context results remain explicit.

The index marks `outerCell != containingCell` as a confirmed filtered-out
candidate without removing it. It preserves source-local duplicate flags but
does not infer cross-definition duplicates, merge, deduplicate, select,
reorder, attach, or state runtime scene membership. `PhysicalReferenceIndex`
therefore continues to block every exterior bucket on unknown RNAM merge.

## Evidence

**Confirmed:** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84`, gives the
coordinate/count/entry structure. xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbDefinitionsCommon.pas:9737-9762`, names the serialized pairs Y then X
and constrains the link to REFR.

**Confirmed:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:100-110`, says Skyrim maintains both full
runtime-merged maps and a filtered attach map that removes duplicate entries
and entries whose containing coordinates disagree with the outer grid. That
filtered map is used during CELL attachment. CommonLib also labels adjacent-
cell behavior unknown.

**Inference only:** xEdit `Core/wbLOD.pas:2386-2442` iterates a master WRLD and
all overrides and validates outer-grid coordinates against current REFR
position for its own LOD output. That is useful corroboration for retaining
every source definition, but it is not an engine merge/attachment oracle.

## Stock raw-definition inventory

The disposable read-only inventory decoded all source WRLD definitions without
error:

| Plugin | WRLD definitions | With RNAM | Blocks | Entries | Repeated grids | Later repeated FormIDs | Later repeated exact tuples |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Skyrim.esm | 37 | 36 | 11,105 | 193,424 | 0 | 152,723 | 24,610 |
| Update.esm | 13 | 4 | 228 | 506 | 0 | 374 | 73 |

Counts are local to each raw WRLD definition. They are neither resolved nor
merged load-order results. The high repeat counts demonstrate why preserving
duplicate structure is necessary before the runtime filter is reproduced.

The cleanest stock cross-definition check is SolitudeWorld WRLD `00037EDF`.
Skyrim.esm contributes 38 blocks/436 entries; Update.esm contributes 16 entries,
all for Skyrim REFR `00037EF1`. Those 16 tuples exactly mirror the master's
copies in a different occurrence order, and only the tuple whose outer and
containing cell are both `(-14,25)` passes the documented filter. The supported
bounded interpretation is accumulation across both definitions followed by
duplicate/mismatched-cell filtering, retaining that FormID once at `(-14,25)`;
treating Update's WRLD as an ordinary winning replacement would wrongly discard
the other 420 master-only entries.

The confirmed membership-level skeleton is:

```text
for each contributing WRLD definition in as-yet-unproven runtime order:
    resolve each raw RNAM FormID in that source plugin context
    accumulate the occurrence in full[outerCell]
    retain its serialized containing CellID in the reverse map
filtered = duplicate-collapsed occurrences where outerCell == containingCell
CELL attachment consults filtered[cellID]
```

Exact first/last policy in the reverse map, duplicate winner/order, invalid or
deleted FormID handling, moved-reference behavior, and source/block traversal
order remain unknown.

## Resolved stock occurrence inventory

**Confirmed for the explicit Skyrim.esm-plus-Update.esm diagnostic:** decoding
every source WRLD in plugin/record order produced the same 50 definitions,
11,333 RNAM blocks, and 193,930 occurrences as the raw inventory. All 50 WRLD
targets resolved to live dense winners. Occurrence targets classified as
193,913 live REFR winners and 17 deleted REFR winners, with zero missing,
wrong-type, null/out-of-context, or otherwise invalid FormIDs.

The compact index retained zero duplicate-grid blocks, 153,097 source-local
later duplicate FormIDs, 24,683 source-local later duplicate exact tuples, and
152,282 outer/containing coordinate mismatches. These duplicate flags remain
definition-local; the index adds no cross-definition merge or winner policy.

Exact logical used storage was 7,301,010 bytes: 2,000 bytes for 50 fixed 40-byte
definition rows, 317,324 bytes for 28-byte block rows, 6,981,480 bytes
for 36-byte occurrence rows, and 206 bytes for the snapshot descriptor. Vector
capacity equaled used row storage in this run. The counts and widths are
diagnostic facts, not runtime attachment evidence.

## Validation

Raw-decoder tests cover signed coordinate order, source provenance, zero-entry
RNAM, duplicate preservation and counters, wrong record type, short headers,
inconsistent counts, and trailing bytes. Occurrence-index tests add bound and
mismatched snapshots, master-context resolution, Solitude-like cross-definition
repetition, every target status, signed mismatch marking, source flags and
ordinals, compact storage accounting, and wide-ordinal rejection. The exact
four-job build passes all 11 CTest targets.

The next boundary is the designed map/order and attachment experiment. Until it
is closed, RNAM data must not participate in offline scene attachment.
