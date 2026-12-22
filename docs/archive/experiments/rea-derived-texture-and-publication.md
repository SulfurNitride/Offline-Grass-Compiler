# Experiment: recovered texture selector and publication predicates

Date: 2026-10-09. Status: static milestones confirmed; runtime discriminators
designed, not executed.

## Evidence and scope

Use the original/derived identity chain, private manifests, REA Evidence IDs,
and pinned upstream citations in
[the research report](../research/rea-skyrim-static-recovery.md).
The derived image is static analysis input, not a runnable game replacement.
All generated game-derived evidence stays under `captures/private/`.

**Confirmed:** recovery matches 29 complete captured ranges / 28,264 bytes.
REA/Ghidra recovers GetLandTexture's cache and selector, the empty-type
save guard, the global NoGrass-to-manager path, and the CELL-associated
existing-or-created LAND path.

**Unknown:** complete runtime effects, exact cache timing, general
coordinate/vertex-query semantics, duplicate LAND precedence and NGIO
per-leaf publication. No production rule changes follow from this experiment.

The later [query report](../../research/rea-land-coordinate-query.md) establishes
the bounded loaded-data flags-6 arithmetic, including truncated-integer boundary
bands, ordered distance ties and recursive quadrant reassignment. Its
[isolated instruction experiment](land-coordinate-query-emulation.md) tests
synthetic state separately from the runtime discriminators below.

## A. Cache state versus actual selection

**Hypothesis:** sequential samples sharing the computed keys can reuse the
previous non-null result rather than evaluate their own point.

Use the already authored v7 same-key pairs (indices 6→7, 11→12, 16→17).
For each sample, record before/after cache keys, pointer identity labels,
whether the cache branch or selector was reached, actual loaded CELL/LAND
identity, and intervening reset calls. Retain cold and warm observations in
one bounded game task where possible; preserve an unmodified observation
before any controlled reset. Changing globals is a separate intervention,
not passive evidence.

Repeat a discriminator with query order reversed and a query in a distinct
key between pair members. Record the actual cache state rather than treating
a fresh process, CenterOnCell, elapsed time or different worldspace as a
guaranteed miss. Include equal XY in two worlds, ordinary negative coordinates,
and near-zero negative coordinates because the keys use signed remainder.

**Acceptance:** demonstrate entry/return and the selected branch for each
query; separately establish when `0x1A4380` is called. Do not explain the
earlier anonymous-texture refusal merely from these planned same-key pairs:
that refusal's preceding own query keys were distinct.

## B. Selector slots, ties, and floating operation order

**Hypothesis:** the recovered `0x2A51D0` rules predict loaded-state outputs.

Control and observe the actual loaded byte plane and texture-pointer labels.
The authored VTXT values alone are insufficient because loading may normalize
or transform them. On a confirmed cache miss, distinguish:

| Loaded alpha bytes at selected vertex | Discriminator |
| --- | --- |
| Only slot 5 nonzero | Selector ignores slot 5; do not conflate with grass parameter generation. |
| Two equal largest first-five slots, above default residual | Earlier alpha slot wins. |
| All first-five slots zero | Default pointer wins. |
| `85,85,0,0,0` | Separate per-byte binary32 scaling/addition from rational or raw-sum arithmetic. |
| Winning alpha pointer null | Null result, without a second-best/default fallback. |

Record MXCSR, byte inputs, operation-order reference and pointer outputs.
An equal rational weight is not necessarily an equal binary32 comparison.
Require vertex/quadrant identity from helper `0x2A9390`, not just requested
world coordinates. Validate its flags-6 nearest-vertex/recursion path on exact
128/2048/4096 boundaries and either side before claiming a general sampler.

The recovered query requires fractional and negative-coordinate controls,
not only integer ±1 samples. Include `(-128.5,-128.5)` versus `(-128,-128)`
in CELL `(-1,-1)`, equal-distance cases `(64,64)` and `(192,64)`, and
`(2050,2050)` in CELL `(0,0)`. Capture the first selection and recursive
flags-4 selection separately, with complete query-buffer bits. On the seam
control the final quadrant/index can change while snapped Z retains the first
vertex's height. Require a confirmed cache miss for these helper comparisons.
Preserve existing versioned fixture/probe identity contracts; a new fractional
probe must not silently alter the pinned integer-only v7 point definitions.

**Acceptance:** discriminate each rule with reproducible loaded-state
observations. A correct pointer from a cache hit does not validate the selector.

## C. Empty and NoGrass publication

Reuse the unconfounded Tamriel zero-type target and nonempty positive control
in [the empty-cell experiment](cgid-empty-cell-publication.md), and the
two flagged targets in [the NoGrass experiment](cgid-no-grass-worldspace-publication.md).

**Hypothesis:** a truly zero-type array skips native file creation via
`0x201C1C/0x201C21`. Record actual array size, generation flag, save branch,
filename/open/write events, fresh-directory state and final leaf. Also
distinguish a nonzero type array with zero instances.

**Hypothesis:** a transition into a NoGrass world disables manager `+0x88`
through `0x7351B0 -> 0x2034D0`. Record the transition CELL/world,
NoGrass byte, setter request/settings and manager state at each subsequent
generation CELL. The global state may reflect a different transition context;
do not assert a direct per-job WRLD check.

Record the installed NGIO binary/configuration and loaded patches, not just
upstream source. Preserve default publication refusals until the admitted
runtime path and output policy are established. A missing leaf after a failed
launch, skipped task or file-open error is not evidence of the zero-type guard.

## D. CELL-associated LAND and serialized supplier

The same-day [LAND follow-up](../research/rea-land-source-selection.md) now
establishes conditional ordinary/inherited file-selection rules. Its dedicated
[experiment](land-source-file-selection.md) expands the observations below
with admission gates, source-list state, selected offsets and actual reads.

Use the disputed duplicate-CELL targets in
[the five-master experiment](five-master-land-destination-collisions.md) and
[child-world controls](cgid-child-world-land-selection.md).

Trace `0x1BBAA0` LAND dispatch to the CELL-associated existing-or-created
object, its file-backed data loading, the chosen source stream and loaded-data
hashes. Track getter-created LAND objects for no-authored-LAND CELLs.
Parent flag `0x400` on LAND and `UseLandData` select a now-traced inherited
branch, but the actual target's state, selected record and loaded payload
still require observation.

**Acceptance:** bind the same runtime CELL, LAND object, serialized supplier
and emitted payload. No first/last-FormID or arbitrary duplicate winner rule
is admitted by the static dispatch trace.

## Completed validation

The retained private recovery manifest reports all 29 complete capture-window
comparisons equal; one unbound code label is excluded. The additional writer
comparison retains its mismatch explicitly. REA evidence and snapshot were
exported and the analysis session closed. Existing portable CTest passed
61/61; this verifies the existing project build, not these native hypotheses.
