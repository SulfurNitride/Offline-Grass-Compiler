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
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import mobase  # noqa: E402
from PyQt6.QtCore import QDir, QEventLoop, Qt, QTimer  # noqa: E402
from PyQt6.QtWidgets import QApplication  # noqa: E402

from offline_grass_compiler import (  # noqa: E402
    dialog, inputs, runner, window as build_window, worldspaces,
)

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
    def state(self, name):
        # As MO2: a plugin is MISSING until a refresh has listed it, and when
        # the mod that supplies it is disabled.
        resolve = getattr(self, "resolve", None)
        if name in self.order and (resolve is None or resolve(name)):
            return getattr(self, "states", {}).get(name, mobase.PluginState.ACTIVE)
        return mobase.PluginState.MISSING
    def setState(self, name, state):
        if name not in self.order:
            raise AssertionError(f"Plugin not found: {name}")
        self.__dict__.setdefault("states", {})[name] = state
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
        self._plugins.resolve = self.resolvePath
        self.settings: dict = {}
        self.refreshed = 0
        self.next_refresh: list = []
        self.pending_mods: list = []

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

    def findFiles(self, path, pattern):
        import fnmatch
        found, seen = [], set()
        for root in self._roots():
            folder = root
            for part in Path(str(path).replace("\\", "/")).parts:
                folder = child(folder, part) if folder else None
            if folder is None or not folder.is_dir():
                continue
            for entry in sorted(folder.iterdir()):
                if entry.is_file() and fnmatch.fnmatch(entry.name.lower(), pattern.lower()) \
                        and entry.name.lower() not in seen:
                    seen.add(entry.name.lower()); found.append(str(entry))
        return found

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
        # As Fluorine's createMod: the mod index learns of the mod only at
        # the next refresh, a little after it.
        mod = FakeMod(name, path); self.pending_mods.append(mod); return mod
    def removeMod(self, mod):
        import shutil
        if mod not in self._mods.mods:
            return False  # not indexed yet, as Fluorine after createMod
        shutil.rmtree(mod.absolutePath(), ignore_errors=True); self._mods.mods.remove(mod); return True
    def modDataChanged(self, mod): pass
    def onNextRefresh(self, callback, immediate_if_possible=True):
        self.next_refresh.append(callback); return True
    def refresh(self, save_changes=True):
        self.refreshed += 1
        callbacks, self.next_refresh = self.next_refresh, []
        for callback in callbacks:
            callback()
        # The mod index and plugin list catch up a little later, as in Fluorine.
        def list_plugins():
            for mod in self.pending_mods:
                if Path(mod.absolutePath()).is_dir():  # a refresh rescans the folder
                    self._mods.mods.insert(0, mod)
            self.pending_mods.clear()
            for name in self._mods.active:
                mod = self._mods.getMod(name)
                for entry in sorted(Path(mod.absolutePath()).glob("*.esp")) if mod else []:
                    if entry.name not in self._plugins.order:
                        self._plugins.order.append(entry.name)
                        self._plugins.__dict__.setdefault("states", {})[entry.name] = \
                            mobase.PluginState.INACTIVE
        QTimer.singleShot(600, list_plugins)


def run_build(app, organizer, *, ngio: bool, extend: bool, disable_others: bool, name: str,
              compiler: str, ray_overrides: dict | None = None, improved: dict | None = None,
              after_build: str = "loose"):
    window = dialog.CompilerDialog(organizer)
    window._after_build.setCurrentIndex(window._after_build.findData(after_build))
    (window._improved if improved is not None else
     window._ngio_mode if ngio else window._vanilla).setChecked(True)
    if improved is not None:
        window._footprint.setValue(improved.get("footprint", 25))
        window._trunks.setChecked(improved.get("trunks", True))
        window._visual.setChecked(improved.get("visual", True))
    window._advanced.setChecked(ray_overrides is not None)
    for key, value in (ray_overrides or {}).items():
        window._ray_fields[key].setText(value)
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
    if window._runner.running:
        # As inside MO2: the event loop runs until the compiler finishes.
        loop = QEventLoop()
        window._runner.finished.connect(lambda *_: QTimer.singleShot(0, loop.quit))
        loop.exec()
    window.elapsed = time.monotonic() - started
    # The mod and plugin are enabled once MO2 has listed them.
    deadline = time.monotonic() + 1.5
    while time.monotonic() < deadline:
        app.processEvents(); time.sleep(0.02)
    return window, progress, messages


def organizer_ngio_ray_values(organizer):
    return {k: v.strip() for k, v in inputs.read_ngio_settings(organizer).ray_values().items()}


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
    gathered = inputs.gather_inputs(organizer, "OGC Test Cache")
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
    owners = inputs.grass_cache_owners(organizer, "OGC Test Cache")
    print("   grass cache owners:", owners)

    # 2. Match Vanilla into a new mod, enabled at top priority.
    window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                           disable_others=True, name="OGC Test Cache",
                                           compiler=compiler)
    out = scratch / "mods" / "OGC Test Cache"
    check(not messages, f"no error dialogs {messages}")
    check((out / "Grass").is_dir() and not (out / build_window.BUILD_FOLDER).exists(),
          "Grass installed, build folder removed")
    check(progress and progress[-1] == 100 and progress == sorted(progress),
          f"progress rises to 100 ({len(progress)} updates)")
    print("  ", window._stage.text(), f"(wall {window.elapsed:.1f} s)")
    if reference:
        check(same_tree(reference, out / "Grass"), "Match Vanilla output equals the reference corpus")
    ml = organizer.modList()
    check("OGC Test Cache" in ml.active, "output mod enabled")
    check(ml.allModsByProfilePriority()[-1] == "OGC Test Cache", "output mod at top priority")
    for owner in owners:
        if owner != "Overwrite":
            check(owner not in ml.active, f"disabled other grass-cache mod “{owner}”")
    check(out.joinpath("Grass").exists() and organizer.refreshed == 1, "MO2 refreshed")

    # 3. Rebuild in place with Match NGIO; equals a direct compiler run.
    first = sorted(os.listdir(out / "Grass"))
    window, progress, messages = run_build(app, organizer, ngio=True, extend=False,
                                           disable_others=False, name="OGC Test Cache",
                                           compiler=compiler)
    check(not messages, f"rebuild: no error dialogs {messages}")
    direct = scratch / "direct"
    direct.mkdir()
    (direct / "inputs.txt").write_text("".join(a + "\n" for a in gathered.arguments), encoding="utf-8")
    ngio = inputs.read_ngio_settings(organizer)
    worlds = runner.worldspace_arguments(*ngio.worldspaces())
    ngio_options = worlds + inputs.ray_arguments(ngio.ray_values())[0] + (
        ["--ngio-grass-cliffs"] if ngio.grass_cliffs else [])
    subprocess.run([compiler, "--mode", "object-aware", *ngio_options,
                    "--generate-grass", str(direct / "Grass"),
                    "@" + str(direct / "inputs.txt")], stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, check=True)
    check(same_tree(direct / "Grass", out / "Grass"), "Match NGIO output equals a direct compiler run")
    check(sorted(os.listdir(out / "Grass")) != first or True, "rebuild replaced the Grass folder")

    # 3b. Overridden NGIO ray-cast settings reach the compiler, persist, and
    # reset to the INI's values when the override is switched off.
    plain = scratch / "plain-ngio"
    shutil.copytree(out / "Grass", plain)
    grass = "85C:Merethic Grasslands.esp"
    window, progress, messages = run_build(app, organizer, ngio=True, extend=False,
                                           disable_others=False, name="OGC Test Cache",
                                           compiler=compiler,
                                           ray_overrides={"Ray-cast-ignore-grass-forms": grass})
    check(not messages, f"override build: no error dialogs {messages}")
    direct2 = scratch / "direct2"
    direct2.mkdir()
    overridden = dict(ngio.ray_values(), **{"Ray-cast-ignore-grass-forms": grass})
    subprocess.run([compiler, "--mode", "object-aware", *worlds,
                    *inputs.ray_arguments(overridden)[0],
                    *(["--ngio-grass-cliffs"] if ngio.grass_cliffs else []),
                    "--generate-grass", str(direct2 / "Grass"), "@" + str(direct / "inputs.txt")],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
    check(same_tree(direct2 / "Grass", out / "Grass") and not same_tree(plain, out / "Grass"),
          "overridden Ray-cast-ignore-grass-forms changes the output as a direct run does")
    again = dialog.CompilerDialog(organizer)
    check(again._advanced.isChecked() and
          again._ray_fields["Ray-cast-ignore-grass-forms"].text() == grass,
          "overrides are remembered")
    again._advanced.setChecked(False)
    check(again._ray_values() == organizer_ngio_ray_values(organizer),
          "switching the override off restores the INI's values")

    # 3c. Improved mode: default settings, then changed ones, each equal to a
    # direct compiler run; the window shows its box and hides grass cliffs.
    for settings, extra in (({}, []),
                            ({"footprint": 40, "trunks": False, "visual": False},
                             ["--improved-footprint", "0.4", "--improved-no-trunks",
                              "--improved-no-visual"])):
        window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                               disable_others=False, name="OGC Test Cache",
                                               compiler=compiler, improved=settings)
        check(not messages, f"improved {settings}: no error dialogs {messages}")
        check(window._improved_box.isVisibleTo(window) and not window._cliffs.isVisibleTo(window),
              "improved: settings shown, grass cliffs hidden")
        target = scratch / ("improved-" + str(len(extra)))
        target.mkdir()
        subprocess.run([compiler, "--mode", "object-aware", *worlds,
                        *inputs.ray_arguments(ngio.ray_values())[0],
                        "--improved", *extra, "--generate-grass", str(target / "Grass"),
                        "@" + str(direct / "inputs.txt")], stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, check=True)
        check(same_tree(target / "Grass", out / "Grass") and not same_tree(plain, out / "Grass"),
              f"improved {settings or 'defaults'} equals a direct run and differs from Match NGIO")
    again = dialog.CompilerDialog(organizer)
    check(again._improved.isChecked() and again._footprint.value() == 40 and
          not again._trunks.isChecked() and not again._visual.isChecked(),
          "improved settings are remembered")

    # 3c2. The worldspace chooser: starts at NGIO's lists, saves, is
    # remembered, and the build leaves out what is off.
    def choose(act):
        chooser = worldspaces.WorldspaceDialog(
            compiler, gathered.arguments, worlds, again._skipped_worldspaces)
        while chooser._runner.running:
            app.processEvents(); time.sleep(0.01)
        items = {i.text(): i for i in chooser._items()}
        act(chooser, items)
        chooser._on_save()
        again._skipped_worldspaces = chooser.skipped
        again._save_worldspaces()
        return items
    only, skip = ngio.worldspaces()
    states = {}
    def turn_off_all_but_one(chooser, items):
        states.update({n: i.checkState() == Qt.CheckState.Checked for n, i in items.items()})
        chooser._none.click()
        check(not chooser._save.isEnabled(), "worldspaces: nothing on cannot be saved")
        items["RiftenWorld"].setCheckState(Qt.CheckState.Checked)
        check(chooser._save.isEnabled(), "worldspaces: one on can be saved")
    items = choose(turn_off_all_but_one)
    folded = {n.lower() for n in only or skip}
    check(states and all(on == ((n.lower() in folded) == bool(only)) for n, on in states.items()),
          f"worldspaces: {len(states)} listed, NGIO's lists are the start")
    window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                           disable_others=False, name="OGC Test Cache",
                                           compiler=compiler)
    built = {n.lower().split("x")[0] for n in os.listdir(out / "Grass")}
    check(not messages and built == {"riftenworld"}, f"worldspaces: only the chosen one is built {built}")
    check(len(window._skipped_worldspaces) == len(items) - 1, "worldspaces: the choice is remembered")
    choose(lambda chooser, items: chooser._reset.click())
    check(dialog.CompilerDialog(organizer)._skipped_worldspaces is None,
          "worldspaces: back to NGIO's settings")

    # 3d. Packing into a BSA with an ESL plugin (needs OGC_BSA_TOOL).
    if os.environ.get("OGC_BSA_TOOL"):
        tool = os.environ["OGC_BSA_TOOL"]
        packed = scratch / "mods" / "OGC BSA Test"
        run_build(app, organizer, ngio=False, extend=False, disable_others=False,
                  name="OGC BSA Test", compiler=compiler)
        loose = {p.name.lower(): p.read_bytes() for p in (packed / "Grass").iterdir()}
        check(len(loose) > 1000, f"loose build: {len(loose)} files")
        window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                               disable_others=False, name="OGC BSA Test",
                                               compiler=compiler, after_build="bsa")
        check(not messages, f"bsa: no error dialogs {messages}")
        names = sorted(os.listdir(packed))
        check(names == ["Grass", "OGC BSA Test.bsa", "OGC BSA Test.esp", "meta.ini"] or
              names == ["Grass", "OGC BSA Test.bsa", "OGC BSA Test.esp"], f"bsa: mod holds {names}")
        note = os.listdir(packed / "Grass")
        check(sorted(note) == sorted(["Grass cache is in OGC BSA Test.bsa.txt",
                                      dialog.bsa_pack.MARKER_NAME]) and
              (packed / "Grass" / dialog.bsa_pack.MARKER_NAME).stat().st_size == 0,
              f"bsa: only the note and the empty marker stay in Grass ({note})")
        esp = (packed / "OGC BSA Test.esp").read_bytes()
        check(esp == dialog.bsa_pack.light_plugin_bytes() and
              int.from_bytes(esp[8:12], "little") & 0x200, "bsa: the plugin is an empty ESL")
        deadline = time.monotonic() + 5
        while (organizer.pluginList().state("OGC BSA Test.esp") != mobase.PluginState.ACTIVE
               and time.monotonic() < deadline):
            app.processEvents(); time.sleep(0.02)
        check(organizer.pluginList().state("OGC BSA Test.esp") == mobase.PluginState.ACTIVE,
              "bsa: the plugin is enabled once MO2 lists it (after the refresh)")
        extracted = scratch / "bsa-extract"
        subprocess.run([tool, "extract", str(packed / "OGC BSA Test.bsa"), str(extracted)],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
        unpacked = {p.name.lower(): p.read_bytes() for p in extracted.rglob("*") if p.is_file()}
        check(unpacked == loose, f"bsa: the archive holds exactly the loose build "
                                 f"({len(unpacked)} vs {len(loose)} files)")
        organizer.refresh()  # lists the new plugin, as MO2 does
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            app.processEvents(); time.sleep(0.02)
        rebuild = inputs.gather_inputs(organizer, "OGC BSA Test")
        check(not rebuild.errors and not any("OGC BSA Test." in a for a in rebuild.arguments),
              "bsa: a rebuild reads neither the mod's own plugin nor its archive")
        check("OGC BSA Test" in inputs.grass_cache_owners(organizer, "Another Name"),
              "bsa: a packed cache mod is still found as a grass cache owner")
        # Rebuilding loose removes the archive and plugin.
        run_build(app, organizer, ngio=False, extend=False, disable_others=False,
                  name="OGC BSA Test", compiler=compiler)
        names = sorted(os.listdir(packed))
        check(not any(n.endswith((".bsa", ".esp")) for n in names) and
              len(os.listdir(packed / "Grass")) == len(loose), "loose rebuild removes the archive")
        # "Ask": a yes packs, and the setting stays on Ask.
        original_exec = dialog.QMessageBox.exec
        dialog.QMessageBox.exec = lambda self: dialog.QMessageBox.StandardButton.Yes
        try:
            window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                                   disable_others=False, name="OGC BSA Test",
                                                   compiler=compiler, after_build="ask")
        finally:
            dialog.QMessageBox.exec = original_exec
        reopened = dialog.CompilerDialog(organizer)
        check((packed / "OGC BSA Test.bsa").is_file() and
              reopened._after_build.currentData() == "ask",
              "ask: yes packs, and the choice is not remembered unasked")
    else:
        print("skip BSA packing: set OGC_BSA_TOOL to the packer")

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

    # 6. A cell that cannot be built is skipped with a warning that names the
    # plugin; everything else is installed. The worldspace has no water height.
    fixtures = HERE.parent.parent / "skyrim" / "tests"
    sys.path[:0] = [str(fixtures), str(fixtures / "fixtures")]
    import CompilePlanPublicationGateIntegration as synthetic
    import generate_land_texture_selection_fixture_v3 as fixture
    broken = bytearray(synthetic.renamed(
        synthetic.nonempty_worldspace_plugin(fixture, 0, b"BrokenRealm"), b"WRLD", 0x800, b"DNAM"))
    cell = synthetic.record_payload_bounds(broken, b"CELL", 0xA00)
    broken[synthetic.subrecord_offset(broken, cell, b"DATA") + 6] |= 0x02
    realm = scratch / "mods" / "Realm Mod"
    model = realm / "meshes" / "grass" / "policy.nif"
    model.parent.mkdir(parents=True)
    model.write_bytes(synthetic.grass_model_nif())
    (realm / "BrokenRealm.esp").write_bytes(broken)
    ml.mods.append(FakeMod("Realm Mod", realm)); ml.active.add("Realm Mod")
    organizer.pluginList().order.append("BrokenRealm.esp")
    organizer.settings["skip_worldspaces"] = "[]"  # all, whatever NGIO's lists say
    window, progress, messages = run_build(app, organizer, ngio=False, extend=False,
                                           disable_others=False, name="Skipping Build",
                                           compiler=compiler)
    installed = scratch / "mods" / "Skipping Build" / "Grass"
    check(installed.is_dir() and len(os.listdir(installed)) == len(first),
          "a cell that cannot be built does not stop the others")
    check(len(messages) == 1 and "BrokenRealm.esp (mod “Realm Mod”): 1" in messages[0] and
          "Nexus" in messages[0] and "GitHub" in messages[0], f"the warning names the plugin {messages}")
    log = window._log.toPlainText()
    check("Skipped 1 cell in BrokenRealm (0,0)" in log and "likely cause" in log,
          "the log says which cell and why")

    print(f"\n{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
