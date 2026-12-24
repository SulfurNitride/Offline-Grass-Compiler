"""The window for Oblivion."""
from __future__ import annotations

import os

from .cache_window import CacheDialog, CacheGame

OBLIVION = CacheGame(
    program="oblivion_grass_compiler",
    cache_extension=".obgrass",
    files=os.path.join(os.path.dirname(os.path.abspath(__file__)), "oblivion_files"),
    dll="GrassCacheOB.dll",
    plugin_folder=("OBSE", "Plugins"),
    extender="xOBSE",
    extender_file="obse_loader.exe",
    inis=("Oblivion.ini",),
    grass_settings=(
        ("--texture-threshold", "fTexturePctThreshold", 0.3),
        ("--grasses-per-texture", "iMaxGrassTypesPerTexure", 2),  # the game's spelling
        ("--min-grass-size", "iMinGrassSize", 80),
    ),
    archives=("oblivion - ",),
    asset_folders=("meshes", "textures", "distantlod"),
    density=2,
    reach=1,
    mod_name="Then Pay With Your Sod",
    distant_files=("distantlod", ".lod"),
    patch="Unofficial Oblivion Patch.esp",
    trees_as_objects=True,
    offers_thinning=True,
)


class OblivionDialog(CacheDialog):
    PLUGIN = "Offline Grass Compiler (Oblivion)"
    GAME = OBLIVION
