# Skyrim 1.6.1170 grass candidate grid

- Status: Patch traversal, dimension, setting cap, cell width, and loop geometry confirmed
- Runtime: Skyrim `1.6.1170.0`
- Oracle: `GrassOracle 0.3.32`
- Candidate caller: Address Library ID `15372`, RVA `0x201610..0x20223F`
- Candidate function: Address Library ID `15381`, RVA `0x203810..0x20434F`

## Dimension formula

The candidate function reads an unsigned half-extent from the grass manager at
offset `0x78`, the current GRAS `positionRange` from `GrassParam+0x0C`, and the
runtime integer at RVA `0x1FD6430`. Address Library ID `359421` resolves to
`0x1FD6428`; pinned NGIO-NG reads `ID 359421 + 8` as `iMinGrassSize` and writes
the public `iMinGrassSize:Grass` setting when configured. The identities are an
exact address match.

For the supported positive-input domain, the loaded instructions compute:

```text
fullWidth        = float(halfExtent) * 2
formDimension    = trunc(fullWidth / positionRange)
settingDimension = trunc(fullWidth / float(iMinGrassSize))
dimension        = min(formDimension, settingDimension)
halfCellWidth    = fullWidth * (1.0 / dimension) * 0.5
cellWidth        = halfCellWidth * 2
```

The controlled fixture logs `halfExtent=128` and the default
`iMinGrassSize=20`. Its three observed position ranges produce:

| Position range | Form dimension | Setting cap | Final dimension | Cell width |
|---:|---:|---:|---:|---:|
| `30` | `8` | `12` | `8` | `32` |
| `32` | `8` | `12` | `8` | `32` |
| `40` | `6` | `12` | `6` | `42.666668` |

**Confirmed:** private run `20260817T051719Z` logged those exact `8/8/6`
dimensions while retaining canonical placement digest
`bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

## Setting sweep

The isolated test INI was changed only for one run to `iMinGrassSize=50`.
Private run `20260817T051814Z` logged `min-grass-size=50` and dimension `5` for
all three position ranges. This is exactly `trunc(256/50)`. The changed layout
produced the expected different placement digest
`5af889c99d32822f2681df8aa815e544b5a91a613e9edb356373d50d26b92529`;
the test INI was then restored.

**Confirmed:** `iMinGrassSize` is a maximum-density cap on the per-form
candidate grid. It changes spacing indirectly by changing the dimension; it is
not a later probabilistic density multiplier.

## Loop geometry

Both loop indices run from zero through `dimension-1`. Before random XY jitter,
each axis uses the center of its subdivision:

```text
center(index) = base + (index + 0.5) * cellWidth
jitter range  = [-halfCellWidth, +halfCellWidth)
```

The density plane uses corresponding normalized coordinates
`(index+0.5) * (2.0/dimension)` across the row-major 3x3 GrassParam grid. Thus a
dimension of eight creates 64 candidate cells for one GrassParam, while a
dimension of five creates 25. A zero interpolated density skips the RNG call;
a nonzero value consumes the bounded `0x7FFF` density draw before any XY draws.

## Caller construction

The complete live-memory caller capture has SHA-256
`8c2c707f7674b522fcc625b21a46a2386a856faf281f29068ffa2c3038b9a0fc`.
ID `15372` creates sixteen `0x50`-byte GrassParam slots, seeds the shared RNG
from its two signed context coordinates, builds active parameters through ID
`18758`, and constructs the `0x48`-byte context passed to ID `15381`. Confirmed
pointer fields include LAND at `+0x10`, the current patch-base pointer at
`+0x18`, GrassParam at `+0x20`, and the same parameter's 3x3 density plane at
`+0x28`. Water distance/state/level and minimum/maximum slope occupy
`+0x30..+0x40` and are now decoded in the focused function note.

An earlier manually extracted caller-window file came from the packed on-disk
executable and is rejected for instruction evidence. Version `0.3.29` added the
bounded live-memory range specifically to replace it.

## Twelve-cell packed-coordinate block

The candidate context begins with signed cell coordinates. ID `15381` performs
signed division by 12, multiplies the truncated quotient back by 12, converts
that block cell to float, and multiplies by `4096.0f`:

```text
blockCell   = trunc(cellCoordinate / 12) * 12
blockOrigin = float(blockCell) * 4096.0
packedXY    = worldXY - blockOrigin
```

The signed division truncates toward zero. Therefore context `(2,-14)` selects
block cell `(0,-12)` and world origin `(0,-49152)`, rather than flooring the Y
coordinate to `-24`. All 64 captured pack-input pairs have exactly one unique
`candidateXY-packedXY` difference: `(0,-49152)`. The first pair changes
world `(8416,-57172)` to packed-local `(8416,-8020)`, exactly matching committed
words 0 and 1 after binary16 encoding.

**Confirmed:** the 32-byte record stores XY relative to a 12-by-12-cell block.
The candidate function adds the origin back after its early binary16 round trip
for world-space terrain queries, but writes the block-local values to the packed
record. Z is not rebased by this path.

## LAND patch-base construction

Loaded helper ID `18756` at RVA `0x2A9AA0` maps one quadrant and one of the
17-by-17 VTXT positions to world XY:

```text
row    = position / 17
column = position % 17
x = cellX*4096 + (quadrant&1 ? 2048 : 0) + column*128
y = cellY*4096 + (quadrant&2 ? 2048 : 0) + row*128
```

The caller subtracts `halfExtent` from both components to create the `+0x18`
patch base. Its index loops begin at manager `vertexInset`, stop before 16, and
advance by `2*vertexInset`. X/column is the outer loop, Y/row is the inner loop,
and quadrant `0..3` is outermost.

Private `0.3.31` run `20260817T053045Z` confirmed `vertexInset=1` and
`halfExtent=128`. For cell `(2,-14)`, position 18 in quadrant zero is vertex
`(8320,-57216)` and becomes base `(8192,-57344)`. The next base is
`(8192,-57088)`; after eight Y patches, X advances to `(8448,-57344)`.
Four quadrants times eight X positions times eight Y positions produce 256
ordered 256-by-256 patches covering the entire exterior cell.

## Standalone implementation

`BuildGrassCandidateGrid` implements the positive-input formula and Skyrim's
float operation order. Regression tests cover the default `8/8/6` result, exact
float widths for dimension six, the `iMinGrassSize=50` cap, and invalid zero
inputs. `ComputeGrassBlockOrigin` and `RebaseGrassCandidate` implement the
confirmed signed 12-cell grouping and reproduce the first captured XY pair.
`ComputeLandscapeAlphaVertexWorldPosition` and `BuildGrassPatchAnchors`
reproduce the helper transform and all 256 ordered bases for the fixture cell.
Candidate-grid jitter and the already-matched RNG can now be composed on these
bases once the intervening terrain/constraint calls are resolved.

## Remaining questions

- Whether every worldspace uses half-extent 128 or supplies another manager
  value.
- Exact behavior for malformed nonpositive or nonfinite GRAS position ranges;
  the standalone helper currently reports an empty grid for that unsupported
  domain and for positive ranges whose computed dimension is nonfinite or
  outside the `uint32_t` domain.
