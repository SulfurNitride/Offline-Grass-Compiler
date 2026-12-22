# Skyrim SE CGID format

- Status: **Confirmed** for Skyrim `1.6.1170.0` and the tested external corpus
- Offline implementation: `OfflineGrassCore 0.1.6`
- Byte order: little-endian, packed with no alignment padding

## Evidence

The private isolated run `20260817T071103Z-cgid-fixture` used the stock game,
NGIO's native-writer repair, an isolated Proton prefix, and a headless
854-by-480 Gamescope session. It produced
`Tamrielx0002y-014.cgid` without touching the Steam or Fluorine prefixes. The
250,410-byte file has SHA-256
`f0e1d1cefd6357074e1c9f95404e0c685ecfa941d8e4992eaf384437b8fbfa1c`.

## Filename contract

**Confirmed:** the native/NGIO-compatible leaf name is
`{WRLD EDID}x{cell X:04}y{cell Y:04}.cgid`. The private native fixture is
`Tamrielx0002y-014.cgid`; NGIO independently uses `{}x{:04}y{:04}` in
`src/GidFileCache.cpp:657-663` and changes native `.gid` to `.cgid` in
`include/GrassControl/GidFileCache.h:132-159`. Width four is a minimum including
the sign: `2 -> 0002`, `-14 -> -014`; wider coordinates are not truncated.

**Implementation policy:** `BuildGrassCacheFilename` returns only a safe leaf
component. Empty/all-dot EDIDs, slash or backslash, NUL/C0/DEL controls, and
cross-platform path-syntax bytes are rejected. Embedded ordinary dots are
allowed because the fixed suffix prevents them from becoming `.` or `..` and
they cannot introduce a directory boundary. This validation is intentionally
stricter than the observed formatter and prevents output-directory escape.

Loaded-code evidence for the same runtime includes:

- Address Library ID `76329`, writer RVA `0xE1E3B0..0xE1E47F`, SHA-256
  `e33b907ea293d8d3a2b171e1e8a5cd6ef66705f95dd3d6d10c68ad4bc0677ea9`;
- ID `76352`, raw-write helper RVA `0xE1F140..0xE1F19F`, SHA-256
  `9c04dda55433da00aae8593c4e31512965f395e61e7323da3841aede7a82ba2b`;
- ID `76324`, reader A RVA `0xE1DB40..0xE1DCEF`, SHA-256
  `b57982bf29b7b032a411929462fd09156cb0e6aa2711b4993a5ad9df4c1f45bc`;
- ID `76327`, reader B RVA `0xE1E150..0xE1E2DF`, SHA-256
  `6acd51a8b4bd54fcc27788452f622acdc8d27058aa02e53b2122ecd4152c72a2`;
- ID `76351`, raw-read helper RVA `0xE1F0E0..0xE1F13F`, SHA-256
  `484e4f71b54c2ee6fef7a7212f6a54268b7750eaf90169b2c19ab999905b48d4`.

A later bounded loaded-code inspection established the construction of the
previously opaque patch field:

- ID `15383`, grass-type loader RVA `0x204420`, allocates a 0x1A0-byte object
  at `0x20487C..0x204893` and calls ID `76314` at RVA `0x2048A6` with the
  loaded `BSTriShape`;
- ID `76314`, `BSMultiStreamInstanceTriShape` grass conversion constructor RVA
  `0xE1CF60`, constructs the instance-group array, initializes `+0x180` and
  `+0x188`, and initializes `+0x17C` later, but never writes `+0x178`;
- ID `70649`, geometry copy helper RVA `0xD2D1A0`, copies only the source
  `BSTriShape` triangle and vertex halfwords at `+0x158` and `+0x15A`; it does
  not copy either value to `+0x178`;
- ID `76313`, the ordinary constructor RVA `0xE1CED0`, does explicitly zero the
  eight bytes beginning at `+0x178`, demonstrating that the grass conversion
  path is the exceptional omission;
- ID `76323`, `AddGroup` RVA `0xE1D7D0`, multiplies the untouched `+0x178`
  dword by the group instance count with 32-bit wrapping and stores the result
  at `InstanceGroup +0x48`.

The pinned NGIO-NG commit
`cae68b63291b221dc79d36dc2751da35735c3ed6` repairs the SE save path at
`src/GidFileCache.cpp:29-47`: the patched call writes the serializer's 36-byte
inline storage and then its dynamic backing storage. That split is an internal
buffer detail, not a 36-byte on-disk header.

Independent validation used the GTS Black Book commit
`bec30bb03097e7d8516b8d186ed413719f85fa04` and its `Misc` release asset
`GTS_-_CC_Pre-Generated_Grass.zip` (2,273,878 bytes, SHA-256
`329da133cdfc81d27a68c266de53da89a21a1b53d2eeb2c7c219bf1acfb3d918`).
The strict reader consumed 128 of 142 files exactly. The other 14 contain two
complete CGID documents concatenated; a prefix parser consumed all 156
constituent documents with zero framing failures. Production decoding rejects
those trailing bytes instead of silently accepting a corrupt cache.

## Exact grammar

```text
FILE  = u32 grass_type_count
        GRASS_TYPE[grass_type_count]

GRASS_TYPE = u32 model_path_bytes_including_nul
             byte model_path[model_path_bytes_including_nul]
             f32 wave_period
             u32 runtime_form_id
             u8 uniform_scale
             u8 fit_to_slope
             u8 vertex_lighting
             u32 patch_count
             PATCH[patch_count]

PATCH = f32 center_x, center_y, center_z
        f32 half_extent_x, half_extent_y, half_extent_z
        u32 instance_aux
        u32 instance_count
        u32 halfword_stride
        u16 packed_words[instance_count * halfword_stride]
```

Current stock-compatible files use `halfword_stride=16`, so each instance is
the already-confirmed 32-byte payload. The reader preserves arbitrary nonzero
strides and the raw auxiliary field rather than assuming more than the format
proves.

The three GRAS flag bytes are emitted in uniform-scale, fit-to-slope, then
vertex-lighting order. `wave_period` matches winning GRAS DATA values directly;
it is not a NIF bound. `runtime_form_id` is the loaded FormID written by Skyrim.
The standalone resolver now performs the inverse mapping after origin-FormKey
resolution, assigning independent full and light index spaces with width and
count validation.

`instance_aux` is the serialized instance-group triangle-total slot. The native
path computes it as the `BSMultiStreamInstanceTriShape` dword at `+0x178`
multiplied by `instance_count` with 32-bit wrapping. A newer, separately
inspected CommonLibSSE-NG revision labels these fields `meshTriCount`,
`InstanceGroup::triCount`, and `GroupHeader::triCount`; those names are useful
semantic corroboration, not evidence from this project's pinned CommonLib
commit, where `+0x178` is still named `unk178`.

The grass conversion constructor does not initialize `+0x178` from the NIF or
at all. Actual NIF triangle and vertex counts are copied separately into the
base `BSTriShape` halfwords at `+0x158/+0x15A`. The captured stock
`RockGrass01.nif` has 54 triangles and 47 vertices, while its newly allocated
runtime object happened to retain `0x029D029C` at `+0x178`; count 404 therefore
produced `0x1FC81E30`. Other types in the same fixture retained zero. These are
allocator-provided bytes, not asset-derived values.

Consequently byte-identical reproduction of Skyrim's emitted field is not a
deterministic function of a modlist and is not an asset-resolution prerequisite.
The lossless codec continues to preserve values it reads. A new writer must not
claim byte identity for this field. Its shipping policy remains open between a
canonical zero and the apparent intended value `NIF triangle count * instance
count`; the choice requires the bounded loader/rendering validation below.

The known consumption boundary is narrower than full rendering. The native
visible-group triangle-count virtual sums `InstanceGroup +0x48`, so the value
does affect reported visible triangle totals. Native instance-buffer allocation
in `AddGroup` instead uses instance count and halfword stride, not this triangle
field. Whether zero or an intended triangle total changes actual draws or cache
acceptance has not yet been established.

## Exact type and patch construction

**Confirmed for Skyrim 1.6.1170.0:** caller ID `15372` visits quadrants `0..3`.
Within each quadrant it visits the 64 256-unit LAND patches with Y inner and X
outer. For each patch, ID `18758` emits the base/default-texture grass linked
list first, then numbered texture channels `0..5`, preserving linked-list order
inside every list. The caller provides a hard output capacity of 16
`GrassParam` entries. The runtime maximum-types setting is tested separately
for each linked list before append; for a nonnegative raw setting `n`, the
observed comparison admits at most `n+1` non-null links from that list.

The serialized type table is not fixed at 16. It is a dynamic array ordered by
the first returned shape pointer encountered during the traversal above. The
entry is created before candidate acceptance, so a type with no accepted
instances is still serialized with patch count zero. Repeated parameters that
resolve to the same shape reuse the existing type entry.

For one type, accepted records are appended without reordering across every
spatial patch in the current quadrant. At the end of that quadrant, caller RVA
`0x201BBE..0x201BF8` invokes `DoneAddingInstances` for every active type. ID
`76320` then splits the accumulated records into consecutive chunks of at most
`shape+0x17C` and appends each returned group index to that type's vector. A
serialized `PATCH` can therefore span several 256-unit LAND patches, but it
never spans two quadrants. Empty spatial patches and empty quadrant flushes
create no serialized patch.

ID `77298`, RVA `0xE48150..0xE4818F`, computes the exact per-shape capacity from
the source `BSTriShape`:

```text
max_instances_per_group = min(
    floor(65535 / (triangle_count * 3)),
    floor(65535 / vertex_count))
```

The stock RockGrass mesh has 54 triangles and 47 vertices, hence capacity 404.
The fixture's four RockGrass quadrant totals split as
`923 -> 404,404,115`, `942 -> 404,404,134`, `775 -> 404,371`, and
`67 -> 67`, exactly accounting for its nine RockGrass patches.

ID `76323` decodes words 0/1/2 for every record in a chunk, adds the shape's
12-cell block origin to X and Y, and scans world-space minima/maxima. ID `76320`
passes the same `30.0f` constant from RVA `0x1AD28E0` to every `AddGroup` call.
For each axis the stored values are therefore:

```text
lower       = minimum - 30
upper       = maximum + 30
center      = lower + (upper - lower) * 0.5
half_extent = upper - center
```

All 29 fixture groups obey those equations exactly after restoring block origin
`(0,-49152)`. The padding is a single native constant for every type and group
on this runtime path, not a per-model estimate.

Pinned NGIO-NG commit `cae68b63291b221dc79d36dc2751da35735c3ed6`
extends only shape staging, not group capacity. Its `src/Hooks.cpp:340-382`
patch treats a matching shape as reusable while
`instanceCount * halfwordStride * 2 < 0x20000`; otherwise it allows a duplicate
hash key by NOPing the stock equality branch at ID `15385 + 0x68`, RVA
`0x204DB8`. A newly selected duplicate shape becomes another serialized type
entry at that point in traversal order. Native `AddInstances` has a separate
strict `<0x40000` staging-buffer bound and skips an entire append that would
reach or exceed it.

The NGIO patch runs only under `Config::ExtendGrassCount`. With it off, the
stock engine keeps one type per shape. The five-master reference sweep confirms
this, and the assembler now defaults to that rule
([ADR-0121](../decisions/0121-stock-engine-type-duplication-default.md)).

## Captured fixture result

The private Tamriel file contains 7 grass types, 29 patches, and 7,781 packed
instances. `offline_cgid_inspect` decodes it to exact EOF and semantic
decode/encode reproduces every one of its 250,410 bytes.

## Remaining boundary

Container framing, runtime FormID assignment, type/patch ordering, mesh-derived
group capacity, quadrant flushing, and patch bounds are no longer unknown.
Primary owning-LAND placement and lossless ordered type inputs are now
standalone. The pure logical assembler can produce a measured CGID when the
caller supplies each GRAS model's exact root-child-zero triangle/vertex counts;
it applies the NGIO 128 KiB duplicate threshold and the closed grouping/bounds
rules. Stock archived NIF resolution is implemented and validated for all 25
distinct Skyrim-plus-Update grass model paths. Arbitrary-mod-list archive/loose
priority, unsupported legacy or unusual NIF layouts, non-LAND collision/cliff
relocation, and four missing-VHGT base cells still gate a general production
claim. `instance_aux` no longer requires asset source reconstruction,
but its deterministic shipping policy remains pending:
generate otherwise identical caches with zero and intended triangle totals,
load both through the native reader, and compare acceptance, instance-buffer
construction, visible triangle accounting, and rendered output. The bounded,
controlled-field protocol and decision rule are specified in
[CGID triangle-total writer policy](../archive/experiments/cgid-triangle-total-policy.md).
