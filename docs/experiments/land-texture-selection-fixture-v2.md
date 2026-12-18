# Experiment: versioned v2 LAND staging-candidate fixture

Date: 2026-08-28

Status: project/offline parser round-trip confirmed; native validity and
selection remain unknown

## Question

Can the F-263 semantic dimensions be represented by an unambiguous,
selection-relevant, parser-backed plugin candidate without treating VTEX as a
native `GetLandTexture` input or embedding an expected result?

## Pinned format evidence

The existing pinned Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`, `Landscape.xml:3-52`, describes
the fixed VNML/VHGT/VCLR arrays, repeated LAND layer headers, and VTXT
position/opacity entries. Its `Worldspace.xml:3-17,93-104` describes WRLD DATA
and worldspace child records. The existing pinned xEdit commit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7`,
`wbDefinitionsCommon.pas:8716-8763`, permits BTXT/ATXT texture references
against LTEX or NULL and describes the layer/VTXT shape; its
`wbDefinitionsTES5.pas:1703-1719,4193-4266` describes CELL DATA/XCLC.
These are serialized format descriptions, not native selection evidence.

## Method

`tools/land_texture_selection_experiment_v2.py` strictly validates the
separate v2 manifest and its self-hash, case order, explicit BTXT/ATXT/VTXT
declarations, nullable references, duplicate policy, exact local and
translated positions, unique CELL coordinates, and three-repetition v2
observation identity. The v2 observation envelope binds both manifest and
artifact hashes and accepts only K0/K1/K2/null; its result is explicitly
ambiguous because no native observation is authorized.

`tools/generate_land_texture_selection_fixture_v2.py` emits one uncompressed
project-authored plugin. It uses one top-level LTEX group and one top-level
WRLD group containing WRLD, type-1 world children, type-4 blocks, type-5
sub-blocks, CELL records, and type-6 CELL-child groups. Thirteen case cells are
spaced four cells apart; query points are exact local positions translated by
their integral cell origins. The adjacent case includes an east neighbor at
`(9,4)`. LANDs contain deterministic flat signed VNML `[0,0,127]`/VHGT/VCLR data followed by the
manifest's raw BTXT/ATXT/VTXT order. V2 emits no VTEX field. Null-base and
null-alpha references are literal zero FormIDs in BTXT and ATXT respectively;
missing LAND remains a CELL with no LAND.

## Result

**Confirmed (project/offline):** two generations are byte-identical at 120,978
bytes with artifact SHA-256
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8` and
manifest SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`.
Production scanner/decoder tests and an independent raw hierarchy test verify
all records, ownership, unique coordinates, flat arrays, signed decoded normals,
full 289-position alpha coverage, declaration order, duplicates, nulls, missing
LAND, translated query mapping, and the TES4 HEDR count of 31. Boundary cross-fives vary only X and keep
Y interior; no expected engine label is present.

V2 supersedes v1 only for staging suitability. V1's manifest, artifact bytes,
hashes, and parser-only tests remain immutable and replayable.

## Native staging gap

V2 is a parser-backed staging candidate, not native-valid or stage-ready.
Skyrim acceptance, duplicate/override behavior, `GetLandTexture` coordinate,
quadrant, alpha, tie, null/base, neighbor, and runtime FormID semantics remain
Unknown. The smallest next gate is explicit authorization for a separately
reviewed native emitter and private runtime FormID-to-label mapping, followed
by a controlled three-repetition observation. No emitter, runtime, modlist,
private capture, sampler, or publication path was used.
