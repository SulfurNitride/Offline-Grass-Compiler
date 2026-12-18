# ADR-0097: LAND v3 unexpected-texture provenance boundary

Status: accepted for one reviewed offline-prepared diagnostic run

## Decision

Keep the v3 fixture bytes, manifest, plugin name, and artifact identity frozen.
Bump the project/plugin to `0.3.72` and use a distinct provenance mode,
contract, event namespace, runner, and normalizer. When the admitted probe
receives a non-null texture pointer that is not pointer-equal to K0/K1/K2,
emit one bounded refusal with the synthetic case/point identity, fixed
FormID/source/loaded relations, and exact 4/24 LAND-array aggregates. Keep
the probe fail-closed and never publish raw pointers, unknown FormIDs, source
names/paths, or expected engine labels.

## Evidence and rationale

**Confirmed:** retained v0.3.71 v3 evidence passed every fixture and loaded
LAND gate, then produced `unexpected-texture-pointer` before any observation.
The precise pointer source and engine selection are **Unknown**. The pinned
CommonLibSSE-NG commit `b93280e832f263dbef44e44cbe2936622a02f91a` exposes the
public fields used by the boundary in
`research/upstream/commonlibsse-ng/include/RE/T/TESObjectLAND.h:62-101` and
`RE/TESForm.h:273-301,352-360`. Reading those fields gives a reproducible
diagnostic without changing runtime state.

The v3 fixture SHA-256 remains
`587ddc3df5226385f091cc05ed45f2235fbc072051b16c121ce85ac3b0d502a2` and its
semantic SHA-256 remains
`975ea29adce8f65caa5fd039b85e4ff8a85cf282573d7d46b4e3bb3ad0e90890`.

## Consequences

The current dedicated PE64 artifact is pinned by the provenance runner at
size `1490944`, SHA-256
`a9db4e7e6e3deeed4c287a20698656cfc7b620191f7afaf64c4ddb12bc8656c3`; its
package is size `511061`, SHA-256
`cc9a229e966d3b22ed7a0e50295de96bfbea822a1dff0b251cccd07fef33eabb`.
The old v3 runner/artifact remain historical. The shared global
`runtime/private/.land-v2-native.lock`, hermetic Steam-client staging,
Gamescope bridge, descriptor/FD gates, and no-retry lifecycle remain in force.
No runtime was launched. Independent review is required before exactly one
new provenance `run-01`.
