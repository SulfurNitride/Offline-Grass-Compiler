# Experiment: normalized NIF owner-space convention

Status: synthetic offline experiment only.

Project-owned path elements and local triangles are fed through the bounded
`normalizedOwnerSpace` adapter. The experiment checks noncommuting parent/local
composition, negative scale, final binary32 conversion, exact output AABBs,
post-conversion degeneracy, and deterministic key/digest order. It also forces
finite-double composition overflow and finite-double values outside binary32
range as separate failure classes.

The repeatable executable is
`offline_nif_collision_owner_attachment_tests`; the test source is
`offline/tests/NifCollisionOwnerAttachmentTests.cpp:1-308`. The catalog path
retention and limit checks are in
`offline/tests/NifCollisionAssetCatalogTests.cpp:279-350,467-500`, and
catalog/inventory integration is in
`offline/tests/CollisionAuthoringInventoryTests.cpp:650-798`.

**Confirmed:** these synthetic inputs produce deterministic project-normalized
owner-space outputs and fail closed at the documented limits.

**Unknown:** no native Skyrim process, runtime collision world, Havok/MOPP
execution, body association, CELL attachment, world transform, or query was
observed. The experiment must not be read as native equivalence.
