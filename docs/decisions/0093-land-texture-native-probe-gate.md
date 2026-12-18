# ADR-0093: Isolated v2 LAND native-probe gate

Date: 2026-08-28

Status: Accepted as an experiment-only, not-yet-executed native boundary

## Decision

Add `GRASS_ORACLE_MODE=land-texture-v2` as a separately gated GrassOracle
mode in `src/LandTextureSelectionProbe.{h,cpp}`. `src/Plugin.cpp` first checks
the actual `REL::Module::get().version()` against exactly `1.6.1170.0`; the
mode then requires exact v2 manifest/artifact/plugin/role identities before
registering its lifecycle work. At `kDataLoaded` it registers the menu sink
and immediately schedules a bounded lifecycle-await task. The task checks the
public `UI::IsMenuOpen` state as well as menu-open callbacks, so an already
open or never-emitted event cannot leave the probe without a terminal outcome;
duplicate callbacks are idempotent. It then schedules all CELL movement,
readiness checks, and `RE::TES::GetLandTexture` calls through
the SKSE task interface with a finite 600-task budget. This is a scheduled-task
budget, not a frame budget; lifecycle timing remains Unknown. The compile-time
contract contains the exact 13 case order and 25 query points from the held
v2 manifest, including the explicit adjacent-cell owner mapping.

The probe retains one complete run in fixed storage and publishes no rows
until all 25 points pass current worldspace/CELL/LAND readiness and exact
K0/K1/K2 pointer admission. A complete run emits exact v2 observation rows and
one terminal event. Any refusal emits one typed terminal event with zero rows;
unexpected non-null textures are never serialized as runtime FormIDs. The
probe never fabricates loaded data, patches code, saves, mutates settings,
auto-exits Skyrim, or changes production instrumentation.

Add the owner-only normalizer and no-launch stage runner as separate Python
tools. The normalizer extracts only exact probe events from a bounded mixed
SKSE log, discards unrelated text/JSON without returning it, and refuses any
malformed or wrong-version probe-looking line. It produces path-free
envelopes and combines exactly `run-01` through `run-03`. The analyzer marks
those envelopes `evidence_origin=native-held-observation` and
`native_execution=true`, while preserving the offline-input distinction and
never inferring a selection rule. The runner's `--preflight` and
`--stage-only` paths use exclusive transactional output in a pre-created direct
`Data/` overlay (`Data/<ESP>` and `Data/SKSE/Plugins/GrassOracle.dll`) and never
invoke a runtime.

## Evidence and boundary

The v2 manifest and artifact remain bound to manifest SHA-256
`e6566d71fb7eab65dfa3cf356421916ba0452dfca9cbc51bd3d28ce0656a0671`, artifact
ID `ogc-land-texture-selection-plugin-v2`, artifact SHA-256
`220613629772ca70efb90421bd670404dc399103bcefb273b29f2428483b4bb8`, and
size 120,978 bytes. Existing pinned Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` and xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` format descriptions remain
serialized-shape evidence only; they do not prove native acceptance or
selection behavior. The native probe cannot cryptographically inspect the
staged ESP bytes: its exact artifact/manifest hash environment values are
caller-bound assertions. Runtime admission proves only loaded plugin identity,
source ownership, record types, and structure; the offline runner supplies the
external generated-byte hash binding before staging.

This ADR authorizes source and offline staging mechanics only. No native run,
game/profile/modlist/private-input access, runtime capture, production sampler,
CGID publication, or native emitter was used. Skyrim acceptance, runtime
FormID mapping, load timing, and `GetLandTexture` semantics remain Unknown.
