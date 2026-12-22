# Experiment: bounded normalized scene query cost

Date: 2026-09-07

## Question and method

What does the repaired exact geometry cost through the complete normalized
provider, including BVH traversal, candidate sorting, body-pair deduplication,
and result publication? A one-triangle kernel benchmark does not measure that
path.

`offline/tools/CollisionSceneBenchmark.cpp` generates a project-authored
32-by-32 grid with 128-unit cells, two triangles per cell, and one body per cell:
2,048 triangles and 1,024 bodies. All vertices lie on `z=(x+y)/32`. A fixed
32-bit generator (seed 284288, multiplier 1664525, increment 1013904223) selects
binary32 XY points inside the tile. Each vertical segment extends 16 units on
either side of the plane. Capsule radius is eight. Every query must hit; the
benchmark fails if any query misses or reports an error. It consumes results
before the next provider operation and records body-ID checksums.

The source SHA-256 for this fixture is
`451abb46d4c22eb00e37741d716d26d88986e0772756dfeb661de0315fbbebff`.
This is synthetic normalized geometry, with no game assets or native scene
construction. It does not model a measured Skyrim workload.

## Result

**Confirmed (local GCC 16.2.1 Release, AMD Ryzen 7 9800X3D):** one
50,000-query run per shape produced:

| Shape | Time | Time per query | Returned hits/pairs | Misses/errors | Body checksum |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ray | 0.193 s | 3,861 ns | 50,048 | 0 / 0 | 25,593,928 |
| Capsule | 0.358 s | 7,155 ns | 62,792 | 0 / 0 | 32,120,499 |

Scene build took approximately 0.00066 seconds. Capsule broad phase returned
125,952 triangle candidates in aggregate; the ray API does not expose that
counter, so its benchmark output explicitly says `not-reported`. Shared edges
can produce multiple ray hits, and a capsule can overlap multiple cell bodies.
Neither returned count is an independent count of queries.

**Inference:** exact query cost is modest on this bounded sloped tile, but it
does not establish production throughput. Complex overlap density, skinny
triangles, large exponent spans, real object distributions, scene conversion,
and native query behavior remain unmeasured by this fixture. There is no timing
threshold in CTest and no performance-based geometry shortcut.

Reproduce after a standalone build:

```bash
build/offline-native/offline_collision_scene_benchmark 50000
build/offline-native/offline_collision_capsule_benchmark 100000
```

The capsule microbenchmark separately compares full exact minimum distance
with the provider's classification-only API; its source SHA-256 is
`985de3e48c4a34eb4aaca4d468f2a3ee40a521d4c0cded00228ee522adf7eb63`.
Its results are in the [capsule experiment](normalized-capsule-exact-distance.md).
Correctness and native boundaries are in [ADR 0108](../decisions/0108-exact-ray-boundaries-and-triangle-area.md).

## 2026-09-12 follow-up: miss class and overlap density

**Confirmed (synthetic, local GCC 16.2.1 Release, AMD Ryzen 7 9800X3D):**
`offline/tools/CollisionSceneWorkloadBenchmark.cpp` constructs a separate
32-by-32 grid of **one right triangle per cell and per layer**, with distinct
body IDs. Layers are flat at `z=0,4,...,4*(layers-1)`, for 1, 4, or 16 layers.
The 128-unit cell is triangular where local `x+y<=128`. The seed-284290 LCG
selects cells; its low ten bits cycle through all 1,024 cells during the
2,000-query preflight for each group. Each segment uses `z=80` to `z=-16`
except the above-scene group, which uses `z=256` to `z=128`; capsule radius is
eight. Four disjoint query groups use local `(40,40)` for interior hits,
`(100,100)` for misses inside triangle bounds, an above-scene segment, and
outside-scene XY `(-256,-256)`. At `(100,100)`, exact squared distance to the
triangle is 2,592, greater than radius squared 64. The adjacent cell cannot
yield a capsule hit either.

Before timing, the benchmark checks each provider result's status, scene
identity, complete expected body-ID set, hit order, and reported capsule
candidate count. It verifies timed totals against that preflight. An
independent rational reference checks ray class/fraction and capsule exact
distance on 168 selected triangle/query cases across all layer counts, three
cells, and an adjacent triangle. Both new CTests pass; the full portable
Release suite passes **56/56** with `-LE pinned-host`.

Each table entry is the median microseconds per query across three repetitions
of 2,000 queries. These include request construction, provider query, and
result consumption; scene construction and the correctness preflight are
separate. No timing threshold is applied.

| Shape | Layers | Interior hit | Triangle-bounds miss | Above scene | Outside scene |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ray | 1 | 2.469 | 1.835 | 0.062 | 0.038 |
| Ray | 4 | 6.882 | 4.688 | 0.050 | 0.030 |
| Ray | 16 | 25.915 | 17.406 | 0.050 | 0.030 |
| Capsule | 1 | 0.566 | 5.925 | 0.027 | 0.026 |
| Capsule | 4 | 1.531 | 22.856 | 0.026 | 0.026 |
| Capsule | 16 | 5.947 | 91.318 | 0.026 | 0.026 |

At every layer count, the 2,000 interior queries return `2,000*layers` hits;
each miss group returns 2,000 `noHit` results. The capsule interior and
bounds-miss groups each report `2,000*layers` candidate triangles; the
above/outside groups report zero candidates. At 16 layers, each interior group
has body checksum 262,134,400. Rays do not expose candidate counts. All groups
report zero errors. Build time
was approximately 0.00040, 0.00127, and 0.00602 seconds for 1, 4, and 16
layers respectively. The benchmark source SHA-256 is
`58c64ba878d695da263708b16fbfc5e52bedfaa2635bc56ad17fdf0efe9c67be`;
the independent-reference test SHA-256 is
`98ebca97facaf04a9e7e7beaed4b1becfde7bf4df2b503863ff6d64664b13241`.
The fixture uses only project-authored geometry, not game data.

**Inference:** overlap density and rejection stage materially affect cost in
this bounded normalized provider. The 16-layer capsule bounds miss is about
15 times the interior-hit cost, while a broad-phase miss is much cheaper.
These absolute timings cannot be compared directly with the preceding sloped
two-triangle-per-cell fixture, and neither scene gives a native workload
distribution or production throughput estimate.

Reproduce with the configured Release build:

```bash
build/offline-sep12/offline_collision_scene_workload_benchmark 2000 3
ctest --test-dir build/offline-sep12 -LE pinned-host --output-on-failure --parallel 4 --no-tests=error
```

## 2026-09-12 follow-up: retained difficult capsule predicates

**Confirmed (synthetic):** `offline/tools/CollisionPredicateSceneBenchmark.cpp`
builds one-body, one-triangle scenes for the retained thin coplanar crossing,
nonintegral face tangent, and one-binary32-ULP-below-tangent witnesses from
`offline/tests/CollisionCapsuleTests.cpp:151-185`, plus ordinary interior and
triangle-bounds controls. The authored coordinates are unchanged. A separate
rational reference (`tests/test_normalized_predicate_scene_reference.py`)
checks all five squared distances and inclusive radius classes; the thin
crossing distance is zero, the tangent's squared distance is exactly its
squared radius, and the bounds miss distance squared is 2,592.

For each witness, the tool checks every preflight provider result, including
body identity, hit/miss class, and candidate count. It separately invokes the
interval filter outside the timed loop. When the provider has one candidate,
`offline/src/NormalizedCollisionSceneProvider.cpp:798-800` calls the same
classifier, and `offline/src/CollisionCapsule.cpp:318-329` uses that filter
before exact classification. **Inference:** a direct filter ambiguity on these
unchanged one-candidate inputs takes the provider's exact fallback. This is a
branch inference from source and an independent direct check, not an internal
runtime counter. The one-ULP-below-tangent miss has zero provider candidates;
its direct filter result is not a provider filter invocation.

Five separate processes each ran three repetitions of 2,000 identical queries
per witness. The table gives the median of those five per-process medians and
the range across them, in microseconds per provider query. Timings include
result consumption but exclude preflight, direct filter inspection, and scene
construction. Variation between processes is visible; no pass/fail threshold
or representative native throughput is inferred.

| Witness | Provider class | Candidates/query | Inferred provider filter | Median of medians | Process-median range |
| --- | --- | ---: | --- | ---: | ---: |
| Thin coplanar crossing | hit | 1 | exact fallback | 5.595 | 5.414–6.875 |
| Nonintegral face tangent | hit | 1 | exact fallback | 1.443 | 1.368–1.829 |
| One ULP below tangent | miss | 0 | not reached | 0.024 | 0.024–0.031 |
| Ordinary interior | hit | 1 | interval certificate | 0.305 | 0.303–0.385 |
| Ordinary bounds miss | miss | 1 | exact fallback | 5.771 | 5.687–7.152 |

One-triangle scene construction ranged from approximately 0.000012 to
0.000085 seconds across the five runs. Every timed repetition retained its
expected hit/miss and candidate totals. The benchmark source SHA-256 is
`79c5e1ed8c3adf9084f8b6ee50b001d1c1bcc17c1c5345a18dccbc6bf8777ee8`;
the independent-reference test SHA-256 is
`491a85ce7a4f5ad607a8468492a9735440917ebeeda89f439d5f8709649e92c5`.
The fresh Release portable suite, including both new checks, passes **58/58**.

```bash
build/offline-sep12/offline_collision_predicate_scene_benchmark 2000 3
ctest --test-dir build/offline-sep12 -R offline_collision_predicate_scene_ --output-on-failure
```

## Designed follow-up, partly run

**Hypothesis:** candidate density and the frequency of ambiguous interval
predicates explain more of the provider's cost than triangle count alone.
The original sloped tile has only clear surface crossings and low local
overlap. The flat layered tile measures candidate density; the five retained
witnesses isolate some fallback classes, but not their frequency in a measured
scene distribution.

The three planned synthetic workloads have these states:

1. **Miss-heavy queries:** the follow-up above measures outside, above, and
   triangle-bounds misses separately on a new flat triangular tile. Its
   preflight and rational subset check the expected classes. Retaining the
   original sloped tile for a controlled comparison is still open.
2. **Increasing overlap:** the follow-up above covers 1, 4, and 16 flat
   layers with distinct body identities and checked result sets. Its results
   support only this normalized scene.
3. **Difficult predicates:** the retained thin crossing and tangency witnesses
   now have separate provider timing and a rational reference. A broader
   [mixed-coordinate provider reference](normalized-mixed-scene-provider-reference.md)
   now checks 3,846 classes and direct filter outcomes without timing them.
   Direct provider fallback counters and representative scene frequencies
   remain open.
   Check any translation or rescaling with the exact reference before accepting
   it as the same class; binary32 rounding can change the authored geometry.

For remaining workloads, validate classifications and body sets before timing.
Use the independent rational reference on a bounded subset and compare
provider results with exhaustive triangle enumeration where feasible. Keep
output capacity large enough for expected hits; resource-limit refusals must
remain explicit and must not enter the timing as successful empty-space queries.

Record fixture/source hashes, compiler and arithmetic options, CPU, query
counts, class counts, candidate counts where available, and body checksums.
To test fallback **frequency** in more varied scenes, collect
interval-certificate and exact-fallback counts in a separately instrumented
diagnostic run, verifying that its classes match the ordinary build. Report
the uninstrumented timings separately so counter overhead does not become an
unexplained cost difference.
Report scene construction separately from query time and summarize repeated
runs without installing a timing pass/fail threshold. These workloads would
still be project-normalized evidence; a measured Skyrim scene distribution
and native collector equivalence remain separate unknowns.
