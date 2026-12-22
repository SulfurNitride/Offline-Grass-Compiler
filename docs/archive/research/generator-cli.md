# Primary-LAND generator CLI

- Status: Implemented bounded generator
- Producer: `offline_compile_plan --generate-grass`
- Version: `OfflineGrassCore 0.2.1`

## Control-plane contract

`offline_compile_plan --help` (or `-h`) prints stable human-readable usage and
returns zero without inspecting plugins, settings, asset sources, or output
directories. `--version` likewise returns zero and reports the configured
`OfflineGrassCore` version. These successful control paths are not schema-1
NDJSON; schema-1 framing applies to execution and execution-error runs.

Execution options must precede the explicit plugin load order. The first
non-option starts that order, so later option-looking tokens are plugin paths.
`--generate-grass` implies `--compile-base-land`, generation policy/source flags
are rejected without generation, generation requires at least one explicit
`--asset-source`, and every execution requires at least one plugin. Unknown or
malformed execution options remain one schema-1 `error` object with a nonzero
exit status.

## Command contract

Generation requires an absolute output path whose final component is exact
`Grass`, one or more explicit asset sources in highest-to-lowest priority order,
and the enabled plugin load order in first-to-last order:

```bash
./build/offline-native/offline_compile_plan \
  --generate-grass "/absolute/output/Grass" \
  --asset-source "loose=/highest/priority/Data" \
  --asset-source "bsa=/next/archive.bsa" \
  --asset-source "bsa=/lower/archive.bsa" \
  [grass setting options] \
  Skyrim.esm Update.esm [later plugins ...]
```

The CLI does not inspect `plugins.txt`, a Steam installation, Proton prefix,
MO2/Vortex profile, registry, or user INIs. The caller owns both plugin and
asset order. A loose source is a Data-style directory; a BSA source must be a
named Skyrim SE version-105 archive. Compressed entries require the pinned LZ4
dependency from `offline/vcpkg.json`.

Settings retain the existing explicit contract: compiled defaults, then
repeatable `--settings-ini` files left-to-right, then typed flags. The preferred
CLI spelling is `--max-grass-types-per-texture`; the historical
`--max-grass-types-per-texure` remains accepted for compatibility with Skyrim's
`iMaxGrassTypesPerTexure` key. Both set the same value while event provenance
retains the exact spelling used. No input is edited.

`--resume-identical` is an additional generation-only policy and cannot be used
with `--replace-existing`. It scans the complete planned namespace and compares
every exact-spelling existing leaf byte-for-byte with its canonical encoding.
Only missing planned leaves are published with create-new semantics. A
mismatch, read failure, unsafe/case-conflicting leaf, or stale unplanned CGID
fails preflight before any write. Every reused leaf is compared again after the
repeat assembly pass; a changed or missing candidate fails and blocks remaining
publication. This is an offline safety policy, not observed native Skyrim
resume behavior.

## Safety and publication

The first placement pass discovers the GRAS models that are actually
encountered. The next pass resolves their assets, assembles every ready cell,
validates every filename and destination collision, and computes exact total
bytes. Output is not prepared if any semantic cell fails. Publication repeats
placement/assembly and compares a SHA-256 of the complete canonical encoding,
in addition to its semantic totals, before the file enters the same-directory
atomic writer.

Default mode is create-new. Every existing destination is detected before the
first attempted write, and no file is overwritten. `--replace-existing` permits
replacement only when the existing leaf has the exact planned spelling.
`--resume-identical` never replaces an existing leaf. All policies reject unsafe
`.cgid` leaves, duplicate or mismatched case-folded names, and stale unplanned
`.cgid` leaves before writing. No policy deletes unrelated non-CGID files or
recursively cleans the directory. A surprise I/O failure may leave a hybrid of
earlier new leaves and later old leaves in replacement mode, but a partial
individual CGID is never published and remaining cells are explicitly blocked
in the event stream.

The default rejects a ready zero-type cell without preparing output because
native file-versus-omission behavior has not yet been observed. The caller must
explicitly supply `--allow-unverified-empty-cgid` to select the codec's
canonical four-byte document; that selection is emitted as
`empty_cell_policy:"write-four-byte-cgid-explicit-opt-in"`.
The current compiler separately rejects a nonempty project CGID when the
winning WRLD DATA carries `NoGrass`. The explicit
`--allow-unverified-no-grass-worldspace` flag retains those project bytes for
comparison; it is not native writer validation. See
[ADR-0111](../decisions/0111-gate-unverified-no-grass-worldspace-output.md).
If winning WRLD DATA is absent, generation refuses the job regardless of
opt-in; diagnostic parsing still reports the missing field.
Unresolved effective LAND texture links are a separate default refusal.
`--allow-unverified-missing-ltex` preserves the project's current grassless
interpretation for controlled comparison without claiming a native fallback;
see [ADR-0112](../decisions/0112-gate-unresolved-land-texture-output.md).
Per-cell events include the distinct unresolved LTEX FormKeys as well as the
number of affected effective layer slots.

The planner considers every nondeleted winning primary-LAND record in the
supplied load order. When distinct LAND FormKeys form jobs for one resolved
CELL, a `land-supplier-conflict` event exposes their source records and the
winning CELL's source. It is available during ordinary planning as well as
generation. Its source-plugin/record order is provenance only; the native
supplier remains unresolved and duplicate output still refuses. See the
[event schema](../../research/cli-event-schema.md).

A record that cannot form a cell job is reported as a
`landscape-failure`. For constructed jobs, the
`worldspace_scope:"all-winning-primary-land-jobs"`,
`ngio_worldspace_filter_status:"not-applied"`, and
`ngio_direct_task_grid_status:"not-applied"` fields distinguish this project
scope from NGIO-NG pregeneration's worldspace `skip`/`only` filters and direct
`[-64,64]` task square. Those scheduling constraints are not applied by the
current compiler, including when `--grass-control-ini` supplies collision
settings. Under pinned NGIO-NG
compiled defaults, one two-master and 460 five-master project jobs lie in
skipped worlds, while a disjoint 17,742 five-master zero-type Solstheim jobs
lie outside the direct task square. The actual user configuration and native
per-cell saves remain unknown. See the [scope experiment](../experiments/ngio-worldspace-generation-scope.md)
and [ADR-0114](../decisions/0114-explicit-all-land-worldspace-scope.md).

## Progress and GUI seam

Schema-1 NDJSON reports scan, plan, assembly, and write stages; explicit assets
and resolved geometry; current worldspace/cell inventory; per-cell placement,
assembly, publication status, and canonical SHA-256; exact preflight bytes;
running published bytes; measured ETA; and terminal file counters. The final
stock two-master run published 15,648 files and exactly 438,678,257 bytes in
19.70 seconds.

Resume adds `write_mode:"resume-identical"`, preflight identical/missing file
counts, per-cell `publication_status:"reused-identical"`, and separate
`files_reused`/`reused_bytes` counters. `files_attempted` and
`files_published` continue to count actual publication attempts and published
files; `published_bytes` counts bytes from those publications.
`estimated_output_bytes` remains the full canonical corpus total. Successful
all-existing resume therefore has zero attempts, zero published files, and
zero published bytes while satisfying every planned cell.

## Controlled stock validation

**Confirmed (historical publication, before the NoGrass and missing-LTEX
gates):** The pinned-LZ4 executable was run against the explicit stock
`Skyrim.esm` plus `Update.esm` load order with caller-ordered
`Skyrim - Meshes1.bsa`, then `Skyrim - Meshes0.bsa`, and the explicit
`--allow-unverified-empty-cgid` policy. Create-new produced 15,648 files and
438,678,257 bytes. The same command with `--resume-identical` reused all files
with zero attempts and an unchanged sorted-leaf manifest. A same-size
byte-mismatch was classified as `resume-preflight-mismatch` before publication;
a one-missing-leaf run published exactly one file and reused the other 15,647.
The complete corpus passed the existing strict inspector with four workers
and exact byte round trips for all 15,648 files. Repeating that corpus with
the current CLI requires all three explicit unverified-policy opt-ins; the
independent [NoGrass](../experiments/cgid-no-grass-worldspace-publication.md)
and [missing-LTEX](../experiments/cwtesthold-missing-ltex-000844.md) gates
keep their native questions open.

This is controlled offline CLI evidence for the primary-LAND path only. It does
not validate native Skyrim resume behavior, collision filtering, scene
membership, loader conversion, or query semantics.

A future GUI should execute this command and render the stream. It should not
reimplement load-order, asset, placement, assembly, or filesystem policy.

## Accuracy boundary

This mode reproduces the retained native target fixture's 7,781 packed
instances, with the documented allocator-derived auxiliary-field exception;
the broader stock corpus has project-internal byte reproducibility, not a
native per-cell equivalence proof. Its start event explicitly reports
`scene_query_mode:"primary-terrain-only"`; all scene-query counters are zero
because the CLI does not yet inject a backend. It therefore does not construct
the loaded reference/Havok scene used by NGIO collision and cliff relocation,
or claim support for arbitrary legacy NIF roots. The guarded Soul Cairn
missing-VHGT initializer has a separate bounded
[checkpoint](../experiments/soul-cairn-missing-vhgt-initialization.md). The
CGID triangle-total word is deterministic canonical zero because Skyrim's grass
constructor supplies uninitialized allocator residue; loader/render equivalence
still has a separate designed experiment.

Resume's directory and leaf checks are ordinary path-based revalidation. They
catch ordinary changes between preflight and publication but do not claim
hostile-race-proof handles, as bounded by ADR-0013 and ADR-0016.
