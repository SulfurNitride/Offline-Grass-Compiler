# ADR-0069: Diagnostic-only SetRotation numeric safe domain

## Status

Accepted for offline diagnostic tooling only.

## Decision

Maintain a separate `tools/set_rotation_numeric_domain.py` seam rather than
broaden the schema-22 exact-corpus evaluator or any production path. The seam
authenticates the normalized helper specification and a small tracked numeric
artifact, derives a conservative magnitude envelope, and performs exact
binary32 graph evaluation only when every input and arithmetic result is
finite normal or zero.

The declared input component bound is `abs(component) <= 1`, with signed zero
allowed and nonzero subnormal/nonfinite words refused. Each arithmetic
instruction rounds nearest-even to binary32; FMA/reassociation and host
float64 exactness assumptions are forbidden. The graph bound is `5`, below a
conservative `2^3` ceiling.

## Evidence and boundary

**Confirmed:** the 40-instruction order, operation offsets, stores, named
constant roles, and source pins are machine-checked by held no-follow reads;
independent Fraction midpoint tests cover the arithmetic boundary.

**Unknown/refused:** the decision says nothing about external `hkpMotion`,
native pointer ownership, complete SetRotation/engine side effects, collision
providers, compile plans, CLI/CGID generation, or production behavior. The
existing evaluator remains exact-corpus-only and the new seam is not imported
by production code. No runtime or capture operation is authorized by this ADR.
