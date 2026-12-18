# ADR-0103: sealed-input Zydis boundary for GetLandTexture recovery

Date: 2026-08-31

## Status

Accepted for the F-282 offline structural milestone and F-282A boundary
repair. Production integration is explicitly false.

## Decision

Use a small project-owned native helper linked to pinned Zydis 4.1.1 for the
single authenticated 349-byte function interval. The Python supervisor must
authenticate the image, Address Library mapping, `.pdata` interval, and hash;
copy only that interval to a sealed memfd; authenticate and hold the helper
executable; and pass only inherited descriptors with bounded output and
timeout. The native production descriptor boundary independently computes
SHA-256 over the exact sealed bytes and requires the digest to match the
canonical interval identity before decoding. The native decoder uses
`ZydisDecoderDecodeFull` in 64-bit mode and reports normalized reachable CFG
facts or a bounded refusal. Its unbound `Decode` API is test-only for
project-authored vectors. It never accepts an arbitrary input path or emits
raw instruction bytes/operands.

## Rationale

The prior F-281 objdump path identified an undecodable listing but could not
recover boundaries. Zydis provides a separate pinned decoder contract and
precise failure offset. Keeping the helper descriptor-only prevents a caller
pathname replacement from changing bytes after authentication and makes a
future complete CFG auditable. The evaluator remains fail-closed because a
structural model alone does not prove selector/helper semantics.

## Consequences and limits

The real interval currently refuses at offset `4` with `decode-failed`; no CFG
or direct helper target is admitted. This is **Confirmed** static evidence,
not a runtime result. The authenticated on-disk interval is not a valid
contiguous x64 function body at offset `4`; this is not classified as a Zydis
coverage bug. **Unknown:** whether the discrepancy is an on-disk/loaded-code
representation gap, DRM/packing/transformation, or unresolved Address Library
meaning. An on-disk-to-loaded-code correspondence audit is the next bounded
action only after independent review; it has not started. Coordinate
transforms, neighbor lookup, interpolation, weighting, ties, anonymous
texture content, and production LAND selection remain **Unknown**. Generated
helper binaries stay outside tracking.
