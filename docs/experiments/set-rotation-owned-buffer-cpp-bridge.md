# Owned-buffer C++ SetRotation numeric bridge

## 2026-08-26 - Exact trace-positive owner-matrix bridge extension

**Confirmed (offline):** the isolated owner bridge now admits one additional
public row-major matrix by exact bit match and evaluates its documented
reciprocal trace-positive binary32 order before calling the owned SetRotation
v2 bridge. The derived nine motion lanes and positive-zero padding are checked
through the owned bridge result. Identity and positive-Z quarter-turn outputs
remain unchanged, and all 288 one-bit matrix mutations refuse.
The aggregate parity controller authenticates the candidate-tool source by
held no-follow descriptor and pinned SHA-256 before compiling it, and checks
the distinct divide-by-rounded-scale aggregate in memory.

The test-only C++/Python parity probe reports 4 quaternion lanes and 9 motion
lanes with aggregate digest `1c9c058ff46d6c4f`. This is an exact-matrix
diagnostic extension only. It does not establish arbitrary owner conversion,
native ownership/composition, collision behavior, or production equivalence.
See [ADR-0078](../decisions/0078-bounded-trace-positive-owner-rotation-bridge.md).

## 2026-08-26 - Owner-matrix lookup routed through the owned bridge (historical two-input baseline)

The isolated capsule placement diagnostic now calls
`NativeOwnerRotationBridge` for the two already-established owner-world
inputs. The seam names identity as `[+0,+0,+0,+1]` and positive-Z quarter turn
as `[+0,+0,0x3F3504F3,0x3F3504F3]`, then routes both through the v2 bridge.
The focused capsule test confirms exact nine-word output and positive-zero
padding. Unsupported mutations produce no derived words.

This was a two-input diagnostic lookup and does not generalize matrix
conversion, native ownership, nested composition, collision behavior, or
production integration. The next blocker is a separately authenticated
general owner-matrix-to-quaternion/source contract.

## 2026-08-26 - v2 numeric/source comparison correction

The bridge contract is now `set-rotation-numeric-bridge-f32-v2`: finite
normal-or-signed-zero components with exact `abs<=2`, no nonzero-subnormal
intermediates, output envelope `17`, and conservative ceiling `32`. The
reviewed compare binary is internally pinned, and the protocol reports closed
per-status refusal tokens without exposing words or addresses.

**Confirmed:** the retained schema-22 source/output set compares through the
owned C++ bridge at `468/468`, with zero refusals and zero mismatches. The
comparison digest is
`6d973808c8f698f48e1b284367dbf3032d9438348633ae2b74ece22a9b938053`.
The earlier `432/468` result was an `abs<=1` component-bound refusal, not an
intermediate-subnormal result.

This remains compare-only numeric evidence. It does not establish native
object ownership, complete SetRotation side effects, collision/provider/
compile-plan/CLI/CGID behavior, or production equivalence.

## 2026-08-26 - Authenticated schema-22 comparison seam

The next compare-only seam is implemented as the separate
`offline_set_rotation_numeric_bridge_compare_probe` target and
`tools/compare_set_rotation_bridge.py`. The controller authenticates the
schema-22 exact-four admission and all public bridge/numeric/probe source
identities, then retains exactly three equal pine04 records × thirteen
samples in memory. A fixed 17-token ASCII record carries four input words and
twelve expected output words to the held C++ descriptor; the probe emits only
record statuses and aggregate counts.

**Historical v1 result:** synthetic success, one-bit mismatch, bridge-refusal,
malformed/truncated/oversize/extra protocol, probe symlink/mode/hash, and
descriptor execution tests pass. The read-only retained comparison is
`compare-only-refused`: 432/468 lanes matched, three records were refused as
`inputComponentOutOfSupportedDomain` under the then-current `abs<=1` policy,
and zero records mismatched. The refusals were one final sample in each
pine04 run; the v2 section above supersedes this checkpoint. No runtime,
capture mutation, private word output, or production invocation occurred.

The historical retained comparison was `compare-only-refused` at 432/468
because the v1 component bound rejected three inputs. The v2 section above
supersedes it and records the accepted 468/468 comparison. This seam does not
route collision, provider, compile, CLI, or CGID behavior.

## Question

Can the approved clean-room numeric graph be represented in project-owned C++
storage with exact binary32 word behavior without exposing a caller output
buffer or making a native ownership claim?

## Offline method

`ogc::EvaluateSetRotationNumericBridge` accepts a fixed four-word
`uint32_t` input by value, copies it into a local owned object, evaluates with
fixed 256-bit integer limbs, and returns a fixed twelve-word result by value.
The implementation rounds every add/subtract/multiply to binary32
nearest-even, rejects nonfinite/nonzero-subnormal input and intermediate
words, and enforces the approved component bound and output envelope. It
contains no floating-point arithmetic, allocation, runtime dependency,
address serialization, or native object/pointer parameter.

The focused CTest uses public parity vectors independently generated from the
Fraction oracle, including signed zero, ±1, adjacent-to-one, cancellation,
least-normal, deterministic normal-finite vectors, and refusal cases. The
tests also assert the 16-byte input and 48-byte output contracts and repeated
by-value determinism.

## Result and boundary

**Confirmed:** the C++ bridge builds with the offline core, passes its focused
CTest, and matches the independent public vectors bit-for-bit. Its API makes
input/output lifetime and non-aliasing true by construction.

**Unknown/refused:** this is not a native SetRotation call and does not prove
quaternion source mapping, `hkpMotion`/engine ownership, side effects,
collision/provider/compile-plan/CLI/CGID behavior, or production equivalence.
Existing production paths do not invoke it. No runtime or capture command was
performed.

## Smallest next milestone

Authenticate the native/experiment source-to-bridge mapping and add only a
compare-only integration seam. Do not route collision or CGID generation
through this bridge without a separate reviewed ownership/equivalence proof.
