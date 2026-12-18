# Experiment: schema-24 m00 binary32 equivalence certificate

Date: 2026-08-26

## Purpose

Close the F-250/F-251 two-sequence ambiguity where the two reviewed m00
expressions matched the finite public corpus but native operation order was
not observable. This experiment is offline-only and does not use captures,
game/modlist inputs, runtime, providers, collision, CGID, or production code.

## Method

`tools/schema24_m00_equivalence_certificate.py` authenticates a versioned JSON
specification and a separate clean-room integer/rational dependency using held
owner/no-follow descriptors, bounded reads, hash-before-parse, and race checks.
The model represents a normal binary32 value as an integer significand and a
power-of-two exponent. It checks the exact operation association
`1 + ((m00-m11)-m22)`, then proves the scalar identities by exponent scaling
and the reciprocal identity by integer cross multiplication. It does not
invoke either existing sequence implementation.

## Results

**Confirmed:** the common admitted root domain contains 2,097,152,001 words:
all 8,388,608 significands for exponent fields 2..251, and only the minimum
significand for field 252. Every admitted root has normal `2*root`, normal
`root/2`, and a finite-normal reciprocal. The boundary suite covers 1,251
exponent/significand cases.

**Confirmed:** all 8,388,608 significands were exhaustively classified for the
reciprocal RN-even step: exact=1, lower=4,194,554, upper=4,194,053,
tie-even=0, tie-odd=0. The two reciprocal paths consequently have identical
exact rational inputs and identical rounded bits. Equal reciprocal bits and
equal numerator inputs imply identical final `mul32` lane bits whenever the
shared finite-normal output gate admits the result. The canonical result
digest is
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.

## Evidence boundary

The result is **Confirmed** project arithmetic/output equivalence only over
the explicit domain and rounding assumptions. Native internal order remains
**Unknown**, but is output-irrelevant there. This experiment does not claim
arbitrary rounding modes, FTZ/DAZ variants, subnormals, nonfinites, overflow or
underflow behavior, term/matrix generation, general native conversion,
ownership/composition, runtime, provider/collision/CGID semantics, or
production integration. No private or proprietary artifact was accessed.

## Reproduction

```text
python3 tools/schema24_m00_equivalence_certificate.py
python3 -m unittest -v tests/test_schema24_m00_equivalence_certificate.py
```

The focused test suite is 6/6 passing. Source and specification pins are
listed in [ADR-0082](../decisions/0082-schema24-m00-equivalence-certificate.md)
and [SOURCES](../SOURCES.md).
