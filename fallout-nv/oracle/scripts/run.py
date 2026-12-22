#!/usr/bin/env python3
"""Runs GrassOracleFNV unattended in a Mod Organizer 2 / Fluorine instance.

    run.py --instance DIR --from PROFILE --steps FILE --out DIR [--minutes N]

It copies PROFILE to a profile of its own, windowed and without its saves, adds
the plugin as a mod, starts the game, and waits for the plugin to end it. The
copy, the mod and any change to ModOrganizer.ini are undone afterwards.
"""

import argparse
import glob
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

NAME = "Grass Oracle FNV"
# Mods that take over the window, or stop the game with a message box.
OFF = ("FNV Display Tweaks", "ML Utilities Checker")
ROOT = Path(__file__).resolve().parents[3]
INI = {
    "General": {"bAlwaysActive": "1"},
    "Display": {"bFull Screen": "0", "iSize W": "1280", "iSize H": "720", "iPresentInterval": "0"},
}


def edit_ini(path: Path) -> None:
    """Sets the keys of INI in one ini file, adding what is missing."""
    lines = path.read_text(encoding="utf-8", errors="surrogateescape").splitlines()
    for section, values in INI.items():
        lines = [line for line in lines
                 if line.split("=")[0].strip().lower() not in {key.lower() for key in values}]
        head = f"[{section}]"
        at = next((i for i, line in enumerate(lines) if line.strip().lower() == head.lower()), None)
        if at is None:
            lines.append(head)
            at = len(lines) - 1
        lines[at + 1:at + 1] = [f"{key}={value}" for key, value in values.items()]
    path.write_text("\n".join(lines) + "\n", encoding="utf-8", errors="surrogateescape")


def game_processes(name: str = "falloutnv") -> list[int]:
    found = []
    for entry in glob.glob("/proc/[0-9]*/comm"):
        try:
            if Path(entry).read_text().strip().lower().startswith(name):
                found.append(int(entry.split("/")[2]))
        except OSError:
            pass
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--instance", type=Path, required=True)
    parser.add_argument("--from", dest="source", required=True)
    parser.add_argument("--steps", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--minutes", type=float, default=10)
    parser.add_argument("--executable", default="New Vegas",
                        help="the executable's title; needs the 4 GB patch, which loads NVSE")
    parser.add_argument("--manager", default=os.path.expanduser("~/.local/share/fluorine/bin/fluorine-manager"))
    parser.add_argument("--documents", type=Path, default=Path(os.path.expanduser(
        "~/.local/share/fluorine/Prefix/pfx/drive_c/users/steamuser/Documents/My Games/FalloutNV")))
    parser.add_argument("--cache", type=Path, action="append", default=[],
                        help="a .fnvgrass file; also adds GrassCacheFNV.dll")
    parser.add_argument("--distant", type=int, default=12, help="Cells in GrassCacheFNV.ini")
    parser.add_argument("--set", action="append", default=[], metavar="KEY=VALUE",
                        help="another setting in GrassCacheFNV.ini")
    parser.add_argument("--size", default="1280x720")
    parser.add_argument("--play", action="store_true",
                        help="for a person: the profile's own display settings; ends with the game")
    args = parser.parse_args()
    INI["Display"]["iSize W"], INI["Display"]["iSize H"] = args.size.split("x")
    # Undo everything when stopped, too.
    for number in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(number, lambda *_: sys.exit("stopped"))
    steps = args.steps.read_text()
    if not args.play and steps.split()[-1:] != ["exit"]:
        sys.exit(f"{args.steps} does not end with exit, so the game would stay open")
    if game_processes():
        sys.exit("the game is already running")
    if game_processes("modorganizer"):
        sys.exit("Mod Organizer is open; close it first")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    profile = args.instance / "profiles" / NAME
    mod = args.instance / "mods" / NAME
    if profile.exists() or mod.exists():
        sys.exit(f"left over from an earlier run, look first: {profile} or {mod}")
    settings = args.instance / "ModOrganizer.ini"
    before = settings.read_bytes()
    overwrite = args.instance / "overwrite"
    had = set(overwrite.rglob("*"))
    log = (out / "manager.log").open("w")
    manager = None
    try:
        shutil.copytree(args.instance / "profiles" / args.source, profile, symlinks=True,
                        ignore=shutil.ignore_patterns("saves", "Saves", "*backups*", "*.2026_*"))
        (profile / "saves").mkdir()
        for name in profile.iterdir():
            if name.name.lower() in ("fallout.ini", "falloutprefs.ini", "falloutcustom.ini") and not name.is_symlink() and not args.play:
                edit_ini(name)
        plugins = mod / "NVSE" / "Plugins"
        plugins.mkdir(parents=True)
        shutil.copy2(ROOT / "build/fnv/GrassOracleFNV.dll", plugins)
        if args.cache:
            shutil.copy2(ROOT / "build/fnv/GrassCacheFNV.dll", plugins)
            ini = (ROOT / "fallout-nv/plugin/GrassCacheFNV.ini").read_text()
            for setting in [f"Cells={args.distant}", *args.set]:
                ini, found = re.subn(rf"(?m)^{re.escape(setting.split('=')[0])}=.*", setting, ini)
                if found != 1:
                    sys.exit(f"no such setting: {setting}")
            (plugins / "GrassCacheFNV.ini").write_text(ini)
            (mod / "Grass").mkdir()
            for path in args.cache:
                shutil.copy2(path, mod / "Grass")
        (out / "steps.txt").write_text(steps)
        (plugins / "GrassOracleFNV.txt").write_text(
            "out Z:" + str(out).replace("/", "\\") + "\n" + steps)
        modlist = profile / "modlist.txt"
        off = OFF[1:] if args.play else OFF
        lines = [re.sub(rf"^\+({'|'.join(off)})$", r"-\1", line) for line in modlist.read_text().splitlines()]
        for name in ("plugins.txt", "loadorder.txt"):
            path = profile / name
            path.write_text("\n".join(line for line in path.read_text().splitlines()
                                      if line.rsplit(".", 1)[0] not in off) + "\n")
        lines.insert(1, "+" + NAME)
        modlist.write_text("\n".join(lines) + "\n")

        manager = subprocess.Popen(
            [args.manager, "--instance=" + args.instance.name, "-p", NAME, "run", "-e", args.executable],
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True,
            env=None if args.play else dict(os.environ, DISABLE_MANGOHUD="1", MANGOHUD_CONFIG="read_cfg,fps_limit=0,no_display"))
        start = time.time()
        # The game restarts itself through Steam's DRM, so follow the manager,
        # which ends when the game really has.
        # Longest quiet time a step may take: its own wait and 20 s for loading.
        waits = [int(n) / (1000 if kind == "ms" else 30)
                 for kind, n in re.findall(r"(?m)^(ms|frames) (\d+)", steps)]
        quiet = 20 + max(waits, default=0)
        while manager.poll() is None and (args.play or time.time() - start < args.minutes * 60):
            time.sleep(0.5)
            progress = out / "oracle.log"
            if not args.play and progress.exists() and time.time() - progress.stat().st_mtime > quiet \
                    and "\nready" in progress.read_text(errors="replace"):
                print(f"nothing happened for {quiet:.0f} s: stopped")
                break
        else:
            if manager.poll() is None:
                print("time is up")
        text = (out / "oracle.log").read_text(errors="replace") if (out / "oracle.log").exists() else ""
        print(f"{time.time() - start:.0f} s, plugin", "finished" if text.rstrip().endswith("done") else "did NOT finish")
        return 0 if text.rstrip().endswith("done") else 1
    finally:
        for pid in game_processes():
            os.kill(pid, signal.SIGKILL)
        if manager:
            try:
                manager.wait(30)
            except subprocess.TimeoutExpired:
                os.killpg(manager.pid, signal.SIGTERM)
                manager.wait(20)
        log.close()
        settings.write_bytes(before)
        # What the list's mods wrote in this run goes to the capture instead.
        for path in sorted(set(overwrite.rglob("*")) - had, reverse=True):
            if path.is_dir():
                path.rmdir()
            else:
                target = out / "overwrite" / path.relative_to(overwrite)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.move(path, target)
        # The manager copies a profile's ini files to the prefix at each launch.
        for path in (args.instance / "profiles" / args.source).glob("*.ini"):
            if args.documents and (args.documents / path.name).exists():
                shutil.copyfile(path, args.documents / path.name)
        shutil.rmtree(profile, ignore_errors=True)
        shutil.rmtree(mod, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
