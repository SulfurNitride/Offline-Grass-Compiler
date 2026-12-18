#!/usr/bin/env python3
"""Bounded offline owner-matrix to native-quaternion candidate discriminator.

This tool authenticates only the retained legacy capture roles named in the
closed role table below.  It keeps matrix and quaternion words in memory and
publishes aggregate candidate counts and digests only.  A corpus match is
diagnostic evidence; it is not a generalized matrix conversion or production
permission.
"""

from __future__ import annotations

import argparse
import fractions
import hashlib
import importlib.util
import json
import math
import os
import pathlib
import re
import stat
import sys
import types
from dataclasses import dataclass
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
CAPTURE_BASE = ROOT / "captures" / "private"
MAX_FILE_BYTES = 8 * 1024 * 1024
MAX_MANIFEST_BYTES = 16 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_RESULT_BYTES = 64 * 1024
EVENT = "owner-rotation-candidate-admission"
SCHEMA = 1
ADMISSION_SOURCE_SHA256 = "406a9bc227faa63a8f918943240b54a2e5e966290c953d95e09b7557a922c78d"
HISTORICAL_RECIPROCAL_REFERENCE_SHA256 = "745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189"

ROLE_ROOTS = {
    "pine05-schema12": (12, "rigid-quaternion-schema12-pine05"),
    "pine04-schema12": (12, "rigid-quaternion-schema12-pine04"),
    "translated-schema12": (12, "rigid-quaternion-schema12-translated"),
    "fish04-schema13": (13, "rigid-source-schema13-fish04"),
    "kagrumez-schema14": (14, "rigid-source-schema14-kagrumez"),
    "controlled-identity-schema14": (14, "controlled-owner-rotation"),
    "controlled-z90-schema14": (14, "controlled-owner-z90"),
}
ROLE_ORDER = tuple(ROLE_ROOTS)
ROLE_FIXTURE = {
    "pine05-schema12": "meshes/landscape/trees/treepineforest05.nif",
    "pine04-schema12": "meshes/landscape/trees/treepineforest04.nif",
    "translated-schema12": "meshes/dlc01/landscape/plants/dlc1treepinefallenbranch01.nif",
    "fish04-schema13": "meshes/critters/fish/pond fish/pondfish04.nif",
    "kagrumez-schema14": "meshes/dlc02/clutter/quest/kagrumezcontrolgeminv01.nif",
    "controlled-identity-schema14": "meshes/landscape/trees/treepineforest05.nif",
    "controlled-z90-schema14": "meshes/landscape/trees/treepineforest05.nif",
}
ARTIFACTS = ("GrassOracle.log", "Skyrim.ini", "SkyrimPrefs.ini")
IDENTITY_LABELS = (
    "GrassOracle.dll.source",
    "GrassOracle.dll.overlay",
    "versionlib-1-6-1170-0.bin.source-overlay",
)
SAFE_NAME = re.compile(r"^[A-Za-z0-9._-]+$")
HEX64 = re.compile(r"^[0-9a-f]{64}$")


class AdmissionError(ValueError):
    """Malformed or unauthenticated evidence fails closed."""


class ModelRefusal(ValueError):
    """The exact diagnostic arithmetic cannot evaluate a candidate."""


@dataclass(frozen=True)
class HeldRoot:
    fd: int
    name: str
    device: int
    inode: int


@dataclass(frozen=True)
class Artifact:
    payload: bytes
    device: int
    inode: int
    size: int
    mode: int


def _owner(info: os.stat_result, label: str, *, directory: bool = False) -> None:
    if (stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)) is False:
        raise AdmissionError(f"{label}-type-refused")
    if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) & 0o022:
        raise AdmissionError(f"{label}-ownership-refused")


def _root_stat(root: HeldRoot) -> os.stat_result:
    info = os.fstat(root.fd)
    _owner(info, root.name, directory=True)
    if (info.st_dev, info.st_ino) != (root.device, root.inode):
        raise AdmissionError("capture-root-identity-changed")
    return info


def _open_root(value: str, role: str) -> HeldRoot:
    if not isinstance(value, str) or "\x00" in value:
        raise AdmissionError("capture-root-name-refused")
    expected_schema, stem = ROLE_ROOTS[role]
    expected_names = {f"20260823-{stem}-{i:02d}" for i in range(1, 4)}
    name = pathlib.Path(value).name
    expected_path = CAPTURE_BASE / name
    if name not in expected_names or os.path.abspath(value) != os.path.abspath(expected_path):
        raise AdmissionError("capture-root-role-name-refused")
    try:
        base_fd = os.open(
            CAPTURE_BASE,
            os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
        )
    except OSError as error:
        raise AdmissionError("capture-base-open-refused") from error
    try:
        base_info = os.fstat(base_fd)
        _owner(base_info, "capture-base", directory=True)
        fd = os.open(
            name,
            os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
            dir_fd=base_fd,
        )
    except OSError as error:
        raise AdmissionError("capture-root-open-refused") from error
    finally:
        os.close(base_fd)
    try:
        info = os.fstat(fd)
        _owner(info, role, directory=True)
        check_fd = os.open(
            CAPTURE_BASE,
            os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0),
        )
        try:
            entry = os.stat(name, dir_fd=check_fd, follow_symlinks=False)
        finally:
            os.close(check_fd)
        if (entry.st_dev, entry.st_ino) != (info.st_dev, info.st_ino):
            raise AdmissionError("capture-root-entry-replaced")
        return HeldRoot(fd, name, info.st_dev, info.st_ino)
    except Exception:
        os.close(fd)
        raise


def _read_fd(fd: int, size: int) -> bytes:
    parts: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, min(1024 * 1024, remaining))
        if not chunk:
            raise AdmissionError("capture-artifact-short")
        parts.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise AdmissionError("capture-artifact-grew")
    return b"".join(parts)


def _read_artifact(root: HeldRoot, name: str, maximum: int = MAX_FILE_BYTES) -> Artifact:
    if not SAFE_NAME.fullmatch(name):
        raise AdmissionError("capture-artifact-name-refused")
    _root_stat(root)
    try:
        fd = os.open(name, os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), dir_fd=root.fd)
    except OSError as error:
        raise AdmissionError("capture-artifact-open-refused") from error
    try:
        before = os.fstat(fd)
        _owner(before, name)
        if before.st_size < 1 or before.st_size > maximum:
            raise AdmissionError("capture-artifact-size-refused")
        payload = _read_fd(fd, before.st_size)
        after = os.fstat(fd)
        _owner(after, name)
        if (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode)) != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode)):
            raise AdmissionError("capture-artifact-identity-changed")
    finally:
        os.close(fd)
    try:
        entry = os.stat(name, dir_fd=root.fd, follow_symlinks=False)
    except OSError as error:
        raise AdmissionError("capture-artifact-entry-refused") from error
    _owner(entry, name)
    if (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, len(payload)):
        raise AdmissionError("capture-artifact-entry-changed")
    _root_stat(root)
    return Artifact(payload, before.st_dev, before.st_ino, len(payload), stat.S_IMODE(before.st_mode))


def _json_no_duplicates(payload: bytes) -> dict[str, Any]:
    def hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in pairs:
            if key in result:
                raise AdmissionError("capture-duplicate-key-refused")
            result[key] = value
        return result
    try:
        value = json.loads(payload.decode("utf-8"), object_pairs_hook=hook)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise AdmissionError("capture-json-refused") from error
    if not isinstance(value, dict):
        raise AdmissionError("capture-json-object-refused")
    return value


def _record(log: Artifact) -> dict[str, Any]:
    if len(log.payload) > MAX_FILE_BYTES:
        raise AdmissionError("capture-log-size-refused")
    decoder = json.JSONDecoder(object_pairs_hook=lambda pairs: _unique_pairs(pairs))
    records = []
    for line in log.payload.decode("utf-8").splitlines():
        start = line.find("{")
        if start < 0:
            continue
        try:
            record, end = decoder.raw_decode(line[start:])
        except (UnicodeDecodeError, json.JSONDecodeError) as error:
            raise AdmissionError("capture-log-json-refused") from error
        if line[start + end :].strip():
            raise AdmissionError("capture-log-trailing-data-refused")
        if isinstance(record, dict) and record.get("event") == "collision-loader-capture":
            records.append(record)
    if len(records) != 1:
        raise AdmissionError("capture-log-record-count-refused")
    return records[0]


def _unique_pairs(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
    result: dict[str, Any] = {}
    for key, value in pairs:
        if key in result:
            raise AdmissionError("capture-duplicate-key-refused")
        result[key] = value
    return result


def _manifest(root: HeldRoot, artifacts: dict[str, Artifact]) -> tuple[dict[str, str], str]:
    manifest = artifacts["SHA256SUMS"]
    try:
        lines = manifest.payload.decode("ascii").splitlines()
    except UnicodeDecodeError as error:
        raise AdmissionError("capture-manifest-encoding-refused") from error
    if len(lines) != 6:
        raise AdmissionError("capture-manifest-entry-count-refused")
    seen: dict[str, str] = {}
    for line in lines:
        match = re.fullmatch(r"([0-9a-f]{64})  (.+)", line)
        if not match:
            raise AdmissionError("capture-manifest-grammar-refused")
        digest, name = match.groups()
        base = pathlib.PurePosixPath(name).name
        if base in seen or base not in (*ARTIFACTS, *IDENTITY_LABELS):
            raise AdmissionError("capture-manifest-name-refused")
        if base in ARTIFACTS and pathlib.PurePosixPath(name).parent.name != root.name:
            raise AdmissionError("capture-manifest-path-refused")
        if base in IDENTITY_LABELS and name != base:
            raise AdmissionError("capture-manifest-identity-label-refused")
        seen[base] = digest
    if set(seen) != set((*ARTIFACTS, *IDENTITY_LABELS)):
        raise AdmissionError("capture-manifest-closed-set-refused")
    for name in ARTIFACTS:
        if hashlib.sha256(artifacts[name].payload).hexdigest() != seen[name]:
            raise AdmissionError("capture-manifest-artifact-mismatch")
    return {name: seen[name] for name in IDENTITY_LABELS}, hashlib.sha256(manifest.payload).hexdigest()


def _bits_ok(value: Any) -> bool:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 0xFFFFFFFF:
        return False
    exponent = (value >> 23) & 0xFF
    fraction = value & 0x7FFFFF
    return exponent != 0xFF and not (exponent == 0 and fraction)


def _load_admission() -> types.ModuleType:
    path = ROOT / "tools" / "admit_set_rotation_semantics.py"
    parent_fd = os.open(ROOT / "tools", os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
    try:
        parent_before = os.fstat(parent_fd)
        _owner(parent_before, "admission-source-parent", directory=True)
    except Exception:
        os.close(parent_fd)
        raise
    try:
        fd = os.open(path.name, os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), dir_fd=parent_fd)
    except Exception:
        os.close(parent_fd)
        raise
    try:
        info = os.fstat(fd)
        _owner(info, "admission-source")
        if info.st_size > MAX_SOURCE_BYTES:
            raise AdmissionError("admission-source-size-refused")
        payload = _read_fd(fd, info.st_size)
        after = os.fstat(fd)
        if (info.st_dev, info.st_ino, info.st_size) != (after.st_dev, after.st_ino, after.st_size):
            raise AdmissionError("admission-source-identity-changed")
        parent_after = os.fstat(parent_fd)
        if (parent_before.st_dev, parent_before.st_ino, stat.S_IMODE(parent_before.st_mode)) != (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode)):
            raise AdmissionError("admission-source-parent-changed")
    finally:
        os.close(fd)
        os.close(parent_fd)
    if hashlib.sha256(payload).hexdigest() != ADMISSION_SOURCE_SHA256:
        raise AdmissionError("admission-source-hash-refused")
    module = types.ModuleType("authenticated_owner_rotation_arithmetic")
    module.__file__ = str(path)
    sys.modules[module.__name__] = module
    try:
        exec(compile(payload, str(path), "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise AdmissionError("admission-source-compile-refused") from error
    return module


def _word_fraction(module: types.ModuleType, bits: int) -> tuple[int, int, int]:
    return module._word_fraction(bits)


def _matrix_valid(module: types.ModuleType, matrix: list[int]) -> bool:
    if len(matrix) != 9 or not all(_bits_ok(v) for v in matrix):
        return False
    # The retained records are binary32 owner transforms.  This bounded
    # predicate admits only finite rotations (within four binary32 ULPs of
    # orthonormal/determinant-one); it is not a generalized engine contract.
    one = 0x3F800000
    zero = 0
    try:
        rows = [matrix[0:3], matrix[3:6], matrix[6:9]]
        for row in rows:
            norm = module._add32(module._add32(module._mul32(row[0], row[0]), module._mul32(row[1], row[1])), module._mul32(row[2], row[2]))
            if _ulp_distance(norm, one) > 4:
                return False
        for i, j in ((0, 1), (0, 2), (1, 2)):
            dot = module._add32(module._add32(module._mul32(rows[i][0], rows[j][0]), module._mul32(rows[i][1], rows[j][1])), module._mul32(rows[i][2], rows[j][2]))
            # A dot product near zero has no useful ULP distance to zero;
            # use a fixed binary32 magnitude bound instead.
            if (dot & 0x7FFFFFFF) > 0x35800000:
                return False
        a, b, c, d, e, f, g, h, i = matrix
        det = module._add32(module._add32(module._mul32(a, module._add32(module._mul32(e, i), module._mul32(f, h), subtract=True)), module._mul32(b, module._add32(module._mul32(d, i), module._mul32(f, g), subtract=True)), subtract=True), module._mul32(c, module._add32(module._mul32(d, h), module._mul32(e, g), subtract=True)))
        return _ulp_distance(det, one) <= 4
    except Exception:
        return False


def _ulp_distance(left: int, right: int) -> int:
    def ordered(bits: int) -> int:
        return (~bits & 0xFFFFFFFF) if bits & 0x80000000 else bits ^ 0x80000000
    return abs(ordered(left) - ordered(right))


def _compare_f32(module: types.ModuleType, left: int, right: int) -> int:
    """Compare finite binary32 words numerically, including signed zero."""
    sign_left, mant_left, exp_left = module._decode_finite(left)
    sign_right, mant_right, exp_right = module._decode_finite(right)
    if mant_left == 0 and mant_right == 0:
        return 0
    if sign_left != sign_right:
        return -1 if sign_left < sign_right else 1
    if mant_left == 0:
        return -1 if sign_right > 0 else 1
    if mant_right == 0:
        return 1 if sign_left > 0 else -1
    # Compare positive magnitudes by their unbiased exponent and aligned
    # significand; this avoids host float ordering and preserves exactness.
    if exp_left != exp_right:
        result = -1 if exp_left < exp_right else 1
    else:
        result = -1 if mant_left < mant_right else (1 if mant_left > mant_right else 0)
    return result if sign_left > 0 else -result


def _fraction_word(module: types.ModuleType, bits: int) -> fractions.Fraction:
    sign, mantissa, exponent = module._decode_finite(bits)
    if mantissa == 0:
        return fractions.Fraction(0)
    if exponent >= 0:
        magnitude = fractions.Fraction(mantissa << exponent)
    else:
        magnitude = fractions.Fraction(mantissa, 1 << -exponent)
    return magnitude if sign > 0 else -magnitude


def _floor_log2_ratio(numerator: int, denominator: int) -> int:
    if numerator <= 0 or denominator <= 0:
        raise ModelRefusal("sqrt-ratio-domain-refused")
    exponent = numerator.bit_length() - denominator.bit_length()
    if exponent >= 0:
        if numerator < denominator << exponent:
            exponent -= 1
    elif numerator << -exponent < denominator:
        exponent -= 1
    return exponent


def _round_sqrt_ratio(numerator: int, denominator: int, radicand: int, sign: int = 1) -> int:
    """Round numerator/(denominator*sqrt(radicand)) exactly to binary32.

    Every comparison is integer arithmetic on the square of the positive
    quantity.  This is used only by the final-only and direct candidates.
    """
    if numerator < 0 or denominator <= 0 or radicand <= 0 or sign not in {-1, 1}:
        raise ModelRefusal("sqrt-ratio-domain-refused")
    if numerator == 0:
        return 0x80000000 if sign < 0 else 0
    squared_numerator = numerator * numerator
    squared_denominator = denominator * denominator * radicand
    squared_exponent = _floor_log2_ratio(squared_numerator, squared_denominator)
    exponent = squared_exponent // 2
    if exponent > 127:
        raise ModelRefusal("binary32-overflow")
    if exponent >= -126:
        scale_shift = 23 - exponent
        if scale_shift >= 0:
            scaled_num = squared_numerator << (2 * scale_shift)
            scaled_den = squared_denominator
        else:
            scaled_num = squared_numerator
            scaled_den = squared_denominator << (-2 * scale_shift)
        quotient = math.isqrt(scaled_num // scaled_den)
        while (quotient + 1) * (quotient + 1) * scaled_den <= scaled_num:
            quotient += 1
        while quotient * quotient * scaled_den > scaled_num:
            quotient -= 1
        if 4 * scaled_num > (2 * quotient + 1) * (2 * quotient + 1) * scaled_den or (
            4 * scaled_num == (2 * quotient + 1) * (2 * quotient + 1) * scaled_den and quotient & 1
        ):
            quotient += 1
        if quotient >= 1 << 24:
            quotient >>= 1
            exponent += 1
        if exponent > 127:
            raise ModelRefusal("binary32-overflow")
        if quotient < 1 << 23:
            if quotient == 0:
                return 0x80000000 if sign < 0 else 0
            raise ModelRefusal("binary32-nonzero-subnormal")
        if exponent < -126:
            return (0x80000000 if sign < 0 else 0) | 0x00800000
        return (0x80000000 if sign < 0 else 0) | ((exponent + 127) << 23) | (quotient - (1 << 23))
    # Round below the least normal using the subnormal quantum.  A nonzero
    # subnormal result remains refused, while underflow to signed zero and an
    # exact/tied least-normal result are allowed.
    scaled_num = squared_numerator << 298
    scaled_den = squared_denominator
    quotient = math.isqrt(scaled_num // scaled_den)
    while (quotient + 1) * (quotient + 1) * scaled_den <= scaled_num:
        quotient += 1
    while quotient * quotient * scaled_den > scaled_num:
        quotient -= 1
    if 4 * scaled_num > (2 * quotient + 1) * (2 * quotient + 1) * scaled_den or (
        4 * scaled_num == (2 * quotient + 1) * (2 * quotient + 1) * scaled_den and quotient & 1
    ):
        quotient += 1
    if quotient == 0:
        return 0x80000000 if sign < 0 else 0
    if quotient < 1 << 23:
        raise ModelRefusal("binary32-nonzero-subnormal")
    return (0x80000000 if sign < 0 else 0) | 0x00800000


def _role_record(root: HeldRoot, role: str, module: types.ModuleType) -> tuple[dict[str, Any], dict[str, str], str, str]:
    artifacts = {name: _read_artifact(root, name) for name in (*ARTIFACTS, "SHA256SUMS")}
    labels, manifest_digest = _manifest(root, artifacts)
    record = _record(artifacts["GrassOracle.log"])
    expected_schema, _ = ROLE_ROOTS[role]
    if record.get("schema") != expected_schema or record.get("status") != "ready" or record.get("model_path") != ROLE_FIXTURE[role]:
        raise AdmissionError("role-schema-fixture-refused")
    if record.get("collision_owner_transforms_present") is not True or record.get("native_rigid_motion_transform_present") is not True or record.get("native_rigid_motion_quaternions_present") is not True:
        raise AdmissionError("role-transform-presence-refused")
    owner = record.get("collision_owner_world_rotation_bits")
    motion = record.get("native_rigid_motion_rotation_bits")
    q0 = record.get("native_rigid_motion_quaternion0_bits")
    q1 = record.get("native_rigid_motion_quaternion1_bits")
    if not isinstance(owner, list) or not isinstance(motion, list) or not isinstance(q0, list) or not isinstance(q1, list) or len(owner) != 9 or len(motion) != 9 or len(q0) != 4 or len(q1) != 4 or q0 != q1 or not all(_bits_ok(v) for v in (*owner, *motion, *q0)):
        raise AdmissionError("role-transform-shape-refused")
    if all((v & 0x7FFFFFFF) == 0 for v in q0) or not _matrix_valid(module, owner):
        raise AdmissionError("role-transform-validity-refused")
    return record, labels, manifest_digest, hashlib.sha256(artifacts["GrassOracle.log"].payload).hexdigest()


def _convert_f32(module: types.ModuleType, matrix: list[int], orientation: str, branch: str) -> list[int]:
    if orientation == "transposed":
        matrix = [matrix[row + 3 * col] for row in range(3) for col in range(3)]
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = matrix
    one, two, four = 0x3F800000, 0x40000000, 0x40800000
    add, sub, mul, div = module._add32, lambda a, b: module._add32(a, b, subtract=True), module._mul32, module._div32
    def scale_for(term: int) -> int:
        return mul(module._sqrt32(add(term, one)), two)
    def divide(values: list[int], scale: int) -> list[int]:
        return [div(value, scale) for value in values]
    def trace_result(term: int) -> list[int]:
        scale = scale_for(term)
        return divide([sub(m21, m12), sub(m02, m20), sub(m10, m01)], scale) + [div(scale, four)]
    def m00_result(term: int) -> list[int]:
        scale = scale_for(term)
        return [div(scale, four)] + divide([add(m01, m10), add(m02, m20), sub(m21, m12)], scale)
    def m11_result(term: int) -> list[int]:
        scale = scale_for(term)
        return divide([add(m01, m10)], scale) + [div(scale, four)] + divide([add(m12, m21), sub(m02, m20)], scale)
    def m22_result(term: int) -> list[int]:
        scale = scale_for(term)
        return divide([add(m02, m20), add(m12, m21)], scale) + [div(scale, four), div(sub(m10, m01), scale)]
    if branch == "trace":
        return trace_result(add(add(m00, m11), m22))
    if branch == "m00":
        return m00_result(sub(sub(m00, m11), m22))
    if branch == "m11":
        return m11_result(sub(sub(m11, m00), m22))
    if branch == "m22":
        return m22_result(sub(sub(m22, m00), m11))
    if branch != "automatic":
        raise ModelRefusal("branch-unsupported")
    trace = add(add(m00, m11), m22)
    if _compare_f32(module, trace, 0) > 0:
        return _convert_f32(module, matrix, "row-major", "trace")
    if _compare_f32(module, m00, m11) > 0 and _compare_f32(module, m00, m22) > 0:
        return _convert_f32(module, matrix, "row-major", "m00")
    if _compare_f32(module, m11, m22) > 0:
        return _convert_f32(module, matrix, "row-major", "m11")
    return _convert_f32(module, matrix, "row-major", "m22")


def _sqrt_fraction_component(value: fractions.Fraction, sign: int = 1) -> int:
    if value < 0:
        raise ModelRefusal("direct-negative-radicand")
    if value == 0:
        return 0x80000000 if sign < 0 else 0
    return _round_sqrt_ratio(value.numerator, 2, value.numerator * value.denominator, sign)


def _standard_final_only(module: types.ModuleType, matrix: list[int], orientation: str) -> list[int]:
    """Evaluate textbook branches over exact input rationals.

    Only the four final quaternion components are rounded.  Branch selection
    uses exact Fraction comparisons and strict trace/m00/m11 tie order.
    """
    if orientation == "transposed":
        matrix = [matrix[row + 3 * col] for row in range(3) for col in range(3)]
    values = [_fraction_word(module, value) for value in matrix]
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = values
    trace = m00 + m11 + m22
    if trace > 0:
        branch = "trace"
    elif m00 > m11 and m00 > m22:
        branch = "m00"
    elif m11 > m22:
        branch = "m11"
    else:
        branch = "m22"
    one = fractions.Fraction(1)
    if branch == "trace":
        term = trace + one
        if term <= 0:
            raise ModelRefusal("final-only-radicand-refused")
        rad = term.numerator * term.denominator
        x = m21 - m12
        y = m02 - m20
        z = m10 - m01
        result = [_round_sqrt_ratio(abs(x.numerator) * term.denominator, 2 * x.denominator, rad, -1 if x < 0 else 1),
                  _round_sqrt_ratio(abs(y.numerator) * term.denominator, 2 * y.denominator, rad, -1 if y < 0 else 1),
                  _round_sqrt_ratio(abs(z.numerator) * term.denominator, 2 * z.denominator, rad, -1 if z < 0 else 1),
                  _sqrt_fraction_component(term)]
    elif branch == "m00":
        term = one + m00 - m11 - m22
        if term <= 0:
            raise ModelRefusal("final-only-radicand-refused")
        rad = term.numerator * term.denominator
        x = m21 - m12
        y = m01 + m10
        z = m02 + m20
        result = [_sqrt_fraction_component(term),
                  _round_sqrt_ratio(abs(y.numerator) * term.denominator, 2 * y.denominator, rad, -1 if y < 0 else 1),
                  _round_sqrt_ratio(abs(z.numerator) * term.denominator, 2 * z.denominator, rad, -1 if z < 0 else 1),
                  _round_sqrt_ratio(abs(x.numerator) * term.denominator, 2 * x.denominator, rad, -1 if x < 0 else 1)]
    elif branch == "m11":
        term = one - m00 + m11 - m22
        if term <= 0:
            raise ModelRefusal("final-only-radicand-refused")
        rad = term.numerator * term.denominator
        x = m01 + m10
        y = m12 + m21
        z = m02 - m20
        result = [_round_sqrt_ratio(abs(x.numerator) * term.denominator, 2 * x.denominator, rad, -1 if x < 0 else 1),
                  _sqrt_fraction_component(term),
                  _round_sqrt_ratio(abs(y.numerator) * term.denominator, 2 * y.denominator, rad, -1 if y < 0 else 1),
                  _round_sqrt_ratio(abs(z.numerator) * term.denominator, 2 * z.denominator, rad, -1 if z < 0 else 1)]
    else:
        term = one - m00 - m11 + m22
        if term <= 0:
            raise ModelRefusal("final-only-radicand-refused")
        rad = term.numerator * term.denominator
        x = m02 + m20
        y = m12 + m21
        z = m10 - m01
        result = [_round_sqrt_ratio(abs(x.numerator) * term.denominator, 2 * x.denominator, rad, -1 if x < 0 else 1),
                  _round_sqrt_ratio(abs(y.numerator) * term.denominator, 2 * y.denominator, rad, -1 if y < 0 else 1),
                  _sqrt_fraction_component(term),
                  _round_sqrt_ratio(abs(z.numerator) * term.denominator, 2 * z.denominator, rad, -1 if z < 0 else 1)]
    return result


def _direct_component_sqrt(module: types.ModuleType, matrix: list[int], orientation: str) -> list[int]:
    """Exact component-sqrt/copy-sign candidate with negative-radicand refusal."""
    if orientation == "transposed":
        matrix = [matrix[row + 3 * col] for row in range(3) for col in range(3)]
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = [_fraction_word(module, value) for value in matrix]
    one = fractions.Fraction(1)
    rad_x = one + m00 - m11 - m22
    rad_y = one - m00 + m11 - m22
    rad_z = one - m00 - m11 + m22
    rad_w = one + m00 + m11 + m22
    # The direct candidate's copysign source is the exact binary32 subtraction
    # of the authenticated input words, not a Fraction comparison.  This
    # preserves the IEEE signed-zero result of e.g. (-0)-(+0), while the
    # radicand magnitudes above remain exact rational expressions.
    sign_x = -1 if module._add32(matrix[7], matrix[5], subtract=True) & 0x80000000 else 1
    sign_y = -1 if module._add32(matrix[2], matrix[6], subtract=True) & 0x80000000 else 1
    sign_z = -1 if module._add32(matrix[3], matrix[1], subtract=True) & 0x80000000 else 1
    return [_sqrt_fraction_component(rad_x, sign_x), _sqrt_fraction_component(rad_y, sign_y), _sqrt_fraction_component(rad_z, sign_z), _sqrt_fraction_component(rad_w)]


def _reciprocal_trace(module: types.ModuleType, matrix: list[int], orientation: str) -> list[int]:
    """Evaluate the closed F-133 trace-positive reciprocal candidate.

    This deliberately covers only the trace-positive row-major branch.  Each
    binary32 barrier follows the documented historical expression; diagonal
    branches and any implicit normalization remain outside this candidate.
    """
    if orientation != "row-major":
        raise ModelRefusal("reciprocal-trace-layout-refused")
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = matrix
    one = 0x3F800000
    half = 0x3F000000
    trace = module._add32(module._add32(m00, m11), m22)
    if _compare_f32(module, trace, 0) <= 0:
        raise ModelRefusal("reciprocal-trace-nonpositive")
    term = module._add32(trace, one)
    root = module._sqrt32(term)
    reciprocal_s = module._div32(half, root)
    x = module._mul32(module._add32(m21, m12, subtract=True), reciprocal_s)
    y = module._mul32(module._add32(m02, m20, subtract=True), reciprocal_s)
    z = module._mul32(module._add32(m10, m01, subtract=True), reciprocal_s)
    w = module._mul32(root, half)
    return [x, y, z, w]


def _candidate_names() -> list[tuple[str, str, str, str, str]]:
    result = []
    for layout in ("row-major", "transposed"):
        for branch in ("automatic", "trace", "m00", "m11", "m22"):
            for sign in ("as-computed", "global-negation", "canonical-nonnegative-w"):
                result.append((f"{layout}:{branch}:per-operation-binary32:{sign}:none", layout, branch, sign, "none"))
    # These are exact, closed competitors. Their rational expressions are
    # evaluated without host floating-point arithmetic below.
    result.extend([
        ("row-major:automatic:final-only-rounding:as-computed:none", "row-major", "final-only", "as-computed", "none"),
        ("row-major:automatic:per-operation-binary32:as-computed:final-normalization", "row-major", "automatic", "as-computed", "final-normalization"),
        ("row-major:automatic:direct-component-sqrt-copysign:as-computed:none", "row-major", "direct", "as-computed", "none"),
        ("row-major:trace:reciprocal-trace-positive:as-computed:none", "row-major", "reciprocal-trace", "as-computed", "none"),
    ])
    return result


def _sign_variant(q: list[int], sign: str, module: types.ModuleType) -> list[int]:
    if sign == "as-computed":
        return q
    if sign == "global-negation":
        return [value ^ 0x80000000 for value in q]
    if sign == "canonical-nonnegative-w":
        return [value ^ 0x80000000 for value in q] if q[3] & 0x80000000 else q
    raise ModelRefusal("sign-unsupported")


def _evaluate_candidate(module: types.ModuleType, spec: tuple[str, str, str, str, str], matrix: list[int]) -> tuple[list[int], list[int]]:
    name, layout, branch, sign, normalization = spec
    if branch == "final-only":
        q = _standard_final_only(module, matrix, layout)
    elif branch == "direct":
        q = _direct_component_sqrt(module, matrix, layout)
    elif branch == "reciprocal-trace":
        q = _reciprocal_trace(module, matrix, layout)
    else:
        q = _sign_variant(_convert_f32(module, matrix, layout, branch), sign, module)
    if normalization == "final-normalization":
        q = module._normalize_first_quaternion(q)
    motion12 = module.evaluate_candidate(q, ("sign-mask-vector-low-zero-high-sign", "scalar-one-vector", "sign-mask-vector-middle-zero"))
    return q, [motion12[index] for index in (0, 1, 2, 4, 5, 6, 8, 9, 10)]


def _digest(value: Any) -> str:
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":")).encode("ascii")).hexdigest()


def _classify_candidate_exact_count(exact_count: int) -> tuple[str, str, bool]:
    """Return the bounded admission taxonomy for an exact-candidate count."""
    if exact_count == 1:
        return "owner-rotation-conversion-corpus-bounded", "none", True
    if exact_count > 1:
        return "owner-rotation-conversion-refused", "multiple-exact-candidates", False
    return "owner-rotation-conversion-refused", "no-exact-candidate", False


def _validate_root_arguments(roots: dict[str, list[str]]) -> None:
    """Require the exact three canonical suffixes for every closed role."""
    for role in ROLE_ORDER:
        values = roots.get(role)
        if not isinstance(values, list) or len(values) != 3:
            raise AdmissionError("role-exact-three-required")
        _, stem = ROLE_ROOTS[role]
        # The retained roots are named 20260823; do not accept arbitrary
        # same-stem directories.
        expected = [f"20260823-{stem}-{index:02d}" for index in (1, 2, 3)]
        actual = [pathlib.Path(value).name if isinstance(value, str) else "" for value in values]
        if actual != expected or len(set(actual)) != 3:
            raise AdmissionError("role-root-suffix-set-refused")


def _require_global_held_identity_uniqueness(held_by_role: dict[str, list[HeldRoot]]) -> None:
    identities: set[tuple[int, int]] = set()
    for role in ROLE_ORDER:
        for held in held_by_role.get(role, []):
            identity = (held.device, held.inode)
            if identity in identities:
                raise AdmissionError("capture-root-global-identity-alias")
            identities.add(identity)
    if len(identities) != len(ROLE_ORDER) * 3:
        raise AdmissionError("capture-root-global-identity-count-refused")


def _read_spec() -> tuple[dict[str, Any], str]:
    path = ROOT / "tools" / "owner_rotation_candidate_spec.json"
    parent_fd = os.open(ROOT / "tools", os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
    try:
        parent_before = os.fstat(parent_fd)
        _owner(parent_before, "candidate-spec-parent", directory=True)
    except Exception:
        os.close(parent_fd)
        raise
    try:
        fd = os.open(path.name, os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0), dir_fd=parent_fd)
    except Exception:
        os.close(parent_fd)
        raise
    try:
        info = os.fstat(fd)
        _owner(info, "candidate-spec")
        if info.st_size < 1 or info.st_size > MAX_SOURCE_BYTES:
            raise AdmissionError("candidate-spec-size-refused")
        payload = _read_fd(fd, info.st_size)
        after = os.fstat(fd)
        if (info.st_dev, info.st_ino, info.st_size) != (after.st_dev, after.st_ino, after.st_size):
            raise AdmissionError("candidate-spec-identity-changed")
        parent_after = os.fstat(parent_fd)
        if (parent_before.st_dev, parent_before.st_ino, stat.S_IMODE(parent_before.st_mode)) != (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode)):
            raise AdmissionError("candidate-spec-parent-changed")
    finally:
        os.close(fd)
        os.close(parent_fd)
    spec = _json_no_duplicates(payload)
    if set(spec) != {"schema", "event", "matrix_layouts", "branch_orders", "rounding_modes", "sign_modes", "normalization_modes", "additional_formula", "reciprocal_trace_formula", "tie_policy", "production_integration"}:
        raise AdmissionError("candidate-spec-grammar-refused")
    if spec.get("schema") != 1 or spec.get("event") != "owner-rotation-candidate-family" or spec.get("production_integration") is not False:
        raise AdmissionError("candidate-spec-contract-refused")
    if spec.get("matrix_layouts") != ["row-major", "transposed"] or spec.get("branch_orders") != ["automatic-trace-then-largest-diagonal", "trace", "largest-diagonal-m00", "largest-diagonal-m11", "largest-diagonal-m22"] or spec.get("rounding_modes") != ["per-operation-binary32-nearest-even", "final-only-binary32-nearest-even"] or spec.get("sign_modes") != ["as-computed", "global-negation", "canonical-nonnegative-w"] or spec.get("normalization_modes") != ["none", "final-binary32-normalization"] or spec.get("additional_formula") != "direct-component-sqrt-copysign" or spec.get("reciprocal_trace_formula") != "trace-positive;binary32-barriers;reciprocal-multiply-xyz" or spec.get("tie_policy") != "strict-matrix-branch-order;final-only-exact-zero-positive;direct-copysign-binary32-subtraction-sign":
        raise AdmissionError("candidate-spec-family-refused")
    return spec, hashlib.sha256(payload).hexdigest()


def admit(roots: dict[str, list[str]]) -> dict[str, Any]:
    _validate_root_arguments(roots)
    module = _load_admission()
    _, spec_digest = _read_spec()
    loaded: list[tuple[str, dict[str, Any], dict[str, str], str, str, HeldRoot]] = []
    opened: list[HeldRoot] = []
    try:
        held_by_role: dict[str, list[HeldRoot]] = {}
        for role in ROLE_ORDER:
            role_held: list[HeldRoot] = []
            for value in roots[role]:
                held = _open_root(value, role)
                opened.append(held)
                role_held.append(held)
            held_by_role[role] = role_held
        _require_global_held_identity_uniqueness(held_by_role)
        for role in ROLE_ORDER:
            records = []
            labels = None
            manifest_digests = []
            log_digests = []
            for held in held_by_role[role]:
                record, current_labels, manifest_digest, log_digest = _role_record(held, role, module)
                records.append(record)
                manifest_digests.append(manifest_digest)
                log_digests.append(log_digest)
                if labels is None:
                    labels = current_labels
                elif labels != current_labels:
                    raise AdmissionError("role-source-identity-drift")
            if any(record != records[0] for record in records[1:]):
                raise AdmissionError("role-exact-three-agreement-refused")
            loaded.append((role, records[0], labels or {}, _digest(manifest_digests), _digest(log_digests), held_by_role[role][0]))
        source_digest = _digest([item[2] for item in loaded])
        candidate_results = []
        for name, layout, branch, sign, normalization in _candidate_names():
            q_lanes = matrix_lanes = 0
            q_total = matrix_total = 0
            role_exact = 0
            refused = 0
            for _, record, _, _, _, _ in loaded:
                try:
                    q, motion = _evaluate_candidate(module, (name, layout, branch, sign, normalization), record["collision_owner_world_rotation_bits"])
                    expected_q = record["native_rigid_motion_quaternion0_bits"]
                    expected_motion = record["native_rigid_motion_rotation_bits"]
                    q_lanes += sum(a == b for a, b in zip(q, expected_q)); q_total += 4
                    matrix_lanes += sum(a == b for a, b in zip(motion, expected_motion)); matrix_total += 9
                    role_exact += int(q == expected_q and motion == expected_motion)
                except (ModelRefusal, ValueError, ArithmeticError):
                    refused += 1
            candidate_results.append({"name": name, "quaternion_lane_matches": q_lanes, "quaternion_lane_total": q_total, "motion_lane_matches": matrix_lanes, "motion_lane_total": matrix_total, "role_exact_matches": role_exact, "role_count": len(loaded), "refused_records": refused})
        exact = [item for item in candidate_results if item["role_exact_matches"] == len(loaded)]
        status, refusal_reason, unique = _classify_candidate_exact_count(len(exact))
        result = {
            "schema": SCHEMA, "event": EVENT,
            "status": status,
            "scope": "admitted-legacy-roles-only" if unique else "not-admitted",
            "production_integration": False,
            "admitted_roles": [item[0] for item in loaded],
            "excluded_roles": [], "groups": len(loaded), "runs_per_group": 3,
            "q0_q1_agreement_groups": len(loaded), "q0_q1_agreement_total": len(loaded),
            "candidate_family_count": len(candidate_results),
            "candidate_exact_count": len(exact), "candidate_unique": unique,
            "candidate_summary": candidate_results,
            "candidate_summary_sha256": _digest(candidate_results),
            "source_identity_sha256": source_digest,
            "manifest_identity_sha256": _digest([item[3] for item in loaded]),
            "role_record_identity_sha256": _digest([item[4] for item in loaded]),
            "admission_arithmetic_source_sha256": ADMISSION_SOURCE_SHA256,
            "historical_reciprocal_reference_sha256": HISTORICAL_RECIPROCAL_REFERENCE_SHA256,
            "spec_sha256": spec_digest,
            "refusal_reason": refusal_reason,
        }
        encoded = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
        if len(encoded) > MAX_RESULT_BYTES:
            raise AdmissionError("candidate-result-size-refused")
        return result
    finally:
        for held in opened:
            os.close(held.fd)


def _parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    for role in ROLE_ORDER:
        parser.add_argument(f"--{role}", dest=role, action="append", required=True)
    return parser


def main(argv: list[str] | None = None) -> int:
    try:
        args = vars(_parser().parse_args(argv))
        result = admit({role: args[role] for role in ROLE_ORDER})
        print(json.dumps(result, sort_keys=True, separators=(",", ":")))
        return 0
    except (AdmissionError, ModelRefusal, OSError, ValueError, KeyError, TypeError):
        print("owner rotation candidate admission refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
