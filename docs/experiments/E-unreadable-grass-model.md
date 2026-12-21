# Experiment: grass type whose model file the compiler cannot read

- Status: Open (Hypothesis)
- Priority: P2

## Question

A user's run (974 plugins, 2026-12-21) stopped at `skyrim.esm:048749`
(`RockGrass01`, `Landscape\Grass\RockGrass01.nif`): the winning file from
some mod failed the compiler's NIF header check ("block count or Bethesda
header strings are invalid"). The file and mod are **Unknown**. What does the
engine do with a grass model it cannot use, and should the compiler read
such a file?

## What is known

- **Confirmed:** a *missing* model makes the engine skip the parameter: it
  keeps its slot in the selection, but no random numbers are drawn and no
  instances are written ([E-missing-grass-model](E-missing-grass-model.md)).
  The skip follows a null shape (`0x140201910` → `0x140201B2F` in ID `15372`).
- **Inference:** a NIF the engine fails to load also gives a null shape,
  so it is skipped the same way.
- **Unknown:** whether the user's file fails to load in the engine at all.
  The compiler refuses fewer than 2 blocks; a 1-block NIF whose root is the
  shape itself might load and draw in game.

## What the compiler does now

- The error names the check that failed (block count, truncated header),
  the file size and the mod folder or archive that supplied it.
- `--skip-unreadable-grass-models` (on by default in the MO2 plugin) skips
  such a model like a missing one and reports `unreadable-grass-model` with
  `"evidence":"inference"`. Without it the build stops, as before.

## Next

1. Get the file from the reporter. Record its block count and root type,
   and whether NifSkope / nifly (pinned at 965a1da1, see [ADR 0125](../decisions/0125-stage2-object-aware-modes.md)) read it.
2. If it is valid but unusual (for example, 1 block), test it in game. Hide
   the vanilla `RockGrass01` behind it, generate caches with NGIO, and compare
   them with the compiler's skip and with a decoder that reads the file.
