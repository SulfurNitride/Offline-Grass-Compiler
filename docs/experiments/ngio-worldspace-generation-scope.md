# Experiment: NGIO world/task scope versus all-LAND project scope

Date: 2026-09-12. Status: pinned source and conditional offline join
confirmed; actual user configuration and native per-leaf output unknown.

## Question

How much of the compiler's stock all-winning-LAND job census lies outside
NGIO-NG's compiled pregeneration worldspace defaults or its direct task grid?
This compares project job membership with NGIO scheduling inputs; it is not a
count of native writer calls or missing CGID files.

## Pinned scheduler evidence

**Confirmed (source):** at NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`include/GrassControl/Config.h:44-45` initializes
`SkipPregenerateWorldSpaces` to
`DLC2ApocryphaWorld;DLC01Boneyard;WindhelmPitWorldspace` and
`OnlyPregenerateWorldSpaces` to empty. `src/Config.cpp:88-89,119-125`
allows an actual `GrassControl.ini` to replace those defaults.
`src/GidFileCache.cpp:373-408` splits the strings at semicolons, builds
case-insensitive sets, gives the nonempty `only` set precedence, and omits
matching skipped worldspaces before creating per-world tasks. At
`src/GidFileCache.cpp:479-495`, a selected world builds direct cell tasks only
for each x/y in the inclusive `[-64,64]` square. The repository's
`GrassControl.toml:204-227` carries the same example values. Local ignored
copies correspond to the pinned
[Config.h](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/include/GrassControl/Config.h#L44-L45),
[Config.cpp](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/Config.cpp#L88-L125),
[GidFileCache.cpp](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/src/GidFileCache.cpp#L373-L495),
and [GrassControl.toml](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG/blob/cae68b63291b221dc79d36dc2751da35735c3ed6/GrassControl.toml#L204-L227).
Their source SHA-256 values, in that order, are
`2f72f50900ed4d170b63db6bfa82f57540ac427596c1f28723011e9118edd654`,
`07db527e9edf070bf3ea2c17bcdc30d1b13c09603106a8abb54f0800b4e4c6d1`,
`966be2c6b9fe831c93a854d25c9952b9ad773ac4f0709cf1452cb96a94f1e8d2`,
and `4beaf5ee71a98458983360aec48deae2eb7ea989222682d92afd52ba8d541266`.
These pins describe this upstream revision, not the user's active mod profile.
The same pinned `GidFileCache.cpp:252-321,403-408,487-490,662-692` also
reads progress entries and can skip completed worlds/cells or cells whose
`.fail` counter reached `MaxFailures`; `Config.h:47` initializes that limit
to two, and `Config.cpp:91` permits an INI override. This further separates
default filter/grid membership from a particular run's actual direct tasks.
`GidFileCache.cpp:283-295` can clear prior `.cgid`/`.dgid`/`.fail` files for a
fresh non-updating run; no project resume flag should be interpreted as
equivalent to that native behavior.

**Confirmed (conditional stock join):** applying those exact default
worldspace names to final project cell events yields:

| Ordered stock inputs | All primary-LAND jobs | Jobs outside pinned NGIO default selection | Project instances in those jobs | Project encoded bytes in those jobs |
| --- | ---: | ---: | ---: | ---: |
| Skyrim + Update | 15,648 | 1 | 5 | 374 |
| Five base masters | 52,183 | 460 | 199,619 | 6,411,689 |

The five-master group comprises DLC01Boneyard (337 jobs, 32 nonempty,
199,614 project instances, 6,410,827 bytes), DLC2ApocryphaWorld (122
zero-type jobs, 488 bytes under the explicit project empty policy), and
WindhelmPitWorldspace (one nonempty job, five instances, 374 bytes). The
two-master excluded job is the same WindhelmPitWorldspace job. The two
streams each map that EditorID to one winning WRLD FormKey:
`skyrim.esm:0D45F0`; the five-master Boneyard and Apocrypha names likewise
map singly to `dawnguard.esm:00528D` and `dragonborn.esm:01C0B2`.
The independent NoGrass and missing-LTEX gate cohorts do not belong to these
three names; all eight NoGrass and 37 missing-LTEX jobs in both stock orders
also lie inside the direct task square. The Tamriel duplicate destinations
remain in the conditional selected set. These values do not turn the
remaining 15,647 or 51,723
LAND jobs into native-selected or native-written leaves: NGIO evaluates a
per-world coordinate grid, and its final writer behavior is separate.

**Confirmed (conditional direct-task-grid join):** all two-master project
jobs lie within that square. In the five-master stream, 17,742
`DLC2SolstheimWorld` (`dragonborn.esm:000800`) jobs lie outside it, with
zero assembly types, zero instances, zero unresolved texture layers, and
70,968 encoded project bytes under the explicit four-byte empty policy.
Solstheim has another 16,641 project LAND jobs inside the square. The
outside-grid jobs and the 460 default-filtered jobs are disjoint, leaving
33,981 five-master project LAND jobs both in a default-selected world and
inside the direct task square, versus 15,647 two-master jobs. These are
conditional membership counts, **not** native generation or save counts:
loading a selected task's `uGrids` neighborhood may involve other cells, and
the user's actual INI and runtime grid setting are unobserved. No direct task
origin is created outside the pinned square at this upstream revision.

A bounded native boundary pair exists in the final five-master private cell
stream (SHA-256 pinned below). In `DLC2SolstheimWorld`
`dragonborn.esm:000800`, coordinate `(64,0)` has CELL
`dragonborn.esm:012845` / LAND `dragonborn.esm:0138C6`, and `(65,0)` has
CELL `dragonborn.esm:012844` / LAND `dragonborn.esm:0138C7`. Both are
zero-type project assemblies of four bytes under the explicit empty policy,
with WRLD DATA flags zero. The first coordinate is on the direct task edge;
the second is just outside. Both project assembly hashes are
`df3f619804a92fdb4057192dc43dd748ea778adc52bc498ce80524c014b81119`.
This pair tests task origin and neighborhood effects without conflating
NoGrass flags, though the native empty-leaf decision remains unknown.
For already in-grid authored CELLs without LAND, the companion
[no-LAND experiment](cgid-no-land-cell-publication.md) finds 28 of 1,353
two-master and 10,458 of 20,529 five-master candidates in these default-
skipped worlds. Neither candidate class is a native file count.

The ignored read-only audit source is
`.cache/session-2026-09-12/ngio-default-worldspace-scope-audit.py` (SHA-256
`7acc90e432377ad5c4692064a8e45f8455c2d2d71aea1a4aefe3114c4353bbe9`),
and its aggregate JSONL SHA-256 is
`23d43728681d4cea6ff7cfd9caf200835ee4de5ad8b3d8a6008da41b54f56ba8`.
The audit asserts that the pinned `Config.h` skip/only strings exactly match
the pinned TOML example before joining the private rows.
It joins the same ignored final two- and five-master cell streams pinned in
the [child-LAND experiment](cgid-child-world-land-selection.md).
Repeating the join over the newest private two/five schema streams produced
identical aggregate fields after excluding only the input path; that
rerun JSONL SHA-256 is
`151d6da9d1683171b30088a9aa8aee2c97a4a462def9e594e0a86b132ad8b553`.
Reproduce with the exact local pinned source copy and private streams:

```bash
python3 .cache/session-2026-09-12/ngio-default-worldspace-scope-audit.py \
  .cache/session-2026-09-12/NGIO-Config-h-cae68b6.h \
  .cache/session-2026-09-12/NGIO-GrassControl-cae68b6.toml \
  captures/private/sep12-no-grass-gate/missing-ltex-identities.ndjson \
  captures/private/sep12-five-master-no-grass-optin/missing-ltex-identities-all-optins.ndjson \
  > .cache/session-2026-09-12/ngio-worldspace-and-grid-scope-audit.jsonl
```

## Boundary and next experiment

The compiler's all-winning-primary-LAND scope is deliberate. Its collision
preflight can read an explicit `GrassControl.ini` for ray settings, but no
compiler mode currently applies that file's `skip`/`only` lists. See
[ADR-0114](../decisions/0114-explicit-all-land-worldspace-scope.md). A
native parity experiment must pin the actual configuration file and its
resolved `skip`/`only`, `MaxFailures`, and updating settings, the prior
progress/`.fail` state, and the runtime grid setting. Record each
admitted world task, selected CELL, per-leaf save call and final file, then
compare only the corresponding project jobs. A world or direct cell task's
omission is a schedule result, not a universal claim that no native file can
ever be written for its world or coordinate. Probe one in-grid Solstheim
boundary CELL and an adjacent out-of-grid zero-type CELL to distinguish direct
task origin from neighborhood effects.
Keep runtime evidence under ignored `captures/private/`.

## Compiler contract verification

**Confirmed (current project):** start, generation-preflight, and complete
events report `worldspace_scope:"all-winning-primary-land-jobs"`,
`ngio_worldspace_filter_status:"not-applied"`, and
`ngio_direct_task_grid_status:"not-applied"`. The portable synthetic
publication-gate integration checks all three events, and the CLI test checks
the help boundary. It also builds a one-LAND, one-GRAS world named
`WindhelmPitWorldspace`, one of the pinned default-skipped EditorIDs. The
project still publishes its single nonempty leaf; its bytes equal the same
fixture in an unlisted world. This confirms project behavior, not what an
NGIO runtime would write. Another single-LAND fixture at `(65,0)` confirms
that the compiler retains a project job just outside NGIO's direct task
square. Source SHA-256 values are `offline/tools/CompilePlan.cpp`
`7500f1964d7c30b83278571263ce88d0579a8b8c2170681b83e1ee53d6d864a7`,
`offline/src/CompilePlanCli.cpp`
`ff4568d89ccf5b4c2a0c856b6c595f389fe7c0153fadbca461720f8389caec7c`,
`offline/tests/CompilePlanCliTests.cpp`
`bf4e7d7058783d24482b63778aa70042aaf49310d9358bee66804afb8186d64a`,
and `offline/tests/CompilePlanPublicationGateIntegration.py`
`a11512e7759de719962bddf0e5798431543edad9fbe522b8487d41b169f46938`.
The relevant source locations are `CompilePlan.cpp:1157-1160,2838-2840,3799-3802`
and `CompilePlanCli.cpp:58-60`. The Release CLI SHA-256 is
`f1099978caad60743af91f38bbc8a8671bb70ab47f1a152657999cc58154f9f2`.

With the unchanged three explicit unverified-policy opt-ins, a fresh
two-master `--resume-identical` revalidated all 15,648 prior project leaves /
438,678,257 bytes with zero writes; its private NDJSON SHA-256 is
`ed9eafd1f6736f965890447bca8df5544a60f23631a44d8492e135f1e808f865`.
The five-master preflight still reported 52,183 jobs, 52,181 unique
destinations, two duplicate-destination failures, and zero writes; its
private NDJSON SHA-256 is
`3cb2da69959d6dbba7a6ef99d96ce7d9d40c078c3607f7c27f8470e47756f7e4`.
Both streams have the three scope labels. Portable Release, opt-in
current-host, and ASan/UBSan suites passed 61/61, 62/62, and 61/61. Their
ignored CTest log SHA-256 values are
`24975dce12c638882614048bbc1f718df327543fa0bb2363248f782df41b142f`,
`0cd8bdad10d2aa932bf1ee378de646ec61ab18a71cf4408735819839a458169e`,
and `9b3ef111b6bf91c2ad1988168977d49e949968f549f7120f734fb917d488a05c`.

**Unknown:** the user's active NGIO configuration and grid value, the
engine's evaluated cells in selected task neighborhoods, and native CGID
publication for any filtered, in-grid, or out-of-grid cell.
