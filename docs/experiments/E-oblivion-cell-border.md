# Experiment: the hitch at Oblivion's cell borders

- Status: Closed (2026-12-23)
- Priority: P1

## Question

A player saw a clear hitch when walking into a new cell. Is it ours, and can the change from
distant to real land be smoother?

## How the game does it

Source: `tes4decomp-public` 56de3ba, `src/TESShared`.

- **Confirmed:** the border is crossed half a cell late. The next cells load in the background from
  the border on; 2048 units later `TES::UpdateCurrentGridCell` (`TES.cpp:3433`) changes everything
  in one frame. Cells that are not ready by then are loaded in that frame.
- **Confirmed:** the distant objects of a cell are hidden in that frame (`GridDistant.cpp`,
  `UpdateDistant3DForWorld`), and its real ones are only queued. In between, the game shows an object's
  `_far` mesh in its place, if the object is "visible when distant" and has one
  (`ModelLoader.cpp`, `QueuedReference::QueueMe`, `UseDistant3D`).
- **Inference:** large objects without a `_far` mesh, which we merge by cell, have no such
  stand-in, and may be gone for a moment. Not looked at in game.
- **Confirmed:** for each distant cell that comes into view, about 55 at a border, the main thread
  asks whether `DistantLOD\<world>_x_y.lod` exists (`DistantLODLoader.cpp:983`): in the archives, then the
  game's folder, then `Data`. The base game has its lists in an archive; ours are 24,129 loose files.

## Test

OME list, Proton, 1280x720, 11 borders in the Great Forest at cell row 14, from cell -15 to -4, with
timers around the game's functions (removed again). The frame at each border:

| Files | 800 units/s | 1080 units/s |
|---|---:|---:|
| none of ours | 10 to 21 ms, once 51 | 10 to 19 ms |
| grass | 13 to 30 ms | - |
| grass, land, objects, trees (as released) | 133 to 161 ms | 131 to 160 ms |
| the same, plugin with the fix | - | 12 to 25 ms, two runs |

1080 units/s is a runner with Speed and Athletics at 255; 385 is one with 50.

- **Confirmed:** 118 to 148 ms of it were in `UpdateDistant3DForWorld`; with the fix 3 ms.
- The once 51 ms: a cell that was not ready. Single slow frames between borders come with and without our files.
- **Unknown:** how much it was on Windows, where a file is found faster.

## Result

`GrassCacheOB.dll` reads the folder's list once at the start and answers from it. For other names it
asks the archives only. Distant objects and trees look the same with it, seen from 20,000 units up
after 12 borders.
