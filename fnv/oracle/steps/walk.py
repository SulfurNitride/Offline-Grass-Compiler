#!/usr/bin/env python3
"""Prints the walking test: turn, walk three cells and back, then our own grass."""

steps = ["frames 200", "dump", "cmd cow WastelandNV -18 0", "ms 6000", "label settle",
         "cmd tgm", "cmd tcl", "cmd player.setpos z 8700", "frames 60"]


def turn(label):
    steps.append("label " + label)
    for angle in range(0, 361, 15):
        steps.extend([f"cmd player.setangle z {angle}", "frames 4"])


def walk(label, start, end, step):
    steps.append("label " + label)
    for x in range(start, end, step):
        steps.extend([f"cmd player.setpos x {x}", "frames 3"])


turn("spin1")
turn("spin2")
walk("walk_out", -72000, -59700, 100)
steps += ["label away", "ms 2000"]
walk("walk_back", -59700, -72000, -100)
steps += ["label back", "ms 1500"]
turn("spin3")
steps += ["label idle", "ms 1500", "replace 1", "label replace", "cmd cow WastelandNV -18 3",
          "ms 5000", "cmd player.setangle x 15"]
for angle in (0, 90, 180, 270):
    steps += [f"cmd player.setangle z {angle}", "ms 3500"]
print("\n".join(steps + ["exit"]))
