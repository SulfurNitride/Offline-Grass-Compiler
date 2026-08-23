# ADR-0045: Bounded native motion SetRotation target

- Status: Accepted
- Date: 2026-08-23

## Context

ADR-0044 established that native `hkpMotion::SetRotation` reproduces the
pine04 motion matrix exactly, but the vtable target has no Windows unwind
entry. Treating it as either a complete implementation or a jump-only thunk
would be unsupported.

A private, fixed-size loaded-code diagnostic on the hash-pinned 1.6.1170
runtime showed two leaf adapters. The slot begins at RVA `0xB32870`, tail-jumps
to `0xBE65B0`, and that adapter tail-jumps to the unwind-described function at
`0xBE65D0`.

## Decision

Schema 16 admits only the two exact pinned adapter intervals
`[0xB32870,0xB3287F)` and `[0xBE65B0,0xBE65C2)`. Each interval must be readable
executable code, end immediately before `INT3`, pass complete Zydis reachable-
flow analysis, contain no call, and end in exactly one external direct tail
jump. The closure has a fixed eight-hop cap, cycle detection, checked address
arithmetic, and executable-module checks. The final destination must have one
valid runtime-function interval. Retain only normalized RVAs, sizes, and
SHA-256 digests in the capture schema; private diagnostic bytes remain ignored.

Keep this evidence development-only. It identifies the call chain but does
not promote the implementation's direct callee or any general quaternion
arithmetic to the standalone compiler.

## Consequences

- The slot is no longer mislabeled as either an unwind-described function or
  an instruction-zero thunk.
- Pine04 ready captures prove the exact two-adapter closure and final function
  identity reproducibly.
- The direct call at RVA `0xA89B70` inside the final function is the next
  bounded arithmetic target; its behavior remains Unknown.
