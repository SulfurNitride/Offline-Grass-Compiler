# ADR-0091: Deterministic offline LAND plugin fixture

Date: 2026-08-28

Status: Accepted for project/offline parser evidence; native execution not
authorized

## Decision

Materialize the accepted F-263 semantic manifest with the versioned
`ogc-land-texture-selection-plugin-fixture-v1` source generator in
`tools/generate_land_texture_selection_fixture.py`. The generator consumes
the held manifest and refuses a semantic digest mismatch. It emits one
uncompressed, bounded synthetic TES4 plugin containing K0/K1/K2 LTEX records,
one WRLD, 13 case CELL groups, two neighboring support CELL groups for the
adjacent boundary, 14 LAND records, and one explicit missing-LAND CELL. Null
texture_reference is represented in the parser-only VTEX field by a literal
zero FormID, while no-base is a zero BTXT FormID with present VTEX data. F-263
does not establish that VTEX is the native `GetLandTexture` source; therefore
the null case is not a native null-selection claim. A future manifest revision
must identify the native field mapping before that case can be staged.

The artifact identity is separate from the semantic manifest identity:
artifact ID `ogc-land-texture-selection-plugin-v1`, manifest SHA-256
`c197a707f4b0f53ead2390b871b005b9f9e9216870e286a7305b631d0a2d3180`; artifact
SHA-256
`76e9b1ae63ec038c36a946349e434c2c679491d247ddb0386b32e67727852f97`; exact
size 3,432 bytes. The case-to-record/coordinate mapping is emitted as
bounded metadata and is deterministic by manifest order.

## Rationale and boundaries

Raw subrecord order and parsed effective LAND state are both validated because
the parser retains duplicate declarations in its layer/alpha vectors. Output
creation requires an explicit absolute destination, an existing owner-only
parent, exclusive creation, and final-symlink refusal; failure cleans up only
the file created by that invocation. No overwrite mode is provided.

The C++ integration test uses the existing scanner and record decoders as the
parser oracle. This establishes **Confirmed project/offline** structure only.
It does not claim that Skyrim accepts the plugin, that `TES::GetLandTexture`
returns any particular label, or that duplicate CELL coordinates have native
semantics. A runtime emitter, private label mapping, native launch, sampler,
and publication remain outside this decision.
