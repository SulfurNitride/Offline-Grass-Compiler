#!/usr/bin/env python3
"""Finds what limits Oblivion's frame rate, view by view, on the hidden screen.

    SIZE=3840x2160 scripts/hidden-screen.sh python3 scripts/benchmark-oblivion.py survey OUT -- RUN-IN-GAME OPTIONS
    SIZE=3840x2160 scripts/hidden-screen.sh python3 scripts/benchmark-oblivion.py split OUT --view "Tamriel -46 1 90" -- ...

survey: many places, four directions each. split: one view, with one part of the game
off at a time. For each: median and slowest 1 % of frames, the main thread's processor
time for a frame, and how busy the graphics card is. A part's cost is the view with
everything, before and after, less the view without it.
"""
import argparse
import csv
import glob
import json
import statistics
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLACES = {  # worldspace, cell
    "Gold Coast": "Tamriel -46 1", "Great Forest": "Tamriel -15 14", "West Weald": "Tamriel -14 -3",
    "Heartlands": "Tamriel 10 30", "Imperial Isle": "Tamriel 4 14", "Nibenay": "Tamriel 20 -12",
    "Blackwood": "Tamriel 18 -22", "Valus": "Tamriel 40 -10", "Jerall": "Tamriel -6 24",
    "Anvil": "AnvilWorld -47 -8", "Shivering Isles": "SEWorld 0 0",
}
# Console switches: each is run once to turn a part off and once to turn it on again.
PARTS = {
    "grass": ["ToggleGrass"], "trees": ["ToggleTrees"], "leaves": ["ToggleLeaves"],
    "distant land": ["ToggleLODLand"], "water": ["ToggleWaterSystem"],
    "shadows": ["ToggleShadowVolumes"], "actors' AI": ["ToggleActorsAI"],
    "scripts": ["ToggleScripts"],
}
START = "record 0\nframes 200\n"
PREPARE = "cmd tgm\ncmd tcl\ncmd tm\ncmd set gamehour to 12\ncmd set timescale to 0\ncmd fw 38eee\n"


def survey(args) -> str:
    steps, first = START, True
    for name, place in PLACES.items():
        if args.places and name not in args.places.split(","):
            continue
        steps += f"cmd cow {place}\nms {args.load}\n" + (PREPARE if first else "")
        first = False
        for angle in (0, 90, 180, 270):
            steps += f"cmd player.setangle x 5\ncmd player.setangle z {angle}\nms 700\nlabel {name}|{angle}\nms {args.time}\nlabel -\n"
    return steps + "exit\n"


def split(args) -> str:
    place, angle = args.view.rsplit(" ", 1)
    steps = START + f"cmd cow {place}\nms {args.load}\n" + PREPARE
    steps += f"cmd player.setangle x 5\ncmd player.setangle z {angle}\nms 4000\nlabel all|0\nms {args.time}\nlabel -\n"
    for i, (part, commands) in enumerate(PARTS.items(), 1):
        switch = "".join(f"cmd {command}\n" for command in commands)
        steps += f"{switch}ms 1500\nlabel no {part}|{i}\nms {args.time}\nlabel -\n{switch}ms 1500\nlabel all|{i}\nms {args.time}\nlabel -\n"
    return steps + "exit\n"


class Watch(threading.Thread):
    """The main thread's processor time, the card's load, and when each label began."""

    def __init__(self, out: Path):
        super().__init__(daemon=True)
        self.log, self.samples, self.labels, self.stop = out / "oracle.log", [], [], False
        self.busy = next(iter(glob.glob("/sys/class/drm/card*/device/gpu_busy_percent")), None)

    @staticmethod
    def game():
        for path in glob.glob("/proc/[0-9]*/cmdline"):
            try:
                pid = path.split("/")[2]
                if Path(path).read_bytes().split(b"\0")[0].lower().endswith(b"oblivion.exe") and \
                        int(Path(f"/proc/{pid}/statm").read_text().split()[1]) > 50000:
                    return pid
            except (OSError, IndexError):
                pass
        return None

    def run(self):
        pid = None
        while not self.stop:
            time.sleep(0.05)
            try:
                pid = pid or self.game()
                cpu = int(Path(f"/proc/{pid}/task/{pid}/schedstat").read_text().split()[0]) if pid else 0
                busy = int(Path(self.busy).read_text()) if self.busy else -1
                self.samples.append((time.time(), cpu, busy))
                seen = [line.split(" label ")[1].split(",")[0] for line in
                        self.log.read_text(errors="replace").splitlines() if " label " in line]
                self.labels += [(time.time(), label) for label in seen[len(self.labels):]]
            except OSError:
                pid = None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("mode", choices=("survey", "split"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--view", default="Tamriel -46 1 90", help="split: worldspace, cell and direction")
    parser.add_argument("--places", help="survey: only these, with commas between")
    parser.add_argument("--time", type=int, default=2500, help="ms to measure each")
    parser.add_argument("--load", type=int, default=7000, help="ms to wait in a new place")
    argv = sys.argv[1:]
    cut = argv.index("--") if "--" in argv else len(argv)
    args = parser.parse_args(argv[:cut])
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "oracle.log").unlink(missing_ok=True)
    steps = args.out / "plan.txt"
    steps.write_text((survey if args.mode == "survey" else split)(args))
    watch = Watch(args.out)
    watch.start()
    status = subprocess.run([sys.executable, str(ROOT / "scripts/run-in-game.py"), "--steps", str(steps),
                             "--out", str(args.out), *argv[cut + 1:]]).returncode
    watch.stop = True
    watch.join()

    frames = {}
    for row in csv.reader((args.out / "frames.csv").open()):
        if row[0].isdigit() and row[1] not in ("-", "start"):
            frames.setdefault(row[1], []).append(int(row[2]) / 1000)
    rows = []
    for (begin, label), (end, _) in zip(watch.labels, watch.labels[1:]):
        times = frames.get(label)
        inside = [s for s in watch.samples if begin + 0.2 <= s[0] <= end - 0.1 and s[1]]
        if label == "-" or not times or len(inside) < 5:
            continue
        a, b = inside[0], inside[-1]
        load = (b[1] - a[1]) / 1e9 / (b[0] - a[0])
        late = [s[2] for s in inside if s[0] > (a[0] + b[0]) / 2]
        rows.append(dict(label=label, ms=statistics.median(times), slow=sorted(times)[int(len(times) * 0.99)],
                         main=load * statistics.mean(times), load=100 * load, gpu=statistics.mean(late)))
    (args.out / "result.json").write_text(json.dumps(rows, indent=1))
    if args.mode == "survey":
        rows.sort(key=lambda row: -row["ms"])
    print(f"{'view':26}{'fps':>6}{'ms':>7}{'1% ms':>8}{'main ms':>9}{'main %':>8}{'gpu %':>7}")
    for r in rows:
        print(f"{r['label']:26}{1000 / r['ms']:6.0f}{r['ms']:7.2f}{r['slow']:8.2f}{r['main']:9.2f}{r['load']:8.0f}{r['gpu']:7.0f}")
    return status


if __name__ == "__main__":
    sys.exit(main())
