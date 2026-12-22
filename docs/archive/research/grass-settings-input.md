# Explicit grass-settings input

- Status: Standalone parser and CLI provenance wiring implemented
- Scope: Three confirmed ordinary-INI grass settings
- Discovery policy: None; callers must supply every input path explicitly

## Supported settings

| Section | Exact key | Type | Compiled default | Parser effective value |
|---|---|---:|---:|---|
| `Grass` | `iMinGrassSize` | signed 32-bit integer | `20` | raw value |
| `Grass` | `iMaxGrassTypesPerTexure` | signed 32-bit integer | `2` | raw value |
| `Grass` | `fTexturePctThreshold` | finite float | `0.0` | below zero becomes `0.0`; above one becomes `0.9`; otherwise raw value |

`iMaxGrassTypesPerTexure` is Skyrim's exact misspelling. The parser does not
silently accept the corrected `iMaxGrassTypesPerTexture`; it returns a focused
diagnostic naming the engine key instead.

**Confirmed:** Skyrim `1.6.1170.0` stores all three as ordinary
`SettingT<INISettingCollection>` objects. Candidate-grid capture and the
controlled setting sweep establish `iMinGrassSize=20`. Loaded ID `18758` reads
signed integer `iMaxGrassTypesPerTexure=2` and float
`fTexturePctThreshold=0.0f`; F-054 records the threshold identity and
normalization. The stock default/current isolated INIs omit these keys, so the
values above are executable defaults rather than copied profile values.

The captured `vertexInset=1` and `halfExtent=128` remain placement policy, not
INI keys. They are deliberately outside this parser and must retain a
`captured-runtime-policy` label when the CLI reports them.

## Deterministic merge contract

`ResolveGrassSettings` starts from the compiled defaults and consumes explicit
text inputs from left to right. A later input replaces an earlier value.
`LoadExplicitGrassSettingsFiles` is only a bounded reader for the paths supplied
by its caller; it performs no home-directory, Steam, Fluorine, Proton, registry,
MO2, game-directory, or profile discovery. Each path is opened once, measured
through that handle, then read once with a one-byte sentinel. A short read or a
byte beyond the measured end is rejected, each file is limited to 1 MiB, and no
file is written.

The owned bytes from that read are the sole parser input. The load result keeps
one ordered metadata entry per caller path with the exact byte count and
lowercase SHA-256 of those same bytes. `settings-input` NDJSON events emit that
path, byte count, and digest, so a later filesystem change cannot alter the
reported provenance for the already-resolved settings.

This ordering is an offline compiler contract, not a claim about Skyrim's
native `Skyrim.ini` versus `SkyrimCustom.ini` precedence. That native ordering
remains pending the isolated sentinel experiment.

Within one input, a repeated supported key is rejected rather than assigned an
unverified duplicate-key rule. Repeating a key across separate ordered inputs
is valid. Unrelated sections and keys are ignored. Supported values require a
complete `std::from_chars` conversion: overflow, suffixes, empty values, and
leading plus signs are rejected. Float inputs and typed float overrides must be
finite. An optional UTF-8 BOM and surrounding ASCII spaces, tabs, and CRLF are
supported.

Every resolved value retains raw/effective values plus source kind, the
as-supplied file path, zero-based input index, and one-based source line.
`ApplyGrassSettingsOverrides` applies already typed command-line values after
file resolution and replaces provenance with the caller-provided flag name.

## Validation boundary

The parser establishes syntax and provenance only. It intentionally preserves
every representable signed integer, including negative values, because the
native max-types signed stop behavior is known and because generation-policy
validation belongs at compilation entry. `CompileBaseLandCell` already rejects
nonpositive `iMinGrassSize`; CLI integration should also reject any combination
that produces an empty candidate grid rather than silently generating no grass.

The dedicated `GrassSettingsTests.cpp` suite uses synthetic text and temporary
files only. The exact four-job build validates defaults, ordered replacement,
source path/line provenance, duplicate rejection, the typo diagnostic, integer
overflow and trailing-junk rejection, nonfinite floats, exact threshold
normalization, typed overrides, explicit-path read errors, the empty and `abc`
SHA-256 vectors, exact byte metadata, immutable post-load snapshots, the 1 MiB
limit, and deterministic trailing-byte detection through a Linux virtual file.
No game or user profile is opened.
