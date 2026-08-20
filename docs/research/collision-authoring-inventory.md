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

**Confirmed:** binding validation rejects out-of-range asset indices, duplicate
base bindings, and catalog/index count inconsistencies before output is
published. Caller-narrowable caps bound assets, cells, references, CMSD input
work, triangles, and retained output bytes. A failed build returns no partial
inventory (`offline/src/CollisionAuthoringInventory.cpp:469-548` and
`offline/src/CollisionAuthoringInventory.cpp:948-977`).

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
state, infer omitted non-direct references, apply any world transform or unit
conversion, execute MOPP/Havok, or claim scene/query readiness. A local-ready
CMSD triangle set is not passed to `NormalizedCollisionSceneProvider`.

The behavior is established by project-authored synthetic tests
(`offline/tests/CollisionAuthoringInventoryTests.cpp:404-800`) and existing
boundaries in [the physical-reference index](physical-reference-index.md),
[the collision asset catalog](sse-nif-collision-asset-catalog.md), and [the
CMSD local decoder](nif-compressed-mesh-local-geometry.md). Native attachment,
transform, and query semantics remain **Unknown**.

The public catalog API intentionally exposes immutable vectors and counters;
tests therefore cannot safely construct an invalid binding/index or forged
counter without an unsafe test seam. Those fail-closed checks are reviewed in
the cited implementation and exercised indirectly through valid synthetic
catalogs; malformed external input remains an **Unknown** runtime condition.
