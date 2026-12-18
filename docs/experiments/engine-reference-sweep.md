# Experiment: five-master engine reference sweep

Date: 2026-12-17. Status: complete native corpus captured; compiler compared;
two engine behaviours resolved, three remain open.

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

## Next experiments

1. Re-run the sweep with an identical configuration. Diff the two native
   corpora to measure how much is non-deterministic, and freeze the leaves
   that are stable across runs as the byte-parity target.
2. Instrument the x-edge normal branch: log the neighbour LAND state and the
   branch ID 18774 takes for one Boneyard cell.
3. Model NGIO's tile schedule for child-world publication; test it against the
   535 reference-only leaves.
