# Synthetic RNAM graph snapshot and decoder

## Question

Can the approved same-UID freeze/read/thaw transport safely exercise a bounded,
non-contiguous pointer graph with the exact pinned `BGSLargeRefData` and
`BSTHashMap` shapes, while preserving raw iterator order and feeding the
existing runtime-map validator?

## Boundary

This experiment is diagnostic and synthetic only. It launches no Skyrim,
Proton, Wine, Gamescope, modlist, game binary, Address Library, or proprietary
asset. It does not change `src/LargeReferenceRuntimeCapture.cpp`, clear
`map-stability-unproven`, attach CELLs, classify collision, emit CGID, or
generate grass.

## Pinned layout evidence

**Confirmed:** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` pins `CellID` as two int16 values
in `include/RE/T/TESWorldSpace.h:55-112`, three `BGSLargeRefData` maps at
`+0x00/+0x30/+0x60`, and `sizeof(BGSLargeRefData)==0x90`. The same commit's
`include/RE/B/BSTHashMap.h:11-24,40-143,536-603,627-670,755-765` pins the
entry `next` pointer/`has_value` occupancy rule, physical iterator walk, CRC
home bucket, header field offsets `0x0c/0x10/0x14/0x18/0x28`, allocator entry
pointer, the `BSTHashMap` alias, and the `DE AD BE EF` chain sentinel.

**Inference:** A synthetic x86-64 byte image may safely use those declaration
offsets and pointer widths when every pointer is bounded to an authenticated
fixture section. Padding-zero and exact count-prefixed array section size are
synthetic fixture assumptions; the decoder rejects them rather than promoting
them to engine facts.

## Procedure and result

```text
python3 tools/rnam_graph_snapshot.py harness --scenario success --work-dir ROOT --order order-a
python3 tools/rnam_graph_snapshot.py harness --scenario success --work-dir ROOT --order order-b
python3 tools/rnam_graph_snapshot.py harness --scenario fail-after-freeze --work-dir ROOT
python3 tools/rnam_graph_snapshot.py harness --scenario forced-termination --work-dir ROOT
python3 tools/rnam_graph_snapshot.py harness --scenario pre-frozen --work-dir ROOT
```

Each success fixture creates 11 non-contiguous sections: one `0x90` root,
one four-byte sentinel, three entry arrays, and six count-prefixed FormID
arrays. Rendezvous publishes no child section manifest. The helper creates one
durable graph lease, freezes once, reads root first, derives the sentinel and
all child ranges by pointer chasing, and checks exact target
identity/membership/frozen state before and after every bounded read. Prefix
and payload reads are separately budgeted; each `process_vm_readv` primitive is
at most 64 KiB, then the helper thaws/recoveries through the manager boundary.

`graph-snapshot.bin` retains the exact concatenated discovered bytes as an
exclusive private no-follow file. `graph-artifact.json` binds operation
identity, root, every remote section, size/local offset/hash, aggregate
hash/size, raw file device/inode/size/hash, decode schema, and semantic hashes,
including a content-only canonical hash that removes raw iteration markers.
Acceptance reopens/re-stats/re-hashes the raw file, validates descriptor
contiguity/non-overlap, reconstructs sections, re-decodes, and reruns the
existing semantic validator. `graph-semantic.jsonl` is accepted by
`tools/summarize_large_ref_runtime_capture.py`; `graph-accepted.json` adds the
thaw and recovery receipt after exclusive artifact re-attestation. The order-A
and order-B content-only canonical hashes match while raw physical iterator
hashes differ; the validator's canonical hash retains iteration markers as
provenance and is therefore intentionally order-sensitive.

The harness reserves the actual `graph-harness.json` name before any
`systemd_run`, refuses regular/symlink/replacement-shaped pre-existing reports,
and publishes one exclusive report only after cleanup. It then reopens,
re-stats, re-hashes, and validates the report's operation identity, nested
result/recovery/accepted evidence, exact `not-found/inactive/dead` unit states,
and cleanup errors. Direct mocked tests call production
`graph_recovery_main_from_env()` for missing/forged/mutated lease, work/cgroup/
target identity, malformed pre-thaw, write/post-thaw failure, existing receipt,
and thaw/already-thawed paths.

Focused tests are in `tests/test_rnam_graph_snapshot.py` (41/41 combined with
the 22 schema-1 transport tests); full discovery is 260 collected (259 passed,
one opt-in skip). Fresh final17 live harmless success order-A/order-B,
declared failure, forced reader termination, and pre-frozen scenarios all
completed with exact cleanup in ignored roots after the final source edits.
Both success roots replayed through `read_graph_artifact` and passed the
existing semantic validator. No live game memory was read.

## Remaining unknowns

Whether a Wine/Skyrim process can be authenticated into this transport, whether
its allocator bytes and pointer graph are stable at a useful phase, and what
the engine's merge/filter/winner/attachment semantics are remain **Unknown**.
The next decisive experiment is a separately authorized harmless
non-proprietary target with equivalent ownership and layout evidence; this
synthetic fixture does not authorize a game launch.
