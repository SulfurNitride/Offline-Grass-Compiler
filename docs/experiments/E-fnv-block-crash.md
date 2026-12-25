# Experiment: New Vegas crashes when the camera moves fast over the distant view

- Status: Answered, 2026-12-25; repaired by our game plugin (`DistantLoading.h`)
- Priority: P0

## Question

A play session with the draft of 1.1.0 crashed at 0x0044DD9D while the free camera (`tfc`) flew backwards fast. Why, and is it our doing?

## Test

`fallout-nv/oracle/steps/dash.py`: the free camera makes sudden dashes over the Mojave. Game 1.4.0.525, the "Extended" list, Proton,
hidden, 1080p with 2x MSAA. The runs that crashed did so within about 20 s of flight.

| Distant view | Runs that crashed |
|---|---:|
| ours: land, objects and trees, in archives | every run (11) |
| ours, loose files, without our plugin | 1 of 1 |
| ours, only one or two of land, objects, trees | 0 of 6 (one run each) |
| the list's own packs (one of 3 with our grass and plugin) | 0 of 3 |
| the game's own | 0 of 2 |

Long, even flights did not crash.

## Cause

Seen by recording every change of the loading tasks' owner counts, with thread and place in the code.

- **Confirmed:** when a piece of the distant view goes away or changes its detail, the game drops its loading task (0x0044AC40). If a
  thread is working on the task (state 3), the game waits for it. It does not hold the task meanwhile.
- **Confirmed:** the thread finishes, takes the task out of the piece (0x006FAA03) and releases it. The count reaches 0 on that thread, and
  the task is freed. The main thread then goes on with it: 0x0044AD6B, 0x0044DD9D, or a crash elsewhere in memory.
- **Confirmed:** a drop in state 1 (not started) kept its owner, as it should.
- **Inference:** the fault is the game's. Our complete set makes it far more likely, since single parts and other packs did not crash. Why
  exactly is **Unknown**; in one run each, the game dropped 80 tasks with the list's packs and none had textures still loading.

## Fix

The eight places in the code of distant land and objects that drop a task hold it until the drop is done. If the count was already 0,
nothing is done. A gap of a few instructions stays between the game reading the task and our hold.

The game's other twelve calls of 0x0044AC40 are left alone: no crash was seen there.

## Test of the fix

The same three routes (seeds 7, 8, 9; 45 s each), our complete distant view:

| Plugin | Runs that crashed |
|---|---:|
| as in the draft of 1.1.0 | every run (seed 7: many runs, 8 and 9: one each) |
| with the fix | 0 of 3 |

Memory did not grow over the flights (706 to 716 MB). `dash.py` belongs to the checks before a New Vegas release, as do the jumps with `cow`:
the jumps wait until all is loaded, so they never found this.

**Not tested:** Windows, and other lists.
