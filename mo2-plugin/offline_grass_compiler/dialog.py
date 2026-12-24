"""The Offline Grass Compiler window: options, progress, and installing the result."""
from __future__ import annotations

import json
import os
import shutil

import mobase
from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import (
    QApplication, QButtonGroup, QCheckBox, QComboBox, QFormLayout, QGroupBox, QHBoxLayout,
    QLabel, QLineEdit, QMessageBox, QPushButton, QRadioButton, QSizePolicy, QSpinBox, QVBoxLayout,
    QWidget,
)

from . import bsa_pack, inputs, log_text
from .runner import (
    BuildOptions, CompilerRunner, RunResult, compiler_arguments, default_compiler_path,
    worldspace_arguments,
)
from .window import BuildWindow
from .worldspaces import WorldspaceDialog

PLUGIN_NAME = "Offline Grass Compiler"

# Share of the progress bar per compiler stage (start, end), in percent.
STAGES = {
    "scan": (0, 8, "Reading plugins"),
    "plan": (8, 40, "Planning cells"),
    "place": (40, 70, "Placing grass"),
    "assemble": (70, 85, "Assembling caches"),
    "write": (85, 100, "Writing files"),
}


class CompilerDialog(BuildWindow):
    PLUGIN = PLUGIN_NAME

    def __init__(self, organizer: mobase.IOrganizer, parent: QWidget | None = None):
        super().__init__(organizer, CompilerRunner, parent)
        self._runner.compiler_event.connect(self._on_event)
        self._packed: bsa_pack.PackResult | None = None
        self._ngio = inputs.read_ngio_settings(organizer)

        layout, outer = self._add_settings_area()
        self._add_mode_box(layout)
        self._add_improved_box(layout)
        self._add_options_box(layout)
        self._add_ray_fields(layout)
        self._notes = QLabel()
        self._notes.setWordWrap(True)
        self._notes.setTextFormat(Qt.TextFormat.RichText)
        layout.addWidget(self._notes)
        self._add_progress(outer)
        self._add_buttons(outer)

        self._load_settings()
        for button in (self._vanilla, self._ngio_mode, self._improved):
            button.toggled.connect(self._refresh_notes)
            button.toggled.connect(self._update_advanced)
        self._update_advanced()
        self._refresh_notes()

    # Window -------------------------------------------------------------
    def _add_mode_box(self, layout: QVBoxLayout) -> None:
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

    def _add_improved_box(self, layout: QVBoxLayout) -> None:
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

    def _add_options_box(self, layout: QVBoxLayout) -> None:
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
        self._skipped_worldspaces: list[str] | None = None  # None: as NGIO's settings say
        self._worldspaces = QLabel()
        self._worldspaces.setWordWrap(True)
        self._choose_worldspaces = QPushButton("Choose…")
        self._choose_worldspaces.setToolTip(
            "Scans the load order and shows a toggle for each worldspace with grass. A build "
            "replaces the whole cache, so a worldspace that is off has no cache files.")
        self._choose_worldspaces.clicked.connect(self._on_choose_worldspaces)
        worldspaces_row = QHBoxLayout()
        worldspaces_row.addWidget(self._worldspaces, 1)
        worldspaces_row.addWidget(self._choose_worldspaces)
        self._enable = QCheckBox("Enable the mod and give it top priority when finished")
        self._owners = inputs.grass_cache_owners(self._organizer, self._mod_name_setting())
        self._disable_others = QCheckBox()
        self._disable_others.setToolTip("Old caches from another mod would mix with the new ones "
                                        "in cells this compile does not write.")
        options_layout.addWidget(self._extend)
        options_layout.addWidget(self._cliffs)
        options_layout.addWidget(self._skip_unreadable)
        options_layout.addLayout(worldspaces_row)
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

    def _add_ray_fields(self, layout: QVBoxLayout) -> None:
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

    # Settings -----------------------------------------------------------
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
        try:
            skipped = json.loads(str(self._setting("skip_worldspaces", "null")))
        except ValueError:
            skipped = None
        self._skipped_worldspaces = ([str(n) for n in skipped] if isinstance(skipped, list)
                                     else None)
        self._show_worldspaces()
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
        self._save_worldspaces()
        set_("enable_mod", self._enable.isChecked())
        set_("skip_unreadable_models", self._skip_unreadable.isChecked())
        set_("after_build", self._after_build.currentData())
        set_("output_mod", self._mod_name.text().strip())
        compiler = self._compiler.text().strip()
        set_("compiler_path", "" if compiler == default_compiler_path() else compiler)
        set_("ray_overrides", json.dumps(self._ray_values()) if self._advanced.isChecked() else "")

    def _save_worldspaces(self) -> None:
        skipped = self._skipped_worldspaces
        self._organizer.setPluginSetting(PLUGIN_NAME, "skip_worldspaces",
                                         "" if skipped is None else json.dumps(skipped))

    def _worldspace_lists(self) -> tuple[list[str], list[str]]:
        """The worldspaces to build: (only these, all but these)."""
        if self._skipped_worldspaces is None:
            return self._ngio.worldspaces()
        return [], self._skipped_worldspaces

    def _show_worldspaces(self) -> None:
        only, skip = self._worldspace_lists()
        names = only or skip
        shown = ", ".join(names[:3]) + (f" and {len(names) - 3} more" if len(names) > 3 else "")
        what = f"only {shown}" if only else f"all but {shown}" if skip else "all"
        source = " (NGIO's settings)" if self._skipped_worldspaces is None else ""
        self._worldspaces.setText(f"Worldspaces{source}: {what}")

    def _on_choose_worldspaces(self) -> None:
        checked = self._checked_name_and_compiler()
        if checked is None:
            return
        name, compiler = checked
        gathered = inputs.gather_inputs(self._organizer, name)
        if gathered.errors:
            QMessageBox.warning(self, PLUGIN_NAME, "\n".join(gathered.errors))
            return
        chooser = WorldspaceDialog(compiler, gathered.arguments,
                                   worldspace_arguments(*self._ngio.worldspaces()),
                                   self._skipped_worldspaces, self)
        if chooser.exec() == WorldspaceDialog.DialogCode.Accepted:
            self._skipped_worldspaces = chooser.skipped
            self._save_worldspaces()
            self._show_worldspaces()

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

    def _set_running(self, running: bool) -> None:
        for widget in (self._build, self._close, self._vanilla, self._ngio_mode, self._improved,
                       self._extend, self._cliffs, self._skip_unreadable, self._after_build,
                       self._choose_worldspaces,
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
    def start(self) -> None:
        checked = self._checked_name_and_compiler()
        if checked is None:
            return
        name, compiler = checked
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
        arguments_file = self._begin_build(name, gathered.arguments)
        if arguments_file is None:
            return
        options = self._build_options(ray_arguments)
        self._log.clear()
        self._append(f"{gathered.plugins} plugins, {gathered.asset_sources} asset sources, "
                     f"{gathered.settings_files} settings files.")
        self._append(("Improved" if options.improved else
                      "Match NGIO" if self._ngio_mode.isChecked() else "Match Vanilla") +
                     (", extended grass count" if self._extend.isChecked() else "") +
                     f" → mod “{name}”.")
        self._set_running(True)
        self._set_stage("scan")
        self._runner.start(compiler, compiler_arguments(
            options, os.path.join(self._build_folder, "Grass"), arguments_file))

    def _build_options(self, ray_arguments: list[str]) -> BuildOptions:
        improved = self._improved.isChecked()
        only, skip = self._worldspace_lists()
        # With NGIO's ray cast off, NGIO keeps grass out of nothing; Improved
        # still checks objects, at NGIO's ray-cast settings.
        object_aware = improved or (self._ngio_mode.isChecked() and
                                    self._ngio.flag("RayCastConfig", "Ray-cast-enabled"))
        return BuildOptions(
            object_aware=object_aware,
            improved=improved,
            extend_grass_count=self._extend.isChecked(),
            skip_unreadable=self._skip_unreadable.isChecked(),
            grass_cliffs=self._cliffs.isChecked(),
            ray_arguments=ray_arguments,
            only_worldspaces=only,
            skip_worldspaces=skip,
            footprint_percent=self._footprint.value(),
            trunks=self._trunks.isChecked(),
            visual=self._visual.isChecked())

    def _on_event(self, event: dict) -> None:
        if event.get("event") == "progress":
            stage = event.get("stage")
            total = event.get("total") or 0
            fraction = (event.get("completed") or 0) / total if total else 0.0
            if stage in STAGES:
                self._set_stage(stage, fraction)
                if stage == "plan" and fraction >= 1.0:
                    self._set_stage("place")
            return
        for line in log_text.event_lines(event, skip_unreadable=self._skip_unreadable.isChecked(),
                                         windows=os.name == "nt"):
            self._append(line)

    def _on_finished(self, result: RunResult) -> None:
        if not result.ok:
            self._cleanup_failed()
            self._set_running(False)
            self._stage.setText("Cancelled." if result.cancelled else "Failed.")
            self._progress.setValue(0)
            if result.skipped and not result.cancelled and not result.errors:
                QMessageBox.warning(self, PLUGIN_NAME,
                                    log_text.skipped_cells_warning(result.skipped, built=False))
            elif not result.cancelled:
                QMessageBox.warning(self, PLUGIN_NAME, "The compile failed:\n" + (
                    "\n".join(result.errors) or f"exit code {result.exit_code}") +
                    "\n\nNothing was changed in the output mod.")
            return
        pack = self._decide_pack(result.files)
        try:
            self._install(pack)
        except OSError as error:
            self._cleanup_failed()
            self._set_running(False)
            self._stage.setText("Failed.")
            QMessageBox.warning(self, PLUGIN_NAME, f"Could not install the result: {error}")
            return
        self._progress.setValue(100)
        where = f", packed into {', '.join(self._packed.archives)}" if self._packed else ""
        skipped = sum(result.skipped.values())
        left_out = f"; {skipped:,} cells skipped, see the log" if skipped else ""
        self._stage.setText(
            f"Done: {result.files:,} grass cache files in {result.seconds:.1f} s{where}{left_out}.")
        self._append(self._stage.text())
        self._set_running(False)
        if skipped:
            QMessageBox.warning(self, PLUGIN_NAME,
                                log_text.skipped_cells_warning(result.skipped, built=True))

    # Installing the result ----------------------------------------------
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
