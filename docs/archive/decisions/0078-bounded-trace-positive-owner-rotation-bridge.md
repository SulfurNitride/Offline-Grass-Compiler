# ADR-0078: Exact trace-positive owner rotation bridge seam

## Status

Accepted for the isolated capsule-placement diagnostic only. This decision
does not authorize a general matrix converter, native object behavior, or any
provider, collision, CLI, CGID, or production integration.

## Decision

Extend the by-value `NativeOwnerRotationBridge` contract to recognize exactly
one additional public row-major owner matrix, alongside the identity and
positive-Z quarter-turn lookup inputs already covered by ADR-0072. The new
matrix is admitted by an exact nine-word bit match only:

```text
3DCCF3BF BF7EB702 00000000  3F7EB702 3DCCF3BF 00000000  00000000 00000000 3F800000
```

After that gate, the bridge evaluates the observed trace-positive reciprocal
order with the shared integer binary32 primitives: rounded trace and `trace+1`,
square root, `0.5/root`, three skew products, and `root*0.5`. The derived XYZW
words are then passed to the existing owned SetRotation v2 bridge. Positive
zero padding lanes are checked before the nine motion words are exposed.
Unsupported matrices, arithmetic refusal, bridge refusal, and padding failure
return zero derived words; no fallback or approximate conversion exists.

## Evidence and boundary

**Confirmed:** offline tests accept the exact public matrix and verify its
derived padded-column extraction through the owned bridge, while all 288
single-bit mutations refuse. The capsule placement diagnostic preserves the
prior identity and positive-Z outputs and routes the new matrix through the
same owned bridge. A test-only C++ probe and Python controller agree on the
bounded public aggregate digest `1c9c058ff46d6c4f` (4 quaternion lanes, 9
motion lanes); the probe hashes its actual accepted result and the controller
authenticates the pinned candidate-tool bytes through held no-follow
descriptors before compiling them, then derives the reference and the distinct
divide-by-rounded-scale competitor in memory.

**Inference:** the source-to-owned-arithmetic seam is reproducible for this
single public controlled matrix and the pinned implementation, but this is
not independent proof of general native conversion semantics.

**Unknown/refused:** arbitrary owner matrices, diagonal/largest-component
branches, transpose/layout variants, normalization, nested owner/reference/
CELL composition, external `hkpMotion` ownership, collision query behavior,
and provider/compile-plan/CLI/CGID production equivalence. The serialized
rigid-body quaternion remains excluded as a causal input.

## Implementation boundary

`NativeOwnerRotationBridge` remains reachable from the isolated
`NativeCapsulePlacement` diagnostic only. The parity probe is a CTest-only
executable and emits aggregate status/count/digest fields, never matrix or
quaternion words. The shared primitive API is integer/bit based and has no
host floating-point, FMA, allocation, or runtime dependency. Its contract
identifier remains `set-rotation-numeric-bridge-f32-v2`; the owner seam is
`native-owner-rotation-to-set-rotation-bridge-v2`.

## Pins

```text
offline/include/ogc/NativeOwnerRotationBridge.h f15b9a14837e10328fe7a66ec4762d2422110bdb4ec7946551bbbda8614f58d4
offline/src/NativeOwnerRotationBridge.cpp       09b02be8265534f2770ccedd600cac87bcce7d44db0b9af79acedcd734db5776
offline/include/ogc/SetRotationNumericBridge.h  d7500c5cbea5df89f0f8eb5f320c91e03611aaffd57ac31e7721b95fe5d1c024
offline/src/SetRotationNumericBridge.cpp        50c2d31da6241fb810adcc43bdd3d2fafb8dc26295d17f0e1c13f06abb305762
offline/tests/NativeCapsuleRayTests.cpp         d07df82a4afc19b6e1596e580572db19ab24f4869a1a672919a64df1155012da
offline/tests/SetRotationNumericBridgeTests.cpp ec67d8fdd1bf6915d89208c60af5a02cd898b9b48cb485f4bf8caeadae9521af
offline/tests/NativeOwnerRotationBridgeProbe.cpp 8e4ba31327c7e1f8e58cc5449b4cd993d00197cc6d0551445db10e4a7d315717
tests/test_native_owner_rotation_bridge_parity.py 50179a0473150dda42123bb6b62e948d875fcdb470c952f221180cff45d4ceed
tools/admit_owner_rotation_candidates.py           b4892a2c49842b40d95abd4023edf8ad46c2c4b82fce2dd2b1ba715fb56023c0
```

## Next milestone

Keep the accepted domain exact-matrix-only. Any broader conversion requires a
separately authenticated native source/layout/ownership proof and new
controlled evidence; do not infer it from this lookup path.
