# Experiment F-283: on-disk PE correspondence audit (2026-08-31)

Status: bounded offline static audit; no runtime was launched.

## 2026-10-09 follow-up

**Confirmed:** wrapper encryption, rather than ordinary PE section mapping
or base relocation, explains the original representation. A private derived
image now supports REA/Ghidra analysis and matches 29 retained captured
ranges; GetLandTexture itself still lacks a fresh loaded-byte attestation.
See the [report](../research/rea-skyrim-static-recovery.md). This supersedes
the recovery next step while preserving every original-input result below.

## Question

Can ordinary PE32+ section mapping or the x64 base-relocation directory
explain why the authenticated on-disk `TES::GetLandTexture` interval fails
x64 decoding at offset `4`?

## Contract and method

**Confirmed:** `tools/get_land_texture_pe_correspondence.py` reuses the
F-281 authenticated, bounded image/Address Library reader and the existing
`.pdata` checker. It parses only the PE headers, section table, selected
loader directories, and the exact target interval. It does not allocate a
full loaded image or emit section names, bytes, operands, pointers, paths, or
relocation addresses. The target is bound to Address Library ID `13348`, RVA
`0x1A0450`, adjacent ID `13349`/RVA `0x1A05C0`, and the one `.pdata` interval
`0x1A0450..0x1A05AD` (349 bytes).

The section mapper admits exactly one header or section mapping, requires the
target to be raw-backed, and compares SHA-256 digests of the raw and
preferred-base mapped interval. The relocation parser admits only x64
`ABSOLUTE` and `DIR64` records, bounds every block and patch span, and counts
only whether a patch intersects the target. Import, base-relocation,
load-config, IAT, and delay-import directory ranges are inventoried as a
bounded scope check. This is not a claim about live loaded memory or other
loader/self-modification mechanisms.

## Result

**Confirmed (explicit authenticated inputs, process-free):** the target is
raw-backed in PE section index `0`, with raw offset `1701968`. Preferred-base
section mapping produces the same interval digest
`5ae6d9a94760dc218c98c2029709029048d4e8badd062f5eddde21bb6bfb2c3e`; the
mapped interval has zero zero-fill bytes. The base-relocation directory has
`967` blocks and `169714` entries (`169254` `DIR64`, `460` `ABSOLUTE`), with
zero patches intersecting the target. None of the five inventoried standard
loader directories overlaps the target. Two complete analyzer outputs and
the canonical spec are byte-identical.

The canonical conclusion is
`standard-section-mapping-preserves-interval`. Within the explicitly scoped
ordinary section-mapping and base-relocation audit, nonpreferred-base
relocations cannot explain a changed target interval. This is **Confirmed**
static correspondence evidence only; it does not establish the bytes seen
in a live module.

## Limits and next question

**Unknown:** whether the discrepancy is an on-disk versus loaded-code
representation gap, DRM/packing/transformation, an Address Library/runtime
correspondence issue, or another loader/self-modification mechanism. The
retained run-02 evidence has no qualifying loaded-module/RVA byte attestation
for this question, and no private log was copied or altered. The analyzer's
scope does not prove that all loader writes are absent.

Selection remains `not-admitted` and production integration remains false.
No run-03 or runtime retry is justified. The smallest next action is a newly
reviewed, minimal loaded-code byte attestation with exact module identity,
target RVA, and bounded interval digest outputs; it must be independently
reviewed before execution and is not authorized or performed here.

