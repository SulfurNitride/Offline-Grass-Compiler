# ADR 0118: bounded instruction emulation as research evidence

Date: 2026-10-09. Status: accepted for research.

## Context

REA's recovered LAND coordinate query has integer truncation, binary32
distance ties and recursive quadrant selection that are easy to mistranslate
from pseudocode. The required loaded-data branch uses four bounded functions
and synthetic memory; evaluating it does not require launching Skyrim or
running a replacement game image. Full runtime probe availability remains a
separate question.

## Decision

Permit isolated x86-64 instruction emulation of explicitly identified function
ranges read from the private derived image, with fixed synthetic inputs and
an independent arithmetic reference. The emulator must identify the original
and derived images, its own version/package, input state, mapped memory,
allowed code ranges, entry ABI, floating-point controls and instruction budget.
Unknown calls, execution outside those ranges and unsupported inputs fail the
experiment rather than receiving guessed return values.

This extends [ADR-0115](0115-derived-static-image-evidence.md) with a distinct
evidence mode. Its prohibition on executing the derived PE as an application
remains: do not launch its entrypoint, satisfy its OS imports, or use it as a
replacement runtime. Instruction emulation runs in an isolated model with
synthetic LAND data, not in a live game process.

Report results as **Confirmed (instruction emulation)** within the specified
inputs/environment. Agreement with a separately written reference checks that
translation for the tested domain. It does not prove that live game state
supplies those inputs, that patches preserve the code, or that the emulator
implements every processor corner case. Keep **Confirmed (derived static)**,
**Confirmed (captured runtime)** and **Inference** separate.

Keep extracted instructions, derived bytes, PE mappings and complete traces
under ignored `captures/private/`. Public reports may contain algorithms,
synthetic examples, evidence identities and bounded comparison results.
The emulator remains a private research dependency, outside the compiler's
build and runtime dependency graph.

## Consequences

Boundary and recursion predictions can be checked against recovered
instructions while preserving the actual game-launch boundary. Runtime cache,
CELL/LAND admission, loaded texture provenance and native publication gates
still require their own evidence. This decision changes no production
selection or publication rule. The
[query experiment](../experiments/land-coordinate-query-emulation.md) records
the specific functions, controls and remaining limitations.
