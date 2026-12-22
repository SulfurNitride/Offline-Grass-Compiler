# Experiment: grass texture-threshold INI precedence

- Status: **Designed, not run**
- Priority: P0 configuration fidelity
- Runtime target: Skyrim `1.6.1170.0`

## Objective

Determine the remaining file-precedence rule for the confirmed
`[Grass] fTexturePctThreshold` setting. The setting object is already proven to
belong to `INISettingCollection`, not `INIPrefSettingCollection`; this experiment
only distinguishes `Skyrim.ini` from `SkyrimCustom.ini` and verifies that a
same-named `SkyrimPrefs.ini` entry does not win.

## Confirmed starting evidence

- RVA `0x1FD88C0` is the float data member at `+0x8` of a 0x18-byte
  `SettingT<INISettingCollection>` object.
- The object's name is exactly `fTexturePctThreshold:Grass` and its compiled
  value is `0.0f`.
- The normalized-density builder reads this address, clamps below zero, and
  replaces values above one with `0.9f`.
- The stock default and current isolated INIs omit the key.

## Isolated sentinel input

Use only the existing isolated Proton prefix and headless test installation.
Never edit the Steam or Fluorine prefix. Before the run, copy and SHA-256 all
three isolated INIs into a new ignored, timestamped `captures/private/`
directory. Add one distinct in-range sentinel to each file:

```ini
; Skyrim.ini
[Grass]
fTexturePctThreshold=0.125

; SkyrimCustom.ini
[Grass]
fTexturePctThreshold=0.375

; SkyrimPrefs.ini
[Grass]
fTexturePctThreshold=0.625
```

Preserve every unrelated byte where practical and record post-edit hashes. If
`SkyrimCustom.ini` is absent, create it only inside the isolated prefix and
record that its pre-run state was absent.

## Minimal capture

At the first entry to Address Library ID `18758`, after INI initialization,
record exactly:

1. object RVA `0x1FD88B8` vtable pointer;
2. data float at `+0x8`/RVA `0x1FD88C0`;
3. name pointer and NUL-terminated string at `+0x10`; and
4. if the existing read-only probe can do so without changing execution, the
   pointers returned by the ordinary and preference collection lookups for
   `fTexturePctThreshold:Grass`.

No candidate, placement, asset, or cell payload is required. One successful
process is sufficient because the three sentinels are mutually distinct.

## Interpretation

- **Confirmed SkyrimCustom precedence:** captured value is exactly `0.375f`.
- **Confirmed Skyrim.ini precedence:** captured value is exactly `0.125f`.
- **Contradiction requiring investigation:** captured value is `0.625f`, which
  would conflict with the statically identified ordinary-INI object route.
- **Inconclusive:** captured value is zero, another value, nonfinite, or is read
  before the builder entry.

Promote a precedence finding only when the object vtable/name still match the
confirmed setting and the pre/post INI hashes establish the intended inputs.

## Cleanup

Restore all three INIs byte-for-byte, or restore absence for a newly created
`SkyrimCustom.ini`; verify their hashes against the pre-run manifest. Remove
only the isolated deployed probe/configuration through the existing restoration
path. Keep private logs ignored and publish only hashes and summarized values.

