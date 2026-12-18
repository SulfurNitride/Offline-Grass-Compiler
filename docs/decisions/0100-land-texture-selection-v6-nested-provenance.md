# ADR-0100: v6 nested LAND texture-set provenance boundary

## Status

Accepted for v6 diagnostic construction and closeout. Exactly one reviewed v6
runtime run is retained; no additional v6 run or retry is authorized by this
decision.

## Context

The retained v0.3.74 v5 run reached fixture admission but refused after the
anonymous returned `TESLandTexture` had a non-null nested texture-set pointer
that was not a controlled TXST pointer. Its nested FormID and source ownership
were not observed. The question is provenance, not a license to infer the
engine's LAND selection algorithm.

## Decision

Create a separate v0.3.75 schema-6 v6 contract, probe, normalizer, and runner.
Reuse the exact frozen v5 fixture and artifact identity, while refusing all
cross-version pairings. The native probe and host tests call one pure compiled
classifier. It maps nested pointer equality, effective FormID relation, and
public source-array ownership to fixed categories. If pointer equality is T0,
T1, or T2, the classifier requires the corresponding FormID and one fixture
source; other-pointer categories remain representable to avoid overclaiming
clone behavior.

Only case/point and the three category fields are serialized. Terminal status
is refused with zero observations. Raw pointers, FormIDs, source names/paths,
EDIDs, addresses, and assets are prohibited by the producer and strict
normalizer. The runner retains the hermetic Steam-client/Gamescope/FD,
fresh-root, global `.land-v2-native.lock`, exact-prefix, cleanup, and no-retry
boundaries.

## Evidence

- **Confirmed:** CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `include/RE/T/TESForm.h:273-301,352-360` and
  `include/RE/B/BGSTextureSet.h:13-56`, exposes the public form ID/source
  surface used by the classifier.
- **Confirmed:** v6 reuses v5 plugin bytes, size `121242`, SHA-256
  `0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`, and
  manifest SHA-256
  `67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.
- **Confirmed:** the current offline artifact is v0.3.75 DLL SHA-256
  `568b75d00781028b48c561abeef4811573a537ade7d86e140dd82944f7f4eb0a`,
  size `1485312`; package SHA-256
  `e6042b880e754beab94244f4dd223d3a0e43e7644add1bbd36839aedaffd6443`,
  size `509952`.
- **Unknown:** whether the eventual nested categories correspond to a clone,
  synthesized form, or any engine selection rule.

## Consequences

The v6 event is useful only as bounded provenance evidence and cannot feed the
production sampler or CGID compiler. A controlled nested relation is not
pointer identity; an `other` category is not a semantic selection result.
The single reviewed v6 run is recorded below; no additional v6 retry is
authorized.

## Refusal publication and source-array correction

The v6 runner must publish a valid typed diagnostic refusal before returning
its nonzero body status. It validates the complete native log and terminal
projection before publishing either artifact, writes both owner-only typed
results exclusively, and records a v6-specific `terminal` /
`valid-terminal-refused` / `failed` lifecycle outcome with zero observations.
Malformed or unnormalizable logs retain `native-log` /
`native-log-refused` and publish no typed result. This reason is implemented
in a separately authenticated v6 outcome writer so frozen v2-v5 runner
writer hashes and behavior remain unchanged.

The native source classifier and executable helper treat an existing
one-entry source array with a null sole pointer as `no-or-empty-source` before
fixture-owner comparison. A non-null one-entry pointer remains classified as
fixture or nonfixture, and multi-entry arrays remain `multiple-sources`.

## Retained-run finalization correction

**Confirmed:** the single authorized v6 `run-01` reached the nested diagnostic
and produced a schema-6 refusal at case/point `2/2` with pointer `other`,
nested ID `zero-form-id`, nested source `no-or-empty-source`, and zero
observations. Its bounded raw-log SHA-256 is
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872` and its
Proton-log SHA-256 is
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
The retained NativeRunOutcome is stale `admission`/`staged-surface-failed`
(SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`), no
typed files were published, and the private capture remains untouched.

**Confirmed (repair):** the runner now validates the terminal projection
before selecting the complete or refusal path. A dedicated strict
`--refusal-envelope` operation accepts only the v6 nested diagnostic refusal
after identity, role, case/point, category, and zero-observation validation;
the default normalizer path is complete-only. Valid diagnostic refusals are
published to individually owner-exclusive terminal/envelope files and then
recorded as nonzero `terminal`/`valid-terminal-refused`/`failed`; malformed,
generic, or cross-version logs remain `native-log`/`native-log-refused` with no
typed publication. The individual writes are atomic/exclusive, but this ADR
does not claim a transaction spanning both files. v2-v5 finalization remains
unchanged.

## Future v7 design boundary

No v7 implementation is authorized by this ADR. Pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` (`Core/wbDefinitionsTES5.pas:5258-5277`),
Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8` (`TextureSet.xml:3-16`),
and CommonLib commit `b93280e832f263dbef44e44cbe2936622a02f91a`
(`BGSTextureSet.h:13-56`) establish the TXST fields, but not runtime
loadability or preservation of a missing-path asset-free TXST's content. A
future content fingerprint may proceed only after that boundary is proven with
a project-owned, closed, non-proprietary value. A match would be nested TXST
content provenance only, not FormID/pointer identity or a LAND selection rule.
