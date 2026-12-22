#!/usr/bin/env python3
"""Prints a tour of the grassiest cells of every map: tour.py FOLDER [SPACING]
with the folder of .fnvgrass files. The main map gets one stop in each square of
SPACING cells that has much grass."""
import struct
import sys
from pathlib import Path

spacing = int(sys.argv[2]) if len(sys.argv) > 2 else 28
print("record 0\nframes 200\ncmd tgm")
first = True
for path in sorted(Path(sys.argv[1]).glob("*.fnvgrass")):
    data = path.read_bytes()
    _, version, _, grasses, count = struct.unpack_from("<5I", data)
    assert version == 3
    best = {}
    for i in range(count):
        x, y, offset, chunks, plants, base = struct.unpack_from("<hhIIIf", data, 20 + 128 * grasses + 20 * i)
        square = (x // spacing, y // spacing) if path.stem == "WastelandNV" else 0
        if plants > best.get(square, (0,))[0]:
            heights = sorted(struct.unpack_from("<H", data, offset + 12 * chunks + 10 * k + 4)[0]
                             for k in range(plants))
            best[square] = (plants, x, y, base + heights[plants // 2])
    for plants, x, y, z in best.values():
        if len(best) > 1 and plants < 1000:
            continue
        print(f"cmd cow {path.stem} {x} {y}\nms 1500")
        if first:
            print("cmd tcl\ncmd tm\ncmd set gamehour to 12\ncmd set timescale to 0")
            first = False
        print(f"cmd player.setpos x {x * 4096 + 2048}\ncmd player.setpos y {y * 4096 + 2048}\n"
              f"cmd player.setpos z {z + 500:.0f}\ncmd player.setangle x 15\nms 1200\n"
              f"label {path.stem}_{x}_{y}\nms 1400")
print("exit")
