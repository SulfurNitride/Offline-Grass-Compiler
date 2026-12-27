"""The window for the games without grass files of their own, New Vegas and
Oblivion: builds the grass caches and installs them with the game plugin that
shows them. new_vegas.py and oblivion.py say how the games differ."""
from __future__ import annotations

import os
import re
import shutil
from dataclasses import dataclass

import mobase
from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import (
    QCheckBox, QComboBox, QFormLayout, QGroupBox, QHBoxLayout, QLabel, QLineEdit, QMessageBox,
    QPushButton, QSpinBox, QWidget,
)

from . import inputs, log_text
from .runner import CacheRunner, RunResult, default_compiler_path
from .window import BuildWindow

# What the compiler makes for the distance, all below Data. A build replaces them.
DISTANT_FOLDERS = ("DistantLOD", "Meshes", "Textures")


@dataclass(frozen=True)
class CacheGame:
    """What the window has to know about a game."""
    program: str                   # the compiler
    cache_extension: str
    files: str                     # the folder with the game plugin and its ini, beside this file
    dll: str
    plugin_folder: tuple[str, ...]  # of the script extender, below Data
    extender: str                  # its name, for people
    extender_file: str
    inis: tuple[str, ...]          # with [Grass], a later one wins
    # Compiler option, INI key of [Grass], and the game's own value.
    grass_settings: tuple[tuple[str, str, float | int], ...]
    archives: tuple[str, ...]      # how the names of the game's own archives start
    asset_folders: tuple[str, ...]  # a mod with one of these is read
    density: int                   # recommended
    reach: int                     # the game's own, in cells
    mod_name: str
    distant_files: tuple[str, str]  # the folder and end of the files that list distant objects
    # What the distant view needs: for objects (or for all of it), an active plugin or a file in a mod.
    patch: str = ""
    fixes: tuple[str, str] = ("", "")  # name, path below Data
    tree_settings: str = ""        # the INI section with the game's switches for distant trees
    tree_inis: tuple[str, ...] = ()
    trees_as_objects: bool = False  # the game plugin can show them as far as objects
    offers_thinning: bool = False  # a choice in the window
    thinning: str = "thin_with_distance"  # its setting
    thins: bool = False  # at first
    distance_archive: str = ""     # the game plugin opens archives of this name beside the grass
    archive: str = ".bsa"
    details: tuple[str, ...] = ()  # one switch and these qualities, the usual one first; else a switch for each part

    @property
    def ini(self) -> str:
        return self.dll.removesuffix(".dll") + ".ini"


def gather_inputs(game, organizer: mobase.IOrganizer, output_mod: str) -> inputs.CompileInputs:
    """The same list as scripts/mo2_inputs.py, but from Mod Organizer's own
    view of the profile: plugins in load order, then loose folders and
    archives, the winning one first. `game` has `archive`, `archives` and
    `asset_folders`, as CacheGame."""
    out = inputs.CompileInputs()
    roots = [r for r in inputs.data_roots(organizer, output_mod) if r and os.path.isdir(r)]
    files: dict[str, str] = {}  # lower-case name -> the file that wins
    for root in roots:
        for name in sorted(os.listdir(root)):
            if name.lower().endswith((".esm", ".esp", ".esl", game.archive)):
                files.setdefault(name.lower(), os.path.join(root, name))
    order = inputs.active_plugins(organizer)
    out.errors += [f"Active plugin not found: {n}" for n in order if n.lower() not in files]
    if not order:
        out.errors.append("No active plugins.")

    args = [files[n.lower()] for n in order if n.lower() in files]
    for root in roots:
        if any(inputs._has_child_dir(root, name) for name in game.asset_folders):
            args += ["--loose", os.path.normpath(root)]
    archives = {name: path for name, path in sorted(files.items()) if name.endswith(game.archive)}
    # A plugin's archives start with its name, and a later plugin wins. The
    # game's own come last. Fallout 4 wants " - " after the name.
    end = " - " if game.archive == ".ba2" else ""
    wanted = [path for plugin in reversed(order) for name, path in archives.items()
              if name.startswith(plugin.rsplit(".", 1)[0].lower() + end)]
    wanted += [path for name, path in archives.items()
               if name.startswith(game.archives)]
    for path in dict.fromkeys(wanted):
        # Mod Organizer's stand-in, with one nameless file.
        if not path.lower().endswith(" - invalidation.bsa"):
            args += ["--" + game.archive[1:], path]

    out.arguments = args
    out.plugins = len(order)
    out.asset_sources = args.count("--loose") + args.count("--" + game.archive[1:])
    if out.asset_sources == 0:
        out.errors.append("No meshes folders or archives found.")
    return out


def ini_values(names: tuple[str, ...], organizer: mobase.IOrganizer) -> dict:
    """The profile's settings, by section and key in lower case."""
    values: dict = {}
    for name in names:
        path = organizer.profile().absoluteIniFilePath(name)
        if path and os.path.isfile(path):
            with open(path, "rb") as handle:
                values.update(inputs.read_simpleini(handle.read().decode("utf-8-sig", "replace")))
    return values


def grass_arguments(game: CacheGame, organizer: mobase.IOrganizer) -> list[str]:
    """The profile's [Grass] settings that decide where grass grows."""
    values = ini_values(game.inis, organizer)
    arguments = []
    for option, key, default in game.grass_settings:
        text = values.get(("grass", key.lower()), "")
        number = inputs.simpleini_double(text) if text else default
        arguments += [option, str(type(default)(default if number is None else number))]
    return arguments


def has_file(organizer: mobase.IOrganizer, name: str) -> bool:
    """In the game's folder, or in the `root` folder of an active mod, which some
    plugins of Mod Organizer put there when the game starts."""
    game = os.path.dirname(organizer.managedGame().dataDirectory().absolutePath())
    folders = [game]
    for mod in inputs.active_mods_highest_first(organizer):
        folder = organizer.modList().getMod(mod).absolutePath()
        folders += [os.path.join(folder, "root"), os.path.join(folder, "Root")]
    return any(os.path.isfile(os.path.join(folder, name)) for folder in folders)


def distant_trees_on(game: CacheGame, organizer: mobase.IOrganizer) -> bool:
    values = ini_values(game.tree_inis, organizer)
    section = game.tree_settings.lower()
    return all((inputs.simpleini_double(values.get((section, key), "")) or 0) > 0
               for key in ("busedistanttrees", "ftreeloaddistance"))


def ini_with(text: str, section: str, key: str, value: int) -> str:
    """The plugin's ini with one value changed; everything else stays."""
    changed, count = re.subn(rf"(?mi)^([ \t]*{key}[ \t]*=)[^\r\n]*", rf"\g<1>{value}", text)
    return changed if count else f"{text.rstrip()}\n\n[{section}]\n{key}={value}\n"


class ResultWindow(BuildWindow):
    """What the windows of all games but Skyrim share. A subclass has
    _install(), _done() and the fields _boxes, NOTHING and KEPT."""

    NOTHING = "No grass was found in this load order."
    KEPT = "The grass of an earlier build was not changed."

    def _output_box_in(self, layout) -> QGroupBox:
        box = QGroupBox("Output")
        output = QFormLayout(box)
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
        layout.addWidget(box)

        self._notes = QLabel()
        self._notes.setWordWrap(True)
        self._notes.setTextFormat(Qt.TextFormat.PlainText)
        layout.addWidget(self._notes)
        return box

    def _show_notes(self, notes: list[str]) -> None:
        self._notes.setText("\n".join("⚠ " + n for n in notes))
        self._notes.setVisible(bool(notes))

    def _set_running(self, running: bool) -> None:
        for widget in (*self._boxes, self._build, self._close):
            widget.setEnabled(not running)
        self._cancel.setEnabled(running)
        self._progress.setRange(0, 0 if running else 100)  # busy while it runs

    def _on_finished(self, result: RunResult) -> None:
        self._set_running(False)
        self._progress.setValue(0)
        if result.ok and result.files == 0:
            result.ok = False
            result.errors.append(self.NOTHING)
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
                    "\n\n" + self.KEPT)
            return
        self._progress.setValue(100)
        left_out = "; some data was skipped, see the log" if result.skipped else ""
        self._stage.setText(
            f"Done: {self._done(result)} in {result.seconds:.1f} s{left_out}.")
        self._append(self._stage.text())
        if result.skipped:
            QMessageBox.warning(self, self.PLUGIN,
                                log_text.skipped_records_warning(result.skipped, built=True))

    def _swap_distant_folders(self, source: str) -> None:
        """What the compiler made for the distance, in place of an earlier build's."""
        for folder in DISTANT_FOLDERS:
            old = os.path.join(self._target_folder, folder)
            new = os.path.join(source, folder)
            shutil.rmtree(old, ignore_errors=True)
            if os.path.isdir(new):
                os.replace(new, old)

    def _finish_install(self) -> None:
        shutil.rmtree(self._build_folder, ignore_errors=True)
        self._enabled_output = set()
        mod = self._organizer.modList().getMod(self._target_name)
        if mod is not None:
            self._organizer.modDataChanged(mod)
        self._organizer.refresh()
        if self._enable.isChecked():
            self._enable_output(self._target_name, [])


class CacheDialog(ResultWindow):
    GAME: CacheGame  # a subclass sets it, and PLUGIN

    def __init__(self, organizer: mobase.IOrganizer, parent: QWidget | None = None):
        super().__init__(organizer, CacheRunner, parent)
        game = self.GAME
        layout, outer = self._add_settings_area()

        box = QGroupBox("Grass")
        form = QFormLayout(box)
        self._density = QSpinBox()
        self._density.setRange(1, 10)
        self._density.setSuffix("×")
        self._density.setToolTip("1× is as much grass as the game has. More grass costs "
                                 "frame rate, most of all at high resolutions.")
        self._distant = QSpinBox()
        self._distant.setRange(game.reach, 20)
        self._distant.setSuffix(" cells")
        self._distant.setSpecialValueText("Off")
        self._distant.setToolTip("How far away grass is shown. The game's own reach is "
                                 f"{game.reach} cell{'s' if game.reach > 1 else ''}.")
        self._objects = QCheckBox("Keep grass out of roads, rocks, buildings and other objects")
        form.addRow(f"Density ({game.density}× recommended):", self._density)
        form.addRow("Distant grass:", self._distant)
        self._thin = QCheckBox("Fewer plants far away (more FPS)")
        self._thin.setToolTip("The farther away, the fewer plants are drawn. In New Vegas those that stay "
                              "are wider, so that it hardly shows.")
        if game.offers_thinning:
            form.addRow(self._thin)
        form.addRow(self._objects)
        layout.addWidget(box)
        self._distance = self._distance_box()
        layout.addWidget(self._distance)

        output = self._output_box_in(layout)
        self._add_progress(outer)
        self._add_buttons(outer)
        self._boxes = (box, self._distance, output)

        self._density.setValue(self._number_setting("density", game.density))
        self._distant.setValue(self._number_setting("distant_cells", 12))
        self._objects.setChecked(self._flag_setting("check_objects", True))
        self._thin.setChecked(self._flag_setting(game.thinning, game.thins))
        for part, choice in self._parts().items():
            choice.setChecked(self._flag_setting("distant_" + part, False))
        self._detail.setCurrentIndex(max(0, self._detail.findData(
            str(self._setting("distant_detail", "")))))
        self._enable.setChecked(self._flag_setting("enable_mod", True))
        self._mod_name.setText(str(self._setting("output_mod", game.mod_name)))
        self._compiler.setText(str(self._setting("compiler_path", "")) or
                               default_compiler_path(self.GAME.program))
        self._refresh_notes()

    def _distance_box(self) -> QGroupBox:
        box = QGroupBox("Distant view (LOD)" if self.GAME.details else
                        "Distant view (optional, work in progress)")
        form = QFormLayout(box)
        self._detail = QComboBox()
        if self.GAME.details:
            self._land = self._rocks = self._trees = QCheckBox("Build the distant view")
            self._land.setToolTip("Land, buildings, rocks and trees far away, made from the mods "
                                  "of this profile. Replaces other LOD.")
            self._land.toggled.connect(self._refresh_notes)
            self._land.toggled.connect(self._detail.setEnabled)
            self._detail.setEnabled(False)
            for detail in self.GAME.details:
                self._detail.addItem(detail.capitalize(), detail)
            self._detail.setToolTip("Low: the smallest files and flat trees, for slower computers. "
                                    "High: closer to the real thing, but needs more memory.")
            form.addRow(self._land)
            form.addRow("Quality:", self._detail)
            return box
        self._land = QCheckBox("Land")
        self._land.setToolTip("The shape and colours of the distant land, made from the real "
                              "land. The game's own is rough and hides part of the distant "
                              "grass.")
        self._rocks = QCheckBox("Objects")
        self._rocks.setToolTip("Rocks, buildings and cities, many of which the game leaves out.")
        self._trees = QCheckBox("Trees")
        self._trees.setToolTip("Trees where they really stand, and shown as far as rocks and "
                               "buildings.")
        for choice in (self._land, self._rocks, self._trees):
            choice.toggled.connect(self._refresh_notes)
            form.addRow(choice)
        return box

    def _parts(self) -> dict[str, QCheckBox]:
        """The compiler's names for the parts of the distance."""
        return {"land": self._land, "objects": self._rocks, "trees": self._trees}

    def _chosen_parts(self) -> list[str]:
        return [part for part, choice in self._parts().items() if choice.isChecked()]

    def _number_setting(self, key: str, default: int) -> int:
        try:
            return int(self._setting(key, default))
        except (TypeError, ValueError):
            return default

    def _save_settings(self) -> None:
        game = self.GAME
        compiler = self._compiler.text().strip()
        for key, value in (
                ("density", self._density.value()), ("distant_cells", self._distant.value()),
                ("check_objects", self._objects.isChecked()), ("enable_mod", self._enable.isChecked()),
                ("output_mod", self._mod_name.text().strip()),
                *(((game.thinning, self._thin.isChecked()),) if game.offers_thinning else ()),
                *(("distant_" + part, choice.isChecked()) for part, choice in self._parts().items()),
                *((("distant_detail", self._detail.currentData()),) if game.details else ()),
                ("compiler_path", "" if compiler == default_compiler_path(self.GAME.program) else compiler)):
            self._organizer.setPluginSetting(self.PLUGIN, key, value)

    def _refresh_notes(self) -> None:
        notes = []
        game = self.GAME
        if not has_file(self._organizer, game.extender_file):
            notes.append(f"{game.extender} ({game.extender_file}) was not found in the game's "
                         f"folder. The game shows the new grass only when it runs with "
                         f"{game.extender}.")
        name = self._mod_name.text().strip()
        owners = inputs.grass_cache_owners(self._organizer, name, game.cache_extension)
        if owners:
            notes.append("These also have grass caches for this game, which can mix with the new "
                         "ones; disable or remove them: " + ", ".join(owners) + ".")
        parts = self._chosen_parts()
        if parts and game.patch and game.patch.lower() not in (
                p.lower() for p in inputs.active_plugins(self._organizer)):
            notes.append(f"The distant view needs “{game.patch}”, which is not active.")
        fixes, path = game.fixes
        if "objects" in parts and fixes and not inputs.active_file(self._organizer, path):
            notes.append(f"Distant objects need the mod “{fixes}”, which was not found. Without it "
                         "the game shows some of them wrong or not at all.")
        if "trees" in parts and game.tree_settings:
            if not distant_trees_on(game, self._organizer):
                notes.append(f"Distant trees are off in this profile's INI files: set "
                             f"bUseDistantTrees=1 and fTreeLoadDistance (40000, for example) "
                             f"in [{game.tree_settings}].")
            notes.append("Distant trees are made only for trees that a plugin marks “Has Tree "
                         "LOD”, as LOD packs do. The log says if none does.")
        if parts and "land" not in parts:
            notes.append("Without Land, some distant objects and trees float over the game's "
                         "rough distant land or sink into it.")
        owners = inputs.file_owners(self._organizer, name, *game.distant_files) if parts else []
        if owners:
            notes.append("These also have distant objects, which can mix with the new ones; "
                         "disable them: " + ", ".join(owners) + ".")
        self._show_notes(notes)

    # Build --------------------------------------------------------------
    def start(self) -> None:
        checked = self._checked_name_and_compiler()
        if checked is None:
            return
        name, compiler = checked
        game = self.GAME
        if not os.path.isfile(os.path.join(game.files, game.dll)):
            QMessageBox.warning(self, self.PLUGIN, f"{game.dll} is missing from this "
                                f"plugin's folder:\n{game.files}")
            return
        gathered = gather_inputs(game, self._organizer, name)
        if gathered.errors:
            QMessageBox.warning(self, self.PLUGIN, "\n".join(gathered.errors))
            return
        self._save_settings()
        arguments_file = self._begin_build(name, gathered.arguments)
        if arguments_file is None:
            return
        arguments = ["--out", os.path.join(self._build_folder, "Grass"),
                     "--density", str(self._density.value()), *grass_arguments(game, self._organizer)]
        if not self._objects.isChecked():
            arguments.append("--keep-in-objects")
        self._built_parts = self._chosen_parts()
        if self._built_parts:
            arguments += ["--lod-parts", ",".join(self._built_parts),
                          "--lod", os.path.join(self._build_folder, "Distance")]
            if game.distance_archive:
                arguments += ["--lod-archive", os.path.join(self._build_folder, "Grass", game.distance_archive)]
            if game.details:
                arguments += ["--lod-detail", self._detail.currentData()]
        self._log.clear()
        self._append(f"{gathered.plugins} plugins, {gathered.asset_sources} asset sources → "
                     f"mod “{name}”.")
        self._append("Options: " + " ".join(arguments[2:]))
        self._set_running(True)
        self._stage.setText("Growing grass and building the distant view…" if self._built_parts
                            else "Growing grass…")
        self._runner.start(compiler, arguments + ["--arguments", arguments_file])

    def _done(self, result: RunResult) -> str:
        return f"grass for {result.files} maps"

    def _install(self) -> None:
        """Swaps the new Grass folder in and puts the game plugin beside it."""
        game = self.GAME
        plugins = os.path.join(self._target_folder, *game.plugin_folder)
        os.makedirs(plugins, exist_ok=True)
        shutil.copyfile(os.path.join(game.files, game.dll), os.path.join(plugins, game.dll))
        # An ini from an earlier build keeps what the player changed in it.
        ini = os.path.join(plugins, game.ini)
        source = ini if os.path.isfile(ini) else os.path.join(game.files, game.ini)
        with open(source, encoding="utf-8", errors="surrogateescape", newline="") as handle:
            text = handle.read()
        with open(ini, "w", encoding="utf-8", errors="surrogateescape", newline="") as handle:
            text = ini_with(text, "DistantGrass", "Cells", self._distant.value())
            if game.offers_thinning:
                text = ini_with(text, "DistantGrass", "ThinWithDistance", int(self._thin.isChecked()))
            if game.trees_as_objects:
                text = ini_with(text, "DistantTrees", "AsFarAsObjects",
                                int("trees" in self._built_parts))
            handle.write(text)

        grass = os.path.join(self._target_folder, "Grass")
        shutil.rmtree(grass, ignore_errors=True)
        os.replace(os.path.join(self._build_folder, "Grass"), grass)
        self._swap_distant_folders(os.path.join(self._build_folder, "Distance"))
        self._finish_install()
