# Compile-plan NDJSON schema 1

- Status: Implemented diagnostic contract
- Producer: `offline_compile_plan`
- Framing: one complete JSON object per UTF-8 line

Every event contains integer `schema_version: 1` and string `event`. Consumers
must ignore fields they do not understand and reject a schema version they do
not support. Event order is deterministic after plugin scanning: resolution,
planning progress and supplier conflicts, optional geometry/assembly/preflight/write stages, sorted
worldspace inventory, sorted cell inventory, aggregate water resolution, then
completion. An `error` event terminates the run with a nonzero process result,
including option/settings failures before `start`.

Successful `offline_compile_plan --help`/`-h` and `--version` are control-plane
responses: they return zero and print human-readable text rather than schema-1
NDJSON, without reading plugins, settings, assets, or output directories. This
exception applies only to successful control output; execution and
execution-error runs retain the one-object-per-line schema-1 contract.

## Events

| Event | Stable purpose | Principal fields |
|---|---|---|
| `start` | Declare inputs, placement/scene modes, fixed parameter limits, anchor model, scheduling policy, worldspace scope, and initial estimate state | `compiler_version`, `plugins_total`, `input_bytes_total`, `placement_mode`, `scene_query_mode`, `grass_anchor_model`, `max_grass_types_per_texture`, `max_grass_params_per_anchor`, `scheduling_policy`, `worldspace_scope`, `ngio_worldspace_filter_status`, `ngio_direct_task_grid_status`, `estimated_output_bytes`, `estimate_status` |
| `settings-input` | Record one explicitly supplied and immutable-read INI source in caller precedence order | `index`, `path`, `bytes`, `sha256`, `precedence` |
| `setting` | Report one effective typed grass setting and its provenance | `section`, `key`, `raw`, `effective`, `source_kind`, `source`, optional input/line, precedence labels |
| `asset-source` | Record one explicit loose/BSA source in caller priority order | `index`, `kind`, `path`, `priority` |
| `plugin-input` | Identify the exact immutable plugin snapshot and explicit load-order position | `index`, `path`, `plugin`, `bytes`, `sha256`, `precedence` |
| `grass-geometry` | Record one encountered GRAS model resolution | GRAS FormKey, normalized path, asset provenance, asset bytes/SHA-256, root/child types and exact mesh counts |
| `progress` | Report measured work in one stage | `stage`, `completed`, `total`, `eta_seconds`; scan adds `plugin`, plan adds `cells_discovered`, write adds exact byte totals |
| `resolution` | Report winning load-order record count | `winning_records` |
| `landscape-failure` | Report a winning LAND omitted before a cell job can be built | LAND and optional CELL FormKey, `status`, `error` |
| `land-supplier-conflict` | Expose distinct current LAND winners associated with one resolved CELL, without selecting the native supplier | worldspace/CELL FormKeys, `winning_cell_source`, `candidates`, `candidate_scope`, `order_semantics`, `native_supplier_status` |
| `generation-preflight` | Report whole-run semantic/filename/resume validation before output is touched | cell/destination/failure counts, resume identical/missing counts and bytes, exact bytes, explicit empty-cell policy, `worldspace_scope`, `ngio_worldspace_filter_status`, `ngio_direct_task_grid_status` |
| `output` | Declare the validated output directory and write policy | `path`, `directory_created`, `write_mode` (`create-new`, `replace-existing`, or `resume-identical`) |
| `worldspace` | Inventory a planned worldspace | `form_key`, `editor_id`, cell/grass-cell counts, min/max cell coordinates |
| `cell` | Inventory one effective LAND job, logical placement, assembly, and optional publication | worldspace/cell/LAND FormKeys, coordinates, safe cache filename/status, water provenance/status, decoded LAND presence, raw/effective layer counts, anchor-selection counts/status, placement/assembly/publication status and counters, canonical `assembly_sha256` |
| `water-resolution` | Aggregate all effective-water outcomes | one count for every `WaterResolutionStatus` spelling |
| `complete` | Report final planning totals and elapsed time | worldspace/cell/LAND/definition counts, omitted LANDs, unresolved texture cells/layers, invalid-filename counts, aggregate overwrite/selection/cap counts, published/reused file and byte counters, scheduling and output-estimate state, `worldspace_scope`, `ngio_worldspace_filter_status`, `ngio_direct_task_grid_status`, `elapsed_seconds` |
| `error` | Explain a terminal input/decode/resolution failure | `message` |

FormKeys use `plugin-name:XXXXXX` text with the origin plugin and uppercase
minimum-width local ID. Optional numeric or FormKey fields are JSON `null` when
unavailable. Effective water status distinguishes valid no-water from malformed
or unresolved input rather than overloading `null`.

`land-supplier-conflict` events follow job formation and precede optional
generation stages. They are available in ordinary planning, without assets or
an output directory. They report only successfully formed jobs sharing one
resolved worldspace/CELL and containing distinct LAND FormKeys. Omitted LANDs
remain `landscape-failure` events; this is not a complete override history.

Each candidate reports its resolved `landscape`, source-encoded `raw_form_id`,
`source_plugin`, `source_plugin_index`, `record_index`,
`record_header_offset`, `payload_offset`, `payload_size`, `header_flags`,
`raw_worldspace_form_id`, `raw_cell_form_id`, `child_group_type`, and
`is_form_key_winner:true`. The `winning_cell_source` identifies the current
CELL winner and its record provenance. Source indexes join the immutable
`plugin-input` events, which carry file paths and SHA-256 hashes. Record
indexes are zero-based physical record order including TES4; byte offsets
refer to the serialized plugin, and header flags are distinct from LAND DATA
flags.

`candidate_scope:"current-form-key-winners-only"` excludes superseded
same-FormKey records. Candidates are ordered by source plugin index then
record index, with `order_semantics:"serialized-input-provenance-only"` and
`native_supplier_status:"unresolved"`. Neither source order nor the winning
CELL's source chooses a LAND here. Existing placement and publication rules
remain unchanged; see [ADR-0116](../decisions/0116-observational-land-supplier-diagnostics.md).

The start event's `max_grass_types_per_texture` is the resolved value of
Skyrim's unusually spelled `[Grass] iMaxGrassTypesPerTexure`. The CLI accepts
the preferred `--max-grass-types-per-texture` and historical
`--max-grass-types-per-texure` spellings; both resolve the same value while
setting provenance retains the exact caller spelling. The inclusive
local stop means value two admits up to three non-null GNAM occurrences from
one texture. `max_grass_params_per_anchor:16` is the independent hard total.
`scheduling_policy:"deterministic-offline-worldspace-y-x"` describes only the
CLI's reproducible job inventory order; it is not a claim about Skyrim's native
cross-job execution or RNG interleaving.
The `start`, `generation-preflight`, and `complete` events explicitly say
`worldspace_scope:"all-winning-primary-land-jobs"`,
`ngio_worldspace_filter_status:"not-applied"`, and
`ngio_direct_task_grid_status:"not-applied"`. The project includes winning
primary-LAND jobs even in worlds omitted by NGIO-NG's compiled pregeneration
defaults or outside its direct `[-64,64]` task square. An explicit
`--grass-control-ini` can supply collision settings but does not apply its
worldspace `skip`/`only` filters. These fields distinguish
project inventory from native task selection; see
[ADR-0114](../decisions/0114-explicit-all-land-worldspace-scope.md) and the
[bounded scope experiment](../experiments/ngio-worldspace-generation-scope.md).
The scope label describes scheduling selection among jobs the planner can
construct. A winning LAND lacking required context is emitted separately as
`landscape-failure` and counted in `complete.omitted_landscapes`; it is not a
cell job or a silently filtered worldspace.
An exterior CELL with no winning LAND is also outside this project's job
model; see the [no-LAND experiment](../experiments/cgid-no-land-cell-publication.md).

`scene_query_mode:"primary-terrain-only"` means this CLI invocation supplied no
scene query after slope acceptance. It is not a claim that the loaded CELL has
no collision. In this mode every cell and complete-event
`placement_scene_queries`, `placement_scene_accepted_unchanged`,
`placement_scene_rejected`, `placement_scene_relocated`,
`placement_scene_unsupported`, and `placement_scene_errors` value is zero. The
core defines these counters for an injected backend. The explicit
collision-ray-placement-preflight mode advertises them as
project-normalized-legacy-ray diagnostics; it still does not change the
terrain-only meaning of invocations without that opt-in mode.

For a cell, `layers` is the number of decoded BTXT/ATXT declarations.
`effective_texture_slots` counts populated fixed slots after last-BTXT-per-
quadrant and last-ATXT-per-quadrant/slot replacement. `overwritten_base_layers`,
`overwritten_alpha_layers`, and their sum `dropped_texture_layers` report that
replacement loss. `grass_texture_layers` and `grass_links` count effective
resolved slots with nonempty GNAM lists and their ordered GNAM occurrences,
respectively; `grass_types` remains a distinct selected-FormKey summary.

The `*_anchor_*` fields aggregate the fixed 256-anchor traversal. An alpha slot
is inactive when all nine sampled bytes are at most 25. Inactive slots and their
ordered links are reported separately. `selected_anchor_grass_links` counts
parameter occurrences after local and total limits, so duplicate GNAM entries
remain distinct. `per_texture_capped_anchor_links` and
`total_capped_anchor_links` report links rejected by the corresponding stop
test. `grass_link_selection_status` is `empty`, `ready`, or `capped`. A missing
nonzero effective texture is retained in `unresolved_texture_layers` but is a
confirmed null fixed-slot write that Skyrim skips before GNAM traversal and
parameter capacity; it does not make placement fail. These are
parameter-selection diagnostics, not candidate, accepted-instance, CGID patch,
or output-file counts.

Without `--compile-base-land`, placement fields are zero/not-requested and
`estimated_output_bytes` remains `null` with
`estimate_status:"waiting-for-placement-model"`. The opt-in mode reports real
candidate, density-pass, water/slope rejection, accepted-instance, and logical
payload-byte counts. `placement_type_summaries` preserves first-encounter order,
runtime FormIDs, quadrant totals, and a defined little-endian FNV-1a packed-word
diagnostic. It is not a cryptographic hash.

Compile-mode planning progress deliberately reports `eta_seconds:null` while
candidate work is concentrated in LAND records and no representative placement
throughput model exists. Scan-stage ETA remains measured. Consumers must keep
an ETA unavailable rather than presenting the much cheaper winning-record scan
rate as a placement estimate.

Logical payload bytes exclude paths, type headers, group headers, and bounds.
Therefore logical-only mode retains `estimated_output_bytes:null` with
`estimate_status:"waiting-for-mesh-assembly"`. `--generate-grass` resolves
encountered model metadata, performs a complete validation assembly, and emits
`generation-preflight.exact_output_bytes` before creating or writing the output
directory. The complete event then reports the same exact estimate plus files
attempted/published/failed and published bytes. Successful publication uses
`estimate_status:"exact-published"`. Failed states distinguish
`"incomplete-preflight"`, `"exact-preflight-publication-blocked"`, and
`"exact-publication-partial"`.

Generation uses two deterministic placement/assembly passes after initial job
discovery. The first validates every semantic result and exact byte count; the
second recomputes each cell and refuses publication if the SHA-256 of its full
canonical encoding or its semantic totals changed. All filenames are checked
in an ASCII-folded Windows-compatible namespace before output preparation.
All policies reject unsafe `.cgid` leaves, duplicate case-folded leaves,
case-mismatched planned destinations, and stale unplanned `.cgid` files.
Create-new additionally rejects an exact existing planned leaf;
replace-existing permits that exact spelling; resume-identical requires its
exact canonical bytes. Thus every known namespace or inventory conflict causes
zero file attempts. A later unexpected filesystem failure can still leave
earlier atomic files published and marks all remaining cells
`blocked-after-write-failure`.

A case-mismatched planned destination is a per-cell preflight failure, so the
stream continues through cell inventory and `complete`. A stale unplanned leaf
is a run-level inventory failure and terminates with `error` before output-run
preparation. Consumers must accept both documented terminal shapes.

With `--resume-identical`, generation preflight additionally emits
`preflight_identical_files`, `preflight_missing_files`, and
`preflight_identical_bytes`. An existing exact-spelling planned leaf is
classified as reusable only when `CompareExistingCgidFile` confirms exact
canonical bytes. A successful reused cell has
`publication_status:"reused-identical"`; it is not a publication attempt.
The final event adds `files_reused`, `reused_bytes`, and
`files_revalidation_failed`. `files_attempted`, `files_published`,
`files_failed`, and `published_bytes` retain their actual-write meanings.
`estimate_status` may be `exact-resumed` or `exact-published-and-resumed` for
successful mixed/all-existing resume. Resume uses create-new atomic delivery
for missing leaves and never overwrites an existing leaf.

Resume comparison is bounded by the expected canonical byte count and fixed-size
reads. It is an offline identity policy, not a native Skyrim cache-reuse claim;
ordinary path revalidation remains subject to ADR-0013's hostile-race
limitation.

The default `empty_cell_policy:"reject-unverified-empty-cgid"` blocks ready
zero-type cells without preparing output. Supplying
`--allow-unverified-empty-cgid` changes it to
`"write-four-byte-cgid-explicit-opt-in"` and publishes the codec's valid four-
byte zero-type document; neither spelling claims native generation always
creates that leaf.
Cell events now include `raw_worldspace_flags` (one-byte WRLD DATA or null).
The generation-preflight event includes `no_grass_worldspace_policy`, either
`reject-unverified-no-grass-worldspace` or
`write-nonempty-cgid-explicit-opt-in`. A nonempty flagged cell without the
opt-in reports `unverified-no-grass-worldspace-policy` and blocks all output
before preparing the Grass directory. See
[ADR-0111](../decisions/0111-gate-unverified-no-grass-worldspace-output.md).
A missing winning DATA field reports `missing-worldspace-data-flags` and
also blocks output regardless of policy opt-ins.
The generation-preflight event also reports `missing_ltex_policy` as
`reject-unverified-missing-ltex` or
`allow-unresolved-ltex-explicit-opt-in`. A cell with unresolved effective
texture slots reports `unverified-missing-ltex-policy` unless the caller
supplies `--allow-unverified-missing-ltex`; see
[ADR-0112](../decisions/0112-gate-unresolved-land-texture-output.md).
The cell event's `unresolved_texture_form_keys` array lists distinct missing
LTEX FormKeys in sorted order; `unresolved_texture_layers` retains the
number of effective layer slots, which can exceed the array length.

Requested placement returns a nonzero process result if any cell has a non-
ready status or a winning LAND is omitted for missing context/coordinates.
Generation also returns nonzero for any assembly, destination, or publication
failure. The complete event is still emitted for nonterminal per-cell failures
so automation can inspect the run.

Settings are never auto-discovered. Precedence is compiled defaults, followed
by repeatable `--settings-ini` inputs left-to-right, followed by typed flags.
This is labeled `explicit-cli-order`; `native_ini_precedence_status` remains
`unverified` rather than claiming Skyrim.ini/SkyrimCustom.ini behavior.
Each `settings-input.bytes` and lowercase `settings-input.sha256` describes the
single bounded byte snapshot actually parsed, not a later reread of its path.

## Collision logical-CGID assembly diagnostic

The explicit collision-cgid-assembly-preflight mode requires the
collision-ray-placement-preflight mode and its typed settings. It adds
collision_cgid_assembly_requested, collision_cgid_assembly_ran,
collision_cgid_assembly_policy, collision_cgid_assembly_measured_bytes,
collision_cgid_assembly_encoded_bytes, collision_cgid_assembly_validation_status,
collision_cgid_assembly_round_trip_status,
collision_cgid_assembly_native_empty_policy_established,
collision_cgid_assembly_publication_authorized, and
collision_cgid_assembly_output_written to cell events. The
collision-cgid-assembly-summary event reports ready, blocked, failed, logical
type/patch/instance, encoded-byte, and empty-output totals. It carries
project-normalized-collision-logical-cgid evidence only; native scene
completeness, equivalence, publication authorization, and native empty-cell
policy remain false.

The mode reuses the existing geometry catalog, logical assembler, encoder,
strict decoder, measurement, and byte-exact round-trip paths. Encoded bytes
remain in memory for one cell and their SHA-256 is reported per cell. No
output path is validated or created, and no CGID/private/staging artifact is
written. Semantic provider non-readiness is blocked/not-run; operational
geometry, counter, codec, resource, and scene failures return nonzero and
omit the complete event.

## GUI contract

A GUI is a thin reader of this stream. It may calculate presentation percentages
from `completed/total`, display the supplied ETA, list worldspaces and cells,
show explicit unsupported states, and use generation's exact byte totals.
Inventory is not publication: `publication_status:"published"` represents a
newly published file, while `publication_status:"reused-identical"` represents
an already-satisfied file. The write-stage counters distinguish those outcomes.
