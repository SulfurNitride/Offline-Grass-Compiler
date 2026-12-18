#!/usr/bin/env python3
"""Schema-24 owner-rotation candidates, including the bounded m00 branch.

The schema-12..14 candidate module remains frozen.  This versioned adapter
authenticates that source through a held descriptor, loads it in memory, and
adds exactly one schema-24 diagnostic expression for the selected strict
largest-diagonal-m00 matrix.  It is not a general matrix converter.
"""

from __future__ import annotations

import hashlib
import os
import pathlib
import stat
import sys
import types
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
MAX_SOURCE_BYTES = 2 * 1024 * 1024
LEGACY_CANDIDATE_SHA256 = "1771ac785d12bd4d51a88687f6fb2349419a859b0f8d15a209a71c8566bc5638"
LEGACY_CANDIDATE_NAME = "admit_owner_rotation_candidates.py"


class Schema24CandidateError(ValueError):
    """A malformed or unauthenticated schema-24 candidate source."""


def _owner(info: os.stat_result, label: str, *, directory: bool = False) -> None:
    expected = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)
    if not expected or info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise Schema24CandidateError(f"{label}-ownership-refused")


def _read_exact(fd: int, size: int) -> bytes:
    parts: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, min(1024 * 1024, remaining))
        if not chunk:
            raise Schema24CandidateError("candidate-source-short-read")
        parts.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise Schema24CandidateError("candidate-source-grew")
    return b"".join(parts)


def _read_legacy_source() -> bytes:
    tools_fd = os.open(
        ROOT / "tools",
        os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
    )
    fd = -1
    try:
        parent_before = os.fstat(tools_fd)
        _owner(parent_before, "candidate-source-parent", directory=True)
        fd = os.open(
            LEGACY_CANDIDATE_NAME,
            os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=tools_fd,
        )
        before = os.fstat(fd)
        _owner(before, "candidate-source")
        if before.st_size <= 0 or before.st_size > MAX_SOURCE_BYTES:
            raise Schema24CandidateError("candidate-source-size-refused")
        payload = _read_exact(fd, before.st_size)
        after = os.fstat(fd)
        parent_after = os.fstat(tools_fd)
        if (
            (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode))
            != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode))
            or (parent_before.st_dev, parent_before.st_ino, stat.S_IMODE(parent_before.st_mode))
            != (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode))
        ):
            raise Schema24CandidateError("candidate-source-identity-refused")
    except OSError as error:
        raise Schema24CandidateError("candidate-source-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        os.close(tools_fd)
    if hashlib.sha256(payload).hexdigest() != LEGACY_CANDIDATE_SHA256:
        raise Schema24CandidateError("candidate-source-hash-refused")
    return payload


def _load_legacy() -> types.ModuleType:
    source = _read_legacy_source()
    module = types.ModuleType("authenticated_owner_rotation_candidates_legacy")
    module.__file__ = str(ROOT / "tools" / LEGACY_CANDIDATE_NAME)
    sys.modules[module.__name__] = module
    try:
        exec(compile(source, module.__file__, "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise Schema24CandidateError("candidate-source-compile-refused") from error
    return module


_LEGACY = _load_legacy()

# The m00 analyzer uses these authenticated record/artifact primitives.  They
# remain the frozen implementation; only the schema-24 candidate family is
# extended below.
HeldRoot = _LEGACY.HeldRoot
Artifact = _LEGACY.Artifact
AdmissionError = _LEGACY.AdmissionError
ModelRefusal = _LEGACY.ModelRefusal
_read_artifact = _LEGACY._read_artifact
_record = _LEGACY._record


def _load_admission() -> types.ModuleType:
    return _LEGACY._load_admission()


def _m00_terms(module: types.ModuleType, matrix: list[int], layout: str) -> tuple[int, int, int, int, int, int, int, int, int, int]:
    if layout != "row-major":
        raise ModelRefusal("m00-reciprocal-layout-refused")
    if len(matrix) != 9:
        raise ModelRefusal("m00-reciprocal-shape-refused")
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = matrix
    add = module._add32
    sub = lambda left, right: add(left, right, subtract=True)
    trace = add(add(m00, m11), m22)
    if (
        _LEGACY._compare_f32(module, trace, 0) > 0
        or _LEGACY._compare_f32(module, m00, m11) <= 0
        or _LEGACY._compare_f32(module, m00, m22) <= 0
    ):
        raise ModelRefusal("m00-reciprocal-branch-refused")
    # F-133's reciprocal-multiply order, specialized to the strict m00
    # branch: all expressions are binary32-barriered in this exact order.
    # Preserve the reviewed m00 branch association: first form the two
    # diagonal differences, then add one.  ``(1+m00)-m11-m22`` is a distinct
    # binary32 candidate and is intentionally not substituted here.
    term = add(0x3F800000, sub(sub(m00, m11), m22))
    if _LEGACY._compare_f32(module, term, 0) <= 0:
        raise ModelRefusal("m00-reciprocal-radicand-refused")
    return (m00, m01, m02, m10, m11, m12, m20, m21, m22, term)


def _m00_reciprocal(module: types.ModuleType, matrix: list[int], layout: str) -> list[int]:
    _, m01, m02, m10, _, m12, m20, m21, _, term = _m00_terms(module, matrix, layout)
    add = module._add32
    sub = lambda left, right: add(left, right, subtract=True)
    root = module._sqrt32(term)
    reciprocal_s = module._div32(0x3F000000, root)
    return [
        module._mul32(root, 0x3F000000),
        module._mul32(add(m01, m10), reciprocal_s),
        module._mul32(add(m02, m20), reciprocal_s),
        module._mul32(sub(m21, m12), reciprocal_s),
    ]


def _m00_inverse_scale(module: types.ModuleType, matrix: list[int], layout: str) -> list[int]:
    _, m01, m02, m10, _, m12, m20, m21, _, term = _m00_terms(module, matrix, layout)
    add = module._add32
    sub = lambda left, right: add(left, right, subtract=True)
    scale = module._mul32(module._sqrt32(term), 0x40000000)
    inverse_scale = module._div32(0x3F800000, scale)
    return [
        module._div32(scale, 0x40800000),
        module._mul32(add(m01, m10), inverse_scale),
        module._mul32(add(m02, m20), inverse_scale),
        module._mul32(sub(m21, m12), inverse_scale),
    ]


M00_SPEC = (
    "row-major:m00:reciprocal-m00-largest:as-computed:none",
    "row-major",
    "m00-reciprocal",
    "as-computed",
    "none",
)
M00_INVERSE_SCALE_SPEC = (
    "row-major:m00:inverse-scale-multiply:as-computed:none",
    "row-major",
    "m00-inverse-scale",
    "as-computed",
    "none",
)


def _candidate_names() -> list[tuple[str, str, str, str, str]]:
    result = list(_LEGACY._candidate_names())
    result.extend((M00_SPEC, M00_INVERSE_SCALE_SPEC))
    return result


def _evaluate_candidate(
    module: types.ModuleType,
    spec: tuple[str, str, str, str, str],
    matrix: list[int],
) -> tuple[list[int], list[int]]:
    if spec[2] not in {"m00-reciprocal", "m00-inverse-scale"}:
        return _LEGACY._evaluate_candidate(module, spec, matrix)
    q = (
        _m00_reciprocal(module, matrix, spec[1])
        if spec[2] == "m00-reciprocal"
        else _m00_inverse_scale(module, matrix, spec[1])
    )
    motion12 = module.evaluate_candidate(
        q,
        ("sign-mask-vector-low-zero-high-sign", "scalar-one-vector", "sign-mask-vector-middle-zero"),
    )
    return q, [motion12[index] for index in (0, 1, 2, 4, 5, 6, 8, 9, 10)]


def _matrix_valid(module: types.ModuleType, matrix: list[int]) -> bool:
    return _LEGACY._matrix_valid(module, matrix)


def _compare_f32(module: types.ModuleType, left: int, right: int) -> int:
    return _LEGACY._compare_f32(module, left, right)
