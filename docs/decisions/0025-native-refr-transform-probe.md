# ADR-0025: Bounded native REFR transform probe

Date: 2026-08-20

Revision: 2026-08-21 — conservative control-flow completeness, canonical
candidate aliases, explicit schema-1 partial import, and descriptor-backed
private runner hardening.

## Status

Accepted for an opt-in development-only capture boundary. No offline or CGID
behavior is promoted by this ADR.

## Decision

Keep native REFR transform observation separate from the default grass oracle
and collision-loader modes. The `refr-transform` mode must resolve only
Address Library ID 19753 for Skyrim 1.6.1170, verify RVA `0x2E8890`, derive the
exact loaded function interval with `RtlLookupFunctionEntry`, and fail closed
on absent, inconsistent, unreadable, or non-executable bounds. It may load the
controlled Riverwood fixture but may not mutate reference DATA or invoke a
user modlist.

Capture records contain only stable fixture/form identities, raw input/output
binary32 bits, normalized code-range RVAs, per-range control-flow completeness
flags, aggregate completeness flags, and hashes. The conservative classifier
fails partial for unsafe/truncated relative transfers and indirect/far
`FF /2`, `FF /3`, `FF /4`, or `FF /5` forms; false partial is preferred to
false complete.
Private raw bytes/logs remain under ignored `captures/private/`. A public
summary requires exactly three distinct fresh process tokens, identical
normalized semantics, complete direct-callee/control-flow evidence, and
explicit axis plus noncommuting observations. Candidate uniqueness is by the
canonical equivalence class `(order,signs,transpose) ~
(reverse(order),-signs,!transpose)`; aliases are reported rather than guessed.
The default schema-2 parser rejects schema 1. An explicit
`--legacy-schema-1-partial` path imports only the known archived schema-1 shape
in memory, forces `partial-code` and missing control-flow completeness, and
cannot satisfy the promotion gate.

The private runner quarantines its fresh runtime child under a randomized
name, revalidates identity before deletion, and leaves residue on detected
replacement. Adversarial same-UID concurrent namespace mutation is outside
the guarantee of the portable Python API.

## Consequences

The current normalized placement adapter remains diagnostic. REFR-to-NiAV/root,
world/CELL attachment, enable/parent behavior, body identity, and collision
transform composition need later independent fixtures and cannot be inferred
from this probe.
