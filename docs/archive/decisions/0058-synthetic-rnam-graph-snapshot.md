# ADR-0058: Synthetic RNAM graph snapshot and decoder

- **Date:** 2026-08-24
- **Status:** Accepted for the diagnostic synthetic fixture boundary only

## Decision

Add a separate schema-2 Python graph fixture and CLI mode rather than changing
the approved schema-1 sentinel transport or production runtime capture. The
fixture publishes a project-owned non-contiguous x86-64 image shaped by the
pinned CommonLib `BGSLargeRefData`/`BSTHashMap` declarations. Rendezvous
contains only authenticated identity and root metadata; under one freeze the
helper discovers sentinel, entry, and count-prefix/payload ranges by bounded
remote pointer reads. The helper reuses the existing descriptor-relative
cgroup lease, single freeze, bounded `process_vm_readv`, thaw, and manager
recovery guarantees. All pointer chasing is limited by explicit
aggregate/capacity/entry/FormID/section/JSON budgets.

The decoder validates map headers, CRC home buckets, finite chains, physical
iterator occupancy, and count-prefixed FormID arrays. It retains raw iteration
order and constructs the existing `large-ref-merge-capture` semantic record,
which is validated by `tools/summarize_large_ref_runtime_capture.py`. Immutable
exclusive artifacts bind the operation and section hashes plus an exact
concatenated private no-follow `graph-snapshot.bin`. Acceptance reopens,
re-stats, re-hashes, validates descriptor offsets/ranges, reconstructs and
re-decodes the image, and reruns the semantic validator before thaw/recovery
is accepted. The harness reserves `graph-harness.json` before launch and
publishes it exactly once only after cleanup; it reopens/re-stats/re-hashes the
report and validates operation identity, nested result/recovery/accepted
evidence, exact final unit states, and cleanup errors. Graph manager recovery
is tested by invoking `graph_recovery_main_from_env()` itself across refusal,
mutation, thaw, and already-thawed paths.

## Rationale

The milestone needs a multi-range pointer graph to exercise the exact future
capture shape without silently reinterpreting schema-1 or claiming native map
semantics. A separate schema makes the diagnostic boundary explicit and keeps
the approved sentinel regressions stable. Canonical semantic content is kept
separate from ASLR-specific raw section addresses and physical iterator order.
The existing validator's canonical view retains iteration markers for
provenance, so the graph artifact additionally binds a content-only canonical
digest for equivalent order fixtures.

## Evidence and limits

CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` supplies the
layout evidence at `include/RE/T/TESWorldSpace.h:55-112` and
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765`. This declaration evidence
does not prove live allocator ownership, lock lifetime, map synchronization,
runtime merge/filter policy, CELL attachment, collision membership, CGID, or
grass behavior. The exact padding-zero and array-section framing checks are
synthetic assumptions that fail closed. Applicability to Skyrim/Wine remains
**Inference/Unknown**.

Implementation is `tools/rnam_graph_snapshot.py`, graph recovery dispatch is
`scripts/rnam-graph-thaw-recovery.py`, schema-1 recovery remains
`scripts/rnam-freeze-thaw-recovery.py`, the shell entry point is
`scripts/run-rnam-graph-snapshot.sh`, and focused adversarial coverage is
`tests/test_rnam_graph_snapshot.py`. No `src/LargeReferenceRuntimeCapture.cpp`
or production acceptance gate is changed.

Final17 harmless evidence after the report/recovery edits is recorded in
`docs/build-report.md` and `docs/RESEARCH_LOG.md`; final12/final13/final14/final15/final16 roots are
superseded historical evidence. The current focused run is 41/41 and full
discovery is 260 collected (259 passed, one opt-in skip).
