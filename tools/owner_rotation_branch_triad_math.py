#!/usr/bin/env python3
"""Independent exact arithmetic for the schema-25 branch triad selector.

The implementation deliberately uses Fraction and integer square-root
operations only.  It has no import from a candidate/conversion evaluator and
never converts a value through host floating point.
"""

from __future__ import annotations

from fractions import Fraction
from math import isqrt

SIGN = 0x80000000
FRAC = 0x007FFFFF
EXP = 0x7F800000
MIN_SIG = 1 << 23
MAX_SIG = (1 << 24) - 1
ONE = 0x3F800000
HALF = 0x3F000000
TWO = 0x40000000
FOUR = 0x40800000


class MathRefusal(ValueError):
    pass


def finite_word(bits: int) -> bool:
    if isinstance(bits, bool) or not isinstance(bits, int) or not 0 <= bits <= 0xFFFFFFFF:
        return False
    exponent = (bits & EXP) >> 23
    fraction = bits & FRAC
    return exponent != 0xFF and not (exponent == 0 and fraction)


def normal_word(bits: int) -> bool:
    return finite_word(bits) and ((bits & EXP) >> 23) != 0


def word_fraction(bits: int) -> Fraction:
    if not finite_word(bits):
        raise MathRefusal("nonfinite-or-subnormal-word")
    exponent = (bits & EXP) >> 23
    fraction = bits & FRAC
    if exponent == 0:
        if fraction:
            raise MathRefusal("subnormal-word")
        significand = 0
        power = -149
    else:
        significand = MIN_SIG | fraction
        power = exponent - 150
    value = Fraction(significand) * (Fraction(2) ** power if power >= 0 else Fraction(1, 1 << -power))
    return -value if bits & SIGN else value


def _round_integer(num: int, den: int) -> int:
    quotient, remainder = divmod(num, den)
    twice = remainder * 2
    if twice > den or (twice == den and quotient & 1):
        quotient += 1
    return quotient


def _floor_log2(num: int, den: int) -> int:
    exponent = num.bit_length() - den.bit_length()
    if exponent >= 0:
        if num < den << exponent:
            exponent -= 1
    elif num << -exponent < den:
        exponent -= 1
    return exponent


def round_fraction(value: Fraction, *, negative_zero: bool = False) -> int:
    """Round an exact rational to a finite binary32 normal or zero."""
    if value == 0:
        return SIGN if negative_zero else 0
    sign = SIGN if value < 0 else 0
    value = abs(value)
    exponent = _floor_log2(value.numerator, value.denominator)
    if exponent < -126 or exponent > 127:
        raise MathRefusal("normal-result-required")
    scale = 23 - exponent
    if scale >= 0:
        num, den = value.numerator << scale, value.denominator
    else:
        num, den = value.numerator, value.denominator << -scale
    significand = _round_integer(num, den)
    if significand >= 1 << 24:
        significand >>= 1
        exponent += 1
    if exponent < -126 or exponent > 127 or significand < MIN_SIG or significand > MAX_SIG:
        raise MathRefusal("normal-result-required")
    return sign | ((exponent + 127) << 23) | (significand - MIN_SIG)


def add32(left: int, right: int, *, subtract: bool = False) -> int:
    value = word_fraction(left) + (-word_fraction(right) if subtract else word_fraction(right))
    return round_fraction(value, negative_zero=False)


def mul32(left: int, right: int) -> int:
    return round_fraction(word_fraction(left) * word_fraction(right))


def div32(left: int, right: int) -> int:
    denominator = word_fraction(right)
    if denominator == 0:
        raise MathRefusal("division-by-zero")
    return round_fraction(word_fraction(left) / denominator)


def _round_sqrt_fraction(value: Fraction) -> int:
    if value <= 0:
        raise MathRefusal("sqrt-not-positive")
    exponent = _floor_log2(value.numerator, value.denominator)
    if exponent & 1:
        exponent -= 1
    root_exponent = exponent // 2
    scale = 23 - root_exponent
    if scale >= 0:
        num, den = value.numerator << (2 * scale), value.denominator
    else:
        num, den = value.numerator, value.denominator << (-2 * scale)
    quotient = isqrt(num // den)
    while (quotient + 1) * (quotient + 1) * den <= num:
        quotient += 1
    while quotient * quotient * den > num:
        quotient -= 1
    lower = quotient * quotient * den
    upper_delta = (quotient + 1) * (quotient + 1) * den - num
    lower_delta = num - lower
    if upper_delta < lower_delta or (upper_delta == lower_delta and quotient & 1):
        quotient += 1
    if quotient >= 1 << 24:
        quotient >>= 1
        root_exponent += 1
    if root_exponent < -126 or root_exponent > 127 or quotient < MIN_SIG or quotient > MAX_SIG:
        raise MathRefusal("sqrt-result-not-normal")
    return ((root_exponent + 127) << 23) | (quotient - MIN_SIG)


def _round_over_sqrt(numerator: Fraction, radicand: Fraction) -> int:
    if radicand <= 0:
        raise MathRefusal("sqrt-denominator-not-positive")
    if numerator == 0:
        return 0
    sign = SIGN if numerator < 0 else 0
    numerator = abs(numerator)
    squared = numerator * numerator / radicand
    return _round_sqrt_fraction(squared) | sign


def sqrt32(value: int) -> int:
    fraction = word_fraction(value)
    if fraction <= 0:
        raise MathRefusal("sqrt-not-positive")
    return _round_sqrt_fraction(fraction)


def normalize_first(raw: list[int]) -> list[int]:
    if len(raw) != 4 or not all(normal_word(word) for word in raw):
        raise MathRefusal("quaternion-input-domain")
    squares = [mul32(word, word) for word in raw]
    total = add32(add32(squares[0], squares[1]), add32(squares[2], squares[3]))
    norm = sqrt32(total)
    return [div32(word, norm) for word in raw]


def sub32(left: int, right: int) -> int:
    return add32(left, right, subtract=True)


def matrix_from_quaternion(q: list[int]) -> list[int]:
    if len(q) != 4:
        raise MathRefusal("quaternion-shape")
    x, y, z, w = q
    xx, yy, zz = mul32(x, x), mul32(y, y), mul32(z, z)
    xy, xz, yz = mul32(x, y), mul32(x, z), mul32(y, z)
    wx, wy, wz = mul32(w, x), mul32(w, y), mul32(w, z)
    return [
        sub32(ONE, mul32(TWO, add32(yy, zz))),
        mul32(TWO, sub32(xy, wz)),
        mul32(TWO, add32(xz, wy)),
        mul32(TWO, add32(xy, wz)),
        sub32(ONE, mul32(TWO, add32(xx, zz))),
        mul32(TWO, sub32(yz, wx)),
        mul32(TWO, sub32(xz, wy)),
        mul32(TWO, add32(yz, wx)),
        sub32(ONE, mul32(TWO, add32(xx, yy))),
    ]


def compare(left: int, right: int) -> int:
    a, b = word_fraction(left), word_fraction(right)
    return -1 if a < b else (1 if a > b else 0)


def ordered_word(bits: int) -> int:
    return (~bits & 0xFFFFFFFF) if bits & SIGN else bits ^ SIGN


def ulp_distance(left: int, right: int) -> int:
    return abs(ordered_word(left) - ordered_word(right))


def matrix_valid(matrix: list[int]) -> bool:
    if len(matrix) != 9 or not all(finite_word(word) for word in matrix):
        return False
    try:
        rows = [matrix[0:3], matrix[3:6], matrix[6:9]]
        for row in rows:
            norm = add32(add32(mul32(row[0], row[0]), mul32(row[1], row[1])), mul32(row[2], row[2]))
            if ulp_distance(norm, ONE) > 4:
                return False
        for first, second in ((0, 1), (0, 2), (1, 2)):
            dot = add32(add32(mul32(rows[first][0], rows[second][0]), mul32(rows[first][1], rows[second][1])), mul32(rows[first][2], rows[second][2]))
            if abs(word_fraction(dot)) > Fraction(1, 1 << 20):
                return False
        a, b, c, d, e, f, g, h, i = matrix
        ei_fh = sub32(mul32(e, i), mul32(f, h))
        di_fg = sub32(mul32(d, i), mul32(f, g))
        dh_eg = sub32(mul32(d, h), mul32(e, g))
        determinant = add32(sub32(mul32(a, ei_fh), mul32(b, di_fg)), mul32(c, dh_eg))
        return ulp_distance(determinant, ONE) <= 4
    except MathRefusal:
        return False


def branch_term(matrix: list[int], branch: str) -> int:
    if len(matrix) != 9 or not all(finite_word(word) for word in matrix):
        raise MathRefusal("matrix-domain")
    m00, _, _, _, m11, _, _, _, m22 = matrix
    trace = add32(add32(m00, m11), m22)
    diagonal = {"m00": (m00, m11, m22), "m11": (m11, m00, m22), "m22": (m22, m00, m11)}
    if branch not in diagonal:
        raise MathRefusal("branch-name")
    largest, other_a, other_b = diagonal[branch]
    if compare(trace, 0) > 0 or compare(largest, other_a) <= 0 or compare(largest, other_b) <= 0:
        raise MathRefusal("strict-branch-gate")
    return add32(ONE, sub32(sub32(largest, other_a), other_b))


def sequence(matrix: list[int], branch: str, inverse_scale: bool = False) -> tuple[int, int, int, int]:
    term = branch_term(matrix, branch)
    root = sqrt32(term)
    if inverse_scale:
        scale = mul32(root, TWO)
        scalar = div32(scale, FOUR)
        reciprocal = div32(ONE, scale)
    else:
        scalar = mul32(root, HALF)
        reciprocal = div32(HALF, root)
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = matrix
    del m00, m11, m22
    if branch == "m00":
        lanes = [add32(m01, m10), add32(m02, m20), sub32(m21, m12)]
    elif branch == "m11":
        lanes = [add32(m01, m10), add32(m12, m21), sub32(m02, m20)]
    else:
        lanes = [add32(m02, m20), add32(m12, m21), sub32(m10, m01)]
    result = (scalar, *(mul32(lane, reciprocal) for lane in lanes))
    if not all(normal_word(word) or word == 0 or word == SIGN for word in result):
        raise MathRefusal("sequence-output-domain")
    return result


def standard_divide(matrix: list[int], branch: str) -> tuple[int, int, int, int]:
    """Closed competitor that divides each numerator by rounded ``2*root``."""
    term = branch_term(matrix, branch)
    root = sqrt32(term)
    scale = mul32(root, TWO)
    scalar = div32(scale, FOUR)
    m01, m02, m10, m12, m20, m21 = matrix[1], matrix[2], matrix[3], matrix[5], matrix[6], matrix[7]
    if branch == "m00":
        lanes = [add32(m01, m10), add32(m02, m20), sub32(m21, m12)]
    elif branch == "m11":
        lanes = [add32(m01, m10), add32(m12, m21), sub32(m02, m20)]
    else:
        lanes = [add32(m02, m20), add32(m12, m21), sub32(m10, m01)]
    return (scalar, *(div32(lane, scale) for lane in lanes))


def standard_final_only(matrix: list[int], branch: str) -> tuple[int, int, int, int]:
    values = [word_fraction(word) for word in matrix]
    m00, m01, m02, m10, m11, m12, m20, m21, m22 = values
    one = Fraction(1)
    terms = {"m00": one + m00 - m11 - m22, "m11": one - m00 + m11 - m22, "m22": one - m00 - m11 + m22}
    term = terms[branch]
    if term <= 0:
        raise MathRefusal("standard-radicand")
    root = _round_sqrt_fraction(term)
    # The final-only competitor rounds each mathematically exact component;
    # this intentionally differs from the per-operation input barriers.
    values_by_branch = {
        "m00": [term, m01 + m10, m02 + m20, m21 - m12],
        "m11": [m01 + m10, term, m12 + m21, m02 - m20],
        "m22": [m02 + m20, m12 + m21, term, m10 - m01],
    }
    # Quaternion off-diagonals are numerator/(2*sqrt(term)); retain exact
    # sqrt only through the rounded root, matching the closed final-only
    # competitor's last-rounding boundary.
    components = values_by_branch[branch]
    result = []
    for index, component in enumerate(components):
        if index == {"m00": 0, "m11": 1, "m22": 2}[branch]:
            result.append(root)
        else:
            result.append(_round_over_sqrt(component / 2, term))
    return tuple(result)  # type: ignore[return-value]


def reassociated_sequence(matrix: list[int], branch: str) -> tuple[int, int, int, int]:
    """Same reciprocal class with the explicitly refused reassociated term."""
    m00, _, _, _, m11, _, _, _, m22 = matrix
    if branch == "m00":
        term = sub32(add32(ONE, m00), add32(m11, m22))
    elif branch == "m11":
        term = sub32(add32(ONE, m11), add32(m00, m22))
    else:
        term = sub32(add32(ONE, m22), add32(m00, m11))
    root = sqrt32(term)
    reciprocal = div32(HALF, root)
    scalar = mul32(root, HALF)
    if branch == "m00":
        lanes = [add32(matrix[1], matrix[3]), add32(matrix[2], matrix[6]), sub32(matrix[7], matrix[5])]
    elif branch == "m11":
        lanes = [add32(matrix[1], matrix[3]), add32(matrix[5], matrix[7]), sub32(matrix[2], matrix[6])]
    else:
        lanes = [add32(matrix[2], matrix[6]), add32(matrix[5], matrix[7]), sub32(matrix[3], matrix[1])]
    return (scalar, *(mul32(lane, reciprocal) for lane in lanes))
