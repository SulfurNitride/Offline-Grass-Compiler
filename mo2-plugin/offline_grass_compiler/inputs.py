"""Compiler inputs from MO2's view of the load order, and NGIO's settings.

Everything is read through MO2 (plugin list, mod list, virtual file
resolution, profile INIs), so it follows the active profile on Windows and
on Linux builds of MO2. Nothing here writes files.

Argument order matches scripts/mo2-compile-args.py:
  asset sources  loose folders that hold meshes/ (overwrite, then enabled mods
                 from highest priority, then the game's Data), then each
                 plugin's "<name>.bsa" and "<name> - Textures.bsa" in reverse
                 load order, then the INI resource archive lists, reversed;
  settings       the profile's Skyrim.ini, SkyrimPrefs.ini, SkyrimCustom.ini,
                 then "<plugin>.ini" files in load order;
  plugins        the active plugins in load order (last, as the compiler
                 requires).
"""
from __future__ import annotations

import configparser
import os
from dataclasses import dataclass, field

import mobase

SETTINGS_INIS = ("Skyrim.ini", "SkyrimPrefs.ini", "SkyrimCustom.ini")


@dataclass
class CompileInputs:
    arguments: list[str] = field(default_factory=list)
    plugins: int = 0
    asset_sources: int = 0
    settings_files: int = 0
    # Fatal: the compile cannot run.
    errors: list[str] = field(default_factory=list)


def _has_child_dir(folder: str, name: str) -> bool:
    try:
        with os.scandir(folder) as entries:
            return any(e.is_dir() and e.name.lower() == name for e in entries)
    except OSError:
        return False


def _archive_lists(ini_paths: list[str]) -> list[str]:
    """sResourceArchiveList then sResourceArchiveList2; a later INI wins."""
    merged: dict[str, list[str]] = {}
    for path in ini_paths:
        parser = configparser.RawConfigParser(strict=False, interpolation=None)
        parser.optionxform = str.lower
        try:
            with open(path, encoding="utf-8-sig", errors="replace") as handle:
                parser.read_string(handle.read())
        except (OSError, configparser.Error):
            continue
        for section in parser.sections():
            if section.lower() != "archive":
                continue
            for key in ("sresourcearchivelist", "sresourcearchivelist2"):
                if parser.has_option(section, key):
                    merged[key] = [n.strip() for n in parser.get(section, key).split(",") if n.strip()]
    return merged.get("sresourcearchivelist", []) + merged.get("sresourcearchivelist2", [])


def active_plugins(organizer: mobase.IOrganizer) -> list[str]:
    plugin_list = organizer.pluginList()
    names = [n for n in plugin_list.pluginNames()
             if plugin_list.state(n) == mobase.PluginState.ACTIVE]
    names.sort(key=plugin_list.loadOrder)
    return names


def active_mods_highest_first(organizer: mobase.IOrganizer, skip: str = "") -> list[str]:
    mod_list = organizer.modList()
    result = []
    for name in reversed(list(mod_list.allModsByProfilePriority())):
        if name.lower() == skip.lower():
            continue
        if not (mod_list.state(name) & mobase.ModState.ACTIVE):
            continue
        mod = mod_list.getMod(name)
        if mod is None or mod.isSeparator() or mod.isForeign() or mod.isBackup():
            continue
        result.append(name)
    return result


def gather_inputs(organizer: mobase.IOrganizer, output_mod: str) -> CompileInputs:
    out = CompileInputs()
    order = active_plugins(organizer)
    plugin_paths = []
    for name in order:
        path = organizer.resolvePath(name)
        if not path:
            out.errors.append(f"Active plugin not found: {name}")
        else:
            plugin_paths.append(path)
    if not plugin_paths:
        out.errors.append("No active plugins.")

    mod_list = organizer.modList()
    roots = [organizer.overwritePath()]
    roots += [mod_list.getMod(n).absolutePath() for n in active_mods_highest_first(organizer, output_mod)]
    roots.append(organizer.managedGame().dataDirectory().absolutePath())
    args: list[str] = []
    for root in roots:
        if root and _has_child_dir(root, "meshes"):
            args += ["--asset-source", f"loose={os.path.normpath(root)}"]

    listed: set[str] = set()

    def add_archive(name: str) -> None:
        if name.lower() in listed:
            return
        path = organizer.resolvePath(name)
        if path:
            listed.add(name.lower())
            args.extend(["--asset-source", f"bsa={path}"])

    for name in reversed(order):
        base = name.rsplit(".", 1)[0]
        add_archive(f"{base}.bsa")
        add_archive(f"{base} - Textures.bsa")

    profile = organizer.profile()
    profile_inis = [p for p in (profile.absoluteIniFilePath(n) for n in SETTINGS_INIS)
                    if p and os.path.isfile(p)]
    for archive in reversed(_archive_lists(profile_inis)):
        add_archive(archive)
    for path in profile_inis:
        args += ["--settings-ini", path]
    for name in order:
        path = organizer.resolvePath(name.rsplit(".", 1)[0] + ".ini")
        if path:
            args += ["--settings-ini", path]

    out.arguments = args + plugin_paths
    out.plugins = len(plugin_paths)
    out.asset_sources = args.count("--asset-source")
    out.settings_files = args.count("--settings-ini")
    if out.asset_sources == 0:
        out.errors.append("No asset sources (no meshes folders or archives found).")
    return out


def grass_cache_owners(organizer: mobase.IOrganizer, skip: str) -> list[str]:
    """Active mods (and Overwrite) that already supply Grass/*.cgid files."""
    def has_cgid(root: str) -> bool:
        try:
            with os.scandir(root) as entries:
                grass = [e.path for e in entries if e.is_dir() and e.name.lower() == "grass"]
            for folder in grass:
                with os.scandir(folder) as files:
                    if any(f.name.lower().endswith(".cgid") for f in files):
                        return True
        except OSError:
            pass
        return False

    owners = [n for n in active_mods_highest_first(organizer, skip)
              if has_cgid(organizer.modList().getMod(n).absolutePath())]
    if has_cgid(organizer.overwritePath()):
        owners.append("Overwrite")
    return owners


# NGIO-NG's defaults, 0173e22 include/GrassControl/Config.h.
NGIO_DEFAULTS = {
    ("GrassConfig", "Use-grass-cache"): "false",
    ("GrassConfig", "Extend-grass-count"): "true",
    ("GrassConfig", "Only-load-from-cache"): "false",
    ("GrassConfig", "Ensure-max-grass-types-setting"): "-1",
    ("GrassConfig", "Overwrite-min-grass-size"): "-1",
    ("GrassConfig", "Super-dense-grass"): "false",
    ("GrassConfig", "Global-grass-scale"): "1",
    ("RayCastConfig", "Ray-cast-enabled"): "true",
    ("RayCastConfig", "Ray-cast-height"): "150",
    ("RayCastConfig", "Ray-cast-depth"): "5",
    ("RayCastConfig", "Ray-cast-collision-layers"): "1 2 13 20 31",
    ("RayCastConfig", "Ray-cast-ignore-forms"): "",
    ("RayCastConfig", "Ray-cast-texture-forms"): "",
    ("RayCastConfig", "Ray-cast-ignore-grass-forms"): "",
    ("RayCastConfig", "Ray-cast-mode"): "1",
    ("RayCastConfig", "Ray-cast-width"): "0",
    ("RayCastConfig", "Ray-cast-width-multiplier"): "0.3",
    ("RayCastConfig", "Grass-cliffs-enabled"): "true",
}


@dataclass
class NgioSettings:
    installed: bool = False
    ini_path: str = ""
    values: dict = field(default_factory=dict)

    def raw(self, section: str, key: str) -> str:
        return self.values.get((section.lower(), key.lower()), NGIO_DEFAULTS[(section, key)])

    def flag(self, section: str, key: str) -> bool:
        return self.raw(section, key).strip().lower() in ("true", "1", "yes", "on")

    def number(self, section: str, key: str) -> float:
        try:
            return float(self.raw(section, key).strip())
        except ValueError:
            return float(NGIO_DEFAULTS[(section, key)])

    @property
    def extend_grass_count(self) -> bool:
        return self.flag("GrassConfig", "Extend-grass-count")


def read_ngio_settings(organizer: mobase.IOrganizer) -> NgioSettings:
    settings = NgioSettings()
    settings.installed = any(organizer.resolvePath(f"SKSE/Plugins/{dll}")
                             for dll in ("NGIO-NG.dll", "GrassControl.dll"))
    settings.ini_path = organizer.resolvePath("SKSE/Plugins/GrassControl.ini") or ""
    if settings.ini_path:
        parser = configparser.RawConfigParser(strict=False, interpolation=None,
                                              inline_comment_prefixes=(";",))
        parser.optionxform = str.lower
        try:
            with open(settings.ini_path, encoding="utf-8-sig", errors="replace") as handle:
                parser.read_string(handle.read())
            for section in parser.sections():
                for key, value in parser.items(section):
                    settings.values[(section.lower(), key)] = value.strip().strip('"')
        except (OSError, configparser.Error):
            pass
    return settings


def ngio_notes(settings: NgioSettings, match_ngio: bool) -> list[str]:
    """Warnings about NGIO settings the output does not follow."""
    notes = []
    if not settings.installed:
        notes.append("No Grass In Objects (NGIO) was not found. The game only loads "
                     "grass caches with NGIO and its Use-grass-cache setting.")
        return notes
    if not settings.flag("GrassConfig", "Use-grass-cache"):
        notes.append("NGIO's Use-grass-cache is off, so the game will ignore these files. "
                     "Set Use-grass-cache = True in GrassControl.ini.")
    if settings.flag("GrassConfig", "Super-dense-grass"):
        notes.append("NGIO's Super-dense-grass is on; the compiler does not model it.")
    if settings.number("GrassConfig", "Ensure-max-grass-types-setting") > 0:
        notes.append("NGIO's Ensure-max-grass-types-setting is set; the compiler uses the "
                     "INI's iMaxGrassTypesPerTexure instead.")
    if settings.number("GrassConfig", "Overwrite-min-grass-size") >= 0:
        notes.append("NGIO's Overwrite-min-grass-size is set; the compiler uses the INI's "
                     "iMinGrassSize instead.")
    if match_ngio:
        if not settings.flag("RayCastConfig", "Ray-cast-enabled"):
            notes.append("NGIO's ray cast is off in your setup, so NGIO itself would not keep "
                         "grass out of objects. Match Vanilla matches that.")
        if settings.flag("RayCastConfig", "Grass-cliffs-enabled"):
            notes.append("Grass cliffs are not modelled yet: cliffs get no extra grass.")
        changed = [key for (section, key), default in NGIO_DEFAULTS.items()
                   if section == "RayCastConfig"
                   and key not in ("Ray-cast-enabled", "Grass-cliffs-enabled")
                   and settings.raw(section, key).strip() != default
                   and not _same_number(settings.raw(section, key), default)]
        if changed:
            notes.append("These NGIO ray-cast settings differ from NGIO's defaults and are not "
                         "applied (NGIO's defaults are used): " + ", ".join(changed) + ".")
    return notes


def _same_number(a: str, b: str) -> bool:
    try:
        return float(a) == float(b)
    except ValueError:
        return False
