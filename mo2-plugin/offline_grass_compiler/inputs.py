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
import re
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
    ("RayCastConfig", "Ray-cast-width"): "0",
    ("RayCastConfig", "Ray-cast-width-multiplier"): "0.3",
    ("RayCastConfig", "Grass-cliffs-enabled"): "true",
}

# The ray-cast settings the compiler applies: (INI key, compiler option, kind).
RAY_SETTINGS = [
    ("Ray-cast-height", "--ngio-ray-height", "number"),
    ("Ray-cast-depth", "--ngio-ray-depth", "number"),
    ("Ray-cast-collision-layers", "--ngio-collision-layers", "text"),
    ("Ray-cast-width", "--ngio-ray-width", "number"),
    ("Ray-cast-width-multiplier", "--ngio-ray-width-multiplier", "number"),
    ("Ray-cast-ignore-forms", "--ngio-ignore-forms", "text"),
    ("Ray-cast-ignore-grass-forms", "--ngio-ignore-grass-forms", "text"),
]

_DECIMAL = re.compile(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?")


def simpleini_bool(value: str) -> bool:
    """CSimpleIniA::GetBoolValue with NGIO's default of false."""
    if value[:1] in ("t", "T", "y", "Y", "1"):
        return True
    if value[:2].lower() == "on":
        return True
    return False


def simpleini_double(value: str) -> float | None:
    """CSimpleIniA::GetDoubleValue: the whole value must be a number, else 0.

    None when the value is not a plain decimal number (strtod forms such as hex
    or inf that the compiler does not take)."""
    if not value:
        return 0.0
    if _DECIMAL.fullmatch(value):
        return float(value)
    return None if re.fullmatch(r"[+-]?(0[xX][0-9a-fA-F.]+(p[+-]?\d+)?|inf(inity)?|nan)", value, re.I) else 0.0


def simpleini_long(value: str) -> int:
    """CSimpleIniA::GetLongValue: decimal or 0x hex, else 0."""
    match = re.fullmatch(r"([+-]?)(0[xX][0-9a-fA-F]+|\d+)", value)
    if not match:
        return 0
    number = int(match.group(2), 16 if match.group(2)[:2].lower() == "0x" else 10)
    return -number if match.group(1) == "-" else number


def read_simpleini(text: str) -> dict:
    """Keys of an INI as CSimpleIniA (case-insensitive) reads them: values
    trimmed, no inline comments, the last duplicate wins."""
    values = {}
    section = ""
    for line in text.splitlines():
        line = line.strip()
        if not line or line[0] in ";#":
            continue
        if line.startswith("["):
            close = line.find("]")
            if close > 0:
                section = line[1:close].strip().lower()
            continue
        key, equals, value = line.partition("=")
        if equals and key.strip():
            values[(section, key.strip().lower())] = value.strip()
    return values


@dataclass
class NgioSettings:
    installed: bool = False
    ini_path: str = ""
    values: dict = field(default_factory=dict)
    object_configs: list = field(default_factory=list)

    def present(self, section: str, key: str) -> bool:
        return (section.lower(), key.lower()) in self.values

    def raw(self, section: str, key: str) -> str:
        return self.values.get((section.lower(), key.lower()), NGIO_DEFAULTS[(section, key)])

    def flag(self, section: str, key: str) -> bool:
        return simpleini_bool(self.raw(section, key))

    def number(self, section: str, key: str) -> float:
        value = simpleini_double(self.raw(section, key))
        return 0.0 if value is None else value

    def integer(self, section: str, key: str) -> int:
        return simpleini_long(self.raw(section, key))

    @property
    def extend_grass_count(self) -> bool:
        return self.flag("GrassConfig", "Extend-grass-count")

    def ray_values(self) -> dict:
        """The ray-cast settings as NGIO reads them, by INI key."""
        return {key: self.raw("RayCastConfig", key) for key, _, _ in RAY_SETTINGS}


def read_ngio_settings(organizer: mobase.IOrganizer) -> NgioSettings:
    settings = NgioSettings()
    settings.installed = any(organizer.resolvePath(f"SKSE/Plugins/{dll}")
                             for dll in ("NGIO-NG.dll", "GrassControl.dll"))
    settings.ini_path = organizer.resolvePath("SKSE/Plugins/GrassControl.ini") or ""
    if settings.ini_path:
        try:
            with open(settings.ini_path, "rb") as handle:
                data = handle.read()
            settings.values = read_simpleini(data.decode("utf-8-sig", errors="replace"))
        except OSError:
            pass
    # ObjectHandler.cpp: *.ini files in Data whose name contains "_NGIO".
    try:
        settings.object_configs = sorted(
            os.path.basename(path) for path in organizer.findFiles("", "*.ini")
            if "_NGIO" in os.path.basename(path))
    except Exception:  # an MO2 without findFiles
        settings.object_configs = []
    return settings


def ray_arguments(values: dict) -> tuple[list[str], list[str]]:
    """Compiler options for ray-cast values (INI key -> INI text), and errors."""
    arguments, errors = [], []
    for key, option, kind in RAY_SETTINGS:
        value = values.get(key, NGIO_DEFAULTS[("RayCastConfig", key)]).strip()
        if kind == "number":
            number = simpleini_double(value)
            if number is None or not 0.0 <= number <= 1000000.0:
                errors.append(f"{key} = {value} is not supported (a number from 0 to 1000000).")
                continue
            arguments += [option, repr(number)]
        else:
            arguments += [option, value]
    return arguments, errors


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
    if settings.integer("GrassConfig", "Ensure-max-grass-types-setting") > 0:
        notes.append("NGIO's Ensure-max-grass-types-setting is set; the compiler uses the "
                     "INI's iMaxGrassTypesPerTexure instead.")
    if settings.integer("GrassConfig", "Overwrite-min-grass-size") >= 0:
        notes.append("NGIO's Overwrite-min-grass-size is set; the compiler uses the INI's "
                     "iMinGrassSize instead.")
    if match_ngio:
        if not settings.flag("RayCastConfig", "Ray-cast-enabled"):
            notes.append("NGIO's ray cast is off in your setup, so NGIO itself does not keep "
                         "grass out of objects: Match NGIO builds Match Vanilla's output.")
        if settings.flag("RayCastConfig", "Grass-cliffs-enabled"):
            notes.append("Grass cliffs are not modelled yet: cliffs get no extra grass.")
        if settings.raw("RayCastConfig", "Ray-cast-texture-forms").strip():
            notes.append("NGIO's Ray-cast-texture-forms is set but not applied yet: grass "
                         "still grows on those landscape textures.")
        if settings.object_configs:
            notes.append("NGIO object configs are not applied yet: " +
                         ", ".join(settings.object_configs) + ".")
    return notes
