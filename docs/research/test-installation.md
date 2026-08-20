# Local stock-content test installation

- Status: Source remains unmodified; proxy-free symlink overlay launched
- Path within workspace: `Skyrim Special Edition/`
- Git status: Entire directory ignored
- Approximate size: 20 GiB

## Baseline identity

- `SkyrimSE.exe` corresponds to runtime `1.6.1170.0`.
- SHA-256: `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
- It is byte-identical to the currently installed Steam executable inspected in
  the initial runtime audit.
- SKSE `1.6.1170` loader and runtime DLL are present at the game root.
- The Data directory contains the base masters, official archives, Resource
  Pack, and Anniversary/Creation Club content.
- Inventory counts at audit time: 15 ESM, 65 ESL, 0 ESP, and 93 BSA files.
- `Skyrim.ccc` contains 74 entries.

## Clean aspects relevant to grass research

At audit time:

- `Data/Grass` does not exist and contains no prior GID/CGID output.
- `Data/SKSE/Plugins` does not exist and contains no SKSE plugins.
- There are no loose `Data/meshes` or `Data/textures` directories.
- There are no user ESP files in Data.

This makes the Data directory suitable as a controlled official-content baseline
before adding an explicitly documented fixture and oracle plugin.

## Existing non-stock root components

The root is not a perfectly pristine process environment. It already contains:

- `d3dx9_42.dll` and `d3dx9_42.log`.
- `flowchartx64.dll`.
- `VFSIndexer.log` and `VFSIndexer-requests.tsv`.
- `imgui.ini`.
- Creation Kit and related tools.

These files may reflect existing proxy/preloader instrumentation. They must be
accounted for before interpreting timing, file-access, or module-load results.
The installation is therefore described as **stock-content**, not wholly stock.

## Test isolation policy

Before the first oracle launch:

1. Record the loaded module list or establish a reversible way to exclude the
   existing proxy DLLs from the experiment.
2. Use a dedicated Proton prefix or otherwise isolate INI files, saves, logs,
   plugin lists, and Creation Club state from the normal play environment.
3. Install only the oracle DLL, its configuration, Address Library data, and one
   controlled fixture plugin.
4. Write all oracle output beneath ignored `captures/private/` or a dedicated
   ignored test-output directory.
5. Hash every input plugin/configuration and record the runtime version per run.
6. Never overwrite a generated capture; assign a monotonically increasing run ID.
7. Restore or discard the isolated test state after each fixture series.

## Suitability conclusion

This installation is suitable for oracle development after process/prefix
isolation is established. It should not be used for performance baselines until
the existing root proxy components are either excluded or proven inert.

## Validated isolated use

The runtime harness uses a separate project-private Proton prefix and a symlink
game overlay. It omits the source root's `d3dx9_42.dll`, `flowchartx64.dll`, VFS
Indexer files, and logs; it adds the GrassOracle DLL and the hash-verified
modlist Address Library only to the overlay. Runtime provenance confirmed that
`d3dx9_42.dll` resolved from Proton's `C:\windows\system32`, while
`flowchartx64.dll` was not loaded. The isolated 854x480 INIs persisted through
the run. Neither Fluorine nor Steam's Skyrim `compatdata/489830` prefix was used.

## Headless stage-1 validation

The stage-1 harness now runs the overlay inside Gamescope's headless backend at
`854x480` using project-owned Proton 10 compatdata. Before each run it removes and
recreates only `runtime/private/game-overlay/Data/Grass`, preventing an earlier
oracle run from supplying cache input. It also removes any private-overlay NGIO
DLL, NGIO config, and `PrecacheGrass.txt` before launch.

The stock-content source remains symlinked read-only in practice: generated logs,
INIs, registry state, DLLs, and grass output all live under ignored project-private
directories. After successful runs, process inspection showed the pre-existing
user Skyrim PID still running and no process belonging to the private prefix.

The minimal INI must include the stock `[Archive]` lists. Omitting them loads the
official plugins but leaves the grass placement scene-template prerequisite null;
restoring them makes direct placement work. Skyrim expands `SkyrimPrefs.ini` with
defaults during runtime, but the effective resolution remains `854x480` and each
expanded file is hashed with its capture.
