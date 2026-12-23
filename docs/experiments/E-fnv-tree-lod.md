# Experiment: tree LOD for New Vegas

- Status: Built; the same trees as xLODGen's, seen and hidden in game like its
- Priority: P1
- Closes when: flown past in game, with frame times beside xLODGen's

## Question

Can we make New Vegas' distant trees as xLODGen does?

## Answer so far

Yes. `fnv_grass_compiler --lod FOLDER` (`core/src/gamebryo/NestedTreeLod.cpp`) makes all 19,028 trees that xLODGen makes
from the same mods, in nine worldspaces: same file, FormID, place and size (**Confirmed**). In the Mojave 18,359,
nearly all one shrub: its Joshua trees and yuccas are [objects](E-fnv-object-lod.md). 1 and 8 threads and Windows
give the same bytes.

**Different from xLODGen:**

- Without a pack's picture we use the game's own, `textures\trees\billboards\<model>.dds`, with the size from the TREE
  record. xLODGen leaves such trees out.
- A tree is turned as its reference is. xLODGen turns it at random, so two runs of it differ.

## What the user needs

**Confirmed** in game, with an atlas painted magenta:

- **A plugin that marks the trees "Has Tree LOD"** (flag 0x40 of the base object). `FalloutNV.esm` marks none, so
  without one we write no trees and say so. The game hides a distant picture only for marked objects; for
  others it stays and shows through the real tree. xLODGen needs the same.
- **`bUseDistantTrees=1`** and `fTreeLoadDistance` above 0, both in `[TerrainManager]`. Viva New Vegas has them off.

## Which trees (xEdit `53bfa88`, `Core/wbLOD.pas` 2572-2720)

- TREE, STAT and ACTI with flag 0x40 and a picture. STAT and ACTI with a `_lod.nif` are objects instead.
- Not when disabled at the start, with an enable parent, or tilted by more than 30 degrees.
- A pack's picture is `textures\terrain\lodgen\<plugin>\<model>_<FormID>.dds`, with a `.txt` beside it for size and shift.
  FormID and plugin are where the object first appears.

## The files (Confirmed)

Little endian, no padding.

`Meshes\Landscape\LOD\<W>\Trees\TreeTypes.lst`: a count, then per type its number, width, height, the
left, top, right and bottom of its picture in the atlas (0 to 1), and 0.

`<W>.Level8.X<x>.Y<y>.dtl` in the same folder, one for 8 x 8 cells, x and y its south-west cell, counted in
steps of 8 from the corner in the LOD settings: the number of groups, then per group its type, a
count, and per tree x, y, z, turn (radians), scale, FormID and 8 zero bytes.

**The FormID's first byte** is 0 or 1: 1 when the plugin that *last changed* the reference has masters
(`TESForm::GetFormIDAsSaved`, 0x485B60). With the plugin that has the reference first, 896 pictures in the Mojave
were never hidden: 42,508 magenta pixels near the camera in one view, 0 with the right one, as with xLODGen's.

All worldspaces share one atlas, `Textures\Landscape\Trees\TreeDeadLod.dds`. **Not made:** `TreeSwampLod.dds`,
which xEdit writes for Fallout 3's Point Lookout.

## Limits

- A picture is at most 512 pixels a side.
- The atlas is not compared by eye with xLODGen's beyond the views above.
- Marking the trees from our own plugin, so that no other is needed, is an idea, not tried.
