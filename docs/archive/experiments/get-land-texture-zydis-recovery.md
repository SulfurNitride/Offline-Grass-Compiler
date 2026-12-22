# Experiment: F-282 sealed-input Zydis recovery (2026-08-31)

## 2026-10-09 follow-up

**Confirmed:** the authenticated interval is wrapper-encrypted. Recovery
into a separately hashed private image now permits static analysis;
GetLandTexture's cache and selector are recorded in the
[REA report](../research/rea-skyrim-static-recovery.md). The original Zydis
refusal remains correct and its canonical hashes are unchanged. The earlier
representation unknown and recovery next step below are historical.

## F-282A repair and interpretation

**Confirmed (process-free):** production descriptor admission now computes
SHA-256 over the exact sealed 349-byte payload. A project-authored sealed
payload with the canonical asserted digest but noncanonical bytes refuses with
`expected-hash` and no facts. Synthetic CFG vectors use only the explicitly
unbound test worker.

**Confirmed (real input):** the pinned result remains `decode-failed` at offset
`4`, byte-identically across analyses, with zero instructions, edges, direct
calls, terminals, and ownership facts. The exact authenticated on-disk
interval is not a valid contiguous x64 function body at offset `4`; this is
not a Zydis coverage bug.

**Unknown:** whether this reflects on-disk versus loaded-code representation,
DRM/packing/transformation, or unresolved Address Library meaning. No cause is
asserted. The next bounded action is
`on-disk-to-loaded-code-correspondence-audit`, but it must await independent
review and was not started.

## Question

Can the exact authenticated AE `1.6.1170.0` `TES::GetLandTexture` interval be
decoded into a reachable instruction/CFG model with project-pinned Zydis
4.1.1, without opening a game path or making a runtime claim?

## Contract

The only admitted input is the F-281-authenticated 349-byte `.pdata` interval
at `0x1A0450..0x1A05AD`, SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.
`tools/get_land_texture_zydis_ir.py` authenticates the image and Address
Library mapping, copies this interval to an owner-only sealed memfd, and
passes only inherited descriptors to the held helper executable. The helper
requires the exact size and digest binding. Its bounded JSON contains only
normalized instruction/control-flow facts; it does not serialize bytes,
operands, pointers, paths, or Address Library records.

Zydis is pinned to version `4.1.1`, upstream commit
`a2278f1d254e492f6a6b39f6cb5d1f5d515659dc`, via vcpkg baseline
`ec62869cdd9f80413abb5e4c1d8b68688df932f4` and port tree
`6851f43c4942dfc1a44c43336e8f2febf1775138`.

## Result

**Confirmed (process-free):** repeated authenticated analyses are
byte-identical. Zydis returns `decode-failed` at offset `4`. The result is an
opaque refusal with zero instructions, claimed bytes, CFG edges, direct calls,
and terminals. Therefore no complete reachable CFG or helper target ranking
was obtained.

The generated build helper identity used for the current canonical result is
mode `0755`, size `429176`, SHA-256
`94d3cccdc39810200e3d1ae8c4e7ca4b24ac812bfef30af5757e092fd22c2831`. It is
not tracked. The tracked canonical result is
`tools/get_land_texture_zydis_ir_spec.json`.

## Interpretation

**Conclusion:** F-282 isolates a precise structural refusal, but the corrected
interpretation is that the authenticated on-disk interval is not a valid
contiguous x64 function body at offset 4. It does not establish the loaded
representation, instruction meaning, helper effects, or any sampling rule.
The evaluator intentionally returns `selection=not-admitted` and
`production_integration=false`.

**Unknown:** the loaded-code correspondence, later reachable CFG, object-field
ownership, coordinate/neighbor transforms, interpolation, weighting, ties, and
texture identity. No runtime or run-03 is justified. The next experiment must
be independently reviewed and may begin the correspondence audit only after
this repair passes; no direct helper ranking is admitted.
