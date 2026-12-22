# ADR-0070: Owned-buffer C++ SetRotation numeric bridge

## Status

Accepted for numeric foundation and compare-only preparation; not accepted for
native or production integration.

## Decision

Keep the exact SetRotation numeric graph in a small project-owned C++ bridge
with a fixed four-word input copied by value and a distinct fixed twelve-word
output returned by value. The implementation uses integer bit operations and
fixed-width limbs for explicit binary32 nearest-even rounding, with no host
floating-point, FMA, allocation, output pointer, or native object parameter.

`numericReady` is a numeric status only. All unsupported input classes,
intermediate/output non-normal values, overflow, and envelope violations fail
closed with bounded statuses. The public C++ vectors are synthetic parity
vectors generated independently from the Fraction oracle.

## Evidence and boundary

**Confirmed:** the bridge compiles into the offline core and its focused CTest
passes exact public Fraction parity/refusal and storage-contract checks. The
named `offline_set_rotation_numeric_bridge_parity` CTest additionally compares
exactly 500 tracked synthetic records against the authenticated Python seam;
this is cross-language parity, not an independent Python proof. It is not
invoked by `NativeCapsulePlacement`, providers, compile plans, CLI, CGID, or
any runtime path.

**Unknown/refused:** this ADR does not establish native quaternion provenance,
pointer/object ownership, `hkpMotion` behavior, complete SetRotation side
effects, collision semantics, or production equivalence. A future
compare-only source-mapping seam requires a new authenticated decision.

## Compare-only source mapping remains fail-closed

The development-only `offline_set_rotation_numeric_bridge_compare_probe` and
`tools/compare_set_rotation_bridge.py` implement the bounded comparison seam
without changing this decision's production boundary. The controller
authenticates the exact schema-22 admission, bridge/numeric source pins, and a
held probe binary before sending 39 in-memory records. Its retained diagnostic
result is the superseded v1 `432/468` matched lanes, with three
`inputComponentOutOfSupportedDomain` refusals under the then-current `abs<=1`
policy, and zero mismatches. The v2 decision supersedes that checkpoint and
admits the same exact corpus under `abs<=2`; neither result promotes native
ownership, engine behavior, or production integration.

## Pins

The bridge is tied to the reviewed numeric artifact
`tools/set_rotation_numeric_domain_spec.json` (SHA-256
`c4fd733c897cf12467cb5200559c73d9f13b10a03e2618031ddc820c108577a7`) and its
certificate digest
`e1d1c74765468205c8a252132b3ff711baa00db83e10f8c40cc67fade1643f43`.
