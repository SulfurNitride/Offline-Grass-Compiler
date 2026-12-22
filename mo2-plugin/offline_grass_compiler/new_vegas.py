"""The window for Fallout: New Vegas: builds Grass/*.fnvgrass with
fnv_grass_compiler and installs it with GrassCacheFNV.dll, which shows it."""
from __future__ import annotations

import os
import re
import shutil

import mobase
from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import (
    QCheckBox, QFormLayout, QGroupBox, QHBoxLayout, QLabel, QLineEdit, QMessageBox, QPushButton,
    QSpinBox, QWidget,
)

from . import inputs, log_text
from .runner import NewVegasRunner, RunResult, default_compiler_path
from .window import BuildWindow

PROGRAM = "fnv_grass_compiler"
CACHE_EXTENSION = ".fnvgrass"
# GrassCacheFNV.dll and its ini, beside this file.
GAME_FILES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "new_vegas_files")
INIS = ("Fallout.ini", "FalloutCustom.ini")
# Compiler option, INI key of [Grass], and the game's own value.
GRASS_SETTINGS = (
    ("--texture-threshold", "fTexturePctThreshold", 0.0),
    ("--grasses-per-texture", "iMaxGrassTypesPerTexure", 2),  # the game's spelling
    ("--min-grass-size", "iMinGrassSize", 80),
)


def gather_inputs(organizer: mobase.IOrganizer, output_mod: str) -> inputs.CompileInputs:
    """The same list as fallout-nv/scripts/mo2_inputs.py, but from Mod Organizer's own
    view of the profile: plugins in load order, then loose folders and
    archives, the winning one first."""
    out = inputs.CompileInputs()
    roots = [r for r in inputs.data_roots(organizer, output_mod) if r and os.path.isdir(r)]
    files: dict[str, str] = {}  # lower-case name -> the file that wins
    for root in roots:
        for name in sorted(os.listdir(root)):
            if name.lower().endswith((".esm", ".esp", ".bsa")):
                files.setdefault(name.lower(), os.path.join(root, name))
    order = inputs.active_plugins(organizer)
    out.errors += [f"Active plugin not found: {n}" for n in order if n.lower() not in files]
    if not order:
        out.errors.append("No active plugins.")

    args = [files[n.lower()] for n in order if n.lower() in files]
    for root in roots:
        if inputs._has_child_dir(root, "meshes"):
            args += ["--loose", os.path.normpath(root)]
    archives = {name: path for name, path in sorted(files.items()) if name.endswith(".bsa")}
    # A plugin's archives start with its name, and a later plugin wins. The
    # game's own come last.
    wanted = [path for plugin in reversed(order) for name, path in archives.items()
              if name.startswith(plugin.rsplit(".", 1)[0].lower())]
    wanted += [path for name, path in archives.items()
               if name.startswith("fallout - ") or name == "update.bsa"]
    for path in dict.fromkeys(wanted):
        # Mod Organizer's stand-in, with one nameless file.
        if os.path.basename(path).lower() != "fallout - invalidation.bsa":
            args += ["--bsa", path]

    out.arguments = args
    out.plugins = len(order)
    out.asset_sources = args.count("--loose") + args.count("--bsa")
    if out.asset_sources == 0:
        out.errors.append("No meshes folders or archives found.")
    return out


def grass_arguments(organizer: mobase.IOrganizer) -> list[str]:
    """The profile's [Grass] settings that decide where grass grows."""
    values: dict = {}
    for name in INIS:
        path = organizer.profile().absoluteIniFilePath(name)
        if path and os.path.isfile(path):
            with open(path, "rb") as handle:
                values.update(inputs.read_simpleini(handle.read().decode("utf-8-sig", "replace")))
    arguments = []
    for option, key, default in GRASS_SETTINGS:
        text = values.get(("grass", key.lower()), "")
        number = inputs.simpleini_double(text) if text else default
        arguments += [option, str(type(default)(default if number is None else number))]
    return arguments


def ini_with(text: str, key: str, value: int) -> str:
    """The plugin's ini with one value changed; everything else stays."""
    changed, count = re.subn(rf"(?mi)^([ \t]*{key}[ \t]*=)[^\r\n]*", rf"\g<1>{value}", text)
    return changed if count else f"{text.rstrip()}\n\n[DistantGrass]\n{key}={value}\n"


class NewVegasDialog(BuildWindow):
    PLUGIN = "Offline Grass Compiler (New Vegas)"

    def __init__(self, organizer: mobase.IOrganizer, parent: QWidget | None = None):
        super().__init__(organizer, NewVegasRunner, parent)
        layout, outer = self._add_settings_area()

        box = QGroupBox("Grass")
        form = QFormLayout(box)
        self._density = QSpinBox()
        self._density.setRange(1, 10)
        self._density.setSuffix("×")
        self._density.setToolTip("1× is as much grass as the game has. More grass costs "
                                 "frame rate, most of all at high resolutions.")
        self._distant = QSpinBox()
        self._distant.setRange(2, 20)
        self._distant.setSuffix(" cells")
        self._distant.setSpecialValueText("Off")
        self._distant.setToolTip("How far away grass is shown. The game's own reach is 2 cells.")
        self._objects = QCheckBox("Keep grass out of roads, rocks, buildings and other objects")
        form.addRow("Density (4× recommended):", self._density)
        form.addRow("Distant grass:", self._distant)
        form.addRow(self._objects)
        layout.addWidget(box)

        self._output_box = QGroupBox("Output")
        output = QFormLayout(self._output_box)
        self._mod_name = QLineEdit()
        self._mod_name.textChanged.connect(self._refresh_notes)
        self._compiler = QLineEdit()
        browse = QPushButton("Browse…")
        browse.clicked.connect(self._browse_compiler)
        row = QHBoxLayout()
        row.addWidget(self._compiler)
        row.addWidget(browse)
        self._enable = QCheckBox("Enable the mod and give it top priority when finished")
        output.addRow("Output mod:", self._mod_name)
        output.addRow("Compiler:", row)
        output.addRow(self._enable)
        layout.addWidget(self._output_box)

        self._notes = QLabel()
        self._notes.setWordWrap(True)
        self._notes.setTextFormat(Qt.TextFormat.PlainText)
        layout.addWidget(self._notes)
        self._add_progress(outer)
        self._add_buttons(outer)
        self._grass_box = box

        self._density.setValue(self._number_setting("density", 4))
        self._distant.setValue(self._number_setting("distant_cells", 12))
        self._objects.setChecked(self._flag_setting("check_objects", True))
        self._enable.setChecked(self._flag_setting("enable_mod", True))
        self._mod_name.setText(str(self._setting("output_mod", "Ain't That a Blade in the Grass")))
        self._compiler.setText(str(self._setting("compiler_path", "")) or
                               default_compiler_path(PROGRAM))
        self._refresh_notes()

    def _number_setting(self, key: str, default: int) -> int:
        try:
            return int(self._setting(key, default))
        except (TypeError, ValueError):
            return default

    def _save_settings(self) -> None:
        compiler = self._compiler.text().strip()
        for key, value in (
                ("density", self._density.value()), ("distant_cells", self._distant.value()),
                ("check_objects", self._objects.isChecked()), ("enable_mod", self._enable.isChecked()),
                ("output_mod", self._mod_name.text().strip()),
                ("compiler_path", "" if compiler == default_compiler_path(PROGRAM) else compiler)):
            self._organizer.setPluginSetting(self.PLUGIN, key, value)

    def _refresh_notes(self) -> None:
        notes = []
        game = self._organizer.managedGame().dataDirectory().absolutePath()
        if not os.path.isfile(os.path.join(os.path.dirname(game), "nvse_loader.exe")):
            notes.append("xNVSE (nvse_loader.exe) was not found in the game's folder. The game "
                         "shows the new grass only when it runs with xNVSE.")
        owners = inputs.grass_cache_owners(self._organizer, self._mod_name.text().strip(),
                                           CACHE_EXTENSION)
        if owners:
            notes.append("These also have New Vegas grass caches, which can mix with the new "
                         "ones; disable or remove them: " + ", ".join(owners) + ".")
        self._notes.setText("\n".join("⚠ " + n for n in notes))
        self._notes.setVisible(bool(notes))

    def _set_running(self, running: bool) -> None:
        for widget in (self._grass_box, self._output_box, self._build, self._close):
            widget.setEnabled(not running)
        self._cancel.setEnabled(running)
        self._progress.setRange(0, 0 if running else 100)  # busy while it runs

    # Build --------------------------------------------------------------
    def start(self) -> None:
        checked = self._checked_name_and_compiler()
        if checked is None:
            return
        name, compiler = checked
        if not os.path.isfile(os.path.join(GAME_FILES, "GrassCacheFNV.dll")):
            QMessageBox.warning(self, self.PLUGIN, "GrassCacheFNV.dll is missing from this "
                                f"plugin's folder:\n{GAME_FILES}")
            return
        gathered = gather_inputs(self._organizer, name)
        if gathered.errors:
            QMessageBox.warning(self, self.PLUGIN, "\n".join(gathered.errors))
            return
        self._save_settings()
        arguments_file = self._begin_build(name, gathered.arguments)
        if arguments_file is None:
            return
        arguments = ["--out", os.path.join(self._build_folder, "Grass"),
                     "--density", str(self._density.value()), *grass_arguments(self._organizer)]
        if not self._objects.isChecked():
            arguments.append("--keep-in-objects")
        self._log.clear()
        self._append(f"{gathered.plugins} plugins, {gathered.asset_sources} asset sources → "
                     f"mod “{name}”.")
        self._append("Options: " + " ".join(arguments[2:]))
        self._set_running(True)
        self._stage.setText("Growing grass…")
        self._runner.start(compiler, arguments + ["--arguments", arguments_file])

    def _on_finished(self, result: RunResult) -> None:
        self._set_running(False)
        self._progress.setValue(0)
        if result.ok and result.files == 0:
            result.ok = False
            result.errors.append("No grass was found in this load order.")
        if result.ok:
            try:
                self._install()
            except OSError as error:
                result.ok = False
                result.errors.append(f"Could not install the result: {error}")
        if not result.ok:
            self._cleanup_failed()
            self._stage.setText("Cancelled." if result.cancelled else "Failed.")
            if not result.cancelled:
                reason = "\n".join(result.errors) or f"exit code {result.exit_code}"
                self._append("Error: " + reason)
                QMessageBox.warning(self, self.PLUGIN, log_text.skipped_records_warning(
                    result.skipped, built=False) if result.skipped and result.exit_code == 0
                    and result.files == 0 else "The build failed:\n" + reason +
                    "\n\nThe grass of an earlier build was not changed.")
            return
        self._progress.setValue(100)
        left_out = "; some data was skipped, see the log" if result.skipped else ""
        self._stage.setText(
            f"Done: grass for {result.files} maps in {result.seconds:.1f} s{left_out}.")
        self._append(self._stage.text())
        if result.skipped:
            QMessageBox.warning(self, self.PLUGIN,
                                log_text.skipped_records_warning(result.skipped, built=True))

    def _install(self) -> None:
        """Swaps the new Grass folder in and puts the game plugin beside it."""
        plugins = os.path.join(self._target_folder, "NVSE", "Plugins")
        os.makedirs(plugins, exist_ok=True)
        shutil.copyfile(os.path.join(GAME_FILES, "GrassCacheFNV.dll"),
                        os.path.join(plugins, "GrassCacheFNV.dll"))
        # An ini from an earlier build keeps what the player changed in it.
        ini = os.path.join(plugins, "GrassCacheFNV.ini")
        source = ini if os.path.isfile(ini) else os.path.join(GAME_FILES, "GrassCacheFNV.ini")
        with open(source, encoding="utf-8", errors="surrogateescape", newline="") as handle:
            text = handle.read()
        with open(ini, "w", encoding="utf-8", errors="surrogateescape", newline="") as handle:
            handle.write(ini_with(text, "Cells", self._distant.value()))

        grass = os.path.join(self._target_folder, "Grass")
        shutil.rmtree(grass, ignore_errors=True)
        os.replace(os.path.join(self._build_folder, "Grass"), grass)
        shutil.rmtree(self._build_folder, ignore_errors=True)

        self._enabled_output = set()
        mod = self._organizer.modList().getMod(self._target_name)
        if mod is not None:
            self._organizer.modDataChanged(mod)
        self._organizer.refresh()
        if self._enable.isChecked():
            self._enable_output(self._target_name, [])
