# REA: loaded LAND coordinate-query arithmetic

Date: 2026-10-09. Scope: helper `0x2A9390` with loaded LAND and flags 6,
including its recursive flags-4 call. This continues the
[texture selector investigation](../archive/research/rea-skyrim-static-recovery.md).

## Identity and scope

All addresses are RVAs at image base `0x140000000`. Original image SHA-256:
`c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`.
Private derived image SHA-256:
`d5240a67210dae8cc93fce018dc039cffc08b73f749cb066ea2ba7599e877b4b`.
REA 6.2.0/Ghidra 12.1.4 supplies instruction and decompilation evidence.
The prior 29-range retained runtime comparison does not attest this entire
new query/helper trace. The derived PE was not launched as an application.

The selector calls this helper with flags 6, then consumes the final quadrant
and vertex. This report describes that lower-level query, not GetLandTexture's
coordinate cache, initial CELL choice or the grass-parameter builder.
It does not authorize replacing the builder's established six-alpha behavior.

## Mixed float/integer output layout

**Confirmed (Q01):** the decompiler's uniform `float*` interpretation is wrong
for index fields. Assembly stores integer DWORDs at the offsets below.

| Query-buffer offset | Meaning / representation |
| --- | --- |
| `00,04` | CELL-local XY, binary32 |
| `08,0C` | Quadrant-local XY, binary32 |
| `10,14` | Quadrant X/Y, signed integer |
| `18` | Quadrant index `qx + 2*qy`, integer |
| `1C,20` | XY within the selected 128-unit square, binary32 |
| `24,28` | Square X/Y, signed integer |
| `2C` | Copy of quadrant index, integer |
| `30,34,38` | Snapped world XYZ, binary32; not written on flags 4 alone |
| `3C` | Selected vertex index, integer |
| `40,44,48` | Three ordered triangle vertex indices, integers |
| `4C,4D` | Triangle parity and side, bytes |

With loaded data present, its `+0x49B8/+0x49BC` integers supply CELL
coordinates. Bounds checks include both outer edges of the 4096-unit CELL.
The tested domain uses ordinary finite coordinates with representable signed
conversions and no CELL-coordinate shift overflow. Nonfinite inputs and
extreme coordinate/processor behavior need separate treatment.

## Boundary bands come from integer truncation

**Confirmed (Q01):** let `T(v)` mean truncation toward zero to signed int32
within its supported range, and apply binary32 rounding at each floating
operation. For each CELL-local coordinate `l`, the quadrant coordinate starts
as `T(l * 2^-11)`. It is decremented when `T(l) != 0` and
`T(l) % 2048 == 0`. The selected quadrant's world origin is then subtracted
from the input to form quadrant-local XY. Square selection repeats this
operation with divisor 128 and scale `2^-7`.

These remainder predicates operate on truncated integers, not on exact
floating-point multiples. Positive local bands `[2048k,2048k+1)` and
`[128k,128k+1)` at nonzero multiples therefore take the decrement branch.
This includes fractional positions just above a nominal boundary. See
`0x2A9492..0x2A9502` and `0x2A95B5..0x2A961D`.

Flags mask `0x4` has a separate shortcut: it checks whether **both absolute
world coordinates**, after truncation, have remainder zero modulo 128.
When they do, it selects the vertex by signed integer division of truncated
quadrant-local XY by 128, combining X with 17 times Y. Negative-world qualifying
bands lie just below their multiples; near zero, `(-1,1)` qualifies. The
shortcut can bypass the actual nearest vertex. See `0x2A96F6..0x2A9743`.

## Triangle order decides distance ties

**Confirmed (Q01):** let square coordinates be `(sx,sy)`,
`b = sx + 17*sy`, and square-relative XY be `(rx,ry)`.

| Square parity | Ordered triangle vertices |
| --- | --- |
| Even | `[rx <= ry ? b+17 : b+1, b, b+18]` |
| Odd | `[binary32(rx+ry) > 128 ? b+18 : b, b+1, b+17]` |

The diagonal comparisons are inclusive on the even `<=` branch and exclusive
on the odd `>128` branch. If the absolute-coordinate shortcut does not apply,
the query visits these three vertices in order and computes their binary32
XY squared distances. The shown order is rounded Y square, rounded X square,
then their rounded sum. It replaces the selected vertex only on a strictly
smaller distance; equal distances retain the earlier entry. Height is not
used in this comparison. See `0x2A966D..0x2A96E5` and
`0x2A9770..0x2A97C0`.

**Confirmed (Q02–Q06):** the vertex helper `0x2ADCF0` derives XY from vertex
index modulo/divided by 17, multiplied by 128, plus the initialized quadrant
origins. Its Z is the selected `heights[quadrant][vertex]` plus loaded-data
`+0x49C0`. LAND construction `0x2A3770` invokes initializer `0x2AE160`
once. Both scalar and SIMD initializer branches establish the four XY origins
`(-2048,-2048), (0,-2048), (-2048,0), (0,0)`.
The raw image's zero-filled globals are not the initialized values.

## Flags 6 snap, then query again

**Confirmed (Q01):** after initial vertex selection, mask `0x2` makes the
query obtain its XYZ, write the snapped world point at `+0x30..+0x38`,
clear mask `0x2`, and recursively call itself with that point and the same
LAND object. Flags 6 therefore become flags 4. This overwrites quadrant,
vertex and triangle fields with the recursive result; it does not repeat
CELL selection or rewrite snapped XYZ on the flags-4 return.

At a quadrant seam, the final quadrant can differ from the first selected
quadrant. The reported Z still belongs to the first selected vertex. This is
observable with deliberately distinct synthetic seam heights, and matters
when interpreting the buffer even if a valid terrain seam has matching Z.

The following were independently derived before instruction emulation and
all five then matched the recovered instructions:

| LAND CELL | Input XY | First selection and final flags-6 result |
| --- | --- | --- |
| `(0,0)` | `(64,64)` | First triangle `[17,0,18]` tie: snap `(0,128)`, final `q0/v17`. |
| `(0,0)` | `(192,64)` | First triangle `[1,2,18]` tie: snap `(128,0)`, final `q0/v1`. |
| `(0,0)` | `(2050,2050)` | First `q3/v0`, snap `(2048,2048)`, recursive final `q0/v288`. |
| `(-1,-1)` | `(-128.5,-128.5)` | Absolute-coordinate shortcut: snap `(-256,-256)`, final `q3/v252`. |
| `(-1,-1)` | `(-128,-128)` | Shortcut: snap unchanged, final `q3/v270`. |

## Verification and remaining boundary

**Confirmed (instruction emulation):** 20,663 synthetic cases completed with
zero execution errors, 17,333 true and 3,330 false returns. The run executed
10,056,848 target instructions with a per-case maximum of 756. Its distinct
height control at `(2050,2050)` returns final `q0/v288` with Z `12250.75`,
from first `q3/v0`; the final vertex's synthetic height would be `538.75`.
These deliberately discontinuous seam heights identify the source read; they
do not represent coherent production terrain.

**Confirmed (bounded differential test):** the independently written exact
binary32 reference matches all 20,663 cases with zero mismatches, including
every final 80-byte buffer, every query entry/return snapshot, and all 44,927
vertex-helper outputs. Model/test/input/prediction hashes were frozen before
per-sample comparison; the experiment records the prior aggregate-feedback
disclosure and exact comparison coverage.

The [instruction-emulation experiment](../archive/experiments/land-coordinate-query-emulation.md)
separates recovered-instruction execution with synthetic memory from a
captured game call. Its tool/input hashes, reference comparison and bounded
results are recorded with the experiment. Raw native evidence remains under
`captures/private/20261009-rea-land-query/`.

The final REA bundle has 110 observations: the preceding 96 plus 14 query
observations. Export and close-snapshot identities are:

| Private artifact | SHA-256 |
| --- | --- |
| `rea-evidence-bundle.json` | `36aa93b308241a00d24b8a06781a5a7a95632894b45f43ee6e4b1744d95b971a` |
| `rea-analysis-snapshot.json` | `a1e641350ae210c2a62be0a30a664f4dccc5e340266fb7f44de7bf71dfe18bba` |
| `rea-alias-index.json` | `3bfb5e1bfc39593be9a119225c876bc549d303b990d5b410adc57fc3eacb313f` |

**Unknown:** actual game query inputs, upstream cache hits/misses, loaded
texture pointers and bytes, active patches, and whether these paths explain
any particular historical probe output. The nearest-vertex arithmetic does
not identify a texture without the final loaded quadrant/vertex data.
Existing runtime discriminators and production publication gates remain.

## Principal REA evidence

| Label | Subject | Evidence ID |
| --- | --- | --- |
| Q01 | Complete query assembly | `ev_220283e71716a5f91310c8397a8c529038bb5fd64e7439d2df55b34766e12d8e` |
| Q02 | Vertex position assembly | `ev_441b3bf5002779c83cfa1c976247a140d7ee8f7798d873738e586bb88aff3b4e` |
| Q03 | CELL origin X assembly | `ev_56f0bf4bf407c9502910ce27b6cf7483f4a6ae4b023990d2c03f0b5746f3b03c` |
| Q04 | CELL origin Y assembly | `ev_0514670db71841d339ba3dfe6e8d200452e62f11da5e812e24efd6a9557ae3e0` |
| Q05 | Shared initializer assembly | `ev_73b934b87828e6f9b02337881e306f0daef9ae9ce45407d04c0a2ad97b68b136` |
| Q06 | SIMD initializer constants | `ev_e93aa206c43fe8459c2bb12bb8e45a64b33b8d2463ec4ff43528b8aeab7ec8bb` |

The prior LAND constructor and query pseudocode remain in their original
bundles. Helper decompilation incorrectly reports void returns for X/Y origin
functions; assembly establishes their XMM0 results. Empty or partial xrefs
are not proof that a global is never written: the initializer includes vector
and indexed stores to these arrays.

CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a`,
[TESObjectLAND.h:62-82,96-103](https://github.com/CharmedBaryon/CommonLibSSE-NG/blob/b93280e832f263dbef44e44cbe2936622a02f91a/include/RE/T/TESObjectLAND.h#L62-L103),
supplies the loaded-data pointer, heights/alpha planes and texture-array
layout. Its `unk49B8/unk49C0` labels do not independently establish the
coordinate/height meanings recovered from the instructions here.
