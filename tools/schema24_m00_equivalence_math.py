#!/usr/bin/env python3
"""Clean-room integer/rational binary32 helpers for the m00 certificate.

This file intentionally has no dependency on the existing candidate/search
implementations.  It represents every value as an integer significand and a
power of two, and uses integer nearest-even rounding.  Host floating point is
never used.
"""

from __future__ import annotations

SIGN_MASK = 0x80000000
FRACTION_MASK = 0x007FFFFF
EXPONENT_MASK = 0x7F800000
SIGNIFICAND_MIN = 1 << 23
SIGNIFICAND_MAX = (1 << 24) - 1
NORMAL_EXPONENT_FIELD_MIN = 1
NORMAL_EXPONENT_FIELD_MAX = 254


class MathRefusal(ValueError):
    """The exact model cannot admit a word or rounded result."""


class PositiveNormal:
    """A positive normal binary32 word in integer form."""

    __slots__ = ("bits", "exponent_field", "significand")

    def __init__(self, bits: int, exponent_field: int, significand: int) -> None:
        self.bits = bits
        self.exponent_field = exponent_field
        self.significand = significand

    @property
    def unbiased_exponent(self) -> int:
        return self.exponent_field - 127

    @property
    def power_of_two_exponent(self) -> int:
        # bits = significand * 2**(field - 150)
        return self.exponent_field - 150


def _uint32(bits: int) -> None:
    if isinstance(bits, bool) or not isinstance(bits, int) or not 0 <= bits <= 0xFFFFFFFF:
        raise MathRefusal("word-not-uint32")


def decode_word(bits: int) -> PositiveNormal:
    """Decode exactly one positive finite normal binary32 word."""

    _uint32(bits)
    if bits & SIGN_MASK:
        raise MathRefusal("root-not-positive")
    exponent_field = (bits & EXPONENT_MASK) >> 23
    significand = SIGNIFICAND_MIN | (bits & FRACTION_MASK)
    if exponent_field == 0:
        if bits & FRACTION_MASK:
            raise MathRefusal("root-subnormal")
        raise MathRefusal("root-zero")
    if exponent_field == 0xFF:
        raise MathRefusal("root-nonfinite")
    return PositiveNormal(bits, exponent_field, significand)


def make_word(exponent_field: int, significand: int) -> int:
    """Construct a positive normal word after validating its fields."""

    if (
        isinstance(exponent_field, bool)
        or not isinstance(exponent_field, int)
        or not NORMAL_EXPONENT_FIELD_MIN <= exponent_field <= NORMAL_EXPONENT_FIELD_MAX
        or isinstance(significand, bool)
        or not isinstance(significand, int)
        or not SIGNIFICAND_MIN <= significand <= SIGNIFICAND_MAX
    ):
        raise MathRefusal("normal-fields-refused")
    return (exponent_field << 23) | (significand - SIGNIFICAND_MIN)


def scale_word(value: PositiveNormal, power: int) -> int:
    """Scale a normal word by an exact power of two without rounding."""

    if isinstance(power, bool) or not isinstance(power, int):
        raise MathRefusal("scale-power-refused")
    exponent_field = value.exponent_field + power
    if not NORMAL_EXPONENT_FIELD_MIN <= exponent_field <= NORMAL_EXPONENT_FIELD_MAX:
        raise MathRefusal("scale-result-not-normal")
    return make_word(exponent_field, value.significand)


def round_nearest_even(quotient: int, remainder: int, denominator: int) -> tuple[int, str]:
    """Round a nonnegative quotient/remainder and expose the tie class."""

    if not 0 <= remainder < denominator or denominator <= 0:
        raise MathRefusal("rounding-fraction-refused")
    twice = 2 * remainder
    if twice < denominator:
        return quotient, "lower"
    if twice > denominator:
        return quotient + 1, "upper"
    return quotient + (quotient & 1), "tie-odd" if quotient & 1 else "tie-even"


def floor_log2_fraction(numerator: int, denominator: int) -> int:
    """Return floor(log2(numerator / denominator)) exactly."""

    if numerator <= 0 or denominator <= 0:
        raise MathRefusal("fraction-not-positive")
    exponent = numerator.bit_length() - denominator.bit_length()
    if exponent >= 0:
        if numerator < denominator << exponent:
            exponent -= 1
    elif numerator << -exponent < denominator:
        exponent -= 1
    return exponent


def round_positive_fraction(numerator: int, denominator: int) -> tuple[int, str]:
    """RN-even round a positive rational to a finite normal binary32 word.

    A nonzero subnormal, zero, or overflow is refused.  The returned class is
    the exact significand rounding relation and is useful for the certificate's
    exhaustive tie accounting.
    """

    if numerator <= 0 or denominator <= 0:
        raise MathRefusal("fraction-not-positive")
    exponent = floor_log2_fraction(numerator, denominator)
    if exponent > 127:
        raise MathRefusal("round-overflow")
    if exponent < -126:
        # The only accepted value in this branch is the least normal, reached
        # by an exact midpoint/upward rounding.  It is still classified using
        # the same RN-even rule in units of 2**-149.
        scaled_numerator = numerator << 149
        quotient, remainder = divmod(scaled_numerator, denominator)
        rounded, relation = round_nearest_even(quotient, remainder, denominator)
        if rounded == 0:
            raise MathRefusal("round-underflow-to-zero")
        if rounded < SIGNIFICAND_MIN:
            raise MathRefusal("round-nonzero-subnormal")
        if rounded == SIGNIFICAND_MIN:
            return make_word(1, SIGNIFICAND_MIN), relation
        raise MathRefusal("round-subnormal-range-refused")

    scale = 23 - exponent
    if scale >= 0:
        scaled_numerator = numerator << scale
        scaled_denominator = denominator
    else:
        scaled_numerator = numerator
        scaled_denominator = denominator << -scale
    quotient, remainder = divmod(scaled_numerator, scaled_denominator)
    rounded, relation = round_nearest_even(quotient, remainder, scaled_denominator)
    if rounded >= 1 << 24:
        rounded >>= 1
        exponent += 1
    if exponent > 127:
        raise MathRefusal("round-overflow")
    if exponent < -126 or rounded < SIGNIFICAND_MIN:
        raise MathRefusal("round-nonzero-subnormal")
    return make_word(exponent + 127, rounded), relation


def reciprocal_fraction(value: PositiveNormal) -> tuple[int, int]:
    """Return numerator/denominator for 1/(2*root), reduced only by powers."""

    # root = M * 2**(field-150), so both 0.5/root and 1/(2*root)
    # equal 2**(149-field) / M.
    power = 149 - value.exponent_field
    if power >= 0:
        return 1 << power, value.significand
    return 1, value.significand << -power


def reciprocal_round(value: PositiveNormal) -> tuple[int, str]:
    numerator, denominator = reciprocal_fraction(value)
    return round_positive_fraction(numerator, denominator)


def multiply_finite_normal(left_bits: int, right_bits: int) -> int:
    """Round a finite-normal binary32 product with integer arithmetic.

    This helper is only used to machine-check the final equal-input/equal-
    reciprocal implication.  It deliberately refuses zero, subnormal,
    nonfinite, underflow, and overflow rather than modelling an alternate
    hardware mode.
    """

    _uint32(left_bits)
    _uint32(right_bits)
    left_exp = (left_bits & EXPONENT_MASK) >> 23
    right_exp = (right_bits & EXPONENT_MASK) >> 23
    if left_exp == 0 or right_exp == 0:
        raise MathRefusal("numerator-zero-or-subnormal")
    if left_exp == 0xFF or right_exp == 0xFF:
        raise MathRefusal("numerator-nonfinite")
    left_significand = SIGNIFICAND_MIN | (left_bits & FRACTION_MASK)
    right_significand = SIGNIFICAND_MIN | (right_bits & FRACTION_MASK)
    power = left_exp - 150 + right_exp - 150
    if power >= 0:
        numerator, denominator = left_significand * right_significand << power, 1
    else:
        numerator, denominator = left_significand * right_significand, 1 << -power
    result, _ = round_positive_fraction(numerator, denominator)
    if (left_bits ^ right_bits) & SIGN_MASK:
        result |= SIGN_MASK
    return result


def root_exact_pair(value: PositiveNormal) -> tuple[int, int]:
    """Return (significand, power-of-two exponent) for an exact root."""

    return value.significand, value.power_of_two_exponent


def scale_exact_pair(value: PositiveNormal, power: int) -> tuple[int, int]:
    """Return the exact pair after multiplying by 2**power."""

    return value.significand, value.power_of_two_exponent + power


def rational_equal(
    left_numerator: int,
    left_denominator: int,
    right_numerator: int,
    right_denominator: int,
) -> bool:
    """Compare positive rationals using cross multiplication only."""

    if min(left_numerator, left_denominator, right_numerator, right_denominator) <= 0:
        raise MathRefusal("rational-sign-or-zero-refused")
    return left_numerator * right_denominator == right_numerator * left_denominator
