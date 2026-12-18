# LAND texture-selection v4 scalar-fingerprint experiment

## Purpose

The reviewed v0.3.72 v3-provenance run reached `PointReady`, then returned a
non-null zero-FormID/no-source texture in the definition array and refused
before publishing observations. This experiment asks one bounded question:
does a future anonymous runtime result carry one of three project-authored
scalar fingerprints? It does not assert a texture-selection answer.

## Evidence and labels

**Confirmed:** xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` at
`Core/wbDefinitionsTES5.pas:8000-8015`, Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` at
`LandscapeTexture.xml:3-19`, and CommonLibSSE-NG commit
`274b463677936660797b6ada518258fe5e235f3a` at
`include/RE/T/TESLandTexture.h:40-50` support LTEX SNAM/
`TextureSpecularExponent` as a bounded scalar surface. The fixture uses only
K0/K1/K2 values `17/34/51`; it adds no TNAM/MNAM/GNAM/asset/path reference.

**Confirmed (retained run):** capture
`captures/private/land-v3-provenance-run-01-20260828T214200Z` reached the v3
admission and point gates and emitted a typed
`unexpected-texture-provenance` refusal with zero observations. Its bounded
outcome/raw/Proton hashes are recorded in `docs/RESEARCH_LOG.md`; private log
bytes are not reproduced.

**Hypothesis:** an anonymous zero-ID/no-source runtime object whose SNAM value
matches exactly one admitted K record can be classified as
`anonymous-fingerprint`. This identifies only scalar provenance, not the
object pointer, FormID, source plugin, or engine selection.

**Unknown:** no v4 runtime run has been performed. Whether Skyrim preserves
SNAM, produces a clone, or chooses any particular texture remains unknown.

## Frozen differential

The v4 generator starts from the frozen v3 case/layout specification. It keeps
the WRLD/CELL/LAND hierarchy, all IDs except versioned identity labels, all
payload bytes, coordinates, 13 cases, 25 points, null references, duplicate
declarations, and missing-LAND case unchanged. It adds exactly one `SNAM`
subrecord to each K LTEX, changes only version labels, and updates only the
LTEX group-size and three LTEX record-size fields required by those insertions.
The v4 fixture is
120999 bytes, SHA-256
`a50ce7405cb0d9783c5f2c48bb9dca5be31678dc89b38e61f08bd5f4843cad81`; its
canonical manifest SHA-256 is
`0d08508d699b0d8357bd6f75368724de8a9cea87c1aa6a6727e2d8860c347179`.
The v3 fixture SHA-256 remains
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`.

The v0.3.73 probe checks the admitted K scalar values before sampling. Direct
form identity requires pointer and local-ID agreement. Anonymous classification
requires zero FormID, no/empty sources, and one unique scalar match; ambiguity,
no match, nonzero identity, or owned sources refuse with fixed privacy-safe
codes. Current normalization accepts only schema-4 v4 identities and exact
labels/relations. No output is promoted to the production sampler or CGID.

## Validation boundary

Offline generator/parser, exact structural differential, negative mutation,
normalizer privacy, runner pairing, and dedicated build checks are required.
No Skyrim, Proton, Wine, Gamescope, or live v4 run is authorized by this
experiment; independent review must authorize exactly one future diagnostic
`run-01`.
