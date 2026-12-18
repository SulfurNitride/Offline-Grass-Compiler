#!/usr/bin/env python3
"""Bounded offline discriminator for the schema-24 m00 operation order.

The two reviewed expressions are

    reciprocal-m00:              0.5 / sqrt(term)
    inverse-rounded-scale-multiply: (offdiag) / rounded(2*sqrt(term))

where ``term`` is evaluated as ``1 + ((m00-m11)-m22)`` with a binary32
rounding barrier after every operation.  This command generates only
project-authored matrices from binary32 quaternion construction.  It never
opens captures, game/modlist inputs, or private evidence.  A result is a
bounded diagnostic search, not a matrix-conversion or production permission.
"""

from __future__ import annotations

import hashlib
import json
import os
import pathlib
import stat
import sys
import types
from typing import Any, Iterable


ROOT = pathlib.Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
SPEC_PATH = TOOLS / "owner_rotation_m00_sequence_search_spec.json"
CANONICAL_SPEC_SHA256 = "b278fd9dd4af49e1492ea031b5e776faac4a309f1ef0475d1eed9e3cbbe650b4"
ARITHMETIC_NAME = "admit_set_rotation_semantics.py"
ARITHMETIC_SHA256 = "406a9bc227faa63a8f918943240b54a2e5e966290c953d95e09b7557a922c78d"
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_SPEC_BYTES = 16 * 1024
MAX_RESULT_BYTES = 64 * 1024

ONE = 0x3F800000
HALF = 0x3F000000
TWO = 0x40000000
FOUR = 0x40800000


class SearchError(ValueError):
    """Malformed specification or an unsafe bounded search input."""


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
    parent_fd = -1
    fd = -1
    flags = os.O_RDONLY | os.O_CLOEXEC | getattr(os, "O_NOFOLLOW", 0)
    try:
        parent_fd = os.open(
            TOOLS,
            os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC |
            getattr(os, "O_NOFOLLOW", 0),
        )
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
        if (
            (before.st_dev, before.st_ino, before.st_size, stat.S_IMODE(before.st_mode), before.st_mtime_ns, before.st_ctime_ns)
            != (after.st_dev, after.st_ino, after.st_size, stat.S_IMODE(after.st_mode), after.st_mtime_ns, after.st_ctime_ns)
        ):
            raise SearchError(f"{label}-identity-refused")
        if (parent.st_dev, parent.st_ino, stat.S_IMODE(parent.st_mode)) != (parent_after.st_dev, parent_after.st_ino, stat.S_IMODE(parent_after.st_mode)):
            raise SearchError(f"{label}-parent-changed")
        try:
            entry = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        except OSError as error:
            raise SearchError(f"{label}-entry-refused") from error
        if (
            not stat.S_ISREG(entry.st_mode)
            or entry.st_uid != os.getuid()
            or stat.S_IMODE(entry.st_mode) & 0o022
            or (entry.st_dev, entry.st_ino, entry.st_size) !=
            (before.st_dev, before.st_ino, before.st_size)
        ):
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
    expected = {
        "schema", "event", "seed", "attempt_bound", "accepted_bound",
        "separator_output_bound", "quaternion_unbiased_exponents",
        "matrix_layout", "rotation_construction", "matrix_contract",
        "operation_association", "sequences", "rounding", "private_inputs",
        "production_integration",
    }
    if set(spec) != expected:
        raise SearchError("search-spec-grammar-refused")
    if (
        spec["schema"] != 1 or spec["event"] != "owner-rotation-m00-sequence-search"
        or spec["seed"] != 1592639717
        or spec["matrix_layout"] != "row-major"
        or spec["rotation_construction"] != "binary32-normalized-quaternion-to-matrix"
        or spec["matrix_contract"] != "finite;scale-one;orthogonal;determinant-one;strict-m00-largest;trace-nonpositive"
        or spec["operation_association"] != "1+((m00-m11)-m22)"
        or spec["sequences"] != ["reciprocal-m00", "inverse-rounded-scale-multiply"]
        or spec["rounding"] != "per-operation-binary32-nearest-even"
        or spec["private_inputs"] is not False
        or spec["production_integration"] is not False
    ):
        raise SearchError("search-spec-contract-refused")
    for name, lower, upper in (
        ("seed", 0, 0xFFFFFFFFFFFFFFFF),
        ("attempt_bound", 1, 65536),
        ("accepted_bound", 1, 8192),
        ("separator_output_bound", 0, 64),
    ):
        value = spec[name]
        if isinstance(value, bool) or not isinstance(value, int) or not lower <= value <= upper:
            raise SearchError(f"search-spec-{name}-refused")
    if spec["accepted_bound"] > spec["attempt_bound"]:
        raise SearchError("search-spec-bound-order-refused")
    exponents = spec["quaternion_unbiased_exponents"]
    if exponents != [-7, 0]:
        raise SearchError("search-spec-quaternion-domain-refused")
    return spec


def load_spec() -> tuple[dict[str, Any], str]:
    payload = _read_tools_file(SPEC_PATH.name, MAX_SPEC_BYTES, "search-spec")
    digest = hashlib.sha256(payload).hexdigest()
    if digest != CANONICAL_SPEC_SHA256:
        raise SearchError("search-spec-hash-refused")
    spec = _validate_spec(_unique_json(payload, "search-spec"))
    return spec, digest


def _load_arithmetic() -> types.ModuleType:
    payload = _read_tools_file(ARITHMETIC_NAME, MAX_SOURCE_BYTES, "arithmetic-source")
    if hashlib.sha256(payload).hexdigest() != ARITHMETIC_SHA256:
        raise SearchError("arithmetic-source-hash-refused")
    module = types.ModuleType("authenticated_m00_search_arithmetic")
    module.__file__ = str(TOOLS / ARITHMETIC_NAME)
    sys.modules[module.__name__] = module
    try:
        exec(compile(payload, module.__file__, "exec", dont_inherit=True), module.__dict__)
    except Exception as error:
        sys.modules.pop(module.__name__, None)
        raise SearchError("arithmetic-source-compile-refused") from error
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
    # Every generated component is a finite normal binary32 word in
    # [2^-7, 1), with deterministic sign and significand.  No host float is
    # involved in corpus construction.
    exponent = 120 + (rng.next() % 8)
    fraction = (rng.next() >> 41) & 0x7FFFFF
    sign = (rng.next() >> 63) << 31
    return sign | (exponent << 23) | fraction


def _sub(arithmetic: types.ModuleType, left: int, right: int) -> int:
    return arithmetic._add32(left, right, subtract=True)


def _matrix_from_quaternion(arithmetic: types.ModuleType, quaternion: list[int]) -> list[int]:
    if len(quaternion) != 4:
        raise SearchError("quaternion-shape-refused")
    x, y, z, w = quaternion
    mul = arithmetic._mul32
    add = arithmetic._add32
    xx, yy, zz = mul(x, x), mul(y, y), mul(z, z)
    xy, xz, yz = mul(x, y), mul(x, z), mul(y, z)
    wx, wy, wz = mul(w, x), mul(w, y), mul(w, z)
    return [
        _sub(arithmetic, ONE, mul(TWO, add(yy, zz))),
        mul(TWO, _sub(arithmetic, xy, wz)),
        mul(TWO, add(xz, wy)),
        mul(TWO, add(xy, wz)),
        _sub(arithmetic, ONE, mul(TWO, add(xx, zz))),
        mul(TWO, _sub(arithmetic, yz, wx)),
        mul(TWO, _sub(arithmetic, xz, wy)),
        mul(TWO, add(yz, wx)),
        _sub(arithmetic, ONE, mul(TWO, add(xx, yy))),
    ]


def _bits_ok(value: Any) -> bool:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 0xFFFFFFFF:
        return False
    exponent = (value >> 23) & 0xFF
    fraction = value & 0x7FFFFF
    return exponent != 0xFF and not (exponent == 0 and fraction)


def compare_f32(arithmetic: types.ModuleType, left: int, right: int) -> int:
    """Compare finite binary32 words without converting through host floats."""
    sign_left, mant_left, exponent_left = arithmetic._decode_finite(left)
    sign_right, mant_right, exponent_right = arithmetic._decode_finite(right)
    if mant_left == 0 and mant_right == 0:
        return 0
    if sign_left != sign_right:
        return -1 if sign_left < sign_right else 1
    if mant_left == 0:
        return -1 if sign_right > 0 else 1
    if mant_right == 0:
        return 1 if sign_left > 0 else -1
    if exponent_left != exponent_right:
        result = -1 if exponent_left < exponent_right else 1
    else:
        result = -1 if mant_left < mant_right else (1 if mant_left > mant_right else 0)
    return result if sign_left > 0 else -result


def _ulp_distance(left: int, right: int) -> int:
    def ordered(value: int) -> int:
        return (~value & 0xFFFFFFFF) if value & 0x80000000 else value ^ 0x80000000
    return abs(ordered(left) - ordered(right))


def matrix_valid(arithmetic: types.ModuleType, matrix: list[int]) -> bool:
    """Apply the reviewed finite scale-one rotation gate, in binary32."""
    if len(matrix) != 9 or not all(_bits_ok(value) for value in matrix):
        return False
    add = arithmetic._add32
    mul = arithmetic._mul32
    try:
        rows = [matrix[0:3], matrix[3:6], matrix[6:9]]
        for row in rows:
            norm = add(add(mul(row[0], row[0]), mul(row[1], row[1])), mul(row[2], row[2]))
            if _ulp_distance(norm, ONE) > 4:
                return False
        for first, second in ((0, 1), (0, 2), (1, 2)):
            dot = add(add(mul(rows[first][0], rows[second][0]), mul(rows[first][1], rows[second][1])), mul(rows[first][2], rows[second][2]))
            if (dot & 0x7FFFFFFF) > 0x35800000:
                return False
        a, b, c, d, e, f, g, h, i = matrix
        ei_fh = add(mul(e, i), mul(f, h), subtract=True)
        di_fg = add(mul(d, i), mul(f, g), subtract=True)
        dh_eg = add(mul(d, h), mul(e, g), subtract=True)
        determinant = add(add(mul(a, ei_fh), mul(b, di_fg), subtract=True), mul(c, dh_eg))
        return _ulp_distance(determinant, ONE) <= 4
    except Exception:
        return False


def _branch_matrix(arithmetic: types.ModuleType, matrix: list[int]) -> tuple[int, ...]:
    if len(matrix) != 9 or not all(_bits_ok(value) for value in matrix):
        raise SearchError("m00-matrix-domain-refused")
    add = arithmetic._add32
    m00, _, _, _, m11, _, _, _, m22 = matrix
    trace = add(add(m00, m11), m22)
    if compare_f32(arithmetic, trace, 0) > 0 or compare_f32(arithmetic, m00, m11) <= 0 or compare_f32(arithmetic, m00, m22) <= 0:
        raise SearchError("m00-branch-refused")
    # This parenthesization is part of the candidate contract.  The
    # reassociated ``(1+m00)-(m11+m22)`` tree is intentionally not accepted.
    term = add(ONE, _sub(arithmetic, _sub(arithmetic, m00, m11), m22))
    if compare_f32(arithmetic, term, 0) <= 0:
        raise SearchError("m00-radicand-refused")
    return tuple((*matrix, term))


def _sequence(arithmetic: types.ModuleType, matrix: list[int], inverse_scale: bool) -> tuple[int, int, int, int]:
    if not matrix_valid(arithmetic, matrix):
        raise SearchError("rotation-contract-refused")
    terms = _branch_matrix(arithmetic, matrix)
    _, m01, m02, m10, _, m12, m20, m21, _, term = terms
    add = arithmetic._add32
    root = arithmetic._sqrt32(term)
    if inverse_scale:
        scale = arithmetic._mul32(root, TWO)
        reciprocal = arithmetic._div32(ONE, scale)
        scalar = arithmetic._div32(scale, FOUR)
    else:
        reciprocal = arithmetic._div32(HALF, root)
        scalar = arithmetic._mul32(root, HALF)
    result = (
        scalar,
        arithmetic._mul32(add(m01, m10), reciprocal),
        arithmetic._mul32(add(m02, m20), reciprocal),
        arithmetic._mul32(_sub(arithmetic, m21, m12), reciprocal),
    )
    if not all(_bits_ok(word) for word in result):
        raise SearchError("sequence-output-domain-refused")
    return result


def _relation(left: Iterable[int], right: Iterable[int]) -> dict[str, Any]:
    left_words = tuple(left)
    right_words = tuple(right)
    if len(left_words) != 4 or len(right_words) != 4:
        raise SearchError("sequence-output-shape-refused")
    different = [index for index, (a, b) in enumerate(zip(left_words, right_words)) if a != b]
    maximum = max((_ulp_distance(a, b) for a, b in zip(left_words, right_words)), default=0)
    return {
        "status": "separated" if different else "equivalent",
        "different_word_count": len(different),
        "maximum_ulp_distance": maximum,
    }


def compare_sequences(arithmetic: types.ModuleType, matrix: list[int]) -> dict[str, Any]:
    """Compare both exact sequences without exposing intermediate words."""
    try:
        reciprocal = _sequence(arithmetic, matrix, False)
        inverse = _sequence(arithmetic, matrix, True)
    except (SearchError, ArithmeticError, ValueError) as error:
        return {"status": "domain-refused", "reason": str(error)}
    return _relation(reciprocal, inverse)


def _matrix_margin(arithmetic: types.ModuleType, matrix: list[int]) -> int:
    # A deterministic numerical-margin ranking: strict diagonal separation in
    # ULPs, capped by the positive radicand's binary32 magnitude.  It is not a
    # claim about native conditioning.
    try:
        m00, _, _, _, m11, _, _, _, m22, term = _branch_matrix(arithmetic, matrix)
        return min(_ulp_distance(m00, m11), _ulp_distance(m00, m22), term & 0x7FFFFFFF)
    except (SearchError, ArithmeticError, ValueError):
        return 0


def _rank_key(arithmetic: types.ModuleType, matrix: list[int], relation: dict[str, Any]) -> tuple[int, int, int, tuple[int, ...]]:
    return (
        -int(relation.get("different_word_count", 0)),
        -int(relation.get("maximum_ulp_distance", 0)),
        -_matrix_margin(arithmetic, matrix),
        tuple(matrix),
    )


def _digest(value: Any) -> str:
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(",", ":")).encode("ascii")).hexdigest()


def search(spec: dict[str, Any] | None = None) -> dict[str, Any]:
    if spec is not None:
        raise SearchError("search-spec-override-refused")
    spec, spec_digest = load_spec()
    arithmetic = _load_arithmetic()
    rng = _SplitMix64(spec["seed"])
    attempts = quaternion_constructed = rotation_valid = branch_valid = safe_pairs = 0
    equivalent_pairs = separated_pairs = refused_pairs = 0
    accepted_matrices: list[tuple[int, ...]] = []
    separators: list[tuple[tuple[int, ...], dict[str, Any]]] = []
    observations: list[tuple[tuple[int, ...], dict[str, Any]]] = []
    while attempts < spec["attempt_bound"] and len(accepted_matrices) < spec["accepted_bound"]:
        attempts += 1
        raw = [_quaternion_word(rng) for _ in range(4)]
        try:
            quaternion = arithmetic._normalize_first_quaternion(raw)
            quaternion_constructed += 1
            matrix = _matrix_from_quaternion(arithmetic, quaternion)
        except (ArithmeticError, ValueError):
            continue
        if not matrix_valid(arithmetic, matrix):
            continue
        rotation_valid += 1
        try:
            _branch_matrix(arithmetic, matrix)
        except (SearchError, ArithmeticError, ValueError):
            continue
        branch_valid += 1
        relation = compare_sequences(arithmetic, matrix)
        if relation["status"] == "domain-refused":
            refused_pairs += 1
            continue
        safe_pairs += 1
        accepted = tuple(matrix)
        accepted_matrices.append(accepted)
        observations.append((accepted, relation))
        if relation["status"] == "equivalent":
            equivalent_pairs += 1
        else:
            separated_pairs += 1
            separators.append((accepted, relation))
    separators.sort(key=lambda item: _rank_key(arithmetic, list(item[0]), item[1]))
    ranked = sorted(observations, key=lambda item: _rank_key(arithmetic, list(item[0]), item[1]))
    best_rank: dict[str, int] | None = None
    if ranked:
        best_matrix, best_relation = ranked[0]
        best_rank = {
            "different_word_count": int(best_relation["different_word_count"]),
            "maximum_ulp_distance": int(best_relation["maximum_ulp_distance"]),
            "numerical_margin": _matrix_margin(arithmetic, list(best_matrix)),
        }
    published = [
        {
            "matrix_words": [f"0x{word:08X}" for word in matrix],
            **relation,
            "numerical_margin": _matrix_margin(arithmetic, list(matrix)),
        }
        for matrix, relation in separators[:spec["separator_output_bound"]]
    ]
    corpus_digest = _digest([list(matrix) for matrix in accepted_matrices])
    result: dict[str, Any] = {
        "schema": 1,
        "event": "owner-rotation-m00-sequence-search",
        "status": "separator-found" if separated_pairs else "no-bounded-separator",
        "production_integration": False,
        "private_inputs": False,
        "seed": spec["seed"],
        "attempt_bound": spec["attempt_bound"],
        "accepted_bound": spec["accepted_bound"],
        "attempts": attempts,
        "quaternion_constructed": quaternion_constructed,
        "rotation_valid": rotation_valid,
        "branch_valid": branch_valid,
        "safe_pairs": safe_pairs,
        "equivalent_pairs": equivalent_pairs,
        "separated_pairs": separated_pairs,
        "domain_refused_pairs": refused_pairs,
        "best_rank": best_rank,
        "corpus_digest": corpus_digest,
        "spec_sha256": spec_digest,
        "separators": published,
        "refusal_reason": "none" if separated_pairs else "no-valid-bounded-separator",
    }
    encoded = (json.dumps(result, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    if len(encoded) > MAX_RESULT_BYTES:
        raise SearchError("search-result-size-refused")
    return result


def main(argv: list[str] | None = None) -> int:
    del argv
    try:
        print(json.dumps(search(), sort_keys=True, separators=(",", ":")))
        return 0
    except (OSError, SearchError, ArithmeticError, ValueError, KeyError, TypeError):
        print("owner-rotation m00 sequence search refused: bounded-validation-failure", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
