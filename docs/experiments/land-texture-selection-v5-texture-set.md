# LAND texture-selection v5 texture-set provenance experiment

## Purpose

The retained v0.3.73 v4 run reached the native point gate, then refused an
anonymous texture whose scalar fields did not uniquely match K0/K1/K2. This
asset-free differential asks the narrower question whether a returned
anonymous object shares one admitted LTEX `textureSet` pointer. It does not
assert an engine selection result.

## Evidence and labels

**Confirmed:** xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`Core/wbDefinitionsTES5.pas:5258-5277,8000-8015`, requires TXST `OBND` but
permits its eight texture-path fields to be absent and makes LTEX `TNAM`
optional. Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8`,
`TextureSet.xml:3-16`, models ObjectBounds as required and asset links as
nullable; `LandscapeTexture.xml:3-19` models TNAM as optional. CommonLib
commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESLandTexture.h:16-50` exposes `textureSet` and
`include/RE/B/BGSTextureSet.h:13-56` identifies the runtime TXST type.

**Inference:** twelve zero bytes in required TXST OBND and omitted TX00-TX07
subrecords are a bounded asset-free serialization candidate. This is format
evidence, not proof that Skyrim accepts or preserves the records.

**Confirmed (retained run):** the v0.3.73 v4 run reached admission and emitted
`unexpected-texture-provenance-anonymous-fingerprint-refused` with zero
observations. Capture `captures/private/land-v4-run-01-20260828T223200Z` and
matching runtime are retained privately. Outcome/raw/Proton/empty-Gamescope
hashes are recorded in the research and build logs; private bytes are not
reproduced.

**Confirmed (retained v5 run):** exactly one authorized v5 `run-01` reached
the v5 lifecycle, main-menu, and fixture/plugin admission gates, then failed
closed at case/point `2/2` with schema-5 terminal status `refused`,
`observation_count=0`, and
`unexpected-texture-provenance-anonymous-texture-set-refused`. Capture
`captures/private/land-v5-run-01-20260829T043047Z` and matching runtime are
retained privately. Command exit was `1` after approximately 24.4 seconds;
cleanup and retention statuses were `0`; no in-scope process survived; no
run-02 or run-03 was performed. Prelaunch SHA-256 is
`6d075723234bafa52c1e274f8100ce8d36d3b1c376c1754b8149a9a5ecdf7891`, outcome
SHA-256 is `2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`,
raw-log SHA-256 is
`a7bf43d4720daa1c38667b32619461a433ede8031173c84fcd68c0b3cc88ff0d`, and
Proton-log SHA-256 is
`4b13c9b966bf51f4993492cc2196cb76c81b3e5f1b7adab38c5a6831f96e57e7`.

**Confirmed (bounded interpretation):** the returned object was a zero-
FormID/no-source anonymous `TESLandTexture` with a non-null textureSet that
did not uniquely equal any controlled fixture TXST pointer. Direct controlled
TXST pointer identity did not survive for this result. Combined with the prior
v4 scalar mismatch, the direct SNAM-copy and direct TXST-pointer hypotheses
are rejected for these fixtures/runs. This does not prove a zero scalar,
nested source identity, general cloning, or engine selection; those remain
**Unknown**.

## Frozen differential

The v5 generator starts with the frozen v4 bytes. It leaves the complete WRLD,
CELL, LAND, BTXT, ATXT, VTXT, coordinates, points, and case hierarchy intact.
It adds only three project-owned TXST records (local IDs `0x804`-`0x806`), a
top-level TXST group, and three LTEX TNAM references. The three LTEX SNAM
fingerprints remain present for direct-admission validation; no TX00-TX07
paths, assets, materials, or expected engine labels are embedded. The v5
fixture is size `121242`, SHA-256
`0eed3d974ef3592ce4c8f0f7f176d6b46144a0ed2a2f54e60153a98552319db8`; its
canonical manifest SHA-256 is
`67f62cb2580ea642f7b875afa6a623febe1661aa8d27f309015c9410a2030ed9`.

The v0.3.74 probe admits each K LTEX and its expected TXST pointer before
sampling. Direct form identity still requires pointer and local-ID agreement.
Anonymous classification requires zero FormID, empty sources, and a unique
internal texture-set pointer match, reported as `anonymous-texture-set`.
Null `GetLandTexture` results are `no-texture`; non-null objects with a null
textureSet, nonfixture/source-owned identity, or ambiguous fixture match refuse
with fixed codes.

The dedicated v0.3.74 PE64 artifact is size `1482240`, SHA-256
`10da5bc08250e91ac0e47a47fcd93cf17ef143306e3814bfc953994cc340c003`; the
package is size `508733`, SHA-256
`ad2c9ecf533b21093f273a885537a714e836e72d4882fdb4a3d1b1fec97d1e3a`.

The executable parser builds an exact FormID-to-TXST map and decodes complete
TNAM FormIDs; deterministic negatives cover malformed, duplicate, missing,
and out-of-range targets. A centralized differential proof compares complete
headers and payloads, permitting only the three TXST records, three TNAM links,
necessary size/count fields, and declared identity-label changes. The native
classifier has fixed null and ambiguous texture-set refusal branches.

## Superseded v6 design

The design below was superseded by the implemented F-272 v0.3.75 v6 diagnostic
in [the v6 experiment](land-texture-selection-v6-nested-provenance.md). It
reuses the frozen v5 fixture and current LAND bytes, without adding assets or
mutating TXST/TNAM content. The versioned diagnostic inspects only the
already-admitted returned `textureSet` and emits closed categories: nested
FormID zero, controlled K0/K1/K2 relation, or
other nonzero; source array none/empty, exact fixture source, nonfixture, or
multiple; and bounded membership in the three admitted fixture TXST pointers
versus other/not-comparable. Raw FormIDs, pointers, source names/paths, EDIDs,
and assets must remain prohibited.

**Decision boundary:** a controlled nested relation would support only bounded
record-reference provenance, not original object-pointer identity or engine
selection. Zero/no-source would leave nested provenance unknown; a
nonfixture/multiple-source category would establish only that the nested
record is not the controlled fixture ownership surface. Any unsafe or
unbounded CommonLib source-array access must fail closed rather than be
approximated. Independent review must authorize exactly one new v6 `run-01`;
no runtime launch was part of the v6 implementation closeout.

## Validation boundary

Offline generator/parser, differential and negative tests, strict normalizer,
runner pairing, and dedicated pinned build checks are required. No additional
Skyrim, Proton, Wine, Gamescope, or live v5 run is authorized by this
closeout; the single reviewed run above is retained evidence. Independent
review is required before launching the implemented v6 diagnostic.
