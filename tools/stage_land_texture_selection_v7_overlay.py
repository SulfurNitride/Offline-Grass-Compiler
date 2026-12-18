#!/usr/bin/env python3
"""Build and authenticate the private v7 game overlay.

The v7 probe must be loaded by the same Data directory as the final loader.
This helper is the narrow v7 adaptation of the reviewed v6 overlay boundary:
source game entries are read-only absolute links, while ``Data/SKSE`` and the
synthetic ``textures/ogc`` subtree are private real directories populated by
the v7 staging runner.  No source game file is modified.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import os
from pathlib import Path
import re
import stat
import sys


_DESCRIPTOR_ROOT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+(?:/|$)")
_DESCRIPTOR_ROOT_EXACT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+$")


def _descriptor_anchored(path: Path) -> bool:
    """Return true for a path rooted at an explicitly supplied supervisor FD.

    ``/proc/.../fd/N`` is intentionally the only symlink-bearing prefix we
    accept.  Descendants are component-safe (no dot or parent components), so
    the caller's held directory remains the pathname root even if its public
    leaf is replaced.
    """
    value = str(path)
    if not _DESCRIPTOR_ROOT.match(value):
        return False
    fd_text = value.split("/")[4]
    if not fd_text.isdigit() or int(fd_text) < 3:
        return False
    return all(part not in {"", ".", ".."} for part in value.split("/")[5:])


def _absolute_stable(path: Path) -> bool:
    if not path.is_absolute() or "\x00" in str(path):
        return False
    if _descriptor_anchored(path):
        return True
    return path.resolve(strict=False) == path

def _load(name: str):
    path = Path(__file__).with_name(f"{name}.py")
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise SystemExit(f"v7 overlay import unavailable: {name}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


assets = _load("generate_land_texture_selection_assets_v7")
runner = _load("run_land_texture_selection_v7")


class OverlayError(ValueError):
    pass


MODE = 0o700
FILE_MODE = 0o600
MAX_SOURCE_BYTES = 512 * 1024 * 1024
EXCLUDED_DATA = frozenset({
    "SKSE", "Grass", "PrecacheGrass.txt", "NGIO-NG.dll",
    "GrassControl.ini", "textures",
})
ROOT_RESERVED = frozenset({"Data"})
CONFIG_FILES = {
    "Skyrim.ini": (Path("config/test/Skyrim.ini"),
                    "f768ae9431893d7e06d1f40a627b649e4d2450d1a31a8341755fbcd7ef2ed6cf"),
    "SkyrimPrefs.ini": (Path("config/test/SkyrimPrefs.ini"),
                         "a28875337fa5fec511d99a325fef97c5081af874de059fde468597ae9b307a03"),
}


def _canonical_dir(path: Path, label: str, mode: int | None = None) -> Path:
    if not _absolute_stable(path):
        raise OverlayError(f"{label}-path-refused")
    try:
        # The descriptor root itself is a kernel-provided symlink.  Only that
        # exact prefix may be followed; every final descendant must be a real
        # directory so a staged symlink cannot retarget writes.
        info = (os.stat(path) if _DESCRIPTOR_ROOT_EXACT.fullmatch(str(path))
                else os.lstat(path))
    except OSError as error:
        raise OverlayError(f"{label}-missing") from error
    if (not stat.S_ISDIR(info.st_mode) or stat.S_ISLNK(info.st_mode) or
            info.st_uid != os.getuid() or (mode is not None and stat.S_IMODE(info.st_mode) != mode) or
            (mode is None and stat.S_IMODE(info.st_mode) & 0o022)):
        raise OverlayError(f"{label}-identity-refused")
    return path


def _mkdir(parent: Path, name: str) -> Path:
    if not name or "/" in name or name in {".", ".."}:
        raise OverlayError("overlay-directory-name-refused")
    path = parent / name
    try:
        os.mkdir(path, MODE)
    except FileExistsError as error:
        raise OverlayError("overlay-directory-collision-refused") from error
    except OSError as error:
        raise OverlayError("overlay-directory-create-refused") from error
    _canonical_dir(path, "overlay-directory", MODE)
    return path


def _ensure_dir(parent: Path, name: str) -> Path:
    """Open an existing owner-only directory or create one exactly once."""
    path = parent / name
    try:
        info = os.lstat(path)
    except FileNotFoundError:
        return _mkdir(parent, name)
    except OSError as error:
        raise OverlayError("overlay-directory-read-refused") from error
    if (not stat.S_ISDIR(info.st_mode) or stat.S_ISLNK(info.st_mode) or
            info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022):
        raise OverlayError("overlay-directory-identity-refused")
    return path


def _open_held(path: Path, label: str) -> tuple[int, os.stat_result]:
    _canonical_dir(path, label)
    try:
        fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
        info = os.fstat(fd)
    except OSError as error:
        raise OverlayError(f"{label}-open-refused") from error
    if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) != MODE):
        os.close(fd)
        raise OverlayError(f"{label}-identity-refused")
    return fd, info


def _source_entries(root: Path, label: str) -> dict[str, os.stat_result]:
    _canonical_dir(root, label)
    try:
        names = sorted(os.listdir(root))
    except OSError as error:
        raise OverlayError(f"{label}-enumeration-refused") from error
    result: dict[str, os.stat_result] = {}
    for name in names:
        if not name or name in {".", ".."} or "/" in name or "\x00" in name:
            raise OverlayError(f"{label}-name-refused")
        try:
            info = os.lstat(root / name)
        except OSError as error:
            raise OverlayError(f"{label}-entry-refused") from error
        if stat.S_ISLNK(info.st_mode):
            raise OverlayError(f"{label}-symlink-refused")
        if not (stat.S_ISREG(info.st_mode) or stat.S_ISDIR(info.st_mode)):
            raise OverlayError(f"{label}-entry-type-refused")
        if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
            raise OverlayError(f"{label}-entry-owner-refused")
        result[name] = info
    return result


def _link(destination_parent: Path, name: str, source: Path) -> None:
    destination = destination_parent / name
    if destination.exists() or destination.is_symlink():
        raise OverlayError("overlay-link-collision-refused")
    try:
        os.symlink(str(source), destination)
        info = os.lstat(destination)
        if not stat.S_ISLNK(info.st_mode) or os.readlink(destination) != str(source):
            raise OverlayError("overlay-link-identity-refused")
    except OSError as error:
        raise OverlayError("overlay-link-write-refused") from error


def _read_regular(path: Path, expected: str, label: str,
                  expected_mode: int | None = None) -> bytes:
    if not path.is_absolute() or path.resolve(strict=False) != path:
        raise OverlayError(f"{label}-path-refused")
    try:
        before = os.lstat(path)
        if (stat.S_ISLNK(before.st_mode) or not stat.S_ISREG(before.st_mode) or
                before.st_uid != os.getuid() or before.st_size < 1 or
                before.st_size > MAX_SOURCE_BYTES or
                (expected_mode is not None and stat.S_IMODE(before.st_mode) != expected_mode)):
            raise OverlayError(f"{label}-identity-refused")
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        raise OverlayError(f"{label}-open-refused") from error
    try:
        held = os.fstat(fd)
        if (held.st_dev, held.st_ino, held.st_size) != (before.st_dev, before.st_ino, before.st_size):
            raise OverlayError(f"{label}-changed-refused")
        chunks: list[bytes] = []
        remaining = held.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise OverlayError(f"{label}-short-read")
            chunks.append(chunk)
            remaining -= len(chunk)
        payload = b"".join(chunks)
        after = os.fstat(fd)
        path_after = os.lstat(path)
        if ((after.st_dev, after.st_ino, after.st_size) != (held.st_dev, held.st_ino, held.st_size) or
                (path_after.st_dev, path_after.st_ino, path_after.st_size) !=
                (held.st_dev, held.st_ino, held.st_size) or
                hashlib.sha256(payload).hexdigest() != expected):
            raise OverlayError(f"{label}-changed-refused")
        return payload
    except OSError as error:
        raise OverlayError(f"{label}-read-refused") from error
    finally:
        os.close(fd)


def _write_exclusive(path: Path, payload: bytes, expected: str, label: str) -> None:
    if path.exists() or path.is_symlink():
        raise OverlayError(f"{label}-collision-refused")
    try:
        fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
                     FILE_MODE)
    except OSError as error:
        raise OverlayError(f"{label}-open-refused") from error
    try:
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise OverlayError(f"{label}-write-refused")
            view = view[count:]
        os.fsync(fd)
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != FILE_MODE or info.st_size != len(payload) or
                hashlib.sha256(payload).hexdigest() != expected):
            raise OverlayError(f"{label}-identity-refused")
    except OSError as error:
        raise OverlayError(f"{label}-write-refused") from error
    finally:
        os.close(fd)


def _assert_link(path: Path, source: Path, label: str) -> None:
    try:
        info = os.lstat(path)
    except OSError as error:
        raise OverlayError(f"{label}-missing") from error
    if not stat.S_ISLNK(info.st_mode) or os.readlink(path) != str(source):
        raise OverlayError(f"{label}-link-refused")


def _build(runtime_root: Path, game_root: Path) -> None:
    runtime_root = _canonical_dir(runtime_root, "runtime-root", MODE)
    game_root = _canonical_dir(game_root, "game-root")
    source_root = _source_entries(game_root, "source-root")
    source_data = _source_entries(game_root / "Data", "source-data")
    overlay = _mkdir(runtime_root, "game-overlay")
    for name in source_root:
        if name not in ROOT_RESERVED:
            _link(overlay, name, game_root / name)
    data = _mkdir(overlay, "Data")
    skse = _mkdir(data, "SKSE")
    _mkdir(skse, "Plugins")
    textures = _mkdir(data, "textures")
    source_textures = source_data.get("textures")
    if source_textures is not None:
        texture_root = game_root / "Data" / "textures"
        for name in _source_entries(texture_root, "source-textures"):
            if name != "ogc":
                _link(textures, name, texture_root / name)
    _mkdir(textures, "ogc")
    for name in source_data:
        if name not in EXCLUDED_DATA:
            _link(data, name, game_root / "Data" / name)
    _mkdir(runtime_root, "compatdata")
    _mkdir(runtime_root, "home")


def _prepare_prefix(runtime_root: Path) -> None:
    """Create the private prefix/config tree after Proton setup (or for fake tests)."""
    runtime_root = _canonical_dir(runtime_root, "runtime-root", MODE)
    compatdata = _canonical_dir(runtime_root / "compatdata", "compatdata", MODE)
    # Proton creates pfx itself and commonly uses owner-only 0755.  Keep the
    # v6 boundary's no-group/other-write invariant while reserving exact
    # 0700 for roots and directories authored by this helper.
    pfx = (_mkdir(compatdata, "pfx") if not (compatdata / "pfx").exists()
           else _canonical_dir(compatdata / "pfx", "prefix"))
    pfx_child = _ensure_dir(pfx, "drive_c")
    users = _ensure_dir(pfx_child, "users")
    steamuser = _ensure_dir(users, "steamuser")
    appdata = _ensure_dir(steamuser, "AppData")
    local = _ensure_dir(appdata, "Local")
    _ensure_dir(local, "Skyrim Special Edition")
    documents = _ensure_dir(steamuser, "Documents")
    my_games = _ensure_dir(documents, "My Games")
    special = _ensure_dir(my_games, "Skyrim Special Edition")
    _ensure_dir(special, "SKSE")
    ini_root = _ensure_dir(my_games, "Skyrim.INI")
    _ensure_dir(ini_root, "SKSE")
    config_root = Path(__file__).resolve().parents[1]
    for name, (relative, expected) in CONFIG_FILES.items():
        payload = _read_regular(config_root / relative, expected, f"config-{name}")
        _write_exclusive(special / name, payload, expected, f"config-{name}")


def _validate(
    runtime_root: Path,
    game_root: Path,
    fixture_sha256: str,
    dll_sha256: str,
    address_sha256: str,
    exe_sha256: str,
    loader_sha256: str,
    activation_file: Path,
) -> None:
    runtime_root = _canonical_dir(runtime_root, "runtime-root", MODE)
    game_root = _canonical_dir(game_root, "game-root")
    if set(os.listdir(runtime_root)) != {"game-overlay", "compatdata", "home"}:
        raise OverlayError("runtime-layout-refused")
    source_root = _source_entries(game_root, "source-root")
    source_data = _source_entries(game_root / "Data", "source-data")
    overlay = _canonical_dir(runtime_root / "game-overlay", "game-overlay", MODE)
    expected_overlay = (set(source_root) - ROOT_RESERVED) | {"Data"}
    if set(os.listdir(overlay)) != expected_overlay:
        raise OverlayError("game-overlay-members-refused")
    for name in source_root:
        if name not in ROOT_RESERVED:
            _assert_link(overlay / name, game_root / name, "game-overlay-source")
    _read_regular(game_root / "SkyrimSE.exe", exe_sha256, "game-exe")
    _read_regular(game_root / "skse64_loader.exe", loader_sha256, "skse-loader")
    for name in ("SkyrimSE.exe", "skse64_loader.exe"):
        _assert_link(overlay / name, game_root / name, "overlay-executable")
    data = _canonical_dir(overlay / "Data", "overlay-data", MODE)
    # The fixture is the only regular Data file authored by this run.  It is
    # deliberately included in the authenticated member set instead of being
    # treated as a source-game entry.
    expected_data = (set(source_data) - EXCLUDED_DATA) | {"SKSE", "textures", runner.ESP_NAME}
    if set(os.listdir(data)) != expected_data:
        raise OverlayError("overlay-data-members-refused")
    for name in source_data:
        if name not in EXCLUDED_DATA:
            _assert_link(data / name, game_root / "Data" / name, "overlay-data-source")
    plugins = _canonical_dir(data / "SKSE" / "Plugins", "overlay-plugins", MODE)
    if set(os.listdir(plugins)) != {runner.DLL_NAME, "versionlib-1-6-1170-0.bin"}:
        raise OverlayError("overlay-plugin-members-refused")
    runner._validate_regular_digest(data / runner.ESP_NAME, fixture_sha256, "overlay-fixture",
                                    maximum=runner.MAX_DLL_BYTES, expected_size=runner.contract.ARTIFACT_SIZE,
                                    expected_mode=FILE_MODE)
    runner._validate_regular_digest(plugins / runner.DLL_NAME, dll_sha256, "overlay-dll",
                                    maximum=runner.MAX_DLL_BYTES, expected_mode=FILE_MODE)
    runner._validate_regular_digest(plugins / "versionlib-1-6-1170-0.bin", address_sha256,
                                    "overlay-address", maximum=runner.MAX_STEAMCLIENT_BYTES,
                                    expected_mode=FILE_MODE)
    textures = _canonical_dir(data / "textures", "overlay-textures", MODE)
    source_texture_names = set()
    if "textures" in source_data:
        source_texture_names = set(_source_entries(game_root / "Data" / "textures", "source-textures")) - {"ogc"}
    if set(os.listdir(textures)) != source_texture_names | {"ogc"}:
        raise OverlayError("overlay-texture-members-refused")
    for name in source_texture_names:
        _assert_link(textures / name, game_root / "Data" / "textures" / name, "overlay-texture-source")
    runner.validate_staged_assets(data)
    _canonical_dir(textures / "ogc", "overlay-asset-directory", MODE)
    if not _absolute_stable(activation_file):
        raise OverlayError("activation-path-refused")
    activation_expected = runner.activation_contents()
    activation_parent = _canonical_dir(activation_file.parent, "activation-parent")
    _read_regular_exact(activation_file, activation_expected, "activation")
    # Prefix and HOME remain inside the authenticated runtime root.  Do not
    # enumerate Proton-generated files: the child owns those after setup.
    _canonical_dir(runtime_root / "compatdata", "compatdata", MODE)
    _canonical_dir(runtime_root / "compatdata" / "pfx", "prefix")
    _canonical_dir(runtime_root / "home", "home", MODE)


def _read_regular_exact(path: Path, expected_payload: bytes, label: str) -> None:
    try:
        info = os.lstat(path)
        if (stat.S_ISLNK(info.st_mode) or not stat.S_ISREG(info.st_mode) or
                info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != FILE_MODE):
            raise OverlayError(f"{label}-identity-refused")
        payload = path.read_bytes()
    except OSError as error:
        raise OverlayError(f"{label}-read-refused") from error
    if payload != expected_payload:
        raise OverlayError(f"{label}-content-refused")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true")
    parser.add_argument("--prepare-prefix", action="store_true")
    parser.add_argument("--validate", action="store_true")
    parser.add_argument("--runtime-root", type=Path, required=True)
    parser.add_argument("--game-root", type=Path, required=True)
    parser.add_argument("--fixture-sha256")
    parser.add_argument("--dll-sha256")
    parser.add_argument("--address-library-sha256")
    parser.add_argument("--game-exe-sha256")
    parser.add_argument("--skse-loader-sha256")
    parser.add_argument("--activation-file", type=Path)
    args = parser.parse_args(argv)
    try:
        if sum((args.build, args.prepare_prefix, args.validate)) != 1:
            raise OverlayError("overlay-mode-refused")
        if args.build:
            _build(args.runtime_root, args.game_root)
        elif args.prepare_prefix:
            _prepare_prefix(args.runtime_root)
        else:
            required = (args.fixture_sha256, args.dll_sha256, args.address_library_sha256,
                        args.game_exe_sha256, args.skse_loader_sha256, args.activation_file)
            if any(value is None for value in required):
                raise OverlayError("overlay-validation-inputs-required")
            _validate(args.runtime_root, args.game_root, args.fixture_sha256,
                      args.dll_sha256, args.address_library_sha256,
                      args.game_exe_sha256, args.skse_loader_sha256,
                      args.activation_file)
        print("v7-game-overlay-ready-no-launch" if args.build else
              "v7-prefix-ready-no-launch" if args.prepare_prefix else
              "v7-game-overlay-validated-no-launch")
        return 0
    except (OverlayError, OSError, ValueError, TypeError, KeyError):
        print("land texture v7 overlay refused: bounded-overlay-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
