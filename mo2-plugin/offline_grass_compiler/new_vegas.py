"""The window for Fallout: New Vegas."""
from __future__ import annotations

import os

from .cache_window import CacheDialog, CacheGame

NEW_VEGAS = CacheGame(
    program="fnv_grass_compiler",
    cache_extension=".fnvgrass",
    files=os.path.join(os.path.dirname(os.path.abspath(__file__)), "new_vegas_files"),
    dll="GrassCacheFNV.dll",
    plugin_folder=("NVSE", "Plugins"),
    extender="xNVSE",
    extender_file="nvse_loader.exe",
    inis=("Fallout.ini", "FalloutCustom.ini"),
    grass_settings=(
        ("--texture-threshold", "fTexturePctThreshold", 0.0),
        ("--grasses-per-texture", "iMaxGrassTypesPerTexure", 2),  # the game's spelling
        ("--min-grass-size", "iMinGrassSize", 80),
    ),
    archives=("fallout - ", "update.bsa"),
    asset_folders=("meshes", "textures", "lodsettings"),
    density=4,
    reach=2,
    mod_name="Ain't That a Blade in the Grass",
    distant_files=("meshes/landscape/lod/*/blocks", ".nif"),
    fixes=("LOD Fixes and Improvements - NVSE", "nvse/plugins/lod fixes.dll"),
    tree_settings="TerrainManager",
    tree_inis=("Fallout.ini", "FalloutPrefs.ini", "FalloutCustom.ini"),
    details=("medium", "high", "low"),
    offers_thinning=True,
    thinning="fewer_far_plants",  # another name than in 1.1.0, where it was off at first
    thins=True,
    distance_archive="Distance",
)


class NewVegasDialog(CacheDialog):
    PLUGIN = "Offline Grass Compiler (New Vegas)"
    GAME = NEW_VEGAS
