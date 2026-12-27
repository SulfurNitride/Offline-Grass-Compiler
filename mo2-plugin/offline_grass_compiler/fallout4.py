"""The window for Fallout 4: distant land, objects and trees, without a mod's
models for afar and without a plugin. Its grass is not in the window yet."""
from __future__ import annotations

import os
import struct
from dataclasses import dataclass

import mobase
from PyQt6.QtWidgets import QComboBox, QFormLayout, QGroupBox, QMessageBox, QWidget

from . import inputs
from .cache_window import ResultWindow, gather_inputs
from .runner import CacheRunner, RunResult, default_compiler_path


@dataclass(frozen=True)
class DistanceGame:
    program: str = "fo4_grass_compiler"
    archive: str = ".ba2"
    archives: tuple[str, ...] = ("fallout4 - ",)
    asset_folders: tuple[str, ...] = ("meshes", "textures", "materials", "lodsettings")
    mod_name: str = "Another Settlement Needs Your Sod"


TILES = (".bto", ".btr")  # objects and land
MANY_TILES = 50  # patches bring a few with a repair, which a player should keep


def tiles_in(archive: str) -> int:
    """How many tiles of a distant view a .ba2 has: its names stand at its end as plain text."""
    try:
        with open(archive, "rb") as handle:
            magic, _, kind, _, names = struct.unpack("<4sI4sIQ", handle.read(24))
            if magic != b"BTDX" or kind != b"GNRL" or not names:
                return 0
            handle.seek(names)
            text = handle.read(64 << 20).lower()
            return sum(text.count(end.encode()) for end in TILES)
    except (OSError, struct.error):
        return 0


def distant_view_owners(organizer: mobase.IOrganizer) -> list[str]:
    """Active mods with a distant view of their own, loose or in an archive."""
    owners = []
    for name in inputs.active_mods_highest_first(organizer):
        files = inputs._children([organizer.modList().getMod(name).absolutePath()], "*")
        count = sum(tiles_in(path) for path in files if path.lower().endswith(".ba2"))
        loose = [path for path in files if os.path.basename(path).lower() == "meshes"]
        for part in ("terrain", "*", "*"):  # land is in the map's folder, objects one below
            loose = inputs._children(loose, part)
            count += sum(path.lower().endswith(TILES) for path in loose)
        if count >= MANY_TILES:
            owners.append(name)
    return owners


class Fallout4Dialog(ResultWindow):
    PLUGIN = "Offline Grass Compiler (Fallout 4)"
    GAME = DistanceGame()
    NOTHING = "No map with a distant view was found in this load order."
    KEPT = "The distant view of an earlier build was not changed."

    def __init__(self, organizer: mobase.IOrganizer, parent: QWidget | None = None):
        super().__init__(organizer, CacheRunner, parent)
        layout, outer = self._add_settings_area()
        box = QGroupBox("Distant view (LOD)")
        form = QFormLayout(box)
        self._detail = QComboBox()
        for detail in ("medium", "high", "low"):
            self._detail.addItem(detail.capitalize(), detail)
        self._detail.setToolTip("Low: the smallest files and flat trees, for slower computers. "
                                "High: closer to the real thing, but larger files, and building it "
                                "needs some 10 GB of free memory.")
        form.addRow("Quality:", self._detail)
        layout.addWidget(box)
        self._owners = distant_view_owners(organizer)
        self._boxes = (box, self._output_box_in(layout))
        self._add_progress(outer)
        self._add_buttons(outer)

        self._detail.setCurrentIndex(max(0, self._detail.findData(str(self._setting("distant_detail", "")))))
        self._enable.setChecked(self._flag_setting("enable_mod", True))
        self._mod_name.setText(str(self._setting("output_mod", self.GAME.mod_name)))
        self._compiler.setText(str(self._setting("compiler_path", "")) or
                               default_compiler_path(self.GAME.program))
        self._refresh_notes()

    def _refresh_notes(self) -> None:
        name = self._mod_name.text().strip().lower()
        owners = [owner for owner in self._owners if owner.lower() != name]
        self._show_notes([
            "These also have a distant view, which can mix with the new one. It needs none of them; "
            "disable them: " + ", ".join(owners) + "."] if owners else [])

    def start(self) -> None:
        checked = self._checked_name_and_compiler()
        if checked is None:
            return
        name, compiler = checked
        gathered = gather_inputs(self.GAME, self._organizer, name)
        if gathered.errors:
            QMessageBox.warning(self, self.PLUGIN, "\n".join(gathered.errors))
            return
        for key, value in (("distant_detail", self._detail.currentData()), ("enable_mod", self._enable.isChecked()),
                           ("output_mod", name),
                           ("compiler_path", "" if compiler == default_compiler_path(self.GAME.program) else compiler)):
            self._organizer.setPluginSetting(self.PLUGIN, key, value)
        arguments_file = self._begin_build(name, gathered.arguments)
        if arguments_file is None:
            return
        self._log.clear()
        self._append(f"{gathered.plugins} plugins, {gathered.asset_sources} asset sources → mod “{name}”.")
        self._set_running(True)
        self._stage.setText("Building the distant view…")
        self._runner.start(compiler, ["--lod", "--lod-detail", self._detail.currentData(), "--out",
                                      os.path.join(self._build_folder, "Distance"), "--arguments", arguments_file])

    def _done(self, result: RunResult) -> str:
        return f"the distant view, {result.files:,} files,"

    def _install(self) -> None:
        self._swap_distant_folders(os.path.join(self._build_folder, "Distance"))
        self._finish_install()
