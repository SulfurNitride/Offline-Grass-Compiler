"""The Offline Grass Compiler window: options, progress, and installing the result."""
from __future__ import annotations

import json
import os
import shutil
import stat
import time

import mobase
from PyQt6.QtCore import QProcess, QSize, Qt, QTimer
from PyQt6.QtWidgets import (
    QApplication, QButtonGroup, QCheckBox, QComboBox, QDialog, QFileDialog, QFormLayout, QGroupBox, QHBoxLayout, QLabel,
    QFrame, QLineEdit, QMessageBox, QPlainTextEdit, QProgressBar, QPushButton, QRadioButton,
    QScrollArea, QSizePolicy, QSpinBox, QVBoxLayout, QWidget,
)

from . import bsa_pack, inputs

PLUGIN_NAME = "Offline Grass Compiler"
ISSUES_URL = "https://github.com/SulfurNitride/Offline-Grass-Compiler/issues"
BUILD_FOLDER = ".ogc-build"
OWNER_KEY = "created_by_offline_grass_compiler"
INVALID_NAME_CHARACTERS = set('<>:"/\\|?*')

# Share of the progress bar per compiler stage (start, end), in percent.
STAGES = {
    "scan": (0, 8, "Reading plugins"),
    "plan": (8, 40, "Planning cells"),
    "place": (40, 70, "Placing grass"),
    "assemble": (70, 85, "Assembling caches"),
    "write": (85, 100, "Writing files"),
}


class _Log(QPlainTextEdit):
    """Asks for a small height, so the window opens compact; grows when resized."""

    def sizeHint(self) -> QSize:
        return QSize(super().sizeHint().width(), 100)


# Grass models a base-game record names but the game never shipped.
_KNOWN_MISSING_MODELS = {
    "meshes/landscape/grass/dlc02volcanicashrocks01.nif": "Dragonborn.esm",
}


def _missing_model_text(event) -> str:
    path = str(event.get("model_path", "?"))
    owner = _KNOWN_MISSING_MODELS.get(path.lower().replace("\\", "/"))
    if owner:
        return (f"Skipped {path.rsplit('/', 1)[-1]}: {owner} names a grass model the game "
                "never shipped. The game skips it too; nothing to fix.")
    grass = str(event.get("grass", "?"))
    plugin = grass.split(":", 1)[0]
    return (f"Missing grass model {path} (grass {grass}, from {plugin}). The game skips it "
            "too, so the only effect is no grass of this type; install the mod that "
            "provides the mesh if you expect it.")


# The compiler's steps, in the words the log uses, with what each counts.
_PHASES = {
    "startup": ("Start up", None),
    "scan": ("Read plugins", "plugins"),
    "resolve": ("Resolve load order", None),
    "index-records": ("Index records", None),
    "plan-cells": ("Plan cells", "landscapes"),
    "ngio-schedule": ("NGIO cell load order", "worldspaces"),
    "object-scene-wait": ("Wait for object scene", None),
    "object-settings": ("NGIO settings", None),
    "ngio-radius": ("NGIO capsule radius", None),
    "place-cells": ("Place grass", "cells"),
    "ngio-task-grid": ("NGIO task grid", None),
    "assemble": ("Assemble caches", "cells"),
    "write": ("Write files", "files"),
    "summary": ("Summary", None),
}


def _seconds(value: float) -> str:
    return f"{value:.2f} s" if value < 10 else f"{value:.1f} s"


def _unreadable_model_lines(event) -> list:
    # A grass mesh the compiler could not read, skipped on request. Ask for
    # a report: either the file is damaged or the compiler should read it.
    path = str(event.get("model_path", "?"))
    return [
        f"Skipped unreadable grass model {path} (grass {event.get('grass', '?')}): "
        f"{event.get('error', '?')}",
        f"  It comes from {event.get('source', '?')}. That grass type is left out, which is "
        "probably what the game does too.",
        "  Please report it, with this log (Copy log) and the mod's name, at " + ISSUES_URL,
    ]


def _phase_lines(event) -> list:
    # The compiler's own timing of each step: how long, how many items and
    # how fast, the slowest item, and which step took longest.
    lines = []
    total = float(event.get("total_seconds") or 0.0)
    lines.append(f"Time by step (compiler {_seconds(total)}):")
    longest = None
    for phase in event.get("phases") or []:
        name = str(phase.get("phase"))
        seconds = float(phase.get("seconds") or 0.0)
        label, unit = _PHASES.get(name, (name, None))
        text = f"  {label}: {_seconds(seconds)}"
        items = int(phase.get("items") or 0)
        if items and unit:
            rate = f", {items / seconds:,.0f}/s" if seconds >= 0.01 else ""
            text += f" \u2013 {items:,} {unit}{rate}"
        slowest = phase.get("slowest") or {}
        if slowest.get("item"):
            text += f"; slowest {slowest['item']} ({_seconds(float(slowest.get('seconds') or 0.0))})"
        parts = phase.get("parts") or []
        if parts:
            text += " [" + ", ".join(
                f"{part.get('name')} {_seconds(float(part.get('seconds') or 0.0))}"
                for part in parts) + "]"
        lines.append(text)
        if longest is None or seconds > longest[1]:
            longest = (label, seconds)
    scene = float(event.get("object_scene_build_seconds") or 0.0)
    if scene > 0:
        lines.append(f"  Object scene (built alongside the steps above): {_seconds(scene)}")
    if longest:
        lines.append(f"Longest step: {longest[0]} ({_seconds(longest[1])}).")
    return lines


def _write_tip(event, windows: bool):
    # On Windows, antivirus scanning of each new file is the usual reason
    # writing dominates a build; say what to do about it.
    if not windows:
        return None
    total = float(event.get("total_seconds") or 0.0)
    write = sum(float(p.get("seconds") or 0.0) for p in event.get("phases") or []
                if p.get("phase") == "write")
    if write < 2.0 or write < total / 2:
        return None
    return ("Writing took most of the time. On Windows the likely cause is antivirus "
            "scanning each new file: excluding your MO2 mods folder from Windows "
            "Defender (Windows Security > Virus & threat protection > Manage "
            "settings > Exclusions) can make it much faster.")


class _Settings(QScrollArea):
    """The settings: as tall as their content while the screen has room,
    scrolling on short screens instead of squeezing."""

    def sizeHint(self) -> QSize:
        content = self.widget().sizeHint()
        screen = self.screen()
        room = screen.availableGeometry().height() - 320 if screen else content.height()
        return QSize(content.width() + self.verticalScrollBar().sizeHint().width(),
                     max(200, min(content.height(), room)))


def default_compiler_path() -> str:
    name = "offline_compile_plan.exe" if os.name == "nt" else "offline_compile_plan"
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), "bin", name)


class CompilerDialog(QDialog):
    def __init__(self, organizer: mobase.IOrganizer, parent: QWidget | None = None):
        super().__init__(parent)
        self._organizer = organizer
        self._process: QProcess | None = None
        self._buffer = b""
        self._events: list[dict] = []
        self._errors: list[str] = []
        self._complete: dict | None = None
        self._started = 0.0
        self._mod_created = False
        self._enabled_output: set[str] = set()
        self._ngio = inputs.read_ngio_settings(organizer)

        self.setWindowTitle(PLUGIN_NAME)
        self.setMinimumWidth(620)
        outer = QVBoxLayout(self)
        content = QWidget()
        layout = QVBoxLayout(content)
        layout.setContentsMargins(0, 0, 0, 0)
        self._settings = _Settings()
        self._settings.setWidget(content)
        self._settings.setWidgetResizable(True)
        self._settings.setFrameShape(QFrame.Shape.NoFrame)
        self._settings.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        outer.addWidget(self._settings, 0)

        mode_box = QGroupBox("Mode")
        mode_layout = QVBoxLayout(mode_box)
        self._vanilla = QRadioButton("Match Vanilla")
        self._ngio_mode = QRadioButton("Match NGIO")
        self._improved = QRadioButton("Improved – beta")
        vanilla_help = QLabel("The game engine's own grass, byte for byte. Grass grows through "
                              "rocks and floors, as in the unmodified game.")
        ngio_help = QLabel("Keeps grass out of rocks, buildings and roads, like a No Grass In "
                           "Objects precache. About 97% of cells identical to NGIO's.")
        improved_help = QLabel("Match NGIO with less clipping: also removes grass inside rocks "
                               "anywhere, against walls and trunks, and in driftwood or branch "
                               "piles. Grass under bridges and overhangs with room keeps it.")
        for label in (vanilla_help, ngio_help, improved_help):
            label.setWordWrap(True)
            # Never squeezed below their wrapped height on short screens.
            label.setSizePolicy(QSizePolicy.Policy.Preferred, QSizePolicy.Policy.Minimum)
            label.setContentsMargins(22, 0, 0, 6)
            label.setStyleSheet("color: gray")
        group = QButtonGroup(self)
        group.addButton(self._vanilla)
        group.addButton(self._ngio_mode)
        group.addButton(self._improved)
        mode_layout.addWidget(self._vanilla)
        mode_layout.addWidget(vanilla_help)
        mode_layout.addWidget(self._ngio_mode)
        mode_layout.addWidget(ngio_help)
        mode_layout.addWidget(self._improved)
        mode_layout.addWidget(improved_help)
        layout.addWidget(mode_box)

        # Improved mode's own settings (compiler --improved-*).
        self._improved_box = QGroupBox("Improved settings")
        improved_layout = QFormLayout(self._improved_box)
        self._footprint = QSpinBox()
        self._footprint.setRange(0, 100)
        self._footprint.setSuffix(" %")
        self._footprint.setToolTip("Grass is removed when an object beside it comes within this "
                                   "share of the grass's width (25% by default; 0 turns it off). "
                                   "Higher values clear more grass around rocks and walls.")
        self._trunks = QCheckBox("Remove grass inside tree trunks")
        self._trunks.setToolTip("Tree trunks are not in NGIO's collision layers, so NGIO lets "
                                "grass grow through them.")
        self._visual = QCheckBox("Use the shape of solid objects that have no collision")
        self._visual.setToolTip("Driftwood, branch piles and similar objects have no collision, "
                                "so NGIO cannot see them. Their visible, opaque mesh is used "
                                "instead; effects, foliage and glow cards are ignored.")
        improved_layout.addRow("Clear of objects beside the grass:", self._footprint)
        improved_layout.addRow(self._trunks)
        improved_layout.addRow(self._visual)
        layout.addWidget(self._improved_box)

        options_box = QGroupBox("Options")
        options_layout = QVBoxLayout(options_box)
        detected = "on" if self._ngio.extend_grass_count else "off"
        source = "your GrassControl.ini" if self._ngio.ini_path else "NGIO's default"
        self._extend = QCheckBox(f"Extend grass count (NGIO setting; {source} says {detected})")
        self._extend.setToolTip("Must match NGIO's Extend-grass-count, or dense cells are laid "
                                "out differently from what NGIO expects.")
        cliffs = "on" if self._ngio.grass_cliffs else "off"
        self._cliffs = QCheckBox(f"Grass cliffs (NGIO setting; {source} says {cliffs}) – beta")
        self._cliffs.setToolTip("Match NGIO: grass under one of NGIO's cliff objects moves up onto "
                                "the cliff, as NGIO's Grass-cliffs-enabled does.")
        self._skip_unreadable = QCheckBox("Skip grass models the compiler cannot read (listed in the log)")
        self._skip_unreadable.setToolTip(
            "A grass mesh the compiler cannot read is skipped like a missing one: that grass "
            "type is left out, which is probably what the game does too. Off: the build stops "
            "at the first such mesh.")
        self._enable = QCheckBox("Enable the mod and give it top priority when finished")
        self._owners = inputs.grass_cache_owners(organizer, self._mod_name_setting())
        self._disable_others = QCheckBox()
        self._disable_others.setToolTip("Old caches from another mod would mix with the new ones "
                                        "in cells this compile does not write.")
        options_layout.addWidget(self._extend)
        options_layout.addWidget(self._cliffs)
        options_layout.addWidget(self._skip_unreadable)
        options_layout.addWidget(self._enable)
        options_layout.addWidget(self._disable_others)
        self._update_owner_toggle()
        after_row = QHBoxLayout()
        after_row.addWidget(QLabel("After building:"))
        self._after_build = QComboBox()
        for label, value in (("Ask", "ask"),
                             ("Pack into a BSA with an ESL plugin", "bsa"),
                             ("Keep loose files", "loose")):
            self._after_build.addItem(label, value)
        self._after_build.setToolTip(
            "A BSA holds the whole cache in one archive instead of thousands of loose files. "
            "An empty light (ESL) plugin of the same name makes the game load it; it does not "
            "count toward the plugin limit.")
        after_row.addWidget(self._after_build, 1)
        options_layout.addLayout(after_row)
        name_row = QHBoxLayout()
        name_row.addWidget(QLabel("Output mod:"))
        self._mod_name = QLineEdit()
        self._mod_name.textChanged.connect(self._on_name_changed)
        name_row.addWidget(self._mod_name)
        options_layout.addLayout(name_row)
        compiler_row = QHBoxLayout()
        compiler_row.addWidget(QLabel("Compiler:"))
        self._compiler = QLineEdit()
        browse = QPushButton("Browse…")
        browse.clicked.connect(self._browse_compiler)
        compiler_row.addWidget(self._compiler)
        compiler_row.addWidget(browse)
        options_layout.addLayout(compiler_row)
        layout.addWidget(options_box)

        # NGIO's ray-cast settings: shown as GrassControl.ini gives them, and
        # editable only when overridden.
        self._advanced = QCheckBox("Override NGIO's ray-cast settings")
        self._advanced.setChecked(False)
        self._advanced.setToolTip("Off: use the values in your GrassControl.ini, as NGIO does. "
                                  "On: build with the values below instead.")
        # The fields show only while the override is on.
        self._ray_container = QGroupBox()
        advanced_layout = QFormLayout(self._ray_container)
        self._ray_fields: dict[str, QLineEdit] = {}
        for key, _, _ in inputs.RAY_SETTINGS:
            edit = QLineEdit()
            edit.setPlaceholderText("(none)")
            self._ray_fields[key] = edit
            advanced_layout.addRow(key + ":", edit)
        self._advanced.toggled.connect(self._on_override_toggled)
        layout.addWidget(self._advanced)
        layout.addWidget(self._ray_container)

        self._notes = QLabel()
        self._notes.setWordWrap(True)
        self._notes.setTextFormat(Qt.TextFormat.RichText)
        layout.addWidget(self._notes)

        self._stage = QLabel("Ready.")
        self._progress = QProgressBar()
        self._progress.setRange(0, 100)
        self._progress.setValue(0)
        outer.addWidget(self._stage)
        outer.addWidget(self._progress)
        self._log = _Log()
        self._log.setReadOnly(True)
        self._log.setMaximumBlockCount(2000)
        self._log.setMinimumHeight(80)
        outer.addWidget(self._log, 1)

        buttons = QHBoxLayout()
        buttons.addStretch(1)
        self._build = QPushButton("Build")
        self._build.setDefault(True)
        self._build.clicked.connect(self.start)
        self._cancel = QPushButton("Cancel")
        self._cancel.setEnabled(False)
        self._cancel.clicked.connect(self.cancel)
        self._close = QPushButton("Close")
        self._close.clicked.connect(self.reject)
        copy_log = QPushButton("Copy log")
        copy_log.setToolTip("Copy the whole log, to paste into a bug report.")
        copy_log.clicked.connect(self._copy_log)
        buttons.insertWidget(0, copy_log)
        for button in (self._build, self._cancel, self._close):
            buttons.addWidget(button)
        outer.addLayout(buttons)

        self._load_settings()
        for button in (self._vanilla, self._ngio_mode, self._improved):
            button.toggled.connect(self._refresh_notes)
            button.toggled.connect(self._update_advanced)
        self._update_advanced()
        self._refresh_notes()

    # Settings -----------------------------------------------------------
    def _setting(self, key: str, default):
        value = self._organizer.pluginSetting(PLUGIN_NAME, key)
        return default if value is None or value == "" else value

    def _flag_setting(self, key: str, default: bool) -> bool:
        value = self._setting(key, default)
        return value if isinstance(value, bool) else str(value).lower() in ("true", "1", "on")

    def _mod_name_setting(self) -> str:
        return str(self._setting("output_mod", "Offline Grass Cache"))

    def _load_settings(self) -> None:
        mode = str(self._setting("mode", "vanilla"))
        {"ngio": self._ngio_mode, "improved": self._improved}.get(mode, self._vanilla).setChecked(True)
        try:
            footprint = int(self._setting("improved_footprint", 25))
        except (TypeError, ValueError):
            footprint = 25
        self._footprint.setValue(max(0, min(100, footprint)))
        self._trunks.setChecked(self._flag_setting("improved_trunks", True))
        self._visual.setChecked(self._flag_setting("improved_visual", True))
        extend = str(self._setting("extend_grass_count", "auto"))
        self._extend.setChecked(self._ngio.extend_grass_count if extend == "auto" else extend == "on")
        cliffs = str(self._setting("grass_cliffs", "auto"))
        self._cliffs.setChecked(self._ngio.grass_cliffs if cliffs == "auto" else cliffs == "on")
        self._enable.setChecked(bool(self._setting("enable_mod", True)))
        self._skip_unreadable.setChecked(self._flag_setting("skip_unreadable_models", True))
        after = self._after_build.findData(str(self._setting("after_build", "ask")))
        self._after_build.setCurrentIndex(max(after, 0))
        self._mod_name.setText(self._mod_name_setting())
        self._compiler.setText(str(self._setting("compiler_path", "")) or default_compiler_path())
        overrides = str(self._setting("ray_overrides", ""))
        try:
            values = json.loads(overrides) if overrides else None
        except ValueError:
            values = None
        self._fill_ray_fields(values if isinstance(values, dict) else None)
        self._advanced.setChecked(isinstance(values, dict))

    def _save_settings(self) -> None:
        set_ = lambda key, value: self._organizer.setPluginSetting(PLUGIN_NAME, key, value)
        set_("mode", "improved" if self._improved.isChecked() else
             "ngio" if self._ngio_mode.isChecked() else "vanilla")
        set_("improved_footprint", self._footprint.value())
        set_("improved_trunks", self._trunks.isChecked())
        set_("improved_visual", self._visual.isChecked())
        extend = "on" if self._extend.isChecked() else "off"
        set_("extend_grass_count", "auto" if self._extend.isChecked() == self._ngio.extend_grass_count else extend)
        set_("grass_cliffs", "auto" if self._cliffs.isChecked() == self._ngio.grass_cliffs
             else ("on" if self._cliffs.isChecked() else "off"))
        set_("enable_mod", self._enable.isChecked())
        set_("skip_unreadable_models", self._skip_unreadable.isChecked())
        set_("after_build", self._after_build.currentData())
        set_("output_mod", self._mod_name.text().strip())
        compiler = self._compiler.text().strip()
        set_("compiler_path", "" if compiler == default_compiler_path() else compiler)
        set_("ray_overrides", json.dumps(self._ray_values()) if self._advanced.isChecked() else "")

    def _fill_ray_fields(self, values: dict | None) -> None:
        ini = self._ngio.ray_values()
        for key, edit in self._ray_fields.items():
            edit.setText(str((values or ini).get(key, ini[key])))

    def _ray_values(self) -> dict:
        return {key: edit.text().strip() for key, edit in self._ray_fields.items()}

    def _on_override_toggled(self, checked: bool) -> None:
        self._update_advanced()
        if not checked:
            self._fill_ray_fields(None)

    def _update_advanced(self) -> None:
        self._advanced.setVisible(not self._vanilla.isChecked())
        self._ray_container.setVisible(not self._vanilla.isChecked() and self._advanced.isChecked())
        # The compiler does not combine Improved with grass cliffs yet.
        self._cliffs.setVisible(self._ngio_mode.isChecked())
        self._improved_box.setVisible(self._improved.isChecked())
        self._settings.updateGeometry()
        self.adjustSize()

    # UI helpers ---------------------------------------------------------
    def _update_owner_toggle(self) -> None:
        if self._owners:
            self._disable_others.setText("Disable other grass-cache mods: " + ", ".join(
                o for o in self._owners if o != "Overwrite"))
            self._disable_others.setChecked(any(o != "Overwrite" for o in self._owners))
            self._disable_others.setVisible(any(o != "Overwrite" for o in self._owners))
        else:
            self._disable_others.setChecked(False)
            self._disable_others.setVisible(False)

    def _on_name_changed(self) -> None:
        self._owners = inputs.grass_cache_owners(self._organizer, self._mod_name.text().strip())
        self._update_owner_toggle()
        self._refresh_notes()

    def _refresh_notes(self) -> None:
        notes = inputs.ngio_notes(self._ngio, not self._vanilla.isChecked(),
                                  improved=self._improved.isChecked())
        if "Overwrite" in self._owners:
            notes.append("Overwrite contains grass cache files, and Overwrite always wins over "
                         "mods. Move or delete Overwrite's Grass folder.")
        self._notes.setText("".join(f"<p>⚠ {n}</p>" for n in notes))
        self._notes.setVisible(bool(notes))

    def _browse_compiler(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Locate offline_compile_plan",
                                              os.path.dirname(self._compiler.text()))
        if path:
            self._compiler.setText(path)

    def _append(self, text: str) -> None:
        self._log.appendPlainText(text)

    def _copy_log(self) -> None:
        QApplication.clipboard().setText(self._log.toPlainText())
        self._stage.setText("Log copied.")

    def _set_running(self, running: bool) -> None:
        for widget in (self._build, self._close, self._vanilla, self._ngio_mode, self._improved,
                       self._extend, self._cliffs, self._skip_unreadable, self._after_build,
                       self._enable,
                       self._disable_others,
                       self._mod_name, self._compiler, self._advanced, self._ray_container,
                       self._improved_box):
            widget.setEnabled(not running)
        self._cancel.setEnabled(running)

    def _set_stage(self, stage: str, fraction: float = 0.0) -> None:
        start, end, label = STAGES[stage]
        self._stage.setText(label + "…")
        self._progress.setValue(int(start + (end - start) * max(0.0, min(1.0, fraction))))

    # Build --------------------------------------------------------------
    def _mod_folder(self, name: str) -> str:
        return os.path.join(self._organizer.modsPath(), name)

    def _prepare_mod(self, name: str) -> str | None:
        """Creates the output mod, or checks an existing one is ours."""
        existing = self._organizer.modList().getMod(name)
        if existing is not None:
            if not existing.pluginSetting(PLUGIN_NAME, OWNER_KEY, False):
                QMessageBox.warning(self, PLUGIN_NAME,
                                    f"A mod called “{name}” already exists and was not made by "
                                    "this tool. Choose another output mod name.")
                return None
            return existing.absolutePath()
        mod = self._organizer.createMod(mobase.GuessedString(name))
        if mod is None:
            QMessageBox.warning(self, PLUGIN_NAME, f"Could not create the mod “{name}”.")
            return None
        mod.setPluginSetting(PLUGIN_NAME, OWNER_KEY, True)
        self._mod_created = True
        self._created_mod = mod
        return mod.absolutePath()

    def start(self) -> None:
        name = self._mod_name.text().strip()
        if not name or any(c in INVALID_NAME_CHARACTERS for c in name) or name.endswith((" ", ".")):
            QMessageBox.warning(self, PLUGIN_NAME, "Enter a valid output mod name.")
            return
        compiler = self._compiler.text().strip()
        if not os.path.isfile(compiler):
            QMessageBox.warning(self, PLUGIN_NAME, f"The compiler was not found:\n{compiler}")
            return
        if os.name != "nt" and not os.access(compiler, os.X_OK):
            try:
                os.chmod(compiler, os.stat(compiler).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
            except OSError as error:
                QMessageBox.warning(self, PLUGIN_NAME, f"The compiler is not executable: {error}")
                return
        ray_arguments, ray_errors = inputs.ray_arguments(
            self._ray_values() if self._advanced.isChecked() else self._ngio.ray_values())
        if not self._vanilla.isChecked() and ray_errors:
            QMessageBox.warning(self, PLUGIN_NAME, "\n".join(ray_errors))
            return
        gathered = inputs.gather_inputs(self._organizer, name)
        if gathered.errors:
            QMessageBox.warning(self, PLUGIN_NAME, "\n".join(gathered.errors))
            return
        self._save_settings()
        self._mod_created = False
        folder = self._prepare_mod(name)
        if folder is None:
            return
        self._target_name = name
        self._target_folder = folder
        self._build_folder = os.path.join(folder, BUILD_FOLDER)
        shutil.rmtree(self._build_folder, ignore_errors=True)
        os.makedirs(self._build_folder)
        arguments_file = os.path.join(self._build_folder, "inputs.txt")
        with open(arguments_file, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("".join(a + "\n" for a in gathered.arguments))

        match_ngio = self._ngio_mode.isChecked()
        improved = self._improved.isChecked()
        # With NGIO's ray cast off, NGIO keeps grass out of nothing; Improved
        # still checks objects, at NGIO's ray-cast settings.
        object_aware = improved or (match_ngio and self._ngio.flag("RayCastConfig", "Ray-cast-enabled"))
        arguments = ["--mode", "object-aware" if object_aware else "engine-matching",
                     "--generate-grass", os.path.join(self._build_folder, "Grass")]
        if self._extend.isChecked():
            arguments.append("--ngio-extend-grass-count")
        if self._skip_unreadable.isChecked():
            arguments.append("--skip-unreadable-grass-models")
        if object_aware:
            arguments += ray_arguments
            if improved:
                arguments.append("--improved")
                if self._footprint.value() != 25:
                    arguments += ["--improved-footprint", repr(self._footprint.value() / 100.0)]
                if not self._trunks.isChecked():
                    arguments.append("--improved-no-trunks")
                if not self._visual.isChecked():
                    arguments.append("--improved-no-visual")
            elif self._cliffs.isChecked():
                arguments.append("--ngio-grass-cliffs")
        arguments.append("@" + arguments_file)

        self._log.clear()
        self._append(f"{gathered.plugins} plugins, {gathered.asset_sources} asset sources, "
                     f"{gathered.settings_files} settings files.")
        self._append(("Improved" if improved else "Match NGIO" if match_ngio else "Match Vanilla") +
                     (", extended grass count" if self._extend.isChecked() else "") +
                     f" → mod “{name}”.")
        self._buffer = b""
        self._events = []
        self._errors = []
        self._complete = None
        self._set_running(True)
        self._set_stage("scan")
        self._started = time.monotonic()
        self._process = QProcess(self)
        self._process.setProgram(compiler)
        self._process.setArguments(arguments)
        self._process.readyReadStandardOutput.connect(self._read_output)
        self._process.readyReadStandardError.connect(self._read_errors)
        self._process.finished.connect(self._finished)
        self._process.errorOccurred.connect(self._process_error)
        self._process.start()

    def cancel(self) -> None:
        if self._process is not None:
            self._append("Cancelling…")
            self._cancelled = True
            self._process.kill()

    def _read_errors(self) -> None:
        text = bytes(self._process.readAllStandardError()).decode("utf-8", "replace").strip()
        if text:
            self._append(text)

    def _read_output(self) -> None:
        self._buffer += bytes(self._process.readAllStandardOutput())
        *lines, self._buffer = self._buffer.split(b"\n")
        for line in lines:
            if b'"event":"cell"' in line or not line.strip():
                continue
            try:
                event = json.loads(line)
            except ValueError:
                continue
            self._handle(event)

    def _handle(self, event: dict) -> None:
        kind = event.get("event")
        if kind == "progress":
            stage = event.get("stage")
            total = event.get("total") or 0
            fraction = (event.get("completed") or 0) / total if total else 0.0
            if stage in STAGES:
                self._set_stage(stage, fraction)
                if stage == "plan" and fraction >= 1.0:
                    self._set_stage("place")
        elif kind == "error":
            message = str(event.get("message"))
            self._errors.append(message)
            self._append("Error: " + message)
            if message.startswith("grass geometry ") and not self._skip_unreadable.isChecked():
                self._append("To build anyway, tick \u201cSkip grass models the compiler cannot "
                             "read\u201d. Please report the file named above: " + ISSUES_URL)
        elif kind == "unreadable-grass-model":
            for line in _unreadable_model_lines(event):
                self._append(line)
        elif kind == "object-scene":
            self._append("Collision scene: {} objects, {} models.".format(
                event.get("instances", "?"), event.get("models", "?")))
            if event.get("visual_models"):
                self._append("Objects without collision: {:,} solid models, {:,} placed.".format(
                    event["visual_models"], event.get("visual_instances", 0)))
        elif kind == "object-capsule-radius":
            self._append(f"NGIO capsule radius: {event.get('radius')} (from {event.get('cell')}).")
        elif kind == "object-settings":
            for warning in event.get("warnings") or []:
                self._append("NGIO setting skipped, as NGIO skips it: " + str(warning))
            if event.get("grass_cliffs"):
                self._append(f"Grass cliffs: {event.get('cliff_instances', 0):,} cliff objects.")
            if event.get("ignored_instances"):
                self._append(f"Ignoring {event['ignored_instances']:,} objects (Ray-cast-ignore-forms).")
        elif kind == "object-aware-summary" and event.get("cliff_relocations"):
            self._append(f"Moved {event['cliff_relocations']:,} grass placements onto cliffs.")
        elif kind == "missing-grass-model":
            self._append(_missing_model_text(event))
        elif kind == "phase-times":
            for line in _phase_lines(event):
                self._append(line)
            tip = _write_tip(event, os.name == "nt")
            if tip:
                self._append(tip)
        elif kind == "complete":
            self._complete = event

    def _process_error(self, error) -> None:
        if error == QProcess.ProcessError.FailedToStart:
            self._append("The compiler could not be started.")
            self._finished(-1, QProcess.ExitStatus.CrashExit)

    def _finished(self, exit_code: int, exit_status) -> None:
        if self._process is None:
            return
        self._read_output()
        self._process = None
        elapsed = time.monotonic() - self._started
        cancelled = getattr(self, "_cancelled", False)
        self._cancelled = False
        complete = self._complete or {}
        ok = (not cancelled and exit_status == QProcess.ExitStatus.NormalExit and exit_code == 0
              and not self._errors and complete.get("files_failed", 1) == 0)
        if not ok:
            self._cleanup_failed()
            self._set_running(False)
            self._stage.setText("Cancelled." if cancelled else "Failed.")
            self._progress.setValue(0)
            if not cancelled:
                QMessageBox.warning(self, PLUGIN_NAME, "The compile failed:\n" + (
                    "\n".join(self._errors) or f"exit code {exit_code}") +
                    "\n\nNothing was changed in the output mod.")
            return
        pack = self._decide_pack(complete.get("files_published", 0))
        try:
            self._install(pack)
        except OSError as error:
            self._cleanup_failed()
            self._set_running(False)
            self._stage.setText("Failed.")
            QMessageBox.warning(self, PLUGIN_NAME, f"Could not install the result: {error}")
            return
        files = complete.get("files_published", 0)
        self._progress.setValue(100)
        packed = getattr(self, "_packed", None)
        where = f", packed into {', '.join(packed.archives)}" if packed else ""
        self._stage.setText(f"Done: {files:,} grass cache files in {elapsed:.1f} s{where}.")
        self._append(self._stage.text())
        self._set_running(False)

    def _cleanup_failed(self) -> None:
        shutil.rmtree(getattr(self, "_build_folder", ""), ignore_errors=True)
        if self._mod_created:
            # MO2 may not have indexed a mod made moments ago, so remove the
            # one createMod returned, or its folder.
            mod = self._organizer.modList().getMod(self._target_name) or self._created_mod
            removed = False
            try:
                removed = bool(self._organizer.removeMod(mod))
            except Exception:
                removed = False
            if not removed:
                shutil.rmtree(self._target_folder, ignore_errors=True)
                self._organizer.refresh()
            self._mod_created = False
    def _decide_pack(self, files: int) -> bool:
        """Whether to pack the result into a BSA: the setting, or ask."""
        choice = self._after_build.currentData()
        # NGIO 2.3 reads archived caches only with Only-load-from-cache on;
        # otherwise it decides from the loose files and builds grass in game.
        ngio = inputs.read_ngio_settings(self._organizer)
        cache_only = ngio.flag("GrassConfig", "Only-load-from-cache")
        if choice == "loose" or (choice == "bsa" and cache_only):
            return choice == "bsa"
        box = QMessageBox(self)
        box.setWindowTitle(PLUGIN_NAME)
        box.setIcon(QMessageBox.Icon.Question)
        box.setText(f"Pack the {files:,} grass cache files into a BSA with an empty ESL plugin?")
        info = ("One archive instead of thousands of loose files. The game loads it through a light "
                "plugin of the same name, which does not count toward the plugin limit.")
        if not cache_only:
            info += ("\n\nNot recommended with your settings: NGIO's Only-load-from-cache is off "
                     "in GrassControl.ini. Then NGIO only uses loose cache files and builds the "
                     "grass of packed cells while you play instead. Keep the files loose, or set "
                     "Only-load-from-cache = true.")
        box.setInformativeText(info)
        box.setStandardButtons(QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No)
        box.setDefaultButton(QMessageBox.StandardButton.Yes if cache_only
                             else QMessageBox.StandardButton.No)
        remember = QCheckBox("Remember my choice")
        box.setCheckBox(remember)
        pack = box.exec() == QMessageBox.StandardButton.Yes
        if remember.isChecked():
            self._after_build.setCurrentIndex(self._after_build.findData("bsa" if pack else "loose"))
            self._save_settings()
        return pack

    def _install(self, pack: bool = False) -> None:
        """Swaps the new Grass folder in, packs it if asked, then enables the mod."""
        new_grass = os.path.join(self._build_folder, "Grass")
        if not os.path.isdir(new_grass):
            os.makedirs(new_grass)
        for entry in os.listdir(self._target_folder):
            if entry.lower() == "grass":
                shutil.rmtree(os.path.join(self._target_folder, entry))
        # An archive from an earlier build would mix old cells into this one.
        removed = bsa_pack.remove_previous_outputs(self._target_folder)
        if removed:
            self._append("Removed the previous build's " + ", ".join(removed) + ".")
        os.replace(new_grass, os.path.join(self._target_folder, "Grass"))
        shutil.rmtree(self._build_folder, ignore_errors=True)

        self._packed = None
        self._enabled_output = set()
        if pack:
            self._stage.setText("Packing into a BSA…")
            QApplication.processEvents()
            try:
                self._packed = bsa_pack.pack_grass(self._target_folder, self._target_name)
                result = self._packed
                self._append(
                    f"Packed {result.files:,} files ({result.loose_bytes / 2**20:,.0f} MB) into "
                    f"{', '.join(result.archives)} ({result.archive_bytes / 2**20:,.0f} MB) with "
                    f"the light plugin{'s' if len(result.plugins) > 1 else ''} "
                    f"{', '.join(result.plugins)}.")
            except (bsa_pack.PackError, OSError) as error:
                self._append(f"Packing failed: {error}. The loose files are installed instead.")

        mod_list = self._organizer.modList()
        mod = mod_list.getMod(self._target_name)
        if mod is not None:
            self._organizer.modDataChanged(mod)
        if not self._disable_others.isHidden() and self._disable_others.isChecked():
            for owner in self._owners:
                if owner != "Overwrite":
                    mod_list.setActive(owner, False)
                    self._append(f"Disabled “{owner}”.")
        if not self._enable.isChecked() and self._packed:
            self._append("Enable " + ", ".join(self._packed.plugins) +
                         " in the plugin list to load the archive.")
        self._organizer.refresh()
        if self._enable.isChecked():
            self._enable_output(self._target_name,
                                list(self._packed.plugins) if self._packed else [])

    def _enable_output(self, name: str, plugins: list[str], tries: int = 60) -> None:
        """Enables the output mod at top priority, then its plugins.

        A mod made by createMod is not in MO2's (and Fluorine's) mod index
        until a refresh has run, and a new plugin is listed only some time
        after that; onNextRefresh can fire before either. So this retries
        every 250 ms, for up to 15 s."""
        mod_list = self._organizer.modList()
        mod_ready = mod_list.getMod(name) is not None
        if mod_ready:
            if not mod_list.state(name) & mobase.ModState.ACTIVE:
                mod_list.setActive(name, True)
            mod_ready = bool(mod_list.state(name) & mobase.ModState.ACTIVE)
        if mod_ready and name not in self._enabled_output:
            top = max((mod_list.priority(n) for n in mod_list.allModsByProfilePriority()), default=0)
            if mod_list.priority(name) < top:
                mod_list.setPriority(name, top)
            self._enabled_output.add(name)
            self._append(f"Enabled “{name}” at top priority.")
        waiting = []
        if mod_ready:
            plugin_list = self._organizer.pluginList()
            for plugin in plugins:
                try:
                    listed = plugin_list.state(plugin) != mobase.PluginState.MISSING
                except Exception:
                    listed = False
                if not listed:
                    waiting.append(plugin)
                    continue
                plugin_list.setState(plugin, mobase.PluginState.ACTIVE)
                self._append(f"Enabled the plugin “{plugin}”.")
        if mod_ready and not waiting:
            return
        if tries <= 0:
            if not mod_ready:
                self._append(f"Could not enable “{name}”: MO2 has not listed it yet. "
                             "Enable it in the mod list.")
            left = waiting if mod_ready else plugins
            if left:
                self._append("Could not enable " + ", ".join(left) + ": MO2 has not listed it. "
                             "Tick it in the plugin list to load the archive.")
            return
        # Owned by the window, so it stops if the window closes.
        timer = QTimer(self)
        timer.setSingleShot(True)
        timer.timeout.connect(lambda: (timer.deleteLater(),
                                       self._enable_output(name, waiting if mod_ready else plugins,
                                                           tries - 1)))
        timer.start(250)

    def reject(self) -> None:
        if self._process is not None:
            return
        super().reject()
