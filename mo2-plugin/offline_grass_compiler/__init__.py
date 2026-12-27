"""Offline Grass Compiler for Mod Organizer 2.

Tools > Offline Grass Compiler: builds the grass caches of the active profile,
writes them into a mod and enables it. One tool per game; Mod Organizer shows
the one for the game it manages.
"""
from __future__ import annotations

import os

import mobase
from PyQt6.QtGui import QIcon
from PyQt6.QtWidgets import QWidget

from .dialog import PLUGIN_NAME, CompilerDialog
from .fallout4 import Fallout4Dialog
from .new_vegas import NewVegasDialog
from .oblivion import OblivionDialog
from .runner import default_compiler_path


class OfflineGrassCompilerTool(mobase.IPluginTool):
    def __init__(self):
        super().__init__()
        self._organizer: mobase.IOrganizer | None = None
        self._parent: QWidget | None = None

    def init(self, organizer: mobase.IOrganizer) -> bool:
        self._organizer = organizer
        return True

    def name(self) -> str:
        return PLUGIN_NAME

    def localizedName(self) -> str:
        return PLUGIN_NAME

    def author(self) -> str:
        return "SulfurNitride"

    def description(self) -> str:
        return ("Builds grass caches for the active profile without launching the game "
                "(Match Vanilla or Match NGIO) and installs them as a mod.")

    def version(self) -> mobase.VersionInfo:
        return mobase.VersionInfo(1, 2, 5, 0, mobase.ReleaseType.BETA)

    def requirements(self):
        return [mobase.PluginRequirementFactory.gameDependency("Skyrim Special Edition")]

    def settings(self) -> list[mobase.PluginSetting]:
        return [
            mobase.PluginSetting("mode", "vanilla or ngio", "vanilla"),
            mobase.PluginSetting("extend_grass_count", "auto, on or off", "auto"),
            mobase.PluginSetting("skip_worldspaces", "Worldspaces not to build, a JSON list "
                                 "(empty: as NGIO's settings say)", ""),
            mobase.PluginSetting("enable_mod", "Enable the output mod when finished", True),
            mobase.PluginSetting("output_mod", "Output mod name", "Offline Grass Cache"),
            mobase.PluginSetting("compiler_path", "offline_compile_plan path (empty: bundled)", ""),
        ]

    def displayName(self) -> str:
        return PLUGIN_NAME

    def tooltip(self) -> str:
        return "Build grass caches for this profile and install them as a mod"

    def icon(self) -> QIcon:
        return QIcon()

    def setParentWidget(self, widget: QWidget) -> None:
        self._parent = widget

    def display(self) -> None:
        CompilerDialog(self._organizer, self._parent).exec()


class NewVegasGrassTool(OfflineGrassCompilerTool):
    """The same tool for Fallout: New Vegas."""

    def name(self) -> str:
        return NewVegasDialog.PLUGIN

    def description(self) -> str:
        return ("Builds the grass of New Vegas without launching the game: kept out of objects, "
                "denser, and shown in the distance; optionally distant land, objects and trees. "
                "Installs it as a mod.")

    def version(self) -> mobase.VersionInfo:
        return mobase.VersionInfo(1, 1, 0, 0, mobase.ReleaseType.BETA)

    def requirements(self):
        # Mod Organizer has Tale of Two Wastelands as a game of its own.
        return [mobase.PluginRequirementFactory.gameDependency(["New Vegas", "TTW"])]

    def settings(self) -> list[mobase.PluginSetting]:
        return [
            mobase.PluginSetting("density", "Grass density, 1 = as the game", 4),
            mobase.PluginSetting("check_objects", "Keep grass out of objects", True),
            mobase.PluginSetting("distant_cells", "Distant grass, in cells (2 or less: off)", 12),
            mobase.PluginSetting("fewer_far_plants", "Fewer plants far away", True),
            mobase.PluginSetting("distant_land", "Build the distant view; the window sets all three parts", False),
            mobase.PluginSetting("distant_detail", "Quality of the distant view: high, medium or low", "medium"),
            mobase.PluginSetting("distant_objects", "Part of the distant view", False),
            mobase.PluginSetting("distant_trees", "Part of the distant view", False),
            mobase.PluginSetting("enable_mod", "Enable the output mod when finished", True),
            mobase.PluginSetting("output_mod", "Output mod name", "Ain't That a Blade in the Grass"),
            mobase.PluginSetting("compiler_path", "fnv_grass_compiler path (empty: bundled)", ""),
        ]

    def display(self) -> None:
        NewVegasDialog(self._organizer, self._parent).exec()


class OblivionGrassTool(OfflineGrassCompilerTool):
    """The same tool for Oblivion."""

    def name(self) -> str:
        return OblivionDialog.PLUGIN

    def description(self) -> str:
        return ("Builds the grass of Oblivion without launching the game: kept out of objects, "
                "denser, and shown in the distance; optionally distant land, objects and trees. "
                "Installs it as a mod.")

    def version(self) -> mobase.VersionInfo:
        return mobase.VersionInfo(1, 0, 3, 0, mobase.ReleaseType.BETA)

    def requirements(self):
        return [mobase.PluginRequirementFactory.gameDependency("Oblivion")]

    def settings(self) -> list[mobase.PluginSetting]:
        game = OblivionDialog.GAME
        return [
            mobase.PluginSetting("density", "Grass density, 1 = as the game", game.density),
            mobase.PluginSetting("check_objects", "Keep grass out of objects", True),
            mobase.PluginSetting("distant_cells", "Distant grass, in cells (1: off)", 12),
            mobase.PluginSetting("thin_with_distance", "Fewer plants far away", False),
            mobase.PluginSetting("distant_land", "Make the distant land (work in progress)", False),
            mobase.PluginSetting("distant_objects", "Make distant rocks and buildings (work in progress)", False),
            mobase.PluginSetting("distant_trees", "Make distant trees (work in progress)", False),
            mobase.PluginSetting("enable_mod", "Enable the output mod when finished", True),
            mobase.PluginSetting("output_mod", "Output mod name", game.mod_name),
            mobase.PluginSetting("compiler_path", "oblivion_grass_compiler path (empty: bundled)", ""),
        ]

    def display(self) -> None:
        OblivionDialog(self._organizer, self._parent).exec()


class Fallout4Tool(OfflineGrassCompilerTool):
    """The distant view of Fallout 4."""

    def name(self) -> str:
        return Fallout4Dialog.PLUGIN

    def description(self) -> str:
        return ("Builds the distant view of Fallout 4 without launching the game: land, objects and "
                "trees far away, made from the mods of the profile. Installs it as a mod.")

    def version(self) -> mobase.VersionInfo:
        return mobase.VersionInfo(0, 1, 0, 0, mobase.ReleaseType.BETA)

    def requirements(self):
        return [mobase.PluginRequirementFactory.gameDependency("Fallout 4")]

    def settings(self) -> list[mobase.PluginSetting]:
        return [
            mobase.PluginSetting("distant_detail", "Quality of the distant view: high, medium or low", "medium"),
            mobase.PluginSetting("enable_mod", "Enable the output mod when finished", True),
            mobase.PluginSetting("output_mod", "Output mod name", Fallout4Dialog.GAME.mod_name),
            mobase.PluginSetting("compiler_path", "fo4_grass_compiler path (empty: bundled)", ""),
        ]

    def tooltip(self) -> str:
        return "Build the distant view for this profile and install it as a mod"

    def display(self) -> None:
        Fallout4Dialog(self._organizer, self._parent).exec()


def createPlugins() -> list[mobase.IPlugin]:
    """The tools whose compiler is here: each game has its own package, and
    several can share this folder. All of them if there is no compiler."""
    tools = {default_compiler_path(): OfflineGrassCompilerTool,
             default_compiler_path(NewVegasDialog.GAME.program): NewVegasGrassTool,
             default_compiler_path(OblivionDialog.GAME.program): OblivionGrassTool,
             default_compiler_path(Fallout4Dialog.GAME.program): Fallout4Tool}
    found = [tool for path, tool in tools.items() if os.path.isfile(path)]
    return [tool() for tool in found or tools.values()]
