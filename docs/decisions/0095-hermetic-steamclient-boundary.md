# ADR-0095: Pinned hermetic Steam-client staging boundary

Date: 2026-08-28

Status: Accepted for offline launch readiness; native execution remains pending
independent safety review

## Follow-on worldspace-admission diagnostic (2026-08-28)

The reviewed v0.3.69 run reached the LAND lifecycle/main-menu wait, then
failed closed with `fixture-worldspace-refused` and zero observations. Pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` shows that
the typed `TESDataHandler::LookupForm` overload collapses an absent record and
wrong runtime type (`research/upstream/commonlibsse-ng/include/RE/T/TESDataHandler.h:199-208`).
Pinned xEdit commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7` requires/defaults
WRLD NAMA (`research/upstream/xedit/Core/wbDefinitionsTES5.pas:10645-10702`),
while pinned Mutagen commit `8c353751dfe442d5bfa943f142543a2416b624e8` treats
it as optional (`research/upstream/mutagen/Mutagen.Bethesda.Skyrim/Records/Major Records/Worldspace_Generated.cs:5218-5521`).
This does not prove a runtime cause; local ID `0x000001` and the minimal WRLD
payload remain **Unknown** as engine-admission causes.

The v0.3.70 diagnostic keeps admission fail-closed and uses untyped lookup
followed by fixed checks for lookup absence, runtime type, local ID, first
source ownership, and bounded additional-source/override presence. Each
worldspace, texture, cell, and LAND branch maps to a closed identity-free
code. The live normalizer admits exactly the reachable current producer set;
only its separate trusted-digest historical API can process the two generic
prior v0.3.68/v0.3.69 records. No fixture mutation or live rerun is authorized
by this decision. The resolver uses the public CommonLib `TESFileArray` size
and element (`TESForm.h:273-301,352-360`); it does not use `GetFile` with
out-of-range indexes because the pinned implementation returns the last source
in that case.

## Follow-on fixture-admission diagnostic contract (2026-08-28)

The retained v0.3.68 run reached the plugin lifecycle gate and main-menu wait,
then failed before the first LAND query with the umbrella
`fixture-admission-refused`. Offline inspection does not establish which
engine-facing lookup or shape condition failed, so this decision does not
weaken admission or promote a guessed fix. Instead,
`src/LandTextureSelectionProbe.cpp:148-280,492-625` maps each current
admission branch to a closed, bounded, identity-free refusal vocabulary. The
indexed labels identify only public fixture categories and bounded case
indexes; they do not serialize FormIDs, pointers, paths, compile indexes, or
addresses. `tools/normalize_land_texture_selection_v2.py` accepts only that
vocabulary plus the existing typed probe failures and the legacy umbrella
needed to classify historical logs.

This is a diagnostic boundary, not evidence that the synthetic plugin is
engine-compatible. The dedicated v0.3.70 artifact is required for any future
reviewed run. RADV and Gamescope WSI swapchain creation in the retained run are
**Confirmed** private diagnostics; any causal contribution from the display
bridge remains **Inference** because no independent causal marker exists.

## Follow-on versioned artifact and Gamescope child boundary (2026-08-28)

The first authorized run demonstrated that the then-installed `0.3.67`
artifact rejected `GRASS_ORACLE_MODE=land-texture-v2`, even though the current
source already dispatched that mode. The current source is therefore bumped to
`0.3.68` and built into the separate ignored artifact
`build/validation-win-land-v2/GrassOracle.dll` (PE64, size `1468928`, SHA-256
`7739bff0d2efb8f1fddcb682c90e49464edb329f704449d538bc08eeaecf914b`). The
historical collision artifact at `build/validation-win-release/GrassOracle.dll`
and its exact pin remain unchanged.

The retained run also showed graphics startup failure after the plugin loaded.
The runner's former launch shape put a second `${proton_env[@]}` (starting with
`env -i`) after Gamescope's `--`. The revised shape constructs
`gamescope_env=("${proton_env[@]}")` and invokes `/usr/bin/bash` directly after
`--` at `scripts/run-oracle-land-texture-v2-isolated.sh:385-390`. This keeps
one explicit hermetic allowlist containing the authenticated Proton/profile/
LAND bindings, while allowing only Gamescope-generated child display/session
additions to be inherited. Host environment state is not copied and guessed
display values are not hardcoded. Sensitive descriptors remain governed by
`observer_exec_without_sensitive_fds`.

**Confirmed:** the source control flow no longer resets the child environment,
and the synthetic fake-Gamescope/fake-child test proves generated display
variables survive, required bindings survive, the hostile sentinel is absent,
and registered sensitive FDs are closed.

**Hypothesis/Unknown:** the prior D3D11/no-driver failure may have been caused
by the nested reset, but the retained empty Gamescope log cannot establish that
causal link. A future live run, separately authorized after safety review, is
required for that observation; this ADR authorizes no launch.

## Context

The retained fresh F-267 `run-01` rerun failed closed during prefix
initialization with child status `3`. Its selected-Proton log reports native
lsteamclient load failure, while cleanup completed and no native LAND evidence
was accepted. The fresh runner environment deliberately sets a private
`HOME`, so the native Steam SDK clients were absent from the paths resolved by
the local lsteamclient modules.

Valve Proton tag `proton-10.0-4b` is pinned to commit
`e91ca2be0df2cef4c230cbbc0b86604d73a0bbf6`. Its source performs
`CompatData.setup_prefix()` at `proton:1898-1900`, chooses Wine's 64-bit
`steam.exe` and passes the requested command at `proton:1949-1973`, and keeps
normal setup/game-drive handling for the `run` verb at `proton:2005-2013`.
The runner must therefore retain `run`; `runinprefix` is not an equivalent
repair. The local lsteamclient strings expose
`%s/.steam/sdk64/steamclient.so` in the x86-64 module and
`%s/.steam/sdk32/steamclient.so` in the i386 module.

The canonical source files are pinned by absolute canonical path, regular
non-symlink identity, exact size, and SHA-256:

| Source | Size | SHA-256 |
| --- | ---: | --- |
| `/var/home/luke/.local/share/Steam/linux64/steamclient.so` | 46,520,512 | `abd32eb3d963afb1b137c8a0e856a3f85e1d35cd50c1429e386fa238b0298ab7` |
| `/var/home/luke/.local/share/Steam/linux32/steamclient.so` | 48,880,896 | `79555cd1250c461119e4b0bab346618874def255c4a046e7e0be8bbd69d2fc8b` |

The linux32 size above is the rechecked local `stat` value; an earlier
transcription of that size was not authoritative.

## Decision

Before every Proton-backed phase, the LAND runner stages both authenticated
clients into its fresh private HOME:

```text
$HOME/.steam/sdk64/steamclient.so
$HOME/.steam/sdk32/steamclient.so
```

`tools/run_land_texture_selection_v2.py` owns the boundary. It opens each
source through a held canonical parent descriptor using `O_NOFOLLOW`, checks
owner/type/mode, exact size, and bounded `128 MiB` maximum, streams in bounded
chunks, and compares the source descriptor, directory entry, and parent
identity before and after copying. It creates `.steam`, `sdk64`, and `sdk32`
relative to the held private HOME descriptor with exclusive owner-only `0700`
directories. Each destination uses an exclusive owner-only `0600` file,
`fsync`, exact size/hash verification through the held destination descriptor,
and final directory-entry identity comparison. Staging failure performs no
pathname unlink/rmdir at all: partial owner-only files/directories remain as
retained failure residue. An identity check followed by pathname deletion is
not atomic and can delete a same-name replacement after the final check.

The shell runner passes the exact pinned sizes and hashes, then revalidates
both canonical source files and the held private HOME surface immediately
before prefix initialization, immediately before registry add/query, and
immediately before Gamescope/game launch. It repeats the source and staged
surface checks after exact-prefix cleanup before terminal normalization. The
profile attestor's diagnostic descriptors remain governed by the existing
closure contract; this boundary adds no diagnostic FD to a Proton environment.
The prefix probe independently uses the exact `run cmd.exe /d /s /c 'exit /b
0'` argv. That payload hardening makes the child status deterministic with
respect to AutoRun and stale `ERRORLEVEL`; it is a separate concern from the
Steam-client dependency and does not claim to explain all Wine startup errors.

## Consequences and limits

This is a separate dynamic-input boundary rather than an expansion of the
five-input selected-Proton profile contract. It keeps the profile attestor and
existing lifecycle/cgroup semantics unchanged while making the missing native
Steam dependency explicit and testable with synthetic inputs. No proprietary
Steam bytes are tracked or used in tests.

**Confirmed:** focused tests cover successful staging, exact HOME paths,
missing/wrong-size/wrong-hash/symlink sources, mutation during copy,
destination collisions and symlink/namespace substitution, post-stage
mutation, runtime-root identity replacement, failure-residue preservation,
revalidation phase ordering, and retained normal `run` argv semantics.

**Inference/Unknown:** held descriptor and pathname checks provide bounded
identity provenance and detect observed replacement. They cannot prove an
atomic pathname-to-dlopen event against every concurrent same-UID replacement
after the last revalidation. No live Proton, Wine, Gamescope, or Skyrim run
was performed, so the status-3 cause is not fully isolated and native LAND
behavior remains Unknown.
