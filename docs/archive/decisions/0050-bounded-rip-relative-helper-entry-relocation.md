# ADR-0050: Bound RIP-relative helper-entry relocation

Date: 2026-08-23

Status: Accepted for development work only

## Decision

The reversible context observer may relocate only complete straight-line x64
instructions whose normal memory operand uses a single encoded signed disp32
RIP-relative field. The decoded plan must prove 64-bit addressing, no index,
no FS/GS segment, a unique physical displacement field, and an absolute target
with the complete memory operand byte range inside the caller-supplied audited
module. The cave copy may rewrite only that four-byte field; opcode, prefixes,
registers, length, and all other bytes stay
bit-for-bit identical.

The plan is fixed-capacity and concrete rather than a caller-supplied safety
boolean. `AnalyzeDisplacement` produces it, `BuildRelocatedCopy` applies it
only after the actual cave copy address is known, and `ValidatePreparedSite`
re-decodes the original and proves target equivalence and copied-byte identity;
the Windows cave checks the actual written bytes and flushes the full cave.
  Relative calls/branches/returns, non-NONE branch metadata, interrupt/UINTR,
  SGX/VTX transitions or system categories, IP/EIP-relative address-size or
  segment oddities, malformed metadata, outside-module targets, and
  unrepresentable new disp32 values fail closed before any patch write. To
  match the repository's conservative REFR CFG safety precedent
  (`RefrTransformControlFlow.cpp:112-139,366-376`), CET instructions are
  rejected except ENDBR32/64, and UD0/UD1/UD2, IRET/IRETD/IRETQ, RSM, and
  XBEGIN/XEND/XABORT are rejected explicitly even when decoder branch metadata
  is NONE.

## Rationale

The pinned helper entry contains a RIP-relative SIMD constant load before the
first useful patch boundary. Refusing every RIP-relative instruction leaves
the confirmed helper unobservable, while an unrestricted copied-instruction
cave would load from the wrong address. A displacement-only proof preserves
the helper's exact memory target without scratch registers, absolute expansion,
flag changes, or guessed ABI behavior.

## Evidence classification

**Confirmed:** Project-owned synthetic tests prove relocation-free copies,
positive/negative and multiple relocations, first-complete-boundary selection,
target bounds, operand-width bounds, disp32 overflow rejection, branch,
interrupt/UINTR, SGX/VTX rejection, CET non-ENDBR, UD2, XEND/XABORT,
IP/EIP-relative rejection, unsupported control-flow rejection, and
prepared-plan/copy tampering rejection. The policy also explicitly rejects
UD0/UD1, IRET/IRETD/IRETQ, RSM, and XBEGIN by mnemonic; those additional
enumerated forms are not claimed as separate synthetic fixtures here. The
Windows plugin
object compiles the same static validator and cave path.

**Hypothesis/Unknown:** The runtime helper's target bytes, ABI ownership,
constant association, and arithmetic remain unobserved. This ADR authorizes no
runtime launch, direct helper call, arithmetic provider, or production path.

Implementation references: the fixed-capacity relocation contract is declared
in `src/RestorableContextHook.h:261-288`; instruction/category analysis and
prepared-copy verification are implemented in
`src/RestorableContextHook.cpp:74-127,129-333,468-618`, with transactional
installation and restoration at `src/RestorableContextHook.cpp:715-1092`.
Synthetic coverage is in `tests/RestorableContextHookTests.cpp:347-693`.
