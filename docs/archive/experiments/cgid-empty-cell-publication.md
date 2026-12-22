# Experiment: native empty-cell CGID publication

Date: 2026-09-12. Status: designed, not executed on the current host.


## 2026-12-17 runtime result

**Confirmed (runtime, stock engine + NGIO-NG 1.6.4):** the five-master
[engine reference sweep](../../experiments/engine-reference-sweep.md) visited 27,333 cells for
which the compiler assembles zero types, and wrote no leaf for any of them.
It wrote no four-byte document anywhere. This matches the static inference
above. The compiler now omits zero-type leaves by default, with status
`omitted-native-empty`. `--allow-unverified-empty-cgid` still writes the
four-byte document for users who want it.

## 2026-10-09 static advance

**Confirmed (derived static):** grass caller `0x201610` checks the type-array
count at `0x201C1C/0x201C21` and skips filename construction/file open when
it is zero. **Inference:** a truly zero-type target reaching that unchanged
path omits a new leaf. This is not a fresh NGIO runtime observation and does
not describe a nonzero type array with zero instances. Keep the publication
gate and instrument the actual count/branch in this experiment; see the
[REA report](../research/rea-skyrim-static-recovery.md) and
[follow-up controls](rea-derived-texture-and-publication.md).

## Question

When a cell completes grass generation with no selected grass types, does
Skyrim 1.6.1170 with NGIO's save-path repair publish a four-byte zero-type
`.cgid`, omit the file, or follow another path?

The current offline writer can emit the valid four-byte `00 00 00 00` document,
but requires explicit `--allow-unverified-empty-cgid`. The September 12 stock
two-master output contains 9,854 such leaves and 5,794 nonempty leaves. The
full corpus reproduces the prior *project-generated* manifest; that result
does not answer what the native writer does for an empty cell.
The current compiler also gates eight separate *nonempty* jobs in worldspaces
flagged `NoGrass`; reproducing the full project corpus now requires the
additional explicit opt-in described in the
[NoGrass experiment](cgid-no-grass-worldspace-publication.md). That gate does
not alter the 9,854 zero-type count or establish native empty-file behavior.
The current compiler additionally gates 37 zero-type CWTestHold jobs with
unresolved LTEX references. The
[missing-LTEX experiment](cwtesthold-missing-ltex-000844.md) explains why an
empty-file opt-in alone cannot establish their native type selection.

A later five-master offline assembly has 45,096 zero-type jobs. If one
document were chosen per duplicated destination, 45,094 or 45,095 unique
leaves would be four-byte empty outputs. This conditional count is recorded in
the [five-master collision experiment](five-master-land-destination-collisions.md).
It increases the practical importance of the empty-cell discriminator but
does not establish the native policy or authorize five-master publication.
An exterior CELL without any authored LAND is a separate case, designed in
the [no-LAND experiment](cgid-no-land-cell-publication.md).

## Source and evidence boundary

**Confirmed (pinned NGIO-NG source):** commit
`cae68b63291b221dc79d36dc2751da35735c3ed6`,
`src/GidFileCache.cpp:29-55`, repairs the native write call, and
`include/GrassControl/GidFileCache.h:132-159` redirects the `.gid` save/load
filename suffix to `.cgid`. The local source SHA-256 values are
`966be2c6b9fe831c93a854d25c9952b9ad773ac4f0709cf1452cb96a94f1e8d2`
and `a075bc3f6b45596a959fdb54d6242502837d91bef9942f905dd70350c6550337`,
respectively. These hooks do not directly observe the native decision to
invoke the writer for a zero-type cell. The retained native fixture is one
nonempty target; no native empty-cell artifact is retained. Native empty-cell
publication remains **Unknown**.

**Confirmed (pinned NGIO scheduler source):** the same commit's
`src/GidFileCache.cpp:479-497,515-590` queues a grid of coordinates but,
after one selected task succeeds, marks its `uGrids` neighborhood done without
calling every neighbor's own task. `src/GidFileCache.cpp:633-650,657-737`
looks up one CELL for the selected task and invokes engine ID `40744`.
Therefore a progress entry for an empty coordinate is not evidence of that
coordinate's own NGIO `Process` call, much less a save call or published file.
The engine's per-neighbor write behavior remains **Unknown**. See
[ADR-0110](../decisions/0110-ngio-grid-progress-is-not-per-cell-output-evidence.md).

## Bounded stock empty target and positive control

**Confirmed (offline, two-master stock order):** the current project cell
stream identifies this pair in default-selected, in-grid Tamriel
`skyrim.esm:00003C`; winning WRLD DATA flags are zero for both:

| Role | Coordinate | CELL / LAND | Project links / types / instances / bytes |
| --- | --- | --- | ---: |
| Retained native nonempty control | `(2,-14)` | `skyrim.esm:009772` / `skyrim.esm:00A772` | 27 / 7 / 7,781 / 250,410 |
| Proposed empty target | `(2,-9)` | `skyrim.esm:0096D7` / `skyrim.esm:00A6D7` | 0 / 0 / 0 / 4 |

In the pinned two-master project cell stream, `(2,-9)` is the nearest
Tamriel LAND job to that control by Manhattan distance (five) after requiring
zero grass links/types, a positive effective texture-slot count, zero
unresolved LTEX slots, and clear WRLD NoGrass. This is a project-input
selection fact, not evidence that NGIO schedules the two coordinates together.

The proposed target has 12 effective texture slots, zero unresolved LTEX
slots, all 33x33 LAND height/normal/color planes, and zero selected grass
links or placement candidates under project rules. Its project four-byte
assembly SHA-256 is
`df3f619804a92fdb4057192dc43dd748ea778adc52bc498ce80524c014b81119`.
The corresponding existing private project leaf
`captures/private/sep12-base-land-generated/Grass/Tamrielx0002y-009.cgid`
was independently reopened at four bytes with that same SHA-256; it is not
a native file. The current strict `offline_cgid_inspect` reports zero types,
patches, and instances with `roundtrip_bytes_exact:true` for that private
leaf.
The private two-master NDJSON SHA-256 is
`ed9eafd1f6736f965890447bca8df5544a60f23631a44d8492e135f1e808f865`;
the [world/task-scope experiment](ngio-worldspace-generation-scope.md) pins
the exact compiler binary and three unverified comparison policies used for
that offline resume. A project four-byte assembly is not native publication.

**Confirmed (retained August 17 native-control archive):** the private
`captures/private/20260817T071103Z-cgid-fixture/GrassControl.ini` has SHA-256
`14eccd16742c4fe940630fe686bff5ce83a6823b848f4b8271b7e2a7693c2cbe`.
It sets `Updating-Cache = false` and contains no `Skip-pregenerate-world-spaces`
or `Only-pregenerate-world-spaces` override. The archived final `NGIO-NG.log`
(SHA-256 `133c503f183938669f1ce857a20b64f9c6fcf9b81e94a4b5dd3b4841978eac51`)
reports NGIO-NG `v1-6-3-0`, game `1-6-1170-0`, and a successful INI read.
That archive retains the nonempty `(2,-14)` leaf, but it does not attest the
current host's effective world filter, grid, prior progress, or an evaluation
of `(2,-9)`. A new native discriminator must capture those states again.

**Confirmed (independent production-core input audit):** a read-only harness
using `ScanPlugin`, `ResolveWinningRecords`, `DecodeLandscapeRecord`,
`BuildEffectiveLandscapeTextureLayout`, and
`DecodeLandscapeTextureRecord` confirms that winning LAND
`skyrim.esm:00A6D7` is supplied by Update.esm at offset 3,865,576 and
resolves its 12 effective slots to four present winning LTEX records, each
with zero GNAM occurrences: `skyrim.esm:00089B`, `06A1AF`, `06A1B1`
(Update.esm winners), and `06DE8E` (Skyrim.esm winner). Thus this target is
unconfounded by the separate missing-LTEX input gap. The harness does not
observe native runtime texture fallback or writer policy.

The ignored harness source SHA-256 is
`9fed3f37b7fe6eb7e8469d43cd72015d0564b6ce97bf421b65923e9edaf08628`,
binary SHA-256 is
`a61f751adb930a4bafdd018cfc328e5aadb4e8bbbd4aff8e483c7dc528750564`,
linked core archive SHA-256 is
`a72b0d2601835efbfb05e5812b341d9df402cb4796c2706adac8e3780a68d62d`,
and private output SHA-256 is
`dda99a1928abf219a04d48f827c1ea10041dc207d5e10897f44c2bc103e7c7cc`.
The input Skyrim.esm and Update.esm SHA-256 values are
`2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107`
and `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`.
Reproduce from the repository root:

```bash
c++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror \
  -I offline/include \
  .cache/session-2026-09-12/empty-cgid-target-core-check.cpp \
  build/offline-sep12/liboffline_grass_core.a -lz \
  -o .cache/session-2026-09-12/empty-cgid-target-core-check
.cache/session-2026-09-12/empty-cgid-target-core-check \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  > captures/private/sep12-empty-cgid-target-core-check.txt
build/offline-sep12/offline_cgid_inspect \
  captures/private/sep12-base-land-generated/Grass/Tamrielx0002y-009.cgid
```

## Controlled discriminator

After the current host's separately reviewed inert observer prerequisites are
re-established, run a native fixture in a fresh isolated prefix and private
capture root. Select two exterior LAND cells from the same load order: a
positive control with an already demonstrated nonempty CGID, and an empty
candidate whose resolved grass-parameter lists are independently confirmed
empty. Use the Tamriel pair above first. Freeze and hash the load order,
assets, settings, plugin artifacts, and
target form keys before launch. Do not place the outputs in a game/profile
Grass directory or publish them to a mod manager.

Record the active NGIO worldspace `skip`/`only` strings, runtime grid value,
progress state, `.fail` counters, and `MaxFailures` setting before interpreting
an absent target leaf. The pinned compiled defaults admit Tamriel and both
coordinates as direct task origins, but a particular run can still skip them.

Capture the configured `uGrids`, selected NGIO task coordinates, whether each
target was selected or merely marked done as a neighbor, native per-cell
generation entry where available, save-call entry/return for each produced
leaf, the actual destination pathname, and the final file/directory state.
A progress-file entry alone does not count as target completion. Reopen any
produced file with the strict CGID inspector;
record its size, type count, SHA-256, and exact decode/encode result. Preserve
all game-derived bytes only under ignored `captures/private/`.

The positive control must reach a native save call and publish its expected
nonempty document. The empty candidate must have confirmed empty parameter
selection and evidence that the engine actually evaluated that target cell,
whether as the selected task or inside a neighboring-grid generation call.
Scheduler progress alone cannot establish this. If either prerequisite fails,
the experiment is inconclusive rather than evidence for omission. With those
controls satisfied:

- Four bytes `00 00 00 00` and strict round trip confirm the offline empty
  document policy for this controlled native path.
- No leaf, together with observed target-cell evaluation and a captured
  skipped save call or successful no-file completion, confirms omission for
  this path.
- A differently framed leaf, failure marker, or attempted write error requires
  a new policy classification and must not be treated as either case.

Repeat the empty case in a second fresh output root to exclude stale-file or
resume effects. Report the exact runtime/build identities and observed call
branches. This experiment does not settle collision-modified output, other
load orders, or every possible definition of an empty cell. The current native
launch gate stays closed until the host prerequisite work is independently
completed.
