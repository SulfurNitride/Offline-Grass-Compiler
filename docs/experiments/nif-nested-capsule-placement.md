# Nested project-normalized capsule placement

Date: 2026-08-26

This is a parser-backed offline experiment for the v3 contract in
[ADR-0085](../decisions/0085-nested-project-normalized-capsule-composition.md).
It uses synthetic NIF bytes and the existing catalog decoder; it does not
read Skyrim/modlist/runtime/private data.

**Confirmed:** the shared binary64 row-major parent*local seam composes these
public signed-permutation paths exactly:

```text
Rz(+90) * Rz(-90) = identity
Rx(+90) * (Rx(-90) * Rz(+90)) = Rz(+90)
```

Both reach the existing exact capsule-placement candidate with unchanged
direct endpoints/radius and serialized rigid translation framing. Reversing
the order produces a different closed-domain rotation and is refused because
the existing owner bridge accepts no such matrix. Identity-only paths refuse
as non-nested. Negative-zero matrix entries, determinant-negative reflection,
nonzero path translation, and non-unit path scale refuse as unsupported path
transform domain. Repeated catalog and CLI runs preserve order and aggregates.

The compatibility repair also confirms that the shared seam's richer
non-finite statuses are adapted back to the exact v2 owner-attachment output:
composition overflow keeps the no-index sentinel and legacy error, while a
non-finite path element keeps its concrete index under the legacy malformed
status. Synthetic decoded catalog metadata exercises every constructible v3
refusal lane and verifies ready/refused and typed-counter partitions. The
strict signed-permutation gate makes `sharedCompositionFailure` defensive and
unreachable for admitted inputs; no unsupported input is forced through it.

**Inference:** exact cancellation and order sensitivity make the composition
auditable within this intentionally closed project domain.

**Unknown/refused:** arbitrary matrices, owner translation/scale semantics,
native body ownership/composition, scene/filter/query behavior, provider,
CGID, and production equivalence.
