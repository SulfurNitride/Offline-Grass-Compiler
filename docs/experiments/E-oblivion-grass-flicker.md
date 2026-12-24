# Experiment: flickering grass in Oblivion

- Status: Open. The setting that a player blames is gone; the flicker itself was not seen here
- Priority: P1

## Question

Two players of 1.0.0 (Nexus, 2026-12-23) saw flicker. One: single tufts go on and off while moving, near
and far, at density 1 and 4 cells; `NearestFirst=0` ended it. The other: far grass only; density 1 ended it.

## What the plugin did

`NearestFirst` sorted the up to 228 plants of a group by distance, again and again while the camera moved.

- **Confirmed** (all 24 grass vertex shaders of `shaderpackage019.sdp`): what a plant looks like depends on its own
  four numbers, not on its place in the group. So sorting changes only the order of drawing.
- **Confirmed** (code, 0x007C47EE and 0x00812B52): with HDR on, grass is drawn with alpha blending *and* alpha test;
  without HDR, with the test alone. The pixel shader makes the texture's alpha 0 or 1 and multiplies it by the fade.
- **Inference:** so the order can show where grass fades and HDR is on. That explains far flicker, not near flicker.
- **Not reproduced:** a walk over the Gold Coast (cell -46 1, OME, HDR, 1280x720, one run each, `HideBehindHills=0`). Pixels that
  change for one frame and return, mean of 10,000: 2.5 sorted, 2.1 and 2.6 not. No difference. The median frame was 2.5 ms
  sorted, 2.4 ms not, so sorting saved nothing there either.

## Decision

Oblivion's plugin no longer sorts, and the setting is gone, so an old `.ini` does not bring it back. New Vegas keeps it:
nobody reported flicker there, and it saves up to 1.7 ms ([measured](E-fnv-grass-performance.md)).

## Also found: the hill check

`HideBehindHills` looks at every fourth plant of a group, so it can hide a group of which a few plants are in sight.
Replayed offline on Tamriel at density 2 (5 places, a step of 32 units):

| | plants wrongly hidden | plants that pop in or out a step |
|---|---:|---:|
| every fourth, sorted (1.0.0) | 48 to 74 | 11 to 26 |
| every plant | 0 | 0 |

That is out of 60,000 to 260,000 in sight, and with a fixed order it is about the same, so it is not what the player saw.
Every plant costs three times the time. Comparing plants with the skyline around the eye, made once a round, costs less
than today: at 0.3 ms a frame a round took 4 to 6 frames, against 5 to 22. Ordering plants by place hides no more. Not built.

## To close

A player with the flicker tries the next build. If it stays: HDR on or off, antialiasing, and mods that replace shaders.
