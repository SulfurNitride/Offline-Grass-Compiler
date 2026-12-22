# ADR-0053: Bounded WRLD RNAM runtime-map capture before attachment

Date: 2026-08-23

## Status

Accepted for a diagnostic-only 0.3.64 milestone. This is not a native merge,
winner, CELL attachment, collision-scene, or generation implementation.

## Decision

Add a separately selected `large-ref-merge` runtime mode for exact Skyrim
1.6.1170.0 and an allowlisted WRLD. At `kDataLoaded`, the mode validates the
complete WRLD object and then stops at `map-stability-unproven`; it does not
iterate the CommonLib-declared live `BSTHashMap` members without a synchronized
snapshot seam. The offline contract models bounded numeric JSON with observed
iteration order and a separate canonical sorted view. The mode never calls
the offline physical-reference, collision-scene, CGID, or generation paths.

Fixtures are generated from project-owned deterministic TES records under
ignored private directories. A master and two sibling overrides exercise
unique, duplicate, outer/containing mismatch, moved, deleted, and initially
disabled REFR cases in both legal sibling orders. The summarizer validates
identity, map shape, canonicalization, and repeat/order invariants but does not
interpret a map as attachment or collision membership.

The generator performs only a bounded pre-write record/group walk. A separate
raw hierarchy validator checks the project-owned TES shape: FourCC-labelled
type-0 STAT/WRLD groups, type-1 world children, type-4 block and type-5
sub-block groups, CELL records followed by sibling type-6 Cell Children groups,
and type-8/9 REFR groups. It also checks XCLC-derived labels, TES4 HEDR/master
fields, and WRLD DATA. This is project-validator evidence; no external parser
or engine load proves that the intentionally minimal WRLD is accepted.

The isolated runner requires the stock test installation, project-private
Address Library, validated Gamescope/INI/archive/plugin-list setup, fresh exact-
prefix ownership, and pidfd-only cleanup. Missing inputs or any ambiguous
process identity preserve evidence and refuse launch. Its hash fields are
runner attestations; the plugin only shape-validates environment strings.

## Evidence boundary

**Confirmed:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESWorldSpace.h:100-112`, declares full, reverse, and filtered
maps and documents filtering at CELL attachment. Mutagen commit
`8c353751dfe442d5bfa943f142543a2416b624e8`,
`Worldspace.xml:74-84`, defines serialized RNAM fields.

**Confirmed:** the runtime admission and synthetic contract are in
`src/LargeReferenceRuntimeCapture.cpp:448-583` and
`offline/src/LargeReferenceRuntimeCapture.cpp:1-413`, with tests, fixture
generator, and
summarizer in
`offline/tests/LargeReferenceRuntimeCaptureTests.cpp:1-191`,
`offline/tests/LargeReferenceFixtureParserTests.cpp:1-314`,
`tests/test_large_ref_runtime_capture.py:24-225`,
`tools/generate_large_ref_fixture.py:1-459`, and
`tools/summarize_large_ref_runtime_capture.py:1-363`.

**Confirmed schema support:** Mutagen commit
`0188012c607ce8bb283d2704400d37737f089134` supplies the master flag,
TES4 HEDR fields, WRLD DATA field, and signed floor-derived exterior group
coordinate declarations cited in `docs/SOURCES.md`. Optional WRLD defaults
and engine acceptance remain **Unknown**.

**Unknown:** runtime traversal order, duplicate winner, reverse-map policy,
moved/deleted/disabled evaluation, attachment timing, neighborhood scope,
collision membership, and Havok order. No inferred merge is promoted.
