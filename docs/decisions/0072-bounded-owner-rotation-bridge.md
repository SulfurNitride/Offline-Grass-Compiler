# ADR-0072: Bounded owner-matrix to owned SetRotation bridge

## Status

Accepted for the isolated capsule-placement diagnostic only. General Ni
matrix conversion, native object semantics, collision behavior, and
production integration remain refused.

## Decision

Route the two already-established owner-world row-major inputs through
`ogc::EvaluateNativeOwnerRotationBridge`:

1. exact identity maps to the public XYZW quaternion words
   `[+0,+0,+0,+1]`;
2. exact positive-Z quarter turn maps to the public XYZW words
   `[+0,+0,0x3F3504F3,0x3F3504F3]`.

The seam accepts the owner matrix by value, performs exact bit lookup, and
passes the named quaternion through the authenticated
`set-rotation-numeric-bridge-f32-v2` owned arithmetic API. It verifies the
three padded-column lanes `[3,7,11]` are positive zero before exposing the
first three lanes of each column as the nine-word capsule motion rotation.
Any lookup mismatch or bridge refusal returns zero derived words and no
fallback matrix.

ADR-0078 subsequently extends this same isolated seam with one exact public
trace-positive matrix and an integer reciprocal trace-positive evaluation.
The two lookup inputs above remain unchanged; the extension is not a general
matrix-conversion admission.

`NativeCapsulePlacement` uses this seam after its existing finite and radius
gates. Serialized rigid quaternion data remains excluded; serialized rigid
translation and local capsule fields retain their existing behavior.

## Evidence and boundary

**Confirmed:** offline tests establish exact identity and positive-Z output
words, exact quaternion labels, positive-zero padding, by-value result shape,
and fail-closed one-bit/negative-zero/negative-Z/arbitrary/nonfinite cases.
The existing capsule candidate retains its accepted output bits and prior
refusal statuses.

**Inference:** this joins the two documented owner inputs to the approved
clean-room arithmetic bridge for this bounded diagnostic.

**Unknown/refused:** generalized Ni owner-matrix-to-quaternion conversion,
nested owner/reference/CELL composition, `hkpMotion` object semantics, scene
membership, collision query parity, and catalog/provider/compile-plan/CGID
production equivalence.

## Pins

These are the historical two-input baseline pins. The current v2 extension
and current identities are recorded in ADR-0078.

```text
offline/include/ogc/NativeOwnerRotationBridge.h  4533ff8de480fdbb06c864b18bc40efad5690c24dd5b531db3f24097c2143c62
offline/src/NativeOwnerRotationBridge.cpp        6fb1440183fafc5b40ac34f14ca5ef490861405d0c80c62f81510d1c8c72d8c2
offline/src/NativeCapsulePlacement.cpp           3f560ee82763279278800cdbaee6bc64b4bc1f9d17ff594238e4fe5dbb151aea
offline/tests/NativeCapsuleRayTests.cpp          5e0deece21db7b9929785d0837c7450ef9eeccaa6aa78c306a68652cd8a109f8
```
