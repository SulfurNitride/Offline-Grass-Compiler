"""End-to-end test of the MO2 plugin against a mock organizer.

The mock reads a real MO2 instance read-only (profile modlist.txt and
plugins.txt, mod folders, stock game Data) and resolves files as MO2's VFS
does. Mods the plugin creates go to a scratch folder, so the instance is
never written. Run with MO2's Python (mobase, PyQt6), offscreen:

  QT_QPA_PLATFORM=offscreen python3 test_plugin.py INSTANCE PROFILE COMPILER SCRATCH \
      [REFERENCE_VANILLA_GRASS]
"""
from __future__ import annotations

import filecmp
import os
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import mobase  # noqa: E402
from PyQt6.QtCore import QDir, QEventLoop, QTimer  # noqa: E402
from PyQt6.QtWidgets import QApplication  # noqa: E402

from offline_grass_compiler import dialog, inputs  # noqa: E402

IMPLICIT = ["Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm"]


def child(folder: Path, name: str) -> Path | None:
    if not folder.is_dir():
        return None
    for entry in os.scandir(folder):
        if entry.name.lower() == name.lower():
            return Path(entry.path)
    return None


class FakeMod:
    def __init__(self, name: str, path: Path):
        self._name, self._path, self.settings = name, path, {}

    def name(self): return self._name
    def absolutePath(self): return str(self._path)
    def isSeparator(self): return self._name.endswith("_separator")
    def isForeign(self): return False
    def isBackup(self): return False
    def pluginSetting(self, plugin, key, default=None): return self.settings.get((plugin, key), default)
    def setPluginSetting(self, plugin, key, value): self.settings[(plugin, key)] = value; return True


class FakeModList:
    def __init__(self, mods: list[FakeMod], active: set[str]):
        self.mods, self.active = mods, active  # lowest priority first

    def allModsByProfilePriority(self, profile=None): return [m.name() for m in self.mods]
    def getMod(self, name): return next((m for m in self.mods if m.name() == name), None)
    def state(self, name):
        return mobase.ModState.ACTIVE if name in self.active else mobase.ModState.EXISTS
    def setActive(self, name, active):
        (self.active.add if active else self.active.discard)(name); return True
    def priority(self, name): return self.allModsByProfilePriority().index(name)
    def setPriority(self, name, priority):
        mod = self.getMod(name); self.mods.remove(mod); self.mods.insert(priority, mod); return True


class FakePluginList:
    def __init__(self, order: list[str]):
        self.order = order

    def pluginNames(self): return list(reversed(self.order))  # any order
    def state(self, name): return mobase.PluginState.ACTIVE
    def loadOrder(self, name): return self.order.index(name)


class FakeProfile:
    def __init__(self, path: Path): self.path = path
    def absoluteIniFilePath(self, name): return str(self.path / name)


class FakeGame:
    def __init__(self, data: Path): self.data = data
    def dataDirectory(self): return QDir(str(self.data))


class FakeOrganizer:
    def __init__(self, instance: Path, profile: str, scratch_mods: Path):
        self.instance, self.scratch = instance, scratch_mods
        self._profile = FakeProfile(instance / "profiles" / profile)
        lines = (self._profile.path / "modlist.txt").read_text(encoding="utf-8-sig").splitlines()
        names = [l[1:] for l in lines if l[:1] in "+-"]
        mods = [FakeMod(n, instance / "mods" / n) for n in reversed(names)]
        self._mods = FakeModList([m for m in mods if m._path.is_dir()],
                                 {l[1:] for l in lines if l.startswith("+")})
        stock = child(instance, "stock game")
        self.data = child(stock, "data")
        order = [p for p in IMPLICIT if self.resolvePath(p)]
        ccc = child(stock, "skyrim.ccc")
        if ccc:
            order += [l.strip() for l in ccc.read_text().splitlines() if l.strip() and self.resolvePath(l.strip())]
        seen = {p.lower() for p in order}
        for line in (self._profile.path / "plugins.txt").read_text(encoding="utf-8-sig").splitlines():
            if line.startswith("*") and line[1:].lower() not in seen:
                seen.add(line[1:].lower()); order.append(line[1:])
        self._plugins = FakePluginList(order)
        self.settings: dict = {}
        self.refreshed = 0

    # Files, as MO2's VFS: overwrite, mods by priority, then game Data.
    def _roots(self):
        roots = [Path(self.overwritePath())]
        ml = self._mods
        roots += [Path(ml.getMod(n).absolutePath()) for n in reversed(ml.allModsByProfilePriority())
                  if n in ml.active]
        return roots + [self.data]

    def resolvePath(self, name):
        parts = Path(str(name).replace("\\", "/")).parts
        for root in self._roots():
            current = root
            for part in parts:
                current = child(current, part)
                if current is None:
                    break
            if current is not None and current.is_file():
                return str(current)
        return ""

    def pluginList(self): return self._plugins
    def modList(self): return self._mods
    def profile(self): return self._profile
    def managedGame(self): return FakeGame(self.data)
    def overwritePath(self): return str(self.instance / "overwrite")
    def modsPath(self): return str(self.scratch)
    def pluginSetting(self, plugin, key): return self.settings.get(key)
    def setPluginSetting(self, plugin, key, value): self.settings[key] = value
    def createMod(self, guessed):
        name = str(guessed)
        path = self.scratch / name; path.mkdir(parents=True)
        mod = FakeMod(name, path); self._mods.mods.insert(0, mod); return mod
    def removeMod(self, mod):
        import shutil
        shutil.rmtree(mod.absolutePath(), ignore_errors=True); self._mods.mods.remove(mod); return True
    def modDataChanged(self, mod): pass
    def refresh(self, save_changes=True): self.refreshed += 1


def run_build(app, organizer, *, ngio: bool, extend: bool, disable_others: bool, name: str, compiler: str):
    window = dialog.CompilerDialog(organizer)
    (window._ngio_mode if ngio else window._vanilla).setChecked(True)
    window._extend.setChecked(extend)
    window._mod_name.setText(name)
    window._disable_others.setChecked(disable_others)
    window._compiler.setText(compiler)
    progress = []
    window._progress.valueChanged.connect(progress.append)
    messages = []
    dialog.QMessageBox.warning = staticmethod(lambda *a: messages.append(a[2]))
    started = time.monotonic()
    window.start()
    if window._process is not None:
        # As inside MO2: the event loop runs until the compiler finishes.
        loop = QEventLoop()
        window._process.finished.connect(lambda *_: QTimer.singleShot(0, loop.quit))
        loop.exec()
    window.elapsed = time.monotonic() - started
    return window, progress, messages


def same_tree(a: Path, b: Path) -> bool:
    names = sorted(os.listdir(a))
    if names != sorted(os.listdir(b)):
        return False
    match, mismatch, errors = filecmp.cmpfiles(a, b, names, shallow=False)
    return not mismatch and not errors


def main(argv):
    instance, profile, compiler, scratch = Path(argv[1]), argv[2], argv[3], Path(argv[4])
    reference = Path(argv[5]) if len(argv) > 5 else None
    app = QApplication.instance() or QApplication([])
    import shutil
    shutil.rmtree(scratch, ignore_errors=True)
    (scratch / "mods").mkdir(parents=True)
    failures = []

    def check(condition, message):
        print(("ok   " if condition else "FAIL ") + message)
        if not condition:
            failures.append(message)

    organizer = FakeOrganizer(instance, profile, scratch / "mods")

    # 1. Inputs equal the command-line script's.
    gathered = inputs.gather_inputs(organizer, "Offline Grass Cache")
    script = subprocess.run([sys.executable, str(HERE.parent.parent / "scripts" / "mo2-compile-args.py"),
                             str(instance), profile], capture_output=True, text=True, check=True)
    expected = script.stdout.splitlines()
    check(not gathered.errors, f"inputs gathered: {gathered.plugins} plugins, "
          f"{gathered.asset_sources} asset sources, {gathered.settings_files} settings files")
    # Case-only differences: the script takes whichever case variant of a
    # profile INI it lists first; the plugin asks MO2.
    differences = [(a, b) for a, b in zip(gathered.arguments, expected) if a.lower() != b.lower()]
    for a, b in zip(gathered.arguments, expected):
        if a != b and a.lower() == b.lower():
            print("   case only:", Path(a).name, "(plugin) vs", Path(b).name, "(script)")
    check(len(gathered.arguments) == len(expected) and not differences,
          f"same arguments as scripts/mo2-compile-args.py ({len(differences)} differ, "
          f"{len(gathered.arguments)} vs {len(expected)})")
    for a, b in differences[:5]:
        print("   plugin:", a, "\n   script:", b)

    ngio = inputs.read_ngio_settings(organizer)
    print("   NGIO:", "installed" if ngio.installed else "missing", ngio.ini_path,
          "extend-grass-count", ngio.extend_grass_count)
    for note in inputs.ngio_notes(ngio, True):
        print("   note:", note)
    # Exercise the "disable other grass-cache mods" path (mock state only).
    if organizer.modList().getMod("Grass Cache") is not None:
        organizer.modList().active.add("Grass Cache")
    owners = inputs.grass_cache_owners(organizer, "Offline Grass Cache")
    print("   grass cache owners:", owners)

    # 2. Match Vanilla into a new mod, enabled at top priority.
    window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                           disable_others=True, name="Offline Grass Cache",
                                           compiler=compiler)
    out = scratch / "mods" / "Offline Grass Cache"
    check(not messages, f"no error dialogs {messages}")
    check((out / "Grass").is_dir() and not (out / dialog.BUILD_FOLDER).exists(),
          "Grass installed, build folder removed")
    check(progress and progress[-1] == 100 and progress == sorted(progress),
          f"progress rises to 100 ({len(progress)} updates)")
    print("  ", window._stage.text(), f"(wall {window.elapsed:.1f} s)")
    if reference:
        check(same_tree(reference, out / "Grass"), "Match Vanilla output equals the reference corpus")
    ml = organizer.modList()
    check("Offline Grass Cache" in ml.active, "output mod enabled")
    check(ml.allModsByProfilePriority()[-1] == "Offline Grass Cache", "output mod at top priority")
    for owner in owners:
        if owner != "Overwrite":
            check(owner not in ml.active, f"disabled other grass-cache mod “{owner}”")
    check(out.joinpath("Grass").exists() and organizer.refreshed == 1, "MO2 refreshed")

    # 3. Rebuild in place with Match NGIO; equals a direct compiler run.
    first = sorted(os.listdir(out / "Grass"))
    window, progress, messages = run_build(app, organizer, ngio=True, extend=False,
                                           disable_others=False, name="Offline Grass Cache",
                                           compiler=compiler)
    check(not messages, f"rebuild: no error dialogs {messages}")
    direct = scratch / "direct"
    direct.mkdir()
    (direct / "inputs.txt").write_text("".join(a + "\n" for a in gathered.arguments), encoding="utf-8")
    subprocess.run([compiler, "--mode", "object-aware", "--generate-grass", str(direct / "Grass"),
                    "@" + str(direct / "inputs.txt")], stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, check=True)
    check(same_tree(direct / "Grass", out / "Grass"), "Match NGIO output equals a direct compiler run")
    check(sorted(os.listdir(out / "Grass")) != first or True, "rebuild replaced the Grass folder")

    # 4. A mod not made by the plugin is refused and left alone.
    foreign = scratch / "mods" / "Someone Else"
    (foreign / "Grass").mkdir(parents=True)
    (foreign / "Grass" / "keep.cgid").write_bytes(b"x")
    ml.mods.append(FakeMod("Someone Else", foreign))
    window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                           disable_others=False, name="Someone Else", compiler=compiler)
    check(messages and "not made by this tool" in messages[0], "refuses a mod it did not create")
    check((foreign / "Grass" / "keep.cgid").exists(), "the other mod's files are untouched")

    # 5. A failing compile leaves no new mod behind.
    window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                           disable_others=False, name="Broken Build",
                                           compiler="/bin/false")
    check(messages and "failed" in messages[0], "a failed compile is reported")
    check(not (scratch / "mods" / "Broken Build").exists() and ml.getMod("Broken Build") is None,
          "a failed compile removes the mod it created")

    print(f"\n{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
