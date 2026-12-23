# Fallout 4 collision

- Status: **Confirmed**, with two independent readers of all 30,998 models in
  `Fallout4 - Meshes.ba2`. Ours is `core/src/collision/HavokPackfile.cpp`.
- Source: the bytes themselves, with the visible meshes and object bounds (OBND) as the check.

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
| `hknpConvexShape` | as the polytope, vertices only |
| `hknpSphereShape`, `hknpCapsuleShape` | centre `+0x40`; ends `+0x50` and `+0x60` |
| `hknpScaledConvexShape` | shape pointer `+0x30`, scale `+0x40`, translation `+0x50` |
| `hknpDynamicCompoundShape`, `hknpStaticCompoundShape` | `+0x60` instances, 0x80 bytes each: transform `+0`, scale `+0x40`, shape pointer `+0x50` |

- Packed vertex: x 11, y 11, z 10 bits, times the section's scale plus offset.
  Shared vertex: x 21, y 21, z 22 bits across the mesh's box.
- Every shape has its radius at `+0x14`. The collision layer is the low 7 bits of a body's `+0x14`.
- A primitive is four vertex numbers `a b c d`: triangles `abc` and `acd`, or only
  `abc` when `c = d`. Numbers from the packed count on go through the shared
  indices.
- **A primitive `a b b b` is no triangle but a convex piece.** `a` leads to its header in the shared
  indices: `count << 8 | kind`; the number of its first point; with `kind & 0x40`, the upper half of
  its radius as a float, else the mesh's radius counts. Kind `0x50` is a sphere (1 point),
  `0x51` a capsule (2), `0x52` and `0x12` a hull. The points are packed vertices of 4 bytes in the list of
  shared vertices, two to an entry, across the box of the **section** (`+0x10`, `+0x20`).
- `DE AD DE AD` is an empty primitive.
- **The NIF node places the body**, not the position stored in it: `bhkNPCollisionObject` is the node,
  16 bits of flags, the `bhkPhysicsSystem` and the number of the body in it.

## Check

- Bodies whose own position differs from their node's, against the visible mesh of the model, share within 10 units:
  by the node 96.5% (on the root) and 96.7% (below it); by the body 43% and 28%.
- In the Commonwealth of a 34-plugin load order, 495,763 references have collision. The other
  170,000 have models without any.

## Not read

`bhkRagdollSystem`: 75 models, skeletons of creatures.
