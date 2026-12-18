# SetRotation numeric safe-domain certificate

## 2026-08-26 - Numeric contract v2

**Confirmed by the authenticated v2 certificate and C++/Python tests:** the
finite binary32 normal-or-signed-zero component domain is exactly
`abs(component) <= 2`; the next representable value outside either signed
boundary is refused. The complete straight-line graph derives the conservative
bound sequence `2, 4, 8, 9, 17`, so the output/intermediate magnitude envelope
is `17` below ceiling `32`. Nonzero input, intermediate, and output subnormals
remain refused, as do nonfinite and overflow cases.

The v2 certificate digest is
`f406691ab8035ff047512258832040b274ed215e994ea9fb9636adf86605374e`, and the
numeric specification digest is
`77f56e1a08414739696b434c08e152294ab6362d5d25e2c94970a31f16428ddd`.
The prior v1 envelope-5/ceiling-8 and `abs<=1` claims are historical and are
not the current bridge contract.

**Unknown/refused:** this is a numeric/source-to-owned-bridge contract only.
Native quaternion provenance beyond the authenticated words, object/engine
ownership, complete SetRotation behavior, collision/provider/compile-plan/
CLI/CGID semantics, and production equivalence remain outside the experiment.

## Question

Can the clean-room SetRotation quaternion-to-three-column-matrix graph be
evaluated for a reusable finite binary32 numeric domain without claiming native
ownership or production collision semantics?

## Offline method

`tools/set_rotation_numeric_domain.py` reads the tracked
`tools/set_rotation_numeric_domain_spec.json` and
`tools/set_rotation_static_ir_spec.json` through owner-only,
`O_NOFOLLOW|O_CLOEXEC` held descriptors and exact SHA-256 pins. It verifies the
full 40-entry normalized helper sequence, all relevant shuffle/scalar/packed
operations, the three output stores, and the named positive-zero/one/sign-mask
constant roles from the authenticated admission source.

The superseded v1 contract used four binary32 input words with
`abs(component) <= 1`; its historical operation bounds derived `1 -> 2 -> 3
-> 5` with envelope ceiling `2^3`. The current v2 section above supersedes
that bound. Every arithmetic step remains a
separately rounded nearest-even binary32 operation. FMA and reassociation are
forbidden.

The operational rule is deliberately stronger than the component box: input,
intermediate, and output words must be finite normal values or signed zero.
Nonzero subnormals, nonfinite words, overflow, and any nonzero-subnormal
intermediate refuse. Signed zero is retained explicitly.

## Result

**Confirmed:** the certificate status is `numeric-domain-proven`; the
disconnected diagnostic seam evaluates arbitrary inputs in the declared
operational domain and returns only bounded output words/digests. A separate
Fraction-based midpoint oracle agrees on public boundary and deterministic
inputs and stable refusal categories. Its exact boundary tests cover values
immediately below, exactly at, and immediately above the largest-subnormal to
least-normal midpoint for both signs; evaluator output words also compare
bit-for-bit for signed-zero input combinations. No practical four-word graph
witness was established that lands an intermediate exactly at this subnormal
boundary. The direct exact-rational arithmetic-unit test is therefore the
decisive independent boundary check; no graph witness is claimed or invented.

**Unknown/refused:** this does not prove external `hkpMotion` ownership,
pointer identity beyond the observed corpus, complete SetRotation side effects,
collision/provider/compile-plan/CLI/CGID behavior, or production equivalence.
The existing schema-22 evaluator remains exact-corpus-only, and the new module
is not reachable from production code. No runtime or capture operation was
performed.

## Smallest next milestone

Keep the numeric seam diagnostic-only while separately reviewing whether any
native ownership/general-engine proof is warranted. Do not wire this evaluator
into collision, provider, compile-plan, CLI, or CGID paths without a new
authenticated architecture decision.
