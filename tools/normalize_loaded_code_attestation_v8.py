#!/usr/bin/env python3
"""Fail-closed normalizer for the schema-8 loaded-code attestation.

The production path accepts only complete ASCII spdlog records with the two
authenticated v8 admission lines before exactly one JSON terminal.  It never
accepts the v7 event namespace or a JSON-only input and retains no log text.
"""

from __future__ import annotations

import argparse
from datetime import datetime
import json
import os
from pathlib import Path
import re
import stat
import sys
from typing import Any

try:
    if os.environ.get("F284B_SEALED_CONTRACT_PATH"):
        raise ModuleNotFoundError
    import loaded_code_attestation_experiment as contract
except ModuleNotFoundError:
    import importlib.util
    from importlib.machinery import SourceFileLoader
    import sys as _sys
    _path = (Path(os.environ["F284B_SEALED_CONTRACT_PATH"])
             if os.environ.get("F284B_SEALED_CONTRACT_PATH") else
             Path(__file__).with_name("loaded_code_attestation_experiment.py"))
    _loader = SourceFileLoader("loaded_code_attestation_experiment", str(_path))
    _spec = importlib.util.spec_from_loader("loaded_code_attestation_experiment", _loader)
    if _spec is None or _spec.loader is None:
        raise RuntimeError("v8 contract unavailable")
    contract = importlib.util.module_from_spec(_spec)
    _sys.modules[_spec.name] = contract
    _spec.loader.exec_module(contract)


ContractError = contract.ContractError
MAX_LOG_BYTES = contract.MAX_LOG_BYTES
_PREFIX = re.compile(
    r"^\[(?P<stamp>[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3})\] "
    r"\[(?P<level>[A-Za-z]+)\] (?P<message>[^\r\n]*)$"
)
_ACTIVE = "Loaded-code attestation v8 active: runtime=1.6.1170.0 contract=ogc-loaded-code-attestation-staging-v1 artifact=ogc-loaded-code-attestation-probe-v1 size=349 role=loaded-code-01"
_ADMITTED = "Loaded-code attestation v8 admitted: role=loaded-code-01 repetition=1"
_NAMESPACE = ("Loaded-code attestation", "loaded-code-attestation", "loaded-code-")
_DESCRIPTOR = re.compile(r"^/proc/(?:self|[1-9][0-9]*)/fd/[3-9][0-9]*(?:/|$)")


def _stable_path(path: Path) -> bool:
    value = str(path)
    if not path.is_absolute() or "\x00" in value:
        return False
    if _DESCRIPTOR.fullmatch(value) or _DESCRIPTOR.match(value):
        parts = value.split("/")
        return all(part not in {"", ".", ".."} for part in parts[5:])
    return path.resolve(strict=False) == path


def _pairs(items: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in items:
        if key in result:
            raise ContractError("v8-log-duplicate-key")
        result[key] = value
    return result


def _framing_line(line: str) -> str | None:
    # JSON terminals carry the namespace in their event value.  They are
    # parsed by the caller below, where the event is checked separately.
    if "{" in line:
        return None
    if not any(token in line for token in _NAMESPACE):
        return None
    match = _PREFIX.fullmatch(line)
    if match is None:
        raise ContractError("v8-log-prefix-refused")
    try:
        datetime.strptime(match.group("stamp"), "%Y-%m-%d %H:%M:%S.%f")
    except ValueError as exc:
        raise ContractError("v8-log-timestamp-refused") from exc
    if match.group("level") != "info":
        raise ContractError("v8-log-level-refused")
    message = match.group("message")
    if message == _ACTIVE:
        return "active"
    if message == _ADMITTED:
        return "admitted"
    raise ContractError("v8-log-namespace-refused")


def parse_native_log(payload: bytes | str) -> dict[str, Any]:
    if isinstance(payload, str):
        payload = payload.encode("ascii")
    if not isinstance(payload, bytes) or not 1 <= len(payload) <= MAX_LOG_BYTES:
        raise ContractError("v8-log-size-refused")
    if not payload.endswith(b"\n"):
        raise ContractError("v8-log-final-newline-refused")
    try:
        text = payload.decode("ascii")
    except UnicodeDecodeError as exc:
        raise ContractError("v8-log-encoding-refused") from exc
    text = text.replace("\r\n", "\n")
    if "\r" in text:
        raise ContractError("v8-log-line-ending-refused")
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    if not lines or len(lines) > 96:
        raise ContractError("v8-log-lines-refused")
    active = admitted = False
    records: list[dict[str, Any]] = []
    for line in lines:
        if not line:
            continue
        frame = _framing_line(line)
        if frame == "active":
            if active or admitted or records:
                raise ContractError("v8-log-framing-order-refused")
            active = True
            continue
        if frame == "admitted":
            if not active or admitted or records:
                raise ContractError("v8-log-framing-order-refused")
            admitted = True
            continue
        # Unrelated logger lines are tolerated, but a JSON line must itself be
        # a complete object and must not hide a second object or arbitrary tail.
        start = line.find("{")
        if start < 0:
            if any(token in line for token in _NAMESPACE) or "land-texture-" in line:
                raise ContractError("v8-log-namespace-refused")
            continue
        try:
            value, end = json.JSONDecoder(object_pairs_hook=_pairs).raw_decode(line[start:])
        except (json.JSONDecodeError, ContractError) as exc:
            raise ContractError("v8-log-json-refused") from exc
        if not isinstance(value, dict) or line[start + end:].strip():
            raise ContractError("v8-log-object-refused")
        if value.get("event") in (contract.TERMINAL_EVENT, contract.ENVELOPE_EVENT):
            if not (active and admitted) or records:
                raise ContractError("v8-log-framing-order-refused")
            records.append(value)
        elif isinstance(value.get("event"), str) and (
                value["event"].startswith("loaded-code-") or
                value["event"].startswith("land-texture-")):
            raise ContractError("v8-log-event-namespace-refused")
    if not (active and admitted) or len(records) != 1:
        raise ContractError("v8-log-framing-required")
    return contract.validate_record(records[0])


def normalize_native_log(payload: bytes | str) -> dict[str, Any]:
    return parse_native_log(payload)


def _read_input(path: Path) -> bytes:
    if not _stable_path(path):
        raise ContractError("v8-input-path-refused")
    descriptor = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        info = os.fstat(descriptor)
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or
                stat.S_IMODE(info.st_mode) != 0o600):
            raise ContractError("v8-input-identity-refused")
        size = info.st_size
        if size < 1 or size > MAX_LOG_BYTES:
            raise ContractError("v8-log-size-refused")
        payload = bytearray()
        while len(payload) <= size:
            chunk = os.read(descriptor, min(4096, size + 1 - len(payload)))
            if not chunk:
                break
            payload.extend(chunk)
        if len(payload) != size:
            raise ContractError("v8-input-size-changed")
        return bytes(payload)
    finally:
        os.close(descriptor)


def _publish(output: Path, payload: bytes, directory_fd: int | None) -> None:
    if not _stable_path(output):
        raise ContractError("v8-output-path-refused")
    parent = output.parent
    close_directory = directory_fd is None
    if directory_fd is not None:
        if directory_fd < 3:
            raise ContractError("v8-output-directory-refused")
        held = os.fstat(directory_fd)
        current = os.stat(parent) if _DESCRIPTOR.match(str(parent)) else os.lstat(parent)
        if (not stat.S_ISDIR(held.st_mode) or held.st_uid != os.getuid() or
                stat.S_IMODE(held.st_mode) != 0o700 or
                (held.st_dev, held.st_ino) != (current.st_dev, current.st_ino) or
                stat.S_IMODE(current.st_mode) != 0o700):
            raise ContractError("v8-output-directory-replaced")
    else:
        info = os.lstat(parent)
        if (stat.S_ISLNK(info.st_mode) or not stat.S_ISDIR(info.st_mode) or
                info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700):
            raise ContractError("v8-output-directory-refused")
        directory_fd = os.open(parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    fd = -1
    try:
        fd = os.open(output.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600, dir_fd=directory_fd)
        view = memoryview(payload)
        while view:
            count = os.write(fd, view)
            if count <= 0:
                raise ContractError("v8-output-write-refused")
            view = view[count:]
        os.fsync(fd)
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o600 or info.st_size != len(payload):
            raise ContractError("v8-output-identity-refused")
        post = os.stat(parent) if _DESCRIPTOR.match(str(parent)) else os.lstat(parent)
        held = os.fstat(directory_fd)
        if (stat.S_ISLNK(post.st_mode) or not stat.S_ISDIR(post.st_mode) or
                post.st_uid != os.getuid() or stat.S_IMODE(post.st_mode) != 0o700 or
                (post.st_dev, post.st_ino) != (held.st_dev, held.st_ino)):
            raise ContractError("v8-output-directory-replaced")
    except FileExistsError as exc:
        raise ContractError("v8-output-collision") from exc
    finally:
        if fd >= 0:
            os.close(fd)
        if close_directory and directory_fd is not None:
            os.close(directory_fd)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path)
    parser.add_argument("--terminal", action="store_true")
    parser.add_argument("--envelope", action="store_true")
    parser.add_argument("--validate-only", action="store_true")
    parser.add_argument("--publish-validated", action="store_true")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--directory-fd", type=int)
    parser.add_argument("--authenticated-plugin-sha256")
    parser.add_argument("--json-only-test", action="store_true")
    args = parser.parse_args(argv)
    if args.json_only_test:
        raise SystemExit("v8-json-only-test-is-not-a-production-surface")
    if args.terminal == args.envelope:
        raise SystemExit("choose exactly one v8 output record")
    if args.envelope != (args.authenticated_plugin_sha256 is not None):
        raise SystemExit("authenticated plugin digest is required only for envelope output")
    if args.authenticated_plugin_sha256 is not None:
        contract._hex(args.authenticated_plugin_sha256, "v8-authenticated-plugin-hash")
    if args.publish_validated:
        if args.input is None or args.output is None:
            raise SystemExit("v8 publication arguments required")
        value = json.loads(sys.stdin.read())
        value = contract.validate_record(value, envelope=args.envelope)
        payload = (json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        _publish(args.output, payload, args.directory_fd)
        return 0
    if args.input is None:
        raise SystemExit("v8 input required")
    value = parse_native_log(_read_input(args.input))
    if args.envelope:
        value = dict(value)
        value["event"] = contract.ENVELOPE_EVENT
        value["evidence_origin"] = "authenticated-loaded-code-runner"
        value["authenticated_plugin_sha256"] = args.authenticated_plugin_sha256
        value = contract.validate_record(value, envelope=True)
    if args.validate_only or args.terminal or args.envelope:
        print(json.dumps(value, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except ContractError as exc:
        print(str(exc), file=sys.stderr)
        raise SystemExit(2)
