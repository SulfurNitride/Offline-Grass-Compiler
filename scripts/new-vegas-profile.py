#!/usr/bin/env python3
"""Names what New Vegas' main thread did in long frames, from a run of the recorder.

    python3 scripts/new-vegas-profile.py OUT all.asm LABEL [--over MS] [--each] [--deep N]

all.asm: `objdump -d -M intel --no-show-raw-insn` of the running 1.4.0.525. Functions are
addresses. The recorder follows the frames on the stack (core/include/ogc/gamebryo/Sampler.h).
"""
import argparse
import bisect
import collections
import csv
import re
import struct
from pathlib import Path

CALLERS = 62


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("out", type=Path)
    parser.add_argument("asm", type=Path)
    parser.add_argument("label")
    parser.add_argument("--over", type=float, default=30)
    parser.add_argument("--under", type=float, default=1e9)
    parser.add_argument("--each", action="store_true", help="also each long frame by itself")
    parser.add_argument("--deep", type=int, default=40)
    args = parser.parse_args()
    starts = set()
    for line in args.asm.open():
        if "\tcall " in line:
            target = re.search(r"call\s+0x([0-9a-f]+)\s*$", line)
            if target:
                starts.add(int(target[1], 16))
    starts = sorted(starts)
    modules = []
    for line in (args.out / "modules.txt").read_text(errors="replace").splitlines():
        base, size, name = line.split(" ", 2)
        modules.append((int(base, 16), int(size, 16), name))

    def place(at):
        if 0x401000 <= at < 0xFDF000:
            return f"{starts[bisect.bisect_right(starts, at) - 1]:08X}"
        return next((name for base, size, name in modules if base <= at < base + size), "unknown")

    rows = list(csv.DictReader((args.out / "frames.csv").open()))
    long = {}
    for row in rows:
        ms = int(row["frame_us"]) / 1000
        if row["label"] == args.label and args.over <= ms < args.under:
            long[int(row["frame"]) - 1] = (ms, row)
    chains = collections.defaultdict(list)
    size = 4 * (3 + CALLERS)
    data = (args.out / "samples.bin").read_bytes()
    for i in range(0, len(data) - size + 1, size):
        _, frame, at, *callers = struct.unpack_from(f"<{3 + CALLERS}I", data, i)
        if frame not in long:
            continue
        chain = [place(at)]
        for back in callers:
            if back == 0:
                break
            chain.append(place(back))
        chains[frame].append(chain)

    def show(samples, ms):
        total = len(samples) or 1
        inclusive, own = collections.Counter(), collections.Counter()
        for chain in samples:
            inclusive.update(set(chain))
            own[chain[0]] += 1
        for title, counter in (("with what it calls", inclusive), ("itself", own)):
            print(f"  -- {title}")
            for name, count in counter.most_common(args.deep):
                if count * 50 >= total:
                    print(f"  {ms * count / total:8.1f} ms {100 * count / total:5.1f} %  {name}")

    times = sorted(int(r["frame_us"]) / 1000 for r in rows if r["label"] == args.label)
    n = len(times)
    print(f"{args.label}: {n} frames, median {times[n // 2]:.1f} ms, 99 % {times[int(n * .99)]:.1f}, longest {times[-1]:.1f}; "
          f"{len(long)} of {args.over:.0f} ms or more, together {sum(ms for ms, _ in long.values()):.0f} ms")
    show([c for f in long for c in chains[f]], sum(ms for ms, _ in long.values()))
    if args.each:
        for frame, (ms, row) in long.items():
            print(f"\n{ms:.1f} ms, frame {frame}, at {row['x']} {row['y']}, grass {int(row['update_us']) / 1000:.1f} ms, {len(chains[frame])} samples")
            show(chains[frame], ms)


if __name__ == "__main__":
    main()
