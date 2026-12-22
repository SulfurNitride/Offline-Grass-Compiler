"""Offline Grass Compiler for Mod Organizer 2.

Tools > Offline Grass Compiler: builds Skyrim SE grass caches for the active
profile with offline_compile_plan, writes them into a mod and enables it.
"""
from __future__ import annotations

import mobase
from PyQt6.QtGui import QIcon
from PyQt6.QtWidgets import QWidget

from .dialog import PLUGIN_NAME, CompilerDialog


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
        return mobase.VersionInfo(1, 2, 3, 0, mobase.ReleaseType.BETA)

    def requirements(self):
        return [mobase.PluginRequirementFactory.gameDependency("Skyrim Special Edition")]

    def settings(self) -> list[mobase.PluginSetting]:
        return [
            mobase.PluginSetting("mode", "vanilla or ngio", "vanilla"),
            mobase.PluginSetting("extend_grass_count", "auto, on or off", "auto"),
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


def createPlugin() -> mobase.IPlugin:
    return OfflineGrassCompilerTool()
