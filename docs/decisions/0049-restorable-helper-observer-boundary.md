# ADR-0049: Keep the helper observer isolated until transactional proof

Date: 2026-08-23

Status: Accepted for development work only

## Decision

Schema 20 may retain bounded helper entry/exit observations, but no ABI,
arithmetic routine, provider, collision path, or CGID behavior is promoted.
The observer must bind the exact SetRotation call/helper identity, observe only
the real helper entry and verified post-call site, and require a safely read
return address of `0xBE6603`. It must use fixed-capacity caller-owned state,
transactional patching with quiescence/IP safety, and exact restoration before
declaring evidence. Direct guessed helper calls and copied relative/RIP-relative
instructions are prohibited.

## Rationale

Through-path matrix output does not establish helper register ownership. A
failed hook installation or restore is not evidence, and a live cave must not
retain a stack callback pointer. Public schema therefore records only bounded
normalized roles and numeric bits; raw contexts and code windows remain
private. Exact-three runtime agreement is necessary but insufficient for
arithmetic promotion without independently decisive ownership and candidate
separation.

## Current status

**Confirmed:** schema/contract parity and focused malformed-field gates.
**Confirmed:** The pinned Windows Release build completes with the observer
patch-range lifetime fix. A private window-only diagnostic also confirms the
helper entry's relocation boundary is blocked by a RIP-relative displaced
instruction, while the post-call site has a safe 7-byte boundary. The failed
ABI attempt is non-evidence. **Unknown:** safe quiescence under thread
creation, accepted runtime captures, ABI ownership, and arithmetic attribution.
Do not weaken relocation validation. Any return-hook/thunk alternative is a
new **Hypothesis** requiring review before implementation or runtime launch.

Implementation references: `src/CollisionProbe.cpp:68-111,459-642,3143-3180,3703-3759`,
`src/RestorableContextHook.h:23-51,153-190,242-339`,
`src/RestorableContextHook.cpp:981-1055,1098-1172,1322-1348`,
`src/CollisionProbeContract.h:424-456`,
`src/CollisionProbeContract.cpp:632-975`,
`tools/summarize_collision_capture.py:647-748`, and
`tests/CollisionProbeContractTests.cpp:398-458`.
