# Experiment: Oblivion sends faces to the graphics card at every draw

- Status: Closed on 2026-12-24. Found and measured; not in the plugin, by the user's decision: it is not about grass
- Priority: P2

## Question

Blackwood, east, is limited by the main thread. The [profile](E-oblivion-frame-time.md) showed some 12 % of it packing vertex buffers. Of what, and is
it needed?

## Found

The step `census 60` of the test plugin (`oblivion/oracle/src/Census.h`, `scripts/oblivion-census.py`), 3840x2160, OME, noon, one run:

- **Confirmed:** 57 packs a frame, 0.78 ms of a frame of 4.2, for the heads of five people. In about 4 % of them the model had changed.
  One face (1,275 to 1,918 corners) takes 40 to 60 us each time, and is sent up to four times a frame.
- **Confirmed** (code): these models are marked volatile (0x8000 in the flags at 0x2E of the data). `PrepareGeometryForRendering` (0x0077A310) packs
  volatile skinned models again for every pass, and `Do_RenderShape` (0x007693E0) puts them into the shared dynamic buffers.
- **Inference:** the game marks them so because lips and eyes can move.
- Draws outside grass: 906 a frame. 557 are objects, mostly rocks (0.7 ms); 198 are people (1.2 ms, with the packing).

## The fix

Not in the plugin. The working code is `oblivion/plugin/src/Faces.h` in commit 3ac56a5, with `[Experimental] KeepFaces=1`. Once a frame a volatile skinned model is compared with what was sent last. While the game
draws it, it is marked static, or changed, and has a buffer of its own. Nothing is guessed: places and directions are compared in full.

Median frame in ms, AI off, two runs each:

| | the game | KeepFaces |
|---|---:|---:|
| Blackwood, east | 4.66 / 4.67 | 4.29 / 4.30 |
| the same, with more people put there | 5.67 / 5.84 | 5.04 / 5.05 |

- **Confirmed:** 0.3 models a frame are sent, in place of 12 to 15 draws that each sent them.
- Faces look right in the pictures. The people stand differently in each run, so pictures cannot be compared point by point.
- In one of the two runs the first six frames after the people were put there took 17 to 33 ms; not in the other. **Unknown** why.

## Not covered

Talking and faces close up in a conversation, a real crowd in a city, ORC, travel, Windows. Teeth, eyes and other parts without a skin are
still sent each time.

These have to be tested before anyone uses it, for example in a mod of its own.
