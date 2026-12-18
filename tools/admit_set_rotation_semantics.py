#!/usr/bin/env python3
"""Attempt the bounded, offline SetRotation semantic-admission proof.

This command authenticates exactly three held pine04 experiment roots and one
pine05 absence control, then keeps all native words in memory.  It emits only
bounded classifications and digests.  The clean-room interpreter below is a
diagnostic candidate: it is never connected to collision, provider, compile,
CGID, or CLI generation code.  A candidate corpus match is not by itself a
semantic promotion; caller ownership and competing-candidate gates remain
explicit.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import math
import os
import pathlib
import stat
import struct
import sys
import types
from dataclasses import dataclass
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
MAX_RESULT_BYTES = 8192
MAX_SOURCE_BYTES = 2 * 1024 * 1024
SCHEMA = 1
EVENT = "set-rotation-semantic-admission"
CORPUS_SHA256 = "07426a24bb61401e180feb1a32e7784c21de3e9500fc59192fc22fa23b4ce00b"
SUMMARIZER_SHA256 = "00ffd88d19f1c0e9d774431c2660b394c2e24715bbe320b939d3842acc139c4a"
SETUP_SHA256 = "86fabb4ff6d658890c3879a609862f403e84b7f8cfba860af98437c8548f5b39"
OUTCOME_SHA256 = "4e1387232a88acfb936f16f40962021dc7533a6ea6669d45bee5952d572f8d0b"
STATIC_IR_SHA256 = "9acf38d1a32785ae273ea7a032f66d291e6d4d0fea33a0e4a75f15f8617a0ddf"
STATIC_SPEC_SHA256 = "68247b2184b5456552536f0d9165554946123a88c6342360509cdfb811400954"
ADAPTER_ANALYZER_SHA256 = "58bbb219ff85c0446d9d2eb39749af73c35ce2dc4970e16fd0ebab05742db373"
SET_DIGEST = "4be2779f3652f8ce67c0daefea7b50cd1cdb6e048a7bb5d3c09706f037675154"
SOURCE_IDENTITY = "67a54525393c2722d7b84f404c1a0cdef8a4977bb171f5c4ecdad2be9482112f"
CAPTURE_SCHEMA = 22
RANGE_FIELDS = (
    "native_rigid_motion_set_rotation_range_nonalias_present",
    "native_rigid_motion_set_rotation_range_nonalias_observation_kind",
    "native_rigid_motion_set_rotation_range_nonalias_sample_count",
    "native_rigid_motion_set_rotation_range_nonalias_source_range_bytes",
    "native_rigid_motion_set_rotation_range_nonalias_destination_range_bytes",
    "native_rigid_motion_set_rotation_range_nonalias_pre_accepted_count",
    "native_rigid_motion_set_rotation_range_nonalias_post_accepted_count",
    "native_rigid_motion_set_rotation_range_nonalias_overlap_reject_count",
    "native_rigid_motion_set_rotation_range_nonalias_overflow_reject_count",
    "native_rigid_motion_set_rotation_range_nonalias_refusal_count",
)
RANGE_EXPECTED = {
    RANGE_FIELDS[0]: True,
    RANGE_FIELDS[1]: "verified-caller-source-destination-range-nonalias",
    RANGE_FIELDS[2]: 13,
    RANGE_FIELDS[3]: 16,
    RANGE_FIELDS[4]: 48,
    RANGE_FIELDS[5]: 13,
    RANGE_FIELDS[6]: 13,
    RANGE_FIELDS[7]: 0,
    RANGE_FIELDS[8]: 0,
    RANGE_FIELDS[9]: 0,
}


class AdmissionError(ValueError):
    """A bounded input or proof gate failed closed."""


class ModelRefusal(ValueError):
    """The diagnostic candidate cannot safely evaluate one input."""


@dataclass(frozen=True)
class SourceFile:
    payload: bytes
    digest: str


def _read_source(path: pathlib.Path, expected: str, label: str) -> SourceFile:
    if not path.is_absolute() or path.parent != ROOT / "tools":
        raise AdmissionError(f"{label}-source-not-canonical")
    directory_flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    parent_fd = -1
    fd = -1
    try:
        parent_fd = os.open(ROOT / "tools", directory_flags)
        parent_info = os.fstat(parent_fd)
        if (
            not stat.S_ISDIR(parent_info.st_mode)
            or parent_info.st_uid != os.getuid()
            or stat.S_IMODE(parent_info.st_mode) & 0o022
        ):
            raise AdmissionError(f"{label}-source-parent-refused")
        fd = os.open(path.name, flags, dir_fd=parent_fd)
    except OSError as error:
        raise AdmissionError(f"{label}-source-open-refused") from error
    except Exception:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)
        raise
    try:
        before = os.fstat(fd)
        if (
            not stat.S_ISREG(before.st_mode)
            or before.st_uid != os.getuid()
            or stat.S_IMODE(before.st_mode) & 0o022
            or before.st_size < 1
            or before.st_size > MAX_SOURCE_BYTES
        ):
            raise AdmissionError(f"{label}-source-type-refused")
        payload = bytearray()
        while len(payload) < before.st_size:
            chunk = os.read(fd, min(64 * 1024, before.st_size - len(payload)))
            if not chunk:
                raise AdmissionError(f"{label}-source-short")
            payload.extend(chunk)
        if os.read(fd, 1):
            raise AdmissionError(f"{label}-source-grew")
        after = os.fstat(fd)
        if (
            not stat.S_ISREG(after.st_mode)
            or after.st_uid != os.getuid()
            or stat.S_IMODE(after.st_mode) & 0o022
            or (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode))
            != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode))
        ):
            raise AdmissionError(f"{label}-source-identity-changed")
        parent_after = os.fstat(parent_fd)
        if (
            not stat.S_ISDIR(parent_after.st_mode)
            or parent_after.st_uid != os.getuid()
            or stat.S_IMODE(parent_after.st_mode) & 0o022
            or (parent_info.st_dev, parent_info.st_ino, parent_info.st_size, stat.S_IMODE(parent_info.st_mode))
            != (parent_after.st_dev, parent_after.st_ino, parent_after.st_size, stat.S_IMODE(parent_after.st_mode))
        ):
            raise AdmissionError(f"{label}-source-parent-changed")
        try:
            entry = os.stat(path.name, dir_fd=parent_fd, follow_symlinks=False)
        except OSError as error:
            raise AdmissionError(f"{label}-source-revalidation-refused") from error
        if (
            not stat.S_ISREG(entry.st_mode)
            or entry.st_uid != os.getuid()
            or stat.S_IMODE(entry.st_mode) & 0o022
            or (entry.st_dev, entry.st_ino, entry.st_size, stat.S_IMODE(entry.st_mode))
            != (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode))
        ):
            raise AdmissionError(f"{label}-source-entry-changed")
        digest = hashlib.sha256(payload).hexdigest()
        if digest != expected:
            raise AdmissionError(f"{label}-source-hash-mismatch")
        return SourceFile(bytes(payload), digest)
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def _load_module(path: pathlib.Path, expected: str, name: str) -> types.ModuleType:
    source = _read_source(path, expected, name)
    module = types.ModuleType(name)
    module.__file__ = str(path)
    sys.modules[name] = module
    try:
        code = compile(source.payload, str(path), "exec", dont_inherit=True)
        exec(code, module.__dict__)
    except Exception as error:
        sys.modules.pop(name, None)
        raise AdmissionError(f"{name}-source-compile-refused") from error
    return module


def _round_nearest_even(quotient: int, remainder: int, denominator: int) -> int:
    twice = remainder * 2
    if twice > denominator or (twice == denominator and quotient & 1):
        return quotient + 1
    return quotient


def _decode_finite(bits: int) -> tuple[int, int, int]:
    if isinstance(bits, bool) or not isinstance(bits, int) or not 0 <= bits <= 0xFFFFFFFF:
        raise ModelRefusal("word-not-uint32")
    sign = -1 if bits >> 31 else 1
    exponent = (bits >> 23) & 0xFF
    fraction = bits & 0x7FFFFF
    if exponent == 0xFF:
        raise ModelRefusal("nonfinite-input-or-intermediate")
    if exponent == 0:
        if fraction:
            raise ModelRefusal("nonzero-subnormal-input-or-intermediate")
        return sign, 0, -149
    return sign, (1 << 23) | fraction, exponent - 150


def _round_binary32(magnitude: int, exponent: int, sign: int) -> int:
    if magnitude == 0:
        return 0x80000000 if sign < 0 else 0
    bit_count = magnitude.bit_length()
    unbiased = bit_count - 1 + exponent
    if unbiased >= -126:
        shift = bit_count - 24
        if shift >= 0:
            quotient, remainder = divmod(magnitude, 1 << shift)
            quotient = _round_nearest_even(quotient, remainder, 1 << shift)
        else:
            quotient = magnitude << -shift
        if quotient >= 1 << 24:
            quotient >>= 1
            unbiased += 1
        if unbiased > 127:
            raise ModelRefusal("binary32-overflow")
        return ((0x80000000 if sign < 0 else 0) |
                ((unbiased + 127) << 23) | (quotient - (1 << 23)))
    shift = exponent + 149
    if shift >= 0:
        quotient = magnitude << shift
    else:
        quotient, remainder = divmod(magnitude, 1 << -shift)
        quotient = _round_nearest_even(quotient, remainder, 1 << -shift)
    if quotient == 0:
        return 0x80000000 if sign < 0 else 0
    if quotient >= 1 << 23:
        return (0x80000000 if sign < 0 else 0) | (1 << 23)
    raise ModelRefusal("binary32-nonzero-subnormal")


def _add32(left: int, right: int, *, subtract: bool = False) -> int:
    sign_left, mant_left, exponent_left = _decode_finite(left)
    sign_right, mant_right, exponent_right = _decode_finite(right)
    if subtract:
        sign_right = -sign_right
    if mant_left == 0 and mant_right == 0:
        return _round_binary32(0, 0, sign_left if sign_left == sign_right else 1)
    exponent = min(exponent_left, exponent_right)
    value = (
        sign_left * (mant_left << (exponent_left - exponent))
        + sign_right * (mant_right << (exponent_right - exponent))
    )
    sign = -1 if value < 0 else 1
    if value == 0:
        sign = -1 if sign_left == sign_right == -1 else 1
    return _round_binary32(abs(value), exponent, sign)


def _mul32(left: int, right: int) -> int:
    sign_left, mant_left, exponent_left = _decode_finite(left)
    sign_right, mant_right, exponent_right = _decode_finite(right)
    return _round_binary32(
        mant_left * mant_right,
        exponent_left + exponent_right,
        sign_left * sign_right,
    )


def _floor_log2_fraction(numerator: int, denominator: int) -> int:
    if numerator <= 0 or denominator <= 0:
        raise ModelRefusal("fraction-domain-refused")
    exponent = numerator.bit_length() - denominator.bit_length()
    if exponent >= 0:
        if numerator < denominator << exponent:
            exponent -= 1
    elif numerator << -exponent < denominator:
        exponent -= 1
    return exponent


def _round_fraction_binary32(numerator: int, denominator: int, sign: int) -> int:
    """Correctly round a positive rational to a finite normal binary32."""

    if numerator < 0 or denominator <= 0 or sign not in {-1, 1}:
        raise ModelRefusal("fraction-domain-refused")
    if numerator == 0:
        return 0x80000000 if sign < 0 else 0
    exponent = _floor_log2_fraction(numerator, denominator)
    if exponent > 127:
        raise ModelRefusal("binary32-overflow")
    scale = 23 - exponent
    if scale >= 0:
        scaled_numerator = numerator << scale
        scaled_denominator = denominator
    else:
        scaled_numerator = numerator
        scaled_denominator = denominator << -scale
    quotient, remainder = divmod(scaled_numerator, scaled_denominator)
    twice = remainder * 2
    if twice > scaled_denominator or (
        twice == scaled_denominator and quotient & 1
    ):
        quotient += 1
    if quotient >= 1 << 24:
        quotient >>= 1
        exponent += 1
        if exponent > 127:
            raise ModelRefusal("binary32-overflow")
    if exponent < -126:
        raise ModelRefusal("binary32-nonzero-subnormal")
    return (
        (0x80000000 if sign < 0 else 0)
        | ((exponent + 127) << 23)
        | (quotient - (1 << 23))
    )


def _word_fraction(bits: int) -> tuple[int, int, int]:
    sign, mantissa, exponent = _decode_finite(bits)
    if mantissa == 0:
        return sign, 0, 1
    if exponent >= 0:
        return sign, mantissa << exponent, 1
    return sign, mantissa, 1 << -exponent


def _div32(numerator_bits: int, denominator_bits: int) -> int:
    sign_n, numerator, denominator_n = _word_fraction(numerator_bits)
    sign_d, denominator, denominator_d = _word_fraction(denominator_bits)
    if denominator == 0:
        raise ModelRefusal("division-by-zero")
    if numerator == 0:
        return 0x80000000 if sign_n * sign_d < 0 else 0
    return _round_fraction_binary32(
        numerator * denominator_d,
        denominator_n * denominator,
        sign_n * sign_d,
    )


def _sqrt32(bits: int) -> int:
    sign, numerator, denominator = _word_fraction(bits)
    if sign < 0 and numerator:
        raise ModelRefusal("sqrt-negative")
    if numerator == 0:
        return 0
    exponent = _floor_log2_fraction(numerator, denominator) // 2
    scale = 23 - exponent
    if scale >= 0:
        scaled_numerator = numerator << (2 * scale)
        scaled_denominator = denominator
    else:
        scaled_numerator = numerator
        scaled_denominator = denominator << (-2 * scale)
    quotient = math.isqrt(scaled_numerator // scaled_denominator)
    lower_distance = scaled_numerator - quotient * quotient * scaled_denominator
    upper_distance = (quotient + 1) * (quotient + 1) * scaled_denominator - scaled_numerator
    if upper_distance < lower_distance or (
        upper_distance == lower_distance and quotient & 1
    ):
        quotient += 1
    if quotient >= 1 << 24:
        quotient >>= 1
        exponent += 1
    if exponent > 127:
        raise ModelRefusal("binary32-overflow")
    if exponent < -126:
        raise ModelRefusal("binary32-nonzero-subnormal")
    return ((exponent + 127) << 23) | (quotient - (1 << 23))


def _normalize_first_quaternion(quaternion: list[int]) -> list[int]:
    if len(quaternion) != 4:
        raise ModelRefusal("quaternion-lane-count")
    norm_square = _add32(
        _add32(_mul32(quaternion[0], quaternion[0]), _mul32(quaternion[1], quaternion[1])),
        _add32(_mul32(quaternion[2], quaternion[2]), _mul32(quaternion[3], quaternion[3])),
    )
    norm = _sqrt32(norm_square)
    reciprocal = _div32(0x3F800000, norm)
    return [_mul32(lane, reciprocal) for lane in quaternion]


def _xor_vector(left: list[int], right: list[int]) -> list[int]:
    return [a ^ b for a, b in zip(left, right)]


def _shufps(destination: list[int], source: list[int], immediate: int) -> list[int]:
    return [
        destination[immediate & 3],
        destination[(immediate >> 2) & 3],
        source[(immediate >> 4) & 3],
        source[(immediate >> 6) & 3],
    ]


def _semantic_constants(
    classes: tuple[str, str, str], *, sign_mask_variant: str = "canonical"
) -> tuple[list[int], list[int], list[int]]:
    zero = 0
    if sign_mask_variant == "canonical":
        sign_mask = 0x80000000
    elif sign_mask_variant == "zero-sign-mask":
        # A deliberately distinct, diagnostic competitor.  It is not an
        # accepted semantic classification and is never used by the default
        # evaluator.
        sign_mask = 0
    else:
        raise ModelRefusal("constant-variant-unsupported")
    one = 0x3F800000
    patterns = {
        "sign-mask-vector-low-zero-high-sign": [zero, sign_mask, sign_mask, sign_mask],
        "scalar-one-vector": [one, zero, zero, zero],
        "sign-mask-vector-middle-zero": [sign_mask, zero, sign_mask, sign_mask],
    }
    try:
        return tuple(patterns[item][:] for item in classes)  # type: ignore[return-value]
    except KeyError as error:
        raise ModelRefusal("constant-semantic-classification-missing") from error


def validate_operation_trace(spec: dict[str, object]) -> dict[str, object]:
    """Validate the structured helper trace represented by the pinned IR."""

    helper = spec.get("helper")
    if not isinstance(helper, dict) or not isinstance(helper.get("instructions"), list):
        raise AdmissionError("operation-trace-helper-missing")
    instructions = helper["instructions"]
    by_delta = {
        item[0]: (item[2], item[3])
        for item in instructions
        if isinstance(item, list) and len(item) == 4 and isinstance(item[0], int)
    }
    expected = {
        32: ("shufps", "$0x41,%xmm7,%xmm0"),
        39: ("shufps", "$0xfe,%xmm7,%xmm7"),
        50: ("shufps", "$0xa5,%xmm1,%xmm6"),
        54: ("shufps", "$0x1a,%xmm1,%xmm1"),
        123: ("shufps", "$0xb1,%xmm7,%xmm7"),
        130: ("shufps", "$0x8d,%xmm5,%xmm1"),
        127: ("movhlps", "%xmm7,%xmm1"),
        43: ("mulss", "%xmm1,%xmm4"),
        81: ("addss", "%xmm0,%xmm7"),
        88: ("subss", "%xmm4,%xmm5"),
        104: ("movss", "%xmm4,%xmm3"),
        111: ("subss", "%xmm6,%xmm5"),
        120: ("movaps", "%xmm1,(%rcx)"),
        134: ("movaps", "%xmm7,0x10(%rcx)"),
        142: ("movaps", "%xmm1,0x20(%rcx)"),
    }
    if any(by_delta.get(delta) != value for delta, value in expected.items()):
        raise AdmissionError("operation-trace-inventory-mismatch")
    trace = {
        "shufps_immediates": [0x41, 0xFE, 0xA5, 0x1A, 0xB1, 0x8D],
        "movhlps": "source-xmm7-high-to-destination-xmm1-low",
        "scalar_lane_operations": ["mulss", "addss", "subss", "movss", "subss"],
        "scalar_lane_preservation": "upper-lanes-preserved",
        "output_stores": ["xmm1@0", "xmm7@16", "xmm1@32"],
    }
    trace["sha256"] = hashlib.sha256(
        json.dumps(trace, sort_keys=True, separators=(",", ":")).encode("ascii")
    ).hexdigest()
    return trace


def evaluate_candidate(
    quaternion: list[int],
    classes: tuple[str, str, str],
    *,
    lane_permutation: tuple[int, int, int, int] | None = None,
    movhlps_direction: str = "source-high-to-destination-low",
    shuffle_mode: str = "canonical",
    sign_mask_variant: str = "canonical",
    arithmetic_variant: str = "canonical",
) -> list[int]:
    """Evaluate the reviewed straight-line graph using only named constants."""

    if len(quaternion) != 4:
        raise ModelRefusal("quaternion-lane-count")
    if lane_permutation is not None:
        if tuple(sorted(lane_permutation)) != (0, 1, 2, 3):
            raise ModelRefusal("lane-permutation-unsupported")
        quaternion = [quaternion[index] for index in lane_permutation]
    if movhlps_direction not in {
        "source-high-to-destination-low",
        "destination-high-preserved-source-high-to-destination-high",
    }:
        raise ModelRefusal("movhlps-variant-unsupported")
    if shuffle_mode not in {"canonical", "source-destination-reversed"}:
        raise ModelRefusal("shuffle-variant-unsupported")
    if arithmetic_variant not in {"canonical", "reassociated-subtractions"}:
        raise ModelRefusal("arithmetic-variant-unsupported")
    slot0, slot1, slot2 = _semantic_constants(classes, sign_mask_variant=sign_mask_variant)
    shuf = _shufps
    if shuffle_mode == "source-destination-reversed":
        shuf = lambda destination, source, immediate: _shufps(source, destination, immediate)
    xmm2 = slot0
    xmm0 = slot1
    xmm7 = list(quaternion)
    xmm1 = list(xmm7)
    xmm0a = list(xmm7)
    xmm1 = [_add32(a, b) for a, b in zip(xmm1, xmm7)]
    xmm0a = shuf(xmm0a, xmm7, 0x41)
    xmm4 = list(xmm7)
    xmm7 = shuf(xmm7, xmm7, 0xFE)
    xmm4[0] = _mul32(xmm4[0], xmm1[0])
    xmm6 = list(xmm1)
    xmm6 = shuf(xmm6, xmm1, 0xA5)
    xmm1 = shuf(xmm1, xmm1, 0x1A)
    xmm7 = [_mul32(a, b) for a, b in zip(xmm1, xmm7)]
    xmm6 = [_mul32(a, b) for a, b in zip(xmm0a, xmm6)]
    xmm7 = _xor_vector(xmm7, slot2)
    xmm7[0] = _add32(xmm7[0], xmm0[0])
    xmm3 = list(xmm6)
    xmm5 = list(xmm0)
    if arithmetic_variant == "canonical":
        xmm5[0] = _add32(xmm5[0], xmm4[0], subtract=True)
    else:
        # A deliberately distinct alternate arithmetic tree: reassociate the
        # two subtractions before the final scalar lane is consumed.  Every
        # operation still rounds through the integer binary32 seam.
        xmm5[0] = _add32(xmm0[0], _add32(xmm4[0], xmm6[0]), subtract=True)
    xmm3 = _xor_vector(xmm3, xmm2)
    xmm1 = list(xmm7)
    xmm7 = _xor_vector(xmm7, xmm2)
    xmm1 = [_add32(a, b, subtract=True) for a, b in zip(xmm1, xmm3)]
    xmm3[0] = xmm4[0]
    xmm7 = [_add32(a, b, subtract=True) for a, b in zip(xmm7, xmm3)]
    if arithmetic_variant == "canonical":
        xmm5[0] = _add32(xmm5[0], xmm6[0], subtract=True)
    first = list(xmm1)
    xmm7 = shuf(xmm7, xmm7, 0xB1)
    # AT&T ``movhlps %xmm7,%xmm1`` moves the source high pair into the
    # destination low pair; the destination high pair is preserved.
    if movhlps_direction == "source-high-to-destination-low":
        xmm1 = [xmm7[2], xmm7[3], xmm1[2], xmm1[3]]
    else:
        xmm1 = [xmm1[0], xmm1[1], xmm7[2], xmm7[3]]
    xmm1 = shuf(xmm1, xmm5, 0x8D)
    return first + xmm7 + xmm1


def _classify_constant_vector(words: list[int]) -> str:
    if len(words) != 4 or any(
        isinstance(word, bool) or not isinstance(word, int) or not 0 <= word <= 0xFFFFFFFF
        for word in words
    ):
        raise AdmissionError("constant-vector-shape-refused")
    zero = {0}
    masks = {0x80000000}
    if words[0] in zero and words[1] in masks and words[2] in masks and words[3] in masks:
        return "sign-mask-vector-low-zero-high-sign"
    if words[0] == 0x3F800000 and all(word in zero for word in words[1:]):
        return "scalar-one-vector"
    if words[0] in masks and words[1] in zero and words[2] in masks and words[3] in masks:
        return "sign-mask-vector-middle-zero"
    raise AdmissionError("constant-semantic-association-unproven")


def classify_constants(records: list[dict[str, object]]) -> tuple[tuple[str, str, str], str]:
    classifications: list[tuple[str, str, str]] = []
    for record in records:
        words = record.get("native_rigid_motion_set_rotation_constant_operand_bits")
        if not isinstance(words, list) or len(words) != 12:
            raise AdmissionError("constant-word-corpus-shape-refused")
        current = tuple(_classify_constant_vector(words[index:index + 4]) for index in range(0, 12, 4))
        classifications.append(current)
    if any(value != classifications[0] for value in classifications[1:]):
        raise AdmissionError("constant-semantic-association-drift")
    encoded = json.dumps(classifications[0], separators=(",", ":")).encode("ascii")
    return classifications[0], hashlib.sha256(encoded).hexdigest()


def compare_model_records(
    records: list[dict[str, object]], classes: tuple[str, str, str]
) -> dict[str, object]:
    """Compare synthetic or held records without reopening any artifact."""

    model_matches = 0
    model_total = 0
    model_digest = hashlib.sha256()
    for record in records:
        inputs = record.get("native_rigid_motion_set_rotation_experiment_input_quaternion_bits")
        outputs = record.get("native_rigid_motion_set_rotation_experiment_output_matrix_bits")
        if not isinstance(inputs, list) or not isinstance(outputs, list) or len(inputs) != 52 or len(outputs) != 156:
            raise AdmissionError("experiment-corpus-shape-refused")
        for index in range(13):
            try:
                candidate = evaluate_candidate(inputs[index * 4:index * 4 + 4], classes)
            except ModelRefusal:
                candidate = []
            expected = outputs[index * 12:index * 12 + 12]
            model_matches += sum(left == right for left, right in zip(candidate, expected))
            model_total += 12
            model_digest.update(json.dumps(candidate, separators=(",", ":")).encode("ascii"))
    return {
        "model_lane_matches": model_matches,
        "model_lane_total": model_total,
        "model_agreement": model_matches == model_total,
        "candidate_output_digest": model_digest.hexdigest(),
    }


REQUIRED_CANDIDATES = (
    "canonical-helper-graph",
    "normalize-first",
    "normalize-first-transposed",
    "transpose-layout",
    "alternate-lane-association",
    "alternate-constant-slot-association",
    "alternate-arithmetic-tree",
    "movhlps-destination-high",
    "shufps-source-destination-reversed",
    "canonical-sign-mask-variant",
)


def validate_caller_provenance(spec: dict[str, object]) -> dict[str, object]:
    """Check the closed, path-local caller/helper register and store edges.

    This intentionally stops at the authenticated caller window.  The native
    capture reads the external motion object after the call; this IR does not
    prove that object is the helper workspace or that its three captured
    columns are the helper's three stores.  The distinction is part of the
    returned proof record, rather than an inferred ownership claim.
    """

    caller = spec.get("caller")
    helper = spec.get("helper")
    data_flow = spec.get("data_flow")
    if not isinstance(caller, dict) or not isinstance(helper, dict) or not isinstance(data_flow, dict):
        raise AdmissionError("caller-provenance-structure-refused")
    instructions = caller.get("instructions")
    helper_instructions = helper.get("instructions")
    if not isinstance(instructions, list) or not isinstance(helper_instructions, list):
        raise AdmissionError("caller-provenance-instruction-list-refused")
    caller_by_delta: dict[int, tuple[object, object]] = {}
    for item in instructions:
        if not isinstance(item, list) or len(item) != 4 or not isinstance(item[0], int):
            raise AdmissionError("caller-provenance-instruction-shape-refused")
        if item[0] in caller_by_delta:
            raise AdmissionError("caller-provenance-duplicate-delta")
        caller_by_delta[item[0]] = (item[2], item[3])
    helper_by_delta: dict[int, tuple[object, object]] = {}
    for item in helper_instructions:
        if not isinstance(item, list) or len(item) != 4 or not isinstance(item[0], int):
            raise AdmissionError("helper-provenance-instruction-shape-refused")
        if item[0] in helper_by_delta:
            raise AdmissionError("helper-provenance-duplicate-delta")
        helper_by_delta[item[0]] = (item[2], item[3])

    required_caller = {
        13: ("mov", "%rcx,%rbx"),
        24: ("mov", "%r8,%rcx"),
        30: ("mov", "%r8,%rdi"),
        27: ("movaps", "(%rdx),%xmm1"),
        33: ("movaps", "%xmm1,0x60(%r8)"),
        38: ("movaps", "(%rdx),%xmm0"),
        41: ("movaps", "%xmm0,0x70(%r8)"),
        46: ("call", "helper-rva-0xa89b70"),
        51: ("movaps", "(%rbx),%xmm0"),
        54: ("movaps", "%xmm0,0x30(%rdi)"),
        108: ("mov", "0x30(%rsp),%rbx"),
        113: ("movaps", "%xmm2,0x40(%rdi)"),
        117: ("movaps", "%xmm2,0x50(%rdi)"),
    }
    if any(caller_by_delta.get(delta) != value for delta, value in required_caller.items()):
        raise AdmissionError("caller-provenance-inventory-mismatch")
    required_helper = {
        20: ("movaps", "(%rdx),%xmm7"),
        120: ("movaps", "%xmm1,(%rcx)"),
        134: ("movaps", "%xmm7,0x10(%rcx)"),
        142: ("movaps", "%xmm1,0x20(%rcx)"),
    }
    if any(helper_by_delta.get(delta) != value for delta, value in required_helper.items()):
        raise AdmissionError("helper-provenance-store-inventory-mismatch")

    expected_flow = {
        "original_object_pointer": "RCX",
        "original_object_alias": "RBX",
        "workspace_pointer": "R8",
        "helper_workspace_argument": "RCX=R8",
        "helper_source_argument": "RDX",
        "source_workspace_offsets": [96, 112],
        "post_call_result_offsets": [0, 16, 32],
    }
    caller_flow = data_flow.get("caller")
    if not isinstance(caller_flow, dict):
        raise AdmissionError("caller-provenance-data-flow-missing")
    if any(
        isinstance(value, str) and "controlled" in value.lower()
        for value in caller_flow.values()
    ):
        raise AdmissionError("caller-provenance-untrusted-input-label")
    for name, expected in expected_flow.items():
        if caller_flow.get(name) != expected:
            raise AdmissionError("caller-provenance-data-flow-mismatch")
    helper_flow = data_flow.get("helper")
    if not isinstance(helper_flow, dict) or helper_flow.get("result_stores") != [["XMM1", 0], ["XMM7", 16], ["XMM1", 32]]:
        raise AdmissionError("helper-provenance-data-flow-mismatch")

    post_call_stores: list[tuple[str, int]] = []
    for delta, (mnemonic, operand) in caller_by_delta.items():
        if delta <= 46 or mnemonic not in {"movaps", "movss", "movl"}:
            continue
        if not isinstance(operand, str) or "%rdi)" not in operand:
            continue
        if ",0x" not in operand:
            continue
        try:
            offset = int(operand.split(",0x", 1)[1].split("(", 1)[0], 16)
        except (IndexError, ValueError):
            raise AdmissionError("caller-provenance-store-offset-refused") from None
        post_call_stores.append((mnemonic, offset))
    helper_offsets = {0, 16, 32}
    if any(offset in helper_offsets for _, offset in post_call_stores):
        raise AdmissionError("caller-provenance-helper-store-overwrite")
    local_summary: dict[str, object] = {
        "status": "path-local-closed",
        "entry_input_register": "RDX",
        "entry_input_provenance": "caller-supplied-rdx-adapter-origin-unproven",
        "entry_workspace_register": "R8",
        "entry_workspace_role": "caller-local-workspace",
        "helper_source": "caller-supplied-RDX-forwarded-to-helper",
        "helper_destination": "RCX=R8=caller-local-workspace",
        "workspace_alias_bindings": ["RCX=R8", "RDI=R8"],
        "helper_store_offsets": [0, 16, 32],
        "post_call_helper_store_overwrite": False,
        "source_destination_nonalias": "unproven-by-window",
        "adapter_entry_provenance": "unproven-by-authenticated-ir",
        "external_capture_output_attribution": "unproven",
        "refusal_reasons": [
            "source-destination-nonalias-unproven",
            "adapter-entry-provenance-unproven",
            "external-capture-output-attribution-unproven",
        ],
    }
    local_summary["sha256"] = hashlib.sha256(
        json.dumps(local_summary, sort_keys=True, separators=(",", ":")).encode("ascii")
    ).hexdigest()
    return local_summary


def _candidate_outputs(
    records: list[dict[str, object]],
    classes: tuple[str, str, str],
    name: str,
) -> tuple[list[int], list[int], list[int], list[int]]:
    if len(records) != 3:
        raise AdmissionError("candidate-corpus-count-refused")
    outputs: list[list[int]] = []
    mismatches: list[int] = []
    for record in records:
        inputs = record.get("native_rigid_motion_set_rotation_experiment_input_quaternion_bits")
        expected = record.get("native_rigid_motion_set_rotation_experiment_output_matrix_bits")
        if not isinstance(inputs, list) or not isinstance(expected, list) or len(inputs) != 52 or len(expected) != 156:
            raise AdmissionError("candidate-corpus-shape-refused")
        produced: list[int] = []
        for index in range(13):
            quaternion = inputs[index * 4:index * 4 + 4]
            if name in {"normalize-first", "normalize-first-transposed"}:
                variant = {}
            elif name == "alternate-lane-association":
                variant = {"lane_permutation": (1, 0, 2, 3)}
            elif name == "alternate-constant-slot-association":
                variant = {"classes": (classes[2], classes[1], classes[0])}
            elif name == "alternate-arithmetic-tree":
                variant = {"arithmetic_variant": "reassociated-subtractions"}
            elif name == "movhlps-destination-high":
                variant = {"movhlps_direction": "destination-high-preserved-source-high-to-destination-high"}
            elif name == "shufps-source-destination-reversed":
                variant = {"shuffle_mode": "source-destination-reversed"}
            elif name == "canonical-sign-mask-variant":
                variant = {"sign_mask_variant": "zero-sign-mask"}
            elif name == "canonical-helper-graph":
                variant = {}
            elif name == "transpose-layout":
                variant = {}
            else:
                raise AdmissionError("candidate-unsupported")
            active_classes = variant.pop("classes", classes)
            if name in {"normalize-first", "normalize-first-transposed"}:
                produced_one = evaluate_candidate(
                    _normalize_first_quaternion(quaternion), active_classes
                )
            else:
                produced_one = evaluate_candidate(quaternion, active_classes, **variant)
            if name in {"transpose-layout", "normalize-first-transposed"}:
                produced_one = [
                    produced_one[0], produced_one[4], produced_one[8], produced_one[3],
                    produced_one[1], produced_one[5], produced_one[9], produced_one[7],
                    produced_one[2], produced_one[6], produced_one[10], produced_one[11],
                ]
            produced.extend(produced_one)
        outputs.append(produced)
        mismatches.append(sum(left != right for left, right in zip(produced, expected)))
    return outputs[0], outputs[1], outputs[2], mismatches  # type: ignore[return-value]


def compare_competing_candidates(
    records: list[dict[str, object]],
    classes: tuple[str, str, str],
    *,
    candidate_names: tuple[str, ...] = REQUIRED_CANDIDATES,
) -> dict[str, object]:
    """Run the closed candidate inventory without exposing native words."""

    if len(records) != 3:
        raise AdmissionError("candidate-corpus-count-refused")
    missing = [name for name in REQUIRED_CANDIDATES if name not in candidate_names]
    unknown = [name for name in candidate_names if name not in REQUIRED_CANDIDATES]
    if missing or unknown or len(set(candidate_names)) != len(candidate_names):
        raise AdmissionError("candidate-set-incomplete")
    report: list[dict[str, object]] = []
    for name in candidate_names:
        produced = _candidate_outputs(records, classes, name)
        mismatch = produced[3]
        digest = hashlib.sha256()
        for output in produced[:3]:
            digest.update(json.dumps(output, separators=(",", ":")).encode("ascii"))
        entry = {
            "name": name,
            "status": "canonical-match" if name == "canonical-helper-graph" and not any(mismatch) else (
                "stable-mismatch" if all(item > 0 for item in mismatch) else "ambiguous"
            ),
            "mismatch_lanes": sum(mismatch),
            "per_run_mismatch_lanes": mismatch,
            "output_digest": digest.hexdigest(),
        }
        report.append(entry)
    encoded = json.dumps(report, sort_keys=True, separators=(",", ":")).encode("ascii")
    unsupported = [item["name"] for item in report if item["status"] == "unsupported-safe-bit-model"]
    ambiguous = [item["name"] for item in report if item["status"] == "ambiguous"]
    unique = not unsupported and not ambiguous and all(
        item["status"] in {"canonical-match", "stable-mismatch"} for item in report
    )
    return {
        "status": "unique" if unique else "not-admitted",
        "unique": unique,
        "required_candidate_count": len(REQUIRED_CANDIDATES),
        "evaluated_candidate_count": len(REQUIRED_CANDIDATES) - len(unsupported),
        "unsupported_candidates": unsupported,
        "ambiguous_candidates": ambiguous,
        "candidates": report,
        "sha256": hashlib.sha256(encoded).hexdigest(),
    }


def _mxcsr_classification(value: object) -> tuple[str, str, str, str, str, str]:
    # MXCSR is a 16-bit register: status bits 0-5, DAZ bit 6, exception
    # masks 7-12 (including invalid-operation mask bit 7), rounding bits
    # 13-14, and FTZ bit 15.  Bits 16-31 are reserved and are excluded by the
    # uint16 bound above; bit 7 is not a reserved-bit check.
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 0xFFFF:
        raise AdmissionError("mxcsr-value-refused")
    rounding = {0: "nearest", 0x2000: "down", 0x4000: "up", 0x6000: "toward-zero"}.get(value & 0x6000)
    if rounding is None:
        raise AdmissionError("mxcsr-rounding-refused")
    return (
        rounding,
        "ftz-on" if value & 0x8000 else "ftz-off",
        "daz-on" if value & 0x40 else "daz-off",
        "exception-status-clear" if not value & 0x3F else "exception-status-sticky",
        "exception-mask-all" if value & 0x1F80 == 0x1F80 else "exception-mask-partial",
        "reserved-clear",
    )


def classify_mxcsr(records: list[dict[str, object]]) -> tuple[tuple[str, ...], str]:
    names = (
        "native_rigid_motion_set_rotation_mxcsr_boundary_pre",
        "native_rigid_motion_set_rotation_mxcsr_boundary_post",
        "native_rigid_motion_set_rotation_mxcsr_identity_reset_pre",
        "native_rigid_motion_set_rotation_mxcsr_identity_reset_post",
        "native_rigid_motion_set_rotation_mxcsr_sample_pre",
        "native_rigid_motion_set_rotation_mxcsr_sample_post",
    )
    values: list[tuple[str, ...]] = []
    for record in records:
        current: list[tuple[str, ...]] = []
        for name in names:
            field = record.get(name)
            if not isinstance(field, list) or not field:
                raise AdmissionError("mxcsr-corpus-shape-refused")
            current.append(tuple(json.dumps(_mxcsr_classification(item), separators=(",", ":")) for item in field))
        values.append(tuple(item for group in current for item in group))
    if any(item != values[0] for item in values[1:]):
        raise AdmissionError("mxcsr-state-drift")
    classification = tuple(json.loads(values[0][0]))
    digest = hashlib.sha256(json.dumps(values[0], separators=(",", ":")).encode("ascii")).hexdigest()
    return classification, digest


def _range_evidence(normalized_records: list[dict[str, object]]) -> str:
    """Require and digest only the fixed, address-free schema-22 range group."""

    if len(normalized_records) != 3:
        raise AdmissionError("range-evidence-corpus-count-refused")
    groups: list[dict[str, object]] = []
    for normalized in normalized_records:
        group = {name: normalized.get(name) for name in RANGE_FIELDS}
        if group != RANGE_EXPECTED:
            raise AdmissionError("schema22-range-evidence-refused")
        groups.append(group)
    payload = {
        "capture_schema": CAPTURE_SCHEMA,
        "roles": ["pine04-1", "pine04-2", "pine04-3"],
        "range_groups": groups,
    }
    return hashlib.sha256(
        json.dumps(payload, sort_keys=True, separators=(",", ":")).encode("ascii")
    ).hexdigest()


def _held_records(pine04: list[str], pine05: str, corpus) -> tuple[list[dict[str, object]], list[dict[str, object]], dict[str, str]]:
    if len(pine04) != 3:
        raise AdmissionError("exactly-three-pine04-roots-required")
    roots: list[tuple[str, Any]] = []
    try:
        for index, value in enumerate(pine04, 1):
            role = f"pine04-{index}"
            try:
                held = corpus._open_root(value, role)
            except (OSError, ValueError, KeyError, TypeError) as error:
                raise AdmissionError("capture-root-open-refused") from error
            roots.append((role, held))
        try:
            held = corpus._open_root(pine05, "pine05-control")
        except (OSError, ValueError, KeyError, TypeError) as error:
            raise AdmissionError("capture-root-open-refused") from error
        roots.append(("pine05-control", held))
        identities = [(root.device, root.inode) for _, root in roots]
        if len(set(identities)) != 4:
            raise AdmissionError("capture-root-identity-alias")
        summarizer = _load_module(ROOT / "tools" / "summarize_collision_capture.py", SUMMARIZER_SHA256, "summarizer")
        setup = _load_module(ROOT / "tools" / "write_collision_prelaunch_setup.py", SETUP_SHA256, "setup-writer")
        outcome = _load_module(ROOT / "tools" / "write_collision_native_outcome.py", OUTCOME_SHA256, "outcome-writer")
        records: list[dict[str, object]] = []
        metadata: list[dict[str, object]] = []
        labels: tuple[str, ...] | None = None
        for role, root in roots:
            try:
                record, manifest, log, entries = corpus._validate_role(
                    root, role, summarizer, setup, outcome
                )
            except (OSError, ValueError, KeyError, TypeError) as error:
                raise AdmissionError("capture-role-validation-refused") from error
            current_labels = tuple(entries[name] for name in corpus.IDENTITY_ONLY_NAMES)
            if labels is None:
                labels = current_labels
            elif labels != current_labels:
                raise AdmissionError("source-identity-drift")
            metadata.append({
                "role": role,
                "device": root.device,
                "inode": root.inode,
                "manifest_sha256": hashlib.sha256(manifest.payload).hexdigest(),
                "log_sha256": hashlib.sha256(log.payload).hexdigest(),
            })
            records.append(record)
        if len(records) != 4 or labels is None:
            raise AdmissionError("capture-role-count-refused")
        normalized_experiments: list[dict[str, object]] = []
        for record in records[:3]:
            normalized = summarizer.normalized_fields(record)
            if (
                record.get("model_path") != summarizer.CAPSULE_PINE04_FIXTURE_PATH
                or normalized.get("status") != "ready"
                or record.get("schema") != CAPTURE_SCHEMA
                or not normalized.get("native_rigid_motion_set_rotation_experiment_present")
                or not normalized.get("native_rigid_motion_set_rotation_constant_operands_present")
                or not normalized.get("native_rigid_motion_set_rotation_mxcsr_present")
                or not corpus._abi_is_absent(normalized)
            ):
                raise AdmissionError("pine04-experiment-contract-refused")
            normalized_experiments.append(normalized)
        range_digest = _range_evidence(normalized_experiments)
        control = records[3]
        try:
            summarizer.validate_absence_record(control)
        except (TypeError, ValueError, KeyError) as error:
            raise AdmissionError("pine05-absence-contract-refused") from error
        if control.get("schema") != CAPTURE_SCHEMA:
            raise AdmissionError("pine05-schema-refused")
        try:
            comparison = summarizer.summarize_set_rotation_records(records[:3])
        except (TypeError, ValueError, KeyError) as error:
            raise AdmissionError("pine04-normalized-agreement-refused") from error
        if comparison.get("normalized_summary_sha256") != SET_DIGEST:
            raise AdmissionError("normalized-summary-digest-refused")
        label_payload = {
            "plugin_source": labels[0],
            "plugin_overlay": labels[1],
            "address_library": labels[2],
        }
        return records[:3], metadata, {
            "source_identity_sha256": hashlib.sha256(
                json.dumps(label_payload, sort_keys=True, separators=(",", ":")).encode("ascii")
            ).hexdigest(),
            "range_evidence_sha256": range_digest,
        }
    finally:
        for _, root in roots:
            os.close(root.fd)


def admit_set(
    pine04: list[str], pine05: str, adapter_window_log: str | None = None,
    *, _return_context: bool = False,
) -> dict[str, object] | tuple[dict[str, object], dict[str, object]]:
    if not ADAPTER_ANALYZER_SHA256:
        raise AdmissionError("adapter-analyzer-pin-uninitialized")
    corpus = _load_module(ROOT / "tools" / "validate_collision_evidence_set.py", CORPUS_SHA256, "corpus-validator")
    static_ir = _load_module(ROOT / "tools" / "set_rotation_static_ir.py", STATIC_IR_SHA256, "static-ir")
    spec, spec_payload = static_ir._read_spec(ROOT / "tools" / "set_rotation_static_ir_spec.json")
    if hashlib.sha256(spec_payload).hexdigest() != STATIC_SPEC_SHA256:
        raise AdmissionError("static-spec-hash-mismatch")
    structural = static_ir.validate_spec(spec)
    if structural.get("status") != "structural-only-refused":
        raise AdmissionError("static-structure-status-unexpected")
    operation_trace = validate_operation_trace(spec)
    caller_provenance = validate_caller_provenance(spec)
    records, metadata, identity = _held_records(pine04, pine05, corpus)
    if identity.get("source_identity_sha256") != SOURCE_IDENTITY:
        raise AdmissionError("source-identity-digest-refused")
    # The control is validated in _held_records by the corpus validator.  The
    # three experiment records are compared again here while still in memory.
    # This avoids a second pathname read and binds the candidate to the exact
    # held log bytes already authenticated by _validate_role.
    constants, constant_digest = classify_constants(records)
    mxcsr, mxcsr_digest = classify_mxcsr(records)
    comparison = compare_model_records(records, constants)
    candidate_comparison = compare_competing_candidates(records, constants)
    adapter_result: dict[str, object] | None = None
    adapter_digest: str | None = None
    adapter_layout_digest: str | None = None
    if adapter_window_log is not None:
        adapter_tool = _load_module(
            ROOT / "tools" / "analyze_set_rotation_adapter.py",
            ADAPTER_ANALYZER_SHA256,
            "adapter-analyzer",
        )
        try:
            adapter_result = adapter_tool.analyze_adapter_log(pathlib.Path(adapter_window_log))
        except (OSError, ValueError, KeyError, TypeError) as error:
            raise AdmissionError("adapter-window-proof-refused") from error
        if adapter_result.get("status") != "adapter-attribution-closed-controlled-path":
            raise AdmissionError("adapter-window-proof-status-refused")
        adapter_digest = hashlib.sha256(
            json.dumps(adapter_result, sort_keys=True, separators=(",", ":")).encode("ascii")
        ).hexdigest()
        adapter_layout_digest = hashlib.sha256(
            json.dumps(
                adapter_result.get("commonlib_layout"),
                sort_keys=True,
                separators=(",", ":"),
            ).encode("ascii")
        ).hexdigest()
    model_matches = comparison["model_lane_matches"]
    model_total = comparison["model_lane_total"]
    model_agreement = model_matches == model_total
    range_evidence_digest = identity.get("range_evidence_sha256")
    if not isinstance(range_evidence_digest, str) or len(range_evidence_digest) != 64:
        raise AdmissionError("schema22-range-proof-missing")
    external_capture_attribution = caller_provenance["external_capture_output_attribution"]
    source_destination_nonalias = caller_provenance["source_destination_nonalias"]
    adapter_source_destination_nonalias = "unproven"
    adapter_attribution = "not-supplied"
    if adapter_result is not None:
        attribution = adapter_result.get("attribution")
        if not isinstance(attribution, dict):
            raise AdmissionError("adapter-attribution-shape-refused")
        adapter_attribution = str(adapter_result["status"])
        external_capture_attribution = attribution.get("external_output_attribution", "unproven")
        adapter_source_destination_nonalias = attribution.get("source_destination_nonalias", "unproven")
    if model_agreement and mxcsr[0] != "nearest":
        refusal = "mxcsr-rounding-domain-unproven"
    elif model_agreement and (mxcsr[1] != "ftz-off" or mxcsr[2] != "daz-off"):
        refusal = "mxcsr-subnormal-domain-unproven"
    elif not model_agreement:
        refusal = "clean-room-candidate-corpus-mismatch"
    elif not candidate_comparison["unique"]:
        refusal = "competing-candidate-gate-unproven"
    elif adapter_result is None:
        refusal = "external-capture-output-attribution-unproven"
    elif external_capture_attribution != "layout-and-source-bound-controlled-path":
        refusal = "external-capture-output-attribution-unproven"
    elif range_evidence_digest is None:
        refusal = "source-destination-nonalias-unproven"
    elif identity.get("source_identity_sha256") != SOURCE_IDENTITY:
        refusal = "source-identity-digest-refused"
    else:
        refusal = "none"
    admitted = refusal == "none"
    if admitted:
        source_destination_nonalias = "observed-schema22-range-proof-joined-to-adapter-layout"
    proof_material = {
        "capture_schema": CAPTURE_SCHEMA,
        "normalized_summary_sha256": SET_DIGEST,
        "source_identity_sha256": SOURCE_IDENTITY,
        "range_evidence_sha256": range_evidence_digest,
        "constant_classification_digest": constant_digest,
        "mxcsr_classification_digest": mxcsr_digest,
        "operation_trace_sha256": operation_trace["sha256"],
        "caller_provenance_sha256": caller_provenance["sha256"],
        "candidate_comparison_sha256": candidate_comparison["sha256"],
        "adapter_proof_sha256": adapter_digest,
        "adapter_source_destination_nonalias": adapter_source_destination_nonalias,
    }
    result: dict[str, object] = {
        "schema": SCHEMA,
        "event": EVENT,
        "status": "semantic-admission-corpus-bounded" if admitted else "semantic-admission-refused",
        "evaluator_admissible": admitted,
        "scope": "schema22-exact-13-corpus-only" if admitted else "not-admitted",
        "safe_domain": "exact-declared-corpus-only" if admitted else "unproven",
        "pine04_runs": 3,
        "capture_schema": CAPTURE_SCHEMA,
        "pine05_absence_verified": True,
        "normalized_summary_sha256": SET_DIGEST,
        "source_identity_sha256": SOURCE_IDENTITY,
        "range_evidence": "schema22-exact-13-source16-destination48-pre13-post13-zero-rejects",
        "range_evidence_sha256": range_evidence_digest,
        "constant_classification": "closed-allowlist-stable-diagnostic",
        "constant_classification_digest": constant_digest,
        "mxcsr_classification": "nearest-ftz-off-daz-off-ambient-stable" if mxcsr[0:3] == ("nearest", "ftz-off", "daz-off") else "unsupported",
        "mxcsr_classification_digest": mxcsr_digest,
        "model_lane_matches": model_matches,
        "model_lane_total": model_total,
        "model_agreement": model_agreement,
        "candidate_output_digest": comparison["candidate_output_digest"],
        "operation_trace_sha256": operation_trace["sha256"],
        "caller_ownership": caller_provenance["status"],
        "caller_provenance_sha256": caller_provenance["sha256"],
        "caller_input_provenance": caller_provenance["entry_input_provenance"],
        "helper_source_provenance": caller_provenance["helper_source"],
        "workspace_alias_bindings": caller_provenance["workspace_alias_bindings"],
        "external_capture_output_attribution": external_capture_attribution,
        "source_destination_nonalias": source_destination_nonalias,
        "adapter_source_destination_nonalias": adapter_source_destination_nonalias,
        "adapter_attribution": adapter_attribution,
        "adapter_proof_sha256": adapter_digest,
        "adapter_decoder_sha256": None if adapter_result is None else adapter_result["decoder_sha256"],
        "adapter_commonlib_layout_sha256": adapter_layout_digest,
        "competing_candidates": candidate_comparison["status"],
        "candidate_comparison_sha256": candidate_comparison["sha256"],
        "candidate_summary": candidate_comparison,
        "proof_digest": hashlib.sha256(
            json.dumps(proof_material, sort_keys=True, separators=(",", ":")).encode("ascii")
        ).hexdigest(),
        "refusal_reason": refusal,
        "static_ir_sha256": STATIC_IR_SHA256,
        "static_spec_sha256": STATIC_SPEC_SHA256,
        "roles": metadata,
    }
    encoded = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    if len(encoded) > MAX_RESULT_BYTES:
        raise AdmissionError("admission-result-too-large")
    if _return_context:
        # This private in-memory seam is used only by the authenticated
        # diagnostic evaluator.  It avoids reopening mutable capture paths
        # after the admission transaction and is never serialized.
        return result, {"records": records, "classes": constants}
    return result


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pine04", action="append", required=True)
    parser.add_argument("--pine05", required=True)
    parser.add_argument(
        "--adapter-window-log",
        help="authenticated historical adapter evidence required for successful corpus-bounded admission",
    )
    return parser


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        result = admit_set(args.pine04, args.pine05, args.adapter_window_log)
    except (AdmissionError, OSError, ValueError, KeyError, TypeError) as error:
        print(f"semantic admission refused: {error}", file=sys.stderr)
        return 2
    except Exception:
        # Do not turn an unexpected malformed private record into a traceback
        # containing a path or arbitrary parser text.
        print("semantic admission refused: bounded-validation-failure", file=sys.stderr)
        return 2
    print(json.dumps(result, sort_keys=True, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
