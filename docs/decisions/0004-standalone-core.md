# ADR-0004: Small standalone C++ core

- Status: Accepted
- Date: 2026-08-16

## Context

The shipping compiler must process arbitrary modlists quickly without Skyrim,
NGIO, SKSE, Address Library, Proton, or Gamescope. Runtime capture has now
established enough plugin and packed-instance semantics to begin replacement
code. Calling engine functions from a hidden Skyrim process would retain the
launch cost, runtime fragility, and serialization bottlenecks the product exists
to remove.

## Decision

Implement the production path as a portable C++20 library with small, testable
decoders and generators. The first dependency is zlib for Bethesda compressed
records. Game files are inputs only; no game code is linked or invoked.

GrassOracle remains a bounded development oracle. Its captures become regression
fixtures and behavioral specifications, never a runtime backend. Cell generation
will be designed for independent parallel work where boundary and RNG evidence
permits it; project builds remain capped at exactly four jobs.

## Consequences

- Plugin indexing, record decoding, terrain sampling, placement, collision, and
  CGID writing can be benchmarked and tested independently.
- Unsupported records or assets must fail explicitly rather than falling back to
  Skyrim.
- zlib becomes a production dependency unless a future design replaces it.
- Load-order resolution, asset precedence, RNG, texture weighting, collision, and
  CGID serialization remain necessary before the tool is a usable replacement.
