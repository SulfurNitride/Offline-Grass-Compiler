# ADR-0022: Large-reference authoring audit without native merge selection

Date: 2026-08-20

## Status

Accepted for a bounded diagnostic milestone. This is not a native large-
reference merge implementation, a CELL attachment implementation, or a
collision-scene provider.

## Decision

`LargeReferenceAuditIndex` consumes the immutable serialized occurrence index,
the placed-reference inventory, the direct physical-reference index, and the
winning-record index. It emits one row per occurrence in original source
order. Only live, canonically resolved worldspace/reference pairs are grouped;
group rows report occurrence count, distinct source-definition count, and
same-definition/cross-definition duplicate facts without selecting, sorting,
deduplicating, or suppressing a source row.

Rows retain raw RNAM provenance, final direct REFR worldspace/CELL resolution,
physical CELL raw/effective blockers, RNAM/XCLC and mathematical position-cell
comparisons, group/state flags, and explicit `runtimeMembershipUnknown` and
`nativeMergeUnknown` facts. `uniqueAuthoringMatch` is an authoring comparison
label only. It never means attached, filtered, runtime-ready, scene-ready, or
query-ready. `largeReferenceMergeUnknown` remains in the physical blocker
view; excluding that single native-merge unknown bit from the local comparison
predicate does not clear or reinterpret it.

The CLI exposes aggregate audit counters and an opt-in private JSONL path
through `--private-large-reference-audit`. The option is not emitted by
default. Plugin reads are regular-file reads bounded to 512 MiB per plugin and
1 GiB in aggregate and map bounded resize/read allocation and length failures
to diagnostics. Private JSONL serialization is transactional and capped at
512 MiB; the CLI does not invoke the private writer when serialization fails.
Private output retains the existing trusted-directory atomic-writer contract.

## Evidence boundary

**Confirmed:** the implementation and synthetic tests establish deterministic
serialized-to-final authoring comparisons, including independent dual non-live
flags, RNAM/direct/physical worldspace identity checks, and bounded storage
preflight (`offline/include/ogc/LargeReferenceAudit.h:1-370`,
`offline/src/LargeReferenceAudit.cpp:245-1144`,
`offline/tests/LargeReferenceAuditTests.cpp:1-551`).

**Confirmed:** CommonLibSSE-NG declaration comments distinguish the TESWorldSpace
full, reverse, and filtered maps, including duplicate/outer-cell filtering at
CELL attach, in pinned commit `b93280e832f263dbef44e44cbe2936622a02f91a`
(`include/RE/T/TESWorldSpace.h:100-112,228`, BSD-3-Clause). This is source
declaration evidence, not a captured native merge winner.

**Confirmed:** xEdit's LOD tool walks masters then overrides and applies its
tool-local moved/duplicate checks in pinned commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`
(`Core/wbLOD.pas:2386-2422,2432-2442,2730-2732`, MPL-2.0). This is tool
behavior, not proof of native runtime precedence or attachment timing.

**Confirmed:** Mutagen's RNAM serialized layout is documented in pinned commit
`8c353751dfe442d5bfa943f142543a2416b624e8`
(`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:74-84`,
GPL-3.0). This supports serialized-field interpretation only.

Native duplicate precedence, reverse-map value/order, moved-override choice,
parent-worldspace inheritance, enable-state evaluation, CELL attach timing,
neighborhood behavior, and collision-body creation remain **Unknown**. No
source row is treated as a native winner.
