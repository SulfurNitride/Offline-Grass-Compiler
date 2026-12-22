# Large-reference authoring audit

The audit is a bounded offline comparison of serialized RNAM occurrences and
final winning REFR/direct-CELL metadata. It is intentionally narrower than a
native merge or scene-membership implementation.

**Confirmed:** `LargeReferenceAuditIndex` retains one diagnostic row per
occurrence in source order and groups only live resolved worldspace/reference
pairs. Group rows expose occurrence totals and distinct source-definition
counts with same-definition and cross-definition duplicate flags. Missing,
deleted, invalid, and type-mismatched targets stay explicit. See
`offline/src/LargeReferenceAudit.cpp:245-560,590-1144` and
`offline/tests/LargeReferenceAuditTests.cpp:103-551`. A non-live worldspace
and non-live reference set independent flags/counters; when serialized RNAM
and final direct/physical worldspace identities are live, each comparison is
retained separately and both are required for `uniqueAuthoringMatch`.

**Confirmed:** each row independently exposes raw occurrence provenance, final
direct worldspace/CELL resolution, placed status, physical CELL presence,
raw/effective blockers, outer/containing RNAM cells, direct XCLC comparisons,
position-derived floor cells, group/state flags, and the unconditional runtime
and native-merge unknown bits (`offline/include/ogc/LargeReferenceAudit.h:171-295`,
`offline/src/LargeReferenceAudit.cpp:590-970`). Position cells use mathematical
`floor(position/4096.0)` and reject non-finite/out-of-range values; no world
transform or unit conversion occurs.

**Confirmed:** `uniqueAuthoringMatch` excludes duplicate source facts,
non-group-9/actor/state rows, direct-cell/worldspace mismatches, physical
blockers other than the explicitly retained native-merge unknown, coordinate
mismatches, and invalid position cells. Excluding that one unknown bit from a
local label does not remove it from raw/effective physical blockers. Native
merge/attachment remains **Unknown**.

**Confirmed:** `offline_load_order_scan` now parses explicit options with a
testable CLI helper, reads only regular files under 512 MiB per plugin and 1
GiB aggregate, reports public audit counters, and writes private numeric JSONL
only when `--private-large-reference-audit` is supplied
(`offline/include/ogc/LoadOrderScanCli.h:1-56`,
`offline/src/LoadOrderScanCli.cpp:12-186`,
`offline/tools/LoadOrderScan.cpp:1-807`). Help states the
trusted-directory precondition of the existing private writer.

**Confirmed:** numeric JSONL serialization is bounded by the hard 512 MiB
logical-byte policy, preflights cumulative row sizes, catches allocation and
length failures, and returns no partial document. Allocation/length catch
paths retain empty owned error strings; the CLI reports fixed status literals
and checks that result before calling the private writer. Plugin reads map
bounded `resize`/read allocation and length failures to an empty owned error
with a fixed caller fallback. These are local resource and transaction
guarantees, not filesystem race or crash-durability claims.

The pinned public-source facts are deliberately separated from native claims:
CommonLibSSE-NG `b93280e832f263dbef44e44cbe2936622a02f91a`
`include/RE/T/TESWorldSpace.h:100-112,228` (BSD-3-Clause) documents the
full/reverse/filtered map declarations and attach filtering comments; xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`
`Core/wbLOD.pas:2386-2422,2432-2442,2730-2732` (MPL-2.0) documents a
tool-local master/override walk and duplicate/moved checks; Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8`
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84`
(GPL-3.0) documents RNAM layout. None establishes native merge winner
precedence, reverse-map order, attach timing, or runtime collision membership.
