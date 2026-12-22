# REA: LAND identity, source files and deferred terrain loading

Date: 2026-10-09. Follow-up to the
[static recovery report](rea-skyrim-static-recovery.md).
Skyrim AE 1.6.1170.0; no game, Steam, Proton or Wine process was launched.

Later same-day [admission/index work](rea-record-admission-and-world-index.md)
resolves the header-tag, ONAM and OFST questions left below and fixes ignored
override admission. The source/test hashes and measured results in this report
identify this earlier checkpoint; current pins are in the follow-up.

## Result

**Confirmed (derived static):** the native loader has different ordinary and
inherited LAND selection paths. Ordinary deferred loading searches the last
file in the LAND object's source list for its current FormID. Inherited
loading follows parent-worldspace policy, then searches that world's source
files backward for the requested CELL coordinates and an admitted LAND record.
The attached LAND object's identity, source list and flags are mutable inputs
to those paths. A successful Boolean return alone does not prove terrain was
read.

**Confirmed (implementation and tests):** the compiler now emits
`land-supplier-conflict` during ordinary planning, identifying multiple current
LAND winners associated with one resolved CELL. It includes winning CELL
provenance and exact candidate record offsets/order, without choosing a native
supplier. A rebuilt Release suite passes 61/61. The five-master run reports
exactly two conflicts among 52,183 LAND jobs; an independent raw-header scan
matches all four candidate records and both winning CELL sources.

**Unknown:** which conditional path and effective data the two native stock
conflicts actually reach. No native winner or child-to-parent substitution is
implemented. Duplicate-destination publication remains refused. Collision
scene fidelity and native empty/NoGrass publication remain separate questions.

## Artifact and source authority

Image base is `0x140000000`; all code addresses below are RVAs. The original
37,157,144-byte executable remains SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
The private analysis-only image remains SHA-256
`d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b`.
The prior report establishes recovery provenance and 29 complete retained
runtime range matches / 28,264 bytes. Those matches include all 4,016 bytes
of `LAND::Load` at `0x2A38F0`; they do not attest every newly traced helper
or the present host's loaded code.

REA MCP `rea-agents 6.2.0` with Ghidra `12.1.4` completed analysis of that
derived image. Pseudocode was checked against instructions for the decisive
branches, vtable bindings and problematic inferred signatures. An independent
read-only review checked both the native conclusions and compiler change.
Raw proprietary evidence stays under ignored
`captures/private/20261009-rea-land-loading/`.

Field and virtual-slot names use CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`:

- [`TESObjectLAND.h:62-103`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectLAND.h#L62-L103): loaded-data layout, CELL pointer, LAND size and Load declaration.
- [`TESForm.h:129-179`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESForm.h#L129-L179), [`273-285`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESForm.h#L273-L285), [`352`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESForm.h#L352): virtual slots, last-source accessor and source container.
- [`TESFile.h:37-49`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESFile.h#L37-L49), [`71-116`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESFile.h#L71-L116): master flag, thread-safe parent, current-form and offset fields.
- [`TESWorldSpace.h:136-146`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L136-L146), [`186-205`](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESWorldSpace.h#L186-L205): `UseLandData`, PNAM at `+0xA2`, parent at `+0x158`.

These names aid interpretation; the binary decides behavior for this build.
In particular, the `TESObjectLAND.h:87` comment `{ return true; }` does not
describe the pinned target's actual `Load` implementation.

## Loading a record can update the attached object's identity

**Confirmed (L01–L05):** constructor `0x2A3770` installs vptr
`0x17A7720`. Its `+0x30` slot at `0x17A7750` points to `0x2A38F0`.
That real loader checks record type `0x48`, loads metadata through
`0x1E1240 → 0x1C8A00`, and processes LAND subrecords. Immediate terrain
materialization has additional runtime/TLS/file conditions at
`0x2A39AD..0x2A39DA`; metadata loading is not proof that full data was read.
DATA processing preserves inherited mask `0x400` and clears mask `0x8`.

Metadata helper `0x1C8A00`, at `0x1C8A7B..0x1C8A81`, invokes virtual
slot `+0x1C0` with the current stream FormID and an update request. The LAND
slot at `0x17A78E0` points to `0x1E1510`; changed IDs replace LAND `+0x14`
and take the shown registration maintenance path unless the temporary flag
excludes it. The stream's current ID must not be assumed to be an untouched
raw serialized ID: earlier FormID translation was not traced here.

The prior dispatcher evidence establishes that LAND records can be loaded
into the current CELL-associated object. Together these establish a mutable
object, not a permanent one-object-per-authored-LAND identity assumption.

**Confirmed (L06–L08 and private helper evidence):** source association
`0x1E0470` normalizes a thread-safe duplicate to the last parent in its chain
using `0x1C91E0`. If the incoming file has `+0x438` bit 0 set, the existing
array is filtered by `0x1DCEC0` to files with that same master flag. Then
`0x1DCAB0` appends only absent files; an existing entry is not moved to the
back. The decompiler's `void` signature for `0x1C91E0` is misleading; its
assembly returns the parent pointer, or null when there is no parent.

Consequently, source-list order is not an unconditional record-processing
timestamp order, especially for mixed master/nonmaster inputs or repeat loads.

## Ordinary deferred terrain read

**Confirmed (L09–L13):** initializer `0x2A7960` allocates loaded data when
needed. Mask `0x8` already set skips the read; otherwise inherited mask
`0x400`, or low-three-bit data flags plus an available last source, can lead
to reader `0x2A7A70`. The initializer sets mask `0x8` after the call even
if the reader reports false. A separate path allocates defaults without
reading a record.

For the ordinary branch, with mask `0x8` clear, mask `0x400` clear and
some low-three-bit data flag set, `0x2A7B09..0x2A7B55`:

1. Gets the last source-list element through `0x1E0420(LAND,-1)`.
2. Obtains its thread-specific reader through `0x1C9110`.
3. Searches that file through `0x1C7690(file,LAND)` and requires type `0x48`.
4. Captures the file offset and seeks it before parsing LAND data.

The search compares current LAND `+0x14` with stream `+0x290` at
`0x1C77BA..0x1C77C6`; this is not first-LAND-by-coordinate selection.
LAND's `FindInFileFast` slot points to `0x1E0020`, whose two instructions
return false. Ghidra did not recognize a procedure there, so the failed
decompilation is retained and separate instruction observations establish the
result. Group-membership routing within the slower seek is only partially
traced. This branch has no search through earlier source-list entries when
the chosen file fails the seek/type check.

## Inherited terrain read

**Confirmed (prior binding evidence; L09/L14–L16):** binding sets LAND mask
`0x400` from the attached CELL's parent-worldspace policy. In the deferred
reader, that mask selects the exterior CELL/worldspace route at
`0x2A7B8F..0x2A7C12`, passing coordinates to `0x307190`.

When a world has a parent and PNAM `UseLandData`, `0x307190` immediately
recurses to that parent with the same coordinates and output pointers
(`0x307284..0x307295`). It does not try the child's files first, or fall
back to them when the parent recursion fails. At the terminal world it scans
that world's source list from back to front (`0x3071F5..0x307248`). Each
candidate must pass CELL-coordinate lookup `0x3064C0` and LAND lookup
`0x2BF080`.

`0x3064C0` has an indexed CELL route and a serialized group/XCLC scan
fallback; index construction and full routing semantics remained partial
at this checkpoint (resolved in the admission/index follow-up).
`0x2BF080`, after required header/advance checks and an optional group-type-8
skip, scans a group of numeric type 9. Within its admitted sequence it
returns at the first record of type `0x48`; types outside
`[0x3D,0x46] ∪ {0x48,0x49}` stop the search. It does not compare an expected
LAND FormID there. Initial header tags are checked against runtime globals;
their exact initialized values were not captured. At this checkpoint, calling
those checks CELL/GRUP checks used format/context interpretation. The later
follow-up binds initialization from the native constructor and descriptor names;
it still does not claim a captured live global value.
This helper does not search arbitrarily through every LAND in a file.

When inherited data is found, DATA supplies the selected record's low flags
before payload parsing. **Confirmed:** inherited lookup failure can instead
reach `0x2A8A2E` and return true without reading terrain. Already-set mask
`0x8` and other no-read paths can also return true. A runtime probe must
capture the selected file, offset and actual data read, not only the return.

## Why stock duplicate precedence is still unresolved

**Confirmed (L17/L18):** child loader `0x2BF6F0` admits its temporary-child
processing only for the file's master predicate, then dispatches through
`0x1BBAA0` after record admission succeeds and existing-form lookup returns
null. Existing forms have separate handling; the shown special case is NAVM.
World loader `0x306A50` traverses source files forward only when the CELL is
missing or not already loaded. These gates and global/form state intervene
between serialized provenance and an attached LAND's final identity.

**Inference:** if a later different-ID LAND is admitted into the same
CELL-associated LAND object, its current ID and source association can affect
a later ordinary read. **Unknown:** the actual admitted dispatches, state masks, selected
record and loaded payload for either stock conflict. Neither "largest
FormID wins" nor "last serialized LAND wins" is established.

The independent scan retains these exact LAND header positions. Both winning
CELL records are from Dawnguard.esm. All four LANDs have flags `0x40000`,
world context `0000003C`, and child-group type 9.

| Tamriel CELL / coordinates | LAND raw ID | File | Zero-based record index | Header byte offset |
| --- | --- | --- | ---: | ---: |
| `0018DF` / `(-44,37)` | `000028DF` | Skyrim.esm | 637417 | 150093112 |
| `0018DF` / `(-44,37)` | `00222222` | Dawnguard.esm | 46659 | 8122183 |
| `0018FD` / `(-43,36)` | `000028FD` | Skyrim.esm | 637431 | 150125096 |
| `0018FD` / `(-43,36)` | `000179DB` | Dawnguard.esm | 46838 | 8197443 |

Record indices include TES4. Dawnguard's raw IDs refer to master space and
therefore resolve to `skyrim.esm:` FormKeys. Existing project assemblies at
`(-44,37)` differ: Dawnguard LAND `222222` has 46 instances / 1,715 bytes;
Skyrim LAND `0028DF` is empty / four bytes. See the
[destination experiment](../experiments/five-master-land-destination-collisions.md).

## Compiler diagnostic and validation

The new helper in `offline/tools/CompilePlan.cpp:806-889`, called at `:2204`,
groups formed jobs by resolved worldspace/CELL. Candidates are only current
FormKey winners; source scan order is `(plugin index, record index)`. This
does not reorder jobs or reconstruct all override history. Metadata comes
from the immutable scanned input snapshots. The event explicitly records
`candidate_scope:"current-form-key-winners-only"`,
`order_semantics:"serialized-input-provenance-only"`, and
`native_supplier_status:"unresolved"`. See the
[schema](../../research/cli-event-schema.md) and
[ADR-0116](../decisions/0116-observational-land-supplier-diagnostics.md).

`offline/tests/CompilePlanPublicationGateIntegration.py:177-210,286-401`
checks exact provenance in planning, unchanged zero-write generation refusal
with all unverified-policy opt-ins, a same-FormKey override control, and
physical-record order that differs from job order. The complete existing
Release build was rebuilt with GNU 16.2.1; this was not a clean build:

```bash
cmake --build build/offline-sep12 --parallel 4
ctest --test-dir build/offline-sep12 -LE pinned-host --output-on-failure --parallel 4 --no-tests=error
build/offline-sep12/offline_compile_plan \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  'Skyrim Special Edition/Data/Dawnguard.esm' \
  'Skyrim Special Edition/Data/HearthFires.esm' \
  'Skyrim Special Edition/Data/Dragonborn.esm' \
  > captures/private/20261009-rea-land-loading/five-master-plan.ndjson
python3 captures/private/20261009-rea-land-loading/validate-supplier-events.py
```

**Confirmed:** build and 61/61 portable CTests passed (17.80 seconds for
CTest). Ordinary planning reported 45 worlds, 52,183 jobs, two supplier
conflicts and zero attempted/published CGIDs. The independent scan/validation
compared all five plugin hashes and sizes, every field of four LAND candidate
provenances and both winning CELL sources. It does not validate native choice.

Current source hashes: `CompilePlan.cpp`
`a7574617069abf8eff85d50d8bdfb825cfb1fff17a2a9229cdf4cc6b42db0b9d`;
test `0a37376e2a58bf67053e533b2de590579381c72c3dd11db254692aaed4091b6d`;
rebuilt CLI `3fe9a1feeebabdcbad247ae983ad0daf1841c9899e02b13e5ebb52ec9848d6e2`.
The raw scan's embedded compiler source pin predates this diagnostic edit;
its immutable record observations are checked against the new binary above.

## Private evidence ledger

The closed REA snapshot and deterministic bundle each retain 42 observations.
`evidence-index.json` maps all query aliases/arguments and explicitly records
the additional failed `0x1E0020` procedure request. Selected decisive IDs:

| Alias | Observation | Evidence ID |
| --- | --- | --- |
| L01 | LAND constructor | `ev_575f45e4ad7c309e6a9ea58d724057d6faa40e336abb388de3e3cb250cd7e0ad` |
| L02 | Load vtable slot | `ev_b05d975809ce077c58e1db608e4b6c224190fe74241673206654701ebbfc536a` |
| L03 | LAND::Load assembly | `ev_d8894902d2cb0787b50ea3d841cdd6fdc32e96236010c672df7a0ff8d23abde9` |
| L04 | Metadata load assembly | `ev_9636a86c6301b9e26aab541e58d0bbea3db3efb572e4b964ec7cfb4026f0ceed` |
| L05 | SetFormID | `ev_e8819d26608f5bc30fcd02e4739229fe462bcd3ce470bdf994becbf82c573bb0` |
| L06 | Source association | `ev_a99982928ffda7431686dbeb2e7a1e9f4a3dc224607bf5ab69863255c5de5132` |
| L07 | Deduplicating source append | `ev_19a104d11df9bb5d8e645b0aa6e0efaa1d723735012e8e33f9b1a165773665c6` |
| L08 | Thread-safe parent assembly | `ev_7c031f58133e8fcbb9c3b1c51ec05488901b2d73b053197803a8a4d34780cd1f` |
| L09 | Deferred reader assembly | `ev_d12191f88c8e7842558c7ed530f4955922712553510cff23b07d5cb8b637ad4b` |
| L10 | Initializer assembly | `ev_a6d17c429e2c40b7ca8ea3563508ed110a5b3e69ded5e4428d41eaa5969a51c1` |
| L11 | GetFile | `ev_2485fbebf90a8c9def41e3637f9216808cdd3521c685f4251ea72ffdc0145fbb` |
| L12 | Seek-by-form assembly | `ev_291b99a8fc3f914b8e6cf10031fe5668eed50e6fd027def5eae1d3cdf056ce11` |
| L13 | Fast-find false / return | `ev_7a7dc832717b4848681259f75d011585b68598cdc029656666d36ca9ea80789e`, `ev_74a9de6a14af72de170b50d6a2bde96e24bc877d4fb8788237fc63aa5a66345c` |
| L14 | Parent/file selection assembly | `ev_54176aec722f8b0a6b5e5ddb2e301c40ee5faea7d300fbf428b7a9338996c1fb` |
| L15 | CELL coordinate lookup | `ev_8ec3f870d284267fb177b79bbc3d29fd4b4558722d7ae025b90f21b1d6b8c08b` |
| L16 | LAND lookup assembly | `ev_f7d336f1cd43883bfdd5b460228a43f63f73fc504adccad21a911b6c67e0d059` |
| L17 | CELL child admission | `ev_857d6cf11859c9c81d1ebba94a4c77ff3c2f86569285747be329592fa4fb0743` |
| L18 | Deferred world form loading | `ev_a699c879f05d0d16388a311194475d7cdf9392ae9b373aca26bebc9824312caa` |

SHA-256 manifest for files in the private directory:

| File | SHA-256 |
| --- | --- |
| `rea-evidence-bundle.json` | `7ab12be575d4a6dd1d3ee5725cfde03ea6f29490523f11c58eb8b560dc3c0075` |
| `rea-analysis-snapshot.json` | `b01f66c44e68a51833db7eb4cc7879d232ab304ed13ba5b72056788e34d53ad0` |
| `evidence-index.json` | `63f6fd9fa17e585722b71c84fb69e9e74c962ece38741f033ffbd51efaaee984` |
| `scan-land-source-ordinals.py` | `ebda72ed54e33d647818ed11f9900dddfdcbf095275fbdaf34e251df2dfcd5c8` |
| `source-ordinal-evidence.json` | `1b1493faf76f53827bc339023eac04a4951d00f275d35c5555f344afe785f072` |
| `five-master-plan.ndjson` | `a87587c1e7e3cea3548a704fbe89cd6119f4693ec3c400be5f1ddd6f64a2c40b` |
| `validate-supplier-events.py` | `b5f695c332b82e142831fb7263ab3b966806078ddc1c4371e59cd48f62be19af` |
| `supplier-event-validation.json` | `6bee54a592d97879c51e811345efa1ea5c42ff9b1a1849644051847c9f4751d2` |
| `build-release.log` | `17a5465793fc300067017f4af147ec36682bf7384f967418edc7c15745f3c72c` |
| `ctest-release.log` | `d1fa0a9a0b8e454a7a42a91f27881f9bf688af00c382d9883d083e3c3abaf1c4` |

The [next experiment](../experiments/land-source-file-selection.md) specifies
state, admission and payload observations needed to turn these conditional
static rules into a verified supplier policy.
