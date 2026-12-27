"""End-to-end test of the Fallout 4 window, as test_new_vegas.py:

  test_fallout4.py INSTANCE PROFILE COMPILER SCRATCH [PICTURE_OF_THE_WINDOW]
"""
from __future__ import annotations

import shutil
import subprocess
import sys
import time
from pathlib import Path

import test_new_vegas as cache  # first: it puts the plugin's folder on the path
from PyQt6.QtCore import QEventLoop, QTimer
from PyQt6.QtWidgets import QApplication, QMessageBox

import offline_grass_compiler
from offline_grass_compiler import cache_window, fallout4

NAME = fallout4.DistanceGame.mod_name


def main(argv):
    instance, profile, compiler, scratch = Path(argv[1]), argv[2], argv[3], Path(argv[4])
    app = QApplication.instance() or QApplication([])
    shutil.rmtree(scratch, ignore_errors=True)
    (scratch / "mods").mkdir(parents=True)
    failures, messages = [], []

    def check(condition, message):
        print(("ok   " if condition else "FAIL ") + message)
        if not condition:
            failures.append(message)

    QMessageBox.warning = staticmethod(lambda *a: messages.append(a[2]))
    organizer = cache.CacheOrganizer(instance, profile, scratch / "mods")
    script = subprocess.run([sys.executable, str(cache.ROOT / "scripts/mo2_inputs.py"), "--instance",
                             str(instance), "--profile", profile], capture_output=True, text=True, check=True)
    lines = script.stdout.splitlines()
    # Mod Organizer names those active that plugins.txt leaves out; the stand-in reads only the file.
    names = [Path(line).name for line in lines if line.lower().endswith((".esm", ".esp", ".esl"))]
    organizer._plugins = cache.mock.FakePluginList(names)
    gathered = cache_window.gather_inputs(fallout4.Fallout4Dialog.GAME, organizer, NAME)
    check(not gathered.errors and gathered.arguments == lines, "same inputs as scripts/mo2_inputs.py: "
          f"{gathered.plugins} plugins, {gathered.asset_sources} asset sources {gathered.errors}")

    def build(program, name=NAME, detail="low"):
        messages.clear()
        window = fallout4.Fallout4Dialog(organizer)
        window._detail.setCurrentIndex(window._detail.findData(detail))
        window._mod_name.setText(name)
        window._compiler.setText(str(program))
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

    # A small part of one map: the whole takes a minute.
    small = scratch / "small.sh"
    small.write_text(f"""#!/bin/sh
exec "{compiler}" --worldspace Commonwealth --center 2 -10 --radius 2 "$@"
""")
    small.chmod(0o755)
    window = fallout4.Fallout4Dialog(organizer)
    check(window._detail.currentData() == "medium", "medium by default")
    print("   notes:", window._notes.text())
    if len(argv) > 5:
        window.show()
        app.processEvents()
        window.grab().save(argv[5])
    out = scratch / "mods" / NAME
    window = build(small)
    print("  ", window._stage.text())
    tiles = list((out / "Meshes/Terrain/Commonwealth/Objects").glob("*.bto"))
    check(not messages and tiles and any((out / "Textures").rglob("*.dds")) and not (out / ".ogc-build").exists(),
          f"installs {len(tiles)} tiles of objects, and removes the build folder {messages}")
    mods = organizer.modList()
    check(NAME in mods.active and mods.allModsByProfilePriority()[-1] == NAME, "enabled at top priority")
    land = out / "Meshes/Terrain/Other"
    land.mkdir()
    for i in range(fallout4.MANY_TILES):
        (land / f"{i}.btr").touch()
    again = fallout4.Fallout4Dialog(organizer)
    owners = fallout4.distant_view_owners(organizer)
    check(NAME in owners and NAME not in again._notes.text(), "finds distant views, and does not warn of its own")
    check(not any("Unofficial" in owner for owner in owners), "does not ask to disable a patch with a few tiles")
    declared = {t.name(): {s.key for s in t.settings()} for t in offline_grass_compiler.createPlugins()}
    check(set(organizer.settings) <= declared[fallout4.Fallout4Dialog.PLUGIN], "Mod Organizer knows all settings")
    check(again._detail.currentData() == "low", "the quality is remembered")

    old = out / "Meshes/Terrain/Commonwealth/Objects/old.bto"
    old.touch()
    build("/bin/false")
    check(messages and old.exists() and not (out / ".ogc-build").exists(), "a failed build changes nothing")
    build(small)
    check(not messages and not old.exists(), "a new build leaves nothing of the old one")
    build("/bin/false", name="Broken")
    check(messages and not (scratch / "mods/Broken").exists(), "a failed first build leaves no mod")
    print(f"\n{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
