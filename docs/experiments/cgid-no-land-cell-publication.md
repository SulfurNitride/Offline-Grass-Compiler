# Experiment: native CGID behavior for an exterior CELL without LAND

Date: 2026-09-12. Status: bounded offline candidate identified; native
discriminator designed but not run on the current host.

## 2026-10-09 static advance

**Confirmed (derived static):** getter `0x2B6F80` can allocate and attach a
LAND object to an eligible exterior CELL when none is attached. Absence of
authored LAND is therefore not proof of a null loaded LAND. The
[REA follow-up](../research/rea-land-source-selection.md) also establishes
conditional inherited loading through parent policy and a separate default
allocation path. **Unknown:** which path these targets reach, actual
loaded-data contents and generation/publication. Retain this experiment's
runtime discriminator plus the selected-file/actual-read observations in the
[supplier experiment](land-source-file-selection.md); a true return alone
does not prove any record was read.

## Question and distinction

When an exterior loaded CELL has no LAND record, does Skyrim/NGIO publish a
CGID for that coordinate, omit it, or fail/skip generation? This differs from
a LAND that exists but selects zero grass types: the project planner has a
primary-LAND job for the latter and no LAND job for the former. No-LAND
publication behavior is **Unknown** and cannot be inferred from the project's
four-byte empty-CGID writer.

## Bounded stock candidate audit

**Confirmed (read-only two-master metadata scan):** with Skyrim.esm followed
by Update.esm, the bounded raw group/record audit found 17,061 winning
exterior CELL records, matching `offline_load_order_scan`'s
`physical-exterior=17061`, and 15,648 active LAND parent identities, matching
the primary-LAND planner's job count. After excluding deleted, persistent,
interior, out-of-grid, and coordinate-ambiguous CELLs, 1,353 unique ordinary
exterior CELLs across 35 worldspaces have no active LAND child. The audit
limits coordinates to NGIO's `-64..64` grid and does not treat a persistent
CELL sharing `(0,0)` with an ordinary CELL as a no-LAND output target.

A concrete paired candidate is RiftenWorld `skyrim.esm:016BB4`:

| Role | CELL | Coordinates | LAND | Offline project result |
| --- | --- | --- | --- | --- |
| Child-world no-LAND target | `skyrim.esm:042247` | `(42,-24)` | none in the two-master winning LAND set | no primary-LAND job |
| Adjacent positive control | `skyrim.esm:042244` | `(41,-24)` | `skyrim.esm:05DB5B` | 3 types, 5,934 instances, 190,419 bytes |
| Parentless-world no-LAND target | `skyrim.esm:01B44B` in CWTestHold `skyrim.esm:01B44A` | `(-8,0)` | none in the two-master winning LAND set | no primary-LAND job |

The control's project-generated document SHA-256 is
`42fbbf3cfb630f9b21afa30853c4a6f9ed199f4ff69bada30b50e08cf82a2318`.
This is an offline positive-control candidate, not evidence of a native file.
The Riften target CELL's winning record is supplied by Update.esm at byte offset
17,822,489 while retaining the `skyrim.esm:` master-space FormKey; the audit
decoded its XCLC and CELL flags but did not redistribute its payload.
The project's private generation diagnostic reports RiftenWorld's parent as
Tamriel `skyrim.esm:00003C`, so the Riften target can test possible runtime
LAND inheritance but cannot by itself guarantee a null loaded `cellLand`.
CWTestHold has no decoded worldspace parent; its no-LAND target is supplied by
Skyrim.esm at byte offset 210,137,417. The private generation diagnostic
SHA-256 is `590e4e8f33f4211d9d74b4af0d66fe870243dcac138fd489623c7316ab25a79d`.

The ignored audit script is
`.cache/session-2026-09-12/no-land-candidate-audit.py`, SHA-256
`7ab5ca5e6050553e74c5db072ec62b11cea369d2005185788c11702ff35b43e1`;
its private JSON result SHA-256 is
`c1d7be2e434d9e76ed6867cb7e23b8557ce565dc38c1bab41b8bd2902b07d157`.
It scans bounded 24-byte record/group headers, inflates compressed CELL
payloads, reads DATA/XCLC, resolves last record per raw FormID for this
two-full-master order, and excludes deleted LAND winners. The project's
production scanner group rules are at `offline/src/PluginScanner.cpp:31-110`
(local source SHA-256
`6397adbcefe051bc5c1dee31ff2349bfd5d070d9540b6d9fa24175d045a9dd18`);
the CELL decoder is at `offline/src/LandscapeRecords.cpp:279-332`
(local source SHA-256
`8555b5edd97e761b8a81bb63f1a462e45e63a1dac049854aab39e6c9cd556f5b`).
The ESM SHA-256 values are Skyrim
`2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107`
and Update
`c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`.
The audit is candidate selection, not a replacement for a native loaded-CELL
or writer observation.

**Confirmed (independent production-core check):** a bounded C++20 harness
used `ScanPlugin`, `ResolveWinningRecords`, `FormIdResolver`,
`ReadRecordPayload`, and `DecodeCellRecord` from the current core archive. It
reproduced exactly 17,061 exterior CELLs, 15,648 live LAND winners/parents,
17,001 ordinary coordinate buckets, and 1,353 unambiguous no-LAND candidates
across 35 worldspaces. It also confirmed the exact winning source/offset for
the Riften target (`Update.esm:17,822,489`), adjacent control
(`Skyrim.esm:207,866,061`), and CWTestHold target
(`Skyrim.esm:210,137,417`). The ignored harness source SHA-256 is
`80222289e3a574420c92dd2b0c1f58b29b5ccd1a2d023000c9a57a15886db00e`,
binary SHA-256 is
`32f15523160a405a0de1ccc70fb4a1453f7e3eafab67db5973409ed875131086`,
linked core archive SHA-256 is
`6296b0059c706f65d9d88ee06d95118647bd4732ed4a897f3d30a81eedc783d7`,
and private text output SHA-256 is
`cddb6065196058399fa4d8d4d0cba0372bebffee6d106054a9a7dd990d3ef958`.
This independently confirms authored record membership, not the native
loaded pointer or output policy. Reproduce against the same hashed inputs:

```bash
c++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror \
  -I offline/include \
  .cache/session-2026-09-12/no-land-core-check.cpp \
  build/offline-sep12/liboffline_grass_core.a -lz \
  -o .cache/session-2026-09-12/no-land-core-check
.cache/session-2026-09-12/no-land-core-check \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm'
```

**Confirmed (separate five-master production-core check):** a generic copy
of the same harness over Skyrim, Update, Dawnguard, HearthFires, and
Dragonborn reproduced 72,964 exterior CELL winners (the prior production
physical-index count), 52,183 live LAND winners (the generation job count),
and 52,181 distinct active LAND parents (the generation destination count).
Within `-64..64` it found 54,968 ordinary coordinate buckets and 20,529
unique, nonpersistent, nondeleted, noninterior, coordinate-unambiguous CELL
coordinates without a winning LAND child, across 43 worldspaces. The Riften
target remains no-LAND but its winning CELL record is now supplied by
HearthFires.esm at byte offset 2,773,016; CWTestHold and the adjacent Riften
control remain supplied by Skyrim.esm. This source-dependent change is why
the native capture must bind an exact load order.

The ignored generic harness source SHA-256 is
`ecd105a5fded70da4717bd8c3d2d769f074204cd55a33300f200dfe8976a8791`,
binary SHA-256 is
`e714d6bed08b641e02e14c3c30157b400797dd88bf4d0f1cd0b4c97fcf27cf4c`,
and private text output SHA-256 is
`ed40f826e390b1a407bf1bcc8803c961e8c3129cbbd37299bef3064eac113ca5`.
The linked core archive is the same SHA-256 pinned above. The added input
SHA-256 values are Dawnguard
`1bda804009a21228acf6b30aa6aa7a692b247ff8a0313fe9aa69b3617ed4a6c4`,
HearthFires
`ad4ca9f32c81e7ddd3e39ec95e03b07841f20712989e598778442ea69b6e6a97`,
and Dragonborn
`5f44f343552688c04f73bf83de58b90f70c7376b133fbbcb56b6fe33acf8778b`.
Run the generic harness with those five ordered ESM paths; it takes only
metadata and does not publish CGIDs. These counts do not prove that NGIO
schedules or Skyrim writes a CGID for each coordinate.

**Confirmed (parent-flag partition of the same candidates):** a follow-up
production-core harness decoded winning WRLD WNAM/PNAM records through
`offline/src/WorldspaceRecords.cpp:107-180` (local source SHA-256
`069709742a900c9dc9b43257f52da61bd695d4477219418626e5b77f06cfc08a`).
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:136-146`, names PNAM bit 0
`kUseLandData` (local source SHA-256
`491376573320542741fe116840316bdbfbddd086c3e049b42a02dec18dd300af`).
The exact partition is:

| Load order | No parent | Parent, UseLandData set | Parent, UseLandData clear | Total no-LAND candidates |
| --- | ---: | ---: | ---: | ---: |
| Skyrim + Update | 252 | 307 | 794 | 1,353 |
| Five base masters | 252 | 307 | 19,970 | 20,529 |

RiftenWorld's decoded parent flags are 119 (`0x77`, UseLandData set), and
CWTestHold has no decoded parent. A set bit makes parent LAND use plausible,
but this enum and offline record decode do not prove the loaded target's
`cellLand` pointer. A clear bit also does not prove a null pointer under every
engine fallback. The native experiment must observe both cases directly.
The related [LAND-present child-world experiment](cgid-child-world-land-selection.md)
keeps authored-child selection distinct from this missing-LAND fallback
question and pairs an adjacent RiftenWorld cell with the target below.

The ignored follow-up source SHA-256 is
`e5431c6556f60ebb11675d6d199a04edd78972b120932cc823b93e3867cf0bda`,
binary SHA-256 is
`6baca388702de3e7ba397e11932c9e4b322abd6fdc705ed6531ea6c89de4b594`,
and the two- and five-master private outputs have SHA-256
`3c86d017505e39192ff8a329026a4a089be56a4c8267a35b97c593955687eacf`
and `e234c206520807dcbfda03a576510859a5708247f143ecad90dc45e9a8813b3b`.
It links the same core archive and uses the same ordered ESMs pinned above.

**Confirmed (serialized WRLD DATA flag partition):** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:27-28`,
describes WRLD DATA as a one-byte flag field (local source SHA-256
`db09bed7a69694cddd6c270c5405477cb35fbb55da09b388d015ab2404bf2f87`).
The pinned CommonLib enum above names bit 4 `kNoLandscape` and bit 7
`kNoGrass` at `TESWorldSpace.h:124-134`. A separate read-only core harness
scanned those DATA subrecords for the same candidate CELLs:

| Load order | Flagged NoGrass | Flagged NoLandscape | Both flags | DATA missing |
| --- | ---: | ---: | ---: | ---: |
| Skyrim + Update, 1,353 no-LAND candidates | 115 | 16 | 0 | 0 |
| Five base masters, 20,529 no-LAND candidates | 10,540 | 10,441 | 10,425 | 0 |

Thus 9,989 five-master candidates lack the serialized NoGrass flag, but that
absence is not evidence of native CGID publication. RiftenWorld and
CWTestHold both have WRLD DATA value `1` (SmallWorld only), so neither
selected target carries NoGrass or NoLandscape. The flag names describe
authored data, not an observed native writer branch.

The ignored source SHA-256 is
`96d3e1b934bbdfaa95b5859a8005ca701c4df883a1ea81bf86e5aa652c961b2a`,
binary SHA-256 is
`10062c3fda27165c46300b0aab7be790f009a91fc9d5e35408db082cad4001e9`,
and the two/five private output SHA-256 values are
`183f2ce2c6b14a6a526e8cea48bbbf6352d0a1d2509a1062b4e91366eacf9e8b`
and `0be40006d3f1dfad0a907deac2742b6223861f66b24cd3e414065dadc9ab473a`.
It links the same core archive and reads only the pinned ESMs.

**Confirmed (conditional NGIO default-world join):** a fresh production-core
no-LAND audit retained the exact 1,353 two-master and 20,529 five-master
bounded candidate totals, then grouped winning WRLD EditorIDs and applied
the pinned NGIO-NG compiled `skip`/`only` defaults from the
[world/task scope experiment](ngio-worldspace-generation-scope.md). The
same `[-64,64]` grid bound is already part of this no-LAND candidate audit.

| Load order | Bounded no-LAND candidates | In default-skipped worlds | In conditionally selected worlds |
| --- | ---: | ---: | ---: |
| Skyrim + Update | 1,353 | 28 | 1,325 |
| Five base masters | 20,529 | 10,458 | 10,071 |

The skipped two-master cohort is 28 WindhelmPitWorldspace
(`skyrim.esm:0D45F0`) candidates. Five masters retain those 28, plus five
DLC01Boneyard (`dawnguard.esm:00528D`) and 10,425
DLC2ApocryphaWorld (`dragonborn.esm:01C0B2`) candidates. The winning
Apocrypha WRLD DATA flags are `147` (`NoGrass` and `NoLandscape` both set),
so these 10,425 account for the previously counted both-flagged no-LAND
candidates. The Boneyard and WindhelmPit winning flags are `2` and `3`,
respectively, with neither bit set. RiftenWorld and CWTestHold test targets
remain in conditionally selected worlds. These are authored in-grid CELL
candidates in worlds named
by a default filter, not captured runtime tasks or CGID saves; an active
INI can change world selection.

**Inference (conditional flag arithmetic):** subtracting the skipped
worlds' candidate flag counts from the complete flag partition above leaves
the same 115 NoGrass-flagged and 16 NoLandscape-flagged no-LAND candidates
in default-selected worlds under either stock order, with zero carrying
both flags. This arithmetic narrows a probe cohort; neither a clear nor a
set flag proves native publication or suppression.

The ignored production-core grouping harness is
`.cache/session-2026-09-12/no-land-ngio-scope-core-check.cpp` (SHA-256
`c76a7f854a74eb224af728e82bff4cdf9cb13c24865a6e0d55be5043108137d4`),
binary SHA-256
`f9b8f69d8f9f8c28916f34aa130654a644958131f8a1a1007cee26c14964a22b`,
and linked current core archive SHA-256
`a72b0d2601835efbfb05e5812b341d9df402cb4796c2706adac8e3780a68d62d`.
Its two/five private text output SHA-256 values are
`e26207b27393aca480909356f5032904404e1a439eb6d899cbd74f0edf7fad8d`
and `83254c7c265e47a196f37aad1861d4bd9bb8f776a4c07ef1a5fa9a8b5169d3cf`.
The ignored default-join script SHA-256 is
`9cecbe59fe971428f03dd78facf1cea2e000a761ed88cdd1972cc77cb6b6e28e`,
and its aggregate JSONL SHA-256 is
`ca0b16e101499304619eb764cea9170d32882e5eadd9c9750de2eae155610cfe`.
Reproduce with the same pinned source and ordered stock ESM bytes; the final
two/five private cell NDJSON streams are pinned in the
[scope experiment](ngio-worldspace-generation-scope.md):

```bash
c++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror \
  -I offline/include \
  .cache/session-2026-09-12/no-land-ngio-scope-core-check.cpp \
  build/offline-sep12/liboffline_grass_core.a -lz \
  -o .cache/session-2026-09-12/no-land-ngio-scope-core-check
.cache/session-2026-09-12/no-land-ngio-scope-core-check \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  > captures/private/sep12-no-land-ngio-scope-two-master.txt
.cache/session-2026-09-12/no-land-ngio-scope-core-check \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  'Skyrim Special Edition/Data/Dawnguard.esm' \
  'Skyrim Special Edition/Data/HearthFires.esm' \
  'Skyrim Special Edition/Data/Dragonborn.esm' \
  > captures/private/sep12-no-land-ngio-scope-five-master.txt
python3 .cache/session-2026-09-12/no-land-ngio-scope-aggregate.py \
  .cache/session-2026-09-12/NGIO-GrassControl-cae68b6.toml \
  captures/private/sep12-no-land-ngio-scope-two-master.txt \
  captures/private/sep12-no-land-ngio-scope-five-master.txt \
  captures/private/sep12-no-grass-gate/ngio-grid-two-master-resume.ndjson \
  captures/private/sep12-five-master-no-grass-optin/ngio-grid-five-master-preflight.ndjson \
  > .cache/session-2026-09-12/no-land-ngio-scope-aggregate.jsonl
```

No game executable runs.

## Native discriminator

At pinned NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:479-497,515-590` can mark an entire `uGrids`
neighborhood done after one selected task. The selected task looks up one CELL
and calls engine ID `40744` (`src/GidFileCache.cpp:633-650,657-737`; local
source SHA-256
`966be2c6b9fe831c93a854d25c9952b9ad773ac4f0709cf1452cb96a94f1e8d2`).
According to [ADR-0110](../decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md),
progress alone is not per-cell output evidence.

After the current native gate is independently reopened, use fresh isolated
prefixes and private capture roots with the exact two-master order. Capture
the actual NGIO `skip`/`only` strings and confirm that each target world is
admitted before interpreting an absent leaf; also record the initial
progress file, `.fail` counters, `MaxFailures`, and updating setting. First
pair the adjacent RiftenWorld cells to test whether the target inherits a
runtime LAND. If it does, use the parentless CWTestHold target as the
null-LAND discriminator, with the retained Tamriel `(2,-14)` nonempty target
rerun as an independent writer/control check. Require a native save event and
inspectable output for each positive control before interpreting an omitted
target. For every no-authored-LAND target, record the loaded CELL identity
and actual `cellLand` pointer (including null), whether the engine actually
evaluates that coordinate, selected-task coordinates,
`uGrids`, save-call entry/return and pathname, and final leaf state. A target
that is only marked done as a neighbor is inconclusive. Repeat in a second
fresh root, with exact runtime, NGIO, asset, settings, and load-order hashes.
Keep game-derived bytes only under ignored `captures/private/`.

The raw absence of a LAND child does not prove the loaded CELL has a null
`cellLand`: a parent-worldspace or other runtime fallback is not excluded by
this audit. If a target's pointer is non-null, identify its source and treat
that case as an inheritance/association observation rather than a null-LAND
publication discriminator. The stock CWTestHold parentlessness is an offline
decoder result, not a native pointer observation.

If the evaluated no-LAND target publishes a file, inspect its exact framing
and bytes before changing the planner. If it is evaluated and the native
writer demonstrably omits the leaf, record that controlled omission. A failed
lookup, skipped target evaluation, writer error, or missing positive control
is inconclusive. No outcome here automatically establishes behavior for
LAND-present/zero-type cells or collision-modified caches.
