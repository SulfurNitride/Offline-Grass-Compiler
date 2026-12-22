# ADR-0055: Structured large-reference validation refusal

Date: 2026-08-24

## Status

Accepted for development version 0.3.66/schema 20. This decision adds a
diagnostic failure contract without changing the admission contract or
authorizing live map traversal.

The first controlled stock run using this contract returned one validated
`full-plugin-count-mismatch` refusal (expected 2, observed 5) with status 3.
This confirms observability of that gate only; it does not promote admission,
map stability, or merge behavior.

## Decision

Normal `kDataLoaded` validation failures emit one schema-1
`large-ref-merge-refusal` record with `status=blocked`, the fixed runtime and
phase, a closed reason, and only identities/details already validated at that
gate. Count and index details are bounded and reason-specific. The existing
`large-ref-merge-admission` event remains the only event that reaches the
map-stability-unproven blocked path; refusal records are never treated as
admission or map evidence.

The identity shape is closed: `environment-runtime-identity` omits all five
identity keys, while every other structured refusal requires the complete
runtime/hash/case/worldspace identity set. Allocation and unknown-exception
paths retain literal fallback diagnostics and are not structured refusal
reasons.

The runner uses a separate strict validator and held descriptor. Exactly one
refusal produces `refusal.jsonl` plus deterministic valid non-success
`RefusalSummary.json`, fsyncs and re-attests the summary and refusal directory
entries after summary creation, preserves raw diagnostics, and exits promptly
with status 3. It does not write
the successful admission `Summary.json`. Duplicate, mixed, malformed,
forbidden map/ready, identity, and unknown-field records fail closed.

Structured event construction occurs only inside the existing `noexcept`
normal/catch boundary. Allocation/unknown exception paths retain the literal
`OutputDebugStringA` fallback and do not attempt to allocate an error record.
No runtime evidence is claimed by this decision.

## 0.3.67 follow-on constraint

The refusal observation showed five full plugins, and the approved stock
admission run confirmed the canonical base-master sequence
`Skyrim.esm`, `Update.esm`, `Dawnguard.esm`, `HearthFires.esm`,
`Dragonborn.esm`. The run returned status 1 because cleanup did not prove
zero exact-prefix ownership; this does not affect the event's order evidence.
The runner still hashes Skyrim.esm only in `target_input_sha256`; no combined
master attestation is implied. Fixture A/B sibling handling remains separate.
