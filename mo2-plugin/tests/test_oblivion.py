"""End-to-end test of the Oblivion window: what differs from New Vegas, which is
the distant view. Run it as test_new_vegas.py:

  test_oblivion.py INSTANCE PROFILE COMPILER SCRATCH
"""
from __future__ import annotations

import dataclasses
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path[:0] = [str(HERE), str(ROOT / "scripts")]

import test_plugin as mock  # noqa: E402  (puts the plugin's folder on the path)
from test_new_vegas import CacheOrganizer  # noqa: E402
from PyQt6.QtCore import QEventLoop, QTimer  # noqa: E402
from PyQt6.QtWidgets import QApplication, QMessageBox  # noqa: E402

from offline_grass_compiler import cache_window, oblivion  # noqa: E402

NAME = "Oblivion Window Test"  # the instance may have a mod with the usual name
# Stands in for the compiler: writes a cache and a file for each part asked for.
FAKE = r"""#!/bin/sh
echo "$@" > "$(dirname "$0")/arguments.txt"
while [ $# -gt 0 ]; do
    case "$1" in
        --out) out="$2" ;;
        --lod) lod="$2" ;;
        --lod-parts) parts="$2" ;;
    esac
    shift
done
mkdir -p "$out" && echo grass > "$out/Tamriel.obgrass"
case "$parts" in *land*) mkdir -p "$lod/Meshes" "$lod/Textures"; echo land > "$lod/Meshes/land.nif" ;; esac
case "$parts" in *trees*|*objects*) mkdir -p "$lod/DistantLOD"; echo list > "$lod/DistantLOD/Tamriel_0_0.lod" ;; esac
echo "[  0.1 s] 1 files written"
"""


def main(argv):
    instance, profile, compiler, scratch = Path(argv[1]), argv[2], argv[3], Path(argv[4])
    app = QApplication.instance() or QApplication([])
    shutil.rmtree(scratch, ignore_errors=True)
    (scratch / "mods").mkdir(parents=True)
    files = scratch / "files"
    files.mkdir()
    (files / "GrassCacheOB.dll").write_bytes(b"the game plugin")
    shutil.copy(ROOT / "oblivion/plugin/GrassCacheOB.ini", files)
    game = dataclasses.replace(oblivion.OBLIVION, files=str(files))
    oblivion.OblivionDialog.GAME = game
    fake = scratch / "fake.sh"
    fake.write_text(FAKE)
    fake.chmod(0o755)
    failures, messages = [], []

    def check(condition, message):
        print(("ok   " if condition else "FAIL ") + message)
        if not condition:
            failures.append(message)

    QMessageBox.warning = staticmethod(lambda *a: messages.append(a[2]))
    organizer = CacheOrganizer(instance, profile, scratch / "mods")
    out = scratch / "mods" / NAME

    def build(program=str(fake), **values):
        messages.clear()
        window = oblivion.OblivionDialog(organizer)
        for field, value in values.items():
            widget = getattr(window, "_" + field)
            (widget.setChecked if isinstance(value, bool) else widget.setValue)(value)
        window._mod_name.setText(NAME)
        window._compiler.setText(program)
        window.start()
        if window._runner.running:
            loop = QEventLoop()
            window._runner.finished.connect(lambda *_: QTimer.singleShot(0, loop.quit))
            loop.exec()
        deadline = time.monotonic() + 1.0
        while time.monotonic() < deadline:
            app.processEvents()
            time.sleep(0.02)
        return window

    def ini():
        return (out / "OBSE/Plugins/GrassCacheOB.ini").read_text()

    gathered = cache_window.gather_inputs(game, organizer, NAME)
    script = subprocess.run([sys.executable, str(ROOT / "scripts/mo2_inputs.py"), "--instance",
                             str(instance), "--profile", profile], capture_output=True, text=True, check=True)
    check(not gathered.errors and gathered.arguments == script.stdout.splitlines(),
          f"same inputs as scripts/mo2_inputs.py: {gathered.plugins} plugins, "
          f"{gathered.asset_sources} asset sources")

    window = oblivion.OblivionDialog(organizer)
    check(window._mod_name.text() == game.mod_name and window._density.value() == 2 and window._distant.value() == 12 and window._objects.isChecked()
          and not window._chosen_parts(), "grass is on by default, land, objects and trees are off")
    check("xOBSE" not in window._notes.text(), "finds the script extender in the root folder of a mod")
    if len(argv) > 5:
        for choice in window._parts().values():
            choice.setChecked(True)
        window.show()
        app.processEvents()
        window.grab().save(argv[5])
        for choice in window._parts().values():
            choice.setChecked(False)
    window._trees.setChecked(True)
    check("Without Land" in window._notes.text(), "says what trees without land look like")
    window._land.setChecked(True)
    check("Without Land" not in window._notes.text(), "and not with land")

    window = build()
    used = (scratch / "arguments.txt").read_text()
    check(not messages and "--lod" not in used and "--density 2" in used and "--texture-threshold 0.3" in used,
          f"only grass by default {messages}")
    check((out / "Grass/Tamriel.obgrass").is_file() and (out / "OBSE/Plugins/GrassCacheOB.dll").is_file()
          and not (out / ".ogc-build").exists() and not (out / "DistantLOD").exists()
          and "AsFarAsObjects=0" in ini(), "installs grass, the game's own trees")

    check("ThinWithDistance=0" in ini(), "distant grass is not thinned by default")
    build(thin=True)
    again = oblivion.OblivionDialog(organizer)
    check("ThinWithDistance=1" in ini() and again._thin.isChecked(),
          "thinning can be chosen, and is remembered")
    build(thin=False)
    check("ThinWithDistance=0" in ini(), "and turned off again, also in an ini from before")

    build(land=True, trees=True)
    used = (scratch / "arguments.txt").read_text()
    check(not messages and "--lod-parts land,trees" in used and (out / "Meshes/land.nif").is_file()
          and (out / "DistantLOD/Tamriel_0_0.lod").is_file() and "AsFarAsObjects=1" in ini(),
          "installs what was chosen, trees as far as objects")
    again = oblivion.OblivionDialog(organizer)
    check(again._chosen_parts() == ["land", "trees"], "the choice is remembered")

    before = ini()
    build(program="/bin/false")
    check(messages and (out / "Meshes/land.nif").is_file() and ini() == before, "a failed build changes nothing")
    build(land=False, trees=False)
    check(not (out / "Meshes").exists() and not (out / "DistantLOD").exists() and "AsFarAsObjects=0" in ini(),
          "what is no longer chosen goes away")

    window = build(program=compiler, land=True, rocks=True, trees=True)
    print("  ", window._stage.text())
    lists = len(list((out / "DistantLOD").glob("*.lod")))
    check(not messages and lists > 0 and any((out / "Meshes/landscape/LOD").iterdir()) and
          (out / "Textures/LandscapeLOD/Objects.dds").is_file() and len(list((out / "Grass").iterdir())) > 1,
          f"the real compiler makes all of it: {lists} lists")

    print(f"\n{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
