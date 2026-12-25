#!/usr/bin/env python3
"""Prints a flight of the free camera in short, sudden dashes over the Mojave, so that the
game drops distant land while it loads. Arguments: seed (7), seconds (45)."""
import random
import sys

seed, seconds = (int(value) for value in (*sys.argv[1:], "7", "45")[:2]) if len(sys.argv) != 2 else (int(sys.argv[1]), 45)
draw = random.Random(seed)
steps = ["frames 200", "cmd tgm", "cmd tcl", "cmd tm", "cmd tai", "cmd set timescale to 0", "cmd set gamehour to 12",
         "cmd cow WastelandNV -18 0", "ms 4000", "cmd player.setpos z 9000", "cmd player.setangle x 10",
         "cmd player.setangle z 73", "ms 1000", "label start", "cmd tfc", "ms 500"]
x, y, time, dashes = -72152, 643, 0, 0
while time < seconds:
    speed, length = draw.choice((40000, 90000, 150000)), draw.choice((.06, .12, .2, .35))
    east, north = draw.choice((1, -1)), draw.choice((1, -1, 0))
    # Stays over the map.
    if abs(x + east * speed * length) > 110000:
        east = -east
    if abs(y + north * speed * length) > 110000:
        north = -north
    x, y, wait = x + east * speed * length, y + north * speed * length, draw.choice((.02, .05, .1, .2, .4))
    steps += [f"fly {east * speed} {north * speed} 0", f"ms {int(length * 1000)}", "fly 0 0 0", f"ms {int(wait * 1000)}"]
    time, dashes = time + length + wait, dashes + 1
    if dashes % 40 == 0:
        steps.append(f"label dashes {dashes}")
print("\n".join([*steps, "exit"]))
