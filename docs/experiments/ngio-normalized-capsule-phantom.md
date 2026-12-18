# Experiment: normalized NGIO mode-one capsule phantom

## Follow-up repair run (2026-08-28)

The supplied deep-research report was used only as a research aid. Its NGIO
claims were checked against the pinned primary
[NGIO-NG `RaycastHelper.cpp`](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6)
commit `cae68b63291b221dc79d36dc2751da35735c3ed6`: lines 279-305 show
`hkpScale=0.0142875f`, lower-endpoint placement, and local capsule height
`end-start`; lines 325-335 show the `abs(oldRadius-radius)>1.0f` cache rewrite
gate; lines 89-131 and 437-452 show root filtering, accepted-pair append,
`earlyOut`, first-body use, and cliff OR.

**Confirmed (project-normalized):** a provider/query regression with
`z=4.4666357f`, `depth=6.4542613f`, and `height=5.5946178f` reaches a
colliding normalized triangle even though separately rounded binary32
endpoint subtraction differs from the redundant span. Near-parallel,
coplanar, exact edge/vertex, and large-finite tangency cases are covered;
multi-node/invalid-AABB/unbuilt/shuffled BVH behavior and repeated pair-only
first-body visual routing are covered. No native scale or stateful shape cache
is applied by the offline provider.

**Unknown:** Havok epsilon, welding/backface behavior, simple-phantom order,
callback multiplicity, early-out polling, native filter timing, CELL
membership/order, and hkpScale/raw-shape-cache equivalence remain unresolved.

## Question

Can a finite normalized triangle scene provide truthful NGIO mode-one phantom
body-pair results and drive deterministic placement without inventing native
contact geometry or publishing a CGID?

## Method

The project kernel was tested with face, edge, vertex, endpoint, containment,
parallel separation, reversed-segment, winding/permutation, tangency, large
finite, nonfinite, zero-radius, zero-span, and degenerate-triangle cases.
Provider tests exercised BVH-pruned multi-triangle scenes, body deduplication,
stable body order, repeated workspaces, layer filtering through the query,
reported bounded narrow-phase candidate counts, and no-partial-result hit
overflow. Pair-only query validation supplied
nonfinite geometry fields and verified they were never consumed.

The project-owned placement fixture was run twice with one explicit canonical
`GrassControl.ini` (`mode=1`, depth 5, height 7.5, layer 7, empty forms/cliffs,
texture width 0, width multiplier 0.3). Every stdout line was parsed with
Python's standard `json` parser. Collision scene preflight, capsule placement,
and optional in-memory logical CGID assembly were repeated and compared after
normalizing only elapsed time. The fixture created no CGID, private, staging,
or publication output.

## Result

**Confirmed (project-normalized):** capsule overlap uses inclusive exact
distance comparison; BVH candidate pruning is deterministic; pair-only hits
contain body ID and collector order only; multi-triangle bodies deduplicate;
and box phantoms remain refused. The canonical fixture admitted effective mode
1 and produced repeated placement counters of 256 candidates, 125 accepted
instances, and 131 rejected instances. In-memory assembly repeated at 125
instances with publication authorization and output both false.

**Confirmed source context:** NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`, `src/RaycastHelper.cpp:299-489`,
provides the capsule/box phantom and penetration-pair source shape; the
project does not claim its narrowphase behavior.

**Unknown/refused:** Havok tolerance and narrowphase, native scene membership,
native collector ordering, transforms, cache rewrite behavior, and production
collision-CGID publication remain unresolved. No Skyrim, Wine/Proton/Steam,
modlist, private capture, or proprietary input was used.
