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
