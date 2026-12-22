# Winning base-object definition inventory

- Status: bounded plugin-data inventory implemented; collision-body extraction
  remains unsupported
- Version: `OfflineGrassCore 0.2.1`
- Runtime launch: none

## Implemented boundary

`BuildWinningBaseObjectInventory` consumes the resolved base FormKeys retained
by the placed-reference inventory, resolves the later-winning base definition,
and emits one entry per distinct FormKey in first-reference order. Each entry
records the first placed-reference index, reference count, winning plugin and
record indices, record type, decode status, and diagnostic. Missing and deleted
winners remain explicit. A placed-reference entry without a resolved base is
counted and skipped rather than guessed.

Every supported definition requires exactly one 12-byte `OBND`. It is decoded
as signed little-endian `int16` values in
`minX,minY,minZ,maxX,maxY,maxZ` order. Duplicate, missing, or wrong-sized bounds
are separate failures. This is **Confirmed** by xEdit's required `wbObjectBounds`
schema and signed `wbVec3Int` fields and independently covered with synthetic
signed extrema.

The model boundary is deliberately type-gated:

| Category | Record types | Implemented result |
| --- | --- | --- |
| Generic optional `MODL` | `ACTI ADDN ALCH AMMO APPA ARTO BOOK CONT DOOR FLOR FURN IDLM INGR KEYM LIGH MISC MSTT SCRL SLGM STAT TACT TREE WEAP` | One strict nonempty, control-free `MODL`, with at most one trailing NUL; absence is `noDeclaredModel` |
| Armor world-model schema | `ARMO` | `armorWorldModelSchema`; do not interpret repeated four-byte armature `MODL` links as paths |
| No generic model schema | `ASPC SOUN TXST` | `noModelSchema` |
| Composite actor schema | `NPC_` | `compositeActorSchema` |
| Anything else | including the known official `SPEL` exception | `unsupportedBaseType` |

The 27 REFR base types are **Confirmed** by xEdit's `NAME` type gate. The split
above is **Confirmed** by the pinned individual record schemas: xEdit's generic
model helper is optional by default; ARMO uses `MOD2`/`MOD4` world models and
later reuses `MODL` for ARMA FormIDs; ASPC, SOUN, and TXST have no generic model;
and actors use the separate NPC schema. The decoder therefore never applies a
generic `MODL` string interpretation to those special categories.

## Failure and provenance policy

The API distinguishes decoded model, absent optional model, each supported
special schema, missing/malformed bounds, malformed model, malformed record
payload, unsupported type, missing winner, and deleted winner. Aggregate
counters mirror those statuses. Entries whose placed-reference validation
already reported an invalid but resolved base type are still inventoried, so
the stock REFR-to-SPEL anomaly cannot disappear through an upstream filter.

This inventory does not select an ARMO sex-specific world model, expand NPC
equipment or skeletons, parse collision blocks, evaluate enable state, or claim
that any definition creates a runtime Havok body. Those remain explicit
scene-construction blockers.

## Evidence and validation

Pinned xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`:

- `Core/wbDefinitionsTES5.pas:9623-9625` lists the exact 27 permitted REFR base
  types;
- `Core/wbDefinitionsTES5.pas:873-886` defines optional generic `MODL`;
- `Core/wbDefinitionsTES5.pas:4049-4090` distinguishes ARMO world models and
  armature links;
- `Core/wbDefinitionsTES5.pas:5258-5277,5325-5331,9972-9978` show the three
  no-generic-model schemas;
- `Core/wbDefinitionsTES5.pas:8290-8334` begins the composite NPC schema; and
- `Core/wbDefinitionsCommon.pas:6434-6448,9074-9090` establishes signed
  three-component minima/maxima and required `OBND`.

Pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`
corroborates the fixed signed bounds and model records in
`Records/Common Subrecords/ObjectBounds.xml:3-7` and
`Records/Common Subrecords/Model.xml:3-12`.

The implementation is `offline/src/BaseObjectRecords.cpp`. Dedicated,
project-authored fixtures in `offline/tests/BaseObjectRecordsTests.cpp:106-412`
cover all 23 generic types, the five special-schema types, unsupported input,
signed extrema, every strict framing failure, incompatible binary `MODL` data,
later-winner provenance, first-reference ordering, duplicate reference counts,
and all inventory status counters. The exact four-job Release build passed all
six CTest targets. Implementation validation used only project-authored
fixtures. A separate read-only stock Skyrim.esm-plus-Update.esm diagnostic then
requested 713,023 reference entries, skipped 93 entries without resolved bases,
and produced 15,970 unique bases: 12,185 decoded generic models, 822 generic
bases without `MODL`, 233 ARMO schemas, 262 no-model schemas, 2,467 NPC_
schemas, and one unsupported SPEL base. All malformed/missing/deleted counters
were zero. It read plugin records only; it did not launch Skyrim or read any
BSA/NIF/profile/prefix.

The same diagnostic over all five official base masters produced 871,985
requests, 202 skipped tombstones, and 19,684 unique bases: 15,031 decoded
generic models, 1,014 generic bases without `MODL`, 300 ARMO schemas, 318
no-model schemas, 3,019 NPC_ schemas, one unsupported SPEL base, and one
deleted winning base. The deleted base is Skyrim FormKey `000BD6A5`, referenced
once by Skyrim REFR `0010C5CD`; it remains explicit instead of being replaced
or ignored. That five-master pass completed in 1.24 seconds at 975,252 KiB peak
RSS before compact-index integration. The final shared-index pass retained the
same counts in 1.32 seconds at 936,828 KiB; Dawnguard.esm supplies the deleted
winning base.

## Next boundary

The next slice may normalize and resolve only `decodedModel` paths through the
existing ordered asset providers. ARMO and NPC require separate, evidenced
model/body policies. No-model, absent-model, malformed, unsupported, missing,
or deleted statuses must fail closed or be explicitly excluded by a later scene
policy; they must never be converted into invented collision geometry.
