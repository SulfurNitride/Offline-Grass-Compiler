"""End-to-end test of the New Vegas window against a mock organizer, which
reads a real MO2 instance read-only and creates mods in a scratch folder. Run
it with MO2's Python, as test_plugin.py (see README.md):

  test_new_vegas.py INSTANCE PROFILE COMPILER SCRATCH
"""
from __future__ import annotations

import dataclasses
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path[:0] = [str(HERE), str(ROOT / "scripts")]

import mo2_inputs  # noqa: E402
import test_plugin as mock  # noqa: E402  (puts the plugin's folder on the path)
from PyQt6.QtCore import QEventLoop, QTimer  # noqa: E402
from PyQt6.QtWidgets import QApplication, QMessageBox  # noqa: E402

import offline_grass_compiler  # noqa: E402
from offline_grass_compiler import cache_window, new_vegas  # noqa: E402


class CacheOrganizer(mock.FakeOrganizer):
    def __init__(self, instance: Path, profile: str, scratch_mods: Path):
        self.instance, self.scratch = instance, scratch_mods
        folder = instance / "profiles" / profile
        self._profile = mock.FakeProfile(folder)
        lines = (folder / "modlist.txt").read_text(encoding="utf-8-sig").splitlines()
        mods = [mock.FakeMod(l[1:], instance / "mods" / l[1:]) for l in reversed(lines) if l[:1] in "+-"]
        self._mods = mock.FakeModList([m for m in mods if m._path.is_dir()],
                                      {l[1:] for l in lines if l.startswith("+")})
        self.data = mo2_inputs.data_folders(instance, folder)[-1]
        active = {l.strip().lstrip("*").lower() for l in
                  (folder / "plugins.txt").read_text(encoding="utf-8-sig").splitlines()}
        order = [l.strip() for l in (folder / "loadorder.txt").read_text(encoding="utf-8-sig").splitlines()]
        self._plugins = mock.FakePluginList([n for n in order if n and n[0] != "#" and n.lower() in active])
        self.settings, self.refreshed, self.next_refresh, self.pending_mods = {}, 0, [], []


def main(argv):
    instance, profile, compiler, scratch = Path(argv[1]), argv[2], argv[3], Path(argv[4])
    app = QApplication.instance() or QApplication([])
    shutil.rmtree(scratch, ignore_errors=True)
    (scratch / "mods").mkdir(parents=True)
    # The files the package holds beside the code.
    files = scratch / "files"
    files.mkdir()
    (files / "GrassCacheFNV.dll").write_bytes(b"the game plugin")
    shutil.copy(ROOT / "fallout-nv/plugin/GrassCacheFNV.ini", files)
    game = dataclasses.replace(new_vegas.NEW_VEGAS, files=str(files))
    new_vegas.NewVegasDialog.GAME = game
    failures = []

    def check(condition, message):
        print(("ok   " if condition else "FAIL ") + message)
        if not condition:
            failures.append(message)

    messages = []
    QMessageBox.warning = staticmethod(lambda *a: messages.append(a[2]))
    organizer = CacheOrganizer(instance, profile, scratch / "mods")
    out = scratch / "mods" / "Ain't That a Blade in the Grass"
    ini = out / "NVSE" / "Plugins" / "GrassCacheFNV.ini"

    def build(name="Ain't That a Blade in the Grass", program=compiler, **values):
        messages.clear()
        window = new_vegas.NewVegasDialog(organizer)
        for field, value in values.items():
            widget = getattr(window, "_" + field)
            if field == "detail":
                widget.setCurrentIndex(widget.findData(value))
            else:
                (widget.setChecked if isinstance(value, bool) else widget.setValue)(value)
        window._mod_name.setText(name)
        window._compiler.setText(program)
        window.start()
        if window._runner.running:
            loop = QEventLoop()
            window._runner.finished.connect(lambda *_: QTimer.singleShot(0, loop.quit))
            loop.exec()
        deadline = time.monotonic() + 1.5  # enabled once MO2 has listed the mod
        while time.monotonic() < deadline:
            app.processEvents()
            time.sleep(0.02)
        return window

    tools = offline_grass_compiler.createPlugins()
    check(len({t.name() for t in tools}) == 3, f"three tools: {[t.name() for t in tools]}")

    paths = offline_grass_compiler.default_compiler_path
    offline_grass_compiler.default_compiler_path = lambda program="skyrim": (
        compiler if program == game.program else str(scratch / "missing"))
    only = [t.name() for t in offline_grass_compiler.createPlugins()]
    offline_grass_compiler.default_compiler_path = paths
    check(only == [new_vegas.NewVegasDialog.PLUGIN], "the New Vegas package offers only New Vegas")

    gathered = cache_window.gather_inputs(game, organizer, "Ain't That a Blade in the Grass")
    script = subprocess.run([sys.executable, str(ROOT / "scripts/mo2_inputs.py"), "--instance",
                             str(instance), "--profile", profile], capture_output=True, text=True, check=True)
    check(not gathered.errors and gathered.arguments == script.stdout.splitlines(),
          f"same inputs as scripts/mo2_inputs.py: {gathered.plugins} plugins, "
          f"{gathered.asset_sources} asset sources")

    window = build()
    print("  ", window._stage.text())
    check(not messages, f"no error dialogs {messages}")
    check(window._density.value() == 4 and "--density 4" in window._log.toPlainText(), "density 4 by default")
    check(not (out / ".ogc-build").exists() and (out / "NVSE/Plugins/GrassCacheFNV.dll").is_file(),
          "game plugin installed, build folder removed")
    check("Ain't That a Blade in the Grass" in organizer.modList().active and
          organizer.modList().allModsByProfilePriority()[-1] == "Ain't That a Blade in the Grass", "enabled at top priority")
    direct = scratch / "direct"
    (scratch / "inputs.txt").write_text(script.stdout)
    subprocess.run([compiler, "--out", str(direct), "--density", "4", "--arguments",
                    str(scratch / "inputs.txt")], stdout=subprocess.DEVNULL, check=True)
    check(len(os.listdir(direct)) > 1 and mock.same_tree(direct, out / "Grass"),
          f"{len(os.listdir(direct))} caches, equal to a direct compiler run")

    ini.write_text(ini.read_text().replace("StartFadePercent=60", "StartFadePercent=75"))
    build(density=1, distant=9, objects=False)
    text = ini.read_text()
    check("ThinWithDistance=1" in text and "Instancing=1" in text, "distant grass is thinned by default")
    check(not messages and "StartFadePercent=75" in text and "\nCells=9\n" in text and
          text.count("\nCells=") == 1, "a rebuild keeps the player's ini changes and sets the distance")
    check(not mock.same_tree(direct, out / "Grass"), "density and object check change the output")
    again = new_vegas.NewVegasDialog(organizer)
    check((again._density.value(), again._distant.value(), again._objects.isChecked()) == (1, 9, False),
          "settings are remembered")
    declared = {t.name(): {s.key for s in t.settings()} for t in tools}[new_vegas.NewVegasDialog.PLUGIN]
    check(set(organizer.settings) <= declared, f"Mod Organizer knows all settings: {set(organizer.settings) - declared}")

    # The distant view, which is off until chosen.
    check(not again._chosen_parts() and not (out / "Meshes").exists() and "--lod" not in window._log.toPlainText(),
          "no distant view by default")
    for choice in again._parts().values():
        choice.setChecked(True)
    if len(argv) > 5:
        again.show()
        app.processEvents()
        again.grab().save(argv[5])
    has_fixes = cache_window.inputs.active_file(organizer, "nvse/plugins/lod fixes.dll")
    check(("Distant objects need" in again._notes.text()) != has_fixes, f"asks for LOD Fixes only without it (has it: {has_fixes})")
    trees_on = cache_window.distant_trees_on(game, organizer)
    check(("bUseDistantTrees=1" in again._notes.text()) != trees_on, f"names the settings of distant trees if they are off (on: {trees_on})")
    # An earlier version left loose files.
    old = out / "Meshes/landscape/LOD/WastelandNV/Blocks/old.nif"
    old.parent.mkdir(parents=True)
    old.touch()
    check(cache_window.inputs.file_owners(organizer, "", *game.distant_files)[0] == "Ain't That a Blade in the Grass",
          "finds mods with distant objects")
    window = build(land=True, detail="low")
    log = window._log.toPlainText()
    # The names of folders and files stand in the archives as plain text.
    archives = [out / f"Grass/Distance - {kind}.bsa" for kind in ("Meshes", "Textures")]
    meshes, textures = (path.read_bytes()[:4 << 20] if path.is_file() else b"" for path in archives)
    check(not messages and "--lod-parts land,objects,trees" in log and "--lod-detail low" in log and
          rb"textures\landscape\lod\wastelandnv\diffuse" in textures and rb"meshes\landscape\lod\wastelandnv\blocks" in meshes and
          meshes.count(b"wastelandnv.level4.high.") > 100 and not old.exists(),
          f"installs distant land and objects in two archives, without the old files {messages}")
    marked = any(int(n) for n in re.findall(r"distant trees: (\d+)", log))
    check((b"treetypes.lst" in meshes) == marked, f"trees if a plugin marks them (does: {marked})")
    build(land=False)
    check(not any(path.exists() for path in archives), "what is no longer chosen goes away")

    # A damaged plugin record or archive is left out and named; the rest is built.
    fake = scratch / "skips.sh"
    fake.write_text(f"""#!/bin/sh
"{compiler}" "$@"
code=$?
echo 'skipped [Bad [1] Land.esp] LAND 0A000001: damaged'
echo 'skipped [Bad [1] Land.esp] LAND 0A000002: damaged'
echo 'skipped [Bad.bsa] meshes: damaged'
exit $code
""")
    fake.chmod(0o755)
    window = build(program=str(fake))
    check(len(messages) == 1 and "Bad [1] Land.esp: 2" in messages[0] and "Bad.bsa: 1" in messages[0]
          and "Everything else was built" in messages[0] and "Done" in window._stage.text(),
          "skipped data gives a warning that names the files, and the rest is installed")
    fake.write_text("#!/bin/sh\necho 'skipped [Bad.esp] LAND 01: damaged'\necho '[ 0.1 s] 0 files written'\n")
    build(program=str(fake))
    check(len(messages) == 1 and "Bad.esp: 1" in messages[0] and "nothing was changed" in messages[0]
          and len(os.listdir(out / "Grass")) > 1, "nothing left to build: says so, keeps the old caches")

    before = {p.name: p.stat().st_mtime_ns for p in (out / "Grass").iterdir()}
    build(program="/bin/false")
    check(messages and before == {p.name: p.stat().st_mtime_ns for p in (out / "Grass").iterdir()} and
          not (out / ".ogc-build").exists(), "a failed build leaves the old caches")
    build(name="Broken", program="/bin/false")
    check(messages and not (scratch / "mods" / "Broken").exists(), "a failed first build leaves no mod")

    foreign = scratch / "mods" / "Someone Else"
    (foreign / "Grass").mkdir(parents=True)
    (foreign / "Grass" / "WastelandNV.fnvgrass").write_bytes(b"x")
    organizer.modList().mods.append(mock.FakeMod("Someone Else", foreign))
    organizer.modList().active.add("Someone Else")
    window = build(name="Someone Else")
    check(messages and "not made by this tool" in messages[0] and
          (foreign / "Grass/WastelandNV.fnvgrass").read_bytes() == b"x", "refuses a mod it did not create")
    window._mod_name.setText("Ain't That a Blade in the Grass")
    check("Someone Else" in window._notes.text(), "warns about another mod's caches")

    print(f"\n{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
