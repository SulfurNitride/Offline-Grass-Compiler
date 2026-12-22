# Experiment: LAND-present child worldspaces with UseLandData

Date: 2026-09-12. Status: serialized/project comparison confirmed; native
loaded LAND association and CGID writer behavior unknown.


## 2026-12-17 runtime result

**Confirmed (runtime, NGIO-NG 1.6.4 PrecacheGrass):** in UseLandData child
worlds the native leaves contain the parent's (Tamriel's) grass, even at
coordinates where the child has its own LAND. For SolitudeWorld cells with
their own LAND, the native leaf matches the project's Tamriel leaf and not
the project's SolitudeWorld leaf. The leaf set is exactly the scheduled NGIO
squares with non-empty parent output. This matches the static prediction
above. `--ngio-task-grid` implements it
([ADR-0122](../../decisions/0122-ngio-task-grid-publication.md)).

## 2026-10-09 static advance

**Confirmed (derived static):** LAND binding helper `0x2A76F0` sets mask
`0x400` from parent-worldspace policy. The deferred reader uses that mask to
enter `0x307190`, which recurses immediately when parent plus `UseLandData`
are present, without child-file fallback after recursive failure. At the
terminal world it searches source files backward by CELL coordinates and an
admitted LAND record. This establishes a conditional native routing rule.
**Unknown:** actual loaded state, selected file/record, payload and grass/save
result for these stock targets. Boolean read success is insufficient because
inherited lookup failure can also return true. See the
[REA follow-up](../research/rea-land-source-selection.md) and
[supplier experiment](land-source-file-selection.md).

## Question

When a child worldspace has an authored LAND for a CELL and its winning WRLD
PNAM requests `UseLandData` from a parent, which LAND does the loaded child
CELL pass to the native grass path? The project's primary-LAND planner uses
the authored child LAND. The static inherited branch now predicts parent
selection under its observed conditions, but PNAM bit 0 alone does not prove
the target's actual loaded path or payload.

## Pinned source and bounded stock comparison

**Confirmed (serialized flag name):** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:136-146`, names PNAM bit 0
`kUseLandData` (local pinned file SHA-256
`491376573320542741fe116840316bdbfbddd086c3e049b42a02dec18dd300af`).
The project's worldspace decoder at the audited revision stores that raw flag in
`offline/src/WorldspaceRecords.cpp:116-151` (source SHA-256
`60ff9d62098d2e3deac6489fa639dc7238656cca4553e9d97057ed8021794640`),
and its cell event reports
`raw_worldspace_parent_flags` plus the resolved parent FormKey at
`offline/tools/CompilePlan.cpp:1727-1754,1838-1848,3300-3305` (the latter
source SHA-256
`7500f1964d7c30b83278571263ce88d0579a8b8c2170681b83e1ee53d6d864a7`).
These are record/layout facts, not an engine `cellLand` observation.

**Confirmed (project comparison):** a read-only audit joins all final cell
events with PNAM `UseLandData` set to the same-coordinate cell event in their
resolved parent worldspace. In both the two-master and five-master stock
orders, all 43 child jobs have exactly one project parent-coordinate match.
The 43 child assemblies contain 44,398 project instances and 1,430,806
encoded bytes. The split is identical between load orders:

| Child versus parent project assembly | Jobs |
| --- | ---: |
| Same canonical assembly SHA-256, both nonempty | 5 |
| Different, both nonempty | 18 |
| Different, child nonempty and parent empty | 2 |
| Different, child empty and parent nonempty | 18 |

Thus 25 child jobs are nonempty; 20 of those differ from their parent
coordinate. Seven of the 20 also carry the separate WRLD `NoGrass` flag;
13 divergent nonempty jobs do not. The 43 child jobs are in SolitudeWorld
(21), RiftenWorld (12), WhiterunWorld (7), WindhelmWorld (2), and
WindhelmPitWorldspace (1). A matching SHA-256 describes project encodings,
not native record selection. Different bytes show why substituting parent
LAND based on PNAM alone would materially change a proposed corpus.

The ignored audit source is
`.cache/session-2026-09-12/parent-land-present-audit.py` (SHA-256
`e2786b01ad256818c207401fe46f2726fc7ce926ffe8a9dd1dd08c4d5cd30a45`),
and its aggregate JSONL SHA-256 is
`cfb5177de57f84ad49e43e1f7bb0e3fe0754e67d2b9d789868940cdbae5ae5b9`.
It reads the ignored private final two-master cell stream (SHA-256
`064ada6c63cb3f9ec5815f2f07045762ce67d9ddbe6c65707708c400e726df5d`)
and five-master stream (SHA-256
`2d3da2d67b8503978b72515ba4b82e76a49ba0c16913dbac668e00ba1c01d5ef`).
Both stock input sets are pinned in the
[five-master experiment](five-master-land-destination-collisions.md).
Reproduce the aggregate from the repository root:

```bash
python3 .cache/session-2026-09-12/parent-land-present-audit.py \
  captures/private/sep12-no-grass-gate/missing-ltex-identities.ndjson \
  captures/private/sep12-five-master-no-grass-optin/missing-ltex-identities-all-optins.ndjson
```

The clearest unconfounded child target is RiftenWorld CELL
`skyrim.esm:042244`, LAND `skyrim.esm:05DB5B` at `(41,-24)`:
PNAM is `119` (`UseLandData` set), WRLD DATA is `1` (no `NoGrass`), and
the child project assembly has 5,934 instances / 190,419 bytes. The
same-coordinate Tamriel CELL `skyrim.esm:00BCD1`, LAND
`skyrim.esm:00CCD1` has zero project instances / four bytes. An adjacent
RiftenWorld CELL `skyrim.esm:042247` at `(42,-24)` has no authored LAND;
its separate parent-fallback question is in the
[no-LAND experiment](cgid-no-land-cell-publication.md).

## Native discriminator and boundary

Under an exact pinned native runtime/load order, capture the loaded
RiftenWorld target CELL identity, its `cellLand` pointer and LAND FormKey,
and the same for the Tamriel coordinate. Record NGIO's selected task
coordinate, actual worldspace filter/grid admission and prior progress/`.fail`
state, whether the target itself enters engine grass generation,
per-leaf save-call entry/return and pathname, and final fresh CGID state.
Pair the LAND-present target with the adjacent no-LAND target to distinguish
authored-child selection from parent fallback; include a separate native
writer-positive control and repeat in a second fresh private root. A progress
entry alone is inconclusive under
[ADR-0110](../decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md).
Keep game-derived captures under ignored `captures/private/`.

**Unknown:** the native loaded association and output for this target and
whether the `UseLandData` bit changes LAND-present selection at all. The
project's authored-child assembly is not asserted to be native-equivalent;
the PNAM bit is not sufficient evidence to substitute parent LAND or change
publication semantics. See
[ADR-0113](../decisions/0113-keep-child-land-selection-observational.md).
