#!/usr/bin/env python3
"""Create the ignored schema-24 largest-diagonal-m00 derivative.

The source and patch shape are closed deliberately: this tool accepts only
the retained private pine05 base image, verifies its identity and the exact
owner-matrix words, and changes the nine audited matrix words.  The output
must remain below captures/private and is never a tracked evidence fixture.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import stat
import sys
from pathlib import Path


SOURCE_SIZE = 57395
SOURCE_SHA256 = "971d90c50208ebc4cb32d4f2ff7665e30bdaeda3163ecd25066dd33677114bd3"
PRIVATE_BASE = Path(__file__).resolve().parents[1] / "captures" / "private"
MATRIX_OFFSET = 1281
EXPECTED_WORDS = (
    0x00000000, 0xBF800000, 0xB7BAC000,
    0x3AC92F00, 0x37BA8000, 0xBF7FFFEC,
    0x3F7FFFEC, 0x33000000, 0x3AC92E00,
)
M00_WORDS = (
    0x3E860DCA, 0x3F1197EE, 0xBF479D4D,
    0xBE8F3FF6, 0xBF3A7F5D, 0xBF2013A2,
    0xBF6C75B9, 0x3EC385A4, 0xBD0183C6,
)
WORD_BYTES = 4
MAX_PATH_BYTES = 4096
MAX_SOURCE_BYTES = 64 * 1024 * 1024
EXPECTED_CHANGED_OFFSETS = tuple(
    MATRIX_OFFSET + index * WORD_BYTES + byte
    for index, (left, right) in enumerate(zip(EXPECTED_WORDS, M00_WORDS))
    for byte in range(WORD_BYTES)
    if ((left >> (byte * 8)) & 0xFF) != ((right >> (byte * 8)) & 0xFF))


def _identity(info: os.stat_result, *, size: int | None = None) -> tuple[int, ...]:
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
            stat.S_IMODE(info.st_mode) & 0o022 or
            (size is not None and info.st_size != size)):
        raise ValueError("source-identity-refused")
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_size)


def _read_source(path: Path) -> bytes:
    if (not path.is_absolute() or len(os.fsencode(path)) > MAX_PATH_BYTES or
            os.path.realpath(path) != str(path)):
        raise ValueError("source-path-refused")
    before = os.lstat(path)
    expected = _identity(before, size=SOURCE_SIZE)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        held = os.fstat(fd)
        if _identity(held, size=SOURCE_SIZE) != expected:
            raise ValueError("source-identity-refused")
        chunks: list[bytes] = []
        remaining = held.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise ValueError("source-read-refused")
            chunks.append(chunk)
            remaining -= len(chunk)
        data = b"".join(chunks)
        after = os.fstat(fd)
        if _identity(after, size=SOURCE_SIZE) != expected:
            raise ValueError("source-identity-refused")
    finally:
        os.close(fd)
    path_after = os.lstat(path)
    if (stat.S_ISLNK(path_after.st_mode) or _identity(path_after, size=SOURCE_SIZE) != expected):
        raise ValueError("source-identity-refused")
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        raise ValueError("source-hash-refused")
    return data


def _words(data: bytes) -> tuple[int, ...]:
    return tuple(
        int.from_bytes(data[MATRIX_OFFSET + index * WORD_BYTES:
                            MATRIX_OFFSET + (index + 1) * WORD_BYTES], "little")
        for index in range(len(EXPECTED_WORDS)))


def _open_private_parent(destination: Path) -> tuple[int, str]:
    """Hold the ignored private destination parent without following links."""

    if (not destination.is_absolute() or len(os.fsencode(destination)) > MAX_PATH_BYTES or
            destination.name in ("", ".", "..")):
        raise ValueError("destination-path-refused")
    try:
        relative = destination.parent.relative_to(PRIVATE_BASE)
    except ValueError as error:
        raise ValueError("destination-path-refused") from error
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW
    try:
        fd = os.open(PRIVATE_BASE, flags)
    except OSError as error:
        raise ValueError("destination-parent-open-refused") from error
    try:
        info = os.fstat(fd)
        if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) & 0o022):
            raise ValueError("destination-parent-identity-refused")
        for component in relative.parts:
            if component in ("", ".", "..") or "/" in component:
                raise ValueError("destination-path-refused")
            next_fd = os.open(component, flags, dir_fd=fd)
            try:
                child_info = os.fstat(next_fd)
                if (not stat.S_ISDIR(child_info.st_mode) or
                        child_info.st_uid != os.getuid() or
                        stat.S_IMODE(child_info.st_mode) & 0o022):
                    raise ValueError("destination-parent-identity-refused")
            except Exception:
                os.close(next_fd)
                raise
            os.close(fd)
            fd = next_fd
        return fd, destination.name
    except Exception:
        os.close(fd)
        raise


def create_derivative(source: Path, destination: Path) -> str:
    parent_fd, destination_name = _open_private_parent(destination)
    try:
        parent_before = os.fstat(parent_fd)
        try:
            os.stat(destination_name, dir_fd=parent_fd, follow_symlinks=False)
        except FileNotFoundError:
            pass
        else:
            raise ValueError("destination-refused")
        data = _read_source(source)
        if _words(data) != EXPECTED_WORDS:
            raise ValueError("source-owner-matrix-refused")
        patched = bytearray(data)
        for index, word in enumerate(M00_WORDS):
            start = MATRIX_OFFSET + index * WORD_BYTES
            patched[start:start + WORD_BYTES] = word.to_bytes(WORD_BYTES, "little")
        changed = [index for index, (left, right) in enumerate(zip(data, patched))
                   if left != right]
        if changed != list(EXPECTED_CHANGED_OFFSETS):
            raise ValueError("patch-shape-refused")
        fd = os.open(destination_name, os.O_WRONLY | os.O_CREAT | os.O_EXCL |
                      os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=parent_fd)
        try:
            written = 0
            while written < len(patched):
                count = os.write(fd, patched[written:])
                if count <= 0:
                    raise ValueError("destination-write-refused")
                written += count
            os.fsync(fd)
            info = os.fstat(fd)
            expected_identity = (
                info.st_dev, info.st_ino, info.st_size,
                stat.S_IMODE(info.st_mode), info.st_uid)
            if expected_identity != (
                    parent_before.st_dev, info.st_ino, SOURCE_SIZE, 0o600,
                    os.getuid()):
                raise ValueError("destination-identity-refused")
        finally:
            os.close(fd)
        read_fd = os.open(
            destination_name,
            os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW,
            dir_fd=parent_fd,
        )
        try:
            read_info = os.fstat(read_fd)
            if ((read_info.st_dev, read_info.st_ino, read_info.st_size,
                 stat.S_IMODE(read_info.st_mode), read_info.st_uid) !=
                    expected_identity):
                raise ValueError("destination-readback-identity-refused")
            chunks: list[bytes] = []
            remaining = SOURCE_SIZE
            while remaining:
                chunk = os.read(read_fd, min(1024 * 1024, remaining))
                if not chunk:
                    raise ValueError("destination-readback-refused")
                chunks.append(chunk)
                remaining -= len(chunk)
            if os.read(read_fd, 1):
                raise ValueError("destination-readback-grown")
            result = b"".join(chunks)
        finally:
            os.close(read_fd)
        parent_after = os.fstat(parent_fd)
        if (parent_after.st_dev, parent_after.st_ino,
                stat.S_IMODE(parent_after.st_mode)) != (
                    parent_before.st_dev, parent_before.st_ino,
                    stat.S_IMODE(parent_before.st_mode)):
            raise ValueError("destination-parent-identity-refused")
        if (len(result) != SOURCE_SIZE or _words(result) != M00_WORDS or
                any(result[index] != data[index] for index in range(len(data))
                    if index not in EXPECTED_CHANGED_OFFSETS)):
            raise ValueError("destination-readback-refused")
        return hashlib.sha256(result).hexdigest()
    finally:
        os.close(parent_fd)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source")
    parser.add_argument("destination")
    args = parser.parse_args()
    try:
        digest = create_derivative(Path(args.source), Path(args.destination))
    except (OSError, TypeError, ValueError):
        print("controlled m00 derivative refused: bounded-source-or-patch-failure",
              file=sys.stderr)
        return 125
    print(f"controlled-m00-derivative-created;size={SOURCE_SIZE};changed_bytes={len(EXPECTED_CHANGED_OFFSETS)};sha256={digest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
