#!/usr/bin/env python3
"""Small, Linux-only containment primitives for the REFR capture runner.

The runner uses identity snapshots instead of trusting paths after a hash or
directory check.  Every accepted private root is owner-only, regular input
files are single-link non-symlinks, and writes are create-new/replace-atomic
inside a revalidated directory identity.
"""

from __future__ import annotations

import argparse
import dataclasses
import errno
import hashlib
import json
import os
import secrets
import shutil
import stat
import sys
import tempfile
from pathlib import Path


class SecurityError(ValueError):
    """A path, identity, ownership, or permission check failed."""


ORACLE_LOG_MAX_BYTES = 16 * 1024 * 1024
ORACLE_LOG_DISCOVERY_CODES = {
    "found": 0,
    "missing": 3,
    "multiple": 4,
    "symlink": 5,
    "hardlink": 6,
    "oversize": 7,
    "unsafe": 8,
}


@dataclasses.dataclass(frozen=True)
class OracleLogDiscovery:
    """Result of bounded, no-follow GrassOracle.log discovery."""

    status: str
    path: Path | None = None
    identity: "Identity | None" = None

    @property
    def exit_code(self) -> int:
        return ORACLE_LOG_DISCOVERY_CODES[self.status]


@dataclasses.dataclass(frozen=True)
class Identity:
    device: int
    inode: int
    size: int
    mtime_ns: int
    ctime_ns: int

    @classmethod
    def from_stat(cls, value: os.stat_result) -> "Identity":
        return cls(value.st_dev, value.st_ino, value.st_size, value.st_mtime_ns, value.st_ctime_ns)

    def as_dict(self) -> dict[str, int]:
        return dataclasses.asdict(self)

    @classmethod
    def from_dict(cls, value: dict[str, object]) -> "Identity":
        try:
            return cls(*(int(value[field]) for field in ("device", "inode", "size", "mtime_ns", "ctime_ns")))
        except (KeyError, TypeError, ValueError) as error:
            raise SecurityError("malformed identity snapshot") from error


def _same_directory_identity(actual: Identity, expected: Identity) -> bool:
    """Directory metadata changes when children are created; device/inode do not."""
    return actual.device == expected.device and actual.inode == expected.inode


def _open_private_dir(path: Path, expected: Identity | None = None) -> tuple[int, Identity]:
    """Open a private directory without following its final path component."""
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    descriptor: int | None = None
    try:
        descriptor = os.open(path, flags)
        value = os.fstat(descriptor)
    except OSError as error:
        if descriptor is not None:
            os.close(descriptor)
        raise SecurityError(f"private root cannot be opened safely: {path}") from error
    identity = Identity.from_stat(value)
    try:
        if not stat.S_ISDIR(value.st_mode):
            raise SecurityError(f"private root is not a directory: {path}")
        if value.st_uid != os.getuid() or value.st_mode & 0o077:
            raise SecurityError(f"private root is not owner-only: {path}")
        if expected is not None and not _same_directory_identity(identity, expected):
            raise SecurityError(f"private root identity changed: {path}")
        return descriptor, identity
    except BaseException:
        os.close(descriptor)
        raise


def _lstat(path: Path) -> os.stat_result:
    try:
        value = path.lstat()
    except OSError as error:
        raise SecurityError(f"path cannot be inspected: {path}") from error
    if stat.S_ISLNK(value.st_mode):
        raise SecurityError(f"symlink is not allowed: {path}")
    return value


def _owner_uid(owner_uid: int | None) -> int:
    return os.getuid() if owner_uid is None else owner_uid


def require_private_dir(path: Path, owner_uid: int | None = None) -> Identity:
    value = _lstat(path)
    if not stat.S_ISDIR(value.st_mode):
        raise SecurityError(f"private root is not a directory: {path}")
    if value.st_uid != _owner_uid(owner_uid):
        raise SecurityError(f"private root has the wrong owner: {path}")
    if value.st_mode & 0o077:
        raise SecurityError(f"private root is not owner-only: {path}")
    return Identity.from_stat(value)


def require_private_file(
    path: Path,
    owner_uid: int | None = None,
    expected: Identity | None = None,
    expected_sha256: str | None = None,
    owner_only: bool = True,
) -> Identity:
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        descriptor = os.open(path, flags)
    except OSError as error:
        if error.errno == errno.ELOOP:
            raise SecurityError(f"symlink is not allowed: {path}") from error
        raise SecurityError(f"private input cannot be opened safely: {path}") from error
    try:
        value = os.fstat(descriptor)
        if not stat.S_ISREG(value.st_mode):
            raise SecurityError(f"private input is not a regular file: {path}")
        if value.st_uid != _owner_uid(owner_uid):
            raise SecurityError(f"private input has the wrong owner: {path}")
        if owner_only and value.st_mode & 0o077:
            raise SecurityError(f"private input is not owner-only: {path}")
        if value.st_nlink != 1:
            raise SecurityError(f"hardlinked private input is not allowed: {path}")
        identity = Identity.from_stat(value)
        if expected is not None and identity != expected:
            raise SecurityError(f"private input identity changed: {path}")
        if expected_sha256 is not None:
            digest = hashlib.sha256()
            with os.fdopen(os.dup(descriptor), "rb", closefd=True) as stream:
                while True:
                    block = stream.read(1024 * 1024)
                    if not block:
                        break
                    digest.update(block)
            if digest.hexdigest() != expected_sha256.lower():
                raise SecurityError(f"private input hash changed: {path}")
        return identity
    except OSError as error:
        raise SecurityError(f"private input cannot be inspected safely: {path}") from error
    finally:
        os.close(descriptor)


def _oracle_log_candidate_status(path: Path, max_bytes: int) -> str:
    """Classify a discovered log without following its final path component."""
    try:
        value = path.lstat()
    except FileNotFoundError:
        return "missing"
    except OSError as error:
        raise SecurityError(f"Oracle log candidate cannot be inspected safely: {path}") from error
    if stat.S_ISLNK(value.st_mode):
        return "symlink"
    if not stat.S_ISREG(value.st_mode):
        return "unsafe"
    if value.st_nlink != 1:
        return "hardlink"
    if value.st_size > max_bytes:
        return "oversize"
    if value.st_uid != os.getuid() or value.st_mode & 0o077:
        return "unsafe"
    return "found"


def discover_oracle_log(
    documents: Path,
    *,
    max_bytes: int = ORACLE_LOG_MAX_BYTES,
    max_entries: int = 4096,
    max_depth: int = 12,
) -> OracleLogDiscovery:
    """Find exactly one safe GrassOracle.log below a private Documents root.

    The walk is deliberately bounded and uses no-follow directory-entry
    checks.  Any observed symlink below the root is reported as an unsafe
    discovery boundary, even when a separate valid candidate exists.  The
    final identity validation closes the ordinary replacement window; a
    hostile same-UID namespace race between directory-entry checks remains
    outside this path-based API's guarantee.  This supports both the
    historical ``My Games/Skyrim.INI/SKSE`` path and the standard Skyrim
    ``My Games/Skyrim Special Edition/SKSE`` path without trusting either path
    as a hard-coded runtime contract.
    """
    if max_bytes <= 0 or max_entries <= 0 or max_depth < 0:
        raise SecurityError("Oracle log discovery bounds are invalid")
    try:
        if documents.resolve(strict=True) != Path(os.path.abspath(documents)):
            raise SecurityError("Oracle log Documents root escapes via symlink")
    except OSError as error:
        raise SecurityError("Oracle log Documents root cannot be resolved safely") from error
    require_private_dir(documents)
    candidates: list[Path] = []
    saw_symlink = False
    saw_unsafe = False
    entry_count = 0
    pending: list[tuple[Path, int]] = [(documents, 0)]
    while pending:
        directory, depth = pending.pop()
        try:
            entries = sorted(os.scandir(directory), key=lambda entry: entry.name)
        except OSError as error:
            raise SecurityError(f"Oracle log directory cannot be opened safely: {directory}") from error
        for entry in entries:
            entry_count += 1
            if entry_count > max_entries:
                raise SecurityError("Oracle log discovery exceeded its entry bound")
            entry_path = Path(entry.path)
            try:
                is_symlink = entry.is_symlink()
                is_directory = entry.is_dir(follow_symlinks=False)
                is_regular = entry.is_file(follow_symlinks=False)
            except OSError as error:
                raise SecurityError(
                    f"Oracle log candidate cannot be inspected safely: {entry_path}"
                ) from error
            if is_symlink:
                saw_symlink = True
                if entry.name == "GrassOracle.log":
                    candidates.append(entry_path)
                continue
            if entry.name == "GrassOracle.log":
                if not is_regular:
                    saw_unsafe = True
                candidates.append(entry_path)
                continue
            if is_directory:
                if depth >= max_depth:
                    raise SecurityError("Oracle log discovery exceeded its depth bound")
                try:
                    directory_stat = entry.stat(follow_symlinks=False)
                except OSError as error:
                    raise SecurityError(
                        f"Oracle log directory cannot be inspected safely: {entry_path}"
                    ) from error
                if directory_stat.st_uid != os.getuid() or directory_stat.st_mode & 0o077:
                    saw_unsafe = True
                    continue
                pending.append((entry_path, depth + 1))

    candidates.sort()
    if len(candidates) > 1:
        return OracleLogDiscovery("multiple")
    if not candidates:
        if saw_symlink:
            return OracleLogDiscovery("symlink")
        if saw_unsafe:
            return OracleLogDiscovery("unsafe")
        return OracleLogDiscovery("missing")
    candidate = candidates[0]
    if saw_symlink:
        return OracleLogDiscovery("symlink", candidate)
    if saw_unsafe:
        return OracleLogDiscovery("unsafe", candidate)
    status = _oracle_log_candidate_status(candidate, max_bytes)
    if status != "found":
        return OracleLogDiscovery(status, candidate)
    try:
        identity = require_private_file(candidate, expected_sha256=None, owner_only=True)
    except SecurityError:
        return OracleLogDiscovery("unsafe", candidate)
    return OracleLogDiscovery("found", candidate, identity)


def validate_oracle_log(
    path: Path,
    *,
    max_bytes: int = ORACLE_LOG_MAX_BYTES,
    expected: Identity | None = None,
) -> Identity:
    """Validate a discovered log identity before polling or secure copying."""
    status = _oracle_log_candidate_status(path, max_bytes)
    if status == "missing":
        raise SecurityError(f"Oracle log is missing: {path}")
    if status != "found":
        raise SecurityError(f"Oracle log is not safe ({status}): {path}")
    return require_private_file(path, expected=expected, owner_only=True)


def verify_manifest(manifest: Path, root: Path, expected_names: list[str]) -> None:
    """Verify an owner-only SHA256SUMS file over exactly expected siblings."""
    if manifest.parent != root or manifest.name != "SHA256SUMS":
        raise SecurityError(f"manifest is outside its private root: {manifest}")
    require_private_file(manifest, owner_only=True)
    if not expected_names or len(set(expected_names)) != len(expected_names):
        raise SecurityError("manifest expected artifact names are not unique")
    if any(
        not name
        or Path(name).name != name
        or name in {".", "..", "SHA256SUMS"}
        for name in expected_names
    ):
        raise SecurityError("manifest artifact name is not a single safe component")
    try:
        lines = manifest.read_text(encoding="ascii").splitlines()
    except (OSError, UnicodeDecodeError) as error:
        raise SecurityError(f"manifest cannot be read safely: {manifest}") from error
    entries: dict[str, str] = {}
    for line in lines:
        fields = line.split(maxsplit=1)
        if len(fields) != 2 or len(fields[0]) != 64:
            raise SecurityError("manifest line is malformed")
        digest, path_text = fields
        name = Path(path_text).name
        if path_text != name or name in entries:
            raise SecurityError("manifest path is not a unique private sibling")
        if any(character not in "0123456789abcdefABCDEF" for character in digest):
            raise SecurityError("manifest digest is malformed")
        entries[name] = digest.lower()
    if set(entries) != set(expected_names):
        raise SecurityError("manifest artifact set is not exact")
    for name in expected_names:
        artifact = root / name
        identity = require_private_file(artifact, owner_only=True)
        del identity
        digest = sha256_open_nofollow(artifact)
        if digest != entries[name]:
            raise SecurityError(f"manifest digest changed: {artifact}")


def sha256_open_nofollow(path: Path) -> str:
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        descriptor = os.open(path, flags)
    except OSError as error:
        raise SecurityError(f"private input cannot be opened safely: {path}") from error
    try:
        digest = hashlib.sha256()
        with os.fdopen(descriptor, "rb", closefd=True) as stream:
            while True:
                block = stream.read(1024 * 1024)
                if not block:
                    break
                digest.update(block)
        return digest.hexdigest()
    except OSError as error:
        raise SecurityError(f"private input cannot be hashed safely: {path}") from error


def _create_private_file(root_fd: int, name: str) -> tuple[int, str]:
    if not name or Path(name).name != name or name in {".", ".."}:
        raise SecurityError("private file name is not a single path component")
    flags = (
        os.O_WRONLY
        | os.O_CREAT
        | os.O_EXCL
        | os.O_CLOEXEC
        | getattr(os, "O_NOFOLLOW", 0)
    )
    for _ in range(32):
        temporary_name = f".refr-{os.getpid()}-{next(tempfile._get_candidate_names())}"
        try:
            descriptor = os.open(temporary_name, flags, 0o600, dir_fd=root_fd)
            return descriptor, temporary_name
        except FileExistsError:
            continue
        except OSError as error:
            raise SecurityError("private temporary file cannot be created") from error
    raise SecurityError("private temporary file name collision")


def _verify_dir_fd(descriptor: int, expected: Identity) -> None:
    actual = Identity.from_stat(os.fstat(descriptor))
    if not _same_directory_identity(actual, expected):
        raise SecurityError("private root descriptor identity changed")


def require_child(root: Path, child: Path, expected: Identity | None = None) -> Identity:
    root_identity = require_private_dir(root)
    del root_identity
    if child.parent != root:
        raise SecurityError(f"path is outside its private root: {child}")
    identity = require_private_dir(child) if child.is_dir() else require_private_file(child)
    if expected is not None and identity != expected:
        raise SecurityError(f"private child identity changed: {child}")
    return identity


def create_private_dir(
    root: Path, name: str, root_expected: Identity | None = None
) -> tuple[Path, Identity]:
    root_fd, root_identity = _open_private_dir(root, root_expected)
    if not name or Path(name).name != name or name in {".", ".."}:
        os.close(root_fd)
        raise SecurityError("private child name is not a single path component")
    child = root / name
    try:
        os.mkdir(name, mode=0o700, dir_fd=root_fd)
    except OSError as error:
        os.close(root_fd)
        if error.errno == getattr(os, "EEXIST", 17):
            raise SecurityError(f"private child already exists: {child}") from error
        raise SecurityError(f"private child cannot be created: {child}") from error
    child_fd: int | None = None
    try:
        child_fd = os.open(
            name,
            os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=root_fd,
        )
        os.fchmod(child_fd, 0o700)
        child_identity = Identity.from_stat(os.fstat(child_fd))
        _verify_dir_fd(root_fd, root_identity)
        return child, child_identity
    finally:
        if child_fd is not None:
            os.close(child_fd)
        os.close(root_fd)


def secure_copy(
    source: Path,
    destination: Path,
    destination_root: Path,
    source_identity: Identity,
    expected_sha256: str,
    destination_root_identity: Identity | None = None,
    source_owner_only: bool = False,
) -> Identity:
    if destination.parent != destination_root:
        raise SecurityError(f"copy destination is outside its private root: {destination}")
    root_fd, root_identity = _open_private_dir(destination_root, destination_root_identity)
    source_fd: int | None = None
    temporary_name: str | None = None
    try:
        require_private_file(
            source,
            expected=source_identity,
            expected_sha256=expected_sha256,
            owner_only=source_owner_only,
        )
        source_flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
        try:
            source_fd = os.open(source, source_flags)
        except OSError as error:
            raise SecurityError(f"copy source cannot be opened safely: {source}") from error
        source_stat = os.fstat(source_fd)
        if Identity.from_stat(source_stat) != source_identity:
            raise SecurityError(f"copy source identity changed: {source}")
        digest = hashlib.sha256()
        temporary_fd, temporary_name = _create_private_file(root_fd, destination.name)
        with os.fdopen(temporary_fd, "wb", closefd=True) as output:
            with os.fdopen(os.dup(source_fd), "rb", closefd=True) as input_stream:
                while True:
                    block = input_stream.read(1024 * 1024)
                    if not block:
                        break
                    digest.update(block)
                    output.write(block)
            output.flush()
            os.fsync(output.fileno())
        if digest.hexdigest() != expected_sha256.lower():
            raise SecurityError(f"copy source hash changed: {source}")
        _verify_dir_fd(root_fd, root_identity)
        os.replace(
            temporary_name,
            destination.name,
            src_dir_fd=root_fd,
            dst_dir_fd=root_fd,
        )
        temporary_name = None
        identity = require_private_file(destination)
        _verify_dir_fd(root_fd, root_identity)
        return identity
    except OSError as error:
        raise SecurityError(f"secure copy failed: {destination}") from error
    finally:
        if source_fd is not None:
            os.close(source_fd)
        if temporary_name is not None:
            try:
                os.unlink(temporary_name, dir_fd=root_fd)
            except FileNotFoundError:
                pass
        os.close(root_fd)


def secure_write(
    destination: Path,
    destination_root: Path,
    content: bytes,
    destination_root_identity: Identity | None = None,
) -> Identity:
    if destination.parent != destination_root:
        raise SecurityError(f"write destination is outside its private root: {destination}")
    root_fd, root_identity = _open_private_dir(destination_root, destination_root_identity)
    temporary_name: str | None = None
    try:
        temporary_fd, temporary_name = _create_private_file(root_fd, destination.name)
        with os.fdopen(temporary_fd, "wb", closefd=True) as output:
            output.write(content)
            output.flush()
            os.fsync(output.fileno())
        _verify_dir_fd(root_fd, root_identity)
        os.replace(
            temporary_name,
            destination.name,
            src_dir_fd=root_fd,
            dst_dir_fd=root_fd,
        )
        temporary_name = None
        identity = require_private_file(destination)
        _verify_dir_fd(root_fd, root_identity)
        return identity
    except OSError as error:
        raise SecurityError(f"secure write failed: {destination}") from error
    finally:
        if temporary_name is not None:
            try:
                os.unlink(temporary_name, dir_fd=root_fd)
            except FileNotFoundError:
                pass
        os.close(root_fd)


def remove_exact_child(
    root: Path,
    child: Path,
    expected: Identity,
    root_expected: Identity | None = None,
) -> None:
    """Quarantine and remove one verified fresh child, or fail closed.

    The rename is scoped to the owner-only root descriptor.  The randomized
    quarantine name and a second no-follow identity check ensure that a
    detected basename replacement is never recursively removed.  A hostile
    same-UID process racing the namespace is outside the guarantee of these
    portable Python APIs; any detected mismatch leaves residue and raises.
    """
    root_fd, root_identity = _open_private_dir(root, root_expected)
    if child.parent != root:
        os.close(root_fd)
        raise SecurityError(f"cleanup path is outside its private root: {child}")
    if not child.name or Path(child.name).name != child.name or child.name in {".", ".."}:
        os.close(root_fd)
        raise SecurityError(f"cleanup child is not a single path component: {child}")
    child_fd: int | None = None
    quarantine_fd: int | None = None
    quarantine_name: str | None = None
    try:
        try:
            child_fd = os.open(
                child.name,
                os.O_RDONLY
                | os.O_DIRECTORY
                | os.O_CLOEXEC
                | getattr(os, "O_NOFOLLOW", 0),
                dir_fd=root_fd,
            )
        except OSError as error:
            raise SecurityError(f"cleanup child cannot be opened safely: {child}") from error
        actual = Identity.from_stat(os.fstat(child_fd))
        child_stat = os.fstat(child_fd)
        if not stat.S_ISDIR(child_stat.st_mode) or child_stat.st_uid != os.getuid() or child_stat.st_mode & 0o077:
            raise SecurityError(f"cleanup child is not a private directory: {child}")
        if not _same_directory_identity(actual, expected):
            raise SecurityError(f"cleanup child identity changed: {child}")
        if not _same_directory_identity(
            Identity.from_stat(os.fstat(child_fd)), expected
        ):
            raise SecurityError(f"cleanup child identity changed: {child}")

        for _ in range(64):
            candidate = f".refr-quarantine-{os.getpid()}-{secrets.token_hex(16)}"
            try:
                os.stat(candidate, dir_fd=root_fd, follow_symlinks=False)
            except FileNotFoundError:
                quarantine_name = candidate
                break
            except OSError as error:
                raise SecurityError("cleanup quarantine name cannot be checked") from error
        if quarantine_name is None:
            raise SecurityError("cleanup quarantine name space is exhausted")

        _verify_dir_fd(root_fd, root_identity)
        try:
            os.rename(
                child.name,
                quarantine_name,
                src_dir_fd=root_fd,
                dst_dir_fd=root_fd,
            )
        except OSError as error:
            raise SecurityError(f"cleanup child cannot be quarantined: {child}") from error

        try:
            quarantine_fd = os.open(
                quarantine_name,
                os.O_RDONLY
                | os.O_DIRECTORY
                | os.O_CLOEXEC
                | getattr(os, "O_NOFOLLOW", 0),
                dir_fd=root_fd,
            )
            quarantine_stat = os.fstat(quarantine_fd)
            quarantine_identity = Identity.from_stat(quarantine_stat)
            if (
                not stat.S_ISDIR(quarantine_stat.st_mode)
                or quarantine_stat.st_uid != os.getuid()
                or quarantine_stat.st_mode & 0o077
                or not _same_directory_identity(quarantine_identity, expected)
            ):
                raise SecurityError(
                    "cleanup quarantine identity changed; residue left"
                )
            _verify_dir_fd(root_fd, root_identity)
            shutil.rmtree(quarantine_name, dir_fd=root_fd)
        except OSError as error:
            raise SecurityError(
                "cleanup quarantine cannot be removed; residue left"
            ) from error

        try:
            os.stat(quarantine_name, dir_fd=root_fd, follow_symlinks=False)
        except FileNotFoundError:
            pass
        else:
            raise SecurityError("cleanup quarantine remained after removal")
        try:
            os.stat(child.name, dir_fd=root_fd, follow_symlinks=False)
        except FileNotFoundError:
            return
        raise SecurityError(f"cleanup child was replaced after quarantine: {child}")
    finally:
        if quarantine_fd is not None:
            os.close(quarantine_fd)
        if child_fd is not None:
            os.close(child_fd)
        os.close(root_fd)


def _load_identity(value: str) -> Identity:
    try:
        return Identity.from_dict(json.loads(value))
    except (json.JSONDecodeError, SecurityError) as error:
        if isinstance(error, SecurityError):
            raise
        raise SecurityError("malformed identity snapshot") from error


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    for command in ("check-dir", "snapshot-dir"):
        sub = subparsers.add_parser(command)
        sub.add_argument("path", type=Path)
    create_dir = subparsers.add_parser("create-dir")
    create_dir.add_argument("root", type=Path)
    create_dir.add_argument("name")
    create_dir.add_argument("root_snapshot")
    verify_dir = subparsers.add_parser("verify-dir")
    verify_dir.add_argument("path", type=Path)
    verify_dir.add_argument("snapshot")
    snapshot = subparsers.add_parser("snapshot-file")
    snapshot.add_argument("path", type=Path)
    private_snapshot = subparsers.add_parser("snapshot-private-file")
    private_snapshot.add_argument("path", type=Path)
    discover_log = subparsers.add_parser("discover-oracle-log")
    discover_log.add_argument("path", type=Path)
    discover_log.add_argument("--max-bytes", type=int, default=ORACLE_LOG_MAX_BYTES)
    validate_log = subparsers.add_parser("validate-oracle-log")
    validate_log.add_argument("path", type=Path)
    validate_log.add_argument("snapshot")
    validate_log.add_argument("--max-bytes", type=int, default=ORACLE_LOG_MAX_BYTES)
    manifest = subparsers.add_parser("verify-manifest")
    manifest.add_argument("manifest", type=Path)
    manifest.add_argument("root", type=Path)
    manifest.add_argument("names", nargs="+")
    for command in ("verify-file", "verify-private-file"):
        verify = subparsers.add_parser(command)
        verify.add_argument("path", type=Path)
        verify.add_argument("snapshot")
        verify.add_argument("sha256")
    for command in ("secure-copy", "secure-copy-private"):
        copy_parser = subparsers.add_parser(command)
        copy_parser.add_argument("source", type=Path)
        copy_parser.add_argument("destination", type=Path)
        copy_parser.add_argument("destination_root", type=Path)
        copy_parser.add_argument("destination_root_snapshot")
        copy_parser.add_argument("snapshot")
        copy_parser.add_argument("sha256")
    write_parser = subparsers.add_parser("secure-write")
    write_parser.add_argument("destination", type=Path)
    write_parser.add_argument("destination_root", type=Path)
    write_parser.add_argument("destination_root_snapshot")
    remove_parser = subparsers.add_parser("remove-child")
    remove_parser.add_argument("root", type=Path)
    remove_parser.add_argument("child", type=Path)
    remove_parser.add_argument("root_snapshot")
    remove_parser.add_argument("snapshot")
    args = parser.parse_args(argv)
    try:
        if args.command == "check-dir":
            require_private_dir(args.path)
        elif args.command == "snapshot-dir":
            print(json.dumps(require_private_dir(args.path).as_dict(), sort_keys=True))
        elif args.command == "create-dir":
            child, identity = create_private_dir(
                args.root, args.name, _load_identity(args.root_snapshot)
            )
            print(json.dumps(identity.as_dict(), sort_keys=True))
        elif args.command == "verify-dir":
            descriptor, _ = _open_private_dir(
                args.path, _load_identity(args.snapshot)
            )
            os.close(descriptor)
        elif args.command == "snapshot-file":
            print(json.dumps(require_private_file(args.path, owner_only=False).as_dict(), sort_keys=True))
        elif args.command == "snapshot-private-file":
            print(json.dumps(require_private_file(args.path, owner_only=True).as_dict(), sort_keys=True))
        elif args.command == "discover-oracle-log":
            result = discover_oracle_log(args.path, max_bytes=args.max_bytes)
            if result.path is not None and result.status == "found":
                print(result.path)
            return result.exit_code
        elif args.command == "validate-oracle-log":
            validate_oracle_log(
                args.path,
                max_bytes=args.max_bytes,
                expected=_load_identity(args.snapshot),
            )
        elif args.command == "verify-manifest":
            verify_manifest(args.manifest, args.root, args.names)
        elif args.command in {"verify-file", "verify-private-file"}:
            require_private_file(
                args.path,
                expected=_load_identity(args.snapshot),
                expected_sha256=args.sha256,
                owner_only=args.command == "verify-private-file",
            )
        elif args.command in {"secure-copy", "secure-copy-private"}:
            identity = secure_copy(
                args.source,
                args.destination,
                args.destination_root,
                _load_identity(args.snapshot),
                args.sha256,
                _load_identity(args.destination_root_snapshot),
                source_owner_only=args.command == "secure-copy-private",
            )
            print(json.dumps(identity.as_dict(), sort_keys=True))
        elif args.command == "secure-write":
            identity = secure_write(
                args.destination,
                args.destination_root,
                sys.stdin.buffer.read(),
                _load_identity(args.destination_root_snapshot),
            )
            print(json.dumps(identity.as_dict(), sort_keys=True))
        elif args.command == "remove-child":
            remove_exact_child(
                args.root,
                args.child,
                _load_identity(args.snapshot),
                _load_identity(args.root_snapshot),
            )
    except SecurityError as error:
        print(f"error: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
