# Experiment: static native main-module path/content attestation

## Scope

This milestone implements and tests a diagnostic prerequisite only. It does
not launch Skyrim, Proton, Wine, Gamescope, Fixture A, or Fixture B, and it
does not read process memory or Linux maps.

## Contract

The runner derives `GRASS_ORACLE_EXPECTED_MODULE_PATH` and
`GRASS_ORACLE_EXPECTED_MODULE_SIZE` from its fresh overlay copy after
independently hashing/stats-checking `SkyrimSE.exe`. Those values exist only
in the child environment; the runner does not hold that executable for the
native process. Native code obtains the complete
`GetModuleFileNameW(GetModuleHandleW(nullptr))` path, opens that exact path by
read handle, obtains `GetFinalPathNameByHandleW(..., FILE_NAME_NORMALIZED |
VOLUME_NAME_DOS)`, and strips only a leading `\\?\` drive-letter prefix.
UNC/device paths, traversal or dot components, trailing dot/space, alternate
separators, empty components, NUL/control characters, and truncation refuse.
Windows ordinal case-insensitive comparison is used for the canonical path.

The current regular file must have a positive size no greater than 512 MiB and
match the decimal runner size. Windows CNG streams SHA-256 in 64 KiB reads,
compares the lowercase digest to the runner's independently derived and
path/stat-rechecked expectation, and rechecks file volume/file-index identity,
size, and final path after hashing. Every failure is a refusal; successful
current events expose only the exact relation enum and module size. This does
not bind the loaded image's backing object/content if the pathname was
replaced after process load; that relationship is **Unknown**.

## Evidence status

**Confirmed:** static source/validator tests cover expected environment wiring,
schema-2 success/refusal serialization, strict missing/extra/mismatch
rejection, no raw path fields, native failure before root hold/release, and
root-trigger cross-binding. Windows validation builds are required before any
runtime interpretation.

**Unknown:** the selected Proton/Wine build's final DOS namespace and reparse
behavior have not been observed. The next decisive gate is a Skyrim-free
synthetic PE mapped-image/path-replacement experiment under that runtime (or
documented loaded-image backing identity evidence); this milestone does not
authorize a Skyrim/Fixture A run and cannot weaken the refusal contract.
