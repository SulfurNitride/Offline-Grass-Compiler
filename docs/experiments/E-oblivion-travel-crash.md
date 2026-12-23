# Experiment: crash while travelling with Oblivion's distant files

- Status: Open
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
- **Unknown:** who frees it; whether fast travel does the same.

## What will close it

The cause, a fix, and the same test without a crash in five runs with everything on.
