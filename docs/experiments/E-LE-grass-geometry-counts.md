# Experiment: Skyrim LE (stream 83) grass model counts

- Status: Complete for NiTriShape and BSLODTriShape; other LE shapes rejected
- Priority: P1

## Question

CGID group capacity is `min(65535 / (3 * triangles), 65535 / vertices)`, read
from the grass shape at `+0x158/+0x15A` (F-056, ID `77298`). For an SSE
`BSTriShape` those are the NIF counts. When a grass model is in the Skyrim LE
format (NIF 20.2.0.7, user 12, Bethesda stream 83) the shape is a legacy
`NiTriShape` with a separate `NiTriShapeData`. Which counts does the engine end
up with?

## Method

1. A GrassOracle hook at RVA `0x2047E3` inside ID `15383` (Skyrim
   `1.6.1170.0`). At that point `rbx` is the loaded model root's
   `children[0]`, the shape the engine instances. The hook logs its RTTI type
   name and the halfwords at `+0x158` and `+0x15A`.
2. In the private sweep game only, the two Frostbound snow-grass models
   `ComplexGrassSnow.nif` and `ComplexGrassSnow2.nif` were replaced by two
   LE models: an `NiTriShape` grass and a `BSLeafAnimNode` +
   `BSLODTriShape` water plant. The fixture cell Tamriel (13,23) was loaded.
3. The same two files were decoded offline by walking every field of the
   stream-83 shape and `NiTriShapeData` blocks.

## Result

**Confirmed** for the two tested models:

| Model | Offline `NiTriShapeData` | Engine shape at ID 15383 |
|---|---|---|
| `NiTriShape` grass | 8 triangles, 16 vertices | `BSTriShape`, 8 / 16 |
| `BSLODTriShape` plant | 62 triangles, 92 vertices | `BSTriShape`, 62 / 92 |

The engine converts both to `BSTriShape` at load and keeps the
`NiTriShapeData` triangle and vertex counts. A `BSLeafAnimNode` root is used
the same way as `NiNode`/`BSFadeNode`: its `children[0]` is the shape.

The run logged six grass shapes; the other four are SSE models and their
counts match their files. The cell's CGID file was not written in this run, so
the result is the counts at the confirmed read site, not a compared cache.

**Stream-83 layout (Confirmed by exact block sizes):** every one of the 24 LE
grass models in the local modlists decodes so that each block ends exactly at
its declared size. Compared with stream 100, `NiAVObject` is identical (no
properties array), and `NiGeometryData` carries a 4-byte material CRC after the
vector flags. Tangents and bitangents follow the normals when vector flag
`0x1000` is set; one UV set follows when flag `0x0001` is set.

**Inference:** the other 22 LE models, which use the same two shape types,
keep their counts the same way.

## Implementation

`DecodeSseGrassNifGeometry` accepts stream 83 when `children[0]` is an
unskinned `NiTriShape` or `BSLODTriShape` referencing `NiTriShapeData`, and
returns that data block's counts. Skinned shapes, `NiTriStrips`, other stream
values and any block that does not end exactly at its size are still rejected.
`BSLeafAnimNode` is accepted as a root for both streams.

Frostbound and vanilla output are byte-identical before and after the change.

## Not covered

- LE `NiTriStrips` grass (none found locally).
- Fallout 3/New Vegas models (stream 34), found in one Fallout-themed mod;
  still rejected.
