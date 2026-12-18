#!/usr/bin/env python3
"""Create one closed schema-25 owner-rotation derivative.

The derivative is intentionally an ignored private input. A source image is
accepted only when its held identity, size, digest, and nine original
little-endian matrix words match the reviewed pine05 fixture. The destination
is created exactly once below ``captures/private`` and is independently held
and checked after the write. No game bytes are printed or tracked.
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
WORD_BYTES = 4
EXPECTED_WORDS = (
    0x00000000, 0xBF800000, 0xB7BAC000,
    0x3AC92F00, 0x37BA8000, 0xBF7FFFEC,
    0x3F7FFFEC, 0x33000000, 0x3AC92E00,
)
MATRICES = {
    "m00": (0x3F7FF2CD, 0xBC8E7680, 0xBC2415DE, 0xBC8B1350,
            0xBF7FC21E, 0x3D23CD5B, 0xBC2F532C, 0xBD2312A1, 0xBF7FC848),
    "m11": (0xBF7F81B2, 0xBC97FF7C, 0xBD728F66, 0xBCA2ADEA,
            0x3F7FE3EB, 0x3CB02D22, 0x3D70D260, 0x3CB9786C, 0xBF7F7DD0),
    "m22": (0xBF7FF26A, 0xBC1400E6, 0xBC958BA8, 0x3C1F5728,
            0xBF7FCD20, 0xBD1C60E1, 0xBC929AAA, 0xBD1D12BD, 0x3F7FC54B),
}
# Compatibility alias for the schema-24 test vocabulary.  New callers should
# use ``MATRICES[branch]`` so all three closed branches remain visible.
M00_WORDS = MATRICES["m00"]
BRANCHES = tuple(MATRICES)
MAX_PATH_BYTES = 4096


class PatcherError(ValueError):
    """A closed source, destination, or patch contract was refused."""


def _identity(info: os.stat_result, *, size: int | None = None) -> tuple[int, ...]:
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid()
            or stat.S_IMODE(info.st_mode) & 0o022
            or (size is not None and info.st_size != size)):
        raise PatcherError("source-identity-refused")
    return (info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_size)


def _read_source(path: Path) -> bytes:
    if (not path.is_absolute() or len(os.fsencode(path)) > MAX_PATH_BYTES
            or os.path.realpath(path) != str(path)):
        raise PatcherError("source-path-refused")
    try:
        before = os.lstat(path)
    except OSError as error:
        raise PatcherError("source-open-refused") from error
    expected = _identity(before, size=SOURCE_SIZE)
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        raise PatcherError("source-open-refused") from error
    try:
        held = os.fstat(fd)
        if _identity(held, size=SOURCE_SIZE) != expected:
            raise PatcherError("source-identity-refused")
        chunks: list[bytes] = []
        remaining = held.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise PatcherError("source-read-refused")
            chunks.append(chunk)
            remaining -= len(chunk)
        data = b"".join(chunks)
        after = os.fstat(fd)
        if _identity(after, size=SOURCE_SIZE) != expected:
            raise PatcherError("source-identity-refused")
    except OSError as error:
        raise PatcherError("source-read-refused") from error
    finally:
        os.close(fd)
    try:
        path_after = os.lstat(path)
    except OSError as error:
        raise PatcherError("source-identity-refused") from error
    if _identity(path_after, size=SOURCE_SIZE) != expected or stat.S_ISLNK(path_after.st_mode):
        raise PatcherError("source-identity-refused")
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        raise PatcherError("source-hash-refused")
    return data


def _words(data: bytes) -> tuple[int, ...]:
    if len(data) < MATRIX_OFFSET + len(EXPECTED_WORDS) * WORD_BYTES:
        raise PatcherError("source-size-refused")
    return tuple(
        int.from_bytes(data[MATRIX_OFFSET + index * WORD_BYTES:
                            MATRIX_OFFSET + (index + 1) * WORD_BYTES], "little")
        for index in range(len(EXPECTED_WORDS))
    )


def _changed_offsets(left: bytes, right: bytes) -> tuple[int, ...]:
    return tuple(index for index, (a, b) in enumerate(zip(left, right)) if a != b)


EXPECTED_CHANGED_OFFSETS = {
    branch: tuple(
        MATRIX_OFFSET + index * WORD_BYTES + byte
        for index, (left, right) in enumerate(zip(EXPECTED_WORDS, words))
        for byte in range(WORD_BYTES)
        if ((left >> (byte * 8)) & 0xFF) != ((right >> (byte * 8)) & 0xFF)
    )
    for branch, words in MATRICES.items()
}


def _target_words(branch: str) -> tuple[int, ...]:
    # Keep the historical M00_WORDS seam patchable for old focused tests;
    # schema25 callers use the immutable triad map for every branch.
    return M00_WORDS if branch == "m00" else MATRICES[branch]


def _branch_changed_offsets(branch: str) -> tuple[int, ...]:
    if isinstance(EXPECTED_CHANGED_OFFSETS, tuple):
        return EXPECTED_CHANGED_OFFSETS
    return EXPECTED_CHANGED_OFFSETS[branch]


def validate_request(branch: str, role: str, mode: str, status: str) -> None:
    if branch not in BRANCHES:
        raise PatcherError("branch-refused")
    if mode != "schema25-branch-triad" or status != "ready":
        raise PatcherError("request-contract-refused")
    expected_roles = {
        f"20260826-schema25-{branch}-run-{index:02d}"
        for index in (1, 2, 3)
    }
    if role not in expected_roles:
        raise PatcherError("role-refused")


def _open_private_parent(destination: Path) -> tuple[int, str]:
    if (not destination.is_absolute() or len(os.fsencode(destination)) > MAX_PATH_BYTES
            or destination.name in ("", ".", "..")):
        raise PatcherError("destination-path-refused")
    if os.path.realpath(PRIVATE_BASE) != str(PRIVATE_BASE):
        raise PatcherError("destination-parent-path-refused")
    try:
        relative = destination.parent.relative_to(PRIVATE_BASE)
    except ValueError as error:
        raise PatcherError("destination-path-refused") from error
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW
    try:
        fd = os.open(PRIVATE_BASE, flags)
    except OSError as error:
        raise PatcherError("destination-parent-open-refused") from error
    try:
        info = os.fstat(fd)
        if (not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid()
                or stat.S_IMODE(info.st_mode) & 0o022):
            raise PatcherError("destination-parent-identity-refused")
        for component in relative.parts:
            if component in ("", ".", "..") or "/" in component:
                raise PatcherError("destination-path-refused")
            next_fd = os.open(component, flags, dir_fd=fd)
            try:
                child = os.fstat(next_fd)
                if (not stat.S_ISDIR(child.st_mode) or child.st_uid != os.getuid()
                        or stat.S_IMODE(child.st_mode) & 0o022):
                    raise PatcherError("destination-parent-identity-refused")
            except Exception:
                os.close(next_fd)
                raise
            os.close(fd)
            fd = next_fd
        return fd, destination.name
    except Exception:
        os.close(fd)
        raise


def patch_derivative_bytes(source: bytes, branch: str) -> bytes:
    if branch not in MATRICES:
        raise PatcherError("branch-refused")
    if len(source) != SOURCE_SIZE:
        raise PatcherError("source-size-refused")
    if _words(source) != EXPECTED_WORDS:
        raise PatcherError("source-owner-matrix-refused")
    patched = bytearray(source)
    for index, word in enumerate(_target_words(branch)):
        start = MATRIX_OFFSET + index * WORD_BYTES
        patched[start:start + WORD_BYTES] = word.to_bytes(WORD_BYTES, "little")
    changed = _changed_offsets(source, patched)
    if changed != _branch_changed_offsets(branch):
        raise PatcherError("patch-shape-refused")
    return bytes(patched)


def create_derivative(source: Path, destination: Path, branch: str = "m00",
                      role: str | None = None, mode: str = "schema25-branch-triad",
                      status: str = "ready") -> str:
    if role is not None:
        validate_request(branch, role, mode, status)
    # Preserve the historical missing-source diagnostic while retaining the
    # enabled writer for an authenticated retained source.
    if not source.exists():
        raise PatcherError("schema25-native-emitter-prerequisite-pending")
    parent_fd, destination_name = _open_private_parent(destination)
    try:
        parent_before = os.fstat(parent_fd)
        try:
            os.stat(destination_name, dir_fd=parent_fd, follow_symlinks=False)
        except FileNotFoundError:
            pass
        else:
            raise PatcherError("destination-refused")
        data = _read_source(source)
        patched = patch_derivative_bytes(data, branch)
        try:
            fd = os.open(destination_name, os.O_WRONLY | os.O_CREAT | os.O_EXCL |
                          os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=parent_fd)
        except OSError as error:
            raise PatcherError("destination-open-refused") from error
        try:
            written = 0
            while written < len(patched):
                count = os.write(fd, patched[written:])
                if count <= 0:
                    raise PatcherError("destination-write-refused")
                written += count
            os.fsync(fd)
            info = os.fstat(fd)
            expected_identity = (info.st_dev, info.st_ino, info.st_size,
                                 stat.S_IMODE(info.st_mode), info.st_uid)
            if expected_identity != (parent_before.st_dev, info.st_ino,
                                     SOURCE_SIZE, 0o600, os.getuid()):
                raise PatcherError("destination-identity-refused")
        except OSError as error:
            raise PatcherError("destination-write-refused") from error
        finally:
            os.close(fd)
        try:
            read_fd = os.open(destination_name, os.O_RDONLY | os.O_CLOEXEC |
                               os.O_NOFOLLOW, dir_fd=parent_fd)
        except OSError as error:
            raise PatcherError("destination-readback-open-refused") from error
        try:
            read_info = os.fstat(read_fd)
            if ((read_info.st_dev, read_info.st_ino, read_info.st_size,
                 stat.S_IMODE(read_info.st_mode), read_info.st_uid) !=
                    expected_identity):
                raise PatcherError("destination-readback-identity-refused")
            chunks: list[bytes] = []
            remaining = SOURCE_SIZE
            while remaining:
                chunk = os.read(read_fd, min(1024 * 1024, remaining))
                if not chunk:
                    raise PatcherError("destination-readback-refused")
                chunks.append(chunk)
                remaining -= len(chunk)
            if os.read(read_fd, 1):
                raise PatcherError("destination-readback-grown")
            result = b"".join(chunks)
        except OSError as error:
            raise PatcherError("destination-readback-refused") from error
        finally:
            os.close(read_fd)
        parent_after = os.fstat(parent_fd)
        if ((parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode))
                != (parent_before.st_dev, parent_before.st_ino,
                    stat.S_IMODE(parent_before.st_mode))):
            raise PatcherError("destination-parent-identity-refused")
        if (_words(result) != _target_words(branch) or
                _changed_offsets(data, result) != _branch_changed_offsets(branch)):
            raise PatcherError("destination-readback-refused")
        if hashlib.sha256(result).hexdigest() != hashlib.sha256(patched).hexdigest():
            raise PatcherError("destination-readback-refused")
        return hashlib.sha256(result).hexdigest()
    finally:
        os.close(parent_fd)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("branch", choices=BRANCHES)
    parser.add_argument("role")
    parser.add_argument("mode")
    parser.add_argument("status")
    parser.add_argument("source")
    parser.add_argument("destination")
    args = parser.parse_args()
    try:
        digest = create_derivative(Path(args.source), Path(args.destination),
                                   args.branch, args.role, args.mode, args.status)
    except (OSError, TypeError, ValueError):
        print("schema25 derivative refused: bounded-source-or-patch-failure",
              file=sys.stderr)
        return 125
    print(f"schema25-derivative-created;branch={args.branch};size={SOURCE_SIZE};"
          f"changed_bytes={len(_branch_changed_offsets(args.branch))};sha256={digest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
