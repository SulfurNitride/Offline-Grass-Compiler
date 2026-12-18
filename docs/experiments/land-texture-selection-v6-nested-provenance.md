# Experiment F-272: v6 nested texture-set provenance

## Purpose and boundary

The retained v5 diagnostic reached fixture admission, then observed an
anonymous zero-FormID/no-source `TESLandTexture` whose non-null nested
`textureSet` pointer was not one of the three controlled TXST pointers. This
experiment classifies only bounded provenance of that nested form. It does not
implement or claim Skyrim's LAND texture-selection semantics, and it does not
mutate the LAND.

The retained v5 raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`; the
Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.
These are bounded identities only; private log bytes are not tracked.

## Pinned input and implementation

**Confirmed:** v0.3.75 schema-6 v6 binds the exact v5 plugin
`OgcLandTextureSelectionFixtureV5.esp`, size `121242`, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`, and
manifest SHA-256
`67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.
The public CommonLib source surface is pinned to commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESForm.h:273-301,352-360` and
`include/RE/B/BGSTextureSet.h:13-56`. The native probe calls the shared
classifier in `src/NestedLandTextureProvenance.cpp`, also exercised by an
executable host test and CTest.

The terminal is refused with zero observations and contains only `case_index`,
`point_index`, and these closed categories:

- `nested_pointer_relation`: `T0`, `T1`, `T2`, `other`
- `nested_id_relation`: `equals-T0-form-id`, `equals-T1-form-id`,
  `equals-T2-form-id`, `zero-form-id`, `other-nonzero-form-id`
- `nested_source_relation`: `no-or-empty-source`, `single-fixture-source`,
  `single-nonfixture-source`, `multiple-sources`

Pointer `T0`, `T1`, or `T2` is valid only with the matching effective FormID
relation and exactly one fixture source. The inverse is deliberately not
required: an `other` pointer with a controlled ID or fixture source remains a
representable clone/dedup possibility. Raw pointers, FormIDs, source names or
paths, EDIDs, addresses, and assets cannot enter the event.

## Interpretation and gate

**Inference:** a controlled nested relation would support only record-reference
provenance. It would not prove original pointer identity or engine cloning.
`other`, zero, nonfixture, or multiple-source categories remain bounded
non-identification evidence. LAND selection remains **Unknown**.

No runtime was launched while implementing/building this experiment. The
single retained v6 `run-01`, its refusal, and the offline finalization repair
are documented below; no retry or run-02/03 was performed.

## Offline refusal-publication repair

**Confirmed (offline):** the v6 runner validates both the full envelope and
terminal projection before publishing. A valid refused terminal is published
with zero observations to the owner-only `LandTerminal.json` and
`LandEnvelope.json` paths, then exits nonzero. Its native lifecycle outcome is
`terminal` / `valid-terminal-refused` / `failed`; `native-log-refused` is
reserved for malformed or unnormalizable logs. The authenticated v6-specific
writer preserves this vocabulary without changing the frozen v2-v5 writer.

**Confirmed (offline):** a one-entry TESFile source array with a null sole
entry is mapped to `no-or-empty-source` by the shared compiled classifier,
the native probe, and the Python model. This is a bounded source-category
correction only; it does not assert engine ownership or selection behavior.

## Retained v6 run and finalization closeout

**Confirmed (retained runtime):** exactly one authorized v6 `run-01` reached
the native diagnostic and returned schema-6 refusal at case/point `2/2` with
zero observations. Its bounded categories were pointer `other`, nested ID
`zero-form-id`, and nested source `no-or-empty-source`. The private raw log is
mode `0600`, size `1143`, SHA-256
`f7d589ca8f71a44e5393d2eb6a21a1ec7f51a9395bea8ee075a97db17aaaa872`; the
Proton log is mode `0600`, size `344652`, SHA-256
`913493d28c34d6cbf7c7b0de7714c7031d82c3a52a2d663e844beaff1b474c29`.
Prelaunch is mode `0600`, size `150`, SHA-256
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`; the
NativeRunOutcome is mode `0600`, size `182`, SHA-256
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`.
The retained outcome is stale `admission`/`staged-surface-failed`; no typed
terminal or envelope was published. Cleanup and retention were both clean,
there were no surviving in-scope processes, and no retry was made. The
retained private capture and runtime were left untouched.

**Confirmed (bounded interpretation):** controlled nested TXST pointer,
FormID, and fixture-source provenance did not survive for this returned object
in this fixture/run. This rejects neither general cloning nor synthesis and
does not identify content, assets, or a `GetLandTexture` selection rule; those
remain **Unknown**.

**Confirmed (offline repair):** the finalizer now validates the terminal
projection first. Complete logs use the complete-observation path; the only
refused envelope path is the explicit strict `--refusal-envelope` operation,
which accepts the v6 nested diagnostic only after identity, case/point, closed
categories, and zero-observation checks. Valid diagnostic refusals are
published as individually owner-exclusive typed terminal/envelope artifacts,
then return nonzero with lifecycle reason `valid-terminal-refused`. Invalid,
generic, cross-version, or malformed logs publish no typed artifact and remain
`native-log-refused`. The two-file publication is individually atomic and
exclusive, not a claimed multi-file transaction. Complete observations and
v2-v5 runner behavior are unchanged.

## Design-only v7 content provenance experiment

This v7 is not implemented or authorized for runtime. Pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` at
`Core/wbDefinitionsTES5.pas:5258-5277,8000-8015` describes TXST's OBND,
optional TX00-TX07 strings, and LTEX's TNAM link. Pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8` at `TextureSet.xml:3-16` and
`LandscapeTexture.xml:3-19` models the texture links and TNAM; pinned
CommonLib commit `b93280e832f263dbef44e44cbe2936622a02f91a` at
`BGSTextureSet.h:13-56` and `TESLandTexture.h:16-50` exposes the runtime
texture-set/texture fields. These are **Confirmed** schema/layout facts, not
evidence that an asset-free runtime TXST is loadable or that its content is
preserved in an anonymous object.

The smallest candidate is a project-owned, deterministic content fingerprint
in one or more supported TX00-TX07 string slots, with closed categories for
the nested object's content relation (unique K0/K1/K2/other/no-readable-content)
and no raw path, name, or pointer output. Before implementation, offline
source and parser work must prove the exact field encoding and that a missing
path does not make the experiment invalid. Runtime loadability of an
asset-free synthetic TXST is currently **Unknown**; if valid asset-free
loading cannot be justified, no synthetic asset or guessed default should be
introduced. A future content match would establish only nested TXST-content
provenance for this fixture/run; it would not establish FormID/pointer
identity, general cloning, or the LAND selection rule. Independent review is
required before any future v7 `run-01`.
