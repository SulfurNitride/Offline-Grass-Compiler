# ADR 0115: derived static image evidence

Date: 2026-10-09. Status: accepted for research.

## Context

The byte-pinned Steam Skyrim image has an encrypted code section. Earlier
decoders correctly rejected the original GetLandTexture interval. An
execution-free recovery now reproduces 29 retained runtime code windows
exactly and permits REA/Ghidra analysis. See
[the evidence report](../research/rea-skyrim-static-recovery.md).

## Decision

Keep the original immutable. A derived private PE may substitute only the
validated code-section span for static analysis, preserving the original
entrypoint and every other byte. Do not execute or distribute that copy.

[ADR-0118](0118-bounded-instruction-emulation-evidence.md) later adds isolated,
bounded instruction emulation with synthetic state as a separate research
mode. It does not permit launching the derived PE as an application or
treating an emulator result as captured game state.

Bind every finding to original and derived SHA-256 identities, the recovery
method and pinned upstream source, the analysis provider/profile, exact
RVAs and REA Evidence IDs. Retain complete raw evidence privately. A tool's
shipped-artifact authority describes the supplied derived file; it does not
turn the file into an original image or a runtime observation.

Separate three claims: bytes correspond to particular captured ranges;
instructions/branches are established in the derived static image; a
particular runtime input traverses those branches. None implies the next
without evidence.

Keep historical encrypted-input decoder results intact. Do not change their
canonical hashes/specifications to admit derived bytes under the old identity.
Record the new representation as a distinct research input.

## Consequences

Static tracing can proceed without another game launch. GetLandTexture cache
state is now a required experimental variable. Its selector and the grass
parameter builder remain distinct algorithms.

The compiler's empty, NoGrass and unresolved-LTEX publication gates,
duplicate-destination refusal and collision-publication restriction remain.
Changing these policies requires the relevant branch/input/output evidence,
not merely successful decompilation. This decision introduces no new runtime
launcher or production compiler dependency.
