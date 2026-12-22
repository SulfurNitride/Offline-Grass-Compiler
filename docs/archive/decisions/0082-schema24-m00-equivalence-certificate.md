# ADR-0082: Schema-24 m00 binary32 equivalence certificate

Date: 2026-08-26

## Status

Accepted for the explicit common finite-normal root domain only. This
arithmetic result does not select or identify native instruction order and is
not a production integration decision.

## Decision

Maintain a separately versioned, machine-checkable certificate for the two
schema-24 strict-m00 sequences:

```text
A: root=sqrt32(term); scalar=mul32(root,0.5); reciprocal=div32(0.5,root)
B: root=sqrt32(term); scale=mul32(root,2); scalar=div32(scale,4); reciprocal=div32(1,scale)
```

The term association remains exactly `1 + ((m00-m11)-m22)`. The certificate
uses a clean-room integer/rational binary32 model and authenticates its fixed
specification and math dependency through bounded owner/no-follow held reads,
hash-before-parse, and race revalidation. It does not call the frozen search,
candidate evaluators, runtime, provider, collision, CGID, or production code.

## Domain and proof boundary

**Confirmed:** the admitted root is positive finite normal; `2*root` is finite
normal; `root/2` is normal; and the reciprocal result is finite normal. The
root exponent field is 2..251 with all 8,388,608 significands, plus the
minimum significand at field 252, for 2,097,152,001 words. RN-ties-even,
MXCSR rounding control `00`, FTZ=false, and DAZ=false are required. Zero,
subnormal, nonfinite, overflow, underflow, external rounding modes, and
reassociation are refused.

**Confirmed:** powers-of-two multiply/divide are exact exponent scaling with
unchanged significand in this domain. Both reciprocal expressions reduce to
the same exact rational `2**(149-field)/significand`; identical reciprocal
bits and identical numerator inputs therefore produce identical final RN-even
`mul32` lanes, subject to the same finite-normal result gate. All significands
are classified for reciprocal rounding; tie-even and tie-odd counts are zero.

**Inference/Unknown:** this establishes project arithmetic/output equivalence
only within the stated domain. Native internal order is unknown but output-
irrelevant there. It does not establish arbitrary modes, subnormals, general
matrix conversion, term generation, runtime behavior, or provider/collision/
CGID/production equivalence.

## Pinned artifacts

```text
tools/schema24_m00_equivalence_certificate.py
  c8c9854c883ac3f48257bbe88c8be0d17d7fdd5ff94f8a82bf5e196dc71afaa1
tools/schema24_m00_equivalence_math.py
  1247e50b9360ff38f5c5a7293c237f7c457fd76181c9b0aa9c071f87c8d2cf73
tools/schema24_m00_equivalence_certificate_spec.json
  599c1db92c6efa343aef45cd9aba2624f532eb09a6b5c547e71937b6615ec82a
```

The canonical result digest is
`9428fa5868b28a01869a5d4614957a587f45014285933eb3c86e57bf45a312ff`.
