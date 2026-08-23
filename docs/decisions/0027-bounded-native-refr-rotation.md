# ADR-0027: Bounded native REFR rotation convention

Date: 2026-08-23

## Status

Accepted for offline integration within the explicitly supported normal
argument domain.

## Context

Offline collision placement needs the same `TESObjectREFR::GetTransform`
rotation bits produced by Skyrim 1.6.1170. A host `sin`/`cos` calculation and
double-precision matrix construction are numerically close but not bit-exact.
ADR-0025 established a private, isolated native probe and required three fresh
runs with complete fixture selection, complete bounded control flow, one
convention class, and exact matrix bits before promotion.

The exact Tamriel fixture supplies identity, X-only, Y-only, two Z-only, and
noncommuting XYZ inputs. Three final-source captures have distinct process
tokens, exact owner-only manifests, status `ready`, six sorted samples, seven
complete code ranges, and identical normalized semantic SHA-256
`e1161b701c316a2aef5885ea2ca4f1cc3bf52badb979cec3dd00c0b4faa726e1`.
The strict analyzer reports 54/54 exact matrix bits, one mathematical
equivalence class, and `promotion_gate=true`.

## Decision

For each binary32 REFR angle triple within the supported helper domain, the
offline implementation will use comparator contract
`native-refr-transform-f32-v1`:

- apply the captured tiny or split-pi normal sin/cos path with an explicit
  binary32 rounding barrier after every documented operation;
- require both logical helper lanes to be finite and satisfy
  `abs(v) < 10000.0f`, including the cosine lane after the binary32 `pi/2`
  addition;
- construct the right-associated rotation
  `Rx(-x) * (Ry(-y) * Rz(-z))` with binary32 products and left-associated
  binary32 sums in each matrix element;
- preserve signed zero and exact output bit patterns;
- fail explicitly for the unimplemented large/table reduction domain instead
  of falling back to host libm or an epsilon approximation.

The reverse-order/sign/transpose representation remains a reported
mathematical alias; offline code should use the canonical XYZ negative-angle,
non-transposed representation above.

This decision promotes only REFR-local rotation construction. It does not infer
NiAV/root composition, NIF owner transforms, collision-body transforms,
translation or scale application order, disabled-state behavior, large
reference merge selection, native scene membership, Havok conversion, or CGID
collision semantics. Each of those boundaries must remain independently
evidenced and fail closed when unsupported.

## Consequences

- Offline collision reference placement now replaces its labelled normalized
  rotation approximation with this exact bounded contract, retains all nine
  native bits, and exposes the contract in its private diagnostic JSONL.
- Placement rows whose input angles leave the supported domain must carry an
  explicit blocker and cannot enter collision-ready output.
- Tests must cover signed zero, the tiny threshold, normal reduction,
  noncommuting matrix sequencing, domain rejection, and exact fixture bits.
- The diagnostic host-float64 comparator remains non-promotable.
- No private capture, raw code, Skyrim binary, or Address Library data is part
  of the repository decision record.

## Evidence

- CommonLibSSE-NG commit
  `b93280e832f263dbef44e44cbe2936622a02f91a`,
  `src/RE/N/NiMatrix3.cpp:90-109,144-183`, supplies pinned source context for
  the Euler formula and matrix multiplication shape; runtime bit sequencing is
  established by the bounded captures rather than inferred from this source.
- `tools/summarize_refr_transform_capture.py` implements the promoted
  comparator and exact gate.
- `tests/test_summarize_refr_transform_capture.py` covers the clean-room
  arithmetic, supported domain, matrix association, alias class, and
  fail-closed promotion behavior.
- `docs/experiments/refr-transform-native.md` and
  `docs/research/refr-transform-native.md` record the isolated three-run
  evidence boundary.
