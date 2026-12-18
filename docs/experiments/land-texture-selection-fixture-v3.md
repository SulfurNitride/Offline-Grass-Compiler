# F-268 v3 LAND fixture differential

Status: offline deterministic **Hypothesis**; no v3 runtime has been launched.

## Evidence boundary

**Confirmed:** the retained v0.3.70 v2 run reached lifecycle/main-menu wait,
then untyped `LookupForm(0x000001, "OgcLandTextureSelectionFixtureV2.esp")`
returned null and the probe emitted the bounded
`fixture-worldspace-lookup-refused` terminal with zero observations. The
bounded outcome SHA-256 is
`2bb7c6c0fc4f7aeaab8c2675278adf52c937fed431279bfc97ab573bdca1ccc8`; the
private plugin-log SHA-256 is
`b3ab06010000f245d451183a685c543b9a1991dc88aa3e1ebbdd85d720e9d5bf`.
The omission cause is **Unknown**. An ID-reservation cause is only a
**Hypothesis**.

## Designed differential

`tools/land_texture_selection_experiment_v3_spec.json` is a new canonical
schema-3 identity. Its only fixture record-ID changes are:

| v2 | v3 |
| --- | --- |
| WRLD `0x000001` | WRLD `0x000800` |
| LTEX K0 `0x000101` | LTEX K0 `0x000801` |
| LTEX K1 `0x000102` | LTEX K1 `0x000802` |
| LTEX K2 `0x000103` | LTEX K2 `0x000803` |

CELL/LAND IDs, WRLD EDID/DNAM/DATA, group hierarchy, 13 cases, 25 points,
alpha declarations, nulls, duplicates, and missing-LAND structure are held
constant. The v3 semantic SHA-256 is
`975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890` and the
120978-byte generated fixture SHA-256 is
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2`.
The historical v2 generator/spec/artifact/runner remain separate and are not
reinterpreted as v3.

## Historical v3 artifact and superseding provenance experiment

**Confirmed (historical offline build):** project/plugin version `0.3.71` built the
v3 probe and package. DLL size is `1479168`, SHA-256
`255518d66370228978b1b502b19de97f0b8c08048ca8bce7ac429054f5e22843`; package
size is `507255`, SHA-256
`8e0bc4ef0a8da3eabf0273b8b9b90b0f2a15e2a2e03a3f964cbb9c7d730729dd`.
The historical v3 runner stages only the v3 plugin and invokes the v3 normalizer; its
hermetic Steam-client, Gamescope, FD, profile, and lifecycle controls are
copied from the reviewed v2 architecture without enabling historical v2
normalization.

The retained v0.3.71 run subsequently passed those gates but returned an
unexpected non-null texture pointer; see
[the v3 provenance experiment](land-texture-selection-v3-provenance.md).
That result is bounded evidence only: pointer provenance and engine selection
remain **Unknown**.
