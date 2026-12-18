#!/usr/bin/env python3
"""Publish the closed collision-capture manifest through held descriptors.

The runner holds both the fresh runtime root and capture root.  This helper
opens every source component no-follow from the runtime descriptor, hashes the
held bytes, and publishes one exclusive owner-only ``SHA256SUMS`` entry under
the capture descriptor.  No source or destination pathname is trusted after
the descriptors are acquired.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import stat


MAX_SOURCE_BYTES = 8 * 1024 * 1024
MAX_MANIFEST_BYTES = 16 * 1024
EXPECTED_PLUGIN_SHA256 = "400112f112e27d1388eca868a29a9205ccdd2e24b0884b52753ff2205c38c766"
# Schema 25 is emitted by the current native source-chain build.  Keep the
# historical schema22/23/24 identity above as the default so old manifests
# remain byte-identical; callers must opt into this exact replacement hash.
EXPECTED_SCHEMA25_PLUGIN_SHA256 = "d0a601f97bbac2699fdb1a0efe848474ec53e8e973f2d45fbc315b2d323e00be"
EXPECTED_ADDRESS_LIBRARY_SHA256 = "c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452"
IDENTITY_LINES = (
    f"{EXPECTED_PLUGIN_SHA256}  GrassOracle.dll.source\n",
    f"{EXPECTED_PLUGIN_SHA256}  GrassOracle.dll.overlay\n",
    f"{EXPECTED_ADDRESS_LIBRARY_SHA256}  versionlib-1-6-1170-0.bin.source-overlay\n",
)
SOURCE_SPECS = (
    ("GrassOracle.log", ("compatdata", "pfx", "drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim.INI", "SKSE")),
    ("Skyrim.ini", ("compatdata", "pfx", "drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim Special Edition")),
    ("SkyrimPrefs.ini", ("compatdata", "pfx", "drive_c", "users", "steamuser", "Documents", "My Games", "Skyrim Special Edition")),
)
DIRECTORY_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
SOURCE_FLAGS = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
DESTINATION_FLAGS = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)


class PublicationError(ValueError):
    """A bounded, category-only publication refusal."""


def _require_audited_hash(value: str, expected: str, label: str) -> str:
    if not isinstance(value, str) or len(value) != 64 or any(
        character not in "0123456789abcdef" for character in value
    ) or value != expected:
        raise PublicationError(f"{label}-hash-refused")
    return value


def _require_plugin_hash(value: str, label: str) -> str:
    if value not in (EXPECTED_PLUGIN_SHA256, EXPECTED_SCHEMA25_PLUGIN_SHA256):
        raise PublicationError(f"{label}-hash-refused")
    return value


def _identity(value: object, label: str, *, inode: bool = False) -> int:
    if type(value) is not int or value < (1 if inode else 0):
        raise PublicationError(f"{label}-identity-refused")
    return value


def _directory_snapshot(fd: int, device: int, inode: int, label: str) -> tuple[int, int, int]:
    info = os.fstat(fd)
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
        or info.st_dev != device
        or info.st_ino != inode
    ):
        raise PublicationError(f"{label}-identity-refused")
    return info.st_dev, info.st_ino, stat.S_IMODE(info.st_mode)


def _verify_directories(snapshots: list[tuple[int, tuple[int, int, int]]], label: str) -> None:
    for fd, expected in snapshots:
        info = os.fstat(fd)
        current = (
            info.st_dev,
            info.st_ino,
            stat.S_IMODE(info.st_mode),
        )
        if (
            not stat.S_ISDIR(info.st_mode)
            or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) & 0o022
            or current != expected
        ):
            raise PublicationError(f"{label}-identity-refused")


def _open_chain(
    root_fd: int, root_device: int, root_inode: int, components: tuple[str, ...]
) -> tuple[list[int], list[tuple[int, tuple[int, int, int]]]]:
    _directory_snapshot(root_fd, root_device, root_inode, "runtime-root")
    held: list[int] = []
    try:
        duplicate = os.dup(root_fd)
        os.set_inheritable(duplicate, False)
        held.append(duplicate)
        snapshots = [(duplicate, _directory_snapshot(duplicate, root_device, root_inode, "runtime-root"))]
        for component in components:
            if not component or component in {".", ".."} or "/" in component or "\x00" in component:
                raise PublicationError("source-path-refused")
            child = os.open(component, DIRECTORY_FLAGS, dir_fd=held[-1])
            os.set_inheritable(child, False)
            held.append(child)
            child_info = os.fstat(child)
            if (
                not stat.S_ISDIR(child_info.st_mode)
                or child_info.st_uid != os.getuid()
                or stat.S_IMODE(child_info.st_mode) & 0o022
            ):
                raise PublicationError("source-directory-refused")
            snapshots.append((child, (child_info.st_dev, child_info.st_ino, stat.S_IMODE(child_info.st_mode))))
        _verify_directories(snapshots, "source-directory")
        return held, snapshots
    except OSError as error:
        for fd in reversed(held):
            try:
                os.close(fd)
            except OSError:
                pass
        raise PublicationError("source-directory-refused") from error
    except Exception:
        for fd in held:
            try:
                os.close(fd)
            except OSError:
                pass
        raise


def _read_exact(fd: int, size: int, label: str) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        try:
            chunk = os.read(fd, min(1024 * 1024, remaining))
        except OSError as error:
            raise PublicationError(f"{label}-read-refused") from error
        if not chunk:
            raise PublicationError(f"{label}-truncated")
        chunks.append(chunk)
        remaining -= len(chunk)
    try:
        if os.read(fd, 1):
            raise PublicationError(f"{label}-grown")
    except OSError as error:
        raise PublicationError(f"{label}-read-refused") from error
    return b"".join(chunks)


def _owner_regular(info: os.stat_result, label: str, *, exact_mode: int | None = None) -> None:
    if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise PublicationError(f"{label}-identity-refused")
    if exact_mode is not None and stat.S_IMODE(info.st_mode) != exact_mode:
        raise PublicationError(f"{label}-mode-refused")


def _read_source(
    runtime_fd: int,
    runtime_device: int,
    runtime_inode: int,
    name: str,
    components: tuple[str, ...],
) -> bytes:
    held, snapshots = _open_chain(runtime_fd, runtime_device, runtime_inode, components)
    source_fd: int | None = None
    try:
        try:
            source_fd = os.open(name, SOURCE_FLAGS, dir_fd=held[-1])
        except OSError as error:
            raise PublicationError("source-open-refused") from error
        before = os.fstat(source_fd)
        _owner_regular(before, "source")
        if before.st_size < 1 or before.st_size > MAX_SOURCE_BYTES:
            raise PublicationError("source-size-refused")
        payload = _read_exact(source_fd, before.st_size, "source")
        after = os.fstat(source_fd)
        if (
            after.st_dev != before.st_dev
            or after.st_ino != before.st_ino
            or after.st_size != before.st_size
            or stat.S_IMODE(after.st_mode) != stat.S_IMODE(before.st_mode)
        ):
            raise PublicationError("source-identity-refused")
        try:
            entry = os.stat(name, dir_fd=held[-1], follow_symlinks=False)
        except OSError as error:
            raise PublicationError("source-identity-refused") from error
        _owner_regular(entry, "source")
        if (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, len(payload)):
            raise PublicationError("source-identity-refused")
        _verify_directories(snapshots, "source-directory")
        _directory_snapshot(runtime_fd, runtime_device, runtime_inode, "runtime-root")
        return payload
    except OSError as error:
        raise PublicationError("source-read-refused") from error
    finally:
        if source_fd is not None:
            os.close(source_fd)
        for fd in reversed(held):
            os.close(fd)


def _write_all(fd: int, payload: bytes) -> None:
    offset = 0
    while offset < len(payload):
        try:
            count = os.write(fd, payload[offset:])
        except OSError as error:
            raise PublicationError("manifest-write-refused") from error
        if count <= 0:
            raise PublicationError("manifest-write-refused")
        offset += count


def _require_absent(capture_fd: int, name: str) -> None:
    try:
        os.stat(name, dir_fd=capture_fd, follow_symlinks=False)
    except FileNotFoundError:
        return
    except OSError as error:
        raise PublicationError("capture-entry-refused") from error
    raise PublicationError("capture-entry-exists")


def _publish_file(capture_fd: int, name: str, payload: bytes) -> None:
    try:
        destination_fd = os.open(name, DESTINATION_FLAGS, 0o600, dir_fd=capture_fd)
    except OSError as error:
        raise PublicationError("capture-file-open-refused") from error
    try:
        os.fchmod(destination_fd, 0o600)
        _write_all(destination_fd, payload)
        os.fsync(destination_fd)
        info = os.fstat(destination_fd)
        _owner_regular(info, "capture-file", exact_mode=0o600)
        if info.st_size != len(payload):
            raise PublicationError("capture-file-size-refused")
        identity = (info.st_dev, info.st_ino, info.st_size)
    except OSError as error:
        raise PublicationError("capture-file-write-refused") from error
    finally:
        os.close(destination_fd)
    try:
        readback_fd = os.open(name, SOURCE_FLAGS, dir_fd=capture_fd)
    except OSError as error:
        raise PublicationError("capture-file-readback-refused") from error
    try:
        readback = os.fstat(readback_fd)
        _owner_regular(readback, "capture-file", exact_mode=0o600)
        if (readback.st_dev, readback.st_ino, readback.st_size) != identity:
            raise PublicationError("capture-file-identity-refused")
        if _read_exact(readback_fd, len(payload), "capture-file") != payload:
            raise PublicationError("capture-file-readback-refused")
    except OSError as error:
        raise PublicationError("capture-file-readback-refused") from error
    finally:
        os.close(readback_fd)
    try:
        entry = os.stat(name, dir_fd=capture_fd, follow_symlinks=False)
    except OSError as error:
        raise PublicationError("capture-file-identity-refused") from error
    _owner_regular(entry, "capture-file", exact_mode=0o600)
    if (entry.st_dev, entry.st_ino, entry.st_size) != identity:
        raise PublicationError("capture-file-identity-refused")
    try:
        os.fsync(capture_fd)
    except OSError as error:
        raise PublicationError("capture-directory-sync-refused") from error


def _read_capture(capture_fd: int, name: str) -> bytes:
    try:
        source_fd = os.open(name, SOURCE_FLAGS, dir_fd=capture_fd)
    except OSError as error:
        raise PublicationError("capture-file-open-refused") from error
    try:
        before = os.fstat(source_fd)
        _owner_regular(before, "capture-file", exact_mode=0o600)
        if before.st_size < 1 or before.st_size > MAX_SOURCE_BYTES:
            raise PublicationError("capture-file-size-refused")
        payload = _read_exact(source_fd, before.st_size, "capture-file")
        after = os.fstat(source_fd)
        if (
            after.st_dev != before.st_dev
            or after.st_ino != before.st_ino
            or after.st_size != before.st_size
            or stat.S_IMODE(after.st_mode) != stat.S_IMODE(before.st_mode)
        ):
            raise PublicationError("capture-file-identity-refused")
    except OSError as error:
        raise PublicationError("capture-file-read-refused") from error
    finally:
        os.close(source_fd)
    try:
        entry = os.stat(name, dir_fd=capture_fd, follow_symlinks=False)
    except OSError as error:
        raise PublicationError("capture-file-identity-refused") from error
    _owner_regular(entry, "capture-file", exact_mode=0o600)
    if (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, len(payload)):
        raise PublicationError("capture-file-identity-refused")
    return payload


def publish_manifest(
    capture_fd: int,
    capture_device: int,
    capture_inode: int,
    runtime_fd: int,
    runtime_device: int,
    runtime_inode: int,
    plugin_source_hash: str = EXPECTED_PLUGIN_SHA256,
    overlay_plugin_hash: str = EXPECTED_PLUGIN_SHA256,
    address_library_hash: str = EXPECTED_ADDRESS_LIBRARY_SHA256,
) -> bytes:
    _require_plugin_hash(plugin_source_hash, "plugin-source")
    _require_plugin_hash(overlay_plugin_hash, "plugin-overlay")
    if plugin_source_hash != overlay_plugin_hash:
        raise PublicationError("plugin-identity-mismatch")
    _require_audited_hash(
        address_library_hash,
        EXPECTED_ADDRESS_LIBRARY_SHA256,
        "address-library",
    )
    _directory_snapshot(capture_fd, capture_device, capture_inode, "capture-root")
    for name, _ in SOURCE_SPECS:
        _require_absent(capture_fd, name)
    _require_absent(capture_fd, "SHA256SUMS")
    for name, components in SOURCE_SPECS:
        _directory_snapshot(capture_fd, capture_device, capture_inode, "capture-root")
        source_payload = _read_source(runtime_fd, runtime_device, runtime_inode, name, components)
        _publish_file(capture_fd, name, source_payload)
        _directory_snapshot(capture_fd, capture_device, capture_inode, "capture-root")
    payloads = [_read_capture(capture_fd, name) for name, _ in SOURCE_SPECS]
    _directory_snapshot(capture_fd, capture_device, capture_inode, "capture-root")
    lines = [
        f"{hashlib.sha256(payload).hexdigest()}  {name}\n"
        for (name, _), payload in zip(SOURCE_SPECS, payloads)
    ]
    identity_lines = (
        f"{plugin_source_hash}  GrassOracle.dll.source\n",
        f"{overlay_plugin_hash}  GrassOracle.dll.overlay\n",
        f"{address_library_hash}  versionlib-1-6-1170-0.bin.source-overlay\n",
    )
    payload = ("".join(lines) + "".join(identity_lines)).encode("ascii")
    if len(payload) > MAX_MANIFEST_BYTES:
        raise PublicationError("manifest-size-refused")
    try:
        manifest_fd = os.open("SHA256SUMS", DESTINATION_FLAGS, 0o600, dir_fd=capture_fd)
    except OSError as error:
        raise PublicationError("manifest-open-refused") from error
    try:
        os.fchmod(manifest_fd, 0o600)
        _write_all(manifest_fd, payload)
        os.fsync(manifest_fd)
        info = os.fstat(manifest_fd)
        _owner_regular(info, "manifest", exact_mode=0o600)
        if info.st_size != len(payload):
            raise PublicationError("manifest-size-refused")
        manifest_identity = (info.st_dev, info.st_ino, info.st_size)
    except OSError as error:
        raise PublicationError("manifest-write-refused") from error
    finally:
        os.close(manifest_fd)
    try:
        manifest_readback_fd = os.open("SHA256SUMS", SOURCE_FLAGS, dir_fd=capture_fd)
    except OSError as error:
        raise PublicationError("manifest-readback-refused") from error
    try:
        readback = os.fstat(manifest_readback_fd)
        _owner_regular(readback, "manifest", exact_mode=0o600)
        if (readback.st_dev, readback.st_ino, readback.st_size) != manifest_identity:
            raise PublicationError("manifest-identity-refused")
        if _read_exact(manifest_readback_fd, len(payload), "manifest") != payload:
            raise PublicationError("manifest-readback-refused")
    except OSError as error:
        raise PublicationError("manifest-readback-refused") from error
    finally:
        os.close(manifest_readback_fd)
    try:
        entry = os.stat("SHA256SUMS", dir_fd=capture_fd, follow_symlinks=False)
    except OSError as error:
        raise PublicationError("manifest-identity-refused") from error
    _owner_regular(entry, "manifest", exact_mode=0o600)
    if (entry.st_dev, entry.st_ino, entry.st_size) != manifest_identity:
        raise PublicationError("manifest-identity-refused")
    _directory_snapshot(capture_fd, capture_device, capture_inode, "capture-root")
    try:
        os.fsync(capture_fd)
    except OSError as error:
        raise PublicationError("manifest-sync-refused") from error
    return payload


def _fd(value: str, name: str) -> int:
    if not value.isdigit():
        raise argparse.ArgumentTypeError(f"{name} is malformed")
    result = int(value, 10)
    if result < 3 or result > 1_048_575:
        raise argparse.ArgumentTypeError(f"{name} is out of range")
    return result


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture_fd", type=lambda value: _fd(value, "capture fd"))
    parser.add_argument("capture_device", type=int)
    parser.add_argument("capture_inode", type=int)
    parser.add_argument("runtime_fd", type=lambda value: _fd(value, "runtime fd"))
    parser.add_argument("runtime_device", type=int)
    parser.add_argument("runtime_inode", type=int)
    parser.add_argument("plugin_source_hash")
    parser.add_argument("overlay_plugin_hash")
    parser.add_argument("address_library_hash")
    return parser


def main() -> int:
    args = build_parser().parse_args()
    try:
        publish_manifest(
            args.capture_fd,
            _identity(args.capture_device, "capture"),
            _identity(args.capture_inode, "capture", inode=True),
            args.runtime_fd,
            _identity(args.runtime_device, "runtime"),
            _identity(args.runtime_inode, "runtime", inode=True),
            args.plugin_source_hash,
            args.overlay_plugin_hash,
            args.address_library_hash,
        )
    except (OSError, PublicationError, ValueError):
        print("capture manifest publication refused: bounded-transaction-failure", file=os.sys.stderr)
        return 125
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
