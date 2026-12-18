# ADR 0124: Windows build, response files and UTF-8

Date: 2026-12-18. Status: accepted.

## Context

The compiler is meant to run under MO2 on Windows as well as on Linux. Its
file publication already had Windows branches. Research-only targets (F-284B)
are gated to Linux and are not compiler dependencies. A first Windows build
found three issues:
- **Command-line length:** Windows limits a command line to 32,767
  characters. Frostbound's inputs need 34,858 characters, and a
  1,135-plugin test load order needs 207,654.
- **Text encoding:** `std::filesystem::path(std::string)` and `argv` use the
  ANSI code page on Windows, so non-ASCII mod paths would break.
- **Junctions:** the output-directory check rejected a junction above the
  `Grass` directory. Wine presents Unix mount points as junctions, and on
  Windows they appear in moved or synced user folders.

## Decision

- **Response files:** an argument `@FILE` expands to FILE's lines, one
  argument per line, as UTF-8. A BOM, CR line ends and empty lines are
  ignored.
- **UTF-8:** on Windows, `offline_compile_plan` embeds a manifest that sets
  the process code page to UTF-8 (`activeCodePage`, Windows 10 1903 and
  later).
- **Junctions:** a junction or mount point is accepted as an ancestor of the
  `Grass` directory if it resolves to a directory. The `Grass` directory
  itself must still be a plain directory, and symbolic links are still
  refused anywhere.
- **Build:** `scripts/build-offline-windows.sh` cross-builds with clang-cl in
  the `grass-oracle-builder` image. zlib and lz4 are linked statically.

## Consequences

**Confirmed:** the Windows `offline_compile_plan.exe`, run under Wine 10 with
a response file, writes Frostbound output byte-identical to the Linux
candidate on all 7,371 leaves. Under Wine it takes 32 s, against 4.9 s
natively on Linux: planning takes 10.4 s (1.9 s on Linux) and writing 17 s
(0.5 s). **Unknown:** timing on real Windows, where antivirus scanning of
many small files may also matter.
