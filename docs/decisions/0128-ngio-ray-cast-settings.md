# ADR 0128: NGIO's ray-cast settings as explicit compiler options

Date: 2026-12-19. Status: accepted.

## Context

Match NGIO used NGIO-NG's defaults for every `[RayCastConfig]` value. Users
change several of them (mod guides set ignore lists, some raise the height),
and the cache only matches NGIO when it follows the same values. ADR 0121 kept
`GrassControl.ini` out of the compiler: the user's setting is declared on the
command line.

## Decision

- `offline_compile_plan --mode object-aware` takes `--ngio-ray-height`,
  `--ngio-ray-depth`, `--ngio-ray-width`, `--ngio-ray-width-multiplier`,
  `--ngio-collision-layers`, `--ngio-ignore-forms` and
  `--ngio-ignore-grass-forms`, each the INI value NGIO would read. Absent
  options keep NGIO's defaults, so existing commands are unchanged.
- The compiler applies NGIO's own semantics, from NGIO-NG `0173e22`:
  `CachedFormList::TryParse` (`src/Util.cpp:257-410`) for the lists, the
  layer split and `std::stoi` (`src/RaycastHelper.cpp:491-503`), and the
  capsule radius (`src/RaycastHelper.cpp:321-339`). Entries NGIO skips are
  reported in the `object-settings` event.
- The compiler still does not read `GrassControl.ini`. The MO2 plugin reads
  it as NGIO's SimpleIni does (case-insensitive keys, no inline comments,
  `GetBoolValue` and `GetDoubleValue` fallbacks) and passes every value. Its
  window shows the values and can override them.
- `Ray-cast-mode` has no option: NGIO reads it into
  `EnsureMaxGrassTypesPerTextureSetting` (`src/Config.cpp:70`), so the capsule
  is always used.
- With `Ray-cast-enabled` off, the plugin builds Match Vanilla's output, since
  NGIO then checks nothing.
- Not applied yet, and shown as warnings: `Ray-cast-texture-forms` (needs the
  engine's `GetLandTexture`), `*_NGIO.ini` object configs (need shape names),
  and grass cliffs.

## Consequences

The options are implemented from source. **Confirmed (test):** defaults give
the same bytes as before (7,371 of 7,371 Frostbound leaves). An empty layer
list gives Match Vanilla's bytes. **Unknown:** whether the non-default values
match a game run. That is the
[NGIO ray-cast settings experiment](../experiments/ngio-ray-cast-settings.md).
