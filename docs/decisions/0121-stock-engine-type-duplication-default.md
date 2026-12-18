# ADR 0121: assemble CGID types with the stock engine rule by default

Date: 2026-12-17. Status: accepted.

## Context

The logical assembler always applied NGIO-NG's `Extend-grass-count` patch. That
patch opens a duplicate grass shape, which becomes another serialized type, once
a shape's staging reaches 0x20000 bytes. In pinned NGIO-NG `cae68b6`
`src/Hooks.cpp:340-382`, the patch runs only when `Config::ExtendGrassCount` is
set. The five-master engine reference sweep ran with it off and never wrote a
duplicate type, so 205 compiler leaves had a different type count.

The project's first goal is byte parity with the stock engine
(see [engine-reference-sweep](../experiments/engine-reference-sweep.md)).

## Decision

`AssembleNgioLogicalCgid` takes a `CgidTypeDuplicationPolicy`, and its default
is `stockEngine`. In that mode there is one type per GRAS shape. A parameter
batch that would bring the quadrant staging to `0x40000` bytes or more is skipped
whole, as native `AddInstances` does. The skip is counted in
`skippedAppendBatches` and `skippedAppendInstances` and is reported per cell as
`assembly_skipped_append_*`, so the loss is never silent.

`offline_compile_plan --ngio-extend-grass-count` selects
`ngioExtendGrassCount`. It reproduces the earlier 128 KiB duplicate behaviour
for users whose NGIO configuration enables it. That mode still fails a batch
that cannot fit, as before. The generation-preflight event records the policy as
`type_duplication_policy`.

## Consequences

Default output changes for dense cells: they no longer contain duplicate type
entries. Output now depends on the user's NGIO setting, which must be declared
on the command line; the compiler does not read `GrassControl.ini`. Whether the
engine drops exactly the same appends in the two five-master cells that reach
the bound is still **Unknown**.
