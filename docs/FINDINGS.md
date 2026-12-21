# Current findings

## 2026-12-21 - Grass caches work from a BSA

**Confirmed** in game with NGIO 2.3.1 and `Only-load-from-cache = true`:
NGIO loads `.cgid` files from a BSA that an active (empty, ESL) plugin
loads, including NGIO's extended grass distance. In that mode every cell
loads through the game's file loader. **Inference** (source): with it off,
NGIO 2.3 decides from an index of loose `.cgid` files and ignores packed
ones. The main-menu message checks that index, so only a loose
`<world>x<X>y<Y>.cgid` name silences it (or `Load-from-BSA = true`).
[E-grass-cache-in-bsa](experiments/E-grass-cache-in-bsa.md).

## 2026-12-20 - Visual meshes are solid only when closed and wound outward

**Confirmed** (nifly cross-check, slices, [E-improved-mode-audit](experiments/E-improved-mode-audit.md)):
of the models without collision, lit opaque shapes are the solid ones, and
the decoder reads them as nifly does. Only closed meshes wound outward
(driftwood, branch piles) can say grass is inside them; open sheets (marker
planes, city LOD terrain wound inward) count only where they touch the
grass. Visual meshes add 4,391 / 3,157 / 42,101 removals on Frostbound /
vanilla / the 1,135-plugin list.

## 2026-12-20 - A wide footprint must not reach below the ground

**Confirmed** (slice samples, [E-improved-mode-audit](experiments/E-improved-mode-audit.md)):
a capsule as wide as a grass's footprint, run from z - 5 like NGIO's, has a
bottom sphere a full radius below the ground and mostly hits rocks buried
under the terrain. Kept inside the grass's own span, footprint removals fall
from 94,021 to 14,509 on Frostbound and are rock faces and wood beside the
grass. A quarter of the width removes 5-30 times less than half.

## 2026-12-20 - Improved mode change 1: room under objects, nothing inside solids

**Confirmed (runs):** `--mode object-aware --improved` keeps grass whose own
space is clear unless an up-facing surface is straight above it (inside a
solid), against every object. Against Match NGIO it keeps 25,896 / 68,981 /
144,830 instances (Frostbound / vanilla / 1,135 plugins) and removes
149,760 / 289,042 / 1,785,287 buried ones, deterministically, and builds
faster (Frostbound 4.32 s vs 4.75 s). Match NGIO output is unchanged.
See [the experiment](experiments/E-improved-mode-audit.md).

## 2026-12-20 - Most grass "under overhangs" is inside mountains

**Confirmed (measurement, [audit](experiments/E-improved-mode-audit.md)):**
of the checks Match NGIO rejects although the grass's own space is clear
(Frostbound 90,960; vanilla 265,469; 1,135 plugins 493,591), 90-92% have an
up-facing collision triangle straight above, on mountain and cliff meshes.
Open undersides are 6,146 / 23,451 / 34,526 checks, mostly tree canopies and
ice floes. **Inference:** collision meshes are wound outward (84% of
Frostbound's meshes have positive signed volume), so the up-facing cases are
grass inside a solid. ADR 0125's overhang rule therefore needs an
inside-solid test; with one, it also finds 314,497 / 795,935 / 3,478,444
buried instances that Match NGIO keeps. Not yet seen in game.

## 2026-12-19 - NGIO is required to load the caches in game

**Confirmed (one Frostbound launch, observed in game):** with NGIO disabled,
`[Grass] bAllowLoadGrass=1` and `bAllowCreateGrass=0` in the profile
`Skyrim.ini`, and the compiler's 7,371 caches enabled, no grass appears.
The engine's own cache loader does not load them without NGIO.

**Inference:** NGIO's cache patches (`src/GidFileCache.cpp` at NGIO-NG
`0173e22`, which also sets `bAllowLoadGrass` at runtime) are what make the
loader work. Which patch is needed is **Unknown**. NGIO stays a requirement
in the README, the MO2 plugin documentation and the release notes.

## 2026-12-19 - Grass cliffs reach 95% with Havok's body order and float normals

**Confirmed (runs C, C2):** cliffs mode matches 4,686 of the 4,921 leaves
runs C and C2 agree on (95.22% against each run; was 92.99%).

**Inference:** NGIO's reported body is the newest entry in Havok's phantom
overlap list (96.5% agreement), and its cliff normals come from Havok's
float arithmetic (Havok-decoded compressed-mesh vertices, `rsqrtss`
normalization, odd strip triangles from vertex i + 2, rotation via the
engine's sin/cos and a quaternion). Details and the remaining gaps:
[experiment](experiments/ngio-grass-cliffs.md).

## 2026-12-19 - A restarted NGIO process takes its radius in the bottom-left cell

**Confirmed (runs C, C2):** after a restart, NGIO's first check is in the
bottom-left cell of the first loaded grid, which sets the process's capsule
radius. The compiler took the centre cell and gave run C's launch 2 the
wrong radius. Fixed; runs A and A2 are unaffected.

## 2026-12-19 - Grass cliffs reach 93% of leaves two cliffs runs agree on

**Confirmed (runs C, C2):** `--ngio-grass-cliffs` matches 4,576 of the 4,921
leaves runs C and C2 agree on (92.99% against each run). Leaves without a
cliff hit match at the cliffs-off level (97.1%); leaves with one match 115
of 327, so cliffs stay beta ([experiment](experiments/ngio-grass-cliffs.md)).

**Confirmed (run E):** `Extend-grass-count=true` changes nothing on
Frostbound; Match Vanilla matches all 6,561 leaves three engine runs agree
on.


## 2026-12-19 - Reference rotations use double sin/cos, rounded to float

**Confirmed (trace):** with `--ngio-ignore-grass-forms`, the Linux and
Windows builds still differed in one Frostbound leaf, Tamriel(-18,11). The
check at (-69936, 47200, -11958) grazes Skyrim.esm instance 100692, piece
18: Linux measured -0.00005 units (hit), Windows +0.0071 (clear). That is
one float step at x = -69936, from glibc and the MSVC runtime rounding
single-precision sin/cos differently. `NgioReferenceRotation` and the
capsule-shape tessellation now take double sin/cos and round to float.
**Inference:** both runtimes' double results round to the same float, so
the builds agree. **Confirmed (run):** default output changes in that one
leaf only, which differs from all three engine runs either way. NGIO's own
result in such grazing contacts depends on Havok's float arithmetic and
stays **Unknown**.

## 2026-12-19 - NGIO's ray-cast settings are applied from source

**Confirmed (source, test):** Match NGIO applies NGIO-NG `0173e22`'s
height, depth, collision layers, width, width multiplier and both ignore
lists with NGIO's own parsing; defaults are byte-identical to before
([ADR 0128](decisions/0128-ngio-ray-cast-settings.md)). `Ray-cast-mode` is
never used by NGIO (`src/Config.cpp:70`). **Unknown:** agreement with a game
run for non-default values. `Ray-cast-texture-forms`, `*_NGIO.ini` object
configs and grass cliffs are not applied, and the MO2 plugin says so.

## 2026-12-19 - Segment-triangle contact is tested without a distance tolerance

**Confirmed (test, measurement):** the old pierce test accepted the computed
plane-crossing point only within 0.001 units of the triangle. On large
triangles float error puts that point further off the plane, so an axis
through the face was reported as clear (17.17 units at Skyrim.esm 0C5048,
triangle 60, where the true distance is 0). Whether a check hit depended on
the last bit of sin/cos, which is why the Linux and Windows builds differed
in one Frostbound leaf. The test is now sign-based (triple products) and
both builds give identical object-aware output (7,371 of 7,371 leaves).
Three-run match: 96.88% to 97.22% (15 leaves gained, none lost).

## 2026-12-19 - NGIO's restarts are at fixed centres in our harness

**Confirmed (runs):** NGIO's sweep crashes, and the harness restarts it, after
Tamriel(-16,-36) and Tamriel(14,-36) in every Frostbound and five-master run
under Proton. Since a process keeps its first check's radius, these restarts
set the radius of the cells that follow. Given them
(`--ngio-restart-after`), object-aware mode derives every radius and matches
96.88% of the leaves three engine runs agree on.
**Unknown:** whether a Windows game crashes at the same centres; without the
option the mode models one uninterrupted process.
This supersedes "launch boundaries are Unknown offline" for this harness.

## 2026-12-19 - The object-aware mode derives NGIO's capsule radius itself

**Confirmed (source and measurement):** NGIO visits worlds in reverse WRLD
form-array order, and its first check fixes the capsule radius for the
process. Finding that check offline gives Frostbound's launch-1 radius
(7.425 at DLC2SolstheimWorld(-2,-2)). A run that NGIO restarts takes a new
radius at each restart; restarts are runtime events and stay **Unknown**
offline, so the mode models one uninterrupted launch.

## 2026-12-19 - Objects outside the grid are present when they are large references

**Confirmed (measurement):** in NGIO's physics world during a visit, objects
outside the 5×5 load grid are present when they are large references (an own
cell entry in any plugin's WRLD RNAM) within 5 cells, or persistent;
otherwise mostly absent. With this rule and a GJK degeneracy fix, the scene
predicts 99.995% of 7.75 million engine-stable checks, and the object-aware
compile reproduces 95.98% of engine-stable Frostbound leaves.
**Inference:** the 5-cell window is the default `uLargeRefLODGridSize` (11).
**Unknown:** ordinary references one ring out that NGIO still hit (about 1,100
checks, some of which also touch an in-grid object), and the per-launch
capsule radius, which still has to be given.
This supersedes "one ring out they are present for about 90% of checks".

## 2026-12-19 - Object-aware compile matches 91% of stable leaves

**Confirmed (measurement):** `--mode object-aware` on Frostbound reproduces
91.25% of the leaves both NGIO reference runs agree on, given the reference
runs' per-launch capsule radii. NIF tri-strip collision
(`bhkNiTriStripsShape`) is in game units and is now decoded; per-check accuracy
is 99.965%. 455 of 462 missed stable leaves contain a mispredicted check.
**Unknown:** which objects one ring outside the visit's grid are in NGIO's
physics world (present for about 91.5% of their checks), and where NGIO
restarts the game, which sets the radius. Both keep the mode below the 95-99%
target.

## 2026-12-19 - NGIO's capsule keeps its first radius for the whole process

**Confirmed (disassembly):** NGIO-NG `0173e22` resizes its shared capsule by
writing `hkpCapsuleShape+0x28` (`RaycastHelper.cpp:345-356`). The constructor
`0x140B1EED0` stores `m_radius` at `+0x20`, so the write lands in padding and
the radius never changes after the first check of a game process.
**Confirmed (measurement):** fitting one radius per launch of the Frostbound
reference runs gives 7.43, 10.65 and 8.78, each an exact value of NGIO's
radius formula (7.425, 10.65, 8.775).
**Inference (3 of 3 launches):** the radius is that of the first check in the
launch's first load centre with checks, centre cell first.
This supersedes ADR-0125's statement that the size depends on the previous
grass type. With it, a tolerant collision scene predicts 99.958% of 7.75
million engine-stable checks (ADR-0126). See
[the experiment](experiments/E-ngio-raycast-reference.md).

## 2026-12-19 - NGIO's labels need NoGrass worlds removed and child cells found

**Confirmed:** WhiterunWorld (DATA `0x89`) is a NoGrass world. NGIO generates
it but logs no hit there in either run, and NoGrass worlds publish no leaf, so
its checks are not scored. Child worldspaces that borrow their parent's LAND
(for example WhiterunDragonsreachWorld) log hits under the child's own CELL,
not the parent's. The first label set predated the replay's coordinate
fallback and missed them; the refreshed set has 518,264 stable rejections
(was 466,403).
**Confirmed (measurement):** references must be placed at their authored
enable state (enable parent, Opposite flag). Leaving out the ones disabled
this way removes 1,009 false hits and no true ones.
**Unknown:** which objects outside the generating visit's 5×5 grid are in the
physics world. One ring out they are present for about 90% of checks.

## 2026-12-18 - Corrupted candidates take a neighbour cell's TES surface

**Status:** Confirmed (disassembly, two engine runs); loaded-set rule Inference.

When NGIO's register bug moves a candidate off its LAND to a finite position,
the engine asks TES for the height (`0x1402AA920`), normal and colour
(`0x1402AAE30`) of whatever loaded cell holds it. The colour is a blend of
three VCLR vertices weighted by `fmodf(world, 128) / 128`, which is negative
west and south of the origin. A neighbour counts only if the same NGIO visit
first loaded it, which the compiler's simulated NGIO schedule supplies. With this,
the replay of each run's logged rejections matches 99.8% (A and A2)
of engine-stable Frostbound leaves, up from 96.2–96.3%. Details in
[the experiment](experiments/E-ngio-raycast-reference.md).

## 2026-12-18 - NGIO's ray cast gives different results in identical runs

**Status:** Confirmed by two engine runs with identical inputs.

Two Frostbound runs with the same inputs and the ray cast on (A and A2) agree
on only 5,073 of 7,371 leaves (68.8%). 1,609 of 4,829 hit sequences differ.
In 558 of them the first difference is a check at the same point that hit in
one run and not in the other; the objects are ordinary statics. NGIO checks
one cell at a time, so this is not a race on its shared capsule.
**Inference:** collision is sometimes not yet in the Havok world when a cell
is checked. NGIO also logged 1,463 caught ray-cast exceptions in run A.

So a single NGIO run is not a fixed target. Replaying each run's own logged
rejections, the compiler matches 99.8% (A and A2) of the leaves on
which the two runs agree (see the entry above). Some variation leaves no logged hit
at all: where neither run logged a hit but they differ, the compile matches
each run equally often (141 and 140 leaves). Its cause is Unknown. Match NGIO is measured there, and per check against
hits that repeated runs agree on (ADR-0125 amendment). See
[the experiment](experiments/E-ngio-raycast-reference.md).

## 2026-12-18 - An NGIO ray-cast rejection corrupts the engine's loop registers

**Status:** Confirmed by disassembly, engine register traces and replay.
Replaces the earlier entry of the same day, which blamed skipped random draws.

NGIO-NG 1.6.4 patches the engine's grass placement (ID 15381) at
`0x140203E74`. On a reject it jumps to `0x140203D1E`. Every engine path back
to the loop reloads three registers first (`0x140203D02`, and the accept tail
at `0x140204303`), and clears `edx` (`0x140203D1C`, `0x1402042ED`). NGIO's
jump skips both. Until the next candidate that passes the density test, and
in that candidate too:

- `xmm7`, the density weight `1 - tx`, holds the rejected height;
- `xmm8`, the block's cell x, holds the rejected world x, so the next
  position is built from `x * 4096` and usually overflows binary16;
- `xmm11`, the half cell width, holds the rejected local y. The next column's
  x centre is computed from it (`0x140203A46`), so that whole column is
  shifted;
- `edx` holds a leftover value of the form `~(1 << k)` (five values seen in
  traces). A column starts its row counter from `edx` (`0x140203A30`), so
  after a reject on a column's last row the next column runs only its first
  row.

Skipping the scale draw does not matter: the engine's own rejects skip it too,
and stage 1 already models that.

The compiler now models the loop at register level (`GrassEngineLoopState`).
Without a reject it is byte-identical to stage 1 (Frostbound 7,371 and
vanilla 7,610 leaves). With each trace's own logged NGIO rejections
replayed, four of five single-cell engine traces match draw for draw (234,
673, 664 and 1,712 position draws). In the fifth (17,12), a corrupted
candidate lands in loaded neighbour cell 18,12. The engine takes that cell's
height from TES and places the instance; the compiler drops it. That path is
not modelled yet (see
[the experiment](experiments/E-ngio-raycast-reference.md)).

## 2026-12-18 - The existing collision scene covers about 1% of Frostbound's objects

**Status:** Confirmed by a run. Changes the stage 2 starting point.

The preflight collision path (F-176…F-262) parses the common Havok shape types,
including compressed meshes. It only admits geometry whose transforms match
one of the exact proven forms from the earlier research. On Frostbound it
normalizes 3,109 of 331,780 references (25,217 direct candidates); 5,453
cells refuse because owner geometry is not admitted, 863 for physical
authoring blockers and 369 for missing assets. Stage 2 needs a general
transform and shape pipeline, verified against engine traces of the physics
world, rather than an extension of the exact-proof gates.

## 2026-12-18 - LAND without height data is flat at the worldspace default

**Status:** Confirmed by code and an engine test at a non-zero default.

A LAND with DATA bit `0x1` clear and no VHGT/VNML/VCLR keeps the values ID
18788 writes before parsing: every height equals the worldspace's DNAM default
land height (following parents with `kUseLandData`, ID 20483), normals point
up and colours are white. This generalizes F-061 beyond Soul Cairn. In an
engine test at default height 1024, all seven such cells were byte-identical.
The large test list now compiles completely: 16,066 files in about 14 s, with
1,390 such cells initialized. See
[the experiment](experiments/E-missing-height-land.md).

## 2026-12-18 - A grass type with a missing model is skipped, not drawn

**Status:** Confirmed by code and an engine run.

When a grass type's model is in no asset source, the engine keeps the
parameter's place in each patch's selection but draws no random numbers for it
and writes no type for it. The compiler now does the same and reports a
`missing-grass-model` event. In the engine test, 452 of the 455 cells the
hidden model affects match, and the rest are within run variation. See
[the experiment](experiments/E-missing-grass-model.md).

With LE models and missing models handled, the large test list next stopped
on 499 cells whose winning LAND has grass textures but no `VHGT` height data.
That is resolved in the entry above.

## 2026-12-18 - LE grass models keep their NiTriShapeData counts

**Status:** Confirmed for two models by an engine-side trace; Inference for
the rest of the same shape types.

When the engine loads a Skyrim LE (stream 83) grass model, it converts the
`NiTriShape` or `BSLODTriShape` to `BSTriShape` and keeps the
`NiTriShapeData` triangle and vertex counts at `+0x158/+0x15A`, which is where
CGID group capacity reads them. The compiler now reads LE grass models; all 24
LE grass models in the local modlists decode exactly. See
[the experiment](experiments/E-LE-grass-geometry-counts.md).



## 2026-12-18 - Large load order: real-modlist blockers

**Status:** Confirmed blockers. The engine behaviour for two of them is
Inference or Unknown.

A private test profile has 1,135 plugins and 698 asset sources. Its
GrassControl.ini enables the ray cast, Extend-grass-count and
`Ensure-max-grass-types-setting = 7`, so an engine-matching compile is not a
parity target for this list.

1. **Out-of-range master indexes (Confirmed in data).** `Gray Fox Cowl.esm` has
   two masters, but 8 LTEX GNAM links and 1 WRLD WNAM use index 03. Every
   local ID matches one of the plugin's own records (`02xxxxxx`), so the
   plugin was saved with a master that was later removed.
   **Inference:** the engine treats such FormIDs as the plugin's own, as the
   compiler already did for record FormIDs. The compiler now resolves them
   that way and reports a count per plugin.
2. **LE-format grass NIFs (resolved, see the entry above).** Folkvangr ships
   11 loose grass models in NIF stream 83, the Skyrim LE format. The compiler
   now reads them. With that fixed, the compile next stops on a grass record
   in `TheBawbsWardenOfTheCoast.esp` whose model,
   `landscape\grass\EWpLake07.nif`, is in none of the asset sources, including
   the mod's own BSA. **Unknown:** what the engine does with a grass type
   whose model is missing.

Of the 289 grass models in use, 116 are SSE loose files, 11 are LE loose
files and 162 come from BSAs. The BSA models have not been checked yet,
because the compile stops before reaching them.

## 2026-12-18 - Frostbound: every leaf the engine reproduces matches

**Status:** Confirmed (three engine sweeps and an engine-side trace).

- **`Tamrielx0013y0023` is not a compiler difference.** A third sweep, run with
  the GrassOracle hooks loaded and crashing at different points (3 launches,
  not 4), wrote our 11 instances. The only difference is the uninitialised aux
  field.
- **Engine-side trace (GrassOracle Stage 1, filtered to seed 299):** the
  engine's position, lighting, rotation and height draws, slope-passing
  candidates and committed words for that cell equal our compiler's, draw for
  draw. The same holds for the plain cell-load fixture and for NGIO resumed at
  launch 4's first stop. Sweeps 1 and 2 crashed at the same points and both
  wrote a 14-instance version. Which version the engine writes depends on the
  session's launch history.
- **Unknown:** the state that adds the 7 draws in those sessions.
- **Three-run scoring:**

  | Leaves | Count |
  |---|---|
  | All three runs agree (single-document) | 5,678, all match |
  | Unstable, matching at least one run | 1,511 |
  | Unstable, matching no run | 21 |
  | Multi-document | 161 |

  With only two runs, launch-history effects that happen to repeat can pass as
  stable, so stable-leaf scoring should use runs that crash at different points.

## 2026-12-18 - The Frostbound engine corpus is reproduced on all but one repeatable leaf

**Status:** Superseded the same day. The one exception is engine run variation (see above).

- **Leaf set:** two engine sweeps and the compiler write the same 7,371 leaves,
  with no failed cells.
- **Single-document leaves:** 6,746 are stable across both engine runs, and
  6,745 of them match (Tamriel 5,010 of 5,011).
- **Multi-document leaves:** 159 of 173 match both runs and 10 match one. In
  the other 4, the differing document also differs between the two engine runs.
- **The exception:** `Tamrielx0013y0023` (MilitaryCampWinterhold). Both engine
  runs write 14 instances there and we write 11, every one at a different
  position. Already ruled out:
  - LAND overrides in the cell or its 8 neighbours (all Skyrim.esm);
  - GRAS parameters (1,224 of 1,225 other stable leaves with the same two
    Merethic grasses match);
  - `iMaxGrassTypesPerTexure` (15 gives the same bytes);
  - CELL quadrant flags (USSEP changes only XCLR).
- **Traced (2026-12-18):** the engine's 14 instances are exactly our quadrant 2
  candidates when quadrants 0 and 1 use 61 random draws before quadrant 2.
  Ours use 54. No change to anchor activation (alpha > 0..39), density-grid
  thresholds, alpha rounding, or draws per slope rejection gives 61.
  **Inference:** among the cell's 42 density candidates, the only fit is that
  exactly one candidate in quadrants 0 or 1 takes an accepted instance's three
  draws (lighting, rotation, height) but is not written. There are 5 possible
  candidates. All six of our rejections there are slopes of 24 to 31 degrees,
  against a 20 degree maximum. Telling them apart needs an engine-side log of
  the candidate loop.
- **Method:** the engine reference loaded the profile's 190 plugins and its
  `[Grass]` and plugin INIs. Its SKSE plugins were NGIO 1.6.4, Address Library,
  SSE Engine Fixes and Crash Logger. Loose interface files, and the assets
  (not plugins) of the face and hair mods, were left out. Without the
  modlist's own SKSE plugins those crash the game while it loads heads and
  menus, and none of them can affect grass.

## 2026-12-18 - The five-master engine corpus is reproduced on every repeatable leaf

**Confirmed:** the options are `--ngio-task-grid`,
`--ngio-append-regenerations` and `--duplicate-land-last-loaded`. With them,
the compiler writes the engine's exact leaf set: 7,610 leaves, with none
missing and none extra. It matches every leaf on which two native runs agree:
6,748 single-document and 169 multi-document leaves. The `instanceAux` field
is uninitialised engine memory and is excluded. The 693 leaves that differ
between native runs remain. The compiler matches one of the two runs on 605
of them. Multi-document leaves come from the engine appending a document on
every generation. Fixed Dimensions worlds always load the square around
`WCTR` (see RESEARCH_LOG 2026-12-18).

## 2026-12-18 - The x-edge face normal is a deterministic engine quirk

**Confirmed (decrypted 1.6.1170 code and corpus):** ID 18772 (`0x2AB450`)
picks the selected VNML only if two float sums of the selected vertex's world
position compare equal. Each sum also adds the stale dword in the caller's
first shadow slot. ID 18754 stores the owning cell's integer Y there. The
equality therefore fails only at world X = 0 in cells with Y ≥ 1. There the
candidate uses the normalized triangle face normal for both the slope test and
the orientation (`0x203E3D`). The engine never rewrites LAND normals after
load: the only writers are the initializer and two VNML copy loops. This
replaces the earlier "load race" inference. With the rule, stable-leaf parity
is 6,704 / 6,747 (99.36 %), and Tamriel is 5,071 / 5,078 (99.86 %). With the engine's
float order for grid centres, these rise to 6,727 (99.70 %) and 5,076. With child-world
default water for absent child CELLs, the total is 6,744 / 6,747 (99.96 %). With the
engine's corner-weight order for the density sample (`0x203A66-0x203B22`), the
stable reproducible set is byte-identical: 6,747 / 6,747, and Tamriel 5,078 / 5,078
(Confirmed). The last three were density draws that `std::lerp` passed by one.

## 2026-12-17 - Byte parity is defined on reproducible leaves; NGIO decides the leaf set

**Confirmed:** two identical stock sweeps disagree on about 9 % of leaves, so
the stock engine is not a deterministic oracle. On leaves that are stable
across runs, the compiler now matches 97.6 % (Tamriel 98.9 %). Most of the
remainder is a seam-local x-edge normal race (**Inference**).

**Confirmed:** ATXT layer-5 alpha is never written natively, so its grass
never activates.

**Confirmed:** which leaves exist is decided by NGIO's greedy 5×5 scheduler,
which the compiler now ports. UseLandData child worlds take parent-LAND
grass. See [ADR-0122](decisions/0122-ngio-task-grid-publication.md) and the
[experiment](experiments/engine-reference-sweep.md).

## 2026-12-17 - Stock engine parity measured on a full five-master corpus

**Confirmed:** with NGIO `Extend-grass-count=false`, the engine writes one type
per grass shape. The compiler's earlier unconditional NGIO duplicate-type rule
was wrong for stock output, and stock is now the default
([ADR-0121](decisions/0121-stock-engine-type-duplication-default.md)).
Of the 6,960 leaves both sides wrote as a single document, 6,420 match the
native corpus (aux ignored).

**Confirmed:** native output for a cell is not a pure function of plugin data.
Some cells generated twice in one run changed content. Some x-edge instances
take a face-normal branch that is context dependent. Byte parity is therefore
defined only for context-stable cells.

**Confirmed:** the engine wrote no four-byte empty leaves. It does write
parent-LAND leaves for UseLandData child worlds. See the
[experiment](experiments/engine-reference-sweep.md).

## 2026-10-09 - Loaded LAND heights include a separate offset

**Confirmed (derived assembly):** the native terrain reader truncates each
accumulated VHGT height before scaling, scatters heights into four overlapping
17 by 17 quadrants, and subtracts a separately stored extent midpoint. Its
ordered minimum/maximum update must be preserved. The compiler's 33 by 33
absolute-height array is therefore not a direct byte representation of native
loaded heights. The probe now also captures exact midpoint bits; the
[experiment](experiments/land-supplier-probe-v1.md#preserve-the-loaded-height-midpoint)
pins the assembly and revised build.

**Confirmed (serialized):** all four disputed LAND inputs have integral, safe
height accumulators and canonical alpha entries. **Unknown:** their actual
native materialized arrays. A separate comparison adapter is being prepared;
production height reconstruction has not changed.

## 2026-10-09 - Fresh runtime matches the recovered supplier code

**Confirmed (later controlled trial):** the reviewed shared-PID runner kept
Skyrim alive through the probe's own two-minute budget with no logged Steam
disconnect. The probe emitted a refused lifecycle timeout and zero target
reads; prefix and authenticated cgroup cleanup succeeded. The
[fourth attempt](experiments/land-supplier-probe-v1.md#attempt-18df-d-transport-survives-target-lifecycle-remains-unobserved)
separates this transport progress from the still-unobserved target lifecycle.

**Confirmed (controlled original-game runtime):** the new probe loaded under
SKSE, observed the exact five stock masters at `kDataLoaded`, and matched all
four complete code windows for LAND initialization/reading and TESFile
seek/copy against the REA-derived image. The
[private run identities and Evidence ID](experiments/land-supplier-probe-v1.md#attempt-18df-b-loaded-code-attestation-then-steam-ipc-exit)
bind this fresh corroboration. A subsequent fatal Steam IPC disconnect ended
the process before target snapshots or reads. The validator refuses the
incomplete capture. **Unknown:** actual LAND suppliers; the failed startup
does not test their selection.

## 2026-10-09 - Native read success requires copied-byte evidence

**Confirmed (derived static):** TESFile Seek can return true after header
decode fails. ReadData can return true for an empty chunk without copying
bytes; a smaller positive buffer request copies `request-1` bytes plus a
terminator. Capture hashes must cover the actual copied payload span.
The [new supplier probe](experiments/land-supplier-probe-v1.md) records these
spans and joins them to private serialized records. **Unknown:** actual
suppliers until native captures pass identity, pairing and payload checks.

## 2026-10-09 - LAND query boundaries and recursive selection are established

**Confirmed (derived static and synthetic instruction emulation):** the loaded
LAND flags-6 query uses truncated-integer remainder tests, ordered triangle
distance ties and a recursive flags-4 query at the snapped vertex. Its final
quadrant/index may differ from the first selected vertex, while Z retains the
first height. The independent exact-binary32 reference matches all 20,663
instruction-emulation cases, including complete buffers and helper results,
with zero mismatches. The [report](research/rea-land-coordinate-query.md)
and [experiment](experiments/land-coordinate-query-emulation.md) retain the
complete comparison scope, precise fields, evidence IDs and identities.

**Unknown:** actual game cache/CELL selection and loaded texture inputs.
This resolves the bounded arithmetic question left by the first REA pass;
it does not identify historical texture pointers or alter grass generation.

## 2026-10-09 - Ignored overrides, ONAM ownership and indexed CELL misses

**Confirmed:** Skyrim skips ordinary records marked Ignored before dispatch.
The compiler now preserves the earlier winner, retains raw source provenance,
and explicitly refuses unsupported TOFT control records. Release validation
passes 61/61 portable tests. The five stock masters contain no Ignored/TOFT
records, and their complete planning events are unchanged apart from timing.

**Confirmed (derived static plus serialized audit):** LAND child admission
consults a TES4 ONAM ownership map, while master-file coordinate lookup uses
WRLD NAM0/NAM9/OFST indexes. Zero indexed entries fail without scanning fallback.
Both later DLCs have zero entries at the two disputed Tamriel coordinates;
the disputed LAND identities are unique, with no competing ONAM owners.
See [the evidence](research/rea-record-admission-and-world-index.md).

**Inference:** Dawnguard is the later ordinary LAND source under the report's
fresh/admitted-state assumptions. **Unknown:** actual runtime state, selected
record/data and native grass output. This narrows the discriminator and does
not authorize selecting a supplier or removing duplicate publication refusal.

## 2026-10-09 - Native LAND source selection has two conditional paths

**Confirmed (derived static):** real `LAND::Load` can update the attached
CELL's LAND object identity/source metadata and conditionally materialize
terrain. Ordinary deferred loading seeks the current LAND FormID in the last
source-list file. Inherited loading recurses through PNAM `UseLandData`
parents, then searches the terminal world's source files backward by CELL
coordinates. The recursive parent branch does not fall back to child files
after failure. Source insertion deduplicates without moving existing entries
and conditionally filters old entries to masters. See the
[REA follow-up](research/rea-land-source-selection.md) for pinned evidence.

**Confirmed:** successful return is insufficient proof of loaded terrain:
the reader has no-read success paths, and the initializer sets its state mask
even after a false read result. Record admission, existing-form/CELL state,
source-list contents and data masks remain necessary context.

**Confirmed (project):** ordinary planning now exposes multiple current LAND
winners per CELL with exact serialized provenance. Five-master validation
matches two conflicts/four candidates and both CELL sources against an
independent raw-header scan; the rebuilt portable suite passes 61/61.
**Unknown:** actual native stock suppliers and downstream grass/save output.
These results narrow the earlier parent-loading unknown to concrete state and
lookup questions; they do not justify last-record selection or changing the
publication refusal. The [next experiment](experiments/land-source-file-selection.md)
records admission, selected file/offset and actual payload reads.

## 2026-10-09 - REA recovers static texture and publication rules

**Confirmed:** the encrypted code-section representation is now understood.
A private derived image matches all 29 complete address-bound ranges in a
retained runtime log (28,264 bytes). REA/Ghidra analysis yields the following
static findings, bound to artifact hashes, exact RVAs and Evidence IDs in the
[report](research/rea-skyrim-static-recovery.md):

- GetLandTexture can return a coordinate-keyed cached pointer before looking
  up CELL/LAND. That branch does not compare worldspace or Z; only non-null
  misses update the cache. V2–v7 probes did not observe this state.
- Selector `0x2A51D0` reads alpha bytes for slots 0–4; iteration 5 contributes
  zero. It uses ordered binary32 scaling/addition, keeps the earlier equal
  alpha, and chooses default on equality with the computed residual. This
  is distinct from the grass-parameter builder's six-alpha behavior.
- The stock grass caller skips the entire save block for a zero-type array.
  A nonzero type with zero instances is a separate case.
- A CELL transition consumes WRLD NoGrass and updates the global grass
  manager enable state, which later gates generation. The generation caller
  does not directly recheck every job's WRLD bit.
- A CELL LAND getter can allocate an object when no LAND is attached, and
  LAND record dispatch loads into the current CELL-associated object.
  Missing authored LAND therefore does not imply a null runtime LAND.

**Inference:** same-key sequential samples may have measured cached results,
and a clean truly zero-type target on the unchanged save path would omit a
new leaf. Neither is a new runtime observation. The earlier anonymous-texture
failure had distinct preceding own-query keys and cannot be blamed on their
direct reuse. Earlier probe provenance remains evidence about the returned
object, not proof of uncached fixture selection.

**Unknown at this first-pass checkpoint:** complete coordinate-query
semantics/cache timing, active NGIO publication, duplicate LAND supplier,
parent loaded-data rules and collision parity. The LAND follow-up above
subsequently established conditional source-selection paths. The
[next discriminators](experiments/rea-derived-texture-and-publication.md)
preserve these distinctions. Four of five additional CGID code-window hashes
match; the writer difference remains explicitly unresolved. F-010 and the
F-281–F-283 encrypted-input results remain valid for their original input,
but no longer block static investigation of the separately identified
derived representation. Production rules and publication gates are unchanged.

## 2026-09-12 - Clean authored empty-cell target is available

**Confirmed (project and independent core input audit):** Tamriel
`(2,-9)`, LAND `skyrim.esm:00A6D7`, has 12 effective texture slots linked
to four present LTEX winners with no GNAM occurrences. The project selects
zero grass types and would encode a four-byte document only under the
explicit empty-cell opt-in. It has no missing LTEX or WRLD NoGrass
confounder, and the retained nonempty native fixture at `(2,-14)` is a
same-world positive control. See the
[experiment](experiments/cgid-empty-cell-publication.md).

**Unknown:** native empty-cell parameter selection, save-call path, and
whether a four-byte, absent, or different leaf results. Offline zero-type
classification does not resolve the writer policy.

## 2026-09-12 - Project LAND census exceeds pinned NGIO default world selection

**Confirmed (pinned source and conditional offline join):** NGIO-NG's
compiled pregeneration defaults skip three named worldspaces, subject to
user INI override. Its direct task grid is the inclusive `[-64,64]` square.
One two-master and 460 five-master winning primary-LAND project jobs fall in
skipped worlds; a disjoint 17,742 five-master zero-type Solstheim jobs lie
outside the direct task square. The project counts and assembles those
jobs, and its start, generation-preflight, and complete events now report
`worldspace_scope:"all-winning-primary-land-jobs"`,
`ngio_worldspace_filter_status:"not-applied"`, and
`ngio_direct_task_grid_status:"not-applied"`. See the
[experiment](experiments/ngio-worldspace-generation-scope.md) and
[ADR-0114](decisions/0114-explicit-all-land-worldspace-scope.md).

**Unknown:** the active NGIO INI, native evaluated-cell set, and actual
per-leaf save decisions. A skipped-world membership is not a missing-CGID
observation; in-grid LAND membership does not prove native writes, while
out-of-grid cells might be affected by an admitted task's neighborhood.
Pinned NGIO source also admits prior progress and `.fail` state as scheduling
inputs; the conditional stock counts hold neither state fixed.

**Confirmed (conditional no-LAND candidate join):** among the previously
bounded in-grid authored CELLs without LAND, the pinned NGIO default
worldspace filter would exclude 28 of 1,353 two-master candidates and
10,458 of 20,529 five-master candidates. The remaining 1,325 and 10,071
are candidate coordinates in default-selected worlds, not native saves. See
the [no-LAND experiment](experiments/cgid-no-land-cell-publication.md).
The 10,425 skipped Apocrypha candidates are precisely the previously
counted both-NoGrass-and-NoLandscape group under this stock order; the
winning WRLD DATA carries both flags. This remains authoring/schedule
evidence, not a native writer branch.
**Inference:** the conditionally selected no-LAND candidate pool retains
115 NoGrass and 16 NoLandscape flag memberships in either stock order, and
none with both flags. This is a scheduling/input partition only.

## 2026-09-12 - LAND-present child worlds retain a parent-selection question

**Confirmed (offline):** 43 primary-LAND jobs in each stock load order have
winning child WRLD PNAM `UseLandData` set. Each has an unambiguous
same-coordinate parent-worldspace project assembly. Twenty-five child jobs
are nonempty; 20 of those differ from their parent assembly, including 13
without the separate NoGrass flag. The strongest unconfounded case is
RiftenWorld `(41,-24)`: child LAND `skyrim.esm:05DB5B` assembles 5,934
project instances while same-coordinate Tamriel LAND
`skyrim.esm:00CCD1` assembles zero. See the
[experiment](experiments/cgid-child-world-land-selection.md).

**Unknown:** whether the native loaded child CELL uses its authored LAND,
substitutes parent LAND, or follows a conditional fallback. The PNAM name
and project-byte difference cannot settle it. [ADR-0113](decisions/0113-keep-child-land-selection-observational.md)
retains project-owned selection and requires loaded CELL/LAND and writer
evidence before a native claim.

## 2026-09-12 - Unresolved stock texture references have one source key

**Confirmed (offline):** the 101 unresolved effective texture layers reported
by either stock load order occur only in 37 CWTestHold LAND jobs. All point
to missing `skyrim.esm:000844`, and all 37 project assemblies are zero-type,
four-byte documents under the explicit empty-cell opt-in. A production-core
audit found no winning record for the key. See the
[experiment](experiments/cwtesthold-missing-ltex-000844.md).

**Unknown:** whether native runtime resolution supplies a fallback LTEX or
creates an empty CGID for these coordinates. This classification narrows the
unsupported source input; it does not establish native parity.
Default generation now refuses all 37 jobs before writing. A separate
`--allow-unverified-missing-ltex` option retains the project interpretation
for comparison; all three unverified-policy opt-ins preserve the prior
two-master project corpus exactly. See
[ADR-0112](decisions/0112-gate-unresolved-land-texture-output.md).
The cell event now names the distinct unresolved LTEX FormKeys so the
unsupported authoring input is visible to callers.

## 2026-09-12 - NoGrass worldspaces contain nonempty offline jobs

**Confirmed (offline, both stock load orders):** eight primary-LAND jobs in
winning worldspaces with serialized WRLD DATA bit 7 have nonempty project
CGIDs: 18,010 instances and 579,696 bytes. The compiler now reports the raw
flag and fails generation preflight for these jobs by default, before writing
any file. All three explicit policy opt-ins preserve the prior two-master corpus
exactly; five-master publication remains separately blocked by duplicate
LAND destinations. See the [experiment](experiments/cgid-no-grass-worldspace-publication.md)
and [ADR-0111](decisions/0111-gate-unverified-no-grass-worldspace-output.md).
When winning WRLD DATA is missing, publication also fails regardless of
opt-in. A private one-tag test in the winning Update.esm WRLD exposed seven
such jobs with no output; changing the older Skyrim.esm record did not.

**Unknown:** whether native generation suppresses grass, writes no leaf,
writes an empty leaf, or writes nonempty data for these coordinates. The
serialized flag name is insufficient to choose any of those outcomes.

## 2026-09-12 - No-LAND CELL publication is a distinct native gap

**Confirmed (two-master offline metadata):** 1,353 unique ordinary exterior
CELL coordinates in NGIO's grid have no authored active LAND child after the
two-master order. The primary-LAND planner has no job for them. One
Update-supplied RiftenWorld target has an adjacent project-nonempty LAND
control; a separate CWTestHold target has no decoded parent worldspace. An
independent harness through the production scanner/resolver/decoder reproduces
the count and selected source offsets. See the
[no-LAND experiment](experiments/cgid-no-land-cell-publication.md).

**Confirmed (five-master authored inputs):** the same core check finds
20,529 unique ordinary no-LAND coordinates in the bounded grid across 43
worldspaces. The Riften target's winning CELL supplier changes to
HearthFires.esm under that load order. These are candidates for native
classification, not a count of missing CGID files.

**Confirmed (decoded WRLD parent flags):** the two-master candidates split
252 parentless / 307 parent-UseLandData / 794 parent-without-UseLandData;
the five-master split is 252 / 307 / 19,970. CommonLib's pinned PNAM enum
names bit 0 UseLandData. **Unknown:** whether the engine's loaded `cellLand`
matches any of these authored hints for a specific CELL.

**Confirmed (decoded WRLD DATA flags):** 10,540 of the 20,529 five-master
no-LAND candidates are in worldspaces flagged NoGrass, 10,441 flagged
NoLandscape, and 10,425 flagged both. The two selected native-test worlds
carry neither flag. The presence or absence of these authoring flags is not
a native save-call observation.

**Unknown:** runtime `cellLand` inheritance or fallback, target-cell
evaluation, and native CGID save/omission. These cells cannot be classified
using the separate LAND-present/zero-grass-type policy or NGIO progress alone.

## 2026-09-12 - NGIO progress is grid bookkeeping, not a per-cell writer trace

**Confirmed (pinned NGIO source):** after one selected CELL task succeeds,
NGIO marks the pending coordinates in its `uGrids` neighborhood done without
calling each neighbor's own `Process()`. Its selected task calls engine ID
`40744` with one loaded CELL. See
[ADR-0110](decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md).

**Unknown:** which neighboring CGID leaves the engine writes and whether it
writes an empty leaf. A progress entry alone cannot prove per-cell native
generation, active LAND selection, or publication; those require direct
target-cell and writer/file evidence.

## 2026-09-12 - Full current-host F-284C staging needs more than a source map

**Confirmed:** the retained twelve-label staging identity set has four exact
local candidates in the inspected paths. Seven current Steam/Proton inputs
have different sizes, gamescope is not installed, and the ignored private
source map is absent. Restoring a locator map alone would not authenticate
those changed inputs. See the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Unknown:** provenance and compatibility of a future reviewed replacement
set. The current-profile F-284B transport proof remains distinct from full
F-284C staging and native launch.

## 2026-09-12 - Inert observer transport works on an exact current-host profile

**Confirmed:** a distinct compile-time CachyOS helper profile passed the
existing pinned-host namespace test and the complete 61/61 CTest suite.
The authenticated current user manager also passed a synthetic opt-in
transport-only run, including sealed descriptors, joined lifecycle,
descendant timeout, and refusal cleanup; no transient units remained.
The former exact pins remain the default and still refuse this host. See the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md) and
[ADR-0109](decisions/0109-compile-time-f284b-host-helper-profiles.md).

**Unknown:** current-host full F-284C staging and real-parent proof without
its private source map, and all native Proton/Wine, loaded-code, and scene
behavior. The production native launch gate stays closed.

## 2026-09-12 - Running user-manager executable file is authenticated

**Confirmed:** the existing current-host `systemd --user` process's
`/proc/PID/exe` has the same inode and SHA-256 as the installed systemd
`261.3-1` executable and cached signed package member. It started after that
package's installation. See the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Unknown:** current-host inert namespace and descriptor-transport behavior.
Executable-file identity alone does not migrate the old observer proof or
open the native launch gate.

## 2026-09-12 - Five-master generation is blocked by two LAND collisions

**Confirmed:** all 52,183 five-master LAND jobs place and assemble
individually, but two Tamriel CELL coordinates have two winning LAND records
for one CGID leaf. One pair encodes 46 instances versus an empty document.
The full generation preflight refuses publication before creating the output
directory. CLI errors now identify both LAND FormKeys and their supplying
plugins, and 60/60 portable
tests pass. See the
[five-master collision experiment](experiments/five-master-land-destination-collisions.md).

**Confirmed:** Dawnguard.esm overrides both affected CELL records and supplies
the new LAND in each override's type-9 child group. Skyrim.esm supplies the
earlier CELL/LAND pairs; Update.esm also overrides one affected CELL.

**Confirmed (conditional offline totals):** selecting one document per
conflict would leave 52,181 unique destinations and either 629,106,345 or
629,108,056 encoded bytes. The 1,711-byte difference is the nonempty versus
empty LAND choice at one Tamriel coordinate. Depending on that choice,
45,094 or 45,095 proposed leaves would be four-byte empty CGIDs. These
counts do not establish a native selection or empty-cell publication policy.

**Inference:** pinned NGIO scheduling obtains one loaded CELL by worldspace
and coordinate. **Unknown:** which LAND that CELL uses, so a native-equivalent
one-file selection is not established. The fail-closed publication policy is
appropriate until that association is evidenced.

## 2026-09-12 - Current-host project CGIDs match the historical corpus

**Confirmed:** a fresh current-host stock two-master generation published
15,648 CGIDs and 438,678,257 bytes. Every CGID decoded and re-encoded exactly
with the strict project inspector; the sorted filename-and-file-hash manifest
is identical to the historical project-generated corpus. See the
[grass-placement experiment](experiments/grass-placement-oracle.md).

**Confirmed:** the newly generated target CGID and retained native target
fixture differ only in 36 bytes occupying nine patch `instanceAux` fields.
Clearing aux fields yields complete 250,410-byte equality; all 7,781 packed
instances match. This is a fresh comparison with a historical native capture,
not a repeat native run.

**Unknown:** native empty-cell and aux-residue load/render policy. The explicit
`--allow-unverified-empty-cgid` option leaves those empty cells unverified,
and no collision-modified equivalence follows from this result.

## 2026-09-12 - Current-host stock logical placement matches prior counts

**Confirmed:** two current Release runs over Skyrim.esm plus Update.esm return
identical cell-event bytes and the prior 88,939,406-candidate /
13,600,394-instance logical totals. Target LAND `00A772` again has 7,781
instances across seven types. No assembly or publication was requested. See
the [grass-placement experiment](experiments/grass-placement-oracle.md).

**At this logical-only checkpoint:** no CGID or native-fixture comparison was
performed. The later generated target comparison is recorded above. The
collision-modified cache gate remains closed.

## 2026-09-12 - Synthetic exact fallback count is now directly observed

**Confirmed:** a test-only call-site trace of the 770 multi-body scenes
observed 1,899 provider classifications per rounding mode and 1,175 or 1,176
actual exact fallbacks. The one-call difference is a verified overlap whose
interval filter certifies only under nearest/downward rounding; body sets stay
identical. See the
[multi-body experiment](experiments/normalized-multi-body-scene-reference.md).

**Unknown:** whether native scenes have this fallback mix or comparable query
cost. This is not a native throughput estimate.

## 2026-09-12 - The stock limit label masked a physical blocker

**Confirmed:** the stock cell with 15,172 direct references already has
physical attachment blockers. Testing its reference cap first mislabeled it
as resource-limited. The corrected builder reports physical blockers and
unsupported identity before applying the unchanged cap to eligible cells.
Repeated controlled census now reports 1,267 physical-blocked and zero
resource-limited cells, with all ready scene/triangle counts unchanged.
Synthetic blocked, unsupported-identity, and eligible limit regressions and
the full 60/60 portable suite pass. See the
[experiment](experiments/nif-collision-direct-cell-scene.md) and amended
[ADR 0030](decisions/0030-bounded-direct-cell-collision-slices.md).

**Unknown:** native scene membership and attachment; no production
collision-modified cache publication is authorized by this label repair.

## 2026-09-12 - Cached Bubblewrap recipe has a one-line hash match

**Confirmed:** the cached CachyOS `0.12.0-1.1` package's recorded PKGBUILD
digest exactly matches the pinned Arch `0.12.0-1` recipe after changing only
`pkgrel=1` to `pkgrel=1.1`. This resolves the recipe-byte candidate from the
earlier host audit; the package's installed `bwrap` bytes were already matched
to its cached archive. See the
[host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Inference:** that one-line release change was used for the build.
**Unknown:** loaded user-manager bytes and inert namespace/transport behavior
on this host. No exact runtime pin or native launch gate was changed.

## 2026-09-12 - Multi-body normalized phantom results match exact body sets

**Confirmed:** a four-triangle scene with two triangles sharing one body
returns the exact rationally classified body set across 770 fixed/mixed
coordinate cases and four host rounding modes, for 3,080 passing provider
queries. No scene build, typed query, or body-ID mismatch occurred. See the
[multi-body experiment](experiments/normalized-multi-body-scene-reference.md).

**Unknown:** native body membership, contact reduction, and shape/margin
behavior. The result strengthens the project-normalized provider, but does
not establish collision-modified cache accuracy.

## Superseded 2026-09-12 - The stock cell initially hit the reference cap

**Confirmed at that checkpoint:** the fresh LZ4-enabled two-master census reproduces the historical
direct-CELL aggregate counts, including one resource-limited cell. A debugger
breakpoint at the actual refusal branch shows 15,172 direct references against
the builder's 4,096-reference cap. The old description of this cell as exceeding
the triangle cap was wrong. See the
[experiment](experiments/nif-collision-direct-cell-scene.md) and corrected
[ADR 0030](decisions/0030-bounded-direct-cell-collision-slices.md).

**Unknown:** native scene grouping and which of those serialized references
would attach to Skyrim's queried scene. This result does not justify raising
the diagnostic cap or publishing a collision-modified cache.

## 2026-09-12 - Installed helper bytes are identified; observer remains gated

**Confirmed:** the systemd package changed to `261.3-1` since the earlier
host audit. The installed `bwrap`, `systemd-run`, and `systemctl` bytes match
their local cached package members, but all differ from retained exact
observer pins. The systemd package's embedded PKGBUILD digest matches a pinned
Arch packaging commit. The existing user manager reports version
`261.3-1-arch`. See the [host audit](experiments/cachyos-runtime-prerequisite-audit.md).

**Unknown:** exact loaded manager bytes and CachyOS bubblewrap build recipe.
Package labels and self-reported version do not establish observer behavior;
the native launch gate remains closed.

## 2026-09-12 - Mixed-coordinate provider classes match the exact reference

**Confirmed (project-normalized scenes):** all 3,846 pinned capsule cases
build one-triangle scenes and preserve the independent rational overlap class
and expected body identity under each of four host rounding modes, for 15,384
provider comparisons. Each mode returns 1,625 overlaps and 2,221 misses
without a refusal or mismatch. The direct interval diagnostic is
ambiguous for 1,627 of the 2,842 one-candidate queries; 1,004 queries have no
candidate at all. The portable suite passes **59/59**. See the
[mixed-scene experiment](experiments/normalized-mixed-scene-provider-reference.md).

**Inference:** source routing plus the direct filter result imply exact
fallback on those 1,627 one-candidate inputs. **Unknown:** native workload
frequency and equivalence. These normalized results do not enable production
collision-modified cache publication.

## 2026-09-12 - Broad-phase rejection can bypass exact predicates

**Confirmed (synthetic):** the retained tangent with radius one binary32 step
smaller is a rationally verified miss, but its provider query has zero triangle
candidates. A separate direct filter probe certifies that miss; the provider
never invokes that filter. The thin coplanar crossing, exact face tangent, and
ordinary triangle-bounds miss each reach one candidate and have an ambiguous
direct filter result. The ordinary interior hit receives an interval
certificate. All five provider classes agree with the rational reference,
and the portable suite passes **58/58**. See the
[timing experiment](experiments/normalized-collision-scene-timing.md).

**Inference:** source routing and the direct filter probe imply the three
ambiguous one-candidate provider queries run exact classification. Timings
vary by witness and between processes, so they do not define a single
fallback cost or native workload throughput.

## 2026-09-12 - Bounded provider query cost depends on miss class

**Confirmed (synthetic):** a correctness-gated 1/4/16-layer scene yields very
different costs for interior hits, triangle-bounds misses, and broad-phase
misses. At 16 layers, median capsule costs are 5.947 microseconds for an
interior hit, 91.318 microseconds for a triangle-bounds miss with 16 candidates
per query, and about 0.026 microseconds for an above/outside miss with zero
candidates. The independent rational subset and all 56 portable CTests passed
at this checkpoint. See the
[timing experiment](experiments/normalized-collision-scene-timing.md).

**Inference:** a single all-hit tile timing does not support a throughput
forecast. **Unknown:** how frequently these classes occur in native Skyrim
scenes, native collector equivalence, and end-to-end collision-cache cost.
Production collision-modified cache publication remains disabled.

## 2026-09-07 - Host migration requires renewed observer evidence

**Confirmed:** current bwrap, systemd-run, and systemctl differ from the former
host's exact byte identities. Correct ownership and mode do not satisfy those
pins. The [read-only inventory](experiments/cachyos-runtime-prerequisite-audit.md)
records the current files and installed package metadata. **Unknown:** loaded
manager identity and behavior on this host; no observer or game experiment ran.
The portable suite passes independently of that remaining runtime boundary.

## 2026-09-07 - Exact normalized ray and area repair

**Confirmed:** shared BVH/brute-force agreement was insufficient evidence for
ray boundary accuracy. Both could miss an inclusive vertex endpoint or accept
an excluded exact endpoint. Conservative interval slabs, exact edge/endpoint
decisions, and exact binary32 fraction rounding now match the independent
reference on 506,560 policy comparisons. Unrepresentable excluded endpoints
remain explicit unsupported outcomes, never silent misses.

Exact shared triangle-area validation retires the earlier vertex-order-sensitive
admission defect. Newly admitted mixed-scale geometry passes both ray and
capsule/provider integration; the final capsule reference sample is 103,846
cases with no mismatches. At that checkpoint, the portable suite passed 54/54.

Contact position and normal are still approximate diagnostics. A follow-up
maximum-coordinate audit also repaired contact-publication overflow under
directed rounding: exact endpoint positions retain their input bits, and
interior positions stay within the segment's coordinate bounds. Native scene
membership, transforms, margins, collector order, and collision-modified cache
equivalence remain **Unknown**. See the
[ray experiment](experiments/normalized-ray-exact-classification.md) and
[ADR 0108](decisions/0108-exact-ray-boundaries-and-triangle-area.md).

## 2026-09-07 - Normalized capsule tangency requires exact classification

**Confirmed:** the previous rounded segment/triangle distance calculation
could report empty space for both a nearly parallel coplanar crossing and an
exact nonintegral face tangent. Simple unit tangency fixtures did not expose
these failures. Replacing only the cancelling Gram determinant did not repair
the rounded final comparison.

The v2 project-normalized policy compares exact rational squared distance and
radius for accepted binary32 geometry. The provider's faster classifier returns
only classes certified by outward-rounded intervals or the exact fallback;
diagnostic binary64 distances never determine overlap. The independent initial
100,402-case sample, mixed-exponent/rounding cases, sanitizer checks, and fixed
provider regressions support the repair. Details and limitations are in the
[experiment](experiments/normalized-capsule-exact-distance.md).

**Unknown:** native Havok margins, tolerances, transforms, scene membership,
and pair order. The shared validator limitation found in this first phase is
retired by the exact-area follow-up above. This result does not
authorize production collision-modified CGID output.

## 2026-09-01 - F-284C production-shaped sealed staging boundary

**Confirmed:** the opt-in native/test-linked F-284C executor adds 12 fixed
private/artifact descriptors to the accepted 23-descriptor joined map,
crosses the actual local user-manager and held-bwrap boundary, and enters the
real service cgroup/descriptor-broker lock path. It creates fresh
descriptor-rooted runtime/capture leaves below the exact private parents,
stages and re-verifies the fixed production-shaped surface, then runs the
shared exact-prefix scanner and `f284b_cleanup_owned_processes` against one
inert synthetic child. Two distinct exact units passed with deterministic
`runtime_launched:false`, `staging_integration:true`,
`retry_performed:false`, zero survivors, client EOF/reap, exact collection,
and exact fresh-leaf removal. Public-tree mutation and retained hostile
startup fixtures produced no marker; missing input and all 35-slot map attacks
refused before manager I/O.

**Boundary:** this confirms only the inert staging cgroup/lock/root/surface
and synthetic-prefix cleanup path. It does not execute Gamescope, Proton,
Wine, Skyrim, Steam, modlists, or loaded-code attestation. Production runtime
cgroup ownership, production prefix cleanup, private-input compatibility, and
production wiring remain **Unknown**. `/usr`, `/bin`, `/lib*`, `/etc`, Python,
systemd, and bwrap are broad trusted-host read-only surfaces, not sealed or a
confidentiality sandbox. Gate 0 and public wrapper refusals are unchanged.

Current bootstrap identity is 77,624 bytes/mode `0755`, SHA-256
`10fd0190b1fb17bed38030e0adde5b65ba9d6bc2dd4fbf255799e8118e8f31df`; current
manifest SHA-256 is
`12be71ea304f469591ad43eb6089700523ceace687e89261d0006b608fa9ba3f`.

## Historical/superseded - 2026-08-31 - F-284B joined manager-to-bwrap sealed lifecycle boundary

**Confirmed (explicit opt-in synthetic live evidence):** native snapshots,
23-name systemd `OpenFile` transport, the held authenticated bwrap executable,
and the existing sealed `f284b_fixture_lifecycle` now form one process-free
proof on the local user manager. The fixed name-set digest is
`2f769fdb4ef60b77dfa2b7a713de276f4b3456e79d90b09cc9b0919844103b0a`; project
inputs retain all four seals and exact identities. The terminal identifies
executed, sourced, validated-only, and refused roles and says
`runtime_launched:false`.

**Confirmed (joined lifecycle/attacks/cleanup):** post-snapshot public-tree
mutation, retained hostile startup files, high-FD descriptors, and malformed
joined maps do not alter output or execute markers. Two normal units plus fixed
joined completion and outliving output-holder timeout units cross the manager,
invoke held bwrap, execute the sealed lifecycle, and emit descendant markers
from inside that lifecycle. The lifecycle creates and scans a synthetic private
`/prefix/data/prefix`; a second sealed scan proves zero prefix survivors.
All units reach EOF/reap and are collected by exact unit name. Four additional
joined prefix failure modes (child-before-ready, stall-before-release,
no-done, scanner-failure) cross the same 23-descriptor chain and return typed
refusal with no final lifecycle terminal or FIFO residue; they are distinct
from the service-level output-holder timeout. The bwrap host surface is
authenticated before transport but is not itself a sealed project input.

**Confirmed (review correction):** the joined mutation barrier writes actual
joined-specific `BASH_ENV`/`ENV`, exported-function, and `sitecustomize.py`
fixtures and retains them until exact unit collection; all normal, descendant,
and prefix-failure joined modes assert no marker. Prefix scan timing is
handshake-based: a direct Python child
sets the exact cwd and initial prefix environment, signals on a private ready
FIFO, waits for release, acknowledges completion on a private done FIFO, and
is directly reaped before the zero-survivor scan. The parent pre-opens every
FIFO read/write endpoint and performs bounded descriptor I/O; scanner helpers
receive no handshake descriptors. Failure cleanup terminates the exact direct
child, escalates boundedly, waits once exit/zombie is established (the direct
unreaped child prevents PID reuse), closes all endpoints, and checks FIFO
removal. This removes the former arbitrary sleep assumption.

**Unknown:** this does not establish production runtime wiring, real
cgroup/prefix ownership cleanup, loaded-code attestation, runtime descendants,
other-manager portability, or private-input compatibility. Gate `0` remains
closed; no runtime or unrelated unit was accessed.

Historical/superseded checkpoint Release bootstrap was 73,528 bytes, mode
`0755`, SHA-256
`aef54b166849828bfc10fec1c29a3b96df41a52bdc3173b5b6be8356a9f99958`, with no
ELF Build ID. The current manifest is 9,976 bytes /
`46e8f6e87246c3aca9e3611c8d63b5ab99f30cb1d09a93df0784d0b8b34936cd`.

## Historical/superseded - 2026-08-31 - F-284B live user-manager sealed descriptor transport

**Confirmed (opt-in synthetic live evidence):** the native test-linked core
crosses the local systemd `259.8-1.fc44` per-user manager boundary with one
unique transient service. It retains the native-authenticated manifest and
all 20 sealed memfd components until manager admission, supplies them only
through repeated `OpenFile=/proc/<caller-pid>/fd/N:<fixed-name>:read-only`
properties, and receives them in the service as the exact 22-entry ordered
`LISTEN_*` contract. The embedded sealed verifier reports fixed name-set
digest `a944c42347b352e656d7ec42678471a2752a678f0c9034bc15cc96e5ef2aa5a6`,
all four seals, exact identities, and `runtime_launched=false`.

**Confirmed (barriers):** after snapshot, the synthetic public tree is
mutated while the manager transport runs; the service sees only the original
sealed bytes. Actual Bash `BASH_ENV`/`ENV` and Python `sitecustomize.py`
fixtures remain on the host throughout execution; hostile PATH, CDPATH,
SHELLOPTS, BASHOPTS, PYTHONPATH, PYTHONHOME, exported functions, and project
root environment state do not execute or appear in the verifier environment.
The negative validator covers missing, duplicate, reordered, swapped, extra,
unsealed, wrong-size, wrong-digest, valid-sealed-unregistered, stale source,
and invalid unit forms without manager I/O. Two live repetitions used
distinct units and proved direct client reap, output EOF, exact collection,
and post-run `not-found` state.
Fixed verifier fixtures also cover a normal forked-child completion and an
outliving output-holder timeout; the parent performs exact-unit cleanup before
accepting EOF and reports typed timeout evidence without a survivor.

The service is a bounded inert verifier with `Type=exec`, `KillMode=control-group`,
`PrivateTmp`, `ProtectHome`, `ProtectSystem=strict`, `PrivateNetwork`,
`NoNewPrivileges`, restrictive umask, and no restart. `/usr/bin/systemd-run`,
`/usr/bin/systemctl`, `/usr/bin/python3`, and the manager's standard host
execution surfaces are trusted host inputs, not sealed project bytes or a
confidentiality sandbox. The live executable is opt-in and not a default
CTest registration. Gate `0`, wrapper refusals, and production runtime wiring
are unchanged.

**Unknown:** this confirms descriptor transport and cleanup only for this
local user manager and inert service. It does not establish production
lifecycle/helper wiring, cgroup/prefix runtime cleanup, manager behavior on
other hosts, runtime descendants, Steam/Proton/Wine/Gamescope/Skyrim behavior,
private inputs, or loaded bytes. No runtime, private run root, Fluorine, or
unrelated user unit was accessed.

## Historical/superseded - 2026-08-31 - F-284B sealed fixture lifecycle migration

**Confirmed (offline/process-free):** the existing process-free F-284B fixture
lifecycle now runs inside the authenticated inert namespace from the native
20-component sealed map. The lifecycle shell sources sealed observer/cgroup,
process-lifecycle, and LAND helpers; sealed Python executes the packet,
runner, descriptor broker, fixture-safe root helper, fake child, normalizer
and its contract/spec dependency, writers, and scanner capture. The native
contract fixes labels, destinations, sizes, hashes, roles, and mounts; after
the barrier no public-root lookup or sibling fallback is possible. The
terminal explicitly separates executed/sourced roles from validated-only
data-only/unsafe roles and intentionally refused public shell actions.

**Confirmed (attacks):** public same-inode mutation and leaf replacement for
all migrated roles leaves sealed output unchanged and markers absent. Map
deletion, duplicate/swap, wrong size/hash, unsealed, and unregistered
descriptor cases refuse before namespace execution. The process-free proof
uses private tmpfs roots and broad trusted-host read-only execution surfaces;
those host surfaces are not sealed and do not provide confidentiality. Its
EOF/process-group/reap result is proof-tree cleanup, not production
cgroup/prefix cleanup. Gate `0` remains unchanged.

**Unknown:** production lifecycle/helper wiring, live manager transport,
runtime descendant cleanup, loader compatibility, Proton/Wine/Gamescope,
Skyrim, private inputs, and loaded bytes remain unobserved. No runtime,
user-systemd, private root, or proprietary input was accessed.

## Historical/superseded - 2026-08-31 F-284B Phase 2 inert private namespace

**Confirmed (offline/process-free):** the authenticated bwrap FD can create
the reviewed inert namespace on this host. The native test executor starts
from a tmpfs root with unshared namespaces, new-session and parent-death
cleanup, broad trusted-host read-only execution surfaces for Python (`/usr`,
`/bin`, `/lib`, `/lib64`, `/etc`, `/proc`, `/dev`), and private tmpfs
`/home`, `/prefix`, and `/runtime`. Those host surfaces are not sealed and do
not provide a confidentiality sandbox. It mounts the manifest and every one
of the 20 fixed project components from sealed memfds, executes only the
sealed verifier, and never exposes the project root. The verifier confirms
identity/hash, read-only behavior, private writes, isolated environment,
absence of project paths and arbitrary FDs, and deterministic success.

The authenticated command builder itself is closed to
`/sealed/<single-safe-name>` destinations (ASCII letters, digits, `.`, `_`,
and `-`); nested/traversal, host/runtime, duplicate, and unsealed overlays
are refused before a command vector is emitted.

**Confirmed (attack barriers):** same-inode mutation of every public helper
and public replacement of packet, manifest, and lifecycle leaves cannot
change sealed execution. High descriptors survive only as the explicit
sealed set to the boundary; unlisted descriptors are closed. Duplicate,
traversal, missing, unsealed, substituted/wrong-mode helper descriptors and
bounded timeout all refuse safely. Normal and forced-timeout verifier
fixtures spawn descendants that retain the output pipe; success requires EOF
and an empty proof process group, while timeout group-kills and reaps the
proof. This is inert proof-tree cleanup evidence, not production cgroup/prefix
cleanup. The public native `--launch` remains a literal gate-0 refusal before
namespace/root/runtime creation, and wrapper public actions remain typed
refusals.

**Unknown:** this proves the process-free native namespace primitive and
production-shaped source snapshot map, not production helper/lifecycle
migration, live manager transport, runtime helper compatibility,
Proton/Wine/Gamescope behavior, loaded bytes, or production namespace wiring.
Those remain Phase-2 residuals; gate `0` is unchanged.

## Historical/superseded - 2026-08-31 F-284B Phase 1 immutable native boundary

**Confirmed (offline/process-free):** `ogc_f284b_bootstrap` is the sole
reviewed native entry for the fixed F-284B actions. Its first operation clears
inherited environment state and establishes only absolute host-tool and locale
settings. Build-generated identities pin the manifest and all 20 project
helper sources; each source is opened canonically with no-follow semantics,
bounded-hashed/copied, and sealed in a memfd. The native preflight and print
paths execute the packet only from its sealed descriptor through
`/usr/bin/python3 -I /proc/self/fd/N`; packet immutable mode validates every
component from sealed descriptors, not public sibling paths. Gate-0 launch
authenticates the same source set and refuses before root/runtime creation.
The shell runner is fixture-only: all three public actions typed-refuse
immediately and never probe or execute an ELF.

**Confirmed (offline):** deterministic release rebuilds are byte-identical and
contain no ELF build-id. Native CTest is `1/1`, configured offline CTest is
`52/52`, and the existing focused F-284B/runner/v8 suite is `58/58`.
Same-inode mutation, public-leaf swap,
high-FD, oversize, digest/identity, full seal, strict mount, and hostile
environment barriers pass. Native project-root tests cover all 20 sealed
components, post-snapshot packet/manifest mutation, packet output retention,
and zero unlisted descriptors after closure. The wrapper refuses before any
candidate path is accessed; tests cover missing, symlinked, malicious, and
replaced canonical-looking artifacts with no legacy marker execution. The
At that historical Phase-1 checkpoint, the strict bubblewrap command builder
only returned a descriptor-backed command vector; it never executed bwrap.

**Historical Phase-1 blocker:** held-FD shell behavior then remained
replacement-resistant but is not immutable. The lifecycle, broker continuation,
observer/cgroup/scanner/capture helpers, root helper, writers, normalizer
dependency, and final synthetic-child source still required migration to
sealed snapshot execution; namespace execution was not yet implemented at
that checkpoint. The current process-free proof is recorded above. No live
runtime or private run root was launched or inspected; production integration
remains false and gate `0` is unchanged.

## Historical/superseded - 2026-08-31 F-284B native clean bootstrap and sealed snapshots

**Historical/superseded evidence (offline/process-free):** F-284B then had a native Linux entry
point and a tested sealed-snapshot primitive. Hostile shell environment
variables cannot precede native mode admission. The future bwrap namespace
command shape accepts descriptor-backed mounts and private tmpfs locations but
is not executed; this phase proves snapshot immutability and command-shape
validation only, not that every existing F-284B helper has migrated to those
snapshots.

**Historical/superseded validation:** native bootstrap CTest is `1/1`, configured
offline CTest is `52/52`, focused F-284B/runner/v8 is `56/56`, shared observer
is `99/99` with one opt-in skip, and synthetic-only broad Python is `820/820`
with six ordinary skips. No runtime was launched and production integration
remains false.

**Unknown:** namespace execution compatibility, live manager/cgroup behavior,
Proton descendants, loader activation, and loaded module bytes.

## Historical/superseded - 2026-08-31 F-284B consolidated held-surface correction

**Confirmed (offline/process-free):** the F-284B future owner path has a
single descriptor-authenticated packet/helper boundary. Point-of-use checks
cover the held helper bytes and direct Proton/Gamescope inputs; staged
directories and every required staged file are revalidated descriptor-
relatively. The real-launch gate is still literal `0`, so no runtime result is
claimed.

**Confirmed (validation):** focused F-284B/runner/v8 is `56/56`; shared
observer tests are `99/99` with one opt-in real-scope skip; offline CTest is
`51/51`; synthetic-only broad Python selection is `820/820` with six ordinary
skips. The four real-input GetLandTexture modules and v7 module were omitted
to prevent private-path LAND validation, in addition to the five prohibited
live systemd test IDs. Older generic discovery counts are superseded.

**Unknown:** no live manager, Proton, wineserver, loader, or loaded-code
behavior has been established; production integration remains false.
Older same-day F-284B validation counts below are historical and superseded.

## Historical/superseded - 2026-08-31 F-284B registered descriptor-I/O broker continuation

**Confirmed (offline/process-free):** the inner lock continuation uses the
already registered manifest-authenticated descriptor-I/O FD and revalidates
its identity before broker execution. The prior redundant unregistered
re-hold path is removed. The production-shaped regression proves that the
registered FD executes the continuation after sanitization, while an
unregistered duplicate and unrelated inherited descriptor are closed.

**Confirmed (validation):** focused F-284B is `34/34`; combined coverage is
`187/187` with one opt-in real-scope skip; safe Python is `880/880` with 15
skips and five prohibited live user-systemd RNAM tests excluded; offline
CTest is `51/51`. No runtime or user-systemd service was launched. The gate
remains literal `0` and production integration remains false.

**Unknown:** this does not establish descriptor transport across a live
user-manager re-exec, Proton/wineserver behavior, loader compatibility,
cleanup of live descendants, or loaded-code results.

## Historical/superseded - 2026-08-31 F-284B held descriptor boundary completed offline

**Confirmed (process-free):** inherited scanner validation uses bounded
offset-independent hashing, and descriptor-mode prefix scanning exercises both
the primary scanner and capture helper on held descriptors. The final-child
boundary sources the held observer lifecycle after public-leaf replacement,
closes every sensitive helper descriptor including the lifecycle itself, and
retains only the capture/runtime/overlay plus Gamescope/Proton keep-list.
Parent mode tokens are serialized as canonical octal text (`700`) across
descriptor broker exports.

**Confirmed (validation):** focused F-284B is `33/33`; the combined suite is
`186/186` with one opt-in real-scope skip; safe Python discovery is `879/879`
with 15 skips and five prohibited live user-systemd RNAM tests excluded;
offline CTest is `51/51`. No runtime or systemd harness was launched. The
launch gate is still literal `0` and production integration remains false.

**Unknown:** live user-manager re-exec descriptor transport,
Proton/wineserver reparenting, runtime overlay compatibility, and loaded-code
results remain unobserved. These process-free integrations do not authorize a
future launch.

## Historical/superseded - 2026-08-31 F-284B final descriptor identities

**Confirmed (offline/process-free):** the final F-284B packet binds the
settled descriptor broker (16533 bytes,
`c9041d64f119c1ca58e4d8208d7845499d76d48116e7345b6aa42035651665e9`),
lifecycle library (58257 bytes,
`3a0cbb46d2fe1fa096db886501c622b066bb3f92c286e3d2863709b4932883cf`), and
shell runner (6887 bytes,
`3590b214c9ca412da133521bde1660a96a06151704df68e737023ad461afc315`).
The manifest is 9720 bytes and preflight reports 19 components plus 11
private inputs. Focused F-284B/F-284/v8 coverage is `43/43`; safe discovery
is `870/870` with 15 skips and five prohibited live tests excluded; offline
CTest is `51/51`. This changes no runtime conclusion: the launch gate is
closed, live loader behavior is Unknown, and production integration remains
false.

## Historical/superseded - 2026-08-31 F-284B source authentication correction

**Confirmed (offline/process-free):** the F-284B observer boundary has no
mutable-path source fallback. Production owner setup holds the packet,
observer scripts, writers, normalizer, scanner, descriptor broker, and (when
the future vector is present) the public shell runner before using them. The
service opener receives the expected runner identity from held packet output;
the replacement regression refuses mutated runner bytes before any root or
child. The lock continuation keeps authenticated parent/lock descriptors
through the held lifecycle exec, and the exact closer keeps the authenticated
Proton/Gamescope descriptors while closing non-kept descriptors.

**Unknown:** these are process-free descriptor and fixture results only.
User-systemd re-exec, Proton/wineserver reparenting, live prefix cleanup, and
loader compatibility remain unobserved. The readonly launch gate is still
closed and `production_integration=false` remains unchanged.

## Historical/superseded - 2026-08-31 F-284 loaded-code attestation is process-free and launch-closed

**Confirmed:** schema 8 is a dedicated one-shot loaded-byte attestation mode,
not an extension of the v7 content experiment. Its native contract binds
runtime `1.6.1170.0`, role `loaded-code-01`/repetition `1`, Address Library
target `13348 -> 0x1A0450` (adjacent `13349 -> 0x1A05C0`), size `349`, and the
authenticated disk interval digest. The native boundary checks the main
module's bounded PE64 header, checked RVA range, committed readable
executable pages, and hashes exactly the target span. Output is digest-only.

**Confirmed (process-free):** strict schema-8 framing/normalization and
descriptor-rooted fake lifecycle tests pass; fake output cannot create native
terminal/envelope evidence. Preflight creates no roots and prints a sanitized
review-gated command. The nominal `--launch` action is explicitly refused
before root creation: schema 8 has not yet been hosted by the reviewed cgroup
plus dedicated-prefix lifecycle machinery used by the LAND runners. No
runtime was launched.

**Confirmed (F-284 evidence-integrity repair):** the fake child has a separate
schema-1 `loaded-code-attestation-fake-v8` namespace and emits only
`LoadedCodeFake.json` (or no fake artifact for the missing mode), with
`native_execution=false` and `production_evidence=false`. It does not invoke
the production contract validator. The full runner was exercised for every
fake mode; every regular capture artifact, including runner outcome and
lifecycle records, was rejected by production normalizer validation and
publication, and no native terminal or envelope was created. Focused tests are
`18/18`; this proves only the process-free fake boundary.

**Unknown:** no live module bytes were observed. A future independent review
must authorize exactly one run before any `match`/`mismatch` conclusion is
published. This milestone does not reconstruct or promote LAND selection;
`production_integration=false` remains required.

**Confirmed (offline hardening):** the page gate binds the target to committed
`MEM_IMAGE` executable pages allocated by the main module, while the runner
binds canonical stock-image/plugin identities before root creation. Helper
output is polled through capped, owner-only temporary files with bounded
timeouts. These properties are process-free and do not turn the source package
identity into a loaded-module attestation.

**Confirmed (identity correction):** the terminal's artifact field is a stable
contract digest, not a hash of the DLL containing the field. A future reviewed
host boundary must authenticate the rebuilt plugin externally and carry its
exact digest in the envelope. The uninvoked draft path describes a private
overlay beside `SkyrimSE.exe`, Address Library staging, private SKSE-log
collection, and process-group cleanup, but those layout/dependency and
Proton/wineserver ownership claims are not launch evidence. They remain
**Unknown** until the reviewed cgroup/prefix boundary is integrated and tested
process-free. No launch-ready claim is made.

## Historical/superseded - 2026-08-31 F-284B launch-readiness packet is launch-closed

**Historical/superseded (process-free):** the earlier shell-owned F-284B packet authenticated a
9720-byte manifest containing 19 project component identities and 11 fixed
private dependency identities, including the stock image, SKSE loader,
Address Library, Proton, Gamescope, Steam clients, wineserver, Wine64, and
both ntdll files. It binds descriptor-rooted overlay locations, no
Plugins.txt/ESP activation, exact `env -i` intent, terminal-first publication,
no retry, and the reviewed cgroup plus exact-prefix/pidfd ownership boundary.

**Historical/superseded (process-free):** the earlier shell design's preflight
and command printing created no roots and validated the packet before refusing
the nominal launch gate. The current reviewed Phase-1 entry is the direct
`build/offline/ogc_f284b_bootstrap` ELF; the convenience wrapper's public
actions are typed refusals and never validate or execute a native artifact.
Only explicit fake-child and fixture-lifecycle actions remain available
through the wrapper. The former Python process-group implementation is an
unconditional closed stub. Fake lifecycle tests remain separate and do not
authorize the real path.

**Unknown:** cgroup service bootstrap, membership identity, pidfd cleanup,
reparented Proton/wineserver census, private overlay resolution, dependency
sufficiency, native log collection, live loaded bytes, and Skyrim loader
compatibility remain unobserved. This packet is launch-readiness evidence only;
it is not a launch result and does not change `production_integration=false`.

**Confirmed (process-free implementation):** the concrete source-only
F-284B lifecycle library now owns the future orchestration. It calls the
reviewed cgroup bootstrap/hold/enable functions through the public runner,
creates and holds both fresh role-bound roots relative to authenticated
parents, stages every manifest dependency with fixed mode/size/digest checks,
and uses descriptor-rooted overlay, complete contract environment, bounded
native-log collection, shared prefix/pidfd cleanup, and terminal-first
publication. The process-free fixture drives the same admission, cleanup,
survivor, and publication functions with inert callbacks, including cleanup,
reparent, and publication-failure states. The readonly launch gate remains
closed, so these checks do not prove systemd, Proton, loader, or live module
behavior.

**Confirmed (process-free admission correction):** the future shell vector is
validated against the fixed manifest identities and explicit owner class
before scope bootstrap and again after inner cgroup admission, including
canonical non-symlink source paths and exact project helper paths. The shared
`env -i` re-exec receives the bounded review token as argv and the inner runner
sets it only after marker validation. Descriptor-relative copies use shell
permission strings and verify destination size, owner, mode, and digest. The
former Python direct-real/process-group symbols are absent; the gate remains
closed.

**Confirmed (process-free post-capture failure finalizer):** once both roots
are held, every setup/native-log/publication failure passes through one guarded
fallback after exactly-once measured cleanup. Without a durable native terminal
the fallback publishes malformed runner and lifecycle records; with a durable
native terminal followed by envelope/publication failure it publishes only a
typed runner failure and never a coherent lifecycle. Focused state-machine
coverage is `43/43`; safe discovery is `868/868` with 16 skips after five
prohibited user-systemd/real-scope tests were excluded. No runtime was launched.

## 2026-08-31 - F-283 ordinary PE mapping cannot explain target bytes

**Confirmed (offline, authenticated inputs):** the exact target interval
`0x1A0450..0x1A05AD` is backed by one executable PE section. Preferred-base
section mapping preserves its authenticated raw digest
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e` with no
zero-fill. The base-relocation directory has `967` blocks and `169714`
records (`169254` `DIR64`, `460` `ABSOLUTE`), with zero patch spans
intersecting the target. The selected import, base-relocation, load-config,
IAT, and delay-import directory ranges do not overlap it.

**Conclusion (bounded scope):** ordinary PE section mapping and base
relocations cannot account for a changed interval or the invalid x64 sequence
at offset `4`. This does not establish live loaded bytes and is not a general
loader, DRM, or self-modification audit. The canonical analyzer/validator
result is `standard-section-mapping-preserves-interval`; the evaluator still
returns `selection=not-admitted` and `production_integration=false`.

**Unknown:** the on-disk/loaded representation correspondence, DRM/packing/
transformation, Address Library runtime meaning, and other loader writes. No
qualifying loaded-module/RVA byte attestation exists in the retained evidence
set. The smallest decisive next action is one newly reviewed minimal
loaded-code byte attestation with exact module/RVA/interval identity; do not
execute it from this finding.

Focused F-283 tests pass `9/9`; two authenticated real analyses are
byte-identical. No runtime, run-03, or private evidence mutation occurred.

## 2026-08-31 - F-282A sealed descriptor hash and on-disk representation

**Confirmed (offline/process-free):** production `DecodeDescriptor` hashes the
actual bytes read from its sealed 349-byte descriptor and requires the digest
to match both the caller assertion and the canonical interval digest. A
project-authored noncanonical sealed vector asserted as canonical is refused
as `expected-hash` before decoding, with zero semantic facts. Synthetic CFG
vectors remain confined to the explicitly unbound test worker.

**Confirmed (real input):** Zydis still returns the exact deterministic
`decode-failed` at offset `4`, with zero instruction, edge, call, terminal, and
byte-ownership facts. The authenticated on-disk interval is not a valid
contiguous x64 function body at that offset. This is not evidence of a Zydis
coverage bug.

**Unknown:** whether the discrepancy reflects on-disk versus loaded-code
representation, DRM/packing/transformation, or unresolved Address Library
meaning. No cause is asserted. The bounded next action is
`on-disk-to-loaded-code-correspondence-audit`, after independent review only;
that audit has not started. Production integration remains false.

## 2026-08-31 - F-282 initial exact Zydis decoder boundary (superseded by F-282A)

**Confirmed (offline):** a descriptor-only native helper built against pinned
Zydis `4.1.1` authenticates the F-281 interval contract and performs bounded
reachable decoding from entry offset zero. The exact supplied interval does
not produce a complete structural model: Zydis returns `decode-failed` at
offset `4`, with zero emitted instructions, edges, calls, terminals, and
claimed bytes. The result repeats byte-for-byte through the authenticated
sealed-input supervisor.

**Confirmed (privacy/evaluation boundary):** the canonical F-282 spec and
validator bind the source pins, helper identity, input identity, `.pdata`
counts, interval hash, and refusal result. The evaluator is structural-only,
returns `selection=not-admitted`, and keeps production integration false.
The v7 content bridge remains provenance-only and cannot repair or replace
missing static instruction evidence.

**Conclusion:** the initial F-282 result is retained as historical decoder
evidence. The current scientific interpretation is that the authenticated
on-disk interval is not a valid contiguous x64 function body at byte offset
`4`; it does not recover GetLandTexture semantics or justify a helper target.
The next smallest decisive milestone, after independent review, is the bounded
on-disk-to-loaded-code correspondence audit.

Focused F-282 tests are `8/8`; the new native/Python CTest boundary is `2/2`,
the existing offline CTest remains `48/48`, and safe full Python discovery is
`823/823` with 11 prohibited user-systemd skips. No runtime was launched.

## 2026-08-31 - F-281A authenticated TES::GetLandTexture decoder boundary

**Confirmed (static, offline):** Skyrim AE `1.6.1170.0` ID `13348` maps to
RVA `0x1A0450`, adjacent ID `13349` maps to `0x1A05C0`, and PE `.pdata`
contains exactly one authenticated interval `0x1A0450..0x1A05AD` (349
bytes), SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.
The CommonLibSSE-NG declaration and relocation are pinned to commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, `TES.h:67-76` and
`TES.cpp:118-123`.

**Confirmed (process-free):** the bounded analyzer authenticates the supplied
image, Address Library, and `/usr/bin/objdump` identities, then decodes from a
held descriptor/memfd boundary, revalidating the sealed image after child exit,
and emits a deterministic privacy-safe semantic schema. ObjDump returns a
bounded listing whose target starts with an
undecodable instruction, so the canonical IR is
opaque with zero instructions, calls, memory effects, predicates, or returns.
The validator
rejects identity, ordering/coverage, CFG, effect, and schema mutations. The
evaluator is structural-only (`selection=not-admitted`, production integration
false).

**Conclusion:** this milestone authenticates a function boundary but proves no
selection rule. The v7 content bridge remains provenance-only and cannot
promote K0/K1/K2 to a selected texture. The next smallest decisive helper is
an independently reviewed decoder that can recover instruction boundaries in
this exact window; no helper target is admitted until that succeeds.
Coordinate transforms, neighbors, interpolation, weighting, ties, and general
LAND behavior remain Unknown.

Focused static tests are `21/21`; safe process-free Python discovery is
`814/814` with 11 skips: prohibited user-systemd harnesses were disabled and
existing environment-gated tests remained skipped. The
native offline CTest remains `48/48`; existing DLL/ZIP identities are
unchanged and no native rebuild is needed.

## F-280 v7 run-02 bounded refusal and production framing (2026-08-31)

**Confirmed (retained private evidence):** exactly one reviewed `run-02`
command exited `1` after `25.479` seconds, with no retry. Its native raw log
is mode `0600`, size `1173`, SHA-256
`8f79d93bb691e6a9ee68c4e32ace83331a0d4574b1de2b63a3db8882ef7b0718`.
Setup telemetry is mode `0600`, size `151`, SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`.
The retained Proton log is mode `0600`, size `338876`, SHA-256
`d931af1c7267739e3130ff8ad3d60c17b9dde64e3ca913868316cc101cebb91c`;
Gamescope is an owner-only zero-byte log with the standard empty-file
SHA-256. No relevant survivor was observed, and no private bytes are copied
into tracked evidence.

**Confirmed (retained native terminal):** the probe reached the exact active
and admitted gates and emitted schema-7 `run-02`/repetition-2 refusal at
case 2, point 2, with zero observations. The bounded relations were
`other`, `zero-form-id`, `no-or-empty-source`, and `other-content`; the failure
was `unexpected-texture-provenance-anonymous-content-other-refused`. No
terminal, envelope, or lifecycle publication was present.

**Confirmed (offline parser repair):** v7 now authenticates the three expected
spdlog framing lines (startup, active contract, admitted lifecycle) with a
bounded timestamp/level prefix, exact runtime/contract/artifact/size fields,
role consistency, uniqueness, and ordering before the JSON terminal. Unknown,
mutated, duplicated, missing, reordered, malformed, and injected v7 namespace
lines refuse. Unrelated non-namespace logger lines remain discardable. Only
complete LF/CRLF records ending in LF are accepted; truncated or lone-CR
payloads refuse. JSON-only input is limited to explicit terminal/validate-only
`--json-only-test` parser checks; ordinary `--finalize` never enables it and
cannot publish native evidence from synthetic JSON.

**Confirmed (validation):** focused v7 is `24/24`; the combined v6/v7 parser
regression is `35/35`; native offline CTest is `48/48`. The safe Python suite
passed `771/771` with seven skips; only the prohibited user-systemd harness
tests were excluded.

**Conclusion (bounded provenance):** this run rejects the last inexpensive
content-provenance route for this fixture: no exact K0/K1/K2 slot-0 content
match survived the authenticated anonymous nested gate. `other-content` is
not evidence that DDS files failed to load, that all texture content was
absent, or that general LAND selection semantics are known.

**Unknown:** anonymous nested content bytes/source, `GetLandTexture`
weighting/interpolation/tie behavior, and behavior on a general modlist remain
unknown. No `run-03` repetition is recommended without a new hypothesis; the
next milestone is function-level reconstruction with fresh bounded evidence.

## F-279 v7 descriptor-rooted child boundary and finalizer status integrity (2026-08-31)

**Confirmed (process-free):** after fresh roots are authenticated, v7 uses
supervisor-held descriptor roots for overlay/prefix staging and validation,
activation, HOME/WINEPREFIX/CompatData, raw/Proton/Gamescope logs, child
working directory and loader, cleanup scope, and terminal/envelope/lifecycle
publication. The public leaves are only identity checkpoints. Test-only swaps
during staging, before child admission, and before publication fail closed and
do not redirect evidence to a same-UID replacement. The bound descriptor
remains valid only while the authenticated supervisor is alive; runtime Proton
and Skyrim compatibility is not established.

**Confirmed (process-free):** finalizer rc `0` means validated complete,
rc `1` means validated native refusal only, rc `2` means terminal
validation/publication failure, rc `3` means envelope failure, and rc `4`
means fallback runner-outcome publication failure. Terminal/envelope writes
are separately descriptor-authenticated and terminal-first. Any publication
integrity failure suppresses lifecycle output; a terminal retained after an
envelope collision is incomplete evidence, never refusal success.

**Confirmed (process-free follow-up):** the descriptor activation validator
now performs lexical containment only when both prefix and activation use the
same exact descriptor anchor. It requires the closed
`drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt`
suffix and rejects mixed public paths, alternate PID/FD anchors, traversal,
NUL, symlink, replacement, and wrong-suffix inputs. A malformed native log
whose fallback outcome writer fails exits rc `4`; terminal and lifecycle are
absent, and the writer's arbitrary rc is not exposed as the runner result.
The exact descriptor-rooted launch-surface validator path passes
process-free. Focused v7 coverage is `24/24`; the combined v6/v7 parser
regression is `35/35`; native CTest remains `48/48`. The complete discovery
before the final parser-only line-ending hardening passed `793/793` with
seven skips. A post-hardening discovery encountered one unrelated host
user-systemd pre-frozen-harness failure and no v7 failure.

**Unknown:** no new runtime was launched. Overlay/Data resolution, Plugins.txt
activation, TX00/DDS acceptance, native observations, and production sampler
behavior remain Unknown and require independent review before one future run.

## F-278 v7 role-bound fresh roots and descriptor-authenticated terminal-first publication (2026-08-31)

**Confirmed (process-free):** v7 binds capture and runtime roots to the
selected `run-01`/`run-02`/`run-03` role and requires one identical basename
under the canonical private parents. Pair validation occurs before either
root is created. Fresh creation is issued relative to an authenticated parent
descriptor; the created child device/inode/owner/mode is retained and later
held through that parent descriptor. A deterministic test replacement between
creation and hold is rejected before staging/launch, including symlink and
same-UID replacement forms. This is a bounded detect-and-refuse protocol;
the Bash implementation does not claim adversarial-scheduler atomicity.

**Confirmed (process-free):** all real v7 runner outcome, lifecycle, and
finalizer writes are descriptor-relative and carry expected capture directory
device/inode facts. The shell checks canonical non-symlink pathname identity
against the held descriptor before and after each publication. Python writers
use owner-only checks with `O_NOFOLLOW|O_EXCL`; output collisions, malformed
or missing terminal transactions, identity mismatches, and post-write leaf
replacement fail closed. Terminal publication is required before lifecycle;
when lifecycle publication fails the durable terminal/envelope is retained,
and no writer overwrites an existing record. Explicit path-only publication
is test-only (including the normalizer's explicit `--path-only-test` switch)
and cannot be selected by the real shell runner.

**Confirmed (process-free):** focused v7 tests cover role/cross-role and
basename mismatch refusals, pre-existing/wrong-mode/non-empty/symlink roots,
creation replacement windows, descriptor/device/inode mismatch, symlink swap,
terminal collision, outcome-writer failure, lifecycle-writer failure, and
terminal-first ordering. No runtime was launched, no retained private root was
mutated, and v2-v6 scripts were not changed.

**Unknown:** this closes only offline admission/publication integrity. Proton,
Skyrim loader/Data resolution, Plugins.txt activation, TX00/DDS loadability,
native observations, and production sampler behavior remain runtime Unknown.
One future controlled run requires a new independent review and explicit
authorization.

## F-277 v7 one-shot aftermath and early-failure evidence (2026-08-31)

**Confirmed (retained private run):** exactly one authorized v7 run occurred;
it exited `1` after `8.87` seconds with no retry. Setup-only registry
readback, overlay/activation staging, and private asset identities were
retained and authenticated, but no native raw log, terminal, lifecycle, or
Skyrim/SKSE loader command was captured. No matching survivor was present
afterwards; unrelated Steam was untouched. The precise bounded file
identities are recorded in `docs/CHANGELOG.md` without publishing private
contents.

**Confirmed (static defect):** the old v7 runner omitted the bounded
`XDG_RUNTIME_DIR` projection present in frozen v2-v6. **Inference:** this may
have contributed to the early child exit; the run itself cannot prove that.

**Confirmed (offline repair):** v7 now applies the v2-v6 canonical
owner-only-XDG check and includes the admitted value in both env boundaries.
All no-native-log and invalid-log paths write a distinct schema-7 runner
terminal/envelope before `LandLifecycle.json`; they do not fabricate a native
plugin terminal or K observation. Lifecycle status is derived from observed
wait/cleanup/retention/survivor state and explicitly records no retry.

**Unknown:** the retained run says nothing about runtime TX00/DDS loading,
activation, native content classification, or sampler behavior. One future
newly reviewed controlled run would be decisive; this finding does not approve
one.

**Confirmed (process-free follow-up):** real-child polling no longer mistakes
zombie/gone detection for an exit status. It clears stale wait state, uses the
authenticated launcher starttime with the established identity-aware reap
helper, and records only the helper's successful wait status. Identity loss
leaves the typed status `null`; successful reap clears launcher identity before
shared cleanup. The process-free equivalent covers nonzero direct exit,
unavailable identity, terminal-first publication, cleanup/survivor fields, and
no retry.

## F-276 v7 shared lock and setup telemetry (2026-08-31)

**Confirmed (process-free):** v7 and frozen v2/v6 now contend on the same
owner-checked `runtime/private/.land-v2-native.lock` inode. The v7 path rejects
busy contention before root creation and no longer accepts the former
project-root lock namespace.

**Confirmed (process-free):** the v7 real setup bridge uses the reviewed
collision-runner lifecycle publisher and exact held capture descriptor
aliases/device/inode. Missing or changed capture identity fails closed before
telemetry publication. v2/v6 behavior remains unchanged.

**Unknown:** no real runtime was launched; all loader, registry, activation,
asset-loading, native terminal, and survivor conclusions remain runtime
Unknown. Independent review and explicit authorization are still required.

## F-275 v7 authenticated overlay and owned lifecycle (2026-08-31)

**Confirmed (process-free):** the real v7 child command consumes the exact
Python environment-contract projection, including artifact ID, schema/mode,
run/role, plugin, manifest, artifact hash, and size. A private v6-shaped
overlay binds the authenticated overlay loader to its own `Data` directory,
stages the v7 fixture and assets, and activates only the five required masters
plus `OgcLandTextureSelectionFixtureV7.esp` in a dedicated prefix
`Plugins.txt`; staged regular files require exact owner-only modes. Source-game
files are not modified.

**Confirmed (process-free):** the real branch uses the reviewed Gamescope/
headless launcher and shared owned-prefix lifecycle. Bounded waits, exact
prefix identity, pidfd signaling, cleanup, and a post-cleanup survivor scan
are reused from v6. Missing scan scope fails closed rather than reporting a
synthetic zero. Fake tests cover descendants, timeout, refusal, malformed
terminal, stale activation, detached Data, fresh-root refusal, and unrelated
lookalike processes. Lifecycle evidence is based on the observed scan count,
not a hardcoded zero.

**Confirmed (process-free):** the real setup-only path reuses v6's
authenticated private-prefix registry add/readback with the canonical v7
overlay path, before v7 fixture/DDS staging. It does not invoke v6's shared
overlay staging transaction.
All pinned real-child dependencies are also checked for exact size, hash,
canonical path, and observed mode at those checkpoints; the Proton-generated
prefix allows its reviewed no-group/other-write mode variance.

**Inference:** the authenticated overlay and exact environment remove the
previous invocation/activation mismatch, but process-free checks cannot prove
that Proton or Skyrim will accept the surface. **Unknown:** no real v7 runtime
has been launched and no runtime terminal or native survivor result exists.
Another independent review is required; this is not authorization to launch.

## F-274 v7 lifecycle and controlled-pointer repair (2026-08-31)

**Confirmed (fake path only):** the earlier v7 blocker repair created fresh
canonical owner-only roots and exercised terminal-first fake
complete/refused/malformed finalization. Its real invocation, overlay
activation, and owned-survivor lifecycle were not implemented at that
checkpoint; those claims belong only to F-275's process-free repair evidence.

**Confirmed (offline):** a returned anonymous land texture retaining exactly
one controlled fixture TXST pointer is refused as
`anonymous-nested-texture-set-refused`; it cannot become K0/K1/K2 content.
Content labels require the v6 pointer-other/zero-ID/no-source gate and a
successful bounded content helper classification. This is enforced in native
C++ and the independent Python model.

**Inference:** the future lifecycle's fresh-root and terminal-first checks
reduce staging/retention races, but do not establish native runtime behavior or
asset loadability. **Unknown:** no v7 runtime result exists. One future real
run requires independent review and explicit authorization; the fake-child
evidence is not runtime evidence.

## F-273 v7 synthetic TX00 content provenance boundary (2026-08-31)

**Confirmed (offline):** schema-7 v7 is a mechanically authenticated
v5-derived fixture with exactly three `TX00` insertions. The 121344-byte
artifact (`833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953`)
and manifest (`7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57`)
are version-isolated; WRLD/CELL/LAND/BTXT/ATXT/VTXT bytes are differentially
checked and no generated artifact is tracked.

**Confirmed (offline):** three 136-byte project-authored BC1/DXT1 DDS inputs
are independently parsed and authenticated. Staging requires all exact paths,
modes, sizes, hashes, and no extra files. The native probe emits only fixed
content categories after the v6 anonymous nested gate, and the normalizer
rejects raw identity or malformed/cross-version records.

**Inference:** a future unique K0/K1/K2 result would be anonymous nested TXST
content provenance only. It cannot establish pointer/FormID/source identity,
runtime loadability, or `GetLandTexture`/production sampler semantics.

**Unknown:** no v7 runtime evidence exists. The process-free runner's
`--launch` path stops at an independent-review gate; one future run requires
independent review and explicit authorization.

## F-272 v6 retained-run closeout and refused-terminal publication (2026-08-29)

**Confirmed (retained runtime):** exactly one reviewed v6 `run-01` reached the
v6 native diagnostic and failed closed at case/point `2/2` with schema-6
status `refused`, observation count `0`, pointer relation `other`, nested ID
relation `zero-form-id`, and nested source relation `no-or-empty-source`.
The bounded raw log is mode `0600`, size `1143`, SHA-256
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; the
bounded Proton log is mode `0600`, size `344652`, SHA-256
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
Cleanup/retention succeeded, no in-scope process survived, and no retry was
performed. The retained NativeRunOutcome (mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`) is
stale `admission`/`staged-surface-failed`; no typed terminal or envelope was
published and the private capture was not modified.

**Confirmed (bounded interpretation):** this fixture/run did not preserve
controlled nested TXST pointer, FormID, or fixture-source provenance. This
does not prove cloning, synthesis, content values/assets, or the
`GetLandTexture` selection rule. Those remain **Unknown**; no production
sampler behavior is inferred.

**Confirmed (offline repair):** v6 finalization now validates the terminal
projection before choosing the complete-log or dedicated strict
`--refusal-envelope` path. Only the exact nested diagnostic refusal is
publishable as a refused envelope. Valid diagnostic refusal publishes
owner-only typed terminal/envelope files individually and records a truthful
nonzero `terminal`/`valid-terminal-refused`/`failed` outcome with zero
observations. Generic, malformed, cross-version, or identity-invalid input
remains `native-log`/`native-log-refused` with no typed publication. The two
files are individually exclusive/atomic; no multi-file transaction is claimed.
Complete observations and v2-v5 runners remain unchanged.

**Historical design boundary (superseded by F-273):** v7 content provenance
was scoped to a source-backed, asset-free, project-owned TXST content field.
F-273 implements that bounded synthetic TX00 field offline; runtime
loadability and content preservation remain **Unknown**. A unique match would
establish nested TXST-content provenance only, never FormID/pointer identity or
LAND selection.

## F-272 v0.3.75 v6 nested texture-set provenance diagnostic (2026-08-29)

**Confirmed (retained runtime):** the reviewed v0.3.74 v5 run reached fixture
admission and then refused at case/point `2/2` with zero observations because
the anonymous returned texture's nested texture-set pointer did not uniquely
match a controlled fixture TXST pointer. Bounded raw and Proton log hashes are
recorded in the research log; private bytes are not copied.

**Confirmed (offline implementation):** v0.3.75 provides a separate schema-6
v6 probe, contract, normalizer, and runner. It reuses the byte-identical v5
fixture and emits only fixed categories for nested pointer relation (`T0`,
`T1`, `T2`, `other`), nested FormID relation, and nested source relation. The
native probe and executable host tests use the same compiled classifier;
pointer `Tn` is accepted only with matching `Tn` FormID and one fixture source.
No raw pointer, FormID, source name/path, EDID, or asset can enter the
terminal.

**Inference/Hypothesis/Unknown:** a future controlled nested relation would
support only bounded record-reference provenance. It would not prove original
pointer identity, cloning, or the engine's LAND selection rule. The v5 result
rejects direct controlled TXST pointer identity for this fixture/run; nested
provenance and selection remain **Unknown**. The retained v6 run and its
finalization repair are documented in the newer F-272 closeout above; no
additional v6 retry was performed.

**Confirmed (offline repair):** the v6 runner now validates the full native
log before publishing and preserves a valid typed refusal as owner-only
`LandTerminal.json` plus `LandEnvelope.json`. The lifecycle records the
nonzero failed body as `terminal` / `valid-terminal-refused`; malformed or
identity-invalid input remains `native-log` / `native-log-refused` and cannot
be mistaken for an admitted diagnostic. The v6-only writer is separately
authenticated, leaving frozen v2-v5 runner behavior unchanged. A one-entry
TESFile source array with a null sole entry is classified as
`no-or-empty-source` by the shared native helper and Python model; it is not
treated as a nonfixture owner. No runtime was launched for this repair.

## F-271 v5 texture-set provenance differential (2026-08-28)

**Confirmed:** the retained v0.3.73 v4 run refused before publication because
an anonymous zero-ID/source-less result did not uniquely match SNAM fingerprints.
Its retained capture is `captures/private/land-v4-run-01-20260828T223200Z`;
outcome/raw/Proton/Gamescope hashes are recorded in the research log without
publishing private bytes.
Pinned xEdit, Mutagen, and CommonLib evidence supports an asset-free TXST with
required OBND and optional texture-path fields, plus optional LTEX TNAM. The
v5 differential preserves all WRLD/CELL/LAND and land-payload bytes and adds
only three project-owned TXST records and three TNAM links.

**Confirmed (retained v5 run):** exactly one authorized v5 `run-01` reached
the v5 lifecycle, main-menu, and fixture/plugin admission gates, then failed
closed at case/point `2/2` with schema-5 terminal status `refused`,
`observation_count=0`, and `unexpected-texture-provenance-anonymous-texture-
set-refused`. Capture `captures/private/land-v5-run-01-20260829T043047Z` and
matching private runtime are retained. The command exited `1` after
approximately 24.4 seconds; cleanup and retention statuses were `0`, and no
in-scope process survived. Prelaunch mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`;
NativeRunOutcome mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; raw
plugin log mode `0600`, size `991`, SHA-256
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; Proton
log mode `0600`, size `345297`, SHA-256
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.
Private bytes are not tracked.

**Confirmed (bounded runtime interpretation):** the v5
WRLD/LTEX/TXST/CELL/LAND surface was admitted. `GetLandTexture` returned a
zero-FormID, no/empty-source anonymous `TESLandTexture` with a non-null
`textureSet` pointer that did not uniquely equal any controlled fixture TXST
pointer. Direct controlled TXST pointer identity did not survive for this
returned object. The direct SNAM-copy and direct TXST-pointer hypotheses are
rejected for these fixtures/runs.

**Inference/Hypothesis/Unknown:** the result is consistent with a nested or
other non-controlled texture-set provenance, but its source and identity were
not captured. This run does not establish a zero scalar, general cloning, or
the `GetLandTexture` selection rule; those remain **Unknown**. No retry or
additional run was performed.

**Confirmed (offline repair):** parser and differential tests now fail closed
on malformed TXST/TNAM links and mutations to any frozen WRLD/CELL/LAND or
BTXT/ATXT/VTXT surface. The native producer emits separate fixed codes for a
null texture-set pointer and an ambiguous pointer match; this is diagnostic
classification only and does not change the unresolved engine hypothesis.

## F-270 v4 scalar-fingerprint diagnostic (2026-08-28)

**Confirmed (retained run):** v0.3.72 loaded and admitted the frozen v3
fixture, then failed closed before publishing observations when case `2`,
point `2` returned a non-null zero-FormID/no-source texture represented in the
definition array but not as K0/K1/K2. The terminal carried
`unexpected-texture-provenance`, observation count `0`, definition mask `0`,
layer mask `0`, and exact definition/layer counts
`null=0, fixture=0, unexpected=4` and `null=24, fixture=0, unexpected=0`.
The capture, runtime, and bounded hashes are recorded in the changelog and
research log; private bytes are not copied. Low-ID causality is an **Inference**,
engine clone/substitution a **Hypothesis**, and general selection **Unknown**.

**Confirmed (offline schema boundary):** pinned xEdit, Mutagen, and
CommonLibSSE-NG sources establish the one-byte LTEX SNAM/
`TextureSpecularExponent` surface at xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7:Core/wbDefinitionsTES5.pas:8000-8015`,
Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8:LandscapeTexture.xml:3-19`, and
CommonLib commit
`274b463677936660797b6ada518258fe5e235f3a:include/RE/T/TESLandTexture.h:40-50`.
The selected values `17/34/51` are a distinct, bounded scalar fingerprint,
not an expected engine result.

**Confirmed (offline implementation/build):** v4 is a separate schema-4
fixture/contract and v0.3.73 probe/runner. Its byte differential changes only
the nine aligned version-label/required-size bytes plus 21 bytes of three
SNAM insertions; all other complete record/group headers and payloads are
compared unchanged. Its anonymous classification only
accepts zero FormID, no/empty source, and one unique scalar match to an
admitted K record; pointer/FormID identity is never replaced by the label.
The v4 fixture is `120999` bytes with SHA-256
`a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81` and
manifest SHA-256
`0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179`.
The dedicated PE64 DLL is size `1480704`, SHA-256
`720cc1cb40da59315824770ff6b8237a32d7463c8f28076745671461c0d9d4aa`; package
size `507944`, SHA-256
`be4d07efae6fecab28a40518f665269b42b122b61ef38eb100046515b4c73375`.
The frozen v3 bytes and historical pins remain unchanged. One fresh v4
diagnostic `run-01` requires independent review; this milestone launched no
runtime.

## F-269 v3 provenance diagnostic (2026-08-28)

**Confirmed (retained run):** the v0.3.71 v3 run passed plugin, contract,
worldspace/LTEX/CELL/LAND ownership/override, coordinate/parent, loaded-data,
and `PointReady` gates. Its first `GetLandTexture` result was non-null but not
pointer-equal to K0/K1/K2, so the run failed closed with zero observations and
`unexpected-texture-pointer`. The retained capture is
`captures/private/land-v3-run-01-20260828T210000Z` with its matching private
runtime root. Outcome SHA-256 is
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; raw
plugin-log SHA-256 is
`13bc27b3958b2437bb156dbaf9634eff65dc1f2416bd00e0ad5eabb44bc10656`.
The retained `PrelaunchSetup.json` is mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`; the
empty `gamescope.log` is mode `0600`, size `0`, SHA-256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
**Inference:** the frozen v2/v3 low-ID differential may be relevant to earlier
lookup absence. **Unknown:** the returned pointer's source/provenance and the
engine's texture-selection rule.

**Confirmed (diagnostic boundary):** v0.3.72 adds the distinct
`land-texture-v3-provenance` contract and fixed `unexpected-texture-provenance`
terminal. It reports only validated synthetic case/point indices, closed
ID/source/loaded relations, K0/K1/K2 masks, and exact null/fixture/unexpected
counts for four definition and 24 layer slots. A missing LAND after
`PointReady` is a separate fixed refusal. Current normalization is
fail-closed for unknown keys, enums, counts, sums, event identity, and prior
v2/v3 generic terminals. No expected engine label is inferred.

**Confirmed (offline artifact):** version `0.3.72` is pinned only by the new
provenance runner to the ignored PE64 DLL size `1490944`, SHA-256
`a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3` and
package size `511061`, SHA-256
`cc9a229e966d3b22ed7a0e50295de96bfbea822a1dff0b251cccd07fef33eabb`.
Frozen v3 fixture bytes and historical v0.3.71 artifact pins remain
unchanged. Independent review is required before exactly one new provenance
`run-01`; no run is authorized by this finding.

## F-268 versioned LAND v3 differential (historical, 2026-08-28)

**Confirmed:** the retained v0.3.70 v2 run reached lifecycle, then untyped
WRLD lookup at `0x000001` returned null and produced
`fixture-worldspace-lookup-refused` with zero observations. The cause is
**Unknown**; an ID-reservation explanation is a **Hypothesis**.

**Confirmed (offline):** v3 changes only project-owned new-record IDs to WRLD
`0x000800` and LTEX K0/K1/K2 `0x000801`/`0x000802`/`0x000803`. CELL/LAND IDs,
payloads, hierarchy, cases, points, nulls, duplicates, and missing-LAND shape
remain v2-equivalent. Semantic SHA-256 is
`975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`; the
120978-byte fixture SHA-256 is
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`.

**Confirmed (historical offline build):** version `0.3.71` v3 PE64 artifact was
size `1479168`, SHA-256
`255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843`; package
size `507255`, SHA-256
`8e0bc4ef0a8da3eabf0273b8b9b90b0f2a15e2a2e03a3f964cbb9c7d730729dd`.
**Confirmed (offline):** v3 uses the shared global LAND lock
`runtime/private/.land-v2-native.lock` also used by v2. A held-lock
adversarial harness rejects before capture/runtime creation and records no
runtime action; this is static/process-free evidence, not live launch proof.
**Confirmed (offline differential proof):** the v2-to-v3 test derives and
checks exactly 54 structural changed offsets (19 version labels, 5 record
headers, 2 FormID-bearing group labels, and 28 BTXT/ATXT texture references),
and rejects a CELL XCLC payload mutation.
No runtime was launched. A future v3 run-01 requires independent review.

## F-267 worldspace admission diagnostic and v0.3.70 artifact (2026-08-28)

**Confirmed (reviewed run):** the retained v0.3.69 run reached the
LAND lifecycle/main-menu wait and then failed closed before its first query
with `observation_count=0` and `failure=fixture-worldspace-refused`.
`NativeRunOutcome.json` is mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`;
the private plugin log is mode `0600`, size `958`, SHA-256
`1b3ffaf26ea07ef260199f31544057766f9e8fb39f4647e531c09aadd3847f11`.
No LAND observation or semantic result exists.

**Confirmed (offline source boundary):** this refusal occurred after the
plugin handler, loaded-plugin identity/list/index, and fixture contract gates.
CommonLibSSE-NG's pinned typed lookup does not distinguish an absent record
from a wrong runtime type. The pinned xEdit WRLD definition requires/defaults
NAMA, whereas Mutagen treats it as optional; neither this distinction nor the
project-owned local worldspace ID `0x000001` proves the Skyrim runtime cause.
The exact sub-branch is **Unknown**; the fixture was not weakened or
renumbered.

**Confirmed (diagnostic implementation):** the probe now performs untyped
lookup and explicit fixed checks for lookup absence, runtime type, local ID,
first-source ownership, and bounded additional-source/override presence for
worldspace, textures, cells, and LAND records. Every refusal is a closed,
identity-free public code; no raw FormID, pointer, path, compile index, count,
or address is emitted (`src/LandTextureSelectionProbe.cpp:148-367,605-649`).
The live normalizer accepts only the exact 204-code current producer set and
rejects impossible index-11 LAND codes. Its separate trusted-digest historical
API handles only the two documented generic v0.3.68/v0.3.69 records.

**Confirmed (offline build):** the dedicated ignored PE64 artifact is now
project/plugin version `0.3.70`, mode `0755`, size `1479168`, SHA-256
`b4e3183bcb5dec2b65c6b57ae4765f77ffb8161bb54b6dc44ebccae1d49af46a`, mtime
`2026-08-28 20:08:35 -0500`; package size `507241`, SHA-256
`5b6efc8e1832e4d3c10229e47006bcfa5bae3db14edf47ff638ee79904406b58`.
The earlier provisional v0.3.70 build
(`18173bb3fb8f1617bc97a581b577ee5050be48c06c013ac715f1609b1f820ea6`, package
`d0ab2152a730647a480c55c801d601448efa54142360ddece1f2e9a49e34d07d`) was
superseded by the source-array correction.
Historical artifact/evidence pins remain unchanged. No runtime was launched;
independent safety review is required before exactly one future diagnostic
`run-01`.

## F-267 fixture-admission branch diagnosis and v0.3.69 artifact (2026-08-28)

**Confirmed (run boundary):** the retained fresh v0.3.68 run reached the
plugin lifecycle gate and main-menu wait, but its first terminal record was a
typed refusal with `observation_count=0` and
`failure=fixture-admission-refused`. No `GetLandTexture` observation or LAND
semantic result exists. `NativeRunOutcome.json` records
`admission` / `staged-surface-failed` with body `1`, cleanup `0`, and retention
`0`.

**Confirmed (display diagnostics):** the bounded private Proton evidence
records RADV driver detection and a Gamescope WSI swapchain for this run;
`gamescope.log` is empty. The bridge is therefore operationally consistent
with the run, but its causal contribution to any later behavior is only
**Inference**. Private log contents are not reproduced.

**Confirmed (offline admission review):** the generated fixture and parser
contract agree on the pinned synthetic artifact and semantic digest. The
current source does not provide enough offline engine evidence to identify
which loaded-plugin, worldspace, texture, cell, or LAND condition rejected the
fixture. Admission remains strict and unchanged in substance. The probe now
returns a closed branch-specific vocabulary for future diagnosis, using only
bounded public fixture indexes and categories; it never serializes raw
identities.

**Confirmed (versioned build):** project/plugin version `0.3.69` is built in the
dedicated ignored LAND tree. `GrassOracle.dll` is PE64, mode `0755`, size
`1472512`, SHA-256
`48ded1a4fa63d5c2364cb82302adc84006123220088208772852c103238d6ea5`, mtime
`2026-08-28 19:28:48 -0500`; package size `505871`, SHA-256
`58fb99b20f9f424de0e7c03725af314bf513bf989ea6e5e5b9f9f3ea0bfc8b12`.
The historical collision artifact and v0.3.68 evidence pins remain unchanged.

**Unknown:** the exact runtime admission branch remains unknown until a future
reviewed run uses the new diagnostic artifact. No run is authorized by this
offline milestone.

## F-267 versioned LAND artifact and Gamescope child bridge (2026-08-28)

**Confirmed (artifact):** the prior live refusal used an installed `0.3.67`
DLL even though the then-current sources dispatched `land-texture-v2`. Project
version was `0.3.68`; the dedicated ignored
`build/validation-win-land-v2/GrassOracle.dll` is PE64, size `1468928`, mode
`0755`, SHA-256
`7739bff0d2efb8f1fddcb682c90e49464edb329f704449d538bc08eeaecf914b`, with
package `GrassOracle-0.3.68.zip` size `505003`, SHA-256
`787595bb1026f526876732f33ac25b4640e402f994d8f40117c5bae3babfc6c8`. The
historical collision artifact remains pinned to
`d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be` and was
not overwritten.

**Confirmed (environment control):** the LAND runner now has one sanitized
Gamescope boundary: it reuses the authenticated `proton_env` array and calls
`/usr/bin/bash` directly after `--`; no second `env -i` resets the child.
Offline adversarial coverage proves generated display/session variables and
required Proton/profile/LAND bindings reach a fake child, hostile outer state
does not, and registered sensitive descriptors are closed.

**Inference/Unknown:** removing the second reset is the smallest bounded repair
consistent with the prior no-driver/swap-chain evidence, but its causal effect
on the Skyrim crash remains unobserved. No live runtime was launched here; a
future run requires independent safety review.

## F-267 authorized run-01 plugin-version refusal (2026-08-28)

**Confirmed (controlled run):** exactly one reviewer-authorized sanitized
`run-01` invocation exited `1` with no retry or other role. Prefix setup
completed with child status `0`; staged private-HOME linux64/linux32
`steamclient.so` files are mode `0600` and match the pinned hashes and sizes
(`46520512` /
`abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`, and
`48880896` /
`79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`).

**Confirmed (native startup):** the retained private `GrassOracle.log` is
188 bytes, mode `0600`, SHA-256
`5cd1042e0bb430d1b5aa9afc97999a88acb2990c3caccdac6e1ee593a36be129`; it
records plugin `v0.3.67` refusing unsupported
`GRASS_ORACLE_MODE=land-texture-v2` on runtime `1.6.1170.0`. Skyrim/SKSE
therefore reached plugin startup, but no v2 probe terminal or observation
rows were produced. `NativeRunOutcome.json` records `native-log` /
`native-log-missing`; strict normalization refused with
`bounded-contract-failure`, and no canonical result was published.

**Confirmed (Proton diagnostics):** the final Proton command is
`['./skse64_loader.exe']`; SkyrimSE.exe, the SKSE loader/DLL, steam_api64.dll,
the Steam client, and GrassOracle.dll loaded, then GrassOracle.dll unloaded.
The same private log records no graphics driver, D3D11 swap-chain creation
failure, and a Skyrim access violation at RVA `0xE4CC81`; Gamescope's retained
log is empty. This is launch/plugin-boundary evidence only and does not prove
v2 probe execution.

**Confirmed (executed revision; provenance boundary):** the runner revision
used by this retained run gave Gamescope a minimal environment, then started
its child argv with `${proton_env[@]}` whose first element was `env -i`. The
repository does not retain an immutable snapshot or digest of that executed
revision, so this historical fact is intentionally not cited to current
mutable source lines. **Hypothesis/Unknown (causal effect):** that prior reset
could discard child display variables supplied by Gamescope and is consistent
with the no-driver/swap-chain failure, but the empty Gamescope log leaves the
link unproven. The current checkpoint above records the subsequent
authenticated allowlisted bridge repair; do not broaden inheritance or rerun
before independent review.

**Inference/Unknown:** this run establishes a plugin-version/mode admission
boundary after successful hermetic Steam-client staging. It does not establish
LAND texture semantics, native scheduler execution, or accepted observations.
An offline authenticated compatibility check or reviewed plugin rebuild is the
smallest next repair; do not rerun before independent review.

## F-267 hermetic Steam-client staging boundary (2026-08-28)

**Confirmed (local evidence):** the retained fresh `run-01` rerun failed
closed during prefix initialization with child status `3`; cleanup succeeded,
and no native LAND evidence was accepted. Its selected-Proton log reports
native lsteamclient load failure. Pinned Proton tag `proton-10.0-4b` resolves
to commit `e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6`; that source's normal
`run` path performs prefix setup and launches Wine's 64-bit `steam.exe` before
the requested command. The local lsteamclient modules look up native clients
at `$HOME/.steam/sdk64/steamclient.so` and `$HOME/.steam/sdk32/steamclient.so`.

**Confirmed (source identity):** after rechecking path identity, the canonical
linux64 Steam client is exactly 46,520,512 bytes with SHA-256
`abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7`; the
canonical linux32 client is exactly 48,880,896 bytes with SHA-256
`79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b`.
The previously transcribed linux32 size was incorrect; this rechecked value is
the pinned contract.

**Confirmed (offline implementation/tests):** both clients are staged before
any Proton-backed phase into the fresh private HOME using held parent and
destination descriptors, `O_NOFOLLOW`, bounded streaming, exclusive `0600`
files, owner-only `0700` directories, fsync, exact post-copy size/hash, and
source/destination descriptor/path identity checks. Revalidation gates prefix
initialization, registry add/query, the pre-launch surface, and post-cleanup
normalization. Proton's normal `run` semantics and diagnostic-FD closure are
preserved. Synthetic tests cover success, exact HOME paths, missing/wrong
size/hash/symlink/mutating sources, destination collision/symlink/namespace
substitution, post-stage mutation, runtime-root identity change, and failure
residue. Staging failure performs no pathname unlink/rmdir; partial owner-only
files/directories are retained because identity-check-then-delete is racy.

**Confirmed (separate prefix command hardening):** prefix initialization uses
the exact six-argument `run cmd.exe /d /s /c 'exit /b 0'` request. This prevents
AutoRun and stale `ERRORLEVEL` behavior from obscuring the child result; it is
not evidence that the Steam-client lookup was the cause of every Wine startup
message.

**Inference/Unknown:** these checks establish a bounded authenticated staging
surface, not an atomic pathname-to-dlopen guarantee against every concurrent
same-UID replacement. The runner remains launch-ready only for independent
safety review; no new Proton/Wine/Gamescope/Skyrim process was launched.

## F-267 run-01 rerun prefix-initialization refusal (2026-08-28)

**Confirmed (controlled run):** the authorized fresh `run-01` rerun reached
the selected Proton prefix-initialization child and failed closed with
`PrelaunchSetup` child status `3`. `NativeRunOutcome` is typed
`admission` / `admission-failed`; cleanup status is `0`, with no cleanup
failure marker. The private runtime is retained and no exact Skyrim,
SKSE, Proton, Wine, or Gamescope process/unit remains.

**Confirmed (bounded log):** the selected Proton log records the requested
`cmd.exe /c exit` and Wine headless-window/RPC startup failures. No native
LAND terminal, GrassOracle log, 25 observations, or normalized artifact was
accepted.

**Inference/Unknown:** the status-3 child result is consistent with the
diagnostic-FD repair allowing a concrete Proton child result to surface, but
the retained records do not isolate whether the headless-window/RPC failure
alone caused it. An offline deterministic prefix-boundary probe is required;
no further native run should be attempted yet.

## F-267 run-01 prelaunch refusal (2026-08-28)

**Confirmed (controlled run):** the one authorized `run-01` attempt reached
private prefix initialization and the profile-attestation boundary, then
failed closed before Gamescope/Skyrim launch. `PrelaunchSetup.json` records
`profile-attestation` / `child-status-unavailable`; `NativeRunOutcome.json`
records `cleanup-failed`; and `CleanupFailure.json` records
`cleanup-signal` / `signal-failed`. No native LAND terminal, 25 observations,
raw GrassOracle log, or normalized output exists. The retained private
runtime is diagnostic evidence only, and the post-run process census was
empty for the exact Skyrim/Proton/Wine/Gamescope classes.

**Confirmed (repair):** the profile diagnostic protocol now survives the
hermetic environment boundary: leading `env -i` and `/usr/bin/env -i` arrays
receive the descriptor assignment inside the array, while non-hermetic
callers retain the exported fallback. A synthetic profile-marker test and
the complete prelaunch setup module pass. The run was not repeated after the
repair.

**Unknown/refused:** the cleanup signal failure has no more specific bounded
diagnostic in the retained artifacts. It may reflect an already-exiting
prefix identity/cgroup race, but that is only a hypothesis. This run provides
no evidence about Skyrim plugin activation or LAND texture semantics.

## F-267 evidence/publication split and scope hardening (2026-08-28)

**Confirmed (offline tests):** malformed/out-of-order complete LAND evidence
is classified as `native-log-refused`; only failure of the separate exclusive
result publication step is `publication-failed`. Private roots and their
persistent lock are owner-only, non-group/world-writable, canonical, and
descriptor-checked. The shared scope boundary uses a derived hermetic
`env -i` child environment. Full discovery passes **701 tests** with **7
skipped**.

**Unknown/refused:** no native process or runtime evidence was produced.

## F-267 authenticated hash-chain propagation (2026-08-28)

**Confirmed (offline tests):** the typed native-outcome writer change remains
authenticated through every active dependent source boundary. Current hashes
are listed in `docs/SOURCES.md`; the complete Python suite passes **698 tests**
with **7 skipped**.

**Unknown/refused:** this is source-integrity maintenance for offline
diagnostics and does not promote collision or LAND native evidence.

## F-267 typed native-outcome integration repair (2026-08-28)

**Confirmed (offline tests):** the authenticated outcome writer accepts the
F-267-specific `staging-failed` and `staged-surface-failed` reasons only under
`admission`; lifecycle EXIT harnesses publish both exact records. LAND
post-launch exits explicitly classify unreadable logs, staged-surface
revalidation failures, terminal refusal, and final publication failure. The
writer's active pinned SHA-256 is
`4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b`.

**Unknown/refused:** these are offline outcome-contract and shell-path tests;
they do not establish live cleanup, runtime terminal behavior, or Skyrim
evidence.

## F-267 launch admission regression repair (2026-08-28)

**Confirmed (offline test):** the valid `--launch --admission-test` boundary
assigns the canonical prefix scanner before the uppercase lifecycle binding,
overwriting hostile inherited lowercase/uppercase values and stopping before
all cgroup, prefix, and runtime work. The option is rejected with
`--preflight` and `--stage-only`; this is a launch-path regression harness, not
native evidence.

## F-267 - Confirmed offline LAND runner launch-readiness boundary

**Confirmed (offline tests):** `scripts/run-oracle-land-texture-v2-isolated.sh`
has one-role admission (`run-01`, `run-02`, or `run-03`) and caller-explicit
fresh capture/runtime identities for its future native path. Its offline
`--preflight` path held-checks the audited SkyrimSE.exe, skse64_loader.exe,
Release GrassOracle.dll, exact private Address Library, and v2 artifact
identity without creating a prefix or invoking a runtime. Its `--stage-only`
path is limited to a caller-created overlay and optional caller-created
activation directory.

**Confirmed (offline tests):** the v2 staging helper uses exclusive,
owner-only writes for the 120,978-byte ESP and DLL and emits the exact
dedicated-prefix activation list (`Plugins.txt`) containing the five base
masters followed by `OgcLandTextureSelectionFixtureV2.esp`. The environment
contract contains only exact v2 identity values and matching role/run ID;
paths and raw FormIDs do not cross the contract. Held native logs are copied
into private capture roots before later normalization. Terminal detection
accepts either one complete 25-row terminal or one typed zero-row refusal.

**Confirmed (source/static):** the explicit `--launch` path reuses the
reviewed cgroup boundary, `observer-collision-prelaunch-setup.sh`, and
`observer-collision-runner-lifecycle.sh`; it excludes source Data/SKSE and
NGIO from overlay staging and rejects overlap with the normal Steam Skyrim
prefix. Before the first future profile/prefix process, it creates and binds
fresh private roots, installs the shared lifecycle traps with initialized
state, and builds deliberate `env -i` Proton/Gamescope environments. Launch
rejects all identity/path overrides; the canonical root-owned `/usr/bin/gamescope`
and audited hash, staged source-resolved executable/loader, generated ESP,
DLL, Address Library, activation list, attestor, and launcher are descriptor
and path revalidated before launch and again after cleanup. A pre/post-open
inode comparison gates the persistent role lock, and fixture/activation
failures are typed as admission/staging outcomes. It has not been executed.
The focused runner/staging suites pass 24/24.

**Unknown/refused:** native launch, Skyrim/plugin acceptance, actual
`Plugins.txt` engine activation, runtime FormID mapping, lifecycle/load
timing, exact-prefix cleanup after a real process, terminal/refusal capture,
and `TES::GetLandTexture` semantics remain Unknown. This is launch-ready for
independent review only; no native evidence is promoted by F-267.

## F-266 - Confirmed separately gated v2 native probe and no-launch staging boundary

**Confirmed (source/static and offline tests):** the exact v2 LAND contract now
has an isolated `GRASS_ORACLE_MODE=land-texture-v2` GrassOracle path. Before
any cell movement or LAND query, it is reached only after the global
`src/Plugin.cpp` gate validates the actual `REL::Module::get().version()` as
exactly `1.6.1170.0`; it then requires exact caller-provided v2
manifest/artifact identity values: manifest SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`,
artifact ID/hash `ogc-land-texture-selection-plugin-v2` /
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`, artifact
size 120,978, plugin name, and one closed role `run-01`/`run-02`/`run-03`.
The probe admits only the expected project-authored LTEX/WRLD/CELL/LAND
records, rejects overridden source ownership, registers a main-menu sink, and
starts a finite 600-task main-thread lifecycle-await budget. It checks the
supported `UI::IsMenuOpen` state to cover an already-open menu; duplicate
lifecycle events are idempotent, and missing readiness ends in typed refusal.
A task is not claimed to equal one frame; lifecycle timing remains **Unknown**.

**Confirmed (source/static and offline tests):** every one of the exact 25
manifest query points is checked against attached worldspace/CELL/LAND state
before `RE::TES::GetLandTexture`; the adjacent boundary resolves to its
explicit neighboring CELL rather than being conflated with the case CELL.
Only exact admitted K0/K1/K2 object pointers or null become labels. A complete
run builds all rows before publishing; refusal, timeout, unexpected pointer,
allocation, or exception produces only a bounded typed terminal event with no
observation rows. The production instrumentation, compiler, sampler, NGIO,
CGID, and GUI paths are unchanged.

**Confirmed (offline):** `normalize_land_texture_selection_v2.py` is a bounded
owner-only private-log boundary that extracts exact probe events from ordinary
mixed SKSE text/JSON logs while discarding unrelated content. It rejects
malformed or wrong-version probe-looking lines, duplicate, reordered, partial,
mixed-role, cross-version, and private-field records, and returns path-free
canonical one-run envelopes. Exactly three such
envelopes combine into the v2 analyzer's native-held evidence path. The
analyzer now distinguishes `evidence_origin=native-held-observation` with
`native_execution=true` from offline held rows, and emits bounded per-case and
per-group stable/ordered/ambiguous observed-label classifications without
claiming an engine selection rule. `run_land_texture_selection_v2.py` provides
offline fixture/DLL identity preflight and exclusive transactional stage-only
output in a pre-created direct `Data/` overlay (`Data/<ESP>` plus
`Data/SKSE/Plugins/GrassOracle.dll`); it never launches or reads proprietary
game/profile/modlist inputs.

**Identity boundary:** the native probe cannot cryptographically read the
loaded ESP bytes. Its exact manifest/artifact hash environment values are
caller-bound assertions; runtime admission proves only loaded plugin identity,
source ownership, record types, and structural relationships. The offline
stage runner is the external byte-hash binding for generated ESP bytes, so
runtime execution must not be described as cryptographic artifact
verification.

**Unknown/refused:** this milestone did not execute Skyrim/Wine/Proton/Steam,
read private runtime logs, inspect a modlist, or access proprietary assets.
Skyrim acceptance of the synthetic ESP, runtime FormID mapping, lifecycle/load
readiness, duplicate/null/neighbor behavior, and `TES::GetLandTexture`
selection semantics remain **Unknown**. The smallest remaining gate is a
separately reviewed first isolated run using a dedicated overlay, exact built
DLL identity, private mapping, and three successful normalized roles. V2 is a
native-probe candidate, not native-valid or production-ready.

## F-265 - Confirmed v2 LAND staging-candidate structure and identity

**Confirmed (project/offline):** v2 is an immutable, separately versioned
replacement contract for staging suitability. Manifest SHA-256 is
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`; generator
identity is `ogc-land-texture-selection-plugin-fixture-v2`; artifact identity is
`ogc-land-texture-selection-plugin-v2`. Two fresh generations are exactly
120,978 bytes with artifact SHA-256
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`.

**Confirmed (project/offline):** all 13 cases use unique exterior CELL
coordinates with four-cell guards, exact query positions translated by
integral CELL origins, and one explicit east-neighbor CELL/LAND for the 4096
boundary. Canonical top-level LTEX and WRLD groups contain WRLD type-1,
type-4/type-5 exterior block groups, CELL records, and type-6 child groups.
There are 13 case CELLs, one neighbor CELL, 13 LANDs (one case intentionally
missing LAND), one WRLD, and three LTEXs. LAND payloads carry deterministic
flat VNML/VHGT/VCLR arrays followed by manifest-authored BTXT/ATXT/VTXT
declarations; VTEX is absent. The TES4 HEDR record count is 31 (all
non-TES4 records, including the support CELL/LAND pair).

The full-alpha and equal-layer tie cases explicitly cover all 289 VTXT
positions (ties use equal complete coverage with only serialized layer order
reversed). Duplicate BTXT/ATXT repeats that complete baseline, while the
duplicate-VTXT case preserves the complete first declaration and one repeated
position with a different opacity. Base/null/interior queries avoid CELL edges;
the quadrant and CELL boundary cross-fives vary only X around their named
boundary and use interior Y. Flat geometry decodes to signed VNML
`[0,0,127]` at every vertex, consistent with project-confirmed F-043/F-044 and
the production parser test.

**Confirmed (format-backed, parser-only):** existing pinned Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8`, `Landscape.xml:3-52`, and xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`, `wbDefinitionsCommon.pas:8716-8763`,
support the serialized LAND layer/VTXT shapes and nullable BTXT/ATXT texture
references. Existing project scanner/decoders and raw hierarchy tests round-trip
all declarations, exact duplicates, null base/alpha references, geometry,
ownership, and translated mapping without embedding an expected result.

**Historical boundary:** v2 supersedes v1 only for staging suitability. The
accepted F-263/v1 manifest, v1 artifact bytes/hash, and v1 parser tests remain
unchanged and replayable as parser-only evidence; v1's duplicate coordinates
and VTEX-only null carrier are not reinterpreted as v2 behavior.

**Unknown/refused:** native Skyrim plugin acceptance, `TES::GetLandTexture`
selection semantics, duplicate engine behavior, runtime FormID mapping, and
compiler equivalence remain Unknown. V2 is a parser-backed staging candidate,
not native-valid or stage-ready. Native staging still lacks an authorized
emitter, private runtime mapping, and controlled launch/observation path.

## F-264 - Confirmed deterministic offline LAND plugin fixture round-trip

**Confirmed (project/offline):** the accepted F-263 manifest digest remains
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`. A
versioned project generator materializes all 13 semantic cases using one
synthetic WRLD, three LTEX records (K0/K1/K2), 13 case CELL groups, two
adjacent-boundary support CELL groups, and 14 LAND records; the missing-LAND
case has a CELL with no LAND. Canonical case mappings include CELL/LAND
FormIDs and center-owner coordinates in bounded metadata.

**Confirmed:** two fresh generations are byte-identical at exactly 3,432 bytes
with artifact SHA-256
`76e9b1ae63ec038c36a946349e434c2c679491d247ddb0386b32e67727852f97`.
`ScanPlugin`, TES4 header decoding, WRLD/CELL/LTEX/LAND decoders, and raw
subrecord scans accept the exact bytes. BTXT/ATXT/VTXT order, literal
parser-field null/base encodings, alpha positions/values, duplicate
declarations, group ownership, coordinates, and missing LAND are checked
without normalizing away duplicates. The F-263 `texture_reference` field is
carried as VTEX only; no evidence binds VTEX to the native GetLandTexture
source, so the null case is parser-structural rather than a native
null-selection case. A future manifest revision is required for that mapping.
Output creation is bounded, exclusive, final-symlink-safe, and transactional.

**Unknown/refused:** this fixture does not establish native Skyrim plugin
acceptance or GetLandTexture selection semantics. Duplicate CELL coordinates
are intentionally retained as separate project-authored case definitions;
native merge/override behavior is not inferred. Native staging still lacks an
authorized runtime emitter, private FormID-to-label mapping, and launch path.

## F-263 - Confirmed offline LAND texture-selection experiment boundary

**Confirmed (offline project contract):** the bounded public fixture manifest
defines 13 synthetic K0/K1/K2 LTEX cases and deterministic center-only or
ordered center/`+X`/`-X`/`+Y`/`-Y` requests for alpha, serialized-order,
quadrant, 128-unit alpha-grid, adjacent-CELL, duplicate-record, missing-LAND,
null-texture, and no-base discriminators. It intentionally records no native
expected result. The manifest payload hash is
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`.

**Confirmed:** the held normalized observation contract requires exactly three
distinct run/repetition pairs, complete canonical case/point coverage,
fixture-hash equality, exact project-position strings, canonical line order,
stable labels, and only K0/K1/K2/null returns. Duplicate keys, extra or
missing records, malformed values, nonstable runs, size violations, and held
file identity failures refuse without an analysis result. Ambiguous evidence
is emitted as `ambiguous`/explicit non-uniqueness, never guessed.

**Unknown:** native GetLandTexture coordinate selection, alpha interpolation,
quadrant/grid ownership, tie/order, duplicate BTXT/ATXT/VTXT handling,
neighbor CELL behavior, null/default/base behavior, and runtime FormID mapping.
No runtime experiment was executed; compiler texture sampling, scene query,
configuration admission, and publication remain unchanged/refused.

## F-262 - Confirmed strict load-order-bound NGIO FormID admission

**Confirmed (project-normalized):** the four canonical NGIO form-list strings
are bound only after an explicit load-order snapshot, `FormIdResolver`, and
live `WinningRecordIndex` are available. Entries must name a loaded plugin and
live winning record; malformed, missing, deleted, style-mismatched, and
resource-limit cases fail closed with list/entry provenance. The project owns
the resulting `FormKey` vectors, exact-sorts and deduplicates them, and repairs
settings spans after moves. This deliberately differs from the pinned source's
warning/drop and runtime-ID dedup/order behavior.

**Confirmed:** ignored base, ignored grass, and cliff-base lists now populate
the normalized query settings. A nonzero texture width is allowed when the
texture list is empty; any nonempty texture list remains the explicit
`landscape-texture-sampling-unsupported` refusal. Effective mode-one with
cliffs enabled succeeds when its bound list is valid. A repeated synthetic
CLI fixture reports binding counts/provenance, preserves capsule placement,
and produces no publication/output artifacts.

**Confirmed repair:** binding now rejects any nonempty or mismatched load-order
snapshot descriptor, even when plugin counts agree. The supplied headers are
reconstructed and must match the resolver and winning-record index exactly;
this prevents same-count reorder/name/master/style drift and cross-snapshot
winning indexes before lookup. The 4,096 input-entry boundary admits with
deterministic exact-key deduplication, while 4,097 returns no bound value or
partial settings. Moved bound settings have reached the actual scene-query
ignored-grass, ignored-base, and cliff-routing paths.

**Confirmed upstream source pin:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/Config.cpp:64-70,147-152`, `src/Hooks.cpp:82-116`, and
`src/Util.cpp:255-432` establishes list declarations, menu-time parse/drop,
`fe` handling, masking, plugin lookup, and source dedup behavior. This source
evidence does not establish native scene membership or Havok equivalence.

**Unknown/refused:** native filtering timing and list multiplicity/order,
typed form coercion, texture sampling, native scene membership, Havok
narrowphase, and collision-CGID publication remain unresolved.

## F-261 - Confirmed endpoint-authoritative normalized capsule repair

**Confirmed (project-normalized):** normalized mode-one capsule validation no
longer compares a separately rounded endpoint-Z difference with the redundant
`verticalSpan` using exact binary64 equality. Endpoints are authoritative;
finite inputs, a positive span, positive radius, distinct endpoints, and
coherent half-extents remain required. No epsilon or native/Havok behavior is
inferred. The actual `NgioCollisionSceneQuery::Evaluate` path now accepts a
colliding normalized scene for binary32 `z=4.4666357f`,
`depth=6.4542613f`, and `height=5.5946178f`, whose independently rounded span
would have triggered the removed defect.

**Confirmed project coverage:** capsule tests now include near-parallel and
coplanar cases, inclusive edge/vertex and large-finite tangencies; BVH tests
exercise multi-node traversal, unbuilt and malformed AABB requests, shuffled
stable output, and bounded overflow; pair-only routing repeats the stable
first-body visual decision. Existing provider workspace and body-dedup tests
continue to cover repeated queries and no-partial overflow.

**Confirmed pinned source context:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/RaycastHelper.cpp:89-131,279-335,437-452`, confirms the
`0.0142875f` scale, lower-endpoint placement, local `end-start` capsule
height, radius-only `>1.0f` shape update gate, root filtering, pair append,
`earlyOut`, first-body selection, and cliff OR. The offline provider remains
game-space/project-normalized and intentionally does not apply native scale or
stateful shape caching.

**Unknown/refused:** Havok tangency epsilon, welding/backface behavior,
simple-phantom ordering, callback multiplicity, early-out polling, native
filter timing, CELL membership/order, raw-shape cache equivalence, native
scene equivalence, and collision-CGID publication remain unresolved.

## F-260 - Confirmed project-normalized NGIO capsule phantom boundary

**Confirmed (project-normalized only):** the new finite capsule kernel computes
minimum distance between the requested segment and a validated triangle in
binary64 and admits exact inclusive tangency without an engine epsilon. Face,
edge, vertex, endpoint, containment, separation, reversed-segment,
permutation, large-finite, nonfinite, and degenerate cases are covered by
`offline/tests/CollisionCapsuleTests.cpp`. This is not a Havok claim.

**Confirmed:** the normalized provider uses deterministic BVH AABB pruning,
stable triangle-key traversal, one pair-only hit per intersected body, stable
body-ID order, all-or-nothing hit workspace behavior, and a bounded
narrow-phase candidate count for diagnostic work accounting. `NgioRawHit` now
distinguishes ray-contact geometry from `phantomBodyPair`; the query consumes
pair-only hits only for source-supported body/layer/base/first-body routing.
Branches requiring a position, normal, or fraction remain ray-only and fail
closed. Box phantoms remain unsupported.

**Confirmed controlled evidence:** one explicit canonical mode-one
`GrassControl.ini` drove the synthetic collision scene through scene preflight,
capsule placement, and in-memory logical CGID assembly twice. All NDJSON lines
parsed with Python's standard parser; repeated output matched after elapsed
normalization. The fixture produced 256 candidates, 125 accepted instances,
131 rejected instances, and 125 assembled instances. Publication remained
false and no CGID/private/staging artifact was created.

**Confirmed source context:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, `src/RaycastHelper.cpp:299-489`
establishes the capsule/box phantom and penetration-pair source path;
`src/RaycastHelper.cpp:49-143,521-691` establishes filtering and ordinary
decision context. CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` and Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` add no narrowphase-equivalence
evidence here.

**Unknown/refused:** Havok distance/tolerance, native scene membership,
collector ordering, transforms, native cache rewrites, and production
collision-CGID publication remain unresolved.

## F-259 - Confirmed explicit NGIO collision-config refusal boundary

**Confirmed:** the project now resolves one caller-selected
`--grass-control-ini` file through the strict
`ogc-ngio-grass-control-canonical-v1` subset. It starts from the pinned
NGIO-NG `Config.h` defaults, hashes the exact input, retains line/path
provenance, parses collision-layer separators and bounded finite settings, and
rejects malformed UTF-8, NUL, duplicate, out-of-range, oversized, and
ambiguous input. The CLI option is nonrepeatable, requires collision-ray
placement, and conflicts with manual depth/height/mask values.

**Confirmed:** every collision start, per-job, and final diagnostic now reads
ray depth, height, and the optional layer mask from the resolved
`NgioCollisionSettings` value source. An unresolved mask serializes as `null`
rather than being dereferenced; the config-derived value-source seam is tested
without claiming that the pinned file path currently converts successfully.

**Confirmed:** the successful manual collision-ray fixture parses every stdout
line as a JSON object with Python's standard parser and checks the start,
per-cell, summary, and outcome records. This establishes output structure only;
it does not establish native or production equivalence.

**Confirmed:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` `src/Config.cpp:70` reads
`Ray-cast-mode` into `EnsureMaxGrassTypesPerTextureSetting`; the resolver
therefore exposes declared mode separately from effective default mode `1`.
At the time of this finding, conversion refused before geometry for that
effective non-legacy mode and also for the pinned default cliffs/form list,
disabled rays, nonempty forms,
nonzero texture width, width-dependent shapes, empty masks, or unresolved
semantics. Manual explicit normalized legacy-ray settings remain unchanged.

F-260 supersedes this finding's file-only refusal for the strictly supported
effective mode-one capsule subset. The declared/effective assignment defect
and all unsupported settings remain the same fail-closed boundary.

**Unknown/refused:** this does not establish SimpleIni edge behavior, native
NGIO defaults/effective binary behavior, capsule/box/Havok/native equivalence,
or collision CGID publication. No runtime/game process, modlist, private
capture, or proprietary input was used.

## F-258 - Confirmed serialized capsule target-owner contract (offline)

**Confirmed:** direct and nested capsule diagnostics now share
`ValidateNifPrimitiveChainOwnerIdentity`. Owner, collision-object, rigid-body,
and shape block indices must be pairwise distinct; owner and child edges must
match exactly; a null collision target is accepted, while a non-null target is
accepted only when its block index equals the selected catalog owner. A valid
different AV target is a typed `target-owner-mismatch`; all other identity
failures remain `invalid-block-identity`.

**Confirmed:** parser-backed tests cover null, exact-owner, and different
root-reachable AV targets in both diagnostics, every pairwise block alias, both
child-edge mismatches, typed counter partitioning, and zero placement/
composition output on refusal. Catalog-only schema 3 is unchanged. Aggregate
diagnostic contracts are versioned as direct schema 10 and nested schema 11.

**Confirmed (stock census):** the repository-local LZ4 two-master run found 48
sole-owner capsule assets: target null 0, exact selected owner 48, other
root-reachable AV 0, and other decoded AV 0. Direct output changed from
`ready=0, invalid_block_identity=48` to `ready=15,
unsupported_owner_rotation=33`; nested changed from
`invalid_block_identity=27, non_nested_path=21` to
`unsupported_path_transform=27, non_nested_path=21`. Repeated full stdout
hashes are direct
`252b525594b6546c3b08bfbcc81f8260589e75dac599b629842898671a621ed6` and
nested `e113692a85fe42a53638cc60967a346b5ec3acc784540c9d42969ace7a501d01`.
The reconstructed old-gate schema-8/schema-9 comparison hashes are direct
`66c499a58d1948697b226975af7ef823e8aed4d6dd28abf5d925c45a099b6362` and
nested `8f60ab1005e4989e1b7ac2ab66ad993e5ddc86bbeec581ec6d5252186a72849b`.

**Inference:** exact-owner admission is supported for this stock corpus and
the pinned serialized shape model. **Unknown/refused:** native ownership,
runtime attachment, body equivalence, scene membership, filters, queries,
general transforms, and production/CGID behavior.

## F-257 - Confirmed nested compatibility and refusal invariants (offline)

**Confirmed:** the v2 owner-attachment adapter maps shared non-finite path
input back to `malformedPath` with its concrete failing element and exact
legacy error text. Composition overflow remains `nonFiniteOutput` with the
exact legacy error and `size_t(-1)` failing-path sentinel. Successful
owner-space transforms and digests are unchanged.

**Confirmed:** v3 nested diagnostics partition every catalog asset into ready
or typed refusal, and typed refusal counters sum exactly to `refused`. Ready
entries retain primitive semantic blockers and derived composition/placement;
refusals retain no composed transform and an all-zero placement value.
Project-owned synthetic metadata covers each constructible public refusal lane.

**Inference:** `sharedCompositionFailure` after the strict composition gate is
defensive, while `placementRefused` is the explicit no-semantic-blocker
fail-closed guard (and remains available for any future candidate refusal).
Exact admitted signed permutations are finite. Native/Havok semantics,
general matrices, provider behavior, and CGID equivalence remain unknown.

## F-256 - Confirmed nested project-normalized capsule composition (offline)

**Confirmed:** the new v3 nested diagnostic evaluates immutable catalog assets
once and accepts only one serialized-ready direct primitive capsule chain,
coherent identities, a complete path of at least two elements, exact
positive-zero translations, +1 scales, and exact signed-permutation SO(3)
rotations. Ready entries retain nonzero primitive semantic blockers and route
unchanged capsule endpoints/radius and serialized rigid XYZ through the
existing placement candidate. Refusals retain typed status/masks with empty
placement and no composed output.

**Confirmed:** parser-backed public fixtures establish nonidentity nested
composition. `Rz(+90) * Rz(-90)` reaches exact identity, while
`Rx(+90) * (Rx(-90) * Rz(+90))` reaches the exact positive-Z quarter-turn.
Reversed order, identity-only paths, negative zero, determinant-negative
reflection, nonzero translation, and non-unit scale refuse deterministically.

**Confirmed:** owner attachment and nested diagnostics share
`ComposeNifNormalizedOwnerTransform`; existing owner-attachment tests retain
their prior statuses/results. The pre-target-owner opt-in CLI schema 9 was
aggregate-only; the current target-owner contract versions nested output as
schema 11 while catalog-only schema 3 remains unchanged.

**Inference:** this is exact project-normalized evidence for a closed synthetic
matrix domain, not native Skyrim/Havok composition. **Unknown/refused:**
general matrices, owner translation/scale semantics, body association,
scene/filter/query/provider behavior, and CGID/production equivalence.

## F-255 - Confirmed schema-25 review repairs (offline/held validation)

**Confirmed:** the prior schema-25 repetition gate created one-element sets
per row, so quaternion disagreement could not be observed. The repaired
analyzer compares all three quaternion tuples per branch, publishes actual
quaternion/motion agreement, and requires both agreements plus candidate
semantic admission for branch and aggregate uniqueness. Adversarial run-02
quaternion drift and motion drift now return
`schema25-branch-triad-candidate-refused` with stable branch refusal reasons.

**Confirmed:** compact offline normalized records and raw native schema-25
captures are now distinct validation modes. `require_native_envelope=True`
requires native branch identity fields and native quaternion/motion lanes for
experimental roles, and is applied by held validation to both experimental and
control records. Compact substitution, partial native envelopes, and mixed
compact/native records are refused. The offline summarizer retains its
explicit default compact-replay mode; schema-22/23/24 readers remain
unchanged.

**Confirmed (verification):** focused schema-25 evidence and held-validator
tests pass 18/18; frozen selector/certificate and historical schema paths were
not modified. Runtime/capture/staging/production remain 0/0/0/false and no
tracked private/proprietary input was added.

## F-254 - Confirmed schema-25 native branch-triad source chain (offline/static)

**Confirmed:** the collision probe contract and emitter now use schema 25 as
a separate envelope for exactly the three closed branches `m00`, `m11`, and
`m22`. Each experimental record binds one exact role, marker, and nine-word
matrix from the frozen public selector; the final stock pine05 control binds
the control role while requiring marker, matrix, quaternion-observation, and
motion-observation absence. Schema-22/23/24 records are not reinterpreted.

**Confirmed:** the held schema-25 reader/validator rejects wrong schema,
fixture, role, marker, matrix, cross-mode fields, nonzero control fields,
partial envelopes, and body/lifecycle mutations. It extracts the native
quaternion/motion word lanes and invokes the historical schema-24 body checks
only on an in-memory compatibility copy. The native source, reader, and
validator hashes are pinned in [SOURCES](SOURCES.md).

**Confirmed:** the private derivative writer accepts only the retained
57,395-byte pine05 source with hash
`971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3` and the
exact original nine words. It writes only the selected nine public words to a
new ignored private destination and verifies no-follow identity, exact size,
changed offsets, and readback hash. Focused source-chain tests pass 16/16 and
the C++ contract executable passes 1/1.

**Inference:** the source chain is sufficient to authorize the planned
sequential runtime protocol, subject to the remaining build, selected-Proton
profile, staging, and process-ownership gates. It does not establish native
branch behavior or any converter/production equivalence.

**Unknown/refused:** no schema-25 runtime capture, repeated-role aggregate,
native semantic-class agreement, provider/collision/CGID behavior, or
production integration was produced in this offline implementation pass.

## F-253 - Confirmed schema-25 offline branch-triad selection; native prerequisite pending

**Confirmed (machine-checkable offline):** the separate clean-room selector
and authenticated specification generate public normalized binary32
quaternions and enforce finite scale-one, orthogonal, determinant-one,
strict-largest, trace-nonpositive gates for all three diagonal branches. The
exact branch association is `1 + ((largest-other_a)-other_b)` and the
certificate result reused by the contract is
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.

**Confirmed (bounded):** seed `2959855665`, 65,536 attempt maximum, and 2,048
candidate maximum yielded 12,636 attempts, 10,402 valid rotations, and
`m00=2204`, `m11=2048`, `m22=2160` branch candidates, with domain refusals
`8198/8354/8242`. One distinct public matrix was selected per branch. The
seven-member candidate family has six semantic classes per selected matrix;
reciprocal-largest-diagonal and inverse-scale are class 0, while standard
divide, final-only, transpose, global-negation, and reassociation are retained
as competitors. Minimum competing separation is one ULP. The selector result
digest is `a6f32ee3a5b82852c1e53915c1943def5ecf94af829313f53fc6b46ba6a1499b`.

**Confirmed (schema-25 contract):** exactly nine experimental role names,
three per branch, precede one pine05 control; each branch has a unique marker
and exact selected matrix. Production integration remains false. Focused
offline selector/contract tests pass 13/13, and candidate/summary/analyzer/
patcher tests pass 6/6.

**Confirmed (closed seams):** the versioned candidate evaluator covers the
complete seven-member output family, the summarizer/analyzer accept only
normalized public role records, and the bytes-only patcher rejects any source
word/path/mode/status mutation. No file-system derivative or private artifact
was created.

**Unknown/refused:** no schema-25 native emitter/reader or closed patcher is
present in the frozen schema-24 runtime path, so native build, staging,
runtime, capture, and aggregate candidate evidence are all zero. This closes
only branch-input selection prerequisites and does not promote a converter or
claim native branch/quaternion/motion equivalence. The next milestone is the
separately reviewed schema-25 native contract implementation.

## F-252 - Confirmed schema-24 m00 in-domain binary32 equivalence certificate

**Confirmed (machine-checkable arithmetic):** the separately versioned
`tools/schema24_m00_equivalence_certificate.py` authenticates its canonical
specification and clean-room integer/rational dependency before parsing or
executing them. The exact contract fixes `1 + ((m00-m11)-m22)`, RN-ties-even,
MXCSR rounding control `00`, FTZ=false, DAZ=false, and refuses external modes,
reassociation, zero, subnormal, nonfinite, overflow, and underflow. Its source,
math dependency, and specification digests are respectively
`c8c9854c883ac3f48257bbe88c8be0d17d7fdd5ff94f8a82bf5e196dc71afaa1`,
`1247e50b9360ff38f5c5a7293c237f7c457fd76181c9b0aa9c071f87c8d2cf73`, and
`599c1db92c6efa343aef45cd9aba2624f532eb09a6b5c547e71937b6615ec82a`.

**Confirmed (complete finite-normal root domain):** roots with exponent fields
2 through 251 admit every one of 8,388,608 significands; exponent field 252
admits only the minimum significand because the reciprocal otherwise rounds to
a nonzero subnormal. Thus the common domain contains exactly 2,097,152,001
positive finite-normal root words, with `2*root` finite normal, `root/2`
normal, and the reciprocal finite normal. The certificate checks 1,251
exponent/significand boundary cases and exhaustively classifies all 8,388,608
significands as 1 exact, 4,194,554 lower, 4,194,053 upper, and zero ties.

**Confirmed (equivalence conclusion):** exact exponent scaling preserves the
root significand for both scalar paths, and both reciprocal paths reduce to
the same exact rational `2**(149-exponent_field)/significand`; the same RN-even
rounding therefore produces identical reciprocal bits. Equal reciprocal bits
and equal numerator inputs imply identical final `mul32` lane bits, subject to
the same finite-normal output gate. The canonical result digest is
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.

**Inference/Unknown boundary:** this supersedes F-250/F-251's sequence-order
ambiguity only for arithmetic/output equivalence over the explicit domain. It
does not identify native internal operation order, prove arbitrary rounding
modes or subnormal behavior, prove term generation or general matrix
conversion, or promote runtime/provider/collision/CGID/production behavior.
Native internal order remains **Unknown**, while output is irrelevant to that
distinction in-domain. Runtime and private/proprietary input access are zero.

## F-251 - Confirmed bounded offline m00 sequence-order search

**Confirmed:** the separate project-authored search tool and fixed
specification evaluate the two exact schema-24 strict-m00 sequences using
integer binary32 arithmetic. The public corpus is generated from normalized
binary32 quaternions; every admitted matrix passes finite, scale-one,
orthogonality, determinant-one, strict `m00`-largest, trace-non-positive, and
candidate safety/domain gates. The operation association is exactly
`1 + ((m00-m11)-m22)`; reassociation is rejected. The source and specification
digests are
`d03a10f6c978fd581f90d26a93071c43f509d1347cbea1df62d39f2f75270ff8` and
`b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4`.
The authenticated search source digest is
`3d138ae9c614c3b96df64616ae592d9c22001d7590396b0cfb89fa4d7a54d6c5`.
The normal search authenticates the exact held specification bytes against the
canonical specification digest before parsing; override and held-file
replacement/tamper paths refuse.

**Confirmed (bounded):** with seed `1592639717`, 8,192 attempt maximum, and
512 accepted-matrix maximum, 3,513 attempts produced 2,657 valid rotations;
the first 512 passed the strict m00 branch and both sequence safety gates.
All 512 sequence pairs were equivalent, with zero domain refusals and zero
separators. The public corpus digest is
`dc32f561aaff43018ac5be5964d6431ba2d5ececc8d9516309acb79525b2c20f`; the
canonical result digest is
`4385daa3b32ddcc2a10d1808c39ff0479f11c8d1ddbc51c7e187007b0560e4ae`.

**Inference/unknown:** no separator exists in this finite public search
boundary, but equivalence for arbitrary matrices, native association,
hardware modes, or Skyrim runtime behavior remains unproven. Runtime is zero;
schema24 evidence, native analyzers, providers, collision, CGID, and
production integration are unchanged.

## F-250 - Confirmed schema-24 m00 exact-three/control refusal

**Confirmed:** three rebuilt-plugin m00 roles and one fresh pine05 control were
completed sequentially with held validation, terminal success, cleanup and
retention status `0/0/0`, and distinct owner-only roots. The m00 roles validate
as schema 24 with the exact public matrix and marker; the stock control is
schema 23 with the m00 marker absent. The rebuilt DLL is 1,431,040 bytes with
SHA-256
`400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766`.

**Confirmed (bounded analyzer):** the schema-24 family has 36 named candidates,
including the two m00-specific reciprocal/inverse-scale expressions. Across
the three controlled records the analyzer returned
`owner-rotation-m00-candidate-refused` with `sequence-order-ambiguous`: exact
sequence count `2`, exact semantic output-class count `1`,
`candidate_semantic_unique=true`, and `candidate_unique=false`. The
candidate-result digest is
`8ea671c449ad637ad4c4a61559830bdae6c6373ede37d165aa43478644a93f53`; the
exact semantic-class digest is
`4611c24aab1c15637e732e711fcfba3b7874582a7688ead484d76dd073fa485c`; source
identity digest is
`e70b543a9cd20ad59da2148989fa0ac8c16a408532f38854b0235aaa4e59c5ab`, and
`production_integration=false`. The ordinary m00 branch reached 3/12
quaternion and 9/27 motion lane matches. Both added m00 expressions reached
12/12 quaternion and 27/27 motion matches, but are not distinguished by this
fixed matrix. These are aggregate comparisons only; no candidate is promoted.

**Unknown/next:** the captured m00 native operation order is not identified by
the closed family. The schema-24 role series is complete and must not be
repeated in this milestone. General matrix conversion, ownership/composition,
collision, CGID, and production equivalence remain **Unknown/refused**. The
smallest next step is a separately reviewed candidate/formula decision or a
new controlled discriminator, not a fallback approximation.

## F-249 - Confirmed schema-24 plugin rebuild and fresh m00 role boundary (superseded)

**Confirmed (offline):** the pinned Windows builder rebuilt the m00-capable
plugin/package with four-way concurrency. The ignored DLL is 1,431,040 bytes
with SHA-256
`400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766`.
Schema-24 runner/validator/analyzer pins now require this identity; the
historical schema-23 artifact identity is not relabeled.

**Confirmed:** the stale-artifact m00 role-01 failure is preserved and excluded.
The replacement role tuple was exactly
`m00-rebuild-typed-phase-01`, `-02`, `-03`, and
`m00-rebuild-typed-phase-pine05-control-01`; F-250 records their later
completion and bounded refusal.

**Historical next:** the staging-only preflight and replacement role series
were subsequently completed under F-250. No native branch/candidate result is
promoted, and general conversion,
ownership/composition, collision, CGID, and production equivalence remain
**Unknown/refused**.

## F-248 - Confirmed schema-24 m00 run stopped on stale plugin artifact (historical)

**Confirmed:** the single authorized schema-24 m00 staging-only preflight
completed controlled-model staging, canonical setup publication, cleanup, and
retention without Gamescope/Skyrim launch. The first m00 role exited 1 and is
retained; roles 02/03 and the pine05 control were not run.

**Confirmed held-validation blocker:** the setup record is canonical, but the
plugin emitted schema 23 and omitted the schema-24 m00 marker and SetRotation
target. Held validation therefore returned
`native-log-set-rotation-target-refused`; no native branch, quaternion, motion,
or candidate result is claimed. The 1,428,992-byte pinned plugin is stale for
the current schema24 source contract.

**Unknown/next:** a fresh pinned-builder rebuild must produce and pin a plugin
that contains the schema24 m00 emitter before a separately reviewed fresh role
series. No m00 retry or later role is authorized from this failed series.
Schema22/23 evidence remains preserved; general conversion, ownership,
composition, collision, CGID, and production equivalence remain
**Unknown/refused**.

## F-247 - Confirmed schema-24 largest-diagonal-m00 discriminator preflight (offline, superseded by F-250)

**Confirmed:** a separate schema-24 contract now bounds one controlled
largest-diagonal `m00` owner-matrix discriminator. The sole accepted public
row-major matrix is the finite scale-one matrix with words
`3E860DCA,3F1197EE,BF479D4D,BE8F3FF6,BF3A7F5D,BF2013A2,BF6C75B9,3EC385A4,BD0183C6`;
its `m00` diagonal is strict and its trace is non-positive. The exact role
series is three `20260826-owner-rotation-m00-typed-phase-0[1-3]` roots plus
the matching pine05 control. The m00 marker cannot coexist with the existing
trace marker.

**Confirmed (offline):** the closed 34-candidate family and schema24 parser
tests reject all 288 one-bit matrix mutations, nominal negative-zero changes,
stale/wrong role names, and control-marker presence. The private derivative
patcher holds the ignored private destination directories through no-follow
descriptors and writes a 0600 exclusive output with exact readback. Its public
synthetic candidate partition digest is
`147e2ab073ee74623c4d2ffe7fd44f0c4f2cdcd0f0f7cff3df11031a42d1157a`.

**Unknown/pending:** the new roots are not present and no runtime was run, so
native m00 branch selection, candidate uniqueness, and quaternion/motion lane
agreement are not established. The next safe action is a reviewed staging-only
m00 preflight, then conditional sequential roles; failure stops the series.
General conversion, diagonal/general ownership, composition, collision,
provider, CGID, and production equivalence remain **Unknown/refused**.

## F-246 - Confirmed catalog-derived direct-capsule placement diagnostic (offline)

**Confirmed:** `BuildNifNativeCapsulePlacementDiagnostic` consumes the decoded
`NifCollisionAssetCatalog` exactly once per asset in deterministic catalog
order. It requires one owner, an exact serialized-ready direct primitive
capsule chain, coherent owner/collision/rigid/shape references, a contiguous
root-to-owner path, finite capsule/translation framing, bit-identical positive
`radius`/`radius1`/`radius2`, and a positive-zero serialized translation fourth
lane. Ancestors must have exact identity rotation/unit scale; the final matrix
is passed without composition to the existing owner bridge.

**Confirmed:** parser-backed synthetic tests produce ready diagnostic entries
for identity, positive-Z quarter-turn, and the public trace-positive matrix.
Box, unequal-radius, nonidentity-ancestor, and unsupported-final-rotation
entries refuse with zero derived output. Full selection output now uses
aggregate bounded-candidate schema-8 fields; catalog-only schema 3 is
unchanged. Every primitive-chain entry retains its exact semantic-blocker mask;
ready candidates preserve a nonzero mask and aggregate output reports the
ready-with-blockers count plus bitwise OR mask.

The same test path exhaustively refuses all 288 one-bit trace-matrix
mutations, plus negative-zero, transpose, arbitrary finite, nonfinite,
owner-count, chain, radius, translation-padding, and bounded-resource cases.
The executable collision-preflight integration test repeats the full selector
against a parser-backed fixture and verifies deterministic aggregate-only
schema 8 output while the schema-3 catalog-only output contains no candidate
fields.

**Inference:** this joins existing exact project-owned parser, direct primitive,
owner-rotation, and capsule placement contracts for a bounded diagnostic.

**Unknown/refused:** generalized matrix/quaternion conversion, nonidentity or
nested owner/reference composition, arbitrary capsules/assets, serialized rigid
quaternion causality, native ownership/membership/filter/material/query
semantics, collision/provider behavior, and production/CGID equivalence.
Semantic blockers remain uncleared by this diagnostic.

## F-245 - Confirmed exact trace-positive owner bridge seam (offline)

**Confirmed:** `ogc::NativeOwnerRotationBridge` now admits one additional
public row-major owner matrix by exact bit identity, evaluates the observed
reciprocal trace-positive binary32 sequence with shared integer primitives,
and routes the derived XYZW words through the existing owned SetRotation v2
bridge. Its padded-column extraction is checked through the owned bridge
result. Existing identity and positive-Z quarter-turn results are unchanged;
288 one-bit mutations and unsupported forms refuse with zero derived data.

**Confirmed:** the test-only C++ probe and authenticated public Python
arithmetic agree on 4 quaternion lanes and 9 motion lanes with aggregate
digest `1c9c058ff46d6c4f`. The controller authenticates the candidate-tool
source bytes before compiling them and computes the competing aggregate in
memory. This is an offline test result; no runtime or capture command was
run.

**Unknown/refused:** the seam is not a general matrix converter. Arbitrary
owner matrices, diagonal/transpose/normalization cases, native ownership or
composition, complete `hkpMotion` semantics, collision/provider behavior, and
production/CLI/CGID equivalence remain unproven. The serialized rigid-body
quaternion remains excluded from the causal input.

## F-244 - Confirmed typed-phase exact-three/control candidate result (three live runs plus control)

**Confirmed:** exactly three fresh typed-phase controlled trace commands and
one fresh typed-phase pine05 control ran sequentially after predecessor
validation. The controlled roots
`20260826-owner-rotation-trace-typed-phase-01`, `-02`, and `-03` each exited
0; held `validate_collision_capture.py ... pine05 0 1 1` passed for each.
The pine05 control
`20260826-owner-rotation-trace-typed-phase-pine05-control-01` also exited 0;
its held validator invocation with flags `0 0 0` passed. Each root had the
canonical setup artifact SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
terminal outcome SHA-256
`a8f183e08a8efa5e328f5dbf8cf5e02693fe57152183973a335b0f6449200e8e`.

**Confirmed:** the closed analyzer result is
`trace-positive-owner-rotation-candidate-unique`, with three controlled
runs, verified control, candidate family 2, and exactly one exact candidate.
The `reciprocal-trace-positive` candidate matched 12/12 quaternion lanes and
27/27 motion lanes across the controlled corpus with zero refusals. The
`divide-by-rounded-scale-trace` candidate matched 9/12 quaternion lanes and
15/27 motion lanes with zero refusals. The bounded candidate-result digest is
`107e38659e873b7630a1873aeeb9d47c9f186d61d6920de98e06df825146fa7a`; source
identity digest is
`49952af5ee00a6c4363c06a8aa537136df3fe584eb84f7cc1881fc7d7617460f`.
The three trace manifest digests are respectively
`d34cc5ff6490d2fddcd28cff6a880c9d8ae21b9df3e4b235fe418ce2674cd467`,
`643a4c71cb858a2977a491544bb95bf0da954587c3a8767fac778f1cbe2f49ce`, and
`2aab77becbacb923cd024135a7178dd95aa20c061cbc590197fb038ece15a435`; the
control manifest digest is
`680bc9f2f30754a83a342af895c958181a981f01d773175d69aa7eaa0866deb3`.

No `CleanupFailure`, exact-root/runner/headless/Skyrim/Gamescope survivor, or
`ogc` unit remained after any run. The private Proton/log content remains
unpublished and tracked private-file count remains zero. This evidence is
bounded to the pinned runtime/plugin, the public trace-positive controlled
matrix, and the two named conversion orders; `production_integration` remains
false.

**Inference/Unknown:** the repeated exact result supports the reciprocal
binary32 operation order for this one controlled trace-positive matrix, not a
general owner-matrix converter. General matrix branches, source provenance
from collision assets, native ownership/composition, `hkpMotion` behavior,
collision, CGID, and production equivalence remain **Unknown/refused**. The
smallest safe next milestone is a separately reviewed admission-only decision
about any additional explicitly named controlled matrix; do not broaden
`NativeOwnerRotationBridge` or wire generalized conversion until branch,
source/ownership, and independent-input gates are separately closed.

## F-243 - Confirmed controlled-model staging-only boundary and typed-phase role reset (one live run; superseded by F-244)

**Confirmed:** exactly one fresh
`--prelaunch-staging-only --stage-controlled-owner-model` command for the
pine05 fixture exited 0. Selected-Proton verify-only/profile, fresh-prefix
initialization, and registry add/readback ran inside the fresh isolated
prefix; controlled-model staging and authenticated setup publication then
completed. The canonical owner-only 150-byte setup artifact has SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
the exact tuple
`staging-preconditions/success/child_status=0/reason=setup-complete`.

**Confirmed:** cleanup preceded retention. The staged controlled model,
plugin, and Address Library matched their reviewed identities
`2ca6649a02b1e3edb4a8075c449a176ae08d983f482199e106741b32d4df40b1`,
`8ad6324e7fe9c4eae457d8fefaa64379de149b0ab6b726aacfc404afe6e6fcb0`, and
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
No `NativeRunOutcome`, `CleanupFailure`, Gamescope, Proton game launch,
Skyrim, native capture, manifest, or capture artifact was produced; no
owned runner/launcher/game process or unit remained.

**Confirmed offline role boundary:** the analyzer now accepts only the fresh
closed series `20260826-owner-rotation-trace-typed-phase-01`, `-02`, `-03`,
and `20260826-owner-rotation-trace-typed-phase-pine05-control-01`, in that
order. The retained original, `retry-*`, and `post-staging-*` names are
rejected before evidence evaluation. This identity repair does not alter
schema 23, payload semantics, candidate arithmetic, or exact-three/control
logic.

**Inference/Unknown:** this successful no-game controlled staging path rules
out the controlled-model staging transaction as a deterministic explanation
of the retained post-staging-01 setup-publication failure, but does not
identify that historical suppressed phase. F-244 subsequently records the
three typed-phase traces and pine05 control. Native/schema23 trace conversion,
collision, CGID, and production behavior remain **Unknown/refused**.

## F-242 - Confirmed typed publisher phases and controlled-model staging-only path (offline/static)

**Confirmed:** the shared authenticated telemetry loader now distinguishes
three bounded setup-publication failure phases: sensitive-FD boundary,
publisher-source authentication, and publisher execution/write. These map to
the allowlisted launch-stage reasons
`telemetry-sensitive-fd-boundary-failed`,
`telemetry-source-authentication-failed`, and
`telemetry-publisher-execution-failed`. Publisher-selected exit values and
unexpected exceptions cannot select these internal categories; all other
failures remain the generic `telemetry-publication-failed` refusal.

**Confirmed:** the runner accepts `--stage-controlled-owner-model` only with
`--prelaunch-staging-only` and the pine05 fixture. It invokes the existing
descriptor-bound controlled-model staging transaction without enabling trace
capture, requiring Gamescope, or reaching a game launch. Selected-Proton
verify-only/profile, fresh-prefix initialization, and registry add/readback
remain setup operations inside the fresh isolated prefix; the path does not
reach Gamescope, the headless launcher, a Proton game launch, or Skyrim. An
offline fixture chains that real staging child into authenticated setup
publication, verifies the staged model and held descriptor identities, and
proves no launch sentinel or native-success artifact.

**Confirmed:** the publisher now runs in a forked child behind a private
completion-token handshake. Only a clean child exit plus the exact loader token
is accepted as successful completion; low-level exits, signals, arbitrary
`SystemExit` values, and exceptions map to publisher execution failure and
cannot select phases 120 or 121. This is a boundary for the authenticated
reviewed source, not a sandbox against a deliberately malicious pinned source
that inspects or attacks its loader process.

**Unknown/refused:** no runtime command or capture was run for this repair.
The controlled trace post-staging-01 attempt is recorded separately in F-241;
its suppressed setup-publication phase remains Unknown. Controlled trace
roles -02/-03 and stock control remain halted. This change does not establish
schema-23 native conversion, collision, CGID, or production behavior.

## F-241 - Confirmed post-staging trace stopped at typed telemetry refusal

**Confirmed:** exactly one post-staging trace command was run for the fresh
pine05 role. It exited 125 with the canonical owner-only
`launch/failed/telemetry-publication-failed` outcome, body/cleanup/retention
`125/0/0`; the 188-byte artifact has SHA-256
`801e4e7a308ce6d28342a502b87c382862722d428b2a2384e161ea6bcd41c946`.
No setup, native capture, schema, manifest, or cleanup-failure artifact was
published. The retained isolated staging root contains the exact controlled
model, plugin, and Address Library identities, so controlled-model staging
content completed before setup publication failed.

**Unknown/refused:** the suppressed publisher failure phase and exact child
cause remain Unknown. No Gamescope/Skyrim process, owned runner process, or
owned unit survived observation. Roles -02/-03 and the pine05 control were
not run and must not be inferred from this failure; the trace series is
halted pending offline diagnosis and review.

## F-240 - Historical fresh post-staging schema-23 role migration (superseded by F-243)

**Historical confirmed checkpoint:** at that earlier checkpoint the
controlled owner-rotation trace analyzer accepted only the fresh closed
`post-staging-*` series. The original and prior `retry-*` names were rejected
before evidence evaluation. Those role names are now retired because
`post-staging-01` became retained failure evidence; F-243 records the
replacement typed-phase series.

**Confirmed:** this is an evidence-role identity repair only. Schema 23,
emitter/plugin and validator semantics, candidate formulas, held-root
identity gates, and exact-three/control ordering are unchanged. The four new
private targets were absent during the read-only audit, and no private
capture was modified.

**Unknown/refused:** no runtime or capture command was run for that identity
repair; valid schema-23 trace/control evidence remained unobserved then.
F-243 supersedes its role names and next-action text. Native conversion,
collision, CGID, and production behavior remain refused.

## F-239 - Confirmed live full staging/setup publication and no-launch boundary

**Confirmed:** one approved fresh `--prelaunch-staging-only` run exited 0 after
the full normal prelaunch path completed fresh prefix setup, registry
add/readback, asset/config staging, and authenticated setup publication. The
owner-only 150-byte `PrelaunchSetup.json` has SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891` and
validates as
`staging-preconditions/success/child_status=0/reason=setup-complete`.

**Confirmed:** cleanup preceded retention; the retained isolated runtime was
owner-only and no owned runner/game process, unit, or `CleanupFailure.json`
remained. One registry match existed inside the retained isolated private
prefix, so this evidence does not claim that registry state was absent. The
user's Steam/Skyrim prefix was not used. No `NativeRunOutcome`, native
capture, `SHA256SUMS`, Gamescope, Proton game, or Skyrim launch was produced.

**Unknown/refused:** the command's empty terminal text is not a failure signal;
the canonical artifact/exit/cleanup evidence is authoritative. The precise
child cause of the earlier full-mode-only
`telemetry-publication-failed` condition remains Unknown. This finding proves
only the full normal staging/setup publication and no-launch cleanup boundary;
F-243 separately confirms the controlled-model staging variant. Neither
validates schema23/native conversion, collision, CGID, or production behavior.

The prelaunch handoff blocker is removed. F-244 subsequently records the
completed typed-phase exact-three/control sequence under the established
fresh-root/role rules.

## F-238 - Confirmed full prelaunch staging-only boundary (offline/static)

**Confirmed:** the isolated runner now accepts mutually exclusive
`--prelaunch-staging-only`. It uses the non-setup-only prelaunch path through
fresh-prefix initialization, registry add/readback, descriptor-bound asset and
configuration staging, and authenticated
`staging-preconditions/success/child_status=0/reason=setup-complete`
publication. It exits before Gamescope/headless/Proton game launch and does
not publish `NativeRunOutcome` success.

**Confirmed:** before setup publication succeeds, native terminal telemetry
remains enabled. Authenticated setup-writer failure is classified as
`launch/telemetry-publication-failed`; ordinary staging failure remains a
typed failed setup and launch-failed terminal path. After setup success, the
finalizer disables native outcome publication, proves cleanup before
retention, sets final success only after both proofs, and removes traps.

Offline mode, lifecycle, cleanup/retention, sentinel, publisher-failure, and
signal-finalizer tests pass (the static checkpoint had 79 combined
prelaunch/native tests; the current focused packet has 80). The live result
is recorded in F-239 and is limited to the normal staging/setup/no-launch
boundary.

The prior full-mode-only telemetry-publication cause remains **Unknown**. This
finding does not promote native owner rotation, schema 22/23 semantics,
controlled-model staging, collision/provider/compile-plan/CLI/CGID behavior,
or production integration.

## F-237 - Confirmed authenticated telemetry publisher boundary (offline/static)

**Confirmed:** both `PrelaunchSetup.json` and `NativeRunOutcome.json` now
cross a single shared in-memory publisher boundary. The loader authenticates
canonical owner-safe source bytes with O_NOFOLLOW/CLOEXEC, a 4 MiB cap,
pre-open/held/path identity revalidation, and exact pinned SHA-256 before
compilation; it closes the source descriptor before execution and keeps only
the capture-directory descriptor across the child boundary. A pathname
replacement cannot change the executed bytes.

**Confirmed:** the runner pins the setup and native publisher sources at
`86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39` and
`121d0fcd64e105242b1d139cbd8eedb49dc9c8381eefc86e5aa7461f9ec773dc`.
Loader failures cannot fabricate success; setup publication failures retain
`launch/telemetry-publication-failed`, and cleanup/retention precedence and
signal statuses remain unchanged.

Focused publisher/prelaunch/native coverage passed 75 tests; full Python
discovery ran 580 tests with 6 skips, CTest passed 35/35, and the relevant
shell, syntax, link, diff, and private audits passed.

**Boundary/Unknown:** the runner and sourced shell helpers are reviewed local
trusted code, not immutable same-UID self-authentication. The exact child
cause of the prior typed retry remains Unknown. The prior setup-only success
and one typed retry refusal remain unchanged; no runtime was run for this
repair, and schema22/23/native/production claims remain bounded.

## F-236 - Confirmed setup-only pass and typed retry refusal

**Confirmed:** one fresh setup-only run passed the canonical
`registry-readback/success/setup-only-complete` contract with child status 0;
no native/capture artifact or registry remnant was retained. The prior failed
trace root was not reused.

**Confirmed:** one fresh retry-series controlled trace ended with bounded
outer/body status 125, cleanup 0, retention 0, and
`launch/telemetry-publication-failed`; no setup or native capture artifact was
published, and no owned runner/game survivor or cleanup-failure artifact
remained. The new category prevents conflation with ordinary game launch
failure.

**Unknown/refused:** the private child cause, native conversion candidate,
exact-three/control agreement, and all production/collision/CGID semantics
remain unproven. No further runtime run is authorized by this finding.

## F-235 - Confirmed authenticated static pin-chain repair (offline/static)

**Historical static checkpoint; its pending setup-only status is superseded
by F-236 and F-237.**

**Confirmed:** current numeric/static/admission readers reject stale
specification or telemetry-writer bytes and accept only the recomputed
transitive digests. Focused evidence, numeric, and prelaunch tests pass (170
ran, 5 skipped). No capture, runtime, native, or production conclusion
changed; schema 22 remains frozen and schema 23 remains unobserved. At the
time of this checkpoint, setup-only was still pending; F-236 records its
subsequent pass and one typed retry refusal. F-237 is the current static
publisher repair, and the next step is offline/full-mode cause diagnosis and
a reviewed decision.

## F-234 - Confirmed bounded prelaunch telemetry distinction (offline/static)

**Historical implementation checkpoint; its pending setup-only status is
superseded by F-236 and F-237.**

**Confirmed:** `tools/write_collision_native_outcome.py` and the prelaunch
helper now distinguish `launch/telemetry-publication-failed` from
`launch/launch-failed`. The helper records a bounded internal telemetry error
when setup publication cannot run or cannot write; the lifecycle preserves
that category in the owner-only terminal artifact. An offline failing-writer
test proves the exact no-setup-artifact path cannot be mislabeled as an
ordinary launch failure. Source pins were propagated through the schema22
validator and dependent static tools.

**Inference:** the retained run's absent setup artifact plus staged private
runtime state is consistent with this previously unobservable setup telemetry
failure path. Its exact child cause remains unavailable by design.

At the time of this historical checkpoint, the next authorized action was one
fresh setup-only isolated diagnostic. F-236 records that it passed and that
one typed retry then ended with `telemetry-publication-failed`; F-237
supersedes this next-action text. The current next step is offline/full-mode
cause diagnosis and a reviewed decision. No additional trace/control retry or
native candidate claim is admitted by this finding.

## F-233 - Confirmed schema-23 trace attempt refused before capture

**Confirmed:** the first authorized controlled owner-rotation trace attempt
ended before a valid setup or native capture was published. Its bounded
terminal result was outer status 125 with `body=125`, `cleanup=0`,
`retention=0`, and reason `launch-failed`. No schema-23 trace/control set
exists, no candidate was compared, and the ignored failure evidence was
retained. Cleanup left zero owned runner/Skyrim/Wine/Proton survivors.

The two remaining controlled trace runs and fresh stock control were not run;
there was no retry after this categorical failure. Schema 22 remains frozen
historical evidence with its original version/digest.

**Unknown/refused:** this result does not identify why native launch failed,
and establishes no owner-matrix-to-quaternion candidate, native semantics,
general ownership, collision/provider/compile-plan/CLI/CGID behavior, or
production equivalence.

## F-232 - Confirmed schema-23 trace-discriminator boundary (offline/static)

**Confirmed:** schema 22 remains a frozen historical collision-capture
grammar. Its retained exact-four validator still returns `capture_schema=22`
and normalized digest
`4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154`.
Schema 23 is the current emitted grammar for the controlled trace role and
fresh stock control; it requires the trace-marker keys where applicable and
does not permit those keys in a schema-22 record. Focused tests and the pinned
builder pass, with no runtime or capture mutation.

**Unknown:** whether the native conversion follows the reciprocal-trace or
divide-by-rounded-scale candidate remains unobserved. No owner-conversion,
native-engine, collision/provider, compile-plan, CLI, CGID, or production
claim is made.

## F-231 - Confirmed F-133 reciprocal-trace candidate evaluation, no admission

**Confirmed:** the bounded candidate tool now includes exactly one additional
F-133 reciprocal-trace candidate. It is row-major and trace-positive only, with
the documented binary32 barriers and no unobserved diagonal branch. The
historical ignored clean-room reference identity is pinned as
`745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189`; it was
not executed or copied.

The retained 7-role/21-root corpus produces family 34, zero complete exact
candidates, and `owner-rotation-conversion-refused/no-exact-candidate` with
summary digest
`bece91caa5dc57b0b7c6fc9bfd069b7aeaf828b2d7c029c9f1281dcf2c2a6d2d`. The
reciprocal candidate itself has 5/7 complete role matches, 23/24 quaternion
lane matches, 54/54 motion lane matches, and one bounded trace refusal. No
general converter or production integration is admitted.

**Unknown/refused:** native reciprocal implementation identity, unobserved
diagonal branches, generalized matrix conversion, serialized rigid quaternion
causality, ownership/composition, engine semantics, and collision/provider/
compile-plan/CLI/CGID equivalence remain unproven.

## F-230 - Confirmed exact rational competitor evaluation, no admission (pre-F-133)

**Confirmed:** the two previously refused ADR-0073 slots are now exact
evaluators. Final-only textbook conversion evaluates exact Fraction matrix
expressions and rounds only final quaternion components through integer
midpoint-square tests. Direct component-sqrt/copysign evaluates exact
radicands, refuses negative radicands, applies the binary32 subtraction sign
source (including negative zero), and uses the same exact final rounding
boundary. Final-only exact-rational zero is canonical positive zero. Public identity, x/y/z 180-degree,
midpoint, signed-zero, and subnormal-boundary tests pass.

The unchanged retained 7-role/21-root corpus produces candidate family 33,
q0/q1 agreement 7/7, exact candidates 0, and
`owner-rotation-conversion-refused/no-exact-candidate`; candidate summary
digest `3372c9351db74b8a7689cfbc8cd40a3a61a30f657704f5b057e3e0cbb1f18d6b`.
No candidate is promoted and production integration remains false.

**Unknown/refused:** complete native matrix-conversion semantics, serialized
rigid quaternion causality, general engine ownership, nested composition, and
collision/provider/compile-plan/CLI/CGID equivalence remain unproven.

## F-229 - Confirmed duplicate-root and global-identity hardening

**Confirmed:** the F-228 discriminator now requires each of the seven roles
to receive exactly its canonical `-01/-02/-03` roots once, and requires all
21 held root `(st_dev, st_ino)` identities to be distinct before any legacy
record is read or candidate is evaluated. Focused tests cover duplicate same
path, missing/repeated suffix, and duplicate held identity refusal.

The canonical retained aggregate is unchanged: seven groups, q0/q1 agreement
7/7, candidate family 33, exact candidates 0, and
`owner-rotation-conversion-refused/no-exact-candidate`.

F-230 supersedes the earlier arithmetic-coverage wording; this identity
hardening result remains historical evidence for the held-root gate.

## F-228 - Confirmed bounded owner-rotation candidate refusal (offline)

**Confirmed:** `tools/admit_owner_rotation_candidates.py` authenticates the
retained schema-12/13/14 role table through held no-follow descriptors and a
closed legacy manifest grammar. Seven groups × three runs passed their role,
fixture, schema, readiness, matrix, quaternion, native-motion, q0/q1, and
exact-three agreement gates. The bounded result has candidate-family count
33, q0/q1 agreement 7/7, zero exact candidates, and
`status=owner-rotation-conversion-refused` with
`refusal_reason=no-exact-candidate`. Candidate-summary digest is
`48c0355edbbfe45c02bf84f237114c8701a4a7d986c1e7ff1db56645d437c659`; source
identity digest is `f80a8dc43fabca0ac35eb01e965b303bfe309e4e3053fad95f5fca3f2b761946`;
held-manifest and held-log aggregate digests are
`7c33efd6a9a94bd3009448423c08aaad84d6b8ed43936ade392a98f3aa59be66` and
`ec460c0bdf3ca319d80dfd6031e94b2f3fa0452723e32dbce2fadee4f0ea7903`.

The family is deliberately closed. Per-operation binary32 row-major trace,
final-only-rounding, and direct-component-sqrt/copysign candidates are all
evaluated with bounded exact integer/rational arithmetic and exact finite-word
comparisons. Therefore no candidate is exact across the retained corpus and
no uniqueness or generalized conversion claim is made. The smallest next
discriminator is a reviewed controlled rotation/source experiment, followed by
review of any remaining mismatching role groups.

**Unknown/refused:** serialized rigid quaternion causality, general Ni
matrix-to-quaternion semantics, native `hkpMotion` ownership, nested
owner/reference/CELL composition, collision/provider/compile-plan/CLI/CGID
integration, and production equivalence remain outside this diagnostic.

## F-227 - Confirmed bounded owner rotation to owned bridge seam (offline/static)

**Historical baseline (superseded by F-245). Confirmed by the offline C++ tests:** the isolated capsule placement now
routes exactly two owner-world row-major matrices—identity and positive-Z
quarter turn—through `NativeOwnerRotationBridge` and the approved v2 owned
SetRotation bridge. The named quaternion words, three padded-column positive
zero lanes, and nine exposed motion words match the existing diagnostic output
bit-for-bit. One-bit mutations, nominal negative zero, negative-Z quarter
turn, arbitrary finite, and nonfinite matrices fail closed with no derived
words.

This replaces hard-coded motion-matrix output in the isolated diagnostic only.
It does not establish general matrix-to-quaternion conversion, nested owner
composition, `hkpMotion` semantics, scene membership, collision query parity,
or production collision/CGID equivalence; those remain **Unknown/refused**.

## F-226 - Confirmed numeric bridge v2 and exact schema-22 mapping (offline/static)

**Confirmed by the v2 certificate, C++/Python tests, and one read-only
retained-evidence comparison:** the owned bridge admits finite binary32
normal-or-signed-zero components through exact `abs(component) <= 2` (the next
representable value outside either sign refuses), retains the no-subnormal
intermediate policy, and proves the graph envelope `17` below ceiling `32`.
The internally pinned compare binary and closed per-status protocol now
produce `468/468` matched lanes, zero refusals, and zero mismatches with
comparison digest
`6d973808c8f698f48e1b284367dbf3032d9438348633ae2b74ece22a9b938053`.

The earlier `432/468` result is corrected: its three repeated refusals were
`inputComponentOutOfSupportedDomain` under the superseded `abs<=1` policy,
not intermediate-subnormal refusals. This result establishes only an
authenticated numeric source-to-owned-bridge comparison for the declared
schema-22 corpus. Native object ownership, complete engine semantics,
collision/provider/compile-plan/CLI/CGID behavior, and production equivalence
remain **Unknown/refused**.

## F-225 - Superseded v1 authenticated bridge comparison (offline/static)

**Confirmed by the bounded synthetic CTest and one read-only retained-evidence
diagnostic:** `offline_set_rotation_numeric_bridge_compare_probe` accepts only
the exact 39-record (three runs × thirteen samples) protocol, and the Python
controller authenticates the schema-22 admission proof and all tracked bridge,
numeric, probe-source, and probe-binary identities before execution. No private
words, addresses, paths, or capture bytes are emitted.

The retained v1 comparison was **refused**, not admitted: `432/468` lanes
matched, `3` records returned `inputComponentOutOfSupportedDomain` under the
then-`abs<=1` component policy, and `0` records had output mismatches. The v2
numeric contract supersedes this checkpoint and admits those inputs.

**Unknown/refused:** native ownership, engine behavior,
collision/provider/compile-plan/CLI/CGID integration, and production
equivalence remain outside both numeric contracts.

## F-224 - Confirmed tracked C++/Python numeric bridge parity v2 (offline/static)

**Confirmed by the named CTest and tracked harness:**
`offline_set_rotation_numeric_bridge_probe` and
`tests/test_set_rotation_numeric_bridge_parity.py` reproduce exactly 500
public four-word records from seed `0x13579bdf`. Ten records are deliberate
boundary/refusal cases and 490 are deterministic LCG records. The C++ and
authenticated Python numeric seam agree on 133 accepted and 367 refused
records, including exact output words for every accepted record.

The bounded aggregate digests are corpus
`996ee2b6c6e95da6c3a2e45eacca461fc3ccf42a5fbe54daabceefc0d0c6b893`, status
`71efac75de466df285bbdffed9f4f8341d932eac861283ffb07b081b65cb2be8`, and
accepted output
`92b3c98d7956e9a3647bb73245e4242e1914857f165a969c2d86e420e5b4316b`.
Negative protocol cases fail closed. This is explicitly cross-language parity,
not a claim that the Python model independently proves itself; independent
Fraction parity fixtures remain separate.

**Unknown/refused:** native quaternion source mapping, object ownership,
`hkpMotion`/engine semantics, SetRotation side effects, collision/provider/
compile-plan/CLI/CGID integration, and production equivalence remain outside
the bridge.

## F-223 - Superseded v1 owned-buffer C++ SetRotation numeric bridge (offline/static)

**Confirmed by the offline C++ build, focused CTest, and deterministic parity
vectors:** `ogc::EvaluateSetRotationNumericBridge` is a disconnected
production-language numeric foundation. Its by-value input is copied into a
fixed four-word owned object; its twelve-word output is computed in a distinct
fixed object and returned by value. There is no caller output pointer or
address serialization, so the API's lifetime/non-alias boundary is
construction-based rather than an input assertion.

The bridge uses fixed-width integer arithmetic for the authenticated helper
graph and rounds each arithmetic instruction to binary32 nearest-even. It
preserves the reviewed shuffle masks, `MOVHLPS` source-high-to-destination-low
direction, scalar upper lanes, sign-XOR roles, and store order. Public parity
vectors generated independently from the Fraction oracle pass bit-for-bit;
nonfinite/nonzero-subnormal inputs or intermediates, out-of-box components,
overflow, and envelope violations refuse with bounded statuses.

**Unknown/refused:** no native quaternion source mapping, `hkpMotion` or
engine ownership, SetRotation side effects, collision/provider/compile-plan/
CLI/CGID integration, or production equivalence is claimed. The bridge is not
invoked by existing production paths. No runtime or capture command was run.

## F-222 - Superseded v1 general numeric SetRotation domain certificate (offline/static)

**Confirmed by the authenticated certificate and reproducible tests:** the
  complete pinned 40-instruction helper graph admits a conservative numeric
  envelope of `5` (ceiling `2^3`) from finite binary32 inputs whose component
  magnitudes are at most `1`. The certificate checks the operation order,
  shuffle masks, scalar/packed nodes, three stores, and named positive-zero,
  one, and sign-mask constant roles through authenticated tracked artifacts.

The disconnected `set_rotation_numeric_domain.py` seam performs only
diagnostic numeric evaluation. It applies nearest-even binary32 rounding at
each arithmetic instruction, forbids FMA/reassociation, and refuses any
nonfinite/nonzero-subnormal input or intermediate/output. The exact operational
domain is therefore the component bound plus successful finite-normal-or-zero
execution, not every bit pattern in the box. The certificate and result are
path-free and contain no private values or addresses.

**Unknown/refused:** no native ownership, external `hkpMotion` semantics,
complete SetRotation side effects, collision/provider/compile-plan/CLI/CGID
behavior, or production integration is established. The existing evaluator
remains `schema22-exact-13-corpus-only`; the new numeric seam is not imported
by production code. No runtime or capture command was run.

## F-221 - Confirmed schema-22 corpus-bounded SetRotation admission (offline)

**Confirmed by the authenticated admission tool:** the accepted exact-four
schema-22 set passes the complete bounded diagnostic gate: three pine04
experiment records and one pine05 absence control, normalized agreement,
exact named constants/MXCSR, complete candidate comparison, authenticated
adapter/layout/source roles, and the observed caller-local range contract.
The result is `semantic-admission-corpus-bounded` with
`evaluator_admissible=true`, scope `schema22-exact-13-corpus-only`, safe
domain `exact-declared-corpus-only`, and `468/468` model lanes. The range
proof digest is
`6d06357058aa08f00a984805ce7d5095b048847df0adfe9d015aeeaac4dbcad8`; the
complete proof digest is
`ea7eb5d213f15a37dac6339a1980c0de722d86f27fa02bd6787db5b7017eddf7`.

The machine-code/adapter result does not itself claim source/destination
non-alias. The admitted bounded join is explicitly
`observed-schema22-range-proof-joined-to-adapter-layout`; the adapter's
source/destination role remains an inference, while the range observation is
the controlled-corpus evidence.

The evaluator authenticates this admission source and requires the held
four-role evidence plus retained adapter log. It accepts only exact membership
in the thirteen declared captured input tuples and refuses forged flags,
missing adapter evidence, arbitrary inputs, and one-bit mutations. Native
ownership, complete SetRotation/engine semantics, general quaternion safety,
and production collision/CGID equivalence remain **Unknown/refused**.

## F-220 - Confirmed schema-22 exact-three/control evidence set

**Confirmed by the exact-four held validator:** three distinct pine04
experiment roots plus one distinct pine05 absence-control root are accepted
under schema 22. The bounded result is
`collision-loader-set-rotation-evidence-set` with
`capture_schema=22`, `pine04_runs=3`, `agreement=true`, and
`absence_verified=true`. The normalized-summary digest is
`4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154`; the
source-identity digest is
`67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f`.

Each pine04 record passes the exact range contract (kind fixed, 13 samples,
16/48-byte source/destination sizes, 13/13 pre/post, zero overlap/overflow/
refusal), constants/MXCSR presence, ABI absence, and restoration checks. The
pine05 record passes complete SetRotation experiment/range/constants/MXCSR/
target/helper/ABI absence. All setup and terminal outcomes are canonical
successes with body/cleanup/retention `0/0/0`; cleanup and retention are zero,
with no cleanup failure, registry remnant, or owned survivor.

**Confirmed operational history:** the initial collection order reached the
pine05 control before A3; the control was not repeated. A3 was collected once
in its fresh leaf and the exact-four validator then accepted all four distinct
held roots. **Unknown/refused:** this narrow evidence does not establish
native ownership, complete engine semantics, evaluator promotion, or
production collision/CGID equivalence.

## F-219 - Confirmed first schema-22 pine04 range observation (one run)

**Confirmed by one authorized experiment-only run and held validation:** the
fresh pine04 capture exited 0 and passed the current schema-22 validator for
the exact `treepineforest04.nif` fixture. The record is ready and contains the
fixed `verified-caller-source-destination-range-nonalias` observation with 13
samples, source/destination sizes 16/48, pre/post accepted counts 13/13, and
zero overlap/overflow/refusal counts. Constants and MXCSR evidence are
present, ABI-observer evidence is absent, and restoration/ready invariants
pass.

The one-run semantic digest is
`30b25c565b0f05e13c04ecde2245f2d73805c7b62c7b50d7d9744bdc04fde188`.
Canonical setup and terminal outcome are successful with body/cleanup/
retention `0/0/0`; no `CleanupFailure`, registry transport remnant, owned
Skyrim/oracle process, or `ogc-*` unit remains. The exact held log and
manifest digests are in the build report; no raw constants, addresses, or
private record content is published.

**Unknown:** this single run does not establish exact-three pine04 agreement,
the pine05 absence control, native ownership, complete SetRotation semantics,
or evaluator/production collision/CGID equivalence. Those gates remain
pending/refused.

## F-218 - Confirmed schema-22 plugin rebuild and audited identity closure (offline)

**Confirmed:** the pinned builder rebuilt the Windows plugin target containing
`src/CollisionProbe.cpp` under four-way build limits. The ignored DLL is
1,427,456 bytes with SHA-256
`f2aed6201be7ea15c12984f96b0e4871c9040efb1138b554e2bda15e27dac47b`, and the
package is 489,449 bytes with SHA-256
`4ace83b5dae872992cfb6eb50e32897477d4357a674361b8ed30536efb64ed2a`.
The runner, manifest publisher, held-capture validator, and evidence-set
validator bind this exact plugin identity; the prior schema-21 identity is not
accepted by the current schema-22 contract. The Address Library identity is
unchanged.

**Confirmed:** the rebuilt artifact was not deployed and no runtime or capture
command ran. **Unknown:** native schema-22 range results and all later runtime
semantics remain unobserved; the evaluator and production collision/CGID paths
remain refused.

## F-217 - Confirmed schema-22 caller-local range contract (offline/static)

**Confirmed by code inspection and offline tests:** schema 22 adds a bounded
caller-local observation for the experiment-only SetRotation path. For each
of 13 samples, the implementation checks half-open integer ranges of the
16-byte local quaternion and 48-byte motion-state rotation immediately before
and after the synchronous call. Checked `uintptr_t` arithmetic refuses
overflow; integer interval tests refuse overlap. Only fixed kind, sizes,
counts, and refusal counters are retained.

**Confirmed:** C++ contract, JSON serializer, semantic/diagnostic digests,
Python summarizer, held capture validator, four-role evidence validator, and
semantic admission gate agree on schema 22. Experiment records require 13/13
pre/post successes, sizes 16/48, the fixed kind, and zero rejection counts.
Pine05/non-experiment records require the full group absent/zero/empty. Stale
schema-21 records are rejected by the current path.

**Unknown:** no fresh schema-22 runtime evidence has been collected. This does
not prove native ownership, general hkpMotion semantics, evaluator promotion,
or collision/CGID equivalence. The evaluator remains false and no production
path consumes this contract.

## F-216 - Confirmed structurally independent binary32 sqrt/division oracle (offline/static)

**Confirmed by deterministic tests:** the sqrt/division validation reference
no longer mirrors production scaling, `isqrt`, neighbor-distance, or quotient/
remainder packing. It brackets exact rational significands independently and
uses adjacent midpoint predicates with ties-to-even. Square-root selection
compares `4*S` with `D*(2*q+1)^2`; division compares the exact quotient with
the adjacent binary32 midpoint. Targeted tests cover midpoint parity, carry
into the next exponent, signed zero, minimum/maximum normal values, refusal
states, and a fixed-seed normal-finite differential corpus.

**Confirmed:** production sqrt/division behavior still passes the independent
reference. The adapter analyzer is unchanged at
`ddb7ae5f5fa9b975f48b9e11cbc080c6202aee36fa192fc29559ace08fb06a9f`; the
semantic test hash is
`dab06fd549c08fc247983098db8a1481db748dfdeb70c137b4fe242c8a7484c8`.

**Unknown/blocking:** this closes only the test-oracle independence concern.
It does not establish native source/workspace pointer non-alias, general
`hkpMotion` ownership, complete SetRotation semantics, or production
collision/CGID equivalence. The evaluator remains refused.

## F-215 - Confirmed authenticated adapter/layout and numeric-boundary hardening (offline/static)

**Confirmed by bounded offline tests and read-only analysis:** the adapter
analyzer authenticates the historical log SHA
`cf772b3f140ce0ae7b45f0593ea5895c162b5972c8b96a239913599ac9101cea` and its
closed six-entry manifest SHA
`772b4db1ccbf7248a9ddf746cc7915af60dd5db8fbb233811ecc9a955a25fd01` through
held no-follow descriptors. It authenticates these CommonLib declaration
files by exact SHA-256: `hkpMotion.h`
`af0e21f226d789e74972a957b513687203aad5350d065aeb86a985040c8c4132`,
`hkMotionState.h`
`1745535fe76e240eea12ae7c42e43d367dae16718c2ad8a794ce307228934fe6`,
`hkTransform.h`
`17b28407bdbdf9b9efef6816619f2d5563892d311a264829332370a96c7b99eb`,
`hkRotation.h`
`a4c689d6a6d795af4a36f5939c5a8b4e8c082fcb982e77971b5815fba2e0b4ce`, and
`hkMatrix3.h`
`8b0c5e242622a7d84ffde4aa515440e144aca7291d53a546c2bfdcca6b915096`.
The symbolic adapter executor derives the register expressions and joins the
three stores to the parsed field/static-assert layout evidence; it does not
emit an unauthenticated checkout-commit claim. Decoder bytes are held in a
sealed memfd, and output is streamed under a fixed cap and timeout.

**Confirmed:** exact binary32 square-root and division reference/differential
tests cover midpoint ties, adjacent representable values, signed zero,
normal limits, refusal states, and a deterministic random finite corpus. The
MXCSR classifier treats bit 7 as the invalid-operation exception mask; only
bits above the 16-bit register are reserved/refused.

**Unknown/blocking:** this hardens evidence provenance and numeric diagnostics;
it does not establish source/workspace native pointer inequality, general
`hkpMotion` ownership, complete SetRotation semantics, or production
collision/CGID equivalence. The evaluator remains refused at
`source-destination-nonalias-unproven`.

## F-214 - Confirmed bounded adapter attribution and complete candidate rejection (offline/static)

**Confirmed by authenticated offline analysis:** the retained historical
same-image window contains two exact leaf adapters. The entry range
`[0xB32870,0xB3287F)` is 15 bytes with digest
`bb1e504d0bb3013b4dbc5493786c3acae4e309c63ea08fc771f0c838bb441435`; the
target range `[0xBE65B0,0xBE65C2)` is 18 bytes with digest
`6c84bed1cf8f62cf7005ee667e0c08cbec36c688c71bc4766e1ee47d13401b78`.
Both decode to the pinned normalized move/lea/tail-jump sequences and end at
the authenticated implementation. The analyzer authenticates
`tools/analyze_loaded_window.py` at
`a89fcb8cf961d10e84132774879c1cefdc91bb93ac142717363ab814be532c25` and the
project call/capture source `src/CollisionProbe.cpp` at SHA-256
`de99393779f253fdc8ae6eed52de7b5950d254ffcdcf0d1b256f813d25a2a2cb`.
The CommonLib declaration/layout join uses the five exact header SHA-256 pins
listed in F-215 and parsed field/static-assert evidence; no unauthenticated
checkout-commit claim is used.

The bounded symbolic join establishes controlled-path roles
`R8=hkpMotion*+0x20` and helper stores at transform-column offsets `0/16/32`,
matching the source capture fields. This closes external capture attribution
only for the authenticated source/layout-bound path. Source/workspace
pointer non-alias is classified as
`source-local-stack-vs-motion-object-role-distinct-inference`; exact native
pointer inequality and general engine ownership remain **Unknown**, so the
evaluator remains refused.

**Confirmed within the approved private set:** the explicit integer-significand
binary32 normalize-first and normalize-first-transposed competitors produce
stable mismatches `[80,80,80]` and `[91,91,91]`; all other named competitors
also have stable nonzero mismatches. The complete inventory reports
`unique=true`. This is bounded candidate rejection, not promotion of
SetRotation, `hkpMotion`, collision, provider, or CGID behavior.

## F-213 - Confirmed path-local provenance and bounded candidate refusal (offline/static)

**Confirmed by the descriptor-bound static admission pass:** the authenticated
37-entry caller window forwards caller-supplied `RDX` to the pinned helper,
assigns the helper's destination as `RCX=R8`, authenticates the later
`RDI=R8` workspace alias, and invokes the helper. The helper's stores at
offsets `0`, `16`, and `32` are accounted for, and no later caller store
overwrites those offsets before return. Adapter origin is not established;
the bounded input classification is
`caller-supplied-rdx-adapter-origin-unproven`. The normalized provenance
digest is recorded in the current build report.

**Unknown and still blocking:** this path-local window does not prove that
`RDX` and `R8` are non-aliasing at the external entry, does not authenticate
the adapter branch that establishes entry ownership, and does not prove that
the native capture's external motion-object rotation is the helper workspace
or its three stores. The result therefore labels external capture-output
attribution `unproven`; no external `hkpMotion` or general engine ownership
claim follows.

**Confirmed within the private evidence boundary:** the closed candidate
inventory reports canonical `468/468` and stable per-run nonzero mismatches
for transpose/layout, lane, constant-slot, arithmetic-tree, MOVHLPS,
SHUFPS, and sign-mask variants. `normalize-first` is explicitly
`unsupported-safe-bit-model`; it is not silently treated as rejected. The
candidate gate is consequently `not-admitted`, and the evaluator remains
refused. This is a bounded uniqueness diagnostic, not a semantic promotion.

## F-212 - Confirmed bounded SetRotation semantic candidate, evaluator remains refused (offline/static)

**Confirmed by the descriptor-bound offline admission tool:** the exact
three-role pine04 experiment set and pine05 absence control remain valid under
the authenticated schema-21 evidence boundary. The three private constant
vectors classify consistently against a closed general IEEE/SIMD allowlist
(sign-mask lane vectors and a scalar-one vector), with every nominal-zero lane
authenticated as exact positive zero; negative-zero alternatives are refused
because XORPS observes their sign bit. The words are consumed only in memory
and are not retained in tracked source. The owner-thread MXCSR
classification is stable as nearest rounding, FTZ off, and DAZ off, with its
sticky status/mask state represented only by the bounded classification digest
`d8c09684f882d1f2cdd1cdffae699d9a55abdd2facc09990f2057aea93c00f6`.

**Confirmed within the private evidence boundary:** the clean-room
uint32/binary32 interpreter covers the pinned helper graph, explicit
round-to-nearest-even operations, packed/scalar SSE lane behavior, shuffles,
XORs, MOVHLPS lane direction, and all three stores. The structured operation
trace digest is
`7582800ea776304628e6f5b07863540fb6286e6ea894afd3860eddb234cfe49b`. It
agrees with all `468/468` expected matrix lanes
across the three pine04 records. Its bounded candidate output digest is
`d19a312ab55dc675253ae9df5e5e155a91952d737936ec3beab58f2e616e72d9`, and its
constant classification digest is
`421eef8a1a87931240d9e76cc8fc304c79dd89a3834d927d88d9b192f8bcd1bf`.

**Unknown and still blocking promotion:** the static caller ownership proof
is path-local only and does not establish the complete external object/entry
alias boundary. Competing normalize-first, layout, lane-association, and
arithmetic-tree candidates have not been independently rejected. The bounded
result therefore reports `semantic-admission-refused` with
`caller-ownership-and-competing-candidate-gates-unproven`; the existing
evaluator remains refused even though the candidate corpus comparison matches.
No external `hkpMotion`, rigid-body, collision, provider, compile-plan, CLI,
or CGID behavior is claimed or wired.

## F-211 - Confirmed normalized SetRotation helper IR, evaluator remains refused (offline/static)

**Confirmed by deterministic offline tests:**
`tools/set_rotation_static_ir.py` accepts only the tracked normalized
specification bound to the approved schema-21 summary/source identity digests,
the helper range `[0xA89B70,0xA89C07)`, helper 151-byte digest
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`, the
139-byte implementation digest
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54`, constant
operand RVAs `0x193B300`, `0x193AF40`, `0x193B310`, call `0xBE65FE`, and
post-call `0xBE6603`. The normalized record covers the pinned 40-entry helper
and reviewed 37-entry caller inventory, source shuffles, packed/scalar order,
constant-read order, all three result stores, save/restore boundaries, and
the single direct call. The caller's bounded decoder-continuation marker is
accounting metadata only; no code byte is retained.

**Confirmed by adversarial tests:** changed range/hash/count/RVA/order,
unsupported instruction, constant promotion, candidate ambiguity, symlink,
oversize, duplicate JSON, referenced-source mutation/symlink/path-escape, and
namespace mutations refuse. The verifier authenticates the canonical decoder
and corpus-validator source pins through held no-follow descriptors. The
diagnostic evaluator seam is
bit-oriented at its input boundary: signed zero is accepted while non-finite
and nonzero-subnormal words are refused. It then returns
`helper-semantics-unproven`; no arithmetic candidate is implemented.

**Confirmed within the private evidence boundary:** schema-21 authenticates
the three ordered same-image constant operands. Their words/digests are not
retained in the tracked IR. **Unknown and still blocking:** their
mathematical/operation semantic association, complete external entry
ownership/alias proof, MXCSR rounding/FTZ/DAZ/exception state, and a safe
intermediate domain. The static spec therefore remains
`structural-only-refused`; no external `hkpMotion`,
rigid-body, collision, provider, compile-plan, CLI, or CGID behavior is
claimed or wired. No runtime command or new capture was used.

## F-210 - Confirmed approved schema-21 experiment/control evidence set

**Confirmed by independent review and read-only validation:** three distinct
pine04 experiment roots and one distinct pine05 absence-control root satisfy
the canonical setup/outcome, held identity, closed-manifest, audited source
identity, cleanup/transport/unit absence, and schema-21 contracts. The three
pine04 records agree; pine05 passes the absence contract; ABI-observer fields
are absent everywhere.

The bounded result is schema 1, event
`collision-loader-set-rotation-evidence-set`, `pine04_runs=3`,
`agreement=true`, `absence_verified=true`, normalized-summary digest
`4153dd9f93b77dab7ebcd22acc52ce9a9d9e469ac2c60a4549a55a3d776fbee8`, and
source-identity digest
`be6b7abfc487047b660cebc21ed46abec2026cc3bf5099057bca15e14a1b9e9e`.

**Confirmed narrow claim:** the evidence set establishes repeatable normalized
schema-21 SetRotation experiment evidence for the controlled pine04 fixture
and absence of SetRotation evidence in pine05. **Not proven:** external
`hkpMotion`, rigid-body/collision/CGID behavior, engine ownership, complete
SetRotation semantics, or general semantic equivalence. The next admitted
milestone is disconnected normalized static-helper IR and a clean-room
bit-level internal quaternion-to-three-column-matrix evaluator.

## F-209 - Confirmed experiment-only ABI exclusion and environment scrub (static)

**Confirmed by offline tests:** `validate_collision_capture.py` refuses every
normalized SetRotation ABI-observer field unless it is false/zero/empty on the
held, manifest-authenticated record. Populated observer evidence cannot pass
the experiment/constants/MXCSR route.

**Confirmed by offline tests:** the collision runner uses `env -u
GRASS_ORACLE_PRIVATE_SET_ROTATION_ABI_OBSERVER` and does not assign an observer
enable variable. A caller-provided inherited enable is removed before the
experiment-only launch environment is constructed.

This was the pre-evidence static checkpoint; F-210 records the later narrow
approval of the exact-three pine04 experiment and pine05 absence control.

## F-208 - Confirmed publish-then-validate held capture boundary (static)

**Confirmed by offline tests:** full-mode capture publication now precedes all
schema-21 semantic checks. The publisher writes the three real files and
manifest through held descriptors; `validate_collision_capture.py` then reads
the published log through that same held capture FD and authenticates the
bounded existing summarizer source before in-memory validation.

**Confirmed:** capsule readiness, exact fixture, pine04 target/helper,
experiment/constants/MXCSR, and optional motion-window checks remain fail
closed. Missing/bad/replaced logs cannot reach `runner_final_success` or a
successful native outcome. Actual source/staged plugin and Address Library
hashes are checked against audited pins before publication, and the publisher
rejects mismatches before creating capture artifacts.

This was an offline ordering and identity boundary before the approved set;
F-210 records the later evidence result. Broader native claims remain Unknown.

## F-207 - Confirmed descriptor-bound final capture publication (static)

**Confirmed by offline tests:** the runner's final capture publication uses
the authenticated `write_collision_capture_manifest.py` source loader with
held runtime/capture FDs. It securely reads the three real artifacts, creates
exclusive owner-only destination files, fsyncs and rereads them, and writes
the exact six-entry manifest last with no pathname `cd`, redirect, append, or
copy operation. Root, file, and manifest identities are checked after close.

**Confirmed:** destination symlinks/files, held-root pathname replacement,
source mutation/truncation/growth, oversize input, and post-open manifest
replacement are refusal cases; outside sentinels remain unchanged. The
publication failure stage is before successful native-outcome telemetry, and
setup-only still does not publish native evidence.

This was an offline publication boundary before the approved set; F-210
records the later evidence result. Broader native claims remain Unknown.

## F-206 - Confirmed experiment-only schema-21 evidence-set boundary (static)

**Confirmed by offline tests:** the isolated runner refuses the ABI-observer
mode before setup/runtime with `unwind_metadata_unproven`; the existing
fail-closed observer implementation and C++ contract tests remain unchanged.
Experiment-only SetRotation capture is the sole admissible shell route for
this milestone.

**Confirmed by offline tests:** the new evidence-set validator admits only
three distinct pine04 experiment roots and one distinct pine05 control root.
It holds no-follow directory descriptors, authenticates bounded in-memory
validator sources, requires canonical full-run `PrelaunchSetup.json` and
successful `NativeRunOutcome.json`, and verifies the exact manifest grammar
including the runner's three identity-only labels. Schema-21 experiment,
constants, MXCSR, exact-three normalized agreement, and pine05 absence/ABI
leakage checks are all fail-closed.
The runner's three real `SHA256SUMS` entries are written capture-relative,
which is the only path spelling accepted by the closed validator.
The validator pins the reviewed plugin and Address Library digests and exposes
only an aggregate source-identity digest in its result.
The shell runner does not export the historical ABI-observer environment after
parser refusal, so the rejected hook has no executable route in this boundary.

This was the pre-evidence validator checkpoint; F-210 records the later
four-directory approval. No arithmetic promotion follows from that approval.

## F-205 - Confirmed native refusal gate and bounded terminal outcome telemetry (static)

**Confirmed:** source mapping and the existing fail-closed unit test identify
the retained preflight-05 native refusal as `unwind_metadata_unproven` from
`RuntimeObserverInstallGate` (`src/CollisionProbe.cpp:3212-3222`, gate
implementation `src/RestorableContextHook.cpp:445-466`), before ABI observer
site/range instrumentation (`tests/RestorableContextHookTests.cpp:300`).
The bounded `unreadable` record therefore does not prove an unreadable engine
range, asset, or plugin source, and no native approximation was introduced.

**Confirmed by offline tests:** post-prelaunch full-mode terminal paths now
publish an owner-only descriptor-bound `NativeRunOutcome.json` with fixed
stage/reason categories and bounded body/cleanup/retention statuses. The
artifact is exclusive, fsynced, canonical-readback checked, and identity
attested without retaining private native output. Cleanup/retention failures
remain separate from the runner body result, and telemetry failure is
fail-closed. Setup-only emits no native outcome.

**Confirmed:** scoped cleanup passes held cgroup identity to every process
census/signal path; the scanner never enumerates unrelated global `/proc` in
scoped mode. The earlier permission-denied observation was a separate manual
unscoped scan. Live preflight-05 numeric exit and authoritative cleanup/
retention remain **Unknown**; no retry was run.

## F-204 - Confirmed setup success but refused native pine04 preflight-05

**Confirmed:** one approved fresh full-mode pine04 run produced a valid setup
artifact (`staging-preconditions/success`, child status 0, reason
`setup-complete`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`). The
staged GrassOracle and Address Library files matched their reviewed source
identities. The private schema-21 record names the exact pine04 fixture but is
`unreadable`; no native summary, public capture log, or manifest was accepted.

**Confirmed:** no exact-prefix command survivor, cleanup-failure marker,
registry transport object, CGID output, or `ogc-*` systemd unit was observed
after the run. **Unknown:** the terminal session exposed neither the numeric
outer exit nor an authoritative cleanup artifact, so cleanup-before-retention
is not claimed.

**Unknown:** native constants/RVAs/ordered words, MXCSR reset/restore/call
boundaries, ABI/helper acceptance, loaded-runtime provenance, and capture
validity remain unestablished. The native gate must be diagnosed before any
further full retry; no retry was performed.

## F-203 - Confirmed descriptor-relative full staging and large-reference profile boundary (static)

**Confirmed:** the active collision staging transaction mutates only through
held runtime-root and prefix descriptors. Root/Data links are created
descriptor-relative with exact source targets and existing entries refused;
PrecacheGrass, NGIO, GrassControl, source Grass, and source SKSE entries are
excluded or required absent. Fresh local Grass, prefix Documents/INI/SKSE
directories, exact configuration copies, and owned regular log reset are
created or checked without recursive/pathname cleanup.

**Confirmed:** large-reference profile-attestor override paths are accepted
only when canonical, non-symlinked, and equal to the pinned digest
`d165c78f805617fdac3d7843522917c918112415fde8bfeefbf59a6a5f1f0dcd`.
Verify-only and tagged prefix initialization use the same bounded in-memory
loader and mandatory mode-specific marker proof; the registry command handoff
uses that loader as well, so raw direct profile pathname execution is absent
from the large-reference profile paths.

**Unknown:** no live staging or native runtime evidence was collected by this
repair. The retained preflight-04 generic status remains **Unknown** and
setup-05 remains **Unknown**.

## F-202 - Confirmed descriptor-relative plugin/Address Library staging (static)

**Confirmed:** both full-mode plugin copies use the held runtime-root
descriptor and an `O_NOFOLLOW|O_CLOEXEC` directory chain to the canonical
plugins directory. Sources are canonical bounded regular files whose complete
bytes and expected SHA-256 are verified before destination creation.
Destinations use exclusive owner-safe creation and are fsynced and checked by
descriptor, size, mode, hash, readback, and directory-entry identity. Directory
identities are revalidated before, during, and after copying.

**Confirmed:** existing regular destinations, symlinks, plugins-directory
substitution, source symlink/hash/mutation, and post-copy identity mismatch
cannot produce accepted staging or modify outside sentinels. The staging child
retains only the runtime-root descriptor; registered capture/cgroup/profile/
tool descriptors are closed and checked for absence. Plugin-copy,
Address-Library-copy, and staged-identity categories remain separate.

**Unknown:** this static repair does not identify the retained preflight-04
generic status 1 and does not establish live staging, native capture, or
runtime evidence. No retry was performed; setup-05 remains **Unknown**.

## F-201 - Confirmed typed staging diagnostics and parent-scope repair (static)

**Confirmed:** full-mode staging now emits bounded, allowlisted categories for
root/Data enumeration and link failure, plugin/Address Library copy failure,
staged identity/hash mismatch, sanitization, config/directory creation, and
log reset. The staging child suppresses raw command output and the writer
accepts each category only as a failed `staging-preconditions` state with a
null child status. Unknown statuses remain fail-closed; the existing generic
nonzero refusal is retained for untyped failures.

**Confirmed:** the runner parent defines canonical
`Data/SKSE/Plugins/GrassOracle.dll` and
`Data/SKSE/Plugins/versionlib-1-6-1170-0.bin` destinations after overlay
canonicalization. An offline exact-source reproduction successfully stages
both files, verifies hashes, and consumes both parent variables under
`set -u`; no raw sentinel reaches output. A staging failure returns before the
Gamescope branch, while partial overlay evidence remains under the retained
runtime boundary.

**Unknown:** the retained preflight-04 artifact's earlier generic status 1 is
not assigned to one of the new substages. No runtime retry was performed.
Setup-05 remains **Unknown**, and no native capture or schema-21 evidence is
established by this static repair.

## F-200 - Confirmed full-mode pine04 preflight-04 refusal before native capture

**Confirmed:** the sole approved full-mode preflight exited 1 and produced a
current typed schema-1 artifact (163 bytes, mode 0600, SHA-256
`bc61815c9f77d323cadbcd36f3781d118efea67f0146e7bdc88ae4b818cc1502`) with
`staging-preconditions/failed/child_status=1` and reason
`staging-preconditions-failed`. Writer validation passes.

**Confirmed:** no native `GrassOracle.log`, schema-21 summary/public record,
or native evidence was produced. No Gamescope/Skyrim launch, process-
ownership/loaded-window artifact, `SHA256SUMS`, or candidate output exists.
The fresh runtime root is preserved with zero dedicated-prefix survivors and
no `CleanupFailure.json`. Overlay game links exist from the preflight staging
attempt, but plugin and Address Library destination files are absent; no
plugin/AL staging identity is claimed.

Read-only source hashes were GrassOracle.dll
`65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e` and
Address Library
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`;
destination identity remains unavailable.

**Unknown:** the refusal does not establish any constants/RVAs/digests/words,
MXCSR reset/restore/call boundaries, ABI/helper/target contracts, exact native
pine04 fixture behavior, or native cleanup/retention success. The private
Proton log was not read. No retry or alternate mode occurred.

Read-only source hashes were GrassOracle.dll
`65ae0ae6f1218aee1be6f28c602f636f5a47333bbd53e9dd55bffa7198b28e6e` and
Address Library
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`;
destination identity remains unavailable.

## F-199 - Confirmed fresh setup-06 prelaunch setup-only checkpoint

**Confirmed:** one and only one approved fresh setup-only command completed for
`pine04`. The current writer validates its 151-byte, mode-0600 schema-1
artifact with SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`:
`stage=registry-readback`, `status=success`, `child_status=0`,
`reason=setup-only-complete`. This typed success is evidence that the
mandatory profile marker boundary and setup/readback path passed; the raw
positive marker is not retained.

**Confirmed:** cleanup-before-retention succeeded. Fresh runtime root
`collision-loader-20260826T025146Z-82562` was retained with no dedicated-prefix
survivors, no `CleanupFailure.json`, and no temporary `ogc-registry` directory,
command script, or query output. No overlay `Data`, plugin, Address Library,
Gamescope, Skyrim/native capture/log/schema, process-ownership,
loaded-window, or candidate artifact exists. The only extra capture entry is a
private Proton diagnostic log, which was not read or published.

**Unknown/residual:** no separate outer exit field was available from the
completed tool session, although the typed success/cleanup/retention state is
consistent with normal runner exit 0. This does not establish native capture
or immutable runtime provenance. Setup-05 remains **Unknown** and no retry was
performed.

## F-198 - Confirmed mandatory profile proof and registry privacy gate (static)

**Confirmed implementation:** a configured profile diagnostic descriptor is
mandatory. The attestor reports only fixed allowlisted categories, propagates
inheritable/write/close failures, and cannot exec Proton after positive-marker
emission fails. Verify-only requires exactly one `attested` marker; executable
wrapper calls require exactly one `profile-attested` marker. The no-descriptor
legacy path remains optional.

**Confirmed implementation:** shell and registry transport parents fail closed
on empty, duplicate, malformed, oversized, unknown, or mismatched markers as
`profile-status-unavailable`. Child status is retained only after proof, and
the transport does not consume or validate registry output without proof.
Concrete source/profile refusal categories remain distinct and retain the
null-child profile-attestation artifact combination. Existing five read-only
selected-Proton witness FDs are unchanged.

**Confirmed static validation:** no-marker 0/17/125 tests, duplicate/
mismatched/oversized protocol tests, FD failure tests, no-Proton-exec tests,
and no-validator-consumption coverage pass. No runtime command ran. Setup-05
remains **Unknown**; live setup-06 is not authorized by this static change.

## F-197 - Confirmed typed profile failure and full-launch authentication boundary (static)

**Confirmed implementation:** the pinned selected-Proton profile source now
communicates through a bounded fixed-line descriptor protocol. It can prove
only allowlisted source path/open/identity/hash, selected-input, and loader
compile refusal categories, plus attestation markers. The descriptor is
closed before the attestor invokes Proton; raw child streams and arbitrary
exception/path/argv text remain suppressed. The five read-only selected-Proton
profile witness descriptors remain intentional and are unchanged.

**Confirmed implementation:** profile-loader categories publish only strict
`profile-attestation` failures with a null child status. A `profile-attested`
marker allows prefix-init and registry-add to retain a truthful Proton child
nonzero status. `PrelaunchSetup.json` rejects profile-stage prefix-missing,
registry/staging, and success combinations. No setup artifact is published
for profile success.

**Confirmed implementation:** full-mode headless launch authenticates and
compiles the pinned profile-attestor bytes in memory after bounded
`O_NOFOLLOW|O_CLOEXEC` read/hash/identity checks; it does not direct-exec the
attestor pathname. Static launcher tests prove exact fixed argv and reject
pathname-loader substitution markers.

**Unknown:** this is static-only. No Proton, Wine, Gamescope, Skyrim, or native
runtime command was run. Setup-05's earlier pre-capture refusal remains
Unknown and is not attributed to this repair; the selected Proton final
pathname-to-exec race remains a documented residual.

## F-196 - Confirmed post-capture profile loader boundary (static)

**Confirmed implementation:** the redundant pre-cgroup whole-runner profile
source re-exec and `OGC_COLLISION_PROFILE_*` descriptor protocol are removed.
The canonical profile-attestor is now loaded and authenticated just in time
for verification, prefix initialization, registry add, and query production,
after the capture/cgroup boundary exists. The existing five-input profile
contract and sensitive-FD closure remain required.

**Confirmed telemetry/static validation:** profile-loader failure after the
capture boundary publishes a typed `profile-attestation` refusal; ambiguous
loader status is represented as `child_status=null` and
`child-status-unavailable`. Collision tests pass 48/48; full Python discovery
passes 416 with one skip. No runtime command was run for this repair.

**Unknown:** this removes an unnecessary cross-systemd FD/bootstrap failure
surface but does not prove it caused setup-05. Setup-05's exact pre-capture
refusal remains Unknown. Fixed-command and selected-Proton final pathname
TOCTOU residuals remain unchanged.

## F-195 - Confirmed setup-05 fail-closed prelaunch boundary

**Confirmed:** one approved fresh `pine04 --prelaunch-setup-only` invocation
exited 1. Its requested capture directory remained absent and no new runtime
root was observed, so no `PrelaunchSetup.json` or private query output exists
for this attempt. No plugin/Address Library/overlay staging, Gamescope,
Skyrim, native capture, pine05, comparator, or candidate work was reached, and
no exact project-owned unit remained.

**Unknown:** the runner did not durably expose the exact prelaunch stage,
child status, or reason. This is only a fail-closed prelaunch refusal; it is
not evidence for any registry-readback category and does not establish
cleanup/retention success. No retry was performed.

## F-194 - Confirmed authenticated-byte collision source loaders (static)

**Confirmed implementation:** production collision transport, validator, and
selected-Proton profile source execution uses a fixed child-boundary loader.
It opens only a canonical bounded regular file with
`O_NOFOLLOW|O_CLOEXEC`, binds pathname and descriptor identity, streams and
checks the runner-pinned SHA-256, rechecks identity, closes the source FD, and
then compiles the verified bytes in memory. The transport loads the validator
from the same verified-byte boundary. Production Bash no longer acquires
transport/validator source FDs by redirection.

**Confirmed static validation:** 47 focused collision tests and 415 full
Python tests (one skipped) pass. Tests cover replacement before loader
acquisition with a non-executed payload marker, symlink refusal, loader flag
requirements, validator top-level non-execution on digest failure, profile
child FD closure, and runner pin equality. No runtime command was run.

**Unknown/residual:** this authenticates source bytes before top-level
execution; it does not prove exact bytes later consumed by Wine from the fixed
`.cmd` pathname, eliminate the selected Proton final pathname-to-exec race,
or establish immutable loaded-runtime provenance.

## F-193 - Confirmed held-source collision preflight authentication (historical checkpoint)

**Historical checkpoint:** the earlier collision preflight source boundary
used held descriptors for transport, validator, and profile-attestor
attestation. F-194 supersedes its source-execution detail with authenticated
in-memory loaders while retaining the exact five-input selected-Proton gate
and child FD-closure boundary.

**Confirmed static validation:** runner-pinned SHA constants are checked
against the current source files. Executable child-boundary tests prove that
only explicitly retained tool/profile descriptors reach their attestation
children, and that a fake Proton descendant receives neither the profile
source descriptor nor unrelated sensitive descriptors. No runtime command was
run.

**Unknown/residual:** same-UID mutation between final fixed-command
re-attestation and Wine pathname lookup remains possible. Pre/post
re-attestation proves descriptor-created and rechecked state, not the exact
bytes ultimately executed, and does not establish immutable loaded-runtime
provenance.

## F-192 - Confirmed hardened collision transport boundary

**Confirmed implementation:** cleanup now proves ownership of the exact
registry directory, fixed command, and output objects before every deletion.
If a file is replaced, or the directory is renamed/replaced, the replacement
is not deleted and cleanup fails closed; no artifact claims that raw query
output was removed. The fixed transport and validator are bounded canonical
inputs loaded through the authenticated-byte loader with SHA-256 checks before
top-level execution and a validator-source recheck after validation.

**Confirmed protocol/profile boundary:** the status-only protocol is capped
at 512 bytes and rejects malformed or oversized framing. An over-cap output
is never read; validator status 9 is accepted only with producer status 0 or
141, while nonzero/ambiguous/timeout outcomes remain conservative. Prefix
initialization, registry add, and query production invoke the exact selected
Proton profile attestor (profile ID `ogc.selected-proton-10.0-5-input-v1`,
profile digest
`e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7`). This
proves only the host's five-input profile gate; pathname-to-exec TOCTOU and
loaded-runtime provenance remain Unknown.

**Confirmed static validation:** 40 focused collision tests pass. The runner
does not inspect unrelated global raw argv; its dedicated scoped lifecycle
remains the process-ownership boundary. No runtime command was run.

**Unknown:** no new live setup-only attempt has exercised this transport, so
successful registry readback and cleanup/retention remain unestablished.

## F-191 - Confirmed fixed command-file registry transport boundary

**Confirmed implementation:** the collision setup registry query now runs
through an ephemeral fixed command/output pair in a fresh descriptor-bound
`drive_c/ogc-registry` directory. The held prefix, drive, transport directory,
script, and output identities are rechecked; output is bounded to 65,536 bytes;
cleanup unlinks both fixed names, fsyncs, removes the directory, and proves
absence before the numeric-only result is emitted. Cleanup failure is a
distinct fail-closed result.

**Confirmed privacy and status boundary:** the producer's stdout/stderr and
validator output are suppressed, and only allowlisted status fields cross the
helper boundary. Status 125 is never treated as wrapper proof. Empty/oversize
precedence, timeout, replacement, missing output, script mutation, producer
stderr, and sensitive-FD tests pass. No runtime command was run for this
static change.

**Unknown residual:** the selected Proton script retains a final pathname-
to-exec race despite immediate profile rechecks, while the collision validator
executes from authenticated in-memory source bytes. The fixed command retains a same-UID pathname
mutation window between final re-attestation and Wine lookup. No immutable
executable provenance is claimed.

**Unknown:** this transport has not yet been exercised by a fresh Proton
setup-only run. Successful live registry readback and retention remain
unestablished; setup-04 is prior failure evidence and is not retroactively
promoted.

## F-190 - Confirmed fresh setup-04 empty-stream refusal

**Confirmed:** exactly one approved fresh `pine04 --prelaunch-setup-only`
command reached registry readback and exited 1. The current strict artifact
validator accepted `registry-readback` / `failed` / `child_status=null` /
`registry-query-empty` (validator status 3). Its artifact SHA-256 is
`b684f686467664cac62f43c316f599b184cfe9e1b1a3a1b5f5bb9752bb6a20c5`.

**Confirmed boundary:** no plugin or Address Library staging, overlay `Data`,
Gamescope, Skyrim, native capture, pine05, comparator, or candidate work
occurred. The capture contains only the setup artifact and bounded Proton log;
no query text was published. No `CleanupFailure.json` or exact project-owned
unit remained. The ignored runtime root is retained as bounded failure
evidence, not accepted setup-only success or final native containment proof.

**Unknown:** this run established the empty-stream discriminator but did not
test a current oversize stream or establish successful registry readback and
retention. No retry was made.

## F-189 - Confirmed split empty/oversize registry refusal contract

**Confirmed implementation:** status 3 now denotes only an empty query stream;
status 9 denotes only an over-bound stream. New artifact reasons are
`registry-query-empty` and `registry-query-oversize`. Empty accepts producer
status 0 only; oversize accepts producer status 0 or 141. Statuses 4-8 and
ambiguous failures remain fail-closed. Historical combined artifacts are
readable only through the explicit legacy validator; the descriptor-bound
writer rejects them and cannot newly emit that pre-split reason.

**Confirmed scope:** this was a static implementation/test change. No runtime
command was run and setup-03's prior combined artifact was not rewritten.

## F-188 - Confirmed historical pre-split setup-only refusal

**Confirmed historical evidence:** setup-03's `pine04
--prelaunch-setup-only` verification reached registry readback and exited 1.
Its independently readable owner-only pre-split artifact records
`registry-readback`, `failed`, `child_status=null`, and
`registry-query-empty-or-oversize`; SHA-256 is
`51b135650139955a78122d4cea8d55b2b8be22cc203417ad9628f4faf9f3781e`. It is
not a current split-category result.

**Confirmed boundary:** no plugin or Address Library staging, overlay `Data`,
Gamescope, Skyrim, or native capture occurred. No cleanup-failure marker or
project-owned unit was observed. The ignored runtime/capture remain bounded
failure evidence, not accepted setup-only or retention success.

**Unknown:** the historical combined category does not distinguish empty from
over-cap without retaining query output. It cannot be retroactively split.

**Confirmed static prefix evidence:** read-only parsing of the retained
`system.reg` found exactly one target key section and one well-formed string
value row matching the intended overlay identity. This does not establish
that the query stream carried that value. The retained Proton log supplied
only bounded mention counts; raw log/query text was not copied or published.

## F-187 - Confirmed categorical registry-readback refusal boundary

**Confirmed implementation:** the collision setup validator has bounded
statuses for empty/oversize input, decode/format failure, row-count mismatch,
name/type mismatch, exact-value mismatch, and traversal. The shell maps only
those exact statuses to allowlisted `PrelaunchSetup.json` reasons; unknown
statuses remain the generic `registry-readback-failed` refusal. Query output
and values never enter the artifact or public diagnostics. Producer stderr is
suppressed at the pipeline boundary. External status 125 is represented as
null/`child-status-unavailable`; empty status 3 requires producer status 0,
while oversize status 9 may take precedence with producer status 0 or 141.
Other simultaneous failures remain conservative.

**Confirmed evidence boundary:** the retained setup-02 artifact predates this
taxonomy and remains a valid generic `registry-readback-failed` record. Its
raw query stream was not retained, so no categorical cause can be assigned
retroactively. No runtime retry was performed for this static repair.

## F-186 - Confirmed post-hardening setup-only validator refusal

**Confirmed:** exactly one approved fresh post-hardening setup-only run reached
the registry query stage; the bounded exact-row validator rejected the stream;
category **Unknown**. Its owner-only artifact is independently valid and
records `registry-readback`, `failed`, `child_status=null`, and
`registry-readback-failed`. The raw pipe is not retained, so no narrower cause
is claimed.

**Confirmed boundary:** the dedicated prefix and empty overlay were retained
as ignored failure evidence. No plugin or Address Library was staged, and
Gamescope, Skyrim, and native capture were not started. No cleanup-failure
marker was emitted and no project-owned user unit was present during
post-run inspection; this failed prelaunch result is not promoted as final
retention proof. No second verification or retry was made.

**Unknown:** the bounded exact-row validator rejected the stream; the exact
category cannot be recovered because raw query output is intentionally not
persisted.

## F-185 - Confirmed collision prelaunch setup boundary and retained refusal

**Confirmed implementation:** the collision runner has a shared bounded
prelaunch setup contract. `PrelaunchSetup.json` is an owner-only, descriptor-
bound artifact with exact stage/status/child-status/reason enums. Prefix
initialization, registry add/readback, and full-mode staging execute through
the same sensitive-FD-closing child boundary. The developer-only
`--prelaunch-setup-only` mode stops after registry readback and cannot stage
the plugin or Address Library or launch Gamescope/Skyrim.

**Confirmed historical bounded run:** the earlier pre-hardening setup-only attempt's
`reg.exe query` returned zero and the pre-hardening artifact recorded
registry-readback success, but the query value was not retained or validated.
It therefore is not accepted readback evidence under the repaired contract.
The attempt then refused at lifecycle retention with a durable
`runtime-retain-precondition` / `retain-precondition` marker, cleanup status
0, retention status 1, and scoped ownership. The exact fresh runtime root and
capture are retained. No plugin, Address Library, Gamescope, Skyrim, or native
capture activity occurred; this is not native or game evidence.

**Confirmed repair/static boundary:** the runner now requires bounded exact
registry-value validation before publishing readback success and performs
exact-prefix cleanup before retention, matching the full launcher lifecycle.
The query uses a bounded FD-safe pipe and stores no raw query text in the
normalized artifact. Focused behavioral setup/writer/FD/lifecycle tests pass.
The later post-hardening setup-only run failed earlier at registry readback,
so live confirmation of successful cleanup-before-retention remains
**Unknown**. The existing cgroup-scope residual remains: descendants that
migrate before the first membership snapshot or deliberately enter another
user-systemd unit are not proven discoverable.

## F-184 - Confirmed schema-21 SetRotation constant/MXCSR evidence contract

**Confirmed:** the private pine04 experiment now has a schema-21 evidence
contract for exactly three ordered 16-byte operands resolved in the same
attested image at RVAs `0x193B300`, `0x193AF40`, and `0x193B310`. The native
probe requires each target to remain inside the audited module rdata segment,
to be readable from a non-writable `MEM_IMAGE` range, and to compare equal
across two bounded reads. Public records carry only ordered RVAs, lowercase
SHA-256 values, and normalized little-endian words; raw operand bytes are
private-mode log lines under ignored `captures/private/` only.

**Confirmed:** the same record captures owner-thread `_mm_getcsr()` before and
after the three identity/reset-restoration boundaries and all 13 identity and
corpus calls. Strict C++/Python validators require exact evidence kinds,
lowercase SHA-256 binding, reserved-bit validity, no within-call mutation, and
one stable value across the complete sequence. The independent comparator
requires exact normalized agreement across three captures, while the pine05
control validator requires all SetRotation experiment/constant/MXCSR fields
absent.

**Confirmed bounded attempts:** two fresh isolated pine04 preflights emitted
schema-21 `ready` records whose retained native logs pass normalized
validation. Both were refused during exact-prefix cleanup before
transactional publication. The second refusal has a strict owner-only marker:
`cleanup-prefix-scan`, `scan-failed`, cleanup status `1`, retention status `1`.

**Confirmed repair:** the unscoped scanner reproduces an environment-read
failure on an unrelated `/proc` entry when directed at the exact retained
prefix. The runner now enters the existing transient cgroup scope and passes
held cgroup identity to cleanup scans, so unrelated unreadable entries cannot
cause this path's scan. This is a contract-preserving static repair; no
post-repair schema-21/native result exists: the separately authorized
preflight-03 attempt stopped before native capture. **Unknown residual:** the
cgroup boundary cannot prove
discovery of a descendant that migrates before the first membership snapshot
or intentionally launches into another user-systemd unit. Held identity,
membership revalidation, pidfd checks, unit collection, and zero in-scope
survivor proof remain in force but do not claim impossible containment.

**Unknown/blocker:** no three-run agreement, pine05 absence control, or B run
exists. Constant semantic associations, external entry ownership beyond the
observed path, and whether the captured MXCSR state proves
FTZ/DAZ/rounding/exception preconditions or a safe generalized domain remain
Unknown. Therefore ADR-0048 remains refused and no arithmetic candidate,
collision provider, compile-plan, CLI, or CGID wiring was added.

**Confirmed post-repair attempt:** the one separately authorized fresh
`preflight-03` runner attempt reached dedicated Proton prefix/registry setup
and exited status 1 before plugin or Address Library staging,
Gamescope/Skyrim launch, or native capture. Its ignored capture contains only
the bounded Proton log. No schema-21 record, private constants, independent
validator acceptance, or cleanup-failure marker exists. The fresh runtime root
remains retained by the failure-evidence policy; no separate retention-status
artifact was emitted, so this attempt is not promoted as final containment
proof. Because the runner did not durably report its inner failure stage, no
narrower cause is claimed. This attempt does not provide native evidence and
no further runtime launch was made.

## F-182 - Confirmed SetRotation helper static ABI audit remains blocked

**Historical note:** this finding records the initial 2026-08-25 audit, which
inspected only normalized/schema evidence and did not yet inventory the later
in-process private code-window lines. F-183 supersedes its evidence inventory
while preserving its fail-closed promotion conclusion.

**Confirmed:** the existing bounded evidence pins the verified SetRotation
direct call at RVA `0xBE65FE`, helper RVA `0xA89B70`, and helper range
`[0xA89B70,0xA89C07)` for the pinned Skyrim AE 1.6.1170 / pine04 fixture.
Reachable-flow metadata reports one bounded helper closure without external
calls or tail jumps. The schema-18 and schema-19 through-path corpora capture
all 12 matrix lanes for six and 13 finite inputs respectively and require exact
restoration.

**Confirmed conclusion:** these observations are not a complete clean-room
ABI or operation-order model. No accepted helper entry/exit runtime capture
exists; the path-local static ownership later found in F-183 was not part of
this initial audit. Named through-path candidates remain discriminating rather
than helper-attributed; and no accepted MXCSR/FTZ/DAZ, branch, normalization,
or general-domain evidence exists. The schema-20 observer is not admitted and
its synthetic relocation coverage does not supply runtime ownership evidence.

**Unknown/blocker:** ADR-0048 promotion remains refused. No standalone helper
arithmetic, collision provider, compile-plan, or CGID wiring changed. The
smallest decisive next step was a separately reviewed fixture-first observer
with accepted entry/post samples, complete GPR/XMM/MXCSR state, zero rejection
counters, and exact restoration; the later private-window correction is
recorded in F-183. No runtime experiment was run for this audit.

## F-183 - Confirmed private SetRotation windows still do not close static promotion

**Confirmed:** the three existing ignored in-process logs
(`captures/private/20260823-set-rotation-window-helper-01/GrassOracle.log`,
`captures/private/20260823-set-rotation-abi20-postsite-window/GrassOracle.log`,
and `captures/private/20260823-motion-target-private-window2/GrassOracle.log`)
contain contiguous code-window records. The helper record's first 151 bytes
hash to
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`; the
implementation record begins at the target-window `+0x20` offset and its 139
bytes hash to
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54`.
All three available implementation records agree. This corrects the initial
audit's incomplete private-evidence inventory; no new runtime was launched.

**Confirmed:** bounded x86-64 decoding covers all 151 helper bytes (40
instructions ending at the range's return) and all 139 implementation bytes
(37 instructions ending at the return). The helper has no branch or call; the
implementation has the one direct helper call at `0xBE65FE` and its post-call
instruction begins at `0xBE6603`. On this path, the implementation passes its
workspace in `RCX` and the 16-byte source in `RDX`; the helper stores three
16-byte result columns at the workspace offsets consumed by the post-call
code. The surrounding 256-byte `SetRotation` adapter window also decodes
completely (157 instructions, four direct jumps, and four returns), consistent
with the previously pinned adapter closure. The normalized SIMD/scalar
sequence and all shuffle masks are therefore known for this captured path, but
this is not yet a generalized public ABI.

**Unknown/blocker:** the helper reads three RIP-relative 16-byte operands whose
resolved RVAs are `0x193B300`, `0x193AF40`, and `0x193B310`. None of the three
private logs contains authenticated data windows for those targets, so their
values and the exact sign/constant associations are not established. The
helper does not set MXCSR; FTZ/DAZ, rounding, exception state, and the safe
domain therefore remain Unknown. External entry ownership beyond the observed
implementation-to-helper call path is also not fully proven. ADR-0048
promotion remains refused; no arithmetic candidate or production wiring was
added.

The smallest decisive static follow-up is an authenticated read-only capture
of those three aligned 16-byte constant targets, bound to the same image
identity, plus a state/entry ownership record sufficient to establish MXCSR
preconditions. Until then the private windows support identity, instruction
coverage, and path-local ownership only, not a bit-exact standalone helper.

## F-181 - Confirmed in-memory collision logical-CGID assembly preflight

The opt-in --collision-cgid-assembly-preflight mode requires the
collision-ray placement mode and its explicit typed ray inputs. It rejects
generation, publication, replacement/resume, and output-policy flags. The
mode reuses the real geometry catalog, AssembleNgioLogicalCgid, EncodeCgid,
strict decode, measure, and byte-exact re-encode paths, but retains every
cell's encoded bytes only in memory and never creates an output directory,
private manifest, or .cgid file.

**Confirmed:** a project-authored scanned plugin and NIF geometry fixture
recomputes the ready cell's collision-aware placement, binds its counters to
the earlier ray plan, assembles one type and three patches with 125 accepted
instances, measures and encodes exactly 4,148 bytes, and reports the stable
encoded-byte SHA-256
8206ce76eab92c30fc6eb1e96fd537087b06e3323586f4c74bc309dcbacc4f0a.
Strict decode and byte-exact re-encode both pass. Repeated CLI output is
deterministic apart from elapsed timing. A known zero-type cell validates the
four-byte canonical empty encoding while explicitly retaining
native_empty_policy_established=false.

**Confirmed:** the boundary is explicit: ready output is only
project-normalized-collision-logical-cgid; native_scene_complete=false,
equivalence_established=false, publication_authorized=false, and
output_written=false remain explicit. Semantic provider non-readiness is
blocked/not-run; missing geometry, counter mismatch, codec failure, and
operational scene/resource failures are failed and return nonzero without a
terminal complete event. The bytes and SHA are project-only deterministic
diagnostic evidence, not native cache equivalence or permission to publish
collision-modified CGIDs. No runtime/game process was used.

**Confirmed repair:** assembly geometry resolution is restricted to cells whose
planned collision-ray result is `ready`. A project-owned blocked-cell fixture
with both collision and grass meshes absent completes as `blocked`/not-run,
does not emit a grass-geometry event, and does not become an operational
assembly failure.

**Unknown:** native empty-cell publication behavior and all Skyrim/NGIO/Havok
collision semantics remain unresolved.

## F-180 - Confirmed project-normalized legacy-ray placement preflight

The opt-in `--collision-ray-placement-preflight` mode requires
`--collision-scene-preflight` and three explicit typed inputs: finite bounded
ray depth, finite positive bounded ray height, and a nonzero collision-layer
mask. Duplicate, missing, malformed, nonfinite, and out-of-range values are
refused. Generation, publication, replacement/resume, cache, and private
manifest output remain incompatible.

**Confirmed:** for a ready compile-plan cell, the production path keeps the
terrain-only `CompileBaseLandCell` result as a baseline, then constructs
`NgioCollisionSceneQuery` with the same cell identity and the exact owned
normalized provider and invokes `CompileBaseLandCell` again with
`requireQuery` while the provider snapshot remains alive. The event stream
separates candidate tests from actual scene queries and reports accepted
unchanged, accepted instances, rejected, relocated, unsupported, and error
counts plus the accepted-instance delta. Non-ready scenes are blocked rather
than inferred empty; provider/query operational failures are failed outcomes
with nonzero exit and no completion event. Operational scene or reference
statuses are classified before semantic reference non-readiness, so a
resource/allocation failure cannot be downgraded to a misleading blocked
result. The summary also reports baseline accepted instances and the signed
accepted-instance delta over ready cells.

**Confirmed synthetic effect:** the project-owned scanned plugin and
in-memory NIF fixture reaches one ready cell. With explicit depth `5`, height
`7.5`, and layer mask `18446744073709551615`, the baseline has 256 accepted
instances and the normalized legacy-ray run has 256 scene queries, 125
accepted-unchanged query outcomes, 125 final accepted instances, and 131
rejected candidates (delta `-131`).
Repeated CLI output is deterministic apart from elapsed time and no CGID or
private output is created.

**Boundary:** this is only `project-normalized-legacy-ray-placement` over the
project-owned normalized provider. It is not native Skyrim, Havok, or NGIO
equivalence and does not establish texture, capsule/phantom, cliff,
neighborhood, primitive, MOPP, filter, attachment, or RNAM semantics. Both
native/equivalence fields remain false; collision-modified CGID publication
is prohibited. No runtime/game process was used.

## F-179 - Confirmed owned normalized collision provider bridge

The production `--collision-scene-preflight` path now constructs each ready
cell through a factory-only move-only snapshot. The snapshot owns the exact
bounded transformed `NifCollisionCellSceneResult` and a
`NormalizedCollisionSceneProvider` built from that scene; no independently
forgeable geometry, body table, or provider can be joined after construction.
The builder requires provider readiness, one matching identity, matching
body/triangle counts, and the configured bounded query workspace. Any provider
failure returns no snapshot and maps to an explicit invalid, resource, or
allocation preflight result. The existing counter-only API projects the same
construction path and therefore cannot silently diverge.

**Confirmed:** project-authored scanned-plugin/in-memory-NIF tests pass
`CheckScene` and a deterministic `QueryRay` hit with the expected stable body
and triangle association; repeated queries copy and compare borrowed hit
scalars before the next operation. A known empty scene returns provider-ready
no-hit evidence. CLI events expose provider readiness, scene count, and query
workspace, and repeated integration output remains deterministic apart from
elapsed time. Ready output is labeled only
`project-normalized-direct-slice-provider` and retains
`native_scene_complete=false`.

**Boundary:** this provider is project-normalized ray-only diagnostic data. It
does not establish RNAM/large-reference membership, native body attachment,
primitive/filter/neighborhood semantics, MOPP/Havok execution, collector
ordering, query equivalence, or permission to publish collision-modified
CGIDs. Those remain **Unknown**.

## F-178 - Confirmed current-schema Fixture A fail-closed checkpoint

The bounded attempt sequence comprised two actual launches and two prelaunch
failures: `live01` was an actual stale-schema launch rejected by current
validation; `live02` and `live03` failed before live runtime evidence, with
their exact causes not retained in durable artifacts; `live04` was the only
current-schema launch. It reached all gates through native admission and
bounded root rendezvous.
The accepted `admission.jsonl` is schema 3 with
`native_module_relation=main-module-selected-proton-mapped-image-attested`,
the exact selected-Proton profile identifier/digest,
`native_mapped_image_status=0x00000000`, executable size 37,157,144 bytes, the
expected eight-plugin order, and the three allowlisted Fixture A cells. This
is **Confirmed** selected-Proton mapped-image and admission evidence only.

The bounded root-trigger artifact then reported
`status=refused-empty-argument` with `empty_argument_classification=suffix-empty`.
The runner therefore created no release ACK and did not read native graph or
process-memory data. The private capture is
`captures/private/large-ref-merge-fixture-a-schema3-20260824T-live04`; its
`GrassOracle.log` SHA-256 is
`dc439a1ffa7d84abfb3b4742afda198965ca5ee0a5c9d70224747f7c11c19bbd`.
No Fixture B attempt was authorized after this A blocker, so WRLD/RNAM merge,
attachment, filtering, ordering, and generation behavior remain **Unknown**.

The first live invocation used an ignored stale schema-2/path-only
`build/GrassOracle.dll` and was rejected by the current validator. The runner
was repaired to use the pinned Windows Release schema-3 artifact by default,
authenticate its reviewed SHA-256 from a held bounded descriptor before
private setup, and treat marker checks only as compatibility diagnostics. A
source override requires an explicit reviewed lowercase SHA-256; later staged
copy/native checks remain mandatory and pathname-to-exec retains its TOCTOU
residual. The final run had no tagged unit or exact process-name survivor;
its fresh ignored runtime root remains retained under the failure-evidence
policy. The standalone compiler remains Skyrim/Wine/Proton-independent.

The reviewed plugin digest remains authoritative through every later source
recheck and direct staged-overlay hash only. The override environment is
forwarded solely for the runner's repeated host attestation; native code does
not consume it as self-module identity. The staged overlay is rechecked
against the reviewed digest immediately before each bounded Proton-use
boundary and actual gamescope launch. A replacement during source-to-overlay
staging is refused before Proton/Skyrim launch; this is a replacement-
detection property, not an atomic or immutable-copy claim. The pathname-to-
exec and concurrent-write residuals remain.

## F-177 - Confirmed collision preflight snapshot and outcome binding

`BuildCollisionScenePreflight` now accepts only an ordered list of opaque
`ScannedPluginSnapshot` references. Each successful snapshot factory owns the
plugin bytes, scanned `PluginIndex`, decoded header, and private SHA-256; its
public API exposes only const accessors. Failed scan/header decode produces no
snapshot. The preflight derives headers, resolver, and winners internally
before any collision decode, so callers cannot provide independently mutable
bytes/indexes/winners/resolver.

**Confirmed:** collision mode emits the existing ordered `asset-source` events
after mode start and before prerequisites. Semantic cell non-readiness remains
a completed diagnostic, while invalid input, resource-limit, and allocation
outcomes produce a failed summary/outcome, omit collision completion, and
return nonzero. A project-owned grouped plugin and NIF reach a ready
`project-normalized-direct-slice` through the production preflight and actual
CLI event stream; repeated runs are deterministic apart from elapsed time,
and no CGID/private output is created.

This historical 2026-08-24 finding established the counter-only direct-slice
bridge. Current F-179 supersedes/extends it with an owned normalized provider
and query-ready cell lifetime.

**Confirmed:** same-length payload mutation cannot affect an existing snapshot;
a newly created mutated snapshot has its own digest/index, and reordering
snapshot references is the only supported load-order operation. Lower-level
manual `PluginIndex` APIs remain available for their existing non-preflight
tests, but they cannot enter this production boundary.

**Boundary:** the ready slice remains `native_scene_complete=false`; blocker
masks, native membership, shape/filter semantics, neighborhood scope,
primitive/MOPP behavior, and query equivalence remain unresolved. The
snapshot digest is an input-binding identity, not a file provenance or
content-accuracy claim.

## F-176 - Confirmed compile-plan normalized collision-scene preflight bridge

`offline_compile_plan --collision-scene-preflight` now binds the actual
compile-plan jobs to one reusable collision prerequisite context built from
the same ordered plugin/load-order snapshot. The context reuses the existing
physical-reference index, explicit asset selector/catalog, collision authoring
inventory, owner-space attachment index, and transactional one-cell direct
scene builder; it does not create a second collision model or retain
transformed world-space triangles corpus-wide.

**Confirmed:** the mode requires explicit asset sources, implies base-LAND
planning, rejects CGID generation and publication-only flags, and writes no
cache or private manifest. Per-cell and summary NDJSON carry deterministic
status, error, reference status, counters, unresolved physical blocker mask,
triangle/body/retained-byte counts, and `native_scene_complete=false`. Ready
cells are labeled only `project-normalized-direct-slice`; unavailable,
unsupported, resource, and allocation cells cannot appear ready.

**Boundary:** this is an offline preflight checkpoint. It does not clear
large-reference/RNAM membership, missing shapes, primitive conversion,
serialized filter interpretation, neighborhood scope, MOPP execution, or
query equivalence, and it cannot publish collision-modified CGIDs. Native
scene completeness and accurate collision-filtered generation remain
**Unknown**. No Skyrim, game, private asset, or runtime input was used.

## F-175 - Confirmed static selected-Proton schema-3 mapped-image contract

The developer-only large-reference path now has a schema-3 contract for
admission, refusal, rendezvous, release ACK, root-trigger, runner extraction,
and census. Success carries
`main-module-selected-proton-mapped-image-attested`, the exact selected-Proton
profile identifier/digest, and `native_mapped_image_status=0x00000000`.
Native source checks `MEM_IMAGE`, mapped-filename path evidence, and the exact
zero status from dynamically resolved `NtAreMappedFilesTheSame` against a
read-only `SEC_IMAGE` view made from the held current-file handle. Any missing,
different, or cleanup-failing condition refuses. After the mapped comparison,
the same held handle is completely rehashed and its identity, final path, and
expected size are rechecked before success. `FILE_SHARE_WRITE` remains for
selected-Proton compatibility, so this is not an atomic concurrent-write
claim.

**Confirmed:** the host gate independently canonicalizes, rejects symlinks,
hashes bounded held descriptors, rechecks device/inode/mode/size and pathname
identity, and retains those descriptors through the wrapped Proton exec. The
wrapper re-attests immediately before every Proton use; the final path-based
exec retains a documented residual TOCTOU window and is not immutable loaded-
runtime provenance. An environment token alone is not runtime proof. Static
validators reject schema 1/2, duplicates, wrong profile/status/relation, and
false success, while retaining `linux-image-provenance-not-established` and
`windows_linux_pid_equivalence=not-established`.

**Confirmed boundary at the static checkpoint:** this section predates the
separately authorized live checkpoint in F-178. The existing synthetic
selected-Proton artifact predates this contract hardening; its exact mapping
observations and hashes remain bounded evidence without a retroactive
containment claim. F-178 reached admission but refused before release/ACK, so
no merge conclusion follows. See [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md)
and [the experiment](experiments/large-reference-selected-proton-mapped-image-schema3.md).

## F-174 - Confirmed selected-Proton mapped-image identity diagnostic

The project-owned synthetic PE experiment is **Confirmed** for the exact
selected Proton 10.0 inputs recorded in `docs/build-report.md`. After the A
child retained an original-file `SEC_IMAGE` view, the host replaced the same
pathname with byte-distinct B and the child recorded current-file/hash/marker,
`MEM_IMAGE`, mapped-filename path evidence, and dynamically resolved
`NtAreMappedFilesTheSame` statuses. The positive module/A control returned
`0x00000000`; module/B and A/B returned `0xc00000d4`, both classified
`different`.

This is a diagnostic-only Wine/Proton capability result. It is not native
Windows portability, a documented Win32/PSAPI loaded-image identity relation,
full file-content equality, Windows file-object identity, Linux executable
provenance, Windows/Linux PID equivalence, or a native/product relation. It
does not replace the current schema-3 contract in F-175.
The private validator rejects duplicate keys, raw paths, wrong hashes/markers,
wrong controls/statuses, namespace replacement, malformed output, and
boolean-as-integer values. The next integration milestone, if desired, must
remain separately Proton-scoped and must not alter the standalone compiler.

**Post-run hardening boundary:** the strict primary/sidecar validator,
observation-size cross-binding, no-global-argv runner policy, canonical outer
input rejection, transactional image cleanup, and truthful deletion ordering
were repaired after the run. The recorded artifact predates those repairs;
its exact mapping observations and hashes remain bounded evidence, but the
repairs do not justify a retroactive claim about final-run containment.

## F-173 - Confirmed historical schema-2 native main-module path attestation

**Historical/superseded:** the schema-2 native large-reference prerequisite
attested the current file at the
path reported for the process main module by exact held-file path, positive
size, and streamed SHA-256 against runner expectations. The runner's expected
staged Windows path and decimal size are process-environment-only inputs
derived from path/stat/hash rechecks of the overlay; no raw path is emitted in
current records.

That historical path/current-file relation did not bind the already loaded
image's backing object or content if the reported pathname was replaced after
process load. That relationship was **Unknown** under schema 2. Current
schema-3 records use the separate selected-Proton mapped-image capability in
[F-175](#f-175---confirmed-static-selected-proton-schema-3-mapped-image-contract)
and [ADR-0065](decisions/0065-selected-proton-mapped-image-schema3-contract.md).

**Historical/superseded:** the earlier schema-2 admission/rendezvous/ACK
wording required the reported-path relation. Current records use schema 3 and
the selected-Proton mapped-image relation described in F-175. Native failure is an explicit refusal and cannot create a root hold,
release, or ACK. Schema-1 private records remain historical and are rejected
by current validators. Root-trigger identity now carries the same native
relation and size through held rendezvous extraction.

**Confirmed historical boundary:** that former relation established only
equality to the runner's expected path/size/hash bytes through the native file
handle opened from the reported path. It did not establish loaded-image
backing identity, Linux inode/file-map provenance, or Windows/Linux PID
equivalence; the artifact retains
`executable_provenance=linux-image-provenance-not-established`.

**Unknown:** native portability, full content equality, Linux image
provenance, and any live Skyrim process mapping relationship remain
unobserved. Static tests do not authorize a live A/B run.

## F-172 - Confirmed synthetic root-trigger identity binding

The strict empty-argument parser remains unchanged and fail-closed. Synthetic
held-cgroup fixtures now produce a separate schema-2
`RootTriggerIdentity.json` only for the member whose stable readable maps
contain the complete `0x90` root range. The record binds the canonical member
ordinal/PID/starttime/UID to the exact cgroup snapshot and event hashes after
two byte-identical maps reads and full member/cgroup revalidation.

**Confirmed:** the artifact and sidecar are descriptor-attested, private,
exclusive, and validator-rejected on wrong/duplicate trigger identity, map or
identity races, malformed metadata, namespace replacement, partial writes,
missing or overclaimed native relation, or overclaimed Linux provenance. It records only
bounded structural/enumerated facts; no raw argv, environment, paths, memory,
or module hash is present. The runner requires both shape and trigger
validators before returning its existing status 3 and still prohibits release
and ACK. The root-trigger validator itself independently validates and
cross-binds both primary artifacts and both sidecars, including final
namespace identity. The `expected-fields` environment enum covers only allowlisted
nonce/case/worldspace/hash/release values and is not a full-environment claim.

**Inference:** this identifies the root-trigger member under synthetic proc
fixtures and carries the separately attested native relation, but remains
Linux correlation rather than Linux executable provenance. No live Fixture A/B
run is justified by this static slice; native ownership, Windows/Linux PID
equivalence, and staged-image mapping remain **Unknown**.

## F-171 - Confirmed one live structural Fixture A refusal artifact

Exactly one post-static direct-child Fixture A run reached the new diagnostic
path. The unchanged admission and held root event validated, then the census
refused the existing empty-argument shape. The private
`RootCmdlineShapeRefusal.json` is schema 1, mode `0600`, 9,848 bytes, and
SHA-256 `9e8bc76a0fee6e296c1c56c1f9aba1b4d5335bc4123ef0e8faba03ff61a4ee9b`.
It binds Fixture A/worldspace `05000800`, cgroup device/inode `30/168790`, and
18 canonical members. Eleven member ordinals (5, 7-16) have sorted bounded
empty-index sets, each a contiguous suffix; seven do not. All argv0 relations
are `other`, with none `exact-staged-path`.

**Confirmed:** no root census acceptance, nonce release, ACK, graph read, or
Fixture B run occurred. The transient unit and held cgroup disappeared and no
matching process survived. The runtime root was retained under the existing
failure-diagnostic policy. The artifact remains private and non-promoting.

**Inference:** this one run shows the structural refusal can be safely
identified under the live cgroup, but does not explain launcher provenance or
authorize parser relaxation. Native root ownership, merge behavior, and graph
applicability remain **Unknown**.

## F-170 - Confirmed diagnostic-only cmdline-shape refusal boundary

The strict Linux census parser continues to refuse an empty `/proc/<pid>/cmdline`
element. A separate descriptor-attested `RootCmdlineShapeRefusal.json` is now
written only when that exact parser refusal is reached. The schema is bound to
the current rendezvous nonce, case/worldspace, executable/address-library/
target-input hashes, held cgroup device/inode, and complete canonical member
inventory. Per-member data is restricted to ordinal, private PID/starttime/UID,
bounded total cmdline byte length, argument count, sorted empty indices, and
`exact-staged-path`/`other`/`unavailable` argv0 relation.

**Confirmed:** synthetic tests cover empty index 0/interior/trailing, no-empty
members, host/Windows staged argv0 relation, unavailable/other relation,
malformed/oversized/not-NUL/invalid-UTF-8 input, deadline and identity races,
membership/UID/starttime changes, exclusive/symlink/mode output failures,
duplicate/forbidden schema fields, no raw argv/path/hash/environment
serialization, external validator namespace binding, retained partial-write and
replacement residue, and release/ACK absence. Artifact creation failure remains
a hard refusal. Incomplete artifact/sidecar residue is never promoted, and the
writer performs no non-atomic rollback unlink. Runner validation reports only
bounded `stage=cmdline-shape` and `reason=empty-argument`; it never creates
nonce release or ACK files.

**Inference:** the artifact can explain which held-cgroup member positions
caused the current refusal, but it cannot establish executable provenance,
native root ownership, merge behavior, or acceptance. The artifact is private,
ignored, diagnostic-only, and non-promoting. The one controlled Fixture A live
diagnostic is recorded in F-171; Fixture B remains **Unknown** and prohibited.

## F-169 - Confirmed bounded dedicated-prefix bootstrap; Fixture A remains gated

**Status:** The diagnostic boundary, fail-closed refusal wiring, and one live
successful final-repair harmless bootstrap are **Confirmed**. Fixture A root
ownership remains **Unknown**.

The prior large-reference runner suppressed tagged-helper output and exposed
neither its exact exit status nor its identity/timeout result. The latest
retained root nevertheless proves that Proton had created a complete fresh
prefix before the pre-registry failure. The new lifecycle path holds runtime
and capture directory descriptors, creates exclusive output files under the
fresh runtime, caps both streams in a separate pipe wrapper, and writes one
exclusive 0600 `PrefixInitialization.json` containing only bounded output and
allowlisted status fields. The runner refuses nonzero exit, timeout, identity
failure, oversized output, malformed/missing artifact, and artifact-preserve
failure; exact-prefix cleanup and no-survivor proof remain authoritative.

The first controlled harmless probe caught an implementation defect in the
instrumentation itself: `ulimit -f 16` was inherited by Proton and caused
`OSError: [Errno 27] File too large` while copying the prefix. It was removed
and replaced with bounded output pipes. Two corrected probes created full
prefixes and recorded Proton status `0`, but rejected the tracked helper's
identity before the final `exec`-replacement repair could be exercised live.
All three transient units were collected and no Wine process survived. No
runner-installed Skyrim installed-path / `reg.exe` registry stage, Skyrim,
Gamescope, SKSE, modlist, or Fixture B operation was performed. “No registry
setup” here is limited to that runner stage; Proton prefix initialization did
create normal Wine hives (`system.reg`, `user.reg`, and `userdef.reg`).

**Confirmed live result:** Exactly one fresh probe was run after the final
`exec` repair under unit
`ogc-large-ref-merge-20260824T221053Z-1708499-20247.service`. Its private
capture/runtime leaves are
`captures/private/prefix-initialization-probe-20260824T221053Z-1708516` and
`runtime/private/prefix-initialization-probe-20260824T221053Z-1708516`.
The current writer accepted the mode-`0600` 847-byte artifact with SHA-256
`1aca46ef6310385744e54388ab7c5a7793eaefc9abe55af02a1ce7245ebd4116` and
`outcome=success`, `helper_status=0`, `timed_out=false`,
`identity=verified`. The fresh prefix stayed below its authenticated runtime
root and contained normal Wine hives. The unit ended
`not-found/inactive/dead`, its cgroup was absent, and no matching process
survived. This proves the harmless developer probe only; it does not promote
the runner-installed registry stage, Skyrim, or a production dependency.

**Historical/superseded pre-artifact checkpoint:** The one gated Fixture A run
then reached a strictly validated admission and root event but exited 1 because
the bounded census refused `proc cmdline contains an empty argument`. No root
census acceptance, native release ACK, or Fixture B run exists. Its earlier
“smallest next step” was a bounded static/synthetic diagnosis of that parser /
runtime shape; that diagnosis and one completed structural Fixture A run are
now recorded in F-170/F-171. No blind live retry is authorized.

**Confirmed static diagnosis:** A synthetic `<staged-path>\0\0` proc command
line reproduces the same fail-closed parser refusal. Whether that empty
argument is an expected runtime launcher shape or an unexpected input remains
**Unknown**; no acceptance weakening or live retry follows from this test.

Evidence: `scripts/observer-process-lifecycle.sh:766-958`,
`scripts/run-oracle-large-ref-merge-isolated.sh:208-219,362-388`,
`tools/run_bounded_helper.py:1-144`,
`tools/write_large_ref_prefix_initialization.py:1-348`, and
`tests/test_prefix_initialization_diagnostic.py:1-463`. The offline compiler
and CLI retain no Wine/Proton/Skyrim dependency.

## F-168 - Confirmed bounded large-reference root identity boundary

**Status:** The nonce/event contract and synthetic Linux identity census are
**Confirmed**; live Fixture A/B process ownership remains **Unknown**.

The unchanged schema-1 `large-ref-merge-admission` event still blocks with
`map-stability-unproven`. Only after its complete `0x90` readability check may
the fixture path emit schema-1 `large-ref-root-rendezvous`, carrying a
cryptographically random operation nonce, fixed-width root address,
`VirtualQuery` region facts, Windows PID, and exact fixture/hash identity.
The event explicitly labels Linux PID binding as `not-established` and has no
map content, ready state, generation, freeze, or memory-read result.

The Linux census is descriptor-attested and bounded. It inventories every
unique PID in the held cgroup, rechecks cgroup identity/membership, UID,
starttime, and proc maps, and accepts exactly one process with a readable map
containing the root plus nonce-correlated launch metadata from `cmdline`,
`comm`, `cwd`, and nonce/mode/case/worldspace/hash/release environment. These
fields are self-reported correlation under the trusted cgroup, not immutable
executable authentication. The staged image hash/device/inode is retained
separately. Controlled Wine runs showed no staged image mapping in
`/proc/<pid>/maps`, so artifacts say `staged_image_mapping=not-observed` and
`executable_provenance=not-established`; this is not silently approximated.
It refuses zero/multiple candidates, malformed/oversized/racing inputs,
foreign UID, PID reuse, replacement/symlink/path ambiguity, duplicate or
forbidden events, and nonce/root/hash mismatches. Private artifacts are
exclusive mode `0600` below mode `0700` roots and contain normalized identity,
not game bytes.

The native hold has a separate strict `large-ref-root-release-ack` event. The
runner establishes one monotonic deadline before hashing/census, checks it
around bounded reads and artifact/release writes, and accepts success only
after one nonce/root/case/hash-bound acknowledgement with
`bounded_hold_release_accepted=true`. A late or missing ACK is refusal.

Evidence: `tools/large_ref_root_census.py`,
`tests/test_large_ref_root_census.py`, and
`src/LargeReferenceRuntimeCapture.cpp`; the runner integration is in
`scripts/run-oracle-large-ref-merge-isolated.sh`. The dedicated census is
oracle-validation infrastructure only; offline core and production CLI paths
remain cross-platform and free of Wine/Proton/Skyrim requirements.

**Historical/superseded bounded live failure:** After the one successful harmless prefix
gate, exactly one controlled Fixture A run used capture
`captures/private/evidence-controlled-a-20260824T221053Z` and runtime root
`runtime/private/large-ref-merge-20260824T221457Z-1710500` under unit
`ogc-large-ref-merge-20260824T221457Z-1710492-5010.service`. The current
admission validator accepted the blocked `map-stability-unproven` event and
the current census validator accepted the exclusive held root event, but the
bounded census refused `proc cmdline contains an empty argument`. Therefore no
`RootRendezvous.json`, `RootReleaseAck.json`, or nonce-bound release exists;
the unit ended `not-found/inactive/dead`, its cgroup was absent, and the
matching process inventory was empty. Fixture A is not accepted and Fixture B
was not started. No live retry was authorized without a new bounded diagnosis;
the later completed structural refusal diagnostic is recorded in F-170/F-171.

**Confirmed:** early controlled A attempts exposed a malformed native event
serialization defect, which was fixed and rebuilt; subsequent attempts
reached the held event but encountered Wine helper proc churn, valid deleted
map paths, no exact staged-image map, and final prefix registry/cleanup
failures. The one post-repair `evidence-a-root-rendezvous-20260824` run
exited before registry/Skyrim logs; its systemd unit then waited only on
`winedevice.exe` until bounded SIGABRT/SIGKILL collection. No census artifact
was accepted, no Fixture B run was started, and no live ownership evidence is
claimed. The later lead-controlled A attempt
`captures/private/evidence-a-root-rendezvous-20260824-lead1` exited before
registry/Skyrim/capture artifacts; runtime root
`runtime/private/large-ref-merge-20260824T204623Z-1623326` and unit
`ogc-large-ref-merge-20260824T204623Z-1623318-31414.service` ended after one
bounded SIGABRT/SIGKILL `winedevice.exe` collection, with an absent/empty final
unit and no survivor. With final12 and the earlier post-repair A attempt, this
is the third consecutive post-repair setup/lifecycle failure. Retries are
stopped and B remains gated.

**Unknown:** whether the nonce-correlated launch metadata remains stable long
 enough for a future accepted run, whether the root remains allocator-live/coherent, whether
any Linux PID can be equated to the Windows PID, and whether a future
synchronized graph operation could safely use this identity. No process memory
was read and no live map was traversed.

## F-167 - Confirmed dynamic graph discovery and raw replay boundary

**Status:** Dynamic discovery, bounded replay, semantic-validator feed, and
same-UID freeze/recovery are **Confirmed** for the project-owned synthetic
fixture. Live Skyrim/Wine graph capture and engine semantics remain
**Unknown**.

Schema-2 rendezvous now contains no child section manifest. Under one proven
freeze, `tools/rnam_graph_snapshot.py` reads root `0x90`, derives and validates
all three pinned `BSTHashMap` headers and their common sentinel, reads exact
entry arrays, validates physical occupancy/chains, then reads each array's
four-byte count and exact payload. Read budgets include prefixes and payloads;
pointer ranges are canonical, aligned, bounded, unique, and non-overlapping.

The exact discovered bytes are retained in exclusive private no-follow
`graph-snapshot.bin`. Result/artifact records bind its device/inode/size/hash
and each remote/local section descriptor. Acceptance reopens/re-stats/
re-hashes raw bytes, verifies descriptor offsets/hashes/ranges, re-decodes the
image, and reruns `summarize_large_ref_runtime_capture.py`; tampered,
truncated, appended, replaced, or symlink raw/control files refuse. Physical
iterator order remains separate from sorted semantic content; order-A/B have
different raw iteration digests and equal content-only canonical digest.

The graph harness rejects an existing regular, symlink, or replacement-shaped
`graph-harness.json` before invoking `systemd_run`. After cleanup it publishes
that report exactly once, then reopens/re-stats/re-hashes it and validates the
operation nonce/identity, nested result/recovery/accepted payload, exact final
unit states, and cleanup errors. Direct tests invoke the production graph
recovery entry point for authenticated success, already-thawed, refusal,
mutation, and post-thaw failure paths. Fresh final17 roots supersede final12,
final13, final14, final15, and final16; focused coverage is 41/41 and full discovery is 260 collected
(259 passed, one opt-in skip).

The CommonLib layout evidence is pinned to commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`.
Padding-zero and exact array framing are synthetic assumptions that fail
closed. Schema-1 recovery remains isolated and unchanged; no production C++
map gate or `map-stability-unproven` admission changed.

## F-166 - Confirmed synthetic BGSLargeRefData multi-range graph snapshot

> Superseded by F-167's dynamic discovery/raw replay evidence; retained for
> historical checkpoint context.

**Status:** Synthetic layout, bounded decoder, semantic-validator feed, and
same-UID freeze/recovery harness are **Confirmed**; live Skyrim/Wine graph
capture and engine semantics remain **Inference/Unknown**.

`tools/rnam_graph_snapshot.py` implements a separate schema-2 diagnostic
transport. Its project-owned fixture allocates a non-contiguous root, sentinel,
three chained entry arrays, and six count-prefixed FormID arrays. The pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` establishes
the relevant declarations at `include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`: `CellID` bytes, root/map
sizes and offsets, entry occupancy (`next != nullptr`), physical iterator
order, CRC home bucket, allocator entry pointer, and sentinel bytes.

One authenticated freezer window reads all sections with 64-KiB primitive
chunks and bounded aggregate/map/entry/FormID/JSON budgets. Identity,
membership, and frozen-state checks run before and between section reads and
immediately before thaw. `graph-artifact.json`, `graph-semantic.jsonl`, and
`graph-accepted.json` are exclusive, no-follow, private records binding the
operation nonce/PID/starttime/UID/cgroup, root, each remote section/local
offset/size/hash, aggregate hash, semantic hashes, and thaw/recovery receipt.
The artifact also records a content-only canonical hash, so order-A/B fixtures
have equivalent canonical content and distinct raw iteration; the validator's
canonical view retains iteration markers as provenance, and the existing
`summarize_large_ref_runtime_capture.py` validator accepts both.

Malformed capacities, free/good/occupied mismatch, pointer null/overflow/
misalignment/noncanonical/alias/overlap, bad sentinel/next pointers, chains,
cycles, array truncation/oversize, unreadable sections, and aggregate limits
refuse before acceptance. This does not prove native map allocation contents,
merge/filter/winner policy, attachment timing, collision membership, CGID,
generation, or production readiness. `src/LargeReferenceRuntimeCapture.cpp`
and `largeReferenceMergeUnknown` remain unchanged.

## F-165 - Confirmed kernel-freeze immutable snapshot transport fixture

**Status:** A project-owned dummy process, exact transient target unit, and
sibling transient reader provide **Confirmed** harmless transport evidence.
`tools/rnam_freeze_snapshot.py:1-1190` allocates a fixed 49-byte sentinel and
publishes only nonce/PID/starttime/executable+fixture identity, address,
length, and hash through a descriptor-attested private rendezvous. The helper
authenticates the allowlisted unit, exact user-systemd cgroup path/device/inode,
membership, UID, PID/starttime, executable/script, and bounded range before
`process_vm_readv`; freezer evidence is `cgroup.freeze=1` plus
`cgroup.events frozen=1`, not command completion alone.

The decisive fresh success root
`captures/private/rnam-freeze-final4-success-65U6Dh` froze target unit
`ogc-rnam-freeze-target-20260824T165625Z-419738.service`, PID
`1419744`/starttime `17183999`, cgroup device/inode `30/97978`, read 49 bytes
with SHA-256
`3aace4064cae4f8bda38dbc6682b83c8fc3568f7072aec4ac88d0e50ca60ae4d`, and
attested snapshot device/inode/size `54/49946360/49` before thaw/resume.
The fresh declared-failure root
`captures/private/rnam-freeze-final4-declared-failure-TipTPI` proves helper
`finally` thaw. The fresh forced-kill root
`captures/private/rnam-freeze-final4-forced-kill-rRhF5R` proves actual
manager-owned `ExecStopPost` recovery after reader SIGKILL, including recovery
device/inode `54/49946378`, retained lease device/inode `54/49946377`, and thaw
`0/0/1`. The fresh
pre-frozen root `captures/private/rnam-freeze-final4-pre-frozen-cHNY17`
proves helper refusal without a lease and preserves the freeze until
harness-owned cleanup. Each final scenario reports both exact units
`not-found/inactive/dead` with empty membership; no fixture process survived.

The implementation uses no `systemctl freeze/thaw`: the lease is fsynced before
the first descriptor-relative freezer write, and recovery reopens and
reattests the exact cgroup object. Focused tests cover malformed/duplicate/
trailing protocols, work/control symlink and existing-name boundaries,
replacement-preserving output errors, identity/range/PID/UID/executable
failures, unreadable/partial reads, strict snapshot/recovery acceptance, and
cleanup stop/query/timeout/survivor failures. Focused validation is 22/22;
full discovery is 241 collected (240 passed, one opt-in skip). Earlier `final2`, `final-*`, and
`rnam-freeze-repaired-*` roots and relative-path setup attempts are superseded
historical/debug evidence, not proof of this final correction. Armed scenarios
retain the fsynced lease and bind the exclusive `recovery.json` tombstone to
its device/inode/size/hash; no pathname unlink is part of the claim.

This does **not** establish Skyrim, Proton/Wine, `BGSLargeRefData`, RNAM
decoding, live map stability, or any game-memory address. Those remain
**Inference/Unknown** and the production map gate/event is unchanged.

## F-164 - Confirmed base-master-aware Fixture A/B runtime admission

**Status:** One approved A run and, only after exact A success, one approved B
run both **Confirmed** the repaired runtime contract. Each returned exit 0 and
exactly one validator-accepted schema-1 admission with
`status=blocked`/`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, zero light plugins accepted by
the native gate, and no map/ready/forbidden event.

Fixture A's retained capture is
`captures/private/large-ref-admission-fixture-a-20260824T-base8-retain01`.
It observed the exact order `Skyrim.esm`, `Update.esm`, `Dawnguard.esm`,
`HearthFires.esm`, `Dragonborn.esm`, `MergeMaster.esm`, `MergeSiblingA.esp`,
`MergeSiblingB.esp`, WRLD `05000800`, and cells `06000A08` at (5,0),
`07000A09` at (7,0), `07000A0A` at (8,0). Fixture B's retained capture is
`captures/private/large-ref-admission-fixture-b-20260824T-base8-retain01`.
It observed the same base followed by `MergeSiblingB.esp`,
`MergeSiblingA.esp`, with cells `07000A08` at (5,0), `06000A09` at (7,0), and
`06000A0A` at (8,0). Every cell event carries WRLD `05000800`.

Both events were produced by the reviewed implementation/runtime package at
commit `5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`).

Cleanup and retained-root finalization are **Confirmed** for both runs. The
exact unit/root timings and device/inode identities are recorded in the
research log and build report. Live RNAM/map traversal, synchronized map
snapshot, merge/attachment, collision, CGID generation, grass generation,
accuracy, and compiler throughput remain Unknown/unproven. A blocked admission
is not grass generation.

## F-163 - Fixture A/B case-bound manifest and WRLD gates

**Status:** The runner's exact A/B manifest attestation and native case-to-WRLD
binding are **Confirmed** by source inspection and synthetic regressions. A
request can consume only its matching `case_id`, eight-entry runtime order,
runtime index map, WRLD derivation, sibling flag, and plugin entries. Native
installation and `RunCapture` reject stock/fixture crossed WRLD pairs before
listener registration or admission-plan construction. These checks attest
inputs and fail closed; they do not promote the repaired runtime order or IDs
to live evidence.

The native checks themselves do not establish runtime behavior; the exact
runtime order, WRLD, and derived A/B CELL IDs are now Confirmed by F-164.

## F-162 - Base-master-aware Fixture A/B contract (pre-live checkpoint)

**Status:** This section records the pre-live state. The prior failed-A
refusal is **Confirmed**: the old fixture plan expected five full plugins while
the isolated runtime reported eight and failed closed before admission. Before
the approved runs, the repaired contract was **Inference/Hypothesis**: it
retained the canonical five masters and added `MergeMaster.esm`, then the A/B
sibling order, for eight full plugins and zero lights with expected WRLD
`05000800`. F-164 now records the Confirmed live contract.

Expected A cells are `06000A08` at (5,0), `07000A09` at (7,0), and
`07000A0A` at (8,0). Expected B cells are `07000A08` at (5,0), `06000A09`
at (7,0), and `06000A0A` at (8,0). These IDs were derived from inferred
runtime sibling indices 6/7 and 7/6 in the pre-live checkpoint; F-164 now
confirms them in the bounded admission events, without promoting map/RNAM
semantics.

The generator manifest, production parser, runtime plan, validators, runner
allowlist, and pre-launch Plugins.txt readback agree. The reviewed
implementation is pinned to commit
`5a8a235c066af92592af7abc07d4bbd3283055d7` (`Make fixture admission
base-master aware`). Source/test locations in that commit are:
`src/LargeReferenceRuntimeCapture.cpp:18-22,211-220,250-287,686-724,800-824`,
`tools/generate_large_ref_fixture.py:375-394`,
`tools/validate_large_ref_admission.py:109-220`,
`tools/validate_large_ref_refusal.py:65-196`,
`scripts/run-oracle-large-ref-merge-isolated.sh:274-331,382-428`, and
`offline/tests/LargeReferenceFixtureParserTests.cpp:270-315`. The earlier
`0d9da086052aa9d944b88e9acbb4afefc9b3e6f0` revision is historical baseline
context only and does not contain the reviewed implementation. The live
evidence is recorded in F-164; map/RNAM, attachment, collision, and
generation remain Unknown.

## F-161 - Fixture A load-order refusal

**Status:** One separately approved Fixture A command is **Confirmed** to
fail closed before admission with exactly one validator-accepted structured
refusal. The command was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-fixture-a-20260824T-retain01 a
```

It exited 3 after 16.353 seconds wall time (13.144 seconds CPU, 1.4 GiB peak).
The refusal record reported
`case_id=fixture-order-a`, WRLD `02000800`, reason
`full-plugin-count-mismatch`, expected full-plugin count 5, observed count 8.
No admission, map, ready, or forbidden event was accepted. The private
capture is preserved at
`captures/private/large-ref-admission-fixture-a-20260824T-retain01`.

The exact unit
`ogc-large-ref-merge-20260824T141648Z-1319643-4624.service` is collected
(`not-found/inactive/dead`, `Result=success`, empty `ControlGroup`). The
retained runtime root
`runtime/private/large-ref-merge-20260824T141648Z-1319652` remains intact
with read-only identity device 54/inode 49929013, and no project-owned
Skyrim/SKSE/Wine/wineserver process survived. This confirms only a fixture
load-order/plugin-count refusal; it does not establish fixture CELL identity,
RNAM/map stability, merge/attachment, collision, or generation semantics. At
this historical pre-live checkpoint, Fixture B was not run and the smallest
next step was a separately reviewed fixture overlay/load-order diagnosis
explaining the eight full plugins. F-164 records the later approved A/B
admissions that supersede that pending boundary for bounded admission
identity; map/RNAM semantics remain unproven.

## F-160 - Confirmed stock admission and retained cleanup

**Status:** One separately approved stock-solitude run is **Confirmed** to
reach and validate the admission-only event, then complete exact cleanup and
retained-root finalization with exit status 0. The command was:

```text
bash scripts/run-oracle-large-ref-merge-isolated.sh \
  captures/private/large-ref-admission-stock-20260824T-retain01 stock
```

It returned exit 0 in 16.133 seconds; the transient unit
`ogc-large-ref-merge-20260824T140507Z-1309452-24374.service` reported 16.264
seconds wall time, 13.119 seconds CPU, and 1.4 GiB peak memory. The capture
contains exactly one validator-accepted schema-1
`large-ref-merge-admission` record with `status=blocked`,
`reason=map-stability-unproven`, runtime `1.6.1170.0`, phase
`kDataLoaded-read-only-before-cell-attachment`, case `stock-solitude`, WRLD
`00037EDF`, and the confirmed five-plugin order at indices 0–4. No forbidden
map/ready event was accepted.

The runtime root
`runtime/private/large-ref-merge-20260824T140507Z-1309461` was intentionally
retained; read-only device/inode identity matched device 54/inode 49924587.
The unit was `not-found/inactive/dead` with `Result=success` and an empty
`ControlGroup`; no scoped, Skyrim, SKSE, Wine, or wineserver process survived.
This confirms admission, exact cleanup, and retained-root transport only. The
blocked event and its empty `cells[]` do not prove RNAM/map contents, merge or
attachment semantics, grass generation, or compiler throughput. Fixture A/B
remains the next separately gated base-master-aware map-integration/validation
milestone and was not run.

## F-159 - Descriptor-bound runtime-root retention repair

**Status:** The one historical removal failure and the safe repair boundary are
**Confirmed** at the stated evidence level. The authorized dummy attempt under
`ogc-large-ref-merge-20260824T123420Z-1234002-2470.service` returned status 1
after approximately 2.45 seconds with
`root-removal-command/remove-command-failed`; the unit was collected and no
matching process remained. The exact suppressed command failure is **Unknown**;
the root remains `/tmp/ogc-scope-probe-tjuc6zoq` and no retry occurred at that
historical checkpoint.

Automatic runtime-root deletion is removed. The lifecycle's
`observer_finalize_runtime_root_retained` boundary requires cleanup success,
scope safety, a fresh exact zero-process scan, and agreement between the real
root and held runtime FD/device/inode identity. It reports the canonical
retained path and performs no filesystem mutation. This eliminates both the
same-filesystem bind-mount traversal concern and the unprovable same-UID
replacement race at final name deletion by design. Parent-owned garbage
collection is a separate unsupported boundary. Missing Homebrew `cmake`
remains only a bounded **Inference** about the historical failure, not a
retroactive **Confirmed** cause.

Focused synthetic coverage is at
`tests/test_observer_cleanup_evidence.py:1-287`; current results are 13/13,
with combined focused 106 tests (105 passed, one opt-in skip) and full Python
216 tests (215 passed, one opt-in skip). No additional runtime or probe was
performed during this implementation phase; the later approved host result
is recorded below. No package build was needed. During diagnosis I
accidentally removed and recreated only the empty `dummy-runtime` subtree
inside the preserved evidence root while testing removal semantics; the
parent/evidence files and all other preserved roots were left untouched, but
that root is no longer pristine filesystem-state evidence.

One later approved harmless retained-root probe is **Confirmed** at the
transport boundary: it passed first try with the exact parent-authenticated
unit, complete diagnostic/marker, collected service state, empty cgroup, and
no surviving scoped process. The retained root
`/tmp/ogc-scope-probe-iuzfg5yc` was intentionally not removed. This does not
establish Proton, Skyrim, stock-plugin, or map semantics.

The test-only normal-success boundary is now **Confirmed** synthetically:
the parent holds a no-follow dummy-runtime descriptor, proves exact transient
unit collection and empty cgroup state, then re-attests retained-root type,
device/inode, and sentinel content before accepting status 0. Replacement,
symlink, alias, malformed-unit, active-unit, and query-error cases fail
closed. No additional probe was run for this synthetic boundary; the later
approved host result is recorded above.

The transient unit identity boundary is also **Confirmed** synthetically: the
parent generates the allowlisted name before launch, embeds it in both outer
and inner commands, requires exclusive publication to match, and queries only
that expected name. Wrong-but-valid publication and marker identities fail
closed; timeout cleanup cannot be redirected by the publication file.

## F-158 - Bounded capture-helper refusal protocol

**Status:** The protocol boundary is **Confirmed** by focused synthetic tests.
One controlled dummy run returned status 1 after approximately 2.189 seconds
under unit `ogc-large-ref-merge-20260824T115250Z-1192414-4718.service`, with
closed stage `cleanup-prefix-scan/scan-failed` and authenticated detail
`status=2`, `descriptor-bound scanner capture failed`. The unit was collected,
no matching process remained, and `/tmp/ogc-scope-probe-ft927p9y` remains
preserved. An anonymous-open capability check confirmed `O_TMPFILE` regular
`nlink=0` support on the earlier preserved filesystem; the exact helper
failure remains **Unknown**. No additional helper-diagnostic probe was run
for this historical boundary.

The helper now emits one bounded ASCII/backslash-escaped hex refusal record
for caught `CaptureError`/`OSError`/`ValueError` failures. Lifecycle parsing
reads exactly one newline-terminated record from a direct-child coprocess,
performs a second EOF check, and requires canonical nonzero decimal size,
matching byte count, fixed cap, even lowercase hex, and allowed ASCII bytes
before decoding; malformed, extra-record, NUL, or non-ASCII records remain
generic refusal. Focused coverage is at
`tests/test_observer_cgroup_scope.py:1034-1305`, with producer implementation
at `tools/capture_observer_prefix_scan.py:1-476` and lifecycle parsing at
`scripts/observer-process-lifecycle.sh:201-512`. This does not change scanner
success output or promote runtime map behavior.
Post-repair non-runtime validation collected 68 cgroup/scanner tests (67
passed, one opt-in skip), 110 combined focused tests (109 passed, one opt-in
skip), and 208 full Python tests (207 passed, one opt-in skip).

## F-157 - Scoped capture-helper identity boundary

**Status:** The helper-trust admission and its fail-closed behavior are
**Confirmed** by synthetic tests. One controlled dummy run returned status 1
after approximately 2.210 seconds under unit
`ogc-large-ref-merge-20260824T112433Z-1169017-28712.service`, with closed
stage `runner-cleanup/cleanup-prefix-scan/scan-failed` and authenticated
detail `status=3`, `observer prefix scan refused: /proc/1169127/environ has no
scoped prefix identity`. The unit was collected, no matching process
remained, and `/tmp/ogc-scope-probe-4bk4b8h7` remains preserved. Attribution
of that PID as the capture helper is an **Inference**, not direct retained
runtime proof; the older 2.176-second scanner cause remains **Unknown**. No
additional membership-diagnostic probe was run for this historical boundary.

The scanner now excludes only the capture helper identity that revalidates
same UID, exact starttime, held-cgroup membership, and direct parentage to the
authenticated runner. The capture helper performs the same proof before
spawning the scanner and passes its PID/starttime. Helper trust is rejected
for verify/signal/unscoped paths; unrelated environment-less cgroup members
remain cleanup blockers. Synthetic identity coverage is at
`tests/test_observer_cgroup_scope.py:578-795`; the capture-helper proof is
implemented at `tools/capture_observer_prefix_scan.py:163-190,289-326`, and
scanner/helper-chain enforcement is at
`scripts/observer-prefix-process-scan.py:452-543,752-784`. A real subprocess
regression proves a cgroup sibling cannot forge the helper chain. This does
not alter prefix signaling or admit map traversal.

## F-156 - Dummy scope harness runtime-directory capability omission

**Status:** The failure and repair boundary are **Confirmed** by one
controlled dummy run and synthetic tests. The run under unit
`ogc-large-ref-merge-20260824T111513Z-1161844-31357.service` returned status 1
after 2.156 seconds at
`runner-cleanup/cleanup-prefix-scan/scan-failed`; authenticated detail was
`status=2` with `descriptor-bound runtime directory identity is missing`.
The unit was collected, no matching process remained, and the preserved root
is `/tmp/ogc-scope-probe-vexk6tce`. The prior 2.176-second scanner-cause
boundary remains **Unknown** and is not conflated with this confirmed harness
omission. No additional probe was run for that historical repair checkpoint.

The opt-in harness now opens/identity-attests its dummy runtime directory
after setup, registers both cgroup and runtime FDs after opening them, exports
the runtime identity, and captures launcher PID/starttime. Its external child
closes both sensitive descriptors before exec; the parent/trusted capture path
retains its authenticated descriptors and the scanner child receives only
cgroup. The source-order assertion is at
`tests/test_observer_cgroup_scope.py:709-725`; the behavioral parent/external-
child/scanner capability checks are at `tests/test_observer_cgroup_scope.py:1001-1040`,
and the opt-in generated child path is at `tests/test_observer_cgroup_scope.py:1720-1737`.
This repair does not admit live map traversal or alter production cleanup
policy.

## F-155 - Bounded scanner/detail evidence boundary

**Status:** Scanner byte-boundary and cleanup-detail authentication are
**Confirmed** by synthetic tests. `tools/capture_observer_prefix_scan.py:1-476`
creates an anonymous `O_TMPFILE` scanner capture relative to the held
runtime-directory descriptor, checks the exact unlinked regular-file
device/inode, and reads only from that held descriptor. The lifecycle
`scripts/observer-process-lifecycle.sh:190-513` has no pathname-based fallback;
missing runtime-directory identity fails closed. Trailing-newline output at
limit+1 cannot be mistaken for an exact-limit record; configured limits above
65,536 bytes fail closed before arithmetic.
The opt-in probe detail writer counts bytes under the C locale and must create
an exclusive current-run token marker before the parent accepts its detail.
This does not alter the prior real probe's Unknown scanner cause and no
additional runtime/probe was launched during this repair before the later
approved retained-root probe.

## F-154 - Closed dummy cleanup scanner-refusal boundary

**Status:** One later approved dummy experiment reached cleanup and returned a
**Confirmed** closed refusal: status 1 after 2.176 seconds under unit
`ogc-large-ref-merge-20260824T095316Z-1121275-8032.service`, with
`runner-cleanup/cleanup-prefix-scan/scan-failed`. Read-only postchecks proved
the unit collected, its state was inactive/dead with an empty cgroup, and no
matching process remained. The preserved `/tmp/ogc-scope-probe-e70zeezu` root
contains the test diagnostics and dummy runtime.

The precise scanner cause is **Unknown**. The new bounded UTF-8 raw-detail
artifact records scanner status/detail without changing the closed JSON event;
oversize, malformed, missing, symlinked, or replacement detail fails closed.
This is lifecycle evidence only and does not establish runtime map behavior.

## F-153 - Opt-in harness prelaunch Popen compatibility failure

**Status:** One later approved opt-in invocation failed before launch in 0.001
seconds because the harness passed unsupported `capture_output` to
`subprocess.Popen`. Read-only postchecks found no child, transient unit, or
process. The preserved `/tmp/ogc-scope-probe-zcsv2frg` root contains only
prelaunch harness artifacts and remains intentionally retained; this is not
runtime or cleanup evidence.

The harness now starts the client with explicit `stdout=PIPE` and
`stderr=PIPE` kwargs, with a mocked regression proving `capture_output` is not
used. The corrected opt-in probe was subsequently run under separate
approval; its successful retained-root transport result is recorded in
F-159.

## F-152 - Opt-in scope-probe diagnostic-loss boundary

**Status:** The single harmless probe failure is **Confirmed**; its failure
stage and cleanup cause remain **Unknown**.

At 2026-08-24 04:00:46 CDT, exactly one opt-in dummy probe returned status 1
after 2.177 seconds under transient unit
`ogc-large-ref-merge-20260824T090046Z-1086123-10274.service`. Unittest stderr
was empty; journal evidence only records start/started/main-exited-status-1/
failed. The unit was collected and read-only postchecks found no matching
process or surviving temporary artifact. The old test asserted return status
before reading the test-owned diagnostic, so `TemporaryDirectory` cleanup
erased the diagnostic before the failure was surfaced. No cleanup-success or
failure-stage claim follows.

The static harness repair installs an early inner-service EXIT diagnostic,
uses closed phase/status/stage/reason values, and parses it before reporting
subprocess failure. The outer bootstrap path cannot overwrite an inner record;
missing output is reported as an Unknown outer-bootstrap-versus-inner-writer
boundary, not a fabricated phase. Parent reads are bounded no-follow regular
file reads with identity reattestation, and phase/stage pairs are correlated.
Synthetic records cover scope validation, runner cleanup, root removal,
malformed/missing, replacement/oversize/nonregular output, success, and exact
unit timeout cleanup. A later separately approved harmless probe is recorded
in F-159; it did not establish Proton, Skyrim, modlist, or map behavior.

The test-only timeout proof now accepts `is-active` rc=4 only with a
successful exact state query showing `LoadState=not-found`, inactive/dead,
and an empty cgroup, followed by a separate exact load-state query. Delayed
collection is boundedly retried; manager/query errors fail closed, and the
direct client is reaped independently without treating client termination as
service-collection proof.

## F-151 - Cleanup ordering and external descriptor capability

**Status:** The child-quiescence ordering and FD close boundary are
**Confirmed** by source and synthetic tests. The real cleanup success path
remains **Unknown**.

Tracked direct children are reaped only after gone/zombie and starttime checks,
immediately before exact-prefix scans. Live direct children are not waited on
or signaled by normal lifecycle cleanup; scanner pidfd ownership remains
authoritative for prefix processes. The descriptor-bound capture helper has a
narrow failure-only exception: if its own direct `subprocess.Popen` scanner
child is still live after a capture error, it may use that sole Popen handle's
bounded `.terminate()`/`.kill()` and then `.wait()`/reap. The handle prevents
PID reuse before its owner waits; this does not authorize arbitrary numeric,
process-group, process-name, or prefix-identity signaling.
Every runner-held sensitive directory FD is registered in a capped unique list
and closed in external Proton/Gamescope/wineserver child shells before exec;
the parent and trusted registry validator retain their explicitly required FDs.
Crossed cleanup stage/reason pairs are rejected.

The prior harmless probe's status-1 result had no diagnostic. A zombie-order
cause is therefore an **Inference**, not a runtime fact. At that historical
repair pass the redesigned probe had not yet run; the later approved
retained-root probe is recorded in F-159 and confirms only harmless
cleanup/collection/retention transport. No existing runtime root/capture was
removed and no unrelated process was signaled or modified.

## F-150 - 0.3.67 closed cleanup/runtime-retain evidence

**Status:** The closed lifecycle telemetry and failure-marker contract are
**Confirmed** by source and synthetic tests. A later approved harmless
retained-root probe **Confirmed** exact cleanup, unit collection, and root
retention transport; production Proton/Skyrim behavior remains **Unknown**.

`observer-process-lifecycle.sh:650-783` records the first allowlisted stage and
reason, while `run-oracle-large-ref-merge-isolated.sh:176-230` preserves a
descriptor-bound deterministic `CleanupFailure.json` only when a validated
admission has otherwise succeeded but cleanup/runtime retention fails. The marker
writer at `tools/write_observer_cleanup_failure.py:1-225` uses exclusive
no-follow creation, fsync, complete readback, and entry/held-directory
reattestation. It cannot authorize removal after failure.

The prior stock run's status 1 and preserved runtime root are **Confirmed**,
but that run predates the marker and has no retroactive closed stage/reason.
Exactly one opt-in harmless transient-cgroup dummy-child probe returned status
1 with no captured stderr diagnostic; it did not reproduce the prior failure
actionably and was not retried at that historical checkpoint. A later approved
retained-root probe confirmed only harmless cleanup/collection/retention
transport. No game/runtime/modlist/fixture or unrelated process was touched.
Cleanup ambiguity remains a hard gate before fixture or map work.

## F-149 - 0.3.67 canonical stock-master admission

**Status:** The count-five observation and canonical name/index mapping are
now **Confirmed** by one validated stock admission event. The stock admission
contract requires, in exact order,
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`, and
`Dragonborn.esm`, with zero light mods. The validator, runtime plan, and
`Plugins.txt` agree. Fixture sibling-index recomputation is explicitly not
used for stock.

`target_input_sha256` remains a runner attestation of Skyrim.esm only. It must
not be interpreted as a combined five-master content hash. The earlier
fivebase01 run emitted exactly one `large-ref-merge-admission` record with
status `blocked` and reason `map-stability-unproven`, but returned status 1
because cleanup did not prove zero exact-prefix ownership; its runtime root
remains preserved as historical evidence. The later F-160 run confirms the
same admission contract with exit 0 and retained-root finalization. Neither
run promotes map stability, merge/order, attachment, collision, or
generation. Fixture A/B remains gated.

## F-148 - 0.3.66 controlled stock refusal event

**Status:** One live refusal event is **Confirmed** by the isolated runner and
the separate validator. This is not map or merge evidence.

The single approved command used capture
`captures/private/large-ref-admission-stock-20260824T-refusal01` and returned
status 3 in 15 seconds. It produced exactly one
`large-ref-merge-refusal` event with reason
`full-plugin-count-mismatch`, expected count 2 and observed count 5, for
runtime `1.6.1170.0`, case `stock-solitude`, and WRLD `00037EDF`. The event
attested the expected executable, Address Library, and target-input hashes;
the validator accepted the complete record and found no admission, map, ready,
or forbidden event. `RefusalSummary.json` was valid deterministic JSON and
`Summary.json` was absent.

The preserved runtime root is
`runtime/private/large-ref-merge-20260824T073553Z-1049714`; the runner's
bounded lifecycle left it and the capture intact for audit. Preserved raw
GrassOracle and Gamescope diagnostics, registry query evidence, and SKSE logs
show the refusal path; no fixture A/B run occurred. This identifies the next
safe diagnosis as exact loaded-plugin/load-order admission, not live map
traversal. Map stability, merge/filter/order, attachment, collision, and
generation remain **Unknown**.

## F-147 - 0.3.66 structured validation refusal

**Status:** The refusal contract and fast-fail handling are **Confirmed** by
source, synthetic tests, and the controlled stock event recorded in F-148.
Other runtime gates remain **Unknown** until separately observed.

`src/LargeReferenceRuntimeCapture.cpp` reports granular failures after the
validated environment/runtime boundary and before any live
`BGSLargeRefData`/`BSTHashMap` traversal. The separate
`large-ref-merge-refusal` event carries schema 1, `status=blocked`, the
fixed kDataLoaded phase, one closed reason, and only already-validated
identities/details. The existing `large-ref-merge-admission` event remains
the sole map-stability admission path.

`tools/validate_large_ref_refusal.py` and
`tests/test_large_ref_refusal.py` prove strict refusal schema, bounded
details, exact identity shape (environment failures omit all identity keys;
all other structured reasons require all of them), identity/type/key
rejection, held-descriptor validation, and duplicate/cross-event/forbidden-map
rejection. Allocation and unexpected exception names are rejected as forged
structured reasons because they are fallback-only. The isolated runner
classifies one validated refusal separately, writes `refusal.jsonl` and
deterministic valid `RefusalSummary.json`, re-attests both objects after
summary creation, preserves diagnostics, and exits nonzero promptly;
mixed, malformed, duplicate, or forbidden records fail closed without an
admission summary. No refusal may clear `largeReferenceMergeUnknown` or imply
merge, attachment, collision, generation, modlist, or GUI behavior.

## F-146 - 0.3.65 transient cgroup ownership boundary

**Status:** The launcher ownership boundary is **Confirmed** by source and
synthetic tests. The one approved opt-in dummy probe returned status 1, and
its failure stage is **Unknown** because the pre-repair harness erased its
diagnostic before reporting the assertion. It is not runtime Skyrim evidence
and does not alter the **Unknown** admission/map state.

`scripts/run-oracle-large-ref-merge-isolated.sh:1-1007` now fails closed before
capture/runtime mutation unless a unique transient user-systemd exec service
has been established. The host's systemd rejects `--scope --wait` together;
the runner therefore uses the tested `--service-type=exec --wait --collect`
equivalent with `KillMode=control-group`, then validates the exact unified
cgroup path under the current user's `app.slice`. It holds the cgroup
directory identity and bounded `cgroup.procs` interface through cleanup.

`scripts/observer-prefix-process-scan.py:1-843` and
`scripts/observer-process-lifecycle.sh:1-1277` use that identity in scoped
mode: only held-cgroup PIDs are enumerated, membership is rechecked around
pidfd open and exact UID/starttime/two-variable prefix identity, and the
scanner remains the sole pidfd signal boundary. Outside-cgroup unreadable
processes cannot veto cleanup; foreign-UID, malformed, or partial metadata for
an inside-cgroup candidate does. Legacy global scanner behavior remains
unchanged for other runners. Initialization and registry Proton helpers are
finite tagged
background children; timeout preserves evidence/root state for exact scanner
cleanup.

`tests/test_observer_cgroup_scope.py:1-2651` covers cgroup unit/path policy,
outside unreadable exclusion, inside missing/partial/foreign-UID metadata
failure, membership migration without signaling, bounded short reads,
inherited-scope rejection, timeout-helper suppression, bootstrap ordering, and one opt-in
transient-service collection probe. This proves the ownership mechanism only;
no Skyrim/fixture runtime was launched and no preserved or unrelated
process/root was touched.

The pre-repair counts in this historical finding are superseded by the latest
post-repair validation: 68 cgroup/scanner tests (67 passed, one opt-in skip),
110 focused admission/cleanup tests (109 passed, one opt-in skip), and 208 full
Python tests (207 passed, one opt-in skip). At that historical checkpoint the
redesigned real transient cgroup probe had not yet been rerun; the later
approved retained-root result is recorded in F-159.
A legacy global
real-`/proc` cleanup test
can remain blocked by an unrelated unreadable process entry; that is retained
as fail-closed evidence rather than bypassed. Scoped mode excludes the entry
before inspection.

## F-145 - 0.3.65 admission-only WRLD runtime proof boundary

**Status:** The admission contract and static validation are **Confirmed**;
live Skyrim admission remains **Unknown** after one inconclusive stock smoke
and one pre-launch parity-harness failure; all map/merge/attachment semantics
remain **Unknown**.

`src/LargeReferenceRuntimeCapture.cpp:1-820` continues to reject live
`BGSLargeRefData`/`BSTHashMap` traversal. On the validated kDataLoaded path it
checks the exact runtime/module/hash identity, loaded plugin order and indices,
requires zero loaded light mods,
the allowlisted WRLD, and (for fixture A/B) all three sibling-created exterior
CELL IDs, XCLC coordinates, and worldspace provenance after readability checks.
It then emits only `large-ref-merge-admission` with `status=blocked` and
`reason=map-stability-unproven`; its `target_input_sha256` is the runner's
Skyrim.esm/fixture-manifest input attestation, while the DLL hash is kept
separate; no map arrays or content are emitted.

`tools/validate_large_ref_admission.py:1-347` and
`tests/test_large_ref_admission.py:1-1028` strictly reject duplicate or
multiple events, ready/map events, wrong identities/order/worldspace, missing
fixture cells, and unexpected fields. The isolated runner polls one validated
event while the launcher is active and finalizes via the exact-prefix pidfd
cleanup path without waiting for natural Skyrim exit. Stock is the mandatory
first smoke; fixture A/B are gated on stock success. This does not clear
`largeReferenceMergeUnknown` or authorize collision, CGID, generation,
modlist, or GUI integration.

The approved effective stock run returned status 1 and was inconclusive
launch/plugin-start evidence: its preserved capture contains no
`admission.jsonl`, `Summary.json`, or `GrassOracle.log`, an empty
`skse64.log`, and only `skse64_loader.log` through `launching`. Exact-prefix
cleanup refused ambiguous process metadata, so
`runtime/private/large-ref-merge-20260824T041442Z-956390` and
`captures/private/large-ref-admission-stock-20260824T-runtime-final` remain
preserved. It accepted no event, did not permit fixture A/B, and no second
runtime launch was made. A prior polling error-propagation defect had invoked
the non-executable validator and reported `Permission denied`, obscuring the
primary no-event result; the current runner invokes the validator through
`python3` and propagates extractor/validator failures. This is launcher/
plugin-start evidence only, not engine-admission evidence. Unrelated user
Faugus/Proton processes were observed and left untouched.

The repaired poll binds validation to the exact open `admission.jsonl` object
and checks its directory entry device/inode before and after summary creation.
Same-UID unlink/replace attempts therefore fail closed without producing a
summary; this was covered by focused synthetic tests.

The admission runner also now matches the validated REFR/collision launcher
prerequisites at the source boundary: it holds and revalidates the explicit
Steam client root, supplies that root to all Proton invocations, and performs a
dedicated-prefix-only Skyrim registry `installed path` write/readback after
containment proof and before Gamescope. The normal Steam compatdata location is
an overlap guard, not a writable target. The readback parser requires exactly
one `installed path`/`REG_SZ` row and case-sensitive exact decoded-value
equality (UTF-8/UTF-16 accepted), rejecting duplicates, alternate case,
prefixes/suffixes, and traversal. This parity change is **Confirmed** by
static/behavioral tests;
whether it explains the earlier absent event is **Unknown**, so no runtime
causality is promoted.

One fresh parity-gated stock attempt is now **Confirmed** to fail closed during
dedicated-prefix registry setup, before Gamescope/Skyrim launch. It returned
status 1, produced no admission/map/ready/game event, and its bounded registry
output contained no accepted exact `installed path` row. Exact-prefix cleanup
also refused ambiguous `/proc` metadata, preserving
`runtime/private/large-ref-merge-20260824T044924Z-969631` and
`captures/private/large-ref-admission-stock-20260824T044924Z-parity`. This
narrow observation is a harness pre-launch failure; it neither confirms nor
refutes Skyrim plugin admission, and fixture A/B remains gated.

The follow-on prerequisite is **Confirmed by source and synthetic tests**:
registry query output is redirected by descriptor-created fixed
`query-installed-path.cmd` bytes into
`C:\ogc-registry\installed-path-query.txt` under the held dedicated prefix.
The script preserves the full key/value operands and both output streams. The
Unix wrapper does not parse Proton stdout; it re-attests the held script/output
objects and only then copies validated bytes to the runtime diagnostic. Cleanup
classification now ignores only clearly external non-Wine one-variable partial
environments with an external cwd and external normalized value. Likely-Wine,
runtime-cwd, malformed, unreadable, duplicate, in-scope, and uncertain metadata
remain fail-closed, with exact two-variable pidfd signaling unchanged.

The single approved run on the repaired scoped-ownership tree is also
**Confirmed** to return status 1 after dedicated-prefix setup. Its fresh
capture contains only an empty `proton-logs` directory, and its preserved root
contains no admission, GrassOracle, SKSE, or Gamescope log. The only bounded
registry artifact is the 25-byte query file with SHA-256
`efcb150ba608403edf184369971786357de1ac40d81e2f27f70388c38e2fabdf6`,
decoding as `reg: Invalid system key.\r\n`. The direct Windows-side
diagnostic is **Confirmed**; the exact cmd/Wine parsing mechanism remains
**Unknown**. This narrows the current result to a pre-launch
registry/readback failure without claiming Skyrim plugin-start behavior. No
retry or fixture run was made, and the root/capture remain preserved.

The next exactly-once fixed-batch stock run is **Confirmed** to clear the
registry setup. It used default polling with capture
`captures/private/large-ref-admission-stock-20260824T-registrycmd01` and
returned status 1 after 1,229.559 seconds. Its 187-byte fixed query script
has SHA-256
`f49d1828a2225486b438f524fa4e996bd3aff9c11916192aad2a11e58368b165`; the
253-byte query output and copied registry diagnostic match at
`4d8b792bd4a02bfe8706381ae6440b961db10883b1b7c36e67a74f0b4bc72558` and
contain one exact decoded overlay row. SKSE, GrassOracle, and Gamescope logs
were produced, but no admission or summary record was extracted, so the
validator had no record to validate. The exact root
`runtime/private/large-ref-merge-20260824T062951Z-1019787` and capture remain
preserved; no fixture/retry or map evidence exists. The post-run audit found
no project-owned process or transient unit.

A read-only scan of the preserved failed root remains blocked by unrelated
unreadable `/proc/3089/environ` metadata (status 3); no process action or root
removal was attempted. This confirms the unreadable fail-closed boundary and
limits the external-partial relaxation to its synthetic proof cases.

## F-144 - Bounded WRLD RNAM runtime-map capture boundary

**Status:** The capture contract and fixture/summarizer behavior are
**Confirmed** by strict synthetic tests and offline CTests; native runtime map
contents and merge semantics remain **Unknown**.

The new `large-ref-merge` mode is routed by `src/Plugin.cpp:26-47` and
implemented in `src/LargeReferenceRuntimeCapture.cpp:448-583`. It validates the
exact 1.6.1170.0 runtime, module/readability, allowlisted WRLD, case, and
shape-valid identity hashes before any map member traversal; on `kDataLoaded`
it stops at the explicit `map-stability-unproven` gate and emits no runtime map
JSON. `offline/src/LargeReferenceRuntimeCapture.cpp:1-413` retains each
synthetic map's raw iteration and canonical sorted views while rejecting
unreadable entries, impossible duplicate keys, non-contiguous iteration, and
over-limit structures.

`tools/generate_large_ref_fixture.py:1-459` and
`tools/summarize_large_ref_runtime_capture.py:1-363` provide the private
fixture and comparator boundaries. The seven fixture cases cover unique,
duplicate, outer/containing mismatch, moved, deleted, and initially-disabled
references, with sibling order A/B. These establish input validity and
comparison invariants only; they do not select a native winner or infer
attachment, neighboring-cell scope, collision membership, or Havok order.

`offline/tests/LargeReferenceFixtureParserTests.cpp:1-314` is the production
parser/resolver oracle for generated bytes: it checks XCLC coordinates, group
8/9 provenance, source-context FormIDs, and A/B winning/deleted/disabled
outcomes. The independent raw hierarchy validator in
`tests/test_large_ref_runtime_capture.py:24-225` additionally checks legal
WRLD/CELL nesting, FourCC labels, signed block/sub-block labels, TES4 HEDR
counts/next IDs and master flags, and the one-byte WRLD DATA field. At this
historical pre-repair checkpoint the runtime WRLD FormID was derived as
`02000800` from Skyrim.esm/Update.esm; the base-master-aware repair supersedes
that static mapping with expected `05000800`. The generator itself performs
only a bounds walk before writing; semantic hierarchy remains project-validator
evidence, not engine acceptance.

The fixture WRLD override is raw `00000800` in MergeMaster's master slot and
resolves to `MergeMaster.esm`; newly-created sibling CELL IDs remain
current-plugin-local. The JSON identity fields are runner attestations: the plugin validates only
lowercase SHA-256-shaped environment values, while the runner hashes the stock
executable, private Address Library, DLL overlay, and Skyrim.esm/fixture
manifest before launch. No runtime self-hash or map traversal is claimed.

No output is wired into `PhysicalReferenceIndex`, `NifCollisionCellScene`,
`BaseLandCompiler`, CGID, or generation. At the 0.3.64 checkpoint, two
bounded stock Solitude attempts passed prefix identity/bootstrap and cleanup
gates but produced no ready event;
those runs used the pre-repair direct-loader harness and are retained only as
inconclusive launcher diagnostics, not target/lifecycle evidence. The repaired
runner's 0.3.65 effective smoke is documented in F-145 above. The deferred
modlist was not accessed.

TES4/HEDR and the minimal WRLD DATA field follow the pinned local Mutagen
schema evidence in SOURCES. Optional WRLD fields such as EDID/FULL/defaults,
and actual Skyrim engine acceptance of these project-owned bytes, remain
**Unknown**; no runtime capture or modlist access is claimed.

## F-143 - Fixture-first owner-thread VEH is build-proven with a Proton boundary

**Status:** The bounded observer core and Windows fixture compilation are
**Confirmed**. A controlled Proton compatibility boundary is also
**Confirmed** (the fixture traps are delivered with zeroed debug fields and
the strict observer fails closed); native Windows behavior and Skyrim
integration remain **Unknown**.

`ObserverCore` in `src/OwnerThreadVehObserver.cpp:47-676` plans two free local
execute slots, restores the Windows-exposed DR0-DR3/DR6/DR7 values while
preserving unowned DR6 status during arm, bounds samples to 13 pairs, and
consumes owned traps even when recording rejects a
duplicate, out-of-order, capacity, invalid-context, or reentrant event. Its
retained-disabled/fault path clears only the owned DR6 bit and injects RF,
without recording. The Windows boundary in
`src/OwnerThreadVehObserverWindows.cpp:11-649` confines thread-context
mutation to a separate controller, reserves the singleton before VEH
registration, and drains early VEH entries after OS removal before releasing
dispatch state. A failed restoration/removal remains fail-stop protected for
the object lifetime.

The project-owned MASM fixture and tests in
`tests/OwnerThreadVehFixture.asm:1-31` and
`tests/OwnerThreadVehFixtureTests.cpp:1-336` are compiled and linked by the
pinned Windows target. Strict host tests pass in normal and NDEBUG modes. A
fresh exact-prefix Proton 10.0 diagnostic reached all 13 calls and disarmed
cleanly, but the instrumented fixture exited status 1 (expected fail-closed
assertions): its fixture-only fallback observed 26 exact
entry/post traps while every delivered DR0-DR3/DR6/DR7 field was zero, so the
strict observer correctly published no samples. The approved single cleanup
invocation proved zero exact-prefix processes before removing only its root.
This is a Proton compatibility-boundary result, not native-Windows proof;
VEH ordering under native Windows and any helper ABI ownership remain Unknown.
CollisionProbe remains untouched and the existing `unwind-metadata-unproven`
cave gate remains authoritative.

The primary-source diagnosis is consistent with, but does not uniquely prove,
a remote-arm/owner-cache split in Proton/Wine: Wine's pinned signal path
separates cached DR0-DR3/DR6/DR7 values from signal RIP/RSP, while server ptrace
context operations address host registers. Wine's own exception test expects
DR6 B0 for a hardware breakpoint and BS for TF. The installed Proton's exact
embedded Wine revision is **Unknown**, and `WINEDEBUG=+seh` is only logging
configuration. No safe production predicate can infer authentic DR6 ownership
from owner TID, exact RIP, and armed state alone; strict rejection remains
 required until native-versus-exact-Proton one-site remote/self-arm and TF
 controls are compared.

The disarming transition is also covered by a pre-admission counter and a
second check under owner suspension: exact owned single-step events are
normalized (owned DR6 clear plus RF) without a sample while disarm drains, and
mismatched events continue search. If an active entry is found under
suspension, the owner is resumed and the bounded drain/suspend cycle retries.
Arm pre-write context drift is preserved rather than overwritten, and
rollback/disarm failures retain the concrete write/read/readback/resume reason.
Zero-timeout owner requests are rejected before publication. A published
request has no cancel/retry path: timeout or wait failure is fail-stop, so an
old controller operation cannot overlap a later request.

## F-142 - Runtime context-cave observer is fail-closed pending unwind proof

**Status:** The pre-mutation admission boundary is **Confirmed** by source and
focused synthetic tests; runtime helper ABI ownership remains **Unknown**.

The generated Windows context cave changes RSP, captures a `CONTEXT`, and makes
nested calls without an audited `.pdata`/`.xdata` unwind entry. The shared
platform-neutral install gate therefore returns
`unwind-metadata-unproven` before cave allocation, thread quiescence, patch
writes, callback publication, or sample execution. The real
`WindowsContextObserver::Install` entry and the narrow CollisionProbe ABI path
both use this gate. The RIP-relative relocator and transaction checks remain
synthetic safety groundwork and do not admit runtime capture; exact-three
promotion is prohibited.

The replacement observer was a **Hypothesis** in the 0.3.62 checkpoint and is
now implemented only as the 0.3.63 fixture-first component in ADR-0052 and its
experiment. The Proton diagnostic is not accepted live ABI evidence because
normal Proton zeroed the debug fields needed for strict DR6 authentication;
native Windows execution and runtime integration remain unproven.

## F-141 - Dedicated collision-runner Wine cleanup is exact and bounded

**Status:** The cleanup state machine and controlled non-Skyrim smoke are
**Confirmed**; universal Proton/process-host behavior remains **Unknown**.

The runner tags the launcher, external observers, and helper children with
exact normalized `WINEPREFIX` and `STEAM_COMPAT_DATA_PATH` values, performs
bounded read-only helper/observer/launcher waits, and scans same-UID `/proc`
identities under the validated runtime root. The scanner's signal mode opens a
pidfd before final starttime/environment revalidation and sends TERM/KILL only
through the held pidfd, so PID reuse cannot retarget a signal. No production
lifecycle path sends TERM/KILL by numeric PID, process name, or normal Steam
prefix. A second scan is required before the runtime-root retention decision;
the current lifecycle does not delete that root. A same-UID process with a runtime-root cwd but mismatched
or missing ownership variables is an ambiguity that blocks quiescence; a
complete different-prefix process with cwd outside the runtime remains
unrelated. Post-KILL child observation is bounded and waits only after gone or
zombie proof, so D-state/nonexiting children preserve the root rather than
stalling cleanup. Any unreadable/ambiguous candidate, signaling failure, or
remaining exact match leaves the root and capture evidence in place and returns
failure.
The Proton `wineserver -k/-w` helper exit code is advisory once the exact scan
proves zero owned processes; scan, identity, pidfd-signal, and remaining-process
failures still fail closed.

Focused project-owned tests confirm delayed and TERM-ignoring bounded
observation, no-signal helper/observer/launcher paths, and exact scanner-only
cleanup, deleted-cwd residue, unrelated-prefix survival,
duplicate/unreadable metadata,
pidfd ordering, starttime mismatch rejection, ESRCH-safe handling, unsupported
pidfd failure, runtime-cwd ambiguity, runner state initialization,
idempotence, bounded non-reaping, abnormal traps, finite failure paths, and
nonzero-idle-helper exact-zero cleanup. One fresh project-owned Proton `cmd.exe /c exit` smoke
removed its exact runtime root and left no matching Wine descendants. This is
cleanup evidence only: no Skyrim process, private modlist, runtime ABI
capture, or production behavior was used.

## F-140 - Helper-entry RIP-relative relocation is bounded and independently checked

**Status:** The relocation contract and synthetic behavior are **Confirmed**;
runtime helper ABI ownership and arithmetic remain **Unknown**.

The observer now accepts a concrete fixed-capacity plan only for complete
straight-line x64 instructions with normal encoded RIP-relative signed disp32
memory operands. Every relocated operand retains its original opcode,
registers, instruction length, and absolute target; each complete operand byte
range must remain inside the audited module and the new displacement must fit
signed 32-bit. The prepared-site validator re-decodes the original, compares
the plan, and checks the exact relocated bytes at the actual cave copy address.
Relative control
flow, malformed/truncated instructions, unsupported addressing, plan/copy
tampering, and overflow are rejected before patching.

Project-owned synthetic tests confirm relocation-free copies, positive and
negative displacements, multiple operands, first-complete-boundary selection,
operand-width module bounds, branch metadata, interrupt/UINTR/SGX/VTX
categories, CET non-ENDBR state instructions, UD2, XEND, XABORT,
IP/EIP-relative address-size forms, unsupported control flow, outside-module
targets, actual-copy tampering, and copied-byte/address/size tampering. The
decoder policy explicitly rejects the additional UD0/UD1, IRET/IRETD/IRETQ,
RSM, and XBEGIN forms by mnemonic; representative synthetic coverage is
listed above. This is an observer safety milestone only: no runtime capture, helper ABI claim,
arithmetic provider, or production path is promoted.

## F-139 - Helper-entry relocation boundary blocks the ABI observer

**Status:** The loaded-site classification is **Confirmed** from one bounded
private diagnostic; ABI ownership and runtime observer output remain
**Unknown**.

The first schema-20 ABI attempt failed closed before installation and is
non-evidence; its private log reports no relocation-safe instruction boundary.
The typed diagnostic now classifies the helper-entry site at pinned RVA
`0xA89B70` as `displaced-instruction-unsafe`: after the initial stack
adjustment, the next SIMD load is RIP-relative and cannot be replayed in a
relocation-free context cave. The post-call site at `0xBE6603` has a safe
7-byte straight-line boundary. The private window mode now captures all three
bounded windows with exactly 16 lines each, but raw bytes remain ignored and
unpublished.

The existing strict validator is therefore preserved as synthetic groundwork.
The generated context cave is unconditionally rejected by the 0.3.62 admission
gate; the next architecture is the fixture-first owner-thread
hardware-breakpoint/VEH design in ADR-0052. No new hook architecture, ABI
claim, arithmetic routine, or production path is added.

## F-138 - Schema-20 helper observer remains an unproven design boundary

**Status:** Schema/contract behavior is **Confirmed** by focused tests; helper
ABI and runtime observer output are **Unknown**.

Schema 20 retains a pine04-only, development-only record shape for a future
observer around the exact verified helper entry at `0xA89B70` and post-call
site `0xBE6603`. It records only bounded normalized RVAs, MXCSR, role masks,
and exact XMM bits; direct helper calls, raw contexts, and runtime bytes remain
prohibited. The C++ and Python validators require 13 accepted entry/exit
samples and reject partial, wrong-return, unknown-role, absent-but-nonzero,
and other-fixture records.

No runtime ABI capture has been accepted. The pinned Windows Release build is
Confirmed, including the retained synthetic patch-range and relocation checks.
The generated context cave is not runtime-admitted because unwind metadata for
its RSP-changing/nested-call frame is unproven; the replacement observer must
pass fixture-first review before any exact-three run. No arithmetic routine or
production path is wired.
See ADR-0049 and the schema-20 observer experiment.

## F-001 - Skyrim owns base candidate generation

**Status:** Confirmed

NGIO injects `CanPlaceGrassWrapper` into the engine routine at relocation
`15212/15381`. The injected code receives an existing `TESObjectLAND`, candidate
`x/y/z`, terrain normal storage, and `GrassParam`. It accepts, rejects, or moves
that candidate, but does not create the initial candidate coordinates.

**Consequence:** Reimplementing NGIO's scheduler and raycasts alone cannot produce
an offline cache. The base engine candidate generator must be characterized.

## F-002 - NGIO's precache scheduler is separate from placement

**Status:** Confirmed

The scheduler enumerates every coordinate from `-64` through `64` for each
selected worldspace, resolves a cell through engine relocation `20026/20460`, and
invokes relocation `39657/40744` using the cell center. The engine then queues the
actual grass work.

**Consequence:** The scheduler explains launches and traversal cost, but it is not
the algorithm that selects individual grass instances.

## F-003 - One scheduled center covers a loaded grid neighborhood

**Status:** Confirmed

After one cell task is submitted, the scheduler marks a square based on
`uGridsToLoad` as completed. With radius `(uGridsToLoad - 1) / 2`, one selected
center can account for multiple neighboring cells.

**Consequence:** Any future engine-backed test harness must record every touched
cache file rather than assuming one requested center produces one file.

## F-004 - NGIO uses Skyrim's native GID writer with targeted fixes

**Status:** Confirmed

NGIO enables `bGenerateGrassDataFiles`, patches an SE file-writing defect, and
intercepts `.gid` paths to use `.cgid`. It does not contain a standalone CGID
serializer.

**Consequence:** The cache format remains an independent reverse-engineering and
validation task.

## F-005 - The base record inputs are partially exposed

**Status:** Confirmed

CommonLib exposes:

- `TESLandTexture::textureGrassList` (`LTEX.GNAM`).
- `TESGrass::GRASS_DATA`: density, min/max slope, water distance/state,
  position/height/color ranges, wave period, and behavior flags.
- `TESObjectLAND::LoadedLandData`: per-quadrant heights, texture percentages,
  vertex colors, normals, default textures, and six texture slots per quadrant.
- `GrassParam`: model/FormID, position/height/color/wave ranges, and flags,
  followed by several still-unknown floats.

**Consequence:** Much of the offline input model is readable from plugins, but the
exact transformation from these fields to instances is still unknown.

## F-006 - NGIO collision behavior is reproducible independently

**Status:** Confirmed for the inspected NGIO version

The default overlap path creates a vertical capsule or box around a candidate,
scales coordinates by `0.0142875` for Havok, and queries the attached cell's
physics world. Width normally derives from GRAS object bounds and a multiplier.
Hits are filtered by configured collision layers and ignore lists. A separate
ray path and special cliff path are also present.

**Consequence:** This behavior can be ported after NIF/Havok collision shapes and
reference transforms are supported. It does not require reproducing full dynamic
physics simulation.

## F-007 - Cliff placement is a distinct NGIO extension

**Status:** Confirmed

For configured cliff forms, NGIO casts upward up to 600 game units, checks grass
slope limits, changes the candidate height and normal, and validates four offset
vertical rays around the proposed placement. It also marks `GrassParam::fitsToSlope`.

**Consequence:** Accuracy tests need ordinary terrain placements, rejected object
placements, and NGIO-created cliff placements as separate categories.

## F-008 - Public reverse-engineering coverage is incomplete

**Status:** Confirmed

CommonLib names the major grass records and manager, but most `BGSGrassManager`
fields and the internal generation functions remain unnamed. Public documentation
describes the settings and cache workflow, not the candidate algorithm.

**Consequence:** Controlled dynamic observation and local static analysis are
required; documentation research alone will not recover the algorithm.

## F-009 - Full byte identity is not the initial accuracy criterion

**Status:** Decision-backed inference

File ordering or non-semantic representation may differ while producing the same
loaded placements. The primary oracle should compare semantic instances and
accept/reject decisions. Byte identity remains useful for unchanged round trips.

## F-010 - The local 1.6.1170 target is resolvable but not plainly disassemblable on disk

**2026-10-09 follow-up:** the encrypted representation is now explained and
a separately identified private analysis copy is statically readable. See the
[REA report](research/rea-skyrim-static-recovery.md). The original on-disk
observation below remains valid; further static research no longer requires
a new runtime capture first.

**Status:** Confirmed for the local Steam executable

The Address Library resolves the candidate hook to RVA `0x203E74`, but the
corresponding on-disk bytes do not decode into the instruction sequence NGIO
expects. Runtime-loaded code capture/instrumentation is required for this build.

**Consequence:** The next research artifact should be a narrow diagnostic SKSE
oracle, not a broad on-disk disassembly project.

## F-011 - NGIO-NG has contradictory license signals

**Status:** Confirmed

At the pinned commit, the README links to the repository `LICENSE` while labeling
it MIT, but that file contains GPL version 3. Until the maintainers clarify this,
the project must not assume MIT permission.

**Consequence:** Behavioral specifications, captured inputs/outputs, and newly
written implementation code should remain clearly separated from copied NGIO
implementation code. This is a project-risk observation, not legal advice.

## F-012 - A controlled official-content test Data directory is available

**Status:** Confirmed

The local test installation uses the audited `1.6.1170.0` executable and contains
official masters/archives with no user ESP, loose mesh/texture tree, grass cache,
or Data/SKSE plugin set. The root does contain existing proxy/instrumentation
files, so process isolation is still required.

**Consequence:** It is a strong fixture baseline, but cannot yet be called a
pristine performance or module-load baseline.

## F-013 - Loaded-code harvesting is locally proven and can precede hooking

**Status:** Confirmed for the local development environment

The existing Preloader project contains and has runtime-validated a bounded,
read-only decrypted-code harvesting pattern against the same byte-identical
Skyrim `1.6.1170.0` executable. `GrassOracle 0.1.0` applies that diagnostic
pattern specifically to the grass candidate function and builds successfully.

**Consequence:** The next unknown can be reduced to captured instruction/data-flow
analysis before any GrassOracle engine mutation is introduced. This capture path
is now confirmed by isolated `0.1.1` and `0.2.0` runs.

## F-014 - The complete 1.6.1170 candidate function is recoverable

**Status:** Confirmed for Skyrim `1.6.1170.0`

Address Library IDs `15381` and `15382` bound a `0xB40`-byte region from RVAs
`0x203810` through `0x20434F`. `GrassOracle 0.2.0` captured the entire committed
executable range through the dedicated Proton prefix without installing a hook
or patch.

**Consequence:** Static data-flow work can now cover the full candidate loop,
acceptance branches, and packing tail instead of extrapolating from NGIO's seam.

## F-015 - NGIO's seam is after Skyrim's base slope rejection

**Status:** Confirmed for Skyrim `1.6.1170.0` and the pinned NGIO-NG source

The live instruction at `15381 + 0x664` is the exact `movss` instruction NGIO
replays. Immediately before it, Skyrim stores the terrain normal and rejects
normal-Z values outside two limits. NGIO's AE patch context identifies LAND in
`rdi`, candidate X/Y at stack offsets `0x50/0x54`, Z in `xmm7`, the normal at
`0x40..0x48`, and `GrassParam*` in `rbx`.

**Consequence:** An offline design must model Skyrim's sampling and slope test
before applying NGIO-equivalent object collision and cliff behavior.

## F-016 - One accepted instance occupies sixteen packed binary16 words

**Status:** Confirmed for the captured 1.6.1170 path

The accepted path makes 14 float-to-binary16 calls, performs two literal zero
stores, and advances the output index by 16 words. Words 0-3 encode the three
block-local coordinates and lighting/color scalar, words 4-12 encode a nine-float
orientation matrix, word 13 encodes signed height variation, and words 14-15 are
zero. All 64 `0.3.18` records reproduce exactly with the standalone codec.

**Consequence:** The engine routine includes candidate generation, acceptance,
per-instance transformation, and record packing. Capturing only the NGIO seam is
insufficient for exact output reproduction; the committed 32-byte record is a
second required oracle seam.

## F-017 - CommonLibSSE initialization requires Address Library here

**Status:** Confirmed by isolated runtime test

The first probe load failed before logging because `SKSE::Init` attempted to open
the Address Library database, despite exact-runtime plugin metadata and fixed-RVA
project code. Copying the modlist's hash-verified
`versionlib-1-6-1170-0.bin` allowed the probe to load.

**Consequence:** Development harnesses using CommonLibSSE must deploy Address
Library. This does not add Address Library or Skyrim to the final offline
compiler's planned runtime dependencies.

## F-018 - Stock archive initialization is a grass-placement prerequisite

**Status:** Confirmed for the isolated Skyrim `1.6.1170.0` fixture

With the minimal test INI, the object field read at RVA `0x519419` from offset
`0x2040` was null and the subsequent `RE::NiAVObject::Clone` at Address Library
ID `70187` crashed. Restoring the stock BSA archive lists made that field non-null
and the same placement path completed.

**Consequence:** Engine-backed oracle INIs must preserve archive initialization.
The exact asset that constructs the scene template remains Unknown.

## F-019 - A single exterior cell can be driven without NGIO

**Status:** Confirmed for Skyrim `1.6.1170.0`

GrassOracle resolves Tamriel CELL `(4, -12)` with Address Library ID `20460` and
calls the native cell-load seam at ID `40744`. Run `20260817T032538Z` reached the
candidate and commit hooks with no NGIO DLL, NGIO configuration, or progress file
in the overlay.

**Consequence:** NGIO is useful source evidence but is not a runtime dependency of
the controlled placement oracle. Cell selection can be made explicit instead of
launching NGIO's whole-world scheduler.

## F-020 - Candidate inputs can be paired with committed packed records

**Status:** Confirmed for the captured prefix

The Riverwood run logged candidate and commit events synchronously on one thread.
For sequences `0` through `63`, each commit immediately followed its candidate
and retained the same GRAS FormID. The commit hook recorded the 16 packed words
after the output index advanced.

**Consequence:** The oracle can now supply direct supervised examples from
candidate position/normal/GrassParam fields to the engine's packed record.

## F-021 - The captured Riverwood prefix is repeatable

**Status:** Confirmed for three clean runs of GrassOracle `0.3.17`

Private runs `20260817T032455Z`, `20260817T032538Z`, and `20260817T033055Z`
each logged 128 candidates and 64 commits. After excluding timestamps, pointers,
and thread IDs, all three have canonical SHA-256
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

**Consequence:** The captured prefix is suitable as the first regression oracle.
Determinism outside this cell and configuration remains Unknown.

## F-022 - Headless process isolation is locally proven

**Status:** Confirmed for the local development environment

The harness completed bounded captures under Gamescope's headless backend at
`854x480`, using a project-private Proton 10 prefix and proxy-free overlay. It
cleaned only that prefix; the user's separately running stock-game process
remained present after each capture.

**Consequence:** Continued engine-oracle research need not take desktop focus or
reuse the user's Fluorine/Steam Skyrim prefix.

## F-023 - The engine oracle and offline product have different dependencies

**Status:** Confirmed design boundary

GrassOracle is development-only instrumentation and currently needs Skyrim,
SKSE, Address Library, Proton, and Gamescope on this Linux host. The intended
compiler must consume modlist files and assets directly and needs none of those
runtime components.

**Consequence:** Runtime observations may define tests and specifications, but
engine calls cannot become the implementation of the final compiler.

## F-024 - Skyrim uses standard binary16 with a canonical NaN

**Status:** Confirmed for Skyrim `1.6.1170.0`

The captured helper at RVA `0xE19360` implements IEEE 754 binary16 conversion
with round-to-nearest-even behavior and emits `0x7FFF` for NaN. ID `76218` at RVA
`0xE19410` performs the inverse conversion. Exhaustive standalone round trips pass
for all finite 16-bit encodings.

**Consequence:** Instance payload conversion is now a small portable function;
neither Skyrim nor a platform-specific half intrinsic is required.

## F-025 - Stock plugin grass inputs are fast to decode offline

**Status:** Confirmed for the local official `Skyrim.esm`

The standalone bounds-checked scanner indexed 869,688 records and decoded all 27
GRAS, 68 LTEX, and 15,564 LAND records. The complete read/scan/selected-decode
pass took about 0.4 seconds on this machine. Captured `RockGrass01` decoded as
density 10, position range 32, height range 0.25, color range 0.1, flags 6.

**Consequence:** Plugin parsing is not a reason to launch Skyrim and is unlikely
to dominate an offline compiler. Load-order conflict resolution is not yet
implemented.

## F-026 - LAND terrain height can be reconstructed without Skyrim

**Status:** Confirmed for the captured Tamriel candidate

VHGT contains a float base plus row-relative signed-byte deltas for a 33x33 grid;
reconstructed units are scaled by eight. Exterior CELL `(x,y)` begins at
`(x*4096,y*4096)` with 128-unit vertex spacing. Skyrim samples planar triangles
whose diagonal alternates by grid-square parity. This rule reproduces all five
tested candidates from LAND `0000A772` exactly; bilinear sampling missed four by
as much as `2.8125` units.

**Consequence:** One critical native terrain query has a validated offline
replacement. Normals, texture percentages, water, and boundary behavior still
need equivalent cross-checks.

## F-027 - Exterior coordinates require worldspace identity

**Status:** Confirmed on the stock master

Multiple worldspaces reuse the same exterior CELL coordinates. Selecting only
CELL `(2,-14)` initially chose LAND `000322F5` and returned `-8`; selecting
Tamriel `0000003C` plus `(2,-14)` chose LAND `0000A772` and returned the exact
captured height.

**Consequence:** All offline cell maps and work keys must include worldspace, not
just integer coordinates.

## F-028 - The packed instance codec is not a performance bottleneck

**Status:** Confirmed microbenchmark on the local host

A release build decoded 20 million varied 32-byte records in `0.323696` seconds,
approximately 61.79 million records per second on one thread.

**Consequence:** Performance work should focus on load-order resolution, texture
weighting, placement, collision, and asset I/O rather than the final half codec.

## F-029 - GrassParam ends with a 3x3 effective-density grid

**Status:** Confirmed for Skyrim `1.6.1170.0`

The candidate function treats `GrassParam` offsets `0x28..0x48` as nine floats,
selects four neighbors from the row-major 3x3 array, bilinearly interpolates them,
and converts the result into the `0x7FFF` density-gate threshold. Captured grids
contain zeros plus one form-specific scalar.

**Consequence:** CommonLib's nine unnamed fields can be modeled as placement
density inputs. Their construction is now mapped in F-032.

## F-030 - VTXT positions index a sparse 17x17 quadrant grid

**Status:** Confirmed by pinned xEdit source and stock-master validation

VTXT position is valid from 0 through 288 and maps to row `position/17`, column
`position%17`. Each ATXT supplies sparse float opacities for one LAND quadrant
and layer.

**Consequence:** Raw LAND alpha layers can be expanded offline, but raw opacity
must be passed through the engine's thresholding rules rather than substituted
directly for the observed binary/scaled 3x3 grass density grid.

## F-031 - The candidate caller builds bounded GrassParam arrays

**Status:** Confirmed for Skyrim `1.6.1170.0`

The return address captured by `GrassOracle 0.3.19` is RVA `0x201B14`, inside
Address Library ID `15372` (`0x201610..0x20223F`). That caller reserves sixteen
`0x50`-byte GrassParam entries, calls ID `18758` at RVA `0x2A9F90` to populate
them, and invokes candidate function ID `15381` for each returned entry.

**Consequence:** Grass selection and effective-density construction are a
separate, bounded stage that can be implemented and tested before the candidate
loop itself.

## F-032 - Skyrim threshold-builds the nine effective-density values

**Status:** Confirmed for Skyrim `1.6.1170.0`

The complete ID `18758` capture shows two construction paths. For normalized
texture samples, each of nine values becomes `GRAS.GetDensity() * 0.01f` only
when its sample is strictly greater than the normalized threshold. For stored
alpha bytes, the comparison is strictly greater than
`trunc(threshold * 255.0f)`; the layer is skipped first if all nine bytes are
`<=25`. Both paths clear the entire grid when its ordered nine-value mean is
below the threshold. Negative thresholds become zero and values above one use
the engine fallback `0.9f`. The captured constants are `0.01f`, `1/9`, `0.9f`,
`1.0f`, and `255.0f`.

**Consequence:** The effective grid is a binary presence mask scaled by runtime
GRAS density, not raw opacity. Both paths are now implemented as standalone pure
functions; the source of the normalized samples and the threshold setting's
public name remain to be mapped.

## F-033 - Winning plugin overrides determine captured grass density

**Status:** Confirmed on the official local load order

`Skyrim.esm` defines RockGrass01, FernGrass01, and SnowGrass01Forest densities as
`10`, `37`, and `6`. `Update.esm` overrides those same FormIDs to `40`, `74`, and
`30`. ID `18758` multiplies the runtime winning values by `0.01f`, exactly
producing the raw captured nonzero values (printed as `0.4`, `0.74`, and `0.3`).

**Consequence:** Scanning plugins independently is insufficient for arbitrary
modlists. The compiler must resolve masters, FormIDs, and winning overrides
before it constructs grass parameters.

## F-034 - Skyrim record identity separates full and light master lists

**Status:** Refuted for plugin file data (2026-12-18). Skyrim SE files index
one combined MAST list followed by the plugin itself, whatever the light status.
Frostbound's `Merethic Grasslands.esp` (light, four full masters) links its own
GRAS records as `0x04xxxxxx`. The separated `0xFE` layout below applies only to
runtime FormIDs. The original text is kept for history:

**Former status:** Confirmed by pinned Mutagen source, synthetic tests, and the local
`Skyrim.esm`/`Update.esm` pass

Full FormIDs use the top byte as an index and retain a 24-bit local ID. Light
FormIDs use marker `0xFE`, a 12-bit separated light-master index, and a 12-bit
local ID. TES4 flag `0x200` marks a small plugin. Master filenames are resolved
by style while preserving order, the current plugin follows its masters in its
own style list, and an out-of-range record-header index maps to the current
plugin (supporting injected records). Later records with the same origin
plugin/local-ID FormKey win.

The real two-plugin diagnostic resolved 886,074 source records to 880,125
winners in about 0.21 seconds and selected all three expected Update overrides.
A six-plugin pass including the three DLC masters and official
`ccbgssse002-exoticarrows.esl` resolved all 1,178,630 source headers, providing a
real light-plugin cross-check.

**Consequence:** The compiler now has a Skyrim-aware identity layer for record
headers. F-037 extends it through grass-relevant payload links and deleted
winners; complete enabled-load-order discovery remains a separate required step.

## F-035 - Default texture coverage is the remainder of five alpha bytes

**Status:** Confirmed for Skyrim `1.6.1170.0`

Address Library ID `18723`, RVA `0x2A5590`, bounds-checks a quadrant against four
and a vertex position against 289, then indexes the loaded LAND data at
`quadrant*289+position`. It sums five consecutive bytes from the runtime's
six-byte-per-vertex texture plane and returns
`1.0f - sum * (1.0f/255.0f)`. A null loaded-data pointer or upper-bound failure
returns zero. No clamping occurs inside this helper.

**Consequence:** The density builder's normalized/default-texture path is no
longer unknown and has a standalone implementation. F-036 separately confirms
the sparse VTXT-to-runtime-byte expansion feeding both builder paths.

## F-036 - Sparse VTXT expands directly into six byte channels

**Status:** Confirmed for stock LAND `0000A772` on Skyrim `1.6.1170.0`

Private `GrassOracle 0.3.22` run `20260817T043735Z` captured the loaded LAND
plane at `LoadedLandData+0x1230`: four quadrants by 289 positions by six bytes.
ATXT layer `0..5` selects the byte within a vertex, unlisted VTXT positions are
zero, and listed opacity is converted with truncating
`uint8(opacity*255.0f)`. The offline expansion matches all 1,288 sparse entries
and all 6,936 bytes; both planes hash to
`84917746b125d88a797da2dd6c89f8198e6be90a081989897dca98c69adcd2b5`.

**Consequence:** plugin LAND texture weights can now be constructed without
Skyrim for the observed valid-input domain. Duplicate VTXT entries and
cross-LAND boundary sampling remain explicitly unconfirmed.

## F-037 - Payload references use the containing plugin's separated master context

**Status:** Confirmed by pinned Mutagen source, synthetic tests, and official
full/light load-order diagnostics

Reference FormIDs select the full or small master list from their marker in the
same source-plugin context as record IDs, but raw zero is a null reference. The
standalone `FormIdResolver` caches those contexts, normalizes FormKeys, and
resolves LTEX GNAM, LAND BTXT/ATXT/VTEX, and LAND WRLD/CELL ownership. A later
deleted winner now explicitly suppresses its earlier FormKey.

The six-plugin official pass resolved 257,630 non-null payload links with zero
target-type mismatches. It found 279 deleted winners and 13,089 null LAND texture
links. All 101 dangling links resolve consistently to nonexistent vanilla key
`skyrim.esm:000844`; no other unresolved target occurred.

LTEX GNAM is a repeated ordered field. The compile model therefore retains its
resolved vector, including duplicates, and carries one such vector per ordered
LAND layer. Set-deduplication is used only for a displayed distinct-type count,
not as generator input.

**Consequence:** winning grass and landscape inputs can now be joined by stable
identity without Skyrim runtime load indices. Malformed or missing links remain
visible inputs requiring an explicit policy rather than silent substitution.

## F-038 - Grass reseeds a non-standard 624-word RNG from coordinate product

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded-code capture, caller
disassembly, runtime draw logs, and standalone regression tests

ID `14774` returns one process-global random object. Its state contains 624
32-bit words; IDs `68275` and `68276` implement seeding and bounded draws with
MT-like constants but non-standard seed and twist recurrences. Caller ID `15372`
multiplies the two signed generation-context coordinates and reseeds immediately
before candidate work. Captured `(2,-14)` therefore produces seed
`0xFFFFFFE4` independently of the object's earlier `_time64` seed.

The standalone `GrassRandom` reproduces the 14 density results preceding the
first XY pair and then the captured X, Y, lighting, rotation, and height values
exactly. The validating `0.3.28` run retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

**Consequence:** the controlled cell's random sequence no longer requires
Skyrim. A standard-library Mersenne Twister is not compatible; parallel job
interleaving and nonstandard worldspace contexts still require validation.

## F-039 - Position range and iMinGrassSize determine the candidate grid

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete live caller/function
capture, pinned NGIO-NG address identity, a controlled setting sweep, and
standalone regression tests

Candidate ID `15381` reads half-extent 128, divides its doubled value by both
`GrassParam+0x0C` (GRAS position range) and the integer at RVA `0x1FD6430`, and
uses the smaller truncated quotient as both loop dimensions. Address Library ID
`359421` resolves to `0x1FD6428`; pinned NGIO-NG reads `ID 359421 + 8` as
`iMinGrassSize` and writes the public `iMinGrassSize:Grass` setting.

At the default value 20, captured position ranges `32`, `30`, and `40` produce
dimensions `8`, `8`, and `6`. An isolated change to `iMinGrassSize=50` produces
dimension five for all three, exactly matching `trunc(256/50)`. Each dimension
creates a square nested grid; cell centers are evenly spaced across the
256-unit full width and XY jitter spans one half-cell on each side.

**Consequence:** `iMinGrassSize` is now proven to cap candidate-grid density,
not multiply the later probabilistic density gate. `BuildGrassCandidateGrid`
reproduces the positive-input formula and float widths offline. F-040 and F-041
resolve packed-block and within-cell patch origins; malformed position-range
behavior remains unresolved.

## F-040 - Packed XY is relative to a signed twelve-cell block

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded ID `15381`
instructions, 64 runtime pack pairs, and standalone regression tests

The first two candidate-context integers are cell coordinates. Skyrim divides
each by 12 with signed truncation toward zero, multiplies the quotient by 12,
then converts that block cell to a world origin using 4096 units per cell. It
subtracts this origin before binary16 packing.

Captured context `(2,-14)` therefore selects block cell `(0,-12)` and origin
`(0,-49152)`. Every one of the 64 captured world/packed XY pairs differs by that
exact origin. The first world candidate `(8416,-57172)` becomes block-local
`(8416,-8020)`, matching the first committed record.

**Consequence:** the packed record's previously unexplained Y rebase is now
resolved, including the important negative-coordinate truncation rule.
`ComputeGrassBlockOrigin` and `RebaseGrassCandidate` implement it offline. The
CGID container fields that identify and group these 12-by-12 blocks remain
unknown.

## F-041 - LAND alpha vertices define an ordered 256-patch cell traversal

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded IDs `15372` and `18756`,
bounded runtime values, and standalone regression tests

Helper ID `18756` converts VTXT position `p` into `row=p/17` and
`column=p%17`. It adds 128 units per row/column, plus 2048 units on X for odd
quadrants and on Y for quadrants 2/3, to the LAND cell's 4096-unit origin.
Caller ID `15372` starts both indices at manager offset `+0x70`, advances them
by twice that value while each remains below 16, and subtracts manager
half-extent `+0x78` from the helper's XY result.

Private `GrassOracle 0.3.31` run `20260817T053045Z` directly confirmed
`vertex-inset=1`, `half-extent=128`, and first patch base `(8192,-57344)` for
cell `(2,-14)`. Y advances through eight 256-unit bases before X advances;
four quadrants therefore produce 256 ordered 256-by-256 patches covering the
4096-unit cell. The run retained canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

**Consequence:** candidate base construction and within-cell patch order no
longer require Skyrim for the confirmed domain. The offline core reproduces
the exact LAND vertex transform and full patch list; the remaining candidate
unknowns are the surface/constraint operations inside each patch.

## F-042 - Surface fallback selects neighboring exterior cells by floor division

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded fallback
wrappers IDs `13344`, `13345`, and `13346`, plus standalone regression tests

Each wrapper converts each finite world XY float to its mathematical floor,
then to a signed exterior CELL coordinate by 4096-unit floor division. This is
not C++ truncation toward zero: world `-1` selects cell `-1`, `-4096` remains
`-1`, and `-4096.5` selects `-2`. The wrappers then look up that cell and accept
only engine cell-state values 3 through 7 before dispatching to the underlying
surface operation; individual wrappers add further loaded-data checks.

The first captured candidate `(8416,-57172)` therefore resolves to exterior
cell `(2,-14)`, matching its LAND ownership. `ComputeExteriorCellCoordinate`
and its XY counterpart reproduce the finite 32-bit input domain and explicitly
reject nonfinite/out-of-range values.

**Consequence:** cross-cell surface fallback can select the correct neighboring
CELL offline, including at negative boundaries. The deeper calls reached after
cell lookup—and the complete output contract of LAND surface helper ID
`18772`—remain unresolved rather than approximated.

## F-043 - The observed LAND normal outputs use the descriptor-selected VNML vector

**Status:** Confirmed for the 16 bounded diagnostic calls observed on Skyrim
`1.6.1170.0`; the complete selection contract remains Unknown

A temporary post-call diagnostic at candidate-function RVA `0x203CBC` recorded
both normal output buffers produced by LAND surface helper ID `18772`. For all
16 logged calls the two buffers were identical, and each matched the normalized
signed three-byte VNML vector addressed by the descriptor's selected index at
`+0x3C`. For the first descriptor that index is 19; its raw vector
`(-5,5,126)` normalizes to
`(-0.0396201986,0.0396201986,0.998429006)`, matching the logged engine output
and the first accepted-candidate normal within float precision.

An ordinary checkerboard interpolation of surrounding VNML vectors instead
produced `(-0.0215286,0.0785256,0.99668)` and was therefore rejected. The
temporary `0.3.33` hook also changed the overall canonical placement digest, so
it and the provisional sampler were removed; `0.3.34` restored the established
digest.

**Consequence:** this diagnostic established that a visually plausible
interpolated normal could not be substituted. F-044 subsequently resolves the
primary grass descriptor/selection path; other flags, surface outputs, borders
outside the owning LAND, and fallbacks remain outside this diagnostic.

## F-044 - The primary grass path selects the nearest triangle VNML vertex

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded IDs `18754`,
`18794`, and `18829`, five exact stock LAND/captured-normal comparisons, and
standalone regression tests

ID `18754` owns exact boundaries on their lower interval. It divides the
inclusive 4096-unit cell into four 2048-unit quadrants, then each quadrant into
16-by-16 checkerboard squares with 128-unit spacing. For lower-left vertex
`v00`, the ordered triangle positions are:

```text
even square: [dx <= dy ? v01 : v10, v00, v11]
odd square:  [dx + dy > 128 ? v11 : v00, v10, v01]
```

The grass caller supplies flag bit `4`. That path selects the nearest of the
three positions by squared XY distance and preserves the earlier descriptor
position on a tie. Exact 128-unit world vertices use a direct-index shortcut.
The selected 17x17 quadrant position is written at descriptor `+0x3C`.

Quadrant positions map into the overlapping 33x33 VNML grid with 16-vertex X/Y
offsets for right/top quadrants. For the first candidate, local triangle
`[19,18,36]` selects 19, which maps to global vertex 35. Signed VNML
`(-5,5,126)` normalizes to the captured engine normal. Four additional captured
positions now match the standalone result exactly. The last-bit rule is to
pre-scale signed bytes by `1/127`, form the squared length in XYZ order, compute
one reciprocal length, and multiply each component by that reciprocal.

**Consequence:** primary in-cell LAND grass normals no longer require Skyrim.
`BuildLandscapeGrassDescriptor`, `ResolveLandscapeVertexIndex`, and
`SampleLandscapeGrassNormal` implement the confirmed path. F-045 subsequently
resolves the captured color output; non-primary flags and the
neighboring/non-LAND fallback paths remain unresolved.

## F-045 - The primary surface color is selected VCLR scaled to opaque RGBA

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded helper ID
`18795`, four stock LAND/captured-output comparisons, one missing-VCLR loaded
plane, and standalone tests

ID `18795` receives the descriptor quadrant and selected position at `+0x3C`.
With loaded LAND data, it indexes the four 289-vertex quadrant copies, reads
three unsigned VCLR bytes, converts them to float, multiplies each by the stored
single-precision `1/255` constant, and writes alpha `1.0`. The helper does not
interpolate colors.

The multiplication order matters. Byte 254 becomes float bits `0x3F7EFF00`, or
`0.9960784912109375`; direct single-precision `254/255` produces the adjacent
lower float. The first captured candidate produces `(1,1,1,1)`, and three more
diagnostic-prefix positions reproduce either that value or the captured
`254/255`-scaled value exactly in all four channels.

**Consequence:** `SampleLandscapeGrassColor` now reproduces the primary VCLR
output without Skyrim. Vanilla LAND `00009FD1` has VNML and grass-linked
textures but no VCLR; its loaded `4*289*3` color plane contained 3,468 bytes of
`0xFF`, SHA-256
`95dde94ea1c9460b070e59d95cb90e17d8fa0daf78a70c79f0595cc03ae76cd4`.
The `LandscapeRecord` overload therefore returns opaque white for missing VCLR
after validating that the sample lies within the LAND extent. The separate
null-loaded-object default remains unnecessary for a decoded offline LAND.

## F-046 - The first accepted candidate composes decoded LAND density and RNG exactly

**Status:** Confirmed for the controlled Skyrim `1.6.1170.0` prefix by complete
loaded IDs `15372`, `15381`, `18723`, and `18758`, captured RNG results, decoded
stock records, and standalone regression tests

The caller samples a row-major 3x3 neighborhood around each interior 17x17 LAND
patch anchor. A numbered ATXT layer selects one of six interleaved runtime alpha
bytes; the base layer is `1 - sum(first five bytes)/255`. The resulting texture
coverage is converted into the already-confirmed density mask and bilinearly
sampled at candidate-grid centers.

ID `15381` multiplies sampled density by exact `32768.0f` and truncates it. A
zero threshold consumes no random number; otherwise an engine draw bounded by
`0x7FFF` must be below that threshold. Passing candidates consume two draws
bounded by `0xFFFFFFFF`, center them around zero, scale by candidate cell width,
add the patch base, subtract the signed 12-cell block origin, and round-trip each
coordinate through binary16 before restoring world XY.

For the first RockGrass patch, decoded LAND `0000A772` has density grid
`[0,0,0; 0,0,0; 0,0,0.4]`. Seed `0xFFFFFFE4` first accepts column 7, row 5 at
density `0.13125`, threshold 4300, density draw 1378, and XY draws 355425332 and
1799048638. The standalone result is packed `(8416,-8020)` and world
`(8416,-57172)`, matching the captured candidate exactly.

**Consequence:** the primary texture-to-accepted-XY prefix no longer requires
Skyrim. Primary LAND height/normal/color, missing-VCLR behavior, slope, water
gates, accepted-tail arithmetic, and complete 16-word composition are also
standalone. Remaining work begins at effective neighbor/fallback surface
selection, unsupported fallbacks, orchestration/order, and production patch
construction rather than an invented candidate distribution. The container
framing itself is resolved in F-048.

## F-047 - Slope and water constraints are deterministic standalone math

**Status:** Confirmed for Skyrim `1.6.1170.0` by the complete candidate and
caller bodies, bounded runtime table/initializer capture, exact 512-value
reconstruction, public `TESGrass` layout, and standalone tests

The caller copies `TESGrass::GetDistanceFromWaterLevel`,
`GetUnderwaterState`, `GetMinSlopeDegrees`, and `GetMaxSlopeDegrees` directly
into candidate-context offsets `+0x30..+0x40`. Public states 0 through 5 select
the six decoded branches below, where `W` is water level and `D` is distance;
states 6 and 7 skip this height filter:

```text
0 AboveOnlyAtLeast: Z >= W-D
1 AboveOnlyAtMost:  W <= Z <= W+D
2 BelowOnlyAtLeast: Z <= W-D
3 BelowOnlyAtMost:  W-D <= Z <= W
4 BothAtLeast:      Z <= W-D or Z >= W+D
5 BothAtMost:       W-D <= Z <= W+D
6/7:                no candidate-height rejection here
```

Slope degrees are multiplied by float `1.422222137451171875`, truncated, and
masked to 512 entries. The table is not a host `std::cos` call: Skyrim builds it
once from a float angle accumulator stepped by `0x3C490FDB`, then uses its
paired sine/cosine range reduction and polynomial. The standalone initializer
reproduces all 512 captured float bit patterns, including accumulated drift.
Normal Z is accepted inclusively between the cosine of maximum slope and the
cosine of minimum slope. The captured 0-to-40-degree form uses lower value
`0x3F45E407`; normal Z `0.998429006` passes.

**Consequence:** the compiler can enforce these constraints without Skyrim and
without embedding the captured table. Strict floating-point contraction is
disabled so the documented operation order remains stable across builds.

## F-048 - CGID is a packed type/patch/instance stream

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded native reader/writer
bodies, a private stock fixture, byte-exact standalone round trip, and an
independent published cache corpus

The file begins with a grass-type count. Each type stores a NUL-inclusive model
path, GRAS wave period, runtime FormID, three grass flag bytes, and patch count.
Each packed patch stores center and half-extents, a raw instance auxiliary,
instance count, halfword stride, and `count*stride` little-endian words. Current
files use stride 16, matching the confirmed 32-byte instance payload.

The private Tamriel fixture is 250,410 bytes with 7 types, 29 patches, and 7,781
instances. `OfflineGrassCore 0.1.6` consumes it to exact EOF and re-encodes every
byte identically. Its strict reader also accepted 128 independent files; the 14
rejections were each two valid documents concatenated and are intentionally
reported as trailing data.

The cache leaf name is independently fixed as
`{WRLD EDID}x{X:04}y{Y:04}.cgid`: the native fixture uses
`Tamrielx0002y-014.cgid`, while NGIO uses the same minimum-width coordinate
format and intercepts `.gid` as `.cgid`. The standalone builder preserves wider
signed int32 values and rejects EDIDs containing traversal/path syntax or
control bytes before a filesystem path can be formed.

The native path constructs `instance_aux` as geometry member `+0x178` times the
patch instance count with wrapping 32-bit arithmetic. F-052 establishes that
this is the instance-group triangle-total slot and that Skyrim's grass
conversion constructor leaves its per-mesh factor uninitialized. The codec
preserves existing bytes losslessly; a new writer policy remains pending.

**Consequence:** cache framing, exact size arithmetic, and full/light runtime
FormID encoding no longer require Skyrim. Production generation remains gated
by complete placement, ordering, and confirmed construction of all patch fields.

## F-050 - The accepted-instance tail is exact standalone float math

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded candidate-tail code,
captured RNG draws, pre-pack floats, committed words, and standalone tests

After acceptance, word 3 begins with ordered terrain color
`(R*0.31 + G*0.37) + B*0.32`. A full-width random draw `d` produces
`((float(d)*2^-33 - 0.25)*colorRange) + (1-colorRange)`. The product is clamped
to zero below and `0.99` at or above one. The first white sample and draw
`3329281601` produce `0.91375792` and half word `0x3B4F` exactly.

Rotation always consumes the next draw. Skyrim uses
`s=float(d)*2^-31-1` and positive `c=sqrt(1-s*s)`, not a uniform random angle.
The default serialized matrix is `[s,-c,0, 0,c,s, 0,1,0]`. Fit-to-slope chooses
a provisional tangent from the least absolute normal component (ties X then Y),
normalizes above epsilon `1e-6`, constructs the second basis as
`-cross(N,U)`, rotates both bases with `s/c`, and writes the engine's confirmed
nine-value permutation. The first captured normal/draw reproduces all nine
committed half words exactly.

Height always consumes the third draw and stores
`(float(d)*2^-31-1)*heightRange`; the first result packs as `0x30E5`. Fit mode
does not consume another draw. Uniform-scale and vertex-lighting flags do not
branch in this candidate body.

**Consequence:** all 16 packed instance words are structurally and
arithmetically known for an accepted primary-LAND candidate. Remaining placement
work is upstream surface/fallback selection, orchestration/order, and CGID patch
assembly rather than per-instance tail approximation.

## F-051 - Effective exterior-cell water follows land-data inheritance

**Status:** Confirmed by pinned CommonLibSSE-NG source, Mutagen/xEdit schemas,
focused standalone tests, and a complete stock two-plugin plan

`TESObjectCELL::GetExteriorWaterHeight` returns negative FLT_MAX when DATA lacks
`HasWater` or contains `IsInteriorCell`. Otherwise it returns XCLW only when the
float is strictly below `2147483600.0f` (`0x4F000000` after float rounding).
Absent XCLW, maximum-float `Default`, NaN, and any other value failing that
comparison fall back to the owning WRLD.
If that pointer is null, the CELL function returns negative FLT_MAX; the
offline result preserves that value while additionally reporting
`missing-worldspace`.

`TESWorldSpace::GetDefaultWaterHeight` then follows `parentWorld` while the
current WRLD has PNAM bit 0 `kUseLandData`, finally returning that WRLD's DNAM
water height. It does not test the separately named bit 3 `kUseWaterData`.
Tests cover both bits independently and a multi-level chain.

The offline graph adds explicit statuses for input states the pointer-based
runtime function cannot safely represent: missing CELL DATA, worldspace,
parent, or DNAM, plus parent cycles. Valid-path arithmetic and comparisons are
unchanged. The `Skyrim.esm` plus `Update.esm` plan resolves 689 literal CELL
heights, 14,955 WRLD/default heights, and 4 no-water cells across all 15,648
jobs, with zero unsupported statuses.

**Consequence:** CELL water-state filtering can now receive the same effective
height selected by the runtime path without launching Skyrim. CLI events retain
raw flags/heights, raw and resolved parent provenance, effective height, status,
and source WRLD so modlist-specific failures remain diagnosable.

## F-052 - Skyrim emits grass group triangle totals from an uninitialized member

**Status:** Confirmed for Skyrim `1.6.1170.0` by the loaded grass-type loader,
conversion constructor, geometry-copy helper, ordinary constructor, group
builder, and visible-triangle virtual; pinned record/NIF schemas independently
exclude an asset field with the captured value

Address Library ID `15383` allocates a 0x1A0-byte
`BSMultiStreamInstanceTriShape` and calls ID `76314` with the loaded stock
`BSTriShape`. ID `76314` constructs the instance-group array and initializes
neighboring derived members but never writes `+0x178`. Its ID `70649` copy helper
copies the NIF-backed `BSTriShape` triangle and vertex counts only between the
base halfwords at `+0x158/+0x15A`. In contrast, ordinary constructor ID `76313`
explicitly zeros the qword beginning at `+0x178`.

ID `76323` later reads the untouched `+0x178` dword, multiplies it by group
instance count with 32-bit wrapping, and stores it at `InstanceGroup +0x48`.
That exactly explains the private RockGrass factor `0x029D029C` and all of its
patch values, including `404 * 0x029D029C = 0x1FC81E30`. The same fixture's
other types retained zero. The stock Rock NIF itself contains one `BSTriShape`
with 54 triangles and 47 vertices, and does not contain the factor bytes.

The pinned CommonLib commit names the source member only `unk178`. A newer
CommonLib commit `c995197d85a2d91547548978e91c79913264077a`, inspected solely as
corroborating reverse-engineering, labels it `meshTriCount`, labels group
`+0x48` as `triCount`, and defines the serialized 36-byte `GroupHeader` field as
`triCount`. Loaded code independently establishes the data flow: the visible
triangle-count virtual sums this group field, while `AddGroup` sizes the
instance buffer from instance count and stride instead.

**Consequence:** Skyrim's emitted bytes cannot be reproduced byte-for-byte from
the modlist or NIF because they depend on allocator-provided object bytes. This
is not an asset prerequisite and does not justify emulating heap history. The
shipping policy remains deliberately unresolved: compare otherwise identical
caches using canonical zero and intended `NIF triangle count * instance count`
through native loading, visible-count accounting, and rendered output before
choosing either value.

## F-053 - CGID publication can be validated before becoming visible

**Status:** Confirmed by standalone filesystem tests

The core writes encoded bytes to an exclusively created sibling temporary file,
flushes and closes it, then rereads it as a regular file. Publication requires
exact staged-byte equality, strict decode to EOF, exact `MeasureCgid`, a
byte-identical semantic round trip, and equality with a fresh encoding of the
expected document. A failure at any step removes the temporary and leaves an
existing final file unchanged or an absent final file absent.

Create mode atomically refuses an existing final path. Explicit replace mode
atomically replaces only a regular destination. Directories, symlinks, and
other non-regular destination types are rejected and never removed.

**Consequence:** completed cache bytes cannot become visible under their final
name before structural and byte-exact validation. Placement accuracy remains a
separate prerequisite; safe delivery does not promote incomplete generation
logic to production status.

## F-054 - The grass texture threshold is an ordinary INI setting with default zero

**Status:** Confirmed for Skyrim `1.6.1170.0` by the loaded density builder,
stock executable data, the pinned Address Library, and pinned CommonLib layout

The loaded ID `18758` builder reads float RVA `0x1FD88C0`, clamps it to at least
zero, and replaces inputs above one with `0.9f`. In the stock executable, that
RVA is the `+0x8` data member of a 0x18-byte setting object beginning at
`0x1FD88B8`. Its compiled data is zero and its `+0x10` name pointer resolves to
the exact string `fTexturePctThreshold:Grass`.

The object's vtable is RVA `0x1775178`. The audited Address Library maps that
address to ID `187079`, which pinned CommonLib names
`SettingT<INISettingCollection>`. The separate
`SettingT<INIPrefSettingCollection>` vtable resolves to `0x1777928`, excluding
the preferences collection. The public setting is therefore exactly
`[Grass] fTexturePctThreshold`, with compiled default `0.0f`, through the
ordinary INI collection rather than a GMST or SkyrimPrefs setting.

**Consequence:** the offline core can expose the exact key, section, and default
without hard-coding an alias or requiring Skyrim. The remaining configuration
unknown is only `Skyrim.ini` versus `SkyrimCustom.ini` precedence; production
input resolution must not guess it before the sentinel experiment.

## F-055 - Primary flags-5 surface composition uses one LAND descriptor

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded IDs `18754`,
`18772`, `18774`, `18793`, `18794`, and `18795`, runtime captures, the
missing-VCLR loaded plane, and standalone regression tests

The grass caller supplies flags `5` to ID `18754`. Descriptor offsets `+0x40`,
`+0x44`, and `+0x48` are the three ordered triangle vertex positions; all three
feed ID `18793` for checkerboard triangle height. This corrects the provisional
interpretation that they selected separate surface outputs. Offset `+0x3C` is
the nearest selected vertex and feeds both ID `18794` for normalized VNML and
ID `18795` for VCLR. ID `18772` copies that selected VNML into both normal
outputs. Missing decoded VCLR is opaque white, as independently established by
the loaded all-`0xFF` color plane.

The pure `ComposePrimaryLandscapeSurface` helper builds one descriptor and
returns a structured result containing height, both normals, color, fallback
provenance, and explicit status. Missing VHGT and VNML are errors. The exact
inclusive maximum remains on the owning LAND. A position beyond that extent is
reported as outside the owning LAND; it is never silently clamped.

Complete ID `18774` confirms the neighboring flags-5 normal path. Flag bit `1`
materializes the selected `+0x3C` vertex XY at `+0x30/+0x34`; ID `18774`
recognizes that exact pair, samples the selected VNML through ID `18794`, and
copies it to both outputs before the generic interpolation branches. The pure
owning-first normal resolver therefore preserves the inclusive maximum and then
floor-selects only an explicitly supplied neighbor LAND. Missing/non-LAND
neighbors remain explicit failures.

**Consequence:** confirmed primary grass composition and cross-cell flags-5
normal selection no longer require Skyrim. The primary height/color helper
remains owning-only, keeping record lookup and broader fallback orchestration
outside this accuracy-critical primitive.

## F-056 - CGID groups are quadrant flushes split by mesh index capacity

**Status:** Confirmed for Skyrim `1.6.1170.0` by loaded IDs `15372`, `15383`,
`15385`, `76318`-`76320`, `76323`, and `77298`, the pinned NGIO patch source,
the private stock fixture, and standalone regression tests

Caller ID `15372` calls ID `15383` at RVA `0x201905`; ID `15382` is the
preceding density/interpolation predicate and is only the established end
boundary of candidate ID `15381`. ID `15383` creates or retrieves the grass
shape. The caller appends a dynamic type entry on that shape pointer's first
encounter, before candidate acceptance. ID `18758` supplies at most sixteen
parameters per spatial patch in base-list then numbered-layer `0..5` order.

Accepted records accumulate per type across all 64 Y-inner/X-outer spatial
patches of a quadrant. The caller flushes every active type only after the
quadrant, then advances through quadrants `0..3`. `DoneAddingInstances` splits
the staged records into sequential capacity-sized chunks and appends their
group indices. Thus a CGID patch is a geometry group, not a one-to-one LAND
patch: it can cross spatial-patch boundaries but cannot cross a quadrant flush.
Zero accepted records produce no group, while the already-created type remains
serializable with zero patches.

ID `77298` returns the smaller of `floor(65535/(triangleCount*3))` and
`floor(65535/vertexCount)`, using source `BSTriShape +0x158/+0x15A`. RockGrass's
54 triangles and 47 vertices give 404. The fixture's 923 first-quadrant Rock
instances split exactly `404/404/115`; all four quadrant totals explain all
nine Rock patches.

For every chunk, ID `76323` restores the shape's block origin on X/Y, scans
decoded XYZ, expands each lower/upper bound by the universal `30.0f` passed by
ID `76320`, and stores center plus half extent. Every one of the fixture's 29
groups matches those bounds exactly. The standalone
`BuildCgidPatchesForFlushedBatch` helper preserves input order, performs the
same capacity split and ordered float construction, emits no empty group, and
computes the wrapping auxiliary per chunk. `ComputeCgidGroupCapacity` reproduces
ID `77298` and rejects the engine's divide-by-zero mesh inputs explicitly.

Pinned NGIO-NG `src/Hooks.cpp:340-382` selects a duplicate shape once current
staging reaches 128 KiB and NOPs ID `15385 + 0x68` so the hash map accepts the
duplicate key. Such a new shape becomes another type entry at its first
traversal occurrence; the mesh-derived group capacity itself is unchanged.

**Consequence:** type insertion order, quadrant flush boundaries, sequential
group splitting, bounds, empty-group behavior, and the group-capacity formula
are standalone. Complete surface placement and the deterministic triangle-total
writer policy remain separate production gates.

## F-057 - LAND grass parameters follow fixed effective slots and ordered GNAM links

**Status:** Confirmed for Skyrim `1.6.1170.0` by complete loaded IDs `18703`,
`18758`, `18842`, and `18845`, caller ID `15372`, the private stock fixture, and
standalone regression tests

The LAND loader parses the winning record in subrecord order but does not retain
that order as placement order. BTXT writes `defQuadTextures[quadrant]` and ATXT
writes `quadTextures[quadrant][layer]`; a later subrecord for the same fixed slot
overwrites the earlier pointer. The runtime clamps an ATXT layer above five and
marks the record bad. The standalone effective-layout builder rejects that
malformed input rather than silently changing it.

For every patch anchor, ID `18758` visits the current quadrant's base texture,
then alpha slots zero through five. ID `18842` appends each non-null repeated
LTEX GNAM to the tail of `TESLandTexture::textureGrassList`; ID `18845` returns
that list at offset `+0x40`. Duplicate GNAM links therefore remain in source
order. An alpha slot is skipped unless at least one byte in its 3x3 anchor
sample is greater than `25`; equality is inactive.

The builder uses one 16-entry array across all seven possible texture slots. Its
per-texture counter starts at zero and stops only when `localCount > setting`,
so value two admits three non-null links. The total-cap test runs first and
stops all later links once 16 parameters exist.
`SelectLandscapeGrassLinksForAnchor` reproduces that order and check order. Each
result retains the GRAS FormKey, null-for-base or alpha-slot provenance, and its
original GNAM ordinal, so duplicate occurrences are not collapsed and their
different density-grid sources remain recoverable.

Compile planning now resolves only effective fixed texture slots, composes them
with the confirmed quadrant/X/Y 256-anchor traversal, and reports overwritten
declarations, inactive-alpha links, selected parameter occurrences, and both
cap categories. Its worldspace/Y/X job sort is explicitly labeled a
deterministic offline scheduling policy; it is not claimed as Skyrim's native
multi-job order.

Missing nonzero texture FormIDs are fixed-slot null writes, not load failures or
ATXT defaults. Loaded ID `18703` stores the resolved/cast BTXT or ATXT pointer
even when null, diagnoses it, and continues to a successful LAND return; only a
literal ATXT FormID zero selects the global default pointer. Loaded ID `18758`
tests each base/alpha slot for null before ID `18845`, GNAM traversal, and local
or total parameter counts. Thus the 101 official references to nonexistent
`skyrim.esm:000844` are safely absent for placement while remaining visible
diagnostics. Their declarations still participate in last-write order so an
unresolved later declaration correctly erases an earlier valid slot.

**Consequence:** raw LAND subrecord vectors, sorted maps, and distinct-type sets
must not drive placement. The selector is a generation-ready ordered input seam;
surface composition and native cross-job RNG interleaving remain separate.

## F-058 - Asset resolution uses canonical virtual keys and explicit source order

**Status:** Confirmed as the standalone core boundary by focused cross-platform
normalization, in-memory, and temporary loose-directory tests

GRAS MODL paths are normalized before filesystem access to a slash-separated,
ASCII-case-folded key below `meshes/`. Absolute and drive paths, traversal,
empty components, control bytes, invalid drive syntax, and the bare virtual
root fail before a provider runs. The original GRAS model string remains
unchanged for later CGID metadata; normalization is an asset-lookup operation.

Providers return bytes together with source kind, caller-supplied source name,
and the exact source-relative location. Ordered resolution is first-wins, a
clean miss advances to the next provider, and a provider error stops resolution
instead of silently selecting a lower layer. The loose provider snapshots only
the direct `meshes` tree, does not follow symlinks, and reports host paths that
collide under the canonical case fold.

**Consequence:** BSA, MO2/Vortex, and NIF adapters can be added without changing
path safety or precedence semantics. F-059 now supplies the bounded BSA-v105
reader; the caller still needs an authoritative source order and a NIF metadata
adapter.

## F-059 - Named Skyrim SE BSA entries share the ordered asset boundary

**Status:** Confirmed by pinned BSA format sources and project-authored v105
archive regression fixtures

Skyrim SE version-105 BSAs store a 36-byte header, 24-byte folder records,
byte-length-prefixed folder names, 16-byte file records, and one ordered
NUL-terminated filename per file record. The standalone source validates those
tables and their declared totals before exposing any entry. Only named paths
below `meshes/` enter the canonical case-folded index, and collisions fail the
whole source instead of choosing a host-dependent winner.

Effective compression is the archive default XOR file size bit 30. Stored size
excludes that flag but includes any embedded-name prefix and, for compressed
files, the four-byte decoded-size word. Embedded names are bounded,
NUL-terminated, and skipped. Uncompressed payloads are returned byte-exactly.
Compressed payloads use an LZ4 frame and must decode to the declared size under
the configured allocation ceiling.

LZ4 is optional at compile time but never selected from an unpinned system
fallback. The offline manifest pins vcpkg and LZ4 `1.10.0`; a build without that
target indexes the same archive but returns a terminal unsupported error when a
compressed winning entry is requested.

A bounded private stock check independently exercised both outcomes. The normal
build resolved RockGrass in `Meshes1` and returned the designed unsupported
status with zero bytes. A temporary build using signature-verified matching LZ4
1.10.0 headers/runtime decoded the same entry wholly in memory to 2,501 bytes;
its SHA-256 exactly matches the independently recorded NIF asset. The check
extracted and retained nothing.

**Consequence:** base-game and mod BSA bytes no longer require extraction before
the NIF adapter. The compiler still needs a caller-supplied authoritative loose
and archive order, and exact NIF root-child geometry metadata remains the next
asset gate.

## F-060 - Offline base-LAND placement reproduces the captured CGID payload

**Status:** Confirmed for the primary owning-LAND path by the loaded
Skyrim `1.6.1170.0` call chain, focused standalone tests, the full stock
Skyrim-plus-Update corpus, and a byte-order digest comparison with the private
Tamriel fixture

`CompileBaseLandCell` composes the closed runtime path in its native order:
one wrapping coordinate-product RNG seed; quadrant/X/Y anchor traversal;
base then alpha-slot/GNAM parameter selection; candidate column then row;
density, X, and Y draws; cached primary LAND flags-5 surface composition;
water then slope rejection; and lighting, rotation, then height draws for each
accepted 16-word record. Type encounters and every parameter-call boundary are
retained even when their accepted vector is empty.

The core deliberately returns lossless logical parameter batches rather than
premature CGID types. Stock `AddInstances` would atomically drop a batch that
reaches its strict 256 KiB staging limit, while NGIO creates duplicate
shape-backed types after 128 KiB. Asset resolution and shape identity are
therefore required before choosing the NGIO split; a successful logical result
never hides discarded instances.

The opt-in two-plugin run visited 88,939,406 candidates and accepted 13,600,394
instances across all 15,648 ready cells in about five seconds. The 101 malformed
official LTEX references remain counted across 37 cells but follow Skyrim's
confirmed last-write-null and no-parameter behavior. For Tamriel cell
`(2,-14)`, LAND `Skyrim.esm:00A772`, it produced 7,781 instances in the exact
seven-type order. Per-type totals are `2707,1652,1235,839,265,826,257`, and the
Rock quadrant totals are `923,942,775,67`. A defined little-endian FNV-1a pass
over each logical type's packed words equals the same pass over the decoded
fixture patches for all seven types. This proves packed payload content and
order equality; the digest is a regression diagnostic, not a cryptographic
authenticity claim.

The five-base-master run made 52,179 of 52,183 cells ready. Four Soul Cairn LAND records have
selected grass candidates but no VHGT and stop with explicit
`missing-height-data`; none are flattened or silently skipped. Final CGID
publication remains gated by archived NIF metadata, NGIO duplicate-type
inputs, validation of duplicate hash traversal on a dense fixture, and the
triangle-total compatibility experiment. A pure assembler now covers the
deterministic first-created-shape policy: explicit mesh counts, NGIO's 128 KiB
duplicate threshold, lossless 256 KiB append rejection, exact capacity chunks,
quadrant flushes, bounds, and an explicitly requested canonical-zero total.

## F-061 - Soul Cairn missing-VHGT surface is an initialized-data question

**Status:** Confirmed for the four winning records, the ID `13344`/`18754`/
`18763` control-flow boundary, and the complete ID `18788` initializer plus
its bounded direct initialization callees

The five-base-master placement pass isolates exactly four
`missing-height-data` cells in Dawnguard WRLD `001408`, EDID
`DLC01SoulCairn`:

| Cell coordinates | Winning CELL | Winning LAND | LAND layers |
| --- | --- | --- | ---: |
| `(7,8)` | `Dawnguard.esm:0127C4` | `Dawnguard.esm:00C0D9` | 3 |
| `(8,8)` | `Dawnguard.esm:0127C3` | `Dawnguard.esm:00C143` | 2 |
| `(9,8)` | `Dawnguard.esm:01270E` | `Dawnguard.esm:00C0CD` | 6 |
| `(9,9)` | `Dawnguard.esm:012706` | `Dawnguard.esm:00C0CE` | 2 |

**Confirmed record evidence:** all four LAND records have `DATA=0x1C`, one or
more texture layers, and no VHGT, VNML, or VCLR. Pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` identifies bit `0x001` as
`Has Vertex Normals/Height Map`, bit `0x004` as `Has Layers`, and bit `0x010`
as `Auto-Calc Normals` at `Core/wbDefinitionsTES5.pas:7888-7902`. These are
therefore intentional auto-normal records with the height/normal-present bit
clear, not truncated VHGT data. HearthFires and Dragonborn do not master
Dawnguard, so neither can override these Dawnguard forms.

Soul Cairn's winning WRLD has explicit DNAM `(land=0.0f, water=-10000.0f)`,
WNAM `Skyrim.esm:00003C`, and PNAM `0x0004`. Bit `0x0001` `kUseLandData` is
clear, so the local `0.0f` is its effective land default. Pinned xEdit labels
the two DNAM floats at `Core/wbDefinitionsCommon.pas:9723-9734`; pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`
places `defaultLandHeight` at `TESWorldSpace+0x210` in
`include/RE/T/TESWorldSpace.h:200-221`.

**Confirmed runtime boundary:** complete loaded ID `13344` floor-selects the
exterior CELL at the queried world XY, obtains that CELL's LAND, and tail-calls
ID `18763`. Complete ID `18754`, called by ID `18763`, requires non-null
`loadedData` and inclusive LAND XY extents but never tests OBJ_LAND bit
`0x001`. An in-bounds query on one of these records therefore succeeds the
descriptor. ID `18763` then reads three values from the owning LAND's inline
height plane and adds `LoadedLandData+0x49C0`; it reaches its explicit WRLD
default-land-height branch only when descriptor construction fails. Pinned
CommonLibSSE-NG defines the inline arrays and offsets at
`include/RE/T/TESObjectLAND.h:62-82`.

Consequently, borrowing an arbitrary neighboring LAND is not exact. Several
adjacent Soul Cairn records also omit VHGT/VNML, including LAND `00C0CB`,
`00C0CC`, `00C0DA`, and `00C148`; other surrounding LANDs have their own
height maps. The wrapper selects a neighbor only because the queried XY floors
to that neighbor's CELL, not as a missing-VHGT recovery rule.

**Confirmed initializer:** complete ID `18703` calls ID `18788` at RVA
`0x2ACF00` before it parses DATA or VHGT. The isolated `GrassOracle 0.3.42`
capture used the private Address Library copy with SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452` and
bounded ID `18788` through ID `18789` (`0x2ACF00..0x2AD0E0`, `0x1E0` bytes).
Only direct callees with complete audited bounds were added: ID 18802
(`0x2AEC50..0x2AEF00`), ID 18960 (`0x2B69F0..0x2B6A20`), ID 20483
(`0x3077A0..0x3077F0`), and the six-byte ID 109694 thunk
(`0x153CF48..0x153CF4E`). Raw bytes remain only under ignored
`captures/private/20260821T022421Z/` and `captures/private/20260821T022739Z/`.

ID 18802 explicitly initializes the `0x49D0`-byte LoadedLandData allocation,
including height extents `(+FLT_MAX,-FLT_MAX)`, the `+0x49B8` coordinate storage,
and base height `+0x49C0=0`. ID 18960 copies the parent CELL's XCLC
coordinates to `+0x49B8/+0x49BC` or zeros both. ID 18788 writes the selected
WRLD default land height to all four 289-float planes at `+0x20`, fills all
four packed-normal planes at `+0x3AD4` with `[0,0,127]`, fills all four color
planes at `+0x2D48` with white, and clears all four percent planes. ID 20483's
complete body establishes the audited WRLD default-height input path; the
pinned Soul Cairn WRLD contract supplies `0.0f`. These writes are direct
evidence, not allocator or neighbor inference.

The offline primary-LAND path now applies this exact initialization only when
the winning serialized LAND, CELL, and WRLD definitions all have canonical
Dawnguard source provenance, and only for the four pinned keys/coordinates/
layer counts and `DATA=0x1C` records with no VHGT/VNML/VCLR. The effective WRLD
must have DNAM land-height bits `0x00000000`, raw WNAM `0x0000003C`, resolved
parent `Skyrim.esm:00003C`, and PNAM flags `0x0004`. Source-plugin-encoded IDs
are compared by local ID only after these provenance and effective-state guards
pass. Winning overrides and other variants remain `missing-height-data`.

**Validation consequence:** the five-base-master compile now reports all
52,183 cells ready and zero placement failures. The four former failures
produce evidence-backed ready primary-LAND output. Every placement field for
the other 52,179 cells is unchanged against the pre-fix baseline; standard and
pinned-LZ4 runs agree on the resulting complete summary.

## F-062 - Explicit settings provenance hashes the parsed byte snapshot

**Status:** Confirmed by standalone file/SHA regression tests and emitted
schema-1 CLI output

Every explicit INI is opened once and measured through that open handle. One
bounded read requests the measured bytes plus a sentinel byte; short input and
growth/trailing input are rejected. The resulting owned byte string is both the
only parser source and the only SHA-256 source. Ordered load metadata and
`settings-input` events expose its exact byte count and lowercase digest.

The internal dependency-free SHA-256 implementation matches the standard empty
and `abc` vectors. Temporary-file tests verify caller order, path, count,
digest, the 1 MiB limit, and that rewriting a path after loading cannot change
the resolved setting or returned metadata. On Linux, `/proc/self/cmdline`
provides a deterministic zero-reported-size/nonempty-read case that proves the
sentinel rejects trailing bytes without a timing race. An empty `/dev/null`
input emitted `bytes:0` and the standard empty digest in a real plan-only CLI
run.

**Consequence:** settings provenance now identifies exactly what was parsed;
it no longer depends on a separate path inspection or post-parse reread. Native
Skyrim.ini versus SkyrimCustom.ini precedence remains a separate unverified
question.

## F-063 - SSE grass geometry counts need only a bounded root-child parser

**Status:** Confirmed for pinned serialized layouts, project-authored synthetic
fixtures, and all 25 distinct winning Skyrim-plus-Update grass models

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes the canonical SSE `20.2.0.7`, user `12`, stream `100` header and
block-size tables. Those tables allow every unrelated NIF block to be skipped.
For block-zero `NiNode` and serialization-identical stock `BSFadeNode`, the
serialized child array is reachable after the bounded `NiObjectNET`/
`NiAVObject` prefix. For inline `BSTriShape`,
`BSSubIndexTriShape`, `BSMeshLODTriShape`, and `BSDynamicTriShape`, the triangle
and vertex counts are adjacent little-endian `uint16_t` values after the common
prefix and 64-bit vertex descriptor.

The standalone `DecodeSseGrassNifGeometry` implementation follows only
`childRefs[0]`, validates the complete root and selected shape slices, and
returns explicit block index, type, and counts. It rejects legacy geometry,
alternate versions, bad references and tables, inconsistent data/particle/
subtype sizes, empty geometry, and trailing data. It does not link or copy
Nifly and does not materialize vertices or indices.

Synthetic tests reproduce all four accepted layouts, variable reference-array
offsets, nonadjacent and multiple children, full halfword count range, malformed
framing, both accepted root types, and every prefix truncation without
proprietary bytes. A private read-only BSA/LZ4 integration pass resolved all 25
distinct winning Skyrim.esm-plus-Update.esm models from `Meshes1`; every model
parsed as `BSFadeNode` with direct child-zero `BSTriShape`. RockGrass returned
54 triangles and 47 vertices. No decoded assets were extracted or retained.

**Consequence:** NIF triangle/vertex metadata parsing is no longer an
implementation prerequisite for logical CGID assembly, and the stock two-master
model set is closed. A supplied modlist still fails explicitly on unsupported
winning layouts rather than guessing.

## F-064 - Geometry catalog keeps asset priority outside NIF interpretation

**Status:** Confirmed by standalone ordered-provider integration tests

`ResolveGrassGeometryCatalog` takes unique winning GRAS FormKeys and their raw
MODL paths, then resolves them through asset sources supplied in explicit
highest-to-lowest order. It preserves request order and returns the exact
normalized virtual path, provider/archive provenance, serialized root and
selected child types, child block index, and the triangle/vertex counts needed
by `AssembleNgioLogicalCgid`.

Path rejection, clean absence, provider failure, unsupported NIF layout, and
invalid/duplicate FormKeys remain distinct results. The catalog neither
discovers a mod manager nor changes provider priority, and it never searches a
NIF scene graph after child zero.

**Consequence:** mesh-count resolution now has one parser-neutral composition
seam for loose files and BSAs. The generator CLI can consume this catalog
without coupling cache assembly to archive parsing or silently inventing asset
precedence.

## F-065 - Generation output is explicit, non-recursive, and per-file atomic

**Status:** Confirmed by standalone temporary-directory tests

The output-run boundary accepts only an explicit absolute path ending in exact
`Grass`. Existing components must be real directories, not symbolic links; the
parent must already exist, and only the final directory may be created. Reusing
an existing `Grass` directory never scans or deletes its other files or nested
directories.

Each cell name passes through the safe native filename builder and the existing
validated atomic CGID publisher. No-clobber remains the default and replacement
requires an explicit run mode. Attempted, published, failed, and published-byte
counters are returned after every attempt, allowing the CLI and a later GUI to
report real streaming progress without duplicating filesystem policy.

**Consequence:** `--generate-grass` can stream completed cells immediately into
one caller-selected directory without implicit Steam/Proton/mod-manager access
or recursive cache deletion. Symlink-aware portable validation prevents
accidental redirection; hostile concurrent path replacement remains outside the
claimed boundary.

## F-066 - Primary-LAND stock generation is oracle-exact outside the native residue word

**Status:** Confirmed by a full 15,648-cell stock generation, strict corpus
round trip, and controlled native-fixture comparison

The LZ4-enabled standalone CLI generated every Skyrim.esm-plus-Update.esm LAND
job without launching Skyrim or loading NGIO. All 27 encountered GRAS records
across 25 distinct asset paths resolved through the caller-ordered stock BSAs.
The final 0.2.0 run published 15,648 CGIDs and exactly 438,678,257 bytes in
19.70 seconds, with zero failed cells or files.
Independent strict inspection decoded and byte-round-tripped the whole corpus:
21,465 grass-type documents, 62,174 patches, and 13,600,394 instances.

The controlled Tamriel output and native fixture are both 250,410 bytes with
seven types, 29 patches, and 7,781 instances. They have identical type order and
metadata, patch/instance counts, and every packed instance word. Exactly 36
bytes differ, comprising only the nine Rock patch `instanceAux` fields. Clearing
those fields makes the files byte-identical. This is the expected deterministic
consequence of canonical zero versus Skyrim's already-proven constructor-
uninitialized triangle-total residue; it is not a placement discrepancy.

The generator performs complete semantic/filename/size preflight before output
preparation and repeats assembly before each write, comparing the SHA-256 of
the complete canonical encoding. A current populated-directory rerun reported
all 15,648 destination conflicts, attempted zero writes, and preserved the
controlled file SHA-256.

**Consequence:** the primary owning-LAND pipeline is now a functional offline
cache generator, not only a planner. It must still be labeled a bounded mode:
collision/cliff objects, the Soul Cairn missing-VHGT initializer, deeper surface
fallback, zero-type omission-versus-four-byte-file behavior, and triangle-total
consumer compatibility remain open.

## F-067 - NGIO collision is an inline, stateful pre-tail scene query

**Status:** Confirmed for Skyrim `1.6.1170.0` seam placement and pinned NGIO-NG
commit `cae68b63291b221dc79d36dc2751da35735c3ed6` source control flow; runtime
collision fixture pending

Skyrim has already completed terrain, water, and base slope acceptance at the
NGIO injection RVA `0x203E74`. NGIO then filters configured landscape textures
and collision bodies. Default phantom overlap uses the LAND save-parent CELL's
Havok world, while legacy rays and all cliff rays use the player's active CELL.
A reported cliff takes priority over ordinary collision rejection. A successful
upward relocation replaces Z and normal; an unchanged Z triggers a second query
that ignores cliff bodies.

The audited NGIO path draws no grass randomness. Density and XY draws precede
the seam, while Skyrim's lighting, rotation, and height draws follow it. A
collision rejection must therefore skip those three draws and shift the entire
subsequent global sequence. Post-generation deletion cannot be exact.

Cliff handling sets the shared `GrassParam::fitsToSlope` byte before four
support rays and does not restore it when a later support check returns the
original Z. Persistence into the recheck and later candidates is a strong
source-backed Inference awaiting the designed runtime fixture.

**Consequence:** collision belongs after slope acceptance and before packed-tail
construction. Exact mode needs distinct owner/active scenes and mutable
parameter-run state. Requested collision with missing or unsupported scene data
must fail the cell; the existing no-scene primary-LAND mode remains explicitly
bounded.

## F-068 - The collision boundary is implemented but the CLI remains terrain-only

**Status:** Confirmed by core implementation and project-authored tests

GRAS `OBND` is decoded as signed 16-bit minima followed by signed 16-bit maxima
and passed to the new post-slope/pre-tail `GrassSceneQuery`. Its accepted,
rejected, relocated, unsupported, and query-error outcomes have independent
counters. Unsupported coverage, query failures, unknown statuses, a nonfinite
height or normal, unchanged relocation height, and a normal whose squared
length differs from one by more than `0.001` all fail the cell.

Successful relocation changes height/normal before the accepted tail and
intrinsically persists fit-to-slope for the parameter run. A backend may also
set that state on a rejected result, preserving the audited false-cliff seam.
The CLI deliberately emits `scene_query_mode:"primary-terrain-only"`, supplies
no backend, and emits zero for all six scene counters.

**Consequence:** collision backends can now be added without changing candidate
or RNG orchestration, but current CLI output still makes no NGIO collision
compatibility claim.

## F-069 - Winning placed references are inventory-ready, not scene-ready

**Status:** Confirmed by schema-pinned decoding, project-authored tests, and a
Skyrim.esm-plus-Update.esm inventory

The standalone scanner now preserves CELL child groups 8, 9, and 10, while the
REFR/ACHR decoder retains required base/transform data, optional scale,
enable-parent, gameplay owner/rank, flags, and physical WRLD/CELL provenance.
The winning inventory resolves all FormIDs in source-plugin context and keeps
deleted, malformed, unresolved, missing/deleted-base, and invalid-base cases
distinct.
Physical WRLD/CELL links are now resolved and live-type validated before NAME
base classification. Consequently every missing-, deleted-, or invalid-base
entry has already established normalized physical-owner provenance; an owner
fault takes fail-closed precedence. Each entry also retains its opaque compact
winning-record identity for later index construction.

The stock inventory contains 713,023 winners: 712,929 decoded active entries,
93 deleted tombstones, and one invalid-base-type entry. The lone exception is
Skyrim.esm REFR `000A9D18`, whose base is SPEL `0004D3F8` despite SPEL being
outside xEdit's REFR base set. All other malformed/unresolved/base-failure
counters are zero. Persistent flags and group-8 placement both total 41,488;
group 9 totals 671,535, while group 10 and missing-group both total zero.

**Consequence:** collision work now has a lossless winning plugin-data input,
but it must not treat that vector as the runtime Havok scene. Enable-parent
evaluation, RNAM/large-reference merging, loaded-cell attachment, NIF collision
bodies, and deterministic hit order remain separate blockers.

## F-070 - WRLD RNAM is losslessly decodable before runtime merge

**Status:** Confirmed by pinned schemas, project-authored tests, and a
Skyrim.esm-plus-Update.esm raw-definition inventory

Each `RNAM` begins with signed 16-bit Y then X, followed by a 32-bit reference
count. Each eight-byte entry is a raw REFR FormID followed by signed 16-bit Y
then X for the cell containing that reference. The decoder requires an exact
`8 + count * 8` payload, preserves source plugin/record/subrecord ordinals, and
does not resolve FormIDs. Repeated grid blocks, repeated FormIDs, and repeated
exact tuples are retained in original order and labeled on later occurrences;
none is silently collapsed.

Across raw source definitions, Skyrim.esm has 37 WRLDs, 36 with RNAM, 11,105
blocks, and 193,424 entries. Update.esm has 13 WRLDs, four with RNAM, 228 blocks,
and 506 entries. Neither plugin has a repeated grid block within one definition.
Later repeated FormID occurrences total 152,723 and 374 respectively; repeated
exact `(outer grid, FormID, containing cell)` occurrences total 24,610 and 73.
These deliberately are not merged load-order counts.

**Consequence:** an immutable raw input for future large-reference work is now
available. CommonLib identifies full runtime-merged and filtered maps, but the
winning/override merge order, moved-reference treatment, enable state, and
loaded-cell attachment remain unimplemented and must not be inferred from this
decoder or from xEdit's LOD tooling.

## F-071 - Scene queries are cell-bound and payload FormIDs fail closed

**Status:** Confirmed implementation policy with project-authored tests and an
unchanged stock two-master regression

A collision query now exposes an explicit WRLD FormKey, CELL FormKey, and CELL
coordinates. `CompileBaseLandCell` validates that binding before candidate
work, preventing the same coordinates in 34 overlapping stock worldspaces from
selecting an ambiguous global scene. Candidate grass identity is passed as a
non-owning pointer rather than copying its plugin-name string for every query.

FormID policies are split by role. Record-header resolution retains the pinned
current-plugin fallback used by injected records. Nonzero payload references
instead reject full or small indices outside the source plugin's corresponding
master/current context. This is a conservative malformed-payload policy; exact
Skyrim tolerance of an out-of-range payload link is not claimed. Valid stock
reference inventory and base-LAND counts remain unchanged.

**Consequence:** a future query must be bound once per resolved WRLD/CELL and
cannot infer scene identity from world coordinates. Malformed payload indices
cannot alias an unrelated current-plugin FormKey silently.

## F-072 - Placed bases require schema-gated model decoding

**Status:** Confirmed by pinned schemas, project-authored tests, and a read-only
Skyrim.esm-plus-Update.esm inventory

xEdit permits 27 record types as REFR bases. Exactly 23 of them use the common
optional generic `MODL` schema: `ACTI ADDN ALCH AMMO APPA ARTO BOOK CONT DOOR
FLOR FURN IDLM INGR KEYM LIGH MISC MSTT SCRL SLGM STAT TACT TREE WEAP`.
`ARMO` instead uses `MOD2`/`MOD4` world models and later reuses `MODL` for
four-byte ARMA links; `ASPC`, `SOUN`, and `TXST` have no generic model; `NPC_`
is the separate ACHR composite-actor base. All supported definitions share one
required 12-byte signed `OBND` containing minima then maxima.

The core now classifies these schemas before reading model fields, strictly
decodes only the 23 generic optional paths, and preserves every special,
malformed, unsupported, missing, or deleted outcome. Its base inventory
deduplicates resolved FormKeys in first-reference order while retaining the
winning plugin/record and reference-count provenance.

The stock inventory requested 713,023 reference entries, skipped 93 without a
resolved base, and produced 15,970 unique bases: 12,185 decoded generic models,
822 generic records without `MODL`, 233 ARMO schemas, 262 no-model schemas,
2,467 NPC_ schemas, and the known single unsupported SPEL base. All
missing/deleted winner and malformed payload/bounds/model counters were zero.

Across all five official base masters the same boundary produced 19,684 unique
bases: 15,031 decoded models, 1,014 absent generic models, 300 ARMO, 318
no-model, 3,019 NPC_, one unsupported SPEL, and one deleted winning base. The
deleted FormKey `skyrim.esm:000BD6A5` is referenced once by REFR `0010C5CD` and
is retained as a failure, not silently substituted.

**Consequence:** generic static-like models can proceed to ordered asset lookup
without misreading ARMO armature links as filenames. Armor, actor, no-model,
absent-model, and unsupported definitions remain explicit collision-scene
policy boundaries rather than guessed geometry.

## F-073 - Winning-record lookups do not require a plugin string per entry

**Status:** Confirmed by core layout assertions and project-authored tests

The immutable `WinningRecordIndex` interns each exact canonical plugin name once
and stores a winner as five 32-bit values: plugin-name ordinal, local FormID,
type, source plugin/deleted bit, and source record index. The row is exactly 20
bytes. Construction validates all source indices and deletion flags, rejects
empty plugin names and duplicate FormKeys, then exposes deterministic sorted
iteration plus missing/live/deleted and live-type lookup.

A 100,000-winner, ten-plugin synthetic benchmark owned 2,000,672 estimated bytes
inside the completed index, built in 7 ms, and completed 100,000 lookups in 3
ms on the documented Release host. Timing is informational; exact row width,
one owned string per plugin, validation behavior, and complete lookup coverage
are enforced by tests.

The diagnostic scanner now shares one completed index across placed-reference
and base-object validation and releases its wide winner vector before building
the reference inventory. Stock two-master counts are unchanged; final peak RSS
is 725,080 KiB, down from the earlier approximately 819 MiB diagnostic.
Resolver-bound construction also verifies each source record's resolved FormKey
and carries an exact normalized context descriptor. Shared inventory calls
reject a resolver whose descriptor differs, even when plugin counts match.
Every successful lookup also returns an opaque 32-bit dense identity for its
canonical sorted row; missing lookups return no identity. The identity can be
stored in later compact scene rows without copying a plugin string and resolves
back only through the owning immutable index.

**Consequence:** later physical-scene construction can share the same compact read-only
winner/type oracle rather than allocating another FormKey string per record.
This changes storage and lookup only; it supplies no runtime attachment,
enabled-state, model, collision-body, or Havok-order semantics.

## F-074 - Runtime large-reference membership accumulates then filters RNAM

**Status:** Confirmed membership/filter intent from pinned runtime structures;
exact order and attachment timing remain unknown

Skyrim's `BGSLargeRefData` retains a full outer-cell map, a FormID-to-containing-
cell map, and a filtered map used during CELL attachment. The filtered map
collapses duplicates and removes occurrences whose outer grid differs from the
serialized containing cell. It is therefore incorrect to treat only the normal
winning WRLD definition as the large-reference input.

SolitudeWorld `00037EDF` provides a bounded stock corroboration: Skyrim.esm has
38 RNAM blocks/436 entries, while Update.esm repeats REFR `00037EF1` in 16 outer
cells. All 16 mirror master tuples; only outer/containing `(-14,25)` matches.
Accumulation followed by filtering retains that reference once without losing
the 420 master-only entries. Exact merge traversal, reverse-map first/last
policy, duplicate order, moved/deleted handling, and body attachment remain a
runtime-capture boundary.

**Consequence:** raw per-definition RNAM is necessary scene input, but it must
not be modeled as a later-wins WRLD field or used for offline attachment until
the remaining map/order experiment closes.

## F-075 - XESP describes an enable graph, not collision membership

**Status:** Authoring and runtime graph structures confirmed; runtime body-state
evaluation remains unknown

XESP is an eight-byte parent FormID/flags record. Bit `0x01` means opposite of
parent and `0x02` is Pop In. Skyrim constructs reciprocal runtime parent/child
handle extras, while deletion is flag `0x20` and CommonLib's disabled queries
read mutable flag `0x800`. XLKR is a separate keyword/reference table and is
not an enable edge.

NGIO evaluates none of these fields. It queries bodies already attached to the
CELL Havok world, so reproducing only xEdit's inferred parent-state XOR formula
cannot establish collision membership. Missing/deleted parents, Pop In,
chains/cycles, runtime toggles, 3D timing, and body insertion/removal require the
designed controlled fixture.

**Consequence:** an offline authoring-graph inventory may preserve and classify
XESP safely, and deleted winners may be excluded, but other references cannot
yet receive a truthful `runtimeEnabled` scene status.

## F-076 - XESP authoring topology is inventory-ready, not runtime state

**Status:** Confirmed by core implementation and project-authored tests

The immutable `EnableStateAuthoringGraph` accepts only active
`PlacedReferenceInventoryEntry::DecodedRecord()` values and validates their
kind, source provenance, and initial-disable flag against the shared compact
winning-record index. Non-decoded entries remain counted but cannot become
graph nodes.

Each node preserves its own raw flags and initial-disable declaration. Each
XESP relation retains the raw and resolved parent identities, opposite and
Pop-In bits, unknown flag bits, all three trailing bytes, winning parent type/
source/deletion provenance, and one of six target states: decoded graph node,
valid external placed type, missing, deleted, invalid type, or live REFR/ACHR
without an available decoded node. Arbitrarily deep chains and cycles are
classified iteratively with decoded-parent distance, deterministic cycle
representative, and cycle length.

The graph deliberately contains no inferred XOR result, `runtimeEnabled`, CELL
attachment, or collision inclusion field. A chain ending at a root whose
authoring flag is clear is still only authoring topology; it does not claim a
Havok body exists when NGIO queries the attached CELL.

**Consequence:** later scene indexing can consume complete, status-bearing XESP
structure without re-resolving winners or inventing enable state. Runtime
propagation, Pop-In, deleted-parent fallback, and physics insertion/removal
remain behind the controlled fixture in the focused research note.

## F-077 - Stock generic collision is dominated by compressed MOPP meshes

**Status:** Confirmed by a bounded read-only four-file stock inventory

The 12,185 decoded Skyrim.esm-plus-Update.esm generic bases select 8,141
distinct normalized model paths. Explicit Meshes1-then-Meshes0 lookup found
8,135, missed six named paths, and produced zero normalization, spelling,
archive-read, decompression, or structural NIF-framing errors. Of the found
files, 7,051 contain `bhk*` blocks.

5,540 files contain `bhkCompressedMeshShape`, its data block, and
`bhkMoppBvTreeShape` together. The two exact otherwise-minimal chains using
`bhkCollisionObject` and either `bhkRigidBody` or `bhkRigidBodyT` account for
5,372 files, 7,881 base definitions, and 310,167 placed-reference uses. The
complete inventory still contains 22 collision block types and 86 exact type-
set signatures, including convex/box/capsule/list/transform shapes, phantoms,
legacy triangle strips, and constraints.

**Consequence:** the smallest evidence-led clean-room parser should start with
validated NIF block directories, node transforms/collision references, and the
two dominant compressed-MOPP chains, while failing closed for every other
encountered signature. Prevalence does not prove runtime collision semantics;
compressed triangle decoding, MOPP behavior, filters, scene attachment, and hit
order remain separate blockers.

## F-078 - CELL DATA, XCLC, and XCLW are fail-closed singleton fields

**Status:** Confirmed by pinned schemas and project-authored tests

Pinned Mutagen `Cell.xml:21-32,71-75` represents flags, grid, and water height
as individual CELL fields. Pinned xEdit
`wbDefinitionsTES5.pas:4193-4266` independently declares one required DATA,
one grid, and one water height rather than repeatable arrays. Treating repeated
copies as last-value-wins would therefore invent an unsupported conflict rule
inside one malformed record.

`DecodeCellRecord` now rejects a second DATA, XCLC, or XCLW while preserving all
previously accepted field sizes and optional absence. Synthetic duplicate cases
for all three fields pass under the complete exact four-job build.

**Consequence:** malformed CELL records cannot silently change flags,
coordinates, or water level by subrecord order. Winning-record override behavior
between distinct CELL records remains unchanged.

## F-079 - Collision parsing can share a parser-neutral exact NIF directory

**Status:** Confirmed by pinned format sources and project-authored tests

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes canonical SSE NIF `20.2.0.7`, user `12`, stream `100` header and
table framing plus block-size traversal and the final root list. The standalone
`DecodeSseNifBlockDirectory` implementation validates conservative counts,
indices, declared string lengths, checked block extents, and exact footer
consumption before exposing immutable type/string/group/root metadata and exact
non-owning block spans.

The directory does not assume block zero or exactly one root: empty, multiple,
ordered, and repeated roots are retained. Group values are preserved as opaque
metadata rather than assigned an unverified partition meaning. Synthetic tests
cover every strict truncation prefix and malformed header, table, extent, and
footer families. The complete exact four-job build passes all 11 tests without
reading stock assets.

A separate read-only stock cross-check then passed all 8,135 found F-077 NIFs:
every production decode was `ready`, all 228,762 block views were consistent,
and the root distribution matched the earlier independent inventory exactly.

**Consequence:** node/collision decoders can now consume one validated directory
without repeating framing, but no node graph, transform, collision attachment,
body, shape, filter, compressed-mesh, MOPP, or query semantics are implied.

## F-080 - Direct physical-reference authoring facts can be compact without claiming a scene

**Status:** Confirmed by core implementation and project-authored tests

The immutable `PhysicalReferenceIndex` requires one resolver-bound winner
snapshot and the exact complete winning REFR/ACHR inventory, including deleted
tombstones. It rejects count mismatches, omitted or duplicate dense identities,
source-provenance disagreement, and a mismatched optional enable graph. Active
rows also require finite transforms, exact raw-to-normalized WRLD/CELL/NAME
links, matching source metadata, and the shared pinned-xEdit base-type gate.

Every live winning CELL receives a dense bucket. Strict DATA/XCLC/XCLW decoding
retains malformed CELLs as blockers, and duplicate `(worldspace,x,y)` tuples
block every ambiguous bucket. `LookupCell` verifies dense CELL, optional dense
WRLD, and optional coordinates together. Admitted direct declarations occupy an
exact compile-time-asserted 44-byte row and are sorted by bucket/dense reference
ID independently of inventory order. Checked `CellAt` iteration exposes that
same deterministic bucket order without permitting coordinate-only selection.

Nondecoded or rejected references become CELL-local blockers when their owner
is trustworthy and a global blocker otherwise. Group 8, group 10, XESP, and
initial-disable facts are retained but block unproven attachment or runtime
state. Because this first slice consumes no RNAM merge, every exterior bucket
with retained WRLD/XCLC identity unconditionally carries
`largeReferenceMergeUnknown`; no caller Boolean can clear it.

**Consequence:** later collision work can consume compact exact authoring rows
without repeating wide FormKeys or silently losing malformed input. The index
is not scene-ready and does not establish runtime large-reference merging,
CELL attachment, enabled state, collision bodies, filters, or Havok query order.

## F-081 - Raw RNAM occurrences can be compact without becoming a merge policy

**Status:** Confirmed by pinned schemas and project-authored tests

`LargeReferenceOccurrenceIndex` binds the raw per-definition RNAM decoder to
the same nonempty resolver snapshot as `WinningRecordIndex`. Its fixed 40-byte
definition, 28-byte block, and 36-byte occurrence rows retain every source row
in input order, including raw IDs, record flags, signed outer/containing cells,
all source ordinals, and the decoder's local duplicate flags. Live and deleted
WRLD/REFR targets retain compact dense winner identities; missing, deleted,
wrong-type, null, and out-of-source-context outcomes remain explicit rather
than being dropped.

The confirmed outer-versus-containing coordinate mismatch is a flag and
counter only. Even a marked occurrence remains in the immutable span. Repeated
FormIDs across definitions likewise remain separate; the index neither infers
new duplicate flags nor performs the still-unverified runtime accumulation and
collapse.

**Consequence:** later RNAM merge research now has a compact, snapshot-bound,
lossless occurrence input. It still cannot clear
`PhysicalReferenceBlocker::largeReferenceMergeUnknown`: merge order, duplicate
selection, moved/deleted handling, CELL attachment, and scene membership remain
behind the designed runtime experiment.

## F-082 - A common AV prefix and child-only topology form a safe relational NIF seam

**Status:** Confirmed by pinned format sources, project-authored tests, and a
bounded read-only stock cross-check

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes one canonical-SSE NiObjectNET/NiAVObject prefix for the 43
registered AV descendants and common child/effect arrays for all 19 registered
nodes. Five node layouts are exact through their suffix: `NiNode`, `NiBone`,
`BSFadeNode`, `BSLeafAnimNode`, and `BSTreeNode`. The other 14 known nodes retain
their exact prefix and child edges but report an unsupported suffix; all leaf
suffixes remain opaque.

`NifSceneGraph` derives parents and reachability only from child arrays.
Controller, extra-data, collision, effect, and tree-bone references do not form
scene edges. It rejects invalid references, non-finite/zero-scale/exactly
singular transforms, self or multi-node cycles, multiple parents, duplicate
roots, roots with parents, and known non-AV children. Unknown reachable
children/roots and reachable unsupported-node suffixes remain explicit
incomplete blockers. `RelationallyComplete()` is deliberately narrower than
asset, suffix, collision, attachment, or scene readiness.

Synthetic tests classify all 43 AV types and cover these invariants. A private
read-only run over the same 8,135 found F-077 assets returned 7,504 `ready` and
631 `incompleteUnsupportedTraversal`; all 8,135 roots decoded exactly. The 631
files expose 1,189 reachable unsupported-node suffixes across seven types and
no malformed graph status. No asset was extracted or retained.

**Consequence:** collision work now has exact local transforms and a strict
parent/reachability seam, but the seven encountered suffix families, world
transform composition, collision payloads, attachment, filters, and query order
remain fail-closed prerequisites.

## F-083 - Coordinate-ambiguous stock CELLs are persistent/ordinary role pairs

**Status:** Authoring cause confirmed by a bounded read-only stock audit;
runtime coordinate selection and attachment remain unknown

All 68 ambiguous `PhysicalReferenceIndex` buckets form 34 `(WRLD,0,0)` pairs.
Each pair contains exactly one persistent-major CELL and one ordinary CELL.
Every record strictly decodes as exterior with DATA `0x2`; scanner-derived WRLD
identity agrees with the bucket for all 68, and none is malformed. The
ambiguity is therefore valid role-distinct authoring, not an override,
scanner-context, or malformed-ownership defect.

Persistent CELLs own all 18,551 indexed group-8 declarations. Ordinary CELLs
own all 2,237 group-9 declarations; group 10 is absent. The 1,281 XESP links
remain authoring facts only. Fourteen winning LANDs point exactly to ordinary
CELL FormKeys and produce fourteen current plan jobs, but this does not prove a
general coordinate-selection rule.

**Consequence:** physical indexing must preserve both dense CELL identities and
reject coordinate-only selection for these tuples. Exact LAND ownership may be
used for its own job. Persistent attachment cannot be inferred from the major
flag and remains behind the designed runtime capture.

## F-084 - The dominant compressed-MOPP chain has an exact serialized boundary

**Status:** Confirmed from pinned serialization sources; loader conversion and
Havok runtime interpretation remain unknown

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
establishes exact canonical-SSE block layouts and reference roles for the
dominant `bhkCollisionObject` -> `bhkRigidBody`/`bhkRigidBodyT` ->
`bhkMoppBvTreeShape` -> `bhkCompressedMeshShape` ->
`bhkCompressedMeshShapeData` chain. Their bounded serialized sizes are 10,
`250 + 4*constraintCount`, `41 + dataSize`, 56, and a 54-byte fixed prefix
followed by exact counted material, transform, vertex, triangle, and chunk
sequences. Pointer/back-reference fields and child references are both encoded
as little-endian `u32`, but their traversal roles are distinct.

Several width and layout traps prevent treating those bytes as live Havok
objects. Serialized `mat16` and `mat8` elements are `u32`; the serialized
big-triangle record is 12 bytes and has no transform index; a serialized
transform is 32 bytes and has no scale; and serialized material ID precedes its
four-byte filter. Pinned CommonLib runtime declarations instead expose narrowed
material arrays, a 16-byte big triangle with transform index, a 48-byte scaled
transform, and differently arranged material/filter storage. This mismatch
confirms that native loader conversion exists, but not how it works.

**Consequence:** a clean-room decoder may expose only the exact serialized
chain, opaque MOPP bytes, source records, references, and explicit semantic
blockers. It cannot yet expose reconstructed triangles, runtime filters,
world-space bodies, Havok query results, or a scene-ready claim. The focused
[serialized-layout note](research/sse-nif-compressed-mopp-collision.md) and
[loader-conversion experiment](experiments/sse-nif-collision-loader-conversion.md)
define the bounded next seam.

## F-085 - Exact serialized collision ownership does not imply Havok semantics

**Status:** Confirmed by pinned serialization evidence, project-authored tests,
and a bounded read-only stock cross-check

`DecodeSseSerializedCollisionChain` takes one validated NIF directory and an
explicit owner index, then derives the relational graph internally so caller-
supplied cross-snapshot graph metadata cannot be mixed. The owner must be
root-reachable and its local attachment must follow the exact F-084 collision-
object, rigid-body, MOPP, compressed-shape, and compressed-data types. Pointer
and child roles stay distinct; nonnull targets are AV-type checked but nullable
pointers and target/owner inequality are preserved.

The result owns every exact serialized fixed field, reference, opaque MOPP
byte, material index, material/filter, transform, big vertex, big triangle, and
chunk vector. Strict EOF, count, aggregate storage, finite scene-use float,
Boolean, reference, cycle, and type checks fail closed. Stock proved the
compressed-shape unknown field can contain raw sentinel `0xFFFFFFFF`, so it is
retained as opaque bits instead of incorrectly normalized as a float. Nonzero
constraint, named-material, and convex-piece counts preserve the parsed chain
under precise unsupported statuses.

All serialized-ready results retain mandatory conversion, association, and
query blockers. The one-Mi top-level/MOPP, 256K nested-vector, and four-Mi
aggregate caps are conservative allocation policy, not format claims. Across
all 8,135 post-F-086 ready stock roots, 5,108 exact chains decoded, 1,844 had no
root collision attachment, and 1,183 selected an explicit alternative type at
one of three stages. No malformed, cap, or semantic-unsupported status occurred;
maximum MOPP size was 123,867 bytes.

**Consequence:** the dominant serialized chain is now safe input to a future
loader-conversion layer, but it still supplies no reconstructed triangle,
runtime filter/body, target/body association, world transform, attachment,
MOPP execution, or query.

## F-086 - Seven fixed node suffixes close stock relational NIF traversal

**Status:** Confirmed by pinned serialization evidence, project-authored tests,
and a bounded read-only stock cross-check

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
defines exact canonical-SSE suffixes for every node family reached in F-082:
three bytes for `BSBlastNode` and inherited `BSDamageStage`, eight for
`BSMultiBoundNode`, seventeen for `BSOrderedNode`, five for `BSValueNode`, two
for `NiBillboardNode`, and six for `NiSwitchNode`. Multibound culling is present
for user version `>=12`; all other subtype fields are unconditional.

`NifSceneGraph` retains these raw fields in typed per-block suffix data, rejects
strict prefixes/trailing bytes and non-finite ordered bounds, and validates the
nullable multibound reference. It preserves unknown enum/flag/Boolean/selector
values. The auxiliary multibound reference and switch scalar never become
child, parent, or reachability edges.

Synthetic tests pass under the exact four-job build. Reusing the F-085 bounded
stock harness then made all 8,135 found files graph-ready with zero incomplete
or malformed result, clearing the former 631 files and 1,189 reached suffixes.

**Consequence:** canonical serialized suffix syntax no longer blocks stock
relational traversal. Runtime child selection, range stages, billboard/value/
ordering behavior, multibound culling, world transforms, collision attachment,
and scene membership remain separate unknowns; relational completeness does
not weaken those blockers.

## F-087 - Scene-graph allocation is bounded across the whole decoded graph

**Status:** Confirmed by code inspection and project-authored adversarial tests

The former one-million-entry limit applied independently to every node
reference array. Because `NifCollisionChain` first constructs the shared
relational graph, a file containing several individually valid large arrays
could allocate far beyond the chain decoder's separate four-MiB owned-payload
budget.

`NifSceneGraph` now applies one conservative eight-MiB budget to copied type and
string metadata, block/root state, persistent parent and reachability arrays,
all counted extra/child/effect/tree-bone references, incomplete-reference rows,
and bounded traversal scratch storage. A distinct `decodedStorageLimit` status
fails before the offending allocation, while `std::bad_alloc` is translated to
an explicit `allocationFailure` result. The per-array limit remains an
additional defense and neither value is asserted to be a NIF-format maximum.

A synthetic node with three reference arrays individually below the old cap but
collectively above the graph budget now fails deterministically. The focused
scene-graph and collision-chain tests pass together, including the collision
decoder's internal graph construction.

**Consequence:** exact collision-chain decoding no longer has an unbounded
metadata-allocation path through its relational prerequisite. This is memory
hardening only; it changes no node, collision, transform, or runtime semantic
claim.

## F-088 - Ordered winning-base NIF collision assets are catalog-ready, not scene-ready

**Status:** Confirmed by project-authored synthetic fixtures and the Release
warning-as-error matrix; no proprietary asset or runtime was accessed

`BuildNifCollisionAssetCatalog` consumes caller-supplied unique winning base IDs,
model paths, and explicit ordered `AssetSource` providers. It applies the
shared canonical virtual-path policy, preserves first-request binding order,
deduplicates canonical paths, and resolves each distinct path once with first
successful-source precedence. Empty providers are valid: an empty request set
builds an empty catalog and requested paths become explicit `assetNotFound`
entries.

Each found entry retains source provenance, byte count, SHA-256, directory
status, relational graph status, root/reachable counts, and one owned result for
every root-reachable AV object that declares a serialized collision reference.
Asset and owner failures remain localized and enumerable. An unrelated
incomplete graph branch does not discard an exact local owner result. Semantic
chain blockers remain visible with retained serialized records. Checked path,
counter, storage, and aggregate-output policies fail closed on invalid input,
unsafe paths, resource limits, or allocation failure.

**Consequence:** the catalog is a reusable prerequisite for future collision
loader-conversion work and diagnostics. It does not establish triangles,
runtime Havok conversion, MOPP execution, scene membership, enable state,
physical attachment, RNAM merge, query filters/order, or collision-ready CLI,
generation, or GUI behavior. Those remain explicit unknowns under F-084 through
F-087 and ADR-0015.

See the [focused catalog note](research/sse-nif-collision-asset-catalog.md).

## F-089 - Compile-plan control parsing is reusable, but execution remains explicit

**Status:** Confirmed by project-authored parser tests, process probes, and the
Release warning-as-error matrices

`CompilePlanCli` is a parser-only boundary. It preserves the options-before-
plugin grammar, first non-option plugin boundary, explicit plugin/source
requirements, generation-implies-base-LAND behavior, generation-only policy
guards, strict typed numeric values, and exact command-line provenance. The
correctly spelled `--max-grass-types-per-texture` and compatibility
`--max-grass-types-per-texure` flags resolve to the same typed setting while
retaining the exact caller spelling. It performs no plugin, settings, asset, or
output-directory I/O.

Successful `--help`/`-h` and `--version` return human-readable control output
using the configured `OGC_VERSION`. Actual execution and execution failures
retain the existing schema-1 NDJSON framing; a malformed execution invocation
still yields one `error` object and a nonzero process result. Direct synthetic
tests cover the complete option surface, boundaries, missing/invalid values,
nonfinite threshold rejection, generation constraints, and alias precedence.

**Consequence:** the CLI control plane is directly reusable and diagnosable, but
this does not establish automatic plugin/asset discovery, collision-aware
generation, loader conversion, triangles, scene membership, physical
attachment, MOPP execution, query behavior, or GUI integration. Those remain
explicit boundaries under F-068, F-084--F-088, ADR-0006, and ADR-0015.

## F-090 - Exact resume is a deliberate offline safety policy, not native behavior

**Status:** Confirmed by project-authored temporary-directory tests and the
Release warning-as-error matrices; native Skyrim resume behavior remains unknown

`--resume-identical` is valid only with `--generate-grass` and is mutually
exclusive with `--replace-existing`. Resume preflight scans the complete
planned CGID namespace after canonical assembly and requires every existing
exact-spelling planned leaf to be a regular non-symlink file whose bytes equal
the canonical encoding. Comparison uses the known expected size and fixed-size
reads, so an untrusted existing size does not drive allocation. Missing leaves
are the only candidates for create-new publication; mismatches, read failures,
unsafe leaves, case conflicts, stale unplanned `.cgid` files, and other
preflight failures cause zero publication attempts.

The final pass repeats deterministic placement/assembly and revalidates every
preflight-identical leaf before counting it as `reused-identical`. A changed,
replaced, or disappeared candidate fails that cell and blocks the remaining
publication pass. Resume reports attempted/published/failed-write counters
separately from reused file/byte counters, and exact output bytes remain the
canonical corpus total. Existing create-new and explicit replace behavior are
unchanged.

**Controlled stock CLI evidence:** A pinned-LZ4 run over the explicit
Skyrim.esm-plus-Update.esm corpus, with `Skyrim - Meshes1.bsa` before
`Skyrim - Meshes0.bsa`, produced 15,648 files totaling 438,678,257 bytes and
the sorted-leaf manifest digest
`f11a00ebdf6b2998f20e4721472164da0e88fb0d7504abec3fe8f4f5365b9dac`. An
all-existing resume reused all 15,648 files with zero publication attempts and
the same digest. A same-size byte mismatch failed in preflight with zero
attempts and preserved the mismatched leaf; removing one leaf then produced a
successful run with 15,647 reused files and exactly one published file. A
four-worker strict inspector byte-round-tripped all 15,648 final files. This
is real offline CLI evidence only and retains the explicit primary-LAND,
canonical-zero, and native-resume-unknown boundaries.

**Consequence:** the offline generator can safely resume only from exact
canonical bytes under ADR-0013's ordinary path revalidation boundary. This does
not claim native Skyrim cache reuse, hash-only identity, overwrite-on-mismatch,
stale cleanup, rollback, transaction journaling, hostile-race-proof handles,
collision-aware generation, scene membership, or GUI behavior.

## F-091 - Direct Demand is reproducible, but the native MOPP chain is not link-complete

**Status:** Selector/catalog prerequisite and direct production entry point
**Confirmed** by project-authored tests, a pinned-LZ4 read-only stock pass, and
six controlled fresh-process captures; concrete runtime MOPP identity and
serialized-to-native conversion remain **Unknown**

`BuildNifCollisionAssetRequests` consumes the existing first-reference-ordered
winning generic-base inventory and the same immutable `WinningRecordIndex`. It
selects only decoded generic models with live winners, preserves opaque dense
winning IDs and inventory order, rejects duplicate base entries, and fails
closed on missing winners, missing decoded model data, incomplete provenance,
or plugin/record/type snapshot disagreement. It also requires every supplied
entry to have a positive reference count and strictly increasing first-
reference ordinals. Checked inventory, request, per-path, and aggregate
model-path-byte limits plus explicit allocation-failure handling bound the
retained request set. It neither canonicalizes or reads assets nor infers
collision membership; the existing catalog owns those later boundaries.

The explicit `offline_nif_collision_asset_select` diagnostic reuses the
load-order, placed-reference, base-inventory, ordered-provider, catalog, graph,
and serialized-chain APIs. Its public output contains aggregate diagnostic
counts only; an explicit ignored private manifest retains proprietary paths,
provenance, hashes, and serialized field summaries. The controlled
Skyrim.esm-plus-Update.esm run, with Meshes1 before Meshes0, produced 12,185
selected requests, 8,141 distinct assets, 8,135 decoded assets, six missing
assets, 49,175 reachable AV objects, 7,917 collision owners, and 5,722
serialized-ready owner results. Two private serialized-ready dominant-chain
inputs had distinguishing rigid-body names, MOPP sizes/hashes/offsets, and
compressed transform/chunk counts; their raw bytes were not retained publicly.

The pinned CommonLib runtime declarations establish useful types, links, and
runtime field layouts, including `bhkCollisionObject::GetRigidBody`, the
compressed-shape `data` link, the MOPP data/code fields, and the
`BSModelDB::Demand` argument/relocation contract
(`include/RE/B/bhkCollisionObject.h:30-37`,
`include/RE/B/bhkCompressedMeshShape.h:35-38`, and
`include/RE/H/hkMoppBvTreeShapeBase.h:28-35`, and
`include/RE/B/BSModelDB.h:11-14`; the relocation wrapper is
`src/RE/B/BSModelDB.cpp:5-11` at commit
`b93280e832f263dbef44e44cbe2936622a02f91a`. The project probe binds this
contract in `src/BSModelDBDemand.cpp:5-15` and schedules it only in the
opt-in collision mode. CommonLib's `NiAVObject::GetCollisionObject`
(`src/RE/N/NiAVObject.cpp:54-59`) and NGIO's query-body `GetAVObject`
(`src/Util.cpp:54-58` at commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`) remain accessor/query paths, not
loader-conversion evidence.

The six final sequential fresh-process captures used the two private
serialized-ready dominant-chain selections, three processes per input. Every
run returned `Demand` success, an unattached root (`root_parent_null`), one
collision owner, the expected wrapper/rigid type, an exact `hkpRigidBody`
vtable, and a null native world. Every root shape was present and reported
runtime `hkpShapeType::kMOPP` (`10`), but neither the pinned concrete
`hkpMoppBvTreeShape` nor its pinned `hkMoppBvTreeShapeBase` vtable matched.
The probe therefore retained no MOPP-child or compressed-mesh result and
reported `unsupported-type`. Each three-run group has an identical bounded
diagnostic digest; this repeatability does not promote a conversion mapping.

**Consequence:** the ordered winning-base/model-to-serialized-collision-chain
join is now a reproducible, diagnosable prerequisite. It does not establish
native serialized-to-runtime conversion, triangles, runtime Havok semantics,
scene membership, physical attachment, MOPP execution, filters, queries, or
query order. The smallest next experiment is an exact runtime identity or
post-processing boundary for the `kMOPP` root; a guessed RVA, vtable cast, or
hook remains prohibited.

## F-092 - The unidentified native MOPP root is an exact scaled-shape identity, not a proven layout

**Status:** Exact vtable/RTTI identity **Confirmed** by pinned source evidence,
project-authored bounded tests, and six valid fresh isolated runtime captures;
one additional repeat differed in a diagnostic flag and was excluded from
agreement. Scaled-shape layout and immediate post-processing remain
**Unknown**.

`GrassOracle 0.3.39` emits capture schema 2 identity fields before any
concrete MOPP field access. The identity boundary validates the audited Skyrim
module range, records module-relative RVAs only, classifies a bounded vtable
target prefix whose termination flag never claims a complete C++ vtable, and
parses strict MSVC x64 RTTI locator/type/class-hierarchy records. It matches
all four pinned MOPP candidates by exact vtable address and rejects ambiguous
duplicate RVAs:
`hkMoppBvTreeShapeBase` (AE ID 227765), `hkpMoppBvTreeShape` (227767),
headerless `hkScaledMoppBvTreeShape` (240701), and headerless
`bhkMoppBvTreeShape` (240703). The pinned checkout supplies concrete layouts
only for the first two (`include/RE/H/hkMoppBvTreeShapeBase.h:12-35` and
`include/RE/H/hkpMoppBvTreeShape.h:8-31` at commit
`b93280e832f263dbef44e44cbe2936622a02f91a`).

Both selected private inputs, across three valid fresh processes each, reported
runtime type `10` (`kMOPP`) and the exact module-relative vtable RVA
`0x19f2438`, candidate `hkScaledMoppBvTreeShape`, AE ID `240701`, vtable-target
digest `e55ec130ae4e7853a28ae5ba6ed8ad89ca5e7c282d82593016e1811e00cc22a4`,
RTTI type `.?AVhkScaledMoppBvTreeShape@@`, 15 bounded targets, and seven RTTI
base descriptors. A fourth fresh group-0 repeat was retained privately but
excluded because its diagnostic `collision_flags` differed; the identity
fields still matched. Every valid run remained `unsupported-type`; no
headerless scaled object field, child pointer, MOPP bytes, or compressed shape
was read.

**Inference:** RTTI reports the scaled type deriving through
`hkpMoppBvTreeShape` and `hkMoppBvTreeShapeBase`, but that hierarchy does not
prove the scaled object's member layout or safe base-compatible offsets.
**Unknown:** the exact serialized-wrapper-to-scaled-object creation and
post-processing path, including child ownership. The next decisive experiment
must establish that layout and link through pinned runtime code/data-flow before
any field cast; no vtable proximity or RTTI inheritance shortcut is allowed.

## F-093 - The scaled root's inherited container accessor is repeatable but its concrete container is unidentified

**Status:** The inherited accessor result is **Confirmed** by the pinned ABI,
project-authored bounded contract tests, and six valid fresh isolated runtime
captures; the concrete container layout and child ownership remain **Unknown**.

The 0.3.40 development probe calls only the exact `hkpShape::GetContainer`
virtual slot after matching the root's exact `hkScaledMoppBvTreeShape` vtable.
It checks the call target against audited module code, validates a readable
`hkpShapeContainer` prefix, and records only a module-relative returned
container-vtable RVA. An exact pinned `hkpSingleShapeContainer` is the only
identity that could permit a future child read; this probe stops before that
read and never treats RTTI, vtable proximity, or a base-name resemblance as a
substitute for that identity. Schema-3 partial records retain an unmatched
container identity without becoming ready.

The six final boundary captures (three fresh processes per selected private
input) all reproduced root vtable RVA `0x19F2438`, AE ID `240701`, RTTI
`.?AVhkScaledMoppBvTreeShape@@`, and container vtable RVA `0xEE6360`. That RVA
matched neither pinned `hkpSingleShapeContainer` AE ID `227229` nor
`hkpShapeContainer` AE ID `227227`; every run remained `unsupported-type` and
reported no child. The exact-three normalized-summary digests are
`05638d0876225e69fcd65c52b116216f50378c33d01e1bdf52f2a29b15c12c9c` and
`2aa86180b2b82263f51940ea6cfec795e8e570df5d762d7bc4a638fb47023791`.

**Inference:** the stable mismatch is evidence of a concrete Skyrim/runtime
container implementation not represented by the pinned candidate headers, not
evidence of an owned child offset. **Unknown:** its class identity, size,
child accessor/ownership, scaled wrapper layout, and serialized conversion
boundary. The next decisive work is bounded loaded-code capture covering two
independent constructor/destructor/accessor paths for the scaled/container
objects, with module-relative RVAs and hashes; no concrete read is promoted
from this result.

## F-094 - Static image confirms scaled RTTI/vtable identity but cannot prove layout

**Status:** Exact PE vtable/RTTI metadata is **Confirmed** by the audited
`SkyrimSE.exe` hash and bounded parser output; constructor/data-flow/layout
evidence remains **Unknown** because the on-disk target windows are packed.

The audited executable (`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`)
maps vtable RVA `0x19F2438` to `.rdata` file offset `0x19F1238`. Its 15
entries exactly match the module-relative target prefix reproduced by the
runtime identity captures: 14 `.text` targets and one `.rdata` terminator.
The preceding COL at RVA `0x1BC8550` has strict x64 signature `1`, exact self
RVA, and the type name `.?AVhkScaledMoppBvTreeShape@@`; its seven hierarchy
descriptors name the scaled class through the expected MOPP/BvTree/shape base
chain, all with zero `mdisp` and `vdisp` and `pdisp=-1`.

**Confirmed:** this independently verifies the identity metadata and target
ordering in the image. **Unknown:** no reliable constructor, destructor,
allocation-size, child-pointer, scale-field, or ownership semantics can be
read from the packed target windows. **Inference:** the exact runtime object
must be analyzed from loaded executable code, not these on-disk bytes. The
smallest next step is a controlled loaded-code capture covering two independent
paths (for example constructor write plus destructor/accessor read); until both
agree, no layout read is safe. F-095 records the first schema-4 attempt at
that loaded-code boundary: the exact accessor had no audited unwind range, so
the implementation correctly stopped without a guessed span or layout read.

## F-095 - Exact loaded-code bounding is currently unavailable at the accessor seam

**Status:** The fail-closed schema-4 range boundary and six-process result are
**Confirmed**; loaded function extent, container identity, layout, and
ownership remain **Unknown**.

`GrassOracle 0.3.41` records a code range only when the target is in audited
executable memory and `RtlLookupFunctionEntry` supplies a checked x64 runtime
function interval. It caps each range at 256 KiB and the aggregate at 4 MiB,
hashes a bounded in-memory copy, and never stores raw bytes. The compatibility
`raw_dump_written` field is permanently `false` and is rejected when `true`.
The C++ contract validates range arithmetic and schema
fields; the Python summarizer independently validates both vtable-prefix
digests and all bounded range metadata (`src/CollisionProbe.cpp:481-760`,
`src/CollisionProbeContract.cpp:685-720`,
`tools/summarize_collision_capture.py:250-530`, and the project-authored tests
at `tests/CollisionProbeContractTests.cpp:340-445` and
`tests/test_summarize_collision_capture.py:220-255`).

Six sequential fresh isolated processes (three per selected private input)
reached the exact scaled root, but none yielded a range for GetContainer RVA
`0x0B21760`; the audited PE `.pdata` has no entry covering that RVA. The
returned container vtable was also not retained as an in-module identity in
these runs. Exact-three groups agree on bounded fields with normalized-summary
digests `9de8d5986e64b06f981fc6097ff4e39db7784fca47546ed9fcc1398f1d3c840a`
and `85450e129992e2d2eadf64fe6204571e43f8d4229aa310c9b9232522f216f3d0`;
other repeats with a differing diagnostic `collision_flags` were excluded. The
nine final6 attempts comprise these six selected records, two completed
divergent-flag exclusions, and one earlier unselected group-0 diagnostic that
failed before producing a manifest.

The project-authored bounded PE32+ checker independently reports 120080
exception-directory entries and zero coverage for the accessor RVA. This
aggregate confirms the no-covering-entry result without retaining image bytes
or function bodies.

**Confirmed:** no guessed function extent, loaded-byte dump, unknown-container
virtual call, cast, child read, or ready status was emitted. **Inference:** the
current boundary needs an exact loaded-code/unwind source beyond the packed
image before any two-path ownership analysis can begin. The smallest decisive
follow-up is to establish a runtime-function range for the exact accessor (or
an equivalently audited loaded-code boundary), then capture a second
independent constructor/destructor/accessor path. MOPP bytes, compressed mesh,
triangles, queries, and loader mapping remain explicitly unverified.

## F-096 - Runner-contained loaded-window capture is blocked at process identity

**Status:** The external observer boundary and failure are **Confirmed**;
loaded bytes and complete leaf semantics remain **Unknown**.

The historical pre-hardening opt-in
`scripts/run-oracle-collision-isolated.sh` path started the separate
`tools/capture_process_window.py` observer immediately after the isolated
launcher and gave it only the launcher PID, canonical overlay root/image,
fresh Proton prefix root, expected executable digest, target RVA `0x0B21760`,
and a 4096-byte cap. The current runner additionally passes the launcher's
expected UID/start-time immediately after spawn and the observer retains a
root pidfd where available; those protections are documented in F-097. The
observer requires a bounded same-user descendant tree, exactly one offset-zero
mapping for the canonical overlay image, PE image-range containment, and one
readable/executable mapping containing the entire window. It performs no name-
only process match, and the plugin remains raw-output-free.

Three pre-hardening fresh opt-in attempts reached the collision completion
marker, but all three failed closed before producing an artifact because no
unique descendant overlay-image process was available. Two retained the
diagnostic
`expected one descendant image process, found 0`; the third error file was
empty during runner teardown. They produced no loaded-window binary or
metadata and therefore no public window hash or instruction semantics. The
bounded private decoder and project-authored tests are present, but have no
proprietary input to analyze.

These three records predate the later transaction, identity, and thread-tree
hardening and are retained only as invalid/non-evidence history.

**Confirmed:** the safety boundary prevents attaching to an unrelated or
reparented process and preserves the no-raw-output policy; the third attempt
did not leave a verified process/window result. **Unknown:** the
loaded target bytes, complete GetContainer semantics, container identity,
child offset, and ownership remain unestablished. The smallest decisive next
step is a runner-owned PID handoff or supervision arrangement that preserves
descendant and canonical-overlay verification; a global process-name match is
not an acceptable substitute. No constructor/destructor, MOPP, compressed
mesh, triangle, query, or ready claim is made.

## F-097 - Hardened external observer remains blocked before memory access

**Status:** The post-hardening transaction/identity boundary and its blocked
controlled retry are **Confirmed**; loaded bytes and complete leaf semantics
remain **Unknown**.

The runner records and passes the launcher's expected UID/start time immediately
after spawn. The observer binds that root identity before filesystem/image
work, retains a root pidfd where available, and revalidates it before, during,
and after every bounded process/thread traversal. It holds the canonical
private-root and exact capture-child directory descriptors, rejects
symlink/escape/replacement linkage, publishes only fixed derived basenames with
`O_NOFOLLOW|O_EXCL` mode `0600`, validates and fsyncs both files/directories,
and removes every partial output on failure. It also rejects deleted or
device/inode-mismatched image mappings, binds each candidate's same-user UID
and `/proc` start time, checks every thread's children within bounded
process/thread/depth limits, and requires both canonical Proton prefix
variables when a prefix is supplied (`tools/capture_process_window.py:1-1021`,
`tests/test_capture_process_window.py:23-271`). The decoder uses a positive
ordinary-instruction allowlist and strict branch/near-return handling, so
unknown, privileged, trap, system, far-return, indirect, and out-of-window
control flow fail closed (`tools/analyze_loaded_window.py:1-407`,
`tests/test_analyze_loaded_window.py:23-152`). The runner escalates observer
termination from TERM to KILL after a bounded grace period before waiting.

The three `final7-0-*` attempts documented by F-096 predate these changes and
remain invalid/non-evidence. One fresh post-hardening retry reached the
collision completion marker but failed closed with the explicit diagnostic
`expected one descendant image process, found 0`; it produced neither the
loaded-window binary nor metadata. The explicit disposable runtime/process
target was cleaned after the run. No memory read, window hash, or instruction
semantics can therefore be claimed.

**Confirmed:** the hardened observer preserves the no-raw-output policy and
does not substitute a global process-name match. **Unknown:** loaded target
bytes, complete GetContainer semantics, container identity, child offset, and
ownership remain unestablished. The smallest decisive next step is a
runner-owned PID handoff/supervision arrangement that preserves all identity
and containment gates. No constructor/destructor, MOPP, compressed mesh,
triangle, query, or ready claim is made.

## F-098 - Normalized triangle BVH is deterministic and fail-closed, not native scene semantics

**Status:** The standalone geometry/query primitive is **Confirmed** by source
inspection, project-authored tests, and the complete offline CTest suite; native
collision conversion and engine equivalence remain **Unknown**.

`CollisionTriangle` accepts only finite binary32 vertices, enclosing AABBs, and
unique stable `(body, triangle)` identities. Exact zero-area triangles,
malformed bounds, duplicate identities, non-finite values, and resource-limit
violations fail closed (`offline/src/CollisionGeometry.cpp:35-114`). The BVH
canonicalizes by identity, selects the largest centroid extent with fixed
X/Y/Z tie order, stable-sorts centroid ties by identity, and emits deterministic
pre-order leaves; internal arithmetic is checked IEEE binary64
(`offline/src/CollisionBvh.cpp:522-667`,
`offline/include/ogc/CollisionGeometry.h:11-21`).

Readiness is explicit: only a completed successful build may query, while a
default-constructed, empty-build, or failed-build BVH returns `unsupported`
instead of silently representing empty space (`offline/src/CollisionBvh.cpp:
457-485,698-709`). Endpoint and backface semantics default to `unknown`; callers
must choose `MakeNormalizedCollisionRayQueryOptions()` or another explicit
policy. Exhaustive validation rejects unknown and out-of-range enum values
(`offline/include/ogc/CollisionBvh.h:66-83`,
`offline/src/CollisionBvh.cpp:102-158`). Fixed-seed tests exercise deterministic
repeated/shuffled layout, endpoint/backface behavior, malformed and extreme
inputs, and a hit-heavy BVH-vs-brute corpus with at least 4,096 actual hits
(`offline/tests/CollisionBvhTests.cpp:80-350,353-417`).

**Consequence:** this is a reusable normalized geometry primitive only. It does
not decode native NIF/Havok/MOPP data or claim scene membership, body/filter
selection, phantom overlap, engine endpoint/backface/coplanar behavior, native
hit association/order, or NGIO equivalence. The pinned NGIO source boundary is
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`; pinned CommonLibSSE-NG is
commit `b93280e832f263dbef44e44cbe2936622a02f91a`; see the dedicated
[normalized collision BVH note](research/offline-collision-bvh.md).

## F-099 - Global metadata ownership census found no exact isolated image

**Status:** The bounded diagnostic implementation and its negative result are
**Confirmed**; the kernel ownership relation that would authorize a future
loaded-memory read remains **Unknown**.

The explicit `--diagnose-process-ownership` runner mode is separate from and
mutually exclusive with `--capture-loaded-window`. Its census verifies the
held/hash-checked overlay executable, exact map device/major/minor/inode,
exactly one offset-zero image mapping, PE/image target containment, canonical
`STEAM_COMPAT_DATA_PATH` and `WINEPREFIX`, and launcher UID/start-time identity
with a retained pidfd. It samples bounded numeric same-UID `/proc` entries and
walks all bounded process-thread child lists. The private metadata transaction
retains only normalized relation booleans/counts and bounded identity metadata;
it does not read process memory, invoke ptrace, disassemble, read cmdline, or
retain raw map/environment text. The current implementation streams and caps
aggregate PID/thread/child/map/metadata/deadline work, resets stability across
zero-match samples, and revalidates launcher/candidate identities
(`tools/diagnose_process_ownership.py:1-1057`,
`tests/test_diagnose_process_ownership.py:1-502`,
`scripts/run-oracle-collision-isolated.sh:1-547`).
Remaining byte budgets are checked before each read, map/child counts are
charged before their parsers materialize entries. Thread IDs reserve both
aggregate and tree capacity before append; descendant child tokens are consumed
incrementally against a persistent queued-identity set with no full child-list
temporary. Map matching checks its deadline within the bounded list.
Observer-ready ownership metadata remains provisional until final runner
success; abnormal traps remove it.

Two pre-fix disposable launches reached the collision completion marker but
produced no census result: `ownership-census-01` failed because an unrelated
deleted map was treated as fatal, and `ownership-census-02` failed because an
unrelated map had an out-of-range (>uint32) offset that escaped the per-process
churn boundary. They are invalid implementation diagnostics, not ownership
evidence. The one post-fix diagnostic, `ownership-census-03`, completed with
schema-1 status `no-exact-match`, 173 samples, `scan_capped:false`, no
file-backed exact image inode match (zero exact image observations), zero
exact-prefix observations, zero candidates, and 4,157 bounded churn skips. No
metadata relation was therefore available to classify as descendant,
process-group, session, cgroup, or parent-chain evidence.

The aggregate-budget and stability hardening was added after this historical
run. It is covered by synthetic tests but was not used to produce or modify
the 173-sample private result; that result remains evidence only from its
recorded implementation.

**Confirmed:** this run did not find an exact fresh-prefix/overlay image by
global metadata observation and did not weaken the observer to a process-name
match. **Inference:** the image may be shorter-lived than the sampling window,
mapped with transient/deleted identity, or inaccessible through one of the
required metadata files; the aggregate does not distinguish those causes.
**Unknown:** the safe kernel ownership relation for a future capture. The
smallest decisive next step is a runner-created ownership primitive or
pre-launch supervisor/cgroup scope that binds the exact process while retaining
all existing image, prefix, UID/start-time, and no-memory gates. No loaded code,
container child, layout, ownership, MOPP, compressed mesh, triangle, query, or
native-equivalence claim is made.

## F-100 - NGIO state machine is implemented only at a normalized synthetic provider seam

**Status:** Synthetic adapter behavior is **Confirmed** by source review and
project-authored tests; native/provider and engine equivalence remain
**Unknown**.

The bounded `NgioCollisionSceneQuery` consumes explicit provider availability,
texture, body, hit, and visual-shape facts. It preserves the pinned owner CELL
phantom versus active CELL ray/support roles, strict collector-order ties,
independent minimum-fraction and maximum-Z ray fields, ordinary filtering,
phantom cliff priority, upward cliff relocation, four support checks, and
false-cliff recheck/fit-to-slope state. Settings collections are owned at
construction; body metadata and rules are sorted for bounded deterministic
lookup. Source useful-bound branching, floating phantom half-spans, integer
support-width truncation, absent visual objects, and missing-base false-cliff
behavior are covered by focused regressions
(`offline/src/NgioCollisionSceneQuery.cpp:735-1494`,
`offline/tests/NgioCollisionSceneQueryTests.cpp:218-895`).

The source basis is NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` (`src/Hooks.cpp:237-305`,
`src/RaycastHelper.cpp:49-143,169-489,521-855`, `src/Util.cpp:54-252`),
with CommonLibSSE-NG declaration evidence pinned to
`b93280e832f263dbef44e44cbe2936622a02f91a`.

**Consequence:** Unknown-by-default endpoint/backface policies, provider
ambiguity, native NIF/Havok/MOPP conversion, scene membership, filter and
phantom semantics, coplanar behavior, and engine/NGIO primitive or numeric
equivalence remain fail-closed. This adapter is not wired as the production
default; see [ADR-0018](decisions/0018-normalized-ngio-scene-provider.md) and
the [dedicated research note](research/ngio-offline-scene-query.md).

## F-101 - CMSD-local compressed-mesh triangles are a bounded normalized boundary

**Status:** The local decoder is **Confirmed** by pinned clean-room source
facts and project-authored tests. Native collision conversion remains
**Unknown**.

The new parser-neutral `DecodeNifCompressedMeshLocalGeometry` API consumes an
already parsed `NifCompressedMeshDataRecord` and a caller-supplied nonzero
stable body identity. It emits deterministic local-space
`CollisionTriangle` values in source order: big triangles, then chunks in
order, each chunk's strip expansion, then flat remainder triples. Big-triangle
indices directly address big-vertex XYZ values. Chunk XYZ values use the
binary32 expression `translation.xyz + float(u16) / 1000.0f`; strip step
parity emits `(a,b,c)` then `(a,c,b)`; and chunk global bases advance by
big-vertex and preceding chunk vertex-triplet counts. **Inference (tool
convention):** the decoder accepts `0xFFFF` as the no-transform sentinel
emitted by the pinned PyNifly writer. ADR-0028 now permits valid transform
indices only through its separately labeled project-normalized formula; this
does not change the native evidence boundary. The same tool convention is used for an
unlinked `reference`; non-sentinel chunk references return
`unsupportedReference` rather than being followed. These values do not
establish native loader transform or linkage semantics. Pinned source lines and
licenses are recorded in the
[focused note](research/nif-compressed-mesh-local-geometry.md) and
`docs/SOURCES.md`.

The implementation performs checked count/index/strip/remainder arithmetic,
finite-coordinate and non-degenerate triangle validation through the existing
normalized geometry contract, caller-configurable aggregate input-element and
input-byte caps before deep scans, bounded retained-byte/output limits, and an
all-or-nothing preflight before allocation. Focused tests cover direct big
triangles, quantized chunks, alternating strips, flat remainders, multiple
chunks and stable keys, malformed indices/accounting, non-finite and
degenerate values, valid/invalid/zero transforms, unsupported references,
aggregate limits, and
later-failure rollback (`offline/src/NifCompressedMeshGeometry.cpp:13-724`,
`offline/tests/NifCompressedMeshGeometryTests.cpp:1-423`).

**Consequence:** `ready` means only CMSD-local normalized geometry. This does
not establish Skyrim's scaling or rigid-body units, native serialized-transform
conversion/composition, shape keys, materials or filters, MOPP execution/order,
scene membership, world-space attachment, native triangle omission/order,
collision queries, or engine equivalence. The decoder is wired to the bounded
authoring diagnostic/CLI but not a scene provider or compiler; ADR-0019 and
ADR-0028 preserve that boundary.

## F-102 - Normalized triangles now have a bounded deterministic ray-provider seam

**Status:** Synthetic provider and integration behavior are **Confirmed** by
project-authored tests. Native scene, primitive, and engine equivalence remain
**Unknown**.

`NormalizedCollisionSceneProvider` deep-owns canonical scene identities,
normalized triangles, optional FormKeys, and sorted body metadata. Its build is
all-or-nothing, rejects duplicate or orphan identities, requires every
triangle body to be described, builds one `CollisionBvh` per nonempty scene,
and preallocates a bounded hit workspace. A successful known empty
scene returns `noHit`; an unbuilt provider or unknown identity returns explicit
`unsupported`. Ray outputs preserve deterministic normalized hit order,
strictly increasing collector order, and the already-owned sorted scene body
table; the per-scene returned-body cap keeps that inherited batch bounded.

This provider uses the project’s explicit normalized inclusive/two-sided ray
policy only. It does not decode native NIF/Havok/MOPP, infer scene membership,
perform phantom overlap, sample landscape textures, classify visual shapes, or
claim Skyrim/Havok endpoint, backface, coplanar, collector, numeric, or filter
equivalence. Borrowed identity pointers and result spans are valid only until
the next provider operation, including Build/rebuild, and the provider is
intentionally single-query-at-a-time. The source
and implementation boundary is recorded in
[`docs/research/normalized-collision-scene-provider.md`](research/normalized-collision-scene-provider.md)
and [ADR-0020](decisions/0020-normalized-collision-scene-provider.md).

## F-103 - Collision authoring/local geometry remains separate from scene membership

**Status:** The bounded join and its classifications are **Confirmed** by
project-authored synthetic tests. Native collision attachment, transforms,
MOPP/Havok behavior, and query readiness remain **Unknown**.

`CollisionAuthoringInventory` evaluates each distinct catalog asset once in
catalog order. CMSD-local readiness requires a decoded catalog graph, exactly
one owner, a serialized-ready owner chain, and successful local decoding. The
inventory preserves owner block/chain statuses, decoder errors, semantic
blockers, and local triangles while assigning only a diagnostic body identity.
Physical membership remains independent: group 9 is a direct-cell candidate
only with no effective physical blockers; NPC/ACHR, groups 8/10, unknown groups,
and blocked cells remain explicit unsupported/unknown statuses. Raw bucket and
effective bucket-plus-global blocker bits are retained.

Hard caller caps bound assets, cells, references, input work, triangles, and
retained bytes. Successful retained-byte diagnostics use actual vector and
string capacities after construction, including the local decoder's actual
post-`reserve` triangle capacity; a later genuinely empty asset can succeed
when no triangle/retained budget remains. Catalog binding/index accounting is
validated before output; invalid, overflow, resource, and allocation failures
return no partial inventory. The CLI exposes aggregate counters in diagnostic
schema 2 and an explicit private JSONL reference manifest. Local triangles are
not wired into `NormalizedCollisionSceneProvider`, and no REFR/NIF/body/CMSD
transform or unit conversion is performed.

Private manifests use per-target exclusive temporary handles and checked
flush/close plus same-directory replacement. This requires caller-controlled
target directories that untrusted concurrent actors cannot write or namespace-
mutate; the writer does not claim post-create attacker-race resistance or
crash-time directory durability. Windows uses its process default/inherited
DACL; the explicit mode 0600 guarantee applies only to POSIX.

See [ADR-0021](decisions/0021-collision-authoring-inventory-boundary.md) and
[the focused research note](research/collision-authoring-inventory.md).

## F-104 - Large-reference occurrences remain an authoring audit, not a merge

**Status:** Serialized-to-final comparison and deterministic grouping are
**Confirmed** by project-authored synthetic tests. Native merge precedence,
attachment, and runtime collision membership remain **Unknown**.

`LargeReferenceAuditIndex` emits one row per occurrence in original order and
groups only live canonical worldspace/reference pairs. It reports total pair
occurrences, distinct source-definition count, same-definition/cross-definition
duplicates, direct worldspace/CELL resolution, physical raw/effective blockers,
RNAM/XCLC and position-floor comparisons, group/state facts, and unconditional
`runtimeMembershipUnknown`/`nativeMergeUnknown` bits
(`offline/include/ogc/LargeReferenceAudit.h:171-295`,
`offline/src/LargeReferenceAudit.cpp:245-1144`). A
`uniqueAuthoringMatch` is only a strict authoring comparison label; it does not
select a native winner or establish attachment, filtering, runtime readiness,
scene membership, or query readiness.

The load-order CLI exposes aggregate counters and writes numeric private JSONL
only with explicit `--private-large-reference-audit`; bounded regular-file
reads and the trusted-directory private-output contract are documented in
`offline/tools/LoadOrderScan.cpp:1-807` and
`offline/src/LoadOrderScanCli.cpp:12-186`. Exact pinned public-source facts
and licenses are recorded in `docs/SOURCES.md` and
`docs/research/large-reference-audit.md`; they distinguish CommonLib
declarations, xEdit tool behavior, Mutagen serialized layout, and Unknown
native merge behavior.

The correction is also **Confirmed** by synthetic tests: worldspace-not-live
and reference-not-live are independent flags/counters; RNAM/definition
worldspace identity is compared separately with direct and physical
worldspaces and all must agree for the local label; retained output vectors
are preflighted before reservation; and the numeric JSONL serializer enforces
a transactional 512 MiB logical-byte cap. `offline/tests/LargeReferenceAuditTests.cpp:103-551`
contains these regressions. The scratch cap counts simultaneous vector element
capacities (locator, physical facts/order, pair members, and group indices),
not allocator metadata or stack frames.
## F-105 - Normalized NIF owner-space remains a project diagnostic

**Status:** The bounded owner-path retention, normalized transform adapter, and
once-per-asset integration are **Confirmed** by project-authored synthetic
tests. Native collision attachment, world/scene/query readiness, and Havok/
MOPP equivalence remain **Unknown**.

`NifCollisionAssetCatalog` retains only validated root-to-owner AV path
elements, with parent identity and exact serialized transforms, under
per-owner/catalog caps. `AttachNifCollisionOwnerSpace` applies an explicitly
project-normalized row-major parent*local convention using binary64
intermediates and final finite binary32 conversion. It preserves keys/order,
recomputes exact output AABBs, rejects malformed/non-finite/overflow/
post-conversion-degenerate results, and never clears
`worldTransformCompositionUnknown` or `targetBodyAssociationUnknown`.
`NifCollisionOwnerAttachmentIndex` evaluates each catalog asset once over the
existing CMSD-local inventory and accounts actual path/triangle/string/digest
capacities. Evidence is at
`offline/include/ogc/NifCollisionOwnerAttachment.h:1-210`,
`offline/src/NifCollisionOwnerAttachment.cpp:1-746`,
`offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`,
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

Pinned Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce` confirms serialized local/object
transform ordering and local-to-parent formulas at
`include/Objects.hpp:33-50`, `src/Objects.cpp:43-67`,
`include/Object3d.hpp:488-563,1093-1098,1121-1124`, and
`src/Object3d.cpp:323-328`. Parent*local graph aggregation is an **Inference**;
the binary64 policy is project-normalized rather than a claim of Nifly/CommonLib
float-equivalent arithmetic. No native runtime application was observed.

See [ADR-0023](decisions/0023-normalized-nif-owner-space-diagnostic.md), the
[research note](research/nif-collision-owner-space-attachment.md), and the
[synthetic experiment](experiments/nif-collision-owner-space-normalization.md).

## F-106 - Normalized REFR placement remains a project diagnostic

Status: The bounded per-reference placement adapter and summary join are
**Confirmed** by synthetic tests. They do not establish native/world/scene
collision equivalence.

The adapter uses raw finite binary32 DATA position/rotation radians and XSCL.
F-117 supersedes its original v1 rotation convention with the bounded native
matrix and labeled v2 transpose/application diagnostic; F-120 supersedes its
asset-local body key with a stable project reference-body key. Binary64
placement intermediates, final binary32 checks, exact AABBs, triangle order,
and canonical digests remain. The summary index emits every authoring reference in
CELL/reference order, transforms only direct candidates, retains blockers, and
releases placed triangles after each row. Placement mode retains an exact raw
DATA/XSCL bit snapshot aligned with each authoring reference, guarding against
joining a different transform snapshot with matching IDs. Fixed asset byte
count/SHA-256/status provenance similarly guards against a same-sized
unrelated owner-attachment index; neither is a native body identity.

This is project-authored behavior. Native Euler order/handedness,
REFR-to-body composition, CELL/world attachment, RNAM merge,
enable/XESP/XATR/parent-worldspace semantics, rigid/MOPP/CMSD native transforms,
native body association, filters/materials, scene membership/order/query readiness,
and native numeric equivalence are **Unknown**. See
[ADR-0024](decisions/0024-normalized-reference-placement-diagnostic.md), the
[research note](research/nif-collision-reference-placement.md), and the
[synthetic experiment](experiments/nif-collision-reference-placement.md).

## F-107 - Native REFR transform capture is bounded but not yet promotable

**Status:** The opt-in capture mode, exact runtime-target validation,
three-run comparator, and repeatability of the archived native fixture are
**Confirmed**. Native Euler promotion remains **Unknown** because archived
schema-1 repeats, conservatively migrated to partial corrected-schema records,
do not satisfy the observation/candidate gate.

`GRASS_ORACLE_MODE=refr-transform` resolves Address Library ID `19753` and
requires RVA `0x2E8890`, an exact `RtlLookupFunctionEntry` interval, executable
and readable bounds, and bounded target/direct-callee hashes. The archived
Riverwood cell load called `TESObjectREFR::GetTransform`
only on loaded static REFR objects with a parent CELL and records raw angle,
location, scale, translation, and 3x3 rotation float bits. Raw code/logs stay
under ignored `captures/private/`; public summaries contain only normalized
RVAs, hashes, and bit patterns.

The latest archived private repeats are `refr-transform-run7`, `run8`, and
`run9`; they have distinct process tokens, 295 samples, three legacy ranges,
and legacy normalized semantic SHA-256
`515b99925ccd0f379ef464aba58c8e2fc7f495d23df35d81bdacf0950352b708`.
They contain identity, Y-only, Z-only, and noncommuting XYZ inputs but no
X-only input. Their older schema lacks corrected control-flow metadata;
conservative migration marks all three `partial-code` and yields normalized
semantic SHA-256
`1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589`.
The comparator requires exactly three distinct process tokens with identical
runtime/fixture/range/sample semantics, evaluates all six Euler orders with
sign and transpose variants, canonicalizes the
`(order,signs,transpose)~(reverse(order),-signs,!transpose)` aliases, and
requires exact matrix-bit coverage in addition to numeric class uniqueness.
One admissible equivalence class with two aliases remains and exact coverage
is absent, so the project convention `normalized-reference-space-v1-rz-ry-rx`
is not promoted. A corrected live repeat is currently blocked by an unrelated
running Skyrim process; it was not touched.

The default schema-2 summarizer rejects these old records. The explicit
`--legacy-schema-1-partial` command accepts only their bounded known shape,
projects it in memory, and reproduces corrected semantic SHA-256
`1c31c6c8c809a338bcd1ddd13ec9e974096558a6732660d9d820ecff7d6a8589` with
`inconclusive` status and a false promotion gate. The runner's fresh-child
cleanup uses randomized quarantine plus identity revalidation and leaves
residue on detected replacement; adversarial same-UID concurrent namespace
mutation is outside this Python API's guarantee.

A fresh corrected-schema launch was attempted after the pre-existing-process
guard was clear. The contained Skyrim/plugin startup reached the private
diagnostic, but no capture completion marker or schema-2 record arrived within
the bounded wait. The runner failed closed while snapshotting a missing
`gamescope.log` failure artifact, then cleaned its dedicated runtime child.
This attempt is invalid/non-evidence; no analyzer output or native promotion
is inferred, and additional launches are held pending correction of that
failure path.

The runner finalization contract was then corrected without changing native
capture semantics: Gamescope output is held in the dedicated runtime child
until graceful shutdown, Oracle-log discovery is bounded and no-follow under
the isolated Documents root, and incomplete outcomes attempt to preserve each
safe existing artifact plus owner-only metadata and an exact existing-artifact
hash list. Metadata/hash write or readback failure is explicit non-success;
`proton-logs` is optional diagnostic output outside that success manifest.
Cleanup deadlines are finite, and a still-owned runtime child is retained.
Any observed symlink below the discovery root blocks a valid candidate; a
same-UID namespace race between path checks remains outside the portable API
guarantee.
The first post-hardening invocation was refused after an unrelated Skyrim
process appeared between read-only checks. It launched no game: the disposable
owner-only runtime child created before refusal was removed by cleanup, leaving
only the empty retained capture directory. After that process exited naturally,
one new child was the sole actual game launch and completed with all metadata
completion/artifact/cleanup booleans true and one valid schema-2 record. That
record is `partial-code` with 295 samples and three ranges,
`direct_callee_complete=true`, `sample_selection_complete=true`, and
`control_flow_complete=false`; the target range is incomplete while both
direct-callee ranges are complete. It is not enough for the strict three-run
analyzer or promotion gate; the native convention and downstream
placement/collision/CGID behavior remain unchanged pending a
classifier-boundary decision and Sol review.

REFR-to-NiAV/root and collision-body composition remain **Unknown**.

## F-108 - Direct primitive collision leaves are serialized prerequisites only

**Status:** Exact direct-leaf framing and catalog retention are **Confirmed**
for project-authored canonical SSE fixtures. Native collision readiness remains
**Unknown**.

The parallel primitive chain retains the exact base-first
`bhkCollisionObject -> bhkRigidBody|bhkRigidBodyT` prefix and four Nifly-pinned
leaves: `bhkBoxShape`, `bhkSphereShape`, `bhkCapsuleShape`, and
`bhkConvexVerticesShape`. Material/radius prefixes, opaque padding/property
words, finite Vector3/Vector4 fields, independent bounded vectors, exact EOF,
and deterministic typed alternatives are tested. The catalog reports typed
primitive counts and actual retained vector capacity separately from existing
MOPP/CMSD accounting.

The aggregate-only `--catalog-only` diagnostic is deliberately incompatible
with every private-output option. This compatibility check runs immediately
after argument parsing, before plugin/asset-source requirements, private-path
validation, or catalog work; focused CLI tests cover both option syntaxes and
verify that no private destination is created.

Primitive-only owners remain unavailable to CMSD triangle/local geometry and
CGID. List/transform/convex-transform/phantom/nested/MOPP layouts are explicit
unsupported topology. Filter/material conversion, rigid-body units, primitive
conversion, owner/world composition, target/body association, scene
membership/order, Havok overlap/ray behavior, and native numeric equivalence
are **Unknown**. Evidence is pinned to Nifly commit
`965a1da1be7bff145b7b3435def5c04d6e8c8cce`,
`include/bhk.hpp:531-578,610-642,684-698`, and
`src/bhk.cpp:111-117,151-163,196-202`.

See [ADR-0026](decisions/0026-exact-direct-primitive-catalog-boundary.md), the
[research note](research/sse-nif-primitive-shape-catalog.md), and the
[synthetic experiment](experiments/sse-nif-primitive-shape-catalog.md).

## F-110 - Primitive serialized coverage is preserved through authoring joins

**Status:** Typed propagation and fail-closed accounting are **Confirmed** by
project-authored authoring fixtures. Primitive conversion and runtime/query
readiness remain **Unknown**.

`CollisionAuthoringInventory` now retains a parallel primitive serialized
status for each catalog owner, asset, and bound reference, alongside the exact
raw primitive decoder status. It copies only bounded status, blocker, error,
and typed-kind metadata; the catalog remains the sole owner of primitive
numeric arrays and serialized payloads. Asset and reference counters
distinguish serialized-ready, catalog-unavailable, zero-owner, multiple-owner,
owner-not-ready, missing-binding, and each of the four typed leaves. The one
intentional constrained-chain result, `unsupportedConstraints`, retains its
typed chain and kind but maps to aggregate `ownerNotReady`; only raw
`serializedReady` is ready. A serialized-ready primitive owner still has all
native conversion, unit, transform, body, scene, query, and numeric-equivalence
blockers.

The join recomputes the catalog's primitive owner/ready/kind/unsupported
accounting before retaining output. Counter disagreement, impossible primitive
status/chain combinations (including CMSD-only statuses), a serialized-ready
status without a chain, chain/status mismatch, or kind overflow is
transactional `invalidInput`; existing MOPP/CMSD authoring results are
unchanged. At that checkpoint the public selection event was schema 5 with
explicitly prefixed aggregate fields; F-118 subsequently advances that event
to schema 6 to label normalized CMSD transforms, while catalog-only remains
schema 3. The private reference manifest exposes both raw chain status and
aggregate serialized status under its existing opt-in private boundary.

## F-109 - Native REFR control-flow completeness is instruction-boundary-aware

**Status:** The decoder boundary and synthetic CFG behavior are **Confirmed**;
at this earlier analyzer milestone no follow-up capture had been performed, so
native promotion remained **Unknown**.

The target and every recursively captured direct-callee unwind range are now
analyzed from entry offset zero with the official Zydis 4.1.1 x86-64 long-mode
decoder. A reachable instruction must claim a non-overlapping exact boundary.
Direct conditional branches follow both target and fallthrough, direct
unconditional branches follow only their in-range target, and direct near
relative calls are returned as structured call edges while their fallthrough
and in-range entry are modeled. Near `RET` is terminal. The observed internal
short jump pattern containing `EB 0A` is therefore complete when its target
decodes to `RET`, while opcode-like bytes in skipped padding/immediates do not
create edges.

**Confirmed fail-closed boundary:** Outside-range/overflow branches,
middle-of-instruction or overlapping targets, invalid/truncated decode,
indirect/far call/jump, far/interrupt/syscall/system/undefined returns or
transfers, unclassified control-flow categories, and deterministic range,
instruction, or worklist caps mark the range unsafe. Reachability is explicit:
unreachable bytes are not required to decode, but every reachable path must be
resolved. The bounded closure deduplicates exact entry/interval identities and
rejects inconsistent overlaps or unresolved/capped/unsafe edges.

This evidence changes only the diagnostic completeness result. Schema 2,
sample selection, capture isolation, analyzer/promotion gates, normalized
placement, collision, and CGID behavior are unchanged. At that earlier
analyzer milestone, no follow-up capture had yet occurred; the existing
private retry was not reread, and no final modlist was inspected. Evidence is
pinned to Zydis tag commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`,
`include/Zydis/Decoder.h:257-259`,
`include/Zydis/DecoderTypes.h:416-438,1066-1088`,
`include/Zydis/SharedTypes.h:203-234`, and vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` Zydis port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138`.

The controlled pinned-LZ4 stock census is also **Confirmed** as an aggregate
serialized result: 1,896 direct primitive owners (362 box, 18 sphere, 214
capsule, 1,302 convex-vertices), of which 1,719 were serialized-ready, beside
5,722 serialized-ready MOPP owners. This delta is not a native collision,
triangle, scene, query, or CGID coverage claim.

## F-110 - Native REFR entries must be exact unwind begins

**Status:** **Confirmed** by implementation and focused synthetic/build
validation; native promotion remains **Unknown**.

The instruction-aware analyzer proves only offset-zero reachability, and the
native integration now enforces the matching runtime invariant: Address
Library ID 19753 must equal the exact `RtlLookupFunctionEntry` begin, and every
decoded out-of-range direct call must resolve to the callee unwind begin.
Interior/funclet entries are rejected as partial rather than silently scanning
an interval from a different entry. Pending closure items are copied before
vector growth, so transitive closure processing does not retain an invalidated
vector reference.

**Confirmed fail-closed decoder coverage:** UD0/UD1/UD2, transaction
instructions, indirect/far/system transfers, and both worklist orders for
middle-of-instruction targets are covered. Zydis 4.1.1 classifies JRCXZ, LOOP,
LOOPE, and LOOPNE as `ZYDIS_CATEGORY_COND_BR` short branches; these forms are
explicitly validated as conditional target-plus-fallthrough paths. No
arbitrary-entry coverage or native target-completeness claim is made. At this
earlier review correction, existing private retry bytes were not reread and no
follow-up capture had yet occurred; no modlist validation or promotion was
performed.

## F-111 - Initial cfg01 missing unwind leaves (historical boundary)

**Status:** The cfg01 unresolved-target facts and pure contract behavior are
**Confirmed**. At this initial boundary, native fallback acceptance was
**Inference** because no post-change capture had yet exercised it.

At the initial fallback boundary, the two unresolved direct-call destinations
were covered by an exact initial allowlist: REL `24374→24375` bounds
`0x3A8DF0..0x3A8E10`, and REL `109629→109630` bounds
`0x153B7A0..0x153B7F8`. The next IDs are read-envelope endpoints, not inferred
function ends. Runtime acceptance requires exact direct-target/start and
start/end RVA matches, valid ordering, a bounded in-module interval,
readable/executable bytes, and no address in the envelope belonging to a
Windows unwind entry. The general unwind lookup remains primary; no generic
nearest-ID rule exists.

An accepted leaf still passes the existing reachable-entry Zydis CFG from its
exact start. A branch/fallthrough escape, invalid transfer, decode failure, or
cap remains incomplete. Schema 2, sample selection, promotion gates, and
offline placement/collision/CGID behavior were unchanged. At that initial
boundary, no raw cfg01 bytes or private paths were retained, and no post-change
capture, final modlist validation, or promotion had yet occurred.

## F-112 - CMSD local geometry is demand-filtered by eligible references

**Status:** Demand classification, skip accounting, and fail-closed caps are
**Confirmed** by production inventory fixtures. Native scene membership,
collision conversion, and query readiness remain **Unknown**.

The authoring inventory performs one pure prepass over physical CELL rows and
marks an asset demanded only when a bound row is `directCellCandidate`. NPC,
blocked, persistent, visible-distant, unsupported-group, and missing-binding
rows do not create raw asset demand. The raw asset bit survives structural
catalog/owner failure; each reference independently reports demand only for
its own eligible bound membership. A shared asset is materialized once if any
eligible row demands it; ineligible rows retain their independent membership
and bound asset diagnostics.

An otherwise valid sole-owner serialized-ready CMSD asset with no eligible
demand is explicitly `notDemanded`. It contributes no input-work totals,
triangles, or retained local geometry capacity. Catalog-unavailable,
zero-owner, multiple-owner, and owner-not-ready states remain structural
statuses and are never relabeled as skipped geometry. A direct candidate
observing `notDemanded` is an internal invalid-input condition. Existing input,
triangle, and retained-byte policies are unchanged: over-cap work succeeds
when undemanded and fails transactionally when demanded.

The full selection event is diagnostic schema 6 with the named normalized CMSD
transform convention, raw demanded-ordinal,
decode-attempted, and decode-skipped-not-demanded asset counts plus requested
CMSD input-work totals; catalog-only remains schema 3. The private reference
manifest exposes independent reference demand plus prefixed asset demand/status
fields. No units, transforms, native MOPP execution, scene
membership beyond the existing classifier, queries, or collision generation
are inferred.

## F-113 - Direct unconditional tail transfers require bounded closure

**Status:** The normalized capture outcome and PE exception metadata are
**Confirmed**; matching loaded unwind lookup and post-edit tail-closure
runtime success remain **Inference** until a future authorized capture.

One post-edit schema-2 capture completed operationally with owner-only
artifacts and an exact manifest. It was `partial-code` with 295 samples, six
normalized ranges, complete sample selection, and incomplete direct-callee and
control-flow completeness. Both prior exact leaf fallbacks were accepted. The
`0x153B7A0..0x153B7F8` range still failed `branch_out_of_range` because
reachable E9 tail jumps at `0x153B7C8` and `0x153B7F1` both target
`0x153C450`; no third range appeared.

Bounded PE exception metadata identifies exactly one x64 `RUNTIME_FUNCTION`
covering `0x153C450..0x153CD10` (length `0x8C0`). This target is therefore
unwind-backed, not a third leaf and not an Address Library adjacency claim.
The scanner now emits reachable external direct unconditional JMPs as
structured tail-transfer edges without fallthrough. The production closure
resolves them through primary unwind lookup, requires exact begin equality,
checks arithmetic/cap/overlap/unresolved edges, and preserves the two-entry
no-unwind fallback only for its original leaves. External conditional branches
remain partial. The legacy schema-2 `direct_callee_complete` field covers both
direct CALL and unconditional tail-transfer closure. X-only input was false,
exact matrix classes were zero, and no repeat or promotion was justified.

## F-114 - The transform probe uses an exact six-reference Tamriel fixture

**Status:** The stock cell parse, deterministic fixture contract, and exact
three-run isolated runtime agreement are **Confirmed**.

The controlled fixture is Tamriel worldspace `0x0000003C`, exterior coordinates
`(5,35)`, and exact CELL `0x0000392C`. Its six sorted stock group-9 children
are static REFRs `0x000FF3E0` (X-only), `0x000FF3E1` (identity), `0x000FF3F7`
(Y-only), `0x000FF3F8` (noncommuting XYZ), `0x000FF402` (Z-only), and
`0x00100591` (Z-only), each guarded by exact input angle bits. Runtime
selection requires the resolver's exact CELL FormID, Reference form type,
parent CELL, finite input/output values, and one occurrence of every allowlisted
ID. Missing, duplicate, changed, wrong-cell, unreadable, or rejected expected
selection is incomplete. Unrelated runtime occupants are ignored because they
are not authored stock-child evidence and can never enter sorted output.
No speculative base-object or vtable traversal was added.

Schema-2 records now carry fixture identity
`tamriel-cell-0000392c-transform-set-v1` and cell `0x392C`; the default
summarizer rejects old Riverwood records. Its explicit schema-1 migration
preserves the archived Riverwood identity and forces partial evidence. The
prior ready post-tail capture remains historical evidence only: it lacked
X-only input and had zero exact matrix classes, so no repeat or promotion is
justified. Its normalized semantic SHA-256 was
`acf8f61e8ebf46efbc9238919fc158c517ed1959adee6ddcbaedadf8a9590023`.
Three final-source isolated runs loaded the exact cell, observed all six IDs
through attachment events, emitted status `ready`, and agreed exactly at 54/54
native matrix bits in one convention class. The strict promotion gate passed.

## F-115 - Native transform comparison has an explicit bounded f32 contract

**Status:** The clean-room implementation, synthetic tests, archived aggregate,
and exact three-run six-reference evidence are **Confirmed** within the bounded
normal domain; the large/table domain remains **Unknown**.

`tools/summarize_refr_transform_capture.py` now exposes comparator
`native-refr-transform-f32-v1`. It applies explicit binary32 conversion after
each documented operation, including the tiny path, split-pi reduction,
nearest-even quadrant selection, signed four-term Horner polynomial, and the
right-associated `Rx(-x) * (Ry(-y) * Rz(-z))` matrix product with
left-associated binary32 sums inside each element. It
accepts only finite `x` and cosine lanes with `abs(v) < 10000.0f`; unsupported
domain results carry an explicit reason and cannot fall through to host libm.
The previous host-float64 epsilon comparator remains a diagnostic with an
explicitly false promotion-eligibility flag.

The promotion report now requires all comparator lanes supported, all 9 matrix
bits exact, one canonical mathematical equivalence class (with per-alias bit
metrics and the best exact representation reported),
complete six-reference/code gates, and exact three-run semantic agreement.
Synthetic tests cover constants, signed zero, the threshold, normal reduction,
quadrant signs, matrix ordering, domain rejection, unsupported samples, bit
mismatches, aliases, and legacy partial evidence.

The approved archived run7--run9 validation produced 295 samples and
`2655/2655` exact native matrix bits with `max_abs_error=0.0`; it remains
inconclusive and non-promotable because explicit schema-1 migration forces
partial historical code evidence. This aggregate confirms only the bounded
analyzer behavior on archived records, not live native equivalence.

## F-116 - Attach-event sampling closes temporary REFR fixture lifetimes

**Status:** **Confirmed** by the isolated development sequence and three final
ready captures.

The CELL load seam is asynchronous. Immediate capture and later global-form or
retained-cell lookup each found only persistent REFR `0x000FF3F8`. The exact
CELL fully-loaded event was observed, while its reference attach stream carried
all six allowlisted objects before five temporary objects left those later
lookup surfaces. The probe now samples each allowlisted attach-event object
immediately and holds only normalized `Sample` values, not a raw object or
private path. Every sample still passes full object readability, exact parent
CELL, Reference type, exact input bits, finite output, uniqueness, and sorted
six-ID completeness. Repeated notifications are idempotent for the same unique
FormID, and unrelated runtime occupants are ignored.

Each final-source capture is status `ready`, contains six samples and seven
complete code ranges, covers identity plus X/Y/Z and noncommuting XYZ, and
matches the bounded native comparator for 54/54 matrix bits in exactly one
mathematical convention class. All three normalized semantics agree and the
promotion gate is true.

## F-117 - The bounded native REFR matrix is integrated bit-exactly offline

**Status:** **Confirmed** project implementation within ADR-0027's promoted
normal argument domain. Later placement composition remains diagnostic.

The allocation-free C++ `NativeRefrRotation` component consumes raw DATA angle
bits, preserves signed zero, rejects non-finite and unimplemented large/table
inputs, and places a binary32 rounding barrier after each documented helper and
matrix operation. It constructs the captured right-associated
`Rx(-x) * (Ry(-y) * Rz(-z))` result. Synthetic tests match the independent
Python promotion oracle exactly for both the six-reference noncommuting input
and an input that distinguishes right from left association, as well as the
tiny threshold and normal reduction outputs. A deterministic disposable
cross-language harness additionally matched 4,101/4,101 oracle cases.

Reference placement retains the exact nine matrix bits and labels contract
`native-refr-transform-f32-v1`. Its v2 normalized diagnostic transposes that
matrix to preserve the existing active column-vector staging convention; it
does not promote the transpose/application, owner geometry, XSCL/translation,
or final coordinate arithmetic as Skyrim-equivalent. An angle outside the
bounded domain yields `unsupportedRotationDomain` with no triangles rather
than falling back to host libm or an epsilon approximation.

## F-118 - Normalized CMSD transforms unlock every demanded stock decode

**Status:** Serialized field/index relations and bounded project behavior are
**Confirmed**; native transform conversion and collision equivalence remain
**Unknown**.

The CMSD-local decoder now accepts a non-sentinel chunk transform only when it
indexes the parsed transform table. Convention
`normalized-cmsd-chunk-transform-v1-xyzw` normalizes the finite nonzero XYZW
quaternion algebraically in binary64 and applies
`transform.translation + R(q) * (chunk.translation + u16/1000.0f)` before
checked binary32 conversion. Invalid indices, zero/non-finite transforms,
output range failure, and non-sentinel chunk references fail the whole decode.
All transform records are charged to aggregate input budgets, while unused
records are not interpreted. Big triangles remain unchanged.

Two controlled Skyrim.esm-plus-Update.esm pinned-LZ4 runs were byte-identical.
All 205 demanded decode attempts became normalized-local ready, producing
41,162 triangles and zero local geometry failures from 307,583 input elements
/ 679,092 bytes. The increase over the prior census is exactly 307 transform
records / 9,824 bytes. The 5,085 viable undemanded assets remain skipped.

This does not clear `compressedMeshReconstructionUnknown`, promote a Havok
shape, or feed compiler collision decisions. At that checkpoint the opt-in full
placement summary advanced until its existing retained/string storage cap and
published no partial file, exposing the compact summary work closed by F-119.

## F-119 - Compact summaries close the stock reference-placement census

**Status:** Fixed summary representation, complete stock classification, and
repeat output are **Confirmed** project behavior; native placement and scene
semantics remain **Unknown**.

Placement rows now replace owned error strings with a finite diagnostic code
whose total mapping preserves exact JSON text. Ready geometry digests are fixed
32-byte SHA-256 values and serialize to the same lowercase hexadecimal form.
An unknown diagnostic or malformed digest is structural failure. Non-ready
rows, canonical order, exact status detail, and transactionality are preserved;
no reference, work, retained-memory, string, or JSON cap was raised.

The GNU/Linux row is 216 rather than 272 bytes. Two controlled stock runs are
byte-identical across all 712,929 rows (531,567,023 bytes, SHA-256
`53bf7f320c02c0d4af1548eeb33700f9b593704aa3510fde68a9feb08d8fb310`).
They expose 634 project-normalized ready references containing 143,971
transformed triangles, 332 owner-unavailable rows, 50 asset-unavailable rows,
661,741 physical-blocked rows, and 50,172 unsupported-membership rows.

The corpus-wide private JSON remains diagnostic and nearly reaches its 512 MiB
logical cap. The next compiler slice must join compact ready rows into bounded
per-cell scene geometry directly; it must not treat successful private JSON
publication as a generation prerequisite.

## F-134 - SetRotation reaches one bounded implementation through two adapters

**Status:** Exact-three loaded-code identity is **Confirmed for Skyrim
1.6.1170 and the pine04 unattached capsule**; the called quaternion helper and
general arithmetic remain **Unknown**.

Schema 16 proves that `hkpMotion` vtable slot `0x0D` begins at RVA `0xB32870`,
crosses exact direct-tail adapters at `0xB32870` and `0xBE65B0`, and reaches
the unique runtime-function interval `[0xBE65D0,0xBE665B)`. The adapter sizes
are 15 and 18 bytes; the final interval is 139 bytes. Every range is executable,
readable, normalized, bounded, hashed, and raw-byte-free in the public record.

Three fresh isolated processes agree on semantic digest
`369ecfa6c2e1c0e5a8f42439a0e7e14b9f395578ceaffcadbacee3b3e5b566cc`
and normalized-summary SHA-256
`4ec766f57080747935d690498260eb5e4d94ab801fb8777d054558ffde4e33c0`.
The same runs still restore the pine04 matrix and swept quaternions exactly.

Private disassembly identifies a direct call to RVA `0xA89B70` inside the
final range. That is a bounded next target, not yet evidence of its complete
range, ABI, or arithmetic. No general quaternion conversion, attached-scene
behavior, provider/generator integration, or CGID collision behavior is
promoted. See ADR-0045.

## F-137 - Expanded SetRotation discrimination remains aggregate and bounded

**Status:** The schema-19 through-path record is **Confirmed** for the
declared pine04 corpus and exact-three final-source processes; helper ABI and
general quaternion arithmetic remain **Unknown**.

The development-only observer extends the six schema-18 inputs to 13 finite
binary32 inputs. The seven reviewed extensions cover Z-negative, negative-W,
sign/component permutation, norm/layout, W=0, and norm-above-one controls.
Identity is reapplied before each sample, all 12 matrix lanes are recorded,
translation is separate, and original/restored matrix bits are required to
match. Three fresh processes agree on semantic digest
6508322b5de6b6308313ce430d9bd7a87b93de6bb0539799123a528ac07dc2d0 and
normalized summary
23f71250f80980ff60a5ddc151c9184e25d56686c29b25e24e48ca308fbbea78. A
separate pine05 process retains the experiment fields absent.

Private normalized-field comparisons explicitly separate four named aggregate
models: separate-rounded conventional diagonal ordering matches 124/156
matrix lanes, normalize-first matches 84/156, transpose matches 72/156, and
normalize-first transpose matches 67/156. These counts are output
discrimination for the named candidates only (for example, sample 1/lane 3
separate-rounded 00000000 versus observed BF7FFFFF, and sample 5/lane 0
normalize-first 3E2FD6A0 versus observed 3E3851EA); they do not establish helper
register ownership, native branches, or a general formula. No standalone
routine or production path is promoted. This historical through-path statement
does not supersede F-183's later path-local static ownership audit; accepted
runtime entry/exit ownership and generalized ABI remain Unknown. See ADR-0048
and the schema-19 experiment entry.

## F-136 - SetRotation through-path corpus is bounded but helper ABI remains unknown

**Status:** Through-verified SetRotation I/O is **Confirmed** for the declared
pine04 corpus only; direct helper ABI and general arithmetic remain **Unknown**.

Schema 18 adds an explicit isolated experiment that calls only the already
verified SetRotation target. It records six fixed binary32 quaternion inputs,
all four lanes of each of three matrix columns (12 bits per sample), and three
translation bits per sample. Identity is reapplied before every input, and the
captured original quaternion, matrix, translation, body attachment, shape, and
user-data invariants are checked after unconditional restoration. The public
provenance is `verified-set-rotation-output`; it is not a direct helper ABI
claim and is not wired into any standalone provider or generator.

The six inputs are identity, binary32 positive X/Y/Z axis quarter-turn inputs,
the captured pine04 quaternion, and a finite mixed-sign input with norm squared
0.99. Three fresh isolated final-source processes agree on semantic digest
`294de386125cac5f31829fc0623620ca7171606004f066c53bb0f7e50bde630e` and
normalized-summary SHA-256
`a40e324b17b6235389c6e2aa4297f1ed02e644370787b0b048205b77a9290149`.
The accepted log hashes are `2901e35cd88e86ae098d80cfde057d8c634f1a95e17c1e9f4e3f02e7623ccfd5`,
`1b76cecc92806186697176dff871438007cedbf363e65d10d35b586b80ce0d50`, and
`b8415cc800cc1fb5c57a2ad82410e09f9dea6b741183f72454d2b3151ed69f40`.
The final-source DLL hash is
`2c457246f7c0607aa42121b9edb82a4c1a04e1ebe3bba085afb9f34b6735fcc5`; the
package is `444399` bytes with SHA-256
`84f58a854582479c0f416d3251574f52819fb608acc0e05fe51eff7878abccf7`.
This confirms reproducible through-path output for the declared corpus only.
A private clean-room comparison of the three final summaries fits all
`216/216` observed matrix lanes (six inputs × 12 lanes × three processes).
The conventional diagonal-order candidate misses 9 lanes and the
normalize-first candidate misses 96; nonzero W/padded lanes are present in the
observed complete columns. This is **Confirmed** only as a bounded fit to the
through-path output. It is an **Inference**, not attribution to RVA `0xA89B70`:
helper register ownership, subterm/association choices, branch behavior, and
the general quaternion domain remain **Unknown**. No candidate implementation
is retained or wired into production. A direct helper ABI probe remains the
smallest next experiment, but only a restorable fail-closed observer is
allowed.
See ADR-0047 and the schema-18 experiment entry.

## F-135 - SetRotation quaternion helper has one exact leaf range

**Status:** Exact-three loaded-code identity and control flow are **Confirmed
for Skyrim 1.6.1170 and the pine04 unattached capsule**; helper ABI and
quaternion arithmetic remain **Unknown**.

Schema 17 requires the direct call instruction at RVA `0xBE65FE` in the exact
SetRotation implementation `[0xBE65D0,0xBE665B)` to resolve to pinned target
RVA `0xA89B70`. Windows unwind metadata resolves that target to the unique
executable/readable range `[0xA89B70,0xA89C07)` (151 bytes), SHA-256
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885`.
Reachable Zydis analysis is complete and reports no direct calls or external
tail jumps, so the bounded helper closure has one member: `0xA89B70`.

Three fresh isolated processes agree on semantic digest
`15ac4e89712fd3835d43f7134261a8e3a82d4a25b406b04828eb938732f8d0a2` and
normalized-summary SHA-256
`3c4e7bc4bcf680605f0519eb6962fa2fbb069713dd638a039c5588f229649c9a` using
DLL SHA-256
`586bc4a6d2b5a26421768347aed97136f74426107cc76fa39b0ad32168edafb5`.
The final package SHA-256 is
`94551119bfaab5c487951b4d3598490781aabf5ebb5e078603595a82ae0d28ac`.
A ready pine05 control run contains no helper identity/range fields.

This proves identity and control flow only. It does not prove the helper's
ABI, SIMD association, register ownership, quaternion normalization, output
matrix layout, or behavior for other branches/inputs. No standalone
implementation, collision provider, generator, or CGID path is wired. See
ADR-0046.

## F-133 - Native SetRotation reproduces pine04 motion residuals

**Status:** Exact-three bounded mutation output is **Confirmed for one
unattached capsule on the controlled host**; general quaternion-to-matrix
arithmetic remains **Unknown**.

Schema 15 forces exact identity through the executable target in pinned
`hkpMotion` vtable slot `0x0D`, then reapplies the original captured pine04
quaternion. Three fresh processes agree on semantic digest
`4a32c553850d39bfe461ea122033ab6e796099b2150571f731f3e77cc371d17a`
and normalized-summary SHA-256
`70d5eeeb14dcd905adf0dbaea153318436bc51c64b21209675969449e09dd2ed`.
The body remains unattached; translation and capsule identity remain unchanged.

The identity intermediate is exact. Reapplying
`[0x3EFFEE83,0xBEFFDDB4,0x3F001030,0x3F0009B1]` restores both swept
quaternions and all nine original motion-column bits exactly, including the
three pine04 diagonals that a straightforward scalar binary32 expression
misses. The loaded matrix is therefore reproducible from the same quaternion
through native `SetRotation`, not an independent loader-only matrix.

A reciprocal-based trace expression matches all captured matrix-to-quaternion
bits across identity, positive-Z quarter turn, pine04, pine05, and pond fish,
but the exact native quaternion-to-matrix SIMD/association sequence is still
unresolved. No general offline conversion or production path is promoted.
Other branches, nested owner composition, reference/CELL transforms,
attachment, filters/materials, broadphase, ordering, scene membership, and
NGIO equivalence remain **Unknown**. See ADR-0044.

## F-132 - Exact quarter turn exposes native conversion residuals

**Status:** Exact-three controlled native output and standalone candidate
agreement are **Confirmed for one nonidentity owner matrix on the controlled
host**; general matrix conversion remains **Unknown**.

A private stock-derived pine05 input changes only its owner Ni rotation to the
exact row-major positive-Z quarter turn
`[0,0xBF800000,0,0x3F800000,0,0,0,0,0x3F800000]`. Runtime owner local/world
rotation preserves those bits. Three fresh isolated processes agree on
semantic digest
`23ec1f17a6e98bc6bbda6e24180994dea3fca235f20fcb2e7d16a1c78a1467ec`
and normalized-summary SHA-256
`1d1a742d6e36957e952461b476851a7bdae55ab674a4e8733661b428e7bd2e59`.

Both native swept quaternions are
`[0,0,0x3F3504F3,0x3F3504F3]`. Native motion columns are
`[0x33800000,0x3F7FFFFF,0,0xBF7FFFFF,0x33800000,0,0,0,0x3F800000]`,
not the exact transpose/copy of the signed-permutation owner matrix. This
disproves direct matrix copying and confirms the exact output only for this
input; it does not establish which internal quaternion normalization or
matrix-construction operations Skyrim uses.

The isolated placement contract now maps exact identity and this exact
quarter turn to their separately captured native outputs while preserving
serialized rigid translation and local capsule fields. Negative-Z quarter
turns, every other signed permutation, arbitrary finite matrices, nested owner
composition, reference/CELL transforms, attachment, filters/materials,
broadphase, ordering, scene membership, and NGIO equivalence remain explicitly
unsupported or **Unknown**. See ADR-0043.

## F-131 - Controlled mutation selects owner rotation, not rigid quaternion

**Status:** Complementary controlled-asset exact-three native output is
**Confirmed for one stock-derived capsule on the controlled host**; general
owner-path conversion and composition arithmetic remain **Unknown**.

A private copy of the exact pine05 input was modified in two independent ways.
The source asset and both derivatives remain ignored. In the first condition,
only the serialized `bhkRigidBody` quaternion changed from
`[0x3EFFCCF3,0xBEFFCE69,0x3F0018C5,0x3F00197E]` to exact identity
`[0,0,0,0x3F800000]`; the Ni owner rotation was unchanged. Three fresh
isolated processes reproduced the unmodified native result exactly: semantic
digest
`959d9a2739f2d5bc5d8b6eb9fb6da07605497c05ab3d63e44c89b350028d0292`
and normalized-summary SHA-256
`a28b7a0b4ddb0ab4968b094ae166c2c89ff96086bb1110e404353ed39a27583c`.
Both native quaternions, the motion matrix, AABBs, capsule fields, and nine
local rays are bit-for-bit unchanged.

In the complementary condition, only the serialized owner Ni rotation
`[0,0xBF800000,0xB7BAC000,0x3AC92F00,0x37BA8000,0xBF7FFFEC,
0x3F7FFFEC,0x33000000,0x3AC92E00]` changed to exact identity while the
original rotated rigid quaternion remained.
Three fresh processes agree on semantic digest
`bd8b1c597ababeb6caced08b5b4660c0350d08ff115d6f1da262354991185ffd`
and normalized-summary SHA-256
`c7c56beec6e6db13c278a6d2be7df8ca3117dc9b7c5bdffb7a6563bd6b27b0c3`.
Runtime owner local/world rotation, both native quaternions, and native motion
rotation all become exact identity. The motion AABB becomes the already
confirmed identity AABB, while local capsule fields and rays remain unchanged.

Together the conditions select the runtime owner transform as the causal
rotation source and disprove serialized rigid quaternion as that source for
the bounded fixture. Combined with F-130, capsule motion uses a mixed source:
owner rotation and serialized rigid translation. The isolated placement
candidate initially accepted exact identity owner-world rotation, copied
serialized rigid translation, omitted rigid quaternion as a placement input,
and otherwise failed closed. F-132 later adds one exact nonidentity lookup
without generalizing the conversion. Other nonidentity owner conversions,
nested owner composition, reference/CELL transforms, attachment,
filters/materials, broadphase, ordering, scene membership, and NGIO
equivalence remain **Unknown**. See ADR-0042.

## F-130 - One-ULP discriminator selects serialized rigid translation

**Status:** Exact three-run native output and standalone candidate agreement
are **Confirmed for one source-distinguishing stock capsule on the controlled
host**; general rotation, composition, and query equivalence remain
**Unknown**.

A bounded full-path catalog comparison ranked stock capsule assets by the
difference between serialized rigid placement and composed owner placement.
One schema-13 preflight reached the strongest Demand-surviving candidate but
was rejected before its ray classes were named and remains non-evidence.
Schema 14 explicitly binds hit bits `[1,0,1,1,0,0,0,0,0]` and hit types
`[body,none,body,body,none,none,none,none,none]`. Three fresh isolated
processes agree on semantic digest
`b042dbeb02587227dd75ba754427bd35b1986ee50e4621eee8b4bd0d543bb9ca`
and normalized-summary SHA-256
`25739d8603efb51f2b9b859fb9c7d098d140eab43056a80a887534f0a0633821`.

Native motion translation
`[0x00000000,0x40AEA6A1,0x3F666DC5]` equals serialized rigid translation
directly. Runtime owner-world Y `0x43BF0023` multiplied once in binary32 by
captured world scale `0x3C6A161E` yields `0x40AEA6A0`, one ULP below both the
serialized and native value. This disproves general component-wise binary32
owner-times-captured-scale translation while selecting direct serialized copy
for the bounded corpus. Owner-world Z multiplication remains equal and does
not independently distinguish the candidates.

The fixture's owner rotation is exact identity; its zero-XYZ serialized
quaternion with W `0x3F7FFFFF` accompanies exact identity motion rotation.
F-131 later selects owner rotation causally. The isolated mixed-source
placement candidate matches this fixture's local fields, translation, and
rotation; the x86 SSE ray candidate matches all nine exact local results,
expanding controlled coverage to 36 outcomes. Both remain disconnected from
provider and generation paths. General nonidentity owner conversion,
rotated/scaled bodies, parent/owner/reference/CELL composition,
attachment, filters/materials, broadphase, ordering, scene membership,
processor-independent normals, and NGIO equivalence remain **Unknown**. See
ADR-0041.

## F-129 - Native quaternions narrow arithmetic but preserve source ambiguity

**Status:** Direct swept-quaternion capture and exact-three agreement are
**Confirmed for four stock/DLC capsule fixtures on the controlled host**;
general loader arithmetic and transform-source causality remain **Unknown**.

Schema 12 adds bounded direct reads of both declared
`hkSweptTransform::rotation0` and `rotation1` values after the existing exact
unattached rigid-body identity. Three fresh processes each for pine05, pine04,
and the translated DLC1 branch agree exactly; quaternion0 equals quaternion1
within every fixture. The translated serialized W `0x3F7FFFFF` becomes native
`0x3F800000`. The nontrivial pine serialized/native pairs differ by one to
three ULP per component, establishing a missing conversion intermediate rather
than direct bit copying.

A catalog search selected a stronger multi-node stock capsule. One schema-12
preflight was rejected as non-evidence before its result classes were known.
Schema 13 then binds that fixture's exact classes and three fresh processes
agree on semantic digest
`1dcae327f91bb601df229eac67e1997b555787bf02b8ac67c39098a09959bf5c`
and normalized-summary SHA-256
`65365342ba48c2d870021a392ea6570a275155bec645dd8764ee695742c702a3`.
Its serialized rigid quaternion
`[0x3EFFFFFF,0xBEFFFFFF,0xBEFFFFFF,0x3EFFFFFF]` becomes identical native
quaternions
`[0x3F000000,0xBF000000,0xBF000000,0x3F000000]`. The native motion matrix is
exactly the standard signed-half result.

This fixture still does not select a causal source. Its composed runtime owner-
world rotation, transposed from the declared Ni row layout into Havok columns,
equals the native motion matrix exactly. Its serialized rigid translation
equals native motion translation directly, while owner-world translation
multiplied component-wise by captured world scale yields the same bits. Thus
serialized-rigid and composed-owner predictions remain observationally
equivalent. A straightforward binary32 quaternion matrix comparator matches
all nine components for pine05, the translated fixture, and pond fish, but only
six of nine for pine04; no general arithmetic candidate is promoted. ADR-0040
records this historical ambiguity; F-130 and ADR-0041 later resolve only the
bounded translation source.

## F-128 - Serialized rigid transform resolves translated capsule placement

**Status:** Exact three-run native output and standalone candidate agreement
are **Confirmed for one zero-XYZ rigid quaternion and translated stock capsule
on the controlled x86-64 host**; general placement and query equivalence remain
**Unknown**.

A five-master stock catalog found 252 capsule owners, including six assets with
nonzero serialized owner translation and none with non-unit owner scale.
Schema 11 names the two existing pine fixtures plus one DLC1 fallen-branch
fixture explicitly. An unknown capsule path or fixture/result mismatch fails
closed. Three fresh translated-fixture processes agree on semantic digest
`8f1754b708ce5fb929eac009f73172443140e74c90ed22649c955cb37cfc166b`
and normalized-summary SHA-256
`d0f6bdd805c14129f80f1d14e98b2e62609a8575799e0cc74dd72ece96622600`.

Private manifest schema 3 exposes the serialized rigid translation/quaternion
bits already retained by the parser. A fresh five-master run validated 4,832
binding-level primitive transform rows with zero malformed arrays. The
translated fixture's serialized rigid translation is
`[0xBF60120A,0xBFAC6E16,0x3F4E695C]`, exactly equal to native motion
translation. Its serialized quaternion has zero XYZ and W `0x3F7FFFFF`; native
motion rotation is exact identity. Serialized capsule radius/endpoint bits also
equal the native local capsule fields.

Owner translation times captured world scale numerically yields the same
translation bits, but direct serialized-rigid equality means that correlation
does not establish a loader conversion from owner transform. The local-ray
result classes differ from the pine fixtures, but the isolated SSE candidate
matches all nine exact
fractions, normals, types, and sentinels, bringing controlled exact coverage to
27 outcomes.

The corrected standalone placement candidate copies serialized rigid
translation and deliberately accepts only a zero-XYZ, positive-W quaternion,
which produces identity rotation in the exact fixture. It and the ray
candidate remain isolated from all generation paths. No conclusion is promoted
for general quaternion conversion, owner/parent/reference composition,
filters, materials, body attachment, broadphase,
multiple-body ordering, scene membership, processor-independent normals, or
NGIO collision equivalence. Schema 13 later establishes that direct rigid and
composed owner placement remain observationally equivalent; see F-129 and
ADR-0040.

## F-127 - Nine-ray corpus distinguishes cap/body and fraction boundaries

**Status:** Exact repeat output and candidate agreement are **Confirmed for 18
fixture/ray comparisons on the controlled x86-64 host**; general native query
equivalence remains **Unknown**.

Schema 10 expands each fixture with reverse cap A, inside-start, oblique body,
near-axis, clipped-fraction, and shortened-end cases. Three fresh processes
per fixture agree exactly. Both return hit bits `[1,0,1,1,0,1,1,0,0]`; the
near-axis hit is body for pine05 and cap A for pine04. A body ray initialized
with maximum fraction `0.25f` returns miss and preserves that fraction, its NaN
normal, invalid type/key sentinels, and zero hierarchy index.

The isolated x86 SSE candidate matches all returned fractions, normals, hit
types, and sentinels bit-for-bit on this host. The conventional analytic model
still matches classes but reaches 169,739 ULP error on pine05's near-axis hit,
showing why it cannot substitute for native arithmetic. This larger corpus
still does not cover a constructed tangent, the exact parallel threshold,
degenerate inputs, arbitrary shapes/rays, CPU-independent normal arithmetic,
or any attached scene. No compiler path is promoted. See ADR-0037.

## F-126 - Native capsule-ray transcription matches the bounded oracle corpus

**Status:** Bit-exact body/miss/cap results are **Confirmed for six schema-9
comparisons on the controlled x86-64 host**; general and CPU-independent native
equivalence remains **Unknown**.

A bounded semantic audit of the complete captured main range and its reached
helpers resolved the operation association and branch structure that the
conventional analytic comparator lacked. The clean-room standalone candidate
uses the observed closest-segment and closest-line paths, strict body/cap
tests, scalar square root, cap-sphere path, and x86 reciprocal-square-root
estimate plus one Newton refinement. It matches both fixtures' exact hit
classes, fractions, finite normals, and miss sentinels, eliminating the former
274-ULP maximum discrepancy within that corpus.

The contract reports hardware reciprocal-square-root use and is isolated from
all production collision and generation paths. X86 `RSQRTSS` is an approximate
processor operation, and the corpus does not yet cover tangency, parallel or
zero-length inputs, surface starts, clipped fractions, arbitrary capsules, or
scene behavior. The result therefore does not promote the candidate into the
catalog, BVH/provider, CLI, or CGID generator. See ADR-0036 and the loader-
conversion experiment.

## F-125 - Local capsule rays expose exact outputs and a hidden-return ABI

**Status:** Exact local `CastRayImpl` inputs, outputs, and the Skyrim calling
boundary are **Confirmed for two stock capsules and three fixed rays**; an
offline native-equivalent algorithm and all attached-scene behavior remain
**Unknown**.

The complete upstream input layout plus the pinned output layouts authorize
constructing the local ray records. A private complete loaded-function-range
audit shows that Skyrim returns `hkBool` through a one-byte hidden buffer in
RDX, not as the ordinary C++ `bool` declared by the pinned wrapper. Schema 9
therefore uses an explicit ABI shim and rejects a return value outside zero or
one. It records only the audited range metadata and SHA-256; no native code
bytes are retained.

Across both pine fixtures, three repeated fixed rays yield body hit, miss, and
cap-1 hit in that order. Fractions and normals repeat bit-for-bit per fixture;
the miss preserves fraction one, NaN normal, invalid extra info, invalid shape
and hierarchy keys, and hierarchy index zero. Shape identity/fields and the
unattached body relationship remain unchanged after the calls.

A clean-room conventional binary32 analytic capsule comparator reproduces the
three hit classes but not all exact fractions: the maximum observed difference
is 274 ULP. That comparator remains explicitly project-labelled evidence, not
compiler behavior. The result closes the first local native query boundary; it
does not authorize a collision-asset catalog to claim native-exact fractions or
normals, nor does it establish transforms, filters, attachment, broadphase,
multiple-hit ordering, or NGIO scene equivalence.

## F-124 - A distinguishing transform selects one separate-add capsule tree

**Status:** One binary32 association is **Confirmed within the explicitly
bounded separate-rounded-multiply/add family for two stock fixtures**; fused
arithmetic and all collision-query semantics remain **Unknown**.

Schema 8 supplies an exact project-owned orthonormal transform with nonzero
translation to the already authorized const capsule AABB virtual. It neither
mutates nor attaches the body. Two capsule fixtures each agree across three
fresh processes. A clean-room classifier enumerates all 15 commutative
addition trees over the translation and three separately rounded products.
Pine05 admits two candidates and pine04 five; their intersection contains only
`(translation + product2) + (product0 + product1)`.

This removes the schema-7 addition-order ambiguity inside that stated
candidate family. It does not prove that Skyrim's implementation uses separate
multiply and add instructions rather than a fused operation whose selected
outputs coincide. Nor does an AABB call establish ray/overlap behavior,
attachment, filtering, body/world membership, world-scale application,
reference composition, returned fractions/normals, or hit ordering. The
pinned headers still provide no complete local CastRay input/output layout, so
invoking that ABI without new evidence would be an unlabeled guess.

## F-123 - Native capsule AABBs match bounded endpoint/radius arithmetic

**Status:** Exact zero-tolerance identity and rigid-motion AABB results are
**Confirmed for two stock fixtures**; native accumulation association and all
scene/query semantics remain **Unknown**.

After exact capsule and rigid-motion identity, schema 7 calls the capsule's
native const `GetAabbImpl` with an explicit identity transform and with the
captured unattached body transform. Three processes for each of two different
pine capsules agree exactly. In both cases, identity bounds equal endpoint
component min/max expanded by radius in binary32. Motion bounds equal the
explicit `project_f32_v1` comparator: captured Havok columns transform both
endpoints with per-operation binary32 barriers, then radius expands the
component bounds. All 24 min/max components match exact bits.

The two fixtures distinguish endpoints and rotations but do not distinguish
every possible addition order inside the native endpoint transform. The result
therefore authorizes an explicitly project-labelled capsule AABB comparator,
not a claim that its intermediate association is Skyrim's general algorithm.
It also does not authorize game-space scaling, reference placement, native
membership, filtering, ray/phantom contact, or result ordering.

## F-122 - Runtime owner bits survive loading, but Havok rotation is converted

**Status:** Exact owner and rigid-motion field capture plus two stock outcomes
are **Confirmed**; the conversion algorithm and world placement remain
**Unknown**.

Schema 6 retains both runtime `NiAVObject` local/world transforms and the
unattached `hkpRigidBody` motion transform after exact owner/body identity.
Only declared 3-by-3/XYZ lanes are included. Null `NiNode` child slots are
absent graph edges rather than truncated objects.

Three fresh demands of `treepineforest05.nif` agree exactly. Its serialized
owner rotation, zero translation, and unit scale bits equal runtime Ni local
and world bits. Its native capsule fields also exactly repeat the serialized
mapping from F-121. The native Havok rotation contains the corresponding Ni
world columns with observed component differences no larger than `2^-22`;
this is not bit-exact conversion evidence and no rounding algorithm is inferred.

The preferred `treeaspen01.nif` fixture has a richer serialized owner transform,
but three final demands agree that its returned graph contains no collision
owner. This negative result prevents using serialized availability as evidence
of runtime collision membership. Exact offline capsule placement therefore
remains blocked on a demanded fixture with nonzero translation/scale and on the
conversion/query experiments recorded in UNKNOWNS.

## F-121 - Direct capsule loader fields preserve serialized bits

**Status:** Exact identity and one stock loader field mapping are
**Confirmed**; placement, attachment, and query semantics remain **Unknown**.

The schema-5 probe accepts a direct primitive root only after its vtable matches
the pinned AE `hkpCapsuleShape` identity (Address Library ID 227306), its full
0x50-byte declared object is readable, and bounded MSVC RTTI confirms the class
chain. It retains radius, both four-lane vertices, and both Skyrim world-scale
globals only as fixed-width float bits. No world attachment or physics query is
performed.

Three fresh isolated demands of the selected stock identity-owner capsule agree
exactly. Serialized radius and endpoint XYZ bits equal native radius and vertex
XYZ bits; each native W lane equals the same radius. The world-scale globals are
exactly 0.0142875f and 69.991249f in the observed runtime. This closes direct
loader field copying for that fixture but does not prove which scale/owner/
reference composition produces world query coordinates.

The accompanying stock first-failure classifier identifies 2,813 primitive-
ready owner-unavailable cells, including 1,842 whose first failing reference is
a capsule. Capsule is therefore the next evidence-supported offline shape
slice. It must remain explicitly non-native until owner placement and query
semantics are established.

## F-120 - Bounded direct-CELL slices reach the normalized scene provider

**Status:** Per-cell project assembly and stock census are **Confirmed**;
native scene completeness and collision equivalence remain **Unknown**.

Reference placement now assigns each winning REFR a stable nonzero project body
ID (`winning-record-id-plus-one-v1`) and preserves the owner triangle ordinal.
Owner attachment retains the exact serialized rigid-body layer byte. A bounded
one-CELL builder validates all snapshot/content relations, requires every
eligible direct reference to be owner-ready, places and sorts bodies/triangles,
and publishes no partial geometry on failure. Synthetic two-reference output
constructs one normalized BVH provider scene with distinct body keys.

The explicit diagnostic demand mode can decode geometry whose only physical
blocker is unresolved native RNAM merge, without clearing that blocker,
changing `blockedCell` membership, or affecting default demand. Every successful
slice sets `nativeSceneComplete=false`.

The controlled stock census assembles 1,336 candidate-bearing exterior slices,
2,866 bodies, and 1,859,729 transformed triangles. One excluded-only slice also
builds. All 1,337 retain native merge unknown; zero are native-complete. The
remaining first-failure cells classify as 1,266 physical-blocked, 236 asset-
unavailable, 4,966 owner-unavailable, 38 unsupported identities, and one
resource-limit. This closes the bounded per-cell assembly prerequisite but not
the evidence required to use those slices as exact generation collision.
