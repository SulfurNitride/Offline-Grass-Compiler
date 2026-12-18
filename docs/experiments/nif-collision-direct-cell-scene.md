# Experiment: normalized direct-CELL collision slice

Status: synthetic and controlled offline diagnostic; native equivalence
unverified.

## Implemented checks

Synthetic exterior CELL fixtures exercise two references sharing one decoded
NIF owner. The experiment verifies distinct stable reference body IDs,
preserved triangle ordinals, independent transforms, canonical merge order,
serialized collision-layer retention, and construction of one normalized BVH
scene. It also verifies that the successful result retains
`largeReferenceMergeUnknown` and reports `nativeSceneComplete=false`.

Default inventory mode keeps native-merge-blocked geometry undemanded. The
explicit direct-slice mode demands it without clearing membership/blocker
facts. Unrelated owner-content provenance, collision layers outside 0..63, and
a narrowed aggregate triangle cap fail transactionally with empty geometry.

## Controlled corpus check

Run `offline_nif_collision_asset_select --cell-scene-census` with explicit
ordered plugin and asset-source inputs. Repeat the same command and compare the
complete stdout bytes for the current diagnostic schema. Record
ready/incomplete status classes and
confirm `direct_slice_native_complete_cells` remains zero.

### 2026-09-12 LZ4-enabled stock rerun before refusal-order repair

**Confirmed:** with the existing local LZ4 package in the Release build, two
schema-10 census invocations had identical stdout bytes, SHA-256
`1e1a3c94fdf0dff30c4b6fca06d720c67edf73cd3620e07fae31d95961f3ad37`.
Both report 7,844 examined cells, 1,336 candidate-bearing ready cells, one
excluded-only ready cell, 2,866 normalized references, 1,859,729 transformed
triangles, one resource-limited cell, and zero native-complete cells. These
counts match the earlier schema-7 census; the full stdout digest differs
because the current diagnostic schema includes newer fields. The LZ4-enabled
portable CTest suite passes 59/59.

The ordered input SHA-256 values are:

| Input | SHA-256 |
| --- | --- |
| `Skyrim.esm` | `2bbc77fdec35a70ef96b710f8c525e50a1db9e63e11a391a0eb9ee8f56d36107` |
| `Update.esm` | `c1795e0a1218da45dbfd523f064f1857b42805c49714c46091e75277e525aed9` |
| `Skyrim - Meshes1.bsa` | `49cc83cd6592a676481d62c8483657ac94aa51fc15c66b1a35a8f5fcbb870880` |
| `Skyrim - Meshes0.bsa` | `3bcb3e42edb00aa63a06af43a6a5a092029632e9a3fdd2c90fced0cc07db5c7d` |

The Release CLI SHA-256 was
`79ef5673bb23732eb970334823bd579c2bdf2830cf4e02247824de63e688762c`.
The worktree is based on commit `af4543d997b5d1cf996e8ee5d3aa5c6adb3887a0`;
the modified working-tree source SHA-256 values were
`offline/src/NifCollisionCellScene.cpp` =
`8569255a45de0a0d5c9a9dabf99d968309739e41a0bf652a790ce327ed6f066f`
and `offline/tools/NifCollisionAssetSelect.cpp` =
`3b049b6df873131847e37a0a95cd131fb81eefa06bf0e4def61281705c47c93f`.
The optional LZ4 link and compile definition are selected at
`offline/CMakeLists.txt:10-12,155-161`. A build lacking that package reported
8,135 asset read failures and zero candidate-bearing ready scenes; those
counts are not a valid stock comparison.

Reproduce from the repository root with the four local stock files at the
recorded paths:

```bash
cmake -S offline -B build/offline-sep12 -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DCMAKE_PREFIX_PATH="$PWD/build/native-zydis/x64-linux;$PWD/build/offline-vcpkg/vcpkg_installed/x64-linux"
cmake --build build/offline-sep12 --parallel 4
build/offline-sep12/offline_nif_collision_asset_select --cell-scene-census \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes1.bsa' \
  --asset-source 'bsa=Skyrim Special Edition/Data/Skyrim - Meshes0.bsa' \
  'Skyrim Special Edition/Data/Skyrim.esm' \
  'Skyrim Special Edition/Data/Update.esm'
```

**Confirmed (bounded debugger observation):** a separate RelWithDebInfo build
of the same source and input set stopped at
`offline/src/NifCollisionCellScene.cpp:235`, inside the
reference-count refusal branch at lines 233-237. The result already held
15,172 direct references for that cell. Its default cap is 4,096 at
`offline/include/ogc/NifCollisionCellScene.h:33-38`; the refusal occurs before
any asset placement or triangle accumulation. The private debugger transcript
is retained only under ignored `captures/private/`. The old ADR 0030 wording
that attributed the one cell to the triangle cap was incorrect. No cap or
scene admission rule had changed at that checkpoint.

**Unknown:** native scene membership for those references and whether a native
query would group them in one scene. This diagnostic result cannot be used to
infer a native collision scene or justify cache publication.

### 2026-09-12 physical-blocker precedence repair

**Confirmed (private debugger observation, summarized without game records):**
the 15,172-reference cell in the preceding checkpoint also had the effective
physical blockers `ambiguousCoordinates`, `persistentAttachmentUnknown`,
`enableStateRuntimeUnknown`, and `largeReferenceMergeUnknown`. The old builder
checked its reference count first, so the limit classification masked the
physical blockers. The raw debugger transcript remains under ignored
`captures/private/`; no game record bytes are copied into this document.

The builder now validates the snapshot, reports physical blockers and missing
exterior identity, then enforces the unchanged 4,096-reference cap before
per-reference geometry work (`offline/src/NifCollisionCellScene.cpp:233-270`).
Synthetic tests assert that a blocked oversized cell reports
`incompleteDirectReferences/physicalBlocked`, an identity-ineligible oversized
cell reports `unsupportedCellIdentity`, and an eligible oversized cell still
reports `resourceLimit` with no retained geometry. The first blocker-precedence
test failed against the old order and passes after the change.

**Confirmed (repeated controlled stock census):** both current schema-10 runs
are byte-identical, SHA-256
`b45542b374cfef7d4b5fd67de6932360ef8d859edc3c2ce83e12f055ee6750be`.
Compared with the preceding LZ4-enabled run, exactly three fields change:

| Field | Before | Current |
| --- | ---: | ---: |
| `direct_slice_incomplete_cells` | 6,468 | 6,469 |
| `direct_slice_incomplete_physical_blocked_cells` | 1,266 | 1,267 |
| `direct_slice_resource_limited_cells` | 1 | 0 |

All 1,336 ready candidate slices, 2,866 normalized bodies, 1,859,729
triangles, and zero native-complete claims remain unchanged. The final
LZ4-enabled portable suite passes **60/60**. Current source SHA-256 is
`30e0217cda10941e5253a78a92924a05b70d11129c39029cb4bb239ae49454ad`
for `offline/src/NifCollisionCellScene.cpp` and
`301fe9fd2115161694baba11194234e716a760364328bd02948559c8d8128486`
for `offline/tests/CollisionAuthoringInventoryTests.cpp`; the Release CLI
SHA-256 is
`a6aa075744ffd3860f229e98a5f73ab43ced38109844b11f996db6f25a18f3d7`.
The four input digests and command above are unchanged.

**Unknown:** native scene grouping and attachment remain unobserved. This
repair changes the diagnostic first-failure label, not scene geometry, the
reference policy, native-completeness claims, or cache publication.

## Promotion gate

This experiment cannot promote native scene completeness. Promotion requires
decisive evidence for WRLD RNAM merge, actual CELL/neighborhood attachment,
missing shape conversion, serialized-filter runtime mapping, and NGIO query
semantics. Until then, compiler generation must reject these slices as an exact
scene source or expose their use as explicitly incomplete diagnostic behavior.
