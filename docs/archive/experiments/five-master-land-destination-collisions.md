# Experiment: five-master LAND-to-CGID destination collisions

Date: 2026-09-12. Status: offline preflight confirmed; native LAND association
unresolved.


## 2026-12-17 native result

**Confirmed (size and instance count):** both stock sweeps in
[engine-reference-sweep](../../experiments/engine-reference-sweep.md) wrote a 1,715-byte,
46-instance `Tamrielx-044y0037.cgid`. That is the assembly of Dawnguard LAND
`skyrim.esm:222222`, so the engine used the Dawnguard LAND. For (-43,36) both
candidates are empty and the engine wrote no leaf. Picking the winner
automatically still waits on a general precedence rule. Two pairs are not
enough to separate "later file wins" from other explanations.

## 2026-10-09 static advance

**Confirmed (derived static):** dispatch loads into the CELL-associated LAND;
the real loader can update that object's identity/source list. Ordinary
deferred terrain loading seeks its current FormID in the last source-list
file. Admission gates, existing forms and object state intervene before this
choice, so serialized order still does not prove either native supplier.
The reader also has successful no-read paths. See the
[REA follow-up](../research/rea-land-source-selection.md) and
[supplier experiment](land-source-file-selection.md).

**Confirmed (new compiler diagnostic):** ordinary five-master planning now
emits two `land-supplier-conflict` events among 52,183 jobs. Independent
raw-header validation matches every field of all four LAND candidates and
both winning CELL sources; all five plugin hashes/sizes agree. Exact current
source/binary/event hashes and rebuilt 61/61 test evidence are in the report.
The diagnostic does not select a supplier; duplicate publication remains
refused. Source/build pins in the older sections below describe those earlier
measurements.

## Question

Can the five base masters produce one unambiguous primary-LAND CGID per
worldspace coordinate from the current planner, and if not, which LAND does
the native loaded CELL actually use?

## Controlled offline result

**Confirmed:** two `--compile-base-land` diagnostic runs over ordered
Skyrim.esm, Update.esm, Dawnguard.esm, HearthFires.esm, and Dragonborn.esm
returned 52,183 byte-identical cell rows with 52,183 ready placements,
110,357,625 candidates, and 19,517,021 instances. The byte-concatenated
cell-row SHA-256 is
`788a68f5186759acc684f219acf88bc0d8c1f0369e64e8596e398e2e44c58a46`.
Readiness here means that each individual winning LAND has a computed
primary-terrain placement; it does not prove a one-to-one file namespace.

**Confirmed (fail-closed generation preflight):** with the same ESM order,
Meshes1/Meshes0 asset order, and explicit unverified-empty opt-in, all 30
encountered GRAS model geometry events resolved. Two pairs of distinct
winning LAND records attach to the same CELL and CGID leaf:

| CELL and leaf | First LAND (instances, bytes) | Second LAND (instances, bytes) |
| --- | --- | --- |
| `skyrim.esm:0018FD`, `Tamrielx-043y0036.cgid` | `skyrim.esm:0179DB` (0, 4) | `skyrim.esm:0028FD` (0, 4) |
| `skyrim.esm:0018DF`, `Tamrielx-044y0037.cgid` | `skyrim.esm:222222` (46, 1,715) | `skyrim.esm:0028DF` (0, 4) |

All four individual assemblies were ready. The two second LANDs received
`duplicate-destination`; the first entries and other 52,179 jobs were
`blocked-preflight`. The CLI returned nonzero, attempted/published zero files,
and did not create the output `Grass` directory. The second conflict cannot
be resolved by treating the encodings as interchangeable: one candidate has
46 instances and the other has zero. The current preflight now names both
LAND FormKeys in each error; it still refuses to choose either.

**Confirmed (read-only raw plugin group scan):** the `0028FD` and `0028DF`
LAND records occur in Skyrim.esm at byte offsets 150,125,096 and 150,093,112.
The `0179DB` and `222222` LAND records occur in Dawnguard.esm at byte offsets
8,197,443 and 8,122,183. All four carry record flags `0x00040000` and sit
inside group type 9 under worldspace `00003C` and their respective CELL group
labels `0018FD`/`0018DF`. The parser's group-context rules are in
`offline/src/PluginScanner.cpp:31-110`, local source SHA-256
`6397adbcefe051bc5c1dee31ff2349bfd5d070d9540b6d9fa24175d045a9dd18`.
The Dawnguard records use source-encoded master-space FormIDs, so their
resolved FormKeys print with a `skyrim.esm:` prefix despite their source file.
No LAND with those two IDs occurs in the Skyrim.esm byte scan. This is record
provenance, not evidence that a later source record replaces an earlier
different-ID LAND in the loaded CELL.

**Confirmed (same bounded raw-record scan, CELL override headers):** the
original CELL `0018DF` is at Skyrim.esm offset 150,091,960; Dawnguard.esm
overrides that same master-space FormID at offset 8,121,730, immediately
before its type-9 child LAND `222222` at 8,122,183. The original CELL
`0018FD` is at Skyrim.esm offset 150,123,944; Update.esm overrides it at
11,149,504; Dawnguard.esm overrides it again at 8,196,781, immediately
before child LAND `0179DB` at 8,197,443. Skyrim.esm's original type-9 LANDs
are at the offsets above. All these CELL records have worldspace context
`00003C`; the Dawnguard CELL records carry compressed flag `0x00040000`.
The read-only scan used the bounded 24-byte record/group header rules in
`offline/src/PluginScanner.cpp:31-110` at the SHA-256 pinned above and the
five exact ESMs pinned below. It did not decompress or mutate records.
**Inference:** the Dawnguard authoring pairs each new LAND with its override
CELL. **Unknown:** the loaded CELL's active `cellLand` pointer and whether
the loader ignores, replaces, or otherwise handles the older distinct-ID
LAND. This evidence still cannot choose the published file bytes.

At the earlier audited revision, the planner enumerates every nondeleted winning LAND at
`offline/tools/CompilePlan.cpp:1551-1567` and rejects a repeated folded
filename at `offline/tools/CompilePlan.cpp:2571-2600`. That revision's local source
SHA-256 is
`7500f1964d7c30b83278571263ce88d0579a8b8c2170681b83e1ee53d6d864a7`;
the rebuilt Release CLI SHA-256 is
`f1099978caad60743af91f38bbc8a8671bb70ab47f1a152657999cc58154f9f2`.
This is an explicit unsupported association, not a valid four-file output.

**Confirmed (supplier diagnostic rerun):** the destination map now keeps the
first job index, allowing both error messages to name the actual supplying
plugins: `Dawnguard.esm` for `0179DB`/`222222` and `Skyrim.esm` for
`0028FD`/`0028DF`. A fresh full preflight again found 52,183 jobs, 52,181
unique destination names, two duplicate failures, 52,181 blocked jobs, and
zero attempted or published files; its output `Grass` directory was not
created. The private NDJSON SHA-256 is
`55a26ce4c128715cc8d24a53b79a9fbab445bff0526ae83f1504d7c1f89f932f`.
Every one of the 52,183 cell-event dictionaries matches the earlier private
preflight after removing the intentionally changed `publication_error` field;
the earlier complete NDJSON SHA-256 is
`b8dece9f8e9e054b0ee147f91789207ca9ac98d9c7a54828db6cf9317ae845b0`.
The updated Release portable suite passed 60/60; its ignored CTest log
SHA-256 is
`7571056b2fec2dbeb12c26d5300393e347293a5eee30eb8b6d4c9075c4b52c89`.
This improves provenance reporting without selecting a LAND.

**Confirmed (conditional assembled-row arithmetic):** the 52,183 ready jobs
sum to 629,108,064 encoded bytes and include 45,096 zero-type jobs. Grouping
the private cell rows by folded worldspace editor ID and `(x,y)` gives 52,181
destinations, matching the preflight. The two documents for `(-43,36)` are
identical four-byte outputs, each SHA-256
`df3f619804a92fdb4057192dc43dd748ea778adc52bc498ce80524c014b81119`.
For `(-44,37)`, the 1,715-byte / 46-instance candidate SHA-256 is
`60c2dc12075058e25660eb96642ab71226cc3da8669180fbc711871f3ea8cb92`,
while the other is the same four-byte empty document. If one merely totals
one candidate per destination, the all-empty choice at `(-44,37)` yields
629,106,345 bytes and 45,095 empty leaves; the 46-instance choice yields
629,108,056 bytes and 45,094 empty leaves. The byte difference is 1,711.
These are **conditional offline totals**, not a native winner choice, valid
five-master publication, or evidence that Skyrim writes empty leaves.

**Confirmed (sanitized conflict path):** the separately built
ASan/UBSan `offline_compile_plan` (SHA-256
`2b527258258d9c63726e6bfd6dc2a57ecbedaf86812c7d764253140358624d68`)
ran the same five-master no-write preflight with leak detection and
halt-on-error enabled. All 52,183 cell-event dictionaries matched the Release
run exactly, including both supplier errors; the preflight again found two
duplicates, 52,181 blocked jobs, zero attempted/published files, and no
created `Grass` directory. Its private NDJSON SHA-256 is
`a2f547672bead324f027434d6c9323151766de6c3bef02b76315ed7f41f3e6fe`.
The process exited 1 for the expected destination conflict, with empty
sanitizer stderr. This checks the exercised offline conflict path, not native
LAND selection.

**Confirmed (pinned NGIO-NG source):** commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:633-650,657-713`, obtains one `TESObjectCELL*` by
worldspace and coordinates before invoking the native grass path. Its
`src/GidFileCache.cpp` local SHA-256 is
`966be2c6b9fe831c93a854d25c9952b9ad773ac4f0709cf1452cb96a94f1e8d2`.
**Inference:** a native scheduling task targets one loaded CELL at each
coordinate; this source does not identify which of two LAND records becomes
that CELL's active loaded LAND. It does not justify selecting by FormID, input
order, nonempty count, or a guessed override rule.

**Confirmed (corroborating pinned source layout):** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESObjectCELL.h:222-227`, declares one `cellLand` pointer in
CELL runtime data (local source SHA-256
`998a408b7880934703a41b292fe4f361c6a4607bbf8d5454d5e2df28cc6a1515`).
NGIO-NG at the commit above also obtains a single `TESObjectLAND*` from a
`TESObjectCELL*` through Address Library ID 18970 in
`src/DistantGrass.cpp:1116-1123` (local SHA-256
`c41a85959924e0fffb06a58dee6777f0b06bf59a232e3e5d02f9f9d06d396c07`).
These declarations and call sites corroborate a one-pointer target; neither
establishes which source LAND is loaded for the two ambiguous CELLs.

**Confirmed (pinned xEdit tooling, limited scope):** xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`whatsnew.md:2324-2326`, says its add-record UI treats LAND as a single record
per CELL. Its `Build/Edit Scripts/Worldspace copy landscape.pas:20-34`
searches temporary child group 9 and returns the first LAND encountered.
The local file SHA-256 values are
`71a6256a7ebdc3ebf3ba3f3b158ee7f1471cbd32b91c9f47d4d8d0437bcdcb92`
and `5488c925cfa8eb1438cf1ca829ef4b2b5d9a5546523e8d785f4ba2ac52145701`,
respectively. This corroborates that multiple distinct LAND IDs per CELL
are an exceptional input for tooling. A UI/script selection rule is not a
Skyrim loader rule and cannot choose a CGID payload here.

The ESM SHA-256 values are Skyrim.esm
`2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107`,
Update.esm `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`,
Dawnguard.esm `1bda804009a21228acf6b30aa6aa7a692b247ff8a0313fe9aa69b3617ed4a6c4`,
HearthFires.esm `ad4ca9f32c81e7ddd3e39ec95e03b07841f20712989e598778442ea69b6e6a97`,
and Dragonborn.esm `5f44f343552688c04f73bf83de58b90f70c7376b133fbbcb56b6fe33acf8778b`.
The asset SHA-256 values are Meshes1
`49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880`
and Meshes0 `3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d`.
All game-derived NDJSON remains under ignored `captures/private/`.

Reproduce with a fresh absolute private output path. Exit status 1 and no
created Grass directory are the expected safe result:

```bash
build/offline-sep12/offline_compile_plan \
  --generate-grass "$PWD/captures/private/sep12-five-master-generated/Grass" \
  --allow-unverified-empty-cgid \
  --allow-unverified-no-grass-worldspace \
  --allow-unverified-missing-ltex \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes1.bsa' \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes0.bsa' \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  'Skyrim Special Edition/Data/Dawnguard.esm' \
  'Skyrim Special Edition/Data/HearthFires.esm' \
  'Skyrim Special Edition/Data/Dragonborn.esm' \
  > captures/private/sep12-five-master-generated/generation-diagnostic.ndjson
```

## Native discriminator and decision rule

**Unknown:** which LAND, if either, the native loaded CELL uses at these two
coordinates. Before enabling five-master publication, capture the loaded
CELL's LAND pointer and source FormKey for each coordinate in a controlled
isolated run, along with the native save filename and completion state. Bind
the capture to the exact runtime, load order, and source file digests; retain
raw bytes only in `captures/private/`. A repeat capture should show the same
mapping. Then update the planner to select only the observed effective LAND
under a reviewed general rule, or keep these cells refused when the rule
cannot be established. Do not select a convenient zero/nonzero candidate or
allow a run to publish one conflicting file by insertion order. The current
host's separate runtime prerequisites and native launch gate remain closed.
Tamriel and both conflict coordinates lie in the pinned default-selected
world and direct task square, but capture the actual `skip`/`only` settings,
prior progress/`.fail` state and selected-task identity before treating an
absent save as evidence.

Capture the `cellLand` pointer identity at the actual selected NGIO/engine
generation call, or at the per-leaf save event, and compare it with both
resolved candidate LAND objects and their `GetSaveParentCell()` identity.
NGIO's pinned `src/GidFileCache.cpp:553-590` can mark a neighborhood's
coordinates done after only one selected task, so a progress entry for either
conflict does not prove that coordinate's own task or writer ran. Record
`uGrids`, selected-task coordinates, and per-leaf events as required by
[ADR-0110](../decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md).
