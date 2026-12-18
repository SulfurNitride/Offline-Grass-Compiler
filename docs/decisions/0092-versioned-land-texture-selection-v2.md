# ADR-0092: Versioned v2 LAND texture-selection staging candidate

Date: 2026-08-28

Status: Accepted for offline/static staging-candidate evidence; native
execution not authorized

## Decision

Keep the accepted F-263/v1 manifest, analyzer, generator, artifact bytes, and
hashes immutable. Add the independent v2 contract in
`tools/land_texture_selection_experiment_v2_spec.json` and generator in
`tools/generate_land_texture_selection_fixture_v2.py`. V2 uses explicit
BTXT/ATXT/VTXT declarations: BTXT/ATXT texture references may be K0/K1/K2 or
literal null, quadrants/layers and VTXT positions/opacities are explicit, and
raw declaration order is held in the manifest. It omits VTEX entirely.

V2 assigns 13 unique case CELL coordinates with four-cell guards, translates
exact local query points by integral cell origins, and adds one east-neighbor
CELL/LAND for the 4096-unit boundary. The plugin uses canonical top-level
LTEX/WRLD groups and WRLD type-1/type-4/type-5/CELL/type-6 nesting. Each LAND
has deterministic flat signed VNML `[0,0,127]`/VHGT/VCLR payloads; the signed
normal representation follows project findings F-043/F-044 and is asserted
after decode by the production parser test. Full-alpha and equal-layer tie
cases carry all 289 VTXT positions. Missing LAND is represented by
a CELL without a LAND record.

V2 manifest SHA-256 is
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`.
Generator identity is `ogc-land-texture-selection-plugin-fixture-v2`; artifact
identity is `ogc-land-texture-selection-plugin-v2`. Artifact size is 120,978
bytes and SHA-256 is
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`.

## Evidence and boundary

Existing pinned Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8`, `Landscape.xml:3-52`,
`Worldspace.xml:3-17,93-104`, and xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsCommon.pas:8716-8763`, `wbDefinitionsTES5.pas:1703-1719,4193-4266`,
support serialized shape, arrays, nullable BTXT/ATXT references, and
CELL/WRLD grouping. This evidence does not establish native plugin acceptance
or `TES::GetLandTexture` selection semantics.

Production scanner/decoder and independent raw-hierarchy tests establish
Confirmed project/offline evidence only. V2 is a staging candidate, not
native-valid or stage-ready. Its v2 observation envelope binds translated
points and artifact identity but returns explicit ambiguity pending native
observation. The smallest remaining gate is a separately authorized native
emitter plus private runtime FormID mapping and controlled launch; none is
implemented here.
