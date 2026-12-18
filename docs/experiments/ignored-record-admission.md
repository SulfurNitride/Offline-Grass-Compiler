# Experiment: ignored-record admission and control-record boundaries

Date: 2026-10-09. Status: native static rule and compiler synthetic controls
confirmed; native synthetic edge cases unexecuted.

## Question and evidence

Does an ordinary record carrying serialized Ignored `0x1000` participate in
winner resolution, and can the compiler exclude it while retaining exact
physical-record provenance?

**Confirmed (derived static):** with its skip-ignored argument true,
`SeekNextForm` at RVA `0x1C7D30` skips ordinary headers with raw `0x1000`,
advancing by the record payload length plus its 24-byte header. Initialized
`GRUP` and `TOFT` tags take separate control paths. Main file loader
`0x1BB6C0` and LAND child loader `0x2BF6F0` use the true argument. Native
header decoder `0x1C9A20` performs FormID translation before this skip.
The [REA report](../research/rea-record-admission-and-world-index.md)
contains the image identity, decisive native evidence IDs and artifact
hashes. No runtime observation is implied by this trace.

**Confirmed (pinned format source):** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` reads
[raw flags at header offset 8](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Core/Plugins/Binary/Headers/MajorRecordHeader.cs#L59-L68)
and declares [PartialForm `0x4000`, Deleted `0x20`, and Ignored `0x1000`](https://github.com/Mutagen-Modding/Mutagen/blob/8c353751dfe442d5bfa943f142543a2416b624e8/Mutagen.Bethesda.Core/Plugins/Internals/Constants.cs#L16-L19).
Raw PartialForm is not the runtime Temporary flag merely because both use
bit 14 in their respective representations; the pinned CELL/WRLD and
runtime declarations are cited in
[ADR 0117](../decisions/0117-ignore-record-admission-and-toft-refusal.md).

## Implemented compiler controls

**Confirmed (reproducible synthetic tests):**
[TestIgnoredRecordResolution](../../offline/tests/PackedInstanceTests.cpp#L4575-L4680)
exercises these independent cases:

| Input sequence | Required compiler result |
| --- | --- |
| Live form, later ignored override | Earlier live winner retained. |
| Live form, later ignored-plus-deleted override | Earlier live winner retained. |
| Ignored-only live or deleted record | No winner created. |
| Admitted form, same-file ignored repeat | Earlier record index retained. |
| Admitted form, ignored override, later valid override | Later valid record wins. |
| Deleted form, later ignored live record | Deleted winner retained. |
| Same-file live form, later admitted deleted record | Existing last-admitted deletion behavior retained. |
| Ignored ordinary record with an out-of-range raw source index | Omitted before the compiler's own FormID resolution. |
| Physical live and ignored records in a scanner input | Both retained with original indexes, flags and offsets; only admitted form becomes a winner. |
| TOFT with flags zero or `0x1000` | Explicit unsupported-control error before ordinary filtering or winner resolution. |

The out-of-range-index control establishes the compiler's boundary only. Because
native FormID translation precedes the ignored test, it does not establish
native equivalence for malformed encoded IDs or header errors.

**Confirmed (end-to-end synthetic control):**
[the publication integration test](../../offline/tests/CompilePlanPublicationGateIntegration.py#L407-L433)
adds an ignored-plus-deleted CELL override and an ignored-only different-ID
LAND. The original CELL coordinates `(0,5)` and LAND `000C00` remain the
single planned job. With the existing explicit empty-CGID opt-in, generation
publishes one four-byte leaf and emits no LAND supplier conflict. The other
supplier fixtures now use valid uncompressed/compressed LAND records, with
raw flags `0`/`0x40000`, instead of using Ignored or PartialForm as arbitrary
provenance markers.

The targeted rebuilt core and publication CTests passed 2/2. The complete
Release rebuild then passed 61/61 portable CTests in 18.20 seconds; all 52,533
stock planning events match the preceding pass apart from elapsed/ETA fields.
Reproduce the targeted checks:

```bash
cmake --build build/offline-sep12 --target offline_grass_core_tests offline_compile_plan --parallel 4
ctest --test-dir build/offline-sep12 -R '^(offline_grass_core_tests|offline_compile_plan_publication_gate_integration)$' --output-on-failure --no-tests=error
```

## Stock-input control

**Confirmed (bounded physical scan):** the ordered Skyrim.esm, Update.esm,
Dawnguard.esm, HearthFires.esm and Dragonborn.esm inputs contain zero ordinary
Ignored records and zero TOFT records across 1,178,548 physical records.
The [admission report](../research/rea-record-admission-and-world-index.md)
pins this audit and separately records stock semantic rerun results. Absence
of the discriminator in stock inputs cannot validate ignored-record behavior
for arbitrary mods.

## Native follow-up

**Hypothesis:** isolated project-authored ordinary forms reproduce the
admission outcomes above when the measured native loaders pass true.
Capture an original/ignored override pair, ignored-plus-deleted pair,
ignored-only form, same-file ignored repeat, and later valid override.
Use distinguishable CELL coordinates or LAND data and a matched nonignored
control rather than relying only on equal empty grass outputs.

Record raw header identity/offset/flags, the decoder's translated FormID,
the skip argument and selected branch, and whether the record reaches
dispatch. For CELL/LAND cases also record the attached object and ordered
source list before/after dispatch, then the selected source and actual terrain
read as specified by the
[LAND supplier experiment](land-source-file-selection.md).

**Acceptance:** bind each skipped/admitted record to the exact source header
and its observed native transition. Keep malformed ignored IDs as a separate
validation experiment, since decoder errors may precede the skip. Keep TOFT
unsupported until its stream-control transitions and a corresponding parser
model are established; a flag-name comparison or ordinary-form test cannot
admit it.

**Unknown:** these native synthetic outcomes, malformed-header behavior,
complete TOFT handling, and general raw-to-runtime flag conversion. No game
or native synthetic probe was launched for this change. Retain all generated
native captures and proprietary content only under ignored `captures/private/`.
