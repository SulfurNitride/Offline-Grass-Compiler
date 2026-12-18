# LAND texture selection v7 content-fingerprint experiment

## Status (2026-08-31)

## F-280 reviewed run-02 refusal and framing repair (2026-08-31)

**Confirmed (retained private evidence):** exactly one reviewed `run-02`
command exited `1` after `25.479` seconds, without retry. Its raw log is
mode `0600`, size `1173`, SHA-256
`8f79d93bb691e6a9ee68c4e32ace83331a0d4574b1de2b63a3db8882ef7b0718`.
Setup telemetry is mode `0600`, size `151`, SHA-256
`14b180eac27532c559e29d935958692fe84290ba8877271ca88252653b8a7f98`.
The Proton log is mode `0600`, size `338876`, SHA-256
`d931af1c7267739e3130ff8ad3d60c17b9dde64e3ca913868316cc101cebb91c`;
Gamescope is an empty mode-0600 file. No relevant survivor was observed and
private log bytes are not copied or tracked.

**Confirmed (retained native terminal):** the exact v7 active/admitted gate
was reached. The native terminal is schema 7, `run-02`, repetition 2,
status `refused`, zero observations, case 2/point 2, with nested pointer
`other`, nested ID `zero-form-id`, nested source `no-or-empty-source`, and
content `other-content`; failure is
`unexpected-texture-provenance-anonymous-content-other-refused`. The run
published no `LandTerminal.json`, `LandEnvelope.json`, or `LandLifecycle.json`.

**Confirmed (offline):** the retained raw validates read-only through both
normalizer CLI terminal/refusal-envelope modes. The parser now accepts only
the exact bounded v7 spdlog startup, active-contract, and admitted-gate lines,
with validated timestamp/level, runtime, contract, artifact, size, role,
uniqueness, and order before the terminal. Unknown, mutated, duplicated,
missing, reordered, malformed, or injected v7 namespace lines refuse. LF and
CRLF are supported only as complete records ending in LF; truncated or
lone-CR payloads refuse. JSON-only input is restricted to explicit
terminal/validate-only `--json-only-test`; ordinary `--finalize` never enables
it or publishes native evidence from synthetic JSON.

**Conclusion:** no exact K0/K1/K2 slot-0 match survived into the anonymous
nested `BGSTextureSet` under the bounded classifier. This rejects the last
inexpensive identity/content provenance route for this fixture, but does not
establish DDS nonloading, total texture absence, general LAND selection, or
sampler behavior. No run-03 repetition is recommended absent a new
hypothesis; function-level reconstruction is the next milestone.

**Unknown:** anonymous content bytes/source, `GetLandTexture` weighting,
interpolation/tie behavior, and general-modlist behavior remain unobserved.

Focused v7 tests pass `24/24`; the combined v6/v7 parser regression passes
`35/35`, and native offline CTest remains `48/48`. The safe Python suite
passed `771/771` with seven skips; only the prohibited user-systemd harness
tests were excluded. No native inputs or artifact identities changed; no
runtime was launched or retried.

## F-279 descriptor-rooted launch boundary and finalizer faults (2026-08-31)

**Confirmed (process-free):** after authentication, v7 resolves every
child-facing runtime/capture path beneath supervisor-held descriptors. This
includes the overlay loader's working directory, prefix/HOME/CompatData,
activation, raw/Proton/Gamescope logs, cleanup scope, and terminal-first
publishers. The public roots are retained only for identity checks. Owned
test hooks replacing a public leaf during staging, before child admission, or
before publication fail closed; no replacement receives evidence.

**Confirmed (process-free):** finalizer status is closed and terminal-first:
`0` is validated complete, `1` is validated native refusal, `2` is terminal
validation/publication failure, `3` is envelope failure, and `4` is fallback
runner-outcome publication failure. Terminal and envelope writes each check
the held capture identity. Lifecycle is absent for every integrity failure;
an envelope collision may leave a durable terminal, but it is not refusal
evidence. Focused v7 coverage was initially `22/22`; the F-279 follow-up
raises it to `23/23` and no runtime was launched.

**Unknown:** the descriptor-rooted paths and synthetic TX00/DDS remain
untested against a new Skyrim/Proton process. Runtime compatibility, plugin
activation, native content output, and sampler meaning remain Unknown. One
future run requires a newly independent review and explicit authorization.

**Confirmed (process-free follow-up):** the real-mode staged-overlay validator
now exercises the descriptor-rooted prefix/activation command composition. Its
lexical path gate accepts only one exact descriptor anchor and the fixed
Plugins.txt suffix; alternate PID/FD, mixed public/descriptor, traversal,
symlink, replacement, and wrong-suffix forms refuse. A malformed fake child
with an injected failing fallback outcome writer exits `4` exactly, leaves no
runner terminal/envelope/lifecycle, and performs no retry. Focused v7 is
`23/23`; full Python discovery is `792/792` with seven skips. These remain
process-free checks and do not establish runtime compatibility.

## F-278 offline publication/creation-window repair (2026-08-31)

**Confirmed (process-free):** the future v7 runner now binds both root leaves
to its selected role and requires the capture/runtime basenames to match.
Validation occurs before fresh-root creation. Each root is created with a
held canonical parent descriptor, and its immediate device/inode/owner/mode
identity is retained as the only acceptable later hold identity. A test-only
replacement hook moves the created leaf and installs a same-UID replacement;
hold admission rejects it before overlay or child work. This is an explicit
bounded detect-and-refuse sequence: Bash cannot claim kernel-level atomic
mkdir/open against an adversarial scheduler, and no such claim is made.

**Confirmed (process-free):** runner outcome, lifecycle, and finalizer writes
receive the held capture descriptor/device/inode. Before and after every
publication, the shell checks canonical non-symlink path identity against that
descriptor; Python opens output basenames descriptor-relatively with
no-follow/exclusive flags and repeats identity checks. Path-only writer and
normalizer output mode is explicit `--path-only-test` test-only surface. Fault
tests prove terminal collisions and
writer/identity/path replacement failures do not create lifecycle evidence;
the lifecycle writer cannot erase a durable terminal/envelope. No runtime was
launched and the retained one-shot root was not changed.

**Remaining Unknown:** this repair establishes no new Skyrim, Proton, overlay,
Plugins.txt, TX00/DDS, native observation, or sampler evidence. One future
controlled run still requires independent review and authorization.

## F-277 retained-run aftermath (2026-08-31)

**Confirmed (retained private run):** exactly one authorized `run-01` command
was launched and exited `1` after `8.87` seconds; no retry occurred. The
retained capture has owner-only setup telemetry, a Proton log, and an empty
Gamescope log with the bounded identities listed in the changelog. It has no
native raw log, `LandTerminal.json`, or `LandLifecycle.json`; no matching
survivor remains. The Proton log contains no Skyrim/SKSE loader command. These
are bounded metadata/absence facts; private log bytes are not copied or
tracked.

**Confirmed (static repair):** the old v7 runner omitted the canonical
owner-only `XDG_RUNTIME_DIR` projection used by frozen v2-v6. The repaired v7
runner admits and projects only that bounded value. Early child exit, missing
native log, and invalid native log now produce a distinct schema-7
`land-texture-selection-runner-terminal-v7` plus envelope before lifecycle
publication. The envelope records only fixed failure/stage/status fields,
child exit status, cleanup/retention status, observed survivor count, and
`retry_performed=false`; it cannot represent native observations.

**Inference:** the XDG omission is a plausible contributor to the early child
exit, but the retained evidence does not establish causality. **Unknown:** the
run does not establish TX00/DDS loadability, plugin activation in Skyrim,
native terminal output, or content preservation. One newly reviewed future
controlled run is the smallest decisive experiment; this document does not
authorize it.

**Confirmed (process-free status follow-up):** the real poll clears stale wait
state and calls the established identity-aware reap helper with the captured
launcher starttime when the exact child exits. It records only the successful
wait status, clears launcher identity before descendant cleanup, and leaves the
status `null` when identity is unavailable. An equivalent harness replaced a
pre-seeded `0` with direct-child exit `42` and refused to invent a status for
an unavailable identity. This remains process-free evidence; no new runtime
launch is authorized.

**Confirmed (offline):** v7 is implemented as the final bounded content
discriminator after v6. It derives its `OgcLandTextureSelectionFixtureV7.esp`
bytes mechanically from the frozen v5 artifact, adding exactly one `TX00`
subrecord to each controlled `TXST` record. The three paths are distinct,
same-length, ASCII, project-owned relative paths:
`textures\ogc\land_v7_k0.dds`, `...k1.dds`, and `...k2.dds`. All WRLD/CELL/
LAND/BTXT/ATXT/VTXT payloads, record order, and existing identities are
validated byte-for-byte by `validate_v5_to_v7_differential`.

**Confirmed (offline):** each path has a generated 136-byte project-authored
4x4 BC1/DXT1 DDS. The generator validates the complete header, dimensions,
flags, format, exact block size, block bytes, mode, and SHA-256. The files are
build/stage products and are not tracked. Their fixed identities are:

| label | size | SHA-256 |
| --- | ---: | --- |
| K0 | 136 | `1805c8774fd5de590a9691956199a803e00206f3b2fcffb4e503e055a34fa889` |
| K1 | 136 | `fb18961aad6a39f4c885592094c879a507909760390079bae637ad12a925925d` |
| K2 | 136 | `a6da9ebe23ac57945e2553114663a7689419c7c8565f2827d6175d3f8e8aec2e` |

The offline Windows validation build produced `GrassOracle.dll` mode `0755`,
size `1516032`, SHA-256
`e5cd8f13e4be2ec6bd2f62f32f0efb73d635a6cf43dd70e5218b0f0477b69360` and
`GrassOracle-0.3.76.zip` mode `0644`, size `518116`, SHA-256
`d81595c960fc212f506ad8226d18158b27027dc969c6b30004323cf33ca0823b`.
The ZIP contains only `SKSE/Plugins/GrassOracle.dll`, whose embedded hash is
the DLL hash above.

The DDS construction uses one solid-color BC1 block per label (red, green,
blue endpoint respectively, selector zero). This is synthetic source data
authored in the repository under its project license/CC0-compatible terms;
no game or private asset is read or committed.

**Confirmed (offline):** the native probe admits only the exact v7 plugin,
controlled K0-K2 LTEX/TXST records, expected SNAM fingerprints, TNAM pointers,
the exact slot-0 TX00 path, and empty slots 1-7. The private launch surface
requires exact owner-only file modes in addition to byte identity. A bounded C-string adapter
manually scans to NUL and rejects null/unterminated/oversized values. The pure
C++ helper uses length- and case-sensitive `std::string_view` comparison and
returns only K0/K1/K2-content, empty-content, other-content, or invalid.

**Inference:** a unique K-content observation would establish only anonymous
nested TXST content provenance. It cannot establish pointer/FormID identity,
record ownership, or production `GetLandTexture` selection behavior.

## Controlled-pointer regression

**Confirmed (offline):** the native probe's controlled nested-pointer branch
is an explicit refusal. A returned anonymous land texture whose nested TXST
pointer matches T0/T1/T2 cannot reach `ClassifyTextureSetContent` or acquire a
K-content label. The independent Python contract covers each controlled
pointer, nonzero nested ID, fixture-source, empty/other/invalid content, and
the successful pointer-other/zero-ID/no-source path. This preserves the v6
observation gate rather than treating pointer retention as content evidence.

## Contract and evidence

The semantic manifest SHA-256 is
`7bd68b1e1fb62e8213acee417716e0128080a6034d6fa0fa62a83fe66cb86f57`.
The plugin artifact is 121344 bytes with SHA-256
`833f21c193e5ed789583a9e80ffb5226a514facea0a57f28e2d9a2ced8f30953`.
The v7 contract is schema 7 and uses separate experiment, generator,
normalizer, runner, and plugin identities from v2-v6.

Format evidence is pinned to xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` (`Core/wbDefinitionsTES5.pas:5258-5277`),
Mutagen `8c353751dfe442d5bfa943f142543a2416b624e8`
(`TextureSet.xml:3-16`), and CommonLib
`b93280e832f263dbef44e44cbe2936622a02f91a`
(`include/RE/T/TESTexture.h:9-29`, `include/RE/B/BSFixedString.h:107-152`).

## Lifecycle boundary

**Confirmed (process-free):** `run-oracle-land-texture-v7-isolated.sh` now creates
fresh `land-v7-*` capture and runtime roots only after taking the global
`.land-v2-native.lock`. It rejects pre-existing, symlinked, wrong-mode, or
non-empty roots, holds root descriptors, stages the ESP, DDS inputs, DLL, and
Address Library dependency, and checks their canonical identities after
staging, immediately before a child, after child exit, and after retention.
The real-child branch consumes the exact environment contract, launches the
authenticated overlay loader through the v6 Gamescope/headless boundary, and
uses the shared bounded owned-prefix cleanup and survivor scan. A dedicated
prefix `Plugins.txt` contains only the required masters and controlled v7
fixture. Fake tests additionally cover an outliving descendant and timeout;
`LandLifecycle.json` stores only fixed status fields, booleans, and the
observed survivor count, never paths, pointers, FormIDs, sources, or bytes.

**Confirmed (process-free, F-276):** v7 contends on the same canonical
`runtime/private/.land-v2-native.lock` inode as frozen v2/v6 and rejects
contention before root creation. The v7 real setup bridge now loads the shared
collision-runner lifecycle and publishes through the held capture descriptor
with checked device/inode facts. Missing or changed descriptor facts fail
closed. No native build or runtime launch was needed for this repair.

The real-child branch is still gated by explicit independent review approval.
All current overlay/activation/lifecycle evidence is process-free; no real
runtime is launched here, and none of it is evidence that Skyrim accepts the
synthetic TX00/DDS records or produces a terminal result.

## Run boundary

No additional Skyrim, Proton, Wine, Steam, Gamescope, or runtime process was
launched for this repair. The single retained authorized attempt is documented
as a pre-native-output failure above. The v7 shell runner provides
process-free preflight, fresh-root staging, fake-child lifecycle tests, and
terminal-first normalization; any future `--launch` requires fresh independent
review approval and explicit authorization. A normalized match must not be
fed into the production sampler.
