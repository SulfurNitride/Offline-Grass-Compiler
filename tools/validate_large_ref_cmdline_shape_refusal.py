#!/usr/bin/env python3
"""Validate the private, diagnostic-only cmdline-shape refusal artifact."""

from __future__ import annotations

import argparse
import hashlib
import os
import stat
import sys
from pathlib import Path

import large_ref_root_census as census


MAX_ARTIFACT_BYTES = census.MAX_EVENT_BYTES * 4


def _read_artifact(directory_fd: int, expected_device: int, expected_inode: int) -> bytes | None:
    info = os.fstat(directory_fd)
    if (not stat.S_ISDIR(info.st_mode) or info.st_dev != expected_device or
            info.st_ino != expected_inode):
        raise census.CensusError("cmdline-shape capture descriptor identity changed")
    try:
        fd = os.open(
            census.CMDLINE_SHAPE_FILENAME,
            os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=directory_fd,
        )
    except OSError as error:
        if error.errno == 2:
            return None
        raise census.CensusError("cmdline-shape refusal artifact cannot be opened safely") from error
    try:
        held = os.fstat(fd)
        if (not stat.S_ISREG(held.st_mode) or stat.S_IMODE(held.st_mode) != 0o600 or
                held.st_size <= 0 or held.st_size > MAX_ARTIFACT_BYTES):
            raise census.CensusError("cmdline-shape refusal artifact is not bounded private data")
        payload = census._safe_read_fd(fd, MAX_ARTIFACT_BYTES)
        after = os.fstat(fd)
        if (after.st_dev, after.st_ino, after.st_size) != (held.st_dev, held.st_ino, held.st_size):
            raise census.CensusError("cmdline-shape refusal artifact changed during read")
        entry = os.stat(
            census.CMDLINE_SHAPE_FILENAME,
            dir_fd=directory_fd,
            follow_symlinks=False,
        )
        if (not stat.S_ISREG(entry.st_mode) or stat.S_IMODE(entry.st_mode) != 0o600 or
                (entry.st_dev, entry.st_ino, entry.st_size) !=
                (held.st_dev, held.st_ino, held.st_size)):
            raise census.CensusError("cmdline-shape refusal artifact namespace changed")
        digest_fd = os.open(
            census.CMDLINE_SHAPE_FILENAME + ".sha256",
            os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC,
            dir_fd=directory_fd,
        )
        try:
            digest_info = os.fstat(digest_fd)
            if (not stat.S_ISREG(digest_info.st_mode) or stat.S_IMODE(digest_info.st_mode) != 0o600 or
                    digest_info.st_size > 4096):
                raise census.CensusError("cmdline-shape refusal hash sidecar is not bounded private data")
            digest_payload = census._safe_read_fd(digest_fd, 4096)
            digest_after = os.fstat(digest_fd)
            if (digest_after.st_dev, digest_after.st_ino, digest_after.st_size) != (
                    digest_info.st_dev, digest_info.st_ino, digest_info.st_size):
                raise census.CensusError("cmdline-shape refusal hash sidecar changed during read")
        finally:
            os.close(digest_fd)
        expected_digest = hashlib.sha256(payload).hexdigest()
        expected_sidecar = (expected_digest + "  " + census.CMDLINE_SHAPE_FILENAME + "\n").encode("ascii")
        if digest_payload != expected_sidecar:
            raise census.CensusError("cmdline-shape refusal hash sidecar mismatch")
        try:
            digest_entry = os.stat(
                census.CMDLINE_SHAPE_FILENAME + ".sha256",
                dir_fd=directory_fd,
                follow_symlinks=False,
            )
        except OSError as error:
            raise census.CensusError("cmdline-shape refusal hash sidecar disappeared") from error
        if (not stat.S_ISREG(digest_entry.st_mode) or stat.S_IMODE(digest_entry.st_mode) != 0o600 or
                (digest_entry.st_dev, digest_entry.st_ino, digest_entry.st_size) !=
                (digest_info.st_dev, digest_info.st_ino, digest_info.st_size)):
            raise census.CensusError("cmdline-shape refusal hash sidecar namespace changed")
        return payload
    finally:
        os.close(fd)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture-dir-fd", type=int, required=True)
    parser.add_argument("--capture-device", type=int, required=True)
    parser.add_argument("--capture-inode", type=int, required=True)
    parser.add_argument("--expected-nonce", required=True)
    parser.add_argument("--expected-case", required=True)
    parser.add_argument("--expected-worldspace", required=True)
    parser.add_argument("--expected-exe", "--expected-exe-sha256", dest="expected_exe", required=True)
    parser.add_argument(
        "--expected-address-library", "--expected-address-library-sha256",
        dest="expected_address_library", required=True,
    )
    parser.add_argument(
        "--expected-target-input", "--expected-target-input-sha256",
        dest="expected_target_input", required=True,
    )
    return parser


def main(argv: list[str]) -> int:
    args = build_parser().parse_args(argv)
    try:
        payload = _read_artifact(args.capture_dir_fd, args.capture_device, args.capture_inode)
        if payload is None:
            return 1
        census.parse_cmdline_shape_refusal_bytes(
            payload,
            expected_nonce=args.expected_nonce,
            expected_case=args.expected_case,
            expected_worldspace=args.expected_worldspace,
            expected_exe=args.expected_exe,
            expected_address_library=args.expected_address_library,
            expected_target_input=args.expected_target_input,
        )
        return 0
    except (census.CensusError, OSError, ValueError) as error:
        print(f"cmdline-shape refusal validation failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
