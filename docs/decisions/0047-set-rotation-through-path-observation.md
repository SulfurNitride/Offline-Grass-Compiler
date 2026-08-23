# ADR-0047: Observe the quaternion helper through the verified SetRotation path

Date: 2026-08-23

Status: Accepted for the development oracle only

## Context

The pinned Skyrim 1.6.1170 SetRotation implementation range
`[0xBE65D0,0xBE665B)` contains the direct call at `0xBE65FE` to helper RVA
`0xA89B70`. The existing unwind and reachable-flow checks establish that
identity and the helper range, but they do not establish a callable helper ABI,
register ownership, or instruction-level matrix arithmetic.

## Decision

The schema-18 experiment calls only the already verified SetRotation vtable
target with a fixed six-input binary32 corpus. It records the input quaternion
bits, all four lanes of each of the three `hkMatrix3` columns (12 bits per
sample), translation bits observed after each call, and complete original and
restored matrix snapshots. It resets to identity before each input and
restores the original quaternion unconditionally after the corpus. The
observer rejects a changed unattached-body/shape/translation invariant or any
non-exact restoration.

The public record labels this provenance
`verified-set-rotation-output`. It does not label the output as a direct helper
ABI observation. The helper ABI, SIMD association, normalization, operation
ordering, and general quaternion domain therefore remain **Unknown**. No
standalone arithmetic provider or production collision/CGID behavior is wired
from this experiment.

A private clean-room comparison fits all `216/216` declared output lanes across
the final three processes; conventional diagonal ordering misses 9 lanes and
normalize-first misses 96, with nonzero W/padded lanes observed. This is a
bounded through-path fit (**Inference** about any formula), not helper
attribution, and no candidate is retained or promoted.

## Consequences

The experiment is available only through the isolated runner's explicit
`--capture-motion-set-rotation-experiment` option and is pinned to the pine04
fixture. Raw runtime bytes remain private and ignored. A future direct helper
ABI probe requires a separately proven, restorable observation mechanism; a
guessed function-pointer call or unsafe hook is not an acceptable substitute.

The pre-existing call-site/range/helper identity is pinned to commit
`dd3b172`. The schema-18 implementation references are
`src/CollisionProbe.cpp:2295-2517`,
`src/CollisionProbeContract.h:13-36,368-388`,
`src/CollisionProbeContract.cpp:753-834,1490-1570,1820-1858`, and
`tools/summarize_collision_capture.py:19-35,387-416,509-586,1737-1760`;
focused tests are `tests/CollisionProbeContractTests.cpp:366-455` and
`tests/test_summarize_collision_capture.py:453-661`.
