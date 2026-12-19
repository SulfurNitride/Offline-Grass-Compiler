# Experiment: NGIO ray-cast settings against a game run

Date: 2026-12-19. Status: designed; not run.

## Question

Do `--ngio-ignore-forms`, `--ngio-ignore-grass-forms`, `--ngio-ray-width`,
`--ngio-ray-height` and `--ngio-collision-layers` reproduce NGIO's output for
non-default values ([ADR 0128](../decisions/0128-ngio-ray-cast-settings.md))?

## Hypothesis

**Hypothesis:** with the same values, the three-run stable match stays at the
default configuration's level (97.22% of stable Frostbound leaves).

## Method

One Frostbound reference run with ray cast on, grass cliffs and
Extend-grass-count off, and:

- `Ray-cast-ignore-forms` naming two common rock bases;
- `Ray-cast-ignore-grass-forms` naming one widely placed grass;
- `Ray-cast-height = 300`, `Ray-cast-width = 20`;
- `Ray-cast-collision-layers = 1 2 13 20` (layer 31 dropped).

Compile with the same values and score with `offline_cgid_corpus_compare`
against the run and runs A and A2.

## Offline results so far

**Confirmed (run, Frostbound, 2026-12-19):**

| Options | Checks | Rejections | Leaves differing from default |
| --- | ---: | ---: | ---: |
| defaults | 11,259,205 | 777,111 | 0 (equals the previous build) |
| `--ngio-collision-layers ""` | 12,267,780 | 0 | equals Match Vanilla exactly |
| `--ngio-ray-width 40` | 11,058,801 | 944,705 | not scored |
| ignore 3 cliff bases (24 objects) | 11,260,481 | 775,932 | not scored |
| ignore 2 Merethic Grasslands grasses | 11,133,861 | 773,182 | 716 |
| `--ngio-ray-width-multiplier 0.3` (double, as the INI gives it) | same | same | 0 |

The last row: NGIO's built-in default is `0.3f`, but its INI stores
`0.300000`, read as the double 0.3. On Frostbound both give the same radius
(7.425) and identical output.
