# ADR 0127: an MO2 plugin that reads NGIO's settings

Date: 2026-12-19. Status: accepted.

## Context

Users run the compiler for an MO2 profile. The inputs (load order, mod
folders, archives, INIs) are MO2's, and the output belongs in a mod. The
compiler does not read `GrassControl.ini` (ADR 0121), but NGIO's
`Extend-grass-count` changes the bytes of dense cells, and NGIO's default for
it is on.

## Decision

- A Python `IPluginTool` (`mo2-plugin/offline_grass_compiler`) gathers the
  inputs through MO2's API (plugin list, mod list, `resolvePath`, profile
  INIs) in the order of `scripts/mo2-compile-args.py`, runs the bundled
  compiler, and installs the result into a mod it created.
- The plugin, not the compiler, reads NGIO's `GrassControl.ini` as MO2
  resolves it. It presets `--ngio-extend-grass-count` from
  `Extend-grass-count` (NGIO's default, on, when the key or file is
  missing). Settings the compiler does not model are shown as warnings, not
  applied.
- The compile writes to `<mod>/.ogc-build/Grass`; the mod's `Grass` folder is
  replaced only after a successful compile. Mods the plugin did not create
  are never written.

## Consequences

**Confirmed (test):** against a mock organizer reading the Frostbound
instance, the plugin's arguments equal the script's (case of three profile
INI names aside: the plugin takes MO2's, the script the first listed), Match
Vanilla output equals the reference corpus, and Match NGIO output equals a
direct compiler run. **Unknown:** behaviour inside a running MO2 on Windows
and in Fluorine; the mock does not cover MO2's own refresh and priority
handling.
