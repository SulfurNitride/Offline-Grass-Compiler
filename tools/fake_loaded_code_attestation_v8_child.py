#!/usr/bin/env python3
"""Project-owned process-free child for schema-8 lifecycle tests.

This child is deliberately outside the production evidence namespace.  It
does not construct or validate a schema-8 native terminal and never writes
``GrassOracle.raw.log``.  Its bounded fake record is useful for lifecycle
tests only and must be rejected by the production normalizer.
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import stat
import sys
import re


def _record(kind: str) -> dict[str, object]:
    if kind == "refused":
        status = "refused"
        outcome = "refused"
    elif kind == "malformed":
        status = "malformed"
        outcome = "malformed"
    else:
        status = "complete"
        outcome = kind
    return {
        "schema": 1,
        "event": "loaded-code-attestation-fake-v8",
        "mode": "process-free-fake-child",
        "fake_mode": kind,
        "status": status,
        "outcome": outcome,
        "native_execution": False,
        "production_evidence": False,
        "observation_count": 0,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--capture-root", type=Path, required=True)
    parser.add_argument("--mode", choices=("match", "mismatch", "refused", "malformed", "missing"), required=True)
    args = parser.parse_args(argv)
    root = args.capture_root
    descriptor_root = re.fullmatch(r"/proc/(?:self|[1-9][0-9]*)/fd/[3-9][0-9]*", str(root))
    if not root.is_absolute() or (descriptor_root is None and root.resolve(strict=False) != root):
        raise SystemExit("capture root refused")
    info = os.stat(root) if descriptor_root is not None else os.lstat(root)
    if (descriptor_root is None and stat.S_ISLNK(info.st_mode)) or not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
        raise SystemExit("capture root identity refused")
    if args.mode == "missing":
        return 0
    value = _record(args.mode)
    payload = (json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    path = root / "LoadedCodeFake.json"
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
    try:
        os.write(fd, payload)
        os.fsync(fd)
    finally:
        os.close(fd)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
