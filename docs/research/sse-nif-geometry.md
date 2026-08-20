# Skyrim SE grass NIF geometry metadata

## Scope

The standalone core needs two mesh values before logical grass instances can be
split into native-sized CGID groups: the triangle and vertex counts of the exact
geometry Skyrim selects from a GRAS model. `DecodeSseGrassNifGeometry` is a
clean-room, metadata-only decoder for that boundary. It does not decode vertex
positions, indices, materials, collision, animation, or arbitrary NIF versions.

## Confirmed serialized boundary

Pinned Nifly commit `965a1da1be7bff145b7b3435def5c04d6e8c8cce`
defines Skyrim Special Edition as NIF `20.2.0.7`, user version `12`, stream
version `100`. Its header reader establishes the version, string, block-type,
block-size, shared-string, and group table order. Modern NIF block sizes make
unrelated shader, property, and extra-data blocks safely skippable without
interpreting them.

The parser deliberately selects only block-zero `NiNode` or `BSFadeNode`
`childRefs[0]`. `BSFadeNode` adds no serialized fields in the pinned SSE layout,
so both accepted root types use the same bounded `NiObjectNET`, `NiAVObject`,
and `NiNode` body. It does not use Nifly's editor-oriented fallback that
searches for another root node. The variable root-child offset is derived from
the serialized extra-data reference count and the complete root block must
match that fixed layout.

The accepted inline family is:

- `BSTriShape`;
- `BSSubIndexTriShape`;
- `BSMeshLODTriShape`;
- `BSDynamicTriShape`.

Legacy `BSLODTriShape` and `BSSegmentedTriShape` use the older
`NiTriBasedGeom`/`NiTriShape` hierarchy and are rejected. With `E` target
extra-data references, the SSE inline triangle and vertex halfwords occur at
block offsets `108 + 4E` and `110 + 4E` respectively.

## Validation policy

The decoder fails closed with explicit statuses. It requires the canonical SSE
header and little-endian version tuple, checked table arithmetic, valid type and
reference indices, block sizes ending at the canonical `(root count 1, root
index 0)` footer, exact root and target block consumption, and nonzero geometry
counts. The base data size must equal encoded vertex stride times vertex count
plus six bytes per triangle. SSE particle data and each supported subtype suffix
must also be internally consistent.

These are conservative parser policies. In particular, exact footer validation,
duplicate block-type rejection, and rejecting empty geometry are not claims that
Skyrim rejects every such file in the same way. They prevent ambiguous or
unusable data from silently entering cache assembly.

The output contains only the exact root type, selected block index and type,
triangle count, and vertex count. Unknown non-selected blocks are skipped by
their declared sizes. No Nifly code is linked or copied.

## Synthetic validation

`offline_nif_geometry_tests` constructs all bytes in memory. Its positive cases
cover both accepted root types, all four supported geometry types, variable
root and target extra-data arrays, a
nonadjacent selected child with an unknown intervening block, multiple root
children, the already-recorded `54/47` scalar pair, and the full `uint16_t`
triangle range. Negative cases cover the version tuple, endian, footer, trailing
data, exact root type, missing/null/self/out-of-range child zero, unsupported
child zero even when a supported shape exists elsewhere, inconsistent shape
data, zero geometry, and every strict prefix truncation.

No stock, modlist, Fluorine, Steam-prefix, or proprietary asset bytes are used
by these tests.

## Private stock coverage

A bounded read-only integration harness used the strict BSA provider, LZ4-frame
decode, and this parser without extracting files. Across winning Skyrim.esm and
Update.esm records it found 27 GRAS records with 25 distinct normalized model
paths. All 25 assets resolved from `Skyrim - Meshes1.bsa`; all 25 decoded with a
`BSFadeNode` root, selected direct child `BSTriShape`, and nonzero geometry
counts. There were no normalization, lookup, archive, or NIF failures.

RockGrass decoded to 2,501 bytes with the previously recorded SHA-256
`7a3c9f28107847aac4491299d6b28771944d5b8062bbeac9d907eab0c0a2af6c` and
returned 54 triangles and 47 vertices. Temporary harness files and decoded
bytes were removed after the check. This closes stock Skyrim-plus-Update
coverage; arbitrary modlists can still contain unsupported roots or legacy
geometry and must receive explicit diagnostics.

## Catalog seam

`ResolveGrassGeometryCatalog` accepts winning GRAS FormKeys/model paths and
caller-supplied asset sources already ordered from highest to lowest priority.
It normalizes each virtual path, preserves request order, resolves the bytes,
runs the strict parser, and returns assembler metadata plus exact asset/root/
child provenance. Duplicate or null FormKeys, unsafe paths, missing/read-failed
assets, and unsupported NIFs are distinct failures. Asset discovery and native
mod-manager priority remain outside the parser and catalog.
