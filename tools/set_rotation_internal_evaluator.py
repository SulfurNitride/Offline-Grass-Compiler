#!/usr/bin/env python3
"""Authenticated exact-corpus-only SetRotation diagnostic evaluator.

The evaluator is deliberately disconnected from production code.  It loads
the admission tool through a bounded, no-follow, hash-pinned source boundary,
re-runs admission over the held schema-22 roots, and evaluates only one of
the thirteen authenticated experiment inputs.  A caller-supplied proof dict
or ``evaluator_admissible`` flag is never sufficient.
"""

from __future__ import annotations

import hashlib
import json
import math
import os
import pathlib
import stat
import struct
import sys
import types
from typing import Any, Iterable


ROOT = pathlib.Path(__file__).resolve().parents[1]
MAX_SOURCE_BYTES = 2 * 1024 * 1024
ADMISSION_SOURCE_SHA256 = "406a9bc227faa63a8f918943240b54a2e5e966290c953d95e09b7557a922c78d"


class EvaluationRefusal(ValueError):
    """The helper cannot be evaluated under the currently admitted proof."""


def _float_from_bits(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits))[0]


def validate_binary32_quaternion(words: Iterable[Any]) -> tuple[int, int, int, int]:
    """Validate four binary32 words without converting them for evaluation.

    Finite values and signed zero are accepted.  Nonzero subnormals are
    rejected conservatively; the intermediate overflow/rounding state remains
    a separate proof obligation and is never inferred here.
    """

    if isinstance(words, (str, bytes, bytearray)):
        raise EvaluationRefusal("quaternion input is not four words")
    try:
        iterator = iter(words)
    except Exception:
        raise EvaluationRefusal("quaternion input is not iterable") from None
    values_list: list[Any] = []
    for _ in range(5):
        try:
            values_list.append(next(iterator))
        except StopIteration:
            break
        except Exception:
            raise EvaluationRefusal("quaternion input iteration failed") from None
    values = tuple(values_list)
    if len(values) != 4:
        raise EvaluationRefusal("quaternion input does not contain four words")
    for index, value in enumerate(values):
        if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 0xFFFFFFFF:
            raise EvaluationRefusal(f"quaternion word {index} is not uint32")
        exponent = (value >> 23) & 0xFF
        fraction = value & 0x7FFFFF
        if exponent == 0xFF:
            raise EvaluationRefusal(f"quaternion word {index} is non-finite")
        if exponent == 0 and fraction:
            raise EvaluationRefusal(f"quaternion word {index} is a nonzero subnormal")
        if not math.isfinite(_float_from_bits(value)):
            raise EvaluationRefusal(f"quaternion word {index} is non-finite")
    return values  # type: ignore[return-value]


def _owner_directory(info: os.stat_result) -> None:
    if (
        not stat.S_ISDIR(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise EvaluationRefusal("admission-source-directory-refused")


def _owner_regular(info: os.stat_result) -> None:
    if (
        not stat.S_ISREG(info.st_mode)
        or info.st_uid != os.getuid()
        or stat.S_IMODE(info.st_mode) & 0o022
    ):
        raise EvaluationRefusal("admission-source-file-refused")


def _read_authenticated_admission() -> bytes:
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    directory_flags = flags | os.O_DIRECTORY
    parent_fd = -1
    source_fd = -1
    try:
        parent_fd = os.open(ROOT / "tools", directory_flags)
        parent_before = os.fstat(parent_fd)
        _owner_directory(parent_before)
        source_fd = os.open("admit_set_rotation_semantics.py", flags, dir_fd=parent_fd)
        before = os.fstat(source_fd)
        _owner_regular(before)
        if before.st_size < 1 or before.st_size > MAX_SOURCE_BYTES:
            raise EvaluationRefusal("admission-source-size-refused")
        payload = bytearray()
        while len(payload) < before.st_size:
            chunk = os.read(source_fd, min(64 * 1024, before.st_size - len(payload)))
            if not chunk:
                raise EvaluationRefusal("admission-source-short")
            payload.extend(chunk)
        if os.read(source_fd, 1):
            raise EvaluationRefusal("admission-source-grew")
        after = os.fstat(source_fd)
        _owner_regular(after)
        identity = (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode))
        if identity != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode)):
            raise EvaluationRefusal("admission-source-identity-changed")
        parent_after = os.fstat(parent_fd)
        _owner_directory(parent_after)
        if (
            parent_before.st_dev,
            parent_before.st_ino,
            stat.S_IMODE(parent_before.st_mode),
        ) != (
            parent_after.st_dev,
            parent_after.st_ino,
            stat.S_IMODE(parent_after.st_mode),
        ):
            raise EvaluationRefusal("admission-source-parent-changed")
        entry = os.stat("admit_set_rotation_semantics.py", dir_fd=parent_fd, follow_symlinks=False)
        _owner_regular(entry)
        if (entry.st_dev, entry.st_ino, entry.st_size, stat.S_IMODE(entry.st_mode)) != identity:
            raise EvaluationRefusal("admission-source-entry-changed")
        if hashlib.sha256(payload).hexdigest() != ADMISSION_SOURCE_SHA256:
            raise EvaluationRefusal("admission-source-hash-mismatch")
        return bytes(payload)
    except OSError as error:
        raise EvaluationRefusal("admission-source-open-refused") from error
    finally:
        if source_fd >= 0:
            os.close(source_fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def _load_admission() -> types.ModuleType:
    source = _read_authenticated_admission()
    module = types.ModuleType("authenticated_set_rotation_admission")
    module.__file__ = str(ROOT / "tools" / "admit_set_rotation_semantics.py")
    try:
        sys.modules[module.__name__] = module
        code = compile(source, module.__file__, "exec", dont_inherit=True)
        exec(code, module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise EvaluationRefusal("admission-source-compile-refused") from error
    return module


def evaluate_authenticated_corpus(
    pine04: list[str], pine05: str, adapter_window_log: str, quaternion_words: Iterable[Any]
) -> dict[str, object]:
    """Authenticate the exact four-root proof and evaluate one exact sample."""

    words = validate_binary32_quaternion(quaternion_words)
    if not isinstance(pine04, list) or len(pine04) != 3 or not isinstance(pine05, str):
        raise EvaluationRefusal("exact-corpus-roots-refused")
    if not isinstance(adapter_window_log, str) or not adapter_window_log:
        raise EvaluationRefusal("authenticated-adapter-context-required")
    admission = _load_admission()
    try:
        admitted, context = admission.admit_set(
            pine04,
            pine05,
            adapter_window_log,
            _return_context=True,
        )
    except Exception as error:
        raise EvaluationRefusal("authenticated-admission-refused") from error
    if not isinstance(admitted, dict) or admitted.get("status") != "semantic-admission-corpus-bounded":
        raise EvaluationRefusal("authenticated-admission-not-corpus-bounded")
    if admitted.get("evaluator_admissible") is not True or admitted.get("scope") != "schema22-exact-13-corpus-only":
        raise EvaluationRefusal("authenticated-evaluator-gate-refused")
    if not isinstance(context, dict) or not isinstance(context.get("records"), list):
        raise EvaluationRefusal("authenticated-corpus-context-missing")
    records = context["records"]
    if len(records) != 3:
        raise EvaluationRefusal("authenticated-corpus-run-count-refused")
    matches: list[tuple[int, list[int]]] = []
    for sample in range(13):
        expected_input: tuple[int, ...] | None = None
        expected_output: tuple[int, ...] | None = None
        stable = True
        for record in records:
            inputs = record.get("native_rigid_motion_set_rotation_experiment_input_quaternion_bits")
            outputs = record.get("native_rigid_motion_set_rotation_experiment_output_matrix_bits")
            if not isinstance(inputs, list) or not isinstance(outputs, list) or len(inputs) != 52 or len(outputs) != 156:
                raise EvaluationRefusal("authenticated-corpus-shape-refused")
            current_input = tuple(inputs[sample * 4:sample * 4 + 4])
            current_output = tuple(outputs[sample * 12:sample * 12 + 12])
            if expected_input is None:
                expected_input = current_input
                expected_output = current_output
            elif current_input != expected_input or current_output != expected_output:
                stable = False
        if stable and expected_input == words and expected_output is not None:
            matches.append((sample, list(expected_output)))
    if len(matches) != 1:
        raise EvaluationRefusal("input-is-not-one-exact-declared-corpus-sample")
    sample, output_words = matches[0]
    output_digest = hashlib.sha256(
        json.dumps(output_words, separators=(",", ":")).encode("ascii")
    ).hexdigest()
    return {
        "schema": 1,
        "event": "set-rotation-diagnostic-evaluation",
        "status": "evaluated-exact-corpus-sample",
        "scope": "schema22-exact-13-corpus-only",
        "sample_index": sample,
        "output_words": tuple(output_words),
        "output_digest": output_digest,
        "proof_digest": admitted["proof_digest"],
    }


def evaluate_internal(
    proof: dict[str, Any], quaternion_words: Iterable[Any], *,
    pine04: list[str] | None = None, pine05: str | None = None,
    adapter_window_log: str | None = None,
) -> dict[str, object]:
    """Require authenticated roots; a caller-created proof cannot authorize evaluation."""

    validated = validate_binary32_quaternion(quaternion_words)
    if not isinstance(proof, dict) or proof.get("evaluator_admissible") is not True:
        raise EvaluationRefusal("helper-semantics-unproven")
    if pine04 is None or pine05 is None or adapter_window_log is None:
        raise EvaluationRefusal("evaluator-implementation-not-admitted")
    return evaluate_authenticated_corpus(pine04, pine05, adapter_window_log, validated)
