# Stock `(WRLD,0,0)` persistent/ordinary CELL pairs

- Status: Authoring cause confirmed; runtime coordinate selection and
  persistent attachment remain unknown
- Audit date: 2026-08-17
- Inputs: Skyrim.esm followed by Update.esm
- Runtime launch: None

## Result

The 68 `PhysicalReferenceIndex` coordinate-ambiguous buckets form 34 exact
pairs. Every pair shares one `(WRLD,0,0)` tuple and contains:

1. one CELL with major flag `0x400` (`Persistent`), optionally combined with
   `0x40000` (`Compressed`) as `0x40400`; and
2. one ordinary CELL with major flags `0` or `0x40000`.

All 68 CELLs strictly decode with DATA `0x2` (`HasWater`), XCLC `(0,0)`, and
`IsInteriorCell` clear. All 68 scanner-derived WRLD contexts resolve to the
same worldspace retained by the production physical bucket. No bucket has the
`malformedCell` blocker. These are therefore valid role-distinct authoring
records, not an override-resolution, scanner-context, or malformed-ownership
failure.

The persistent CELLs own all 18,551 directly indexed group-8 references. The
ordinary CELLs own all 2,237 group-9 references. Group 10 is absent. Across
both roles, 1,281 direct references declare XESP. Fourteen winning LANDs point
by exact FormKey to ordinary CELLs; all fourteen have matching WRLD/CELL
identity, valid texture/alpha structure, VHGT and VNML, and satisfy the current
planner's job prerequisites. No LAND points to a persistent CELL.

## Exact pairs

Every FormKey below originates in `skyrim.esm`. `S` and `U` mean the winning
record bytes are supplied by Skyrim.esm or Update.esm. CELL notation is
`FormID supplier/major-flags direct-group-count/XESP-count`. The LAND column is
the exact winning LAND FormID and corresponds to one current plan job.

| WRLD / EDID | Persistent CELL: group 8 / XESP | Ordinary CELL: group 9 / XESP | LAND |
| --- | --- | --- | --- |
| `00003C` Tamriel | `000D74 U/40400 15172/881` | `0099A2 U/40000 90/1` | `00A9A2` |
| `01691D` WindhelmWorld | `01691F U/40400 340/23` | `01E4DF S/40000 0/0` | — |
| `016BB4` RiftenWorld | `016BE0 U/40400 276/9` | `0CC518 U/40000 0/0` | — |
| `01A26F` WhiterunWorld | `01A270 U/40400 486/21` | `03B821 U/40000 3/0` | — |
| `01B44A` CWTestHold | `01B4C6 S/400 13/0` | `01B513 S/0 1/0` | `01B515` |
| `01CDD3` LabyrinthianWorld | `01CEB8 S/400 39/0` | `0154D4 S/0 0/0` | — |
| `01CDD9` LabyrinthianWorld03 | `01E3D7 S/400 32/0` | `01E3D8 S/0 0/0` | — |
| `01E49D` MossMotherCavernWorld | `01E49E S/400 27/5` | `0B4603 S/0 0/0` | — |
| `01EE62` Blackreach | `02D4E0 S/40400 224/0` | `01EE7A S/0 53/0` | `01F002` |
| `01FAE2` BloatedMansGrottoWorld | `0237E2 S/400 98/16` | `020A40 U/40000 297/33` | `020A5F` |
| `020BFE` SouthfringeWorld | `020BFF S/400 47/0` | `020C39 S/0 1/0` | — |
| `020DCB` BlindCliffCaveWorld | `021EF3 S/400 13/0` | `039AAF S/0 1/0` | — |
| `021EDB` LabyrinthianWorld04 | `021EDC S/400 78/0` | `021EF2 S/0 0/0` | — |
| `0243DE` FallowstoneCaveWorldStart | `024408 S/400 105/52` | `024411 S/0 1/0` | `024412` |
| `0278DD` SkuldafnWorld | `027953 S/400 111/0` | `0D5514 S/0 1/0` | — |
| `029AB7` DeepwoodRedoubtWorld | `02A4A4 S/400 92/0` | `0A4C7F S/0 0/0` | — |
| `02A9D8` ShadowgreenCavernWorld | `02A9EE S/400 38/0` | `02A9FC S/0 391/0` | `02A9FF` |
| `02B101` RedEagleRedoubtWorld | `02B102 S/400 31/0` | `02B123 S/0 0/0` | — |
| `02C965` DarkwaterWorld | `02CEE9 S/400 47/0` | `02C966 S/0 0/0` | — |
| `02EE41` Sovngarde | `04DE20 S/400 148/0` | `030A4B S/40000 3/0` | `030B10` |
| `034240` BluePalaceWingWorld | `034245 U/40400 71/0` | `034247 S/0 177/0` | `09B24F` |
| `035699` KarthspireRedoubtWorld | `0356AB S/400 82/6` | `0356AD S/0 1/0` | — |
| `037EDF` SolitudeWorld | `037EE6 U/40400 440/22` | `07FBA2 U/40000 0/0` | — |
| `03A9D6` EldergleamSanctuaryWorld | `03AE63 S/400 28/0` | `0D380E S/0 0/0` | — |
| `0419E1` CWSiegeTestWorld | `0419E2 S/400 20/0` | `0419FF S/0 6/0` | `041A4E` |
| `046033` WhiterunDragonsreachWorld | `046034 S/40400 80/0` | `04604F S/40000 0/0` | — |
| `04F838` EastEmpireWarehouse | `04F839 S/400 56/2` | `04F841 S/0 372/6` | `04F86F` |
| `050015` BrinewaterGrottoWorld | `050016 S/400 96/4` | `05001C S/0 53/0` | `0502DC` |
| `069857` AlftandWorld | `069869 S/400 35/0` | `069881 S/0 171/0` | `06993D` |
| `094B35` JaphetsFollyWorld | `094B41 U/40400 105/37` | `094B4E S/0 264/162` | `094B4F` |
| `0C350D` KatariahWorld | `0C3513 S/40400 15/0` | `0C3514 S/40000 0/0` | — |
| `0C97EB` FrostmereCryptWorld | `0C97EC S/400 38/0` | `0C97FB S/0 126/0` | `0C987F` |
| `0D45F0` WindhelmPitWorldspace | `0D45F1 S/40400 25/0` | `03F4ED S/40000 1/0` | — |
| `104217` LabyrinthianMazeWorld | `10421B U/40400 43/1` | `104226 S/0 224/0` | — |

## Reproducibility

The already-pinned official inputs were:

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| Skyrim.esm | 249,753,412 | `2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107` |
| Update.esm | 18,874,041 | `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9` |

A disposable 16,768-byte C++20 harness consumed only public core APIs:
`ScanPlugin`, load-order resolution, the bound winner/placed/enable/physical
indexes, `CellAt`, and winning CELL/WRLD/LAND decoders. It was compiled and run
as follows, where `$audit_dir` was a `mktemp -d` directory:

```bash
c++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror \
  -I offline/include "$audit_dir/audit.cpp" \
  build/offline/liboffline_grass_core.a -lz -o "$audit_dir/audit"

"$audit_dir/audit" \
  "Skyrim Special Edition/Data/Skyrim.esm" \
  "Skyrim Special Edition/Data/Update.esm"
```

Audit artifacts at execution time:

| Artifact | SHA-256 |
| --- | --- |
| Harness source | `df2bea5a743eb0b2db54c16cbe8789a3514a7f13ca08e38e0a8068a83e01e273` |
| Harness binary | `d254a845b5dd9a25722bc416d54237cc6328e3a0576ade93d46df58cb983430d` |
| Linked core archive | `0eaa4169bf819f7a6968388b8b0e35ec35f6629f613752155825d7c3b05b7289` |

The audit completed in 1.40 seconds at 1,017,496 KiB peak RSS. The harness and
temporary directory were deleted afterward. No plugin, repository, archive,
profile, prefix, runtime process, or private capture was modified.

## Safe policy

- Preserve both records under their exact dense CELL identities.
- Keep coordinate-only `(WRLD,x,y)` lookup fail-closed when multiple identities
  exist.
- Use an explicit winning LAND-to-CELL FormKey to schedule a LAND job; this does
  not select a general coordinate winner.
- Retain group-8 declarations on the persistent CELL and the
  `persistentAttachmentUnknown` blocker. Do not infer runtime attachment or
  collision membership from the major flag.

The smallest remaining runtime capture is specified in the paired experiment.
