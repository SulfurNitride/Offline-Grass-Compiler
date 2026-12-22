# Experiment: five-master engine reference sweep

Date: 2026-12-17. Status: two native corpora captured. Stable-leaf parity is
97.6 % (Tamriel 98.9 %). Five behaviours are resolved and two remain open.

## Question

How close is the offline compiler to the stock 1.6.1170 engine across a whole
five-master game? Answering needs a complete native corpus, not single
fixtures. Which differences are compiler bugs, which come from runtime context,
and which come from publication policy?

## Method

`scripts/run-engine-reference-sweep.sh` builds an isolated overlay at
`runtime/private/sweep-game`. It symlinks the game root and gives the overlay a
Data folder holding only the five masters and the `Skyrim - *.bsa` archives. It
also has an empty `Skyrim.ccc`, its own Proton prefix (GE-Proton10-34) and
`plugins.txt`. NGIO-NG 1.6.4 drives the engine's own `PrecacheGrass`
scheduler, and placement stays the engine's: NGIO versions before commit
`e750671` (2026-10-15) do not replace `CreatePatch`.

The runner writes `GrassControl.ini` with every key explicit. NGIO 1.6.x reads
`Ray-cast-mode` into the wrong setting, so no key is left to defaults:

```ini
Ray-cast-enabled=false
Grass-cliffs-enabled=false
Ray-cast-mode=0
Use-grass-cache=true
Extend-grass-count=false
Ensure-max-grass-types-setting=0
```

The runner restarts the game after a crash, and after 300 s without
`PrecacheGrass.txt` progress. It stops when NGIO logs `finished successfully`.

Pinned inputs (sha256):

| Input | sha256 |
|---|---|
| SkyrimSE.exe 1.6.1170 | `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9` |
| NGIO-NG.dll 1.6.4 | `c63bc41fbf9c74ee11e2992fb5ea01890ad922d0e760301479a300f70d00a7c1` |
| versionlib-1-6-1170-0.bin | `c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452` |
| GrassControl.ini (generated) | `ee05096ea8236e025efe6dd024b591c435faf3009b4e3b3d1c0996462d653dac` |
| Skyrim.esm | `2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107` |
| Update.esm | `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9` |
| Dawnguard.esm | `1bda804009a21228acf6b30aa6aa7a692b247ff8a0313fe9aa69b3617ed4a6c4` |
| HearthFires.esm | `ad4ca9f32c81e7ddd3e39ec95e03b07841f20712989e598778442ea69b6e6a97` |
| Dragonborn.esm | `5f44f343552688c04f73bf83de58b90f70c7376b133fbbcb56b6fe33acf8778b` |

The private capture is in `captures/private/20261217-engine-sweep-five-master/`.
It holds `Grass/`, `Grass.sha256`, `inputs.txt`, the per-launch NGIO and
Proton logs, and `compare/`.

Run: four launches; three crashes (launch 1 crashed before progress). All 49
worldspaces finished. The engine wrote 7,610 files (684 MiB) and no `.fail`
files. NGIO visited cells as non-overlapping 5×5 tiles, so 456 Tamriel centres
covered each cell once.

The compiler candidate used `offline_compile_plan --generate-grass`. It had
`--skip-duplicate-destinations` and the three `--allow-unverified-*`
publication opt-ins, over the same masters and BSAs. Generation took 26.7 s.
`offline_cgid_corpus_compare` compares every leaf and treats the uninitialised
`instanceAux` field as an allowed difference. `tools/cgid_docs.py` splits files
that contain more than one CGID document.

## Results

### Resolved 1: stock engine keeps one type per GRAS shape

**Confirmed.** The first candidate gave 205 leaves where the type count differed.
In them our output listed the same GRAS twice (for example `020078AE` in
`DLC01Boneyardx0000y0001`), while the engine merged it into one type with the
same instance total. The pinned NGIO-NG `cae68b6`
`src/Hooks.cpp:340-382` patch, which NOPs ID `15385 + 0x68` and adds the
128 KiB duplicate check, runs only under `if (Config::ExtendGrassCount)`. The
sweep ran with `Extend-grass-count=false`, which is stock behaviour.

The assembler now takes a `CgidTypeDuplicationPolicy`. The default is
`stockEngine`: one type per shape, and an append that would reach the
`0x40000` staging bound is skipped and counted, as native `AddInstances` does.
`--ngio-extend-grass-count` restores the NGIO rule. See
[ADR-0121](../decisions/0121-stock-engine-type-duplication-default.md).

Effect: different 660 → 540, and identical + aux-only 6,300 → 6,420. Two
five-master cells hit the native skip, dropping 1,167 and 736 instances. They
are reported in `assembly_skipped_append_*`; whether the engine drops the
same appends is **Unknown** until those leaves are inspected.

### Corpus comparison after the fix

| Worldspace | match | different | multi-document | reference-only | candidate-only nonempty |
|---|---:|---:|---:|---:|---:|
| Tamriel | 5194 | 334 | 0 | 1 | 3 |
| DLC2SolstheimWorld | 708 | 98 | 0 | 0 | 0 |
| DLC01SoulCairn | 237 | 67 | 0 | 0 | 0 |
| WindhelmWorld | 0 | 1 | 1 | 146 | 0 |
| SolitudeWorld | 1 | 17 | 3 | 110 | 0 |
| MarkarthWorld | 98 | 8 | 4 | 0 | 0 |
| RiftenWorld | 2 | 3 | 6 | 87 | 1 |
| WhiterunDragonsreachWorld | 0 | 0 | 0 | 99 | 0 |
| WindhelmPitWorldspace | 0 | 0 | 0 | 67 | 1 |
| DLC01FalmerValley | 46 | 3 | 5 | 0 | 0 |
| FallowstoneCaveWorldEnd | 0 | 0 | 25 | 0 | 16 |
| Sovngarde | 38 | 3 | 0 | 0 | 0 |
| DLC01Boneyard | 21 | 5 | 6 | 0 | 0 |
| KatariahWorld | 0 | 0 | 0 | 25 | 0 |
| Other 20 worldspaces | 75 | 1 | 65 | 0 | 8 |
| **Total** | **6420** | **540** | **115** | **535** | **29** |

"Match" counts identical leaves plus aux-only leaves. Among leaves that both
sides wrote as a single document, 92.2 % match (Tamriel 94.0 %). The compiler
also writes 45,075 four-byte empty leaves that the engine never writes.

### Open 1: native output depends on runtime context

**Confirmed.** In 115 leaves the engine appended a second complete document,
having generated the cell again in the same run. Comparing each document with
document 0 (aux ignored), 6 of the 115 second documents differ in content, and
some differ in instance count (Boneyard `x-3y-3`: 14,891 vs 14,905). The same
plugin data therefore produced different grass in one run. Byte parity is not
well defined for these cells.

**Confirmed, scoped.** Where cells have equal instance counts, the remaining
differences are mostly orientation words 4–12 of instances whose nearest LAND
vertex is in column 0 or column 32 (the west and east edges). Rows 0 and 32
match. Back-solving the normal from the stored basis (`normal = m[2], m[6],
m[7]`) in `DLC01Boneyardx-001y0001` explained 198 of 199 differing instances.
The engine used the face normal of the containing VHGT triangle, not the
selected VNML. Across all such cells the face normal explains 5,515 edge
instances, and 298 edge instances have neither normal.

**Refuted:** "the engine always uses the face normal at x edges". Applying that
rule everywhere raised different leaves from 540 to 6,326, so the change was
reverted. **Refuted:** "the face normal appears where the neighbour lies outside
the loaded 5×5 tile". Every differing edge instance in Boneyard, and almost
every one in Soul Cairn and Tamriel, belongs to a cell whose x-neighbour was
inside the tile. Under 1 % of edge instances in Tamriel tile interiors
differ. **Hypothesis:** whether the engine takes the face-normal branch depends
on the neighbour LAND's load state at the moment of generation (an asynchronous
attach race). This fits the content-changing regenerations above. A slope
decision that flips on that normal changes how many random draws are used, so
the rest of the cell's placement diverges. That would explain the cascading
"center" and "instance_count" differences.

### Open 2: child worldspaces with parent LAND

**Confirmed.** The engine writes leaves for UseLandData child worlds such as
SolitudeWorld, WindhelmWorld, RiftenWorld, WhiterunDragonsreachWorld,
WindhelmPitWorldspace and KatariahWorld, at coordinates where they have no own
LAND. The compiler does not (535 reference-only leaves). SolitudeWorld has 62
CELLs and 131 native leaves, and every leaf lies within Chebyshev radius 2 of
one of its CELLs. When renamed to the matching Tamriel leaf, 96 of the 131
match our Tamriel output (26 identical, 70 aux-only). **Inference:** these
leaves are parent-LAND grass generated for whichever child cells NGIO's tiles
loaded, so publishing them requires modelling that tile schedule.

### Open 3: publication policy

**Confirmed, now applied.** The engine wrote no four-byte empty leaves, and
none in NoGrass worlds (WhiterunWorld and LabyrinthianWorld03 explain 8 of the
29 leaves only the compiler wrote). Both are now the compiler default (statuses
`omitted-native-empty` and `omitted-native-no-grass`).

Original observation: the engine wrote no four-byte empty leaves. That refutes the
compiler's opt-in empty-cell document as stock behaviour for this pipeline.
**Confirmed.** 29 non-empty compiler leaves have no native counterpart, for
example 7 in WhiterunWorld and 16 in FallowstoneCaveWorldEnd. NGIO logged 21
WhiterunWorld tile centres, so the cells were visited and produced nothing.
**Unknown:** why.

## Follow-up: repeat run and stable-leaf scoring

A second sweep, `20261217-engine-sweep-five-master-run2`, used the same
configuration. It took 3 launches and wrote the same 7,610 leaves. Comparing
run 1 with run 2 (aux ignored): 6,757 leaves are identical or aux-only, 662
differ, and 191 are multi-document on one side. **Confirmed:** the stock engine
is not reproducible for about 9 % of leaves. The meaningful byte-parity target
is therefore the set of leaves that agree across both runs.

Scored only on those stable leaves, with both sides writing a single document:

| Compiler state | Stable leaves matched | Tamriel |
|---|---:|---:|
| Stock type rule (ADR-0121) | 6,151 / 6,333 (97.13 %) | 4,983 / 5,079 |
| + layer-5 alpha fix | 6,194 / 6,333 (97.81 %) | 5,021 / 5,078 (98.88 %) |
| + `--ngio-task-grid` and native omission | 6,587 / 6,747 (97.63 %) | 5,021 / 5,078 (98.88 %) |
| + child CELL water for cloned jobs | 6,589 / 6,747 (97.66 %) | 5,021 / 5,078 (98.88 %) |
| + face-normal branch at world X = 0, Y ≥ 1 | 6,704 / 6,747 (99.36 %) | 5,071 / 5,078 (99.86 %) |
| + engine float order for grid centres | 6,727 / 6,747 (99.70 %) | 5,076 / 5,078 (99.96 %) |
| + child-world default water for absent child CELLs | 6,744 / 6,747 (99.96 %) | 5,076 / 5,078 (99.96 %) |
| + engine corner-weight order for density samples | 6,747 / 6,747 (100 %) | 5,078 / 5,078 (100 %) |
| + Fixed Dimensions grid, appended regenerations, last-loaded duplicate LAND | 6,748 / 6,748 single-document and 169 / 169 multi-document (100 %), 7,610 leaves with none missing or extra | 5,079 / 5,079 (100 %) |

The last row adds 414 child-world leaves to the comparable set, and they
match. Of the 662 unstable leaves, the compiler reproduces one of the two
engine outputs in 555.

### Resolved 2: ATXT layer 5 never activates

**Confirmed.** Every checked stable type-count mismatch in Tamriel had an extra
type, usually RockGrass `00048749`, with 5–16 instances. Each one sat in a
quadrant with an ATXT layer-5 texture (LTEX `00000AE4`): cells (-3,-22) q3,
(-10,-1) q0, (-25,9) q3 and (26,-23) q3. The native alpha setter `0x2A56C0`
rejects layer >= 5 ([land-supplier-probe-v1](../archive/experiments/land-supplier-probe-v1.md)), so
that slot's alpha stays zero and never exceeds the activation threshold of 25.
`ExpandLandscapeAlphaPlane` now leaves layer-5 alpha at zero. Stable interior
position divergences fell from 26 to 7.

### Resolved 3: NGIO's task grid decides which leaves exist

**Confirmed.** `SimulateNgioWorldTaskSchedule` ports `FindBestTodo` and `RunOne`
from pinned NGIO-NG `cae68b6` `src/GidFileCache.cpp:487-617`. The greedy pick is
the first remaining coordinate in [-64,64]², x-major, with the most remaining
coordinates in its 5×5 square. A coordinate whose cell lookup (ID 20026) fails
is removed alone. Existence is modelled as "a non-persistent CELL record with
XCLC". The port reproduces the logged centres exactly and in order for Tamriel
(456), DLC2SolstheimWorld (676), DLC01SoulCairn (409), DLC01Boneyard (22),
MarkarthWorld (9), SolitudeWorld (6), WindhelmWorld (9), RiftenWorld (5) and
KatariahWorld (3). Including the persistent (0,0) CELL produced one extra
Markarth centre.

**Confirmed.** For the UseLandData child worlds SolitudeWorld, WindhelmWorld,
RiftenWorld, WhiterunDragonsreachWorld and WindhelmPitWorldspace, the native
leaf set equals the cells in the scheduled 5×5 squares whose parent (Tamriel)
output is non-empty. There are no false positives and no misses, 543 leaves in
total. The leaves also contain parent-LAND grass even where the child has its
own LAND. With `--ngio-task-grid` the compiler publishes only scheduled
cells, clones the parent job for UseLandData children, and leaves the child's
own LAND jobs out. The leaf-set differences fall from 535 reference-only and
45,104 candidate-only to 1 and 61.

### Resolved 4: duplicate LAND at Tamriel (-44,37)

**Confirmed (size and instance count; aux differs).** Both native runs wrote a
1,715-byte, 46-instance document. That equals the project assembly of
Dawnguard LAND `skyrim.esm:222222`, not the empty Skyrim LAND `0028DF`
([destination collisions](../archive/experiments/five-master-land-destination-collisions.md)). The
second conflict, at (-43,36), is empty either way, and the engine wrote no leaf.

### Refined open 1: the x-edge face normal is a load-timing race

Tabulating which normal the engine used at x-edge vertices, against each cell's
offset (dx,dy) from its tile centre, gives the same picture in both runs. The
face normal appears **only** on the seam between tile column dx=0 and dx=+1: at
the east edge of dx=0 cells and the west edge of dx=+1 cells, in every row. It
affects about 5 % of the sensitive cells on that seam. Cells on the tile edge,
whose neighbour lies outside the tile, always use VNML. In
`DLC01Boneyardx-001y0001` the switch happens partway along one edge. Together
with the regenerated documents that changed content, this points to a
neighbour-LAND load-state race rather than a data rule (**Inference**).
Keeping VNML matches the engine in the other ~95 % of seam cells.

### Refined open 1, part 2: the surface query is not the source (2026-12-18)

The pinned skyrim_decomp (`62ae7fa`, game 1.7.104) only name-maps
`TESGrassManager::GenerateLayerInstances` (`0x209020`). It does not
reconstruct the surface queries or LAND normal handling, so it cannot answer
this. The 1.6.1170 bodies captured from memory in
`captures/private/20260821T022421Z/GrassOracle.log` (`.text` is encrypted on
disk) were disassembled instead.

- **Confirmed:** the candidate function (`0x203810`) tries ID 18754
  (`0x2A9390`, an inclusive own-cell extent check) and then ID 18772
  (`0x2AB450`). Only if 18754 rejects the point does it take the fallback
  chain `0x19FFC0` / `0x1A0100` / `0x1A0240` (IDs 13344-13346). That chain
  floors XY to a cell, looks the cell up through the global TES
  (`0x19E5F0`), requires cell state byte `+0x44` in 3..7, and tail-calls LAND
  functions `0x2AA920`, `0x2ABF60` and `0x2AAE30`. `0x2AAE30` is not captured.
- **Confirmed:** every differing x-edge instance in the stable corpus lies
  inside its own cell (6,724 inside within 64 units of an x edge; 0 outside
  differ in x). So the cell-state-gated fallback is **not** the source.
- **Confirmed:** in 18772, the VNML branch (`0x2ADDD0`) is taken when two
  computations of the selected vertex's world X and Y compare equal
  (`0x2AB7DA`-`0x2AB7FF`). One sum adds the float at the caller's first
  shadow slot (`[rsp+0x140]`) before this function writes it. 18754 always
  stores the cell's integer Y there (`0x2A9409`). As a float that is 0, a
  denormal, or NaN (negative Y; `ucomiss` treats NaN as equal). For real
  coordinates the test therefore always passes, and the branch is
  deterministic. Vertex positions come from `0x2ADCF0`, which uses only the
  index, a quadrant table and loaded heights.
- **Hypothesis (new lead):** the race is in the data, not the decision. The
  engine may rewrite the shared-edge entries of `LoadedLandData::Normals`
  (`+0x3AD4`) when the x-neighbour attaches. Grass generated before that
  rewrite sees file VNML; grass generated after it sees recomputed normals.
  This fits the seam-only, run-to-run, x-edge-only pattern and the 298 edge
  instances that match neither VNML nor a single face normal. Test: dump the
  LAND's column-0/32 normals before and after the neighbour attaches, or
  capture `0x2AAE30` and the LAND attach path.

### Refined open 1, part 3: resolved (2026-12-18)

**Refuted:** "the engine rewrites shared-edge normals when a neighbour
attaches". The decrypted code has no such writer. **Confirmed:** the branch is
a deterministic stale-shadow-slot read in ID 18772. It fires at world X = 0
when the cell's Y is at least 1. See FINDINGS 2026-12-18. The table below adds
the result with this rule.

### Resolved 4: Fixed Dimensions worlds and multi-document leaves

**Confirmed.** In Fixed Dimensions worlds (WRLD DATA `0x40`), the engine
always loads the 5x5 square around `WCTR` and regenerates it on every NGIO
visit. After the first visit, NGIO's cell lookup also succeeds for that
square's record-less cells. In other worlds, a cell is regenerated once for
each scheduled square that covers it. Every generation appends a document.
With `--ngio-append-regenerations`, every document count matches the engine
(200 / 200). The simulated centres equal NGIO's log, in order, for all 49
worlds.

Per document, the 169 multi-document leaves that are stable across runs all
match. Each of the other 31 has a document that differs between the two
engine runs.

## Frostbound (190 plugins)

**Inputs:**
- `OGC_SWEEP_DATA_VIEW` from `build-mo2-data-overlay.py --exclude-interface`,
  plus `--exclude-mod-assets` for each face and hair mod: Nordic Faces (and its
  FaceGen Addons and Eye Cubemap), Expressive Facegen Morphs, Expressive Facial
  Animation (Male and Female), Vanilla Hair Remake, Vanilla Hair Flow Maps and
  CS - Hair Specular;
- the profile's `Skyrim.ccc` and `[Grass]` section;
- `OGC_SWEEP_EXTRA_SKSE` with SSE Engine Fixes and Crash Logger.

**Runs:** each run took 4 launches and about 15 minutes.

**Compiler flags:**
- `--ngio-task-grid`
- `--ngio-append-regenerations`
- `--duplicate-land-last-loaded`
- `--skip-duplicate-destinations`

The compiler gets all 190 plugins, every loose-mesh source, the BSAs and the
plugin INIs.

| | Leaves | Matching |
|---|---|---|
| Leaf set | 7,371 | exact |
| Stable single-document | 6,746 | 6,745 |
| Unstable single-document | 464 | 405 match one run |
| Multi-document | 173 | 159 match both runs, 10 match one |

In the 4 remaining multi-document leaves, the differing document also differs
between the engine runs. The one stable mismatch is `Tamrielx0013y0023` (see
FINDINGS). Resolved: a third, traced sweep wrote our version of this
cell, and the engine-side trace equals the compiler draw for draw. With three
runs, all 5,678 stable single-document leaves match. Stable-leaf scoring
should use runs whose crashes fall at different points.

## Next experiments

1. Done: see the repeat-run section above.
2. Done: the x-edge branch is the face-normal rule at world X = 0 (ID 18772),
   not a race.
3. Done: `--ngio-task-grid`.
4. Done: Fixed Dimensions worlds use the `WCTR` square (see Resolved 4).
5. Done: all 160 stable differences are resolved by:
   - the face-normal branch;
   - the grid-centre float order;
   - child-world default water;
   - the density-sample corner-weight order.

   Stable parity is 6,747 / 6,747.
6. Done: multi-document leaves (see Resolved 4), and Tamriel (-44,37) with
   `--duplicate-land-last-loaded`.
7. Explain the 693 non-repeatable leaves, or accept them as engine noise.
   Then repeat the sweep on the Frostbound list.
