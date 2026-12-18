# ADR-0096: Versioned LAND v3 ID differential

Status: historical; superseded by ADR-0097

## Decision

Keep the v2 LAND fixture and its contract, generator, artifact, normalizer,
probe source, and runner as immutable historical material. Introduce a
distinct schema-3 v3 identity whose only synthetic new-record ID changes are
WRLD `0x000800` and LTEX K0/K1/K2 `0x000801`/`0x000802`/`0x000803`. Preserve
all CELL/LAND IDs, points, payloads, hierarchy, and case semantics. Build and
stage only the v3 plugin from `run-oracle-land-texture-v3-isolated.sh`.

## Rationale and evidence

**Confirmed:** the retained v0.3.70 v2 run passed plugin/contract admission but
its untyped `LookupForm` for WRLD local ID `0x000001` returned null. The cause
of omission is **Unknown**; an ID-reservation explanation is a **Hypothesis**.
A versioned byte differential is the smallest experiment that can test that
hypothesis without changing the cases or expected-result claims.

**Confirmed (source pins):** CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` (`TESDataHandler.cpp:28-55`,
`TESDataHandler.h:199-208`, `TESForm.h:273-301,352-360`) and the pinned xEdit
`93cc0bc5a1251936c3c7859eee3150eda12a62d7` / Mutagen
`8c353751dfe442d5bfa943f142543a2416b624e8` sources provide the lookup and
format context. They do not prove v3 runtime acceptance.

## Consequences

The v3 semantic digest, fixture digest, plugin name, contract, event namespace,
artifact, and runner are all distinct, so a v2 log cannot normalize as v3.
The historical artifact was project/plugin version `0.3.71`; DLL and package
pins are recorded in `docs/SOURCES.md`. No live process was launched. A future
provenance invocation must use the shared historical/global
`runtime/private/.land-v2-native.lock` also used by v2; lock contention is a
fail-closed pre-runtime boundary. Review must authorize exactly one v3 run-01;
a successful lookup still would
not establish engine texture-selection semantics without accepted observations.
