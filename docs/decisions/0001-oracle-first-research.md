# ADR-0001: Oracle-first reverse engineering

- Status: Accepted
- Date: 2026-08-16

## Context

NGIO exposes where it invokes and modifies Skyrim behavior, but it does not
implement Skyrim's base candidate generation. A broad static reverse-engineering
effort would create a large amount of assembly analysis without first knowing
which behaviors materially affect cache compatibility.

## Decision

Build a controlled runtime oracle before implementing the offline generator.

The oracle will capture already-generated candidates at NGIO's acceptance hook,
the relevant input records/settings, and the final decision. Fixture cells will
vary one input at a time. Static analysis will then explain observations and fill
specific gaps.

The oracle is a development instrument only. The shipped compiler will not need
NGIO or Skyrim during generation.

## Consequences

- Research is driven by reproducible differences rather than intuition.
- Clean-room replacement code can be specified from observed behavior and public
  record formats rather than copied game code.
- A local licensed Skyrim installation is required for oracle collection.
- The first milestone produces documentation and captures, not user-facing CGIDs.

