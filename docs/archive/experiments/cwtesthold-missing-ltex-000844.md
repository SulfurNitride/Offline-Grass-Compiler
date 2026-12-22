# Experiment: CWTestHold LAND references missing LTEX 000844

Date: 2026-09-12. Status: exact offline source classification; native texture
fallback and output behavior unknown.

## Question

When a loaded LAND texture layer refers to a FormKey with no winning LTEX,
does the native grass path treat the layer as grassless, use a fallback LTEX,
or take another path? The project's current planner reports unresolved
texture layers and yields zero grass types for the affected stock cells; that
is an offline result, not a native observation.

## Bounded evidence

**Confirmed (project cell events):** the complete two-master project corpus
reports 101 unresolved texture layers in 37 LAND jobs. All 37 belong to
CWTestHold `skyrim.esm:01B44A`, have zero project grass types and instances,
and encode four-byte empty CGIDs under the explicit unverified-empty policy.
The complete five-master preflight has the exact same 37 job identities,
unresolved-layer counts, and assembly hashes. The two-master final private
NDJSON SHA-256 is
`1c2f2dacb308a0d03e802ec1dd66490192490ad844a6848eafd6acbeb6e0bea8`;
the five-master private NDJSON SHA-256 is
`6ec90c7565043b2bc642f6d9377d1585af36d899e028e29dee9f96981c63ccc7`.
These 37 empty leaves total 148 project bytes; native empty-leaf behavior is
separately [unverified](cgid-empty-cell-publication.md).

**Confirmed (production-core winner and effective-layer check):** a bounded
C++20 harness uses the project's `ScanPlugin`, `ResolveWinningRecords`,
`FormIdResolver`, `DecodeLandscapeRecord`, and
`BuildEffectiveLandscapeTextureLayout` APIs. It sees 39 live CWTestHold
LANDs and reproduces 37 affected LANDs / 101 effective missing layer slots
in either load order. All 101 resolve to one missing FormKey,
`skyrim.esm:000844`; the five-master winning-record set has no record of
any type for that FormKey. The two-master winner set also lacks it.
The first gate-validation planner increments its unresolved counter when a resolved
effective layer's LTEX FormKey is absent from its live LTEX map at
`offline/tools/CompilePlan.cpp:1585-1620` (that revision's source SHA-256
`a63f1b5109bfc867508846ff222149909327219865fdc67c08faa0861c92d061`).

The ignored harness source SHA-256 is
`ed1b062369c111b31020a17eb878adeeb2b8ec3c997b3c6025af72e295740dc3`,
binary SHA-256
`b886b2109a8e6f896b2a33d0913a1a523c0dd1d1d49f45ca9d272d75ea548ba3`,
and linked core archive SHA-256
`e9ed262ba1e17572a2b80b31712dcf72527d0a50a4a0233026edd11a691483ed`.
Its ignored private two- and five-master text outputs are byte-identical,
SHA-256 `df91ca23c659356ec1dd77106472d9d4427925b5060bb9135a442eabd0c0e29b`.
The stock ESM hashes are pinned in the
[five-master experiment](five-master-land-destination-collisions.md).

Reproduce from the repository root with the exact stock ESMs:

```bash
c++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror \
  -I offline/include \
  .cache/session-2026-09-12/unresolved-texture-core-check.cpp \
  build/offline-sep12/liboffline_grass_core.a -lz \
  -o .cache/session-2026-09-12/unresolved-texture-core-check
.cache/session-2026-09-12/unresolved-texture-core-check \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm'
```

The ignored harness is an audit aid, not a product component or external
TES parser. It prints only record identities and counts; it does not copy
game record payloads into the repository.

## Publication gate validation

**Confirmed (first gate-validation Release preflight):** that CLI refuses jobs with
unresolved effective LTEX layers by default, before preparing output. The
specific `--allow-unverified-missing-ltex` flag retains the historical
project interpretation for controlled comparison; it does not establish
native fallback. See [ADR-0112](../decisions/0112-gate-unresolved-land-texture-output.md).
That gate-validation Release CLI SHA-256 was
`13fe3bdaf5570984b031b6be985d469a0ca6272a1cc0a0aa97ffa0450cc39c29`;
the source gate is at `offline/tools/CompilePlan.cpp:2587-2610` with the
source hash above.

| Ordered inputs and opt-ins beyond empty-CGID | Policy failures | Other failures | Output |
| --- | ---: | ---: | --- |
| Two masters, neither NoGrass nor missing-LTEX opt-in | 37 missing LTEX + 8 NoGrass | 0 | 0 files, no Grass directory |
| Two masters, NoGrass opt-in only | 37 missing LTEX | 0 | 0 files, no Grass directory |
| Two masters, missing-LTEX opt-in only | 8 NoGrass | 0 | 0 files, no Grass directory |
| Two masters, all three explicit policy opt-ins, `--resume-identical` | 0 | 0 | 15,648 files / 438,678,257 bytes reused exactly |
| Five masters, neither additional opt-in | 37 missing LTEX + 8 NoGrass | 2 duplicate destinations | 0 files, no Grass directory |
| Five masters, all three explicit policy opt-ins | 0 | 2 duplicate destinations | 0 files, no Grass directory |

In row order, the ignored private NDJSON SHA-256 values are
`0f3cb239ec6a500a55b7f1e8ce2e1602103f861236475ae0a7f559994df90d4c`,
`da5591edec2b737a6b08113411d2042fb6aab43737279e706c4c2d13910564e9`,
`9b9a9ddd6f43178a567d920b8d7990dd66cc22efb3a88cf98cc0fd69abf3b4d9`,
`dbd30e5ad6f1cd018021d3ed33eb5b74e40fb07b416f4eef8fc1b063b3163990`,
`03b799cb249079fbe11cf32f4a00525e36936d8aafd1e8f242ec3f771fb856d6`,
and `61ec9ddad9071cef9a70c496a7dd3dfedcb09f3889c504b40ede25ae0e6c70c9`.
The Release portable CTest suite passed 60/60; the opt-in current-host suite
passed 61/61; ASan/UBSan portable passed 60/60. Their ignored log SHA-256
values are `da6b54c59a33d9069dce133fe78c261acdf4a8bc8054992790c6fe07541c656d`,
`a2f98ebe3ebf9a15d7c0a0d5b5a8b4de6db41d4f331bffa80e00f7a4bd556602`,
and `6560246f6bc3b608d60547efbe8b4bd8b6e515e225652f98832bf5b1417ab993`.

**Confirmed (explicit unsupported FormKeys):** the subsequent CLI cell events
report both `unresolved_texture_layers` and the distinct
`unresolved_texture_form_keys` array. In a fresh full two-master refusal, all
37 policy-failed cells listed exactly `["skyrim.esm:000844"]`, the slot counts
still summed to 101, and all other 15,611 cells had an empty array. There
were zero files attempted or published and no created Grass directory.
The ignored private NDJSON SHA-256 is
`064ada6c63cb3f9ec5815f2f07045762ce67d9ddbe6c65707708c400e726df5d`.
With all three opt-ins, a final existing-corpus resume again reused all
15,648 leaves / 438,678,257 bytes with zero writes (private NDJSON SHA-256
`e42c84f028db7b1a324bed85fefe94bd3ae370db86b00f3bd6d87162e36ae92d`).
At that diagnostic revision, `CompilePlan.cpp` source and Release CLI SHA-256 values were
`8c95b2031d59d14222b28b2356a96fc7b51a1655eda8d03e9fec8cbc4cf38125`
and `9329c4f34c20517db599d61948adcf23efd8ecee341f5a17da539fac1259cd0c`.
The final five-master all-opt-ins preflight still refused only the two
duplicate destinations with zero writes; its 37 affected cell events also
listed only `skyrim.esm:000844` (private NDJSON SHA-256
`2d3da2d67b8503978b72515ba4b82e76a49ba0c16913dbac668e00ba1c01d5ef`).
After this final diagnostic revision, the Release portable, opt-in current-host,
and ASan/UBSan portable suites passed 60/60, 61/61, and 60/60. Their ignored
CTest log SHA-256 values are
`22346d7ee6574767d12c9b0df7384c7253cc5efe87b082f03598c30463871ef6`,
`d7192c239467deb829809492fa7a81470403a486dce4ed4d3afd9d9bfafcace8`,
and `4cb8d897cc7a401d0cc438e637abb5ac999d2670bf52d4616b0d4be2766babb6`.

**Confirmed (portable end-to-end safety regression):** a new test derives
controlled variants from the repository's identity-bound, project-authored v3
LAND fixture (baseline SHA-256
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`).
It changes one BTXT reference in LAND `500000` from an existing LTEX to an
absent synthetic FormKey. With only the empty-CGID opt-in, the CLI reports
one `unverified-missing-ltex-policy` failure, 12 blocked jobs, the exact
missing FormKey and slot count in the cell event, and no Grass directory.
With the missing-LTEX opt-in as well, it publishes 13 four-byte project
leaves / 52 bytes. A separate variant removes the WRLD DATA tag; all 13
jobs then report `missing-worldspace-data-flags` and publish nothing despite
all three policy opt-ins. The synthetic test establishes project preflight
behavior, not a native fallback or native empty-leaf decision.
The same test builds a separate one-GRAS, one-LTEX, one-LAND project plugin
and a synthetic NiNode/BSTriShape model. Its unflagged control publishes one
nonempty 131,508-byte CGID with 4,096 project instances. Changing only WRLD
DATA to bit 7 (`NoGrass`) retains the assembly hash but refuses publication
with no Grass directory. The NoGrass-specific opt-in publishes bytes exactly
equal to the unflagged control. The model construction follows the existing
`offline/tests/NifGeometryTests.cpp:80-231` fixture seam (source SHA-256
`604bc2759f63417c2331557d28da46fa8bf928154228133237568f7e87c26094`).
These are project behavior checks, not native NoGrass semantics.

The integration test at this revision is
`offline/tests/CompilePlanPublicationGateIntegration.py` (SHA-256
`a11512e7759de719962bddf0e5798431543edad9fbe522b8487d41b169f46938`);
the fixture generator source SHA-256 is
`d844f66b13dd6e1aaaa28400f5c655a496674defa0340576a5acc0cf9e5e5708`.
The test is registered in `offline/CMakeLists.txt` (SHA-256
`a7625c4c94fe23264257e26ed6b0feb647400d3add27b33cb68e288d773cf9ee`).
At the initial portable test revision, the Release, opt-in current-host, and
ASan/UBSan suites passed 61/61, 62/62, and 61/61. Those ignored CTest log
SHA-256 values are
`11b8b6296a72b7c9601c8459babf312bf84437538997ffe9970509ca2314489a`,
`0c10c1d4ab964f6ec7aac662f2fe127ed9db8d34561871a6d50ddb5535f5dca9`,
and `b443ce63cb5790665134d898b150f51c2858c5c45a64640eb499234453f3b723`.
The subsequent worldspace-scope event assertion retains those synthetic
publication cases and passes the same 61/62/61 profile; the current test
source and latest log hashes are pinned in the
[scope experiment](ngio-worldspace-generation-scope.md).

## Native discriminator

One bounded target is CWTestHold CELL `skyrim.esm:01B4D2` at `(-2,-3)`,
LAND `skyrim.esm:01E6D0`, with one missing effective layer slot and no
project grass instances. Under an exact pinned runtime/load order, capture
the loaded LAND texture link, resolved LTEX pointer or fallback, grass-type
selection, active NGIO worldspace filter/grid admission, prior progress/`.fail`
state, selected task coordinate, per-leaf writer call/return, and
fresh final file state. A nonempty Tamriel target is a writer-positive
control. Repeat the run and do not infer a per-cell save from NGIO progress
alone ([ADR-0110](../decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md)).
Keep game-derived captures under ignored `captures/private/`.

**Unknown:** whether native resolution supplies a fallback for `000844`,
whether that changes grass-type selection, and whether the native writer
creates a four-byte empty leaf for this target.
