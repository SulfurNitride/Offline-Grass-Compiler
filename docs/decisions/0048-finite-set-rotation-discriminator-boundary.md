# ADR-0048: Keep finite SetRotation discrimination aggregate and fail-closed

Date: 2026-08-23

Status: Accepted for the development oracle only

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
resolve to RVAs `0x193B300`, `0x193AF40`, and `0x193B310`, but no authenticated
data windows for those targets are retained in the inspected logs. Their
values and constant associations remain Unknown. The helper does not set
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
