#!/usr/bin/env python3
"""Names what Oblivion's main thread did, from the samples of a benchmark run.

    python3 scripts/oblivion-profile.py OUT Oblivion.asm tes4decomp-public [--brief] [LABEL...]

Oblivion.asm: `objdump -d -M intel --no-show-raw-insn` of 1.2.0.416. The names are the
decompilation's (PC1.2.1). A stack holds old return addresses too: a caller counts only
if it calls the function below it, or calls through a pointer.
"""
import bisect
import collections
import re
import struct
import sys
from pathlib import Path

CALLERS = 62
# Each sample goes to the first group with a function anywhere on its stack.
GROUPS = [
    ("grass: drawing", (0x7F7680,)),
    ("shadow maps", (0x7D46C0,)),
    ("shadows and lamps on surfaces", (0x7F6FC0, 0x7C9230, 0x7C9140)),
    ("drawing skinned models (people, animals)", (0x767520,)),
    ("drawing what is see-through", (0x7ACF40,)),
    ("drawing the rest", (0x7AC9A0, 0x7A9820, 0x7693E0, 0x7AE070)),
    ("people and AI", (0x678510, 0x677EC0, 0x603CA0)),
    ("finding what is in view", (0x70DFB0, 0x70E0A0, 0x7C78D0)),
    ("other drawing", (0x70C0B0, 0x40C830)),
    ("moving the scene (animation, places)", (0x707370,)),
    ("menus, or waiting for the graphics card", (0x5898F0, 0x583F40)),
]


def main() -> None:
    out, asm, names_from = map(Path, sys.argv[1:4])
    brief = "--brief" in sys.argv
    only = [label for label in sys.argv[4:] if label != "--brief"]
    names = {}
    pattern = re.compile(r"FUNCTION PC1\.2\.1 (0x[0-9A-Fa-f]{8})[^\n]*\n(?:\s*(?://[^\n]*)?\n)*([^\n]*)")
    for path in sorted(names_from.glob("src/**/*.cpp")) + sorted(names_from.glob("src/**/*.h")):
        for address, line in pattern.findall(path.read_text(errors="replace")):
            found = re.search(r"([\w~]+(?:::[\w~]+)*(?:<[^>]*>)?(?:::[\w~]+)*)\s*\(", line)
            if found:
                short = found[1] if "::" in found[1] else f"{path.stem}: {found[1]}"
                names.setdefault(int(address, 16), short)
    calls, starts = {}, set(names)
    previous = None
    for line in asm.open():
        at = line[2:8]
        if previous is not None:
            try:
                calls[int(at, 16)] = previous
            except ValueError:
                pass
            previous = None
        if "\tcall " in line:
            target = re.search(r"call\s+0x([0-9a-f]+)$", line.rstrip())
            previous = int(target[1], 16) if target else 0
            if target:
                starts.add(previous)
    starts = sorted(starts)

    def function(address):
        if not 0x401000 <= address < 0xA28000:
            return None
        return starts[bisect.bisect_right(starts, address) - 1]

    def name(start):
        return "outside the game (driver, Windows, plugins)" if start is None else names.get(start, f"sub_{start:08X}")

    labels = [line.split(" label ")[1].split(",")[0] for line in (out / "oracle.log").read_text().splitlines() if " label " in line]
    per = collections.defaultdict(list)
    size = 4 * (3 + CALLERS)
    data = (out / "samples.bin").read_bytes()
    for i in range(0, len(data) - size + 1, size):
        label, _, at, *callers = struct.unpack_from(f"<{3 + CALLERS}I", data, i)
        chain, current = [function(at)], function(at)
        for back in callers:
            if back == 0:
                break
            target = calls.get(back)
            if target is None or (target and current is not None and target != current):
                continue
            current = function(back)
            chain.append(current)
        per[labels[label - 1]].append(chain)
    for label, chains in per.items():
        if label == "-" or (only and label not in only):
            continue
        total = len(chains)
        inclusive, own, first = collections.Counter(), collections.Counter(), collections.Counter()
        for chain in chains:
            inclusive.update(set(chain))
            own[chain[0]] += 1
            first[next((f for f in chain if f is not None), None)] += chain[0] is None
        print(f"\n== {label}: {total} samples")
        groups = collections.Counter()
        for chain in chains:
            on = set(chain)
            groups[next((title for title, members in GROUPS if on.intersection(members)), "everything else")] += 1
        print("-- each sample once")
        for title, count in groups.most_common():
            print(f"{100 * count / total:6.1f} %  {title}")
        if brief:
            continue
        for title, counter, top in (("with what it calls", inclusive, 55), ("itself", own, 22), ("calls out of the game", first, 14)):
            print(f"-- {title}")
            for start, count in counter.most_common(top):
                if count * 100 >= total:
                    print(f"{100 * count / total:6.1f} %  {'' if start is None else f'{start:08X} '}{name(start)}")


if __name__ == "__main__":
    main()
