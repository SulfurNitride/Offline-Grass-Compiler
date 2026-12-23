# Current findings

File paths in entries before 2026-12-21 are the old ones; the changelog entry
[New layout](CHANGELOG.md) maps them (`offline/src/X.cpp` is now
`core/src/<group>/X.cpp` or `skyrim/src/<group>/X.cpp`). Code named here that no longer exists is at the
tag `research-archive-2026-12`.

## 2026-12-23 - Fallout 4 loads our grass files, and its placement is known exactly

The same day: from a BA2 too, and its [collision](research/fo4-collision.md) is read completely.

**Confirmed** in game: the unmodified game draws grass from a file we wrote, and makes its own for
cells without one ([E-fo4-grass-files](experiments/E-fo4-grass-files.md)).

**Confirmed** by replay: given the game's random draws, our placement gives its bytes, for 323,334
plants, and its input comes from the plugins bit for bit. Those draws start from the clock, so the game's own layout differs in every run
([fo4-grass-placement](research/fo4-grass-placement.md)).

**Confirmed** in game: single plants can be hidden while the game reads a file, which clears
[settlements](research/fo4-settlements.md) in about a millisecond a cell.

**Confirmed** in game: its own reader also shows grass on cells that are not loaded, at little cost
([fo4-distant-grass](research/fo4-distant-grass.md)).

## 2026-12-22 - Fallout 4 can probably load our grass files itself

**Confirmed** from the game's code: the reader is there and switched off by a
setting; the writer is broken. **Unknown:** the result in game
([E-fo4-grass-files](experiments/E-fo4-grass-files.md)).

## 2026-12-21 - New Vegas can show cached grass on cells that are not loaded

**Confirmed** in game: a plugin can add and remove grass by cell beyond the
loaded land, for about 0.2 ms a frame with 6 cells at 720p. Its height against
distant land is not measured
([E-fnv-distant-grass](experiments/E-fnv-distant-grass.md)).

## 2026-12-21 - New Vegas grass can be built offline and loaded from a file

**Confirmed** in game on one load order: the compiler finds the same grass types
and densities as the game in all 4,954 recorded cases, and the game shows our
cache with grass kept out of objects.
[E-fnv-grass-cache](experiments/E-fnv-grass-cache.md).

## 2026-12-21 - New Vegas can draw grass from a plugin, also far away

**Confirmed** in game: Fallout: New Vegas has no grass cache, makes different
grass each time and does not check objects, but it accepts a plain list of
positions from a plugin, also for cells that are not loaded.
[E-fnv-grass-injection](experiments/E-fnv-grass-injection.md).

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

---

Entries from 2026-08 to 2026-10: [archive/FINDINGS-2026-08-to-10.md](archive/FINDINGS-2026-08-to-10.md).
