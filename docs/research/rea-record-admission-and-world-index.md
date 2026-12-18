# REA: record admission and worldspace coordinate indexes

Date: 2026-10-09. Status: derived static rules and serialized stock inputs
confirmed; actual native LAND suppliers remain unobserved.

This continues [LAND source selection](rea-land-source-selection.md). It
resolves the ignored-record predicate, initialized header tags, ONAM ownership
gate, WRLD source association and indexed CELL lookup. It also fixes an actual
compiler admission error: ignored overrides previously replaced valid winners.

## Artifact and evidence boundary

The original SkyrimSE.exe SHA-256 remains
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`;
the private analysis-only image remains
`d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b`.
REA 6.2.0/Ghidra 12.1.4 analyzed that derived image at base `0x140000000`.
All addresses below are RVAs. The first-pass 29-range/28,264-byte retained
runtime comparison includes the complete LAND Load body, but does not attest
every newly traced helper. No new game run occurred. See
[ADR-0115](../decisions/0115-derived-static-image-evidence.md).

Private checkpoint: `captures/private/20261009-rea-land-admission/`.
The exported bundle contains 96 observations: 42 imported from the prior
session and 54 new unique observations. Its alias index has 55 entries because
one registry helper reuses prior evidence. Exploratory addresses that resolved
to an unrelated function or neighboring string are identified in that index;
neither is used to name WRLD Load or TOFT. The session continued into a separate
terrain-query investigation after this export.

## Ordinary ignored records are not dispatched

**Confirmed (A01–A04):** `SeekNextForm` at `0x1C7D30`, when called with
`skipIgnored=true`, skips ordinary headers carrying raw flag `0x1000`.
The loop excludes GRUP and TOFT before testing that flag, advances by the
24-byte header plus payload, and reads another header. Main file loader
`0x1BB6C0` and CELL child loader `0x2BF6F0` request this behavior.
Header decoder `0x1C9A20` translates ordinary FormIDs before the skip test;
this is a pre-dispatch rule, not proof that malformed ignored IDs are never
processed by native header decoding.

**Confirmed (A05):** TESForm construction at `0x1DD960` initializes the
138-entry descriptor table from its name strings. Entry stride is 24 bytes;
signature fields `0x1FD5250`, `0x1FD57C0` and `0x1FD5A30` become GRUP,
CELL and TOFT respectively. Their on-disk zero values are not their initialized
values. This resolves the previous report's static tag-name caveat without
claiming a captured live value.

**Confirmed (project):** `offline/src/LoadOrder.cpp:355-393` now excludes
ordinary ignored records before its own FormKey/winner updates. The scanner
retains all physical records and their ordinals. An ignored deletion cannot
delete an earlier winner; an ignored live override cannot revive a deleted
winner. Later admitted records keep the existing override rule.

TOFT takes specialized control paths in `0x1BB6C0`, including termination
and offset handling. The compiler explicitly rejects this unsupported input
before ignored filtering. This is a project support boundary, not a claim that
Skyrim rejects TOFT. Raw serialized `0x4000` means PartialForm in the cited
format sources; it must not be confused with the runtime TESForm Temporary
flag at the same bit position. See
[ADR-0117](../decisions/0117-ignore-record-admission-and-toft-refusal.md) and
the [admission experiment](../experiments/ignored-record-admission.md).

## ONAM assigns the admission owner for a FormID

**Confirmed (A06–A09):** the map referenced by `0x1CAA20` is populated
while dispatcher `0x1BBAA0` reads TES4 ONAM. For each four-byte entry the
shown path handles byte order, selects its master context through `0x1C65D0`,
remaps to a runtime ID through `0x1C8D70`, and passes that ID and the current
file to setter `0x1CA880`. Insertion helper `0x1CAE40` replaces an existing
key's file pointer; the last processed owner for the same translated ID wins
in this map. This is not LAND supplier precedence between different IDs.

Admission succeeds when the map or entry is absent, or the mapped pointer is
null. Otherwise it requires the reader's normalized thread-safe-parent file
to equal the mapped owner. Setter `0x1CA880` also marks TESFile record flag
`0x20` (TempIDOwner); `0x1CAB70` removes entries belonging to a retiring owner
and can delete the empty map. Map lifetime remains relevant runtime state.

**Confirmed (serialized audit):** all five TES4 headers have flags `0x81`.
ONAM counts in load order are 0, 2,241, 899, 383 and 49. All entries resolve
in their master contexts, with no duplicate entries within a file. Of the
four disputed LAND identities, only Dawnguard lists `skyrim.esm:222222`
and `skyrim.esm:0179DB` (entries 476 and 672). Neither original Skyrim LAND,
the two CELLs nor Tamriel appears in these ONAM arrays.

**Inference:** with the traced map populated from these files and no additional
state changes, both new LAND IDs admit Dawnguard, while both old LAND IDs have
no ONAM ownership restriction. ONAM does not eliminate either original LAND
in these conflicts. Actual map contents and dispatched records were not read
from a running game.

## WRLD records build per-file coordinate indexes

**Confirmed (A10–A13):** constructor `0x304690` installs vptr `0x17B2A68`;
its Load slot `+0x30` points to `0x305380`. WRLD Load invokes common metadata
loading, including the source association already traced in the prior report.
For master files it records the WRLD header position in a per-file structure
at `+0x18`. NAM0 and NAM9 supply that structure's minimum/maximum XY bounds;
OFST supplies its array of relative CELL offsets. `0x30CA80` creates the
structure, while `0x30C9C0` retrieves it using the normalized parent file.

For finite in-range stock bounds, `0x306750` converts each binary32 bound
to its floor integer and arithmetic-shifts right 12 to obtain CELL bounds.
It checks inclusive bounds and returns the row-major index
`(x-minX) + (y-minY)*(maxX-minX+1)`. Assembly confirms the truncation plus
negative-fraction correction; the subtraction constant is binary32 `1.0`.
Behavior for nonfinite/out-of-int32 bounds is not generalized from this audit.

`0x3064C0`, at `0x3064DC..0x30654A`, uses the indexed branch when the file
is a master and has a non-null index array. An out-of-range coordinate or zero
entry returns false immediately. A nonzero entry seeks to WRLD base plus
that uint32 offset. Serialized group/XCLC scanning is a separate fallback
only when the indexed branch is unavailable, not after an indexed miss.
The indexed branch's true return itself does not validate the target payload.

**Confirmed (serialized audit):** each of the five Tamriel WRLD records has
one NAM0, NAM9 and OFST. Bounds are `(-233472,-176128)` to
`(253952,208896)`, producing inclusive CELL bounds `[-57,62] × [-43,51]`.
The 120 × 95 grid matches every 11,400-entry / 45,600-byte OFST array.
Query indices are 9,613 for `(-44,37)` and 9,494 for `(-43,36)`.

| Source | `(-44,37)` relative → absolute CELL offset | `(-43,36)` relative → absolute CELL offset |
| --- | ---: | ---: |
| Skyrim.esm | 97,301,573 → 150,091,960 | 97,333,557 → 150,123,944 |
| Update.esm | 0 | 9,770,286 → 11,149,504 |
| Dawnguard.esm | 2,123,419 → 8,121,730 | 2,198,470 → 8,196,781 |
| HearthFires.esm | 0 | 0 |
| Dragonborn.esm | 0 | 0 |

All five nonzero destinations exactly match independently scanned CELL header
identities, sizes and flags. There are no absent arrays, duplicate index fields,
malformed lengths, unsupported floats or out-of-range queries in this audit.
**Inference:** with these indexes loaded, the two later DLCs yield indexed
misses at both coordinates; Update also misses `(-44,37)`.

## What the stock evidence now rules out

**Confirmed:** an independent scan checked all 1,178,548 physical records,
across all types. Each of the four target LAND FormKeys has one physical
record, with no other-type identity collision. Each target LAND is the first
record in its type-9 child group. All five files supply a Tamriel WRLD header.
The 14 matched WRLD/CELL/LAND headers have Deleted/Ignored/PartialForm clear;
all five files contain zero ordinary Ignored headers and zero TOFT records.
Eight other-origin low-ID matches are different FormKeys, not collisions.
One unrelated Skyrim GMST header has an out-of-range master index and is
explicitly retained as unresolved by the audit rather than guessed.

**Confirmed (A14/A15):** the forward CELL source traversal tests CELL `+0x40`
mask `0x10` (HasTempData), not an unspecified generic loaded state. The child
path also checks the global form registry and a save-manager map at `+0xC8`
through `0x603F50`, conditional on manager `+0x340` bit 1. The map's broader
semantic purpose is not established here; it is not labeled a deletion map.

**Inference:** under a fresh ordinary traversal with all five admitted WRLD
sources in order, usable indexes, no existing target LAND registry entries,
no intervening save-map exclusion and successful metadata/data loading,
Dawnguard is the later admitted different-ID LAND source at both coordinates.
That conditional prediction is substantially narrower than serialized-order
guessing. **Unknown:** whether the actual target runs satisfy those state
conditions, which LAND data was materialized, and the downstream grass/save
result. Duplicate publication refusal remains unchanged.

## Implementation validation

The complete existing GNU 16.2.1 Release build was rebuilt (not a clean build).
`ctest --test-dir build/offline-sep12 -LE pinned-host --output-on-failure
--parallel 4 --no-tests=error` passed **61/61** in **18.20 seconds**.
`PackedInstanceTests.cpp:4575-4681` covers the admission/deletion/repeat cases,
preserved scanner ordinals and both flagged/unflagged TOFT refusal.
`CompilePlanPublicationGateIntegration.py:407-433` checks that an ignored
CELL deletion and ignored-only distinct LAND preserve the earlier CELL/LAND
through publication under the explicit unverified-empty policy.
Existing provenance fixtures now use valid uncompressed/compressed records
instead of repurposing Ignored/PartialForm bits as arbitrary metadata.

The five-master ordinary plan has **52,533 events**, including 52,183 cells,
45 worlds and two supplier conflicts. Every event field and its order matches
the prior pass after excluding only progress `eta_seconds` and completion
`elapsed_seconds`. Zero CGIDs were attempted or published. The zero-Ignored
stock census explains why this correctness fix leaves those results unchanged.
Independent review found no functional regression and corrected a comment
that had incorrectly placed native ignored filtering before FormID translation.

| Private checkpoint artifact / current source | SHA-256 |
| --- | --- |
| `rea-evidence-bundle.json` | `316d4f9caf06bbbc05c6f26ae7d5efd832c81145fd155f6faa7a5d9ce880317c` |
| `rea-alias-index.json` | `81b340ea7cf8e08753a7d0e7d8c550dbf3a28fb7e63023810ba93f3ad52094cc` |
| `input-audit/input-identity-evidence.json` | `8b60f97334e45407b8acfec6c596774241cd317d06aa1e1a6062087d71b7ba2d` |
| `input-audit/onam-ownership-evidence.json` | `0d5fbbb560b150ba4c50ced005f548491f5365e3f3e1b5c0865666bd0a1fa401` |
| `input-audit/admission-control-flag-evidence.json` | `0f5ca967fe5b50e87e0f86f76dfae3ae905b8f6fb37ae7fb00d0f3805783e2f0` |
| `input-audit/tamriel-ofst-evidence.json` | `18f3ee3f8934e8c35c6e2a1801331d5eb477ecbb15042d024b1e516d8733f98b` |
| `five-master-plan.ndjson` | `2f3e2767512a4ede2702e9f89fbbcce917fc4e5691e1bdcf80d77694391ae6fe` |
| `stock-plan-semantic-comparison.json` | `59782661873a8fa64439bdf5c104b669b046aa9bbfab07b76a2cdc3b66101caf` |
| `build.log` | `16d1cc26a9d8a67968160e4ed29b947500656f3816378782b7035740affcca31` |
| `ctest.log` | `5c36e4d0cd26bc97ad3611a40fbc0fec47fc8fcf47f325cfc4becd2119b1d8aa` |
| `offline/src/LoadOrder.cpp` | `a2d1e974b881dee6ee92ec97b10c4935a21a7ffc69613630da220f7a73c4c631` |
| `offline/tests/PackedInstanceTests.cpp` | `98c00759a237f478c4352120bc019e2d5cbb3f6682d4d8cb0d3b56cd98e68c1c` |
| `offline/tests/CompilePlanPublicationGateIntegration.py` | `fad2008773a48896ec93b06bd5168ac4f80cff6160f5338ebf66fb509883e702` |
| `build/offline-sep12/offline_compile_plan` | `f5d43b22fa8ffcdffe6e100f1bd12e617a697142a2360780555e9210dc8c7307` |

Each input-audit JSON also retains full file identities, record offsets and
its script/command identities. Audit scripts and raw evidence remain private.
The final source comment cleanup does not alter the tested program behavior.

## Decisive REA observations

The alias index retains complete parameters and limitations for all calls.
Assembly companions, descriptor bytes/names and exploratory results are in
the bundle; this table names the principal observations used above.

| Label | Subject | Evidence ID |
| --- | --- | --- |
| A01 | Ignored skip assembly | `ev_7b6c684939dd4336712efc7dbae112e603ae1b6e6e00d7c76dca53e7c5a64e9e` |
| A02 | Main file loader | `ev_f9ec37c02b61671fe5d52ae74823125533f258dc879d830d83c5bf9fd4d43025` |
| A03 | Child loader assembly | `ev_2b08a42a3d58ae7e263cb2fa882c0cafe843ac3ada367aa05468ee0d06092802` |
| A04 | Header decoder assembly | `ev_4f23d7aa93f6f063b18aeff902eb48577fbdf709f31bcdb4d9cba0e0b7433599` |
| A05 | Descriptor initialization assembly | `ev_914f7907199e2294f12e51dafe0bc701c618ca9726232c950443aefd34209fc8` |
| A06 | Ownership admission | `ev_cbb73f1720047cae0a05f134c0164f9b924ac53a2a7fdbb2812d29efe6682a8e` |
| A07 | TES4/ONAM dispatcher assembly | `ev_bc664dbed77446674c480d2a68003d14b9a6247cc0dce86ce7c69cd3d780e3ae` |
| A08 | Owner setter / replacement | `ev_6db12fcb7cbd7ededc402aa5bfbaa9a3a20a793b6cbeeec339427551297e1ed1` / `ev_87979b3f47a268d780374825251839b9c264c8b14669cd25bd274cf5226da1aa` |
| A09 | Owner removal | `ev_8e230c1b0ca253b08e59e2e228da19619e315be7419ac0aa30ef2173958c412e` |
| A10 | WRLD Load assembly | `ev_bafc964cfb13833470021e9e0efaad95e74734bc256732d5cc9477a82ca76ba5` |
| A11 | Per-file index lookup/create | `ev_6ffe3229751f7d58b568a5c490c6925325ef796e478d5eb416d78c3f261351ac` / `ev_94605f294b929e94363b65b62c6071c89e942b0501522fca80f4034570a33995` |
| A12 | Coordinate index assembly | `ev_f257b0ad243b5777b91f4dcd4e53ac13e7d1e1c0d47792dccb2a019757cae25c` |
| A13 | Indexed lookup / separate fallback | `ev_97710c5621fcfe089b36ff8170eeef2e9fe0dfc619cc006e3a7a7b0326aed86e` |
| A14 | HasTempData predicate / source traversal | `ev_4de6c73ba9cda40b977b14f3c4cee5895e73d659d8ac30f57c58d9446e980706` / `ev_d62c1d50be1d8041e92f3f007410c3b436eee7489fdc1f7b4ede81cd93982d6c` |
| A15 | Save-map membership assembly | `ev_7908fbdb91801f22d8d6c3f75096f4f02c06841f4fe35a1472d576c53be6acad` |

## Pinned source interpretations

CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`
supplies layout/naming context, not the missing game implementation:
[TESFile.h:37-68,74-116](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESFile.h#L37-L116),
[TESObjectCELL.h:122-135,257](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectCELL.h#L122-L135),
[BGSSaveLoadGame.h:58-96](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/B/BGSSaveLoadGame.h#L58-L96),
and [FormTypes.h:141-142,212,226](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/F/FormTypes.h#L141-L226).
The save-manager naming is supported by the matching layout; no fresh
Address Library database was available to add another address binding.

Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
[Constants.cs:16-19](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Core/Plugins/Internals/Constants.cs#L16-L19)
and [MajorRecordHeader.cs:60-65](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Core/Plugins/Binary/Headers/MajorRecordHeader.cs#L60-L65),
bind serialized flags and their header location. Additional PartialForm versus
runtime-Temporary source comparisons are pinned in ADR-0117. All upstream
citations were checked against local pinned source checkouts.
