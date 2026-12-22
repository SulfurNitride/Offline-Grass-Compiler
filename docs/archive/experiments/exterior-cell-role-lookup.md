# Persistent and ordinary `(WRLD,0,0)` CELL runtime selection

- Status: Designed, not run
- Target runtime: Skyrim SE `1.6.1170.0`
- Offline authoring audit: Complete for Skyrim.esm plus Update.esm

## Unknown

The stock plugins contain 34 valid `(WRLD,0,0)` pairs, each with one persistent
CELL and one ordinary CELL. Offline identity and ownership are exact, but they
do not establish which CELL an engine coordinate lookup returns or when the
persistent CELL's group-8 references attach to the active physics scene.

## Smallest capture

Choose one stock pair with distinct group-8 and group-9 contents. At the engine
cell-lookup seam used by relocation `20026/20460`, record the returned CELL
FormID for `(WRLD,0,0)`:

1. immediately after worldspace load;
2. before and after ordinary CELL attachment; and
3. before and after persistent-reference attachment.

At the same boundaries, record which project-selected group-8 and group-9
references have acquired collision bodies. Do not infer presence from plugin
flags. Repeat with a minimal project-owned plugin containing two distinct
CELLs at `(0,0)` and reverse its override/load order to separate a fixed role
rule from insertion order.

## Acceptance criteria

- Identify the exact FormID returned by coordinate lookup at each load stage.
- Establish whether persistent and ordinary CELL identity are separate lookup
  domains or one precedence rule.
- Separate coordinate selection from group-8 reference attachment.
- Determine whether load/override order changes either result.

Until captured, coordinate-only lookup remains ambiguous, both dense CELL
identities are retained, and persistent attachment remains blocked.
