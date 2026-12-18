#!/usr/bin/env python3
"""Create the ignored trace-positive owner-rotation derivative.

This is deliberately a closed patcher for the retained private pine05 source.
It validates the exact source identity and the nine original owner words,
changes exactly the audited differing bytes in those nine words, and verifies that every other byte is
unchanged.  It emits only bounded status text; the derivative remains under
captures/private/ and is never tracked.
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
MATRIX_OFFSET = 1281
EXPECTED_WORDS = (
    0x00000000, 0xBF800000, 0xB7BAC000,
    0x3AC92F00, 0x37BA8000, 0xBF7FFFEC,
    0x3F7FFFEC, 0x33000000, 0x3AC92E00,
)
TRACE_POSITIVE_WORDS = (
    0x3DCCF3BF, 0xBF7EB702, 0x00000000,
    0x3F7EB702, 0x3DCCF3BF, 0x00000000,
    0x00000000, 0x00000000, 0x3F800000,
)
WORD_BYTES = 4
PATCH_BYTES = len(EXPECTED_WORDS) * WORD_BYTES
EXPECTED_CHANGED_OFFSETS = tuple(
    MATRIX_OFFSET + index * WORD_BYTES + byte
    for index, (source_word, target_word) in enumerate(
        zip(EXPECTED_WORDS, TRACE_POSITIVE_WORDS)
    )
    for byte in range(WORD_BYTES)
    if ((source_word >> (byte * 8)) & 0xFF) !=
       ((target_word >> (byte * 8)) & 0xFF)
)
MAX_PATH_BYTES = 4096


def _read_regular(path: Path) -> bytes:
    if len(os.fsencode(path)) > MAX_PATH_BYTES or not path.is_absolute():
        raise ValueError("source-path-refused")
    before = os.lstat(path)
    if (stat.S_ISLNK(before.st_mode) or not stat.S_ISREG(before.st_mode) or
            before.st_uid != os.getuid() or stat.S_IMODE(before.st_mode) & 0o022 or
            before.st_size != SOURCE_SIZE):
        raise ValueError("source-identity-refused")
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        held = os.fstat(fd)
        if (held.st_dev, held.st_ino, held.st_mode, held.st_uid, held.st_size) != (
                before.st_dev, before.st_ino, before.st_mode, before.st_uid,
                before.st_size):
            raise ValueError("source-identity-refused")
        chunks = []
        remaining = held.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise ValueError("source-read-refused")
            chunks.append(chunk)
            remaining -= len(chunk)
        data = b"".join(chunks)
        after = os.fstat(fd)
        path_after = os.lstat(path)
        if ((after.st_dev, after.st_ino, after.st_mode, after.st_uid, after.st_size) !=
                (held.st_dev, held.st_ino, held.st_mode, held.st_uid, held.st_size) or
                stat.S_ISLNK(path_after.st_mode) or
                (path_after.st_dev, path_after.st_ino, path_after.st_mode,
                 path_after.st_uid, path_after.st_size) !=
                (held.st_dev, held.st_ino, held.st_mode, held.st_uid, held.st_size)):
            raise ValueError("source-identity-refused")
    finally:
        os.close(fd)
    if hashlib.sha256(data).hexdigest() != SOURCE_SHA256:
        raise ValueError("source-hash-refused")
    return data


def _words(data: bytes) -> tuple[int, ...]:
    return tuple(int.from_bytes(data[MATRIX_OFFSET + i * WORD_BYTES:
                                     MATRIX_OFFSET + (i + 1) * WORD_BYTES],
                                "little")
                 for i in range(len(EXPECTED_WORDS)))


def create_derivative(source: Path, destination: Path) -> str:
    if not destination.is_absolute() or len(os.fsencode(destination)) > MAX_PATH_BYTES:
        raise ValueError("destination-path-refused")
    if destination.exists() or destination.is_symlink():
        raise ValueError("destination-exists")
    data = _read_regular(source)
    if _words(data) != EXPECTED_WORDS:
        raise ValueError("source-owner-matrix-refused")
    patched = bytearray(data)
    for index, word in enumerate(TRACE_POSITIVE_WORDS):
        start = MATRIX_OFFSET + index * WORD_BYTES
        patched[start:start + WORD_BYTES] = word.to_bytes(WORD_BYTES, "little")
    changed = [i for i, (left, right) in enumerate(zip(data, patched)) if left != right]
    expected_changed = list(EXPECTED_CHANGED_OFFSETS)
    if changed != expected_changed or len(changed) != len(expected_changed):
        raise ValueError("patch-shape-refused")
    destination.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    fd = os.open(destination, os.O_WRONLY | os.O_CREAT | os.O_EXCL |
                  os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
    try:
        written = 0
        while written < len(patched):
            count = os.write(fd, patched[written:])
            if count <= 0:
                raise ValueError("destination-write-refused")
            written += count
        os.fsync(fd)
        info = os.fstat(fd)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != SOURCE_SIZE):
            raise ValueError("destination-identity-refused")
    finally:
        os.close(fd)
    result = destination.read_bytes()
    if len(result) != SOURCE_SIZE or _words(result) != TRACE_POSITIVE_WORDS:
        raise ValueError("destination-readback-refused")
    if any(result[i] != data[i] for i in range(len(data))
           if i not in expected_changed):
        raise ValueError("destination-unchanged-bytes-refused")
    os.chmod(destination, 0o600)
    return hashlib.sha256(result).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source")
    parser.add_argument("destination")
    args = parser.parse_args()
    try:
        digest = create_derivative(Path(args.source), Path(args.destination))
    except (OSError, ValueError, TypeError):
        print("controlled trace derivative refused: bounded-source-or-patch-failure",
              file=sys.stderr)
        return 125
    print(f"controlled-trace-derivative-created;size={SOURCE_SIZE};changed_bytes={len(EXPECTED_CHANGED_OFFSETS)};sha256={digest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
