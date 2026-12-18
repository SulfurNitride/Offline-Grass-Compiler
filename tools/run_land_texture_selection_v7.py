#!/usr/bin/env python3
"""Preflight or stage the exact v7 LAND probe inputs without launching.

The stage-only path is intentionally an offline boundary.  It creates a
dedicated caller-selected overlay's ESP and GrassOracle DLL using exclusive
descriptor-relative writes.  Input, activation, and private-log helpers are
also used by the explicit native runner. Its identity preflight reads only
the caller-specified, held input files; it never invokes Skyrim, Wine, Proton,
Steam, or a process manager.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import stat
import sys
from typing import Any

try:
    import generate_land_texture_selection_fixture_v7 as generator
except ModuleNotFoundError:
    module_spec = importlib.util.spec_from_file_location(
        "generate_land_texture_selection_fixture_v7",
        Path(__file__).with_name("generate_land_texture_selection_fixture_v7.py"),
    )
    if module_spec is None or module_spec.loader is None:
        raise RuntimeError("v7 fixture generator is unavailable")
    generator = importlib.util.module_from_spec(module_spec)
    module_spec.loader.exec_module(generator)

try:
    import generate_land_texture_selection_assets_v7 as assets
except ModuleNotFoundError:
    module_spec = importlib.util.spec_from_file_location(
        "generate_land_texture_selection_assets_v7",
        Path(__file__).with_name("generate_land_texture_selection_assets_v7.py"),
    )
    if module_spec is None or module_spec.loader is None:
        raise RuntimeError("v7 asset generator is unavailable")
    assets = importlib.util.module_from_spec(module_spec)
    module_spec.loader.exec_module(assets)

try:
    import land_texture_selection_experiment_v7 as contract
except ModuleNotFoundError:
    module_spec = importlib.util.spec_from_file_location(
        "land_texture_selection_experiment_v7",
        Path(__file__).with_name("land_texture_selection_experiment_v7.py"),
    )
    if module_spec is None or module_spec.loader is None:
        raise RuntimeError("v7 contract is unavailable")
    contract = importlib.util.module_from_spec(module_spec)
    module_spec.loader.exec_module(contract)


ContractError = contract.ContractError
MAX_DLL_BYTES = 512 * 1024 * 1024
MAX_STEAMCLIENT_BYTES = 128 * 1024 * 1024
MAX_LOG_BYTES = 256 * 1024
MAX_METADATA_BYTES = 32 * 1024
READ_CHUNK_BYTES = 64 * 1024
ESP_NAME = generator.PLUGIN_NAME
DLL_NAME = "GrassOracle.dll"
ASSET_RELATIVE_PATHS = {
    label: path.replace("\\", "/") for label, path in assets.ASSET_PATHS.items()
}
EVENT = "land-texture-selection-v7-stage"
CONTRACT = "ogc-land-texture-selection-staging-v7"
ROLE_PATTERN = re.compile(r"run-(0[1-3])\Z")
ACTIVATION_NAME = "Plugins.txt"
ACTIVATION_PLUGINS = (
    "Skyrim.esm",
    "Update.esm",
    "Dawnguard.esm",
    "HearthFires.esm",
    "Dragonborn.esm",
    ESP_NAME,
)
ACTIVATION_METHOD = "dedicated-prefix-appdata-plugins-txt"
EXPECTED_EXE_SHA256 = (
    "c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9"
)
EXPECTED_LOADER_SHA256 = (
    "730c2743f6871fbaeb8606c1d3b7a55feca045c3d74858a41b0c6d03cd989fbc"
)
EXPECTED_ADDRESS_LIBRARY_SHA256 = (
    "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
)
EXPECTED_PROTON_PROFILE_ID = "ogc.selected-proton-10.0-5-input-v1"
EXPECTED_PROTON_PROFILE_SHA256 = (
    "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
)
EXPECTED_PROTON_SCRIPT_SHA256 = (
    "f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e"
)
EXPECTED_HEADLESS_LAUNCHER_SHA256 = (
    "560b5830001eb70f5b0c9a0d8f1addbcb3050d39732966d6899711dfb1510075"
)


_DESCRIPTOR_ROOT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+(?:/|$)")
_DESCRIPTOR_ROOT_EXACT = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+$")
_DESCRIPTOR_ANCHOR = re.compile(
    r"^(?P<anchor>/proc/(?:self|[1-9][0-9]*)/fd/[0-9]+)(?:/|$)"
)
ACTIVATION_RELATIVE = Path(
    "drive_c/users/steamuser/AppData/Local/Skyrim Special Edition/Plugins.txt"
)


def _descriptor_anchored(path: Path) -> bool:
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


def _descriptor_anchor(path: Path) -> str | None:
    """Return the exact descriptor prefix, without resolving ``/proc``.

    A descriptor-rooted prefix and activation path are a single lexical
    namespace.  The caller's shell has already authenticated the descriptor's
    PID/FD/device/inode; this helper prevents accidentally combining one
    descriptor with another or mixing it with a public pathname.
    """
    match = _DESCRIPTOR_ANCHOR.match(str(path))
    if match is None or not _descriptor_anchored(path):
        return None
    return match.group("anchor")


def _activation_relative(prefix_pfx: Path, activation_file: Path) -> Path:
    """Check the closed activation suffix without resolving descriptor paths."""
    if "\x00" in str(prefix_pfx) or "\x00" in str(activation_file):
        raise ContractError("staged-activation-path-refused")
    try:
        if os.path.islink(activation_file):
            raise ContractError("staged-activation-symlink-refused")
    except OSError as error:
        raise ContractError("staged-activation-path-refused") from error
    prefix_anchor = _descriptor_anchor(prefix_pfx)
    activation_anchor = _descriptor_anchor(activation_file)
    if prefix_anchor is not None or activation_anchor is not None:
        if prefix_anchor is None or activation_anchor != prefix_anchor:
            raise ContractError("staged-activation-descriptor-boundary-refused")
        if not _absolute_stable(prefix_pfx) or not _absolute_stable(activation_file):
            raise ContractError("staged-activation-path-refused")
        try:
            relative = activation_file.relative_to(prefix_pfx)
        except ValueError as error:
            raise ContractError("staged-activation-containment-refused") from error
        if (not relative.parts or relative.is_absolute() or
                any(part in {"", ".", ".."} or "\x00" in part for part in relative.parts) or
                relative != ACTIVATION_RELATIVE):
            raise ContractError("staged-activation-containment-refused")
        return relative
    if _descriptor_anchored(activation_file):
        raise ContractError("staged-activation-descriptor-boundary-refused")
    try:
        relative = activation_file.resolve(strict=False).relative_to(prefix_pfx)
    except ValueError as error:
        raise ContractError("staged-activation-containment-refused") from error
    if not relative.parts or relative.is_absolute():
        raise ContractError("staged-activation-containment-refused")
    return relative


def _sha256(value: str) -> str:
    if (
        not isinstance(value, str)
        or len(value) != 64
        or any(character not in "0123456789abcdef" for character in value)
    ):
        raise ContractError("dll-sha256-refused")
    return value


def _safe_parent(path: Path) -> tuple[Path, int]:
    if _descriptor_anchored(path):
        # The supervisor's descriptor is the trust boundary.  Do not resolve
        # it back through the mutable public leaf; open/validate the supplied
        # descriptor path itself and keep that descriptor for all writes.
        return _canonical_directory(path, "stage-destination")
    if not _absolute_stable(path):
        raise ContractError("stage-destination-refused")
    try:
        parent = path.resolve(strict=True)
        info = parent.stat()
    except OSError as error:
        raise ContractError("stage-destination-refused") from error
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
        or parent != path
    ):
        raise ContractError("stage-destination-refused")
    fd = -1
    try:
        fd = os.open(
            parent,
            os.O_RDONLY
            | os.O_DIRECTORY
            | os.O_CLOEXEC
            | getattr(os, "O_NOFOLLOW", 0),
        )
    except OSError as error:
        if fd >= 0:
            os.close(fd)
        raise ContractError("stage-destination-refused") from error
    try:
        opened = os.fstat(fd)
    except OSError as error:
        os.close(fd)
        raise ContractError("stage-destination-changed-refused") from error
    if (
        not stat.S_ISDIR(opened.st_mode)
        or opened.st_uid != os.getuid()
        or stat.S_IMODE(opened.st_mode) & 0o022
        or (opened.st_dev, opened.st_ino) != (info.st_dev, info.st_ino)
    ):
        os.close(fd)
        fd = -1
        raise ContractError("stage-destination-changed-refused")
    return parent, fd


def _safe_child_dir(
    parent_fd: int,
    name: str,
    label: str,
    *,
    exact_mode: int | None = None,
) -> int:
    """Open one pre-created, owner-only directory below a held directory."""
    try:
        info = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        if (
            not stat.S_ISDIR(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) & 0o022
            or (exact_mode is not None and stat.S_IMODE(info.st_mode) != exact_mode)
        ):
            raise ContractError(f"{label}-directory-refused")
        fd = os.open(
            name,
            os.O_RDONLY
            | os.O_DIRECTORY
            | os.O_CLOEXEC
            | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=parent_fd,
        )
        opened = os.fstat(fd)
        if (
            not stat.S_ISDIR(opened.st_mode)
            or opened.st_uid != os.getuid()
            or stat.S_IMODE(opened.st_mode) & 0o022
            or (exact_mode is not None and stat.S_IMODE(opened.st_mode) != exact_mode)
            or (opened.st_dev, opened.st_ino) != (info.st_dev, info.st_ino)
        ):
            os.close(fd)
            fd = -1
            raise ContractError(f"{label}-directory-changed-refused")
        return fd
    except ContractError:
        if "fd" in locals() and fd >= 0:
            os.close(fd)
        raise
    except OSError as error:
        if "fd" in locals() and fd >= 0:
            os.close(fd)
        raise ContractError(f"{label}-directory-refused") from error


def _new_child_dir(parent_fd: int, name: str, label: str) -> int:
    """Create and hold one fresh owner-only directory below a held parent."""

    if not name or "/" in name or name in {".", ".."}:
        raise ContractError(f"{label}-name-refused")
    try:
        os.mkdir(name, 0o700, dir_fd=parent_fd)
        os.fsync(parent_fd)
    except FileExistsError as error:
        raise ContractError(f"{label}-collision-refused") from error
    except OSError as error:
        raise ContractError(f"{label}-create-refused") from error
    child_fd = -1
    try:
        child_fd = _safe_child_dir(parent_fd, name, label, exact_mode=0o700)
        # The held descriptor is retained by the caller.  There is deliberately
        # no destructive cleanup if this post-create handoff fails: a pathname
        # identity check followed by rmdir/unlink can delete a replacement.
        info = os.fstat(child_fd)
        if (
            not stat.S_ISDIR(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) != 0o700
        ):
            raise ContractError(f"{label}-directory-identity-refused")
        os.fsync(parent_fd)
        return child_fd
    except BaseException as error:
        if child_fd >= 0:
            try:
                os.close(child_fd)
            except OSError:
                pass
        if isinstance(error, OSError):
            raise ContractError(f"{label}-create-refused") from error
        raise


def _ensure_child_dir(parent_fd: int, name: str, label: str) -> int:
    """Open an existing owner-only child or create it exactly once.

    The v7 shell runner starts from an authenticated empty root.  Older
    callers of the Python stage API may still pre-create Data/SKSE/Plugins;
    accepting both shapes keeps that API compatible while preserving the
    descriptor-relative no-follow checks.
    """
    try:
        os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
    except FileNotFoundError:
        return _new_child_dir(parent_fd, name, label)
    except OSError as error:
        raise ContractError(f"{label}-directory-refused") from error
    return _safe_child_dir(parent_fd, name, label, exact_mode=0o700)


def _source_descriptor(path: Path) -> tuple[int, os.stat_result]:
    if not _absolute_stable(path):
        raise ContractError("dll-source-path-refused")
    fd = -1
    try:
        before_path = os.lstat(path)
        if stat.S_ISLNK(before_path.st_mode):
            raise ContractError("dll-source-symlink-refused")
        fd = os.open(
            path,
            os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
        )
        before = os.fstat(fd)
    except OSError as error:
        if fd >= 0:
            os.close(fd)
        raise ContractError("dll-source-open-refused") from error
    if (
        not stat.S_ISREG(before.st_mode)
        or before.st_uid != os.getuid()
        or stat.S_IMODE(before.st_mode) & 0o022
        or not 1 <= before.st_size <= MAX_DLL_BYTES
        or not _same_source_identity(before, before_path)
    ):
        os.close(fd)
        fd = -1
        raise ContractError("dll-source-identity-refused")
    return fd, before


def _source_descriptor_bound(
    path: Path,
    label: str,
    *,
    maximum: int,
    expected_size: int | None = None,
) -> tuple[int, os.stat_result, int, os.stat_result]:
    """Open a source through its held canonical parent directory.

    The returned parent descriptor remains open for the whole copy.  That
    allows the caller to compare both the source directory and the source
    directory entry after bounded streaming, in addition to comparing the
    source file descriptor and pathname identity.
    """

    if not _absolute_stable(path):
        raise ContractError(f"{label}-path-refused")
    parent = path.parent
    parent_fd = -1
    source_fd = -1
    try:
        parent_before = os.lstat(parent)
        if (
            stat.S_ISLNK(parent_before.st_mode)
            or not stat.S_ISDIR(parent_before.st_mode)
            or parent.resolve(strict=False) != parent
        ):
            raise ContractError(f"{label}-parent-refused")
        parent_fd = os.open(
            parent,
            os.O_RDONLY
            | os.O_DIRECTORY
            | os.O_CLOEXEC
            | getattr(os, "O_NOFOLLOW", 0),
        )
        parent_held = os.fstat(parent_fd)
        if not _same_source_identity(parent_before, parent_held):
            raise ContractError(f"{label}-parent-changed-refused")
        before_path = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
        if (
            stat.S_ISLNK(before_path.st_mode)
            or not stat.S_ISREG(before_path.st_mode)
            or before_path.st_uid != os.getuid()
            or stat.S_IMODE(before_path.st_mode) & 0o022
            or not 1 <= before_path.st_size <= maximum
            or (expected_size is not None and before_path.st_size != expected_size)
        ):
            raise ContractError(f"{label}-identity-refused")
        source_fd = os.open(
            path.name,
            os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=parent_fd,
        )
        held = os.fstat(source_fd)
        path_held = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
        if (
            not stat.S_ISREG(held.st_mode)
            or held.st_uid != os.getuid()
            or stat.S_IMODE(held.st_mode) & 0o022
            or not 1 <= held.st_size <= maximum
            or (expected_size is not None and held.st_size != expected_size)
            or not _same_source_identity(before_path, held)
            or not _same_source_identity(before_path, path_held)
        ):
            raise ContractError(f"{label}-changed-refused")
        return source_fd, held, parent_fd, parent_before
    except ContractError:
        if source_fd >= 0:
            os.close(source_fd)
        if parent_fd >= 0:
            os.close(parent_fd)
        raise
    except OSError as error:
        if source_fd >= 0:
            os.close(source_fd)
        if parent_fd >= 0:
            os.close(parent_fd)
        raise ContractError(f"{label}-open-refused") from error


def _same_source_identity(left: os.stat_result, right: os.stat_result) -> bool:
    return (
        left.st_dev,
        left.st_ino,
        left.st_mode,
        left.st_size,
        left.st_mtime_ns,
        left.st_ctime_ns,
    ) == (
        right.st_dev,
        right.st_ino,
        right.st_mode,
        right.st_size,
        right.st_mtime_ns,
        right.st_ctime_ns,
    )


def _same_directory_identity(left: os.stat_result, right: os.stat_result) -> bool:
    """Compare directory identity without treating child-entry timestamps as replacement."""

    return (
        left.st_dev,
        left.st_ino,
        left.st_mode,
        left.st_uid,
    ) == (
        right.st_dev,
        right.st_ino,
        right.st_mode,
        right.st_uid,
    )


def _copy_exclusive(
    source: Path,
    destination_name: str,
    parent_fd: int,
    expected_hash: str,
    *,
    maximum: int = MAX_DLL_BYTES,
    expected_size: int | None = None,
    label: str = "dll",
) -> tuple[str, int, tuple[int, int]]:
    source_fd, before, source_parent_fd, source_parent_before = _source_descriptor_bound(
        source,
        label + "-source",
        maximum=maximum,
        expected_size=expected_size,
    )
    destination_fd = -1
    identity: tuple[int, int] | None = None
    digest = hashlib.sha256()
    copied = 0
    try:
        try:
            destination_fd = os.open(
                destination_name,
                os.O_RDWR
                | os.O_CREAT
                | os.O_EXCL
                | os.O_CLOEXEC
                | getattr(os, "O_NOFOLLOW", 0),
                0o600,
                dir_fd=parent_fd,
            )
            created_info = os.fstat(destination_fd)
            identity = (created_info.st_dev, created_info.st_ino)
        except OSError as error:
            raise ContractError(f"{label}-output-collision-refused") from error
        remaining = before.st_size
        os.lseek(source_fd, 0, os.SEEK_SET)
        while remaining:
            chunk = os.read(source_fd, min(READ_CHUNK_BYTES, remaining))
            if not chunk:
                raise ContractError(f"{label}-source-short-read")
            digest.update(chunk)
            view = memoryview(chunk)
            while view:
                count = os.write(destination_fd, view)
                if count <= 0:
                    raise ContractError(f"{label}-output-write-refused")
                view = view[count:]
            copied += len(chunk)
            remaining -= len(chunk)
        after = os.fstat(source_fd)
        path_after = os.stat(source.name, dir_fd=source_parent_fd, follow_symlinks=False)
        source_parent_after = os.fstat(source_parent_fd)
        source_parent_path_after = os.lstat(source.parent)
        if (
            not _same_source_identity(before, after)
            or not _same_source_identity(before, path_after)
            or not _same_source_identity(source_parent_before, source_parent_after)
            or not _same_source_identity(source_parent_before, source_parent_path_after)
        ):
            raise ContractError(f"{label}-source-changed-refused")
        observed = digest.hexdigest()
        if observed != expected_hash:
            raise ContractError(f"{label}-source-hash-refused")
        os.fsync(destination_fd)
        destination_after = os.fstat(destination_fd)
        if (
            not stat.S_ISREG(destination_after.st_mode)
            or destination_after.st_uid != os.getuid()
            or stat.S_IMODE(destination_after.st_mode) != 0o600
            or destination_after.st_size != before.st_size
            or (expected_size is not None and destination_after.st_size != expected_size)
        ):
            raise ContractError(f"{label}-output-size-refused")
        destination_digest = hashlib.sha256()
        remaining = destination_after.st_size
        os.lseek(destination_fd, 0, os.SEEK_SET)
        while remaining:
            chunk = os.read(destination_fd, min(READ_CHUNK_BYTES, remaining))
            if not chunk:
                raise ContractError(f"{label}-output-short-read")
            destination_digest.update(chunk)
            remaining -= len(chunk)
        destination_path_after = os.stat(
            destination_name, dir_fd=parent_fd, follow_symlinks=False
        )
        if (
            not _same_source_identity(destination_after, os.fstat(destination_fd))
            or not _same_source_identity(destination_after, destination_path_after)
            or destination_digest.hexdigest() != expected_hash
        ):
            raise ContractError(f"{label}-output-identity-refused")
        os.fsync(parent_fd)
        return observed, copied, identity  # type: ignore[return-value]
    except OSError as error:
        raise ContractError(f"{label}-output-write-refused") from error
    finally:
        try:
            os.close(source_fd)
        except OSError:
            pass
        try:
            os.close(source_parent_fd)
        except OSError:
            pass
        if destination_fd >= 0:
            try:
                os.close(destination_fd)
            except OSError:
                pass


def stage_private_steam_clients(
    home: Path,
    steamclient64: Path,
    steamclient64_sha256: str,
    steamclient32: Path,
    steamclient32_sha256: str,
    steamclient64_size: int | None = None,
    steamclient32_size: int | None = None,
) -> dict[str, Any]:
    """Stage exact Steam SDK clients into a fresh hermetic Proton HOME.

    Proton's normal ``run`` verb loads lsteamclient through
    ``$HOME/.steam/sdk{64,32}/steamclient.so``.  The native runner gives
    Proton a private HOME, so these two authenticated inputs are copied into
    that HOME with descriptor-relative, exclusive writes.  This function is
    intentionally independent of Wine/Proton and never executes either.
    """

    expected64 = _sha256(steamclient64_sha256)
    expected32 = _sha256(steamclient32_sha256)
    if (
        not isinstance(steamclient64_size, int)
        or not isinstance(steamclient32_size, int)
        or not 1 <= steamclient64_size <= MAX_STEAMCLIENT_BYTES
        or not 1 <= steamclient32_size <= MAX_STEAMCLIENT_BYTES
    ):
        raise ContractError("steamclient-stage-sizes-required")
    _, home_fd = _canonical_directory(home, "steamclient-home", exact_mode=0o700)
    home_info = os.fstat(home_fd)
    home_path_info = os.lstat(home)
    steam_fd = sdk64_fd = sdk32_fd = -1
    identity64: tuple[int, int] | None = None
    identity32: tuple[int, int] | None = None
    try:
        steam_fd = _new_child_dir(home_fd, ".steam", "steamclient-steam")
        sdk64_fd = _new_child_dir(steam_fd, "sdk64", "steamclient-sdk64")
        sdk32_fd = _new_child_dir(steam_fd, "sdk32", "steamclient-sdk32")
        _, size64, identity64 = _copy_exclusive(
            steamclient64,
            "steamclient.so",
            sdk64_fd,
            expected64,
            maximum=MAX_STEAMCLIENT_BYTES,
            expected_size=steamclient64_size,
            label="steamclient64",
        )
        _, size32, identity32 = _copy_exclusive(
            steamclient32,
            "steamclient.so",
            sdk32_fd,
            expected32,
            maximum=MAX_STEAMCLIENT_BYTES,
            expected_size=steamclient32_size,
            label="steamclient32",
        )
        _verify_directory_binding(home, home_fd, home_info, home_path_info, "steamclient-home")
        return {
            "status": "private-steamclient-staged-no-launch",
            "steamclient64_sha256": expected64,
            "steamclient64_size": size64,
            "steamclient64_identity": {
                "device": identity64[0],
                "inode": identity64[1],
            },
            "steamclient32_sha256": expected32,
            "steamclient32_size": size32,
            "steamclient32_identity": {
                "device": identity32[0],
                "inode": identity32[1],
            },
        }
    finally:
        for fd in (sdk32_fd, sdk64_fd, steam_fd):
            if fd >= 0:
                try:
                    os.close(fd)
                except OSError:
                    pass
        os.close(home_fd)


def validate_private_steam_clients(
    home: Path,
    steamclient64_sha256: str,
    steamclient32_sha256: str,
    steamclient64_size: int | None = None,
    steamclient32_size: int | None = None,
) -> dict[str, Any]:
    """Revalidate both staged SDK clients without exposing their paths."""

    expected64 = _sha256(steamclient64_sha256)
    expected32 = _sha256(steamclient32_sha256)
    if (
        not isinstance(steamclient64_size, int)
        or not isinstance(steamclient32_size, int)
        or not 1 <= steamclient64_size <= MAX_STEAMCLIENT_BYTES
        or not 1 <= steamclient32_size <= MAX_STEAMCLIENT_BYTES
    ):
        raise ContractError("steamclient-validation-sizes-required")
    _, home_fd = _canonical_directory(home, "steamclient-home", exact_mode=0o700)
    home_info = os.fstat(home_fd)
    home_path_info = os.lstat(home)
    steam_fd = sdk64_fd = sdk32_fd = -1
    try:
        steam_fd = _safe_child_dir(home_fd, ".steam", "steamclient-steam", exact_mode=0o700)
        steam_info = os.fstat(steam_fd)
        _verify_directory_binding(home / ".steam", steam_fd, steam_info, os.lstat(home / ".steam"), "steamclient-steam")
        sdk64_fd = _safe_child_dir(steam_fd, "sdk64", "steamclient-sdk64", exact_mode=0o700)
        sdk32_fd = _safe_child_dir(steam_fd, "sdk32", "steamclient-sdk32", exact_mode=0o700)
        sdk64_info = os.fstat(sdk64_fd)
        sdk32_info = os.fstat(sdk32_fd)
        _verify_directory_binding(home / ".steam" / "sdk64", sdk64_fd, sdk64_info, os.lstat(home / ".steam" / "sdk64"), "steamclient-sdk64")
        _verify_directory_binding(home / ".steam" / "sdk32", sdk32_fd, sdk32_info, os.lstat(home / ".steam" / "sdk32"), "steamclient-sdk32")
        result = {
            "status": "private-steamclient-ready-no-launch",
            "steamclient64": _validate_child_digest(
                sdk64_fd,
                "steamclient.so",
                expected64,
                steamclient64_size,
                "steamclient64",
            ),
            "steamclient32": _validate_child_digest(
                sdk32_fd,
                "steamclient.so",
                expected32,
                steamclient32_size,
                "steamclient32",
            ),
        }
        _verify_directory_binding(home, home_fd, home_info, home_path_info, "steamclient-home")
        return result
    finally:
        for fd in (sdk32_fd, sdk64_fd, steam_fd):
            if fd >= 0:
                os.close(fd)
        os.close(home_fd)


def _metadata(
    status: str,
    artifact: Any,
    dll_hash: str | None = None,
    dll_size: int | None = None,
) -> dict[str, Any]:
    asset_metadata = _validated_asset_metadata()
    metadata = {
        "schema": 3,
        "event": EVENT,
        "status": status,
        "contract": CONTRACT,
        "fixture_sha256": artifact.metadata["semantic_fixture_sha256"],
        "artifact_id": contract.ARTIFACT_ID,
        "artifact_sha256": artifact.metadata["artifact_sha256"],
        "artifact_size": artifact.metadata["artifact_size"],
        "generator_id": contract.GENERATOR_ID,
        "plugin_name": ESP_NAME,
        "runtime_version_requirement": "1.6.1170.0",
        "case_count": artifact.metadata["case_count"],
        "query_point_count": sum(
            len(item["query_points"]) for item in artifact.metadata["mapping"]
        ),
        "record_count": artifact.metadata["record_count"],
        "native_execution": False,
        "launch_performed": False,
        "production_sampler_changed": False,
        "assets": asset_metadata,
    }
    if dll_hash is not None:
        metadata["dll_sha256"] = dll_hash
        metadata["dll_size"] = dll_size
    return metadata


def _validated_asset_metadata() -> dict[str, dict[str, object]]:
    """Rebuild and parse every synthetic asset at each identity boundary."""
    result: dict[str, dict[str, object]] = {}
    for label, payload in assets.build_all().items():
        parsed = assets.validate_asset(payload, label)
        expected = contract.ASSET_METADATA[label]
        if (
            parsed["relative_path"] != contract.TX00_PATHS[label]
            or parsed["size"] != expected["size"]
            or parsed["sha256"] != expected["sha256"]
            or parsed["format"] != "BC1/DXT1"
            or parsed["width"] != 4
            or parsed["height"] != 4
        ):
            raise ContractError(f"asset-{label.lower()}-identity-refused")
        result[label] = {
            "relative_path": parsed["relative_path"],
            "size": parsed["size"],
            "sha256": parsed["sha256"],
            "format": parsed["format"],
            "width": parsed["width"],
            "height": parsed["height"],
            "mode": "0600",
        }
    if set(result) != set(contract.ASSET_METADATA):
        raise ContractError("asset-labels-refused")
    return result


def _canonical_regular(
    path: Path,
    label: str,
    maximum: int = MAX_DLL_BYTES,
    owner_uid: int | None = None,
    require_executable: bool = False,
    expected_mode: int | None = None,
) -> tuple[int, os.stat_result]:
    """Open one canonical owner-held regular file without following links."""

    if not _absolute_stable(path):
        raise ContractError(f"{label}-path-refused")
    if owner_uid is None:
        owner_uid = os.getuid()
    fd = -1
    try:
        before_path = os.lstat(path)
        if (
            stat.S_ISLNK(before_path.st_mode)
            or not stat.S_ISREG(before_path.st_mode)
            or before_path.st_uid != owner_uid
            or stat.S_IMODE(before_path.st_mode) & 0o022
            or (require_executable and not before_path.st_mode & 0o111)
            or (expected_mode is not None and stat.S_IMODE(before_path.st_mode) != expected_mode)
            or not 1 <= before_path.st_size <= maximum
        ):
            raise ContractError(f"{label}-identity-refused")
        fd = os.open(
            path,
            os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
        )
        held = os.fstat(fd)
    except ContractError:
        if fd >= 0:
            os.close(fd)
        raise
    except OSError as error:
        if fd >= 0:
            os.close(fd)
        raise ContractError(f"{label}-open-refused") from error
    if not _same_source_identity(held, before_path) or held.st_uid != owner_uid:
        os.close(fd)
        fd = -1
        raise ContractError(f"{label}-changed-refused")
    return fd, held


def _read_held_digest(fd: int, info: os.stat_result, expected: str, label: str) -> int:
    """Hash a descriptor and prove the pathname/descriptor stayed unchanged."""

    digest = hashlib.sha256()
    remaining = info.st_size
    try:
        os.lseek(fd, 0, os.SEEK_SET)
        while remaining:
            chunk = os.read(fd, min(READ_CHUNK_BYTES, remaining))
            if not chunk:
                raise ContractError(f"{label}-short-read")
            digest.update(chunk)
            remaining -= len(chunk)
        after = os.fstat(fd)
        if not _same_source_identity(info, after) or digest.hexdigest() != expected:
            raise ContractError(f"{label}-hash-refused")
        return info.st_size
    except OSError as error:
        raise ContractError(f"{label}-read-refused") from error


def _verify_path_identity(path: Path, info: os.stat_result, label: str) -> None:
    """Prove a held descriptor still names the same canonical path."""

    try:
        current = os.lstat(path)
    except OSError as error:
        raise ContractError(f"{label}-path-changed-refused") from error
    if stat.S_ISLNK(current.st_mode) or not _same_source_identity(info, current):
        raise ContractError(f"{label}-path-changed-refused")


def _validate_regular_digest(
    path: Path,
    expected: str,
    label: str,
    *,
    owner_uid: int | None = None,
    maximum: int = MAX_DLL_BYTES,
    require_executable: bool = False,
    expected_size: int | None = None,
    expected_mode: int | None = None,
) -> dict[str, int | str]:
    """Hash one canonical regular file while retaining descriptor/path identity."""

    expected = _sha256(expected)
    if expected_size is not None and (
        not isinstance(expected_size, int) or not 1 <= expected_size <= maximum
    ):
        raise ContractError(f"{label}-size-refused")
    try:
        parent_before = os.lstat(path.parent)
    except OSError as error:
        raise ContractError(f"{label}-parent-refused") from error
    if (
        stat.S_ISLNK(parent_before.st_mode)
        or not stat.S_ISDIR(parent_before.st_mode)
        or not _absolute_stable(path.parent)
    ):
        raise ContractError(f"{label}-parent-refused")
    fd, info = _canonical_regular(
        path, label, maximum, owner_uid, require_executable, expected_mode
    )
    try:
        if expected_size is not None and info.st_size != expected_size:
            raise ContractError(f"{label}-size-refused")
        size = _read_held_digest(fd, info, expected, label)
        _verify_path_identity(path, info, label)
        try:
            parent_after = os.lstat(path.parent)
        except OSError as error:
            raise ContractError(f"{label}-parent-changed-refused") from error
        if not _same_source_identity(parent_before, parent_after):
            raise ContractError(f"{label}-parent-changed-refused")
        return {"sha256": expected, "size": size}
    finally:
        os.close(fd)


def _validate_overlay_executable(
    overlay_path: Path,
    game_root: Path,
    name: str,
    expected: str,
) -> dict[str, int | str]:
    """Validate an overlay executable, including the runner's source link form."""

    if (
        not _absolute_stable(overlay_path)
        or not _absolute_stable(overlay_path.parent)
        or overlay_path.name in {"", ".", ".."}
    ):
        raise ContractError("staged-executable-path-refused")
    try:
        overlay_before = os.lstat(overlay_path)
    except OSError as error:
        raise ContractError("staged-executable-missing") from error
    if stat.S_ISLNK(overlay_before.st_mode):
        try:
            target = overlay_path.resolve(strict=True)
            source = (game_root / name).resolve(strict=True)
        except OSError as error:
            raise ContractError("staged-executable-link-refused") from error
        if target != source:
            raise ContractError("staged-executable-link-refused")
        result = _validate_regular_digest(source, expected, "staged-" + name.replace(".", "-"), maximum=512 * 1024 * 1024)
    else:
        result = _validate_regular_digest(overlay_path, expected, "staged-" + name.replace(".", "-"), maximum=512 * 1024 * 1024)
    try:
        overlay_after = os.lstat(overlay_path)
    except OSError as error:
        raise ContractError("staged-executable-path-changed-refused") from error
    if not _same_source_identity(overlay_before, overlay_after):
        raise ContractError("staged-executable-path-changed-refused")
    if stat.S_ISLNK(overlay_after.st_mode) != stat.S_ISLNK(overlay_before.st_mode):
        raise ContractError("staged-executable-path-changed-refused")
    result = dict(result)
    result["resolution"] = "controlled-source-link" if stat.S_ISLNK(overlay_before.st_mode) else "private-copy"
    return result


def _canonical_directory(
    path: Path,
    label: str,
    *,
    exact_mode: int | None = None,
) -> tuple[Path, int]:
    if not _absolute_stable(path):
        raise ContractError(f"{label}-path-refused")
    fd = -1
    try:
        descriptor_root = _DESCRIPTOR_ROOT_EXACT.fullmatch(str(path))
        before = os.stat(path) if descriptor_root else os.lstat(path)
        if (
            stat.S_ISLNK(before.st_mode)
            or not stat.S_ISDIR(before.st_mode)
            or before.st_uid != os.getuid()
            or stat.S_IMODE(before.st_mode) & 0o022
            or (exact_mode is not None and stat.S_IMODE(before.st_mode) != exact_mode)
        ):
            raise ContractError(f"{label}-directory-refused")
        flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC
        if not descriptor_root:
            flags |= getattr(os, "O_NOFOLLOW", 0)
        fd = os.open(path, flags)
        opened = os.fstat(fd)
    except ContractError:
        if fd >= 0:
            os.close(fd)
        raise
    except OSError as error:
        if fd >= 0:
            os.close(fd)
        raise ContractError(f"{label}-directory-open-refused") from error
    if (
        not stat.S_ISDIR(opened.st_mode)
        or opened.st_uid != os.getuid()
        or stat.S_IMODE(opened.st_mode) & 0o022
        or (exact_mode is not None and stat.S_IMODE(opened.st_mode) != exact_mode)
        or (opened.st_dev, opened.st_ino) != (before.st_dev, before.st_ino)
    ):
        os.close(fd)
        fd = -1
        raise ContractError(f"{label}-directory-changed-refused")
    return path, fd


def _verify_directory_binding(
    path: Path,
    fd: int,
    held: os.stat_result,
    path_before: os.stat_result,
    label: str,
) -> None:
    """Require a held directory and its canonical pathname to remain identical."""

    try:
        current_fd = os.fstat(fd)
        current_path = os.lstat(path)
    except OSError as error:
        raise ContractError(f"{label}-directory-changed-refused") from error
    if (
        not _same_directory_identity(held, current_fd)
        or not _same_directory_identity(path_before, current_path)
        or stat.S_ISLNK(current_path.st_mode)
    ):
        raise ContractError(f"{label}-directory-changed-refused")


def _validate_child_digest(
    parent_fd: int,
    name: str,
    expected: str,
    expected_size: int,
    label: str,
) -> dict[str, int | str | dict[str, int]]:
    """Validate one owner-only regular file through a held parent descriptor."""

    expected = _sha256(expected)
    if not isinstance(expected_size, int) or not 1 <= expected_size <= MAX_STEAMCLIENT_BYTES:
        raise ContractError(f"{label}-size-refused")
    fd = -1
    try:
        before_path = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        if (
            stat.S_ISLNK(before_path.st_mode)
            or not stat.S_ISREG(before_path.st_mode)
            or before_path.st_uid != os.getuid()
            or stat.S_IMODE(before_path.st_mode) != 0o600
            or before_path.st_size != expected_size
        ):
            raise ContractError(f"{label}-identity-refused")
        fd = os.open(
            name,
            os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=parent_fd,
        )
        held = os.fstat(fd)
        if not _same_source_identity(before_path, held):
            raise ContractError(f"{label}-changed-refused")
        size = _read_held_digest(fd, held, expected, label)
        after_path = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        after_fd = os.fstat(fd)
        if (
            not _same_source_identity(held, after_fd)
            or not _same_source_identity(held, after_path)
            or after_fd.st_size != expected_size
        ):
            raise ContractError(f"{label}-changed-refused")
        return {
            "sha256": expected,
            "size": size,
            "identity": {"device": held.st_dev, "inode": held.st_ino},
        }
    except OSError as error:
        raise ContractError(f"{label}-read-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)


def validate_input_identities(
    game_root: Path,
    game_exe_sha256: str,
    loader_sha256: str,
    dll: Path,
    dll_sha256: str,
    address_library: Path,
    address_library_sha256: str,
) -> dict[str, Any]:
    """Admit the complete immutable input set without launching anything."""

    game_root, game_fd = _canonical_directory(game_root, "game-root")
    values: dict[str, Any] = {}
    try:
        for name, expected, label in (
            ("SkyrimSE.exe", game_exe_sha256, "game-exe"),
            ("skse64_loader.exe", loader_sha256, "skse-loader"),
        ):
            expected = _sha256(expected)
            fd, info = _canonical_regular(game_root / name, label, 512 * 1024 * 1024)
            try:
                size = _read_held_digest(fd, info, expected, label)
            finally:
                os.close(fd)
            values[label.replace("-", "_")] = {"sha256": expected, "size": size}
        for path, expected, label in (
            (dll, dll_sha256, "grass-oracle-dll"),
            (address_library, address_library_sha256, "address-library"),
        ):
            expected = _sha256(expected)
            fd, info = _canonical_regular(path, label, 512 * 1024 * 1024)
            try:
                size = _read_held_digest(fd, info, expected, label)
            finally:
                os.close(fd)
            values[label.replace("-", "_")] = {"sha256": expected, "size": size}
        _, data_fd = _canonical_directory(game_root / "Data", "game-data")
        os.close(data_fd)
    except OSError as error:
        raise ContractError("game-data-directory-refused") from error
    finally:
        os.close(game_fd)
    values["game_root"] = "held-canonical"
    return values


def environment_contract(run_id: str) -> dict[str, str]:
    """Return the exact path-free environment accepted by the native probe."""

    if not isinstance(run_id, str) or ROLE_PATTERN.fullmatch(run_id) is None:
        raise ContractError("land-role-refused")
    return {
        "GRASS_ORACLE_MODE": "land-texture-v7",
        "GRASS_ORACLE_LAND_TEXTURE_MANIFEST_SHA256": contract.SEMANTIC_FIXTURE_SHA256,
        "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_ID": contract.ARTIFACT_ID,
        "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SHA256": contract.ARTIFACT_SHA256,
        "GRASS_ORACLE_LAND_TEXTURE_ARTIFACT_SIZE": str(contract.ARTIFACT_SIZE),
        "GRASS_ORACLE_LAND_TEXTURE_CONTRACT": CONTRACT,
        "GRASS_ORACLE_LAND_TEXTURE_PLUGIN": contract.PLUGIN_NAME,
        "GRASS_ORACLE_LAND_TEXTURE_ROLE": run_id,
        "GRASS_ORACLE_LAND_TEXTURE_RUN_ID": run_id,
    }


def environment_contract_lines(run_id: str) -> list[str]:
    """Return the exact authenticated child environment as KEY=VALUE lines.

    The shell lifecycle consumes this projection instead of maintaining a
    second hand-written list of v7 identity fields.  Sorting is only a
    serialization detail; the mapping itself is the same object exposed to
    Python callers and checked by the native admission gate.
    """
    values = environment_contract(run_id)
    return [f"{key}={values[key]}" for key in sorted(values)]


def activation_contents() -> bytes:
    """Exact dedicated-prefix activation list, in first-to-last load order."""

    return ("".join(f"*{name}\n" for name in ACTIVATION_PLUGINS)).encode("ascii")


def validate_staged_overlay(
    overlay: Path,
    game_root: Path,
    prefix_pfx: Path,
    activation_file: Path,
    game_exe_sha256: str,
    loader_sha256: str,
    plugin_sha256: str,
    dll_sha256: str,
    address_library_sha256: str,
    profile_attestor: Path,
    profile_attestor_sha256: str,
    headless_launcher: Path,
    headless_launcher_sha256: str,
    gamescope: Path,
    gamescope_sha256: str,
) -> dict[str, Any]:
    """Revalidate the complete staged launch surface without executing it.

    Every file is opened with no-follow semantics, hashed through a held
    descriptor, and compared with a fresh lstat after hashing.  The returned
    record intentionally contains no paths, FormIDs, or private runtime
    identifiers.
    """

    overlay, overlay_fd = _canonical_directory(overlay, "staged-overlay")
    game_root, game_fd = _canonical_directory(game_root, "staged-game-root")
    prefix_pfx, prefix_fd = _canonical_directory(prefix_pfx, "staged-prefix")
    activation_file = Path(activation_file)
    try:
        data, data_fd = _canonical_directory(overlay / "Data", "staged-data")
        skse, skse_fd = _canonical_directory(data / "SKSE", "staged-skse")
        plugins, plugins_fd = _canonical_directory(
            skse / "Plugins", "staged-plugins"
        )
        try:
            checked: dict[str, Any] = {
                "game_exe": _validate_overlay_executable(
                    overlay / "SkyrimSE.exe", game_root, "SkyrimSE.exe", game_exe_sha256
                ),
                "skse_loader": _validate_overlay_executable(
                    overlay / "skse64_loader.exe", game_root, "skse64_loader.exe", loader_sha256
                ),
                "fixture": _validate_regular_digest(
                    data / ESP_NAME, plugin_sha256, "staged-fixture", maximum=MAX_DLL_BYTES,
                    expected_mode=0o600,
                ),
                "grass_oracle_dll": _validate_regular_digest(
                    plugins / DLL_NAME, dll_sha256, "staged-grass-oracle-dll",
                    expected_mode=0o600,
                ),
                "address_library": _validate_regular_digest(
                    plugins / "versionlib-1-6-1170-0.bin",
                    address_library_sha256,
                    "staged-address-library",
                    expected_mode=0o600,
                ),
            }
            # TX00 values resolve relative to Data.  Validate their complete
            # project-owned tree at every launch-surface checkpoint, including
            # immediately before any future child process.
            checked["assets"] = validate_staged_assets(data)
            if activation_file.name != ACTIVATION_NAME:
                raise ContractError("staged-activation-name-refused")
            expected_activation = (
                prefix_pfx
                / ACTIVATION_RELATIVE
            )
            if activation_file != expected_activation:
                raise ContractError("staged-activation-location-refused")
            activation_relative = _activation_relative(prefix_pfx, activation_file)
            activation_parent, activation_parent_fd = _canonical_directory(
                activation_file.parent, "staged-activation-parent"
            )
            try:
                activation_record = _validate_regular_digest(
                    activation_file,
                    hashlib.sha256(activation_contents()).hexdigest(),
                    "staged-activation",
                    maximum=MAX_METADATA_BYTES,
                    expected_mode=0o600,
                )
                activation_fd, _ = _canonical_regular(
                    activation_file, "staged-activation-content", MAX_METADATA_BYTES,
                    expected_mode=0o600,
                )
                try:
                    payload = os.read(activation_fd, MAX_METADATA_BYTES + 1)
                finally:
                    os.close(activation_fd)
                if payload != activation_contents():
                    raise ContractError("staged-activation-content-refused")
            finally:
                os.close(activation_parent_fd)
            checked["activation"] = activation_record
        finally:
            for fd in (plugins_fd, skse_fd, data_fd):
                os.close(fd)

        checked["profile_attestor"] = _validate_regular_digest(
            profile_attestor,
            profile_attestor_sha256,
            "staged-profile-attestor",
            maximum=MAX_METADATA_BYTES * 128,
            expected_mode=0o755,
        )
        checked["headless_launcher"] = _validate_regular_digest(
            headless_launcher,
            headless_launcher_sha256,
            "staged-headless-launcher",
            maximum=MAX_METADATA_BYTES * 128,
            expected_mode=0o644,
        )
        checked["gamescope"] = _validate_regular_digest(
            gamescope,
            gamescope_sha256,
            "staged-gamescope",
            owner_uid=0,
            maximum=512 * 1024 * 1024,
            require_executable=True,
            expected_mode=0o755,
        )
        return {
            "status": "staged-launch-surface-ready-no-launch",
            "paths_canonical": True,
            "activation_method": ACTIVATION_METHOD,
            "files": checked,
        }
    finally:
        os.close(game_fd)
        os.close(prefix_fd)
        os.close(overlay_fd)


def _write_exclusive(parent_fd: int, name: str, payload: bytes, label: str) -> tuple[int, int]:
    if not name or "/" in name or name in {".", ".."}:
        raise ContractError(f"{label}-name-refused")
    fd = -1
    try:
        fd = os.open(
            name,
            os.O_WRONLY
            | os.O_CREAT
            | os.O_EXCL
            | os.O_CLOEXEC
            | getattr(os, "O_NOFOLLOW", 0),
            0o600,
            dir_fd=parent_fd,
        )
        info = os.fstat(fd)
        identity = (info.st_dev, info.st_ino)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise ContractError(f"{label}-write-refused")
            view = view[count:]
        os.fsync(fd)
        info = os.fstat(fd)
        if (
            not stat.S_ISREG(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) != 0o600
            or info.st_size != len(payload)
        ):
            raise ContractError(f"{label}-identity-refused")
        return identity
    except FileExistsError as error:
        raise ContractError(f"{label}-collision-refused") from error
    except OSError as error:
        raise ContractError(f"{label}-write-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)


def _stage_assets(data_fd: int) -> dict[str, dict[str, object]]:
    """Create the exact project-owned TX00 asset tree below a held Data fd."""
    generated = assets.build_all()
    textures_fd = ogc_fd = -1
    identities: dict[str, dict[str, object]] = {}
    try:
        textures_fd = _ensure_child_dir(data_fd, "textures", "asset-textures")
        ogc_fd = _ensure_child_dir(textures_fd, "ogc", "asset-ogc")
        for label, payload in generated.items():
            metadata = assets.validate_asset(payload, label)
            name = Path(ASSET_RELATIVE_PATHS[label]).name
            identity = _write_exclusive(ogc_fd, name, payload, f"asset-{label.lower()}")
            identities[label] = {
                "relative_path": assets.ASSET_PATHS[label],
                "size": metadata["size"],
                "sha256": metadata["sha256"],
                "identity": {"device": identity[0], "inode": identity[1]},
            }
        return identities
    finally:
        for fd in (ogc_fd, textures_fd):
            if fd >= 0:
                os.close(fd)


def _read_held_bytes(fd: int, info: os.stat_result, label: str) -> bytes:
    if info.st_size > MAX_METADATA_BYTES * 128:
        raise ContractError(f"{label}-size-refused")
    chunks: list[bytes] = []
    remaining = info.st_size
    try:
        os.lseek(fd, 0, os.SEEK_SET)
        while remaining:
            chunk = os.read(fd, min(READ_CHUNK_BYTES, remaining))
            if not chunk:
                raise ContractError(f"{label}-short-read")
            chunks.append(chunk)
            remaining -= len(chunk)
        if not _same_source_identity(info, os.fstat(fd)):
            raise ContractError(f"{label}-changed-refused")
    except OSError as error:
        raise ContractError(f"{label}-read-refused") from error
    return b"".join(chunks)


def validate_staged_assets(data: Path) -> dict[str, dict[str, object]]:
    """Revalidate all three TX00 files and reject missing/extra tree entries."""
    data, data_fd = _canonical_directory(data, "asset-data")
    textures_fd = ogc_fd = -1
    try:
        _, textures_fd = _canonical_directory(data / "textures", "asset-textures", exact_mode=0o700)
        _, ogc_fd = _canonical_directory(data / "textures" / "ogc", "asset-ogc", exact_mode=0o700)
        expected_names = {Path(path).name for path in ASSET_RELATIVE_PATHS.values()}
        try:
            actual_names = set(os.listdir(data / "textures" / "ogc"))
        except OSError as error:
            raise ContractError("asset-directory-read-refused") from error
        if actual_names != expected_names:
            raise ContractError("asset-directory-members-refused")
        result: dict[str, dict[str, object]] = {}
        for label, relative in ASSET_RELATIVE_PATHS.items():
            path = data / relative
            expected = {
                **contract.ASSET_METADATA[label],
                "relative_path": assets.ASSET_PATHS[label],
                "format": "BC1/DXT1", "width": 4, "height": 4,
            }
            digest_info = _validate_regular_digest(
                path, expected["sha256"], f"asset-{label.lower()}",
                maximum=assets.MAX_DDS_BYTES, expected_size=expected["size"],
                expected_mode=0o600)
            fd, info = _canonical_regular(
                path, f"asset-{label.lower()}-parse", assets.MAX_DDS_BYTES,
                expected_mode=0o600)
            try:
                payload = _read_held_bytes(fd, info, f"asset-{label.lower()}-parse")
            finally:
                os.close(fd)
            parsed = assets.validate_asset(payload, label)
            if parsed["sha256"] != expected["sha256"]:
                raise ContractError(f"asset-{label.lower()}-hash-refused")
            result[label] = {**expected, **digest_info, "mode": "0600"}
        return result
    finally:
        for fd in (ogc_fd, textures_fd, data_fd):
            if fd >= 0:
                os.close(fd)


def validate_v7_overlay(
    overlay: Path,
    dll_hash: str,
    address_library_hash: str,
) -> dict[str, Any]:
    """Validate the complete v7 overlay without opening a runtime process."""
    overlay, overlay_fd = _canonical_directory(overlay, "v7-overlay")
    data_fd = skse_fd = plugins_fd = -1
    try:
        data, data_fd = _canonical_directory(overlay / "Data", "v7-overlay-data", exact_mode=0o700)
        _, skse_fd = _canonical_directory(data / "SKSE", "v7-overlay-skse", exact_mode=0o700)
        _, plugins_fd = _canonical_directory(data / "SKSE" / "Plugins", "v7-overlay-plugins", exact_mode=0o700)
        try:
            if set(os.listdir(data)) != {ESP_NAME, "SKSE", "textures"}:
                raise ContractError("v7-overlay-data-members-refused")
            if set(os.listdir(data / "SKSE")) != {"Plugins"}:
                raise ContractError("v7-overlay-skse-members-refused")
            if set(os.listdir(data / "SKSE" / "Plugins")) != {
                DLL_NAME, "versionlib-1-6-1170-0.bin"
            }:
                raise ContractError("v7-overlay-plugin-members-refused")
        except OSError as error:
            raise ContractError("v7-overlay-members-read-refused") from error
        assets_result = validate_staged_assets(data)
        fixture_result = _validate_regular_digest(
            data / ESP_NAME, contract.ARTIFACT_SHA256, "v7-overlay-fixture",
            maximum=MAX_DLL_BYTES, expected_size=contract.ARTIFACT_SIZE,
            expected_mode=0o600)
        dll_result = _validate_regular_digest(
            data / "SKSE" / "Plugins" / DLL_NAME, dll_hash,
            "v7-overlay-dll", maximum=MAX_DLL_BYTES, expected_mode=0o600)
        address_result = _validate_regular_digest(
            data / "SKSE" / "Plugins" / "versionlib-1-6-1170-0.bin",
            address_library_hash, "v7-overlay-address-library",
            maximum=MAX_STEAMCLIENT_BYTES, expected_mode=0o600)
        return {
            "status": "v7-overlay-validated-no-launch",
            "fixture": fixture_result,
            "assets": assets_result,
            "dll": dll_result,
            "address_library": address_result,
        }
    finally:
        for fd in (plugins_fd, skse_fd, data_fd, overlay_fd):
            if fd >= 0:
                os.close(fd)


def stage_activation_file(path: Path) -> dict[str, Any]:
    """Write an exact activation file into a caller-created private directory."""

    if path.name != ACTIVATION_NAME:
        raise ContractError("activation-name-refused")
    parent, parent_fd = _canonical_directory(path.parent, "activation-parent")
    try:
        identity = _write_exclusive(parent_fd, path.name, activation_contents(), "activation")
    finally:
        os.close(parent_fd)
    return {
        "method": ACTIVATION_METHOD,
        "enabled_plugins": list(ACTIVATION_PLUGINS),
        "size": len(activation_contents()),
        "identity": {"device": identity[0], "inode": identity[1]},
    }


def stage_fixture(destination: Path) -> dict[str, Any]:
    """Add only the generated ESP to a pre-created direct Data overlay."""

    artifact = generator.build_fixture()
    _, parent_fd = _safe_parent(destination)
    data_fd = -1
    identity: tuple[int, int] | None = None
    try:
        data_fd = _safe_child_dir(parent_fd, "Data", "fixture-data")
        identity = _write_exclusive(
            data_fd, ESP_NAME, artifact.bytes, "fixture-plugin"
        )
        _stage_assets(data_fd)
        asset_check = validate_staged_assets(destination / "Data")
        fixture_check = _validate_regular_digest(
            destination / "Data" / ESP_NAME, artifact.metadata["artifact_sha256"],
            "staged-fixture", maximum=MAX_DLL_BYTES, expected_mode=0o600)
        return {
            "status": "fixture-staged-no-launch",
            "event": EVENT,
            "artifact_id": contract.ARTIFACT_ID,
            "artifact_sha256": artifact.metadata["artifact_sha256"],
            "artifact_size": artifact.metadata["artifact_size"],
            "plugin_name": ESP_NAME,
            "identity": {"device": identity[0], "inode": identity[1]},
            "fixture": fixture_check,
            "assets": asset_check,
        }
    finally:
        if data_fd >= 0:
            os.close(data_fd)
        os.close(parent_fd)


def hold_log(source: Path, destination: Path) -> dict[str, Any]:
    """Copy one bounded native log to a fresh private capture file."""

    source_fd, source_info = _canonical_regular(source, "native-log", MAX_LOG_BYTES)
    _, parent_fd = _canonical_directory(destination.parent, "log-destination")
    try:
        digest = hashlib.sha256()
        remaining = source_info.st_size
        try:
            os.lseek(source_fd, 0, os.SEEK_SET)
            chunks: list[bytes] = []
            while remaining:
                chunk = os.read(source_fd, min(READ_CHUNK_BYTES, remaining))
                if not chunk:
                    raise ContractError("native-log-short-read")
                digest.update(chunk)
                chunks.append(chunk)
                remaining -= len(chunk)
            if not _same_source_identity(source_info, os.fstat(source_fd)):
                raise ContractError("native-log-changed-refused")
            payload = b"".join(chunks)
            identity = _write_exclusive(parent_fd, destination.name, payload, "native-log")
        except OSError as error:
            raise ContractError("native-log-read-refused") from error
    finally:
        os.close(source_fd)
        os.close(parent_fd)
    return {"status": "held-private-no-launch", "size": len(payload), "sha256": digest.hexdigest()}


def preflight(dll: Path | None, expected_hash: str | None) -> dict[str, Any]:
    artifact = generator.build_fixture()
    if (dll is None) != (expected_hash is None):
        raise ContractError("dll-preflight-pair-refused")
    if dll is None:
        return _metadata("preflight-fixture-only", artifact)
    expected = _sha256(expected_hash)
    source_fd, info = _source_descriptor(dll)
    digest = hashlib.sha256()
    try:
        remaining = info.st_size
        while remaining:
            chunk = os.read(source_fd, min(READ_CHUNK_BYTES, remaining))
            if not chunk:
                raise ContractError("dll-source-short-read")
            digest.update(chunk)
            remaining -= len(chunk)
        after = os.fstat(source_fd)
        path_after = os.lstat(dll)
        if not _same_source_identity(info, after) or not _same_source_identity(info, path_after):
            raise ContractError("dll-source-changed-refused")
        if digest.hexdigest() != expected:
            raise ContractError("dll-source-hash-refused")
    except OSError as error:
        raise ContractError("dll-source-read-refused") from error
    finally:
        os.close(source_fd)
    return _metadata("preflight-ready-no-launch", artifact, expected, info.st_size)


def stage(
    destination: Path,
    dll: Path,
    expected_hash: str,
    activation_file: Path | None = None,
    address_library: Path | None = None,
    address_library_hash: str | None = None,
) -> dict[str, Any]:
    expected = _sha256(expected_hash)
    if (address_library is None) != (address_library_hash is None):
        raise ContractError("address-library-stage-pair-refused")
    expected_address = (
        _sha256(address_library_hash) if address_library_hash is not None else None
    )
    artifact = generator.build_fixture()
    _, parent_fd = _safe_parent(destination)
    data_fd = -1
    skse_fd = -1
    plugins_fd = -1
    activation_parent_fd = -1
    try:
        # A stage is a directly usable, pre-created Data overlay. Requiring
        # these directories to exist avoids recursive creation and keeps every
        # output descriptor-relative to an owner-only directory held by us.
        data_fd = _ensure_child_dir(parent_fd, "Data", "stage-data")
        skse_fd = _ensure_child_dir(data_fd, "SKSE", "stage-skse")
        plugins_fd = _ensure_child_dir(skse_fd, "Plugins", "stage-plugins")

        # Build the plugin into the held Data directory. The generator's bytes
        # are bound to the immutable v5 fixture and v7 probe identity; this write remains exclusive. Partial
        # owner-only output is retained on failure because pathname cleanup is
        # not race-safe.
        plugin_name = ESP_NAME
        plugin_fd = -1
        try:
            plugin_fd = os.open(
                plugin_name,
                os.O_WRONLY
                | os.O_CREAT
                | os.O_EXCL
                | os.O_CLOEXEC
                | getattr(os, "O_NOFOLLOW", 0),
                0o600,
                dir_fd=data_fd,
            )
            view = memoryview(artifact.bytes)
            while view:
                count = os.write(plugin_fd, view)
                if count <= 0:
                    raise ContractError("stage-plugin-write-refused")
                view = view[count:]
            os.fsync(plugin_fd)
            os.close(plugin_fd)
            plugin_fd = -1
        except OSError as error:
            raise ContractError("stage-plugin-collision-refused") from error
        finally:
            if plugin_fd >= 0:
                try:
                    os.close(plugin_fd)
                except OSError:
                    pass
        _stage_assets(data_fd)
        observed, size, _ = _copy_exclusive(
            dll, DLL_NAME, plugins_fd, expected
        )
        address_size: int | None = None
        if address_library is not None and expected_address is not None:
            _, address_size, _ = _copy_exclusive(
                address_library,
                "versionlib-1-6-1170-0.bin",
                plugins_fd,
                expected_address,
            )
        if activation_file is not None:
            activation_parent, activation_parent_fd = _canonical_directory(
                activation_file.parent, "activation-parent"
            )
            if activation_file.name != ACTIVATION_NAME:
                raise ContractError("activation-name-refused")
            _write_exclusive(
                activation_parent_fd,
                activation_file.name,
                activation_contents(),
                "activation",
            )
        result = _metadata("staged-no-launch", artifact, observed, size)
        result["fixture"] = _validate_regular_digest(
            destination / "Data" / ESP_NAME, artifact.metadata["artifact_sha256"],
            "staged-fixture", maximum=MAX_DLL_BYTES, expected_mode=0o600)
        result["assets"] = validate_staged_assets(destination / "Data")
        result["stage_layout"] = (
            "Data/OgcLandTextureSelectionFixtureV7.esp + "
            "Data/SKSE/Plugins/GrassOracle.dll"
        )
        if address_library is not None and expected_address is not None:
            result["stage_layout"] += " + Data/SKSE/Plugins/versionlib-1-6-1170-0.bin"
            result["address_library_sha256"] = expected_address
            result["address_library_size"] = address_size
        result["plugin_activation"] = {
            "method": ACTIVATION_METHOD,
            "enabled_plugins": list(ACTIVATION_PLUGINS),
            "size": len(activation_contents()),
            "staged": activation_file is not None,
        }
        return result
    finally:
        for fd in (activation_parent_fd, plugins_fd, skse_fd, data_fd):
            if fd >= 0:
                try:
                    os.close(fd)
                except OSError:
                    pass
        try:
            os.close(parent_fd)
        except OSError:
            pass


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--environment-contract", action="store_true")
    parser.add_argument("--run-id")
    parser.add_argument("--preflight", action="store_true")
    parser.add_argument("--stage-only", action="store_true")
    parser.add_argument("--fixture-only", action="store_true")
    parser.add_argument("--activation-only", action="store_true")
    parser.add_argument("--hold-log", action="store_true")
    parser.add_argument("--stage-steam-client", action="store_true")
    parser.add_argument("--validate-steam-client", action="store_true")
    parser.add_argument("--validate-staged-overlay", action="store_true")
    parser.add_argument("--validate-v7-overlay", action="store_true")
    parser.add_argument("--validate-regular", action="store_true")
    parser.add_argument("--destination", type=Path)
    parser.add_argument("--overlay", type=Path)
    parser.add_argument("--prefix", type=Path)
    parser.add_argument("--source", type=Path)
    parser.add_argument("--activation-file", type=Path)
    parser.add_argument("--game-root", type=Path)
    parser.add_argument("--game-exe-sha256")
    parser.add_argument("--skse-loader-sha256")
    parser.add_argument("--address-library", type=Path)
    parser.add_argument("--address-library-sha256")
    parser.add_argument("--dll", type=Path)
    parser.add_argument("--dll-sha256")
    parser.add_argument("--staged-game-exe-sha256")
    parser.add_argument("--staged-loader-sha256")
    parser.add_argument("--staged-plugin-sha256")
    parser.add_argument("--staged-dll-sha256")
    parser.add_argument("--staged-address-library-sha256")
    parser.add_argument("--profile-attestor", type=Path)
    parser.add_argument("--profile-attestor-sha256")
    parser.add_argument("--headless-launcher", type=Path)
    parser.add_argument("--headless-launcher-sha256")
    parser.add_argument("--gamescope", type=Path)
    parser.add_argument("--gamescope-sha256")
    parser.add_argument("--source-path", type=Path)
    parser.add_argument("--expected-hash")
    parser.add_argument("--expected-size", type=int)
    parser.add_argument("--owner-uid", type=int)
    parser.add_argument("--expected-mode", type=lambda value: int(value, 8))
    parser.add_argument("--identity-label", default="input")
    parser.add_argument("--steamclient64", type=Path)
    parser.add_argument("--steamclient64-sha256")
    parser.add_argument("--steamclient64-size", type=int)
    parser.add_argument("--steamclient32", type=Path)
    parser.add_argument("--steamclient32-sha256")
    parser.add_argument("--steamclient32-size", type=int)
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)
    try:
        selected_modes = sum(
            int(value)
            for value in (
                args.preflight,
                args.stage_only,
                args.fixture_only,
                args.activation_only,
                args.hold_log,
                args.stage_steam_client,
                args.validate_steam_client,
                args.validate_staged_overlay,
                args.validate_v7_overlay,
                args.validate_regular,
                args.environment_contract,
            )
        )
        if selected_modes > 1:
            raise ContractError("stage-mode-conflict-refused")
        if not args.environment_contract and args.run_id is not None:
            raise ContractError("environment-run-id-mode-refused")
        if args.environment_contract:
            if args.run_id is None:
                raise ContractError("environment-run-id-required")
            for line in environment_contract_lines(args.run_id):
                print(line)
            return 0
        if args.activation_file is not None and not (
            args.stage_only or args.activation_only or args.validate_staged_overlay or args.validate_v7_overlay or args.validate_regular
        ):
            raise ContractError("activation-mode-refused")
        if args.stage_steam_client:
            required = (
                args.destination,
                args.steamclient64,
                args.steamclient64_sha256,
                args.steamclient32,
                args.steamclient32_sha256,
                args.steamclient64_size,
                args.steamclient32_size,
            )
            if any(value is None for value in required):
                raise ContractError("steamclient-stage-inputs-required")
            result = stage_private_steam_clients(
                args.destination,
                args.steamclient64,
                args.steamclient64_sha256,
                args.steamclient32,
                args.steamclient32_sha256,
                args.steamclient64_size,
                args.steamclient32_size,
            )
        elif args.validate_steam_client:
            required = (
                args.destination,
                args.steamclient64_sha256,
                args.steamclient32_sha256,
                args.steamclient64_size,
                args.steamclient32_size,
            )
            if any(value is None for value in required):
                raise ContractError("steamclient-validation-inputs-required")
            result = validate_private_steam_clients(
                args.destination,
                args.steamclient64_sha256,
                args.steamclient32_sha256,
                args.steamclient64_size,
                args.steamclient32_size,
            )
        elif args.validate_regular:
            if args.source_path is None or args.expected_hash is None:
                raise ContractError("regular-validation-inputs-required")
            if args.owner_uid is not None and args.owner_uid < 0:
                raise ContractError("regular-owner-uid-refused")
            if args.expected_mode is not None and not 0 <= args.expected_mode <= 0o777:
                raise ContractError("regular-mode-refused")
            result = _validate_regular_digest(
                args.source_path,
                args.expected_hash,
                args.identity_label,
                owner_uid=args.owner_uid,
                expected_size=args.expected_size,
                expected_mode=args.expected_mode,
            )
            result = {
                "status": "regular-input-ready-no-launch",
                "identity": result,
            }
        elif args.validate_v7_overlay:
            required = (args.overlay, args.staged_dll_sha256, args.staged_address_library_sha256)
            if any(value is None for value in required):
                raise ContractError("v7-overlay-validation-inputs-required")
            result = validate_v7_overlay(
                args.overlay, args.staged_dll_sha256, args.staged_address_library_sha256
            )
        elif args.validate_staged_overlay:
            required = (
                args.overlay,
                args.game_root,
                args.prefix,
                args.activation_file,
                args.staged_game_exe_sha256,
                args.staged_loader_sha256,
                args.staged_plugin_sha256,
                args.staged_dll_sha256,
                args.staged_address_library_sha256,
                args.profile_attestor,
                args.profile_attestor_sha256,
                args.headless_launcher,
                args.headless_launcher_sha256,
                args.gamescope,
                args.gamescope_sha256,
            )
            if any(value is None for value in required):
                raise ContractError("staged-validation-inputs-required")
            result = validate_staged_overlay(
                args.overlay,
                args.game_root,
                args.prefix,
                args.activation_file,
                args.staged_game_exe_sha256,
                args.staged_loader_sha256,
                args.staged_plugin_sha256,
                args.staged_dll_sha256,
                args.staged_address_library_sha256,
                args.profile_attestor,
                args.profile_attestor_sha256,
                args.headless_launcher,
                args.headless_launcher_sha256,
                args.gamescope,
                args.gamescope_sha256,
            )
        elif args.fixture_only:
            if args.destination is None:
                raise ContractError("fixture-destination-required")
            result = stage_fixture(args.destination)
        elif args.activation_only:
            if args.activation_file is None:
                raise ContractError("activation-file-required")
            result = stage_activation_file(args.activation_file)
        elif args.hold_log:
            if args.source is None or args.destination is None:
                raise ContractError("log-inputs-required")
            result = hold_log(args.source, args.destination)
        elif args.stage_only:
            if args.destination is None or args.dll is None or args.dll_sha256 is None:
                raise ContractError("stage-inputs-required")
            if (args.address_library is None) != (args.address_library_sha256 is None):
                raise ContractError("address-library-stage-pair-refused")
            result = stage(
                args.destination,
                args.dll,
                args.dll_sha256,
                args.activation_file,
                args.address_library,
                args.address_library_sha256,
            )
        else:
            identity_args = (
                args.game_root,
                args.game_exe_sha256,
                args.skse_loader_sha256,
                args.address_library,
                args.address_library_sha256,
            )
            if any(value is not None for value in identity_args):
                if (
                    args.game_root is None
                    or args.game_exe_sha256 is None
                    or args.skse_loader_sha256 is None
                    or args.address_library is None
                    or args.address_library_sha256 is None
                    or args.dll is None
                    or args.dll_sha256 is None
                ):
                    raise ContractError("identity-inputs-required")
                result = validate_input_identities(
                    args.game_root,
                    args.game_exe_sha256,
                    args.skse_loader_sha256,
                    args.dll,
                    args.dll_sha256,
                    args.address_library,
                    args.address_library_sha256,
                )
                result["status"] = "preflight-ready-no-launch"
                result["artifact"] = _metadata("preflight-ready-no-launch", generator.build_fixture())
            else:
                result = preflight(args.dll, args.dll_sha256)
        encoded = json.dumps(result, sort_keys=True, separators=(",", ":")).encode("ascii")
        if len(encoded) > MAX_METADATA_BYTES:
            raise ContractError("stage-metadata-size-refused")
        sys.stdout.buffer.write(encoded + b"\n")
        return 0
    except (ContractError, OSError, ValueError, TypeError, KeyError, MemoryError, OverflowError):
        print("land texture v7 stage refused: bounded-preflight-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
