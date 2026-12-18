#!/usr/bin/env python3
"""Public parity check for the exact controlled owner-rotation bridge seam.

The probe is a test-only executable.  It accepts no input and emits only
bounded aggregate fields.  The expected quaternion is produced by the
authenticated numeric arithmetic used by the owner-rotation candidate tool;
the fixed public matrix and reciprocal operation order remain the only input.
"""

from __future__ import annotations

import hashlib
import os
import pathlib
import re
import stat
import subprocess
import sys
import unittest
from tempfile import TemporaryDirectory
from types import ModuleType


ROOT = pathlib.Path(__file__).resolve().parents[1]
OWNER_SOURCE = ROOT / "tools" / "admit_owner_rotation_candidates.py"
OWNER_SOURCE_SHA256 = "1771ac785d12bd4d51a88687f6fb2349419a859b0f8d15a209a71c8566bc5638"
CONTROLLED_OWNER = [
    0x3DCCF3BF, 0xBF7EB702, 0,
    0x3F7EB702, 0x3DCCF3BF, 0,
    0, 0, 0x3F800000,
]
EXPECTED_DIGEST = "1c9c058ff46d6c4f"
OUTPUT_RE = re.compile(
    r"^owner-rotation-bridge-parity schema=1 accepted=1 "
    r"quaternion_lanes=4 motion_lanes=9 comparison_digest=([0-9a-f]{16})\n?$"
)


MAX_SOURCE_BYTES = 2 * 1024 * 1024


def _owner_directory(info: os.stat_result) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise RuntimeError("owner source directory authentication refused")


def _owner_regular(info: os.stat_result) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise RuntimeError("owner source file authentication refused")


def _read_exact(fd: int, size: int) -> bytes:
    payload = bytearray()
    while len(payload) < size:
        chunk = os.read(fd, min(64 * 1024, size - len(payload)))
        if not chunk:
            raise RuntimeError("owner source short read")
        payload.extend(chunk)
    if os.read(fd, 1):
        raise RuntimeError("owner source grew")
    return bytes(payload)


def _read_authenticated_owner_source(
    path: pathlib.Path | None = None,
    expected_sha256: str | None = None,
) -> bytes:
    """Read the candidate tool through held no-follow descriptors.

    The returned bytes are the only input subsequently compiled by
    ``_load_owner_source``.  In particular, this function never reopens the
    pathname for hashing or execution after the descriptor is closed.
    """
    path = OWNER_SOURCE if path is None else path
    expected_sha256 = (
        OWNER_SOURCE_SHA256 if expected_sha256 is None else expected_sha256
    )
    if path.name != OWNER_SOURCE.name or path.parent.name != "tools":
        raise RuntimeError("owner source path contract refused")
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    directory_flags = flags | os.O_DIRECTORY
    root_fd = tools_fd = source_fd = -1
    try:
        root_fd = os.open(path.parent.parent, directory_flags)
        root_before = os.fstat(root_fd)
        _owner_directory(root_before)
        tools_fd = os.open(path.parent.name, directory_flags, dir_fd=root_fd)
        tools_before = os.fstat(tools_fd)
        _owner_directory(tools_before)
        source_fd = os.open(path.name, flags, dir_fd=tools_fd)
        source_before = os.fstat(source_fd)
        _owner_regular(source_before)
        if source_before.st_size < 1 or source_before.st_size > MAX_SOURCE_BYTES:
            raise RuntimeError("owner source size refused")
        payload = _read_exact(source_fd, source_before.st_size)
        source_after = os.fstat(source_fd)
        _owner_regular(source_after)
        source_identity = (
            source_before.st_dev,
            source_before.st_ino,
            source_before.st_size,
            stat.S_IMODE(source_before.st_mode),
        )
        if source_identity != (
            source_after.st_dev,
            source_after.st_ino,
            source_after.st_size,
            stat.S_IMODE(source_after.st_mode),
        ):
            raise RuntimeError("owner source identity changed")
        entry = os.stat(path.name, dir_fd=tools_fd, follow_symlinks=False)
        _owner_regular(entry)
        if source_identity != (
            entry.st_dev,
            entry.st_ino,
            entry.st_size,
            stat.S_IMODE(entry.st_mode),
        ):
            raise RuntimeError("owner source entry changed")
        root_after = os.fstat(root_fd)
        tools_after = os.fstat(tools_fd)
        _owner_directory(root_after)
        _owner_directory(tools_after)
        if (
            root_before.st_dev,
            root_before.st_ino,
            stat.S_IMODE(root_before.st_mode),
        ) != (
            root_after.st_dev,
            root_after.st_ino,
            stat.S_IMODE(root_after.st_mode),
        ) or (
            tools_before.st_dev,
            tools_before.st_ino,
            stat.S_IMODE(tools_before.st_mode),
        ) != (
            tools_after.st_dev,
            tools_after.st_ino,
            stat.S_IMODE(tools_after.st_mode),
        ):
            raise RuntimeError("owner source parent identity changed")
        if hashlib.sha256(payload).hexdigest() != expected_sha256:
            raise RuntimeError("owner source hash refused")
        return payload
    except OSError as error:
        raise RuntimeError("owner source descriptor authentication refused") from error
    finally:
        for fd in (source_fd, tools_fd, root_fd):
            if fd >= 0:
                os.close(fd)


def _load_owner_source() -> ModuleType:
    payload = _read_authenticated_owner_source()
    module = ModuleType("owner_rotation_for_parity")
    # The authenticated bytes, not this metadata pathname, are compiled.  The
    # candidate module uses its project-relative root to locate its own
    # separately authenticated arithmetic dependency.
    module.__file__ = str(OWNER_SOURCE)
    sys.modules[module.__name__] = module
    try:
        exec(compile(payload, module.__file__, "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise RuntimeError("owner source compilation refused") from error
    return module


def _fnv1a(words: list[int]) -> str:
    digest = 1469598103934665603
    for word in words:
        for byte in range(4):
            digest ^= (word >> (byte * 8)) & 0xFF
            digest = (digest * 1099511628211) & ((1 << 64) - 1)
    return f"{digest:016x}"


def run_probe(probe: str) -> str:
    try:
        completed = subprocess.run(
            [probe],
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            check=False,
            timeout=5,
        )
    except (OSError, subprocess.TimeoutExpired) as error:
        raise AssertionError("owner bridge probe failed closed") from error
    if completed.returncode != 0 or len(completed.stdout) > 256:
        raise AssertionError("owner bridge probe result refused")
    try:
        return completed.stdout.decode("ascii")
    except UnicodeDecodeError as error:
        raise AssertionError("owner bridge probe encoding refused") from error


def _probe_digest_matches(
    payload: str, reciprocal_digest: str, divide_digest: str
) -> bool:
    match = OUTPUT_RE.fullmatch(payload)
    return (
        match is not None
        and match.group(1) == reciprocal_digest
        and match.group(1) != divide_digest
    )


def _reference_digests(owner: ModuleType) -> tuple[str, str]:
    arithmetic = owner._load_admission()
    reciprocal_quaternion = owner._reciprocal_trace(
        arithmetic, CONTROLLED_OWNER, "row-major"
    )
    reciprocal_motion12 = arithmetic.evaluate_candidate(
        reciprocal_quaternion,
        (
            "sign-mask-vector-low-zero-high-sign",
            "scalar-one-vector",
            "sign-mask-vector-middle-zero",
        ),
    )
    reciprocal_motion = [
        reciprocal_motion12[index] for index in (0, 1, 2, 4, 5, 6, 8, 9, 10)
    ]
    divide_quaternion = owner._convert_f32(
        arithmetic, CONTROLLED_OWNER, "row-major", "trace"
    )
    divide_motion12 = arithmetic.evaluate_candidate(
        divide_quaternion,
        (
            "sign-mask-vector-low-zero-high-sign",
            "scalar-one-vector",
            "sign-mask-vector-middle-zero",
        ),
    )
    divide_motion = [
        divide_motion12[index] for index in (0, 1, 2, 4, 5, 6, 8, 9, 10)
    ]
    if reciprocal_quaternion == divide_quaternion:
        raise RuntimeError("owner rotation candidate distinction refused")
    return (
        _fnv1a(reciprocal_quaternion + reciprocal_motion),
        _fnv1a(divide_quaternion + divide_motion),
    )


class NativeOwnerRotationBridgeParityTests(unittest.TestCase):
    def test_public_reciprocal_model_matches_probe_aggregate(self) -> None:
        owner = _load_owner_source()
        reciprocal_digest, divide_digest = _reference_digests(owner)
        self.assertNotEqual(reciprocal_digest, divide_digest)
        self.assertEqual(reciprocal_digest, EXPECTED_DIGEST)

    def test_only_reciprocal_aggregate_is_accepted(self) -> None:
        owner = _load_owner_source()
        reciprocal_digest, divide_digest = _reference_digests(owner)
        prefix = (
            "owner-rotation-bridge-parity schema=1 accepted=1 "
            "quaternion_lanes=4 motion_lanes=9 comparison_digest="
        )
        self.assertTrue(
            _probe_digest_matches(prefix + reciprocal_digest + "\n", reciprocal_digest, divide_digest)
        )
        self.assertFalse(
            _probe_digest_matches(prefix + divide_digest + "\n", reciprocal_digest, divide_digest)
        )
        altered = reciprocal_digest[:-1] + ("0" if reciprocal_digest[-1] != "0" else "1")
        self.assertFalse(
            _probe_digest_matches(prefix + altered + "\n", reciprocal_digest, divide_digest)
        )

    def test_probe_emits_only_bounded_aggregate(self) -> None:
        if "--probe" not in sys.argv:
            self.skipTest("probe path is supplied by CTest")
        position = sys.argv.index("--probe")
        if position + 1 >= len(sys.argv):
            self.fail("probe path missing")
        payload = run_probe(sys.argv[position + 1])
        match = OUTPUT_RE.fullmatch(payload)
        self.assertIsNotNone(match)
        assert match is not None
        self.assertEqual(match.group(1), EXPECTED_DIGEST)
        self.assertNotIn("0x", payload)
        self.assertNotIn("/", payload)

    def test_owner_source_authentication_precedes_execution(self) -> None:
        with self.assertRaises(RuntimeError):
            _read_authenticated_owner_source(expected_sha256="0" * 64)

    def test_owner_source_loader_rejects_temporary_symlink_and_mode(self) -> None:
        source_bytes = _read_authenticated_owner_source()
        with TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            tools = root / "tools"
            tools.mkdir(mode=0o700)
            source = tools / OWNER_SOURCE.name
            source.write_bytes(source_bytes)
            source.chmod(0o600)
            self.assertEqual(
                _read_authenticated_owner_source(
                    source, hashlib.sha256(source_bytes).hexdigest()
                ),
                source_bytes,
            )
            source.unlink()
            outside = root / "outside"
            outside.write_bytes(source_bytes)
            outside.chmod(0o600)
            source.symlink_to(outside)
            with self.assertRaises(RuntimeError):
                _read_authenticated_owner_source(
                    source, hashlib.sha256(source_bytes).hexdigest()
                )
            source.unlink()
            source.write_bytes(b"raise RuntimeError('untrusted')\n")
            source.chmod(0o600)
            with self.assertRaises(RuntimeError):
                _read_authenticated_owner_source(source, hashlib.sha256(source_bytes).hexdigest())
            source.unlink()
            source.write_bytes(source_bytes)
            source.chmod(0o666)
            with self.assertRaises(RuntimeError):
                _read_authenticated_owner_source(
                    source, hashlib.sha256(source_bytes).hexdigest()
                )

    def test_owner_bridge_has_no_production_reachability(self) -> None:
        allowed = {"NativeOwnerRotationBridge.cpp", "NativeCapsulePlacement.cpp"}
        for source in (ROOT / "offline" / "src").glob("*.cpp"):
            if source.name in allowed:
                continue
            self.assertNotIn(
                "EvaluateNativeOwnerRotationBridge",
                source.read_text(encoding="utf-8"),
                source.name,
            )


def run_parity(probe: str) -> int:
    owner = _load_owner_source()
    expected_digest, divide_digest = _reference_digests(owner)
    if expected_digest == divide_digest:
        print("owner-rotation-parity refused: candidate-not-distinct", file=sys.stderr)
        return 2
    payload = run_probe(probe)
    if not _probe_digest_matches(payload, expected_digest, divide_digest):
        print("owner-rotation-parity refused: aggregate-mismatch", file=sys.stderr)
        return 2
    print(
        "owner-rotation-bridge-parity "
        f"schema=1 accepted=1 quaternion_lanes=4 motion_lanes=9 "
        f"comparison_digest={expected_digest}"
    )
    return 0


if __name__ == "__main__":
    if "--probe" in sys.argv:
        if len(sys.argv) != 3 or sys.argv[1] != "--probe":
            print("owner-rotation-parity refused: probe-argument", file=sys.stderr)
            raise SystemExit(2)
        raise SystemExit(run_parity(sys.argv[2]))
    unittest.main()
