# Experiment: Soul Cairn missing-VHGT LAND initialization

- Status: **Completed — Confirmed for the four pinned records**
- Priority: P0 surface fidelity
- Runtime target: Skyrim `1.6.1170.0`

## 2026-09-12 current-host five-master regression

**Confirmed (two offline runs):** the fresh Release compiler processed
Skyrim.esm, Update.esm, Dawnguard.esm, HearthFires.esm, and Dragonborn.esm in
that order. All 52,183 cell-event lines match byte-for-byte across runs,
SHA-256 `788a68f5186759acc684f219acf88bc0d8c1f0369e64e8596e398e2e44c58a46`.
Both complete events report 52,183 ready cells, zero placement failures,
110,357,625 candidates, 19,517,021 accepted instances, 624,544,672 logical
payload bytes, and zero published files; they differ only in elapsed time.
The four guarded Soul Cairn LANDs `00C0D9`, `00C143`, `00C0CD`, `00C0CE` are
ready with respectively 4,645, 2,436, 14,726, and 3,238 instances, matching
the August 20 post-initializer checkpoint. The August 17 four-failure count
describes the earlier pre-initializer build, not a current regression.

The local ESM SHA-256 values are Skyrim.esm
`2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107`,
Update.esm `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9`,
Dawnguard.esm `1bda804009a21228acf6b30aa6aa7a692b247ff8a0313fe9aa69b3617ed4a6c4`,
HearthFires.esm `ad4ca9f32c81e7ddd3e39ec95e03b07841f20712989e598778442ea69b6e6a97`,
and Dragonborn.esm `5f44f343552688c04f73bf83de58b90f70c7376b133fbbcb56b6fe33acf8778b`.
The Release `offline_compile_plan` SHA-256 is
`2f0ac6881451f5314fa248be89bd0d3e5e7f0e37e9676a1e6d2a8a9691519ed9`.
The guarded initializer source SHA-256 values are
`offline/src/LandscapeRecords.cpp` =
`8555b5edd97e761b8a81bb63f1a462e45e63a1dac049854aab39e6c9cd556f5b`
and `offline/tools/CompilePlan.cpp` =
`c40409a07ff40639582dc8bbfa28d0a8b9ec2f0070530fe9975b461135b43fb8`.
The loaded-code and pinned CommonLib source evidence for the initializer is
recorded below. No game process ran; NDJSON stays under ignored
`captures/private/`.

Reproduce from the repository root, redirecting to a fresh private file:

```bash
build/offline-sep12/offline_compile_plan --compile-base-land \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm' \
  'Skyrim Special Edition/Data/Dawnguard.esm' \
  'Skyrim Special Edition/Data/HearthFires.esm' \
  'Skyrim Special Edition/Data/Dragonborn.esm' \
  > captures/private/sep12-base-land-five-master.ndjson
```

## Objective

Determine the exact `TESObjectLAND::LoadedLandData` height and normal values
used for the four grass-bearing Soul Cairn LAND records that intentionally omit
VHGT and VNML. The result must distinguish runtime initialization from the
explicit descriptor-failure fallback in Address Library ID `18763`.

## Confirmed starting evidence

- The winning records are Dawnguard LAND `00C0D9`, `00C143`, `00C0CD`, and
  `00C0CE` in `DLC01SoulCairn`, at cells `(7,8)`, `(8,8)`, `(9,8)`, and
  `(9,9)` respectively.
- Each LAND has `DATA=0x1C`, layers, and no VHGT, VNML, or VCLR. Pinned xEdit
  commit `93cc0bc5a1251936c3c7859eee3150eda12a62d7` labels `DATA` bit `0x001`
  `Has Vertex Normals/Height Map` and bit `0x010` `Auto-Calc Normals` at
  `Core/wbDefinitionsTES5.pas:7888-7902`.
- Soul Cairn WRLD `001408` has explicit DNAM land height `0.0f`, DNAM water
  height `-10000.0f`, WNAM `Skyrim.esm:00003C`, and PNAM `0x0004`; it does
  not request parent land data.
- Complete captured ID `18754` accepts an in-bounds query whenever the LAND has
  non-null `loadedData`; it does not test `OBJ_LAND` bit `0x001`. Complete
  captured ID `18763` then reads the selected inline height plus
  `LoadedLandData+0x49C0`. Its explicit world-default branch runs only when
  descriptor construction fails.
- Complete captured ID `18703` calls ID `18788` at RVA `0x2ACF00` before
  parsing DATA/VHGT. When VHGT is absent, ID `18703` performs no later writes
  to the inline height plane. Pinned CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a` defines the relevant offsets in
  `include/RE/T/TESObjectLAND.h:62-82`.

## Preferred static capture

Using only the isolated oracle prefix and existing read-only loaded-code range
mechanism, capture Address Library ID `18788` from RVA `0x2ACF00` through the
next Address Library entry, ID `18789` at RVA `0x2AD0E0`. The exact requested
range is therefore `0x1E0` bytes.

Disassemble the complete range and capture any direct callee that initializes
one or more of these fields:

1. `LoadedLandData+0x20`, the four 289-float relative-height planes;
2. `LoadedLandData+0x3AD4`, the four 289-entry packed normal planes;
3. `LoadedLandData+0x4888`, the height extents;
4. `LoadedLandData+0x49B8/+0x49BC`, the cell-coordinate values consumed by
   ID `18754`; and
5. `LoadedLandData+0x49C0`, the base height added by ID `18763`.

The static result is decisive only if all relevant initialization writes and
their land/default-height input path are visible. Do not infer zero-filled
members merely from allocation behavior unless the allocator or constructor
write is captured.

## Captured result

The isolated `GrassOracle 0.3.42` capture ran against Skyrim
`1.6.1170.0` using only the private Address Library source
`runtime/private/game-overlay/Data/SKSE/Plugins/versionlib-1-6-1170-0.bin`
(SHA-256
`c4093c569a3c83b26587f4b9ea4c55de9ae6e73b84a2af9fb3fbd30e2fe0d452`). The
raw logs and range bytes are retained only below ignored
`captures/private/20260821T022421Z/` and
`captures/private/20260821T022739Z/`; they are not tracked.
Raw bytes remain private; the hashes, normalized conclusions, and commands in
this experiment are the repository evidence. The second run used these
complete, explicitly bounded ranges:

| Address Library ID | RVA range | Size | Established role |
|---:|---|---:|---|
| 18788 | `0x2ACF00..0x2AD0E0` | `0x1E0` | LAND loaded-data initializer |
| 18802 | `0x2AEC50..0x2AEF00` | `0x2B0` | `0x49D0`-byte LoadedLandData allocation/field initialization |
| 18960 | `0x2B69F0..0x2B6A20` | `0x30` | CELL XCLC coordinate copy or zero path |
| 20483 | `0x3077A0..0x3077F0` | `0x50` | WRLD default-land-height accessor |
| 109694 | `0x153CF48..0x153CF4E` | `0x6` | exact imported percent-plane clear thunk |

**Confirmed:** ID 18802 explicitly writes `+0x4888/+0x488C` to
`(+FLT_MAX,-FLT_MAX)`, clears `+0x49B0` and `+0x49B8`, and writes a zero
dword to `+0x49C0`; no allocator-zero assumption is used. ID 18960 copies the
parent CELL's two XCLC coordinates to `+0x49B8/+0x49BC`, or writes both zero
when the guarded parent path is unavailable. ID 20483 follows the audited
worldspace/default-height path and returns the Soul Cairn WRLD default land
height, `0.0f` under the pinned `PNAM` contract.

**Confirmed:** ID 18788 calls ID 18802, calls ID 18960 for coordinates, and
selects the audited WRLD default height when the parent-land-data condition is
not active. It then writes that same float to all four `289`-entry relative
height planes (`+0x20`), writes `[0,0,0x7F]` to every one of the four packed
normal planes (`+0x3AD4`), writes `[0xFF,0xFF,0xFF]` to every one of the four
color planes (`+0x2D48`), and clears `0x1B18` bytes from the four six-channel
percent planes through the exact bounded ID 109694 thunk. The loop bounds and
all relevant field offsets are visible in the complete ID 18788 range.

The offline primary-LAND path applies exactly these observed values only when
the effective winning LAND, CELL, and WRLD definitions all originate from the
canonical Dawnguard source definitions, the resolved keys are Dawnguard Soul
Cairn WRLD `001408` and the four pinned LAND/CELL/local-coordinate/layer-count
tuples, `DATA=0x1C`, source-encoded context IDs match their resolved local IDs,
and VHGT/VNML/VCLR are absent. The effective winning WRLD must also retain
DNAM land-height bits `0x00000000` (`+0.0f`), raw WNAM `0x0000003C`, resolved
parent `Skyrim.esm:00003C`, and PNAM flags `0x0004`. Unsupported variants and
winning overrides fail closed as `missing-height-data`.

## Minimal behavioral alternative (superseded)

If initializer callees make the static capture larger than a bounded probe,
load one isolated Soul Cairn cell containing LAND `00C0D9` and log, after LAND
loading and before grass placement:

1. LAND `data.flags`, parent CELL FormID, and WRLD FormID;
2. all 1,156 floats at `loadedData+0x20` and the float at `+0x49C0`;
3. all 3,468 bytes at `loadedData+0x3AD4`; and
4. the two coordinate dwords at `+0x49B8/+0x49BC`.

Publish only hashes, unique-value/count summaries, and representative decoded
values. Keep the raw proprietary runtime log under ignored
`captures/private/`.

## Interpretation

- **Confirmed flat WRLD-default initialization:** all relative heights are
  `0.0f`, base height is explicitly initialized to `0.0f`, and every packed
  normal is `[0,0,127]`; the colors are explicitly white and the percent planes
  are explicitly zeroed.
- **Confirmed other initialization:** implement the captured values and input
  path exactly, including any parent-land-data inheritance performed by the
  initializer.
- **Inconclusive:** the LAND is not fully loaded, arrays are logged before
  initialization completes, only ID `18763`'s descriptor-failure result is
  observed, or a later terrain/mesh stage can still mutate the planes.

Do not substitute a neighboring LAND. ID `13344` floor-selects the CELL at the
query position, while ID `18763` uses the selected owning LAND's initialized
inline data for an in-bounds descriptor.

## Cleanup

Remove only the temporary range/probe from the isolated oracle build, restore
the canonical oracle artifact, and verify the established placement digest.
Do not modify Steam, Fluorine, or mod-manager prefixes. Preserve raw evidence
only in the ignored private-capture tree.
