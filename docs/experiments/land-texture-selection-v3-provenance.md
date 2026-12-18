# F-269 v3 LAND texture provenance diagnostic

Status: offline diagnostic **Unknown**; no runtime is launched by this
document.

## Retained evidence

**Confirmed:** the reviewed v0.3.71 v3 run reached plugin/contract admission,
all worldspace/LTEX/CELL/LAND ownership and loaded-data checks, and `PointReady`.
The first `GetLandTexture` result was non-null but pointer-unequal to K0/K1/K2;
the typed terminal was `unexpected-texture-pointer`, with zero observations.
The retained capture is `captures/private/land-v3-run-01-20260828T210000Z` with
its matching private runtime root.
The bounded outcome SHA-256 is
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; the
private raw plugin-log SHA-256 is
`13bc27b3958b2437bb156dbaf9634eff65dc1f2416bd00e0ad5eabb44bc10656`; and the
private Proton-log SHA-256 is
`10459adc1c36cf188dd9c7f4c4d42c56a176d0f9b0aef53dfc64559257ca35ae`.
No private bytes are reproduced or tracked. The earlier low-ID explanation is
an **Inference** only; exact pointer source and engine selection are
**Unknown**.

## Diagnostic boundary

Version `0.3.72` uses the distinct
`ogc-land-texture-selection-staging-v3-provenance` contract and event
namespace. On an unexpected pointer it reads only public CommonLib fields:
`TESForm::GetFormID()`/`sourceFiles` and
`TESObjectLAND::LoadedLandData::defQuadTextures[4]` plus
`quadTextures[4][6]`. These fields are pinned to CommonLibSSE-NG commit
`b93280e832f263dbef44e44cbe2936622a02f91a` at
`research/upstream/commonlibsse-ng/include/RE/T/TESObjectLAND.h:62-101` and
`TESForm.h:273-301,352-360`.

The output is fixed and identity-free: synthetic case/point indices, one of
five FormID relations, one of four source relations, one of four loaded-array
relations, K0/K1/K2 presence masks, and null/fixture/unexpected counts whose
definition and layer sums are exactly 4 and 24. It never emits raw pointers,
unknown FormIDs, source names, paths, or engine-selected labels. A LAND that
disappears after `PointReady` yields a separate fixed refusal.

## Next experiment

Independent review may authorize exactly one fresh sanitized provenance
`run-01`. It must use only the dedicated v0.3.72 DLL and frozen v3 fixture.
The result can classify pointer provenance but cannot by itself establish the
engine's general LAND texture-selection semantics. No run-02/03 is authorized.
