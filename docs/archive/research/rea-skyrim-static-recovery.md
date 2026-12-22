# REA Skyrim static recovery and compiler review

Date: 2026-10-09. Scope: Skyrim AE 1.6.1170.0, execution-free static research.
No Skyrim, Steam, Proton, or Wine process was launched.

The later same-day [LAND source-selection follow-up](rea-land-source-selection.md)
extends this first-pass checkpoint with ordinary/inherited terrain read rules,
an implemented planning diagnostic and a rebuilt 61/61 test result. Statements
below about unchanged compiler source and partial LAND tracing describe this
earlier pass.

## Result and project review

**Confirmed (recorded project evidence):** this is already a substantial
terrain compiler: the retained native fixture matches 7,781 packed instances
apart from the documented writer-residue policy, and the current checkpoint
describes a reproducible two-master corpus. The remaining major boundaries
are native publication/CELL-to-LAND policy, generalized texture selection,
and native collision scene fidelity. See [STATUS](../STATUS-2026-10.md),
[offline core](offline-core.md), and
[publication experiments](../experiments/cgid-empty-cell-publication.md).

**Confirmed (current existing build):** all 61 portable Release CTests passed
in 21.02 seconds using
`ctest --test-dir build/offline-sep12 -LE pinned-host --output-on-failure --parallel 4 --no-tests=error`.
This reran the existing build; it is not a new clean-build or native-parity
claim. No compiler source or production publication policy changed.

The main advance is recovering a validated static representation of the
executable and obtaining REA/Ghidra evidence for previously inaccessible
functions. This changes F-010's conclusion that runtime capture is required
before further static analysis. It does not make the compiler generally
Skyrim-equivalent.

## Artifact identity and recovery boundary

The original local image is 37,157,144 bytes, SHA-256
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
Its image base is `0x140000000`. Addresses below are RVAs unless explicitly
shown as full VAs in the evidence index.

**Confirmed:** the wrapper matches the SteamStub 3.1.2 x64 signatures; its
decoded header matches the PE image base, entry RVA `0x383D310`, app ID
489830, encryption-enabled flags, and the first code section's dimensions.
Steamless commit `cd770bf9749d3e4f438d23ac643917ad1a804257` documents the
protocol:
[signature/header](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Main.cs#L103-L133),
[header decoding](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Main.cs#L205-L241),
[XOR chain](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Classes/SteamStubHelpers.cs#L42-L62),
[header layout](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Classes/SteamStubHeader.cs#L36-L73),
[IV recovery](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.API/Crypto/AesHelper.cs#L105-L115),
and [code recovery](https://github.com/atom0s/Steamless/blob/cd770bf9749d3e4f438d23ac643917ad1a804257/Steamless.Unpacker.Variant31.x64/Main.cs#L406-L421).

The private analysis copy replaces only raw bytes
`[0x400,0x174DE00)`: 24,435,200 bytes. File length and every byte outside
that span remain identical, including the entrypoint, wrapper, section table,
imports, and overlay. The copy is mode 0600 and is never executed. The
private helper uses libcrypto for AES and passes an AES-256 CBC known-answer
check before recovery; no key or proprietary instruction listing is published.

**Confirmed:** all 29 complete, address-bound code ranges in the retained
`20260817T080647Z/GrassOracle.log` match byte-for-byte: **28,264 bytes,
zero differences**. The log hash is
`fd14748c5a1ecfc2f7366c83512211e800a0ccf848aa36ae79e587eabbfd1607`.
An additional `renderer-dispatch` code label lacks a matching Range record
and is explicitly excluded. Matching includes the complete grass caller,
candidate loop, LAND sampling and loading helpers, and engine load seam.

The derived image SHA-256 is
`d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b`.
Its GetLandTexture interval `[0x1A0450,0x1A05AD)` hashes to
`26b59963c905188881320d6db3826e6c3a866494884238ceb80907d3684eaf22`,
distinct from the previously authenticated encrypted interval. The historical
decoder refusal remains correct for its original input.

**Boundary:** correspondence is directly confirmed only for the matched
captured ranges. GetLandTexture itself has new derived static evidence, not
a fresh loaded-byte attestation. A separate comparison with five documented
CGID code-window hashes matches four; writer `0xE1E3B0` does not match.
The stock recovered writer makes only its 36-byte inline write (E14).
Pinned NGIO replaces its `+0xB0` region and adds the backing-buffer write
(`GidFileCache.cpp:7-13,29-61`).
**Inference:** this patch is a plausible explanation of the historical
writer difference, but the old writer bytes were not recovered in this pass
to prove its exact cause. No mismatch is normalized away.

## GetLandTexture cache and selection

**Confirmed (derived static; E01–E06):** `TES::GetLandTexture` at
`0x1A0450` computes integer coordinates and signed-remainder-based
128-unit coordinate keys. At `0x1A052A..0x1A0550`, matching keys at
globals `0x1FD46A8/0x1FD46AC` return the pointer at `0x20F6A30`
before CELL/LAND lookup. Z and worldspace identity are not compared in this
cache branch. Negative-coordinate keys should not be replaced with an
assumed floor-to-128 formula.

A miss calls `0x19E5F0` (CELL lookup), `0x2B6F80` (LAND getter), and
`0x2A51D0` (selector). Only a non-null selector result updates the pointer
and both keys (`0x1A0575..0x1A0587`). The observed reset helper
`0x1A4380` sets the keys to `INT_MAX` and clears the pointer; Ghidra
reports one direct caller, `0x648CD0`. This bounded xref result does not
exclude indirect or overlapping writes or establish reset timing.

**Confirmed (project source):** v2–v7 probes do not explicitly record/reset
these cache fields or distinguish hits from misses. V7's ordered points at
`src/LandTextureSelectionProbeV7.cpp:106-131` include three consecutive
same-key pairs: indices 6→7, 11→12, and 16→17. Sampling is at
`:1235-1238`; scheduling at `:1259-1265,1291-1294` allows intervening
engine activity. Local source SHA-256:
`594e10a15dc209414ca51b82adbd3d7894b2d9fcca68d89c20a74a84de6e35f1`.

**Inference:** if the first result is non-null and the cache is unchanged,
the second query in each pair returns the first pointer, confounding an
interpretation as an independent uncached boundary sample.
**Unknown:** whether this occurred in any retained run. The earlier
case-2 anonymous-texture refusal has a different key from its two preceding
probe queries; it must not be attributed to their direct reuse.

**Confirmed (derived static; E02/E03/E07):** selector
`[0x2A51D0,0x2A5315)` calls query helper `0x2A9390` with flags 6,
requires quadrant <4 and selected vertex <289, then:

- Iterates six positions but reads unsigned percentage bytes only for
  slots 0–4. Slot 5 contributes zero (`0x2A5240..0x2A5248`).
- Reads one selected vertex's byte plane at
  `loadedData + 0x1230 + 6*(289*quadrant + vertex) + slot`.
- Converts/scales each byte separately by binary32 `0x3B808081`, then
  accumulates with sequential single-precision additions.
- Replaces the alpha winner only on a strictly larger weight; equal alpha
  weights retain the earlier slot (`0x2A5284..0x2A529F`).
- Chooses the default texture when maximum alpha <= the computed binary32
  residual `1 - sum` (`0x2A52B5..0x2A52BC`).
- Returns the selected pointer directly. A null selected alpha pointer
  does not trigger a second-best/default search.

The pointer offsets match pinned CommonLibSSE-NG
`b93280e832f263dbef44e44cbe2936622a02f91a`,
`include/RE/T/TESObjectLAND.h:62-82,96-103`; the API relocation is in
`src/RE/T/TES.cpp:118-123`.
Ghidra recovers the full 325-byte body across three chained PE unwind ranges,
not just the first 55-byte `.pdata` entry.

**Boundary:** this is not the grass-parameter builder `0x2A9F90`, which
has separate established six-alpha behavior. Do not change that algorithm
to five slots. The query helper's coordinate/nearest-vertex recursion is
visible (E07), but its full arithmetic contract, ties, live cache timing,
and generalized texture provenance still need the
[follow-up experiment](../experiments/rea-derived-texture-and-publication.md).

The later [query-arithmetic report](../../research/rea-land-coordinate-query.md) resolves
the bounded loaded-data arithmetic and ties, including truncation bands and
flags-6 recursion. Cache timing and actual loaded texture provenance remain
runtime questions; the original checkpoint above did not establish them.

## Empty types and NoGrass

**Confirmed (derived static; E08/E09):** in grass caller `0x201610`,
`0x201C11..0x201C21` branches past the entire file-writing block if either
the grass manager's generation flag is false or the grass-type array count
is zero. The tests precede filename construction and file open. Zero
**types** differs from a type with zero accepted **instances**.

**Inference:** a clean zero-type target reaching this unchanged path would
omit a newly written leaf rather than produce the project's four-byte empty
document. This does not remove a pre-existing file or establish what an
NGIO-controlled target actually reaches. The existing empty publication gate
remains appropriate.

**Confirmed (derived static; E10–E13):** the native NoGrass branch is now
identified, not merely inferred from a flag name:

1. `0x307750` returns bit 7 of `worldspace+0xA0`.
2. For an exterior CELL with a non-null worldspace, caller `0x7351B0`,
   at `0x73549C..0x7354F8`, negates that predicate and calls `0x2034D0`.
   Interior or missing-worldspace paths request false directly.
3. That setter writes zero to manager `+0x88` for a false request.
   A true request additionally requires other setting conditions.
4. Grass caller `0x201610`, at `0x2016CD..0x2016D4`, skips the
   generation block when manager `+0x88` is zero.

The field identities match the same pinned CommonLib commit,
`TESWorldSpace.h:123-146,186-205` and
`BGSGrassManager.h:21-44`.
**Unknown:** final per-cell outputs under the active NGIO patch/configuration,
alternate setter calls, scheduling, and existing-cache state. This establishes
a stock control-flow chain, not a fresh NoGrass-world runtime observation.

The flag is consumed on a CELL transition and stored in the global manager.
The generation caller reads that existing state; it does not independently
test every generation CELL's WRLD NoGrass bit. Per-job suppression therefore
still requires the transition and scheduling context.

NGIO source remains pinned to
`cae68b63291b221dc79d36dc2751da35735c3ed6`.
Relevant patches include the writer repair above, save-path hook at
`include/GrassControl/GidFileCache.h:194-205`, console suppression at
`src/GidFileCache.cpp:80-99`, and land-mesh bypass at
`src/DistantGrass.cpp:631-650`. These reinforce the need to distinguish
stock static branches from patched runtime output.

## CELL/LAND follow-up

**Confirmed (derived static; E15–E19):** getter `0x2B6F80` can allocate
a 0x48-byte LAND object when an eligible exterior CELL has no attached LAND,
store it at CELL `+0x70`, and bind it to that CELL. Therefore absence of an
authored LAND is not proof that a loaded CELL has a null LAND pointer.

Binding helper `0x2A76F0` sets LAND `+0x30` to the CELL and updates
LAND flag `0x400` from parent-worldspace policy helper `0x307A70`,
called with selector 0. That helper uses parent pointer `+0x158` and
parent-use bit 0 at `+0xA2`.

The LAND case of dispatcher `0x1BBAA0` is case `0x47` of
`switch(type-1)`, corresponding to FormType `0x48` (CommonLib
`FormTypes.h:211-212`). At `0x1BC40A..0x1BC45F` it obtains the
current CELL's associated LAND, creating/binding one if needed, and invokes
loader `0x1B11F0` on that object. The dispatcher decompiler reports a type
propagation warning; the cited calls and branches were checked in assembly.

**Unknown:** which serialized LAND supplies effective loaded data for the
two duplicate destinations, and the complete child/parent data-loading rule.
This narrows the next trace to the loader/attached-object path; it does not
justify choosing first/last FormID or changing the planner.

**Follow-up:** [LAND source selection](rea-land-source-selection.md) now
establishes the conditional ordinary/inherited branches and source-list rules.
Actual stock admission, branch state and loaded payload remain unobserved.

## Evidence ledger

REA MCP `rea-agents 6.2.0`, Ghidra `12.1.4`, default completed
auto-analysis. REA's artifact authority describes the **derived target**;
the original/derived/capture relationship above is required for every claim.
Pseudocode is recovered analysis, not original source or executed behavior.

All raw evidence, helper, manifest, analysis copy and snapshots are ignored
under `captures/private/20261009-rea-skyrim/`. No proprietary code,
Address Library database, or game asset is added to tracking.

| Alias | Observation | REA Evidence ID |
| --- | --- | --- |
| E01 | GetLandTexture pseudocode | `ev_dbb6549213e6b3e04864a343939b2d822abc2d5ed9207fc6ed7108c8ea312f66` |
| E02 | Selector pseudocode | `ev_3663f5c826fd88d80d6a5562aa5dbbdd8192ae6c17d550a02b21fe90ef68360f` |
| E03 | Selector assembly | `ev_c46690a8468b4bf9fc3bf627e488086718068bf789d6f465740705c2b74b23fc` |
| E04 | GetLandTexture assembly | `ev_ee97110952b50cba14ecd15b6b3243fdcd96747e389c0eca9952bd9e9c18fe62` |
| E05 | Cache-key xrefs | `ev_31ca9386cdf6348899e18d3a539994d8c3400055e4f1853f9899e8c604024815` |
| E06 | Cache reset | `ev_6807108298871d10fd4092382638990466d8e3df858618b919579efc37a2375c` |
| E07 | Selector query helper | `ev_b64587ff91f1481c1e41ee2a986127455ea78c9de4993ab44274c430ba4a9891` |
| E08 | Grass caller pseudocode | `ev_ba0bb9b1e58b26f2f929825a21b18ca6d2881987a198f0fb29217773a3365bd2` |
| E09 | Grass caller assembly | `ev_fe758f3464f55c56b31ae035d2ac516c3292673e925dd8a34cfa520862b8195a` |
| E10 | NoGrass getter | `ev_2a2172e78adeede639e8b519894e2120c4cde15287c46ca60e4fb859312e8731` |
| E11 | NoGrass policy | `ev_32f2ea76fee5ba04bdbdf3351e6ccfcbf94fa977b19b25a14b9a8cfd470ab731` |
| E12 | NoGrass policy assembly | `ev_cb35f319ad15eb0843db39c6aaa49899a9687694007459c08f9f86eda44683a5` |
| E13 | Grass enable setter assembly | `ev_642f2f6f6b891f05d50f76a7b4bb5b6c896e6cf6d001c605c2f0fb3de638d731` |
| E14 | Stock group writer | `ev_44e3b8bf942e9915bcc4666f255fe008653e444adeee47d1f6816c85d3cf6f82` |
| E15 | CELL LAND getter | `ev_8e35064a13cb3161686a575f09de5b394fb30bb975942b6d98c1533caad39fca` |
| E16 | LAND binding | `ev_a6b2b0a0ec4e628f83ffa6a5f9be54abe17564552fe4f84808b86b16c300df21` |
| E17 | Parent policy | `ev_e5d2a831236dd8826afaaab6132790983372eac39042960d46b50e7287576e1f` |
| E18 | LAND dispatcher | `ev_90b5af4646a2a02c93872e510c728943d9eeeba9f5bb7fe7ffe7c16bb3f704f0` |
| E19 | LAND dispatcher assembly | `ev_bc664dbed77446674c480d2a68003d14b9a6247cc0dce86ce7c69cd3d780e3ae` |

Private artifact hashes:

| Artifact | SHA-256 |
| --- | --- |
| `prepare_analysis.py` | `f6c3bfdecc3e9259e1dac3e8b427389ab5434a826356b081afef4d277cbd48ce` |
| `recovery-manifest.json` | `b4aab31b2634ee1f7d3ef4101994804043b87547180254dd5ebb31a7b3be2532` |
| `cgid-capture-crosscheck.json` | `5485ec6452f1e071486ea4109c080c23f6b4c13289d8114682c098001eae14c1` |
| `rea-evidence-bundle.json` (39 records) | `77822b8c3323cf2489ccf869ec0d9382d7e34c0101480fc8302b77ac04d2a030` |
| `rea-analysis-snapshot.json` | `9180f7d00448d59a3fe77f8def4f594ccb3092d28077bfc7c3db9d1510bd0f2d` |
| `evidence-index.json` | `bf42c75c3496764326db2d1dab6c7b866035b3b477e91a7e81617e74dc19a3d5` |
| `portable-ctest.log` | `175af75d0dd14d1f77ce31d6a534565a5a7732ed4225605999584904e8f3aa10` |

The snapshot retains evidence, with zero primitive/workflow cache entries;
it is not a saved full Ghidra database. The owned native analysis session was
closed after export. The initial encrypted-target analysis was cancelled;
no decompiler conclusion is taken from it.

Final verification rechecked the unchanged original image, the derived
image's only changed span, all seven artifact hashes above, all 19 cited
Evidence IDs in the bundle, and ignore status for every private capture entry.
All 53 relative links in the new documents and updated introductory sections
resolve; the scoped documentation whitespace check is clean.

## Investigation checklist and remaining work

| Question | Result |
| --- | --- |
| Can this executable be statically analyzed usefully? | Answered for the derived representation; 29 captured ranges corroborate it. |
| Why did the on-disk GetLandTexture decoder fail? | Wrapper encryption identified; derived body recovered. Fresh loaded attestation of this exact function remains open. |
| What does GetLandTexture do? | Cache and selector rules recovered; full query arithmetic/runtime behavior partly answered. |
| Why might empty/NoGrass jobs differ? | Stock branch predicates recovered; patched per-leaf observations still required. |
| Which duplicate/parent LAND wins? | Attached-object path identified; effective serialized supplier unresolved. |
| Is collision-modified output now accurate? | Unresolved; this pass adds no scene-membership/Havok parity evidence. |

Next work should exploit the recovered call graph and targeted discriminators
rather than repeat encrypted-byte decoding. Keep the current output gates
and collision restrictions while collecting the remaining evidence; see
[ADR-0115](../decisions/0115-derived-static-image-evidence.md).
