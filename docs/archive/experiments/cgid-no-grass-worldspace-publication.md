# Experiment: nonempty CGIDs in worldspaces flagged NoGrass

Date: 2026-09-12. Status: offline conflict confirmed; native writer policy
unknown; publication gated by default.


## 2026-12-17 runtime result

**Confirmed (runtime, stock engine + NGIO-NG 1.6.4):** the
[engine reference sweep](../../experiments/engine-reference-sweep.md) logged 21 visited tile
centres in WhiterunWorld (WRLD DATA `0x89`) and wrote no leaf. Nor did it write
one in LabyrinthianWorld03 (`0xC3`), even though the compiler assembles
nonempty grass for 7 and 1 cells there. The compiler now omits NoGrass-world
leaves by default, with status `omitted-native-no-grass`.
`--allow-unverified-no-grass-worldspace` still forces them.

## 2026-10-09 static advance

**Confirmed (derived static):** a CELL transition reads WRLD NoGrass through
`0x307750`, negates it, and calls setter `0x2034D0`; a false request clears
global grass manager `+0x88`. Generation in `0x201610` is gated by that
state. This is not a direct WRLD-bit test for each generated CELL; actual
transition/scheduling context and NGIO patches remain **Unknown**. Record
manager state at the target generation call before interpreting missing or
present output. See the [REA report](../research/rea-skyrim-static-recovery.md)
and [follow-up controls](rea-derived-texture-and-publication.md).

## Question

Does Skyrim/NGIO generate and save a nonempty grass cache for a CELL whose
winning WRLD DATA has the `NoGrass` bit, even if the authored LAND and the
project's primary-terrain placement contain grass? The serialized bit is not
itself evidence of the native engine's cache-writer branch.

## Pinned source and offline observation

**Confirmed (source):** Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace.xml:27-28`,
describes WRLD DATA as a one-byte flag field. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:124-134`, names bit 7 `kNoGrass` and bit 4
`kNoLandscape`. Neither source states how engine ID `40744` handles the bit
when writing CGIDs. The local pinned files have SHA-256
`db09bed7a69694cddd6c270c5405477cb35fbb55da09b388d015ab2404bf2f87`
and `491376573320542741fe116840316bdbfbddd086c3e049b42a02dec18dd300af`
respectively.

**Confirmed (production-core scan and generation):** both the two-master
Skyrim.esm/Update.esm order and the five-master base order have eight
nonempty primary-LAND jobs in worldspaces whose winning WRLD DATA contains
bit 7: seven in WhiterunWorld (DATA `137`) and one in
LabyrinthianWorld03 (DATA `195`). All eight have identical logical
assemblies across the two load orders: 21 grass-type entries, 18,010
instances, and 579,696 encoded bytes total. The largest bounded target is
WhiterunWorld `skyrim.esm:01A26F`, CELL `skyrim.esm:01A27E`, LAND
`skyrim.esm:038406`, with 8,308 project instances and a 266,940-byte
project CGID. These are authored/offline results, not native save events.
Including zero-type jobs, the two-master `NoGrass` cohort has 15 jobs (seven
empty, 579,724 total project bytes); the five-master cohort has 166 jobs
(158 empty, 580,328 total project bytes). The nonempty eight and their
579,696 bytes are unchanged between the two orders. The separate
`NoLandscape` bit occurs in no two-master LAND job and in 122 five-master
LAND jobs, all zero-type under project assembly. Empty-job publication
remains governed by its own unverified policy.

Two distinct parent-policy candidates should be kept separate:

| Child target | Coordinates | WRLD DATA | Parent PNAM | Child project instances | Same-coordinate Tamriel project control |
| --- | --- | --- | --- | ---: | --- |
| WhiterunWorld CELL `skyrim.esm:01A27E`, LAND `038406` | `(4,-1)` | `137` (`NoGrass`) | `127` (`UseLandData` set) | 8,308 | CELL `skyrim.esm:0095DD`, LAND `00A5DD`, 1,624 instances |
| LabyrinthianWorld03 CELL `skyrim.esm:01CEC9`, LAND `01D67D` | `(-6,9)` | `195` (`NoGrass`) | `20` (`UseLandData` clear) | 31 | CELL `skyrim.esm:009480`, LAND `00A480`, 25 instances |

The controls are project assemblies in the same two-master private corpus,
not proof of loaded parent LAND inheritance or native CGID publication.
The `UseLandData` name and bit-0 placement come from the same pinned
CommonLibSSE-NG commit, `TESWorldSpace.h:136-146`.

**Confirmed (independent flag join):** a separate read-only production-core
WRLD exporter (`.cache/session-2026-09-12/worldspace-flags-core-export.cpp`,
SHA-256 `68825d36de1e445e962758f702ae9f0c2f306657cd1361d0e155e4081e65d705`;
binary `3265317a67b3248be2815f1f054faf8a5b1aca19a7a089fbf741e43d4b3806a9`)
reported the winning flags for 38 two-master and 49 five-master WRLDs. The
private TSV SHA-256 values are
`d8dbb4e8b611804e47a1ba24bbe986959e4a49787d88940f51807de4d51129a4`
and `9e55420670fe2d70876948aec0108a0c6bc1dac9f8b917da4c99631dfcb890f3`.
Joining by FormKey against all 15,648 and 52,183 final CLI cell rows found
zero absent worldspaces and zero flag mismatches. This corroborates the new
decoder, not native semantics.

The first NoGrass-gate revision's parser records DATA once with exactly one byte
(`offline/src/WorldspaceRecords.cpp:107-151`); the planner carries the raw
flag into each cell's NDJSON and rejects nonempty publication in a flagged
worldspace unless `--allow-unverified-no-grass-worldspace` is supplied
(`offline/tools/CompilePlan.cpp:1700-1825,2560-2610`). That revision's source
SHA-256 values are `60ff9d62098d2e3deac6489fa639dc7238656cca4553e9d97057ed8021794640`
and `8170f0892e16660d84c4f8dc2cd1210510d3df8101eb8f2afc9e8dffde1be3ac`.
This opt-in preserves the project writer's existing behavior for controlled
comparisons; it does not certify native equivalence.
If the winning WRLD DATA field is missing entirely, publication refuses the
job as `missing-worldspace-data-flags` regardless of policy opt-ins. The diagnostic
decoder remains able to report a missing field; it does not guess that the
`NoGrass` bit is clear.

With `--allow-unverified-empty-cgid` but without the new opt-in, the
two-master full preflight reported eight
`unverified-no-grass-worldspace-policy` failures and 15,640 blocked jobs,
attempted/published zero files, and did not create the output Grass directory.
The ignored private NDJSON SHA-256 is
`256a5cae5def60d0b6e4d9424551d85c58e56d2a90ad24f25d6eb1a97a76769e`.
With both explicit opt-ins and `--resume-identical`, all 15,648 existing
project files were reused, 438,678,257 bytes were revalidated, and no files
were written; private NDJSON SHA-256
`6c6551bd3cb5bb0ebdf4e3e9680b80ce273b908327dfd29f4ce3e94d750f41be`.

The five-master default preflight reported the same eight flag-policy
failures plus the two pre-existing duplicate LAND destinations: ten failures,
52,173 blocked jobs, no output directory; private NDJSON SHA-256
`647ee95458baec175e02e57e8ee715e61cc2d9f597c7e90710b079079d27af07`.
Supplying both opt-ins restores the independently observed two-duplicate
failure and 52,181 blocked jobs, still with zero output; private NDJSON
SHA-256 `5221309355d6e5887ab094118d01452e17d25dd94b0c58ac9e70b20c0f49807f`.
The first gate-validation Release CLI SHA-256 was
`afa6d2b1f371a8e83ea97f02d64396f1dbbbeae28cd289573b6ecda37300c277`.
The portable Release CTest suite passed 60/60; the opt-in current-host
profile passed 61/61 (ignored log SHA-256
`6ba836bd22b467714e7e8ac96729da34b1427181802010b0ef4cb5e30adba27e`).
The rebuilt ASan/UBSan portable suite passed 60/60 with leak detection and
halt-on-error (ignored log SHA-256
`bbf0e3b3dc7a93606b4903604f088074037587095aa58347dd8bb1d4bf05119d`).

**Confirmed (final missing-field revision):** a fresh private copy of
Update.esm changed only the one winning WhiterunWorld WRLD DATA subrecord
type at byte offset `17,843,024` from `DATA` to `XATA`, preserving record
length, payload, and all other bytes. This intentionally malformed private
input has SHA-256
`7b80c3c3b0dbebb52fbed93b05466b48f90a70579704526273e808286333dac3`;
the unmodified Update.esm SHA-256 is
`c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`.
With both policy opt-ins, seven WhiterunWorld jobs reported missing flags,
15,641 other jobs were blocked, and zero files were attempted/published;
the fresh `Grass` directory was absent. Its ignored private NDJSON SHA-256 is
`2dafbee5d98ae9dd7f3dc37638d46ea292c22aff29da48ad2563d48169847e32`.
A prior copy changed the older Skyrim.esm WhiterunWorld record instead; the
Update.esm winner retained DATA `137`, confirming that the gate evaluates the
winning WRLD. The private test outputs from those diagnostic copies were
removed after inspection; the original ESMs were not changed.
A subsequent [portable synthetic integration test](cwtesthold-missing-ltex-000844.md)
independently removed WRLD DATA from a 13-LAND project fixture. All 13 jobs
refused with `missing-worldspace-data-flags` and no output even with all three
policy opt-ins; this tests the refusal mechanism without game-derived input.
The same portable integration also exercises a one-GRAS nonempty control:
WRLD DATA bit 7 alone changes the project publication result from a
131,508-byte CGID to a no-write refusal, and the NoGrass opt-in restores
byte-identical project output. The linked experiment pins its test and logs.

The second gate-validation Release CLI SHA-256 was
`cfbdcea33339b4d481bb31fefe5bfbad9959350b7c5af2ca42d16874c9cf326d`.
With unmodified stock inputs, a final no-opt-in two-master run again had
eight flag failures/no output (private NDJSON SHA-256
`2c6a97b10cef9928d6a4fd419bc441c2f3f3f52e58a9b5dc411b28acc13040fe`),
and both opt-ins again reused all 15,648 files / 438,678,257 bytes
(`1c2f2dacb308a0d03e802ec1dd66490192490ad844a6848eafd6acbeb6e0bea8`).
The final five-master run had eight flag failures plus two duplicate
destinations (`1dbf04caafe6e80cbb10805e39d3b21d3bc9032653ef4c0ce08242a2f85152d3`);
both opt-ins left only the two duplicates
(`6ec90c7565043b2bc642f6d9377d1585af36d899e028e29dee9f96981c63ccc7`).
That revision's Release, current-host, and ASan/UBSan suites passed 60/60, 61/61,
and 60/60, with ignored CTest log SHA-256 values
`02c5a654657f5272fcd98af4eba1e0e7a984ff7ad4eddcadd5ef90f226aa8144`,
`eff8edd30331ec65e4ca9755a295488c3fd09468187dd4e375744b7b9dd74b44`,
and `12fc61eb8689e43e71af21d6047dffdffb2d23dc9769f3965afdef953a6d45b5`.

**Confirmed (subsequent independent missing-LTEX gate):** a later CLI
also refuses 37 CWTestHold jobs with unresolved LTEX links by default (see
[ADR-0112](../decisions/0112-gate-unresolved-land-texture-output.md)).
With the empty-CGID opt-in alone, two-master preflight now reports 37
missing-LTEX and eight NoGrass failures; five-master reports those 45 plus
the two duplicate destinations. Supplying
`--allow-unverified-missing-ltex` isolates the original eight NoGrass
failures (two-master private NDJSON SHA-256
`9b9a9ddd6f43178a567d920b8d7990dd66cc22efb3a88cf98cc0fd69abf3b4d9`).
All three unverified-policy opt-ins revalidate the existing 15,648-file
two-master project corpus (`dbd30e5ad6f1cd018021d3ed33eb5b74e40fb07b416f4eef8fc1b063b3163990`)
while five-master still refuses exactly the two duplicate destinations
(`61ec9ddad9071cef9a70c496a7dd3dfedcb09f3889c504b40ede25ae0e6c70c9`).
That CLI and source SHA-256 values were
`13fe3bdaf5570984b031b6be985d469a0ca6272a1cc0a0aa97ffa0450cc39c29`
and `a63f1b5109bfc867508846ff222149909327219865fdc67c08faa0861c92d061`.
These independent gates do not change the eight NoGrass project assemblies.
A still later diagnostic revision adds distinct missing-LTEX FormKeys to each
cell event without changing the policy gate or assemblies; its current
source and CLI hashes are pinned in the
[missing-LTEX experiment](cwtesthold-missing-ltex-000844.md).

The isolated NoGrass-gate reproduction from the repository root uses an existing
private parent directory and a fresh absent `Grass` leaf:

```bash
mkdir -p captures/private/sep12-no-grass-gate
build/offline-sep12/offline_compile_plan \
  --generate-grass "$PWD/captures/private/sep12-no-grass-gate/Grass" \
  --allow-unverified-empty-cgid \
  --allow-unverified-missing-ltex \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes1.bsa' \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes0.bsa' \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  > captures/private/sep12-no-grass-gate.ndjson
```

Exit status 1, eight policy failures, and no created `Grass` leaf are the
expected controlled result. The exact source ESM/BSA hashes and the existing
project output-manifest hash are pinned in the
[grass-placement experiment](grass-placement-oracle.md).

## Native discriminator

Use an exact pinned load order and a fresh private cache root. Capture the
loaded WRLD flags, chosen WhiterunWorld CELL and active LAND pointer, NGIO
worldspace filter/grid admission, prior progress/`.fail` state, selected task
coordinate and `uGrids` width, engine generation call,
per-leaf save-call entry/return, and final target file existence and bytes.
Repeat the same capture for LabyrinthianWorld03, whose parent flags do not
request LAND inheritance. Pair each target with a non-NoGrass native-positive
control in the same run. Repeat the
fresh run before deciding whether the bit suppresses placement, changes
writer behavior, or permits a nonempty cache. A progress-file entry alone
cannot classify the target because of [ADR-0110](../decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md).
Store any game-derived runtime capture under ignored `captures/private/`.

**Unknown:** the actual native branch and whether the project should skip
these leaves, write four-byte leaves, or write its current nonempty bytes.
None of those choices is promoted by this offline experiment.
