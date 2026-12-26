# Experiment: Tale of Two Wastelands

- Status: Open. Grass and the distant view load and look right; not offered yet
- Priority: P2
- Closes when: played for longer without a crash, and the tool was started from Mod Organizer in such an instance

## Question

Does what we make for New Vegas work with Fallout 3's lands in it?

## So far

2026-12-25, a large mod list for Tale of Two Wastelands, run with `scripts/run-in-game.py` (game name `TTW`), 1.4.0.525, Proton, DXVK:

- **Confirmed:** the compiler builds all 39 maps, and the New Vegas game plugin loads the result as it is.
- **Confirmed:** 14,300 distant trees in the `Wasteland`, as many as in the list's own packs. **Refuted:** that those show 24,385 more. These
  are one bush (24,374 times) and 11 elms that no plugin marks "Has Tree LOD"; the packs leave them out too.
- **Confirmed:** `mo2-plugin/tests/test_new_vegas.py` passes with this list, so the window builds and installs all of it. Mod Organizer's own menu, which
  knows this game as `TTW`, was not tried.
- **Unknown:** long play, and Windows.

Reported and left out: three models of a kind we do not read, `landscape\burntground01.dds` (not found), and 18 collision shapes of `bhkSPCollisionObject`.

## Too many points

With High the game crashed outside Vault 101 at 0x00E8C00D, and with a lighter build when flying fast.

- **Confirmed** by a hook on the device and DXVK's log: `CreateVertexBuffer` fails (0x8876086C, "Failed to map Vulkan memory"), and the game
  uses the missing buffer. Direct3D keeps each mesh (72 bytes a point) in the game's 4 GB of addresses. A crash log that shows 1.5 GB in use
  does not count what is reserved: about 220 MB were free.
- **Confirmed:** it was refused with about 1,270 MB of buffers. What our files say (near range within 40,000 units, far within 130,000)
  gave 969 MB where the game made 1,038.
- The land of Fallout 3 has over 45,000 dead trees, to which we gave branches, and rubble of 1,000 triangles that lies there 1,000 times.

So now: a coarser model in the far range, off by a pixel at 4K at most; rubble that lies about in great numbers is coarser; and a limit for each
map (`mostPoints` in `NestedObjectLod.cpp`). Over it, fewer trees have branches and fewer things we made a model for are shown from
far. What a mod has a model for always stays.

| `Wasteland` | Objects loaded at the worst place, from the files | Mapped by DXVK at most, same flight | Frame at 4K, four views |
|---|---:|---:|---:|
| the list's own packs | 275 MB | 536 MB | 6.3 to 8.8 ms |
| Medium | 427 MB | 744 MB | 6.6 to 9.5 ms |
| High | 479 MB | 808 MB | 6.7 to 9.8 ms |
| High, branches limited only | 1,013 MB | 1,400 MB | 7.3 to 10.9 ms |
| High before | 1,919 MB | crashed | crashed |

One run each, with our grass to 12 cells. In still pictures High looks as before, and nothing was found that the packs show and ours do not, but for
the trains, which we leave out as they move. What [both lacked](E-fnv-object-lod.md#models-that-lack-parts) is there now.

Not a test: moving the *player* 36,000 units a second over the land crashes this list without any of our files.

## Stutter and frame time

2026-12-26, `Wasteland`, High, 3840x2160, 4x multisampling, no frame cap, grass to 12 cells, Ryzen 9800X3D, Radeon RX 9070 XT, actors' AI off. The path is
one a player flew. Main-thread samples from `core/include/ogc/gamebryo/Sampler.h`, read with `scripts/new-vegas-profile.py`.

- **Confirmed:** the longest stops (0.25 to 0.3 s, and 0.6 s in the player's own session, not sampled) are the game's "Loading Area (Player)...": the player's cell
  still has parts to load, and 0x00943964 waits in 0x00C3DFA0 until the loading queue is empty. 87 % of the time of frames over 60 ms.
- **Confirmed:** three flights at 14,000 units a second with the list's packs had it at the same places: 8 to 10 frames over 30 ms, longest 264 to 278 ms.
  With ours 9 and 13 in two whole flights, and 8 in a later one; longest 252 to 315 ms.
- **Confirmed:** at 2,500 units a second no frame took over 29 ms.
- Frames of 14 to 60 ms have no single cause: the driver 22 %, waiting 21 %, moving the grid of loaded cells (0x00452580) 18 %.
- **Refuted:** that the game's memory allocator takes a quarter of the time. That came from old return addresses on the stack. Following the frames it is 3 %.

One of four flights with ours crashed (C0000417 at 0x00EC7C62, called from 0x00B03E48) while the game dropped the model of a bush (`WastelandUndergrowth01.spt`).
The same crash was [seen once with the game's own land](E-fnv-land-lod.md). **Unknown:** the cause.

Median frame, ms, one run each:

| | hill | north | east | woods |
|---|---:|---:|---:|---:|
| as it is | 8.05 | 9.69 | 6.31 | 8.94 |
| far grass with multisampling too (`SmoothCells=99`) | 8.59 | 11.49 | 6.27 | 10.55 |
| `ThinWithDistance=1` | 7.32 | 7.54 | 6.01 | 6.90 |
| grass to 8 cells | 7.70 | 8.41 | 5.96 | 7.59 |
| grass to 2 cells | 6.66 | 6.60 | 5.60 | 6.07 |
| no grass | 6.14 | 6.04 | 5.39 | 5.53 |
| no multisampling | 5.17 | 5.35 | 4.56 | 5.21 |
| at 1280x720 | 4.33 | 3.64 | 3.73 | 3.38 |
| the list's packs, our grass | 7.38 | 8.84 | 6.29 | 8.57 |

- **Confirmed:** the graphics card is the limit at 4K. Grass beyond two cells costs 0.7 to 3.1 ms, near grass 0.2 to 0.6.
- **Confirmed:** in still pictures of `north` and `woods` the thinned grass looks nearly the same. **Unknown:** whether it shows from the ground or in motion.
