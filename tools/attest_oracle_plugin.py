#!/usr/bin/env python3
"""Authenticate the reviewed GrassOracle PE before private setup.

This is a prelaunch artifact gate, not immutable executable provenance.  The
gate holds one O_NOFOLLOW descriptor, streams a bounded SHA-256, and checks
the descriptor and canonical pathname identity before and after the read.
The executable is still invoked by pathname later; that path-to-exec TOCTOU
window is retained explicitly by the caller's contract.

The three byte markers are compatibility diagnostics for detecting a stale or
incompatible build.  They are never used as the artifact identity: only the
reviewed expected SHA-256 binds the selected file.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import stat
import sys


DEFAULT_PLUGIN_SHA256 = (
    "b7288e3bda8d577d452acbe75e54c0ef0c428aa7f0ca9533d1c803c93df0518c"
)
MAX_PLUGIN_BYTES = 512 * 1024 * 1024
READ_CHUNK_BYTES = 64 * 1024
REQUIRED_MARKERS = (
    b"main-module-selected-proton-mapped-image-attested",
    b'{"schema":3,"event":"',
    b"large-ref-merge-admission",
)


class PluginAttestationError(ValueError):
    """A fail-closed plugin artifact refusal."""


def _expected_digest(value: str) -> str:
    if (
        not isinstance(value, str)
        or len(value) != 64
        or any(character not in "0123456789abcdef" for character in value)
    ):
        raise PluginAttestationError("expected plugin digest is not lowercase SHA-256")
    return value


def _regular_bounded(info: os.stat_result, label: str) -> None:
    if not stat.S_ISREG(info.st_mode):
        raise PluginAttestationError(f"{label} is not a regular file")
    if info.st_size < 1 or info.st_size > MAX_PLUGIN_BYTES:
        raise PluginAttestationError(f"{label} exceeds the bounded plugin input size")


def _canonical_regular_path(path: str) -> str:
    if not isinstance(path, str) or not path or not os.path.isabs(path) or "\x00" in path:
        raise PluginAttestationError("plugin path is not absolute")
    try:
        canonical = os.path.realpath(path)
        if canonical != path:
            raise PluginAttestationError("plugin path is not canonical")
        namespace = os.lstat(path)
    except OSError as error:
        raise PluginAttestationError("plugin path cannot be stated") from error
    if stat.S_ISLNK(namespace.st_mode):
        raise PluginAttestationError("plugin path is a symlink")
    _regular_bounded(namespace, "plugin path")
    return path


def _same_identity(left: os.stat_result, right: os.stat_result) -> bool:
    return (
        left.st_dev,
        left.st_ino,
        left.st_mode,
        left.st_size,
    ) == (
        right.st_dev,
        right.st_ino,
        right.st_mode,
        right.st_size,
    )


def _attest_open_descriptor(fd: int, path: str, expected: str) -> tuple[str, tuple[bytes, ...]]:
    before = os.fstat(fd)
    _regular_bounded(before, "held plugin")
    path_before = os.stat(path, follow_symlinks=False)
    if not _same_identity(before, path_before):
        raise PluginAttestationError("plugin namespace changed while opening")

    digest = hashlib.sha256()
    remaining = before.st_size
    found = [False] * len(REQUIRED_MARKERS)
    # Keep only enough trailing bytes to detect a marker crossing chunk
    # boundaries; never retain the PE in memory.
    tail = b""
    os.lseek(fd, 0, os.SEEK_SET)
    while remaining:
        request = min(remaining, READ_CHUNK_BYTES)
        chunk = os.read(fd, request)
        if not chunk or len(chunk) > request:
            raise PluginAttestationError("plugin ended during bounded hashing")
        digest.update(chunk)
        window = tail + chunk
        for index, marker in enumerate(REQUIRED_MARKERS):
            if not found[index] and marker in window:
                found[index] = True
        tail = window[-max(len(marker) for marker in REQUIRED_MARKERS) + 1 :]
        remaining -= len(chunk)

    after = os.fstat(fd)
    path_after = os.stat(path, follow_symlinks=False)
    if not _same_identity(before, after) or not _same_identity(before, path_after):
        raise PluginAttestationError("plugin identity changed after bounded hashing")
    observed = digest.hexdigest()
    if observed != expected:
        raise PluginAttestationError("plugin SHA-256 does not match reviewed artifact")
    if not all(found):
        raise PluginAttestationError("plugin compatibility marker is missing")
    return observed, tuple(REQUIRED_MARKERS[index] for index, present in enumerate(found) if present)


def attest_plugin(path: str, expected_sha256: str) -> str:
    """Return the reviewed digest after a complete bounded held-FD check."""
    expected = _expected_digest(expected_sha256)
    canonical = _canonical_regular_path(path)
    fd = -1
    try:
        flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_CLOEXEC", 0)
        fd = os.open(canonical, flags)
        observed, _ = _attest_open_descriptor(fd, canonical, expected)
        return observed
    except OSError as error:
        raise PluginAttestationError("plugin cannot be opened safely") from error
    finally:
        if fd >= 0:
            try:
                os.close(fd)
            except OSError:
                pass


def _parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--path", required=True)
    parser.add_argument("--expected-sha256", required=True)
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = _parse_args(sys.argv[1:] if argv is None else argv)
    try:
        observed = attest_plugin(args.path, args.expected_sha256)
    except PluginAttestationError as error:
        print(f"plugin prelaunch attestation refused: {error}", file=sys.stderr)
        return 1
    print(f"attested sha256={observed}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
