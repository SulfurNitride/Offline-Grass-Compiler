# Offline Grass Compiler

Builds grass for Bethesda games from your load order, in seconds and without
launching the game.

| Game | What it does |
|---|---|
| **Skyrim Special Edition** | Writes the grass caches that NGIO makes in game. This page. |
| **Fallout: New Vegas** | Denser and distant grass, kept out of objects, and an optional distant view (LOD): [fallout-nv](fallout-nv/README.md) |
| **Oblivion** *(first release)* | The same, and optional distant land, objects and trees: [oblivion](oblivion/README.md) |

## Skyrim Special Edition

Builds Skyrim Special Edition grass caches (`Grass/*.cgid`) for your load order
in seconds, without launching the game.

Normally grass caches are generated in game with
[No Grass In Objects](https://github.com/DwemerEngineer/No-Grass-In-Objects-NG)
(NGIO), which loads every exterior cell, takes 15 minutes or more and often
crashes along the way. This tool reads your plugins, landscape and meshes
directly and writes the same files.

## Modes

| Mode | What you get | Matches the game |
|---|---|---|
| **Match Vanilla** | The caches the game itself writes | byte for byte |
| **Match NGIO** | Grass kept out of rocks and buildings, like an NGIO precache | about 97% of cells |
| **Grass cliffs** *(beta, Match NGIO option)* | Grass moved onto cliffs, like NGIO's grass cliffs | about 95% of cells |
| **Improved** *(beta)* | Match NGIO with less grass clipping through objects | by design, no |

**Improved** starts from Match NGIO and also removes grass inside rocks,
cliffs, tree trunks and solid objects that have no collision (driftwood,
branch piles), while keeping grass under bridges and overhangs that has room
above it. It removes about 3.5–7% more grass than Match NGIO on the test lists.

A 190-plugin list builds in about 4 seconds; a 1,135-plugin list in about
12 (Linux, 16 threads).

## Usage

**Mod Organizer 2:** unzip `OfflineGrassCompiler-Skyrim-…-MO2.zip` from the
[releases](https://github.com/SulfurNitride/Offline-Grass-Compiler/releases)
into MO2's `plugins` folder, then use *Tools > Offline Grass Compiler*. The
result is installed as a new mod. After the build it can pack the cache
into a BSA with an empty ESL plugin (one archive instead of thousands of
files; light plugins do not count toward the plugin limit). Packed caches
need NGIO's *Only-load-from-cache* on. See [mo2-plugin](mo2-plugin/README.md).

**Vortex:** drop `OfflineGrassCompiler-Skyrim-…-Vortex.zip` on Vortex' *Extensions*
page and restart it, then press *Build grass* on the *Mods* page. There is one
for each game. See [vortex-extension](vortex-extension/README.md).

**Command line:**

```sh
offline_compile_plan --mode object-aware --ngio-extend-grass-count --game "/path/to/Skyrim Special Edition" --generate-grass /full/path/Grass
```

**[The command line guide](docs/COMMAND_LINE.md)** has examples for Windows and Linux and
for all three games, the options, and how to use it with Mod Organizer.

In game, keep NGIO installed with *Use-grass-cache* on.

## Slow writing on Windows

On Windows, antivirus real-time scanning (Windows Defender included) checks
every new file, and a build writes thousands of small cache files. If the
log's *Time by step* shows *Write files* taking most of the time, add your
MO2 `mods` folder as an exclusion (*Windows Security > Virus & threat
protection > Manage settings > Exclusions > Add an exclusion > Folder*).
Everything else in the build is unaffected.

## Limitations

**Checked on Linux, run on Windows.** Every result here was checked on Linux: the Linux build natively and the Windows build under Wine/Proton, which give byte-identical output. The Windows build and the MO2 plugin have also run on Windows, but their output there has not been compared byte for byte yet. Reports from Windows users are welcome.

Some NGIO options are not supported yet (`Ray-cast-texture-forms`,
`*_NGIO.ini` configs, Super-dense-grass); the compiler warns when they are set.
Anything it cannot reproduce is reported, never guessed. Details are in
[docs/STATUS.md](docs/archive/STATUS-2026-10.md) and [docs/FINDINGS.md](docs/FINDINGS.md).

## Building

Linux: `cmake -S . -B build/linux && cmake --build build/linux`
(C++20, zlib, lz4). Windows is cross-built with
`scripts/build-compiler-windows.sh`.

To read or change the code, start with
[docs/START_HERE.md](docs/START_HERE.md).

## License

[GPL-3.0](LICENSE). The MO2 plugin bundles
[bsa-ba2-tool](https://github.com/SulfurNitride/Rust-BSA-BA2-Handler) (MIT)
for BSA packing. The compiler contains the simplifier of
[meshoptimizer](https://github.com/zeux/meshoptimizer) (MIT), and the New
Vegas one also the texture encoder [rgbcx](https://github.com/richgel999/bc7enc_rdo)
(MIT or public domain).
