# ADR-0099: Versioned LAND texture-set provenance boundary

## Status

Accepted for offline diagnostic construction; one reviewed native result is
retained, while nested provenance and engine semantics remain unresolved.

## Context

The retained v0.3.73 v4 run refused an anonymous scalar mismatch. Pinned xEdit,
Mutagen, and CommonLib evidence supports a narrower asset-free experiment:
TXST requires ObjectBounds but its texture path fields are nullable/optional,
LTEX exposes optional TNAM, and runtime TESLandTexture exposes `textureSet`.
The reviewed v0.3.74 v5 run later returned a non-null anonymous texture with a
non-controlled textureSet pointer and refused before publishing observations.

## Decision

Create a distinct v5 fixture and v0.3.74 probe. Add only three project-owned
TXST records with twelve zero ObjectBounds bytes and no TX00-TX07 asset paths,
plus one TNAM reference from each K LTEX. Keep every WRLD/CELL/LAND and
land-payload byte from v4 unchanged. The probe validates each LTEX TNAM
pointer against the admitted TXST before sampling. A null `GetLandTexture`
result remains `no-texture`; a non-null object with a null textureSet, a
non-unique match, or no fixture match receives a fixed refusal. Pointer/local-
ID-equal K records are `direct-form`; anonymous zero-ID/source-less results may
be labelled `anonymous-texture-set` only after an exact unique internal
texture-set pointer match. No raw pointer, FormID, source, path, or expected
engine selection is serialized.

The v5 normalizer, runner, and artifact pins are separate from v4 and preserve
the hermetic Steam-client, Gamescope, FD, fresh-root, shared global lock, and
no-retry boundaries. v3/v4 artifacts and contracts remain historical.

The offline parser constructs an exact map for the three controlled TXST
FormIDs and decodes every TNAM as a complete little-endian FormID. The shared
v4→v5 differential validator permits only the TXST/TNAM additions, necessary
size/count fields, and declared identity labels; complete WRLD/CELL/LAND
headers and payloads remain frozen. The native producer reports fixed null and
ambiguous texture-set failures so these branches cannot be conflated with a
unique pointer match.

## Evidence basis

- **Confirmed:** xEdit `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`.
- **Confirmed:** Mutagen `8c353751dfe442d5bfa943f142543a2416b624e8`,
  `TextureSet.xml:3-16`, `LandscapeTexture.xml:3-19`.
- **Confirmed:** CommonLib `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/T/TESLandTexture.h:16-50`, `include/RE/B/BGSTextureSet.h:13-56`.
- **Inference:** the minimal asset-free TXST serialization is a safe offline
  candidate, pending engine acceptance.
- **Unknown:** whether Skyrim accepts, preserves, clones, or selects from the
  synthetic texture sets.

## Consequences

The v5 namespace and artifact cannot cross-pair with v4. The retained run
rejects direct controlled TXST pointer identity for these fixtures/runs. A
future nested-provenance classification would establish only bounded record
reference evidence; it is not an engine-selection observation and must not
enter production compilation. Independent review is required before any v6
implementation or fresh run; the implementation is now governed by
[ADR-0100](0100-land-texture-selection-v6-nested-provenance.md).
