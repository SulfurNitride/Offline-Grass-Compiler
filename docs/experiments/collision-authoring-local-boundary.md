# Collision authoring/local boundary experiment

Status: project-authored boundary portion executed; native behavior remains
**Unknown**.

The offline experiment uses project-authored NIF and plugin fixtures to verify
that local CMSD geometry and reference membership remain separate. The focused
test `offline/tests/CollisionAuthoringInventoryTests.cpp:404-840` varies owner
count, owner-chain status, CMSD transform/reference/malformed/index fields,
physical cell groups, and local/global blockers. It also exercises two-ready-
asset aggregate triangle/input/retained-byte caps. The observed result is
deterministic catalog-order asset evaluation and physical-cell/direct-reference
order in the output inventory, with no transforms or omitted-reference
inference.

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
