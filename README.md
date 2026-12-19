# Offline Grass Compiler

Builds Skyrim Special Edition grass caches (`Data/Grass/*.cgid`) for a load order
in seconds, without launching the game.

Grass caches are normally generated in-game with
[No Grass In Objects](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG)
(NGIO): the game loads every exterior cell, which takes a long time and often
crashes along the way. This compiler reads the plugins, landscape and grass
models directly and writes the same files.

## Goal

1. **Engine Matching:** produce the same bytes the game engine writes. *(v1)*
2. **Object-aware:** keep grass out of rocks, floors and buildings, so it is
   placed where it belongs. *(in development)*

## Status (v1.0.0)

Engine Matching is checked against real engine runs, file by file:

| Load order | Engine files compared | Result | Compile time |
|---|---|---|---|
| Vanilla (5 masters) | 7,610 | every file the engine reproduces matches byte for byte | about 5 s |
| Frostbound (190 plugins) | 7,371 | all 5,678 files that three engine runs agree on match byte for byte | about 5 s |

The engine itself does not always write the same cache: crashes and restarts
during NGIO's run change some cells. Where engine runs disagree, the compiler
matches one of them. NGIO's in-game generation of the same list takes about
15 minutes.

**Not supported yet:**
- NGIO's ray cast (object avoidance), which is stage 2.
- Skinned or triangle-strip grass models in the old Skyrim LE NIF format
  (ordinary LE `NiTriShape` models are supported).
- A Vortex extension (an MO2 plugin is in [mo2-plugin](mo2-plugin/README.md)).

Anything the compiler cannot reproduce exactly is reported in its output
instead of being guessed. See [docs/STATUS.md](docs/STATUS.md) and
[docs/FINDINGS.md](docs/FINDINGS.md).

## Usage

**Mod Organizer 2:** the plugin in [mo2-plugin](mo2-plugin/README.md) adds
*Tools > Offline Grass Compiler*, which builds the caches for the active
profile and installs them as a mod.

**Command line:** download `offline_compile_plan` for Windows or Linux from the
[releases](https://github.com/SulfurNitride/Offline-Grass-Compiler/releases).

For an MO2 instance, generate the input list, then compile:

```sh
python3 scripts/mo2-compile-args.py "/path/to/MO2 instance" "Profile name" > inputs.txt
offline_compile_plan --mode engine-matching --generate-grass /abs/path/to/output/Grass @inputs.txt
```

`@inputs.txt` lists the plugins in load order, the asset sources (loose mod
folders and BSAs) and the INI files, one argument per line. Put the generated
`Grass` folder in a mod and enable *Use-grass-cache* in NGIO.

Run `offline_compile_plan --help` for every option.

## Building

- **Linux:** `cmake -S offline -B build/offline && cmake --build build/offline`.
  Needs a C++20 compiler, zlib and OpenSSL (OpenSSL is used only by research
  targets). lz4 is optional but needed for compressed BSAs.
- **Windows (cross-built from Linux):** `scripts/build-offline-windows.sh`.

## Documentation

- [docs/STATUS.md](docs/STATUS.md): current checkpoint.
- [docs/FINDINGS.md](docs/FINDINGS.md): conclusions, with evidence labels.
- [docs/experiments/engine-reference-sweep.md](docs/experiments/engine-reference-sweep.md):
  how parity is measured.
- [docs/decisions/](docs/decisions/): architecture decisions.
- [docs/RESEARCH_HISTORY.md](docs/RESEARCH_HISTORY.md): the previous README.

## License

[GPL-3.0](LICENSE).
