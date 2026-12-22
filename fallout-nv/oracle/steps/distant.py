#!/usr/bin/env python3
"""Prints the distant grass test: views, a walk of three cells, into a building
and out again. For another place or game: distant.py WORLD X Y HEIGHT INTERIOR."""
import sys

world, x, y, height, interior = sys.argv[1:] or (
    "WastelandNV", "-18", "0", "9800", "GSProspectorSaloonInterior")
west = int(x) * 4096 + 1728
steps = ["frames 200", f"cmd cow {world} {x} {y}", "ms 3000", "cmd tgm", "cmd tcl", "cmd tm",
         "cmd set gamehour to 12", "cmd set timescale to 0",
         f"cmd player.setpos z {height}", "cmd player.setangle x 14"]
for label, angle in (("east", 95), ("north", 5), ("south", 185)):
    steps += [f"cmd player.setangle z {angle}", "ms 1500", f"label {label}", "ms 2500"]
steps += ["cmd player.setangle z 90", "ms 500", "label walk"]
for east in range(west, west + 12300, 60):
    steps += [f"cmd player.setpos x {east}", "frames 6"]
steps += ["label walked", "ms 2500", "label inside", f"cmd coc {interior}", "ms 3000",
          f"cmd cow {world} {x} {y}", "ms 3000", f"cmd player.setpos z {height}",
          "cmd player.setangle x 14", "cmd player.setangle z 95", "ms 1500", "label outside", "ms 2500"]
print("\n".join(steps + ["exit"]))
