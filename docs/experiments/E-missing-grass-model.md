# Experiment: grass type whose model file is missing

- Status: Complete for a loose model hidden from the data view
- Priority: P1

## Question

A GRAS record can name a model that is in no asset source (for example
`TheBawbsWardenOfTheCoast.esp` names `landscape\grass\EWpLake07.nif`, which its
BSA does not contain). What does the engine write for cells that use it?

## Code evidence (Skyrim 1.6.1170, decrypted `.text`)

In the per-cell routine (ID `15372`, RVA `0x2013A0`):

- `0x140201795` seeds the cell's random generator once.
- The loop at `0x1402018C0` walks the up to 16 selected parameters
  (stride `0x50`). At `0x140201905` it asks for the type's shape; on null,
  `0x140201910` jumps to `0x140201B2F`, which advances to the next parameter.
- The candidate routine that draws random numbers and stages instances is
  called later in the loop body (`0x140201B0F`), and the type entry is only
  appended after the shape exists.

**Inference from code:** a parameter without a shape keeps its slot in the
selection, but draws nothing and adds no type.

## Engine test

`ComplexGrassSnow.nif` (Merethic Grasslands, type 0 in Tamriel (13,23)) was
hidden from the private sweep game's data view by removing its overlay link.
NGIO resumed from the progress file used by earlier recreation runs, without
GrassOracle loaded (the hooks disturb NGIO's run; see below). The compiler was
run on the same load order with that one file removed from a copy of the mod.

**Confirmed:**

- Tamriel (13,23): the engine wrote one `ComplexGrassSnow2` instance, identical
  to the compiler (packed hash `81e07f8d57267374`). With the model present the
  cell has 7 + 4 instances.
- 1,936 cells written. Hiding the model changes 455 of them in the compiler's
  output; 452 of those match the engine (identical or differing only in the
  uninitialised aux field).
- The 3 that differ are within this run's variation: 59 of the 1,481 cells
  the hidden model does not affect also differ (4.0%), against 3 of 455 (0.7%)
  affected. Which cells vary changes between runs: 47 of those 59 matched in
  the earlier run of the same resume point.

Without the skip, 514 of the 1,936 cells differ.

Side observation: a run with GrassOracle loaded differs from the compiler in
about 70% of written cells even with nothing hidden, so it is not usable for
cache comparisons.

## Implementation

Before placement, the compiler resolves each GRAS model. A model that cleanly
resolves to "not found" marks the definition; `CompileBaseLandCell` then skips
that parameter (counted in `missingModelParameterRuns`). Each such record is
reported as a `missing-grass-model` event. Invalid paths, read errors and
unsupported NIFs still stop the compile.

## Not covered

- A model that exists but fails to load in the engine (corrupt file).
