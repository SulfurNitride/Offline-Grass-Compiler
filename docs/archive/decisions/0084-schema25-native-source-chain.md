# ADR-0084: Separately versioned schema-25 native branch-triad source chain

Date: 2026-08-26

## Status

Accepted for diagnostic runtime evidence only. Production integration remains
false.

## Decision

Keep the three strict trace-nonpositive largest-diagonal owner-rotation
branches in a schema-25 envelope independent of schemas 22, 23, and 24. The
native emitter records one closed branch marker, exact role, exact public
matrix words, and the existing SetRotation numeric/motion observations. A
stock pine05 control uses the same envelope with branch marker, matrix, and
SetRotation experiment observations absent. The reader rejects mixed modes,
partial fields, wrong fixture, wrong role, wrong marker, wrong matrix, and
schema mismatch; historical readers remain unchanged.

The isolated runner exposes one mutually exclusive branch-triad mode and
passes the branch and role through scrubbed environment variables. The private
derivative writer is enabled only for the retained, authenticated pine05 base
source. It uses no-follow owner/identity checks, exact source size/hash and
original words, private destination confinement, exclusive 0600 creation, and
descriptor-bound readback. No private bytes are tracked or printed.

## Evidence boundary

**Confirmed (review repair):** the analyzer's three-run quaternion gate now
compares all ordered observations and requires quaternion/motion agreement for
branch and aggregate uniqueness. Compact offline records are separated from
raw native captures through an explicit `require_native_envelope` mode; held
experimental and control validation reject absent, partial, and mixed native
envelopes. Source and test pins are updated in [SOURCES](../SOURCES.md).

**Confirmed:** C++ contract tests, schema-25 reader/validator tests, and
patcher/runner static tests pass offline. The public selector and frozen spec
remain unchanged. No native runtime was launched during this implementation
pass.

**Unknown:** native matrix branch selection, repeated quaternion/motion
agreement, operation order, ownership/composition, collision/provider/CGID
behavior, and production equivalence. These require the separately authorized
sequential runtime protocol after all prelaunch, staging, process-ownership,
cleanup, and retention gates pass.

## Pinned implementation

See [SOURCES](../SOURCES.md) for current source/test hashes and line pins,
[FINDINGS F-254](../../FINDINGS.md#f-254---confirmed-schema-25-native-branch-triad-source-chain-offlinestatic),
and the [schema-25 experiment](../experiments/schema25-owner-rotation-branch-triad.md).
