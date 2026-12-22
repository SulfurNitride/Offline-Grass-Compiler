# ADR-0048: Keep finite SetRotation discrimination aggregate and fail-closed

Date: 2026-08-23

Status: Accepted for the development oracle only

## 2026-08-26 schema-22 corpus-bounded admission

The exact schema-22 four-role set now closes the declared development-oracle
gates: authenticated static/adapter/layout roles, exact constants/MXCSR,
unique candidate rejection, and the observed caller-local range group. The
diagnostic evaluator is admissible only for exact membership in the thirteen
captured inputs, under scope `schema22-exact-13-corpus-only`. This is not a
general safe-domain, native ownership, complete SetRotation, or production
collision/CGID claim. The evaluator remains disconnected from all production
paths.

## 2026-08-26 provenance and numeric hardening correction

The normalize-first competitors use an integer-rational binary32 reference:
each operation rounds to nearest-even by comparing the exact remainder with
half the denominator, including the even-lower/even-upper midpoint rule. The
offline tests cover adjacent and halfway representable values, signed zero,
finite normal limits, and explicit refusal for nonfinite, nonzero-subnormal,
overflow, and division-by-zero states. No host float64/libm or FMA behavior is
used as an exactness claim.

The adapter/layout path authenticates the retained historical log and closed
manifest through held descriptors, and derives field offsets from five exact
CommonLib header hashes. It no longer emits a checkout-commit label as
evidence. Decoder bytes are held in a sealed descriptor with bounded output
streaming. These changes harden provenance only; source/workspace native
non-alias, general ownership, and production semantics remain Unknown, and
the evaluator stays refused.

## 2026-08-26 adapter and normalize-first follow-up

The candidate inventory is now closed with an explicit integer-significand
binary32 normalize-first model and its transposed layout variant. Both use
per-operation nearest-even rounding and fail closed for non-finite,
nonzero-subnormal, or overflow states. On the approved three-run corpus they
miss `80/80/80` and `91/91/91` lanes respectively; the remaining named
alternatives also have stable nonzero mismatches. The inventory therefore
reports a unique canonical candidate for this corpus.

The retained adapter windows are authenticated separately through
`tools/analyze_set_rotation_adapter.py`. Their normalized register roles join
the pinned implementation and the project capture source for a bounded
source/layout-controlled attribution. This does not establish general
`hkpMotion` ownership or source/workspace pointer non-alias. The diagnostic
evaluator remains refused until that boundary is independently closed. No
candidate or adapter result is wired to production collision, provider,
compile-plan, CGID, or CLI code.

## 2026-08-26 bounded ownership/uniqueness follow-up

The current offline admission tool adds a structured path-local provenance
check over the authenticated 37-entry caller and 40-entry helper windows. It
checks the controlled `RDX` input, `RCX=R8` helper workspace argument, helper
stores at `0/16/32`, and post-call non-overwrite. It intentionally leaves
source/workspace non-alias, adapter entry ownership, and external motion-object
capture attribution **Unknown**; a local workspace proof is not an external
`hkpMotion` ownership proof.

The competitor inventory is now closed at the reporting layer: canonical,
transpose/layout, lane, constant-slot, arithmetic-tree, MOVHLPS, SHUFPS, and
sign-mask alternatives are compared across all three records and each has a
stable mismatch. At this historical checkpoint normalize-first remained
explicitly unsupported because its safe exact binary32 model was not
authenticated; the exact-reference correction above supersedes that wording.
Unsupported semantics did not count as rejection at that checkpoint, so
promotion remained refused. No candidate output is wired to provider,
collision, compile-plan, CGID, or CLI code.

## Context

Schema 19 expands the through-path observer from six to 13 fixed binary32
inputs. The exact SetRotation call and helper identity are already proven for
the pinned runtime, but the helper ABI and ownership of matrix subterms are
not. A diverse corpus alone cannot establish those missing facts.

## Decision

Retain only normalized input/output bits and bounded provenance. Compare named
clean-room aggregate candidates explicitly: separate-rounded conventional
diagonal order, normalize-first diagonal order, transposed order, and
normalize-first transposed order. Record candidate mismatch counts against
the 13-sample, 156-lane output corpus, including sample 1/lane 3
separate-rounded 00000000 versus observed BF7FFFFF and sample 5/lane 0
normalize-first 3E2FD6A0 versus observed 3E3851EA, but do not retain a
candidate routine.

Promotion would require either a restorable helper-entry/exit observer that
proves input/output ownership, or a complete static proof of the helper
operation sequence, plus exact agreement over a declared safe domain and
rejection of competing associations. The current through-path experiment
meets neither criterion. It therefore remains development-only and is not
wired to provider, collision, CGID, or generator code.

## 2026-08-25 initial static promotion audit (historical)

The bounded audit confirms that the existing evidence still does not satisfy
either promotion route. The helper range/control-flow closure is established
for the pinned image and fixture, but through-path matrix output does not prove
helper input/output ownership, SIMD association, operation order, branches,
normalization, MXCSR/FTZ/DAZ preconditions, or a generalized domain. The
schema-20 observer has no accepted runtime record and its current admission
gate rejects before mutation. Keep the promotion refusal and all production
provider/collision/CGID boundaries unchanged. The next decisive evidence is a
separately reviewed fixture-first entry/exit observation with exact state
ownership and restoration, or a complete static instruction/caller proof.

## 2026-08-25 private-window correction

The initial same-day audit did not inspect three existing ignored in-process
window logs. A bounded parser now verifies the helper's 151-byte digest
`09a507b67561a76f83815fdf53360b53f146490704dc2b3737cf5ca1c4c41885` and the
139-byte SetRotation implementation digest
`6d073f4fd0ecf1691f73a7e1bff4d78bd5581ca1bca6c928a5fddc4ed4c2dc54` at the
target window's `+0x20` offset in all available logs. Private x86-64 decoding
covers every byte: 40 helper instructions and 37 implementation instructions,
with the expected direct call at `0xBE65FE` and post-call boundary
`0xBE6603`. This confirms path-local `RCX` workspace/`RDX` source ownership
and the three-column helper output stores, but not a generalized external ABI.

Promotion remains refused. The helper's three RIP-relative 16-byte operands
resolve to RVAs `0x193B300`, `0x193AF40`, and `0x193B310`. At this pre-schema-21
checkpoint no authenticated data windows for those targets were retained in
the inspected logs; later schema-21 evidence authenticated the ordered
same-image operands privately. Their mathematical constant associations
remain Unknown. The helper does not set
MXCSR, and no accepted state sample establishes FTZ/DAZ, rounding, exception,
or safe-domain preconditions. No arithmetic candidate or production/provider/
collision/CGID wiring is added. The smallest static follow-up is a same-image
authenticated read-only capture of those three aligned constants plus the
state/entry evidence needed to establish MXCSR preconditions.

## Consequences

The seven reviewed extensions cover sign, negative-W, W=0, layout, and norm
regimes without claiming native branches or a normalization precondition.
Pine05 retains experiment fields absent. Future work must preserve common
identity baselines, exact restoration, bounded finite inputs, and the
schema-19 C++/Python corpus parity.

Implementation references are pinned to the source at
src/CollisionProbeContract.h:13-53,
src/CollisionProbe.cpp:2414-2517,
src/CollisionProbeContract.cpp:753-834,
tools/summarize_collision_capture.py:19-45,509-586, and
tests/CollisionProbeContractTests.cpp:366-550.
