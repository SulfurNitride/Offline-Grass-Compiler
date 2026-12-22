# Collision authoring/local-geometry inventory

## Boundary

The project-authored `CollisionAuthoringInventory` is a bounded join between
the `PhysicalReferenceIndex` and `NifCollisionAssetCatalog`. It is an
authoring diagnostic, not a native scene reconstruction.

**Confirmed:** each distinct catalog asset is evaluated once in catalog order.
Local readiness requires catalog status `decoded`, exactly one collision owner,
a serialized-ready owner chain, and successful
`DecodeNifCompressedMeshLocalGeometry` output. The implementation passes the
remaining aggregate triangle, input-work, and retained-byte budgets before
each decoder call and accounts measured input before inspecting the result
(`offline/src/CollisionAuthoringInventory.cpp:664-740`). The decoder identity is
the asset ordinal plus one and has no runtime meaning
(`offline/src/CollisionAuthoringInventory.cpp:736-740`).

**Confirmed:** membership is independent of local geometry. NPC/ACHR rows are
unsupported actor collision input; groups 8 and 10 remain attachment-unknown;
group 9 is a direct CELL candidate only with an empty effective blocker set;
other groups are unsupported group provenance. Raw bucket blockers and the
effective bucket-plus-global blocker set are retained for auditability.

**Confirmed:** local CMSD geometry is demand-filtered by a bounded prepass over
those same immutable rows. Only a bound `directCellCandidate` marks an asset
demanded. The asset retains that raw bit even when catalog/owner structure
prevents decoding; each reference independently reports demand only when its
own membership is `directCellCandidate` and binding exists. NPC, blocked,
persistent, visible-distant, unsupported-group, and missing-binding rows do not
create raw demand. A shared asset is decoded once when any eligible row demands
it. An otherwise valid sole-owner serialized-ready asset with no demand is
explicitly `notDemanded` and contributes no CMSD input, triangle, or retained
local-geometry capacity. Schema-5 counters distinguish raw demanded ordinals
from decode attempts and decode-skipped-not-demanded viable assets. Structural
catalog/owner statuses are preserved, and a direct candidate seeing
`notDemanded` fails transactionally
(`offline/src/CollisionAuthoringInventory.cpp:734-790,1000-1180`).

**Confirmed project checkpoint (2026-08-23):** transform-table records now
count in measured CMSD input work, and ADR-0028 permits valid indices through
the explicitly normalized XYZW convention. The controlled two-master stock
census attempts 205 demanded assets and reports all 205 normalized-local ready,
41,162 triangles, 307,583 input elements, and 679,092 input bytes; 5,085 viable
undemanded assets remain skipped. These triangles retain semantic blockers and
do not become a native scene. At that checkpoint the placement summary failed
its retained/string policy. ADR-0029 subsequently completes all 712,929 rows
twice without raising limits or omitting rows, exposing 634 normalized-ready
references / 143,971 transformed triangles. Per-cell scene integration remains
separate.

**Confirmed project checkpoint (ADR-0030):** default demand remains the strict
`directCellCandidate` policy above. The separately explicit
`demandNormalizedDirectSlices` mode also demands a temporary object's geometry
when the only effective CELL blocker is `largeReferenceMergeUnknown`. It does
not clear that blocker, promote `blockedCell` membership, or claim runtime
selection. The controlled direct-slice census demands 3,257 asset ordinals,
decodes 1,918 viable assets once, and retains 635,090 local triangles for
cell-by-cell placement. See
[the direct-CELL slice note](nif-collision-direct-cell-scene.md).

**Confirmed:** binding validation rejects out-of-range asset indices, duplicate
base bindings, and catalog/index count inconsistencies before output is
published. Caller-narrowable caps bound assets, cells, references, CMSD input
work, triangles, and retained output bytes. A failed build returns no partial
inventory (`offline/src/CollisionAuthoringInventory.cpp:469-548` and
`offline/src/CollisionAuthoringInventory.cpp:948-977`).

**Confirmed:** direct primitive serialized coverage is carried as a parallel
dimension. Owners retain only primitive status, chain presence, semantic
blockers, typed leaf kind, and bounded error text; assets aggregate status and
blockers, and references receive the bound asset status. Primitive shape arrays
remain owned by the immutable catalog and are not duplicated. The source
catalog's primitive owner/ready/kind/unsupported counters are recomputed before
output; unknown statuses, chain/status mismatch, missing serialized-ready
chains, kind mismatch, and counter disagreement fail transactionally. Focused
fixtures cover all four kinds and explicit unavailable/zero/multiple/
missing-binding/MOPP-only statuses (`offline/src/CollisionAuthoringInventory.cpp:564-700`,
`offline/tests/CollisionAuthoringInventoryTests.cpp:430-650`).

The owner also preserves the raw primitive decoder status separately. The
intentional `unsupportedConstraints` result retains a typed chain and maps to
aggregate `ownerNotReady`; typed shape/kind counters include it, while ready
totals do not. Every other primitive decoder failure is chainless, and
CMSD-only statuses are rejected by the shared primitive result compatibility
helper (`offline/include/ogc/NifCollisionChain.h:330-348`,
`offline/src/NifCollisionChain.cpp:865-907`).

**Confirmed:** successful retained-byte reports use actual vector capacities
(`capacity() * sizeof(element)`) and string capacities after construction;
inline string storage is conservatively counted twice and allocator metadata is
outside the estimate (`offline/src/CollisionAuthoringInventory.cpp:261-329` and
`offline/include/ogc/CollisionAuthoringInventory.h:178-192`). The local CMSD
decoder applies the same capacity check after `reserve`
(`offline/src/NifCompressedMeshGeometry.cpp:658-669`).

**Confirmed:** JSON diagnostic strings preserve valid UTF-8 and encode every
invalid byte as deterministic `\u00XX`, while controls, quotes, and backslashes
use JSON escapes (`offline/src/Json.cpp:9-88`; exact tests:
`offline/tests/JsonTests.cpp:17-47`). Both opt-in private manifests validate
lexical/canonical/equivalent aliases and use sibling temporary files with
flush/close checks and atomic replacement (`offline/src/PrivateOutput.cpp:18-380`;
synthetic output tests: `offline/tests/PrivateOutputTests.cpp:39-160`).

**Confirmed:** private output requires a caller-controlled target directory
that untrusted concurrent actors cannot write or namespace-mutate. POSIX uses
exclusive no-follow creation with mode 0600; Windows `CREATE_NEW` uses the
process default/inherited DACL, not an explicit restrictive-permission mode.
Under that directory-trust precondition, same-directory rename is atomic and
pre-existing candidate collisions/symlinks are not opened. The path-based
implementation does not claim protection against post-create namespace
replacement or crash-time directory-entry durability, and the CLI performs no
unverifiable trust heuristic (`offline/include/ogc/PrivateOutput.h:18-31`,
`offline/src/PrivateOutput.cpp:324-380`).

## Non-claims

The inventory does not interpret XESP or initially-disabled flags as runtime
state, infer omitted non-direct references, apply a native world transform or
unit conversion, execute MOPP/Havok, or claim scene/query readiness. Its
project-normalized CMSD chunk transform is not a native conversion. A
local-ready CMSD triangle set is not passed to
`NormalizedCollisionSceneProvider`.

The behavior is established by project-authored synthetic tests
(`offline/tests/CollisionAuthoringInventoryTests.cpp:479-1121`) and existing
boundaries in [the physical-reference index](physical-reference-index.md),
[the collision asset catalog](sse-nif-collision-asset-catalog.md), and [the
CMSD local decoder](nif-compressed-mesh-local-geometry.md). Native attachment,
transform, and query semantics remain **Unknown**.

The public catalog API intentionally exposes immutable vectors and counters;
the focused executable uses a test-only private view to construct forged
primitive counters/status/chain cases and verifies transactional
`invalidInput`. No production mutation API or borrowed primitive payload is
introduced; malformed external input remains an explicit fail-closed boundary.
