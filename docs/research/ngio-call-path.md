# NGIO-to-Skyrim grass call path

## Scope

This audit describes the observable cache-generation and placement seams in
NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`. Relocation pairs are
SE/AE Address Library IDs as written upstream.

## High-level call path

```text
main menu opens
  -> GidFileGenerationTask created
  -> enumerate selected TESWorldSpace forms
  -> create coordinate jobs for [-64, 64] x [-64, 64]
  -> choose a center covering the most remaining uGrids cells
  -> resolve TESObjectCELL (20026/20460)
  -> move/load generation context at cell center (39657/40744)
  -> Skyrim queues grass work (13190/13335 family)
       -> Skyrim reads LAND/LTEX/GRAS
       -> Skyrim creates candidate position and GrassParam
       -> NGIO acceptance/cliff injection (inside 15212/15381)
       -> Skyrim builds grass instance data
       -> Skyrim saves GID (15204/15372 family)
            -> NGIO fixes writer and changes .gid to .cgid
  -> completion hook (13138/13278)
  -> mark covered neighborhood complete
```

## Scheduler evidence

- `GidFileGenerationTask::Begin` enumerates all loaded worldspaces after configured
  skip/only filtering.
- `GidFileWorldGenerateTask::Begin` constructs 16,641 jobs per worldspace.
- `FindBestTodo` scores each remaining center by how many jobs fall within the
  current `uGridsToLoad` square.
- `GidFileCellGenerateTask::Begin` resolves the cell via `20026/20460`.
- `Process` writes the cell center as `cell * 4096 + 2048`, then calls
  `39657/40744` through `PlayerCharacter`.
- Completion is tracked by queued counters and `WriteProgress` hooks.

The scheduler never calculates a blade position.

## Candidate interception

NGIO installs generated machine code inside relocation `15212/15381`. The patch
extracts:

- `TESObjectLAND*`.
- Candidate `x`, `y`, and `z` floats.
- A pointer to the candidate's terrain normal.
- A `GrassParam` or pointer-to-pointer depending on runtime family.

It calls `CanPlaceGrassWrapper`. A false return jumps past the engine's normal
instance-creation continuation. A possible cliff hit calls `GrassCliffHelper`,
which can replace `z` and the normal before allowing the engine to continue.

This is the best current oracle seam because it observes the candidate after
base generation and before final instance construction.

## Collision behavior exposed by NGIO

The exact pinned-source branches, runtime caveats, scene split, and wrapper
capture targets are maintained in the focused
[collision/cliff boundary note](../archive/research/ngio-collision-cliff-boundary.md).

### Ordinary candidate rejection

`RaycastHelper::CanPlaceGrass`:

1. Allows candidates in missing, interior, or unattached cells without testing.
2. Optionally exempts configured GRAS forms.
3. Optionally rejects configured land textures sampled at the point or five-point cross.
4. Builds a vertical query from `z - RayDepth` to `z + RayHeight`.
5. In default mode, tests a capsule phantom sized from GRAS bounds and
   `RayCastWidthMult`; another mode uses a box.
6. Filters bodies by configured Havok collision layers and ignore rules.
7. Rejects the candidate when a relevant penetration remains.

The conversion constant from game units to Havok units is `0.0142875`.

### Cliff relocation

`CreateGrassCliff` casts upward 600 units, restricts hits to configured cliff
forms, verifies GRAS slope limits, replaces height/normal, and checks four offset
vertical rays. It uses object/shape-specific allow and block rules and a wider
height tolerance for forms marked steep.

## Cache writing

NGIO relies on Skyrim's native cache writer. It:

- Sets `bGenerateGrassDataFiles`.
- Patches a broken SE write path.
- Rewrites `.gid` path suffixes to `.cgid` on save and load.
- Tracks completion after the engine write path.

Therefore, a standalone CGID writer is new work rather than a reusable NGIO module.

## Known engine-owned region

The function family around the following IDs deserves focused analysis:

| ID pair | Observed role |
|---|---|
| `15212/15381` | Candidate evaluation/instance construction; NGIO acceptance hook target |
| `15204/15372` | Grass creation/save path and cache write hooks |
| `15206/15374` | Cache load path and cell selection hooks |
| `15202/15370` | Grass evaluation/grid behavior; dense-mode and radius patches |
| `15214/15383` | Grass shape batching/count behavior |
| `15220/15385` | Grass shape capacity behavior |
| `13190/13335` | Cell add-grass task queue path |
| `13138/13278` | Grass task completion/write-progress path |

Names beyond the observed roles are intentionally not asserted yet.

## Immediate conclusion

Reverse-engineering should start at `15212/15381`, instrumenting both the entry to
the surrounding engine routine and the later point where transform/instance data
is committed. The scheduler and raycast code provide context and a future
compatibility target, but neither reveals candidate distribution or randomization.
