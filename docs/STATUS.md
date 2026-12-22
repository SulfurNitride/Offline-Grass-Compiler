# Status

2026-12-21, version 1.2.3.

## What works

| Mode | Option | Agreement with the game |
|---|---|---|
| Match Vanilla | `--mode engine-matching` | **Confirmed:** byte for byte, every cell that repeated game runs agree on |
| Match NGIO | `--mode object-aware` | **Confirmed:** 97.2% of the cells that three game runs agree on |
| Grass cliffs (beta) | `… --ngio-grass-cliffs` | **Confirmed:** 95.2% of the cells that two game runs agree on |
| Improved (beta) | `… --improved` | differs from NGIO on purpose |

NGIO's own runs differ from each other, so exact agreement is not possible in
the last three. Measured on a 190-plugin load
order; Match Vanilla also on the five base-game masters.

The caches need NGIO in game, also Match Vanilla's. From a BSA they load only
with NGIO's `Only-load-from-cache` on.

## Not supported

- NGIO's `Ray-cast-texture-forms`, `*_NGIO.ini` object configs and
  Super-dense-grass. The MO2 plugin warns when they are set.
- NGIO's list of worldspaces to skip or build: every worldspace its schedule
  loads is built.
- Improved together with grass cliffs.
- Seasons of Skyrim. NGIO has one cache file per cell and none per season.
  Grass Cache Helper NG 1.0.3 has names for season files (`.WIN.cgid`, …) in
  its DLL. **Unknown:** whether it works together with NGIO.

## Open questions

- **Unknown:** whether NGIO's ray-cast settings other than the defaults match a
  game run. They follow NGIO's source.
- **Unknown:** where NGIO restarts on a player's machine. Each restart changes
  its check radius; the compiler assumes one uninterrupted run
  (`--ngio-restart-after` models restarts).
- **Unknown:** some objects just outside the loaded cells that NGIO still hits.
- **Unknown:** whether output on real Windows is byte-identical. Under Wine it
  is.

The evidence is in [FINDINGS](FINDINGS.md).

## Next

Fallout: New Vegas ([fallout-nv/](../fallout-nv/README.md), working cache, distant grass and Mod Organizer button, not released), Improved mode
out of beta, seasons support, then other games. The
code was reorganised for this in 2026-12
([ADR 0129](decisions/0129-refactor-separate-product-and-research.md)).
