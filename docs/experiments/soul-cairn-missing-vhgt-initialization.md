# Experiment: Soul Cairn missing-VHGT LAND initialization

- Status: **Designed, not run**
- Priority: P0 surface fidelity
- Runtime target: Skyrim `1.6.1170.0`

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

## Minimal behavioral alternative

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
  `0.0f`, base height is Soul Cairn's effective `0.0f`, and every packed normal
  resolves to the same upward unit vector used by flags-5 surface composition.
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
