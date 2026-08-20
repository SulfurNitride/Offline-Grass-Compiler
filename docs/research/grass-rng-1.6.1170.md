# Skyrim 1.6.1170 grass RNG

- Status: Core state, seed, draw, bounds, grass reseed, and first draw prefix confirmed
- Runtime: Skyrim `1.6.1170.0`
- Oracle: `GrassOracle 0.3.28`

## Resolved functions

The pinned Address Library maps:

| ID | RVA | Role |
|---:|---:|---|
| `14774` | `0x1E5190` | Process-global random-object accessor |
| `68272` | `0xCCA270` | Constructor |
| `68275` | `0xCCA2D0` | Seed state |
| `68276` | `0xCCA350` | Bounded 32-bit draw |

The accessor's initialization guard uses compiler TLS machinery, but it returns
one static object at module RVA `0x20F6C50`; the random state itself is not
thread-local.

## State and initialization

The object contains 624 32-bit state words at offset `0x4`, a state index at
`0x9C4`, and a seeded byte at `0x9C8`. Construction sets the index to 625 and
the seeded byte to false. A lazy first draw calls the executable import
`_time64`, passes its low 32 bits to the seed routine, and the seed routine also
calls CRT `srand` with the same value.

Grass does not depend on that time seed. Caller ID `15372` obtains two signed
generation-context coordinates, multiplies them at RVAs `0x201782..0x201786`,
and explicitly calls the seed routine at `0x201795` before building candidates.
For the captured context `(2,-14)`, the seed is unsigned `0xFFFFFFE4`, logged as
`4294967268`.

**Confirmed:** this coordinate-product reseed explains why clean grass captures
remain deterministic across launches even though the process-global object was
initially time-seeded.

## Seed recurrence

With 32-bit wraparound:

```text
state[0] = seed
state[i] = 0x6C078965 * (state[i-1] ^ ((state[i-1] >> 30) + i))
index = 623
```

The placement of `+i` inside the XOR/multiply differs from the standard
`std::mt19937` initialization recurrence. The engine generator must therefore
not be replaced with the C++ standard Mersenne Twister despite sharing several
constants with it.

## Twist and temper

When the index reaches zero, the captured implementation updates all 624 words
in place. In standalone notation matching the loaded instructions:

```text
next  = (i < 623) ? state[i+1] : 0
mixed = (next % 624) + (state[i] & 1)
value = state[(i + 397) % 624] ^ (mixed * 2)
if mixed is odd: value ^= 0x9908B0DF
state[i] = value
```

The final `next` reads the index dword, which is zero whenever this twist path
is entered. The selected state word is then tempered exactly as:

```text
x ^= x >> 11
x ^= (x & 0xFF3A58AD) << 7
x ^= (x & 0xFFFFDF8C) << 15
x ^= x >> 18
```

## Bound behavior

- Bound zero returns zero without consuming state.
- Bounds `0x7FFF` and `0xFFFFFFFF` return `tempered & bound`.
- Every other nonzero bound returns `tempered % bound`, making it an exclusive
  upper bound and retaining modulo bias.

The candidate function uses `0x7FFF` for the density gate and `0xFFFFFFFF` for
XY offsets, the lighting/color scalar, rotation, and height variation.

## Runtime/offline comparison

Private `0.3.28` run `20260817T050802Z` logged the coordinate-product seed, XY,
lighting, rotation, and height draw seams while retaining canonical placement
digest `bb12c2393efe298c53b8663e15ab3869fbc456ac1f54e26ef49f58c63fdd8665`.

Starting with seed `0xFFFFFFE4`, the standalone `GrassRandom` reproduces the 14
density results preceding the first accepted XY pair:

```text
2116, 25060, 10421, 7859, 28446, 4039, 24915,
25711, 31511, 13810, 23724, 23050, 23722, 1378
```

It then reproduces the captured first accepted draws exactly:

| Use | Value |
|---|---:|
| X | `355425332` |
| Y | `1799048638` |
| lighting/color | `3329281601` |
| rotation | `1865719170` |
| height variation | `3461362447` |

This prefix exercises seeding, the pre-twist last state word, the complete
in-place twist, tempering, and both special bound masks.

## Rejected instrumentation

`0.3.25` placed a context hook over a conditional branch and terminated after
the first density log; that run is invalid except for evidence logged before the
fault. `0.3.27` hooked the common RNG return path and changed the canonical draw
sequence by one position; its placement result is rejected. Both hooks were
removed. `0.3.28` returned to straight-line post-call hooks and restored the
established canonical digest.

## Remaining RNG questions

- Whether simultaneous grass jobs can interleave use of the one shared object.
- Whether all generation contexts use the same coordinate pair and product rule,
  especially parent worldspaces and boundary jobs.
- Which failed surface/constraint paths consume the post-density draws beyond
  the mapped first prefix.
