#!/usr/bin/env python3
"""Runs a game's GrassOracle plugin unattended in a Mod Organizer 2 / Fluorine instance.

    run-in-game.py --instance DIR --from PROFILE --steps FILE --out DIR [--minutes N]

It copies PROFILE to a profile of its own, windowed and without its saves, adds
the plugin as a mod, starts the game, and waits for the plugin to end it. The
copy, the mod and any change to ModOrganizer.ini, the game's folder and its
documents are undone afterwards.
"""

import argparse
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

NAME = "Grass Oracle Test"
ROOT = Path(__file__).resolve().parents[1]
# off: mods that take over the window, or stop the game with a message box.
GAMES = {
    "New Vegas": dict(
        suffix="FNV", folder="fallout-nv", build="fnv", plugins="NVSE", process=("falloutnv.exe",),
        executable="New Vegas", documents="FalloutNV", extension=".fnvgrass",
        inis=("fallout.ini", "falloutprefs.ini", "falloutcustom.ini"),
        off=("FNV Display Tweaks", "ML Utilities Checker"), general={"bAlwaysActive": "1"}),
    "Oblivion": dict(
        suffix="OB", folder="oblivion", build="ob", plugins="OBSE", process=("oblivion.exe", "obse_loader.exe"),
        executable="Oblivion", documents="Oblivion", extension=".obgrass",
        inis=("oblivion.ini", "oblivionprefs.ini"),
        off=("Oblivion Display Tweaks", "Main Menu Video Player"), general={"SIntroSequence": "", "SMainMenuMovieIntro": ""}),
    "Fallout 4": dict(
        suffix="FO4", folder="fallout4", build="fo4", plugins="F4SE", process=("fallout4.exe", "f4se_loader.exe"),
        executable="F4SE", documents="Fallout4", extension=".gid",
        inis=("fallout4.ini", "fallout4prefs.ini", "fallout4custom.ini"),
        off=("",), general={"sIntroSequence": "", "bAlwaysActive": "1"}),
}
# Tale of Two Wastelands runs in New Vegas; its list here names the game's start after itself.
GAMES["TTW"] = GAMES["New Vegas"] | dict(executable="Begin Again", off=("ML Utilities Checker",))
INI = {
    "General": {},
    "Display": {"bFull Screen": "0", "iSize W": "1280", "iSize H": "720", "iPresentInterval": "0"},
}


class Kept:
    """The small files right in a folder, links included, to put back later."""

    def __init__(self, folder: Path, limit: int = 8 << 20):
        self.folder, self.limit = folder, limit
        self.files = {path: self.read(path) for path in self.listed()}

    def listed(self) -> list[Path]:
        return [path for path in self.folder.iterdir()
                if path.is_symlink() or path.is_file()]

    def read(self, path: Path):
        if path.is_symlink():
            return os.readlink(path)
        info = path.stat()
        return (path.read_bytes() if info.st_size <= self.limit else None,
                info.st_size, info.st_mtime_ns, info.st_mode)

    def restore(self, moved: Path) -> None:
        for path in self.listed():
            if path not in self.files:
                moved.mkdir(parents=True, exist_ok=True)
                shutil.move(path, moved / path.name)
        for path, before in self.files.items():
            if (path.is_symlink() or path.exists()) and self.read(path) == before:
                continue
            if path.is_file() and not path.is_symlink() and path.stat().st_size <= self.limit:
                moved.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, moved)  # a crash log, for one
            if isinstance(before, str):
                path.unlink(missing_ok=True)
                path.symlink_to(before)
            elif before[0] is None:
                print(f"changed, and too large to put back: {path}")
            else:
                path.unlink(missing_ok=True)
                path.write_bytes(before[0])
                os.chmod(path, before[3])
                os.utime(path, ns=(before[2], before[2]))


class InPlace:
    """Files of the instance that the manager and the game write where they are:
    plugins get new dates, and mods rewrite their settings and logs."""

    TEXT = (".ini", ".log", ".txt", ".json", ".xml", ".toml", ".cfg")

    def __init__(self, *folders: Path):
        self.files = {}
        for folder in folders:
            for path in folder.rglob("*"):
                if path.is_file() and not path.is_symlink():
                    info = path.stat()
                    small = path.suffix.lower() in self.TEXT and info.st_size < 4 << 20
                    self.files[path] = (path.read_bytes() if small else None, info.st_size, info.st_mtime_ns)

    def restore(self, moved: Path, root: Path) -> None:
        for path, (data, size, when) in self.files.items():
            info = path.stat() if path.exists() else None
            if info and info.st_mtime_ns == when and info.st_size == size:
                continue
            if data is None and (not info or info.st_size != size):
                print(f"changed, and not kept: {path}")
                continue
            if data is not None:
                if info:
                    target = moved / path.relative_to(root)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(path, target)
                path.write_bytes(data)
            os.utime(path, ns=(when, when))


def screenshot(names: tuple[str, ...], path: Path) -> None:
    """The game's own window, not the screen."""
    def ask(*question: str) -> str:
        return subprocess.run(["xdotool", *question], capture_output=True, text=True).stdout

    ours = {str(pid) for pid in processes(*names)}
    for window in ask("search", "--onlyvisible", "--name", ".").split():
        if ask("getwindowpid", window).strip() in ours or ask("getwindowclassname", window).lower().startswith(names):
            subprocess.run(["import", "-window", window, str(path)], capture_output=True)
            return
    print("no picture: the game's window was not found")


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


def processes(*names: str) -> list[int]:
    """By program: Oblivion and the manager name their processes Main."""
    found = []
    for entry in Path("/proc").glob("[0-9]*"):
        try:
            program = (entry / "cmdline").read_bytes().split(b"\0")[0].decode(errors="replace")
            program = re.split(r"[\\/]", program.strip())[-1].lower()
        except OSError:
            continue
        if program.startswith(names):
            found.append(int(entry.name))
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--instance", type=Path, required=True)
    parser.add_argument("--from", dest="source", required=True)
    parser.add_argument("--steps", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--minutes", type=float, default=10)
    parser.add_argument("--executable", help="the title of the executable that loads the script extender")
    parser.add_argument("--manager", default=os.path.expanduser("~/.local/share/fluorine/bin/fluorine-manager"))
    parser.add_argument("--documents", type=Path, default=Path(os.path.expanduser(
        "~/.local/share/fluorine/Prefix/pfx/drive_c/users/steamuser/Documents/My Games")))
    parser.add_argument("--shots", action="store_true", help="a picture of the window 2 s after each label")
    parser.add_argument("--cache", type=Path, action="append", default=[],
                        help="a grass file; also adds the plugin that shows it")
    parser.add_argument("--distant", type=int, default=12, help="Cells in the plugin's ini")
    parser.add_argument("--set", action="append", default=[], metavar="KEY=VALUE",
                        help="another setting in the plugin's ini")
    parser.add_argument("--ini", action="append", default=[], metavar="SECTION:KEY=VALUE",
                        help="a setting of the game itself, for this run only")
    parser.add_argument("--data", type=Path, action="append", default=[],
                        help="a folder with files for the game's Data folder")
    parser.add_argument("--size", default="1280x720")
    parser.add_argument("--off", action="append", default=[], metavar="MOD",
                        help="a mod of the profile to leave out, such as an installed build")
    parser.add_argument("--play", action="store_true",
                        help="for a person: the profile's own display settings; ends with the game;\n"
                             "its saves stay in --out, and are there again the next time")
    parser.add_argument("--visible", action="store_true", help="on your own screen, not a hidden one")
    args = parser.parse_args()
    if not args.play and not args.visible and "OGC_HIDDEN" not in os.environ:
        os.execv(ROOT / "scripts/hidden-screen.sh", ["hidden-screen.sh", sys.executable, *sys.argv])
    settings = args.instance / "ModOrganizer.ini"
    before = settings.read_bytes()
    text = before.decode(errors="replace")
    game = GAMES[re.search(r"(?m)^gameName=(.*?)\r?$", text)[1]]
    game_folder = Path(re.search(r"(?m)^gamePath=@ByteArray\(Z:(.*)\)", text)[1].replace("\\\\", "/"))
    suffix = game["suffix"]
    INI["General"] = game["general"]
    INI["Display"]["iSize W"], INI["Display"]["iSize H"] = args.size.split("x")
    # Undo everything when stopped, too.
    for number in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(number, lambda *_: sys.exit("stopped"))
    steps = args.steps.read_text()
    if args.play:  # the person's own settings, but for where the game starts
        INI["General"] = {}
        del INI["Display"]
    # Oblivion draws nothing until its main menu closes, and `cow` does not close it.
    start = re.search(r"(?m)^cmd cow (\S+) (\S+) (\S+)", steps)
    if suffix == "OB" and start:
        INI["General"].update(zip(("sStartingWorld", "sStartingCellX", "sStartingCellY"), start.groups()))
    if not args.play and steps.split()[-1:] != ["exit"]:
        sys.exit(f"{args.steps} does not end with exit, so the game would stay open")
    if "OGC_HIDDEN" in os.environ:  # nor to be heard
        INI.setdefault("AudioMenu", {})["fAudioMasterVolume"] = "0.0"
        INI.setdefault("Audio", {})["fDefaultMasterVolume"] = "0.0"
    for setting in args.ini:
        section, _, rest = setting.partition(":")
        key, equals, value = rest.partition("=")
        if not equals:
            sys.exit(f"not SECTION:KEY=VALUE: {setting}")
        INI.setdefault(section, {})[key] = value
    if processes(*game["process"]):
        sys.exit("the game is already running")
    if processes("modorganizer", "fluorine-manager"):
        sys.exit("Mod Organizer is open; close it first")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    (out / "oracle.log").unlink(missing_ok=True)  # an old one would look like a game that hangs
    profile = args.instance / "profiles" / NAME
    mod = args.instance / "mods" / NAME
    if profile.exists() or mod.exists():
        sys.exit(f"left over from an earlier run, look first: {profile} or {mod}")
    overwrite = args.instance / "overwrite"
    had = set(overwrite.rglob("*"))
    documents = Kept(args.documents / game["documents"])
    source = Kept(args.instance / "profiles" / args.source)
    root = Kept(game_folder, 64 << 20)  # with the game itself: a manager that is stopped leaves a mod's there
    in_place = InPlace(args.instance / "mods", args.instance / "overwrite")
    # The manager may leave links to the real profile here: nothing may write through them.
    for path, content in documents.files.items():
        if isinstance(content, str):
            path.unlink()
    log = (out / "manager.log").open("w")
    manager = None
    try:
        shutil.copytree(args.instance / "profiles" / args.source, profile, symlinks=True,
                        ignore=shutil.ignore_patterns("saves", "Saves", "*backups*", "*.2026_*"))
        if args.play and (out / "saves").is_dir():
            shutil.copytree(out / "saves", profile / "saves")
        else:
            (profile / "saves").mkdir()
        for name in profile.iterdir():
            if name.name.lower() in game["inis"] and not name.is_symlink():
                edit_ini(name)
        # Mods the list writes its files to: here everything goes to overwrite.
        own = profile / "settings.ini"
        if own.exists():
            own.write_text(re.sub(r"(?ms)^\[custom_overwrites\].*?(?=^\[|\Z)", "", own.read_text()))
        plugins = mod / game["plugins"] / "Plugins"
        plugins.mkdir(parents=True)
        shutil.copy2(ROOT / "build" / game["build"] / f"GrassOracle{suffix}.dll", plugins)
        if args.cache:
            shutil.copy2(ROOT / "build" / game["build"] / f"GrassCache{suffix}.dll", plugins)
            ini = (ROOT / game["folder"] / f"plugin/GrassCache{suffix}.ini").read_text()
            for setting in [f"Cells={args.distant}", *args.set]:
                ini, found = re.subn(rf"(?m)^{re.escape(setting.split('=')[0])}=.*", setting, ini)
                if found != 1:
                    sys.exit(f"no such setting: {setting}")
            (plugins / f"GrassCache{suffix}.ini").write_text(ini)
            (mod / "Grass").mkdir()
            for path in args.cache:
                shutil.copy2(path, mod / "Grass")
        for folder in args.data:
            shutil.copytree(folder, mod, dirs_exist_ok=True)
        (out / "steps.txt").write_text(steps)
        (plugins / f"GrassOracle{suffix}.txt").write_text(
            "out Z:" + str(out).replace("/", "\\") + "\n" + steps)
        modlist = profile / "modlist.txt"
        off = [*(game["off"][1:] if args.play else game["off"]), *args.off]
        for name in args.off:
            if "+" + name not in modlist.read_text().splitlines():
                raise SystemExit(f"--off: no active mod named {name}")
        lines = [re.sub(rf"^\+({'|'.join(map(re.escape, off))})$", r"-\1", line) for line in modlist.read_text().splitlines()]
        for name in ("plugins.txt", "loadorder.txt"):
            path = profile / name
            path.write_text("\n".join(line for line in path.read_text().splitlines()
                                      if line.rsplit(".", 1)[0] not in off) + "\n")
        lines.insert(1, "+" + NAME)
        modlist.write_text("\n".join(lines) + "\n")

        if args.shots:
            # Pictures need an X11 window; the manager asks for a Wayland one.
            title = args.executable or game["executable"]
            number = re.search(rf"(?m)^(\d+)\\title={re.escape(title)}\r?$", text)[1]
            settings.write_bytes(re.sub(
                rf"(?m)^{number}\\wrapperOptions=.*?(?=\r?$)", lambda _: rf"{number}\wrapperOptions=PROTON_ENABLE_WAYLAND=0 %command%", text,
            ).encode())
        manager = subprocess.Popen(
            [args.manager, "--instance=" + args.instance.name, "-p", NAME, "run", "-e", args.executable or game["executable"]],
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True,
            env=None if args.play else dict(os.environ, DISABLE_MANGOHUD="1", MANGOHUD_CONFIG="read_cfg,fps_limit=0,no_display"))
        start = time.time()
        # The game restarts itself through Steam's DRM, so follow the manager,
        # which ends when the game really has.
        # Longest quiet time a step may take: its own wait and 20 s for loading.
        waits = [int(n) / (1000 if kind == "ms" else 30)
                 for kind, n in re.findall(r"(?m)^(ms|frames) (\d+)", steps)]
        quiet = 20 + max(waits, default=0)
        labels = 0
        while (manager.poll() is None or processes(*game["process"])) and (args.play or time.time() - start < args.minutes * 60):
            time.sleep(0.5)
            progress = out / "oracle.log"
            if args.shots and progress.exists():
                seen = re.findall(r"(?m)^\d+ label ([^,]+)", progress.read_text(errors="replace"))
                if len(seen) > labels:
                    labels = len(seen)
                    time.sleep(2)
                    screenshot(game["process"], out / f"{labels:02d}-{seen[-1]}.png")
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
        for pid in processes(*game["process"]):
            os.kill(pid, signal.SIGKILL)
        if manager:
            try:
                manager.wait(90)  # it puts the game's folder back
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
        documents.restore(out / "documents")
        root.restore(out / "game")
        in_place.restore(out / "rewritten", args.instance)
        source.restore(out / "profile")
        if args.play and (profile / "saves").is_dir() and any((profile / "saves").iterdir()):
            shutil.copytree(profile / "saves", out / "saves", dirs_exist_ok=True)
        shutil.rmtree(profile, ignore_errors=True)
        shutil.rmtree(mod, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
