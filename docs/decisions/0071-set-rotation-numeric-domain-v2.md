# ADR-0071: SetRotation numeric bridge v2 domain and binary attestation

## Status

Accepted for disconnected numeric/source comparison only. Native ownership,
engine semantics, collision behavior, and production integration remain
refused.

## Decision

Version the owned bridge contract to
`set-rotation-numeric-bridge-f32-v2`. Admit exactly four finite binary32
normal-or-signed-zero input words with `abs(component) <= 2`; refuse the next
representable value outside either sign boundary. Preserve explicit
nearest-even binary32 arithmetic, no FMA/reassociation, and refusal of any
nonzero subnormal intermediate/output. The authenticated graph derives the
bound sequence `2, 4, 8, 9, 17`; output envelope is `17` with conservative
ceiling `32`.

The compare controller pins the reviewed probe binary digest internally. A
caller-supplied digest is only an optional assertion and cannot authorize a
different executable. The probe is executed through a held descriptor with
`pass_fds`; the parent never flips its descriptor inheritable bit. Per-record
refusal tokens are closed and bounded, and no private words, addresses, paths,
or raw capture content are emitted.

## Evidence

**Confirmed:** the retained schema-22 exact-four source/output context compares
through the v2 C++ bridge at `468/468`, with zero refusals and zero mismatches.
The aggregate comparison digest is
`6d973808c8f698f48e1b284367dbf3032d9438348633ae2b74ece22a9b938053`.

The earlier same-day `432/468` result is corrected as a v1
`inputComponentOutOfSupportedDomain` refusal under `abs<=1`; it was not an
intermediate-subnormal diagnosis. The v2 result is numeric source-to-owned-
bridge evidence only and does not promote native or production semantics.

## Pins

```text
numeric_spec_sha256       77f56e1a08414739696b434c08e152294ab6362d5d25e2c94970a31f16428ddd
numeric_certificate_sha256 f406691ab8035ff047512258832040b274ed215e994ea9fb9636adf86605374e
probe_binary_sha256       29a50d2cb22e14ff05bf9c50aaf19aeacd7bfc427e6b9114a4f8eb58b24e8858
```
