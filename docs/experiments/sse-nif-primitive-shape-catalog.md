# Experiment: direct primitive leaf framing

**Date:** 2026-08-21
**Status:** Confirmed for project-authored canonical SSE fixtures; native
conversion/query semantics remain Unknown.

## Question

Can common direct rigid-body primitive leaves be retained exactly without
silently treating them as MOPP/CMSD geometry?

## Method

The fixture builder writes a canonical SSE 20.2.0.7/user-12/stream-100 NIF with
non-adjacent owner, collision-object, rigid-body, and shape block indices. It
varies `bhkRigidBody`/`bhkRigidBodyT` and each direct leaf. The test then
truncates every prefix of each of the four primitive payloads, appends trailing
bytes to each, injects a representative non-finite semantic float into each,
exceeds independent vector/caller caps, and swaps null, wrapper, and wrong-type
references. A separate catalog fixture dynamically joins box, sphere, capsule,
and convex-vertices variants while retaining MOPP counters and storage
accounting.

## Result

**Confirmed:** material/radius prefixes, opaque words, Vector3/Vector4 bits,
property words, vector order, block indices, nullable target pointers, and
typed leaf alternatives survive exact parsing. Exhaustive truncation, trailing
bytes, representative non-finite values, invalid counts, resource limits, null
references, cycles, wrong types, and known Havok wrappers fail closed without
publishing a partial primitive chain. The catalog retains a primitive result
beside the existing MOPP result; a primitive-only owner does not set
`serializedReadyOwners` or feed CMSD triangles. Catalog-only CLI parsing rejects
all private-output options before plugin/private-path work and creates no
private destination.

**Unknown:** native Havok units, filter/material conversion, world/body
composition, scene membership/order, overlap/ray semantics, and native numeric
equivalence. These are intentionally not inferred from serialized layout.

## Authoring propagation checkpoint

**Confirmed:** The immutable collision-authoring inventory now carries this
catalog result as a separate serialized-catalog dimension. Synthetic
box/sphere/capsule/convex-vertices assets propagate typed status, blocker bits,
and kind from owner to asset to four bound references; MOPP-only, unavailable,
zero-owner, multiple-owner, and missing-binding rows remain explicit. The
source catalog's primitive owner/ready/kind/unsupported counters are
recomputed before output, and malformed status/chain/counter cases fail
transactionally. Public selection diagnostics now use schema 6 with the named
normalized CMSD transform convention and
`primitive_serialized_*` aggregate fields; `--catalog-only` remains schema 3.
No primitive payload arrays are copied and no conversion/query/generation
readiness is implied.

The constrained variant is also covered: a non-empty rigid-body constraint
vector produces raw `unsupportedConstraints` with the typed chain retained,
while authoring status is `ownerNotReady`, ready counters remain zero, and
typed kind counters remain one. The production private-reference serializer
emits both `primitive_chain_status` and `primitive_serialized_status`. The
separate authoring CMSD materialization policy reports raw asset demand
explicitly, while each reference reports its own eligible-bound demand. A
valid asset can be `notDemanded` for local geometry when no eligible direct
CELL reference requires CMSD work; schema-6 decode-attempted and
decode-skipped-not-demanded counters cover only otherwise-decodable sole-owner
assets. This does not alter primitive serialized-catalog status or imply native
collision use.
