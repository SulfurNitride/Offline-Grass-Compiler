# GrassOracle: capturing what the game does

Everything here runs or inspects the real game. The compiler does not need it;
it is how new engine behaviour gets measured before the compiler copies it.

| Path | What it is |
|---|---|
| `src/`, `CMakeLists.txt`, `build.sh` | GrassOracle, an SKSE plugin for Skyrim 1.6.1170 that logs the grass generator. Build with `research/oracle/build.sh`. |
| `scripts/run-engine-reference-sweep.sh` | Lets the game generate every cache of a load order: the byte-exact reference for Match Vanilla. |
| `scripts/run-engine-cell-trace.sh` | Logs every candidate, random draw and committed record of one cell. |
| `scripts/build-mo2-data-overlay.py` | Makes the merged `Data` folder of an MO2 profile for a sweep. |
| `scripts/dump-decrypted-text.py` | Saves the running game's code for disassembly (the file on disk is encrypted). |
| `tools/`, `tests/` | The land supplier probe: which plugin's LAND record the game loads. Tests: `python3 -m unittest discover -s research/oracle/tests`. |
| `config/test/` | INI files for the captures. |

Captures and the private game copy stay in `captures/private/` and
`runtime/private/`, which git ignores.
