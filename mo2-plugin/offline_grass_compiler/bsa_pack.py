"""Packs a built Grass folder into a Skyrim SE BSA with an empty light plugin.

The archive is written by bsa-ba2-tool (MIT, bundled in bin/), the plugin
here. Skyrim loads an archive only beside an active plugin of the same base
name, so each archive gets an empty ESL-flagged .esp.

NGIO 2.3 shows a "grass cache files are missing" box at the main menu when
its index of loose Data/Grass/<world>x<X>y<Y>.cgid files is empty (unless
Load-from-BSA is on), so Grass/ keeps an empty marker cache named for a
worldspace that does not exist: indexed, never loaded. A note explains it.

Nothing here needs Qt, so it can be tested on its own.
"""
from __future__ import annotations

import os
import re
import shutil
import struct
import subprocess
from dataclasses import dataclass, field

TOOL_NAME = "bsa-ba2-tool.exe" if os.name == "nt" else "bsa-ba2-tool"
NOTE_PREFIX = "Grass cache is in "
# Parsed by NGIO's cache index as world "offlinegrasscompilerpacked", cell
# (0, 0); no worldspace has that editor ID, so the game never opens it.
MARKER_NAME = "OfflineGrassCompilerPackedx0000y0000.cgid"


class PackError(Exception):
    pass


@dataclass
class PackResult:
    archives: list[str] = field(default_factory=list)
    plugins: list[str] = field(default_factory=list)
    files: int = 0
    loose_bytes: int = 0
    archive_bytes: int = 0


def tool_path() -> str:
    """The bundled packer; OGC_BSA_TOOL overrides it (tests)."""
    override = os.environ.get("OGC_BSA_TOOL")
    if override:
        return override
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), "bin", TOOL_NAME)


def light_plugin_bytes() -> bytes:
    """An empty Skyrim SE plugin: one TES4 header with the ESL flag, no
    records and no masters."""
    def sub(tag: bytes, data: bytes) -> bytes:
        return tag + struct.pack("<H", len(data)) + data
    body = (sub(b"HEDR", struct.pack("<fII", 1.71, 0, 0x800))
            + sub(b"CNAM", b"Offline Grass Compiler\0")
            + sub(b"SNAM", b"Loads the grass cache archive of the same name.\0"))
    esl = 0x200
    return b"TES4" + struct.pack("<IIIIHH", len(body), esl, 0, 0, 44, 0) + body


def previous_outputs(mod_folder: str) -> list[str]:
    """Archives and plugins at the top of an output mod (the plugin only
    writes mods it created, so these are its own)."""
    return sorted(entry for entry in os.listdir(mod_folder)
                  if entry.lower().endswith((".bsa", ".esp")))


def remove_previous_outputs(mod_folder: str) -> list[str]:
    removed = previous_outputs(mod_folder)
    for entry in removed:
        os.remove(os.path.join(mod_folder, entry))
    return removed


def _run(arguments: list[str]) -> str:
    flags = 0x08000000 if os.name == "nt" else 0  # CREATE_NO_WINDOW
    try:
        done = subprocess.run(arguments, capture_output=True, text=True, errors="replace",
                              creationflags=flags)
    except OSError as error:
        raise PackError(f"could not run the packer: {error}") from error
    output = (done.stdout or "") + (done.stderr or "")
    if done.returncode != 0:
        lines = [line for line in output.replace("\r", "\n").splitlines() if line.strip()]
        raise PackError("the packer failed: " + (lines[-1] if lines else f"exit code {done.returncode}"))
    return output


def pack_grass(mod_folder: str, base_name: str, tool: str | None = None,
               split_size_mib: int | None = None) -> PackResult:
    """Packs mod_folder/Grass/*.cgid into base_name.bsa (or base_name Part N.bsa
    when over 2 GiB) with matching light plugins, verifies every archive
    against the loose files, then replaces the loose files with a note.

    On failure the loose files are untouched and no archive or plugin is left.
    """
    tool = tool or tool_path()
    if not os.path.isfile(tool):
        raise PackError(f"the packer is missing: {tool}")
    grass = os.path.join(mod_folder, "Grass")
    caches = [entry for entry in os.listdir(grass) if entry.lower().endswith(".cgid")] \
        if os.path.isdir(grass) else []
    if not caches:
        raise PackError("there are no grass cache files to pack")
    result = PackResult(files=len(caches),
                        loose_bytes=sum(os.path.getsize(os.path.join(grass, c)) for c in caches))

    output = os.path.join(mod_folder, base_name + ".bsa")
    created: list[str] = []
    try:
        _run([tool, "pack", mod_folder, "skyrimse", "--include", "grass/*.cgid",
              "--output", output, "--split"]
             + (["--split-size-mib", str(split_size_mib)] if split_size_mib else []))
        # One archive keeps the plain name; split parts (name.part001.bsa)
        # become "name Part 1.bsa".
        part = re.compile(re.escape(base_name) + r"\.part(\d{3})\.bsa", re.IGNORECASE)
        parts = sorted((int(m.group(1)), entry) for entry in os.listdir(mod_folder)
                       if (m := part.fullmatch(entry)))
        if parts:
            for number, entry in parts:
                renamed = f"{base_name} Part {number}.bsa"
                os.replace(os.path.join(mod_folder, entry), os.path.join(mod_folder, renamed))
                created.append(renamed)
        elif os.path.isfile(output):
            created.append(base_name + ".bsa")
        else:
            raise PackError("the packer reported success but wrote no archive")

        # Every archive decodes, and together they hold every loose file.
        verified_files = verified_bytes = 0
        for archive in created:
            path = os.path.join(mod_folder, archive)
            os.chmod(path, 0o644)
            report = _run([tool, "verify", path])
            found = re.search(r"Verified \w+: (\d+) files, (\d+) decoded bytes", report)
            if not found:
                raise PackError(f"could not verify {archive}")
            verified_files += int(found.group(1))
            verified_bytes += int(found.group(2))
            result.archive_bytes += os.path.getsize(path)
        if verified_files != result.files or verified_bytes != result.loose_bytes:
            raise PackError(f"the archives hold {verified_files} files ({verified_bytes} bytes), "
                            f"the build {result.files} ({result.loose_bytes} bytes)")

        plugin = light_plugin_bytes()
        for archive in created:
            name = archive[:-4] + ".esp"
            with open(os.path.join(mod_folder, name), "wb") as handle:
                handle.write(plugin)
            result.plugins.append(name)
        result.archives = list(created)
    except BaseException:
        for archive in created:
            for name in (archive, archive[:-4] + ".esp"):
                try:
                    os.remove(os.path.join(mod_folder, name))
                except OSError:
                    pass
        try:
            os.remove(output)
        except OSError:
            pass
        raise

    # Only now: the loose files go, a note stays so Data/Grass is not empty.
    shutil.rmtree(grass)
    os.makedirs(grass)
    note = NOTE_PREFIX + (result.archives[0] if len(result.archives) == 1
                          else f"{base_name} Part 1-{len(result.archives)}.bsa") + ".txt"
    open(os.path.join(grass, MARKER_NAME), "wb").close()
    with open(os.path.join(grass, note), "w", encoding="utf-8") as handle:
        handle.write(
            "The grass cache files of this mod are packed into "
            + ", ".join(result.archives) + ", loaded by the plugin(s) "
            + ", ".join(result.plugins) + ".\n"
            "NGIO warns at the main menu when it finds no loose cache files (unless "
            "Load-from-BSA is on in GrassControl.ini). " + MARKER_NAME + " is an empty "
            "placeholder for a worldspace that does not exist, so the warning stays away; "
            "the game never loads it.\n")
    return result
