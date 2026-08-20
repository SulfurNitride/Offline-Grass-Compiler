# ADR-0008: Validate CGID bytes before atomic delivery

- Status: Accepted
- Date: 2026-08-17

## Context

Writing directly to a final path could expose a truncated or semantically
unexpected cache and could destroy the user's last known artifact before its
replacement is validated.

## Decision

Stage encoded bytes in an exclusively created sibling file. Flush, close,
reread, compare all bytes, strictly decode to EOF, verify `MeasureCgid`,
re-encode byte-for-byte, and compare with an independent encoding of the
expected semantic document before atomic publication.

Creation without overwrite is the default. Replacement requires an explicit
mode and a regular existing destination. Unsafe filename forms and non-regular
destinations are rejected, and staged paths are cleaned on failure.

## Consequences

- A final name denotes a complete, structurally and byte-exactly checked file.
- Callers cannot accidentally overwrite an existing cache through the default
  API.
- This guarantees delivery integrity, not engine-accurate placement or
  crash-durable directory metadata.
