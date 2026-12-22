# Collision authoring/local boundary experiment

Status: project-authored boundary portion executed; native behavior remains
**Unknown**.

The offline experiment uses project-authored NIF and plugin fixtures to verify
that local CMSD geometry and reference membership remain separate. The focused
test `offline/tests/CollisionAuthoringInventoryTests.cpp:479-1121` varies owner
count, owner-chain status, CMSD transform/reference/malformed/index fields,
physical cell groups, and local/global blockers. It also exercises two-ready-
asset aggregate triangle/input/retained-byte caps. The observed result is
deterministic catalog-order asset evaluation and physical-cell/direct-reference
order in the output inventory, with no unlabeled native-transform or
omitted-reference inference.

The JSON and private-output safety portions are separately covered by
`offline/tests/JsonTests.cpp:17-47` and
`offline/tests/PrivateOutputTests.cpp:39-160`; these establish serializer and
file-delivery behavior only, not native collision semantics.

The storage correction is covered by the inventory capacity assertions
(`offline/tests/CollisionAuthoringInventoryTests.cpp:507-540`) and the
triangle-then-empty regression (`:706-735`). Exclusive existing-file and
symlink candidate collisions are covered at
`offline/tests/PrivateOutputTests.cpp:93-145`; the deterministic candidate
names are a test seam, while production names remain high-entropy and
exclusive. These tests cover pre-existing collisions and normal replacement
under a caller-trusted target directory; they do not simulate concurrent
namespace mutation. Windows uses its process default/inherited DACL, while
POSIX uses mode 0600. Crash-time directory-entry durability is not tested and
remains **Unknown**.

This experiment does not launch Skyrim and does not use proprietary assets.
Until a separately designed runtime capture establishes native collision
attachment, transforms, MOPP execution, and query behavior, those semantics
must remain unsupported by the inventory.

## Demand-filtered materialization checkpoint

**Confirmed:** The production inventory now performs a physical-reference
prepass before CMSD work. Only bound group-9 rows with no effective blocker
(`directCellCandidate`) demand local geometry. NPC, blocked, persistent,
visible-distant, unsupported-group, and missing-binding rows do not. Valid
sole-owner serialized-ready assets with no eligible demand report
`notDemanded`; they retain structural provenance but consume zero input,
triangle, and local-geometry capacity. Shared assets materialize once when any
eligible row demands them.

The synthetic executable covers each membership class, structurally failed
direct candidates, no-reference assets, shared eligible/ineligible references,
missing binding, deterministic repeats, and a deliberately over-cap CMSD chain
that succeeds when skipped but fails transactionally when demanded. The full
selection diagnostic is schema 6 with the named normalized CMSD transform
convention plus raw-demand, decode-attempted, and
decode-skipped-not-demanded counters; catalog-only remains schema 3. This
policy changes offline work selection only and does not claim native scene
membership, MOPP execution, transforms, queries, or generation.

## Normalized CMSD chunk-transform checkpoint

**Confirmed project result:** ADR-0028 replaces only the blanket
non-sentinel-transform rejection. Synthetic fixtures cover valid identity and
normalized non-unit XYZW quaternion transforms, transform-after-chunk-local
ordering, stable repeat output, invalid indices, zero/non-finite transforms,
and charged input limits. Non-sentinel chunk-reference linkage remains
unsupported.

Two byte-identical controlled stock runs moved all 205 demanded decode attempts
to normalized-local ready and produced 41,162 triangles from 307 charged
transform records. This is an offline diagnostic convention; no native loader,
Havok, MOPP, scene, query, or compiler behavior is inferred. A subsequent
private placement-summary attempt exhausted its existing retained/string policy
and created no output, motivating the compact follow-up below.

## Compact placement-summary checkpoint

**Confirmed project result:** Fixed diagnostic codes and 32-byte digests remove
all per-row summary error/digest allocations while preserving every row and its
exact JSON details. The GNU/Linux row shrinks from 272 to 216 bytes; no cap was
raised. Synthetic tests cover vocabulary uniqueness, JSON reconstruction, zero
dynamic summary bytes, deterministic digest output, and transactional caps.

Two controlled stock runs completed with byte-identical 712,929-line output.
They classify 634 normalized-ready references / 143,971 transformed triangles,
332 owner-unavailable, 50 asset-unavailable, 661,741 physical-blocked, and
50,172 unsupported-membership rows. This proves only the bounded project
diagnostic. Per-cell scene construction, native membership, MOPP execution,
queries, and CGID effects remain unverified.
