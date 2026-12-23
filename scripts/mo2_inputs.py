#!/usr/bin/env python3
"""What the game loads in a Mod Organizer 2 profile, as arguments for the
New Vegas and Oblivion grass compilers: plugins in load order, then loose folders and BSAs,
the winning one first.

    mo2_inputs.py --instance DIR --profile NAME [--plugins-only]

Read only. Prints one argument per line.
"""

import argparse
import configparser
import sys
from pathlib import Path


def data_folders(instance, profile):
    """Enabled mods, highest priority first, then the game's Data folder."""
    ini = configparser.ConfigParser(interpolation=None, strict=False)
    ini.read(instance / "ModOrganizer.ini", encoding="utf-8-sig")
    game = ini["General"]["gamePath"].strip()
    if game.startswith("@ByteArray("):
        game = game[len("@ByteArray("):-1]
    game = game.replace("\\\\", "/").replace("\\", "/")
    if game[1:2] == ":":  # Z: is the root of the file system under Wine
        game = game[2:]
    folders = [instance / "overwrite"]
    for line in (profile / "modlist.txt").read_text(encoding="utf-8-sig").splitlines():
        if line.startswith("+"):
            folders.append(instance / "mods" / line[1:])
    folders.append(Path(game) / "Data")
    return [folder for folder in folders if folder.is_dir()]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--instance", type=Path, required=True)
    parser.add_argument("--profile", required=True)
    parser.add_argument("--plugins-only", action="store_true")
    args = parser.parse_args()
    profile = args.instance / "profiles" / args.profile
    folders = data_folders(args.instance, profile)
    files = {}  # lower-case name -> the file that wins
    for folder in folders:
        for path in folder.iterdir():
            if path.suffix.lower() in (".esm", ".esp", ".bsa"):
                files.setdefault(path.name.lower(), path)

    active = [line.strip().lstrip("*") for line in
              (profile / "plugins.txt").read_text(encoding="utf-8-sig").splitlines()
              if line.strip() and not line.startswith("#")]
    order = [line.strip() for line in
             (profile / "loadorder.txt").read_text(encoding="utf-8-sig").splitlines()
             if line.strip() and not line.startswith("#")]
    wanted = {name.lower() for name in active}
    plugins = [name for name in order if name.lower() in wanted]
    missing = [name for name in plugins if name.lower() not in files]
    if missing or len(plugins) != len(wanted):
        sys.exit(f"plugins without a file: {missing}; {len(wanted)} active, {len(plugins)} ordered")
    print("\n".join(str(files[name.lower()]) for name in plugins))
    if args.plugins_only:
        return

    # Oblivion's distance is made from textures and the game's own lists, too.
    oblivion = any(name.lower() == "oblivion.esm" for name in plugins)
    wanted = {"meshes", "textures", "distantlod"} if oblivion else {"meshes"}
    for folder in folders:
        if any(child.name.lower() in wanted for child in folder.iterdir()):
            print("--loose\n" + str(folder))
    # A plugin's archives are named after it; a later plugin wins. The game's
    # own (SArchiveList) come last.
    archives = []
    for name in reversed(plugins):
        stem = Path(name).stem.lower()
        archives += [path for key, path in sorted(files.items())
                     if key.endswith(".bsa") and key.startswith(stem)]
    archives += [path for key, path in sorted(files.items())
                 if key.startswith(("fallout - ", "oblivion - ")) or key == "update.bsa"]
    for path in dict.fromkeys(archives):
        if path.name.lower().endswith(" - invalidation.bsa"):
            continue  # MO2's stand-in with one nameless file
        print("--bsa\n" + str(path))


if __name__ == "__main__":
    main()
