# Experiment: NGIO collision-config canonical subset

## Question

Can one explicit GrassControl/NGIO settings file be resolved deterministically
without silently claiming SimpleIni or native NGIO equivalence?

## Method

The pure resolver was exercised with synthetic UTF-8 text, optional BOM,
CRLF/whitespace, whole-line comments, duplicate settings, booleans, bounded
finite numbers, collision-layer separators (`space`, comma, tab, plus),
duplicates, malformed/out-of-range tokens, NUL/invalid UTF-8, and size/line
caps. A regular-file loader was tested for path/byte/hash provenance and a
missing-file refusal. No game, runtime, modlist, private capture, or
proprietary input was used.

## Result

**Confirmed:** the admitted parser contract is
`ogc-ngio-grass-control-canonical-v1`. Defaults match the pinned
`Config.h` values used by the collision boundary. A `Ray-cast-mode=0` input
retains declared mode `0` but effective mode `1`, with an explicit
`pinned-ray-cast-mode-assignment-defect` blocker. A strict mode-one file with
cliffs/forms disabled, zero texture width, a nonempty layer mask, and supported
dimensions converts to the project-normalized capsule phantom path; the same
resolver still refuses a declared/effective mismatch. Manual normalized
legacy-ray settings remain a separate admitted path.

**Hypothesis/Unknown:** SimpleIni quoting, inline comments, case folding,
multi-key behavior, form-list resolution, and installed NGIO binary behavior
are not established by this experiment and are intentionally outside the
canonical subset.
