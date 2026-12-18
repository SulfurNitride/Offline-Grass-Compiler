#!/usr/bin/env python3
"""Attest the exact selected-Proton inputs immediately before use.

The normal invocation opens all five profile inputs with O_NOFOLLOW, streams
bounded hashes from held descriptors, rechecks descriptor and pathname
identity, and then execs the Proton script while those descriptors remain
inherited by the new process.  The final pathname-to-exec operation still has
a small unavoidable path TOCTOU window; callers must use this wrapper for
each Proton invocation and must not describe it as immutable loaded-runtime
provenance.
"""

from __future__ import annotations

import hashlib
import os
import stat
import sys
from pathlib import Path
from typing import Mapping


PROFILE_ID = "ogc.selected-proton-10.0-5-input-v1"
PROFILE_DIGEST = "e06971db71aa65f8f0f04358c53973261e38dc65b086f0dd48abcd408db4dbb7"
PROFILE_INPUTS = (
    "proton_script",
    "wineserver",
    "wine64",
    "ntdll_unix",
    "ntdll_windows",
)
PROFILE_ENV = {
    "proton_script": "OGC_SELECTED_PROTON_SCRIPT",
    "wineserver": "OGC_SELECTED_PROTON_WINESERVER",
    "wine64": "OGC_SELECTED_PROTON_WINE64",
    "ntdll_unix": "OGC_SELECTED_PROTON_NTDLL_UNIX",
    "ntdll_windows": "OGC_SELECTED_PROTON_NTDLL_WINDOWS",
}
EXPECTED_HASHES = {
    "proton_script": "f07e19d289a4c7a1a9047bb123a2f630b54ceef1ee2ba0d96d1990a68055635e",
    "wineserver": "e41020169d5e5b2d15f65d4eb7a89c6a8542f7b90c696ff8a49af4d97bb42149",
    "wine64": "0dd90716479b5c3ae302b537547decdaee43ebd308dd6aa1e2216e2ed5875f35",
    "ntdll_unix": "fd63e771b1c4bbe65cea6bb5a0c672c0c686ccf1efa5ac01cff40319651fd7a3",
    "ntdll_windows": "99baec776c2574f97d3f0ae28328afe17500cb79f04c3ed95e0d744cfcb5de4f",
}
MAX_INPUT_BYTES = 512 * 1024 * 1024
MAX_AGGREGATE_BYTES = 1024 * 1024 * 1024
READ_CHUNK_BYTES = 64 * 1024
DIAGNOSTIC_ENV = "OGC_PROFILE_DIAGNOSTIC_FD"
MAX_DIAGNOSTIC_BYTES = 512
DIAGNOSTIC_CATEGORIES = frozenset({
    "attested",
    "profile-attested",
    "source-path-refused",
    "source-open-refused",
    "source-identity-refused",
    "source-hash-refused",
    "selected-profile-refused",
    "loader-compile-refused",
    "command-status-unavailable",
})


class ProfileError(ValueError):
    """A fail-closed selected-Proton profile refusal."""

    def __init__(self, message: str, category: str = "selected-profile-refused"):
        super().__init__(message)
        if category not in DIAGNOSTIC_CATEGORIES:
            raise ValueError("profile diagnostic category is not allowlisted")
        self.category = category


def _emit_diagnostic(category: str) -> bool:
    """Write one bounded status line and close the diagnostic descriptor.

    The descriptor is supplied only by an authenticated caller.  A malformed
    or unavailable descriptor is deliberately treated as no protocol rather
    than turning an arbitrary exception or path into retained diagnostics.
    """
    if category not in DIAGNOSTIC_CATEGORIES:
        return False
    value = os.environ.get(DIAGNOSTIC_ENV)
    # The protocol is optional for legacy callers.  Once the parent configures
    # the descriptor, however, a positive marker is mandatory and every FD or
    # write failure must fail closed.
    if value is None:
        return True
    if not value.isdigit():
        return False
    fd = int(value, 10)
    if fd < 3 or fd > 1_048_575:
        return False
    payload = f"profile-status={category}\n".encode("ascii")
    if len(payload) > MAX_DIAGNOSTIC_BYTES:
        return False
    success = False
    try:
        os.set_inheritable(fd, True)
        offset = 0
        while offset < len(payload):
            count = os.write(fd, payload[offset:])
            if count <= 0:
                break
            offset += count
        success = offset == len(payload)
    except OSError:
        success = False
    finally:
        try:
            os.close(fd)
        except OSError:
            success = False
        if success:
            os.environ.pop(DIAGNOSTIC_ENV, None)
    return success


def profile_digest(hashes: Mapping[str, str]) -> str:
    """Build the public deterministic profile digest from exact hashes."""
    try:
        lines = [
            "ogc.selected-proton-profile.v1",
            f"proton_script_sha256={hashes['proton_script']}",
            f"wineserver_sha256={hashes['wineserver']}",
            f"wine64_sha256={hashes['wine64']}",
            f"ntdll_unix_sha256={hashes['ntdll_unix']}",
            f"ntdll_windows_sha256={hashes['ntdll_windows']}",
            "",
        ]
    except KeyError as error:
        raise ProfileError("profile hash set is incomplete") from error
    return hashlib.sha256("\n".join(lines).encode("ascii")).hexdigest()


def _bounded_regular(info: os.stat_result, label: str) -> None:
    if not stat.S_ISREG(info.st_mode):
        raise ProfileError(f"{label} is not a regular file")
    if info.st_size < 1 or info.st_size > MAX_INPUT_BYTES:
        raise ProfileError(f"{label} exceeds the bounded profile input size")


def _canonical_input(path: str, label: str) -> str:
    if not isinstance(path, str) or not path or not os.path.isabs(path) or "\x00" in path:
        raise ProfileError(f"{label} is not an absolute path")
    if os.path.realpath(path) != path:
        raise ProfileError(f"{label} is not canonical")
    try:
        info = os.lstat(path)
    except OSError as error:
        raise ProfileError(f"{label} cannot be stated") from error
    if stat.S_ISLNK(info.st_mode):
        raise ProfileError(f"{label} is a symlink")
    _bounded_regular(info, label)
    return path


def _read_hash(fd: int, size: int, label: str, aggregate: list[int]) -> str:
    digest = hashlib.sha256()
    remaining = size
    os.lseek(fd, 0, os.SEEK_SET)
    while remaining:
        request = min(remaining, READ_CHUNK_BYTES)
        chunk = os.read(fd, request)
        if not chunk or len(chunk) > request:
            raise ProfileError(f"{label} ended during bounded hashing")
        digest.update(chunk)
        remaining -= len(chunk)
        aggregate[0] += len(chunk)
        if aggregate[0] > MAX_AGGREGATE_BYTES:
            raise ProfileError("selected-Proton profile aggregate exceeds its bound")
    return digest.hexdigest()


def _verify_descriptor(
    name: str,
    path: str,
    fd: int,
    expected_hash: str,
    aggregate: list[int],
    phase: str,
) -> str:
    before = os.fstat(fd)
    _bounded_regular(before, name)
    path_before = os.lstat(path)
    if stat.S_ISLNK(path_before.st_mode) or os.path.realpath(path) != path:
        raise ProfileError(f"{name} namespace is not canonical during {phase}")
    if (path_before.st_dev, path_before.st_ino, path_before.st_mode,
            path_before.st_size) != (before.st_dev, before.st_ino,
                                      before.st_mode, before.st_size):
        raise ProfileError(f"{name} namespace changed during {phase} open")
    digest = _read_hash(fd, before.st_size, name, aggregate)
    after = os.fstat(fd)
    if (after.st_dev, after.st_ino, after.st_mode, after.st_size) != (
            before.st_dev, before.st_ino, before.st_mode, before.st_size):
        raise ProfileError(f"{name} descriptor changed during {phase} hashing")
    path_after = os.lstat(path)
    if stat.S_ISLNK(path_after.st_mode) or os.path.realpath(path) != path:
        raise ProfileError(f"{name} namespace changed after {phase} hashing")
    if (path_after.st_dev, path_after.st_ino, path_after.st_mode,
            path_after.st_size) != (before.st_dev, before.st_ino,
                                     before.st_mode, before.st_size):
        raise ProfileError(f"{name} namespace changed after {phase} hashing")
    if digest != expected_hash:
        raise ProfileError(f"{name} hash does not match selected-Proton profile")
    return digest


def _open_and_attest(
    paths: Mapping[str, str],
    *,
    expected_hashes: Mapping[str, str],
    expected_profile_id: str,
    expected_profile_digest: str,
    enforce_public_contract: bool = True,
) -> tuple[list[tuple[str, int]], dict[str, str]]:
    if enforce_public_contract and (
            expected_profile_id != PROFILE_ID or expected_profile_digest != PROFILE_DIGEST):
        raise ProfileError("selected-Proton profile contract is not exact")
    if set(paths) != set(PROFILE_INPUTS) or set(expected_hashes) != set(PROFILE_INPUTS):
        raise ProfileError("selected-Proton profile inputs are incomplete")
    for name in PROFILE_INPUTS:
        value = expected_hashes[name]
        if not isinstance(value, str) or len(value) != 64 or any(
                character not in "0123456789abcdef" for character in value):
            raise ProfileError(f"{name} expected hash is not lowercase SHA-256")

    descriptors: list[tuple[str, int]] = []
    observed: dict[str, str] = {}
    aggregate = [0]
    try:
        for name in PROFILE_INPUTS:
            path = _canonical_input(paths[name], name)
            fd = -1
            try:
                # Python 3 makes os.open descriptors non-inheritable by
                # default (PEP 446). Explicitly mark each descriptor
                # inheritable only after the O_NOFOLLOW open succeeds; the
                # exact descriptors then survive the Proton image exec.
                fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
                os.set_inheritable(fd, True)
            except (OSError, ValueError) as error:
                if fd >= 0:
                    try:
                        os.close(fd)
                    except OSError:
                        pass
                raise ProfileError(f"{name} cannot be opened without following symlinks") from error
            descriptors.append((name, fd))
            observed[name] = _verify_descriptor(
                name, path, fd, expected_hashes[name], aggregate, "initial")
        if profile_digest(observed) != expected_profile_digest:
            raise ProfileError("selected-Proton profile digest does not match")
        # Rehash and re-stat every held descriptor immediately before the
        # wrapped Proton exec. This second bounded pass is intentional: the
        # final profile decision must not rely on only the initial hash.
        final_aggregate = [0]
        final_observed = {
            name: _verify_descriptor(
                name, paths[name], fd, expected_hashes[name],
                final_aggregate, "final")
            for name, fd in descriptors
        }
        if final_observed != observed or profile_digest(final_observed) != expected_profile_digest:
            raise ProfileError("selected-Proton profile changed during final verification")
        return descriptors, observed
    except BaseException:
        for _, fd in descriptors:
            try:
                os.close(fd)
            except OSError:
                pass
        raise


def attest_profile(
    paths: Mapping[str, str],
    *,
    expected_hashes: Mapping[str, str] = EXPECTED_HASHES,
    expected_profile_id: str = PROFILE_ID,
    expected_profile_digest: str = PROFILE_DIGEST,
) -> dict[str, str]:
    """Verify a profile and close its descriptors after the static gate."""
    descriptors, observed = _open_and_attest(
        paths, expected_hashes=expected_hashes,
        expected_profile_id=expected_profile_id,
        expected_profile_digest=expected_profile_digest,
    )
    for _, fd in descriptors:
        os.close(fd)
    return observed


def _environment_paths() -> dict[str, str]:
    result: dict[str, str] = {}
    for name, variable in PROFILE_ENV.items():
        value = os.environ.get(variable)
        if value is None:
            raise ProfileError(f"{variable} is missing")
        result[name] = value
    return result


def main(argv: list[str]) -> int:
    verify_only = argv == ["--verify-only"]
    malformed_verify_only = bool(argv and argv[0] == "--verify-only" and not verify_only)
    proton_arguments = [] if verify_only else argv
    try:
        paths = _environment_paths()
        descriptors, _ = _open_and_attest(
            paths, expected_hashes=EXPECTED_HASHES,
            expected_profile_id=os.environ.get("OGC_SELECTED_PROTON_PROFILE_ID", ""),
            expected_profile_digest=os.environ.get("OGC_SELECTED_PROTON_PROFILE_SHA256", ""),
        )
        if malformed_verify_only:
            for _, fd in descriptors:
                os.close(fd)
            _emit_diagnostic("selected-profile-refused")
            return 125
        if verify_only:
            for _, fd in descriptors:
                os.close(fd)
            return 0 if _emit_diagnostic("attested") else 125
        # The descriptors intentionally stay open across exec. The path-based
        # exec is revalidated immediately above, but cannot be made atomic with
        # the pathname lookup; this residual TOCTOU is documented and bounded.
        if not _emit_diagnostic("profile-attested"):
            for _, fd in descriptors:
                os.close(fd)
            return 125
        os.execv(paths["proton_script"], [paths["proton_script"], *proton_arguments])
    except ProfileError as error:
        _emit_diagnostic(error.category)
        print("selected Proton profile refused", file=sys.stderr)
        return 1
    except OSError:
        _emit_diagnostic("command-status-unavailable")
        return 125
    return 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
