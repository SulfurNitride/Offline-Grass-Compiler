# ADR-0007: Use a strict, lossless CGID codec

- Status: Accepted
- Date: 2026-08-17

## Context

The exact CGID framing is known, but one patch auxiliary field's semantic
purpose remains unknown and an external release contains accidentally
concatenated documents. Approximating fields or accepting trailing data would
hide incompatible output.

## Decision

The core decoder consumes exactly one complete document, rejects trailing and
truncated bytes, preserves the raw patch auxiliary and arbitrary nonzero
halfword stride, and reports offsets on failure. Encoding operates on semantic
types/patches while reproducing preserved bytes exactly. Diagnostic recovery of
concatenated documents remains separate from production decoding.

## Consequences

- Read/modify/write tooling does not erase unknown-but-required data.
- Corrupt concatenated caches are visible rather than silently normalized.
- The compiler may emit only fields it can calculate from confirmed rules.
- Output-size estimation becomes exact once placement supplies type, patch, and
  instance counts.
