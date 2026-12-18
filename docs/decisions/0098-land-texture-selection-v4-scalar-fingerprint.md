# ADR-0098: Versioned LAND scalar-fingerprint boundary

## Status

Accepted for the offline diagnostic milestone; native validation pending
independent review.

## Context

The retained v0.3.72 v3-provenance run passed fixture admission and `PointReady`
but encountered a non-null zero-FormID/no-source texture pointer that was not
pointer-equal to K0/K1/K2. The run refused without publishing an observation.
The project has pinned format and runtime-layout evidence for LTEX SNAM, but no
evidence that scalar values determine Skyrim's texture selection.

## Decision

Create a distinct v4 fixture and v0.3.73 probe. Add only one schema-supported
SNAM scalar to each K LTEX with deterministic values K0/K1/K2 = `17/34/51`;
update the LTEX group-size and three LTEX record-size fields required by those
insertions, and change only the version-label bytes.
Keep the v3 fixture and all historical artifact pins immutable. The probe may
classify a returned object as `anonymous-fingerprint` only when it has zero
FormID, no/empty source files, and exactly one scalar match to an admitted K
record. Pointer-equal, local-ID-equal records remain `direct-form`; nulls remain
`no-texture`; all ambiguous, missing, nonzero, or owned cases refuse.

The normalizer uses a closed schema-4 contract, exact observation identity and
coverage, and fixed privacy-safe refusal codes. It does not accept v2/v3
events, raw pointers/FormIDs/source names/paths, or unknown fields. The isolated
runner preserves the hermetic Steam-client, Gamescope, FD, shared lock, and
fresh-root boundaries and points only to the v4 artifact.

## Evidence basis

- **Confirmed:** xEdit commit
  `93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
  `Core/wbDefinitionsTES5.pas:8000-8015`.
- **Confirmed:** Mutagen commit
  `8c353751dfe442d5bfa943f142543a2416b624e8`,
  `LandscapeTexture.xml:3-19`.
- **Confirmed:** CommonLibSSE-NG commit
  `274b463677936660797b6ada518258fe5e235f3a`,
  `include/RE/T/TESLandTexture.h:40-50`.
- **Hypothesis:** scalar equality may identify a runtime clone's bounded
  provenance.
- **Unknown:** whether SNAM survives runtime loading or correlates with the
  engine's selected texture. No live run is claimed.

## Consequences

The v4 artifact and event namespace cannot be confused with frozen v3. A future
anonymous match would be useful diagnostic evidence but is not a FormID/pointer
identity and cannot enter production compilation. Independent review is needed
before exactly one v4 `run-01`; no retry or additional roles are implied.
