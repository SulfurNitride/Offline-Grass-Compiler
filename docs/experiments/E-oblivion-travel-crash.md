# Experiment: crash while travelling with Oblivion's distant files

- Status: Closed, 2026-12-24. The game frees a loading task twice; the plugin fixes it (`[Fixes] LoadingCrash=1`)
- Priority: P0

## Question

Why does the game crash on `cow` between far places when our distant files are
installed, and does fast travel do the same?

## Test (2026-12-23, OME list, Proton, files of release 1.0.0)

`scripts/run-in-game.py`, 40 jumps between ten places, 0.7 to 1.5 s apart,
`--ini General:bBorderRegionsEnabled=0` (else a message box stops the run).

| Files | Runs that crashed |
|---|---:|
| none of ours | 0 of 2 |
| grass and its plugin | 0 of 3 |
| grass, land, objects, trees | 2 of 2 |
| land, objects, trees, no grass | 2 of 2 |
| land only | 1 of 1, after 39 jumps |

Objects only and trees only: not finished.

## Results

- **Confirmed:** it also happens at a calm pace: twice while taking pictures, with
  4.5 s or more after each jump.
- **Confirmed:** four of the crashes are at 0x00433634, in `0x00433590`, called from
  `IOManager::LoadQueuedPriority` (0x00434020; names from the decompilation): it takes a
  finished task from the post-process queue and calls it through a bad table. The
  others jump to an address that is no code.
- **Inference:** the task was already freed. Our plugin does not use this queue; the
  distant files put more into it.

## Cause (2026-12-24)

A test plugin recorded every change of the tasks' reference counts, with thread and calls, until a run crashed. Names and lines:
tes4decomp-public `56de3ba`, `src/TESShared/`.

- **Confirmed:** the tasks to load are in a map that several threads use without locks. `RemoveAt` (0x00433380, `IOManager.cpp:503`) marks a
  node as removed, releases its task (0x00433406), and only then takes the node out. If another thread walks the map in between (`Find`,
  0x00432A60), it sees the mark, takes the node out and releases the task too (0x00432BA6). In the record both releases are 1 event apart, and
  the count is 0 while the finished-task queue still holds the task.
- **Confirmed:** the map of tasks by reference has the same fault (0x004BD780, `DistantLODLoader.cpp:1243`). `Remove` (0x004334B0,
  `IOManager.cpp:672`), which looks for the value and not the key, leaves the release to whoever takes the node out.
- **Inference:** more tasks (distant files) and other timing (instancing) only change how often the threads meet. None of our code is in the
  recorded calls.

## Fix

The first release is left out: at 0x00433400 and 0x004BD7FB the jump past it (`je`, 74 22) is always taken (`EB`). `FixLoadingCrash` in
`oblivion/plugin/src/Plugin.cpp`.

## Test of the fix

46 jumps in 80 s, mostly between the test room and the two cells where the crashes were, instancing on.

| Runs | Crashed without the fix | with it |
|---|---:|---:|
| grass | 1 of 4 | 0 of 4 |
| grass, 0.2 ms wait between mark and release | 2 of 4 | 0 of 4 |
| grass, land, objects, trees | 0 of 2 | 0 of 5 |

- **Confirmed:** with the wait, the threads met about 930 times in a run with the fix, and it finished.
- The distant files did not crash without the fix on this route, so that row only shows that the fix does no harm.
- **Unknown:** one crash of the same day, without the fix, was at 0x00707E5F, where a model with a freed property was copied. It may be the
  same fault or another one. If it comes back with the fix, it needs its own experiment.
- **Not tested:** fast travel, and Windows. The fault is in the game's code, so it is there too.
