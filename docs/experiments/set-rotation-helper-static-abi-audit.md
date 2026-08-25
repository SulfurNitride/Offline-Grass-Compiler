# SetRotation helper static ABI promotion audit

Date: 2026-08-25

## Question

Does the existing bounded Skyrim AE 1.6.1170 evidence for
`hkpMotion::SetRotation` helper RVA `0xA89B70`, range
`[0xA89B70,0xA89C07)`, call site `0xBE65FE`, and post-call site `0xBE6603`
establish a complete clean-room ABI, register-ownership, and operation-order
model that can be promoted under ADR-0048?

## Method and evidence boundary

This is a static/documentary audit of the existing schema-17 identity and
control-flow record, schema-18 six-input through-path corpus, schema-19
13-input discriminator corpus, schema-20 observer contract, and the existing
fail-closed observer implementation. No Skyrim, Wine, Proton, Gamescope, or
new private capture was run. Raw runtime bytes remain ignored private data and
are not reproduced here.

The helper identity and bounded reachable-flow closure are **Confirmed** for
the pinned Skyrim AE 1.6.1170 / pine04 evidence: the verified SetRotation
implementation has the direct call at `0xBE65FE`, the helper range is
`[0xA89B70,0xA89C07)`, and the prior Zydis closure reports no external calls or
tail jumps. The through-path observer also reproducibly captures all 12 matrix
lanes for each of 13 finite inputs, with exact restoration and the retained
pine04 invariants.

## Promotion-gate audit

| Gate | Existing result | Classification |
| --- | --- | --- |
| Complete helper range/control-flow closure | One bounded reachable range, no external calls/tail jumps | **Confirmed** for the pinned image/fixture only |
| Helper input/output register and memory ownership | No accepted helper entry/exit capture; through-path output is observed only after SetRotation | **Unknown** |
| SIMD lane association and operation order | Named through-path candidates remain distinguishable; separate-rounded diagonal matches 124/156 and normalize-first 84/156 lanes in schema 19 | **Unknown** |
| Branch/normalization behavior and safe domain | Finite corpus covers reviewed controls, but no helper-owned branch or normalization semantics are observed | **Unknown** |
| MXCSR/FTZ/DAZ preconditions | Schema-20 fields exist, but there is no accepted ABI sample and no proven helper-state dependency | **Unknown** |
| Exact helper model across all retained lanes | 216/216 is a bounded through-path comparison, not helper attribution; no ABI-owned operation sequence is established | **Unknown** |

The schema-20 observer does not close these gates. Its shared runtime gate
rejects before mutation because the generated context-cave frame lacks proven
unwind metadata, and the replacement observer has no accepted runtime record.
Its synthetic relocation and contract tests establish safety mechanics only.

## Result

**Confirmed:** the existing evidence is insufficient for the ADR-0048
promotion gate. No helper arithmetic, ABI/register contract, generalized
quaternion routine, provider, collision path, compile-plan path, or CGID path
is added or retained. This is a completed bounded audit, not a failed runtime
experiment.

The smallest decisive next step is a separately reviewed fixture-first
helper-entry/exit observation with proven restoration and ownership: accepted
entry and post-call samples for the declared corpus, complete GPR/XMM/MXCSR
records, zero rejection counters, exact motion/code restoration, and an
independent validator. A purely static promotion would instead require a
complete instruction-semantic disassembly plus caller/callee proof of every
operand owner, operation association, branch, state precondition, and supported
domain; the current public normalized evidence does not contain that proof.

## Reproducibility

Existing focused checks pass without source changes:

```text
./build/contract-check/CollisionProbeContractTests
./build/contract-check/CollisionProbeContractTests-debug
./build/contract-check/CollisionProbeContractTests-release
python3 -m unittest tests.test_summarize_collision_capture -q
```

The relevant current source hashes are recorded in the corresponding build
report entry. No tracked private/proprietary artifact changed.
