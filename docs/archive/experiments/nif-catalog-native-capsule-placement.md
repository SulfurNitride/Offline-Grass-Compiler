# Catalog-derived native-capsule placement diagnostic

Date: 2026-08-26

This experiment is an offline parser-to-diagnostic join. Synthetic canonical
NIF bytes are passed through `BuildNifCollisionAssetCatalog`; the retained
catalog entries are then evaluated by
`BuildNifNativeCapsulePlacementDiagnostic` in catalog order.

The project-owned contract is
`nif-catalog-to-native-capsule-placement-diagnostic-v2`; schema 8 uses the
explicit bounded-candidate field namespace and retains semantic-blocker
aggregates.

**Confirmed implementation/test result:** identity, positive-Z quarter-turn,
and the public trace-positive owner matrix reach the existing owned capsule
placement candidate when the direct primitive chain and exact capsule fields
are valid. A box, unequal endpoint radii, nonidentity ancestor, and unsupported
final owner matrix refuse with no derived output. No matrix composition occurs.

The full collision-selection diagnostic exposes only bounded aggregate counts
under schema 8, including retained primitive semantic-blocker counts and a
combined blocker mask. These are diagnostic candidate fields, not native
readiness. `--catalog-only` remains schema 3 and does not evaluate the new
adapter. No runtime, private capture, proprietary binary, provider, compile
plan, CGID, or GUI behavior is involved.

**Confirmed test coverage:** the catalog test exercises all 288 one-bit
mutations of the trace-positive matrix, explicit negative-zero, transpose,
arbitrary finite, and nonfinite rotations, zero/multiple-owner and
chain/status gates, ancestor/path limits, capsule radius variants, and
translation fourth-lane variants. The executable CTest integration runs the
full selector twice against a parser-backed fixture and checks deterministic
aggregate-only schema 8 output, while the unchanged catalog-only invocation
remains schema 3 without candidate fields.

The serialized rigid quaternion is checked only as decoded finite framing by
upstream contracts and is not used as the rotation source. Motion translation
uses serialized rigid XYZ; the fourth lane is required to be positive zero by
this conservative diagnostic gate because the project evidence treats that
lane as padding rather than a semantic coordinate.

Remaining **Unknown/refused** items are generalized conversion, nested
composition, arbitrary owner/capsule inputs, native ownership and scene
membership, collision query semantics, and production equivalence.
