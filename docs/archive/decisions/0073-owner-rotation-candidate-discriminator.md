# ADR-0073: Bounded owner-world rotation candidate discriminator

## Status

Confirmed offline diagnostic boundary; generalized conversion refused.

## Decision

Use `tools/admit_owner_rotation_candidates.py` as the sole diagnostic entry
point for the retained legacy owner-world rotation groups. It admits exactly
the seven named role families, exactly three held roots per role, and only the
closed schema/fixture/manifest/matrix/quaternion/native-motion contract. It
requires each role's canonical `-01/-02/-03` suffix set exactly once and all
21 held root identities to be globally distinct before reading any record.
This prevents duplicate-path and cross-role inode alias substitution. It
loads the reviewed binary32 arithmetic source through a no-follow,
owner/mode/size/identity/hash-checked descriptor and evaluates candidate words
in memory. The public result is bounded to role names, counts, candidate names,
and digests.

The candidate family is capped at 34 entries: row-major/transposed layouts,
automatic trace/largest-diagonal branch order and each explicit branch,
per-operation binary32 rounding, three sign policies, optional final
normalization, exact final-only rounding, and exact direct
component-sqrt/copysign. The latter two use rational matrix expressions and
integer midpoint-square binary32 rounding; they do not call host floating
point or an approximation. Final-only exact-rational zero numerators
canonicalize to positive zero. Direct copysign takes each skew sign from the
exact binary32 subtraction of its authenticated matrix-word pair, preserving
negative zero. The family also contains one row-major, trace-positive-only
F-133 reciprocal candidate with barriers for trace, square root, reciprocal,
skew multiplication, and W multiplication; its ignored historical reference
identity is pinned as
`745e21011d90b03eb13bbc201c8a1d239a7c924a5112a6a2df66a826a4a99189` and is
not executed. Every candidate is evaluated under the same
closed q/motion comparison and may be rejected by the corpus.

The retained diagnostic result is refused (`no-exact-candidate`): seven groups,
21 runs, q0/q1 agreement 7/7, and zero candidates matching every quaternion
and native motion lane. The reciprocal candidate matches 5/7 complete roles,
23/24 quaternion lanes, and 54/54 motion lanes among six non-refused roles.
This does not authorize a converter or change
`NativeOwnerRotationBridge`, `NativeCapsulePlacement`, provider, compile-plan,
CLI, CGID, or GUI behavior.

## Evidence labels and consequences

- **Confirmed:** held role authentication, exact-three agreement, finite
  bounded matrix predicate, q0/q1 agreement, closed candidate enumeration, and
  fail-closed zero-exact result.
- **Inference:** repeated role records are useful diagnostic evidence but do
  not establish independent input diversity.
- **Unknown/refused:** serialized rigid quaternion causality, generalized
  matrix conversion, native `hkpMotion` ownership, nested owner/reference/CELL
  composition, engine side effects, collision/provider equivalence, and
  production integration.

## Next decision gate

If a unique exact candidate still cannot be established, obtain a reviewed
controlled rotation discriminator or investigate a bounded role/source
mismatch. Do not widen the family or wire a fallback.
