# ADR-0012: Parse only the exact SSE grass geometry seam

- Status: Accepted
- Date: 2026-08-17

## Context

Logical CGID assembly needs only the selected grass mesh's triangle and vertex
counts. A general-purpose NIF object model would add a large dependency and a
much broader malformed-input surface before the compiler needs vertex or
collision data.

## Decision

The standalone core owns a small clean-room parser for canonical little-endian
Skyrim Special Edition NIF `20.2.0.7`, user `12`, stream `100`. It follows exact
block-zero `NiNode` or serialization-identical `BSFadeNode` `childRefs[0]`,
accepts only the four inline
`BSTriShape`-derived serialized types supported by the pinned source evidence,
and returns only type, child index, triangle count, and vertex count.

The parser uses the block table to skip every non-selected block and fails
closed on unsupported versions, roots, geometry types, inconsistent sizes,
empty geometry, or malformed framing. It does not search the scene graph,
guess legacy geometry layouts, link Nifly, or expose partially trusted counts.

## Consequences

Loose and BSA asset providers can now feed identical byte spans into one small
metadata seam without coupling asset priority to NIF interpretation. Later
collision or LOD work must use a separate richer adapter rather than silently
expanding this count-only API. The stock Skyrim-plus-Update corpus is fully
covered by the accepted `BSFadeNode`/`BSTriShape` path. Other modlists remain
fail-closed when they use an unproven root or geometry layout.
