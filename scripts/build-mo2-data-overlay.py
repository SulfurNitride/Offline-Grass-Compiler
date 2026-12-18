#!/usr/bin/env python3
"""Build a private, read-only view of an MO2 profile's virtual Data folder.

The view is a tree of symlinks: for every path, the file from the
highest-priority source wins, as MO2's VFS resolves it. Paths compare
case-insensitively, as on Windows. Sources from lowest to highest priority
are: the instance's stock game Data, the enabled mods in modlist.txt (the
last line is the lowest priority), then overwrite.

Excluded on purpose, so an engine reference run stays controlled:
  - SKSE/Plugins (the sweep installs only NGIO-NG 1.6.x and Address Library);
  - Grass/ and *.cgid (no shipped grass cache may be loaded);
  - MO2 meta.ini files.

Also writes, next to Data:
  load-order.txt   active plugins in engine order (implicit masters, then the
                   Creation Club files in Skyrim.ccc order, then plugins.txt);
  plugins.txt      the game's own plugin list (active plugins.txt entries);
  manifest.tsv     path<TAB>source for every linked file;
  loose-sources.txt  source folders that hold loose meshes, highest priority
                   first (tools that refuse symlinks read these directly).

Usage: build-mo2-data-overlay.py [--exclude-actor-assets] [--exclude-mod NAME]...
                                 INSTANCE PROFILE OUTPUT

--exclude-interface leaves out loose interface/ files (menus and fonts); UI
mods that expect their own SKSE plugins crash Scaleform without them.

--exclude-mod-assets NAME keeps a mod's plugins but leaves out every other file,
its archives included, so the load order is unchanged.

--exclude-mod leaves out one enabled mod folder. Use it only for a mod without
plugins whose assets cannot affect grass.

--exclude-actor-assets leaves out loose meshes/actors and textures/actors.
They cannot affect grass. Without the modlist's own SKSE plugins, Frostbound's
hair and face assets crash the game while it loads the player in Soul Cairn
(CrashLogger: BSFixedString in QueuedHead, HairMaleNord01).
"""
import os
import shutil
import sys
from pathlib import Path

IMPLICIT = ["Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm"]
PLUGIN_SUFFIXES = (".esm", ".esp", ".esl")


def read_lines(path):
    return [line.rstrip("\r\n") for line in path.read_text(encoding="utf-8-sig", errors="replace").splitlines()]


EXCLUDE_ACTOR_ASSETS = False
EXCLUDE_INTERFACE = False


def excluded(relative):
    lowered = relative.lower().replace("\\", "/")
    if EXCLUDE_ACTOR_ASSETS and lowered.startswith(("meshes/actors/", "textures/actors/")):
        return True
    if EXCLUDE_INTERFACE and lowered.startswith("interface/"):
        return True
    parts = lowered.split("/")
    if parts[-1] == "meta.ini" and len(parts) == 1:
        return True
    if lowered.startswith("skse/plugins/"):
        return True
    if parts[0] == "grass" or lowered.endswith(".cgid"):
        return True
    return False


def main(argv):
    global EXCLUDE_ACTOR_ASSETS, EXCLUDE_INTERFACE
    excluded_mods = set()
    asset_free_mods = set()
    while len(argv) > 1 and argv[1].startswith("--"):
        if argv[1] == "--exclude-actor-assets":
            EXCLUDE_ACTOR_ASSETS = True
            argv = argv[:1] + argv[2:]
        elif argv[1] == "--exclude-interface":
            EXCLUDE_INTERFACE = True
            argv = argv[:1] + argv[2:]
        elif argv[1] == "--exclude-mod-assets" and len(argv) > 2:
            asset_free_mods.add(argv[2])
            argv = argv[:1] + argv[3:]
        elif argv[1] == "--exclude-mod" and len(argv) > 2:
            excluded_mods.add(argv[2])
            argv = argv[:1] + argv[3:]
        else:
            break
    if len(argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    instance, profile_name, output = Path(argv[1]), argv[2], Path(argv[3])
    profile = instance / "profiles" / profile_name
    stock_data = instance / "stock game" / "Data"

    enabled = [line[1:] for line in read_lines(profile / "modlist.txt") if line.startswith("+")]
    sources = [("stock game", stock_data)]
    for name in reversed(enabled):
        if name in excluded_mods:
            continue
        folder = instance / "mods" / name
        if not folder.is_dir():
            print(f"missing enabled mod folder: {name}", file=sys.stderr)
            return 1
        sources.append((name, folder))
    sources.append(("overwrite", instance / "overwrite"))

    winners = {}
    for name, root in sources:
        for directory, _, files in os.walk(root):
            for file in files:
                path = Path(directory) / file
                relative = path.relative_to(root).as_posix()
                if excluded(relative):
                    continue
                if name in asset_free_mods and not (
                    "/" not in relative and relative.lower().endswith((".esp", ".esm", ".esl"))
                ):
                    continue
                winners[relative.lower()] = (relative, name, path)

    data = output / "Data"
    if output.exists():
        shutil.rmtree(output)
    data.mkdir(parents=True)
    # One on-disk spelling per directory, so Wine's case-insensitive lookup
    # never sees two sibling folders that differ only in case.
    directories = {"": data}
    manifest = []
    for key in sorted(winners):
        relative, name, source = winners[key]
        parts = relative.split("/")
        parent_key = ""
        parent = data
        for part in parts[:-1]:
            child_key = f"{parent_key}/{part.lower()}"
            if child_key not in directories:
                directories[child_key] = parent / part
                directories[child_key].mkdir()
            parent_key = child_key
            parent = directories[child_key]
        (parent / parts[-1]).symlink_to(source)
        manifest.append(f"{(parent / parts[-1]).relative_to(data).as_posix()}\t{name}")
    (output / "manifest.tsv").write_text("\n".join(manifest) + "\n", encoding="utf-8")
    loose = [str(root) for _, root in reversed(sources)
             if any(child.is_dir() and child.name.lower() == "meshes" for child in root.iterdir())]
    (output / "loose-sources.txt").write_text("\n".join(loose) + "\n", encoding="utf-8")

    present = {key for key in winners if "/" not in key and key.endswith(PLUGIN_SUFFIXES)}
    order = [plugin for plugin in IMPLICIT if plugin.lower() in present]
    ccc = instance / "stock game" / "Skyrim.ccc"
    if ccc.exists():
        order += [line for line in read_lines(ccc) if line and line.lower() in present and line not in order]
    if "_resourcepack.esl" in present and "_resourcepack.esl" not in {entry.lower() for entry in order}:
        order.append(winners["_resourcepack.esl"][0])
    active = [line[1:] for line in read_lines(profile / "plugins.txt") if line.startswith("*")]
    for plugin in active:
        if plugin.lower() not in present:
            print(f"active plugin not in the view: {plugin}", file=sys.stderr)
            return 1
        if plugin.lower() not in {entry.lower() for entry in order}:
            order.append(winners[plugin.lower()][0])
    (output / "load-order.txt").write_text("\n".join(order) + "\n", encoding="utf-8")
    (output / "plugins.txt").write_text("".join(f"*{plugin}\n" for plugin in active), encoding="utf-8")
    print(f"{len(manifest)} files from {len(sources)} sources; {len(order)} plugins in load order")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
