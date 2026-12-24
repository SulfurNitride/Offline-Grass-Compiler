# Why Fallout 4 draws more grass for less

Sources: `momusdigital/f4_decomp` at `00cee10bb6d00c76f442f3a86f49d6588ce77835` (1.10.155 names, a decompilation), our own
[file format work](../experiments/E-fo4-grass-files.md), and Oblivion 1.2.0.416's program. Read, not copied.

## Measured

Ryzen 7 9800X3D, Radeon RX 9070 series. Different scenes and resolutions, so the games compare only roughly.

| | plants in 12 cells | added by distant grass |
|---|---:|---:|
| Fallout 4, 1280x720, no thinning | 1.02 and 1.27 million | 0.01 to 0.12 ms |
| Oblivion, density 4, thinned, 2560x1440 | about 0.7 million | 1.7 to 2.6 ms |

Fallout 4's plants were counted in files made again for the two places; at density 2 Oblivion shows 0.22 to 0.41 million.

## How each draws

| | Fallout 4 (Direct3D 11) | Oblivion (Direct3D 9) |
|---|---|---|
| Plants are kept | in a buffer on the graphics card for each group (`InstanceGroup::pVertexStream`) | in main memory |
| To draw a group | set two buffers, `DrawIndexedInstanced` (`f4blk_141d00000_c_o2.cpp:264`) | send all its plants again as shader constants ("instance data", 0x007E6046), 16 bytes each |
| The model | once | copied up to 228 times into one mesh |
| Plants a group | 65,535 / (3 x triangles) or / vertices | up to 228: the constants there is room for |
| In the scene | one object a grass type and 12 x 12 cells; its groups are a plain list with boxes (`CullGroups`, `GroupsA`) | one object, with properties, a group |

- **Confirmed:** the table, from the code. At density 2 Oblivion has 3,300 to 4,700 groups within 12 cells: 12 to 17 MB of
  constants a frame if all were in view. Fallout 4 has 9,900 to 13,900 groups, so it is not that it draws fewer.
- **Confirmed for Oblivion** ([measured](../experiments/E-oblivion-instancing.md)): the processor is the limit at 1280x720, the graphics card
  at 3840x2160. So the way of drawing explains only part of the cost; at high resolutions it is pixels and vertices.
- **Unknown:** whether the graphics card was idle enough in Fallout 4 to hide the cost of its grass there. The frame time alone does not say.
- **Unknown:** how much is overdraw. Fallout 4's grass is sparser near the player.

## What Oblivion could do

Direct3D 9 has instancing too. A prototype [works](../experiments/E-oblivion-instancing.md): it saves processor time, not graphics card time.
