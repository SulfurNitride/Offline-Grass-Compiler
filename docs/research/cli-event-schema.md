# The compiler's event stream (schema 1)

`offline_compile_plan` prints one JSON object per line on stdout. The MO2
plugin reads it, so changing an event is a change to a public interface:
`scripts/hash-lock.sh` fingerprints the stream as well as the files.

Rules:

- Every object has `schema_version` (1) and `event`. Ignore events and fields
  you do not know.
- The order is the same on every run, apart from scan progress.
- `--help` and `--version` print plain text instead.
- An `error` event ends the run with a nonzero exit code. A cell that cannot be
  built does not: it is left out and reported (`failed-cells`,
  `landscape-failure`), and the exit code is 0. Only when no cell at all could
  be built is the exit code nonzero. A build succeeded when the exit code is 0
  and `complete.files_failed` is 0.
- FormKeys are `plugin.esp:XXXXXX`: the plugin that defines the record, in
  lower case, and its local ID.

## Events, in order

| Event | Says | Main fields |
|---|---|---|
| `start` | what is being built | `compiler_version`, `plugins_total`, `input_bytes_total` |
| `asset-source` | each loose folder or BSA, highest priority first | `index`, `kind`, `path` |
| `settings-input`, `setting` | each settings file read; each grass setting in effect and where it came from | `path`, `sha256`; `key`, `effective`, `source_kind`, `source`, `source_line` |
| `plugin-input` | each plugin in load order | `index`, `plugin`, `path`, `bytes`, `sha256` |
| `progress` | stages `scan`, `plan`, `assemble`, `write` | `stage`, `completed`, `total`, `eta_seconds` (or null) |
| `resolution` | winning records in the load order | `winning_records` |
| `worldspace-parent-unresolved` | a parent that does not exist and is not needed; ignored | `plugin`, `worldspace`, `raw_parent_form_id` |
| `missing-grass-model` | a grass type left out, as the game does | `grass`, `model_path` |
| `unreadable-grass-model` | a grass type left out with `--skip-unreadable-grass-models` | `grass`, `model_path`, `source`, `error` |
| `landscape-failure` | a LAND record no cell can be made from; that cell is left out | `landscape`, `cell`, `plugin`, `path`, `status`, `error` |
| `object-settings` | the ray-cast settings in use (object-aware) | `height`, `depth`, `layer_mask`, `width`, `cliff_instances`, `ignored_instances`, `improved…`, `warnings` |
| `object-scene` | the collision scene (object-aware) | `references`, `instances`, `models`, `missing_asset`, `undecoded_model`, `unsupported`, `visual_…` |
| `object-capsule-radius` | NGIO's check radius, per game launch it models | `launch`, `radius`, `source`, `cell` |
| `land-supplier-conflict` | several LAND records for one cell | `worldspace`, `cell`, `candidates` |
| `ngio-task-grid` | which cells NGIO's schedule loads, per worldspace | `editor_id`, `centers`, `kept_jobs`, `omitted_jobs` |
| `grass-geometry` | each grass mesh used and where it came from | `grass`, `model_path`, `source_location`, `asset_sha256`, `triangle_count`, `vertex_count` |
| `generation-preflight` | the checks before anything is written | `cells`, `unique_destinations`, `omitted_…`, `failed_cells`, `blocked_cells`, `exact_output_bytes` |
| `output` | the output folder; only when the checks passed | `path`, `directory_created`, `write_mode` |
| `worldspace` | totals per worldspace | `editor_id`, `cells`, `grass_cells`, `min_x` … `max_y` |
| `cell` | everything about one cell (one line per cell: many) | coordinates, `cache_filename`, water, layer, anchor and placement counts, `assembly_status`, `assembly_sha256`, `publication_status`, `publication_error` |
| `water-resolution` | how many cells got their water height which way | one count per status |
| `missing-height-land-worldspace`, `missing-height-land` | cells without height data, set to the worldspace's default | `cells`, `default_land_height`, `unresolved_default_cells` |
| `out-of-range-master-references` | FormIDs that point past the plugin's master list | `plugin`, `references` |
| `failed-cells` | cells left out because they cannot be built, per reason, worldspace and set of plugins | `status`, `error`, `water_status`, `worldspace_editor_id`, `cells`, `examples`, `records` (each record that decides the cell, with the `plugin` and `path` that changed it last; the likely cause first) |
| `object-aware-summary` | the object checks made | `checks`, `rejections`, `cliff_relocations` |
| `phase-times` | time per step, with the slowest item | `phases`, `object_scene_build_seconds`, `total_seconds` |
| `complete` | the final totals | `files_published`, `files_failed`, `published_bytes`, `elapsed_seconds` |
| `error` | why the run stopped | `message` |

## `cell.publication_status`

| Value | Meaning |
|---|---|
| `published` | the file was written |
| `omitted-native-empty` | no grass: the game writes no file either |
| `omitted-native-no-grass` | the worldspace is flagged *No Grass* |
| `omitted-native-superseded-land` | another LAND record supplies this cell |
| `skipped-duplicate-destination` | two LAND records of one plugin claim one file; neither is written |
| `skipped-failed-cell`, `missing-worldspace-data-flags`, `invalid-filename` | the cell cannot be built and was left out; `publication_error` says why |
| anything else | this cell failed or was blocked; `publication_error` says why |

Some fields are fixed text left from earlier versions (`placement_mode`,
`scene_query_mode`, `collision_…`, `…_policy`, `reused_…`). They stay so that
schema 1 does not change; new consumers should not use them.

The [version of 2026-10](../archive/research/cli-event-schema-2026-10.md)
explains the anchor, layer and conflict fields in detail, along with options
that no longer exist.
