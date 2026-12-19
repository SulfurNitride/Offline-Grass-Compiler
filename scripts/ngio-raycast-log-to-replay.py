#!/usr/bin/env python3
"""Convert NGIO-NG debug logs into an offline_compile_plan rejection replay.

With Debug-Log-Enable and the shape ray cast (mode 1), NGIO-NG 1.6.4 logs one
line per hit body of every rejected grass check (RaycastHelper.cpp, commit
0173e22):

    cell NAME(0xCELL)(X,Y,Z) detected hit with EDID(0xBASE)

X, Y and Z are binary32 values printed by fmt's shortest round-trip format, so
they parse back exactly. A rejected check's hit lines are consecutive and
share its point. A new check starts when the point changes, or when a hit body
repeats within the same point (the same point checked again for another grass
type).

NGIO names the CELL that owns the LAND, so a child worldspace that uses its
parent's LAND (WindhelmWorld on Tamriel, for example) logs its hits under the
parent's cell. The worldspace being generated comes from the preceding
"Generating grass for WORLD(x, y)" line, and each (worldspace, cell) pair is a
separate sequence.

The output has one line per rejected check,
WORLD<TAB>CELL_HEX<TAB>X<TAB>Y<TAB>Z, in check order within each sequence.
Give the logs in launch order: when a sequence appears in more than one log
(a crash interrupted it), only the last log's is kept. A summary goes to
stderr.

Usage: ngio-raycast-log-to-replay.py LOG... > replay.tsv
"""
import collections
import re
import sys

TILE = re.compile(r"Generating grass for (.+)\((-?\d+), (-?\d+)\)")
HIT = re.compile(
    r"\(0x([0-9a-fA-F]+)\)\(([^,()]+),([^,()]+),([^,()]+)\) detected hit with .*\(0x([0-9a-fA-F]+)\)\s*$"
)


def read_log(path):
    """Return {(world, cell): [point, ...]} of rejected checks in order, and
    the hit line count."""
    checks = collections.defaultdict(list)
    current = {}  # (world, cell) -> (point, set of bodies) of the open check
    lines = 0
    world = ""
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            tile = TILE.search(line)
            if tile:
                world = tile.group(1)
                continue
            if "detected hit" not in line:
                continue
            match = HIT.search(line)
            if not match:
                raise ValueError(f"unparsed: {line.rstrip()}")
            lines += 1
            cell = (world, int(match.group(1), 16))
            point = match.group(2, 3, 4)
            base = int(match.group(5), 16)
            open_check = current.get(cell)
            if open_check and open_check[0] == point and base not in open_check[1]:
                open_check[1].add(base)
                continue
            current[cell] = (point, {base})
            checks[cell].append(point)
    return checks, lines


def main(paths):
    if not paths:
        print(__doc__, file=sys.stderr)
        return 2
    final = {}
    total_lines = 0
    replaced = 0
    for path in paths:
        checks, lines = read_log(path)
        total_lines += lines
        for cell, sequence in checks.items():
            if cell in final:
                replaced += 1
            final[cell] = sequence
    count = 0
    for world, cell in sorted(final):
        for x, y, z in final[(world, cell)]:
            sys.stdout.write(f"{world}\t{cell:08X}\t{x}\t{y}\t{z}\n")
            count += 1
    print(
        f"logs {len(paths)}, hit lines {total_lines}, rejected checks {count}, "
        f"sequences {len(final)}, worldspaces {len({w for w, _ in final})}, "
        f"sequences replaced by a later log {replaced}",
        file=sys.stderr,
    )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
