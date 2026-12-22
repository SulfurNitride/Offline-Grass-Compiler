# ADR-0006: Finish the standalone CLI before the GUI

- Status: Accepted
- Date: 2026-08-17

## Context

The intended product needs a simple GUI with progress, ETA, output-size status,
worldspaces, and cells. Candidate constraints, collision, and CGID framing are
not complete, so a GUI cannot yet represent a truthful compilation run.

## Decision

The standalone C++ CLI is the product boundary and is completed first. Long
operations emit newline-delimited JSON events containing stage, completed and
total work, ETA inputs, current worldspace/cell, and optional output-byte
estimates. Every event carries an integer schema version, and the start event
identifies the compiler version. Unknown values are encoded as `null` with an
explanatory status.

The later GUI is a thin client over this interface. It must not duplicate
placement logic, invent progress, or estimate cache size before the CLI has
enough evidence to calculate it.

## Consequences

- CLI behavior is testable and usable without a desktop environment.
- Automation and the GUI observe the same real job state.
- GUI work cannot distract from unresolved accuracy boundaries.
- The NDJSON schema will need compatibility discipline once publicly released.

The currently implemented diagnostic fields are cataloged in the
[schema 1 reference](../../research/cli-event-schema.md).
