# ADR 0117: ignored-record admission and explicit TOFT refusal

Date: 2026-10-09. Status: accepted.

## Context

**Confirmed (derived static):** Skyrim 1.6.1170's `SeekNextForm` at RVA
`0x1C7D30`, when called with its skip-ignored argument true, advances past
ordinary record headers carrying raw flag `0x1000`. Initialized `GRUP` and
`TOFT` tags take separate control paths. The main file loader `0x1BB6C0`
and LAND child loader `0x2BF6F0` pass true. The
[admission report](../research/rea-record-admission-and-world-index.md)
pins the image, native evidence IDs, addresses and private artifact hashes.

The native header decoder `0x1C9A20` translates FormIDs before this skip.
Consequently, the observed admission rule does not establish that Skyrim
skips all header processing or validates malformed ignored records exactly
as the compiler does.

**Confirmed (source):** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` reads serialized flags from
[header byte offset 8](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Core/Plugins/Binary/Headers/MajorRecordHeader.cs#L59-L68).
Its [constants](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Core/Plugins/Internals/Constants.cs#L16-L19)
name `0x1000` Ignored, `0x20` Deleted, and `0x4000` PartialForm;
[SkyrimMajorRecord](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Skyrim/Records/SkyrimMajorRecord.cs#L7-L24)
maps Ignored and Deleted directly to its raw flags property.

Raw flags must remain distinct from runtime object flags. Pinned xEdit
commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7` names serialized
[CELL bit 14](https://github.com/TES5Edit/TES5Edit/blob/93cc0bc5a1251936c3c7859eee3150eda12a62d7/Core/wbDefinitionsTES5.pas#L4193-L4201)
and [WRLD bit 14](https://github.com/TES5Edit/TES5Edit/blob/93cc0bc5a1251936c3c7859eee3150eda12a62d7/Core/wbDefinitionsTES5.pas#L10645-L10649)
Partial Form. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` instead names runtime
[TESForm bit 14](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESForm.h#L78-L84)
Temporary. This decision introduces no `0x4000` admission rule or assumed
raw-to-runtime flag mapping.

## Decision

Filter ordinary raw Ignored records in
[ResolveWinningRecords](../../offline/src/LoadOrder.cpp#L355-L394), before
the compiler resolves that record's FormID or updates its winner. An ignored
record cannot become a live or deleted winner, replace an earlier winner,
or change the ordering of admitted winners. A later nonignored record still
uses the existing same-FormKey override policy. Deleted `0x20` behavior for
admitted records is unchanged.

Preserve every physical record and its flags, offsets and group context in
the [scanner](../../offline/src/PluginScanner.cpp#L113-L129). Filtering must
not renumber source record indexes or erase provenance. Existing TES4 header
handling remains separate; GRUP is scanner structure, not an ordinary form
in the scanned record list.

Reject TOFT explicitly before applying the ignored filter, including TOFT
with `0x1000` set. Its native stream-control semantics are not implemented.
Do not manufacture a TOFT FormKey, silently skip the control as an ignored
form, or claim support for optimized streams from ordinary-record tests.

## Consequences

**Confirmed (synthetic tests):** ignored overrides preserve earlier live or
deleted winners; ignored-plus-deleted does not delete an earlier live form;
ignored-only forms are omitted; same-file ignored repeats do not replace
admitted records. Tests also preserve scanner provenance, admit a later valid
override, and refuse TOFT with either tested flag state. The
[experiment](../experiments/ignored-record-admission.md) records these
controls and the native follow-up boundary.

**Confirmed (bounded stock audit):** the five stock masters contain zero
Ignored and zero TOFT records among 1,178,548 physical records. This corpus
cannot itself discriminate the new ignored-record behavior. The admission
report retains the source identities and audit evidence.

**Unknown:** native behavior for malformed ignored headers, complete TOFT
handling, and complete raw-to-runtime flag conversion. Native synthetic
edge-case captures have not been performed. This rule does not resolve
different-ID LAND suppliers, change publication gates, or establish general
native CELL/LAND selection parity.
