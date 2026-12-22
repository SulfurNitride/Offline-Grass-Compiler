#!/usr/bin/env python3
"""Print offline_compile_plan inputs for an MO2 profile.

The default output is one argument per line, ready for
`offline_compile_plan @FILE`; --json prints a JSON list instead.

Reads only the top level of each source folder, so it is fast on large
modlists and writes nothing. Sources resolve as MO2's VFS does: overwrite,
then the enabled mods in modlist.txt (the first line is the highest
priority), then the Data folder of the instance's game. Names compare
case-insensitively.

Output arguments:
  plugins       implicit masters, then Skyrim.ccc entries that are present, then
                the active plugins.txt entries (the engine load order);
  asset sources loose folders that hold meshes/ (highest priority first), then
                each plugin's "<name>.bsa" and "<name> - Textures.bsa" in reverse
                load order, then the INI resource archive lists, reversed;
  settings      the profile's Skyrim.ini, SkyrimPrefs.ini and SkyrimCustom.ini
                (profile-local INIs), then "<plugin>.ini" files in load order.

Usage: mo2-compile-args.py [--json] INSTANCE PROFILE > inputs.txt
"""
import configparser
import json
import os
import sys
from pathlib import Path

IMPLICIT = ["Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm"]
PLUGIN_SUFFIXES = (".esm", ".esp", ".esl")


def read_lines(path):
    return path.read_text(encoding="utf-8-sig", errors="replace").splitlines()


def child(folder, name):
    """Case-insensitive lookup of one entry directly in folder."""
    if not folder.is_dir():
        return None
    wanted = name.lower()
    for entry in os.scandir(folder):
        if entry.name.lower() == wanted:
            return Path(entry.path)
    return None


def game_folder(instance):
    """The instance's own copy of the game: "Stock Game", or the folder that
    gamePath in ModOrganizer.ini names (its last part, when it is inside the
    instance; the rest may be a Windows path), or gamePath itself."""
    stock = child(instance, "stock game")
    ini = instance / "ModOrganizer.ini"
    if stock or not ini.is_file():
        return stock
    for line in read_lines(ini):
        if line.lower().startswith("gamepath="):
            value = line.split("=", 1)[1].strip()
            if value.startswith("@ByteArray(") and value.endswith(")"):
                value = value[len("@ByteArray("):-1]
            value = value.replace("\\\\", "/").replace("\\", "/").rstrip("/")
            inside = child(instance, value.rsplit("/", 1)[-1])
            return inside or (Path(value) if Path(value).is_dir() else None)
    return None


def archive_lists(ini_paths):
    lists = []
    for path in ini_paths:
        parser = configparser.RawConfigParser(strict=False, interpolation=None)
        parser.optionxform = str.lower
        try:
            parser.read_string(path.read_text(encoding="utf-8-sig", errors="replace"))
        except configparser.Error:
            continue
        for section in parser.sections():
            if section.lower() != "archive":
                continue
            for key in ("sresourcearchivelist", "sresourcearchivelist2"):
                if parser.has_option(section, key):
                    lists.append((key, [n.strip() for n in parser.get(section, key).split(",") if n.strip()]))
    merged = {}
    for key, names in lists:
        merged[key] = names  # a later file overrides an earlier one
    return merged.get("sresourcearchivelist", []) + merged.get("sresourcearchivelist2", [])


def main(argv):
    as_json = len(argv) > 1 and argv[1] == "--json"
    if as_json:
        argv = argv[:1] + argv[2:]
    if len(argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    instance, profile_name = Path(argv[1]), argv[2]
    profile = instance / "profiles" / profile_name
    stock = game_folder(instance)
    stock_data = child(stock, "data") if stock else None
    if stock_data is None:
        print("no game Data folder (looked for Stock Game and gamePath in ModOrganizer.ini)", file=sys.stderr)
        return 1

    enabled = [line[1:] for line in read_lines(profile / "modlist.txt") if line.startswith("+")]
    sources = [instance / "overwrite"]
    for name in enabled:
        folder = instance / "mods" / name
        if folder.is_dir():
            sources.append(folder)
        else:
            print(f"warning: missing enabled mod folder: {name}", file=sys.stderr)
    sources.append(stock_data)

    # Top-level files and whether each source has meshes/, highest priority first.
    top = []
    for root in sources:
        files, has_meshes = {}, False
        if root.is_dir():
            for entry in os.scandir(root):
                if entry.is_dir() and entry.name.lower() == "meshes":
                    has_meshes = True
                elif entry.is_file():
                    files[entry.name.lower()] = Path(entry.path)
        top.append((root, files, has_meshes))

    def resolve(name):
        for _, files, _ in top:
            found = files.get(name.lower())
            if found:
                return found
        return None

    order = [p for p in IMPLICIT if resolve(p)]
    ccc = child(stock, "skyrim.ccc")
    if ccc:
        order += [l.strip() for l in read_lines(ccc) if l.strip() and resolve(l.strip())]
    seen = {p.lower() for p in order}
    for line in read_lines(profile / "plugins.txt"):
        if line.startswith("*") and line[1:].lower() not in seen:
            seen.add(line[1:].lower())
            order.append(line[1:])
    plugins = []
    for name in order:
        path = resolve(name)
        if path is None:
            print(f"active plugin not found: {name}", file=sys.stderr)
            return 1
        plugins.append(str(path))

    args = []
    for root, _, has_meshes in top:
        if has_meshes:
            args += ["--asset-source", f"loose={root}"]
    listed = set()
    for name in reversed(order):
        base = name.rsplit(".", 1)[0]
        for archive in (f"{base}.bsa", f"{base} - Textures.bsa"):
            path = resolve(archive)
            if path and archive.lower() not in listed:
                listed.add(archive.lower())
                args += ["--asset-source", f"bsa={path}"]

    ini_names = ["Skyrim.ini", "SkyrimPrefs.ini", "SkyrimCustom.ini"]
    profile_inis = [p for p in (child(profile, n) for n in ini_names) if p]
    for archive in reversed(archive_lists(profile_inis)):
        path = resolve(archive)
        if path and archive.lower() not in listed:
            listed.add(archive.lower())
            args += ["--asset-source", f"bsa={path}"]
    for path in profile_inis:
        args += ["--settings-ini", str(path)]
    for name in order:
        path = resolve(name.rsplit(".", 1)[0] + ".ini")
        if path:
            args += ["--settings-ini", str(path)]

    if as_json:
        print(json.dumps(args + plugins))
    else:
        sys.stdout.write("".join(line + "\n" for line in args + plugins))
    print(f"{len(plugins)} plugins, {args.count('--asset-source')} asset sources, "
          f"{args.count('--settings-ini')} settings files", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
