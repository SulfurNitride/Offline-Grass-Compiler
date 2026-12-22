"""What the compiler windows of all games share: the log, progress and buttons,
and creating, cleaning up and enabling the output mod."""
from __future__ import annotations

import os
import shutil
import stat

import mobase
from PyQt6.QtCore import QSize, Qt, QTimer
from PyQt6.QtWidgets import (
    QApplication, QDialog, QFileDialog, QFrame, QHBoxLayout, QLabel, QMessageBox, QPlainTextEdit,
    QProgressBar, QPushButton, QScrollArea, QVBoxLayout, QWidget,
)

BUILD_FOLDER = ".ogc-build"
OWNER_KEY = "created_by_offline_grass_compiler"
INVALID_NAME_CHARACTERS = set('<>:"/\\|?*')


class _Log(QPlainTextEdit):
    """Asks for a small height, so the window opens compact; grows when resized."""

    def sizeHint(self) -> QSize:
        return QSize(super().sizeHint().width(), 100)


class _Settings(QScrollArea):
    """The settings: as tall as their content while the screen has room,
    scrolling on short screens instead of squeezing."""

    def sizeHint(self) -> QSize:
        content = self.widget().sizeHint()
        screen = self.screen()
        room = screen.availableGeometry().height() - 320 if screen else content.height()
        return QSize(content.width() + self.verticalScrollBar().sizeHint().width(),
                     max(200, min(content.height(), room)))


class BuildWindow(QDialog):
    """A subclass sets PLUGIN, makes the fields _mod_name and _compiler, and
    has start(), _on_finished() and _set_running()."""

    PLUGIN = ""  # the MO2 plugin's name: titles, settings and mod ownership

    def __init__(self, organizer: mobase.IOrganizer, runner_type, parent: QWidget | None = None):
        super().__init__(parent)
        self._organizer = organizer
        self._runner = runner_type(self)
        self._runner.message.connect(self._append)
        self._runner.finished.connect(self._on_finished)
        self._build_folder = ""
        self._mod_created = False
        self._enabled_output: set[str] = set()

    # Window -------------------------------------------------------------
    def _add_settings_area(self) -> tuple[QVBoxLayout, QVBoxLayout]:
        """The layouts for the settings and for what stands below them."""
        self.setWindowTitle(self.PLUGIN)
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
        return layout, outer

    def _add_progress(self, outer: QVBoxLayout) -> None:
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

    def _add_buttons(self, outer: QVBoxLayout) -> None:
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

    # Settings -----------------------------------------------------------
    def _setting(self, key: str, default):
        value = self._organizer.pluginSetting(self.PLUGIN, key)
        return default if value is None or value == "" else value

    def _flag_setting(self, key: str, default: bool) -> bool:
        value = self._setting(key, default)
        return value if isinstance(value, bool) else str(value).lower() in ("true", "1", "on")

    def _browse_compiler(self) -> None:
        path, _ = QFileDialog.getOpenFileName(self, "Locate the compiler",
                                              os.path.dirname(self._compiler.text()))
        if path:
            self._compiler.setText(path)

    def _append(self, text: str) -> None:
        self._log.appendPlainText(text)

    def _copy_log(self) -> None:
        QApplication.clipboard().setText(self._log.toPlainText())
        self._stage.setText("Log copied.")

    # Build --------------------------------------------------------------
    def _checked_name_and_compiler(self) -> tuple[str, str] | None:
        name = self._mod_name.text().strip()
        if not name or any(c in INVALID_NAME_CHARACTERS for c in name) or name.endswith((" ", ".")):
            QMessageBox.warning(self, self.PLUGIN, "Enter a valid output mod name.")
            return None
        compiler = self._compiler.text().strip()
        if not os.path.isfile(compiler):
            QMessageBox.warning(self, self.PLUGIN, f"The compiler was not found:\n{compiler}")
            return None
        if os.name != "nt" and not os.access(compiler, os.X_OK):
            try:
                os.chmod(compiler, os.stat(compiler).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
            except OSError as error:
                QMessageBox.warning(self, self.PLUGIN, f"The compiler is not executable: {error}")
                return None
        return name, compiler

    def _begin_build(self, name: str, inputs_lines: list[str]) -> str | None:
        """Makes the output mod and its build folder; the arguments file there."""
        self._mod_created = False
        folder = self._prepare_mod(name)
        if folder is None:
            return None
        self._target_name = name
        self._target_folder = folder
        self._build_folder = os.path.join(folder, BUILD_FOLDER)
        shutil.rmtree(self._build_folder, ignore_errors=True)
        os.makedirs(self._build_folder)
        arguments_file = os.path.join(self._build_folder, "inputs.txt")
        with open(arguments_file, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("".join(a + "\n" for a in inputs_lines))
        return arguments_file

    def _prepare_mod(self, name: str) -> str | None:
        """Creates the output mod, or checks an existing one is ours."""
        existing = self._organizer.modList().getMod(name)
        if existing is not None:
            if not existing.pluginSetting(self.PLUGIN, OWNER_KEY, False):
                QMessageBox.warning(self, self.PLUGIN,
                                    f"A mod called “{name}” already exists and was not made by "
                                    "this tool. Choose another output mod name.")
                return None
            return existing.absolutePath()
        mod = self._organizer.createMod(mobase.GuessedString(name))
        if mod is None:
            QMessageBox.warning(self, self.PLUGIN, f"Could not create the mod “{name}”.")
            return None
        mod.setPluginSetting(self.PLUGIN, OWNER_KEY, True)
        self._mod_created = True
        self._created_mod = mod
        return mod.absolutePath()

    def cancel(self) -> None:
        if self._runner.running:
            self._append("Cancelling…")
            self._runner.cancel()

    # The output mod -----------------------------------------------------
    def _cleanup_failed(self) -> None:
        if self._build_folder:
            shutil.rmtree(self._build_folder, ignore_errors=True)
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
        if self._runner.running:
            return
        super().reject()
