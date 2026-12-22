# Fallout 4 collision

- Status: **Confirmed** for the shapes below, with a throwaway Python decoder on
  the base game's outdoor models. No product code yet.
- Source: the bytes themselves, `Fallout4.esm` object bounds (OBND) as the check.

## Container

`bhkPhysicsSystem` holds a Havok packfile (magic `57e0e057 10c0c010`, file
version 11, 8-byte pointers, little-endian). Three sections: `__classnames__`,
`__types__`, `__data__`. Pointers in `__data__` come from the local, global and
virtual fixup tables; the virtual ones name each object's class. Lengths are in
Havok units; 1 unit = 69.99125 game units.

Offsets below are from the start of each object. An array is a pointer, then a
32-bit count.

| Object | Fields |
|---|---|
| `hknpPhysicsSystemData` | `+0x40` bodies, 0x60 bytes each: shape pointer `+0`, position `+0x30`, rotation `+0x40` |
| `hknpCompressedMeshShape` | `+0x60` pointer to its `…ShapeData` |
| `hknpCompressedMeshShapeData` | box `+0x20`/`+0x30`; arrays: sections `+0x50`, primitives `+0x60`, shared indices `+0x70` (u16), packed vertices `+0x80` (u32), shared vertices `+0x90` (u64) |
| its section, 0x60 bytes | offset and scale, 6 floats `+0x30`; first packed vertex `+0x48`; first shared index `+0x4C >> 8`; primitives `+0x50`, first `>> 8`, count `& 255`; packed vertex count `+0x58` (u8) |
| `hknpConvexPolytopeShape` | vertices: count and offset (u16) at `+0x30`; faces `+0x44`; face indices `+0x48` |
| `hknpDynamicCompoundShape` | `+0x60` instances, 0x80 bytes each: transform `+0`, scale `+0x40`, shape pointer `+0x50` |

- Packed vertex: x 11, y 11, z 10 bits, times the section's scale plus offset.
  Shared vertex: x 21, y 21, z 22 bits across the mesh's box.
- A primitive is four vertex numbers `a b c d`: triangles `abc` and `acd`, or only
  `abc` when `c = d`. Numbers from the packed count on go through the shared
  indices.
- **The body's stored position is not where the shape goes.** `rockcliff06`
  stores (-473, -6280, -1415), yet the shape alone matches the object's bounds
  within 2 units. **Inference:** the NIF node that owns the collision object
  places it; in `rockcliff05` seven of eight bodies equal their nodes' positions.

## Check

All 505,171 outdoor objects whose model has collision:

- 487,957 (96.6%) decode, 10,198 models, 1.7 million mesh triangles. No mesh
  vertex lies outside its mesh's own box.
- Of the 9,413 with one body, 89% (91% by placed objects) stay within 10 units
  of the object's bounds. The rest is not explained one by one; the worst are
  effects, water, trigger and animated models. Nodes were not applied.

## Not read

| What | Placed objects |
|---|---|
| 254 merged objects (`scol\…`) with a mesh variant whose indices do not fit | 8,959 |
| `hknpScaledConvexShape`, `hknpCapsuleShape`, `hknpConvexShape`, `hknpSphereShape`, `hknpStaticCompoundShape` | 8,304 at most |

**Hypothesis:** a SCOL record lists its parts, so the parts' own collision can
stand in for the unread variant.
