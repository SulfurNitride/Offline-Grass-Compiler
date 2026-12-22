# Experiment F-281A: authenticated `TES::GetLandTexture` static decoder

Date: 2026-08-31. Status: bounded static milestone; runtime not attempted.

## 2026-10-09 follow-up

**Confirmed:** the original interval is encrypted by the image wrapper.
A separately identified private static representation now recovers the body
and matches 29 other retained captured ranges. See the
[REA report](../research/rea-skyrim-static-recovery.md) and
[new experiment](rea-derived-texture-and-publication.md). The original
decoder result and canonical input identity below remain unchanged; the
static-recovery next step is superseded, not the historical evidence.

## Question

Can the exact Skyrim AE `1.6.1170.0` `TES::GetLandTexture` function be
authenticated and reduced to a privacy-safe semantic boundary before another
runtime experiment?

## Inputs and method

**Confirmed:** the explicitly supplied stock image is 37,157,144 bytes with
SHA-256 `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
The explicitly supplied Address Library file is 795,129 bytes with SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`.
`tools/get_land_texture_static_ir.py` authenticates both through bounded
owner/read-only no-follow descriptors. The Address Library mapping is
`13348 -> 0x1A0450` and adjacent `13349 -> 0x1A05C0`; PE `.pdata` has one
covering interval `0x1A0450..0x1A05AD` (349 bytes), interval SHA-256
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`.

The ABI/source pin is CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a`, declaration
`include/RE/T/TES.h:67-76`, relocation implementation
`src/RE/T/TES.cpp:118-123`. Existing bounded Address Library/PE/decoder tools
are source-pinned by the canonical JSON spec.

## Result

**Confirmed:** two analyzer invocations are deterministic and the canonical
spec/validator rejects unknown, duplicate, mutated, overlapping, gapped,
out-of-interval, unsupported, and unexpected-effect records. Authenticated GNU
objdump is held by exact root-owned identity and executes against a sealed
memfd containing the authenticated image; the sealed input is revalidated
after the child exits. Its bounded listing starts with an
undecodable instruction before CFG analysis; the emitted IR is opaque with
zero instructions, calls, memory effects, predicates, and return states. This
is an instruction-decoder limitation, not a claim about executable encoding or
runtime behavior.

**Confirmed:** the evaluator emits `selection=not-admitted` and
`production_integration=false`. The v7 content bridge is retained only for
provenance: it accepts K0/K1/K2 labels after the observed anonymous nested,
other-pointer, zero-form-ID, no-source gate and refuses controlled pointers,
empty, other, or invalid content. It never selects a texture or acts as a
sampler.

## Interpretation and next question

**Conclusion:** the function boundary is authenticated, but no selector rule
is proven. **Unknown:** actual control flow, field ownership, coordinate
transform, neighbor/helper calls, interpolation, weighting, ties, anonymous
content/source, and general modlist behavior. The next smallest decisive
milestone is a newly reviewed decoder capable of recovering instruction
boundaries in this exact window; only then can the first unresolved helper be
ranked from direct evidence.
No run-03 repetition or runtime launch is justified by this result.

All generated/private inputs remain outside tracking; no executable bytes,
Address Library records, raw disassembly, proprietary assets, or private paths
are published.
