#!/usr/bin/env python3
"""Prints the distant grass test: views, a walk of three cells, into a building
and out again."""

steps = ["frames 200", "cmd cow WastelandNV -18 0", "ms 3000", "cmd tgm", "cmd tcl", "cmd tm",
         "cmd set gamehour to 12", "cmd set timescale to 0",
         "cmd player.setpos z 9800", "cmd player.setangle x 14"]
for label, angle in (("east", 95), ("north", 5), ("south", 185)):
    steps += [f"cmd player.setangle z {angle}", "ms 1500", f"label {label}", "ms 2500"]
steps += ["cmd player.setangle z 90", "ms 500", "label walk"]
for x in range(-72000, -59700, 60):
    steps += [f"cmd player.setpos x {x}", "frames 6"]
steps += ["label walked", "ms 2500", "label inside", "cmd coc GSProspectorSaloonInterior", "ms 3000",
          "cmd cow WastelandNV -18 0", "ms 3000", "cmd player.setpos z 9800",
          "cmd player.setangle x 14", "cmd player.setangle z 95", "ms 1500", "label outside", "ms 2500"]
print("\n".join(steps + ["exit"]))
