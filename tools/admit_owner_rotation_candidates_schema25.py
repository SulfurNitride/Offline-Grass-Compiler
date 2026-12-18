#!/usr/bin/env python3
"""Schema-25 public candidate family and aggregate admission helpers.

The functions accept normalized public words only.  They do not open capture
roots or invoke the runtime.  A future capture analyzer can compare held,
validated quaternion lanes against this same closed family.
"""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import stat
import types
from typing import Any


ROOT = Path(__file__).resolve().parents[1]
SELECTOR = ROOT / "tools" / "owner_rotation_branch_triad_search.py"
SELECTOR_SHA256 = "d16446d8ccb4ec4f48c82b69784e0ca1bec7e980dc7a537deeabbef30b6db567"
BRANCHES = ("m00", "m11", "m22")
CANDIDATE_NAMES = ("reciprocal-largest-diagonal", "inverse-scale-largest-diagonal", "standard-divide", "standard-final-only", "transposed-reciprocal", "global-negation", "reassociated-term")


class AdmissionError(ValueError):
    pass


def _selector_module():
    parent_fd = fd = -1
    try:
        parent_fd = os.open(ROOT / "tools", os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        parent = os.fstat(parent_fd)
        if not stat.S_ISDIR(parent.st_mode) or parent.st_uid != os.getuid() or stat.S_IMODE(parent.st_mode) & 0o022:
            raise AdmissionError("selector-parent-refused")
        fd = os.open(SELECTOR.name, os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), dir_fd=parent_fd)
        before = os.fstat(fd)
        if not stat.S_ISREG(before.st_mode) or before.st_uid != os.getuid() or stat.S_IMODE(before.st_mode) & 0o022 or before.st_size < 1 or before.st_size > 2 * 1024 * 1024:
            raise AdmissionError("selector-identity-refused")
        chunks: list[bytes] = []
        remaining = before.st_size
        while remaining:
            chunk = os.read(fd, min(1024 * 1024, remaining))
            if not chunk:
                raise AdmissionError("selector-short-read")
            chunks.append(chunk)
            remaining -= len(chunk)
        payload = b"".join(chunks)
        after = os.fstat(fd)
        if (before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns, after.st_ctime_ns):
            raise AdmissionError("selector-held-replacement")
        entry = os.stat(SELECTOR.name, dir_fd=parent_fd, follow_symlinks=False)
        if (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, before.st_size) or stat.S_ISLNK(entry.st_mode):
            raise AdmissionError("selector-entry-changed")
    except OSError as error:
        raise AdmissionError("selector-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)
    if hashlib.sha256(payload).hexdigest() != SELECTOR_SHA256:
        raise AdmissionError("selector-source-hash-refused")
    module = types.ModuleType("schema25_authenticated_selector")
    module.__file__ = str(SELECTOR)
    try:
        exec(compile(payload, str(SELECTOR), "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        raise AdmissionError("selector-source-compile-refused") from error
    return module


def candidate_outputs(matrix_words: list[int], branch: str) -> dict[str, tuple[int, ...]]:
    if branch not in BRANCHES or len(matrix_words) != 9 or not all(isinstance(word, int) and 0 <= word <= 0xFFFFFFFF for word in matrix_words):
        raise AdmissionError("candidate-input-refused")
    selector = _selector_module()
    math = selector._load_math()
    try:
        selector._candidate_outputs(math, matrix_words, branch)
    except (ArithmeticError, ValueError) as error:
        raise AdmissionError("candidate-domain-refused") from error
    return selector._candidate_outputs(math, matrix_words, branch)


def semantic_classes(outputs: dict[str, tuple[int, ...]]) -> list[dict[str, Any]]:
    if tuple(outputs) != CANDIDATE_NAMES:
        raise AdmissionError("candidate-family-refused")
    classes: list[dict[str, Any]] = []
    for name in CANDIDATE_NAMES:
        value = outputs[name]
        existing = next((item for item in classes if item["output"] == value), None)
        if existing is None:
            classes.append({"class": len(classes), "members": [name], "output": value})
        else:
            existing["members"].append(name)
    return classes


def aggregate_candidate_partition(matrix_words: list[int], branch: str) -> dict[str, Any]:
    outputs = candidate_outputs(matrix_words, branch)
    classes = semantic_classes(outputs)
    public_classes = [{"class": item["class"], "members": item["members"], "output_digest": hashlib.sha256(json.dumps(list(item["output"]), separators=(",", ":")).encode("ascii")).hexdigest()} for item in classes]
    return {"branch": branch, "candidate_count": len(CANDIDATE_NAMES), "semantic_class_count": len(classes), "classes_digest": hashlib.sha256(json.dumps(public_classes, sort_keys=True, separators=(",", ":")).encode("ascii")).hexdigest(), "desired_class": next(item["class"] for item in classes if "reciprocal-largest-diagonal" in item["members"]), "private_inputs": False, "production_integration": False}


def main() -> int:
    print("schema25 candidate admission requires held normalized role records", flush=True)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
