# Experiment: where Match NGIO's object check falls short (Improved mode audit)

Date: 2026-12-20. Status: measured on three load orders; change 1 built
(`--improved`, below). Output of Match NGIO is unchanged (verified, below).

> 2026-12-21: this experiment is closed. The Match NGIO classification and
> the object boxes described here were removed (code at the tag
> `research-archive-2026-12`). The comparison of `--improved` with Match NGIO
> remains as `--improved-audit FILE`.

## Question

Where does Match NGIO (`--mode object-aware`) remove grass that has room,
and where does it keep grass inside objects? How much grass does each
candidate Improved rule (ADR 0125) change, measured per check against
Match NGIO's own decision?

## Method

`OGC_IMPROVED_AUDIT=FILE` (research only) classifies every check Match NGIO
makes, in `NgioWorldSceneQuery::Audit` (`offline/src/NgioCollisionWorld.cpp`),
and writes counts by cause and the objects involved (base form, model path)
as JSON. The check's result is not changed. The radius search pass is not
audited, so the audit's check count equals the run's `object-aware-summary`
count.

The **Improved test** used here is the grass instance's own space: a capsule
from z - 5 to the top of the grass bounds (GRAS OBND max z, at least 1),
with radius the larger half-span of the bounds, against every object (no
load window), on NGIO's layers (1 2 13 20 31). Scale variance is not applied
(bounds unscaled). Each check gets one primary cause:

| Cause | Meaning |
| --- | --- |
| removed-by-both | NGIO removes it; the Improved test also hits |
| kept/1-overhang-room | NGIO removes it; its own space is clear, also at NGIO's radius: NGIO's hit is above the grass |
| kept/3-narrower-than-ngio | NGIO removes it; clear at the grass's half-span, not at NGIO's radius |
| removed/2-footprint-clip | NGIO keeps it; the Improved test hits an object NGIO's scene holds |
| removed/4-outside-ngio-grid | NGIO keeps it; only an object outside NGIO's load window hits |
| kept-by-both | neither removes it |

For checks the Improved test keeps, gaps that may remain are counted too
(not exclusive):

- **#8 excluded layer:** the same capsule on every collision layer hits.
- **#5/#6 no usable collision:** a box from the base's OBND (one per enabled
  reference whose model has no collision, failed to decode, is missing, or
  has undecoded shapes) overlaps the capsule. Boxes over-cover the object
  (upper bound), and the lowest-index box is reported first.
- **#9 buried:** a ray from the ground point 4,096 units up meets first a
  triangle that faces up, i.e. the point is seen from inside a solid if the
  mesh is wound outward. Also used to split `kept/1` by the surface above:
  D (faces down: an underside), H (convex piece), U (faces up), N (none).

Winding check: the signed volume of each collision triangle mesh (4+
triangles, model frame).

Runs: `captures/private/stage2/improved-audit/run.sh` (private), Match NGIO
settings from `bench/ray-args.txt` (NGIO defaults) plus
`--ngio-extend-grass-count`, no cliffs, derived capsule radius.
Vanilla: Skyrim.esm, Update.esm, Dawnguard.esm, HearthFires.esm,
Dragonborn.esm with `Skyrim - Meshes0/1.bsa`, `Skyrim - Misc.bsa` and
`Skyrim_Default.ini`.

## Results

**Confirmed (run): output unchanged.** With the audit on and off, every
cache is byte-identical (Frostbound 7,371 leaves, vanilla 7,610, 1,135-plugin
list 16,066). The 1,135-plugin output with the audit off is also identical to
the stored pre-change benchmark (`bench/ngio`, hash `58224ce41d477acd`).
Audit cost: Frostbound 4.75 -> 5.41 s, vanilla 4.07 -> 5.97 s, large list
13.38 -> 16.94 s.

**Confirmed (measurement): counts per check.**

| Cause | Frostbound | Vanilla (5) | 1,135 plugins |
| --- | ---: | ---: | ---: |
| checks | 11,259,230 | 20,387,472 | 61,006,923 |
| NGIO removes | 777,118 | 1,039,739 | 3,790,443 |
| removed-by-both | 686,094 | 774,270 | |
| kept/1 overhang room, surface D or H (open below) | 6,146 | 23,451 | 34,526 |
| kept/1 overhang room, surface U (inside a solid) | 83,676 | 238,994 | 455,925 |
| kept/1 overhang room, nothing straight above | 1,138 | 3,024 | |
| kept/3 narrower than NGIO's capsule | 64 | 0 | 0 |
| removed/2 footprint clip (full half-span) | 830,215 | 566,882 | 3,125,607 |
| footprint clip at half the half-span | 343,795 | 174,472 | 1,284,109 |
| removed/4 object outside NGIO's grid | 3,882 | 4,224 | 95,460 |
| #8 other layer, at grass half-span | 378,806 | 555,264 | 396,329 |
| #8 other layer, at NGIO's radius | 170,965 | 400,909 | 166,547 |
| #9 buried, kept by NGIO | 314,497 | 795,935 | 3,478,444 |

Grass half-spans on Frostbound: 646,024 checks under 15 units, 1,409,751
at 15-30, 6,794,723 at 30-60, 2,408,732 at 60 or more. Vanilla has none
at 60 or more.

**Overhangs.** The `kept/1` objects are mostly mountain and cliff meshes
(`MountainTrimSlab`, `MountainCliff02`, `MountainCliffSlope`, `RockCliff*`),
and 92% / 90% / 92% of `kept/1` checks see an up-facing surface first.
The open-below cases (D, H) are tree canopies (`SoulCairnTreeGroup01_L1`,
`ReachCliffTree*`, `ReachTree*`, juniper), ice floes and icebergs, and cliff
lips. No bridge or arch appears in the top objects.

**Inference (84% of meshes):** collision triangle meshes are wound outward:
2,994 of 3,564 Frostbound meshes have positive signed volume, 563 negative.
So "U" is grass inside a solid, and the overhang rule as written in ADR 0125
("keep grass when its own space near the ground is clear") would keep about
84,000 / 239,000 / 456,000 instances inside mountains unless it also tests
for being inside a solid. Not yet seen in game.

**#9 buried.** The top objects are the same mountain, cliff and iceberg
meshes; most (76% Frostbound) have nothing within 150 units above, which is
why NGIO keeps them. These instances are hidden by the rock; removing them
would cut 3.0% / 4.1% / 6.1% of the grass NGIO keeps (a performance gain).
Depends on the winding inference.

**#2 footprint.** The removed instances sit at the foot of the same
mountains and rocks. The full OBND half-span is large for Frostbound's grass
(over 30 units for 82% of checks), so the full-footprint rule would remove
7.9% of the grass NGIO keeps on Frostbound; half the span removes 3.3%.
How much clipping looks wrong is a visual question.

**#8 layers.** Layer 9 (trees: trunks of `TreePineForest*`, `TreeAspen*`)
and layer 15 (non-collidable: `FallForestShrub*`, `SoulCairnShrub*`,
`ReachShrub*`) account for nearly all. Layer names are from Skyrim's
collision layer list (Inference: not checked against source here).

**#5/#6 no usable collision.** The boxes are dominated by effects (steam,
blowing snow, drips, mist), sky, markers, water planes and fog: 6.19 M
Frostbound checks, all not solid. Without those, the top objects are shrubs,
thickets, bushes and branch piles (about 57,000 Frostbound, 74,000 vanilla,
291,000 large-list checks, upper bound): plants, where grass looks natural.
Undecoded shapes (#6) touch 11 Frostbound and 308 large-list checks.

## What it means for Improved mode

1. The overhang rule needs an inside-solid test to be safe; with it, the
   rule keeps few instances on these load orders (6,146 / 23,451 / 34,526,
   mostly under tree canopies and ice) and removes many buried ones.
2. The footprint rule (#2, #3) is the largest visible change and needs a
   size choice, best decided by looking in game.
3. #4 (all objects) is small: 3,882 / 4,224 / 95,460.
4. #5 and #6 matter little for these load orders.

## Open

- **Hypothesis:** "U" means inside a solid for open meshes too (signed
  volume is reliable only for closed meshes). Test: in-game look at sample
  coordinates from each class.
- **Unknown:** the RNG cascade of an actual Improved build (a rejection skips
  the engine's register reload, so later instances in the cell shift); this
  audit counts per check only.
- OBND is a box; the visual grass footprint is smaller (#7, later).

## Change 1: `--improved` (built)

Rule (ADR 0125 amendment 2026-12-20): reject when the grass's own space
(z - 5 to bounds top, NGIO's capsule radius, every object, NGIO's layers)
touches an object, or when the first surface within 4,096 units straight
above is an up-facing triangle. Code: `NgioWorldSceneQuery::EvaluateImproved`
and `SolidAbove`; unit test `ImprovedDecision` (6 cases).

**Confirmed (runs):** deterministic (two runs per load order give identical
caches); Match NGIO output unchanged with the final build (Frostbound
`b61a8e92213ebe3f`, large list `58224ce41d477acd`). Faster than Match NGIO:
Frostbound 4.32 s (Match NGIO 4.75 s), vanilla 4.27 s (4.07 s), large list
12.02 s (13.38 s).

**Confirmed (measurement, `OGC_IMPROVED_AUDIT` with `--improved`):** change
against Match NGIO's decision for the same check. Check counts differ from
Match NGIO's because a changed decision shifts the engine's random sequence
for later candidates.

| | Frostbound | Vanilla | 1,135 plugins |
| --- | ---: | ---: | ---: |
| checks | 11,139,549 | 20,099,828 | 59,339,011 |
| kept: room under the object (NGIO removed) | 25,896 | 68,981 | 144,830 |
| removed: inside a solid (NGIO kept) | 149,760 | 289,042 | 1,785,287 |
| removed: object outside NGIO's grid | 1,855 | 2,433 | 30,963 |
| removed by both | 739,588 | 970,013 | 3,557,243 |

Newly kept grass is under rock lips (`DirtCliffsCornerIn01`), tree canopies
(`SoulCairnTreeGroup01_L1`, `ReachCliffTree*`) and ice floes. Removed grass
is under mountain and cliff meshes (84% / 77% / 84% landscape in the top
200 objects), plus Soul Cairn platforms and spires and building footprints
(Blue Palace, `Inn01`, Nordic walls).

**Slice check (offline).** `OGC_IMPROVED_SAMPLES=N` writes every Nth changed
check with vertical slices (planes through the point along x and y) of every
triangle within 400 units, coloured by facing. Rendered panels
(`captures/private/stage2/improved-audit/slices/`, private; renderer kept in
the session scratchpad) show for 16 random "inside a solid" samples the grass
under up-facing mountain surfaces 100-650 units above, or under a floor with
walls around it; and for 16 random "kept" samples a closed shape with a
down-facing underside above the grass. **Inference:** the rule does what it
is meant to on these samples. Not yet seen in game.

## Change 2 and 3: footprint and tree trunks (built)

Rules (ADR 0125 amendment 2026-12-20), checked in order after the own-space
check of change 1, first hit decides:

- **Footprint (`--improved-footprint F`, default 0.25):** a capsule as wide
  as a share F of the grass's width (OBND's larger span; radius F x width / 2,
  never under NGIO's radius) against every object on NGIO's layers. Its
  round ends stay inside the grass's own span: lowest point z - 5, highest
  the bounds top (when the span is shorter than the diameter, one sphere at
  its middle). `0` turns it off.
- **Tree trunks (on; `--improved-no-trunks` turns them off):** layer 9
  (`L_TREES`, not in NGIO's default layers) at NGIO's radius in the grass's
  own space. Skipped when the layer list already has layer 9.

Code: `NgioWorldSceneQuery::EvaluateImproved`; unit test
`ImprovedFootprintAndTrunks` (6 wall cases and a buried rock).

**Confirmed (slices):** a first version used the full capsule from z - 5 to
the bounds top, whose bottom sphere reached a radius below the ground. Of 16
sampled Frostbound footprint removals most were rocks buried 10-40 units
under the terrain, not grass poking into anything; it removed 94,021 on
Frostbound. Keeping the capsule inside the grass's span cut that to 14,509;
16 new samples show rock faces, cliff walls and driftwood rising beside the
grass within its height. Trunk samples show no triangles in the slices
because trunks are convex pieces, which the slice renderer does not draw
(**Inference**: the trunk objects are all tree models, e.g. `TreeAspen05`,
`TreePineForest01`).

**Confirmed (runs):** deterministic (audit on and off give identical
caches); Match NGIO unchanged (Frostbound `b61a8e92213ebe3f`, large list
`58224ce41d477acd`). Times with `--improved`: Frostbound 4.42 s, vanilla
4.62 s, large list 12.78 s.

**Confirmed (measurement):** change against Match NGIO's decision.

| | Frostbound | Vanilla | 1,135 plugins |
| --- | ---: | ---: | ---: |
| checks | 11,084,836 | 20,024,751 | 59,247,647 |
| kept: room under the object | 23,860 | 68,558 | 134,239 |
| removed: inside a solid | 147,976 | 288,913 | 1,773,559 |
| removed: footprint clip | 14,509 | 1,191 | 87,882 |
| removed: tree trunk | 32,122 | 44,475 | 3,224 |
| removed: object outside NGIO's grid | 1,880 | 2,439 | 30,948 |
| removed by both | 737,404 | 967,858 | 3,549,280 |

Footprint at half the width (`--improved-footprint 0.5`) removes 97,575 /
34,121 / 411,099: 5 to 30 times the quarter. The quarter stays the default.

**Unknown:** why the large list has few trunk removals (3,224). Likely its
tree mods give trunk collision on a layer NGIO already checks (so "removed
by both"), or no trunk collision; not checked.

## Change 4: visual meshes, #7 (built)

Rules (ADR 0125 amendment 2026-12-20): for each model without usable
collision (`ExtractNgioVisualSolids`), walk the scene from the first root
(its own transform replaced by the reference's) and keep the triangles of
`BSTriShape`, `BSMeshLODTriShape`, `BSSubIndexTriShape`, `NiTriShape` and
`BSLODTriShape` shapes that have a `BSLightingShaderProperty`, no alpha
blend (NiAlphaProperty flag 0x1) or test (0x200), no decal (SLSF1 bits
26-27), no tree animation (SLSF2 bit 29), no LOD or cloud shader type (8,
9, 13, 15, 17, 18, 19), and no skin. A model is closed when at least 95%
of its edges are shared by exactly two triangles and its signed volume is
positive: then layer 62, used by the own-space, footprint and inside
checks; else layer 61, own space and footprint only. Neither layer is in
NGIO's mask. Not read: `BSDynamicTriShape`, `NiTriStrips`, shapes reached
only from extra roots (reported in `visual_shapes`).

**Confirmed (cross-check):** see RESEARCH_LOG 2026-12-20 "Visual meshes
(#7) built and measured": the decoder agrees with nifly 965a1da on every
shape both read.

**Confirmed (slices):** branch piles and driftwood removals are grass
standing in the wood; Whiterun district terrain LOD removals are grass
buried 30-80 units in the LOD ground sheet; young conifer clusters are
trunk and branch geometry at the grass point. Before the closed rule,
`Markers\BlackPlane01` and city LOD sheets removed grass far under them as
"inside"; with it, 0 / 2 / 494 inside removals remain.

**Confirmed (measurement):** removals added by visual meshes.

| | Frostbound | Vanilla | 1,135 plugins |
| --- | ---: | ---: | ---: |
| own space | 3,179 | 3,009 | 31,883 |
| footprint | 1,212 | 146 | 9,724 |
| inside a closed mesh | 0 | 2 | 494 |
| total | 4,391 | 3,157 | 42,101 |

Match NGIO unchanged; `--improved-no-visual` reproduces the change 2/3
caches. Large list 10.4 s with `--improved` (+0.2 s).

**Unknown:** whether the game draws shapes reached only from extra roots;
whether open sheets that are LOD stand-ins are shown near the player (if
not, grass touching them is removed where it would be visible).

