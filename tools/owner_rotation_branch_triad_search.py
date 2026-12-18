#!/usr/bin/env python3
"""Schema-25 offline selector for one public matrix per diagonal branch.

This is a bounded, diagnostic-only search.  It authenticates its JSON
contract and clean-room exact arithmetic dependency before execution, reads no
captures, and never grants runtime or production permission.
"""

from __future__ import annotations

import hashlib
import json
import os
import pathlib
import stat
import sys
import types
from typing import Any


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
SPEC_PATH = TOOLS / "owner_rotation_branch_triad_search_spec.json"
CANONICAL_SPEC_SHA256 = "99b25d859bd83048e98974ec5c90bab50d1d012d3e6fc783912fea3859867e9a"
MATH_NAME = "owner_rotation_branch_triad_math.py"
MATH_SHA256 = "9eccef39836ba533c7ac0c5e237ecce7784324a4dd62ed0f04aa305ae53ee20e"
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_SPEC_BYTES = 32 * 1024
MAX_RESULT_BYTES = 128 * 1024

ONE = 0x3F800000
HALF = 0x3F000000
TWO = 0x40000000
FOUR = 0x40800000
BRANCHES = ("m00", "m11", "m22")


class SearchError(ValueError):
    pass


def _read_exact(fd: int, size: int, label: str) -> bytes:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        chunk = os.read(fd, min(1024 * 1024, remaining))
        if not chunk:
            raise SearchError(f"{label}-short-read")
        chunks.append(chunk)
        remaining -= len(chunk)
    if os.read(fd, 1):
        raise SearchError(f"{label}-grew")
    return b"".join(chunks)


def _read_tools_file(name: str, maximum: int, label: str) -> bytes:
    if not isinstance(name, str) or not name or pathlib.Path(name).name != name:
        raise SearchError(f"{label}-name-refused")
    parent_fd = fd = -1
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        parent_fd = os.open(TOOLS, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0))
        parent = os.fstat(parent_fd)
        if not stat.S_ISDIR(parent.st_mode) or parent.st_uid != os.getuid() or stat.S_IMODE(parent.st_mode) & 0o022:
            raise SearchError(f"{label}-parent-refused")
        fd = os.open(name, flags, dir_fd=parent_fd)
        before = os.fstat(fd)
        if not stat.S_ISREG(before.st_mode) or before.st_uid != os.getuid() or stat.S_IMODE(before.st_mode) & 0o022:
            raise SearchError(f"{label}-type-refused")
        if before.st_size < 1 or before.st_size > maximum:
            raise SearchError(f"{label}-size-refused")
        payload = _read_exact(fd, before.st_size, label)
        after = os.fstat(fd)
        parent_after = os.fstat(parent_fd)
        identity = (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode), before.st_mtime_ns, before.st_ctime_ns)
        current = (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode), after.st_mtime_ns, after.st_ctime_ns)
        if identity != current:
            raise SearchError(f"{label}-identity-refused")
        if (parent.st_dev, parent.st_ino, stat.S_IMODE(parent.st_mode)) != (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode)):
            raise SearchError(f"{label}-parent-changed")
        entry = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        if not stat.S_ISREG(entry.st_mode) or entry.st_uid != os.getuid() or stat.S_IMODE(entry.st_mode) & 0o022 or (entry.st_dev, entry.st_ino, entry.st_size) != (before.st_dev, before.st_ino, before.st_size):
            raise SearchError(f"{label}-entry-changed")
        return payload
    except OSError as error:
        raise SearchError(f"{label}-open-refused") from error
    finally:
        if fd >= 0:
            os.close(fd)
        if parent_fd >= 0:
            os.close(parent_fd)


def _unique_json(payload: bytes, label: str) -> dict[str, Any]:
    def hook(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in pairs:
            if key in result:
                raise SearchError(f"{label}-duplicate-key-refused")
            result[key] = value
        return result
    try:
        value = json.loads(payload.decode("ascii"), object_pairs_hook=hook)
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise SearchError(f"{label}-json-refused") from error
    if not isinstance(value, dict):
        raise SearchError(f"{label}-object-refused")
    return value


def _validate_spec(spec: dict[str, Any]) -> dict[str, Any]:
    expected = {"schema", "event", "seed", "attempt_bound", "candidate_bound", "selection_bound", "branches", "quaternion_unbiased_exponents", "matrix_layout", "rotation_construction", "matrix_contract", "operation_association", "candidate_family", "rounding", "certificate_result_sha256", "private_inputs", "production_integration"}
    if set(spec) != expected:
        raise SearchError("triad-spec-grammar-refused")
    if spec["schema"] != 1 or spec["event"] != "owner-rotation-branch-triad-search" or spec["seed"] != 2959855665 or spec["branches"] != list(BRANCHES) or spec["quaternion_unbiased_exponents"] != [-7, 0] or spec["matrix_layout"] != "row-major" or spec["rotation_construction"] != "binary32-normalized-quaternion-to-matrix" or spec["matrix_contract"] != "finite;scale-one;orthogonal;determinant-one;strict-largest;trace-nonpositive" or spec["operation_association"] != "1+((largest-other_a)-other_b)" or spec["candidate_family"] != ["reciprocal-largest-diagonal", "inverse-scale-largest-diagonal", "standard-divide", "standard-final-only", "transposed-reciprocal", "global-negation", "reassociated-term"] or spec["rounding"] != "per-operation-binary32-nearest-even" or spec["certificate_result_sha256"] != "9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff" or spec["private_inputs"] is not False or spec["production_integration"] is not False:
        raise SearchError("triad-spec-contract-refused")
    for name, lower, upper in (("seed", 0, 0xFFFFFFFFFFFFFFFF), ("attempt_bound", 1, 65536), ("candidate_bound", 1, 4096), ("selection_bound", 1, 1)):
        value = spec[name]
        if isinstance(value, bool) or not isinstance(value, int) or not lower <= value <= upper:
            raise SearchError(f"triad-spec-{name}-refused")
    return spec


def load_spec() -> tuple[dict[str, Any], str]:
    payload = _read_tools_file(SPEC_PATH.name, MAX_SPEC_BYTES, "triad-spec")
    digest = hashlib.sha256(payload).hexdigest()
    if digest != CANONICAL_SPEC_SHA256:
        raise SearchError("triad-spec-hash-refused")
    return _validate_spec(_unique_json(payload, "triad-spec")), digest


def _load_math() -> types.ModuleType:
    payload = _read_tools_file(MATH_NAME, MAX_SOURCE_BYTES, "triad-math")
    if hashlib.sha256(payload).hexdigest() != MATH_SHA256:
        raise SearchError("triad-math-hash-refused")
    module = types.ModuleType("authenticated_branch_triad_math")
    module.__file__ = str(TOOLS / MATH_NAME)
    sys.modules[module.__name__] = module
    try:
        exec(compile(payload, module.__file__, "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise SearchError("triad-math-compile-refused") from error
    return module


class _SplitMix64:
    def __init__(self, seed: int) -> None:
        self.state = seed & 0xFFFFFFFFFFFFFFFF

    def next(self) -> int:
        self.state = (self.state + 0x9E3779B97F4A7C15) & 0xFFFFFFFFFFFFFFFF
        value = self.state
        value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & 0xFFFFFFFFFFFFFFFF
        value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & 0xFFFFFFFFFFFFFFFF
        return (value ^ (value >> 31)) & 0xFFFFFFFFFFFFFFFF


def _quaternion_word(rng: _SplitMix64) -> int:
    exponent = 120 + (rng.next() % 8)
    fraction = (rng.next() >> 41) & 0x7FFFFF
    sign = (rng.next() >> 63) << 31
    return sign | (exponent << 23) | fraction


def _transpose(matrix: list[int]) -> list[int]:
    return [matrix[row + 3 * col] for row in range(3) for col in range(3)]


def _word_ok(math: types.ModuleType, word: int) -> bool:
    return math.finite_word(word)


def _branch_margin(math: types.ModuleType, matrix: list[int], branch: str) -> int:
    m00, _, _, _, m11, _, _, _, m22 = matrix
    diagonal = {"m00": (m00, m11, m22), "m11": (m11, m00, m22), "m22": (m22, m00, m11)}[branch]
    try:
        trace = math.add32(math.add32(m00, m11), m22)
        trace_margin = max(0, -math.word_fraction(trace).numerator * (1 << 20) // math.word_fraction(trace).denominator)
        return min(math.ulp_distance(diagonal[0], diagonal[1]), math.ulp_distance(diagonal[0], diagonal[2]), trace_margin)
    except (ArithmeticError, ValueError):
        return 0


def _desired(math: types.ModuleType, matrix: list[int], branch: str) -> tuple[int, ...]:
    return math.sequence(matrix, branch, False)


def _candidate_outputs(math: types.ModuleType, matrix: list[int], branch: str) -> dict[str, tuple[int, ...]]:
    desired = _desired(math, matrix, branch)
    alias = math.sequence(matrix, branch, True)
    divide = math.standard_divide(matrix, branch)
    transposed = math.sequence(_transpose(matrix), branch, False)
    reassociated = math.reassociated_sequence(matrix, branch)
    standard = math.standard_final_only(matrix, branch)
    return {
        "reciprocal-largest-diagonal": desired,
        "inverse-scale-largest-diagonal": alias,
        "standard-divide": divide,
        "standard-final-only": standard,
        "transposed-reciprocal": transposed,
        "global-negation": tuple(word ^ math.SIGN for word in desired),
        "reassociated-term": reassociated,
    }


def _class_digest(classes: list[dict[str, Any]]) -> str:
    return hashlib.sha256(json.dumps(classes, sort_keys=True, separators=(",", ":")).encode("ascii")).hexdigest()


def _rank(math: types.ModuleType, matrix: list[int], branch: str, outputs: dict[str, tuple[int, ...]]) -> tuple[int, int, int, tuple[int, ...]]:
    desired = outputs["reciprocal-largest-diagonal"]
    distances = [max(math.ulp_distance(a, b) for a, b in zip(desired, candidate)) for name, candidate in outputs.items() if name not in ("reciprocal-largest-diagonal", "inverse-scale-largest-diagonal")]
    return (-min(distances), -max(distances), -_branch_margin(math, matrix, branch), tuple(matrix))


def _evaluate(math: types.ModuleType, matrix: list[int], branch: str) -> dict[str, Any]:
    outputs = _candidate_outputs(math, matrix, branch)
    classes: list[dict[str, Any]] = []
    seen: dict[tuple[int, ...], int] = {}
    for name in ("reciprocal-largest-diagonal", "inverse-scale-largest-diagonal", "standard-divide", "standard-final-only", "transposed-reciprocal", "global-negation", "reassociated-term"):
        output = outputs[name]
        if output not in seen:
            seen[output] = len(classes)
            classes.append({"class": len(classes), "members": [name], "output_digest": hashlib.sha256(json.dumps(list(output), separators=(",", ":")).encode("ascii")).hexdigest()})
        else:
            classes[seen[output]]["members"].append(name)
    desired_class = next(item["class"] for item in classes if "reciprocal-largest-diagonal" in item["members"])
    return {"semantic_class_count": len(classes), "desired_class": desired_class, "classes_digest": _class_digest(classes), "minimum_competitor_ulp_distance": min(max(math.ulp_distance(a, b) for a, b in zip(outputs["reciprocal-largest-diagonal"], candidate)) for name, candidate in outputs.items() if name not in ("reciprocal-largest-diagonal", "inverse-scale-largest-diagonal")), "maximum_competitor_ulp_distance": max(max(math.ulp_distance(a, b) for a, b in zip(outputs["reciprocal-largest-diagonal"], candidate)) for name, candidate in outputs.items() if name not in ("reciprocal-largest-diagonal", "inverse-scale-largest-diagonal"))}


def search() -> dict[str, Any]:
    spec, spec_digest = load_spec()
    math = _load_math()
    rng = _SplitMix64(spec["seed"])
    counts = {"attempts": 0, "quaternion_constructed": 0, "rotation_valid": 0, "branch_valid": {branch: 0 for branch in BRANCHES}, "domain_refused": {branch: 0 for branch in BRANCHES}}
    candidates: dict[str, list[tuple[list[int], dict[str, Any]]]] = {branch: [] for branch in BRANCHES}
    while counts["attempts"] < spec["attempt_bound"] and any(len(candidates[branch]) < spec["candidate_bound"] for branch in BRANCHES):
        counts["attempts"] += 1
        raw = [_quaternion_word(rng) for _ in range(4)]
        try:
            quaternion = math.normalize_first(raw)
            counts["quaternion_constructed"] += 1
            matrix = math.matrix_from_quaternion(quaternion)
        except (ArithmeticError, ValueError):
            continue
        if not math.matrix_valid(matrix) or any(word in (0, math.SIGN) for word in matrix):
            continue
        counts["rotation_valid"] += 1
        for branch in BRANCHES:
            try:
                math.branch_term(matrix, branch)
                evaluation = _evaluate(math, matrix, branch)
            except (ArithmeticError, ValueError):
                counts["domain_refused"][branch] += 1
                continue
            counts["branch_valid"][branch] += 1
            candidates[branch].append((matrix, evaluation))
    selected: dict[str, Any] = {}
    for branch in BRANCHES:
        ranked = sorted(candidates[branch], key=lambda item: _rank(math, item[0], branch, _candidate_outputs(math, item[0], branch)))
        if not ranked:
            selected[branch] = None
            continue
        matrix, evaluation = ranked[0]
        selected[branch] = {"matrix_words": [f"0x{word:08X}" for word in matrix], "trace_margin": _branch_margin(math, matrix, branch), **evaluation}
    status = "triad-selected" if all(selected.values()) else "triad-refused"
    result: dict[str, Any] = {"schema": 1, "event": spec["event"], "status": status, "production_integration": False, "private_inputs": False, "seed": spec["seed"], "attempt_bound": spec["attempt_bound"], "candidate_bound": spec["candidate_bound"], "attempts": counts["attempts"], "quaternion_constructed": counts["quaternion_constructed"], "rotation_valid": counts["rotation_valid"], "branch_valid": counts["branch_valid"], "domain_refused": counts["domain_refused"], "selected": selected, "spec_sha256": spec_digest, "certificate_result_sha256": spec["certificate_result_sha256"]}
    encoded = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    if len(encoded) > MAX_RESULT_BYTES:
        raise SearchError("triad-result-size-refused")
    result["result_sha256"] = hashlib.sha256(encoded).hexdigest()
    return result


def main(argv: list[str] | None = None) -> int:
    del argv
    try:
        print(json.dumps(search(), sort_keys=True, separators=(",", ":")))
        return 0
    except (OSError, SearchError, ArithmeticError, ValueError, KeyError, TypeError):
        print("owner-rotation branch triad search refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
